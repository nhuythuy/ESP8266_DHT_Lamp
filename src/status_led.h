#pragma once
#include <Arduino.h>
#include "config.h"

// The blue LED on the ESP module (active low):
//   on              awake: reading, connecting, reporting
//   blinking fast   the WiFi setup network is open
//   off             asleep
inline void ledSet(bool on) { digitalWrite(PIN_LED, on ? LOW : HIGH); }

inline void ledBegin() {
  ledSet(true);
  pinMode(PIN_LED, OUTPUT);
}

inline void ledBlink() { ledSet((millis() / 100) % 2); }
