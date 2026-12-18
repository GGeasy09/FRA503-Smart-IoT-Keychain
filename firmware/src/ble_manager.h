#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>
#include "app_types.h"

struct BleEvents {
  bool connectedChanged = false;
  bool isConnected = false;

  bool hasTimeSync = false;
  time_t epochUtc = 0;
  int32_t tzOffsetSec = 25200;

  bool hasWeather = false;
  WeatherData weather;

  bool hasNotif = false;
  NotificationData notif;
  int beepCount = 1;

  bool hasFindMe = false;
  bool hasVolume = false;
  uint8_t volumePercent = 80;
};

class BleManager {
public:
  void begin();
  bool isConnected() const { return _connected; }

  // Called in loop() to safely consume pending events from BLE task
  bool pollEvents(BleEvents& outEvents);

  // Send GPS + Battery JSON via CHAR_GPS_DATA Notify
  void notifyGpsAndBattery(const GpsData& gps, int batteryPercent);

private:
  friend class ServerCallbacks;
  friend class CharCallbacks;

  NimBLEServer*         _server       = nullptr;
  NimBLECharacteristic* _charTime     = nullptr;
  NimBLECharacteristic* _charWeather  = nullptr;
  NimBLECharacteristic* _charNotify   = nullptr;
  NimBLECharacteristic* _charImgCtrl  = nullptr;
  NimBLECharacteristic* _charImgData  = nullptr;
  NimBLECharacteristic* _charGps      = nullptr;

  volatile bool _connected = false;
  portMUX_TYPE  _mux = portMUX_INITIALIZER_UNLOCKED;

  // Pending event staging (protected by _mux)
  BleEvents _pending;

  // PSRAM image transfer staging
  uint8_t*  _rxImgBuf      = nullptr;
  size_t    _rxImgExpected = 0;
  size_t    _rxImgReceived = 0;
  uint16_t  _rxImgW        = 0;
  uint16_t  _rxImgH        = 0;
  char      _rxImgFrom[24] = "";
  int       _rxImgBeep     = 1;
  bool      _rxImgActive   = false;

  void handleConnect();
  void handleDisconnect();
  void handleTimeWrite(const std::string& val);
  void handleWeatherWrite(const std::string& val);
  void handleNotifyWrite(const std::string& val);
  void handleImageCtrlWrite(const std::string& val);
  void handleImageDataWrite(const uint8_t* data, size_t len);
};
