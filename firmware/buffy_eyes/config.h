// Buffy eye system — user settings.
//
// Change the values in this block, then upload. You do not need to touch the
// engine or the renderer.
//
// The screen is a 0.96 inch SSD1306: 128 x 64 pixels, white ink only. There is
// no red, green or blue. The "palette" controls the ink style, not a hue.
//
// The idle screen shows the eyes only. State screens add their own marks.
// Buffy's "w" mouth is a groove in the printed head, 5.8 mm below the window,
// so the firmware must not draw a mouth.

#pragma once

#include <stdint.h>

namespace buffy {

constexpr uint8_t SCREEN_W = 128;
constexpr uint8_t SCREEN_H = 64;

// One deck holds this many different expressions. The engine never deals the
// same expression twice in one deck. 1024 is more than you will see in an hour.
constexpr uint16_t DECK_SIZE = 1024;

enum Preset : uint8_t {
  PRESET_SPHERE = 0,   // bold, dramatic, all-round showman (the default)
  PRESET_DEADPAN,      // dry, bored, seen it all
  PRESET_GOBLIN,       // chaotic, silly, lots of odd faces
  PRESET_TEDDY,        // soft, sleepy, friendly
  PRESET_SHOWMAN,      // big drama, big reactions
  PRESET_GLITCH,       // broken robot, error states
  PRESET_COUNT
};

enum PaletteId : uint8_t {
  PAL_BOLD = 0,        // solid white, crisp edge
  PAL_SOFT,            // softer white with a fine dither
  PAL_GHOST,           // outlines only, hologram look
  PAL_INVERT,          // white screen, black eyes
  PAL_SCAN,            // solid white with CRT scan lines
  PAL_COUNT
};

enum InkStyle : uint8_t {
  INK_SOLID = 0,       // filled shapes, hard edge
  INK_MIST,            // filled shapes, dithered edge
  INK_OUTLINE          // edge lines only
};

struct Palette {
  InkStyle ink;
  bool invert;
  bool scanlines;
};

struct Shapes {
  float eyeScale;      // 0.70 .. 1.25, size of the eyes
  float eyeGap;        // distance between eye centres in pixels, 34 .. 62
  float eyeY;          // row of the eye centres, 24 .. 40
  float roundness;     // 2.0 = round oval, 3.0 = soft-cornered rectangle
  float pupilScale;    // 0.85 .. 1.15, size of the pupil inside the eye
};

struct Settings {
  Preset preset;
  PaletteId paletteId;
  Palette palette;
  Shapes shapes;
  uint32_t seed;       // 0 = a new random deck on every boot
  uint16_t holdMinMs;  // shortest time on a guest expression
  uint16_t holdMaxMs;  // longest time on a guest expression
  float energy;        // 0.6 slow .. 1.4 manic: bounce and blink rate
  bool effects;        // allow shakes, glitches, flashes and zooms
  uint8_t fps;         // frame cap, 20 .. 40
};

// ---------------------------------------------------------------------------
//  The controls. Edit the numbers after each name.
// ---------------------------------------------------------------------------

#ifndef BUFFY_PRESET
#define BUFFY_PRESET buffy::PRESET_SPHERE
#endif

#ifndef BUFFY_PALETTE
#define BUFFY_PALETTE buffy::PAL_BOLD
#endif

#ifndef BUFFY_SEED
#define BUFFY_SEED 0u
#endif

#ifndef BUFFY_EYE_SCALE
#define BUFFY_EYE_SCALE 1.00f
#endif

#ifndef BUFFY_EYE_GAP
#define BUFFY_EYE_GAP 58.0f
#endif

#ifndef BUFFY_EYE_Y
#define BUFFY_EYE_Y 31.0f
#endif

#ifndef BUFFY_EYE_ROUND
#define BUFFY_EYE_ROUND 2.05f
#endif

#ifndef BUFFY_PUPIL_SCALE
#define BUFFY_PUPIL_SCALE 1.00f
#endif

#ifndef BUFFY_HOLD_MIN_MS
#define BUFFY_HOLD_MIN_MS 2600
#endif

#ifndef BUFFY_HOLD_MAX_MS
#define BUFFY_HOLD_MAX_MS 6500
#endif

#ifndef BUFFY_ENERGY
#define BUFFY_ENERGY 1.00f
#endif

#ifndef BUFFY_EFFECTS
#define BUFFY_EFFECTS 1
#endif

#ifndef BUFFY_FPS
#define BUFFY_FPS 30
#endif

// WiFi for the dashboard and the WiFi status bridge. The board stores the
// network in flash after the first setup, so you do not edit this block for a
// new board. With no stored network it starts the Buffy-Setup hotspot and the
// setup page. These two values are only a one-time fallback for an existing
// board that still keeps its WiFi here; leave them empty for a new board. This
// must be a 2.4 GHz network; the ESP32 cannot use 5 GHz. The setup hotspot
// password is shown on the OLED. Leave BUFFY_AP_PASS empty for a unique
// password from the board's chip; set 8 or more characters to choose one.
#ifndef BUFFY_WIFI_SSID
#define BUFFY_WIFI_SSID ""
#endif

#ifndef BUFFY_WIFI_PASS
#define BUFFY_WIFI_PASS ""
#endif

#ifndef BUFFY_AP_SSID
#define BUFFY_AP_SSID "Buffy-Setup"
#endif

#ifndef BUFFY_AP_PASS
#define BUFFY_AP_PASS ""
#endif

// ---------------------------------------------------------------------------

Settings makeSettings(Preset preset = BUFFY_PRESET);
Palette paletteFor(PaletteId id);
const char *presetName(Preset preset);
const char *paletteName(PaletteId id);
bool parsePreset(const char *text, Preset &out);
bool parsePalette(const char *text, PaletteId &out);

}  // namespace buffy
