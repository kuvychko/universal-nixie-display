// Simulated annealing on a random landscape: a weak bowl, eight Gaussian wells of similar depth
// and two hills on the unit square, normalised to energy E from 0 to 1 and drawn as a heat map
// with contours (dark low, bright high). A walker proposes a random step, always takes it downhill
// and uphill with probability exp(-dE / T) (Metropolis), while the temperature T falls
// geometrically along the chosen regime. It starts outside the deepest well's basin, so plain
// descent cannot succeed. From 40% of the schedule on, every 5% it goes back to the best point
// seen if it has wandered off to somewhere worse. At the end it polishes where it is (200 small
// downhill-only steps), and the run is judged by where the walker ends.
// The knob (or - / +) chooses the regime, on the same landscape from the same start:
// * quench: T 0.01 to 0.001 in 1 s, dropped straight into the cold: it freezes in a nearby well;
// * good: T 0.3 to 0.001 in 10 s;
// * slow: T 0.3 to 0.001 in 30 s;
// * too hot: T 0.3 to 0.2 in 10 s, never cold enough to settle.
// A model of this mode on the PC (2026-11-29, 30 random landscapes each) found the deepest well
// 3 times with the quench, 29 with good, 30 with slow and 8 with too hot; good without the
// returns to the best point, 22.
// Tubes 1-3 show T (.300 ... .001), tubes 4-6 E (.312). The dekatron is a gauge of T on a log
// scale: full at 0.3, empty at 0.001. A touch starts a new landscape; one also follows 6 s after
// the end.
// SPDX-License-Identifier: MIT
#include <esp_random.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"
#include "rng.h"

namespace {

constexpr int HS = ui::AREA_H - 22 - 4;  // the map, 166 px square
constexpr int PX = 4, PY = ui::AREA_Y + 22;
constexpr int RX = PX + HS + 8, RW = ui::W - RX - 4; // the right panel
constexpr int GH = 40;                               // each trace's height
constexpr int TY = PY + 10, EY = TY + GH + 16;       // the T and E traces
constexpr int TXT = EY + GH + 6;                     // text below them

constexpr int WELLS = 10;
constexpr float TMAX = 0.3f, TMIN = 0.001f; // the gauge and the T trace span these
constexpr float RATE = 0.5f;          // proposals per ms of the mode's clock at x1: 500/s
constexpr float BACK_FROM = 0.4f;     // returns to the best point from this far into the schedule
constexpr int BACK_EVERY = 20;        // ... at every 1/20 of it
constexpr int POLISH = 200;           // downhill-only steps at the end
constexpr float POLISH_STEP = 0.006f;
constexpr float FOUND = 0.01f;        // the end point within this of the global minimum (E 0-1)
constexpr uint32_t FRAME_MS = 40;
constexpr uint32_t HOLD_MS = 6000;    // the result, then the next landscape
constexpr uint32_t JUMP_MS = 500;     // a return to the best point is drawn this long
constexpr int TRAIL = 48;
constexpr int ACC_WIN = 100;          // acceptance over the last this many proposals

struct Regime {
    const char *name;
    float t0, t1; // temperature at the start and the end
    uint32_t ms;  // the schedule's length at x1
};
const Regime REGIMES[] = {
    {"quench", 0.01f, 0.001f, 1000},
    {"good", 0.3f, 0.001f, 10000},
    {"slow", 0.3f, 0.001f, 30000},
    {"too hot", 0.3f, 0.2f, 10000},
};
constexpr int NREG = sizeof(REGIMES) / sizeof(REGIMES[0]);

constexpr uint16_t C_BEST = ui::rgb(60, 220, 120);
constexpr uint16_t C_GLOBAL = ui::rgb(60, 200, 255);
constexpr uint16_t C_JUMP = ui::rgb(90, 150, 255);

// Heat map colour of a level 0-255: dark blue, violet, orange, pale yellow.
uint8_t heat332(int l, bool contour)
{
    static const uint8_t S[5][3] = {{6, 10, 40}, {50, 40, 110}, {160, 70, 70}, {240, 150, 40}, {255, 235, 170}};
    float f = l / 255.0f * 4;
    int i = f >= 4 ? 3 : (int)f;
    float t = f - i;
    float k = contour ? 0.55f : 1.0f;
    int r = (int)((S[i][0] + t * (S[i + 1][0] - S[i][0])) * k);
    int g = (int)((S[i][1] + t * (S[i + 1][1] - S[i][1])) * k);
    int b = (int)((S[i][2] + t * (S[i + 1][2] - S[i][2])) * k);
    return lgfx::color332(r, g, b);
}

enum Phase { COOL, POLISHING, DONE };

class AnnealMode : public Mode {
public:
    const char *title() const override { return "Annealing"; }
    int speedCount() const override { return SPEED_MULTS; }

