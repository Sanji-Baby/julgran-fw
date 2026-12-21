#include "web.h"

#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>

#include <atomic>

#include "config.h"
#include "effects.h"
#include "health.h"
#include "net.h"
#include "ota.h"
#include "settings.h"
#include "ui_page.h"  // UI_PAGE_GZ / UI_PAGE_GZ_LEN, generated from ui/index.html (scripts/embed_ui.py)

namespace {

WebServer server(80);
bool listening = false;
std::atomic<uint32_t> pressedAt{0};  // millis() of the last button press, 0 = none since boot

uint32_t uploadLeftMs(uint32_t now) {
  uint32_t t = pressedAt;
  if (!t || now - t >= UPLOAD_WINDOW_MS) return 0;
  return UPLOAD_WINDOW_MS - (now - t);
}

// The page's fetch() calls send this header. A form or script on some other web site
// can't send it without a CORS preflight, which this server never answers, so a page
// visited elsewhere can't change the tree behind the user's back.
bool fromOurPage() { return server.header("X-Julgran") == "1"; }

// ---------- JSON ----------

char out[1536];
size_t outLen = 0;

void put(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void put(const char* fmt, ...) {
  if (outLen >= sizeof out) return;
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(out + outLen, sizeof out - outLen, fmt, ap);
  va_end(ap);
  if (n > 0) outLen += n;
  if (outLen >= sizeof out) outLen = sizeof out - 1;
}

void putStr(const char* s) {
  put("\"");
  for (; *s; s++) {
    unsigned char c = *s;
    if (c == '"' || c == '\\') put("\\%c", c);
    else if (c < 0x20) put(" ");
    else put("%c", c);
  }
  put("\"");
}

void sendJson(int code) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", out);
}

void sendError(int code, const char* msg) {
  outLen = 0;
  put("{\"ok\":false,\"error\":");
  putStr(msg);
  put("}");
  sendJson(code);
}

void buildState() {
  uint32_t now = millis();
  outLen = 0;
  put("{\"name\":");
  putStr(Net::hostname());
  put(",\"version\":");
  putStr(FW_VERSION);
  put(",\"build\":%d,\"confirmed\":%s", FW_BUILD, Health::pending() ? "false" : "true");

  put(",\"effect\":%u,\"effects\":[", Settings::effect() % Effects::count());
  for (uint8_t i = 0; i < Effects::count(); i++) {
    put(i ? ",{\"name\":" : "{\"name\":");
    putStr(Effects::name(i));
    put(",\"density\":%s}", Effects::usesDensity(i) ? "true" : "false");
  }
  put("],\"bright\":%u,\"brightMin\":%u,\"speed\":%u,\"speedMin\":%u,\"speedMax\":%u,\"density\":%u",
      Settings::brightness(), BRIGHTNESS_MIN, Settings::speed(), SPEED_MIN, SPEED_MAX, Settings::density());
  put(",\"coverage\":%u,\"coverageMin\":%u,\"shuffle\":%s", Settings::coverage(), COVERAGE_MIN,
      Settings::shuffle() ? "true" : "false");
  put(",\"auto\":%s,\"beta\":%s", Settings::autoUpdate() ? "true" : "false", Settings::betaChannel() ? "true" : "false");

  put(",\"ip\":");
  putStr(WiFi.localIP().toString().c_str());
  put(",\"rssi\":%d,\"uptime\":%lu", WiFi.RSSI(), (unsigned long)(now / 1000));

  Ota::Status s;
  Ota::status(s);
  put(",\"ota\":{\"progress\":%d,\"checking\":%s,\"outcome\":%u,\"latest\":%ld,\"latestVersion\":",
      Ota::progress(), s.checking ? "true" : "false", (unsigned)s.outcome, s.latestBuild);
  putStr(s.latestVersion);
  put(",\"ago\":%ld,\"detail\":", s.agoS);
  putStr(s.detail);
  put("},\"upload\":{\"left\":%lu}}", (unsigned long)(uploadLeftMs(now) / 1000));
}

// ---------- handlers ----------

void onPage() {
  server.sendHeader("Content-Encoding", "gzip");
  server.sendHeader("Cache-Control", "no-cache");
  server.send_P(200, "text/html; charset=utf-8", (PGM_P)UI_PAGE_GZ, UI_PAGE_GZ_LEN);
}

void onState() {
  buildState();
  sendJson(200);
}

bool argInt(const char* name, long lo, long hi, long& v) {
  if (!server.hasArg(name)) return false;
  String s = server.arg(name);
  char* end;
  v = strtol(s.c_str(), &end, 10);
  return s.length() && !*end && v >= lo && v <= hi;
}

void onSet() {
  if (!fromOurPage()) return sendError(403, "Inte tillåtet");
  long v;
  bool bad = false;
  auto field = [&](const char* name, long lo, long hi, void (*apply)(long)) {
    if (!server.hasArg(name)) return;
    if (argInt(name, lo, hi, v)) apply(v);
    else bad = true;
  };
  field("effect", 0, Effects::count() - 1, [](long x) {
    Settings::setEffect(x);
    log_i("web: effect %ld: %s", x, Effects::name(x));
  });
  field("bright", BRIGHTNESS_MIN, 255, [](long x) { Settings::setBrightness(x); });
  field("speed", SPEED_MIN, SPEED_MAX, [](long x) { Settings::setSpeed(x); });
  field("density", 0, 255, [](long x) { Settings::setDensity(x); });
  field("coverage", COVERAGE_MIN, 255, [](long x) { Settings::setCoverage(x); });
  field("shuffle", 0, 1, [](long x) { Settings::setShuffle(x); });
  field("auto", 0, 1, [](long x) {
    Settings::setAutoUpdate(x);
    log_i("web: auto-update %s", x ? "on" : "off");
  });
  field("beta", 0, 1, [](long x) {
    Settings::setBetaChannel(x);
    log_i("web: channel %s", x ? "beta" : "stable");
  });
  if (bad) return sendError(400, "Ogiltigt värde");
  onState();
}

void onCheck() {
  if (!fromOurPage()) return sendError(403, "Inte tillåtet");
  Ota::requestCheck();
  log_i("web: update check requested");
  onState();
}

// Upload: onUploadData gets the file in chunks, then onUploadDone answers.
bool upActive = false;
bool upOk = false;
long upBuild = 0;
const char* upErr = nullptr;

void onUploadData() {
  HTTPUpload& u = server.upload();
  switch (u.status) {
    case UPLOAD_FILE_START:
      upActive = upOk = false;
      upErr = nullptr;
      if (!fromOurPage()) upErr = "Inte tillåtet";
      else if (!uploadLeftMs(millis())) upErr = "Uppladdning är låst. Tryck kort på knappen på granen först.";
      else upActive = Ota::uploadBegin(server.clientContentLength(), upErr);
      if (upActive) log_i("web: upload of '%s' started", u.filename.c_str());
      break;
    case UPLOAD_FILE_WRITE:
      if (upActive && !Ota::uploadWrite(u.buf, u.currentSize, upErr)) upActive = false;
      break;
    case UPLOAD_FILE_END:
      if (upActive) upOk = Ota::uploadEnd(upBuild, upErr);
      upActive = false;
      break;
    case UPLOAD_FILE_ABORTED:
      if (upActive) Ota::uploadAbort();
      upActive = false;
      upErr = "Uppladdningen avbröts.";
      break;
  }
}

void onUploadDone() {
  if (upActive) {  // body ended without an END (should not happen): don't leave the slot locked
    Ota::uploadAbort();
    upActive = false;
  }
  if (!upOk) return sendError(upErr && !strcmp(upErr, "Inte tillåtet") ? 403 : 400, upErr ? upErr : "Ingen fil.");
  upOk = false;
  outLen = 0;
  put("{\"ok\":true,\"build\":%ld}", upBuild);
  sendJson(200);
  vTaskDelay(pdMS_TO_TICKS(1000));  // let the answer leave and the tree show the full green fill
  log_i("web: restarting into the uploaded build");
  esp_restart();
}

}  // namespace

namespace Web {

void begin() {
  static const char* headers[] = {"X-Julgran"};
  server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, onPage);
  server.on("/api/state", HTTP_GET, onState);
  server.on("/api/set", HTTP_POST, onSet);
  server.on("/api/check", HTTP_POST, onCheck);
  server.on("/api/update", HTTP_POST, onUploadDone, onUploadData);
  server.onNotFound([] { server.send(404, "text/plain", "Finns inte"); });
}

void start() {
  if (listening) return;
  server.begin();
  listening = true;
  log_i("web UI listening on port 80");
}

void stop() {
  if (!listening) return;
  server.stop();
  listening = false;
  log_i("web UI stopped (port 80 goes to the setup AP)");
}

void loop() {
  if (listening) server.handleClient();
}

void buttonPressed(uint32_t now) { pressedAt = now ? now : 1; }

void printInfo(Print& o) {
  uint32_t left = uploadLeftMs(millis());
  o.printf("web        %s, upload %s", listening ? "listening on port 80" : "off", left ? "unlocked" : "locked");
  if (left) o.printf(" for %lu s", (unsigned long)(left / 1000));
  o.println();
}

}  // namespace Web
