#include "lcd_ui.h"

#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <string.h>

namespace {

constexpr int W = UI_W, H = UI_H;
constexpr float CX = 32, CY = 40;  // centre of the round emblem on the left
constexpr float RING_R = 30;       // the 16 dots that mirror the LED ring
constexpr int COL_X = 67;          // left edge of the text column
constexpr int COL_W = W - COL_X - 2;  // its width (91 px: fits "GRABBED" in 9 pt bold)

const RGBf METAL = {0.80f, 0.84f, 0.90f};
const RGBf GREY = {0.55f, 0.58f, 0.64f};
const RGBf INK = {0.02f, 0.02f, 0.03f};

GFXcanvas16* cv;
uint16_t* px;

// ---- pixels ----------------------------------------------------------------

const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

uint16_t pack(RGBf c, float dither = 0.5f) {
  float r = clamp01(c.r), g = clamp01(c.g), b = clamp01(c.b);
  if (LCD_SWAP_RED_BLUE) {
    float s = r;
    r = b;
    b = s;
  }
  uint16_t R = (uint16_t)fminf(r * 31 + dither, 31), G = (uint16_t)fminf(g * 63 + dither, 63),
           B = (uint16_t)fminf(b * 31 + dither, 31);
  return (R << 11) | (G << 5) | B;
}

RGBf unpack(uint16_t v) {
  RGBf c = {((v >> 11) & 31) / 31.0f, ((v >> 5) & 63) / 63.0f, (v & 31) / 31.0f};
  if (LCD_SWAP_RED_BLUE) {
    float s = c.r;
    c.r = c.b;
    c.b = s;
  }
  return c;
}

// Mix colour c into pixel (x, y) by a.
void blend(int x, int y, RGBf c, float a) {
  if (x < 0 || y < 0 || x >= W || y >= H || a <= 0.004f) return;
  uint16_t& p = px[y * W + x];
  p = pack(mix(unpack(p), c, clamp01(a)));
}

// Add light c * a to pixel (x, y).
void glowPx(int x, int y, RGBf c, float a) {
  if (x < 0 || y < 0 || x >= W || y >= H || a <= 0.004f) return;
  uint16_t& p = px[y * W + x];
  p = pack(add(unpack(p), scale(c, a)));
}

// ---- antialiased shapes ------------------------------------------------------

void disc(float cx, float cy, float r, RGBf c, float a = 1) {
  for (int y = (int)floorf(cy - r - 1); y <= (int)ceilf(cy + r + 1); y++)
    for (int x = (int)floorf(cx - r - 1); x <= (int)ceilf(cx + r + 1); x++) {
      float d = hypotf(x - cx, y - cy);
      blend(x, y, c, a * clamp01(r + 0.5f - d));
    }
}

// Soft additive halo of radius r.
void halo(float cx, float cy, float r, RGBf c, float a) {
  for (int y = (int)floorf(cy - r); y <= (int)ceilf(cy + r); y++)
    for (int x = (int)floorf(cx - r); x <= (int)ceilf(cx + r); x++) {
      float k = clamp01(1.0f - hypotf(x - cx, y - cy) / r);
      glowPx(x, y, c, a * k * k);
    }
}

float segDist(float x, float y, float ax, float ay, float bx, float by) {
  float vx = bx - ax, vy = by - ay, wx = x - ax, wy = y - ay;
  float t = clamp01((wx * vx + wy * vy) / (vx * vx + vy * vy + 1e-6f));
  return hypotf(wx - vx * t, wy - vy * t);
}

// A thick line with round ends.
void capsule(float ax, float ay, float bx, float by, float r, RGBf c, float a = 1) {
  int x0 = (int)floorf(fminf(ax, bx) - r - 1), x1 = (int)ceilf(fmaxf(ax, bx) + r + 1);
  int y0 = (int)floorf(fminf(ay, by) - r - 1), y1 = (int)ceilf(fmaxf(ay, by) + r + 1);
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) blend(x, y, c, a * clamp01(r + 0.5f - segDist(x, y, ax, ay, bx, by)));
}

