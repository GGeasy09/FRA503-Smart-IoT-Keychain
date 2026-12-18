#include <Arduino.h>
#include <sys/time.h>
#include <time.h>
#include "pins.h"
#include "ble_uuids.h"
#include "app_types.h"
#include "display_manager.h"
#include "button_handler.h"
#include "buzzer_driver.h"
#include "gps_manager.h"
#include "ble_manager.h"

// ============================================================================
// Smart IoT Keychain — Phase 2: Hardware UI + BLE GATT Server (Landscape)
// ============================================================================

static DisplayManager       g_display;
static ButtonHandler        g_button;
static BuzzerDriver         g_buzzer;
static GpsAndBatteryManager g_gpsBat;
static BleManager           g_ble;

static ScreenState      g_screen = ScreenState::CLOCK;
static ScreenState      g_lastMainScreen = ScreenState::CLOCK;
static SystemStatus     g_status;
static WeatherData      g_weather;
static NotificationData g_notif;

static bool     g_needsRedraw     = true;
static bool     g_lastGpsFix      = false;
static uint32_t g_lastClockTickMs = 0;
static uint32_t g_lastSleepAnimMs = 0;
static uint32_t g_lastActivityMs  = 0;
static uint32_t g_lastGpsNotifyMs = 0;
static uint32_t g_lastDebugLogMs  = 0;

static String   g_serialLine;

static void applyTimeSync(time_t epochUtc, int32_t tzOffsetSec = 25200) {
  int tzHours = tzOffsetSec / 3600;
  char tzStr[16];
  snprintf(tzStr, sizeof(tzStr), "UTC%+d", -tzHours);
  setenv("TZ", tzStr, 1);
  tzset();

  struct timeval tv;
  tv.tv_sec = epochUtc;
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);

  g_status.timeSynced = true;
  g_needsRedraw = true;

  struct tm tmNow;
  localtime_r(&epochUtc, &tmNow);
  char buf[32];
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmNow);
  Serial.printf("[TIME] Synced to: %s (UTC%+d)\n", buf, tzHours);
}

// Initialize RTC with compile timestamp as a sensible default until phone BLE syncs
static void initClockFromCompileTime() {
  static const char* MONTHS = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char monStr[4] = {};
  int day = 1, year = 2026, hh = 0, mm = 0, ss = 0;

  if (sscanf(__DATE__, "%3s %d %d", monStr, &day, &year) == 3 &&
      sscanf(__TIME__, "%d:%d:%d", &hh, &mm, &ss) == 3) {
    const char* p = strstr(MONTHS, monStr);
    int mon = p ? static_cast<int>((p - MONTHS) / 3) : 0;

    setenv("TZ", "UTC-7", 1);
    tzset();
    struct tm t = {};
    t.tm_year = year - 1900;
    t.tm_mon  = mon;
    t.tm_mday = day;
    t.tm_hour = hh;
    t.tm_min  = mm;
    t.tm_sec  = ss;
    time_t epoch = mktime(&t);
    if (epoch > 1700000000) {
      struct timeval tv = { epoch, 0 };
      settimeofday(&tv, nullptr);
      g_status.timeSynced = true;
    }
  }
}

static void enterSleepScreen() {
  if (g_screen == ScreenState::SLEEP) return;
  g_screen = ScreenState::SLEEP;
  g_display.setBrightness(LCD_BRIGHTNESS_SLEEP);
  g_needsRedraw = true;
}

static void wakeFromSleep() {
  if (g_screen != ScreenState::SLEEP) return;
  g_screen = g_lastMainScreen;
  g_display.setBrightness(LCD_BRIGHTNESS_ACTIVE);
  g_lastActivityMs = millis();
  g_needsRedraw = true;
}

static void onShortPressAction() {
  g_lastActivityMs = millis();
  g_buzzer.play(BeepPattern::BUTTON_CLICK);

  if (g_screen == ScreenState::SLEEP) {
    wakeFromSleep();
    return;
  }

  if (g_screen == ScreenState::NOTIFICATION || g_screen == ScreenState::DISCONNECTED) {
    g_screen = g_lastMainScreen;
  } else if (g_screen == ScreenState::CLOCK) {
    g_screen = ScreenState::WEATHER;
    g_lastMainScreen = ScreenState::WEATHER;
  } else {
    g_screen = ScreenState::CLOCK;
    g_lastMainScreen = ScreenState::CLOCK;
  }
  g_needsRedraw = true;
}

