# firmware/cam — cam1 (ESP32-CAM in the clock)

**Owner: Mewatee** (Pornpipat's `laptop/yolo_bridge.py` reads the frames; Phonlaphat can help with the ESP32 side)
Handoff: [`docs/handoff/01-mewatee-sensor-node.md`](../../docs/handoff/01-mewatee-sensor-node.md)

ESP32-CAM AI-Thinker + OV2640, flashed with the ESP32-CAM-MB board. Start from the Espressif `CameraWebServer`
example (cite it). VGA 640×480, JPEG quality ~12, fixed IP, `GET /capture` returns one JPEG. Power: USB through the MB board, from a port or charger that gives ≥ 1 A (no adapter).

## Put here
```
firmware/cam/
├── platformio.ini
├── src/main.cpp
└── README.md           this file + how to flash with the MB board (hold IO0 / BOOT, then RESET)
```

## Push plan
| When | Push |
|---|---|
| 19–24 Nov | `/capture` endpoint, fixed IP, flash steps |
| 28 Nov – 4 Dec | Bug fixes + watchdog |

Frames go only to the laptop inside the room network. Never push test photos.

## ใช้
1. `include/config.example.h` -> copy เป็น `include/config.h` ใส่ Wi-Fi 2.4 GHz + IP (ห้าม push config.h)
2. เสียบ ESP32-CAM บน ESP32-CAM-MB (กล้องหันขึ้น 5V ตรง 5V) -> micro-USB (สายส่งข้อมูล) เข้าคอม
   Device Manager ต้องเห็น `USB-SERIAL CH340 (COMx)`
3. VS Code + PlatformIO -> เปิดโฟลเดอร์นี้ -> กด IO0 ค้าง + กด RST -> ปล่อย -> Upload
4. เสร็จแล้วกด RST -> Serial Monitor 115200 -> `cam1 ready: http://192.168.1.50/capture`
5. เบราว์เซอร์ `http://<ip>/capture` = รูป 1 รูป  `/status` = frames rssi uptime
6. `pip install requests opencv-python numpy` -> `python laptop/test_capture.py <ip>` (ทุก5วิ)

## ปัญหา
- Failed to connect ตอน upload -> ทำข้อ 3 ใหม่ / เปลี่ยนสาย
- camera init fail -> สายแพกล้องหลวม เปิดล็อกแล้วเสียบใหม่
- รีเซ็ตเองบ่อย / Brownout -> ไฟไม่พอ ใช้ที่ชาร์จ >= 1 A สายสั้น
- ต่อ Wi-Fi ไม่ติด -> ESP32 ใช้ได้แค่ 2.4 GHz, IP ใน config ต้องวงเดียวกับ router
