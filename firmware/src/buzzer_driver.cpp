#include "buzzer_driver.h"
#include "pins.h"

void BuzzerDriver::begin() {
  pinMode(PIN_BUZZER, OUTPUT);
  silence();
}

void BuzzerDriver::setTone(uint16_t freqHz) {
  if (freqHz == 0) {
    silence();
    return;
  }

#if BUZZER_IS_PASSIVE
  tone(PIN_BUZZER, freqHz);
#else
  digitalWrite(PIN_BUZZER, BUZZER_ACTIVE_LOW ? LOW : HIGH);
#endif
}

void BuzzerDriver::silence() {
#if BUZZER_IS_PASSIVE
  noTone(PIN_BUZZER);
  digitalWrite(PIN_BUZZER, LOW);
#else
  digitalWrite(PIN_BUZZER, BUZZER_ACTIVE_LOW ? HIGH : LOW);
#endif
}

void BuzzerDriver::play(BeepPattern pattern) {
  _stepCount = 0;
  _currentStep = 0;

  switch (pattern) {
    case BeepPattern::STARTUP:
      _steps[_stepCount++] = {2000, 40};
      break;

    case BeepPattern::NEW_MESSAGE:
      _steps[_stepCount++] = {2400, 55};
      _steps[_stepCount++] = {0, 65};
      _steps[_stepCount++] = {2800, 55};
      break;

    case BeepPattern::DISCONNECTED:
      _steps[_stepCount++] = {1200, 60};
      _steps[_stepCount++] = {0, 80};
      _steps[_stepCount++] = {1000, 60};
      break;

    case BeepPattern::BUTTON_CLICK:
      // Keep button presses silent so active buzzer isn't too loud
      stop();
      return;

    case BeepPattern::NONE:
    default:
      stop();
      return;
  }

  _playing = (_stepCount > 0);
  if (_playing) {
    _stepStartMs = millis();
    setTone(_steps[0].freqHz);
  }
}

void BuzzerDriver::stop() {
  _playing = false;
  _stepCount = 0;
  _currentStep = 0;
  silence();
}

void BuzzerDriver::update() {
  if (!_playing) return;

  uint32_t now = millis();
  if (now - _stepStartMs >= _steps[_currentStep].durationMs) {
    _currentStep++;
    if (_currentStep >= _stepCount) {
      stop();
    } else {
      _stepStartMs = now;
      setTone(_steps[_currentStep].freqHz);
    }
  }
}
