// TFT (320 x 240 landscape, ILI9341 via LovyanGFX) and the screen chrome: a status bar at the top,
// the content area the modes draw into, and the mode tabs at the bottom. The display driver
// configuration is nanovolt-divider's (same module).
// SPDX-License-Identifier: MIT
#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <Print.h>

namespace ui {

constexpr int W = 320, H = 240;
constexpr int BAR_H = 20;
constexpr int TAB_H = 28;
constexpr int AREA_Y = BAR_H, AREA_H = H - BAR_H - TAB_H; // content area: y 20-211
constexpr int TAB_Y = H - TAB_H;

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b)
{
    return uint16_t((r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3);
}
constexpr uint16_t C_BG = rgb(0, 0, 0);
constexpr uint16_t C_BAR = rgb(28, 32, 40);
constexpr uint16_t C_TEXT = rgb(235, 235, 235);
constexpr uint16_t C_DIM = rgb(120, 125, 135);
constexpr uint16_t C_GRID = rgb(40, 44, 52);
constexpr uint16_t C_OK = rgb(60, 200, 90);
constexpr uint16_t C_BAD = rgb(230, 70, 60);
constexpr uint16_t C_WARN = rgb(240, 170, 30);
constexpr uint16_t C_NIXIE = rgb(255, 140, 40);  // neon orange
constexpr uint16_t C_ACCENT = rgb(40, 120, 200);
constexpr uint16_t C_BTN = rgb(45, 55, 75);

lgfx::LovyanGFX &gfx();  // the screen, or a sink while the menu holds it
void hold(bool on);       // on: mode drawing is thrown away (the menu is over the content area)

void begin(); // runs the touch calibration if the screen is held at boot
void text(const char *s, int x, int y, uint16_t fg, uint16_t bg, const lgfx::IFont *font, textdatum_t datum);
void clearArea();

// Status bar: title on the left, then indicators drawn right to left. Redrawn when changed.
struct Indicator {
    const char *label;
    uint16_t color; // 0 = not shown
};
void bar(const char *title, const char *clock, const Indicator *ind, int n);

// The bottom bar: n equal buttons. tabAt is its hit test (-1 if not on the bar).
void buttons(const char *const *labels, int n);
int tabAt(int16_t x, int16_t y, int n);

// A list menu over the content area. Rows shrink to fit n; menuRowAt is the tap hit test (-1 off
// the menu).
void menu(const char *const *items, int n, int selected, const char *valueOfSelected);
int menuRowAt(int16_t x, int16_t y, int n);

void backlight(uint8_t level); // TFT backlight, 0-255

// Touch: calibration and the DIAG:TOUCh? report.
void requestTouchCal();
void runPendingTouchCal();
void printTouch(Print &out);

} // namespace ui
