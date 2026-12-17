// status.h — patterns on the STATUS-LED (leds[IDX_STATUS])
#pragma once
#include <stdint.h>

enum class StatusPattern : uint8_t {
  Off,
  PulseBlue,  // setup mode (AP open)
  BlinkRed,   // error / factory reset
  Green,      // OTA in progress
};

namespace Status {
// durationMs = 0 keeps the pattern until the next set().
void set(StatusPattern pattern, uint32_t now, uint32_t durationMs = 0);
StatusPattern current(uint32_t now);
void render(uint32_t now);  // writes leds[IDX_STATUS]
}
