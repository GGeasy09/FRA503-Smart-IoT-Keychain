#pragma once
#include <Arduino.h>

enum class BeepPattern : uint8_t {
  NONE = 0,
  STARTUP,       // Short single chirp
  NEW_MESSAGE,   // Double high-pitch beep
  DISCONNECTED,  // Triple warning beep
  BUTTON_CLICK   // Very short subtle tick
};

class BuzzerDriver {
public:
  void begin();
  void play(BeepPattern pattern);
  void stop();
  void update(); // Call in loop() — non-blocking!

private:
  struct Step {
    uint16_t freqHz;    // 0 = silence
    uint16_t durationMs;
  };

  static constexpr size_t MAX_STEPS = 8;
  Step _steps[MAX_STEPS];
  size_t _stepCount = 0;
  size_t _currentStep = 0;
  uint32_t _stepStartMs = 0;
  bool _playing = false;

  void setTone(uint16_t freqHz);
  void silence();
};
