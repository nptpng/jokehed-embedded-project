# Demo-day checklist (8 Dec 2026)

**Owner: Napatpong** · v1, 7 Dec 2026. Use this page on the day. It is for the main laptop (the PM's PC) and the phone hotspot `TestD`.
No board needs a reflash: all 3 boards, the PC and the phone work as one set.

Paths below start at the repo folder `D:\cedt-things\project-embed\jokehed-embedded-project`.

## 1. Bring
- [ ] PC + charger
- [ ] Phone with hotspot `TestD` + charger (enough mobile data: NETPIE and Telegram need internet)
- [ ] Clock box (gw1 + cam1 + servo + ultrasonic + LDR) and the bed1 box
- [ ] 3 USB cables + USB power (PC ports or a power bank; cam1 needs a port ≥ 1 A)
- [ ] Props: a book, a cup or bowl
- [ ] Spare jumper wires, tape
- [ ] Backup: demo video (on the PC and the phone), dashboard screenshots, `docs/metrics/results.md`

## 2. The night before
- [ ] Press in every wire. Tape the loose ones: **servo (3 wires + its plug)**, ultrasonic (4 wires), the **gw1 USB plug**.
- [ ] Do not turn the needle by hand (gw1 remembers the needle angle; a hand turn makes the next move start with a jump).
- [ ] Telegram: only **one** bot copy may run (the one on this PC). The other copy must be stopped.
- [ ] Record the backup video.
- [ ] Charge the phone and the power bank.
- [ ] One full dry run with sections 3–5.

## 3. Setup in the room (about 10 minutes, in this order)
1. **Phone:** hotspot `TestD` on, 2.4 GHz. Keep the phone on the table (it is the router).
2. **PC:** connect to `TestD`. Check that it is not on another Wi-Fi. The PC address must be `10.115.244.2`.
3. **PC programs** (PowerShell, one window each):
   ```powershell
   D:\cedt-things\project-embed\broker\start_broker.bat
   ```
   ```powershell
   cd D:\cedt-things\project-embed\jokehed-embedded-project
   ```
   ```powershell
   laptop\start_laptop.bat
   ```
   ```powershell
   python laptop\telegram_bot.py
   ```
   ```powershell
   python tools\cam_yolo_viewer.py --url http://10.115.244.50/capture --model yolov8s.pt --conf 0.35
   ```
   (`laptop\broker\start_broker.bat` in the repo is the same broker; it needs its own `passwd` file from `make_passwd.py`.)
4. **Boards:** plug in gw1, cam1, bed1. Wait 1 minute.
5. **Open:** NETPIE dashboard "gw1 dashboard" on the PC; Telegram on the phone.
6. **Place:** clock on the table, camera towards the chair at 60–80 cm, ultrasonic at chest height.
   bed1: hold the IR sensor near a surface (or a hand) to show "on bed".

## 4. Check before the teacher comes (2 minutes)
- [ ] Dashboard: gw1 online, light and distance values change.
- [ ] Viewer window: a `person` box on you.
- [ ] Telegram: `/status` or `/today` answers.
- [ ] Telegram bot: start `telegram_bot.py` **after** the hotspot is up at this place. If it ran while the laptop
      moved, stop it and start it again (7 Dec: the first alert after a move was lost with no error).
- [ ] Alerts: each alert type comes at most **once per 30 minutes**. To start the timers from zero before the demo,
      press **EN** on gw1 once and restart the bot.
- [ ] Needle: moves slowly to a new label once (for example cup → Eat) and stays there.
- [ ] Red LED off (on = gw1 offline or private mode).

## 5. Demo order (about 5 minutes)
An activity change needs 20–40 s (4 of the last 5 camera results must agree). Talk during the wait.

| Step | Do | Shows | Requirement |
|---|---|---|---|
| 1 | Hold a book in front of you | Viewer: person + book → activity reading → needle to Study | M4, M2 |
| 2 | Cup or bowl in view | eating → needle to Eat | M4 |
| 3 | Cover the LDR while "reading" | Light value drops on the dashboard; dark-reading alert in Telegram | M1, M5, M6 |
| 4 | Press the bed1 shower button | shower in < 5 s; path is ESP-NOW, no laptop in it | M3 |
| 5 | Touch D25 to GND, or send `/private` | Camera stops, red LED on, activity private | Privacy |
| 6 | Dashboard history | Raw values + events in the cloud; sleep from the 24 h run | M5 |
| 7 (optional) | Hotspot off 30 s, then on | Needle still works; data comes back alone | Robustness |

Do step 7 only if all other steps went well. If not, show the 28-minute recovery in `docs/metrics/results.md`.

## 6. Do not show live
- **Sleep:** needs 5–20 minutes with no motion. Show the dashboard history.
- **Cell phone:** YOLO detection is weak.
- **Privacy push button:** the part is faulty. Use the D25-to-GND touch (toggle) or `/private`.
- **"Outside the room":** not set up on the hotspot (`PHONE_IP` is empty).

## 7. If something fails
| Problem | Do |
|---|---|
| A part is offline on the dashboard | Check its USB plug, wait 1 minute. cam1 retries the Wi-Fi every 60 s by itself. |
| No camera labels (viewer OK, activity stays desk / unknown) | Close the minimized `yolo_bridge` window, run `laptop\start_laptop.bat` again. |
| Needle does not move, no sound | Servo wire loose: press in orange → D13, red → 5 V rail, brown → GND. |
| Needle does not move, clicking sound | Bad contact on the servo power. Move the wire a little, then tape it. |
| Telegram command gives no answer | A second bot copy is running somewhere. Stop it; restart `telegram_bot.py`. |
| gw1 shows `[alert] ... OK` but no Telegram message | Restart `telegram_bot.py` (dead connection after a network change). A second alert of the same type needs 30 min or a gw1 + bot restart. |
| "Dark" is wrong in the new room | Limit = `LDR_DARK_THRESHOLD` in gw1 `config.h` (needs a reflash; decide the day before). |
| Nothing works | Play the backup video; show the dashboard history and `docs/metrics/results.md`. |

## 8. After the demo
- [ ] Return the 4 borrowed sensors in working condition (#39 ultrasonic, #16 KY-018, #2 KY-002, #29 KY-032).
