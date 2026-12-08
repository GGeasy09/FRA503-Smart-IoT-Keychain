#pragma once
#include <Arduino.h>

enum class ButtonEvent : uint8_t {
  NONE = 0,
  SHORT_PRESS,
  LONG_PRESS
};

class ButtonHandler {
public:
  void begin();
  ButtonEvent update(); // Call every loop()

private:
  bool _lastRawState = HIGH;
  bool _stableState = HIGH;
  uint32_t _lastDebounceMs = 0;
  uint32_t _pressStartMs = 0;
  bool _longPressFired = false;
};
