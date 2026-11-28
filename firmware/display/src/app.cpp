// SPDX-License-Identifier: MIT
#include "app.h"

#include <Arduino.h>
#include <string.h>

#include "dekatron_client.h"
#include "modes.h"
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
constexpr uint32_t WINDOW_RX_LIMIT_MS = 10 * 60 * 1000UL; // ~4 one-minute-frame attempts (134 s, p. 6)
constexpr uint32_t WINDOW_NIX_POLL_MS = 2000; // slow polling while receiving
constexpr uint32_t WINDOW_DEK_POLL_MS = 5000;
constexpr uint32_t BOOT_SYNC_DELAY_MS = 30000; // time unknown at boot: one window after this

const char *const PRESET_NAMES[P_COUNT] = {"CLOCK", "COLLATZ", "PRIMES", "KAPREKAR", "PI"};
const char *const TAB_LABELS[P_COUNT] = {"Clock", "Collatz", "Primes", "Kaprekar", "Pi"};

enum MenuItem { MI_BRIGHT = P_COUNT, MI_WWVB, MI_CLEAR, MI_CLOSE, MI_COUNT };
const char *const MENU_ITEMS[MI_COUNT] = {"Clock", "Collatz", "Primes", "Kaprekar", "Monte Carlo pi",
                                          "Brightness", "Sync WWVB now", "Clear faults", "Close"};

Mode *const MODES[P_COUNT] = {&clockMode(), &collatzMode(), &primesMode(), &kaprekarMode(), &piMode()};

bool g_remote = false;
Preset g_preset = P_CLOCK;
Mode *g_mode = nullptr;
bool g_needDraw = true;

bool g_menuOpen = false;
int g_menuSel = 0;
bool g_adjusting = false;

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
int32_t g_wwvbDay = -1;     // local day number of the last nightly window
int32_t g_exerciseDay = -1;
bool g_bootSyncDone = false;

uint32_t g_barMs = 0;
uint32_t g_remoteDrawMs = 0;

bool nixStatus(nix::Status &s) { return nixc::lastStatus(&s) && nixc::client().fresh(STATUS_FRESH_MS); }
bool dekStatus(dek::Status &s) { return dekc::lastStatus(&s) && dekc::client().fresh(STATUS_FRESH_MS); }

bool windowActive() { return g_w.phase != W_IDLE; }

void report(const char *who, int r)
{
    if (r == 0) {
        return;
    }
    char b[72];
    snprintf(b, sizeof(b), "Execution error;%s %s", who, ctl::resultName(r));
    scpi::pushError(r < 0 ? -240 : -200, b);
}

// ---------------------------------------------------------------- inputs

void openMenu()
{
    g_menuOpen = true;
    g_adjusting = false;
    ui::hold(true); // the mode keeps running, but its drawing would land on the menu
    g_menuSel = g_remote ? (int)MI_CLOSE : (int)g_preset;
}

void closeMenu()
{
    if (g_adjusting) {
        setBrightness(settings::get().brightness);
    }
    g_menuOpen = false;
    g_adjusting = false;
    ui::hold(false);
    g_needDraw = true; // the mode repaints its whole area
}

// "nix sw12_low, dek vin", or "none".
void faultText(char *b, size_t n)
{
    static const char *nf[] = {"none", "HV", "12V", "chain"};             // hv_over, sw12_low, chain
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
    if (g_menuSel == MI_CLEAR) {
        faultText(v, sizeof(v));
    } else {
        snprintf(v, sizeof(v), g_adjusting ? "< %u >" : "%u", settings::get().brightness);
    }
    ui::menu(MENU_ITEMS, MI_COUNT, g_menuSel, g_menuSel == MI_BRIGHT || g_menuSel == MI_CLEAR ? v : nullptr);
}

