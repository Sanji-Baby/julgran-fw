// pixel_map.h — Julgran-PCB, karta över alla 101 pixlar
// Rev 3, genererad 2026-12-14 (återskapad 2026-12-17) ur produktions-Gerbern (6851840A_Y32) genom att följa
// kopparn DOUT -> DIN. Index = position i en gemensam CRGB leds[NUM_LEDS].
//
//   GPIO4 -> leds[0..39]    LINE1 (0..11) + LINE2 (12..39)   40 st 1515
//   GPIO5 -> leds[40..69]   LINE3 (40..68) + MAINSTAR (69)    29 st 1515 + 1 st 5050
//   GPIO7 -> leds[70..99]   6 stjärnor x 5 (EC3210R)
//   GPIO6 -> leds[100]      STATUS-LED
//
// Koordinater: sett framifrån, x vänster->höger, y botten->topp (0..255 över kortets yttermått).
// Klassning bekräftad av Stefan (rev 3): 39 slingpärlor, 10 stora kulor, 20 solokulor.
#pragma once
#include <stdint.h>

#define NUM_LEDS        101
#define PIN_CHAIN_A     4    // 40 px
#define PIN_CHAIN_B     5    // 30 px
#define PIN_STARS       7    // 30 px
#define PIN_STATUS      6    // 1 px
#define OFS_CHAIN_A     0
#define LEN_CHAIN_A     40
#define OFS_CHAIN_B     40
#define LEN_CHAIN_B     30
#define OFS_STARS       70
#define LEN_STARS       30
#define IDX_MAINSTAR    69
#define IDX_STATUS      100

// Exempel (FastLED):
//   CRGB leds[NUM_LEDS];
//   FastLED.addLeds<WS2812B, PIN_CHAIN_A, GRB>(leds + OFS_CHAIN_A, LEN_CHAIN_A);
//   FastLED.addLeds<WS2812B, PIN_CHAIN_B, GRB>(leds + OFS_CHAIN_B, LEN_CHAIN_B);
//   FastLED.addLeds<WS2812B, PIN_STARS,   GRB>(leds + OFS_STARS,   LEN_STARS);
//   FastLED.addLeds<WS2812B, PIN_STATUS,  GRB>(leds + IDX_STATUS,  1);
//   FastLED.setMaxPowerInVoltsAndMilliamps(5, 2000);

enum PixelKind : uint8_t {
  PK_GARLAND = 0,   // pärla på ljusslinga
  PK_BIG_BALL,      // stor kula
  PK_SMALL_BALL,    // solokula (fristående kula)
  PK_STAR,          // pixel i en av de 6 stjärnorna
  PK_MAINSTAR,      // toppstjärnan (WS2812B 5050)
  PK_STATUS         // status-LED i krukan
};

