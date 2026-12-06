#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include "esp_camera.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "config.h"

// ค่าเริ่มต้น ถ้า config.h (ไฟล์เก่า) ไม่มีค่าพวกนี้
#ifndef USE_FIXED_IP
  #define USE_FIXED_IP 0
#endif
#ifndef CAM_IP
  #define CAM_IP   192,168,1,50
  #define CAM_GW   192,168,1,1
  #define CAM_MASK 255,255,255,0
#endif
#ifndef AP_SSID
  #define AP_SSID "cam1-test"
#endif
#ifndef AP_PASS
  #define AP_PASS "12345678"
#endif
#ifndef FORCE_AP
  #define FORCE_AP 0
#endif
// Picture direction (set 1 in config.h when cam1 is mounted upside down: VFLIP 1 + HMIRROR 1 = 180 deg)
#ifndef CAM_VFLIP
  #define CAM_VFLIP 0
#endif
#ifndef CAM_HMIRROR
  #define CAM_HMIRROR 0
#endif
// Robustness: in fallback AP mode (Wi-Fi lost / hotspot off), restart and try WIFI_SSID again after this time,
// but only while nobody is connected to the AP (so setup through "cam1-test" still works)
#ifndef AP_RETRY_MS
  #define AP_RETRY_MS 60000
#endif

// cam1: ESP32-CAM ถ่ายอย่างเดียว ให้ laptop/yolo_bridge.py ดึงรูปทุก5วิ
//   port 80: /capture = jpeg 1 รูป   /status = json   / = หน้าดูภาพ
//   port 81: /stream = ภาพสด (แยก task ของตัวเอง -> เปิดภาพสดค้างไว้ /capture ก็ยังใช้ได้)
// ดัดแปลงจากตัวอย่าง CameraWebServer ของ Espressif (arduino-esp32) - อ้างในreport
// wifi: ต่อ WIFI_SSID (dhcp) ไม่ติด20วิ -> เปิด AP "cam1-test" ที่ 192.168.4.1 แทน  รูปส่งแค่ในวงนี้ ไม่ออกเน็ต
//       AP แล้วไม่มีใครต่อ AP_RETRY_MS (60 วิ) -> รีสตาร์ตลอง WIFI_SSID ใหม่ (hotspot หลุดแล้วกลับมา = ต่อเองได้)
WebServer server(80);
WebServer ss(81);  // ภาพสด
uint32_t n=0;
bool ap=false;
uint32_t apSince=0;

bool cam_init() {
  camera_config_t c={};
  c.ledc_channel=LEDC_CHANNEL_0;
  c.ledc_timer=LEDC_TIMER_0;
  // ขา AI-Thinker
  c.pin_pwdn=32;c.pin_reset=-1;c.pin_xclk=0;
  c.pin_sccb_sda=26;c.pin_sccb_scl=27;
  c.pin_d7=35;c.pin_d6=34;c.pin_d5=39;c.pin_d4=36;
  c.pin_d3=21;c.pin_d2=19;c.pin_d1=18;c.pin_d0=5;
  c.pin_vsync=25;c.pin_href=23;c.pin_pclk=22;
  c.xclk_freq_hz=10000000;  // 10MHz ลด FB-OVF (เราใช้แค่รูปทุก5วิ)
  c.pixel_format=PIXFORMAT_JPEG;
  c.frame_size=FRAMESIZE_VGA;  // 640x480
  c.jpeg_quality=12;
  if (psramFound()) {
    c.fb_count=2;
    c.fb_location=CAMERA_FB_IN_PSRAM;
    c.grab_mode=CAMERA_GRAB_LATEST;  // เอารูปล่าสุด
  } else {
    // ไม่มี psram (ลืมเปิด Tools > PSRAM) -> ลดขนาดกันพัง
    c.frame_size=FRAMESIZE_VGA;
    c.fb_count=1;
    c.fb_location=CAMERA_FB_IN_DRAM;
    c.grab_mode=CAMERA_GRAB_WHEN_EMPTY;
    Serial.println("no PSRAM -> Tools > PSRAM: Enabled");
  }
  if (esp_camera_init(&c)!=ESP_OK) return false;
  sensor_t *s=esp_camera_sensor_get();  // OV2640 flips the picture itself (stream, /capture, YOLO all get it)
  if (s) { s->set_vflip(s, CAM_VFLIP); s->set_hmirror(s, CAM_HMIRROR); }
  return true;
}

void capture() {
  camera_fb_t *fb=esp_camera_fb_get();
  if (!fb) {server.send(503,"text/plain","no frame");return;}
  server.sendHeader("Cache-Control","no-store");
  server.sendHeader("Access-Control-Allow-Origin","*");
  server.send_P(200,"image/jpeg",(const char*)fb->buf,fb->len);
  esp_camera_fb_return(fb);
  n++;
}

