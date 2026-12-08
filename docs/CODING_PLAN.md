# แผนการพัฒนาซอฟต์แวร์ทั้งหมด (Software & Coding Plan)

เอกสารนี้แบ่งลำดับการเขียนโค้ดออกเป็น **6 ระยะ (Phases)** จากล่างขึ้นบน (Hardware → BLE → Web App → Cloud → Integration) เพื่อให้ทดสอบและยืนยันการทำงานได้ทีละส่วนโดยไม่พันกัน

---

## ภาพรวมลำดับการพัฒนา

```mermaid
flowchart TD
    P1["Phase 1: Firmware Bring-up & Local UI<br/>(LCD, ปุ่มกด, Buzzer, GPS, แบตเตอรี่)"]
    P2["Phase 2: Firmware BLE GATT Server<br/>(NimBLE, 6 Characteristics, PSRAM Image Buffer)"]
    P3["Phase 3: Web App Scaffold & BLE Core<br/>(Vite, Web Bluetooth, Wake Lock, Firebase Hosting)"]
    P4["Phase 4: Weather, Canvas RGB565 & Anti-Loss<br/>(OpenWeatherMap, รูป/อิโมจิ/ภาษาไทย, Google Maps Alert)"]
    P5["Phase 5: Firebase Realtime Relay<br/>(ส่งข้อความ/อิโมจิ/รูปภาพ 2 ทาง A ↔ B)"]
    P6["Phase 6: Integration, Queue & Polish<br/>(BLE Write Queue, Reconnect, ทดสอบ 2 ชุดพร้อมกัน)"]

    P1 --> P2 --> P3 --> P4 --> P5 --> P6
```

---

## Phase 1: Firmware — Hardware Bring-up & Local UI (Offline)
**เป้าหมาย:** ทำให้อุปกรณ์ทุกชิ้นบนบอร์ด ESP32-S3 ทำงานได้จริงแบบ Offline ก่อนเริ่มทำ BLE

| ลำดับ | ไฟล์ที่จะสร้าง | หน้าที่หลัก |
| :---: | :--- | :--- |
| 1.1 | `firmware/src/display_manager.h/.cpp` | ตั้งค่า `LovyanGFX` สำหรับจอ ST7789V2 (170×320, Backlight PWM `GPIO 14`) + สร้างหน้าจอ 4 แบบ: **Clock**, **Weather**, **Notification Overlay**, **BLE Disconnected** + Status Bar |
| 1.2 | `firmware/src/button_handler.h/.cpp` | อ่านปุ่มกดภายนอก (`GPIO 1`, `INPUT_PULLUP`) พร้อม Software Debounce: **กดสั้น** = สลับหน้า Clock ↔ Weather หรือปิดแจ้งเตือน / **กดค้าง 1.5 วิ** = ดูข้อความล่าสุดซ้ำ |
| 1.3 | `firmware/src/buzzer_driver.h/.cpp` | สั่งเสียงแจ้งเตือนแบบ Non-blocking (`GPIO 5`) รองรับทั้ง Active/Passive Buzzer (แพตเทิร์นเสียง: ข้อความเข้า, BLE หลุด, เปิดเครื่อง) |
| 1.4 | `firmware/src/gps_manager.h/.cpp` | อ่าน GPS NEO-6M ผ่าน UART1 (`GPIO 15/16`, 9600 bps) ด้วย `TinyGPSPlus`, เก็บ **Last Known Valid GPS** ลง Flash (`Preferences`) + อ่าน % แบตเตอรี่จาก `GPIO 4` |
| 1.5 | `firmware/src/main.cpp` | เชื่อมทุกโมดูลด้วย State Machine + ข้อมูลจำลองสำหรับทดสอบ |

- [ ] **จุดตรวจสอบ (Checkpoint 1):** แฟลชลงบอร์ด → จอติดและแสดงหน้า Clock/Weather → กดปุ่มสลับหน้าจอได้ไม่เบิ้ล → Buzzer ดังตามแพตเทิร์น → Serial Monitor เห็นค่า GPS และ % แบตเตอรี่

---

## Phase 2: Firmware — BLE GATT Server (`NimBLE-Arduino`)
**เป้าหมาย:** เปิด BLE GATT Server ให้สมาร์ทโฟนเชื่อมต่อและรับ-ส่งข้อมูลครบทั้ง 6 Characteristics ตาม [BLE_PROTOCOL.md](BLE_PROTOCOL.md)

