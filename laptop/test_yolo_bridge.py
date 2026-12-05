"""Unit tests for the pure logic of yolo_bridge.py (no camera, no YOLO, no broker).
Run: python -m unittest laptop/test_yolo_bridge.py
"""
import json
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import yolo_bridge as yb  # noqa: E402


class BestPerClassTest(unittest.TestCase):
    def test_keeps_highest_per_class_and_drops_low(self):
        dets = [(0, 0.91), (0, 0.60), (73, 0.77), (73, 0.40), (41, 0.49)]
        self.assertEqual(yb.best_per_class(dets, 0.5), [{"c": "person", "p": 0.91}, {"c": "book", "p": 0.77}])

    def test_ignores_classes_gw1_does_not_use(self):
        self.assertEqual(yb.best_per_class([(2, 0.99), (56, 0.95)], 0.5), [])   # car, chair

    def test_cell_phone_name_has_a_space(self):
        self.assertEqual(yb.best_per_class([(67, 0.8)], 0.5), [{"c": "cell phone", "p": 0.8}])

    def test_eight_classes_match_rules_cpp(self):
        self.assertEqual(sorted(yb.DAYDIAL_CLASSES.values()),
                         sorted(["person", "book", "keyboard", "mouse", "laptop", "cell phone", "cup", "bowl"]))


class PrivacyGateTest(unittest.TestCase):
    def test_closed_until_first_message(self):
        self.assertFalse(yb.PrivacyGate().camera_allowed())

    def test_open_only_when_private_false(self):
        g = yb.PrivacyGate()
        g.on_message(b'{"private":false,"src":"boot"}')
        self.assertTrue(g.camera_allowed())
        g.on_message(b'{"private":true,"src":"button"}')
        self.assertFalse(g.camera_allowed())

    def test_closes_when_mqtt_lost(self):
        g = yb.PrivacyGate()
        g.on_message(b'{"private":false}')
        g.lost()
        self.assertFalse(g.camera_allowed())

    def test_bad_json_keeps_gate_closed(self):
        g = yb.PrivacyGate()
        g.on_message(b"not json")
        self.assertFalse(g.camera_allowed())

    def test_missing_field_means_private(self):
        g = yb.PrivacyGate()
        g.on_message(b"{}")
        self.assertFalse(g.camera_allowed())


class EnvelopeTest(unittest.TestCase):
    def test_message_matches_spec(self):
        e = yb.Envelope()
        m = json.loads(yb.dumps(e.wrap({"labels": []}, ts=1794826800)))
        self.assertEqual((m["v"], m["node_id"], m["seq"], m["ts"], m["labels"]), (1, "cam1", 1, 1794826800, []))
        self.assertTrue(m["boot_id"].startswith("yolo-"))
        self.assertEqual(e.wrap({})["seq"], 2)


if __name__ == "__main__":
    unittest.main()
