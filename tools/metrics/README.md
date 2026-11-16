# tools/metrics — metric scripts

**Owner: Napatpong** · Push: 21–27 Nov

| Metric | Method |
|---|---|
| Latency bed1 → dashboard | Arrival time at a NETPIE subscriber − `ts` in the message (NTP time). ≥ 10 runs. |
| Latency camera → servo | Book in front of cam1, video at 60 fps, count frames until the dial moves. ≥ 10 runs. |
| Packet delivery rate bed1 → gw1 | Received `seq` ÷ expected `seq`, over 1 h and 24 h. |
| Uptime over 24 h | gw1 heartbeat every 60 s: seen ÷ expected. |

Report mean / min / max. Results go to `docs/metrics/`.
