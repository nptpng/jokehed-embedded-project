# DayDial NETPIE2020 Dashboard — Roblox Stud UI Edition

ไฟล์ชุดนี้เป็นธีม **Roblox Stud UI** สำหรับหน้า `gw1 dashboard` บน NETPIE2020 (ใช้ datasource alias `daydial-gw1` และฟิลด์ Shadow เดิมทั้งหมด ไม่ต้องแก้โค้ดบอร์ด)

## ไฟล์ในชุดนี้
| ไฟล์ | หน้าที่ |
| :--- | :--- |
| `netpie-dashboard-stud.json` | **ไฟล์สำหรับ Import เข้า NETPIE2020** (รวม CSS, SVG ลาย Stud, หน้าปัดเข็ม และโค้ดทั้ง 6 การ์ดไว้ครบในไฟล์เดียว) |
| `preview-stud.html` | หน้าพรีวิวในเครื่อง ดับเบิลคลิกเปิดในเบราว์เซอร์ได้ทันที (มีปุ่มกดจำลองสถานะ `Reading`, `Eating`, `Sleeping`, `Game`, `Desk`, `Private`) |
| `build_dashboard_stud.js` | สคริปต์ Node.js ต้นฉบับสำหรับแก้ดีไซน์แล้วสร้างไฟล์ `.json` / `.html` ใหม่ |
| `README-STUD.md` | คู่มือนี้ |

## วิธี Import ขึ้น NETPIE2020
1. เปิด **NETPIE2020 Console** → Project `DayDial` → **`gw1 dashboard`**
2. ตรวจสอบว่า Settings → Dashboard Datasource มี alias ชื่อ **`daydial-gw1`** (R Shadow / R Feed)
3. กดจุด 3 จุด (**`⋯`**) มุมขวาบน → เลือก **Import**
4. เลือกไฟล์ **`netpie-dashboard-stud.json`** → กด **Save**

*(ไม่ต้อง Import ไฟล์อื่น ใช้แค่ `.json` ไฟล์เดียว)*

## สิ่งที่ปรับปรุงจาก v1
- **ธีม Roblox Stud UI:** พื้นหลัง Dark Baseplate Stud, กรอบหน้าต่างขอบดำหนา 3px + เงา 3 มิติ, แถบหัวเรื่องไล่สีเงาลายหมุด Stud พร้อมไอคอนและฟอนต์ `Kanit` ขอบดำ
- **หน้าปัดเข็ม DayDial SVG สด:** แสดงเข็มหมุนตามองศา Servo จริง (`15°–165°`) ในการ์ด **กิจกรรมตอนนี้**
- **เลย์เอาต์ 3×2 สมมาตร (ทุกการ์ดกว้าง `col_width: 2`, สูง `height: 7`):**
  - แถวบน: `กิจกรรมตอนนี้` · `โต๊ะ (gw1)` · `สถานะอุปกรณ์`
  - แถวล่าง: `วันนี้ (6 กลุ่ม)` · `เหตุการณ์ล่าสุด` · `bed1 → gw1 (ESP-NOW)`
- **แก้บั๊กจาก v1:**
  - การ์ด `bed1 → gw1` ไม่ตกขอบล่างแล้ว
  - การ์ด `วันนี้ (6 กลุ่ม)` กว้างขึ้น ตัวเลข `ชม. น.` ไม่ตัดบรรทัด
  - แสงที่โต๊ะอ่าน `light_dark` จากเฟิร์มแวร์ล่าสุดก่อน (fallback `light <= 1500`)

## วิธีแก้ดีไซน์และ Build ใหม่ (ถ้าต้องการปรับเพิ่ม)
1. แก้โค้ดใน `build_dashboard_stud.js`
2. รันคำสั่ง:
   ```bash
   node dashboard/build_dashboard_stud.js
   ```
3. จะได้ไฟล์ `netpie-dashboard-stud.json` และ `preview-stud.html` อัปเดตใหม่ทันที

## การ Push ขึ้น GitHub (สำหรับ Narawin)
- หากนำไปใช้แทนเวอร์ชันเดิม ให้บันทึกทับเป็น `dashboard/netpie-dashboard.json` (หรือเก็บคู่กัน) พร้อมแคปภาพหน้าจอลง `dashboard/screenshots/` แล้ว push จาก branch ของ Narawin
