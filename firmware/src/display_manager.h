#pragma once
#include <Arduino.h>
#include <LovyanGFX.hpp>
#include "app_types.h"

class DisplayManager {
public:
  bool begin();
  void setBrightness(uint8_t level); // 0 - 255

  void render(
    ScreenState state,
    const SystemStatus& status,
    const GpsData& gps,
    const WeatherData& weather,
    const NotificationData& notif
  );

private:
  // Custom LovyanGFX device class for Waveshare ESP32-S3-LCD-1.9 (ST7789V2)
  class LGFX_Waveshare19 : public lgfx::LGFX_Device {
    lgfx::Panel_ST7789 _panel;
    lgfx::Bus_SPI _bus;
    lgfx::Light_PWM _light;
  public:
    LGFX_Waveshare19();
  };

  LGFX_Waveshare19 _lcd;
  LGFX_Sprite _canvas{&_lcd};
  bool _useSprite = false;

  void drawStatusBar(lgfx::LovyanGFX& g, const SystemStatus& status, const GpsData& gps);
  void drawClockScreen(lgfx::LovyanGFX& g, const SystemStatus& status);
  void drawWeatherScreen(lgfx::LovyanGFX& g, const WeatherData& weather, const GpsData& gps);
  void drawNotificationScreen(lgfx::LovyanGFX& g, const NotificationData& notif);
  void drawDisconnectedScreen(lgfx::LovyanGFX& g, const GpsData& gps);
  void drawSleepScreen(lgfx::LovyanGFX& g, const SystemStatus& status);

  void drawWeatherIcon(lgfx::LovyanGFX& g, int cx, int cy, const char* iconCode);
  void drawPresetEmoji(lgfx::LovyanGFX& g, int cx, int cy, const char* emojiId);
};
