// SPDX-License-Identifier: MIT
#include "app.h"

#include <Arduino.h>
#include <math.h>
#include <string.h>

#include "dekatron_client.h"
#include "modes.h"
#include "netsync.h"
#include "scpi.h"
#include "settings.h"
#include "timekeeper.h"
#include "touch.h"
#include "ui.h"

namespace app {

namespace {

// Proposals, to be confirmed on the assembled display (README, "Clock and windows").
constexpr uint32_t HV_ON_RETRY_MS = 3000;     // Nixie HV_ON refused or lost: try again after
constexpr uint32_t LIGHT_RETRY_MS = 15000;    // dekatron LIGHT: strike and home take seconds
constexpr int LIGHT_TRIES = 5;                // then stop until the mode changes
constexpr uint32_t FRAME_MIN_MS = 40;         // at most 25 frames/s on the bus
constexpr uint32_t FRAME_RETRY_MS = 1000;     // after a refused frame
constexpr uint32_t STATUS_FRESH_MS = 500;     // a status older than this is "no contact"
constexpr uint32_t WINDOW_DARK_WAIT_MS = 1000;    // both converters off before EN goes high
constexpr uint32_t WINDOW_DARK_LIMIT_MS = 10000;  // give up if they do not report off
constexpr uint32_t WINDOW_RX_LIMIT_MS = 10 * 60 * 1000UL; // SYNC, menu, boot: ~4 attempts of 134 s (p. 6)
constexpr uint32_t WINDOW_NIX_POLL_MS = 2000; // slow polling while receiving
constexpr uint32_t WINDOW_DEK_POLL_MS = 5000;
constexpr uint32_t BOOT_SYNC_DELAY_MS = 30000; // time unknown at boot: one window after this
constexpr uint32_t NIGHTLY_RETRY_MS = 60000;   // a nightly window that failed to run: start again after
constexpr uint32_t STREAM_MIN_MS = 50;        // streamed dekatron effects: at most 20 updates/s
constexpr uint32_t ONESHOT_RETRY_MS = 1000;   // a one-shot effect (swing) re-sent at most this often
constexpr uint8_t SLEEP_BACKLIGHT = 30;       // proposal: dim, still readable at night
                                              // (or the Screen bright setting, if lower)
constexpr uint8_t TFT_BRIGHT_MIN = 8, TFT_BRIGHT_STEP = 8; // as the Nixie brightness
constexpr uint32_t EXERCISE_READY_LIMIT_MS = 120000; // asleep: give the strike and home this long
constexpr uint32_t NTP_BOOT_DELAY_MS = 5000;  // no network sync before this after boot
constexpr uint32_t NTP_RETRY_MS = 10 * 60 * 1000UL; // a failed network sync: try again after
constexpr int NTP_TRIES_PER_DAY = 6;

const char *const PRESET_NAMES[P_COUNT] = {"CLOCK",    "COLLATZ", "PRIMES", "KAPREKAR", "PI",
                                           "LOGISTIC", "DIGPI",   "DIGE",   "PENDULUM", "DPENDULUM", "BASES",
                                           "SIMPLEX",  "ANNEAL",  "TSP"};
const char *const MODE_ITEMS[P_COUNT + 1] = {"Clock",        "Collatz",      "Primes",       "Kaprekar",
                                             "Monte Carlo pi", "Logistic map", "Digits of pi", "Digits of e",
                                             "Pendulum",     "Double pendulum", "Bases",        "Simplex method",
                                             "Annealing",    "Travelling salesman", "Back"};
const char *const BAR_LABELS[5] = {"-", "<", "Menu", ">", "+"};

enum MenuItem { MI_MODE = 0, MI_SPEED, MI_BRIGHT, MI_TFT, MI_SLEEP, MI_NIGHT, MI_WWVB, MI_NTP, MI_CLEAR, MI_CLOSE, MI_COUNT };
const char *const MENU_ITEMS[MI_COUNT] = {"Mode", "Speed", "Nixie bright", "Screen bright", "Sleep after", "Night dark", "Sync WWVB now",
                                          "Sync network now", "Clear faults",
                                          "Close"};
const uint8_t SLEEP_CHOICES[] = {0, 5, 15, 30, 60};
constexpr int NSLEEP = sizeof(SLEEP_CHOICES);

Mode *const MODES[P_COUNT] = {&clockMode(),    &collatzMode(),  &primesMode(),   &kaprekarMode(),
                              &piMode(),       &logisticMode(), &digitsPiMode(), &digitsEMode(),
                              &pendulumMode(), &doublePendulumMode(), &basesMode(),
                              &simplexMode(),  &annealMode(),   &tspMode()};

bool g_remote = false;
Preset g_preset = P_CLOCK;
Mode *g_mode = nullptr;
bool g_needDraw = true;

bool g_menuOpen = false;
int g_menuLevel = 0;      // 0 the main menu, 1 the mode list
int g_menuSel = 0;
bool g_adjusting = false; // Nixie bright, Screen bright or Sleep after: turns change the value
constexpr uint32_t LONG_PUSH_MS = 600; // a knob push or Menu touch held this long: the speed screen
bool g_knobDown = false, g_knobLong = false; // a knob push in progress, and whether it went long
uint32_t g_knobMs = 0;
bool g_menuTouchDown = false; // the Menu button held: a tap on release, the speed screen if long
uint32_t g_menuTouchMs = 0;

bool g_asleep = false;
int g_nightWas = -1;     // night() on the last PRESET pass; -1 not yet known
uint32_t g_lastInputMs = 0;
uint32_t g_sleepDrawMs = 0;
bool g_exercisePending = false; // due at the nightly time; asleep, the tube is lit just for it
bool g_exerciseRunning = false;
uint32_t g_exerciseMs = 0;

// The streamed dekatron effect last sent (op and payload), so a repeat is not sent again.
uint8_t g_streamOp = 0;
uint8_t g_streamData[8];
uint32_t g_streamMs = 0;
uint32_t g_oneshotMs = 0;

bool g_haveEnc = false;
int16_t g_encLast = 0;
uint8_t g_pressLast = 0;
uint32_t g_nixUptime = 0;
uint16_t g_nixBoots = 0;
bool g_touchWasDown = false;

nixc::Frame g_want;
nixc::Frame g_sent;
bool g_sentValid = false;
uint32_t g_frameMs = 0;
uint32_t g_frameRetryMs = 0;
uint32_t g_hvTryMs = 0;
uint32_t g_brightTryMs = 0;
uint32_t g_lightTryMs = 0;
int g_lightTries = 0;

WwvbInfo g_w = {W_IDLE, 0, 0, INT32_MIN, nix::WS_IDLE, 0};
uint32_t g_wPhaseMs = 0;
int32_t g_wwvbDay = -1;     // the night (local day of the window's start) that is done: received,
                            // cancelled, or run to the end time
bool g_wNightly = false;    // this window runs to the nightly end time, not the 10 min limit
int32_t g_wNight = -1;      // the night the running nightly window belongs to
uint32_t g_nightlyNextMs = 0; // no nightly start before this (retry after a failed window)
int32_t g_exerciseDay = -1;
bool g_bootSyncDone = false;
int32_t g_ntpDay = INT32_MIN; // the sync day g_ntpTries counts
int g_ntpTries = 0;
uint32_t g_ntpNextMs = 0;     // no scheduled network sync before this (retry after a failure)

uint32_t g_barMs = 0;
uint32_t g_remoteDrawMs = 0;

bool nixStatus(nix::Status &s) { return nixc::lastStatus(&s) && nixc::client().fresh(STATUS_FRESH_MS); }
bool dekStatus(dek::Status &s) { return dekc::lastStatus(&s) && dekc::client().fresh(STATUS_FRESH_MS); }

bool windowActive() { return g_w.phase != W_IDLE; }

// TFT backlight for the current state. Off, not dimmed, while the ES100 receives: the 12 kHz PWM
// has its 5th harmonic at 60 kHz, strongest at the night level (30/255). Duty 0 holds IO21 low and
// the AO3402 off (CYD schematic): no switching.
void applyBacklight()
{
    const uint8_t awake = settings::get().tftBright;
    ui::backlight(g_w.phase == W_RECEIVING ? 0
                  : g_asleep                ? (awake < SLEEP_BACKLIGHT ? awake : SLEEP_BACKLIGHT)
                                            : awake);
}

void report(const char *who, int r)
{
    if (r == 0) {
        return;
    }
    char b[72];
    snprintf(b, sizeof(b), "Execution error;%s %s", who, ctl::resultName(r));
    scpi::pushError(r < 0 ? -240 : -200, b);
}

// ---------------------------------------------------------------- menu

// Level 0 the main menu, 1 the mode list, 2 the speed screen.
int menuCount() { return g_menuLevel == 2 ? 2 : g_menuLevel ? P_COUNT + 1 : MI_COUNT; }
const char *const SPEED_ITEMS[2] = {"Speed", "Done"};

bool hasSpeed() { return g_mode && g_mode->speedCount() > 0; }

// The content area cleared under the menu (ui::gfx() is a sink while the menu holds the screen).
void clearUnderMenu()
{
    ui::hold(false);
    ui::clearArea();
    ui::hold(true);
}

void openSpeed()
{
    bool fromMenu = g_menuOpen; // a taller menu level is there: clear it first
    g_menuOpen = true;
    g_menuLevel = 2;
    g_adjusting = false;
    g_menuSel = 0;
    ui::hold(true);
    if (fromMenu) {
        clearUnderMenu();
    }
}

// The running mode's speed into the settings, under that mode's own preset (in enterMode g_preset
// already names the next one); saved when the speed screen closes or with the next save.
void keepSpeed()
{
    if (!hasSpeed()) {
        return;
    }
    for (int p = 0; p < P_COUNT && p < (int)sizeof(settings::get().speed); p++) {
        if (MODES[p] == g_mode) {
            settings::get().speed[p] = (uint8_t)g_mode->speedIndex();
        }
    }
}

void openMenu()
{
    g_menuOpen = true;
    g_menuLevel = 0;
    g_adjusting = false;
    ui::hold(true); // the mode keeps running, but its drawing would land on the menu
    g_menuSel = g_remote ? (int)MI_CLOSE : (int)MI_MODE;
}

void leaveAdjust()
{
    if (!g_adjusting) {
        return;
    }
    g_adjusting = false;
    if (g_menuSel == MI_BRIGHT) {
        setBrightness(settings::get().brightness);
    } else if (g_menuSel == MI_TFT) {
        setTftBrightness(settings::get().tftBright);
    } else {
        setSleepMinutes(settings::get().sleepMin);
    }
}

void closeMenu()
{
    leaveAdjust();
    if (g_menuLevel == 2) {
        keepSpeed();
        if (!settings::save()) {
            scpi::pushError(-200, "Execution error;NVS write failed");
        }
    }
    g_menuOpen = false;
    ui::hold(false);
    g_needDraw = true; // the mode repaints its whole area
}

// "nix 12V, dek vin", or "none".
void faultText(char *b, size_t n)
{
    static const char *nf[] = {"none", "HV", "12V", "chain"};                  // hv_over, sw12_low, chain
    static const char *df[] = {"none", "vin", "EN", "HV", "strike", "index"}; // short: fits the menu row
    nix::Status s;
    dek::Status d;
    int k = 0;
    b[0] = 0;
    if (nixc::lastStatus(&s) && s.fault) {
        k += snprintf(b + k, n - k, "nix %s", s.fault < 4 ? nf[s.fault] : "?");
    }
    if (dekc::lastStatus(&d) && d.fault) {
        snprintf(b + k, n - k, "%sdek %s", k ? ", " : "", d.fault < 6 ? df[d.fault] : "?");
    }
    if (!b[0]) {
        snprintf(b, n, "none");
    }
}

void drawMenu()
{
    char v[40];
    const char *val = nullptr;
    if (g_menuLevel == 2) {
        char t[16];
        g_mode->speedLabel(g_mode->speedIndex(), t, sizeof(t));
        snprintf(v, sizeof(v), "< %s >", t);
        ui::menu(SPEED_ITEMS, 2, 0, v);
        return;
    }
    if (g_menuLevel == 1) {
        val = g_menuSel == g_preset ? "now" : nullptr;
        ui::menu(MODE_ITEMS, P_COUNT + 1, g_menuSel, val);
        return;
    }
    switch (g_menuSel) {
    case MI_MODE:
        val = MODE_ITEMS[g_preset];
        break;
    case MI_SPEED:
        if (hasSpeed()) {
            g_mode->speedLabel(g_mode->speedIndex(), v, sizeof(v));
            val = v;
        } else {
            val = "none here";
        }
        break;
    case MI_BRIGHT:
        snprintf(v, sizeof(v), g_adjusting ? "< %u >" : "%u", settings::get().brightness);
        val = v;
        break;
    case MI_TFT:
        snprintf(v, sizeof(v), g_adjusting ? "< %u >" : "%u", settings::get().tftBright);
        val = v;
        break;
    case MI_SLEEP: {
        uint8_t m = settings::get().sleepMin;
        char t[12];
        if (m) {
            snprintf(t, sizeof(t), "%u min", m);
        } else {
            snprintf(t, sizeof(t), "never");
        }
        snprintf(v, sizeof(v), g_adjusting ? "< %s >" : "%s", t);
        val = v;
        break;
    }
    case MI_NIGHT: {
        const settings::Settings &s = settings::get();
        if (s.nightOn) {
            snprintf(v, sizeof(v), "%02u:%02u-%02u:%02u", s.nightStartMin / 60, s.nightStartMin % 60,
                     s.nightEndMin / 60, s.nightEndMin % 60);
        } else {
            snprintf(v, sizeof(v), "off");
        }
        val = v;
        break;
    }
    case MI_CLEAR:
        faultText(v, sizeof(v));
        val = v;
        break;
    default:
        break;
    }
    ui::menu(MENU_ITEMS, MI_COUNT, g_menuSel, val);
}

void menuActivate(int item)
{
    if (g_menuLevel == 2) { // either row: done
        closeMenu();
        return;
    }
    if (g_menuLevel == 1) {
        if (item < P_COUNT) {
            closeMenu();
            setPreset((Preset)item);
        } else {
            g_menuLevel = 0;
            g_menuSel = MI_MODE;
            clearUnderMenu(); // the mode list is taller than the main menu
            drawMenu();
        }
        return;
    }
    switch (item) {
    case MI_MODE:
        g_menuLevel = 1;
        g_menuSel = g_preset;
        drawMenu();
        break;
    case MI_SPEED:
        if (hasSpeed() && !g_remote) {
            openSpeed();
            drawMenu();
        }
        break;
    case MI_BRIGHT:
    case MI_TFT:
    case MI_SLEEP:
        if (g_adjusting) {
            leaveAdjust();
        } else {
            g_adjusting = true;
        }
        drawMenu();
        break;
    case MI_NIGHT: { // on / off; the hours are set over SCPI (SYST:NIGHt)
        const settings::Settings &s = settings::get();
        setNight(!s.nightOn, s.nightStartMin, s.nightEndMin);
        drawMenu();
        break;
    }
    case MI_CLEAR:
        closeMenu();
        clearFaults();
        break;
    case MI_WWVB:
        closeMenu();
        if (!wwvbSync()) {
            scpi::pushError(-200, "Execution error;WWVB: no receiver or window running");
        }
        break;
    case MI_NTP:
        closeMenu();
        if (!ntpSync()) {
            scpi::pushError(-200, "Execution error;NTP: no network set, low RAM, or a sync running");
        }
        break;
    default:
        closeMenu();
        break;
    }
}

// ---------------------------------------------------------------- inputs

void onPush()
{
    if (windowActive()) {
        wwvbCancel();
        return;
    }
    if (!g_menuOpen) {
        openMenu();
        drawMenu();
    } else {
        menuActivate(g_menuSel);
    }
}

// A long push: the speed screen, where the mode has a speed; otherwise a push.
void onLongPush()
{
    if (!g_menuOpen && !g_remote && !windowActive() && hasSpeed()) {
        openSpeed();
        drawMenu();
    } else {
        onPush();
    }
}

void onTurn(int d)
{
    if (g_menuOpen) {
        if (g_menuLevel == 2) {
            int n = g_mode->speedCount(), i = g_mode->speedIndex() + d;
            g_mode->setSpeed(i < 0 ? 0 : i >= n ? n - 1 : i);
        } else if (g_adjusting && g_menuSel == MI_BRIGHT) {
            int b = settings::get().brightness + 8 * d; // a UI step, then held within 8-255
            settings::get().brightness = b < nix::BRIGHTNESS_MIN ? nix::BRIGHTNESS_MIN : b > 255 ? 255 : b;
            g_brightTryMs = millis() - HV_ON_RETRY_MS; // sent on the next pass; saved on leaving
        } else if (g_adjusting && g_menuSel == MI_TFT) {
            int b = settings::get().tftBright + TFT_BRIGHT_STEP * d; // seen at once; saved on leaving
            settings::get().tftBright = b < TFT_BRIGHT_MIN ? TFT_BRIGHT_MIN : b > 255 ? 255 : b;
            applyBacklight();
        } else if (g_adjusting) {
            int i = 0;
            while (i < NSLEEP - 1 && SLEEP_CHOICES[i] != settings::get().sleepMin) {
                i++;
            }
            i = i + d < 0 ? 0 : i + d >= NSLEEP ? NSLEEP - 1 : i + d;
            settings::get().sleepMin = SLEEP_CHOICES[i]; // saved on leaving
        } else {
            int n = menuCount();
            g_menuSel = ((g_menuSel + d) % n + n) % n;
        }
        drawMenu();
    } else if (!g_remote && !windowActive()) {
        g_mode->onEncoder(d);
    }
}

void stepMode(int d)
{
    if (g_menuOpen) {
        closeMenu();
    }
    setPreset((Preset)(((int)g_preset + d + P_COUNT) % P_COUNT));
}

// Any knob or touch input restarts the idle clock; the first input of a sleeping display only wakes it.
bool inputWakes()
{
    g_lastInputMs = millis();
    if (g_asleep) {
        wake();
        return true;
    }
    return false;
}

void readEncoder()
{
    nix::Status s;
    if (!nixc::lastStatus(&s)) {
        return;
    }
    // A controller restart resets its counters: take a new baseline, and the frame it holds is gone.
    if (!g_haveEnc || s.boot_count != g_nixBoots || s.uptime_ms < g_nixUptime) {
        g_haveEnc = true;
        g_encLast = s.enc_count;
        g_pressLast = s.enc_presses;
        g_nixBoots = s.boot_count;
        g_sentValid = false;
    }
    g_nixUptime = s.uptime_ms;
    int16_t d = (int16_t)(s.enc_count - g_encLast);
    uint8_t p = (uint8_t)(s.enc_presses - g_pressLast);
    g_encLast = s.enc_count;
    g_pressLast = s.enc_presses;
    bool held = s.enc_button;
    uint32_t now = millis();
    if ((d || p) && inputWakes()) {
        g_knobDown = false; // the push that woke it does nothing else, however long it is held
        return;
    }
    if (d) {
        onTurn(d);
    }
    // A push acts when it ends: short on release, long once held LONG_PUSH_MS (the status is read
    // every 100 ms). Presses that began and ended between two reads are short.
    if (p) {
        if (g_knobDown && !g_knobLong) {
            onPush(); // the one held at the last read has since ended
        }
        g_knobDown = false;
        for (uint8_t i = 0; i + (held ? 1 : 0) < p && i < 4; i++) {
            onPush();
        }
        if (held) {
            g_knobDown = true;
            g_knobLong = false;
            g_knobMs = now;
        }
    } else if (g_knobDown && !held) {
        if (!g_knobLong) {
            onPush();
        }
        g_knobDown = false;
    }
    if (g_knobDown && held && !g_knobLong && now - g_knobMs >= LONG_PUSH_MS) {
        g_knobLong = true;
        g_lastInputMs = now;
        onLongPush();
    }
}

// Bottom bar: -  <  Menu  >  +  (a knob detent down, the previous mode, the knob's push, the next
// mode, a detent up).
void onBar(int b)
{
    switch (b) {
    case 0: onTurn(-1); break;
    case 1: stepMode(-1); break;
    case 2: onPush(); break;
    case 3: stepMode(1); break;
    default: onTurn(1); break;
    }
}

void readTouch()
{
    int16_t x, y;
    bool down = touch::read(x, y);
    if (down && !g_touchWasDown && !inputWakes()) {
        int b = ui::tabAt(x, y, 5);
        int row = g_menuOpen ? ui::menuRowAt(x, y, menuCount()) : -1;
        if (windowActive()) {
            wwvbCancel();
        } else if (b == 2) {
            g_menuTouchDown = true; // decided on release, or when held long
            g_menuTouchMs = millis();
        } else if (b >= 0) {
            onBar(b);
        } else if (g_menuOpen && row >= 0) {
            if (g_adjusting && row != g_menuSel) {
                leaveAdjust();
            }
            g_menuSel = row;
            menuActivate(row);
        } else if (g_menuOpen) {
            closeMenu();
        } else if (!g_remote) {
            g_mode->onTouch(x, y);
        }
    }
    if (down) {
        g_touchWasDown = true;
        if (g_menuTouchDown && millis() - g_menuTouchMs >= LONG_PUSH_MS) {
            g_menuTouchDown = false;
            g_lastInputMs = millis();
            onLongPush();
        }
    } else if (!touch::pressed()) {
        g_touchWasDown = false;
        if (g_menuTouchDown) {
            g_menuTouchDown = false;
            onPush();
        }
    }
}

// ---------------------------------------------------------------- tubes (PRESET)

void manageNixie()
{
    nix::Status s;
    if (!nixStatus(s) || s.owner != nix::OWN_I2C) {
        return;
    }
    uint32_t now = millis();
    if (!s.hv && s.fault == nix::F_NONE && (s.flags & nix::FL_CHAIN_OK) && !(s.flags & nix::FL_WWVB_BUSY) &&
        now - g_hvTryMs >= HV_ON_RETRY_MS) {
        g_hvTryMs = now;
        int r = nixc::command(nix::OP_HV_ON);
        if (r == nix::E_OK) {
            g_sentValid = false; // master loss and faults blank the latched frame
            nixc::readStatus(&s);
        } else {
            report("nixie", r);
        }
    }
    if (s.brightness != settings::get().brightness && now - g_brightTryMs >= HV_ON_RETRY_MS) {
        g_brightTryMs = now;
        report("nixie", nixc::brightness(settings::get().brightness));
    }
}

void flushFrame()
{
    uint32_t now = millis();
    if ((g_sentValid && g_want == g_sent) || now - g_frameMs < FRAME_MIN_MS || (int32_t)(now - g_frameRetryMs) < 0) {
        return;
    }
    nix::Status s;
    if (!nixStatus(s) || s.owner != nix::OWN_I2C || !(s.flags & nix::FL_CHAIN_OK) || s.fault != nix::F_NONE) {
        return;
    }
    g_frameMs = now;
    int r = nixc::frame(g_want);
    if (r == nix::E_OK) {
        g_sent = g_want;
        g_sentValid = true;
    } else {
        g_frameRetryMs = now + FRAME_RETRY_MS;
        report("nixie", r);
    }
}

// Asleep, the dekatron is lit only for a nightly exercise.
void manageDekatron()
{
    dek::Status d;
    if (!dekStatus(d) || d.owner != dek::OWN_I2C || (g_asleep && !g_exercisePending && !g_exerciseRunning)) {
        return;
    }
    if (d.power == dek::PWR_LIT) {
        g_lightTries = 0;
        return;
    }
    uint32_t now = millis();
    if (d.power == dek::PWR_DARK && d.fault == dek::F_NONE && g_lightTries < LIGHT_TRIES &&
        now - g_lightTryMs >= LIGHT_RETRY_MS) {
        g_lightTryMs = now;
        g_lightTries++;
        report("dekatron", dekc::command(dek::OP_LIGHT));
    }
}

int32_t localDay(uint32_t utc) { return (int32_t)(tk::local(utc) / 86400); }

bool inNightlyWindow(int minute)
{
    const settings::Settings &st = settings::get();
    int a = st.wwvbMin, b = st.wwvbEndMin;
    return a <= b ? minute >= a && minute < b : minute >= a || minute < b;
}
int localMinute(uint32_t utc) { return tk::local(utc) % 86400 / 60; }

void schedule()
{
    uint32_t utc = tk::utc();
    const settings::Settings &st = settings::get();
    nix::Status s;
    bool receiver = nixStatus(s) && (s.flags & nix::FL_WWVB_PRESENT);
    // The time unknown at boot: a network sync goes first (scheduleNtp), and the WWVB window
    // follows only if that has not set it.
    if (receiver && !g_bootSyncDone && !tk::valid() && millis() > BOOT_SYNC_DELAY_MS && !netsync::busy()) {
        g_bootSyncDone = true;
        wwvbSync();
        return;
    }
    if (!utc) {
        return;
    }
    int32_t day = localDay(utc);
    int minute = localMinute(utc);
    // Opened at the start time or on the first pass inside the window (a display switched on at
    // 02:00 still syncs). A window over midnight belongs to the night it starts. A window that
    // could not start or ended early (failed, bus error) is started again after NIGHTLY_RETRY_MS
    // until the end time; endWindow marks the night done.
    int32_t night = (int32_t)((tk::local(utc) - st.wwvbMin * 60) / 86400);
    if (receiver && st.wwvbNightly && inNightlyWindow(minute) && g_wwvbDay != night && !windowActive() &&
        (int32_t)(millis() - g_nightlyNextMs) >= 0) {
        g_nightlyNextMs = millis() + NIGHTLY_RETRY_MS;
        if (wwvbSync()) {
            g_wNightly = true;
            g_wNight = night;
        }
        return;
    }
    dek::Status d;
    if (minute == st.exerciseMin && g_exerciseDay != day && dekStatus(d) && (d.flags & dek::FL_EXERCISE_DUE)) {
        g_exerciseDay = day;
        g_exercisePending = true;
        g_exerciseMs = millis();
    }
}

// The daily network sync, in PRESET and REMOTE alike: it never touches the tubes. A sync day runs
// from ntpMin to ntpMin, so the sync comes at that time, or at the first pass after it on a display
// switched on later, and once per day whatever reboots. A failure is retried after NTP_RETRY_MS, up
// to NTP_TRIES_PER_DAY times. With the time unknown it is tried at the same interval, with no
// limit. Nothing starts before NTP_BOOT_DELAY_MS.
void scheduleNtp()
{
    const settings::Settings &st = settings::get();
    if (!netsync::configured() || netsync::busy() || windowActive() || millis() < NTP_BOOT_DELAY_MS ||
        (int32_t)(millis() - g_ntpNextMs) < 0) {
        return;
    }
    uint32_t utc = tk::utc();
    if (utc) {
        if (!st.ntpOn) {
            return;
        }
        auto syncDay = [&](uint32_t t) { return (int32_t)((tk::local(t) - st.ntpMin * 60) / 86400); };
        int32_t day = syncDay(utc);
        if (st.lastNtpUtc && syncDay(st.lastNtpUtc) == day) {
            return;
        }
        if (day != g_ntpDay) {
            g_ntpDay = day;
            g_ntpTries = 0;
        }
        if (g_ntpTries >= NTP_TRIES_PER_DAY) {
            return;
        }
        g_ntpTries++;
    }
    g_ntpNextMs = millis() + NTP_RETRY_MS; // a good sync marks the day done before this matters
    netsync::start();
}

// EXERCISE (20 min at 200 steps/s) once the tube is ready. Asleep, manageDekatron lights it just for
// this, and it goes dark again when the exercise is over.
void runExercise()
{
    uint32_t now = millis();
    if (g_exercisePending) {
        if (dekReady()) {
            g_exercisePending = false;
            g_exerciseRunning = true;
            g_exerciseMs = now;
            report("dekatron", dekc::command(dek::OP_EXERCISE));
        } else if (now - g_exerciseMs >= EXERCISE_READY_LIMIT_MS) {
            g_exercisePending = false; // not ready (fault, no contact): the next night tries again
            if (g_asleep) {
                dekc::command(dek::OP_DARK);
            }
        }
        return;
    }
    dek::Status d;
    if (g_exerciseRunning && now - g_exerciseMs > 2000 && dekStatus(d) && d.mode != dek::M_EXERCISE) {
        g_exerciseRunning = false;
        if (g_asleep) {
            report("dekatron", dekc::command(dek::OP_DARK));
        }
    }
}

// ---------------------------------------------------------------- sleep

void enterSleep()
{
    if (g_menuOpen) {
        closeMenu();
    }
    g_asleep = true;
    g_exerciseRunning = false; // darkening the tube stops a running exercise
    report("nixie", nixc::command(nix::OP_HV_OFF));
    dek::Status d;
    if (dekStatus(d) && d.power != dek::PWR_DARK && d.owner == dek::OWN_I2C) {
        report("dekatron", dekc::command(dek::OP_DARK));
    }
    applyBacklight();
    ui::clearArea();
    g_sleepDrawMs = millis() - 1000;
}

void drawSleep()
{
    if (millis() - g_sleepDrawMs < 1000 && !g_needDraw) {
        return;
    }
    if (g_needDraw) {
        g_needDraw = false;
        ui::clearArea();
    }
    g_sleepDrawMs = millis();
    char b[16] = "--:--";
    uint32_t u = tk::utc();
    if (u) {
        civil::Time c = civil::fromUnix(tk::local(u));
        snprintf(b, sizeof(b), "%02u:%02u", c.hour, c.minute);
    }
    auto &g = ui::gfx();
    g.setFont(&fonts::Font7);
    g.setTextColor(ui::C_NIXIE, ui::C_BG);
    g.setTextDatum(middle_center);
    g.setTextPadding(200);
    g.drawString(b, ui::W / 2, ui::AREA_Y + 80);
    g.setTextPadding(0);
    char t[64];
    const settings::Settings &st = settings::get();
    if (night()) {
        snprintf(t, sizeof(t), "  night: dark until %02u:%02u, push or touch to wake  ", st.nightEndMin / 60,
                 st.nightEndMin % 60);
    } else {
        snprintf(t, sizeof(t), "  asleep: push or touch to wake  ");
    }
    ui::text(t, ui::W / 2, ui::AREA_Y + 150, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
}

// Idle timeout and night hours. At the start of the night the tubes go dark; at its end they come
// back, and the idle clock starts then.
void manageSleep()
{
    int n = night() ? 1 : 0;
    uint32_t idle = millis() - g_lastInputMs;
    if (g_nightWas >= 0 && n != g_nightWas) {
        if (n && !g_asleep) {
            enterSleep();
        } else if (!n && g_asleep) {
            wake();
        }
    } else if (g_nightWas < 0 && n && !g_asleep) {
        enterSleep(); // switched on at night
    }
    if (tk::utc()) {
        g_nightWas = n;
    }
    uint8_t sm = settings::get().sleepMin;
    if (!g_asleep && ((sm && idle >= sm * 60000UL) || (n && idle >= NIGHT_IDLE_MIN * 60000UL))) {
        enterSleep();
    }
}

// ---------------------------------------------------------------- WWVB window

void endWindow(uint8_t result)
{
    // A nightly window is done for the night when it received, was cancelled, or ran to the end
    // time (0xFF); after a failure or a bus error schedule() starts it again.
    if (g_wNightly && (result == nix::WS_RECEIVED || result == nix::WS_CANCELLED || result == 0xFF)) {
        g_wwvbDay = g_wNight;
    }
    g_w.phase = W_IDLE;
    g_wNightly = false;
    applyBacklight();
    g_w.lastResult = result;
    nixc::client().setPeriod(100);
    dekc::client().setPeriod(100);
    tk::setPaused(false);
    g_hvTryMs = millis() - HV_ON_RETRY_MS; // PRESET: bring the tubes back at once (unless asleep)
    g_lightTries = 0;
    g_lightTryMs = millis() - LIGHT_RETRY_MS;
    g_sentValid = false;
    g_streamOp = 0;
    g_needDraw = true;
}

void drawWindow()
{
    static uint32_t lastMs = 0;
    if (millis() - lastMs < 500 && !g_needDraw) {
        return;
    }
    lastMs = millis();
    auto &g = ui::gfx();
    if (g_needDraw) {
        g_needDraw = false;
        ui::clearArea();
        ui::text("WWVB reception", ui::W / 2, ui::AREA_Y + 40, ui::C_TEXT, ui::C_BG, &fonts::Font4, middle_center);
        ui::text("tubes dark, converters off", ui::W / 2, ui::AREA_Y + 70, ui::C_DIM, ui::C_BG, &fonts::Font2,
                 middle_center);
        ui::text("press or touch to cancel", ui::W / 2, ui::AREA_Y + 170, ui::C_DIM, ui::C_BG, &fonts::Font2,
                 middle_center);
    }
    static const char *ph[] = {"idle", "darkening", "receiving", "setting the clock"};
    char b[64];
    uint16_t e = settings::get().wwvbEndMin;
    char until[16] = "";
    if (g_wNightly) {
        snprintf(until, sizeof(until), " until %02u:%02u", e / 60, e % 60);
    }
    snprintf(b, sizeof(b), "  %s, %lu s, %u failed%s  ", ph[g_w.phase],
             (unsigned long)((millis() - g_wPhaseMs) / 1000), g_w.attempts, until);
    g.fillRect(0, ui::AREA_Y + 105, ui::W, 30, ui::C_BG);
    ui::text(b, ui::W / 2, ui::AREA_Y + 120, ui::C_WARN, ui::C_BG, &fonts::Font2, middle_center);
}

void takeResult()
{
    nix::Status s;
    uint32_t readMs = millis(); // the controller snapshots status as the read begins
    if (!nixc::readStatus(&s)) {
        return; // try again on the next pass
    }
    int y = 2000 + s.wwvb_year;
    if (!(s.wwvb_status0 & nix::ES_RX_OK) ||
        !civil::valid(y, s.wwvb_month, s.wwvb_day, s.wwvb_hour, s.wwvb_minute, s.wwvb_second)) {
        endWindow(nix::WS_FAILED);
        return;
    }
    uint32_t sinceEdge = s.uptime_ms - s.wwvb_irq_ms;
    uint32_t t = civil::toUnix(y, s.wwvb_month, s.wwvb_day, s.wwvb_hour, s.wwvb_minute, s.wwvb_second);
    uint32_t next = t + sinceEdge / 1000 + 1;
    uint32_t atMs = readMs + (1000 - sinceEdge % 1000);
    int64_t mine;
    g_w.lastDeltaMs = tk::unixMsAt(atMs, mine) ? (int32_t)(mine - (int64_t)next * 1000) : INT32_MIN;
    tk::setUtcAt(next, atMs, tk::SRC_WWVB);
    g_w.phase = W_SETTING;
    g_wPhaseMs = millis();
}

void runWindow()
{
    uint32_t now = millis();
    nix::Status s;
    switch (g_w.phase) {
    case W_DARKENING: {
        dek::Status d;
        bool nixOff = nixStatus(s) && !s.hv;
        bool dekOff = !dekStatus(d) || d.power == dek::PWR_DARK; // an absent dekatron is dark
        if (now - g_wPhaseMs >= WINDOW_DARK_WAIT_MS && nixOff && dekOff) {
            int r = nixc::wwvbStart(nix::WM_FRAME, 0);
            if (r != nix::E_OK) {
                report("nixie", r);
                endWindow(nix::WS_FAILED);
                return;
            }
            nixc::readStatus(&s); // never judge this window by the last one's result
            g_w.phase = W_RECEIVING;
            applyBacklight();
            g_wPhaseMs = now;
            g_needDraw = true;
            nixc::client().setPeriod(WINDOW_NIX_POLL_MS);
            dekc::client().setPeriod(WINDOW_DEK_POLL_MS);
            tk::setPaused(true);
        } else if (now - g_wPhaseMs >= WINDOW_DARK_LIMIT_MS) {
            endWindow(nix::WS_FAILED);
        }
        break;
    }
    case W_RECEIVING:
        if (!nixc::lastStatus(&s)) {
            break;
        }
        g_w.attempts = s.wwvb_attempts;
        if (s.wwvb_state == nix::WS_RECEIVED) {
            takeResult();
        } else if (s.wwvb_state != nix::WS_RECEIVING) {
            endWindow(s.wwvb_state);
        } else if (g_wNightly ? !(tk::utc() && inNightlyWindow(localMinute(tk::utc())))
                              : now - g_wPhaseMs >= WINDOW_RX_LIMIT_MS) {
            nixc::command(nix::OP_WWVB_CANCEL);
            endWindow(0xFF);
        }
        break;
    case W_SETTING:
        if (!tk::pendingSet()) {
            settings::get().lastSyncUtc = tk::utc();
            g_w.lastSyncUtc = settings::get().lastSyncUtc;
            settings::save();
            endWindow(nix::WS_RECEIVED);
        }
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------- screen

void drawBar()
{
    if (millis() - g_barMs < 250) {
        return;
    }
    g_barMs = millis();
    nix::Status s;
    dek::Status d;
    bool haveN = nixStatus(s), haveD = dekStatus(d);
    ui::Indicator ind[6];
    ind[0] = {"NIX", !haveN ? ui::C_BAD : s.fault ? ui::C_BAD : s.hv ? ui::C_OK : ui::C_WARN};
    ind[1] = {"DEK", !haveD ? ui::C_BAD : d.fault ? ui::C_BAD : d.power == dek::PWR_LIT ? ui::C_OK : ui::C_WARN};
    ind[2] = {"RTC", !tk::rtcPresent() ? ui::C_BAD : tk::rtcOsf() ? ui::C_WARN : ui::C_OK};
    uint32_t age = tk::utc() - g_w.lastSyncUtc;
    uint16_t wc = !(haveN && (s.flags & nix::FL_WWVB_PRESENT)) ? 0
                  : !g_w.lastSyncUtc || !tk::utc()            ? ui::C_DIM
                  : age < 26 * 3600                            ? ui::C_OK
                                                               : ui::C_WARN;
    ind[3] = {"WWVB", wc};
    // NTP: hidden with no network set, blue while a sync runs, then as WWVB.
    netsync::Info n = netsync::info();
    uint32_t nAge = tk::utc() - n.lastSyncUtc;
    ind[4] = {"NTP", !netsync::configured()           ? (uint16_t)0
                     : netsync::busy()                 ? ui::C_ACCENT
                     : !n.lastSyncUtc || !tk::utc()    ? ui::C_DIM
                     : nAge < 26 * 3600                ? ui::C_OK
                                                       : ui::C_WARN};
    ind[5] = {"REM", g_remote ? ui::C_ACCENT : (uint16_t)0};
    char clock[24] = "--:--:--";
    uint32_t u = tk::utc();
    if (u) {
        civil::Time c = civil::fromUnix(tk::local(u));
        snprintf(clock, sizeof(clock), "%02u:%02u:%02u", c.hour, c.minute, c.second);
    }
    const char *title = windowActive() ? "WWVB" : g_remote ? "Remote" : g_asleep ? "Asleep" : g_mode->title();
    ui::bar(title, clock, ind, 6);
}

void drawRemote()
{
    if (millis() - g_remoteDrawMs < 500 && !g_needDraw) {
        return;
    }
    g_remoteDrawMs = millis();
    if (g_needDraw) {
        g_needDraw = false;
        ui::clearArea();
        ui::text("Remote control", ui::W / 2, ui::AREA_Y + 30, ui::C_TEXT, ui::C_BG, &fonts::Font4, middle_center);
        ui::text("the host drives the tubes (DISP:MODE PRESET to return)", ui::W / 2, ui::AREA_Y + 58, ui::C_DIM,
                 ui::C_BG, &fonts::Font0, middle_center);
    }
    char b[48] = "nixie: no contact";
    nix::Status s;
    if (nixStatus(s)) {
        char dg[7];
        for (int i = 0; i < 6; i++) {
            dg[i] = s.digit[i] <= 9 ? '0' + s.digit[i] : '-';
        }
        dg[6] = 0;
        snprintf(b, sizeof(b), "  nixie %s  hv %s  ", dg, s.hv ? "on" : "off");
    }
    ui::text(b, ui::W / 2, ui::AREA_Y + 100, ui::C_NIXIE, ui::C_BG, &fonts::Font4, middle_center);
    dek::Status d;
    snprintf(b, sizeof(b), "dekatron: no contact");
    if (dekStatus(d)) {
        snprintf(b, sizeof(b), "  dekatron %s, position %u  ",
                 d.power == dek::PWR_LIT ? "lit" : d.power == dek::PWR_STRIKING ? "striking" : "dark", d.position);
    }
    ui::text(b, ui::W / 2, ui::AREA_Y + 140, ui::C_TEXT, ui::C_BG, &fonts::Font2, middle_center);
}

void enterMode()
{
    keepSpeed();
    if (dekReady() && !g_exerciseRunning) {
        dekStop(); // the last mode's wedge or swing does not outlive it
    }
    g_streamOp = 0;
    if (g_mode) {
        g_mode->leave();
    }
    g_mode = MODES[g_preset];
    netsync::abort(); // the Wi-Fi stack's RAM, for a mode that allocates on entry
    g_mode->enter();
    uint8_t sp = g_preset < sizeof(settings::get().speed) ? settings::get().speed[g_preset] : 0xFF;
    if (sp != 0xFF && sp < g_mode->speedCount()) {
        g_mode->setSpeed(sp);
    }
    g_lightTries = 0;
    g_needDraw = true;
    ui::buttons(BAR_LABELS, 5);
}

// ---------------------------------------------------------------- dekatron payloads

uint16_t centi(float cathodes, uint16_t hi)
{
    long v = lroundf(cathodes * 100);
    return v < 0 ? 0 : v > hi ? hi : (uint16_t)v;
}

void put16(uint8_t *p, uint16_t v)
{
    p[0] = v & 0xFF;
    p[1] = v >> 8;
}

void stream(uint8_t op, const uint8_t *d, uint8_t n)
{
    if (!dekReady() || dekMode() == dek::M_SPIN) {
        return;
    }
    if (g_streamOp == op && !memcmp(g_streamData, d, n)) {
        return;
    }
    if (millis() - g_streamMs < STREAM_MIN_MS) {
        return; // the mode sends its latest value again on the next tick
    }
    g_streamMs = millis();
    int r = dekc::command(op, d, n);
    if (r == dek::E_OK) {
        g_streamOp = op;
        memcpy(g_streamData, d, n);
    } else {
        report("dekatron", r);
    }
}

} // namespace

// ---------------------------------------------------------------- public

float ringPos(float rad)
{
    float turns = rad / (2 * (float)M_PI);
    // A pendulum swinging to the right goes from 6 o'clock towards 3: anticlockwise.
    float p = DEK_BOTTOM + (DEK_CW ? -turns : turns) * 10;
    p = fmodf(p, 10.0f);
    return p < 0 ? p + 10 : p;
}

void begin()
{
    const settings::Settings &st = settings::get();
    g_remote = st.remote;
    g_preset = st.preset < P_COUNT ? (Preset)st.preset : P_CLOCK;
    g_w.lastSyncUtc = st.lastSyncUtc;
    g_want = nixc::blankFrame();
    g_hvTryMs = millis() - HV_ON_RETRY_MS; // first tries at once, not one retry period after boot
    g_brightTryMs = g_hvTryMs;
    g_lightTryMs = millis() - LIGHT_RETRY_MS;
    g_lastInputMs = millis();
    netsync::begin();
    enterMode();
}

void loop()
{
    nixc::poll();
    dekc::poll();
    tk::poll();
    netsync::poll();
    if (!windowActive()) {
        scheduleNtp();
    }
    ui::runPendingTouchCal();
    readEncoder();
    readTouch();
    if (windowActive()) {
        runWindow();
        // Not once runWindow has ended it: endWindow's g_needDraw is the mode's full repaint.
        if (windowActive() && !g_menuOpen) {
            drawWindow();
        }
    } else if (g_remote) {
        if (!g_menuOpen) {
            drawRemote();
        }
    } else {
        manageSleep();
        if (!g_asleep) {
            manageNixie();
        }
        manageDekatron();
        schedule();
        runExercise();
        if (!dekReady()) {
            g_streamOp = 0; // a relit tube gets its effect sent again
        }
        if (windowActive()) {
            // schedule() just opened a window: it runs from the next pass
        } else if (g_asleep) {
            drawSleep();
        } else {
            if (g_needDraw && !g_menuOpen) {
                g_needDraw = false;
                ui::clearArea();
                g_mode->draw();
            }
            g_mode->tick();
            flushFrame();
        }
    }
    drawBar();
}

bool remote() { return g_remote; }

void setRemote(bool on)
{
    if (on == g_remote) {
        return;
    }
    if (g_asleep) {
        wake();
    }
    g_remote = on;
    settings::get().remote = on;
    settings::save();
    if (!on) {
        g_sentValid = false;
        g_hvTryMs = millis() - HV_ON_RETRY_MS;
        g_lightTryMs = millis() - LIGHT_RETRY_MS;
    }
    enterMode();
}

Preset preset() { return g_preset; }

void setPreset(Preset p)
{
    g_preset = p;
    settings::get().preset = p;
    if (g_remote) {
        setRemote(false); // saves, and enters the mode
        return;
    }
    settings::save();
    enterMode();
}

const char *presetName(Preset p) { return p < P_COUNT ? PRESET_NAMES[p] : "?"; }

bool presetByName(const char *s, Preset &p)
{
    // SCPI keyword forms, long or short: CLOCk, COLLatz, PRIMes, KAPRekar, PI, LOGistic, DIGPi, DIGE,
    // PENDulum, DPENdulum, BASes, SIMPlex, ANNeal, TSP.
    static const char *const forms[P_COUNT][2] = {
        {"CLOCK", "CLOC"},    {"COLLATZ", "COLL"}, {"PRIMES", "PRIM"}, {"KAPREKAR", "KAPR"}, {"PI", "PI"},
        {"LOGISTIC", "LOG"},  {"DIGPI", "DIGP"},   {"DIGE", "DIGE"},   {"PENDULUM", "PEND"}, {"DPENDULUM", "DPEN"},
        {"BASES", "BAS"},     {"SIMPLEX", "SIMP"}, {"ANNEAL", "ANN"}, {"TSP", "TSP"}};
    for (int i = 0; i < P_COUNT; i++) {
        if (!strcasecmp(s, forms[i][0]) || !strcasecmp(s, forms[i][1])) {
            p = (Preset)i;
            return true;
        }
    }
    return false;
}

void setBrightness(uint8_t duty)
{
    settings::get().brightness = duty;
    settings::save();
    g_brightTryMs = millis() - HV_ON_RETRY_MS; // manageNixie sends it on the next pass
    if (g_remote) {
        report("nixie", nixc::brightness(duty));
    }
}

void setTftBrightness(uint8_t level)
{
    settings::get().tftBright = level < TFT_BRIGHT_MIN ? TFT_BRIGHT_MIN : level;
    if (!settings::save()) {
        scpi::pushError(-200, "Execution error;NVS write failed");
    }
    applyBacklight();
}

void setSleepMinutes(uint8_t m)
{
    settings::get().sleepMin = m;
    if (!settings::save()) {
        scpi::pushError(-200, "Execution error;NVS write failed");
    }
    g_lastInputMs = millis();
}

bool asleep() { return g_asleep; }

bool night()
{
    const settings::Settings &st = settings::get();
    uint32_t u = tk::utc();
    if (!st.nightOn || !u || st.nightStartMin == st.nightEndMin) {
        return false; // no time known, no night
    }
    int m = localMinute(u), a = st.nightStartMin, b = st.nightEndMin;
    return a <= b ? m >= a && m < b : m >= a || m < b;
}

void setNight(bool on, uint16_t startMin, uint16_t endMin)
{
    settings::Settings &st = settings::get();
    st.nightOn = on;
    st.nightStartMin = startMin;
    st.nightEndMin = endMin;
    if (!settings::save()) {
        scpi::pushError(-200, "Execution error;NVS write failed");
    }
    // A change takes effect from the next edge: turning it on at night does not darken the tubes
    // under the operator's hand, and turning it off does not keep them dark.
    g_nightWas = night() ? 1 : 0;
    g_lastInputMs = millis();
}

void sleepNow()
{
    if (!g_remote && !g_asleep && !windowActive()) {
        enterSleep();
    }
}

void wake()
{
    if (!g_asleep) {
        return;
    }
    g_asleep = false;
    g_lastInputMs = millis();
    applyBacklight();
    g_hvTryMs = millis() - HV_ON_RETRY_MS;
    g_lightTries = 0;
    g_lightTryMs = millis() - LIGHT_RETRY_MS;
    g_sentValid = false;
    g_streamOp = 0;
    g_needDraw = true;
}

void show(const nixc::Frame &f) { g_want = f; }

int speedCount() { return hasSpeed() ? g_mode->speedCount() : 0; }
int speedIndex() { return hasSpeed() ? g_mode->speedIndex() : -1; }
void speedLabel(char *b, int n)
{
    if (hasSpeed()) {
        g_mode->speedLabel(g_mode->speedIndex(), b, n);
    } else {
        snprintf(b, n, "none");
    }
}
bool setSpeed(int i)
{
    if (!hasSpeed() || i < 0 || i >= g_mode->speedCount()) {
        return false;
    }
    g_mode->setSpeed(i);
    keepSpeed();
    if (g_menuOpen) {
        drawMenu();
    }
    return settings::save();
}

bool dekReady()
{
    dek::Status d;
    return !g_remote && !windowActive() && dekStatus(d) && d.owner == dek::OWN_I2C && d.power == dek::PWR_LIT &&
           (d.flags & dek::FL_POSITION_VALID) && d.mode != dek::M_EXERCISE && d.mode != dek::M_HOME &&
           !(d.flags & dek::FL_RECOVERING);
}

uint8_t dekMode()
{
    dek::Status d;
    return dekc::lastStatus(&d) ? d.mode : 0xFF;
}

void dekStep(int16_t n)
{
    if (!dekReady() || !n) {
        return;
    }
    uint8_t p[2] = {(uint8_t)(n & 0xFF), (uint8_t)((uint16_t)n >> 8)};
    int r = dekc::command(dek::OP_MOVE_RELATIVE, p, 2);
    if (r != dek::E_QUEUE_FULL) { // a full queue just drops the step: the demo runs ahead
        report("dekatron", r);
    }
    g_streamOp = 0;
}

void dekMoveTo(uint8_t k, uint8_t dir)
{
    if (!dekReady()) {
        return;
    }
    uint8_t p[2] = {k, dir};
    report("dekatron", dekc::command(dek::OP_MOVE_TO, p, 2));
    g_streamOp = 0;
}

void dekGauge(float cathodes)
{
    uint8_t d[2];
    put16(d, centi(cathodes < 0.01f ? 0.01f : cathodes, 1000)); // GAUGE 0 would be WEDGE(0, 0): the whole ring
    stream(dek::OP_GAUGE, d, 2);
}

void dekWedge(float a, float b, uint16_t rate)
{
    uint8_t d[6];
    put16(d, centi(a, 999));
    put16(d + 2, centi(b, 999));
    put16(d + 4, rate);
    if (d[0] == d[2] && d[1] == d[3]) {
        return; // a == b is the whole ring
    }
    stream(dek::OP_WEDGE, d, 6);
}

void dekEye(uint8_t centre, float halfWidth, uint16_t rate)
{
    uint8_t d[5];
    d[0] = centre;
    put16(d + 1, centi(halfWidth, 500));
    put16(d + 3, rate);
    stream(dek::OP_WEDGE_CENTRED, d, 5);
}

void dekSpin(uint16_t startRate, uint16_t endRate, uint16_t accel, uint8_t turns)
{
    if (!dekReady() || dekMode() == dek::M_SPIN) {
        return;
    }
    uint8_t d[7];
    put16(d, startRate);
    put16(d + 2, endRate);
    put16(d + 4, accel);
    d[6] = turns;
    report("dekatron", dekc::command(dek::OP_SPIN, d, 7));
    g_streamOp = 0; // the stream picks up again once the spin is over
}

bool dekSwing(uint8_t centre, uint8_t amplitude, uint16_t periodMs)
{
    if (!dekReady()) {
        return false;
    }
    uint8_t d[4] = {centre, amplitude, 0, 0};
    put16(d + 2, periodMs);
    // Sent on a change, or again (at most once a second) when the tube is not swinging, e.g. relit.
    bool same = g_streamOp == dek::OP_SWING && !memcmp(g_streamData, d, 4);
    if ((same && dekMode() == dek::M_SWING) || millis() - g_oneshotMs < ONESHOT_RETRY_MS) {
        return false;
    }
    g_oneshotMs = millis();
    int r = dekc::command(dek::OP_SWING, d, 4);
    if (r == dek::E_OK) {
        g_streamOp = dek::OP_SWING;
        memcpy(g_streamData, d, 4);
        return true;
    }
    report("dekatron", r);
    return false;
}

void dekStop()
{
    if (dekReady()) {
        report("dekatron", dekc::command(dek::OP_STOP));
    }
    g_streamOp = 0;
}

bool wwvbSync()
{
    nix::Status s;
    if (windowActive() || !nixStatus(s) || !(s.flags & nix::FL_WWVB_PRESENT) || s.owner != nix::OWN_I2C) {
        return false;
    }
    netsync::abort(); // no 2.4 GHz transmitter next to the receiver
    g_w.phase = W_DARKENING;
    g_wNightly = false; // the nightly schedule sets it after this returns
    g_w.startedUtc = tk::utc();
    g_w.attempts = 0;
    g_wPhaseMs = millis();
    g_needDraw = true;
    if (g_menuOpen) {
        closeMenu();
    }
    g_exerciseRunning = false;
    report("nixie", nixc::command(nix::OP_HV_OFF));
    dek::Status d;
    if (dekStatus(d) && d.power != dek::PWR_DARK) {
        report("dekatron", dekc::command(dek::OP_DARK));
    }
    return true;
}

void wwvbCancel()
{
    if (!windowActive()) {
        return;
    }
    if (g_w.phase == W_RECEIVING) {
        nixc::command(nix::OP_WWVB_CANCEL);
    }
    endWindow(nix::WS_CANCELLED);
}

WwvbInfo wwvbInfo() { return g_w; }

bool ntpSync() { return !windowActive() && netsync::start(); }

void clearFaults()
{
    nix::Status s;
    dek::Status d;
    if (nixc::readStatus(&s) && s.fault) {
        report("nixie", nixc::command(nix::OP_CLEAR_FAULT));
    }
    if (dekc::readStatus(&d) && d.fault) {
        report("dekatron", dekc::command(dek::OP_CLEAR_FAULT));
    }
    // PRESET brings the tubes back on the next pass; a fault that is still there latches again.
    g_hvTryMs = millis() - HV_ON_RETRY_MS;
    g_lightTries = 0;
    g_lightTryMs = millis() - LIGHT_RETRY_MS;
    g_sentValid = false;
    g_streamOp = 0;
}

} // namespace app
