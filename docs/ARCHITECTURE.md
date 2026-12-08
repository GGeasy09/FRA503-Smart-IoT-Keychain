# สถาปัตยกรรมระบบ (System Architecture)

## 1. ภาพรวมการเชื่อมต่อ (End-to-End Architecture)

```mermaid
flowchart LR
    subgraph UserA ["ผู้ใช้งาน A"]
        KC_A["Keychain A<br/>(ESP32-S3 + LCD 1.9 + Button<br/>+ GPS NEO-6M + Buzzer)"]
        Phone_A["Android Chrome<br/>Web App A<br/>(Web Bluetooth)"]
        KC_A <-->|"BLE GATT"| Phone_A
    end

    subgraph Cloud ["Cloud Services"]
        FB[("Firebase Realtime Database<br/>+ Firebase Hosting (HTTPS)")]
        OWM["OpenWeatherMap API"]
    end

    subgraph UserB ["ผู้ใช้งาน B"]
        Phone_B["Android Chrome<br/>Web App B<br/>(Web Bluetooth)"]
        KC_B["Keychain B<br/>(ESP32-S3 + LCD 1.9 + Button<br/>+ GPS NEO-6M + Buzzer)"]
        Phone_B <-->|"BLE GATT"| KC_B
    end

    Phone_A <-->|"HTTPS / WSS"| FB
    Phone_B <-->|"HTTPS / WSS"| FB
    Phone_A <-->|"HTTPS REST"| OWM
    Phone_B <-->|"HTTPS REST"| OWM
```

---

## 2. การไหลของข้อมูลหลัก (Core Data Flows)

### A. ส่งข้อความ / อิโมจิ / รูปภาพ (A → B)
1. ผู้ใช้ A เปิด Web App A เลือกส่ง **ข้อความ**, **อิโมจิ**, หรือ **รูปภาพ** ไปยัง `deviceId = "keychain-b"`
   - *Tip:* สำหรับอิโมจิและข้อความภาษาไทย แนะนำให้ Web App วาดลง HTML5 `<canvas>` ขนาด `120×120` (หรือ `160×160`) แล้วแปลงเป็นรูปภาพ (หรือ base64/RGB565) ส่งผ่าน Firebase เพื่อให้ ESP32 แสดงผลได้สวยงามทั้งอิโมจิสีและภาษาไทย
2. Web App A เขียนข้อมูลลง Firebase Realtime Database ที่ path `/messages/keychain-b`
3. Web App B ซึ่งฟัง (listen) path `/messages/keychain-b` อยู่ ได้รับข้อมูลแบบเรียลไทม์
4. Web App B ส่งข้อมูลต่อให้ Keychain B ผ่าน **BLE GATT**:
   - ถ้าเป็นข้อความภาษาอังกฤษสั้นๆ → ส่งเข้า `CHAR_NOTIFICATION` (JSON)
   - ถ้าเป็นรูปภาพ/อิโมจิ/ข้อความไทยที่เรนเดอร์เป็นภาพ → แปลงเป็น RGB565 แล้วส่งแบบ Chunk เข้า `CHAR_IMAGE_DATA`
5. Keychain B รับข้อมูลครบ → สั่ง **Buzzer** ส่งเสียงเตือนทันที + แสดงผลบนหน้าจอ LCD → ผู้ใช้กด **ปุ่มภายนอก** เพื่อปิดและกลับสู่หน้าปกติ

### B. ซิงค์เวลาและสภาพอากาศ (Time & Weather Sync)
1. เมื่อ Web App เชื่อมต่อ BLE กับพวงกุญแจสำเร็จ:
   - Web App ส่ง Unix Timestamp + Timezone Offset เข้า `CHAR_TIME_SYNC` ทันที (ESP32 ตั้งเวลา RTC ภายใน)
2. GPS NEO-6M บนพวงกุญแจอ่านพิกัด `(lat, lng)` แล้วส่ง Notify กลับเข้า Web App ผ่าน `CHAR_GPS_DATA` ทุกๆ 10–15 วินาที
3. เมื่อ Web App ได้พิกัด GPS (ครั้งแรก หรือทุกๆ 10–15 นาที หรือเมื่อพิกัดเปลี่ยน > 1 กม.):
   - Web App เรียก **OpenWeatherMap Current Weather API** (`https://api.openweathermap.org/data/2.5/weather?lat={lat}&lon={lon}&units=metric&appid={KEY}`)
   - Web App แปลงผลลัพธ์เป็น JSON สั้นๆ (อุณหภูมิ, สภาพอากาศ, code ไอคอน, ชื่อเมือง) แล้วส่งกลับเข้าพวงกุญแจผ่าน `CHAR_WEATHER`

