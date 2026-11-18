# Rules ของ gw1, last_event และ ACK ของ bed1

เจ้าของ: Pornpipat · 18 พ.ย. 2026 · โค้ด: `firmware/gateway/src/rules.h`, `rules.cpp` · เทสต์: `firmware/gateway/test/test_rules/` (23 ข้อ ผ่าน)

ต้นฉบับกฎ: ตาราง Activity rules ใน README + `docs/message-format.md` ข้อ 5, 5.1 เอกสารนี้บันทึก**รายละเอียดที่ต้องตัดสินเพิ่ม**ตอนเขียนโค้ด

## 1. โครงสร้าง

`rules.*` เป็น C++ ล้วน (ไม่ใช้ Arduino) จึงเทสต์บนคอมได้ `main.cpp` ป้อนข้อมูลแล้วเรียก `tick()` ทุก 1 วินาที

```
bed1 ─┐                                   ┌─► out.events  → @msg/daydial/event + Shadow last_event (+ คิว LittleFS)
cam1 ─┤  onBed/onCam/onPc/onPhone         │
pc1  ─┼─────────────────────► Decider ────┼─► out.alerts  → daydial/gw/alert
desk ─┤  onDesk/onLight (ทุก 1 วิ)  tick() │
cmd  ─┘  setPrivate/setManual             └─► activityChanged → เข็ม + state Shadow
```

## 2. กิจกรรม กลุ่ม และลำดับ

`act_code` คือเลขที่ส่งขึ้น Feed **ห้ามสลับลำดับ เพิ่มได้แค่ท้ายตาราง**

