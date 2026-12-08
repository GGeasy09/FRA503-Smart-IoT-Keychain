# โครงร่างสไลด์นำเสนอผลงาน (Presentation Slide Deck Draft)
## Smart IoT Keychain — FRA 503 Internet of Things (FIBO, KMUTT)

*แนะนำจำนวน **12 สไลด์** (ใช้เวลานำเสนอประมาณ 8–10 นาที + ช่วง Live Demo / Q&A)*

---

## Slide 1: หน้าปก (Title Slide)
- **หัวข้อใหญ่:** Smart IoT Keychain — พวงกุญแจอัจฉริยะสื่อสารผ่านเครือข่ายอินเทอร์เน็ต
- **หัวข้อย่อย:** โครงงานวิชา FRA 503 Internet of Things : IoT | FIBO, KMUTT
- **ผู้จัดทำ:**
  - นายณฐพงศ์ หวังจิ (67340500010)
  - นายนันทิวัฒน์ จันทรเทพ (67340500054)
- **อาจารย์ที่ปรึกษา:** ดร.บุญฑริกา เกษมสันติธรรม
- **ภาพประกอบ:** รูปถ่ายพวงกุญแจต้นแบบทั้ง 2 ตัวคู่กัน (วางข้างมือถือที่เปิดเว็บแอป)
- *สคริปต์พูด (15 วิ):* แนะนำตัว ชื่อโครงงาน และสรุปสั้นๆ ว่าเป็นพวงกุญแจ IoT สื่อสารข้อความ/รูปภาพ 2 ทาง พร้อมแสดงสภาพอากาศและแจ้งเตือนกันหายผ่านมือถือ

---

## Slide 2: ปัญหาและแรงบันดาลใจ (Problem & Purpose)
- **ทำไมต้องสร้าง Smart IoT Keychain?**
  - อยากส่งข้อความสั้นๆ / อิโมจิ / รูปภาพ ให้กันแบบจับต้องได้โดยไม่ต้องเปิดแชตมือถือตลอดเวลา
  - อยากดูเวลาและสภาพอากาศได้ทันทีจากพวงกุญแจที่พกติดตัว
  - ป้องกันการลืมพวงกุญแจไว้ตามที่ต่างๆ ด้วยการแจ้งเตือนพิกัดล่าสุดบน Google Maps
- **เป้าหมายหลัก (Purpose):** สร้างพวงกุญแจพกพาขนาดเล็ก 2 ชุด ที่เชื่อมสมาร์ทโฟนผ่าน **BLE** และสื่อสารข้ามระยะไกลผ่าน **Cloud**

---

## Slide 3: ขอบเขตและฟังก์ชันที่ระบบทำได้ (Requirements & Deliverables)
*(แสดงเป็น 5 การ์ดไอคอนอ่านง่าย)*
1. **Clock & Weather:** จอแนวนอน 1.9" สลับหน้าด้วยปุ่มกดภายนอก + โหมด **Sleep ตากระพริบ** (หลัง 10 วิ)
2. **2-Way Cloud Messaging (A ↔ B):** ส่งข้อความไทย/อังกฤษ, อิโมจิสี, รูปภาพ ข้ามอินเทอร์เน็ตแบบเรียลไทม์
3. **Instant Alert:** Buzzer ส่งเสียงเตือนทันทีเมื่อมีข้อความเข้า + กดค้าง 1.5 วิ ดูข้อความล่าสุดซ้ำ
4. **GPS + OpenWeatherMap:** ดึงสภาพอากาศจริงตามพิกัด GPS (รองรับทั้ง NEO-6M และ Phone GPS)
5. **Anti-Loss + Google Maps:** แจ้งเตือนทั้ง 2 ฝั่งเมื่อ BLE หลุด พร้อมปุ่มเปิดพิกัดล่าสุดบน Google Maps

---

## Slide 4: สถาปัตยกรรมระบบตาม IoT Stack (System Overview — IoT Stack)
- **วางแผนภาพ 4-Layer IoT Stack** (ดึง Mermaid/ภาพจาก `FINAL_REPORT_DRAFT.md` บทที่ 2):
  - **Application Layer:** Web App บน Android Chrome (`https://smart-iot-keychain.web.app`)
  - **Cloud Layer:** Firebase Realtime Database + Firebase Hosting (HTTPS) + OpenWeatherMap API
  - **Network Layer:** BLE 5.0 GATT (MTU 512, 6 Characteristics) + HTTPS/WSS
  - **Device Layer:** Waveshare ESP32-S3-LCD-1.9, GPS NEO-6M, Push Button, Active Buzzer, LiPo 3.7V
