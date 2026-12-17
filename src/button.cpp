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
bool clickPending = false;  // one short click seen, waiting to see if a second follows
uint32_t clickAt = 0;       // release time of that click
bool secondPress = false;   // the current press started within the double-click gap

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
      // Second press soon enough after a click: this one completes a double-click.
      secondPress = clickPending && now - clickAt <= BTN_DOUBLE_GAP_MS;
    } else {
      uint32_t held = now - pressedAt;
      bool ignored = ignoreUntilRelease || resetFired;
      ignoreUntilRelease = false;
      if (!ignored) {
        if (held < BTN_SHORT_MAX_MS) {
          if (secondPress) {
            clickPending = secondPress = false;
            return ButtonEvent::Double;
          }
          clickPending = true;  // decide in BTN_DOUBLE_GAP_MS: single or double
          clickAt = now;
          return ButtonEvent::None;
        }
        if (held >= BTN_SETUP_MS) return ButtonEvent::Setup;
      }
    }
  }
  // A long press after a click: drop the click, the hold wins.
  if (clickPending && pressed && now - pressedAt >= BTN_SHORT_MAX_MS) clickPending = secondPress = false;
  // No second press in time: it was a single click.
  if (clickPending && !pressed && !secondPress && now - clickAt > BTN_DOUBLE_GAP_MS) {
    clickPending = false;
    return ButtonEvent::Short;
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
