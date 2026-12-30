#pragma once
#include <Arduino.h>

extern "C" {
#include "user_interface.h"  // wifi_fpm_*: forced light sleep
}

// Light sleep between reports, the way that was measured to work in
// ESP8266_LivingRoom (its power_save.h has the details):
//   - the radio must be off (wifiOff() in wifi_link.h) or the chip refuses;
//   - the delay() is what sleeps, wifi_fpm_do_sleep() only arms it;
//   - pieces of at most 1 s, or the sleep takes longer than asked and millis(),
//     and with it the clock, falls behind.
//   - lightSleepEnd() before WiFi is used again. Without it the radio never joins a
//     network after a sleep (measured on a D1 mini; WiFi.forceSleepWake() doesn't help).
//
// Not deep sleep: the pins lose their level in it, so the lamp would go out, and it
// would need a wire from D0 to RST.

static const uint32_t SLEEP_PIECE_MS = 500;

inline void lightSleep(uint32_t ms) {
  if (ms > SLEEP_PIECE_MS) ms = SLEEP_PIECE_MS;
  if (ms < 5) ms = 5;
  wifi_fpm_set_sleep_type(LIGHT_SLEEP_T);
  wifi_fpm_open();
  const sint8 rc = wifi_fpm_do_sleep(ms * 1000);
  delay(ms + 1);  // also when it was refused: then this only waits
  wifi_fpm_close();

  static bool logged = false;
  if (rc != 0 && !logged) {
    logged = true;
    Serial.printf_P(PSTR("Sleep: refused by the chip, code %d; waiting awake instead\n"), rc);
  }
}

inline void lightSleepEnd() { wifi_fpm_set_sleep_type(NONE_SLEEP_T); }
