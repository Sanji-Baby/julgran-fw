#include "health.h"
#include <Arduino.h>
#include <esp_ota_ops.h>
#include <atomic>
#include "config.h"

// Tell the Arduino core not to mark a new OTA image valid by itself at boot;
// we do it after HEALTHY_AFTER_MS, using local criteria only (no WiFi required).
extern "C" bool verifyRollbackLater() { return true; }

namespace {
std::atomic<bool> pendingVerify{false};  // read by the OTA task

const char* stateName(esp_ota_img_states_t s) {
  switch (s) {
    case ESP_OTA_IMG_NEW: return "NEW";
    case ESP_OTA_IMG_PENDING_VERIFY: return "PENDING_VERIFY";
    case ESP_OTA_IMG_VALID: return "VALID";
    case ESP_OTA_IMG_INVALID: return "INVALID";
    case ESP_OTA_IMG_ABORTED: return "ABORTED";
    case ESP_OTA_IMG_UNDEFINED: return "UNDEFINED";
    default: return "?";
  }
}
}  // namespace

namespace Health {

void begin() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
  esp_err_t err = esp_ota_get_state_partition(running, &state);
  pendingVerify = err == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY;
  log_i("running %s @0x%06x, ota state %s", running->label, (unsigned)running->address,
        err == ESP_OK ? stateName(state) : "n/a (USB flash)");

#if defined(CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE)
  log_i("rollback: enabled in this build's sdkconfig");
#else
  log_w("rollback: NOT enabled in sdkconfig, a crashing OTA image will not roll back");
#endif
}

void loop(uint32_t now) {
  if (pendingVerify && now >= HEALTHY_AFTER_MS) confirmNow();
}

bool pending() { return pendingVerify; }

void confirmNow() {
  if (!pendingVerify) return;
  esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
  log_i("marked app valid after %lu ms: %s", (unsigned long)millis(), esp_err_to_name(err));
  pendingVerify = false;
}

}  // namespace Health
