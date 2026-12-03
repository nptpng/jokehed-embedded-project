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


if __name__ == "__main__":
    unittest.main()
