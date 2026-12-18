import { BLE_UUIDS, BLE_CHUNK_SIZE } from './config.js';

const encoder = new TextEncoder();
const decoder = new TextDecoder();

export class BleClient {
  constructor({ onConnect, onDisconnect, onGpsData, onLog }) {
    this.onConnect = onConnect;
    this.onDisconnect = onDisconnect;
    this.onGpsData = onGpsData;
    this.onLog = onLog || (() => {});

    this.device = null;
    this.server = null;
    this.chars = {};
    this.manualDisconnect = false;
    this._writeQueue = Promise.resolve();
  }

  get isConnected() {
    return Boolean(this.device && this.device.gatt && this.device.gatt.connected);
  }

  // Serialize all GATT writes to prevent "GATT operation already in progress"
  _enqueue(task) {
    this._writeQueue = this._writeQueue.then(task, task);
    return this._writeQueue;
  }

  async connect() {
    if (!navigator.bluetooth) {
      throw new Error('เบราว์เซอร์นี้ไม่รองรับ Web Bluetooth (กรุณาใช้ Android Chrome ผ่าน HTTPS)');
    }

    this.manualDisconnect = false;
    this.onLog('กำลังสแกนหา SmartKeychain...');

    this.device = await navigator.bluetooth.requestDevice({
      filters: [{ services: [BLE_UUIDS.SERVICE] }],
      optionalServices: [BLE_UUIDS.SERVICE],
    });

    this.device.addEventListener('gattserverdisconnected', () => {
      const unexpected = !this.manualDisconnect;
      this.onLog(unexpected ? 'สัญญาณ BLE หลุดโดยไม่คาดคิด!' : 'ตัดการเชื่อมต่อ BLE แล้ว');
      this.chars = {};
      if (this.onDisconnect) this.onDisconnect({ unexpected, deviceName: this.device?.name });
    });

    this.server = await this.device.gatt.connect();
    const service = await this.server.getPrimaryService(BLE_UUIDS.SERVICE);

    this.chars.time    = await service.getCharacteristic(BLE_UUIDS.TIME_SYNC);
    this.chars.weather = await service.getCharacteristic(BLE_UUIDS.WEATHER);
    this.chars.notify  = await service.getCharacteristic(BLE_UUIDS.NOTIFY);
    this.chars.imgCtrl = await service.getCharacteristic(BLE_UUIDS.IMAGE_CTRL);
    this.chars.imgData = await service.getCharacteristic(BLE_UUIDS.IMAGE_DATA);
    this.chars.gps     = await service.getCharacteristic(BLE_UUIDS.GPS_DATA);

    // Subscribe to GPS + Battery notifications
    await this.chars.gps.startNotifications();
    this.chars.gps.addEventListener('characteristicvaluechanged', (ev) => {
      try {
        const text = decoder.decode(ev.target.value);
        const data = JSON.parse(text);
        if (this.onGpsData) this.onGpsData(data);
      } catch (err) {
        this.onLog(`GPS JSON parse error: ${err.message}`);
      }
    });

    // Read initial GPS/battery value once
    try {
      const initVal = await this.chars.gps.readValue();
      const data = JSON.parse(decoder.decode(initVal));
      if (this.onGpsData) this.onGpsData(data);
    } catch {
      // Optional initial read
    }

    this.onLog(`เชื่อมต่อ ${this.device.name || 'SmartKeychain'} สำเร็จ`);
    if (this.onConnect) this.onConnect({ deviceName: this.device.name });

    // Auto-sync clock immediately upon connection
    await this.sendTimeSync();
  }

  disconnect() {
    this.manualDisconnect = true;
    if (this.device && this.device.gatt && this.device.gatt.connected) {
      this.device.gatt.disconnect();
    }
  }