static void onLongPressAction() {
  g_lastActivityMs = millis();
  if (g_screen == ScreenState::SLEEP) {
    wakeFromSleep();
    return;
  }
  if (g_notif.hasData && g_screen != ScreenState::NOTIFICATION) {
    g_screen = ScreenState::NOTIFICATION;
    g_buzzer.play(BeepPattern::BUTTON_CLICK);
    g_needsRedraw = true;
  }
}

static void setActiveNotification(const NotificationData& nextNotif, bool beep) {
  g_lastActivityMs = millis();
  g_display.setBrightness(LCD_BRIGHTNESS_ACTIVE);
  // Free previous PSRAM image buffer if replacing it
  if (g_notif.imageBuf != nullptr && g_notif.imageBuf != nextNotif.imageBuf) {
    free(g_notif.imageBuf);
  }
  g_notif = nextNotif;
  g_screen = ScreenState::NOTIFICATION;
  if (beep) {
    g_buzzer.play(BeepPattern::NEW_MESSAGE);
  }
  g_needsRedraw = true;
}

static void triggerSampleTextNotif() {
  NotificationData n;
  n.type = NotificationType::TEXT;
  n.hasData = true;
  strncpy(n.from, "Keychain-B", sizeof(n.from) - 1);
  strncpy(n.text, "Hello from FIBO! Meet at 14:00", sizeof(n.text) - 1);
  setActiveNotification(n, true);
}

static void triggerSampleEmojiNotif() {
  NotificationData n;
  n.type = NotificationType::EMOJI;
  n.hasData = true;
  strncpy(n.from, "Keychain-B", sizeof(n.from) - 1);
  strncpy(n.emojiId, "heart", sizeof(n.emojiId) - 1);
  setActiveNotification(n, true);
}

static void triggerSampleWeather() {
  g_weather.valid = true;
  g_weather.tempC = 32.4f;
  g_weather.humidity = 65;
  strncpy(g_weather.condition, "Sunny", sizeof(g_weather.condition) - 1);
  strncpy(g_weather.icon, "01d", sizeof(g_weather.icon) - 1);
  strncpy(g_weather.city, "KMUTT Bangmod", sizeof(g_weather.city) - 1);
  g_weather.updatedAtMs = millis();
  g_screen = ScreenState::WEATHER;
  g_lastMainScreen = ScreenState::WEATHER;
  g_needsRedraw = true;
}

static void printHelp() {
  Serial.println("=== Serial Test Commands (type & press Enter, or single key) ===");
  Serial.println("  s           : Switch screen (Clock <-> Weather / Close Alert)");
  Serial.println("  l           : Replay Last Notification");
  Serial.println("  T HH:MM:SS  : Set clock manually (e.g. T 18:10:00 + Enter)");
  Serial.println("  t<epoch>    : Sync clock with Unix epoch UTC + Enter");
  Serial.println("  w           : Load Sample Weather");
  Serial.println("  n / e / d   : Test Text / Emoji / BLE Disconnected screen");
  Serial.println("  z           : Toggle Sleep Screen (Blinking Robot Eyes)");
  Serial.println("  b           : Test Buzzer");
}

