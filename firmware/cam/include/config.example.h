// copy เป็น config.h แล้วใส่ค่าจริง  (config.h ห้าม push)
#pragma once
// wifi ที่บอร์ดจะต่อ (ต้อง 2.4 GHz)  คอมที่เปิดดูรูปต้องต่อ wifi ตัวเดียวกัน  แนะนำ hotspot มือถือ
#define WIFI_SSID "your-2.4GHz-wifi"
#define WIFI_PASS "your-password"

// 0 = ให้ router แจก ip เอง (แนะนำ ดู ip จริงใน Serial Monitor)
// 1 = fixed ip ข้างล่าง (ต้องวงเดียวกับ router: ดู ipconfig -> Default Gateway)
#define USE_FIXED_IP 0
#define CAM_IP   192,168,1,50
#define CAM_GW   192,168,1,1
#define CAM_MASK 255,255,255,0

// ต่อ wifi ไม่ติดใน 20 วิ -> บอร์ดเปิด wifi ของตัวเองแทน  คอมต่อ "cam1-test" แล้วเปิด http://192.168.4.1/capture
#define AP_SSID "cam1-test"
#define AP_PASS "12345678"
// 1 = ใช้ AP อย่างเดียวเลย ไม่ลองต่อ wifi (ไว้ทดสอบบอร์ด)
#define FORCE_AP 0
