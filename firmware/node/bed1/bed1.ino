// ============================================================
//  firmware/node/bed1/bed1.ino — bed1 (ESP32 ที่เตียง)
//  เจ้าของ: Mewatee · สเปก: docs/message-format.md ข้อ 3 + 3.1, docs/bed1-gw1-espnow.md
//
//  bed1 → gw1 ตรงด้วย ESP-NOW (ESP32 ↔ ESP32 ทางวิทยุ ไม่ผ่านโน้ตบุ๊ก/Mosquitto)
//   BED1_USE_MQTT 0 (ค่าเริ่มต้น): ไม่ join Wi-Fi เลย ไม่มี IP → ข้อมูลไปถึง gw1 ได้ทางเดียวคือ ESP-NOW
//   BED1_USE_MQTT 1: ส่งข้อความเดียวกันทั้ง ESP-NOW และ daydial/node/bed1 (gw1 กันซ้ำด้วย boot_id+seq)
//
//  FreeRTOS (E1)                         ISR (E2): นับพัลส์ / ส่งเข้า queue เท่านั้น
//   buttonTask  prio 3  debounce ปุ่มอาบน้ำ
//   sensorTask  prio 2  อ่าน IR ทุก 20 ms → on_bed 0/1 (ขึ้นเร็ว ลงช้า), ส่งทุก 5 วิ / IR เปลี่ยน / กดปุ่ม
//   linkTask    prio 2  ESP-NOW: หา gw1, ส่ง, รอ ACK 500 ms, retry, backlog
//   mqttTask    prio 1  (เฉพาะ BED1_USE_MQTT 1)
//
//  Pins: KY-002 vibration GPIO 4 (D4) · KY-032 IR GPIO 5 (D5, OUT=0 มีคน) · ปุ่มอาบน้ำ KY-004 GPIO 21 (D21) · LED บนบอร์ด GPIO 2
//  Libraries: ArduinoJson 7 (+ 256dpi MQTT ถ้าเปิด MQTT)
// ============================================================
#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <esp_arduino_version.h>
#include <esp_mac.h>
#include <ArduinoJson.h>
#include <sys/time.h>
#include <time.h>
#include "config.h"

// ════════ ค่าเริ่มต้น (config.h มาก่อน) ════════
#ifndef NODE_ID
  #define NODE_ID "bed1"
#endif
#ifndef BED1_USE_MQTT
  #define BED1_USE_MQTT 0
#endif
#ifndef LINK_PMK
  #define LINK_PMK "DayDial-PMK-0001"
#endif
#ifndef LINK_LMK
  #define LINK_LMK "DayDial-LMK-bed1"
#endif
#ifndef LINK_ENCRYPT
  #define LINK_ENCRYPT 1
#endif
#ifndef LINK_CHANNEL
  #define LINK_CHANNEL 0
#endif
#ifndef PIN_VIB
  #define PIN_VIB 4                    // D4
#endif
#ifndef PIN_IR
  #define PIN_IR 5                     // D5 (strapping pin แต่ input ใช้ได้ปกติ)
#endif
#ifndef PIN_BTN
  #define PIN_BTN 21                   // D21
#endif
#ifndef PIN_LED
  #define PIN_LED 2
#endif
#ifndef TOPIC_BED1
  #define TOPIC_BED1 "daydial/node/bed1"
#endif
#ifndef NTP_SERVER_1
  #define NTP_SERVER_1 "pool.ntp.org"
#endif
#ifndef NTP_SERVER_2
  #define NTP_SERVER_2 "time.google.com"
#endif

// ปรับใน config.h ได้ ตามระดับสัญญาณจริงและตำแหน่งติดตั้ง
#ifndef IR_ACTIVE_LEVEL
  #define IR_ACTIVE_LEVEL LOW          // KY-032: OUT=LOW เมื่อเจอคน (ถ้าโมดูลกลับด้าน ให้ตั้ง HIGH)
#endif
#ifndef IR_SAMPLE_MS
  #define IR_SAMPLE_MS 20
#endif
#ifndef IR_ON_N
  #define IR_ON_N 1                    // เจอคนติดกันกี่ครั้ง (×IR_SAMPLE_MS) → on_bed=1 (1 = เจอแวบเดียวก็ 1)
