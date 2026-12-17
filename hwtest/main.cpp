/*
 * Julgran-PCB – hardware test v0.1
 *
 * Chains (pixel-map rev 3):
 *   IO4 -> idx 0..39   (LINE1 + LINE2, 1515)
 *   IO5 -> idx 40..69  (LINE3 + MAINSTAR = 69, WS2812B 5050)
 *   IO7 -> idx 70..99  (6 stars x 5, EC3210R)
 *   IO6 -> idx 100     (STATUS LED, blinks as heartbeat in every test)
 *
 * Button BOOT/GPIO9 (active low): short press = next test, hold >= 1 s = pause/resume
 * Serial 115200 over native USB:
 *   1-5 jump to test   n next test   space pause   + / - brightness
 *   . / , step one pixel forward/back (jumps to STEP mode)   h help
 */
#include <Arduino.h>
#include <FastLED.h>

constexpr int NUM_LEDS   = 101;
constexpr int TREE_LEDS  = 100;   // everything except the status LED
constexpr int STATUS_IDX = 100;
constexpr int BTN_PIN    = 9;

CRGB leds[NUM_LEDS];
uint8_t brightness = 32;          // start gentle (~12 %)

struct Chain { const char* name; uint8_t start; uint8_t len; };
const Chain CHAINS[] = {
  {"IO4 (LINE1+LINE2)",     0, 40},
  {"IO5 (LINE3+MAINSTAR)", 40, 30},
  {"IO7 (6 stars)",        70, 30},
  {"IO6 (status)",        100,  1},
};

// ---------- pixel map ----------
enum Type : uint8_t { T_SOLO, T_BIG, T_GARLAND, T_MAINSTAR, T_STAR, T_STATUS, T_COUNT };
const char* TYPE_NAME[]  = {"solo ball", "big ball", "garland", "top star", "star", "status"};
const CRGB  TYPE_COLOR[] = {CRGB::Blue, CRGB::Red, CRGB(255, 120, 20),
                            CRGB::White, CRGB(255, 170, 0), CRGB::Green};
const uint8_t TYPE_EXPECTED[] = {20, 10, 39, 1, 30, 1};

const uint8_t BIG[] = {1, 11, 18, 29, 34, 39, 49, 57, 61, 64};
const uint8_t G1[]  = {62, 63, 65, 66, 67};
const uint8_t G2[]  = {51, 52, 53, 54, 55, 56, 59, 60};
const uint8_t G3[]  = {23, 24, 25, 26, 27};
const uint8_t G4[]  = {41, 42, 43, 44, 47};
const uint8_t G5[]  = {13, 15, 16, 17, 19};
const uint8_t G6[]  = {30, 31, 32, 33, 36};
const uint8_t G7[]  = {9, 10};
const uint8_t G8[]  = {3, 4, 6, 7};
struct Group { const uint8_t* idx; uint8_t n; };
const Group GARLANDS[] = {{G1, sizeof(G1)}, {G2, sizeof(G2)}, {G3, sizeof(G3)}, {G4, sizeof(G4)},
                          {G5, sizeof(G5)}, {G6, sizeof(G6)}, {G7, sizeof(G7)}, {G8, sizeof(G8)}};

Type    pxType[NUM_LEDS];   // defaults to T_SOLO (0)
uint8_t pxSub[NUM_LEDS];    // garland no. / star no.

void buildMap() {
  for (uint8_t i : BIG) pxType[i] = T_BIG;
  for (int g = 0; g < 8; g++)
    for (int k = 0; k < GARLANDS[g].n; k++) {
      uint8_t i = GARLANDS[g].idx[k];
      pxType[i] = T_GARLAND;
      pxSub[i]  = g + 1;
    }
  pxType[69] = T_MAINSTAR;
  for (int i = 70; i < 100; i++) { pxType[i] = T_STAR; pxSub[i] = (i - 70) / 5 + 1; }
  pxType[STATUS_IDX] = T_STATUS;

  int count[T_COUNT] = {0};
  for (int i = 0; i < NUM_LEDS; i++) count[pxType[i]]++;
  bool ok = true;
  for (int t = 0; t < T_COUNT; t++) {
    Serial.printf("  %-10s %3d (expected %d)\n", TYPE_NAME[t], count[t], TYPE_EXPECTED[t]);
    if (count[t] != TYPE_EXPECTED[t]) ok = false;
  }
  Serial.println(ok ? "  pixel map OK" : "  !! pixel map counts differ");
}

