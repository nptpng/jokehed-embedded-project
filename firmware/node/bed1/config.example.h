#pragma once
// ============================================================
//  firmware/node/bed1/config.example.h  (Mewatee · bed1)
//  Copy to config.h in this folder and enter your private settings.
//  Arduino IDE: config.h must be next to bed1.ino.   config.h is NOT pushed (.gitignore).
//  Ask Phonlaphat for the laptop broker IP and MQTT credentials.
// ============================================================

#define WIFI_SSID     ""          // AP ที่ gw1 ต่ออยู่ (bed1 ใช้หา "ช่องสัญญาณ" เท่านั้นในโหมด ESP-NOW)
#define WIFI_PASSWORD ""
#define MQTT_HOST     "192.168.1.100"
#define MQTT_PORT     1883
#define MQTT_USER     ""
#define MQTT_PASSWORD ""

#ifndef NODE_ID
#define NODE_ID "bed1"
#endif

// Use a local NTP server if the room network has no internet access.
#define NTP_SERVER_1 "pool.ntp.org"
#define NTP_SERVER_2 "time.google.com"

// ---- bed1 ↔ gw1 ตรง (ESP-NOW) ----
// 0 = ESP-NOW อย่างเดียว: bed1 ไม่ join Wi-Fi ไม่มี IP → พิสูจน์ได้ว่าไม่ผ่านคอม (ใช้ตอนเดโม)
// 1 = ส่งสองทาง ESP-NOW + MQTT (สเปก 3.1) ข้อความเดียวกัน seq เดียวกัน gw1 กันซ้ำให้
#define BED1_USE_MQTT 0

// กุญแจ ESP-NOW ต้องตรงกับ firmware/gateway/src/config.h ทุกตัวอักษร (16 ตัวพอดี)
#define LINK_PMK     "DayDial-PMK-0001"
#define LINK_LMK     "DayDial-LMK-bed1"
#define LINK_ENCRYPT 1            // 1 = encrypted unicast (สเปก 3.1)
#define LINK_CHANNEL 0            // 0 = หาช่องจาก WIFI_SSID เอง · 1–13 = บังคับช่อง
