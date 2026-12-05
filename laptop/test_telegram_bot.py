"""Unit tests for the pure logic of telegram_bot.py (no Telegram, no broker, no network).
Run: python -m unittest laptop/test_telegram_bot.py
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import telegram_bot as tb  # noqa: E402

NOW = 1_794_826_800


def alert(kind="sitting_too_long", seq=1, ts=NOW, boot="gw-a010"):
    return {"v": 1, "node_id": "gw1", "boot_id": boot, "seq": seq, "ts": ts,
            "alert": kind, "activity": "work", "duration_s": 3600}


class AlertFilterTest(unittest.TestCase):
    def test_first_alert_is_sent(self):
        self.assertEqual(tb.AlertFilter().should_send(alert(), NOW), (True, "ok"))

    def test_duplicate_is_dropped(self):
        f = tb.AlertFilter()
        f.should_send(alert(seq=5), NOW)
        self.assertEqual(f.should_send(alert(seq=5), NOW + 1)[1], "duplicate")

    def test_cooldown_per_type(self):
        f = tb.AlertFilter()
        f.should_send(alert(seq=1), NOW)
        self.assertEqual(f.should_send(alert(seq=2, ts=NOW + 60), NOW + 60)[1], "cool-down")
        # another type is not blocked
        self.assertTrue(f.should_send(alert("too_dark_reading", seq=3, ts=NOW + 60), NOW + 60)[0])
        # after 30 min the same type goes again
        self.assertTrue(f.should_send(alert(seq=4, ts=NOW + 1801), NOW + 1801)[0])

    def test_old_alert_is_dropped(self):
        self.assertEqual(tb.AlertFilter().should_send(alert(ts=NOW - 601), NOW)[1], "too old")


class FormatTest(unittest.TestCase):
    def test_minutes(self):
        self.assertEqual(tb.fmt_minutes(0), "0 นาที")
        self.assertEqual(tb.fmt_minutes(60), "1 ชม.")
        self.assertEqual(tb.fmt_minutes(95), "1 ชม. 35 นาที")

    def test_alert_text(self):
        self.assertIn("1 ชม.", tb.format_alert(alert()))
        self.assertIn("เล่นเกม", tb.format_alert({"alert": "entertainment_too_long",
                                                    "activity": "game", "duration_s": 5400}))
        self.assertIn("unknown_x", tb.format_alert({"alert": "unknown_x"}))

    def test_today_text(self):
        txt = tb.format_today({"day": "2026-12-03", "activity": "reading", "private": False,
                               "today_min": {"sleep": 420, "study": 180, "other": 0}})
        self.assertIn("2026-12-03", txt)
        self.assertIn("อ่านหนังสือ", txt)
        self.assertIn("7 ชม.", txt)
        for g in tb.GROUPS:
            self.assertIn(tb.GROUP_TH[g], txt)

    def test_today_empty(self):
        self.assertIn("0 นาที", tb.format_today({}))


class CommandTest(unittest.TestCase):
    def test_on_off(self):
        self.assertTrue(tb.parse_on_off(["on"], False))
        self.assertFalse(tb.parse_on_off(["ปิด"], True))
        self.assertTrue(tb.parse_on_off([], False))     # toggle
        self.assertTrue(tb.parse_on_off([], None))      # unknown → turn on
        self.assertIsNone(tb.parse_on_off(["maybe"], True))

    def test_envelope(self):
        e = tb.Envelope()
        a, b = e.wrap({"cmd": "private", "on": True}), e.wrap({"cmd": "private", "on": False})
        self.assertEqual((a["v"], a["node_id"], a["seq"], b["seq"]), (1, "bot1", 1, 2))
        self.assertTrue(a["boot_id"].startswith("bot-"))
        self.assertEqual(a["cmd"], "private")


# Fri 4 Dec 2026 20:00 Thai time
MIDNIGHT_4DEC = 1_796_317_200              # Thai midnight 4 Dec 2026 (= 3 Dec 17:00 UTC)
WEEK_NOW = MIDNIGHT_4DEC + 20 * 3600


def feed(events):
    """Mock Feed reply in KairosDB form: one series per datatag, joined by timestamp."""
    series = {a: [] for a in tb.FEED_ATTRS.values()}
    for ev in events:
        ts = ev.pop("_ts", ev["end"]) * 1000
        for k, attr in tb.FEED_ATTRS.items():
            if k in ev:
                series[attr].append([ts, ev[k]])
    return {"queries": [{"sample_size": 0, "results": [
        {"name": "gw1", "group_by": [{"name": "tag", "tags": ["attr"], "group": {"attr": a}}],
         "tags": {"attr": [a]}, "values": v} for a, v in series.items()]}]}


def ev(group, start, end, no, rev=1, ts=None):
    d = {"group_code": tb.GROUPS.index(group), "start": start, "end": end, "event_no": no, "event_rev": rev}
    if ts:
        d["_ts"] = ts
    return d


class WeekTest(unittest.TestCase):
    def test_now_is_4_dec(self):
        self.assertEqual(str(tb.week_days(WEEK_NOW)[-1]), "2026-12-04")
        self.assertEqual(str(tb.week_days(WEEK_NOW)[0]), "2026-11-28")

    def test_totals_and_midnight_split(self):
        m = MIDNIGHT_4DEC
        events = tb.feed_to_events(feed([
            ev("sleep", m - 2 * 3600, m + 6 * 3600, 1),          # 22:00 3 Dec → 06:00 4 Dec
            ev("study", m + 9 * 3600, m + 11 * 3600, 2),         # 2 h on 4 Dec
            ev("study", m + 9 * 3600, m + 11 * 3600, 2),         # QoS 1 duplicate
            ev("entertainment", m - 30 * 86400, m - 30 * 86400 + 600, 3),   # too old, ignored
        ]))
        rows = dict(tb.week_totals(events, WEEK_NOW))
        days = list(rows)
        self.assertEqual(rows[days[-2]]["sleep"], 120)
        self.assertEqual(rows[days[-1]]["sleep"], 360)
        self.assertEqual(rows[days[-1]]["study"], 120)
        self.assertEqual(sum(rows[days[0]].values()), 0)

    def test_highest_rev_wins(self):
        m = MIDNIGHT_4DEC
        events = tb.feed_to_events(feed([
            ev("other", m + 3600, m + 7200, 5),
            ev("other", m + 3600, m + 5400, 5, rev=2, ts=m + 8000),   # sleep backdate cut it to 30 min
        ]))
        self.assertEqual(tb.week_totals(events, WEEK_NOW)[-1][1]["other"], 30)

    def test_format(self):
        m = MIDNIGHT_4DEC
        rows = tb.week_totals(tb.feed_to_events(feed([ev("sleep", m - 3600, m + 7 * 3600, 1)])), WEEK_NOW)
        txt = tb.format_week(rows, today_from_shadow=True)
        self.assertIn("28/11 – 04/12", txt)
        self.assertIn("ศ. 04/12", txt)
        self.assertIn("ไม่มีข้อมูล", txt)
        self.assertIn("8 ชม.", txt)            # 7-day sleep total
        self.assertIn("gw1", txt)

    def test_query_window(self):
        q = tb.feed_query("gw1-id", WEEK_NOW)
        self.assertEqual(q["start_absolute"], (MIDNIGHT_4DEC - 6 * 86400) * 1000)
        self.assertEqual(q["metrics"][0]["name"], "gw1-id")

    def test_empty_feed(self):
        self.assertEqual(tb.feed_to_events({}), [])
        self.assertIn("ไม่มีข้อมูล", tb.format_week(tb.week_totals([], WEEK_NOW)))


if __name__ == "__main__":
    unittest.main()
