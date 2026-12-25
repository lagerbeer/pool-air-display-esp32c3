#pragma once

#include <Arduino.h>

#define MQTT_SENSOR_MAX 5

// Temperature sensors managed on the /settings web page and saved in flash.
struct MqttSensor {
  char topic[80];
  char label[20];
  bool celsius;  // unit the sensor publishes in
  float raw;     // last reading as published, NAN until one arrives
  float tempF;   // the same reading in Fahrenheit, as shown everywhere
};

// Loads the saved list, or the defaults in config.h if none was ever saved.
void sensorlist_begin();

int sensorlist_count();
const MqttSensor& sensorlist_at(int index);

// Changes whenever a sensor is added, edited or removed, so the display can redraw.
uint32_t sensorlist_version();

bool sensorlist_add(const String& label, const String& topic, bool celsius);
bool sensorlist_update(int index, const String& label, const String& topic, bool celsius);
bool sensorlist_remove(int index);
void sensorlist_clear();

// Feeds an incoming MQTT message to every sensor using that topic.
void sensorlist_handleMessage(const char* topic, const uint8_t* payload, unsigned int length);
