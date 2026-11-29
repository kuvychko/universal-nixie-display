// Digits of pi and e, 10,000 of each, computed live by spigot algorithms in integer arithmetic:
// * pi: Rabinowitz and Wagon (1995) in Dik Winter's form, four digits a pass, 35,028 terms;
// * e: the mixed-radix spigot, a digit a pass, 3,300 places (3300! > 10^10000).
// Both were checked on a PC against reference values to all 10,000 digits, and pi's intermediate
// values to fit 32 bits (largest 1.38e9).
//
// The tubes show the newest six digits scrolling in from the right (the point after the leading 3
// or 2 while it is in view), and the dekatron moves the shortest way to the newest digit's cathode
// (at most ten moves a second). The knob sets the rate, 1-100 digits/s. The TFT shows how often
// each digit has come up against an even split, with the chi-squared statistic, and a line of the
// digits so far; a touch swaps the histogram for a page on how the digits are computed. After
// 10,000 digits it holds, then starts over.
// SPDX-License-Identifier: MIT
#include <stdlib.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr int DIGITS = 10000;
constexpr int GUARD = 8;                                // spare digits: the last few are unreliable
constexpr int PI_PASSES = (DIGITS + GUARD + 3) / 4;     // 2502
constexpr int PI_TERMS = 14 * PI_PASSES;                // 35028
constexpr uint32_t PI_BASE = 10000;
constexpr int E_TERMS = 3300;
constexpr uint16_t RATES[] = {1, 2, 5, 10, 20, 50, 100}; // digits/s
constexpr int NRATES = sizeof(RATES) / sizeof(RATES[0]);
constexpr int MAX_PER_PASS = 10;     // digits taken per loop pass at most
constexpr uint32_t DRAW_MS = 50;     // the screen and tubes at most 20 times a second
constexpr uint32_t DEK_MS = 100;     // the dekatron at most 10 moves a second
constexpr uint32_t HOLD_MS = 10000;
constexpr int TAIL = 40;  // newest digits kept
constexpr int LINE = 40;  // characters on the digits line
constexpr int HEAD = 9;   // leading digits kept once the line is full: 3.14159265...

// The terms live on the heap in 16 kB blocks while a digits mode runs: the ESP32's free memory is
// split into regions, and 140 kB in one piece may not be there. Shared: one digits mode at a time.
constexpr int BLOCK_SHIFT = 12, BLOCK = 1 << BLOCK_SHIFT;
constexpr int MAX_BLOCKS = (PI_TERMS + 1 + BLOCK - 1) / BLOCK;
uint32_t *g_block[MAX_BLOCKS] = {};
int g_nblocks = 0;

inline uint32_t &term(int i) { return g_block[i >> BLOCK_SHIFT][i & (BLOCK - 1)]; }

void freeTerms()
{
    for (int i = 0; i < g_nblocks; i++) {
        free(g_block[i]);
        g_block[i] = nullptr;
    }
    g_nblocks = 0;
}

bool allocTerms(int n)
{
    int need = (n + BLOCK - 1) / BLOCK;
    if (g_nblocks >= need) {
        return true;
    }
    freeTerms();
    for (int i = 0; i < need; i++) {
        g_block[i] = (uint32_t *)malloc(BLOCK * sizeof(uint32_t));
        if (!g_block[i]) {
            g_nblocks = i;
            freeTerms();
            return false;
        }
        g_nblocks = i + 1;
    }
    return true;
}

constexpr int HX = 24, HY = ui::AREA_Y + 34, HW = 28, HH = 100; // histogram

