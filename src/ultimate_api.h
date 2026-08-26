#pragma once

#include <Arduino.h>
#include <Stream.h>
#include <vector>

#include "config.h"

// Thin REST client for the Ultimate 64 / 1541 Ultimate network API.
// Reference: https://github.com/GideonZ/1541u-documentation (api/api_calls.rst)
// Base URL: http://<host>/v1/... ; JSON responses; optional X-Password header.

struct DriveStatus
{
    String id;         // "a", "b", "softiec", ...
    bool enabled = false;
    int bus_id = 0;
    String type;        // "1541", "1571", "1581", "DOS emulation", ...
    String image_file;   // mounted image filename, empty if none
};

struct UltimateInfo
{
    String product;
    String firmware_version;
    String hostname;
};

// Machine control: action is one of "reset","reboot","pause","resume","poweroff","menu_button".
// Returns true on HTTP 2xx.
bool ultimate_machine_action(const AppConfig &cfg, const char *action);

// POST /v1/machine:input - a single "tap" keyboard event, for navigating the
// on-device menu (Up/Down/Left/Enter, etc.) once it's open. "return" is
// confirmed to work for Enter; other key names are best-effort guesses
// pending hardware confirmation of the Ultimate's actual key-name list.
bool ultimate_send_key(const AppConfig &cfg, const char *key);

// GET /v1/info. Returns true and fills `out` on success.
bool ultimate_get_info(const AppConfig &cfg, UltimateInfo &out);

// GET http://<host>/v1/info directly, ignoring AppConfig - for network
// discovery, where the host being probed isn't the configured one (or isn't
// known to be an Ultimate at all) yet. Uses a short timeout suited to
// scanning many hosts. Returns true and fills `out` only if the host
// actually identifies itself as an Ultimate product.
bool ultimate_probe_host(const String &host, UltimateInfo &out, uint16_t timeoutMs = 200);

// GET /v1/drives. Returns true and fills `out` on success (out is cleared first).
bool ultimate_get_drives(const AppConfig &cfg, std::vector<DriveStatus> &out);

struct ConfigItem
{
    String key;
    String value;
};

// GET /v1/configs - the list of configuration category names (e.g. "Drive A
// Settings", "Network settings"). Returns true and fills `out` on success.
bool ultimate_get_config_categories(const AppConfig &cfg, std::vector<String> &out);

// GET /v1/configs/<category> - every item (name + current value, stringified)
// within one category. Returns true and fills `out` on success.
bool ultimate_get_config_items(const AppConfig &cfg, const String &category, std::vector<ConfigItem> &out);

// POST /v1/drives/<drive>:mount with the image bytes as the request body.
// `drive` is a single-letter id ("a","b","c","d"). `type` (d64/g64/d71/g71/d81) and
// `mode` (readwrite/readonly/unlinked) are optional; pass "" to omit.
bool ultimate_mount_image(const AppConfig &cfg, const String &drive, Stream &data,
                           size_t size, const String &type, const String &mode);

// POST /v1/runners:run_prg (loads and runs) or :load_prg (loads only) with PRG bytes as body.
bool ultimate_run_prg(const AppConfig &cfg, Stream &data, size_t size, bool runAfterLoad);

// POST /v1/runners:run_crt with CRT bytes as body.
bool ultimate_run_crt(const AppConfig &cfg, Stream &data, size_t size);

// POST /v1/runners:sidplay with SID bytes as body. songNumber <= 0 means "default".
bool ultimate_sidplay(const AppConfig &cfg, Stream &data, size_t size, int songNumber);
