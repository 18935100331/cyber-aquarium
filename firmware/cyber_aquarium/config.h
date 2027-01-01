#pragma once
// ============================================================
//  赛博鱼缸 · 饲料敲击喂食  —— 硬件配置
//  主控: ESP32-S3-WROOM-1 N16R8 (16MB Flash / 8MB OPI PSRAM)
//  屏幕: 1.54" ST7789 240x240 SPI（8 针模块：GND VCC SCL SDA RES DC CS BLK）
//  传感: SS49E 线性霍尔（模拟输出）
// ============================================================

// ---------------- 屏幕 ----------------
#define PIN_LCD_SCK   12
#define PIN_LCD_MOSI  11
#define PIN_LCD_CS    10
#define PIN_LCD_DC    9
#define PIN_LCD_RST   8
#define PIN_LCD_BLK   7
#define LCD_SPI_HZ    40000000

#define LCD_ROTATION  0   // 0..3，按屏幕装进外壳的方向调整
#define LCD_FLIP_X    0   // 装了分光棱镜后画面左右反了 → 改 1
#define LCD_FLIP_Y    0   // 上下反了 → 改 1

// ---------------- 霍尔传感器 SS49E ----------------
// 接线：VCC -> 3V3, GND -> GND, OUT -> GPIO4 (ADC1_CH3)
#define PIN_HALL              4
#define HALL_BASELINE_SAMPLES 256    // 上电校准采样数（期间请让“饲料”远离）
#define HALL_ENTER_DELTA      140    // 相对基线的偏移超过它 → 进入磁场（12bit，约 110mV）
#define HALL_EXIT_DELTA       80     // 低于它 → 离开磁场（迟滞，防抖）
#define HALL_FULL_SCALE       1800.0f  // 力度归一化上限（ADC counts）

// ---------------- 调试按键：BOOT(GPIO0) = 模拟一次喂食敲击 ----------------
#define PIN_TEST_FEED      0
#define TEST_FEED_ENABLED  1

// ---------------- 动画 ----------------
#define TARGET_FPS         30
