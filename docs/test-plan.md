# DayDial test plan

**Owner: Napatpong (PM & Test Lead)** · v1, 3 Dec 2026 · Final deadline Tue 8 Dec 23:59.
Fill in **Result** (Pass / Fail / Not run) and **Date** after each test. Put proof (log file, video, screenshot)
in `docs/metrics/` or `docs/evidence/`. Never put user photos or secrets in the repo.

Metric scripts: `tools/metrics/` (see its README). Run `netpie_logger.py` during **every** test below.

## 1. Before each test
- [ ] gw1, bed1, cam1 on USB power (port ≥ 1 A). Laptop on charger, **sleep off**, clock synced.
- [ ] Laptop: MQTT broker (amqtt on the main laptop, see `laptop-setup.md`), `yolo_bridge.py`, `telegram_bot.py`, `pc_watcher.py` running.
- [ ] Dashboard open. Telegram open on a phone.
- [ ] `netpie_logger.py` running. bed1 Serial log with `serial_log.py` (if bed1 is near the laptop).
- [ ] Write the start time, place and firmware commit in the test log (section 6).

## 2. Requirement check (one time, before the 24 h run)
| ID | Req | Test | Pass when | Owner | Result | Date |
|---|---|---|---|---|---|---|
| R1 | M1 | Change each of the 5 sensors: cover KY-018, hand in front of HC-SR04, shake KY-002, lie on bed (KY-032), person in front of cam1 | Each change shows in the NETPIE Shadow / dashboard within 15 s | Napatpong + all | | |
| R2 | M2 | Change the activity (sit with a book, then leave) | Servo needle moves to the new group | Phonlaphat | | |
| R3 | M3 | bed1 sends while the laptop is off | Shadow `bed1.via = espnow`, `online.bed1 = true` | Mewatee | | |
| R4 | M4 | Book in front of cam1 for 1 min | YOLO labels → gw1 rules → activity = reading → servo moves (AI output drives the actuator) | Pornpipat | | |
| R5 | M5 | Open the dashboard after 1 h | Raw values (light, distance, vib, on_bed) and events are in the Feed and on the dashboard | Narawin | | |
| R6 | M6 | Make one alert (for example: dark while reading) | Telegram message arrives | Narawin | | |
| R7 | M7 | Servo blocked by hand for 10 s; check wires and USB power | Servo stops (timeout), nothing gets hot, no Li battery charging unattended | Phonlaphat | | |
| R8 | M8 | Open the repo in a private browser window (not signed in) | Repo is **public**, 5 contributors, no `.env` / `config.h` / tokens / user photos in history | Napatpong | | |

## 3. Normal use and edge cases
| ID | Case | Steps | Expected | Owner | Result | Date |
|---|---|---|---|---|---|---|
| N1 | Reading | Sit at the desk with a book 5 min | Activity = reading after ≤ 4 of 5 frames agree (~20 s); needle = Study | Pornpipat | | |
| N2 | Computer use | Watch YouTube 5 min, then VS Code 5 min | pc1 category video → work; dashboard shows both | Pornpipat | | |
| N3 | Eating | Bowl or cup at the desk 5 min | Activity = eating; multitask tag if the PC is also on | Pornpipat | | |
| N4 | Away | Leave the desk 3 min | No person + ultrasonic sees no one → away | Phonlaphat | | |
| N5 | Sleep | Lie on bed, no motion 20 min (5 min with the light off) | Sleep; start time back-dated to when motion stopped | Mewatee | | |
| N6 | Shower | Press bed1 button, wait 5 min, press again | Shower event of ~5 min | Mewatee | | |
| N7 | Privacy | Press the privacy button, then `/private` in Telegram | Camera stops, LED shows private, time logged as other | Narawin | | |
| E1 | Short activity | Pick up a cup for 20 s only | No new activity (< 1 min is ignored) | Pornpipat | | |
| E2 | Flicker | Walk in and out of the camera view 5 times in 30 s | Activity does not change back and forth | Pornpipat | | |
| E3 | Lens covered | Put the lens plug in | Camera result = unknown / other; no wrong activity | Pornpipat | | |
| E4 | Dark room | Light off while reading | KY-018 value drops; dark-reading alert in Telegram | Narawin | | |

