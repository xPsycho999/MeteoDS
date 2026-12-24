#pragma once
#include "weather.h"
#include <stdbool.h>

// Approximate the current location from the console's public IP (ip-api.com,
// plain HTTP). Fills `out` (name + lat/lon) on success. Best-effort only —
// IP geolocation is city-level and can be wrong behind VPNs.
bool geoLocateByIP(City *out);

// Look up a place by name via Open-Meteo's geocoding API (German results).
// Takes the first match and fills `out` on GEO_FOUND.
typedef enum { GEO_FOUND, GEO_NOT_FOUND, GEO_NO_CONNECTION } GeoResult;
GeoResult geoSearchCity(const char *query, City *out);