// Arc of a circle, clockwise from 12 o'clock through `sweep` radians.
void arc(float cx, float cy, float r, float width, float sweep, RGBf c, float a = 1) {
  float R = r + width;
  for (int y = (int)floorf(cy - R); y <= (int)ceilf(cy + R); y++)
    for (int x = (int)floorf(cx - R); x <= (int)ceilf(cx + R); x++) {
      float dx = x - cx, dy = y - cy;
      float cover = clamp01(width * 0.5f + 0.5f - fabsf(hypotf(dx, dy) - r));
      if (cover <= 0) continue;
      float ang = atan2f(dx, -dy);
      if (ang < 0) ang += TAU_F;
      if (ang <= sweep) blend(x, y, c, a * cover);
    }
}

// Filled triangle, antialiased.
void triangle(float ax, float ay, float bx, float by, float qx, float qy, RGBf c, float a = 1) {
  float area = (bx - ax) * (qy - ay) - (by - ay) * (qx - ax);
  float s = area < 0 ? -1.0f : 1.0f;
  auto edge = [&](float x, float y, float x0, float y0, float x1, float y1) {
    float ex = x1 - x0, ey = y1 - y0;
    return s * (ex * (y - y0) - ey * (x - x0)) / hypotf(ex, ey);
  };
  for (int y = (int)floorf(fminf(ay, fminf(by, qy))) - 1; y <= (int)ceilf(fmaxf(ay, fmaxf(by, qy))) + 1; y++)
    for (int x = (int)floorf(fminf(ax, fminf(bx, qx))) - 1; x <= (int)ceilf(fmaxf(ax, fmaxf(bx, qx))) + 1; x++) {
      float d = fminf(edge(x, y, ax, ay, bx, by), fminf(edge(x, y, bx, by, qx, qy), edge(x, y, qx, qy, ax, ay)));
      blend(x, y, c, a * clamp01(d + 0.5f));
    }
}

// ---- scene pieces ------------------------------------------------------------

RGBf bgTop(RGBf accent) { return add(rgb(0.025f, 0.03f, 0.045f), scale(accent, 0.09f)); }
const RGBf BG_BOTTOM = {0.006f, 0.006f, 0.012f};

// Gradient, a glow behind the emblem, and a slow diagonal sheen.
void background(RGBf accent, float glow, float t) {
  RGBf top = bgTop(accent);
  float sheen = wrap01(t / 5.0f) * 360.0f - 80.0f;
  for (int y = 0; y < H; y++) {
    RGBf row = mix(top, BG_BOTTOM, smoothstep01(y / (H - 1.0f)));
    for (int x = 0; x < W; x++) {
      float dx = x - CX, dy = y - CY;
      float g = glow / (1.0f + (dx * dx + dy * dy) / 420.0f);
      float s = sheen - (x + 0.6f * y);
      float sh = 0.03f / (1.0f + s * s / 60.0f);
      RGBf c = add(add(row, scale(accent, g)), rgb(sh, sh, sh));
      px[y * W + x] = pack(c, (BAYER[y & 3][x & 3] + 0.5f) / 16.0f);
    }
  }
}

// The 16 dots round the emblem show the LED ring's colours.
// progress: 0..1 of the track lit clockwise, under the dots.
void ringDots(const RGBf ring[LED_COUNT], RGBf accent, float progress = 0) {
  arc(CX, CY, RING_R, 1.0f, TAU_F, scale(accent, 0.25f), 0.6f);
  if (progress > 0) arc(CX, CY, RING_R, 1.8f, TAU_F * progress, accent, 0.9f);
  for (int i = 0; i < LED_COUNT; i++) {
    float ang = TAU_F * i / LED_COUNT;
    float x = CX + RING_R * sinf(ang), y = CY - RING_R * cosf(ang);
    RGBf c = maxc(ring[i], scale(accent, 0.12f));
    float lum = fminf(1.0f, fmaxf(c.r, fmaxf(c.g, c.b)));
    halo(x, y, 5.0f, c, 0.55f * lum);
    disc(x, y, 2.0f, mix(c, palette::WHITE, 0.25f * lum * lum));
  }
}

