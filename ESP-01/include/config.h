#pragma once

// ---------------------------------------------------------------------------
// Pinout ESP-01
//
//   GPIO0 -> PN532 SDA      (pin de arranque: debe estar en HIGH al encender,
//   GPIO2 -> PN532 SCL       las pull-ups del modulo PN532 lo garantizan)
//   GPIO3 -> LED (RX)       (LED + resistencia a GND, activo en HIGH)
//   GPIO1 -> TX             (libre: Serial solo-TX para depurar)
//
// El LED va en RX y no en TX para poder seguir usando Serial (solo TX)
// durante el desarrollo. Nunca poner el LED en GPIO0/GPIO2: si tira el pin
// a LOW durante el arranque, el ESP-01 entra en modo programacion.
// ---------------------------------------------------------------------------
#define PIN_I2C_SDA 0
#define PIN_I2C_SCL 2
#define PIN_LED     3
#define LED_ON      HIGH
#define LED_OFF     LOW

#define SERIAL_BAUD 115200

// PN532: el ESP8266 hace I2C por software y el PN532 estira el reloj
// (clock stretching) mas de lo que el core tolera por defecto.
#define I2C_CLOCK_HZ           100000
#define I2C_CLOCK_STRETCH_US   200000
#define PN532_READ_TIMEOUT_MS  50   // timeout de cada intento de lectura

#define FW_VERSION "0.1.0"
