#pragma once
#include <Arduino.h>

// Everything you may want to change is in this file.
// (WiFi networks and the MQTT login are in secrets.h.)

// --- Reporting ---------------------------------------------------------------
static const uint32_t REPORT_EVERY_MIN = 15;  // <-- minutes between two reports

// true:  sleep between reports, WiFi off. A lamp command is picked up at the next
//        report, so it can take up to REPORT_EVERY_MIN.
// false: stay online. Lamp commands act at once; the board uses ~80 mA all the time.
static const bool POWER_SAVE = true;

// After power-on or RESET, stay online this long before the first sleep: time to
// test the lamp or read the serial log.
static const uint32_t AWAKE_AFTER_BOOT_S = 60;

// --- Pins: the same labels on the NodeMCU and on the D1 mini -------------------
static const uint8_t PIN_DHT      = D5;  // GPIO14: DHT11 or DHT22 data
static const uint8_t PIN_LAMP     = D6;  // GPIO12: weakly pulled up during reset, so fit the 4.7k pull-down
static const uint8_t PIN_PRESENCE = D1;  // GPIO5: OUT of a presence sensor, optional
static const uint8_t PIN_BUTTON   = D7;  // GPIO13: push button to GND, reserved, not read yet
static const uint8_t PIN_LED      = D4;  // GPIO2: the blue LED on the ESP module, active low

// --- Lamp output ---------------------------------------------------------------
static const uint8_t LAMP_ON_LEVEL = HIGH;  // LOW if the driver circuit inverts

// --- Presence sensor (HC-SR501, HC-SR602 or radar; may be missing) ----------------
// "Somebody" lasts until this long after the last detection. A larger value means fewer
// reports from a motion sensor, so less power.
static const uint32_t PRESENCE_HOLD_S = 30;

// true:  somebody comes or goes: wake up and report at once (~6 s awake each time).
// false: it only goes along with the regular report.
static const bool PRESENCE_REPORT_AT_ONCE = true;

// --- WiFi setup by phone -------------------------------------------------------
// Opens after power-on or RESET when no known network can be joined.
static const uint32_t PORTAL_S     = 5 * 60;   // closes after this long with no phone on it
static const uint32_t PORTAL_MAX_S = 15 * 60;  // and after this long in any case
