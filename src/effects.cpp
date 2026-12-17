#include "effects.h"
#include <esp_random.h>
#include "config.h"
#include "leds.h"

using fl::dim8_video;  // FastLED 3.10 keeps the lib8tion helpers in namespace fl

namespace {

const CRGB WARM(255, 147, 41);   // candle-like warm white
const CRGB GOLD(255, 170, 0);
const CRGB COOL(170, 200, 255);  // snow white
const CRGB BALL_COLORS[] = {CRGB::Red, GOLD, CRGB::Green, CRGB::Blue, CRGB(200, 0, 160)};
constexpr uint8_t NUM_BALL_COLORS = sizeof(BALL_COLORS) / sizeof(BALL_COLORS[0]);

// Height range of the tree pixels in PIXEL_Y (0..255), for bottom-to-top fills.
constexpr uint8_t Y_LOW = 40;
constexpr uint8_t Y_HIGH = 240;

uint8_t phase[TREE_LEDS];    // per-pixel random offset so pixels don't move in lockstep
uint8_t sparkle[TREE_LEDS];  // glitter state

bool isBall(uint8_t i) { return PIXEL_KIND[i] == PK_BIG_BALL || PIXEL_KIND[i] == PK_SMALL_BALL; }

CRGB scaled(CRGB c, uint8_t level) {
  c.nscale8_video(level);
  return c;
}

// Star pixels: steady, and now and then one twinkles (instant on, ~0.25 s fade). Slow
// fades are avoided on the stars on purpose: at master brightness 16 a channel has only
// ~16 levels, so a slow fade moves in visible steps that look like flicker on these tiny
// LEDs (seen on the first board, 2026-12-17). A fast fade hides the steps.
// Call once per frame; returns 0..255 (0 = no twinkle). Uses sparkle[] like glitter.
uint8_t starTwinkle(uint8_t i) {
  if (sparkle[i] == 0 && random16() < 100) sparkle[i] = 255;  // ~0.1/s per pixel, ~3/s over all stars
  uint8_t v = sparkle[i];
  sparkle[i] = qsub8(sparkle[i], 16);  // 16 frames at ~60 fps
  return v;
}

// 1. Klassisk: warm garlands that breathe, red and gold balls, golden stars that twinkle.
void classic(uint32_t t) {
  for (uint8_t i = 0; i < TREE_LEDS; i++) {
    switch (PIXEL_KIND[i]) {
      case PK_GARLAND:
        leds[i] = scaled(WARM, 140 + scale8(sin8(t / 12 + phase[i]), 115));
        break;
      case PK_BIG_BALL:
        leds[i] = CRGB::Red;
        break;
      case PK_SMALL_BALL:
        leds[i] = phase[i] & 1 ? GOLD : CRGB::Red;
        break;
      case PK_STAR:
        leds[i] = blend(scaled(GOLD, 170), CRGB(255, 230, 150), starTwinkle(i));
        break;
      default:  // PK_MAINSTAR
        leds[i] = scaled(WARM, beatsin8(8, 190, 255));
        break;
    }
  }
}

// 2. Färgglad: multicoloured balls that change now and then, light running along each
// garland, and a bright point circling each star.
void colorful(uint32_t t) {
  for (uint8_t i = 0; i < TREE_LEDS; i++) {
    if (isBall(i)) leds[i] = BALL_COLORS[(phase[i] + t / 4000) % NUM_BALL_COLORS];
  }
  for (uint8_t g = 0; g < NUM_GARLANDS; g++) {
    uint8_t len = GARLAND_LEN[g];
    uint8_t head = (t / 140 + g * 3) % (len + 3);  // +3: short pause before the next run
    for (uint8_t k = 0; k < len; k++) {
      uint8_t d = head >= k ? head - k : 255;
      leds[GARLANDS[g][k]] = d == 0 ? CRGB::White : d == 1 ? WARM : scaled(WARM, 50);
    }
  }
  for (uint8_t s = 0; s < 6; s++) {
    uint8_t pos = (t / 110 + s) % 5;
    CRGB c = CHSV(s * 42 + t / 60, 220, 255);
    for (uint8_t k = 0; k < 5; k++) leds[STARS[s][k]] = k == pos ? c : scaled(c, 40);
  }
  leds[IDX_MAINSTAR] = CHSV(t / 30, 160, 255);
}

// 3. Regnbåge: a rainbow rising up the tree.
void rainbow(uint32_t t) {
  for (uint8_t i = 0; i < TREE_LEDS; i++) leds[i] = CHSV(PIXEL_Y[i] - t / 16, 240, 255);
}

// 4. Glitter: dim warm tree with random white sparkles.
void glitter(uint32_t t) {
  (void)t;
  for (uint8_t i = 0; i < TREE_LEDS; i++) {
    if (sparkle[i] == 0 && random8() < 4) sparkle[i] = 255;
    leds[i] = blend(scaled(WARM, 45), CRGB::White, sparkle[i]);
    sparkle[i] = qsub8(sparkle[i], 10);
  }
  leds[IDX_MAINSTAR] = CRGB::White;
}

// 5. Snöfall: cool white bands drifting down; stars and top star twinkle white.
void snowfall(uint32_t t) {
  for (uint8_t i = 0; i < TREE_LEDS; i++) {
    uint8_t v = sin8(PIXEL_Y[i] * 3 + t / 6);
    leds[i] = scaled(COOL, qadd8(dim8_video(v), 12));
  }
  for (uint8_t i = OFS_STARS; i < OFS_STARS + LEN_STARS; i++)
    leds[i] = blend(scaled(COOL, 120), CRGB::White, starTwinkle(i));
  leds[IDX_MAINSTAR] = CRGB::White;
}

struct Effect {
  const char* name;
  void (*render)(uint32_t t);
};

const Effect EFFECTS[] = {
    {"Klassisk", classic}, {"Färgglad", colorful}, {"Regnbåge", rainbow},
    {"Glitter", glitter},  {"Snöfall", snowfall},
};
constexpr uint8_t NUM_EFFECTS = sizeof(EFFECTS) / sizeof(EFFECTS[0]);

uint8_t fillLevel(uint32_t ms, uint32_t from, uint32_t to) {
  if (ms <= from) return Y_LOW;
  if (ms >= to) return Y_HIGH;
  return Y_LOW + (uint32_t)(Y_HIGH - Y_LOW) * (ms - from) / (to - from);
}

}  // namespace

