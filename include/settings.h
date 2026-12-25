#pragma once

#include <Arduino.h>

// Everything that can be changed on the /settings page. Values come from
// config.h and secrets.h until a section is saved, then from flash.
struct Settings {
  // Display and clock
  char name[15];  // shown on every screen and web page, the hostname until one is set
  bool fahrenheit;
  float blueBelowF;
  float redMaxF;
  uint16_t pageSeconds;
  uint8_t rotation;    // 0-3, quarter turns
  uint8_t brightness;  // percent
  char timezone[48];   // POSIX TZ string

  // MQTT broker
  char mqttHost[64];
  uint16_t mqttPort;
  char mqttUser[64];
  char mqttPass[64];

  // Network
  char wifiSsid[33];
  char wifiPass[65];
  char hostname[32];
};

extern Settings g_settings;

void settings_begin();

// Each section is saved separately, so the others keep following the defaults.
void settings_saveDisplay();
void settings_saveMqtt();
void settings_saveNetwork();

// Converts to the unit chosen for the screens and web pages.
float settings_displayTemp(float tempF);