#endif
#ifndef IR_OFF_MS
  #define IR_OFF_MS 3000               // ไม่เจอคนเลยนานเท่านี้ (ms) → on_bed=0 (กัน IR กระพริบแล้วหลุดเป็น 0)
#endif
#ifndef IR_DEBUG
  #define IR_DEBUG 1
#endif
#ifndef BTN_ACTIVE_LEVEL
  #define BTN_ACTIVE_LEVEL LOW         // ระดับตอน "กด": KY-004 / ปุ่มต่อลง GND = LOW · ถ้าโมดูลให้ HIGH ตอนกด ตั้ง HIGH
#endif
#ifndef VIB_DEBUG
  #define VIB_DEBUG 1                  // พิมพ์ [VIB] ทุก DEBUG_LOG_MS: ขา KY-002 + พัลส์ที่นับได้ในรอบ 5 วิตอนนี้
#endif
#ifndef DEBUG_LOG_MS
  #define DEBUG_LOG_MS 2000            // [IR] กับ [VIB] พิมพ์ทุกกี่ ms (เดิม 500 เร็วจนอ่านไม่ทัน) · อยากช้าอีกตั้ง 3000–5000
#endif

#if BED1_USE_MQTT
  #include <MQTT.h>
#endif

static_assert(sizeof(LINK_PMK) - 1 == 16, "LINK_PMK ต้องยาว 16 ตัวอักษร");
static_assert(sizeof(LINK_LMK) - 1 == 16, "LINK_LMK ต้องยาว 16 ตัวอักษร");

constexpr uint32_t SAMPLE_PERIOD_MS = 5000;   // สเปก: ทุก 5 วิ
constexpr uint32_t IR_DEBUG_MS      = DEBUG_LOG_MS;
static_assert(IR_ACTIVE_LEVEL == LOW || IR_ACTIVE_LEVEL == HIGH, "IR_ACTIVE_LEVEL must be LOW or HIGH");
static_assert(BTN_ACTIVE_LEVEL == LOW || BTN_ACTIVE_LEVEL == HIGH, "BTN_ACTIVE_LEVEL must be LOW or HIGH");
static bool btnPressed() { return digitalRead(PIN_BTN) == BTN_ACTIVE_LEVEL; }
static_assert(IR_SAMPLE_MS >= 1 && IR_SAMPLE_MS <= 200, "IR_SAMPLE_MS must be 1..200 ms");
static_assert(IR_ON_N >= 1 && IR_ON_N <= 50, "IR_ON_N must be 1..50");
static_assert(IR_OFF_MS >= 0 && IR_OFF_MS <= 600000, "IR_OFF_MS must be 0..600000");
constexpr uint32_t BTN_DEBOUNCE_MS  = 50;
constexpr uint32_t ACK_TIMEOUT_MS   = 500;    // สเปก 3.1: ไม่มี ACK ใน 500 ms → retry 1 ครั้ง
constexpr uint32_t RESEND_AFTER_MS  = 2000;   // backlog ส่งซ้ำได้หลังจากนี้
constexpr uint32_t HELLO_PERIOD_MS  = 400;
constexpr uint32_t STATUS_PERIOD_MS = 10000;
constexpr uint8_t  MISS_TO_SEARCH   = 3;      // ไม่มี ACK ติดกัน 3 ครั้ง → หา gw1 ใหม่
constexpr int      BACKLOG_MAX      = 32;     // sample ที่ยังไม่ได้ ACK (32 × 5 วิ ≈ 2.7 นาที)
constexpr time_t   TIME_VALID_AFTER = 1700000000;
constexpr uint32_t NOTIFY_BTN       = 1u << 0;
constexpr uint32_t VIB_MIN_GAP_US   = 5000;   // นับพัลส์ห่างกันอย่างน้อย 5 ms

// ════════ ชนิดข้อมูล ════════
struct Sample { uint32_t seq; uint16_t len; char json[232]; };      // ≤ 250 B ต่อแพ็กเก็ต ESP-NOW
struct RxPkt  { uint8_t mac[6]; uint8_t len; char data[250]; };
struct Entry  { Sample s; uint8_t tries; uint32_t lastTx; };
// prototype ที่เขียนเอง: กัน Arduino IDE เอา prototype ไปวางก่อน struct (error "Sample does not name a type")
static Sample buildSample(int onBed, int btn, uint8_t windowS, uint32_t& vibOut);
static Entry& at(int i);
static void pushSample(const Sample& s);

static const uint8_t BCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

