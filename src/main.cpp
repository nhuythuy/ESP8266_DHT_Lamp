// DHT + lamp node for a NodeMCU or a WeMos D1 mini (ESP8266).
//
// Every REPORT_EVERY_MIN minutes: wake, read the DHT11/DHT22, join WiFi, pick up a lamp
// command, report to HiveMQ, sleep again. Also when a presence sensor sees somebody come or go. All settings are in config.h.
//
// main.cpp only holds the order of events; each header does one job. The headers define
// their variables themselves, so include them only here (a second .cpp won't link).

#include <Arduino.h>

#include "config.h"
#include "dht_sensor.h"
#include "lamp.h"
#include "mqtt_report.h"
#include "power_save.h"
#include "presence.h"
#include "status_led.h"
#include "time_sync.h"
#include "wifi_link.h"

static const uint32_t REPORT_MS       = REPORT_EVERY_MIN * 60UL * 1000UL;
static const uint32_t COMMAND_WAIT_MS = 1000;   // for the retained command after connecting
static const uint32_t NEWS_RETRY_MS   = 5 * 60 * 1000;  // after a failed report
static const uint32_t RECONNECT_MS    = 30000;  // between attempts while staying online

static uint32_t   lastReportMs = 0;     // when the last report was due
static bool       lastReportOk = false;
static bool       reportDue    = true;  // the first one right after the start
static bool       bootWindow   = true;  // the first AWAKE_AFTER_BOOT_S seconds
static DhtReading reading      = {false, DHT_NONE, 0, 0};

static bool goOnline() { return wifiConnect() && timeSync() && mqttConnect(); }

static void doReport() {
  ledSet(true);
  dhtSample();  // makes the sensor measure; the values are read below, fresh
  const bool online = goOnline();
  if (online) mqttServe(COMMAND_WAIT_MS);  // so the report already has the new lamp state
  reading = dhtRead();
  if (reading.valid) {
    Serial.printf_P(PSTR("%s: %s C, %s %%\n"), dhtName(), String(reading.temperature, 1).c_str(),
                    String(reading.humidity, 1).c_str());
  } else {
    Serial.println(F("DHT: no reading"));
  }
  lastReportOk = online && mqttReport(reading);
}

// Online between reports: commands act at once, and the new state is reported.
static void stayOnline() {
  static uint32_t lastTry = 0;
  if (mqtt.connected() && wifiUp()) {
    mqttServe(10);
    if (mqttNewsToReport() && millis() - lastTry > 1000) {
      lastTry = millis();
      mqttReport(reading);
    }
    return;
  }
  if (millis() - lastTry > RECONNECT_MS) {
    goOnline();
    lastTry = millis();
  }
  presenceDelay(10);
}

static void sleepUntilNextReport() {
  if (mqtt.connected() && mqttNewsToReport()) mqttReport(reading);
  mqttSleeping();
  wifiOff();
  ledSet(false);
  const uint32_t passed = millis() - lastReportMs;
  Serial.printf_P(PSTR("Sleeping %u s\n"), passed < REPORT_MS ? (REPORT_MS - passed) / 1000 : 0);
  Serial.flush();
  for (;;) {
    const uint32_t elapsed = millis() - lastReportMs;
    if (elapsed >= REPORT_MS) break;
    lightSleep(REPORT_MS - elapsed);
    presenceUpdate();
    // Without WiFi, don't try again at every movement.
    if (mqttNewsToReport() && (lastReportOk || millis() - lastReportMs >= NEWS_RETRY_MS)) {
      reportDue = true;
      break;
    }
  }
  lightSleepEnd();
}

void setup() {
  lampBegin();  // first of all: the lamp must not flash
  ledBegin();
  pinMode(PIN_BUTTON, INPUT_PULLUP);  // reserved; harmless without a button

  Serial.begin(115200);
  Serial.println(F("\n\nDHT + lamp node"));
  presenceBegin();
  dhtBegin();
  wifiBegin();
  mqttBegin();
  if (!wifiConnect()) wifiPortal();
}

void loop() {
  if (!reportDue && millis() - lastReportMs >= REPORT_MS) reportDue = true;
  if (reportDue) {
    reportDue    = false;
    lastReportMs = millis();
    doReport();
    static bool first = true;
    if (first) lastReportMs = millis();  // the boot window starts here
    first = false;
  }

  if (bootWindow && millis() - lastReportMs >= AWAKE_AFTER_BOOT_S * 1000) bootWindow = false;
  if (!POWER_SAVE || bootWindow) stayOnline();
  else sleepUntilNextReport();
}
