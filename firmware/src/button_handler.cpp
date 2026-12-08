#include "button_handler.h"
#include "pins.h"

void ButtonHandler::begin() {
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  _lastRawState = digitalRead(PIN_BUTTON);
  _stableState = _lastRawState;
}

ButtonEvent ButtonHandler::update() {
  bool raw = digitalRead(PIN_BUTTON);
  uint32_t now = millis();

  if (raw != _lastRawState) {
    _lastDebounceMs = now;
    _lastRawState = raw;
  }

  if ((now - _lastDebounceMs) >= BUTTON_DEBOUNCE_MS) {
    if (raw != _stableState) {
      _stableState = raw;

      if (_stableState == LOW) {
        // Button pressed down
        _pressStartMs = now;
        _longPressFired = false;
      } else {
        // Button released
        if (!_longPressFired) {
          return ButtonEvent::SHORT_PRESS;
        }
      }
    }
  }

  // Detect long press while still held down
  if (_stableState == LOW && !_longPressFired) {
    if ((now - _pressStartMs) >= BUTTON_LONG_PRESS_MS) {
      _longPressFired = true;
      return ButtonEvent::LONG_PRESS;
    }
  }

  return ButtonEvent::NONE;
}
