# firmware/cam — cam1 (ESP32-CAM in the clock)

**Owner: Mewatee** (Pornpipat's `laptop/yolo_bridge.py` reads the frames; Phonlaphat can help with the ESP32 side)
Handoff: [`docs/handoff/01-mewatee-sensor-node.md`](../../docs/handoff/01-mewatee-sensor-node.md)

ESP32-CAM AI-Thinker + OV2640, flashed with the ESP32-CAM-MB board. Start from the Espressif `CameraWebServer`
example (cite it). VGA 640×480, JPEG quality ~12, fixed IP, `GET /capture` returns one JPEG. Power: USB through the MB board, from a port or charger that gives ≥ 1 A (no adapter).

## Put here
```
firmware/cam/
├── platformio.ini
├── src/main.cpp
└── README.md           this file + how to flash with the MB board (hold IO0 / BOOT, then RESET)
```

## Push plan
| When | Push |
|---|---|
| 19–24 Nov | `/capture` endpoint, fixed IP, flash steps |
| 28 Nov – 4 Dec | Bug fixes + watchdog |

Frames go only to the laptop inside the room network. Never push test photos.
