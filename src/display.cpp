#include "display.h"

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <math.h>
#include <time.h>

#include "config.h"
#include "mqtt_sensors.h"
#include "sensors.h"
#include "settings.h"

static TFT_eSPI tft;

static const int CENTER = 120;
static const uint8_t BACKLIGHT_CHANNEL = 0;
static const uint8_t SENSOR_PAGES = 2;  // followed by the two air screens
static const uint8_t PAGE_COUNT = 4;

static uint8_t page = 0;
static unsigned long lastPageSwitch = 0;
static unsigned long lastRefresh = 0;
static uint32_t lastLayout = UINT32_MAX;  // what was last drawn; a change forces a full redraw

// Text is drawn over a black background padded to padWidth, so values refresh
// in place without clearing (and flickering) the whole screen.
static void text(const String& s, int x, int y, int font, uint16_t color, int padWidth = 0) {
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(color, TFT_BLACK);
  tft.setTextPadding(padWidth);
  tft.drawString(s, x, y, font);
}

static void border(uint16_t color) {
  tft.drawCircle(CENTER, CENTER, 117, color);
  tft.drawCircle(CENTER, CENTER, 116, color);
}

// Which device this is, at the top of every screen. The circle is narrow there, so
// a name that is too wide is cut short.
static void drawName() {
  String name = g_settings.name;
  while (name.length() > 1 && tft.textWidth(name, 2) > 100) name.remove(name.length() - 1);
  text(name, CENTER, 24, 2, TFT_YELLOW);
}

static void drawClock() {
  time_t now = time(nullptr);
  if (now < (time_t)NTP_SANE_EPOCH) return;
  struct tm local;
  localtime_r(&now, &local);
  char buf[6];
  strftime(buf, sizeof(buf), "%H:%M", &local);
  text(buf, CENTER, 214, 2, TFT_LIGHTGREY, 48);
}

// ---- MQTT sensor screens ----

static uint16_t tempColor(float tempF) {
  if (tempF < g_settings.blueBelowF) return TFT_BLUE;
  if (tempF <= g_settings.redMaxF) return TFT_RED;
  return TFT_GREEN;
}

// Splits the sensors over the two screens: the first gets the extra one.
static void sensorRange(uint8_t screen, int& first, int& n) {
  int total = sensorlist_count();
  int half = (total + 1) / 2;
  first = screen == 0 ? 0 : half;
  n = screen == 0 ? half : total - half;
}

static void drawTemp(float tempF, int y, int font, int padWidth) {
  if (isnan(tempF)) {
    text("--", CENTER, y, 4, TFT_LIGHTGREY);
    return;
  }
  const int x = CENTER - 6;
  uint16_t color = tempColor(tempF);
  String value(settings_displayTemp(tempF), 1);
  text(value, x, y, font, color, padWidth);
  // These fonts have no degree sign. This stays inside the padded area above, so
  // the next text() call erases it if the number's width changes.
  int radius = font == 7 ? 5 : 3;
  int degreeX = x + tft.textWidth(value, font) / 2 + radius + 2;
  int degreeY = y - (font == 7 ? 18 : 7);
  tft.drawCircle(degreeX, degreeY, radius, color);
  tft.drawCircle(degreeX, degreeY, radius - 1, color);
}

static void drawSensorPage(uint8_t screen, bool full) {
  int first, n;
  sensorRange(screen, first, n);

  if (full) border(TFT_GREEN);

  if (n == 0) {
    if (full) {
      text("Add sensors at", CENTER, 96, 4, TFT_WHITE);
      text(WiFi.localIP().toString() + "/settings", CENTER, 130, 2, TFT_WHITE);
    }
  } else if (n == 1) {
    const MqttSensor& s = sensorlist_at(first);
    if (full) {
      text("Temps", CENTER, 52, 4, TFT_GREEN);
      int font = tft.textWidth(s.label, 4) <= 150 ? 4 : 2;
      text(s.label, CENTER, 174, font, TFT_GREEN);
    }
    bool online = WiFi.status() == WL_CONNECTED;
    text(online ? String(WiFi.RSSI()) + " dBm" : String("No WiFi"), CENTER, 197, 2, TFT_LIGHTGREY, 64);
    drawTemp(s.tempF, 112, 7, 170);
  } else if (n == 2) {
    for (int i = 0; i < 2; i++) {
      const MqttSensor& s = sensorlist_at(first + i);
      if (full) text(s.label, CENTER, i == 0 ? 42 : 130, 2, TFT_GREEN);
      drawTemp(s.tempF, i == 0 ? 78 : 166, 7, 170);
    }
    if (full) tft.drawFastHLine(40, 114, 160, TFT_DARKGREY);
  } else {
    for (int i = 0; i < n; i++) {
      const MqttSensor& s = sensorlist_at(first + i);
      if (full) text(s.label, CENTER, 40 + i * 54, 2, TFT_GREEN);
      drawTemp(s.tempF, 63 + i * 54, 4, 110);
    }
  }
  drawClock();
}

// ---- Air screens ----

// Same bands and colors as the web dashboard.
static uint16_t bandColor(uint16_t value, uint16_t good, uint16_t slight, uint16_t moderate) {
  if (value <= good) return TFT_GREEN;
  if (value <= slight) return TFT_YELLOW;
  if (value <= moderate) return TFT_ORANGE;
  return TFT_RED;
}

static uint16_t aqiColor(uint8_t aqi) {
  switch (aqi) {
    case 1: return TFT_GREEN;
    case 2: return TFT_GREENYELLOW;
    case 3: return TFT_YELLOW;
    case 4: return TFT_ORANGE;
    case 5: return TFT_RED;
    default: return TFT_LIGHTGREY;
  }
}

