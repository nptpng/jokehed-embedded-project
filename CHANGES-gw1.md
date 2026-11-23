# gw1: สิ่งที่แก้จาก branch `phonlaphat` @ d81358b

แก้โดย Pornpipat (18 พ.ย. 2026) ให้ตรงกับ `docs/message-format.md` v1.4 ในไฟล์ zip นี้เป็นไฟล์ทั้งหมดของ branch `phonlaphat` ที่ commit d81358b พร้อมแก้ 2 ไฟล์:

- `firmware/gateway/src/main.cpp`
- `firmware/gateway/src/rules.h`, `rules.cpp` (**ใหม่**: กฎกิจกรรม)
- `firmware/gateway/test/test_rules/test_rules.cpp` (**ใหม่**: unit test 23 ข้อ)
- `firmware/gateway/platformio.ini` (เปลี่ยน library MQTT + env สำหรับเทสต์)
- `config.example.h`
- `docs/rules.md` (**ใหม่**: การออกแบบ rules, last_event, ACK ของ bed1)

> ✅ **compile ผ่าน** (`pio run -e gw1`, ไม่มี warning ในโค้ดของเรา) · RAM 16.9% · Flash 55.5%
> ✅ **unit test ของ rules ผ่าน 23/23** (`pio test -e native_win`)
> ⚠️ **ยังไม่ได้ทดสอบกับบอร์ดจริง** ต้องแฟลชลงบอร์ดแล้วไล่ตาม "วิธีทดสอบ" ด้านล่าง

## สิ่งที่แก้

| # | ปัญหาใน d81358b | แก้แล้วเป็น |
| --- | --- | --- |
| 1 | CA cert เหลือแค่ข้อความ placeholder และค่าเริ่มต้นเป็น `setInsecure()` (ไม่ผ่าน E5) | ใส่ **USERTrust RSA Certification Authority** (Sectigo) และตั้ง `NETPIE_VERIFY_TLS 1` เป็นค่าเริ่มต้น ตรวจกับ `mqtt.netpie.io:8883` ด้วย openssl แล้วได้ `Verify return code: 0 (ok)` · **ISRG Root X1 ใช้กับ NETPIE ไม่ได้** · พอร์ต 1884 ใช้ CA ของ NEXPIE เอง ถ้าจะใช้ 1884 ต้องเปลี่ยน cert |
| 2 | ทุกครั้งที่ต่อ NETPIE ใหม่ จะส่ง event ซ้ำ | ต่อใหม่แล้วส่งแค่ state Shadow (ข้อ 7.1) |
| 3 | ส่ง event ตอน**เริ่ม**กิจกรรม โดย start = end = เวลาปัจจุบัน | ส่ง event ตอน**ปิด**ช่วงกิจกรรมเดิม มี `start`/`end`/`duration_s` จริง, `event_id`, `event_rev`, `tags` (ข้อ 6) ตัดคีย์ `start_iso`/`end_iso` ออก |
| 4 | NTP ยังไม่ sync ก็ส่งเวลา 1970 ขึ้น cloud | ไม่ส่ง Shadow/event จนกว่าเวลาจะถูก พอ sync แล้วส่ง state ทันที |
| 5 | Shadow มีแค่ `activity/group/light/dist_cm/desk` | มี envelope `v/node_id/boot_id/seq/ts` · ใช้ `desk_present`, `desk_valid`, `desk_ts`, `light_ts` · มี `since`, `state_ts`, `private`, `tags`, raw ของ `bed1` และ `online.{bed1,cam1,laptop}` · มี `timestamp` (ms) นอก `data` ให้ Feed |
| 6 | ส่ง Shadow เต็มทุก 5 วิ | **state snapshot** ส่งเมื่อกิจกรรมเปลี่ยนและ heartbeat ทุก 60 วิ · **raw partial** ส่งทุก 5 วิ และทันทีเมื่อคนนั่งหรือลุก (ไม่แก้ `state_ts`) |
| 7 | ไม่มี `daydial/gw/privacy` | publish แบบ retained ทุกครั้งที่สถานะเปลี่ยน, ตอนต่อ Mosquitto สำเร็จ และตอนบอทสั่ง (`src` = `boot`/`button`/`bot`) |
| 8 | ปุ่ม privacy GPIO 25 เป็น TODO | ioTask อ่านปุ่มทุก 60 ms debounce 180 ms กดแล้วสลับ private |
| 9 | private แค่เปลี่ยนสี LED | private มีลำดับสูงสุด: `activity="private"`, `group="other"`, เข็มชี้ other, ทิ้ง labels ของ cam1 และไม่ให้ bed1 เปลี่ยนกิจกรรม ปิด private แล้วกลับเป็น other/rules |
| 10 | — | `boot_id` สุ่มทุกครั้งที่บูต · stack ของ netTask 10 KB → 12 KB (JSON buffer 1 KB) |

