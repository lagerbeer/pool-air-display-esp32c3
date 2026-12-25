#pragma once

#include <Arduino.h>

#define POOL_PROBE_COUNT 2

struct PoolProbe {
  const char* topic;
  float tempF;  // NAN until the first valid reading arrives
};

extern PoolProbe g_poolProbes[POOL_PROBE_COUNT];

// Feeds an incoming MQTT message to the matching probe. Returns false if the
// topic isn't a pool topic or the payload isn't a number (Home Assistant
// publishes "unavailable" / "unknown" when a sensor drops out).
bool pool_handleMessage(const char* topic, const uint8_t* payload, unsigned int length);
