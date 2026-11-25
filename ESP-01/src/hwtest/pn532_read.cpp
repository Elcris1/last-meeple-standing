// Prueba aislada del lector PN532 por I2C (M2). Tambien sirve para M4:
// pasar cada tag del tablero y apuntar su UID para board.json.
//
// Esperado por serie:
//   - al arrancar: version del firmware del PN532
//   - al acercar un tag: "UID: 04A1B2C3" (y el LED se enciende mientras haya tag)
//   - al retirarlo: "removed"
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PN532.h>
#include "config.h"

// Sin pines IRQ ni RESET (el ESP-01 no tiene pines libres): la libreria
// consulta el estado del PN532 por I2C.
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

  // Wire.begin(sda, scl) fija los pines por defecto; la libreria luego llama
  // a Wire.begin() sin argumentos y reutiliza estos.
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  nfc.begin();
  Wire.setClock(I2C_CLOCK_HZ);
  Wire.setClockStretchLimit(I2C_CLOCK_STRETCH_US);

  uint32_t version = nfc.getFirmwareVersion();
  if (!version) {
    Serial.println("PN532 no encontrado. Revisa cableado y que el switch este en I2C.");
    while (true) {  // parpadeo rapido = error
      digitalWrite(PIN_LED, !digitalRead(PIN_LED));
      delay(100);
    }
  }
  Serial.printf("PN5%02X firmware %d.%d\n",
                (unsigned)((version >> 24) & 0xFF),
                (int)((version >> 16) & 0xFF),
                (int)((version >> 8) & 0xFF));

  nfc.SAMConfig();
  Serial.println("Esperando tags...");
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
