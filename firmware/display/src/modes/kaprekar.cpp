// Kaprekar's routine (plan §7.5), in any base 2-10 with 3 or 4 digits: take a number whose digits
// are not all the same, write its digits high-first and low-first (keeping leading zeroes) and
// subtract. Repeat until a number comes back. In base 10 with four digits every start reaches 6174
// within seven steps, and 6174 gives 7641 - 1467 = 6174 again: it is stuck. Other bases are less
// tidy (checked on the PC): with four digits only bases 5 and 10 end on one constant; the others
// fall into cycles, some into two. With three digits even bases end on one constant (011, 132,
// 253, 374, 495), odd bases on a 2-cycle.
//
// Two views, swapped by a touch:
// * steps: the number as digit tiles; copies slide into high-first order, then low-first below,
//   the difference appears under a line and becomes the next number. A column on the left keeps
//   the journey (3524, 3087, 8352, 6174); when a number comes back, its fixed point or cycle is lit.
// * every number: how many steps each start takes to reach its end, with the current start's bar
//   lit, and where the starts end (a constant or a cycle, and how many go to each).
// The top line gives the base and digit count; a touch on it switches 3/4 digits. The knob sets
// the start in the steps view and the base in the every-number view; repdigits (1111, ...) are
// skipped, as they give 0. Tubes 1-4 show the number, tube 6 the step. The dekatron is a gauge of
// the steps so far out of the most any start needs; it spins at a constant, and steps round a
// cycle a part at a time while the tubes show its members.
// SPDX-License-Identifier: MIT
#include <string.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr int B_MIN = 2, B_MAX = 10;
constexpr int MAXJ = 14;     // journey length: the most is 10 (base 6 and 8, four digits)
constexpr int MAX_HIST = 16; // steps to the end: at most 7
constexpr int MAX_CYC = 4, MAX_CLEN = 8; // the most found: 2 ends, cycles of up to 6
constexpr uint32_t SHOW_MS = 500, SORT_MS = 700, COPY_MS = 700, SUB_MS = 600, HOLD_MS = 900;
constexpr uint32_t END_HOLD_MS = 5000, LAP_MS = 900;
constexpr uint32_t FRAME_MS = 33;

// The animation panel (a sprite) to the right of the journey column.
constexpr int LX = 8;                                  // journey column
constexpr int JROW = 14;                               // its row pitch: 10 rows in the panel height
constexpr int PX = 108, PY = ui::AREA_Y + 18, PW = ui::W - PX - 4, PH = 140;
constexpr int TS = 28, GAP = 6;                        // tile size and gap
constexpr int SX0 = 20;                                // slot 0 x in the panel
constexpr int ROW_NUM = 0, ROW_HI = 40, ROW_LO = 74, ROW_LINE = 106, ROW_RES = 112;
constexpr int LABEL_X = SX0 + 4 * TS + 3 * GAP + 6;    // 156
constexpr uint16_t C_TILE = ui::rgb(45, 55, 75), C_TILE_DIM = ui::rgb(28, 32, 40);

// Where the starts of one base and digit count end, and in how many steps.
struct Stats {
    uint16_t hist[MAX_HIST];
    int maxSteps;
    int nCyc;
    struct {
        int len;
        int m[MAX_CLEN]; // in running order, from the smallest
        uint16_t count;
    } cyc[MAX_CYC];
    int starts;
};

float ease(float p) { return p <= 0 ? 0 : p >= 1 ? 1 : p * p * (3 - 2 * p); }

enum Phase { P_SHOW, P_SORT, P_COPY, P_SUB, P_HOLD, P_END };

class KaprekarMode : public Mode {
public:
    const char *title() const override { return "Kaprekar"; }
    int speedCount() const override { return SPEED_MULTS; }

    void enter() override
    {
        stats();
        start(n0_);
    }

    void leave() override
    {
        if (ready_) {
            panel_.deleteSprite(); // 29 kB back to the heap
            ready_ = false;
        }
    }

