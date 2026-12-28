#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PN532.h>

// PN532 reader with debounce (protocol.md §3.1 and §6).
class TagReader {
 public:
  void begin();

  // Returns true when the tag under the meeple changes.
  // uid gets the UID in hex ("04A1B2C3"), or empty if the tag was removed.
  bool changed(String &uid);

  // false until the PN532 works and has had time to detect a tag. Before that,
  // "no tag" only means that we do not know yet.
  bool isReady() const;

 private:
  bool connect();
  String readUid();  // "" if there is no tag

  // No IRQ or RESET pins (the ESP-01 has no free pins left).
  static const uint8_t NO_PIN = 0xFF;
  Adafruit_PN532 _nfc{NO_PIN, NO_PIN, &Wire};
  bool _connected = false;
  uint32_t _lastConnectTry = 0;
  uint32_t _connectedAt = 0;

  String _seenUid;        // last UID read
  uint32_t _seenSince = 0;
  uint32_t _lastSeen = 0;
  String _currentUid;     // last UID accepted as stable
};
