#include "Raster.h"

#include <algorithm>
#include <cmath>

// ---------------------------------------------------------------- 基础

void Canvas::clear(uint16_t c) {
  const int n = w_ * h_;
  for (int i = 0; i < n; ++i) fb_[i] = c;
}

void Canvas::blendPixel(int x, int y, uint16_t c, uint8_t a) {
  if (a == 0 || (unsigned)x >= (unsigned)w_ || (unsigned)y >= (unsigned)h_) return;
  if (flipX_) x = w_ - 1 - x;
  if (flipY_) y = h_ - 1 - y;
  uint16_t& dst = fb_[y * w_ + x];
  if (a == 255) {
    dst = c;
    return;
  }
  const uint32_t ia = 255u - a;
  const uint32_t sr = (c >> 11) & 0x1F, sg = (c >> 5) & 0x3F, sb = c & 0x1F;
  const uint32_t dr = (dst >> 11) & 0x1F, dg = (dst >> 5) & 0x3F, db = dst & 0x1F;
  const uint32_t r = (sr * a + dr * ia + 127u) / 255u;
  const uint32_t g = (sg * a + dg * ia + 127u) / 255u;
  const uint32_t b = (sb * a + db * ia + 127u) / 255u;
  dst = (uint16_t)((r << 11) | (g << 5) | b);
}

void Canvas::fillRect(int x, int y, int w, int h, uint16_t c, uint8_t a) {
  const int x0 = std::max(0, x);
  const int y0 = std::max(0, y);
  const int x1 = std::min(w_, x + w);
  const int y1 = std::min(h_, y + h);
  for (int yy = y0; yy < y1; ++yy) {
    for (int xx = x0; xx < x1; ++xx) blendPixel(xx, yy, c, a);
  }
}

// ---------------------------------------------------------------- 圆 / 环

void Canvas::fillCircle(float cx, float cy, float r, uint16_t c, uint8_t a) {
  if (r <= 0.0f || a == 0) return;
  int x0 = (int)std::floor(cx - r - 1.0f);
  int x1 = (int)std::ceil(cx + r + 1.0f);
  int y0 = (int)std::floor(cy - r - 1.0f);
  int y1 = (int)std::ceil(cy + r + 1.0f);
  x0 = std::max(0, x0);
  y0 = std::max(0, y0);
  x1 = std::min(w_ - 1, x1);
  y1 = std::min(h_ - 1, y1);
  const float outer = r + 0.5f;
  const float outer2 = outer * outer;
  for (int y = y0; y <= y1; ++y) {
    const float dy = (y + 0.5f) - cy;
    for (int x = x0; x <= x1; ++x) {
      const float dx = (x + 0.5f) - cx;
      const float d2 = dx * dx + dy * dy;
      if (d2 >= outer2) continue;
      const float cov = std::min(1.0f, r - std::sqrt(d2) + 0.5f);
      if (cov <= 0.0f) continue;
      const uint32_t aa = (uint32_t)(a * cov + 0.5f);
      if (aa > 0) blendPixel(x, y, c, (uint8_t)std::min<uint32_t>(aa, 255));
    }
  }
}

void Canvas::ring(float cx, float cy, float r, float thickness, uint16_t c, uint8_t a) {
  if (r <= 0.0f || thickness <= 0.0f || a == 0) return;
  const float half = thickness * 0.5f;
  const float outer = r + half + 1.0f;
  int x0 = std::max(0, (int)std::floor(cx - outer));
  int x1 = std::min(w_ - 1, (int)std::ceil(cx + outer));
  int y0 = std::max(0, (int)std::floor(cy - outer));
  int y1 = std::min(h_ - 1, (int)std::ceil(cy + outer));
  for (int y = y0; y <= y1; ++y) {
    const float dy = (y + 0.5f) - cy;
    for (int x = x0; x <= x1; ++x) {
      const float dx = (x + 0.5f) - cx;
      const float d = std::sqrt(dx * dx + dy * dy);
      const float cov = clampf(half - std::fabs(d - r) + 0.5f, 0.0f, 1.0f);
      if (cov <= 0.0f) continue;
      const uint32_t aa = (uint32_t)(a * cov + 0.5f);
      if (aa > 0) blendPixel(x, y, c, (uint8_t)std::min<uint32_t>(aa, 255));
    }
  }
}

// ---------------------------------------------------------------- 旋转椭圆