`config.example.h`: เพิ่ม `NETPIE_VERIFY_TLS` และ `TOPIC_PRIVACY` พร้อมหมายเหตุเรื่องพอร์ต

## รอบ 2: ปิดงานที่ยังค้าง

| # | เรื่อง | ทำอย่างไร |
| --- | --- | --- |
| 11 | **QoS 1** | เปลี่ยนจาก `knolleary/PubSubClient` เป็น `256dpi/MQTT @ ^2.5.2` (lwmqtt) ทุก publish ไป NETPIE และ `daydial/gw/privacy` ใช้ QoS 1 และรอ PUBACK สูงสุด 2 วินาที (บล็อกแค่ netTask ส่วนเข็มยังขยับ) · lwmqtt ห้าม publish ใน callback จึงให้ callback คัดลอกข้อความเข้า inbox 4 ช่อง แล้วประมวลผลหลัง `loop()` |
| 12 | **คิว LittleFS (E4, ข้อ 7.1)** | event ที่ปิดตอน NETPIE offline หรือตอนคิวยังไม่ว่าง จะต่อท้าย `/evq.jsonl` · พอต่อใหม่ได้ ส่ง Shadow ก่อน แล้วส่ง event เก่าไปใหม่ทีละอัน เว้น 200 ms **ลบออกจากคิวเมื่อได้ PUBACK เท่านั้น** · คิวเต็ม 500 อัน (min_spiffs มี LittleFS ~190 KB จึงใช้ 500 แทน 1,000 ตามสเปก) ทิ้งอันเก่าสุดและนับ `dropped_events` ใน Shadow · ตำแหน่งหัวคิวเก็บใน `/evq.head` ไฟดับแล้วยังส่งต่อได้ |
| 13 | **`day` + `today_min`** | นับวินาทีต่อกลุ่ม 6 กลุ่มของวันไทย (UTC+7) ตอนปิด event แบ่งช่วงที่ข้ามเที่ยงคืน (นับเฉพาะส่วนของวันนี้) รวมกิจกรรมที่ยังไม่ปิดตอนส่ง Shadow ข้ามเที่ยงคืนแล้วรีเซ็ต · private นับเป็น other |
| 14 | **gw1 ไฟดับ (ข้อ 7.1)** | `/state.json` เก็บ day, วินาทีต่อกลุ่ม, กิจกรรมปัจจุบัน, since, dropped เซฟทุกครั้งที่ปิด event และทุก 5 นาที · บูตแล้วโหลดคืน (เข็มชี้กิจกรรมเดิม) ถ้า NTP บอกว่าเป็นวันใหม่ให้รีเซ็ต · private ไม่ถูกจำ (สเปก: บูตแล้ว private=false) |

stack ของ netTask 12 → 16 KB

## รอบ 3: rules, last_event, ACK

