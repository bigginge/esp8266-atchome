#include "api_client.h"
#include "config.h"

#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <math.h>

// ---------------------------------------------------------------------------
// Haversine distance (returns nautical miles)
// ---------------------------------------------------------------------------
static float haversineDistance(float lat1, float lon1, float lat2, float lon2) {
  const float R = 3440.065f; // Earth radius in nautical miles
  float dLat = radians(lat2 - lat1);
  float dLon = radians(lon2 - lon1);
  float a = sin(dLat / 2.0f) * sin(dLat / 2.0f) +
            cos(radians(lat1)) * cos(radians(lat2)) *
            sin(dLon / 2.0f) * sin(dLon / 2.0f);
  float c = 2.0f * atan2(sqrt(a), sqrt(1.0f - a));
  return R * c;
}

// ---------------------------------------------------------------------------
// Helper: safely copy a JSON string field into a fixed-size char buffer.
// ---------------------------------------------------------------------------
static void safeJsonCopy(char* dest, size_t destSize, JsonObject& obj, const char* key) {
  if (obj[key].is<const char*>()) {
    const char* val = obj[key].as<const char*>();
    // Trim leading/trailing spaces (adsb.fi pads callsigns)
    while (*val == ' ') val++;
    strncpy(dest, val, destSize - 1);
    dest[destSize - 1] = '\0';
    // Trim trailing spaces
    size_t len = strlen(dest);
    while (len > 0 && dest[len - 1] == ' ') {
      dest[--len] = '\0';
    }
  }
}

// ---------------------------------------------------------------------------
// fetchNearestAircraft — query adsb.fi for nearby aircraft, find the closest
// ---------------------------------------------------------------------------
bool fetchNearestAircraft(float myLat, float myLon, int radiusNm, AircraftInfo& out) {
  WiFiClientSecure client;
  client.setInsecure(); // Skip certificate verification (hobby project)

  HTTPClient http;

  // Build URL: https://opendata.adsb.fi/api/v3/lat/{lat}/lon/{lon}/dist/{dist}
  char url[128];
  snprintf(url, sizeof(url),
    "https://opendata.adsb.fi/api/v3/lat/%.4f/lon/%.4f/dist/%d",
    myLat, myLon, radiusNm);

  Serial.printf("[adsb.fi] Fetching: %s\n", url);

  if (!http.begin(client, url)) {
    Serial.println("[adsb.fi] Connection failed");
    return false;
  }

  http.addHeader("Accept-Encoding", "identity"); // ESP8266 can't decompress gzip
  int httpCode = http.GET();

  if (httpCode != HTTP_CODE_OK) {
    Serial.printf("[adsb.fi] HTTP error: %d\n", httpCode);
    http.end();
    return false;
  }

  // Set up a filter so ArduinoJson only keeps the fields we care about.
  // This dramatically reduces memory usage for large responses.
  JsonDocument filter;
  filter["ac"][0]["hex"] = true;
  filter["ac"][0]["flight"] = true;
  filter["ac"][0]["r"] = true;
  filter["ac"][0]["t"] = true;
  filter["ac"][0]["lat"] = true;
  filter["ac"][0]["lon"] = true;
  filter["ac"][0]["alt_baro"] = true;
  filter["ac"][0]["gs"] = true;

  // Parse directly from the HTTP stream to save RAM
  JsonDocument doc;
  WiFiClient* stream = http.getStreamPtr();
  DeserializationError err = deserializeJson(doc, *stream,
    DeserializationOption::Filter(filter));

  http.end();

  if (err) {
    Serial.printf("[adsb.fi] JSON parse error: %s\n", err.c_str());
    return false;
  }

  JsonArray aircraft = doc["ac"].as<JsonArray>();
  if (aircraft.isNull() || aircraft.size() == 0) {
    Serial.println("[adsb.fi] No aircraft in range");
    return false;
  }

  Serial.printf("[adsb.fi] Found %d aircraft\n", aircraft.size());

  // Find the nearest aircraft that has a valid position
  float minDist = 99999.0f;
  int nearestIdx = -1;

  for (size_t i = 0; i < aircraft.size(); i++) {
    JsonObject ac = aircraft[i].as<JsonObject>();
    if (ac["lat"].is<float>() && ac["lon"].is<float>()) {
      float acLat = ac["lat"].as<float>();
      float acLon = ac["lon"].as<float>();
      float dist = haversineDistance(myLat, myLon, acLat, acLon);
      if (dist < minDist) {
        minDist = dist;
        nearestIdx = i;
      }
    }
  }

  if (nearestIdx < 0) {
    Serial.println("[adsb.fi] No aircraft with valid position");
    return false;
  }

  // Populate the output struct from the nearest aircraft
  JsonObject nearest = aircraft[nearestIdx].as<JsonObject>();

  memset(&out, 0, sizeof(out));
  safeJsonCopy(out.hex, sizeof(out.hex), nearest, "hex");
  safeJsonCopy(out.callsign, sizeof(out.callsign), nearest, "flight");
  safeJsonCopy(out.registration, sizeof(out.registration), nearest, "r");
  safeJsonCopy(out.typeCode, sizeof(out.typeCode), nearest, "t");

  out.lat = nearest["lat"].as<float>();
  out.lon = nearest["lon"].as<float>();
  out.distanceNm = minDist;

  if (nearest["alt_baro"].is<int>()) {
    out.altitudeFt = nearest["alt_baro"].as<int>();
  } else if (nearest["alt_baro"].is<const char*>()) {
    // adsb.fi sometimes returns "ground" as a string
    out.altitudeFt = 0;
  }

  if (nearest["gs"].is<float>()) {
    out.groundSpeedKts = nearest["gs"].as<float>();
  }

  out.valid = true;

  Serial.printf("[adsb.fi] Nearest: %s (%s) at %.1fnm, %dft\n",
    out.hex, out.callsign, out.distanceNm, out.altitudeFt);

  return true;
}

