# DayDial: Smart Daily Activity Tracker — สรุปโปรเจกต์

วิชา 2110356 Embedded System · Final Project 2026 · กลุ่ม **jokehed** · อัปเดต 8 ธ.ค. 2026

## DayDial คืออะไร
นาฬิกาบนโต๊ะที่ **รู้เองว่าเรากำลังทำอะไร** (อ่านหนังสือ, เล่นเกม, ดูวิดีโอ, กินข้าว, นอน ฯลฯ)
แล้ว **นับเวลาของแต่ละกิจกรรมทั้งวัน** เข็มบนหน้าปัดชี้กิจกรรมที่ทำอยู่ตอนนี้
ข้อมูลขึ้น cloud ให้ดูสรุปบน dashboard และมีการแจ้งเตือนทาง Telegram

**ปัญหาที่แก้:** คนส่วนใหญ่ไม่รู้ว่าวันหนึ่งเวลาหายไปกับอะไร แอปอย่าง Screen Time รู้แค่ตอนใช้มือถือหรือคอม
แต่ไม่รู้ตอนอ่านหนังสือ กินข้าว หรือนอน

**จุดต่างจากระบบอื่น:** ทำงานเอง ไม่ต้องกดบันทึก · นับทุกกิจกรรมทั้งวัน · ผู้ใช้เป็นเจ้าของข้อมูล · ไม่เก็บภาพ

## สถานะตอนนี้ (8 ธ.ค. — ฉบับสุดท้าย)
- ✅ ระบบครบวงจรทำงานได้: bed1 → gw1 (ESP-NOW) · cam1 → YOLOv8s บนโน้ตบุ๊ก → กฎบน gw1 → เข็ม servo · gw1 → NETPIE → dashboard · Telegram
- ✅ รันต่อเนื่อง 24 ชม. (6–7 ธ.ค.): latency 3.89 วิ · packet delivery 100 % · uptime 98.12 % (Wi-Fi หลุด 1 ครั้ง 28 นาที กลับเอง)
- ✅ ทดสอบ failure แล้ว: Wi-Fi ดับ, gw1 / bed1 ไฟดับ, ถอด cam1 กู้คืนเองทุกครั้ง · OTA ของ gw1 ผ่าน
- 🟡 ยังไม่ได้ทดสอบ: nap, เวลาเริ่มนอนย้อนหลัง, "นอกห้อง" แบบอัตโนมัติ (ใช้ `/gym` แทนได้)
- รายละเอียด: `README.md` ของ repo, `docs/test-plan.md`, `docs/metrics/results.md` · เนื้อหาด้านล่างเป็นแผนช่วง 16–19 พ.ย.

## ระบบทำงานยังไง
```
[bed1: ESP32 ข้างเตียง]   การสั่นของเตียง + มีคนบนเตียงไหม + ปุ่มอาบน้ำ
      │ ESP-NOW (วิทยุตรง ESP32 → ESP32 มี ACK + ส่งซ้ำ ไม่ผ่านโน้ตบุ๊ก)
      ▼
[gw1: ESP32 ในนาฬิกา]  แสงที่โต๊ะ + มีคนนั่งโต๊ะไหม
      ▲ ผลของ AI + หมวดแอป (MQTT)
[cam1: ESP32-CAM] ──ภาพทุก 5 วินาที (Wi-Fi ในห้อง)──► [โน้ตบุ๊ก: YOLO, MQTT broker, Telegram bot, PC script]
     ตัดสินกิจกรรม + จับเวลา → หมุนเข็มหน้าปัด (servo)
     └──► NETPIE (cloud) ──► Dashboard + แจ้งเตือน
```

| ส่วน | หน้าที่ |
|---|---|
| **bed1** (ESP32) | รู้ว่านอน / นอนพัก / อาบน้ำ |
| **cam1** (ESP32-CAM) | ถ่ายภาพโต๊ะส่งให้โน้ตบุ๊ก (ภาพไม่ออกนอกห้อง และลบทันทีหลังใช้) |
| **โน้ตบุ๊ก** | รัน AI (YOLO) ดูว่ามีหนังสือ คีย์บอร์ด มือถือ แก้ว ชาม · ดูว่าเปิดแอปอะไร · ส่ง Telegram |
| **gw1** (ESP32 ในนาฬิกา) | สมองของระบบ: ตัดสินกิจกรรม, จับเวลา, หมุนเข็ม, ส่งข้อมูลขึ้น cloud |
| **NETPIE + Dashboard** | เก็บข้อมูลและแสดงสรุปเวลาของแต่ละวัน |
| **Telegram bot** | เตือนเมื่อเล่นเกมนาน, นั่งนาน 60 นาที, ห้องมืดตอนอ่านหนังสือ · คำสั่ง `/today` `/private` |