const char *const HOW_PI[] = {
    "How pi is computed: a spigot (Rabinowitz & Wagon",
    "1995, in Dik Winter's 4-digit form), integers only.",
    "",
    "  pi = 2 + 1/3(2 + 2/5(2 + 3/7(2 + 4/9(2 + ...))))",
    "",
    "35,028 terms are held, each a remainder. A pass",
    "multiplies every term by 10,000 and carries from the",
    "last term to the first, dividing by 2i-1 and",
    "multiplying by i on the way. What carries out of the",
    "front is the next 4 digits; the array then shrinks",
    "by 14 terms. 2,502 passes give the 10,000 digits.",
};
const char *const HOW_E[] = {
    "How e is computed: a spigot, integers only.",
    "",
    "  e = 2 + 1/2(1 + 1/3(1 + 1/4(1 + 1/5(1 + ...))))",
    "",
    "After the 2, e is all 1s in a mixed radix whose",
    "places are worth 1/2, 1/3, 1/4 ... of the one before.",
    "A pass multiplies every place by 10 and carries from",
    "the last to the first, place i keeping the remainder",
    "modulo i+1. What carries out of the front is the",
    "next digit. 3,300 places are enough for 10,000",
    "digits, as 3300! > 10^10000.",
};
constexpr int HOW_LINES = sizeof(HOW_PI) / sizeof(HOW_PI[0]);
static_assert(sizeof(HOW_E) / sizeof(HOW_E[0]) == HOW_LINES, "same height");

class DigitsMode : public Mode {
public:
    explicit DigitsMode(bool pi) : pi_(pi) {}

    const char *title() const override { return pi_ ? "Digits of pi" : "Digits of e"; }

    void enter() override
    {
        n_ = 0;
        qHead_ = qTail_ = 0;
        done_ = false;
        lastDigit_ = -1;
        sentDigit_ = -1;
        for (int i = 0; i < 10; i++) {
            count_[i] = 0;
        }
        noMemory_ = !allocTerms(pi_ ? PI_TERMS + 1 : E_TERMS);
        if (!noMemory_) {
            if (pi_) {
                for (int i = 0; i < PI_TERMS; i++) {
                    term(i) = PI_BASE / 5;
                }
                term(PI_TERMS) = 0;
                c_ = PI_TERMS;
                carry_ = 0;
            } else {
                for (int i = 0; i < E_TERMS; i++) {
                    term(i) = 1;
                }
                ePasses_ = 0;
                push(2); // e = 2 + ...: the spigot gives the digits after the 2
            }
        }
        lastMs_ = millis();
        acc_ = 0;
        show();
    }

    void leave() override { freeTerms(); } // 140 kB back to the heap

    void draw() override
    {
        ui::text(pi_ ? "pi = 3.14159..." : "e = 2.71828...", 8, ui::AREA_Y + 4, ui::C_DIM, ui::C_BG, &fonts::Font2,
                 top_left);
        ui::text(how_ ? "touch: histogram" : "touch: how it's computed", ui::W - 6, ui::AREA_Y + 22, ui::C_DIM,
                 ui::C_BG, &fonts::Font0, top_right);
        if (noMemory_) {
            ui::text("not enough memory for the spigot", ui::W / 2, ui::AREA_Y + 90, ui::C_BAD, ui::C_BG,
                     &fonts::Font2, middle_center);
            return;
        }
        if (how_) {
            const char *const *t = pi_ ? HOW_PI : HOW_E;
            for (int i = 0; i < HOW_LINES; i++) {
                ui::text(t[i], 8, ui::AREA_Y + 34 + i * 11, ui::C_TEXT, ui::C_BG, &fonts::Font0, top_left);
            }
        } else {
            auto &g = ui::gfx();
            g.drawFastHLine(HX - 4, HY + HH, 10 * HW + 4, ui::C_DIM);
            for (int d = 0; d < 10; d++) {
                char b[4];
                snprintf(b, sizeof(b), "%d", d);
                ui::text(b, HX + d * HW + HW / 2, HY + HH + 3, ui::C_DIM, ui::C_BG, &fonts::Font2, top_center);
            }
        }
        refresh();
    }

    void tick() override
    {
        if (noMemory_) {
            return;
        }
        uint32_t now = millis();
        if (done_) {
            if (now - doneMs_ >= HOLD_MS) {
                enter();
                ui::clearArea();
                draw();
            } else if (now - drawMs_ >= 1000) {
                drawMs_ = now;
                status(); // the countdown
            }
            return;
        }
        acc_ += (now - lastMs_) * RATES[rate_];
        lastMs_ = now;
        int owed = acc_ / 1000;
        if (owed > MAX_PER_PASS) {
            owed = MAX_PER_PASS;
            acc_ = 0; // the rate is a target, not a debt
        } else {
            acc_ -= owed * 1000;
        }
        for (int i = 0; i < owed && !done_; i++) {
            int d = next();
            if (d < 0) {
                break;
            }
            record(d);
        }
        if (lastDigit_ >= 0 && lastDigit_ != sentDigit_ && now - dekMs_ >= DEK_MS) {
            dekMs_ = now;
            sentDigit_ = lastDigit_;
            app::dekMoveTo(lastDigit_, 0);
        }
        if (dirty_ && now - drawMs_ >= DRAW_MS) {
            drawMs_ = now;
            refresh();
        }
    }

