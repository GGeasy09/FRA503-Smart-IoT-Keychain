import { BleClient } from './ble.js';
import { CloudRelay } from './firebase.js';
import { requestWakeLock, releaseWakeLock } from './wakelock.js';
import {
  PRESET_EMOJIS,
  renderEmojiCard,
  renderTextCard,
  renderLoadedImageCard,
  loadImageFromFile,
  canvasToRGB565,
  dataUrlToRGB565,
} from './canvas.js';
import { fetchWeatherForCoords } from './weather.js';
import {
  saveLastKnownGps,
  getLastKnownGps,
  buildGoogleMapsUrl,
  triggerAntiLossAlertFeedback,
} from './antiloss.js';

// --- DOM Elements ---
const deviceRole = document.getElementById('deviceRole');
const bleBadge = document.getElementById('bleBadge');
const cloudBadge = document.getElementById('cloudBadge');
const batBadge = document.getElementById('batBadge');
const gpsBadge = document.getElementById('gpsBadge');
const btnConnect = document.getElementById('btnConnect');
const btnDisconnect = document.getElementById('btnDisconnect');
const btnSyncTime = document.getElementById('btnSyncTime');
const btnRefreshWeather = document.getElementById('btnRefreshWeather');
const btnPhoneGps = document.getElementById('btnPhoneGps');
const btnFindMe = document.getElementById('btnFindMe');
const volButtons = document.querySelectorAll('.vol-btn');
const gpsCoords = document.getElementById('gpsCoords');
const gpsMapLink = document.getElementById('gpsMapLink');
const weatherSummary = document.getElementById('weatherSummary');

const inputText = document.getElementById('inputText');
const emojiGrid = document.getElementById('emojiGrid');
const emojiCaption = document.getElementById('emojiCaption');
const inputImageFile = document.getElementById('inputImageFile');
const imageCaption = document.getElementById('imageCaption');
const previewCanvas = document.getElementById('previewCanvas');
const senderName = document.getElementById('senderName');
const btnSendCloud = document.getElementById('btnSendCloud');
const btnSendLocal = document.getElementById('btnSendLocal');
const progressWrap = document.getElementById('progressWrap');
const progressBar = document.getElementById('progressBar');
const progressText = document.getElementById('progressText');

const logList = document.getElementById('logList');
const btnClearLog = document.getElementById('btnClearLog');

const antiLossModal = document.getElementById('antiLossModal');
const antiLossMsg = document.getElementById('antiLossMsg');
const antiLossCoords = document.getElementById('antiLossCoords');
const antiLossTime = document.getElementById('antiLossTime');
const antiLossMapBtn = document.getElementById('antiLossMapBtn');
const btnCloseAntiLoss = document.getElementById('btnCloseAntiLoss');

// --- App State ---
let activeTab = 'text';
let selectedEmoji = PRESET_EMOJIS[0];
let loadedImageEl = null;
let currentGps = getLastKnownGps();
let loggedGpsCheckThisSession = false;
let lastGpsFixState = null;       // null = unknown yet, true = fixed, false = searching/lost
let gpsSearchStartMs = null;      // Stopwatch start when waiting for GPS fix
let gpsFixedAtMs = null;          // Timestamp when GPS fix was acquired
const pendingCloudQueue = [];

// Restore saved role & buzzer volume (30=เบา, 60=ปานกลาง, 100=ดัง)
const savedRole = localStorage.getItem('smart_keychain_role');
if (savedRole === 'keychain-a' || savedRole === 'keychain-b') {
  deviceRole.value = savedRole;
}
let selectedVolume = Number(localStorage.getItem('smart_keychain_vol'));
if (![30, 60, 100].includes(selectedVolume)) {
  selectedVolume = 60;
}
function updateVolButtonsUi() {
  volButtons.forEach((btn) => {
    btn.classList.toggle('active', Number(btn.dataset.vol) === selectedVolume);
  });
}
updateVolButtonsUi();

function addLog(msg) {
  const time = new Date().toLocaleTimeString('th-TH');
  const row = document.createElement('div');
  row.textContent = `[${time}] ${msg}`;
  logList.prepend(row);
}

function updateCloudSendLabel() {
  const target = deviceRole.value === 'keychain-a' ? 'Keychain B' : 'Keychain A';
  btnSendCloud.textContent = `ส่งไป ${target} (Cloud)`;
}

