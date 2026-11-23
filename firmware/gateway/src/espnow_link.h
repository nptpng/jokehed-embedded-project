// ============================================================
//  firmware/gateway/src/espnow_link.h — gw1 รับ bed1 ตรงทาง ESP-NOW (Phonlaphat)
//  สเปก: docs/message-format.md ข้อ 3.1 · คู่มือทดสอบ: docs/bed1-gw1-espnow.md
//
//  linkTask ของโมดูลนี้ (core 0) รับแพ็กเก็ตจาก bed1 → ตอบ ACK ทันที → ส่ง JSON เข้า queue
//  ให้ netTask ของ main.cpp ตัดสินกฎ (กันซ้ำกับทาง MQTT ด้วย boot_id + seq + ts)
//  แยก task เพื่อให้ ACK ไม่ช้าแม้ netTask ติดต่อ NETPIE TLS อยู่
// ============================================================
#pragma once
#include <Arduino.h>

namespace gwlink {

struct Config {
  const char* pmk;          // 16 ตัวอักษร ตรงกับ bed1
  const char* lmk;          // 16 ตัวอักษร ตรงกับ bed1
  bool        encrypt;      // encrypted unicast (สเปก 3.1)
  const char* expectNode;   // "bed1"
  const char* bootId;       // boot_id ของ gw1 ใส่ใน ACK
  int         ledPin;       // กะพริบเมื่อรับ bed1 (-1 = ไม่ใช้)
};

// JSON ของ bed1 ที่ผ่านการตรวจแล้ว (มาจาก MAC ที่จับคู่ไว้)
struct Bed1Msg { uint8_t mac[6]; uint16_t len; char json[251]; };

struct Stats {
  uint32_t hello, rx, acks, dropped, foreign;
  bool     paired;
  uint8_t  peer[6];
  uint32_t lastRxMs;
};

bool    begin(const Config& cfg);   // เรียกหลัง WiFi.mode(WIFI_STA)
bool    poll(Bed1Msg& out);         // ไม่บล็อก
Stats   stats();
uint8_t channel();
void    macStr(const uint8_t* mac, char* out);   // out ≥ 18 ไบต์

}  // namespace gwlink
