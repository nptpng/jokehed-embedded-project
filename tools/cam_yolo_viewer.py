#!/usr/bin/env python3
"""
DayDial ESP32-CAM + YOLOv8n Object Detection Viewer
---------------------------------------------------
รับภาพจาก ESP32-CAM (ค่าเริ่มต้น http://192.168.117.187/)
รันโมเดล YOLOv8n (Pre-trained COCO) เฉพาะ 8 คลาสที่ใช้ในโปรเจค DayDial
แล้ววาดกรอบ Object Detection แสดงแบบเรียลไทม์ (ไม่บันทึกภาพลงดิสก์ตามกฎ Privacy)

ติดตั้งไลบรารีที่ต้องใช้:
    pip install ultralytics opencv-python requests

การใช้งาน:
    python tools/cam_yolo_viewer.py
    python tools/cam_yolo_viewer.py --url http://192.168.117.187/ --conf 0.5
    python tools/cam_yolo_viewer.py --all-classes   # แสดงทุกคลาสของ COCO (80 คลาส)
    python tools/cam_yolo_viewer.py --stream        # บังคับใช้ MJPEG stream (:81/stream)
"""

import argparse
import json
import time
from typing import Dict, List, Optional, Tuple
from urllib.parse import urlparse

import cv2
import numpy as np
import requests
import torch
from ultralytics import YOLO

# ── 8 คลาส COCO ที่ตรงกับ rules.h / rules.cpp ของ DayDial ──
DAYDIAL_COCO_CLASSES: Dict[int, str] = {
    0: "person",
    41: "cup",
    45: "bowl",
    63: "laptop",
    64: "mouse",
    66: "keyboard",
    67: "cell phone",
    73: "book",
}

# สีกรอบ BGR แยกตามกลุ่มกิจกรรม (ตรงโทนสีหน้าปัด DayDial)
CLASS_COLORS_BGR: Dict[str, Tuple[int, int, int]] = {
    "person":     (214, 168, 111),  # ฟ้าอ่อน
    "book":       (112, 130, 23),   # เขียว (study)
    "laptop":     (112, 130, 23),   # เขียว (study/computer)
    "keyboard":   (112, 130, 23),
    "mouse":      (112, 130, 23),
    "cell phone": (36, 123, 224),   # ส้ม (entertainment)
    "bowl":       (58, 190, 229),   # เหลือง (eating)
    "cup":        (58, 190, 229),
}
DEFAULT_COLOR_BGR = (200, 200, 200)


def infer_activity_preview(detected_classes: set) -> str:
    """เดากิจกรรมเบื้องต้นจากผลกล้อง (อิงกฎใน docs/rules.md)"""
    if "person" not in detected_classes:
        return "no_person"
    has_pc = bool(detected_classes & {"laptop", "keyboard", "mouse"})
    has_book = "book" in detected_classes
    if "bowl" in detected_classes or ("cup" in detected_classes and not has_pc and not has_book):
        return "eating"
    if has_book:
        return "reading"
    if has_pc:
        return "computer"
    if "cell phone" in detected_classes:
        return "phone"
    return "desk"


def probe_camera_endpoint(base_url: str, session: requests.Session, force_stream: bool) -> Tuple[str, str]:
    """
    ตรวจสอบ endpoint ของ ESP32-CAM อัตโนมัติ
    คืนค่า (mode, resolved_url) โดย mode คือ 'snapshot' หรือ 'stream'
    """
    base = base_url.rstrip("/")
    parsed = urlparse(base)
    host = parsed.hostname or "192.168.117.187"
    scheme = parsed.scheme or "http"
    stream_url = f"{scheme}://{host}:81/stream"

    if force_stream:
        return "stream", stream_url

    # ถ้าผู้ใช้ใส่ path เฉพาะมาอยู่แล้ว (เช่น /capture หรือ /stream)
    if parsed.path and parsed.path != "/":
        if "stream" in parsed.path.lower():
            return "stream", base
        return "snapshot", base

    # ลอง endpoint มาตรฐานของ ESP32-CAM CameraWebServer
    candidates = [
        f"{base}/capture",
        f"{base}/cam-hi.jpg",
        f"{base}/jpg",
        f"{base}/",
    ]
    for url in candidates:
        try:
            resp = session.get(url, timeout=3)
            ctype = resp.headers.get("Content-Type", "").lower()
            if resp.status_code == 200 and (
                "image/jpeg" in ctype or resp.content[:2] == b"\xff\xd8"
            ):
                print(f"[CAM] พบ JPEG snapshot endpoint: {url}")
                return "snapshot", url
        except requests.RequestException:
            continue

    print(f"[CAM] ไม่พบ /capture JPEG ลองใช้ MJPEG stream: {stream_url}")
    return "stream", stream_url


