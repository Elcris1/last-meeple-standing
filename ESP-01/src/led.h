#pragma once
#include <Arduino.h>

// Patterns sent by the controller (protocol.md §3.2).
enum class LedPattern { Off, Idle, Active, Error, Danger, Dead, Winner };

bool parseLedPattern(const char *name, LedPattern &pattern);

class StatusLed {
 public:
  void begin();
  void update();  // call on every loop()

  // Pattern requested by the controller.
  void show(LedPattern pattern);

  // Local states, with priority over the pattern:
  void setConnecting(bool connecting);  // fast blink while not connected
  void flash();                         // steady on for 1 s when a tag is read

 private:
  bool isOnAt(uint32_t now) const;

  LedPattern _pattern = LedPattern::Off;
  uint32_t _patternStart = 0;
  bool _connecting = true;
  uint32_t _flashEnd = 0;
  bool _isOn = false;
};
