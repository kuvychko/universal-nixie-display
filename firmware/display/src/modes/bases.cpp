// Bases: the same arithmetic in base 2 to 10 (the knob, or - / +). Bases up to 10 fit the
// hardware: the Nixies have the digits 0-9, and in base b the dekatron uses b of its ten cathodes.
// A touch on the right-hand panel swaps the two views:
// * stars: the digits of 1/n in base b joined in order on a circle of b points. The digits before
//   the repeat are dim, the repeating cycle orange and closed on itself, then replayed in white.
//   n runs through 2-19 by itself; a touch on the circle moves to the next. The dekatron moves to
//   each digit, the Nixies show the newest digits. Whether 1/n ends or repeats depends on the
//   base: it ends exactly when every prime factor of n divides b.
// * Pascal: Pascal's triangle mod b, 0 black and each other remainder its own colour. A prime
//   base gives a self-similar triangle of triangles (Sierpinski's for 2, by Lucas' theorem); a
//   composite base mixes the patterns of its factors. The dekatron is a gauge of the share of
//   nonzero entries in the row being drawn: full at row b^k - 1, nearly empty at row b^k.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <string.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr int B_MIN = 2, B_MAX = 10;
constexpr int N_MIN = 2, N_MAX = 19;
constexpr int MAXD = 40;                   // pre-period + period digits: at most n - 1 + a few
constexpr uint32_t STEP_MS = 450, HOLD_MS = 3000;
constexpr int SPLIT_X = 182;               // stars: circle left, panel right

constexpr int CX = 90, CY = ui::AREA_Y + 92, R = 70; // the circle
// Pascal: the triangle ends on a row with no zero mod b, so it shows a complete pattern. An entry is
// 0 mod b only if it is 0 mod some prime p of b, and by Lucas' theorem row m p^k - 1 (m < p) has no
// zero mod p: the largest such row count up to MAX_ROWS is drawn (128 for 2, 4, 6, 8, 10; 125 for
// 5; 98 for 7; 81 for 3 and 9; checked on the PC). Cells are scaled so it is always TH px tall.
constexpr int MAX_ROWS = 128;
constexpr int TX = 8, TY = ui::AREA_Y + 14, TH = 172; // the apex, and the height: y 34-206
constexpr uint32_t ROW_MS = 20;

const uint16_t PALETTE[9] = {
    ui::rgb(255, 140, 40), ui::rgb(60, 150, 255), ui::rgb(90, 210, 110), ui::rgb(240, 200, 60),
    ui::rgb(220, 90, 200), ui::rgb(80, 220, 220), ui::rgb(240, 90, 80),  ui::rgb(170, 140, 255),
    ui::rgb(200, 200, 200)};

bool isPrime(int n)
{
    if (n < 2) {
        return false;
    }
    for (int d = 2; d * d <= n; d++) {
        if (n % d == 0) {
            return false;
        }
    }
    return true;
}

int completeRows(int b)
{
    int best = 1, q = b;
    for (int p = 2; q > 1; p++) {
        if (q % p) {
            continue;
        }
        while (q % p == 0) {
            q /= p;
        }
        for (int pk = 1; pk <= MAX_ROWS; pk *= p) {
            for (int m = 1; m < p && m * pk <= MAX_ROWS; m++) {
                best = m * pk > best ? m * pk : best;
            }
        }
    }
    return best;
}

enum View { V_STARS, V_PASCAL };

class BasesMode : public Mode {
public:
    const char *title() const override { return "Bases"; }
    int speedCount() const override { return SPEED_MULTS; }

    void enter() override { restart(); }

    void draw() override
    {
        if (view_ == V_STARS) {
            drawStarsStatic();
            for (int i = 1; i <= shown_; i++) {
                chord(i, chordColour(i));
            }
            panel();
        } else {
            drawPascalStatic();
            pascalRow_ = 0; // a repaint starts the triangle again
            memset(row_, 0, sizeof(row_));
        }
    }