    void draw() override
    {
        char b[64];
        snprintf(b, sizeof(b), "Base %d, %d digits: high-first minus low-first", base_, k_);
        ui::text(b, LX, ui::AREA_Y + 4, ui::C_TEXT, ui::C_BG, &fonts::Font0, top_left);
        ui::text(all_ ? "turn: base   touch: the steps   top: 3/4 digits"
                      : "turn: start   touch: every number   top: 3/4 digits",
                 ui::W / 2, ui::AREA_Y + ui::AREA_H - 6, ui::C_DIM, ui::C_BG, &fonts::Font0, middle_center);
        if (all_) {
            drawAll();
        } else {
            journey();
            message();
            render();
        }
    }

    void tick() override
    {
        int most = st_.maxSteps > 0 ? st_.maxSteps : 1;
        if (all_) {
            int j;
            walk(n0_, j);
            app::dekGauge(j * 10.0f / most);
            return;
        }
        uint32_t now = millis(), in = now - phaseMs_;
        bool lapping = phase_ == P_END && loopLen_ > 1;
        if (!lapping) {
            int s = phase_ == P_END ? loopStart_ : step_;
            app::dekGauge((s < most ? s : most) * 10.0f / most);
        }
        switch (phase_) {
        case P_SHOW:
            if (in >= scaled(SHOW_MS)) {
                res_ = step(cur_, &hiN_, &loN_);
                next(P_SORT);
                message();
            }
            break;
        case P_SORT:
            if (in >= scaled(SORT_MS)) {
                next(P_COPY);
            }
            break;
        case P_COPY:
            if (in >= scaled(COPY_MS)) {
                next(P_SUB);
            }
            break;
        case P_SUB:
            if (in >= scaled(SUB_MS)) {
                next(P_HOLD);
            }
            break;
        case P_HOLD:
            if (in >= scaled(HOLD_MS)) {
                advance();
            }
            break;
        case P_END: {
            // A cycle: its members on the tubes in turn, the dekatron a part of the way round each.
            if (lapping && now - lapMs_ >= scaled(LAP_MS)) {
                lapMs_ = now;
                int v = journey_[loopStart_ + lapIdx_];
                tubes(v, step_);
                lapIdx_ = (lapIdx_ + 1) % loopLen_;
                app::dekGauge((lapIdx_ ? lapIdx_ : loopLen_) * 10.0f / loopLen_);
            }
            uint32_t lap = 2 * loopLen_ * scaled(LAP_MS);
            uint32_t hold = lapping && lap > END_HOLD_MS ? lap : END_HOLD_MS;
            if (in >= hold) {
                start(nextStart(n0_, 1));
                ui::clearArea();
                draw();
            }
            return;
        }
        }
        if (now - frameMs_ >= FRAME_MS) {
            frameMs_ = now;
            render();
        }
    }

    void onEncoder(int d) override
    {
        if (all_) {
            int b = base_ + d;
            b = b < B_MIN ? B_MIN : b > B_MAX ? B_MAX : b;
            if (b == base_) {
                return;
            }
            base_ = b;
            stats();
            start(niceStart());
        } else {
            int n = n0_;
            for (int i = 0; i != d; i += d > 0 ? 1 : -1) {
                n = nextStart(n, d > 0 ? 1 : -1);
            }
            start(n);
        }
        ui::clearArea();
        draw();
    }

    void onTouch(int16_t x, int16_t y) override
    {
        (void)x;
        if (y < ui::AREA_Y || y >= ui::AREA_Y + ui::AREA_H) {
            return;
        }
        if (y < ui::AREA_Y + 16) { // the top line: 3 or 4 digits
            k_ = k_ == 4 ? 3 : 4;
            stats();
            start(niceStart());
        } else {
            all_ = !all_;
            start(n0_);
        }
        ui::clearArea();
        draw();
    }

private:
    // ------------------------------------------------ arithmetic in base_ with k_ digits

    int span() const
    {
        int s = 1;
        for (int i = 0; i < k_; i++) {
            s *= base_;
        }
        return s;
    }

    void digitsOf(int n, int d[4]) const
    {
        for (int i = k_ - 1; i >= 0; i--) {
            d[i] = n % base_;
            n /= base_;
        }
    }

