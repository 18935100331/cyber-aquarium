# 赛博鱼缸 · 饲料敲击喂食

> 一块 ESP32-S3 N16R8 + 1.54“ ST7789 240×240 + SS49E 线性霍尔 + 一颗藏了磁铁的“饲料”小圆饼。
> 用“饲料”敲击鱼缸，鱼缸识别到这一敲，随即播放喂鱼动画：顶部撒料闪光 → 饲料颗粒落下 →
> 鱼群冲刺抢食 → 吃食火花与亮环 → 没吃完的颗粒沉底淡出。

![喂食动画预览（主机端渲染，与真机同一份引擎）](docs/preview.png)

演示动图：[`docs/feed_demo.gif`](docs/feed_demo.gif)（15fps，敲击前 1 秒到敲击后 11 秒）

- **“饲料”是一个专用物理组件**（3D 打印小圆饼 + Ø6×2mm 钕磁铁）：只有它靠近霍尔
  传感器才有磁场脉冲，手指、水杯、猫爪敲缸都不会误触发。
- **“敲击”不是按钮**：磁铁靠近→离开产生一个 10~60ms 的磁场脉冲；连续 1~4 敲会被合成
  一次手势，**敲得越多、越重，撒得越多**（8 / 12 / 16 / 20 颗，重敲再 +2）。
- 磁铁一直靠在缸边（>250ms）不算敲击；一次手势乱敲超过 4 下整段丢弃；冷却 1.5s。

---

## 1. 目录结构

```
cyber-aquarium/
├── README.md                     ← 你在这里
├── docs/
│   ├── FEEDING_DESIGN.md          敲击识别状态机 / 喂食动画时间线 / 调参速查
│   ├── feeder_puck.scad           “饲料”组件 OpenSCAD 模型（磁铁仓 + 颗粒凹点）
│   ├── preview.png                动画联系表（主机端渲染）
│   └── feed_demo.gif              喂食演示动图
├── firmware/cyber_aquarium/
│   ├── cyber_aquarium.ino         ESP32 入口：显示/霍尔/任务/渲染/串口命令
│   ├── config.h                   引脚与阈值
│   └── src/                       纯 C++ 核心（真机与 PC 模拟器共用）
│       ├── Knocks.h/.cpp          KnockDetector 敲击手势状态机
│       ├── Aquarium.h/.cpp        鱼群 boids + 饲料 + 喂食动画 + 渲染
│       ├── Raster.h/.cpp          RGB565 软件画布（抗锯齿）
│       ├── Rng.h                  确定性随机数
│       └── Vec2.h
└── sim/                           主机端测试与预览（不需要硬件）
    ├── run_tests.sh               一键：编译 + 单元测试 + 渲染预览
    ├── tests.cpp                  单元测试（敲击识别 + 鱼缸引擎）
    ├── preview.cpp                逐帧渲染 PPM
    └── make_preview.py            PPM → docs/preview.png + docs/feed_demo.gif
```

---

## 2. 物料清单

| 件 | 规格 | 备注 |
|---|---|---|
| 主控 | **ESP32-S3-WROOM-1 N16R8** 开发板（16MB Flash / 8MB OPI PSRAM） | ESP32-S3-DevKitC-1 N16R8 等均可 |
| 屏幕 | **1.54" ST7789 240×240 SPI 8 针模块**（GND VCC SCL SDA RES DC CS BLK） | 装进棱镜底座，屏幕朝上 |
| 棱镜 | 25.4 / 30mm 分光棱镜（50/50 分光膜） | 放在屏幕上方，画面即在棱镜中“悬浮” |
| 霍尔 | **SS49E 线性霍尔**（TO-92 或模块，3.3V 供电） | 模拟输出，静止 ≈ VCC/2 |
| 磁铁 | **Ø6×2mm 钕磁铁**（N35 即可） | 嵌在“饲料”组件底部 |
| 饲料组件 | 3D 打印 `docs/feeder_puck.scad`（Ø22mm 圆饼） | 或瓶盖 + 双面胶粘磁铁 |
| 线材 | 母对母杜邦线 8 根 + 1 根霍尔线 | 免焊接 |
| 供电 | USB-C 数据线（电脑或 5V 电源） | 调试走串口 |

---

## 3. 接线（ESP32-S3 DevKitC-1 / N16R8）

