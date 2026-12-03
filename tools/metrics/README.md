# tools/metrics — metric scripts

**Owner: Napatpong** · Python 3.9+, standard library only (`serial_log.py` needs `pip install pyserial`).
Results go to `docs/metrics/` (use `--md docs/metrics/results.md` to add a table there).
Raw logs go to `tools/metrics/logs/` (in `.gitignore`: they can show a tester's activities).

## Scripts
| Script | Input | Gives |
|---|---|---|
| `netpie_logger.py` | NETPIE Shadow of gw1 (REST, read only) | CSV log of every gw1 update. Run it during every test. |
| `latency.py` | logger CSV | Latency bed1 sample → NETPIE (end to end) and gw1 → NETPIE: n / mean / min / max / stdev |
| `pdr.py` | logger CSV | Packet delivery rate bed1 → gw1 (unique samples received ÷ samples made), per stretch and per N-hour window |
| `uptime.py` | logger CSV | Uptime of gw1 → NETPIE, bed1 and cam1 in 1-minute slots, gaps > 150 s, gw1 reboots |
| `serial_log.py` | board USB port | Serial log with laptop time on each line |
| `bed1_serial.py` | bed1 Serial log | ESP-NOW ACK round-trip time (ms) and PDR = acked ÷ sent |
| `manual_stats.py` | CSV you fill in | mean / min / max of hand measurements (camera → servo from 60 fps video, alert time, YOLO time) |

## Setup (once)
1. Ask Phonlaphat for the gw1 NETPIE **Client ID** and **Token**. Put them in the repo `.env` file
   (copy `.env.example` → `.env`): `NETPIE_CLIENT_ID=...` and `NETPIE_TOKEN=...`. Never push `.env`.
2. Laptop clock: Windows Settings → Time & language → Date & time → **Sync now**. Turn sleep off.

## How to run a test
```
python tools/metrics/netpie_logger.py                     # leave it running for the whole test (Ctrl+C to stop)
python tools/metrics/serial_log.py COM5 --name bed1       # optional, second window, bed1 on USB
```
After the test:
```
python tools/metrics/latency.py tools/metrics/logs/netpie_<time>.csv --md docs/metrics/results.md
python tools/metrics/pdr.py     tools/metrics/logs/netpie_<time>.csv --window 1 --md docs/metrics/results.md
python tools/metrics/uptime.py  tools/metrics/logs/netpie_<time>.csv --hours 24 --md docs/metrics/results.md
python tools/metrics/bed1_serial.py tools/metrics/logs/bed1_<time>.log --md docs/metrics/results.md
python tools/metrics/manual_stats.py docs/metrics/manual.csv --md docs/metrics/results.md
```

## Metrics and method (for the report)
| Metric | Method | Repeats |
|---|---|---|
| Latency bed1 → dashboard | NETPIE arrival time (Shadow `modified`, else laptop read time) − `bed1.ts` (board time from NTP). Resolution 1 s. Includes the gw1 publish period (5 s). | every sample in the run (≥ 10); `--changes` for sensor changes only |
| Latency bed1 → gw1 radio | ESP-NOW ACK round-trip time printed by bed1 | every sample |
| Latency camera → servo | Book in front of cam1, 60 fps video, frames until the needle moves | ≥ 10 runs, `manual_stats.py` |
| PDR bed1 → gw1 | `bed1.rx` delta ÷ `bed1.seq` delta (gw1 Shadow), and acked ÷ sent (bed1 Serial) | 1 h windows + 24 h total |
| Uptime 24 h | 1-minute slots with ≥ 1 new gw1 message ÷ all slots | 24 h run |
| Extra: AI accuracy | Rule output vs tester notes in 15-minute slots (Pornpipat's table) | per tester |

Limits to write in the report: board time is whole seconds (±1 s per value); a stopped logger also shows as a gap;
`bed1.rx` counts samples from ESP-NOW and MQTT together (duplicates removed by gw1).
