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
// Lowest brightness the web slider allows. Below it the dim parts of the effects (e.g.
// Glitter's warm base, 45/255 before the master brightness) round to 0 channel by channel:
// red goes out below ~6, green appears only at ~10, so colours shift and pixels go dark.
#define BRIGHTNESS_MIN 8

// Effect tweaks (web UI): speed in % of normal, quantity (density) 0..255.
#define SPEED_MIN 33
#define SPEED_MAX 300
#define DEFAULT_SPEED 100
#define DEFAULT_DENSITY 128
// Coverage ("Tända lampor", 1.1.1): 255 = every garland/ball pixel may light. At the
// minimum only the first pixel of each line and ball group stays.
#define COVERAGE_MIN 32
#define DEFAULT_COVERAGE 255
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
#define UPLOAD_WINDOW_MS (5UL * 60 * 1000)    // web UI: manual .bin upload allowed this long after a button press

// OTA pull from GitHub Pages (docs/firmware-plan.md, "OTA"). Manifest:
//   <OTA_BASE_URL>stable/manifest.json or beta/manifest.json
//   {"build": 103, "version": "1.0.3", "url": "https://.../fw/julgran-103.bin", "notes": "..."}
#define OTA_BASE_URL "https://sanji-baby.github.io/julgran-fw/"
#define OTA_FIRST_CHECK_MS 60000                  // after coming online
#define OTA_INTERVAL_MS (22UL * 60 * 60 * 1000)   // then every 22 h ...
#define OTA_JITTER_MS (4UL * 60 * 60 * 1000)      // ... + 0..4 h, i.e. 24 h +-2 h
#define OTA_RETRY_MS (60UL * 60 * 1000)           // after a failed check or download
#define OTA_MAX_FAILS 3                           // failed downloads of one build before skipping it until reboot
#define OTA_BRIGHTNESS 16                         // master brightness cap while the green progress fill shows
