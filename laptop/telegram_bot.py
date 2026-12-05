#!/usr/bin/env python3
"""
laptop/telegram_bot.py — DayDial Telegram bot (owner: Narawin)

What it does (docs/message-format.md v1.4, section 4; docs/rules.md section 5):
  * daydial/gw/alert   (gw1 → bot)  → sends a Telegram message to the user
  * daydial/gw/privacy (gw1 → bot)  → confirms /private with the state gw1 really has (retained)
  * /private           (bot → gw1)  → daydial/gw/cmd {"cmd":"private","on":...}
  * /gym, /class       (bot → gw1)  → daydial/gw/cmd {"cmd":"activity","activity":...,"on":...}
  * /today             reads today_min from the gw1 Shadow on NETPIE (REST API)
  * /week              last 7 Thai days per group, from last_event points in the gw1 Feed
                       (docs/rules.md section 6); today's row comes from today_min in the Shadow
  * /status            broker + privacy state

Rules:
  * Only the user's own chat (TELEGRAM_CHAT_ID) may use commands or get alerts.
  * Never sends photos — only labels and times.
  * Each alert type is sent at most once per 30 min (gw1 also does this; the bot checks again).
  * Alerts older than 10 min are dropped (message-format section 7.1).
  * Secrets come from laptop/.env (copy laptop/.env.example). Never push .env.

Run:  pip install -r laptop/requirements-bot.txt
      python laptop/telegram_bot.py
Libraries: python-telegram-bot (long polling), paho-mqtt 2.x, python-dotenv, requests.
"""

from __future__ import annotations

import asyncio
import json
import logging
import os
import secrets
import threading
import time
from dataclasses import dataclass, field
from datetime import datetime, timedelta, timezone
from pathlib import Path
from typing import Optional

# ════════════════════ constants (same everywhere: dial, dashboard, slides) ════════════════════
TOPIC_ALERT = "daydial/gw/alert"
TOPIC_PRIVACY = "daydial/gw/privacy"
TOPIC_CMD = "daydial/gw/cmd"

GROUPS = ["sleep", "study", "entertainment", "eating", "outside", "other"]
GROUP_TH = {
    "sleep": "😴 นอน",
    "study": "📚 เรียน/ทำงาน",
    "entertainment": "🎮 บันเทิง",
    "eating": "🍜 กิน",
    "outside": "🚶 นอกห้อง",
    "other": "⚪ อื่น ๆ",
}
ACTIVITY_TH = {
    "unknown": "ไม่ทราบ", "private": "โหมดส่วนตัว", "gym": "ออกกำลังกาย", "class": "เรียน",
    "shower": "อาบน้ำ", "sleeping": "นอนหลับ", "nap": "งีบ", "bed_rest": "พักบนเตียง",
    "eating": "กินข้าว", "reading": "อ่านหนังสือ", "game": "เล่นเกม", "video": "ดูวิดีโอ",
    "work": "ทำงาน", "social": "โซเชียล", "computer": "ใช้คอม", "phone": "เล่นมือถือ",
    "desk": "นั่งที่โต๊ะ", "outside": "นอกห้อง", "away": "ไม่อยู่ที่โต๊ะ",
}

THAI_TZ = timezone(timedelta(hours=7))    # day boundaries for /today and /week (no DST in Thailand)
WEEK_DAYS = 7
DAY_TH = ["จ.", "อ.", "พ.", "พฤ.", "ศ.", "ส.", "อา."]   # Monday first, like datetime.weekday()
# Feed datatags of last_event (docs/rules.md section 6). The names must match the Datatags
# set on gw1 in NETPIE; change them here if Phonlaphat named them differently.
FEED_ATTRS = {
    "group_code": "last_event.group_code",
    "start": "last_event.start",
    "end": "last_event.end",
    "event_no": "last_event.event_no",
    "event_rev": "last_event.event_rev",
}

