#include "display_manager.h"
#include "pins.h"
#include "ble_uuids.h"
#include <time.h>

// Color palette (RGB565)
static constexpr uint16_t COL_BG          = 0x0841; // Deep dark slate
static constexpr uint16_t COL_CARD        = 0x10A2; // Dark card
static constexpr uint16_t COL_ACCENT      = 0x05FF; // Cyan-blue
static constexpr uint16_t COL_GREEN       = 0x2668; // Status OK green
static constexpr uint16_t COL_RED         = 0xE8E4; // Alert red
static constexpr uint16_t COL_YELLOW      = 0xFEA0; // Warm yellow
static constexpr uint16_t COL_WHITE       = 0xFFFF;
static constexpr uint16_t COL_MUTED       = 0x94B2; // Soft gray

DisplayManager::LGFX_Waveshare19::LGFX_Waveshare19() {
  {
    auto cfg = _bus.config();
    cfg.spi_host   = SPI2_HOST;
    cfg.spi_mode   = 0;
    cfg.freq_write = 40000000;
    cfg.freq_read  = 16000000;
    cfg.spi_3wire  = true;
    cfg.use_lock   = true;
    cfg.dma_channel = SPI_DMA_CH_AUTO;
    cfg.pin_sclk   = PIN_LCD_SCLK;
    cfg.pin_mosi   = PIN_LCD_MOSI;
    cfg.pin_miso   = -1;
    cfg.pin_dc     = PIN_LCD_DC;
    _bus.config(cfg);
    _panel.setBus(&_bus);
  }
  {
    auto cfg = _panel.config();
    cfg.pin_cs           = PIN_LCD_CS;
    cfg.pin_rst          = PIN_LCD_RST;
    cfg.pin_busy         = -1;
    cfg.panel_width      = LCD_PANEL_WIDTH;
    cfg.panel_height     = LCD_PANEL_HEIGHT;
    cfg.offset_x         = LCD_OFFSET_X;
    cfg.offset_y         = LCD_OFFSET_Y;
    cfg.offset_rotation  = 0;
    cfg.dummy_read_pixel = 8;
    cfg.dummy_read_bits  = 1;
    cfg.readable         = false;
    cfg.invert           = true;
    cfg.rgb_order        = false;
    cfg.dlen_16bit       = false;
    cfg.bus_shared       = false;
    _panel.config(cfg);
  }
  {
    auto cfg = _light.config();
    cfg.pin_bl      = PIN_LCD_BL;
    cfg.invert      = false;
    cfg.freq        = 44100;
    cfg.pwm_channel = 0;
    _light.config(cfg);
    _panel.setLight(&_light);
  }
  setPanel(&_panel);
}

bool DisplayManager::begin() {
  _lcd.init();
  _lcd.setRotation(LCD_ROTATION);
  _lcd.setBrightness(210);
  _lcd.fillScreen(COL_BG);

  // Allocate full-screen sprite in PSRAM (320x170x2 = ~108 KB) for flicker-free drawing
  _canvas.setPsram(true);
  _canvas.setColorDepth(16);
  _useSprite = _canvas.createSprite(_lcd.width(), _lcd.height());
  return true;
}

void DisplayManager::setBrightness(uint8_t level) {
  _lcd.setBrightness(level);
}

void DisplayManager::render(
  ScreenState state,
  const SystemStatus& status,
  const GpsData& gps,
  const WeatherData& weather,
  const NotificationData& notif
) {
  lgfx::LovyanGFX& g = _useSprite ? static_cast<lgfx::LovyanGFX&>(_canvas)
                                  : static_cast<lgfx::LovyanGFX&>(_lcd);

  g.fillScreen(state == ScreenState::SLEEP ? 0x0000 : COL_BG);
  if (state != ScreenState::SLEEP) {
    drawStatusBar(g, status, gps);
  }

  switch (state) {
    case ScreenState::CLOCK:
      drawClockScreen(g, status);
      break;
    case ScreenState::WEATHER:
      drawWeatherScreen(g, weather, gps);
      break;
    case ScreenState::NOTIFICATION:
      drawNotificationScreen(g, notif);
      break;
    case ScreenState::DISCONNECTED:
      drawDisconnectedScreen(g, gps);
      break;
    case ScreenState::SLEEP:
      drawSleepScreen(g, status);
      break;
  }

  if (_useSprite) {
    _canvas.pushSprite(0, 0);
  }
}