| act_code | activity | กลุ่ม (เข็ม) | ลำดับ | เงื่อนไข |
| --- | --- | --- | --- | --- |
| 0 | unknown | other | 8 | หลักฐานไม่พอ เช่น ultrasonic อ่านไม่ได้และเตียงไม่สด |
| 1 | private | other | 1 | ปุ่ม privacy / `/private` |
| 2 | gym | outside | 2 | `/gym` (manual) |
| 3 | class | study | 2 | `/class` (manual) |
| 4 | shower | other | 3 | `shower_on=true` จาก bed1 |
| 5 | sleeping | sleep | 4 | IR บนเตียง + `vib=0` ต่อเนื่อง 20 นาที (**5 นาทีถ้า LDR ≤ 1500**) |
| 6 | nap | sleep | 4 | sleeping ที่**เริ่ม 09:00–17:59 และยาว < 90 นาที** (ตัดสินตอนปิด event) |
| 7 | bed_rest | other | 5 | IR บนเตียง ยังไม่ถึงเกณฑ์นอน |
| 8 | eating | eating | 6 | person + **bowl** หรือ person + **cup ที่ไม่มีคอม/หนังสือ** |
| 9 | reading | study | 6 | person + book |
| 10–14 | game / video / class / work / social | ent / ent / study / study / ent | 6 | person + keyboard/mouse/**laptop** + category จาก pc1 |
| 15 | computer | study | 6 | เหมือนข้างบนแต่ pc1 ไม่สดหรือ category = other |
| 16 | phone | entertainment | 6 | person + cell phone และไม่มี book |
| 17 | desk | other | 6 | ultrasonic/กล้องเห็นคน แต่ไม่เข้ากฎข้างบน |
| 18 | outside | outside | 7 | ping มือถือหาย > 600 วิ (ผลไม่เก่ากว่า 120 วิ) และโต๊ะว่าง |
| 19 | away | other | 8 | โต๊ะว่าง เตียงว่าง ยังไม่ถึงเกณฑ์ outside |

`group_code`: 0 sleep · 1 study · 2 entertainment · 3 eating · 4 outside · 5 other (มุม 15/45/75/105/135/165°)

### สิ่งที่ตัดสินเพิ่มจาก README (ปรับได้ใน `Config`)

1. **ถ้วยข้างคอมไม่นับว่ากิน** README บอก "bowl หรือ cup" แต่ถ้วยกาแฟข้างคีย์บอร์ดจะทำให้ทั้งวันกลายเป็น eating จึงนับ cup เฉพาะตอนไม่มีคอมหรือหนังสือ ส่วนชามนับเสมอ (กินข้าว + ดูวิดีโอยังเป็น eating และติด multitask ตามสเปก)
2. **laptop นับเป็นคอม** เพิ่มจาก keyboard/mouse เพราะโน้ตบุ๊กมักไม่เห็นเมาส์
3. **computer → study** ถ้าไม่รู้ category นั่งพิมพ์ที่โต๊ะส่วนใหญ่เป็นงาน · **phone → entertainment**
4. **bed_rest → other** (ยังไม่หลับ ไม่นับเป็นเวลานอน)
5. **desk** แยกจาก unknown: รู้ว่ามีคนแต่ไม่รู้ทำอะไร Dashboard แสดงต่างกันได้
6. **กล้องดับแต่ ultrasonic เห็นคน** และ pc1 ยังสดพร้อม category → ใช้ category (โน้ตบุ๊กเปิดแต่กล้องเสีย)
7. **ปุ่มอาบน้ำ** ใช้ `shower_on` (สถานะ) ไม่ใช้ `btn` ตามสเปก ข้อมูลเตียงไม่สด 15 วิ = shower หลุด

## 3. Anti-flicker, กิจกรรมสั้น, multitask

- ตัดสิน 1 ครั้งทุก 5 วินาที เก็บ 5 ผลล่าสุด **กฎอัตโนมัติ (ลำดับ 4–8) เปลี่ยนเมื่อ 4 ใน 5 ตรงกัน** (≈ 20 วินาที)
- **ลำดับ 1–3 (ผู้ใช้สั่ง) เปลี่ยนทันที** ทั้งตอนเข้าและตอนออก ปิด private แล้วใช้ผลตัดสินล่าสุดทันที
- **กิจกรรมสั้นกว่า 1 นาทีไม่เกิด event:**
  - A → B (สั้น) → A = ต่อ A เดิม เวลาเริ่มไม่เปลี่ยน B หายไป
  - A → B (สั้น) → C = เวลาของ B ยกให้ C
  - ทำได้เพราะ event ที่ปิดแล้วถูก "พัก" (held) ไว้จนกิจกรรมถัดไปยาวครบ 1 นาทีแล้วค่อยส่ง (`today_min` นับ held ด้วย ยอดไม่หาย)
- **multitask:** ลำดับ 6 เข้าได้หลายกฎในผลเดียว → ใช้กิจกรรมที่อยู่ก่อน · tag `multitask` ติดกับกิจกรรมเมื่อเห็น ≥ 3 ใน 5 ผล

## 4. นอน: ย้อนเวลา และแก้ event ที่ส่งไปแล้ว

- ทุก sample ที่ `on_bed=1` และ `vib>0` บันทึก "ขยับล่าสุด" · ขึ้นเตียงใหม่หรือข้อมูลขาด > 15 วิ เริ่มนับใหม่
- พอนิ่งครบเกณฑ์ **เวลาเริ่มนอน = ขยับล่าสุด** ไม่ใช่ตอนที่ตรวจพบ (ละเอียดระดับ 5 วิ)
- event ก่อนหน้าที่ทับช่วงนี้:
  - ยังพักอยู่ (held) → แก้ `end` ได้เลย
  - ส่งไปแล้ว → ส่ง **`event_rev` +1** ด้วย `event_id` เดิม `end` ใหม่ = เวลาเริ่มนอน (สั้นสุดเหลือ 0 วิ) gw1 ลดยอด `today_min` ส่วนที่ถูกตัด (`prevEnd → end`)
- ผู้รับ (Dashboard/bot) **upsert ด้วย event_id เก็บ rev สูงสุด** ห้ามบวกซ้ำ

## 5. Alerts → `daydial/gw/alert`

| alert | เงื่อนไข | นับใหม่เมื่อ |
| --- | --- | --- |
| sitting_too_long | ultrasonic เห็นคนต่อเนื่อง 60 นาที | ไม่เห็นคนต่อเนื่อง 60 วิ (ลุกจริง) |
| entertainment_too_long | game/video ต่อเนื่อง 90 นาที (สลับเกม ↔ วิดีโอยังนับต่อ) | ออกจาก game/video |
| too_dark_reading | reading และ LDR ≤ 1500 ต่อเนื่อง 30 วิ | ไม่ใช่ reading หรือไฟสว่าง |

แต่ละชนิดเตือนได้ครั้งเดียวต่อ 30 นาที payload ตามสเปกข้อ 4 (`alert`, `activity`, `duration_s` + envelope)

## 6. last_event: ประวัติกิจกรรมใน NETPIE Feed

ปัญหา: `@msg/daydial/event` เป็นข้อความสด reload หน้า Dashboard แล้วหาย และ Feed เก็บได้เฉพาะ Shadow

ออกแบบ: ทุก event ส่ง **2 ทาง** ถือว่าสำเร็จเมื่อได้ PUBACK ทั้งคู่ ถ้าไม่สำเร็จจะต่อท้ายคิว LittleFS แล้วส่งใหม่ทั้งคู่

1. `@msg/daydial/event` — JSON เต็ม (ข้อ 6 ของสเปก) ให้หน้าเว็บ/บอทที่เปิดอยู่
2. Shadow partial update:

```json
{
  "data": {
    "last_event": {
      "event_id": "gw1-gw-a010-17", "event_rev": 1, "event_no": 17,
      "activity": "reading", "group": "study", "act_code": 9, "group_code": 1,
      "multitask": 0, "tags_json": "[]",
      "start": 1794826800, "end": 1794830400, "duration_s": 3600
    }
  },
  "timestamp": 1794830400000
}
```

| เรื่อง | กติกา |
| --- | --- |
| `timestamp` (ms) | rev 1 = **เวลา `end`** → event ที่ส่งย้อนหลังหลังเน็ตกลับมาวางจุดใน Feed ตรงเวลาจริง · rev > 1 = **เวลาที่ส่ง** เพื่อไม่ทับจุด rev 1 |
| ทำไมมีทั้งชื่อและเลข | Feed/กราฟของ NETPIE ใช้ค่าตัวเลข จึงมี `act_code`, `group_code`, `multitask`, `event_no`, `event_rev` ไว้ทำ Datatag ส่วนชื่อไว้แสดงผล |
| ไม่ทับ state ปัจจุบัน | อยู่ใต้ `last_event` แยกจาก `activity`/`group` ของ state |
| ซ้ำได้ | QoS 1 + คิวส่งซ้ำได้ ผู้รับ upsert ด้วย (`event_id`, `event_rev` สูงสุด) |

**Datatag ที่ต้องตั้งใน NETPIE (Phonlaphat):** `last_event.act_code`, `last_event.group_code`, `last_event.duration_s`, `last_event.start`, `last_event.end`, `last_event.event_no`, `last_event.event_rev`, `last_event.multitask`

**Dashboard (Narawin) อ่านประวัติ:** ดึง Feed ช่วงวันที่ต้องการ → แต่ละจุดเป็น 1 event (เวลาจุด = end) → จับกลุ่มด้วย `event_no` + `boot_id` ถ้ามี rev ซ้ำให้ใช้ rev สูงสุด → แปลง `act_code` เป็นชื่อด้วยตารางข้อ 2 · ยอดวันนี้ใช้ `today_min` ใน Shadow ได้เลย

## 7. bed1 ส่งแล้ว รู้ได้อย่างไรว่าถึง gw1

`[MQTT ACK]` ใน Serial ของ bed1 แปลว่า **Mosquitto บนโน้ตบุ๊กได้รับแล้ว** ยังไม่ได้แปลว่า gw1 ได้รับ เพราะ gw1 อาจหลุดจาก broker อยู่ ตอนนี้ gw1 ยืนยันได้ 3 ทาง:

| วิธี | ดูที่ไหน | ใช้ตอนไหน |
| --- | --- | --- |
| **ACK ระดับแอป** | gw1 ส่ง `daydial/gw/ack` ทุกครั้งที่รับ bed1: `{"ack_node":"bed1","ack_boot_id":"…","ack_seq":42,…}` (ส่งทั้งของใหม่และของซ้ำ) | ดูสดบนโน้ตบุ๊ก หรือให้ bed1 subscribe แล้วกะพริบ LED |
| **ตัวนับใน Shadow** | `bed1.seq` (ล่าสุดที่รับ), `bed1.rx` (ไม่ซ้ำ), `bed1.dup` (ซ้ำจาก QoS 1), `bed1.late` (backlog/เก่าเกิน 15 วิ) | เทียบกับ seq ใน Serial ของ bed1 · PM คิด PDR = `rx` / seq ที่ bed1 สร้าง |
| **Serial ของ gw1** | `[bed1] seq=42 on_bed=1 vib=0 shower=0` | ตอนต่อสายดีบัก |

ทดสอบเร็วบนโน้ตบุ๊ก:

```bash
mosquitto_sub -h localhost -u <user> -P <pass> -t daydial/node/bed1 -t daydial/gw/ack -v
```

ต้องเห็นบรรทัด bed1 seq=N ตามด้วย ack_seq=N ทุกครั้ง ถ้าเห็น bed1 แต่ไม่เห็น ack = gw1 ไม่ได้ต่อ broker หรือ subscribe ไม่ติด

ถ้าอยากให้ bed1 รู้เอง: subscribe `daydial/gw/ack` QoS 0 แล้วเก็บ `ack_seq` ล่าสุด ถ้า `seq - ack_seq` เกิน 3 ให้ LED แดง/แสดง `[GW NO ACK]` ใน Serial

### เรื่องที่ต้องคุยกับ Mewatee (เทียบโค้ด bed1_mqtt.ino 18 พ.ย. กับสเปก)

| เรื่อง | โค้ดตอนนี้ | สเปก / ผลกับ gw1 |
| --- | --- | --- |
| ส่งถี่ | ส่งทุก 5 วิ **และทุกครั้งที่พัลส์ vib เปลี่ยน** (สูงสุด ~10 ข้อความ/วิ) | สเปก v1.4: vibration ส่งตามรอบ 5 วิอย่างเดียว ส่งทันทีเฉพาะปุ่ม/IR เปลี่ยน · inbox ของ gw1 มี 4 ช่อง ถ้าถี่มากอาจถูกทิ้ง (เห็น `[MQTT] drop`) |
| `boot_id`, `v` | ไม่มี | gw1 ยังกันซ้ำได้ด้วย seq + ts แต่ควรเพิ่มตามสเปก |
| `shower_on` | ไม่มี (ยังไม่มีปุ่ม) | gw1 อ่านเป็น false → ไม่มี shower จนกว่าจะเพิ่ม |
| `vib` | ผลรวมหน้าต่างเลื่อน 5 วิ | rules ใช้แค่ `vib>0` = ขยับ จึงใช้ได้ทั้งสองแบบ |
| `ts` | Unix UTC วินาที ย้อนตามเวลาวัด | ตรงสเปก ✅ |
| QoS 1 + คิวตามลำดับ | มี | ตรงสเปก ✅ gw1 นับข้อความเก่ากว่า 15 วิเป็น `late` (ใช้นับ PDR ไม่ใช้ตัดสิน) |

## 8. ข้อจำกัดที่รู้แล้ว

- rules ทำงานเมื่อ NTP sync แล้วเท่านั้น (บูตตอนไม่มีเน็ต เข็มค้างที่กิจกรรมก่อนไฟดับจนได้เวลา)
- event ที่ถูกพัก (held) ตอนไฟดับจะหาย (ไม่เกิน 1 นาทีของการเปลี่ยนกิจกรรม)
- แก้ย้อนหลังได้เฉพาะ 8 event ล่าสุดใน boot เดียวกัน
- ค่าเกณฑ์ทั้งหมดเป็นค่าเริ่มต้น ต้อง calibrate กับห้องจริงช่วงทดสอบ 28 พ.ย.–4 ธ.ค.

## 9. รันเทสต์

`platformio.ini` เป็นไฟล์ของ Phonlaphat ให้เพิ่ม 2 env นี้ต่อท้าย (มีอยู่แล้วใน zip ที่แก้ให้):

```ini
[env:native]
platform         = native
test_build_src   = yes
build_src_filter = -<*> +<rules.cpp>
build_flags      = -std=gnu++11 -Wall -DUNITY_SUPPORT_64

[env:native_win]
platform         = windows_x86
test_build_src   = yes
build_src_filter = -<*> +<rules.cpp>
build_flags      = -std=gnu++11 -Wall -DUNITY_SUPPORT_64
```

```bash
cd firmware/gateway
pio test -e native_win     # Windows (PlatformIO โหลด MinGW ให้เอง)
pio test -e native         # macOS / Linux
```
