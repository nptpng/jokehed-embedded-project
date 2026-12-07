# docs — plans, design, tests and results

Updated 8 Dec 2026. ✅ done · 🟡 has an old part · ➖ not made

| File / folder | Owner | What | Status |
|---|---|---|---|
| `test-plan.md` | Napatpong | 37 test cases (normal, edge, failure, metrics) with results + the full test log (section 6) | ✅ all cells filled 7 Dec |
| `metrics/results.md` | Napatpong | Latency, packet delivery rate and uptime of the 24 h run, with method and mean / min / max | ✅ |
| `evidence/problem-evidence.md` | Napatpong | Problem evidence: TikTok time, guess vs real (5 members, no names) + 6-question interview | ✅ |
| `node-rtos.md` | Mewatee | bed1 FreeRTOS tasks, priorities, queues and interrupts (E1, E2) | ✅ |
| `hardware-pins.md` | Napatpong | **Pin map of gw1 / bed1 / cam1** with electrical notes: read before you change firmware | ✅ |
| `demo-day.md` | Napatpong | Checklist and steps for the live demo, and what to do if a step fails | ✅ |
| `laptop-setup.md` | Napatpong | How to set up the test laptop (broker, YOLO, bot, logger) | ✅ |
| `data-flow.md` | Napatpong | Step-by-step data flow, topics, owners, failure cases | ✅ |
| `rules.md`, `activity-rules-table.md` | Pornpipat / Napatpong | How `rules.*` decides the activity; table of all rules | ✅ |
| `message-format.md` | Pornpipat | Topics + JSON v1.4; section 3.1 = bed1 → gw1 over ESP-NOW | ✅ (ESP-NOW is the main path since 19 Nov; see the note in section 3.1) |
| `architecture.md` | Pornpipat | Block diagram + explanation | ✅ diagram updated 8 Dec |
| `presentation-pornpipat.md` | Pornpipat | Presentation notes for the architect role | ✅ |
| `change-esp32-cam.md` | Napatpong | Why we changed from the proposal (no Pi, ESP32-CAM, sensors, roles) | ✅ history |
| `ta-answers.md` | Napatpong | Answers from the course Q&A | ✅ (the question "is cam1 a node?" got no answer) |
| `enclosure/` | Pornpipat / Napatpong | Clock box and bed1 box: design script, 9 STL files, print guide | ✅ printed 3 Dec |
| `pages/` | Napatpong | Sources of the plan and wiring pages | 🟡 the 2D wiring page and the schematic show the layout before 5 Dec; `hardware-pins.md` is correct |
| `handoff/`, `project-summary.md`, `parts-list.md` | Napatpong | Member handoffs, short Thai overview, parts list | 🟡 history from 16–19 Nov; the README of the repo has the final state |
| `feedback.md`, `field-test.md`, `demo-plan.md`, `metrics/accuracy.md` | — | Planned files | ➖ not made: no outside testers; the field test is in `test-plan.md` and `metrics/results.md`; the demo plan is `demo-day.md` |
