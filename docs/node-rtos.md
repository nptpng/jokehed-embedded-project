# bed1 node: FreeRTOS tasks, queues and interrupts (E1, E2)

**Owner: Mewatee** · Code: `firmware/node/bed1/bed1.ino` · Board: DOIT ESP32 DevKit V1

bed1 reads the bed sensors and sends one JSON sample to the gateway `gw1` over ESP-NOW.
The Arduino `loop()` is not used (`loop()` deletes itself). All work is done by FreeRTOS tasks.

## 1. Tasks

| Task | Priority | Core | Stack | Blocks on | Job |
|---|---|---|---|---|---|
| `buttonTask` | 3 (highest) | 1 | 3072 | `btnQ` (waits with no timeout) | Debounce the shower button (50 ms), toggle `showerOn`, notify `sensorTask` |
| `sensorTask` | 2 | 1 | 4096 | task notification, timeout ≤ 20 ms | Read the KY-032 IR each 20 ms, filter it, build a sample each 5 s or on an event, put it in `linkQ` |
| `linkTask` | 2 | 0 | 6144 | `vTaskDelay` 10 ms | ESP-NOW: find gw1, send samples, wait for the ACK, retry, keep the backlog |
| `mqttTask` | 1 | 0 | 6144 | `mqttQ` | Only if `BED1_USE_MQTT 1` (debug copy to MQTT). **Off by default.** |

In the default build, **3 tasks run**: button, sensor and link.

### Why these priorities

- **Button = 3.** A button press is a user action. It is rare and very short, so it must not wait. The task sleeps on the queue almost all the time, so the high priority costs no CPU.
- **Sensor = 2.** It must read the IR sensor on time (each 20 ms), but 20 ms late is not a problem.
- **Link = 2, on the other core.** Radio work can take longer (send, wait for the ACK). It runs on core 0, where the Wi-Fi / ESP-NOW stack runs, so it cannot delay the sensor readings on core 1.
- **MQTT = 1.** It is only a debug copy. It must never delay the real path.

## 2. Queues and notifications

```
KY-002 pin ──ISR onVib──► vibPulses (counter, critical section)
                                         │ read + clear each sample
button pin ──ISR onBtn──► btnQ ──► buttonTask ──notify NOTIFY_BTN──► sensorTask
                                                                         │ Sample (JSON)
KY-032 pin ── polled each 20 ms by sensorTask ──────────────────────────►┤
                                                                         ▼
                                                                       linkQ ──► linkTask ──ESP-NOW──► gw1
ESP-NOW receive callback ──► rxQ ──► linkTask  ("here" and ACK packets from gw1)
```

| Queue | Length × item | From → to | What is in it |
|---|---|---|---|
| `btnQ` | 8 × `uint32_t` | ISR `onBtn` → `buttonTask` | Tick count of the press |
| `linkQ` | 8 × `Sample` (seq, len, JSON ≤ 232 B) | `sensorTask` → `linkTask` | One sample to send |
| `rxQ` | 8 × `RxPkt` (MAC, len, data ≤ 250 B) | ESP-NOW receive callback → `linkTask` | "here" and ACK packets |
| `mqttQ` | 8 × `Sample` | `sensorTask` → `mqttTask` | Only with `BED1_USE_MQTT 1` |

- **Task notification `NOTIFY_BTN`** (`buttonTask` → `sensorTask`): wakes the sensor task at once, so a button press sends a sample immediately and does not wait for the 5 s period.
- **Shared counter `vibPulses`**: written by the ISR, read and cleared by `sensorTask`. Both sides use a critical section (`portENTER_CRITICAL` with `vibMux`), so no pulse is lost or counted twice.
- No task sends with a wait: `xQueueSend(..., 0)`. If `linkQ` is full, the sample is dropped and `[LINK] queue เต็ม` is printed. The sensor task never stops because of the radio.

## 3. Interrupts (E2)

| ISR | Pin | Trigger | What it does (and nothing more) |
|---|---|---|---|
| `onVib` | GPIO 4 (KY-002) | `CHANGE` | Ignores pulses closer than 5 ms, then adds 1 to `vibPulses` |
| `onBtn` | GPIO 21 (shower button) | `FALLING` (press = LOW) | Sends the tick count to `btnQ` with `xQueueSendFromISR`, then `portYIELD_FROM_ISR` if a task woke up |

Rules that the code follows:
- Both ISRs have `IRAM_ATTR` (the code stays in RAM).
- No `Serial.print`, no `delay`, no JSON and no radio call in an ISR.
- The debounce is in `buttonTask`, not in the ISR: wait 50 ms, empty the queue, read the pin again. A held button counts one time.

**KY-032 IR is not on an interrupt, and this is deliberate.** Its output flickers when a person lies on the bed, so one edge has no meaning. `sensorTask` reads it each 20 ms and uses a "fast on, slow off" filter (`IrFilter`): one detection sets `on_bed = 1`; `on_bed` goes back to 0 only after 3 s with no detection (`IR_OFF_MS`). The task sleeps between readings (`xTaskNotifyWait` with a timeout), so this is not busy polling.

## 4. When is a sample sent

`sensorTask` builds a sample when one of these is true:
1. 5 s passed (`SAMPLE_PERIOD_MS`),
2. `on_bed` changed,
3. the button was pressed.

Each sample has `node_id`, `boot_id`, `seq`, `ts`, `vib`, `vib_window_s`, `on_bed`, `btn` and `shower_on` (format: `docs/message-format.md`, section 3.1).

## 5. Reliable link in `linkTask` (E4, short)

- Stop-and-wait: send one sample, wait for the ACK from gw1 (500 ms), then send the next.
- No ACK → one retry. The sample stays in a ring backlog of 32 samples (about 2.7 min).
- 3 missed ACKs in a row → search for gw1 again (broadcast "hello"); the samples stay in the backlog.
- New samples are sent first; old backlog samples are sent when the link is good again.
- The ACK also carries the gateway time, so bed1 has the correct time without Wi-Fi.

## 6. How to see it work

Open the Serial Monitor at 115200 baud:

| Action | Line in the log | Shows |
|---|---|---|
| Wait | `[SENSE] seq=… on_bed=… vib=…` each 5 s, then `[TX -> gw1]` and `[ACK <- gw1] … rtt=… ms` | sensor → queue → link → ACK |
| Shake the KY-002 | `[VIB] … pulses=…` goes up | ISR `onVib` |
| Press the shower button | `[BTN] … shower ON`, then `[SENSE] … (ปุ่ม)` at once | ISR → queue → task → notification |
| Lie on the bed | `[IR CHANGE] raw=… → on_bed=1`, then `[SENSE] … (IR เปลี่ยน)` | IR filter |
| Turn gw1 off | `[LINK] ไม่มี ACK`, then `[GW NO ACK]`; `backlog=` goes up in `[STAT]` | retry and backlog |

## 7. Limits

- The backlog is in RAM only: samples in it are lost if bed1 loses power.
- If gw1 is off for more than about 2.7 min, the oldest samples are replaced (`lost=` in the `[STAT]` line).
- bed1 has no OTA update; OTA is on gw1.
