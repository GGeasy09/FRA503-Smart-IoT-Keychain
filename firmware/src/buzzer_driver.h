#pragma once
#include <Arduino.h>

enum class BeepPattern : uint8_t {
  NONE = 0,
  STARTUP,       // Short single chirp
  NEW_MESSAGE,   // Double short beep
  DISCONNECTED,  // Triple warning beep on BLE loss
  FIND_ME,       // Repeated loud-clear locator beeps
  BUTTON_CLICK   // Silent for active buzzer
};

class BuzzerDriver {
public:
  void begin();
  void setVolume(uint8_t percent); // 0 = mute, 100 = max
  uint8_t getVolume() const { return _volume; }
  void play(BeepPattern pattern);
  void stop();
  void update(); // Call in loop() — non-blocking!

private:
  struct Step {
    uint16_t freqHz;    // 0 = silence
    uint16_t durationMs;
  };

  static constexpr size_t MAX_STEPS = 12;
  Step _steps[MAX_STEPS];
  size_t _stepCount = 0;
  size_t _currentStep = 0;
  uint32_t _stepStartMs = 0;
  bool _playing = false;
  uint8_t _volume = 80; // Default 80%

  void setTone(uint16_t freqHz);
  void silence();
};