    void enter() override { newLandscape(); }

    void leave() override
    {
        if (map_) { // 55 kB back to the heap
            free(map_);
            map_ = nullptr;
        }
        if (ready_) {
            plot_.deleteSprite();
            ready_ = false;
        }
    }

    void draw() override
    {
        auto &g = ui::gfx();
        g.drawRect(PX - 1, PY - 1, HS + 2, HS + 2, ui::C_GRID);
        if (!buffers()) {
            ui::text("no memory for the map", PX + HS / 2, PY + HS / 2, ui::C_BAD, ui::C_BG, &fonts::Font2,
                     middle_center);
        }
        header();
        traces();
        panel();
        render();
    }

    void tick() override
    {
        uint32_t now = millis();
        uint32_t dt = now - lastMs_;
        lastMs_ = now;
        if (phase_ != DONE) {
            run(dt * speedX());
        } else if (now - doneMs_ >= HOLD_MS) {
            newLandscape();
            ui::clearArea();
            draw();
            return;
        }
        app::dekGauge(10 * heat());
        if (now - frameMs_ >= FRAME_MS) {
            frameMs_ = now;
            render();
            panel();
            show();
        }
    }

    void onEncoder(int d) override
    {
        int r = reg_ + d;
        r = r < 0 ? 0 : r >= NREG ? NREG - 1 : r;
        if (r == reg_) {
            return;
        }
        reg_ = r;
        restart(); // the same landscape, the same start
        ui::clearArea();
        draw();
    }

    void onTouch(int16_t x, int16_t y) override
    {
        (void)x;
        if (y >= ui::AREA_Y && y < ui::AREA_Y + ui::AREA_H) {
            newLandscape();
            ui::clearArea();
            draw();
        }
    }

private:
    const Regime &regime() const { return REGIMES[reg_]; }

    // ------------------------------------------------ the landscape

    float raw(float x, float y) const
    {
        float dx = x - 0.5f, dy = y - 0.5f;
        float e = 0.2f * (dx * dx + dy * dy);
        for (int i = 0; i < WELLS; i++) {
            float ux = x - wx_[i], uy = y - wy_[i];
            e += wa_[i] * expf(-(ux * ux + uy * uy) * wk_[i]);
        }
        return e;
    }
    float energy(float x, float y) const
    {
        float e = (raw(x, y) - eLo_) / (eHi_ - eLo_);
        return e < 0 ? 0 : e > 1 ? 1 : e;
    }
    // Pixel (column i, row j) of the map: its centre's energy.
    float energyAt(int i, int j) const { return energy((i + 0.5f) / HS, 1 - (j + 0.5f) / HS); }

