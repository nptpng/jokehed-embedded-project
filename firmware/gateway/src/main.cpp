// ============================================================
//  firmware/gateway/src/main.cpp — gw1 DayDial Gateway
//
//  Core 1: ioTask  → เซนเซอร์ + เข็ม + ปุ่ม privacy (real-time, ไม่แตะเน็ตเลย)
//  Core 0: netTask → Wi-Fi, MQTT laptop, NETPIE TLS, privacy, Shadow, event
//  สองงานคุยกันผ่าน queue/notify เท่านั้น เน็ตหลุดหรือ TLS ค้าง เข็มก็ยังขยับทันที
//
//  แก้ตามสเปก docs/message-format.md v1.4 (Pornpipat, 18 พ.ย. 2026) — ดู CHANGES-gw1.md
// ============================================================
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <ArduinoOTA.h>        // E6: อัปเดตเฟิร์มแวร์ผ่าน Wi-Fi (OTA)
#include <MQTT.h>              // 256dpi/MQTT (lwmqtt): publish QoS 1 + รอ PUBACK ได้
#include <LittleFS.h>
#include <ESP32Servo.h>
#include <Preferences.h>       // dial: remember the last needle angle over a reboot
#include <ArduinoJson.h>
#include <time.h>
#include <sys/time.h>
#include <esp_idf_version.h>
#include <esp_task_wdt.h>      // Watchdog: รีบูตอัตโนมัติถ้า task ค้างเกิน WDT_TIMEOUT_S
#include "soc/gpio_reg.h"
#include "config.h"
#include "rules.h"
#include "espnow_link.h"       // bed1 → gw1 ตรงทาง ESP-NOW (ไม่ผ่านโน้ตบุ๊ก)

using daydial::Act;
using daydial::Group;

// ════════════════════ 1. CONFIG (ค่าใน config.h มาก่อน) ════════════════════
#ifndef MQTT_PASSWORD
  #ifdef MQTT_PASS
    #define MQTT_PASSWORD MQTT_PASS
  #else
    #define MQTT_PASSWORD ""
  #endif
#endif
#ifndef MQTT_CLIENT_ID
  #define MQTT_CLIENT_ID "gw1"
#endif
#ifndef NETPIE_VERIFY_TLS
  #define NETPIE_VERIFY_TLS 1   // E5: ตรวจ CA จริง (USERTrust RSA ใช้กับพอร์ต 8883 เท่านั้น)
#endif
#ifndef OTA_PASSWORD
  #define OTA_PASSWORD ""       // E6: ตั้งรหัสผ่าน OTA ใน config.h (ห้าม commit)
#endif
#ifndef WDT_TIMEOUT_S
  #define WDT_TIMEOUT_S 30      // Watchdog timeout (วินาที): ค้างเกินนี้รีบูตเองใน ≤ 1 นาที
#endif

// ESP-NOW bed1 ↔ gw1 (กุญแจต้องตรงกับ firmware/node/bed1/config.h)
#ifndef LINK_PMK
  #define LINK_PMK "DayDial-PMK-0001"
#endif
#ifndef LINK_LMK
  #define LINK_LMK "DayDial-LMK-bed1"
#endif
#ifndef LINK_ENCRYPT
  #define LINK_ENCRYPT 1
#endif
#ifndef PIN_LINK_LED
  #define PIN_LINK_LED 2      // LED บนบอร์ด DOIT กะพริบทุกครั้งที่รับ bed1 ทาง ESP-NOW
#endif
static_assert(sizeof(LINK_PMK) - 1 == 16, "LINK_PMK ต้องยาว 16 ตัวอักษร");
static_assert(sizeof(LINK_LMK) - 1 == 16, "LINK_LMK ต้องยาว 16 ตัวอักษร");

// Pins ตามสเปกทีม (handoff 02)
#ifndef PIN_LDR
  #define PIN_LDR 35          // bare LDR + 10k (ADC1). 6 Dec: GPIO 35 on the real clock (was KY-018 on GPIO 34)
#endif
#ifndef PIN_TRIG
  #define PIN_TRIG 12
#endif
#ifndef PIN_ECHO
  #define PIN_ECHO 14         // ผ่านตัวแบ่งแรงดัน 1k/2k
#endif
#ifndef PIN_SERVO
  #define PIN_SERVO 13
#endif
#ifndef PIN_BTN_PRIV
  #define PIN_BTN_PRIV 25     // INPUT_PULLUP กด = LOW
#endif
#ifndef PIN_LED_R
  #define PIN_LED_R 26
#endif
#ifndef PIN_LED_G
  #define PIN_LED_G 27
#endif
#ifndef PIN_LED_B
  #define PIN_LED_B 33        // 14 เป็น ECHO แล้ว
#endif
#if PIN_LED_B == PIN_ECHO || PIN_LED_R == PIN_ECHO || PIN_LED_G == PIN_ECHO || PIN_LINK_LED == PIN_ECHO
  #error "ขา LED ชนกับ PIN_ECHO — แก้ใน config.h"
#endif
#if PIN_LDR == PIN_LED_R || PIN_LDR == PIN_LED_G || PIN_LDR == PIN_LED_B || PIN_LDR == PIN_ECHO || PIN_LDR == PIN_TRIG || PIN_LDR == PIN_SERVO
  #error "ขา PIN_LDR ชนกับขาอื่น — ใช้ GPIO 35 หรือ 34 (ADC1)"
#endif

// Thresholds
#ifndef DIAL_REVERSED
  #define DIAL_REVERSED 0         // 1 = servo turns the other way to the dial labels → send 180 - angle (set in config.h)
#endif
#ifndef SERVO_PWM_OFF_MS
  #define SERVO_PWM_OFF_MS 1000   // M7 safety: PWM off this long after the LAST step of a move
#endif
#ifndef DIAL_STEP_DEG
  #define DIAL_STEP_DEG 5         // 7 Dec: the needle moves in small steps (5 deg per 60 ms io tick = about 80 deg/s).
#endif                            // A direct 150 deg jump made the SG90 on USB 5 V lose its position and run to the end stop.
#ifndef DESK_THRESHOLD_CM
  #define DESK_THRESHOLD_CM 80
#endif
#ifndef LDR_INTERVAL_MS
  #define LDR_INTERVAL_MS 1000    // อ่าน LDR ทุก 1 วิ (handoff 02)
#endif
#ifndef LDR_DARK_THRESHOLD
  #define LDR_DARK_THRESHOLD 800  // bare LDR + 10k (วัด 6 ธ.ค.: เปิดไฟ 2200–2300, ปิดไฟ 0–500 · เดิม KY-018 = 1500): ค่าดิบ ADC 0–4095 แบ่งมืด/สว่าง (ตรงกับ rules.h และ dashboard)
#endif
#ifndef LDR_DARK_IS_HIGH
  #define LDR_DARK_IS_HIGH 0      // KY-018: มืด = ค่าต่ำ (≤ threshold) · ถ้าโมดูลมืด=ค่าสูง ให้ตั้ง 1 ใน config.h
#endif
#ifndef SENSOR_LOG
  #define SENSOR_LOG 1              // พิมพ์แสง + ระยะทุก 1 วิ ไว้จดค่า calibrate (ใช้งานจริงตั้ง 0)
#endif
static_assert(LDR_DARK_THRESHOLD > 0 && LDR_DARK_THRESHOLD < 4095, "LDR_DARK_THRESHOLD ต้องอยู่ 1..4094");

// Topics
#ifndef TOPIC_BED1
  #define TOPIC_BED1 "daydial/node/bed1"
#endif
#ifndef TOPIC_CAM1
  #define TOPIC_CAM1 "daydial/node/cam1"
#endif
#ifndef TOPIC_PC1
  #define TOPIC_PC1 "daydial/pc/pc1"
#endif
#ifndef TOPIC_CMD
  #define TOPIC_CMD "daydial/gw/cmd"
#endif
#ifndef TOPIC_ALERT
  #define TOPIC_ALERT "daydial/gw/alert"       // gw1 → Telegram bot
#endif
#ifndef TOPIC_ACK
  #define TOPIC_ACK "daydial/gw/ack"           // gw1 → bed1: ยืนยันว่า gw1 รับ sample แล้ว
#endif
#ifndef TOPIC_PRIVACY
  #define TOPIC_PRIVACY "daydial/gw/privacy"   // gw1 → yolo_bridge + bot (retained)
#endif
#ifndef NETPIE_HOST
  #define NETPIE_HOST "mqtt.netpie.io"
