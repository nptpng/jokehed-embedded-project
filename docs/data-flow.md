# DayDial — การไหลของข้อมูล (Data flow)

อัปเดต 19 พ.ย. 2026 · **bed1 → gw1 เปลี่ยนเป็น ESP-NOW แล้ว** (ไม่ผ่านโน้ตบุ๊ก) · ดูเป็นภาพได้ที่ Gantt และ 3D explorer

```
 bed1 (ESP32)                                cam1 (ESP32-CAM)             pc1 (PC script)
 vibration + IR + ปุ่ม                        ภาพ JPEG ทุก 5 วินาที         หมวดของแอปเท่านั้น
      │ ESP-NOW (วิทยุตรง ESP32 → ESP32           │ HTTP /capture (ในห้อง)        │ MQTT daydial/pc/pc1
      │ เข้ารหัส + ACK + retry + backlog)         ▼                              │
      │                                    YOLOv8n บนโน้ตบุ๊ก                     │
      │                                    ภาพ → labels แล้วลบภาพ                 │
      │                                          │ MQTT daydial/node/cam1        │
      │                                          ▼                              ▼
      │                            ┌──── Mosquitto broker บนโน้ตบุ๊ก (MQTT) ─────┘
      ▼                            ▼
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

| # | ขั้น | ข้อมูล | ใครดูแล | สถานะ 19 พ.ย. |
|---|---|---|---|---|
| 1 | bed1 → gw1 (ESP-NOW) | `{"node_id":"bed1","boot_id","seq","ts","vib","vib_window_s","on_bed","btn","shower_on"}` ทุก 5 วินาที และทันทีเมื่อ IR เปลี่ยน / กดปุ่ม · gw1 ตอบ ACK ภายใน 500 ms ถ้าไม่ได้ ACK bed1 ส่งซ้ำและเก็บ backlog | Mewatee (bed1) + Phonlaphat (gw1) | ✅ |
| 2 | cam1 → โน้ตบุ๊ก | ภาพ JPEG ทาง HTTP `/capture` ภาพไม่ออกนอก Wi-Fi ของห้อง | Mewatee (บอร์ด) + Pornpipat (ตัวอ่าน) | ⏳ |
| 3 | YOLO → broker | `{"node_id":"cam1","seq","labels":[{"c","p"}],"ts"}` แล้วลบภาพทันที | Pornpipat | ⏳ |
| 4 | pc1 → broker | `{"node_id":"pc1","seq","category","ts"}` ห้ามส่งชื่อหน้าต่าง | Pornpipat | ⏳ |
| 5 | broker → gw1 | gw1 รับ cam1 / pc1 / cmd แล้วรวมกับ bed1 (ESP-NOW) และ `light` (LDR) `dist_cm` (ultrasonic) ของตัวเอง | Phonlaphat | ⏳ |
| 6 | gw1 ตัดสิน | กฎ + จับเวลา (`rules.*`): เปลี่ยนกิจกรรมเมื่อ 4 ใน 5 ผลตรงกัน ไม่นับกิจกรรมที่สั้นกว่า 1 นาที | Pornpipat | ⏳ code merged |
| 7a | gw1 → servo | หมุนเข็มไปกลุ่มของกิจกรรมทันที แล้วหยุด PWM หลัง 1 วินาที | Phonlaphat | ⏳ |
| 7b | gw1 → NETPIE | raw data ใน shadow ✅ · event 1 รายการต่อ 1 กิจกรรม `{"node_id":"gw1","activity","start","end"}` ผ่าน TLS ถ้าเน็ตหลุด เก็บใน LittleFS | Phonlaphat | ✅ raw / ⏳ event |
| 7c | gw1 → Telegram | alert ไปที่ `daydial/gw/alert` แล้ว bot ส่งต่อไปที่มือถือ | Narawin | ⏳ |
| 8 | NETPIE → Dashboard | ตอนนี้แสดง raw data · ต่อไป: สรุปเวลาของ 6 กลุ่มในแต่ละวัน | Narawin | ✅ raw |
| 9 | Telegram → gw1 | `/private` → `daydial/gw/cmd` → กล้องหยุด และนับเวลาเป็น "other" | Narawin + Phonlaphat | ⏳ |

## ถ้ามีส่วนไหนล้ม
- **โน้ตบุ๊กดับ:** YOLO, broker และ bot หยุด แต่ bed1 → gw1 ยังทำงาน (ESP-NOW ไม่ใช้โน้ตบุ๊ก) gw1 ยังหมุน servo ได้จากกฎของเตียง และเก็บ event ไว้ (กิจกรรมที่โต๊ะเป็น "other / unknown")
- **เน็ตหลุด:** gw1 เก็บ event ใน LittleFS แล้วส่งตามลำดับเมื่อเน็ตกลับมา
- **bed1 หลุด / gw1 รีบูต:** bed1 รอ ACK 500 ms แล้วส่งซ้ำ เก็บ backlog และหา gw1 ใหม่เอง gw1 กันข้อความซ้ำด้วย `boot_id` + `seq`
- **ESP-NOW ใช้ช่องสัญญาณเดียวกับ Wi-Fi ที่ gw1 ต่ออยู่:** bed1 สแกนหาช่องของ SSID เอง ถ้าเปลี่ยน router หรือ hotspot ให้ตั้ง `WIFI_SSID` ใน `config.h` ของ bed1 ให้ตรง

รายละเอียด format ทั้งหมด: `docs/message-format.md` (ข้อ 3 และ 3.1) และ `README.md` หัวข้อ Message formats
