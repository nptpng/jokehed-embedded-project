# DayDial handoffs (group jokehed)

2110356 Embedded System, Final Project 2026. Updated 16 Nov 2026
(no Raspberry Pi: ESP32 gateway + ESP32-CAM + YOLO on a laptop; Mewatee and Narawin swapped roles).
One file for each member. Read your own file, then this page.

| File | Member | Role |
|---|---|---|
| [01-mewatee-sensor-node.md](01-mewatee-sensor-node.md) | Mewatee Suwansalee | Embedded Developer (Sensor Node) |
| [02-phonlaphat-gateway-cloud.md](02-phonlaphat-gateway-cloud.md) | Phonlaphat Na Pompech | Embedded Developer (Gateway & Cloud) |
| [03-narawin-dashboard.md](03-narawin-dashboard.md) | Narawin Chotivit | UI/UX & Dashboard Developer |
| [04-pornpipat-architect.md](04-pornpipat-architect.md) | Pornpipat Onchum | System Architect & Integration |
| [05-napatpong-pm-test.md](05-napatpong-pm-test.md) | Napatpong Panpuek | Project Manager & Test Lead |

Why the change: `../change-esp32-cam.md`.

Visual pages:
- Gantt (day by day, click a task for steps): https://claude.ai/artifact/8nCFW7GfraT3sCr2n3cxsD
- 3D model with owner of each part: https://claude.ai/artifact/QxSc1vdWfEtYKWnoBYgNJc
- UI design (dashboard, clock, bot): https://claude.ai/artifact/9PzKNCyKPxKW611Y4iuuXw

## System in one picture
```
[bed1: ESP32]  vibration + IR obstacle + shower button ───────MQTT──┐
[cam1: ESP32-CAM] ──JPEG frames (room Wi-Fi only)──► [Laptop]         │
                                                     YOLOv8n          │
                                                     Mosquitto ◄──────┘
                                                     PC script, Telegram bot
                                                        │ labels (MQTT)
                                                        ▼
[gw1: ESP32 in the clock]  KY-018 LDR + ultrasonic → rules + timer → servo dial
                           └──► NETPIE (TLS) ──► dashboard
                           └──► daydial/gw/alert ──► Telegram bot ──► phone
```
Step-by-step data flow (topics, JSON, owner of each step, what happens when a part fails): `docs/data-flow.md`.
The same picture is in the Gantt page and in the 3D explorer ("Data flow" button).

## Key dates

| Date | What | Penalty if missed |
|---|---|---|
| Tue 17 Nov | New message format is locked (Pornpipat) | everyone is blocked |
| Wed 18 Nov | bed1 → gw1 → NETPIE → dashboard works | — |
| Fri 20 Nov 23:59 | Checkpoint video (≤ 2 min) on MyCourseVille (team target: Thu 19 night) | −2 points |
| Fri 27 Nov | cam1 + YOLO, rules in C++, E1, E2, E4, E5, E6 and enclosure done | — |
| 28 Nov – 4 Dec | 24 h test (laptop on), real users, metrics | — |
| Tue 8 Dec 23:59 | Presentation + slides, report, video, code | −2, then −5 per day after 06:00 Wed 9 Dec |

## Rules for everyone

1. Read the root `README.md` and the course spec (MyCourseVille) before you change scope.
2. Commit your own work from your own GitHub account. Make small commits with clear messages.
   The peer factor (0.8–1.0) uses the commit history.
3. Never commit Wi-Fi passwords, API keys or tokens. Copy `config.example.*` to the real config file.
   The real config file is in `.gitignore`.
4. You must explain your own code in Q&A. The examiner picks members at random.
5. If you use an AI tool, write down which tool and for which part. The report must declare it.
6. Weekly meeting, 15 min: what is done, what is next, what blocks you.
   Tell the PM about a blocker on the same day. Do not wait for the meeting.
7. Camera frames stay inside the room network and are deleted after YOLO.
   Do not store user photos anywhere: not in the repo, not in the cloud, not in Telegram.
8. Push to GitHub at the end of each task. Your own file has a "Push to GitHub" list.
   Git dates (all members):
   - **Tue 17 Nov:** every member has a first commit (your folder + a short README is enough).
   - **Wed 18 Nov:** the working bed1 → gw1 → NETPIE → dashboard code is on GitHub.
   - **Fri 27 Nov:** all code is on GitHub. PM tags `v0.9-test` before the tests start.
   - **Tue 8 Dec:** PM tags `v1.0`, checks that Contributors shows all 5 members and that the repo has no secrets or user photos.
   Before each push, run `git status` and check that no `config.h`, `.env`, password or photo is in the list.