    bool repdigit(int n) const
    {
        int d[4];
        digitsOf(n, d);
        for (int i = 1; i < k_; i++) {
            if (d[i] != d[0]) {
                return false;
            }
        }
        return true;
    }

    int step(int n, int *hi = nullptr, int *lo = nullptr) const
    {
        int d[4];
        digitsOf(n, d);
        for (int i = 1; i < k_; i++) { // descending
            for (int j = i; j > 0 && d[j - 1] < d[j]; j--) {
                int t = d[j];
                d[j] = d[j - 1];
                d[j - 1] = t;
            }
        }
        int h = 0, l = 0;
        for (int i = 0; i < k_; i++) {
            h = h * base_ + d[i];
            l = l * base_ + d[k_ - 1 - i];
        }
        if (hi) {
            *hi = h;
        }
        if (lo) {
            *lo = l;
        }
        return h - l;
    }

    // The path from n until a number comes back: its length, and in j the index of the one that
    // comes back (so j is the steps to the end, and len - j the length of the fixed point or cycle).
    int walk(int n, int &j, int *path = nullptr) const
    {
        int buf[MAXJ];
        int *p = path ? path : buf;
        int len = 0;
        for (;;) {
            for (int i = 0; i < len; i++) {
                if (p[i] == n) {
                    j = i;
                    return len;
                }
            }
            if (len == MAXJ) {
                j = len - 1;
                return len;
            }
            p[len++] = n;
            n = step(n);
        }
    }

    void fmt(int n, char *b) const
    {
        int d[4];
        digitsOf(n, d);
        for (int i = 0; i < k_; i++) {
            b[i] = '0' + d[i];
        }
        b[k_] = 0;
    }

    // Every start of this base and digit count: at most 10,000 walks of up to ten numbers.
    void stats()
    {
        memset(&st_, 0, sizeof(st_));
        int n = span();
        for (int s = 0; s < n; s++) {
            if (repdigit(s)) {
                continue;
            }
            st_.starts++;
            int path[MAXJ], j;
            int len = walk(s, j, path);
            st_.hist[j < MAX_HIST ? j : MAX_HIST - 1]++;
            st_.maxSteps = j > st_.maxSteps ? j : st_.maxSteps;
            int c = cycleIndex(path, j, len, true);
            if (c >= 0) {
                st_.cyc[c].count++;
            }
        }
    }

    // Which end a path reaches (its smallest member names it), added to the list if new.
    int cycleIndex(const int *path, int j, int len, bool add)
    {
        int lo = j;
        for (int i = j; i < len; i++) {
            lo = path[i] < path[lo] ? i : lo;
        }
        for (int c = 0; c < st_.nCyc; c++) {
            if (st_.cyc[c].m[0] == path[lo]) {
                return c;
            }
        }
        if (!add || st_.nCyc == MAX_CYC) {
            return -1;
        }
        auto &e = st_.cyc[st_.nCyc];
        e.len = len - j < MAX_CLEN ? len - j : MAX_CLEN;
        for (int i = 0; i < e.len; i++) {
            e.m[i] = path[j + (lo - j + i) % (len - j)];
        }
        e.count = 0;
        return st_.nCyc++;
    }

    int nextStart(int n, int dir) const
    {
        int s = span();
        do {
            n = (n + dir + s) % s;
        } while (repdigit(n));
        return n;
    }

    // 3524 (or 352), each digit kept below the base; the next start if that is a repdigit.
    int niceStart() const
    {
        static const int D[4] = {3, 5, 2, 4};
        int n = 0;
        for (int i = 0; i < k_; i++) {
            n = n * base_ + (D[i] < base_ ? D[i] : base_ - 1);
        }
        return repdigit(n) ? nextStart(n, 1) : n;
    }

    // ------------------------------------------------ the routine, one step at a time

    void start(int n0)
    {
        n0_ = n0;
        cur_ = n0;
        step_ = 0;
        nJourney_ = 1;
        journey_[0] = n0;
        loopStart_ = -1;
        loopLen_ = 0;
        hiN_ = loN_ = res_ = 0;
        next(P_SHOW);
        tubes(cur_, step_);
    }

    void next(Phase p)
    {
        phase_ = p;
        phaseMs_ = millis();
    }