// ---------- tests ----------
enum Test { FILL, COLORS, GROUPS, STEP, RAINBOW, NUM_TESTS };
const char* TEST_NAME[] = {"1 FILL (chain walk)", "2 COLORS (R/G/B/W)", "3 GROUPS (pixel map)",
                           "4 STEP (one pixel at a time)", "5 RAINBOW (soak)"};
const char* TEST_HINT[] = {
  "Each chain fills up white, one pixel at a time. If a chain stops early, the first dark\n"
  "pixel (or the one just before it) is the suspect - use '.' / ',' to get its index.",
  "Whole tree goes RED, GREEN, BLUE, WHITE. Wrong colour on a whole chain = colour order;\n"
  "one colour missing on a single pixel = bad joint or die.",
  "One pixel type at a time: garlands (orange), big balls (red), solo balls (blue),\n"
  "stars (gold), top star (white), then everything.",
  "One pixel at a time with its index printed. '.' / ',' steps manually (pauses auto-step).",
  "Soak test. Let it run and feel for warm parts (LDO, 74AHCT125, fuse).",
};

int test = FILL, sub = 0, fc = 0, fp = 0, stepI = 0;
uint8_t hue = 0;
bool paused = false;
uint32_t tNext = 0;

void clearTree() { fill_solid(leds, TREE_LEDS, CRGB::Black); }

void startTest(int n) {
  test = n; sub = 0; fc = 0; fp = 0; stepI = TREE_LEDS - 1;
  tNext = 0; paused = false;
  clearTree();
  Serial.printf("\n=== TEST %s ===\n%s\n", TEST_NAME[n], TEST_HINT[n]);
}

void togglePause() {
  paused = !paused;
  Serial.println(paused ? "[paused]" : "[running]");
}

void runFill() {
  const Chain& ch = CHAINS[fc];
  if (fp == 0) {
    clearTree();
    Serial.printf("[FILL] %s: %d px, idx %d..%d\n", ch.name, ch.len, ch.start, ch.start + ch.len - 1);
  }
  if (fp < ch.len) {
    leds[ch.start + fp] = CRGB::White;
    fp++;
    tNext = millis() + 80;
  } else {
    fp = 0;
    fc = (fc + 1) % 3;          // the status LED is covered by the heartbeat
    tNext = millis() + 1200;
  }
}

void runColors() {
  const CRGB c[] = {CRGB::Red, CRGB::Green, CRGB::Blue, CRGB::White};
  const char* name[] = {"RED", "GREEN", "BLUE", "WHITE"};
  fill_solid(leds, TREE_LEDS, c[sub]);
  Serial.printf("[COLORS] all %s\n", name[sub]);
  sub = (sub + 1) % 4;
  tNext = millis() + 2000;
}

void runGroups() {
  clearTree();
  const Type order[] = {T_GARLAND, T_BIG, T_SOLO, T_STAR, T_MAINSTAR};
  if (sub < 5) {
    for (int i = 0; i < TREE_LEDS; i++)
      if (pxType[i] == order[sub]) leds[i] = TYPE_COLOR[order[sub]];
    Serial.printf("[GROUPS] %s\n", TYPE_NAME[order[sub]]);
  } else {
    for (int i = 0; i < TREE_LEDS; i++) leds[i] = TYPE_COLOR[pxType[i]];
    Serial.println("[GROUPS] all types");
  }
  sub = (sub + 1) % 6;
  tNext = millis() + 2500;
}

void showStep() {
  clearTree();
  leds[stepI] = TYPE_COLOR[pxType[stepI]];
  int c = 0;
  while (c < 3 && stepI >= CHAINS[c].start + CHAINS[c].len) c++;
  Serial.printf("[STEP] idx %3d  %s #%d  %s", stepI, CHAINS[c].name, stepI - CHAINS[c].start,
                TYPE_NAME[pxType[stepI]]);
  if (pxSub[stepI]) Serial.printf(" %d", pxSub[stepI]);
  Serial.println();
}

