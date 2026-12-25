#include "history.h"

#include <time.h>

#include "config.h"
#include "sensors.h"

static HistoryPoint buffer[HISTORY_SIZE];
static size_t head = 0;   // next write index
static size_t filled = 0; // number of valid points (caps at HISTORY_SIZE)
static unsigned long lastPush = 0;
static bool pushedOnce = false;

void history_begin() {
  head = 0;
  filled = 0;
  pushedOnce = false;
}

void history_update() {
  if (pushedOnce && millis() - lastPush < HISTORY_INTERVAL_MS) return;

  uint32_t now = (uint32_t)time(nullptr);
  if (now < NTP_SANE_EPOCH) {
    // NTP hasn't finished syncing yet - wait rather than store a point with
    // a bogus near-zero timestamp, which would wreck the chart's time axis.
    return;
  }

  pushedOnce = true;
  lastPush = millis();

  HistoryPoint p;
  p.timestamp = now;
  p.temperature = g_sensorData.temperature;
  p.humidity = g_sensorData.humidity;
  p.eco2 = g_sensorData.eco2;
  p.tvoc = g_sensorData.tvoc;
  p.aqi = g_sensorData.aqi;

  buffer[head] = p;
  head = (head + 1) % HISTORY_SIZE;
  if (filled < HISTORY_SIZE) filled++;
}

size_t history_count() { return filled; }

const HistoryPoint& history_at(size_t index) {
  size_t start = (filled < HISTORY_SIZE) ? 0 : head;
  size_t idx = (start + index) % HISTORY_SIZE;
  return buffer[idx];
}
