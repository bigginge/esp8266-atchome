#include "display.h"
#include "config.h"

#include <MD_Parola.h>
#include <MD_MAX72xx.h>
#include <SPI.h>

// Hardware type — FC16_HW is the most common for generic 4-in-1 MAX7219 modules.
// Hardware type — GENERIC_HW or PAROLA_HW is often needed if FC16_HW produces garbled text.
#define HARDWARE_TYPE MD_MAX72XX::ICSTATION_HW

// Create the display object using software SPI (bit-banged) since the
// NodeMCU's hardware SPI pins may conflict with other uses.
static MD_Parola display = MD_Parola(HARDWARE_TYPE, DATA_PIN, CLK_PIN, CS_PIN, MAX_DEVICES);

// Buffer to hold the currently displayed message.
// Must persist while the display is scrolling.
static char currentMessage[256] = "";

void initDisplay() {
  display.begin();
  display.setIntensity(DISPLAY_BRIGHTNESS);
  display.displayClear();

  // Configure default scroll parameters
  display.displayScroll(
    currentMessage,
    PA_LEFT,      // Text enters from the right, exits to the left
    PA_SCROLL_LEFT,
    SCROLL_SPEED
  );
}

void setDisplayMessage(const char* message) {
  strncpy(currentMessage, message, sizeof(currentMessage) - 1);
  currentMessage[sizeof(currentMessage) - 1] = '\0';

  display.displayReset();
  display.displayScroll(
    currentMessage,
    PA_LEFT,
    PA_SCROLL_LEFT,
    SCROLL_SPEED
  );
}

bool updateDisplay() {
  if (display.displayAnimate()) {
    // Animation cycle complete — restart the scroll
    display.displayReset();
    return true;
  }
  return false;
}

void showStatus(const char* status) {
  setDisplayMessage(status);
  // Run the display for a moment so the user sees the status
  unsigned long start = millis();
  while (millis() - start < 2000) {
    display.displayAnimate();
    yield(); // Feed the ESP8266 watchdog
  }
}
