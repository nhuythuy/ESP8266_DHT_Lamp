#pragma once
#include <Arduino.h>
#include "config.h"
#include "dht_frame.h"
#include "presence.h"

// The DHT11 / DHT22 on PIN_DHT. Which one it is gets detected: the first two good
// readings in a row that agree settle it until the next restart. After that, a
// reading that looks like the other type is thrown away as a transmission error.
// A sensor missing at boot is picked up at a later report.

static const uint32_t DHT_GAP_MS = 2200;  // a DHT22 needs 2 s between readings

static DhtType  dhtType      = DHT_NONE;
static DhtType  dhtCandidate = DHT_NONE;
static uint32_t dhtLastMs    = 0;

inline const char *dhtName() {
  return dhtType == DHT_11 ? "DHT11" : dhtType == DHT_22 ? "DHT22" : "no sensor";
}

// How long the line stays at `level`, in us; -1 if longer than maxUs. In IRAM, so
// that loading code from flash can't stretch a measurement.
static int IRAM_ATTR dhtPulse(int level, uint32_t maxUs) {
  const uint32_t t0 = micros();
  while (GPIP(PIN_DHT) == level) {
    if (micros() - t0 > maxUs) return -1;
  }
  return micros() - t0;
}

static bool IRAM_ATTR dhtReceive(uint8_t b[5]) {
  if (dhtPulse(1, 250) < 0) return false;  // waiting for the sensor to answer
  if (dhtPulse(0, 120) < 0) return false;  // its answer: 80 us low, 80 us high
  if (dhtPulse(1, 120) < 0) return false;
  for (int i = 0; i < 40; i++) {
    const int low  = dhtPulse(0, 120);  // 50 us before each bit
    const int high = dhtPulse(1, 120);  // 26 us = 0, 70 us = 1
    if (low < 0 || high < 0) return false;
    b[i / 8] = (b[i / 8] << 1) | (high > low);
  }
  return true;
}

// One reading, waiting first if the last one was less than DHT_GAP_MS ago.
inline DhtReading dhtSample() {
  while (millis() - dhtLastMs < DHT_GAP_MS) presenceDelay(10);

  uint8_t b[5] = {0};
  digitalWrite(PIN_DHT, LOW);
  pinMode(PIN_DHT, OUTPUT);
  delay(19);  // the DHT11 needs at least 18 ms, the DHT22 allows at most 20
  pinMode(PIN_DHT, INPUT_PULLUP);
  delayMicroseconds(5);
  noInterrupts();
  const bool complete = dhtReceive(b);
  interrupts();
  dhtLastMs = millis();

  DhtReading r = {false, DHT_NONE, 0, 0};
  if (complete) r = dhtDecode(b);
  if (dhtType == DHT_NONE) {
    if (r.valid && r.type == dhtCandidate) {
      dhtType = r.type;
      Serial.printf_P(PSTR("DHT: found a %s\n"), dhtName());
    } else {
      dhtCandidate = r.valid ? r.type : DHT_NONE;
      r.valid = false;
    }
  } else if (r.type != dhtType) {
    r.valid = false;
  }
  return r;
}

// Call once from setup(). ~4 s with a sensor, ~11 s without.
inline void dhtBegin() {
  pinMode(PIN_DHT, INPUT_PULLUP);
  for (int i = 0; i < 5 && dhtType == DHT_NONE; i++) dhtSample();
  if (dhtType == DHT_NONE) Serial.println(F("DHT: no sensor answers on D5"));
}

// The current values. A DHT hands out the measurement it made at the *previous*
// request, which here is a whole report interval old. So one reading must have been
// thrown away a moment before (main.cpp does that while waking up).
inline DhtReading dhtRead() {
  DhtReading r = dhtSample();
  for (int i = 0; i < 2 && !r.valid && dhtType != DHT_NONE; i++) r = dhtSample();
  return r;
}
