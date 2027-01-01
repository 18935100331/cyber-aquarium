// ============================================================
//  赛博鱼缸 · “饲料敲击 → 喂鱼动画”
//  主控: ESP32-S3 N16R8  屏幕: ST7789 240x240  传感: SS49E 线性霍尔
//
//  数据流：
//    SS49E 磁场采样(1kHz, 独立任务) → KnockDetector 敲击手势识别
//      → 喂食事件队列 → Aquarium.triggerFeed() → 撒料 / 鱼群冲刺 / 吃食特效
//      → 240x240 RGB565 帧缓冲 → LovyanGFX → ST7789
//
//  串口命令（115200）：
//    f  模拟 1 敲喂食      F  模拟 3 敲喂食
//    c  重新校准霍尔基线   d  开关霍尔调试输出
//    i  打印统计
// ============================================================
#include <Arduino.h>
#include <LovyanGFX.hpp>
#include <esp_heap_caps.h>

#include "config.h"
#include "src/Aquarium.h"
#include "src/Knocks.h"

// ------------------------------------------------------------------ 显示驱动
class LGFX : public lgfx::LGFX_Device {
 public:
  LGFX() {
    {
      auto c = _bus.config();
      c.spi_host    = SPI2_HOST;
      c.spi_mode    = 0;
      c.freq_write  = LCD_SPI_HZ;
      c.freq_read   = 16000000;
      c.spi_3wire   = false;
      c.use_lock    = true;
      c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk    = PIN_LCD_SCK;
      c.pin_mosi    = PIN_LCD_MOSI;
      c.pin_miso    = -1;
      c.pin_dc      = PIN_LCD_DC;
      _bus.config(c);
      _panel.setBus(&_bus);
    }
    {
      auto c = _panel.config();
      c.pin_cs      = PIN_LCD_CS;
      c.pin_rst     = PIN_LCD_RST;
      c.pin_busy    = -1;
      c.panel_width = 240;
      c.panel_height = 240;
      c.memory_width = 240;
      c.memory_height = 240;
      c.offset_x    = 0;
      c.offset_y    = 0;
      c.offset_rotation = 0;
      c.readable    = false;
      c.invert      = true;   // 常见 1.54" IPS ST7789 模块需要反色；发白/发灰改 false
      c.rgb_order   = false;  // 红蓝互换改 true
      c.dlen_16bit  = false;
      c.bus_shared  = false;
      _panel.config(c);
    }
    setPanel(&_panel);
  }

 private:
  lgfx::Bus_SPI _bus;
  lgfx::Panel_ST7789 _panel;
};

// ------------------------------------------------------------------ 全局对象
static LGFX tft;
static uint16_t* g_fb = nullptr;
static Aquarium g_aquarium;
static KnockDetector g_knock;
static QueueHandle_t g_feedQueue = nullptr;
static bool g_debug = false;
static uint32_t g_lastDebugMs = 0;
static uint32_t g_lastFrameMs = 0;
static uint32_t g_nextFrameMs = 0;

// ------------------------------------------------------------------ 霍尔传感器
// SS49E：静止输出 ≈ VCC/2；磁铁靠近时电压按场强线性偏移。
// 这里把“偏移量”二值化成“是否在磁场里”，用迟滞防抖；偏移峰值归一化成 strength。
struct HallSensor {
  int16_t  pin = PIN_HALL;
  float    baseline = 2048.0f;
  float    filtered = 2048.0f;
  float    lastRaw = 2048.0f;
  bool     primed = false;
  bool     active = false;
  uint16_t peakDelta = 0;
  uint8_t  strength = 0;

  void calibrate() {
    uint32_t sum = 0;
    for (int i = 0; i < HALL_BASELINE_SAMPLES; ++i) {
      sum += (uint32_t)analogRead(pin);
      delayMicroseconds(400);
    }
    baseline = (float)sum / (float)HALL_BASELINE_SAMPLES;
    filtered = baseline;
    lastRaw = baseline;
    primed = false;
    active = false;
    peakDelta = 0;
    strength = 0;
  }

  void begin() {
    pinMode(pin, INPUT);
    analogReadResolution(12);
    analogSetPinAttenuation(pin, ADC_11db);
    calibrate();
  }

