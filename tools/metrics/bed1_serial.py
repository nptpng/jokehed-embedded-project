"""bed1 -> gw1 radio link numbers from a bed1 Serial log (made by serial_log.py).

From the bed1 firmware lines:
  [ACK <- gw1] seq=42 rtt=18 ms ...   -> ESP-NOW round-trip time (bed1 send -> gw1 ACK back), in ms
  [STAT] ... sent=120 acked=119 retry=3 miss=1 lost=0 ...  -> counters since the bed1 boot
PDR (ESP-NOW, application ACK) = acked / sent, from the last [STAT] line of each bed1 boot.

    python tools/metrics/bed1_serial.py tools/metrics/logs/bed1_20261203_2000.log
    python tools/metrics/bed1_serial.py bed1.log --md docs/metrics/results.md
"""
import argparse
import re

from common import MD_HEAD, md_row, summary, write_md

ACK = re.compile(r"\[ACK <- gw1\] seq=(\d+) rtt=(\d+) ms")
STAT = re.compile(r"\[STAT\].*?sent=(\d+) acked=(\d+) retry=(\d+) miss=(\d+) lost=(\d+)")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("log")
    ap.add_argument("--md", help="append the result to this markdown file")
    a = ap.parse_args()

    rtts, boots, last = [], [], None
    with open(a.log, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = ACK.search(line)
            if m:
                rtts.append(int(m.group(2)))
                continue
            m = STAT.search(line)
            if m:
                cur = tuple(int(x) for x in m.groups())
                if last and cur[0] < last[0]:          # counters went back -> bed1 rebooted
                    boots.append(last)
                last = cur
    if last:
        boots.append(last)

    sent = sum(b[0] for b in boots)
    acked = sum(b[1] for b in boots)
    lines = [f"### bed1 -> gw1 ESP-NOW link ({a.log})", "", MD_HEAD,
             md_row("ACK round-trip time", summary(rtts), "ms", 1), ""]
    if sent:
        lines += [
            "| bed1 boots | sent | acked | retry | miss | lost | PDR (acked / sent) |",
            "|---|---|---|---|---|---|---|",
            f"| {len(boots)} | {sent} | {acked} | {sum(b[2] for b in boots)} | {sum(b[3] for b in boots)} | "
            f"{sum(b[4] for b in boots)} | {100 * acked / sent:.2f} % |",
        ]
    else:
        lines.append("No [STAT] lines found (bed1 prints one every status period).")
    text = "\n".join(lines)
    print(text)
    write_md(a.md, text)


if __name__ == "__main__":
    main()
