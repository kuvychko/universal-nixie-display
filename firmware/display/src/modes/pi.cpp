// Monte Carlo pi (plan §7.5): random points in the unit square; the fraction inside the quarter
// circle is pi/4. The TFT plots the points, the tubes show the estimate as 3.14159 (right point of
// tube 1), and the dekatron is an eye centred at the bottom of the ring whose half-width is the
// error (50 cathodes per unit, 0.1-5), closing as the estimate converges. The encoder sets the
// rate; a touch on the plot
// starts over.
// SPDX-License-Identifier: MIT
#include <esp_random.h>
#include <math.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr uint32_t RATES[] = {10, 50, 200, 1000, 5000}; // points/s
constexpr int NRATES = sizeof(RATES) / sizeof(RATES[0]);
constexpr int MAX_PER_PASS = 200;   // keeps the loop responsive at the top rate
constexpr uint32_t NIXIE_MS = 250;
constexpr uint32_t EYE_MS = 250;    // the eye follows the error 4 times a second
constexpr int SIDE = ui::AREA_H - 4;
constexpr int SX = 4, SY = ui::AREA_Y + 2;
constexpr int PANEL_X = SX + SIDE + 10;

class PiMode : public Mode {
public:
    const char *title() const override { return "Monte Carlo pi"; }

    void enter() override
    {
        n_ = 0;
        inside_ = 0;
        acc_ = 0;
        lastMs_ = millis();
        nixMs_ = eyeMs_ = millis();
        eye_ = 5;
    }

    void draw() override
    {
        auto &g = ui::gfx();
        g.drawRect(SX - 1, SY - 1, SIDE + 2, SIDE + 2, ui::C_GRID);
        for (int i = 0; i < SIDE; i++) { // the quarter circle, both ways round so it has no gaps
            int j = (int)lround(sqrt((double)(SIDE - 1) * (SIDE - 1) - (double)i * i));
            g.drawPixel(SX + i, SY + SIDE - 1 - j, ui::C_DIM);
            g.drawPixel(SX + j, SY + SIDE - 1 - i, ui::C_DIM);
        }
        ui::text("points", PANEL_X, ui::AREA_Y + 4, ui::C_DIM, ui::C_BG, &fonts::Font2, top_left);
        ui::text("estimate", PANEL_X, ui::AREA_Y + 44, ui::C_DIM, ui::C_BG, &fonts::Font2, top_left);
        ui::text("error", PANEL_X, ui::AREA_Y + 84, ui::C_DIM, ui::C_BG, &fonts::Font2, top_left);
        ui::text("rate (turn)", PANEL_X, ui::AREA_Y + 124, ui::C_DIM, ui::C_BG, &fonts::Font2, top_left);
        ui::text("touch plot: restart", PANEL_X, ui::AREA_Y + 170, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        panel();
    }

    void tick() override
    {
        uint32_t now = millis();
        acc_ += (now - lastMs_) * RATES[rate_];
        lastMs_ = now;
        int todo = acc_ / 1000;
        if (todo > MAX_PER_PASS) {
            todo = MAX_PER_PASS;
            acc_ = 0; // the rate is a target, not owed
        } else {
            acc_ -= todo * 1000;
        }
        auto &g = ui::gfx();
        for (int i = 0; i < todo; i++) {
            float x = (esp_random() >> 8) / 16777216.0f;
            float y = (esp_random() >> 8) / 16777216.0f;
            bool in = x * x + y * y < 1.0f;
            n_++;
            inside_ += in;
            g.drawPixel(SX + (int)(x * SIDE), SY + SIDE - 1 - (int)(y * SIDE), in ? ui::C_NIXIE : ui::C_ACCENT);
        }
        if (now - nixMs_ >= NIXIE_MS) {
            nixMs_ = now;
            showEstimate();
            panel();
        }
        if (now - eyeMs_ >= EYE_MS && n_) {
            eyeMs_ = now;
            float h = fabsf((float)(estimate() - M_PI)) * 50;
            eye_ = h < 0.1f ? 0.1f : h > 5 ? 5 : h;
        }
        app::dekEye(app::DEK_BOTTOM_CATHODE, eye_);
    }

    // Speed: the rate the knob sets, also from the speed screen.
    int speedCount() const override { return NRATES; }
    int speedIndex() const override { return rate_; }
    void setSpeed(int i) override { onEncoder(i - rate_); }
    void speedLabel(int i, char *b, int n) const override
    {
        snprintf(b, n, "%u %s", (unsigned)RATES[i < 0 ? 0 : i >= NRATES ? NRATES - 1 : i], "points/s");
    }

    void onEncoder(int d) override
    {
        int r = rate_ + d;
        rate_ = r < 0 ? 0 : r >= NRATES ? NRATES - 1 : r;
        panel();
    }

    void onTouch(int16_t x, int16_t y) override
    {
        if (x < SX + SIDE && y >= SY && y < SY + SIDE) {
            enter();
            ui::clearArea();
            draw();
        }
    }

private:
    double estimate() const { return n_ ? 4.0 * inside_ / n_ : 0.0; }

    void showEstimate()
    {
        nixc::Frame f = nixc::blankFrame();
        if (n_) {
            uint32_t v = (uint32_t)lround(estimate() * 100000); // d.ddddd; at most 400000
            for (int t = 5; t >= 0; t--) {
                f.digit[t] = v % 10;
                v /= 10;
            }
            f.points = nix::pointRight(1);
        }
        app::show(f);
    }

    void panel()
    {
        char b[32];
        snprintf(b, sizeof(b), "%lu      ", (unsigned long)n_);
        ui::text(b, PANEL_X, ui::AREA_Y + 20, ui::C_TEXT, ui::C_BG, &fonts::Font4, top_left);
        snprintf(b, sizeof(b), "%.5f   ", estimate());
        ui::text(b, PANEL_X, ui::AREA_Y + 60, ui::C_NIXIE, ui::C_BG, &fonts::Font4, top_left);
        snprintf(b, sizeof(b), "%+.5f   ", n_ ? estimate() - M_PI : 0.0);
        ui::text(b, PANEL_X, ui::AREA_Y + 100, ui::C_TEXT, ui::C_BG, &fonts::Font2, top_left);
        snprintf(b, sizeof(b), "%lu /s     ", (unsigned long)RATES[rate_]);
        ui::text(b, PANEL_X, ui::AREA_Y + 140, ui::C_TEXT, ui::C_BG, &fonts::Font2, top_left);
    }

    uint32_t n_ = 0, inside_ = 0;
    uint32_t acc_ = 0, lastMs_ = 0, nixMs_ = 0, eyeMs_ = 0;
    float eye_ = 5;
    int rate_ = 2;
};

} // namespace

Mode &piMode()
{
    static PiMode m;
    return m;
}
