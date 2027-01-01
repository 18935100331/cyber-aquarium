#include "Aquarium.h"

#include <cmath>

namespace {

// 饲料的三种“颗粒”配色
constexpr uint16_t kPelletTint[3] = {
    color::rgb(255, 196, 84),
    color::rgb(255, 150, 62),
    color::rgb(244, 222, 128),
};

// 鱼的虹彩配色（黑底上要够亮，透过分光棱镜才好看）
constexpr uint16_t kPalette[] = {
    color::rgb(64, 235, 255),   // 霓虹青
    color::rgb(255, 150, 60),   // 橙
    color::rgb(150, 255, 90),   // 青柠
    color::rgb(255, 95, 170),   // 粉
    color::rgb(170, 120, 255),  // 紫
    color::rgb(255, 210, 70),   // 金
    color::rgb(110, 205, 255),  // 冰蓝
    color::rgb(255, 120, 120),  // 珊瑚
    color::rgb(120, 255, 200),  // 薄荷
    color::rgb(255, 170, 220),  // 樱粉
    color::rgb(190, 230, 255),  // 月白
    color::rgb(255, 230, 150),  // 香槟
};
constexpr int kPaletteCount = (int)(sizeof(kPalette) / sizeof(kPalette[0]));

constexpr float kFeedSpeed = 88.0f;  // 喂食时鱼的最大冲刺速度 px/s
constexpr float kPi = 3.14159265f;

}  // namespace

// ============================================================ 生命周期

void Aquarium::begin(uint32_t seed) { begin(seed, Config{}); }

void Aquarium::begin(uint32_t seed, const Config& cfg) {
  cfg_ = cfg;
  rng_ = Rng(seed);
  stats_ = Stats{};
  for (auto& f : fish_) f = Fish{};
  for (auto& p : pellets_) p = Pellet{};
  for (auto& s : sparks_) s = Spark{};
  for (auto& r : ripples_) r = Ripple{};

  fishCount_ = cfg_.fishCount;
  if (fishCount_ < 0) fishCount_ = 0;
  if (fishCount_ > kMaxFish) fishCount_ = kMaxFish;

  for (int i = 0; i < fishCount_; ++i) {
    Fish& f = fish_[i];
    f.size = rng_.range(9.0f, 12.5f);
    f.pos = Vec2(rng_.range(28.0f, W - 28.0f),
                 rng_.range(cfg_.waterTop + 28.0f, cfg_.sandTop - 36.0f));
    const float a = rng_.range(0.0f, 2.0f * kPi);
    const float sp = rng_.range(16.0f, 24.0f);
    f.vel = Vec2(std::cos(a) * sp, std::sin(a) * sp);
    f.body = kPalette[i % kPaletteCount];
    f.fin = color::scale(f.body, 0.62f);
    f.belly = color::mix(f.body, color::WHITE, 0.55f);
    f.wanderPhase = rng_.range(0.0f, 2.0f * kPi);
    f.tailPhase = rng_.range(0.0f, 2.0f * kPi);
  }

  for (auto& b : bubbles_) {
    b = Bubble{};
    b.pos = Vec2(rng_.range(12.0f, W - 12.0f), rng_.range(10.0f, H - 10.0f));
    b.r = rng_.range(1.0f, 2.6f);
    b.speed = rng_.range(8.0f, 22.0f);
    b.phase = rng_.range(0.0f, 2.0f * kPi);
    b.drift = rng_.range(3.0f, 10.0f);
  }

  for (auto& g : grains_) {
    g.x = rng_.range(2.0f, W - 2.0f);
    g.y = rng_.range(cfg_.sandTop + 3.0f, H - 2.0f);
    g.color = color::rgb((uint8_t)rng_.rangeInt(24, 56), (uint8_t)rng_.rangeInt(36, 74),
                         (uint8_t)rng_.rangeInt(48, 88));
  }

  t_ = 0.0f;
  feedingTimer_ = 0.0f;
  feedFlash_ = 0.0f;
  lastKnocks_ = 0;
  lastStrength_ = 0;
  sparkCursor_ = 0;
  rippleCursor_ = 0;
}

// ============================================================ 输入：一次“饲料敲击”