    void newLandscape()
    {
        seed_ = esp_random();
        Rng r(seed_);
        for (int i = 0; i < WELLS; i++) {
            wx_[i] = r.uniform(0.08f, 0.92f);
            wy_[i] = r.uniform(0.08f, 0.92f);
            wa_[i] = i < 8 ? -r.uniform(0.4f, 0.5f) : r.uniform(0.2f, 0.5f); // eight wells, two hills
            float s = r.uniform(0.035f, 0.09f);
            wk_[i] = 1 / (2 * s * s);
        }
        // The range over the map, and the deepest pixel: the true minimum, to judge the run.
        eLo_ = 1e30f, eHi_ = -1e30f;
        for (int j = 0; j < HS; j++) {
            for (int i = 0; i < HS; i++) {
                float e = raw((i + 0.5f) / HS, 1 - (j + 0.5f) / HS);
                if (e < eLo_) {
                    eLo_ = e, gi_ = i, gj_ = j;
                }
                eHi_ = fmaxf(eHi_, e);
            }
        }
        mapMade_ = false;
        restart();
    }

    // Whether steepest descent over the map's pixels from (x, y) ends at the deepest pixel.
    bool inDeepestBasin(float x, float y) const
    {
        int i = (int)(x * HS), j = (int)((1 - y) * HS);
        i = i < 0 ? 0 : i >= HS ? HS - 1 : i;
        j = j < 0 ? 0 : j >= HS ? HS - 1 : j;
        float e = energyAt(i, j);
        for (int guard = 0; guard < 4 * HS; guard++) {
            int bi = i, bj = j;
            float be = e;
            for (int a = j - 1; a <= j + 1; a++) {
                for (int b = i - 1; b <= i + 1; b++) {
                    if (a >= 0 && a < HS && b >= 0 && b < HS && (a != j || b != i)) {
                        float ne = energyAt(b, a);
                        if (ne < be) {
                            be = ne, bi = b, bj = a;
                        }
                    }
                }
            }
            if (bi == i && bj == j) {
                break;
            }
            i = bi, j = bj, e = be;
        }
        return abs(i - gi_) <= 1 && abs(j - gj_) <= 1;
    }

    // The heat map, once per landscape: levels first, then colours with a darker line wherever
    // the level crosses one of ten bands (only right and down neighbours, not yet recoloured).
    void makeMap()
    {
        if (mapMade_ || !buffers()) {
            return;
        }
        for (int j = 0; j < HS; j++) {
            for (int i = 0; i < HS; i++) {
                map_[j * HS + i] = (uint8_t)lroundf(energyAt(i, j) * 255);
            }
        }
        for (int j = 0; j < HS; j++) {
            for (int i = 0; i < HS; i++) {
                int l = map_[j * HS + i], band = l * 10 / 256;
                bool c = (i + 1 < HS && map_[j * HS + i + 1] * 10 / 256 != band) ||
                         (j + 1 < HS && map_[(j + 1) * HS + i] * 10 / 256 != band);
                map_[j * HS + i] = heat332(l, c);
            }
        }
        mapMade_ = true;
    }

    // ------------------------------------------------ the anneal

    void restart()
    {
        walk_.seed(seed_ ^ 0x5bd1e995u);
        for (int tries = 0; tries < 64; tries++) { // a start outside the deepest well's basin
            x_ = walk_.uniform(0.05f, 0.95f), y_ = walk_.uniform(0.05f, 0.95f);
            if (!inDeepestBasin(x_, y_)) {
                break;
            }
        }
        e_ = energy(x_, y_);
        bx_ = x_, by_ = y_, be_ = e_;
        t_ = 0;
        owed_ = 0;
        phase_ = COOL;
        polished_ = 0;
        nextBack_ = BACK_FROM * regime().ms;
        backs_ = 0;
        jumpMs_ = 0;
        trailN_ = 0;
        remember();
        memset(accBits_, 0, sizeof(accBits_));
        accN_ = accSum_ = 0;
        uphill_ = 0;
        rejX_ = -1;
        memset(eLoCol_, 0xFF, sizeof(eLoCol_));
        memset(eHiCol_, 0, sizeof(eHiCol_));
        lastMs_ = frameMs_ = millis();
        show();
    }

    float progress() const { return fminf(t_ / regime().ms, 1); }
    float temperature() const { return regime().t0 * powf(regime().t1 / regime().t0, progress()); }
    float heat() const // 1 at TMAX, 0 at TMIN
    {
        float h = logf(temperature() / TMIN) / logf(TMAX / TMIN);
        return h < 0 ? 0 : h > 1 ? 1 : h;
    }

