# DayDial — hardware pin map (for people and AI coding tools)

Last update: **6 Dec 2026** (gw1 rewire v2 + bare LDR on GPIO 35, bed1 new pins; all parts tested on the boards). Boards: **DOIT ESP32 DevKit V1, 30 pins** (gw1, bed1) and
**AI-Thinker ESP32-CAM** (cam1).

Read this file before you write or change firmware. The pins below are the **real wiring**.
If the code and this file do not agree, the wiring wins: change the code (or tell the PM).

Where the pins live in code:
- gw1: `firmware/gateway/src/main.cpp` (`#ifndef PIN_...` defaults) — a value in `firmware/gateway/src/config.h` overrides it.
- bed1: `firmware/node/bed1/bed1.ino` (`#ifndef PIN_...` defaults) — `config.h` can override.
- cam1: `firmware/cam/src/main.cpp` (`cam_init()`, standard AI-Thinker map).
- Template: `config.example.h` (repo root). `config.h` files hold secrets: **never commit them, never print their values.**

---

## 1. gw1 — gateway in the clock box

| GPIO | Part | Mode in code | Electrical notes | Logic |
|---|---|---|---|---|
| **35** | **Bare LDR** (photoresistor, 2 legs) + **10 kΩ** divider (replaced the KY-018 module on 6 Dec) | `INPUT`, `analogRead`, 12-bit (0–4095), 8-sample average | Divider: 3.3 V → LDR → **GPIO 35** → 10 kΩ → GND. ADC1 (works while Wi-Fi is on). Input-only pin. The 3.3 V comes **through a 1 kΩ resistor** ("Fix A"). **Moved from 34 to 35 on 6 Dec**: set `#define PIN_LDR 35` in `config.h` (the `main.cpp` default is still 34). | Dark = **low** value (`LDR_DARK_IS_HIGH 0`). Calibrated 6 Dec: room light on 2200–2300, dim 500–1000, light off 0–500 → **`LDR_DARK_THRESHOLD 800`** in `config.h` (default 1500 is too high). |
| 34 | *(nothing connected now)* | — | Old LDR pin. Free since 6 Dec. | — |
| **12** | HC-SR04 **TRIG** | `OUTPUT` | **Strapping pin (MTDI)**: nothing may pull it HIGH at boot, or flash voltage is wrong and the board does not boot. Keep it LOW at boot. | 10 µs HIGH pulse |
| **14** | HC-SR04 **ECHO** | `INPUT`, interrupt `CHANGE` (`onEchoEdge`) | Through a divider: 1 kΩ top, 2 kΩ bottom (built as 3 × 1 kΩ) → 5 V × 2/3 ≈ 3.3 V. **Never connect ECHO directly.** HC-SR04 VCC = 5 V. | Pulse width → cm (2–400). Echo > 400 cm or still HIGH at read time = **400 = nobody** (valid → `away`); no echo at all = 999 = fault (6 Dec) |
| **13** | SG90 servo signal | `ESP32Servo` (LEDC 50 Hz), `attach` only while moving. **Mounted reversed (6 Dec):** `DIAL_REVERSED 1` in gw1 config.h sends 180 − angle (sweep test: all 6 labels OK) | Servo power = **5 V from USB via VIN** (back + rail), common GND. No 470 µF yet (add only if gw1 resets when the servo moves). Tested 6 Dec: all 6 angles OK, no resets. | `SERVO_PWM_OFF_MS 1000`: PWM stops 1 s after a move (M7 safety). Angles: `GROUP_ANGLES` in `rules.cpp`. |
| **25** | Privacy push button (12 mm) | `INPUT_PULLUP`, debounce 3 × 60 ms | Other leg to GND. No external resistor. **6 Dec: the button part is faulty.** For now, touch the D25 wire to GND for ~0.5 s (same effect, safe), or use Telegram `/private`. A new button must use diagonal legs. | Pressed = **LOW**. Each press toggles private mode. |
| **26** | **Red** status LED (only LED) | `OUTPUT` | Anode on 26, cathode → 220 Ω (or 1 kΩ) → GND. | HIGH = on. `refreshLed()`: **red ON = offline or private**, OFF = NETPIE online. |
| 27 | *(nothing connected)* | `OUTPUT` (old `PIN_LED_G`) | Was the RGB green leg. Free since 5 Dec. | Code still writes it; harmless. |
| 33 | *(nothing connected)* | `OUTPUT` (old `PIN_LED_B`) | Was the RGB blue leg. Free since 5 Dec. | Code still writes it; harmless. |
| 2 | On-board blue LED | `OUTPUT` (`PIN_LINK_LED`) | On the DevKit itself. Strapping pin. | Blinks when a bed1 packet comes in over ESP-NOW. |

**Important for code:** there is **no green or blue LED** now. Do not show "online" with green; with the
red LED only, "online" = LED OFF. If you need more states, use blink patterns on GPIO 26.

### gw1 power
- USB 5 V → **VIN** → back **+** rail (5 V): HC-SR04 VCC, servo red. Back **−** rail = GND.
- **3V3** pin → 1 kΩ (Fix A) → front **+** rail (≈3.3 V) → LDR leg 1 on the top board.
- **No 5 V on the top board** (LDR + 10 kΩ, LED, button). GPIO pins are 3.3 V only.
- The 830 **rails are split in the middle**: 2 bridge jumpers on the back rails (+ 5 V and − GND) join the two halves.

### gw1 physical layout (5 Dec rewire v2)
- 830 breadboard inside the box: ESP32 + HC-SR04 wiring + echo divider + servo.
- Half breadboard (400) **on top of the box**: bare LDR + 10 kΩ, red LED + resistor, privacy button.
- 5 long wires (≥ 25 cm) go up through the old front LDR/LED holes: **GND, 3.3 V, D35 (was D34), D26, D25**.
  Seen in photos: yellow = LDR signal (now on D35), green = D25, grey = D26.
