// Buffy eye system — ESP32 + 0.96" 128x64 white OLED (SSD1306, I2C).
//
// Wiring:
//   OLED GND -> ESP32 GND
//   OLED VCC -> ESP32 3V3
//   OLED SCL -> ESP32 GPIO22
//   OLED SDA -> ESP32 GPIO21
//
// The face is generated, not stored. IDLE mixes the 22 base emotions with
// random lids, pupils and gaze. The other states follow the AI agent:
// thinking, waiting for input, error and done.
//
// The face follows the Freebuff agent. A small bridge on the computer sends
// the state, model and time over USB. The bridge also serves the live preview.
// Set BUFFY_WIFI_SSID and BUFFY_WIFI_PASS in config.h to join your network.
// With no SSID the board starts the "Buffy-Eyes" access point.
//
// Serial console at 921600 baud. Type "help" for the controls.

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <U8g2lib.h>

#include "config.h"
#include "expression.h"
#include "render.h"
#include "setup_page.h"

#define I2C_SDA 21
#define I2C_SCL 22

U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, /* reset=*/U8X8_PIN_NONE);

buffy::Settings settings;
buffy::Engine engine;
uint8_t frame[128 * 64 / 8];

WebServer server(80);
DNSServer dnsServer;
Preferences prefs;

// WiFi provisioning. The board keeps the network in NVS, so the same firmware
// works on any board. With no stored network it starts the Buffy-Setup hotspot
// and the captive setup page. The compile-time BUFFY_WIFI_SSID still works once
// for an existing board; the first good connect copies it into NVS.
String wifiSsid;
String wifiPass;
bool wifiFromConfig = false;
bool everConnected = false;
bool forceSetup = false;
bool mdnsStarted = false;
bool lastStaConnected = false;
uint32_t lastStaSeen = 0;
uint32_t lastNetMs = 0;

bool wifiReady = false;
bool apMode = false;
uint32_t wifiStartMs = 0;
uint32_t lastWifiCheck = 0;

bool staConnected() { return WiFi.status() == WL_CONNECTED; }
bool setupMode() { return apMode && (forceSetup || !everConnected); }

char apPass[24] = {0};
const char *apPassword() {
  if (apPass[0]) return apPass;
  if (strlen(BUFFY_AP_PASS) >= 8) {
    strncpy(apPass, BUFFY_AP_PASS, sizeof(apPass) - 1);
  } else {
    // One password per board, from its chip. The OLED shows it, so the default
    // is not a shared password that works on every Buffy in the room.
    snprintf(apPass, sizeof(apPass), "buffy-%04X",
             (unsigned)(ESP.getEfuseMac() & 0xFFFF));
  }
  apPass[sizeof(apPass) - 1] = 0;
  return apPass;
}

buffy::AgentState lastAgentState = buffy::AGENT_IDLE;

// The bridge owns the face while it is connected. AUTO lines arrive once a
// second; if they stop, the face falls back to idle instead of freezing.
bool autoLinked = false;
uint32_t lastAutoMs = 0;
buffy::AgentState autoState = buffy::AGENT_IDLE;

// A WiFi POST /status is the newer control path. Once one arrives, ignore the
// USB AUTO lines until the next boot, so a charger-only Buffy keeps the WiFi
// face even if the old USB dashboard bridge is also running.
bool httpLinked = false;
bool streamFrames = false;
uint32_t lastStreamMs = 0;

uint32_t frameCount = 0;
uint32_t fpsStartMs = 0;
float fps = 0;
uint32_t lastShown = 0;
uint32_t lastFrameUs = 0;
uint32_t frameDurUs = 0;
uint32_t renderUs = 0;
uint32_t sendUs = 0;

char lineBuf[80];
uint8_t lineLen = 0;

// ---------------------------------------------------------------------------
//  Dashboard page
// ---------------------------------------------------------------------------