void Canvas::fillEllipse(float cx, float cy, float rx, float ry, float rot, uint16_t c,
                         uint8_t a) {
  if (rx <= 0.0f || ry <= 0.0f || a == 0) return;
  const float cs = std::cos(rot);
  const float sn = std::sin(rot);
  const float rad = std::max(rx, ry) + 1.0f;
  int x0 = std::max(0, (int)std::floor(cx - rad));
  int x1 = std::min(w_ - 1, (int)std::ceil(cx + rad));
  int y0 = std::max(0, (int)std::floor(cy - rad));
  int y1 = std::min(h_ - 1, (int)std::ceil(cy + rad));
  const float invRx = 1.0f / rx;
  const float invRy = 1.0f / ry;

  for (int y = y0; y <= y1; ++y) {
    const float dy = (y + 0.5f) - cy;
    for (int x = x0; x <= x1; ++x) {
      const float dx = (x + 0.5f) - cx;
      const float lx = dx * cs + dy * sn;
      const float ly = -dx * sn + dy * cs;
      const float fx = lx * invRx;
      const float fy = ly * invRy;
      const float q2 = fx * fx + fy * fy;
      if (q2 >= 1.5f) continue;  // 粗剪枝
      float cov;
      if (q2 <= 1e-10f) {
        cov = 1.0f;
      } else {
        const float q = std::sqrt(q2);
        const float gx = fx * invRx;  // lx / rx^2
        const float gy = fy * invRy;  // ly / ry^2
        const float g = std::sqrt(gx * gx + gy * gy);
        const float distPx = (q - 1.0f) * q / (g + 1e-6f);  // 负 = 在内部
        cov = clampf(0.5f - distPx, 0.0f, 1.0f);
      }
      if (cov <= 0.0f) continue;
      const uint32_t aa = (uint32_t)(a * cov + 0.5f);
      if (aa > 0) blendPixel(x, y, c, (uint8_t)std::min<uint32_t>(aa, 255));
    }
  }
}

// ---------------------------------------------------------------- 三角形

void Canvas::fillTriangle(const Vec2& va, const Vec2& vb, const Vec2& vc, uint16_t col,
                          uint8_t alpha) {
  if (alpha == 0) return;
  auto edge = [](const Vec2& p, const Vec2& q, float x, float y) {
    return (q.x - p.x) * (y - p.y) - (q.y - p.y) * (x - p.x);
  };
  const float area = edge(va, vb, vc.x, vc.y);
  if (std::fabs(area) < 1e-6f) return;
  const float sign = area > 0.0f ? 1.0f : -1.0f;
  const float invAB = 1.0f / std::max(lengthOf(vb - va), 1e-6f);
  const float invBC = 1.0f / std::max(lengthOf(vc - vb), 1e-6f);
  const float invCA = 1.0f / std::max(lengthOf(va - vc), 1e-6f);

  const float minx = std::min(va.x, std::min(vb.x, vc.x)) - 1.0f;
  const float maxx = std::max(va.x, std::max(vb.x, vc.x)) + 1.0f;
  const float miny = std::min(va.y, std::min(vb.y, vc.y)) - 1.0f;
  const float maxy = std::max(va.y, std::max(vb.y, vc.y)) + 1.0f;
  const int x0 = std::max(0, (int)std::floor(minx));
  const int x1 = std::min(w_ - 1, (int)std::ceil(maxx));
  const int y0 = std::max(0, (int)std::floor(miny));
  const int y1 = std::min(h_ - 1, (int)std::ceil(maxy));

  for (int y = y0; y <= y1; ++y) {
    const float py = y + 0.5f;
    for (int x = x0; x <= x1; ++x) {
      const float px = x + 0.5f;
      const float d0 = edge(va, vb, px, py) * sign * invAB;
      const float d1 = edge(vb, vc, px, py) * sign * invBC;
      const float d2 = edge(vc, va, px, py) * sign * invCA;
      const float dmin = std::min(d0, std::min(d1, d2));
      if (dmin <= -0.5f) continue;
      const float cov = clampf(dmin + 0.5f, 0.0f, 1.0f);
      const uint32_t aa = (uint32_t)(alpha * cov + 0.5f);
      if (aa > 0) blendPixel(x, y, col, (uint8_t)std::min<uint32_t>(aa, 255));
    }
  }
}

// ---------------------------------------------------------------- 线段（胶囊形）

void Canvas::segment(float x0, float y0, float x1, float y1, float thickness, uint16_t c,
                     uint8_t a) {
  if (thickness <= 0.0f || a == 0) return;
  const float half = thickness * 0.5f;
  const int bx0 = std::max(0, (int)std::floor(std::min(x0, x1) - half - 1.0f));
  const int bx1 = std::min(w_ - 1, (int)std::ceil(std::max(x0, x1) + half + 1.0f));
  const int by0 = std::max(0, (int)std::floor(std::min(y0, y1) - half - 1.0f));
  const int by1 = std::min(h_ - 1, (int)std::ceil(std::max(y0, y1) + half + 1.0f));
  const Vec2 p0(x0, y0);
  const Vec2 d(x1 - x0, y1 - y0);
  const float l2 = lenSq(d);
  for (int y = by0; y <= by1; ++y) {
    const float py = y + 0.5f;
    for (int x = bx0; x <= bx1; ++x) {
      const float px = x + 0.5f;
      float t = 0.0f;
      if (l2 > 1e-6f) t = clampf(dot(Vec2(px - x0, py - y0), d) / l2, 0.0f, 1.0f);
      const Vec2 q = p0 + d * t;
      const float dist = std::sqrt((px - q.x) * (px - q.x) + (py - q.y) * (py - q.y));
      const float cov = clampf(half - dist + 0.5f, 0.0f, 1.0f);
      if (cov <= 0.0f) continue;
      const uint32_t aa = (uint32_t)(a * cov + 0.5f);
      if (aa > 0) blendPixel(x, y, c, (uint8_t)std::min<uint32_t>(aa, 255));
    }
  }
}