    // Speed: the rate the knob sets, also from the speed screen.
    int speedCount() const override { return NRATES; }
    int speedIndex() const override { return rate_; }
    void setSpeed(int i) override { onEncoder(i - rate_); }
    void speedLabel(int i, char *b, int n) const override
    {
        snprintf(b, n, "%u %s", (unsigned)RATES[i < 0 ? 0 : i >= NRATES ? NRATES - 1 : i], "digits/s");
    }

    void onEncoder(int d) override
    {
        int r = rate_ + d;
        rate_ = r < 0 ? 0 : r >= NRATES ? NRATES - 1 : r;
        status();
    }

    void onTouch(int16_t x, int16_t y) override
    {
        (void)x;
        if (y >= ui::AREA_Y && y < ui::AREA_Y + ui::AREA_H) {
            how_ = !how_;
            ui::clearArea();
            draw();
        }
    }

private:
    void record(int d)
    {
        last_[n_ % TAIL] = d;
        if (n_ < HEAD) {
            first_[n_] = d;
        }
        n_++;
        count_[d]++;
        lastDigit_ = d;
        if (sentDigit_ == d) {
            sentDigit_ = -1; // a repeat is still sent: a move of no steps, but the digit counts
        }
        dirty_ = true;
        if (n_ >= DIGITS) {
            done_ = true;
            doneMs_ = millis();
        }
    }

    void refresh()
    {
        dirty_ = false;
        show();
        if (!how_) {
            bars();
        }
        chiSquared();
        tail();
        status();
    }

    void push(uint8_t d)
    {
        q_[qHead_] = d;
        qHead_ = (qHead_ + 1) % sizeof(q_);
    }

    // The next digit, or -1 when the spigot has none left.
    int next()
    {
        while (qHead_ == qTail_) {
            if (!(pi_ ? spigotPi() : spigotE())) {
                return -1;
            }
        }
        uint8_t d = q_[qTail_];
        qTail_ = (qTail_ + 1) % sizeof(q_);
        return d;
    }

    // One pass of Winter's pi spigot: four digits.
    bool spigotPi()
    {
        if (c_ <= 0) {
            return false;
        }
        uint32_t d = 0, g = 2 * (uint32_t)c_;
        for (int b = c_;;) {
            d += term(b) * PI_BASE;
            g--;
            term(b) = d % g;
            d /= g;
            g--;
            if (--b == 0) {
                break;
            }
            d *= b;
        }
        uint32_t v = carry_ + d / PI_BASE;
        carry_ = d % PI_BASE;
        c_ -= 14;
        push(v / 1000);
        push(v / 100 % 10);
        push(v / 10 % 10);
        push(v % 10);
        return true;
    }

    bool spigotE()
    {
        if (ePasses_ >= DIGITS + GUARD) {
            return false;
        }
        ePasses_++;
        uint32_t q = 0;
        for (int i = E_TERMS - 1; i >= 0; i--) {
            uint32_t x = 10u * term(i) + q;
            term(i) = x % (i + 2u);
            q = x / (i + 2u);
        }
        push(q);
        return true;
    }

    void show()
    {
        nixc::Frame f = nixc::blankFrame();
        int k = n_ < 6 ? n_ : 6;
        for (int i = 0; i < k; i++) {
            f.digit[6 - k + i] = last_[(n_ - k + i) % TAIL];
        }
        if (n_ && n_ <= 6) {
            f.points = nix::pointRight(6 - n_ + 1); // after the leading 3 or 2
        }
        app::show(f);
    }

