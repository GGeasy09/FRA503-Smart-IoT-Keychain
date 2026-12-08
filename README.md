# FRA503 — Smart IoT Keychain (พวงกุญแจอัจฉริยะ)

โครงงานวิชา **FRA 503 Internet of Things : IoT**  
สถาบันวิทยาการหุ่นยนต์ภาคสนาม (FIBO) มหาวิทยาลัยเทคโนโลยีพระจอมเกล้าธนบุรี (KMUTT) — ปีการศึกษา 1/2569

---

## ภาพรวมระบบ (System Overview)

**Smart IoT Keychain** เป็นพวงกุญแจอัจฉริยะพกพาจำนวน 2 ชุด ที่ใช้ **Waveshare ESP32-S3-LCD-1.9 (Without Touch)** เชื่อมต่อกับสมาร์ทโฟน Android ผ่าน **Bluetooth Low Energy (BLE)** โดยใช้เว็บแอปพลิเคชันบน Chrome (**Web Bluetooth API**) เป็นเกตเวย์สื่อสารผ่าน **Firebase Realtime Database**

### ฟีเจอร์หลัก
1. **หน้าจอหลัก 2 หน้า (กดปุ่มภายนอกเพื่อสลับหน้า)**
   - **หน้า 1 — นาฬิกา (Clock):** แสดงเวลาและวันที่ที่ซิงค์จากสมาร์ทโฟน
   - **หน้า 2 — สภาพอากาศ (Weather):** แสดงสภาพอากาศปัจจุบันจาก **OpenWeatherMap API** อ้างอิงพิกัด GPS ของตัวพวงกุญแจ
2. **การสื่อสารระยะไกลแบบเรียลไทม์ (Keychain ↔ Keychain ผ่าน Web App + Firebase)**
   - ส่ง **อิโมจิ (Emoji)**, **รูปภาพ (Bitmap RGB565)** และ **ข้อความแจ้งเตือน (Text)** จากสมาร์ทโฟนผู้ส่งไปยังสมาร์ทโฟนผู้รับ แล้วส่งต่อผ่าน BLE ไปแสดงผลบนจอพวงกุญแจปลายทาง
   - เมื่อมีข้อความ/อิโมจิ/รูปภาพใหม่เข้า **Buzzer** จะส่งเสียงแจ้งเตือนทันที และกดปุ่มภายนอกเพื่อปิด/รับทราบได้
3. **ระบบป้องกันการสูญหาย (Anti-Loss + GPS + Google Maps)**
   - โมดูล **GPS Ublox NEO-6M** ส่งพิกัดปัจจุบันกลับไปยังสมาร์ทโฟนเป็นระยะผ่าน BLE
   - เมื่อสัญญาณ BLE หลุด/ออกนอกระยะ เว็บแอปบนสมาร์ทโฟนจะแจ้งเตือนทันทีพร้อม **พิกัดล่าสุด** และลิงก์เปิดดูบน **Google Maps** ส่วนหน้าจอพวงกุญแจจะแสดงสถานะขาดการเชื่อมต่อ

---

## โครงสร้างโฟลเดอร์ (Repository Structure)

```text
FRA503-Smart-IoT-Keychain/
├── docs/                  # เอกสารวางแผน, สถาปัตยกรรม, BLE Protocol และ Pinout
│   ├── PROJECT_PLAN.md    # แผนงานทั้งหมด 4 สัปดาห์ + Checklist ครบทุกส่วน
│   ├── ARCHITECTURE.md    # สถาปัตยกรรมระบบ, Data Flow, Firebase Schema, UI States
│   ├── BLE_PROTOCOL.md    # สเปก BLE GATT UUIDs และรูปแบบข้อมูล (รวมส่งรูป Bitmap)
│   └── HARDWARE_PINOUT.md # ผังขา Waveshare ESP32-S3-LCD-1.9, GPS, Buzzer, ปุ่มกด, แบตเตอรี่
├── firmware/              # โค้ด ESP32-S3 (PlatformIO + Arduino Framework)
│   ├── platformio.ini     # ตั้งค่าบอร์ด ESP32-S3R8 (16MB Flash / 8MB PSRAM) + ไลบรารี
│   ├── include/           # pins.h, ble_uuids.h
│   └── src/               # main.cpp และโมดูลย่อย
├── webapp/                # เว็บแอปบน Android Chrome (Web Bluetooth + Firebase + Weather API)
├── firebase/              # ตั้งค่า Firebase Hosting & Realtime Database Rules
├── hardware/              # ไฟล์วงจร Schematic, PCB (KiCad/EasyEDA), BOM
├── mechanical/            # ไฟล์ออกแบบตัวเรือน 3D CAD (.step/.f3d) และ .stl สำหรับพิมพ์ 3 มิติ
└── report/                # รายงานฉบับสมบูรณ์, สไลด์นำเสนอ, รูป/วิดีโอเดโม
```