ALERT_COOLDOWN_S = 30 * 60
ALERT_MAX_AGE_S = 10 * 60
PRIVACY_REPLY_TIMEOUT_S = 5.0

log = logging.getLogger("daydial.bot")


# ════════════════════ pure logic (no network, unit-tested in test_telegram_bot.py) ════════════════════
def fmt_minutes(minutes: int) -> str:
    minutes = max(0, int(minutes))
    h, m = divmod(minutes, 60)
    if h and m:
        return f"{h} ชม. {m} นาที"
    if h:
        return f"{h} ชม."
    return f"{m} นาที"


def format_alert(msg: dict) -> str:
    """Alert JSON from gw1 → Thai text. Unknown alert names still show something useful."""
    kind = msg.get("alert", "unknown")
    act = ACTIVITY_TH.get(msg.get("activity", ""), msg.get("activity", ""))
    mins = int(msg.get("duration_s", 0)) // 60
    if kind == "sitting_too_long":
        return f"🪑 นั่งที่โต๊ะต่อเนื่องมา {fmt_minutes(mins)} แล้ว ลุกยืดเส้นสักหน่อยนะ"
    if kind == "entertainment_too_long":
        return f"🎮 {act} ต่อเนื่องมา {fmt_minutes(mins)} แล้ว พักสายตาก่อนไหม"
    if kind == "too_dark_reading":
        return "💡 กำลังอ่านหนังสือในที่แสงน้อย เปิดไฟเพิ่มหน่อยนะ"
    return f"🔔 แจ้งเตือน: {kind} ({act}, {fmt_minutes(mins)})"


def format_today(data: dict) -> str:
    """Shadow `data` from gw1 → /today text with a small bar per group."""
    today = data.get("today_min") or {}
    total = sum(int(today.get(g, 0)) for g in GROUPS)
    lines = [f"📅 สรุปวันนี้ {data.get('day', '')}".rstrip()]
    act = data.get("activity")
    if act:
        since = data.get("since")
        since_txt = ""
        if since:
            since_txt = " ตั้งแต่ " + time.strftime("%H:%M", time.localtime(int(since)))
        lines.append(f"ตอนนี้: {ACTIVITY_TH.get(act, act)}{since_txt}")
    if data.get("private"):
        lines.append("🔒 โหมดส่วนตัวเปิดอยู่")
    lines.append("")
    for g in GROUPS:
        m = int(today.get(g, 0))
        bar = "▇" * (round(10 * m / total) if total else 0)
        lines.append(f"{GROUP_TH[g]}: {fmt_minutes(m)} {bar}")
    return "\n".join(lines)


def feed_to_events(resp: dict) -> list[dict]:
    """KairosDB-style Feed reply → one dict per event revision.
    Each datatag is its own series; points of one event share the same timestamp (rev 1 = end,
    rev > 1 = send time), so they are joined by timestamp."""
    attr_to_key = {v: k for k, v in FEED_ATTRS.items()}
    by_ts: dict = {}
    for q in resp.get("queries", []):
        for res in q.get("results", []):
            attr = None
            for g in res.get("group_by", []):
                attr = (g.get("group") or {}).get("attr") or attr
            if attr is None:
                tags = (res.get("tags") or {}).get("attr") or []
                attr = tags[0] if len(tags) == 1 else None
            key = attr_to_key.get(attr)
            if key is None:
                continue
            for ts, val in res.get("values", []):
                by_ts.setdefault(ts, {})[key] = val
    out = []
    for ev in by_ts.values():
        if all(k in ev for k in ("group_code", "start", "end")):
            out.append(ev)
    return out


def dedupe_events(events: list[dict]) -> list[dict]:
    """QoS 1 and the LittleFS queue can resend; a sleep backdate sends event_rev+1.
    Keep the highest event_rev per event. event_id is a string and not in the Feed, so the key is
    (event_no, start): start never changes between revisions, and it tells boots apart."""
    best: dict = {}
    for ev in events:
        key = (ev.get("event_no"), int(ev["start"]))
        if key not in best or ev.get("event_rev", 1) >= best[key].get("event_rev", 1):
            best[key] = ev
    return list(best.values())