void Aquarium::triggerFeed(uint8_t knocks, uint8_t strength, uint32_t nowMs) {
  (void)nowMs;
  if (knocks < 1) knocks = 1;
  if (knocks > 4) knocks = 4;
  lastKnocks_ = knocks;
  lastStrength_ = strength;
  stats_.feedEvents++;

  spawnPellets(knocks, strength);

  feedingTimer_ = cfg_.feedWindowS;
  feedFlash_ = 1.0f;

  // 敲击反馈：顶部“撒料口”扩散出的两圈光波
  addRipple(Vec2(W * 0.5f, 20.0f), 0.55f, 116.0f, color::rgb(255, 228, 150));
  addRipple(Vec2(W * 0.5f, 20.0f), 0.90f, 168.0f, color::rgb(255, 176, 82));

  // 鱼群立刻抬头，让“敲击→喂食”的因果一眼可见
  for (int i = 0; i < fishCount_; ++i) {
    Fish& f = fish_[i];
    if (f.vel.y > -6.0f) f.vel.y -= 26.0f;
    f.vel = clampLength(f.vel, 12.0f, 60.0f);
  }
}

void Aquarium::spawnPellets(uint8_t knocks, uint8_t strength) {
  // 1 敲 8 颗，2 敲 12 颗，3 敲 16 颗，4 敲 20 颗；敲得重（强度 > 180）再 +2
  int n = 8 + ((int)knocks - 1) * 4;
  if (strength > 180) n += 2;
  if (n > 24) n = 24;

  for (int k = 0; k < n; ++k) {
    Pellet* slot = nullptr;
    for (auto& q : pellets_) {
      if (!q.alive) {
        slot = &q;
        break;
      }
    }
    if (!slot) break;
    *slot = Pellet{};
    slot->alive = 1;
    slot->pos = Vec2(rng_.range(22.0f, W - 22.0f), rng_.range(-8.0f, 0.0f));
    slot->vel = Vec2(rng_.range(-14.0f, 14.0f), rng_.range(18.0f, 42.0f));
    slot->r = rng_.range(2.1f, 3.3f);
    slot->settleY = rng_.range(cfg_.sandTop - 22.0f, cfg_.sandTop - 4.0f);
    slot->tint = (uint8_t)rng_.rangeInt(0, 2);
    stats_.pelletsSpawned++;
  }
}

// ============================================================ 每帧更新

void Aquarium::update(float dt, uint32_t nowMs) {
  (void)nowMs;
  if (dt < 0.0f) dt = 0.0f;
  if (dt > 0.1f) dt = 0.1f;  // 掉帧保护
  t_ += dt;

  if (feedingTimer_ > 0.0f) {
    feedingTimer_ -= dt;
    if (feedingTimer_ < 0.0f) feedingTimer_ = 0.0f;
  }
  if (feedFlash_ > 0.0f) {
    feedFlash_ -= dt / 0.45f;
    if (feedFlash_ < 0.0f) feedFlash_ = 0.0f;
  }

  updatePellets(dt);
  updateFish(dt);
  updateEffects(dt);
}

void Aquarium::updatePellets(float dt) {
  for (auto& p : pellets_) {
    if (!p.alive) continue;
    p.age += dt;
    if (p.age >= cfg_.pelletLifeS) {
      p.alive = 0;
      stats_.pelletsExpired++;
      continue;
    }
    if (p.settled) continue;

    p.vel.y += cfg_.gravity * dt;
    p.vel.x -= p.vel.x * 1.2f * dt;  // 水阻
    p.pos += p.vel * dt;

    if (p.pos.x < 12.0f) {
      p.pos.x = 12.0f;
      p.vel.x = std::fabs(p.vel.x) * 0.4f;
    } else if (p.pos.x > W - 12.0f) {
      p.pos.x = W - 12.0f;
      p.vel.x = -std::fabs(p.vel.x) * 0.4f;
    }
    if (p.pos.y >= p.settleY) {
      p.pos.y = p.settleY;
      p.vel = Vec2(0.0f, 0.0f);
      p.settled = 1;
    }
  }
}

