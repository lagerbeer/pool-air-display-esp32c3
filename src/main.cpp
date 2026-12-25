#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <time.h>

#include "config.h"
#include "secrets.h"
#include "sensors.h"
#include "history.h"
#include "event_log.h"
#include "web_dashboard.h"
#include "mqtt_handler.h"
#include "display.h"
#include "mqtt_sensors.h"

static unsigned long lastSensorRead = 0;
static unsigned long lastWifiAttempt = 0;
static bool wasWifiConnected = false;
static bool mdnsStarted = false;
static bool otaStarted = false;

static void startMdnsIfNeeded() {
  if (mdnsStarted) return;
  if (MDNS.begin(MDNS_HOSTNAME)) {
    MDNS.addService("http", "tcp", WEB_SERVER_PORT);
    mdnsStarted = true;
    eventlog_add(LogLevel::LOG_INFO, "mDNS started: " MDNS_HOSTNAME ".local");
  }
}

// WiFi firmware updates, only if a password is set in secrets.h.
static void otaMaintain() {
#ifdef OTA_PASSWORD
  if (!otaStarted) {
    if (WiFi.status() != WL_CONNECTED) return;
    ArduinoOTA.setHostname(MDNS_HOSTNAME);
    ArduinoOTA.setPassword(OTA_PASSWORD);
    ArduinoOTA.onStart([]() { display_message("Updating..."); });
    ArduinoOTA.begin();
    otaStarted = true;
  }
  ArduinoOTA.handle();
#endif
}

static void wifiMaintain() {
  bool connected = WiFi.status() == WL_CONNECTED;

  if (connected && !wasWifiConnected) {
    char msg[64];
    snprintf(msg, sizeof(msg), "WiFi connected, ip=%s", WiFi.localIP().toString().c_str());
    eventlog_add(LogLevel::LOG_INFO, msg);
    startMdnsIfNeeded();
  } else if (!connected && wasWifiConnected) {
    eventlog_add(LogLevel::LOG_WARN, "WiFi connection lost");
  }
  wasWifiConnected = connected;

  if (connected) return;
  if (millis() - lastWifiAttempt < WIFI_RECONNECT_INTERVAL_MS) return;
  lastWifiAttempt = millis();
  Serial.printf("[wifi] (re)connecting to %s...\n", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);  // never stall the loop when no computer is listening
#endif
  delay(200);
  Serial.println("\n[boot] Pool + Air display");

  eventlog_begin();
  eventlog_add(LogLevel::LOG_INFO, "Booted");

  sensorlist_begin();
  display_begin();
  sensors_begin();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("[wifi] connecting");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(250);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n[wifi] connected, ip=%s\n", WiFi.localIP().toString().c_str());
    char msg[64];
    snprintf(msg, sizeof(msg), "WiFi connected, ip=%s", WiFi.localIP().toString().c_str());
    eventlog_add(LogLevel::LOG_INFO, msg);
    wasWifiConnected = true;
    startMdnsIfNeeded();
  } else {
    Serial.println("\n[wifi] not connected yet, will keep retrying in background");
    eventlog_add(LogLevel::LOG_WARN, "WiFi not connected at boot, retrying in background");
    wasWifiConnected = false;
  }

  // time() stays UTC epoch for history timestamps (the dashboard converts to the
  // viewer's local time in JS); the timezone only affects the on-screen clock.
  configTzTime(TIMEZONE, "pool.ntp.org", "time.google.com");

  web_begin();
  mqtt_begin();
  history_begin();

  sensors_update();
}

void loop() {
  wifiMaintain();
  otaMaintain();
  web_handleClient();
  mqtt_loop();

  if (millis() - lastSensorRead >= SENSOR_READ_INTERVAL_MS) {
    lastSensorRead = millis();
    sensors_update();
  }

  history_update();
  display_update();
}
