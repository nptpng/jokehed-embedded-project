# Handoff: Napatpong Panpuek

Role: **Project Manager & Test Lead**
Read first: `README.md` in this folder, the root `README.md`, the course spec (MyCourseVille).
Updated 16 Nov: no Raspberry Pi (ESP32 gw1 + ESP32-CAM cam1 + laptop), Mewatee ↔ Narawin roles swapped.

## Your goal
Make the team finish each milestone on time. Plan and run the tests, measure at least 3 metrics with real data,
run the field test, and put together the report and the videos.

## What you own
- GitHub repo admin, the task board, the weekly meeting, parts (borrow + buy).
- `docs/test-plan.md`, `docs/metrics/`, `tools/metrics/` (latency, packet delivery, uptime scripts).
- Checkpoint video, final video, final report assembly, slot booking, peer evaluation reminders.
- Course items: Testing and Analysis 10 points, Field Testing 3, Evidence 2, Video 4, Report 6,
  milestones (−2 points each if missed).

## What you get from others
| From | What |
|---|---|
| Mewatee | `seq` numbers in every bed1 message, Wi-Fi off/on test log. |
| Phonlaphat | Uptime log, buffer test result, camera → servo latency (with Pornpipat). |
| Narawin | Alert time (event → Telegram), screenshots, tester feedback. |
| Pornpipat | YOLO inference time (mean / min / max) by 24 Nov, AI accuracy table, diagram, demo plan. |
| Everyone | Their report section by **Sat 5 Dec**. |

