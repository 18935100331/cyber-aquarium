#pragma once
// 极简二维向量 —— 纯 C++，无第三方依赖
#include <cmath>

struct Vec2 {
  float x = 0.0f;
  float y = 0.0f;

  Vec2() = default;
  Vec2(float x_, float y_) : x(x_), y(y_) {}

  Vec2 operator+(const Vec2& o) const { return Vec2(x + o.x, y + o.y); }
  Vec2 operator-(const Vec2& o) const { return Vec2(x - o.x, y - o.y); }
  Vec2 operator*(float s) const { return Vec2(x * s, y * s); }
  Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
  Vec2& operator-=(const Vec2& o) { x -= o.x; y -= o.y; return *this; }
  Vec2& operator*=(float s) { x *= s; y *= s; return *this; }
};

inline float dot(const Vec2& a, const Vec2& b) { return a.x * b.x + a.y * b.y; }
inline float lenSq(const Vec2& v) { return dot(v, v); }
inline float lengthOf(const Vec2& v) { return std::sqrt(lenSq(v)); }

inline Vec2 normalized(const Vec2& v) {
  const float l2 = lenSq(v);
  if (l2 < 1e-12f) return Vec2(0.0f, 0.0f);
  const float inv = 1.0f / std::sqrt(l2);
  return Vec2(v.x * inv, v.y * inv);
}

// 把向量长度限制在 [minLen, maxLen]
inline Vec2 clampLength(const Vec2& v, float minLen, float maxLen) {
  const float l = lengthOf(v);
  if (l < 1e-6f) return v;
  if (l > maxLen) return v * (maxLen / l);
  if (l < minLen) return v * (minLen / l);
  return v;
}

inline float clampf(float v, float lo, float hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
