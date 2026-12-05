#!/usr/bin/env python3
"""
tools/pc_watcher.py — active app -> category, phone ping -> "outside the room" (owner: Pornpipat)

Every 5 s (and at once when the category changes) it publishes to daydial/pc/pc1 (QoS 1):
  {"v":1,"node_id":"pc1","boot_id":"pc-xxxx","seq":12,"ts":1794826800,
   "category":"work","phone_reachable":false,"phone_checked_ts":1794826800,"phone_missing_s":660}

category = game | video | class | work | social | other  (from the foreground window: process name + title)
Privacy: ONLY the category leaves this script. The window title is used in memory and never sent or logged
(--debug prints it on your own screen only, for tuning the keyword lists).

Phone: ping PHONE_IP (fixed IP of the user's phone) every 60 s.
  phone_reachable  true / false, or null before the first result or when PHONE_IP is empty
  phone_checked_ts time of the last valid result, or null
  phone_missing_s  seconds the phone has been missing (0 when reachable), or null
  If the laptop itself has no network, the result is null (a broken checker is not proof that the user went out).
  gw1 uses phone_missing_s > 600 as "outside the room".

Idle: no keyboard / mouse input for 10 min -> "other" (except video: you can watch without input).

Settings: laptop/.env, then repo-root .env: MQTT_HOST, MQTT_PORT, MQTT_USER, MQTT_PASSWORD, PHONE_IP
Run:  pip install -r laptop/requirements.txt
      python tools/pc_watcher.py            # normal use (Windows)
      python tools/pc_watcher.py --debug    # also print app + title on screen (not sent) to tune the lists
Windows only for the window title (ctypes, no extra package). Other OS: category is always "other".
"""
from __future__ import annotations

import argparse
import json
import logging
import os
import platform
import secrets
import socket
import subprocess
import sys
import threading
import time
from pathlib import Path
from typing import Optional

TOPIC_PC1 = "daydial/pc/pc1"
PERIOD_S = 5
PING_PERIOD_S = 60
IDLE_OTHER_S = 600

log = logging.getLogger("daydial.pc")

# ════════════════════ category rules (edit these lists to tune) ════════════════════
# Checked in this order; the first match wins. Process names are lower case, without ".exe".
# Title keywords are lower case and matched inside the window title (browser tab titles, for example
# "Lecture 5 - YouTube - Google Chrome").
RULES: list[tuple[str, set[str], list[str]]] = [
    ("class",
     {"zoom", "ms-teams", "teams", "webex", "ciscocollabhost"},
     ["zoom meeting", "google meet", "meet.google.com", "microsoft teams", "webex", "mycourseville",
      "courseville", "classroom.google", "google classroom"]),
    ("game",
     {"leagueclient", "league of legends", "valorant", "valorant-win64-shipping", "robloxplayerbeta", "minecraft",
      "javaw", "genshinimpact", "cs2", "csgo", "dota2", "osu!", "fortniteclient-win64-shipping", "overwatch",
      "rocketleague", "gta5", "eldenring", "starrail", "zenlesszonezero", "pubg", "tslgame", "apex_legends",
      "r5apex", "steamwebhelper_game"},
     ["minecraft", "roblox", "chess.com", "lichess", "poki", "crazygames"]),
    ("video",
     {"vlc", "potplayer", "potplayermini64", "mpc-hc64", "netflix", "disney+", "primevideo"},
     ["youtube", "netflix", "twitch", "disney+", "prime video", "bilibili", "wetv", "viu", "iqiyi",
      "hbo max", "trueid", "monomax", "crunchyroll", "anime"]),
    ("social",
     {"discord", "line", "telegram", "whatsapp", "messenger", "instagram", "facebook"},
     ["facebook", "instagram", "x.com", "twitter", "tiktok", "reddit", "messenger", "discord",
      "pantip"]),        # not "line" / "threads": they match normal words (online, deadline)
    ("work",
     {"code", "devenv", "pycharm64", "idea64", "clion64", "winword", "excel", "powerpnt", "onenote",
      "notepad++", "notepad", "notion", "obsidian", "windowsterminal", "cmd", "powershell", "acrobat",
      "acrord32", "matlab", "arduino ide", "platformio", "figma", "claude", "sublime_text"},
     ["google docs", "google sheets", "google slides", "overleaf", "github", "stack overflow", "stackoverflow",
      "chatgpt", "claude", "notion", "canva", "drive.google", "docs.google", "w3schools", "geeksforgeeks",
      "wikipedia", "netpie", "arduino", "platformio", "leetcode", "kaggle", ".pdf"]),
]
BROWSERS = {"chrome", "msedge", "firefox", "brave", "opera", "vivaldi", "arc"}
CATEGORIES = ("game", "video", "class", "work", "social", "other")


