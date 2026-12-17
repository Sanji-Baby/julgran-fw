#include "settings.h"
#include <Arduino.h>
#include <Preferences.h>
#include "config.h"

namespace {
constexpr const char* NS = "julgran";
constexpr uint32_t SAVE_DELAY_MS = 3000;  // spare flash when the button is pressed repeatedly

Preferences prefs;
uint8_t curEffect = 0;
uint8_t curBrightness = DEFAULT_BRIGHTNESS;
bool dirty = false;
uint32_t changedAt = 0;

void markDirty() {
  dirty = true;
  changedAt = millis();
}
}  // namespace

namespace Settings {

void begin() {
  prefs.begin(NS, false);
  curEffect = prefs.getUChar("effect", 0);
  curBrightness = prefs.getUChar("bright", DEFAULT_BRIGHTNESS);
}

void loop(uint32_t now) {
  if (dirty && now - changedAt >= SAVE_DELAY_MS) {
    prefs.putUChar("effect", curEffect);
    prefs.putUChar("bright", curBrightness);
    dirty = false;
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

void factoryReset() {
  prefs.clear();
  dirty = false;
  curEffect = 0;
  curBrightness = DEFAULT_BRIGHTNESS;
}

}  // namespace Settings