static QueueHandle_t btnQ, linkQ, rxQ;
#if BED1_USE_MQTT
static QueueHandle_t mqttQ;
#endif
static TaskHandle_t  sensorTaskH = nullptr;

static volatile uint32_t vibPulses = 0;   // พัลส์ในรอบ sample (ล้างทุกครั้งที่ส่ง)
static volatile uint32_t vibTotal  = 0;   // พัลส์สะสมตั้งแต่บูต (ใช้กับ [VIB] เท่านั้น)
static portMUX_TYPE      vibMux    = portMUX_INITIALIZER_UNLOCKED;
static volatile bool     showerOn  = false;
static char              bootId[12];
static uint32_t          seqNo     = 0;

// ════════ เวลา ════════
static bool timeValid() { return time(nullptr) >= TIME_VALID_AFTER; }

// ไม่มี Wi-Fi = ไม่มี NTP → ใช้เวลาที่ gw1 ส่งมาใน here/ACK (gw1 sync NTP แล้ว)
static void syncFromGw(long ts) {
  if (ts < (long)TIME_VALID_AFTER) return;
  long now = (long)time(nullptr);
  if (!timeValid() || labs(now - ts) > 2) {
    timeval tv = {(time_t)ts, 0};
    settimeofday(&tv, nullptr);
    Serial.printf("[TIME] ตั้งเวลาจาก gw1 = %ld\n", ts);
  }
}

