# บทพรีเซนต์: Pornpipat — System Architect & Integration

DayDial · 2110356 Embedded System · เตรียมพรีเซนต์ 8 ธ.ค. 2026
อ่านคู่กับ: [architecture.md](architecture.md) · [message-format.md](message-format.md) · [rules.md](rules.md) · [handoff/04](handoff/04-pornpipat-architect.md)

---

## 1. หน้าที่ของผมในประโยคเดียว

> **ผมออกแบบให้ทุกส่วนคุยกันได้ และเขียน "สมอง" ของ gw1 ที่ตัดสินว่าผู้ใช้กำลังทำอะไร**

แบ่งเป็น 3 ชั้น:

| ชั้น | สิ่งที่ผมทำ | ไฟล์ |
|---|---|---|
| **ออกแบบระบบ** | ไดอะแกรมสถาปัตยกรรม, เลือกว่าอะไรรันที่ไหน, พฤติกรรมเมื่อส่วนใดส่วนหนึ่งล้ม | `docs/architecture.md` |
| **สัญญาระหว่างทีม** | Topic MQTT + JSON ทุกข้อความ (v1.4 ล็อก 17 พ.ย.) ทุกคนเขียนโค้ดตามนี้ | `docs/message-format.md` |
| **ตัวตัดสินใจ (rules + timer)** | C++ บน gw1: รวมข้อมูลทุก sensor → กิจกรรม → เข็ม, event, alert · unit test 23 ข้อ | `firmware/gateway/src/rules.h/.cpp`, `test/test_rules/` , `docs/rules.md` |

งานเพิ่มเติมตาม handoff: `yolo_bridge.py` (ภาพ → YOLO → labels), `pc_watcher.py`, กล่องนาฬิกา, ปุ่ม privacy + LED, ตาราง accuracy, demo plan

---

## 2. ภาพระบบ (ใช้เป็นสไลด์แรก)

```
[bed1 ESP32] vibration + IR + ปุ่มอาบน้ำ
     │ ESP-NOW (เข้ารหัส + ACK + retry)  ← ไม่ผ่านโน้ตบุ๊ก
     ▼
[gw1 ESP32 ในนาฬิกา] LDR + ultrasonic ──► rules.cpp (ของผม) ──► servo เข็ม 6 กลุ่ม
     ▲ labels / category / คำสั่ง (MQTT ผ่าน Mosquitto)      ├─► NETPIE (TLS) ─► Dashboard
     │                                                       └─► daydial/gw/alert ─► Telegram
[cam1 ESP32-CAM] ─JPEG ในห้องเท่านั้น─► [Laptop: YOLOv8n → labels, ลบภาพทันที]
```

**จุดที่ต้องพูดให้ชัด:** AI (YOLO) อยู่บนโน้ตบุ๊ก เพราะ ESP32 รัน YOLO ไม่ได้ แต่ **การตัดสินใจแบบ real-time อยู่บน gw1** โน้ตบุ๊กไม่เคยสั่งเข็มเอง แค่ส่ง "สิ่งที่เห็น" มาให้

---

## 3. หลักการออกแบบ (หัวใจของการพรีเซนต์)

### หลักที่ 1 — ตัดสินใจที่ขอบ (Decide at the edge)
- กฎทั้งหมดรันบน gw1 ไม่ใช่บน cloud หรือโน้ตบุ๊ก
- **ทำไม:** เน็ตหลุดหรือโน้ตบุ๊กดับ เข็มยังหมุน เวลายังนับ ได้คะแนน Architecture & Data Flow (real-time decision บน gateway)
- **หลักฐาน:** `test_bed_works_when_laptop_off` — ปิดแหล่งกล้อง/pc แล้วกฎเตียงยังตัดสินได้

### หลักที่ 2 — ระบบเสื่อมอย่างสง่างาม (Graceful degradation)
ทุก input มี "อายุ" (stale 15 วิ) ข้อมูลเก่าไม่ถูกใช้ตัดสิน

