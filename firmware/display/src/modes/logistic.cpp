// Logistic map: x -> r x (1 - x). The knob (or - / +) sets r from 2.50 to 4.00. The dekatron is a
// gauge of x, streamed as it iterates ten times a second; tubes 1-3 show r (3.57) and tubes 4-6
// show x (.834). A touch on the TFT switches between two views:
// * bifurcation: the diagram drawn once, the current r marked, x followed on a strip at the right;
//   one fixed point, then period 2, 4, 8 ... and chaos past r = 3.5699;
// * cobweb: the parabola and the diagonal, with the iteration drawn as the staircase between them
//   (newest steps bright, older ones fading), and x against time beside it.
// SPDX-License-Identifier: MIT
#include <math.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr int R_MIN = 250, R_MAX = 400; // r in hundredths
constexpr uint32_t STEP_MS = 100;
constexpr int PX = 6, PY = ui::AREA_Y + 22, PW = 280, PH = ui::AREA_H - 22 - 4;
constexpr int SX = PX + PW + 8, SW = ui::W - SX - 4; // the x strip
constexpr int WARMUP = 400, PLOT = 120;
constexpr int MAX_PERIOD = 64;

// Cobweb view: a square plot, and x against time to its right.
constexpr int CS = PH;                                    // 166 px
constexpr int TX = PX + CS + 10, TW = ui::W - TX - 4, TH = 96; // time series
constexpr int HIST = 48;
constexpr int TS_DX = 3;                                  // px per iteration in the time series
constexpr uint16_t C_OLD = ui::rgb(110, 55, 15);          // faded cobweb
constexpr int BRIGHT = 6;                                 // newest steps drawn bright
constexpr uint16_t C_CURSOR = ui::rgb(60, 150, 255);      // the current r on the bifurcation diagram

float rOfColumn(int c) { return 2.5f + 1.5f * c / (PW - 1); }
int columnOfR(int rc) { return (int)lroundf((rc - R_MIN) / 150.0f * (PW - 1)); }
int yOf(float x) { return PY + PH - 1 - (int)lroundf(x * (PH - 1)); }

enum View { V_BIFURCATION, V_COBWEB };

class LogisticMode : public Mode {
public:
    const char *title() const override { return "Logistic map"; }
    int speedCount() const override { return SPEED_MULTS; }

    void enter() override { setR(rc_); }

    void leave() override
    {
        if (ready_) { // 41 kB back to the heap, e.g. for the digits modes
            web_.deleteSprite();
            ts_.deleteSprite();
            ready_ = false;
        }
    }

    void draw() override
    {
        if (view_ == V_COBWEB) {
            drawCobwebStatic();
            cobweb();
        } else {
            auto &g = ui::gfx();
            g.drawRect(PX - 1, PY - 1, PW + 2, PH + 2, ui::C_GRID);
            g.drawRect(SX - 1, PY - 1, SW + 2, PH + 2, ui::C_GRID);
            for (int c = 0; c < PW; c++) {
                column(c, c == columnOfR(rc_));
            }
            stripY_ = -1;
        }
        header(true);
    }

    void tick() override
    {
        app::dekGauge(x_ * 10);
        uint32_t now = millis();
        if ((int32_t)(now - nextMs_) < 0) {
            return;
        }
        nextMs_ = now + scaled(STEP_MS);
        x_ = r() * x_ * (1 - x_);
        remember(x_);
        show();
        if (view_ == V_COBWEB) {
            cobweb();
        } else {
            auto &g = ui::gfx();
            int y = yOf(x_);
            if (stripY_ >= 0) {
                g.fillRect(SX, stripY_ - 1, SW, 3, ui::C_BG);
            }
            g.fillRect(SX, y - 1, SW, 3, ui::C_NIXIE);
            stripY_ = y;
            g.drawPixel(PX + columnOfR(rc_), y, ui::C_NIXIE); // the orbit lands on the diagram
        }
        header(false);
    }

    void onEncoder(int d) override
    {
        int old = rc_;
        int v = rc_ + d;
        setR(v < R_MIN ? R_MIN : v > R_MAX ? R_MAX : v);
        if (rc_ == old) {
            return;
        }
        if (view_ == V_BIFURCATION) {
            column(columnOfR(old), false);
            column(columnOfR(rc_), true);
        } else {
            cobweb();
        }
        header(false);
    }

    void onTouch(int16_t x, int16_t y) override
    {
        (void)x;
        if (y >= ui::AREA_Y && y < ui::AREA_Y + ui::AREA_H) {
            view_ = view_ == V_COBWEB ? V_BIFURCATION : V_COBWEB;
            ui::clearArea();
            draw();
        }
    }

private:
    float r() const { return rc_ / 100.0f; }

