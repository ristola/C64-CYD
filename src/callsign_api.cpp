#include "callsign_api.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

bool lookup_callsign(const String &callsign, CallsignInfo &out)
{
    out = CallsignInfo();
    if (WiFi.status() != WL_CONNECTED || callsign.length() == 0)
        return false;

    // callook.info redirects plain HTTP to HTTPS. setInsecure() skips
    // certificate validation - acceptable here since this is a read-only
    // lookup of public FCC license data, not anything sensitive.
    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    http.setConnectTimeout(4000);
    http.setTimeout(5000);
    if (!http.begin(client, "https://callook.info/" + callsign + "/json"))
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

    String status = doc["status"] | "";
    if (status != "VALID")
        return true; // reached the API fine, callsign just isn't valid/found

    out.found = true;
    out.callsign = doc["current"]["callsign"] | "";
    out.operClass = doc["current"]["operClass"] | "";
    out.name = doc["name"] | "";
    out.addressLine1 = doc["address"]["line1"] | "";
    out.addressLine2 = doc["address"]["line2"] | "";
    out.grantDate = doc["otherInfo"]["grantDate"] | "";
    out.expiryDate = doc["otherInfo"]["expiryDate"] | "";
    out.frn = doc["otherInfo"]["frn"] | "";
    return true;
}
