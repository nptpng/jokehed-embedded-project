# DayDial clock box — 3D print guide (Bambu Lab A1)

Files: `stl/` (10 parts: 0 = optional test piece, 1–9 = the parts that were printed on 3 Dec) · source: `daydial_box.py` (every size is a parameter at the top of the file).
Printer: Bambu Lab A1, 0.4 mm nozzle, bed 256 × 256 mm. Filament: PLA (for example Bambu PLA Basic).

## 1. Parts to print

| # | File | What it is | Size (mm) | Time* | Supports |
|---|---|---|---|---|---|
| 0 | `0_test-fit.stl` | **Print this first.** Small plate with the same holes as the front panel | 130 × 60 × 10 | ~30 min | no |
| 1 | `1_box-body.stl` | Box body: front panel + 4 walls, open at the back | 180 × 160 × 90 | ~4.5–6 h | no |
| 2 | `2_back-lid.stl` | Back lid: plugs into the open back, vents + USB cable notch | 180 × 160 × 7.6 | ~1–1.5 h | no |
| 3 | `3_dial.stl` | Half-round dial face, 6 groups (grooves + dots) | 104 × 52 × 1.6 | ~20 min | no |
| 4 | `4_needle.stl` | Needle, glue it on the servo horn | 53 × 9 × 1.6 | ~5 min | no |
| 5 | `5_lens-plug.stl` | Lens cover: push it into the camera hole for privacy | 23 × 18 × 4 | ~5 min | no |
| 6 | `6_bed1-box.stl` | **bed1** box: holds the 830 breadboard + ESP32. USB slot (left end), sensor-wire slot (right end) | 174 × 64 × 44 | ~3–4 h | no |
| 7 | `7_bed1-lid.stl` | **bed1** lid: shower button hole (Ø 12.5) + vents | 174 × 64 × 7 | ~1 h | no |
| 8 | `8_ky032-holder.stl` | Holder for KY-032 on the bed rail (zip tie or double-sided tape) | 52 × 21 × 6 | ~15 min | no |
| 9 | `9_ky002-holder.stl` | Holder for KY-002 on the headboard (zip tie or double-sided tape) | 23 × 22 × 6 | ~10 min | no |

Clock = parts 1–5. bed1 = parts 6–9. Total PLA about 300–400 g (Bambu Studio shows the real number).
Suggested plates: plate A = part 1 alone · plate B = parts 2 + 3 + 4 + 5 · plate C = parts 6 + 7 · plate D = parts 0 + 8 + 9.

\* The times are estimates. Bambu Studio shows the real time after **Slice**.
The files are already turned to the correct print direction. The box body prints with the front face on the bed.

## 2. Front panel layout (looking at the front, from the bottom-left corner)

| Hole | Position x, z | Size | For |
|---|---|---|---|
| Camera | 90, 150 | Ø 12.4 | ESP32-CAM lens (cam1) |
| LDR | 40, 150 | Ø 5.8 | KY-018 LDR head |
| LED | 140, 150 | Ø 5.4 | 5 mm RGB LED (glue) |
| Servo window | shaft centre 90, 90 | 12.8 × 23.2 | SG90 body, shaft near the top end |
| HC-SR04 | 77, 38 and 103, 38 | Ø 17.6 | 2 transducers (pitch 26) |
| Button | 150, 38 | Ø 13.0 | 12 mm privacy button |

The dial centre is the servo shaft (90, 90). The dial covers z 90 to 142.
30 Nov lighter version: box 180 × 160 × 90, walls 1.6 mm, front panel 2.0 mm (about 27% less plastic).

## 3. What file does the printer need?

1. **STL** (these files) = the shape only. The printer cannot read STL directly.
2. Open the STL in **Bambu Studio** (free: bambulab.com → Download → Bambu Studio). It "slices" the shape into layers.
3. Bambu Studio makes a **.gcode.3mf** file. The A1 prints this file. You send it over Wi-Fi or on a microSD card.

