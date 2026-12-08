#include "gps_manager.h"
#include "pins.h"

void GpsAndBatteryManager::begin() {
  // UART1 for Ublox NEO-6M
  Serial1.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);

  // ADC for onboard battery monitor
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_BAT_ADC, ADC_11db);

  loadLastKnownGps();
  readBattery();
}

void GpsAndBatteryManager::loadLastKnownGps() {
  if (_prefs.begin("keychain", true)) {
    if (_prefs.isKey("lat") && _prefs.isKey("lng")) {
      _gps.lat = _prefs.getDouble("lat", 0.0);
      _gps.lng = _prefs.getDouble("lng", 0.0);
      _gps.hasLastKnown = (_gps.lat != 0.0 || _gps.lng != 0.0);
    }
    _prefs.end();
  }
}

void GpsAndBatteryManager::saveLastKnownGps(double lat, double lng) {
  if (_prefs.begin("keychain", false)) {
    _prefs.putDouble("lat", lat);
    _prefs.putDouble("lng", lng);
    _prefs.end();
  }
}

void GpsAndBatteryManager::readBattery() {
  // Average 8 samples for stable reading
  uint32_t mvSum = 0;
  for (int i = 0; i < 8; i++) {
    mvSum += analogReadMilliVolts(PIN_BAT_ADC);
  }
  float pinMv = mvSum / 8.0f;
  _batVoltage = (pinMv / 1000.0f) * BAT_ADC_DIVIDER_RATIO;

  // Map LiPo 3.30V (0%) -> 4.20V (100%)
  float pct = ((_batVoltage - 3.30f) / (4.20f - 3.30f)) * 100.0f;
  if (pct < 0.0f) pct = 0.0f;
  if (pct > 100.0f) pct = 100.0f;
  _batPercent = static_cast<int>(pct + 0.5f);
}

void GpsAndBatteryManager::update() {
  // Drain incoming NMEA bytes from NEO-6M
  while (Serial1.available() > 0) {
    _tinyGps.encode(Serial1.read());
  }

  uint32_t now = millis();

  // Check if we have a fresh valid fix (age < 5 seconds)
  if (_tinyGps.location.isValid() && _tinyGps.location.age() < 5000) {
    _gps.fix = true;
    _gps.hasLastKnown = true;
    _gps.lat = _tinyGps.location.lat();
    _gps.lng = _tinyGps.location.lng();

    // Persist to NVS at most once per 60 seconds to avoid flash wear
    if (now - _lastNvsSaveMs >= 60000 || _lastNvsSaveMs == 0) {
      saveLastKnownGps(_gps.lat, _gps.lng);
      _lastNvsSaveMs = now;
    }
  } else {
    _gps.fix = false;
  }

  if (_tinyGps.satellites.isValid()) {
    _gps.satellites = _tinyGps.satellites.value();
  } else {
    _gps.satellites = 0;
  }

  _gps.charsProcessed = _tinyGps.charsProcessed();

  // Update battery voltage every 5 seconds
  if (now - _lastBatReadMs >= 5000) {
    readBattery();
    _lastBatReadMs = now;
  }
}