function updateGpsUi(lat, lng, liveFix) {
  if (!Number.isFinite(lat) || !Number.isFinite(lng) || (lat === 0 && lng === 0)) {
    return;
  }
  currentGps = { lat, lng, updatedAt: Date.now() };
  saveLastKnownGps(lat, lng);

  gpsCoords.textContent = `${lat.toFixed(5)}, ${lng.toFixed(5)}`;
  gpsMapLink.href = buildGoogleMapsUrl(lat, lng);
  gpsMapLink.hidden = false;

  gpsBadge.textContent = liveFix ? 'GPS: Fix' : 'GPS: Last Known';
  gpsBadge.className = `badge ${liveFix ? 'badge-on' : 'badge-warn'}`;

  cloud.updateDevicePresence({ online: ble.isConnected, gps: currentGps });
}

async function syncWeather(force = false) {
  if (!currentGps) {
    addLog('ยังไม่มีพิกัด GPS (กด Use Phone GPS เพื่อดึงพิกัดจากมือถือได้เลย)');
    return;
  }
  try {
    const w = await fetchWeatherForCoords(currentGps.lat, currentGps.lng, { force });
    if (!w) return;
    weatherSummary.textContent = `${w.temp.toFixed(1)}°C • ${w.cond} (${w.city})`;
    if (ble.isConnected) {
      await ble.sendWeather(w);
    }
  } catch (err) {
    addLog(`ดึงสภาพอากาศไม่สำเร็จ: ${err.message}`);
  }
}

function showAntiLossModal(deviceName) {
  const last = currentGps || getLastKnownGps();
  antiLossMsg.textContent = `การเชื่อมต่อกับ ${deviceName || 'SmartKeychain'} ขาดหายไป`;

  if (last) {
    antiLossCoords.textContent = `${last.lat.toFixed(5)}, ${last.lng.toFixed(5)}`;
    antiLossTime.textContent = new Date(last.updatedAt).toLocaleString('th-TH');
    antiLossMapBtn.href = buildGoogleMapsUrl(last.lat, last.lng);
    antiLossMapBtn.hidden = false;
  } else {
    antiLossCoords.textContent = 'ยังไม่มีพิกัด GPS ที่บันทึกไว้';
    antiLossTime.textContent = '-';
    antiLossMapBtn.hidden = true;
  }

  antiLossModal.hidden = false;
  triggerAntiLossAlertFeedback();
}

async function deliverCloudMsgToBle(msgId, msg) {
  if (!ble.isConnected) {
    pendingCloudQueue.push({ msgId, msg });
    addLog('ยังไม่ได้ต่อ BLE — เก็บข้อความจาก Cloud ไว้รอส่งเมื่อต่อพวงกุญแจ');
    return;
  }

  try {
    if (msg.imageDataUrl) {
      progressWrap.hidden = false;
      progressBar.style.width = '0%';
      progressText.textContent = `รับภาพจาก ${msg.from || 'Friend'}...`;
      const { bytes, width, height } = await dataUrlToRGB565(msg.imageDataUrl);
      await ble.sendImageRGB565({
        rgb565Bytes: bytes,
        width,
        height,
        from: msg.from || 'Friend',
        beep: 1,
        onProgress: (pct) => {
          progressBar.style.width = `${pct}%`;
          progressText.textContent = `ส่งต่อเข้าพวงกุญแจ ${pct}%`;
        },
      });
    } else {
      await ble.sendNotify({
        type: msg.type === 'emoji' ? 'emoji' : 'text',
        from: msg.from || 'Friend',
        msg: msg.text || '',
        beep: 1,
      });
    }

    await cloud.markDelivered(msgId);
    addLog(`ส่งต่อข้อความจาก ${msg.from || 'Friend'} ขึ้นจอพวงกุญแจแล้ว!`);
  } catch (err) {
    addLog(`ส่งต่อข้อความ Cloud เข้า BLE ไม่สำเร็จ: ${err.message}`);
  } finally {
    setTimeout(() => {
      progressWrap.hidden = true;
      progressText.textContent = '';
    }, 1500);
  }
}

async function flushPendingCloudQueue() {
  while (pendingCloudQueue.length > 0 && ble.isConnected) {
    const item = pendingCloudQueue.shift();
    await deliverCloudMsgToBle(item.msgId, item.msg);
  }
}

