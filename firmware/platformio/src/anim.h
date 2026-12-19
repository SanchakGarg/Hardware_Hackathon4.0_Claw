// Small colour and easing helpers shared by the screen and the LED ring.
#pragma once

#include <math.h>
#include <stdint.h>

constexpr float PI_F = 3.14159265f;
constexpr float TAU_F = 6.28318531f;

struct RGBf {
  float r, g, b;
};

inline float clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float wrap01(float x) { return x - floorf(x); }
inline float smoothstep01(float t) {
  t = clamp01(t);
  return t * t * (3.0f - 2.0f * t);
}
inline float easeOutCubic(float t) {
  float u = 1.0f - clamp01(t);
  return 1.0f - u * u * u;
}
inline float easeInOutSine(float t) { return 0.5f - 0.5f * cosf(clamp01(t) * PI_F); }
// 0..1..0 once per period.
inline float breathe(float t, float period) { return 0.5f - 0.5f * cosf(t / period * TAU_F); }

inline RGBf rgb(float r, float g, float b) { return {r, g, b}; }
inline RGBf mix(RGBf a, RGBf b, float t) {
  return {lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t)};
}
inline RGBf scale(RGBf c, float k) { return {c.r * k, c.g * k, c.b * k}; }
inline RGBf add(RGBf a, RGBf b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
inline RGBf maxc(RGBf a, RGBf b) {
  return {fmaxf(a.r, b.r), fmaxf(a.g, b.g), fmaxf(a.b, b.b)};
}
inline float luma(RGBf c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b; }

// h, s, v in 0..1.
inline RGBf hsv(float h, float s, float v) {
  h = wrap01(h) * 6.0f;
  int i = (int)h;
  float f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
  switch (i) {
    case 0: return {v, t, p};
    case 1: return {q, v, p};
    case 2: return {p, v, t};
    case 3: return {p, q, v};
    case 4: return {t, p, v};
    default: return {v, p, q};
  }
}

// Cheap repeatable noise in 0..1 from two integers.
inline float hash01(uint32_t a, uint32_t b) {
  uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
  h ^= h >> 15;
  h *= 0x2C1B3C6Du;
  h ^= h >> 12;
  return (h & 0xFFFF) / 65535.0f;
}

// State colours.
namespace palette {
const RGBf OFF = {1.00f, 0.20f, 0.24f};      // ember red
const RGBf READY = {0.16f, 0.96f, 0.58f};    // emerald
const RGBf GRIP_A = {0.10f, 0.78f, 1.00f};   // cyan, start of the grip
const RGBf GRIP_B = {0.70f, 0.45f, 1.00f};   // violet, end of the grip
const RGBf GRABBED = {1.00f, 0.76f, 0.18f};  // gold
const RGBf FAULT = {1.00f, 0.10f, 0.06f};    // alarm red
const RGBf WHITE = {1.0f, 1.0f, 1.0f};
}  // namespace palette