    // The difference becomes the number, unless it has been seen: then the routine has found its
    // end, a fixed point (the step just shown gave the number back) or a cycle.
    void advance()
    {
        int seen = -1;
        for (int i = 0; i < nJourney_; i++) {
            if (journey_[i] == res_) {
                seen = i;
            }
        }
        if (seen >= 0 || nJourney_ == MAXJ) {
            loopStart_ = seen >= 0 ? seen : nJourney_ - 1;
            loopLen_ = nJourney_ - loopStart_;
            lapIdx_ = 0;
            lapMs_ = millis();
            if (loopLen_ == 1) {
                app::dekSpin(100, 1500, 3000, 1);
            }
            next(P_END);
            journey();
            message();
            render();
            return;
        }
        cur_ = res_;
        step_++;
        journey_[nJourney_++] = cur_;
        tubes(cur_, step_);
        journey();
        next(P_SHOW);
        message();
    }

    void tubes(int n, int s)
    {
        nixc::Frame f = nixc::blankFrame();
        int d[4];
        digitsOf(n, d);
        for (int i = 0; i < k_; i++) {
            f.digit[i] = d[i];
        }
        f.digit[5] = s % 10;
        app::show(f);
    }

    // ------------------------------------------------ steps view

    void journey()
    {
        auto &g = ui::gfx();
        g.fillRect(0, PY, PX - 2, PH, ui::C_BG);
        for (int i = 0; i < nJourney_ && (i + 1) * JROW <= PH; i++) {
            char n[8], b[16];
            fmt(journey_[i], n);
            if (i == 0) {
                snprintf(b, sizeof(b), "    %s", n);
            } else {
                snprintf(b, sizeof(b), "%2d  %s", i, n);
            }
            bool end = loopStart_ >= 0 && i >= loopStart_;
            uint16_t c = end ? ui::C_NIXIE : i == nJourney_ - 1 ? ui::C_TEXT : ui::C_DIM;
            ui::text(b, LX, PY + i * JROW, c, ui::C_BG, &fonts::Font2, top_left);
        }
    }

    void message()
    {
        char b[72], n[8], h[8], l[8], r[8];
        fmt(cur_, n);
        fmt(hiN_, h);
        fmt(loN_, l);
        fmt(res_, r);
        bool lit = false;
        if (phase_ == P_END) {
            lit = true;
            char e[8];
            fmt(journey_[loopStart_], e);
            if (loopLen_ == 1 && loopStart_) {
                snprintf(b, sizeof(b), "  %s in %d step%s, and there it stays  ", e, loopStart_,
                         loopStart_ == 1 ? "" : "s");
            } else if (loopLen_ == 1) {
                snprintf(b, sizeof(b), "  %s gives itself: it stays  ", e);
            } else {
                snprintf(b, sizeof(b), "  back to %s: a cycle of %d  ", r, loopLen_);
            }
        } else if (phase_ == P_SHOW) {
            if (step_ == 0) {
                snprintf(b, sizeof(b), "  start: %s  ", n);
            } else {
                snprintf(b, sizeof(b), "  after %d step%s: %s  ", step_, step_ == 1 ? "" : "s", n);
            }
        } else if (res_ == cur_) { // the step that shows it stays
            lit = true;
            snprintf(b, sizeof(b), "  %s again: %s - %s = %s  ", n, h, l, r);
        } else {
            snprintf(b, sizeof(b), "  step %d: %s - %s = %s  ", step_ + 1, h, l, r);
        }
        ui::gfx().fillRect(0, PY + PH + 2, ui::W, 16, ui::C_BG);
        ui::text(b, ui::W / 2, PY + PH + 10, lit ? ui::C_NIXIE : ui::C_TEXT, ui::C_BG, &fonts::Font2,
                 middle_center);
    }

    bool sprite()
    {
        if (!ready_) {
            panel_.setColorDepth(8);
            ready_ = panel_.createSprite(PW, PH) != nullptr;
        }
        return ready_;
    }

    int slotX(float s) const { return SX0 + (int)lroundf(s * (TS + GAP)); }

