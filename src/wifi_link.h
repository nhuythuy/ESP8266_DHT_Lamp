#pragma once
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <WiFiManager.h>  // tzapu: the setup page for the phone
#include "config.h"
#include "presence.h"
#include "secrets.h"
#include "status_led.h"

extern "C" {
#include "user_interface.h"
}

// Joining WiFi, and setting it up by phone.
//
// Known networks are the WIFI_APS list in secrets.h plus the one entered on the
// phone, which the chip keeps in its flash (it survives new firmware too). The
// strongest one in range is used. The next wake-up goes straight back to the same
// access point, without a scan: that saves 2 s of radio time.

static const uint32_t WIFI_REJOIN_MS = 6000;   // same access point as last time
static const uint32_t WIFI_JOIN_MS   = 12000;  // one found by scanning
static const int      WIFI_MAX_TRIES = 3;      // networks tried per scan

static char    wifiMac[13]  = "";  // lower case, no colons: the node's ID
static char    wifiName[13] = "";  // "Node-xxxxxx"
static bool    wifiHaveLast = false;
static String  wifiLastSsid, wifiLastPass;
static uint8_t wifiLastBssid[6];
static int32_t wifiLastChannel = 0;

inline void wifiBegin() {
  WiFi.persistent(false);  // don't write flash at every connect
  uint8_t m[6];
  WiFi.macAddress(m);
  snprintf(wifiMac, sizeof(wifiMac), "%02x%02x%02x%02x%02x%02x", m[0], m[1], m[2], m[3], m[4], m[5]);
  snprintf(wifiName, sizeof(wifiName), "Node-%s", wifiMac + 6);
}

inline bool wifiUp() { return WiFi.status() == WL_CONNECTED; }

// The radio off: needed for light sleep.
inline void wifiOff() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  delay(1);
}

// The network entered on the phone; false if there is none.
static bool wifiStored(String &ssid, String &pass) {
  struct station_config c;
  if (!wifi_station_get_config_default(&c) || !c.ssid[0]) return false;
  char s[33] = "", p[65] = "";  // the chip's copies may lack the final 0
  memcpy(s, c.ssid, 32);
  memcpy(p, c.password, 64);
  ssid = s;
  pass = p;
  return true;
}

static bool wifiJoin(const String &ssid, const String &pass, int32_t channel, const uint8_t *bssid,
                     uint32_t timeoutMs) {
  Serial.printf_P(PSTR("WiFi: joining \"%s\"\n"), ssid.c_str());
  WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : nullptr, channel, bssid);
  for (uint32_t t0 = millis(); millis() - t0 < timeoutMs;) {
    if (wifiUp()) {
      Serial.printf_P(PSTR("WiFi: connected, IP %s, %d dBm\n"), WiFi.localIP().toString().c_str(), WiFi.RSSI());
      return true;
    }
    presenceDelay(20);
  }
  Serial.printf_P(PSTR("WiFi: failed, status %d\n"), WiFi.status());
  WiFi.disconnect();
  delay(50);
  return false;
}

// Joins a known network. Blocks until connected or until every candidate failed.
inline bool wifiConnect() {
  if (wifiUp()) return true;
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  WiFi.hostname(wifiName);

  if (wifiHaveLast) {
    if (wifiJoin(wifiLastSsid, wifiLastPass, wifiLastChannel, wifiLastBssid, WIFI_REJOIN_MS)) return true;
    wifiHaveLast = false;
  }

  const int found = WiFi.scanNetworks();
  Serial.printf_P(PSTR("WiFi: %d networks in range\n"), found);

  // The phone's network is number 0, WIFI_APS follow.
  String storedSsid, storedPass;
  const bool haveStored = wifiStored(storedSsid, storedPass);
  bool tried[WIFI_AP_COUNT + 1] = {false};
  for (int t = 0; t < WIFI_MAX_TRIES; t++) {
    int best = -1, bestRow = -1;
    for (size_t k = 0; k <= WIFI_AP_COUNT; k++) {
      if (tried[k] || (k == 0 && !haveStored)) continue;
      const String ssid = k == 0 ? storedSsid : String(WIFI_APS[k - 1].ssid);
      if (!ssid.length()) continue;
      for (int row = 0; row < found; row++) {
        if (WiFi.SSID(row) != ssid) continue;
        if (bestRow < 0 || WiFi.RSSI(row) > WiFi.RSSI(bestRow)) { best = k; bestRow = row; }
      }
    }
    if (best < 0) break;
    tried[best] = true;
    wifiLastSsid = best == 0 ? storedSsid : String(WIFI_APS[best - 1].ssid);
    wifiLastPass = best == 0 ? storedPass : String(WIFI_APS[best - 1].pass);
    wifiLastChannel = WiFi.channel(bestRow);
    memcpy(wifiLastBssid, WiFi.BSSID(bestRow), 6);
    if (wifiJoin(wifiLastSsid, wifiLastPass, wifiLastChannel, wifiLastBssid, WIFI_JOIN_MS)) {
      wifiHaveLast = true;
      break;
    }
  }
  WiFi.scanDelete();
  if (!wifiHaveLast) Serial.println(F("WiFi: no known network could be joined"));
  return wifiHaveLast;
}

// Opens the board's own network with a page for choosing a WiFi network. Returns when
// one was entered and works, or after PORTAL_S without a phone; then call wifiConnect().
inline void wifiPortal() {
  Serial.printf_P(PSTR("Setup: join WiFi \"%s\" with the phone, then open http://192.168.4.1\n"), wifiName);
  {
    WiFiManager wm;
    wm.setDebugOutput(false);
    wm.setConfigPortalBlocking(false);
    wm.setSaveConnectTimeout(20);
    wm.startConfigPortal(wifiName, SETUP_AP_PASS);
    const uint32_t opened = millis();
    uint32_t lastPhone = opened;
    while (millis() - lastPhone < PORTAL_S * 1000 && millis() - opened < PORTAL_MAX_S * 1000) {
      if (wm.process()) {
        Serial.println(F("Setup: done"));
        break;
      }
      if (WiFi.softAPgetStationNum()) lastPhone = millis();
      ledBlink();
      presenceDelay(5);
    }
    wm.stopConfigPortal();
  }
  WiFi.persistent(false);  // WiFiManager turns it on when it goes
  WiFi.softAPdisconnect(true);
  wifiOff();
  ledSet(true);
}