| สิ่งที่ล้ม | ระบบยังทำอะไรได้ |
|---|---|
| โน้ตบุ๊กดับ | ไม่มี YOLO/pc1 → โต๊ะ = unknown แต่เตียงยังทำงาน (ESP-NOW ตรง) |
| อินเทอร์เน็ตหลุด | เข็ม + timer ทำงานต่อ, event เข้าคิว LittleFS, กลับมาส่ง Shadow ปัจจุบันก่อน แล้ว event เก่า→ใหม่ |
| กล้องดับ | ใช้ ultrasonic + category ของ pc1 แทน |
| gw1 รีบูต | `restore()` คืนกิจกรรมเดิม + `today_min` จาก LittleFS |

### หลักที่ 3 — แยกชั้น: "AI เห็น" แยกจาก "กฎตัดสิน"
- YOLO ตอบแค่ว่า **เห็นอะไร** (`person`, `book`, `cup` …) ส่งเป็น labels
- `rules.cpp` ตอบว่า **กำลังทำอะไร** โดยรวมกับเตียง, ultrasonic, LDR, pc1
- **ทำไม:** เปลี่ยนโมเดล AI ได้โดยไม่แตะกฎ, ทดสอบกฎได้โดยไม่ต้องมีกล้อง
- ตอบกรรมการ: "if-else อย่างเดียวไม่ใช่ AI" → **AI ของเราคือ YOLOv8n** กฎใช้ผลของ AI ไปสั่ง actuator (M4)

### หลักที่ 4 — โค้ดทดสอบได้บนคอม (Testable by design)
- `rules.*` เป็น **C++ ล้วน ไม่ include Arduino** เวลาเป็นพารามิเตอร์ (`tick(now)`) ไม่เรียก `millis()` เอง
- จึงจำลอง 20 นาทีได้ในเสี้ยววินาที → **23 unit tests** รันด้วย `pio test -e native_win`
- API เล็ก: `onBed / onCam / onPc / onPhone / onDesk / onLight` → `tick()` → `Output{events, alerts, activityChanged}`
- Phonlaphat เรียกใช้ใน `main.cpp` ได้โดยไม่ต้องรู้ข้างใน

### หลักที่ 5 — กันการกระพริบและสัญญาณหลอก (Robust to noise)
- **Anti-flicker 4 ใน 5:** ตัดสินทุก 5 วิ เปลี่ยนกิจกรรมเมื่อ 4 ใน 5 ผลล่าสุดตรงกัน (~20 วิ) — เดินผ่านกล้องไม่ทำให้เข็มสะบัด
- **กิจกรรม < 1 นาทีไม่นับ:** A → B(สั้น) → A = ต่อ A เดิม · ทำได้เพราะ event ถูก "พัก" (held) ไว้ 1 นาทีก่อนส่ง
- **ถ้วยข้างคีย์บอร์ดไม่ใช่การกิน** (กาแฟ) แต่ชาม = กินเสมอ
- **ผู้ใช้สั่งเอง (private / gym / class / shower) เปลี่ยนทันที** ไม่ต้องรอ 4/5

### หลักที่ 6 — ลำดับความสำคัญชัดเจน (เช็กบนลงล่าง เจอแล้วหยุด)
```
1 private  >  2 gym/class (bot)  >  3 shower  >  4 sleep/nap  >  5 bed_rest
>  6 โต๊ะ: eating → reading → คอม → phone  >  7 outside  >  8 away/unknown
```
- เหตุผล: สิ่งที่ผู้ใช้สั่งเองชนะเสมอ → หลักฐานเตียงชัดและต้องนับแม้โน้ตบุ๊กดับ → ค่อยใช้กล้อง
- ถ้าโต๊ะเข้าหลายกฎ (กินข้าว + ดูวิดีโอ) ใช้ตัวบนสุด + tag `multitask` เวลานับให้กิจกรรมหลักเดียว ไม่นับซ้ำ

### หลักที่ 7 — เวลาจริง ไม่ใช่เวลาที่ตรวจพบ
- **Sleep back-dating:** นิ่ง 20 นาทีถึงรู้ว่าหลับ แต่ **เวลาเริ่มนอน = ขยับครั้งสุดท้าย** (ละเอียด 5 วิ) ห้องมืด (LDR ≤ 1500) ลดเหลือ 5 นาที
- ถ้า event ก่อนหน้าส่งขึ้น cloud ไปแล้ว → ส่ง `event_rev + 1` ด้วย `event_id` เดิม ผู้รับ upsert เก็บ rev สูงสุด ไม่บวกซ้ำ
- **nap** = นอนที่เริ่ม 09:00–17:59 และสั้นกว่า 90 นาที (ตัดสินตอนปิด event)