- Wiring guide page: "gw1 Rewire Bench v2" (source `docs/pages/wiring-3d-v2.html` in the project folder).

---

## 2. bed1 — sensor node on the bed

| GPIO | Part | Mode in code | Logic |
|---|---|---|---|
| **4** (D4) | KY-002 vibration switch | `INPUT_PULLUP`, interrupt `CHANGE` (`onVib`) | Counts edges per window → `vib` |
| **5** (D5) | KY-032 IR obstacle | `INPUT_PULLUP`, polled every 20 ms + filter (`IrFilter`) | OUT = **0 (LOW) = person** → `on_bed`. Strapping pin, but input use is OK. |
| **21** (D21) | Shower button (KY-004 module) | `INPUT_PULLUP`, interrupt `FALLING` (`onBtn`) | Pressed = LOW (`BTN_ACTIVE_LEVEL LOW`) → toggles `shower_on`. Tested 6 Dec: press → gw1 `shower` in < 1 s. |
| 2 | On-board LED | `OUTPUT` | Slow blink = looking for gw1 |

**bed1 pins changed on 5 Dec (Mewatee):** old pins were vibration 27, IR 26, button 25. The new pins are only in branch
`origin/Mewatee` (commit `677b05d`) until it is merged into `main`. **Build bed1 from that branch's `bed1.ino`**, or the
board reads the wrong pins.

bed1 sends to gw1 over **ESP-NOW** (encrypted, ACK + retry). See `docs/message-format.md` section 3.1.
Known risk: KY-032 is not reliable (M1 risk).

---

## 3. cam1 — ESP32-CAM in the clock box

- Only the OV2640 camera is used. Pins = **standard AI-Thinker map** in `cam_init()`
  (PWDN 32, XCLK 0, SDA 26, SCL 27, D7 35, D6 34, D5 39, D4 36, …). **Do not reuse these pins.**
- No other sensor or actuator on cam1. Power: USB through the ESP32-CAM-MB board (port ≥ 1 A).
- **Mounted upside down (6 Dec):** `CAM_VFLIP 1` + `CAM_HMIRROR 1` in cam1 `config.h` turn the picture 180° in the
  OV2640 itself (defaults 0 in `main.cpp`). The stream, `/capture` and YOLO all get the upright picture.
- Do not keep cam1's serial port open after a flash: the MB board's DTR/RTS can hold it in download mode
  (`waiting for download`). If it does not come back on Wi-Fi, unplug its USB for 3 s.
- HTTP: port 80 `/capture` (one JPEG), `/status`; port 81 `/stream`. The laptop (`yolo_bridge.py`) pulls a frame every 5 s.
- **Wi-Fi loss (6 Dec fix):** cam1 tries the hotspot for 20 s, then opens its setup AP "cam1-test". If nobody joins that AP
  for 60 s (`AP_RETRY_MS`), it restarts and tries the hotspot again. So after a hotspot drop it comes back by itself.
- Viewer (`tools/cam_yolo_viewer.py`): give `--url http://<cam1-ip>/capture`. A bare URL can fall back to the `:81` stream,
  which keeps cam1 busy. Close the viewer during long runs.

---

## 4. ESP32 rules to remember when you add or move a pin

- **Analog input: use ADC1 only (GPIO 32–39).** ADC2 pins (0, 2, 4, 12–15, 25–27) cannot `analogRead` while Wi-Fi is on.
- GPIO **34, 35, 36 (VP), 39 (VN)** are input-only and have no internal pull-up.
- GPIO **6–11** are the flash: never use.
- Strapping pins **0, 2, 5, 12, 15**: their level at boot matters. Do not pull 12 HIGH, do not hold 0 LOW.
- All GPIO are **3.3 V**. A 5 V signal (HC-SR04 ECHO) needs a divider.
- Free pins on gw1 now: 4, 5, 16, 17, 18, 19, 21, 22, 23, 27, 32, 33, 34, 36, 39.

**Build platform (6 Dec):** gw1 = `espressif32@8.0.0` (Arduino core 3.x; 9.0.0 reads the LDR as 0), pinned in
`firmware/gateway/platformio.ini`. cam1 = `espressif32@6.9.0` (newer versions crash-loop at boot), pinned in `firmware/cam/platformio.ini`.
bed1 was built with 8.0.0 too, but `firmware/node/platformio.ini` is not pinned yet. In Arduino IDE use the same core versions.

## 5. Pin history (why old docs show other numbers)

| Date | Change |
|---|---|
| ≤ 18 Nov | Docs: TRIG 5, ECHO 18, RGB LED 26/27/14 |
| 19 Nov | Real `main.cpp`: TRIG **12**, ECHO **14**, LED blue **33** (14 is ECHO) |
| 25 Nov | Light sensor = 3-pin KY-018 again, S → 34 |
| 5 Dec | Rewire v2: **red LED only on 26** (27/33 free), LDR + LED + button moved to a half breadboard on top of the box, Fix A 1 kΩ for the 3.3 V rail |
| 5 Dec | bed1 (Mewatee): vibration 27 → **4**, IR 26 → **5**, shower button 25 → **21** (KY-004) |
| 6 Dec | Light sensor: **bare LDR + 10 kΩ** instead of the KY-018 module. 830 rails split → 2 bridge jumpers |
| 6 Dec | LDR signal moved **34 → 35** (`PIN_LDR 35` in config.h), `LDR_DARK_THRESHOLD 800`. Servo signal wire added on D13. gw1 privacy button part faulty. Servo turns the other way to the dial labels → `DIAL_REVERSED 1` (code: 180 − angle), needle reset at 90° = dial middle |
