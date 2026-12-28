// Isolated test of the PN532 reader over I2C (M2). Also useful for M4:
// place each board tag on the reader and note its UID for board.json.
//
// Expected on serial:
//   - at boot: PN532 firmware version
//   - when a tag is placed: "UID: 04A1B2C3" (the LED stays on while the tag is there)
//   - when it is removed: "removed"
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PN532.h>
#include "config.h"

// No IRQ or RESET pins (the ESP-01 has no free pins): the library polls the
// PN532 status over I2C.
Adafruit_PN532 nfc(-1, -1, &Wire);

static String uidToHex(const uint8_t *uid, uint8_t len) {
  String s;
  for (uint8_t i = 0; i < len; i++) {
    if (uid[i] < 0x10) s += '0';
    s += String(uid[i], HEX);
  }
  s.toUpperCase();
  return s;
}

void setup() {
  Serial.begin(SERIAL_BAUD, SERIAL_8N1, SERIAL_TX_ONLY);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LED_OFF);
  Serial.println("\n[test_pn532] start");

  // Wire.begin(sda, scl) sets the default pins; the library then calls
  // Wire.begin() without arguments and reuses them.
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  nfc.begin();
  Wire.setClock(I2C_CLOCK_HZ);
  Wire.setClockStretchLimit(I2C_CLOCK_STRETCH_US);

  uint32_t version = nfc.getFirmwareVersion();
  if (!version) {
    Serial.println("PN532 not found. Check the wiring and that the switch is set to I2C.");
    while (true) {  // fast blink = error
      digitalWrite(PIN_LED, !digitalRead(PIN_LED));
      delay(100);
    }
  }
  Serial.printf("PN5%02X firmware %d.%d\n",
                (unsigned)((version >> 24) & 0xFF),
                (int)((version >> 16) & 0xFF),
                (int)((version >> 8) & 0xFF));

  nfc.SAMConfig();
  Serial.println("Waiting for tags...");
}

void loop() {
  static String lastUid;
  uint8_t uid[7];
  uint8_t len = 0;

  bool found = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &len,
                                       PN532_READ_TIMEOUT_MS);
  if (found) {
    String hex = uidToHex(uid, len);
    if (hex != lastUid) {
      Serial.printf("UID: %s\n", hex.c_str());
      lastUid = hex;
    }
    digitalWrite(PIN_LED, LED_ON);
  } else if (lastUid.length()) {
    Serial.println("removed");
    lastUid = "";
    digitalWrite(PIN_LED, LED_OFF);
  }
}
