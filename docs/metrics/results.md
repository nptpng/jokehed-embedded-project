# DayDial metric results

**24 h run (L1):** 6 Dec 2026 08:40:20 -> 7 Dec 08:40:18, PM's room, phone hotspot `TestD`, firmware = commit b3900fa / d451aec (gw1 + cam1 fixes of 6 Dec).
Logger: `tools/metrics/netpie_logger.py` (reads the gw1 Shadow from NETPIE about every 5 s, 19,180 rows). Raw CSV is not in the repo (it shows the tester's activities).

**What happened during the run (all in `docs/test-plan.md` section 6):**
- 6 Dec 21:37:03-22:05:19 (28.3 min): the phone that makes the hotspot was taken out of the room, so Wi-Fi and internet were off. This is the only gap. Everything came back by itself. bed1 -> gw1 (ESP-NOW) lost nothing in this time. The 27 down slots of gw1 -> NETPIE are all inside this gap; every other minute of the 24 h was up.
- 7 Dec 04:03-04:15: no camera labels (the YOLO program on the laptop stopped publishing; restarted by hand at 04:15:36). cam1 itself stayed online.
- 7 Dec 04:12:17: gw1 lost power for a moment (loose USB plug touched by accident) -> one reboot, back online by itself in < 1 min, no event lost.

### Latency (tools/metrics/logs/netpie_20261206_0840_24h.csv, all samples)

| Metric | n | mean | min | max | stdev | unit |
|---|---|---|---|---|---|---|
| bed1 sample -> NETPIE (end to end) | 16895 | 3.887 | 0.265 | 7.917 | 1.498 | s |
| gw1 publish -> NETPIE | 19180 | 0.702 | 0.072 | 1.638 | 0.297 | s |

Skipped 0 values outside -2 s .. 60 s (clock error or backlog). Resolution 1 s (board time is whole seconds).

### PDR bed1 -> gw1 (tools/metrics/logs/netpie_20261206_0840_24h.csv)

| Stretch | from | to | expected | received | PDR |
|---|---|---|---|---|---|
| 1 | 06 Dec 08:40 | 07 Dec 04:11 | 14079 | 14079 | 100.00 % |
| 2 | 07 Dec 04:12 | 07 Dec 08:40 | 3225 | 3225 | 100.00 % |
| **All** | | | **17304** | **17304** | **100.00 %** |

1-hour windows: n=23, mean 100.00 %, min 100.00 %, max 100.00 %

Received = unique samples counted by gw1 (ESP-NOW + MQTT, duplicates removed).

### Uptime (tools/metrics/logs/netpie_20261206_0840_24h.csv)

Run: 06 Dec 08:40:20 -> 07 Dec 08:40:18 (24.00 h, 1440 one-minute slots)

| Part | up slots | uptime |
|---|---|---|
| gw1 -> NETPIE | 1413 / 1440 | 98.12 % |
| bed1 online (seen by gw1) | 1413 / 1440 | 98.12 % |
| cam1 / YOLO online (seen by gw1) | 1401 / 1440 | 97.29 % |

State heartbeats seen: 1598 (expected about 1439 at 1 per minute).
gw1 reboots (new boot_id): 1 at 07 Dec 04:12:17

| Gap from | to | length |
|---|---|---|
| 06 Dec 21:37:03 | 06 Dec 22:05:19 | 28.3 min |

