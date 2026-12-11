// Buffy eye system — 128 x 64 monochrome renderer.
//
// The renderer is pure C++. It has no U8g2 or Arduino calls, so the same code
// runs on the ESP32 and in the host preview tool.
//
// The look is Buffy's own: two tall oval eyes, a cream sclera, a large dark
// pupil and two catchlights. There are no brows, no icon props, no iris rings
// and no halo. The idle screen shows the eyes only; the state screens add
// falling code, question-mark pupils or pupil checks. The "w" mouth is a
// groove in the printed head.
//
// The renderer paints a grey shade buffer with rounded shapes, then turns that
// buffer into one bit per pixel. The solid palette uses a hard edge, which
// keeps the flat graphic look. The soft palette uses an 8 x 8 Bayer dither for
// a smoother edge.

#include "render.h"

#include <math.h>
#include <string.h>

namespace buffy {
namespace {

constexpr float PI_F = 3.14159265358979f;
constexpr int W = SCREEN_W;
constexpr int H = SCREEN_H;

// The eye before the user shape controls and the bounce. Tall and big, with a
// small gap, like the reference art.
constexpr float EYE_RX = 17.5f;
constexpr float EYE_RY = 20.6f;

uint8_t g_shade[W * H];

inline float clampf(float v, float lo, float hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

inline void clearShade() { memset(g_shade, 0, sizeof(g_shade)); }

inline void blendPx(int x, int y, uint8_t v, float a) {
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) return;
  if (a <= 0.0f) return;
  if (a > 1.0f) a = 1.0f;
  uint8_t &s = g_shade[y * W + x];
  s = (uint8_t)lroundf((float)s + ((float)v - (float)s) * a);
}

// Fill a part of one row. The ends get fractional coverage, so a curved edge
// is smooth before the dither.
void hSpan(int y, float x0, float x1, uint8_t v) {
  if (y < 0 || y >= H || x1 <= x0) return;
  if (x1 <= 0.0f || x0 >= (float)W) return;
  if (x0 < 0.0f) x0 = 0.0f;
  if (x1 > (float)W) x1 = (float)W;
  int a = (int)floorf(x0);
  int b = (int)floorf(x1);
  if (a == b) {
    blendPx(a, y, v, x1 - x0);
    return;
  }
  blendPx(a, y, v, (float)(a + 1) - x0);
  for (int x = a + 1; x < b; ++x) blendPx(x, y, v, 1.0f);
  if (b < W) blendPx(b, y, v, x1 - (float)b);
}

// Fill a part of one column.
void vSpan(int x, float y0, float y1, uint8_t v) {
  if (x < 0 || x >= W || y1 <= y0) return;
  if (y1 <= 0.0f || y0 >= (float)H) return;
  if (y0 < 0.0f) y0 = 0.0f;
  if (y1 > (float)H) y1 = (float)H;
  int a = (int)floorf(y0);
  int b = (int)floorf(y1);
  if (a == b) {
    blendPx(x, a, v, y1 - y0);
    return;
  }
  blendPx(x, a, v, (float)(a + 1) - y0);
  for (int y = a + 1; y < b; ++y) blendPx(x, y, v, 1.0f);
  if (b < H) blendPx(x, b, v, y1 - (float)b);
}

void fillDisc(float cx, float cy, float rx, float ry, uint8_t v) {
  if (rx < 0.2f) rx = 0.2f;
  if (ry < 0.2f) ry = 0.2f;
  const int y0 = (int)floorf(cy - ry);
  const int y1 = (int)ceilf(cy + ry);
  for (int y = y0; y <= y1; ++y) {
    const float dy = ((float)y + 0.5f - cy) / ry;
    if (fabsf(dy) >= 1.0f) continue;
    const float xh = rx * sqrtf(1.0f - dy * dy);
    hSpan(y, cx - xh, cx + xh, v);
  }
}

// n = 2 is an ellipse. A higher n gives a soft-cornered rectangle.
void fillSuperellipse(float cx, float cy, float rx, float ry, float n,
                      uint8_t v) {
  if (rx < 0.2f) rx = 0.2f;
  if (ry < 0.2f) ry = 0.2f;
  if (n < 2.0f) n = 2.0f;
  const int y0 = (int)floorf(cy - ry);
  const int y1 = (int)ceilf(cy + ry);
  for (int y = y0; y <= y1; ++y) {
    const float dy = fabsf(((float)y + 0.5f - cy) / ry);
    if (dy >= 1.0f) continue;
    const float inner = 1.0f - powf(dy, n);
    if (inner <= 0.0f) continue;
    const float xh = rx * powf(inner, 1.0f / n);
    hSpan(y, cx - xh, cx + xh, v);
  }
}

void strokeSegment(float x0, float y0, float x1, float y1, float thick,
                   uint8_t v, float alpha = 1.0f) {
  const float dx = x1 - x0;
  const float dy = y1 - y0;
  const float len2 = dx * dx + dy * dy;
  if (len2 < 0.0001f) {
    fillDisc(x0, y0, thick * 0.5f, thick * 0.5f, v);
    return;
  }
  const int ax = (int)floorf(fminf(x0, x1) - thick);
  const int bx = (int)ceilf(fmaxf(x0, x1) + thick);
  const int ay = (int)floorf(fminf(y0, y1) - thick);
  const int by = (int)ceilf(fmaxf(y0, y1) + thick);
  for (int y = ay; y <= by; ++y) {
    for (int x = ax; x <= bx; ++x) {
      const float px = (float)x + 0.5f;
      const float py = (float)y + 0.5f;
      float t = ((px - x0) * dx + (py - y0) * dy) / len2;
      t = clampf(t, 0.0f, 1.0f);
      const float ex = x0 + dx * t - px;
      const float ey = y0 + dy * t - py;
      const float d = sqrtf(ex * ex + ey * ey);
      const float cov = clampf(thick * 0.5f + 0.5f - d, 0.0f, 1.0f);
      if (cov > 0.0f) blendPx(x, y, v, cov * alpha);
    }
  }
}

float eyeHalfHeight(float u, float ry, float n) {
  const float au = fabsf(u);
  if (au >= 1.0f) return 0.0f;
  return ry * powf(1.0f - powf(au, n), 1.0f / n);
}

// One eye, in Buffy's own style. A tall cream oval, a large dark pupil that
// nearly fills it, a big catchlight high on the left and a small one low on
// the right. The lids cut the white and the pupil together.
void drawEye(const Engine &engine, bool left, float cx, float cy, float rx,
             float ry, float n, uint8_t lidRows, uint8_t botRows, int8_t slant,
             uint8_t bow, uint8_t style, uint8_t pupilLevel, float gazeX,
             float gazeY, float pupilScale, bool checkPupil, bool questionPupil) {
  const uint8_t ink = 255;

  // 1. The white of the eye.
  fillSuperellipse(cx, cy, rx, ry, n, ink);

  // 2. The pupil. It is big: level 2 already fills about two thirds of the
  //    eye width, and the tall oval fills about three quarters of the height.
  float pupilR = rx * (0.40f + 0.095f * (float)pupilLevel) * pupilScale;
  pupilR = clampf(pupilR, 2.0f, fminf(rx, ry) - 1.8f);
  const float pupilRY = fminf(pupilR * 1.30f, ry - 1.6f);

  // A heavy upper lid rolls the eye up a little. The pupil also sits a touch
  // high in the eye, as in the reference art.
  const float lift = (float)lidRows * 0.07f + ry * 0.025f;

  const float maxGX = fmaxf(0.0f, rx - pupilR - 1.2f);
  const float maxGY = fmaxf(0.0f, ry - pupilRY - 1.3f);
  const float ix = cx + clampf(gazeX, -maxGX, maxGX);
  const float iy = clampf(cy + clampf(gazeY, -maxGY, maxGY) - lift,
                          cy - maxGY, cy + maxGY);

  if (checkPupil) {
    // Done state: the pupil becomes a bold check mark on the white eye. The
    // elbow sits low and the two arms are round at the ends.
    const float k = fminf(pupilR, pupilRY) * 1.08f;
    const float w = fmaxf(2.2f, k * 0.24f);
    strokeSegment(ix - k * 0.52f, iy - k * 0.02f, ix - k * 0.16f,
                  iy + k * 0.36f, w, 0);
    strokeSegment(ix - k * 0.16f, iy + k * 0.36f, ix + k * 0.54f,
                  iy - k * 0.40f, w, 0);
  } else if (questionPupil) {
    // Waiting state: the pupil becomes a question mark. The hook is a real
    // arc, so it stays round at this size, then a short tail and a dot.
    const float k = fminf(pupilR, pupilRY) * 1.16f;
    const float w = fmaxf(2.0f, k * 0.20f);
    const float arcX = ix;
    const float arcY = iy - k * 0.28f;
    const float arcRX = k * 0.42f;
    const float arcRY = k * 0.36f;
    constexpr int kArcSteps = 12;
    constexpr float kArcFrom = -3.02f;  // left, a little above the middle
    constexpr float kArcTo = -0.26f;    // right, a little above the middle
    float px = arcX + arcRX * cosf(kArcFrom);
    float py = arcY + arcRY * sinf(kArcFrom);
    for (int i = 1; i <= kArcSteps; ++i) {
      const float a = kArcFrom + (kArcTo - kArcFrom) * (float)i / (float)kArcSteps;
      const float nx = arcX + arcRX * cosf(a);
      const float ny = arcY + arcRY * sinf(a);
      strokeSegment(px, py, nx, ny, w, 0);
      px = nx;
      py = ny;
    }
    // The tail curls in from the end of the hook, then stops well above the
    // dot. At this small size a short gap is not enough: the dot would merge
    // with the stem and the mark would read as a hook.
    strokeSegment(px, py, ix + k * 0.18f, iy + k * 0.01f, w, 0);
    strokeSegment(ix + k * 0.18f, iy + k * 0.01f, ix + k * 0.06f,
                  iy + k * 0.12f, w, 0);
    strokeSegment(ix + k * 0.06f, iy + k * 0.12f, ix + k * 0.04f,
                  iy + k * 0.22f, w, 0);
    fillDisc(ix + k * 0.04f, iy + k * 0.58f, w * 0.66f, w * 0.66f, 0);
  } else {
    fillDisc(ix, iy, pupilR * 0.97f, pupilRY, 0);

    // 3. Two catchlights. This is the Buffy signature: a big light at the
    //    upper left with a clear black rim, and a small dot below right.
    fillDisc(ix - pupilR * 0.42f, iy - pupilRY * 0.44f, pupilR * 0.32f,
             pupilR * 0.32f, ink);
    fillDisc(ix + pupilR * 0.44f, iy + pupilRY * 0.38f, pupilR * 0.15f,
             pupilR * 0.15f, ink);
  }

  // 4. Lids. They cut the eye, so they also cut the pupil.
  const float blink = engine.blink();
  const float closeRows = blink * ry * 1.65f;
  const float lid = (float)lidRows + closeRows;
  const float bot = (float)botRows + closeRows * 0.95f;

  for (int x = (int)floorf(cx - rx); x <= (int)ceilf(cx + rx); ++x) {
    const float u = ((float)x + 0.5f - cx) / rx;
    if (fabsf(u) >= 0.999f) continue;
    const float hh = eyeHalfHeight(u, ry, n);
    const float top = cy - hh;
    const float bottom = cy + hh;
    const float inward = left ? u : -u;

    // A lifted or heavy lid line, shaped like a brow without a separate brow.
    float bowLift = 0.0f;
    if (style == LID_ARCH) {
      bowLift = (float)bow * (1.0f - u * u);
    } else if (style == LID_KINK) {
      bowLift = (float)bow * clampf(0.55f - 0.55f * inward, 0.0f, 1.0f);
    }
    const float topEdge = (cy - ry) + lid + (float)slant * inward - bowLift;
    if (topEdge > top) {
      vSpan(x, top, fminf(topEdge, cy + ry + 2.0f), 0);
    }

    const float botEdge = (cy + ry) - bot;
    if (botEdge < bottom) {
      vSpan(x, fmaxf(botEdge, cy - ry - 2.0f), bottom, 0);
    }
  }

  // 5. Closed lid line during a blink.
  if (blink > 0.72f) {
    const float a = clampf((blink - 0.72f) / 0.28f, 0.0f, 1.0f);
    const int segs = 6;
    float px = cx - rx * 0.66f;
    float py = cy;
    for (int i = 1; i <= segs; ++i) {
      const float t = (float)i / (float)segs;
      const float nx = cx - rx * 0.66f + rx * 1.32f * t;
      const float ny = cy + sinf(t * PI_F) * 2.0f;
      strokeSegment(px, py, nx, ny, 2.2f, ink, a);
      px = nx;
      py = ny;
    }
  }
}

uint32_t hash32(uint32_t h) {
  h ^= h >> 16;
  h *= 0x7feb352du;
  h ^= h >> 15;
  h *= 0x846ca68bu;
  h ^= h >> 16;
  return h;
}

// Matrix-style code rain for the thinking state. Small 3 x 5 glyphs fall in
// columns with a trail of single dots above each one. The eyes are drawn
// after this, so the face sits in front of the falling code.
constexpr uint8_t kCodeGlyphs[8][5] = {
    {0b111, 0b101, 0b101, 0b101, 0b111},  // 0
    {0b010, 0b110, 0b010, 0b010, 0b111},  // 1
    {0b111, 0b001, 0b011, 0b100, 0b111},  // 7
    {0b000, 0b010, 0b111, 0b010, 0b000},  // +
    {0b101, 0b011, 0b010, 0b011, 0b101},  // crossed lines
    {0b000, 0b010, 0b000, 0b010, 0b000},  // :
    {0b111, 0b100, 0b110, 0b100, 0b111},  // E
    {0b101, 0b101, 0b111, 0b101, 0b101},  // H
};

void drawCodeGlyph(int x, int y, uint8_t glyph) {
  const uint8_t *rows = kCodeGlyphs[glyph & 7u];
  for (int ry = 0; ry < 5; ++ry) {
    for (int rx = 0; rx < 3; ++rx) {
      if (rows[ry] & (0b100 >> rx)) blendPx(x + rx, y + ry, 255, 1.0f);
    }
  }
}

void drawCodeRain(float seconds) {
  constexpr int kColumns = 20;
  constexpr int kPitch = 6;
  for (int col = 0; col < kColumns; ++col) {
    const int x = 4 + col * kPitch;
    const uint32_t seed =
        hash32(0x9E3779B9u + (uint32_t)col * 0x85EBCA6Bu);
    const float speed = 8.0f + (float)((seed >> 8) & 15u);        // 8..23 px/s
    const float length = 14.0f + (float)((seed >> 12) & 15u) * 1.3f;
    const float span = (float)H + length + 6.0f;
    const float head =
        fmodf(seconds * speed + (float)(seed & 63u), span) - length;

    // The trail of dots above the head.
    for (float y = head - 3.0f; y > head - length; y -= 2.5f) {
      const int yy = (int)floorf(y);
      if (yy >= 0 && yy < H) blendPx(x + 1, yy, 255, 1.0f);
    }

    // The head is a full glyph; it changes about three times a second.
    const int hy = (int)floorf(head);
    if (hy > -5 && hy < H) {
      const uint8_t glyph =
          (uint8_t)(hash32(seed ^ (uint32_t)(seconds * 3.0f)) & 7u);
      drawCodeGlyph(x, hy, glyph);
    }
  }
}

}  // namespace

void renderFrame(const Engine &engine, uint8_t *frame) {
  memset(frame, 0, (size_t)W * H / 8u);
  clearShade();

  const Settings &s = engine.settings();
  const ExpParams &p = engine.params();
  const Palette &pal = s.palette;
  const AgentState state = engine.agentState();

  const float zoom = engine.zoom();
  float rx = EYE_RX * s.shapes.eyeScale * zoom;
  float ry = EYE_RY * s.shapes.eyeScale * zoom;
  const float sq = engine.squash();
  rx *= (1.0f + sq * 0.5f);
  ry *= (1.0f - sq);
  if (rx < 4.0f) rx = 4.0f;
  if (ry < 4.0f) ry = 4.0f;

  // Each expression can make both eyes bigger or smaller, taller or wider,
  // and one eye can be bigger than the other.
  const float sizeK = 0.94f + 0.03f * (float)p.eyeSize;
  const float aspectX =
      (p.eyeAspect == 0) ? 0.97f : ((p.eyeAspect == 2) ? 1.03f : 1.0f);
  const float aspectY =
      (p.eyeAspect == 0) ? 1.03f : ((p.eyeAspect == 2) ? 0.97f : 1.0f);
  const float asym = (float)p.eyeAsym * 0.025f;
  const float rxL = fmaxf(4.0f, rx * sizeK * aspectX * (1.0f + asym));
  const float ryL = fmaxf(4.0f, ry * sizeK * aspectY * (1.0f + asym * 0.5f));
  const float rxR = fmaxf(4.0f, rx * sizeK * aspectX * (1.0f - asym));
  const float ryR = fmaxf(4.0f, ry * sizeK * aspectY * (1.0f - asym * 0.5f));

  // Keep the eyes apart and fully on screen at every allowed size.
  float gap = s.shapes.eyeGap;
  if (gap < rxL + rxR + 10.0f) gap = rxL + rxR + 10.0f;
  if (gap > 68.0f) gap = 68.0f;

  const float maxRy = fmaxf(ryL, ryR);
  // The shake moves the eye pair itself, not the finished picture. A buffer
  // shift smears the edge and clamps the eyes at the screen border; a real
  // move stays smooth at every size.
  float cy = s.shapes.eyeY + engine.bobY() + engine.eyeMoveY() +
             (float)engine.shakeY();
  if (cy < maxRy + 1.5f) cy = maxRy + 1.5f;
  if (cy > (float)H - maxRy - 1.5f) cy = (float)H - maxRy - 1.5f;
  const float baseL = 64.0f - gap * 0.5f;
  const float baseR = 64.0f + gap * 0.5f;
  const float minShift = 1.5f - (baseL - rxL);
  const float maxShift = (float)W - 1.5f - (baseR + rxR);
  float shiftX = clampf(engine.eyeMoveX(), minShift, maxShift) +
                 (float)engine.shakeX();
  shiftX = clampf(shiftX, minShift, maxShift);
  const float lx = baseL + shiftX;
  const float rxp = baseR + shiftX;
  const float n = s.shapes.roundness;

  const float pupilScale = s.shapes.pupilScale * engine.pupilScale();
  const bool checks = engine.checkPupils();
  const bool question = engine.questionPupil();

  // Thinking: code rain behind the eyes. It is drawn before the eyes, so the
  // face sits in front of the falling glyphs.
  if (state == AGENT_THINKING) {
    drawCodeRain(engine.expressionAge());
  }

  drawEye(engine, true, lx, cy, rxL, ryL, n, p.lidL, p.botL, p.slantL, p.bowL,
          p.styleL, p.pupil, engine.gazeLX(), engine.gazeLY(), pupilScale,
          checks, question);
  drawEye(engine, false, rxp, cy, rxR, ryR, n, p.lidR, p.botR, p.slantR,
          p.bowR, p.styleR, p.pupil, engine.gazeRX(), engine.gazeRY(),
          pupilScale, checks, question);

  if (engine.flash() > 0.004f) {
    // The solid palette has a hard threshold, so the flash must reach the
    // threshold to show on the black background.
    const int add = (int)lroundf(engine.flash() * 255.0f);
    for (int i = 0; i < W * H; ++i) {
      const int v = (int)g_shade[i] + add;
      g_shade[i] = (uint8_t)(v > 255 ? 255 : v);
    }
  }

  // One bit per pixel. The solid palette uses a hard edge; the soft palette
  // uses an 8 x 8 ordered dither.
  static const uint8_t BAYER8[64] = {
      0,  32, 8,  40, 2,  34, 10, 42, 48, 16, 56, 24, 50, 18, 58, 26,
      12, 44, 4,  36, 14, 46, 6,  38, 60, 28, 52, 20, 62, 30, 54, 22,
      3,  35, 11, 43, 1,  33, 9,  41, 51, 19, 59, 27, 49, 17, 57, 25,
      15, 47, 7,  39, 13, 45, 5,  37, 63, 31, 55, 23, 61, 29, 53, 21};
  const float glitch = engine.glitch();
  const uint32_t ageStep =
      (uint32_t)(engine.expressionAge() * 18.0f) * 19349663u;

  const bool outline = pal.ink == INK_OUTLINE;
  const bool dither = pal.ink == INK_MIST;

  for (int y = 0; y < H; ++y) {
    int rowShift = 0;
    bool rowInvert = false;
    if (glitch > 0.02f) {
      const uint32_t h =
          hash32((uint32_t)y * 73856093u ^ engine.noiseSeed() ^ ageStep);
      if ((h & 0xFFu) < (uint32_t)(80.0f * glitch)) {
        rowShift = (int)((h >> 9) % 7u) - 3;
      }
      rowInvert = ((h >> 20) & 0xFFu) < (uint32_t)(40.0f * glitch);
    }

    for (int x = 0; x < W; ++x) {
      int sx = x + rowShift;
      if (sx < 0) sx = 0;
      if (sx >= W) sx = W - 1;

      const uint8_t sval = g_shade[y * W + sx];
      bool bit;
      if (outline) {
        const uint8_t s2 = g_shade[y * W + (sx + 1 < W ? sx + 1 : sx)];
        const uint8_t s3 = g_shade[(y + 1 < H ? y + 1 : y) * W + sx];
        int e1 = (int)sval - (int)s2;
        int e2 = (int)sval - (int)s3;
        if (e1 < 0) e1 = -e1;
        if (e2 < 0) e2 = -e2;
        bit = (e1 + e2) > 64;
        if (rowInvert) bit = !bit;
      } else if (dither) {
        int v = sval;
        if (rowInvert) v = 255 - v;
        const int threshold = (int)BAYER8[(y & 7) * 8 + (x & 7)] << 2;
        bit = v > threshold;
      } else {
        bit = sval > 127;
        if (rowInvert) bit = !bit;
      }

      if (pal.scanlines && (y & 3) == 3) bit = false;
      if (pal.invert) bit = !bit;
      if (bit) frame[(y << 4) + (x >> 3)] |= (uint8_t)(1u << (x & 7));
    }
  }
}

}  // namespace buffy