---

## Tech Stack

| ส่วนงาน | เทคโนโลยีที่เลือกใช้ |
| :--- | :--- |
| **MCU & Display** | Waveshare ESP32-S3-LCD-1.9 (ST7789V2 170×320, 16MB Flash, 8MB PSRAM) |
| **Input / Peripherals** | External Push Button, Ublox NEO-6M GPS (UART), Buzzer, LiPo 3.7V |
| **Firmware** | PlatformIO (VS Code) + Arduino Framework (`LovyanGFX` / `TFT_eSPI`, `NimBLE-Arduino`, `TinyGPSPlus`, `ArduinoJson`) |
| **Mobile Gateway UI** | Web App (HTML/CSS/JS หรือ Vite) บน **Android Chrome** + **Web Bluetooth API** |
| **Cloud & Hosting** | **Firebase Realtime Database** + **Firebase Hosting** (HTTPS ฟรี รองรับ Web Bluetooth) |
| **Weather API** | **OpenWeatherMap API** (Current Weather Data) |

---

## เอกสารสำคัญที่ควรอ่านก่อนเริ่มลงมือ

1. [docs/PROJECT_PLAN.md](docs/PROJECT_PLAN.md) — แผนงานทั้งหมด ตั้งแต่ต้นจนส่งมอบ (4 สัปดาห์) พร้อม Checklist
2. [docs/HARDWARE_PINOUT.md](docs/HARDWARE_PINOUT.md) — ผังขา GPIO ที่ปลอดภัยและคำแนะนำเรื่องวงจรไฟ/แบตเตอรี่
3. [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — ภาพรวมสถาปัตยกรรมระบบ โครงสร้าง Firebase และหน้าจอ UI
4. [docs/BLE_PROTOCOL.md](docs/BLE_PROTOCOL.md) — สเปก BLE GATT สำหรับเชื่อม Firmware กับ Web App ให้ตรงกันตั้งแต่แรก

---

## ข้อควรระวังในการพัฒนา (Precautions & Pitfalls)

### 1. แบตเตอรี่ LiPo และระบบไฟเลี้ยง
- **ห้ามต่อ TP4056 ขนานกับวงจรชาร์จบนบอร์ด:** บอร์ด Waveshare ESP32-S3-LCD-1.9 มีวงจรชาร์จ LiPo ในตัวผ่านขั้ว `MX1.25` (ชาร์จผ่านพอร์ต USB-C ของบอร์ดได้เลย) การต่อ TP4056 คร่อมแบตก้อนเดียวกันจะทำให้วงจรชาร์จ 2 ตัวทำงานชนกันและเป็นอันตรายต่อแบตเตอรี่
- **กรณีแบตไม่มีหัว MX1.25:** แนะนำให้ซื้อ **สายปลั๊ก MX1.25 2-pin** มาบัดกรีต่อกับสายแบตเพื่อเสียบเข้าบอร์ดโดยตรง จะประหยัดพื้นที่ในเคสและอ่าน % แบตเตอรี่จาก `GPIO 4` ได้ทันที
- **เช็กขั้ว `+ / -` ก่อนเสียบทุกครั้ง:** แบต LiPo จากบางร้านเข้าหัว `MX1.25` สลับสายแดง-ดำไม่ตรงกับซ็อกเก็ตบนบอร์ด ให้เทียบสัญลักษณ์ `+` / `-` บนบอร์ด Waveshare ก่อนเสียบเสมอ (เสียบกลับขั้วอาจทำให้บอร์ดพังทันที)
- **ความปลอดภัยตอนบัดกรีสายแบต LiPo:** **ห้ามตัดสายสีแดงและสีดำพร้อมกัน** ด้วยคีมหรือกรรไกรโลหะเพราะจะช็อตแบต ให้ตัด-บัดกรี-หุ้มท่อหด **ทีละเส้น**
- **สวิตช์เปิด-ปิดกับเวลาชาร์จ:** หากต่อสวิตช์เปิด-ปิดคั่นที่สายสีแดง (`+`) ของแบตเตอรี่ **ต้องเปิดสวิตช์ไว้ด้วยเวลาเสียบสาย USB-C ชาร์จแบต** มิฉะนั้นไฟชาร์จจะวิ่งไปไม่ถึงแบตเตอรี่
- **ถ้าจำเป็นต้องใช้ TP4056 แยก:** ห้ามเสียบแบตที่ช่อง `MX1.25` ของบอร์ด ให้จ่ายไฟจาก `OUT+` ของ TP4056 ผ่านสวิตช์และ **Schottky Diode** (กันไฟย้อน) เข้าขา `VSYS` ของบอร์ดแทน

### 2. ฮาร์ดแวร์, PCB และตัวเรือน 3 มิติ
- **ห้ามใช้ขา GPIO ที่บอร์ดจองไว้แล้ว:** ขา `GPIO 0, 4, 7–14, 19–20, 39–41, 43–44, 47–48` ถูกใช้งานโดยจอ LCD, IMU, MicroSD, USB และวงจรวัดแบตแล้ว ให้ต่ออุปกรณ์ภายนอกที่ขาว่างตาม [docs/HARDWARE_PINOUT.md](docs/HARDWARE_PINOUT.md) เท่านั้น
- **เช็กชนิด Buzzer (Active vs Passive):** Active Buzzer สั่งด้วย `HIGH/LOW` ส่วน Passive Buzzer ต้องสร้างความถี่ด้วย `tone()` / LEDC PWM และควรใช้โมดูลที่มีทรานซิสเตอร์ขับเพื่อไม่ให้ดึงกระแสจาก GPIO เกินพิกัด
- **ตำแหน่งเสาอากาศ GPS (NEO-6M):** ห้ามวางแผ่นทองแดงของ PCB, แบตเตอรี่ หรือวัสดุโลหะทับด้านบน/ใต้เสาอากาศ Ceramic ของ GPS และในเคส 3D ควรหันเสาขึ้นด้านบนเพื่อให้รับสัญญาณดาวเทียมได้ดี
- **รายละเอียดเคส 3 มิติ:** เผื่อช่องพอร์ต USB-C (ชาร์จ/แฟลชโค้ด), รูระบายเสียง Buzzer, ขอบรับหน้าจอ LCD ไม่ให้ถูกกดทับ และออกแบบปุ่มกดภายนอกให้กดถนัดแต่ไม่ลั่นง่ายเวลาใส่กระเป๋า
- **ระยะเวลาสั่งผลิต PCB:** ควรทดสอบวงจรบน Breadboard ให้จบและส่งไฟล์ Gerber ผลิตภายใน **ปลายสัปดาห์ที่ 2** เพื่อให้แผ่น PCB มาถึงทันประกอบในสัปดาห์ที่ 3 (เตรียมแผนสำรองเป็น Perfboard ไว้ด้วย)

### 3. เฟิร์มแวร์ ESP32-S3 และ BLE
- **ตั้งค่า Memory ให้ตรงรุ่น ESP32-S3R8:** ต้องเปิดใช้งาน `16MB QIO Flash` และ `8MB OPI PSRAM` ใน [firmware/platformio.ini](firmware/platformio.ini) มิฉะนั้นจะใช้งาน PSRAM ไม่ได้หรือบูตไม่ขึ้น
- **แยกชื่อ BLE ของพวงกุญแจทั้ง 2 ตัว:** ก่อนแฟลชโค้ดลงบอร์ดตัวที่ 2 ต้องเปลี่ยน `BLE_DEVICE_NAME` ใน [firmware/include/ble_uuids.h](firmware/include/ble_uuids.h) เป็น `SmartKeychain-B` เพื่อไม่ให้ชื่อซ้ำกันเวลาจับคู่
- **ป้องกันปุ่มกดเบิ้ล (Switch Debounce):** ปุ่มกดภายนอกต้องทำ Software Debounce (เช่น หน่วง 50 ms และแยกการกดสั้น vs กดค้าง) เพื่อไม่ให้กด 1 ครั้งแล้วหน้าจอสลับกลับไปมา
- **การส่งรูปภาพ Bitmap ผ่าน BLE:** ควรย่อภาพเป็นขนาด `120×120 px` (`RGB565` ~28.8 KB), ใช้ `ps_malloc()` จองหน่วยความจำใน PSRAM, ขอ MTU สูง (`247–512 bytes`) และส่งแบบ `WRITE_NR` (Write Without Response) ทีละ Chunk พร้อมหน่วงเวลาเล็กน้อยกันแพ็กเก็ตหล่น
- **ภาษาไทยและอิโมจิสีบนจอ:** ฟอนต์พื้นฐานของไลบรารีจอไม่รองรับภาษาไทยและอิโมจิสี แนะนำให้ **เรนเดอร์ข้อความไทยและอิโมจิลง `<canvas>` ฝั่ง Web App เป็นภาพ RGB565** แล้วส่งเข้ามาแสดงผล

### 4. เว็บแอป, Android Chrome และคลาวด์
- **Web Bluetooth ต้องใช้ผ่าน HTTPS เท่านั้น:** ห้ามเปิดผ่าน `http://` (ยกเว้น `localhost` ตอนพัฒนา) ให้ Deploy ขึ้น **Firebase Hosting** (`https://...web.app`) ตั้งแต่ช่วงทดสอบ
- **สิทธิ์ Android สำหรับ Web Bluetooth:** บนสมาร์ทโฟน Android ต้องเปิดทั้ง **Bluetooth** และ **Location (GPS)** จึงจะสแกนหาอุปกรณ์ BLE จาก Chrome ได้
- **ป้องกัน Chrome พักการทำงานเมื่อพับหน้าจอ:** ระหว่างสาธิตควรใช้ **Screen Wake Lock API** (`navigator.wakeLock`) และตั้งค่า Android ไม่ให้ประหยัดแบตเตอรี่กับแอป Chrome เพื่อไม่ให้ BLE หลุดเองเมื่อหน้าจอดับ
- **ความปลอดภัยของ API Key และ Repo:** ห้าม Commit ไฟล์ `.env` ที่มี Firebase Config หรือ OpenWeatherMap API Key ขึ้น GitHub (ตั้งค่าป้องกันไว้ใน `.gitignore` แล้ว)

### 5. การทดสอบและวันนำเสนอผลงาน (Demo)
- **GPS ในอาคารมักจับสัญญาณไม่ได้:** โมดูล NEO-6M จับสัญญาณดาวเทียมในห้องเรียนได้ยาก ควรบันทึก **Last Known Valid GPS** ลง Flash/localStorage เสมอ และมี **วิดีโอเดโมที่ทดสอบกลางแจ้งจริง** เก็บไว้ใน `report/` เผื่อใช้ประกอบการนำเสนอ
- **ทดสอบระยะทางและ Reconnect:** ทดสอบเดินออกนอกระยะ BLE จนแจ้งเตือนทำงานทั้ง 2 ฝั่ง และทดสอบการเชื่อมต่อใหม่เมื่อเดินกลับเข้ามาในระยะ รวมถึงเผื่อ Power Bank หรือชาร์จแบตให้เต็มก่อนวันพรีเซนต์