void DisplayManager::drawStatusBar(lgfx::LovyanGFX& g, const SystemStatus& status, const GpsData& gps) {
  const int w = g.width(); // 320 in landscape
  g.fillRect(0, 0, w, 24, COL_CARD);
  g.drawFastHLine(0, 24, w, 0x2965);

  g.setTextSize(1);
  g.setTextDatum(middle_left);

  // BLE status badge
  g.fillCircle(12, 12, 4, status.bleConnected ? COL_GREEN : COL_RED);
  g.setTextColor(status.bleConnected ? COL_GREEN : COL_MUTED);
  g.drawString("BLE", 21, 12);

  // GPS status badge
  uint16_t gpsCol = gps.fix ? COL_ACCENT : (gps.hasLastKnown ? COL_YELLOW : COL_MUTED);
  g.fillCircle(58, 12, 4, gpsCol);
  g.setTextColor(gpsCol);
  g.drawString(gps.fix ? "GPS" : "gps", 67, 12);

  // Device name centered
  g.setTextDatum(middle_center);
  g.setTextColor(COL_ACCENT);
  g.drawString(BLE_DEVICE_NAME, w / 2, 12);

  // Battery %
  char batStr[12];
  snprintf(batStr, sizeof(batStr), "%d%%", status.batteryPercent);
  g.setTextDatum(middle_right);
  g.setTextColor(status.batteryPercent > 20 ? COL_WHITE : COL_RED);
  g.drawString(batStr, w - 10, 12);
}

void DisplayManager::drawClockScreen(lgfx::LovyanGFX& g, const SystemStatus& status) {
  const int w = g.width();   // 320
  const int cx = w / 2;      // 160

  time_t now = time(nullptr);
  struct tm tmNow;
  localtime_r(&now, &tmNow);

  char timeBuf[16];
  char secBuf[8];
  char dateBuf[32];

  if (status.timeSynced || now > 1700000000) {
    strftime(timeBuf, sizeof(timeBuf), "%H:%M", &tmNow);
    strftime(secBuf, sizeof(secBuf), ":%S", &tmNow);
    strftime(dateBuf, sizeof(dateBuf), "%a, %d %b %Y", &tmNow);
  } else {
    uint32_t s = millis() / 1000;
    snprintf(timeBuf, sizeof(timeBuf), "%02lu:%02lu", (s / 3600) % 24, (s / 60) % 60);
    snprintf(secBuf, sizeof(secBuf), ":%02lu", s % 60);
    snprintf(dateBuf, sizeof(dateBuf), "Wait Time Sync");
  }

  // Main clock card
  g.fillRoundRect(16, 34, w - 32, 92, 12, COL_CARD);

  g.setTextDatum(middle_right);
  g.setTextColor(COL_WHITE);
  g.setTextSize(5);
  g.drawString(timeBuf, cx + 48, 74);

  g.setTextDatum(middle_left);
  g.setTextColor(COL_ACCENT);
  g.setTextSize(3);
  g.drawString(secBuf, cx + 54, 80);

  // Date inside bottom of card
  g.setTextDatum(middle_center);
  g.setTextColor(COL_MUTED);
  g.setTextSize(1);
  g.drawString(dateBuf, cx, 112);

  // Bottom page indicator (Page 1 of 2)
  g.fillCircle(cx - 8, 142, 4, COL_ACCENT);
  g.drawCircle(cx + 8, 142, 4, COL_MUTED);

  g.setTextColor(COL_MUTED);
  g.drawString("Press: Weather", cx, 158);
}

void DisplayManager::drawWeatherScreen(lgfx::LovyanGFX& g, const WeatherData& weather, const GpsData& gps) {
  const int w = g.width(); // 320
  const int cx = w / 2;

  // Left card: Weather icon + condition
  g.fillRoundRect(12, 34, 122, 96, 10, COL_CARD);
  drawWeatherIcon(g, 73, 72, weather.icon);
  g.setTextDatum(middle_center);
  g.setTextSize(1);
  g.setTextColor(COL_YELLOW);
  g.drawString(weather.condition, 73, 116);

  // Right card: Temp, humidity, city, GPS
  g.fillRoundRect(142, 34, w - 154, 96, 10, COL_CARD);

  char tempBuf[16];
  if (weather.valid) {
    snprintf(tempBuf, sizeof(tempBuf), "%.1f C", weather.tempC);
  } else {
    snprintf(tempBuf, sizeof(tempBuf), "--.- C");
  }
  g.setTextDatum(middle_left);
  g.setTextColor(COL_WHITE);
  g.setTextSize(3);
  g.drawString(tempBuf, 154, 58);

  char humBuf[24];
  snprintf(humBuf, sizeof(humBuf), "Humidity: %d%%", weather.humidity);
  g.setTextSize(1);
  g.setTextColor(COL_ACCENT);
  g.drawString(humBuf, 154, 84);

  g.setTextColor(COL_WHITE);
  g.drawString(weather.city, 154, 100);

  if (gps.hasLastKnown) {
    char gpsBuf[36];
    snprintf(gpsBuf, sizeof(gpsBuf), "%.4f, %.4f", gps.lat, gps.lng);
    g.setTextColor(COL_MUTED);
    g.drawString(gpsBuf, 154, 116);
  }

  // Bottom page indicator (Page 2 of 2)
  g.setTextDatum(middle_center);
  g.drawCircle(cx - 8, 142, 4, COL_MUTED);
  g.fillCircle(cx + 8, 142, 4, COL_ACCENT);

  g.setTextColor(COL_MUTED);
  g.drawString("Press: Clock", cx, 158);
}

