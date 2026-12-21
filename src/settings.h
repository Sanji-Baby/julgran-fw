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

// Effect tweaks (web UI): speed in % (SPEED_MIN..SPEED_MAX, 100 = normal) and quantity
// (density 0..255, DEFAULT_DENSITY = the original look). Shared by all effects.
uint16_t speed();
void setSpeed(uint16_t value);
uint8_t density();
void setDensity(uint8_t value);
// Share of garland/ball pixels that may light (COVERAGE_MIN..255, 255 = all). Since 1.1.1.
uint8_t coverage();
void setCoverage(uint8_t value);
// "Slumpa": which garland/ball pixels light wanders every few seconds (default off). Since 1.1.2.
bool shuffle();
void setShuffle(bool on);

// OTA channel: false = stable (the default, for the gifted trees), true = beta.
bool betaChannel();
void setBetaChannel(bool beta);
bool autoUpdate();  // default on
void setAutoUpdate(bool on);

// Clears the settings namespace. WiFi credentials are erased by Net::requestErase().
// OTA's bad_builds list lives elsewhere and survives a reset.
void factoryReset();
}
