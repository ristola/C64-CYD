#pragma once

#include "config.h"

// Process-wide current settings (loaded from NVS at boot, updated by the
// Settings screen). Single-threaded access only (see README limitations).
extern AppConfig g_config;

// Disconnects (if needed) and reconnects Wi-Fi using g_config's credentials.
// Safe to call with an empty SSID (no-op).
void app_wifi_apply();

// True once the microSD card has been successfully mounted.
extern bool g_sd_ready;

// Initializes the microSD card on the board's dedicated SPI pins. Call once
// from setup(). Returns g_sd_ready.
bool app_sd_init();