// --- Cloud Relay (Firebase Realtime Database) ---
const cloud = new CloudRelay({
  onLog: addLog,
  onStatusChange: (ok, label) => {
    cloudBadge.textContent = `Cloud: ${label}`;
    cloudBadge.className = `badge ${ok ? 'badge-on' : 'badge-off'}`;
    btnSendCloud.disabled = !ok;
  },
  onIncomingMessage: (msgId, msg) => {
    deliverCloudMsgToBle(msgId, msg);
  },
});

// --- BLE Client ---
const ble = new BleClient({
  onLog: addLog,
  onConnect: async ({ deviceName }) => {
    loggedGpsCheckThisSession = false;
    lastGpsFixState = null;
    gpsSearchStartMs = null;
    gpsFixedAtMs = null;
    bleBadge.textContent = `BLE: ${deviceName || 'Connected'}`;
    bleBadge.className = 'badge badge-on';
    btnConnect.hidden = true;
    btnDisconnect.hidden = false;
    btnSyncTime.disabled = false;
    btnRefreshWeather.disabled = false;
    btnFindMe.disabled = false;
    btnSendLocal.disabled = false;
    antiLossModal.hidden = true;

    // Sync saved buzzer volume right after connecting
    await ble.sendVolume(selectedVolume);

    const locked = await requestWakeLock();
    if (locked) addLog('เปิด Screen Wake Lock กันจอดับแล้ว');

    cloud.updateDevicePresence({ online: true, gps: currentGps });

    if (currentGps) {
      await syncWeather(true);
    }
    await flushPendingCloudQueue();
  },
  onDisconnect: async ({ unexpected, deviceName }) => {
    bleBadge.textContent = 'BLE: Disconnected';
    bleBadge.className = 'badge badge-off';
    btnConnect.hidden = false;
    btnDisconnect.hidden = true;
    btnSyncTime.disabled = true;
    btnRefreshWeather.disabled = true;
    btnFindMe.disabled = true;
    btnSendLocal.disabled = true;

    await releaseWakeLock();
    cloud.updateDevicePresence({ online: false, gps: currentGps });

    if (unexpected) {
      showAntiLossModal(deviceName);
    }
  },
  onGpsData: (data) => {
    if (typeof data.bat === 'number') {
      batBadge.textContent = `BAT: ${data.bat}%`;
      batBadge.className = `badge ${data.bat > 20 ? 'badge-on' : 'badge-off'}`;
    }

    const isFix = Boolean(data.fix);
    const sats = Number(data.sats) || 0;
    const hasRx = typeof data.rx === 'number';
    const now = Date.now();

    // 1) One-time GPS hardware diagnostic log right after BLE connects
    if (!loggedGpsCheckThisSession && hasRx) {
      loggedGpsCheckThisSession = true;
      if (data.rx > 0 && isFix) {
        lastGpsFixState = true;
        gpsFixedAtMs = now;
        addLog(`✅ ต่อสาย GPS ถูกต้อง (${data.rx} bytes) | 🛰️ จับดาวเทียมอยู่แล้ว (${sats} ดวง)`);
      } else if (data.rx > 0) {
        lastGpsFixState = false;
        gpsSearchStartMs = now;
        addLog(`✅ ต่อสาย GPS ถูกต้อง! (${data.rx} bytes) — ⏱️ เริ่มจับเวลารอสัญญาณ GPS... (${sats} ดวง)`);
      } else {
        lastGpsFixState = false;
        addLog(`❌ GPS อ่านค่าไม่ได้ (rx=0 bytes) — เช็กสาย TX/RX หรือไฟเลี้ยง VCC→VSYS`);
      }
    } else if (lastGpsFixState !== null) {
      // 2) Detect GPS Fix acquired (false -> true)
      if (!lastGpsFixState && isFix) {
        lastGpsFixState = true;
        gpsFixedAtMs = now;
        const elapsedText = gpsSearchStartMs
          ? ` ใช้เวลา ${((now - gpsSearchStartMs) / 1000).toFixed(1)} วินาที`
          : '';
        gpsSearchStartMs = null;
        addLog(`🛰️ จับสัญญาณ GPS สำเร็จ!${elapsedText} (ดาวเทียม ${sats} ดวง | ${Number(data.lat).toFixed(5)}, ${Number(data.lng).toFixed(5)})`);
      }
      // 3) Detect GPS Lost (true -> false, e.g. walking indoors)
      else if (lastGpsFixState && !isFix) {
        lastGpsFixState = false;
        const heldText = gpsFixedAtMs
          ? ` (จับได้ต่อเนื่อง ${((now - gpsFixedAtMs) / 1000).toFixed(1)} วิ)`
          : '';
        gpsFixedAtMs = null;
        gpsSearchStartMs = now;
        addLog(`⚠️ สัญญาณ GPS หลุด!${heldText} — ⏱️ เริ่มจับเวลารอจับสัญญาณใหม่... (ดาวเทียม ${sats} ดวง)`);
        gpsBadge.textContent = `GPS: Lost (${sats} ดวง)`;
        gpsBadge.className = 'badge badge-warn';
      }
    }

    // Update badge while searching if not fixed
    if (!isFix && hasRx && data.rx > 0 && lastGpsFixState === false) {
      gpsBadge.textContent = `GPS: หาสัญญาณ (${sats} ดวง)`;
      gpsBadge.className = 'badge badge-warn';
    }

    if (data.lat && data.lng && (data.lat !== 0 || data.lng !== 0)) {
      updateGpsUi(data.lat, data.lng, isFix);
      if (isFix) {
        gpsBadge.textContent = `GPS: Fix (${sats} ดวง)`;
      }
      syncWeather(false);
    }
  },
});

