"""mean / min / max of values you measured by hand (for example camera -> servo time, alert time).

Make a CSV with one column per metric, one row per run. Empty cells are skipped. Example:
    run,camera_to_servo_frames,alert_s,yolo_ms
    1,95,3.2,180
    2,102,2.9,175

    python tools/metrics/manual_stats.py docs/metrics/manual.csv
    python tools/metrics/manual_stats.py manual.csv --fps 60        # columns ending "_frames" -> seconds
    python tools/metrics/manual_stats.py manual.csv --md docs/metrics/results.md

Camera -> servo: film the clock and the book at 60 fps. Count frames from the frame where the book is in place
to the first frame where the needle moves. seconds = frames / fps.
"""
import argparse

from common import MD_HEAD, md_row, num, read_csv, summary, write_md


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv")
    ap.add_argument("--fps", type=float, default=60, help="frames per second for *_frames columns (default 60)")
    ap.add_argument("--md", help="append the result to this markdown file")
    a = ap.parse_args()

    rows = read_csv(a.csv)
    cols = [c for c in rows[0].keys() if c.lower() not in ("run", "date", "note", "notes")] if rows else []
    lines = [f"### Hand measurements ({a.csv})", "", MD_HEAD]
    for c in cols:
        vals = [num(r[c]) for r in rows if num(r[c]) is not None]
        if c.endswith("_frames"):
            lines.append(md_row(c[:-7] + f" (frames / {a.fps:g} fps)", summary([v / a.fps for v in vals]), "s"))
        else:
            unit = "ms" if c.endswith("_ms") else "s" if c.endswith("_s") else ""
            lines.append(md_row(c, summary(vals), unit))
    text = "\n".join(lines)
    print(text)
    write_md(a.md, text)


if __name__ == "__main__":
    main()
