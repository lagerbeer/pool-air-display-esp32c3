#include "sensors.h"

#include <Wire.h>
#include <math.h>
#include <Adafruit_AHTX0.h>
#include <DFRobot_ENS160.h>

#include "config.h"
#include "event_log.h"

SensorData g_sensorData;

static Adafruit_AHTX0 aht;
static DFRobot_ENS160_I2C* ens160 = nullptr;

// Magnus-Tetens approximation, valid for typical indoor ranges.
static float computeDewPoint(float tempC, float humidityPct) {
  const float a = 17.27f, b = 237.7f;
  float alpha = (a * tempC) / (b + tempC) + logf(humidityPct / 100.0f);
  return (b * alpha) / (a - alpha);
}

bool sensors_begin() {
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);

  g_sensorData.ahtOk = aht.begin(&Wire);
  if (g_sensorData.ahtOk) {
    eventlog_add(LogLevel::LOG_INFO, "AHT21 sensor found");
  } else {
    Serial.println("[sensors] AHT21 not found");
    eventlog_add(LogLevel::LOG_ERROR, "AHT21 sensor not found");
  }

  uint8_t addr = ENS160_I2C_ADDR;
  ens160 = new DFRobot_ENS160_I2C(&Wire, addr);
  g_sensorData.ensOk = (ens160->begin() == 0);

  if (!g_sensorData.ensOk) {
    // Retry at the other common address (SDO pin strapping differs by board).
    addr = (addr == 0x53) ? 0x52 : 0x53;
    delete ens160;
    ens160 = new DFRobot_ENS160_I2C(&Wire, addr);
    g_sensorData.ensOk = (ens160->begin() == 0);
  }

  if (g_sensorData.ensOk) {
    ens160->setPWRMode(ENS160_STANDARD_MODE);
    char msg[64];
    snprintf(msg, sizeof(msg), "ENS160 sensor found (addr 0x%02X)", addr);
    eventlog_add(LogLevel::LOG_INFO, msg);
  } else {
    Serial.println("[sensors] ENS160 not found");
    eventlog_add(LogLevel::LOG_ERROR, "ENS160 sensor not found");
  }

  return g_sensorData.ahtOk || g_sensorData.ensOk;
}

void sensors_update() {
  if (g_sensorData.ahtOk) {
    sensors_event_t humidityEvent, tempEvent;
    if (aht.getEvent(&humidityEvent, &tempEvent)) {
      float t = tempEvent.temperature;
      float h = humidityEvent.relative_humidity;
      // AHT21's documented range is -40..85 C, 0..100% RH. Anything outside
      // that is a bad I2C read (bus noise), not a real reading - drop it
      // rather than let a garbage spike into the live value/history/MQTT.
      if (t >= -40.0f && t <= 85.0f && h >= 0.0f && h <= 100.0f) {
        g_sensorData.temperature = t;
        g_sensorData.humidity = h;
        g_sensorData.dewPoint = computeDewPoint(t, h);
      } else {
        eventlog_add(LogLevel::LOG_WARN, "AHT21 reading out of range, discarded");
      }
    }
  }

  if (g_sensorData.ensOk) {
    if (!isnan(g_sensorData.temperature) && !isnan(g_sensorData.humidity)) {
      ens160->setTempAndHum(g_sensorData.temperature, g_sensorData.humidity);
    }

    static uint8_t prevStatus = 0xFF;
    uint8_t status = ens160->getENS160Status();
    if (prevStatus != 0xFF && prevStatus != 0 && status == 0) {
      eventlog_add(LogLevel::LOG_INFO, "ENS160 warmed up, readings stabilized");
    }
    prevStatus = status;
    g_sensorData.ensStatus = status;

    g_sensorData.aqi = ens160->getAQI();
    g_sensorData.tvoc = ens160->getTVOC();
    g_sensorData.eco2 = ens160->getECO2();
  }

  g_sensorData.lastUpdateMs = millis();
}