// --- Preview Rendering ---
function refreshPreview() {
  const from = senderName.value.trim() || 'Friend';
  if (activeTab === 'text') {
    renderTextCard(previewCanvas, inputText.value || 'สวัสดี FIBO!', from);
  } else if (activeTab === 'emoji') {
    renderEmojiCard(previewCanvas, selectedEmoji, emojiCaption.value, from);
  } else if (activeTab === 'image') {
    renderLoadedImageCard(previewCanvas, loadedImageEl, imageCaption.value, from);
  }
}

// --- Init Emoji Grid ---
PRESET_EMOJIS.forEach((em, idx) => {
  const btn = document.createElement('button');
  btn.type = 'button';
  btn.className = `emoji-btn ${idx === 0 ? 'selected' : ''}`;
  btn.textContent = em;
  btn.addEventListener('click', () => {
    emojiGrid.querySelectorAll('.emoji-btn').forEach((b) => b.classList.remove('selected'));
    btn.classList.add('selected');
    selectedEmoji = em;
    refreshPreview();
  });
  emojiGrid.appendChild(btn);
});

// --- Tabs & Role Switch ---
document.querySelectorAll('.tab').forEach((tabBtn) => {
  tabBtn.addEventListener('click', () => {
    activeTab = tabBtn.dataset.tab;
    document.querySelectorAll('.tab').forEach((t) => t.classList.toggle('active', t === tabBtn));
    document.querySelectorAll('.tab-panel').forEach((p) => {
      p.classList.toggle('active', p.id === `tab-${activeTab}`);
    });
    refreshPreview();
  });
});

deviceRole.addEventListener('change', () => {
  localStorage.setItem('smart_keychain_role', deviceRole.value);
  cloud.switchDevice(deviceRole.value);
  updateCloudSendLabel();
});

inputText.addEventListener('input', refreshPreview);
emojiCaption.addEventListener('input', refreshPreview);
imageCaption.addEventListener('input', refreshPreview);
senderName.addEventListener('input', refreshPreview);

inputImageFile.addEventListener('change', async (ev) => {
  const file = ev.target.files?.[0];
  if (!file) return;
  try {
    loadedImageEl = await loadImageFromFile(file);
    refreshPreview();
    addLog(`เตรียมรูปภาพ "${file.name}" พร้อมส่ง`);
  } catch (err) {
    addLog(`โหลดรูปไม่สำเร็จ: ${err.message}`);
  }
});

// --- Button Handlers ---
btnConnect.addEventListener('click', async () => {
  try {
    await ble.connect();
  } catch (err) {
    addLog(`เชื่อมต่อ BLE ไม่สำเร็จ: ${err.message}`);
  }
});

btnDisconnect.addEventListener('click', () => ble.disconnect());
btnSyncTime.addEventListener('click', () => ble.sendTimeSync());
btnRefreshWeather.addEventListener('click', () => syncWeather(true));

btnFindMe.addEventListener('click', async () => {
  if (!ble.isConnected) return;
  try {
    await ble.sendFindMe();
  } catch (err) {
    addLog(`ส่งเสียงค้นหาไม่สำเร็จ: ${err.message}`);
  }
});

