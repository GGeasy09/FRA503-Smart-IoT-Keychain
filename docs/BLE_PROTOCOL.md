# สเปกการสื่อสาร BLE GATT Protocol

เอกสารนี้กำหนด UUID และรูปแบบข้อมูล (Payload) ให้ฝั่ง **ESP32-S3 Firmware** และ **Android Chrome Web App** ใช้งานตรงกัน 100%

- **Device Advertising Name:** `SmartKeychain-A` และ `SmartKeychain-B`
- **Recommended MTU:** `247` – `512` bytes (ตั้งค่าใน NimBLE `NimBLEDevice::setMTU(512)` เพื่อให้ส่งรูป Bitmap ได้เร็ว)

---

## 1. GATT Service & Characteristics UUIDs

| ชื่อ | UUID | ทิศทาง | Properties | หน้าที่ |
| :--- | :--- | :---: | :--- | :--- |
| **Main Service** | `12345678-1234-5678-1234-56789abcdef0` | — | Primary Service | Service หลักของพวงกุญแจ |
| `CHAR_TIME_SYNC` | `12345678-1234-5678-1234-56789abcdef1` | Phone → ESP32 | `WRITE` | ซิงค์เวลาปัจจุบันจากสมาร์ทโฟน |
| `CHAR_WEATHER` | `12345678-1234-5678-1234-56789abcdef2` | Phone → ESP32 | `WRITE` | ส่งข้อมูลสภาพอากาศจาก OpenWeatherMap |
| `CHAR_NOTIFY` | `12345678-1234-5678-1234-56789abcdef3` | Phone → ESP32 | `WRITE` | ส่งข้อความแจ้งเตือน / สั่งแสดงอิโมจิในเครื่อง / สั่ง Buzzer |
| `CHAR_IMAGE_CTRL` | `12345678-1234-5678-1234-56789abcdef4` | Phone → ESP32 | `WRITE` | เริ่ม/จบการส่งรูปภาพ Bitmap (ระบุ width, height, totalBytes) |
| `CHAR_IMAGE_DATA` | `12345678-1234-5678-1234-56789abcdef5` | Phone → ESP32 | `WRITE_NR` | ส่งข้อมูลไบต์ของรูปภาพ RGB565 ทีละ Chunk (Write Without Response) |
| `CHAR_GPS_DATA` | `12345678-1234-5678-1234-56789abcdef6` | ESP32 → Phone | `READ`, `NOTIFY` | ส่งพิกัด GPS ล่าสุด + สถานะ Fix + แรงดันแบตเตอรี่กลับมือถือ |

---

## 2. รูปแบบ Payload ของแต่ละ Characteristic

### 2.1 `CHAR_TIME_SYNC` (UTF-8 JSON)
```json
{
  "epoch": 1732500000,
  "tz": 25200
}
```
- `epoch`: Unix timestamp (วินาที UTC)
- `tz`: Timezone offset เป็นวินาที (ประเทศไทย UTC+7 = `25200`)

### 2.2 `CHAR_WEATHER` (UTF-8 JSON)
```json
{
  "temp": 31.5,
  "hum": 68,
  "cond": "Clear",
  "icon": "01d",
  "city": "Bangkok"
}
```
- `icon`: รหัสไอคอนจาก OpenWeatherMap (`01d`, `02d`, `03d`, `09d`, `10d`, `11d`, `50d`) เพื่อให้ ESP32 เลือกวาดไอคอนที่ตรงกัน

### 2.3 `CHAR_NOTIFY` (UTF-8 JSON)
ใช้สำหรับข้อความ ASCII สั้นๆ หรือ Preset Emoji ที่มีอยู่ใน Firmware:
```json
{
  "type": "text",
  "from": "Friend",
  "msg": "Meet at FIBO!",
  "beep": 2
}
```
หรือสำหรับ Preset Emoji:
```json
{
  "type": "emoji",
  "from": "Friend",
  "id": "heart",
  "beep": 1
}
```

### 2.4 การส่งรูปภาพ Bitmap (`CHAR_IMAGE_CTRL` + `CHAR_IMAGE_DATA`)
เหมาะสำหรับ **รูปภาพที่ผู้ใช้อัปโหลด**, **อิโมจิสี**, หรือ **ข้อความภาษาไทยที่เรนเดอร์เป็นรูปบน Canvas**:

1. **Web App เตรียมภาพ:**
   - ย่อ/วาดลง `<canvas>` ขนาดแนะนำ `120×120` px (หรือ `128×128` px)
   - แปลงเป็น **RGB565 (Big-Endian หรือ Little-Endian ให้ตกลงตรงกับ LovyanGFX — แนะนำ Little-Endian `uint16_t`)**
   - ขนาดไฟล์สำหรับ `120×120` px = `120 * 120 * 2 = 28,800 bytes`
2. **ส่งคำสั่งเริ่ม (`CHAR_IMAGE_CTRL` — JSON):**
   ```json
   {
     "cmd": "start",
     "w": 120,
     "h": 120,
     "size": 28800,
     "from": "Friend",
     "beep": 2
   }
   ```
   - ESP32 จองบัฟเฟอร์ใน **PSRAM** (`ps_malloc(28800)`) รอรับข้อมูล
3. **ส่งข้อมูลภาพทีละ Chunk (`CHAR_IMAGE_DATA` — Raw Binary):**
   - แบ่งส่งทีละ `200` bytes (ปลอดภัยแม้ MTU เป็น 247) โดยใช้ `writeValueWithoutResponse()` พร้อมหน่วงเล็กน้อย 5–10 ms ทุกๆ 10 packets เพื่อไม่ให้ BLE buffer เต็ม
   - จำนวนแพ็กเก็ตสำหรับ 28,800 bytes = 144 packets (ใช้เวลา ~1.5 วินาที)
4. **ส่งคำสั่งจบ (`CHAR_IMAGE_CTRL` — JSON):**
   ```json
   {
     "cmd": "end"
   }
   ```
   - ESP32 ตรวจสอบจำนวนไบต์ครบ → วาดภาพลงจอ LCD + สั่ง Buzzer ดังทันที

### 2.5 `CHAR_GPS_DATA` (ESP32 → Phone, UTF-8 JSON via Notify)
ส่งทุก 10 วินาที (หรือเมื่อพิกัดเปลี่ยน):
```json
{
  "fix": true,
  "lat": 13.65132,
  "lng": 100.49641,
  "sats": 6,
  "bat": 85
}
```
- `fix`: `true` เมื่อ NEO-6M จับดาวเทียมได้แล้ว, `false` เมื่อยังจับไม่ได้
- `bat`: เปอร์เซ็นต์แบตเตอรี่ (0–100) จาก `GPIO 4 (BAT_ADC)`
