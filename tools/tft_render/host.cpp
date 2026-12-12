// The host side of the TFT renderer: what the display firmware's modes call outside themselves.
//
// The modes (firmware/display/src/modes/), the timekeeper, the RTC driver and the settings are
// compiled unchanged from the firmware. This file stands in for the rest:
// * the simulated clock (millis, micros), a seeded random source, and a DS3231 on Wire;
// * ui:: drawing into an LGFX_Sprite instead of the panel. text(), clearArea(), bar() and
//   buttons() are copies of firmware/display/src/ui.cpp, so the chrome matches the screen;
// * app:: recording what the mode would send to the tubes, instead of sending it;
// * nixc:: frame helpers, copies of firmware/display/src/nixie_client.cpp.
// SPDX-License-Identifier: MIT
#include "host.h"

#include <Wire.h>
#include <esp_random.h>

#include "app.h"
#include "netsync.h"
#include "nixie_client.h"
#include "ui.h"

// ---------------------------------------------------------------- simulated time and randomness

namespace host {

uint64_t g_us = 0;
uint32_t g_rtcBase = 0;    // RTC time at millis() == g_rtcBaseMs
uint32_t g_rtcBaseMs = 0;
uint64_t g_rng = 0x9E3779B97F4A7C15ull;

LGFX_Sprite g_screen;
TubeState g_tubes;

void advanceMs(uint32_t ms) { g_us += (uint64_t)ms * 1000; }
void setRtc(uint32_t utc)
{
    g_rtcBase = utc;
    g_rtcBaseMs = millis();
}
void seed(uint64_t s) { g_rng = s ? s : 1; }
lgfx::LGFX_Sprite &screen() { return g_screen; }
const TubeState &tubes() { return g_tubes; }

void begin()
{
    g_screen.setColorDepth(16);
    g_screen.createSprite(ui::W, ui::H);
    g_screen.fillScreen(ui::C_BG);
}

} // namespace host

uint32_t millis() { return (uint32_t)(host::g_us / 1000); }
uint32_t micros() { return (uint32_t)host::g_us; }

uint32_t esp_random()
{
    // xorshift64*
    uint64_t &x = host::g_rng;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    return (uint32_t)((x * 0x2545F4914F6CDD1Dull) >> 32);
}
long random(long hi) { return hi > 0 ? (long)(esp_random() % (uint32_t)hi) : 0; }
long random(long lo, long hi) { return hi > lo ? lo + random(hi - lo) : lo; }

size_t strlcpy(char *dst, const char *src, size_t n)
{
    size_t len = strlen(src);
    if (n) {
        size_t c = len < n - 1 ? len : n - 1;
        memcpy(dst, src, c);
        dst[c] = 0;
    }
    return len;
}

// ---------------------------------------------------------------- a DS3231 on Wire

TwoWire Wire;

namespace {

uint8_t bin2bcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
int bcd2bin(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }

void rtcRegs(uint8_t r[19])
{
    memset(r, 0, 19);
    uint32_t t = host::g_rtcBase + (millis() - host::g_rtcBaseMs) / 1000;
    civil::Time c = civil::fromUnix(t);
    r[0] = bin2bcd(c.second);
    r[1] = bin2bcd(c.minute);
    r[2] = bin2bcd(c.hour);
    r[3] = c.weekday + 1;
    r[4] = bin2bcd(c.day);
    r[5] = bin2bcd(c.month);
    r[6] = bin2bcd(c.year - 2000);
    r[15] = 0x00;                 // OSF clear: the time is trusted
    r[17] = 23, r[18] = 1 << 6;   // 23.25 C
}

} // namespace

void TwoWire::beginTransmission(uint8_t addr)
{
    addr_ = addr;
    txLen_ = 0;
}

size_t TwoWire::write(uint8_t b)
{
    if (txLen_ < sizeof tx_) {
        tx_[txLen_++] = b;
    }
    return 1;
}

