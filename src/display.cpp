#include "display.h"

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <math.h>
#include <time.h>

#include "config.h"
#include "pool_data.h"
#include "sensors.h"

static TFT_eSPI tft;

static const int CENTER = 120;
static const uint8_t PAGE_COUNT = 4;

static uint8_t page = 0;
static unsigned long lastPageSwitch = 0;
static unsigned long lastRefresh = 0;
static int lastLayout = -1;  // page + state last drawn; a change forces a full redraw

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

static void drawClock() {
  time_t now = time(nullptr);
  if (now < (time_t)NTP_SANE_EPOCH) return;
  struct tm local;
  localtime_r(&now, &local);
  char buf[6];
  strftime(buf, sizeof(buf), "%H:%M", &local);
  text(buf, CENTER, 214, 2, TFT_LIGHTGREY, 48);
}

// ---- Pool screens ----

static uint16_t poolColor(float tempF) {
  if (tempF < POOL_BLUE_BELOW_F) return TFT_BLUE;
  if (tempF <= POOL_RED_MAX_F) return TFT_RED;
  return TFT_GREEN;
}

static void drawPoolPage(uint8_t index, bool full) {
  float tempF = g_poolProbes[index].tempF;

  if (full) {
    border(TFT_GREEN);
    text("Pool", CENTER, 52, 4, TFT_GREEN);
    text("Probe " + String(index + 1), CENTER, 180, 4, TFT_GREEN);
    if (isnan(tempF)) text("Linking...", CENTER, 112, 4, TFT_LIGHTGREY);
  }

  bool online = WiFi.status() == WL_CONNECTED;
  text(online ? String(WiFi.RSSI()) + " dBm" : String("No WiFi"), CENTER, 24, 2, TFT_LIGHTGREY, 64);

  if (!isnan(tempF)) {
    uint16_t color = poolColor(tempF);
    const int x = CENTER - 6;
    String value(tempF, 1);
    text(value, x, 112, 7, color, 170);
    // Font 7 has no degree sign. This stays inside the padded area above, so the
    // next text() call erases it if the number's width changes.
    int degreeX = x + tft.textWidth(value, 7) / 2 + 7;
    tft.drawCircle(degreeX, 94, 5, color);
    tft.drawCircle(degreeX, 94, 4, color);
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
    text("Air Quality", CENTER, 44, 4, TFT_CYAN);
    if (!d.ensOk) text("No ENS160", CENTER, 96, 4, TFT_LIGHTGREY);
    text("Temp", 74, 156, 2, TFT_LIGHTGREY);
    text("Humidity", 166, 156, 2, TFT_LIGHTGREY);
  }
  border(color);

  if (d.ensOk) {
    text(String(d.aqi), CENTER, 90, 7, color, 40);
    text(ensWarmingUp() ? "Warming up" : aqiLabel(d.aqi), CENTER, 132, 4, color, 150);
  }

  float temp = AIR_TEMP_IN_FAHRENHEIT ? d.temperature * 9.0f / 5.0f + 32.0f : d.temperature;
  const char* unit = AIR_TEMP_IN_FAHRENHEIT ? " F" : " C";
  text(isnan(temp) ? String("--") : String(temp, 1) + unit, 74, 178, 4, TFT_WHITE, 88);
  text(isnan(d.humidity) ? String("--") : String(d.humidity, 0) + "%", 166, 178, 4, TFT_WHITE, 80);
  drawClock();
}

static void drawGasPage(bool full) {
  const SensorData& d = g_sensorData;

  if (full) {
    border(TFT_CYAN);
    text("eCO2  ppm", CENTER, 36, 2, TFT_CYAN);
    text("TVOC  ppb", CENTER, 130, 2, TFT_CYAN);
    tft.drawFastHLine(40, 112, 160, TFT_DARKGREY);
    if (!d.ensOk) {
      text("No ENS160", CENTER, 76, 4, TFT_LIGHTGREY);
      text("No ENS160", CENTER, 168, 4, TFT_LIGHTGREY);
    }
  }

  if (d.ensOk) {
    text(String(d.eco2), CENTER, 76, 7, bandColor(d.eco2, 800, 1000, 1500), 170);
    text(String(d.tvoc), CENTER, 168, 7, bandColor(d.tvoc, 150, 500, 1500), 170);
  }
  drawClock();
}

// ---- Public API ----

void display_begin() {
  tft.init();  // also switches the backlight (TFT_BL) on
  tft.setRotation(DISPLAY_ROTATION);
  tft.fillScreen(TFT_BLACK);
  border(TFT_CYAN);
  text("Pool + Air", CENTER, 100, 4, TFT_CYAN);
  text("Connecting...", CENTER, 136, 2, TFT_LIGHTGREY);
}

void display_update() {
  unsigned long now = millis();
  if (lastLayout < 0) {
    lastPageSwitch = now;
  } else if (now - lastPageSwitch >= DISPLAY_PAGE_INTERVAL_MS) {
    page = (page + 1) % PAGE_COUNT;
    lastPageSwitch = now;
  } else if (now - lastRefresh < DISPLAY_REFRESH_INTERVAL_MS) {
    return;
  }
  lastRefresh = now;

  bool hasData = page < POOL_PROBE_COUNT ? !isnan(g_poolProbes[page].tempF) : g_sensorData.ensOk;
  int layout = page * 2 + (hasData ? 1 : 0);
  bool full = layout != lastLayout;
  lastLayout = layout;
  if (full) tft.fillScreen(TFT_BLACK);

  switch (page) {
    case 0:
    case 1: drawPoolPage(page, full); break;
    case 2: drawAirPage(full); break;
    default: drawGasPage(full); break;
  }
}
