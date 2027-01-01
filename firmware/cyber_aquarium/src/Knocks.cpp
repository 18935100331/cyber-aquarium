#include "Knocks.h"

void KnockDetector::begin(const Config& c) {
  cfg_ = c;
  reset();
}

void KnockDetector::reset() {
  prevActive_ = false;
  pulseStartMs_ = 0;
  lastPulseEndMs_ = 0;
  pulsePeak_ = 0;
  knockCount_ = 0;
  gesturePeak_ = 0;
  haveEvent_ = false;
  lastEventMs_ = 0;
  eventsEmitted_ = 0;
  eventsRejected_ = 0;
}

bool KnockDetector::update(bool fieldActive, uint8_t strength, uint32_t nowMs,
                           KnockEvent& out) {
  // ---------- 1) 入磁 / 离磁边沿 ----------
  if (fieldActive && !prevActive_) {
    pulseStartMs_ = nowMs;
    pulsePeak_ = strength;
  } else if (fieldActive) {
    if (strength > pulsePeak_) pulsePeak_ = strength;
  } else if (prevActive_) {
    // 离磁：结算这一敲
    const uint32_t dur = nowMs - pulseStartMs_;
    if (dur >= cfg_.minPulseMs && dur <= cfg_.maxPulseMs) {
      if (knockCount_ == 0) {
        knockCount_ = 1;
        gesturePeak_ = pulsePeak_;
      } else if (pulseStartMs_ - lastPulseEndMs_ <= cfg_.mergeGapMs) {
        // 同一敲的机械抖动（弹跳）：只是同一敲的尾巴，不计数
        if (pulsePeak_ > gesturePeak_) gesturePeak_ = pulsePeak_;
      } else if (knockCount_ < cfg_.maxKnocks) {
        knockCount_++;
        if (pulsePeak_ > gesturePeak_) gesturePeak_ = pulsePeak_;
      } else if (knockCount_ < 255) {
        // 超过上限：继续累加，后面结算时整段丢弃
        knockCount_++;
      }
      lastPulseEndMs_ = nowMs;
    }
  }
  prevActive_ = fieldActive;

  // ---------- 2) 静默足够久 → 结算整段手势 ----------
  if (knockCount_ > 0 && !fieldActive && (nowMs - lastPulseEndMs_) >= cfg_.quietMs) {
    const uint8_t count = knockCount_;
    const uint8_t peak = gesturePeak_;
    knockCount_ = 0;
    gesturePeak_ = 0;

    const bool inRange = (count >= cfg_.minKnocks) && (count <= cfg_.maxKnocks);
    const bool cooled = (!haveEvent_) || ((nowMs - lastEventMs_) >= cfg_.cooldownMs);
    if (inRange && cooled) {
      out.count = count;
      out.strength = peak;
      out.atMs = nowMs;
      haveEvent_ = true;
      lastEventMs_ = nowMs;
      eventsEmitted_++;
      return true;
    }
    eventsRejected_++;
  }
  return false;
}
