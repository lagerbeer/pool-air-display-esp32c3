#include "pool_data.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"

PoolProbe g_poolProbes[POOL_PROBE_COUNT] = {
  { POOL_TEMP_1_TOPIC, NAN },
  { POOL_TEMP_2_TOPIC, NAN },
};

bool pool_handleMessage(const char* topic, const uint8_t* payload, unsigned int length) {
  for (PoolProbe& probe : g_poolProbes) {
    if (strcmp(topic, probe.topic) != 0) continue;

    char text[24];
    size_t n = length < sizeof(text) - 1 ? length : sizeof(text) - 1;
    memcpy(text, payload, n);
    text[n] = '\0';

    char* end = nullptr;
    float value = strtof(text, &end);
    if (end == text || !isfinite(value)) return false;

    probe.tempF = POOL_TOPIC_IS_CELSIUS ? value * 9.0f / 5.0f + 32.0f : value;
    return true;
  }
  return false;
}