### C. แจ้งเตือนเมื่อสัญญาณ Bluetooth หลุด (Anti-Loss Flow)
1. ระหว่างที่เชื่อมต่ออยู่ Web App จะบันทึกพิกัด GPS ล่าสุดจาก `CHAR_GPS_DATA` ไว้ในหน่วยความจำและ `localStorage` ตลอดเวลา (พร้อม Timestamp)
2. เมื่อพวงกุญแจออกนอกระยะ BLE:
   - **ฝั่งสมาร์ทโฟน (Web App):** Event `gattserverdisconnected` ทำงานทันที → แสดง Banner/Modal แจ้งเตือน + ส่งเสียงเตือน/สั่น (`navigator.vibrate`) + แสดงพิกัดล่าสุดและปุ่มกดเปิด **Google Maps** (`https://www.google.com/maps?q={lat},{lng}`)
   - **ฝั่งพวงกุญแจ (ESP32-S3):** Callback `onDisconnect` ทำงานทันที → หน้าจอเปลี่ยนเป็นหน้า **BLE Disconnected Alert** + ส่งเสียง Buzzer เตือนสั้นๆ (สามารถกดปุ่มภายนอกเพื่อปิดเสียงเตือนได้)

---

## 3. โครงสร้างข้อมูลใน Firebase Realtime Database

ออกแบบให้เรียบง่าย ใช้งานกับพวงกุญแจ 2 ตัว (`keychain-a` และ `keychain-b`) และขยายเพิ่มได้:

```json
{
  "devices": {
    "keychain-a": {
      "name": "Keychain A",
      "online": true,
      "lastSeen": 1732500000000,
      "lastGps": {
        "lat": 13.6513,
        "lng": 100.4964,
        "updatedAt": 1732500000000
      }
    },
    "keychain-b": {
      "name": "Keychain B",
      "online": true,
      "lastSeen": 1732500000000,
      "lastGps": {
        "lat": 13.6520,
        "lng": 100.4970,
        "updatedAt": 1732500000000
      }
    }
  },
  "inbox": {
    "keychain-b": {
      "msg_001": {
        "from": "keychain-a",
        "type": "text | emoji | image",
        "text": "ถึงไหนแล้ว?",
        "emojiId": "heart",
        "imageBase64": "data:image/png;base64,...",
        "timestamp": 1732500123456,
        "delivered": false
      }
    }
  }
}
```

---

## 4. สถานะหน้าจอและการควบคุมด้วยปุ่มกดภายนอก (ESP32-S3 UI State Machine)

เนื่องจากเปลี่ยนเป็นจอ **1.9" Without Touch (170×320)** การควบคุมทั้งหมดจะใช้ **ปุ่มกดภายนอก (Push Button)** 1 ปุ่ม:

```mermaid
stateDiagram-v2
    [*] --> ClockScreen : Boot / Normal Mode
    ClockScreen --> WeatherScreen : กดสั้น (Short Press)
    WeatherScreen --> ClockScreen : กดสั้น (Short Press)

    ClockScreen --> NotificationOverlay : รับข้อความ/อิโมจิ/รูปใหม่ + Buzzer
    WeatherScreen --> NotificationOverlay : รับข้อความ/อิโมจิ/รูปใหม่ + Buzzer
    NotificationOverlay --> ClockScreen : กดสั้น (รับทราบ / ปิดแจ้งเตือน)

    ClockScreen --> DisconnectedScreen : BLE หลุด + Buzzer
    WeatherScreen --> DisconnectedScreen : BLE หลุด + Buzzer
    DisconnectedScreen --> ClockScreen : BLE ต่อกลับ หรือ กดสั้นเพื่อปิดหน้าเตือน

    ClockScreen --> NotificationOverlay : กดค้าง 1.5 วิ (ดูข้อความล่าสุดซ้ำ)
    WeatherScreen --> NotificationOverlay : กดค้าง 1.5 วิ (ดูข้อความล่าสุดซ้ำ)
```

### รายละเอียดหน้าจอ (170×320 px — แนวตั้ง หรือ 320×170 px — แนวนอน)
- **แถบสถานะด้านบน (Status Bar):** ไอคอน BLE (เขียว/แดง), ไอคอน GPS (Fix/Searching), % แบตเตอรี่ (จาก `BAT_ADC`)
- **หน้า 1 (Clock):** เวลาตัวใหญ่ (`HH:MM:SS`), วัน/เดือน/ปี, ชื่ออุปกรณ์
- **หน้า 2 (Weather):** ไอคอนสภาพอากาศ, อุณหภูมิ (`°C`), คำอธิบายสภาพอากาศ, ชื่อพื้นที่, ความชื้น/เวลาอัปเดตล่าสุด
- **หน้าแจ้งเตือน (Notification):** ชื่อผู้ส่ง + รูปภาพ/อิโมจิ หรือข้อความ + คำแนะนำ `"Press button to close"`
- **หน้า BLE หลุด (Disconnected):** ไอคอนเตือนสีแดง + ข้อความ `"BLE DISCONNECTED"` + พิกัด GPS ล่าสุด (ถ้ามี)
