// effects.h — tree animations (leds[0 .. TREE_LEDS-1]) and button-hold feedback
#pragma once
#include <stdint.h>
#include <FastLED.h>

namespace Effects {
void begin();
uint8_t count();
const char* name(uint8_t index);
// speedPct: SPEED_MIN..SPEED_MAX, 100 = normal (the effects run on their own clock).
// density: 0..255, how many pixels sparkle or glow at once; DEFAULT_DENSITY = the original look.
// coverage: COVERAGE_MIN..255, share of the garland and ball pixels that may light at all
// (255 = all, 128 = every other along each line, 64 = every fourth); stars are not masked.
// shuffle: which of them light wanders every few seconds; the share per group stays the same.
void render(uint8_t index, uint32_t now, uint16_t speedPct, uint8_t density, uint8_t coverage, bool shuffle);
bool usesDensity(uint8_t index);  // whether density changes this effect (web UI shows the slider)

// Drawn over the effect while the button is held: blue fills the tree from the
// bottom up to 3 s (setup mode), then red fills over the blue up to 10 s (factory reset).
void holdOverlay(uint32_t heldMs);

// Whole tree in steady warm white (used to show a new brightness level).
void plainWarm();

// Test picture (console "still on"): the whole tree steady warm white instead of the effect,
// to tell a transmission glitch from the stepping of a slow fade at low brightness.
void setStill(bool on);
bool still();

// OTA progress: green fills the tree from the bottom up (percent 0..100); the top star
// breathes green so the tree visibly works even at 0 %.
void otaProgress(uint8_t percent, uint32_t now);

// Whole tree blinking in one colour (used for the factory reset).
void blinkAll(CRGB color, uint32_t elapsedMs);
}
