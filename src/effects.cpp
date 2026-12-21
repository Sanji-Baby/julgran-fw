#include "effects.h"
#include <esp_random.h>
#include <string.h>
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

// Tweaks for the current frame, set by render(): speed in % (100 = normal) and quantity
// (density, 0..255, DEFAULT_DENSITY = the original look). vdt = effect-clock ms this frame.
uint16_t gSpeed = DEFAULT_SPEED;
uint8_t gDensity = DEFAULT_DENSITY;
uint32_t gVdt = FRAME_MS;

// Coverage ("Tända lampor"): which garland and ball pixels may light at all. Each pixel
// gets a rank from its position k in its group (garland line, big balls, solo balls):
// the bit-reversed k, so lowering coverage drops pixels evenly. Coverage 128 keeps
// k = 0, 2, 4, ... (every other), 64 keeps k = 0, 4, 8, ... (every fourth). Stars and the
// top star are in no group and always show (their twinkles follow density instead).
//
// Shuffle ("Slumpa", 1.1.2): each group's positions are rotated by an offset (mod the group
// length) that changes every few seconds of effect time, so which lamps light wanders while
// the number lit per group stays the same. Without it the offset is 0 (the 1.1.1 look).
// A pixel that goes on or off fades in FADE_MS (real time) on a squared curve, so it looks
// like a fade to the eye rather than a jump; Leds::hueSafe() keeps its colour at the dim end.
constexpr uint8_t NO_GROUP = 0xFF;
constexpr uint8_t NUM_GROUPS = NUM_GARLANDS + 2;
constexpr uint32_t SWAP_MIN_MS = 3000;  // effect-clock ms between swaps of one group
constexpr uint32_t SWAP_MAX_MS = 6000;
constexpr uint32_t FADE_MS = 450;
constexpr uint8_t FADE_FLOOR = 2;  // lowest output level of a main channel while fading

struct Group {
  const uint8_t* px;
  uint8_t len;
  uint8_t off;      // rotation while shuffling
  uint32_t nextAt;  // effect-clock ms of the next swap
};
Group groups[NUM_GROUPS];
uint8_t groupOf[TREE_LEDS];  // NO_GROUP for the stars and the top star
uint8_t posOf[TREE_LEDS];
bool lit[TREE_LEDS];      // target this frame (set in render() before the effect runs)
uint8_t mask[TREE_LEDS];  // fade level 0..255 towards lit[]
bool maskReady = false;
uint8_t gCoverage = DEFAULT_COVERAGE;

bool shown(uint8_t i) { return lit[i]; }

uint8_t reverse8(uint8_t b) {
  b = (b & 0xF0) >> 4 | (b & 0x0F) << 4;
  b = (b & 0xCC) >> 2 | (b & 0x33) << 2;
  return (b & 0xAA) >> 1 | (b & 0x55) << 1;
}

bool litAt(const Group& g, uint8_t k, uint8_t off) { return reverse8((k + off) % g.len) < gCoverage; }

void addGroup(uint8_t n, const uint8_t* px, uint8_t len) {
  groups[n] = {px, len, 0, 0};
  for (uint8_t k = 0; k < len; k++) {
    groupOf[px[k]] = n;
    posOf[px[k]] = k;
  }
}

// A new offset that changes which lamps of the group light at the current coverage, if one does.
void swapGroup(Group& g) {
  for (uint8_t tries = 0; tries < 8; tries++) {
    uint8_t off = random8(g.len);
    for (uint8_t k = 0; k < g.len; k++)
      if (litAt(g, k, off) != litAt(g, k, g.off)) {
        g.off = off;
        return;
      }
  }
}

