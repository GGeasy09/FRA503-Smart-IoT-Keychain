#pragma once
#include <Arduino.h>
#include <TinyGPSPlus.h>
#include <Preferences.h>
#include "app_types.h"

class GpsAndBatteryManager {
public:
  void begin();
  void update(); // Call continuously in loop()

  const GpsData& getGps() const { return _gps; }
  float getBatteryVoltage() const { return _batVoltage; }
  int getBatteryPercent() const { return _batPercent; }

private:
  TinyGPSPlus _tinyGps;
  Preferences _prefs;
  GpsData _gps;

  float _batVoltage = 4.2f;
  int _batPercent = 100;

  uint32_t _lastBatReadMs = 0;
  uint32_t _lastNvsSaveMs = 0;

  void loadLastKnownGps();
  void saveLastKnownGps(double lat, double lng);
  void readBattery();
};
