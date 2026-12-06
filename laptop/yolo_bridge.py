#!/usr/bin/env python3
"""
laptop/yolo_bridge.py — cam1 frames -> YOLOv8n -> labels on MQTT (owner: Pornpipat)

Every 5 s:
  1. GET one JPEG from cam1  (CAM_URL, for example http://192.168.1.50/capture)
  2. YOLOv8n, pre-trained on COCO (Ultralytics), conf >= 0.5, only the 8 DayDial classes
  3. publish to daydial/node/cam1 (QoS 1):
     {"v":1,"node_id":"cam1","boot_id":"yolo-xxxx","seq":81,"ts":1794826800,
      "labels":[{"c":"person","p":0.92},{"c":"book","p":0.83}]}
     (highest confidence per class; [] = frame OK but nothing found)
  4. delete the frame (it stays in memory only, never saved to disk)

Privacy (docs/message-format.md section 4):
  * subscribe daydial/gw/privacy (retained, sent by gw1)
  * do NOT take any frame until the first privacy message arrives
  * private=true  -> stop calling /capture at once, send nothing
  * MQTT lost     -> privacy state unknown again -> stop until gw1's retained message comes back
Camera offline -> send nothing (gw1 marks cam1 stale after 15 s).

Settings come from laptop/.env, then the repo-root .env (never push .env):
  CAM_URL, MQTT_HOST, MQTT_PORT, MQTT_USER, MQTT_PASSWORD
  optional: YOLO_MODEL (yolov8s.pt), YOLO_CONF (0.35), YOLO_PERIOD_S (5), YOLO_IMGSZ (640)

Run:
  pip install -r laptop/requirements.txt
  python laptop/yolo_bridge.py                       # normal use
  python laptop/yolo_bridge.py --image desk.jpg      # one local test image, print labels, no MQTT
  python laptop/yolo_bridge.py --log-csv yolo_times.csv   # also save inference time per frame (metric M-g)

Cite in the report: Ultralytics YOLOv8 (pre-trained on COCO), https://docs.ultralytics.com
"""
from __future__ import annotations

import argparse
import csv
import json
import logging
import os
import secrets
import threading
import time
from pathlib import Path
from typing import Iterable, Optional

TOPIC_CAM1 = "daydial/node/cam1"
TOPIC_PRIVACY = "daydial/gw/privacy"

# COCO class id -> name. These are the only classes rules.cpp on gw1 reads (labelBit()).
DAYDIAL_CLASSES = {
    0: "person",
    41: "cup",
    45: "bowl",
    63: "laptop",
    64: "mouse",
    66: "keyboard",
    67: "cell phone",
    73: "book",
}

log = logging.getLogger("daydial.yolo")


# ════════════════════ pure logic (unit-tested in test_yolo_bridge.py) ════════════════════
def best_per_class(detections: Iterable[tuple[int, float]], conf_min: float) -> list[dict]:
    """[(class_id, confidence), ...] -> [{"c": name, "p": 0.92}, ...]
    Keeps only DayDial classes with p >= conf_min, the highest p per class, sorted by p (high first)."""
    best: dict[str, float] = {}
    for cls_id, p in detections:
        name = DAYDIAL_CLASSES.get(int(cls_id))
        if name is None or p < conf_min:
            continue
        if p > best.get(name, -1.0):
            best[name] = float(p)
    return [{"c": c, "p": round(p, 2)} for c, p in sorted(best.items(), key=lambda kv: -kv[1])]


class Envelope:
    """v / node_id / boot_id / seq / ts (message-format section 2). node_id stays "cam1" = source of the frames."""

    def __init__(self, node_id: str = "cam1", prefix: str = "yolo"):
        self.node_id = node_id
        self.boot_id = f"{prefix}-{secrets.token_hex(2)}"
        self.seq = 0

    def wrap(self, body: dict, ts: Optional[int] = None) -> dict:
        self.seq += 1
        return {"v": 1, "node_id": self.node_id, "boot_id": self.boot_id,
                "seq": self.seq, "ts": int(ts if ts is not None else time.time()), **body}


class PrivacyGate:
    """Camera may run only when gw1 said private=false. Unknown (no message yet / MQTT lost) = closed."""

    def __init__(self):
        self._lock = threading.Lock()
        self.known = False
        self.private = True

    def on_message(self, payload: bytes) -> None:
        try:
            msg = json.loads(payload.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError):
            log.warning("bad JSON on %s, ignored", TOPIC_PRIVACY)
            return
        with self._lock:
            self.private = bool(msg.get("private", True))
            self.known = True
        log.info("privacy: private=%s (src=%s)", self.private, msg.get("src"))

    def lost(self) -> None:
        with self._lock:
            self.known = False

    def camera_allowed(self) -> bool:
        with self._lock:
            return self.known and not self.private


def dumps(o: dict) -> str:
    return json.dumps(o, separators=(",", ":"), ensure_ascii=False)


# ════════════════════ config ════════════════════
def load_env() -> None:
    try:
        from dotenv import load_dotenv
    except ImportError:
        return
    here = Path(__file__).resolve().parent
    load_dotenv(here / ".env")           # laptop/.env first
    load_dotenv(here.parent / ".env")    # then repo-root .env (does not override)


def env(name: str, default: str = "") -> str:
    return os.getenv(name, default).strip()


