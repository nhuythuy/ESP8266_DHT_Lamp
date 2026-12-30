#pragma once
#include <stdint.h>

// Decoding the 5 bytes of a DHT sensor, and telling a DHT11 from a DHT22 by them.
// No Arduino code in here, so test/run.sh can check it on the PC.
//
// Both sensors use the same signal and differ only in what the bytes mean. Byte 0:
//   DHT22: high byte of humidity x 10 (0..1000), so always 0..3
//   DHT11: humidity in whole percent, and it never reports below 5
// so byte 0 alone tells which one it is.

enum DhtType : uint8_t { DHT_NONE, DHT_11, DHT_22 };

struct DhtReading {
  bool    valid;
  DhtType type;
  float   temperature;  // deg C
  float   humidity;     // %
};

inline DhtReading dhtDecode(const uint8_t b[5]) {
  DhtReading r = {false, DHT_NONE, 0, 0};
  if ((uint8_t)(b[0] + b[1] + b[2] + b[3]) != b[4]) return r;
  if (!(b[0] | b[1] | b[2] | b[3])) return r;  // a line stuck low also "adds up"

  if (b[0] <= 3) {
    r.type = DHT_22;
    r.humidity = ((b[0] << 8) | b[1]) / 10.0f;
    const uint16_t raw = (b[2] << 8) | b[3];
    if ((b[2] & 0xC0) == 0xC0) r.temperature = (int16_t)raw / 10.0f;  // newer ones: two's complement
    else r.temperature = ((b[2] & 0x80) ? -1 : 1) * (raw & 0x7FFF) / 10.0f;  // sign bit + value
    r.valid = r.humidity <= 100 && r.temperature >= -40 && r.temperature <= 125;
  } else {
    r.type = DHT_11;
    r.humidity = b[0] + (b[1] < 10 ? b[1] / 10.0f : 0);
    r.temperature = ((b[3] & 0x80) ? -1 : 1) * (b[2] + (b[3] & 0x0F) / 10.0f);
    r.valid = r.humidity >= 5 && r.humidity <= 100 && b[2] <= 60 && (b[3] & 0x0F) < 10;
  }
  return r;
}
