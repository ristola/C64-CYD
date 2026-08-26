#include "ultimate_api.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>

namespace
{
    String base_url(const AppConfig &cfg)
    {
        String url = "http://";
        url += cfg.ultimate_host;
        return url;
    }

    // Category names contain spaces ("Drive A Settings") - the only special
    // character actually seen in this API's category list.
    String url_encode_spaces(const String &s)
    {
        String out = s;
        out.replace(" ", "%20");
        return out;
    }

    void apply_auth(HTTPClient &http, const AppConfig &cfg)
    {
        if (cfg.ultimate_password.length() > 0)
            http.addHeader("X-Password", cfg.ultimate_password);
    }

    // Without an explicit connect timeout, an unreachable host (wrong/stale
    // IP, device powered off, etc.) blocks on the OS-level TCP connect
    // timeout - tens of seconds by default - which freezes the whole main
    // loop (including touch handling) for that entire window. ui_home's
    // status refresh calls get_json()/put_no_body() every 3s, so a bad host
    // would otherwise make the UI appear to hang/stop responding on a timer.
    constexpr uint16_t kConnectTimeoutMs = 800;

    // PUT with no body, e.g. /v1/machine:reset
    bool put_no_body(const AppConfig &cfg, const String &path)
    {
        if (WiFi.status() != WL_CONNECTED || !cfg.isUltimateConfigured())
            return false;

        HTTPClient http;
        http.setConnectTimeout(kConnectTimeoutMs);
        http.setTimeout(2000);
        http.begin(base_url(cfg) + path);
        apply_auth(http, cfg);
        int code = http.sendRequest("PUT");
        http.end();
        return code >= 200 && code < 300;
    }

    // GET returning the raw JSON body. Returns true on HTTP 2xx.
    bool get_json(const AppConfig &cfg, const String &path, String &bodyOut)
    {
        if (WiFi.status() != WL_CONNECTED || !cfg.isUltimateConfigured())
            return false;

        HTTPClient http;
        http.setConnectTimeout(kConnectTimeoutMs);
        http.setTimeout(2000);
        http.begin(base_url(cfg) + path);
        apply_auth(http, cfg);
        int code = http.GET();
        bool ok = code >= 200 && code < 300;
        if (ok)
            bodyOut = http.getString();
        http.end();
        return ok;
    }

    // POST a small JSON body, e.g. /v1/machine:input's key-event payload.
    bool post_json_body(const AppConfig &cfg, const String &path, const String &jsonBody)
    {
        if (WiFi.status() != WL_CONNECTED || !cfg.isUltimateConfigured())
            return false;

        HTTPClient http;
        http.setConnectTimeout(kConnectTimeoutMs);
        http.setTimeout(2000);
        http.begin(base_url(cfg) + path);
        apply_auth(http, cfg);
        http.addHeader("Content-Type", "application/json");
        int code = http.POST(jsonBody);
        http.end();
        return code >= 200 && code < 300;
    }

    // POST a stream of known size as the raw request body. Connect timeout
    // is still short (a reachable host should ACK quickly), but the overall
    // timeout is longer to give a large disk image time to actually upload.
    bool post_stream(const AppConfig &cfg, const String &path, Stream &data, size_t size)
    {
        if (WiFi.status() != WL_CONNECTED || !cfg.isUltimateConfigured())
            return false;

        HTTPClient http;
        http.setConnectTimeout(kConnectTimeoutMs);
        http.setTimeout(15000);
        http.begin(base_url(cfg) + path);
        apply_auth(http, cfg);
        http.addHeader("Content-Type", "application/octet-stream");
        int code = http.sendRequest("POST", &data, size);
        http.end();
        return code >= 200 && code < 300;
    }
}

bool ultimate_machine_action(const AppConfig &cfg, const char *action)
{
    return put_no_body(cfg, String("/v1/machine:") + action);
}

bool ultimate_send_key(const AppConfig &cfg, const char *key)
{
    String body = "{\"events\":[{\"kind\":\"keyboard\",\"inputs\":[\"" + String(key) + "\"],\"transition\":\"tap\"}]}";
    return post_json_body(cfg, "/v1/machine:input", body);
}

