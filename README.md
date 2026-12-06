# DayDial: Smart Daily Activity Tracker

2110356 Embedded System (CEDT), Final Project 2026 "Smart Devices" · Chulalongkorn University · Group **jokehed**

A desk clock with a camera and AI finds what the user is doing (reading, gaming, eating, sleeping, ...),
counts the time of each activity, points a servo dial at the current activity, uploads events to the cloud,
shows a daily summary on a dashboard and sends Telegram alerts.

> **Team: read this file first.** Then read your own handoff in [`docs/handoff/`](docs/handoff/README.md).
> Every folder has a short `README.md` that says **who pushes what** in that folder.

## Team

| Member | Role | Main folders |
|---|---|---|
| Mewatee Suwansalee | Embedded Developer (Sensor Node) | `firmware/node/`, `firmware/cam/` |
| Phonlaphat Na Pompech | Embedded Developer (Gateway & Cloud) | `firmware/gateway/` (not `rules.*`), `laptop/mosquitto.conf` |
| Narawin Chotivit | UI/UX & Dashboard Developer | `dashboard/`, `laptop/telegram_bot.py` |
| Pornpipat Onchum | System Architect & Integration | `docs/message-format.md`, `firmware/gateway/rules.*`, `laptop/yolo_bridge.py`, `tools/pc_watcher.py`, `docs/enclosure/` |
| Napatpong Panpuek | Project Manager & Test Lead | this README, `.gitignore`, `*.example`, `docs/` (plans, tests), `tools/metrics/`, `docs/metrics/` |

## Status (19 Nov)

| Part | State |
|---|---|
| bed1 → gw1 (ESP-NOW, ACK + retry) | ✅ works |
| gw1 → NETPIE (TLS) → dashboard, raw data | ✅ works (checkpoint video shows the vibration sensor) |
| KY-032 IR on bed1 | ⚠️ not working — check or replace (M1 needs all 5 sensor types) |
| Rules on gw1 (decide the activity) | ⏳ code merged (`rules.*`), not running on the board yet |
| Servo, cam1 + YOLO, Telegram bot, enclosure | ⏳ next (week 4) |

## System

```
[bed1: ESP32]  KY-002 vibration + KY-032 IR obstacle + shower button
      │ ESP-NOW (direct ESP32 → ESP32 radio, encrypted, ACK + retry; no laptop, no Wi-Fi router)
      ▼
[gw1: ESP32, in the clock]  KY-018 LDR + ultrasonic         [cam1: ESP32-CAM] ── JPEG over room Wi-Fi ──► [Laptop]
   rules + timer (C++) → SG90 servo dial                                                      YOLOv8s (yolo_bridge)
   ▲                                                                                          PC script (pc1)
   └──── YOLO labels + PC category + /private (MQTT broker on the laptop) ◄──────────────  Telegram bot
   │
   └──► NETPIE (MQTT over TLS) ──► Dashboard            gw1 ──► daydial/gw/alert ──► Telegram bot ──► phone
```

- **bed1 talks to gw1 directly with ESP-NOW** (changed 18–19 Nov). It does not use the laptop or the room Wi-Fi.
  Details: `firmware/node/README.md`, `docs/message-format.md` section 3.1.
- `cam1` is a sensor node (ESP32 = node, OV2640 camera = sensor). It only sends frames inside the room network.
- YOLO runs on the laptop. Rules + timer run on `gw1`, so the gateway makes the real-time decision and moves the servo.
- If the laptop is off, `gw1` keeps working: desk activities become "other / unknown", bed rules still work, events are buffered.
- Step-by-step flow with topics and owners: [`docs/data-flow.md`](docs/data-flow.md).

## Course minimum requirements (−2 points for each one missing)

| # | Requirement | How we meet it |
|---|---|---|
| M1 | ≥ 5 sensor types, ≥ 2 on node, ≥ 2 on gateway | gw1: KY-018 LDR, ultrasonic HC-SR04 · bed1: KY-002 vibration, KY-032 IR obstacle · cam1: OV2640 camera. **Exactly 5 types: none may fail.** |
| M2 | ≥ 1 actuator | SG90 servo dial on gw1 |
| M3 | Node → gateway link | bed1 → gw1: ESP-NOW (with ACK) · cam1 → laptop YOLO → gw1: Wi-Fi + MQTT |
| M4 | AI that controls an actuator or a decision | YOLOv8s (pre-trained COCO, Ultralytics; conf ≥ 0.35) → labels → rules on gw1 → servo + timer + alerts |
| M5 | Raw data in the cloud + dashboard | NETPIE2020 |
| M6 | Notification | Telegram bot |
| M7 | Safety | Low voltage only; servo stops PWM after 1 s; no unattended Li battery charging |
| M8 | Public Git repo, commits from every member | This repo. Every member pushes from their own account. |

Engineering depth items: E1 FreeRTOS, E2 interrupts, E4 reliable comms (bed1 ESP-NOW ACK + retry + backlog, gw1 LittleFS buffer), E5 TLS to NETPIE, E6 OTA.

## Activity rules (input for `firmware/gateway/rules.*`)

