# tools — helper scripts on the laptop

| File / folder | Owner | What it does | When |
|---|---|---|---|
| `pc_watcher.py` | **Pornpipat** | Active app → category (`game`, `video`, `class`, `work`, `social`, `other`) → `daydial/pc/pc1`. Also pings the phone's fixed IP for "outside the room". Never send or push window titles. | 21–23 Nov |
| `metrics/` | **Napatpong** | Scripts for latency (bed1 → dashboard, camera → servo), packet delivery rate (`seq`), uptime (gw1 heartbeat) | 21–27 Nov |
| `serial_view.py` | **Napatpong** | Shows the Serial log of a board without a reset (`python tools/serial_view.py COM6`). Do not use it on cam1. | 7 Dec |
| `ota_gw1.py` | **Napatpong** | OTA test of gw1 in one command: builds the firmware, then uploads it over Wi-Fi. The OTA password is read from the local `config.h` and is not printed. | 7 Dec |
| `cam_yolo_viewer.py` | team | Shows the cam1 picture with the YOLO boxes on the laptop (test tool; no picture is saved) | 4 Dec |

Results of the metric scripts go to `docs/metrics/`.
