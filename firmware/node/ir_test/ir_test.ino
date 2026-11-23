// ============================================================
//  ir_test.ino — ทดสอบ KY-032 IR อย่างเดียว (ไม่มี ESP-NOW / Wi-Fi)
//  ต่อสาย: + → 3V3 (หรือ 5V/VIN)  ·  GND → GND  ·  OUT → GPIO 26  ·  ใส่ jumper EN ไว้
//
//  ดูอะไร:
//   - LED บนบอร์ด ESP32 (GPIO 2) ติด = ESP32 อ่านได้ว่า "เจอ"   → ควรติดพร้อม LED obstacle บนโมดูล
//   - ทุก 20 ms ถ้า raw เปลี่ยน พิมพ์ทันที ([EDGE])
//   - ทุก 1 วิ สรุป: เจอกี่ % ของเวลา, เปลี่ยนกี่ครั้ง
//
//  วิธีทดสอบ:
//   1) ไม่มีอะไรหน้า sensor → ควรได้ detect=0%
//   2) เอามือ 3–5 cm หน้า sensor ค้างไว้ → ควรได้ detect≈100%
//   3) ขยับมือออกช้าๆ → ดูว่าระยะไกลสุดที่ยังเจอได้ (ปรับ pot ระยะ)
//   4) นอนบนเตียงจริง → ถ้า detect แค่ 5–30% และกระพริบ = ติดตั้ง/ระยะไม่ดี ไม่ใช่ sensor พัง
// ============================================================
#include <Arduino.h>

#define PIN_IR           26
#define PIN_LED          2
#define IR_ACTIVE_LEVEL  LOW     // KY-032: LOW = เจอ (ถ้ากลับด้านเปลี่ยนเป็น HIGH)
#define SAMPLE_MS        20
#define REPORT_MS        1000

static int      lastRaw;
static uint32_t lastSample = 0, lastReport = 0;
static uint32_t nSamples = 0, nDetect = 0, nEdges = 0;
static uint32_t detStart = 0;            // เริ่มเจอเมื่อไหร่ (วัดว่าเจอค้างนานแค่ไหน)

void setup() {
  Serial.begin(115200);
  delay(200);
  pinMode(PIN_IR, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  lastRaw = digitalRead(PIN_IR);
  Serial.println();
  Serial.println("===== KY-032 IR test =====");
  Serial.printf(" OUT → GPIO %d, active=%s, sample %d ms\n", PIN_IR,
                IR_ACTIVE_LEVEL == LOW ? "LOW" : "HIGH", SAMPLE_MS);
  Serial.printf(" เริ่มต้น raw=%d (%s)\n", lastRaw, lastRaw == IR_ACTIVE_LEVEL ? "เจอ" : "ไม่เจอ");
  Serial.println(" เอามือ 3-5 cm หน้า sensor แล้วดู [EDGE] / detect %");
  Serial.println("==========================");
}

void loop() {
  uint32_t now = millis();

  if (now - lastSample >= SAMPLE_MS) {
    lastSample = now;
    int raw = digitalRead(PIN_IR);
    bool det = raw == IR_ACTIVE_LEVEL;
    digitalWrite(PIN_LED, det ? HIGH : LOW);       // LED บอร์ด = ESP32 เห็นว่าเจอ
    nSamples++;
    if (det) nDetect++;

    if (raw != lastRaw) {
      nEdges++;
      if (det) {
        detStart = now;
        Serial.printf("[EDGE] %7lu ms  raw=%d  → เจอ\n", (unsigned long)now, raw);
      } else {
        Serial.printf("[EDGE] %7lu ms  raw=%d  → หาย (เจอค้างไว้ %lu ms)\n",
                      (unsigned long)now, raw, (unsigned long)(now - detStart));
      }
      lastRaw = raw;
    }
  }

  if (now - lastReport >= REPORT_MS) {
    lastReport = now;
    uint32_t pct = nSamples ? nDetect * 100 / nSamples : 0;
    char bar[21];
    uint32_t fill = pct / 5;
    for (int i = 0; i < 20; i++) bar[i] = i < (int)fill ? '#' : '.';
    bar[20] = 0;
    Serial.printf("[1s] raw=%d  detect=%3lu%% [%s]  edges=%lu  %s\n",
                  lastRaw, (unsigned long)pct, bar, (unsigned long)nEdges,
                  pct >= 90 ? "เจอนิ่ง" : pct >= 10 ? "กระพริบ (ขอบระยะ/ติดตั้ง)" : pct > 0 ? "เจอแวบๆ" : "ไม่เจอ");
    nSamples = nDetect = nEdges = 0;
  }
}
