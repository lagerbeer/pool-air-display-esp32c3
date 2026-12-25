#pragma once

#include <Arduino.h>

// Look shared by the MQTT sensors and Settings pages.
extern const char PAGE_STYLE[];

String web_escapeHtml(const char* s);
