// Buffy eye system — procedural expression engine.
//
// One expression is a set of small, quantized parameters: lids, lid slants,
// lid bows, pupils and gaze. A base archetype gives the emotion its shape.
// Random modifiers make each one different.
//
// The engine builds a deck of 1024 expressions with no duplicate parameter
// sets, shuffles it, and deals it without repeats. A new deck is built when the
// old one is empty. Each expression also has its own motion, so the same face
// never moves the same way twice.

#pragma once

#include "config.h"

namespace buffy {

enum Archetype : uint8_t {
  ARCH_NEUTRAL = 0,
  ARCH_HAPPY,
  ARCH_SKEPTICAL,
  ARCH_SHOCKED,
  ARCH_FURIOUS,
  ARCH_SAD,
  ARCH_SLEEPY,
  ARCH_LOVE,
  ARCH_MISCHIEF,
  ARCH_DRAMATIC,
  ARCH_GLITCH,
  ARCH_DAZED,
  ARCH_FOCUS,
  ARCH_LAUGH,
  ARCH_SMUG,
  ARCH_SCARED,
  ARCH_BORED,
  ARCH_HYPNO,
  ARCH_CONFUSED,
  ARCH_EXCITED,
  ARCH_PROUD,
  ARCH_SHY,
  ARCH_COUNT
};

enum EffectKind : uint8_t {
  EFFECT_NONE = 0,
  EFFECT_SHAKE,
  EFFECT_GLITCH,
  EFFECT_FLASH,
  EFFECT_ZOOM,
  EFFECT_COUNT
};

// The face follows the agent that wears it. These are set by the web
// dashboard and by the serial console. IDLE runs the normal home/guest show.
enum AgentState : uint8_t {
  AGENT_IDLE = 0,   // calm, blinking, looking around the desk
  AGENT_THINKING,   // focused eyes with falling code behind them
  AGENT_INPUT,      // an open, asking face with a question mark in each pupil
  AGENT_ERROR,      // shocked face that flips to a glitch face
  AGENT_DONE,       // happy face with a check in each pupil
  AGENT_COUNT
};

// How the upper lid line is shaped. This is what gives a face its brow
// attitude without drawing a separate brow above the eye.
enum LidStyle : uint8_t {
  LID_FLAT = 0,   // straight lid
  LID_ARCH,       // soft lift in the middle
  LID_KINK,       // lifted at the outside, heavy at the nose
  LID_COUNT
};

// All fields are quantized. The deck uses this exact set as the identity of an
// expression: two expressions with the same signature are the same face.
struct ExpParams {
  uint8_t arch;
  uint8_t lidL, lidR;       // lid rows cut from the top, 0..26
  int8_t slantL, slantR;    // extra rows at the nose corner, -6..6
  uint8_t botL, botR;       // lid rows cut from the bottom, 0..5
  uint8_t bowL, bowR;       // upper lid bow, 0..4 rows
  uint8_t styleL, styleR;   // LidStyle
  uint8_t pupil;            // pupil size, 0..4
  int8_t gazeX, gazeY;      // base look direction, -3..3
  int8_t divergence;        // crossed / wall eyes, -2..2
  uint8_t effect;           // EffectKind
  uint8_t bounce;           // bounce strength, 0..4
  uint8_t tempo;            // animation speed, 0..3
  uint8_t eyeSize;          // 0 small .. 4 big
  uint8_t eyeAspect;        // 0 tall, 1 normal, 2 wide
  int8_t eyeAsym;           // one eye bigger, -2..2
};

class Engine {
 public:
  // The mix of archetypes and modifiers for each personality preset.
  struct Profile {
    uint8_t weight[ARCH_COUNT];
    uint8_t asymPct;
    uint8_t effectPct;
    uint8_t weirdPct;
    uint8_t stylePct;
  };

  void begin(const Settings &settings);
  void update(float dt, uint32_t nowMs);
  void applySettings(const Settings &settings, uint32_t nowMs);

  // Jump to the next expression now. Used by the serial "next" command and by
  // the preview tool.
  void forceNext(uint32_t nowMs);
  void setFrozen(bool frozenNow);
  bool frozen() const { return frozen_; }
  bool onHome() const { return onHome_; }

  // Switch the face group. IDLE resumes the normal home/guest mix.
  void setAgentState(AgentState state, uint32_t nowMs);
  AgentState agentState() const { return agentState_; }
  bool checkPupils() const { return agentState_ == AGENT_DONE; }
  bool questionPupil() const { return agentState_ == AGENT_INPUT; }

  const ExpParams &params() const { return p_; }
  const Settings &settings() const { return s_; }

