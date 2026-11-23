# Handoff: Phonlaphat Na Pompech

Role: **Embedded Developer (Gateway & Cloud)**
Read first: `README.md` in this folder, the root `README.md`, the course spec (MyCourseVille), `../change-esp32-cam.md`.
Updated 16 Nov: no Raspberry Pi. Your gateway is an ESP32 (`gw1`) in C++.
Updated 17 Nov (PM decision): `yolo_bridge.py` moved to Pornpipat. You keep gw1 C++, NETPIE TLS, the LittleFS buffer,
Mosquitto and OTA.

## Your goal
Make `gw1`, the ESP32 in the clock. It reads the MH-Sensor-Series light module (LDR) and the ultrasonic, moves the servo dial, takes the
decision from the rules, and sends events to NETPIE over TLS. It must keep events when the internet is down
and start again by itself after a power loss. On the laptop, set up the MQTT broker.
**Status 19 Nov:** gw1 receives bed1 over ESP-NOW (`espnow_link.*`) and sends raw data to NETPIE ✅.
**Open:** run `rules.*` on the board · servo · cam1 labels · make `config.example.h` pins match `main.cpp` (see the pin table).

## What you own
- `firmware/gateway/` (PlatformIO, C++), except `rules.*` (Pornpipat).
- `laptop/mosquitto.conf`. (`laptop/yolo_bridge.py` is Pornpipat's since 17 Nov.)
- Hardware: ESP32 DevKit (gw1), MH-Sensor-Series light module (team part, replaces KY-018 #16 since 23 Nov), ultrasonic (borrow #39), SG90 servo + dial.
  (16 Nov: KY-015 was out of stock, so there is no temperature/humidity sensor.)
  Shared: cam1 ESP32-CAM (with Mewatee).
- Course items: M1 (gateway side: MH light module + ultrasonic; exactly 2, so both must work), M2 (servo), M5 (cloud),
  M7 (servo safe stop), E4 (store-and-forward), E5 (TLS + credentials), Robustness level 3.

## What you get from others
| From | What |
|---|---|
| Mewatee | bed1 samples over ESP-NOW (same `LINK_PMK` / `LINK_LMK`); cam1 `/capture` endpoint. |
| Pornpipat | `rules.*` (C++): you give it inputs, it gives the activity, group, tag and closed events. `pc1` messages. cam1 labels from `yolo_bridge.py`. |
| Narawin | `telegram_bot.py` on the laptop: sends `daydial/gw/cmd`, reads `daydial/gw/alert`. |

## What you give to others
| To | What |
|---|---|
| Everyone | Laptop IP, broker port, MQTT username and password (private message, never in the repo). |
| Pornpipat | A place in the gw1 loop to call the rules; LDR and ultrasonic values; gw1 subscribes to `daydial/node/cam1`. |
| Narawin | NETPIE device access, the list of shadow fields, the event topic. |
| Napatpong | Uptime log, buffer test result, camera → servo latency (with Pornpipat). |

## Tasks
| Dates | Task | Done when |
|---|---|---|
| 16–17 Nov | Laptop: Mosquitto with username/password, fixed IP, no sleep. Create the NETPIE2020 device (Client ID, Token, Secret in config). gw1 receives bed1 (now over ESP-NOW, 19 Nov) and sends one test event to NETPIE. ✅ Done. | A test event shows in NETPIE. **Needed for the video.** |
| 17–19 Nov | gw1: servo 6 positions (15° … 165°), move only on a change, stop PWM after 1 s (M7), go to "other" at start. LDR every 1 s. Ultrasonic every 1 s. | The dial moves when bed1 data changes. Ready for the video. |
| 19–24 Nov | gw1 subscribes to `daydial/node/cam1` (labels from Pornpipat's `yolo_bridge.py`) and passes them to the rules. Help Mewatee with cam1. | gw1 gets labels; dial follows a real desk activity. |
| 21–27 Nov | E4: LittleFS buffer on gw1 (write event, delete after PUBACK, size limit, send backlog in order). E5: `WiFiClientSecure` to NETPIE on port 8883 with the CA certificate. Auto-reconnect. Watchdog. | Wi-Fi off 10 min → no lost events. Power off → works again in ≤ 1 min without help. |
| 28 Nov–4 Dec | Keep gw1 + laptop running for the 24 h test. Log uptime. Fix bugs. | 24 h log given to the PM. |
| 5–8 Dec | Gateway + cloud part of the report. Practice Q&A. | PM has your text by Sat 5 Dec. |

## gw1 pins
| Part | Pin | Note |
|---|---|---|
| MH-Sensor-Series light module (LDR) | AO → GPIO 34 (ADC1), VCC → 3.3 V, GND → GND, DO not used | Use ADC1 only (ADC2 fails with Wi-Fi on). Raw 0–4095, not lux. Point it at the desk. Record values with the light on and off; set the "too dark" threshold between them. The MH value is often the opposite of KY-018 (dark = high), so check the direction first. |
| Ultrasonic (#39) | TRIG → GPIO 12, ECHO → GPIO 14 via 1 kΩ + 2 kΩ divider, VCC 5 V (values from `main.cpp`; root `config.example.h` still says 5 / 18 — fix it) | ECHO is 5 V; never connect it direct. < 80 cm = someone at the desk. |
| SG90 servo | signal → GPIO 13 | 5 V from USB (ESP32 VIN → 5V rail), same GND rail as the ESP32 (no adapter, 23 Nov). If gw1 resets when the servo moves, add a 470 µF capacitor across 5V and GND. Use `ESP32Servo` (LEDC PWM). |
| Privacy button (Pornpipat) | GPIO 25 | `INPUT_PULLUP` + interrupt. |
| RGB LED (Pornpipat) | R 26 / G 27 / B 33 | 220 Ω on each. Common cathode (HIGH = on). B moved from 14 to 33 because 14 is ECHO. |
| On-board LED | GPIO 2 | Blinks when a bed1 packet arrives over ESP-NOW. |

## Notes
- gw1 must keep working when the laptop is off: camera activities become "other / unknown",
  bed1 rules still work, events stay in the buffer.
- NETPIE2020: Client ID, Token = username, Secret = password. `@shadow/data/update` takes `{"data": {...}}`.
  Turn on the Feed so raw data stays in the cloud (M5).
- ESP32 TLS needs RAM. Keep JSON small and use one TLS connection.

## Push to GitHub
Push from your own account. Never push the real `config.h` (Wi-Fi, NETPIE Client ID / Token / Secret), the Mosquitto password file or any camera frame.

| When | Push |
|---|---|
| By Tue 17 Nov | First commit: `laptop/mosquitto.conf` (no passwords), `firmware/gateway/` first version (sends to NETPIE), `config.example.h`. |
| 17–19 Nov | `firmware/gateway/` with servo + LDR + ultrasonic. |
| 19–24 Nov | `firmware/gateway/` that subscribes to `daydial/node/cam1`. |
| 21–27 Nov (E4, E5) | `firmware/gateway/` with LittleFS buffer + TLS + reconnect. Push the public CA certificate only, never a token. |
| 28 Nov–4 Dec | 24 h log (private data removed) to `docs/metrics/`. |
| 5–8 Dec | Gateway part in `docs/` (diagram + explanation). |

## Proof to collect
- Buffer test video (Wi-Fi off/on), TLS connection log, wiring photos.

## Who to ask
Rules, integration and the YOLO bridge: Pornpipat. bed1 and cam1: Mewatee. Dashboard fields: Narawin. Dates and blockers: Napatpong.
