#pragma once
#include <stdint.h>

// Deciding from the pin's level whether there is a presence sensor, and whether somebody is
// there. Same rules as the LED matrix boards' presence_indicator.
// No Arduino code in here, so test/run.sh can check it on the PC.

enum PinLevel : uint8_t { PIN_LOW, PIN_HIGH, PIN_FLOATING };  // floating: nothing drives it

struct PresenceLogic {
  static const uint32_t STABLE_MS = 100;   // a level counts after this long
  static const uint32_t SENSOR_MS = 1000;  // driven (or floating) this long: a sensor (or none)

  uint32_t holdMs;
  PinLevel level    = PIN_FLOATING;
  uint32_t levelAt  = 0;
  bool     driven   = false;
  uint32_t drivenAt = 0;
  bool     sensor   = false;
  bool     someone  = false;
  uint32_t lastSeen = 0;

  explicit PresenceLogic(uint32_t hold) : holdMs(hold) {}

  void update(PinLevel now_, uint32_t now) {
    if (now_ != level) { level = now_; levelAt = now; }
    const bool d = level != PIN_FLOATING;
    if (d != driven) { driven = d; drivenAt = now; }
    if (driven != sensor && now - drivenAt >= SENSOR_MS) {
      sensor = driven;
      if (!sensor) someone = false;
    }
    if (!sensor) return;
    if (level == PIN_HIGH && now - levelAt >= STABLE_MS) { someone = true; lastSeen = now; }
    else if (someone && now - lastSeen >= holdMs) someone = false;
  }

  // 1 somebody (now, or within the hold), 0 nobody, -1 no sensor
  int state() const { return !sensor ? -1 : someone ? 1 : 0; }
};
