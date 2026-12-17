// ota.h — OTA pull from GitHub Pages, and the bad_builds list that keeps rolled-back builds out
//
// The check and the download run in their own FreeRTOS task (esp_https_ota blocks for
// the whole download), so loop() keeps animating. Flow (docs/firmware-plan.md, "OTA"):
//   ONLINE + 60 s, then every 24 h +-2 h: GET <OTA_BASE_URL><channel>/manifest.json
//   build > FW_BUILD and not in bad_builds -> download, verify, reboot into it
//   the new image is confirmed by Health after 60 s; if it crashes first, the bootloader
//   rolls back and this module, in the old image, adds the build to bad_builds.
#pragma once
#include <Print.h>
#include <stdint.h>

namespace Ota {

// Rollback bookkeeping (must run before Health marks anything valid), then starts the task.
void begin();

void requestCheck();  // check now, even with auto-update off (console; web UI later)

// For the LED loop: -1 when idle, 0..100 while downloading/installing.
int8_t progress();

void printInfo(Print& out);  // console "info"

}  // namespace Ota