**หน้าปัด 6 กลุ่ม:** นอน · เรียน/ทำงาน · บันเทิง · กิน · นอกห้อง · อื่นๆ
**Privacy:** ปุ่มปิดกล้องบนนาฬิกา หรือพิมพ์ `/private` ใน Telegram

## ผ่านข้อบังคับของวิชา (ขาดข้อละ −2 คะแนน)
| ข้อ | ของเรา |
|---|---|
| M1 เซนเซอร์ ≥ 5 ชนิด | 5 ชนิดพอดี: แสง (LDR), การสั่น, IR, ultrasonic, กล้อง · ห้ามตัดตัวไหนออก (KY-015 ยืมไม่ได้ เพราะของหมด) |
| M2 Actuator | Servo หมุนเข็ม |
| M3 Node → gateway | bed1 → gw1: ESP-NOW · กล้อง → โน้ตบุ๊ก → gw1: Wi-Fi + MQTT |
| M4 AI | YOLO → ตัดสินกิจกรรม → หมุนเข็ม |
| M5 Cloud + dashboard | NETPIE |
| M6 แจ้งเตือน | Telegram |
| M7 ปลอดภัย | ไฟต่ำ, servo มี timeout |
| M8 GitHub | public repo ที่ทุกคน commit |

งานคะแนนเพิ่ม (ข้อละ 2): E1 FreeRTOS · E2 Interrupt · E4 ส่งข้อมูลไม่หาย · E5 TLS · E6 OTA

## ทีม
| คน | บทบาท | ทำอะไร |
|---|---|---|
| Mewatee | Sensor Node | bed1 + ช่วยทำ cam1 |
| Phonlaphat | Gateway & Cloud | gw1 (C++), NETPIE (TLS), buffer, MQTT broker, OTA |
| Narawin | UI/UX & Dashboard | Dashboard + Telegram bot |
| Pornpipat | Architect & Integration | รูปแบบข้อมูล, AI (YOLO) บนโน้ตบุ๊ก, กฎตัดสินกิจกรรม, PC script, กล่องนาฬิกา, รวมระบบ |

17 พ.ย.: ย้าย `yolo_bridge.py` (AI บนโน้ตบุ๊ก) จาก Phonlaphat ไปให้ Pornpipat เพราะเป็น Python + MQTT แบบเดียวกับ PC script
และผลของ YOLO เข้า `rules.cpp` ของเขาโดยตรง ⚠️ Pornpipat งานแน่นช่วง 19–27 พ.ย. PM ต้องตามงานทุก 2 วัน
| Napatpong | PM & Test Lead | ตามงาน, ทดสอบ, วัดผล, รวม report และวิดีโอ |

## วันสำคัญ
| วัน | อะไร |
|---|---|
| อ. 17 พ.ย. | ล็อกรูปแบบข้อมูลใหม่ |
| พ. 18 พ.ย. | bed1 → gw1 → NETPIE → dashboard วิ่งได้ |
| **ศ. 20 พ.ย. 23:59** | **ส่งวิดีโอ checkpoint (≤ 2 นาที)** |
| ศ. 27 พ.ย. | กล้อง + AI, E1–E6, กล่องเสร็จ |
| 28 พ.ย.–4 ธ.ค. | ทดสอบ 24 ชม. + ให้ผู้ใช้จริง 3 คนลอง + วัดผล |
| **อ. 8 ธ.ค. 23:59** | **Present + demo + ส่ง report, slides, วิดีโอ, code** |

## ของที่ต้องมี
**ยืม 4 ชิ้น (เฉพาะเซนเซอร์ ≤ 5 ชิ้น):** Ultrasonic #39 · KY-018 #16 · KY-002 #2 · KY-032 #29 (KY-015 #13 ของหมด)

**ซื้อ:** ESP32 × 2 · ESP32-CAM + บอร์ด MB · servo SG90 · ปุ่ม × 2 · RGB LED ·
ตัวต้านทาน (220 Ω × 3, 1 kΩ, 2 kΩ) · breadboard · สายจัมเปอร์ · สาย USB

**ของในทีม:** โน้ตบุ๊กที่เปิดได้ตลอด · มือถือที่มี Telegram · hotspot · วัสดุทำกล่อง

## Push ขึ้น GitHub (M8)
**กฎ:** repo เป็น public · ทุกคน commit จากบัญชีของตัวเอง · commit ทีละน้อย บ่อยๆ ·
**ห้าม push** รหัส Wi-Fi, NETPIE key, Telegram token, รูปของผู้ใช้ (เก็บใน `config.h` / `.env` ที่อยู่ใน `.gitignore`) ·
ก่อน push ทุกครั้งให้ดู `git status`