// Side view of the gripper: wrist, palm, two fingers in front, one behind.
// q: 0 open, 1 closed. ball: 0..1 visibility of the gripped object.
void gripper(float q, RGBf accent, float dim, float ball) {
  RGBf metal = scale(mix(METAL, accent, 0.18f), dim);
  RGBf edge = scale(metal, 0.45f);
  RGBf joint = scale(accent, dim);

  disc(CX, CY, 27, INK, 0.35f);  // dark plate behind the icon
  capsule(CX, CY - 22, CX, CY - 17, 3.2f, edge);
  capsule(CX - 13, CY - 15, CX + 13, CY - 15, 3.4f, edge);
  capsule(CX - 13, CY - 15.5f, CX + 13, CY - 15.5f, 2.6f, metal);

  // Middle finger, behind the object: foreshortened as it swings in.
  float mlen = lerpf(22, 15, q);
  capsule(CX, CY - 13, CX, CY - 13 + mlen, 2.3f, scale(metal, 0.45f));

  if (ball > 0) {
    float bx = CX, by = CY + 6, br = 8 * smoothstep01(ball);
    RGBf bc = mix(accent, palette::WHITE, 0.2f);
    disc(bx, by, br, scale(bc, 0.45f * dim), ball);
    disc(bx - 1.8f, by - 1.8f, br * 0.68f, scale(bc, 0.75f * dim), 0.8f * ball);
    disc(bx - 3.2f, by - 3.2f, br * 0.2f, palette::WHITE, 0.75f * ball * dim);
  }

  float a = lerpf(-20, 8, q) * PI_F / 180;   // proximal: from vertical, + = inward
  float b = lerpf(-12, 17, q) * PI_F / 180;  // distal
  for (int s = -1; s <= 1; s += 2) {          // s = -1: left finger, +1: right
    float hx = CX + 12 * s, hy = CY - 13;
    float jx = hx - s * 15 * sinf(a), jy = hy + 15 * cosf(a);
    float tx = jx - s * 12 * sinf(b), ty = jy + 12 * cosf(b);
    capsule(hx, hy, jx, jy, 3.3f, edge);
    capsule(jx, jy, tx, ty, 2.9f, edge);
    capsule(hx, hy, jx, jy, 2.5f, metal);
    capsule(jx, jy, tx, ty, 2.1f, metal);
    disc(hx, hy, 2.0f, joint);
    disc(jx, jy, 1.5f, joint);
    disc(tx, ty, 1.9f, scale(joint, 0.8f));  // fingertip pad
  }
}

void warningSign(float t) {
  float k = 1.0f + 0.06f * sinf(t * TAU_F * 2);
  float ax = CX, ay = CY - 19 * k, bx = CX - 19 * k, by = CY + 14 * k, qx = CX + 19 * k, qy = by;
  disc(CX, CY, 27, INK, 0.45f);
  halo(CX, CY, 30, palette::FAULT, 0.25f + 0.2f * breathe(t, 0.5f));
  triangle(ax, ay, bx, by, qx, qy, scale(palette::FAULT, 0.35f));
  capsule(ax, ay, bx, by, 2.2f, palette::FAULT);
  capsule(bx, by, qx, qy, 2.2f, palette::FAULT);
  capsule(qx, qy, ax, ay, 2.2f, palette::FAULT);
  capsule(CX, CY - 7 * k, CX, CY + 3 * k, 2.0f, palette::WHITE);
  disc(CX, CY + 8.5f * k, 2.0f, palette::WHITE);
}

// Burst of sparks when the grip lands, then a slow twinkle.
void sparkle(float t) {
  const float bx = CX, by = CY + 6;
  if (t < 0.8f) {
    for (int k = 0; k < 12; k++) {
      float ang = TAU_F * (k + 0.4f * hash01(k, 7)) / 12;
      float v = 35 + 25 * hash01(k, 3);
      float d = 6 + v * t * (1 - 0.45f * t);
      float a = 1 - t / 0.8f;
      float x = bx + d * sinf(ang), y = by - d * cosf(ang);
      halo(x, y, 4, palette::GRABBED, 0.6f * a);
      disc(x, y, 1.1f, mix(palette::GRABBED, palette::WHITE, 0.6f), a);
    }
  }
  const float sx[3] = {CX - 17, CX + 18, CX + 11}, sy[3] = {CY + 17, CY + 12, CY + 22};
  for (int k = 0; k < 3; k++) {
    float a = powf(breathe(t + k * 0.47f, 1.4f), 3) * clamp01(t - 0.3f);
    capsule(sx[k] - 2.5f, sy[k], sx[k] + 2.5f, sy[k], 0.45f, palette::WHITE, a);
    capsule(sx[k], sy[k] - 2.5f, sx[k], sy[k] + 2.5f, 0.45f, palette::WHITE, a);
    halo(sx[k], sy[k], 3.5f, palette::GRABBED, 0.5f * a);
  }
}

