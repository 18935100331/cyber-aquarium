#pragma once
// 把 1kHz 的“霍尔是否在磁场中”采样流，判决成一次“饲料敲击”手势。
// 纯 C++，不依赖 Arduino，PC 上可跑单元测试。
//
// 一敲的信号长这样（饲料里的磁铁靠近 → 离开）：
//        ┌───┐          ┌───┐
//        │   │          │   │
//   ─────┘   └──────────┘   └─────
//   机械抖动造成的多次入磁，在 mergeGapMs 内会被合并成同一敲；
//   最后一次入磁之后静默 quietMs，才判定“一次完整的敲击手势”。
//
// 特意不触发的两种情况：
//   · 磁铁一直放在鱼缸旁边（脉宽 > maxPulseMs）→ 不算敲击，不会无限喂食
//   · 磁铁乱晃（一次手势里敲击次数 > maxKnocks）→ 丢弃
#include <cstdint>

struct KnockEvent {
  uint8_t count = 0;      // 这次手势包含几敲（1..maxKnocks）
  uint8_t strength = 0;   // 峰值磁场强度，0..255
  uint32_t atMs = 0;      // 判定（手势结束）的时刻
};

class KnockDetector {
 public:
  struct Config {
    uint32_t quietMs = 320;     // 最后一敲之后静默多久，判定手势结束
    uint32_t mergeGapMs = 45;   // 两次入磁间隔 ≤ 它，视为同一敲的机械抖动
    uint32_t minPulseMs = 4;    // 比它短的脉冲当噪声
    uint32_t maxPulseMs = 250;  // 比它长的当“磁铁放着不走了”，不算敲击
    uint32_t cooldownMs = 1500; // 两次喂食事件之间的最小间隔
    uint8_t minKnocks = 1;      // 少于它不算
    uint8_t maxKnocks = 4;      // 多于它当乱挥，丢弃
  };

  KnockDetector() = default;
  explicit KnockDetector(const Config& c) { begin(c); }

  void begin(const Config& c);
  void reset();

  // 每 1ms 调一次。
  //   fieldActive : 霍尔此刻是否处在磁场里（采样端已做迟滞）
  //   strength    : 当前强度 0..255
  //   nowMs       : 毫秒时间戳
  // 返回 true 时 out 为本次手势。
  bool update(bool fieldActive, uint8_t strength, uint32_t nowMs, KnockEvent& out);

  const Config& config() const { return cfg_; }
  void setConfig(const Config& c) { begin(c); }

  // 供调试 / 测试观察
  uint8_t pendingKnocks() const { return knockCount_; }
  uint32_t lastEventMs() const { return lastEventMs_; }
  uint32_t eventsEmitted() const { return eventsEmitted_; }
  uint32_t eventsRejected() const { return eventsRejected_; }

 private:
  Config cfg_{};
  bool prevActive_ = false;
  uint32_t pulseStartMs_ = 0;
  uint32_t lastPulseEndMs_ = 0;
  uint8_t pulsePeak_ = 0;
  uint8_t knockCount_ = 0;
  uint8_t gesturePeak_ = 0;
  bool haveEvent_ = false;
  uint32_t lastEventMs_ = 0;
  uint32_t eventsEmitted_ = 0;
  uint32_t eventsRejected_ = 0;
};
