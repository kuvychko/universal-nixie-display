// Double pendulum: two equal arms (1 m, 1 kg each, no friction), integrated with fourth-order
// Runge-Kutta in 2 ms steps. The knob sets the angle both arms start from, at rest; a touch on the
// picture starts it again. The dekatron shows where the lower arm points: a narrow wedge at that
// angle around the ring, streamed. Tubes 1-3 and 4-6 show the two arm angles in degrees (0-359).
//
// Chaos: a ghost pendulum (blue) starts 1e-5 rad (0.0006 degrees) away on the lower arm. At large
// angles it follows the real one for a while, then goes its own way; the TFT reports when the two
// lower bobs are more than an arm length apart. The energy drift shows the integrator holds up.
// (1e-5 rad, not smaller: the ESP32 integrates in single precision, about 1e-7 rad of roundoff.)
// SPDX-License-Identifier: MIT
#include <math.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr float G = 9.80665f;
constexpr float DT = 0.002f;
constexpr int MAX_STEPS_PER_PASS = 50;     // 100 ms of simulated time at most, then it runs slow
constexpr float GHOST_OFFSET = 1e-5f;
constexpr uint32_t FRAME_MS = 33;
constexpr float WEDGE_HALF = 0.4f;         // cathodes
constexpr int A_MIN = 30, A_MAX = 179, A_STEP = 1;

constexpr int PIVX = 96, PIVY = ui::AREA_Y + 96, ARM = 44; // both arms: 88 px, inside 96
constexpr int TRAIL = 240;
constexpr int PANEL_X = 200;

struct State {
    float t1, t2, w1, w2; // absolute angles from straight down (rad), angular velocities (rad/s)
};

// d/dt of the state, m1 = m2 = 1, l1 = l2 = 1 (the standard Lagrangian result).
State deriv(const State &s)
{
    float d = s.t1 - s.t2;
    float sd = sinf(d), cd = cosf(d);
    float den = 3 - cosf(2 * d);
    State r;
    r.t1 = s.w1;
    r.t2 = s.w2;
    r.w1 = (-3 * G * sinf(s.t1) - G * sinf(s.t1 - 2 * s.t2) - 2 * sd * (s.w2 * s.w2 + s.w1 * s.w1 * cd)) / den;
    r.w2 = 2 * sd * (2 * s.w1 * s.w1 + 2 * G * cosf(s.t1) + s.w2 * s.w2 * cd) / den;
    return r;
}

State add(const State &a, const State &b, float k) { return {a.t1 + k * b.t1, a.t2 + k * b.t2, a.w1 + k * b.w1, a.w2 + k * b.w2}; }

void rk4(State &s)
{
    State k1 = deriv(s);
    State k2 = deriv(add(s, k1, DT / 2));
    State k3 = deriv(add(s, k2, DT / 2));
    State k4 = deriv(add(s, k3, DT));
    s.t1 += DT / 6 * (k1.t1 + 2 * k2.t1 + 2 * k3.t1 + k4.t1);
    s.t2 += DT / 6 * (k1.t2 + 2 * k2.t2 + 2 * k3.t2 + k4.t2);
    s.w1 += DT / 6 * (k1.w1 + 2 * k2.w1 + 2 * k3.w1 + k4.w1);
    s.w2 += DT / 6 * (k1.w2 + 2 * k2.w2 + 2 * k3.w2 + k4.w2);
}

float kinetic(const State &s) { return 0.5f * (2 * s.w1 * s.w1 + s.w2 * s.w2 + 2 * s.w1 * s.w2 * cosf(s.t1 - s.t2)); }
// Potential energy above the rest position (both arms hanging straight down), so it is never negative.
float potential(const State &s) { return G * (3 - 2 * cosf(s.t1) - cosf(s.t2)); }
float energy(const State &s) { return kinetic(s) + potential(s); }

int wrapDegrees(float rad)
{
    int d = (int)lroundf(rad * 180 / (float)M_PI) % 360;
    return d < 0 ? d + 360 : d;
}

struct Arms {
    int x1, y1, x2, y2;
};

Arms armsOf(const State &s)
{
    // Positive angle to the right, as on the ring (app::ringPos).
    Arms a;
    a.x1 = PIVX + (int)lroundf(ARM * sinf(s.t1));
    a.y1 = PIVY + (int)lroundf(ARM * cosf(s.t1));
    a.x2 = a.x1 + (int)lroundf(ARM * sinf(s.t2));
    a.y2 = a.y1 + (int)lroundf(ARM * cosf(s.t2));
    return a;
}

