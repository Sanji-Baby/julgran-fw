#include "net.h"

#include <Arduino.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <esp_mac.h>
#include <improv.h>

#include <atomic>
#include <string>
#include <vector>

#include "config.h"
#include "console.h"
#include "web.h"

namespace {

using Net::State;

WiFiManager wm;
char host[16];          // julgran-xxxx (mDNS / DHCP hostname)
char apName[16];        // Julgran-XXXX (setup AP)
char portalHtml[400];   // status line on the portal's start page

// Shared with the main task
std::atomic<State> st{State::NoCredentials};
std::atomic<bool> portalOn{false};
std::atomic<bool> setupRequested{false};
std::atomic<bool> eraseRequested{false};
std::atomic<bool> erased{false};
std::atomic<uint32_t> onlineAt{0};

// Network task only
uint32_t connectStartedAt = 0;
uint32_t retryAt = 0;
uint32_t portalUntil = 0;
bool portalOpenedOffline = false;  // portal opened without a connection: close it soon after one appears
bool savedViaPortal = false;       // WiFiManager saved new credentials and connected with them
bool mdnsStarted = false;

bool connected() { return WiFi.status() == WL_CONNECTED; }
bool reached(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }

void makeIdentity() {
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  snprintf(host, sizeof host, "julgran-%02x%02x", mac[4], mac[5]);
  snprintf(apName, sizeof apName, "Julgran-%02X%02X", mac[4], mac[5]);
}

// ---------- station (home WiFi) ----------

void goOnline(uint32_t now) {
  st = State::Online;
  onlineAt = now ? now : 1;
  if (!mdnsStarted) {
    mdnsStarted = MDNS.begin(host);
    if (mdnsStarted) MDNS.addService("http", "tcp", 80);
  }
  log_i("online: '%s', IP %s, http://%s.local", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(), host);
}

void startConnect(uint32_t now) {
  st = State::Connecting;
  connectStartedAt = now;
  WiFi.begin();  // saved credentials
  log_i("connecting to saved WiFi '%s'", WiFi.SSID().c_str());
}

void goOffline(uint32_t now) {
  WiFi.disconnect();  // stop trying until the next retry; keeps the credentials
  st = wm.getWiFiIsSaved() ? State::Offline : State::NoCredentials;
  retryAt = now + STA_RETRY_MS;
}

void stationLoop(uint32_t now) {
  bool up = connected();
  switch (st.load()) {
    case State::NoCredentials:
      if (up) goOnline(now);
      else if (wm.getWiFiIsSaved()) startConnect(now);
      break;
    case State::Connecting:
      if (up) {
        goOnline(now);
      } else if (now - connectStartedAt >= STA_CONNECT_TIMEOUT_MS) {
        goOffline(now);
        log_w("WiFi not reachable, next try in %lu min", STA_RETRY_MS / 60000);
      }
      break;
    case State::Online:
      if (!up) {  // the core's auto-reconnect is already on it; give it the usual time
        st = State::Connecting;
        connectStartedAt = now;
        log_w("WiFi lost, reconnecting");
      }
      break;
    case State::Offline:
      if (up) goOnline(now);
      else if (reached(now, retryAt)) startConnect(now);
      break;
  }
}

// ---------- setup AP + captive portal (WiFiManager) ----------

void htmlEscape(const char* in, char* out, size_t outSize) {
  size_t n = 0;
  for (; *in && n + 6 < outSize; in++) {
    const char* rep = nullptr;
    switch (*in) {
      case '<': rep = "&lt;"; break;
      case '>': rep = "&gt;"; break;
      case '&': rep = "&amp;"; break;
      case '"': rep = "&quot;"; break;
      case '\'': rep = "&#39;"; break;
    }
    if (rep) {
      while (*rep) out[n++] = *rep++;
    } else {
      out[n++] = *in;
    }
  }
  out[n] = 0;
}

void updatePortalHtml() {
  if (connected()) {
    char ssid[200];
    htmlEscape(WiFi.SSID().c_str(), ssid, sizeof ssid);
    String ip = WiFi.localIP().toString();
    snprintf(portalHtml, sizeof portalHtml,
             "<p>Granen <b>%s</b> är ansluten till <b>%s</b>.<br>"
             "Öppna <a href='http://%s/'>http://%s</a> eller http://%s.local</p>",
             host, ssid, ip.c_str(), ip.c_str(), host);
  } else {
    snprintf(portalHtml, sizeof portalHtml,
             "<p>Granen <b>%s</b>. Tryck <b>Välj WiFi</b> och välj ditt nätverk (2,4 GHz).</p>", host);
  }
}

void setupWifiManager() {
  wm.setDebugOutput(false);
  wm.setConfigPortalBlocking(false);
  wm.setDisableConfigPortal(false);  // keep the AP after a save; we close it ourselves
  wm.setConfigPortalTimeout(0);      // our own deadlines (portalUntil)
  wm.setConnectTimeout(STA_CONNECT_TIMEOUT_MS / 1000);
  wm.setHostname(host);
  wm.setTitle("Julgran");
  wm.setShowInfoErase(false);
  wm.setShowInfoUpdate(false);
  static const char* menu[] = {"custom", "wifi", "info"};
  wm.setMenu(menu, 3);
  wm.setCustomMenuHTML(portalHtml);
  wm.setSaveConfigCallback([] { savedViaPortal = true; });  // called after a save that connected

  // Runs before WiFiManager adds its own pages; the first handler for a path wins.
  // Block firmware upload and credential erase from the open AP: firmware only comes
  // via OTA, USB, or (later) the web UI shortly after a button press on the tree.
  wm.setWebServerCallback([] {
    auto deny = [] { wm.server->send(403, "text/plain", "Inte tillåtet"); };
    wm.server->on("/update", HTTP_ANY, deny);
    wm.server->on("/u", HTTP_ANY, deny, [] {});
    wm.server->on("/erase", HTTP_ANY, deny);
  });
}

void openPortal(uint32_t now, uint32_t duration) {
  uint32_t until = now + duration;
  if (portalOn) {
    if ((int32_t)(until - portalUntil) > 0) portalUntil = until;
    log_i("setup AP extended, %lu min left", duration / 60000);
    return;
  }
  portalOpenedOffline = !connected();
  savedViaPortal = false;
  updatePortalHtml();
  Web::stop();                   // the portal needs port 80; the web UI comes back when it closes
  wm.startConfigPortal(apName);  // open network; returns at once (non-blocking)
  portalOn = wm.getConfigPortalActive();
  portalUntil = until;
  log_i("setup AP '%s' open for %lu min", apName, duration / 60000);
}

void closePortal(const char* why) {
  if (!portalOn) return;
  wm.stopConfigPortal();  // also restores STA mode
  portalOn = false;
  log_i("setup AP closed (%s)", why);
  uint32_t now = millis();
  if (connected()) {
    if (st != State::Online) goOnline(now);
  } else {
    st = wm.getWiFiIsSaved() ? State::Offline : State::NoCredentials;
    retryAt = now;  // station loop connects right away if something is saved
  }
}

void portalLoop(uint32_t now) {
  wm.process();
  bool up = connected();
  if (up && st != State::Online) goOnline(now);
  if (!up && st == State::Online) st = State::Connecting;
  if (up && (portalOpenedOffline || savedViaPortal)) {
    // The job is done (connected, or new WiFi saved and working): leave the AP up just
    // long enough for the save page to reload and show the result, then close it.
    portalOpenedOffline = savedViaPortal = false;
    if ((int32_t)(portalUntil - (now + PORTAL_LINGER_MS)) > 0) portalUntil = now + PORTAL_LINGER_MS;
    log_i("connected via setup AP, closing it in %lu s", PORTAL_LINGER_MS / 1000);
  }
  static uint32_t htmlAt = 0;
  if (now - htmlAt >= 1000) {
    htmlAt = now;
    updatePortalHtml();
  }
  if (reached(now, portalUntil)) closePortal("time is up");
}

// ---------- Improv over USB serial (ESP Web Tools) ----------

uint8_t imBuf[300];
size_t imPos = 0;

void imSend(uint8_t type, const uint8_t* data, size_t len) {
  if (len > 255) return;
  uint8_t frame[6 + 3 + 255 + 2];
  size_t n = 0;
  memcpy(frame, "IMPROV", 6);
  n = 6;
  frame[n++] = improv::IMPROV_SERIAL_VERSION;
  frame[n++] = type;
  frame[n++] = (uint8_t)len;
  memcpy(frame + n, data, len);
  n += len;
  uint8_t sum = 0;
  for (size_t i = 0; i < n; i++) sum += frame[i];
  frame[n++] = sum;
  frame[n++] = '\n';
  Serial.write(frame, n);  // one write, so log lines from other tasks can't split it
}

void imState(improv::State s) {
  uint8_t d = s;
  imSend(improv::TYPE_CURRENT_STATE, &d, 1);
}

void imError(improv::Error e) {
  uint8_t d = e;
  imSend(improv::TYPE_ERROR_STATE, &d, 1);
}

void imRpc(improv::Command c, const std::vector<std::string>& datum) {
  std::vector<uint8_t> v = improv::build_rpc_response(c, datum, false);
  imSend(improv::TYPE_RPC_RESPONSE, v.data(), v.size());
}

// The URL ESP Web Tools shows as "Visit device": the web UI. The IP, not the .local name,
// because Android does not always resolve .local.
std::vector<std::string> deviceUrl() {
  if (!connected()) return {};
  return {std::string("http://") + WiFi.localIP().toString().c_str() + "/"};
}

void imScan() {
  closePortal("USB setup");
  if (!connected()) goOffline(millis());  // a pending STA attempt makes the scan fail
  int n = WiFi.scanNetworks();          // blocks a few seconds (this task only)
  std::vector<std::string> seen;
  for (int i = 0; i < n; i++) {
    std::string ssid = WiFi.SSID(i).c_str();
    bool dup = ssid.empty();
    for (auto& s : seen) dup = dup || s == ssid;
    if (dup) continue;
    seen.push_back(ssid);
    imRpc(improv::GET_WIFI_NETWORKS,
          {ssid, std::to_string(WiFi.RSSI(i)), WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "NO" : "YES"});
  }
  imRpc(improv::GET_WIFI_NETWORKS, {});  // end of list
  WiFi.scanDelete();
  if (n < 0) log_w("WiFi scan failed (%d)", n);
}

void imConnect(const std::string& ssid, const std::string& pass) {
  closePortal("USB setup");
  imState(improv::STATE_PROVISIONING);
  WiFi.disconnect();
  vTaskDelay(pdMS_TO_TICKS(100));
  WiFi.persistent(true);
  WiFi.begin(ssid.c_str(), pass.c_str());  // saved even if it fails (like the portal)
  uint32_t t0 = millis();
  while (!connected() && millis() - t0 < IMPROV_CONNECT_TIMEOUT_MS) vTaskDelay(pdMS_TO_TICKS(100));
  if (connected()) {
    goOnline(millis());
    imState(improv::STATE_PROVISIONED);
    imRpc(improv::WIFI_SETTINGS, deviceUrl());
  } else {
    log_w("Improv: could not connect to '%s'", ssid.c_str());
    goOffline(millis());
    imError(improv::ERROR_UNABLE_TO_CONNECT);
    imState(improv::STATE_AUTHORIZED);
  }
}

bool imCommand(improv::ImprovCommand cmd) {
  switch (cmd.command) {
    case improv::GET_CURRENT_STATE:
      if (connected()) {
        imState(improv::STATE_PROVISIONED);
        imRpc(improv::GET_CURRENT_STATE, deviceUrl());
      } else {
        imState(improv::STATE_AUTHORIZED);
      }
      return true;
    case improv::GET_DEVICE_INFO:
      imRpc(improv::GET_DEVICE_INFO, {"julgran-fw", FW_VERSION, "ESP32-C3", host});
      return true;
    case improv::GET_WIFI_NETWORKS:
      imScan();
      return true;
    case improv::WIFI_SETTINGS:
      imConnect(cmd.ssid, cmd.password);
      return true;
    default:
      imError(improv::ERROR_UNKNOWN_RPC);
      return false;
  }
}

// Bytes outside an Improv frame are collected into text lines for the console.
char conLine[64];
size_t conLen = 0;

void consoleByte(uint8_t b) {
  if (b == '\n' || b == '\r') {
    conLine[conLen] = 0;
    if (conLen) Console::line(conLine, Serial);
    conLen = 0;
  } else if (b >= ' ' && b < 0x7f && conLen < sizeof conLine - 1) {
    conLine[conLen++] = b;
  }
}

void improvLoop() {
  while (Serial.available() > 0) {
    uint8_t b = Serial.read();
    if (improv::parse_improv_serial_byte(imPos, b, imBuf, imCommand, [](improv::Error e) { imError(e); })) {
      imBuf[imPos++] = b;
      // header(6) + version + type + length + data + checksum: packet complete, start over
      if ((imPos > 8 && imPos >= 10u + imBuf[8]) || imPos >= sizeof imBuf) imPos = 0;
    } else {
      if (imPos == 0) consoleByte(b);  // not the start of a frame: console text
      imPos = 0;
    }
  }
}

// ---------- task ----------

void handleRequests(uint32_t now) {
  if (eraseRequested.exchange(false)) {
    closePortal("factory reset");
    wm.resetSettings();  // STA off and stored credentials erased
    st = State::NoCredentials;
    erased = true;
    log_w("WiFi credentials erased");
  }
  if (setupRequested.exchange(false) && !erased) openPortal(now, SETUP_MODE_MS);
}

void netTask(void*) {
  WiFi.setHostname(host);
  WiFi.mode(WIFI_STA);
  setupWifiManager();
  Web::begin();

  uint32_t now = millis();
  if (wm.getWiFiIsSaved()) {
    startConnect(now);
  } else {
    st = State::NoCredentials;
    openPortal(now, BOOT_SETUP_MS);
  }

  for (;;) {
    now = millis();
    improvLoop();
    handleRequests(now);
    if (!erased) {
      if (portalOn) {
        portalLoop(now);
      } else {
        stationLoop(now);
        Web::start();  // also right after the portal closed
        Web::loop();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

}  // namespace

namespace Net {

void begin() {
  makeIdentity();
  xTaskCreate(netTask, "net", 10240, nullptr, 1, nullptr);
}

void requestSetup() { setupRequested = true; }
void requestErase() { eraseRequested = true; }
bool eraseDone() { return erased; }

State state() { return st; }
bool portalActive() { return portalOn; }
uint32_t onlineSince() { return onlineAt; }
const char* hostname() { return host; }

}  // namespace Net

// Runs in the network task (console lines are read there), so the WiFi calls are safe.
void Console::printNetInfo(Print& out) {
  static const char* const NAMES[] = {"no WiFi saved", "connecting", "online", "offline"};
  out.printf("wifi       %s, saved '%s'%s\n", NAMES[(int)st.load()], wm.getWiFiSSID(true).c_str(),
             portalOn ? ", setup AP open" : "");
  if (connected())
    out.printf("wifi       IP %s, RSSI %d dBm, http://%s.local\n", WiFi.localIP().toString().c_str(),
               WiFi.RSSI(), host);
}