### หลักที่ 8 — ข้อความทุกอันระบุตัวตนได้และกันซ้ำได้ (Message envelope)
ทุก JSON มี `v`, `node_id`, `boot_id`, `seq`, `ts`
- `(node_id, boot_id, seq)` = ID ไม่ซ้ำ → QoS 1 ส่งซ้ำได้ ผู้รับกันซ้ำเอง
- `boot_id` แยก seq ที่เริ่มใหม่หลังรีบูต
- `seq` ให้ PM นับ PDR (packet delivery ratio)
- `node_id` ทุกข้อความ → เพิ่มโหนดใหม่ได้โดยไม่แก้ format (**Scalability**)
- เวลาเป็น Unix วินาที (ไม่ใช่ ISO string) เพราะ JSON เล็กลง สำคัญกับ TLS บน ESP32 ที่ RAM น้อย
- คำนวณขนาดข้อความ → กำหนด `setBufferSize(1024)` ทั้งสอง MQTT client (labels ~300 B, Shadow ~530 B เกินค่าเริ่มต้น 256)

### หลักที่ 9 — Privacy by design
- ภาพจากกล้อง **ไม่ออกนอก Wi-Fi ห้อง** ถูกลบทันทีหลัง YOLO ไม่บันทึก ไม่ขึ้น cloud ไม่ส่ง Telegram
- pc_watcher ส่งแค่ **category** (game/video/class/work/social/other) ไม่ส่งชื่อหน้าต่าง
- gw1 เป็น **เจ้าของสถานะ private ที่เดียว** publish `daydial/gw/privacy` แบบ **retained**
  - yolo_bridge ห้ามดึงภาพจนกว่าจะรู้สถานะ (เปิดโปรแกรมใหม่ระหว่าง private ก็ไม่ถ่าย)
  - labels ที่หลุดมาระหว่าง private ถูก gw1 ทิ้งอีกชั้น
- private เป็นลำดับ 1 ชนะทุกกฎ นับเป็น other, LED เหลือง

### หลักที่ 10 — ประวัติไม่หายแม้ reload (last_event)
- ปัญหา: `@msg/daydial/event` เป็นข้อความสด Dashboard reload แล้วหาย และ NETPIE Feed เก็บเฉพาะ Shadow
- วิธี: ส่ง event 2 ทาง — `@msg` + Shadow `last_event` (มี `act_code`, `group_code` เป็นตัวเลขให้ Datatag/กราฟ) · `timestamp` = เวลา `end` จริง event ที่ส่งย้อนหลังจึงวางจุดถูกเวลา

---

## 4. Flow การทำงานของ rules.cpp (สไลด์อธิบายโค้ด)

```
bed1 ─┐                                    ┌─► out.events  → @msg/daydial/event + Shadow last_event (+ คิว LittleFS)
cam1 ─┤  onBed / onCam / onPc / onPhone    │
pc1  ─┼──────────────────────► Decider ────┼─► out.alerts  → daydial/gw/alert → Telegram
desk ─┤  onDesk / onLight (ทุก 1 วิ) tick() │
cmd  ─┘  setPrivate / setManual            └─► activityChanged → servo + state Shadow
```

ใน `tick(now)` ทุก 5 วินาที:
1. `evaluate()` — ไล่ลำดับความสำคัญ 1→8 ได้กิจกรรมผู้สมัคร (`rules.cpp:166`)
2. ใส่ใน window 5 ช่อง → ถ้า 4/5 ตรงกัน (หรือเป็นคำสั่งผู้ใช้) → `switchTo()`
3. `switchTo()` ปิด event เดิม → พักไว้ (held) 1 นาที → ส่ง
4. `checkAlerts()` — นั่ง 60 นาที / เกม-วิดีโอ 90 นาที / อ่านในที่มืด 30 วิ, cooldown 30 นาที/ชนิด

ตัวอย่างกฎโต๊ะ (ต้องเห็น `person` ก่อน):

