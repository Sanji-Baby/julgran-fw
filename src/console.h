// console.h — tiny text console on the USB serial port, next to Improv
//
// Lines that are not Improv frames are read as commands (lowercase, so they can never
// start an "IMPROV" frame). USB access already means full control of the board
// (it can be reflashed), so nothing here needs protecting.
//   info              firmware, WiFi, OTA state
//   ota               check for an update now
//   channel beta      or: channel stable
//   auto on           or: auto off (automatic update checks)
//   still on          or: still off (steady warm-white test picture instead of the effect)
//   crash             abort() now (rollback test: crash a freshly installed build)
#pragma once
#include <Print.h>

namespace Console {
void line(const char* text, Print& out);  // called by the network task for each line
void printNetInfo(Print& out);            // implemented in net.cpp
}
