#include "ring_fx.h"

namespace {

constexpr float N = LED_COUNT;

// How far LED i is behind a moving head (in LEDs, 0..N), clockwise.
float behind(int i, float head) { return fmodf(head - i + 64.0f * N, N); }

// A comet: bright head with a fading tail. The LED just ahead of the head
// fades in, so the motion looks continuous between LEDs.
float comet(int i, float head, float tail) {
  float d = behind(i, head);
  if (d > N - 1.0f) return 1.0f - (N - d);
  float k = clamp01(1.0f - d / tail);
  return k * k;
}

// Soft spot centred on a position around the ring.
float spot(int i, float pos, float width) {
  float d = fmodf(i - pos + 64.5f * N, N) - 0.5f * N;
  return expf(-(d * d) / (2.0f * width * width));
}

void boot(float t, RGBf* out) {
  for (int i = 0; i < LED_COUNT; i++) {
    float on = smoothstep01((t - 0.06f * i) / 0.18f);           // fill clockwise
    float fade = 1.0f - smoothstep01((t - 1.9f) / 0.5f);         // fade out at the end
    float spin = comet(i, t * 1.6f * N, 6.0f);                   // white glint
    RGBf c = hsv(i / N + t * 0.35f, 0.85f, 0.75f);
    out[i] = scale(mix(c, palette::WHITE, 0.6f * spin), on * fade);
  }
}

void off(float t, RGBf* out) {
  float base = 0.08f + 0.10f * breathe(t, 4.0f);
  float head = t / 7.0f * N;  // slow ember drifting round
  for (int i = 0; i < LED_COUNT; i++)
    out[i] = scale(palette::OFF, base + 0.35f * spot(i, head, 1.3f));
}

void ready(float t, RGBf* out) {
  float base = 0.06f + 0.06f * breathe(t, 3.0f);
  float head = t / 2.2f * N;
  for (int i = 0; i < LED_COUNT; i++) {
    float v = fmaxf(comet(i, head, 7.0f), 0.3f * comet(i, head + N / 2, 4.0f));
    out[i] = scale(mix(palette::READY, palette::WHITE, 0.25f * v * v), base + 0.9f * v);
  }
}

// Closing (clockwise comets) or opening (anticlockwise). Either way the
// ring is filled clockwise as far as the gripper is closed.
void moving(const UiModel& m, float t, bool opening, RGBf* out) {
  float p = m.gripProgress;
  RGBf c = modeAccent(m);
  // Three comets, one per finger, faster the more closed it is.
  float revs = t * (0.55f + 0.9f * p);
  float head = revs * N;
  float fill = p * N;
  for (int i = 0; i < LED_COUNT; i++) {
    int j = opening ? (LED_COUNT - i) % LED_COUNT : i;  // mirrored: runs anticlockwise
    float v = 0;
    for (int k = 0; k < 3; k++) v = fmaxf(v, comet(j, head + k * N / 3, 3.5f));
    float f = 0.22f * clamp01(fill - i);
    out[i] = scale(mix(c, palette::WHITE, 0.3f * v * v), 0.04f + f + 0.85f * v);
  }
}

void grabbed(float t, RGBf* out) {
  float flash = expf(-t * 5.0f);  // white burst when the grip lands
  for (int i = 0; i < LED_COUNT; i++) {
    float wave = 0.5f + 0.5f * sinf(TAU_F * (t * 0.3f + 2.0f * i / N));
    RGBf c = scale(palette::GRABBED, 0.45f + 0.25f * wave);
    // Occasional sparkle on a random LED.
    float slot = t * 7.0f;
    float sp = hash01(i, (uint32_t)slot) > 0.93f ? 1.0f - wrap01(slot) : 0.0f;
    c = mix(c, palette::WHITE, 0.7f * sp * sp);
    out[i] = mix(c, palette::WHITE, flash);
  }
}

void fault(float t, RGBf* out) {
  float pulse = 0.12f + 0.25f * breathe(t, 0.5f);
  float head = t / 0.7f * N;
  for (int i = 0; i < LED_COUNT; i++) {
    float v = fmaxf(comet(i, head, 3.0f), comet(i, head + N / 2, 3.0f));
    out[i] = scale(palette::FAULT, pulse + 0.9f * v);
  }
}

}  // namespace

void ringRender(const UiModel& m, uint32_t nowMs, RGBf out[LED_COUNT]) {
  float t = (nowMs - m.modeSinceMs) / 1000.0f;  // time in this mode
  switch (m.mode) {
    case Mode::Boot: boot(t, out); break;
    case Mode::Off: off(t, out); break;
    case Mode::Ready: ready(t, out); break;
    case Mode::Gripping: moving(m, t, false, out); break;
    case Mode::Opening: moving(m, t, true, out); break;
    case Mode::Grabbed: grabbed(t, out); break;
    case Mode::Fault: fault(t, out); break;
  }
}
