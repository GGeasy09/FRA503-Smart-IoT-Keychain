import { initializeApp } from 'firebase/app';
import {
  getDatabase,
  ref,
  push,
  set,
  update,
  onChildAdded,
  query,
  limitToLast,
} from 'firebase/database';
import { FIREBASE_CONFIG } from './config.js';

export class CloudRelay {
  constructor({ onIncomingMessage, onStatusChange, onLog }) {
    this.onIncomingMessage = onIncomingMessage;
    this.onStatusChange = onStatusChange || (() => {});
    this.onLog = onLog || (() => {});

    this.db = null;
    this.myDeviceId = 'keychain-a';
    this._unsubscribeInbox = null;
    this._seenMsgIds = new Set();
  }

  get isReady() {
    return Boolean(this.db);
  }

  init(myDeviceId) {
    this.myDeviceId = myDeviceId;

    if (!FIREBASE_CONFIG.apiKey || !FIREBASE_CONFIG.databaseURL) {
      this.onStatusChange(false, 'No Config');
      this.onLog('ยังไม่ได้ตั้งค่า Firebase ใน webapp/.env');
      return false;
    }

    try {
      const app = initializeApp(FIREBASE_CONFIG);
      this.db = getDatabase(app);
      this.onStatusChange(true, 'Online');
      this.onLog('เชื่อมต่อ Firebase Realtime Database แล้ว');
      this.listenInbox(myDeviceId);
      return true;
    } catch (err) {
      this.onStatusChange(false, 'Error');
      this.onLog(`Firebase init error: ${err.message}`);
      return false;
    }
  }

  switchDevice(newDeviceId) {
    if (this.myDeviceId === newDeviceId) return;
    this.myDeviceId = newDeviceId;
    this._seenMsgIds.clear();
    if (this.db) {
      this.listenInbox(newDeviceId);
    }
  }

  getTargetDeviceId() {
    return this.myDeviceId === 'keychain-a' ? 'keychain-b' : 'keychain-a';
  }

  listenInbox(deviceId) {
    if (this._unsubscribeInbox) {
      this._unsubscribeInbox();
      this._unsubscribeInbox = null;
    }
    if (!this.db) return;

    const inboxQuery = query(ref(this.db, `inbox/${deviceId}`), limitToLast(10));
    const startedAt = Date.now();

    this._unsubscribeInbox = onChildAdded(inboxQuery, (snapshot) => {
      const msgId = snapshot.key;
      const msg = snapshot.val();
      if (!msg || this._seenMsgIds.has(msgId)) return;
      this._seenMsgIds.add(msgId);

      // Ignore old already-delivered messages from previous sessions
      if (msg.delivered) return;
      // Ignore stale messages older than 10 minutes on initial load
      if (msg.timestamp && startedAt - msg.timestamp > 10 * 60 * 1000) return;

      this.onLog(`ได้รับข้อความจาก Cloud (${msg.from || 'Friend'})`);
      if (this.onIncomingMessage) {
        this.onIncomingMessage(msgId, msg);
      }
    });

    this.onLog(`กำลังรับฟังกล่องข้อความ Cloud: /inbox/${deviceId}`);
  }

  async sendMessage({ type, from, text = '', imageDataUrl = '' }) {
    if (!this.db) throw new Error('Firebase ยังไม่ได้เชื่อมต่อ');

    const targetId = this.getTargetDeviceId();
    const inboxRef = ref(this.db, `inbox/${targetId}`);
    const newRef = push(inboxRef);

    await set(newRef, {
      from,
      fromDevice: this.myDeviceId,
      type,
      text,
      imageDataUrl,
      timestamp: Date.now(),
      delivered: false,
    });

    this.onLog(`ส่งผ่าน Cloud ไปยัง ${targetId} สำเร็จ`);
    return targetId;
  }

  async markDelivered(msgId) {
    if (!this.db || !msgId) return;
    try {
      await update(ref(this.db, `inbox/${this.myDeviceId}/${msgId}`), {
        delivered: true,
        deliveredAt: Date.now(),
      });
    } catch {
      // Non-critical update
    }
  }

  async updateDevicePresence({ online, gps = null }) {
    if (!this.db) return;
    const payload = {
      online,
      lastSeen: Date.now(),
    };
    if (gps && Number.isFinite(gps.lat) && Number.isFinite(gps.lng)) {
      payload.lastGps = {
        lat: gps.lat,
        lng: gps.lng,
        updatedAt: gps.updatedAt || Date.now(),
      };
    }
    try {
      await update(ref(this.db, `devices/${this.myDeviceId}`), payload);
    } catch {
      // Ignore transient offline error
    }
  }
}
