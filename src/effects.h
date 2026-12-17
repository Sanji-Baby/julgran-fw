// effects.h — tree animations (leds[0 .. TREE_LEDS-1]) and button-hold feedback
#pragma once
#include <stdint.h>
#include <FastLED.h>

namespace Effects {
void begin();
uint8_t count();
const char* name(uint8_t index);
void render(uint8_t index, uint32_t now);

// Drawn over the effect while the button is held: blue fills the tree from the
// bottom up to 3 s (setup mode), then red fills over the blue up to 10 s (factory reset).
void holdOverlay(uint32_t heldMs);

// Whole tree in steady warm white (used to show a new brightness level).
void plainWarm();

// Whole tree blinking in one colour (used for the factory reset).
void blinkAll(CRGB color, uint32_t elapsedMs);
}
