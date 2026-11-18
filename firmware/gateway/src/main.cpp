// ============================================================
//  firmware/gateway/src/main.cpp — gw1 DayDial Gateway
//
//  Core 1: ioTask  → เซนเซอร์ + เข็ม (real-time, ไม่แตะเน็ตเลย)
//  Core 0: netTask → Wi-Fi, MQTT laptop, NETPIE TLS
//  สองงานคุยกันผ่าน queue/notify เท่านั้น เน็ตหลุดหรือ TLS ค้าง เข็มก็ยังขยับทันที
// ============================================================
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ESP32Servo.h>
#include <ArduinoJson.h>
#include <time.h>
#include "soc/gpio_reg.h"
#include "config.h"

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
  #define NETPIE_VERIFY_TLS 0   // 1 = ตรวจ CA จริง (E5) ทดสอบก่อนเปิด
#endif

// Pins ตามสเปกทีม (handoff 02)
#ifndef PIN_LDR
  #define PIN_LDR 34          // ADC1
#endif
#ifndef PIN_TRIG
  #define PIN_TRIG 5
#endif
#ifndef PIN_ECHO
  #define PIN_ECHO 18         // ผ่านตัวแบ่งแรงดัน 1k/2k
#endif
#ifndef PIN_SERVO
  #define PIN_SERVO 13
#endif
#ifndef PIN_BTN_PRIV
  #define PIN_BTN_PRIV 25
#endif
#ifndef PIN_LED_R
  #define PIN_LED_R 26
#endif
#ifndef PIN_LED_G
  #define PIN_LED_G 27
#endif
#ifndef PIN_LED_B
  #define PIN_LED_B 14
#endif

// Thresholds
#ifndef SERVO_PWM_OFF_MS
  #define SERVO_PWM_OFF_MS 1000   // M7 safety
#endif
#ifndef DESK_THRESHOLD_CM
  #define DESK_THRESHOLD_CM 80
#endif
#ifndef LDR_DARK_THRESHOLD
  #define LDR_DARK_THRESHOLD 1500
#endif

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
constexpr uint32_t IO_PERIOD_MS       = 60;    // รอบ ultrasonic (datasheet ≥ 60 ms)
constexpr uint32_t LDR_PERIOD_MS      = 1000;
constexpr uint32_t SHADOW_PERIOD_MS   = 5000;
constexpr int      DESK_HYSTERESIS_CM = 10;    // กันสถานะกระพริบตรงขอบ
constexpr int      DIST_NONE          = 999;
constexpr uint32_t RETRY_WIFI_MS      = 10000;
constexpr uint32_t RETRY_LOCAL_MS     = 5000;
constexpr uint32_t RETRY_NETPIE_MS    = 8000;

// Activities → มุมเข็ม (ใช้ชื่อ ACT_* ไม่ให้ชนกับ enum ใน config.h)
enum Act : uint8_t { ACT_SLEEP, ACT_STUDY, ACT_ENTERTAINMENT, ACT_EATING, ACT_OUTSIDE, ACT_OTHER, ACT_COUNT };
constexpr int         DIAL_ANGLE[ACT_COUNT] = {15, 45, 75, 105, 135, 165};
constexpr const char* ACT_NAME[ACT_COUNT]   = {"sleeping","studying","entertainment","eating","outside","other"};
constexpr const char* GROUP_NAME[ACT_COUNT] = {"sleep","study","entertainment","eating","outside","other"};

// ════════════════════ 2. SHARED STATE ════════════════════
struct State {
  int     distCm   = DIST_NONE;
  int     ldrRaw   = 0;
  bool    atDesk   = false;
  uint8_t activity = ACT_OTHER;
};
static State        g_state;
static portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;

static State readState() {
  portENTER_CRITICAL(&g_mux); State s = g_state; portEXIT_CRITICAL(&g_mux);
  return s;
}

