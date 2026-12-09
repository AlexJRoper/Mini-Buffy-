// Buffy eye system — ESP32 + 0.96" 128x64 white OLED (SSD1306, I2C).
//
// Wiring:
//   OLED GND -> ESP32 GND
//   OLED VCC -> ESP32 3V3
//   OLED SCL -> ESP32 GPIO22
//   OLED SDA -> ESP32 GPIO21
//
// The face is generated, not stored. Each expression mixes a base archetype
// with random lids, lid bows, pupils and gaze. The screen draws the eyes only:
// Buffy's "w" mouth is a groove in the printed head. The engine deals 1024
// different expressions before it repeats one.
//
// Serial console at 115200 baud. Type "help" for the controls.

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>

#include "config.h"
#include "expression.h"
#include "render.h"

#define I2C_SDA 21
#define I2C_SCL 22

U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, /* reset=*/U8X8_PIN_NONE);

buffy::Settings settings;
buffy::Engine engine;
uint8_t frame[128 * 64 / 8];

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

void printExpression() {
  Serial.printf("expr %lu/%u  %-9s  sig %08lX  deck %u/%u\n",
                (unsigned long)engine.shownCount(), engine.deckSize(),
                engine.archetypeName(), (unsigned long)engine.signature(),
                engine.deckPosition(), engine.deckSize());
  // Mark this face as printed so loop() does not print it a second time.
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
  Serial.printf("shown %lu | deck %u/%u | frozen %s\n",
                (unsigned long)engine.shownCount(), engine.deckPosition(),
                engine.deckSize(), engine.frozen() ? "yes" : "no");
  Serial.printf("now %-9s  sig %08lX  age %.1f s\n", engine.archetypeName(),
                (unsigned long)engine.signature(), engine.expressionAge());
}

void printHelp() {
  Serial.println();
  Serial.println("Buffy eye system controls:");
  Serial.println("  next              jump to the next expression");
  Serial.println("  freeze / play     hold the current expression / resume");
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

void setup() {
  Serial.begin(115200);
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
  renderFrame(engine, frame);
  renderUs = micros() - drawStart;

  display.clearBuffer();
  display.drawXBMP(0, 0, 128, 64, frame);
  const uint32_t sendStart = micros();
  display.sendBuffer();
  sendUs = micros() - sendStart;

  if (engine.shownCount() != lastShown) {
    lastShown = engine.shownCount();
    printExpression();
  }

  pollSerial();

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
