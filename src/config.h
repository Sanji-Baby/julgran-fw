// config.h — build identity and board constants that are not in pixel_map.h
#pragma once

// Set by CI from the git tag (v1.0.3 -> FW_BUILD=103, FW_VERSION="1.0.3").
// OTA compares the integer FW_BUILD, never the version string.
#ifndef FW_BUILD
#define FW_BUILD 0
#endif
#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

// BOOT button: GPIO9 to GND, 10 k pull-up R11, active low.
#define PIN_BUTTON 9

// All chains are WS2812/SK6812-compatible. Colour order to confirm on the first board.
#define LED_COLOR_ORDER GRB

// Power budget (USB-C 5 V, 3 A PTC). Always applied via FastLED.
#define POWER_VOLTS 5
#define POWER_LIMIT_MA 2000

// Master brightness levels, stepped by a double-click (low -> ... -> max -> low).
// Picked on the first real board (2026-12-17): the LEDs are very bright, 32 already
// overpowers the silkscreen. Levels double so each step looks like a clear change.
#define BRIGHTNESS_LEVELS {8, 16, 32, 64}
#define DEFAULT_BRIGHTNESS 16
#define BRIGHTNESS_SHOW_MS 800  // after a change, show the new level on a plain warm tree

#define FRAME_MS 16  // ~60 fps

// Button timing (docs/firmware-plan.md)
#define BTN_DEBOUNCE_MS 30
#define BTN_SHORT_MAX_MS 1000
#define BTN_DOUBLE_GAP_MS 300  // max gap between the clicks of a double-click
#define BTN_SETUP_MS 3000
#define BTN_RESET_MS 10000

// WiFi (docs/firmware-plan.md, "WiFi-tillstånd")
#define SETUP_MODE_MS (10UL * 60 * 1000)      // button-opened setup AP stays up 10 min
#define BOOT_SETUP_MS (5UL * 60 * 1000)       // no WiFi saved: setup AP for 5 min after power-on
#define STA_CONNECT_TIMEOUT_MS 20000          // give up a connection attempt after 20 s
#define STA_RETRY_MS (5UL * 60 * 1000)        // then try again every 5 min
#define PORTAL_LINGER_MS 60000                // close the AP 60 s after it connected the tree (the save page reloads after 10 s)
#define IMPROV_CONNECT_TIMEOUT_MS 15000       // WiFi set over USB (ESP Web Tools)
#define HEALTHY_AFTER_MS 60000            // mark an OTA image valid after 60 s without a crash
