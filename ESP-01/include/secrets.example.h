#pragma once
// Copy to include/secrets.h (ignored by git) and fill in the group's ad hoc
// LAN settings. The broker has a fixed IP (protocol.md §6).
#include <IPAddress.h>

#define WIFI_SSID "lms-lan"
#define WIFI_PASS "changeme"

#define MQTT_HOST IPAddress(192, 168, 4, 1)
#define MQTT_PORT 1883
