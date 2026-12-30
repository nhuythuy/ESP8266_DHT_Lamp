#pragma once
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <MQTT.h>
#include <WiFiClientSecureBearSSL.h>
#include "dht_sensor.h"
#include "isrg_root_x1.h"
#include "lamp.h"
#include "presence.h"
#include "secrets.h"
#include "time_sync.h"
#include "wifi_link.h"

// Reports to HiveMQ Cloud over TLS, with the topics and the envelope of the LED matrix
// boards (ESP32C3_LCD_LED_matrix_AHT10, usermods/mqtt_report). <mac> is the board's full
// MAC address, lower case, no colons:
//
//   nodes/<mac>/data      retained, QoS 1:
//     {"ts":"2026-12-30T09:15:00.000Z",
//      "fs":{"temperature":21.4,"humidity":45,"human_detected":0,"lamp":0},
//      "node":{"ssid":"...","bssid":"...","ip":"...","rssi":-62}}
//   nodes/<mac>/status    retained: "online", "sleeping" (will be back for the next
//                         report), or "offline" (sent by the broker: connection lost)
//   nodes/<mac>/control   to the board: {"lamp":1} or {"lamp":0}. Send it retained, or a
//                         sleeping board never gets it.
//
// Readings, and human_detected, are null without their sensor. "node" is sent with the first report after a start
// and after a change of access point or IP address, until the broker has confirmed it.

static const int MQTT_PORT        = 8883;
static const int MQTT_KEEPALIVE_S = 60;
static const int MQTT_REPLY_MS    = 10000;

static BearSSL::WiFiClientSecure mqttTls;
static BearSSL::Session          mqttTlsSession;  // makes the next handshake shorter
static MQTTClient mqtt(256, 640);  // bytes in, bytes out
static char   mqttDataTopic[32], mqttStatusTopic[32], mqttControlTopic[32];
static String mqttPlaceSent;       // ssid|bssid|ip the broker has confirmed
static bool   mqttLampSent = false;  // the lamp and presence states in the last report
static int    mqttPresenceSent = -1;

static void mqttOnMessage(MQTTClient *, char[], char bytes[], int length) {
  if (length > 0) lampCommand(bytes);  // the library ends the text with a 0
}

// Call once from setup(), after wifiBegin().
inline void mqttBegin() {
  static BearSSL::X509List root(ISRG_ROOT_X1);
  snprintf(mqttDataTopic, sizeof(mqttDataTopic), "nodes/%s/data", wifiMac);
  snprintf(mqttStatusTopic, sizeof(mqttStatusTopic), "nodes/%s/status", wifiMac);
  snprintf(mqttControlTopic, sizeof(mqttControlTopic), "nodes/%s/control", wifiMac);
  mqttTls.setTrustAnchors(&root);
  mqttTls.setSession(&mqttTlsSession);
  // The broker's largest record is its certificate chain, 4.1 KB.
  mqttTls.setBufferSizes(8192, 1024);
  mqtt.begin(MQTT_HOST, MQTT_PORT, mqttTls);
  mqtt.setOptions(MQTT_KEEPALIVE_S, true, MQTT_REPLY_MS);
  mqtt.setWill(mqttStatusTopic, "offline", true, 1);
  mqtt.onMessageAdvanced(mqttOnMessage);
  Serial.printf_P(PSTR("MQTT: this node is nodes/%s\n"), wifiMac);
}

inline bool mqttConnect() {
  if (mqtt.connected()) return true;
  mqttTls.setX509Time(time(nullptr));
  char id[24];
  snprintf(id, sizeof(id), "node-%s", wifiMac);
  if (!mqtt.connect(id, MQTT_USER, MQTT_PASS)) {
    Serial.printf_P(PSTR("MQTT: no connection. TLS error %d, MQTT error %d, broker's answer %d\n"),
                    mqttTls.getLastSSLError(), mqtt.lastError(), mqtt.returnCode());
    mqttTls.stop();
    return false;
  }
  mqtt.publish(mqttStatusTopic, "online", true, 1);
  if (!mqtt.subscribe(mqttControlTopic, 1)) Serial.println(F("MQTT: subscribing to control failed"));
  return true;
}

// Keeps the connection served for a while, so that commands get in.
inline void mqttServe(uint32_t ms) {
  const uint32_t t0 = millis();
  do {
    mqtt.loop();
    presenceDelay(5);
  } while (millis() - t0 < ms);
}

static String mqttJsonText(const String &s) {
  String out = "\"";
  for (size_t i = 0; i < s.length(); i++) {
    const char c = s[i];
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if ((uint8_t)c < 0x20) out += '?';
    else out += c;
  }
  return out + '"';
}

inline bool mqttReport(const DhtReading &r) {
  const String bssid = WiFi.BSSIDstr(), ip = WiFi.localIP().toString();
  const String place = WiFi.SSID() + '|' + bssid + '|' + ip;
  char ts[32];
  timeIso8601(ts, sizeof(ts));

  String p;
  p.reserve(400);
  p += F("{\"ts\":\"");           p += ts;
  p += F("\",\"fs\":{\"temperature\":");
  p += r.valid ? String(r.temperature, 1) : String(F("null"));
  p += F(",\"humidity\":");
  p += r.valid ? String((int)lroundf(r.humidity)) : String(F("null"));
  const int human = presenceState();
  p += F(",\"human_detected\":"); p += human < 0 ? String(F("null")) : String(human);
  p += F(",\"lamp\":");           p += lampOn ? 1 : 0;
  p += '}';
  if (place != mqttPlaceSent) {
    p += F(",\"node\":{\"ssid\":"); p += mqttJsonText(WiFi.SSID());
    p += F(",\"bssid\":\"");        p += bssid;
    p += F("\",\"ip\":\"");         p += ip;
    p += F("\",\"rssi\":");         p += WiFi.RSSI();
    p += '}';
  }
  p += '}';

  const bool lampNow = lampOn;
  const bool ok = mqtt.publish(mqttDataTopic, p.c_str(), p.length(), true, 1);  // waits for the broker
  Serial.printf_P(PSTR("MQTT: %s %s\n"), ok ? "sent" : "NOT sent", p.c_str());
  if (ok) {
    mqttPlaceSent = place;
    mqttLampSent  = lampNow;
    mqttPresenceSent = human;
  }
  return ok;
}

// Something changed that shouldn't wait for the next regular report.
inline bool mqttNewsToReport() {
  return lampOn != mqttLampSent ||
         (PRESENCE_REPORT_AT_ONCE && presenceState() != mqttPresenceSent);
}

inline void mqttSleeping() {
  if (!mqtt.connected()) return;
  mqtt.publish(mqttStatusTopic, "sleeping", true, 1);
  mqtt.disconnect();
  mqttTls.stop();
}
