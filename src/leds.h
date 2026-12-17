// leds.h — the shared pixel buffer and FastLED setup for all four chains
#pragma once
#include <FastLED.h>
#include "pixel_map.h"

// Tree pixels are leds[0 .. TREE_LEDS-1]; leds[IDX_STATUS] is the status LED.
#define TREE_LEDS IDX_STATUS

extern CRGB leds[NUM_LEDS];

namespace Leds {
void begin(uint8_t brightness);

// Frame statistics, to prove that networking never stalls the animation (console "info").
void frameShown(uint32_t now);  // call after each FastLED.show()
// Frames per second and the longest gap between two frames since the last call; resets both.
void takeStats(uint32_t now, uint32_t& fps, uint32_t& maxGapMs);
}