void Aquarium::updateFish(float dt) {
  const bool foodAvailable = alivePellets() > 0;
  const float top = cfg_.waterTop;
  const float bottom = cfg_.sandTop - 10.0f;
  const float left = 12.0f;
  const float right = W - 12.0f;

  for (int i = 0; i < fishCount_; ++i) {
    Fish& f = fish_[i];
    Vec2 accel(0.0f, 0.0f);

    // ---- 1) 游动摆尾：沿前进方向的垂直方向施加正弦力 ----
    f.wanderPhase += dt * (1.1f + 0.13f * (float)i);
    f.tailPhase += dt * (3.0f + lengthOf(f.vel) * 0.32f);
    const Vec2 fwd = normalized(f.vel);
    const Vec2 side(-fwd.y, fwd.x);
    accel += side * (std::sin(f.wanderPhase) * 24.0f);

    // ---- 2) boids：分离 / 对齐 / 聚合 ----
    Vec2 alignSum(0.0f, 0.0f);
    Vec2 cohSum(0.0f, 0.0f);
    int neigh = 0;
    for (int j = 0; j < fishCount_; ++j) {
      if (j == i) continue;
      const Vec2 d = fish_[j].pos - f.pos;
      const float d2 = lenSq(d);
      if (d2 < 1e-4f) {
        accel += Vec2(1.0f, 0.0f) * 30.0f;
        continue;
      }
      const float dist = std::sqrt(d2);
      if (dist < 26.0f) {
        accel -= (d * (1.0f / dist)) * (150.0f * (1.0f - dist / 26.0f));
      }
      if (dist < 58.0f) {
        alignSum += fish_[j].vel;
        cohSum += fish_[j].pos;
        neigh++;
      }
    }
    if (neigh > 0) {
      const float inv = 1.0f / (float)neigh;
      accel += (alignSum * inv - f.vel) * 0.9f;         // 对齐
      accel += (cohSum * inv - f.pos) * 0.55f;          // 聚合
    }

    // ---- 3) 边界：软推回 ----
    const float m = 22.0f;
    if (f.pos.x < left + m) accel.x += (left + m - f.pos.x) * 2.2f;
    if (f.pos.x > right - m) accel.x -= (f.pos.x - (right - m)) * 2.2f;
    if (f.pos.y < top + m) accel.y += (top + m - f.pos.y) * 2.2f;
    if (f.pos.y > bottom - m) accel.y -= (f.pos.y - (bottom - m)) * 2.2f;

    // ---- 4) 喂食：冲向最近的饲料，够到就吃 ----
    Pellet* target = nullptr;
    float bestD2 = 1e30f;
    if (foodAvailable) {
      for (auto& p : pellets_) {
        if (!p.alive) continue;
        const float d2 = lenSq(p.pos - f.pos);
        if (d2 < bestD2) {
          bestD2 = d2;
          target = &p;
        }
      }
    }

    float maxSpeed = 34.0f;
    if (target) {
      maxSpeed = kFeedSpeed;
      const float d = std::sqrt(bestD2);
      const Vec2 desired = normalized(target->pos - f.pos) * kFeedSpeed;
      accel += (desired - f.vel) * 4.2f;

      const float reach = f.size * 0.55f + target->r + 2.0f;
      if (d <= reach) {
        // 吃掉！
        const Vec2 where = target->pos;
        const uint8_t tint = target->tint;
        const uint16_t sparkCol = color::mix(kPelletTint[tint], color::WHITE, 0.35f);
        target->alive = 0;
        stats_.pelletsEaten++;
        f.eaten++;
        f.glow = 1.0f;
        for (int s = 0; s < 5; ++s) {
          addSpark(where + Vec2(rng_.range(-1.5f, 1.5f), rng_.range(-1.5f, 1.5f)),
                   (s & 1) ? sparkCol : f.body, rng_.range(1.1f, 2.0f),
                   rng_.range(0.25f, 0.55f));
        }
      }
    }

    // ---- 5) 积分 + 限速 + 硬边界 ----
    f.vel += accel * dt;
    f.vel = clampLength(f.vel, 11.0f, maxSpeed);
    f.pos += f.vel * dt;
    f.pos.x = clampf(f.pos.x, left, right);
    f.pos.y = clampf(f.pos.y, top, bottom);

    if (f.glow > 0.0f) {
      f.glow -= dt * 1.1f;
      if (f.glow < 0.0f) f.glow = 0.0f;
    }
  }
}

