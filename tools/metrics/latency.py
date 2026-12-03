"""Latency bed1 sensor -> NETPIE cloud (= what the dashboard reads), from a netpie_logger.py CSV.

latency = cloud arrival time - bed1 sample time (bed1.ts, set from gw1/NTP time).
cloud arrival = NETPIE "modified" time if the API gives it, else the laptop read time.

Resolution: bed1.ts is in whole seconds, so one value is +/- 1 s. Use many samples (>= 10)
and report the mean. For a millisecond number of the radio link, use bed1_serial.py (ESP-NOW ACK RTT).

    python tools/metrics/latency.py logs/netpie_20261203_2000.csv
    python tools/metrics/latency.py log.csv --changes          # only samples where a sensor value changed
    python tools/metrics/latency.py log.csv --md docs/metrics/results.md
"""
import argparse

from common import MD_HEAD, md_row, num, read_csv, summary, write_md


def arrival_s(r):
    m = num(r.get("modified_ms"))
    return (m if m and m > 1e12 else num(r["poll_ms"])) / 1000.0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv")
    ap.add_argument("--changes", action="store_true", help="only samples where vib / on_bed / btn changed")
    ap.add_argument("--max", type=float, default=60, help="ignore values above this (s); old backlog (default 60)")
    ap.add_argument("--md", help="append the result table to this markdown file")
    a = ap.parse_args()

    rows = read_csv(a.csv)
    seen, prev, bed, gw, skipped = set(), None, [], [], 0
    for r in rows:
        ts, seq = num(r["bed1_ts"]), r["bed1_seq"]
        sig = (r["bed1_vib"], r["bed1_on_bed"], r["bed1_btn"])
        changed = prev is not None and sig != prev
        prev = sig
        g = num(r["gw_ts"])
        if g and g > 1e9:
            gw.append(arrival_s(r) - g)
        if not ts or ts < 1e9 or not seq:
            continue
        key = (r["gw_boot"], seq, r["bed1_ts"])
        if key in seen:                       # same bed1 sample seen again in a later gw1 update
            continue
        seen.add(key)
        if a.changes and not changed:
            continue
        lat = arrival_s(r) - ts
        if lat < -2 or lat > a.max:           # clock error or replayed backlog
            skipped += 1
            continue
        bed.append(lat)

    sb, sg = summary(bed), summary(gw)
    mode = "sensor changes only" if a.changes else "all samples"
    text = (f"### Latency ({a.csv}, {mode})\n\n{MD_HEAD}\n"
            f"{md_row('bed1 sample -> NETPIE (end to end)', sb, 's')}\n"
            f"{md_row('gw1 publish -> NETPIE', sg, 's')}\n\n"
            f"Skipped {skipped} values outside -2 s .. {a.max:g} s (clock error or backlog). "
            f"Resolution 1 s (board time is whole seconds).")
    print(text)
    write_md(a.md, text)


if __name__ == "__main__":
    main()
