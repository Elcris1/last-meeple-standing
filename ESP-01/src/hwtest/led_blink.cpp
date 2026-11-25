// Prueba aislada del LED (M2).
// Esperado: LED parpadea 500 ms on / 500 ms off y por serie sale "LED on/off".
#include <Arduino.h>
#include "config.h"

void setup() {
  // Serial solo-TX: libera RX (GPIO3) para usarlo como salida del LED.
  Serial.begin(SERIAL_BAUD, SERIAL_8N1, SERIAL_TX_ONLY);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LED_OFF);
  Serial.println("\n[test_led] start");
}

void loop() {
  static uint32_t last = 0;
  static bool on = false;

  if (millis() - last >= 500) {
    last = millis();
    on = !on;
    digitalWrite(PIN_LED, on ? LED_ON : LED_OFF);
    Serial.println(on ? "LED on" : "LED off");
  }
}
