#pragma once

#include <Arduino.h>

// Converts a US postal address to its 6-character Maidenhead grid square
// locator (e.g. "FN31pr"), via the free, keyless US Census Bureau geocoder
// (US-only, which matches our use case - FCC-licensed operators always have
// a US address) plus a local lat/lon -> grid square calculation. Returns
// true and fills `out` on success.
bool address_to_grid_square(const String &addressLine1, const String &addressLine2, String &out);