static void processSerialLine(String line) {
  line.trim();
  if (line.isEmpty()) return;

  if (line == "s" || line == "S") {
    Serial.println("[CMD] Switch screen");
    onShortPressAction();
  } else if (line == "l" || line == "L") {
    Serial.println("[CMD] Replay notification");
    onLongPressAction();
  } else if (line == "n" || line == "N") {
    Serial.println("[CMD] Sample Text Notification");
    triggerSampleTextNotif();
  } else if (line == "e" || line == "E") {
    Serial.println("[CMD] Sample Emoji Notification");
    triggerSampleEmojiNotif();
  } else if (line == "d" || line == "D") {
    Serial.println("[CMD] Sample BLE Disconnected Screen + Beep");
    g_lastActivityMs = millis();
    g_display.setBrightness(LCD_BRIGHTNESS_ACTIVE);
    g_status.bleConnected = false;
    g_screen = ScreenState::DISCONNECTED;
    g_buzzer.play(BeepPattern::DISCONNECTED);
    g_needsRedraw = true;
  } else if (line == "z" || line == "Z") {
    if (g_screen == ScreenState::SLEEP) {
      Serial.println("[CMD] Wake from Sleep");
      wakeFromSleep();
    } else {
      Serial.println("[CMD] Enter Sleep Screen");
      enterSleepScreen();
    }
  } else if (line == "w" || line == "W") {
    Serial.println("[CMD] Sample Weather");
    triggerSampleWeather();
  } else if (line == "b" || line == "B") {
    Serial.println("[CMD] Buzzer Test");
    g_buzzer.play(BeepPattern::STARTUP);
  } else if (line == "h" || line == "H") {
    printHelp();
  } else if (line.startsWith("t") && line.length() > 5) {
    long long epoch = strtoll(line.substring(1).c_str(), nullptr, 10);
    if (epoch > 1700000000LL) {
      applyTimeSync(static_cast<time_t>(epoch), 25200);
    } else {
      Serial.println("[TIME] Invalid epoch timestamp.");
    }
  } else if (line.startsWith("T")) {
    int hh = 0, mm = 0, ss = 0;
    const char* p = line.c_str() + 1;
    while (*p == ' ') p++;
    if (sscanf(p, "%d:%d:%d", &hh, &mm, &ss) >= 2) {
      time_t now = time(nullptr);
      struct tm t;
      localtime_r(&now, &t);
      t.tm_hour = hh;
      t.tm_min  = mm;
      t.tm_sec  = ss;
      time_t epoch = mktime(&t);
      applyTimeSync(epoch, 25200);
    } else {
      Serial.println("[TIME] Use format: T 18:10:00");
    }
  } else {
    Serial.printf("[CMD] Unknown '%s' (send 'h' for help)\n", line.c_str());
  }
}

static void handleSerialTestCommands() {
  while (Serial.available() > 0) {
    char c = static_cast<char>(Serial.read());

    // Execute single-key shortcuts immediately if buffer is empty
    if (g_serialLine.isEmpty() &&
        (c == 's' || c == 'S' || c == 'l' || c == 'L' ||
         c == 'w' || c == 'W' || c == 'n' || c == 'N' ||
         c == 'e' || c == 'E' || c == 'd' || c == 'D' ||
         c == 'z' || c == 'Z' || c == 'b' || c == 'B' ||
         c == 'h' || c == 'H')) {
      processSerialLine(String(c));
      continue;
    }

    if (c == '\n' || c == '\r') {
      if (!g_serialLine.isEmpty()) {
        processSerialLine(g_serialLine);
        g_serialLine = "";
      }
    } else if (g_serialLine.length() < 64) {
      g_serialLine += c;
    }
  }
}

static void handleButtonEvents() {
  ButtonEvent ev = g_button.update();
  if (ev == ButtonEvent::SHORT_PRESS) {
    Serial.println("[BTN] Short press");
    onShortPressAction();
  } else if (ev == ButtonEvent::LONG_PRESS) {
    Serial.println("[BTN] Long press");
    onLongPressAction();
  }
}

