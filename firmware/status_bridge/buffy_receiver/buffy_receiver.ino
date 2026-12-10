// Buffy status receiver.
//
// A small ESP32 sketch that listens for Buffy states from the Mac bridge.
// Two inputs work at the same time:
//   - POST /status over 2.4 GHz WiFi, with a JSON body:
//       {"state":"working","timestamp":1760000000000}
//   - a JSON line on USB serial at 115200 baud.
//
// The face is not drawn here. setBuffyExpression() is the hook for the
// existing OLED/TFT face engine. Map the five states like this:
//
//   idle      -> buffy::AGENT_IDLE
//   working   -> buffy::AGENT_THINKING
//   blocked   -> buffy::AGENT_INPUT   (the waiting face)
//   completed -> buffy::AGENT_DONE
//   error     -> buffy::AGENT_ERROR
//
// Board: any ESP32 with WiFi. The ESP32 uses 2.4 GHz WiFi only. A 5 GHz
// network does not work.
//
// Build: arduino-cli compile --fqbn esp32:esp32:esp32 .
// Watch: arduino-cli monitor -p /dev/cu.usbserial-XXXX -c baudrate=115200

#include <WiFi.h>
#include <WebServer.h>

// ---------------------------------------------------------------------------
// Configuration
// ---------------------------------------------------------------------------

const char *WIFI_SSID = "ORBI32";
const char *WIFI_PASSWORD = "Hilary53";

const uint16_t HTTP_PORT = 80;
const unsigned long WIFI_RETRY_MS = 10000;
const size_t SERIAL_LINE_MAX = 1024;

// ---------------------------------------------------------------------------

WebServer server(HTTP_PORT);

String currentState = "idle";
bool serverStarted = false;
bool wifiWasConnected = false;
unsigned long lastWifiTry = 0;
String serialLine;

// ---------------------------------------------------------------------------
// Face engine hook
// ---------------------------------------------------------------------------

void setBuffyExpression(String state) {
  // Connect the face engine here. Example for this project's engine:
  //
  //   if (state == "working") {
  //     engine.setAgentState(buffy::AGENT_THINKING, millis());
  //   } else if (state == "blocked") {
  //     engine.setAgentState(buffy::AGENT_INPUT, millis());
  //   } else if (state == "completed") {
  //     engine.setAgentState(buffy::AGENT_DONE, millis());
  //   } else if (state == "error") {
  //     engine.setAgentState(buffy::AGENT_ERROR, millis());
  //   } else {
  //     engine.setAgentState(buffy::AGENT_IDLE, millis());
  //   }
  //
  // The bridge sends "idle" four seconds after "completed", so the done
  // face returns to idle without a timer in the firmware.
  Serial.printf("setBuffyExpression(%s)\n", state.c_str());
}

// ---------------------------------------------------------------------------
// State parsing
// ---------------------------------------------------------------------------

bool normalizeState(String value, String &out) {
  value.trim();
  value.toLowerCase();
  if (value == "idle" || value == "ready") {
    out = "idle";
  } else if (value == "working" || value == "thinking" || value == "running" ||
             value == "busy" || value == "started") {
    out = "working";
  } else if (value == "blocked" || value == "waiting" || value == "input" ||
             value == "needs-input" || value == "needs_input" ||
             value == "awaiting_input") {
    out = "blocked";
  } else if (value == "completed" || value == "complete" ||
             value == "done" || value == "finished") {
    out = "completed";
  } else if (value == "error" || value == "failed") {
    out = "error";
  } else {
    return false;
  }
  return true;
}

// Read a JSON string field without a JSON library.
bool jsonString(const String &body, const char *key, String &out) {
  String needle = "\"";
  needle += key;
  needle += "\"";
  int at = body.indexOf(needle);
  if (at < 0) return false;
  int colon = body.indexOf(':', at + needle.length());
  if (colon < 0) return false;
  int i = colon + 1;
  while (i < (int)body.length() &&
         (body[i] == ' ' || body[i] == '\t' || body[i] == '\n' ||
          body[i] == '\r')) {
    ++i;
  }
  if (i >= (int)body.length()) return false;
  if (body[i] == '"') {
    ++i;
    int start = i;
    while (i < (int)body.length() && body[i] != '"') {
      if (body[i] == '\\' && i + 1 < (int)body.length()) ++i;
      ++i;
    }
    out = body.substring(start, i);
  } else {
    int start = i;
    while (i < (int)body.length() && body[i] != ',' && body[i] != '}' &&
           body[i] != '\n' && body[i] != '\r') {
      ++i;
    }
    out = body.substring(start, i);
  }
  out.trim();
  return out.length() > 0;
}

