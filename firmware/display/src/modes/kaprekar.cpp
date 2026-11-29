// Kaprekar's routine (plan §7.5): take a four-digit number whose digits are not all the same, write
// its digits high-first and low-first (keeping leading zeroes), and subtract. Repeat. Every such
// number reaches 6174 within seven steps, and 6174 gives 7641 - 1467 = 6174 again: it is stuck.
//
// Two views, swapped by a touch:
// * steps: the number as four digit tiles; copies slide into high-first order, then low-first
//   below, the difference appears under a line and becomes the next number. A column on the left
//   keeps the whole journey (3524, 3087, 8352, 6174); at 6174 one more step shows why it stays.
// * every number: how many steps each of the 9,990 starts takes, 0 to 7, with the current start's
//   bar lit. None needs more than seven.
// Tubes 1-4 show the number, tube 6 the step. The dekatron is a gauge filling by a seventh per
// step (in the second view: the current start's steps out of 7) and spins at 6174. The knob sets
// the start; repdigits (1111, ...) are skipped, as they give 0.
// SPDX-License-Identifier: MIT
#include <string.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr int MAX_STEPS = 7; // the most any start needs (checked over all of them in counts())
constexpr uint32_t SHOW_MS = 500, SORT_MS = 700, COPY_MS = 700, SUB_MS = 600, HOLD_MS = 900;
constexpr uint32_t END_HOLD_MS = 5000;
constexpr uint32_t FRAME_MS = 33;

// The animation panel (a sprite) to the right of the journey column.
constexpr int LX = 8;                                  // journey column
constexpr int PX = 108, PY = ui::AREA_Y + 18, PW = ui::W - PX - 4, PH = 140;
constexpr int TS = 28, GAP = 6;                        // tile size and gap
constexpr int SX0 = 20;                                // slot 0 x in the panel
constexpr int ROW_NUM = 0, ROW_HI = 40, ROW_LO = 74, ROW_LINE = 106, ROW_RES = 112;
constexpr int LABEL_X = SX0 + 4 * TS + 3 * GAP + 6;    // 156
constexpr uint16_t C_TILE = ui::rgb(45, 55, 75), C_TILE_DIM = ui::rgb(28, 32, 40);

bool repdigit(int n) { return n % 1111 == 0; }

void digitsOf(int n, int d[4])
{
    for (int i = 3; i >= 0; i--) {
        d[i] = n % 10;
        n /= 10;
    }
}

int kaprekarStep(int n, int *hi = nullptr, int *lo = nullptr)
{
    int d[4];
    digitsOf(n, d);
    for (int i = 1; i < 4; i++) { // descending
        for (int j = i; j > 0 && d[j - 1] < d[j]; j--) {
            int t = d[j];
            d[j] = d[j - 1];
            d[j - 1] = t;
        }
    }
    int h = d[0] * 1000 + d[1] * 100 + d[2] * 10 + d[3];
    int l = d[3] * 1000 + d[2] * 100 + d[1] * 10 + d[0];
    if (hi) {
        *hi = h;
    }
    if (lo) {
        *lo = l;
    }
    return h - l;
}

int stepsTo6174(int n)
{
    int k = 0;
    while (n != 6174 && k < 20) {
        n = kaprekarStep(n);
        k++;
    }
    return k;
}

// How many starts need 0, 1, ... 7 steps: computed once, about 70,000 subtractions.
const uint16_t *counts()
{
    static uint16_t c[MAX_STEPS + 1];
    static bool done = false;
    if (!done) {
        for (int n = 0; n < 10000; n++) {
            if (!repdigit(n)) {
                int k = stepsTo6174(n);
                c[k <= MAX_STEPS ? k : MAX_STEPS]++;
            }
        }
        done = true;
    }
    return c;
}

float ease(float p) { return p <= 0 ? 0 : p >= 1 ? 1 : p * p * (3 - 2 * p); }

enum Phase { P_SHOW, P_SORT, P_COPY, P_SUB, P_HOLD, P_END };

class KaprekarMode : public Mode {
public:
    const char *title() const override { return "Kaprekar"; }

    void enter() override { start(n0_); }

    void leave() override
    {
        if (ready_) {
            panel_.deleteSprite(); // 29 kB back to the heap
            ready_ = false;
        }
    }