static void handleBleEvents() {
  BleEvents ev;
  if (!g_ble.pollEvents(ev)) return;

  if (ev.connectedChanged) {
    g_status.bleConnected = ev.isConnected;
    if (ev.isConnected) {
      Serial.println("[APP] BLE connected!");
      if (g_screen == ScreenState::DISCONNECTED) {
        g_screen = g_lastMainScreen;
      }
      g_buzzer.play(BeepPattern::BUTTON_CLICK);
      // Immediately publish latest GPS + RX byte count on connect
      g_ble.notifyGpsAndBattery(g_gpsBat.getGps(), g_status.batteryPercent);
    } else {
      Serial.println("[APP] BLE disconnected -> showing alert + beep");
      g_lastActivityMs = millis();
      g_display.setBrightness(LCD_BRIGHTNESS_ACTIVE);
      g_screen = ScreenState::DISCONNECTED;
      g_buzzer.play(BeepPattern::DISCONNECTED);
    }
    g_needsRedraw = true;
  }

  if (ev.hasTimeSync) {
    applyTimeSync(ev.epochUtc, ev.tzOffsetSec);
  }

  if (ev.hasWeather) {
    g_weather = ev.weather;
    Serial.printf("[APP] Weather updated: %.1f C, %s (%s)\n",
                  g_weather.tempC, g_weather.condition, g_weather.city);
    g_needsRedraw = true;
  }

  if (ev.hasNotif) {
    Serial.printf("[APP] New notification from '%s' (type=%u)\n",
                  ev.notif.from, static_cast<unsigned>(ev.notif.type));
    setActiveNotification(ev.notif, ev.beepCount > 0);
  }

  if (ev.hasVolume) {
    Serial.printf("[APP] Buzzer volume set to %u%%\n", ev.volumePercent);
    g_buzzer.setVolume(ev.volumePercent);
  }

  if (ev.hasFindMe) {
    Serial.println("[APP] Find Keychain beep triggered!");
    g_lastActivityMs = millis();
    g_display.setBrightness(LCD_BRIGHTNESS_ACTIVE);
    if (g_screen == ScreenState::SLEEP) {
      g_screen = g_lastMainScreen;
      g_needsRedraw = true;
    }
    g_buzzer.play(BeepPattern::FIND_ME);
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n==========================================");
  Serial.printf("Smart IoT Keychain (%s) — Phase 2 (BLE)\n", BLE_DEVICE_NAME);
  Serial.printf("PSRAM Found: %s (%lu bytes)\n",
                psramFound() ? "YES" : "NO",
                static_cast<unsigned long>(ESP.getPsramSize()));
  printHelp();
  Serial.println("==========================================");

  initClockFromCompileTime();

  g_buzzer.begin();
  g_button.begin();
  g_gpsBat.begin();
  g_display.begin();
  g_ble.begin();

  g_buzzer.play(BeepPattern::STARTUP);
  g_lastActivityMs = millis();
  g_needsRedraw = true;
}

void loop() {
  g_buzzer.update();
  g_gpsBat.update();
  handleButtonEvents();
  handleSerialTestCommands();
  handleBleEvents();

  g_status.batteryPercent = g_gpsBat.getBatteryPercent();
  g_status.batteryVoltage = g_gpsBat.getBatteryVoltage();

  uint32_t now = millis();

  // Auto-sleep after idle timeout when on Clock or Weather screen
  if (SLEEP_TIMEOUT_MS > 0 &&
      (g_screen == ScreenState::CLOCK || g_screen == ScreenState::WEATHER) &&
      (now - g_lastActivityMs >= SLEEP_TIMEOUT_MS)) {
    enterSleepScreen();
  }

  // Refresh Clock screen every 1 second
  if (g_screen == ScreenState::CLOCK && (now - g_lastClockTickMs >= 1000)) {
    g_lastClockTickMs = now;
    g_needsRedraw = true;
  }

  // Animate blinking robot eyes smoothly (~25 fps) in Sleep mode
  if (g_screen == ScreenState::SLEEP && (now - g_lastSleepAnimMs >= 40)) {
    g_lastSleepAnimMs = now;
    g_needsRedraw = true;
  }

  // Notify smartphone immediately when GPS fix state changes (for accurate TTFF / indoor drop timing)
  const GpsData& curGps = g_gpsBat.getGps();
  if (curGps.fix != g_lastGpsFix) {
    g_lastGpsFix = curGps.fix;
    g_lastGpsNotifyMs = now;
    g_ble.notifyGpsAndBattery(curGps, g_status.batteryPercent);
    g_needsRedraw = true;
  }

  // Notify smartphone with latest GPS + Battery every 10 seconds
  if (now - g_lastGpsNotifyMs >= 10000) {
    g_lastGpsNotifyMs = now;
    g_ble.notifyGpsAndBattery(curGps, g_status.batteryPercent);
  }

  if (g_needsRedraw) {
    g_display.render(g_screen, g_status, g_gpsBat.getGps(), g_weather, g_notif);
    g_needsRedraw = false;
  }

  // Periodic hardware status log every 5 seconds
  if (now - g_lastDebugLogMs >= 5000) {
    g_lastDebugLogMs = now;
    const GpsData& gps = g_gpsBat.getGps();
    Serial.printf("[STATUS] BLE:%s | Bat:%.2fV(%d%%) | GPS:%s Sats:%lu (%.5f,%.5f)\n",
                  g_status.bleConnected ? "ON" : "OFF",
                  g_status.batteryVoltage,
                  g_status.batteryPercent,
                  gps.fix ? "FIX" : "NO",
                  static_cast<unsigned long>(gps.satellites),
                  gps.lat,
                  gps.lng);
  }
}