void menuActivate(int item)
{
    if (item < P_COUNT) {
        closeMenu();
        setPreset((Preset)item);
    } else if (item == MI_BRIGHT) {
        g_adjusting = !g_adjusting;
        if (!g_adjusting) {
            setBrightness(settings::get().brightness);
        }
        drawMenu();
    } else if (item == MI_CLEAR) {
        closeMenu();
        clearFaults();
    } else if (item == MI_WWVB) {
        closeMenu();
        if (!wwvbSync()) {
            scpi::pushError(-200, "Execution error;WWVB: no receiver or window running");
        }
    } else {
        closeMenu();
    }
}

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

void onTurn(int d)
{
    if (g_menuOpen) {
        if (g_adjusting) {
            int b = settings::get().brightness + 8 * d; // a UI step, then held within 8-255
            settings::get().brightness = b < nix::BRIGHTNESS_MIN ? nix::BRIGHTNESS_MIN : b > 255 ? 255 : b;
            g_brightTryMs = millis() - HV_ON_RETRY_MS; // sent on the next pass; saved on leaving
        } else {
            g_menuSel = ((g_menuSel + d) % MI_COUNT + MI_COUNT) % MI_COUNT;
        }
        drawMenu();
    } else if (!g_remote && !windowActive()) {
        g_mode->onEncoder(d);
    }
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
    if (d) {
        onTurn(d);
    }
    for (uint8_t i = 0; i < p && i < 4; i++) {
        onPush();
    }
}