#endif
#ifndef NETPIE_PORT
  #define NETPIE_PORT 8883
#endif
#ifndef NETPIE_SHADOW
  #define NETPIE_SHADOW "@shadow/data/update"
#endif
#ifndef NETPIE_EVENT
  #define NETPIE_EVENT "@msg/daydial/event"
#endif

// ค่าที่ใช้เฉพาะในไฟล์นี้
constexpr uint32_t IO_PERIOD_MS       = 60;     // รอบ ultrasonic (datasheet ≥ 60 ms)
constexpr uint32_t LDR_PERIOD_MS      = LDR_INTERVAL_MS;
constexpr uint32_t RAW_PERIOD_MS      = 5000;   // partial Shadow (raw) ตามรอบ sample
constexpr uint32_t HEARTBEAT_MS       = 60000;  // state snapshot (สเปกข้อ 6)
constexpr uint32_t STALE_MS           = 15000;  // bed1/cam1 ไม่ส่งเกินนี้ = offline
constexpr int      DESK_HYSTERESIS_CM = 10;     // กันสถานะกระพริบตรงขอบ
constexpr int      DIST_NONE          = 999;
constexpr uint32_t RETRY_WIFI_MS      = 10000;
constexpr uint32_t RETRY_LOCAL_MS     = 5000;
constexpr uint32_t RETRY_NETPIE_MS    = 8000;
constexpr uint8_t  BTN_DEBOUNCE_TICKS = 3;      // 3 × 60 ms = 180 ms
constexpr time_t   TIME_VALID_AFTER   = 1700000000;
constexpr uint32_t MQTT_CMD_TIMEOUT_MS = 2000;  // รอ PUBACK/SUBACK สูงสุด (บล็อกแค่ netTask)
constexpr uint32_t DRAIN_GAP_MS       = 200;    // ข้อ 7.1: เว้น ~200 ms ต่อ event ย้อนหลัง
constexpr uint16_t QUEUE_MAX          = 500;    // คิว event (~230 B/อัน ≈ 115 KB ให้พอกับ LittleFS ~190 KB ของ min_spiffs)
constexpr uint32_t QUEUE_COMPACT_AT   = 32768;  // head เลยเท่านี้แล้วค่อยเขียนไฟล์ใหม่
constexpr uint32_t SAVE_PERIOD_MS     = 300000; // เซฟ today_min ลง flash ทุก 5 นาที (+ ทุกครั้งที่ปิด event)

constexpr uint32_t RULES_TICK_MS      = 1000;   // ป้อนโต๊ะ/แสงให้ rules และเรียก tick ทุก 1 วิ
#ifndef LABEL_MIN_P
  #define LABEL_MIN_P 0.5f                      // conf ขั้นต่ำของ YOLO (bridge กรองแล้ว กันไว้อีกชั้น) · ตั้งใหม่ใน config.h ให้ตรง YOLO_CONF
#endif

// ════════════════════ 2. SHARED STATE (io ↔ net) ════════════════════
struct Sensors {
  int    distCm  = DIST_NONE;
  time_t deskTs  = 0;
  bool   atDesk  = false;
  int    ldrRaw  = 0;
  time_t ldrTs   = 0;
};
static Sensors      g_sensors;
static portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;

static Sensors readSensors() {
  portENTER_CRITICAL(&g_mux); Sensors s = g_sensors; portEXIT_CRITICAL(&g_mux);
  return s;
}

static QueueHandle_t dialQueue     = nullptr;   // net → io : activity ใหม่
static TaskHandle_t  netTaskHandle = nullptr;   // io → net : notify bits
constexpr uint32_t   NOTIFY_SHADOW   = 1u << 0; // คนนั่ง/ลุก → ส่ง raw ทันที
constexpr uint32_t   NOTIFY_PRIV_BTN = 1u << 1; // กดปุ่ม privacy

static void notifyNet(uint32_t bit) {
  if (netTaskHandle) xTaskNotify(netTaskHandle, bit, eSetBits);
}

static bool   timeValid() { return time(nullptr) >= TIME_VALID_AFTER; }
static time_t nowUnix()   { time_t t = time(nullptr); return t >= TIME_VALID_AFTER ? t : 0; }

// ซิงค์เวลาจาก timestamp ในข้อความภายนอก (เมื่อไม่มีเน็ตสำหรับ NTP)
static void syncTimeIfInvalid(time_t ts) {
  if (!timeValid() && ts >= TIME_VALID_AFTER) {
    struct timeval tv = { .tv_sec = ts, .tv_usec = 0 };
    settimeofday(&tv, nullptr);
    Serial.printf("[time] Synced clock from incoming message ts=%ld\n", (long)ts);
  }
}

// ════════════════════ 3. ULTRASONIC (ISR, ไม่บล็อก) ════════════════════
static volatile uint32_t echoRiseUs  = 0;
static volatile uint32_t echoWidthUs = 0;
static volatile bool     echoReady   = false;

static void IRAM_ATTR onEchoEdge() {
  uint32_t now = micros();
  if ((REG_READ(GPIO_IN_REG) >> PIN_ECHO) & 1) echoRiseUs = now;
  else { echoWidthUs = now - echoRiseUs; echoReady = true; }
}

static void triggerUltrasonic() {
  echoReady = false;
  digitalWrite(PIN_TRIG, HIGH); delayMicroseconds(10); digitalWrite(PIN_TRIG, LOW);
}

static int median5(const int* v) {
  int a[5]; memcpy(a, v, sizeof(a));
  for (int i = 1; i < 5; i++)
    for (int j = i; j > 0 && a[j - 1] > a[j]; j--) { int t = a[j]; a[j] = a[j - 1]; a[j - 1] = t; }
  return a[2];
}

// เรียกทุก IO_PERIOD_MS: อ่านผลรอบก่อน แล้วยิงรอบใหม่
static void updateUltrasonic() {
  static int     history[5] = {DIST_NONE, DIST_NONE, DIST_NONE, DIST_NONE, DIST_NONE};
  static uint8_t idx = 0;

  int cm = DIST_NONE;
  if (echoReady) {
    cm = echoWidthUs / 58;            // µs → cm
    if (cm < 2) cm = DIST_NONE;
    else if (cm > 400) cm = 400;      // echo มาแต่ไกลเกินระยะ = ไม่มีใครที่โต๊ะ (ยัง valid → away) · ไม่มี echo เลย = 999 อ่านไม่ได้
  } else if (digitalRead(PIN_ECHO) == HIGH) {
    cm = 400;                         // pulse ยังไม่จบ (> 60 ms ≈ > 10 m) = ไม่เจอวัตถุ · สาย ECHO หลุด = LOW (divider ดึงลง GND) → ยัง 999
  }
  history[idx] = cm;
  idx = (idx + 1) % 5;
  int dist = median5(history);        // ตัด spike ทิ้ง

  Sensors s = readSensors();
  bool atDesk = s.atDesk ? dist < DESK_THRESHOLD_CM + DESK_HYSTERESIS_CM
                         : dist < DESK_THRESHOLD_CM;

  time_t ts = nowUnix();              // ห้ามเรียก time() ใน critical section
  portENTER_CRITICAL(&g_mux);
  g_sensors.distCm = dist;
  g_sensors.atDesk = atDesk;
  g_sensors.deskTs = ts;
  portEXIT_CRITICAL(&g_mux);

  if (atDesk != s.atDesk) {
    Serial.printf("[US] %d cm → %s\n", dist, atDesk ? "PERSON at desk" : "empty");
    notifyNet(NOTIFY_SHADOW);         // แดชบอร์ดเห็นทันที ไม่ต้องรอ 5 วิ
  }
  triggerUltrasonic();
}

// ════════════════════ 4. LDR (bare LDR + 10 kΩ, PIN_LDR = GPIO 35 ADC1) ════════════════════
// 6 ธ.ค.: 3.3 V → LDR → GPIO 35 → 10 kΩ → GND (เดิม KY-018 ที่ GPIO 34) · Raw 0–4095, อ่านทุก 1 วิ
// Shadow ส่ง `light` เป็นค่าดิบ 0–4095 ตามสเปก · ทิศมืด/สว่างตั้งด้วย LDR_DARK_IS_HIGH
static bool ldrIsDark(int raw) {
  return LDR_DARK_IS_HIGH ? raw >= LDR_DARK_THRESHOLD : raw <= LDR_DARK_THRESHOLD;
}