static const PixelKind PIXEL_KIND[101] = {
  PK_SMALL_BALL, PK_BIG_BALL, PK_SMALL_BALL, PK_GARLAND, PK_GARLAND, PK_SMALL_BALL,
  PK_GARLAND, PK_GARLAND, PK_SMALL_BALL, PK_GARLAND, PK_GARLAND, PK_BIG_BALL,
  PK_SMALL_BALL, PK_GARLAND, PK_SMALL_BALL, PK_GARLAND, PK_GARLAND, PK_GARLAND,
  PK_BIG_BALL, PK_GARLAND, PK_SMALL_BALL, PK_SMALL_BALL, PK_SMALL_BALL, PK_GARLAND,
  PK_GARLAND, PK_GARLAND, PK_GARLAND, PK_GARLAND, PK_SMALL_BALL, PK_BIG_BALL,
  PK_GARLAND, PK_GARLAND, PK_GARLAND, PK_GARLAND, PK_BIG_BALL, PK_SMALL_BALL,
  PK_GARLAND, PK_SMALL_BALL, PK_SMALL_BALL, PK_BIG_BALL, PK_SMALL_BALL, PK_GARLAND,
  PK_GARLAND, PK_GARLAND, PK_GARLAND, PK_SMALL_BALL, PK_SMALL_BALL, PK_GARLAND,
  PK_SMALL_BALL, PK_BIG_BALL, PK_SMALL_BALL, PK_GARLAND, PK_GARLAND, PK_GARLAND,
  PK_GARLAND, PK_GARLAND, PK_GARLAND, PK_BIG_BALL, PK_SMALL_BALL, PK_GARLAND,
  PK_GARLAND, PK_BIG_BALL, PK_GARLAND, PK_GARLAND, PK_BIG_BALL, PK_GARLAND,
  PK_GARLAND, PK_GARLAND, PK_SMALL_BALL, PK_MAINSTAR, PK_STAR, PK_STAR,
  PK_STAR, PK_STAR, PK_STAR, PK_STAR, PK_STAR, PK_STAR,
  PK_STAR, PK_STAR, PK_STAR, PK_STAR, PK_STAR, PK_STAR,
  PK_STAR, PK_STAR, PK_STAR, PK_STAR, PK_STAR, PK_STAR,
  PK_STAR, PK_STAR, PK_STAR, PK_STAR, PK_STAR, PK_STAR,
  PK_STAR, PK_STAR, PK_STAR, PK_STAR, PK_STATUS,
};

// Vilken ljusslinga (1..8) pixeln tillhör, 0 = ingen
static const uint8_t PIXEL_GARLAND[101] = {
  0, 0, 0, 8, 8, 0, 8, 8, 0, 7, 7, 0, 0, 5, 0, 5, 5, 5, 0, 5,
  0, 0, 0, 3, 3, 3, 3, 3, 0, 0, 6, 6, 6, 6, 0, 0, 6, 0, 0, 0,
  0, 4, 4, 4, 4, 0, 0, 4, 0, 0, 0, 2, 2, 2, 2, 2, 2, 0, 0, 2,
  2, 0, 1, 1, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  0,
};

// Vilken stjärna (1..6) pixeln tillhör, 0 = ingen
static const uint8_t PIXEL_STAR[101] = {
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2,
  3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6,
  0,
};

// Position 0..255
static const uint8_t PIXEL_X[101] = {
  72, 98, 115, 136, 148, 161, 162, 193, 202, 171, 161, 170, 202, 188, 178, 173, 160, 148, 167, 139,
  154, 167, 180, 172, 162, 150, 138, 126, 130, 113, 98, 85, 73, 57, 51, 39, 44, 50, 70, 96,
  64, 71, 82, 94, 104, 116, 140, 114, 104, 95, 82, 85, 96, 108, 120, 133, 143, 158, 167, 151,
  159, 120, 100, 111, 111, 119, 125, 130, 127, 127, 183, 178, 186, 195, 193, 156, 154, 144, 140, 147,
  78, 86, 82, 73, 70, 108, 117, 124, 119, 109, 141, 150, 158, 155, 144, 111, 107, 98, 95, 103,
  107,
};
static const uint8_t PIXEL_Y[101] = {
  58, 66, 76, 70, 62, 65, 56, 48, 77, 79, 84, 88, 110, 103, 111, 105, 109, 115, 118, 121,
  131, 139, 147, 151, 146, 141, 138, 132, 99, 98, 87, 82, 78, 78, 67, 64, 81, 87, 95, 114,
  118, 125, 129, 134, 142, 142, 147, 149, 156, 148, 141, 158, 160, 163, 168, 173, 176, 172, 176, 181,
  186, 179, 190, 193, 202, 197, 203, 208, 213, 238, 80, 73, 68, 71, 78, 87, 94, 95, 89, 84,
  101, 105, 112, 111, 105, 119, 116, 122, 128, 126, 153, 149, 153, 160, 160, 171, 178, 177, 171, 167,
  24,
};