void DisplayManager::drawNotificationScreen(lgfx::LovyanGFX& g, const NotificationData& notif) {
  const int w = g.width(); // 320

  if (notif.type == NotificationType::IMAGE && notif.imageBuf != nullptr && notif.imageW > 0 && notif.imageH > 0) {
    if (notif.imageW > 180) {
      // Unified WYSIWYG notification card (300x120): Left = From + Caption, Right = Text / Emoji / Photo
      int imgX = (w - notif.imageW) / 2;
      int imgY = 28;
      if (imgX < 0) imgX = 0;

      g.setSwapBytes(true);
      g.pushImage(imgX, imgY, notif.imageW, notif.imageH, notif.imageBuf);
      g.setSwapBytes(false);
    } else {
      // Legacy square bitmap on right side
      int imgX = w - notif.imageW - 8;
      int imgY = 28;

      g.setSwapBytes(true);
      g.pushImage(imgX, imgY, notif.imageW, notif.imageH, notif.imageBuf);
      g.setSwapBytes(false);

      g.setTextDatum(top_left);
      g.setTextColor(COL_ACCENT);
      g.setTextSize(1);
      g.drawString("From:", 10, 34);

      g.setTextColor(COL_WHITE);
      g.setTextSize(2);
      g.drawString(notif.from[0] ? notif.from : "Friend", 10, 48);
    }
  } else if (notif.type == NotificationType::EMOJI) {
    // Preset vector emoji on right side, sender info on left
    g.fillRoundRect(w - 130, 28, 120, 120, 10, COL_CARD);
    drawPresetEmoji(g, w - 70, 88, notif.emojiId);

    g.setTextDatum(top_left);
    g.setTextColor(COL_ACCENT);
    g.setTextSize(1);
    g.drawString("From:", 10, 34);

    g.setTextColor(COL_WHITE);
    g.setTextSize(2);
    g.drawString(notif.from[0] ? notif.from : "Friend", 10, 48);
  } else {
    // Plain ASCII text fallback: Left = From, Right = Message
    g.setTextDatum(top_left);
    g.setTextColor(COL_ACCENT);
    g.setTextSize(1);
    g.drawString("From:", 10, 34);

    g.setTextColor(COL_WHITE);
    g.setTextSize(2);
    g.drawString(notif.from[0] ? notif.from : "Friend", 10, 48);

    g.drawFastVLine(152, 32, 112, 0x2965);
    g.setTextColor(COL_WHITE);
    g.setTextSize(2);
    g.setCursor(162, 36);
    g.setTextWrap(true);
    g.print(notif.text);
  }

  // Single-line footer centered at bottom
  g.setTextDatum(middle_center);
  g.setTextSize(1);
  g.setTextColor(COL_MUTED);
  g.drawString("Press button to clear", w / 2, 159);
}

void DisplayManager::drawDisconnectedScreen(lgfx::LovyanGFX& g, const GpsData& gps) {
  const int w = g.width(); // 320

  // Left: Red warning triangle
  g.fillTriangle(62, 46, 26, 114, 98, 114, COL_RED);
  g.setTextDatum(middle_center);
  g.setTextColor(COL_WHITE);
  g.setTextSize(3);
  g.drawString("!", 62, 92);

  // Right: Alert message + Last GPS
  g.setTextDatum(middle_left);
  g.setTextColor(COL_RED);
  g.setTextSize(2);
  g.drawString("BLE LOST", 118, 52);

  g.setTextColor(COL_WHITE);
  g.setTextSize(1);
  g.drawString("Out of range from phone", 118, 76);

  if (gps.hasLastKnown) {
    g.fillRoundRect(116, 90, w - 128, 46, 8, COL_CARD);
    g.setTextColor(COL_ACCENT);
    g.drawString("Last GPS Location:", 126, 104);
    char coordBuf[36];
    snprintf(coordBuf, sizeof(coordBuf), "%.5f, %.5f", gps.lat, gps.lng);
    g.setTextColor(COL_WHITE);
    g.drawString(coordBuf, 126, 122);
  }

  g.setTextDatum(middle_center);
  g.setTextColor(COL_MUTED);
  g.drawString("Press button to dismiss", w / 2, 156);
}