void readTouch()
{
    int16_t x, y;
    bool down = touch::read(x, y);
    if (down && !g_touchWasDown) {
        int t = ui::tabAt(x, y, P_COUNT);
        if (windowActive()) {
            wwvbCancel();
        } else if (t >= 0) {
            if (g_menuOpen) {
                closeMenu();
            }
            setPreset((Preset)t);
        } else if (g_menuOpen) {
            closeMenu();
        } else if (!g_remote) {
            g_mode->onTouch(x, y);
        }
    }
    if (down) {
        g_touchWasDown = true;
    } else if (!touch::pressed()) {
        g_touchWasDown = false;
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

void manageDekatron()
{
    dek::Status d;
    if (!dekStatus(d) || d.owner != dek::OWN_I2C) {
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
int localMinute(uint32_t utc) { return tk::local(utc) % 86400 / 60; }

void schedule()
{
    uint32_t utc = tk::utc();
    const settings::Settings &st = settings::get();
    nix::Status s;
    bool receiver = nixStatus(s) && (s.flags & nix::FL_WWVB_PRESENT);
    if (receiver && !g_bootSyncDone && !tk::valid() && millis() > BOOT_SYNC_DELAY_MS) {
        g_bootSyncDone = true;
        wwvbSync();
        return;
    }
    if (!utc) {
        return;
    }
    int32_t day = localDay(utc);
    int minute = localMinute(utc);
    if (receiver && st.wwvbNightly && minute == st.wwvbMin && g_wwvbDay != day) {
        g_wwvbDay = day;
        wwvbSync();
        return;
    }
    dek::Status d;
    if (minute == st.exerciseMin && g_exerciseDay != day && dekStatus(d) && (d.flags & dek::FL_EXERCISE_DUE) &&
        dekReady()) {
        g_exerciseDay = day;
        report("dekatron", dekc::command(dek::OP_EXERCISE));
    }
}

// ---------------------------------------------------------------- WWVB window

void endWindow(uint8_t result)
{
    g_w.phase = W_IDLE;
    g_w.lastResult = result;
    nixc::client().setPeriod(100);
    dekc::client().setPeriod(100);
    tk::setPaused(false);
    g_hvTryMs = millis() - HV_ON_RETRY_MS; // PRESET: bring the tubes back at once
    g_lightTries = 0;
    g_lightTryMs = millis() - LIGHT_RETRY_MS;
    g_sentValid = false;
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
    snprintf(b, sizeof(b), "  %s, %lu s, %u failed attempts  ", ph[g_w.phase],
             (unsigned long)((millis() - g_wPhaseMs) / 1000), g_w.attempts);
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
    tk::setUtcAt(next, atMs);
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
        } else if (now - g_wPhaseMs >= WINDOW_RX_LIMIT_MS) {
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
    ui::Indicator ind[5];
    ind[0] = {"NIX", !haveN ? ui::C_BAD : s.fault ? ui::C_BAD : s.hv ? ui::C_OK : ui::C_WARN};
    ind[1] = {"DEK", !haveD ? ui::C_BAD : d.fault ? ui::C_BAD : d.power == dek::PWR_LIT ? ui::C_OK : ui::C_WARN};
    ind[2] = {"RTC", !tk::rtcPresent() ? ui::C_BAD : tk::rtcOsf() ? ui::C_WARN : ui::C_OK};
    uint32_t age = tk::utc() - g_w.lastSyncUtc;
    uint16_t wc = !(haveN && (s.flags & nix::FL_WWVB_PRESENT)) ? 0
                  : !g_w.lastSyncUtc || !tk::utc()            ? ui::C_DIM
                  : age < 26 * 3600                            ? ui::C_OK
                                                               : ui::C_WARN;
    ind[3] = {"WWVB", wc};
    ind[4] = {"REM", g_remote ? ui::C_ACCENT : (uint16_t)0};
    char clock[24] = "--:--:--";
    uint32_t u = tk::utc();
    if (u) {
        civil::Time c = civil::fromUnix(tk::local(u));
        snprintf(clock, sizeof(clock), "%02u:%02u:%02u", c.hour, c.minute, c.second);
    }
    const char *title = windowActive() ? "WWVB" : g_remote ? "Remote" : g_mode->title();
    ui::bar(title, clock, ind, 5);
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
    g_mode = MODES[g_preset];
    g_mode->enter();
    g_lightTries = 0;
    g_needDraw = true;
    ui::tabs(TAB_LABELS, P_COUNT, g_remote ? -1 : g_preset);
}

} // namespace

// ---------------------------------------------------------------- public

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
    enterMode();
}

void loop()
{
    nixc::poll();
    dekc::poll();
    tk::poll();
    ui::runPendingTouchCal();
    readEncoder();
    readTouch();
    if (windowActive()) {
        runWindow();
        if (!g_menuOpen) {
            drawWindow();
        }
    } else if (g_remote) {
        if (!g_menuOpen) {
            drawRemote();
        }
    } else {
        manageNixie();
        manageDekatron();
        schedule();
        if (!windowActive()) {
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
    // SCPI keyword forms: long or short (CLOCk, COLLatz, PRIMes, KAPRekar, PI).
    static const char *const forms[P_COUNT][2] = {
        {"CLOCK", "CLOC"}, {"COLLATZ", "COLL"}, {"PRIMES", "PRIM"}, {"KAPREKAR", "KAPR"}, {"PI", "PI"}};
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

void show(const nixc::Frame &f) { g_want = f; }

bool dekReady()
{
    dek::Status d;
    return !g_remote && !windowActive() && dekStatus(d) && d.owner == dek::OWN_I2C && d.power == dek::PWR_LIT &&
           (d.flags & dek::FL_POSITION_VALID) && d.mode != dek::M_EXERCISE && d.mode != dek::M_HOME &&
           !(d.flags & dek::FL_RECOVERING);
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
}

void dekMoveTo(uint8_t k)
{
    if (!dekReady()) {
        return;
    }
    uint8_t p[2] = {k, 1};
    report("dekatron", dekc::command(dek::OP_MOVE_TO, p, 2));
}

bool wwvbSync()
{
    nix::Status s;
    if (windowActive() || !nixStatus(s) || !(s.flags & nix::FL_WWVB_PRESENT) || s.owner != nix::OWN_I2C) {
        return false;
    }
    g_w.phase = W_DARKENING;
    g_w.startedUtc = tk::utc();
    g_w.attempts = 0;
    g_wPhaseMs = millis();
    g_needDraw = true;
    if (g_menuOpen) {
        g_menuOpen = false;
        g_adjusting = false;
        ui::hold(false);
    }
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
}

} // namespace app
