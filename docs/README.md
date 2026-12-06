# docs — plans, design, tests and results

Updated 19 Nov. ✅ done · 🟡 needs a fix · ⏳ not started

| File / folder | Owner | What | When | Status |
|---|---|---|---|---|
| `handoff/` | Napatpong | One handoff per member + team README. **Read yours.** | 16 Nov (updated 19 Nov) | ✅ |
| `project-summary.md` | Napatpong | Short Thai overview of the project | 16 Nov (updated 19 Nov) | ✅ |
| `parts-list.md` | Napatpong | What to borrow and buy | 16 Nov | ✅ |
| `data-flow.md` | Napatpong | Step-by-step data flow, topics, owners, failure cases | 19 Nov (ESP-NOW) | ✅ |
| `change-esp32-cam.md` | Napatpong | Why we changed from the proposal (no Pi, ESP32-CAM, sensors, roles) — for the report | 16 Nov | ✅ |
| `hardware-pins.md` | Napatpong | **Pin map of gw1 / bed1 / cam1** with electrical notes — read before you write firmware | 5 Dec | ✅ |
| `ta-answers.md` | Napatpong | Answers from the course Q&A + what is still open | 19 Nov | ✅ |
| `message-format.md` | Pornpipat | Topics + JSON v1.4, section 3.1 = bed1 → gw1 over ESP-NOW | 17–18 Nov | 🟡 calls ESP-NOW a "backup"; the code now uses it as the **main** path (`BED1_USE_MQTT 0`) |
| `architecture.md` | Pornpipat | Block diagram + explanation | 17 Nov | 🟡 diagram shows bed1 → broker as main, ESP-NOW as backup; swap them |
| `rules.md` | Pornpipat | How `rules.*` decides the activity | 18 Nov | ✅ |
| `bed1-gw1-espnow.md` | Mewatee / Phonlaphat | ESP-NOW test guide (linked from bed1.ino and espnow_link.h) | 19 Nov | 🟡 **linked but never pushed** |
| `test-plan.md` | Napatpong | ≥ 12 cases: normal, edge, failure | 16–19 Nov | ✅ v1 (3 Dec): 37 cases + schedule 3–8 Dec |
| `node-rtos.md` | Mewatee | FreeRTOS task priority table + queue diagram | 21–25 Nov | ⏳ |
| `enclosure/` | Pornpipat | Clock box files (STL / photos) | 21–27 Nov | ⏳ |
| `evidence/` | Napatpong | Interview summary + Screen Time (private data removed) | 17 Nov | ⏳ |
| `metrics/` | Napatpong (+ Phonlaphat 24 h log, Pornpipat `accuracy.md`) | Result tables + graphs | 28 Nov – 4 Dec | ⏳ |
| `feedback.md` | Narawin | Tester answers (no real names) | 28 Nov – 4 Dec | ⏳ |
| `field-test.md` | Napatpong | 24 h run + real users | 28 Nov – 4 Dec | ⏳ |
| `demo-plan.md` | Pornpipat | Live demo plan | 5–8 Dec | ⏳ |

Report parts: each member writes their section and gives it to the PM by **Sat 5 Dec**.
