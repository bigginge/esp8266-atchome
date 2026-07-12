#ifndef DISPLAY_H
#define DISPLAY_H

#include <Arduino.h>

// Initialise the MAX7219 dot matrix display via MD_Parola.
void initDisplay();

// Set a new message to scroll across the display.
// The message string must remain valid (not freed) while scrolling.
void setDisplayMessage(const char* message);

// Call this in loop(). Drives the scroll animation.
// Returns true when the current scroll cycle has completed.
bool updateDisplay();

// Show a brief static/scrolling status message (e.g. "Connecting...", "Scanning...").
void showStatus(const char* status);

#endif