  const char *archetypeName() const;
  uint32_t signature() const { return sig_; }
  uint16_t deckSize() const { return deckCount_; }
  uint16_t deckPosition() const { return deckPos_; }
  uint32_t deckSignature(uint16_t index) const {
    return index < deckCount_ ? sigs_[index] : 0;
  }
  uint32_t shownCount() const { return shown_; }
  float expressionAge() const { return t_; }

#ifndef ARDUINO
  // Host preview only: show one exact base archetype, with no random extras.
  void showReference(uint8_t arch, uint32_t nowMs);
#endif

  // Animation state for the renderer.
  float blink() const { return blinkAmt_; }
  float pupilScale() const { return pupilScale_; }
  float bobY() const { return bobY_; }
  float squash() const { return squash_; }
  float eyeMoveX() const { return eyeMoveX_; }
  float eyeMoveY() const { return eyeMoveY_; }
  float gazeLX() const { return gazeLX_; }
  float gazeLY() const { return gazeLY_; }
  float gazeRX() const { return gazeRX_; }
  float gazeRY() const { return gazeRY_; }
  float flash() const { return flash_; }
  float glitch() const { return glitch_; }
  float zoom() const { return zoom_; }
  int shakeX() const { return shakeX_; }
  int shakeY() const { return shakeY_; }
  uint32_t noiseSeed() const { return noiseSeed_; }

 private:
  struct Rng {
    uint32_t state = 1;
    void seed(uint32_t value) { state = value ? value : 1u; }
    uint32_t next() {
      uint32_t x = state;
      x ^= x << 13;
      x ^= x >> 17;
      x ^= x << 5;
      state = x;
      return x;
    }
    uint32_t range(uint32_t n) { return n ? next() % n : 0; }
    float unit() { return (next() >> 8) * (1.0f / 16777216.0f); }
    float between(float a, float b) { return a + (b - a) * unit(); }
    bool chance(uint8_t percent) { return percent >= 100 || range(100) < percent; }
  };

  Settings s_;
  ExpParams p_;
  uint32_t sig_ = 0;

  ExpParams deck_[DECK_SIZE];
  uint32_t sigs_[DECK_SIZE];
  uint16_t deckCount_ = 0;
  uint16_t deckPos_ = 0;

  uint32_t recent_[48] = {0};
  uint8_t recentPos_ = 0;
  uint8_t recentFill_ = 0;

  Rng rng_;

  uint32_t exprStart_ = 0;
  uint32_t exprEnd_ = 0;
  uint32_t shown_ = 0;
  float t_ = 0;

  float gazeX_ = 0, gazeY_ = 0;
  float gazeVX_ = 0, gazeVY_ = 0;
  float gazeTX_ = 0, gazeTY_ = 0;
  uint32_t nextGazeMs_ = 0;
  float gazeLX_ = 0, gazeLY_ = 0, gazeRX_ = 0, gazeRY_ = 0;

  float pupilScale_ = 1, pupilV_ = 0;
  float bobY_ = 0, bobV_ = 0;
  float squash_ = 0;

  // Slow drift of the whole eye pair across the screen, like the Sphere face.
  float eyeMoveX_ = 0, eyeMoveY_ = 0;
  float eyeMoveVX_ = 0, eyeMoveVY_ = 0;
  float eyeMoveTX_ = 0, eyeMoveTY_ = 0;
  uint32_t nextEyeMoveMs_ = 0;

  bool blinking_ = false;
  uint32_t blinkStart_ = 0;
  uint32_t blinkDur_ = 0;
  uint32_t nextBlink_ = 0;
  uint8_t blinkChain_ = 0;
  float blinkAmt_ = 0;

  float flash_ = 0;
  float glitch_ = 0;
  float zoom_ = 1;
  int shakeX_ = 0, shakeY_ = 0;
  uint32_t noiseSeed_ = 0;
  bool frozen_ = false;
  bool frozenPrev_ = false;
  uint32_t frozenLastMs_ = 0;
  bool onHome_ = false;

  AgentState agentState_ = AGENT_IDLE;
  bool errorFlip_ = false;

  const Profile &profile() const;
  uint8_t pickArchetype(const Profile &prof);
  ExpParams sampleExpression();
  void buildDeck();
  void shuffleDeck();
  void spreadDeck();
  bool isRecent(uint32_t sig) const;
  void remember(uint32_t sig);
  void startExpression(uint32_t nowMs);
  void startHome(uint32_t nowMs);
  void startWaitingFace(uint32_t nowMs);
  void startFixedFace(uint8_t arch, uint32_t nowMs, uint32_t holdMs);
  void beginExpression(uint32_t nowMs, uint32_t holdMs);
  uint32_t nextHoldMs();
  void updateBlink(uint32_t nowMs);
  void updateEffects(float dt);
};

const char *archetypeName(Archetype arch);
const char *agentStateName(AgentState state);

}  // namespace buffy