// Position i 0,1 mm från kortets nedre vänstra hörn
static const int16_t PIXEL_X_MM10[101] = {
  361, 492, 575, 681, 741, 806, 808, 965, 1011, 854, 804, 851, 1007, 938,
  890, 865, 801, 737, 835, 697, 770, 835, 901, 861, 811, 750, 687, 632,
  650, 563, 488, 426, 363, 286, 257, 194, 221, 251, 348, 481, 320, 355,
  412, 469, 522, 577, 700, 569, 521, 473, 411, 423, 479, 542, 600, 665,
  712, 788, 836, 756, 794, 598, 501, 556, 554, 595, 626, 651, 633, 634,
  916, 892, 928, 977, 965, 780, 767, 718, 697, 734, 391, 428, 411, 365,
  349, 542, 585, 618, 594, 544, 706, 750, 790, 773, 719, 553, 536, 488,
  474, 515, 533,
};
static const int16_t PIXEL_Y_MM10[101] = {
  409, 470, 538, 501, 440, 459, 397, 342, 545, 562, 595, 625, 781, 735,
  787, 749, 772, 817, 840, 863, 930, 986, 1046, 1072, 1036, 999, 979, 939,
  702, 697, 621, 584, 557, 553, 479, 452, 575, 622, 674, 811, 842, 890,
  915, 954, 1007, 1012, 1045, 1063, 1109, 1049, 1005, 1126, 1137, 1159, 1193, 1229,
  1254, 1224, 1255, 1289, 1321, 1272, 1349, 1370, 1434, 1402, 1440, 1482, 1516, 1693,
  567, 519, 483, 506, 557, 622, 671, 675, 630, 594, 719, 749, 794, 791,
  747, 847, 828, 865, 909, 897, 1089, 1059, 1091, 1139, 1139, 1214, 1263, 1261,
  1214, 1185, 169,
};

// ---- Grupper ----

static const uint8_t BIG_BALLS[10] = {
  1, 11, 18, 29, 34, 39, 49, 57, 61, 64,
};
static const uint8_t SMALL_BALLS[20] = {
  0, 2, 5, 8, 12, 14, 20, 21, 22, 28, 35, 37, 38, 40, 45, 46, 48, 50, 58, 68,
};

static const uint8_t GARLAND_1[5] = {
  62, 63, 65, 66, 67,
};

static const uint8_t GARLAND_2[8] = {
  51, 52, 53, 54, 55, 56, 59, 60,
};

static const uint8_t GARLAND_3[5] = {
  23, 24, 25, 26, 27,
};

static const uint8_t GARLAND_4[5] = {
  41, 42, 43, 44, 47,
};

static const uint8_t GARLAND_5[5] = {
  13, 15, 16, 17, 19,
};

static const uint8_t GARLAND_6[5] = {
  30, 31, 32, 33, 36,
};

static const uint8_t GARLAND_7[2] = {
  9, 10,
};

static const uint8_t GARLAND_8[4] = {
  3, 4, 6, 7,
};

#define NUM_GARLANDS 8

static const uint8_t* const GARLANDS[NUM_GARLANDS] = { GARLAND_1, GARLAND_2, GARLAND_3, GARLAND_4, GARLAND_5, GARLAND_6, GARLAND_7, GARLAND_8 };

static const uint8_t GARLAND_LEN[NUM_GARLANDS] = { 5, 8, 5, 5, 5, 5, 2, 4 };


// Stjärnor: [stjärna][pixel], ordnade medurs med start överst. Stjärna 1 = först i kedjan (nere till höger).

static const uint8_t STARS[6][5] = {
  { 74, 73, 72, 71, 70 },
  { 76, 75, 79, 78, 77 },
  { 82, 81, 80, 84, 83 },
  { 88, 87, 86, 85, 89 },
  { 93, 92, 91, 90, 94 },
  { 96, 95, 99, 98, 97 },
};
