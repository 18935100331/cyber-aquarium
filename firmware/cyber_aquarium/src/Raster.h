#pragma once
// RGB565 软件画布：鱼缸的全部画面都画在这块 240x240 的 framebuffer 上。
// 纯 C++，真机与 PC 模拟器共用同一份光栅化代码。
#include <cstdint>
#include "Vec2.h"

namespace color {

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3));
}

constexpr uint16_t BLACK = 0x0000;
constexpr uint16_t WHITE = 0xFFFF;

// 亮度缩放 f: 0..1
inline uint16_t scale(uint16_t c, float f) {
  if (f <= 0.0f) return 0;
  if (f > 1.0f) f = 1.0f;
  const uint32_t r = (uint32_t)(((c >> 11) & 0x1F) * f + 0.5f);
  const uint32_t g = (uint32_t)(((c >> 5) & 0x3F) * f + 0.5f);
  const uint32_t b = (uint32_t)(((c & 0x1F) * f) + 0.5f);
  return (uint16_t)((r << 11) | (g << 5) | b);
}

// 线性插值：t=0 -> a, t=1 -> b
inline uint16_t mix(uint16_t a, uint16_t b, float t) {
  if (t <= 0.0f) return a;
  if (t >= 1.0f) return b;
  const float ia = 1.0f - t;
  const uint32_t r = (uint32_t)(((a >> 11) & 0x1F) * ia + ((b >> 11) & 0x1F) * t + 0.5f);
  const uint32_t g = (uint32_t)(((a >> 5) & 0x3F) * ia + ((b >> 5) & 0x3F) * t + 0.5f);
  const uint32_t bl = (uint32_t)(((a & 0x1F) * ia) + ((b & 0x1F) * t) + 0.5f);
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

}  // namespace color

class Canvas {
 public:
  Canvas(uint16_t* fb, int w, int h, bool flipX = false, bool flipY = false)
      : fb_(fb), w_(w), h_(h), flipX_(flipX), flipY_(flipY) {}

  int width() const { return w_; }
  int height() const { return h_; }
  uint16_t* pixels() const { return fb_; }

  void clear(uint16_t c = 0);

  // 单个像素：不做边界检查的内部版本 + 带边界检查的混合版本
  void blendPixel(int x, int y, uint16_t c, uint8_t a);
  void pixel(int x, int y, uint16_t c) { blendPixel(x, y, c, 255); }

  void fillRect(int x, int y, int w, int h, uint16_t c, uint8_t a = 255);
  void fillCircle(float cx, float cy, float r, uint16_t c, uint8_t a = 255);
  void ring(float cx, float cy, float r, float thickness, uint16_t c, uint8_t a = 255);
  void fillEllipse(float cx, float cy, float rx, float ry, float rot, uint16_t c,
                   uint8_t a = 255);
  void fillTriangle(const Vec2& a, const Vec2& b, const Vec2& c, uint16_t col,
                    uint8_t alpha = 255);
  void segment(float x0, float y0, float x1, float y1, float thickness, uint16_t c,
               uint8_t a = 255);

 private:
  inline int mapX(int x) const { return flipX_ ? (w_ - 1 - x) : x; }
  inline int mapY(int y) const { return flipY_ ? (h_ - 1 - y) : y; }

  uint16_t* fb_;
  int w_;
  int h_;
  bool flipX_;
  bool flipY_;
};