// rules.h ถือว่า "มืด = ค่า ≤ ldrDarkMax" → ถ้าโมดูลมืด=ค่าสูง ป้อนค่ากลับด้าน (4095 − raw) ให้ rules
static int ldrForRules(int raw) { return LDR_DARK_IS_HIGH ? 4095 - raw : raw; }

static daydial::Config rulesConfig() {
  daydial::Config c;
  c.ldrDarkMax = ldrForRules(LDR_DARK_THRESHOLD);   // ldrIsDark(raw) ⇔ ldrForRules(raw) ≤ ldrDarkMax
  return c;
}

static void updateLdr() {
  static int8_t wasDark = -1;         // -1 = ยังไม่เคยอ่าน → พิมพ์ครั้งแรกเสมอ
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogRead(PIN_LDR);   // เฉลี่ย 8 ครั้ง ลดสัญญาณรบกวน ADC
  int raw = (int)(sum / 8);
  time_t ts = nowUnix();              // นอก critical section
  portENTER_CRITICAL(&g_mux); g_sensors.ldrRaw = raw; g_sensors.ldrTs = ts; portEXIT_CRITICAL(&g_mux);

  bool dark = ldrIsDark(raw);
  if ((int8_t)dark != wasDark) {
    wasDark = dark;
    Serial.printf("[LDR] raw=%d → %s (threshold %d, มืด=ค่า%s)\n", raw, dark ? "DARK" : "LIGHT",
                  LDR_DARK_THRESHOLD, LDR_DARK_IS_HIGH ? "สูง" : "ต่ำ");
  }
}

// ════════════════════ 5. PRIVACY BUTTON (poll + debounce ใน ioTask) ════════════════════
static void updatePrivacyButton() {
  static bool    stable = HIGH;     // INPUT_PULLUP: ปล่อย = HIGH
  static uint8_t count  = 0;
  bool level = digitalRead(PIN_BTN_PRIV);
  if (level == stable) { count = 0; return; }
  if (++count < BTN_DEBOUNCE_TICKS) return;
  stable = level; count = 0;
  if (stable == LOW) notifyNet(NOTIFY_PRIV_BTN);   // นับเฉพาะตอนกดลง
}

// ════════════════════ 6. DIAL (servo) ════════════════════
static Servo    servo;
static Preferences dialPrefs;
static bool     servoOn    = false;
static uint32_t servoOnAt  = 0;
static int8_t   dialGroup  = -1;      // กลุ่มที่เข็มชี้อยู่ (-1 = ยังไม่เคยขยับตั้งแต่บูต)
static int16_t  dialAngle  = -1;      // มุมที่ส่งให้ servo ล่าสุด (-1 = ยังไม่ได้โหลดจาก flash)
static int16_t  dialTarget = -1;      // มุมปลายทาง · เดินไปทีละ DIAL_STEP_DEG ต่อรอบ io (60 ms)

// คิวเข็มส่ง "กลุ่ม" (0–5) ไม่ใช่กิจกรรม · 6 มุม 15°–165° อยู่ใน rules.cpp (groupAngle)
// ขยับเฉพาะตอนกลุ่มเปลี่ยน: กิจกรรมเปลี่ยนแต่อยู่กลุ่มเดิม (เช่น reading → work) เข็มไม่ต้องสั่น
// 7 ธ.ค.: ไม่กระโดดไปมุมใหม่ทีเดียว (กระแสพุ่ง → SG90 หลุดตำแหน่ง) แต่ตั้งเป้าไว้ แล้ว dialStep() เดินไปทีละน้อย
static void dialMoveTo(uint8_t g) {
  if (g >= (uint8_t)Group::Count) g = (uint8_t)Group::Other;
  if ((int8_t)g == dialGroup) {
    return;
  }
  dialGroup = (int8_t)g;
  int angle = daydial::groupAngle((Group)g);   // มุมบนหน้าปัด (15 = sleep ซ้ายสุด)
  if (DIAL_REVERSED) angle = 180 - angle;      // servo ติดกลับด้าน → กลับมุมที่ส่งจริง
  if (dialAngle < 0) {                         // ครั้งแรกหลังบูต: เริ่มจากมุมที่จำไว้ใน flash (ไม่มี = กลางหน้าปัด)
    dialPrefs.begin("dial", false);
    dialAngle = constrain((int)dialPrefs.getShort("angle", 90), 0, 180);
  }
  dialTarget = angle;
  Serial.printf("[Dial] → %s (%d° จาก %d°)\n", daydial::groupName((Group)g), angle, dialAngle);
}

// เรียกทุกรอบ io (60 ms): เดินเข้าหาเป้าทีละ DIAL_STEP_DEG · ถึงแล้วจำมุมลง flash
static void dialStep(uint32_t now) {
  if (dialTarget < 0 || dialAngle == dialTarget) return;
  int diff = dialTarget - dialAngle;
  if (abs(diff) <= DIAL_STEP_DEG) dialAngle = dialTarget;
  else dialAngle += (diff > 0) ? DIAL_STEP_DEG : -DIAL_STEP_DEG;
  if (!servoOn) servo.attach(PIN_SERVO);
  servo.write(dialAngle);
  servoOn = true;
  servoOnAt = now;                             // นับ PWM-off ใหม่จากก้าวล่าสุด
  if (dialAngle == dialTarget) dialPrefs.putShort("angle", dialAngle);
}

static void dialAutoOff(uint32_t now) {
  if (servoOn && now - servoOnAt >= SERVO_PWM_OFF_MS) {
    servo.detach();
    pinMode(PIN_SERVO, OUTPUT);                // ขาไม่ลอยหลังตัด PWM (ไม่มีพัลส์ = servo ปล่อยแรง)
    digitalWrite(PIN_SERVO, LOW);
    servoOn = false;
  }
}

// ════════════════════ 7. IO TASK (core 1, real-time) ════════════════════
static void ioTask(void*) {
  esp_task_wdt_add(nullptr);
  TickType_t lastWake = xTaskGetTickCount();
  updateLdr();                       // อ่านค่าแสงครั้งแรกทันทีตอนบูต ไม่ให้ค้างที่ 0
  uint32_t   lastLdr  = millis();
  triggerUltrasonic();

  for (;;) {
    esp_task_wdt_reset();
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(IO_PERIOD_MS));
    uint32_t now = millis();

    updateUltrasonic();
    updatePrivacyButton();
    if (now - lastLdr >= LDR_PERIOD_MS) {
      lastLdr = now;
      updateLdr();
#if SENSOR_LOG
      Sensors s = readSensors();
      if (s.distCm == DIST_NONE)
        Serial.printf("[SENS] light=%d (%s)  dist=--- (อ่านไม่ได้: เช็กสาย ECHO/divider)\n",
                      s.ldrRaw, ldrIsDark(s.ldrRaw) ? "มืด" : "สว่าง");
      else
        Serial.printf("[SENS] light=%d (%s)  dist=%d cm → %s\n", s.ldrRaw, ldrIsDark(s.ldrRaw) ? "มืด" : "สว่าง",
                      s.distCm, s.atDesk ? "มีคนที่โต๊ะ" : "ว่าง");
#endif
    }

    uint8_t act;
    while (xQueueReceive(dialQueue, &act, 0) == pdTRUE) dialMoveTo(act);
    dialStep(now);
    dialAutoOff(now);
  }
}