## Shared interfaces (Pornpipat locks the final version by Tue 17 Nov)

Broker: Mosquitto on the laptop, port 1883 inside the room network, username + password (no anonymous).
The laptop has a fixed IP. QoS 1 for all messages. `ts` = Unix time in seconds (all boards use NTP).
`seq` goes up by 1 for each message from one node. The PM uses it to count lost packets.

| From → To | Topic | Example payload |
|---|---|---|
| bed1 → gw1 (via broker) | `daydial/node/bed1` | `{"node_id":"bed1","seq":1042,"vib":0,"on_bed":1,"btn":0,"ts":1793363400}` |
| cam1 → laptop | HTTP `http://<cam1-ip>/capture` (JPEG), laptop asks every 5 s | — (frames never leave the room) |
| laptop → gw1 | `daydial/node/cam1` | `{"node_id":"cam1","seq":311,"labels":[{"c":"person","p":0.91},{"c":"book","p":0.77}],"ts":1793363400}` |
| pc1 → gw1 | `daydial/pc/pc1` | `{"node_id":"pc1","seq":12,"category":"video","ts":1793363400}` |
| Telegram bot → gw1 | `daydial/gw/cmd` | `{"cmd":"private","on":true}` |
| gw1 → bot (alerts) | `daydial/gw/alert` | `{"type":"sitting","min":60,"ts":1793363400}` |
| gw1 → NETPIE | `@msg/daydial/event` | `{"node_id":"gw1","activity":"reading","start":"2026-10-30T19:00:00+07:00","end":"2026-10-30T20:00:00+07:00"}` |
| gw1 → NETPIE | `@shadow/data/update` | `{"data":{"activity":"reading","group":"study","since":"...","today_min":{"sleep":475},"light":2310,"desk":1}}` |

bed1 sends one message every 5 s, and one more at once when the vibration switch or a button changes.
`vib` = vibration pulses in the last 5 s. `on_bed` = IR obstacle sees a person.
gw1 reads its own `light` (raw LDR 0–4095, not lux) and `dist_cm`; they go to the NETPIE shadow, not to the broker.

## Sensors and parts

Borrowed (only sensors, max 5, from the KY-0xx kit "IoT Sensor List"):

| Borrow | Box | Board |
|---|---|---|
| #16 KY-018 photo resistor | 28 | gw1 (on the clock, looks at the desk) |
| #2 KY-002 vibration switch | 2 | bed1 (on headboard) |
| #29 KY-032 IR obstacle | 12 | bed1 (on bed rail) |
| #39 ultrasonic (HC-SR04) | 39 | gw1 (front of the clock) |
| ~~#13 KY-015 (DHT11)~~ | — | out of stock (16 Nov): not used |

We have **exactly 5 sensor types** now (LDR, ultrasonic, vibration, IR obstacle, camera). M1 needs 5.
Test every sensor on the day you borrow it. If one breaks, M1 fails: tell the PM at once.

Buy: 2 × ESP32 DevKit (bed1, gw1), 1 × ESP32-CAM AI-Thinker + ESP32-CAM-MB, 5 V 2 A adapter, SG90 servo,
2 push buttons, RGB LED + 220 Ω resistors, breadboards, jumper wires. Team: a laptop that stays on.

Dial groups (same order and color everywhere: dial, dashboard, slides):

| Group | Servo angle | Color |
|---|---|---|
| sleep | 15° | `#3F4FA8` |
| study / work | 45° | `#178270` |
| entertainment | 75° | `#E07B24` |
| eating | 105° | `#E5BE3A` |
| outside | 135° | `#6FA8D6` |
| other | 165° | `#9AA3AD` |

## Repo layout

```
firmware/node/      bed1                                                (Mewatee)
firmware/cam/       cam1 ESP32-CAM                                       (Mewatee + Phonlaphat)
firmware/gateway/   gw1: sensors, servo, NETPIE TLS, LittleFS buffer     (Phonlaphat)
firmware/gateway/rules.*  activity rules + timer (C++)                   (Pornpipat)
laptop/yolo_bridge.py     cam1 frames → YOLO → labels                    (Pornpipat, since 17 Nov)
laptop/telegram_bot.py                                                   (Narawin)
laptop/mosquitto.conf                                                    (Phonlaphat)
dashboard/          NETPIE dashboard export (JSON) + screenshots         (Narawin)
tools/pc_watcher.py active-app category → MQTT                           (Pornpipat)
tools/metrics/      latency, packet delivery, uptime scripts             (Napatpong)
docs/               handoffs, architecture, message format, test plan, metrics
config.example.*    secret templates (real config is in .gitignore)
```
