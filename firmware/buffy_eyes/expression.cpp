#include "expression.h"

#include <math.h>
#include <string.h>

namespace buffy {
namespace {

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
    // neutral
    {2, 2, 0, 0, 0, 1, 1, 1, LID_ARCH, LID_ARCH, 2, 0, 0, 1, 1, 2, 1},
    // happy: open, lower lids up, soft smile in the eyes
    {0, 0, -1, -1, 2, 2, 2, 2, LID_ARCH, LID_ARCH, 3, 0, 0, 2, 2, 3, 2},
    // skeptical: one eye lower, one lid arched, look to the side
    {9, 2, 3, 0, 1, 0, 0, 1, LID_FLAT, LID_ARCH, 1, 2, 0, 0, 1, 2, 1},
    // shocked: wide open, small pupils, lots of white
    {0, 0, 0, 0, 0, 0, 3, 3, LID_ARCH, LID_ARCH, 1, 0, 0, 3, 2, 4, 0},
    // furious: heavy kinked lids, wide eyes, small pupils, glare down
    {10, 10, 5, 5, 2, 2, 0, 0, LID_KINK, LID_KINK, 1, 0, 1, 2, 2, 2, 2},
    // sad: heavy lids, outside corners down, look down
    {9, 9, -4, -4, 1, 1, 1, 1, LID_FLAT, LID_FLAT, 2, 0, 1, 0, 0, 3, 0},
    // sleepy: heavy lids, slow
    {18, 18, 0, 0, 3, 3, 1, 1, LID_ARCH, LID_ARCH, 1, 0, 1, 0, 0, 1, 1},
    // love: big soft eyes, big pupils
    {3, 3, -1, -1, 1, 1, 2, 2, LID_ARCH, LID_ARCH, 4, 0, 0, 2, 2, 4, 0},
    // mischief: one eye squinted, look to the side
    {3, 8, 2, 0, 1, 0, 1, 0, LID_ARCH, LID_FLAT, 2, 2, 0, 2, 2, 2, 1},
    // dramatic: big open eyes, tall, big pupil
    {1, 1, 0, 0, 0, 0, 3, 3, LID_ARCH, LID_ARCH, 3, 0, 0, 3, 2, 4, 0},
    // glitch: uneven lids, crossed gaze, small pupil
    {6, 9, 2, -2, 1, 2, 0, 0, LID_KINK, LID_FLAT, 1, -2, 0, 1, 2, 2, 1},
    // dazed: uneven lids, loose gaze
    {6, 4, -2, 2, 1, 1, 0, 1, LID_FLAT, LID_ARCH, 1, 2, 1, 0, 0, 1, 1},
    // focus: narrow steady eyes, small pupils
    {6, 6, 1, 1, 1, 1, 0, 0, LID_FLAT, LID_FLAT, 1, 1, 0, 0, 1, 2, 2},
    // laugh: squeezed from below, bouncy
    {0, 0, -1, -1, 4, 4, 2, 2, LID_ARCH, LID_ARCH, 3, 0, 0, 4, 3, 3, 2},
    // smug: one eye half shut, look to the side
    {8, 2, 3, 0, 1, 0, 0, 1, LID_FLAT, LID_ARCH, 2, 2, 0, 1, 1, 2, 1},
    // scared: wide eyes, small pupils, tall
    {0, 0, -2, -2, 0, 0, 3, 3, LID_ARCH, LID_ARCH, 1, 0, 0, 3, 3, 4, 0},
    // bored: flat heavy lids, look away
    {15, 16, 0, 0, 2, 2, 1, 1, LID_FLAT, LID_FLAT, 2, 2, 0, 0, 0, 1, 1},
    // hypno: soft round eyes, slow float
    {5, 5, 0, 0, 1, 1, 2, 2, LID_ARCH, LID_ARCH, 2, 0, 0, 1, 1, 3, 0},
};

// Weights, then the chance of each kind of modifier, in percent.
const Engine::Profile kProfiles[PRESET_COUNT] = {
    //  neu hap ske sho fur sad sle lov mis dra gli daz foc lau smu sca bor hyp
    {{6, 10, 7, 8, 4, 5, 5, 5, 8, 10, 4, 4, 5, 7, 6, 4, 4, 4}, 35, 20, 12, 25},
    {{22, 6, 22, 2, 4, 5, 12, 2, 3, 2, 1, 4, 10, 2, 12, 1, 14, 1}, 25, 4, 6, 10},
    {{4, 6, 4, 10, 4, 2, 3, 3, 22, 3, 10, 4, 2, 12, 6, 3, 2, 6}, 65, 35, 45, 55},
    {{14, 16, 4, 2, 1, 10, 18, 14, 4, 1, 1, 4, 3, 6, 3, 6, 6, 1}, 20, 5, 8, 15},
    {{5, 12, 6, 12, 8, 3, 2, 8, 5, 22, 3, 2, 3, 7, 8, 5, 2, 3}, 35, 35, 15, 35},
    {{3, 2, 4, 10, 3, 2, 2, 1, 8, 4, 32, 8, 3, 4, 3, 4, 2, 12}, 55, 45, 55, 65},
};

const char *const kArchNames[ARCH_COUNT] = {
    "neutral",  "happy",   "skeptical", "shocked", "furious", "sad",
    "sleepy",   "love",    "mischief",  "dramatic", "glitch", "dazed",
    "focus",    "laugh",   "smug",      "scared",  "bored",  "hypno",
};

}  // namespace

