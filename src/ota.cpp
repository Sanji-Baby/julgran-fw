#include "ota.h"

#include <Arduino.h>
#include <Preferences.h>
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

std::atomic<int8_t> prog{-1};
std::atomic<bool> checkRequested{false};
char lastResult[120] = "no check yet";
uint32_t lastCheckAt = 0;
uint32_t nextCheckAt = 0;
bool scheduled = false;
uint32_t failBuild = 0;
uint8_t failCount = 0;

bool reached(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }

void result(bool error, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
void result(bool error, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(lastResult, sizeof lastResult, fmt, ap);
  va_end(ap);
  if (error) log_w("OTA: %s", lastResult);
  else log_i("OTA: %s", lastResult);
}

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
    result(true, "manifest: http client init failed");
    return false;
  }
  bodyLen = 0;
  esp_err_t err = esp_http_client_perform(c);
  int status = esp_http_client_get_status_code(c);
  esp_http_client_cleanup(c);
  body[bodyLen] = 0;
  if (err != ESP_OK) {
    result(true, "manifest: %s", esp_err_to_name(err));
    return false;
  }
  if (status != 200) {
    result(true, "manifest: HTTP %d", status);
    return false;
  }
  const char* b = jsonValue(body, "build");
  if (b) m.build = strtol(b, nullptr, 10);
  jsonString(body, "version", m.version, sizeof m.version);
  if (!b || m.build <= 0 || !jsonString(body, "url", m.url, sizeof m.url) || strncmp(m.url, "https://", 8)) {
    result(true, "manifest: unreadable (%u bytes)", (unsigned)bodyLen);
    return false;
  }
  return true;
}

// ---------- download and install ----------

// Returns only on failure; on success it reboots into the new build.
void install(const Manifest& m) {
  log_i("OTA: downloading build %ld (%s) from %s, free heap %u", m.build, m.version, m.url,
        (unsigned)ESP.getFreeHeap());
  uint32_t fps, gap, t0 = millis();
  Leds::takeStats(t0, fps, gap);  // start counting: did the download disturb the animation?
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

  Leds::takeStats(millis(), fps, gap);
  log_i("OTA: %lu s, tree at %lu fps, longest gap between frames %lu ms", (unsigned long)((millis() - t0) / 1000),
        (unsigned long)fps, (unsigned long)gap);

  if (err != ESP_OK) {
    prog = -1;
    if (failBuild != (uint32_t)m.build) failCount = 0;
    failBuild = m.build;
    failCount++;
    result(true, "download of build %ld failed: %s (attempt %u)", m.build, esp_err_to_name(err), failCount);
    return;
  }

  prefs.putUInt("trying", m.build);
  prog = 100;
  result(false, "build %ld installed, restarting", m.build);
  vTaskDelay(pdMS_TO_TICKS(1500));  // let the tree show the full green fill
  esp_restart();
}

// true when the check itself worked (up to date, skipped, or a failed install that is
// worth a retry only at the normal interval); false to retry sooner.
bool checkAndInstall(bool manual) {
  char url[96];
  bool beta = Settings::betaChannel();
  snprintf(url, sizeof url, "%s%s/manifest.json", OTA_BASE_URL, beta ? "beta" : "stable");
  lastCheckAt = millis();
  Manifest m;
  if (!fetchManifest(url, m)) return false;

  if (m.build <= FW_BUILD) {
    result(false, "up to date (%s has build %ld, running %d)", beta ? "beta" : "stable", m.build, FW_BUILD);
    return true;
  }
  if (isBad((uint32_t)m.build)) {
    result(false, "build %ld is in bad_builds, skipped", m.build);
    return true;
  }
  if (!manual && (uint32_t)m.build == failBuild && failCount >= OTA_MAX_FAILS) {
    result(true, "build %ld failed %u times, skipped until restart", m.build, failCount);
    return true;
  }
  install(m);
  return false;  // install failed: retry in OTA_RETRY_MS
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

    bool manual = checkRequested.exchange(false);
    bool due = scheduled && reached(now, nextCheckAt) && Settings::autoUpdate();
    if (manual || due) {
      // A due check waits here until it can run; a manual one says why it can't.
      if (!online) {
        if (manual) result(true, "not online");
      } else if (Health::pending()) {
        if (manual) result(true, "this build is not confirmed yet (60 s after boot)");
      } else if (Net::portalActive()) {
        if (manual) result(true, "setup AP is open");
      } else {
        bool ok = checkAndInstall(manual);
        nextCheckAt = millis() + (ok ? OTA_INTERVAL_MS + esp_random() % OTA_JITTER_MS : OTA_RETRY_MS);
        scheduled = true;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

}  // namespace

namespace Ota {

void begin() {
  prefs.begin("ota", false);
  checkRollback();
  xTaskCreate(otaTask, "ota", 8192, nullptr, 1, nullptr);
}

void requestCheck() { checkRequested = true; }

int8_t progress() { return prog; }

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
