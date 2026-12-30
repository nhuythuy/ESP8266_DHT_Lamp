// PC tests for the parts without hardware. Run: test/run.sh
#include <cmath>
#include <cstdio>
#include "../src/dht_frame.h"
#include "../src/lamp_command.h"
#include "../src/presence_logic.h"

static int bad = 0;
static void check(bool ok, const char *what) {
  if (!ok) bad++;
  printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}
static DhtReading dec(int a, int b, int c, int d) {
  const uint8_t f[5] = {(uint8_t)a, (uint8_t)b, (uint8_t)c, (uint8_t)d, (uint8_t)(a + b + c + d)};
  return dhtDecode(f);
}
static bool is(DhtReading r, DhtType t, float temp, float hum) {
  return r.valid && r.type == t && fabsf(r.temperature - temp) < 0.01f && fabsf(r.humidity - hum) < 0.01f;
}

int main() {
  check(is(dec(0x02, 0x8C, 0x01, 0x5F), DHT_22, 35.1f, 65.2f), "DHT22, the datasheet's example");
  check(is(dec(0x02, 0x8C, 0x80, 0x65), DHT_22, -10.1f, 65.2f), "DHT22 below zero, sign bit");
  check(is(dec(0x02, 0x8C, 0xFF, 0x9B), DHT_22, -10.1f, 65.2f), "DHT22 below zero, two's complement");
  check(is(dec(0x03, 0xE8, 0x00, 0x00), DHT_22, 0.0f, 100.0f), "DHT22, 100 %, 0 degrees");
  check(is(dec(0x00, 0x32, 0x00, 0xD2), DHT_22, 21.0f, 5.0f), "DHT22, very dry");
  check(is(dec(45, 0, 23, 4), DHT_11, 23.4f, 45.0f), "DHT11");
  check(is(dec(20, 0, 24, 0), DHT_11, 24.0f, 20.0f), "DHT11, driest of the old type");
  check(is(dec(60, 0, 3, 0x85), DHT_11, -3.5f, 60.0f), "DHT11 below zero");
  check(!dec(0, 0, 0, 0).valid, "all zeros rejected");
  check(!dec(255, 255, 255, 255).valid, "all ones rejected");
  check(!dec(0x03, 0xFF, 0x00, 0xD2).valid, "DHT22 above 100 % rejected");
  const uint8_t broken[5] = {45, 0, 23, 4, 99};
  check(!dhtDecode(broken).valid, "wrong checksum rejected");

  check(lampParse("{\"lamp\":1}") == 1, "lamp 1");
  check(lampParse("{ \"lamp\" : 0 }") == 0, "lamp 0 with spaces");
  check(lampParse("{\"lamp\":true}") == 1, "lamp true");
  check(lampParse("{\"lamp\":\"0\"}") == 0, "lamp \"0\"");
  check(lampParse("{\"lamp\":10}") == -1, "lamp 10 rejected");
  check(lampParse("{\"lamp\":}") == -1, "no value rejected");
  check(lampParse("") == -1, "empty rejected");
  check(lampParse("{\"PowerCam\":1}") == -1, "other command ignored");
  {
    PresenceLogic p(30000);
    uint32_t t = 0;
    auto run = [&](PinLevel l, uint32_t ms, uint32_t step) { for (uint32_t e = t + ms; t < e; t += step) p.update(l, t); };
    run(PIN_FLOATING, 5000, 20);  check(p.state() == -1, "presence: bare pin = no sensor");
    run(PIN_HIGH, 500, 20);       check(p.state() == -1, "presence: a spike on a bare pin is ignored");
    run(PIN_FLOATING, 2000, 20);
    run(PIN_LOW, 1500, 20);       check(p.state() == 0, "presence: sensor found, nobody");
    run(PIN_HIGH, 60, 20);        check(p.state() == 0, "presence: 60 ms glitch ignored");
    run(PIN_LOW, 1000, 500);
    run(PIN_HIGH, 2500, 500);     check(p.state() == 1, "presence: SR602 pulse seen in 500 ms sleep steps");
    run(PIN_LOW, 29000, 500);     check(p.state() == 1, "presence: held 29 s after");
    run(PIN_LOW, 2500, 500);      check(p.state() == 0, "presence: nobody after the hold");
    run(PIN_HIGH, 3600000, 500);  check(p.state() == 1, "presence: radar high for an hour");
    run(PIN_FLOATING, 2000, 20);  check(p.state() == -1, "presence: sensor unplugged");
    run(PIN_HIGH, 1500, 20);      check(p.state() == 1, "presence: found while somebody is there");
  }
  printf("%s\n", bad ? "FAILED" : "all passed");
  return bad != 0;
}
