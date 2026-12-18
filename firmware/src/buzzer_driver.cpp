#include "buzzer_driver.h"
#include "pins.h"

void BuzzerDriver::begin() {
#if BUZZER_IS_PASSIVE
  pinMode(PIN_BUZZER, OUTPUT);
#else
  // 400 Hz PWM lets the PNP transistor on Active-Low buzzer modules switch cleanly
  // so Low / Medium / Loud duty cycles produce clearly distinct volume levels
  ledcAttach(PIN_BUZZER, 400, 8);
#endif
  silence();
}

void BuzzerDriver::setVolume(uint8_t percent) {
  if (percent > 100) percent = 100;
  _volume = percent;
  if (_volume == 0 && _playing) {
    silence();
  }
}

void BuzzerDriver::setTone(uint16_t freqHz) {
  if (freqHz == 0 || _volume == 0) {
    silence();
    return;
  }

#if BUZZER_IS_PASSIVE
  // Scale passive buzzer duty cycle via LEDC tone
  ledcAttach(PIN_BUZZER, freqHz, 8);
  uint32_t duty = map(_volume, 1, 100, 4, 128);
  ledcWrite(PIN_BUZZER, duty);
#else
  // 3 discrete calibrated levels for Active Buzzer (Low / Medium / Loud)
  uint32_t onDuty = 255;
  if (_volume <= 35) {
    onDuty = 32;   // Low (~12.5% duty)
  } else if (_volume <= 75) {
    onDuty = 115;  // Medium (~45% duty)
  } else {
    onDuty = 255;  // Loud (100% full ON)
  }
  uint32_t pwmVal = BUZZER_ACTIVE_LOW ? (255 - onDuty) : onDuty;
  ledcWrite(PIN_BUZZER, pwmVal);
#endif
}

void BuzzerDriver::silence() {
#if BUZZER_IS_PASSIVE
  ledcWrite(PIN_BUZZER, 0);
#else
  ledcWrite(PIN_BUZZER, BUZZER_ACTIVE_LOW ? 255 : 0);
#endif
}

void BuzzerDriver::play(BeepPattern pattern) {
  _stepCount = 0;
  _currentStep = 0;

  if (_volume == 0) {
    stop();
    return;
  }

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
      _steps[_stepCount++] = {1200, 120};
      _steps[_stepCount++] = {0, 90};
      _steps[_stepCount++] = {1000, 120};
      _steps[_stepCount++] = {0, 90};
      _steps[_stepCount++] = {800, 180};
      break;

    case BeepPattern::FIND_ME:
      // 4 clear beeps to locate the keychain easily
      _steps[_stepCount++] = {2600, 140};
      _steps[_stepCount++] = {0, 100};
      _steps[_stepCount++] = {2600, 140};
      _steps[_stepCount++] = {0, 100};
      _steps[_stepCount++] = {2600, 140};
      _steps[_stepCount++] = {0, 100};
      _steps[_stepCount++] = {2600, 220};
      break;

    case BeepPattern::BUTTON_CLICK:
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