volButtons.forEach((btn) => {
  btn.addEventListener('click', async () => {
    selectedVolume = Number(btn.dataset.vol);
    localStorage.setItem('smart_keychain_vol', String(selectedVolume));
    updateVolButtonsUi();
    if (ble.isConnected) {
      try {
        await ble.sendVolume(selectedVolume);
      } catch (err) {
        addLog(`ปรับความดังไม่สำเร็จ: ${err.message}`);
      }
    }
  });
});

btnPhoneGps.addEventListener('click', () => {
  if (!('geolocation' in navigator)) {
    addLog('เบราว์เซอร์นี้ไม่รองรับ Geolocation');
    return;
  }
  btnPhoneGps.disabled = true;
  addLog('กำลังดึงพิกัด GPS จากสมาร์ทโฟน...');
  navigator.geolocation.getCurrentPosition(
    async (pos) => {
      const { latitude, longitude } = pos.coords;
      updateGpsUi(latitude, longitude, true);
      addLog(`ได้พิกัดจากมือถือ: ${latitude.toFixed(5)}, ${longitude.toFixed(5)}`);
      await syncWeather(true);
      btnPhoneGps.disabled = false;
    },
    (err) => {
      addLog(`ดึงพิกัดจากมือถือไม่สำเร็จ: ${err.message}`);
      btnPhoneGps.disabled = false;
    },
    { enableHighAccuracy: true, timeout: 10000, maximumAge: 30000 }
  );
});

btnSendCloud.addEventListener('click', async () => {
  if (!cloud.isReady) return;
  const from = senderName.value.trim() || deviceRole.value;
  btnSendCloud.disabled = true;

  try {
    if (activeTab === 'image' && !loadedImageEl) {
      addLog('กรุณาเลือกรูปภาพก่อนส่ง');
      return;
    }
    refreshPreview();
    const imageDataUrl = previewCanvas.toDataURL('image/png');
    const caption = activeTab === 'text'
      ? inputText.value.trim()
      : (activeTab === 'emoji' ? emojiCaption.value.trim() : imageCaption.value.trim());
    await cloud.sendMessage({
      type: activeTab,
      from,
      text: caption,
      imageDataUrl,
    });
  } catch (err) {
    addLog(`ส่งผ่าน Cloud ไม่สำเร็จ: ${err.message}`);
  } finally {
    btnSendCloud.disabled = !cloud.isReady;
  }
});

btnSendLocal.addEventListener('click', async () => {
  if (!ble.isConnected) return;
  const from = senderName.value.trim() || 'Friend';

  btnSendLocal.disabled = true;
  progressWrap.hidden = false;
  progressBar.style.width = '0%';
  progressText.textContent = 'กำลังส่ง...';

  try {
    if (activeTab === 'image' && !loadedImageEl) {
      addLog('กรุณาเลือกรูปภาพก่อนส่ง');
      return;
    }
    refreshPreview();
    const { bytes, width, height } = canvasToRGB565(previewCanvas);
    await ble.sendImageRGB565({
      rgb565Bytes: bytes,
      width,
      height,
      from,
      beep: 1,
      onProgress: (pct) => {
        progressBar.style.width = `${pct}%`;
        progressText.textContent = `กำลังส่งภาพ ${pct}%`;
      },
    });
    progressText.textContent = 'ส่งขึ้นจอสำเร็จ!';
  } catch (err) {
    addLog(`ส่งข้อมูลไม่สำเร็จ: ${err.message}`);
    progressText.textContent = 'ส่งไม่สำเร็จ';
  } finally {
    btnSendLocal.disabled = !ble.isConnected;
    setTimeout(() => {
      progressWrap.hidden = true;
      progressText.textContent = '';
    }, 1800);
  }
});

btnCloseAntiLoss.addEventListener('click', () => {
  antiLossModal.hidden = true;
});

btnClearLog.addEventListener('click', () => {
  logList.innerHTML = '';
});

// --- Initial UI Boot ---
if (currentGps) {
  updateGpsUi(currentGps.lat, currentGps.lng, false);
}
updateCloudSendLabel();
refreshPreview();
cloud.init(deviceRole.value);
addLog('พร้อมใช้งาน — กด Connect Keychain (BLE) เพื่อเชื่อมต่อ');