// ════════════════════ 8. NETWORK (ทุกอย่างข้างล่างรันใน netTask เท่านั้น) ════════════════════
// USERTrust RSA Certification Authority (Sectigo) — root ของ mqtt.netpie.io:8883
// ตรวจแล้ว 18 พ.ย. 2026: openssl verify ผ่าน, หมดอายุ 2038-01-18
static const char NETPIE_CA[] PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
MIIF3jCCA8agAwIBAgIQAf1tMPyjylGoG7xkDjUDLTANBgkqhkiG9w0BAQwFADCB
iDELMAkGA1UEBhMCVVMxEzARBgNVBAgTCk5ldyBKZXJzZXkxFDASBgNVBAcTC0pl
cnNleSBDaXR5MR4wHAYDVQQKExVUaGUgVVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNV
BAMTJVVTRVJUcnVzdCBSU0EgQ2VydGlmaWNhdGlvbiBBdXRob3JpdHkwHhcNMTAw
MjAxMDAwMDAwWhcNMzgwMTE4MjM1OTU5WjCBiDELMAkGA1UEBhMCVVMxEzARBgNV
BAgTCk5ldyBKZXJzZXkxFDASBgNVBAcTC0plcnNleSBDaXR5MR4wHAYDVQQKExVU
aGUgVVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNVBAMTJVVTRVJUcnVzdCBSU0EgQ2Vy
dGlmaWNhdGlvbiBBdXRob3JpdHkwggIiMA0GCSqGSIb3DQEBAQUAA4ICDwAwggIK
AoICAQCAEmUXNg7D2wiz0KxXDXbtzSfTTK1Qg2HiqiBNCS1kCdzOiZ/MPans9s/B
3PHTsdZ7NygRK0faOca8Ohm0X6a9fZ2jY0K2dvKpOyuR+OJv0OwWIJAJPuLodMkY
tJHUYmTbf6MG8YgYapAiPLz+E/CHFHv25B+O1ORRxhFnRghRy4YUVD+8M/5+bJz/
Fp0YvVGONaanZshyZ9shZrHUm3gDwFA66Mzw3LyeTP6vBZY1H1dat//O+T23LLb2
VN3I5xI6Ta5MirdcmrS3ID3KfyI0rn47aGYBROcBTkZTmzNg95S+UzeQc0PzMsNT
79uq/nROacdrjGCT3sTHDN/hMq7MkztReJVni+49Vv4M0GkPGw/zJSZrM233bkf6
c0Plfg6lZrEpfDKEY1WJxA3Bk1QwGROs0303p+tdOmw1XNtB1xLaqUkL39iAigmT
Yo61Zs8liM2EuLE/pDkP2QKe6xJMlXzzawWpXhaDzLhn4ugTncxbgtNMs+1b/97l
c6wjOy0AvzVVdAlJ2ElYGn+SNuZRkg7zJn0cTRe8yexDJtC/QV9AqURE9JnnV4ee
UB9XVKg+/XRjL7FQZQnmWEIuQxpMtPAlR1n6BB6T1CZGSlCBst6+eLf8ZxXhyVeE
Hg9j1uliutZfVS7qXMYoCAQlObgOK6nyTJccBz8NUvXt7y+CDwIDAQABo0IwQDAd
BgNVHQ4EFgQUU3m/WqorSs9UgOHYm8Cd8rIDZsswDgYDVR0PAQH/BAQDAgEGMA8G
A1UdEwEB/wQFMAMBAf8wDQYJKoZIhvcNAQEMBQADggIBAFzUfA3P9wF9QZllDHPF
Up/L+M+ZBn8b2kMVn54CVVeWFPFSPCeHlCjtHzoBN6J2/FNQwISbxmtOuowhT6KO
VWKR82kV2LyI48SqC/3vqOlLVSoGIG1VeCkZ7l8wXEskEVX/JJpuXior7gtNn3/3
ATiUFJVDBwn7YKnuHKsSjKCaXqeYalltiz8I+8jRRa8YFWSQEg9zKC7F4iRO/Fjs
8PRF/iKz6y+O0tlFYQXBl2+odnKPi4w2r78NBc5xjeambx9spnFixdjQg3IM8WcR
iQycE0xyNN+81XHfqnHd4blsjDwSXWXavVcStkNr/+XeTWYRUc+ZruwXtuhxkYze
Sf7dNXGiFSeUHM9h4ya7b6NnJSFd5t0dCy5oGzuCr+yDZ4XUmFF0sbmZgIn/f3gZ
XHlKYC6SQK5MNyosycdiyA5d9zZbyuAlJQG03RoHnHcAP9Dc1ew91Pq7P8yF1m9/
qS3fuQL39ZeatTXaw2ewh0qpKJ4jjv9cJ2vhsE/zB+4ALtRZh8tSQZXq9EfX7mRB
VXyNWQKV3WKdwrnuWih0hKWbt5DHDAff9Yk2dDLWKMGwsAvgnEzDHNb842m1R0aB
L6KCq9NjRHDEjf8tM7qtj3u1cIiuPhnPQCjY/MiQu12ZIvVS5ljFH4gxQ+6IHdfG
jjxDah2nGN59PRbxYvnKkKj9
-----END CERTIFICATE-----
)EOF";

static WiFiClient       wifiClient;
static WiFiClientSecure tlsClient;
static MQTTClient       mqttLocal(1024);    // buffer 1024
static MQTTClient       mqttNetpie(1536);

static char     bootId[12];          // "gw-xxxx" สุ่มทุกครั้งที่บูต
static uint32_t msgSeq = 0;          // seq ของ envelope ทุกข้อความที่ gw1 ส่ง

// ════════════════════ 8a. RULES + สถานะที่ netTask เป็นเจ้าของ ════════════════════
static daydial::Decider rules(rulesConfig());   // threshold แสงจาก config.h (ทิศ MH ถูกกลับให้แล้ว)
static bool        privateMode  = false;        // gw1 เป็นเจ้าของสถานะ private ที่เดียว
static const char* privSrc      = "boot";
static bool        netpieOnline = false;

// Forward declaration
static void runRules();

// bed1: ค่าดิบล่าสุด + สถิติการรับ
struct Bed1Raw {
  int vib = 0, onBed = 0, btn = 0; bool shower = false; long ts = 0;
  uint32_t seq = 0, rx = 0, dup = 0, late = 0;
  uint32_t rxMs = 0; bool seen = false;
  uint32_t rxEspnow = 0, rxMqtt = 0;      // ทุกข้อความที่มาถึงแยกตามทาง (รวมซ้ำ)
  uint32_t espnowMs = 0, mqttMs = 0;      // มาถึงล่าสุดแต่ละทาง
  const char* via = "";                   // ทางที่ส่ง sample ใหม่ล่าสุดมาถึงก่อน
};
enum class Via : uint8_t { Mqtt, EspNow };
static Bed1Raw  bed1;
static uint32_t cam1RxMs = 0, pc1RxMs = 0;
static bool     cam1Seen = false, pc1Seen = false;

static bool fresh(bool seen, uint32_t rxMs) { return seen && millis() - rxMs < STALE_MS; }

// กันซ้ำ (node_id, boot_id, seq, ts)
struct SeenKey { uint32_t boot; uint32_t seq; long ts; };
static SeenKey  seenKeys[16];
static uint8_t  seenPos = 0, seenLen = 0;

static uint32_t fnv1a(const char* s) {
  uint32_t h = 2166136261u;
  while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; }
  return h;
}
static bool seenBefore(uint32_t boot, uint32_t seq, long ts) {
  for (uint8_t i = 0; i < seenLen; i++)
    if (seenKeys[i].boot == boot && seenKeys[i].seq == seq && seenKeys[i].ts == ts) return true;
  seenKeys[seenPos] = {boot, seq, ts};
  seenPos = (seenPos + 1) % 16;
  if (seenLen < 16) seenLen++;
  return false;
}

// ════════════════════ 8b. TODAY_MIN (นับเวลาต่อกลุ่มของวันไทยปัจจุบัน) ════════════════════
constexpr int GROUP_COUNT = (int)Group::Count;
static uint32_t todaySec[GROUP_COUNT] = {0};
static int32_t  curDay        = 0;     // YYYYMMDD ของ todaySec (0 = ยังไม่รู้)
static uint32_t droppedEvents = 0;
static bool     stateDirty    = false;

static int32_t dayOf(time_t t) {
  struct tm tm; localtime_r(&t, &tm);
  return (tm.tm_year + 1900) * 10000 + (tm.tm_mon + 1) * 100 + tm.tm_mday;
}
static time_t midnightOf(time_t t) {
  struct tm tm; localtime_r(&t, &tm);
  tm.tm_hour = tm.tm_min = tm.tm_sec = 0; tm.tm_isdst = 0;
  return mktime(&tm);
}

// ข้ามเที่ยงคืน → เริ่มนับวันใหม่
static void checkRollover(time_t now) {
  int32_t d = dayOf(now);
  if (d == curDay) return;
  if (curDay != 0) Serial.printf("[today] new day %ld → reset\n", (long)d);
  memset(todaySec, 0, sizeof(todaySec));
  curDay = d;
  stateDirty = true;
}

// วินาทีของช่วง [from,to) ที่อยู่ในวันนี้
static uint32_t secToday(time_t from, time_t to, time_t now) {
  time_t dayStart = midnightOf(now);
  if (from < dayStart) from = dayStart;
  return to > from ? (uint32_t)(to - from) : 0;
}

// sign=+1 ตอนปิด event, -1 ตอน event ถูกแก้ให้สั้นลง (ย้อนเวลานอน)
static void accrue(Act act, time_t from, time_t to, int sign) {
  if (from <= 0 || to <= from) return;
  checkRollover(to);
  uint32_t s = secToday(from, to, to);
  uint32_t& slot = todaySec[(int)daydial::actGroup(act)];
  slot = sign > 0 ? slot + s : (slot > s ? slot - s : 0);
  stateDirty = true;
}

