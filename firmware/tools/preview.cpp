// Host preview and self-test for the Buffy expression engine.
//
// Build:
//   clang++ -std=c++17 -O2 -I firmware/buffy_eyes \
//     firmware/tools/preview.cpp firmware/buffy_eyes/expression.cpp \
//     firmware/buffy_eyes/render.cpp firmware/buffy_eyes/config.cpp \
//     -o /tmp/buffy_preview
//
// Run:
//   /tmp/buffy_preview 36 20261209 /tmp/buffy_frames
//
// It writes one 128x64 raw frame per expression, a manifest, and five frames
// of the same face in the five palettes. It also checks that the deck has no
// duplicate expression and measures repeats over 20,000 expressions.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>
#include <vector>

#include "config.h"
#include "expression.h"
#include "render.h"

using namespace buffy;

static void writeFrame(const char *path, const uint8_t *frame) {
  FILE *f = fopen(path, "wb");
  if (!f) {
    perror(path);
    return;
  }
  fwrite(frame, 1, (size_t)SCREEN_W * SCREEN_H / 8u, f);
  fclose(f);
}

static const char *effectName(uint8_t v) {
  static const char *names[] = {"none", "shake", "glitch", "flash", "zoom"};
  return v <= EFFECT_ZOOM ? names[v] : "?";
}

