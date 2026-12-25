#include "mqtt_handler.h"

#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

#include "config.h"
#include "settings.h"
#include "sensors.h"
#include "event_log.h"
#include "mqtt_sensors.h"

static WiFiClient wifiClient;
static PubSubClient mqttClient(wifiClient);

static char deviceId[24];
static char stateTopic[64];
static char availabilityTopic[64];

static unsigned long lastMqttAttempt = 0;
static unsigned long lastPublish = 0;
static bool discoveryPublished = false;
static bool wasMqttConnected = false;

static void buildTopics() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(deviceId, sizeof(deviceId), "airsensor-%02x%02x%02x", mac[3], mac[4], mac[5]);
  snprintf(stateTopic, sizeof(stateTopic), "%s/%s/state", MQTT_TOPIC_PREFIX, deviceId);
  snprintf(availabilityTopic, sizeof(availabilityTopic), "%s/%s/availability", MQTT_TOPIC_PREFIX, deviceId);
}

static void publishDiscoverySensor(const char* objectId, const char* name, const char* deviceClass,
                                    const char* unit, const char* valueTemplate, const char* icon,
                                    const char* stateClass) {
  char topic[96];
  snprintf(topic, sizeof(topic), "%s/sensor/%s/%s/config", HA_DISCOVERY_PREFIX, deviceId, objectId);

  JsonDocument doc;
  char uniqueId[48];
  snprintf(uniqueId, sizeof(uniqueId), "%s_%s", deviceId, objectId);

  doc["name"] = name;
  doc["unique_id"] = uniqueId;
  doc["state_topic"] = stateTopic;
  doc["availability_topic"] = availabilityTopic;
  doc["value_template"] = valueTemplate;
  if (deviceClass && strlen(deviceClass)) doc["device_class"] = deviceClass;
  if (unit && strlen(unit)) doc["unit_of_measurement"] = unit;
  if (icon && strlen(icon)) doc["icon"] = icon;
  if (stateClass && strlen(stateClass)) doc["state_class"] = stateClass;

  JsonObject device = doc["device"].to<JsonObject>();
  JsonArray ids = device["identifiers"].to<JsonArray>();
  ids.add(deviceId);
  device["name"] = DEVICE_NAME;
  device["manufacturer"] = DEVICE_MANUFACTURER;
  device["model"] = DEVICE_MODEL;

  char payload[640];
  size_t n = serializeJson(doc, payload, sizeof(payload));
  mqttClient.publish(topic, (const uint8_t*)payload, n, true);
}

static void publishDiscovery() {
  publishDiscoverySensor("temperature", DEVICE_NAME " Temperature", "temperature", "°C",
                          "{{ value_json.temperature }}", nullptr, "measurement");
  publishDiscoverySensor("humidity", DEVICE_NAME " Humidity", "humidity", "%",
                          "{{ value_json.humidity }}", nullptr, "measurement");
  publishDiscoverySensor("dew_point", DEVICE_NAME " Dew Point", "temperature", "°C",
                          "{{ value_json.dew_point }}", "mdi:water-thermometer", "measurement");
  publishDiscoverySensor("eco2", DEVICE_NAME " eCO2", "carbon_dioxide", "ppm",
                          "{{ value_json.eco2 }}", nullptr, "measurement");
  publishDiscoverySensor("tvoc", DEVICE_NAME " TVOC", nullptr, "ppb",
                          "{{ value_json.tvoc }}", "mdi:radiator", "measurement");
  publishDiscoverySensor("aqi", DEVICE_NAME " Air Quality Index", nullptr, nullptr,
                          "{{ value_json.aqi }}", "mdi:air-filter", "measurement");
}

static void onMessage(char* topic, uint8_t* payload, unsigned int length) {
  sensorlist_handleMessage(topic, payload, length);
}

static void mqttReconnect() {
  if (millis() - lastMqttAttempt < MQTT_RECONNECT_INTERVAL_MS) return;
  lastMqttAttempt = millis();

  Serial.print("[mqtt] connecting...");
  bool ok;
  if (strlen(g_settings.mqttUser)) {
    ok = mqttClient.connect(deviceId, g_settings.mqttUser, g_settings.mqttPass, availabilityTopic, 0, true, "offline");
  } else {
    ok = mqttClient.connect(deviceId, availabilityTopic, 0, true, "offline");
  }

  if (ok) {
    Serial.println("connected");
    mqttClient.publish(availabilityTopic, "online", true);
    for (int i = 0; i < sensorlist_count(); i++) mqttClient.subscribe(sensorlist_at(i).topic);
    discoveryPublished = false;
    wasMqttConnected = true;
    eventlog_add(LogLevel::LOG_INFO, "MQTT connected");
  } else {
    Serial.printf("failed, rc=%d\n", mqttClient.state());
    char msg[64];
    snprintf(msg, sizeof(msg), "MQTT connect failed, rc=%d", mqttClient.state());
    eventlog_add(LogLevel::LOG_WARN, msg);
  }
}

bool mqtt_isConnected() { return mqttClient.connected(); }

void mqtt_applySettings() {
  if (mqttClient.connected()) {
    mqttClient.publish(availabilityTopic, "offline", true);
    mqttClient.disconnect();
  }
  mqttClient.setServer(g_settings.mqttHost, g_settings.mqttPort);
  lastMqttAttempt = millis() - MQTT_RECONNECT_INTERVAL_MS;  // retry right away
}

void mqtt_subscribe(const char* topic) {
  if (mqttClient.connected()) mqttClient.subscribe(topic);
}

void mqtt_unsubscribe(const char* topic) {
  if (mqttClient.connected()) mqttClient.unsubscribe(topic);
}

void mqtt_begin() {
  buildTopics();
  mqttClient.setServer(g_settings.mqttHost, g_settings.mqttPort);
  mqttClient.setBufferSize(768);
  mqttClient.setCallback(onMessage);
}

void mqtt_loop() {
  if (WiFi.status() != WL_CONNECTED) return;

  if (!mqttClient.connected()) {
    if (wasMqttConnected) {
      eventlog_add(LogLevel::LOG_WARN, "MQTT disconnected");
      wasMqttConnected = false;
    }
    mqttReconnect();
    return;
  }
  mqttClient.loop();

  if (!discoveryPublished) {
    publishDiscovery();
    discoveryPublished = true;
  }

  if (millis() - lastPublish >= MQTT_PUBLISH_INTERVAL_MS) {
    lastPublish = millis();

    JsonDocument doc;
    // Without an AHT21 these are NAN, which would make the whole payload invalid JSON.
    if (!isnan(g_sensorData.temperature)) {
      doc["temperature"] = serialized(String(g_sensorData.temperature, 1));
      doc["humidity"] = serialized(String(g_sensorData.humidity, 1));
      doc["dew_point"] = serialized(String(g_sensorData.dewPoint, 1));
    }
    if (g_sensorData.aqi != 0) {
      doc["eco2"] = g_sensorData.eco2;
      doc["tvoc"] = g_sensorData.tvoc;
      doc["aqi"] = g_sensorData.aqi;
    } else {
      // No gas data. Null shows as "unknown" in Home Assistant, not a false 0.
      doc["eco2"] = nullptr;
      doc["tvoc"] = nullptr;
      doc["aqi"] = nullptr;
    }

    char payload[256];
    size_t n = serializeJson(doc, payload, sizeof(payload));
    mqttClient.publish(stateTopic, (const uint8_t*)payload, n, false);
  }
}