def week_days(now: float, days: int = WEEK_DAYS) -> list:
    """The last `days` Thai dates, oldest first, ending today."""
    today = datetime.fromtimestamp(now, THAI_TZ).date()
    return [today - timedelta(days=i) for i in range(days - 1, -1, -1)]


def week_totals(events: list[dict], now: float, days: int = WEEK_DAYS) -> list[tuple]:
    """Events → [(date, {group: minutes})] for the last `days` Thai days, oldest first.
    An event that crosses midnight (sleep) is split between the two days."""
    dates = week_days(now, days)
    totals = {d: {g: 0.0 for g in GROUPS} for d in dates}
    for ev in dedupe_events(events):
        try:
            group = GROUPS[int(ev["group_code"])]
        except (IndexError, ValueError, TypeError):
            group = "other"
        start, end = int(ev["start"]), int(ev["end"])
        t = start
        while t < end:
            d = datetime.fromtimestamp(t, THAI_TZ).date()
            next_midnight = datetime.combine(d + timedelta(days=1), datetime.min.time(), THAI_TZ).timestamp()
            seg_end = min(end, int(next_midnight))
            if d in totals:
                totals[d][group] += (seg_end - t) / 60
            t = seg_end
    return [(d, {g: int(round(v)) for g, v in totals[d].items()}) for d in dates]


GROUP_ICON = {g: GROUP_TH[g].split()[0] for g in GROUPS}


def format_week(rows: list[tuple], today_from_shadow: bool = False) -> str:
    """[(date, {group: minutes})] → /week text: one line per day, then 7-day totals per group."""
    if not rows:
        return "ยังไม่มีข้อมูลสัปดาห์นี้"
    first, last = rows[0][0], rows[-1][0]
    lines = [f"🗓 สรุป 7 วัน ({first:%d/%m} – {last:%d/%m})", ""]
    week = {g: 0 for g in GROUPS}
    for d, mins in rows:
        tracked = sum(mins.values())
        for g in GROUPS:
            week[g] += mins.get(g, 0)
        head = f"{DAY_TH[d.weekday()]} {d:%d/%m}"
        if not tracked:
            lines.append(f"{head}  — ไม่มีข้อมูล")
            continue
        parts = [f"{GROUP_ICON[g]}{fmt_minutes(mins[g])}" for g in GROUPS if mins.get(g)]
        lines.append(f"{head}  " + " · ".join(parts))
    total = sum(week.values())
    days_with_data = sum(1 for _, m in rows if sum(m.values())) or 1
    lines += ["", "รวม 7 วัน (เฉลี่ยต่อวันที่มีข้อมูล)"]
    for g in GROUPS:
        bar = "▇" * (round(10 * week[g] / total) if total else 0)
        lines.append(f"{GROUP_TH[g]}: {fmt_minutes(week[g])} (~{fmt_minutes(week[g] // days_with_data)}/วัน) {bar}")
    if today_from_shadow:
        lines += ["", "วันนี้ใช้ยอดล่าสุดจาก gw1 (รวมกิจกรรมที่ยังทำอยู่)"]
    return "\n".join(lines)


def parse_on_off(args: list[str], current: Optional[bool]) -> Optional[bool]:
    """'/private on|off' → bool. No argument → toggle the current state. None = unknown input."""
    if args:
        a = args[0].lower()
        if a in ("on", "เปิด", "1", "start", "เริ่ม"):
            return True
        if a in ("off", "ปิด", "0", "stop", "หยุด"):
            return False
        return None
    return not bool(current)