static void addTodayMin(JsonObject d, time_t now) {
  checkRollover(now);
  uint32_t sec[GROUP_COUNT];
  memcpy(sec, todaySec, sizeof(sec));
  daydial::Event h;                                         // event ที่ปิดแล้วแต่ยังรอส่ง
  if (rules.held(h)) sec[(int)daydial::actGroup(h.act)] += secToday(h.start, h.end, now);
  if (rules.since() > 0)                                     // กิจกรรมที่ยังไม่ปิด
    sec[(int)daydial::actGroup(rules.current())] += secToday(rules.since(), now, now);
  char day[16];
  snprintf(day, sizeof(day), "%04ld-%02ld-%02ld", (long)(curDay / 10000), (long)(curDay / 100 % 100), (long)(curDay % 100));
  d["day"] = day;
  JsonObject t = d["today_min"].to<JsonObject>();
  for (int g = 0; g < GROUP_COUNT; g++) t[daydial::groupName((Group)g)] = sec[g] / 60;
}

// ════════════════════ 8c. LittleFS: state + คิว event (E4, ข้อ 7.1) ════════════════════
static const char* STATE_FILE = "/state.json";
static const char* QUEUE_FILE = "/evq.jsonl";
static const char* HEAD_FILE  = "/evq.head";
static bool     fsOk       = false;
static uint32_t queueHead  = 0;   // offset ของ event ที่ยังไม่ส่ง
static uint16_t queueCount = 0;

// ค่าที่โหลดตอนบูต ส่งต่อให้ rules.restore() ใน setup()
static uint8_t  bootAct = (uint8_t)Act::Unknown;
static long     bootSince = 0;
static uint32_t bootNextNo = 1;

static void saveState() {
  if (!fsOk) return;
  JsonDocument doc;
  doc["day"]     = curDay;
  doc["act"]     = (uint8_t)rules.current();
  doc["since"]   = (long)rules.since();
  doc["next_no"] = rules.nextEventNo();
  doc["dropped"] = droppedEvents;
  JsonArray s = doc["sec"].to<JsonArray>();
  for (int g = 0; g < GROUP_COUNT; g++) s.add(todaySec[g]);
  File f = LittleFS.open(STATE_FILE, "w");
  if (!f) return;
  serializeJson(doc, f);
  f.close();
  stateDirty = false;
}

// อ่านตอนบูต
static void loadState() {
  File f = LittleFS.open(STATE_FILE, "r");
  if (!f) return;
  JsonDocument doc;
  if (deserializeJson(doc, f) == DeserializationError::Ok) {
    curDay        = doc["day"] | 0;
    bootAct       = doc["act"] | (int)Act::Unknown;
    bootSince     = doc["since"] | 0L;
    bootNextNo    = doc["next_no"] | 1;
    droppedEvents = doc["dropped"] | 0;
    if (bootAct >= (uint8_t)Act::Count) bootAct = (uint8_t)Act::Unknown;
    JsonArray s = doc["sec"];
    for (int g = 0; g < GROUP_COUNT && g < (int)s.size(); g++) todaySec[g] = s[g] | 0;
    Serial.printf("[fs] restored act=%s day=%ld\n", daydial::actName((Act)bootAct), (long)curDay);
  }
  f.close();
}

static void saveHead() {
  File f = LittleFS.open(HEAD_FILE, "w");
  if (f) { f.print(queueHead); f.close(); }
}

// นับ event ที่ค้างในคิวตอนบูต
static void loadQueue() {
  File h = LittleFS.open(HEAD_FILE, "r");
  if (h) { queueHead = h.parseInt(); h.close(); }
  File q = LittleFS.open(QUEUE_FILE, "r");
  if (!q) { queueHead = 0; return; }
  if (queueHead > q.size()) queueHead = 0;
  q.seek(queueHead);
  queueCount = 0;
  while (q.available()) { if (q.read() == '\n') queueCount++; }
  q.close();
  Serial.printf("[fs] queue: %u event ค้าง\n", queueCount);
}

static void clearQueue() {
  LittleFS.remove(QUEUE_FILE);
  LittleFS.remove(HEAD_FILE);
  queueHead = 0; queueCount = 0;
}

// ข้ามบรรทัดแรก (หลังส่งสำเร็จ หรือทิ้งเพราะคิวเต็ม)
static void queueAdvance() {
  File q = LittleFS.open(QUEUE_FILE, "r");
  if (!q) { clearQueue(); return; }
  q.seek(queueHead);
  while (q.available() && q.read() != '\n') {}
  queueHead = q.position();
  size_t size = q.size();
  q.close();
  if (queueCount) queueCount--;
  if (queueCount == 0 || queueHead >= size) { clearQueue(); return; }

  if (queueHead >= QUEUE_COMPACT_AT) {
    File src = LittleFS.open(QUEUE_FILE, "r");
    File dst = LittleFS.open("/evq.tmp", "w");
    if (src && dst) {
      src.seek(queueHead);
      uint8_t buf[256];
      size_t n;
      while ((n = src.read(buf, sizeof(buf))) > 0) dst.write(buf, n);
    }
    if (src) src.close();
    if (dst) dst.close();
    LittleFS.remove(QUEUE_FILE);
    LittleFS.rename("/evq.tmp", QUEUE_FILE);
    queueHead = 0;
  }
  saveHead();
}

static void queuePush(const char* line, size_t n) {
  if (!fsOk) { droppedEvents++; return; }
  if (queueCount >= QUEUE_MAX) {
    queueAdvance();
    droppedEvents++;
    Serial.println("[fs] queue full → drop oldest");
  }
  File q = LittleFS.open(QUEUE_FILE, "a");
  if (!q) { droppedEvents++; return; }
  q.write((const uint8_t*)line, n);
  q.write('\n');
  q.close();
  queueCount++;
  Serial.printf("[fs] queued event (%u ค้าง)\n", queueCount);
}

static size_t queuePeek(char* buf, size_t cap) {
  File q = LittleFS.open(QUEUE_FILE, "r");
  if (!q) return 0;
  q.seek(queueHead);
  size_t n = q.readBytesUntil('\n', buf, cap - 1);
  q.close();
  buf[n] = 0;
  return n;
}

// ════════════════════ 8d. PUBLISH ════════════════════
// ── LED ──
static void setRgb(bool r, bool g, bool b) {
  digitalWrite(PIN_LED_R, r); digitalWrite(PIN_LED_G, g); digitalWrite(PIN_LED_B, b);
}
static void refreshLed() {
  if (privateMode)       setRgb(1, 1, 0);   // amber/เหลือง = private
  else if (netpieOnline) setRgb(0, 1, 0);   // green
  else                   setRgb(1, 0, 0);   // red = offline
}

// ── Envelope v/node_id/boot_id/seq/ts (สเปกข้อ 2) ──
static void addEnvelope(JsonObject o, time_t ts) {
  o["v"]       = 1;
  o["node_id"] = "gw1";
  o["boot_id"] = bootId;
  o["seq"]     = ++msgSeq;
  o["ts"]      = (long)ts;
}

static void addTags(JsonObject o, uint8_t tags) {
  JsonArray a = o["tags"].to<JsonArray>();
  if (tags & daydial::TAG_MULTITASK) a.add("multitask");
}

static void addRaw(JsonObject d) {
  Sensors s = readSensors();
  d["light"]        = s.ldrRaw;            // ADC ดิบ 0–4095
  d["light_dark"]   = ldrIsDark(s.ldrRaw); // ตาม threshold ที่ calibrate แล้ว
  d["light_ts"]     = (long)s.ldrTs;
  d["dist_cm"]      = s.distCm;
  d["desk"]         = s.atDesk ? 1 : 0;    // 0 หรือ 1 (สเปก handoff / rubric M1)
  d["desk_present"] = s.atDesk;            // true/false (แดชบอร์ด Freeboard v1)
  d["desk_ts"]      = (long)s.deskTs;
  d["desk_valid"]   = s.distCm != DIST_NONE;
  if (bed1.seen) {
    JsonObject b = d["bed1"].to<JsonObject>();
    b["vib"]          = bed1.vib;
    b["vib_window_s"] = 5;
    b["on_bed"]       = bed1.onBed;
    b["btn"]          = bed1.btn;
    b["shower_on"]    = bed1.shower;
    b["ts"]           = bed1.ts;
    b["seq"]          = bed1.seq;
    b["rx"]           = bed1.rx;
    b["dup"]          = bed1.dup;
    b["late"]         = bed1.late;
    b["via"]          = bed1.via;
    b["rx_espnow"]    = bed1.rxEspnow;
    b["rx_mqtt"]      = bed1.rxMqtt;
  }
  JsonObject on = d["online"].to<JsonObject>();
  on["bed1"]   = fresh(bed1.seen, bed1.rxMs);
  on["bed1_espnow"] = fresh(bed1.rxEspnow > 0, bed1.espnowMs);
  on["cam1"]   = fresh(cam1Seen, cam1RxMs);
  on["pc1"]    = fresh(pc1Seen, pc1RxMs);
  on["laptop"] = mqttLocal.connected();
}

