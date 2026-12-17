// julgran-fw — firmware for the Julgran-PCB
//
// v1.0 so far: LED effects, power limit, button (short = next effect, 3 s = setup mode,
// 10 s = factory reset), settings in NVS, OTA rollback confirmation.
// Still to come: WiFi setup (AP + Improv), OTA pull from GitHub Pages, web UI.
//
// Rules: the tree must work with no WiFi ever configured, and loop() never blocks.

#include <Arduino.h>
#include "button.h"
#include "config.h"
#include "effects.h"
#include "health.h"
#include "leds.h"
#include "settings.h"
#include "status.h"

namespace {
uint8_t effect = 0;
uint32_t lastFrame = 0;

bool resetting = false;  // factory reset: blink red, restart once the button is released
uint32_t resetAt = 0;
constexpr uint32_t RESET_BLINK_MS = 2000;

void nextEffect() {
  effect = (effect + 1) % Effects::count();
  Settings::setEffect(effect);
  log_i("effect %u: %s", effect, Effects::name(effect));
}

void openSetupMode(uint32_t now) {
  // TODO(wifi): start the setup AP for SETUP_MODE_MS, keeping saved credentials.
  Status::set(StatusPattern::PulseBlue, now, SETUP_MODE_MS);
  log_i("setup mode for %lu min (AP not implemented yet)", SETUP_MODE_MS / 60000);
}

void startFactoryReset(uint32_t now) {
  Settings::factoryReset();  // TODO(wifi): also erase the WiFi credentials
  effect = 0;
  resetting = true;
  resetAt = now;
  Status::set(StatusPattern::BlinkRed, now);
  log_w("factory reset: settings cleared, restarting when the button is released");
}
}  // namespace

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);  // never stall when no terminal is open

  Settings::begin();
  effect = Settings::effect() % Effects::count();
  Leds::begin(Settings::brightness());
  Effects::begin();
  Button::begin();

  log_i("julgran-fw %s (build %d), effect %u: %s", FW_VERSION, FW_BUILD, effect,
        Effects::name(effect));
  Health::begin();
}

void loop() {
  uint32_t now = millis();

  switch (Button::poll(now)) {
    case ButtonEvent::Short:
      if (!resetting) nextEffect();
      break;
    case ButtonEvent::Setup:
      if (!resetting) openSetupMode(now);
      break;
    case ButtonEvent::FactoryReset:
      startFactoryReset(now);
      break;
    case ButtonEvent::None:
      break;
  }

  Settings::loop(now);
  Health::loop(now);

  // Restart only after the button is let go: GPIO9 low during a reset could land
  // the C3 in download mode instead of booting.
  if (resetting && now - resetAt >= RESET_BLINK_MS && !Button::isPressed()) {
    Serial.flush();
    ESP.restart();
  }

  if (now - lastFrame >= FRAME_MS) {
    lastFrame = now;
    if (resetting) {
      Effects::blinkAll(CRGB::Red, now - resetAt);
    } else {
      Effects::render(effect, now);
      Effects::holdOverlay(Button::heldMs(now));
    }
    Status::render(now);
    FastLED.show();
  }
}
