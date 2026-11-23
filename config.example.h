// config.example.h — template for secrets on the ESP32 boards (bed1, cam1, gw1).
// Copy this file to config.h in your PlatformIO src/ folder and fill in the real values.
// config.h is in .gitignore. NEVER push config.h.

#pragma once

// ---- Wi-Fi (room Wi-Fi or the demo hotspot) ----
#define WIFI_SSID        ""
#define WIFI_PASSWORD    ""

// ---- Laptop MQTT broker (Mosquitto) — ask Phonlaphat ----
#define MQTT_HOST        "192.168.1.100"   // laptop fixed IP
#define MQTT_PORT        1883
#define MQTT_USER        ""
#define MQTT_PASSWORD    ""

// ---- Board identity (one per board) ----
#define NODE_ID          "bed1"            // bed1 | cam1 | gw1

// ---- NETPIE2020 (gw1 only) — ask Phonlaphat ----
#define NETPIE_HOST      "mqtt.netpie.io"
#define NETPIE_PORT      8883             // TLS port (or 1884 alternative)
#define NETPIE_CLIENT_ID ""
#define NETPIE_TOKEN     ""
#define NETPIE_SECRET    ""

// ---- gw1 Pins & Configuration (Phonlaphat) ----
#define PIN_LDR          34               // MH-Sensor-Series light module (ADC1, AO -> GPIO 34)
#define PIN_TRIG         5                // Ultrasonic TRIG
#define PIN_ECHO         18               // Ultrasonic ECHO (via 1k/2k divider)
#define PIN_SERVO        13               // SG90 servo signal (LEDC PWM)
#define PIN_BTN_PRIV     25               // Privacy button (INPUT_PULLUP)
#define PIN_LED_R        26               // RGB LED Red
#define PIN_LED_G        27               // RGB LED Green
#define PIN_LED_B        14               // RGB LED Blue

// ---- MQTT Topics ----
#define TOPIC_BED1       "daydial/node/bed1"
#define TOPIC_CAM1       "daydial/node/cam1"
#define TOPIC_PC1        "daydial/pc/pc1"
#define TOPIC_CMD        "daydial/gw/cmd"
#define TOPIC_ALERT      "daydial/gw/alert"
#define NETPIE_SHADOW    "@shadow/data/update"
#define NETPIE_EVENT     "@msg/daydial/event"

// ---- OTA (bed1, gw1) ----
#define OTA_PASSWORD     ""