// QoS 1: คืน true เมื่อได้ PUBACK จาก NETPIE แล้วเท่านั้น
static bool publishNetpieRaw(const char* topic, const char* buf, size_t n) {
  if (!mqttNetpie.connected()) return false;
  return mqttNetpie.publish(topic, buf, (int)n, false, 1);
}

static bool publishNetpie(const char* topic, JsonDocument& doc) {
  if (!mqttNetpie.connected()) return false;
  char buf[1024];
  size_t n = serializeJson(doc, buf, sizeof(buf));
  if (n == 0 || n >= sizeof(buf) - 1) { Serial.printf("[NETPIE] %s too big\n", topic); return false; }
  return publishNetpieRaw(topic, buf, n);
}

// state snapshot: เมื่อกิจกรรม/private เปลี่ยน + heartbeat 60 วิ (แก้ state_ts)
static bool publishStateShadow() {
  if (!timeValid() || !mqttNetpie.connected()) return false;
  time_t now = time(nullptr);
  Act act = rules.current();
  JsonDocument doc;
  JsonObject d = doc["data"].to<JsonObject>();
  addEnvelope(d, now);
  d["activity"]   = daydial::actName(act);
  d["group"]      = daydial::groupName(daydial::actGroup(act));
  d["act_code"]   = (int)act;
  d["group_code"] = (int)daydial::actGroup(act);
  addTags(d, rules.tags());
  d["since"]      = (long)rules.since();
  d["state_ts"]   = (long)now;
  addTodayMin(d, now);
  d["private"]    = privateMode;
  d["manual"]     = rules.manual() == Act::Unknown ? "" : daydial::actName(rules.manual());
  d["dropped_events"] = droppedEvents;
  d["queued_events"]  = queueCount;
  addRaw(d);
  doc["timestamp"] = (uint64_t)now * 1000ULL;  // เวลาจุดใน Feed (ms)
  bool ok = publishNetpie(NETPIE_SHADOW, doc);
  Serial.printf("[NETPIE] state shadow %s\n", ok ? "OK" : "FAIL");
  return ok;
}

// partial raw: ทุก 5 วิ หรือคนนั่ง/ลุก (ไม่แตะ state_ts)
static bool publishRawShadow() {
  if (!timeValid() || !mqttNetpie.connected()) return false;
  time_t now = time(nullptr);
  JsonDocument doc;
  JsonObject d = doc["data"].to<JsonObject>();
  addEnvelope(d, now);
  addRaw(d);
  doc["timestamp"] = (uint64_t)now * 1000ULL;
  return publishNetpie(NETPIE_SHADOW, doc);
}

// ── Event: ส่งสองทาง (docs/rules.md ข้อ last_event) ──
static bool publishEventLine(const char* line, size_t n) {
  if (!mqttNetpie.connected()) return false;
  JsonDocument ev;
  if (deserializeJson(ev, line, n)) return true;
  if (!publishNetpieRaw(NETPIE_EVENT, line, n)) return false;

  JsonDocument doc;
  JsonObject le = doc["data"]["last_event"].to<JsonObject>();
  le["event_id"]   = ev["event_id"];
  le["event_rev"]  = ev["event_rev"];
  le["event_no"]   = ev["event_no"];
  le["activity"]   = ev["activity"];
  le["group"]      = ev["group"];
  le["act_code"]   = ev["act_code"];
  le["group_code"] = ev["group_code"];
  le["multitask"]  = ev["multitask"];
  le["start"]      = ev["start"];
  le["end"]        = ev["end"];
  le["duration_s"] = ev["duration_s"];
  char tags[48];
  serializeJson(ev["tags"], tags, sizeof(tags));
  le["tags_json"]  = tags;
  long long endMs = (long long)(ev["end"] | 0L) * 1000LL;
  int rev = ev["event_rev"] | 1;
  doc["timestamp"] = rev == 1 ? endMs : (long long)time(nullptr) * 1000LL;
  return publishNetpie(NETPIE_SHADOW, doc);
}

static void publishEvent(const daydial::Event& e) {
  if (e.start <= 0 || e.end <= e.start - 1) return;
  if (e.rev == 1) accrue(e.act, e.start, e.end, +1);
  else if (e.prevEnd > e.end) accrue(e.act, e.end, e.prevEnd, -1);

  Group g = daydial::actGroup(e.act);
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  addEnvelope(o, nowUnix());
  char eid[40];
  snprintf(eid, sizeof(eid), "gw1-%s-%lu", bootId, (unsigned long)e.no);
  o["event_id"]   = eid;
  o["event_rev"]  = e.rev;
  o["event_no"]   = e.no;
  o["activity"]   = daydial::actName(e.act);
  o["group"]      = daydial::groupName(g);
  o["act_code"]   = (int)e.act;
  o["group_code"] = (int)g;
  o["multitask"]  = (e.tags & daydial::TAG_MULTITASK) ? 1 : 0;
  addTags(o, e.tags);
  o["start"]      = (long)e.start;
  o["end"]        = (long)e.end;
  o["duration_s"] = (long)(e.end - e.start);
  char buf[512];
  size_t n = serializeJson(doc, buf, sizeof(buf));

  bool ok = queueCount == 0 && publishEventLine(buf, n);
  if (!ok) queuePush(buf, n);
  Serial.printf("[event] %s rev%u %lds: %s\n", daydial::actName(e.act), e.rev,
                (long)(e.end - e.start), ok ? "sent" : "queued");
  saveState();
}

static void drainQueue(uint32_t now) {
  static uint32_t lastDrain = 0;
  if (queueCount == 0 || !mqttNetpie.connected() || now - lastDrain < DRAIN_GAP_MS) return;
  lastDrain = now;
  char buf[512];
  size_t n = queuePeek(buf, sizeof(buf));
  if (n == 0) { queueAdvance(); return; }
  if (publishEventLine(buf, n)) {
    queueAdvance();
    Serial.printf("[fs] resent 1 event (%u ค้าง)\n", queueCount);
  }
}

// ── Alert → daydial/gw/alert (Telegram bot ของ Narawin) ──
static void publishAlert(const daydial::Alert& a) {
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  addEnvelope(o, nowUnix());
  o["alert"]      = daydial::alertName(a.type);
  o["activity"]   = daydial::actName(a.act);
  o["duration_s"] = (long)a.durationS;
  char buf[256];
  size_t n = serializeJson(doc, buf, sizeof(buf));
  bool ok = mqttLocal.connected() && mqttLocal.publish(TOPIC_ALERT, buf, (int)n, false, 1);
  Serial.printf("[alert] %s %lds: %s\n", daydial::alertName(a.type), (long)a.durationS, ok ? "OK" : "FAIL");
}

// ── Rules: ป้อนโต๊ะ/แสง → tick → ส่งผล ──
static void runRules() {
  if (!timeValid()) return;
  time_t now = time(nullptr);
  Sensors s = readSensors();
  rules.onDesk(s.deskTs ? s.deskTs : now, s.distCm != DIST_NONE, s.atDesk);
  rules.onLight(s.ldrTs ? s.ldrTs : now, ldrForRules(s.ldrRaw));

  static daydial::Output out;
  rules.tick(now, out);
  for (uint8_t i = 0; i < out.nEvents; i++) publishEvent(out.events[i]);
  for (uint8_t i = 0; i < out.nAlerts; i++) publishAlert(out.alerts[i]);
  if (out.activityChanged) {
    Act act = rules.current();
    uint8_t g = (uint8_t)daydial::actGroup(act);
    xQueueSend(dialQueue, &g, 0);
    Serial.printf("[rules] → %s (%s)%s\n", daydial::actName(act), daydial::groupName((Group)g),
                  (rules.tags() & daydial::TAG_MULTITASK) ? " +multitask" : "");
    publishStateShadow();
    stateDirty = true;
  }
}

