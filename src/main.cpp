// julgran-fw — firmware for the Julgran-PCB
//
// v1.0 so far: LED effects, power limit, button (click = next effect, double-click = next
// brightness level, 3 s = setup AP, 10 s = factory reset), settings in NVS, OTA rollback
// confirmation, WiFi (background connect, setup AP with captive portal, Improv over USB).
// Still to come: OTA pull from GitHub Pages, web UI.
//
// Rules: the tree must work with no WiFi ever configured, and loop() never blocks.
// All networking runs in its own task (net.cpp), so it can never stall the animation.

#include <Arduino.h>
#include "button.h"
#include "config.h"
#include "effects.h"
#include "health.h"
#include "leds.h"
#include "net.h"
#include "settings.h"
#include "status.h"

namespace {
uint8_t effect = 0;
uint32_t lastFrame = 0;

bool resetting = false;  // factory reset: blink red, restart once the button is released
uint32_t resetAt = 0;
constexpr uint32_t RESET_BLINK_MS = 2000;
constexpr uint32_t RESET_MAX_WAIT_MS = 15000;  // restart even if the WiFi erase hangs
constexpr uint32_t ONLINE_FLASH_MS = 3000;     // status LED green after coming online

const uint8_t LEVELS[] = BRIGHTNESS_LEVELS;
constexpr uint8_t NUM_LEVELS = sizeof(LEVELS);
uint32_t levelShownAt = 0;
bool levelShowing = false;

void nextEffect() {
  effect = (effect + 1) % Effects::count();
  Settings::setEffect(effect);
  log_i("effect %u: %s", effect, Effects::name(effect));
}

// Next level above the current brightness, wrapping from max back to the lowest.
// A brightness set elsewhere (web UI later) that sits between levels goes to the next one up.
void nextBrightness(uint32_t now) {
  uint8_t cur = Settings::brightness();
  uint8_t next = LEVELS[0];
  for (uint8_t k = 0; k < NUM_LEVELS; k++) {
    if (LEVELS[k] > cur) {
      next = LEVELS[k];
      break;
    }
  }
  Settings::setBrightness(next);
  FastLED.setBrightness(next);
  levelShowing = true;
  levelShownAt = now;
  log_i("brightness %u/255", next);
}

void startFactoryReset(uint32_t now) {
  Settings::factoryReset();
  Net::requestErase();
  effect = 0;
  resetting = true;
  resetAt = now;
  log_w("factory reset: settings cleared, erasing WiFi, restarting when the button is released");
}

StatusPattern wantedStatus(uint32_t now) {
  if (resetting) return StatusPattern::BlinkRed;
  // "Just connected" wins over the setup pulse: connecting usually happens through the AP.
  uint32_t since = Net::onlineSince();
  if (Net::state() == Net::State::Online && since && now - since < ONLINE_FLASH_MS) return StatusPattern::Green;
  if (Net::portalActive()) return StatusPattern::PulseBlue;
  return StatusPattern::Off;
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
  Net::begin();  // LEDs are already running; WiFi comes up in the background
  log_i("hostname %s", Net::hostname());
}

void loop() {
  uint32_t now = millis();

  switch (Button::poll(now)) {
    case ButtonEvent::Short:
      if (!resetting) nextEffect();
      break;
    case ButtonEvent::Double:
      if (!resetting) nextBrightness(now);
      break;
    case ButtonEvent::Setup:
      if (!resetting) Net::requestSetup();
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
  if (resetting && now - resetAt >= RESET_BLINK_MS && !Button::isPressed() &&
      (Net::eraseDone() || now - resetAt >= RESET_MAX_WAIT_MS)) {
    Serial.flush();
    ESP.restart();
  }

  if (now - lastFrame >= FRAME_MS) {
    lastFrame = now;
    if (resetting) {
      Effects::blinkAll(CRGB::Red, now - resetAt);
    } else {
      if (levelShowing && now - levelShownAt >= BRIGHTNESS_SHOW_MS) levelShowing = false;
      if (levelShowing) Effects::plainWarm();  // shows the new brightness level clearly
      else Effects::render(effect, now);
      Effects::holdOverlay(Button::heldMs(now));
    }
    StatusPattern want = wantedStatus(now);
    if (Status::current(now) != want) Status::set(want, now);
    Status::render(now);
    FastLED.show();
  }

  // Give the network task (same priority) and the idle task the CPU for a moment.
  // 1 ms, so the loop still runs ~1000 times a second.
  vTaskDelay(1);
}
