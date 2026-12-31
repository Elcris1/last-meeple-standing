#include "tag_reader.h"
#include "config.h"
#include "network.h"

void TagReader::begin() { _connected = connect(); }

bool TagReader::connect() {
  _lastConnectTry = millis();

  // Wire.begin(sda, scl) sets the pins; the library then calls
  // Wire.begin() without arguments and reuses them.
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  _nfc.begin();
  Wire.setClock(I2C_CLOCK_HZ);
  Wire.setClockStretchLimit(I2C_CLOCK_STRETCH_US);

  uint32_t version = _nfc.getFirmwareVersion();
  if (!version) {
    network.log("PN532 not found, retrying in %d ms", PN532_RETRY_MS);
    return false;
  }
  _nfc.SAMConfig();
  network.log("PN532 firmware %d.%d", (int)(version >> 16) & 0xFF,
              (int)(version >> 8) & 0xFF);
  _connectedAt = millis();
  return true;
}

bool TagReader::isReady() const {
  return _connected && millis() - _connectedAt >= TAG_REMOVE_MS;
}

String TagReader::readUid() {
  uint8_t uid[7];
  uint8_t length = 0;
  if (!_nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &length,
                                PN532_READ_TIMEOUT_MS)) {
    return "";
  }
  String hex;
  for (uint8_t i = 0; i < length; i++) {
    if (uid[i] < 0x10) hex += '0';
    hex += String(uid[i], HEX);
  }
  hex.toUpperCase();
  return hex;
}

bool TagReader::changed(String &uid) {
  if (!_connected) {
    if (millis() - _lastConnectTry >= PN532_RETRY_MS) _connected = connect();
    return false;
  }

  String read = readUid();
  uint32_t now = millis();

  if (read.length() > 0) {
    _lastSeen = now;
    if (read != _seenUid) {
      _seenUid = read;
      _seenSince = now;
    }
  } else if (_seenUid.length() > 0 && now - _lastSeen >= TAG_REMOVE_MS) {
    // A single failed read does not count: the tag is only considered
    // removed after TAG_REMOVE_MS without seeing any tag.
    _seenUid = "";
    _seenSince = now;
  }

  if (_seenUid == _currentUid) return false;

  // A new tag must be seen steadily for TAG_STABLE_MS before accepting it
  // (avoids partial reads while the meeple is being slid). It must also be
  // under the reader right now: a single read while passing over a cell does
  // not count.
  bool removed = _seenUid.length() == 0;
  bool stable = now - _seenSince >= TAG_STABLE_MS;
  if (!removed && (!stable || read.length() == 0)) return false;

  _currentUid = _seenUid;
  uid = _currentUid;
  return true;
}
