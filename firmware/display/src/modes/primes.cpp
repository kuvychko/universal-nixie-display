// Primes (plan §7.5): count up, with the last prime on the tubes; the dekatron is a gauge of the gap since the last
// prime (half a cathode per count, full at 20) and spins once on a twin prime; the TFT draws
// an Ulam spiral (primes lit). The encoder sets the counting rate. At 999999 the count stops and
// says so: it never wraps.
// SPDX-License-Identifier: MIT
#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr uint32_t LIMIT = 999999;
constexpr uint16_t RATES[] = {1, 2, 5, 10, 20}; // counts/s; 20 keeps frames under ~10 % of the bus
constexpr int NRATES = sizeof(RATES) / sizeof(RATES[0]);
constexpr int CELL = 2;
constexpr int SIDE = (ui::AREA_H - 4) / CELL; // cells per side (94)
constexpr int SX = 4, SY = ui::AREA_Y + 2;
constexpr int PANEL_X = SX + SIDE * CELL + 10;

bool isPrime(uint32_t n)
{
    if (n < 2) {
        return false;
    }
    if (n % 2 == 0) {
        return n == 2;
    }
    for (uint32_t d = 3; d * d <= n; d += 2) {
        if (n % d == 0) {
            return false;
        }
    }
    return true;
}

class PrimesMode : public Mode {
public:
    const char *title() const override { return "Primes"; }

    void enter() override
    {
        k_ = 0;
        count_ = 0;
        last_ = 0;
        twins_ = 0;
        stopped_ = false;
        w_ = Walk();
        nextMs_ = millis();
        app::show(nixc::blankFrame());
    }

    void draw() override
    {
        ui::gfx().drawRect(SX - 1, SY - 1, SIDE * CELL + 2, SIDE * CELL + 2, ui::C_GRID);
        // Not stored: replay the part of the spiral that fits, then carry on from the walk's state.
        Walk saved = w_;
        w_ = Walk();
        uint32_t n = k_ < (uint32_t)(SIDE * SIDE) ? k_ : SIDE * SIDE;
        for (uint32_t i = 1; i <= n; i++) {
            plot(isPrime(i));
        }
        w_ = saved;
        panel(true);
    }

    void tick() override
    {
        if (last_) {
            uint32_t gap = k_ - last_;
            app::dekGauge((gap > 20 ? 20 : gap) / 2.0f);
        }
        uint32_t now = millis();
        if (stopped_ || (int32_t)(now - nextMs_) < 0) {
            return;
        }
        nextMs_ = now + 1000 / RATES[rate_];
        if (k_ >= LIMIT) {
            stopped_ = true;
            ui::text("end of the six digits", PANEL_X, ui::AREA_Y + 160, ui::C_BAD, ui::C_BG, &fonts::Font2,
                     top_left);
            return;
        }
        k_++;
        bool p = isPrime(k_);
        if (p) {
            if (last_ && k_ - last_ == 2) {
                twins_++;
                app::dekSpin(200, 1500, 4000, 1); // skipped if the last one is still spinning
            }
            count_++;
            last_ = k_;
        }
        plot(p);
        if (p) { // the tubes hold the last prime until the next one (blank before the first, 2)
            nixc::Frame f = nixc::blankFrame();
            nixc::numberFrame(last_, f);
            app::show(f);
        }
        panel(false);
    }

    // Speed: the rate the knob sets, also from the speed screen.
    int speedCount() const override { return NRATES; }
    int speedIndex() const override { return rate_; }
    void setSpeed(int i) override { onEncoder(i - rate_); }
    void speedLabel(int i, char *b, int n) const override
    {
        snprintf(b, n, "%u %s", (unsigned)RATES[i < 0 ? 0 : i >= NRATES ? NRATES - 1 : i], "counts/s");
    }

    void onEncoder(int d) override
    {
        int r = rate_ + d;
        rate_ = r < 0 ? 0 : r >= NRATES ? NRATES - 1 : r;
        panel(false);
    }

private:
    // Ulam spiral: 1 at the centre, then right 1, up 1, left 2, down 2, right 3, ...
    void plot(bool prime)
    {
        int cx = SIDE / 2 + w_.x, cy = SIDE / 2 - w_.y;
        if (cx >= 0 && cx < SIDE && cy >= 0 && cy < SIDE) {
            ui::gfx().fillRect(SX + cx * CELL, SY + cy * CELL, CELL, CELL, prime ? ui::C_NIXIE : ui::C_GRID);
        }
        w_.x += w_.dx, w_.y += w_.dy;
        if (++w_.segPos == w_.segLen) {
            w_.segPos = 0;
            int t = w_.dx;
            w_.dx = -w_.dy, w_.dy = t; // turn left
            if (++w_.turns % 2 == 0) {
                w_.segLen++;
            }
        }
    }

    void panel(bool full)
    {
        char b[32];
        const int x = PANEL_X;
        if (full) {
            ui::text("count", x, ui::AREA_Y + 4, ui::C_DIM, ui::C_BG, &fonts::Font2, top_left);
            ui::text("primes (twins)", x, ui::AREA_Y + 44, ui::C_DIM, ui::C_BG, &fonts::Font2, top_left);
            ui::text("last prime", x, ui::AREA_Y + 84, ui::C_DIM, ui::C_BG, &fonts::Font2, top_left);
            ui::text("rate (turn)", x, ui::AREA_Y + 124, ui::C_DIM, ui::C_BG, &fonts::Font2, top_left);
        }
        snprintf(b, sizeof(b), "%lu      ", (unsigned long)k_);
        ui::text(b, x, ui::AREA_Y + 20, ui::C_TEXT, ui::C_BG, &fonts::Font4, top_left);
        snprintf(b, sizeof(b), "%lu (%lu)    ", (unsigned long)count_, (unsigned long)twins_);
        ui::text(b, x, ui::AREA_Y + 60, ui::C_TEXT, ui::C_BG, &fonts::Font4, top_left);
        snprintf(b, sizeof(b), "%lu      ", (unsigned long)last_);
        ui::text(b, x, ui::AREA_Y + 100, ui::C_NIXIE, ui::C_BG, &fonts::Font4, top_left);
        snprintf(b, sizeof(b), "%u /s    ", RATES[rate_]);
        ui::text(b, x, ui::AREA_Y + 140, ui::C_TEXT, ui::C_BG, &fonts::Font2, top_left);
    }

    uint32_t k_ = 0, count_ = 0, last_ = 0, twins_ = 0;
    int rate_ = 2;
    bool stopped_ = false;
    struct Walk {
        int x = 0, y = 0, dx = 1, dy = 0, segLen = 1, segPos = 0, turns = 0;
    } w_;
    uint32_t nextMs_ = 0;
};

} // namespace

Mode &primesMode()
{
    static PrimesMode m;
    return m;
}
