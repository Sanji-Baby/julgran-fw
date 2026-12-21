// leds.h — the shared pixel buffer and FastLED setup for all four chains
#pragma once
#include <FastLED.h>
#include "pixel_map.h"

// Tree pixels are leds[0 .. TREE_LEDS-1]; leds[IDX_STATUS] is the status LED.
#define TREE_LEDS IDX_STATUS

extern CRGB leds[NUM_LEDS];

namespace Leds {
void begin(uint8_t brightness);

// Call just before FastLED.show(). At a low master brightness FastLED rounds each channel
// down on its own (scale8), so a dim pixel loses its weaker channels one by one and changes
// colour: snow white (170,200,255) passes through (0,1,1), which looks green on these LEDs.
// A tree pixel whose significant channel (>= 1/4 of its strongest) would go dark while
// another stays lit is blacked out instead, so dim pixels go dark rather than change colour.
void hueSafe();

// Frame statistics, to prove that networking never stalls the animation (console "info").
void frameShown(uint32_t now, uint32_t showUs);  // call after each FastLED.show(), with its duration
// Frames per second, the longest gap between two frames and the longest FastLED.show() since
// the last call; resets them.
void takeStats(uint32_t now, uint32_t& fps, uint32_t& maxGapMs, uint32_t& maxShowUs);
}
