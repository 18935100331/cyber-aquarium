#pragma once
// 赛博鱼缸引擎：鱼群、饲料、喂食动画。
// 纯 C++（只用 <cmath>/<cstdint>），真机与 PC 模拟器跑同一份代码。
#include <cstdint>

#include "Knocks.h"
#include "Raster.h"
#include "Rng.h"
#include "Vec2.h"

class Aquarium {
 public:
  static constexpr int W = 240;
  static constexpr int H = 240;

  struct Stats {
    uint32_t feedEvents = 0;      // 触发了几次喂食
    uint32_t pelletsSpawned = 0;  // 撒下的饲料总数
    uint32_t pelletsEaten = 0;    // 被鱼吃掉的总数
    uint32_t pelletsExpired = 0;  // 没被吃掉、自己消失的总数
  };

  struct Config {
    int fishCount = 7;
    float waterTop = 18.0f;     // 鱼活动区上界（水面）
    float sandTop = 214.0f;     // 沙床顶部
    float gravity = 78.0f;      // 饲料下落加速度 px/s^2
    float pelletLifeS = 14.0f;  // 饲料没被吃掉的话，多少秒后消失
    float feedWindowS = 9.0f;   // 喂食“兴奋期”时长（影响鱼群冲刺速度）
  };

  Aquarium() = default;

  void begin(uint32_t seed = 20270101u);
  void begin(uint32_t seed, const Config& cfg);

  // 一次“饲料敲击”被识别后调用。knocks: 1..4, strength: 0..255
  void triggerFeed(uint8_t knocks, uint8_t strength, uint32_t nowMs);

  void update(float dt, uint32_t nowMs);
  void render(Canvas& cv) const;

  const Stats& stats() const { return stats_; }
  const Config& config() const { return cfg_; }
  int alivePellets() const;
  bool isFeeding() const { return feedingTimer_ > 0.0f || alivePellets() > 0; }
  float feedingLeft() const { return feedingTimer_; }
  uint8_t lastFeedKnocks() const { return lastKnocks_; }
  uint8_t lastFeedStrength() const { return lastStrength_; }

 private:
  static constexpr int kMaxFish = 12;
  static constexpr int kMaxPellets = 40;
  static constexpr int kMaxSparks = 64;
  static constexpr int kMaxRipples = 6;
  static constexpr int kBubbles = 12;
  static constexpr int kGrains = 48;

  struct Fish {
    Vec2 pos, vel;
    float size = 10.0f;       // 半体长
    float wanderPhase = 0.0f;
    float tailPhase = 0.0f;
    float glow = 0.0f;        // 刚吃到饲料的高亮，0..1
    uint16_t body = 0, fin = 0, belly = 0;
    uint16_t eaten = 0;
  };

  struct Pellet {
    Vec2 pos, vel;
    float r = 2.6f;
    float age = 0.0f;
    float settleY = 200.0f;
    uint8_t alive = 0;
    uint8_t settled = 0;
    uint8_t tint = 0;
  };

  struct Spark {
    Vec2 pos, vel;
    float life = 0.0f;
    float maxLife = 1.0f;
    float size = 1.6f;
    uint16_t color = 0;
  };

  struct Ripple {
    Vec2 pos;
    float age = 0.0f;
    float maxAge = 0.6f;
    float maxRadius = 100.0f;
    uint16_t color = 0;
    uint8_t alive = 0;
  };

  struct Bubble {
    Vec2 pos;
    float r = 1.5f;
    float speed = 12.0f;
    float phase = 0.0f;
    float drift = 0.0f;
  };

  struct Grain {
    float x = 0.0f, y = 0.0f;
    uint16_t color = 0;
  };

  // --- 内部逻辑 ---
  void spawnPellets(uint8_t knocks, uint8_t strength);
  void addSpark(const Vec2& pos, uint16_t col, float size, float maxLife);
  void addRipple(const Vec2& pos, float maxAge, float maxRadius, uint16_t col);
  void updatePellets(float dt);
  void updateFish(float dt);
  void updateEffects(float dt);

  // --- 绘制 ---
  void drawBackground(Canvas& cv) const;
  void drawPellets(Canvas& cv) const;
  void drawFish(Canvas& cv, const Fish& f) const;
  void drawEffects(Canvas& cv) const;

  Config cfg_{};
  Rng rng_{};
  Stats stats_{};
  Fish fish_[kMaxFish];
  Pellet pellets_[kMaxPellets];
  Spark sparks_[kMaxSparks];
  Ripple ripples_[kMaxRipples];
  Bubble bubbles_[kBubbles];
  Grain grains_[kGrains];
  int fishCount_ = 0;
  float t_ = 0.0f;             // 引擎内部时钟（秒）
  float feedingTimer_ = 0.0f;  // >0：鱼群处于喂食兴奋期
  float feedFlash_ = 0.0f;     // 顶部“撒料闪光”，1→0
  uint8_t lastKnocks_ = 0;
  uint8_t lastStrength_ = 0;
  int sparkCursor_ = 0;
  int rippleCursor_ = 0;
};