static void macStr(const uint8_t* m, char* out) {
  sprintf(out, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
}

// ════════ ISR (E2) ════════
static volatile uint32_t lastVibUs = 0;
static void IRAM_ATTR onVib() {
  uint32_t now = micros();
  if (now - lastVibUs < VIB_MIN_GAP_US) return;     // กัน bounce/สัญญาณรบกวน (ISR เบาๆ ตาม E2)
  lastVibUs = now;
  portENTER_CRITICAL_ISR(&vibMux);
  vibPulses = vibPulses + 1;
  vibTotal  = vibTotal + 1;                         // นับสะสมตั้งแต่บูต (ไม่ล้าง) ไว้ดูใน [VIB]
  portEXIT_CRITICAL_ISR(&vibMux);
}

static void IRAM_ATTR onBtn() {
  uint32_t t = xTaskGetTickCountFromISR();
  BaseType_t woke = pdFALSE;
  xQueueSendFromISR(btnQ, &t, &woke);
  if (woke) portYIELD_FROM_ISR();
}

// ════════ buttonTask (prio 3) ════════
// ปุ่มอาบน้ำ KY-004: S → GPIO 21, + (กลาง) → 3.3 V, − → GND (กด = LOW, ตั้ง BTN_ACTIVE_LEVEL ได้)
//   ปุ่มเปล่า 2 ขา: ขาหนึ่ง → GPIO 21, อีกขา → GND ก็ใช้ได้ (INPUT_PULLUP ในชิป)
// กด 1 ครั้ง = สลับ shower ON/OFF (สเปก: press start / press stop) แล้วส่ง sample ทันที (btn=1)
static void buttonTask(void*) {
  uint32_t t;
  for (;;) {
    xQueueReceive(btnQ, &t, portMAX_DELAY);                    // ISR ส่ง tick ตอนเริ่มกด
    vTaskDelay(pdMS_TO_TICKS(BTN_DEBOUNCE_MS));
    while (xQueueReceive(btnQ, &t, 0) == pdTRUE) {}           // ทิ้ง bounce
    if (!btnPressed()) continue;                               // แค่สัญญาณรบกวน ไม่ได้กดจริง

    showerOn = !showerOn;
    Serial.printf("[BTN] กดปุ่มอาบน้ำ → shower %s\n", showerOn ? "ON (เริ่มอาบ)" : "OFF (อาบเสร็จ)");
    xTaskNotify(sensorTaskH, NOTIFY_BTN, eSetBits);

    // รอปล่อยปุ่มก่อน (กดค้าง = นับครั้งเดียว) แล้วกัน bounce ตอนปล่อย
    while (btnPressed()) vTaskDelay(pdMS_TO_TICKS(10));
    vTaskDelay(pdMS_TO_TICKS(BTN_DEBOUNCE_MS));
    while (xQueueReceive(btnQ, &t, 0) == pdTRUE) {}
  }
}

// ════════ sensorTask (prio 2) ════════
// on_bed 0/1 แบบ "ขึ้นเร็ว ลงช้า" เพราะ KY-032 ที่เตียงเจอคนแค่แวบๆ (raw กระพริบ)
//  เจอคนติดกัน IR_ON_N ครั้ง → on_bed=1 ทันที
//  ไม่เจอคนเลยต่อเนื่อง IR_OFF_MS → on_bed=0 (เจอแวบเดียวระหว่างนั้น = เริ่มนับใหม่)
struct IrFilter {
  uint8_t  count = 0;              // นับเจอคนติดกัน (ตอน on_bed=0)
  bool     onBed = false;
  uint32_t lastSeen = 0;           // เวลาล่าสุดที่เจอคน

  bool update(bool detected, uint32_t now) {
    if (detected) {
      lastSeen = now;
      if (onBed) { count = 0; return false; }
      if (++count < IR_ON_N) return false;
      onBed = true;
      count = 0;
      return true;
    }
    count = 0;
    if (onBed && now - lastSeen >= IR_OFF_MS) {
      onBed = false;
      return true;
    }
    return false;
  }
};

static Sample buildSample(int onBed, int btn, uint8_t windowS, uint32_t& vibOut) {
  portENTER_CRITICAL(&vibMux);
  vibOut = vibPulses;
  vibPulses = 0;                                              // อ่านแล้วล้าง (สเปก 3)
  portEXIT_CRITICAL(&vibMux);

  Sample s;
  s.seq = ++seqNo;
  JsonDocument d;
  d["v"]            = 1;
  d["node_id"]      = NODE_ID;
  d["boot_id"]      = bootId;
  d["seq"]          = s.seq;
  d["ts"]           = timeValid() ? (long)time(nullptr) : 0L;   // 0 = ยังไม่มีเวลา gw1 ใช้เวลาตอนรับแทน
  d["vib"]          = vibOut;
  d["vib_window_s"] = windowS;
  d["on_bed"]       = onBed;                                  // 0 หรือ 1
  d["btn"]          = btn;
  d["shower_on"]    = (bool)showerOn;
  s.len = serializeJson(d, s.json, sizeof(s.json));
  return s;
}

static void sensorTask(void*) {
  IrFilter ir;
  int raw = digitalRead(PIN_IR);
  uint32_t lastIrSample = millis() - IR_SAMPLE_MS;
  uint32_t lastIrDebug = millis() - IR_DEBUG_MS;
  uint32_t windowStart = millis();
  for (;;) {
    uint32_t bits = 0;
    const uint32_t elapsed = millis() - lastIrSample;
    const uint32_t waitMs = elapsed >= IR_SAMPLE_MS ? 0 : IR_SAMPLE_MS - elapsed;
    const TickType_t waitTicks = (waitMs + portTICK_PERIOD_MS - 1) / portTICK_PERIOD_MS;
    xTaskNotifyWait(0, UINT32_MAX, &bits, waitTicks);
    uint32_t now = millis();
    bool irChanged = false;
    if (now - lastIrSample >= IR_SAMPLE_MS) {
      lastIrSample = now;
      raw = digitalRead(PIN_IR);
      irChanged = ir.update(raw == IR_ACTIVE_LEVEL, now);
      if (irChanged) {
        Serial.printf("[IR CHANGE] raw=%d → on_bed=%d\n", raw, (int)ir.onBed);
      }
    }
#if IR_DEBUG
    if (now - lastIrDebug >= IR_DEBUG_MS) {
      lastIrDebug = now;
      Serial.printf("[IR] raw=%d detected=%d on_bed=%d on=%u/%u off_in=%ld ms | BTN GPIO%d=%s\n",
                    raw, raw == IR_ACTIVE_LEVEL, (int)ir.onBed, ir.count, (unsigned)IR_ON_N,
                    ir.onBed ? (long)IR_OFF_MS - (long)(now - ir.lastSeen) : -1L,
                    PIN_BTN, btnPressed() ? "กดอยู่" : "ปล่อย");
    }
#endif
#if VIB_DEBUG
    static uint32_t lastVibDebug = 0, lastVibTotal = 0;
    if (now - lastVibDebug >= IR_DEBUG_MS) {
      lastVibDebug = now;
      portENTER_CRITICAL(&vibMux);
      uint32_t pulses = vibPulses;                               // แค่ดู ไม่ล้าง (buildSample ล้างทุก 5 วิ)
      uint32_t total  = vibTotal;
      portEXIT_CRITICAL(&vibMux);
      uint32_t newPulses = total - lastVibTotal;                 // พัลส์ใหม่ตั้งแต่บรรทัดก่อน
      lastVibTotal = total;
      Serial.printf("[VIB] raw=%d pulses=%lu (+%lu ใน %.1f วิ) %s\n", digitalRead(PIN_VIB),
                    (unsigned long)pulses, (unsigned long)newPulses, IR_DEBUG_MS / 1000.0f,
                    newPulses == 0 ? "นิ่ง" : newPulses < 5 ? "ขยับนิดหน่อย" : "สั่นมาก");
    }
#endif
    bool btn = bits & NOTIFY_BTN;
    if (!(btn || irChanged || now - windowStart >= SAMPLE_PERIOD_MS)) continue;

    uint8_t w = (uint8_t)max<uint32_t>(1, (now - windowStart + 500) / 1000);
    windowStart = now;
    uint32_t vib;
    Sample s = buildSample(ir.onBed ? 1 : 0, btn ? 1 : 0, w, vib);
    Serial.printf("[SENSE] seq=%lu on_bed=%d vib=%lu shower=%d%s\n", (unsigned long)s.seq, (int)ir.onBed,
                  (unsigned long)vib, (int)showerOn, btn ? " (ปุ่ม)" : irChanged ? " (IR เปลี่ยน)" : "");
    if (xQueueSend(linkQ, &s, 0) != pdTRUE) Serial.println("[LINK] queue เต็ม");
#if BED1_USE_MQTT
    xQueueSend(mqttQ, &s, 0);
#endif
  }
}

// ════════ ESP-NOW ════════
#if ESP_ARDUINO_VERSION_MAJOR >= 3
static void onEspNowRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  const uint8_t* mac = info->src_addr;
#else
static void onEspNowRecv(const uint8_t* mac, const uint8_t* data, int len) {
#endif
  if (len <= 0 || len >= (int)sizeof(RxPkt::data)) return;
  RxPkt p;
  memcpy(p.mac, mac, 6);
  p.len = (uint8_t)len;
  memcpy(p.data, data, len);
  xQueueSend(rxQ, &p, 0);
}

static bool addPeer(const uint8_t* mac, bool encrypt) {
  if (esp_now_is_peer_exist(mac)) esp_now_del_peer(mac);
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, mac, 6);
  p.channel = 0;                   // 0 = ช่องปัจจุบันของ STA
  p.ifidx   = WIFI_IF_STA;
  p.encrypt = encrypt;
  if (encrypt) memcpy(p.lmk, LINK_LMK, 16);
  return esp_now_add_peer(&p) == ESP_OK;
}

