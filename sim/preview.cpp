// 赛博鱼缸 · 主机端动画预览
// 用与真机完全相同的引擎渲染一串 PPM 帧，交给 sim/make_preview.py 拼成
// 联系表 PNG（doc/preview.png）与 GIF（sim/out/feed_demo.gif）。
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "Aquarium.h"

static bool writePPM(const std::string& path, const uint16_t* fb, int w, int h) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return false;
  std::fprintf(f, "P6\n%d %d\n255\n", w, h);
  std::vector<uint8_t> row((size_t)w * 3);
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      const uint16_t c = fb[(size_t)y * (size_t)w + (size_t)x];
      row[(size_t)x * 3 + 0] = (uint8_t)(((c >> 11) & 0x1F) * 255 / 31);
      row[(size_t)x * 3 + 1] = (uint8_t)(((c >> 5) & 0x3F) * 255 / 63);
      row[(size_t)x * 3 + 2] = (uint8_t)((c & 0x1F) * 255 / 31);
    }
    std::fwrite(row.data(), 1, row.size(), f);
  }
  std::fclose(f);
  return true;
}

int main(int argc, char** argv) {
  const std::string outdir = argc > 1 ? argv[1] : "out";
  const std::string framedir = outdir + "/frames";

  Aquarium aq;
  aq.begin(0xC0FFEE11u, Aquarium::Config{});

  std::vector<uint16_t> fb((size_t)Aquarium::W * Aquarium::H);
  Canvas cv(fb.data(), Aquarium::W, Aquarium::H);

  const float dt = 1.0f / 30.0f;
  const int fps = 30;
  const int feedFrame = 45;    // 1.5s 时“饲料敲击”到达
  const int totalFrames = 450; // 共 15s

  std::printf("frames -> %s\n", framedir.c_str());
  for (int f = 0; f < totalFrames; ++f) {
    if (f == feedFrame) {
      aq.triggerFeed(2, 215, (uint32_t)(f * 1000 / fps));
      std::printf("[frame %d] triggerFeed(knocks=2, strength=215)\n", f);
    }
    aq.update(dt, (uint32_t)(f * 1000 / fps));
    aq.render(cv);

    char name[64];
    std::snprintf(name, sizeof(name), "/f_%04d.ppm", f);
    if (!writePPM(framedir + name, fb.data(), Aquarium::W, Aquarium::H)) {
      std::fprintf(stderr, "failed to write %s\n", (framedir + name).c_str());
      return 1;
    }
    if (f == feedFrame + 1 || f == feedFrame + 8 || f == feedFrame + 20 ||
        f == feedFrame + 45 || f == feedFrame + 120) {
      const auto& st = aq.stats();
      std::printf("  f=%d left=%d eaten=%u feeding=%.1fs\n", f, aq.alivePellets(),
                  st.pelletsEaten, aq.feedingLeft());
    }
  }

  const auto& st = aq.stats();
  std::printf("stats: feeds=%u spawned=%u eaten=%u expired=%u left=%d\n", st.feedEvents,
              st.pelletsSpawned, st.pelletsEaten, st.pelletsExpired, aq.alivePellets());
  // 给 make_preview.py 用的元数据
  FILE* meta = std::fopen((outdir + "/meta.txt").c_str(), "w");
  if (meta) {
    std::fprintf(meta, "feed_frame=%d\nfps=%d\ntotal=%d\n", feedFrame, fps, totalFrames);
    std::fclose(meta);
  }
  return 0;
}
