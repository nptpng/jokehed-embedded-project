# DayDial — System architecture

Owner: Pornpipat Onchum · v1.4 · 17 Nov 2026 · diagram updated 8 Dec 2026 (ESP-NOW is the main bed1 path; light sensor = LDR + 10 kΩ)
Message details (topics, JSON, rules): [`message-format.md`](message-format.md) · Step-by-step flow: [`data-flow.md`](data-flow.md) ·
Why we changed from the proposal: [`change-esp32-cam.md`](change-esp32-cam.md)

## Block diagram

```mermaid
flowchart LR
    subgraph bed["Bed"]
        bed1["bed1 · ESP32<br/>KY-002 vibration · KY-032 IR<br/>shower button"]
    end
    subgraph clock["Clock box on the desk"]
        cam1["cam1 · ESP32-CAM<br/>OV2640 camera"]
        gw1["gw1 · ESP32<br/>LDR + 10 kΩ · HC-SR04 ultrasonic<br/>rules + timer (C++)"]
        servo["SG90 servo dial<br/>6 groups"]
        ui["Privacy button · red LED"]
    end
    subgraph laptop["Laptop (room Wi-Fi, fixed IP)"]
        yolo["yolo_bridge.py<br/>YOLOv8s COCO, conf ≥ 0.35"]
        broker["MQTT broker :1883<br/>user/pass, QoS 1"]
        pc["pc_watcher.py<br/>app category + phone ping"]
        bot["telegram_bot.py"]
    end
    cloud["NETPIE2020<br/>Shadow + Feed"]
    dash["NETPIE dashboard"]
    phone["User's phone · Telegram"]

    bed1 -->|ESP-NOW · encrypted · ACK + retry · main path| gw1
    bed1 -.->|daydial/node/bed1 · only if BED1_USE_MQTT 1| broker
    cam1 -->|HTTP /capture JPEG, every 5 s, room only| yolo
    yolo -->|daydial/node/cam1 labels| broker
    pc -->|daydial/pc/pc1| broker
    bot -->|daydial/gw/cmd| broker
    broker --> gw1
    gw1 -->|daydial/gw/alert, daydial/gw/privacy| broker
    broker --> bot
    broker -->|daydial/gw/privacy: stop /capture| yolo
    bot --> phone
    gw1 --> servo
    ui --> gw1
    gw1 -->|MQTT over TLS: @shadow/data/update, @msg/daydial/event| cloud
    cloud --> dash
```

## Parts and owners

| Part | Hardware / program | Does | Owner |
|---|---|---|---|
| bed1 | ESP32 DevKit, KY-002 (GPIO 27), KY-032 (GPIO 26), shower button (GPIO 25) | Sends `vib`, `on_bed`, `btn` every 5 s and at once on a change. FreeRTOS + ISR, ring buffer, OTA | Mewatee |
| cam1 | ESP32-CAM AI-Thinker (OV2640), 5 V 2 A | Serves one VGA JPEG at `/capture`. Camera only, frames stay in the room network | Mewatee (+ Phonlaphat) |
| Laptop | MQTT broker (amqtt; Mosquitto also works), `yolo_bridge.py`, `pc_watcher.py`, `telegram_bot.py` | Broker; YOLO → labels (frame deleted at once); app category + outside status; Telegram | Phonlaphat / Pornpipat / Narawin |
| gw1 | ESP32 DevKit, light sensor (bare LDR + 10 kΩ on GPIO 35 since 6 Dec; was KY-018 on 34), HC-SR04 (TRIG 12, ECHO 14 via 1k/2k), SG90 (GPIO 13), privacy button (GPIO 25), red LED (GPIO 26) — see `hardware-pins.md` | Combines all inputs, runs `rules.*`, moves the dial, sends state/events to NETPIE, buffers in LittleFS, sends alerts | Phonlaphat (IO, cloud) · Pornpipat (rules, button, LED) |
| Cloud | NETPIE2020 Shadow + Feed, dashboard | Keeps raw data and events; shows today's 6-group totals, timeline, device status | Phonlaphat / Narawin |

Sensor types (M1): LDR, ultrasonic (gw1) · vibration, IR (bed1) · camera (cam1) = **exactly 5**.

## Where the decision is made

- **AI (M4):** YOLOv8s on the laptop turns a frame into labels (conf ≥ 0.35; gw1 uses the same limit, `LABEL_MIN_P` in its `config.h`). The ESP32 cannot run YOLO.
  6 Dec: changed from YOLOv8n / 0.5, because v8n often missed the book, keyboard and phone, and a book in front of the body put `person` under 0.5. The 4-of-5 anti-flicker stops single wrong labels.
- **Real-time decision:** `firmware/gateway/src/rules.*` on gw1 combines labels + bed1 + pc1 + its own LDR/ultrasonic,
  changes activity when 4 of the last 5 results agree, ignores activities < 1 min, and moves the servo at once
  (the needle moves in 5° steps, about 80°/s, and the PWM goes off 1 s after the last step; 7 Dec: a direct 150° jump made the SG90 lose its position). The laptop never moves the dial; it only sends labels and categories.
- **Timer:** gw1 closes one event per activity (`start`, `end`, `duration_s`), back-dates sleep, keeps today's totals.

## Failure behaviour

| Failure | What still works |
|---|---|
| Laptop off / asleep | No YOLO, broker, pc1 or bot. gw1 keeps the dial and timer: desk activities → other/unknown, bed rules keep running from bed1 over ESP-NOW, events go to NETPIE (or LittleFS) |
| Internet down | Dial and timer keep working. gw1 queues closed events in LittleFS. On reconnect: current Shadow first, then queued events oldest → newest with their original times (delete after PUBACK) |
| bed1 Wi-Fi down | bed1 keeps a ring buffer and replays by `seq`; gw1 de-duplicates by (`node_id`, `boot_id`, `seq`) |
| cam1 offline | Labels go stale after 15 s; gw1 uses ultrasonic + pc1 |
| Wi-Fi / hotspot down | gw1 keeps the dial, buffers events, reconnects by itself; bed1 keeps ESP-NOW. cam1 tries 20 s, then opens its setup AP "cam1-test"; with no client on the AP for 60 s (`AP_RETRY_MS`) it restarts and tries the hotspot again (added 6 Dec; before, it stayed in AP mode until a replug). Tested 6 Dec: hotspot off 90 s → all back without help |
| Privacy on | gw1 publishes `daydial/gw/privacy` (retained) → yolo_bridge stops calling `/capture`; labels ignored, time counted as other/private, LED amber. Private has the highest rule priority |

## Network

- Room Wi-Fi (2.4 GHz, fixed channel) or a phone hotspot on demo day. University Wi-Fi does not work with ESP32.
- Inside the room: MQTT 3.1.1, QoS 1, broker with username/password, no anonymous access.
  **6 Dec:** on the main laptop the broker is **amqtt** (a Python MQTT broker), because Windows Smart App Control blocks the
  unsigned `mosquitto.exe`. Same port 1883, same topics and login, so no board or script changed. Setup: `docs/laptop-setup.md`.
- gw1 keeps two MQTT clients: **one TLS** to NETPIE and **one plain** to the laptop broker in the room. Both use a 1024-byte buffer.
- NETPIE port: 8883 or 1884 — not locked until Phonlaphat's TLS test passes on the board.
- Reconnects never block the main loop: sensors, rules and the servo keep running while gw1 retries every 5 s.
- Camera frames never leave the room network and are never stored.
