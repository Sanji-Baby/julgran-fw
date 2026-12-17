#include "button.h"
#include <Arduino.h>
#include "config.h"

namespace {
bool rawLast = false;
uint32_t rawChangedAt = 0;
bool pressed = false;
uint32_t pressedAt = 0;
bool resetFired = false;
bool ignoreUntilRelease = false;

bool readRaw() { return digitalRead(PIN_BUTTON) == LOW; }
}  // namespace

namespace Button {

void begin() {
  pinMode(PIN_BUTTON, INPUT_PULLUP);  // external R11 pull-up too; GPIO9 is a plain input after boot
  rawLast = pressed = readRaw();
  // Still held from before boot: wait for a release before acting on it.
  ignoreUntilRelease = pressed;
}

ButtonEvent poll(uint32_t now) {
  bool raw = readRaw();
  if (raw != rawLast) {
    rawLast = raw;
    rawChangedAt = now;
  }
  if (raw != pressed && now - rawChangedAt >= BTN_DEBOUNCE_MS) {
    pressed = raw;
    if (pressed) {
      pressedAt = now;
      resetFired = false;
    } else {
      uint32_t held = now - pressedAt;
      bool ignored = ignoreUntilRelease || resetFired;
      ignoreUntilRelease = false;
      if (!ignored) {
        if (held < BTN_SHORT_MAX_MS) return ButtonEvent::Short;
        if (held >= BTN_SETUP_MS) return ButtonEvent::Setup;
      }
    }
  }
  if (pressed && !ignoreUntilRelease && !resetFired && now - pressedAt >= BTN_RESET_MS) {
    resetFired = true;
    return ButtonEvent::FactoryReset;
  }
  return ButtonEvent::None;
}

bool isPressed() { return pressed && !ignoreUntilRelease; }

uint32_t heldMs(uint32_t now) { return isPressed() ? now - pressedAt : 0; }

}  // namespace Button
