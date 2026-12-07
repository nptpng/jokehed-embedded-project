"""Show the Serial output of a board live, without resetting it.

Usage:  python tools/serial_view.py COM5            (bed1)
        python tools/serial_view.py COM6            (gw1)
        python tools/serial_view.py COM6 "[SENS]"   (only lines that contain this text)
Ctrl+C to stop. Needs: pip install pyserial.
Do not use it on cam1 (COM7): opening that port can stop the camera board.
"""
import sys
import time

import serial

port = sys.argv[1]
only = sys.argv[2] if len(sys.argv) > 2 else ""
sys.stdout.reconfigure(encoding="utf-8", errors="replace")

s = serial.Serial()
s.port = port
s.baudrate = 115200
s.timeout = 0.5
s.dtr = False          # DTR/RTS low = the ESP32 is not reset when the port opens
s.rts = False
s.open()
print(f"[{port}] live Serial output (no reset). Ctrl+C to stop.")
buf = b""
try:
    while True:
        buf += s.read(1024)
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            text = line.decode("utf-8", errors="replace").rstrip()
            if text and only in text:
                print(time.strftime("%H:%M:%S"), text, flush=True)
except KeyboardInterrupt:
    pass
finally:
    s.close()
    print(f"[{port}] closed.")