def fetch_snapshot(url: str, session: requests.Session, timeout: float = 4.0) -> Optional[np.ndarray]:
    """ดึงภาพ JPEG 1 เฟรมเข้า RAM แล้วแปลงเป็น OpenCV BGR image (ไม่ลงดิสก์)"""
    try:
        resp = session.get(url, timeout=timeout)
        if resp.status_code != 200 or not resp.content:
            return None
        arr = np.frombuffer(resp.content, dtype=np.uint8)
        frame = cv2.imdecode(arr, cv2.IMREAD_COLOR)
        return frame
    except requests.RequestException as exc:
        print(f"[CAM] ดึงภาพไม่สำเร็จ: {exc}")
        return None


def draw_detections(
    frame: np.ndarray,
    detections: List[dict],
    infer_ms: float,
    fps: float,
    activity_hint: str,
    device_label: str = "CPU",
) -> np.ndarray:
    """วาดกรอบ Bounding Box, ชื่อคลาส + ความมั่นใจ และแถบสถานะบนภาพ"""
    out = frame.copy()
    h, w = out.shape[:2]

    for det in detections:
        x1, y1, x2, y2 = det["box"]
        cls_name = det["c"]
        conf = det["p"]
        color = CLASS_COLORS_BGR.get(cls_name, DEFAULT_COLOR_BGR)

        # วาดกรอบวัตถุ
        cv2.rectangle(out, (x1, y1), (x2, y2), color, 2)

        # ป้ายชื่อ + คะแนนความมั่นใจ
        label = f"{cls_name} {conf:.2f}"
        (tw, th), baseline = cv2.getTextSize(label, cv2.FONT_HERSHEY_SIMPLEX, 0.55, 2)
        ty1 = max(y1 - th - baseline - 6, 0)
        ty2 = ty1 + th + baseline + 6
        cv2.rectangle(out, (x1, ty1), (x1 + tw + 8, ty2), color, -1)
        cv2.putText(
            out,
            label,
            (x1 + 4, ty2 - baseline - 3),
            cv2.FONT_HERSHEY_SIMPLEX,
            0.55,
            (0, 0, 0),
            2,
            cv2.LINE_AA,
        )

    # แถบข้อมูลด้านบน (HUD)
    hud_text = (
        f"YOLOv8n [{device_label}] | {infer_ms:.0f} ms | {fps:.1f} FPS | "
        f"Objects: {len(detections)} | Hint: {activity_hint}"
    )
    cv2.rectangle(out, (0, 0), (w, 30), (25, 25, 25), -1)
    cv2.putText(
        out,
        hud_text,
        (10, 21),
        cv2.FONT_HERSHEY_SIMPLEX,
        0.55,
        (255, 255, 255),
        1,
        cv2.LINE_AA,
    )
    return out


def setup_mqtt(host: str, port: int, user: str, password: str):
    """เชื่อมต่อ Mosquitto (เฉพาะเมื่อผู้ใช้เปิด --mqtt)"""
    import paho.mqtt.client as mqtt

    try:
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="cam1-yolo-viewer")
    except AttributeError:
        client = mqtt.Client(client_id="cam1-yolo-viewer")
    if user:
        client.username_pw_set(user, password)
    client.connect(host, port, keepalive=30)
    client.loop_start()
    print(f"[MQTT] เชื่อมต่อ broker {host}:{port} สำเร็จ")
    return client


