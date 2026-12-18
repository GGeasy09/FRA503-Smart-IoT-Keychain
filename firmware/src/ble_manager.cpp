#include "ble_manager.h"
#include "ble_uuids.h"
#include <ArduinoJson.h>

static constexpr size_t MAX_IMAGE_BYTES = 320 * 146 * 2; // 93,440 bytes (supports wide 300x112 & 136x136)

class ServerCallbacks : public NimBLEServerCallbacks {
public:
  explicit ServerCallbacks(BleManager* mgr) : _mgr(mgr) {}

  void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override {
    Serial.printf("[BLE] Connected: %s (MTU=%u)\n",
                  connInfo.getAddress().toString().c_str(),
                  pServer->getPeerMTU(connInfo.getConnHandle()));
    _mgr->handleConnect();
  }

  void onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) override {
    Serial.printf("[BLE] Disconnected (reason=%d)\n", reason);
    _mgr->handleDisconnect();
  }

  void onMTUChange(uint16_t MTU, NimBLEConnInfo& connInfo) override {
    Serial.printf("[BLE] MTU updated to %u\n", MTU);
  }

private:
  BleManager* _mgr;
};

class CharCallbacks : public NimBLECharacteristicCallbacks {
public:
  explicit CharCallbacks(BleManager* mgr) : _mgr(mgr) {}

  void onWrite(NimBLECharacteristic* pChar, NimBLEConnInfo& connInfo) override {
    std::string uuid = pChar->getUUID().toString();
    NimBLEAttValue val = pChar->getValue();

    if (uuid == CHAR_TIME_SYNC_UUID) {
      _mgr->handleTimeWrite(std::string(reinterpret_cast<const char*>(val.data()), val.size()));
    } else if (uuid == CHAR_WEATHER_UUID) {
      _mgr->handleWeatherWrite(std::string(reinterpret_cast<const char*>(val.data()), val.size()));
    } else if (uuid == CHAR_NOTIFY_UUID) {
      _mgr->handleNotifyWrite(std::string(reinterpret_cast<const char*>(val.data()), val.size()));
    } else if (uuid == CHAR_IMAGE_CTRL_UUID) {
      _mgr->handleImageCtrlWrite(std::string(reinterpret_cast<const char*>(val.data()), val.size()));
    } else if (uuid == CHAR_IMAGE_DATA_UUID) {
      _mgr->handleImageDataWrite(val.data(), val.size());
    }
  }

private:
  BleManager* _mgr;
};