    void run(float dms)
    {
        owed_ += dms * RATE;
        while (owed_ >= 1 && phase_ != DONE) {
            owed_ -= 1;
            if (phase_ == COOL) {
                t_ += 1 / RATE;
                propose();
                if (t_ >= nextBack_ && t_ < regime().ms) {
                    nextBack_ += regime().ms / (float)BACK_EVERY;
                    if (e_ > be_) { // wandered off to somewhere worse: back to the best point
                        jumpX_ = x_, jumpY_ = y_, jumpMs_ = millis();
                        x_ = bx_, y_ = by_, e_ = be_;
                        backs_++;
                        remember();
                    }
                }
                if (t_ >= regime().ms) {
                    phase_ = POLISHING;
                }
            } else {
                polish();
                if (++polished_ >= POLISH) {
                    phase_ = DONE;
                    doneMs_ = millis();
                }
            }
        }
    }

    void propose()
    {
        float T = temperature();
        float s = 0.015f + 0.12f * sqrtf(T); // longer steps while hot
        float nx = x_ + s * walk_.normal(), ny = y_ + s * walk_.normal();
        nx = nx < 0 ? -nx : nx > 1 ? 2 - nx : nx; // reflect at the edges
        ny = ny < 0 ? -ny : ny > 1 ? 2 - ny : ny;
        float ne = energy(nx, ny), de = ne - e_;
        bool take = de <= 0 || walk_.uniform() < expf(-de / T);
        if (take) {
            if (de > 0) {
                uphill_++;
            }
            x_ = nx, y_ = ny, e_ = ne;
            if (e_ < be_) {
                bx_ = x_, by_ = y_, be_ = e_;
            }
            remember();
        } else {
            rejX_ = nx, rejY_ = ny;
        }
        // acceptance over the last ACC_WIN proposals: a ring of bits
        int slot = accN_ % ACC_WIN;
        bool was = accBits_[slot / 32] >> (slot % 32) & 1;
        if (accN_ >= ACC_WIN) {
            accSum_ -= was;
        }
        accBits_[slot / 32] = (accBits_[slot / 32] & ~(1u << (slot % 32))) | (uint32_t)take << (slot % 32);
        accSum_ += take;
        accN_++;
        // the E trace: the range of E in each column of time
        int col = (int)(progress() * (RW - 1));
        uint8_t q = (uint8_t)lroundf(e_ * 255);
        eLoCol_[col] = q < eLoCol_[col] ? q : eLoCol_[col];
        eHiCol_[col] = q > eHiCol_[col] ? q : eHiCol_[col];
    }

    // One downhill-only step from where the walker is.
    void polish()
    {
        float nx = x_ + POLISH_STEP * walk_.normal(), ny = y_ + POLISH_STEP * walk_.normal();
        nx = nx < 0 ? 0 : nx > 1 ? 1 : nx;
        ny = ny < 0 ? 0 : ny > 1 ? 1 : ny;
        float ne = energy(nx, ny);
        if (ne < e_) {
            x_ = nx, y_ = ny, e_ = ne;
            if (e_ < be_) {
                bx_ = x_, by_ = y_, be_ = e_;
            }
            remember();
        }
    }

    void remember()
    {
        trailX_[trailN_ % TRAIL] = x_;
        trailY_[trailN_ % TRAIL] = y_;
        trailN_++;
    }

    bool found() const { return e_ <= FOUND; }

    // ------------------------------------------------ drawing

    bool buffers()
    {
        if (!map_) {
            map_ = (uint8_t *)malloc(HS * HS);
        }
        if (!ready_) {
            plot_.setColorDepth(8);
            ready_ = plot_.createSprite(HS, HS);
        }
        return map_ && ready_;
    }

    static int sx(float x) { return (int)lroundf(x * (HS - 1)); }
    static int sy(float y) { return HS - 1 - (int)lroundf(y * (HS - 1)); }

