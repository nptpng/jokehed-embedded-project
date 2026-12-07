# docs/metrics — test results

Updated 8 Dec 2026.

| File | Owner | What |
|---|---|---|
| `results.md` | Napatpong | Latency, packet delivery rate and uptime of the 24 h run (6 Dec 08:40 → 7 Dec 08:40), with the method, n, mean / min / max, and the events in the run |

Short results: latency bed1 → NETPIE mean 3.89 s (min 0.27, max 7.92, n = 16,895) · packet delivery bed1 → gw1 100.00 % (17,304 / 17,304) ·
uptime gw1 → NETPIE 98.12 % (1,413 / 1,440 minutes) · YOLOv8s 74.8 ms for one picture (n = 1,269).

- The scripts are in `tools/metrics/`. The raw log (`tools/metrics/logs/`) stays on the test laptop and is not in the repo.
- Not made: `accuracy.md` (rule output against the user's own notes). The accuracy of the AI was not measured.
