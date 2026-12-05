"""Unit tests for the pure logic of pc_watcher.py (no window, no ping, no broker).
Run: python -m unittest tools/test_pc_watcher.py
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pc_watcher as pw  # noqa: E402


class CategorizeTest(unittest.TestCase):
    def test_apps_by_process(self):
        cases = {
            ("Code.exe", "main.cpp - jokehed - Visual Studio Code"): "work",
            ("Zoom.exe", "Zoom Meeting"): "class",
            ("Discord.exe", "#general"): "social",
            ("RobloxPlayerBeta.exe", "Roblox"): "game",
            ("vlc.exe", "movie.mkv"): "video",
        }
        for (proc, title), want in cases.items():
            self.assertEqual(pw.categorize(proc, title), want, proc)

    def test_browser_uses_tab_title(self):
        cases = {
            "Lecture 5 - YouTube - Google Chrome": "video",
            "myCourseVille - 2110356 - Google Chrome": "class",
            "Instagram - Google Chrome": "social",
            "Overleaf report - Google Chrome": "work",
            "New Tab - Google Chrome": "other",
        }
        for title, want in cases.items():
            self.assertEqual(pw.categorize("chrome.exe", title), want, title)

    def test_no_false_social_from_normal_words(self):
        self.assertEqual(pw.categorize("chrome.exe", "Project deadline online form - Google Chrome"), "other")

    def test_javaw_is_game_only_for_minecraft(self):
        self.assertEqual(pw.categorize("javaw.exe", "Minecraft 1.21"), "game")
        self.assertEqual(pw.categorize("javaw.exe", "Some Java tool"), "other")

    def test_empty_is_other(self):
        self.assertEqual(pw.categorize("", ""), "other")

    def test_result_is_always_a_valid_category(self):
        self.assertIn(pw.categorize("x.exe", "anything"), pw.CATEGORIES)


class IdleTest(unittest.TestCase):
    def test_idle_becomes_other_except_video(self):
        self.assertEqual(pw.apply_idle("work", 700), "other")
        self.assertEqual(pw.apply_idle("video", 700), "video")
        self.assertEqual(pw.apply_idle("work", 30), "work")
        self.assertEqual(pw.apply_idle("game", None), "game")


class PhoneStateTest(unittest.TestCase):
    def test_null_before_first_result(self):
        self.assertEqual(pw.PhoneState().fields(100),
                         {"phone_reachable": None, "phone_checked_ts": None, "phone_missing_s": None})

    def test_missing_time_counts_from_first_failure(self):
        p = pw.PhoneState()
        p.update(True, 1000)
        self.assertEqual(p.fields(1000)["phone_missing_s"], 0)
        p.update(False, 1060)
        p.update(False, 1120)
        f = p.fields(1700)
        self.assertEqual((f["phone_reachable"], f["phone_checked_ts"], f["phone_missing_s"]), (False, 1120, 640))

    def test_back_home_resets(self):
        p = pw.PhoneState()
        p.update(False, 0)
        p.update(True, 900)
        self.assertEqual(p.fields(950)["phone_missing_s"], 0)

    def test_checker_offline_gives_null_not_missing(self):
        p = pw.PhoneState()
        p.update(False, 0)
        p.update(None, 700)
        self.assertIsNone(p.fields(800)["phone_missing_s"])


class EnvelopeTest(unittest.TestCase):
    def test_pc1_envelope(self):
        m = pw.Envelope().wrap({"category": "work"}, ts=5)
        self.assertEqual((m["v"], m["node_id"], m["seq"], m["ts"], m["category"]), (1, "pc1", 1, 5, "work"))
        self.assertTrue(m["boot_id"].startswith("pc-"))


if __name__ == "__main__":
    unittest.main()
