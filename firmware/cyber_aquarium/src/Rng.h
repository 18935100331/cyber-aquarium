#pragma once
// xorshift32 伪随机数：确定、可复现（模拟器与真机行为可对比）
#include <cstdint>

struct Rng {
  uint32_t s = 0x9E3779B9u;

  Rng() = default;
  explicit Rng(uint32_t seed) : s(seed ? seed : 0x9E3779B9u) {}

  uint32_t next() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  }

  // [0, 1)
  float unit() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }

  // [a, b)
  float range(float a, float b) { return a + (b - a) * unit(); }

  // [a, b] 整数
  int rangeInt(int a, int b) {
    if (b <= a) return a;
    return a + (int)(next() % (uint32_t)(b - a + 1));
  }
};
