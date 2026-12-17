// settings.h — user settings kept in NVS (namespace "julgran")
#pragma once
#include <stdint.h>

namespace Settings {
void begin();
void loop(uint32_t now);  // writes pending changes a few seconds after the last one

uint8_t effect();
void setEffect(uint8_t value);
uint8_t brightness();
void setBrightness(uint8_t value);

// Clears the settings namespace. The WiFi module also erases its credentials here
// once it exists. OTA's bad_builds list lives elsewhere and survives a reset.
void factoryReset();
}