## 4. Failure and recovery (Robustness level 3: recover with no help)
| ID | Failure | Steps | Expected | Owner | Result | Date |
|---|---|---|---|---|---|---|
| F1 | Room Wi-Fi off 10 min | Turn the router off during 3 activity changes, then on | Needle still moves; gw1 buffers events (LittleFS); after Wi-Fi returns, 3 events reach NETPIE in order, no duplicates | Phonlaphat | | |
| F2 | Laptop off / asleep | Close the laptop 10 min | cam1 + pc1 → unknown; bed1 rules still work over ESP-NOW; `online.laptop = false`; all recovers when the laptop is back | Napatpong | | |
| F3 | Broker stopped | Stop the broker 5 min | bed1 data still arrives over ESP-NOW; gw1 reconnects by itself | Phonlaphat | | |
| F4 | cam1 unplugged | Unplug cam1 5 min | `online.cam1 = false`, desk activity = unknown, no crash; recovers when plugged in | Mewatee | | |
| F5 | gw1 power loss | Unplug gw1 30 s during an activity | New `boot_id`; `today_min` kept; back online in ≤ 1 min | Phonlaphat | | |
| F6 | bed1 power loss | Unplug bed1 30 s | gw1 shows bed1 offline after 15 s; bed1 back by itself; seq restarts (PDR script handles it) | Mewatee | | |
| F7 | Sensor unplugged | Pull the KY-032 signal wire 1 min | No crash; value is stale / unknown; recovers when plugged in | Mewatee | | |
| F8 | Internet only down (Wi-Fi OK) | Unplug the router WAN cable 10 min | Same as F1; TLS to NETPIE reconnects by itself | Phonlaphat | | |

## 5. Metrics and long tests
| ID | Test | How | Repeats | Pass / goal | Owner | Result | Date |
|---|---|---|---|---|---|---|---|
| M-a | Latency bed1 → dashboard | `latency.py` on the logger CSV (+ `--changes`) | ≥ 10 (all samples of the run) | goal: mean ≤ 10 s | Napatpong | **Pass**: n = 16,895, mean 3.89 s, min 0.27, max 7.92, stdev 1.50 (gw1 → NETPIE alone: mean 0.70 s) | 7 Dec |
| M-b | ESP-NOW round trip | `bed1_serial.py` on a bed1 Serial log | ≥ 10 | goal: mean ≤ 100 ms | Mewatee | | |
| M-c | Latency camera → servo | 60 fps video, `manual_stats.py` | ≥ 10 runs | goal: ≤ 30 s (anti-flicker needs ~20 s) | Pornpipat + Napatpong | | |
| M-d | PDR bed1 → gw1 | `pdr.py --window 1` and `bed1_serial.py` | 1 h windows + 24 h | goal: ≥ 99 % | Napatpong | **Pass**: 17,304 of 17,304 = 100.00 %; 23 one-hour windows all 100 % (also 339 of 339 during the 28 min Wi-Fi loss) | 7 Dec |
| M-e | Uptime 24 h | `uptime.py --hours 24` | 1 run of 24 h | goal: ≥ 99 % gw1, 0 manual restarts | Napatpong + Phonlaphat | **98.12 %** (1413 of 1440 min). The only gap = 28.3 min when the hotspot phone left the room (recovered alone); 100 % outside it. bed1 98.12 %, cam1/YOLO 97.29 %. 1 gw1 reboot (loose USB plug, 04:12), 1 manual restart of the YOLO program | 7 Dec |
| M-f | Alert time | event → Telegram message, stopwatch | ≥ 10 | goal: ≤ 10 s | Narawin | | |
| M-g | YOLO time per frame | `yolo_bridge.py` log | ≥ 100 frames | report only | Pornpipat | | |
| M-h | AI accuracy (extra) | Rule output vs tester notes, 15 min slots | per tester | report only (not scored) | Pornpipat | | |
| L1 | 24 h run (Field level 2) | Whole system on, normal life, logger on | 1 × 24 h | no manual restart; F-cases that happen are written down | Napatpong | **Done with notes**: 24.00 h logged, 19,180 rows. 19 h 23 min with no manual help; then YOLO program restart (04:15) and a short gw1 power loss (04:12). See section 6 and `docs/metrics/results.md` | 6–7 Dec |
| L2 | Real users (Field level 3) | Up to 3 testers, 1 day each in their own room, they keep their own notes; get their OK first, no photos stored | 1 day each | feedback in `docs/feedback.md` | Napatpong + Narawin | | |

