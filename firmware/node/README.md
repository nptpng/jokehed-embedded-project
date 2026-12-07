# firmware/node — bed1 (ESP32 at the bed)

**Owner: Mewatee** · Handoff: [`docs/handoff/01-mewatee-sensor-node.md`](../../docs/handoff/01-mewatee-sensor-node.md)
· Link to gw1: [`docs/node-rtos.md`](../../docs/node-rtos.md) and [`docs/message-format.md`](../../docs/message-format.md) section 3.1

bed1 reads KY-002 vibration (GPIO 4, ISR), KY-032 IR (GPIO 5, read each 20 ms), shower button (GPIO 21, ISR) and sends
one sample every 5 s (and at once on IR change / button) **straight to gw1 over ESP-NOW**, waits for gw1's ACK,
retries and keeps a backlog. With `BED1_USE_MQTT 0` bed1 never joins Wi-Fi, so nothing goes through the laptop.

```
firmware/node/
├── platformio.ini          src_dir = bed1   →  pio run -e bed1 -t upload
└── bed1/
    ├── bed1.ino            FreeRTOS tasks + ISRs + ESP-NOW (+ optional MQTT)  — opens in Arduino IDE too
    ├── config.example.h    template
    └── config.h            your real settings — NOT pushed
ir_test/ir_test.ino         KY-032 bench test only (detect % per second) — open as its own sketch
```

Arduino IDE: open `bed1/bed1.ino`, install **ArduinoJson 7** (and **MQTT by Joel Gaehwiler** only if `BED1_USE_MQTT 1`),
board "DOIT ESP32 DEVKIT V1".

`LINK_PMK` / `LINK_LMK` must match `firmware/gateway/src/config.h` (Phonlaphat).
Never push `config.h`.

Shower button wiring (GPIO 21 ↔ GND, diagonal legs on the breadboard): [`docs/bed1-shower-button-wiring.html`](../../docs/bed1-shower-button-wiring.html)