def main() -> None:
    parser = argparse.ArgumentParser(description="DayDial ESP32-CAM + YOLOv8n Object Detection Viewer")
    parser.add_argument("--url", default="http://192.168.117.187/", help="IP/URL ของ ESP32-CAM")
    parser.add_argument("--model", default="yolov8n.pt", help="โมเดล YOLO (ค่าเริ่มต้น: yolov8n.pt)")
    parser.add_argument("--conf", type=float, default=0.5, help="ค่าความมั่นใจขั้นต่ำ (ค่าเริ่มต้น: 0.5)")
    parser.add_argument("--imgsz", type=int, default=640, help="ขนาดภาพสำหรับ YOLO (ค่าเริ่มต้น: 640)")
    parser.add_argument("--device", default="auto", help="อุปกรณ์รัน YOLO: auto, 0 (GPU), หรือ cpu")
    parser.add_argument("--all-classes", action="store_true", help="ตรวจจับครบทั้ง 80 คลาสของ COCO")
    parser.add_argument("--stream", action="store_true", help="บังคับอ่านจาก MJPEG :81/stream")
    # ตัวเลือกส่ง MQTT เข้า daydial/node/cam1 (ปิดไว้เป็นค่าเริ่มต้น)
    parser.add_argument("--mqtt", action="store_true", help="ส่งผล labels ขึ้น MQTT topic daydial/node/cam1 ทุก 5 วิ")
    parser.add_argument("--mqtt-host", default="localhost", help="IP ของ Mosquitto broker")
    parser.add_argument("--mqtt-port", type=int, default=1883, help="พอร์ตของ Mosquitto broker")
    parser.add_argument("--mqtt-user", default="", help="MQTT username")
    parser.add_argument("--mqtt-pass", default="", help="MQTT password")
    args = parser.parse_args()

    if args.device == "auto":
        device = "0" if torch.cuda.is_available() else "cpu"
    else:
        device = args.device
    device_label = f"GPU: {torch.cuda.get_device_name(0)}" if device != "cpu" and torch.cuda.is_available() else "CPU"

    print(f"[YOLO] กำลังโหลดโมเดล {args.model} บน {device_label} ...")
    model = YOLO(args.model)
    target_classes = None if args.all_classes else list(DAYDIAL_COCO_CLASSES.keys())

    session = requests.Session()
    mode, cam_url = probe_camera_endpoint(args.url, session, args.stream)

    cap: Optional[cv2.VideoCapture] = None
    if mode == "stream":
        cap = cv2.VideoCapture(cam_url)
        if not cap.isOpened():
            print(f"[ERR] เปิด stream ไม่ได้: {cam_url}")
            return

    mqtt_client = None
    if args.mqtt:
        mqtt_client = setup_mqtt(args.mqtt_host, args.mqtt_port, args.mqtt_user, args.mqtt_pass)

    window_name = "DayDial - ESP32-CAM YOLOv8n (กด q เพื่อออก)"
    seq = 0
    last_mqtt_pub = 0.0
    prev_time = time.perf_counter()
    fps = 0.0

    print("[INFO] เริ่มตรวจจับวัตถุแล้ว — กด 'q' หรือ ESC บนหน้าต่างภาพเพื่อออก")

    try:
        while True:
            # 1. รับภาพจาก ESP32-CAM
            if mode == "snapshot":
                frame = fetch_snapshot(cam_url, session)
                if frame is None:
                    time.sleep(0.5)
                    continue
            else:
                assert cap is not None
                ok, frame = cap.read()
                if not ok or frame is None:
                    print("[CAM] stream ขาด กำลังเชื่อมต่อใหม่...")
                    cap.release()
                    time.sleep(1.0)
                    cap = cv2.VideoCapture(cam_url)
                    continue

            # 2. รัน YOLOv8n
            t0 = time.perf_counter()
            results = model.predict(
                source=frame,
                conf=args.conf,
                imgsz=args.imgsz,
                classes=target_classes,
                device=device,
                verbose=False,
            )
            infer_ms = (time.perf_counter() - t0) * 1000.0

            # 3. แปลงผลลัพธ์
            detections: List[dict] = []
            detected_names = set()
            r0 = results[0]
            if r0.boxes is not None:
                for box in r0.boxes:
                    cls_id = int(box.cls[0].item())
                    conf = float(box.conf[0].item())
                    cls_name = model.names[cls_id]
                    x1, y1, x2, y2 = map(int, box.xyxy[0].tolist())
                    detections.append({
                        "c": cls_name,
                        "p": round(conf, 2),
                        "box": (x1, y1, x2, y2),
                    })
                    detected_names.add(cls_name)

            # คำนวณ FPS
            now_perf = time.perf_counter()
            dt = max(now_perf - prev_time, 1e-6)
            fps = 0.8 * fps + 0.2 * (1.0 / dt) if fps > 0 else (1.0 / dt)
            prev_time = now_perf

            activity_hint = infer_activity_preview(detected_names)

            # 4. (Optional) ส่ง MQTT เข้า daydial/node/cam1 ทุก 5 วิ ตามสเปก DayDial
            if mqtt_client is not None and (time.time() - last_mqtt_pub >= 5.0):
                last_mqtt_pub = time.time()
                seq += 1
                payload = {
                    "node_id": "cam1",
                    "seq": seq,
                    "labels": [{"c": d["c"], "p": d["p"]} for d in detections],
                    "ts": int(time.time()),
                }
                mqtt_client.publish("daydial/node/cam1", json.dumps(payload), qos=1)
                print(f"[MQTT] cam1 seq={seq} -> {payload['labels']}")

            # 5. วาดกรอบและแสดงผล (ภาพอยู่ใน RAM เท่านั้น ไม่บันทึกไฟล์)
            vis = draw_detections(frame, detections, infer_ms, fps, activity_hint, device_label)
            cv2.imshow(window_name, vis)

            key = cv2.waitKey(1) & 0xFF
            if key in (ord("q"), 27):  # q หรือ ESC
                break

            # ลบตัวแปรภาพทันทีเพื่อประหยัด RAM
            del frame, vis

    except KeyboardInterrupt:
        print("\n[INFO] หยุดการทำงานด้วย Ctrl+C")
    finally:
        if cap is not None:
            cap.release()
        if mqtt_client is not None:
            mqtt_client.loop_stop()
            mqtt_client.disconnect()
        session.close()
        cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