class DoublePendulumMode : public Mode {
public:
    const char *title() const override { return "Double pendulum"; }
    int speedCount() const override { return SPEED_MULTS; }

    void enter() override
    {
        float a = angle_ * (float)M_PI / 180;
        s_ = {a, a, 0, 0};
        ghost_ = {a, a + GHOST_OFFSET, 0, 0};
        e0_ = energy(s_);
        simT_ = 0;
        divergedAt_ = -1;
        lastMs_ = millis();
        owedMs_ = 0;
        trailN_ = 0;
        trailHead_ = 0;
        drawn_ = false;
    }

    void draw() override
    {
        trailN_ = 0; // the trail starts again on a clean screen
        trailHead_ = 0;
        drawn_ = false;
        ui::text("turn: start angle", PANEL_X, ui::AREA_Y + ui::AREA_H - 26, ui::C_DIM, ui::C_BG, &fonts::Font0,
                 top_left);
        ui::text("touch: restart", PANEL_X, ui::AREA_Y + ui::AREA_H - 14, ui::C_DIM, ui::C_BG, &fonts::Font0,
                 top_left);
        panel(true);
    }

    void tick() override
    {
        uint32_t now = millis();
        // Simulated time owed, at the speed: whole steps of DT are run, the rest carried.
        owedMs_ += (now - lastMs_) * speedX();
        lastMs_ = now;
        int steps = (int)(owedMs_ / (DT * 1000));
        if (steps > 0) {
            owedMs_ -= steps * DT * 1000;
            int cap = (int)(MAX_STEPS_PER_PASS * speedX());
            if (steps > cap) {
                steps = cap;
                owedMs_ = 0;
            }
            for (int i = 0; i < steps; i++) {
                rk4(s_);
                rk4(ghost_);
            }
            simT_ += steps * DT;
            if (divergedAt_ < 0) {
                Arms a = armsOf(s_), b = armsOf(ghost_);
                float dx = (a.x2 - b.x2) / (float)ARM, dy = (a.y2 - b.y2) / (float)ARM;
                if (dx * dx + dy * dy > 1) {
                    divergedAt_ = simT_;
                    panel(true);
                }
            }
        }
        float p = app::ringPos(s_.t2);
        app::dekWedge(fmodf(p - WEDGE_HALF + 10, 10), fmodf(p + WEDGE_HALF, 10));
        if (now - frameMs_ < FRAME_MS) {
            return;
        }
        frameMs_ = now;
        frame();
        show();
        panel(false);
    }

    void onEncoder(int d) override
    {
        int a = angle_ + d * A_STEP;
        angle_ = a < A_MIN ? A_MIN : a > A_MAX ? A_MAX : a;
        restart();
    }

    void onTouch(int16_t x, int16_t y) override
    {
        if (x < PANEL_X && y >= ui::AREA_Y && y < ui::AREA_Y + ui::AREA_H) {
            restart();
        }
    }

private:
    void restart()
    {
        enter();
        ui::clearArea();
        draw();
    }

    void frame()
    {
        auto &g = ui::gfx();
        Arms a = armsOf(s_), b = armsOf(ghost_);
        if (drawn_) {
            drawArms(g, lastG_, ui::C_BG, ui::C_BG);
            drawArms(g, last_, ui::C_BG, ui::C_BG);
        }
        // Trail of the lower bob: the oldest point is wiped as a new one is added.
        if (trailN_ == TRAIL) {
            g.drawPixel(trail_[trailHead_].x, trail_[trailHead_].y, ui::C_BG);
        } else {
            trailN_++;
        }
        trail_[trailHead_] = {(int16_t)a.x2, (int16_t)a.y2};
        trailHead_ = (trailHead_ + 1) % TRAIL;
        for (int i = 0; i < trailN_; i++) { // repaint: the arms just wiped some of it
            const Pt &q = trail_[(trailHead_ + TRAIL - 1 - i) % TRAIL];
            if (i < 8 || i % 4 == 0) {
                g.drawPixel(q.x, q.y, i < TRAIL / 3 ? ui::C_NIXIE : ui::C_WARN);
            }
        }
        drawArms(g, b, ui::C_ACCENT, ui::C_ACCENT);
        drawArms(g, a, ui::C_TEXT, ui::C_NIXIE);
        g.fillCircle(PIVX, PIVY, 2, ui::C_DIM);
        last_ = a;
        lastG_ = b;
        drawn_ = true;
    }

