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

// OTA channel: false = stable (the default, for the gifted trees), true = beta.
bool betaChannel();
void setBetaChannel(bool beta);
bool autoUpdate();  // default on
void setAutoUpdate(bool on);

// Clears the settings namespace. WiFi credentials are erased by Net::requestErase().
// OTA's bad_builds list lives elsewhere and survives a reset.
void factoryReset();
}
