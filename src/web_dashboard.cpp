#include "web_dashboard.h"

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

#include "config.h"
#include "sensors.h"
#include "history.h"
#include "event_log.h"
#include "mqtt_page.h"
#include "settings.h"
#include "settings_page.h"

static WebServer server(WEB_SERVER_PORT);

static const char* aqiText(uint8_t aqi) {
  switch (aqi) {
    case 1: return "Excellent";
    case 2: return "Good";
    case 3: return "Moderate";
    case 4: return "Poor";
    case 5: return "Unhealthy";
    default: return "No data";
  }
}

static const char PAGE_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Air Quality Sensor</title>
<style>
  :root { color-scheme: light dark; }
  body { font-family: -apple-system, Segoe UI, Roboto, sans-serif; background:#0f172a; color:#e2e8f0; margin:0; padding:24px; }
  h1 { font-size: 1.4rem; margin-bottom: 4px; }
  .sub { color:#94a3b8; margin-bottom:16px; font-size:0.85rem; }
  .trend { font-size:0.9rem; margin-left:4px; }
  .trend.up { color:#f87171; }
  .trend.down { color:#60a5fa; }
  .trend.flat { color:#64748b; }
  .minmax { font-size:0.68rem; color:#64748b; margin-top:2px; }
  .status { margin-top:24px; font-size:0.8rem; color:#64748b; }
  .badge { display:inline-block; padding:2px 8px; border-radius:999px; font-size:0.75rem; margin-left:8px; }
  .ok { background:#166534; color:#bbf7d0; }
  .warn { background:#854d0e; color:#fef08a; }

  .device-panel { background:#000; border:1px solid #1f2937; border-radius:22px; padding:20px 26px 22px; max-width:900px; }
  .device-header { display:flex; justify-content:space-between; align-items:center; min-height:20px; }
  .unit-toggle { display:flex; gap:4px; }
  .gauge-row { display:flex; align-items:center; justify-content:center; gap:6px; flex-wrap:wrap; }
  .side-stat { display:flex; flex-direction:column; align-items:center; gap:2px; min-width:88px; }
  .side-value { font-size:1.7rem; font-weight:600; margin-top:4px; }
  .side-unit { font-size:0.9rem; color:#94a3b8; margin-left:2px; }
  .side-label { font-size:0.68rem; color:#64748b; text-transform:uppercase; letter-spacing:.05em; margin-top:2px; }
  .gauge-wrap { position:relative; width:260px; max-width:60vw; }
  .gauge-svg { width:100%; display:block; }
  .gauge-center { position:absolute; left:0; right:0; top:56%; text-align:center; }
  .gauge-label { font-size:0.72rem; color:#94a3b8; text-transform:uppercase; letter-spacing:.1em; }
  .gauge-value { font-size:2.4rem; font-weight:700; line-height:1; }
  .gauge-sub { font-size:0.82rem; color:#94a3b8; margin-top:2px; }
  .reading-row { display:flex; gap:20px; margin-top:22px; flex-wrap:wrap; }
  .reading-col { flex:1; min-width:220px; }
  .reading-value { font-size:2.1rem; font-weight:700; }
  .reading-unit { font-size:0.95rem; color:#94a3b8; margin-left:4px; }
  .reading-label { font-size:0.72rem; color:#94a3b8; text-transform:uppercase; letter-spacing:.05em; margin:2px 0 8px; }
  .severity-bar { display:flex; gap:4px; }
  .seg { flex:1; text-align:center; font-size:0.62rem; padding:5px 2px; border-radius:5px; color:#0f172a; font-weight:700; opacity:0.4; transition:opacity .2s, transform .2s; }
  .seg.active { opacity:1; box-shadow:0 0 0 2px #fff inset; transform:translateY(-2px); }
  .seg.good { background:#22c55e; }
  .seg.slight { background:#eab308; }
  .seg.moderate { background:#f97316; }
  .seg.serious { background:#ef4444; }
  .dew-row { margin-top:18px; text-align:center; font-size:0.82rem; color:#94a3b8; }
  .dew-row .dew-value { color:#e2e8f0; font-weight:600; }
  .chart-card { background:#1e293b; border-radius:12px; padding:18px; margin-top:24px; max-width:900px; }
  .chart-header { display:flex; flex-wrap:wrap; gap:8px; justify-content:space-between; align-items:center; margin-bottom:12px; font-size:0.85rem; color:#cbd5e1; }
  .metric-btns { display:flex; gap:6px; flex-wrap:wrap; }
  .metric-btn { background:#334155; color:#cbd5e1; border:none; border-radius:6px; padding:4px 10px; font-size:0.75rem; cursor:pointer; }
  .metric-btn.active { background:#0ea5e9; color:#fff; }
  #chart { width:100%; height:220px; display:block; }
  .log { max-height:220px; overflow-y:auto; font-size:0.78rem; font-family: ui-monospace, Consolas, monospace; }
  .log-row { padding:4px 0; border-bottom:1px solid #334155; display:flex; gap:10px; }
  .log-time { color:#64748b; white-space:nowrap; }
  .log-info { color:#93c5fd; }
  .log-warn { color:#fde047; }
  .log-error { color:#fca5a5; }
</style>
</head>
<body>
  <h1 id="device">Air Quality Sensor</h1>
  <div class="sub">ENS160 + AHT21 &middot; ESP32-C3 &middot; <a href="/mqtt" style="color:#38bdf8">MQTT sensors</a> &middot; <a href="/settings" style="color:#38bdf8">Settings</a></div>

  <div class="device-panel">
    <div class="device-header">
      <div class="unit-toggle" id="unitToggle">
        <button class="metric-btn active" data-unit="C">&deg;C</button>
        <button class="metric-btn" data-unit="F">&deg;F</button>
      </div>
      <div>
        <span id="conn" class="badge warn">connecting&hellip;</span>
        <span id="warmup" class="badge warn" style="display:none;">ENS160 warming up</span>
      </div>
    </div>

    <div class="gauge-row">
      <div class="side-stat">
        <svg viewBox="0 0 24 24" width="22" height="22"><rect x="10" y="3" width="4" height="12" rx="2" fill="none" stroke="#4ade80" stroke-width="2"/><circle cx="12" cy="18" r="4" fill="#4ade80"/></svg>
        <div class="side-value"><span id="temp">--</span><span class="side-unit temp-unit-label">&deg;C</span><span id="temp-trend" class="trend"></span></div>
        <div class="side-label">Temperature</div>
        <div class="minmax" id="temp-minmax">Min -- &middot; Max --</div>
      </div>

      <div class="gauge-wrap">
        <svg class="gauge-svg" viewBox="0 0 200 115">
          <defs>
            <linearGradient id="gaugeGrad" x1="0%" y1="0%" x2="100%" y2="0%">
              <stop offset="0%" stop-color="#22c55e"/>
              <stop offset="25%" stop-color="#84cc16"/>
              <stop offset="50%" stop-color="#eab308"/>
              <stop offset="75%" stop-color="#f97316"/>
              <stop offset="100%" stop-color="#ef4444"/>
            </linearGradient>
          </defs>
          <path d="M 14 100 A 86 86 0 1 1 186 100" fill="none" stroke="url(#gaugeGrad)" stroke-width="15" stroke-linecap="round"/>
          <circle id="gaugeMarker" cx="14" cy="100" r="7" fill="#fff" stroke="#0f172a" stroke-width="2"/>
        </svg>
        <div class="gauge-center">
          <div class="gauge-label">AQI</div>
          <div class="gauge-value"><span id="aqi">--</span><span id="aqi-trend" class="trend"></span></div>
          <div class="gauge-sub" id="aqiText">--</div>
        </div>
      </div>

      <div class="side-stat">
        <svg viewBox="0 0 24 24" width="22" height="22"><path d="M12 3 C 8 9, 5 12, 5 16 a7 7 0 0 0 14 0 C 19 12, 16 9, 12 3 Z" fill="#38bdf8"/></svg>
        <div class="side-value"><span id="hum">--</span><span class="side-unit">%</span><span id="hum-trend" class="trend"></span></div>
        <div class="side-label">Humidity</div>
        <div class="minmax" id="hum-minmax">Min -- &middot; Max --</div>
      </div>
    </div>

    <div class="reading-row">
      <div class="reading-col">
        <div class="reading-value"><span id="eco2">--</span><span class="reading-unit">ppm</span><span id="eco2-trend" class="trend"></span></div>
        <div class="reading-label">eCO2 &middot; <span class="minmax" id="eco2-minmax" style="display:inline;margin:0;">Min -- &middot; Max --</span></div>
        <div class="severity-bar" id="eco2Bar">
          <div class="seg good">Good</div>
          <div class="seg slight">Slight</div>
          <div class="seg moderate">Moderate</div>
          <div class="seg serious">Serious</div>
        </div>
      </div>
      <div class="reading-col">
        <div class="reading-value"><span id="tvoc">--</span><span class="reading-unit">ppb</span><span id="tvoc-trend" class="trend"></span></div>
        <div class="reading-label">TVOC &middot; <span class="minmax" id="tvoc-minmax" style="display:inline;margin:0;">Min -- &middot; Max --</span></div>
        <div class="severity-bar" id="tvocBar">
          <div class="seg good">Good</div>
          <div class="seg slight">Slight</div>
          <div class="seg moderate">Moderate</div>
          <div class="seg serious">Serious</div>
        </div>
      </div>
    </div>

    <div class="dew-row">Dew Point <span class="dew-value" id="dew">--</span><span class="temp-unit-label">&deg;C</span> &middot; <span id="comfort">--</span></div>
    <div class="minmax" id="aqi-minmax" style="display:none;">Min -- &middot; Max --</div>
  </div>

  <div class="chart-card">
    <div class="chart-header">
      <span id="chartTitle">Temperature</span>
      <span id="chartBadge" class="badge warn" style="display:none;">not updating</span>
      <div class="metric-btns">
        <button class="metric-btn active" data-metric="temp">Temp</button>
        <button class="metric-btn" data-metric="hum">Humidity</button>
        <button class="metric-btn" data-metric="eco2">eCO2</button>
        <button class="metric-btn" data-metric="tvoc">TVOC</button>
        <button class="metric-btn" data-metric="aqi">AQI</button>
      </div>
    </div>
    <canvas id="chart"></canvas>
  </div>

  <div class="chart-card">
    <div class="chart-header"><span>Event Log</span><span id="logBadge" class="badge warn" style="display:none;">not updating</span></div>
    <div id="log" class="log"></div>
  </div>

  <div class="status">Uptime: <span id="uptime">--</span>s &middot; Wi-Fi RSSI: <span id="rssi">--</span> dBm &middot; Free heap: <span id="heap">--</span> bytes &middot; ENS160: <span id="sstatus">--</span> &middot; AHT21: <span id="astatus">--</span></div>
<script>
function comfortText(dp) {
  if (dp < 10) return 'Dry';
  if (dp < 12.8) return 'Very comfortable';
  if (dp < 15.6) return 'Comfortable';
  if (dp < 18.3) return 'Okay';
  if (dp < 20.6) return 'Somewhat humid';
  if (dp < 23.9) return 'Humid';
  if (dp < 26) return 'Very humid';
  return 'Oppressive';
}

let tempUnit = 'C';
try { tempUnit = localStorage.getItem('tempUnit') || 'C'; } catch (e) { /* ignore */ }

function cToF(c) { return c * 9 / 5 + 32; }
function tempUnitLabel() { return tempUnit === 'F' ? '°F' : '°C'; }
function fmtTemp(c) { return (tempUnit === 'F' ? cToF(c) : c).toFixed(1); }

let lastData = null;
function applyTempUnit() {
  document.querySelectorAll('.temp-unit-label').forEach(el => el.textContent = tempUnitLabel());
  if (lastData) {
    document.getElementById('temp').textContent = fmtTemp(lastData.temperature);
    const dp = lastData.dew_point;
    document.getElementById('dew').textContent = isFinite(dp) ? fmtTemp(dp) : '--';
  }
  updateMinMax();
  if (currentMetric === 'temp') drawChart();
}
document.querySelectorAll('.temp-unit-label').forEach(el => el.textContent = tempUnitLabel());

document.querySelectorAll('#unitToggle .metric-btn').forEach(btn => {
  if (btn.dataset.unit === tempUnit) btn.classList.add('active'); else btn.classList.remove('active');
  btn.addEventListener('click', () => {
    tempUnit = btn.dataset.unit;
    try { localStorage.setItem('tempUnit', tempUnit); } catch (e) { /* ignore */ }
    document.querySelectorAll('#unitToggle .metric-btn').forEach(b => b.classList.toggle('active', b === btn));
    applyTempUnit();
  });
});

let trendBaseline = {};
function trendArrow(key, current, deadband) {
  const el = document.getElementById(key + '-trend');
  if (!el) return;
  const past = trendBaseline[key];
  if (past === undefined || past === null || current === undefined || current === null) {
    el.textContent = '';
    return;
  }
  const delta = current - past;
  if (Math.abs(delta) < deadband) { el.textContent = '—'; el.className = 'trend flat'; }
  else if (delta > 0) { el.textContent = '▲'; el.className = 'trend up'; }
  else { el.textContent = '▼'; el.className = 'trend down'; }
}

const eco2Bands = [{ max: 800, label: 'good' }, { max: 1000, label: 'slight' }, { max: 1500, label: 'moderate' }, { max: Infinity, label: 'serious' }];
const tvocBands = [{ max: 150, label: 'good' }, { max: 500, label: 'slight' }, { max: 1500, label: 'moderate' }, { max: Infinity, label: 'serious' }];

function updateSeverityBar(prefix, value, bands) {
  const bar = document.getElementById(prefix + 'Bar');
  if (!bar) return;
  let idx = bands.findIndex(b => value <= b.max);
  if (idx < 0) idx = bands.length - 1;
  if (value === null) idx = -1;
  Array.from(bar.children).forEach((seg, i) => seg.classList.toggle('active', i === idx));
}

function updateGauge(aqi) {
  const clamped = Math.max(1, Math.min(5, aqi || 1));
  const angleRad = (180 - (clamped - 1) / 4 * 180) * Math.PI / 180;
  const cx = 100, cy = 100, r = 86;
  const marker = document.getElementById('gaugeMarker');
  if (marker) {
    marker.setAttribute('cx', cx + r * Math.cos(angleRad));
    marker.setAttribute('cy', cy - r * Math.sin(angleRad));
  }
}

async function refresh() {
  try {
    const r = await fetch('/data');
    const d = await r.json();
    if (!d.aqi) d.eco2 = d.tvoc = d.aqi = null;  // the sensor has no gas data
    lastData = d;
    document.getElementById('temp').textContent = fmtTemp(d.temperature);
    document.getElementById('hum').textContent = d.humidity.toFixed(1);
    document.getElementById('eco2').textContent = d.eco2 ?? '--';
    document.getElementById('tvoc').textContent = d.tvoc ?? '--';
    document.getElementById('aqi').textContent = d.aqi ?? '--';
    document.getElementById('aqiText').textContent = d.aqi_text;
    updateGauge(d.aqi);
    updateSeverityBar('eco2', d.eco2, eco2Bands);
    updateSeverityBar('tvoc', d.tvoc, tvocBands);
    document.getElementById('device').textContent = document.title = d.device;
    document.getElementById('uptime').textContent = d.uptime;
    document.getElementById('rssi').textContent = d.rssi;
    document.getElementById('heap').textContent = d.free_heap;
    document.getElementById('sstatus').textContent = d.ens160_status;
    document.getElementById('astatus').textContent = d.aht_status;

    const dp = d.dew_point;
    document.getElementById('dew').textContent = isFinite(dp) ? fmtTemp(dp) : '--';
    document.getElementById('comfort').textContent = isFinite(dp) ? comfortText(dp) : '--';

    trendArrow('temp', d.temperature, 0.2);
    trendArrow('hum', d.humidity, 1);
    trendArrow('eco2', d.eco2, 15);
    trendArrow('tvoc', d.tvoc, 5);
    trendArrow('aqi', d.aqi, 0.5);

    const warmup = document.getElementById('warmup');
    warmup.style.display = (d.ens160_state === 'warming_up' || d.ens160_state === 'starting_up') ? 'inline-block' : 'none';

    const conn = document.getElementById('conn');
    conn.textContent = 'live';
    conn.className = 'badge ok';
  } catch (e) {
    const conn = document.getElementById('conn');
    conn.textContent = 'offline';
    conn.className = 'badge warn';
  }
}
refresh();
setInterval(refresh, 3000);

async function loadLog() {
  try {
    const r = await fetch('/log');
    if (!r.ok) throw new Error('http ' + r.status);
    const entries = await r.json();
    const el = document.getElementById('log');
    el.innerHTML = entries.slice().reverse().map(e => {
      const time = e.t > 1700000000 ? new Date(e.t * 1000).toLocaleTimeString() : ('+' + e.up + 's');
      return '<div class="log-row"><span class="log-time">' + time + '</span><span class="log-' + e.level + '">' + e.msg + '</span></div>';
    }).join('');
    document.getElementById('logBadge').style.display = 'none';
  } catch (e) {
    // keep showing the last known log, but flag that it's stale instead of silently freezing
    document.getElementById('logBadge').style.display = 'inline-block';
  }
}
loadLog();
setInterval(loadLog, 15000);

let historyData = [];
let currentMetric = 'temp';
const metricConfig = {
  temp: { label: 'Temperature', unit: '°C', color: '#38bdf8' },
  hum:  { label: 'Humidity',    unit: '%',       color: '#34d399' },
  eco2: { label: 'eCO2',        unit: 'ppm',     color: '#fbbf24' },
  tvoc: { label: 'TVOC',        unit: 'ppb',     color: '#f472b6' },
  aqi:  { label: 'Air Quality Index', unit: '',  color: '#a78bfa' },
};

function computeTrendBaselines() {
  if (!historyData.length) return;
  const targetT = historyData[historyData.length - 1].t - 3600;
  let closest = historyData[0], bestDiff = Infinity;
  for (const p of historyData) {
    const diff = Math.abs(p.t - targetT);
    if (diff < bestDiff) { bestDiff = diff; closest = p; }
  }
  trendBaseline = { temp: closest.temp, hum: closest.hum, eco2: closest.eco2, tvoc: closest.tvoc, aqi: closest.aqi };
}

function updateMinMax() {
  ['temp', 'hum', 'eco2', 'tvoc', 'aqi'].forEach(key => {
    const el = document.getElementById(key + '-minmax');
    if (!el) return;
    const vals = historyData.map(p => p[key]).filter(v => v !== null && v !== undefined);
    if (!vals.length) { el.textContent = 'Min -- · Max --'; return; }
    let mn = Math.min(...vals), mx = Math.max(...vals);
    if (key === 'temp' && tempUnit === 'F') { mn = cToF(mn); mx = cToF(mx); }
    const fmt = v => (key === 'temp' || key === 'hum') ? v.toFixed(1) : Math.round(v);
    el.textContent = 'Min ' + fmt(mn) + ' · Max ' + fmt(mx);
  });
}

async function loadHistory() {
  try {
    const r = await fetch('/history');
    if (!r.ok) throw new Error('http ' + r.status);
    historyData = await r.json();
    computeTrendBaselines();
    updateMinMax();
    drawChart();
    document.getElementById('chartBadge').style.display = 'none';
  } catch (e) {
    // keep showing the last known chart, but flag that it's stale instead of silently freezing
    document.getElementById('chartBadge').style.display = 'inline-block';
  }
}

function drawChart() {
  const canvas = document.getElementById('chart');
  const ctx = canvas.getContext('2d');
  const dpr = window.devicePixelRatio || 1;
  const w = canvas.clientWidth, h = canvas.clientHeight;
  canvas.width = w * dpr; canvas.height = h * dpr;
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, w, h);

  const cfg = metricConfig[currentMetric];
  const isTemp = currentMetric === 'temp';
  const unitLabel = isTemp ? tempUnitLabel() : cfg.unit;
  document.getElementById('chartTitle').textContent = cfg.label + (unitLabel ? ' (' + unitLabel + ')' : '');
  const getVal = p => isTemp && tempUnit === 'F' ? cToF(p[currentMetric]) : p[currentMetric];

  const points = historyData
    .filter(p => p.t > 1700000000 && p[currentMetric] !== null && p[currentMetric] !== undefined)
    .sort((a, b) => a.t - b.t);
  if (points.length < 2) {
    ctx.fillStyle = '#64748b';
    ctx.font = '13px sans-serif';
    ctx.fillText('Collecting data…', 12, 24);
    return;
  }

  const values = points.map(getVal);
  let min = Math.min(...values), max = Math.max(...values);
  if (min === max) { min -= 1; max += 1; }
  const pad = (max - min) * 0.1;
  min -= pad; max += pad;

  const marginL = 42, marginR = 12, marginT = 12, marginB = 22;
  const plotW = w - marginL - marginR, plotH = h - marginT - marginB;
  const tMin = points[0].t, tMax = points[points.length - 1].t;
  const xFor = t => marginL + (tMax === tMin ? 0 : (t - tMin) / (tMax - tMin) * plotW);
  const yFor = v => marginT + plotH - (v - min) / (max - min) * plotH;

  ctx.strokeStyle = '#334155';
  ctx.fillStyle = '#94a3b8';
  ctx.font = '11px sans-serif';
  ctx.lineWidth = 1;
  const ySteps = 4;
  for (let i = 0; i <= ySteps; i++) {
    const v = min + (max - min) * i / ySteps;
    const y = yFor(v);
    ctx.beginPath(); ctx.moveTo(marginL, y); ctx.lineTo(w - marginR, y); ctx.stroke();
    ctx.fillText(v.toFixed(1), 4, y + 4);
  }

  [points[0], points[Math.floor(points.length / 2)], points[points.length - 1]].forEach(p => {
    const x = xFor(p.t);
    const label = new Date(p.t * 1000).toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
    ctx.fillText(label, Math.min(Math.max(x - 18, marginL), w - marginR - 36), h - 6);
  });

  ctx.save();
  ctx.beginPath();
  ctx.rect(marginL, marginT, plotW, plotH);
  ctx.clip();  // a stray/outlier point can never visually escape the plot box

  ctx.beginPath();
  points.forEach((p, i) => {
    const x = xFor(p.t), y = yFor(getVal(p));
    if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
  });
  ctx.strokeStyle = cfg.color;
  ctx.lineWidth = 2;
  ctx.stroke();
  ctx.lineTo(xFor(points[points.length - 1].t), marginT + plotH);
  ctx.lineTo(xFor(points[0].t), marginT + plotH);
  ctx.closePath();
  ctx.fillStyle = cfg.color + '33';
  ctx.fill();
  ctx.restore();
}

document.querySelectorAll('[data-metric]').forEach(btn => {
  btn.addEventListener('click', () => {
    document.querySelectorAll('[data-metric]').forEach(b => b.classList.remove('active'));
    btn.classList.add('active');
    currentMetric = btn.dataset.metric;
    drawChart();
  });
});

loadHistory();
setInterval(loadHistory, 60000);
window.addEventListener('resize', drawChart);
</script>
</body>
</html>
)HTML";

static void handleRoot() {
  server.send_P(200, "text/html", PAGE_HTML);
}

static const char* ensStateText(uint8_t status) {
  switch (status) {
    case 0: return "normal";
    case 1: return "warming_up";
    case 2: return "starting_up";
    default: return "unknown";
  }
}

static void handleData() {
  JsonDocument doc;
  doc["temperature"] = isnan(g_sensorData.temperature) ? 0 : g_sensorData.temperature;
  doc["humidity"] = isnan(g_sensorData.humidity) ? 0 : g_sensorData.humidity;
  doc["dew_point"] = isnan(g_sensorData.dewPoint) ? 0 : g_sensorData.dewPoint;
  doc["eco2"] = g_sensorData.eco2;
  doc["tvoc"] = g_sensorData.tvoc;
  doc["aqi"] = g_sensorData.aqi;
  doc["aqi_text"] = aqiText(g_sensorData.aqi);
  doc["ens160_status"] = g_sensorData.ensOk ? "ok" : "not found";
  doc["ens160_state"] = ensStateText(g_sensorData.ensStatus);
  doc["aht_status"] = g_sensorData.ahtOk ? "ok" : "not found";
  doc["device"] = g_settings.name;
  doc["uptime"] = millis() / 1000;
  doc["rssi"] = WiFi.RSSI();
  doc["free_heap"] = ESP.getFreeHeap();

  String out;
  serializeJson(doc, out);
  server.send(200, "application/json", out);
}

static void handleHistory() {
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();

  size_t n = history_count();
  for (size_t i = 0; i < n; i++) {
    const HistoryPoint& p = history_at(i);
    JsonObject o = arr.add<JsonObject>();
    o["t"] = p.timestamp;
    if (isnan(p.temperature)) o["temp"] = nullptr; else o["temp"] = p.temperature;
    if (isnan(p.humidity)) o["hum"] = nullptr; else o["hum"] = p.humidity;
    if (p.aqi != 0) {
      o["eco2"] = p.eco2;
      o["tvoc"] = p.tvoc;
      o["aqi"] = p.aqi;
    } else {
      o["eco2"] = nullptr;
      o["tvoc"] = nullptr;
      o["aqi"] = nullptr;
    }
  }

  String out;
  out.reserve(n * 80 + 16);  // one upfront allocation instead of many reallocs, to limit heap fragmentation over long uptime
  serializeJson(doc, out);
  server.send(200, "application/json", out);
}

static const char* logLevelText(LogLevel level) {
  switch (level) {
    case LogLevel::LOG_ERROR: return "error";
    case LogLevel::LOG_WARN: return "warn";
    default: return "info";
  }
}

static void handleLog() {
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();

  size_t n = eventlog_count();
  for (size_t i = 0; i < n; i++) {
    const LogEntry& e = eventlog_at(i);
    JsonObject o = arr.add<JsonObject>();
    o["t"] = e.timestamp;
    o["up"] = e.uptimeMs / 1000;
    o["level"] = logLevelText(e.level);
    o["msg"] = e.message;
  }

  String out;
  out.reserve(n * 110 + 16);
  serializeJson(doc, out);
  server.send(200, "application/json", out);
}

static void handleNotFound() {
  server.send(404, "text/plain", "Not found");
}

void web_begin() {
  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.on("/history", handleHistory);
  server.on("/log", handleLog);
  mqttpage_register(server);
  settingspage_register(server);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.printf("[web] server started on port %d\n", WEB_SERVER_PORT);
}

void web_handleClient() {
  server.handleClient();
}
