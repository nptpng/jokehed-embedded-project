# DayDial — การไหลของข้อมูล (Data flow)

อัปเดต 16 พ.ย. 2026 · ดูเป็นภาพได้ที่ Gantt (หัวข้อ "การไหลของข้อมูล") และ 3D explorer (ปุ่ม "Data flow")

```
 bed1 (ESP32)              cam1 (ESP32-CAM)             pc1 (PC script)
 vibration + IR + ปุ่ม      ภาพ JPEG ทุก 5 วินาที         หมวดของแอปเท่านั้น
      │ MQTT                     │ HTTP /capture (ในห้อง)        │ MQTT
      │ daydial/node/bed1        ▼                              │ daydial/pc/pc1
      │                   YOLOv8n บนโน้ตบุ๊ก                     │
      │                   ภาพ → labels แล้วลบภาพ                 │
      │                          │ daydial/node/cam1            │
      ▼                          ▼                              ▼
 ┌──────────────────── Mosquitto broker บนโน้ตบุ๊ก (MQTT) ────────────────────┐
                                 │
                                 ▼
               gw1 (ESP32 ในนาฬิกา) + LDR + ultrasonic ของตัวเอง
               กฎ + จับเวลา (4 ใน 5 ผลตรงกัน → เปลี่ยนกิจกรรม)
           ┌─────────────────────┼──────────────────────┐
           ▼                     ▼                      ▼
     Servo หน้าปัด         NETPIE (TLS)            Telegram bot
     หมุนทันที             @msg/daydial/event      daydial/gw/alert → มือถือ
                                 │                      │
                                 ▼                      │ /private
                           Dashboard                    └──► daydial/gw/cmd → gw1 (กล้องหยุด)
                           สรุปเวลาของแต่ละวัน
```

## ทีละขั้น

| # | ขั้น | ข้อมูล | ใครดูแล |
|---|---|---|---|
| 1 | bed1 → broker | `{"node_id":"bed1","seq","vib","on_bed","btn","ts"}` ทุก 5 วินาที | Mewatee |
| 2 | cam1 → โน้ตบุ๊ก | ภาพ JPEG ทาง HTTP `/capture` ภาพไม่ออกนอก Wi-Fi ของห้อง | Mewatee (บอร์ด) + Pornpipat (ตัวอ่าน) |
| 3 | YOLO → broker | `{"node_id":"cam1","seq","labels":[{"c","p"}],"ts"}` แล้วลบภาพทันที | Pornpipat (ตั้งแต่ 17 พ.ย.) |
| 4 | pc1 → broker | `{"node_id":"pc1","seq","category","ts"}` ห้ามส่งชื่อหน้าต่าง | Pornpipat |
| 5 | broker → gw1 | gw1 รับทุก topic แล้วรวมกับ `light` (LDR) และ `dist_cm` (ultrasonic) ของตัวเอง | Phonlaphat |
| 6 | gw1 ตัดสิน | กฎ + จับเวลา: เปลี่ยนกิจกรรมเมื่อ 4 ใน 5 ผลตรงกัน ไม่นับกิจกรรมที่สั้นกว่า 1 นาที | Pornpipat |
| 7a | gw1 → servo | หมุนเข็มไปกลุ่มของกิจกรรมทันที แล้วหยุด PWM หลัง 1 วินาที | Phonlaphat |
| 7b | gw1 → NETPIE | 1 event ต่อ 1 กิจกรรม `{"node_id":"gw1","activity","start","end"}` ผ่าน TLS ถ้าเน็ตหลุด เก็บใน LittleFS แล้วส่งทีหลัง | Phonlaphat |
| 7c | gw1 → Telegram | alert ไปที่ `daydial/gw/alert` แล้ว bot ส่งต่อไปที่มือถือ | Narawin |
| 8 | NETPIE → Dashboard | สรุปเวลาของ 6 กลุ่มในแต่ละวัน | Narawin |
| 9 | Telegram → gw1 | `/private` → `daydial/gw/cmd` → กล้องหยุด และนับเวลาเป็น "other" | Narawin + Phonlaphat |

## ถ้ามีส่วนไหนล้ม
- **โน้ตบุ๊กดับ:** YOLO, broker และ bot หยุด แต่ gw1 ยังหมุน servo ได้จาก LDR + ultrasonic และเก็บ event ไว้ (กิจกรรมที่โต๊ะเป็น "other / unknown")
- **เน็ตหลุด:** gw1 เก็บ event ใน LittleFS แล้วส่งตามลำดับเมื่อเน็ตกลับมา
- **bed1 หลุด:** bed1 ส่ง QoS 1 + retry และเก็บข้อความใน ring buffer ส่วน gw1 ดูเลข `seq` ที่ขาด

รายละเอียด format ทั้งหมด: `docs/message-format.md` (Pornpipat lock อ. 17 พ.ย.) และ `README.md` หัวข้อ Message formats
