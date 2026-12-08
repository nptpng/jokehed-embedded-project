"""OTA demo for the video: send the "LED blink" firmware to gw1 over Wi-Fi.

Use:      python tools\\ota_sweep.py [gw1-ip]
Go back:  python tools\\ota_gw1.py [gw1-ip]     (sends the real gw1 firmware over Wi-Fi again)

Proof: no USB upload is used. After the upload the red privacy LED blinks fast, and the
gw1 Serial log shows "[OTA] Start updating firmware...", "[OTA] Done, rebooting..." and
"[OTA] Ready (hostname: daydial-gw1) BLINK DEMO build <date time>".
The OTA password is read from firmware/gateway/src/config.h (gitignored). It is never printed.
"""
import os
import re
import subprocess
import sys
import time

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEMO = os.path.join(REPO, "tools", "ota_sweep_demo")
CFG = os.path.join(REPO, "firmware", "gateway", "src", "config.h")
IP = sys.argv[1] if len(sys.argv) > 1 else "10.115.244.157"
BIN = os.path.join(DEMO, ".pio", "build", "sweep", "firmware.bin")
ESPOTA = os.path.expanduser(os.path.join("~", ".platformio", "packages", "framework-arduinoespressif32", "tools", "espota.py"))

# PlatformIO lives in its own Python (penv); the normal Python on this PC does not have it
PIO_PY = os.path.expanduser(os.path.join("~", ".platformio", "penv", "Scripts", "python.exe"))
if not os.path.exists(PIO_PY):
    PIO_PY = sys.executable


def now():
    return time.strftime("%H:%M:%S")


# Compile main.cpp again, so the build stamp in the log is the time of THIS build
os.utime(os.path.join(DEMO, "src", "main.cpp"), None)

print("[1/2] %s  Build the blink demo firmware ..." % now())
build = subprocess.run([PIO_PY, "-m", "platformio", "run", "-e", "sweep"], cwd=DEMO,
                       capture_output=True, text=True, encoding="utf-8", errors="replace")
if build.returncode != 0:
    print(build.stdout[-2000:])
    print(build.stderr[-2000:])
    sys.exit("RESULT: build FAILED")
print("      build OK, %d bytes" % os.path.getsize(BIN))

cfg = open(CFG, encoding="utf-8", errors="replace").read()
m = re.search(r'^\s*#define\s+OTA_PASSWORD\s+"([^"]*)"', cfg, re.M)
password = m.group(1) if m else ""

print("[2/2] %s  Upload over Wi-Fi to %s port 3232 ..." % (now(), IP))
cmd = [sys.executable, ESPOTA, "-i", IP, "-p", "3232", "-f", BIN, "-r"]
if password:
    cmd += ["-a", password]
rc = subprocess.call(cmd)
print("      %s  upload ended" % now())
print("RESULT: " + ("OTA upload OK - the red LED blinks fast now. Go back with: python tools\\ota_gw1.py %s" % IP if rc == 0
                    else "OTA upload FAILED (code %d): check the IP in the gw1 log and the Windows firewall" % rc))
sys.exit(rc)
