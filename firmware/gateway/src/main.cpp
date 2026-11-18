// ============================================================
//  firmware/gateway/src/main.cpp
//  gw1 — DayDial Gateway (Phonlaphat Na Pompech)
//  Phase 1: Wi-Fi + MQTT broker + NETPIE test event
//  Phase 2: Servo + KY-018 LDR + Ultrasonic
// ============================================================
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ESP32Servo.h>
#include <ArduinoJson.h>
#include <time.h>
#include "config.h"

// ─── Fallback & Defaults (ทำให้ build ผ่านได้ทันทีแม้ใช้ config.example.h) ───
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

#ifndef NETPIE_HOST
  #define NETPIE_HOST "mqtt.netpie.io"
#endif

#ifndef NETPIE_PORT
  #define NETPIE_PORT 8883
#endif

// Pins (สเปกทางการกลุ่ม jokehed: LDR GPIO 34 ADC1, US TRIG 5 ECHO 18, Servo GPIO 13)
#ifndef PIN_LDR
  #define PIN_LDR 34
#endif
#ifndef PIN_TRIG
  #define PIN_TRIG 5
#endif
#ifndef PIN_ECHO
  #define PIN_ECHO 18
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
  #define TOPIC_ALERT "daydial/gw/alert"
#endif
#ifndef NETPIE_SHADOW
  #define NETPIE_SHADOW "@shadow/data/update"
#endif
#ifndef NETPIE_EVENT
  #define NETPIE_EVENT "@msg/daydial/event"
#endif

// Timings & Thresholds
#ifndef LDR_INTERVAL_MS
  #define LDR_INTERVAL_MS 1000
#endif
#ifndef ULTRASONIC_INTERVAL_MS
  #define ULTRASONIC_INTERVAL_MS 1000
#endif
#ifndef SERVO_PWM_OFF_MS
  #define SERVO_PWM_OFF_MS 1000
#endif
#ifndef DESK_THRESHOLD_CM
  #define DESK_THRESHOLD_CM 80
#endif
#ifndef LDR_DARK_THRESHOLD
  #define LDR_DARK_THRESHOLD 1500
#endif

// Servo Angles: sleep=15° | study=45° | entertainment=75° | eating=105° | outside=135° | other=165°
#ifndef SERVO_ANGLES_DEFINED
  #define SERVO_ANGLES_DEFINED
  const int SERVO_ANGLES[] = {15, 45, 75, 105, 135, 165};
  enum Activity { SLEEP = 0, STUDY, ENTERTAINMENT, EATING, OUTSIDE, OTHER };
#endif

// ─── NETPIE CA Certificate ──────────────────────────────────
// Official ISRG Root X1 (Let's Encrypt Root CA) for NETPIE TLS
static const char NETPIE_CA[] PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
)EOF";

// ─── Globals ─────────────────────────────────────────────────
WiFiClient        wifiClient;
WiFiClientSecure  wifiSecure;
PubSubClient      mqttLocal(wifiClient);    // ← broker บน Laptop
PubSubClient      mqttNetpie(wifiSecure);   // ← NETPIE TLS
Servo             myServo;

// State
int   currentActivity   = OTHER;   // เริ่มต้นที่ "other" (165°)
bool  servoPwmActive    = false;
unsigned long servoOnAt = 0;
unsigned long lastLDR   = 0;
unsigned long lastUS    = 0;
unsigned long lastLocalMqttRetry = 0;
unsigned long lastNetpieRetry    = 0;
int   lastLdrRaw        = 0;       // KY-018 photo resistor (0-4095)
int   lastDistCm        = 999;     // Ultrasonic distance (cm)
uint32_t seq            = 0;       // sequence counter สำหรับ event

// ─── Forward declarations ────────────────────────────────────
void connectWiFi();
void checkMqttConnections();
void onMqttMessage(char* topic, byte* payload, unsigned int length);
void moveServo(int activity);
void readLDR();
void readUltrasonic();
void publishNetpieEvent(const char* activity, const char* group);
void publishNetpieShadow();
long getUnixTime();

