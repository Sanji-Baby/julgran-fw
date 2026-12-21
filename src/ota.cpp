#include "ota.h"

#include <Arduino.h>
#include <Preferences.h>
#include <esp_app_desc.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_https_ota.h>
#include <esp_ota_ops.h>
#include <esp_random.h>

#include <atomic>

#include "config.h"
#include "health.h"
#include "leds.h"
#include "net.h"
#include "settings.h"

namespace {

// ---------- bad_builds and the build being tried (NVS namespace "ota") ----------
//
// "ota" is not cleared by a factory reset: a build that crashed on this tree stays banned.
//   bad     uint32[] builds that rolled back; never installed again
//   trying  build written to the other slot just before rebooting into it
//   retried build that already got its one second chance after a power cut (see begin())

constexpr uint8_t MAX_BAD = 8;
Preferences prefs;
uint32_t bad[MAX_BAD];
uint8_t badCount = 0;
bool newImage = false;  // we are the build in "trying", not yet confirmed by Health

bool isBad(uint32_t build) {
  for (uint8_t i = 0; i < badCount; i++)
    if (bad[i] == build) return true;
  return false;
}

void addBad(uint32_t build) {
  if (isBad(build)) return;
  if (badCount == MAX_BAD) {  // forget the oldest
    memmove(bad, bad + 1, sizeof(bad[0]) * (MAX_BAD - 1));
    badCount--;
  }
  bad[badCount++] = build;
  prefs.putBytes("bad", bad, sizeof(bad[0]) * badCount);
}

// Called once at boot, before Health can mark anything valid.
void checkRollback() {
  // (isKey first: Preferences logs an error for every missing key it is asked about)
  size_t n = prefs.isKey("bad") ? prefs.getBytesLength("bad") : 0;
  if (n && n <= sizeof bad) badCount = prefs.getBytes("bad", bad, n) / sizeof(bad[0]);

  uint32_t trying = prefs.getUInt("trying", 0);
  if (!trying) return;
  if (trying == (uint32_t)FW_BUILD) {
    newImage = Health::pending();  // confirmed in the task once Health marks it valid
    if (!newImage) prefs.remove("trying");
    return;
  }

  // We are not the build we rebooted into. Did the bootloader roll it back?
  const esp_partition_t* other = esp_ota_get_next_update_partition(nullptr);
  esp_ota_img_states_t state;
  bool rolledBack = other && esp_ota_get_state_partition(other, &state) == ESP_OK &&
                    (state == ESP_OTA_IMG_ABORTED || state == ESP_OTA_IMG_INVALID);
  prefs.remove("trying");
  if (!rolledBack) return;

  // A crash resets with PANIC, a watchdog or BROWNOUT. Anything else (unplugged, RESET
  // button, USB reset from a flashing tool, deliberate restart) during its first minute
  // says nothing about the build: give it one more chance before banning it.
  esp_reset_reason_t why = esp_reset_reason();
  bool crashed = why == ESP_RST_PANIC || why == ESP_RST_INT_WDT || why == ESP_RST_TASK_WDT ||
                 why == ESP_RST_WDT || why == ESP_RST_BROWNOUT || why == ESP_RST_CPU_LOCKUP;
  if (!crashed && prefs.getUInt("retried", 0) != trying) {
    prefs.putUInt("retried", trying);
    log_w("build %lu rolled back without a crash (reset reason %d): will try it once more",
          (unsigned long)trying, why);
    return;
  }
  addBad(trying);
  log_e("build %lu rolled back (reset reason %d): added to bad_builds", (unsigned long)trying, why);
}

// ---------- state shared with other tasks ----------

using Ota::Outcome;

std::atomic<int8_t> prog{-1};
std::atomic<bool> checkRequested{false};
std::atomic<bool> checking{false};
// Held while anything writes the other app slot: a download (OTA task) or an upload (web).
std::atomic<bool> busy{false};
std::atomic<Outcome> lastOutcome{Outcome::None};
char lastResult[120] = "no check yet";
std::atomic<uint32_t> lastCheckAt{0};
std::atomic<long> latestBuild{-1};
char latestVersion[24] = "";
uint32_t nextCheckAt = 0;
bool scheduled = false;
uint32_t failBuild = 0;
uint8_t failCount = 0;

bool reached(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }

bool lock() {
  bool expected = false;
  return busy.compare_exchange_strong(expected, true);
}

void result(Outcome o, bool error, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
void result(Outcome o, bool error, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(lastResult, sizeof lastResult, fmt, ap);
  va_end(ap);
  lastOutcome = o;
  if (error) log_w("OTA: %s", lastResult);
  else log_i("OTA: %s", lastResult);
}

// In every image, so an uploaded .bin can be recognised as julgran firmware and its build
// read from it (a hwtest or other ESP32 image has no marker). See scanMarker().
#define JG_STR_(x) #x
#define JG_STR(x) JG_STR_(x)
const char MARKER[] = "#julgran-build:" JG_STR(FW_BUILD) "#";
constexpr size_t MARKER_PREFIX = 15;  // "#julgran-build:"

// ---------- manifest ----------

struct Manifest {
  long build = -1;
  char version[24] = "";
  char url[200] = "";
};

char body[1024];
size_t bodyLen = 0;

esp_err_t onHttpEvent(esp_http_client_event_t* e) {
  switch (e->event_id) {
    case HTTP_EVENT_HEADERS_SENT:  // also after a redirect: keep only the final response
      bodyLen = 0;
      break;
    case HTTP_EVENT_ON_DATA: {
      size_t n = e->data_len;
      if (bodyLen + n > sizeof body - 1) n = sizeof body - 1 - bodyLen;
      memcpy(body + bodyLen, e->data, n);
      bodyLen += n;
      break;
    }
    default:
      break;
  }
  return ESP_OK;
}

// Pointer to the value after "key": in our own small, generated JSON.
const char* jsonValue(const char* json, const char* key) {
  char pat[24];
  snprintf(pat, sizeof pat, "\"%s\"", key);
  const char* p = strstr(json, pat);
  if (!p) return nullptr;
  p += strlen(pat);
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
  if (*p++ != ':') return nullptr;
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
  return p;
}

bool jsonString(const char* json, const char* key, char* out, size_t size) {
  const char* p = jsonValue(json, key);
  if (!p || *p++ != '"') return false;
  size_t n = 0;
  for (; *p && *p != '"'; p++) {
    if (*p == '\\' && p[1]) p++;  // \/ and \" (no \u escapes in our manifests)
    if (n + 1 >= size) return false;
    out[n++] = *p;
  }
  out[n] = 0;
  return *p == '"';
}

bool fetchManifest(const char* url, Manifest& m) {
  esp_http_client_config_t cfg = {};
  cfg.url = url;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  cfg.event_handler = onHttpEvent;
  cfg.timeout_ms = 15000;
  cfg.buffer_size = 4096;  // GitHub's response headers are long
  cfg.buffer_size_tx = 1024;
  esp_http_client_handle_t c = esp_http_client_init(&cfg);
  if (!c) {
    result(Outcome::Failed, true, "manifest: http client init failed");
    return false;
  }
  bodyLen = 0;
  esp_err_t err = esp_http_client_perform(c);
  int status = esp_http_client_get_status_code(c);
  esp_http_client_cleanup(c);
  body[bodyLen] = 0;
  if (err != ESP_OK) {
    result(Outcome::Failed, true, "manifest: %s", esp_err_to_name(err));
    return false;
  }
  if (status != 200) {
    result(Outcome::Failed, true, "manifest: HTTP %d", status);
    return false;
  }
  const char* b = jsonValue(body, "build");
  if (b) m.build = strtol(b, nullptr, 10);
  jsonString(body, "version", m.version, sizeof m.version);
  if (!b || m.build <= 0 || !jsonString(body, "url", m.url, sizeof m.url) || strncmp(m.url, "https://", 8)) {
    result(Outcome::Failed, true, "manifest: unreadable (%u bytes)", (unsigned)bodyLen);
    return false;
  }
  strlcpy(latestVersion, m.version, sizeof latestVersion);
  latestBuild = m.build;
  return true;
}

// ---------- download and install ----------

// Returns only on failure; on success it reboots into the new build.
void install(const Manifest& m) {
  lastOutcome = Outcome::Installing;
  log_i("OTA: downloading build %ld (%s) from %s, free heap %u", m.build, m.version, m.url,
        (unsigned)ESP.getFreeHeap());
  uint32_t fps, gap, showUs, t0 = millis();
  Leds::takeStats(t0, fps, gap, showUs);  // start counting: did the download disturb the animation?
  prog = 0;

  esp_http_client_config_t http = {};
  http.url = m.url;
  http.crt_bundle_attach = esp_crt_bundle_attach;
  http.timeout_ms = 20000;
  http.buffer_size = 4096;
  http.buffer_size_tx = 1024;
  http.keep_alive_enable = true;
  esp_https_ota_config_t cfg = {};
  cfg.http_config = &http;  // bulk_flash_erase off: erase sector by sector while writing

  esp_https_ota_handle_t h = nullptr;
  esp_err_t err = esp_https_ota_begin(&cfg, &h);
  if (err == ESP_OK) {
    int total = esp_https_ota_get_image_size(h);
    int8_t logged = 0;
    while ((err = esp_https_ota_perform(h)) == ESP_ERR_HTTPS_OTA_IN_PROGRESS) {
      int got = esp_https_ota_get_image_len_read(h);
      if (total > 0) prog = (int8_t)(got * 99LL / total);
      if (prog >= logged + 25) {
        logged = prog - prog % 25;
        log_i("OTA: %d %%", logged);
      }
    }
    if (err == ESP_OK && !esp_https_ota_is_complete_data_received(h)) err = ESP_ERR_INVALID_SIZE;
    if (err == ESP_OK) {
      prog = 99;
      err = esp_https_ota_finish(h);  // verifies the image (SHA-256) and sets the boot slot
    } else {
      esp_https_ota_abort(h);
    }
  }

  Leds::takeStats(millis(), fps, gap, showUs);
  log_i("OTA: %lu s, tree at %lu fps, longest gap between frames %lu ms", (unsigned long)((millis() - t0) / 1000),
        (unsigned long)fps, (unsigned long)gap);

  if (err != ESP_OK) {
    prog = -1;
    if (failBuild != (uint32_t)m.build) failCount = 0;
    failBuild = m.build;
    failCount++;
    result(Outcome::Failed, true, "download of build %ld failed: %s (attempt %u)", m.build, esp_err_to_name(err),
           failCount);
    return;
  }

  prefs.putUInt("trying", m.build);
  prog = 100;
  result(Outcome::Installing, false, "build %ld installed, restarting", m.build);
  vTaskDelay(pdMS_TO_TICKS(1500));  // let the tree show the full green fill
  esp_restart();
}

// true when the check itself worked (up to date, skipped, or a failed install that is
// worth a retry only at the normal interval); false to retry sooner.
bool checkAndInstall(bool manual) {
  char url[96];
  bool beta = Settings::betaChannel();
  snprintf(url, sizeof url, "%s%s/manifest.json", OTA_BASE_URL, beta ? "beta" : "stable");
  lastCheckAt = millis() | 1;  // 0 means "never"
  Manifest m;
  if (!fetchManifest(url, m)) return false;

  if (m.build <= FW_BUILD) {
    result(Outcome::UpToDate, false, "up to date (%s has build %ld, running %d)", beta ? "beta" : "stable",
           m.build, FW_BUILD);
    return true;
  }
  if (isBad((uint32_t)m.build)) {
    result(Outcome::Banned, false, "build %ld is in bad_builds, skipped", m.build);
    return true;
  }
  if (!manual && (uint32_t)m.build == failBuild && failCount >= OTA_MAX_FAILS) {
    result(Outcome::GaveUp, true, "build %ld failed %u times, skipped until restart", m.build, failCount);
    return true;
  }
  install(m);
  return false;  // install failed: retry in OTA_RETRY_MS
}

// ---------- manual upload (web UI) ----------
//
// Same slot and the same bookkeeping as a download: "trying" is set to the uploaded build,
// so one that crashes before Health confirms it rolls back and lands in bad_builds.

esp_ota_handle_t upHandle = 0;
const esp_partition_t* upPart = nullptr;
size_t upWritten = 0;
size_t upExpected = 0;
uint8_t upHead[36];  // image header (24) + first segment header (8) + esp_app_desc_t magic (4)

// Looks for MARKER's "#julgran-build:<digits>#" in the stream, across chunk borders.
// '#' occurs only at the start of the prefix, so a mismatch restarts at 0 or 1.
uint8_t mPos = 0;  // prefix characters matched
uint32_t mValue = 0;
uint8_t mDigits = 0;
long mFound = -1;

void scanMarker(const uint8_t* d, size_t n) {
  for (size_t i = 0; i < n && mFound < 0; i++) {
    char c = (char)d[i];
    if (mPos < MARKER_PREFIX) {
      mPos = c == MARKER[mPos] ? mPos + 1 : c == MARKER[0];
      mValue = mDigits = 0;
    } else if (c >= '0' && c <= '9' && mDigits < 6) {
      mValue = mValue * 10 + (c - '0');
      mDigits++;
    } else {
      if (c == '#' && mDigits) mFound = mValue;
      mPos = c == MARKER[0];
    }
  }
}

void upFail(const char*& err, const char* msg, const char* why) {
  if (upHandle) esp_ota_abort(upHandle);
  upHandle = 0;
  prog = -1;
  busy = false;
  err = msg;
  log_w("upload: %s", why);
}

// ---------- task ----------

void otaTask(void*) {
  bool wasOnline = false;
  for (;;) {
    uint32_t now = millis();

    if (newImage && !Health::pending()) {
      newImage = false;
      prefs.remove("trying");
      if (prefs.isKey("retried")) prefs.remove("retried");
      log_i("OTA: build %d confirmed", FW_BUILD);
    }

    bool online = Net::state() == Net::State::Online;
    if (online && !wasOnline && (!scheduled || reached(now + OTA_FIRST_CHECK_MS, nextCheckAt))) {
      nextCheckAt = now + OTA_FIRST_CHECK_MS;  // the first check, or one that came due while offline
      scheduled = true;
    }
    wasOnline = online;

    bool manual = checkRequested.load();
    bool due = scheduled && reached(now, nextCheckAt) && Settings::autoUpdate();
    if (manual || due) {
      // A due check waits here until it can run; a manual one says why it can't.
      if (!online) {
        if (manual) result(Outcome::NotOnline, true, "not online");
      } else if (Health::pending()) {
        if (manual) result(Outcome::Unconfirmed, true, "this build is not confirmed yet (60 s after boot)");
      } else if (Net::portalActive()) {
        if (manual) result(Outcome::PortalOpen, true, "setup AP is open");
      } else if (!lock()) {
        if (manual) result(Outcome::Busy, true, "an upload is running");
      } else {
        checking = true;
        checkRequested = false;
        bool ok = checkAndInstall(manual);  // returns only if nothing was installed
        checking = false;
        busy = false;
        nextCheckAt = millis() + (ok ? OTA_INTERVAL_MS + esp_random() % OTA_JITTER_MS : OTA_RETRY_MS);
        scheduled = true;
      }
      checkRequested = false;
    }
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

}  // namespace

namespace Ota {

void begin() {
  prefs.begin("ota", false);
  checkRollback();
  log_i("image marker %s", MARKER);  // also keeps MARKER in the image
  xTaskCreate(otaTask, "ota", 8192, nullptr, 1, nullptr);
}

void requestCheck() { checkRequested = true; }

int8_t progress() { return prog; }

void status(Status& s) {
  s.outcome = lastOutcome;
  s.checking = checkRequested || checking;
  s.latestBuild = latestBuild;
  strlcpy(s.latestVersion, latestVersion, sizeof s.latestVersion);
  uint32_t at = lastCheckAt;
  s.agoS = at ? (long)((millis() - at) / 1000) : -1;
  strlcpy(s.detail, lastResult, sizeof s.detail);
}

bool uploadBegin(size_t expectedBytes, const char*& err) {
  if (Health::pending()) {
    err = "Granen har nyss startat om. Vänta en minut och försök igen.";
    return false;
  }
  if (!lock()) {
    err = "En uppdatering pågår redan.";
    return false;
  }
  upPart = esp_ota_get_next_update_partition(nullptr);
  esp_err_t e = upPart ? esp_ota_begin(upPart, OTA_WITH_SEQUENTIAL_WRITES, &upHandle) : ESP_ERR_NOT_FOUND;
  if (e != ESP_OK) {
    upHandle = 0;
    upFail(err, "Kunde inte förbereda flashminnet.", esp_err_to_name(e));
    return false;
  }
  upWritten = 0;
  upExpected = expectedBytes;
  mPos = 0;
  mFound = -1;
  prog = 0;
  log_i("upload: started, about %u bytes, to %s", (unsigned)expectedBytes, upPart->label);
  return true;
}

bool uploadWrite(const uint8_t* data, size_t len, const char*& err) {
  if (!upHandle) {
    err = "Ingen uppladdning pågår.";
    return false;
  }
  if (upWritten < sizeof upHead) {
    size_t n = len < sizeof upHead - upWritten ? len : sizeof upHead - upWritten;
    memcpy(upHead + upWritten, data, n);
    if (upWritten + n == sizeof upHead) {
      uint32_t magic;
      memcpy(&magic, upHead + 32, sizeof magic);
      // An app image starts with 0xE9 and has its esp_app_desc_t right after the first
      // segment header. A -factory.bin starts with the bootloader instead.
      if (upHead[0] != 0xE9 || magic != ESP_APP_DESC_MAGIC_WORD) {
        upFail(err, "Filen är ingen app-firmware. Använd julgran-<build>.bin, inte -factory.bin.",
               "not an app image");
        return false;
      }
    }
  }
  esp_err_t e = esp_ota_write(upHandle, data, len);
  if (e != ESP_OK) {
    upFail(err, e == ESP_ERR_INVALID_SIZE ? "Filen är för stor." : "Fel vid skrivning till flashminnet.",
           esp_err_to_name(e));
    return false;
  }
  scanMarker(data, len);
  upWritten += len;
  if (upExpected) {
    size_t p = upWritten * 99ULL / upExpected;
    prog = (int8_t)(p > 98 ? 98 : p);
  }
  return true;
}

bool uploadEnd(long& build, const char*& err) {
  if (!upHandle) {
    err = "Ingen uppladdning pågår.";
    return false;
  }
  if (upWritten < sizeof upHead) {
    upFail(err, "Filen är för liten för att vara en firmware.", "too small");
    return false;
  }
  if (mFound < 0) {
    upFail(err, "Filen är ingen julgransfirmware.", "no julgran marker in the image");
    return false;
  }
  esp_err_t e = esp_ota_end(upHandle);  // verifies the image (checksum, SHA-256)
  upHandle = 0;
  if (e != ESP_OK) {
    upFail(err, "Filen är skadad: kontrollen av firmwaren misslyckades.", esp_err_to_name(e));
    return false;
  }
  e = esp_ota_set_boot_partition(upPart);
  if (e != ESP_OK) {
    upFail(err, "Kunde inte välja den nya firmwaren för start.", esp_err_to_name(e));
    return false;
  }
  build = mFound;
  if (build > 0) prefs.putUInt("trying", (uint32_t)build);  // a dev build (0) is not tracked
  prog = 100;
  // busy stays set: the caller restarts, and no download may start meanwhile
  result(Outcome::Installing, false, "build %ld uploaded (%u bytes), restarting", build, (unsigned)upWritten);
  return true;
}

void uploadAbort() {
  if (!upHandle) return;
  const char* ignored;
  upFail(ignored, "", "aborted");
}

void printInfo(Print& out) {
  const esp_partition_t* run = esp_ota_get_running_partition();
  out.printf("firmware   %s (build %d), running from %s%s\n", FW_VERSION, FW_BUILD, run->label,
             Health::pending() ? ", NOT confirmed yet" : "");
  out.printf("ota        channel %s, auto-update %s\n", Settings::betaChannel() ? "beta" : "stable",
             Settings::autoUpdate() ? "on" : "off");
  out.printf("ota        last: %s", lastResult);
  if (lastCheckAt) out.printf(" (%lu s ago)", (unsigned long)((millis() - lastCheckAt) / 1000));
  out.println();
  if (scheduled) {
    int32_t in = (int32_t)(nextCheckAt - millis());
    out.printf("ota        next check in %ld s\n", (long)(in > 0 ? in / 1000 : 0));
  }
  out.print("ota        bad_builds:");
  if (!badCount) out.print(" none");
  for (uint8_t i = 0; i < badCount; i++) out.printf(" %lu", (unsigned long)bad[i]);
  out.println();
}

}  // namespace Ota
