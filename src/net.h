// net.h — WiFi: background connection, setup AP with captive portal, Improv over USB
//
// Everything network-related runs in its own FreeRTOS task. WiFiManager and the WiFi
// stack block with delay() in places (connecting, closing the AP); in a separate task
// that only pauses this task, never the LED animation in loop().
#pragma once
#include <stdint.h>

namespace Net {

enum class State : uint8_t {
  NoCredentials,  // nothing saved: quiet unless the setup AP is open
  Connecting,     // STA attempt in progress (max STA_CONNECT_TIMEOUT_MS)
  Online,         // connected, mDNS up
  Offline,        // saved network not reachable; retry every STA_RETRY_MS
};

void begin();  // starts the network task

// Requests from the main task, handled in the network task.
void requestSetup();  // open the setup AP for SETUP_MODE_MS, keeping saved WiFi
void requestErase();  // forget the WiFi credentials (factory reset)
bool eraseDone();

// Read from the main task (status LED).
State state();
bool portalActive();
uint32_t onlineSince();  // millis() when it last came online, 0 if never

const char* hostname();  // julgran-xxxx
}
