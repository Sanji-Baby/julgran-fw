// health.h — OTA rollback: confirm a freshly installed image after 60 s without a crash
#pragma once
#include <stdint.h>

namespace Health {
void begin();             // logs partition / rollback state
void loop(uint32_t now);  // marks the app valid once HEALTHY_AFTER_MS has passed
bool pending();           // this image is new and not confirmed yet (no OTA until it is)
void confirmNow();        // deliberate restart (factory reset): the image works, keep it
}
