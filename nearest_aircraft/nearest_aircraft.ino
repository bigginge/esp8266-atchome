// =============================================================================
// Nearest Aircraft Tracker for ESP8266
// =============================================================================
//
// Displays the nearest aircraft to your location on a MAX7219 8x32 dot matrix.
// Shows: Registration, Make/Model, Airline, Flight Number, Origin > Destination
//
// Data sources:
//   - adsb.fi    — live aircraft positions (ADS-B community feed)
//   - hexdb.io   — aircraft details and flight route lookup
//
// Hardware:
//   - ESP8266 NodeMCU
//   - MAX7219 Dot Matrix Module 8x32 (4 x 8x8 chained)
//
// Libraries required:
//   - MD_Parola       (display engine)
//   - MD_MAX72XX      (MAX7219 driver, installed with MD_Parola)
//   - ArduinoJson v7+ (JSON parsing with streaming/filtering)
//
// Configuration:
//   Copy config.example.h to config.h and set your WiFi credentials,
//   latitude/longitude, and display preferences.
//
// =============================================================================

#include <ESP8266WiFi.h>
#include "config.h"
#include "aircraft.h"
#include "api_client.h"
#include "display.h"

// Buffer for the formatted display message
static char displayBuffer[256];

// Timestamp of the last API fetch
static unsigned long lastFetch = 0;

// Whether the initial fetch has been done
static bool initialFetchDone = false;

// Track consecutive failures for backoff
static int consecutiveFailures = 0;

// ---------------------------------------------------------------------------
// WiFi connection with auto-reconnect
// ---------------------------------------------------------------------------
void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  Serial.printf("[WiFi] Connecting to %s", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(true);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 60) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n[WiFi] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("\n[WiFi] Connection failed — will retry");
  }
}

// ---------------------------------------------------------------------------
// Fetch aircraft data and update the display
// ---------------------------------------------------------------------------
void fetchAndDisplay() {
  // Ensure WiFi is connected
  if (WiFi.status() != WL_CONNECTED) {
    showStatus("No WiFi...");
    connectWiFi();
    if (WiFi.status() != WL_CONNECTED) return;
  }

  AircraftInfo aircraft;
  memset(&aircraft, 0, sizeof(aircraft));

  Serial.printf("\n[Heap] Before fetch: %u bytes free\n", ESP.getFreeHeap());

  // Step 1: Find the nearest aircraft
  if (fetchNearestAircraft(MY_LATITUDE, MY_LONGITUDE, SEARCH_RADIUS_NM, aircraft)) {
    // Step 2: Enrich with aircraft details (non-fatal if this fails)
    delay(200); // Small delay to respect rate limits
    fetchAircraftDetails(aircraft);

    // Step 3: Enrich with route info (non-fatal if this fails)
    delay(200);
    fetchRouteInfo(aircraft);

    // Step 4: Format and display
    formatDisplayMessage(aircraft, displayBuffer, sizeof(displayBuffer));
    setDisplayMessage(displayBuffer);

    consecutiveFailures = 0;
  } else {
    consecutiveFailures++;
    setDisplayMessage("No aircraft nearby");
    Serial.printf("[Main] No aircraft found (failures: %d)\n", consecutiveFailures);
  }

  Serial.printf("[Heap] After fetch: %u bytes free\n", ESP.getFreeHeap());
  lastFetch = millis();
}

// ---------------------------------------------------------------------------
// Arduino setup
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(100);

  Serial.println();
  Serial.println("================================");
  Serial.println(" Nearest Aircraft Tracker v1.0");
  Serial.println("================================");
  Serial.printf("Location: %.4f, %.4f\n", MY_LATITUDE, MY_LONGITUDE);
  Serial.printf("Radius: %d nm\n", SEARCH_RADIUS_NM);
  Serial.printf("Refresh: %d ms\n", REFRESH_INTERVAL);
  Serial.printf("[Heap] Initial: %u bytes free\n", ESP.getFreeHeap());

  // Initialise the display
  initDisplay();
  showStatus("Starting...");

  // Connect to WiFi
  connectWiFi();

  if (WiFi.status() == WL_CONNECTED) {
    showStatus("Scanning...");
    fetchAndDisplay();
    initialFetchDone = true;
  } else {
    setDisplayMessage("WiFi failed");
  }
}

// ---------------------------------------------------------------------------
// Arduino main loop
// ---------------------------------------------------------------------------
void loop() {
  // Drive the display animation
  bool scrollComplete = updateDisplay();

  // Check if it's time for a new fetch
  unsigned long now = millis();
  unsigned long elapsed = now - lastFetch;

  // Use backoff if we're getting repeated failures
  unsigned long interval = REFRESH_INTERVAL;
  if (consecutiveFailures > 3) {
    interval = REFRESH_INTERVAL * 2; // Double the interval after repeated failures
  }
  if (consecutiveFailures > 10) {
    interval = REFRESH_INTERVAL * 4; // Quadruple after many failures
  }

  // Fetch new data when:
  // 1. The scroll has completed at least once AND the interval has elapsed, OR
  // 2. We haven't done the initial fetch yet
  if (!initialFetchDone || (scrollComplete && elapsed >= interval)) {
    fetchAndDisplay();
    initialFetchDone = true;
  }

  // Feed the watchdog
  yield();
}