| เห็น | กิจกรรม | กลุ่มบนเข็ม |
|---|---|---|
| person + book | reading | study 45° |
| person + keyboard/mouse/laptop + pc1=video | video | entertainment 75° |
| person + bowl | eating | eating 105° |
| person + cell phone (ไม่มี book) | phone | entertainment |
| ultrasonic เห็นคนแต่ไม่เข้ากฎ | desk | other 165° |

---

## 5. ทำงานร่วมกับคนอื่นอย่างไร (Integration)

| ผมให้ | ผู้รับ | ผมได้รับ | ผู้ให้ |
|---|---|---|---|
| message format v1.4 | ทุกคน | ที่เรียก rules ใน loop ของ gw1, ค่า LDR/ultrasonic | Phonlaphat |
| `rules.h/.cpp` API | Phonlaphat (`main.cpp` เรียกแล้ว) | bed1 ตาม format, URL `/capture` ของ cam1 | Mewatee |
| รูปแบบ alert + `daydial/gw/privacy` | Narawin (bot) | คำสั่งที่ bot ต้องใช้ (/private /gym /class) | Narawin |
| accuracy + YOLO inference time | Napatpong (PM) | — | — |

**ตัวอย่างงาน integration จริง:** เทียบโค้ด `bed1_mqtt.ino` กับสเปก (18 พ.ย.) เจอว่า bed1 ส่งทุกครั้งที่ vib เปลี่ยน (~10 msg/วิ) จะท่วม inbox 4 ช่องของ gw1 → สเปกให้ vib ส่งตามรอบ 5 วิอย่างเดียว · ออกแบบ `daydial/gw/ack` + ตัวนับ `rx/dup/late` ใน Shadow ให้รู้ว่า bed1 ส่งถึง gw1 จริง (ไม่ใช่แค่ถึง broker)

---

## 6. สถานะงาน (ตาม repo ณ 5 ธ.ค. หลัง pull ทุก branch)

| งาน | สถานะ |
|---|---|
| `architecture.md` + ไดอะแกรม | ✅ |
| `message-format.md` v1.4 | ✅ ล็อก 17 พ.ย. |
| `rules.h/.cpp` + 23 unit tests + `rules.md` | ✅ 18 พ.ย. · merge แล้ว · Phonlaphat ต่อเข้า `main.cpp` แล้ว (rules run ทุกข้อความ) |
| `laptop/yolo_bridge.py` | ⚠️ **ยังไม่มีใน repo ทุก branch** (มีแค่ `tools/cam_yolo_viewer.py` ของ Phonlaphat ที่แสดงกรอบ YOLO แต่ไม่ publish labels) |
| `tools/pc_watcher.py` | ⚠️ ยังไม่มีใน repo |
| `docs/enclosure/`, `docs/metrics/accuracy.md`, `docs/demo-plan.md` | ⚠️ ยังไม่มีไฟล์ |

> ถ้าทำเสร็จแล้วแต่ยังไม่ได้ push ให้ push ก่อนพรีเซนต์ — กรรมการดู commit history และ M4 ต้องเห็นสาย cam1 → YOLO → rules → servo ครบ

---

## 7. บทพูด ~5 นาที

1. **(30 วิ) บทบาท** — "ผมเป็น System Architect ดูแล 3 เรื่อง: ภาพรวมระบบ, สัญญาข้อความระหว่างบอร์ด, และตัวตัดสินกิจกรรมบน gw1"
2. **(60 วิ) สถาปัตยกรรม** — ชี้ไดอะแกรม: เตียงคุยกับนาฬิกาตรงด้วย ESP-NOW, กล้องส่งภาพให้โน้ตบุ๊กรัน YOLO, ทุกอย่างมารวมที่ gw1 ซึ่งตัดสินแล้วหมุนเข็ม ส่ง cloud และเตือนผ่าน Telegram
3. **(60 วิ) ทำไมออกแบบแบบนี้** — ตัดสินที่ขอบ (เน็ตหลุดยังทำงาน), แยก AI กับกฎ, ทุก input มีอายุ, ข้อความกันซ้ำได้ด้วย node_id/boot_id/seq
4. **(90 วิ) Rules** — ลำดับความสำคัญ, 4 ใน 5, < 1 นาทีไม่นับ, ย้อนเวลานอน, ถ้วยกาแฟไม่ใช่กินข้าว · โชว์ `pio test` ผ่าน 23 ข้อ
5. **(30 วิ) Privacy** — ภาพไม่ออกจากห้อง, ปุ่ม private หยุดกล้องจริงด้วย retained topic
6. **(30 วิ) ผลวัด** — accuracy (rule vs บันทึกผู้ทดสอบ), YOLO ms/frame, latency กล้อง→เข็ม