// A per-frame chance (out of 65536) that was tuned at speed 100 % and the default density,
// scaled by both: more quantity or more speed = more sparkles per second.
uint16_t rate(uint32_t base) {
  uint32_t r = base * gDensity * gSpeed / (DEFAULT_DENSITY * 100u);
  return r > 65535 ? 65535 : r;
}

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
// Speed and quantity change how often a star twinkles, never how slowly it fades.
uint8_t starTwinkle(uint8_t i) {
  if (sparkle[i] == 0 && random16() < rate(100)) sparkle[i] = 255;  // default ~0.1/s per pixel, ~3/s over all stars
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
        leds[i] = scaled(WARM, 190 + scale8(sin8(t / 29), 65));  // ~7.5 s breath, on the effect clock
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
    if (sparkle[i] == 0 && random16() < rate(4 * 256)) sparkle[i] = 255;
    leds[i] = blend(scaled(WARM, 45), CRGB::White, sparkle[i]);
    // ~0.4 s fade at normal speed. Even at the slowest speed it stays under ~0.7 s, so
    // the stars don't step (see starTwinkle).
    uint32_t fade = 10u * gSpeed / 100;
    sparkle[i] = qsub8(sparkle[i], fade < 6 ? 6 : fade > 40 ? 40 : fade);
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

// 6. Stilla: a dark tree where a few warm lights slowly glow up and fade out, one after
// another. Quantity = how many glow at once; speed = how long each glow lasts.
constexpr uint32_t GLOW_MS = 4500;  // one glow, on the effect clock (4.5 s at speed 100 %)
uint32_t glowAt[TREE_LEDS];         // effect-clock time the glow started
bool glowing[TREE_LEDS];

// 0..255 over one glow. It passes the lowest levels quickly: at master brightness 8-16
// those are the few PWM steps that show as jumps in a slow fade (see starTwinkle). Then
// it rises slowly, holds, falls slowly, and drops out quickly again.
uint8_t glowLevel(uint32_t age) {
  uint32_t p = age * 1000 / GLOW_MS;  // per mille
  if (p < 80) return p * 64 / 80;
  if (p < 400) return 64 + (p - 80) * 191 / 320;
  if (p < 600) return 255;
  if (p < 920) return 255 - (p - 600) * 191 / 320;
  return p < 1000 ? (1000 - p) * 64 / 80 : 0;
}

void stilla(uint32_t t) {
  uint8_t target = 2 + scale8(gDensity, 22);  // 2..23 glowing at once, 13 at the default
  uint8_t active = 0;
  for (uint8_t i = 0; i < TREE_LEDS; i++) {
    if (PIXEL_KIND[i] == PK_STAR || i == IDX_MAINSTAR) continue;
    if (glowing[i] && t - glowAt[i] >= GLOW_MS) glowing[i] = false;
    leds[i] = glowing[i] ? scaled(WARM, glowLevel(t - glowAt[i])) : CRGB::Black;
    active += glowing[i];
  }
  // Start one now and then, on average one every GLOW_MS / target, so about `target` overlap.
  if (active < target && random16() < (uint64_t)gVdt * target * 65535 / GLOW_MS) {
    for (uint8_t tries = 0; tries < 10; tries++) {
      uint8_t i = random8(TREE_LEDS);
      if (glowing[i] || !shown(i) || PIXEL_KIND[i] == PK_STAR || i == IDX_MAINSTAR) continue;
      glowing[i] = true;
      glowAt[i] = t;
      break;
    }
  }
  // Stars steady and dim, now and then a quick twinkle; the top star a steady warm glow.
  for (uint8_t i = OFS_STARS; i < OFS_STARS + LEN_STARS; i++)
    leds[i] = blend(scaled(GOLD, 60), CRGB(255, 230, 150), starTwinkle(i));
  leds[IDX_MAINSTAR] = scaled(WARM, 200);
}

struct Effect {
  const char* name;
  void (*render)(uint32_t t);
  bool usesDensity;  // the quantity setting changes this effect
};

const Effect EFFECTS[] = {
    {"Klassisk", classic, true}, {"Färgglad", colorful, false}, {"Regnbåge", rainbow, false},
    {"Glitter", glitter, true},  {"Snöfall", snowfall, true},   {"Stilla", stilla, true},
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
  memset(groupOf, NO_GROUP, sizeof groupOf);
  for (uint8_t g = 0; g < NUM_GARLANDS; g++) addGroup(g, GARLANDS[g], GARLAND_LEN[g]);
  addGroup(NUM_GARLANDS, BIG_BALLS, sizeof BIG_BALLS);
  addGroup(NUM_GARLANDS + 1, SMALL_BALLS, sizeof SMALL_BALLS);
  for (uint8_t i = 0; i < TREE_LEDS; i++) phase[i] = random8();
}

uint8_t count() { return NUM_EFFECTS; }

const char* name(uint8_t index) { return EFFECTS[index % NUM_EFFECTS].name; }

bool usesDensity(uint8_t index) { return EFFECTS[index % NUM_EFFECTS].usesDensity; }

namespace {
uint64_t clock100 = 0;  // effect clock in 1/100 ms: runs at speedPct % of real time
uint32_t lastNow = 0;
}

void render(uint8_t index, uint32_t now, uint16_t speedPct, uint8_t density, uint8_t coverage, bool shuffle) {
  uint32_t dt = lastNow ? now - lastNow : 0;
  lastNow = now;
  if (dt > 100) dt = 100;  // after a pause (OTA fill, test picture): carry on, don't jump
  gSpeed = speedPct;
  gDensity = density;
  gVdt = dt * speedPct / 100;
  clock100 += (uint64_t)dt * speedPct;
  gCoverage = coverage < COVERAGE_MIN ? COVERAGE_MIN : coverage;
  uint32_t t = (uint32_t)(clock100 / 100);

  // Shuffle: each group swaps on its own random timer, so the tree never changes all at once.
  for (Group& g : groups) {
    if (!shuffle || gCoverage == 255) {
      g.nextAt = t + random16(SWAP_MAX_MS);  // spreads the first swaps after it is turned on
    } else if ((int32_t)(t - g.nextAt) >= 0) {
      swapGroup(g);
      g.nextAt = t + SWAP_MIN_MS + random16(SWAP_MAX_MS - SWAP_MIN_MS);
    }
  }
  for (uint8_t i = 0; i < TREE_LEDS; i++) {
    uint8_t n = groupOf[i];
    lit[i] = n == NO_GROUP || litAt(groups[n], posOf[i], shuffle ? groups[n].off : 0);
  }

  EFFECTS[index % NUM_EFFECTS].render(t);

  // Pixels that go on or off fade in real time over FADE_MS (the first frame starts settled).
  // The bottom of a fade is cut: at master brightness 16 a channel has levels 0..16 only, and
  // on the way through 1..2 a mixed colour is garbled. Snow white passes (1,2,2) and (1,1,2),
  // which flash green on these LEDs. So a fading pixel shows only while each of its main
  // channels (>= half of the strongest) is still at output level FADE_FLOOR or more.
  uint8_t master = FastLED.getBrightness();
  uint8_t step = dt >= FADE_MS ? 255 : dt * 255 / FADE_MS;
  if (step == 0) step = 1;
  for (uint8_t i = 0; i < TREE_LEDS; i++) {
    if (!maskReady) mask[i] = lit[i] ? 255 : 0;
    else mask[i] = lit[i] ? qadd8(mask[i], step) : qsub8(mask[i], step);
    if (mask[i] == 255) continue;
    CRGB& c = leds[i];
    c.nscale8(scale8(mask[i], mask[i]));
    // (A pixel that is below the floor even unfaded stays dark until the fade is done.)
    uint8_t mx = max(c.r, max(c.g, c.b));
    for (uint8_t ch = 0; ch < 3; ch++) {
      if (c.raw[ch] * 2 >= mx && scale8(c.raw[ch], master) < FADE_FLOOR) {
        c = CRGB::Black;
        break;
      }
    }
  }
  maskReady = true;
}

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
