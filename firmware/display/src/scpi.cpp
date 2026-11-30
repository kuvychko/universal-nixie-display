// SPDX-License-Identifier: MIT
#include "scpi.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <string.h>

#include "app.h"
#include "dekatron_client.h"
#include "netsync.h"
#include "nixie_client.h"
#include "settings.h"
#include "timekeeper.h"
#include "ui.h"

namespace scpi {

namespace {

// ---------------------------------------------------------------- error queue

constexpr int QUEUE_LEN = 10;
struct QueuedError {
    int code;
    char text[72];
};
QueuedError g_queue[QUEUE_LEN];
int g_queueN = 0;

void fail(int code, const char *text) { pushError(code, text); }

// ---------------------------------------------------------------- parsing (as nanovolt-divider)

constexpr int MAX_PARAMS = 8;
constexpr int MAX_NODES = 5;

struct Ctx {
    const char *params[MAX_PARAMS];
    int nparams;
    String resp;
};

typedef void (*Handler)(Ctx &);

struct Command {
    const char *pattern; // nodes separated by ':', optional nodes in [brackets]; '?' = query form
    Handler fn;
};

// True if `tok` is the long form or the short form (the leading upper-case letters) of `node`.
bool nodeMatch(const char *node, size_t nodeLen, const char *tok, size_t tokLen)
{
    size_t shortLen = 0;
    while (shortLen < nodeLen && !islower((unsigned char)node[shortLen])) {
        shortLen++;
    }
    if (tokLen != nodeLen && tokLen != shortLen) {
        return false;
    }
    return strncasecmp(node, tok, tokLen) == 0;
}

struct Node {
    const char *s;
    size_t len;
    bool optional;
};

int splitPattern(const char *p, Node *nodes)
{
    int n = 0;
    while (*p && n < MAX_NODES) {
        const char *end = strchr(p, ':');
        size_t len = end ? size_t(end - p) : strlen(p);
        Node &nd = nodes[n++];
        nd.optional = p[0] == '[';
        nd.s = nd.optional ? p + 1 : p;
        nd.len = nd.optional ? len - 2 : len;
        if (!end) {
            break;
        }
        p = end + 1;
    }
    return n;
}

bool matchFrom(const Node *pat, int np, int pi, const Node *hdr, int nh, int hi)
{
    if (pi == np) {
        return hi == nh;
    }
    if (pat[pi].optional && matchFrom(pat, np, pi + 1, hdr, nh, hi)) {
        return true;
    }
    return hi < nh && nodeMatch(pat[pi].s, pat[pi].len, hdr[hi].s, hdr[hi].len) &&
           matchFrom(pat, np, pi + 1, hdr, nh, hi + 1);
}

bool headerMatch(const char *pattern, const char *header, size_t headerLen)
{
    const size_t plen = strlen(pattern);
    const bool pq = pattern[plen - 1] == '?';
    const bool hq = headerLen && header[headerLen - 1] == '?';
    if (pq != hq) {
        return false;
    }
    if (hq) {
        headerLen--;
    }
    if (pattern[0] == '*') {
        return headerLen == plen - pq && strncasecmp(pattern, header, headerLen) == 0;
    }
    char pbuf[48];
    strlcpy(pbuf, pattern, sizeof(pbuf));
    if (pq) {
        pbuf[plen - 1] = '\0';
    }
    Node pat[MAX_NODES], hdr[MAX_NODES];
    const int np = splitPattern(pbuf, pat);
    if (headerLen && header[0] == ':') {
        header++, headerLen--;
    }
    int nh = 0;
    const char *p = header, *end = header + headerLen;
    while (p < end && nh < MAX_NODES) {
        const char *c = (const char *)memchr(p, ':', end - p);
        const char *e = c ? c : end;
        hdr[nh++] = {p, size_t(e - p), false};
        p = e + 1;
    }
    return matchFrom(pat, np, 0, hdr, nh, 0);
}

bool paramIs(const char *param, const char *keyword) { return nodeMatch(keyword, strlen(keyword), param, strlen(param)); }

bool parseDouble(const char *p, double &v)
{
    char *end;
    v = strtod(p, &end);
    return end != p && *end == '\0' && isfinite(v);
}

bool needParams(Ctx &c, int lo, int hi)
{
    if (c.nparams >= lo && c.nparams <= hi) {
        return true;
    }
    fail(c.nparams < lo ? -109 : -108, c.nparams < lo ? "Missing parameter" : "Parameter not allowed");
    return false;
}

// A number that must fit the field it is sent in. Out of range for the field is a local error;
// within the field, the controller judges the documented range (never clamped, either side).
bool num(Ctx &c, int i, double scale, double lo, double hi, long &out)
{
    double v;
    if (!parseDouble(c.params[i], v)) {
        fail(-104, "Data type error");
        return false;
    }
    v = round(v * scale);
    if (v < lo || v > hi) {
        fail(-222, "Data out of range");
        return false;
    }
    out = (long)v;
    return true;
}

int splitQuoted(char *s, char sep, char **out, int max)
{
    int n = 0;
    bool quoted = false;
    out[n++] = s;
    for (char *p = s; *p; p++) {
        if (*p == '"') {
            quoted = !quoted;
        } else if (*p == sep && !quoted) {
            *p = '\0';
            if (n == max) {
                return -1;
            }
            out[n++] = p + 1;
        }
    }
    return n;
}

char *trim(char *s)
{
    while (isspace((unsigned char)*s)) {
        s++;
    }
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) {
        *--e = '\0';
    }
    return s;
}

void put16(uint8_t *p, long v) { p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF; }
void put32(uint8_t *p, long v) { put16(p, v); put16(p + 2, v >> 16); }

// ---------------------------------------------------------------- dekatron

void report(int r)
{
    char b[72];
    if (r == dek::E_OK) {
        return;
    }
    if (r == dekc::R_BUS || r == dekc::R_TIMEOUT) {
        snprintf(b, sizeof(b), "Hardware error;dekatron %s", r == dekc::R_BUS ? "I2C" : "no confirmation");
        fail(-240, b);
    } else {
        snprintf(b, sizeof(b), "Execution error;dekatron %s", dekc::resultName(r));
        fail(-200, b);
    }
}

// Output commands need DISP:MODE REMOTE: in PRESET the app owns the tubes (plan §6).
bool owned()
{
    if (app::remote()) {
        return true;
    }
    fail(-221, "Settings conflict;display in PRESET mode (DISP:MODE REMOTE)");
    return false;
}

void send(uint8_t op, const uint8_t *payload = nullptr, uint8_t len = 0)
{
    if (op == dek::OP_PING || owned()) {
        report(dekc::command(op, payload, len));
    }
}

void dekSimple(Ctx &c, uint8_t op)
{
    if (needParams(c, 0, 0)) {
        send(op);
    }
}
void dekPing(Ctx &c) { dekSimple(c, dek::OP_PING); }
void dekLight(Ctx &c) { dekSimple(c, dek::OP_LIGHT); }
void dekDark(Ctx &c) { dekSimple(c, dek::OP_DARK); }
void dekHome(Ctx &c) { dekSimple(c, dek::OP_HOME); }
void dekStop(Ctx &c) { dekSimple(c, dek::OP_STOP); }
// Clearing a fault is an operator action, not display content: allowed in PRESET too.
void dekClear(Ctx &c)
{
    if (!needParams(c, 0, 0)) {
        return;
    }
    if (app::remote()) {
        report(dekc::command(dek::OP_CLEAR_FAULT));
    } else {
        app::clearFaults();
    }
}
void dekExercise(Ctx &c) { dekSimple(c, dek::OP_EXERCISE); }

// DEK:POS k[,SHORt|FWD|REV]
void dekPos(Ctx &c)
{
    long k;
    if (!needParams(c, 1, 2) || !num(c, 0, 1, 0, 255, k)) {
        return;
    }
    uint8_t d[2] = {(uint8_t)k, 0};
    if (c.nparams == 2) {
        if (paramIs(c.params[1], "FWD")) {
            d[1] = 1;
        } else if (paramIs(c.params[1], "REV")) {
            d[1] = 2;
        } else if (!paramIs(c.params[1], "SHORt")) {
            return fail(-224, "Illegal parameter value");
        }
    }
    send(dek::OP_MOVE_TO, d, 2);
}

// DEK:STEP n
void dekStep(Ctx &c)
{
    long n;
    if (!needParams(c, 1, 1) || !num(c, 0, 1, -32768, 32767, n)) {
        return;
    }
    uint8_t d[2];
    put16(d, n);
    send(dek::OP_MOVE_RELATIVE, d, 2);
}

// DEK:ROT steps_per_s (decimals: 0.01 steps/s)
void dekRot(Ctx &c)
{
    long r;
    if (!needParams(c, 1, 1) || !num(c, 0, 100, -2147483648.0, 2147483647.0, r)) {
        return;
    }
    uint8_t d[4];
    put32(d, r);
    send(dek::OP_ROTATE, d, 4);
}

// DEK:MOTion move_rate,accel
void dekMotion(Ctx &c)
{
    long r, a;
    if (!needParams(c, 2, 2) || !num(c, 0, 1, 0, 65535, r) || !num(c, 1, 1, 0, 65535, a)) {
        return;
    }
    uint8_t d[4];
    put16(d, r);
    put16(d + 2, a);
    send(dek::OP_SET_MOTION, d, 4);
}

// DEK:EFF SWING,centre,amp,period_s | BOUNCE,a,b,rate | SPIN,start,end,accel,turns
void dekEffect(Ctx &c)
{
    if (c.nparams < 1) {
        return fail(-109, "Missing parameter");
    }
    long a, b, r, t;
    uint8_t d[8];
    if (paramIs(c.params[0], "SWING")) {
        if (!needParams(c, 4, 4) || !num(c, 1, 1, 0, 255, a) || !num(c, 2, 1, 0, 255, b) ||
            !num(c, 3, 1000, 0, 65535, r)) {
            return;
        }
        d[0] = a, d[1] = b;
        put16(d + 2, r);
        send(dek::OP_SWING, d, 4);
    } else if (paramIs(c.params[0], "BOUNCE")) {
        if (!needParams(c, 4, 4) || !num(c, 1, 1, 0, 255, a) || !num(c, 2, 1, 0, 255, b) ||
            !num(c, 3, 1, 0, 65535, r)) {
            return;
        }
        d[0] = a, d[1] = b;
        put16(d + 2, r);
        send(dek::OP_BOUNCE, d, 4);
    } else if (paramIs(c.params[0], "SPIN")) {
        if (!needParams(c, 5, 5) || !num(c, 1, 1, 0, 65535, a) || !num(c, 2, 1, 0, 65535, b) ||
            !num(c, 3, 1, 0, 65535, r) || !num(c, 4, 1, 0, 255, t)) {
            return;
        }
        put16(d, a);
        put16(d + 2, b);
        put16(d + 4, r);
        d[6] = t;
        send(dek::OP_SPIN, d, 7);
    } else {
        fail(-224, "Illegal parameter value");
    }
}

constexpr long DEFAULT_RATE = 2000; // wedge/eye sweep rate when not given: the solid look

// DEK:WEDGE a,b[,rate], bookends in cathodes (0.01 resolution)
void dekWedge(Ctx &c)
{
    long a, b, r = DEFAULT_RATE;
    if (!needParams(c, 2, 3) || !num(c, 0, 100, 0, 65535, a) || !num(c, 1, 100, 0, 65535, b) ||
        (c.nparams == 3 && !num(c, 2, 1, 0, 65535, r))) {
        return;
    }
    uint8_t d[6];
    put16(d, a);
    put16(d + 2, b);
    put16(d + 4, r);
    send(dek::OP_WEDGE, d, 6);
}

// DEK:EYE centre,half_width[,rate]: centred wedge, half-width in cathodes
void dekEye(Ctx &c)
{
    long k, h, r = DEFAULT_RATE;
    if (!needParams(c, 2, 3) || !num(c, 0, 1, 0, 255, k) || !num(c, 1, 100, 0, 65535, h) ||
        (c.nparams == 3 && !num(c, 2, 1, 0, 65535, r))) {
        return;
    }
    uint8_t d[5];
    d[0] = k;
    put16(d + 1, h);
    put16(d + 3, r);
    send(dek::OP_WEDGE_CENTRED, d, 5);
}

// DEK:GAUGE value, in cathodes (0-10)
void dekGauge(Ctx &c)
{
    long v;
    if (!needParams(c, 1, 1) || !num(c, 0, 100, 0, 65535, v)) {
        return;
    }
    uint8_t d[2];
    put16(d, v);
    send(dek::OP_GAUGE, d, 2);
}

// DEK:IDXcheck open_ms,limit_ms
void dekIndexCheck(Ctx &c)
{
    long o, l;
    if (!needParams(c, 2, 2) || !num(c, 0, 1, 0, 65535, o) || !num(c, 1, 1, 0, 65535, l)) {
        return;
    }
    uint8_t d[4];
    put16(d, o);
    put16(d + 2, l);
    send(dek::OP_SET_INDEX_CHECK, d, 4);
}

// DEK:STAT? -> key=value fields, named as on the controller's own console where they exist.
void dekStat(Ctx &c)
{
    dek::Status s;
    if (!dekc::readStatus(&s)) {
        return report(dekc::R_BUS);
    }
    static const char *pw[] = {"dark", "striking", "lit"};
    static const char *dr[] = {"boot", "command", "fault", "master_loss", "hold_limit", "index_lost"};
    static const char *md[] = {"idle", "home", "queue", "rotate", "swing", "bounce", "spin", "wedge", "exercise"};
    static const char *fl[] = {"none", "vin", "en_low", "hv_low", "strike_timeout", "index_timeout"};
    char b[640];
    snprintf(b, sizeof(b),
             "protocol=%u fw=%u.%u boots=%u t_ms=%lu seq=%u err=%s owner=%s power=%s fault=%s dark_reason=%s "
             "pos=%u valid=%d mode=%s queue=%d busy=%d pgood=%d hv_en=%d master_loss=%d exercise_due=%d "
             "wdt_reset=%d recovering=%d idx_exp=%u idx_obs=%u home_fail=%u mismatch=%u dwell_ms=%lu rate=%.1f "
             "slow_run_s=%lu hv=%.1f vin=%.1f rtn=%.1f skips=%u sense_misses=%u idx_late=%u "
             "recovery_failures=%u last_skip=%d trips=%u",
             s.protocol, s.firmware >> 8, s.firmware & 0xFF, s.boot_count, (unsigned long)s.uptime_ms, s.cmd_seq,
             dekc::resultName(s.last_error), s.owner == dek::OWN_USB ? "usb" : "i2c", s.power < 3 ? pw[s.power] : "?",
             s.fault < 6 ? fl[s.fault] : "?", s.dark_reason < 6 ? dr[s.dark_reason] : "?", s.position,
             (s.flags & dek::FL_POSITION_VALID) ? 1 : 0, s.mode < 9 ? md[s.mode] : "?", s.queue,
             (s.flags & dek::FL_BUSY) ? 1 : 0, (s.flags & dek::FL_PGOOD) ? 1 : 0, (s.flags & dek::FL_HV_EN) ? 1 : 0,
             (s.flags & dek::FL_MASTER_LOSS) ? 1 : 0, (s.flags & dek::FL_EXERCISE_DUE) ? 1 : 0,
             (s.flags & dek::FL_WATCHDOG_RESET) ? 1 : 0, (s.flags & dek::FL_RECOVERING) ? 1 : 0, s.idx_expected,
             s.idx_observed, s.home_failures, s.idx_mismatches, (unsigned long)s.dwell_ms, s.rate_dsps / 10.0f,
             (unsigned long)s.slow_run_s, s.hv_dv / 10.0f, s.vin_dv / 10.0f, s.rtn_dv / 10.0f, s.skips,
             s.sense_misses, s.idx_late, s.recovery_failures, s.last_skip, s.trips);
    c.resp = b;
}

// ---------------------------------------------------------------- diagnostics

// DIAG:I2C? -> bus counters since boot, dekatron then nixie
void diagI2c(Ctx &c)
{
    char b[320];
    int n = 0;
    const char *who[2] = {"dek", "nix"};
    ctl::Stats st[2] = {dekc::stats(), nixc::stats()};
    for (int i = 0; i < 2; i++) {
        const ctl::Stats &s = st[i];
        n += snprintf(b + n, sizeof(b) - n,
                      "%s%s_reads=%lu %s_read_err=%lu %s_writes=%lu %s_write_err=%lu %s_bad_status=%lu "
                      "%s_confirm_timeout=%lu",
                      i ? " " : "", who[i], (unsigned long)s.reads, who[i], (unsigned long)s.read_errors, who[i],
                      (unsigned long)s.writes, who[i], (unsigned long)s.write_errors, who[i],
                      (unsigned long)s.bad_status, who[i], (unsigned long)s.confirm_timeouts);
    }
    snprintf(b + n, sizeof(b) - n, " poll=%d", dekc::polling() ? 1 : 0);
    c.resp = b;
}

// DIAG:DEK:RAW? "hex" -> the controller's verdict on an arbitrary frame (error-path tests)
void diagRaw(Ctx &c)
{
    if (!needParams(c, 1, 1)) {
        return;
    }
    const char *h = c.params[0];
    size_t n = strlen(h);
    uint8_t f[18];
    if (n == 0 || n % 2 || n / 2 > sizeof(f)) {
        return fail(-224, "Illegal parameter value");
    }
    for (size_t i = 0; i < n / 2; i++) {
        char two[3] = {h[2 * i], h[2 * i + 1], 0};
        char *end;
        f[i] = (uint8_t)strtoul(two, &end, 16);
        if (*end) {
            return fail(-224, "Illegal parameter value");
        }
    }
    if (owned()) {
        c.resp = dekc::resultName(dekc::raw(f, n / 2));
    }
}

// DIAG:DEK:POLL ON|OFF: off stops the status polling, to test the controller's master loss.
void diagPoll(Ctx &c)
{
    if (!needParams(c, 1, 1)) {
        return;
    }
    if (paramIs(c.params[0], "ON") || !strcmp(c.params[0], "1")) {
        dekc::setPolling(true);
    } else if (paramIs(c.params[0], "OFF") || !strcmp(c.params[0], "0")) {
        dekc::setPolling(false);
    } else {
        fail(-224, "Illegal parameter value");
    }
}
void diagPollQ(Ctx &c) { c.resp = dekc::polling() ? "1" : "0"; }

// ---------------------------------------------------------------- nixie

void nixReport(int r)
{
    char b[72];
    if (r == nix::E_OK) {
        return;
    }
    if (r == nixc::R_BUS || r == nixc::R_TIMEOUT) {
        snprintf(b, sizeof(b), "Hardware error;nixie %s", r == nixc::R_BUS ? "I2C" : "no confirmation");
        fail(-240, b);
    } else {
        snprintf(b, sizeof(b), "Execution error;nixie %s", ctl::resultName(r));
        fail(-200, b);
    }
}

void nixSend(uint8_t op, const uint8_t *payload = nullptr, uint8_t len = 0)
{
    if (op == nix::OP_PING || owned()) {
        nixReport(nixc::command(op, payload, len));
    }
}

void nixPing(Ctx &c)
{
    if (needParams(c, 0, 0)) {
        nixSend(nix::OP_PING);
    }
}

void nixClear(Ctx &c)
{
    if (!needParams(c, 0, 0)) {
        return;
    }
    if (app::remote()) {
        nixReport(nixc::command(nix::OP_CLEAR_FAULT));
    } else {
        app::clearFaults();
    }
}

// NIX:HV ON|OFF
void nixHv(Ctx &c)
{
    if (!needParams(c, 1, 1)) {
        return;
    }
    if (paramIs(c.params[0], "ON") || !strcmp(c.params[0], "1")) {
        nixSend(nix::OP_HV_ON);
    } else if (paramIs(c.params[0], "OFF") || !strcmp(c.params[0], "0")) {
        nixSend(nix::OP_HV_OFF);
    } else {
        fail(-224, "Illegal parameter value");
    }
}

// NIX:RAW "012345"[,points]: six characters 0-9, '-' or ' ' dark; points as a number (0x for hex)
void nixRaw(Ctx &c)
{
    if (!needParams(c, 1, 2)) {
        return;
    }
    nixc::Frame f;
    if (!nixc::textFrame(c.params[0], f)) {
        return fail(-224, "Illegal parameter value;six of 0-9, - or space");
    }
    if (c.nparams == 2) {
        char *end;
        unsigned long p = strtoul(c.params[1], &end, 0);
        if (*end || p > 0xFFFF) {
            return fail(-222, "Data out of range");
        }
        f.points = (uint16_t)p; // bits 12-15 go on to the controller, which rejects them (range)
    }
    if (owned()) {
        nixReport(nixc::frame(f));
    }
}

// NIX:BRIGhtness d: 0 or 8-255, judged by the controller. In PRESET it is the saved setting.
void nixBright(Ctx &c)
{
    long d;
    if (!needParams(c, 1, 1) || !num(c, 0, 1, 0, 255, d)) {
        return;
    }
    if (app::remote()) {
        nixReport(nixc::brightness((uint8_t)d));
    } else if (d < nix::BRIGHTNESS_MIN) {
        fail(-222, "Data out of range;8-255 in PRESET mode");
    } else {
        app::setBrightness((uint8_t)d);
    }
}
void nixBrightQ(Ctx &c) { c.resp = String(settings::get().brightness); }

// DISP:BRIGhtness d: the TFT backlight while awake, 8-255 (saved). Asleep it is at most 30; while
// the WWVB receiver listens it is off.
void dispBright(Ctx &c)
{
    long d;
    if (!needParams(c, 1, 1) || !num(c, 0, 1, 8, 255, d)) {
        return;
    }
    app::setTftBrightness((uint8_t)d);
}
void dispBrightQ(Ctx &c) { c.resp = String(settings::get().tftBright); }

// NIX:STAT? -> key=value fields, named as on the controller's own console where they exist.
void nixStat(Ctx &c)
{
    nix::Status s;
    if (!nixc::readStatus(&s)) {
        return nixReport(nixc::R_BUS);
    }
    static const char *fl[] = {"none", "hv_over", "sw12_low", "chain"};
    static const char *orr[] = {"boot", "command", "fault", "master_loss"};
    static const char *ws[] = {"idle", "receiving", "received", "failed", "cancelled", "bus_error"};
    char dg[7];
    for (int i = 0; i < 6; i++) {
        dg[i] = s.digit[i] <= 9 ? '0' + s.digit[i] : '-';
    }
    dg[6] = 0;
    char b[700];
    snprintf(b, sizeof(b),
             "protocol=%u fw=%u.%u boots=%u t_ms=%lu seq=%u err=%s owner=%s hv=%u fault=%s off_reason=%s "
             "chain_ok=%d nix12_en=%d master_loss=%d wdt_reset=%d wwvb_present=%d wwvb_busy=%d bl=%u "
             "frame=%s points=0x%03X hv_v=%.1f hv_peak_v=%.1f sw12=%.2f enc=%d presses=%u releases=%u "
             "button=%u wwvb=%s status0=0x%02X attempts=%u rx=20%02u-%02u-%02uT%02u:%02u:%02uZ "
             "dst_next=%02u-%02u,0x%02X irq_ms=%lu receptions=%u",
             s.protocol, s.firmware >> 8, s.firmware & 0xFF, s.boot_count, (unsigned long)s.uptime_ms, s.cmd_seq,
             ctl::resultName(s.last_error), s.owner == nix::OWN_USB ? "usb" : "i2c", s.hv,
             s.fault < 4 ? fl[s.fault] : "?", s.off_reason < 4 ? orr[s.off_reason] : "?",
             (s.flags & nix::FL_CHAIN_OK) ? 1 : 0, (s.flags & nix::FL_NIX12_EN) ? 1 : 0,
             (s.flags & nix::FL_MASTER_LOSS) ? 1 : 0, (s.flags & nix::FL_WATCHDOG_RESET) ? 1 : 0,
             (s.flags & nix::FL_WWVB_PRESENT) ? 1 : 0, (s.flags & nix::FL_WWVB_BUSY) ? 1 : 0, s.brightness, dg,
             s.points, s.hv_dv / 10.0f, s.hv_peak_dv / 10.0f, s.sw12_cv / 100.0f, s.enc_count, s.enc_presses,
             s.enc_releases, s.enc_button, s.wwvb_state < 6 ? ws[s.wwvb_state] : "?", s.wwvb_status0,
             s.wwvb_attempts, s.wwvb_year, s.wwvb_month, s.wwvb_day, s.wwvb_hour, s.wwvb_minute, s.wwvb_second,
             s.wwvb_dst_month, s.wwvb_dst_day, s.wwvb_dst_hour, (unsigned long)s.wwvb_irq_ms, s.wwvb_receptions);
    c.resp = b;
}

// ---------------------------------------------------------------- display

// DISP:MODE PRESet|REMote
void dispMode(Ctx &c)
{
    if (!needParams(c, 1, 1)) {
        return;
    }
    if (paramIs(c.params[0], "PRESet")) {
        app::setRemote(false);
    } else if (paramIs(c.params[0], "REMote")) {
        app::setRemote(true);
    } else {
        fail(-224, "Illegal parameter value");
    }
}
void dispModeQ(Ctx &c) { c.resp = app::remote() ? "REMOTE" : "PRESET"; }

// DISP:PRESet CLOCk|COLLatz|PRIMes|KAPRekar|PI|LOGistic|DIGPi|DIGE|PENDulum|DPENdulum|BASes|SIMPlex|
// ANNeal|TSP (also takes the display to PRESET)
void dispPreset(Ctx &c)
{
    app::Preset p;
    if (!needParams(c, 1, 1)) {
        return;
    }
    if (!app::presetByName(c.params[0], p)) {
        return fail(-224, "Illegal parameter value");
    }
    app::setPreset(p);
}
void dispPresetQ(Ctx &c) { c.resp = app::presetName(app::preset()); }

// DISP:SLEep: tubes dark now (PRESET only); DISP:WAKE; DISP:SLEep? 1 while asleep.
void dispSleep(Ctx &c)
{
    if (app::remote()) {
        return fail(-221, "Settings conflict;display in REMOTE mode");
    }
    app::sleepNow();
}
void dispWake(Ctx &c) { app::wake(); }
void dispSleepQ(Ctx &c) { c.resp = app::asleep() ? "1" : "0"; }

// DISP:SPEed i: the current mode's speed setting, 0 to count-1 (for most modes x1/4, x1/2, x1,
// x2, x4, x8; Digits, pi and Primes their rates); saved per mode. DISP:SPEed? "i,count,label".
void dispSpeed(Ctx &c)
{
    long i;
    if (!needParams(c, 1, 1) || !num(c, 0, 1, 0, 255, i)) {
        return;
    }
    if (!app::speedCount()) {
        return fail(-221, "Settings conflict;this mode has no speed");
    }
    if (i >= app::speedCount()) {
        return fail(-222, "Data out of range;0 to count-1, see DISP:SPEed?");
    }
    if (!app::setSpeed((int)i)) {
        return fail(-200, "Execution error;NVS write failed");
    }
}
void dispSpeedQ(Ctx &c)
{
    char b[16];
    app::speedLabel(b, sizeof(b));
    c.resp = String(app::speedIndex()) + "," + String(app::speedCount()) + "," + b;
}

// SYST:SLEep 0|5|15|30|60: minutes without knob or touch input before the tubes go dark; 0 never.
void systSleep(Ctx &c)
{
    long m;
    if (!needParams(c, 1, 1) || !num(c, 0, 1, 0, 255, m)) {
        return;
    }
    if (m != 0 && m != 5 && m != 15 && m != 30 && m != 60) {
        return fail(-224, "Illegal parameter value;0, 5, 15, 30 or 60");
    }
    app::setSleepMinutes((uint8_t)m);
}
void systSleepQ(Ctx &c) { c.resp = String(settings::get().sleepMin); }

// SYST:NIGHt h,m,h,m | ON | OFF: tubes dark from the first local time to the second.
void systNight(Ctx &c)
{
    const settings::Settings &s = settings::get();
    if (c.nparams == 1 && paramIs(c.params[0], "ON")) {
        return app::setNight(true, s.nightStartMin, s.nightEndMin);
    }
    if (c.nparams == 1 && paramIs(c.params[0], "OFF")) {
        return app::setNight(false, s.nightStartMin, s.nightEndMin);
    }
    long h, m, eh, em;
    if (!needParams(c, 4, 4) || !num(c, 0, 1, 0, 23, h) || !num(c, 1, 1, 0, 59, m) || !num(c, 2, 1, 0, 23, eh) ||
        !num(c, 3, 1, 0, 59, em)) {
        return;
    }
    if (h * 60 + m == eh * 60 + em) {
        return fail(-224, "Illegal parameter value;start and end equal");
    }
    app::setNight(true, h * 60 + m, eh * 60 + em);
}

// SYST:NIGHt? -> ON|OFF,h,m,h,m
void systNightQ(Ctx &c)
{
    const settings::Settings &s = settings::get();
    char b[32];
    snprintf(b, sizeof(b), "%s,%u,%u,%u,%u", s.nightOn ? "ON" : "OFF", s.nightStartMin / 60, s.nightStartMin % 60,
             s.nightEndMin / 60, s.nightEndMin % 60);
    c.resp = b;
}

// ---------------------------------------------------------------- time

bool currentCivil(civil::Time &t)
{
    uint32_t u = tk::utc();
    t = civil::fromUnix(u ? u : civil::toUnix(2000, 1, 1, 0, 0, 0));
    return u != 0;
}

bool setTime(uint32_t t)
{
    if (!tk::setUtc(t)) {
        fail(-240, "Hardware error;RTC write failed");
        return false;
    }
    return true;
}

// SYST:TIME h,m,s (UTC). Keeps the date; with no date known it is 2000-01-01 until SYST:DATE.
void systTime(Ctx &c)
{
    long h, m, s;
    if (!needParams(c, 3, 3) || !num(c, 0, 1, 0, 23, h) || !num(c, 1, 1, 0, 59, m) || !num(c, 2, 1, 0, 59, s)) {
        return;
    }
    civil::Time t;
    currentCivil(t);
    setTime(civil::toUnix(t.year, t.month, t.day, h, m, s));
}

// SYST:DATE y,m,d (UTC). Keeps the time of day.
void systDate(Ctx &c)
{
    long y, mo, d;
    if (!needParams(c, 3, 3) || !num(c, 0, 1, 2000, 2099, y) || !num(c, 1, 1, 1, 12, mo) ||
        !num(c, 2, 1, 1, 31, d)) {
        return;
    }
    if (!civil::valid(y, mo, d, 0, 0, 0)) {
        return fail(-222, "Data out of range;no such date");
    }
    civil::Time t;
    currentCivil(t);
    setTime(civil::toUnix(y, mo, d, t.hour, t.minute, t.second));
}

void systTimeQ(Ctx &c)
{
    civil::Time t;
    if (!currentCivil(t)) {
        return fail(-200, "Execution error;time not set");
    }
    char b[16];
    snprintf(b, sizeof(b), "%u,%u,%u", t.hour, t.minute, t.second);
    c.resp = b;
}

void systDateQ(Ctx &c)
{
    civil::Time t;
    if (!currentCivil(t)) {
        return fail(-200, "Execution error;time not set");
    }
    char b[16];
    snprintf(b, sizeof(b), "%d,%u,%u", t.year, t.month, t.day);
    c.resp = b;
}

// SYST:TZ offset_min[,NONE|US]: standard-time offset from UTC, and the DST rule
void systTz(Ctx &c)
{
    long m;
    if (!needParams(c, 1, 2) || !num(c, 0, 1, -720, 840, m)) {
        return;
    }
    uint8_t rule = settings::get().dst;
    if (c.nparams == 2) {
        if (paramIs(c.params[1], "US")) {
            rule = settings::DSTR_US;
        } else if (paramIs(c.params[1], "NONE")) {
            rule = settings::DSTR_NONE;
        } else {
            return fail(-224, "Illegal parameter value");
        }
    }
    settings::get().tzMin = (int16_t)m;
    settings::get().dst = rule;
    if (!settings::save()) {
        fail(-200, "Execution error;NVS write failed");
    }
}

void systTzQ(Ctx &c)
{
    char b[24];
    snprintf(b, sizeof(b), "%d,%s", settings::get().tzMin, settings::get().dst == settings::DSTR_US ? "US" : "NONE");
    c.resp = b;
}

// RTC? -> utc,osf,temp_c,present  (utc "-" if unknown)
void rtcQ(Ctx &c)
{
    char t[24];
    tk::formatUtc(t, tk::utc());
    char b[80];
    snprintf(b, sizeof(b), "%s,%d,%.2f,%d,0x%02X,0x%02X", t, tk::rtcOsf() ? 1 : 0, tk::rtcTempC(),
             tk::rtcPresent() ? 1 : 0, tk::rtcControl(), tk::rtcStatus());
    c.resp = b;
}

// ---------------------------------------------------------------- WWVB

void wwvbSync(Ctx &c)
{
    if (needParams(c, 0, 0) && !app::wwvbSync()) {
        fail(-200, "Execution error;WWVB: no receiver, nixie not answering, or a window running");
    }
}

void wwvbAbort(Ctx &c)
{
    if (needParams(c, 0, 0)) {
        app::wwvbCancel();
    }
}

// WWVB:STAT? -> phase,last_result,last_sync_utc,delta_ms,attempts
void wwvbStat(Ctx &c)
{
    static const char *ph[] = {"idle", "darkening", "receiving", "setting"};
    static const char *ws[] = {"none", "receiving", "received", "failed", "cancelled", "bus_error"};
    app::WwvbInfo w = app::wwvbInfo();
    char t[24];
    tk::formatUtc(t, w.lastSyncUtc);
    char d[16] = "-";
    if (w.lastDeltaMs != INT32_MIN) {
        snprintf(d, sizeof(d), "%ld", (long)w.lastDeltaMs);
    }
    char b[96];
    snprintf(b, sizeof(b), "%s,%s,%s,%s,%u", ph[w.phase],
             w.lastResult == 0xFF ? "timeout" : w.lastResult < 6 ? ws[w.lastResult] : "?", t, d, w.attempts);
    c.resp = b;
}

// WWVB:WINDow h,m | OFF : nightly window start, local time
void wwvbWindow(Ctx &c)
{
    if (c.nparams == 1 && paramIs(c.params[0], "OFF")) {
        settings::get().wwvbNightly = false;
    } else {
        // WWVB:WIND h,m[,h,m]: start, and the end (kept if not given). Equal times are no window.
        long h, m, eh = 0, em = 0;
        if (!needParams(c, 2, 4) || c.nparams == 3 || !num(c, 0, 1, 0, 23, h) || !num(c, 1, 1, 0, 59, m) ||
            (c.nparams == 4 && (!num(c, 2, 1, 0, 23, eh) || !num(c, 3, 1, 0, 59, em)))) {
            if (c.nparams == 3) {
                fail(-109, "Missing parameter;end needs hour and minute");
            }
            return;
        }
        uint16_t end = c.nparams == 4 ? eh * 60 + em : settings::get().wwvbEndMin;
        if (end == h * 60 + m) {
            return fail(-224, "Illegal parameter value;start and end equal");
        }
        settings::get().wwvbNightly = true;
        settings::get().wwvbMin = h * 60 + m;
        settings::get().wwvbEndMin = end;
    }
    if (!settings::save()) {
        fail(-200, "Execution error;NVS write failed");
    }
}

void wwvbWindowQ(Ctx &c)
{
    const settings::Settings &s = settings::get();
    char b[24];
    if (s.wwvbNightly) {
        snprintf(b, sizeof(b), "%u,%u,%u,%u", s.wwvbMin / 60, s.wwvbMin % 60, s.wwvbEndMin / 60, s.wwvbEndMin % 60);
    } else {
        snprintf(b, sizeof(b), "OFF");
    }
    c.resp = b;
}

// ---------------------------------------------------------------- network time

// SYST:WIFI "ssid"[,"password"] | OFF. Saved; the password is never reported back. Quotes are
// stripped and cannot be part of either (README, "Network time").
void systWifi(Ctx &c)
{
    settings::Settings &st = settings::get();
    if (c.nparams == 1 && paramIs(c.params[0], "OFF")) {
        netsync::abort();
        st.wifiSsid[0] = 0;
        st.wifiPass[0] = 0;
    } else {
        if (!needParams(c, 1, 2)) {
            return;
        }
        const char *pass = c.nparams == 2 ? c.params[1] : "";
        size_t ns = strlen(c.params[0]), np = strlen(pass);
        if (ns < 1 || ns >= sizeof(st.wifiSsid)) {
            return fail(-224, "Illegal parameter value;SSID 1-32 characters");
        }
        if (np != 0 && (np < 8 || np >= sizeof(st.wifiPass))) {
            return fail(-224, "Illegal parameter value;password none or 8-64 characters");
        }
        strlcpy(st.wifiSsid, c.params[0], sizeof(st.wifiSsid));
        strlcpy(st.wifiPass, pass, sizeof(st.wifiPass));
    }
    if (!settings::save()) {
        fail(-200, "Execution error;NVS write failed");
    }
}

// SYST:WIFI? -> "ssid",<1 if a password is saved> | OFF
void systWifiQ(Ctx &c)
{
    const settings::Settings &st = settings::get();
    if (!st.wifiSsid[0]) {
        c.resp = "OFF";
        return;
    }
    char b[48];
    snprintf(b, sizeof(b), "\"%s\",%d", st.wifiSsid, st.wifiPass[0] ? 1 : 0);
    c.resp = b;
}

void ntpSync(Ctx &c)
{
    if (needParams(c, 0, 0) && !app::ntpSync()) {
        fail(-200, "Execution error;NTP: no network set, low RAM, a sync or a WWVB window running");
    }
}

void ntpAbort(Ctx &c)
{
    if (needParams(c, 0, 0)) {
        netsync::abort();
    }
}

// NTP:STAT? -> phase,last_result,last_sync_utc,delta_ms,rssi_dbm ("-" where none)
void ntpStat(Ctx &c)
{
    netsync::Info n = netsync::info();
    char t[24];
    tk::formatUtc(t, n.lastSyncUtc);
    char d[16] = "-", r[8] = "-";
    if (n.lastDeltaMs != INT32_MIN) {
        snprintf(d, sizeof(d), "%ld", (long)n.lastDeltaMs);
    }
    if (n.rssi != INT8_MIN) {
        snprintf(r, sizeof(r), "%d", n.rssi);
    }
    char b[96];
    snprintf(b, sizeof(b), "%s,%s,%s,%s,%s", netsync::phaseName(n.phase), netsync::resultName(n.lastResult), t, d, r);
    c.resp = b;
}

// NTP:TIME h,m | OFF : the daily sync, local time
void ntpTime(Ctx &c)
{
    settings::Settings &st = settings::get();
    if (c.nparams == 1 && paramIs(c.params[0], "OFF")) {
        st.ntpOn = false;
    } else {
        long h, m;
        if (!needParams(c, 2, 2) || !num(c, 0, 1, 0, 23, h) || !num(c, 1, 1, 0, 59, m)) {
            return;
        }
        st.ntpOn = true;
        st.ntpMin = h * 60 + m;
    }
    if (!settings::save()) {
        fail(-200, "Execution error;NVS write failed");
    }
}

void ntpTimeQ(Ctx &c)
{
    const settings::Settings &st = settings::get();
    char b[16];
    if (st.ntpOn) {
        snprintf(b, sizeof(b), "%u,%u", st.ntpMin / 60, st.ntpMin % 60);
    } else {
        snprintf(b, sizeof(b), "OFF");
    }
    c.resp = b;
}

void ntpServer(Ctx &c)
{
    if (!needParams(c, 1, 1)) {
        return;
    }
    settings::Settings &st = settings::get();
    size_t n = strlen(c.params[0]);
    if (n < 1 || n >= sizeof(st.ntpServer)) {
        return fail(-224, "Illegal parameter value;server 1-47 characters");
    }
    strlcpy(st.ntpServer, c.params[0], sizeof(st.ntpServer));
    if (!settings::save()) {
        fail(-200, "Execution error;NVS write failed");
    }
}

void ntpServerQ(Ctx &c)
{
    c.resp = "\"";
    c.resp += settings::get().ntpServer;
    c.resp += "\"";
}

// NTP:DRIFt? -> count, then per measurement, newest first: utc,delta_ms,interval_s,ppm,temp_c
void ntpDriftQ(Ctx &c)
{
    netsync::Drift d[netsync::DRIFT_N];
    int n = netsync::drift(d, netsync::DRIFT_N);
    c.resp = String(n);
    for (int i = 0; i < n; i++) {
        char t[24], temp[12] = "-";
        tk::formatUtc(t, d[i].utc);
        if (d[i].tempC100 != INT16_MIN) {
            snprintf(temp, sizeof(temp), "%.2f", d[i].tempC100 / 100.0f);
        }
        char b[80];
        snprintf(b, sizeof(b), ",%s,%ld,%lu,%.2f,%s", t, (long)d[i].deltaMs, (unsigned long)d[i].intervalS,
                 netsync::ppm(d[i]), temp);
        c.resp += b;
    }
}

// DIAG:HEAP? -> free internal RAM, its largest free block, the least free since boot (bytes)
void diagHeapQ(Ctx &c)
{
    char b[48];
    snprintf(b, sizeof(b), "%u,%u,%u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
    c.resp = b;
}

// ---------------------------------------------------------------- touch

void diagTouchCal(Ctx &c)
{
    if (needParams(c, 0, 0)) {
        ui::requestTouchCal();
    }
}

struct StrPrint : Print {
    String s;
    size_t write(uint8_t ch) override
    {
        s += (char)ch;
        return 1;
    }
};

// DIAG:TOUCh? -> 0 (not pressed) or 1,raw_x,raw_y,x,y
void diagTouchQ(Ctx &c)
{
    StrPrint p;
    ui::printTouch(p);
    c.resp = p.s;
}

// ---------------------------------------------------------------- system

void idn(Ctx &c)
{
    char b[80];
    snprintf(b, sizeof(b), "UND,Universal Nixie Display,%012llX,%s", ESP.getEfuseMac(), DISP_FW_VERSION);
    c.resp = b;
}

void systErr(Ctx &c)
{
    if (g_queueN == 0) {
        c.resp = "0,\"No error\"";
        return;
    }
    char b[96];
    snprintf(b, sizeof(b), "%d,\"%s\"", g_queue[0].code, g_queue[0].text);
    c.resp = b;
    memmove(g_queue, g_queue + 1, sizeof(g_queue[0]) * (g_queueN - 1));
    g_queueN--;
}

const Command COMMANDS[] = {
    {"*IDN?", idn},
    {"SYSTem:ERRor:[NEXT]?", systErr},
    {"DEKatron:PING", dekPing},
    {"DEKatron:LIGHt", dekLight},
    {"DEKatron:DARK", dekDark},
    {"DEKatron:HOME", dekHome},
    {"DEKatron:STOP", dekStop},
    {"DEKatron:CLEar", dekClear},
    {"DEKatron:EXERcise", dekExercise},
    {"DEKatron:POSition", dekPos},
    {"DEKatron:STEP", dekStep},
    {"DEKatron:ROTate", dekRot},
    {"DEKatron:MOTion", dekMotion},
    {"DEKatron:EFFect", dekEffect},
    {"DEKatron:WEDGe", dekWedge},
    {"DEKatron:EYE", dekEye},
    {"DEKatron:GAUGe", dekGauge},
    {"DEKatron:IDXcheck", dekIndexCheck},
    {"DEKatron:STATus?", dekStat},
    {"NIXie:PING", nixPing},
    {"NIXie:HV", nixHv},
    {"NIXie:CLEar", nixClear},
    {"NIXie:RAW", nixRaw},
    {"NIXie:BRIGhtness", nixBright},
    {"NIXie:BRIGhtness?", nixBrightQ},
    {"NIXie:STATus?", nixStat},
    {"DISPlay:MODE", dispMode},
    {"DISPlay:MODE?", dispModeQ},
    {"DISPlay:PRESet", dispPreset},
    {"DISPlay:PRESet?", dispPresetQ},
    {"DISPlay:BRIGhtness", dispBright},
    {"DISPlay:BRIGhtness?", dispBrightQ},
    {"DISPlay:SLEep", dispSleep},
    {"DISPlay:SLEep?", dispSleepQ},
    {"DISPlay:WAKE", dispWake},
    {"DISPlay:SPEed", dispSpeed},
    {"DISPlay:SPEed?", dispSpeedQ},
    {"SYSTem:SLEep", systSleep},
    {"SYSTem:SLEep?", systSleepQ},
    {"SYSTem:NIGHt", systNight},
    {"SYSTem:NIGHt?", systNightQ},
    {"SYSTem:TIME", systTime},
    {"SYSTem:TIME?", systTimeQ},
    {"SYSTem:DATE", systDate},
    {"SYSTem:DATE?", systDateQ},
    {"SYSTem:TZ", systTz},
    {"SYSTem:TZ?", systTzQ},
    {"RTC?", rtcQ},
    {"WWVB:SYNC", wwvbSync},
    {"WWVB:ABORt", wwvbAbort},
    {"WWVB:STATus?", wwvbStat},
    {"WWVB:WINDow", wwvbWindow},
    {"WWVB:WINDow?", wwvbWindowQ},
    {"SYSTem:WIFI", systWifi},
    {"SYSTem:WIFI?", systWifiQ},
    {"NTP:SYNC", ntpSync},
    {"NTP:ABORt", ntpAbort},
    {"NTP:STATus?", ntpStat},
    {"NTP:TIME", ntpTime},
    {"NTP:TIME?", ntpTimeQ},
    {"NTP:SERVer", ntpServer},
    {"NTP:SERVer?", ntpServerQ},
    {"NTP:DRIFt?", ntpDriftQ},
    {"DIAGnostic:HEAP?", diagHeapQ},
    {"DIAGnostic:TOUCh:CAL", diagTouchCal},
    {"DIAGnostic:TOUCh?", diagTouchQ},
    {"DIAGnostic:I2C?", diagI2c},
    {"DIAGnostic:DEKatron:RAW?", diagRaw},
    {"DIAGnostic:DEKatron:POLL", diagPoll},
    {"DIAGnostic:DEKatron:POLL?", diagPollQ},
};

void executeOne(char *cmd, String &resp)
{
    cmd = trim(cmd);
    if (!*cmd) {
        return;
    }
    size_t hlen = strcspn(cmd, " \t");
    char *args = cmd + hlen;
    if (*args) {
        *args++ = '\0';
    }
    Ctx c;
    c.nparams = 0;
    args = trim(args);
    if (*args) {
        char *parts[MAX_PARAMS];
        c.nparams = splitQuoted(args, ',', parts, MAX_PARAMS);
        if (c.nparams < 0) {
            return fail(-108, "Parameter not allowed;too many");
        }
        for (int i = 0; i < c.nparams; i++) {
            char *p = trim(parts[i]);
            size_t n = strlen(p);
            if (n >= 2 && p[0] == '"' && p[n - 1] == '"') {
                p[n - 1] = '\0', p++;
            }
            c.params[i] = p;
        }
    }
    for (const Command &def : COMMANDS) {
        if (!headerMatch(def.pattern, cmd, strlen(cmd))) {
            continue;
        }
        def.fn(c);
        if (c.resp.length()) {
            if (resp.length()) {
                resp += ';';
            }
            resp += c.resp;
        }
        return;
    }
    fail(-113, "Undefined header");
}

} // namespace

void execute(const char *line, Print &out)
{
    char buf[256];
    strlcpy(buf, line, sizeof(buf));
    char *cmds[8];
    const int n = splitQuoted(buf, ';', cmds, 8);
    if (n < 0) {
        return fail(-100, "Command error;too many commands in one line");
    }
    String resp;
    for (int i = 0; i < n; i++) {
        executeOne(cmds[i], resp);
    }
    if (resp.length()) {
        out.print(resp);
        out.print('\n');
    }
}

void pushError(int code, const char *text)
{
    if (g_queueN == QUEUE_LEN) {
        g_queue[QUEUE_LEN - 1].code = -350;
        strlcpy(g_queue[QUEUE_LEN - 1].text, "Queue overflow", sizeof(g_queue[0].text));
        return;
    }
    g_queue[g_queueN].code = code;
    strlcpy(g_queue[g_queueN].text, text, sizeof(g_queue[g_queueN].text));
    g_queueN++;
}

} // namespace scpi