## Tasks
| Dates | Task | Done when |
|---|---|---|
| 16–17 Nov | Ask the TA 3 questions: (1) does cam1 count as a physical node for Scalability? (2) is camera → laptop (AI) → gateway OK? (3) are our changes after the proposal (new sensor types, no Pi, role swap) OK without penalty if we explain them in the report? The official PDF only gives "another model of the same sensor type" as the example. | (2) and (3) answered by the course Q&A (19 Nov) → `docs/ta-answers.md`. (1) still open: ask the TA. |
| 15–17 Nov | Create the public GitHub repo, add all 5 members, `.gitignore` + `config.example.*`. Borrow 3 kit sensors (#39, #2, #29; #13 KY-015 is out of stock; #16 KY-018 is replaced by the team's MH-Sensor-Series light module since 23 Nov) and test each one the same day. Buy 2 × ESP32, 1 × ESP32-CAM + MB board, SG90, buttons, RGB LED, wires. | Every member pushed one commit; every member has their parts. |
| 9–16 Nov | Interview the 5 members. Everyone keeps Screen Time screenshots (7 days). | Evidence in `docs/evidence/` (no private data). |
| 16–19 Nov | Test plan v1: normal use, edge cases, failures (Wi-Fi off, broker down, **laptop off / asleep**, **cam1 offline**, sensor unplugged, power loss, lens covered). | At least 12 cases in `docs/test-plan.md`. |
| 17–19 Nov | Video script (≤ 2 min): bed1 → gw1 → NETPIE → dashboard. Shoot Wed 18–Thu 19. **Submit by Thu 19 night** (deadline Fri 20 23:59). | Video is on MyCourseVille. |
| 21–27 Nov | Metrics scripts (table below). Find 3 real testers and get their OK (no photos stored). | Scripts give numbers on test data. |
| 28 Nov–4 Dec | 24 h run (laptop on, sleep off). Each tester runs it 1 day and keeps their own notes. Repeat each measurement (≥ 10 runs), report mean / min / max. Compare with our goals and with similar systems. | Results table and graphs in `docs/metrics/`. |
| 5–8 Dec | Report ≤ 10 pages, video 3–5 min (public or unlisted), slides with Narawin, source zip + repo link, book the slot, bring a hotspot, Q&A rehearsal, remind everyone about peer evaluation. | All files submitted by Tue 8 Dec 23:59. |

## Push to GitHub
You are the repo admin. You also must have your own commits (M8).

| When | Push / check |
|---|---|
| 15–17 Nov | Create the public repo, add all 5 members. Push `README.md`, `.gitignore` (`config.h`, `.env`, `*.jpg` / `*.png` from users), `config.example.h`, `.env.example`, `docs/` (handoffs, parts list, project summary). Check that every member pushed a first commit. |
| 16–17 Nov | `docs/evidence/` (interview summary + Screen Time, private data removed), `docs/ta-answers.md`. |
| 16–19 Nov | `docs/test-plan.md`. |
| 19–20 Nov | Checkpoint video link in the README. |
| 21–27 Nov | `tools/metrics/` (metric scripts). Tag `v0.9-test` on 27 Nov. |
| 28 Nov–4 Dec | `docs/metrics/` (tables + graphs), `docs/field-test.md`. |
| 5–8 Dec | Report PDF + video link in the README. Check Contributors shows 5 members. Check the repo has no secrets or user photos. Tag `v1.0`, then zip for submission. |

## Metrics (need ≥ 3, method stated, repeated)
| Metric | Method |
|---|---|
| Latency bed1 → dashboard | bed1 puts `ts` in the message (NTP time). A subscriber on NETPIE logs the arrival time. Latency = arrival − `ts`. ≥ 10 runs. |
| Latency camera → servo (new option) | Put a book in front of cam1 and time until the dial moves (video at 60 fps, count frames). ≥ 10 runs. |
| Packet delivery rate bed1 → gw1 | Count received `seq` vs the expected count. PDR = received / expected. 1 h and 24 h. |
| Uptime over 24 h | gw1 sends a heartbeat every 60 s. Uptime = heartbeats seen / heartbeats expected. Log laptop uptime too. |
| Extra: AI accuracy | Pornpipat's table: rule output vs tester notes in 15 min slots. The value itself is not scored. |

## Report checklist (1 point each part)
1. Introduction and problem (interviews + Screen Time as evidence).
2. Related work (Hikvision classroom, Timeular, RescueTime, Withings, Nest Hub; course groups 27, 7, 21) with references.
3. System design: diagram, nodes, gateway, laptop AI, cloud, dashboard, message format. Explain the changes from the proposal.
4. Test results and metrics.
5. Discussion and conclusion.
6. Roles and contribution (with the role swap), Git link, AI tool declaration.

## Risks to watch
| Risk | Action |
|---|---|
| Laptop off or asleep → no AI, no broker, no bot | Disable sleep; auto-start script; gw1 falls back to bed rules and buffers events. |
| TA says cam1 is not a node / camera path not OK | Ask on 16–17 Nov. Fallback: 2 simulated nodes (Scalability 2/3). |
| ESP32-CAM resets (heat, power) | USB port or charger ≥ 1 A, short cable (no adapter); test 1 h early. |
| Exactly 5 sensor types: one broken sensor = M1 fails (−2) | Test all 4 borrowed sensors on day 1. If one breaks, borrow or buy a new one at once (a DHT11 is cheap and adds a 6th type). |
| Format not locked on 17 Nov | Ask Pornpipat on Tue. Everyone else is blocked. |
| New roles: Mewatee and Narawin need time to learn | Pair them with the old owner for 1 day; keep tasks small. |
| **KY-032 IR on bed1 not working (19 Nov)** → M1 fails (−2) and Q&A Q5 says every sensor must really be used | Check power LED, trimpot, EN jumper, test sketch on GPIO 26. If dead: borrow 1 more (we use 4 of 5) or buy one (~30–50 baht). |
| Repo is private (19 Nov) → M8 needs a repo open to the internet | History has no secrets. Owner: Settings → Danger Zone → Make public. |
| Narawin has no commit yet → M8 needs commits from every member | Ask for the first push (dashboard export) this week. |
| Servo / rules not running yet → M2 and M4 need the actuator driven by the system (Q&A Q13) | Rules (`rules.*`) are merged; Phonlaphat + Pornpipat run them on gw1 in week 4. |
| Pornpipat overloaded 19–27 Nov (since 17 Nov he owns `yolo_bridge.py` + rules + PC script + enclosure) | Check his progress every 2 days. If he slips: first move the enclosure build to a free member, then the PC script. YOLO + rules stay with him (M4 in Q&A). |
| Live demo fails | Record a backup video in W5. Bring a hotspot. |

## Who to ask
TA / instructor: scoring questions above. Team: see each member's handoff.
