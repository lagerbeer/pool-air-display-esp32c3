#pragma once

// Non-secret device/app configuration. WiFi and MQTT credentials live in secrets.h
// (copy secrets_example.h to secrets.h and fill in your own values).

// Device identity
#define DEVICE_NAME         "Air Quality Sensor"
#define DEVICE_MODEL         "ESP32-C3 ENS160+AHT21"
#define DEVICE_MANUFACTURER  "DIY"

// I2C pins for the ENS160 + AHT21. The display owns GPIO 4-9 (see build_flags in
// platformio.ini), including the C3's default I2C pins 8/9, so the sensor board
// lives on GPIO 0/1. GPIO 3 and 10 are also free if those are taken.
#define I2C_SDA_PIN 0
#define I2C_SCL_PIN 1

// ENS160 I2C address: 0x53 if SDO pin is tied to VCC, 0x52 if tied to GND.
// sensors_begin() tries this address first, then falls back to the other one.
#define ENS160_I2C_ADDR 0x53

// Timing
#define SENSOR_READ_INTERVAL_MS    2000
#define MQTT_PUBLISH_INTERVAL_MS   15000
#define WIFI_RECONNECT_INTERVAL_MS 10000
#define MQTT_RECONNECT_INTERVAL_MS 5000

// In-RAM history for the dashboard charts (lost on reboot - not written to
// flash, to avoid wear). HISTORY_SIZE * HISTORY_INTERVAL_MS = window covered.
// Defaults: 5 min * 288 points = 24 hours. Tune freely, e.g. 60000/720 for
// 1 min resolution over 12 hours.
#define HISTORY_INTERVAL_MS 300000
#define HISTORY_SIZE        288

// In-RAM event log (WiFi/MQTT/sensor status changes) shown on the dashboard.
#define EVENT_LOG_SIZE 50

// mDNS hostname - device reachable at http://<MDNS_HOSTNAME>.local
// Default, see /settings. platformio.ini overrides it for additional boards.
#ifndef MDNS_HOSTNAME
#define MDNS_HOSTNAME "pool-air"
#endif

// Epoch time below this is treated as "NTP hasn't synced yet" (2023-11-14).
// Used to avoid recording history/log timestamps before the clock is real.
#define NTP_SANE_EPOCH 1700000000UL

// MQTT topics
#define MQTT_TOPIC_PREFIX   "air_sensors"
#define HA_DISCOVERY_PREFIX "homeassistant"

// MQTT temperature sensors shown on first boot. After that the list is managed on
// the /settings web page and saved in flash, and these are ignored.
#define DEFAULT_SENSOR_1_LABEL "Sensor 1"
#define DEFAULT_SENSOR_1_TOPIC "pool_temps/feeds/sensor/pool_temp_1/state"
#define DEFAULT_SENSOR_1_CELSIUS true  // unit the sensor publishes in
#define DEFAULT_SENSOR_2_LABEL "Sensor 2"
#define DEFAULT_SENSOR_2_TOPIC "pool_temps/feeds/sensor/pool_temp_2/state"
#define DEFAULT_SENSOR_2_CELSIUS true

// The values below are defaults. All of them can be changed on the /settings page.

// Temperature colors: blue below the first value, red up to and including the
// second, green above it.
#define TEMP_BLUE_BELOW_F 70.0f
#define TEMP_RED_MAX_F    79.0f
#define TEMP_IN_FAHRENHEIT true

#define DISPLAY_ROTATION     0    // 0-3, quarter turns
#define DISPLAY_BRIGHTNESS   100  // percent
#define DISPLAY_PAGE_SECONDS 10   // time on each of the four screens

// POSIX timezone for the on-screen clock (US Eastern with daylight saving).
#define TIMEZONE "EST5EDT,M3.2.0,M11.1.0"

#define DISPLAY_REFRESH_INTERVAL_MS 1000  // not on the settings page

// Web server
#define WEB_SERVER_PORT 80