// ─── Setup ───────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  Serial.println("\n[gw1] DayDial Gateway starting...");

  // Pins
  pinMode(PIN_LDR, INPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_BTN_PRIV, INPUT_PULLUP);
  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_LED_B, OUTPUT);

  // RGB LED: แดง = offline
  digitalWrite(PIN_LED_R, HIGH);
  digitalWrite(PIN_LED_G, LOW);
  digitalWrite(PIN_LED_B, LOW);

  // Servo
  myServo.attach(PIN_SERVO);
  moveServo(OTHER);   // ชี้ "other" (165°) ตอน boot
  Serial.println("[Servo] Boot → OTHER (165°)");

  // Wi-Fi
  connectWiFi();

  // NTP (ต้องการ time สำหรับ timestamp)
  configTime(7 * 3600, 0, "pool.ntp.org", "time.nist.gov");
  Serial.print("[NTP] Syncing");
  unsigned long ntpStart = millis();
  while (time(nullptr) < 1700000000UL && millis() - ntpStart < 5000) {
    Serial.print(".");
    delay(500);
  }
  if (time(nullptr) >= 1700000000UL) {
    Serial.println(" OK");
  } else {
    Serial.println(" Timeout (fallback)");
  }

  // MQTT Local (Laptop broker) — ตั้ง buffer ใหญ่พอรับ labels/cmd
  mqttLocal.setServer(MQTT_HOST, MQTT_PORT);
  mqttLocal.setCallback(onMqttMessage);
  mqttLocal.setBufferSize(1024);

  // NETPIE TLS — ขยาย buffer เป็น 1536 ไบต์ ป้องกัน Shadow buffer overflow (530+ ไบต์)
  wifiSecure.setCACert(NETPIE_CA);
  mqttNetpie.setServer(NETPIE_HOST, NETPIE_PORT);
  mqttNetpie.setBufferSize(1536);

  // ตรวจสอบการเชื่อมต่อครั้งแรก (Non-blocking)
  checkMqttConnections();

  Serial.println("[gw1] Setup complete!");
}

// ─── Loop ────────────────────────────────────────────────────
void loop() {
  unsigned long now = millis();

  // ── Non-blocking MQTT Reconnect (ถ้าโน้ตบุ๊กดับ gw1 ต้องไม่ค้าง เซ็นเซอร์และเข็มต้องทำงานต่อได้) ──
  checkMqttConnections();
  if (mqttLocal.connected())   mqttLocal.loop();
  if (mqttNetpie.connected())  mqttNetpie.loop();

  // ── Servo PWM auto-off (M7 safety) ──
  if (servoPwmActive && now - servoOnAt >= SERVO_PWM_OFF_MS) {
    myServo.detach();
    servoPwmActive = false;
    Serial.println("[Servo] PWM off (M7 timeout)");
  }

  // ── KY-018 LDR ทุก 1 วิ ──
  if (now - lastLDR >= LDR_INTERVAL_MS) {
    lastLDR = now;
    readLDR();
  }

  // ── Ultrasonic ทุก 1 วิ ──
  if (now - lastUS >= ULTRASONIC_INTERVAL_MS) {
    lastUS = now;
    readUltrasonic();
  }

  // ── TODO Phase 2: เรียก rules (Pornpipat) ──
  // Activity act = decider.update(now, {lastDistCm, lastLdrRaw, ...});
  // if (act != currentActivity) { moveServo(act); ... }

  delay(10);
}

