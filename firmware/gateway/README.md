# firmware/gateway — gw1 (ESP32 in the clock)

| Part | Owner | Handoff |
|---|---|---|
| Everything except `rules.*` and `test/` | **Phonlaphat** | [`02-phonlaphat-gateway-cloud.md`](../../docs/handoff/02-phonlaphat-gateway-cloud.md) |
| `src/rules.h`, `src/rules.cpp`, `test/` | **Pornpipat** | [`04-pornpipat-architect.md`](../../docs/handoff/04-pornpipat-architect.md) |

gw1 reads KY-018 LDR (GPIO 34, ADC1) and ultrasonic (TRIG 5, ECHO 18 via 1 kΩ/2 kΩ divider), subscribes to
`daydial/node/bed1`, `daydial/node/cam1`, `daydial/pc/pc1`, `daydial/gw/cmd`, runs the rules + timer, moves the SG90 servo
(GPIO 13, own 5 V, stop PWM after 1 s), sends events to NETPIE over TLS, buffers them in LittleFS, and sends alerts
to `daydial/gw/alert`. Privacy button GPIO 25, RGB LED GPIO 26/27/14 (Pornpipat).

## Put here
```
firmware/gateway/
├── platformio.ini
├── src/main.cpp        sensors, servo, MQTT, NETPIE TLS, LittleFS buffer, OTA      (Phonlaphat)
├── src/rules.h/.cpp    activity rules + timer                                     (Pornpipat)
├── src/config.h        real secrets — NOT pushed
└── test/               PlatformIO native unit tests for the rules                  (Pornpipat)
```

## Push plan
| When | Who | Push |
|---|---|---|
| By Tue 17 Nov | Phonlaphat | First version that sends a test event to NETPIE |
| 17–19 Nov | Phonlaphat | Servo + LDR + ultrasonic |
| 17–24 Nov | Pornpipat | `rules.*` + `test/` |
| 19–24 Nov | Phonlaphat | Subscribe to `daydial/node/cam1` |
| 21–27 Nov | Phonlaphat | LittleFS buffer + TLS + reconnect (E4, E5) |

Never push `config.h` or a NETPIE token. Only the public CA certificate may be pushed.
