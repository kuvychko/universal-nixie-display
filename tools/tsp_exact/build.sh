#!/usr/bin/env bash
# Builds dump (README.md): the display firmware's 2-opt and Lin-Kernighan, compiled on a PC against
# the TFT renderer's host shim. Needs tools/tft_render/build.sh to have run once (for lgfx.a).
#   bash tools/tsp_exact/build.sh        (then: tools/tsp_exact/build/dump out_dir)
# SPDX-License-Identifier: MIT
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
FW="$REPO/firmware/display"
TR="$REPO/tools/tft_render"
LIB="$FW/.pio/libdeps/cyd/LovyanGFX/src"
CXX="${CXX:-g++}"
if [ ! -f "$TR/build/lgfx.a" ]; then
    echo "run tools/tft_render/build.sh first" >&2
    exit 1
fi
mkdir -p "$HERE/build"
SRC=()
for f in "$FW"/src/modes/*.cpp; do [ "$(basename "$f")" = tsp.cpp ] || SRC+=("$f"); done  # dump.cpp includes tsp.cpp
SRC+=("$FW/src/settings.cpp" "$FW/src/timekeeper.cpp" "$FW/src/rtc_ds3231.cpp" "$TR/host.cpp" "$TR/sdl_stub.cpp")
"$CXX" -std=gnu++17 -O2 -Wno-unused-function -DLGFX_SDL -I"$TR/shim" -I"$FW/src" -I"$REPO/firmware/common" -I"$LIB" \
    "$HERE/dump.cpp" "${SRC[@]}" "$TR/build/lgfx.a" -o "$HERE/build/dump"
echo "built $HERE/build/dump"
