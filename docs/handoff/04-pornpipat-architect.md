# Handoff: Pornpipat Onchum

Role: **System Architect & Integration**
Read first: `README.md` in this folder, the root `README.md`, the course spec (MyCourseVille), `../change-esp32-cam.md`.
Updated 16 Nov: no Raspberry Pi. The rules + timer now run in C++ on the gateway ESP32 (`gw1`).
Updated 17 Nov (PM decision): you also own `laptop/yolo_bridge.py` (moved from Phonlaphat). It is the same
Python + MQTT loop as `pc_watcher.py`, and its labels go straight into your `rules.cpp`, so you can explain
image → YOLO → rules → servo (M4) in Q&A.

## Your goal
Make all parts fit together. You own the diagram, the message format, the YOLO bridge on the laptop, the activity
rules + timer (C++ on gw1), the PC script, the enclosure, and the privacy button + status LED. You run the end-to-end integration.

## What you own
- `docs/architecture.md` (+ diagram), `docs/message-format.md`.
- `firmware/gateway/rules.*` (C++), `laptop/yolo_bridge.py`, `laptop/requirements.txt`, `tools/pc_watcher.py`,
  `config.example.*`, repo layout.
- Hardware: clock enclosure (holds gw1, cam1, servo, MH light sensor (LDR), ultrasonic; LDR looks at the desk), dial face, lens cover,
  privacy button, RGB status LED, wiring.
- Course items: Architecture and Data Flow 2 points (real-time decision on the gateway),
  M4 full chain (cam1 frame → YOLO labels → rules → servo + timer).

## What you get from others
| From | What |
|---|---|
| Phonlaphat | A place in the gw1 loop to call the rules; LDR and ultrasonic values; MQTT username and password for the laptop broker. |
| Mewatee | bed1 messages in the locked format; cam1 `/capture` URL (fixed IP). |
| Narawin | Which alerts and commands the bot needs. |

## What you give to others
| To | What |
|---|---|
| Everyone | The new topics + JSON, locked by **Tue 17 Nov**. Everyone waits for this. |
| Phonlaphat | `rules.h/.cpp` with a small API, for example `Decider::update(now, inputs)` → closed events, `Decider::current()`. |
| Narawin | Alert rules, thresholds and the `daydial/gw/alert` format. |
| Phonlaphat | cam1 labels on `daydial/node/cam1` (from `yolo_bridge.py`) for gw1. |
| Napatpong | AI accuracy table (rule output vs the user's own notes); YOLO inference time (mean / min / max) by 24 Nov. |

## Tasks
| Dates | Task | Done when |
|---|---|---|
| 16–17 Nov | Update the format for cam1, pc1, laptop broker (start from `README.md`). Write `docs/message-format.md`. New block diagram. | Team agrees in chat by Tue 17 Nov. |
| 18–19 Nov | Integration for the video: bed1 → gw1 (ESP-NOW) → NETPIE → dashboard. ✅ raw data works 19 Nov. Next: update `message-format.md` and `architecture.md` so ESP-NOW is the main bed1 path (not backup). Simple bed rules first (sleep / rest / away). | Full loop works on camera for the checkpoint video. |
| 18–19 Nov | `yolo_bridge.py` start: `pip install ultralytics paho-mqtt opencv-python requests`, then run YOLOv8n on one local image. | YOLO prints labels for a test image. |
| 19–21 Nov | `yolo_bridge.py`: read a frame from cam1 `/capture` (Mewatee) every 5 s, YOLOv8n (conf ≥ 0.5), publish labels to `daydial/node/cam1` with `node_id`, `seq`, `ts`, QoS 1. Delete the frame at once. | Labels reach the broker every 5 s. |
| 21–24 Nov | Link `yolo_bridge.py` with `rules.cpp` on gw1. Measure inference time (mean / min / max). | A book in front of the camera → the dial shows study. Inference time given to the PM by 24 Nov. |
| 17–24 Nov | `rules.*` in C++ from the activity table in the root `README.md`: anti-flicker (4 of last 5), ignore < 1 min, multitask tag, timer closes events, sleep back-dating, alerts. Test on a PC first with fake inputs (PlatformIO `native` unit tests). | Tests pass; gw1 runs the rules. |
| 21–23 Nov | `pc_watcher.py`: active app → category. "Outside the room": laptop pings the phone's fixed IP every 60 s. | `pc1` and outside status reach gw1. |
| 21–27 Nov | Enclosure (laser cut or 3D print) for gw1 + cam1 + servo; dial face; lens cover; ultrasonic hole on the front. Privacy button (GPIO 25, interrupt) and RGB LED (GPIO 26/27/14: green = camera on, amber = private, red = offline). | Build Quality level 2 or better. |
| 28 Nov–4 Dec | Compare rule output with the testers' notes in 15 min slots. Tune the rules. | Accuracy table given to the PM. |
| 5–8 Dec | System design part of the report + diagram. Live demo plan (hotspot, laptop, power, backup video). | Demo plan checked in a rehearsal. |

## Notes
- Rule inputs: `on_bed` (KY-032), `vib` (KY-002 pulses) from bed1;
  `light` (raw LDR) and `dist_cm` (ultrasonic) from gw1 itself; `labels` from cam1 (via laptop); `category` from pc1; outside status from the laptop.
- When the laptop is off, there are no camera labels. Rules must fall back: desk activities = "other / unknown";
  bed rules still work.
- PC script: send only the category (`game`, `video`, `class`, `work`, `social`, `other`). Never the window title.
- YOLO: `yolov8n` pre-trained on COCO (Ultralytics); cite it in the report. Classes: person, book, keyboard, mouse,
  laptop, cell phone, cup, bowl. Frames stay in memory, are deleted at once, and are never saved or pushed.
  `CAM_URL` and the MQTT password go in `laptop/.env` (never pushed). Make the script start by itself when the laptop starts.
- Your busiest time is 19–27 Nov (YOLO + rules + PC script + enclosure). Tell the PM at once if a task slips.
- The examiners say if-else alone is not AI. Our AI is YOLO; the rules use its output. Say this clearly in the report.
- Keep `node_id` in every message and in the gateway code. It gives the scalability points.
- Write in the report why we changed from the proposal (sensors, no Pi, role swap).

## Push to GitHub
Push from your own account. `pc_watcher.py` sends only the category: never push window titles or logs with them.

| When | Push |
|---|---|
| Tue 17 Nov | `docs/message-format.md` (locked), `docs/architecture.md` + diagram. This is also your first commit. |
| 18–19 Nov | Video script / how to run the system, in the README. |
| 19–24 Nov | `laptop/yolo_bridge.py`, `laptop/requirements.txt`, `laptop/.env.example`. No frames or test images with faces. |
| 17–24 Nov | `firmware/gateway/rules.h` + `rules.cpp`, `firmware/gateway/test/` (native unit tests). |
| 21–23 Nov | `tools/pc_watcher.py`. |
| 21–27 Nov | Clock box files (STL / photos) in `docs/enclosure/`. |
| 28 Nov–4 Dec | `docs/metrics/accuracy.md` (right / wrong table). |
| 5–8 Dec | `docs/demo-plan.md`. |

## Proof to collect
- Diagram, message format doc, rules unit tests, YOLO inference time, enclosure photos, accuracy table.

## Who to ask
Gateway, broker and NETPIE: Phonlaphat. bed1 and cam1: Mewatee. Bot needs: Narawin. Dates and blockers: Napatpong.
