"""Uptime of gw1 (and bed1, cam1) over a long run (24 h test), from a netpie_logger.py CSV.

gw1 sends data to NETPIE every 5 s and a state heartbeat every 60 s.
A 1-minute slot is "up" if NETPIE got at least one new gw1 message in that minute.
    uptime = up slots / all slots in the run
bed1 / cam1 uptime = slots where gw1 says online.bed1 / online.cam1 = true.
Gaps longer than 150 s (2.5 heartbeats) and gw1 reboots (new boot_id) are listed.

    python tools/metrics/uptime.py logs/netpie_20261203_2000.csv
    python tools/metrics/uptime.py log.csv --hours 24 --md docs/metrics/results.md

Note: if the laptop logger itself stopped, that time also shows as a gap. Write it in the test log.
"""
import argparse
from datetime import datetime

from common import num, read_csv, write_md

SLOT = 60_000
GAP = 150_000


def t(ms):
    return datetime.fromtimestamp(ms / 1000).strftime("%d %b %H:%M:%S")


def truthy(x):
    return str(x).strip().lower() in ("true", "1")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv")
    ap.add_argument("--hours", type=float, help="use only the first N hours of the log")
    ap.add_argument("--md", help="append the result to this markdown file")
    a = ap.parse_args()

    rows = [r for r in read_csv(a.csv) if num(r["poll_ms"])]
    if len(rows) < 2:
        raise SystemExit("Not enough rows in the log.")
    t0 = num(rows[0]["poll_ms"])
    end = num(rows[-1]["poll_ms"])
    if a.hours:
        end = min(end, t0 + a.hours * 3600_000)
        rows = [r for r in rows if num(r["poll_ms"]) <= end]

    n_slots = int((end - t0) // SLOT) + 1
    gw_up, bed_up, cam_up = set(), set(), set()
    gaps, reboots, hb = [], [], set()
    prev = None
    for r in rows:
        ms = num(r["poll_ms"])
        k = int((ms - t0) // SLOT)
        gw_up.add(k)
        if truthy(r["online_bed1"]):
            bed_up.add(k)
        if truthy(r["online_cam1"]):
            cam_up.add(k)
        if r["state_ts"]:
            hb.add((r["gw_boot"], r["state_ts"]))
        if prev is not None:
            if ms - num(prev["poll_ms"]) > GAP:
                gaps.append((num(prev["poll_ms"]), ms))
            if r["gw_boot"] != prev["gw_boot"]:
                reboots.append(ms)
        prev = r

    hours = (end - t0) / 3600_000
    pct = lambda s: 100 * len(s) / n_slots
    lines = [
        f"### Uptime ({a.csv})",
        "",
        f"Run: {t(t0)} -> {t(end)} ({hours:.2f} h, {n_slots} one-minute slots)",
        "",
        "| Part | up slots | uptime |",
        "|---|---|---|",
        f"| gw1 -> NETPIE | {len(gw_up)} / {n_slots} | {pct(gw_up):.2f} % |",
        f"| bed1 online (seen by gw1) | {len(bed_up)} / {n_slots} | {pct(bed_up):.2f} % |",
        f"| cam1 / YOLO online (seen by gw1) | {len(cam_up)} / {n_slots} | {pct(cam_up):.2f} % |",
        "",
        f"State heartbeats seen: {len(hb)} (expected about {int(hours * 60)} at 1 per minute).",
        f"gw1 reboots (new boot_id): {len(reboots)}" + (" at " + ", ".join(t(x) for x in reboots) if reboots else ""),
    ]
    if gaps:
        lines += ["", "| Gap from | to | length |", "|---|---|---|"]
        lines += [f"| {t(x)} | {t(y)} | {(y - x) / 60000:.1f} min |" for x, y in gaps]
    else:
        lines.append("No gap longer than 150 s.")
    text = "\n".join(lines)
    print(text)
    write_md(a.md, text)


if __name__ == "__main__":
    main()
