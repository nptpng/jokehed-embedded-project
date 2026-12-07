# DayDial MQTT message format · v1.4

อัปเดต 17 พ.ย. 2026 (v1.3 ตาม handoff ชุดใหม่ · v1.4 หลังรีวิวและเทียบโค้ด gw1 ของ Phonlaphat) · เจ้าของ Pornpipat Onchum  
[README](../README.md) · [Data flow](data-flow.md) · [Architecture](architecture.md) · [Handoffs](handoff/README.md)

> **สถานะ: ร่างสำหรับล็อก อ. 17 พ.ย.** — เจ้าของแต่ละฝั่งตอบ OK ในแชตทีมแล้วจึงถือว่าล็อก ไฟล์นี้**ใช้แทนตัวอย่าง JSON** ใน `README.md` และ `docs/handoff/README.md`

## 0. เปลี่ยนอะไรบ้าง และต่างจากตัวอย่างใน README อย่างไร

**v1.4 (หลังรีวิว 17 พ.ย.)**

- labels กลับไปใช้ `c`/`p` ตาม README และโค้ด gw1 ที่ Phonlaphat เขียนแล้ว (สั้นกว่า `name`/`conf`)
- กำหนดขนาด buffer ของ PubSubClient บน gw1 = **1024 ไบต์ทั้งสอง client** (ข้อ 3.2)
- privacy มี topic ใหม่ `daydial/gw/privacy` (gw1 → yolo_bridge, retained) เพื่อสั่งหยุดดึงภาพจริง (ข้อ 4)
- ลำดับความสำคัญของกฎ: **private สูงสุด** (ข้อ 5.1)
- bed1 ส่งทันทีเฉพาะตอน**กด**ปุ่มอาบน้ำ vibration ส่งตามรอบ 5 วินาทีอย่างเดียว
- gw1 ใช้ 1 TLS (NETPIE) + 1 MQTT ธรรมดา (Mosquitto) · heartbeat ทุก **60 วินาที**
- เพิ่มข้อ 7.1 พฤติกรรมเมื่อเน็ต/broker หลุดแล้วกลับมา (ส่งอะไรก่อนหลัง)
- ในเอกสารนี้ "เว็บ" หมายถึงหน้า Gantt และ 3D Explorer ของทีม

**v1.3**

**เปลี่ยนตาม handoff 16–17 พ.ย.** (handoff, repo, Gantt และ 3D ตรงกัน)

- KY-015 (DHT11) ของหมด → ตัด `temp`, `hum`, `env_ts`, `env_valid` ออกจาก Shadow
- KY-018 LDR ย้ายจาก bed1 ไป gw1 (GPIO 34, หันไปที่โต๊ะ · 6 ธ.ค.: เปลี่ยนเป็น LDR เปล่า + 10 kΩ ที่ GPIO 35) → bed1 ไม่ส่ง `light` แล้ว gw1 ใส่ `light` ของตัวเองใน Shadow
- `yolo_bridge.py` เป็นของ Pornpipat ตั้งแต่ 17 พ.ย. ผู้ส่งและผู้ใช้ labels จึงเป็นคนเดียวกัน
- `vib` ใช้ **พัลส์ใน 5 วินาทีล่าสุด** ตาม handoff ของ Mewatee (`vib_window_s=5`) แทนหน้าต่าง 60 วินาทีของ v1.2

**ต่างจากตัวอย่างใน README** — ให้เขียนโค้ดตามคอลัมน์ "สเปกนี้" ถ้าฝั่งไหนไม่ตกลง ให้แจ้ง Pornpipat ก่อนเขียน firmware

| เรื่อง | README / handoff (เดิม) | สเปกนี้ | ใครกระทบ |
| --- | --- | --- | --- |
| คีย์ labels | `{"c":"book","p":0.77}` | **เหมือนเดิม** `c`/`p` | — |
| alert | `{"type":"sitting","min":60,"ts":…}` | `{"alert":"sitting_too_long","activity":…,"duration_s":…}` + envelope | Narawin |
| เวลา event | ISO string `"2026-10-30T19:00:00+07:00"` | Unix วินาที (JSON เล็กกว่า, TLS บน ESP32 RAM น้อย) | Phonlaphat, Narawin |
| คีย์เสริม `v`, `boot_id` | ไม่มี | มี (กันซ้ำหลัง reboot) | ทุก publisher |
| NETPIE port | 8883 + CA cert (handoff Phonlaphat) | ยังไม่ล็อก: Phonlaphat ทดสอบ TLS ทั้ง 8883 และ 1884 แล้วจดพอร์ตที่ต่อได้จริงลงข้อ 7 | Phonlaphat |
| bed1 ส่งทันที | ทุกครั้งที่ vibration switch หรือปุ่มเปลี่ยน | เฉพาะตอนกดปุ่มอาบน้ำ (switch เด้งหลายครั้งต่อวินาที จะท่วม broker) | Mewatee |
| Shadow | `ldr`, `desk`, เวลาเป็น string | `light`, `desk_present`, Unix วินาที (ข้อ 6) | Phonlaphat, Narawin |
| เส้นทางสำรอง ESP-NOW | ไม่มีใน handoff | ข้อ 3.1 | Mewatee, Phonlaphat ต้องรับงานเพิ่ม |

## แหล่งที่ใช้

ยึดแผน Gantt, 3D Explorer และ README ของ repo ข้อกำหนดและชื่อ topic ที่เว็บระบุใช้ตามเว็บ ส่วนรายละเอียด JSON ที่เว็บเว้นไว้ด้านล่างเป็นการออกแบบเพื่อให้ทีมพัฒนาต่อ ยังต้องให้ผู้รับผิดชอบแต่ละฝั่งยืนยันก่อนถือว่า format ถูกล็อก Pornpipat ยืนยันตำแหน่งกล้องและการรัน YOLO บนโน้ตบุ๊ก รวมถึง requirement ให้ตรวจเตียงสดต่อเมื่อโน้ตบุ๊กดับ ตั้งแต่ v1.2 มีวิธีส่งสำรองผ่าน ESP-NOW ส่วนเวอร์ชัน JSON ที่ใช้บน MQTT ยังคงเป็น `v=1`