static const char* aqiLabel(uint8_t aqi) {
  switch (aqi) {
    case 1: return "Excellent";
    case 2: return "Good";
    case 3: return "Moderate";
    case 4: return "Poor";
    case 5: return "Unhealthy";
    default: return "--";
  }
}

static bool ensWarmingUp() {
  return g_sensorData.ensStatus == 1 || g_sensorData.ensStatus == 2;
}

static void drawAirPage(bool full) {
  const SensorData& d = g_sensorData;
  uint16_t color = d.ensOk ? aqiColor(d.aqi) : TFT_LIGHTGREY;

  if (full) {
    text("Air Quality", CENTER, 46, 4, TFT_CYAN);
    if (d.aqi == 0) text(d.ensOk ? "No gas data" : "No ENS160", CENTER, 96, 4, TFT_LIGHTGREY);
    text("Temp", 74, 156, 2, TFT_LIGHTGREY);
    text("Humidity", 166, 156, 2, TFT_LIGHTGREY);
  }
  border(color);

  if (d.aqi != 0) {
    text(String(d.aqi), CENTER, 90, 7, color, 40);
    text(ensWarmingUp() ? "Warming up" : aqiLabel(d.aqi), CENTER, 132, 4, color, 150);
  }

  float temp = g_settings.fahrenheit ? d.temperature * 9.0f / 5.0f + 32.0f : d.temperature;
  const char* unit = g_settings.fahrenheit ? " F" : " C";
  text(isnan(temp) ? String("--") : String(temp, 1) + unit, 74, 178, 4, TFT_WHITE, 88);
  text(isnan(d.humidity) ? String("--") : String(d.humidity, 0) + "%", 166, 178, 4, TFT_WHITE, 80);
  drawClock();
}

static void drawGasPage(bool full) {
  const SensorData& d = g_sensorData;

  if (full) {
    border(TFT_CYAN);
    text("eCO2  ppm", CENTER, 42, 2, TFT_CYAN);
    text("TVOC  ppb", CENTER, 130, 2, TFT_CYAN);
    tft.drawFastHLine(40, 112, 160, TFT_DARKGREY);
    if (d.aqi == 0) {
      const char* reason = d.ensOk ? "No data" : "No ENS160";
      text(reason, CENTER, 76, 4, TFT_LIGHTGREY);
      text(reason, CENTER, 168, 4, TFT_LIGHTGREY);
    }
  }

  if (d.aqi != 0) {
    text(String(d.eco2), CENTER, 76, 7, bandColor(d.eco2, 800, 1000, 1500), 170);
    text(String(d.tvoc), CENTER, 168, 7, bandColor(d.tvoc, 150, 500, 1500), 170);
  }
  drawClock();
}

// ---- Public API ----

void display_applySettings() {
  tft.setRotation(g_settings.rotation);
  ledcWrite(BACKLIGHT_CHANNEL, g_settings.brightness * 255 / 100);
  lastLayout = UINT32_MAX;
}

void display_begin() {
  tft.init();
  // Take the backlight pin over from TFT_eSPI, which only switches it on or off.
  ledcSetup(BACKLIGHT_CHANNEL, 5000, 8);
  ledcAttachPin(TFT_BL, BACKLIGHT_CHANNEL);
  display_applySettings();
  tft.fillScreen(TFT_BLACK);
  border(TFT_CYAN);
  text("MQTT + Air", CENTER, 100, 4, TFT_CYAN);
  text("Connecting...", CENTER, 136, 2, TFT_LIGHTGREY);
}

void display_message(const char* message) {
  tft.fillScreen(TFT_BLACK);
  text(message, CENTER, CENTER, 4, TFT_CYAN);
  lastLayout = UINT32_MAX;
}

bool display_isShowingSensor(int index) {
  if (page >= SENSOR_PAGES) return false;
  int first, n;
  sensorRange(page, first, n);
  return index >= first && index < first + n;
}

// Everything that decides which labels are on screen, packed into one number.
static uint32_t currentLayout() {
  uint32_t state = 0;
  if (page < SENSOR_PAGES) {
    int first, n;
    sensorRange(page, first, n);
    for (int i = 0; i < n; i++) {
      if (!isnan(sensorlist_at(first + i).tempF)) state |= 1u << i;
    }
  } else {
    state = g_sensorData.ensOk | (g_sensorData.aqi != 0) << 1;
  }
  return (sensorlist_version() << 8) | (page << 5) | state;
}

void display_update() {
  unsigned long now = millis();
  static bool started = false;
  bool secondSensorPageEmpty = sensorlist_count() < 2;

  if (!started) {
    started = true;
    lastPageSwitch = now;
  } else if (now - lastPageSwitch >= g_settings.pageSeconds * 1000UL || (page == 1 && secondSensorPageEmpty)) {
    page = (page + 1) % PAGE_COUNT;
    if (page == 1 && secondSensorPageEmpty) page = 2;
    lastPageSwitch = now;
  } else if (now - lastRefresh < DISPLAY_REFRESH_INTERVAL_MS) {
    return;
  }
  lastRefresh = now;

  uint32_t layout = currentLayout();
  bool full = layout != lastLayout;
  lastLayout = layout;
  if (full) tft.fillScreen(TFT_BLACK);

  switch (page) {
    case 0:
    case 1: drawSensorPage(page, full); break;
    case 2: drawAirPage(full); break;
    default: drawGasPage(full); break;
  }
  if (full) drawName();
}
