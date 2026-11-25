#include "led.h"
#include "config.h"

bool parseLedPattern(const char *name, LedPattern &pattern) {
  if (!name) return false;
  if (!strcmp(name, "off"))    { pattern = LedPattern::Off;    return true; }
  if (!strcmp(name, "idle"))   { pattern = LedPattern::Idle;   return true; }
  if (!strcmp(name, "active")) { pattern = LedPattern::Active; return true; }
  if (!strcmp(name, "error"))  { pattern = LedPattern::Error;  return true; }
  if (!strcmp(name, "danger")) { pattern = LedPattern::Danger; return true; }
  if (!strcmp(name, "dead"))   { pattern = LedPattern::Dead;   return true; }
  if (!strcmp(name, "winner")) { pattern = LedPattern::Winner; return true; }
  return false;
}

// t = ms since the pattern started
static bool fastBlink(uint32_t t)   { return t % 200 < 100; }  // 100 / 100 ms
static bool slowBlink(uint32_t t)   { return t % 1000 < 500; } // 500 / 500 ms
static bool doubleFlash(uint32_t t) {                          // 2 flashes per second
  uint32_t ms = t % 1000;
  return ms < 100 || (ms >= 200 && ms < 300);
}

void StatusLed::begin() {
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LED_OFF);
}

void StatusLed::show(LedPattern pattern) {
  if (pattern == _pattern) return;  // do not restart the blink if unchanged
  _pattern = pattern;
  _patternStart = millis();
}

void StatusLed::setConnecting(bool connecting) { _connecting = connecting; }

void StatusLed::flash() { _flashEnd = millis() + LED_TAG_FLASH_MS; }

bool StatusLed::isOnAt(uint32_t now) const {
  if (_connecting) return fastBlink(now);
  if ((int32_t)(_flashEnd - now) > 0) return true;

  uint32_t t = now - _patternStart;
  switch (_pattern) {
    case LedPattern::Off:    return false;
    case LedPattern::Dead:   return false;
    case LedPattern::Idle:   return true;
    case LedPattern::Active: return slowBlink(t);
    case LedPattern::Error:  return fastBlink(t);
    case LedPattern::Danger: return doubleFlash(t);
    case LedPattern::Winner: return t < 5000 ? fastBlink(t) : true;
  }
  return false;
}

void StatusLed::update() {
  bool on = isOnAt(millis());
  if (on == _isOn) return;
  _isOn = on;
  digitalWrite(PIN_LED, on ? LED_ON : LED_OFF);
}
