# laptop — programs that run on the laptop

The laptop must stay on (no sleep) during tests and the demo. Secrets go in `.env` (copy `../.env.example`). Never push `.env`.

| File | Owner | What it does | When |
|---|---|---|---|
| `yolo_bridge.py` | **Pornpipat** | Every 5 s: read a frame from cam1 `/capture` → YOLOv8s (COCO, conf ≥ 0.35; `YOLO_MODEL` / `YOLO_CONF` in `laptop/.env`, 6 Dec — was v8n / 0.5) → publish labels to `daydial/node/cam1` (QoS 1) → delete the frame | 18–24 Nov |
| `requirements.txt` | **Pornpipat** | `ultralytics`, `paho-mqtt`, `opencv-python`, `requests`, `python-dotenv`, `python-telegram-bot` | 18–19 Nov |
| `telegram_bot.py` | **Narawin** | Reads `daydial/gw/alert` → Telegram; `/private` → `daydial/gw/cmd`; `/today` (Shadow `today_min`), `/week` (last 7 Thai days from the gw1 Feed `last_event` Datatags; needs `NETPIE_GW1_CLIENT_ID` in `.env`), `/gym /class` | 16–27 Nov |
| `broker/` | **Napatpong** | amqtt broker used on the main test laptop: `start_broker.bat`, `broker.yaml` (port 1883, login required), `make_passwd.py` (makes the ignored `passwd` file), `watch.py` (shows `daydial/#`). Needs `pip install amqtt` | 5 Dec |
| `mosquitto.conf` | **Phonlaphat** | Broker config (username/password on, anonymous off). No passwords in this file. On the main test laptop (6 Dec) the broker is **amqtt** instead (Smart App Control blocks `mosquitto.exe`): same port 1883, topics and login — see `docs/laptop-setup.md`. | by 17 Nov |

## Rules
- Frames stay in memory and are deleted at once. Never save or push frames or test photos with faces.
- The bot answers only the user's chat ID.
- Cite YOLOv8s (Ultralytics, pre-trained COCO) in the report.
