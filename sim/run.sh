#!/bin/sh
# Builds the simulator and renders every screen to sim/out-<lang>/ (sh sim/run.sh en|cs).
# Needs cmake, ninja, uv and LVGL 9.4 in sim/lvgl (git clone --depth 1 -b v9.4.0 https://github.com/lvgl/lvgl sim/lvgl).
cd "$(dirname "$0")"; l=${1:-en}; mkdir -p "build/raw-$l" "out-$l"
cmake -G Ninja -S . -B build -DCMAKE_BUILD_TYPE= >/dev/null && ninja -C build 2>&1 | grep -E "error|FAILED" -A4 | head -40
./build/sim "build/raw-$l" build/thumb.raw "$l" && uv run -q --with pillow --with numpy raw2png.py "build/raw-$l" "out-$l"