void DisplayManager::drawSleepScreen(lgfx::LovyanGFX& g, const SystemStatus& status) {
  const int w = g.width();  // 320
  const int h = g.height(); // 170
  const int cx = w / 2;
  const int cy = h / 2 - 4;

  // UGREEN-style robot visor: rounded dark frame on pure black
  g.drawRoundRect(10, 8, w - 20, h - 16, 18, 0x10A2);

  // Blinking & subtle gaze cycle (4.0s loop)
  uint32_t t = millis() % 4000;
  int eyeH = 52;
  int gazeX = 0;

  // Single quick blink at 1.8s..2.0s, and subtle glance at 2.8s..3.6s
  if (t >= 1800 && t < 1860) {
    eyeH = 22;
  } else if (t >= 1860 && t < 1940) {
    eyeH = 6; // Closed eye line
  } else if (t >= 1940 && t < 2000) {
    eyeH = 24;
  } else if (t >= 2800 && t < 3500) {
    gazeX = 6; // Subtle cute glance right
  }

  const int eyeW = 46;
  const int eyeGap = 44;
  const int leftX  = cx - eyeGap / 2 - eyeW + gazeX;
  const int rightX = cx + eyeGap / 2 + gazeX;
  const int eyeY   = cy - eyeH / 2;
  const int radius = (eyeH > 16) ? 14 : 3;

  // Glowing cyan robot eyes (UGREEN Nexode RG style)
  uint16_t eyeCol = status.bleConnected ? COL_ACCENT : 0x39E7; // Bright cyan when BLE active, softer when idle
  g.fillRoundRect(leftX,  eyeY, eyeW, eyeH, radius, eyeCol);
  g.fillRoundRect(rightX, eyeY, eyeW, eyeH, radius, eyeCol);

  // Subtle white catchlight on open eyes
  if (eyeH >= 40) {
    g.fillCircle(leftX + 12,  eyeY + 13, 4, COL_WHITE);
    g.fillCircle(rightX + 12, eyeY + 13, 4, COL_WHITE);
  }

  // Tiny cute robot mouth arc underneath
  g.drawArc(cx + gazeX / 2, cy + 36, 14, 12, 25, 155, eyeCol);

  // Minimal corner status dot (green = BLE on, red = BLE off)
  g.fillCircle(w - 22, 20, 3, status.bleConnected ? COL_GREEN : COL_RED);
}

void DisplayManager::drawWeatherIcon(lgfx::LovyanGFX& g, int cx, int cy, const char* iconCode) {
  if (strncmp(iconCode, "01", 2) == 0) {
    g.fillCircle(cx, cy, 20, COL_YELLOW);
  } else if (strncmp(iconCode, "09", 2) == 0 || strncmp(iconCode, "10", 2) == 0) {
    g.fillCircle(cx - 12, cy - 4, 14, COL_MUTED);
    g.fillCircle(cx + 8, cy - 8, 16, COL_WHITE);
    g.fillRect(cx - 14, cy - 4, 28, 14, COL_WHITE);
    g.drawLine(cx - 10, cy + 14, cx - 14, cy + 24, COL_ACCENT);
    g.drawLine(cx,      cy + 14, cx - 4,  cy + 24, COL_ACCENT);
    g.drawLine(cx + 10, cy + 14, cx + 6,  cy + 24, COL_ACCENT);
  } else if (strncmp(iconCode, "11", 2) == 0) {
    g.fillCircle(cx - 10, cy - 6, 14, COL_MUTED);
    g.fillCircle(cx + 10, cy - 6, 14, COL_MUTED);
    g.fillTriangle(cx + 2, cy + 6, cx - 8, cy + 20, cx + 6, cy + 20, COL_YELLOW);
  } else {
    g.fillCircle(cx - 14, cy, 14, COL_MUTED);
    g.fillCircle(cx + 6, cy - 6, 18, COL_WHITE);
    g.fillCircle(cx + 20, cy + 2, 12, COL_WHITE);
    g.fillRect(cx - 14, cy, 34, 14, COL_WHITE);
  }
}

void DisplayManager::drawPresetEmoji(lgfx::LovyanGFX& g, int cx, int cy, const char* emojiId) {
  if (strcmp(emojiId, "heart") == 0) {
    g.fillCircle(cx - 14, cy - 8, 16, COL_RED);
    g.fillCircle(cx + 14, cy - 8, 16, COL_RED);
    g.fillTriangle(cx - 29, cy - 2, cx + 29, cy - 2, cx, cy + 32, COL_RED);
  } else {
    g.fillCircle(cx, cy, 30, COL_YELLOW);
    g.fillCircle(cx - 10, cy - 8, 4, COL_BG);
    g.fillCircle(cx + 10, cy - 8, 4, COL_BG);
    g.drawArc(cx, cy + 2, 16, 13, 25, 155, COL_BG);
  }
}