  // 以 1 kHz 调用
  void sample() {
    const float raw = (float)analogRead(pin);
    lastRaw = raw;
    if (!primed) {
      filtered = raw;
      primed = true;
    }
    filtered = filtered * 0.55f + raw * 0.45f;  // 轻低通滤波
    const float delta = fabsf(filtered - baseline);

    if (!active) {
      // 空闲时基线缓慢跟随温漂（秒级时间常数）
      baseline += (filtered - baseline) * 0.0006f;
      if (delta > (float)HALL_ENTER_DELTA) {
        active = true;
        peakDelta = (uint16_t)delta;
      }
      strength = 0;
    } else {
      if (delta > (float)peakDelta) peakDelta = (uint16_t)delta;
      if (delta < (float)HALL_EXIT_DELTA) {
        active = false;
        strength = 0;
      } else {
        float s = (float)peakDelta * (255.0f / HALL_FULL_SCALE);
        strength = (uint8_t)constrain((int)(s + 0.5f), 0, 255);
      }
    }
  }
};

static HallSensor g_hall;

// 霍尔采样任务：固定在 core 0，每 1ms 采样一次并喂给敲击状态机。
// 与刷屏解耦，SPI 推送阻塞 20ms 也不会漏掉敲击脉冲。
static void hallTask(void* arg) {
  (void)arg;
  TickType_t lastWake = xTaskGetTickCount();
  for (;;) {
    g_hall.sample();
    KnockEvent ev;
    if (g_knock.update(g_hall.active, g_hall.strength, (uint32_t)millis(), ev)) {
      if (g_feedQueue) xQueueSend(g_feedQueue, &ev, 0);
    }
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(1));
  }
}

// ------------------------------------------------------------------ 喂食入口
static void handleFeed(uint8_t knocks, uint8_t strength, const char* src) {
  g_aquarium.triggerFeed(knocks, strength, (uint32_t)millis());
  Serial.printf("[feed] src=%s knocks=%u strength=%u -> alive=%d totalFeeds=%lu (t=%lums)\n",
                src, (unsigned)knocks, (unsigned)strength, g_aquarium.alivePellets(),
                (unsigned long)g_aquarium.stats().feedEvents, (unsigned long)millis());
}

static void printStats() {
  const auto& st = g_aquarium.stats();
  Serial.printf(
      "[stats] feeds=%lu spawned=%lu eaten=%lu expired=%lu alive=%d\n"
      "        knock: emitted=%lu rejected=%lu | hall: baseline=%.1f raw=%.1f active=%d "
      "strength=%u\n",
      (unsigned long)st.feedEvents, (unsigned long)st.pelletsSpawned,
      (unsigned long)st.pelletsEaten, (unsigned long)st.pelletsExpired,
      g_aquarium.alivePellets(), (unsigned long)g_knock.eventsEmitted(),
      (unsigned long)g_knock.eventsRejected(), g_hall.baseline, g_hall.lastRaw,
      (int)g_hall.active, (unsigned)g_hall.strength);
}

static void handleSerial() {
  while (Serial.available() > 0) {
    const int c = Serial.read();
    switch (c) {
      case 'f':
        handleFeed(1, 128, "serial");
        break;
      case 'F':
        handleFeed(3, 220, "serial");
        break;
      case 'c':
        g_hall.calibrate();
        Serial.printf("[hall] calibrated baseline=%.1f\n", g_hall.baseline);
        break;
      case 'd':
        g_debug = !g_debug;
        Serial.printf("[dbg] hall debug %s\n", g_debug ? "on" : "off");
        break;
      case 'i':
        printStats();
        break;
      default:
        break;
    }
  }
}

