#pragma once
#include <Arduino.h>

// ============================================================================
// Shared Data Structures & UI State Definitions
// ============================================================================

enum class ScreenState : uint8_t {
  CLOCK = 0,
  WEATHER,
  NOTIFICATION,
  DISCONNECTED,
  SLEEP
};

struct WeatherData {
  bool valid = false;
  float tempC = 0.0f;
  int humidity = 0;
  char condition[24] = "No Data";
  char icon[8] = "01d";
  char city[32] = "Waiting GPS...";
  uint32_t updatedAtMs = 0;
};

struct GpsData {
  bool fix = false;        // Current live satellite fix
  bool hasLastKnown = false;
  double lat = 0.0;
  double lng = 0.0;
  uint32_t satellites = 0;
  uint32_t charsProcessed = 0; // Total NMEA bytes received from NEO-6M
};

enum class NotificationType : uint8_t {
  NONE = 0,
  TEXT,
  EMOJI,
  IMAGE
};

struct NotificationData {
  NotificationType type = NotificationType::NONE;
  char from[24] = "";
  char text[128] = "";
  char emojiId[24] = "";
  // RGB565 bitmap buffer (allocated in PSRAM in Phase 2)
  uint16_t* imageBuf = nullptr;
  uint16_t imageW = 0;
  uint16_t imageH = 0;
  bool hasData = false;
};

struct SystemStatus {
  bool bleConnected = false;
  bool timeSynced = false;
  int batteryPercent = 100;
  float batteryVoltage = 4.2f;
};