---

## 8. คำถามที่น่าจะโดนถาม (Q&A prep)

**Q: AI อยู่ตรงไหน if-else ไม่ใช่ AI หรือเปล่า?**
A: AI คือ YOLOv8n (pre-trained COCO, Ultralytics) แปลงภาพเป็น object labels · rules บน gw1 ใช้ผลของ AI ร่วมกับ sensor อื่นสั่ง servo — นี่คือ M4: AI output ขับ actuator

**Q: ทำไมไม่รัน YOLO บน ESP32?**
A: ESP32 RAM ~520 KB ไม่พอสำหรับ YOLO · ESP32-CAM ทำหน้าที่ sensor (อ่านภาพด้วย firmware ของเราเอง) โน้ตบุ๊กทำ inference

**Q: ถ้าโน้ตบุ๊กดับล่ะ?**
A: เตียงส่งตรงหา gw1 ทาง ESP-NOW กฎเตียง (sleep/bed_rest/shower) ยังทำงาน เข็มยังหมุน ส่วนโต๊ะเป็น unknown เพราะข้อมูลกล้องหมดอายุใน 15 วิ

**Q: ทำไมต้อง 4 ใน 5? ทำไมไม่ 3 ใน 5?**
A: trade-off ระหว่างความเร็วกับความนิ่ง · 4/5 ≈ 20 วิ ยอมรับได้สำหรับกิจกรรมระดับนาที และกันเดินผ่านกล้องได้ · ค่าอยู่ใน `Config` ปรับได้จากผลทดสอบจริง

**Q: นอนแต่ตรวจเจอหลัง 20 นาที เวลานอนผิด 20 นาทีไหม?**
A: ไม่ เราย้อนเวลาเริ่มไปที่ขยับครั้งสุดท้าย ถ้า event ก่อนหน้าส่งไปแล้วจะส่ง revision ใหม่ ผู้รับเก็บ rev สูงสุด

**Q: QoS 1 ส่งซ้ำได้ เวลาไม่บวกซ้ำเหรอ?**
A: ทุกข้อความมี (node_id, boot_id, seq) และ event มี event_id + event_rev ผู้รับ upsert ไม่ใช่ append

**Q: ทดสอบกฎยังไง?**
A: rules เป็น C++ ล้วน รับเวลาเป็นพารามิเตอร์ → native unit test 23 ข้อบนคอม (`pio test -e native_win`) ครอบคลุม anti-flicker, multitask, backdate, private, alerts, restore หลังรีบูต

**Q: Scalability?**
A: ทุกข้อความมี `node_id` gw1 แยกตาม node · เพิ่มเตียง/กล้องตัวที่สองได้โดยไม่เปลี่ยน format

**Q: Security?**
A: gw1 → NETPIE ใช้ TLS (E5) · Mosquitto มี username/password ปิด anonymous · ESP-NOW เข้ารหัส (LMK/PMK อยู่ใน config ไม่ push)

**Q: ข้อจำกัดที่รู้?**
A: rules ต้องมีเวลา NTP ก่อน · event ที่ held ตอนไฟดับหายได้ ≤ 1 นาที · แก้ย้อนหลังได้ 8 event ล่าสุด · threshold ต้อง calibrate กับห้องจริง (ดู `rules.md` ข้อ 8)

---

## 9. คำสั่งที่ใช้โชว์ตอน demo

รัน unit test:
```powershell
cd firmware/gateway; pio test -e native_win
```

ดูว่า gw1 ได้รับ bed1 จริง (บนโน้ตบุ๊ก):
```bash
mosquitto_sub -h localhost -u <user> -P <pass> -t daydial/node/bed1 -t daydial/gw/ack -v
```
