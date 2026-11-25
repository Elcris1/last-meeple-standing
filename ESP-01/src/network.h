#pragma once
#include <Arduino.h>
#include <AsyncMqttClient.h>
#include <functional>
#include "led.h"

// Meeple Wi-Fi + MQTT (protocol.md §2, §3 and §6).
class MeepleNetwork {
 public:
  void begin(const String &meepleId);
  void update();  // call on every loop(): reconnects MQTT with backoff

  // Called when the controller sends a new LED pattern.
  void onLedPattern(std::function<void(LedPattern)> callback);

  bool isConnected() const;  // Wi-Fi + MQTT
  bool isReady() const;      // and the controller is online

  // true only once after each new MQTT connection.
  bool justConnected();

  // Publishes lms/meeple/{id}/tag. Empty uid = tag removed ("uid": null).
  bool sendTag(const String &uid);

  // Debug text on Serial and on lms/meeple/{id}/log.
  void log(const char *format, ...) __attribute__((format(printf, 2, 3)));

 private:
  void handleConnect(bool sessionPresent);
  void handleMessage(const char *topic, const char *payload, size_t length);
  void sendStatus();

  AsyncMqttClient _mqtt;
  std::function<void(LedPattern)> _onLedPattern;

  // AsyncMqttClient keeps pointers to these strings: they must never be freed.
  String _clientId;
  String _tagTopic, _ledTopic, _statusTopic, _logTopic;

  uint32_t _seq = 0;        // restarts on every boot (§5.5)
  long _lastLedRev = -1;
  bool _controllerOnline = false;
  bool _justConnected = false;

  uint32_t _nextConnectTry = 0;
  uint32_t _retryDelay = 0;
};

extern MeepleNetwork network;
