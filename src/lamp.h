#pragma once
#include <Arduino.h>
#include "config.h"
#include "lamp_command.h"

// The lamp output on PIN_LAMP. The pin keeps its level while the board sleeps, so
// a lamp that is on stays on. After a restart it is off until the retained command
// arrives from the broker.

static bool lampOn = false;

inline void lampSet(bool on) {
  lampOn = on;
  digitalWrite(PIN_LAMP, on ? LAMP_ON_LEVEL : !LAMP_ON_LEVEL);
}

inline void lampBegin() {
  lampSet(false);  // level first, then output: no flash at power-on
  pinMode(PIN_LAMP, OUTPUT);
}

inline void lampCommand(const char *text) {
  const int on = lampParse(text);
  if (on < 0) {
    Serial.println(F("Lamp: command not understood, expected {\"lamp\":0} or {\"lamp\":1}"));
    return;
  }
  Serial.printf_P(PSTR("Lamp: %s\n"), on ? "on" : "off");
  lampSet(on);
}