uint8_t TwoWire::endTransmission(bool)
{
    if (addr_ != rtc::ADDRESS) {
        return 2; // NACK: nothing else on this bus
    }
    if (txLen_ >= 1) {
        reg_ = tx_[0];
    }
    if (txLen_ >= 8 && reg_ == 0) { // a time write
        int y = 2000 + bcd2bin(tx_[7]);
        host::g_rtcBase = civil::toUnix(y, bcd2bin(tx_[6]), bcd2bin(tx_[5]), bcd2bin(tx_[3]),
                                        bcd2bin(tx_[2]), bcd2bin(tx_[1]));
        host::g_rtcBaseMs = millis();
    }
    return 0;
}

uint8_t TwoWire::requestFrom(uint8_t addr, uint8_t n)
{
    if (addr != rtc::ADDRESS) {
        return 0;
    }
    n_ = n;
    pos_ = 0;
    return n;
}

int TwoWire::available() { return n_ - pos_; }

int TwoWire::read()
{
    if (pos_ >= n_) {
        return -1;
    }
    uint8_t r[19];
    rtcRegs(r);
    uint8_t reg = reg_ + pos_++;
    return reg < sizeof r ? r[reg] : 0;
}

// ---------------------------------------------------------------- ui (copies of ui.cpp)

namespace ui {

namespace {
void chromeText(const char *s, int x, int y, uint16_t fg, uint16_t bg, const lgfx::IFont *font, textdatum_t datum)
{
    auto &lcd = host::g_screen;
    lcd.setFont(font);
    lcd.setTextColor(fg, bg);
    lcd.setTextDatum(datum);
    lcd.drawString(s, x, y);
}
} // namespace

lgfx::LovyanGFX &gfx() { return host::g_screen; }
void hold(bool) {}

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
    auto &lcd = host::g_screen;
    lcd.fillRect(0, 0, W, BAR_H, C_BAR);
    chromeText(title, 4, BAR_H / 2, C_TEXT, C_BAR, &fonts::Font2, middle_left);
    int x = W - 2;
    for (int i = 0; i < n && i < 8; i++) {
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
    auto &lcd = host::g_screen;
    const int w = W / n;
    for (int i = 0; i < n; i++) {
        lcd.fillRect(i * w, TAB_Y, w, TAB_H, C_BG);
        lcd.fillRoundRect(i * w + 2, TAB_Y + 3, w - 4, TAB_H - 5, 4, C_BTN);
        chromeText(labels[i], i * w + w / 2, TAB_Y + TAB_H / 2 + 1, C_TEXT, C_BTN, &fonts::Font2, middle_center);
    }
}

} // namespace ui

// ---------------------------------------------------------------- nixc (copies of nixie_client.cpp)

namespace nixc {

bool Frame::operator==(const Frame &o) const
{
    return memcmp(digit, o.digit, sizeof(digit)) == 0 && points == o.points;
}

Frame blankFrame()
{
    Frame f;
    memset(f.digit, nix::DIGIT_DARK, sizeof(f.digit));
    f.points = 0;
    return f;
}

bool numberFrame(uint32_t v, Frame &f)
{
    if (v > 999999) {
        return false;
    }
    Frame g = blankFrame();
    for (int t = nix::TUBES - 1; t >= 0; t--) {
        g.digit[t] = v % 10;
        v /= 10;
        if (v == 0) {
            break;
        }
    }
    g.points = f.points;
    f = g;
    return true;
}

} // namespace nixc

// ---------------------------------------------------------------- app: record, do not send

