"""One-command OTA test for gw1: build the firmware, then upload it over Wi-Fi.

Use:   python tools\\ota_gw1.py [gw1-ip]
The OTA password is read from firmware/gateway/src/config.h (gitignored). It is never printed.
Proof is in the gw1 Serial log: "[OTA] Start updating firmware...", "[OTA] Done, rebooting...",
and "[OTA] Ready (hostname: daydial-gw1) build <new date and time>".
"""
import os
import re
import subprocess
import sys
import time

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GW = os.path.join(REPO, "firmware", "gateway")
IP = sys.argv[1] if len(sys.argv) > 1 else "10.115.244.157"
BIN = os.path.join(GW, ".pio", "build", "gw1", "firmware.bin")
ESPOTA = os.path.expanduser(os.path.join("~", ".platformio", "packages", "framework-arduinoespressif32", "tools", "espota.py"))


# PlatformIO lives in its own Python (penv); the normal Python on this PC does not have it
PIO_PY = os.path.expanduser(os.path.join("~", ".platformio", "penv", "Scripts", "python.exe"))
if not os.path.exists(PIO_PY):
    PIO_PY = sys.executable


def now():
    return time.strftime("%H:%M:%S")


# Force main.cpp to compile again, so the "[OTA] Ready ... build <date time>" line gets the time of THIS build.
# Only the file time changes, not the content (git sees no change).
os.utime(os.path.join(GW, "src", "main.cpp"), None)

print("[1/2] %s  Build gw1 firmware (the new build stamp will be about this time) ..." % now())
build = subprocess.run([PIO_PY, "-m", "platformio", "run", "-e", "gw1"], cwd=GW,
                       capture_output=True, text=True, encoding="utf-8", errors="replace")
if build.returncode != 0:
    print(build.stdout[-2000:])
    print(build.stderr[-2000:])
    sys.exit("RESULT: build FAILED")
print("      build OK, %d bytes" % os.path.getsize(BIN))

cfg = open(os.path.join(GW, "src", "config.h"), encoding="utf-8", errors="replace").read()
m = re.search(r'^\s*#define\s+OTA_PASSWORD\s+"([^"]*)"', cfg, re.M)
password = m.group(1) if m else ""

print("[2/2] %s  Upload over Wi-Fi to %s port 3232 ..." % (now(), IP))
cmd = [sys.executable, ESPOTA, "-i", IP, "-p", "3232", "-f", BIN, "-r"]
if password:
    cmd += ["-a", password]
rc = subprocess.call(cmd)
print("      %s  upload ended" % now())
print("RESULT: " + ("OTA upload OK - now read the [OTA] lines in the gw1 Serial log" if rc == 0
                    else "OTA upload FAILED (code %d): check the IP in the gw1 log and the Windows firewall" % rc))
sys.exit(rc)