// ── Privacy ──
static void publishPrivacy() {
  if (!mqttLocal.connected()) return;
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  addEnvelope(o, nowUnix());
  o["private"] = privateMode;
  o["src"]     = privSrc;
  char buf[192];
  size_t n = serializeJson(doc, buf, sizeof(buf));
  bool ok = mqttLocal.publish(TOPIC_PRIVACY, buf, (int)n, true, 1);
  Serial.printf("[privacy] %s src=%s publish %s\n", privateMode ? "ON" : "OFF", privSrc, ok ? "OK" : "FAIL");
}

static void setPrivate(bool on, const char* src) {
  privateMode = on;
  privSrc = src;
  rules.setPrivate(on);
  refreshLed();
  publishPrivacy();
  runRules();
}

// ── ACK ระดับแอป ──
static void publishAck(const char* node, const char* ackBoot, uint32_t ackSeq) {
  if (!mqttLocal.connected()) return;
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  addEnvelope(o, nowUnix());
  o["ack_node"]    = node;
  o["ack_boot_id"] = ackBoot;
  o["ack_seq"]     = ackSeq;
  char buf[192];
  size_t n = serializeJson(doc, buf, sizeof(buf));
  mqttLocal.publish(TOPIC_ACK, buf, (int)n, false, 0);
}

// ── Handlers ของแต่ละ topic ──
static void handleBed1(JsonDocument& doc, Via via) {
  const char* boot = doc["boot_id"] | "";
  uint32_t seq = doc["seq"] | 0;
  long ts = doc["ts"] | 0L;
  const char* viaName = via == Via::EspNow ? "espnow" : "mqtt";
  const char* viaTag  = via == Via::EspNow ? "ESP-NOW ตรงจาก bed1" : "MQTT ผ่าน laptop";
  if (via == Via::EspNow) { bed1.rxEspnow++; bed1.espnowMs = millis(); }
  else                    { bed1.rxMqtt++;   bed1.mqttMs   = millis(); }
  bool dup = seenBefore(fnv1a(boot), seq, ts);
  if (via == Via::Mqtt) publishAck("bed1", boot, seq);
  if (dup) {
    bed1.dup++;
    Serial.printf("[bed1 <- %s] seq=%lu ซ้ำ (ได้ไปแล้ว)\n", viaTag, (unsigned long)seq);
    return;
  }
  bed1.rx++;
  bed1.via = viaName;

  syncTimeIfInvalid(ts);
  time_t now = nowUnix();
  if (!ts) ts = (long)now;
  if ((now && now - ts > (long)(STALE_MS / 1000)) || (bed1.seen && ts < bed1.ts)) {
    bed1.late++;
    return;
  }
  bed1.onBed  = doc["on_bed"] | 0;
  bed1.vib    = doc["vib"]    | 0;
  bed1.btn    = doc["btn"]    | 0;
  bed1.shower = doc["shower_on"] | false;
  bed1.ts     = ts;
  bed1.seq    = seq;
  bed1.rxMs   = millis();
  bed1.seen   = true;
  Serial.printf("[bed1 <- %s] seq=%lu on_bed=%d vib=%d shower=%d\n",
                viaTag, (unsigned long)seq, bed1.onBed, bed1.vib, bed1.shower);
  if (timeValid()) {
    rules.onBed(ts, bed1.onBed, (uint32_t)bed1.vib, bed1.shower);
    runRules();   // ประเมินผลและขยับเข็มทันทีที่ bed1 ส่งมา
  }
}

static void onBed1(JsonDocument& doc) { handleBed1(doc, Via::Mqtt); }

static void processEspNow() {
  gwlink::Bed1Msg m;
  while (gwlink::poll(m)) {
    JsonDocument doc;
    if (deserializeJson(doc, m.json, m.len)) continue;
    handleBed1(doc, Via::EspNow);
  }
}

static void printLinkStatus() {
  gwlink::Stats s = gwlink::stats();
  char ms[18] = "-";
  if (s.paired) gwlink::macStr(s.peer, ms);
  Serial.printf("[LINK] ESP-NOW ch=%u bed1=%s rx=%lu ack=%lu | MQTT-laptop %s rx=%lu | bed1 ใหม่ล่าสุดมาทาง %s\n",
                (unsigned)gwlink::channel(), ms, (unsigned long)bed1.rxEspnow, (unsigned long)s.acks,
                mqttLocal.connected() ? "ON" : "OFF", (unsigned long)bed1.rxMqtt,
                bed1.via[0] ? bed1.via : "-");
}

static void onCam1(JsonDocument& doc) {
  if (privateMode) return;
  cam1RxMs = millis();
  cam1Seen = true;
  uint16_t mask = 0;
  for (JsonObject l : doc["labels"].as<JsonArray>())
    if ((l["p"] | 0.0f) >= LABEL_MIN_P) mask |= daydial::labelBit(l["c"] | "");
  long ts = doc["ts"] | 0L;
  syncTimeIfInvalid(ts);
  if (!ts) ts = (long)nowUnix();
  if (timeValid()) {
    rules.onCam(ts, mask);
    runRules();
  }
}

static void onPc1(JsonDocument& doc) {
  pc1RxMs = millis();
  pc1Seen = true;
  long ts = doc["ts"] | 0L;
  syncTimeIfInvalid(ts);
  if (!timeValid()) return;
  if (!ts) ts = (long)nowUnix();
  rules.onPc(ts, daydial::pcCatFromString(doc["category"] | ""));
  bool valid = !doc["phone_missing_s"].isNull() && !doc["phone_checked_ts"].isNull();
  rules.onPhone(doc["phone_checked_ts"] | 0L, valid, doc["phone_missing_s"] | 0L);
  runRules();
}

static void onCmd(JsonDocument& doc) {
  const char* cmd = doc["cmd"] | "";
  bool on = doc["on"] | false;
  if (strcmp(cmd, "private") == 0) {
    Serial.printf("[CMD] private %s\n", on ? "ON" : "OFF");
    setPrivate(on, "bot");
  } else if (strcmp(cmd, "activity") == 0) {
    const char* a = doc["activity"] | "";
    Act act = !strcmp(a, "gym") ? Act::Gym : !strcmp(a, "class") ? Act::ClassManual : Act::Unknown;
    if (act == Act::Unknown) return;
    Serial.printf("[CMD] %s %s\n", a, on ? "start" : "stop");
    rules.setManual(act, on);
    runRules();
  } else if (strcmp(cmd, "time") == 0) {
    long t = doc["ts"] | 0L;
    if (t >= TIME_VALID_AFTER) {
      struct timeval tv = { .tv_sec = t, .tv_usec = 0 };
      settimeofday(&tv, nullptr);
      Serial.printf("[CMD] time set to %ld\n", t);
    }
  }
}

struct Route { const char* topic; void (*handle)(JsonDocument&); };
static const Route ROUTES[] = {
  {TOPIC_BED1, onBed1}, {TOPIC_CAM1, onCam1}, {TOPIC_PC1, onPc1}, {TOPIC_CMD, onCmd},
};

struct InMsg { char topic[48]; uint16_t len; char payload[1024]; };
constexpr int INBOX_SIZE = 4;
static InMsg   inbox[INBOX_SIZE];
static uint8_t inHead = 0, inCount = 0;

static void onMqttMessage(MQTTClient*, char topic[], char bytes[], int len) {
  if (inCount >= INBOX_SIZE || len <= 0 || len > (int)sizeof(inbox[0].payload)) {
    Serial.printf("[MQTT] drop %s (inbox เต็มหรือข้อความใหญ่เกิน)\n", topic);
    return;
  }
  InMsg& m = inbox[(inHead + inCount) % INBOX_SIZE];
  strlcpy(m.topic, topic, sizeof(m.topic));
  memcpy(m.payload, bytes, len);
  m.len = len;
  inCount++;
}

static void processInbox() {
  while (inCount) {
    InMsg& m = inbox[inHead];
    JsonDocument doc;
    if (deserializeJson(doc, (const char*)m.payload, m.len)) {
      Serial.printf("[MQTT] bad JSON on %s\n", m.topic);
    } else {
      for (const Route& r : ROUTES)
        if (strcmp(m.topic, r.topic) == 0) { r.handle(doc); break; }
    }
    inHead = (inHead + 1) % INBOX_SIZE;
    inCount--;
  }
}

