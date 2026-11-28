// Simple pendulum: the knob (or - / +) sets the length L; the period T = 2 pi sqrt(L / g) for small
// swings. The dekatron swings about the bottom of the ring with that period (SWING, amplitude two
// cathodes = 72 degrees), tubes 1-3 show L in metres and tubes 4-6 T in seconds (1.00 2.01), and
// the TFT draws the pendulum and its phase portrait (angle against angular velocity), in step with
// the tube from the moment the swing is sent.
// SPDX-License-Identifier: MIT
#include <math.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr float G = 9.80665f; // standard gravity, m/s^2
// Lengths in centimetres: the steps a knob detent takes, 0.10-10.0 m.
constexpr uint16_t LENGTHS[] = {10, 15, 20, 25, 30, 40, 50, 60, 75, 100, 125, 150, 200, 250, 300, 400, 500,
                                600, 750, 1000};
constexpr int NLEN = sizeof(LENGTHS) / sizeof(LENGTHS[0]);
constexpr uint8_t AMP = 2;                       // cathodes
constexpr float AMP_RAD = AMP * 2 * (float)M_PI / 10; // 72 degrees
constexpr uint32_t FRAME_MS = 33;

constexpr int PIVX = 96, PIVY = ui::AREA_Y + 30, ARM = 90, BOB = 7; // 72 degrees: x 10-182
constexpr int CX = 250, CY = ui::AREA_Y + 100, RX = 56, RY = 56; // phase portrait

class PendulumMode : public Mode {
public:
    const char *title() const override { return "Pendulum"; }

    void enter() override
    {
        t0_ = millis();
        show();
    }

    void draw() override
    {
        auto &g = ui::gfx();
        g.fillRect(PIVX - 30, PIVY - 4, 60, 3, ui::C_DIM);
        g.drawFastHLine(CX - RX - 8, CY, 2 * RX + 16, ui::C_GRID);
        g.drawFastVLine(CX, CY - RY - 8, 2 * RY + 16, ui::C_GRID);
        g.drawEllipse(CX, CY, RX, RY, ui::C_DIM);
        ui::text("angle", CX + RX + 6, CY + 4, ui::C_DIM, ui::C_BG, &fonts::Font0, top_right);
        ui::text("speed", CX + 4, CY - RY - 8, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        lastBx_ = -1;
        lastDx_ = -1;
        label();
    }

    void tick() override
    {
        if (app::dekSwing(app::DEK_BOTTOM_CATHODE, AMP, periodMs())) {
            t0_ = millis(); // the tube starts its sine now
        }
        uint32_t now = millis();
        if (now - frameMs_ < FRAME_MS) {
            return;
        }
        frameMs_ = now;
        float ph = 2 * (float)M_PI * ((now - t0_) % periodMs()) / periodMs();
        // The tube starts clockwise, which from the bottom of this ring is towards 9 o'clock: to the
        // left, a negative angle here.
        float theta = -AMP_RAD * sinf(ph);
        float omega = -cosf(ph); // in units of the peak angular velocity
        auto &g = ui::gfx();
        int bx = PIVX + (int)lroundf(ARM * sinf(theta)), by = PIVY + (int)lroundf(ARM * cosf(theta));
        if (lastBx_ >= 0) {
            g.drawLine(PIVX, PIVY, lastBx_, lastBy_, ui::C_BG);
            g.fillCircle(lastBx_, lastBy_, BOB, ui::C_BG);
        }
        g.drawLine(PIVX, PIVY, bx, by, ui::C_DIM);
        g.fillCircle(bx, by, BOB, ui::C_NIXIE);
        lastBx_ = bx, lastBy_ = by;
        int dx = CX + (int)lroundf(RX * theta / AMP_RAD), dy = CY - (int)lroundf(RY * omega);
        if (lastDx_ >= 0) {
            g.fillCircle(lastDx_, lastDy_, 3, ui::C_BG);
            g.drawEllipse(CX, CY, RX, RY, ui::C_DIM); // mend the curve under the dot
            g.drawFastHLine(CX - RX - 8, CY, 2 * RX + 16, ui::C_GRID);
            g.drawFastVLine(CX, CY - RY - 8, 2 * RY + 16, ui::C_GRID);
        }
        g.fillCircle(dx, dy, 3, ui::C_NIXIE);
        lastDx_ = dx, lastDy_ = dy;
    }

    void onEncoder(int d) override
    {
        int i = li_ + d;
        li_ = i < 0 ? 0 : i >= NLEN ? NLEN - 1 : i;
        show();
        label();
    }

private:
    float lengthM() const { return LENGTHS[li_] / 100.0f; }
    float periodS() const { return 2 * (float)M_PI * sqrtf(lengthM() / G); }
    uint16_t periodMs() const { return (uint16_t)lroundf(periodS() * 1000); } // 634-6343 ms

    void show()
    {
        nixc::Frame f = nixc::blankFrame();
        int l = LENGTHS[li_];          // cm
        if (l < 1000) {                 // d.dd
            f.digit[0] = l / 100, f.digit[1] = l / 10 % 10, f.digit[2] = l % 10;
            f.points = nix::pointRight(1);
        } else {                        // 10.0
            f.digit[0] = 1, f.digit[1] = 0, f.digit[2] = 0;
            f.points = nix::pointRight(2);
        }
        int t = (int)lroundf(periodS() * 100); // d.dd s
        f.digit[3] = t / 100, f.digit[4] = t / 10 % 10, f.digit[5] = t % 10;
        f.points |= nix::pointRight(4);
        app::show(f);
    }

    void label()
    {
        char b[64];
        snprintf(b, sizeof(b), "  L = %.2f m   T = 2 pi sqrt(L/g) = %.2f s  ", lengthM(), periodS());
        ui::text(b, ui::W / 2, ui::AREA_Y + ui::AREA_H - 10, ui::C_TEXT, ui::C_BG, &fonts::Font2, middle_center);
    }

    int li_ = 9; // 1.00 m: T = 2.01 s
    uint32_t t0_ = 0, frameMs_ = 0;
    int lastBx_ = -1, lastBy_ = 0, lastDx_ = -1, lastDy_ = 0;
};

} // namespace

Mode &pendulumMode()
{
    static PendulumMode m;
    return m;
}