static const char PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Buffy Control</title>
<style>
:root{--ink:#f2eee2;--dim:#9a958a;--bg:#0b0b0d;--panel:#15161a;--line:#2a2b31;--accent:#e8ddbd}
*{box-sizing:border-box}
body{margin:0;background:radial-gradient(circle at 50% -10%,#1b1c21,#08080a 60%);color:var(--ink);font:15px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",Helvetica,Arial,sans-serif;min-height:100vh}
.wrap{max-width:980px;margin:0 auto;padding:26px 18px 50px}
header{display:flex;flex-wrap:wrap;align-items:baseline;justify-content:space-between;gap:8px 12px;border-bottom:1px solid var(--line);padding-bottom:14px;margin-bottom:22px}
h1{font-size:20px;letter-spacing:.14em;text-transform:uppercase;margin:0;font-weight:600;white-space:nowrap}
h1 span{color:var(--dim);letter-spacing:.04em;text-transform:none;font-weight:400;font-size:13px;margin-left:8px;white-space:nowrap}
.ip{white-space:nowrap}
.ip{font:12px ui-monospace,SFMono-Regular,Menlo,monospace;color:var(--dim)}
.grid{display:grid;grid-template-columns:1fr;gap:18px}
@media(min-width:820px){.grid{grid-template-columns:1.15fr .85fr}}
.card{background:linear-gradient(180deg,#17181c,#101114);border:1px solid var(--line);border-radius:14px;padding:18px}
h2{font-size:11px;letter-spacing:.18em;text-transform:uppercase;color:var(--dim);margin:0 0 14px;font-weight:600}
.preview{margin-top:0}
.screen{background:#000;border:1px solid #35363d;border-radius:12px;padding:12px;box-shadow:inset 0 0 30px rgba(0,0,0,.9)}
canvas{display:block;width:100%;height:auto;image-rendering:pixelated;image-rendering:crisp-edges;border-radius:4px;background:#000}
.statusbar{display:flex;flex-wrap:wrap;align-items:center;gap:8px 16px;margin-top:12px;font:12px ui-monospace,Menlo,monospace;color:var(--dim)}
.pill{border:1px solid var(--line);border-radius:999px;padding:2px 9px;color:var(--ink)}
.dot{width:7px;height:7px;border-radius:50%;background:#5ad18a;display:inline-block;margin-right:5px;vertical-align:1px}
.foot{margin-top:22px;color:#6f6b63;font-size:11px}
</style>
</head>
<body>
<div class="wrap">
<header>
  <h1>Buffy <span>agent display</span></h1>
  <div class="ip"><span class="dot"></span><span id="ip">...</span></div>
</header>
<div class="grid">
  <section class="card preview" style="grid-column:1/-1">
    <h2>Screen preview</h2>
    <div class="screen"><canvas id="screen" width="128" height="64"></canvas></div>
    <div class="statusbar">
      <span class="pill" id="statePill">...</span>
      <span id="statusText">...</span>
      <span id="fps">-- fps</span>
    </div>
  </section>
</div>
<p class="foot">Buffy eye system. Open this page on the same network as the panel. &middot; <a href="/setup" style="color:inherit">WiFi setup</a></p>
</div>
<script>
const $ = (id) => document.getElementById(id);

async function refresh() {
  try {
    const r = await fetch('/status', {cache: 'no-store'});
    const s = await r.json();
    $('statePill').textContent = s.state.toUpperCase();
    $('statusText').textContent = s.state === 'waiting' ? 'needs your answer'
      : s.state === 'error' ? 'build or test failed'
      : s.state === 'done' ? 'checks in the eyes'
      : s.state === 'thinking' ? 'working'
      : 'idle';
    $('ip').textContent = (s.wifi === 'ap' ? 'AP ' : '') + s.ip;
    $('fps').textContent = Number(s.fps).toFixed(1) + ' fps';
  } catch (e) {
    $('ip').textContent = 'offline';
  }
}
const canvas = $('screen'), ctx = canvas.getContext('2d');
const img = ctx.createImageData(128, 64);
async function drawFrame() {
  try {
    const r = await fetch('/frame', {cache: 'no-store'});
    const data = new Uint8Array(await r.arrayBuffer());
    if (data.length < 1024) return;
    for (let y = 0; y < 64; y++) {
      for (let x = 0; x < 128; x++) {
        // U8g2 page buffer: 8 pages of 128 columns, LSB is the top pixel.
        const on = data[((y >> 3) * 128) + x] & (1 << (y & 7));
        const i = (y * 128 + x) * 4;
        img.data[i] = on ? 242 : 8;
        img.data[i + 1] = on ? 238 : 8;
        img.data[i + 2] = on ? 222 : 10;
        img.data[i + 3] = 255;
      }
    }
    ctx.putImageData(img, 0, 0);
  } catch (e) {}
}
setInterval(drawFrame, 200);
setInterval(refresh, 2000);
refresh();
drawFrame();
</script>
</body>
</html>
)HTML";

// ---------------------------------------------------------------------------
//  Helpers
// ---------------------------------------------------------------------------

bool wordIs(const char *a, const char *b) {
  if (a == nullptr) return false;
  while (*a && *b) {
    char ca = *a++;
    char cb = *b++;
    if (ca >= 'A' && ca <= 'Z') ca = (char)(ca - 'A' + 'a');
    if (cb >= 'A' && cb <= 'Z') cb = (char)(cb - 'A' + 'a');
    if (ca != cb) return false;
  }
  return *a == 0 && *b == 0;
}

// ---------------------------------------------------------------------------
//  Web dashboard
// ---------------------------------------------------------------------------

String jsonEscape(const String &text) {
  String out;
  out.reserve(text.length() + 8);
  for (size_t i = 0; i < text.length(); ++i) {
    const char c = text[i];
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if ((uint8_t)c < 0x20) {
      char buf[7];
      snprintf(buf, sizeof(buf), "\\u%04x", (uint8_t)c);
      out += buf;
    } else {
      out += c;
    }
  }
  return out;
}

void loadWifi() {
  wifiSsid = "";
  wifiPass = "";
  wifiFromConfig = false;
  if (prefs.begin("buffy", true)) {
    wifiSsid = prefs.getString("ssid", "");
    wifiPass = prefs.getString("pass", "");
    prefs.end();
    Serial.printf("wifi: nvs ssid %s\n", wifiSsid.length() ? wifiSsid.c_str() : "(empty)");
  } else {
    Serial.println("wifi: nvs empty");
  }
  if (wifiSsid.length() == 0 && strlen(BUFFY_WIFI_SSID) > 0) {
    // Existing boards kept their network in config.h. Use it once, then store
    // it in NVS on the first good connect, so later builds need no edit.
    wifiSsid = BUFFY_WIFI_SSID;
    wifiPass = BUFFY_WIFI_PASS;
    wifiFromConfig = true;
    Serial.println("wifi: using config.h values once");
  }
}

bool saveWifi(const String &ssid, const String &password) {
  if (!prefs.begin("buffy", false)) {
    Serial.println("wifi: nvs open failed");
    return false;
  }
  const size_t ssidLen = prefs.putString("ssid", ssid);
  size_t passLen = 0;
  if (password.length() > 0) {
    passLen = prefs.putString("pass", password);
  } else {
    prefs.remove("pass");
  }
  prefs.end();
  Serial.printf("wifi: saved ssid %u bytes, pass %u bytes\n",
                (unsigned)ssidLen, (unsigned)passLen);
  return ssidLen > 0 && (password.length() == 0 || passLen > 0);
}

void clearWifi() {
  if (prefs.begin("buffy", false)) {
    prefs.remove("ssid");
    prefs.remove("pass");
    prefs.end();
  }
  wifiSsid = "";
  wifiPass = "";
  wifiFromConfig = false;
  Serial.println("wifi: stored network cleared");
}

void handleRoot() {
  server.sendHeader("Cache-Control", "no-store");
  if (setupMode()) {
    server.send_P(200, "text/html", SETUP_PAGE);
  } else {
    server.send_P(200, "text/html", PAGE);
  }
}

void handleSetupPage() {
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "text/html", SETUP_PAGE);
}

void handleScan() {
  const int found = WiFi.scanNetworks();
  String json;
  json.reserve(1024);
  json += "{\"networks\":[";
  bool first = true;
  for (int i = 0; i < found; ++i) {
    const String name = WiFi.SSID(i);
    if (name.length() == 0 || name == BUFFY_AP_SSID) continue;
    if (!first) json += ',';
    first = false;
    json += "{\"ssid\":\"";
    json += jsonEscape(name);
    json += "\",\"rssi\":";
    json += String(WiFi.RSSI(i));
    json += ",\"secure\":";
    json += (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? "false" : "true";
    json += '}';
  }
  WiFi.scanDelete();
  json += "]}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

void handleSave() {
  if (!apMode) {
    // The LAN page is a view and guide. Changing WiFi is allowed only on the
    // temporary setup hotspot, so a device on the home network cannot move
    // Buffy to another network.
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(400, "text/html", SAVE_NOT_SETUP_PAGE);
    return;
  }
  const String ssid = server.arg("ssid");
  const String password = server.arg("pass");
  const bool goodSsid = ssid.length() > 0 && ssid.length() <= 32;
  const bool goodPass = password.length() == 0 ||
                        (password.length() >= 8 && password.length() <= 63);
  if (!goodSsid || !goodPass) {
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(400, "text/html", SAVE_ERROR_PAGE);
    return;
  }
  if (!saveWifi(ssid, password)) {
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(500, "text/html", SAVE_ERROR_PAGE);
    return;
  }
  Serial.printf("wifi: setup saved for %s\n", ssid.c_str());
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "text/html", SAVE_OK_PAGE);
  delay(1200);
  ESP.restart();
}

void handleNotFound() {
  if (apMode) {
    const String url = String("http://") + WiFi.softAPIP().toString() + "/setup";
    server.sendHeader("Location", url);
    server.send(302, "text/plain", "");
    return;
  }
  server.send(404, "text/plain", "not found");
}

bool parseAgentState(const char *name, buffy::AgentState &out) {
  if (wordIs(name, "idle")) {
    out = buffy::AGENT_IDLE;
  } else if (wordIs(name, "thinking") || wordIs(name, "working")) {
    out = buffy::AGENT_THINKING;
  } else if (wordIs(name, "waiting") || wordIs(name, "input") ||
             wordIs(name, "blocked")) {
    out = buffy::AGENT_INPUT;
  } else if (wordIs(name, "error") || wordIs(name, "failed")) {
    out = buffy::AGENT_ERROR;
  } else if (wordIs(name, "done") || wordIs(name, "completed")) {
    out = buffy::AGENT_DONE;
  } else {
    return false;
  }
  return true;
}

void applyAutoState(buffy::AgentState st) {
  if (engine.agentState() == st) return;  // do not restart timers
  engine.setAgentState(st, millis());
}

// AUTO|<state>
void handleAutoLine(char *payload) {
  if (httpLinked) {
    // Keep the old bridge's link and frame stream alive, but let the WiFi
    // state own the face.
    autoLinked = true;
    lastAutoMs = millis();
    return;
  }
  buffy::AgentState st;
  if (!parseAgentState(payload, st)) return;
  autoLinked = true;
  lastAutoMs = millis();
  applyAutoState(st);
}

void handleStreamLine(char *payload) {
  streamFrames = payload != nullptr && payload[0] == '1';
  lastStreamMs = millis();
}

void handleFrame() {
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "application/octet-stream",
                (PGM_P)display.getBufferPtr(), 128u * 64u / 8u);
}

void handleStatus() {
  String ipText;
  if (wifiReady) {
    ipText = apMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
  } else {
    ipText = "0.0.0.0";
  }
  String json;
  json.reserve(280);
  json += "{\"state\":\"";
  json += buffy::agentStateName(engine.agentState());
  json += "\",\"ip\":\"";
  json += ipText;
  json += "\",\"wifi\":\"";
  json += apMode ? "ap" : "lan";
  json += "\",\"setup\":";
  json += setupMode() ? "true" : "false";
  json += ",\"ssid\":\"";
  if (staConnected()) json += jsonEscape(WiFi.SSID());
  json += "\",\"fps\":";
  char fpsText[12];
  snprintf(fpsText, sizeof(fpsText), "%.1f", fps);
  json += fpsText;
  json += '}';
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

// POST /status from the WiFi bridge.
// Body: {"state":"working","timestamp":1760000000000}
void handleStatusPost() {
  String body = server.arg("plain");
  String s;
  int at = body.indexOf("\"state\"");
  if (at >= 0) {
    int colon = body.indexOf(':', at + 7);
    if (colon >= 0) {
      int first = body.indexOf('"', colon + 1);
      if (first >= 0) {
        int last = body.indexOf('"', first + 1);
        if (last > first) s = body.substring(first + 1, last);
      }
    }
  }
  if (s.length() == 0) s = server.arg("state");
  s.trim();
  s.toLowerCase();

  buffy::AgentState st;
  if (!parseAgentState(s.c_str(), st)) {
    server.send(400, "application/json",
                "{\"ok\":false,\"error\":\"unknown state\"}");
    return;
  }

  httpLinked = true;
  lastAgentState = st;
  applyAutoState(st);
  Serial.printf("http state %s\n", s.c_str());

  char reply[160];
  snprintf(reply, sizeof(reply), "{\"ok\":true,\"state\":\"%s\",\"ip\":\"%s\"}",
           s.c_str(), WiFi.localIP().toString().c_str());
  server.send(200, "application/json", reply);
}

void handleSet() {
  String s = server.arg("state");
  s.toLowerCase();
  buffy::AgentState st = buffy::AGENT_IDLE;
  if (s == "idle") {
    st = buffy::AGENT_IDLE;
  } else if (s == "thinking") {
    st = buffy::AGENT_THINKING;
  } else if (s == "waiting" || s == "input" || s == "approval") {
    st = buffy::AGENT_INPUT;
  } else if (s == "error" || s == "failed") {
    st = buffy::AGENT_ERROR;
  } else if (s == "done" || s == "finished") {
    st = buffy::AGENT_DONE;
  } else {
    server.send(400, "text/plain", "unknown state");
    return;
  }

  lastAgentState = st;
  engine.setAgentState(st, millis());
  server.send(200, "text/plain", "ok");
}

void startMdns() {
  if (mdnsStarted) return;
  if (MDNS.begin("buffy")) {
    MDNS.addService("http", "tcp", 80);
    mdnsStarted = true;
    Serial.println("mdns http://buffy.local");
  } else {
    Serial.println("mdns: start failed");
  }
}

void stopAccessPoint() {
  if (!apMode) return;
  const bool wasSta = staConnected();
  dnsServer.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apMode = false;
  if (!wasSta && wifiSsid.length() > 0) {
    // The access point may have taken the radio off the router channel.
    WiFi.reconnect();
  }
  Serial.println("wifi: setup hotspot off");
}

void startAccessPoint(bool fallback) {
  if (!apMode) {
    WiFi.mode(WIFI_AP_STA);
    // The AP supports channels 1 to 11. A router on channel 12 or 13 would
    // make softAP fail with "channel out of supported range"; use 1 then.
    uint8_t channel = 1;
    if (staConnected()) {
      const uint8_t staChannel = WiFi.channel();
      if (staChannel >= 1 && staChannel <= 11) channel = staChannel;
    }
    const char *access = apPassword();
    if (strlen(access) >= 8) {
      WiFi.softAP(BUFFY_AP_SSID, access, channel);
    } else {
      WiFi.softAP(BUFFY_AP_SSID, NULL, channel);
    }
    apMode = true;
    if (!dnsServer.start(53, "*", WiFi.softAPIP())) {
      Serial.println("wifi: dns start failed");
    }
  }
  if (!wifiReady) {
    server.begin();
    wifiReady = true;
  }
  Serial.printf("wifi AP%s %s | http://%s | pass %s\n",
                fallback ? " (fallback)" : "", BUFFY_AP_SSID,
                WiFi.softAPIP().toString().c_str(), apPassword());
}

void onStaConnected() {
  everConnected = true;
  lastStaSeen = millis();
  if (!wifiReady) {
    server.begin();
    wifiReady = true;
  }
  if (wifiFromConfig) {
    if (saveWifi(wifiSsid, wifiPass)) {
      wifiFromConfig = false;
      Serial.println("wifi: saved config.h network to nvs");
    }
  }
  if (apMode && !forceSetup) stopAccessPoint();
  startMdns();
  lastNetMs = millis();
  Serial.printf("NET|%s\n", WiFi.localIP().toString().c_str());
  Serial.printf("wifi ok | http://%s | ssid %s\n",
                WiFi.localIP().toString().c_str(), WiFi.SSID().c_str());
}

void setupWifi() {
  if (wifiSsid.length() == 0) {
    startAccessPoint(false);
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("buffy");
  WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
  wifiStartMs = millis();
  lastStaSeen = millis();
  Serial.printf("wifi connecting to %s\n", wifiSsid.c_str());
}

void wifiLoop() {
  const bool nowSta = staConnected();
  if (nowSta && !lastStaConnected) onStaConnected();
  lastStaConnected = nowSta;
  if (nowSta) lastStaSeen = millis();

  if (!everConnected && !apMode) {
    if (!nowSta && millis() - wifiStartMs >= 12000u) {
      Serial.println("wifi: no connection, starting setup hotspot");
      startAccessPoint(true);
    }
    return;
  }

  if (apMode) return;  // the setup hotspot stays until the STA joins or setup off

  if (!nowSta) {
    if (millis() - lastWifiCheck >= 30000u) {
      lastWifiCheck = millis();
      Serial.println("wifi lost, reconnecting");
      WiFi.reconnect();
    }
    if (millis() - lastStaSeen >= 60000u) {
      Serial.println("wifi: lost for 60s, starting setup hotspot");
      startAccessPoint(true);
    }
  }
}

void printWifi() {
  const String mode = staConnected() ? "connected" : apMode ? "setup hotspot" : "not connected";
  const IPAddress ip = apMode ? WiFi.softAPIP() : WiFi.localIP();
  Serial.printf("wifi: %s | ssid %s | ip %s | ap %s\n", mode.c_str(),
                wifiSsid.length() ? wifiSsid.c_str() : "(none)",
                ip.toString().c_str(), apMode ? "on" : "off");
}

void printSetupInfo() {
  Serial.printf("setup: join %s | pass %s | open http://%s/setup\n",
                BUFFY_AP_SSID, apPassword(),
                WiFi.softAPIP().toString().c_str());
}

void drawCentered(const char *text, int y, const uint8_t *font) {
  display.setFont(font);
  const int x = (128 - (int)display.getStrWidth(text)) / 2;
  display.drawStr(x < 0 ? 0 : x, y, text);
}

void drawSetupScreen() {
  display.clearBuffer();
  display.setDrawColor(1);
  display.drawDisc(46, 10, 7);
  display.drawDisc(82, 10, 7);
  display.setDrawColor(0);
  display.drawDisc(47, 11, 2);
  display.drawDisc(83, 11, 2);
  display.setDrawColor(1);
  display.drawDisc(45, 8, 1);
  display.drawDisc(81, 8, 1);
  drawCentered("BUFFY SETUP", 34, u8g2_font_6x12_tr);
  char line[44];
  snprintf(line, sizeof(line), "Join %.20s", BUFFY_AP_SSID);
  drawCentered(line, 45, u8g2_font_5x7_tr);
  const char *access = apPassword();
  if (strlen(access) >= 8) {
    snprintf(line, sizeof(line), "Pass %.20s", access);
  } else {
    snprintf(line, sizeof(line), "Open network");
  }
  drawCentered(line, 54, u8g2_font_5x7_tr);
  snprintf(line, sizeof(line), "Open %s", WiFi.softAPIP().toString().c_str());
  drawCentered(line, 62, u8g2_font_5x7_tr);
}

// ---------------------------------------------------------------------------
//  Serial console
// ---------------------------------------------------------------------------

void printExpression() {
  Serial.printf("expr %lu/%u  %-9s  sig %08lX  deck %u/%u\n",
                (unsigned long)engine.shownCount(), engine.deckSize(),
                engine.archetypeName(), (unsigned long)engine.signature(),
                engine.deckPosition(), engine.deckSize());
  lastShown = engine.shownCount();
}

void printStats() {
  Serial.printf("preset %s | palette %s | seed %lu\n",
                buffy::presetName(settings.preset),
                buffy::paletteName(settings.paletteId),
                (unsigned long)settings.seed);
  Serial.printf("fps %.1f | heap %lu | frame %lu us (draw %lu, send %lu)\n",
                fps, (unsigned long)ESP.getFreeHeap(),
                (unsigned long)frameDurUs, (unsigned long)renderUs,
                (unsigned long)sendUs);
  Serial.printf("shown %lu | deck %u/%u | home %s | frozen %s\n",
                (unsigned long)engine.shownCount(), engine.deckPosition(),
                engine.deckSize(), engine.onHome() ? "yes" : "no",
                engine.frozen() ? "yes" : "no");
  Serial.printf("state %s\n", buffy::agentStateName(engine.agentState()));
  printWifi();
  Serial.printf("now %-9s  sig %08lX  age %.1f s\n", engine.archetypeName(),
                (unsigned long)engine.signature(), engine.expressionAge());
}

void printHelp() {
  Serial.println();
  Serial.println("Buffy eye system controls:");
  Serial.println("  next              jump to the next expression");
  Serial.println("  freeze / play     hold the current expression / resume");
  Serial.println("  state <name>      idle thinking waiting error done");
  Serial.println("  preset <name>     sphere deadpan goblin teddy showman glitch");
  Serial.println("  palette <name>    bold soft ghost invert scan");
  Serial.println("  eyes <0.7..1.25>  eye size");
  Serial.println("  gap <34..62>      distance between eye centres");
  Serial.println("  pupils <0.85..1.15>  pupil size inside the eye");
  Serial.println("  round <2..3.5>    eye corner roundness");
  Serial.println("  speed <0.6..1.4>  bounce and blink energy");
  Serial.println("  seed <number>     rebuild the deck from a new seed");
  Serial.println("  effects <on|off>  shake, glitch, flash, zoom");
  Serial.println("  stats             show the current state");
  Serial.println("  scan              list I2C devices");
  Serial.println("  wifi              show the stored WiFi and the mode");
  Serial.println("  wifi set <name> [password]  store a network and restart");
  Serial.println("  wifi forget       clear WiFi and start the setup hotspot");
  Serial.println("  setup             start the setup hotspot and screen");
  Serial.println("  setup off         stop the setup hotspot");
  Serial.println();
}

void scanI2C() {
  uint8_t found = 0;
  Serial.print("i2c scan:");
  for (uint8_t a = 0x08; a < 0x78; ++a) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.printf(" 0x%02X", a);
      ++found;
    }
  }
  if (found == 0) Serial.print(" no devices");
  Serial.println();
}

void applyLive() {
  engine.applySettings(settings, millis());
  printExpression();
}

void handleLine(char *line) {
  if (strncmp(line, "AUTO|", 5) == 0) {
    handleAutoLine(line + 5);
    return;
  }
  if (strncmp(line, "STREAM|", 7) == 0) {
    handleStreamLine(line + 7);
    return;
  }
  if (wordIs(line, "PING")) {
    Serial.println("PONG");
    return;
  }
  char *verb = strtok(line, " \t");
  if (verb == nullptr) return;
  char *arg = strtok(nullptr, " \t");

  if (wordIs(verb, "help") || wordIs(verb, "?")) {
    printHelp();
  } else if (wordIs(verb, "next")) {
    engine.forceNext(millis());
    printExpression();
  } else if (wordIs(verb, "freeze")) {
    engine.setFrozen(true);
    Serial.println("frozen on the current expression");
  } else if (wordIs(verb, "play")) {
    engine.setFrozen(false);
    Serial.println("playing");
  } else if (wordIs(verb, "stats")) {
    printStats();
  } else if (wordIs(verb, "scan")) {
    scanI2C();
  } else if (wordIs(verb, "wifi")) {
    if (arg != nullptr && wordIs(arg, "forget")) {
      clearWifi();
      forceSetup = true;
      startAccessPoint(true);
      printSetupInfo();
    } else if (arg != nullptr && wordIs(arg, "set")) {
      char *name = strtok(nullptr, " ");
      char *secret = strtok(nullptr, "");
      if (name == nullptr || name[0] == 0) {
        Serial.println("wifi set needs a network name");
      } else {
        const bool saved = saveWifi(name, secret != nullptr ? secret : "");
        if (saved) {
          Serial.println("wifi saved; restarting");
          delay(300);
          ESP.restart();
        } else {
          Serial.println("wifi save failed");
        }
      }
    } else {
      printWifi();
    }
  } else if (wordIs(verb, "setup")) {
    if (arg != nullptr && wordIs(arg, "off")) {
      forceSetup = false;
      stopAccessPoint();
      Serial.println("setup off");
    } else {
      forceSetup = true;
      startAccessPoint(true);
      printSetupInfo();
    }
  } else if (wordIs(verb, "state") && arg != nullptr) {
    buffy::AgentState st = buffy::AGENT_IDLE;
    bool known = true;
    if (wordIs(arg, "idle")) {
      st = buffy::AGENT_IDLE;
    } else if (wordIs(arg, "thinking")) {
      st = buffy::AGENT_THINKING;
    } else if (wordIs(arg, "waiting") || wordIs(arg, "input")) {
      st = buffy::AGENT_INPUT;
    } else if (wordIs(arg, "error")) {
      st = buffy::AGENT_ERROR;
    } else if (wordIs(arg, "done")) {
      st = buffy::AGENT_DONE;
    } else {
      known = false;
      Serial.println("unknown state. try: idle thinking waiting error done");
    }
    if (known) {
      lastAgentState = st;
      engine.setAgentState(st, millis());
    }
    printStats();
  } else if (wordIs(verb, "preset") && arg != nullptr) {
    buffy::Preset p;
    if (buffy::parsePreset(arg, p)) {
      settings.preset = p;
      applyLive();
    } else {
      Serial.println("unknown preset. try: sphere deadpan goblin teddy showman glitch");
    }
  } else if (wordIs(verb, "palette") && arg != nullptr) {
    buffy::PaletteId id;
    if (buffy::parsePalette(arg, id)) {
      settings.paletteId = id;
      settings.palette = buffy::paletteFor(id);
      applyLive();
    } else {
      Serial.println("unknown palette. try: bold soft ghost invert scan");
    }
  } else if (wordIs(verb, "eyes") && arg != nullptr) {
    float v = atof(arg);
    if (v < 0.70f) v = 0.70f;
    if (v > 1.25f) v = 1.25f;
    settings.shapes.eyeScale = v;
    applyLive();
  } else if (wordIs(verb, "gap") && arg != nullptr) {
    float v = atof(arg);
    if (v < 34.0f) v = 34.0f;
    if (v > 62.0f) v = 62.0f;
    settings.shapes.eyeGap = v;
    applyLive();
  } else if (wordIs(verb, "pupils") && arg != nullptr) {
    float v = atof(arg);
    if (v < 0.85f) v = 0.85f;
    if (v > 1.15f) v = 1.15f;
    settings.shapes.pupilScale = v;
    applyLive();
  } else if (wordIs(verb, "round") && arg != nullptr) {
    float v = atof(arg);
    if (v < 2.0f) v = 2.0f;
    if (v > 3.5f) v = 3.5f;
    settings.shapes.roundness = v;
    applyLive();
  } else if (wordIs(verb, "speed") && arg != nullptr) {
    float v = atof(arg);
    if (v < 0.60f) v = 0.60f;
    if (v > 1.40f) v = 1.40f;
    settings.energy = v;
    engine.applySettings(settings, millis());
    Serial.printf("energy %.2f\n", settings.energy);
  } else if (wordIs(verb, "seed") && arg != nullptr) {
    settings.seed = (uint32_t)strtoul(arg, nullptr, 0);
    if (settings.seed == 0) settings.seed = esp_random();
    applyLive();
  } else if (wordIs(verb, "effects") && arg != nullptr) {
    settings.effects = wordIs(arg, "on") || wordIs(arg, "1");
    applyLive();
  } else {
    Serial.println("unknown command. type help");
  }
}

void pollSerial() {
  while (Serial.available()) {
    const char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      lineBuf[lineLen] = 0;
      if (lineLen > 0) handleLine(lineBuf);
      lineLen = 0;
    } else if (lineLen < sizeof(lineBuf) - 1) {
      lineBuf[lineLen++] = c;
    }
  }
}

// ---------------------------------------------------------------------------
//  Setup and loop
// ---------------------------------------------------------------------------

void setup() {
  Serial.begin(921600);
  delay(200);

  Wire.begin(I2C_SDA, I2C_SCL);

  Wire.beginTransmission(0x3C);
  const bool oled3C = Wire.endTransmission() == 0;
  Wire.beginTransmission(0x3D);
  const bool oled3D = Wire.endTransmission() == 0;

  display.setBusClock(400000);
  display.begin();
  if (!oled3C && oled3D) {
    // Some modules bridge the address jumper. Switch to 0x3D.
    display.setI2CAddress(0x3D * 2);
    display.begin();
  }
  display.setContrast(255);
  display.clearBuffer();
  display.sendBuffer();

  settings = buffy::makeSettings();
  if (settings.seed == 0) settings.seed = esp_random();
  engine.begin(settings);

  server.on("/", handleRoot);
  server.on("/setup", handleSetupPage);
  server.on("/scan", handleScan);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/frame", handleFrame);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/status", HTTP_POST, handleStatusPost);
  server.on("/set", handleSet);
  server.onNotFound(handleNotFound);

  lastShown = engine.shownCount();
  lastFrameUs = micros();
  fpsStartMs = millis();

  Serial.println();
  Serial.println("Buffy expression engine");
  Serial.printf("preset %s | seed %lu | deck %u\n",
                buffy::presetName(settings.preset),
                (unsigned long)settings.seed, engine.deckSize());
  if (oled3C) {
    Serial.println("oled 0x3C ok");
  } else if (oled3D) {
    Serial.println("oled 0x3D ok (switched)");
  } else {
    Serial.println("WARNING: no oled at 0x3C/0x3D. check SDA 21, SCL 22, VCC, GND");
  }
  printExpression();
  printHelp();
  loadWifi();
  setupWifi();
}

void loop() {
  const uint32_t nowUs = micros();
  const uint32_t nowMs = millis();
  float dt = (nowUs - lastFrameUs) / 1000000.0f;
  lastFrameUs = nowUs;
  if (dt > 0.06f) dt = 0.06f;
  if (dt < 0.0f) dt = 0.0f;

  engine.update(dt, nowMs);
  const uint32_t drawStart = micros();
  if (setupMode()) {
    drawSetupScreen();
  } else {
    renderFrame(engine, frame);
    display.clearBuffer();
    display.setDrawColor(1);
    display.drawXBMP(0, 0, 128, 64, frame);
  }
  renderUs = micros() - drawStart;
  const uint32_t sendStart = micros();
  display.sendBuffer();
  sendUs = micros() - sendStart;

  // Binary preview frames: 0xA5 0x5A then the 1024 byte U8g2 display buffer.
  // At 921600 baud this costs about 11 ms, so the face keeps its frame rate.
  if (streamFrames && autoLinked &&
      (uint32_t)(nowMs - lastStreamMs) >= 250u) {
    lastStreamMs = nowMs;
    const uint8_t marker[2] = {0xA5, 0x5A};
    Serial.write(marker, sizeof(marker));
    Serial.write(display.getBufferPtr(), 128u * 64u / 8u);
  }

  if (engine.agentState() == buffy::AGENT_IDLE &&
      engine.shownCount() != lastShown) {
    lastShown = engine.shownCount();
    printExpression();
  }

  pollSerial();

  // The bridge sends AUTO every second. If it stops, do not leave a stale face.
  // Use a fresh millis(): pollSerial() may just have set lastAutoMs after nowMs.
  if (!httpLinked && autoLinked &&
      (uint32_t)(millis() - lastAutoMs) > 10000u) {
    autoLinked = false;
    streamFrames = false;
    engine.setAgentState(buffy::AGENT_IDLE, nowMs);
    Serial.println("auto link lost");
  }

  wifiLoop();
  if (staConnected() && (uint32_t)(nowMs - lastNetMs) >= 10000u) {
    lastNetMs = nowMs;
    Serial.printf("NET|%s\n", WiFi.localIP().toString().c_str());
  }
  if (apMode) dnsServer.processNextRequest();
  if (wifiReady) server.handleClient();

  ++frameCount;
  const uint32_t now2 = millis();
  if (now2 - fpsStartMs >= 2000) {
    fps = frameCount * 1000.0f / (float)(now2 - fpsStartMs);
    frameCount = 0;
    fpsStartMs = now2;
  }

  frameDurUs = micros() - nowUs;
  const uint32_t budgetUs = 1000000UL / (uint32_t)(settings.fps ? settings.fps : 30);
  if (frameDurUs < budgetUs) delayMicroseconds(budgetUs - frameDurUs);
}