| # | เรื่อง | รายละเอียด |
| --- | --- | --- |
| 15 | **rules.\*** | กฎครบตาราง README + ลำดับข้อ 5.1: private → gym/class → shower → sleeping/nap → bed_rest → eating/reading/คอม/phone/desk → outside → away/unknown · anti-flicker 4 ใน 5 · กิจกรรม < 1 นาทีไม่เกิด event (A→B สั้น→A ต่อ A เดิม) · multitask · ย้อนเวลาเริ่มนอน + ออก `event_rev` ใหม่ให้ event ที่ส่งไปแล้ว · nap · alerts 3 ชนิด cooldown 30 นาที → `daydial/gw/alert` · `/gym` `/class` ผ่าน `daydial/gw/cmd` (`cmd:"activity"`) · ดู `docs/rules.md` |
| 16 | **last_event** | ทุก event ส่ง `@msg/daydial/event` + Shadow `data.last_event` (มี `act_code`/`group_code` ตัวเลขให้ Feed) · `timestamp` = เวลา end (rev 1) / เวลาที่ส่ง (rev > 1) · ต้องได้ PUBACK ทั้งสองทางก่อนลบจากคิว |
| 17 | **ACK ของ bed1** | gw1 ส่ง `daydial/gw/ack` (`ack_boot_id`, `ack_seq`) ทุกครั้งที่รับ bed1 · กันซ้ำด้วย (boot_id, seq, ts) · Shadow มี `bed1.seq/rx/dup/late` · ข้อความเก่ากว่า 15 วิ (backlog) นับ PDR แต่ไม่ใช้ตัดสิน |
| 18 | Shadow | เพิ่ม `act_code`, `group_code`, `manual`, `queued_events`, `online.pc1`, `bed1.shower_on` · `today_min` นับ event ที่พักไว้ด้วย และลดยอดเมื่อ event ถูกแก้สั้นลง |

ชื่อกิจกรรมเปลี่ยนจาก `studying`/`entertainment`/`other` (กลุ่ม) เป็นกิจกรรมจริงตาม README เช่น `reading`, `game`, `bed_rest` ส่วน `group` ยังเป็น 6 กลุ่มเดิม

## ยังค้าง

- **Dashboard (Narawin):** `desk` → `desk_present` · อ่าน `today_min`, `day`, `last_event` · ตั้ง Datatag ตาม `docs/rules.md` ข้อ 6
- **bed1 (Mewatee):** ส่งถี่เกินสเปก, ยังไม่มี `boot_id`/`shower_on` (รายละเอียดใน `docs/rules.md` ข้อ 7)
- ค่าเกณฑ์ทุกตัว (ระยะ 80 cm, LDR 1500, นิ่ง 20 นาที ฯลฯ) ต้อง calibrate กับห้องจริง
- ยังไม่ได้ทดสอบบนบอร์ดจริง

## วิธีทดสอบเร็ว

1. `pio run -e gw1 -t upload` แล้วเปิด monitor จะเห็น `[NETPIE] connect OK` (ถ้า `rc=-2` แปลว่าพอร์ตหรือ cert ไม่ตรง)
2. `mosquitto_sub -t daydial/gw/privacy -v` แล้วกดปุ่ม GPIO 25 ต้องเห็น `"private":true,"src":"button"` และ LED เป็นสีเหลือง
3. **ACK:** `mosquitto_sub -t daydial/node/bed1 -t daydial/gw/ack -v` ต้องเห็น `ack_seq` ตรงกับ `seq` ของ bed1 ทุกครั้ง
3.1 **rules:** วางหนังสือหน้ากล้อง ~20 วิ ต้องเห็น `[rules] → reading (study)` และเข็มไป 45°
4. **คิว:** ปิด hotspot อินเทอร์เน็ต (ให้ LAN ยังอยู่) แล้วสลับ on_bed 3 ครั้ง ต้องเห็น `[fs] queued event` 3 ครั้ง · เปิดเน็ตกลับมา ต้องเห็น `state shadow OK` ก่อน แล้วตามด้วย `[fs] resent 1 event` 3 ครั้ง
5. **ไฟดับ:** ถอดไฟ gw1 แล้วเสียบใหม่ ต้องเห็น `[fs] restored act=...` และ `today_min` ใน Shadow ไม่กลับเป็น 0