void BleManager::begin() {
  NimBLEDevice::init(BLE_DEVICE_NAME);
  NimBLEDevice::setMTU(512);
  NimBLEDevice::setPower(ESP_PWR_LVL_P9); // Strongest TX power for stable keychain range

  _server = NimBLEDevice::createServer();
  _server->setCallbacks(new ServerCallbacks(this));
  _server->advertiseOnDisconnect(true);

  NimBLEService* service = _server->createService(BLE_SERVICE_UUID);
  auto* charCb = new CharCallbacks(this);

  _charTime = service->createCharacteristic(
    CHAR_TIME_SYNC_UUID, NIMBLE_PROPERTY::WRITE);
  _charTime->setCallbacks(charCb);

  _charWeather = service->createCharacteristic(
    CHAR_WEATHER_UUID, NIMBLE_PROPERTY::WRITE);
  _charWeather->setCallbacks(charCb);

  _charNotify = service->createCharacteristic(
    CHAR_NOTIFY_UUID, NIMBLE_PROPERTY::WRITE);
  _charNotify->setCallbacks(charCb);

  _charImgCtrl = service->createCharacteristic(
    CHAR_IMAGE_CTRL_UUID, NIMBLE_PROPERTY::WRITE);
  _charImgCtrl->setCallbacks(charCb);

  _charImgData = service->createCharacteristic(
    CHAR_IMAGE_DATA_UUID, NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::WRITE);
  _charImgData->setCallbacks(charCb);

  _charGps = service->createCharacteristic(
    CHAR_GPS_DATA_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  _charGps->setValue("{\"fix\":false,\"lat\":0,\"lng\":0,\"sats\":0,\"bat\":100}");

  service->start();

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(BLE_SERVICE_UUID);
  adv->setName(BLE_DEVICE_NAME);
  adv->enableScanResponse(true);
  adv->start();

  Serial.printf("[BLE] Advertising as '%s'\n", BLE_DEVICE_NAME);
}

void BleManager::handleConnect() {
  portENTER_CRITICAL(&_mux);
  _connected = true;
  _pending.connectedChanged = true;
  _pending.isConnected = true;
  portEXIT_CRITICAL(&_mux);
}

void BleManager::handleDisconnect() {
  portENTER_CRITICAL(&_mux);
  _connected = false;
  _pending.connectedChanged = true;
  _pending.isConnected = false;
  // Abort any in-progress image transfer
  _rxImgActive = false;
  portEXIT_CRITICAL(&_mux);
}

void BleManager::handleTimeWrite(const std::string& val) {
  JsonDocument doc;
  if (deserializeJson(doc, val) != DeserializationError::Ok) {
    Serial.println("[BLE] Invalid TIME_SYNC JSON");
    return;
  }
  time_t epoch = doc["epoch"] | 0;
  int32_t tz   = doc["tz"] | 25200;
  if (epoch < 1700000000) return;

  portENTER_CRITICAL(&_mux);
  _pending.hasTimeSync = true;
  _pending.epochUtc = epoch;
  _pending.tzOffsetSec = tz;
  portEXIT_CRITICAL(&_mux);
}

void BleManager::handleWeatherWrite(const std::string& val) {
  JsonDocument doc;
  if (deserializeJson(doc, val) != DeserializationError::Ok) {
    Serial.println("[BLE] Invalid WEATHER JSON");
    return;
  }

  WeatherData w;
  w.valid = true;
  w.tempC = doc["temp"] | 0.0f;
  w.humidity = doc["hum"] | 0;
  strncpy(w.condition, doc["cond"] | "Clear", sizeof(w.condition) - 1);
  strncpy(w.icon, doc["icon"] | "01d", sizeof(w.icon) - 1);
  strncpy(w.city, doc["city"] | "Unknown", sizeof(w.city) - 1);
  w.updatedAtMs = millis();

  portENTER_CRITICAL(&_mux);
  _pending.hasWeather = true;
  _pending.weather = w;
  portEXIT_CRITICAL(&_mux);
}

void BleManager::handleNotifyWrite(const std::string& val) {
  JsonDocument doc;
  if (deserializeJson(doc, val) != DeserializationError::Ok) {
    Serial.println("[BLE] Invalid NOTIFY JSON");
    return;
  }

  const char* typeStr = doc["type"] | "text";

  // Find-Me beep command (does not overwrite screen notification)
  if (strcmp(typeStr, "find") == 0) {
    portENTER_CRITICAL(&_mux);
    _pending.hasFindMe = true;
    portEXIT_CRITICAL(&_mux);
    return;
  }

  // Buzzer volume command (0..100%)
  if (strcmp(typeStr, "volume") == 0) {
    int vol = doc["vol"] | 80;
    if (vol < 0) vol = 0;
    if (vol > 100) vol = 100;
    portENTER_CRITICAL(&_mux);
    _pending.hasVolume = true;
    _pending.volumePercent = static_cast<uint8_t>(vol);
    portEXIT_CRITICAL(&_mux);
    return;
  }

  NotificationData n;
  n.hasData = true;
  strncpy(n.from, doc["from"] | "Friend", sizeof(n.from) - 1);

  if (strcmp(typeStr, "emoji") == 0) {
    n.type = NotificationType::EMOJI;
    strncpy(n.emojiId, doc["id"] | "smile", sizeof(n.emojiId) - 1);
  } else {
    n.type = NotificationType::TEXT;
    strncpy(n.text, doc["msg"] | "", sizeof(n.text) - 1);
  }
  int beep = doc["beep"] | 1;

  portENTER_CRITICAL(&_mux);
  // Preserve any existing imageBuf pointer cleanup in main loop
  _pending.hasNotif = true;
  _pending.notif = n;
  _pending.beepCount = beep;
  portEXIT_CRITICAL(&_mux);
}

void BleManager::handleImageCtrlWrite(const std::string& val) {
  JsonDocument doc;
  if (deserializeJson(doc, val) != DeserializationError::Ok) {
    Serial.println("[BLE] Invalid IMAGE_CTRL JSON");
    return;
  }

  const char* cmd = doc["cmd"] | "";
  if (strcmp(cmd, "start") == 0) {
    uint16_t w = doc["w"] | 0;
    uint16_t h = doc["h"] | 0;
    size_t size = doc["size"] | 0;

    if (w == 0 || h == 0 || size == 0 || size > MAX_IMAGE_BYTES || size != static_cast<size_t>(w) * h * 2) {
      Serial.printf("[BLE] Invalid image dimensions: %ux%u (%u bytes)\n", w, h, static_cast<unsigned>(size));
      return;
    }

    if (_rxImgBuf != nullptr) {
      free(_rxImgBuf);
      _rxImgBuf = nullptr;
    }

    _rxImgBuf = static_cast<uint8_t*>(psramFound() ? ps_malloc(size) : malloc(size));
    if (_rxImgBuf == nullptr) {
      Serial.println("[BLE] Failed to allocate image buffer!");
      _rxImgActive = false;
      return;
    }

    _rxImgW = w;
    _rxImgH = h;
    _rxImgExpected = size;
    _rxImgReceived = 0;
    strncpy(_rxImgFrom, doc["from"] | "Friend", sizeof(_rxImgFrom) - 1);
    _rxImgFrom[sizeof(_rxImgFrom) - 1] = '\0';
    _rxImgBeep = doc["beep"] | 1;
    _rxImgActive = true;

    Serial.printf("[BLE] Image RX start: %ux%u (%u bytes)\n", w, h, static_cast<unsigned>(size));
  } else if (strcmp(cmd, "end") == 0) {
    if (!_rxImgActive || _rxImgBuf == nullptr) return;
    _rxImgActive = false;

    Serial.printf("[BLE] Image RX end: %u / %u bytes\n",
                  static_cast<unsigned>(_rxImgReceived),
                  static_cast<unsigned>(_rxImgExpected));

    if (_rxImgReceived > 0) {
      NotificationData n;
      n.type = NotificationType::IMAGE;
      n.hasData = true;
      strncpy(n.from, _rxImgFrom, sizeof(n.from) - 1);
      n.imageBuf = reinterpret_cast<uint16_t*>(_rxImgBuf);
      n.imageW = _rxImgW;
      n.imageH = _rxImgH;
      // Transfer ownership of _rxImgBuf to pending notification
      _rxImgBuf = nullptr;

      portENTER_CRITICAL(&_mux);
      if (_pending.hasNotif && _pending.notif.imageBuf != nullptr) {
        free(_pending.notif.imageBuf);
      }
      _pending.hasNotif = true;
      _pending.notif = n;
      _pending.beepCount = _rxImgBeep;
      portEXIT_CRITICAL(&_mux);
    } else {
      free(_rxImgBuf);
      _rxImgBuf = nullptr;
    }
  }
}

void BleManager::handleImageDataWrite(const uint8_t* data, size_t len) {
  if (!_rxImgActive || _rxImgBuf == nullptr || len == 0) return;

  size_t remaining = _rxImgExpected - _rxImgReceived;
  size_t toCopy = (len < remaining) ? len : remaining;
  if (toCopy > 0) {
    memcpy(_rxImgBuf + _rxImgReceived, data, toCopy);
    _rxImgReceived += toCopy;
  }
}

bool BleManager::pollEvents(BleEvents& outEvents) {
  bool any = false;
  portENTER_CRITICAL(&_mux);
  any = _pending.connectedChanged || _pending.hasTimeSync || _pending.hasWeather ||
        _pending.hasNotif || _pending.hasFindMe || _pending.hasVolume;
  if (any) {
    outEvents = _pending;
    _pending = BleEvents{};
  }
  portEXIT_CRITICAL(&_mux);
  return any;
}

void BleManager::notifyGpsAndBattery(const GpsData& gps, int batteryPercent) {
  if (_charGps == nullptr) return;

  JsonDocument doc;
  doc["fix"]  = gps.fix;
  doc["lat"]  = gps.lat;
  doc["lng"]  = gps.lng;
  doc["sats"] = gps.satellites;
  doc["bat"]  = batteryPercent;
  doc["rx"]   = gps.charsProcessed;

  char jsonBuf[160];
  size_t n = serializeJson(doc, jsonBuf, sizeof(jsonBuf));
  _charGps->setValue(reinterpret_cast<const uint8_t*>(jsonBuf), n);

  if (_connected) {
    _charGps->notify();
  }
}