- *สคริปต์พูด (45 วิ):* อธิบายการไหลของข้อมูลจากมือถือ A → Firebase → มือถือ B → BLE → พวงกุญแจ B และการส่งพิกัด GPS กลับ

---

## Slide 5: การวิเคราะห์และเลือกใช้อุปกรณ์ (Hardware Selection & Power Design)
- **ตารางเปรียบเทียบสั้นๆ (3–4 แถว):**
  - **ESP32-S3-LCD-1.9 (Non-Touch):** มี 8MB PSRAM เก็บภาพ RGB565 + จอ IPS ในตัว + ใช้ปุ่มกดภายนอกแทน Touch ป้องกันลั่นในกระเป๋า
  - **Ublox NEO-6M:** UART 3.3V มาตรฐาน ต่อตรง ESP32-S3 ได้เลย
  - **Active Buzzer (3-pin):** มีทรานซิสเตอร์ในตัว ปลอดภัยกับขา GPIO
  - **LiPo 3.7V + TP4056 → `VSYS`:** บอร์ดมี LDO `ME6217C33` รับ 3.5–5V ได้โดยตรง **ไม่ต้องใช้ Step-up 5V** (ประหยัดไฟและพื้นที่เคส)
- **ภาพประกอบ:** ผังการต่อสาย (Wiring Diagram) + รูปวงจร/PCB จริง

---

## Slide 6: การออกแบบซอฟต์แวร์ (Firmware & Web App Design)
- **ฝั่งซ้าย — ESP32-S3 Firmware (PlatformIO):**
  - `LovyanGFX` + PSRAM Sprite (ภาพไม่กะพริบ)
  - `NimBLE-Arduino v2.6` (6 GATT Characteristics, รับภาพแบบ Chunk ลง PSRAM)
  - UI 5 สถานะ: `Clock` ↔ `Weather` → `Sleep` (ตากระพริบสไตล์ UGREEN), `Notification`, `BLE LOST`
- **ฝั่งขวา — Mobile Web App (Vite + Firebase):**
  - **Web Bluetooth API** + Sequential Write Queue + **Screen Wake Lock**
  - **HTML5 Canvas (`300×120` → `RGB565`):** แก้ข้อจำกัดฟอนต์ภาษาไทย/อิโมจิสีบน ESP32 ด้วยการเรนเดอร์เป็นภาพ WYSIWYG ส่งตรงเข้าบอร์ด
- **ภาพประกอบ:** สกรีนช็อตหน้าเว็บแอปคู่กับหน้าจอพวงกุญแจจริง

---

## Slide 7: วิธีการดำเนินงานและการแบ่งภาระงาน (Execution & Team Roles)
- **Timeline 4 สัปดาห์ (Milestone 1 → 4):**
  - W1: ออกแบบระบบ & จัดซื้อ → W2: Bring-up ฮาร์ดแวร์ & BLE → W3: Web App, Cloud & เคส 3 มิติ → W4: ทดสอบเสถียรภาพ & ส่งมอบ
- **การแบ่งภาระงาน (2 คน):**
  - **นายณฐพงศ์ หวังจิ:** Hardware, PCB, 3D Enclosure, ทดสอบระบบไฟ/GPS
  - **นายนันทิวัฒน์ จันทรเทพ:** ESP32-S3 Firmware, Web App, Firebase Cloud, System Integration
  - *(ร่วมกันทดสอบ End-to-End และจัดทำเอกสาร)*

---

## Slide 8: วิธีการทดสอบระบบ (Testing & Experiments)
- **สรุป 6 หัวข้อการทดสอบ:**
  1. Hardware Bring-up (ปุ่มกด Debounce, Buzzer Active-Low, โหมด Sleep 10 วิ)
  2. BLE Time Sync & ความเร็วการส่งภาพ `300×120 RGB565` (72 KB)
  3. Cloud 2-Way Relay (`SmartKeychain-A` ↔ `SmartKeychain-B`)
  4. GPS NEO-6M (กลางแจ้ง) vs `Use Phone GPS` (ในอาคาร) + OpenWeatherMap API
  5. Anti-Loss BLE Disconnect Range + ลิงก์ Google Maps
  6. ระยะเวลาการใช้งานแบตเตอรี่ LiPo 3.7V