  async sendTimeSync() {
    if (!this.isConnected || !this.chars.time) return;
    const epoch = Math.floor(Date.now() / 1000);
    const tz = -new Date().getTimezoneOffset() * 60; // Thailand = +25200
    const payload = JSON.stringify({ epoch, tz });
    await this._enqueue(() => this.chars.time.writeValue(encoder.encode(payload)));
    this.onLog(`ซิงค์เวลาเรียบร้อย (${new Date().toLocaleTimeString('th-TH')})`);
  }

  async sendWeather(weather) {
    if (!this.isConnected || !this.chars.weather) return;
    const payload = JSON.stringify({
      temp: Number(weather.temp.toFixed(1)),
      hum: Math.round(weather.hum),
      cond: String(weather.cond).slice(0, 20),
      icon: String(weather.icon).slice(0, 4),
      city: String(weather.city).slice(0, 28),
    });
    await this._enqueue(() => this.chars.weather.writeValue(encoder.encode(payload)));
    this.onLog(`ส่งสภาพอากาศเข้าพวงกุญแจแล้ว (${weather.temp.toFixed(1)}°C, ${weather.cond})`);
  }

  async sendNotify({ type = 'text', from = 'Friend', msg = '', id = 'heart', beep = 1 }) {
    if (!this.isConnected || !this.chars.notify) return;
    const payload = JSON.stringify({ type, from, msg, id, beep });
    await this._enqueue(() => this.chars.notify.writeValue(encoder.encode(payload)));
    this.onLog(`ส่งแจ้งเตือน (${type}) เข้าพวงกุญแจแล้ว`);
  }

  async sendFindMe() {
    if (!this.isConnected || !this.chars.notify) return;
    const payload = JSON.stringify({ type: 'find' });
    await this._enqueue(() => this.chars.notify.writeValue(encoder.encode(payload)));
    this.onLog('ส่งสัญญาณเสียงค้นหาพวงกุญแจแล้ว!');
  }

  async sendVolume(vol) {
    if (!this.isConnected || !this.chars.notify) return;
    const clamped = Math.max(0, Math.min(100, Math.round(Number(vol) || 0)));
    const label = clamped <= 35 ? 'เบา' : (clamped <= 75 ? 'ปานกลาง' : 'ดัง');
    const payload = JSON.stringify({ type: 'volume', vol: clamped });
    await this._enqueue(() => this.chars.notify.writeValue(encoder.encode(payload)));
    this.onLog(`ปรับระดับเสียง Buzzer เป็น: ${label}`);
  }

  async sendImageRGB565({ rgb565Bytes, width, height, from = 'Friend', beep = 1, onProgress }) {
    if (!this.isConnected || !this.chars.imgCtrl || !this.chars.imgData) return;

    await this._enqueue(async () => {
      const startCmd = JSON.stringify({
        cmd: 'start',
        w: width,
        h: height,
        size: rgb565Bytes.byteLength,
        from: String(from).slice(0, 20),
        beep,
      });
      await this.chars.imgCtrl.writeValue(encoder.encode(startCmd));

      const total = rgb565Bytes.byteLength;
      let offset = 0;
      let packetIdx = 0;

      while (offset < total) {
        const end = Math.min(offset + BLE_CHUNK_SIZE, total);
        const chunk = rgb565Bytes.subarray(offset, end);

        if (this.chars.imgData.writeValueWithoutResponse) {
          await this.chars.imgData.writeValueWithoutResponse(chunk);
        } else {
          await this.chars.imgData.writeValue(chunk);
        }

        offset = end;
        packetIdx++;

        if (onProgress) onProgress(Math.round((offset / total) * 100));

        // Pace packets lightly every 8 chunks to prevent Android/ESP32 BLE buffer overflow
        if (packetIdx % 8 === 0) {
          await new Promise((r) => setTimeout(r, 12));
        }
      }

      await new Promise((r) => setTimeout(r, 30));
      await this.chars.imgCtrl.writeValue(encoder.encode(JSON.stringify({ cmd: 'end' })));
    });

    this.onLog(`ส่งภาพ RGB565 (${width}×${height}) สำเร็จ`);
  }
}
