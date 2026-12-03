"""Save the Serial output of a board (bed1 or gw1) to a text file, with the laptop time on each line.

Needs pyserial:  pip install pyserial
Close the PlatformIO / Arduino Serial Monitor first (only one program can open the port).

    python tools/metrics/serial_log.py COM5                 # -> tools/metrics/logs/serial_COM5_<time>.log
    python tools/metrics/serial_log.py COM5 --name bed1     # -> logs/bed1_<time>.log
Stop with Ctrl+C. Then run bed1_serial.py on a bed1 log.
"""
import argparse
import time
from datetime import datetime

from common import LOG_DIR


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("port", help="for example COM5 (Windows) or /dev/ttyUSB0")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--name", help="file name prefix (default serial_<port>)")
    a = ap.parse_args()
    try:
        import serial
    except ImportError:
        raise SystemExit("Install pyserial first:  pip install pyserial")

    LOG_DIR.mkdir(parents=True, exist_ok=True)
    out = LOG_DIR / f"{a.name or 'serial_' + a.port.replace('/', '_')}_{datetime.now():%Y%m%d_%H%M}.log"
    print(f"[serial] {a.port} @ {a.baud} -> {out} (Ctrl+C to stop)")
    with serial.Serial(a.port, a.baud, timeout=1) as s, open(out, "a", encoding="utf-8") as f:
        try:
            while True:
                raw = s.readline()
                if not raw:
                    continue
                line = raw.decode("utf-8", errors="replace").rstrip()
                f.write(f"{int(time.time() * 1000)}\t{line}\n")
                f.flush()
                print(line)
        except KeyboardInterrupt:
            print(f"\n[serial] stopped: {out}")


if __name__ == "__main__":
    main()
