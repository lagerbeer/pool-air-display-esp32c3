#include "settings_page.h"

#include <WiFi.h>
#include <math.h>
#include <time.h>

#include "display.h"
#include "mqtt_handler.h"
#include "mqtt_sensors.h"
#include "settings.h"
#include "web_common.h"

static WebServer* web = nullptr;

struct Zone { const char* name; const char* tz; };
static const Zone ZONES[] = {
  { "US Eastern", "EST5EDT,M3.2.0,M11.1.0" },
  { "US Central", "CST6CDT,M3.2.0,M11.1.0" },
  { "US Mountain", "MST7MDT,M3.2.0,M11.1.0" },
  { "Arizona", "MST7" },
  { "US Pacific", "PST8PDT,M3.2.0,M11.1.0" },
  { "Alaska", "AKST9AKDT,M3.2.0,M11.1.0" },
  { "Hawaii", "HST10" },
  { "UTC", "UTC0" },
  { "UK / Ireland", "GMT0BST,M3.5.0/1,M10.5.0" },
  { "Central Europe", "CET-1CEST,M3.5.0,M10.5.0/3" },
};

// ---- Page ----

static String input(const char* label, const char* name, const String& value, const char* attrs = "type='text' required") {
  return String("<label>") + label + "<input name='" + name + "' value='" + web_escapeHtml(value.c_str()) + "' " + attrs + "></label>";
}

static String option(const char* value, const char* text, bool selected) {
  return String("<option value='") + value + (selected ? "' selected>" : "'>") + text + "</option>";
}

static String unitSelect(bool celsius) {
  return "<label>Unit it sends<select name='u'>" + option("C", "&deg;C", celsius) + option("F", "&deg;F", !celsius) + "</select></label>";
}

static void appendSensors(String& h) {
  int n = sensorlist_count();
  h += "<div class='form-section'><h3>MQTT sensors</h3>";
  for (int i = 0; i < n; i++) {
    const MqttSensor& s = sensorlist_at(i);
    h += "<details><summary>" + web_escapeHtml(s.label) + "</summary><form action='/settings/sensor' method='POST'>";
    h += "<input type='hidden' name='id' value='" + String(i) + "'>";
    h += input("Name", "l", s.label, "type='text' maxlength='19' required");
    h += input("MQTT topic", "t", s.topic, "type='text' maxlength='79' required");
    h += unitSelect(s.celsius);
    h += "<button>SAVE</button></form><form action='/settings/sensor/delete' method='POST'>";
    h += "<input type='hidden' name='id' value='" + String(i) + "'>";
    h += "<button class='danger' data-label='" + web_escapeHtml(s.label) + "' ";
    h += "onclick='return confirm(\"Delete \"+this.dataset.label+\"?\")'>DELETE</button></form></details>";
  }
  if (n < MQTT_SENSOR_MAX) {
    h += "<details><summary>+ Add a sensor</summary><form action='/settings/sensor/add' method='POST'>";
    h += input("Name", "l", "", "type='text' maxlength='19' required");
    h += input("MQTT topic", "t", "", "type='text' maxlength='79' required");
    h += unitSelect(true) + "<button>ADD SENSOR</button></form></details>";
  } else {
    h += "<p class='note'>All " + String(MQTT_SENSOR_MAX) + " slots are used. Delete one to add another.</p>";
  }
  if (n > 0) {
    h += "<form action='/settings/sensor/clear' method='POST'><button class='danger' "
         "onclick='return confirm(\"Delete ALL sensors?\")'>DELETE ALL SENSORS</button></form>";
  }
  h += "</div>";
}

static void appendDisplay(String& h) {
  const Settings& s = g_settings;
  h += "<div class='form-section'><h3>Display and clock</h3><form action='/settings/display' method='POST'>";
  h += input("Name on screen", "label", s.name, "type='text' maxlength='14' required");
  h += "<label>Show temperatures in<select name='unit'>" + option("F", "&deg;F", s.fahrenheit) + option("C", "&deg;C", !s.fahrenheit) + "</select></label>";
  h += input("Blue below (&deg;F)", "blue", String(s.blueBelowF, 1), "type='number' step='0.1' min='-100' max='300' required");
  h += input("Red up to, green above (&deg;F)", "red", String(s.redMaxF, 1), "type='number' step='0.1' min='-100' max='300' required");
  h += input("Seconds per screen", "page", String(s.pageSeconds), "type='number' min='2' max='600' required");
  h += input("Brightness (%)", "bright", String(s.brightness), "type='number' min='5' max='100' required");
  h += "<label>Rotation<select name='rot'>";
  for (int i = 0; i < 4; i++) h += option(String(i).c_str(), (String(i * 90) + "&deg;").c_str(), s.rotation == i);
  h += "</select></label><label>Time zone<select name='tz'>";
  bool known = false;
  for (const Zone& z : ZONES) {
    bool selected = strcmp(z.tz, s.timezone) == 0;
    known |= selected;
    h += option(z.tz, z.name, selected);
  }
  if (!known) h += option(web_escapeHtml(s.timezone).c_str(), "Custom", true);
  h += "</select></label><button>SAVE</button></form></div>";
}

