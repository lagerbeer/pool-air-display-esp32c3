#include "mqtt_page.h"

#include <WiFi.h>
#include <math.h>

#include "display.h"
#include "mqtt_handler.h"
#include "mqtt_sensors.h"
#include "settings.h"
#include "web_common.h"

static WebServer* web = nullptr;

static const char* cssColor(float tempF) {
  if (tempF < g_settings.blueBelowF) return "#00f";
  if (tempF <= g_settings.redMaxF) return "#f00";
  return "#0f0";
}

static void appendSensor(String& h, int i) {
  const MqttSensor& s = sensorlist_at(i);
  bool valid = !isnan(s.tempF);

  h += display_isShowingSensor(i) ? "<div class='circle current'><span class='badge'>LIVE</span>" : "<div class='circle'>";
  h += "<div class='label'>" + web_escapeHtml(s.label) + "</div>";
  h += "<div class='temp' style='color:";
  h += valid ? cssColor(s.tempF) : "#666";
  h += "'>";
  h += valid ? String(settings_displayTemp(s.tempF), 1) + (g_settings.fahrenheit ? "&deg;F" : "&deg;C") : String("--");
  h += "</div><div class='status'>";
  h += valid ? "connected" : "waiting...";
  h += "</div></div>";
}

static void handlePage() {
  String h;
  h.reserve(5000);
  h += "<!DOCTYPE html><html><head><meta charset='UTF-8'><title>MQTT Sensors</title>"
       "<meta name='viewport' content='width=device-width'><meta http-equiv='refresh' content='10'><style>";
  h += FPSTR(PAGE_STYLE);
  h += "</style></head><body><h2>MQTT SENSORS</h2>"
       "<div class='nav'>" + web_escapeHtml(g_settings.name) + " &middot; <a href='/'>Air quality</a> &middot; <a href='/settings'>Settings</a></div>";

  int n = sensorlist_count();
  if (n > 0) {
    h += "<div class='circles'>";
    for (int i = 0; i < n; i++) appendSensor(h, i);
    h += "</div>";
  } else {
    h += "<p style='text-align:center;color:#666;margin:40px 0'>No sensors yet. Add them under Settings.</p>";
  }

  h += "<div class='info'>IP: " + WiFi.localIP().toString() + " | MQTT: ";
  h += mqtt_isConnected() ? "OK" : "DISCONNECTED";
  h += "</div></body></html>";
  web->send(200, "text/html", h);
}

void mqttpage_register(WebServer& server) {
  web = &server;
  server.on("/mqtt", HTTP_GET, handlePage);
}
