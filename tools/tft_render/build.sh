#!/usr/bin/env bash
# Builds the TFT renderer (README.md) with g++ against the LovyanGFX that PlatformIO fetched for the
# display firmware. The library and its font tables are compiled once and kept in build/.
#   bash tools/tft_render/build.sh        (then: tools/tft_render/build/render out_dir)
# SPDX-License-Identifier: MIT
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
FW="$REPO/firmware/display"
LIB="$FW/.pio/libdeps/cyd/LovyanGFX/src"
B="$HERE/build"
CXX="${CXX:-g++}"
CC="${CC:-gcc}"
if [ ! -d "$LIB" ]; then
    echo "LovyanGFX not found: run 'pio pkg install -d firmware/display' (or build the firmware) first" >&2
    exit 1
fi
mkdir -p "$B"
INC=(-I"$HERE/shim" -I"$FW/src" -I"$REPO/firmware/common" -I"$LIB")
DEF=(-DLGFX_SDL)

# LovyanGFX: its single translation unit without the SDL panel (no window is opened), the C
# decoders and the font tables.
if [ ! -f "$B/lgfx.a" ]; then
    grep -v 'Panel_sdl.inl' "$LIB/lgfx/v1/lgfx_v1.cpp" | sed 's|#include "|#include "lgfx/v1/|' > "$B/lgfx_host.cpp"
    "$CXX" -std=gnu++17 -O2 "${DEF[@]}" "${INC[@]}" -c "$B/lgfx_host.cpp" -o "$B/lgfx_host.o"
    objs=("$B/lgfx_host.o")
    for c in "$LIB"/lgfx/utility/*.c "$LIB"/lgfx/Fonts/efont/*.c "$LIB"/lgfx/Fonts/IPA/*.c; do
        o="$B/$(basename "$c" .c).o"
        "$CC" -O0 -I"$LIB" -c "$c" -o "$o"
        objs+=("$o")
    done
    ar rcs "$B/lgfx.a" "${objs[@]}"
fi

# The firmware's own code, unchanged, and the host side.
SRC=("$FW"/src/modes/*.cpp "$FW/src/settings.cpp" "$FW/src/timekeeper.cpp" "$FW/src/rtc_ds3231.cpp"
     "$HERE/host.cpp" "$HERE/render.cpp" "$HERE/sdl_stub.cpp")
"$CXX" -std=gnu++17 -O2 -Wall -Wno-unused-function "${DEF[@]}" "${INC[@]}" "${SRC[@]}" "$B/lgfx.a" -o "$B/render"
echo "built $B/render"
