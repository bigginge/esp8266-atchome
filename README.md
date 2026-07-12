# esp8266-atchome — Nearest Aircraft Tracker

An ESP8266-based tracker that displays the nearest aircraft to your location on a MAX7219 dot matrix display. It shows the aircraft's registration, make/model, airline, flight number, and route (origin → destination).

## Features

- **Real-time ADS-B tracking** via [adsb.fi](https://adsb.fi/) open data API
- **Aircraft details** (make, model, airline) from [hexdb.io](https://hexdb.io/)
- **Flight route lookup** (origin/destination airports) from hexdb.io
- **Auto-refresh** every 30 seconds (configurable)
- **Memory-efficient** — stream-based JSON parsing with filtering
- **Graceful degradation** — displays what it can even if some lookups fail

## Hardware

| Component | Details |
|:---|:---|
| **Microcontroller** | ESP8266 NodeMCU (ESP-12E) |
| **Display** | MAX7219 Dot Matrix Module 8×32 (4 × 8×8 chained) |

### Wiring

| MAX7219 Pin | NodeMCU Pin | GPIO |
|:---|:---|:---|
| VCC | 5V (or external 5V) | — |
| GND | GND | — |
| DIN (Data In) | D7 | GPIO13 |
| CS (Chip Select) | D6 | GPIO12 |
| CLK (Clock) | D5 | GPIO14 |

> **Note:** For reliable operation, power the MAX7219 from an external 5V supply rather than the NodeMCU's VIN pin.

## Reproducing the Setup & Build Process

You can build this project using either the Arduino IDE or the `arduino-cli`. 

### 1. Install USB Drivers
Depending on your specific NodeMCU board, you may need to install the USB to UART Bridge driver for your computer to recognize it on a COM port.
- For boards with a **CP2102** chip, download and install the [Silicon Labs CP210x driver](https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers?tab=downloads).
- For boards with a **CH340** chip, install the CH340 driver.

### 2. Configuration
1. Copy `config.example.h` to `config.h`:
   ```bash
   cp nearest_aircraft/config.example.h nearest_aircraft/config.h
   ```
2. Edit `config.h` and set your **WiFi SSID and password** and **latitude/longitude** (find yours at [latlong.net](https://www.latlong.net/)).
   *(Note: `config.h` is git-ignored to protect your credentials.)*

### 3A. Building via Command Line (`arduino-cli`) - Recommended

This is the exact sequence of commands to set up the toolchain and flash the board from scratch using PowerShell:

```powershell
# 1. Initialize config and add the ESP8266 board manager URL
arduino-cli config init --overwrite
arduino-cli config set board_manager.additional_urls http://arduino.esp8266.com/stable/package_esp8266com_index.json

# 2. Update the core index and install the ESP8266 core
arduino-cli core update-index
arduino-cli core install esp8266:esp8266

# 3. Install required libraries
arduino-cli lib install "MD_Parola" "MD_MAX72XX" "ArduinoJson"

# 4. Compile and upload to the board (replace COM4 with your actual port)
arduino-cli compile -p COM4 -u --fqbn esp8266:esp8266:nodemcuv2 nearest_aircraft
```

### 3B. Building via Arduino IDE

1. Install the [Arduino IDE](https://www.arduino.cc/en/software).
2. Go to **File → Preferences**, add `http://arduino.esp8266.com/stable/package_esp8266com_index.json` to "Additional Board Manager URLs".
3. Go to **Tools → Board → Board Manager**, search for `esp8266` and install it.
4. Go to **Tools → Manage Libraries**, and install:
   - `MD_Parola`
   - `ArduinoJson` (v7+)
5. Open `nearest_aircraft.ino`, select `NodeMCU 1.0 (ESP-12E Module)` under Boards, select your COM port, and click **Upload**.

## Troubleshooting

| Problem | Solution |
|:---|:---|
| Text is garbled, rotated, or mirrored | Different manufacturers wire the MAX7219 modules differently. Open `display.cpp` and change `HARDWARE_TYPE`. We are currently using `ICSTATION_HW`. If you switch modules, you may need to try `FC16_HW`, `GENERIC_HW`, or `PAROLA_HW`. |
| Display too dim/bright | Adjust `DISPLAY_BRIGHTNESS` (0–15) in `config.h` |
| Text scrolls too fast/slow | Adjust `SCROLL_SPEED` in `config.h` (higher number = slower) |
| "No aircraft nearby" always shown | Increase `SEARCH_RADIUS_NM` in `config.h`, or check your coordinates |
| WiFi won't connect | Check SSID/password in `config.h`, ensure 2.4GHz network |

## Project Structure
```
esp8266-atchome/
├── .gitignore
├── README.md
└── nearest_aircraft/
    ├── nearest_aircraft.ino   — Main sketch
    ├── config.example.h       — Config template (checked in)
    ├── config.h               — Your config (gitignored)
    ├── aircraft.h             — Aircraft data structure
    ├── api_client.h           — API function declarations
    ├── api_client.cpp         — API implementation
    ├── display.h              — Display function declarations
    └── display.cpp            — Display implementation
```
