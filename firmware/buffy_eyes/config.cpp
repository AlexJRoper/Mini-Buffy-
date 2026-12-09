#include "config.h"

#include <string.h>

namespace buffy {
namespace {

bool sameWord(const char *a, const char *b) {
  if (a == nullptr || b == nullptr) return false;
  while (*a && *b) {
    char ca = *a++;
    char cb = *b++;
    if (ca >= 'A' && ca <= 'Z') ca = (char)(ca - 'A' + 'a');
    if (cb >= 'A' && cb <= 'Z') cb = (char)(cb - 'A' + 'a');
    if (ca != cb) return false;
  }
  return *a == 0 && *b == 0;
}

}  // namespace

Palette paletteFor(PaletteId id) {
  switch (id) {
    case PAL_SOFT:
      return {INK_MIST, 255, false, false};
    case PAL_GHOST:
      return {INK_OUTLINE, 255, false, false};
    case PAL_INVERT:
      return {INK_SOLID, 255, true, false};
    case PAL_SCAN:
      return {INK_SOLID, 255, false, true};
    case PAL_BOLD:
    default:
      return {INK_SOLID, 255, false, false};
  }
}

Settings makeSettings(Preset preset) {
  Settings s;
  s.preset = preset;
  s.paletteId = BUFFY_PALETTE;
  s.palette = paletteFor(BUFFY_PALETTE);
  s.shapes.eyeScale = BUFFY_EYE_SCALE;
  s.shapes.eyeGap = BUFFY_EYE_GAP;
  s.shapes.eyeY = BUFFY_EYE_Y;
  s.shapes.roundness = BUFFY_EYE_ROUND;
  s.shapes.pupilScale = BUFFY_PUPIL_SCALE;
  s.seed = BUFFY_SEED;
  s.holdMinMs = BUFFY_HOLD_MIN_MS;
  s.holdMaxMs = BUFFY_HOLD_MAX_MS;
  s.energy = BUFFY_ENERGY;
  s.effects = BUFFY_EFFECTS != 0;
  s.fps = BUFFY_FPS;
  return s;
}

const char *presetName(Preset preset) {
  switch (preset) {
    case PRESET_DEADPAN: return "deadpan";
    case PRESET_GOBLIN: return "goblin";
    case PRESET_TEDDY: return "teddy";
    case PRESET_SHOWMAN: return "showman";
    case PRESET_GLITCH: return "glitch";
    case PRESET_SPHERE:
    default: return "sphere";
  }
}

const char *paletteName(PaletteId id) {
  switch (id) {
    case PAL_SOFT: return "soft";
    case PAL_GHOST: return "ghost";
    case PAL_INVERT: return "invert";
    case PAL_SCAN: return "scan";
    case PAL_BOLD:
    default: return "bold";
  }
}

bool parsePreset(const char *text, Preset &out) {
  for (uint8_t i = 0; i < PRESET_COUNT; ++i) {
    if (sameWord(text, presetName((Preset)i))) {
      out = (Preset)i;
      return true;
    }
  }
  return false;
}

bool parsePalette(const char *text, PaletteId &out) {
  for (uint8_t i = 0; i < PAL_COUNT; ++i) {
    if (sameWord(text, paletteName((PaletteId)i))) {
      out = (PaletteId)i;
      return true;
    }
  }
  return false;
}

}  // namespace buffy
