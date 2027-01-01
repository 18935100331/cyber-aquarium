#!/usr/bin/env bash
# 在 PC 上编译并运行纯 C++ 核心（敲击识别 + 鱼缸引擎）的单元测试与动画预览。
# 需要任意 C++17 编译器：CXX=g++ sim/run_tests.sh
set -euo pipefail
cd "$(dirname "$0")"

CXX="${CXX:-g++}"
SRC="../firmware/cyber_aquarium/src"
FLAGS=(-std=c++17 -O2 -Wall -Wextra -Wpedantic)
CORE=("$SRC/Knocks.cpp" "$SRC/Aquarium.cpp" "$SRC/Raster.cpp")

mkdir -p out/frames

echo "== build & run tests =="
"$CXX" "${FLAGS[@]}" -I"$SRC" tests.cpp "${CORE[@]}" -o out/tests.exe
./out/tests.exe

echo
echo "== build & run preview =="
"$CXX" "${FLAGS[@]}" -I"$SRC" preview.cpp "${CORE[@]}" -o out/preview.exe
rm -f out/frames/*.ppm
./out/preview.exe out

if command -v python >/dev/null 2>&1; then
  echo
  echo "== render preview sheet / gif =="
  python make_preview.py
fi