static uint8_t curCh = 0;

static void setChannel(uint8_t ch) {
  if (WiFi.isConnected()) { curCh = WiFi.channel(); return; }   // ต่อ AP อยู่ ช่องตาม AP
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);
  curCh = ch;
}

// หา "ช่อง" ของ AP ที่ gw1 ต่ออยู่ (สแกนอย่างเดียว ไม่ join ไม่ขอ IP)
static uint8_t findApChannel() {
  if (LINK_CHANNEL > 0) return LINK_CHANNEL;
  if (WiFi.isConnected()) return WiFi.channel();
  int n = WiFi.scanNetworks(false, true);
  uint8_t ch = 0;
  for (int i = 0; i < n; i++)
    if (WiFi.SSID(i) == WIFI_SSID) { ch = WiFi.channel(i); break; }
  WiFi.scanDelete();
  if (ch) Serial.printf("[LINK] SSID \"%s\" อยู่ช่อง %u → ESP-NOW ใช้ช่อง %u (สแกนเฉยๆ ไม่ได้ต่อ)\n", WIFI_SSID, ch, ch);
  else    Serial.printf("[LINK] ไม่เจอ SSID \"%s\" → ไล่ช่อง 1–13\n", WIFI_SSID);
  return ch;
}

// ════════ linkTask (prio 2) ════════
static Entry    ring[BACKLOG_MAX];        // FIFO: เก่าสุดที่ ringHead
static int      ringHead = 0, ringCount = 0;
static uint8_t  gwMac[6];
static bool     paired = false;
static uint32_t stSent = 0, stAcked = 0, stRetry = 0, stLost = 0, stMiss = 0;

