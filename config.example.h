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
#define NETPIE_CLIENT_ID ""
#define NETPIE_TOKEN     ""
#define NETPIE_SECRET    ""

// ---- OTA (bed1, gw1) ----
#define OTA_PASSWORD     ""
