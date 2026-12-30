#pragma once
#include <Arduino.h>

// TEMPLATE for secrets.h (same folder, git-ignored):
//   cp src/secrets.example.h src/secrets.h
// WIFI_APS and MQTT_* have the same form as in the sibling projects.

struct WifiCred {
  const char *ssid;
  const char *pass;
};
// Default networks; the strongest one in range is used. Blank ssid "" = skip.
// Networks must broadcast their name (hidden ones are not found).
static const WifiCred WIFI_APS[] = {
  {"your-ssid", "your-password"},
  {"", ""},
};
static const size_t WIFI_AP_COUNT = sizeof(WIFI_APS) / sizeof(WIFI_APS[0]);

// HiveMQ Cloud broker: TLS on port 8883.
static const char *MQTT_HOST = "xxxxxxxx.s1.eu.hivemq.cloud";
static const char *MQTT_USER = "user";
static const char *MQTT_PASS = "password";

// Password of the board's own setup network ("Node-xxxxxx"), at least 8 characters.
static const char *SETUP_AP_PASS = "node1234";
