"""Shared helpers for the DayDial metric scripts (Python 3.9+, standard library only)."""
import csv
import os
import statistics
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
LOG_DIR = Path(__file__).resolve().parent / "logs"


def load_env(path=REPO / ".env"):
    """Read KEY=VALUE lines from the repo .env file into os.environ (does not overwrite)."""
    if not path.exists():
        return
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        k, v = line.split("=", 1)
        os.environ.setdefault(k.strip(), v.strip().strip('"').strip("'"))


def summary(values):
    """n / mean / min / max / stdev of a list of numbers."""
    v = [float(x) for x in values]
    if not v:
        return {"n": 0, "mean": None, "min": None, "max": None, "stdev": None}
    return {
        "n": len(v),
        "mean": statistics.fmean(v),
        "min": min(v),
        "max": max(v),
        "stdev": statistics.stdev(v) if len(v) > 1 else 0.0,
    }


def fmt(x, nd=3):
    return "-" if x is None else f"{x:.{nd}f}"


def md_row(name, s, unit, nd=3):
    return (f"| {name} | {s['n']} | {fmt(s['mean'], nd)} | {fmt(s['min'], nd)} | "
            f"{fmt(s['max'], nd)} | {fmt(s['stdev'], nd)} | {unit} |")


MD_HEAD = "| Metric | n | mean | min | max | stdev | unit |\n|---|---|---|---|---|---|---|"


def read_csv(path):
    with open(path, newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def num(x, default=None):
    try:
        return float(x)
    except (TypeError, ValueError):
        return default


def write_md(path, text):
    """Append a result block to a markdown file (for docs/metrics/)."""
    if not path:
        return
    p = Path(path)
    p.parent.mkdir(parents=True, exist_ok=True)
    with open(p, "a", encoding="utf-8") as f:
        f.write(text.rstrip() + "\n\n")
    print(f"[saved] {p}")
