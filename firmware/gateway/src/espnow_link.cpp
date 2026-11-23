// firmware/gateway/src/espnow_link.cpp — ดู espnow_link.h (Phonlaphat)
#include "espnow_link.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <esp_arduino_version.h>
#include <ArduinoJson.h>
#include <time.h>

namespace gwlink {
namespace {

struct RawPkt { uint8_t mac[6]; uint8_t len; char data[250]; };

const uint8_t BCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
constexpr time_t TIME_VALID_AFTER = 1700000000;

Config        cfg;
QueueHandle_t rxQ  = nullptr;   // callback (Wi-Fi task) → linkTask
QueueHandle_t outQ = nullptr;   // linkTask → netTask (main.cpp)
Stats         st   = {};
uint32_t      ackSeq = 0;

long nowTs() {
  time_t t = time(nullptr);
  return t >= TIME_VALID_AFTER ? (long)t : 0L;
}

#if ESP_ARDUINO_VERSION_MAJOR >= 3
void onRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  const uint8_t* mac = info->src_addr;
#else
void onRecv(const uint8_t* mac, const uint8_t* data, int len) {
#endif
  if (len <= 0 || len >= (int)sizeof(RawPkt::data)) return;
  RawPkt p;
  memcpy(p.mac, mac, 6);
  p.len = (uint8_t)len;
  memcpy(p.data, data, len);
  xQueueSend(rxQ, &p, 0);
}

bool addPeer(const uint8_t* mac, bool encrypt) {
  if (esp_now_is_peer_exist(mac)) esp_now_del_peer(mac);
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, mac, 6);
  p.channel = 0;                 // ช่องเดียวกับ AP ที่ gw1 ต่ออยู่
  p.ifidx   = WIFI_IF_STA;
  p.encrypt = encrypt;
  if (encrypt) memcpy(p.lmk, cfg.lmk, 16);
  return esp_now_add_peer(&p) == ESP_OK;
}

void blink() {
  if (cfg.ledPin < 0) return;
  digitalWrite(cfg.ledPin, HIGH);
  vTaskDelay(pdMS_TO_TICKS(30));
  digitalWrite(cfg.ledPin, LOW);
}

// ACK ตามสเปก 3.1: {"v":1,"node_id":"gw1","boot_id":..,"seq":..,"ts":..,"ack_boot_id":..,"ack_seq":..}
void sendAck(const uint8_t* mac, const char* ackBoot, uint32_t aseq) {
  char buf[160];
  int n = snprintf(buf, sizeof(buf),
                   "{\"v\":1,\"node_id\":\"gw1\",\"boot_id\":\"%s\",\"seq\":%lu,\"ts\":%ld,"
                   "\"ack_boot_id\":\"%s\",\"ack_seq\":%lu}",
                   cfg.bootId, (unsigned long)++ackSeq, nowTs(), ackBoot, (unsigned long)aseq);
  if (esp_now_send(mac, (const uint8_t*)buf, n) == ESP_OK) st.acks++;
}

void linkTask(void*) {
  RawPkt p;
  for (;;) {
    if (xQueueReceive(rxQ, &p, portMAX_DELAY) != pdTRUE) continue;
    JsonDocument doc;
    if (deserializeJson(doc, p.data, p.len)) continue;
    const char* t    = doc["t"] | "";
    const char* node = doc["node_id"] | "";
    char ms[18]; macStr(p.mac, ms);

    // ── จับคู่: bed1 ประกาศ hello แบบ broadcast → gw1 จำ MAC + ตอบ here (broadcast) ──
    if (!strcmp(t, "hello")) {
      if (strcmp(node, cfg.expectNode)) continue;
      st.hello++;
      bool ok = addPeer(p.mac, cfg.encrypt);
      memcpy(st.peer, p.mac, 6);
      st.paired = ok;
      char buf[128];
      int n = snprintf(buf, sizeof(buf), "{\"t\":\"here\",\"node_id\":\"gw1\",\"boot_id\":\"%s\",\"ch\":%u,\"ts\":%ld}",
                       cfg.bootId, (unsigned)channel(), nowTs());
      esp_now_send(BCAST, (const uint8_t*)buf, n);
      Serial.printf("[ESP-NOW] <- hello จาก %s %s → จับคู่%s %s, ตอบ here ch=%u\n", node, ms,
                    cfg.encrypt ? " (encrypted)" : "", ok ? "OK" : "FAIL", (unsigned)channel());
      continue;
    }

    // ── ข้อมูล bed1: รับเฉพาะจาก MAC ที่จับคู่แล้ว ──
    if (strcmp(node, cfg.expectNode) || doc["seq"].isNull()) continue;
    if (!st.paired || memcmp(p.mac, st.peer, 6)) {
      st.foreign++;
      Serial.printf("[ESP-NOW] ทิ้ง %s จาก %s (ยังไม่ได้จับคู่)\n", node, ms);
      continue;
    }
    Bed1Msg m;
    memcpy(m.mac, p.mac, 6);
    m.len = p.len;
    memcpy(m.json, p.data, p.len);
    m.json[p.len] = '\0';
    if (xQueueSend(outQ, &m, 0) != pdTRUE) {      // queue เต็ม → ไม่ ACK ให้ bed1 retry เอง
      st.dropped++;
      continue;
    }
    st.rx++;
    st.lastRxMs = millis();
    sendAck(p.mac, doc["boot_id"] | "", doc["seq"] | 0);   // รับเข้า queue แล้วจึง ACK (สเปก 3.1)
    blink();
  }
}

}  // namespace

void macStr(const uint8_t* m, char* out) {
  sprintf(out, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
}

uint8_t channel() {
  uint8_t ch = 0;
  wifi_second_chan_t s;
  esp_wifi_get_channel(&ch, &s);
  return ch;
}

bool begin(const Config& c) {
  cfg = c;
  if (cfg.ledPin >= 0) pinMode(cfg.ledPin, OUTPUT);
  rxQ  = xQueueCreate(8, sizeof(RawPkt));
  outQ = xQueueCreate(8, sizeof(Bed1Msg));
  if (esp_now_init() != ESP_OK) return false;
  esp_now_set_pmk((const uint8_t*)cfg.pmk);
  esp_now_register_recv_cb(onRecv);
  addPeer(BCAST, false);
  xTaskCreatePinnedToCore(linkTask, "espnow", 4096, nullptr, 2, nullptr, 0);
  Serial.printf("[ESP-NOW] พร้อม MAC=%s รอ hello จาก %s\n", WiFi.macAddress().c_str(), cfg.expectNode);
  return true;
}

bool poll(Bed1Msg& out) { return outQ && xQueueReceive(outQ, &out, 0) == pdTRUE; }

Stats stats() { return st; }

}  // namespace gwlink
