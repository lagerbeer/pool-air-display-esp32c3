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
static uint8_t ensAddr = ENS160_I2C_ADDR;

// Magnus-Tetens approximation, valid for typical indoor ranges.
static float computeDewPoint(float tempC, float humidityPct) {
  const float a = 17.27f, b = 237.7f;
  float alpha = (a * tempC) / (b + tempC) + logf(humidityPct / 100.0f);
  return (b * alpha) / (a - alpha);
}

static int ensReadByte(uint8_t reg) {
  Wire.beginTransmission(ensAddr);
  Wire.write(reg);
  if (Wire.endTransmission() != 0 || Wire.requestFrom(ensAddr, (uint8_t)1) != 1) return -1;
  return Wire.read();
}

static void ensLogState(LogLevel level, const char* when) {
  char msg[64];
  snprintf(msg, sizeof(msg), "ENS160 %s: mode=%d status=0x%02X aqi=%d", when, ensReadByte(ENS160_OPMODE_REG),
           ensReadByte(ENS160_DATA_STATUS_REG) & 0xFF, ensReadByte(ENS160_DATA_AQI_REG));
  eventlog_add(level, msg);
}

// The ENS160 can answer on I2C without measuring, for example after a power dip.
// A valid AQI is 1-5, so a lasting 0 means no data: reset the chip and restart it.
static void ensWatchdog() {
  static const uint8_t ENS160_RESET_MODE = 0xF0;
  static const unsigned long FIRST_RETRY_MS = 30000, LATER_RETRY_MS = 300000, STABLE_MS = 60000;
  static unsigned long lastGood = 0, lastReset = 0, goodSince = 0;
  static int resets = 0;
  unsigned long now = millis();

  if (g_sensorData.aqi != 0) {
    if (resets == 0) {
      lastGood = now;
      return;
    }
    if (goodSince == 0) goodSince = now;
    if (now - goodSince >= STABLE_MS) {
      eventlog_add(LogLevel::LOG_INFO, "ENS160 is measuring again");
      resets = 0;
      goodSince = 0;
      lastGood = now;
      return;
    }
    // A failing sensor gives a few wild readings after a reset, then stops. Hold
    // values back until they have kept coming for a while.
    g_sensorData.aqi = 0;
    g_sensorData.tvoc = 0;
    g_sensorData.eco2 = 0;
    return;
  }
  goodSince = 0;
  if (now - lastGood < FIRST_RETRY_MS) return;
  if (resets > 0 && now - lastReset < (resets < 3 ? FIRST_RETRY_MS : LATER_RETRY_MS)) return;

  bool log = resets < 3;  // keep retrying quietly after that
  if (log) ensLogState(LogLevel::LOG_WARN, "no data");
  ens160->setPWRMode(ENS160_RESET_MODE);
  delay(50);
  ens160->setPWRMode(ENS160_IDLE_MODE);
  ens160->setINTMode(0);
  ens160->setPWRMode(ENS160_STANDARD_MODE);
  if (log) ensLogState(LogLevel::LOG_INFO, "after reset");
  resets++;
  lastReset = now;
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

  uint8_t& addr = ensAddr;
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
    g_sensorData.ensStatus = status;

    g_sensorData.aqi = ens160->getAQI();
    g_sensorData.tvoc = ens160->getTVOC();
    g_sensorData.eco2 = ens160->getECO2();
    ensWatchdog();

    if (prevStatus != 0xFF && prevStatus != 0 && status == 0 && g_sensorData.aqi != 0) {
      eventlog_add(LogLevel::LOG_INFO, "ENS160 warmed up, readings stabilized");
    }
    prevStatus = status;
  }

  g_sensorData.lastUpdateMs = millis();
}