@dataclass
class AlertFilter:
    """Drops duplicates (QoS 1 can resend), old alerts, and alerts inside the 30-min cool-down."""
    cooldown_s: int = ALERT_COOLDOWN_S
    max_age_s: int = ALERT_MAX_AGE_S
    last_sent: dict = field(default_factory=dict)   # alert type → time sent
    seen: dict = field(default_factory=dict)        # (boot_id, seq) → time seen

    def should_send(self, msg: dict, now: float) -> tuple[bool, str]:
        key = (msg.get("boot_id"), msg.get("seq"))
        if key[1] is not None and key in self.seen:
            return False, "duplicate"
        self.seen[key] = now
        # keep the dedupe table small
        for k in [k for k, t in self.seen.items() if now - t > 3600]:
            del self.seen[k]
        ts = msg.get("ts")
        if isinstance(ts, (int, float)) and ts > 1_600_000_000 and now - ts > self.max_age_s:
            return False, "too old"
        kind = msg.get("alert", "unknown")
        last = self.last_sent.get(kind)
        if last is not None and now - last < self.cooldown_s:
            return False, "cool-down"
        self.last_sent[kind] = now
        return True, "ok"


class Envelope:
    """v / node_id / boot_id / seq / ts for every message the bot publishes (message-format section 2)."""

    def __init__(self, node_id: str = "bot1"):
        self.node_id = node_id
        self.boot_id = "bot-" + secrets.token_hex(2)
        self.seq = 0
        self._lock = threading.Lock()

    def wrap(self, body: dict) -> dict:
        with self._lock:
            self.seq += 1
            seq = self.seq
        return {"v": 1, "node_id": self.node_id, "boot_id": self.boot_id,
                "seq": seq, "ts": int(time.time()), **body}


def dumps(o: dict) -> str:
    return json.dumps(o, separators=(",", ":"), ensure_ascii=False)


# ════════════════════ config ════════════════════
@dataclass
class Config:
    token: str
    chat_id: int
    mqtt_host: str = "127.0.0.1"
    mqtt_port: int = 1883
    mqtt_user: str = ""
    mqtt_password: str = ""
    netpie_client_id: str = ""
    netpie_token: str = ""
    netpie_alias: str = ""   # gw1 device alias, when the bot uses its own NETPIE device
    netpie_gw1_client_id: str = ""   # gw1 Client ID = Feed metric name for /week (empty → bot's own)

    @staticmethod
    def load() -> "Config":
        try:
            from dotenv import load_dotenv
            here = Path(__file__).resolve().parent
            load_dotenv(here / ".env")            # laptop/.env first
            load_dotenv(here.parent / ".env")     # then repo-root .env (does not override)
        except ImportError:
            pass
        token = os.getenv("TELEGRAM_TOKEN", "").strip()
        chat = os.getenv("TELEGRAM_CHAT_ID", "").strip()
        if not token or not chat:
            raise SystemExit("Set TELEGRAM_TOKEN and TELEGRAM_CHAT_ID in laptop/.env (see laptop/.env.example)")
        return Config(
            token=token,
            chat_id=int(chat),
            mqtt_host=os.getenv("MQTT_HOST", "127.0.0.1"),
            mqtt_port=int(os.getenv("MQTT_PORT", "1883")),
            mqtt_user=os.getenv("MQTT_USER", ""),
            mqtt_password=os.getenv("MQTT_PASSWORD", ""),
            netpie_client_id=os.getenv("NETPIE_BOT_CLIENT_ID", ""),
            netpie_token=os.getenv("NETPIE_BOT_TOKEN", ""),
            netpie_alias=os.getenv("NETPIE_GW1_ALIAS", ""),
            netpie_gw1_client_id=os.getenv("NETPIE_GW1_CLIENT_ID", ""),
        )


# ════════════════════ NETPIE Shadow (REST) ════════════════════
NETPIE_SHADOW_URL = "https://api.netpie.io/v2/device/shadow/data"