    void tick() override
    {
        uint32_t now = millis();
        if (view_ == V_PASCAL) {
            tickPascal(now);
            return;
        }
        if (now - stepMs_ < scaled(STEP_MS)) {
            return;
        }
        stepMs_ = now;
        int total = pre_ + period_ + (period_ ? 1 : 0); // a cycle closes back on its first digit
        if (shown_ < total - 1) {
            shown_++;
            chord(shown_, chordColour(shown_));
            play(digitAt(shown_));
        } else if (period_ && replay_ < period_) {
            // The cycle once more, one chord at a time in white.
            int i = pre_ + 1 + replay_;
            if (replay_ > 0) {
                chord(i - 1, ui::C_NIXIE);
            }
            chord(i, ui::C_TEXT);
            play(digitAt(i));
            replay_++;
        } else if (holdMs_ == 0) {
            if (period_) {
                chord(pre_ + period_, ui::C_NIXIE);
            }
            holdMs_ = now;
        } else if (now - holdMs_ >= HOLD_MS) {
            n_ = n_ >= N_MAX ? N_MIN : n_ + 1;
            restart();
            ui::clearArea();
            draw();
        }
    }

    void onEncoder(int d) override
    {
        int b = base_ + d;
        base_ = b < B_MIN ? B_MIN : b > B_MAX ? B_MAX : b;
        restart();
        ui::clearArea();
        draw();
    }

    void onTouch(int16_t x, int16_t y) override
    {
        if (y < ui::AREA_Y || y >= ui::AREA_Y + ui::AREA_H) {
            return;
        }
        if (view_ == V_STARS && x < SPLIT_X) {
            n_ = n_ >= N_MAX ? N_MIN : n_ + 1;
        } else {
            view_ = view_ == V_STARS ? V_PASCAL : V_STARS;
        }
        restart();
        ui::clearArea();
        draw();
    }

private:
    // ------------------------------------------------ stars

    void restart()
    {
        expand();
        shown_ = 0;
        replay_ = 0;
        holdMs_ = 0;
        stepMs_ = millis();
        nDigits_ = 0;
        pascalRow_ = 0;
        rows_ = completeRows(base_);
        memset(row_, 0, sizeof(row_));
        if (view_ == V_STARS && pre_ + period_ > 0) {
            play(digitAt(0));
        }
    }

    // 1/n in base b by long division: digits until a remainder repeats (a cycle) or is 0 (it ends).
    void expand()
    {
        int seenAt[N_MAX + 1];
        for (int i = 0; i <= N_MAX; i++) {
            seenAt[i] = -1;
        }
        int r = 1, k = 0;
        pre_ = period_ = 0;
        while (r && k < MAXD) {
            if (seenAt[r] >= 0) {
                pre_ = seenAt[r];
                period_ = k - seenAt[r];
                break;
            }
            seenAt[r] = k;
            digit_[k++] = r * base_ / n_;
            r = r * base_ % n_;
        }
        if (!period_) {
            pre_ = k; // it ends: every digit is "before the repeat"
        }
        len_ = k;
    }

    // Digit i of the path; past the end of a cycle it wraps round the cycle.
    int digitAt(int i) const
    {
        if (i < len_) {
            return digit_[i];
        }
        return period_ ? digit_[pre_ + (i - pre_) % period_] : 0;
    }

    uint16_t chordColour(int i) const { return i <= pre_ ? ui::C_DIM : ui::C_NIXIE; }

    void pointXY(int d, int &x, int &y, int r = R) const
    {
        float a = 2 * (float)M_PI * d / base_; // 0 at the top, clockwise, as the dekatron ring counts
        x = CX + (int)lroundf(r * sinf(a));
        y = CY - (int)lroundf(r * cosf(a));
    }

    // The chord into digit i from digit i - 1.
    void chord(int i, uint16_t colour)
    {
        if (i < 1) {
            return;
        }
        int x0, y0, x1, y1;
        pointXY(digitAt(i - 1), x0, y0);
        pointXY(digitAt(i), x1, y1);
        auto &g = ui::gfx();
        g.drawLine(x0, y0, x1, y1, colour);
        g.drawLine(x0 + 1, y0, x1 + 1, y1, colour); // two pixels wide: easier on the eye
        dot(digitAt(i - 1));
        dot(digitAt(i));
    }

