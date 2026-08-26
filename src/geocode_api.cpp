#include "geocode_api.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

namespace
{
    // Standard Maidenhead locator calculation - verified against a known
    // answer (41.714707, -72.728411 -> "FN31pr", W1AW's own published grid).
    String grid_square_from_latlon(double lat, double lon)
    {
        lon += 180.0;
        lat += 90.0;

        int field_lon = static_cast<int>(lon / 20.0);
        int field_lat = static_cast<int>(lat / 10.0);
        int square_lon = static_cast<int>(fmod(lon, 20.0) / 2.0);
        int square_lat = static_cast<int>(fmod(lat, 10.0) / 1.0);
        int sub_lon = static_cast<int>(fmod(lon, 2.0) / (2.0 / 24.0));
        int sub_lat = static_cast<int>(fmod(lat, 1.0) / (1.0 / 24.0));

        String grid;
        grid += static_cast<char>('A' + field_lon);
        grid += static_cast<char>('A' + field_lat);
        grid += String(square_lon);
        grid += String(square_lat);
        grid += static_cast<char>('a' + sub_lon);
        grid += static_cast<char>('a' + sub_lat);
        return grid;
    }

    String url_encode(const String &s)
    {
        String out;
        for (size_t i = 0; i < s.length(); i++)
        {
            char c = s[i];
            if (isalnum(static_cast<unsigned char>(c)))
                out += c;
            else if (c == ' ')
                out += '+';
            else
            {
                char buf[4];
                snprintf(buf, sizeof(buf), "%%%02X", static_cast<unsigned char>(c));
                out += buf;
            }
        }
        return out;
    }
}

bool address_to_grid_square(const String &addressLine1, const String &addressLine2, String &out)
{
    if (WiFi.status() != WL_CONNECTED || addressLine1.length() == 0)
        return false;

    String oneLine = addressLine1 + " " + addressLine2;

    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    http.setConnectTimeout(4000);
    http.setTimeout(5000);
    String url = "https://geocoding.geo.census.gov/geocoder/locations/onelineaddress?address=" +
                 url_encode(oneLine) + "&benchmark=Public_AR_Current&format=json";
    if (!http.begin(client, url))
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

    JsonArray matches = doc["result"]["addressMatches"].as<JsonArray>();
    if (matches.size() == 0)
        return false;

    double lon = matches[0]["coordinates"]["x"] | 0.0;
    double lat = matches[0]["coordinates"]["y"] | 0.0;
    if (lat == 0.0 && lon == 0.0)
        return false;

    out = grid_square_from_latlon(lat, lon);
    return true;
}
