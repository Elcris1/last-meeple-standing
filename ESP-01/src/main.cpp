// Meeple firmware (ESP-01 + PN532 + LED). See docs/protocol.md.
//
//   - Reads tags with debounce and publishes lms/meeple/{id}/tag.
//   - Shows on the LED the pattern received on lms/meeple/{id}/led.
//   - Reports online/offline on lms/meeple/{id}/status (retained + LWT).
//
// The isolated hardware tests are in src/hwtest.
#include <Arduino.h>
#include "config.h"
#include "led.h"
#include "network.h"
#include "tag_reader.h"

StatusLed led;
TagReader tagReader;

String tagUnderMeeple;  // what the PN532 reads right now ("" = no tag)
String lastSentTag;
bool tagSent = false;

const char *findMeepleId(uint32_t chipId) {
  for (const MeepleIdEntry &entry : MEEPLE_IDS) {
    if (entry.chipId == chipId) return entry.id;
  }
  return nullptr;
}

// Without an id we do not know which topics to use: keep reporting on serial.
void stopUnknownChip(uint32_t chipId) {
  while (true) {
    Serial.printf("chip id %06X is not in MEEPLE_IDS (config.h)\n", chipId);
    for (int i = 0; i < 20; i++) {
      digitalWrite(PIN_LED, i % 2 ? LED_ON : LED_OFF);
      delay(100);
    }
  }
}

// Publishes the tag when it changes and republishes it after every reconnect,
// in case the last message was lost while offline (protocol.md §3.1).
void sendTagIfNeeded() {
  if (network.justConnected()) tagSent = false;
  if (!network.isConnected()) return;
  if (!tagReader.isReady()) return;  // do not report a false "removed" at boot
  if (tagSent && tagUnderMeeple == lastSentTag) return;

  if (network.sendTag(tagUnderMeeple)) {
    lastSentTag = tagUnderMeeple;
    tagSent = true;
  }
}

void setup() {
  // TX-only serial: frees RX (GPIO3) for the LED.
  Serial.begin(SERIAL_BAUD, SERIAL_8N1, SERIAL_TX_ONLY);
  led.begin();

  uint32_t chipId = ESP.getChipId();
  Serial.printf("\n[meeple] fw %s, chip id %06X\n", FW_VERSION, chipId);

  const char *meepleId = findMeepleId(chipId);
  if (!meepleId) stopUnknownChip(chipId);
  Serial.printf("[meeple] id %s\n", meepleId);

  network.onLedPattern([](LedPattern pattern) { led.show(pattern); });
  network.begin(meepleId);
  tagReader.begin();
}

void loop() {
  network.update();

  String uid;
  if (tagReader.changed(uid)) {
    tagUnderMeeple = uid;
    if (uid.length() > 0) {
      led.flash();
      network.log("tag: %s", uid.c_str());
    } else {
      network.log("tag removed");
    }
  }

  sendTagIfNeeded();

  led.setConnecting(!network.isReady());
  led.update();
}
