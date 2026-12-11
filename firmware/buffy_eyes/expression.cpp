#include "expression.h"

#include <math.h>
#include <string.h>

namespace buffy {
namespace {

// The main face stays this long before a short guest expression. Short main
// holds keep the guests coming, so the face reads as alive, not as a still
// picture with a rare change.
constexpr uint32_t HOME_HOLD_MIN_MS = 7000;
constexpr uint32_t HOME_HOLD_MAX_MS = 15000;

uint8_t clampU8(int v, int lo, int hi) {
  if (v < lo) return (uint8_t)lo;
  if (v > hi) return (uint8_t)hi;
  return (uint8_t)v;
}

int8_t clampS8(int v, int lo, int hi) {
  if (v < lo) return (int8_t)lo;
  if (v > hi) return (int8_t)hi;
  return (int8_t)v;
}

float clampF(float v, float lo, float hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

uint32_t hashParams(const ExpParams &p) {
  const uint8_t *bytes = reinterpret_cast<const uint8_t *>(&p);
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < sizeof(ExpParams); ++i) {
    h ^= bytes[i];
    h *= 16777619u;
  }
  return h;
}

// The deck keeps only faces that differ in at least three of these groups.
int visualDistance(const ExpParams &a, const ExpParams &b) {
  int d = 0;
  if (a.arch != b.arch) ++d;
  if (a.lidL != b.lidL || a.lidR != b.lidR) ++d;
  if (a.slantL != b.slantL || a.slantR != b.slantR) ++d;
  if (a.botL != b.botL || a.botR != b.botR) ++d;
  if (a.bowL != b.bowL || a.bowR != b.bowR) ++d;
  if (a.styleL != b.styleL || a.styleR != b.styleR) ++d;
  if (a.pupil != b.pupil) ++d;
  if (a.gazeX != b.gazeX || a.gazeY != b.gazeY) ++d;
  if (a.divergence != b.divergence) ++d;
  if (a.effect != b.effect) ++d;
  if (a.eyeSize != b.eyeSize || a.eyeAspect != b.eyeAspect ||
      a.eyeAsym != b.eyeAsym) {
    ++d;
  }
  return d;
}

// The clean base shape of each emotion, before the random polish. These are
// eye-only faces: Buffy has no brows, no props and no background marks on the
// screen. The mouth is a groove in the printed head, not a screen element.
struct Base {
  uint8_t lidL, lidR;
  int8_t slantL, slantR;
  uint8_t botL, botR;
  uint8_t bowL, bowR;
  uint8_t styleL, styleR;
  uint8_t pupil;
  int8_t gazeX, gazeY;
  uint8_t bounce, tempo;
  uint8_t eyeSize, eyeAspect;
};

const Base kBases[ARCH_COUNT] = {
    // neutral: a calm, centred face
    {3, 3, 0, 0, 1, 1, 1, 1, LID_ARCH, LID_ARCH, 2, 0, 0, 1, 1, 2, 1},
    // happy: open top, soft lower-lid smile
    {0, 0, -1, -1, 2, 2, 2, 2, LID_ARCH, LID_ARCH, 3, 0, 0, 2, 2, 3, 2},
    // skeptical: one eye half down, one arched, strong side look
    {12, 2, 5, 0, 1, 0, 0, 3, LID_FLAT, LID_ARCH, 1, 3, 0, 0, 1, 2, 1},
    // shocked: widest eyes, tiny pupils, straight stare
    {0, 0, 0, 0, 0, 0, 3, 3, LID_ARCH, LID_ARCH, 0, 0, 0, 3, 2, 4, 0},
    // furious: very heavy kinked lids, wide eyes, glare down
    {15, 15, 6, 6, 5, 5, 0, 0, LID_KINK, LID_KINK, 0, 0, 2, 2, 2, 2, 2},
    // sad: outside corners down, heavy lids, look down
    {11, 11, -6, -6, 0, 0, 1, 1, LID_FLAT, LID_FLAT, 2, 0, 3, 0, 0, 3, 0},
    // sleepy: almost shut, look down
    {22, 22, 0, 0, 4, 4, 1, 1, LID_ARCH, LID_ARCH, 1, 0, 2, 0, 0, 1, 1},
    // love: big tall eyes, biggest pupils
    {2, 2, -1, -1, 0, 0, 2, 2, LID_ARCH, LID_ARCH, 4, 0, 0, 2, 2, 4, 0},
    // mischief: one eye wide, one shut, hard side look
    {1, 10, 2, -2, 0, 1, 1, 0, LID_ARCH, LID_FLAT, 0, 3, 0, 2, 2, 3, 1},
    // dramatic: tall stage eyes, medium pupils, look up
    {0, 0, 1, 1, 0, 0, 3, 3, LID_ARCH, LID_ARCH, 2, 0, 1, 3, 2, 4, 0},
    // glitch: mismatched lids, crossed gaze
    {9, 3, -4, 4, 0, 2, 0, 0, LID_KINK, LID_FLAT, 0, -3, 0, 1, 2, 2, 1},
    // dazed: uneven lids, loose side look
    {5, 10, -2, 2, 0, 4, 1, 0, LID_FLAT, LID_ARCH, 1, 2, 1, 0, 0, 2, 1},
    // focus: narrow level eyes, pin pupils, straight stare
    {10, 10, 0, 0, 4, 4, 0, 0, LID_FLAT, LID_FLAT, 0, 0, 0, 0, 1, 1, 2},
    // laugh: squeezed from both lids, huge pupils, bouncy
    {4, 4, -2, -2, 5, 5, 2, 2, LID_ARCH, LID_ARCH, 4, 0, 0, 4, 3, 3, 2},
    // smug: both eyes half shut and flat, big pupils, side look
    {8, 8, 4, 4, 1, 1, 0, 0, LID_FLAT, LID_FLAT, 3, 2, 0, 2, 2, 2, 1},
    // scared: wide but narrowed, medium pupils, worried corners, look up
    {2, 2, -4, -4, 2, 2, 2, 2, LID_ARCH, LID_ARCH, 2, 0, 2, 3, 3, 3, 0},
    // bored: flat heavy lids, look away
    {19, 19, 0, 0, 3, 3, 0, 0, LID_FLAT, LID_FLAT, 2, 3, 0, 0, 0, 1, 1},
    // hypno: wide eyes, huge pupils, mild cross-eye
    {7, 7, 0, 0, 0, 0, 2, 2, LID_ARCH, LID_ARCH, 3, 0, 0, 0, 0, 3, 2},
    // confused: one lid up, one down, eyes cross and look up
    {2, 13, 3, -3, 0, 1, 0, 2, LID_ARCH, LID_FLAT, 1, -2, -1, 0, 1, 2, 1},
    // excited: wide tall eyes, big pupils, bouncy, look up
    {0, 0, -2, -2, 1, 1, 3, 3, LID_ARCH, LID_ARCH, 4, 0, 1, 3, 3, 4, 0},
    // proud: calm half lids, big pupils, look up and away
    {7, 7, -3, -3, 1, 1, 2, 2, LID_ARCH, LID_ARCH, 3, 1, 2, 1, 1, 2, 1},
    // shy: small eyes, look down and to one side, small pupils
    {6, 6, -5, -5, 2, 2, 1, 1, LID_ARCH, LID_ARCH, 1, -2, 3, 0, 0, 1, 0},
};

// Weights, then the chance of each kind of modifier, in percent.
const Engine::Profile kProfiles[PRESET_COUNT] = {
    //  neu hap ske sho fur sad sle lov mis dra gli daz foc lau smu sca bor hyp cnf exc prd shy
    {{6, 10, 7, 8, 4, 5, 5, 5, 8, 10, 3, 4, 5, 7, 6, 4, 4, 4, 5, 6, 5, 5}, 25, 20, 8, 25},
    {{22, 6, 22, 2, 4, 5, 12, 2, 3, 2, 0, 4, 10, 2, 12, 1, 14, 1, 7, 2, 4, 3}, 25, 4, 6, 10},
    {{4, 6, 4, 10, 4, 2, 3, 3, 22, 3, 10, 4, 2, 12, 6, 3, 2, 6, 5, 8, 3, 2}, 65, 35, 45, 55},
    {{14, 16, 4, 2, 1, 10, 18, 14, 4, 1, 0, 4, 3, 6, 3, 6, 6, 1, 4, 5, 4, 8}, 20, 5, 8, 15},
    {{5, 12, 6, 12, 8, 3, 2, 8, 5, 22, 0, 2, 3, 7, 8, 5, 2, 3, 3, 10, 7, 3}, 35, 35, 15, 35},
    {{3, 2, 4, 10, 3, 2, 2, 1, 8, 4, 32, 8, 3, 4, 3, 4, 2, 12, 8, 4, 2, 4}, 55, 45, 55, 65},
};

const char *const kArchNames[ARCH_COUNT] = {
    "neutral",  "happy",   "skeptical", "shocked", "furious", "sad",
    "sleepy",   "love",    "mischief",  "dramatic", "glitch", "dazed",
    "focus",    "laugh",   "smug",      "scared",  "bored",  "hypno",
    "confused", "excited", "proud",     "shy",
};

// One exact base face, with no random extras. Used by the main face and by
// the host contact sheet.
ExpParams baseExpression(uint8_t arch) {
  ExpParams p;
  memset(&p, 0, sizeof(p));
  p.arch = arch;
  const Base &b = kBases[arch];
  p.lidL = b.lidL;
  p.lidR = b.lidR;
  p.slantL = b.slantL;
  p.slantR = b.slantR;
  p.botL = b.botL;
  p.botR = b.botR;
  p.bowL = b.bowL;
  p.bowR = b.bowR;
  p.styleL = b.styleL;
  p.styleR = b.styleR;
  p.pupil = b.pupil;
  p.gazeX = b.gazeX;
  p.gazeY = b.gazeY;
  p.bounce = b.bounce;
  p.tempo = b.tempo;
  p.eyeSize = b.eyeSize;
  p.eyeAspect = b.eyeAspect;
  p.effect = EFFECT_NONE;
  if (arch == ARCH_HYPNO) p.divergence = -1;
  if (arch == ARCH_GLITCH) p.divergence = 2;
  if (arch == ARCH_CONFUSED) p.divergence = 1;
  return p;
}

}  // namespace

const char *archetypeName(Archetype arch) {
  if ((uint8_t)arch >= ARCH_COUNT) return "?";
  return kArchNames[arch];
}

const char *agentStateName(AgentState state) {
  static const char *const kNames[AGENT_COUNT] = {"idle", "thinking", "waiting",
                                                  "error", "done"};
  if ((uint8_t)state >= AGENT_COUNT) return "?";
  return kNames[state];
}

const Engine::Profile &Engine::profile() const {
  if (s_.preset >= PRESET_COUNT) return kProfiles[PRESET_SPHERE];
  return kProfiles[s_.preset];
}

void Engine::begin(const Settings &settings) {
  s_ = settings;
  if (s_.seed == 0) s_.seed = 0x9E3779B9u;
  rng_.seed(s_.seed);
  buildDeck();
  startHome(0);

  // Blinks keep their own slow rhythm across expressions.
  nextBlink_ = 1200 + rng_.range(2600);
  blinkChain_ = 0;

  // The eye pair starts centred, then drifts on a slow spring.
  eyeMoveX_ = eyeMoveY_ = 0;
  eyeMoveVX_ = eyeMoveVY_ = 0;
  eyeMoveTX_ = rng_.between(-6.0f, 6.0f);
  eyeMoveTY_ = rng_.between(-2.0f, 2.0f);
  nextEyeMoveMs_ = 1200 + rng_.range(1800);
}

void Engine::applySettings(const Settings &settings, uint32_t nowMs) {
  bool rebuild = settings.preset != s_.preset || settings.seed != s_.seed;
  s_ = settings;
  if (s_.seed == 0) {
    s_.seed = rng_.next();
    rebuild = true;
  }
  if (rebuild) {
    rng_.seed(s_.seed);
    buildDeck();
    if (agentState_ == AGENT_IDLE) {
      startHome(nowMs);
    } else {
      setAgentState(agentState_, nowMs);
    }
  }
}

uint8_t Engine::pickArchetype(const Profile &prof) {
  uint16_t total = 0;
  for (uint8_t i = 0; i < ARCH_COUNT; ++i) total += prof.weight[i];
  if (total == 0) return ARCH_NEUTRAL;

  uint16_t r = (uint16_t)rng_.range(total);
  for (uint8_t i = 0; i < ARCH_COUNT; ++i) {
    if (r < prof.weight[i]) return i;
    r = (uint16_t)(r - prof.weight[i]);
  }
  return ARCH_NEUTRAL;
}

ExpParams Engine::sampleExpression() {
  const Profile &prof = profile();

  auto S = [this](int lo, int hi) -> int8_t {
    return (int8_t)(lo + (int)rng_.range((uint32_t)(hi - lo + 1)));
  };

  ExpParams p;
  memset(&p, 0, sizeof(p));
  p.arch = pickArchetype(prof);
  const Base &b = kBases[p.arch];

  // The clean presets keep the glitch face but not its row slices.
  const bool cleanPreset = s_.preset == PRESET_SPHERE ||
                           s_.preset == PRESET_DEADPAN ||
                           s_.preset == PRESET_TEDDY ||
                           s_.preset == PRESET_SHOWMAN;

  // A small cross-eye is part of these two looks, not a random extra.
  if (p.arch == ARCH_HYPNO) p.divergence = -1;
  if (p.arch == ARCH_GLITCH) p.divergence = 2;
  if (p.arch == ARCH_CONFUSED) p.divergence = 1;

  p.lidL = clampU8((int)b.lidL + S(-1, 1), 0, 26);
  p.lidR = clampU8((int)b.lidR + S(-1, 1), 0, 26);
  p.slantL = clampS8((int)b.slantL + S(-1, 1), -6, 6);
  p.slantR = clampS8((int)b.slantR + S(-1, 1), -6, 6);
  p.botL = clampU8((int)b.botL + S(-1, 0), 0, 5);
  p.botR = clampU8((int)b.botR + S(-1, 0), 0, 5);
  p.bowL = clampU8((int)b.bowL + S(-1, 1), 0, 4);
  p.bowR = clampU8((int)b.bowR + S(-1, 1), 0, 4);
  p.styleL = b.styleL;
  p.styleR = b.styleR;
  p.pupil = clampU8((int)b.pupil + S(-1, 1), 0, 4);
  p.gazeX = clampS8((int)b.gazeX + S(-1, 1), -3, 3);
  p.gazeY = clampS8((int)b.gazeY + S(-1, 1), -3, 3);
  p.bounce = clampU8((int)b.bounce + S(-1, 1), 0, 4);
  p.tempo = clampU8((int)b.tempo + S(-1, 1), 0, 3);
  p.eyeSize = clampU8((int)b.eyeSize + S(-1, 1), 0, 4);
  p.eyeAspect = clampU8((int)b.eyeAspect + S(-1, 1), 0, 2);

  // A little extra life. Both eyes get the same change, so the face stays
  // clean; the asymmetric archetypes change one eye on purpose.
  if (rng_.chance(prof.stylePct)) {
    const uint8_t st = (uint8_t)rng_.range(LID_COUNT);
    p.styleL = p.styleR = st;
  }
  if (rng_.chance(15)) {
    const uint8_t bw = (uint8_t)rng_.range(3);
    p.bowL = p.bowR = bw;
  }

  // Asymmetric squints: one eye differs from the other.
  if (rng_.chance(prof.asymPct)) {
    const int d = 3 + (int)rng_.range(6);
    if (rng_.range(2)) {
      p.lidL = clampU8((int)p.lidL + d, 0, 26);
    } else {
      p.lidR = clampU8((int)p.lidR + d, 0, 26);
    }
    if (rng_.chance(60)) {
      if (rng_.range(2)) {
        p.bowL = clampU8((int)p.bowL + 1, 0, 4);
      } else {
        p.bowR = clampU8((int)p.bowR + 1, 0, 4);
      }
    }
    if (rng_.chance(45)) {
      if (rng_.range(2)) p.botL = clampU8((int)p.botL + 2, 0, 5);
      else p.botR = clampU8((int)p.botR + 2, 0, 5);
    }
  }

  // Weird traits: googly eyes, odd lids, one eye much bigger.
  if (rng_.chance(prof.weirdPct)) {
    switch (rng_.range(5)) {
      case 0:
        p.divergence = S(-2, 2);
        break;
      case 1:
        p.lidL = (uint8_t)rng_.range(24);
        p.lidR = (uint8_t)rng_.range(24);
        break;
      case 2:
        p.gazeX = S(-3, 3);
        p.gazeY = S(-2, 2);
        break;
      case 3:
        p.eyeAsym = S(-2, 2);
        break;
      default:
        p.styleL = (uint8_t)rng_.range(LID_COUNT);
        p.styleR = (uint8_t)rng_.range(LID_COUNT);
        break;
    }
  }
  if (rng_.chance(14)) p.divergence = S(-2, 2);

  // Effect: each emotion has a natural one. The preset adds more.
  p.effect = EFFECT_NONE;
  switch (p.arch) {
    case ARCH_SHOCKED:
      if (rng_.chance(45)) p.effect = EFFECT_FLASH;
      break;
    case ARCH_FURIOUS:
      if (rng_.chance(20)) p.effect = EFFECT_SHAKE;
      break;
    case ARCH_DRAMATIC:
      if (rng_.chance(40)) p.effect = EFFECT_ZOOM;
      break;
    case ARCH_GLITCH:
      p.effect = cleanPreset ? EFFECT_NONE : EFFECT_GLITCH;
      break;
    case ARCH_DAZED:
      if (rng_.chance(25)) p.effect = EFFECT_ZOOM;
      break;
    case ARCH_SCARED:
      if (rng_.chance(22)) p.effect = EFFECT_SHAKE;
      break;
    case ARCH_EXCITED:
      if (rng_.chance(25)) p.effect = EFFECT_ZOOM;
      break;
    default:
      break;
  }
  if (p.effect == EFFECT_NONE && s_.effects && rng_.chance(prof.effectPct)) {
    // The clean presets do not use the row-sliced glitch. It is a gag for the
    // goblin and glitch presets only. They also skip the random shake: the
    // gentle tremble is for the angry and scared faces, where it means
    // something, not a random screen gag.
    if (cleanPreset) {
      static const uint8_t kClean[2] = {EFFECT_FLASH, EFFECT_ZOOM};
      p.effect = kClean[rng_.range(2)];
    } else {
      p.effect = (uint8_t)(EFFECT_SHAKE + rng_.range(EFFECT_COUNT - 1));
    }
  }
  if (!s_.effects) p.effect = EFFECT_NONE;

  // Final safety clamp. A bad value must never leave this function.
  if (p.arch >= ARCH_COUNT) p.arch = ARCH_NEUTRAL;
  p.lidL = clampU8(p.lidL, 0, 26);
  p.lidR = clampU8(p.lidR, 0, 26);
  p.slantL = clampS8(p.slantL, -6, 6);
  p.slantR = clampS8(p.slantR, -6, 6);
  p.botL = clampU8(p.botL, 0, 5);
  p.botR = clampU8(p.botR, 0, 5);
  p.bowL = clampU8(p.bowL, 0, 4);
  p.bowR = clampU8(p.bowR, 0, 4);
  if (p.styleL >= LID_COUNT) p.styleL = LID_FLAT;
  if (p.styleR >= LID_COUNT) p.styleR = LID_FLAT;
  p.pupil = clampU8(p.pupil, 0, 4);
  p.gazeX = clampS8(p.gazeX, -3, 3);
  p.gazeY = clampS8(p.gazeY, -3, 3);
  p.divergence = clampS8(p.divergence, -2, 2);
  if (p.effect >= EFFECT_COUNT) p.effect = EFFECT_NONE;
  p.bounce = clampU8(p.bounce, 0, 4);
  p.tempo = clampU8(p.tempo, 0, 3);
  p.eyeSize = clampU8(p.eyeSize, 0, 4);
  p.eyeAspect = clampU8(p.eyeAspect, 0, 2);
  p.eyeAsym = clampS8(p.eyeAsym, -2, 2);
  return p;
}

void Engine::buildDeck() {
  deckCount_ = 0;
  uint32_t guard = 0;
  const uint32_t limit = (uint32_t)DECK_SIZE * 60u;

  while (deckCount_ < DECK_SIZE && guard < limit) {
    ExpParams p = sampleExpression();
    const uint32_t sig = hashParams(p);
    bool duplicate = false;
    for (uint16_t i = 0; i < deckCount_; ++i) {
      // Reject an exact copy and also a face that is too close to one we
      // already have. This keeps the deck varied, not just unique.
      if (sigs_[i] == sig || visualDistance(p, deck_[i]) < 3) {
        duplicate = true;
        break;
      }
    }
    if (!duplicate) {
      deck_[deckCount_] = p;
      sigs_[deckCount_] = sig;
      ++deckCount_;
    }
    ++guard;
  }

  shuffleDeck();
  spreadDeck();
  deckPos_ = 0;
}

void Engine::shuffleDeck() {
  for (uint16_t i = deckCount_; i > 1; --i) {
    const uint16_t j = (uint16_t)rng_.range(i);
    ExpParams p = deck_[i - 1];
    deck_[i - 1] = deck_[j];
    deck_[j] = p;
    const uint32_t s = sigs_[i - 1];
    sigs_[i - 1] = sigs_[j];
    sigs_[j] = s;
  }
}

void Engine::spreadDeck() {
  // Do not put two near-identical faces next to each other.
  for (uint16_t i = 1; i < deckCount_; ++i) {
    if (visualDistance(deck_[i], deck_[i - 1]) >= 4) continue;
    if (i + 1 >= deckCount_) break;
    for (uint8_t tries = 0; tries < 10; ++tries) {
      const uint16_t j = (uint16_t)(i + 1 + rng_.range(deckCount_ - i - 1));
      if (visualDistance(deck_[j], deck_[i - 1]) < 4) continue;
      ExpParams p = deck_[i];
      deck_[i] = deck_[j];
      deck_[j] = p;
      const uint32_t s = sigs_[i];
      sigs_[i] = sigs_[j];
      sigs_[j] = s;
      break;
    }
  }
}

bool Engine::isRecent(uint32_t sig) const {
  for (uint8_t i = 0; i < recentFill_; ++i) {
    if (recent_[i] == sig) return true;
  }
  return false;
}

void Engine::remember(uint32_t sig) {
  recent_[recentPos_] = sig;
  recentPos_ = (uint8_t)((recentPos_ + 1) % 48);
  if (recentFill_ < 48) ++recentFill_;
}

uint32_t Engine::nextHoldMs() {
  uint16_t lo = s_.holdMinMs < 600 ? 600 : s_.holdMinMs;
  uint16_t hi = s_.holdMaxMs > lo ? s_.holdMaxMs : (uint16_t)(lo + 500);
  return lo + rng_.range((uint32_t)(hi - lo + 1));
}

void Engine::startExpression(uint32_t nowMs) {
  uint8_t guard = 0;
  do {
    if (deckPos_ >= deckCount_) buildDeck();
    if (deckCount_ == 0) break;
    p_ = deck_[deckPos_];
    sig_ = sigs_[deckPos_];
    ++deckPos_;
    ++guard;
  } while (isRecent(sig_) && guard < 40);

  beginExpression(nowMs, nextHoldMs());
  onHome_ = false;
}

void Engine::beginExpression(uint32_t nowMs, uint32_t holdMs) {
  remember(sig_);
  ++shown_;

  // Keep the pupils where they are and let them glide to the new face's look.
  // A snap on every change reads as a reset and kills the motion.
  gazeTX_ = p_.gazeX * 1.5f;
  gazeTY_ = p_.gazeY * 1.2f;
  nextGazeMs_ = nowMs + 250 + rng_.range(700);

  pupilScale_ = 0.58f;
  pupilV_ = 0;
  bobY_ = 0;
  bobV_ = ((rng_.next() & 1u) ? 0.7f : -0.7f) * (18.0f + 18.0f * p_.bounce);
  squash_ = 0;

  // Do not reset the blink state or timer here. A face change must not cut a
  // blink short or make him blink more often.

  flash_ = (p_.effect == EFFECT_FLASH) ? 1.0f : 0.0f;
  glitch_ = 0;
  zoom_ = 1;
  shakeX_ = shakeY_ = 0;
  noiseSeed_ = sig_ ^ rng_.next();

  // Each new face arrives with a small push in its own look direction, so a
  // change reads as body language and not only as a different mask.
  eyeMoveVX_ += (float)p_.gazeX * 3.2f;
  eyeMoveVY_ += ((float)p_.bounce - 1.5f) * 3.0f;
  eyeMoveTX_ = clampF((float)p_.gazeX * 3.4f, -13.5f, 13.5f);
  eyeMoveTY_ = clampF(((float)p_.gazeY - 1.0f) * 1.6f, -8.2f, 8.2f);
  nextEyeMoveMs_ = nowMs + 450 + rng_.range(900);

  exprStart_ = nowMs;
  exprEnd_ = nowMs + holdMs;
  t_ = 0;
}

void Engine::setAgentState(AgentState state, uint32_t nowMs) {
  if ((uint8_t)state >= AGENT_COUNT) state = AGENT_IDLE;
  agentState_ = state;
  errorFlip_ = false;

  switch (state) {
    case AGENT_THINKING:
      startFixedFace(ARCH_FOCUS, nowMs, 0x3FFFFFFFu);
      break;
    case AGENT_INPUT:
      startWaitingFace(nowMs);
      blinking_ = false;
      blinkAmt_ = 0;
      break;
    case AGENT_ERROR:
      startFixedFace(ARCH_SHOCKED, nowMs, 1400);
      break;
    case AGENT_DONE:
      startFixedFace(ARCH_HAPPY, nowMs, 0x3FFFFFFFu);
      break;
    default:
      startHome(nowMs);
      break;
  }
}

void Engine::startWaitingFace(uint32_t nowMs) {
  // The face that asks. Both eyes are open and balanced, the gaze is level
  // with the user, and the question mark itself is the pupil. The marks sit
  // in the eyes, not above them.
  p_ = baseExpression(ARCH_SKEPTICAL);
  p_.lidL = p_.lidR = 2;
  p_.slantL = p_.slantR = 0;
  p_.botL = p_.botR = 0;
  p_.bowL = p_.bowR = 2;
  p_.styleL = p_.styleR = LID_ARCH;
  p_.pupil = 2;
  p_.gazeX = 0;
  p_.gazeY = -1;
  p_.divergence = 0;
  p_.effect = EFFECT_NONE;
  p_.bounce = 1;
  p_.tempo = 1;
  p_.eyeSize = 2;
  p_.eyeAspect = 1;
  p_.eyeAsym = 0;
  sig_ = hashParams(p_);
  beginExpression(nowMs, 0x3FFFFFFFu);
  onHome_ = false;
}

void Engine::startFixedFace(uint8_t arch, uint32_t nowMs, uint32_t holdMs) {
  if (arch >= ARCH_COUNT) arch = ARCH_NEUTRAL;
  p_ = baseExpression(arch);
  if (arch == ARCH_GLITCH) p_.effect = EFFECT_GLITCH;
  sig_ = hashParams(p_);
  beginExpression(nowMs, holdMs);
  onHome_ = false;
}

void Engine::startHome(uint32_t nowMs) {
  p_ = baseExpression(ARCH_NEUTRAL);
  sig_ = hashParams(p_);
  const uint32_t hold =
      HOME_HOLD_MIN_MS + rng_.range(HOME_HOLD_MAX_MS - HOME_HOLD_MIN_MS + 1u);
  beginExpression(nowMs, hold);
  onHome_ = true;
}

void Engine::forceNext(uint32_t nowMs) {
  // A fixed state keeps its own face. "next" restarts that face instead of
  // cutting in a deck guest under the thinking rain or a check.
  if (agentState_ != AGENT_IDLE) {
    setAgentState(agentState_, nowMs);
    return;
  }
  startExpression(nowMs);
}

void Engine::setFrozen(bool frozenNow) { frozen_ = frozenNow; }

#ifndef ARDUINO
void Engine::showReference(uint8_t arch, uint32_t nowMs) {
  if (arch >= ARCH_COUNT) return;
  p_ = baseExpression(arch);
  sig_ = hashParams(p_);
  beginExpression(nowMs, 5000u);

  // The contact sheet shows the base look, centred and still.
  agentState_ = AGENT_IDLE;
  onHome_ = false;
  gazeX_ = gazeTX_;
  gazeY_ = gazeTY_;
  gazeVX_ = gazeVY_ = 0;
  nextGazeMs_ = nowMs + 1000000u;
  eyeMoveX_ = eyeMoveY_ = 0;
  eyeMoveVX_ = eyeMoveVY_ = 0;
  eyeMoveTX_ = eyeMoveTY_ = 0;
  nextEyeMoveMs_ = nowMs + 1000000u;
}
#endif

void Engine::updateBlink(uint32_t nowMs) {
  if (agentState_ == AGENT_INPUT) {
    // Keep the question mark whole. A blink would cut it in half, and the
    // face would stop asking for a moment.
    blinking_ = false;
    blinkAmt_ = 0;
    return;
  }
  if (blinking_) {
    const uint32_t age = nowMs - blinkStart_;
    if (age >= blinkDur_) {
      blinking_ = false;
      blinkAmt_ = 0;
      const bool sleepy = p_.arch == ARCH_SLEEPY || p_.arch == ARCH_BORED;
      const bool anxious = p_.arch == ARCH_SCARED || p_.arch == ARCH_GLITCH;
      // One rare double blink is possible. A third blink in a row is not.
      if (blinkChain_ == 0 && rng_.chance(6)) {
        blinkChain_ = 1;
        nextBlink_ = nowMs + 160 + rng_.range(140);
      } else {
        blinkChain_ = 0;
        uint32_t wait = 6500 + rng_.range(8000);
        if (sleepy) wait = (uint32_t)((float)wait * 1.8f);
        if (anxious) wait = (uint32_t)((float)wait * 0.75f);
        if (s_.energy > 1.01f) wait = (uint32_t)((float)wait / s_.energy);
        nextBlink_ = nowMs + wait;
      }
    } else {
      const float u = (float)age / (float)blinkDur_;
      blinkAmt_ = (u < 0.42f) ? (u / 0.42f) : ((1.0f - u) / 0.58f);
    }
    return;
  }

  blinkAmt_ = 0;
  if ((int32_t)(nowMs - nextBlink_) >= 0) {
    blinking_ = true;
    blinkStart_ = nowMs;
    blinkDur_ = 240 + rng_.range(121);
    if (p_.arch == ARCH_SLEEPY) blinkDur_ += 120;
    if (p_.arch == ARCH_SCARED) blinkDur_ -= 40;
    if (blinkDur_ < 180) blinkDur_ = 180;
  }
}

void Engine::updateEffects(float dt) {
  flash_ = fmaxf(0.0f, flash_ - dt * 3.4f);

  glitch_ = 0;
  if (p_.effect == EFFECT_GLITCH) {
    const float cycle = fmodf(t_ + 0.10f, 2.1f);
    if (cycle < 0.28f) glitch_ = 1.0f - cycle / 0.28f;
  }

  zoom_ = 1.0f;
  if (p_.effect == EFFECT_ZOOM) zoom_ = 1.0f + 0.04f * sinf(t_ * 2.4f);

  // A short tremble, not a screen shake. A small offset on the eye pair reads
  // as tension; a big, fast one reads as a broken display. Two low
  // frequencies stay smooth at 30 frames per second, and the decay is quick.
  int sx = 0, sy = 0;
  if (p_.effect == EFFECT_SHAKE) {
    const float decay = expf(-t_ * 1.7f);
    const float ph = (float)(noiseSeed_ % 29u);
    sx = (int)lroundf((sinf(t_ * 9.0f + ph * 0.6f) * 2.4f +
                       sinf(t_ * 20.0f + ph) * 0.8f) * decay);
    sy = (int)lroundf((cosf(t_ * 7.6f + ph * 0.5f) * 1.5f +
                       cosf(t_ * 17.0f + ph) * 0.5f) * decay);
  }
  shakeX_ = sx;
  shakeY_ = sy;

  if (!s_.effects) {
    flash_ = 0;
    glitch_ = 0;
    zoom_ = 1;
    shakeX_ = shakeY_ = 0;
  }
}

void Engine::update(float dt, uint32_t nowMs) {
  if (dt > 0.06f) dt = 0.06f;
  if (frozen_) {
    // Pause the phase timer, so play() keeps the time that was left.
    if (!frozenPrev_) {
      frozenPrev_ = true;
      frozenLastMs_ = nowMs;
    } else {
      const uint32_t delta = nowMs - frozenLastMs_;
      frozenLastMs_ = nowMs;
      exprEnd_ += delta;
      exprStart_ += delta;
    }
  } else {
    frozenPrev_ = false;
    if ((int32_t)(nowMs - exprEnd_) >= 0) {
      if (agentState_ == AGENT_ERROR) {
        // A broken face that flips between shocked and glitched.
        errorFlip_ = !errorFlip_;
        startFixedFace(errorFlip_ ? ARCH_GLITCH : ARCH_SHOCKED, nowMs, 1400);
      } else if (agentState_ == AGENT_THINKING) {
        startFixedFace(ARCH_FOCUS, nowMs, 0x3FFFFFFFu);
      } else if (agentState_ == AGENT_INPUT) {
        startFixedFace(ARCH_SKEPTICAL, nowMs, 0x3FFFFFFFu);
      } else if (onHome_) {
        startExpression(nowMs);
      } else {
        startHome(nowMs);
      }
    }
  }

  t_ = (nowMs - exprStart_) * 0.001f;
  if (t_ < 0) t_ = 0;

  // Gaze: look at a new random point now and then. Spring to it.
  if ((int32_t)(nowMs - nextGazeMs_) >= 0 || nextGazeMs_ == 0) {
    // The pupils travel further now. On the main face they scan the desk; on a
    // guest they flick about more, except on a stare.
    float spreadX = 2.8f;
    float spreadY = 1.9f;
    uint32_t gapMs = 260u + rng_.range(650);
    if (agentState_ == AGENT_INPUT) {
      spreadX = 1.3f;
      spreadY = 0.9f;
      gapMs = 600u + rng_.range(600);
    } else if (onHome_) {
      spreadX = 4.4f;
      spreadY = 3.0f;
      gapMs = 280u + rng_.range(780);
    } else if (p_.arch == ARCH_DAZED) {
      spreadX = 3.4f;
      spreadY = 2.5f;
    } else if (p_.arch == ARCH_GLITCH) {
      spreadX = 3.2f;
      spreadY = 2.3f;
    } else if (p_.arch == ARCH_FOCUS) {
      spreadX = 0.9f;
      spreadY = 0.6f;
    } else if (p_.arch == ARCH_SLEEPY || p_.arch == ARCH_BORED) {
      spreadX = 1.5f;
      spreadY = 1.0f;
    } else if (p_.arch == ARCH_SCARED) {
      spreadX = 3.4f;
      spreadY = 2.7f;
      gapMs = 180u + rng_.range(420);
    }
    gazeTX_ = p_.gazeX * 1.5f + rng_.between(-spreadX, spreadX);
    gazeTY_ = p_.gazeY * 1.2f + rng_.between(-spreadY, spreadY);
    nextGazeMs_ = nowMs + gapMs;
  }

  const float gazeK = 190.0f;
  const float gazeC = 23.0f;
  gazeVX_ += (gazeK * (gazeTX_ - gazeX_) - gazeC * gazeVX_) * dt;
  gazeX_ += gazeVX_ * dt;
  gazeVY_ += (gazeK * (gazeTY_ - gazeY_) - gazeC * gazeVY_) * dt;
  gazeY_ += gazeVY_ * dt;

  // The whole eye pair drifts across the screen on a slow spring, like a big
  // stage face. The pupils still move separately inside the eyes.
  if ((int32_t)(nowMs - nextEyeMoveMs_) >= 0) {
    // The whole eye pair is the head. Give it a target that is often far from
    // where it is now, so each sweep crosses a real part of the screen.
    float ampX = 13.5f;
    float ampY = 8.2f;
    uint32_t waitLo = 900u;
    uint32_t waitHi = 2600u;
    if (!onHome_) {
      // A lively face moves more; a heavy or staring face moves less.
      ampX = 10.5f + 0.8f * (float)p_.bounce;
      ampY = 5.6f + 0.6f * (float)p_.bounce;
      waitLo = 800u;
      waitHi = 2400u;
      if (p_.arch == ARCH_FOCUS) {
        ampX = 4.5f;
        ampY = 3.0f;
      } else if (p_.arch == ARCH_SLEEPY) {
        ampX = 6.5f;
        ampY = 3.4f;
      } else if (p_.arch == ARCH_BORED) {
        ampX = 7.0f;
        ampY = 3.5f;
      } else if (p_.arch == ARCH_FURIOUS || p_.arch == ARCH_SCARED) {
        ampX += 1.2f;
        ampY += 0.8f;
        waitLo = 650u;
      }
    }

    // A held state should not wander like a playful guest.
    if (agentState_ == AGENT_INPUT) {
      ampX = 5.0f;
      ampY = 3.2f;
      waitLo = 1200u;
      waitHi = 2600u;
    }

    float tx = 0.0f;
    for (uint8_t tries = 0; tries < 8; ++tries) {
      tx = rng_.between(-ampX, ampX);
      if (fabsf(tx - eyeMoveX_) >= ampX * 0.55f) break;
    }
    float ty = 0.0f;
    for (uint8_t tries = 0; tries < 6; ++tries) {
      ty = rng_.between(-ampY, ampY);
      if (fabsf(ty - eyeMoveY_) >= ampY * 0.35f) break;
    }
    eyeMoveTX_ = tx;
    eyeMoveTY_ = ty;
    nextEyeMoveMs_ = nowMs + waitLo + rng_.range(waitHi - waitLo + 1);

    // More than half the time the pupils look where the head is going, so a
    // sweep reads as one look and not as two independent motions.
    if (rng_.chance(55)) {
      gazeTX_ = p_.gazeX * 1.5f + (tx / ampX) * 3.2f;
      gazeTY_ = p_.gazeY * 1.2f + (ty / ampY) * 1.8f;
      nextGazeMs_ = nowMs + 300u + rng_.range(650);
    }
  }
  const float eyeK = 20.0f;
  const float eyeC = 8.6f;
  eyeMoveVX_ += (eyeK * (eyeMoveTX_ - eyeMoveX_) - eyeC * eyeMoveVX_) * dt;
  eyeMoveX_ += eyeMoveVX_ * dt;
  eyeMoveVY_ += (eyeK * (eyeMoveTY_ - eyeMoveY_) - eyeC * eyeMoveVY_) * dt;
  eyeMoveY_ += eyeMoveVY_ * dt;

  const float div = p_.divergence * 1.1f;
  gazeLX_ = gazeX_ + div;
  gazeRX_ = gazeX_ - div;
  gazeLY_ = gazeY_;
  gazeRY_ = gazeY_ + (p_.divergence != 0 ? sinf(t_ * 1.7f) * 0.8f : 0);

  // Pupil: a small pop at the start of each expression, then a slow pulse.
  const float pupilTarget =
      1.0f + 0.06f * sinf(t_ * (1.15f + 0.35f * p_.tempo) + 0.7f);
  pupilV_ += (170.0f * (pupilTarget - pupilScale_) - 15.0f * pupilV_) * dt;
  pupilScale_ += pupilV_ * dt;
  if (pupilScale_ < 0.45f) pupilScale_ = 0.45f;
  if (pupilScale_ > 1.25f) pupilScale_ = 1.25f;

  // Bounce: a spring with a kick at the start, plus a slow breathing bob.
  const float bobTarget =
      sinf(t_ * (1.05f + 0.3f * p_.tempo)) * (0.3f + 0.55f * p_.bounce);
  bobV_ += (95.0f * (bobTarget - bobY_) - 9.5f * bobV_) * dt;
  bobY_ += bobV_ * dt;
  squash_ = bobY_ * 0.006f;
  if (squash_ < -0.045f) squash_ = -0.045f;
  if (squash_ > 0.045f) squash_ = 0.045f;

  updateBlink(nowMs);
  updateEffects(dt);
}

const char *Engine::archetypeName() const {
  return buffy::archetypeName((Archetype)p_.arch);
}

}  // namespace buffy
