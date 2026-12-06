// config.example.h — template for secrets on the ESP32 boards (bed1, cam1, gw1).
// Copy this file to config.h in your PlatformIO src/ folder and fill in the real values.
// config.h is in .gitignore. NEVER push config.h.

#pragma once

// ---- Wi-Fi (room Wi-Fi or the demo hotspot) ----
#define WIFI_SSID        ""
#define WIFI_PASSWORD    ""

// ---- Laptop MQTT broker (Mosquitto) — ask Phonlaphat ----
#define MQTT_HOST        "192.168.1.100"   // laptop fixed IP
#define MQTT_PORT        1883
#define MQTT_USER        ""
#define MQTT_PASSWORD    ""

// ---- Board identity (one per board) ----
#define NODE_ID          "bed1"            // bed1 | cam1 | gw1

// ---- NETPIE2020 (gw1 only) — ask Phonlaphat ----
#define NETPIE_HOST      "mqtt.netpie.io"
#define NETPIE_PORT      8883             // TLS + CA USERTrust (ตรวจแล้ว 18 พ.ย.) · 1884 ใช้ CA ของ NEXPIE ไม่ตรงกับ cert ในโค้ด
#define NETPIE_VERIFY_TLS 1               // 1 = ตรวจ CA (E5) · 0 = setInsecure ใช้ดีบักเท่านั้น
#define NETPIE_CLIENT_ID ""
#define NETPIE_TOKEN     ""
#define NETPIE_SECRET    ""

// ---- gw1 Pins & Configuration (Phonlaphat) ----
#define PIN_LDR          35               // bare LDR + 10k divider (ADC1). 6 Dec: moved from GPIO 34 (KY-018) to 35
#define LDR_DARK_THRESHOLD 800            // raw 0-4095, measured 6 Dec: light on 2200-2300, off 0-500 (code default 800)
#define LDR_DARK_IS_HIGH   0              // 3.3 V -> LDR -> pin -> 10k -> GND: dark = low value
#define DIAL_REVERSED      1              // 1 = servo mounted the other way (sends 180 - angle). Real clock = 1; code default 0
#define LABEL_MIN_P        0.35f          // lowest YOLO confidence gw1 accepts; keep the same as YOLO_CONF in laptop/.env
#define PIN_TRIG         12               // Ultrasonic TRIG (strapping pin: nothing may pull it HIGH at boot)
#define PIN_ECHO         14               // Ultrasonic ECHO (via 1k/2k divider)
#define PIN_SERVO        13               // SG90 servo signal (LEDC PWM)
#define PIN_BTN_PRIV     25               // Privacy button (INPUT_PULLUP)
#define PIN_LED_R        26               // Red status LED (the only LED since 5 Dec): ON = offline or private
#define PIN_LED_G        27               // not connected since 5 Dec (old RGB green)
#define PIN_LED_B        33               // not connected since 5 Dec (old RGB blue; 14 is ECHO)
// Full pin map: docs/hardware-pins.md

// ---- MQTT Topics ----
#define TOPIC_BED1       "daydial/node/bed1"
#define TOPIC_CAM1       "daydial/node/cam1"
#define TOPIC_PC1        "daydial/pc/pc1"
#define TOPIC_CMD        "daydial/gw/cmd"
#define TOPIC_ALERT      "daydial/gw/alert"
#define TOPIC_PRIVACY    "daydial/gw/privacy"   // gw1 → yolo_bridge + bot, retained
#define TOPIC_ACK        "daydial/gw/ack"       // gw1 → bed1: รับ sample แล้ว (ack_boot_id, ack_seq)
#define NETPIE_SHADOW    "@shadow/data/update"
#define NETPIE_EVENT     "@msg/daydial/event"

// ---- ESP-NOW bed1 ↔ gw1 ตรง (ไม่ผ่านโน้ตบุ๊ก) · ทั้งสองบอร์ดต้องใช้ค่าเดียวกัน 16 ตัวอักษรพอดี ----
// bed1 ใช้ firmware/node/bed1/config.example.h (มี BED1_USE_MQTT, LINK_CHANNEL เพิ่ม)
#define LINK_PMK         "DayDial-PMK-0001"
#define LINK_LMK         "DayDial-LMK-bed1"
#define LINK_ENCRYPT     1
#define PIN_LINK_LED     2                // LED บนบอร์ด กะพริบเมื่อ bed1 ↔ gw1 คุยกัน

// ---- OTA (bed1, gw1) ----
#define OTA_PASSWORD     ""
