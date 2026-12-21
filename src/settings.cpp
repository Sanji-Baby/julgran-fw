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
std::atomic<uint16_t> curSpeed{DEFAULT_SPEED};
std::atomic<uint8_t> curDensity{DEFAULT_DENSITY};
std::atomic<uint8_t> curCoverage{DEFAULT_COVERAGE};
std::atomic<bool> curShuffle{false};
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
  // Added in 1.1.0: absent on trees that updated from 1.0.x (isKey first, or Preferences
  // logs an error for the missing key on every boot).
  uint16_t sp = prefs.isKey("speed") ? prefs.getUShort("speed", DEFAULT_SPEED) : DEFAULT_SPEED;
  curSpeed = sp < SPEED_MIN || sp > SPEED_MAX ? DEFAULT_SPEED : sp;
  curDensity = prefs.isKey("density") ? prefs.getUChar("density", DEFAULT_DENSITY) : DEFAULT_DENSITY;
  uint8_t cov = prefs.isKey("cover") ? prefs.getUChar("cover", DEFAULT_COVERAGE) : DEFAULT_COVERAGE;
  curCoverage = cov < COVERAGE_MIN ? COVERAGE_MIN : cov;
  curShuffle = prefs.isKey("shuffle") && prefs.getBool("shuffle", false);  // added in 1.1.2
}

void loop(uint32_t now) {
  if (dirty && now - changedAt >= SAVE_DELAY_MS) {
    dirty = false;
    prefs.putUChar("effect", curEffect);
    prefs.putUChar("bright", curBrightness);
    prefs.putUShort("speed", curSpeed);
    prefs.putUChar("density", curDensity);
    prefs.putUChar("cover", curCoverage);
    prefs.putBool("shuffle", curShuffle);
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

uint16_t speed() { return curSpeed; }
void setSpeed(uint16_t value) {
  if (value != curSpeed) {
    curSpeed = value;
    markDirty();
  }
}

uint8_t density() { return curDensity; }
void setDensity(uint8_t value) {
  if (value != curDensity) {
    curDensity = value;
    markDirty();
  }
}

uint8_t coverage() { return curCoverage; }
void setCoverage(uint8_t value) {
  if (value != curCoverage) {
    curCoverage = value;
    markDirty();
  }
}

bool shuffle() { return curShuffle; }
void setShuffle(bool on) {
  if (on != curShuffle) {
    curShuffle = on;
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
  curSpeed = DEFAULT_SPEED;
  curDensity = DEFAULT_DENSITY;
  curCoverage = DEFAULT_COVERAGE;
  curShuffle = false;
  curBeta = false;
  curAuto = true;
}

}  // namespace Settings