def categorize(process: str, title: str) -> str:
    """Process name + window title -> one of CATEGORIES. Pure function (unit-tested)."""
    proc = (process or "").lower().removesuffix(".exe")
    t = (title or "").lower()
    if not proc and not t:
        return "other"
    # 1) a known app by its process name (not browsers: their category comes from the tab title)
    if proc not in BROWSERS:
        for cat, procs, _ in RULES:
            if proc in procs:
                if proc == "javaw" and "minecraft" not in t:
                    continue                    # javaw is any Java app; only Minecraft is a game
                return cat
    # 2) keywords in the title (browser tabs and apps we do not know)
    for cat, _, words in RULES:
        if any(w in t for w in words):
            return cat
    return "other"


def apply_idle(category: str, idle_s: Optional[float]) -> str:
    if idle_s is not None and idle_s >= IDLE_OTHER_S and category != "video":
        return "other"
    return category


class PhoneState:
    """Turns ping results into the 3 phone fields of the pc1 message. Pure logic (unit-tested)."""

    def __init__(self):
        self.reachable: Optional[bool] = None
        self.checked_ts: Optional[int] = None
        self.missing_since: Optional[int] = None

    def update(self, result: Optional[bool], now: int) -> None:
        """result: True = phone answered, False = no answer, None = cannot check (no PHONE_IP / no network)."""
        if result is None:
            self.reachable = None
            self.checked_ts = None
            self.missing_since = None          # restart the count: an unknown gap is not "missing"
            return
        self.reachable = result
        self.checked_ts = now
        if result:
            self.missing_since = None
        elif self.missing_since is None:
            self.missing_since = now

    def fields(self, now: int) -> dict:
        if self.reachable is None:
            missing = None
        elif self.reachable:
            missing = 0
        else:
            missing = max(0, now - (self.missing_since or now))
        return {"phone_reachable": self.reachable, "phone_checked_ts": self.checked_ts, "phone_missing_s": missing}


class Envelope:
    def __init__(self, node_id: str = "pc1", prefix: str = "pc"):
        self.node_id = node_id
        self.boot_id = f"{prefix}-{secrets.token_hex(2)}"
        self.seq = 0

    def wrap(self, body: dict, ts: Optional[int] = None) -> dict:
        self.seq += 1
        return {"v": 1, "node_id": self.node_id, "boot_id": self.boot_id,
                "seq": self.seq, "ts": int(ts if ts is not None else time.time()), **body}


def dumps(o: dict) -> str:
    return json.dumps(o, separators=(",", ":"), ensure_ascii=False)


# ════════════════════ OS: foreground window, idle time ════════════════════
IS_WINDOWS = platform.system() == "Windows"


def foreground_app() -> tuple[str, str]:
    """(process name, window title) of the foreground window. ("", "") if unknown."""
    if not IS_WINDOWS:
        return "", ""
    import ctypes
    from ctypes import wintypes
    user32 = ctypes.windll.user32
    hwnd = user32.GetForegroundWindow()
    if not hwnd:
        return "", ""
    n = user32.GetWindowTextLengthW(hwnd)
    buf = ctypes.create_unicode_buffer(n + 1)
    user32.GetWindowTextW(hwnd, buf, n + 1)
    pid = wintypes.DWORD()
    user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
    name = ""
    try:
        import psutil
        name = psutil.Process(pid.value).name()
    except Exception:  # process ended / access denied: use the title only
        pass
    return name, buf.value


def idle_seconds() -> Optional[float]:
    if not IS_WINDOWS:
        return None
    import ctypes

    class LASTINPUTINFO(ctypes.Structure):
        _fields_ = [("cbSize", ctypes.c_uint), ("dwTime", ctypes.c_uint)]

    lii = LASTINPUTINFO()
    lii.cbSize = ctypes.sizeof(LASTINPUTINFO)
    if not ctypes.windll.user32.GetLastInputInfo(ctypes.byref(lii)):
        return None
    return ((ctypes.windll.kernel32.GetTickCount() - lii.dwTime) & 0xFFFFFFFF) / 1000.0


