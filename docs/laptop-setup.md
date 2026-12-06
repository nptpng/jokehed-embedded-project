# Main laptop setup (Napatpong's PC runs the tests)

> **What was really set up (6 Dec 2026) — read this first.** The steps below are the 4 Dec plan; some changed:
> - **Network:** phone hotspot `TestD` (2.4 GHz, ch 6), not the dorm Wi-Fi. PC fixed IP `10.115.244.2` (Private profile,
>   firewall TCP 1883 Private). cam1 fixed IP `10.115.244.50`. The dorm Wi-Fi profile is set to "connect manually", so the PC
>   does not jump to it when the hotspot is weak. The phone must stay in the room (it is the router).
> - **Broker:** **amqtt** (Python), not Mosquitto — Windows Smart App Control blocks the unsigned `mosquitto.exe`.
>   Folder `laptop/broker/` in the repo (the running copy on the PM's PC is `D:\cedt-things\project-embed\broker\`): `start_broker.bat`, `broker.yaml` (0.0.0.0:1883,
>   password file), `make_passwd.py`, `watch.py` (subscribes to `daydial/#`). Same port, topics and login as before.
> - **PlatformIO:** `pio.exe` is blocked too; run `%USERPROFILE%\.platformio\penv\Scripts\python.exe -m platformio ...`.
>   Platforms pinned in the repo: gw1 `espressif32@8.0.0`, cam1 `espressif32@6.9.0` (newer ones break the LDR / crash cam1).
> - **YOLO:** `YOLO_MODEL=yolov8s.pt`, `YOLO_CONF=0.35` in `laptop/.env`; gw1 `config.h` `LABEL_MIN_P 0.35` to match.
> - **Start order after a reboot:** 1 `start_broker.bat` · 2 `laptop\start_laptop.bat` (yolo_bridge + pc_watcher) ·
>   3 `python laptop\telegram_bot.py` · 4 `python tools\metrics\netpie_logger.py`.
> - **Power for long runs:** AC sleep = never, lid close on AC = do nothing (Silent + Balanced plans); Windows Update paused.
> - **Dashboard:** NETPIE project DayDial → Dashboard "gw1 dashboard": datasource alias `daydial-gw1` (gw1, Read Shadow +
>   Read Feed), then Import Narawin's `dashboard/netpie-dashboard-stud.json` with its `dashid` changed to the new dashboard's ID.

**Owner: Napatpong** · v1, 4 Dec 2026. This PC runs Mosquitto, `yolo_bridge.py`, `pc_watcher.py`, `telegram_bot.py`
and the metric logger. gw1, bed1 and cam1 connect to it over the room Wi-Fi.
Never push `.env`, `config.h`, the Mosquitto `passwd` file or logs with window titles.

Checked on this PC (4 Dec): Windows 11, Python 3.12, VS Code, Git, NVIDIA RTX 3050. Dorm Wi-Fi:
**2.4 GHz, channel 11**, PC IP `10.0.0.86`, router `10.0.0.1`. Missing: Mosquitto, PlatformIO, ultralytics,
python-telegram-bot, pyserial. Sleep on AC = **5 min** (must be "never").

## 1. Network (do this first)
| Step | How | Why |
|---|---|---|
| 1.1 All boards + PC + phone on the **same 2.4 GHz Wi-Fi** | ESP32 cannot use 5 GHz | |
| 1.2 Check the Wi-Fi lets devices talk to each other | After cam1 is on: open `http://<cam1-ip>/status` in a browser on the PC. If it does not open, the router blocks device-to-device traffic (common in dorms) → use a **phone hotspot (2.4 GHz)** or your own router for all devices | gw1 must reach Mosquitto on the PC |
| 1.3 Fixed IP for the PC | Best: DHCP reservation in the router. Else: Settings → Network → Wi-Fi → (network) → IP assignment → **Manual**, IP `10.0.0.86`, mask `255.255.255.0`, gateway + DNS `10.0.0.1` | gw1 `MQTT_HOST` = this IP. If the IP changes, gw1 cannot find the broker |
| 1.4 Network profile = **Private** | Settings → Network → Wi-Fi → (network) → Network profile type | The firewall rule below is for Private |
| 1.5 Open port 1883 | PowerShell **as admin**: `New-NetFirewallRule -DisplayName "Mosquitto 1883" -Direction Inbound -Protocol TCP -LocalPort 1883 -Action Allow -Profile Private` | Boards connect to Mosquitto |
| 1.6 Phone: fixed IP | Phone Wi-Fi settings → this network → **Private / random MAC address = off** (then the router keeps the same IP), or set a static IP. Write it in `PHONE_IP` | "Outside the room" ping |

