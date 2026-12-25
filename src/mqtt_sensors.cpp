#include "mqtt_sensors.h"

#include <Preferences.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "mqtt_handler.h"

// Same namespace and keys as the original display firmware, so its list carries over.
static const char* PREFS_NAMESPACE = "pool-data";

static MqttSensor sensors[MQTT_SENSOR_MAX];
static int count = 0;
static uint32_t version = 0;

static void setReading(MqttSensor& s, float raw) {
  s.raw = raw;
  s.tempF = s.celsius ? raw * 1.8f + 32.0f : raw;  // NAN stays NAN
}

static void append(const char* label, const char* topic, bool celsius) {
  MqttSensor& s = sensors[count++];
  strlcpy(s.label, label, sizeof(s.label));
  strlcpy(s.topic, topic, sizeof(s.topic));
  s.celsius = celsius;
  setReading(s, NAN);
}

static void save() {
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, false);
  prefs.putInt("count", count);
  for (int i = 0; i < count; i++) {
    prefs.putString(("t" + String(i)).c_str(), sensors[i].topic);
    prefs.putString(("l" + String(i)).c_str(), sensors[i].label);
    prefs.putBool(("c" + String(i)).c_str(), sensors[i].celsius);
  }
  prefs.end();
}

void sensorlist_begin() {
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, false);
  int saved = prefs.getInt("count", -1);
  for (int i = 0; i < saved && i < MQTT_SENSOR_MAX; i++) {
    append(prefs.getString(("l" + String(i)).c_str(), "").c_str(),
           prefs.getString(("t" + String(i)).c_str(), "").c_str(),
           prefs.getBool(("c" + String(i)).c_str(), true));
  }
  prefs.end();

  if (saved < 0) {
    append(DEFAULT_SENSOR_1_LABEL, DEFAULT_SENSOR_1_TOPIC, DEFAULT_SENSOR_1_CELSIUS);
    append(DEFAULT_SENSOR_2_LABEL, DEFAULT_SENSOR_2_TOPIC, DEFAULT_SENSOR_2_CELSIUS);
  }
}

int sensorlist_count() { return count; }
const MqttSensor& sensorlist_at(int index) { return sensors[index]; }
uint32_t sensorlist_version() { return version; }

static bool validEntry(const String& label, const String& topic) {
  // A cut-off topic would never match, so refuse it instead.
  return label.length() && topic.length() && topic.length() < sizeof(sensors[0].topic);
}

static void unsubscribeIfUnused(const char* topic) {
  for (int i = 0; i < count; i++) {
    if (strcmp(sensors[i].topic, topic) == 0) return;
  }
  mqtt_unsubscribe(topic);
}

bool sensorlist_add(const String& label, const String& topic, bool celsius) {
  if (count >= MQTT_SENSOR_MAX || !validEntry(label, topic)) return false;
  append(label.c_str(), topic.c_str(), celsius);
  version++;
  save();
  mqtt_subscribe(sensors[count - 1].topic);
  return true;
}

bool sensorlist_update(int index, const String& label, const String& topic, bool celsius) {
  if (index < 0 || index >= count || !validEntry(label, topic)) return false;
  MqttSensor& s = sensors[index];
  char oldTopic[sizeof(s.topic)];
  strlcpy(oldTopic, s.topic, sizeof(oldTopic));
  bool topicChanged = topic != oldTopic;

  strlcpy(s.label, label.c_str(), sizeof(s.label));
  strlcpy(s.topic, topic.c_str(), sizeof(s.topic));
  s.celsius = celsius;
  setReading(s, topicChanged ? NAN : s.raw);
  version++;
  save();

  if (topicChanged) {
    unsubscribeIfUnused(oldTopic);
    mqtt_subscribe(s.topic);
  }
  return true;
}

bool sensorlist_remove(int index) {
  if (index < 0 || index >= count) return false;
  char topic[sizeof(sensors[0].topic)];
  strlcpy(topic, sensors[index].topic, sizeof(topic));

  for (int i = index; i < count - 1; i++) sensors[i] = sensors[i + 1];
  count--;
  version++;
  save();
  unsubscribeIfUnused(topic);
  return true;
}

void sensorlist_clear() {
  while (count > 0) sensorlist_remove(count - 1);
}

void sensorlist_handleMessage(const char* topic, const uint8_t* payload, unsigned int length) {
  char text[24];
  size_t n = length < sizeof(text) - 1 ? length : sizeof(text) - 1;
  memcpy(text, payload, n);
  text[n] = '\0';

  // Home Assistant publishes "unavailable" / "unknown" when a sensor drops out.
  char* end = nullptr;
  float value = strtof(text, &end);
  if (end == text || !isfinite(value)) return;

  for (int i = 0; i < count; i++) {
    if (strcmp(topic, sensors[i].topic) == 0) setReading(sensors[i], value);
  }
}