| ลำดับ | ไฟล์ที่จะสร้าง / แก้ไข | หน้าที่หลัก |
| :---: | :--- | :--- |
| 2.1 | `firmware/src/ble_manager.h/.cpp` | สร้าง NimBLE Server (`MTU 512`), Service และ 6 Characteristics (`TIME_SYNC`, `WEATHER`, `NOTIFY`, `IMAGE_CTRL`, `IMAGE_DATA`, `GPS_DATA`) |
| 2.2 | Time & Weather Handlers | รับ JSON เวลา → ตั้ง RTC ภายใน (`settimeofday`), รับ JSON สภาพอากาศ → อัปเดตหน้า Weather |
| 2.3 | Notify & Image Chunk Receiver | รับข้อความ/อิโมจิ หรือรับไบต์ภาพ RGB565 ทีละ Chunk ลง **8MB PSRAM** (`ps_malloc`) เมื่อรับครบ (`cmd: "end"`) → วาดภาพลงจอ + สั่ง Buzzer ดัง |
| 2.4 | GPS Notify & Disconnect Callback | ส่งพิกัด GPS + % แบตผ่าน `CHAR_GPS_DATA` ทุก 10 วินาที; เมื่อ BLE หลุด (`onDisconnect`) → แสดงหน้า **BLE Disconnected** + Buzzer เตือน + เปิด Advertising ใหม่ทันที |

- [ ] **จุดตรวจสอบ (Checkpoint 2):** ทดสอบด้วยแอป **nRF Connect** บน Android → เชื่อมต่อ `SmartKeychain-A` → เขียน JSON เวลา/อากาศ/แจ้งเตือนเข้าบอร์ดได้ → รับ Notify พิกัด GPS ได้ → ปิด Bluetooth มือถือแล้วจอขึ้นเตือน BLE หลุด

---

## Phase 3: Web App — โครงสร้างโปรเจกต์ & BLE Gateway Core
**เป้าหมาย:** สร้างเว็บแอป Mobile-first ด้วย Vite และเชื่อมต่อ BLE จาก Android Chrome ผ่าน HTTPS ได้จริง

| ลำดับ | ไฟล์ที่จะสร้าง | หน้าที่หลัก |
| :---: | :--- | :--- |
| 3.1 | `webapp/package.json`, `index.html`, `src/style.css` | ขึ้นโครงโปรเจกต์ Vite (Vanilla JS + Mobile-first CSS) โหลดไวและใช้งานง่ายบนจอมือถือ |
| 3.2 | `webapp/src/config.js` | รวมค่า BLE UUIDs (ตรงกับ `ble_uuids.h`) และอ่านค่า `.env` (Firebase, OpenWeatherMap) |
| 3.3 | `webapp/src/ble.js` | โมดูล **Web Bluetooth API** พร้อม **Sequential Write Queue** (กันการเขียน BLE ชนกัน): เชื่อมต่อ, ซิงค์เวลาอัตโนมัติ, รับ GPS Notify, ดักจับ `gattserverdisconnected` |
| 3.4 | `webapp/src/wakelock.js` | จัดการ **Screen Wake Lock API** เพื่อไม่ให้หน้าจอมือถือดับและตัด BLE ระหว่างเดโม |
| 3.5 | `webapp/src/main.js` | UI หลักสำหรับเลือกตัวตน (`Keychain A` / `Keychain B`), ปุ่มเชื่อมต่อ BLE, การ์ดแสดงสถานะ (BLE, แบต, GPS) |

- [ ] **จุดตรวจสอบ (Checkpoint 3):** Deploy ขึ้น **Firebase Hosting (HTTPS)** → เปิดบน Android Chrome → กด Connect เข้า `SmartKeychain-A` → เวลาบนจอพวงกุญแจซิงค์ตรงมือถือทันที และเห็นพิกัด GPS + % แบตบนหน้าเว็บ

---

## Phase 4: Web App — Weather API, Canvas RGB565 (รูป/อิโมจิ/ภาษาไทย) & Anti-Loss
**เป้าหมาย:** ทำให้ฟีเจอร์หลักของอุปกรณ์ 1 ชุดทำงานครบ 100%

