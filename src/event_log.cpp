#include "event_log.h"

#include <time.h>
#include <string.h>

#include "config.h"

static LogEntry buffer[EVENT_LOG_SIZE];
static size_t head = 0;
static size_t filled = 0;

void eventlog_begin() {
  head = 0;
  filled = 0;
}

void eventlog_add(LogLevel level, const char* message) {
  LogEntry& e = buffer[head];
  e.timestamp = (uint32_t)time(nullptr);
  e.uptimeMs = millis();
  e.level = level;
  strncpy(e.message, message, sizeof(e.message) - 1);
  e.message[sizeof(e.message) - 1] = '\0';

  head = (head + 1) % EVENT_LOG_SIZE;
  if (filled < EVENT_LOG_SIZE) filled++;

  const char* levelStr = level == LogLevel::LOG_ERROR ? "ERROR" : level == LogLevel::LOG_WARN ? "WARN" : "INFO";
  Serial.printf("[log][%s] %s\n", levelStr, message);
}

size_t eventlog_count() { return filled; }

const LogEntry& eventlog_at(size_t index) {
  size_t start = (filled < EVENT_LOG_SIZE) ? 0 : head;
  size_t idx = (start + index) % EVENT_LOG_SIZE;
  return buffer[idx];
}
