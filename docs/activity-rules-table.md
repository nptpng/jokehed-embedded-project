# DayDial — activity rule table (what makes each activity)

Source: `firmware/gateway/src/rules.cpp` (`Decider::evaluate`, `checkAlerts`) and `rules.h` (`Config`), state 6 Dec 2026.
Values in **bold** are the settings now in use on gw1 / the laptop.

## How gw1 decides (every 5 s)
1. gw1 checks the rules **from top to bottom**. The **first** rule that matches wins (priority 1 = highest).
2. **Anti-flicker:** the dial / activity changes only when **4 of the last 5** results (≈ 20 s) agree.
   Exceptions that change at once: privacy, shower button, `/gym` `/class`.
3. **Short activities:** an activity shorter than **1 min** is not saved as its own event (its time goes to the next one).
4. **Fresh data:** a bed1 / camera / PC sample is used only if it is ≤ **15 s** old. Old data = "unknown" for that source.
5. **Camera labels** come from YOLO on the laptop: **YOLOv8s, confidence ≥ 0.35** (`laptop/.env`). gw1 reads only 8 classes:
   person, book, keyboard, mouse, laptop, cell phone, cup, bowl.

## Rule table (in check order)
| # | Activity (`activity`) | Dial group (angle) | Rule = what must be true | Sensors / input |
|---|---|---|---|---|
| 1 | `private` | other (165°) | Private mode is ON: D25 touched to GND (privacy button) or Telegram `/private`. Camera stops. | gw1 D25 / bot |
| 2 | `gym` / `class` | outside (135°) / study (45°) | Telegram `/gym` or `/class` is ON (manual label) | bot |
| 3 | `shower` | other (165°) | bed1 shower button pressed once (ON); press again = OFF | bed1 button D21 |
| 4 | `sleeping` | sleep (15°) | On bed (IR) **and** no vibration for **20 min** (only **5 min** if the room is dark: light ≤ **800**). Start time is moved back to when the motion stopped. | bed1 IR D5 + KY-002 D4, gw1 LDR |
| 4b | `nap` | sleep (15°) | A `sleeping` that **started 09:00–17:59** and lasted **< 90 min** (decided when it ends) | same |
| 5 | `bed_rest` | other (165°) | On bed (IR) but not yet quiet long enough for sleep (vibration seen) | bed1 IR + KY-002 |
| 6 | **Desk rules** — need camera labels with `person` (fresh) | | | cam1 → YOLO |
| 6a | `eating` | eating (105°) | `person` + `bowl`, **or** `person` + `cup` with **no** keyboard/mouse/laptop and **no** book (cup next to a screen/book = coffee, not eating) | YOLO |
| 6b | `reading` | study (45°) | `person` + `book` | YOLO |
| 6c | `work` / `video` / `game` / `social` / `class` | study / entertainment / entertainment / entertainment / study | `person` + (`keyboard` or `mouse` or `laptop`) **and** the PC category from `pc_watcher` (front window: VS Code/Word/GitHub → work, YouTube/Netflix → video, Minecraft/Valorant/Roblox → game, Facebook/Discord/TikTok → social, Zoom/Meet/Teams/MyCourseVille → class; full list in `tools/pc_watcher.py` `RULES`) | YOLO + pc1 |
| 6d | `computer` | study (45°) | Same as 6c but the PC category is unknown / old / "other" | YOLO + pc1 |
| 6e | `phone` | entertainment (75°) | `person` + `cell phone` and **no** book | YOLO |
| 6f | `desk` | other (165°) | `person` seen but none of 6a–6e matches | YOLO |
| — | multitask tag | — | 2 or more of 6a–6e match at once → first match wins (order eating > reading > PC > phone) + tag `multitask` | YOLO |
| 7 | `work` / `video` / … (PC only) | as 6c | Camera does **not** see a person (or camera off), but the **ultrasonic sees someone** and the PC category is game/video/class/work/social | HC-SR04 + pc1 |
| 7b | `desk` | other (165°) | Ultrasonic sees someone, no other rule matches | HC-SR04 |
| 8 | `outside` | outside (135°) | Nobody at desk/bed **and** the user's phone has been off the Wi-Fi > **10 min** (laptop pings `PHONE_IP`). **Not active now:** `PHONE_IP` is empty (phone = hotspot). | pc_watcher ping |
| 8b | `away` | other (165°) | Ultrasonic sees **nobody** at the desk and nobody on the bed. "Nobody" includes an echo beyond range: gw1 reports **400 cm** (valid). Only "no echo at all" (999, e.g. a loose wire) gives `unknown`. (Fixed 6 Dec; before, an empty room always gave `unknown`.) | HC-SR04 |
| 9 | `unknown` | other (165°) | Not enough fresh data (for example gw1 sensors and bed1 data all old) | — |

**Important order effect:** rules 3–5 (bed) come **before** the desk rules. If the bed1 IR wrongly says "on bed"
(`on_bed = 1`), gw1 shows `bed_rest` / `sleeping` even when you sit at the desk.

## Alerts (Telegram, max once per type per 30 min)
| Alert | Rule |
|---|---|
| Sitting too long | Ultrasonic sees you at the desk for **60 min** without a break (a break = nobody for ≥ 60 s) |
| Entertainment too long | `game` or `video` for **90 min** in a row |
| Too dark while reading | `reading` and room dark (light ≤ **800**) for **30 s** |

## Settings and where they live
| Setting | Value | Where |
|---|---|---|
| Light "dark" threshold | **800** (dark = low value) | gw1 `config.h` `LDR_DARK_THRESHOLD` (code default 1500) |
| Desk presence | ultrasonic distance < **80 cm** (`DESK_THRESHOLD_CM`, + hysteresis to leave) | `main.cpp` defaults |
| YOLO model / confidence | **yolov8s.pt / 0.35** | `laptop/.env` `YOLO_MODEL`, `YOLO_CONF` |
| gw1 label limit | **0.35** (labels below it are ignored; must match `YOLO_CONF`) | gw1 `config.h` `LABEL_MIN_P` (code default 0.5) |
| Camera frame period | 5 s | `YOLO_PERIOD_S` |
| Sleep quiet time | 20 min (5 min dark) | `rules.h` `sleepQuietS`, `sleepQuietDarkS` |
| Anti-flicker | 4 of 5 | `rules.h` `windowAgree`, `windowSize` |