    // Bars scaled to the commonest digit; the white mark on each is the count of an even split.
    void bars()
    {
        auto &g = ui::gfx();
        int most = 1;
        for (int i = 0; i < 10; i++) {
            most = count_[i] > most ? count_[i] : most;
        }
        for (int d = 0; d < 10; d++) {
            int h = count_[d] * HH / most;
            int x = HX + d * HW + 3;
            g.fillRect(x, HY, HW - 6, HH - h, ui::C_BG);
            g.fillRect(x, HY + HH - h, HW - 6, h, d == lastDigit_ ? ui::C_NIXIE : ui::C_ACCENT);
        }
        if (n_ >= 10) { // on each bar only: the bars' redraw wipes it, the gaps would keep it
            int ey = HY + HH - (int)((long)n_ * HH / (10L * most));
            for (int d = 0; d < 10; d++) {
                g.drawFastHLine(HX + d * HW + 3, ey, HW - 6, ui::C_TEXT);
            }
        }
    }

    // Pearson's chi-squared against ten equally likely digits: about 9 (its degrees of freedom) for
    // digits that are even on average; well over 20 would be suspicious (p < 2 %).
    void chiSquared()
    {
        char b[40] = "";
        if (n_ >= 50) { // an expected count of 5 or more in each cell
            float e = n_ / 10.0f, x2 = 0;
            for (int i = 0; i < 10; i++) {
                x2 += (count_[i] - e) * (count_[i] - e) / e;
            }
            snprintf(b, sizeof(b), "   chi-sq %.1f (uniform: ~9)", x2);
        }
        ui::text(b, ui::W - 6, ui::AREA_Y + 4, ui::C_TEXT, ui::C_BG, &fonts::Font2, top_right);
    }

    // One line of LINE characters: all digits so far with the point after the first ("3.14159..."),
    // and once they no longer fit, the first HEAD digits, "...", and the newest ones.
    void tail()
    {
        char b[LINE + 1];
        int k = 0;
        auto put = [&](int i) { // digit i (0 = the leading 3 or 2), then the point after it
            b[k++] = '0' + (i < HEAD ? first_[i] : last_[i % TAIL]);
            if (i == 0) {
                b[k++] = '.';
            }
        };
        if (n_ + 1 <= LINE) {
            for (int i = 0; i < n_; i++) {
                put(i);
            }
        } else {
            for (int i = 0; i < HEAD; i++) {
                put(i);
            }
            b[k++] = '.', b[k++] = '.', b[k++] = '.';
            int rest = LINE - k;
            for (int i = n_ - rest; i < n_; i++) {
                put(i);
            }
        }
        b[k] = 0;
        auto &g = ui::gfx();
        g.fillRect(0, ui::AREA_Y + ui::AREA_H - 34, ui::W, 14, ui::C_BG);
        ui::text(b, ui::W / 2, ui::AREA_Y + ui::AREA_H - 27, ui::C_NIXIE, ui::C_BG, &fonts::Font2, middle_center);
    }

    void status()
    {
        char b[64];
        if (done_) {
            snprintf(b, sizeof(b), "  %d digits: starting over in %lu s  ", n_,
                     (unsigned long)((HOLD_MS - (millis() - doneMs_)) / 1000 + 1));
        } else {
            snprintf(b, sizeof(b), "  digit %d of %d   %u /s (turn)  ", n_, DIGITS, RATES[rate_]);
        }
        ui::text(b, ui::W / 2, ui::AREA_Y + ui::AREA_H - 8, done_ ? ui::C_OK : ui::C_TEXT, ui::C_BG, &fonts::Font2,
                 middle_center);
    }

    const bool pi_;
    int n_ = 0;
    uint8_t last_[TAIL] = {};
    uint8_t first_[HEAD] = {};
    int count_[10] = {};
    uint8_t q_[16];
    uint8_t qHead_ = 0, qTail_ = 0;
    int c_ = 0;           // pi: terms still in play
    uint32_t carry_ = 0;  // pi: the four-digit carry between passes
    int ePasses_ = 0;
    int rate_ = 3;        // 10 digits/s
    bool done_ = false, dirty_ = false, how_ = false, noMemory_ = false;
    int lastDigit_ = -1, sentDigit_ = -1;
    uint32_t lastMs_ = 0, acc_ = 0, drawMs_ = 0, dekMs_ = 0, doneMs_ = 0;
};

} // namespace

Mode &digitsPiMode()
{
    static DigitsMode m(true);
    return m;
}

Mode &digitsEMode()
{
    static DigitsMode m(false);
    return m;
}