## 6. Test log
| Date / time | Test ID | Place | Firmware commit | What happened | Proof file |
|---|---|---|---|---|---|
| 6 Dec 06:07–07:40 | N1–N4, N6, N7 + phone, bed rest | PM's room, phone hotspot | b9768d8 + uncommitted gw1 fixes (YOLO label limit 0.35 via config.h; ultrasonic > 400 cm = nobody) | All PASS after 2 gw1 fixes: reading, phone, eating, work, video, away, shower on/off, bed rest, privacy on/off. Before the fixes reading / phone / video / away failed (gw1 dropped labels < 0.5; no echo = "cannot read" → unknown). YOLOv8s, conf 0.35. | `tools/metrics/logs/activity_test_20261206_0607.csv`, `activity_test_20261206_0733.csv` |
| 6 Dec 07:42:58–08:10 | L1 24 h run (try 1, stopped) | PM's room, phone hotspot TestD | same as above | Hotspot dropped ~07:53. gw1 + bed1 recovered by themselves; **cam1 did not** (after 20 s it went to its setup AP "cam1-test" and never retried) → needed a USB replug. Run stopped. | `tools/metrics/logs/netpie_20261206_0742.csv` |
| 6 Dec ~08:05 | cam1 fix | same | + uncommitted cam1 fix: in fallback AP with no client for 60 s → restart and try the hotspot again (`AP_RETRY_MS`) | cam1 reflashed (COM7) + replug | — |
| 6 Dec ~08:08 | F1 (short) | same | same | Hotspot off ~90 s, then on. PC back on TestD; cam1 restarted by itself and back on the hotspot (no replug); gw1 same boot_id, `queued_events = 0`; bed1 ESP-NOW kept sending. **Pass.** | logger output |
| 6 Dec 08:10:52–08:30 | L1 24 h run (try 2, stopped) | PM's room, phone hotspot TestD | b9768d8 + uncommitted gw1 + cam1 fixes | Stopped for a servo test: the needle was wrong for some groups. gw1 also restarted by itself ~08:26. | `tools/metrics/logs/netpie_20261206_0810.csv` |
| 6 Dec ~08:30 | R2 servo check | same | test sketch | Servo mounted reversed (15° pointed at "Other"). Reversed sweep (180 − angle): all 6 labels correct. Fix: `DIAL_REVERSED 1` in gw1 config.h (code default 0); needle reset at 90° = dial middle. **Pass after fix** (eating → 75° → "Eat"). | — |
| 6 Dec 08:40:20 → | L1 24 h run (try 3, start) | PM's room, phone hotspot TestD | b9768d8 + uncommitted gw1 (label limit, 400 cm, `DIAL_REVERSED`) + cam1 (Wi-Fi retry) fixes | Start. All 5 parts online, queued 0, dropped 0. PC never sleeps on AC; Windows Update paused until 8 Dec. | `tools/metrics/logs/netpie_20261206_0840.csv` |
| 6 Dec 21:37:03–22:05:19 | F1 (long, inside L1 try 3) | same | same | PM took the phone (hotspot) outside: Wi-Fi + internet off **28.3 min**. Logger gap of the same length. gw1 same `boot_id` (gw-cc7b), back on NETPIE by itself, `queued_events = 0`, dropped 0. bed1 → gw1 over ESP-NOW kept working: seq 12281 → 12620, gw1 rx 9395 → 9734 (339 of 339); dup 0 → 19, late 33 → 186. cam1 back by itself at 22:05:52 (~30 s after Wi-Fi). Laptop programs reconnected by themselves. **No manual restart. Pass.** During the gap the activity stayed "desk" (camera offline). | same CSV |
| 6 Dec ≥ 11:14 | M6 note | same | same | Telegram bot log shows `Conflict: terminated by other getUpdates request`: a second bot copy with the same token runs on another computer. Alerts still go out from the main laptop; commands are unreliable until the other copy stops. | bot terminal |
| 7 Dec 04:03–04:16 | L1 try 3: camera labels lost + **short gw1 power loss (loose USB plug, accident)** | same | same | 04:03:49 `online.cam1 = false`: cam1 itself was fine (`/status` OK, uptime 6 h) but `yolo_bridge.py` on the laptop stopped publishing (process alive, no labels). 04:12:17 the PM touched the gw1 USB plug by accident with his hand; the plug was loose, so gw1 lost power for a moment -> new `boot_id` gw-a28b, back online by itself in < 1 min (same as F5), queued 0, no logger gap > 30 s. 04:15:36 `yolo_bridge.py` restarted by hand -> labels back. **The continuous part without manual help is 6 Dec 08:40:20 -> 7 Dec 04:03 (19 h 23 min).** Also: servo did not move since ~03:58 although gw1 logged `[Dial] -> study (135 deg)` -> hardware side, test after the run. | same CSV |
| 7 Dec 08:40 / 12:17 | L1 try 3 end | same | same | 24 h reached at 08:40:20. Logger stopped by hand at 12:17 (27.6 h, 21,785 rows; nothing new after 04:15: no gap, no reboot, all parts online). Metrics from the first 24.00 h: latency bed1 → NETPIE mean 3.89 s; PDR bed1 → gw1 100.00 %; uptime gw1 → NETPIE 98.12 %. Sleep detected 7 Dec 06:00 → 12:16. | `docs/metrics/results.md` |
| 7 Dec 12:50–13:45 | R2 / M2 servo: large move | same | test sketch, then gw1 + slow dial move (uncommitted) | The needle did not move at first: loose servo wire contact (pressed in). Then: 30° steps held OK, but a direct 150° jump (Other ↔ Sleep) reached the label and ran back to the end stop within 1 s, with PWM held or cut, pin floating or LOW. gw1 did not reset (serial log). Same move in 5° steps every 60 ms (about 80°/s): stays 8 s at Sleep, Other, Eat, Study, with PWM on and after PWM off. **Fix:** gw1 `dialStep()` moves the needle in `DIAL_STEP_DEG` 5 steps per io tick, PWM off 1 s after the last step, pin LOW after the cut, last angle kept in flash (Preferences) for the next boot. Cause = current peak of a fast large move on USB 5 V. 13:52–13:58 check with the real firmware: Other → Eat (cup) → back; the PM saw the needle move slowly to the right labels and stay. gw1 same `boot_id` (gw-49af) after the moves. **Pass.** | — |

## 7. Schedule (3–8 Dec)
| Day | Tests |
|---|---|
| Thu 3 Dec | Section 2 (R1–R8) on what works now. Start logger. Start **L1 24 h run** in the evening (bed1 + gw1 at least). |
| Fri 4 Dec | End L1 → M-a, M-d, M-e. F1–F8 (1–2 h). M-c, M-f, M-b. |
| Sat 5 Dec | L2 tester day 1 (+ section 3 cases during the day). Report sections from everyone. |
| Sun 6 Dec | L2 tester day 2 if possible. Results tables + graphs in `docs/metrics/`. |
| Mon 7 Dec | Backup demo video, re-run any failed case. |
| Tue 8 Dec | Final check of R8, tag `v1.0`, submit. |

If cam1 / YOLO is not ready, still run L1 with bed1 + gw1: uptime, PDR and bed1 latency need only these two boards.