void Aquarium::updateEffects(float dt) {
  for (auto& s : sparks_) {
    if (s.life <= 0.0f) continue;
    s.life -= dt;
    s.vel.y += 26.0f * dt;
    s.vel *= (1.0f - 1.4f * dt);
    s.pos += s.vel * dt;
  }

  for (auto& r : ripples_) {
    if (!r.alive) continue;
    r.age += dt;
    if (r.age >= r.maxAge) r.alive = 0;
  }

  for (auto& b : bubbles_) {
    b.pos.y -= b.speed * dt;
    b.pos.x += std::sin(t_ * 1.7f + b.phase) * b.drift * dt;
    if (b.pos.x < 8.0f) b.pos.x = 8.0f;
    if (b.pos.x > W - 8.0f) b.pos.x = W - 8.0f;
    if (b.pos.y < 4.0f) {
      b.pos.y = H - 6.0f;
      b.pos.x = rng_.range(12.0f, W - 12.0f);
      b.r = rng_.range(1.0f, 2.6f);
      b.speed = rng_.range(8.0f, 22.0f);
      b.phase = rng_.range(0.0f, 2.0f * kPi);
    }
  }
}

// ============================================================ 特效池

void Aquarium::addSpark(const Vec2& pos, uint16_t col, float size, float maxLife) {
  Spark* slot = nullptr;
  for (auto& s : sparks_) {
    if (s.life <= 0.0f) {
      slot = &s;
      break;
    }
  }
  if (!slot) {
    slot = &sparks_[sparkCursor_];
    sparkCursor_ = (sparkCursor_ + 1) % kMaxSparks;
  }
  slot->pos = pos;
  const float a = rng_.range(0.0f, 2.0f * kPi);
  const float sp = rng_.range(16.0f, 44.0f);
  slot->vel = Vec2(std::cos(a) * sp, std::sin(a) * sp - 12.0f);
  slot->life = maxLife;
  slot->maxLife = maxLife;
  slot->size = size;
  slot->color = col;
}

void Aquarium::addRipple(const Vec2& pos, float maxAge, float maxRadius, uint16_t col) {
  Ripple* slot = nullptr;
  for (auto& r : ripples_) {
    if (!r.alive) {
      slot = &r;
      break;
    }
  }
  if (!slot) {
    slot = &ripples_[rippleCursor_];
    rippleCursor_ = (rippleCursor_ + 1) % kMaxRipples;
  }
  slot->pos = pos;
  slot->age = 0.0f;
  slot->maxAge = maxAge;
  slot->maxRadius = maxRadius;
  slot->color = col;
  slot->alive = 1;
}

int Aquarium::alivePellets() const {
  int n = 0;
  for (const auto& p : pellets_) {
    if (p.alive) n++;
  }
  return n;
}

// ============================================================ 绘制

void Aquarium::render(Canvas& cv) const {
  cv.clear(color::BLACK);
  drawBackground(cv);
  drawEffects(cv);
  drawPellets(cv);
  for (int i = 0; i < fishCount_; ++i) drawFish(cv, fish_[i]);
}

void Aquarium::drawBackground(Canvas& cv) const {
  const int sandY = (int)cfg_.sandTop;
  // 沙床：压得很暗，棱镜里几乎隐形，只给画面一个“缸底”
  cv.fillRect(0, sandY, W, H - sandY, color::rgb(8, 14, 22));
  cv.fillRect(0, sandY, W, 1, color::rgb(22, 44, 62), 150);
  for (const auto& g : grains_) cv.pixel((int)g.x, (int)g.y, g.color);
  // 很淡的水面线
  cv.fillRect(0, (int)cfg_.waterTop - 6, W, 1, color::rgb(24, 48, 72), 80);
}

void Aquarium::drawEffects(Canvas& cv) const {
  // 气泡：淡淡的小圈
  for (const auto& b : bubbles_) {
    cv.ring(b.pos.x, b.pos.y, b.r, 1.0f, color::rgb(130, 200, 255), 60);
  }

  // 顶部“撒料”闪光
  if (feedFlash_ > 0.0f) {
    const uint8_t a = (uint8_t)(110.0f * feedFlash_);
    cv.fillRect(0, 0, W, 8, color::rgb(255, 214, 130), a);
    cv.fillRect(0, 8, W, 10, color::rgb(255, 190, 96), (uint8_t)(a / 3));
  }

  // 涟漪
  for (const auto& r : ripples_) {
    if (!r.alive) continue;
    const float p = clampf(r.age / r.maxAge, 0.0f, 1.0f);
    const float inv = 1.0f - p;
    const float ease = 1.0f - inv * inv * inv;  // ease-out cubic
    const float rad = r.maxRadius * ease;
    const float th = 2.4f * inv + 0.8f;
    cv.ring(r.pos.x, r.pos.y, rad, th, r.color, (uint8_t)(215.0f * inv));
  }

  // 火花
  for (const auto& s : sparks_) {
    if (s.life <= 0.0f) continue;
    const float k = clampf(s.life / s.maxLife, 0.0f, 1.0f);
    cv.fillCircle(s.pos.x, s.pos.y, s.size * (0.4f + 0.6f * k), s.color,
                  (uint8_t)(255.0f * k));
  }
}

