# DHT + lamp node (NodeMCU / WeMos D1 mini)

One firmware for both ESP8266 boards. Every 15 minutes it wakes up, reads a DHT11 or DHT22,
joins WiFi, picks up a lamp command, reports to HiveMQ Cloud and sleeps again.

Wiring: [docs/WIRING.svg](docs/WIRING.svg). The pins have the same labels on both boards:

| Pin | Use |
|---|---|
| D5 | DHT11 or DHT22 data; the type is detected at start |
| D6 | lamp driver, HIGH = on |
| D1 | presence sensor OUT (HC-SR501, HC-SR602 or radar), optional |
| D7 | push button to GND, reserved for later, not read yet |

## What to change where

| To change | File |
|---|---|
| **Report interval** (`REPORT_EVERY_MIN`), power saving on/off, pins, lamp polarity, presence hold time | `src/config.h` |
| WiFi networks, HiveMQ login, password of the setup network | `src/secrets.h` (git-ignored; template `src/secrets.example.h`) |

## Build and flash

```bash
~/.platformio/penv/bin/pio run -e nodemcu -t upload    # NodeMCU
~/.platformio/penv/bin/pio run -e d1_mini -t upload    # WeMos D1 mini
~/.platformio/penv/bin/pio device monitor              # serial log, 115200
test/run.sh                                            # tests on the PC, no board needed
```

A built `.bin` contains the passwords, so don't share it.

## MQTT

Same topics and envelope as ESP32C3_LCD_LED_matrix_AHT10. `<mac>` is the board's MAC address,
lower case without colons; the serial log prints it at start.

| Topic | Content (retained) |
|---|---|
| `nodes/<mac>/data` | the report |
| `nodes/<mac>/status` | `online`; `sleeping` between reports; `offline` from the broker when the connection was lost |
| `nodes/<mac>/control` | commands **to** the board: `{"lamp":1}` or `{"lamp":0}` |

```json
{"ts":"2026-12-30T10:26:07.314Z",
 "fs":{"temperature":19.0,"humidity":50,"human_detected":null,"lamp":1},
 "node":{"ssid":"...","bssid":"...","ip":"192.168.1.136","rssi":-61}}
```

- A reading without its sensor is `null`.
- `node` comes with the first report after a start, and after a change of access point or IP.
- A board that dies while sleeping stays at `sleeping`. Check the age of `ts` as well.

### Lamp

```bash
mosquitto_pub -h <broker> -p 8883 -u <user> -P <password> --capath /etc/ssl/certs \
  -t nodes/<mac>/control -q 1 --retain -m '{"lamp":1}'
```

**Always send it retained.** A sleeping board can't hear anything; the broker keeps a retained
command until the board wakes up, at most 15 minutes later. The next report confirms it in
`lamp`. The lamp keeps its state while the board sleeps, and gets it back from the broker
after a power cut.

For a lamp that reacts at once, set `POWER_SAVE = false` in `src/config.h`. The board then
stays online, at about 80 mA.

### Presence

`human_detected` is 1 while the sensor detects somebody and for 30 s after
(`PRESENCE_HOLD_S`), otherwise 0. A change wakes the board and is reported at once, about 6 s
later. In a busy room that means many wake-ups. To save power, raise the hold time or set
`PRESENCE_REPORT_AT_ONCE = false`.

- The HC-SR501 gives false detections in the first minute after power-on.
- A radar uses about 80 mA itself, far more than the sleeping board.
- If an HC-SR602 shows `null` while nobody moves, its output doesn't pull low: add 10k from
  its OUT to GND.

## WiFi setup by phone

At power-on or RESET the board tries the networks in `src/secrets.h` and the one last entered
by phone, strongest first. If none works, the blue LED blinks fast and the board opens its own
network:

1. Join WiFi **Node-xxxxxx** with the phone. The password is `SETUP_AP_PASS` in
   `src/secrets.h` (`node1234`).
2. The setup page opens by itself; if not, open http://192.168.4.1.
3. Choose **Configure WiFi**, pick the network, enter its password, save.

The board remembers this network, also after new firmware. The page closes after 5 minutes
without a phone; then the board sleeps and tries the known
networks again at every report. Press RESET to open the page again.

## Blue LED

On: awake. Blinking fast: WiFi setup is open. Off: asleep.

## How it is built

`src/main.cpp` holds only the order of events; each header does one job and is included once,
from there. Don't add a second `.cpp` that includes them.

It uses light sleep, not deep sleep: in deep sleep the pins lose their level, so the lamp
would go out. The ESP8266 chip then takes around 1 mA, but the USB chip, regulator and power LED
on the board take several mA more, so on batteries expect days or weeks, not months.
