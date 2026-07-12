#ifndef API_CLIENT_H
#define API_CLIENT_H

#include <Arduino.h>
#include "aircraft.h"

// Fetches nearby aircraft from adsb.fi, finds the nearest one,
// and populates the basic fields (hex, callsign, registration, type, position).
// Returns true if a nearest aircraft was found.
bool fetchNearestAircraft(float myLat, float myLon, int radiusNm, AircraftInfo& out);

// Enriches the aircraft struct with manufacturer, type description, and
// registered owner by querying hexdb.io with the ICAO hex code.
// Returns true on success. Non-fatal — fields remain empty on failure.
bool fetchAircraftDetails(AircraftInfo& aircraft);

// Enriches the aircraft struct with origin and destination airport codes
// by querying hexdb.io with the callsign.
// Returns true on success. Non-fatal — fields remain empty on failure.
bool fetchRouteInfo(AircraftInfo& aircraft);

// Formats the aircraft info into a display-ready string.
// Output format: "REG | TYPE (MFR) | OWNER | CALLSIGN | ORIG > DEST"
void formatDisplayMessage(const AircraftInfo& aircraft, char* buffer, size_t bufferSize);

#endif