| ST7789 模块针脚 | ESP32-S3 GPIO | 说明 |
|---|---|---|
| GND | GND | |
| VCC | 3V3 | |
| SCL | **GPIO12** | SPI2 SCK |
| SDA | **GPIO11** | SPI2 MOSI |
| RES | **GPIO8** | 复位 |
| DC | **GPIO9** | 数据/命令 |
| CS | **GPIO10** | 片选 |
| BLK | **GPIO7** | 背光，程序置高点亮（3V3 直连也可） |

| 霍尔 SS49E | ESP32-S3 GPIO | 说明 |
|---|---|---|
| VCC | 3V3 | |
| GND | GND | |
| OUT | **GPIO4** | ADC1_CH3（ADC2 在 WiFi 下受限，故用 ADC1） |

- 板上的 **BOOT 键（GPIO0）** 被用作桌测入口：按下 = 模拟一次单敲喂食，不需要改线。
- 所有引脚集中在 `firmware/cyber_aquarium/config.h`，换板只改那里。
- **GPIO33~37 不可用**（N16R8 的 Octal PSRAM 占用），本方案未使用。

> 安装位置：把 SS49E 贴在棱镜底座内侧、屏幕边缘旁边“敲击位”（外壳上可以印/贴一个小鱼图标
> 提示用户敲这里）。磁铁要到霍尔**表面 10mm 以内**才能保证触发；霍尔敏感面是印字那一面
> （TO-92 平面朝磁铁）时信号最强。磁铁对屏幕无害，但别让多块磁铁同时靠近。

---

## 4. “饲料”组件

```openscad
// docs/feeder_puck.scad 的默认参数
disc_d = 22; disc_h = 6;      // Ø22mm 圆饼
pocket_d = 6.3; pocket_h = 2.3; // 底面磁铁仓：Ø6×2mm 钕磁铁 + 胶隙
```

1. 打印：PLA/PETG，0.2mm 层高，平放无需支撑。
2. 磁铁从底孔压入（可点一滴 502/UV 胶），底面贴一层薄胶带防脱。
3. 用法：**用磁铁面轻敲鱼缸底座上霍尔的位置**（靠近→离开 = 一敲）。
   - 敲 1 下：撒 8 颗；2 下 12 颗；3 下 16 颗；4 下 20 颗；重敲（strength>180）再 +2。
4. 没有打印机：塑料瓶盖 / 药片盒 + 双面胶粘磁铁，同样可用。

---

## 5. 固件：编译与烧录

环境：`arduino-cli` + **esp32 core 3.3.12** + **LovyanGFX 1.2.32**。

```bash
# 1) 装库（如未安装）
arduino-cli lib install "LovyanGFX"

# 2) 编译（ESP32-S3, 16MB Flash, OPI PSRAM, Huge APP 分区）
arduino-cli compile \
  --fqbn "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=huge_app,CDCOnBoot=default" \
  firmware/cyber_aquarium

# 3) 烧录（改成你的串口；用板载 USB 原生口时把 CDCOnBoot 改成 cdc）
arduino-cli upload -p COM5 \
  --fqbn "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=huge_app,CDCOnBoot=default" \
  firmware/cyber_aquarium
```

本次实测编译结果：**Flash 393,915 bytes（12%），静态 RAM 29,068 bytes（8%）**，帧缓冲
（240×240×2 = 115,200 bytes）运行时从内部 RAM 分配（不够自动回落 PSRAM）。

上电后串口（115200）会打印：

```
[cyber-aquarium] boot: feed-knock -> feeding animation
[hall] baseline=2047.6 (enter=140 exit=80)
[cyber-aquarium] ready. knock the tank with the feeder magnet (or press BOOT).
[feed] src=hall knocks=1 strength=196 -> alive=8 totalFeeds=1 (t=18342ms)
```

### 串口命令（115200）

| 指令 | 作用 |
|---|---|
| `f` | 模拟 1 敲喂食 |
| `F` | 模拟 3 敲喂食 |
| `c` | 重新校准霍尔基线（校准期间让饲料远离） |
| `d` | 开关霍尔调试输出（每 200ms 打印 base / raw / delta / active / strength / pending） |
| `i` | 打印统计（喂食次数、撒料/吃掉/过期数量、识别器计数） |

---

## 6. 首次上机怎么调霍尔阈值

1. 上电、让“饲料”远离鱼缸 → 自动校准 `baseline`。
2. 串口发 `d` 打开调试输出；用“饲料”敲一下鱼缸上霍尔的位置，看 `delta` 的峰值：
   - 峰值 **< 140**：把 `config.h` 的 `HALL_ENTER_DELTA` 降到峰值的一半左右，或换更强/更近的磁铁；
   - 平时噪声就让 `active=1`：提高 `HALL_ENTER_DELTA`。