| คน | push อะไร |
|---|---|
| Mewatee | `firmware/node/` (bed1), `firmware/cam/` (cam1), `docs/node-rtos.md` |
| Phonlaphat | `firmware/gateway/`, `laptop/mosquitto.conf` (เครื่องทดสอบหลักใช้ amqtt ใน `laptop/broker/`), log 24 ชม. |
| Narawin | `dashboard/netpie-dashboard.json`, `dashboard/screenshots/`, `laptop/telegram_bot.py`, `docs/feedback.md` |
| Pornpipat | `docs/message-format.md`, `docs/architecture.md`, `laptop/yolo_bridge.py`, `laptop/requirements.txt`, `firmware/gateway/rules.*`, `tools/pc_watcher.py`, `docs/enclosure/` |
| Napatpong | สร้าง repo, `README.md`, `.gitignore`, `config.example.*`, `docs/` (handoff, test plan, evidence), `tools/metrics/`, `docs/metrics/` |

| วัน | Git |
|---|---|
| อ. 17 พ.ย. | ทุกคนมี commit แรก |
| พ. 18 พ.ย. | โค้ด bed1 → gw1 → NETPIE → dashboard ที่ใช้ได้จริงอยู่บน GitHub |
| ศ. 27 พ.ย. | โค้ดครบทุกส่วน · tag `v0.9-test` |
| อ. 8 ธ.ค. | tag `v1.0` · Contributors ครบ 5 คน · ไม่มี secret หรือรูป user |

รายละเอียดว่าแต่ละงานต้อง push อะไร: ดูตาราง "Push to GitHub" ใน handoff ของแต่ละคน, กดงานใน Gantt หรือ 3D explorer

## คำถาม TA (คำตอบจาก Q&A ของวิชา 19 พ.ย. → `docs/ta-answers.md`)
1. cam1 (ESP32-CAM) นับเป็น node จริงสำหรับคะแนน Scalability ไหม → ❓ **ยังต้องถาม TA**
2. ส่งภาพจาก cam1 ไปโน้ตบุ๊ก (AI) ก่อนไปถึง gateway ได้ไหม → ✅ ได้ (Q6)
3. เปลี่ยนจาก proposal ได้ไหม → ✅ ได้ ไม่มีผลกับคะแนน แต่ต้องอัปเดต BOM และเขียนเหตุผลใน report (Q8, Q11)

กติกาทางการ: `Embedded System (CEDT) - Final Project 2026.pdf` (อัปเดต 16 พ.ย.) ·
กฎใหม่ที่ช่วยเรา: เซนเซอร์ที่ติดมากับบอร์ดนับได้ (กล้องของ ESP32-CAM) · actuator อยู่บอร์ดเดียวก็พอ

## ความเสี่ยงหลัก
- **IR (KY-032) ที่ bed1 เสีย** → M1 ไม่ผ่าน (−2) · เช็กไฟบนโมดูล ตัวหมุนปรับระยะ jumper EN ถ้ายังเสีย ยืมเพิ่ม 1 ชิ้น (ยืมไป 4 จาก 5) หรือซื้อใหม่
- **Repo ยังเป็น private** → M8 ต้องเปิดให้คนนอกเข้าได้ · เจ้าของ repo กด Make public
- **โน้ตบุ๊กดับ = AI, broker และ bot หยุด** → bed1 → gw1 ยังทำงาน (ESP-NOW) gw1 ใช้กฎของเตียงต่อได้
- ESP32-CAM ร้อนและรีเซ็ตถ้าไฟไม่พอ → ใช้ช่อง USB / ที่ชาร์จที่จ่ายได้ ≥ 1 A และสายสั้น (ไม่ใช้ adapter ตั้งแต่ 23 พ.ย.)
- เซนเซอร์มี 5 ชนิดพอดี ถ้าตัวไหนเสีย M1 ไม่ผ่าน → ทดสอบทุกตัวตั้งแต่วันที่ยืม และเตรียมของสำรอง
- Wi-Fi มหาลัยใช้กับ ESP32 ไม่ได้ → ใช้ hotspot วัน demo

## อ่านต่อ
- รายละเอียดทั้งหมด: [`README.md`](../README.md)
- งานของแต่ละคน: [`docs/handoff/`](handoff/README.md)
- การไหลของข้อมูลทีละขั้น: [`docs/data-flow.md`](data-flow.md) (ภาพอยู่ใน Gantt และปุ่ม "Data flow" ใน 3D explorer)
- ทำไมไม่ใช้ Raspberry Pi: [`docs/change-esp32-cam.md`](change-esp32-cam.md)
- Gantt (กดดูรายละเอียดของแต่ละงาน): https://claude.ai/artifact/8nCFW7GfraT3sCr2n3cxsD
- โมเดล 3D: https://claude.ai/artifact/QxSc1vdWfEtYKWnoBYgNJc
- หน้าตา dashboard / นาฬิกา / bot: https://claude.ai/artifact/9PzKNCyKPxKW611Y4iuuXw