    void draw() override
    {
        ui::text("Each step: digits high-first minus low-first.", LX, ui::AREA_Y + 4, ui::C_TEXT, ui::C_BG,
                 &fonts::Font0, top_left);
        ui::text(all_ ? "turn: start number   touch: the steps" : "turn: start number   touch: every number",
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
        if (all_) {
            app::dekGauge(stepsTo6174(n0_) * 10.0f / MAX_STEPS);
            return;
        }
        app::dekGauge(step_ * 10.0f / MAX_STEPS);
        uint32_t now = millis(), in = now - phaseMs_;
        switch (phase_) {
        case P_SHOW:
            if (in >= SHOW_MS) {
                if (cur_ == 6174 && fixedShown_) {
                    next(P_END);
                    message();
                    break;
                }
                hiN_ = 0;
                res_ = kaprekarStep(cur_, &hiN_, &loN_);
                next(P_SORT);
                message();
            }
            break;
        case P_SORT:
            if (in >= SORT_MS) {
                next(P_COPY);
            }
            break;
        case P_COPY:
            if (in >= COPY_MS) {
                next(P_SUB);
            }
            break;
        case P_SUB:
            if (in >= SUB_MS) {
                next(P_HOLD);
            }
            break;
        case P_HOLD:
            if (in >= HOLD_MS) {
                advance();
            }
            break;
        case P_END:
            if (in >= END_HOLD_MS) {
                do {
                    n0_ = (n0_ + 1) % 10000;
                } while (repdigit(n0_));
                start(n0_);
                ui::clearArea();
                draw();
            }
            return;
        }
        if (now - frameMs_ >= FRAME_MS) {
            frameMs_ = now;
            render();
        }
    }

    void onEncoder(int d) override
    {
        int n = n0_;
        int step = d > 0 ? 1 : -1;
        for (int i = 0; i != d; i += step) {
            do {
                n = (n + step + 10000) % 10000;
            } while (repdigit(n));
        }
        start(n);
        ui::clearArea();
        draw();
    }

    void onTouch(int16_t x, int16_t y) override
    {
        (void)x;
        if (y >= ui::AREA_Y && y < ui::AREA_Y + ui::AREA_H) {
            all_ = !all_;
            start(n0_);
            ui::clearArea();
            draw();
        }
    }

private:
    void start(int n0)
    {
        n0_ = n0;
        cur_ = n0;
        step_ = 0;
        nJourney_ = 1;
        journey_[0] = n0;
        fixedShown_ = false;
        spun_ = false;
        next(P_SHOW);
        showTubes();
    }

    void next(Phase p)
    {
        phase_ = p;
        phaseMs_ = millis();
    }

    // The difference becomes the number. At 6174 the step just shown was the one that proves it
    // stays: the routine ends there.
    void advance()
    {
        if (cur_ == 6174) {
            fixedShown_ = true;
            next(P_SHOW);
            message();
            return;
        }
        cur_ = res_;
        step_++;
        if (nJourney_ < MAX_STEPS + 1) {
            journey_[nJourney_++] = cur_;
        }
        if (cur_ == 6174 && !spun_) {
            spun_ = true;
            app::dekSpin(100, 1500, 3000, 1);
        }
        showTubes();
        journey();
        next(P_SHOW);
        message();
    }

    void showTubes()
    {
        nixc::Frame f = nixc::blankFrame();
        int d[4];
        digitsOf(cur_, d);
        for (int i = 0; i < 4; i++) {
            f.digit[i] = d[i];
        }
        f.digit[5] = step_ % 10;
        app::show(f);
    }

    // ------------------------------------------------ steps view

    void journey()
    {
        for (int i = 0; i < MAX_STEPS + 1; i++) {
            char b[16] = "         ";
            if (i < nJourney_) {
                if (i == 0) {
                    snprintf(b, sizeof(b), "   %04d  ", journey_[i]);
                } else {
                    snprintf(b, sizeof(b), "%d  %04d  ", i, journey_[i]);
                }
            }
            uint16_t c = i >= nJourney_ ? ui::C_DIM : journey_[i] == 6174 ? ui::C_NIXIE
                         : i == nJourney_ - 1                          ? ui::C_TEXT
                                                                       : ui::C_DIM;
            ui::text(b, LX, PY + i * 16, c, ui::C_BG, &fonts::Font2, top_left);
        }
    }

    void message()
    {
        char b[64];
        if (phase_ == P_END) {
            if (step_) {
                snprintf(b, sizeof(b), "  6174 in %d step%s, and there it stays  ", step_, step_ == 1 ? "" : "s");
            } else {
                snprintf(b, sizeof(b), "  6174: where every start ends, and stays  ");
            }
        } else if (phase_ == P_SHOW) {
            if (step_ == 0) {
                snprintf(b, sizeof(b), "  start: %04d  ", cur_);
            } else {
                snprintf(b, sizeof(b), "  after %d step%s: %04d  ", step_, step_ == 1 ? "" : "s", cur_);
            }
        } else if (cur_ == 6174) { // the step that shows it stays
            snprintf(b, sizeof(b), "  6174 again: 7641 - 1467 = 6174  ");
        } else {
            snprintf(b, sizeof(b), "  step %d: %04d - %04d = %04d  ", step_ + 1, hiN_, loN_, res_);
        }
        ui::gfx().fillRect(0, PY + PH + 2, ui::W, 16, ui::C_BG);
        ui::text(b, ui::W / 2, PY + PH + 10, cur_ == 6174 ? ui::C_NIXIE : ui::C_TEXT, ui::C_BG, &fonts::Font2,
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
        float p = ease((millis() - phaseMs_) / (float)(phase_ == P_SORT ? SORT_MS
                                                        : phase_ == P_COPY ? COPY_MS
                                                        : phase_ == P_SUB  ? SUB_MS
                                                                           : 1));
        panel_.fillScreen(ui::C_BG);
        int d[4];
        digitsOf(cur_, d);
        // Where each digit goes in high-first order (ties keep their order).
        int rank[4], hi[4];
        for (int i = 0; i < 4; i++) {
            rank[i] = 0;
            for (int j = 0; j < 4; j++) {
                rank[i] += d[j] > d[i] || (d[j] == d[i] && j < i);
            }
            hi[rank[i]] = d[i];
        }
        bool moving = phase_ >= P_SORT && phase_ != P_END;
        label("number", ROW_NUM);
        for (int i = 0; i < 4; i++) {
            tile(slotX(i), ROW_NUM, d[i], moving ? C_TILE_DIM : C_TILE, moving ? ui::C_DIM : ui::C_TEXT);
        }
        if (phase_ == P_SORT) { // copies slide down into high-first order
            for (int i = 0; i < 4; i++) {
                float s = i + (rank[i] - i) * p;
                tile(slotX(s), ROW_NUM + (int)lroundf((ROW_HI - ROW_NUM) * p), d[i], C_TILE, ui::C_TEXT);
            }
        }
        if (phase_ >= P_COPY && moving) {
            label("high>low", ROW_HI);
            for (int k = 0; k < 4; k++) {
                tile(slotX(k), ROW_HI, hi[k], C_TILE, ui::C_TEXT);
            }
        }
        if (phase_ == P_COPY) { // and copies of those slide down, reversed: low-first
            for (int k = 0; k < 4; k++) {
                float s = k + ((3 - k) - k) * p;
                tile(slotX(s), ROW_HI + (int)lroundf((ROW_LO - ROW_HI) * p), hi[k], C_TILE, ui::C_TEXT);
            }
        }
        if (phase_ >= P_SUB && moving) {
            label("low>high", ROW_LO);
            for (int k = 0; k < 4; k++) {
                tile(slotX(k), ROW_LO, hi[3 - k], C_TILE, ui::C_TEXT);
            }
            panel_.setFont(&fonts::Font4);
            panel_.setTextColor(ui::C_TEXT, ui::C_BG);
            panel_.setTextDatum(middle_center);
            panel_.drawString("-", 8, ROW_LO + TS / 2);
            panel_.fillRect(SX0 - 14, ROW_LINE, slotX(3) + TS - SX0 + 14, 2, ui::C_TEXT);
            int r[4];
            digitsOf(res_, r);
            // The difference appears digit by digit from the right, as it is worked out by hand.
            int shown = phase_ == P_SUB ? (int)(p * 4.999f) : 4;
            for (int k = 3; k >= 4 - shown; k--) {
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
        const uint16_t *c = counts();
        int mine = stepsTo6174(n0_);
        constexpr int BX = 20, BY = ui::AREA_Y + 40, BH = 100, BW = 34, BGAP = 1;
        uint16_t most = 1;
        for (int k = 0; k <= MAX_STEPS; k++) {
            most = c[k] > most ? c[k] : most;
        }
        ui::text("Steps to reach 6174, for all 9,990 starts", ui::W / 2, ui::AREA_Y + 22, ui::C_TEXT, ui::C_BG,
                 &fonts::Font2, middle_center);
        auto &g = ui::gfx();
        for (int k = 0; k <= MAX_STEPS; k++) {
            int h = c[k] ? c[k] * BH / most : 0;
            if (c[k] && h < 1) {
                h = 1;
            }
            int x = BX + k * (BW + BGAP);
            g.fillRect(x, BY + BH - h, BW - 6, h, k == mine ? ui::C_NIXIE : ui::C_ACCENT);
            char b[8];
            snprintf(b, sizeof(b), "%u", c[k]);
            ui::text(b, x + (BW - 6) / 2, BY + BH - h - 2, k == mine ? ui::C_NIXIE : ui::C_DIM, ui::C_BG,
                     &fonts::Font0, bottom_center);
            snprintf(b, sizeof(b), "%d", k);
            ui::text(b, x + (BW - 6) / 2, BY + BH + 3, ui::C_TEXT, ui::C_BG, &fonts::Font2, top_center);
        }
        char b[64];
        snprintf(b, sizeof(b), "%04d takes %d step%s. None takes more than 7.", n0_, mine, mine == 1 ? "" : "s");
        ui::text(b, ui::W / 2, BY + BH + 30, ui::C_NIXIE, ui::C_BG, &fonts::Font2, middle_center);
    }

    int n0_ = 3524, cur_ = 3524, res_ = 0, hiN_ = 0, loN_ = 0, step_ = 0;
    int journey_[MAX_STEPS + 1] = {};
    int nJourney_ = 0;
    Phase phase_ = P_SHOW;
    uint32_t phaseMs_ = 0, frameMs_ = 0;
    bool fixedShown_ = false, spun_ = false, all_ = false;
    LGFX_Sprite panel_;
    bool ready_ = false;
};

} // namespace

Mode &kaprekarMode()
{
    static KaprekarMode m;
    return m;
}
