#pragma once

#include <cstdint>

#include "espnow_protocol.h"

// ESP-NOW enablement, messaging, and local device-table bookkeeping for the
// ShackMate protocol (espnow_protocol.h / ESPNOW_PROTOCOL.md).

// Initializes ESP-NOW. Requires Wi-Fi already be in STA (or AP) mode - call
// after app_wifi_apply(). Safe to call once at boot. Returns whether it
// succeeded (also recorded for espnow_is_enabled()).
bool espnow_init();

// True once espnow_init() has succeeded.
bool espnow_is_enabled();

// Registers the broadcast peer, starts listening for other ShackMate
// devices, sends one SM_DISCOVER so anything already on the air announces
// itself immediately, and starts a periodic SM_HEARTBEAT broadcast. Call
// once after espnow_init() succeeds.
void espnow_start_messaging();

// This device's persistent SM_DeviceIdentity.deviceID - derived from the
// Wi-Fi station MAC address (its last 4 bytes), so it's stable across
// reboots without needing anything provisioned or stored.
uint32_t espnow_local_device_id();

// g_config.espnow_friendly_name - editable on the ESP NOW page, persisted to
// NVS. Broadcasts (SM_ANNOUNCE/SM_HEARTBEAT) pick up a changed name on their
// next send with no extra plumbing, since this always reads live from
// g_config rather than a cached copy.
const char *espnow_local_friendly_name();

struct SM_KnownDevice
{
    uint32_t deviceID;
    char friendlyName[24];
    uint8_t deviceType; // SM_DeviceType
    uint32_t lastSeenMs; // millis() timestamp
};

constexpr int kMaxKnownDevices = 16;

// Records (adding or updating) a device as seen just now - called from the
// ESP-NOW receive handler on every SM_ANNOUNCE/SM_HEARTBEAT. If the table
// is full and this is a new deviceID, evicts the least-recently-seen entry.
void espnow_note_device_seen(uint32_t deviceID, const char *friendlyName, uint8_t deviceType);

int espnow_known_device_count();
const SM_KnownDevice *espnow_known_device(int index);