    void dot(int d)
    {
        int x, y;
        pointXY(d, x, y);
        ui::gfx().fillCircle(x, y, 3, ui::C_TEXT);
    }

    void drawStarsStatic()
    {
        auto &g = ui::gfx();
        g.drawCircle(CX, CY, R, ui::C_GRID);
        for (int d = 0; d < base_; d++) {
            int x, y;
            pointXY(d, x, y);
            g.fillCircle(x, y, 3, ui::C_DIM);
            pointXY(d, x, y, R + 12);
            char b[3];
            snprintf(b, sizeof(b), "%d", d);
            ui::text(b, x, y, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
        }
        g.drawFastVLine(SPLIT_X - 4, ui::AREA_Y + 4, ui::AREA_H - 8, ui::C_GRID);
    }

    // "1/7 = 0.(142857)" or "1/8 = 0.125".
    void expansionText(char *b, size_t n) const
    {
        size_t k = 0;
        k += snprintf(b + k, n - k, "0.");
        for (int i = 0; i < len_ && k + 3 < n; i++) {
            if (period_ && i == pre_) {
                b[k++] = '(';
            }
            b[k++] = '0' + digit_[i];
        }
        if (period_ && k + 2 < n) {
            b[k++] = ')';
        }
        b[k] = 0;
    }

    void panel()
    {
        const int x = SPLIT_X;
        char b[64];
        snprintf(b, sizeof(b), "1/%d in base %d", n_, base_);
        ui::text(b, x, ui::AREA_Y + 4, ui::C_TEXT, ui::C_BG, &fonts::Font2, top_left);
        char e[48];
        expansionText(e, sizeof(e));
        ui::text(e, x, ui::AREA_Y + 26, ui::C_NIXIE, ui::C_BG, strlen(e) > 18 ? (const lgfx::IFont *)&fonts::Font0 : (const lgfx::IFont *)&fonts::Font2,
                 top_left);
        const char *l1 = "", *l2 = "";
        char t1[40], t2[40];
        if (!period_) {
            snprintf(t1, sizeof(t1), "ends after %d digit%s", len_, len_ == 1 ? "" : "s");
            snprintf(t2, sizeof(t2), "%d's primes all divide %d", n_, base_);
            l1 = t1, l2 = t2;
        } else {
            snprintf(t1, sizeof(t1), "repeats every %d digit%s", period_, period_ == 1 ? "" : "s");
            l1 = t1;
            if (period_ == n_ - 1) {
                l2 = "the longest possible";
            } else if (pre_) {
                snprintf(t2, sizeof(t2), "after %d digit%s first", pre_, pre_ == 1 ? "" : "s");
                l2 = t2;
            }
        }
        ui::text(l1, x, ui::AREA_Y + 50, ui::C_TEXT, ui::C_BG, &fonts::Font0, top_left);
        ui::text(l2, x, ui::AREA_Y + 62, ui::C_TEXT, ui::C_BG, &fonts::Font0, top_left);
        ui::text("dim: before the repeat", x, ui::AREA_Y + 86, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        ui::text("orange: the cycle", x, ui::AREA_Y + 98, ui::C_NIXIE, ui::C_BG, &fonts::Font0, top_left);
        ui::text("turn: base", x, ui::AREA_Y + 140, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        ui::text("touch circle: next n", x, ui::AREA_Y + 152, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        ui::text("touch here: Pascal", x, ui::AREA_Y + 164, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
    }

    // The digit onto the tubes and the dekatron.
    void play(int d)
    {
        app::dekMoveTo(d, 0);
        recent_[nDigits_ % 6] = d;
        nDigits_++;
        nixc::Frame f = nixc::blankFrame();
        int k = nDigits_ < 6 ? nDigits_ : 6;
        for (int i = 0; i < k; i++) {
            f.digit[6 - k + i] = recent_[(nDigits_ - k + i) % 6];
        }
        app::show(f);
    }

    // ------------------------------------------------ Pascal

    void drawPascalStatic()
    {
        char b[48];
        snprintf(b, sizeof(b), "Pascal mod %d", base_);
        ui::text(b, ui::W - 6, ui::AREA_Y + 4, ui::C_TEXT, ui::C_BG, &fonts::Font2, top_right);
        const char *kind;
        char t[40];
        if (isPrime(base_)) {
            kind = "prime: triangles of";
            snprintf(t, sizeof(t), "triangles, %d-fold", base_);
        } else {
            int p = 2;
            while (base_ % p) {
                p++;
            }
            int q = base_;
            while (q % p == 0) {
                q /= p;
            }
            if (q == 1) { // 4, 8, 9: a power of one prime
                kind = "prime power:";
                snprintf(t, sizeof(t), "%d's pattern, more detail", p);
            } else {      // 6, 10: two primes
                kind = "composite: mixes";
                snprintf(t, sizeof(t), "the %d and %d patterns", p, base_ / p);
            }
        }
        ui::text(kind, ui::W - 6, ui::AREA_Y + 26, ui::C_TEXT, ui::C_BG, &fonts::Font0, top_right);
        ui::text(t, ui::W - 6, ui::AREA_Y + 38, ui::C_TEXT, ui::C_BG, &fonts::Font0, top_right);
        ui::text("black: 0 (divisible)", ui::W - 6, ui::AREA_Y + 62, ui::C_DIM, ui::C_BG, &fonts::Font0, top_right);
        ui::text("colours: remainders", ui::W - 6, ui::AREA_Y + 74, ui::C_DIM, ui::C_BG, &fonts::Font0, top_right);
        ui::text("turn: base", ui::W - 6, ui::AREA_Y + 152, ui::C_DIM, ui::C_BG, &fonts::Font0, top_right);
        ui::text("touch: stars", ui::W - 6, ui::AREA_Y + 164, ui::C_DIM, ui::C_BG, &fonts::Font0, top_right);
    }

    void tickPascal(uint32_t now)
    {
        if (pascalRow_ >= rows_ || now - rowMs_ < scaled(ROW_MS)) {
            return;
        }
        rowMs_ = now;
        int r = pascalRow_;
        // Row r from row r - 1, in place from the right: C(r, k) = C(r-1, k-1) + C(r-1, k).
        row_[r] = 1;
        for (int k = r - 1; k > 0; k--) {
            row_[k] = (row_[k] + row_[k - 1]) % base_;
        }
        row_[0] = 1;
        auto &g = ui::gfx();
        int nonzero = 0;
        // Cell edges on a scaled grid, so cells of 1 or 2 px tile without gaps.
        auto edge = [&](float i) { return (int)lroundf(i * TH / rows_); };
        int y0 = TY + edge(r), y1 = TY + edge(r + 1);
        float left = (rows_ - 1 - r) / 2.0f; // centred under the apex, left of the text
        for (int k = 0; k <= r; k++) {
            if (row_[k]) {
                nonzero++;
                int x0 = TX + edge(left + k), x1 = TX + edge(left + k + 1);
                g.fillRect(x0, y0, x1 - x0, y1 - y0, PALETTE[(row_[k] - 1) % 9]);
            }
        }
        app::dekGauge(nonzero * 10.0f / (r + 1));
        // Tubes: the row number, and how many of its entries are not divisible by the base.
        nixc::Frame f = nixc::blankFrame();
        nixc::numberFrame((uint32_t)r * 1000 + nonzero, f);
        f.points = nix::pointRight(3);
        app::show(f);
        pascalRow_++;
    }

    int base_ = 10, n_ = 7;
    View view_ = V_STARS;
    uint8_t digit_[MAXD] = {};
    int len_ = 0, pre_ = 0, period_ = 0;
    int shown_ = 0, replay_ = 0;
    uint32_t stepMs_ = 0, holdMs_ = 0;
    uint8_t recent_[6] = {};
    int nDigits_ = 0;
    uint8_t row_[MAX_ROWS + 1] = {};
    int rows_ = 81;
    int pascalRow_ = 0;
    uint32_t rowMs_ = 0;
};

} // namespace

Mode &basesMode()
{
    static BasesMode m;
    return m;
}
