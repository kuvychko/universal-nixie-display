// Logistic map: x -> r x (1 - x). The knob (or - / +) sets r from 2.50 to 4.00. The dekatron is a
// gauge of x, streamed as it iterates ten times a second; tubes 1-3 show r (3.57) and tubes 4-6
// show x (.834). The TFT draws the bifurcation diagram once, marks the current r, and follows x on
// a strip at the right: one fixed point, then period 2, 4, 8 ... and chaos past r = 3.5699.
// SPDX-License-Identifier: MIT
#include <math.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr int R_MIN = 250, R_MAX = 400;     // r in hundredths
constexpr uint32_t STEP_MS = 100;
constexpr int PX = 6, PY = ui::AREA_Y + 22, PW = 280, PH = ui::AREA_H - 22 - 4;
constexpr int SX = PX + PW + 8, SW = ui::W - SX - 4; // the x strip
constexpr int WARMUP = 400, PLOT = 120;
constexpr int MAX_PERIOD = 64;

float rOfColumn(int c) { return 2.5f + 1.5f * c / (PW - 1); }
int columnOfR(int rc) { return (int)lroundf((rc - R_MIN) / 150.0f * (PW - 1)); }
int yOf(float x) { return PY + PH - 1 - (int)lroundf(x * (PH - 1)); }

class LogisticMode : public Mode {
public:
    const char *title() const override { return "Logistic map"; }

    void enter() override { setR(rc_); }

    void draw() override
    {
        auto &g = ui::gfx();
        g.drawRect(PX - 1, PY - 1, PW + 2, PH + 2, ui::C_GRID);
        g.drawRect(SX - 1, PY - 1, SW + 2, PH + 2, ui::C_GRID);
        for (int c = 0; c < PW; c++) {
            column(c, c == columnOfR(rc_) ? ui::C_ACCENT : ui::C_DIM);
        }
        header();
        stripY_ = -1;
    }

    void tick() override
    {
        app::dekGauge(x_ * 10);
        uint32_t now = millis();
        if ((int32_t)(now - nextMs_) < 0) {
            return;
        }
        nextMs_ = now + STEP_MS;
        x_ = r() * x_ * (1 - x_);
        show();
        auto &g = ui::gfx();
        int y = yOf(x_);
        if (stripY_ >= 0) {
            g.fillRect(SX, stripY_ - 1, SW, 3, ui::C_BG);
        }
        g.fillRect(SX, y - 1, SW, 3, ui::C_NIXIE);
        stripY_ = y;
        g.drawPixel(PX + columnOfR(rc_), y, ui::C_NIXIE); // the orbit lands on the diagram
        header();
    }

    void onEncoder(int d) override
    {
        int old = rc_;
        int v = rc_ + d;
        setR(v < R_MIN ? R_MIN : v > R_MAX ? R_MAX : v);
        if (rc_ != old) {
            column(columnOfR(old), ui::C_DIM);
            column(columnOfR(rc_), ui::C_ACCENT);
            header();
        }
    }

private:
    float r() const { return rc_ / 100.0f; }

    void setR(int rc)
    {
        rc_ = rc;
        x_ = 0.5f;
        nextMs_ = millis();
        // The period of the orbit the iteration settles on, for the header.
        float x = 0.5f, rr = r();
        for (int i = 0; i < 2000; i++) {
            x = rr * x * (1 - x);
        }
        float x0 = x;
        period_ = 0;
        for (int p = 1; p <= MAX_PERIOD; p++) {
            x = rr * x * (1 - x);
            if (fabsf(x - x0) < 1e-4f) {
                period_ = p;
                break;
            }
        }
        show();
    }

    void column(int c, uint16_t colour)
    {
        auto &g = ui::gfx();
        g.drawFastVLine(PX + c, PY, PH, ui::C_BG);
        float rr = rOfColumn(c), x = 0.5f;
        for (int i = 0; i < WARMUP; i++) {
            x = rr * x * (1 - x);
        }
        for (int i = 0; i < PLOT; i++) {
            x = rr * x * (1 - x);
            g.drawPixel(PX + c, yOf(x), colour);
        }
    }

    void show()
    {
        nixc::Frame f = nixc::blankFrame();
        f.digit[0] = rc_ / 100;
        f.digit[1] = rc_ / 10 % 10;
        f.digit[2] = rc_ % 10;
        int xm = (int)lroundf(x_ * 1000);
        if (xm > 999) {
            xm = 999;
        }
        f.digit[3] = xm / 100;
        f.digit[4] = xm / 10 % 10;
        f.digit[5] = xm % 10;
        f.points = nix::pointRight(1) | nix::pointLeft(4);
        app::show(f);
    }

    void header()
    {
        char b[64], p[16];
        if (period_) {
            snprintf(p, sizeof(p), "period %d", period_);
        } else {
            snprintf(p, sizeof(p), "chaotic");
        }
        snprintf(b, sizeof(b), "  r = %.2f   x = %.3f   %s  ", r(), x_, p);
        ui::text(b, ui::W / 2, ui::AREA_Y + 10, ui::C_TEXT, ui::C_BG, &fonts::Font2, middle_center);
    }

    int rc_ = 357;
    float x_ = 0.5f;
    int period_ = 0;
    int stripY_ = -1;
    uint32_t nextMs_ = 0;
};

} // namespace

Mode &logisticMode()
{
    static LogisticMode m;
    return m;
}