static Entry& at(int i) { return ring[(ringHead + i) % BACKLOG_MAX]; }

static void pushSample(const Sample& s) {
  if (ringCount == BACKLOG_MAX) {                         // เต็ม: ทิ้งเก่าสุด (นับ lost)
    Serial.printf("[LINK] backlog เต็ม ทิ้ง seq=%lu\n", (unsigned long)at(0).s.seq);
    ringHead = (ringHead + 1) % BACKLOG_MAX;
    ringCount--;
    stLost++;
  }
  Entry& e = ring[(ringHead + ringCount) % BACKLOG_MAX];
  e.s = s; e.tries = 0; e.lastTx = 0;
  ringCount++;
}

static bool removeSeq(uint32_t seq) {
  for (int i = 0; i < ringCount; i++) {
    if (at(i).s.seq != seq) continue;
    for (int j = i; j < ringCount - 1; j++) at(j) = at(j + 1);
    ringCount--;
    return true;
  }
  return false;
}

static int pickNext(uint32_t now, uint8_t misses) {
  for (int i = ringCount - 1; i >= 0; i--) if (at(i).tries == 0) return i;      // sample สดก่อน
  for (int i = ringCount - 1; i >= 0; i--) if (at(i).tries == 1) return i;      // retry 1 ครั้ง
  if (misses == 0)                                                               // ลิงก์ดี → ส่ง backlog เก่า→ใหม่
    for (int i = 0; i < ringCount; i++) if (now - at(i).lastTx >= RESEND_AFTER_MS) return i;
  return -1;
}

static void sendHello() {
  char buf[96];
  int n = snprintf(buf, sizeof(buf), "{\"t\":\"hello\",\"node_id\":\"%s\",\"boot_id\":\"%s\"}", NODE_ID, bootId);
  esp_now_send(BCAST, (const uint8_t*)buf, n);
}

