#pragma once
#include <Arduino.h>
#include "config.h"
#include "presence_logic.h"

// The presence sensor on PIN_PRESENCE: an HC-SR501, an HC-SR602 or a radar (LD2410 family).
// All three give 3.3 V while they detect somebody and 0 V otherwise, so no setting is needed.
// No sensor connected is fine too, and is noticed.
//
// How: under the pull-up, a pin that reads low is being driven low. If it reads high it is
// pulled down for 5 us and let go: a sensor brings it back up, a bare pin stays down. The
// 1k resistor in the sensor's wire keeps the current in those 5 us harmless.

static PresenceLogic presence(PRESENCE_HOLD_S * 1000);

static PinLevel presenceProbe() {
  if (!digitalRead(PIN_PRESENCE)) return PIN_LOW;  // the pull-up is on between probes
  digitalWrite(PIN_PRESENCE, LOW);
  pinMode(PIN_PRESENCE, OUTPUT);
  delayMicroseconds(5);
  pinMode(PIN_PRESENCE, INPUT);
  delayMicroseconds(15);
  const bool high = digitalRead(PIN_PRESENCE);
  pinMode(PIN_PRESENCE, INPUT_PULLUP);
  return high ? PIN_HIGH : PIN_FLOATING;
}

inline int presenceState() { return presence.state(); }

// Call often; it looks at the pin every 20 ms.
inline void presenceUpdate() {
  static uint32_t last = 0;
  if (millis() - last < 20) return;
  last = millis();
  const int before = presenceState();
  presence.update(presenceProbe(), last);
  const int now = presenceState();
  if (now != before) {
    Serial.printf_P(PSTR("Presence: %s\n"), now < 0 ? "no sensor" : now ? "somebody" : "nobody");
  }
}

inline void presenceBegin() {
  pinMode(PIN_PRESENCE, INPUT_PULLUP);
  delay(1);
  presenceUpdate();
}

// delay() that keeps watching the sensor.
inline void presenceDelay(uint32_t ms) {
  const uint32_t t0 = millis();
  do {
    presenceUpdate();
    delay(5);
  } while (millis() - t0 < ms);
}
