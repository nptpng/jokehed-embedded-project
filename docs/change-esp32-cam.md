# Change brief: no Raspberry Pi → ESP32 gateway + ESP32-CAM + YOLO on a laptop

Decided by the PM (Napatpong) on 16 Nov 2026. Read this before you edit any plan, handoff or page.
Status: **decided by the PM, not yet checked with the TA** (see "Ask the TA").

**Applied on 16 Nov 2026** to the root `README.md`, `docs/handoff/` (all files), the Gantt page, the 3D model,
the UI design (Main, Clock, Bot) and the old team plan (marked as retired).
Later on 16 Nov: **KY-015 (#13) was out of stock.** It is removed and KY-018 LDR moved from bed1 to gw1 (GPIO 34).
Now exactly 5 sensor types. Where this brief says KY-015 or 6 types, read the new state in the root `README.md`.
Also on 16 Nov: **Mewatee and Narawin swapped roles.** Mewatee = Sensor Node (bed1, help with cam1);
Narawin = UI/UX & Dashboard (NETPIE dashboard, Telegram bot). In the "Role changes" table below,
read "Narawin" as Mewatee and "Mewatee" as Narawin.

## Why
- A Raspberry Pi set costs about 2,500–4,000 THB and the course lending list has no Pi.
- The course lends only sensors, max 5 pieces (see the root `README.md` BOM). We keep the same 5 borrowed sensors.
- ESP32 + ESP32-CAM costs about 600 THB in total.
- Write this reason in the report (the proposal had a Pi).

## New architecture
```
[bed1: ESP32]  KY-018 LDR + KY-002 vibration + KY-032 IR obstacle + shower button ──MQTT──┐
[cam1: ESP32-CAM, in the clock] ──JPEG frames over room Wi-Fi──► [Laptop]                   │
                                                                  YOLOv8n (Python)           │
                                                                  Mosquitto broker  ◄────────┘
                                                                  PC script (pc1)
                                                                  Telegram bot
                                                                     │ YOLO labels (MQTT)
                                                                     ▼
[gw1: ESP32, in the clock]  KY-015 (DHT11) + ultrasonic
   rules + timer (C++) → SG90 servo dial (immediate control)
   └──► NETPIE (MQTT over TLS) ──► Dashboard + Telegram
```

Key points:
- The **desk node is removed**. The ultrasonic moves into the clock (gateway), because the clock is on the desk.
- **ESP32-CAM is a sensor node** (`cam1`): ESP32 chip = node, OV2640 camera = sensor. Our code reads the frames,
  so the camera counts for M1. ESP32-CAM does only the camera (few free pins; heavy load).
- **YOLO runs on the laptop** (spec 2.3 allows AI on "a computer"). ESP32 cannot run YOLO.
- **Rules + timer run on the gateway ESP32 in C++**, so the gateway does the real-time decision and moves the servo
  (Architecture score: "real-time processing on the gateway for immediate control actions").
  The laptop sends only YOLO labels (+ PC category).
- Mosquitto and the Telegram bot move from the Pi to the laptop.

## Requirement check
| # | How we meet it now |
|---|---|
| M1 | gw1: KY-015 + ultrasonic (≥2). bed1: LDR + vibration + IR (≥2). cam1: camera. Total 6 types. |
| M2 | SG90 servo on gw1 |
| M3 | bed1 → gw1 and cam1 → (laptop AI) → gw1, over MQTT/Wi-Fi |
| M4 | YOLOv8n (pre-trained COCO) on the laptop → labels → rules on gw1 → servo + timer + alerts (closed loop) |
| M5–M8 | no change (NETPIE, Telegram, servo timeout, GitHub) |
| Scalability | bed1 + cam1 = 2 physical nodes at the same time → maybe 3/3 (ask TA). Fallback: 1 real + 2 simulated = 2/3 |

## Message formats (changes)
```json
{"node_id":"bed1","seq":1042,"light":2310,"vib":0,"on_bed":1,"btn":0,"ts":1793363400}
{"node_id":"cam1","seq":311,"labels":[{"c":"person","p":0.91},{"c":"book","p":0.77}],"ts":1793363400}
{"node_id":"pc1","seq":12,"category":"video","ts":1793363400}
```
- `cam1` labels are made on the laptop from cam1 frames; `node_id` stays `cam1` so the gateway knows the source.
- Remove `desk1`. Gateway reads `dist_cm` from its own ultrasonic.
- Gateway → cloud event format: no change.

## BOM changes
| Remove | Add |
|---|---|
| Raspberry Pi, microSD, Pi adapter, heatsink | ESP32 DevKit (gw1) |
| USB webcam | ESP32-CAM (AI-Thinker, OV2640) + ESP32-CAM-MB programmer board, USB power (no adapter since 23 Nov) |
| ESP32 of the desk node | — |
| — | Laptop that stays on (no sleep) during tests and demo |

Borrowed sensors: same 5 (#39 ultrasonic → now on gw1, #13 KY-015 → gw1, #16 KY-018, #2 KY-002, #29 KY-032 → bed1).
Total ESP32 boards: bed1, gw1, cam1 = 3.

Suggested gw1 pins: KY-015 S → GPIO 4 · ultrasonic TRIG → GPIO 5, ECHO → GPIO 18 (1k/2k divider) ·
servo signal → GPIO 13 (5 V from USB via VIN, common GND — no adapter since 23 Nov) · privacy button → GPIO 25 · RGB LED → GPIO 26/27/14 (220 Ω each). *Update 5 Dec: ultrasonic TRIG 12 / ECHO 14, red LED only on GPIO 26 — see `hardware-pins.md`.*

## Software changes
| Part | Before (Pi) | Now |
|---|---|---|
| YOLO | Python on Pi | Python on laptop, reads cam1 stream (HTTP MJPEG or JPEG over MQTT/HTTP), deletes frames at once |
| Broker | Mosquitto on Pi | Mosquitto on laptop (username/password, no anonymous) |
| Rules + timer | `gateway/rules.py` | C++ on gw1 (`firmware/gateway/`) |
| Servo, KY-015, ultrasonic | Python on Pi | C++ on gw1 |
| E4 buffer | file on Pi | LittleFS on gw1 flash (keep a size limit) |
| E5 TLS | Python | `WiFiClientSecure` on gw1 to NETPIE |
| E6 OTA | nodes only | bed1 + gw1 (cam1 optional) |
| Auto-start | systemd on Pi | ESP32 boards start by themselves; laptop: auto-start the YOLO + broker script, disable sleep |

New repo layout:
```
firmware/node/      bed1 (PlatformIO)
firmware/cam/       cam1 ESP32-CAM (PlatformIO)
firmware/gateway/   gw1: rules, timer, servo, sensors, NETPIE, buffer (PlatformIO)
laptop/             yolo_bridge.py, telegram_bot.py, mosquitto config
tools/pc_watcher.py
```

## Role changes
| Member | Change |
|---|---|
| Narawin | bed1 only (no desk node). Help with cam1 firmware (frame capture + Wi-Fi). |
| Phonlaphat | gw1 firmware in C++ (servo, KY-015, ultrasonic, NETPIE TLS, LittleFS buffer) + `laptop/yolo_bridge.py`. Heavier. |
| Pornpipat | Port rules + timer to C++ on gw1 (or pair with Phonlaphat). Clock enclosure now holds gw1 + cam1. |

Update 17 Nov (PM decision): `laptop/yolo_bridge.py` moved from Phonlaphat to Pornpipat, because the gateway work was too heavy.
Pornpipat already writes `pc_watcher.py` (same Python + MQTT loop) and `rules.cpp` (which uses the YOLO labels).
Phonlaphat keeps gw1 C++, NETPIE TLS, the LittleFS buffer, Mosquitto and OTA.
| Mewatee | Almost no change. Telegram bot runs on the laptop. |
| Napatpong | Test cases add "laptop off / asleep", "cam1 offline". 24 h test needs the laptop on. New metric option: latency camera → servo. |

## New risks
- The laptop is a single point of failure (AI + broker). Gateway must keep working without AI
  (show "other / unknown", keep bed1 rules, buffer events).
- Frames travel over Wi-Fi: send only inside the room network, never to the internet; delete after YOLO.
- ESP32-CAM gets hot and resets on weak power: use a USB port or charger that gives ≥ 1 A and a short cable (no adapter since 23 Nov).
- Check that YOLO on the laptop keeps up with 1 frame every 5 s (it should).

## Ask the TA
1. Does cam1 (ESP32-CAM) count as a physical sensor node for Scalability 3 points?
2. Is it OK that camera data goes cam1 → laptop (AI) → gateway, not cam1 → gateway directly?

## Files and pages to update after this decision
- the root `README.md`: architecture, M1 table, BOM, message formats, E-items, repo layout, status.
- `docs/handoff/` README + all 5 member files.
- Gantt https://claude.ai/artifact/8nCFW7GfraT3sCr2n3cxsD (remove desk node and Pi tasks; add cam1, C++ gateway, laptop tasks).
- 3D model https://claude.ai/artifact/QxSc1vdWfEtYKWnoBYgNJc (replace Pi + webcam with gw1 ESP32 + ESP32-CAM; remove desk node; move ultrasonic to the clock; add laptop).
- UI design https://claude.ai/artifact/9PzKNCyKPxKW611Y4iuuXw (Clock artboard and Devices card: no Pi).
- Team plan https://claude.ai/artifact/74w4pNirK5VSvdQUBpmxH1 (old; update or retire).
