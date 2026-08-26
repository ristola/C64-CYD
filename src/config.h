#pragma once

#include <Arduino.h>

// Persisted (NVS) settings: Wi-Fi credentials and Ultimate connection info.
struct AppConfig
{
    static constexpr int kMaxSavedNetworks = 8;

    // Previously-joined networks, keyed by SSID, so re-selecting one from a
    // scan (e.g. after moving to a different AP) can join it directly
    // without re-entering the password.
    String saved_ssids[kMaxSavedNetworks];
    String saved_passwords[kMaxSavedNetworks];
    int saved_network_count = 0;

    String wifi_ssid;         // currently-active network, applied at boot
    String wifi_password;
    String ultimate_host;     // hostname or IP, no scheme/port
    String ultimate_password; // sent as X-Password header if non-empty
    String operator_callsign; // amateur radio callsign, Setup page, always uppercase

    // Cached FCC license lookup result for operator_callsign, so the Details
    // page can show it without a network round-trip - only refreshed when
    // the user explicitly taps Refresh. cs_cached_for is compared against
    // operator_callsign to tell "cached" from "stale/never fetched".
    String cs_cached_for;
    String cs_name;
    String cs_address_line1;
    String cs_address_line2;
    String cs_class;
    String cs_grant_date;
    String cs_expiry_date;
    String cs_frn;

    // Grid square locator derived from the cached address above (geocoded
    // once, then reused) - grid_square_for is compared against
    // operator_callsign the same way cs_cached_for is.
    String grid_square_for;
    String grid_square;

    // Backlight screen saver: after this many seconds with no touch input,
    // the backlight is turned off (any touch turns it back on). Timeout is
    // only meaningful while enabled is true.
    bool screensaver_enabled = true;
    int screensaver_timeout_sec = 60;

    // ESP-NOW ShackMate friendly name, editable on the ESP NOW page.
    // SM_DeviceIdentity.friendlyName is a fixed char[24] (23 chars + NUL) -
    // kept clamped to that length wherever it's set.
    String espnow_friendly_name = "Ultimate - 01";

    bool isWifiConfigured() const { return wifi_ssid.length() > 0; }
    bool isUltimateConfigured() const { return ultimate_host.length() > 0; }

    // Looks up a previously-saved password for `ssid`. Returns false (and
    // leaves passwordOut untouched) if this SSID was never saved.
    bool findSavedPassword(const String &ssid, String &passwordOut) const;

    // Adds or updates (by SSID) a saved network. If the table is full and
    // `ssid` isn't already in it, the oldest entry is evicted.
    void rememberNetwork(const String &ssid, const String &password);
};

// Loads settings from NVS into `out`. Missing keys default to empty strings.
void config_load(AppConfig &out);

// Persists `in` to NVS.
void config_save(const AppConfig &in);

// Wipes all persisted settings (Wi-Fi, saved networks, Ultimate host/password)
// from NVS. Does not touch `out` in memory - call config_load() afterwards
// (typically after a reboot) to pick up the now-empty defaults.
void config_clear();