    static void drawArms(lgfx::LovyanGFX &g, const Arms &a, uint16_t arm, uint16_t bob)
    {
        g.drawLine(PIVX, PIVY, a.x1, a.y1, arm);
        g.drawLine(a.x1, a.y1, a.x2, a.y2, arm);
        g.fillCircle(a.x1, a.y1, 3, bob);
        g.fillCircle(a.x2, a.y2, 4, bob);
    }

    void show()
    {
        nixc::Frame f = nixc::blankFrame();
        int d1 = wrapDegrees(s_.t1), d2 = wrapDegrees(s_.t2);
        f.digit[0] = d1 / 100, f.digit[1] = d1 / 10 % 10, f.digit[2] = d1 % 10;
        f.digit[3] = d2 / 100, f.digit[4] = d2 / 10 % 10, f.digit[5] = d2 % 10;
        app::show(f);
    }

    void panel(bool full)
    {
        char b[40];
        const int x = PANEL_X;
        if (full) {
            ui::gfx().fillRect(x, ui::AREA_Y, ui::W - x, ui::AREA_H - 16, ui::C_BG);
            snprintf(b, sizeof(b), "start %d deg  ", angle_);
            ui::text(b, x, ui::AREA_Y + 4, ui::C_DIM, ui::C_BG, &fonts::Font2, top_left);
            ui::text("ghost +0.0006 deg", x, ui::AREA_Y + 100, ui::C_ACCENT, ui::C_BG, &fonts::Font2, top_left);
            ui::text("kinetic", x, ui::AREA_Y + 138, ui::C_NIXIE, ui::C_BG, &fonts::Font0, top_left);
            ui::text("potential", ui::W - 6, ui::AREA_Y + 138, ui::C_ACCENT, ui::C_BG, &fonts::Font0, top_right);
        }
        snprintf(b, sizeof(b), "t %.1f s    ", simT_);
        ui::text(b, x, ui::AREA_Y + 26, ui::C_TEXT, ui::C_BG, &fonts::Font4, top_left);
        snprintf(b, sizeof(b), "arms %3d %3d   ", wrapDegrees(s_.t1), wrapDegrees(s_.t2));
        ui::text(b, x, ui::AREA_Y + 56, ui::C_NIXIE, ui::C_BG, &fonts::Font2, top_left);
        // Total energy is conserved: its relative change is the integrator's error, not physics.
        float drift = (energy(s_) - e0_) / (e0_ > 1 ? e0_ : 1);
        snprintf(b, sizeof(b), "E drift %+.1e   ", drift);
        ui::text(b, x, ui::AREA_Y + 76, ui::C_DIM, ui::C_BG, &fonts::Font2, top_left);
        energyBar();
        if (divergedAt_ >= 0) {
            snprintf(b, sizeof(b), "diverged: %.1f s", divergedAt_);
            ui::text(b, x, ui::AREA_Y + 120, ui::C_WARN, ui::C_BG, &fonts::Font2, top_left);
        } else {
            ui::text("still together", x, ui::AREA_Y + 120, ui::C_DIM, ui::C_BG, &fonts::Font2, top_left);
        }
    }

    // Kinetic (orange) and potential (blue) energy as shares of the total, which stays the bar's width.
    void energyBar()
    {
        constexpr int BX = PANEL_X, BY = ui::AREA_Y + 148, BW = ui::W - PANEL_X - 6, BH = 9;
        float k = kinetic(s_), v = potential(s_);
        float f = k + v > 0 ? k / (k + v) : 0;
        int kw = (int)lroundf(f * BW);
        auto &g = ui::gfx();
        g.fillRect(BX, BY, kw, BH, ui::C_NIXIE);
        g.fillRect(BX + kw, BY, BW - kw, BH, ui::C_ACCENT);
    }

    struct Pt {
        int16_t x, y;
    };

    int angle_ = 120;
    State s_ = {}, ghost_ = {};
    float e0_ = 0, simT_ = 0, divergedAt_ = -1;
    uint32_t lastMs_ = 0, frameMs_ = 0;
    float owedMs_ = 0;
    Pt trail_[TRAIL];
    int trailN_ = 0, trailHead_ = 0;
    Arms last_ = {}, lastG_ = {};
    bool drawn_ = false;
};

} // namespace

Mode &doublePendulumMode()
{
    static DoublePendulumMode m;
    return m;
}
