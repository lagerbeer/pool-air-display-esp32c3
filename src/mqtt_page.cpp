#include "mqtt_page.h"

#include <WiFi.h>
#include <math.h>

#include "config.h"
#include "display.h"
#include "mqtt_handler.h"
#include "mqtt_sensors.h"

static WebServer* web = nullptr;

static const char PAGE_HEAD[] PROGMEM = R"HTML(<!DOCTYPE html><html><head><meta charset='UTF-8'><title>Pool Monitor</title><meta name='viewport' content='width=device-width'><meta http-equiv='refresh' content='10' id='refresh'><style>body{background:#000;color:#0f0;font-family:monospace;padding:10px;margin:0}input,button{display:block;width:100%;margin:5px 0;padding:8px;box-sizing:border-box}button{background:#0f0;color:#000;border:none;font-weight:bold;cursor:pointer}.circles{display:flex;flex-wrap:wrap;justify-content:center;gap:15px;margin:20px 0}.circle{width:150px;height:150px;border:3px solid #0f0;border-radius:50%;display:flex;flex-direction:column;justify-content:center;align-items:center;background:#000;position:relative}.circle.current{border-color:#ff0;box-shadow:0 0 15px #ff0}.circle .label{color:#0f0;font-size:11px;margin-bottom:5px}.circle .temp{font-size:32px;font-weight:bold;margin:5px 0}.circle .status{font-size:9px;color:#666;margin-top:5px}.circle .badge{position:absolute;top:5px;right:5px;background:#ff0;color:#000;font-size:8px;padding:2px 5px;border-radius:3px;font-weight:bold}.form-section{background:#222;padding:15px;margin:20px 0;border-radius:10px;max-width:400px;margin-left:auto;margin-right:auto}.del{background:#f00;color:#fff;padding:4px 8px;font-size:11px;border:none;cursor:pointer;margin-top:8px}h2,h3{text-align:center}.info{color:#666;font-size:10px;text-align:center;margin-top:20px}.info a{color:#0f0}</style><script>let userTyping = false;let refreshTimer;function disableRefresh() {  userTyping = true;  clearTimeout(refreshTimer);  let refresh = document.getElementById('refresh');  if(refresh) refresh.remove();}function enableRefresh() {  refreshTimer = setTimeout(function() {    if (!userTyping) location.reload();  }, 10000);}window.onload = function() {  let inputs = document.querySelectorAll('input[type=text], input:not([type=hidden])');  inputs.forEach(function(inp) {    inp.onfocus = disableRefresh;    inp.onblur = enableRefresh;  });};</script></head><body>)HTML";

static String escapeHtml(const char* s) {
  String out;
  for (; *s; s++) {
    switch (*s) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&#39;"; break;
      default: out += *s;
    }
  }
  return out;
}

static const char* cssColor(float tempF) {
  if (tempF < POOL_BLUE_BELOW_F) return "#00f";
  if (tempF <= POOL_RED_MAX_F) return "#f00";
  return "#0f0";
}

static void appendSensor(String& h, int i) {
  const MqttSensor& s = sensorlist_at(i);
  bool valid = !isnan(s.tempF);
  bool onDisplay = display_isShowingSensor(i);
  String label = escapeHtml(s.label);

  h += onDisplay ? "<div class='circle current'><span class='badge'>LIVE</span>" : "<div class='circle'>";
  h += "<div class='label'>" + label + "</div>";
  h += "<div class='temp' style='color:";
  h += valid ? cssColor(s.tempF) : "#666";
  h += "'>" + (valid ? String(s.tempF, 1) + "&deg;F" : String("--")) + "</div>";
  h += "<div class='status'>";
  h += valid ? "connected" : "waiting...";
  h += "</div><div style='display:flex;gap:6px'><form action='/unit' method='POST' style='margin:0'>";
  h += "<input type='hidden' name='id' value='" + String(i) + "'>";
  h += "<input type='hidden' name='u' value='" + String(s.celsius ? "F" : "C") + "'>";
  h += "<button class='del' style='background:#333' title='Unit this sensor sends. Tap to change.'>";
  h += s.celsius ? "sends &deg;C" : "sends &deg;F";
  h += "</button></form><form action='/delete' method='POST' style='margin:0'>";
  h += "<input type='hidden' name='id' value='" + String(i) + "'>";
  h += "<button class='del' data-label='" + label + "' ";
  h += "onclick='return confirm(\"Delete \"+this.dataset.label+\"?\")'>X</button></form></div></div>";
}

static void handlePage() {
  String h;
  h.reserve(sizeof(PAGE_HEAD) + 4096);
  h += FPSTR(PAGE_HEAD);
  h += "<h2>POOL MONITOR</h2>";

  int n = sensorlist_count();
  if (n > 0) {
    h += "<div class='circles'>";
    for (int i = 0; i < n; i++) appendSensor(h, i);
    h += "</div>";
  } else {
    h += "<p style='text-align:center;color:#666;margin:40px 0'>No sensors added yet</p>";
  }

  h += "<div class='form-section'><h3>Add Sensor</h3>";
  if (n < MQTT_SENSOR_MAX) {
    h += "<form action='/add' method='POST'>"
         "<input type='text' name='l' placeholder='Sensor Name' maxlength='19' required>"
         "<input type='text' name='t' placeholder='MQTT Topic' maxlength='79' required>"
         "<select name='u' style='display:block;width:100%;margin:5px 0;padding:8px'>"
         "<option value='C'>Sensor sends &deg;C</option><option value='F'>Sensor sends &deg;F</option></select>"
         "<button>ADD SENSOR</button></form>";
  } else {
    h += "<p style='text-align:center'>All " + String(MQTT_SENSOR_MAX) + " slots are used. Delete one to add another.</p>";
  }
  h += "</div><div style='text-align:center;margin:20px 0'>"
       "<form action='/clear' method='POST' style='display:inline-block'>"
       "<button style='background:#f00;color:#fff;width:auto;padding:10px 20px' "
       "onclick='return confirm(\"Delete ALL sensors?\")'>CLEAR ALL</button></form></div>";

  h += "<div class='info'>IP: " + WiFi.localIP().toString() + " | MQTT: ";
  h += mqtt_isConnected() ? "OK" : "DISCONNECTED";
  h += " | <a href='/'>Air quality</a></div></body></html>";
  web->send(200, "text/html", h);
}

static void backToPage() {
  web->sendHeader("Location", "/mqtt");
  web->send(303);
}

void mqttpage_register(WebServer& server) {
  web = &server;
  server.on("/mqtt", HTTP_GET, handlePage);
  server.on("/add", HTTP_POST, []() {
    String label = web->arg("l"), topic = web->arg("t");
    label.trim();
    topic.trim();
    sensorlist_add(label, topic, web->arg("u") != "F");
    backToPage();
  });
  server.on("/unit", HTTP_POST, []() {
    if (web->hasArg("id")) sensorlist_setCelsius(web->arg("id").toInt(), web->arg("u") != "F");
    backToPage();
  });
  server.on("/delete", HTTP_POST, []() {
    if (web->hasArg("id")) sensorlist_remove(web->arg("id").toInt());
    backToPage();
  });
  server.on("/clear", HTTP_POST, []() {
    sensorlist_clear();
    backToPage();
  });
}
