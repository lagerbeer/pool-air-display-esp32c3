#include "settings.h"

#include <Preferences.h>

#include "config.h"
#include "secrets.h"

Settings g_settings;

static const char* PREFS_NAMESPACE = "settings";

static void loadString(Preferences& prefs, const char* key, char* out, size_t size, const char* fallback) {
  strlcpy(out, prefs.isKey(key) ? prefs.getString(key).c_str() : fallback, size);
}

void settings_begin() {
  Settings& s = g_settings;
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, false);

  s.fahrenheit = prefs.getBool("fahrenheit", TEMP_IN_FAHRENHEIT);
  s.blueBelowF = prefs.getFloat("blueBelow", TEMP_BLUE_BELOW_F);
  s.redMaxF = prefs.getFloat("redMax", TEMP_RED_MAX_F);
  s.pageSeconds = prefs.getUShort("pageSec", DISPLAY_PAGE_SECONDS);
  s.rotation = prefs.getUChar("rotation", DISPLAY_ROTATION);
  s.brightness = prefs.getUChar("brightness", DISPLAY_BRIGHTNESS);
  loadString(prefs, "timezone", s.timezone, sizeof(s.timezone), TIMEZONE);

  loadString(prefs, "mqttHost", s.mqttHost, sizeof(s.mqttHost), MQTT_HOST);
  s.mqttPort = prefs.getUShort("mqttPort", MQTT_PORT);
  loadString(prefs, "mqttUser", s.mqttUser, sizeof(s.mqttUser), MQTT_USERNAME);
  loadString(prefs, "mqttPass", s.mqttPass, sizeof(s.mqttPass), MQTT_PASSWORD);

  loadString(prefs, "wifiSsid", s.wifiSsid, sizeof(s.wifiSsid), WIFI_SSID);
  loadString(prefs, "wifiPass", s.wifiPass, sizeof(s.wifiPass), WIFI_PASSWORD);
  loadString(prefs, "hostname", s.hostname, sizeof(s.hostname), MDNS_HOSTNAME);
  loadString(prefs, "name", s.name, sizeof(s.name), s.hostname);
  prefs.end();
}

void settings_saveDisplay() {
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, false);
  prefs.putString("name", g_settings.name);
  prefs.putBool("fahrenheit", g_settings.fahrenheit);
  prefs.putFloat("blueBelow", g_settings.blueBelowF);
  prefs.putFloat("redMax", g_settings.redMaxF);
  prefs.putUShort("pageSec", g_settings.pageSeconds);
  prefs.putUChar("rotation", g_settings.rotation);
  prefs.putUChar("brightness", g_settings.brightness);
  prefs.putString("timezone", g_settings.timezone);
  prefs.end();
}

void settings_saveMqtt() {
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, false);
  prefs.putString("mqttHost", g_settings.mqttHost);
  prefs.putUShort("mqttPort", g_settings.mqttPort);
  prefs.putString("mqttUser", g_settings.mqttUser);
  prefs.putString("mqttPass", g_settings.mqttPass);
  prefs.end();
}

void settings_saveNetwork() {
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, false);
  prefs.putString("wifiSsid", g_settings.wifiSsid);
  prefs.putString("wifiPass", g_settings.wifiPass);
  prefs.putString("hostname", g_settings.hostname);
  prefs.end();
}

float settings_displayTemp(float tempF) {
  return g_settings.fahrenheit ? tempF : (tempF - 32.0f) / 1.8f;
}