// ---- text column ---------------------------------------------------------------

void text(const char* s, int x, int y, RGBf c) {
  cv->setTextColor(pack(c));
  cv->setCursor(x, y);
  cv->print(s);
}

// Big title: the largest font that fits, sliding in from the right.
void title(const char* s, float t, RGBf c, RGBf bg) {
  static const GFXfont* const FONTS[] = {&FreeSansBold12pt7b, &FreeSansBold9pt7b};
  int16_t x1, y1;
  uint16_t w, h;
  const GFXfont* font = nullptr;
  for (const GFXfont* f : FONTS) {
    cv->setFont(f);
    cv->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
    if (w <= COL_W) {
      font = f;
      break;
    }
  }
  if (!font) cv->setFont(&FreeSansBold9pt7b);  // clipped, but every title fits
  float in = easeOutCubic(t / 0.35f);
  int x = COL_X - x1 + (int)((1 - in) * 26);
  int y = 27 - (int)h - y1 + 1;  // bottom of the letters on y = 27
  text(s, x, y, mix(bg, c, in));
  cv->setFont(nullptr);
  cv->setTextSize(1);
}

void subtitle(const char* s, RGBf c) { text(s, COL_X + 1, 33, c); }

// Progress bar with a travelling shine.
void progressBar(float p, RGBf from, RGBf to, float t) {
  const float y = 47, x0 = COL_X + 3, x1 = COL_X + COL_W - 3;
  capsule(x0, y, x1, y, 2.6f, scale(to, 0.16f));
  if (p <= 0) return;
  float xe = lerpf(x0, x1, clamp01(p));
  float shine = x0 + wrap01(t / 1.1f) * (x1 - x0 + 30) - 15;
  for (float x = x0; x <= xe; x += 1.0f) {
    float k = (x - x0) / (x1 - x0);
    float s = 0.6f / (1.0f + (x - shine) * (x - shine) / 18.0f);
    RGBf c = mix(mix(from, to, k), palette::WHITE, s);
    capsule(x, y, x, y, 2.6f, c);
  }
  halo(xe, y, 6, to, 0.5f);
}

// Pill-shaped label. solid: filled with colour c and dark text; otherwise
// a dim fill with text in c.
int chip(int x, const char* label, RGBf c, bool solid) {
  int w = (int)strlen(label) * 6 + 7;
  const float y = 70, r = 5.0f;
  capsule(x + r, y, x + w - r, y, r, solid ? c : scale(c, 0.16f));
  text(label, x + 4, (int)y - 3, solid ? INK : c);
  return x + w + 3;
}

void hazardStripes(float t) {
  int off = (int)(t * 30);
  for (int y = 0; y < H; y++) {
    if (y > 2 && y < H - 3) continue;
    for (int x = 0; x < W; x++)
      if (((x + y + off) / 5) % 2 == 0) px[y * W + x] = pack(scale(palette::FAULT, 0.85f));
      else px[y * W + x] = pack(INK);
  }
}

// New screens are revealed by a bright line sweeping left to right.
void reveal(float t, RGBf accent) {
  const float DUR = 0.3f;
  if (t >= DUR) return;
  float rx = easeOutCubic(t / DUR) * (W + 10) - 5;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      if (x > rx) px[y * W + x] = pack(scale(unpack(px[y * W + x]), 0.1f));
      float d = fabsf(x - rx);
      if (d < 3) glowPx(x, y, accent, 0.9f * (1 - d / 3));
    }
}

}  // namespace

