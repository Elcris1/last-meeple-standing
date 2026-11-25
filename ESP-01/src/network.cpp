#include "network.h"
#include <ESP8266WiFi.h>
#include <ArduinoJson.h>
#include "config.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Falta include/secrets.h: copia include/secrets.example.h y rellenalo"
#endif

static const char CONTROLLER_TOPIC[] = "lms/controller/status";
static const char OFFLINE_STATUS[] = "{\"online\":false}";

static const uint8_t QOS_EXACTLY_ONCE = 2;  // all game topics (§2.1)
static const uint8_t QOS_AT_MOST_ONCE = 0;  // log only
static const bool RETAINED = true;

MeepleNetwork network;

void MeepleNetwork::begin(const String &meepleId) {
  _clientId = "lms-" + meepleId;
  String base = "lms/meeple/" + meepleId;
  _tagTopic = base + "/tag";
  _ledTopic = base + "/led";
  _statusTopic = base + "/status";
  _logTopic = base + "/log";
  _retryDelay = MQTT_RETRY_MIN_MS;

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  // No power saving: more reliable MQTT and a bit more current draw, which
  // also keeps the powerbank from turning off due to low load (§6).
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.setAutoReconnect(true);
  WiFi.hostname(_clientId);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  _mqtt.setServer(MQTT_HOST, MQTT_PORT);
  _mqtt.setClientId(_clientId.c_str());
  _mqtt.setCleanSession(false);  // persistent session (§2.1)
  _mqtt.setKeepAlive(MQTT_KEEPALIVE_S);
  _mqtt.setWill(_statusTopic.c_str(), QOS_EXACTLY_ONCE, RETAINED, OFFLINE_STATUS);

  _mqtt.onConnect([this](bool sessionPresent) { handleConnect(sessionPresent); });

  _mqtt.onDisconnect([this](AsyncMqttClientDisconnectReason reason) {
    Serial.printf("MQTT desconectado (motivo %d)\n", (int)reason);
    _controllerOnline = false;  // known again from the retained message on reconnect
  });

  _mqtt.onMessage([this](char *topic, char *payload,
                         AsyncMqttClientMessageProperties, size_t length,
                         size_t index, size_t total) {
    // Meeple messages are < 100 B: they should never arrive fragmented.
    if (index != 0 || length != total) {
      log("mensaje troceado ignorado en %s", topic);
      return;
    }
    handleMessage(topic, payload, length);
  });
}

void MeepleNetwork::onLedPattern(std::function<void(LedPattern)> callback) {
  _onLedPattern = callback;
}

void MeepleNetwork::update() {
  if (WiFi.status() != WL_CONNECTED || _mqtt.connected()) return;
  if ((int32_t)(millis() - _nextConnectTry) < 0) return;

  Serial.printf("MQTT conectando (siguiente intento en %lu ms)\n",
                (unsigned long)_retryDelay);
  _mqtt.connect();
  _nextConnectTry = millis() + _retryDelay;
  _retryDelay = min<uint32_t>(_retryDelay * 2, MQTT_RETRY_MAX_MS);
}

bool MeepleNetwork::isConnected() const {
  return WiFi.status() == WL_CONNECTED && _mqtt.connected();
}

bool MeepleNetwork::isReady() const { return isConnected() && _controllerOnline; }

bool MeepleNetwork::justConnected() {
  bool result = _justConnected;
  _justConnected = false;
  return result;
}

void MeepleNetwork::handleConnect(bool sessionPresent) {
  _retryDelay = MQTT_RETRY_MIN_MS;
  // Always subscribe, in case the broker lost the persistent session.
  _mqtt.subscribe(_ledTopic.c_str(), QOS_EXACTLY_ONCE);
  _mqtt.subscribe(CONTROLLER_TOPIC, QOS_EXACTLY_ONCE);
  sendStatus();
  _justConnected = true;
  log("MQTT conectado (sesion %s)", sessionPresent ? "recuperada" : "nueva");
}

void MeepleNetwork::sendStatus() {
  String status = String("{\"online\":true,\"fw\":\"") + FW_VERSION +
                  "\",\"ip\":\"" + WiFi.localIP().toString() +
                  "\",\"rssi\":" + WiFi.RSSI() + "}";
  _mqtt.publish(_statusTopic.c_str(), QOS_EXACTLY_ONCE, RETAINED, status.c_str());
}

void MeepleNetwork::handleMessage(const char *topic, const char *payload,
                                  size_t length) {
  JsonDocument json;
  if (deserializeJson(json, payload, length)) {
    log("JSON invalido en %s", topic);
    return;
  }

  if (_ledTopic == topic) {
    // { "rev": 42, "pattern": "active" }
    long rev = json["rev"] | -1;
    const char *name = json["pattern"];
    LedPattern pattern;
    if (!parseLedPattern(name, pattern)) {
      log("led: patron desconocido '%s'", name ? name : "");
      return;
    }
    if (rev < _lastLedRev) {  // old message arriving late (§5.3)
      log("led: ignorado rev %ld < %ld", rev, _lastLedRev);
      return;
    }
    _lastLedRev = rev;
    log("led: %s (rev %ld)", name, rev);
    if (_onLedPattern) _onLedPattern(pattern);

  } else if (strcmp(topic, CONTROLLER_TOPIC) == 0) {
    // { "online": true }
    _controllerOnline = json["online"] | false;
    log("controlador %s", _controllerOnline ? "online" : "offline");
  }
}

bool MeepleNetwork::sendTag(const String &uid) {
  if (!isConnected()) return false;

  // { "seq": 17, "uid": "04A1B2C3", "ts": 51234 }   or   "uid": null
  String uidJson = uid.length() > 0 ? "\"" + uid + "\"" : "null";
  String message = String("{\"seq\":") + (_seq + 1) + ",\"uid\":" + uidJson +
                   ",\"ts\":" + millis() + "}";

  bool queued = _mqtt.publish(_tagTopic.c_str(), QOS_EXACTLY_ONCE, !RETAINED,
                              message.c_str()) != 0;
  if (queued) _seq++;
  return queued;
}

void MeepleNetwork::log(const char *format, ...) {
  char text[128];
  va_list args;
  va_start(args, format);
  vsnprintf(text, sizeof(text), format, args);
  va_end(args);

  Serial.println(text);
  if (_mqtt.connected()) {
    _mqtt.publish(_logTopic.c_str(), QOS_AT_MOST_ONCE, !RETAINED, text);
  }
}