void Aquarium::drawPellets(Canvas& cv) const {
  for (const auto& p : pellets_) {
    if (!p.alive) continue;
    const float left = cfg_.pelletLifeS - p.age;
    const float fade = clampf(left / 3.0f, 0.0f, 1.0f);
    if (fade <= 0.0f) continue;
    const uint16_t tint = kPelletTint[p.tint];
    cv.fillCircle(p.pos.x, p.pos.y, p.r + 2.8f, tint, (uint8_t)(44.0f * fade));  // 光晕
    cv.fillCircle(p.pos.x, p.pos.y, p.r, tint, (uint8_t)(255.0f * fade));        // 本体
    cv.fillCircle(p.pos.x - p.r * 0.28f, p.pos.y - p.r * 0.30f, p.r * 0.42f,
                  color::WHITE, (uint8_t)(150.0f * fade));  // 高光
  }
}

void Aquarium::drawFish(Canvas& cv, const Fish& f) const {
  Vec2 dir = normalized(f.vel);
  if (lenSq(dir) < 0.25f) dir = Vec2(1.0f, 0.0f);
  const float ang = std::atan2(dir.y, dir.x);
  const Vec2 perp(-dir.y, dir.x);
  const float bl = f.size;         // 半体长
  const float bw = f.size * 0.46f; // 半体宽

  // 1) 外发光（吃食后更亮）
  cv.fillEllipse(f.pos.x, f.pos.y, bl * 1.8f, bw * 2.2f, ang, f.body,
                 (uint8_t)(20.0f + 80.0f * f.glow));

  // 2) 背鳍
  {
    const Vec2 a = f.pos - dir * (bl * 0.42f) - perp * (bw * 0.62f);
    const Vec2 b = f.pos + dir * (bl * 0.02f) - perp * (bw * 0.66f);
    const Vec2 tip = f.pos - dir * (bl * 0.26f) - perp * (bw * 1.62f);
    cv.fillTriangle(a, b, tip, f.fin, 235);
  }

  // 3) 尾鳍（随 tailPhase 摆动）
  {
    const float swing = std::sin(f.tailPhase) * bw * 1.15f;
    const Vec2 base = f.pos - dir * (bl * 0.70f);
    const Vec2 a = base + perp * (bw * 0.58f);
    const Vec2 b = base - perp * (bw * 0.58f);
    const Vec2 tip = base - dir * (bl * 0.95f) + perp * swing;
    cv.fillTriangle(a, b, tip, f.fin, 245);
    cv.segment(base.x, base.y, tip.x, tip.y, 1.2f, f.belly, 170);
  }

  // 4) 身体
  cv.fillEllipse(f.pos.x, f.pos.y, bl, bw, ang, f.body, 255);

  // 5) 体侧高光
  cv.fillEllipse(f.pos.x, f.pos.y, bl * 0.58f, bw * 0.42f, ang, f.belly,
                 (uint8_t)(90.0f + 120.0f * f.glow));

  // 6) 眼睛
  {
    const Vec2 eye = f.pos + dir * (bl * 0.52f) + perp * (bw * 0.30f);
    const float er = (bl * 0.15f > 1.25f) ? (bl * 0.15f) : 1.25f;
    cv.fillCircle(eye.x, eye.y, er, color::WHITE, 240);
    cv.fillCircle(eye.x + dir.x * er * 0.45f, eye.y + dir.y * er * 0.45f, er * 0.55f,
                  color::BLACK, 255);
  }

  // 7) 吃到饲料后的扩散亮环
  if (f.glow > 0.03f) {
    cv.ring(f.pos.x, f.pos.y, bl * (1.15f + (1.0f - f.glow) * 1.1f), 1.6f, f.belly,
            (uint8_t)(150.0f * f.glow));
  }
}