def fetch_shadow(cfg: Config) -> dict:
    """GET the gw1 Shadow. Auth header: 'Device <ClientID>:<Token>' (docs.netpie.io/en/device-api.html).
    With NETPIE_GW1_ALIAS set, the bot's own device reads gw1's Shadow (both devices must be in one group)."""
    import requests
    params = {"alias": cfg.netpie_alias} if cfg.netpie_alias else None
    r = requests.get(NETPIE_SHADOW_URL, params=params, timeout=8,
                     headers={"Authorization": f"Device {cfg.netpie_client_id}:{cfg.netpie_token}"})
    r.raise_for_status()
    body = r.json()
    return body.get("data", body)


NETPIE_FEED_URL = "https://ds.netpie.io/feed/api/v1/datapoints/query"


def feed_query(metric: str, now: float, days: int = WEEK_DAYS) -> dict:
    """Feed query body (KairosDB format, docs.netpie.io/device-api.html, Data Store API).
    Starts at Thai midnight `days - 1` days ago. A Feed point sits at the event's end, so a
    sleep that began before the window but ended inside it is still found (and cut at midnight)."""
    first = week_days(now, days)[0]
    start = datetime.combine(first, datetime.min.time(), THAI_TZ).timestamp()
    return {
        "start_absolute": int(start * 1000),
        "end_absolute": int(now * 1000) + 60_000,
        "metrics": [{
            "name": metric,
            "tags": {"attr": list(FEED_ATTRS.values())},
            "group_by": [{"name": "tag", "tags": ["attr"]}],
            "order": "asc",
        }],
    }


def fetch_feed(cfg: Config, now: float) -> dict:
    """POST the Feed query for the last 7 days of last_event points."""
    import requests
    metric = cfg.netpie_gw1_client_id or cfg.netpie_client_id
    r = requests.post(NETPIE_FEED_URL, json=feed_query(metric, now), timeout=10,
                      headers={"Authorization": f"Device {cfg.netpie_client_id}:{cfg.netpie_token}"})
    r.raise_for_status()
    return r.json()


