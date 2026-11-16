# firmware/node — bed1 (ESP32 at the bed)

**Owner: Mewatee** · Handoff: [`docs/handoff/01-mewatee-sensor-node.md`](../../docs/handoff/01-mewatee-sensor-node.md)

PlatformIO project for `bed1`: KY-002 vibration switch (GPIO 27, ISR), KY-032 IR obstacle (GPIO 26),
shower button (GPIO 25). Sends `daydial/node/bed1` every 5 s (MQTT, QoS 1).

## Put here
```
firmware/node/
├── platformio.ini
├── src/main.cpp        FreeRTOS tasks + queues, ISRs, MQTT, ring buffer, OTA
└── src/config.h        your real secrets — NOT pushed (copy ../../config.example.h)
```

## Push plan
| When | Push |
|---|---|
| By Tue 17 Nov | First commit: this folder with `platformio.ini` (or a short note) |
| 16–18 Nov | Vibration, IR, button, MQTT |
| 21–25 Nov | FreeRTOS tasks + queues + ISRs (E1, E2) and `docs/node-rtos.md` |
| 24–27 Nov | Retry + ring buffer (E4), ArduinoOTA (E6) |
| 28 Nov – 4 Dec | Bug fixes + watchdog |

Never push `config.h` (Wi-Fi, broker and OTA passwords).