| ลำดับ | ไฟล์ที่จะสร้าง | หน้าที่หลัก |
| :---: | :--- | :--- |
| 4.1 | `webapp/src/weather.js` | เรียก **OpenWeatherMap API** จากพิกัด GPS ของพวงกุญแจ (อัปเดตอัตโนมัติทุก 10–15 นาที + ปุ่มกดรีเฟรช) แล้วส่ง JSON เข้า `CHAR_WEATHER` |
| 4.2 | `webapp/src/canvas.js` | ใช้ HTML5 `<canvas>` (`120×120 px`) แปลง **รูปภาพที่อัปโหลด**, **อิโมจิสี**, หรือ **ข้อความภาษาไทย/อังกฤษ** เป็น Byte Array `RGB565` และส่งผ่าน BLE ทีละ Chunk (200 bytes) พร้อม Progress Bar |
| 4.3 | `webapp/src/antiloss.js` | แคชพิกัด GPS ล่าสุดลง `localStorage`; เมื่อ BLE หลุด → แสดง Modal แจ้งเตือนทันที + เสียง/สั่น (`navigator.vibrate`) + ปุ่มเปิด **Google Maps** (`https://www.google.com/maps?q=lat,lng`) |

- [ ] **จุดตรวจสอบ (Checkpoint 4):** หน้า Weather บนจอพวงกุญแจแสดงสภาพอากาศจริง → ส่งรูปภาพ/อิโมจิ/ข้อความไทยจากเว็บไปขึ้นจอพวงกุญแจพร้อม Buzzer ดัง → เดินออกห่างหรือปิดสวิตช์พวงกุญแจแล้วมือถือแจ้งเตือนพร้อมลิงก์ Google Maps ทันที

---

## Phase 5: Cloud — Firebase Realtime Database & การสื่อสาร 2 ทาง (A ↔ B)
**เป้าหมาย:** เชื่อมสมาร์ทโฟนเครื่อง A และเครื่อง B ผ่านอินเทอร์เน็ตแบบเรียลไทม์

| ลำดับ | ไฟล์ที่จะสร้าง / แก้ไข | หน้าที่หลัก |
| :---: | :--- | :--- |
| 5.1 | `webapp/src/firebase.js` | เชื่อมต่อ Firebase Realtime Database: อัปเดตสถานะอุปกรณ์ (`/devices/{myId}`), ส่งข้อความ/อิโมจิ/ภาพเข้า `/inbox/{targetId}`, และฟัง `/inbox/{myId}` แบบเรียลไทม์ |
| 5.2 | Auto-Relay Pipeline (`main.js`) | เมื่อได้รับข้อมูลใหม่จาก `/inbox/{myId}` → แปลงเป็นแพ็กเก็ต BLE ส่งเข้าพวงกุญแจที่เชื่อมต่ออยู่อัตโนมัติ → อัปเดต `delivered: true` |
| 5.3 | UI ส่งข้อความและประวัติ | เพิ่มหน้า UI สำหรับเลือกส่ง ข้อความ / อิโมจิ / รูปภาพ ไปหาอีกเครื่อง + แสดงประวัติข้อความล่าสุด |

- [ ] **จุดตรวจสอบ (Checkpoint 5):** เปิดเว็บแอปบนมือถือ 2 เครื่อง (หรือคอม + มือถือ) → เครื่อง A ส่งอิโมจิ/รูป/ข้อความ → ผ่าน Firebase → เครื่อง B ส่งต่อผ่าน BLE → พวงกุญแจ B ส่งเสียง Buzzer และแสดงผลทันที

---

## Phase 6: Integration, Hardening & Demo Readiness
**เป้าหมาย:** ปรับปรุงความเสถียรสำหรับใช้งานจริงและวันนำเสนอ

- [ ] ทดสอบ **Reconnect** (เดินออกจน BLE หลุดแล้วเดินกลับมาเชื่อมต่อใหม่) และตรวจสอบว่าข้อความที่ค้างไม่สูญหาย
- [ ] เพิ่มโหมด **Indoor Demo Fallback** ใน Web App (แสดงพิกัด Last Known GPS หรือปุ่มจำลองพิกัดกรณีห้องพรีเซนต์รับสัญญาณดาวเทียมไม่ได้)
- [ ] แฟลช Firmware ลงทั้ง `SmartKeychain-A` และ `SmartKeychain-B` แล้วทดสอบสื่อสาร 2 ทางพร้อมกัน
- [ ] ตรวจสอบ Firebase Security Rules และลบ log ดีบักที่ไม่จำเป็น