# ════════════════════ the bot ════════════════════
class DayDialBot:
    def __init__(self, cfg: Config):
        self.cfg = cfg
        self.env = Envelope()
        self.alerts = AlertFilter()
        self.private: Optional[bool] = None      # last state confirmed by gw1 (daydial/gw/privacy)
        self.manual: dict = {"gym": False, "class": False}
        self.mqtt_ok = False
        self.loop: Optional[asyncio.AbstractEventLoop] = None
        self.app = None
        self._privacy_event: Optional[asyncio.Event] = None
        self.mqtt = self._make_mqtt()

    # ── MQTT (runs in paho's own thread) ──
    def _make_mqtt(self):
        import paho.mqtt.client as mqtt
        c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=self.env.boot_id)
        if self.cfg.mqtt_user:
            c.username_pw_set(self.cfg.mqtt_user, self.cfg.mqtt_password)
        c.on_connect = self._on_connect
        c.on_disconnect = self._on_disconnect
        c.on_message = self._on_message
        c.reconnect_delay_set(min_delay=1, max_delay=30)
        return c

    def _on_connect(self, client, userdata, flags, reason_code, properties):
        self.mqtt_ok = not reason_code.is_failure
        log.info("MQTT connect: %s", reason_code)
        if self.mqtt_ok:
            client.subscribe([(TOPIC_ALERT, 1), (TOPIC_PRIVACY, 1)])

    def _on_disconnect(self, client, userdata, flags, reason_code, properties):
        self.mqtt_ok = False
        log.warning("MQTT disconnected: %s", reason_code)

    def _on_message(self, client, userdata, m):
        try:
            msg = json.loads(m.payload.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError):
            log.warning("bad JSON on %s", m.topic)
            return
        if m.topic == TOPIC_ALERT:
            ok, why = self.alerts.should_send(msg, time.time())
            log.info("alert %s → %s", msg.get("alert"), why)
            if ok:
                self._send_from_thread(format_alert(msg))
        elif m.topic == TOPIC_PRIVACY:
            self.private = bool(msg.get("private"))
            log.info("privacy = %s (src=%s)", self.private, msg.get("src"))
            if self.loop and self._privacy_event:
                self.loop.call_soon_threadsafe(self._privacy_event.set)

    def _send_from_thread(self, text: str):
        if self.loop and self.app:
            asyncio.run_coroutine_threadsafe(
                self.app.bot.send_message(chat_id=self.cfg.chat_id, text=text), self.loop)

    def publish_cmd(self, body: dict) -> bool:
        if not self.mqtt_ok:
            return False
        info = self.mqtt.publish(TOPIC_CMD, dumps(self.env.wrap(body)), qos=1)
        return info.rc == 0

    # ── Telegram handlers ──
    def _mine(self, update) -> bool:
        chat = update.effective_chat
        if chat is None or chat.id != self.cfg.chat_id:
            log.warning("ignored chat %s", chat.id if chat else None)
            return False
        return True

    async def cmd_help(self, update, context):
        if not self._mine(update):
            return
        await update.message.reply_text(
            "DayDial bot\n"
            "/today – สรุปเวลาวันนี้ 6 กลุ่ม\n"
            "/week – สรุป 7 วันล่าสุด\n"
            "/private [on|off] – เปิด/ปิดโหมดส่วนตัว (กล้องหยุด)\n"
            "/gym [on|off] – เริ่ม/หยุดจับเวลาออกกำลังกาย\n"
            "/class [on|off] – เริ่ม/หยุดจับเวลาเรียน\n"
            "/status – สถานะการเชื่อมต่อ")

    async def cmd_private(self, update, context):
        if not self._mine(update):
            return
        want = parse_on_off(context.args, self.private)
        if want is None:
            await update.message.reply_text("ใช้ /private on หรือ /private off")
            return
        self._privacy_event = asyncio.Event()
        if not self.publish_cmd({"cmd": "private", "on": want}):
            await update.message.reply_text("⚠️ ต่อ broker ไม่ได้ ส่งคำสั่งไม่สำเร็จ")
            return
        try:
            await asyncio.wait_for(self._privacy_event.wait(), PRIVACY_REPLY_TIMEOUT_S)
        except asyncio.TimeoutError:
            await update.message.reply_text("⌛ ส่งคำสั่งแล้ว แต่ gw1 ยังไม่ยืนยัน (อาจออฟไลน์)")
            return
        if self.private == want:
            await update.message.reply_text("🔒 เปิดโหมดส่วนตัวแล้ว กล้องหยุดทำงาน" if want
                                            else "🔓 ปิดโหมดส่วนตัวแล้ว")
        else:
            await update.message.reply_text("⚠️ gw1 ตอบสถานะไม่ตรงกับที่สั่ง ลองอีกครั้ง")

    async def _cmd_manual(self, update, context, activity: str, label: str):
        if not self._mine(update):
            return
        want = parse_on_off(context.args, self.manual[activity])
        if want is None:
            await update.message.reply_text(f"ใช้ /{activity} on หรือ /{activity} off")
            return
        if not self.publish_cmd({"cmd": "activity", "activity": activity, "on": want}):
            await update.message.reply_text("⚠️ ต่อ broker ไม่ได้ ส่งคำสั่งไม่สำเร็จ")
            return
        self.manual[activity] = want
        if want:
            other = "class" if activity == "gym" else "gym"
            self.manual[other] = False   # a new manual activity closes the old one (spec section 4)
        await update.message.reply_text(f"▶️ เริ่มจับเวลา{label}แล้ว" if want else f"⏹ หยุดจับเวลา{label}แล้ว")

    async def cmd_gym(self, update, context):
        await self._cmd_manual(update, context, "gym", "ออกกำลังกาย")

    async def cmd_class(self, update, context):
        await self._cmd_manual(update, context, "class", "เรียน")

    async def cmd_today(self, update, context):
        if not self._mine(update):
            return
        if not (self.cfg.netpie_client_id and self.cfg.netpie_token):
            await update.message.reply_text("ยังไม่ได้ตั้ง NETPIE_BOT_CLIENT_ID / NETPIE_BOT_TOKEN ใน .env")
            return
        try:
            data = await asyncio.to_thread(fetch_shadow, self.cfg)
        except Exception as e:  # network / auth errors → tell the user, keep running
            log.warning("shadow fetch failed: %s", e)
            await update.message.reply_text("⚠️ อ่านข้อมูลจาก NETPIE ไม่ได้ ลองใหม่อีกครั้ง")
            return
        if isinstance(data.get("manual"), str):
            for a in self.manual:
                self.manual[a] = data["manual"] == a
        await update.message.reply_text(format_today(data))

    async def cmd_week(self, update, context):
        if not self._mine(update):
            return
        if not (self.cfg.netpie_client_id and self.cfg.netpie_token):
            await update.message.reply_text("ยังไม่ได้ตั้ง NETPIE_BOT_CLIENT_ID / NETPIE_BOT_TOKEN ใน .env")
            return
        now = time.time()
        try:
            feed = await asyncio.to_thread(fetch_feed, self.cfg, now)
        except Exception as e:  # network / auth errors → tell the user, keep running
            log.warning("feed fetch failed: %s", e)
            await update.message.reply_text("⚠️ อ่านประวัติจาก NETPIE Feed ไม่ได้ ลองใหม่อีกครั้ง")
            return
        rows = week_totals(feed_to_events(feed), now)
        # Today: today_min in the Shadow also counts the activity still running, so prefer it
        from_shadow = False
        try:
            data = await asyncio.to_thread(fetch_shadow, self.cfg)
            today_min = data.get("today_min")
            if isinstance(today_min, dict) and data.get("day") == f"{rows[-1][0]:%Y-%m-%d}":
                rows[-1] = (rows[-1][0], {g: int(today_min.get(g, 0)) for g in GROUPS})
                from_shadow = True
        except Exception as e:
            log.info("shadow fetch for /week failed, today from Feed only: %s", e)
        await update.message.reply_text(format_week(rows, from_shadow))

    async def cmd_status(self, update, context):
        if not self._mine(update):
            return
        priv = {None: "ยังไม่ทราบ", True: "เปิด", False: "ปิด"}[self.private]
        await update.message.reply_text(
            f"Broker: {'✅ เชื่อมต่อ' if self.mqtt_ok else '❌ หลุด'}\nโหมดส่วนตัว: {priv}")

    async def _post_init(self, app):
        self.loop = asyncio.get_running_loop()
        await app.bot.set_my_commands([
            ("today", "สรุปเวลาวันนี้"), ("week", "สรุป 7 วัน"), ("private", "โหมดส่วนตัว on/off"),
            ("gym", "ออกกำลังกาย on/off"), ("class", "เรียน on/off"), ("status", "สถานะ"),
        ])

    def run(self):
        from telegram.ext import Application, CommandHandler
        self.app = Application.builder().token(self.cfg.token).post_init(self._post_init).build()
        for name, fn in [("start", self.cmd_help), ("help", self.cmd_help), ("private", self.cmd_private),
                         ("gym", self.cmd_gym), ("class", self.cmd_class), ("today", self.cmd_today),
                         ("week", self.cmd_week), ("status", self.cmd_status)]:
            self.app.add_handler(CommandHandler(name, fn))
        self.mqtt.connect_async(self.cfg.mqtt_host, self.cfg.mqtt_port, keepalive=60)
        self.mqtt.loop_start()
        try:
            self.app.run_polling()   # long polling
        finally:
            self.mqtt.loop_stop()
            self.mqtt.disconnect()


def main():
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(name)s: %(message)s")
    logging.getLogger("httpx").setLevel(logging.WARNING)   # do not log the token in request URLs
    DayDialBot(Config.load()).run()


if __name__ == "__main__":
    main()
