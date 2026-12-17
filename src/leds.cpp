#include "leds.h"
#include "config.h"

CRGB leds[NUM_LEDS];

namespace Leds {

void begin(uint8_t brightness) {
  // The C3 has only 2 RMT TX channels for these 4 outputs; FastLED's RMT5 driver
  // shares them in turn. Check on hardware that all 4 chains light up without
  // flicker while WiFi is active (test list in docs/firmware-plan.md).
  FastLED.addLeds<WS2812B, PIN_CHAIN_A, LED_COLOR_ORDER>(leds + OFS_CHAIN_A, LEN_CHAIN_A);
  FastLED.addLeds<WS2812B, PIN_CHAIN_B, LED_COLOR_ORDER>(leds + OFS_CHAIN_B, LEN_CHAIN_B);
  FastLED.addLeds<WS2812B, PIN_STARS, LED_COLOR_ORDER>(leds + OFS_STARS, LEN_STARS);
  FastLED.addLeds<WS2812B, PIN_STATUS, LED_COLOR_ORDER>(leds + IDX_STATUS, 1);
  FastLED.setMaxPowerInVoltsAndMilliamps(POWER_VOLTS, POWER_LIMIT_MA);
  FastLED.setBrightness(brightness);
  FastLED.clear(true);
}

namespace {
volatile uint32_t frames = 0, lastFrameAt = 0, maxGap = 0, statsFrom = 0;
}

void frameShown(uint32_t now) {
  if (lastFrameAt && now - lastFrameAt > maxGap) maxGap = now - lastFrameAt;
  lastFrameAt = now;
  frames = frames + 1;
}

void takeStats(uint32_t now, uint32_t& fps, uint32_t& maxGapMs) {
  uint32_t span = now - statsFrom;
  fps = span ? (uint64_t)frames * 1000 / span : 0;
  maxGapMs = maxGap;
  frames = 0;
  maxGap = 0;
  statsFrom = now;
}

}  // namespace Leds