const char *archetypeName(Archetype arch) {
  if ((uint8_t)arch >= ARCH_COUNT) return "?";
  return kArchNames[arch];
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
  startExpression(0);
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
    startExpression(nowMs);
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

  auto R = [this](int lo, int hi) -> uint8_t {
    return (uint8_t)(lo + (int)rng_.range((uint32_t)(hi - lo + 1)));
  };
  auto S = [this](int lo, int hi) -> int8_t {
    return (int8_t)(lo + (int)rng_.range((uint32_t)(hi - lo + 1)));
  };

  ExpParams p;
  memset(&p, 0, sizeof(p));
  p.arch = pickArchetype(prof);
  const Base &b = kBases[p.arch];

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

  // A little extra life. The archetype stays readable.
  if (rng_.chance(28)) p.styleL = (uint8_t)rng_.range(LID_COUNT);
  if (rng_.chance(28)) p.styleR = (uint8_t)rng_.range(LID_COUNT);
  if (rng_.chance(22)) p.bowL = (uint8_t)rng_.range(5);
  if (rng_.chance(22)) p.bowR = (uint8_t)rng_.range(5);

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
      if (rng_.chance(35)) p.effect = EFFECT_SHAKE;
      break;
    case ARCH_DRAMATIC:
      if (rng_.chance(40)) p.effect = EFFECT_ZOOM;
      break;
    case ARCH_GLITCH:
      p.effect = EFFECT_GLITCH;
      break;
    case ARCH_DAZED:
      if (rng_.chance(25)) p.effect = EFFECT_ZOOM;
      break;
    case ARCH_SCARED:
      if (rng_.chance(40)) p.effect = EFFECT_SHAKE;
      break;
    case ARCH_LAUGH:
      if (rng_.chance(18)) p.effect = EFFECT_SHAKE;
      break;
    default:
      break;
  }
  if (p.effect == EFFECT_NONE && s_.effects && rng_.chance(prof.effectPct)) {
    p.effect = (uint8_t)(EFFECT_SHAKE + rng_.range(EFFECT_COUNT - 1));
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

  remember(sig_);
  ++shown_;

  gazeX_ = p_.gazeX * 1.3f;
  gazeY_ = p_.gazeY * 1.1f;
  gazeTX_ = gazeX_;
  gazeTY_ = gazeY_;
  nextGazeMs_ = nowMs + 250 + rng_.range(900);

  pupilScale_ = 0.58f;
  pupilV_ = 0;
  bobY_ = 0;
  bobV_ = ((rng_.next() & 1u) ? 0.7f : -0.7f) * (18.0f + 18.0f * p_.bounce);
  squash_ = 0;

  blinking_ = false;
  blinkAmt_ = 0;
  nextBlink_ = nowMs + 800 + rng_.range(3000);

  flash_ = (p_.effect == EFFECT_FLASH) ? 1.0f : 0.0f;
  glitch_ = 0;
  zoom_ = 1;
  shakeX_ = shakeY_ = 0;
  noiseSeed_ = sig_ ^ rng_.next();

  exprStart_ = nowMs;
  exprEnd_ = nowMs + nextHoldMs();
  t_ = 0;
}