// ── Connections ──
static void ensureConnections(uint32_t now) {
  static uint32_t lastWifi = 0, lastLocal = 0, lastNetpie = 0;

  if (WiFi.status() != WL_CONNECTED) {
    if (netpieOnline) { netpieOnline = false; refreshLed(); }
    if (now - lastWifi >= RETRY_WIFI_MS * 3) {
      lastWifi = now;
      Serial.printf("[WiFi] ยังไม่ต่อ \"%s\" (status=%d) → begin ใหม่\n", WIFI_SSID, (int)WiFi.status());
      WiFi.disconnect(false, false);
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
    return;
  }

  if (!mqttLocal.connected() && now - lastLocal >= RETRY_LOCAL_MS) {
    lastLocal = now;
    if (mqttLocal.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD)) {
      for (const Route& r : ROUTES) mqttLocal.subscribe(r.topic, 1);
      Serial.println("[MQTT-Local] connected + subscribed");
      publishPrivacy();
    } else {
      Serial.printf("[MQTT-Local] fail err=%d rc=%d\n", mqttLocal.lastError(), mqttLocal.returnCode());
    }
  }

  bool online = mqttNetpie.connected();
  if (!online && now - lastNetpie >= RETRY_NETPIE_MS) {
    lastNetpie = now;
    online = mqttNetpie.connect(NETPIE_CLIENT_ID, NETPIE_TOKEN, NETPIE_SECRET);
    Serial.printf("[NETPIE] connect %s (err=%d rc=%d)\n", online ? "OK" : "FAIL",
                  mqttNetpie.lastError(), mqttNetpie.returnCode());
    if (online) publishStateShadow();
  }
  if (online != netpieOnline) { netpieOnline = online; refreshLed(); }
}

// ════════════════════ 9. NET TASK (core 0) ════════════════════
static void setupOta() {
  ArduinoOTA.setHostname("daydial-gw1");
  if (OTA_PASSWORD[0] != '\0') ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() {
    Serial.println("[OTA] Start updating firmware...");
    saveState();                          // เก็บ today_min + กิจกรรมลง flash ก่อนอัปเดต
    esp_task_wdt_delete(nullptr);         // ปลด WDT ระหว่างแฟลชกันรีบูตกลางคัน
  });
  ArduinoOTA.onEnd([]() { Serial.println("\n[OTA] Done, rebooting..."); });
  ArduinoOTA.onError([](ota_error_t err) {
    Serial.printf("[OTA] Error[%u]\n", (unsigned)err);
    esp_task_wdt_add(nullptr);
  });
  ArduinoOTA.begin();
  Serial.println("[OTA] Ready (hostname: daydial-gw1) build " __DATE__ " " __TIME__);
}

static void netTask(void*) {
  esp_task_wdt_add(nullptr);
  WiFi.onEvent([](arduino_event_id_t e, arduino_event_info_t info) {
    if (e == ARDUINO_EVENT_WIFI_STA_DISCONNECTED)
      Serial.printf("[WiFi] หลุด/ต่อไม่ได้ reason=%u\n", info.wifi_sta_disconnected.reason);
    else if (e == ARDUINO_EVENT_WIFI_STA_GOT_IP)
      Serial.printf("[WiFi] ต่อแล้ว IP=%s ch=%u\n", WiFi.localIP().toString().c_str(), WiFi.channel());
  });
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  configTime(7 * 3600, 0, "pool.ntp.org", "time.nist.gov");

  gwlink::Config lc = {LINK_PMK, LINK_LMK, (bool)LINK_ENCRYPT, "bed1", bootId, PIN_LINK_LED};
  if (!gwlink::begin(lc)) Serial.println("[ESP-NOW] init FAIL → bed1 ใช้ได้แค่ทาง MQTT");

#if NETPIE_VERIFY_TLS
  tlsClient.setCACert(NETPIE_CA);
#else
  tlsClient.setInsecure();
  Serial.println("[NETPIE] WARNING: TLS ไม่ตรวจ cert (NETPIE_VERIFY_TLS=0) ห้ามใช้ตอนส่งงาน");
#endif

  wifiClient.setConnectionTimeout(800);
  mqttLocal.begin(MQTT_HOST, MQTT_PORT, wifiClient);
  mqttLocal.onMessageAdvanced(onMqttMessage);
  mqttLocal.setOptions(30, true, MQTT_CMD_TIMEOUT_MS);
  mqttNetpie.begin(NETPIE_HOST, NETPIE_PORT, tlsClient);
  mqttNetpie.setOptions(30, true, MQTT_CMD_TIMEOUT_MS);

  uint32_t lastRaw = 0, lastState = 0, lastSave = 0, lastRules = 0, lastLink = 0;
  bool     hadTime = false, otaStarted = false;
  for (;;) {
    esp_task_wdt_reset();
    uint32_t now = millis();
    processEspNow();
    ensureConnections(now);
    if (!otaStarted && WiFi.status() == WL_CONNECTED) {
      setupOta();
      otaStarted = true;
    }
    if (otaStarted) ArduinoOTA.handle();
    mqttLocal.loop();
    mqttNetpie.loop();
    processInbox();
    processEspNow();
    if (now - lastLink >= 10000) { lastLink = now; printLinkStatus(); }

    uint32_t bits = 0;
    xTaskNotifyWait(0, UINT32_MAX, &bits, pdMS_TO_TICKS(10));
    if (bits & NOTIFY_PRIV_BTN) setPrivate(!privateMode, "button");

    if (!hadTime && timeValid()) {
      hadTime = true;
      Serial.println("[NTP] synced");
      checkRollover(time(nullptr));
      lastState = 0;
    }

    if (millis() - lastRules >= RULES_TICK_MS || (bits & NOTIFY_SHADOW)) {
      lastRules = millis();
      runRules();
    }

    if (lastState == 0 || now - lastState >= HEARTBEAT_MS) {
      if (publishStateShadow()) { lastState = now; lastRaw = now; }
    } else if ((bits & NOTIFY_SHADOW) || now - lastRaw >= RAW_PERIOD_MS) {
      if (publishRawShadow()) lastRaw = now;
    }

    drainQueue(millis());

    if (hadTime && stateDirty && millis() - lastSave >= SAVE_PERIOD_MS) {
      lastSave = millis();
      saveState();
    }
  }
}

// ════════════════════ 10. SETUP ════════════════════
void setup() {
  Serial.begin(115200);
  Serial.println("\n[gw1] DayDial Gateway starting...");
  snprintf(bootId, sizeof(bootId), "gw-%04lx", (unsigned long)(esp_random() & 0xFFFF));
  Serial.printf("[gw1] boot_id=%s\n", bootId);

  pinMode(PIN_LDR, INPUT);
  analogReadResolution(12);                     // ADC 12-bit (0–4095) ตาม handoff 02
  analogSetPinAttenuation(PIN_LDR, ADC_11db);   // รองรับแรงดัน 0–3.3 V เต็มช่วงบน GPIO 34 (ADC1)
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_BTN_PRIV, INPUT_PULLUP);
  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_LED_B, OUTPUT);
  refreshLed();

  fsOk = LittleFS.begin(true);
  if (fsOk) { loadState(); loadQueue(); }
  else      Serial.println("[fs] LittleFS mount FAIL → ไม่มีคิว event");
  rules.restore((Act)bootAct, bootSince, bootNextNo);

  dialQueue = xQueueCreate(4, sizeof(uint8_t));
  attachInterrupt(digitalPinToInterrupt(PIN_ECHO), onEchoEdge, CHANGE);

  uint8_t g = (uint8_t)daydial::actGroup(rules.current());
  xQueueSend(dialQueue, &g, 0);

  // ตั้งค่า Task Watchdog Timer (รองรับทั้ง ESP-IDF 4.x และ 5.x)
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
  esp_task_wdt_config_t wdtCfg = {
    .timeout_ms = WDT_TIMEOUT_S * 1000,
    .idle_core_mask = 0,
    .trigger_panic = true,
  };
  if (esp_task_wdt_reconfigure(&wdtCfg) != ESP_OK) esp_task_wdt_init(&wdtCfg);
#else
  esp_task_wdt_init(WDT_TIMEOUT_S, true);
#endif
  Serial.printf("[WDT] enabled (%ds timeout)\n", WDT_TIMEOUT_S);

  xTaskCreatePinnedToCore(netTask, "net", 16384, nullptr, 1, &netTaskHandle, 0);
  xTaskCreatePinnedToCore(ioTask,  "io",  4096,  nullptr, 3, nullptr,        1);
}

void loop() { vTaskDelete(nullptr); }