static void appendConnections(String& h) {
  const Settings& s = g_settings;
  const char* keepPassword = "type='password' maxlength='63' autocomplete='new-password' placeholder='Leave blank to keep current'";

  h += "<div class='form-section'><h3>MQTT broker</h3><p class='note'>Status: ";
  h += mqtt_isConnected() ? "connected" : "disconnected";
  h += "</p><form action='/settings/mqtt' method='POST'>";
  h += input("Address", "host", s.mqttHost, "type='text' maxlength='63' required");
  h += input("Port", "port", String(s.mqttPort), "type='number' min='1' max='65535' required");
  h += input("Username (blank if none)", "user", s.mqttUser, "type='text' maxlength='63'");
  h += input("Password", "pass", "", keepPassword);
  h += "<button>SAVE</button></form></div>";

  h += "<div class='form-section'><h3>WiFi and network name</h3><form action='/settings/network' method='POST'>";
  h += input("WiFi network", "ssid", s.wifiSsid, "type='text' maxlength='32' required");
  h += input("WiFi password", "pass", "", keepPassword);
  h += input("Network name", "name", s.hostname, "type='text' maxlength='31' pattern='[A-Za-z0-9]([A-Za-z0-9\\-]*[A-Za-z0-9])?' required");
  h += "<p class='note'>The device is found at http://&lt;name&gt;.local. If the new WiFi fails, it goes back to the "
       "network built into the firmware.</p><button>SAVE AND RESTART</button></form></div>";
}

static void handlePage() {
  String h;
  h.reserve(13000);
  h += "<!DOCTYPE html><html><head><meta charset='UTF-8'><title>Settings</title>"
       "<meta name='viewport' content='width=device-width'><style>";
  h += FPSTR(PAGE_STYLE);
  h += "</style></head><body><h2>SETTINGS</h2>"
       "<div class='nav'>" + web_escapeHtml(g_settings.name) + " &middot; <a href='/'>Air quality</a> &middot; <a href='/mqtt'>MQTT sensors</a></div>";
  if (web->hasArg("saved")) h += "<p class='saved'>Saved</p>";
  if (web->hasArg("error")) h += "<p class='saved' style='color:#f55'>Not saved: check the values and try again</p>";
  appendSensors(h);
  appendDisplay(h);
  appendConnections(h);
  h += "<div class='form-section'><h3>Device</h3><p class='note'>IP " + WiFi.localIP().toString();
  h += " &middot; WiFi " + String(WiFi.RSSI()) + " dBm &middot; up " + String(millis() / 60000) + " min &middot; built " __DATE__ "</p>";
  h += "<form action='/settings/restart' method='POST'><button class='danger' "
       "onclick='return confirm(\"Restart the device?\")'>RESTART</button></form></div></body></html>";
  web->send(200, "text/html", h);
}

// ---- Form actions ----

static void done(bool ok) {
  web->sendHeader("Location", ok ? "/settings?saved=1" : "/settings?error=1");
  web->send(303);
}

static void restart() {
  web->send(200, "text/html",
            "<!DOCTYPE html><html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width'>"
            "<title>Restarting</title></head><body style='background:#000;color:#0f0;font-family:monospace;text-align:center'>"
            "<h2>RESTARTING</h2><p>Give it about 15 seconds, then open<br><a style='color:#0f0' href='http://" +
            String(g_settings.hostname) + ".local/settings'>http://" + String(g_settings.hostname) + ".local/settings</a></p></body></html>");
  delay(500);
  ESP.restart();
}

static String trimmed(const char* name) {
  String value = web->arg(name);
  value.trim();
  return value;
}

template <size_t N>
static bool fits(const String& value, const char (&)[N]) { return value.length() < N; }