    void setR(int rc)
    {
        rc_ = rc;
        x_ = 0.5f; // a fresh start shows the approach to the attractor
        histN_ = 0;
        remember(x_);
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

    void remember(float x)
    {
        hist_[histN_ % HIST] = x;
        histN_++;
    }
    // k = 0 the newest; valid for k < min(histN_, HIST).
    float past(int k) const { return hist_[(histN_ - 1 - k) % HIST]; }

    // One r of the diagram. The cursor is a full-height line with the attractor on it in white.
    void column(int c, bool cursor)
    {
        auto &g = ui::gfx();
        g.drawFastVLine(PX + c, PY, PH, cursor ? C_CURSOR : ui::C_BG);
        uint16_t colour = cursor ? ui::C_TEXT : ui::C_DIM;
        float rr = rOfColumn(c), x = 0.5f;
        for (int i = 0; i < WARMUP; i++) {
            x = rr * x * (1 - x);
        }
        for (int i = 0; i < PLOT; i++) {
            x = rr * x * (1 - x);
            g.drawPixel(PX + c, yOf(x), colour);
        }
    }

    // ------------------------------------------------ cobweb

    bool sprites()
    {
        if (!ready_) {
            web_.setColorDepth(8); // 8-bit: 28 kB and 13 kB
            ts_.setColorDepth(8);
            ready_ = web_.createSprite(CS, CS) && ts_.createSprite(TW, TH);
        }
        return ready_;
    }

    void drawCobwebStatic()
    {
        auto &g = ui::gfx();
        g.drawRect(PX - 1, PY - 1, CS + 2, CS + 2, ui::C_GRID);
        g.drawRect(TX - 1, PY - 1, TW + 2, TH + 2, ui::C_GRID);
        ui::text("x over time", TX, PY + TH + 4, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        ui::text("blue: f(x)=rx(1-x)", TX, PY + TH + 18, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        ui::text("grey: y = x", TX, PY + TH + 30, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        ui::text("turn: r", TX, PY + TH + 48, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        ui::text("touch: bifurcation view", TX, PY + TH + 60, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        if (!sprites()) {
            ui::text("no memory for the cobweb", PX + CS / 2, PY + CS / 2, ui::C_BAD, ui::C_BG, &fonts::Font2,
                     middle_center);
        }
    }

    static int cx(float x) { return (int)lroundf(x * (CS - 1)); }
    static int cy(float y) { return CS - 1 - (int)lroundf(y * (CS - 1)); }

    void cobweb()
    {
        if (!sprites()) {
            return;
        }
        float rr = r();
        web_.fillScreen(ui::C_BG);
        for (int i = 1; i < 4; i++) { // quarter grid
            web_.drawFastVLine(i * CS / 4, 0, CS, ui::C_GRID);
            web_.drawFastHLine(0, i * CS / 4, CS, ui::C_GRID);
        }
        web_.drawLine(0, CS - 1, CS - 1, 0, ui::C_DIM); // y = x
        int lx = 0, ly = cy(0);
        for (int i = 1; i < CS; i++) { // the parabola
            float x = i / (float)(CS - 1);
            int px = i, py = cy(rr * x * (1 - x));
            web_.drawLine(lx, ly, px, py, ui::C_ACCENT);
            lx = px, ly = py;
        }
        // The staircase, oldest first so the newest lies on top: from (x, x) up or down to
        // (x, f(x)), then across to (f(x), f(x)).
        int n = histN_ < HIST ? histN_ : HIST;
        for (int k = n - 1; k >= 1; k--) {
            float a = past(k), b = past(k - 1);
            uint16_t c = k <= BRIGHT ? ui::C_NIXIE : C_OLD;
            web_.drawLine(cx(a), cy(a), cx(a), cy(b), c);
            web_.drawLine(cx(a), cy(b), cx(b), cy(b), c);
        }
        web_.fillCircle(cx(x_), cy(x_), 2, ui::C_TEXT);
        web_.pushSprite(&ui::gfx(), PX, PY);

        ts_.fillScreen(ui::C_BG);
        ts_.drawFastHLine(0, TH / 2, TW, ui::C_GRID);
        int m = TW / TS_DX + 1;
        if (m > n) {
            m = n;
        }
        int px = -1, py = 0;
        for (int k = m - 1; k >= 0; k--) { // newest at the right
            int x = TW - 1 - k * TS_DX, y = TH - 1 - (int)lroundf(past(k) * (TH - 1));
            if (px >= 0) {
                ts_.drawLine(px, py, x, y, C_OLD);
            }
            ts_.fillRect(x - 1, y - 1, 3, 3, k < BRIGHT ? ui::C_NIXIE : ui::C_WARN);
            px = x, py = y;
        }
        ts_.pushSprite(&ui::gfx(), TX, PY);
    }

    // ------------------------------------------------ text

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

    void header(bool full)
    {
        char b[64], p[16];
        if (period_) {
            snprintf(p, sizeof(p), "period %d", period_);
        } else {
            snprintf(p, sizeof(p), "chaotic");
        }
        snprintf(b, sizeof(b), "r = %.2f  x = %.3f  %s    ", r(), x_, p);
        ui::text(b, PX, ui::AREA_Y + 10, ui::C_TEXT, ui::C_BG, &fonts::Font2, middle_left);
        if (full && view_ == V_BIFURCATION) {
            ui::text("touch: cobweb", ui::W - 6, ui::AREA_Y + 10, ui::C_DIM, ui::C_BG, &fonts::Font0, middle_right);
        }
    }

    int rc_ = 357;
    float x_ = 0.5f;
    int period_ = 0;
    int stripY_ = -1;
    uint32_t nextMs_ = 0;
    View view_ = V_COBWEB;
    float hist_[HIST] = {};
    int histN_ = 0;
    LGFX_Sprite web_, ts_;
    bool ready_ = false;
};

} // namespace

Mode &logisticMode()
{
    static LogisticMode m;
    return m;
}
