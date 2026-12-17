#include "status.h"
#include "leds.h"

namespace {
StatusPattern pattern = StatusPattern::Off;
uint32_t startedAt = 0;
uint32_t duration = 0;
}  // namespace

namespace Status {

void set(StatusPattern p, uint32_t now, uint32_t durationMs) {
  pattern = p;
  startedAt = now;
  duration = durationMs;
}

StatusPattern current(uint32_t now) {
  if (duration && now - startedAt >= duration) pattern = StatusPattern::Off;
  return pattern;
}

void render(uint32_t now) {
  CRGB& px = leds[IDX_STATUS];
  switch (current(now)) {
    case StatusPattern::Off:
      px = CRGB::Black;
      break;
    case StatusPattern::PulseBlue:
      px = CRGB(0, 0, quadwave8((now - startedAt) / 8));
      break;
    case StatusPattern::BlinkRed:
      px = ((now - startedAt) / 250) % 2 ? CRGB::Black : CRGB::Red;
      break;
    case StatusPattern::Green:
      px = CRGB::Green;
      break;
  }
}

}  // namespace Status
