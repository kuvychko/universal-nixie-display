// SPDX-License-Identifier: MIT
#include "ui.h"

#include <Arduino.h>
#include <math.h>
#include <string.h>

#include "pins.h"
#include "scpi.h"
#include "settings.h"
#include "touch.h"

namespace ui {

namespace {

// ---------------------------------------------------------------- display driver (nanovolt-divider)

class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_ILI9341 panel_;
    lgfx::Bus_SPI bus_;
    lgfx::Light_PWM light_;

public:
    LGFX()
    {
        {
            auto cfg = bus_.config();
            cfg.spi_host = SPI2_HOST; // HSPI
            cfg.spi_mode = 0;
            cfg.freq_write = 40000000;
            cfg.freq_read = 16000000;
            cfg.spi_3wire = false;
            cfg.use_lock = true;
            cfg.dma_channel = SPI_DMA_CH_AUTO;
            cfg.pin_sclk = pins::TFT_SCK;
            cfg.pin_mosi = pins::TFT_MOSI;
            cfg.pin_miso = pins::TFT_MISO;
            cfg.pin_dc = pins::TFT_DC;
            bus_.config(cfg);
            panel_.setBus(&bus_);
        }
        {
            auto cfg = panel_.config();
            cfg.pin_cs = pins::TFT_CS;
            cfg.pin_rst = -1;
            cfg.pin_busy = -1;
            cfg.panel_width = 240;
            cfg.panel_height = 320;
            cfg.readable = true;
            cfg.invert = false;
            cfg.rgb_order = false;
            cfg.bus_shared = false;
            panel_.config(cfg);
        }
        {
            auto cfg = light_.config();
            cfg.pin_bl = pins::TFT_BL;
            cfg.invert = false;
            cfg.freq = 12000;
            cfg.pwm_channel = 7;
            light_.config(cfg);
            panel_.setLight(&light_);
        }
        setPanel(&panel_);
    }
};

LGFX lcd;
// While the menu is open, the modes keep running but draw here: a 1 x 1 sprite that throws it away.
LGFX_Sprite g_sink(&lcd);
bool g_hold = false;

// The chrome (bar, tabs, menu, calibration) always draws on the screen itself.
void chromeText(const char *s, int x, int y, uint16_t fg, uint16_t bg, const lgfx::IFont *font, textdatum_t datum)
{
    lcd.setFont(font);
    lcd.setTextColor(fg, bg);
    lcd.setTextDatum(datum);
    lcd.drawString(s, x, y);
}

// Rotation 3: landscape turned 180 degrees from the module's usual way, as the module sits on the
// front plate (user, 2026-11-28; nanovolt-divider uses the same). The touch calibration key and
// the default mapping follow it (settings.cpp, touch.cpp).
constexpr int ROTATION = 3;

char g_barTitle[24] = "";
char g_barClock[24] = "";
uint16_t g_barColors[8] = {};
char g_barLabels[8][8] = {};
int g_barN = -1;
bool g_calRequested = false;

// ---------------------------------------------------------------- touch calibration (nanovolt-divider)

bool waitTap(int16_t &rx, int16_t &ry, uint32_t timeoutMs)
{
    const uint32_t start = millis();
    while (touch::pressed()) { // wait for release of any earlier touch
        if (millis() - start > timeoutMs) {
            return false;
        }
        delay(10);
    }
    long sx = 0, sy = 0;
    int n = 0;
    while (millis() - start < timeoutMs) {
        int16_t x, y;
        if (touch::readRaw(x, y)) {
            sx += x, sy += y, n++;
            if (n >= 16) {
                break;
            }
        } else if (n) {
            n = 0, sx = sy = 0; // bounced: start the average again
        }
        delay(10);
    }
    if (n < 16) {
        return false;
    }
    rx = sx / n, ry = sy / n;
    while (touch::pressed()) {
        delay(10);
    }
    return true;
}

void crosshair(int x, int y, uint16_t c)
{
    lcd.drawFastHLine(x - 10, y, 21, c);
    lcd.drawFastVLine(x, y - 10, 21, c);
    lcd.drawCircle(x, y, 4, c);
}

// Blocks for up to 30 s per point. The controllers' master-loss timers run out meanwhile (5 s),
// which is the safe outcome: HV off on both. The app brings them back afterwards.
void runTouchCal()
{
    static const int16_t PX[3] = {20, 300, 20}, PY[3] = {20, 20, 220};
    int16_t rx[3], ry[3];
    lcd.fillScreen(C_BG);
    chromeText("Touch calibration", W / 2, 100, C_TEXT, C_BG, &fonts::Font4, middle_center);
    chromeText("tap each cross with a stylus", W / 2, 130, C_DIM, C_BG, &fonts::Font2, middle_center);
    for (int i = 0; i < 3; i++) {
        crosshair(PX[i], PY[i], C_WARN);
        if (!waitTap(rx[i], ry[i], 30000)) {
            scpi::pushError(-200, "Execution error;touch calibration timed out");
            return;
        }
        crosshair(PX[i], PY[i], C_BG);
    }
    settings::TouchCal c;
    // Moving along screen X (point 0 -> 1): whichever raw channel changes more is the X axis.
    c.swapXY = abs(ry[1] - ry[0]) > abs(rx[1] - rx[0]);
    const float a0 = c.swapXY ? ry[0] : rx[0], a1 = c.swapXY ? ry[1] : rx[1];
    const float b0 = c.swapXY ? rx[0] : ry[0], b2 = c.swapXY ? rx[2] : ry[2];
    const float ax = (a1 - a0) / (PX[1] - PX[0]); // raw per pixel along X
    const float by = (b2 - b0) / (PY[2] - PY[0]);
    if (fabsf(ax) < 1 || fabsf(by) < 1) {
        scpi::pushError(-200, "Execution error;touch calibration inconsistent");
        return;
    }
    c.x0 = lroundf(a0 - ax * PX[0]);
    c.x1 = lroundf(a0 + ax * (W - 1 - PX[0]));
    c.y0 = lroundf(b0 - by * PY[0]);
    c.y1 = lroundf(b0 + by * (H - 1 - PY[0]));
    c.valid = true;
    settings::get().touch = c;
    if (!settings::save()) {
        scpi::pushError(-200, "Execution error;NVS write failed");
    }
}

} // namespace