---

## Slide 9: ผลการทดสอบ (Experimental Results)
- **ใส่ตารางผลลัพธ์จริง (ตัวเลขชัดๆ ตัวใหญ่ๆ):**
  - เวลาส่งภาพ RGB565 ผ่าน BLE: **`[เช่น ~2.5 วินาที]`**
  - ความหน่วงส่งข้าม Cloud (A → B): **`[เช่น ~3.5 วินาที]`**
  - ระยะ BLE ก่อนแจ้งเตือน Anti-Loss: **`[เช่น ~15–20 เมตร]`**
  - เวลาจับ GPS กลางแจ้ง: **`[เช่น ~45 วินาที]`**
  - ระยะเวลาใช้งานแบตเตอรี่: **`[เช่น X ชั่วโมง]`**
- **ภาพประกอบ:** รูปถ่ายหน้าจอทั้ง 5 โหมด + รูปแจ้งเตือน Google Maps บนมือถือ

---

## Slide 10: ปัญหาที่พบและการแก้ปัญหาทางวิศวกรรม (Engineering Challenges & Solutions)
*(สไลด์นี้คะแนนดีมาก — โชว์ว่าลงมือทำและแก้ปัญหาจริง)*
1. **ฟอนต์ไทย & สีภาพเพี้ยน:** เรนเดอร์การ์ด `300×120` บน Canvas → แปลง RGB565 + เปิด `setSwapBytes(true)` บน `LovyanGFX`
2. **Buzzer ดังค้าง:** วิเคราะห์พบเป็น Active-Low จึงปรับลอจิก `HIGH=ปิด, LOW=ดัง` และลดจังหวะเป็น 55 ms
3. **GPS ในอาคารจับไม่ได้:** เก็บ Last Known GPS ลง Flash/localStorage + เพิ่มปุ่ม `Use Phone GPS`
4. **ข้อจำกัด Web Bluetooth Background:** ใช้ Screen Wake Lock คงการเชื่อมต่อระหว่างใช้งาน

---

## Slide 11: Live Demo (สาธิตการทำงานจริง)
- **เช็กลิสต์ลำดับการเดโมหน้าห้อง (2–3 นาที):**
  1. โชว์หน้า Clock / Weather (กดปุ่มสลับหน้า) และปล่อย 10 วิ โชว์หน้า Sleep ตากระพริบ
  2. ส่งข้อความภาษาไทย + อิโมจิ + รูปภาพ จากเครื่อง A → ขึ้นจอเครื่อง B พร้อมเสียง Buzzer
  3. กด `Use Phone GPS` → อัปเดตสภาพอากาศจริงจาก OpenWeatherMap
  4. ปิดสวิตช์พวงกุญแจ (หรือเดินออกห่าง) → โชว์แจ้งเตือน Anti-Loss + กดเปิด Google Maps
- *(เตรียมวิดีโอเดโม GPS กลางแจ้งสำรองไว้ในสไลด์นี้ด้วยเผื่ออินเทอร์เน็ต/สัญญาณมีปัญหา)*

---

## Slide 12: สรุปผลและแนวทางพัฒนาต่อยอด (Conclusion & Future Work)
- **สรุปผลลัพธ์:** ได้ต้นแบบพวงกุญแจอัจฉริยะ 2 ชุดที่สื่อสารข้ามอินเทอร์เน็ต แสดงเวลา/อากาศ มีโหมด Sleep และป้องกันการสูญหายได้ครบตามเป้าหมาย
- **แนวทางต่อยอด (Future Work):**
  - พัฒนาเป็น **Native Android App (Foreground Service)** เพื่อให้เชื่อมต่อ BLE รับข้อความเบื้องหลังได้ตลอด 24 ชม. โดยไม่ต้องเปิดเว็บค้างไว้ (ใช้ Firmware เดิมได้ 100%)
  - เพิ่มระบบ Login (Firebase Auth) เพื่อรองรับผู้ใช้หลายคู่พร้อมกัน
- **Thank You & Q&A**