void stream() {
  // mjpeg ภาพสด จนกว่าจะปิดหน้าเว็บ  อยู่บน port 81 คนละ task กับ /capture
  WiFiClient cl=ss.client();
  cl.print("HTTP/1.1 200 OK\r\nContent-Type: multipart/x-mixed-replace; boundary=f\r\nCache-Control: no-store\r\n\r\n");
  while (cl.connected()) {
    camera_fb_t *fb=esp_camera_fb_get();
    if (!fb) {delay(50);continue;}
    cl.printf("--f\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",fb->len);
    cl.write(fb->buf,fb->len);
    cl.print("\r\n");
    esp_camera_fb_return(fb);
    n++;
    delay(80);  // ~10 fps
  }
}

void status() {
  String ip=ap?WiFi.softAPIP().toString():WiFi.localIP().toString();
  server.send(200,"application/json",String("{\"node_id\":\"cam1\",\"mode\":\"")+(ap?"ap":"sta")+"\",\"ip\":\""+ip+
    "\",\"frames\":"+n+",\"rssi\":"+(ap?0:WiFi.RSSI())+",\"uptime_s\":"+millis()/1000+",\"psram\":"+(psramFound()?1:0)+"}");
}

void home() {
  server.send(200,"text/html","<html><body style='background:#111;color:#eee;font-family:sans-serif'>"
    "<h3>cam1</h3><img id='v' style='max-width:100%'><script>v.src='http://'+location.hostname+':81/stream'</script><p><a style='color:#6af' href='/capture'>/capture</a> · "
    "<a style='color:#6af' href='/status'>/status</a></p></body></html>");
}

void stream_task(void*) {
  for (;;) {
    ss.handleClient();
    vTaskDelay(2);
  }
}

void start_ap() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID,AP_PASS);
  ap=true;
  apSince=millis();
  Serial.printf("\n[AP] ต่อ wifi \"%s\" รหัส %s แล้วเปิด http://%s/\n",AP_SSID,AP_PASS,WiFi.softAPIP().toString().c_str());
}

void wifi() {
  if (FORCE_AP) {start_ap();return;}
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  if (USE_FIXED_IP) {
    IPAddress ip(CAM_IP),gw(CAM_GW),mask(CAM_MASK);
    WiFi.config(ip,gw,mask,gw);
  }
  WiFi.begin(WIFI_SSID,WIFI_PASS);
  Serial.printf("connect %s ",WIFI_SSID);
  uint32_t t=millis();
  while (WiFi.status()!=WL_CONNECTED) {
    delay(300);
    Serial.print(".");
    if (millis()-t>20000) {
      Serial.println("\nwifi fail (ชื่อ/รหัสผิด หรือไม่ใช่ 2.4 GHz)");
      start_ap();
      return;
    }
  }
  ap=false;
  Serial.printf("\n[WIFI] ip %s  gateway %s  mask %s  rssi %d\n",WiFi.localIP().toString().c_str(),
    WiFi.gatewayIP().toString().c_str(),WiFi.subnetMask().toString().c_str(),WiFi.RSSI());
  Serial.printf("cam1 ready: http://%s/   (คอมต้องต่อ wifi \"%s\" ด้วย)\n",WiFi.localIP().toString().c_str(),WIFI_SSID);
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG,0);  // กันรีเซ็ตตอนwifiกระชากไฟ (ถ้ายังรีเซ็ต = ไฟไม่พอ เปลี่ยนสาย/พอร์ต)
  Serial.begin(115200);
  delay(300);
  pinMode(4,OUTPUT);
  digitalWrite(4,LOW);  // ไฟแฟลชบนบอร์ดปิด
  if (!cam_init()) {
    Serial.println("camera init fail -> เช็กสายแพกล้อง");
    delay(2000);
    ESP.restart();
  }
  wifi();
  server.on("/",home);
  server.on("/capture",capture);
  server.on("/status",status);
  server.begin();
  ss.on("/stream",stream);
  ss.begin();
  xTaskCreatePinnedToCore(stream_task,"stream",8192,NULL,1,NULL,0);  // core0 แยกจาก loop (core1)
}

void loop() {
  server.handleClient();
  // โหมด wifi หลุด -> ต่อใหม่ (ไม่ติด -> ไป AP เอง)
  if (!ap&&WiFi.status()!=WL_CONNECTED) {
    Serial.println("wifi lost, reconnect");
    wifi();
  }
  // AP fallback (not FORCE_AP): nobody on the AP for AP_RETRY_MS -> restart = try the hotspot again
  if (ap&&!FORCE_AP&&millis()-apSince>AP_RETRY_MS&&WiFi.softAPgetStationNum()==0) {
    Serial.println("[AP] no client, retry wifi -> restart");
    delay(100);
    ESP.restart();
  }
}