| Activity | Rule |
|---|---|
| Reading | YOLO: person + book |
| Computer: game / video / class / work / social | YOLO: person + keyboard or mouse, AND pc1 category |
| Phone at desk | YOLO: person + cell phone, no book |
| Eating | YOLO: person + bowl or cup |
| Away from desk | No person in camera AND gw1 ultrasonic sees no one |
| Sleep | IR = on bed AND vibration quiet 20 min (5 min if gw1 LDR says the room is dark). Back-date the start. |
| Nap | Sleep in daytime, shorter than 90 min |
| Resting on bed | IR = on bed AND vibration sees motion |
| Shower | Shower button on bed1 (press start / press stop) |
| Outside the room | User's phone gone from room Wi-Fi > 10 min (laptop pings a fixed IP) |
| Other (private) | Privacy button on the clock or Telegram `/private`: camera stops, time is logged as "other" |

Anti-flicker: 1 frame every 5 s; change activity when 4 of the last 5 results agree; ignore activities shorter than 1 min.
Dial groups (6): sleep, study/work, entertainment, eating, outside, other.

## Message formats (final version: `docs/message-format.md`, locked Tue 17 Nov by Pornpipat)

```json
{"node_id":"bed1","seq":1042,"vib":0,"on_bed":1,"btn":0,"ts":1793363400}
{"node_id":"cam1","seq":311,"labels":[{"c":"person","p":0.91},{"c":"book","p":0.77}],"ts":1793363400}
{"node_id":"pc1","seq":12,"category":"video","ts":1793363400}
{"node_id":"gw1","activity":"reading","start":"2026-10-30T19:00:00+07:00","end":"2026-10-30T20:00:00+07:00"}
```

bed1 sends the same bed1 JSON to gw1 over **ESP-NOW** (plus `boot_id`, `vib_window_s`, `shower_on`); gw1 answers with an ACK.
Laptop broker topics: `daydial/node/cam1`, `daydial/pc/pc1`, `daydial/gw/cmd`, `daydial/gw/alert` (`daydial/node/bed1` only if `BED1_USE_MQTT 1`);
NETPIE `@msg/daydial/event` and `@shadow/data/update`. Every message has `node_id`, `seq` and `ts`.

gw1 pins (from `firmware/gateway/src/main.cpp`): LDR 34 · TRIG 12 · ECHO 14 (1 kΩ/2 kΩ divider) · servo 13 · privacy button 25 ·
red status LED 26 (since 5 Dec: red LED only; 27 and 33 are free). bed1 pins: KY-002 27 · KY-032 26 · shower button 25.
Full pin map with electrical notes: [`docs/hardware-pins.md`](docs/hardware-pins.md).

## Repo layout: who pushes what

```
README.md, .gitignore, config.example.h, .env.example   Napatpong
firmware/node/        bed1 (PlatformIO)                  Mewatee
firmware/cam/         cam1 ESP32-CAM (PlatformIO)        Mewatee
firmware/gateway/     gw1 (PlatformIO)                   Phonlaphat
firmware/gateway/src/rules.*, test/   rules + timer      Pornpipat
laptop/yolo_bridge.py, requirements.txt                  Pornpipat
laptop/telegram_bot.py                                   Narawin
laptop/mosquitto.conf                                    Phonlaphat
laptop/broker/                                           Napatpong (amqtt broker used on the main test laptop)
tools/pc_watcher.py                                      Pornpipat
tools/metrics/        metric scripts                     Napatpong
dashboard/            NETPIE export + screenshots        Narawin
docs/                 see docs/README.md (owner of each file)
```

## Git rules (M8: the peer factor uses the commit history)

1. **Push from your own GitHub account.** Small commits with clear messages, for example `bed1: add vibration ISR`.
2. **Never push secrets.** Copy `config.example.h` → `config.h` and `.env.example` → `.env`, then put your real values there.
   `config.h` and `.env` are in `.gitignore`. Wi-Fi passwords, broker password, NETPIE Client ID / Token / Secret,
   Telegram token, OTA password: none of these may be in the repo.
3. **Never push camera frames or user photos.** Frames stay in memory and are deleted after YOLO.
4. Before every push, run `git status` and read the list. If you see `config.h`, `.env`, a password or a photo, stop.
5. Pull before you start work: `git pull`. Work only in your own folders. If you must change someone else's file, tell them first.

| Date | Git milestone |
|---|---|
| Tue 17 Nov | Every member has a first commit (your folder + a short note is enough) |
| Wed 18 Nov | Working bed1 → gw1 → NETPIE → dashboard code is on GitHub |
| Fri 27 Nov | All code is on GitHub · tag `v0.9-test` (PM) |
| Tue 8 Dec | Tag `v1.0` · Contributors shows 5 members · no secrets or photos (PM) |

## Key dates

| Date | What |
|---|---|
| Tue 17 Nov | Message format locked |
| Wed 18 Nov | bed1 → gw1 → NETPIE → dashboard works |
| **Fri 20 Nov 23:59** | **Checkpoint video (≤ 2 min)** |
| Fri 27 Nov | cam1 + YOLO, E1–E6, enclosure done |
| 28 Nov – 4 Dec | 24 h test, 3 real users, metrics |
| **Tue 8 Dec 23:59** | **Presentation + demo; report, slides, video, code** |

## Tech

C++ (Arduino / PlatformIO, FreeRTOS) on ESP32 and ESP32-CAM · Python (ultralytics YOLOv8s, OpenCV, paho-mqtt,
python-telegram-bot) on the laptop · MQTT broker (amqtt or Mosquitto) · NETPIE2020 · Telegram Bot API.

Third-party code and models used: YOLOv8s pre-trained on COCO (Ultralytics), ESP32 `CameraWebServer` example (Espressif),
`ESP32Servo`, `PubSubClient`. Cite every library and example you use in the report and in your folder README.