static void linkTask(void*) {
  uint8_t  scanCh = findApChannel();
  uint8_t  hopCh = 1, helloOnCh = 0;
  if (scanCh) setChannel(scanCh);
  uint32_t lastHello = 0, lastStatus = 0, ledOffAt = 0;
  bool     awaiting = false;
  uint32_t awaitSeq = 0, txMs = 0;
  uint8_t  misses = 0;

  for (;;) {
    uint32_t now = millis();
    Sample s;
    while (xQueueReceive(linkQ, &s, 0) == pdTRUE) pushSample(s);

    // ── รับ here / ACK จาก gw1 ──
    RxPkt p;
    while (xQueueReceive(rxQ, &p, 0) == pdTRUE) {
      JsonDocument d;
      if (deserializeJson(d, p.data, p.len)) continue;
      const char* t    = d["t"] | "";
      const char* node = d["node_id"] | "";
      char ms[18]; macStr(p.mac, ms);
      if (!strcmp(t, "here") && !strcmp(node, "gw1")) {
        if (paired && !memcmp(p.mac, gwMac, 6)) continue;
        memcpy(gwMac, p.mac, 6);
        paired = addPeer(gwMac, LINK_ENCRYPT);
        misses = 0; awaiting = false;
        syncFromGw(d["ts"] | 0L);
        Serial.printf("[LINK] <- here จาก gw1 %s ch=%u → จับคู่%s %s\n", ms, (unsigned)curCh,
                      LINK_ENCRYPT ? " (encrypted)" : "", paired ? "OK" : "FAIL");
        continue;
      }
      if (d["ack_seq"].isNull() || !paired || memcmp(p.mac, gwMac, 6)) continue;
      if (strcmp(d["ack_boot_id"] | "", bootId)) continue;      // ACK ของบูตก่อน
      uint32_t aseq = d["ack_seq"] | 0;
      bool had = removeSeq(aseq);
      syncFromGw(d["ts"] | 0L);
      if (awaiting && aseq == awaitSeq) { awaiting = false; misses = 0; }
      if (had) {
        stAcked++;
        digitalWrite(PIN_LED, HIGH); ledOffAt = now + 60;     // กะพริบ = gw1 ยืนยันว่ารับแล้ว
        Serial.printf("[ACK <- gw1] seq=%lu rtt=%lu ms  OK=%lu backlog=%d\n", (unsigned long)aseq,
                      (unsigned long)(now - txMs), (unsigned long)stAcked, ringCount);
      }
    }

    // ── ยังไม่มีคู่: ประกาศ hello แบบ broadcast ──
    if (!paired) {
      if (now - lastHello >= HELLO_PERIOD_MS) {
        lastHello = now;
        if (!scanCh) {                                       // ไม่รู้ช่อง → ไล่ 1..13
          setChannel(hopCh);
          hopCh = hopCh % 13 + 1;
        } else if (++helloOnCh >= 10) {                      // ช่องเดิม 4 วิไม่ตอบ → สแกนใหม่
          helloOnCh = 0;
          scanCh = findApChannel();
          if (scanCh) setChannel(scanCh);
        }
        sendHello();
        static uint32_t lastHelloLog = 0;                     // ส่ง hello ทุก 400 ms แต่พิมพ์แค่ทุก DEBUG_LOG_MS
        if (now - lastHelloLog >= DEBUG_LOG_MS) {
          lastHelloLog = now;
          Serial.printf("[LINK] -> hello (broadcast) ch=%u รอ gw1...\n", (unsigned)curCh);
        }
      }
    } else {
      // ── รอ ACK ──
      if (awaiting && now - txMs >= ACK_TIMEOUT_MS) {
        awaiting = false;
        misses++; stMiss++;
        Serial.printf("[LINK] ไม่มี ACK seq=%lu (%u ครั้งติด)\n", (unsigned long)awaitSeq, misses);
        if (misses >= MISS_TO_SEARCH) {
          Serial.println("[GW NO ACK] ขาดการติดต่อ gw1 → หา gw1 ใหม่ (sample ยังเก็บใน backlog)");
          paired = false; helloOnCh = 0;
          if (LINK_CHANNEL == 0 && !WiFi.isConnected()) { scanCh = findApChannel(); if (scanCh) setChannel(scanCh); }
        }
      }
      // ── ส่งตัวถัดไป (หยุดรอทีละอัน) ──
      if (paired && !awaiting) {
        int i = pickNext(now, misses);
        if (i >= 0) {
          Entry& e = at(i);
          esp_err_t r = esp_now_send(gwMac, (const uint8_t*)e.s.json, e.s.len);
          e.tries++; e.lastTx = now;
          awaiting = true; awaitSeq = e.s.seq; txMs = now;
          stSent++;
          if (e.tries > 1) stRetry++;
          Serial.printf("[TX -> gw1] seq=%lu try=%u %s\n", (unsigned long)e.s.seq, e.tries,
                        r == ESP_OK ? "" : esp_err_to_name(r));
        }
      }
    }

    if (ledOffAt && (int32_t)(now - ledOffAt) >= 0 && paired) { digitalWrite(PIN_LED, LOW); ledOffAt = 0; }

    if (now - lastStatus >= STATUS_PERIOD_MS) {
      lastStatus = now;
      char ms[18]; macStr(gwMac, ms);
      Serial.printf("[STAT] gw1=%s ch=%u sent=%lu acked=%lu retry=%lu miss=%lu lost=%lu backlog=%d | Wi-Fi %s\n",
                    paired ? ms : "(ยังไม่เจอ)", (unsigned)curCh, (unsigned long)stSent, (unsigned long)stAcked,
                    (unsigned long)stRetry, (unsigned long)stMiss, (unsigned long)stLost, ringCount,
                    WiFi.isConnected() ? WiFi.localIP().toString().c_str() : "ไม่ได้ต่อ (ไม่มี IP)");
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

// ════════ mqttTask (prio 1, เฉพาะ BED1_USE_MQTT 1) ════════
#if BED1_USE_MQTT
static WiFiClient  mqttNet;
static MQTTClient  mqtt(512);

static void mqttTask(void*) {
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  configTime(0, 0, NTP_SERVER_1, NTP_SERVER_2);
  mqtt.begin(MQTT_HOST, MQTT_PORT, mqttNet);
  uint32_t lastTry = 0;
  for (;;) {
    if (WiFi.isConnected() && !mqtt.connected() && millis() - lastTry > 5000) {
      lastTry = millis();
      bool ok = mqtt.connect(NODE_ID, MQTT_USER, MQTT_PASSWORD);
      Serial.printf("[MQTT] connect %s\n", ok ? "OK" : "FAIL");
    }
    mqtt.loop();
    Sample s;
    if (xQueueReceive(mqttQ, &s, pdMS_TO_TICKS(50)) == pdTRUE) {
      bool ok = mqtt.connected() && mqtt.publish(TOPIC_BED1, s.json, s.len, false, 1);
      Serial.printf("[MQTT] seq=%lu %s\n", (unsigned long)s.seq, ok ? "PUBACK" : "offline (ESP-NOW ยังส่งอยู่)");
    }
  }
}
#endif

// ════════ setup ════════
void setup() {
  Serial.begin(115200);
  delay(200);
  snprintf(bootId, sizeof(bootId), "bed-%04lx", (unsigned long)(esp_random() & 0xFFFF));

  pinMode(PIN_VIB, INPUT_PULLUP);    // ไม่มี pull-up ขาลอย → นับพัลส์มั่วเป็นพัน
  pinMode(PIN_IR, INPUT_PULLUP);
  pinMode(PIN_BTN, BTN_ACTIVE_LEVEL == LOW ? INPUT_PULLUP : INPUT_PULLDOWN);   // ปล่อย = ไม่ลอย
  pinMode(PIN_LED, OUTPUT);

  btnQ  = xQueueCreate(8, sizeof(uint32_t));
  linkQ = xQueueCreate(8, sizeof(Sample));
  rxQ   = xQueueCreate(8, sizeof(RxPkt));
#if BED1_USE_MQTT
  mqttQ = xQueueCreate(8, sizeof(Sample));
#endif

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);              // รับ ACK ของ gw1 ได้ไม่พลาด
#if !BED1_USE_MQTT
  WiFi.setAutoReconnect(false);
  WiFi.disconnect(false, true);      // ลบ AP ที่จำไว้ → ไม่มีทาง join Wi-Fi เอง
#endif

  Serial.println();
  Serial.println("==============================================");
  Serial.printf(" DayDial %s  boot_id=%s\n", NODE_ID, bootId);
  uint8_t mac[6]; char macS[18];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  macStr(mac, macS);
  Serial.printf(" MAC %s\n", macS);
  Serial.printf(" IR: active=%s on=%u×%u ms off=%u ms → on_bed 0/1\n",
                IR_ACTIVE_LEVEL == LOW ? "LOW" : "HIGH", (unsigned)IR_ON_N, (unsigned)IR_SAMPLE_MS,
                (unsigned)IR_OFF_MS);
  Serial.printf(" ปุ่มอาบน้ำ GPIO %d = %s (กด = %s)\n", PIN_BTN,
                btnPressed() ? "กดอยู่ (!! ค้าง/ต่อสายผิด หรือ BTN_ACTIVE_LEVEL กลับด้าน)" : "ปล่อยอยู่ ปกติ",
                BTN_ACTIVE_LEVEL == LOW ? "LOW" : "HIGH");
#if BED1_USE_MQTT
  Serial.println(" MODE: ESP-NOW + MQTT (สองทาง ตามสเปก 3.1)");
#else
  Serial.println(" MODE: ESP-NOW อย่างเดียว — bed1 ไม่ join Wi-Fi ไม่มี IP");
  Serial.println("       ข้อมูลถึง gw1 ได้ทางเดียว: วิทยุตรง ESP32 -> ESP32 (ไม่ผ่านคอม)");
#endif
  Serial.println("==============================================");

  if (esp_now_init() != ESP_OK) {
    Serial.println("[LINK] esp_now_init FAIL → รีบูต");
    delay(2000);
    ESP.restart();
  }
  esp_now_set_pmk((const uint8_t*)LINK_PMK);
  esp_now_register_recv_cb(onEspNowRecv);
  addPeer(BCAST, false);

  attachInterrupt(digitalPinToInterrupt(PIN_VIB), onVib, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_BTN), onBtn, BTN_ACTIVE_LEVEL == LOW ? FALLING : RISING);

  xTaskCreatePinnedToCore(sensorTask, "sensor", 4096, nullptr, 2, &sensorTaskH, 1);
  xTaskCreatePinnedToCore(buttonTask, "button", 3072, nullptr, 3, nullptr, 1);
  xTaskCreatePinnedToCore(linkTask,   "link",   6144, nullptr, 2, nullptr, 0);
#if BED1_USE_MQTT
  xTaskCreatePinnedToCore(mqttTask,   "mqtt",   6144, nullptr, 1, nullptr, 0);
#endif
}

void loop() { vTaskDelete(nullptr); }