namespace app {

float ringPos(float rad) // a copy of app.cpp
{
    float turns = rad / (2 * (float)M_PI);
    float p = DEK_BOTTOM + (DEK_CW ? -turns : turns) * 10;
    p = fmodf(p, 10.0f);
    return p < 0 ? p + 10 : p;
}

void show(const nixc::Frame &f)
{
    char *s = host::g_tubes.nixie;
    int k = 0;
    for (int t = 0; t < nix::TUBES; t++) {
        if (f.points & nix::pointLeft(t + 1)) {
            s[k++] = '.';
        }
        s[k++] = f.digit[t] == nix::DIGIT_DARK ? ' ' : (char)('0' + f.digit[t]);
        if (f.points & nix::pointRight(t + 1)) {
            s[k++] = '.';
        }
    }
    s[k] = 0;
}

void dekGauge(float c) { snprintf(host::g_tubes.dekatron, sizeof host::g_tubes.dekatron, "gauge %.2f", c); }
void dekWedge(float a, float b, uint16_t)
{
    snprintf(host::g_tubes.dekatron, sizeof host::g_tubes.dekatron, "wedge %.2f-%.2f", a, b);
}
void dekEye(uint8_t centre, float hw, uint16_t)
{
    snprintf(host::g_tubes.dekatron, sizeof host::g_tubes.dekatron, "eye %u half-width %.2f", centre, hw);
}
void dekSpin(uint16_t, uint16_t, uint16_t, uint8_t turns)
{
    snprintf(host::g_tubes.dekatron, sizeof host::g_tubes.dekatron, "spin %u", turns);
}
void dekMoveTo(uint8_t k, uint8_t) { snprintf(host::g_tubes.dekatron, sizeof host::g_tubes.dekatron, "cathode %u", k); }
void dekStep(int16_t n) { snprintf(host::g_tubes.dekatron, sizeof host::g_tubes.dekatron, "step %d", n); }
void dekStop() {}
bool dekReady() { return true; }

} // namespace app

// ---------------------------------------------------------------- netsync: no network set

// As on the display until SYST:WIFI: no network, nothing measured. RENDER_FAKE_NTP=1 makes up a
// network and a drift history of 30 daily measurements instead (RENDER_FAKE_NTP=n: n of them, up to
// DRIFT_N), to check the layout of the Clock mode's NTP lines and its
// drift view. Those numbers are invented: never publish media rendered with it.
namespace netsync {

bool fake() { return getenv("RENDER_FAKE_NTP") != nullptr; }

bool configured() { return fake(); }
bool busy() { return false; }

// A month of daily syncs, newest first, ms the clock was ahead of NTP after a day; one way out.
const int32_t DELTA[] = {121, 140, 96, 133, 151, 118, 102, 160, 137, 125, 88, 143, 129, 110, 147,
                         131, 99, 122, 138, 116, 154, 127, 105, 134, 262, 119, 141, 108, 126, 136};
constexpr int NDELTA = (int)(sizeof(DELTA) / sizeof(DELTA[0]));

int fakeN()
{
    const char *e = getenv("RENDER_FAKE_NTP");
    int n = e ? atoi(e) : 0;
    return n <= 1 ? NDELTA : n > DRIFT_N ? DRIFT_N : n;
}
int fakeAll() { return fakeN() + 9; } // some rolled off the history already
// Past the table, the same values in another order and a little off, so a long history is not a
// visible repeat.
int32_t fakeDelta(int i) { return i < NDELTA ? DELTA[i] : DELTA[(i * 7) % NDELTA] + (i * 37) % 23 - 11; }
Drift g_fake[DRIFT_N];

Info info()
{
    Info n = {N_IDLE, fake() ? NR_OK : NR_NONE, 0, INT32_MIN, INT8_MIN, M_NONE, 0, 0};
    if (fake()) {
        n.lastSyncUtc = 1795846500; // 2026-11-28 06:15 UTC
        n.lastDeltaMs = 120;
        n.rssi = -61;
        n.measure = M_SHORT; // to check the layout of the note
        n.baseSrc = 3;
        n.baseAgeS = 9 * 3600 + 1800;
    }
    return n;
}

const Drift *drift(int &n)
{
    n = fake() ? fakeN() : 0;
    for (int i = 0; i < n; i++) {
        g_fake[i] = {1795846500u - 86400u * i, fakeDelta(i), 86400u, (int16_t)(2150 + 10 * (i % 4))};
    }
    return g_fake;
}

bool driftSaved() { return true; }

DriftStats driftStats()
{
    DriftStats s = {};
    if (!fake()) {
        return s;
    }
    for (int i = fakeAll() - 1; i >= 0; i--) {
        float x = fakeDelta(i) * 1000.0f / 86400;
        if (!s.n) {
            s.sinceUtc = 1795846500u - 86400u * i;
        } else {
            s.mrSum += fabsf(x - s.last);
        }
        s.n++;
        float d = x - s.mean;
        s.mean += d / s.n;
        s.m2 += d * (x - s.mean);
        s.last = x;
    }
    return s;
}

} // namespace netsync