// ---------------------------------------------------------------------------
// fetchAircraftDetails — enrich with make/model/owner from hexdb.io
// ---------------------------------------------------------------------------
bool fetchAircraftDetails(AircraftInfo& aircraft) {
  if (strlen(aircraft.hex) == 0) return false;

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;

  // Build URL: https://hexdb.io/api/v1/aircraft/{hex}
  char url[64];
  snprintf(url, sizeof(url), "https://hexdb.io/api/v1/aircraft/%s", aircraft.hex);

  Serial.printf("[hexdb] Aircraft lookup: %s\n", url);

  if (!http.begin(client, url)) {
    Serial.println("[hexdb] Connection failed");
    return false;
  }

  int httpCode = http.GET();

  if (httpCode != HTTP_CODE_OK) {
    Serial.printf("[hexdb] HTTP error: %d\n", httpCode);
    http.end();
    return false;
  }

  JsonDocument doc;
  WiFiClient* stream = http.getStreamPtr();
  DeserializationError err = deserializeJson(doc, *stream);

  http.end();

  if (err) {
    Serial.printf("[hexdb] JSON parse error: %s\n", err.c_str());
    return false;
  }

  JsonObject obj = doc.as<JsonObject>();
  safeJsonCopy(aircraft.manufacturer, sizeof(aircraft.manufacturer), obj, "Manufacturer");
  safeJsonCopy(aircraft.typeDescription, sizeof(aircraft.typeDescription), obj, "Type");
  safeJsonCopy(aircraft.registeredOwner, sizeof(aircraft.registeredOwner), obj, "RegisteredOwners");

  // If adsb.fi didn't have a registration, use the one from hexdb
  if (strlen(aircraft.registration) == 0) {
    safeJsonCopy(aircraft.registration, sizeof(aircraft.registration), obj, "Registration");
  }

  Serial.printf("[hexdb] %s %s (%s) %s\n",
    aircraft.manufacturer, aircraft.typeDescription,
    aircraft.registeredOwner, aircraft.registration);

  return true;
}

// ---------------------------------------------------------------------------
// fetchAirportInfo — lookup airport name and country by ICAO code
// ---------------------------------------------------------------------------
bool fetchAirportInfo(const char* icao, char* buffer, size_t bufferSize) {
  if (strlen(icao) == 0) return false;

  // Initialize buffer with the ICAO code as fallback
  strncpy(buffer, icao, bufferSize - 1);
  buffer[bufferSize - 1] = '\0';

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;

  char url[80];
  snprintf(url, sizeof(url), "https://hexdb.io/api/v1/airport/icao/%s", icao);

  if (!http.begin(client, url)) {
    return false;
  }

  int httpCode = http.GET();
  if (httpCode != HTTP_CODE_OK) {
    http.end();
    return false;
  }

  JsonDocument doc;
  WiFiClient* stream = http.getStreamPtr();
  DeserializationError err = deserializeJson(doc, *stream);
  http.end();

  if (err) return false;

  if (doc["airport"].is<const char*>() && doc["country_code"].is<const char*>()) {
    snprintf(buffer, bufferSize, "%s, %s", doc["airport"].as<const char*>(), doc["country_code"].as<const char*>());
    return true;
  }

  return false;
}