lgfx::LovyanGFX &gfx() { return g_hold ? (lgfx::LovyanGFX &)g_sink : (lgfx::LovyanGFX &)lcd; }

void hold(bool on) { g_hold = on; }

void begin()
{
    touch::begin();
    lcd.init();
    lcd.setRotation(ROTATION);
    lcd.setBrightness(255); // until app applies the saved Screen bright
    lcd.fillScreen(C_BG);
    g_sink.setColorDepth(16);
    g_sink.createSprite(1, 1);
    // Hold the screen at power-up to calibrate touch (or send DIAG:TOUC:CAL). Never forced.
    if (touch::pressed()) {
        runTouchCal();
        lcd.fillScreen(C_BG);
    }
}

void text(const char *s, int x, int y, uint16_t fg, uint16_t bg, const lgfx::IFont *font, textdatum_t datum)
{
    auto &g = gfx();
    g.setFont(font);
    g.setTextColor(fg, bg);
    g.setTextDatum(datum);
    g.drawString(s, x, y);
}

void clearArea() { gfx().fillRect(0, AREA_Y, W, AREA_H, C_BG); }

void bar(const char *title, const char *clock, const Indicator *ind, int n)
{
    bool same = g_barN == n && !strcmp(g_barTitle, title) && !strcmp(g_barClock, clock);
    for (int i = 0; same && i < n; i++) {
        same = g_barColors[i] == ind[i].color && !strncmp(g_barLabels[i], ind[i].label, 7);
    }
    if (same) {
        return;
    }
    strlcpy(g_barTitle, title, sizeof(g_barTitle));
    strlcpy(g_barClock, clock, sizeof(g_barClock));
    g_barN = n;
    lcd.fillRect(0, 0, W, BAR_H, C_BAR);
    chromeText(title, 4, BAR_H / 2, C_TEXT, C_BAR, &fonts::Font2, middle_left);
    int x = W - 2;
    for (int i = 0; i < n && i < 8; i++) {
        g_barColors[i] = ind[i].color;
        strlcpy(g_barLabels[i], ind[i].label, sizeof(g_barLabels[i]));
        if (!ind[i].color) {
            continue;
        }
        lcd.setFont(&fonts::Font0);
        int w = lcd.textWidth(ind[i].label) + 6;
        x -= w;
        lcd.fillRoundRect(x, 3, w, 14, 3, ind[i].color);
        chromeText(ind[i].label, x + w / 2, BAR_H / 2, C_BG, ind[i].color, &fonts::Font0, middle_center);
        x -= 3;
    }
    // The clock at x 110, or further left when the indicators reach it (all six shown, in REMOTE,
    // whose title is short).
    lcd.setFont(&fonts::Font2);
    int cx = x - 4 - lcd.textWidth(clock);
    chromeText(clock, cx < 110 ? cx : 110, BAR_H / 2, C_DIM, C_BAR, &fonts::Font2, middle_left);
}