void runStep() {
  stepI = (stepI + 1) % TREE_LEDS;
  showStep();
  tNext = millis() + 400;
}

void runRainbow() {
  fill_rainbow(leds, TREE_LEDS, hue++, 4);
  tNext = millis() + 20;
}

// ---------- input ----------
void printHelp() {
  Serial.println("\nJulgran-PCB hardware test v0.1");
  Serial.println("Button: short = next test, hold >= 1 s = pause/resume");
  Serial.println("Serial: 1-5 test | n next | space pause | +/- brightness | . , step pixel | h help");
  Serial.printf("Brightness %u/255, power limit 5 V / 1500 mA\n", brightness);
}

void pollButton() {
  static bool last = HIGH, stable = HIGH;
  static uint32_t tChange = 0, tDown = 0;
  bool r = digitalRead(BTN_PIN);
  if (r != last) { last = r; tChange = millis(); }
  if (millis() - tChange > 30 && r != stable) {
    stable = r;
    if (stable == LOW) {
      tDown = millis();
      Serial.println("[BTN] down");
    } else {
      uint32_t held = millis() - tDown;
      Serial.printf("[BTN] up after %lu ms\n", (unsigned long)held);
      if (held < 1000) startTest((test + 1) % NUM_TESTS);
      else togglePause();
    }
  }
}

void pollSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c >= '1' && c <= '5') startTest(c - '1');
    else if (c == 'n') startTest((test + 1) % NUM_TESTS);
    else if (c == ' ') togglePause();
    else if (c == '+' || c == '-') {
      // Fine steps at the dim end, where the default will be picked
      static const uint8_t LADDER[] = {4, 6, 8, 12, 16, 20, 24, 32, 40, 48, 64, 96, 128, 192, 255};
      constexpr int N = sizeof(LADDER);
      int k = 0;
      while (k < N - 1 && LADDER[k] < brightness) k++;  // first step >= current
      if (c == '+') k = (LADDER[k] > brightness) ? k : min(k + 1, N - 1);
      else k = max(k - 1, 0);
      brightness = LADDER[k];
      FastLED.setBrightness(brightness);
      Serial.printf("brightness %u/255\n", brightness);
    } else if (c == '.' || c == ',') {
      if (test != STEP) startTest(STEP);
      paused = true;
      stepI = (stepI + (c == '.' ? 1 : TREE_LEDS - 1)) % TREE_LEDS;
      showStep();
    } else if (c == 'h' || c == '?') printHelp();
  }
}

// ---------- main ----------
void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);       // don't stall when no terminal is open
  pinMode(BTN_PIN, INPUT_PULLUP);

  FastLED.addLeds<WS2812B, 4, GRB>(leds, 0, 40);
  FastLED.addLeds<WS2812B, 5, GRB>(leds, 40, 30);
  FastLED.addLeds<WS2812B, 7, GRB>(leds, 70, 30);
  FastLED.addLeds<WS2812B, 6, GRB>(leds, STATUS_IDX, 1);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, 1500);
  FastLED.setBrightness(brightness);
  FastLED.clear(true);

  delay(1500);                    // give USB CDC a moment to enumerate
  printHelp();
  buildMap();
  startTest(FILL);
}

void loop() {
  pollButton();
  pollSerial();

  if (!paused && (int32_t)(millis() - tNext) >= 0) {
    switch (test) {
      case FILL:    runFill();    break;
      case COLORS:  runColors();  break;
      case GROUPS:  runGroups();  break;
      case STEP:    runStep();    break;
      case RAINBOW: runRainbow(); break;
    }
  }

  static uint32_t tBeat = 0;
  static bool beat = false;
  if (millis() - tBeat >= 500) { tBeat = millis(); beat = !beat; }
  leds[STATUS_IDX] = beat ? (paused ? CRGB(255, 160, 0) : CRGB(0, 255, 0)) : CRGB::Black;

  static uint32_t tShow = 0;
  if (millis() - tShow >= 16) { tShow = millis(); FastLED.show(); }
}
