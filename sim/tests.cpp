// 赛博鱼缸 · 主机端单元测试
// 编译运行：见 sim/run_tests.sh
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "Aquarium.h"
#include "Knocks.h"

static int g_pass = 0;
static int g_fail = 0;

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (cond) {                                                              \
      ++g_pass;                                                              \
    } else {                                                                 \
      ++g_fail;                                                              \
      std::printf("    [FAIL] %s:%d  %s\n", __FILE__, __LINE__, #cond);      \
    }                                                                        \
  } while (0)

#define CHECK_EQ(a, b)                                                       \
  do {                                                                       \
    long long va = (long long)(a);                                           \
    long long vb = (long long)(b);                                           \
    if (va == vb) {                                                          \
      ++g_pass;                                                              \
    } else {                                                                 \
      ++g_fail;                                                              \
      std::printf("    [FAIL] %s:%d  %s == %s  (got %lld vs %lld)\n",        \
                  __FILE__, __LINE__, #a, #b, va, vb);                       \
    }                                                                        \
  } while (0)

// ---------------------------------------------------------------- 敲击仿真器

struct KnockSim {
  KnockDetector det;
  uint32_t t = 0;  // ms
  int events = 0;
  KnockEvent last{};
  std::vector<KnockEvent> all;

  KnockSim() { det.begin(KnockDetector::Config{}); }

  void step(bool active, uint8_t strength = 160) {
    KnockEvent ev;
    if (det.update(active, strength, t, ev)) {
      events++;
      last = ev;
      all.push_back(ev);
    }
    t++;
  }
  void idle(uint32_t ms) {
    for (uint32_t i = 0; i < ms; ++i) step(false, 0);
  }
  // 一次干净敲击：磁场持续 durMs 毫秒
  void knock(uint32_t durMs = 25, uint8_t strength = 160) {
    for (uint32_t i = 0; i < durMs; ++i) step(true, strength);
    step(false, 0);
  }
  // 一敲带机械弹跳：pulses 个短脉冲，间隔 gapMs
  void bouncyKnock(int pulses, uint32_t pulseMs, uint32_t gapMs, uint8_t strength = 160) {
    for (int i = 0; i < pulses; ++i) {
      for (uint32_t k = 0; k < pulseMs; ++k) step(true, strength);
      for (uint32_t k = 0; k < gapMs; ++k) step(false, 0);
    }
  }
};

// ---------------------------------------------------------------- 敲击识别测试

static void test_single_knock() {
  KnockSim s;
  s.idle(100);
  const uint32_t releaseAt = s.t;
  s.knock(25, 180);
  s.idle(600);

  CHECK_EQ(s.events, 1);
  CHECK_EQ(s.last.count, 1);
  CHECK_EQ(s.last.strength, 180);
  // 手势应在最后一敲后 quietMs(320) 左右判定：25ms 脉宽 + 320ms 静默
  CHECK(s.last.atMs >= releaseAt + 25 + 320);
  CHECK(s.last.atMs <= releaseAt + 25 + 323);
}

static void test_bouncy_knock_merges() {
  // 一敲引起的 4 次机械抖动（6ms 脉宽、12ms 间隔）应合并成“1 敲”
  KnockSim s;
  s.idle(50);
  s.bouncyKnock(4, 6, 12, 150);
  s.idle(600);

  CHECK_EQ(s.events, 1);
  CHECK_EQ(s.last.count, 1);
  CHECK_EQ(s.last.strength, 150);
}

static void test_double_knock() {
  KnockSim s;
  s.idle(50);
  s.knock(22, 120);
  s.idle(140);
  s.knock(22, 140);
  s.idle(600);

  CHECK_EQ(s.events, 1);
  CHECK_EQ(s.last.count, 2);
  CHECK_EQ(s.last.strength, 140);  // 取手势里的峰值
}

static void test_triple_knock() {
  KnockSim s;
  s.idle(50);
  for (int i = 0; i < 3; ++i) {
    s.knock(20, 100);
    s.idle(120);
  }
  s.idle(600);

  CHECK_EQ(s.events, 1);
  CHECK_EQ(s.last.count, 3);
}

static void test_too_many_knocks_discarded() {
  // 乱敲 6 下（> maxKnocks=4）→ 整段丢弃
  KnockSim s;
  s.idle(50);
  for (int i = 0; i < 6; ++i) {
    s.knock(18, 120);
    s.idle(100);
  }
  s.idle(800);

  CHECK_EQ(s.events, 0);
  CHECK_EQ(s.det.eventsRejected(), 1);
}

static void test_resting_magnet_never_feeds() {
  // 饲料磁铁一直靠在鱼缸上 5 秒：脉宽远超 maxPulseMs → 不算敲击
  KnockSim s;
  s.idle(50);
  for (uint32_t i = 0; i < 5000; ++i) s.step(true, 200);
  s.step(false, 0);
  s.idle(800);

  CHECK_EQ(s.events, 0);

  // 之后拿起来正常敲一下，仍然能喂
  s.knock(25, 150);
  s.idle(600);
  CHECK_EQ(s.events, 1);
  CHECK_EQ(s.last.count, 1);
}

static void test_short_noise_ignored() {
  // 1~3ms 的毛刺（< minPulseMs）一律忽略
  KnockSim s;
  s.idle(50);
  for (int i = 0; i < 60; ++i) {
    const uint32_t dur = 1 + (uint32_t)(i % 3);  // 1,2,3 ms
    for (uint32_t k = 0; k < dur; ++k) s.step(true, 200);
    s.idle(60);
  }
  s.idle(600);
  CHECK_EQ(s.events, 0);
}

static void test_cooldown() {
  KnockSim s;
  s.idle(50);
  s.knock(25, 160);
  s.idle(400);  // 事件1 在 320ms 静默后已经产生
  CHECK_EQ(s.events, 1);

  // 冷却期内（上次事件后 < 1500ms）再敲：被丢弃
  s.knock(25, 160);
  s.idle(400);
  CHECK_EQ(s.events, 1);

  // 等过冷却期再敲：正常触发
  s.idle(1600);
  s.knock(25, 160);
  s.idle(400);
  CHECK_EQ(s.events, 2);
}

static void test_quiet_gap_splits_gesture() {
  // 两次敲之间隔了 1 秒（> quietMs）→ 两段独立手势，但冷却期挡住第二次
  KnockSim s;
  s.idle(50);
  s.knock(25, 160);
  s.idle(1000);
  CHECK_EQ(s.events, 1);
  CHECK_EQ(s.last.count, 1);

  // 冷却 1.5 秒过后再敲一次，则算新的一次
  s.idle(1500);
  s.knock(25, 160);
  s.idle(400);
  CHECK_EQ(s.events, 2);
}

static void test_long_run_noise_is_silent() {
  // 60 秒运行：只有 1~2ms 的随机毛刺，不允许产生任何喂食事件
  KnockSim s;
  uint32_t seed = 12345;
  auto rnd = [&seed]() {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
  };
  for (uint32_t i = 0; i < 60000; ++i) {
    const uint32_t r = rnd();
    const bool spike = (r % 500) < 2;  // 2ms 级别的毛刺
    s.step(spike, spike ? 200 : 0);
  }
  CHECK_EQ(s.events, 0);
}

// ---------------------------------------------------------------- 鱼缸引擎测试

static void test_begin_is_deterministic() {
  Aquarium a, b;
  a.begin(0x12345678u);
  b.begin(0x12345678u);
  std::vector<uint16_t> fa(Aquarium::W * Aquarium::H), fb(Aquarium::W * Aquarium::H);
  Canvas ca(fa.data(), Aquarium::W, Aquarium::H);
  Canvas cb(fb.data(), Aquarium::W, Aquarium::H);
  for (int i = 0; i < 90; ++i) {
    a.update(1.0f / 30.0f, (uint32_t)i * 33);
    b.update(1.0f / 30.0f, (uint32_t)i * 33);
  }
  a.render(ca);
  b.render(cb);
  CHECK(fa == fb);
  CHECK_EQ(a.stats().feedEvents, 0u);
  CHECK_EQ(a.alivePellets(), 0);
  CHECK(!a.isFeeding());
}

static void test_feed_spawns_pellets() {
  Aquarium aq;
  aq.begin(42);
  aq.triggerFeed(1, 128, 0);
  CHECK_EQ(aq.stats().feedEvents, 1u);
  CHECK_EQ(aq.stats().pelletsSpawned, 8u);  // 1 敲 = 8 颗
  CHECK_EQ(aq.alivePellets(), 8);
  CHECK(aq.isFeeding());

  // 4 敲 + 重敲 = 8 + 3*4 + 2 = 22 颗
  Aquarium b;
  b.begin(42);
  b.triggerFeed(4, 255, 0);
  CHECK_EQ(b.stats().pelletsSpawned, 22u);
  CHECK_EQ(b.alivePellets(), 22);

  // 上限保护
  for (int i = 0; i < 5; ++i) b.triggerFeed(4, 255, 0);
  CHECK(b.alivePellets() <= 40);
}

static void test_fish_eat_pellets() {
  Aquarium aq;
  aq.begin(7);
  std::vector<uint16_t> fb(Aquarium::W * Aquarium::H);
  Canvas cv(fb.data(), Aquarium::W, Aquarium::H);
  const float dt = 1.0f / 30.0f;

  // 先空转 2 秒
  for (int i = 0; i < 60; ++i) aq.update(dt, (uint32_t)i * 33);
  CHECK_EQ(aq.alivePellets(), 0);

  aq.triggerFeed(1, 128, 2000);

  bool sawEating = false;
  for (int i = 0; i < 300; ++i) {  // 10 秒
    aq.update(dt, 2000 + (uint32_t)i * 33);
    // 守恒：撒下的 = 吃掉的 + 过期的 + 还在缸里的
    const auto& st = aq.stats();
    CHECK(st.pelletsSpawned == st.pelletsEaten + st.pelletsExpired + (uint32_t)aq.alivePellets());
    if (st.pelletsEaten > 0) sawEating = true;
  }
  // 7 条鱼 10 秒内至少吃掉一半
  CHECK(sawEating);
  CHECK(aq.stats().pelletsEaten >= 4);
  std::printf("        pellets: spawned=%u eaten=%u expired=%u left=%d\n",
              aq.stats().pelletsSpawned, aq.stats().pelletsEaten,
              aq.stats().pelletsExpired, aq.alivePellets());

  // 渲染一帧，确认没有非法像素值（全 0 帧 = 什么都没画出来）
  aq.render(cv);
  size_t nonzero = 0;
  for (uint16_t px : fb) nonzero += (px != 0);
  CHECK(nonzero > 1000);
}

static void test_uneaten_pellets_expire() {
  Aquarium aq;
  Aquarium::Config cfg;
  cfg.fishCount = 0;  // 空缸，不会有鱼来吃
  aq.begin(99, cfg);
  aq.triggerFeed(1, 128, 0);
  CHECK_EQ(aq.alivePellets(), 8);

  const float dt = 1.0f / 30.0f;
  for (int i = 0; i < 15 * 30 + 5; ++i) aq.update(dt, (uint32_t)i * 33);
  CHECK_EQ(aq.alivePellets(), 0);
  CHECK_EQ(aq.stats().pelletsExpired, 8u);
  CHECK_EQ(aq.stats().pelletsEaten, 0u);
}

static void test_fish_invariants_under_many_feeds() {
  // 长时间随机喂食：统计守恒、无负数、状态机不卡死
  Aquarium aq;
  aq.begin(2027);
  std::vector<uint16_t> fb(Aquarium::W * Aquarium::H);
  Canvas cv(fb.data(), Aquarium::W, Aquarium::H);
  const float dt = 1.0f / 30.0f;
  uint32_t t = 0;
  for (int round = 0; round < 6; ++round) {
    aq.triggerFeed((uint8_t)(1 + round % 4), (uint8_t)(80 + round * 30), t);
    for (int i = 0; i < 120; ++i) {
      aq.update(dt, t);
      t += 33;
      const auto& st = aq.stats();
      CHECK(st.pelletsSpawned == st.pelletsEaten + st.pelletsExpired + (uint32_t)aq.alivePellets());
    }
    aq.render(cv);
  }
  CHECK_EQ(aq.stats().feedEvents, 6u);
  CHECK(aq.stats().pelletsEaten > 0);
  std::printf("        after 6 feeds: spawned=%u eaten=%u expired=%u left=%d\n",
              aq.stats().pelletsSpawned, aq.stats().pelletsEaten,
              aq.stats().pelletsExpired, aq.alivePellets());
}

// ---------------------------------------------------------------- main

int main() {
  std::printf("== KnockDetector ==\n");
  test_single_knock();
  test_bouncy_knock_merges();
  test_double_knock();
  test_triple_knock();
  test_too_many_knocks_discarded();
  test_resting_magnet_never_feeds();
  test_short_noise_ignored();
  test_cooldown();
  test_quiet_gap_splits_gesture();
  test_long_run_noise_is_silent();

  std::printf("== Aquarium ==\n");
  test_begin_is_deterministic();
  test_feed_spawns_pellets();
  test_fish_eat_pellets();
  test_uneaten_pellets_expire();
  test_fish_invariants_under_many_feeds();

  std::printf("\n===== %d passed, %d failed =====\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
