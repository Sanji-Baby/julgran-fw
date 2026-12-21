// web.h — web UI in STA mode (http://<ip>/ and http://julgran-xxxx.local/)
//
// Runs inside the network task (net.cpp). It listens only while the setup AP is closed:
// WiFiManager's captive portal needs port 80 while it is open. The page itself is
// ui/index.html, gzipped into the firmware at build time (scripts/embed_ui.py), so it
// is updated by the same OTA.
//
//   GET  /             the page
//   GET  /api/state    JSON: firmware, effect list, settings, OTA status, upload lock
//   POST /api/set      effect=<n>, bright=<BRIGHTNESS_MIN..255>, speed=<SPEED_MIN..SPEED_MAX>,
//                      density=<0..255>, coverage=<COVERAGE_MIN..255>, shuffle=0|1,
//                      auto=0|1, beta=0|1 (any subset)
//   POST /api/check    check for an update now
//   POST /api/update   multipart .bin upload; only within UPLOAD_WINDOW_MS of a button press
// Every POST needs the header "X-Julgran: 1" (see fromOurPage() in web.cpp).
#pragma once
#include <Print.h>
#include <stdint.h>

namespace Web {
// Network task only.
void begin();  // registers the handlers; does not listen yet
void start();  // listen on port 80 (no-op if already listening)
void stop();   // free port 80 for the setup AP
void loop();

// Main task: a press on the tree's button unlocks the manual upload for UPLOAD_WINDOW_MS
// (physical presence, so nobody else on the network can flash the tree).
void buttonPressed(uint32_t now);

void printInfo(Print& out);  // console "info"
}
