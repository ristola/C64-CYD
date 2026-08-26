#pragma once

#include <Arduino.h>

// FCC amateur radio callsign lookup via callook.info's free, unauthenticated
// JSON API (https://callook.info/<callsign>/json) - not part of the C64
// Ultimate's own API, just a general-internet lookup the CYD is well
// positioned to do since it's already on Wi-Fi.

struct CallsignInfo
{
    bool found = false;        // true only if the callsign was VALID
    String callsign;
    String operClass;          // license class, e.g. "EXTRA", "GENERAL"
    String name;
    String addressLine1;
    String addressLine2;
    String grantDate;          // issued
    String expiryDate;
    String frn;
};

// Returns true if the lookup itself succeeded (network + parse), regardless
// of whether the callsign turned out to be valid - check out.found for that.
// Returns false only on network/timeout/parse failure.
bool lookup_callsign(const String &callsign, CallsignInfo &out);
