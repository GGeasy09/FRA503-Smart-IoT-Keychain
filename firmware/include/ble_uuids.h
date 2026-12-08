#pragma once

// ============================================================================
// Smart IoT Keychain — BLE GATT Service & Characteristic UUIDs
// Must match webapp/ BLE configuration (Reference: docs/BLE_PROTOCOL.md)
// ============================================================================

// Default device name (overridden by platformio.ini env keychain_a / keychain_b)
#ifndef BLE_DEVICE_NAME
#define BLE_DEVICE_NAME       "SmartKeychain-A"
#endif

#define BLE_SERVICE_UUID      "12345678-1234-5678-1234-56789abcdef0"
#define CHAR_TIME_SYNC_UUID   "12345678-1234-5678-1234-56789abcdef1"
#define CHAR_WEATHER_UUID     "12345678-1234-5678-1234-56789abcdef2"
#define CHAR_NOTIFY_UUID      "12345678-1234-5678-1234-56789abcdef3"
#define CHAR_IMAGE_CTRL_UUID  "12345678-1234-5678-1234-56789abcdef4"
#define CHAR_IMAGE_DATA_UUID  "12345678-1234-5678-1234-56789abcdef5"
#define CHAR_GPS_DATA_UUID    "12345678-1234-5678-1234-56789abcdef6"