static QueueHandle_t dialQueue     = nullptr;   // net → io : activity ใหม่
static TaskHandle_t  netTaskHandle = nullptr;   // io → net : "ส่ง shadow เดี๋ยวนี้"
constexpr uint32_t   NOTIFY_SHADOW = 1u << 0;

static void requestShadowNow() {
  if (netTaskHandle) xTaskNotify(netTaskHandle, NOTIFY_SHADOW, eSetBits);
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
    if (cm < 2 || cm > 400) cm = DIST_NONE;
  }
  history[idx] = cm;
  idx = (idx + 1) % 5;
  int dist = median5(history);        // ตัด spike ทิ้ง

  State s = readState();
  bool atDesk = s.atDesk ? dist < DESK_THRESHOLD_CM + DESK_HYSTERESIS_CM
                         : dist < DESK_THRESHOLD_CM;

  portENTER_CRITICAL(&g_mux);
  g_state.distCm = dist;
  g_state.atDesk = atDesk;
  portEXIT_CRITICAL(&g_mux);

  if (atDesk != s.atDesk) {
    Serial.printf("[US] %d cm → %s\n", dist, atDesk ? "PERSON at desk" : "empty");
    requestShadowNow();               // แดชบอร์ดเห็นทันที ไม่ต้องรอ 5 วิ
  }
  triggerUltrasonic();
}

// ════════════════════ 4. LDR ════════════════════
static void updateLdr() {
  static bool wasDark = false;
  int raw = analogRead(PIN_LDR);
  portENTER_CRITICAL(&g_mux); g_state.ldrRaw = raw; portEXIT_CRITICAL(&g_mux);

  bool dark = raw <= LDR_DARK_THRESHOLD;
  if (dark != wasDark) {
    wasDark = dark;
    Serial.printf("[LDR] raw=%d → %s\n", raw, dark ? "DARK" : "LIGHT");
  }
}

// ════════════════════ 5. DIAL (servo) ════════════════════
static Servo    servo;
static bool     servoOn   = false;
static uint32_t servoOnAt = 0;

static void dialMoveTo(uint8_t act) {
  if (act >= ACT_COUNT) act = ACT_OTHER;
  if (!servoOn) servo.attach(PIN_SERVO);
  servo.write(DIAL_ANGLE[act]);
  servoOn = true;
  servoOnAt = millis();
  Serial.printf("[Dial] → %s (%d°)\n", ACT_NAME[act], DIAL_ANGLE[act]);
}

static void dialAutoOff(uint32_t now) {
  if (servoOn && now - servoOnAt >= SERVO_PWM_OFF_MS) {
    servo.detach();
    servoOn = false;
  }
}

// ════════════════════ 6. LED ════════════════════
static bool privateMode  = false;
static bool netpieOnline = false;

static void setRgb(bool r, bool g, bool b) {
  digitalWrite(PIN_LED_R, r); digitalWrite(PIN_LED_G, g); digitalWrite(PIN_LED_B, b);
}
static void refreshLed() {
  if (privateMode)       setRgb(1, 1, 0);   // amber
  else if (netpieOnline) setRgb(0, 1, 0);   // green
  else                   setRgb(1, 0, 0);   // red = offline
}

// ════════════════════ 7. IO TASK (core 1, real-time) ════════════════════
static void ioTask(void*) {
  TickType_t lastWake = xTaskGetTickCount();
  uint32_t   lastLdr  = 0;
  triggerUltrasonic();

  for (;;) {
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(IO_PERIOD_MS));
    uint32_t now = millis();

    updateUltrasonic();
    if (now - lastLdr >= LDR_PERIOD_MS) { lastLdr = now; updateLdr(); }

    uint8_t act;
    while (xQueueReceive(dialQueue, &act, 0) == pdTRUE) dialMoveTo(act);
    dialAutoOff(now);
  }
}

// ════════════════════ 8. NETWORK ════════════════════
static const char NETPIE_CA[] PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
...วาง ISRG Root X1 เดิมตรงนี้...
-----END CERTIFICATE-----
)EOF";