    void tile(int x, int y, int digit, uint16_t bg, uint16_t fg)
    {
        panel_.fillRoundRect(x, y, TS, TS, 4, bg);
        char c[2] = {(char)('0' + digit), 0};
        panel_.setTextColor(fg, bg);
        panel_.setFont(&fonts::Font4);
        panel_.setTextDatum(middle_center);
        panel_.drawString(c, x + TS / 2, y + TS / 2 + 1);
    }

    void label(const char *s, int y)
    {
        panel_.setFont(&fonts::Font0);
        panel_.setTextColor(ui::C_DIM, ui::C_BG);
        panel_.setTextDatum(middle_left);
        panel_.drawString(s, LABEL_X, y + TS / 2);
    }

    // The panel for the current phase and its progress.
    void render()
    {
        if (!sprite()) {
            return;
        }
        float p = ease((millis() - phaseMs_) / (float)(phase_ == P_SORT ? scaled(SORT_MS)
                                                        : phase_ == P_COPY ? scaled(COPY_MS)
                                                        : phase_ == P_SUB  ? scaled(SUB_MS)
                                                                           : 1));
        panel_.fillScreen(ui::C_BG);
        const int K = k_;
        int d[4];
        digitsOf(cur_, d);
        // Where each digit goes in high-first order (ties keep their order).
        int rank[4], hi[4];
        for (int i = 0; i < K; i++) {
            rank[i] = 0;
            for (int j = 0; j < K; j++) {
                rank[i] += d[j] > d[i] || (d[j] == d[i] && j < i);
            }
            hi[rank[i]] = d[i];
        }
        bool moving = phase_ >= P_SORT && phase_ != P_END;
        label("number", ROW_NUM);
        for (int i = 0; i < K; i++) {
            tile(slotX(i), ROW_NUM, d[i], moving ? C_TILE_DIM : C_TILE, moving ? ui::C_DIM : ui::C_TEXT);
        }
        if (phase_ == P_SORT) { // copies slide down into high-first order
            for (int i = 0; i < K; i++) {
                float s = i + (rank[i] - i) * p;
                tile(slotX(s), ROW_NUM + (int)lroundf((ROW_HI - ROW_NUM) * p), d[i], C_TILE, ui::C_TEXT);
            }
        }
        if (phase_ >= P_COPY && moving) {
            label("high>low", ROW_HI);
            for (int k = 0; k < K; k++) {
                tile(slotX(k), ROW_HI, hi[k], C_TILE, ui::C_TEXT);
            }
        }
        if (phase_ == P_COPY) { // and copies of those slide down, reversed: low-first
            for (int k = 0; k < K; k++) {
                float s = k + ((K - 1 - k) - k) * p;
                tile(slotX(s), ROW_HI + (int)lroundf((ROW_LO - ROW_HI) * p), hi[k], C_TILE, ui::C_TEXT);
            }
        }
        if (phase_ >= P_SUB && moving) {
            label("low>high", ROW_LO);
            for (int k = 0; k < K; k++) {
                tile(slotX(k), ROW_LO, hi[K - 1 - k], C_TILE, ui::C_TEXT);
            }
            panel_.setFont(&fonts::Font4);
            panel_.setTextColor(ui::C_TEXT, ui::C_BG);
            panel_.setTextDatum(middle_center);
            panel_.drawString("-", 8, ROW_LO + TS / 2);
            panel_.fillRect(SX0 - 14, ROW_LINE, slotX(K - 1) + TS - SX0 + 14, 2, ui::C_TEXT);
            int r[4];
            digitsOf(res_, r);
            // The difference appears digit by digit from the right, as it is worked out by hand.
            int shown = phase_ == P_SUB ? (int)(p * (K + 0.999f)) : K;
            for (int k = K - 1; k >= K - shown; k--) {
                tile(slotX(k), ROW_RES, r[k], phase_ == P_HOLD ? ui::C_NIXIE : C_TILE,
                     phase_ == P_HOLD ? ui::C_BG : ui::C_TEXT);
            }
            label("= next", ROW_RES);
        }
        panel_.pushSprite(&ui::gfx(), PX, PY);
    }

    // ------------------------------------------------ every number view

