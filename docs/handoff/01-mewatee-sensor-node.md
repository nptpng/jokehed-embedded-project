# Handoff: Mewatee Suwansalee

Role: **Embedded Developer (Sensor Node)** (new role from 16 Nov; before this, Narawin had it)
Read first: `README.md` in this folder, the root `README.md`, the course spec (MyCourseVille).

## Your goal
Make the bed node `bed1`: an ESP32 that reads the sensors at the bed and sends them to gw1.
**Updated 19 Nov:** bed1 now sends straight to gw1 with **ESP-NOW** (ACK + retry + backlog), not MQTT through the laptop.
Done: bed1 → gw1 works. **Open: KY-032 IR does not work** — check power LED, trimpot, EN jumper, then replace it (M1 needs it).
It must not lose data, must reconnect by itself, and must use FreeRTOS, interrupts and OTA.
Also make the camera node `cam1` (ESP32-CAM) send frames over Wi-Fi. Pornpipat's `yolo_bridge.py` on the laptop reads them
(since 17 Nov; Phonlaphat can still help with the ESP32 side).

## What you own
- Folder: `firmware/node/` (PlatformIO; `NODE_ID` set by a build flag). Help with `firmware/cam/`.
- bed1: ESP32, KY-002 vibration switch, KY-032 IR obstacle, shower button.
  (16 Nov: KY-018 LDR moved to gw1 because KY-015 was out of stock.)
- cam1 (you make the board; Pornpipat reads the frames with YOLO): ESP32-CAM AI-Thinker (OV2640) + ESP32-CAM-MB programmer.
- Course items: M1 (node side: 2 sensor types on bed1 + the camera on cam1; we have exactly 5 types, so none may fail), M3 (node → gateway),
  E1 (RTOS), E2 (interrupts), E6 (OTA on bed1), node side of E4 (QoS 1 + retry),
  Scalability (bed1 + cam1 = 2 physical nodes, ask TA).

