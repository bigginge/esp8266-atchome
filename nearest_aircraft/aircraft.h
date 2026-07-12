#ifndef AIRCRAFT_H
#define AIRCRAFT_H

#include <Arduino.h>

// Holds all information about the nearest aircraft,
// populated from adsb.fi (live position) and hexdb.io (metadata + route).
struct AircraftInfo {
  // --- From adsb.fi ---
  char hex[8];            // ICAO hex code (e.g. "4010EE")
  char callsign[10];      // Flight callsign (e.g. "EZY1234")
  char registration[10];  // Registration / tail number (e.g. "G-EZBZ")
  char typeCode[6];       // ICAO type designator (e.g. "A319")
  float lat;              // Current latitude
  float lon;              // Current longitude
  int   altitudeFt;       // Barometric altitude in feet
  float groundSpeedKts;   // Ground speed in knots
  float distanceNm;       // Computed distance from our location (nautical miles)

  // --- From hexdb.io aircraft lookup ---
  char manufacturer[20];      // e.g. "Airbus"
  char typeDescription[25];   // e.g. "A319 111"
  char registeredOwner[30];   // e.g. "easyJet Airline"

  // --- From hexdb.io route lookup ---
  char origin[64];        // Origin airport name + country (e.g. "Heathrow Airport, GB")
  char destination[64];   // Destination airport name + country (e.g. "Adolfo Suarez Madrid-Barajas Airport, ES")

  bool valid;             // Whether this struct was successfully populated
};

#endif