## 2. Power (the 24 h run fails if the PC sleeps)
PowerShell (normal user is OK):
```
powercfg /change standby-timeout-ac 0
powercfg /change hibernate-timeout-ac 0
powercfg /setacvalueindex SCHEME_CURRENT SUB_BUTTONS LIDACTION 0
powercfg /setactive SCHEME_CURRENT
```
The commands: no sleep, no hibernate, and "close the lid = do nothing" on AC power. The screen may turn off. Keep the charger in.
Windows Update: Settings → Windows Update → **Pause updates 1 week** (no restart during tests).

## 3. Software
| Step | How |
|---|---|
| 3.1 Mosquitto | Download the Windows 64-bit installer from mosquitto.org/download. Install to `C:\Program Files\mosquitto` |
| 3.2 Broker password | PowerShell as admin: `cd "C:\Program Files\mosquitto"` then `.\mosquitto_passwd -c passwd daydial` (type a new password; send it to the team only in a private message) |
| 3.3 Broker config | Copy `laptop/mosquitto.conf` to `C:\Program Files\mosquitto\mosquitto.conf` and change the 3 Phonlaphat paths `D:\D_Downloads\App\Mosquitto\...` to `C:\Program Files\mosquitto\...` (passwd, mosquitto.log, data\). Make the `data` folder |
| 3.4 Run the broker | As admin: `net stop mosquitto` (the installer service uses its own config), then `.\mosquitto -c mosquitto.conf -v` in its own window. Or edit the service to use this config |
| 3.5 Python packages | `pip install -r laptop/requirements.txt -r laptop/requirements-bot.txt pyserial` (ultralytics also installs torch; first run downloads the model, `yolov8s.pt`) |
| 3.6 Optional, faster YOLO on the RTX 3050 | `pip install torch torchvision --index-url https://download.pytorch.org/whl/cu124 --force-reinstall`. CPU is also OK for 1 frame every 5 s |
| 3.7 Flash the boards | VS Code → Extensions → **PlatformIO IDE**. USB driver for the boards (CH340 or CP210x) if Device Manager shows an unknown device |

## 4. Secret files (get the values from the owners, never push)
| File | Values | From |
|---|---|---|
| `laptop/.env` | `MQTT_HOST=127.0.0.1`, `MQTT_USER=daydial`, `MQTT_PASSWORD`, `CAM_URL=http://<cam1-ip>/capture`, `PHONE_IP`, `TELEGRAM_TOKEN`, `TELEGRAM_CHAT_ID`, `NETPIE_BOT_CLIENT_ID`, `NETPIE_BOT_TOKEN`, `NETPIE_GW1_ALIAS` | you, Narawin (bot) |
| `.env` (repo root) | `NETPIE_CLIENT_ID`, `NETPIE_TOKEN` of gw1 (for `tools/metrics/netpie_logger.py`) | Phonlaphat |
| `firmware/gateway/src/config.h` | Wi-Fi SSID + password, **`MQTT_HOST` = this PC's IP**, `MQTT_USER/PASSWORD` = the new broker login, NETPIE ID/token/secret, `LINK_PMK/LMK` (new keys, not the example), `OTA_PASSWORD` | Phonlaphat → **reflash gw1** |
| `firmware/node/bed1/config.h` | Wi-Fi SSID (for the channel), same `LINK_PMK/LMK` as gw1 | Mewatee → reflash bed1 |
| `firmware/cam/include/config.h` | Wi-Fi SSID + password (`USE_FIXED_IP 1` with a free IP, or a DHCP reservation) | Mewatee / Pornpipat → reflash cam1 |

gw1 and bed1 must be **reflashed** when the broker moves to this PC, because `MQTT_HOST` and the broker login change.
For the 24 h run set `IR_DEBUG 0` (bed1) and `SENSOR_LOG 0` (gw1).

## 5. Start order (every test)
1. Mosquitto window running.
2. Check with a second window: `.\mosquitto_sub -h localhost -u daydial -P <password> -t "daydial/#" -v`
3. Power on gw1, bed1, cam1 (USB ≥ 1 A). You must see `daydial/gw/privacy` from gw1 in the window from step 2.
4. `laptop\start_laptop.bat` (yolo_bridge + pc_watcher), then `python laptop/telegram_bot.py`.
5. `python tools/metrics/netpie_logger.py` (leave it on for the whole test).
6. NETPIE Shadow / dashboard: `online.laptop`, `online.bed1`, `online.cam1` = true. Then start `docs/test-plan.md`.

## 6. Quick check list
- [ ] Same 2.4 GHz Wi-Fi, device-to-device traffic works (1.2)
- [ ] PC fixed IP + firewall 1883 + Private profile
- [ ] Sleep never, lid = do nothing, updates paused
- [ ] Mosquitto with password, runs with our config
- [ ] Python packages installed, `python laptop/yolo_bridge.py --image <photo>` prints labels
- [ ] gw1 + bed1 reflashed with this PC's IP and the new broker login
- [ ] `.env` files filled, not in `git status`
