#ifndef CONFIG_H
#define CONFIG_H

// ===== WiFi Settings =====
// Set your WiFi network name and password
#define WIFI_SSID     "YourSSID"
#define WIFI_PASSWORD "YourPassword"

// ===== Location Settings =====
// Set your latitude and longitude (decimal degrees)
// Find yours at: https://www.latlong.net/
#define MY_LATITUDE   51.5074   // TODO: Set your latitude
#define MY_LONGITUDE  -0.1278   // TODO: Set your longitude

// ===== Search Settings =====
#define SEARCH_RADIUS_NM  25      // Search radius in nautical miles (max 250)
#define REFRESH_INTERVAL  30000   // Refresh interval in milliseconds (30s)

// ===== Display Settings =====
#define MAX_DEVICES        4      // Number of 8x8 modules in the chain (8x32 = 4)
#define CLK_PIN            14     // GPIO14 (D5) - Clock
#define DATA_PIN           13     // GPIO13 (D7) - Data In
#define CS_PIN             12     // GPIO12 (D6) - Chip Select
#define SCROLL_SPEED       55     // Scroll speed (ms per frame, higher = slower)
#define DISPLAY_BRIGHTNESS 5      // 0-15

#endif