    void render()
    {
        makeMap();
        if (!mapMade_) {
            return;
        }
        plot_.pushImage(0, 0, HS, HS, (const lgfx::rgb332_t *)map_);
        int n = trailN_ < TRAIL ? trailN_ : TRAIL;
        for (int k = n - 1; k >= 1; k--) { // oldest first
            int i = (trailN_ - 1 - k) % TRAIL;
            uint8_t v = (uint8_t)(200 - 150 * k / TRAIL);
            plot_.drawPixel(sx(trailX_[i]), sy(trailY_[i]), ui::rgb(v, v, v));
            plot_.drawPixel(sx(trailX_[i]) + 1, sy(trailY_[i]), ui::rgb(v, v, v));
        }
        if (rejX_ >= 0 && phase_ == COOL) {
            plot_.fillRect(sx(rejX_) - 1, sy(rejY_) - 1, 3, 3, ui::C_BAD);
            rejX_ = -1;
        }
        if (jumpMs_ && millis() - jumpMs_ < JUMP_MS) { // just went back to the best point
            plot_.drawLine(sx(jumpX_), sy(jumpY_), sx(x_), sy(y_), C_JUMP);
            plot_.drawCircle(sx(jumpX_), sy(jumpY_), 3, C_JUMP);
        }
        int bx = sx(bx_), by = sy(by_);
        plot_.drawFastHLine(bx - 4, by, 9, C_BEST);
        plot_.drawFastVLine(bx, by - 4, 9, C_BEST);
        if (phase_ == DONE) {
            plot_.drawCircle(gi_, gj_, 6, C_GLOBAL);
            plot_.drawCircle(gi_, gj_, 7, C_GLOBAL);
        }
        plot_.fillCircle(sx(x_), sy(y_), 3, ui::C_TEXT);
        plot_.drawCircle(sx(x_), sy(y_), 4, ui::C_BG);
        plot_.pushSprite(&ui::gfx(), PX, PY);
        traceTo();
    }

    // The traces, against the fraction of the schedule: T on a log scale from 0.3 (top) to 0.001
    // (bottom), and the spread of E in each column. traces() draws the frames, the whole
    // schedule dim, and what is there; traceTo() adds new columns.
    static int yOfT(float T) { return TY + (int)lroundf((1 - logf(T / TMIN) / logf(TMAX / TMIN)) * (GH - 1)); }

