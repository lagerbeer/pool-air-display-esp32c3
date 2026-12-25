#pragma once

#include <Arduino.h>

struct HistoryPoint {
  uint32_t timestamp;  // unix epoch seconds (0 if not yet NTP-synced)
  float temperature;
  float humidity;
  uint16_t eco2;
  uint16_t tvoc;
  uint8_t aqi;
};

void history_begin();

// Call every loop() iteration; internally throttled to HISTORY_INTERVAL_MS.
void history_update();

size_t history_count();

// index 0 = oldest stored point, history_count()-1 = newest.
const HistoryPoint& history_at(size_t index);
