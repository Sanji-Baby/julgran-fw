// ota.h — OTA pull from GitHub Pages, manual upload, and the bad_builds list that keeps
// rolled-back builds out
//
// The check and the download run in their own FreeRTOS task (esp_https_ota blocks for
// the whole download), so loop() keeps animating. Flow (docs/firmware-plan.md, "OTA"):
//   ONLINE + 60 s, then every 24 h +-2 h: GET <OTA_BASE_URL><channel>/manifest.json
//   build > FW_BUILD and not in bad_builds -> download, verify, reboot into it
//   the new image is confirmed by Health after 60 s; if it crashes first, the bootloader
//   rolls back and this module, in the old image, adds the build to bad_builds.
// A manual upload from the web UI writes the same slot, behind the same lock.
#pragma once
#include <Print.h>
#include <stddef.h>
#include <stdint.h>

namespace Ota {

// Rollback bookkeeping (must run before Health marks anything valid), then starts the task.
void begin();

void requestCheck();  // check now, even with auto-update off (console, web UI)

// For the LED loop: -1 when idle, 0..100 while downloading/installing.
int8_t progress();

void printInfo(Print& out);  // console "info"

// What the last check found (the web UI turns it into Swedish text).
enum class Outcome : uint8_t {
  None,         // no check yet
  UpToDate,     // the channel's build is not newer than ours
  Banned,       // newer, but in bad_builds
  GaveUp,       // newer, but its download failed OTA_MAX_FAILS times
  Installing,   // downloading or installing (then restart)
  Failed,       // manifest or download failed; retried in OTA_RETRY_MS
  NotOnline,    // manual check while not online
  Unconfirmed,  // manual check while this image is still waiting for Health
  PortalOpen,   // manual check while the setup AP is open
  Busy,         // an upload was running
};

struct Status {
  Outcome outcome;
  bool checking;         // a check is requested or running
  long latestBuild;      // from the last manifest read, -1 if none
  char latestVersion[24];
  long agoS;             // seconds since the last check, -1 if none
  char detail[120];      // the console's English text for the last result
};
void status(Status& out);

// Manual firmware upload (web UI), called in this order from one task. `err` gets a
// Swedish message for the page when a call fails; a failed call has aborted the upload.
bool uploadBegin(size_t expectedBytes, const char*& err);
bool uploadWrite(const uint8_t* data, size_t len, const char*& err);
// Verifies the image and sets it as the boot image; the caller restarts. `build` is the
// build number read from the image (0 for a local dev build).
bool uploadEnd(long& build, const char*& err);
void uploadAbort();

}  // namespace Ota
