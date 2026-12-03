"""Packet delivery rate (PDR) bed1 -> gw1, from a netpie_logger.py CSV.

bed1 numbers every sample (seq +1, one sample every 5 s). gw1 counts the unique samples it receives (bed1.rx).
In one stretch with no reboot:  PDR = (rx_end - rx_start) / (seq_end - seq_start).
A reboot of gw1 (new boot_id) or of bed1 (seq goes back) starts a new stretch.

    python tools/metrics/pdr.py logs/netpie_20261203_2000.csv
    python tools/metrics/pdr.py log.csv --window 1          # also PDR for each 1-hour window
    python tools/metrics/pdr.py log.csv --md docs/metrics/results.md
"""
import argparse
from datetime import datetime

from common import num, read_csv, write_md


def stretches(rows):
    """Split rows into lists with the same gw1 boot and a bed1 seq that does not go back."""
    out, cur, last = [], [], None
    for r in rows:
        seq, rx = num(r["bed1_seq"]), num(r["bed1_rx"])
        if seq is None or rx is None:
            continue
        if cur and (r["gw_boot"] != last["gw_boot"] or seq < num(last["bed1_seq"]) or rx < num(last["bed1_rx"])):
            out.append(cur)
            cur = []
        cur.append(r)
        last = r
    if cur:
        out.append(cur)
    return out


def pdr_of(rows):
    exp = num(rows[-1]["bed1_seq"]) - num(rows[0]["bed1_seq"])
    rec = num(rows[-1]["bed1_rx"]) - num(rows[0]["bed1_rx"])
    return exp, rec


def hhmm(r):
    return datetime.fromtimestamp(num(r["poll_ms"]) / 1000).strftime("%d %b %H:%M")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv")
    ap.add_argument("--window", type=float, help="also give PDR for each window of N hours")
    ap.add_argument("--md", help="append the result to this markdown file")
    a = ap.parse_args()

    lines = ["| Stretch | from | to | expected | received | PDR |", "|---|---|---|---|---|---|"]
    tot_e = tot_r = 0
    wins = []
    for i, s in enumerate(stretches(read_csv(a.csv)), 1):
        e, r = pdr_of(s)
        if e <= 0:
            continue
        tot_e += e
        tot_r += r
        lines.append(f"| {i} | {hhmm(s[0])} | {hhmm(s[-1])} | {e:.0f} | {r:.0f} | {100 * r / e:.2f} % |")
        if a.window:
            step, start, chunk = a.window * 3600 * 1000, num(s[0]["poll_ms"]), [s[0]]
            for row in s[1:]:
                chunk.append(row)
                if num(row["poll_ms"]) - start >= step:
                    we, wr = pdr_of(chunk)
                    if we > 0:
                        wins.append(100 * wr / we)
                    start, chunk = num(row["poll_ms"]), [row]
    if tot_e == 0:
        text = f"### PDR bed1 -> gw1 ({a.csv})\n\nNo bed1 data with a growing seq in this log."
    else:
        lines.append(f"| **All** | | | **{tot_e:.0f}** | **{tot_r:.0f}** | **{100 * tot_r / tot_e:.2f} %** |")
        text = f"### PDR bed1 -> gw1 ({a.csv})\n\n" + "\n".join(lines)
        if wins:
            text += (f"\n\n{a.window:g}-hour windows: n={len(wins)}, mean {sum(wins) / len(wins):.2f} %, "
                     f"min {min(wins):.2f} %, max {max(wins):.2f} %")
        text += "\n\nReceived = unique samples counted by gw1 (ESP-NOW + MQTT, duplicates removed)."
    print(text)
    write_md(a.md, text)


if __name__ == "__main__":
    main()
