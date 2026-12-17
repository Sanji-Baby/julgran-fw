#include "settings.h"
#include <Arduino.h>
#include <Preferences.h>
#include <atomic>
#include "config.h"

namespace {
constexpr const char* NS = "julgran";
constexpr uint32_t SAVE_DELAY_MS = 3000;  // spare flash when the button is pressed repeatedly

Preferences prefs;
// Atomics: the OTA task reads the OTA settings, and the console (network task) sets them.
// Writing to NVS happens only in loop() (main task).
std::atomic<uint8_t> curEffect{0};
std::atomic<uint8_t> curBrightness{DEFAULT_BRIGHTNESS};
std::atomic<bool> curBeta{false};
std::atomic<bool> curAuto{true};
std::atomic<bool> dirty{false};
std::atomic<uint32_t> changedAt{0};

void markDirty() {
  changedAt = millis();
  dirty = true;
}
}  // namespace

namespace Settings {

void begin() {
  prefs.begin(NS, false);
  curEffect = prefs.getUChar("effect", 0);
  curBrightness = prefs.getUChar("bright", DEFAULT_BRIGHTNESS);
  curBeta = prefs.getBool("beta", false);
  curAuto = prefs.getBool("autoupd", true);
}

void loop(uint32_t now) {
  if (dirty && now - changedAt >= SAVE_DELAY_MS) {
    dirty = false;
    prefs.putUChar("effect", curEffect);
    prefs.putUChar("bright", curBrightness);
    prefs.putBool("beta", curBeta);
    prefs.putBool("autoupd", curAuto);
  }
}

uint8_t effect() { return curEffect; }
void setEffect(uint8_t value) {
  if (value != curEffect) {
    curEffect = value;
    markDirty();
  }
}

uint8_t brightness() { return curBrightness; }
void setBrightness(uint8_t value) {
  if (value != curBrightness) {
    curBrightness = value;
    markDirty();
  }
}

bool betaChannel() { return curBeta; }
void setBetaChannel(bool beta) {
  if (beta != curBeta) {
    curBeta = beta;
    markDirty();
  }
}

bool autoUpdate() { return curAuto; }
void setAutoUpdate(bool on) {
  if (on != curAuto) {
    curAuto = on;
    markDirty();
  }
}

void factoryReset() {
  prefs.clear();
  dirty = false;
  curEffect = 0;
  curBrightness = DEFAULT_BRIGHTNESS;
  curBeta = false;
  curAuto = true;
}

}  // namespace Settings