// ─── MQTT Callback ───────────────────────────────────────────
void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  Serial.printf("[MQTT] Received: %s\n", topic);

  JsonDocument doc;
  if (deserializeJson(doc, payload, length)) {
    Serial.println("[MQTT] JSON parse error");
    return;
  }

  // bed1: vibration + on_bed + btn (ไม่มี LDR แล้วตาม spec v1.4 เพราะ LDR อยู่บน gw1)
  if (strcmp(topic, TOPIC_BED1) == 0) {
    int onBed = doc["on_bed"] | 0;
    int vib   = doc["vib"]    | 0;
    int btn   = doc["btn"]    | 0;
    Serial.printf("[bed1] on_bed=%d vib=%d btn=%d\n", onBed, vib, btn);

    // ทดสอบ Phase 1: ถ้า on_bed=1 → ชี้ SLEEP
    int act = onBed ? SLEEP : OTHER;
    if (act != currentActivity) {
      currentActivity = act;
      moveServo(act);
      const char* actName  = (act == SLEEP) ? "sleeping" : "other";
      const char* grpName  = (act == SLEEP) ? "sleep" : "other";
      publishNetpieEvent(actName, grpName);
      publishNetpieShadow();
    }
  }

  // cam1: labels จาก YOLO bridge บนโน้ตบุ๊ก
  else if (strcmp(topic, TOPIC_CAM1) == 0) {
    Serial.print("[cam1] labels: ");
    for (JsonObject label : doc["labels"].as<JsonArray>()) {
      Serial.printf("%s(%.2f) ", label["c"].as<const char*>(), (float)label["p"]);
    }
    Serial.println();
  }

  // pc1: category ของแอปบนคอมพิวเตอร์ (study/work/entertainment)
  else if (strcmp(topic, TOPIC_PC1) == 0) {
    const char* category = doc["category"] | "";
    uint32_t pcSeq = doc["seq"] | 0;
    Serial.printf("[pc1] seq=%lu category=%s\n", (unsigned long)pcSeq, category);
  }

  // Telegram command (เช่น /private)
  else if (strcmp(topic, TOPIC_CMD) == 0) {
    const char* cmd = doc["cmd"] | "";
    if (strcmp(cmd, "private") == 0) {
      bool on = doc["on"] | false;
      Serial.printf("[CMD] Private mode: %s\n", on ? "ON" : "OFF");
      if (on) {
        digitalWrite(PIN_LED_R, HIGH);
        digitalWrite(PIN_LED_G, HIGH);  // Amber = Private mode
        digitalWrite(PIN_LED_B, LOW);
      } else {
        digitalWrite(PIN_LED_R, LOW);
        digitalWrite(PIN_LED_G, HIGH);  // Green = Normal
        digitalWrite(PIN_LED_B, LOW);
      }
    }
  }
}

// ─── Servo ───────────────────────────────────────────────────
void moveServo(int activity) {
  if (activity < 0 || activity > 5) activity = OTHER;
  int angle = SERVO_ANGLES[activity];
  Serial.printf("[Servo] → %d° (activity=%d)\n", angle, activity);

  if (!servoPwmActive) myServo.attach(PIN_SERVO);
  myServo.write(angle);
  servoPwmActive = true;
  servoOnAt = millis();
}

// ─── Sensors ─────────────────────────────────────────────────
void readLDR() {
  int raw = analogRead(PIN_LDR);
  lastLdrRaw = raw;
  Serial.printf("[LDR] raw=%d (threshold=%d → %s)\n",
                raw, LDR_DARK_THRESHOLD,
                raw > LDR_DARK_THRESHOLD ? "LIGHT" : "DARK");
}

void readUltrasonic() {
  digitalWrite(PIN_TRIG, LOW);  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  long dur = pulseIn(PIN_ECHO, HIGH, 30000); // timeout 30 ms
  int cm = dur > 0 ? (int)(dur * 0.034 / 2) : 999;
  if (cm != lastDistCm) {
    lastDistCm = cm;
    Serial.printf("[Ultrasonic] dist=%d cm → %s\n", cm,
                  cm < DESK_THRESHOLD_CM ? "PERSON at desk" : "empty");
  }
}