bool ultimate_get_info(const AppConfig &cfg, UltimateInfo &out)
{
    String body;
    if (!get_json(cfg, "/v1/info", body))
        return false;

    JsonDocument doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok)
        return false;

    out.product = doc["product"] | "";
    out.firmware_version = doc["firmware_version"] | "";
    out.hostname = doc["hostname"] | "";
    return true;
}

bool ultimate_probe_host(const String &host, UltimateInfo &out, uint16_t timeoutMs)
{
    if (WiFi.status() != WL_CONNECTED)
        return false;

    HTTPClient http;
    http.setConnectTimeout(timeoutMs);
    http.setTimeout(timeoutMs);
    if (!http.begin("http://" + host + "/v1/info"))
        return false;
    int code = http.GET();
    if (code < 200 || code >= 300)
    {
        http.end();
        return false;
    }
    String body = http.getString();
    http.end();

    JsonDocument doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok)
        return false;

    String product = doc["product"] | "";
    if (!product.startsWith("Ultimate") && !product.startsWith("1541 Ultimate"))
        return false;

    out.product = product;
    out.firmware_version = doc["firmware_version"] | "";
    out.hostname = doc["hostname"] | "";
    return true;
}

bool ultimate_get_drives(const AppConfig &cfg, std::vector<DriveStatus> &out)
{
    out.clear();

    String body;
    if (!get_json(cfg, "/v1/drives", body))
        return false;

    JsonDocument doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok)
        return false;

    JsonArray drives = doc["drives"].as<JsonArray>();
    for (JsonObject entry : drives)
    {
        for (JsonPair kv : entry)
        {
            DriveStatus d;
            d.id = kv.key().c_str();
            JsonObject info = kv.value().as<JsonObject>();
            d.enabled = info["enabled"] | false;
            d.bus_id = info["bus_id"] | 0;
            d.type = info["type"] | "";
            d.image_file = info["image_file"] | "";
            out.push_back(d);
        }
    }
    return true;
}

bool ultimate_get_config_categories(const AppConfig &cfg, std::vector<String> &out)
{
    out.clear();

    String body;
    if (!get_json(cfg, "/v1/configs", body))
        return false;

    JsonDocument doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok)
        return false;

    JsonArray categories = doc["categories"].as<JsonArray>();
    for (JsonVariant c : categories)
        out.push_back(c.as<String>());
    return true;
}

bool ultimate_get_config_items(const AppConfig &cfg, const String &category, std::vector<ConfigItem> &out)
{
    out.clear();

    String body;
    if (!get_json(cfg, "/v1/configs/" + url_encode_spaces(category), body))
        return false;

    JsonDocument doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok)
        return false;

    // The category name is echoed back as the sole top-level key (besides
    // "errors"), wrapping the item:value map.
    JsonObject items = doc[category].as<JsonObject>();
    for (JsonPair kv : items)
    {
        ConfigItem item;
        item.key = kv.key().c_str();
        item.value = kv.value().as<String>();
        out.push_back(item);
    }
    return true;
}

bool ultimate_mount_image(const AppConfig &cfg, const String &drive, Stream &data,
                           size_t size, const String &type, const String &mode)
{
    String path = "/v1/drives/" + drive + ":mount?";
    if (type.length() > 0)
        path += "type=" + type + "&";
    if (mode.length() > 0)
        path += "mode=" + mode + "&";
    return post_stream(cfg, path, data, size);
}

bool ultimate_run_prg(const AppConfig &cfg, Stream &data, size_t size, bool runAfterLoad)
{
    const char *path = runAfterLoad ? "/v1/runners:run_prg" : "/v1/runners:load_prg";
    return post_stream(cfg, path, data, size);
}

bool ultimate_run_crt(const AppConfig &cfg, Stream &data, size_t size)
{
    return post_stream(cfg, "/v1/runners:run_crt", data, size);
}

bool ultimate_sidplay(const AppConfig &cfg, Stream &data, size_t size, int songNumber)
{
    String path = "/v1/runners:sidplay";
    if (songNumber > 0)
        path += "?songnr=" + String(songNumber);
    return post_stream(cfg, path, data, size);
}