void buttons(const char *const *labels, int n)
{
    const int w = W / n;
    for (int i = 0; i < n; i++) {
        lcd.fillRect(i * w, TAB_Y, w, TAB_H, C_BG);
        lcd.fillRoundRect(i * w + 2, TAB_Y + 3, w - 4, TAB_H - 5, 4, C_BTN);
        chromeText(labels[i], i * w + w / 2, TAB_Y + TAB_H / 2 + 1, C_TEXT, C_BTN, &fonts::Font2, middle_center);
    }
}

int tabAt(int16_t x, int16_t y, int n)
{
    if (y < TAB_Y || x < 0 || x >= W) {
        return -1;
    }
    return x / (W / n);
}

namespace {
constexpr int MENU_X = 40, MENU_W = W - 80;
int rowHeight(int n) { return n * 22 + 8 <= AREA_H ? 22 : (AREA_H - 8) / n; }
int menuTop(int n) { return AREA_Y + (AREA_H - (n * rowHeight(n) + 8)) / 2; }
} // namespace

void menu(const char *const *items, int n, int selected, const char *valueOfSelected)
{
    const int rowH = rowHeight(n), x = MENU_X, w = MENU_W;
    const int h = n * rowH + 8, y = menuTop(n);
    lcd.fillRoundRect(x, y, w, h, 6, C_BAR);
    lcd.drawRoundRect(x, y, w, h, 6, C_DIM);
    for (int i = 0; i < n; i++) {
        int ry = y + 4 + i * rowH;
        uint16_t bg = i == selected ? C_ACCENT : C_BAR;
        lcd.fillRect(x + 4, ry, w - 8, rowH - 2, bg);
        // Text without a background box: Font2's box is 16 px, taller than a row in a long list.
        lcd.setFont(&fonts::Font2);
        lcd.setTextColor(C_TEXT);
        lcd.setTextDatum(middle_left);
        lcd.drawString(items[i], x + 12, ry + rowH / 2);
        if (i == selected && valueOfSelected) {
            lcd.setTextDatum(middle_right);
            lcd.drawString(valueOfSelected, x + w - 12, ry + rowH / 2);
        }
    }
}

int menuRowAt(int16_t x, int16_t y, int n)
{
    const int rowH = rowHeight(n), top = menuTop(n) + 4;
    if (x < MENU_X || x >= MENU_X + MENU_W || y < top || y >= top + n * rowH) {
        return -1;
    }
    return (y - top) / rowH;
}

void backlight(uint8_t level) { lcd.setBrightness(level); }

void requestTouchCal() { g_calRequested = true; }

void runPendingTouchCal()
{
    if (g_calRequested) {
        g_calRequested = false;
        runTouchCal();
        lcd.fillScreen(C_BG);
        g_barN = -1;
    }
}

void printTouch(Print &out)
{
    int16_t rx, ry, sx, sy;
    if (!touch::readRaw(rx, ry) || !touch::read(sx, sy)) {
        out.print("0");
        return;
    }
    char b[64];
    snprintf(b, sizeof(b), "1,%d,%d,%d,%d", rx, ry, sx, sy);
    out.print(b);
}

} // namespace ui
