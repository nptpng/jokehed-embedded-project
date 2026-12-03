"""Log every gw1 update in the NETPIE Shadow to a CSV file (input for latency.py, pdr.py, uptime.py).

It reads the Shadow with the NETPIE REST API (read only), so gw1 keeps its own MQTT connection.
Credentials: NETPIE_CLIENT_ID and NETPIE_TOKEN of gw1 in the repo .env file (ask Phonlaphat).
Never push .env.

Run on the laptop (keep it on, sleep off), stop with Ctrl+C:
    python tools/metrics/netpie_logger.py                 # -> tools/metrics/logs/netpie_YYYYmmdd_HHMM.csv
    python tools/metrics/netpie_logger.py --interval 0.5 --out my.csv

The laptop clock must be correct (Windows: Settings > Time > Sync now), because some numbers
compare the laptop time with the board time.
"""
import argparse
import csv
import json
import os
import sys
import time
import urllib.error
import urllib.request
from datetime import datetime

from common import LOG_DIR, load_env

URL = "https://api.netpie.io/v2/device/shadow/data"

FIELDS = [
    "poll_ms",        # laptop time when the new data was seen (ms)
    "modified_ms",    # NETPIE server time of the last Shadow write, if the API gives it (ms)
    "gw_boot", "gw_seq", "gw_ts", "state_ts",
    "activity", "private",
    "bed1_seq", "bed1_rx", "bed1_dup", "bed1_late", "bed1_ts",
    "bed1_vib", "bed1_on_bed", "bed1_btn", "bed1_via",
    "online_bed1", "online_cam1", "online_laptop",
    "light", "dist_cm", "queued_events", "dropped_events",
]


def get_shadow(auth, timeout=5):
    req = urllib.request.Request(URL, headers={"Authorization": auth})
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return json.loads(r.read().decode("utf-8"))


def row_from(resp, poll_ms):
    d = resp.get("data") or {}
    b = d.get("bed1") or {}
    on = d.get("online") or {}
    mod = resp.get("modified") or resp.get("timestamp") or ""
    return {
        "poll_ms": poll_ms, "modified_ms": mod,
        "gw_boot": d.get("boot_id", ""), "gw_seq": d.get("seq", ""), "gw_ts": d.get("ts", ""),
        "state_ts": d.get("state_ts", ""), "activity": d.get("activity", ""), "private": d.get("private", ""),
        "bed1_seq": b.get("seq", ""), "bed1_rx": b.get("rx", ""), "bed1_dup": b.get("dup", ""),
        "bed1_late": b.get("late", ""), "bed1_ts": b.get("ts", ""), "bed1_vib": b.get("vib", ""),
        "bed1_on_bed": b.get("on_bed", ""), "bed1_btn": b.get("btn", ""), "bed1_via": b.get("via", ""),
        "online_bed1": on.get("bed1", ""), "online_cam1": on.get("cam1", ""), "online_laptop": on.get("laptop", ""),
        "light": d.get("light", ""), "dist_cm": d.get("dist_cm", ""),
        "queued_events": d.get("queued_events", ""), "dropped_events": d.get("dropped_events", ""),
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--interval", type=float, default=1.0, help="seconds between reads (default 1)")
    ap.add_argument("--out", help="CSV file (default: tools/metrics/logs/netpie_<time>.csv)")
    a = ap.parse_args()

    load_env()
    cid, tok = os.environ.get("NETPIE_CLIENT_ID"), os.environ.get("NETPIE_TOKEN")
    if not cid or not tok:
        sys.exit("Put NETPIE_CLIENT_ID and NETPIE_TOKEN (gw1) in the repo .env file first.")
    auth = f"Device {cid}:{tok}"

    out = a.out or LOG_DIR / f"netpie_{datetime.now():%Y%m%d_%H%M}.csv"
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    new = not os.path.exists(out)
    f = open(out, "a", newline="", encoding="utf-8")
    w = csv.DictWriter(f, fieldnames=FIELDS)
    if new:
        w.writeheader()
    print(f"[logger] writing {out} (Ctrl+C to stop)")

    last_key, rows, errors = None, 0, 0
    try:
        while True:
            t0 = time.time()
            try:
                resp = get_shadow(auth)
                poll_ms = int(time.time() * 1000)
                row = row_from(resp, poll_ms)
                key = (row["gw_boot"], row["gw_seq"])
                if key != last_key:          # only new gw1 messages
                    w.writerow(row)
                    f.flush()
                    rows += 1
                    last_key = key
                    if rows % 60 == 1:
                        print(f"[logger] {datetime.now():%H:%M:%S} rows={rows} gw_seq={row['gw_seq']} "
                              f"bed1_seq={row['bed1_seq']} act={row['activity']} errors={errors}")
            except (urllib.error.URLError, TimeoutError, OSError, ValueError) as e:
                errors += 1                  # internet down: keep going, uptime.py sees the gap
                if errors % 10 == 1:
                    print(f"[logger] {datetime.now():%H:%M:%S} read failed ({e}); retrying")
            time.sleep(max(0.0, a.interval - (time.time() - t0)))
    except KeyboardInterrupt:
        print(f"\n[logger] stopped. rows={rows} errors={errors} file={out}")
    finally:
        f.close()


if __name__ == "__main__":
    main()
