#pragma once

#include <Arduino.h>

struct SensorData {
  float temperature = NAN;
  float humidity = NAN;
  float dewPoint = NAN;
  uint16_t eco2 = 0;
  uint16_t tvoc = 0;
  uint8_t aqi = 0;
  bool ahtOk = false;
  bool ensOk = false;
  uint8_t ensStatus = 3;  // raw ENS160 status: 0=normal, 1=warm-up, 2=start-up, 3=unknown/invalid
  unsigned long lastUpdateMs = 0;
};

extern SensorData g_sensorData;

// Initializes I2C and both sensors. Returns true if at least one sensor was found.
bool sensors_begin();

// Reads both sensors and updates g_sensorData. Feeds AHT21 readings into the
// ENS160 as temperature/humidity compensation before reading gas values.
void sensors_update();