static void saveDisplay() {
  float blue = web->arg("blue").toFloat(), red = web->arg("red").toFloat();
  String tz = web->arg("tz"), label = trimmed("label");
  if (!web->hasArg("blue") || !web->hasArg("red") || !isfinite(blue) || !isfinite(red) || blue > red ||
      !tz.length() || !fits(tz, g_settings.timezone) ||
      !label.length() || !fits(label, g_settings.name)) {
    return done(false);
  }
  strlcpy(g_settings.name, label.c_str(), sizeof(g_settings.name));
  g_settings.fahrenheit = web->arg("unit") != "C";
  g_settings.blueBelowF = blue;
  g_settings.redMaxF = red;
  g_settings.pageSeconds = constrain(web->arg("page").toInt(), 2, 600);
  g_settings.brightness = constrain(web->arg("bright").toInt(), 5, 100);
  g_settings.rotation = constrain(web->arg("rot").toInt(), 0, 3);
  strlcpy(g_settings.timezone, tz.c_str(), sizeof(g_settings.timezone));
  settings_saveDisplay();
  setenv("TZ", g_settings.timezone, 1);
  tzset();
  display_applySettings();
  done(true);
}

static void saveMqtt() {
  String host = trimmed("host"), user = trimmed("user"), pass = web->arg("pass");
  long port = web->arg("port").toInt();
  if (!host.length() || port < 1 || port > 65535 || !fits(host, g_settings.mqttHost) ||
      !fits(user, g_settings.mqttUser) || !fits(pass, g_settings.mqttPass)) {
    return done(false);
  }
  strlcpy(g_settings.mqttHost, host.c_str(), sizeof(g_settings.mqttHost));
  g_settings.mqttPort = port;
  strlcpy(g_settings.mqttUser, user.c_str(), sizeof(g_settings.mqttUser));
  if (pass.length()) strlcpy(g_settings.mqttPass, pass.c_str(), sizeof(g_settings.mqttPass));
  settings_saveMqtt();
  mqtt_applySettings();
  done(true);
}

static bool validHostname(const String& name) {
  if (!name.length() || !fits(name, g_settings.hostname) || name[0] == '-' || name[name.length() - 1] == '-') return false;
  for (char c : name) {
    if (!isalnum((unsigned char)c) && c != '-') return false;
  }
  return true;
}

static void saveNetwork() {
  String ssid = web->arg("ssid"), pass = web->arg("pass"), name = trimmed("name");
  if (!ssid.length() || !fits(ssid, g_settings.wifiSsid) || !validHostname(name) ||
      (pass.length() && pass.length() < 8) || !fits(pass, g_settings.wifiPass)) {
    return done(false);
  }
  strlcpy(g_settings.wifiSsid, ssid.c_str(), sizeof(g_settings.wifiSsid));
  if (pass.length()) strlcpy(g_settings.wifiPass, pass.c_str(), sizeof(g_settings.wifiPass));
  strlcpy(g_settings.hostname, name.c_str(), sizeof(g_settings.hostname));
  settings_saveNetwork();
  restart();
}

// Browsers send Origin with every form post. Refusing other origins stops some
// other website from submitting these forms through a visitor's browser.
static void onPost(const char* path, void (*handler)()) {
  web->on(path, HTTP_POST, [handler]() {
    String origin = web->header("Origin");
    if (origin.length() && origin != "http://" + web->hostHeader()) {
      web->send(403, "text/plain", "Forbidden");
      return;
    }
    handler();
  });
}

void settingspage_register(WebServer& server) {
  web = &server;
  static const char* headers[] = { "Origin" };
  server.collectHeaders(headers, 1);

  server.on("/settings", HTTP_GET, handlePage);
  onPost("/settings/sensor", []() {
    done(web->hasArg("id") && sensorlist_update(web->arg("id").toInt(), trimmed("l"), trimmed("t"), web->arg("u") != "F"));
  });
  onPost("/settings/sensor/add", []() { done(sensorlist_add(trimmed("l"), trimmed("t"), web->arg("u") != "F")); });
  onPost("/settings/sensor/delete", []() { done(web->hasArg("id") && sensorlist_remove(web->arg("id").toInt())); });
  onPost("/settings/sensor/clear", []() {
    sensorlist_clear();
    done(true);
  });
  onPost("/settings/display", saveDisplay);
  onPost("/settings/mqtt", saveMqtt);
  onPost("/settings/network", saveNetwork);
  onPost("/settings/restart", restart);
}
