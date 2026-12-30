#pragma once
#include <Arduino.h>
#include <sys/time.h>
#include <time.h>

// UTC from NTP. It is needed for "ts" in the report, and for checking the dates of
// the broker's certificate, so there is no report before the first sync. The clock
// keeps running during light sleep; every wake-up asks NTP again to correct it.

inline bool timeKnown() { return time(nullptr) > 1700000000; }

// Call when WiFi is up. Waits only as long as the time isn't known at all.
inline bool timeSync() {
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  for (uint32_t t0 = millis(); !timeKnown() && millis() - t0 < 15000;) delay(50);
  if (!timeKnown()) Serial.println(F("Time: no answer from NTP"));
  return timeKnown();
}

// "2026-07-28T08:46:32.508Z"; out needs 32 bytes.
inline void timeIso8601(char *out, size_t n) {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  struct tm t;
  gmtime_r(&tv.tv_sec, &t);
  char s[24];
  strftime(s, sizeof(s), "%Y-%m-%dT%H:%M:%S", &t);
  snprintf(out, n, "%s.%03uZ", s, (unsigned)(tv.tv_usec / 1000) % 1000);
}