static WiFiClient       wifiClient;
static WiFiClientSecure tlsClient;
static PubSubClient     mqttLocal(wifiClient);
static PubSubClient     mqttNetpie(tlsClient);
static uint32_t         eventSeq = 0;

static bool publishShadow() {
  if (!mqttNetpie.connected()) return false;
  State s = readState();
  char buf[256];
  snprintf(buf, sizeof(buf),
    "{\"data\":{\"activity\":\"%s\",\"group\":\"%s\",\"light\":%d,\"dist_cm\":%d,\"desk\":%d}}",
    ACT_NAME[s.activity], GROUP_NAME[s.activity], s.ldrRaw, s.distCm, s.atDesk ? 1 : 0);
  return mqttNetpie.publish(NETPIE_SHADOW, buf);
}

static void publishEvent(uint8_t act) {
  if (!mqttNetpie.connected()) return;
  time_t now = time(nullptr);
  char iso[30];
  strftime(iso, sizeof(iso), "%Y-%m-%dT%H:%M:%S+07:00", localtime(&now));

  char buf[384];
  snprintf(buf, sizeof(buf),
    "{\"node_id\":\"gw1\",\"seq\":%lu,\"activity\":\"%s\",\"group\":\"%s\","
    "\"start\":%ld,\"end\":%ld,\"ts\":%ld,\"start_iso\":\"%s\",\"end_iso\":\"%s\"}",
    (unsigned long)++eventSeq, ACT_NAME[act], GROUP_NAME[act],
    (long)now, (long)now, (long)now, iso, iso);   // TODO rules: start/end จริง
  bool ok = mqttNetpie.publish(NETPIE_EVENT, buf);
  Serial.printf("[NETPIE] event %s: %s\n", ACT_NAME[act], ok ? "OK" : "FAIL");
}

// จุดเดียวที่เปลี่ยน activity: อัปเดต state → ขยับเข็ม → ส่งขึ้น cloud
static void setActivity(uint8_t act) {
  State s = readState();
  if (act == s.activity) return;
  portENTER_CRITICAL(&g_mux); g_state.activity = act; portEXIT_CRITICAL(&g_mux);
  xQueueSend(dialQueue, &act, 0);
  publishEvent(act);
  publishShadow();
}

// ── Handlers ของแต่ละ topic ──
static void onBed1(JsonDocument& doc) {
  int onBed = doc["on_bed"] | 0, vib = doc["vib"] | 0, btn = doc["btn"] | 0;
  Serial.printf("[bed1] on_bed=%d vib=%d btn=%d\n", onBed, vib, btn);
  setActivity(onBed ? ACT_SLEEP : ACT_OTHER);   // Phase 1 ชั่วคราว จนกว่า rules.* จะมา
}

static void onCam1(JsonDocument& doc) {
  Serial.print("[cam1] ");
  for (JsonObject l : doc["labels"].as<JsonArray>())
    Serial.printf("%s(%.2f) ", l["c"].as<const char*>(), l["p"].as<float>());
  Serial.println();
}

static void onPc1(JsonDocument& doc) {
  Serial.printf("[pc1] seq=%lu category=%s\n",
                (unsigned long)(doc["seq"] | 0), doc["category"] | "");
}

static void onCmd(JsonDocument& doc) {
  if (strcmp(doc["cmd"] | "", "private") != 0) return;
  privateMode = doc["on"] | false;
  Serial.printf("[CMD] private %s\n", privateMode ? "ON" : "OFF");
  refreshLed();
}

struct Route { const char* topic; void (*handle)(JsonDocument&); };
static const Route ROUTES[] = {
  {TOPIC_BED1, onBed1}, {TOPIC_CAM1, onCam1}, {TOPIC_PC1, onPc1}, {TOPIC_CMD, onCmd},
};

static void onMqttMessage(char* topic, byte* payload, unsigned int len) {
  JsonDocument doc;
  if (deserializeJson(doc, payload, len)) {
    Serial.printf("[MQTT] bad JSON on %s\n", topic);
    return;
  }
  for (const Route& r : ROUTES)
    if (strcmp(topic, r.topic) == 0) { r.handle(doc); return; }
}