    void traces()
    {
        auto &g = ui::gfx();
        ui::text("T (log)", RX, TY - 10, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        ui::text("E", RX, EY - 10, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        g.drawRect(RX - 1, TY - 1, RW + 2, GH + 2, ui::C_GRID);
        g.drawRect(RX - 1, EY - 1, RW + 2, GH + 2, ui::C_GRID);
        g.drawLine(RX, yOfT(regime().t0), RX + RW - 1, yOfT(regime().t1), ui::C_GRID);
        drawn_ = 0;
        traceTo();
    }

    void traceTo()
    {
        auto &g = ui::gfx();
        int upto = (int)(progress() * (RW - 1));
        for (int c = drawn_; c <= upto && c < RW; c++) {
            float T = regime().t0 * powf(regime().t1 / regime().t0, (float)c / (RW - 1));
            g.drawPixel(RX + c, yOfT(T), ui::C_NIXIE);
            if (eHiCol_[c] >= eLoCol_[c] && !(eLoCol_[c] == 0xFF && eHiCol_[c] == 0)) {
                int y0 = EY + GH - 1 - eHiCol_[c] * (GH - 1) / 255;
                int y1 = EY + GH - 1 - eLoCol_[c] * (GH - 1) / 255;
                g.drawFastVLine(RX + c, y0, y1 - y0 + 1, ui::C_WARN);
            }
        }
        // the column in progress is drawn again next time, as it fills
        drawn_ = upto;
    }

    // ------------------------------------------------ text

    void header()
    {
        char b[64];
        snprintf(b, sizeof(b), "%s: T %g to %g, %g s   ", regime().name, regime().t0, regime().t1,
                 regime().ms / 1000.0);
        ui::text(b, PX, ui::AREA_Y + 10, ui::C_TEXT, ui::C_BG, &fonts::Font2, middle_left);
        ui::text("touch: new map", ui::W - 4, ui::AREA_Y + 10, ui::C_DIM, ui::C_BG, &fonts::Font0, middle_right);
    }

    void line(int y, const char *s, uint16_t colour)
    {
        char b[28];
        snprintf(b, sizeof(b), "%-22.22s", s); // the panel holds 22 characters
        ui::text(b, RX, y, colour, ui::C_BG, &fonts::Font0, top_left);
    }

    void panel()
    {
        char b[40];
        snprintf(b, sizeof(b), "T = %.3f  E = %.3f", temperature(), e_);
        line(TXT, b, ui::C_TEXT);
        int acc = accN_ ? accSum_ * 100 / (accN_ < ACC_WIN ? accN_ : ACC_WIN) : 0;
        snprintf(b, sizeof(b), "accepted %d%%  up %lu", acc, (unsigned long)uphill_);
        line(TXT + 11, b, ui::C_DIM);
        snprintf(b, sizeof(b), "best %.3f  back x%d", be_, backs_);
        line(TXT + 22, b, C_BEST);
        if (phase_ == POLISHING) {
            line(TXT + 33, "polishing (downhill)", ui::C_DIM);
        } else if (phase_ == DONE) {
            const char *v = found()                 ? "found the global min"
                            : regime().t1 > 0.05f   ? "too hot: never settled"
                                                    : "frozen in a local min";
            line(TXT + 33, v, found() ? C_GLOBAL : ui::C_WARN);
        } else {
            line(TXT + 33, "", ui::C_DIM);
        }
    }

    void show()
    {
        nixc::Frame f = nixc::blankFrame();
        int t = (int)lroundf(temperature() * 1000); // .ddd
        t = t < 1 ? 1 : t > 999 ? 999 : t;
        f.digit[0] = t / 100, f.digit[1] = t / 10 % 10, f.digit[2] = t % 10;
        int e = (int)lroundf(e_ * 1000);
        e = e > 999 ? 999 : e;
        f.digit[3] = e / 100, f.digit[4] = e / 10 % 10, f.digit[5] = e % 10;
        f.points = nix::pointLeft(1) | nix::pointLeft(4);
        app::show(f);
    }

    // the landscape
    uint32_t seed_ = 1;
    float wx_[WELLS], wy_[WELLS], wa_[WELLS], wk_[WELLS];
    float eLo_ = 0, eHi_ = 1;
    int gi_ = HS / 2, gj_ = HS / 2; // the deepest pixel
    uint8_t *map_ = nullptr;        // RGB332, HS x HS
    bool mapMade_ = false;
    // the anneal
    int reg_ = 1; // good
    Rng walk_;
    float x_ = 0.5f, y_ = 0.5f, e_ = 1, bx_ = 0.5f, by_ = 0.5f, be_ = 1;
    float t_ = 0, owed_ = 0, nextBack_ = 0;
    Phase phase_ = COOL;
    int polished_ = 0, backs_ = 0;
    uint32_t doneMs_ = 0, jumpMs_ = 0;
    float jumpX_ = 0, jumpY_ = 0;
    float trailX_[TRAIL], trailY_[TRAIL];
    int trailN_ = 0;
    float rejX_ = -1, rejY_ = 0;
    uint32_t accBits_[4] = {};
    int accN_ = 0, accSum_ = 0;
    uint32_t uphill_ = 0;
    uint8_t eLoCol_[RW], eHiCol_[RW];
    int drawn_ = 0;
    uint32_t lastMs_ = 0, frameMs_ = 0;
    LGFX_Sprite plot_;
    bool ready_ = false;
};

} // namespace

Mode &annealMode()
{
    static AnnealMode m;
    return m;
}