// Accept JSON, "state=working", or a bare state word.
bool parseState(const String &body, String &out) {
  String raw;
  if (jsonString(body, "state", raw) || jsonString(body, "status", raw)) {
    return normalizeState(raw, out);
  }
  String text = body;
  text.trim();
  int at = text.indexOf("state=");
  if (at >= 0) {
    text = text.substring(at + 6);
    int end = text.indexOf('&');
    if (end >= 0) text = text.substring(0, end);
  }
  return normalizeState(text, out);
}

void applyState(const String &state, const char *source) {
  if (state == currentState) return;
  const String old = currentState;
  currentState = state;
  setBuffyExpression(currentState);
  Serial.printf("state %s -> %s (%s)\n", old.c_str(), currentState.c_str(),
                source);
}

// ---------------------------------------------------------------------------
// HTTP
// ---------------------------------------------------------------------------

void sendState(int code, bool ok, const String &message) {
  String body = "{\"ok\":";
  body += ok ? "true" : "false";
  body += ",\"state\":\"";
  body += currentState;
  body += "\"";
  if (message.length()) {
    body += ",\"error\":\"";
    body += message;
    body += "\"";
  }
  body += "}";
  server.send(code, "application/json", body);
}

void handleStatusPost() {
  String body = server.arg("plain");
  if (!body.length()) body = server.arg("state");
  String state;
  if (!parseState(body, state)) {
    sendState(400, false, "unknown state");
    return;
  }
  applyState(state, "http");
  sendState(200, true, "");
}

void handleStatusGet() {
  String body = "{\"state\":\"";
  body += currentState;
  body += "\",\"ip\":\"";
  body += WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : "0.0.0.0";
  body += "\",\"wifi\":";
  body += WiFi.status() == WL_CONNECTED ? "true" : "false";
  body += "}";
  server.send(200, "application/json", body);
}

// ---------------------------------------------------------------------------
// WiFi
// ---------------------------------------------------------------------------

void startWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("buffy");
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastWifiTry = millis();
  Serial.printf("wifi connecting to %s (2.4 GHz)\n", WIFI_SSID);
}

void wifiTick() {
  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected) {
    if (!wifiWasConnected) {
      wifiWasConnected = true;
      Serial.printf("wifi connected | http://%s/status\n",
                    WiFi.localIP().toString().c_str());
    }
    if (!serverStarted) {
      server.begin();
      serverStarted = true;
    }
    return;
  }

  if (wifiWasConnected) {
    wifiWasConnected = false;
    Serial.println("wifi lost; serial still works");
  }
  if (serverStarted) {
    server.stop();
    serverStarted = false;
  }
  if (millis() - lastWifiTry >= WIFI_RETRY_MS) {
    lastWifiTry = millis();
    Serial.println("wifi retry");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
}

// ---------------------------------------------------------------------------
// Serial
// ---------------------------------------------------------------------------

void handleSerialLine(String line) {
  line.trim();
  if (!line.length()) return;
  String state;
  if (!parseState(line, state)) {
    // Keep the console usable for diagnostics. Unknown input is ignored.
    return;
  }
  applyState(state, "serial");
}

void serialTick() {
  while (Serial.available()) {
    const char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      handleSerialLine(serialLine);
      serialLine = "";
    } else if (serialLine.length() < SERIAL_LINE_MAX) {
      serialLine += c;
    } else {
      serialLine = "";
    }
  }
}

// ---------------------------------------------------------------------------
// Setup and loop
// ---------------------------------------------------------------------------

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.println("Buffy status receiver");
  Serial.println("serial 115200 | POST /status");

  server.on("/status", HTTP_POST, handleStatusPost);
  server.on("/status", HTTP_GET, handleStatusGet);

  setBuffyExpression(currentState);
  startWifi();
}

void loop() {
  wifiTick();
  if (serverStarted) server.handleClient();
  serialTick();
}
