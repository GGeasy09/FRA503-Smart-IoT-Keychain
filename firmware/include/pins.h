#pragma once
#include <Arduino.h>

// ============================================================================
// Waveshare ESP32-S3-LCD-1.9 (Without Touch) — Pin & Hardware Configuration
// Reference: docs/HARDWARE_PINOUT.md
// ============================================================================

// --- Onboard ST7789V2 LCD (170 x 320) ---
constexpr int PIN_LCD_SCLK = 10;
constexpr int PIN_LCD_MOSI = 13;
constexpr int PIN_LCD_CS   = 12;
constexpr int PIN_LCD_DC   = 11;
constexpr int PIN_LCD_RST  = 9;
constexpr int PIN_LCD_BL   = 14;

constexpr int LCD_PANEL_WIDTH  = 170;
constexpr int LCD_PANEL_HEIGHT = 320;
constexpr int LCD_OFFSET_X     = 35;  // (240 - 170) / 2 for ST7789V2 170x320
constexpr int LCD_OFFSET_Y     = 0;

// 1 = Landscape (320x170), 3 = Landscape flipped 180 deg
#define LCD_ROTATION 1
constexpr uint8_t  LCD_BRIGHTNESS_ACTIVE = 210;
constexpr uint8_t  LCD_BRIGHTNESS_SLEEP  = 70;
constexpr uint32_t SLEEP_TIMEOUT_MS      = 10000; // Auto-sleep after 10s idle (set 0 to disable)

// --- Onboard Battery Voltage ADC ---
constexpr int PIN_BAT_ADC = 4;
// Waveshare ESP32-S3-LCD-1.9 uses a 3:1 divider (200k + 100k); adjust if reading differs
constexpr float BAT_ADC_DIVIDER_RATIO = 3.0f;

// --- External Peripherals ---
// GPS Ublox NEO-6M (UART1, 9600 bps)
// Swapped in software to match direct TX->GPIO16, RX->GPIO15 wiring
constexpr int PIN_GPS_RX = 16; // Connect to NEO-6M TX
constexpr int PIN_GPS_TX = 15; // Connect to NEO-6M RX
constexpr uint32_t GPS_BAUD = 9600;

// External Push Button (Screen Switch / Dismiss Notification)
// Wire button between PIN_BUTTON and GND (uses INPUT_PULLUP, active LOW)
constexpr int PIN_BUTTON = 1;
constexpr uint32_t BUTTON_DEBOUNCE_MS   = 50;
constexpr uint32_t BUTTON_LONG_PRESS_MS = 1500;

// Buzzer Module
constexpr int PIN_BUZZER = 5;
// Set to 1 for Passive Buzzer (PWM tone), or 0 for Active Buzzer (HIGH/LOW)
#define BUZZER_IS_PASSIVE 0
// For Active Buzzer modules that trigger on LOW (active-low), set to 1
#define BUZZER_ACTIVE_LOW 1
