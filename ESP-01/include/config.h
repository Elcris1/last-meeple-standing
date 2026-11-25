#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------------
// ESP-01 pinout
//
//   GPIO0 -> PN532 SDA      (boot pin: must be HIGH at power-up,
//   GPIO2 -> PN532 SCL       the PN532 module pull-ups guarantee it)
//   GPIO3 -> LED (RX)       (330R resistor + LED to GND, active HIGH)
//   GPIO1 -> TX             (TX-only serial for debugging)
//
// Power: ESP-01 and PN532 at 3V3 (never 5V: the PN532 I2C pull-ups go to its
// VCC and would reach GPIO0/GPIO2).
//
// The LED is on RX and not on TX so that Serial (TX only) can still be used
// during development. Never put the LED on GPIO0/GPIO2: if it pulls the pin
// LOW during boot, the ESP-01 enters programming mode.
// ---------------------------------------------------------------------------
#define PIN_I2C_SDA 0
#define PIN_I2C_SCL 2
#define PIN_LED     3
#define LED_ON      HIGH
#define LED_OFF     LOW

#define SERIAL_BAUD 115200

// PN532: the ESP8266 does I2C in software and the PN532 stretches the clock
// longer than the core tolerates by default.
#define I2C_CLOCK_HZ           100000
#define I2C_CLOCK_STRETCH_US   200000
#define PN532_READ_TIMEOUT_MS  50    // timeout of each read attempt
#define PN532_RETRY_MS         3000  // retry delay if the PN532 does not answer

// Tag debounce (protocol.md §3.1 and §6)
#define TAG_STABLE_MS  300   // same UID read steadily before publishing it
#define TAG_REMOVE_MS  500   // no tag read for this long = removed

// Local LED states (protocol.md §3.2)
#define LED_TAG_FLASH_MS 1000  // steady on when a tag is read

// MQTT (protocol.md §2.1 and §6)
#define MQTT_KEEPALIVE_S    10
#define MQTT_RETRY_MIN_MS   1000
#define MQTT_RETRY_MAX_MS   16000

#define FW_VERSION "0.2.0"

// ---------------------------------------------------------------------------
// Meeple id from the ESP-01 Chip ID (protocol.md §2).
// The Chip ID is printed on serial at boot ("chip id XXXXXX"). It is assigned
// once and never changed: if an ESP-01 moves to another meeple, update it here.
// ---------------------------------------------------------------------------
struct MeepleIdEntry {
  uint32_t chipId;
  const char *id;
};

static const MeepleIdEntry MEEPLE_IDS[] = {
  { 0x000000, "m1" },  // TODO: set the real Chip ID of each ESP-01
  { 0x000000, "m2" },
  { 0x000000, "m3" },
  { 0x000000, "m4" },
};