// ---------------------------------------------------------------------------
// fetchRouteInfo — enrich with origin/destination from hexdb.io
// ---------------------------------------------------------------------------
bool fetchRouteInfo(AircraftInfo& aircraft) {
  if (strlen(aircraft.callsign) == 0) return false;

  char originIcao[10] = {0};
  char destIcao[10] = {0};
  bool foundRoute = false;

  {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;

    char url[80];
    snprintf(url, sizeof(url), "https://hexdb.io/api/v1/route/icao/%s", aircraft.callsign);

    Serial.printf("[hexdb] Route lookup: %s\n", url);

    if (http.begin(client, url)) {
      int httpCode = http.GET();
      if (httpCode == HTTP_CODE_OK) {
        JsonDocument doc;
        WiFiClient* stream = http.getStreamPtr();
        DeserializationError err = deserializeJson(doc, *stream);

        if (!err && doc["route"].is<const char*>()) {
          const char* route = doc["route"].as<const char*>();
          Serial.printf("[hexdb] Route: %s\n", route);

          const char* hyphen = strchr(route, '-');
          if (hyphen != NULL) {
            size_t originLen = hyphen - route;
            if (originLen < sizeof(originIcao)) {
              strncpy(originIcao, route, originLen);
            }
            strncpy(destIcao, hyphen + 1, sizeof(destIcao) - 1);
            foundRoute = true;
          }
        } else if (err) {
          Serial.printf("[hexdb] JSON parse error: %s\n", err.c_str());
        }
      } else {
        Serial.printf("[hexdb] HTTP error: %d\n", httpCode);
      }
      http.end();
    } else {
      Serial.println("[hexdb] Connection failed");
    }
  } // Destroy client and free heap BEFORE the next requests

  if (foundRoute) {
    // Fetch extended info, falling back to ICAO if it fails
    fetchAirportInfo(originIcao, aircraft.origin, sizeof(aircraft.origin));
    fetchAirportInfo(destIcao, aircraft.destination, sizeof(aircraft.destination));

    Serial.printf("[hexdb] %s -> %s\n", aircraft.origin, aircraft.destination);
    return true;
  }

  return false;
}

// ---------------------------------------------------------------------------
// formatDisplayMessage — compose the scrolling display string
// ---------------------------------------------------------------------------
void formatDisplayMessage(const AircraftInfo& aircraft, char* buffer, size_t bufferSize) {
  // Build: "MFR TYPE REG | OWNER CALLSIGN | ORIG -> DEST"
  // Skip sections where data is unavailable

  buffer[0] = '\0';
  size_t pos = 0;
  bool addedAny = false;

  // --- Part 1: MFR TYPE REG ---
  bool part1Added = false;
  if (strlen(aircraft.manufacturer) > 0 && strlen(aircraft.typeDescription) > 0) {
    pos += snprintf(buffer + pos, bufferSize - pos, "%s %s", aircraft.manufacturer, aircraft.typeDescription);
    part1Added = true;
  } else if (strlen(aircraft.typeCode) > 0) {
    pos += snprintf(buffer + pos, bufferSize - pos, "%s", aircraft.typeCode);
    part1Added = true;
  }

  if (strlen(aircraft.registration) > 0) {
    pos += snprintf(buffer + pos, bufferSize - pos, "%s%s", part1Added ? " " : "", aircraft.registration);
    part1Added = true;
  } else if (strlen(aircraft.hex) > 0) {
    pos += snprintf(buffer + pos, bufferSize - pos, "%s%s", part1Added ? " " : "", aircraft.hex);
    part1Added = true;
  }
  
  if (part1Added) addedAny = true;

  // --- Part 2: OWNER CALLSIGN ---
  bool part2Added = false;
  if (strlen(aircraft.registeredOwner) > 0) {
    if (addedAny) pos += snprintf(buffer + pos, bufferSize - pos, " | ");
    pos += snprintf(buffer + pos, bufferSize - pos, "%s", aircraft.registeredOwner);
    part2Added = true;
  }
  
  if (strlen(aircraft.callsign) > 0) {
    if (!part2Added && addedAny) pos += snprintf(buffer + pos, bufferSize - pos, " | ");
    pos += snprintf(buffer + pos, bufferSize - pos, "%s%s", part2Added ? " " : "", aircraft.callsign);
    part2Added = true;
  }

  if (part2Added) addedAny = true;

  // --- Part 3: ORIG -> DEST ---
  if (strlen(aircraft.origin) > 0 && strlen(aircraft.destination) > 0) {
    if (addedAny) pos += snprintf(buffer + pos, bufferSize - pos, " | ");
    pos += snprintf(buffer + pos, bufferSize - pos, "%s -> %s", aircraft.origin, aircraft.destination);
  }

  // Distance
  if (aircraft.distanceNm > 0) {
    pos += snprintf(buffer + pos, bufferSize - pos, " [%.1fnm]", aircraft.distanceNm);
  }

  Serial.printf("[Display] Message: %s\n", buffer);
}