int main(int argc, char **argv) {
  const int count = argc > 1 ? atoi(argv[1]) : 36;
  const uint32_t seed =
      argc > 2 ? (uint32_t)strtoul(argv[2], nullptr, 0) : 20261209u;
  const char *outDir = argc > 3 ? argv[3] : "/tmp/buffy_frames";

  mkdir(outDir, 0777);

  Settings s = makeSettings(PRESET_SPHERE);
  s.seed = seed;
  Engine engine;
  engine.begin(s);

  printf("preset %s  seed %lu  deck %u\n", presetName(s.preset),
         (unsigned long)s.seed, engine.deckSize());

  // 1. Every entry in the deck must be different.
  std::vector<uint32_t> deckSigs;
  for (uint16_t i = 0; i < engine.deckSize(); ++i) {
    deckSigs.push_back(engine.deckSignature(i));
  }
  std::vector<uint32_t> sorted = deckSigs;
  std::sort(sorted.begin(), sorted.end());
  const size_t uniqueDeck =
      (size_t)(std::unique(sorted.begin(), sorted.end()) - sorted.begin());
  printf("deck check: %u entries, %u unique, %u duplicates\n",
         engine.deckSize(), (unsigned)uniqueDeck,
         (unsigned)(engine.deckSize() - uniqueDeck));

  // 2. Simulate 20,000 expressions (about one day at 4.3 s each) and count
  //    exact repeats of the full parameter set.
  Engine day;
  day.begin(s);
  std::vector<uint32_t> sigs;
  sigs.reserve(20000);
  for (int i = 0; i < 20000; ++i) {
    day.forceNext(1000u + (uint32_t)i * 4300u);
    sigs.push_back(day.signature());
  }
  sorted = sigs;
  std::sort(sorted.begin(), sorted.end());
  size_t runs = 0;
  size_t maxRun = 0;
  size_t run = 1;
  for (size_t i = 1; i < sorted.size(); ++i) {
    if (sorted[i] == sorted[i - 1]) {
      ++run;
    } else {
      if (run > 1) ++runs;
      if (run > maxRun) maxRun = run;
      run = 1;
    }
  }
  if (run > 1) ++runs;
  if (run > maxRun) maxRun = run;
  const size_t uniqueDay =
      (size_t)(std::unique(sorted.begin(), sorted.end()) - sorted.begin());
  printf("day check: 20000 expressions, %u unique, %u repeated signatures "
         "in %u groups, max %u copies\n",
         (unsigned)uniqueDay, (unsigned)(20000 - uniqueDay), (unsigned)runs,
         (unsigned)maxRun);

  // 3. Check every preset builds a full deck with no duplicate.
  for (uint8_t p = 0; p < PRESET_COUNT; ++p) {
    Settings ps = s;
    ps.preset = (Preset)p;
    Engine check;
    check.begin(ps);
    std::vector<uint32_t> sig;
    for (uint16_t i = 0; i < check.deckSize(); ++i) {
      sig.push_back(check.deckSignature(i));
    }
    std::sort(sig.begin(), sig.end());
    const size_t u =
        (size_t)(std::unique(sig.begin(), sig.end()) - sig.begin());
    printf("preset %-8s deck %u, unique %u%s\n", presetName((Preset)p),
           check.deckSize(), (unsigned)u,
           (u == check.deckSize() && check.deckSize() == DECK_SIZE)
               ? ""
               : "  <-- CHECK");
  }

  // 4. Render the sheet frames.
  char path[512];
  snprintf(path, sizeof(path), "%s/manifest.csv", outDir);
  FILE *manifest = fopen(path, "w");
  if (manifest) {
    fprintf(manifest,
            "index,archetype,sig,lidL,lidR,slantL,slantR,botL,botR,pupil,"
            "effect\n");
  }

  uint32_t now = 1000;
  auto emit = [&](int i) {
    for (int k = 0; k < 18; ++k) {  // about 0.6 s after the expression starts
      now += 33;
      engine.update(0.033f, now);
    }
    // Do not catch a blink in the contact sheet.
    for (int k = 0; k < 20 && engine.blink() > 0.01f; ++k) {
      now += 33;
      engine.update(0.033f, now);
    }

    uint8_t frame[SCREEN_W * SCREEN_H / 8u];
    renderFrame(engine, frame);
    snprintf(path, sizeof(path), "%s/frame_%02d.bin", outDir, i);
    writeFrame(path, frame);

    const ExpParams &p = engine.params();
    printf("%02d  %-9s  sig %08lX  pupil %u  lids %u/%u  effect %s\n", i,
           engine.archetypeName(), (unsigned long)engine.signature(), p.pupil,
           p.lidL, p.lidR, effectName(p.effect));
    if (manifest) {
      fprintf(manifest, "%d,%s,%08lX,%u,%u,%d,%d,%u,%u,%u,%u\n", i,
              engine.archetypeName(), (unsigned long)engine.signature(),
              p.lidL, p.lidR, p.slantL, p.slantR, p.botL, p.botR, p.pupil,
              p.effect);
    }
  };

  // The first frames are one guaranteed face per archetype, so the contact
  // sheet shows every archetype even when a preset gives one a low weight.
  int i = 0;
  for (; i < count && i < ARCH_COUNT; ++i) {
    engine.showReference((uint8_t)i, now);
    emit(i);
  }
  for (; i < count; ++i) {
    engine.forceNext(now);
    emit(i);
  }
  if (manifest) fclose(manifest);

  // 5. One and a half seconds of a good open-eyed face, for the GIF.
  Engine demo;
  demo.begin(s);
  uint32_t demoNow = 1000;
  // Find a friendly open-eyed face for the GIF and the palette strip.
  for (int tries = 0; tries < 80; ++tries) {
    demo.forceNext(demoNow);
    const ExpParams &dp = demo.params();
    if (dp.arch == ARCH_HAPPY && dp.lidL <= 6 && dp.lidR <= 6) break;
  }
  for (int i = 0; i < 18; ++i) {
    demoNow += 33;
    demo.update(0.033f, demoNow);
  }
  demo.setFrozen(true);
  for (int i = 0; i < 48; ++i) {
    demoNow += 33;
    demo.update(0.033f, demoNow);
    uint8_t frame[SCREEN_W * SCREEN_H / 8u];
    renderFrame(demo, frame);
    snprintf(path, sizeof(path), "%s/anim_%02d.bin", outDir, i);
    writeFrame(path, frame);
  }

  // 6. Agent state frames for the face sheet.
  Engine states;
  states.begin(s);
  uint32_t stateNow = 1000;
  const AgentState kStates[AGENT_COUNT] = {AGENT_IDLE, AGENT_THINKING,
                                           AGENT_INPUT, AGENT_ERROR, AGENT_DONE};
  for (uint8_t id = 0; id < AGENT_COUNT; ++id) {
    states.setAgentState(kStates[id], stateNow);
    for (int k = 0; k < 18; ++k) {
      stateNow += 33;
      states.update(0.033f, stateNow);
    }
    for (int k = 0; k < 20 && states.blink() > 0.01f; ++k) {
      stateNow += 33;
      states.update(0.033f, stateNow);
    }
    uint8_t frame[SCREEN_W * SCREEN_H / 8u];
    renderFrame(states, frame);
    snprintf(path, sizeof(path), "%s/state_%u.bin", outDir, id);
    writeFrame(path, frame);
    printf("state %-9s frame %u\n", agentStateName(kStates[id]), id);
    if (id == 3) {  // The error state also flips to the glitched face.
      for (int k = 0; k < 60; ++k) {
        stateNow += 33;
        states.update(0.033f, stateNow);
      }
      renderFrame(states, frame);
      snprintf(path, sizeof(path), "%s/state_5.bin", outDir);
      writeFrame(path, frame);
      printf("state error-glitch frame 5\n");
    }
  }

  // 7. Palette strip: the same face in all five palettes.
  for (uint8_t id = 0; id < PAL_COUNT; ++id) {
    Settings ps = demo.settings();
    ps.paletteId = (PaletteId)id;
    ps.palette = paletteFor((PaletteId)id);
    demo.applySettings(ps, demoNow);
    uint8_t frame[SCREEN_W * SCREEN_H / 8u];
    renderFrame(demo, frame);
    snprintf(path, sizeof(path), "%s/palette_%u.bin", outDir, id);
    writeFrame(path, frame);
  }

  printf("wrote %d frames, 48 animation frames and a palette strip to %s\n",
         count, outDir);
  return 0;
}