// ------------------------------------------------------------------ setup
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("[cyber-aquarium] boot: feed-knock -> feeding animation");

  // 背光
  pinMode(PIN_LCD_BLK, OUTPUT);
  digitalWrite(PIN_LCD_BLK, HIGH);

  // 屏幕
  tft.init();
  tft.setRotation(LCD_ROTATION);
  tft.fillScreen(0x0000);

  // 帧缓冲：优先内部 RAM（LovyanGFX 推送更快），不够再用 PSRAM
  const size_t fbBytes = (size_t)Aquarium::W * (size_t)Aquarium::H * sizeof(uint16_t);
  g_fb = (uint16_t*)heap_caps_malloc(fbBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!g_fb) g_fb = (uint16_t*)heap_caps_malloc(fbBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!g_fb) {
    Serial.println("[fatal] framebuffer allocation failed");
    while (true) delay(1000);
  }

  // 引擎 / 识别器 / 队列
  g_aquarium.begin((uint32_t)(esp_random() | 1u));
  g_knock.begin(KnockDetector::Config{});
  g_feedQueue = xQueueCreate(8, sizeof(KnockEvent));

  // 霍尔
  g_hall.begin();
  Serial.printf("[hall] baseline=%.1f (enter=%d exit=%d)\n", g_hall.baseline,
                HALL_ENTER_DELTA, HALL_EXIT_DELTA);

#if TEST_FEED_ENABLED
  pinMode(PIN_TEST_FEED, INPUT_PULLUP);
#endif

  // 采样任务钉在 core 0，主循环（渲染）跑在 core 1
  xTaskCreatePinnedToCore(hallTask, "hall", 4096, nullptr, 4, nullptr, 0);

  const uint32_t now = millis();
  g_lastFrameMs = now;
  g_nextFrameMs = now;

  // 先渲染一帧，避免上电黑屏等首帧
  {
    Canvas cv(g_fb, Aquarium::W, Aquarium::H, LCD_FLIP_X != 0, LCD_FLIP_Y != 0);
    g_aquarium.render(cv);
    tft.startWrite();
    tft.pushImage(0, 0, Aquarium::W, Aquarium::H, g_fb);
    tft.endWrite();
  }
  Serial.println("[cyber-aquarium] ready. knock the tank with the feeder magnet (or press BOOT).");
}

// ------------------------------------------------------------------ loop
void loop() {
  // 1) 喂食事件（来自霍尔敲击识别）
  KnockEvent ev;
  while (g_feedQueue && xQueueReceive(g_feedQueue, &ev, 0) == pdTRUE) {
    handleFeed(ev.count, ev.strength, "hall");
  }

  // 2) BOOT 键：无饲料组件时的桌测入口（按下 = 模拟一敲）
#if TEST_FEED_ENABLED
  static bool prevBtn = false;
  static uint32_t lastPressMs = 0;
  const bool btn = (digitalRead(PIN_TEST_FEED) == LOW);
  if (btn && !prevBtn && (millis() - lastPressMs > 350)) {
    lastPressMs = millis();
    handleFeed(1, 128, "button");
  }
  prevBtn = btn;
#endif

  // 3) 串口命令 + 调试输出
  handleSerial();
  if (g_debug && (uint32_t)(millis() - g_lastDebugMs) >= 200) {
    g_lastDebugMs = millis();
    Serial.printf("[hall] base=%.1f raw=%.1f delta=%.1f active=%d str=%u pending=%u\n",
                  g_hall.baseline, g_hall.lastRaw, fabsf(g_hall.lastRaw - g_hall.baseline),
                  (int)g_hall.active, (unsigned)g_hall.strength,
                  (unsigned)g_knock.pendingKnocks());
  }

  // 4) 推进动画
  const uint32_t nowMs = millis();
  uint32_t dtMs = nowMs - g_lastFrameMs;
  g_lastFrameMs = nowMs;
  if (dtMs > 100) dtMs = 100;
  g_aquarium.update((float)dtMs * 0.001f, nowMs);

  // 5) 渲染并推屏
  Canvas cv(g_fb, Aquarium::W, Aquarium::H, LCD_FLIP_X != 0, LCD_FLIP_Y != 0);
  g_aquarium.render(cv);
  tft.startWrite();
  tft.pushImage(0, 0, Aquarium::W, Aquarium::H, g_fb);
  tft.endWrite();

  // 6) 30 FPS 帧率控制
  g_nextFrameMs += (1000u / TARGET_FPS);
  const int32_t waitMs = (int32_t)(g_nextFrameMs - millis());
  if (waitMs > 0) {
    delay((uint32_t)waitMs);
  } else if (waitMs < -100) {
    g_nextFrameMs = millis();  // 落后太多就重新对齐
  }
}