3. 看到 `[feed] src=hall ...` 即可。若一次敲击被识别成多敲 → 加大 `mergeGapMs`；
   连敲两下被合成一下 → 减小 `mergeGapMs`。完整速查表见
   [`docs/FEEDING_DESIGN.md`](docs/FEEDING_DESIGN.md) 第 7 节。

---

## 7. 主机端单元测试与动画预览（无需硬件）

`sim/` 把与真机完全相同的核心代码（`Knocks.cpp` / `Aquarium.cpp` / `Raster.cpp`）用主机
C++17 编译器跑起来：

```bash
CXX=g++ bash sim/run_tests.sh     # Windows Git Bash：CXX=".../w64devkit/bin/g++.exe" bash sim/run_tests.sh
```

本次运行结果：

```
== KnockDetector ==          （10 个场景，全部通过）
== Aquarium ==
        pellets: spawned=8 eaten=8 expired=0 left=0
        after 6 feeds: spawned=80 eaten=80 expired=0 left=0
===== 1067 passed, 0 failed =====
== build & run preview ==
stats: feeds=1 spawned=14 eaten=14 expired=0 left=0
wrote docs/preview.png / docs/feed_demo.gif
```

测试覆盖：

- 敲击识别：单敲 / 弹跳合并 / 双击 / 三击 / 乱敲 6 下丢弃 / 磁铁贴缸 5 秒不触发 /
  1~3ms 毛刺忽略 / 冷却期 / 间隔 1 秒拆手势 / 60 秒随机噪声 0 误触；
- 鱼缸引擎：同随机种子画面逐像素一致、1/2/3/4 敲及重敲的撒料数量、撒料上限、
  鱼会吃掉饲料（10 秒内 8 颗全吃完）、空缸 14 秒后颗粒过期消失、
  多轮喂食下“撒下 = 吃掉 + 过期 + 存活”恒等式始终成立、渲染非空。

预览程序时间线（30fps）：0~1.5s 静止 → 第 45 帧触发 `triggerFeed(2, 215)`（12+2 颗）→
约 4 秒内 14 颗全部被吃掉 → 恢复群游。

---

## 8. 设计要点与参数速查

- **识别**：1kHz 采样霍尔 → 迟滞二值化 → `KnockDetector`（`quietMs 320` / `mergeGapMs 45` /
  `minPulseMs 4` / `maxPulseMs 250` / `cooldownMs 1500` / `maxKnocks 4`）→ 队列 → 主循环。
- **动画**：见 [`docs/FEEDING_DESIGN.md`](docs/FEEDING_DESIGN.md) 第 5 节时间线；引擎参数在
  `Aquarium::Config`（7 条鱼、gravity 78、pelletLifeS 14、feedWindowS 9）。
- **画面**：240×240 RGB565 全帧缓冲，纯黑背景（棱镜里=透明），软件光栅化带抗锯齿；
  吃食后鱼身亮环扩散 + 火花；沙床压得很暗只留一点点“缸底”提示。
- **性能**：渲染耗时估计 2~3ms/帧；40MHz SPI 推整屏 ≈ 23ms/帧，恰好落在 33ms（30FPS）预算内。
  若想更宽裕，可把 `LCD_SPI_HZ` 提到 60000000（多数 ST7789 模块可跑）。
- **棱镜镜像**：装了分光棱镜后画面可能左右反，改 `config.h` 的 `LCD_FLIP_X` / `LCD_FLIP_Y`。

---

## 9. 未验证项 / 下一步

- 本机没有实物硬件：固件已通过 arduino-cli 编译，核心逻辑/动画经主机端逐帧验证，
  但 **ST7789 的 invert / rgb_order / rotation / flip 需要上机按实际显示效果确认**
  （README 第 5、8 节给出了对应开关）。
- 霍尔阈值 `HALL_ENTER_DELTA=140` 是按 SS49E 灵敏度（~1.4mV/G）与 12bit ADC 估的起点，
  实际按第 6 节流程用 `d` 调试输出定标。
- 可扩展方向：按敲击数/力度做差异化动画（如重敲触发“大鱼跃起”）、双敲触发“惊鱼”
  反转（惊散 vs 聚食）、多块不同磁铁强度的“饲料”（不同鱼种）、Web/串口投喂端点。