void uiRender(GFXcanvas16& canvas, const UiModel& m, uint32_t nowMs, const RGBf ring[LED_COUNT]) {
  cv = &canvas;
  px = canvas.getBuffer();
  canvas.setFont(nullptr);
  canvas.setTextSize(1);
  canvas.setTextWrap(false);

  float t = (nowMs - m.modeSinceMs) / 1000.0f;
  RGBf acc = modeAccent(m);
  RGBf bg = mix(bgTop(acc), BG_BOTTOM, 0.3f);
  char line[24];

  switch (m.mode) {
    case Mode::Boot: {
      acc = hsv(t * 0.3f, 0.55f, 1.0f);
      background(acc, 0.10f + 0.08f * breathe(t, 1.2f), t);
      ringDots(ring, acc);
      gripper(breathe(t, 1.2f), acc, 1.0f, 0);
      // "GRIPPER" types in, letter by letter.
      const char* word = "GRIPPER";
      int n = (int)fminf(7, t / 0.11f);
      strncpy(line, word, n);
      line[n] = 0;
      title(line, 1.0f, mix(palette::WHITE, acc, 0.2f), bg);
      if (t > 0.9f) subtitle("wrist board", scale(GREY, smoothstep01((t - 0.9f) / 0.4f)));
      progressBar(clamp01(t / (BOOT_MS / 1000.0f - 0.2f)), palette::GRIP_A, acc, t);
      break;
    }
    case Mode::Off: {
      background(acc, 0.05f + 0.05f * breathe(t, 4.0f), t);
      ringDots(ring, acc);
      gripper(0, scale(acc, 0.6f), 0.55f, 0);
      title("OFF", t, mix(palette::WHITE, acc, 0.35f), bg);
      subtitle("press button", scale(GREY, 0.45f + 0.55f * breathe(t, 2.4f)));
      break;
    }
    case Mode::Ready: {
      background(acc, 0.10f + 0.06f * breathe(t, 3.0f), t);
      ringDots(ring, acc);
      gripper(0.05f * sinf(t * TAU_F / 3.0f) + 0.03f, acc, 1.0f, 0);
      title("READY", t, mix(palette::WHITE, acc, 0.25f), bg);
      subtitle("hold to grip", GREY);
      break;
    }
    case Mode::Gripping: {
      float p = m.gripProgress;
      background(acc, 0.12f + 0.10f * p, t);
      ringDots(ring, acc, p);
      gripper(easeInOutSine(p), acc, 1.0f, smoothstep01(t / 0.5f));
      title("GRIPPING", t, mix(palette::WHITE, acc, 0.25f), bg);
      snprintf(line, sizeof line, "closing %3d%%", (int)(p * 100 + 0.5f));
      subtitle(line, GREY);
      progressBar(p, palette::GRIP_A, acc, t);
      break;
    }
    case Mode::Opening: {
      float p = m.gripProgress;
      background(acc, 0.12f + 0.10f * p, t);
      ringDots(ring, acc, p);
      gripper(easeInOutSine(p), acc, 1.0f, 1.0f - smoothstep01(t / 0.8f));  // the object drops away
      title("OPENING", t, mix(palette::WHITE, acc, 0.25f), bg);
      snprintf(line, sizeof line, "opening %3d%%", (int)((1 - p) * 100 + 0.5f));
      subtitle(line, GREY);
      progressBar(p, palette::GRIP_A, acc, t);
      break;
    }
    case Mode::Grabbed: {
      float squeeze = 0.07f * expf(-t * 6) * sinf(t * 28);
      background(acc, 0.16f + 0.25f * expf(-t * 4) + 0.04f * breathe(t, 2.0f), t);
      ringDots(ring, acc);
      gripper(1.0f + squeeze, acc, 1.0f, 1.0f);
      sparkle(t);
      title("GRABBED", t, mix(palette::WHITE, acc, 0.3f), bg);
      if (m.servoPowered) snprintf(line, sizeof line, "holding %.2fA", fabsf(m.currentA));
      else snprintf(line, sizeof line, "worm holding");
      subtitle(line, GREY);
      progressBar(1.0f, palette::GRIP_B, acc, t);
      break;
    }
    case Mode::Fault: {
      background(acc, 0.12f + 0.12f * breathe(t, 0.5f), t);
      ringDots(ring, acc);
      warningSign(t);
      bool flash = fmodf(t, 0.5f) < 0.25f;
      title("FAULT", t, flash ? palette::WHITE : acc, bg);
      subtitle(m.faultReason, GREY);
      hazardStripes(t);
      break;
    }
  }

  // Status chips: servo power, Wi-Fi (solid while a device is connected), demo.
  int x = COL_X;
  x = chip(x, "PWR", m.servoPowered ? palette::READY : GREY, m.servoPowered);
  x = chip(x, "WIFI", palette::GRIP_A, m.wifiClient);
  if (m.demo) chip(x, "DEMO", palette::GRIP_B, true);

  if (m.mode != Mode::Boot) reveal(t, acc);
}
