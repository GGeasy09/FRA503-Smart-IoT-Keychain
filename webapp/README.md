# Smart IoT Keychain — Mobile Web App (`webapp/`)

เว็บแอปพลิเคชันสำหรับเปิดผ่าน **Android Chrome** เพื่อใช้เป็นเกตเวย์เชื่อมต่อ **Smart IoT Keychain** ผ่าน **Web Bluetooth API** และสื่อสารแบบเรียลไทม์ผ่าน **Firebase Realtime Database**

## สิ่งที่ต้องพัฒนาในโฟลเดอร์นี้
1. **BLE Manager (`src/ble.js`)** — เชื่อมต่อ/ตัดการเชื่อมต่อกับ ESP32-S3 ตาม UUID ใน [docs/BLE_PROTOCOL.md](../docs/BLE_PROTOCOL.md), ซิงค์เวลา, รับ GPS Notify, ส่งสภาพอากาศ/ข้อความ/รูปภาพ RGB565 Chunk, และดักจับ Event `gattserverdisconnected`
2. **Firebase Sync (`src/firebase.js`)** — ส่งและรับข้อความ/อิโมจิ/รูปภาพแบบเรียลไทม์ระหว่าง `keychain-a` ↔ `keychain-b`
3. **Weather Service (`src/weather.js`)** — เรียก OpenWeatherMap API จากพิกัด GPS ที่พวงกุญแจส่งมา
4. **Image / Emoji / Thai Text Renderer (`src/canvas.js`)** — วาดรูปภาพ อิโมจิ หรือข้อความภาษาไทยลง HTML5 `<canvas>` (เช่น 120×120 px) แล้วแปลงเป็น Byte Array `RGB565` สำหรับส่งผ่าน BLE
5. **Anti-Loss Alert (`src/antiloss.js`)** — เก็บพิกัด GPS ล่าสุดลง `localStorage` และแจ้งเตือนพร้อมลิงก์เปิด **Google Maps** ทันทีที่ BLE หลุด

## การตั้งค่าเบื้องต้น
1. คัดลอก `.env.example` เป็น `.env` แล้วใส่ค่า Firebase Config และ OpenWeatherMap API Key
2. แนะนำให้ขึ้นโปรเจกต์ด้วย Vite (`npm create vite@latest .`) หรือ HTML/CSS/JS แบบ Vanilla
3. Web Bluetooth บังคับใช้งานผ่าน **HTTPS** (หรือ `localhost` ตอนพัฒนา) — สามารถ Deploy ขึ้น Firebase Hosting ได้จากโฟลเดอร์ `firebase/`
