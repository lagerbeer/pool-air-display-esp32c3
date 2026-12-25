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
#include "settings.h"

static unsigned long lastSensorRead = 0;
static unsigned long lastWifiAttempt = 0;
static bool wasWifiConnected = false;
static bool mdnsStarted = false;
static bool otaStarted = false;

static void startMdnsIfNeeded() {
  if (mdnsStarted) return;
  if (MDNS.begin(g_settings.hostname)) {
    MDNS.addService("http", "tcp", WEB_SERVER_PORT);
    mdnsStarted = true;
    char msg[64];
    snprintf(msg, sizeof(msg), "mDNS started: %s.local", g_settings.hostname);
    eventlog_add(LogLevel::LOG_INFO, msg);
  }
}

// WiFi firmware updates, only if a password is set in secrets.h.
static void otaMaintain() {
#ifdef OTA_PASSWORD
  if (!otaStarted) {
    if (WiFi.status() != WL_CONNECTED) return;
    ArduinoOTA.setHostname(g_settings.hostname);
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
  // Alternate between the saved network and the one built into the firmware, so
  // a typo on the settings page can't lock the device out.
  static bool tryBuiltIn = false;
  tryBuiltIn = !tryBuiltIn;
  const char* ssid = tryBuiltIn ? WIFI_SSID : g_settings.wifiSsid;
  const char* pass = tryBuiltIn ? WIFI_PASSWORD : g_settings.wifiPass;
  Serial.printf("[wifi] (re)connecting to %s...\n", ssid);
  WiFi.disconnect();
  WiFi.begin(ssid, pass);
}

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);  // never stall the loop when no computer is listening
#endif
  delay(200);
  Serial.println("\n[boot] MQTT + Air display");

  eventlog_begin();
  eventlog_add(LogLevel::LOG_INFO, "Booted");

  settings_begin();
  sensorlist_begin();
  display_begin();
  sensors_begin();

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // mains powered: lower latency, and OTA uploads stop timing out
  WiFi.begin(g_settings.wifiSsid, g_settings.wifiPass);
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
  configTzTime(g_settings.timezone, "pool.ntp.org", "time.google.com");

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