// ─── NETPIE Publishers ───────────────────────────────────────
void publishNetpieEvent(const char* activity, const char* group) {
  if (!mqttNetpie.connected()) return;

  char buf[384];
  time_t now = time(nullptr);
  struct tm* t = localtime(&now);
  char iso[30];
  strftime(iso, sizeof(iso), "%Y-%m-%dT%H:%M:%S+07:00", t);

  seq++;
  // ส่ง timestamp ทั้งแบบ UNIX integer (ตามสเปก v1.4) และ ISO string เผื่อ dashboard
  snprintf(buf, sizeof(buf),
    "{\"node_id\":\"gw1\",\"seq\":%lu,\"activity\":\"%s\",\"group\":\"%s\","
    "\"start\":%ld,\"end\":%ld,\"ts\":%ld,\"start_iso\":\"%s\",\"end_iso\":\"%s\"}",
    (unsigned long)seq, activity, group, (long)now, (long)now, (long)now, iso, iso);

  bool ok = mqttNetpie.publish(NETPIE_EVENT, buf, false);
  Serial.printf("[NETPIE] event publish %s: %s\n", NETPIE_EVENT, ok ? "OK" : "FAIL");
}

void publishNetpieShadow() {
  if (!mqttNetpie.connected()) return;

  const char* actNames[] = {"sleeping","studying","entertainment","eating","outside","other"};
  const char* grpNames[] = {"sleep","study","entertainment","eating","outside","other"};

  int isDesk = (lastDistCm < DESK_THRESHOLD_CM) ? 1 : 0;
  char buf[512];
  // ใช้คีย์ "light" (ตามสเปกแดชบอร์ด Narawin) แทน "ldr" และส่ง desk พร้อม dist_cm
  snprintf(buf, sizeof(buf),
    "{\"data\":{\"activity\":\"%s\",\"group\":\"%s\",\"light\":%d,\"dist_cm\":%d,\"desk\":%d}}",
    actNames[currentActivity], grpNames[currentActivity],
    lastLdrRaw, lastDistCm, isDesk);

  bool ok = mqttNetpie.publish(NETPIE_SHADOW, buf, false);
  Serial.printf("[NETPIE] shadow publish: %s\n", ok ? "OK" : "FAIL");
}

// ─── Connection helpers (Non-blocking) ────────────────────────
void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.printf("[WiFi] Connecting to %s", WIFI_SSID);
  unsigned long startT = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startT < 10000) {
    Serial.print(".");
    delay(500);
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n[WiFi] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("\n[WiFi] Initial connect timeout (will retry in background)");
  }
}

void checkMqttConnections() {
  unsigned long now = millis();

  // 1. Local MQTT Reconnect (Non-blocking: ลองทุก 5 วินาที ถ้าโน้ตบุ๊กดับจะไม่บล็อก loop)
  if (!mqttLocal.connected()) {
    if (now - lastLocalMqttRetry >= 5000) {
      lastLocalMqttRetry = now;
      Serial.print("[MQTT-Local] Connecting...");
      if (mqttLocal.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD)) {
        Serial.println(" OK");
        mqttLocal.subscribe(TOPIC_BED1);
        mqttLocal.subscribe(TOPIC_CAM1);
        mqttLocal.subscribe(TOPIC_PC1);
        mqttLocal.subscribe(TOPIC_CMD);
        Serial.println("[MQTT-Local] Subscribed: bed1, cam1, pc1, cmd");
      } else {
        Serial.printf(" FAIL rc=%d (will retry in 5s, loop continues)\n", mqttLocal.state());
      }
    }
  }

  // 2. NETPIE TLS Reconnect (Non-blocking: ลองทุก 8 วินาที)
  if (!mqttNetpie.connected()) {
    if (now - lastNetpieRetry >= 8000) {
      lastNetpieRetry = now;
      Serial.print("[NETPIE] Connecting TLS...");
      if (mqttNetpie.connect(NETPIE_CLIENT_ID, NETPIE_TOKEN, NETPIE_SECRET)) {
        Serial.println(" OK");
        digitalWrite(PIN_LED_R, LOW);
        digitalWrite(PIN_LED_G, HIGH);
      } else {
        Serial.printf(" FAIL rc=%d (will retry in 8s)\n", mqttNetpie.state());
      }
    }
  }
}
