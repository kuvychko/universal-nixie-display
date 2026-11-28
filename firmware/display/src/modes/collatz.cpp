// Collatz (plan §7.5): from a start value n0 (the encoder sets it), n -> n/2 when even, 3n+1 when
// odd, until 1. The tubes show n; the dekatron is a gauge of the hailstone's height (log10 n, 6 decades over the
// ring) and spins two turns on reaching 1; the TFT plots the
// trajectory. A value over 999999 cannot be shown: it is flagged and the demo moves to the next
// start value, never wrapping (plan §6).
// SPDX-License-Identifier: MIT
#include <math.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr uint32_t STEP_MS = 200;
constexpr uint32_t HOLD_MS = 3000;
constexpr uint32_t LIMIT = 999999;
constexpr int PX = 34, PY = ui::AREA_Y + 30, PW = ui::W - PX - 6, PH = ui::AREA_H - 30 - 14;

class CollatzMode : public Mode {
public:
    const char *title() const override { return "Collatz"; }

    void enter() override { start(n0_); }

    void draw() override
    {
        auto &g = ui::gfx();
        g.drawFastVLine(PX - 1, PY, PH, ui::C_DIM);
        g.drawFastHLine(PX - 1, PY + PH, PW + 1, ui::C_DIM);
        char b[16];
        snprintf(b, sizeof(b), "%lu", (unsigned long)yMax_);
        ui::text(b, PX - 3, PY, ui::C_DIM, ui::C_BG, &fonts::Font0, top_right);
        ui::text("0", PX - 3, PY + PH, ui::C_DIM, ui::C_BG, &fonts::Font0, bottom_right);
        snprintf(b, sizeof(b), "%u steps", total_);
        ui::text(b, PX + PW, PY + PH + 3, ui::C_DIM, ui::C_BG, &fonts::Font0, top_right);
        // Replay the trajectory so far.
        uint64_t n = n0_;
        int lx = xOf(0), ly = yOf(n);
        for (uint16_t i = 1; i <= step_; i++) {
            n = next(n);
            int x = xOf(i), y = yOf(n);
            g.drawLine(lx, ly, x, y, ui::C_NIXIE);
            lx = x, ly = y;
        }
        lastX_ = lx, lastY_ = ly;
        header();
    }

    void tick() override
    {
        if (!overflow_) {
            app::dekGauge(log10f((float)n_) / 6 * 10); // offered every pass: sent on change
        }
        uint32_t now = millis();
        if ((int32_t)(now - nextMs_) < 0) {
            return;
        }
        nextMs_ = now + STEP_MS;
        if (done_ || overflow_) {
            if (now - endMs_ >= HOLD_MS) {
                n0_ = n0_ >= LIMIT ? 1 : n0_ + 1;
                start(n0_);
                ui::clearArea();
                draw();
            }
            return;
        }
        uint64_t m = next(n_);
        step_++;
        int x = xOf(step_), y = yOf(m);
        ui::gfx().drawLine(lastX_, lastY_, x, y, ui::C_NIXIE);
        lastX_ = x, lastY_ = y;
        if (m > LIMIT) {
            overflow_ = true;
            endMs_ = now;
            nixc::Frame f = nixc::blankFrame();
            app::show(f);
            header();
            return;
        }
        n_ = m;
        showN();
        if (n_ == 1) {
            done_ = true;
            endMs_ = now;
            app::dekSpin(100, 1500, 3000, 2);
        }
        header();
    }

    void onEncoder(int d) override
    {
        long v = (long)n0_ + d;
        n0_ = v < 1 ? 1 : v > (long)LIMIT ? LIMIT : v;
        start(n0_);
        ui::clearArea();
        draw();
    }

private:
    static uint64_t next(uint64_t n) { return n & 1 ? 3 * n + 1 : n / 2; }

    void start(uint32_t n0)
    {
        n0_ = n0;
        n_ = n0;
        step_ = 0;
        done_ = n0 == 1;
        overflow_ = false;
        endMs_ = millis();
        nextMs_ = millis() + STEP_MS;
        // Run it once ahead for the plot's scales: length to 1, and the peak (capped where the
        // tubes stop, since the run ends there).
        uint64_t n = n0;
        total_ = 0;
        peak_ = n0;
        while (n != 1 && total_ < 2000) {
            n = next(n);
            total_++;
            if (n > peak_) {
                peak_ = n;
            }
            if (n > LIMIT) {
                break;
            }
        }
        yMax_ = peak_ > LIMIT ? LIMIT : (uint32_t)peak_;
        if (yMax_ < 2) {
            yMax_ = 2;
        }
        showN();
    }

    void showN()
    {
        nixc::Frame f = nixc::blankFrame();
        nixc::numberFrame((uint32_t)n_, f);
        app::show(f);
    }

    int xOf(uint16_t i) const { return PX + (total_ ? (int)((long)i * (PW - 1) / total_) : 0); }
    int yOf(uint64_t n) const
    {
        if (n > yMax_) {
            n = yMax_;
        }
        return PY + PH - 1 - (int)((uint64_t)(PH - 1) * n / yMax_);
    }

    void header()
    {
        char b[80];
        if (overflow_) {
            snprintf(b, sizeof(b), "  n0=%lu: step %u exceeds 999999 (6 digits)  ", (unsigned long)n0_, step_);
            ui::text(b, ui::W / 2, ui::AREA_Y + 12, ui::C_BAD, ui::C_BG, &fonts::Font2, middle_center);
            return;
        }
        snprintf(b, sizeof(b), "  n0=%lu  step %u/%u  n=%lu%s  ", (unsigned long)n0_, step_, total_,
                 (unsigned long)n_, done_ ? "  done" : "");
        ui::text(b, ui::W / 2, ui::AREA_Y + 12, ui::C_TEXT, ui::C_BG, &fonts::Font2, middle_center);
    }

    uint32_t n0_ = 27;
    uint64_t n_ = 27;
    uint16_t step_ = 0, total_ = 0;
    uint64_t peak_ = 0;
    uint32_t yMax_ = 2;
    bool done_ = false, overflow_ = false;
    uint32_t nextMs_ = 0, endMs_ = 0;
    int lastX_ = PX, lastY_ = PY;
};

} // namespace

Mode &collatzMode()
{
    static CollatzMode m;
    return m;
}