    void drawAll()
    {
        int path[MAXJ], mine;
        int len = walk(n0_, mine, path);
        int myEnd = cycleIndex(path, mine, len, false);
        const int nb = st_.maxSteps + 1;
        constexpr int BX = 16, BY = ui::AREA_Y + 50, BH = 70, BWALL = ui::W - 2 * BX;
        const int bw = BWALL / nb;
        uint16_t most = 1;
        for (int k = 0; k < nb; k++) {
            most = st_.hist[k] > most ? st_.hist[k] : most;
        }
        char b[80];
        snprintf(b, sizeof(b), "Steps to the end, all %d starts", st_.starts);
        ui::text(b, ui::W / 2, ui::AREA_Y + 24, ui::C_TEXT, ui::C_BG, &fonts::Font2, middle_center);
        auto &g = ui::gfx();
        int w = bw - 6 < 40 ? bw - 6 : 40;
        int x0 = BX + (BWALL - nb * bw) / 2;
        for (int k = 0; k < nb; k++) {
            unsigned c = st_.hist[k];
            int h = c ? (int)(c * BH / most) : 0;
            if (c && h < 1) {
                h = 1;
            }
            int x = x0 + k * bw + (bw - w) / 2;
            g.fillRect(x, BY + BH - h, w, h, k == mine ? ui::C_NIXIE : ui::C_ACCENT);
            snprintf(b, sizeof(b), "%u", c);
            ui::text(b, x + w / 2, BY + BH - h - 2, k == mine ? ui::C_NIXIE : ui::C_DIM, ui::C_BG, &fonts::Font0,
                     bottom_center);
            snprintf(b, sizeof(b), "%d", k);
            ui::text(b, x + w / 2, BY + BH + 3, ui::C_TEXT, ui::C_BG, &fonts::Font2, top_center);
        }
        // "your start" over the current start's bar and its count, drawn last so it is on top.
        {
            unsigned c = st_.hist[mine];
            int h = c ? (int)(c * BH / most) : 0;
            int x = x0 + mine * bw + (bw - w) / 2;
            ui::text("your start", x + w / 2, BY + BH - (h ? h : 1) - 11, ui::C_NIXIE, ui::C_BG, &fonts::Font0,
                     bottom_center);
        }
        char n[8];
        fmt(n0_, n);
        snprintf(b, sizeof(b), "%s takes %d step%s", n, mine, mine == 1 ? "" : "s");
        ui::text(b, ui::W / 2, BY + BH + 30, ui::C_NIXIE, ui::C_BG, &fonts::Font2, middle_center);
        // Where they end.
        for (int c = 0; c < st_.nCyc && c < 2; c++) {
            const auto &e = st_.cyc[c];
            size_t at = 0;
            if (st_.nCyc == 1) {
                at += snprintf(b + at, sizeof(b) - at, "all %d end ", e.count);
            } else {
                at += snprintf(b + at, sizeof(b) - at, "%d end ", e.count);
            }
            at += snprintf(b + at, sizeof(b) - at, e.len == 1 ? "on " : "in a %d-cycle ", e.len);
            for (int i = 0; i < e.len && at + 6 < sizeof(b); i++) {
                fmt(e.m[i], n);
                at += snprintf(b + at, sizeof(b) - at, "%s%s", i ? ">" : "", n);
            }
            ui::text(b, ui::W / 2, BY + BH + 46 + c * 11, c == myEnd ? ui::C_NIXIE : ui::C_TEXT, ui::C_BG,
                     &fonts::Font0, middle_center);
        }
    }

    int base_ = 10, k_ = 4;
    Stats st_ = {};
    int n0_ = 3524, cur_ = 3524, res_ = 0, hiN_ = 0, loN_ = 0, step_ = 0;
    int journey_[MAXJ] = {};
    int nJourney_ = 0, loopStart_ = -1, loopLen_ = 0, lapIdx_ = 0;
    Phase phase_ = P_SHOW;
    uint32_t phaseMs_ = 0, frameMs_ = 0, lapMs_ = 0;
    bool all_ = false;
    LGFX_Sprite panel_;
    bool ready_ = false;
};

} // namespace

Mode &kaprekarMode()
{
    static KaprekarMode m;
    return m;
}