### Steps in Bambu Studio
1. First start: select the printer **Bambu Lab A1**, nozzle **0.4 mm**. Sign in with your Bambu account and bind the printer (Wi-Fi), or skip and use the microSD card.
2. **File → Import → Import 3MF/STL** → select one or more files from `stl/`. Do not rotate them.
3. Left panel: filament **Bambu PLA Basic** (or Generic PLA), plate **Textured PEI**, process **0.20mm Standard @BBL A1**.
4. Settings for the box body and the lid: **Strength → Wall loops = 4**, **Sparse infill = 15%**. Leave the other settings at the default.
5. Click **Slice plate**. Check the time and the grams.
6. Click **Print plate** to send over Wi-Fi, or **Export plate sliced file** (.gcode.3mf) → copy it to the microSD → put the card in the A1 → select the file on the screen.
7. Put the small parts (test-fit, dial, needle, lens plug) on one plate. Print the box body alone.

## 4. Test-fit piece (optional)

29 Nov: the team prints everything in one go, without the test piece. So the holes and gaps have extra clearance
(about +0.3 to +0.6 mm) and every front-panel part is fixed with hot glue. The test piece is still in `stl/` if there is time.

Print `0_test-fit.stl` and try each part:
- The SG90 slides into the window between the 2 ribs, and the shaft end is near the top of the window.
- The HC-SR04 transducers go into the 2 large holes. The LED, the LDR head and the button fit.
- The lens plug fits the camera hole.

If something does not fit, measure your part with a ruler or caliper and tell me the number (or change it in `PARAMETERS` and run `python daydial_box.py` again). Then print the box body.

## 5. Assembly

1. Stick the 830 breadboard to the bottom wall inside the box (its own tape), at the back half.
2. Front panel parts, from the inside: SG90 into the window (shaft toward the front, between the ribs) → hot glue. HC-SR04, KY-018, LED and button: push into their holes, then hot glue or double-sided tape. Connect them to the breadboard with **male–female jumper wires**.
3. ESP32-CAM: tape the camera module behind the Ø 12 hole, lens in the centre.
4. Glue the dial on the front, around the servo top. Push the servo horn onto the shaft and glue the needle on the horn.
5. Turn the servo with the code to 15° and 165°. If the needle goes the wrong way, set `#define DIAL_REVERSED 1` in gw1 `config.h` (the code then sends 180 − angle; done on the real clock 6 Dec). Set the needle with the servo held at 90° so it points at the dial middle.
6. Run the USB cables (gw1 and cam1) through the notch in the lid. Push the lid in. If it is loose, use a small piece of tape.

### bed1
1. Stick the 830 breadboard on the floor of the bed1 box. The ESP32 USB end goes to the left (USB slot).
2. Shower button: push it into the lid hole from below and hot glue it. Connect it to the breadboard with 2 male–female wires (GPIO 25 + GND).
3. Push the KY-032 and KY-002 boards into their holders (a little hot glue). Fix the KY-032 holder on the bed rail and the
   KY-002 holder on the headboard with a zip tie or double-sided tape. Run long jumper wires through the right-end slot.
4. Power: USB cable through the left slot to a power bank or a USB 5V wall plug (≥ 1 A).
5. Put the lid on (the lip goes into the box).

Dial labels (left to right, 30° each): Sleep · Study · Fun · Eat · Out · Other. Write them or use colour stickers
(same colours as the dashboard: #3F4FA8, #178270, #E07B24, #E5BE3A, #6FA8D6, #9AA3AD).

## 6. Sizes used (check against your parts)

| Part | Size used |
|---|---|
| SG90 servo body | 22.2–22.8 × 11.8 mm (window 23.2 × 12.8), shaft about 6 mm from one end |
| HC-SR04 | transducers Ø 16, centre pitch 26 mm |
| KY-018 LDR | Ø 5 mm |
| LED | 5 mm |
| Button | 12 mm |
| Breadboard | 830 holes, 165 × 55 mm (inside of the box: 176.8 × 156.8 × 88 mm) |
| ESP32-CAM + MB | 27 × 40.5 mm |
| bed1 box inside | 170 × 60 × 42 mm (breadboard 165 × 55 + ESP32 on top) |
| KY-032 board | 48 × 14 mm (channel 48 × 14.6) |
| KY-002 board | 19 × 15 mm (channel 19 × 15.6) |