- Gantt งาน 03/04/06/09/11/15/16/17/19/21/22/25 ใช้ตรวจ gateway, sensor, camera, rules, alerts และการกู้ข้อมูล [DayDial Gantt](https://claude.ai/artifact/8nCFW7GfraT3sCr2n3cxsD)
- 3D Explorer ใช้ตรวจ MQTT, ปุ่มอาบน้ำ, privacy, raw cloud data, LED และขอบเขตของแต่ละบอร์ด [DayDial 3D](https://claude.ai/artifact/QxSc1vdWfEtYKWnoBYgNJc)

## 1. สถาปัตยกรรมที่เว็บและผู้ใช้ยืนยัน

| ตำแหน่ง | อุปกรณ์/โปรแกรม | ผู้รับผิดชอบ |
| --- | --- | --- |
| เตียง | ESP32 bed1, KY-002 vibration (GPIO 27), KY-032 IR (GPIO 26), ปุ่มอาบน้ำ (GPIO 25) | Mewatee |
| กล่องหน้าโต๊ะ (นาฬิกา) | ESP32 gw1, LDR เปล่า + 10 kΩ (GPIO 35 · เดิม KY-018 ที่ GPIO 34), ultrasonic (TRIG 12 / ECHO 14), servo (GPIO 13), ปุ่ม privacy (GPIO 25) + LED แดง (GPIO 26) — ดู `hardware-pins.md` | Phonlaphat ดูแล IO/cloud, Pornpipat ดูแล rules/timer, ปุ่ม และ LED |
| กล่องเดียวกัน | ESP32-CAM cam1 พร้อมเลนส์ต่อกับบอร์ด | Mewatee ร่วมกับ Phonlaphat |
| โน้ตบุ๊ก | MQTT broker — Mosquitto (Phonlaphat) หรือ amqtt บนเครื่องทดสอบหลัก, yolo_bridge.py + pc_watcher.py (Pornpipat), telegram_bot.py (Narawin) | ตามโปรแกรม |
| Cloud | NETPIE Shadow + Feed และ Dashboard | Phonlaphat / Narawin |

```mermaid
flowchart LR
    bed["bed1 · เซนเซอร์เตียง"] -->|daydial/node/bed1| broker["Mosquitto · โน้ตบุ๊ก"]
    cam["ESP32-CAM cam1 · เลนส์"] -->|HTTP /capture| yolo["YOLO · โน้ตบุ๊ก"]
    yolo -->|daydial/node/cam1| broker
    pc["PC watcher + ping มือถือ"] -->|daydial/pc/pc1| broker
    bot["Telegram bot"] -->|daydial/gw/cmd| broker
    broker --> gw["ESP32 gw1 · rules + timer"]
    bed -.->|ESP-NOW สำรอง| gw
    sensors["Ultrasonic + KY-018 LDR"] -->|ต่อสายตรง| gw
    gw -->|daydial/gw/alert, daydial/gw/privacy| broker
    broker --> bot
    gw --> servo["เข็ม"]
    gw --> netpie["NETPIE Shadow + Feed"]
    netpie --> dashboard["Dashboard"]
```

เว็บกำหนด cam1 เป็น ESP32-CAM AI-Thinker ใช้ CameraWebServer ตั้ง VGA 640×480 และ JPEG quality ประมาณ 12 โน้ตบุ๊กดึง JPEG หนึ่งภาพจาก `http://<cam1-ip>/capture` ทุก 5 วินาที รัน YOLOv8s COCO ที่ conf ≥0.35 (6 ธ.ค.: เดิม v8n / 0.5 แต่หา book/keyboard/phone ไม่ค่อยได้ · gw1 ใช้เกณฑ์เดียวกันผ่าน `LABEL_MIN_P` ใน config.h) แล้วลบภาพจากหน่วยความจำ ภาพอยู่ใน LAN ใช้ adapter 5V 2A สำหรับกล้องและทดสอบต่อเนื่อง 1 ชั่วโมงตามงาน 15

Mosquitto ใช้ IP คงที่บนโน้ตบุ๊ก ปิด sleep ตั้ง username/password และปิด anonymous ส่วน gw1 อ่าน ultrasonic และ LDR ทุก 1 วินาทีตาม handoff ของ Phonlaphat (KY-015 ถูกตัดแล้ว)

## 2. Topic และ requirement ข้อมูล

| Topic / ช่องทาง | ผู้ส่ง → ผู้รับ | สิ่งที่เว็บต้องการ |
| --- | --- | --- |
| `daydial/node/bed1` | bed1 → gw1 ผ่าน Mosquitto | node_id, seq, ts, vib, on_bed, btn ทุก 5 วินาที และปุ่มส่ง event ทันทีหลัง debounce |
| ESP-NOW สำรอง | bed1 ↔ gw1 โดยตรง | ส่ง payload bed1 ชุดเดียวกับ MQTT เพื่อให้กฎเตียงทำงานสดขณะโน้ตบุ๊กดับ ดูข้อ 3.1 |
| `daydial/node/cam1` | YOLO bridge → gw1 ผ่าน Mosquitto | node_id=cam1, seq, ts และ labels ทุกเฟรมที่ประมวลผลสำเร็จ รอบ 5 วินาที |
| `daydial/pc/pc1` | PC watcher → gw1 | category และข้อมูลสถานะนอกห้องจาก ping มือถือ |
| `daydial/gw/cmd` | Telegram bot → gw1 | เว็บระบุ /private ใช้ช่องนี้ การใช้ช่องเดียวกันสำหรับ /gym และ /class เป็นแบบที่เสนอในข้อ 4 |
| `daydial/gw/privacy` | gw1 → yolo_bridge (+ bot) | สถานะ private ปัจจุบัน แบบ retained ให้ bridge หยุดดึงภาพจริง ข้อ 4 |
| `daydial/gw/ack` | gw1 → bed1 (+ PM) | ACK ระดับแอปทุกครั้งที่ gw1 รับ sample ของ bed1: `ack_node`, `ack_boot_id`, `ack_seq` QoS 0 · ดู [rules.md ข้อ 7](rules.md) |
| `daydial/gw/alert` | gw1 → Telegram bot | เกม/วิดีโอ 90 นาที, นั่ง 60 นาที, อ่านหนังสือในห้องมืด |
| `@shadow/data/update` | gw1 → NETPIE | กิจกรรมล่าสุด, ค่าแสงที่โต๊ะ (LDR), สถานะโต๊ะ, ข้อมูลดิบ, สถานะอุปกรณ์ และยอดเวลา 6 กลุ่มเมื่อ Dashboard คำนวณเองไม่ได้ |
| `@msg/daydial/event` | gw1 → NETPIE | ช่วงกิจกรรมที่ปิดแล้ว ใช้กับประวัติ/รายการ event |
| ultrasonic / KY-018 LDR | อ่านที่ gw1 โดยตรง | ระยะและสถานะคนที่โต๊ะ, ค่าแสงดิบที่โต๊ะ 0–4095 (ไม่ส่งเข้า broker) |

3D Explorer ระบุ MQTT 3.1.1 + JSON, QoS 1 และทุกข้อความมี `node_id`, `seq`, `ts` ชื่อ topic กล้องยึดงาน 16 คือ `daydial/node/cam1`

## 3. รูปแบบ JSON ที่ออกแบบให้ทีม

ฟิลด์ `v`, `boot_id`, ชื่อคีย์เสริม และการจัด JSON ในส่วนนี้เป็นการออกแบบของสเปก เว็บระบุชุดข้อมูลและผลที่ต้องการเป็นหลัก

| คีย์ร่วม | ชนิดและความหมาย |
| --- | --- |
| `v` | integer คงที่ 1 สำหรับ schema นี้ |
| `node_id` | string แหล่งข้อมูล bed1/cam1/pc1/gw1/bot1 |
| `boot_id` | string ใหม่ทุกครั้งที่โปรแกรม publisher เริ่ม เพื่อแยกการเริ่ม seq ใหม่ |
| `seq` | integer เริ่ม 1 เพิ่มต่อ publisher/node ต่อ boot สำหรับแต่ละข้อความใหม่ทุก topic ส่งซ้ำใช้เลขเดิม |
| `ts` | integer Unix UTC วินาทีของ sample หรือ message เวลาแสดงผลใช้ Asia/Bangkok |

ทุกข้อความใน broker ใช้ QoS 1 และ retain=false ยกเว้น `daydial/gw/privacy` ที่ retain=true ให้โปรแกรมแต่ละตัวมี MQTT client ID ต่างกัน โค้ดรับข้อมูลกันซ้ำด้วย (node_id, boot_id, seq) เมื่อส่งไปหลาย broker/topic ให้ใช้ ID ของ message เดิมเพื่อเชื่อมโยงหลักฐาน PM วัด PDR ของ bed1 จากข้อความ unique เทียบจำนวนที่ bed1 สร้างจริง การ publish ของ gw1 หลาย topic อาจมี seq ข้ามใน topic เดียวได้

**bed1**

```json
{
  "v": 1,
  "node_id": "bed1",
  "boot_id": "bed-a41d",
  "seq": 42,
  "ts": 1794826800,
  "vib": 0,
  "vib_window_s": 5,
  "on_bed": 1,
  "btn": 0,
  "shower_on": false
}
```

- `on_bed` int 0/1 หมายถึง IR ตรวจพบสิ่งกีดขวาง หลังกลับขั้วสัญญาณไฟฟ้าให้ความหมายถูกต้อง
- `vib` int ≥0 จำนวนพัลส์ของ KY-002 ตั้งแต่ข้อความก่อนหน้า (อ่านแล้วล้างตัวนับ ISR นับต่อได้ตลอด) `vib_window_s` int = จำนวนวินาทีจริงที่นับ ปกติ 5 ถ้าข้อความเกิดจากการกดปุ่มกลางรอบ ให้ใส่ช่วงจริง เช่น 2 แล้วเริ่มรอบใหม่ vibration **ไม่ส่งทันที** ส่งตามรอบ 5 วินาทีอย่างเดียว
- `btn` int 0/1 = 1 เฉพาะในข้อความที่เกิดจากการกด (falling edge, debounce 50 ms) ข้อความตามรอบเป็น 0 กดหนึ่งครั้งเริ่มอาบน้ำ กดอีกครั้งหยุด `shower_on` bool คือสถานะที่ bed1 สลับแล้ว gw1 ใช้ `shower_on` ตัดสิน ไม่ใช้ `btn` เพื่อให้ replay/ข้อความซ้ำไม่สลับกิจกรรมซ้ำ ไม่ต้องส่งตอนปล่อยปุ่ม
- vibration ไม่มีพัลส์ต่อเนื่อง 20 นาที = หลับ (เว็บและ handoff) หน้าต่าง 5 วินาทีทำให้ย้อนเวลาเริ่มนอนได้ละเอียดระดับ 5 วินาที

**cam1 labels**

```json
{
  "v": 1,
  "node_id": "cam1",
  "boot_id": "yolo-c92a",
  "seq": 81,
  "ts": 1794826800,
  "labels": [
    {
      "c": "person",
      "p": 0.92
    },
    {
      "c": "book",
      "p": 0.83
    }
  ]
}
```

`labels` เป็น array ของ `c` (ชื่อ class, string) กับ `p` (confidence 0–1 ปัดทศนิยม 2 ตำแหน่ง) ใช้ class person, book, keyboard, mouse, laptop, cell phone, cup, bowl ส่ง confidence สูงสุดต่อ class เป็นแบบที่เลือกให้ JSON สั้น `[]` หมายถึงประมวลผลสำเร็จแต่ไม่พบ class ที่ผ่านเกณฑ์ กล้อง offline ให้สถานะข้อมูลหมดอายุ `boot_id` ในข้อความนี้เป็นของ YOLO bridge ส่วน `node_id` ชี้แหล่งภาพ cam1

**pc1 และสถานะมือถือ**

```json
{
  "v": 1,
  "node_id": "pc1",
  "boot_id": "pc-d217",
  "seq": 12,
  "ts": 1794826800,
  "category": "work",
  "phone_reachable": false,
  "phone_checked_ts": 1794826800,
  "phone_missing_s": 660
}
```

`category` เป็น game/video/class/work/social/other ตามเว็บ ตั้งรอบส่ง 5 วินาทีและเมื่อ category เปลี่ยนเป็นข้อเสนอเพื่อให้ gw1 ตรวจความสดได้ Ping IP มือถือทุก 60 วินาทีตามเว็บ `phone_reachable` เป็น bool หรือ null เมื่อยังไม่มีผล `phone_checked_ts` เป็นเวลาผลล่าสุดหรือ null `phone_missing_s` เป็นระยะเวลาที่การ ping ล้มเหลวต่อเนื่องหรือ null หากตัวตรวจสอบหยุด/เครือข่ายเครื่องตรวจสอบขัดข้อง ให้ invalid ผลนี้เพื่อไม่ใช้ความขัดข้องเป็นหลักฐานออกนอกห้อง ตามแผนใช้หาย **เกิน 600 วินาที** เป็น outside

## 3.1 เส้นทางสำรอง bed1 → gw1 ผ่าน ESP-NOW

> **อัปเดต 8 ธ.ค. 2026:** ตั้งแต่ 19 พ.ย. ESP-NOW เป็น **เส้นทางหลัก** ของ bed1 → gw1 (เข้ารหัส, ACK + retry + backlog) ส่วน MQTT `daydial/node/bed1` ใช้เฉพาะเมื่อ build ด้วย `BED1_USE_MQTT 1` · คำว่า "สำรอง" ในเอกสารนี้เป็นของแผนเดิม · broker ที่ใช้ทดสอบจริงคือ amqtt (port และ login เดิม) · sensor แสงคือ LDR + 10 kΩ บน GPIO 35

Pornpipat ยืนยันว่า `gw1` ต้องตรวจจับเตียงจากข้อมูลสดได้เมื่อปิดโน้ตบุ๊กหรือ Mosquitto หยุด วิธีที่เลือกในสเปกคือ **ESP-NOW แบบเข้ารหัสระหว่าง bed1 กับ gw1** โดยทดสอบร่วมกับเส้นทาง MQTT ปกติ

- **Mewatee · bed1** สร้างหนึ่ง sample ต่อรอบ 5 วินาทีและต่อเหตุการณ์ปุ่ม ส่ง JSON ชุดเดียวกันทั้งทาง `daydial/node/bed1` และ ESP-NOW โดยใช้ `node_id`, `boot_id`, `seq`, `ts` เดียวกัน ส่งคู่กันตั้งแต่ระบบเริ่มเพื่อให้ gw1 รับข้อมูลได้ทันทีตอน Mosquitto หยุด ใช้ JSON UTF-8 แบบบรรทัดเดียวไม่เกิน 250 ไบต์ต่อแพ็กเก็ต การ reconnect MQTT และส่ง backlog ทำในงานแยกเพื่อให้การอ่านเซนเซอร์และ ESP-NOW ส่งต่อได้
- **Phonlaphat · gw1** รับสองทางเข้า queue เดียวแล้วตรวจ payload และกันซ้ำด้วย `(node_id, boot_id, seq)` ใช้ sample สดที่มาถึงก่อนหนึ่งครั้งต่อข้อความ คงสถานะและ timer เตียงเมื่อเส้นทางเปลี่ยน ข้อความที่มาช้าหรือสลับลำดับใช้เติมประวัติและ metrics ตาม ID เดิมโดยไม่ย้อนกฎปัจจุบัน เก็บสถานะ `online.bed1` จากความสดของข้อมูลทั้งสองทาง และ `online.laptop` จากการเชื่อมต่อ MQTT
- **ACK ทาง ESP-NOW** ส่งยืนยันหลัง gw1 ตรวจแล้วรับเข้า queue สำเร็จ หรือพบ ID ที่รับไว้แล้ว ตัวอย่างด้านล่างใช้ `ack_boot_id` และ `ack_seq` อ้าง sample ของ bed1 หากไม่มี ACK ภายใน 500 ms ให้ retry ได้อีกหนึ่งครั้งด้วย ID เดิมและให้ sample สดมีลำดับสูงกว่า retry ค่านี้เป็นค่าเริ่มต้นที่ทีมปรับจากการวัดได้ ACK ยืนยันการรับระดับแอปบนบอร์ด ส่วนการส่ง MQTT ที่ค้างใช้ buffer/PUBACK ตามข้อ 7 เพื่อวัด PDR ของ MQTT แยกจาก ESP-NOW
- **ตั้งหน้างาน** จับคู่ MAC ของบอร์ดทั้งสอง ตั้ง LMK สำหรับ encrypted unicast สองทิศทาง และเก็บกุญแจใน config ของบอร์ด ใช้เครือข่าย 2.4 GHz ที่ช่องสัญญาณคงที่และยังเปิดเมื่อปิดโน้ตบุ๊ก ดูให้ ESP-NOW ใช้ช่องเดียวกับ AP และจ่ายไฟให้ bed1/gw1 แยกจากโน้ตบุ๊ก ระหว่างทดสอบให้ซิงก์เวลาก่อนตัดโน้ตบุ๊ก [Espressif ESP-NOW](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/network/esp_now.html) · [Espressif Wi-Fi และ ESP-NOW](https://docs.espressif.com/projects/esp-faq/en/latest/application-solution/esp-now.html#can-wi-fi-be-used-with-esp-now-at-the-same-time)

```json
{"v":1,"node_id":"gw1","boot_id":"gw-a010","seq":27,"ts":1794826800,"ack_boot_id":"bed-a41d","ack_seq":42}
```

ตอนโน้ตบุ๊กดับให้ rules เตียงและปุ่มอาบน้ำทำงานต่อจาก ESP-NOW ส่วนข้อมูล YOLO, PC watcher และ ping มือถือหมดอายุตามกติกาเดิม ถ้าทั้งสองทางของเตียงไม่มีข้อมูลสด 15 วินาที ให้ `online.bed1=false` และหยุดนับช่วงที่พึ่งข้อมูลเตียงตามข้อ 5 NETPIE อัปเดตได้เมื่อ gw1 ยังมีอินเทอร์เน็ต ถ้าอินเทอร์เน็ตขาดให้เก็บ event ตามข้อ 7 การปิด AP หรือไฟเลี้ยงบอร์ดเป็นคนละกรณีกับการปิดโน้ตบุ๊ก


## 3.2 ขนาดข้อความ

| ข้อความ | ขนาดโดยประมาณ | ข้อกำหนด |
| --- | --- | --- |
| bed1 | ~140 ไบต์ | ESP-NOW รับได้ไม่เกิน 250 ไบต์ต่อแพ็กเก็ต |
| cam1 labels ครบ 8 class | ~300 ไบต์ | เกินค่าเริ่มต้นของ PubSubClient (256) |
| Shadow เต็ม (ข้อ 6) | ~530 ไบต์ | เกิน 512 |

- gw1 ต้องเรียก `setBufferSize(1024)` **ทั้ง** client ของ Mosquitto และ NETPIE ข้อความที่ใหญ่กว่า buffer จะถูกทิ้งเงียบๆ (ตอนรับ) หรือ `publish()` คืนค่า false (ตอนส่ง)
- โปรแกรมบนโน้ตบุ๊ก (Python) ไม่มีข้อจำกัดนี้ แต่ให้ส่ง JSON แบบไม่มีช่องว่าง (`separators=(",",":")`)
- ถ้า Shadow โตเกิน 900 ไบต์ ให้แบ่งเป็น partial update หลายก้อน (state, raw, online)

## 4. Bot, ปุ่มและ alerts

**คำสั่ง privacy**

```json
{
  "v": 1,
  "node_id": "bot1",
  "boot_id": "bot-f471",
  "seq": 43,
  "ts": 1794826800,
  "cmd": "private",
  "on": true
}
```

เมื่อรับแล้ว gw1 ตั้งสถานะที่ต้องการ ปุ่มกายภาพ (GPIO 25) สลับสถานะเดียวกัน gw1 เป็น**เจ้าของสถานะ private เพียงที่เดียว** ช่วง private ให้ `activity="private"`, `group="other"` ตัด labels ที่ค้างออก และ LED เหลือง กดซ้ำกลับสู่การตัดสินปกติ

**สั่งกล้องหยุดจริง** — ทุกครั้งที่สถานะเปลี่ยน และทุกครั้งที่ gw1 ต่อ Mosquitto สำเร็จ gw1 publish สถานะปัจจุบันแบบ **retain=true, QoS 1**:

```json
{"v":1,"node_id":"gw1","boot_id":"gw-a010","seq":30,"ts":1794826800,"private":true,"src":"button"}
```

- topic `daydial/gw/privacy` · `src` = `button` | `bot` | `boot` (ค่าเริ่มต้นตอนบูตคือ private=false)
- **yolo_bridge (Pornpipat)** subscribe topic นี้ ถ้า `private=true` หยุดเรียก `/capture` ทันที ไม่ส่ง labels และไม่เก็บภาพ ตอนเริ่มโปรแกรม**ห้ามดึงภาพจนกว่าจะได้ข้อความแรกจาก topic นี้** (เป็น retained จึงได้ทันทีถ้า gw1 เคยส่ง) เพื่อไม่ถ่ายภาพตอนยังไม่รู้สถานะ
- **telegram_bot (Narawin)** subscribe topic เดียวกันเพื่อตอบ `/private` ด้วยสถานะที่ gw1 ยืนยันแล้ว
- ข้อความ labels ที่มาถึง gw1 ระหว่าง private ให้ทิ้ง (กันกรณี bridge ยังไม่ได้รับสถานะ)

**คำสั่งกิจกรรมจาก Bot ที่เสนอเพื่อรองรับ /gym และ /class**

```json
{
  "v": 1,
  "node_id": "bot1",
  "boot_id": "bot-f471",
  "seq": 44,
  "ts": 1794826800,
  "cmd": "activity",
  "activity": "gym",
  "on": true
}
```

ใช้ `cmd="activity"`, `activity="gym"|"class"`, `on=true|false` เพื่อระบุเริ่ม/หยุด การกดคำสั่งแบบสลับใน Telegram ให้ bot แปลงเป็นสถานะที่ต้องการก่อนส่ง เหตุการณ์ซ้ำต้องไม่เริ่มเวลาใหม่ นี่เป็นความหมายเริ่ม/หยุดที่เสนอให้ Narawin กับ Pornpipat ยืนยัน เพราะเว็บมีชื่อคำสั่งแต่ไม่ระบุอายุหรือวิธีสิ้นสุด หากใช้แบบนี้ เมื่อเกิด manual activity ใหม่ให้ปิดอันเดิม และเมื่อหยุดให้กลับ rules ปกติ

| คำสั่ง | ข้อมูลที่ต้องใช้ |
| --- | --- |
| /today | ยอด 6 กลุ่มจาก Shadow ของ gw1 และวันไทยปัจจุบัน |
| /week | ประวัติรายวันจาก Feed/cloud storage ครอบคลุม 7 วัน |
| /private | ส่ง gw/cmd แล้วตอบตามข้อความถัดไปใน `daydial/gw/privacy` |
| /gym, /class | ส่งคำสั่งกิจกรรมตามตัวอย่าง ต้องมีข้อมูลยืนยัน active state ให้ Bot (กำหนด field ใน Shadow ร่วมกับ Narawin เมื่อยืนยัน semantics) |

ให้ Narawin รัน bot ที่โน้ตบุ๊กด้วย long polling และจำกัด chat ID ตามเว็บ ส่งเฉพาะข้อความ label/เวลา

**แจ้งเตือน**

```json
{
  "v": 1,
  "node_id": "gw1",
  "boot_id": "gw-a010",
  "seq": 9,
  "ts": 1794826800,
  "alert": "sitting_too_long",
  "activity": "work",
  "duration_s": 3600
}
```

| `alert` | เงื่อนไขตามเว็บ |
| --- | --- |
| sitting_too_long | นั่งที่โต๊ะต่อเนื่อง 60 นาที ใช้ ultrasonic และเริ่มนับใหม่เมื่อยืนยันว่าลุก |
| entertainment_too_long | เกมหรือวิดีโอต่อเนื่อง 90 นาที |
| too_dark_reading | activity=reading และค่า LDR ของ gw1 (หันไปที่โต๊ะ) ต่ำกว่าเกณฑ์ที่ Phonlaphat calibrate จากไฟเปิด/ปิด |

`activity` เป็นชื่อกิจกรรมปัจจุบันและ `duration_s` เป็นวินาทีที่เงื่อนไขต่อเนื่อง ให้เตือนแต่ละชนิดได้สูงสุดครั้งเดียวต่อ 30 นาทีตามงาน 22 ผู้รับกัน duplicate ด้วย message ID เดิม

## 5. Rules และขอบเขตที่ตรวจได้จากเว็บ

- รวม labels + bed1 + ultrasonic + pc1 ใน C++ `firmware/gateway/src/rules.*` เปลี่ยนเมื่อ 4 ใน 5 ผลล่าสุดตรงกัน ไม่นับกิจกรรมสั้นกว่า 1 นาที ปิด event และย้อนเวลาเริ่มนอน มี tag multitask ตามงาน 11
- Ultrasonic มีคนนั่งเมื่อระยะ <80 cm เป็นค่าเริ่มต้น ตรวจเก้าอี้จริงและ calibrate ก่อนรับงาน IR + vibration เป็นหลักฐานบนเตียง (LDR ย้ายไปโต๊ะแล้ว ไม่ใช้ตัดสินนอน) ปุ่มอาบน้ำกำหนดช่วง shower
- โน้ตบุ๊กดับ: ไม่มี labels/pc1 → กิจกรรมที่โต๊ะ = other/unknown แต่กฎเตียงยังทำงาน (ผ่าน ESP-NOW ข้อ 3.1)
- `tags` array ใน state/event รองรับ `"multitask"` ช่วง private ใช้ group other ส่วน shower เสนอ group other, gym เสนอ group outside และ class เสนอ group study
- group canonical ใช้ sleep/study/entertainment/eating/outside/other ตาม handoff ที่เติมรายละเอียดสีของเว็บ โดย fun/eat/out ในหน้า Bot เป็นคำเรียกสีที่ map มายัง entertainment/eating/outside หน้าปัดมุม 15/45/75/105/135/165 องศา
- **implement แล้ว 18 พ.ย.** ใน `firmware/gateway/src/rules.*` (unit test 23 ข้อ) รายละเอียดที่ตัดสินเพิ่ม (act_code, ถ้วยข้างคอม, nap, held event, alert) อยู่ใน [docs/rules.md](rules.md)
- ตารางกิจกรรมเต็มอยู่ใน README ของ repo ใช้เป็นต้นฉบับของ `rules.*`:

| กิจกรรม | กฎ |
| --- | --- |
| reading | YOLO: person + book |
| คอม: game / video / class / work / social | YOLO: person + keyboard หรือ mouse และ category ของ pc1 |
| phone at desk | YOLO: person + cell phone, ไม่มี book |
| eating | YOLO: person + bowl หรือ cup |
| away from desk | กล้องไม่เห็น person และ ultrasonic ของ gw1 ไม่เห็นคน |
| sleep | IR = บนเตียง และ vibration นิ่ง 20 นาที (**5 นาทีถ้า LDR ของ gw1 บอกว่าห้องมืด**) ย้อนเวลาเริ่ม |
| nap | sleep ช่วงกลางวัน สั้นกว่า 90 นาที |
| bed_rest | IR = บนเตียง และ vibration มีการขยับ |
| shower | ปุ่มอาบน้ำบน bed1 กดเริ่ม/กดหยุด |
| outside | มือถือหายจาก Wi-Fi ห้อง > 10 นาที |
| other (private) | ปุ่ม privacy หรือ `/private`: กล้องหยุด นับเป็น other |


### 5.1 ลำดับความสำคัญ (ตัดสินแล้ว 17 พ.ย.)

เมื่อหลายกฎเข้าพร้อมกัน ให้ใช้กฎที่อยู่บนสุด (เช็กจากบนลงล่าง เจอแล้วหยุด):

| ลำดับ | กิจกรรม | เหตุผล |
| --- | --- | --- |
| 1 | **private** | ผู้ใช้สั่งเองเพื่อความเป็นส่วนตัว ชนะทุกอย่าง นับเป็น other จนกว่าจะปิด |
| 2 | manual: gym / class (จาก bot) | ผู้ใช้บอกเองว่าทำอะไร |
| 3 | shower (`shower_on=true`) | ผู้ใช้กดเอง |
| 4 | sleep / nap | หลักฐานเตียงชัด และต้องนับต่อแม้โน้ตบุ๊กดับ |
| 5 | bed_rest | มีคนบนเตียงแต่ยังขยับ |
| 6 | กิจกรรมที่โต๊ะ: eating → reading → คอม (game/video/class/work/social) → phone at desk | ใช้ YOLO + pc1 ในลำดับนี้ |
| 7 | outside | มือถือหาย > 10 นาที และโต๊ะ/เตียงไม่มีคน |
| 8 | away from desk / unknown | หลักฐานไม่พอ |

- **multitask:** ถ้าในลำดับ 6 เข้าได้มากกว่าหนึ่งกฎ (เช่น กินข้าว + ดูวิดีโอ) ใช้กิจกรรมที่อยู่ก่อน และใส่ `tags:["multitask"]` เวลานับให้กิจกรรมหลักเท่านั้น
- anti-flicker 4 ใน 5 ใช้กับกฎอัตโนมัติ (ลำดับ 4–8) ส่วนลำดับ 1–3 เปลี่ยนทันทีเพราะผู้ใช้สั่งเอง
- ค่า stale 15 วินาทีสำหรับ sample รอบ 5 วินาที, phone-result stale 120 วินาที และ Dashboard stale 150 วินาที (2.5 รอบ heartbeat) เป็นค่าเริ่มต้นออกแบบ เมื่อข้อมูลหมดอายุแสดง unknown/unavailable ตามหลักฐานที่เหลือ

สร้าง event ด้วย `start`, `end` และ `duration_s=end-start` ให้ช่วงกิจกรรมไม่ทับกัน และใช้ tags แทนการบวกเวลาสองกิจกรรมซ้ำ ย้อนเวลา sleep แล้วปรับช่วง bed_rest/ยอดวันก่อนหน้าที่เกี่ยวข้อง วันไทยข้ามเที่ยงคืนต้องแบ่งเวลาที่แต่ละวันจริง

## 6. Cloud, raw data และประวัติ

**Shadow ที่เสนอ** มีค่าแสงที่โต๊ะจาก LDR ของ gw1 พร้อม raw bed data และสถานะ laptop ตามงาน 22 ใช้ state_ts ตรวจอายุ state แยกจากเวลาส่ง message ts

```json
{
  "data": {
    "v": 1,
    "node_id": "gw1",
    "boot_id": "gw-a010",
    "seq": 26,
    "ts": 1794826830,
    "activity": "work",
    "group": "study",
    "tags": [],
    "since": 1794826800,
    "state_ts": 1794826830,
    "day": "2026-11-16",
    "today_min": {
      "sleep": 420,
      "study": 35,
      "entertainment": 20,
      "eating": 10,
      "outside": 0,
      "other": 5
    },
    "light": 2310,
    "light_ts": 1794826830,
    "dist_cm": 54,
    "desk_present": true,
    "desk_ts": 1794826830,
    "desk_valid": true,
    "bed1": {
      "vib": 0,
      "vib_window_s": 5,
      "on_bed": 0,
      "btn": 0,
      "shower_on": false,
      "ts": 1794826830
    },
    "online": {
      "bed1": true,
      "cam1": true,
      "laptop": true
    },
    "private": false
  }
}
```

`light` ค่า ADC ดิบ 0–4095 ของ KY-018 บน gw1 (ไม่ใช่ lux), `dist_cm` หน่วย cm (2–400 · **400 = echo ไกลเกินระยะ = ไม่มีใครที่โต๊ะ แต่ยัง valid** · 999 = ไม่มี echo เลย เช่นสายหลุด, แก้ 6 ธ.ค.) ให้ `desk_valid` ระบุว่าค่า ultrasonic อ่านได้ เมื่อ invalid ให้ผู้รับแสดงข้อมูลขาดหายและใช้เวลาของ sample ตัดสินความสด ค่าที่ยังอยู่ใน Shadow อาจเป็นค่าล่าสุดที่เคยอ่านได้

`online.bed1` อิงข้อมูลสดที่รับได้จาก MQTT หรือ ESP-NOW `online.laptop` สะท้อนการติดต่อ broker และ heartbeat โปรแกรมบนโน้ตบุ๊ก ค่า `online.cam1` ใน schema นี้หมายถึง pipeline ภาพ/YOLO ส่งผลได้ ขณะ private แสดง private แทนการสรุปว่าฮาร์ดแวร์เสีย การแยกสถานะกล้องกับ YOLO ต้องเพิ่ม hardware heartbeat ตามแบบ implementation ที่ทีมเลือก

ให้ gw1 ส่ง state เมื่อเปลี่ยนและ heartbeat ทุก **60 วินาที** (ตรงกับ metric uptime ของ PM ที่นับ heartbeat ทุก 60 วินาที) การส่ง raw telemetry ใช้ partial Shadow update ตามรอบ sample แต่ละข้อความมี envelope v/node_id=gw1/boot_id/seq/ts ของผู้ส่ง ใส่เวลาวัดต้นทางไว้ใน bed1.ts, light_ts หรือ desk_ts พร้อม timestamp นอก data สำหรับ Feed อัปเดต state_ts เฉพาะตอนสร้าง state snapshot ส่วน partial raw/event update ต้องไม่แก้ state_ts ตั้ง Datatag ให้เก็บ vib/on_bed, light, dist_cm และค่าที่ทีมใช้วัดจริง เก็บ raw sample ที่ย้อนหลังได้แม้ไม่เอามาตัดสิน activity ปัจจุบัน

**Event เมื่อปิดช่วง**

```json
{
  "v": 1,
  "node_id": "gw1",
  "boot_id": "gw-a010",
  "seq": 17,
  "ts": 1794826920,
  "event_id": "gw1-gw-a010-17",
  "event_rev": 1,
  "activity": "work",
  "group": "study",
  "tags": [
    "multitask"
  ],
  "start": 1794826800,
  "end": 1794826920,
  "duration_s": 120
}
```

`event_id` และ `event_rev` เดิมตอน retry พร้อม `tags` เมื่อแก้ช่วงที่เผยแพร่แล้วจาก sleep backdate ให้เพิ่ม event_rev ของ event_id เดิม consumer upsert ด้วย revision สูงสุดและคำนวณยอดใหม่ เวอร์ชันเก่ายังคงเป็นหลักฐานแต่ไม่ถูกบวกซ้ำ สำหรับระบบที่ส่ง event เดียวกันขึ้น local/cloud ให้คง identity เดิม

Phonlaphat ต้องตั้ง Feed/การเก็บ event ให้ Narawin อ่านประวัติหลัง reload ได้ ข้อเสนอต่อเชื่อมที่ใช้กับ NETPIE คือเขียน field ของ event ปิดแล้ว (`event_id`, `event_rev`, `activity`, `group`, `tags_json`, `start`, `end`) ใน Shadow namespace `last_event` โดย tags_json เป็น JSON array ที่ serialize เป็น String และตั้ง Datatag สำหรับ field ที่เกี่ยวข้องด้วย timestamp ของการปิด event การแก้ event ย้อนหลังใช้เวลาที่ส่ง revision ใหม่เป็นจุดบันทึกและคง start/end เดิมที่แก้ไว้ใน payload โดยไม่เขียนทับ activity ปัจจุบัน Dashboard ประกอบประวัติจากจุดเวลาเดิมและเลือก event_rev สูงสุดต่อ event_id ขั้นนี้ต้องทดสอบการดึงจริงใน Feed รวมถึง event หลายอันที่ใกล้กัน ก่อนรับงาน timeline

**ล็อกรูปแบบแล้ว 18 พ.ย.:** `last_event` มี `act_code`/`group_code`/`multitask`/`event_no` เป็นตัวเลขให้ Datatag · `timestamp` = end (rev 1) หรือเวลาส่ง (rev > 1) · ส่งคู่กับ `@msg/daydial/event` ต้องได้ PUBACK ทั้งคู่ · ดู [docs/rules.md ข้อ 6](rules.md)

gw1 บันทึกสถานะปัจจุบันและ `today_min` ลง LittleFS ทุก 60 วินาที เพื่อให้รีบูตกลางวันแล้วยอดไม่หาย ยอด `today_min` คำนวณจากเวลาที่รับรองแล้วรวมช่วงกิจกรรมที่กำลังทำเมื่อยาวอย่างน้อย 1 นาที เพิ่ม active duration เพียงครั้งเดียวแล้วแทนด้วย closed event เมื่อปิด ช่วง unknown ให้แสดงข้อมูลขาดหาย หาก private ให้นับ other ตามเว็บ บันทึกยอดต่อวันเพื่อให้ /week อ่านได้ และแก้ยอดย้อนหลังเมื่อ sleep backdate

NETPIE ใช้ `@shadow/data/update` ครอบ `data` และส่ง live event ผ่าน `@msg/daydial/event` การกำหนดเวลา Feed ใช้ `timestamp` ที่ระดับนอก data หน่วยมิลลิวินาที การเลือก Datatag เป็นขั้นที่ต้องทำก่อนข้อมูลจะถูกเก็บย้อนหลัง [NETPIE MQTT API](https://docs.netpie.io/mqtt-api.html) · [Device Configuration](https://docs.netpie.io/device-config.html)

## 7. Retry, ความขัดกัน และการรับงาน

**ข้อมูลไม่หายตามเว็บ** bed1 เก็บ ring buffer แล้วส่งตาม seq เมื่อ reconnect ทดสอบ Wi-Fi หาย 5 นาที gw1 เขียน event ลง LittleFS ก่อนส่ง ลบหลัง PUBACK ของเส้นทางส่งที่กำหนด ทดสอบเน็ตหาย 10 นาทีและ power cycle กลับมาภายใน 1 นาที

QoS 1 อาจส่งซ้ำและ PUBACK ยืนยันการรับที่ MQTT broker ผู้รับปลายทางต้องกันซ้ำและตรวจว่าข้อมูลถึงที่เก็บจริงสำหรับเกณฑ์ประวัติ ส่ง backlog ไป metrics/Feed และใช้เฉพาะข้อมูลที่ยังสดกับ rules ปัจจุบัน [MQTT 3.1.1](https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/os/mqtt-v3.1.1-os.html)

| ประเด็นที่ข้อมูลขัดกัน | สิ่งที่ตรวจพบและสถานะ |
| --- | --- |
| โน้ตบุ๊กดับแต่กฎเตียงทำงานต่อ | เจ้าของยืนยันให้เพิ่มเส้นทาง bed1 → gw1 โดยตรงเพื่อให้กฎเตียงยังทำงานสด แบบที่เลือกใช้ ESP-NOW ตามข้อ 3.1 รอทดสอบบนบอร์ดจริง |
| NETPIE TLS port | Gantt/3D และ handoff Phonlaphat (17 พ.ย.) ระบุ 8883 + CA cert คู่มือ NETPIE ปัจจุบันระบุ mqtt.netpie.io:1884 จึงใช้ 1884 เป็นค่า config อ้างอิงคู่มือบริการ และทดสอบ TLS กับ device จริงก่อนรับงาน |
| คำแนะนำ connection เดียว | ตกลง: **1 TLS** (NETPIE) + **1 MQTT ธรรมดา** (Mosquitto ในห้อง ไม่มี TLS กิน RAM น้อย) ตรงกับ handoff ที่ให้มี TLS connection เดียว Phonlaphat ยืนยัน RAM จากบอร์ดจริง |
| Dashboard desk1 | 3D บางข้อความยังระบุ desk1 แต่โมเดลอุปกรณ์และ ultrasonic ระบุย้ายมา gw1 แล้ว ใช้ bed1/cam1/gw1/laptop ในรายการสถานะ |
| Activity rules เต็ม | ได้ตารางจาก README ของ repo แล้ว (ข้อ 5) เหลือลำดับความสำคัญและ multitask ที่ต้องกำหนดเอง |

พอร์ต NETPIE ให้ยึดผลทดสอบ TLS จริงของ Phonlaphat แล้วแก้ตารางนี้ คู่มืออ้างอิง [NETPIE MQTT API](https://docs.netpie.io/mqtt-api.html)

## 7.1 เน็ตหลุดแล้วกลับมา: ส่งย้อนหลังหรือส่งปัจจุบัน

**หลักการ: ส่งทั้งสองอย่าง แต่แยกหน้าที่** ข้อมูลปัจจุบันใช้ตัดสินกิจกรรมและแสดงผลตอนนี้ ข้อมูลย้อนหลังใช้เติมประวัติและ metrics เท่านั้น **ไม่ใช้ตัดสินกิจกรรมปัจจุบัน**

| กรณี | ระหว่างหลุด | เมื่อกลับมา (ตามลำดับ) |
| --- | --- | --- |
| **อินเทอร์เน็ตหลุด** (gw1 → NETPIE) | gw1 ตัดสินกิจกรรมและหมุนเข็มต่อปกติ (ทำในเครื่อง) event ที่ปิดแล้วเขียนต่อท้ายคิวใน LittleFS · Shadow ไม่เก็บ (ใช้แค่ค่าล่าสุด) · raw sample ระหว่างหลุดไม่เก็บ กราฟ raw จะมีช่องว่าง | 1) ส่ง **Shadow ปัจจุบันเต็ม** ก่อน ให้ Dashboard ถูกทันที 2) ส่ง **event ย้อนหลังจากเก่าไปใหม่** ทีละอัน รอ PUBACK แล้วลบออกจากคิว เว้น ~200 ms ต่ออัน 3) event ใหม่ที่ปิดระหว่างนี้ต่อท้ายคิวเดียวกัน ลำดับจึงไม่สลับ |
| **Wi-Fi ของ bed1 หลุด / Mosquitto ดับ / โน้ตบุ๊กดับ** | bed1 เก็บข้อความใน ring buffer · gw1 ใช้ข้อมูลเตียงสดจาก ESP-NOW (ข้อ 3.1) · กล้องและ pc1 หมดอายุ → โต๊ะ = unknown | bed1 ส่ง**ข้อความสดก่อน** แล้วส่ง backlog ตาม `seq` · gw1 กันซ้ำด้วย (node_id, boot_id, seq) และใช้ backlog แค่นับ PDR/ประวัติ |
| **gw1 ไฟดับ** | — | บูตใหม่ได้ `boot_id` ใหม่ · อ่านสถานะ + `today_min` + คิว event จาก LittleFS · ส่ง Shadow แล้วส่งคิวต่อ |
| **alert ระหว่างเน็ตหลุด** | bot ส่ง Telegram ไม่ได้ | bot ส่งเฉพาะ alert ที่อายุไม่เกิน 10 นาที ที่เก่ากว่านั้นทิ้ง (เตือนช้าไม่มีประโยชน์) |

- **เวลาใน event ย้อนหลัง:** ใช้ `start`/`end` เดิมตอนเกิดจริง และใส่ `timestamp` (ms) ระดับนอก data = เวลา `end` ให้ Feed วางจุดตรงเวลาจริง ไม่ใช่เวลาที่ส่ง
- **ยังไม่มีเวลา NTP** (บูตตอนเน็ตหลุด): ESP32 ไม่มีนาฬิกาจริง ให้ gw1 จด `millis()` ตอนเริ่ม/จบกิจกรรมไว้ก่อน เมื่อได้ NTP แล้วค่อยแปลงเป็น Unix (`ts = ntp_now - (millis_now - millis_event)`) ถ้ารีบูตซ้ำก่อนได้ NTP event ช่วงนั้นทิ้ง
- **คิวเต็ม:** จำกัด 1,000 event (~150 KB) ถ้าเต็มลบอันเก่าสุดและนับ `dropped_events` ใน Shadow
- **การ reconnect ต้องไม่ block loop:** ลองต่อใหม่ทุก 5 วินาทีแบบไม่รอ (non-blocking) ระหว่างนั้นเซนเซอร์ rules และ servo ต้องทำงานต่อ

| กรณีรับงาน | ผลที่ต้องตรวจ |
| --- | --- |
| กล้อง → YOLO | ดึง VGA JPEG ทุก 5 วินาที 1 ชั่วโมงไม่รีเซ็ต ใส่หนังสือให้เห็น label book ที่ daydial/node/cam1 |
| bed1 live + replay | sensor JSON ทุก 5 วินาที ปุ่มเริ่ม/หยุดอาบน้ำได้ ปิด Wi-Fi 5 นาทีแล้ว seq unique ครบ replay ไม่เปลี่ยน activity ปัจจุบันผิด |
| Gateway + Dashboard | ค่าแสงที่โต๊ะและสถานะโต๊ะมาถึง Shadow กิจกรรม เข็มและ Dashboard ตรงกัน เก็บ raw Feed ได้ |
| Privacy | กดปุ่มหรือ /private แล้ว bridge หยุดดึงภาพภายใน 5 วินาที (log ไม่มีการเรียก /capture), นับ other/private, LED เหลือง, เปิด bridge ใหม่ระหว่าง private แล้วไม่ดึงภาพ, กลับโหมดปกติได้ |
| Alerts/Bot | 90 นาทีเกม/วิดีโอ, 60 นาทีนั่ง, LDR มืดตอนอ่าน พร้อม cooldown /today /week /gym /class /private ทำงานตามสัญญาที่ตกลง |
| Timeline/totals | reload แล้วยังเห็น history, retry ไม่บวกเวลาซ้ำ, ข้ามเที่ยงคืนและ sleep backdate ถูกต้อง |
| ปิดโน้ตบุ๊ก | ขณะบอร์ดและ AP ยังเปิด ให้ขยับเตียงและกดปุ่มอาบน้ำหลังปิดเครื่อง ตรวจว่า gw1 ได้ seq ใหม่ทาง ESP-NOW ใช้ผลกับ rules/timer ต่อเนื่อง และแสดง bed1 online/laptop offline เปิดเครื่องอีกครั้งแล้วตรวจว่า MQTT replay ไม่เปลี่ยนกิจกรรมปัจจุบันหรือนับเวลาซ้ำ |
| ขาดข้อมูลทั้งสองทาง | ตัดการส่งจาก bed1 ทั้ง MQTT และ ESP-NOW ตรวจว่า gw1 แสดง bed1 offline หลังข้อมูลหมดอายุ แล้วรับข้อมูลสดอีกครั้งเมื่อเปิดเส้นทางกลับ |
| Power/internet failure | ตัดเน็ต 10 นาทีระหว่างเปลี่ยนกิจกรรม 3 ครั้ง: เข็มยังหมุน, กลับมาแล้ว Shadow ถูกก่อน แล้ว event 3 อันขึ้น Feed ตามเวลาจริงเรียงถูก ไม่ซ้ำ · power cycle gw1 แล้ว `today_min` ไม่หาย กลับมาทำงานใน 1 นาที |

เอกสารนี้ผ่านการตรวจเทียบเว็บและตรวจ JSON ตัวอย่าง การยืนยันจากทีมและการทดสอบอุปกรณ์/NETPIE จริงยังเป็นงานรับรอง implementation