// ── Connections (ไม่บล็อก loop นาน ลองใหม่ตามรอบ) ──
static void ensureConnections(uint32_t now) {
  static uint32_t lastWifi = 0, lastLocal = 0, lastNetpie = 0;

  if (WiFi.status() != WL_CONNECTED) {
    if (netpieOnline) { netpieOnline = false; refreshLed(); }
    if (now - lastWifi >= RETRY_WIFI_MS) {
      lastWifi = now;
      Serial.println("[WiFi] reconnecting...");
      WiFi.reconnect();
    }
    return;
  }

  if (!mqttLocal.connected() && now - lastLocal >= RETRY_LOCAL_MS) {
    lastLocal = now;
    if (mqttLocal.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD)) {
      for (const Route& r : ROUTES) mqttLocal.subscribe(r.topic, 1);
      Serial.println("[MQTT-Local] connected + subscribed");
    } else {
      Serial.printf("[MQTT-Local] fail rc=%d\n", mqttLocal.state());
    }
  }

  bool online = mqttNetpie.connected();
  if (!online && now - lastNetpie >= RETRY_NETPIE_MS) {
    lastNetpie = now;
    online = mqttNetpie.connect(NETPIE_CLIENT_ID, NETPIE_TOKEN, NETPIE_SECRET);
    Serial.printf("[NETPIE] connect %s (rc=%d)\n", online ? "OK" : "FAIL", mqttNetpie.state());
    if (online) { publishShadow(); publishEvent(readState().activity); }
  }
  if (online != netpieOnline) { netpieOnline = online; refreshLed(); }
}

// ════════════════════ 9. NET TASK (core 0) ════════════════════
static void netTask(void*) {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  configTime(7 * 3600, 0, "pool.ntp.org", "time.nist.gov");   // sync เบื้องหลัง ไม่รอ

#if NETPIE_VERIFY_TLS
  tlsClient.setCACert(NETPIE_CA);
#else
  tlsClient.setInsecure();
#endif
  mqttLocal.setServer(MQTT_HOST, MQTT_PORT);
  mqttLocal.setCallback(onMqttMessage);
  mqttLocal.setBufferSize(1024);
  mqttNetpie.setServer(NETPIE_HOST, NETPIE_PORT);
  mqttNetpie.setBufferSize(1536);

  uint32_t lastShadow = 0;
  for (;;) {
    uint32_t now = millis();
    ensureConnections(now);
    mqttLocal.loop();
    mqttNetpie.loop();

    uint32_t bits = 0;
    xTaskNotifyWait(0, UINT32_MAX, &bits, pdMS_TO_TICKS(10));
    if ((bits & NOTIFY_SHADOW) || now - lastShadow >= SHADOW_PERIOD_MS) {
      if (publishShadow()) lastShadow = now;
    }
  }
}

// ════════════════════ 10. SETUP ════════════════════
void setup() {
  Serial.begin(115200);
  Serial.println("\n[gw1] DayDial Gateway starting...");

  pinMode(PIN_LDR, INPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_BTN_PRIV, INPUT_PULLUP);   // TODO Pornpipat: ISR ปุ่ม privacy
  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_LED_B, OUTPUT);
  refreshLed();

  dialQueue = xQueueCreate(4, sizeof(uint8_t));
  attachInterrupt(digitalPinToInterrupt(PIN_ECHO), onEchoEdge, CHANGE);

  uint8_t bootAct = ACT_OTHER;
  xQueueSend(dialQueue, &bootAct, 0);    // เข็มชี้ "other" ตอนบูต

  xTaskCreatePinnedToCore(netTask, "net", 10240, nullptr, 1, &netTaskHandle, 0);
  xTaskCreatePinnedToCore(ioTask,  "io",  4096,  nullptr, 3, nullptr,        1);
}

void loop() { vTaskDelete(nullptr); }   // งานทั้งหมดอยู่ใน task แล้ว