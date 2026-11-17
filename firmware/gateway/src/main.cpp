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

// ─── NETPIE CA Certificate ──────────────────────────────────
// ดาวน์โหลด CA จาก: https://docs.netpie.io/en/connect/mqtt.html
// (ISRG Root X1 / Let's Encrypt R3)
// วางไว้ที่นี่แบบ raw string
static const char NETPIE_CA[] PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoBggIBAK3oJHP0FDfzm54rVygc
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
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwB
CjLjG2b15u+qW/Y7sNFjVXKXMZ28ysYlwX7W3rN4fqjKRK9Q/YXsEVj5BgJVaRU
H3OIAIWBW4IFKXKQY1mOnfMHTNRlVMVnhttE+/jMKTfgTN3HcqxvYjHUXm7qnHqb
oPf+amSHf1D04DXX1DfFJQMmjACfBRBJAMz1OMH6Cx6NnlD8f9ufJZHNTCjpNMDi
kSXoiYQ/Z/iDJPBx3MlVNHRcb8DKr/WxdG9fVmB+8JV6bRk7Q28ZJ8M73mTEQpT
WvhfGVYd2bGBBJrJnb5P1P1LoXGvdTi+Jce25hx8yHbkTt/RQ2Y=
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
int   lastLdrRaw        = 0;       // KY-018 photo resistor (0-4095)
int   lastDistCm        = 999;     // Ultrasonic distance
uint32_t seq            = 0;       // sequence counter สำหรับ event

// ─── Forward declarations ────────────────────────────────────
void connectWiFi();
void connectMqttLocal();
void connectNetpie();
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
  while (time(nullptr) < 1700000000UL && millis() - ntpStart < 15000) {
    Serial.print(".");
    delay(500);
  }
  if (time(nullptr) >= 1700000000UL) {
    Serial.println(" OK");
  } else {
    Serial.println(" Timeout (fallback to millis)");
  }

  // MQTT Local (Laptop broker)
  mqttLocal.setServer(MQTT_HOST, MQTT_PORT);
  mqttLocal.setCallback(onMqttMessage);
  mqttLocal.setBufferSize(1024);
  connectMqttLocal();

  // NETPIE TLS
  wifiSecure.setCACert(NETPIE_CA);
  mqttNetpie.setServer(NETPIE_HOST, NETPIE_PORT);
  mqttNetpie.setBufferSize(512);
  connectNetpie();

  // RGB LED: เขียว = ออนไลน์ กล้องเปิด
  digitalWrite(PIN_LED_R, LOW);
  digitalWrite(PIN_LED_G, HIGH);
  digitalWrite(PIN_LED_B, LOW);

  Serial.println("[gw1] Setup complete!");
}