void Engine::forceNext(uint32_t nowMs) { startExpression(nowMs); }

void Engine::setFrozen(bool frozenNow) { frozen_ = frozenNow; }

void Engine::updateBlink(uint32_t nowMs) {
  if (blinking_) {
    const uint32_t age = nowMs - blinkStart_;
    if (age >= blinkDur_) {
      blinking_ = false;
      blinkAmt_ = 0;
      const bool sleepy = p_.arch == ARCH_SLEEPY || p_.arch == ARCH_BORED;
      const uint8_t doubleChance = p_.arch == ARCH_SCARED ? 35 : 18;
      if (rng_.chance(doubleChance)) {
        nextBlink_ = nowMs + 90 + rng_.range(130);
      } else {
        uint32_t wait = 2300 + rng_.range(5200);
        if (sleepy) wait = (uint32_t)((float)wait * 1.6f);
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
    blinkDur_ = 130 + rng_.range(90);
    if (p_.arch == ARCH_SLEEPY) blinkDur_ += 160;
    if (p_.arch == ARCH_SCARED) blinkDur_ -= 25;
    if (blinkDur_ < 90) blinkDur_ = 90;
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

  float amp = 0;
  if (p_.effect == EFFECT_SHAKE) amp = 2.6f * expf(-t_ * 1.1f);
  shakeX_ = (int)lroundf(sinf(t_ * 61.0f + (float)(noiseSeed_ % 7u)) * amp);
  shakeY_ = (int)lroundf(cosf(t_ * 73.0f + (float)(noiseSeed_ % 5u)) * amp * 0.6f);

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
    exprEnd_ = nowMs + 2000;
  } else if ((int32_t)(nowMs - exprEnd_) >= 0) {
    startExpression(nowMs);
  }

  t_ = (nowMs - exprStart_) * 0.001f;
  if (t_ < 0) t_ = 0;

  // Gaze: look at a new random point now and then. Spring to it.
  if ((int32_t)(nowMs - nextGazeMs_) >= 0 || nextGazeMs_ == 0) {
    float spread = 1.0f;
    if (p_.arch == ARCH_DAZED) spread = 2.2f;
    else if (p_.arch == ARCH_GLITCH) spread = 2.0f;
    else if (p_.arch == ARCH_FOCUS) spread = 0.35f;
    else if (p_.arch == ARCH_SLEEPY || p_.arch == ARCH_BORED) spread = 0.6f;
    gazeTX_ = p_.gazeX * 1.3f + rng_.between(-spread, spread);
    gazeTY_ = p_.gazeY * 1.1f + rng_.between(-spread * 0.7f, spread * 0.7f);
    nextGazeMs_ = nowMs + 280 + rng_.range(1500);
  }

  const float gazeK = 110.0f;
  const float gazeC = 13.5f;
  gazeVX_ += (gazeK * (gazeTX_ - gazeX_) - gazeC * gazeVX_) * dt;
  gazeX_ += gazeVX_ * dt;
  gazeVY_ += (gazeK * (gazeTY_ - gazeY_) - gazeC * gazeVY_) * dt;
  gazeY_ += gazeVY_ * dt;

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
