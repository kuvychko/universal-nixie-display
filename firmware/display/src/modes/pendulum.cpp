// Simple pendulum: the knob (or - / +) sets the length L; the period T = 2 pi sqrt(L / g) for small
// swings. The pendulum swings 25 degrees either way of straight down, where that formula is 1.2%
// short of the true period (2 K(sin 12.5 deg) / pi = 1.0120). The display computes the swing and
// streams it to the dekatron as a narrow wedge at the bob's angle magnified 3.6 times, so the glow
// still sweeps 90 degrees either way: 3 o'clock to 9 o'clock on the ring as mounted, centred on its
// true bottom (cathode 4.58, between two cathodes, which a whole-cathode SWING cannot centre on).
// Tubes 1-3 show L in metres and tubes 4-6 T in seconds (1.00 2.01); the TFT draws the pendulum at
// its true angle and its phase portrait (angle against angular velocity) from the same clock as the
// tube.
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
constexpr float AMP_RAD = 25 * (float)M_PI / 180; // the swing: 25 degrees either way
constexpr float DEK_AMP_RAD = (float)M_PI / 2;     // on the ring, magnified: 90 degrees, 2.5 cathodes
constexpr float GLOW_HALF = 0.3f;            // the wedge, in cathodes either side of the bob
// Extra reach on the 9 o'clock side, in cathodes: by eye on the mounted tube, where the swing looked
// short on that side (user, 2026-11-28). The TFT keeps the true angle.
constexpr float LEFT_TRIM = 0.73f;
constexpr uint32_t FRAME_MS = 33;

constexpr int PIVX = 96, PIVY = ui::AREA_Y + 12, ARM = 150, BOB = 7; // 25 degrees: x 33-159
// The ends of the swing, 25 degrees each way: faint lines from the pivot.
void limits(lgfx::LovyanGFX &g)
{
    for (int side = -1; side <= 1; side += 2) {
        float a = side * AMP_RAD;
        int ex = PIVX + (int)lroundf((ARM + BOB + 6) * sinf(a)), ey = PIVY + (int)lroundf((ARM + BOB + 6) * cosf(a));
        g.drawLine(PIVX, PIVY, ex, ey, ui::C_GRID);
    }
}

constexpr int CX = 250, CY = ui::AREA_Y + 100, RX = 56, RY = 56; // phase portrait

class PendulumMode : public Mode {
public:
    const char *title() const override { return "Pendulum"; }
    int speedCount() const override { return SPEED_MULTS; }

    void enter() override
    {
        t0_ = millis();
        simMs_ = 0;
        show();
    }

    void draw() override
    {
        auto &g = ui::gfx();
        g.fillRect(PIVX - 30, PIVY - 4, 60, 3, ui::C_DIM);
        limits(g);
        ui::text("25", PIVX + (int)lroundf((ARM + 14) * sinf(AMP_RAD)) + 4, PIVY + (int)lroundf((ARM + 14) * cosf(AMP_RAD)),
                 ui::C_DIM, ui::C_BG, &fonts::Font0, middle_left);
        g.drawFastHLine(CX - RX - 8, CY, 2 * RX + 16, ui::C_GRID);
        g.drawFastVLine(CX, CY - RY - 8, 2 * RY + 16, ui::C_GRID);
        g.drawEllipse(CX, CY, RX, RY, ui::C_DIM);
        // Clear of the curve: "angle" inside it under the axis' right end, "speed" above the axis.
        ui::text("angle", CX + RX - 8, CY + 3, ui::C_DIM, ui::C_BG, &fonts::Font0, top_right);
        ui::text("speed", CX + 4, CY - RY - 18, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        lastBx_ = -1;
        lastDx_ = -1;
        label();
    }

    void tick() override
    {
        uint32_t now = millis();
        // The pendulum's own clock, run at the speed (slow motion or fast), kept within a period.
        simMs_ = fmodf(simMs_ + (now - t0_) * speedX(), periodMs());
        t0_ = now;
        float ph = 2 * (float)M_PI * simMs_ / periodMs();
        float theta = AMP_RAD * sinf(ph); // positive to the right, towards 3 o'clock on the ring
        float omega = cosf(ph);           // in units of the peak angular velocity
        float dek = theta * (DEK_AMP_RAD / AMP_RAD); // the glow's angle, magnified
        float p = app::ringPos(dek);
        if (dek < 0) {
            p += LEFT_TRIM * (dek / -DEK_AMP_RAD); // left of the bottom is clockwise: higher positions
        }
        app::dekWedge(fmodf(p - GLOW_HALF + 10, 10), fmodf(p + GLOW_HALF, 10)); // streamed, 20/s at most
        if (now - frameMs_ < FRAME_MS) {
            return;
        }
        frameMs_ = now;
        auto &g = ui::gfx();
        int bx = PIVX + (int)lroundf(ARM * sinf(theta)), by = PIVY + (int)lroundf(ARM * cosf(theta));
        if (lastBx_ >= 0) {
            g.drawLine(PIVX, PIVY, lastBx_, lastBy_, ui::C_BG);
            g.fillCircle(lastBx_, lastBy_, BOB, ui::C_BG);
        }
        limits(g); // mend the lines the arm crossed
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
    float simMs_ = 0;
    int lastBx_ = -1, lastBy_ = 0, lastDx_ = -1, lastDy_ = 0;
};

} // namespace

Mode &pendulumMode()
{
    static PendulumMode m;
    return m;
}