// ─── Loop ────────────────────────────────────────────────────
void loop() {
  unsigned long now = millis();

  // ── Reconnect ──
  if (!mqttLocal.connected())   connectMqttLocal();
  if (!mqttNetpie.connected())  connectNetpie();
  mqttLocal.loop();
  mqttNetpie.loop();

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
  // Activity act = decider.update(now, {lastDistCm, lastTemp, lastHum, ...});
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

  // bed1 → แค่ log ดูก่อน (Phase 1 test)
  if (strcmp(topic, TOPIC_BED1) == 0) {
    int onBed  = doc["on_bed"]  | 0;
    int vib    = doc["vib"]     | 0;
    int light  = doc["light"]   | 0;
    Serial.printf("[bed1] on_bed=%d vib=%d light=%d\n", onBed, vib, light);

    // TODO Phase 2: ส่ง input ให้ rules และขยับ servo
    // ตอนนี้ทดสอบง่ายๆ: ถ้า on_bed=1 → ชี้ SLEEP
    int act = onBed ? SLEEP : OTHER;
    if (act != currentActivity) {
      currentActivity = act;
      moveServo(act);
      // ส่ง test event ไป NETPIE (Phase 1 goal)
      const char* actName  = (act == SLEEP) ? "sleeping" : "other";
      const char* grpName  = (act == SLEEP) ? "sleep" : "other";
      publishNetpieEvent(actName, grpName);
      publishNetpieShadow();
    }
  }

  // cam1 labels
  else if (strcmp(topic, TOPIC_CAM1) == 0) {
    Serial.print("[cam1] labels: ");
    for (JsonObject label : doc["labels"].as<JsonArray>()) {
      Serial.printf("%s(%.2f) ", label["c"].as<const char*>(), (float)label["p"]);
    }
    Serial.println();
    // TODO Phase 3: ส่ง labels ให้ rules
  }

  // Telegram command
  else if (strcmp(topic, TOPIC_CMD) == 0) {
    const char* cmd = doc["cmd"] | "";
    if (strcmp(cmd, "private") == 0) {
      bool on = doc["on"] | false;
      Serial.printf("[CMD] Private mode: %s\n", on ? "ON" : "OFF");
      // TODO: ตั้ง flag private mode + เปลี่ยนสี LED เป็นส้ม
      if (on) {
        digitalWrite(PIN_LED_R, HIGH);
        digitalWrite(PIN_LED_G, HIGH);  // R+G = amber
        digitalWrite(PIN_LED_B, LOW);
      } else {
        digitalWrite(PIN_LED_R, LOW);
        digitalWrite(PIN_LED_G, HIGH);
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

  char buf[256];
  time_t now = time(nullptr);
  struct tm* t = localtime(&now);
  char iso[30];
  strftime(iso, sizeof(iso), "%Y-%m-%dT%H:%M:%S+07:00", t);

  seq++;
  snprintf(buf, sizeof(buf),
    "{\"node_id\":\"gw1\",\"seq\":%lu,\"activity\":\"%s\",\"group\":\"%s\","
    "\"start\":\"%s\",\"end\":\"%s\"}",
    (unsigned long)seq, activity, group, iso, iso);

  bool ok = mqttNetpie.publish(NETPIE_EVENT, buf, false);
  Serial.printf("[NETPIE] event publish %s: %s\n", NETPIE_EVENT, ok ? "OK" : "FAIL");
}

void publishNetpieShadow() {
  if (!mqttNetpie.connected()) return;

  const char* actNames[] = {"sleeping","studying","entertainment","eating","outside","other"};
  const char* grpNames[] = {"sleep","study","entertainment","eating","outside","other"};

  char buf[256];
  snprintf(buf, sizeof(buf),
    "{\"data\":{\"activity\":\"%s\",\"group\":\"%s\",\"ldr\":%d,\"dist_cm\":%d}}",
    actNames[currentActivity], grpNames[currentActivity],
    lastLdrRaw, lastDistCm);

  bool ok = mqttNetpie.publish(NETPIE_SHADOW, buf, false);
  Serial.printf("[NETPIE] shadow publish: %s\n", ok ? "OK" : "FAIL");
}

// ─── Connection helpers ───────────────────────────────────────
void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.printf("[WiFi] Connecting to %s", WIFI_SSID);
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  Serial.printf("\n[WiFi] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
}

void connectMqttLocal() {
  while (!mqttLocal.connected()) {
    Serial.print("[MQTT-Local] Connecting...");
    if (mqttLocal.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASS)) {
      Serial.println(" OK");
      mqttLocal.subscribe(TOPIC_BED1);
      mqttLocal.subscribe(TOPIC_CAM1);
      mqttLocal.subscribe(TOPIC_CMD);
      Serial.println("[MQTT-Local] Subscribed to bed1, cam1, cmd");
    } else {
      Serial.printf(" FAIL rc=%d retry in 3s\n", mqttLocal.state());
      delay(3000);
    }
  }
}

void connectNetpie() {
  while (!mqttNetpie.connected()) {
    Serial.print("[NETPIE] Connecting TLS...");
    if (mqttNetpie.connect(NETPIE_CLIENT_ID, NETPIE_TOKEN, NETPIE_SECRET)) {
      Serial.println(" OK");
    } else {
      Serial.printf(" FAIL rc=%d retry in 5s\n", mqttNetpie.state());
      delay(5000);
    }
  }
}
