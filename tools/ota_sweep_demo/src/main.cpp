// OTA demo firmware for gw1 (video only): the red privacy LED blinks fast.
// (First version moved the servo; the LED needs much less current, so it works on any USB power.)
// It keeps Wi-Fi + ArduinoOTA on, so the real firmware can be sent back over Wi-Fi:
//   python tools\ota_gw1.py <gw1-ip>
#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
#include "config.h"   // real gw1 config (gitignored): WIFI_SSID, WIFI_PASSWORD, OTA_PASSWORD, PIN_LED_R

static const uint32_t BLINK_MS = 100;   // 5 blinks each second

static bool ledOn = false;
static uint32_t lastBlink = 0;
static bool otaStarted = false;
static bool updating = false;

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n[BLINK DEMO] gw1 OTA demo firmware, build " __DATE__ " " __TIME__);

  pinMode(PIN_LED_R, OUTPUT);
  digitalWrite(PIN_LED_R, LOW);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void loop() {
  // Start OTA when Wi-Fi is up (the blink does not wait for Wi-Fi)
  if (!otaStarted && WiFi.status() == WL_CONNECTED) {
    ArduinoOTA.setHostname("daydial-gw1");
    if (OTA_PASSWORD[0] != '\0') ArduinoOTA.setPassword(OTA_PASSWORD);
    ArduinoOTA.onStart([]() {
      updating = true;
      digitalWrite(PIN_LED_R, HIGH);   // LED stays on during the update
      Serial.println("[OTA] Start updating firmware...");
    });
    ArduinoOTA.onEnd([]() { Serial.println("\n[OTA] Done, rebooting..."); });
    ArduinoOTA.onError([](ota_error_t err) {
      Serial.printf("[OTA] Error %u\n", err);
      updating = false;
    });
    ArduinoOTA.begin();
    otaStarted = true;
    Serial.print("[WiFi] IP=");
    Serial.println(WiFi.localIP());
    Serial.println("[OTA] Ready (hostname: daydial-gw1) BLINK DEMO build " __DATE__ " " __TIME__);
  }
  if (otaStarted) ArduinoOTA.handle();

  if (!updating && millis() - lastBlink >= BLINK_MS) {
    lastBlink = millis();
    ledOn = !ledOn;
    digitalWrite(PIN_LED_R, ledOn ? HIGH : LOW);
  }
}
