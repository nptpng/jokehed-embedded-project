# TA answers

**Owner: Napatpong** · Updated 19 Nov 2026 · Source: course Q&A tab on MyCourseVille (13 questions, read 19 Nov)

## Our 3 questions

| # | Our question | Answer | Source | What we do |
|---|---|---|---|---|
| 1 | Does `cam1` (ESP32-CAM) count as a physical sensor node for Scalability 3 points (bed1 + cam1 = 2 physical nodes)? | **Not answered yet** | — | Ask the TA directly. Fallback: 1 real node + 2 simulated nodes = 2 points. |
| 2 | Is camera → laptop (YOLO) → gateway OK? | **Yes.** A camera counts for M1 when it is on our own node or gateway and our own code reads the images. A camera on a laptop does not count for M1, but it can still feed the AI (M4). | Q&A Q6 | cam1 is our own ESP32-CAM node and our firmware reads the OV2640, so it counts for M1. YOLO on the laptop is fine for M4. |
| 3 | Are our changes after the proposal OK (new sensor types, no Raspberry Pi, role swap)? | **Yes, no effect on the score.** Plans that change are normal. Update the BOM and write each change with its reason in the report. | Q&A Q8, Q11 (spec 4.4) | Report section "System design": a table of every change (proposal → now → reason). Source: `docs/change-esp32-cam.md`. |

## Other answers that affect DayDial

| Q&A | Rule | Effect on us |
|---|---|---|
| Q5 | A sensor on a dev kit counts as 1 type per sensing part, **only if the system really reads and uses it**. Buttons do not count. | The ESP32-CAM camera counts. **All 5 types must really work** → the broken KY-032 IR on bed1 must be fixed or replaced. |
| Q13 | 1 actuator in the whole project is enough, but it **must be commanded by the system** (data or an AI decision), and both boards must be one system. | The servo on gw1 is enough, but it must move from the rules' decision. Today gw1 sends only raw data. |
| Q7 | E5 needs encryption only gateway ↔ cloud. Encryption node ↔ gateway is optional but "interesting". | gw1 → NETPIE TLS covers E5. Our ESP-NOW link is also encrypted: move `LINK_PMK` / `LINK_LMK` out of the public code into `config.h` before we show it. |
| Q12 | An input read with an interrupt is evidence for E2. | KY-002 pulses (ISR on bed1) and the buttons are our E2 proof. |
| Q4 | E7 needs the AI on an MCU. A laptop or Pi does not count. | We did not choose E7. No change. |
| Q9 | A late proposal is a late milestone (−2). | Not us: our proposal was on time (30 Oct). |
| Q1, Q2, Q3, Q10 | Pi allowed · 24 h in room B depends on the system · liquids · vibration motor as actuator | Not relevant to DayDial. |

## Still to ask the TA
1. Question 1 above (cam1 as a physical node for Scalability).
2. Field testing level 3: do we need the 24 h run (level 2) first?