## What you get from others
| From | What |
|---|---|
| Pornpipat | Topics and JSON format (locked Tue 17 Nov). See `README.md`. |
| Phonlaphat | The same `LINK_PMK` / `LINK_LMK` as gw1, and the Wi-Fi SSID gw1 uses (bed1 scans it to find the ESP-NOW channel). |
| Napatpong | The borrowed sensors (#2, #29), ESP32, ESP32-CAM, push button. |

## What you give to others
- bed1 sample over ESP-NOW (same JSON as `daydial/node/bed1`): `boot_id`, `seq`, `ts`, `vib` (pulses), `vib_window_s`, `on_bed` (0/1), `btn`, `shower_on`.
- Every 5 s, plus at once when the vibration switch or a button changes. Every message has `node_id`, `seq`, `ts`.
- cam1: a JPEG at `http://<cam1-ip>/capture` that the laptop can read every 5 s. Give the URL (fixed IP) to Pornpipat for `yolo_bridge.py`.

## Tasks
| Dates | Task | Done when |
|---|---|---|
| 16–18 Nov | bed1: KY-002 (interrupt, count pulses), KY-032 (digital), shower button. ESP-NOW to gw1 with ACK + retry. Send JSON. | ✅ Done 19 Nov (ESP-NOW). Still to test: 1 h with no gap in `seq`. |
| 19–24 Nov | cam1 (test with Pornpipat's `yolo_bridge.py`): start from the `CameraWebServer` example, VGA (640×480), JPEG quality ~12, fixed IP, `/capture` endpoint. USB power from a port or charger that gives ≥ 1 A (no adapter). | The laptop gets one frame every 5 s for 1 h without a reset. |
| 21–25 Nov | E1: FreeRTOS tasks + queues (table below). E2: vibration switch and button use ISRs. | No busy polling. You can explain each priority. |
| 24–27 Nov | E4 node side: ACK + retry + backlog when gw1 does not answer (already in bed1.ino — test and record it). E6: OTA with a password (bed1). | Wi-Fi off 5 min → on: no gap in `seq`. OTA works. |
| 28 Nov–4 Dec | Fix bugs from the 24 h test. Help the PM count lost packets from `seq`. | No crash in 24 h. |
| 5–8 Dec | Write the sensor node part of the report (about 1 page). Practice Q&A. | PM has your text by Sat 5 Dec. |

If time is short, drop E6 (OTA) first. Tell the PM before you drop it.

## Suggested FreeRTOS design (E1)
| Task | Priority | Runs | Does |
|---|---|---|---|
| `buttonTask` | 3 (highest) | on event | Waits on a queue from the ISR, debounce 50 ms, puts an event on `sendQueue`. |
| `sensorTask` | 2 | read every 1 s, send every 5 s | Reads IR, reads and clears the vibration pulse count, builds JSON, puts it on `sendQueue`. |
| `mqttTask` | 2 | on event | Takes from `sendQueue`, publishes with QoS 1, retries, keeps a ring buffer when offline. |
| `otaTask` | 1 (lowest) | every 100 ms | `ArduinoOTA.handle()`. |

Reason for the order: a button or vibration event must never be lost, so it has the highest priority.
OTA is not time-critical, so it has the lowest.
ISR rule (E2): the ISR only adds 1 to a counter or calls `xQueueSendFromISR`. No `delay`, no `Serial`, no ESP-NOW / MQTT send in the ISR.

## Pins (bed1)
| Part (kit no.) | Pin | Note |
|---|---|---|
| KY-002 vibration switch (#2) | S → GPIO 27, middle → 3.3 V, − → GND | Interrupt on change. Fix it to the headboard. Try 2–3 places. Quiet 20 min = asleep; many pulses = resting. |
| KY-032 IR obstacle (#29) | OUT → GPIO 26, + → 3.3 V, GND → GND, EN not connected | On the bed rail, looking across the mattress. Turn the potentiometer so it sees a person but not the blanket. OUT = 0 when something is in front. |
| Shower button | GPIO 25 | `INPUT_PULLUP`, interrupt on falling edge. |

## cam1 notes
- AI-Thinker ESP32-CAM has few free pins. It does only the camera. No sensors on it.
- It gets hot and resets on weak power. Power it by USB through the MB board, from a port or charger that gives ≥ 1 A, with a short cable. If you see "Brownout detector", change the port or the cable.
- Flash it through the ESP32-CAM-MB board. Keep the Wi-Fi password in the untracked config.
- Frames go only to the laptop in the room. Never to the internet.

## Push to GitHub
Push from your own account. Never push the real `config.h` (Wi-Fi password, ESP-NOW keys, OTA password). Also push `docs/bed1-gw1-espnow.md` (it is linked from bed1.ino but not in the repo).

| When | Push |
|---|---|
| By Tue 17 Nov | First commit: `firmware/node/` folder with a short README. |
| 16–18 Nov (bed1) | `firmware/node/` (vibration, IR, button, ESP-NOW) ✅ pushed 19 Nov, `firmware/node/platformio.ini`, `config.example.h` (no real values). |
| 19–24 Nov (cam1) | `firmware/cam/` (`/capture`, fixed IP), README: how to flash with the MB board. |
| 21–25 Nov (E1, E2) | `firmware/node/` with tasks + queues + ISR, `docs/node-rtos.md` (priority table + queue diagram). |
| 24–27 Nov (E4, E6) | `firmware/node/` with retry + ring buffer, ArduinoOTA. |
| 28 Nov–4 Dec | Bug fixes + watchdog in `firmware/node/` and `firmware/cam/`. |
| 5–8 Dec | bed1 circuit photo + pin map in `docs/`. |

## Proof to collect (for the report and Q&A)
- Task / priority table and a queue diagram.
- Serial log of a Wi-Fi off/on test with `seq` numbers.
- Short video of an OTA update.
- Photos of the wiring and where each sensor is fixed on the bed (no people in the photos).
- Calibration notes: IR range setting, vibration test results.

## Who to ask
Format, topics and the YOLO bridge (reads cam1): Pornpipat. Broker and ESP32 help: Phonlaphat. Parts, dates and blockers: Napatpong.