namespace Effects {

void begin() {
  random16_add_entropy(esp_random());
  for (uint8_t i = 0; i < TREE_LEDS; i++) phase[i] = random8();
}

uint8_t count() { return NUM_EFFECTS; }

const char* name(uint8_t index) { return EFFECTS[index % NUM_EFFECTS].name; }

void render(uint8_t index, uint32_t now) { EFFECTS[index % NUM_EFFECTS].render(now); }

void holdOverlay(uint32_t heldMs) {
  if (heldMs < BTN_SHORT_MAX_MS) return;
  bool resetPhase = heldMs >= BTN_SETUP_MS;
  uint8_t level = resetPhase ? fillLevel(heldMs, BTN_SETUP_MS, BTN_RESET_MS)
                             : fillLevel(heldMs, BTN_SHORT_MAX_MS, BTN_SETUP_MS);
  CRGB fill = resetPhase ? CRGB::Red : CRGB::Blue;
  CRGB rest = resetPhase ? CRGB::Blue : CRGB::Black;
  for (uint8_t i = 0; i < TREE_LEDS; i++) leds[i] = PIXEL_Y[i] <= level ? fill : rest;
}

void plainWarm() { fill_solid(leds, TREE_LEDS, WARM); }

namespace {
volatile bool stillOn = false;  // set by the console (network task)
}
void setStill(bool on) { stillOn = on; }
bool still() { return stillOn; }

void otaProgress(uint8_t percent, uint32_t now) {
  if (percent > 100) percent = 100;
  uint8_t level = Y_LOW + (uint32_t)(Y_HIGH - Y_LOW) * percent / 100;
  for (uint8_t i = 0; i < TREE_LEDS; i++) leds[i] = PIXEL_Y[i] <= level ? CRGB::Green : CRGB::Black;
  if (percent < 100) leds[IDX_MAINSTAR] = scaled(CRGB::Green, 60 + scale8(sin8(now / 8), 195));
}

void blinkAll(CRGB color, uint32_t elapsedMs) {
  fill_solid(leds, TREE_LEDS, (elapsedMs / 250) % 2 ? CRGB::Black : color);
}

}  // namespace Effects