# ════════════════════ camera + YOLO ════════════════════
def grab_frame(url: str, timeout: float = 4.0):
    """One JPEG from cam1 -> BGR image in memory. None if the camera does not answer."""
    import cv2
    import numpy as np
    import requests
    try:
        r = requests.get(url, timeout=timeout)
        r.raise_for_status()
    except requests.RequestException as e:
        log.warning("cam1 not reachable: %s", e.__class__.__name__)
        return None
    img = cv2.imdecode(np.frombuffer(r.content, np.uint8), cv2.IMREAD_COLOR)
    if img is None:
        log.warning("cam1 sent a bad JPEG (%d bytes)", len(r.content))
    return img


class Detector:
    def __init__(self, model_path: str, conf: float, imgsz: int):
        from ultralytics import YOLO
        self.model = YOLO(model_path)        # the model file downloads by itself the first time
        self.conf = conf
        self.imgsz = imgsz
        self.classes = list(DAYDIAL_CLASSES)

    def __call__(self, img) -> tuple[list[dict], float]:
        t0 = time.perf_counter()
        r = self.model.predict(img, conf=self.conf, classes=self.classes, imgsz=self.imgsz, verbose=False)[0]
        ms = (time.perf_counter() - t0) * 1000
        dets = [(int(c), float(p)) for c, p in zip(r.boxes.cls.tolist(), r.boxes.conf.tolist())]
        return best_per_class(dets, self.conf), ms


# ════════════════════ MQTT ════════════════════
def make_mqtt(gate: PrivacyGate, client_id: str):
    import paho.mqtt.client as mqtt
    c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=client_id)
    user = env("MQTT_USER")
    if user:
        c.username_pw_set(user, env("MQTT_PASSWORD"))

    def on_connect(client, userdata, flags, reason_code, properties):
        log.info("MQTT connect: %s", reason_code)
        if not reason_code.is_failure:
            client.subscribe(TOPIC_PRIVACY, qos=1)   # retained -> gw1's state arrives at once

    def on_disconnect(client, userdata, flags, reason_code, properties):
        gate.lost()
        log.warning("MQTT lost (%s): camera stops until the privacy state comes back", reason_code)

    def on_message(client, userdata, m):
        if m.topic == TOPIC_PRIVACY:
            gate.on_message(m.payload)

    c.on_connect, c.on_disconnect, c.on_message = on_connect, on_disconnect, on_message
    c.reconnect_delay_set(min_delay=1, max_delay=30)
    return c


# ════════════════════ main loop ════════════════════
def run(args) -> None:
    load_env()
    cam_url = env("CAM_URL")
    if not cam_url:
        raise SystemExit("Set CAM_URL in laptop/.env (for example CAM_URL=http://192.168.1.50/capture)")
    period = float(env("YOLO_PERIOD_S", "5"))
    detector = Detector(env("YOLO_MODEL", "yolov8s.pt"), float(env("YOLO_CONF", "0.35")), int(env("YOLO_IMGSZ", "640")))

    gate = PrivacyGate()
    envelope = Envelope()
    client = make_mqtt(gate, envelope.boot_id)
    client.connect_async(env("MQTT_HOST", "127.0.0.1"), int(env("MQTT_PORT", "1883")), keepalive=30)
    client.loop_start()

    csv_file = open(args.log_csv, "a", newline="", encoding="utf-8") if args.log_csv else None
    writer = csv.writer(csv_file) if csv_file else None
    if writer and csv_file.tell() == 0:
        writer.writerow(["ts", "infer_ms", "n_labels"])   # numbers only, no image, no labels

    log.info("yolo_bridge %s: %s every %.0f s -> %s", envelope.boot_id, cam_url, period, TOPIC_CAM1)
    last_wait_log = 0.0
    try:
        while True:
            t0 = time.time()
            if not gate.camera_allowed():
                if t0 - last_wait_log > 30:
                    last_wait_log = t0
                    log.info("camera off: %s", "private mode" if gate.known else "waiting for daydial/gw/privacy")
            elif not client.is_connected():
                pass                                   # gate closes on disconnect; this is a short race only
            else:
                img = grab_frame(cam_url)
                if img is not None:
                    labels, ms = detector(img)
                    del img                            # frame deleted at once, never saved
                    if gate.camera_allowed():          # private may have turned on during inference
                        msg = envelope.wrap({"labels": labels})
                        client.publish(TOPIC_CAM1, dumps(msg), qos=1)
                        log.info("seq=%d %s (%.0f ms)", msg["seq"], [l["c"] for l in labels] or "[]", ms)
                        if writer:
                            writer.writerow([msg["ts"], round(ms, 1), len(labels)])
                            csv_file.flush()
            time.sleep(max(0.0, period - (time.time() - t0)))
    except KeyboardInterrupt:
        log.info("stopped")
    finally:
        client.loop_stop()
        client.disconnect()
        if csv_file:
            csv_file.close()


def test_image(path: str) -> None:
    """Run YOLO on one local image and print the JSON labels (no camera, no MQTT)."""
    import cv2
    load_env()
    img = cv2.imread(path)
    if img is None:
        raise SystemExit(f"Cannot read {path}")
    detector = Detector(env("YOLO_MODEL", "yolov8s.pt"), float(env("YOLO_CONF", "0.35")), int(env("YOLO_IMGSZ", "640")))
    labels, ms = detector(img)
    print(dumps({"labels": labels}), f"({ms:.0f} ms)")


def main() -> None:
    ap = argparse.ArgumentParser(description="cam1 -> YOLOv8n -> daydial/node/cam1")
    ap.add_argument("--image", help="test one local image, print labels, no MQTT")
    ap.add_argument("--log-csv", help="append inference time per frame to this CSV (numbers only)")
    args = ap.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    if args.image:
        test_image(args.image)
    else:
        run(args)


if __name__ == "__main__":
    main()