# ════════════════════ phone ping ════════════════════
def laptop_has_route(ip: str) -> bool:
    """True if the laptop has a network route to ip (UDP connect sends no packet)."""
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.connect((ip, 9))
        return True
    except OSError:
        return False


def ping_once(ip: str) -> bool:
    if IS_WINDOWS:
        cmd = ["ping", "-n", "1", "-w", "1000", ip]
    else:
        cmd = ["ping", "-c", "1", "-W", "1", ip]
    try:
        out = subprocess.run(cmd, capture_output=True, text=True, timeout=5,
                             creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    except (OSError, subprocess.TimeoutExpired):
        return False
    # Windows returns 0 also for "Destination host unreachable" from our own router: check for a real reply.
    return out.returncode == 0 and ("ttl=" in out.stdout.lower())


def check_phone(ip: str) -> Optional[bool]:
    if not ip:
        return None
    if not laptop_has_route(ip):
        return None                            # laptop offline: no valid result
    # phones sleep and drop single pings: try 3 times
    return any(ping_once(ip) for _ in range(3))


# ════════════════════ config + MQTT ════════════════════
def load_env() -> None:
    try:
        from dotenv import load_dotenv
    except ImportError:
        return
    root = Path(__file__).resolve().parents[1]
    load_dotenv(root / "laptop" / ".env")
    load_dotenv(root / ".env")


def env(name: str, default: str = "") -> str:
    return os.getenv(name, default).strip()


def make_mqtt(client_id: str):
    import paho.mqtt.client as mqtt
    c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=client_id)
    if env("MQTT_USER"):
        c.username_pw_set(env("MQTT_USER"), env("MQTT_PASSWORD"))
    c.on_connect = lambda cl, u, f, rc, p: log.info("MQTT connect: %s", rc)
    c.on_disconnect = lambda cl, u, f, rc, p: log.warning("MQTT lost: %s", rc)
    c.reconnect_delay_set(min_delay=1, max_delay=30)
    return c


def main() -> None:
    ap = argparse.ArgumentParser(description="active app category + phone ping -> daydial/pc/pc1")
    ap.add_argument("--debug", action="store_true", help="print app + title on screen (never sent)")
    args = ap.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    load_env()
    if not IS_WINDOWS:
        log.warning("not Windows: window title not available, category will be 'other'")

    envelope = Envelope()
    client = make_mqtt(envelope.boot_id)
    client.connect_async(env("MQTT_HOST", "127.0.0.1"), int(env("MQTT_PORT", "1883")), keepalive=30)
    client.loop_start()

    phone_ip = env("PHONE_IP")
    phone = PhoneState()
    phone_lock = threading.Lock()

    def phone_loop():
        while True:
            result = check_phone(phone_ip)
            with phone_lock:
                phone.update(result, int(time.time()))
            log.info("phone: %s", {True: "reachable", False: "no answer", None: "not checked"}[result])
            time.sleep(PING_PERIOD_S)

    threading.Thread(target=phone_loop, daemon=True).start()
    log.info("pc_watcher %s -> %s (phone %s)", envelope.boot_id, TOPIC_PC1, phone_ip or "not set")

    last_cat, last_pub = None, 0.0
    try:
        while True:
            proc, title = foreground_app()
            cat = apply_idle(categorize(proc, title), idle_seconds())
            del title                                       # never kept, never sent
            if args.debug:
                print(f"[debug, not sent] {proc!r} -> {cat}")
            now = time.time()
            if cat != last_cat or now - last_pub >= PERIOD_S:
                if client.is_connected():
                    with phone_lock:
                        body = {"category": cat, **phone.fields(int(now))}
                    msg = envelope.wrap(body, int(now))
                    client.publish(TOPIC_PC1, dumps(msg), qos=1)
                    if cat != last_cat:
                        log.info("category -> %s", cat)
                last_cat, last_pub = cat, now
            time.sleep(1)
    except KeyboardInterrupt:
        log.info("stopped")
    finally:
        client.loop_stop()
        client.disconnect()


if __name__ == "__main__":
    sys.exit(main())
