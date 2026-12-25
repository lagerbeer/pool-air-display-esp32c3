#pragma once

#include <Arduino.h>

enum class LogLevel : uint8_t { LOG_INFO, LOG_WARN, LOG_ERROR };

struct LogEntry {
  uint32_t timestamp;     // unix epoch seconds (0 if not yet NTP-synced)
  unsigned long uptimeMs;
  LogLevel level;
  char message[64];
};

void eventlog_begin();
void eventlog_add(LogLevel level, const char* message);
size_t eventlog_count();

// index 0 = oldest stored entry, eventlog_count()-1 = newest.
const LogEntry& eventlog_at(size_t index);
