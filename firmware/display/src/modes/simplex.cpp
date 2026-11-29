// The simplex method: maximise c.x subject to A x <= b, x >= 0, with b >= 0 so the walk starts at
// the origin. The knob (or - / +) steps through six problems, each chosen to show one thing: a
// plain walk, a long walk up a chain of edges, a degenerate pivot (the basis changes but the point does
// not), the Klee-Minty cube (Dantzig's rule visits all 8 corners), a 3-variable polytope, and an
// unbounded problem (no row limits the entering variable). The walk is solved once per problem
// (dense tableau, Dantzig's most-negative reduced cost, Bland's lowest index on ties) and then
// replayed: each pivot slides the point along an edge of the feasible region to the next corner.
// * 2 variables: the feasible polygon, the objective's direction c and its level line through the
//   point, the path walked.
// * 3 variables: a parallel projection with height = the objective, each axis scaled to its range
//   (so the Klee-Minty cube reads as a cube); before each pivot the view turns about the vertical
//   so the edge about to be walked lies across the picture.
// Tubes 1-2 show the pivot, tubes 3-6 the objective z (07 0125). The dekatron is a gauge of z
// against the optimum, with a spin when the optimum is reached and a long one when unbounded.
// A touch pauses; touches while paused step one pivot, a touch on the header resumes.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <string.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr int MAXN = 3, MAXM = 10, MAXC = MAXM + MAXN; // variables, rows, rows + x >= 0
constexpr int MAXV = 24, MAXE = 48, MAXSTEP = 24;

struct Lp {
    const char *name;
    int n, m;
    float c[MAXN];
    float a[MAXM][MAXN];
    float b[MAXM];
};

// Checked offline against scipy's linprog and vertex enumeration (2026-11-29): pivots 2, 5, 4
// (the third degenerate), 7, 3, then unbounded after 2.
const Lp LPS[] = {
    {"plain", 2, 6, {3, 2}, {{1, 0}, {0, 1}, {1, 1}, {2, 1}, {-1, 1}, {1, 3}}, {8, 7, 11, 19, 5, 25}},
    // A chain of uneven edges from (10, 0), their normals turning 0, 9, 24, 33, 47, 63 and 80
    // degrees: the walk climbs five corners of it.
    {"long walk", 2, 7, {5, 4},
     {{1, 0}, {.988f, .156f}, {.914f, .407f}, {.839f, .545f}, {.682f, .731f}, {.454f, .891f}, {.174f, .985f}},
     {10, 10.192f, 10.783f, 11.033f, 11.697f, 12.279f, 12.732f}},
    // Three lines through (8, 3), the second only touching the region there: the walk reaches the
    // corner, pivots once without moving (the basis changes, the point does not), and goes on.
    {"degenerate", 2, 5, {4, 3}, {{1, 0}, {5, 1}, {3, 1}, {1, 1}, {0, 1}}, {8, 43, 27, 13, 9}},
    {"Klee-Minty cube", 3, 3, {4, 2, 1}, {{1, 0, 0}, {4, 1, 0}, {8, 4, 1}}, {5, 25, 125}},
    {"polytope", 3, 7, {2, 3, 4},
     {{1, 1, 1}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 2, 3}, {3, 1, 2}, {0, 1, 2}},
     {10, 6, 6, 5, 22, 24, 12}},
    {"unbounded", 2, 3, {2, 1}, {{1, -2}, {1, -1}, {-1, 1}}, {4, 6, 5}},
};
constexpr int NLP = sizeof(LPS) / sizeof(LPS[0]);

constexpr int PX = 4, PY = ui::AREA_Y + 22, PW = 200, PH = ui::AREA_H - 22 - 4; // the plot (sprite)
constexpr int RX = PX + PW + 8;                                                // the text panel
constexpr int M = 10;                                                          // plot margin
constexpr float TOL = 1e-5f;

// Animation, in ms at x1.
constexpr uint32_t T_START = 800, T_TURN = 700, T_MOVE = 1100, T_REST = 500, T_RAY = 1800;
constexpr uint32_t FRAME_MS = 50;

constexpr uint16_t C_REGION = ui::rgb(36, 36, 85); // RGB332 in the sprite: navy
constexpr uint16_t C_EDGE = ui::rgb(110, 130, 160);
constexpr uint16_t C_BACK = ui::rgb(55, 62, 78);
constexpr uint16_t C_LEVEL = ui::rgb(120, 70, 20);
constexpr uint16_t C_LINE = ui::rgb(60, 60, 110); // each constraint's whole line

enum Status { S_OPTIMAL, S_UNBOUNDED };
enum Phase { PH_START, PH_TURN, PH_MOVE, PH_REST, PH_RAY, PH_HOLD };

struct Step {
    float x[MAXN];
    float z;
    int8_t enter, leave; // variable indices: 0..n-1 the x's, n.. the slacks; -1 at the start
};

struct V3 {
    float v[3];
};
float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
void cross(const float *a, const float *b, float *o)
{
    o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0];
}
bool normalise(float *a)
{
    float l = sqrtf(dot(a, a));
    if (l < 1e-6f) {
        return false;
    }
    a[0] /= l, a[1] /= l, a[2] /= l;
    return true;
}

// Solves the n x n system A x = r by elimination with partial pivoting; false if singular.
bool solveN(int n, float A[MAXN][MAXN + 1], float *x)
{
    for (int c = 0; c < n; c++) {
        int p = c;
        for (int r = c + 1; r < n; r++) {
            if (fabsf(A[r][c]) > fabsf(A[p][c])) {
                p = r;
            }
        }
        if (fabsf(A[p][c]) < 1e-6f) {
            return false;
        }
        for (int k = 0; k <= n; k++) {
            float t = A[c][k];
            A[c][k] = A[p][k], A[p][k] = t;
        }
        for (int r = 0; r < n; r++) {
            if (r != c) {
                float f = A[r][c] / A[c][c];
                for (int k = c; k <= n; k++) {
                    A[r][k] -= f * A[c][k];
                }
            }
        }
    }
    for (int i = 0; i < n; i++) {
        x[i] = A[i][n] / A[i][i];
    }
    return true;
}

class SimplexMode : public Mode {
public:
    const char *title() const override { return "Simplex method"; }
    int speedCount() const override { return SPEED_MULTS; }

    void enter() override { load(); }

    void leave() override
    {
        if (ready_) { // 33 kB back to the heap
            plot_.deleteSprite();
            ready_ = false;
        }
    }

    void draw() override
    {
        auto &g = ui::gfx();
        g.drawRect(PX - 1, PY - 1, PW + 2, PH + 2, ui::C_GRID);
        if (!sprite()) {
            ui::text("no memory for the plot", PX + PW / 2, PY + PH / 2, ui::C_BAD, ui::C_BG, &fonts::Font2,
                     middle_center);
        }
        ui::text("turn: next problem", RX, PY + PH - 20, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        ui::text("touch: pause, step", RX, PY + PH - 8, ui::C_DIM, ui::C_BG, &fonts::Font0, top_left);
        header();
        panel();
        render();
    }

    void tick() override
    {
        uint32_t now = millis();
        uint32_t dt = now - lastMs_;
        lastMs_ = now;
        if (!paused_) {
            advance(dt * speedX());
        }
        gauge();
        if (now - frameMs_ >= FRAME_MS) {
            frameMs_ = now;
            render();
            show();
        }
    }

    void onEncoder(int d) override
    {
        lp_ = ((lp_ + d) % NLP + NLP) % NLP;
        load();
        ui::gfx().fillRect(RX, PY, ui::W - RX, PH - 24, ui::C_BG);
        header();
        panel();
        render();
    }

    void onTouch(int16_t x, int16_t y) override
    {
        (void)x;
        if (y < ui::AREA_Y || y >= ui::AREA_Y + ui::AREA_H) {
            return;
        }
        if (!paused_) {
            paused_ = true;
        } else if (y < PY) {
            paused_ = false;
        } else {
            stepNow();
        }
        header();
        panel();
        render();
    }

private:
    const Lp &lp() const { return LPS[lp_]; }
    int n() const { return lp().n; }

    // ------------------------------------------------ solving

    void load()
    {
        solve();
        geometry();
        phase_ = PH_START;
        phaseT_ = 0;
        k_ = 0;
        spun_ = false;
        lastMs_ = frameMs_ = millis();
        if (n() == 3) {
            memcpy(h_, hStep_[nSteps_ > 1 ? 1 : 0], sizeof(h_));
        }
        place();
        show();
    }

    void solve()
    {
        const Lp &p = lp();
        int n = p.n, m = p.m, w = n + m + 1; // columns: x, slacks, rhs
        float T[MAXM + 1][MAXN + MAXM + 1];
        memset(T, 0, sizeof(T));
        int basis[MAXM];
        for (int i = 0; i < m; i++) {
            for (int j = 0; j < n; j++) {
                T[i][j] = p.a[i][j];
            }
            T[i][n + i] = 1;
            T[i][w - 1] = p.b[i];
            basis[i] = n + i;
        }
        for (int j = 0; j < n; j++) {
            T[m][j] = -p.c[j]; // the objective row: reduced costs, z in the last column
        }
        nSteps_ = 0;
        record(T, basis, -1, -1);
        status_ = S_OPTIMAL;
        while (nSteps_ < MAXSTEP) {
            int e = -1;
            float best = -TOL;
            for (int j = 0; j < w - 1; j++) {
                if (T[m][j] < best - TOL) { // strictly better; equal keeps the lowest index
                    best = T[m][j];
                    e = j;
                }
            }
            if (e < 0) {
                return; // optimal
            }
            int r = -1;
            float rb = 0;
            for (int i = 0; i < m; i++) {
                if (T[i][e] > TOL) {
                    float q = T[i][w - 1] / T[i][e];
                    if (r < 0 || q < rb - TOL || (fabsf(q - rb) <= TOL && basis[i] < basis[r])) {
                        r = i, rb = q;
                    }
                }
            }
            if (r < 0) { // the ray: x_e grows, the basic variables move by -T[i][e]
                status_ = S_UNBOUNDED;
                rayEnter_ = e;
                memset(ray_, 0, sizeof(ray_));
                if (e < n) {
                    ray_[e] = 1;
                }
                for (int i = 0; i < m; i++) {
                    if (basis[i] < n) {
                        ray_[basis[i]] = -T[i][e];
                    }
                }
                return;
            }
            float pv = T[r][e];
            for (int k = 0; k < w; k++) {
                T[r][k] /= pv;
            }
            for (int i = 0; i <= m; i++) {
                if (i != r && T[i][e] != 0) {
                    float f = T[i][e];
                    for (int k = 0; k < w; k++) {
                        T[i][k] -= f * T[r][k];
                    }
                }
            }
            int lv = basis[r];
            basis[r] = e;
            record(T, basis, e, lv);
        }
    }

    void record(float T[MAXM + 1][MAXN + MAXM + 1], const int *basis, int e, int l)
    {
        const Lp &p = lp();
        Step &s = steps_[nSteps_++];
        memset(s.x, 0, sizeof(s.x));
        for (int i = 0; i < p.m; i++) {
            if (basis[i] < p.n) {
                s.x[basis[i]] = T[i][p.n + p.m];
            }
        }
        s.z = T[p.m][p.n + p.m];
        s.enter = e, s.leave = l;
    }

    bool same(const float *a, const float *b) const
    {
        for (int i = 0; i < n(); i++) {
            if (fabsf(a[i] - b[i]) > 1e-3f * (1 + fabsf(a[i]))) {
                return false;
            }
        }
        return true;
    }

    // Constraint k of the m rows and the n bounds -x_i <= 0.
    void con(int k, float *a, float &b) const
    {
        const Lp &p = lp();
        memset(a, 0, sizeof(float) * MAXN);
        if (k < p.m) {
            memcpy(a, p.a[k], sizeof(float) * p.n);
            b = p.b[k];
        } else {
            a[k - p.m] = -1;
            b = 0;
        }
    }

    float slackOf(int k, const float *x) const
    {
        float a[MAXN], b;
        con(k, a, b);
        float s = b;
        for (int i = 0; i < n(); i++) {
            s -= a[i] * x[i];
        }
        return s;
    }

    // Every corner (n constraints tight, all satisfied), the constraints tight at each, and the
    // edges: corners sharing n - 1 tight constraints.
    void geometry()
    {
        const Lp &p = lp();
        int nc = p.m + p.n;
        nV_ = 0;
        int idx[MAXN];
        for (int i = 0; i < p.n; i++) {
            idx[i] = i;
        }
        while (true) {
            float A[MAXN][MAXN + 1], x[MAXN] = {0, 0, 0};
            for (int r = 0; r < p.n; r++) {
                float a[MAXN], b;
                con(idx[r], a, b);
                for (int j = 0; j < p.n; j++) {
                    A[r][j] = a[j];
                }
                A[r][p.n] = b;
            }
            if (solveN(p.n, A, x) && nV_ < MAXV) {
                bool ok = true;
                for (int k = 0; k < nc && ok; k++) {
                    float a[MAXN], b;
                    con(k, a, b);
                    ok = slackOf(k, x) >= -1e-3f * (1 + fabsf(b));
                }
                for (int v = 0; v < nV_ && ok; v++) {
                    ok = !same(vx_[v].v, x);
                }
                if (ok) {
                    memset(vx_[nV_].v, 0, sizeof(V3));
                    memcpy(vx_[nV_].v, x, sizeof(float) * p.n);
                    nV_++;
                }
            }
            // the next n-subset of 0..nc-1
            int i = p.n - 1;
            while (i >= 0 && idx[i] == nc - p.n + i) {
                i--;
            }
            if (i < 0) {
                break;
            }
            idx[i]++;
            for (int j = i + 1; j < p.n; j++) {
                idx[j] = idx[j - 1] + 1;
            }
        }
        uint16_t tight[MAXV];
        for (int v = 0; v < nV_; v++) {
            tight[v] = 0;
            for (int k = 0; k < nc; k++) {
                float a[MAXN], b;
                con(k, a, b);
                if (fabsf(slackOf(k, vx_[v].v)) <= 1e-3f * (1 + fabsf(b))) {
                    tight[v] |= 1u << k;
                }
            }
        }
        nE_ = 0;
        for (int a = 0; a < nV_; a++) {
            for (int b = a + 1; b < nV_; b++) {
                if (__builtin_popcount(tight[a] & tight[b]) >= p.n - 1 && nE_ < MAXE) {
                    edge_[nE_][0] = a, edge_[nE_][1] = b;
                    nE_++;
                }
            }
        }
        zMin_ = 1e30f, zMax_ = -1e30f;
        float hi[MAXN] = {0, 0, 0};
        for (int v = 0; v < nV_; v++) {
            float z = objective(vx_[v].v);
            zMin_ = fminf(zMin_, z), zMax_ = fmaxf(zMax_, z);
            for (int i = 0; i < p.n; i++) {
                hi[i] = fmaxf(hi[i], vx_[v].v[i]);
            }
        }
        zRef_ = status_ == S_UNBOUNDED ? 2 * steps_[nSteps_ - 1].z : steps_[nSteps_ - 1].z;
        if (zRef_ < 1e-6f) {
            zRef_ = 1;
        }
        if (p.n == 2) {
            plane(hi);
        } else {
            space(hi);
        }
    }

    float objective(const float *x) const
    {
        float z = 0;
        for (int i = 0; i < n(); i++) {
            z += lp().c[i] * x[i];
        }
        return z;
    }

    // ------------------------------------------------ 2 variables: the plane

    void plane(const float *hi)
    {
        float ex = hi[0], ey = hi[1];
        if (status_ == S_UNBOUNDED) {
            ex *= 1.8f, ey *= 1.8f;
        }
        ex = fmaxf(ex, 1) * 1.08f, ey = fmaxf(ey, 1) * 1.08f;
        scale_ = fminf((PW - 2 * M) / ex, (PH - 2 * M) / ey);
        // Each row of pixels, the feasible span: the polygon is convex, so one interval per row.
        for (int r = 0; r < PH; r++) {
            float y = (PH - 1 - M - r) / scale_;
            float lo = 0, hiX = (PW - M) / scale_;
            bool empty = y < 0;
            for (int i = 0; i < lp().m && !empty; i++) {
                float a = lp().a[i][0], b = lp().a[i][1], c = lp().b[i];
                if (fabsf(a) < 1e-6f) {
                    empty = b * y > c;
                } else if (a > 0) {
                    hiX = fminf(hiX, (c - b * y) / a);
                } else {
                    lo = fmaxf(lo, (c - b * y) / a);
                }
            }
            if (empty || hiX < lo) {
                spanL_[r] = 1, spanR_[r] = 0;
            } else {
                spanL_[r] = (int16_t)lroundf(M + lo * scale_);
                spanR_[r] = (int16_t)lroundf(fminf(M + hiX * scale_, PW - 1));
            }
        }
    }

    void toPlane(const float *x, int &sx, int &sy) const
    {
        sx = (int)lroundf(M + x[0] * scale_);
        sy = (int)lroundf(PH - 1 - M - x[1] * scale_);
    }

    // ------------------------------------------------ 3 variables: the projection

    void space(const float *hi)
    {
        float cq[3];
        for (int i = 0; i < 3; i++) {
            u_[i] = hi[i] > 1e-6f ? hi[i] : 1; // q = x / u: each axis scaled to its range
            cq[i] = lp().c[i] * u_[i];
        }
        memcpy(up_, cq, sizeof(up_));
        normalise(up_);
        float g[3] = {0, 0, 0};
        for (int v = 0; v < nV_; v++) {
            for (int i = 0; i < 3; i++) {
                g[i] += vx_[v].v[i] / u_[i] / nV_;
            }
        }
        memcpy(g_, g, sizeof(g_));
        float r = 1e-3f;
        for (int v = 0; v < nV_; v++) {
            float d[3];
            for (int i = 0; i < 3; i++) {
                d[i] = vx_[v].v[i] / u_[i] - g[i];
            }
            float a = dot(d, up_);
            r = fmaxf(r, sqrtf(fmaxf(dot(d, d) - a * a, 0)));
        }
        kx_ = (PW / 2 - M) / r;
        // The view for each pivot: the edge's direction across the vertical. A degenerate pivot (or
        // an edge straight up) keeps the view before it.
        float h[3] = {0, 0, 0}, any[3] = {fabsf(up_[0]) < .9f ? 1.f : 0.f, fabsf(up_[0]) < .9f ? 0.f : 1.f, 0};
        float t = dot(any, up_);
        for (int i = 0; i < 3; i++) {
            h[i] = any[i] - t * up_[i];
        }
        normalise(h);
        for (int k = 1; k < nSteps_; k++) {
            float d[3];
            for (int i = 0; i < 3; i++) {
                d[i] = (steps_[k].x[i] - steps_[k - 1].x[i]) / u_[i];
            }
            float a = dot(d, up_);
            for (int i = 0; i < 3; i++) {
                d[i] -= a * up_[i];
            }
            if (normalise(d)) {
                memcpy(h, d, sizeof(h));
            }
            memcpy(hStep_[k], h, sizeof(h));
        }
        memcpy(hStep_[0], nSteps_ > 1 ? hStep_[1] : h, sizeof(h));
    }

    // Screen position and depth (towards the viewer positive) of x in the current view h_.
    void toSpace(const float *x, int &sx, int &sy, float &depth) const
    {
        float d[3], w[3];
        for (int i = 0; i < 3; i++) {
            d[i] = x[i] / u_[i] - g_[i];
        }
        cross(up_, h_, w);
        sx = (int)lroundf(PW / 2 + kx_ * dot(d, h_));
        float f = (objective(x) - zMin_) / fmaxf(zMax_ - zMin_, 1e-6f);
        sy = (int)lroundf(PH - 1 - M - f * (PH - 2 * M));
        depth = dot(d, w);
    }

    // Turns h_ from the view before pivot k_ towards pivot k_'s, about the vertical, by f (0-1).
    void turn(float f)
    {
        const float *a = hStep_[k_ - 1], *b = hStep_[k_];
        float s[3];
        cross(up_, a, s);
        float phi = atan2f(dot(s, b), dot(a, b)) * f;
        for (int i = 0; i < 3; i++) {
            h_[i] = cosf(phi) * a[i] + sinf(phi) * s[i];
        }
    }

    // ------------------------------------------------ the walk

    uint32_t length(Phase p) const
    {
        switch (p) {
        case PH_START: return T_START;
        case PH_TURN: return n() == 3 ? T_TURN : 0;
        case PH_MOVE: return T_MOVE;
        case PH_REST: return T_REST;
        case PH_RAY: return T_RAY;
        default: return (uint32_t)(RESULT_HOLD_MS * speedX()); // phase time runs at the speed
        }
    }

    void advance(float dms)
    {
        phaseT_ += dms;
        while (phaseT_ >= length(phase_)) {
            phaseT_ -= length(phase_);
            next();
        }
        place();
    }

    void next()
    {
        switch (phase_) {
        case PH_START:
        case PH_REST:
            if (k_ + 1 < nSteps_) {
                k_++;
                phase_ = PH_TURN;
            } else {
                phase_ = status_ == S_UNBOUNDED ? PH_RAY : PH_HOLD;
            }
            panel();
            break;
        case PH_TURN: phase_ = PH_MOVE; break;
        case PH_MOVE: phase_ = PH_REST; break;
        case PH_RAY: phase_ = PH_HOLD; break;
        case PH_HOLD:
            k_ = 0;
            spun_ = false;
            phase_ = PH_START;
            if (n() == 3) {
                memcpy(h_, hStep_[0], sizeof(h_));
            }
            panel();
            break;
        }
    }

    // A touch while paused: on to the corner after the next pivot, or the end, or the start again.
    void stepNow()
    {
        if (phase_ == PH_HOLD) {
            next(); // the start
        } else if (phase_ == PH_START || phase_ == PH_REST) {
            if (k_ + 1 < nSteps_) {
                next();
                phase_ = PH_REST;
            } else {
                phase_ = PH_HOLD;
            }
        } else if (phase_ == PH_TURN || phase_ == PH_MOVE) {
            phase_ = PH_REST;
        } else {
            phase_ = PH_HOLD;
        }
        phaseT_ = 0;
        if (n() == 3) {
            memcpy(h_, hStep_[k_], sizeof(h_));
        }
        place();
    }

    // The point now, from the phase.
    void place()
    {
        float f = length(phase_) ? fminf(phaseT_ / length(phase_), 1) : 1;
        const float *a = steps_[k_ > 0 ? k_ - 1 : 0].x, *b = steps_[k_].x;
        for (int i = 0; i < MAXN; i++) {
            pt_[i] = b[i];
        }
        if (phase_ == PH_START) {
            memcpy(pt_, steps_[0].x, sizeof(pt_));
        } else if (phase_ == PH_TURN) {
            memcpy(pt_, a, sizeof(pt_));
            if (n() == 3) {
                turn(f);
            }
        } else if (phase_ == PH_MOVE) {
            float e = f * f * (3 - 2 * f); // ease in and out
            for (int i = 0; i < n(); i++) {
                pt_[i] = a[i] + e * (b[i] - a[i]);
            }
            if (n() == 3) {
                memcpy(h_, hStep_[k_], sizeof(h_));
            }
        } else if (phase_ == PH_RAY || (phase_ == PH_HOLD && status_ == S_UNBOUNDED)) {
            float t = (phase_ == PH_RAY ? f : 1) * rayLength();
            for (int i = 0; i < n(); i++) {
                pt_[i] = b[i] + t * ray_[i];
            }
        }
        if (phase_ == PH_HOLD && !spun_) {
            spun_ = true;
            if (status_ == S_OPTIMAL) {
                app::dekSpin(100, 1500, 3000, 1);
            } else {
                app::dekSpin(100, 2500, 3000, 4); // off to infinity
            }
        }
    }

    // How far along the ray the point goes: to the plot's edge.
    float rayLength() const
    {
        const float *b = steps_[nSteps_ - 1].x;
        float t = 1e30f;
        float ex = (PW - M) / scale_, ey = (PH - 1 - M) / scale_;
        if (ray_[0] > TOL) {
            t = fminf(t, (ex - b[0]) / ray_[0]);
        }
        if (ray_[1] > TOL) {
            t = fminf(t, (ey - b[1]) / ray_[1]);
        }
        return t < 1e29f ? t : 0;
    }

    float zNow() const { return objective(pt_); }

    void gauge() { app::dekGauge(fminf(10 * zNow() / zRef_, 10)); }

    // ------------------------------------------------ drawing

    bool sprite()
    {
        if (!ready_) {
            plot_.setColorDepth(8);
            ready_ = plot_.createSprite(PW, PH);
        }
        return ready_;
    }

    void render()
    {
        if (!sprite()) {
            return;
        }
        plot_.fillScreen(ui::C_BG);
        if (n() == 2) {
            renderPlane();
        } else {
            renderSpace();
        }
        if (paused_) {
            plot_.setTextColor(ui::C_WARN);
            plot_.setFont(&fonts::Font0);
            plot_.setTextDatum(top_left);
            plot_.drawString("paused", 4, 4);
        }
        plot_.pushSprite(&ui::gfx(), PX, PY);
    }

    void renderPlane()
    {
        for (int r = 0; r < PH; r++) {
            if (spanR_[r] >= spanL_[r]) {
                plot_.drawFastHLine(spanL_[r], r, spanR_[r] - spanL_[r] + 1, C_REGION);
            }
        }
        plot_.drawFastHLine(M, PH - 1 - M, PW - M, ui::C_GRID); // the axes
        plot_.drawFastVLine(M, 0, PH - M, ui::C_GRID);
        for (int i = 0; i < lp().m; i++) { // every constraint's line, faint: where three meet, it shows
            float a = lp().a[i][0], b = lp().a[i][1], c = lp().b[i], l = a * a + b * b;
            float p[2] = {a * c / l, b * c / l}, d[2] = {-b / sqrtf(l), a / sqrtf(l)};
            float p0[2] = {p[0] - 500 * d[0], p[1] - 500 * d[1]}, p1[2] = {p[0] + 500 * d[0], p[1] + 500 * d[1]};
            int x0, y0, x1, y1;
            toPlane(p0, x0, y0);
            toPlane(p1, x1, y1);
            plot_.drawLine(x0, y0, x1, y1, C_LINE);
        }
        for (int e = 0; e < nE_; e++) {
            int x0, y0, x1, y1;
            toPlane(vx_[edge_[e][0]].v, x0, y0);
            toPlane(vx_[edge_[e][1]].v, x1, y1);
            plot_.drawLine(x0, y0, x1, y1, C_EDGE);
        }
        if (status_ == S_UNBOUNDED) { // the two unbounded edges run off the plot: draw each ray
            const float *b = steps_[nSteps_ - 1].x;
            int x0, y0, x1, y1;
            float far[2] = {b[0] + 1000 * ray_[0], b[1] + 1000 * ray_[1]};
            toPlane(b, x0, y0);
            toPlane(far, x1, y1);
            plot_.drawLine(x0, y0, x1, y1, C_EDGE);
        }
        // The level line c.x = z through the point, and c.
        float c0 = lp().c[0], c1 = lp().c[1];
        float l = sqrtf(c0 * c0 + c1 * c1);
        float d[2] = {-c1 / l, c0 / l}, p0[2] = {pt_[0] - 400 * d[0], pt_[1] - 400 * d[1]},
              p1[2] = {pt_[0] + 400 * d[0], pt_[1] + 400 * d[1]};
        int ax, ay, bx, by;
        toPlane(p0, ax, ay);
        toPlane(p1, bx, by);
        plot_.drawLine(ax, ay, bx, by, C_LEVEL);
        int ox = PW - 34, oy = 30;
        int tx = ox + (int)lroundf(22 * c0 / l), ty = oy - (int)lroundf(22 * c1 / l);
        plot_.drawLine(ox, oy, tx, ty, ui::C_ACCENT);
        plot_.fillCircle(tx, ty, 2, ui::C_ACCENT);
        plot_.setTextColor(ui::C_ACCENT);
        plot_.setFont(&fonts::Font0);
        plot_.setTextDatum(middle_center);
        plot_.drawString("c", ox - (int)lroundf(8 * c0 / l), oy + (int)lroundf(8 * c1 / l));
        path([this](const float *x, int &sx, int &sy) { toPlane(x, sx, sy); });
    }

    void renderSpace()
    {
        float dmin = 1e30f, dmax = -1e30f;
        int sx[MAXV], sy[MAXV];
        float dep[MAXV];
        for (int v = 0; v < nV_; v++) {
            toSpace(vx_[v].v, sx[v], sy[v], dep[v]);
            dmin = fminf(dmin, dep[v]), dmax = fmaxf(dmax, dep[v]);
        }
        float mid = (dmin + dmax) / 2;
        // The level plane c.x = z seen edge-on: a horizontal line at the point's height.
        int px, py;
        float pd;
        toSpace(pt_, px, py, pd);
        plot_.drawFastHLine(0, py, PW, C_LEVEL);
        for (int pass = 0; pass < 2; pass++) { // edges behind first, then in front
            for (int e = 0; e < nE_; e++) {
                int a = edge_[e][0], b = edge_[e][1];
                bool back = (dep[a] + dep[b]) / 2 < mid;
                if (back == (pass == 0)) {
                    plot_.drawLine(sx[a], sy[a], sx[b], sy[b], back ? C_BACK : C_EDGE);
                }
            }
        }
        for (int v = 0; v < nV_; v++) { // the corners
            plot_.fillCircle(sx[v], sy[v], 1, dep[v] < mid ? C_BACK : C_EDGE);
        }
        plot_.setTextColor(ui::C_ACCENT);
        plot_.setFont(&fonts::Font0);
        plot_.setTextDatum(top_left);
        plot_.drawFastVLine(4, 14, 30, ui::C_ACCENT); // height = the objective
        plot_.fillTriangle(1, 18, 7, 18, 4, 12, ui::C_ACCENT);
        plot_.drawString("z", 9, 14);
        path([this](const float *x, int &sx, int &sy) {
            float d;
            toSpace(x, sx, sy, d);
        });
    }

    // The corners visited so far, joined, and the point.
    template <typename F> void path(F proj)
    {
        int last = phase_ == PH_START ? 0 : (phase_ == PH_TURN || phase_ == PH_MOVE) ? k_ - 1 : k_;
        int x0, y0;
        proj(steps_[0].x, x0, y0);
        plot_.fillCircle(x0, y0, 2, ui::C_NIXIE);
        for (int k = 1; k <= last; k++) {
            int x1, y1;
            proj(steps_[k].x, x1, y1);
            plot_.drawLine(x0, y0, x1, y1, ui::C_NIXIE);
            plot_.drawLine(x0 + 1, y0, x1 + 1, y1, ui::C_NIXIE);
            plot_.fillCircle(x1, y1, 2, ui::C_NIXIE);
            x0 = x1, y0 = y1;
        }
        int px, py;
        proj(pt_, px, py);
        if (phase_ == PH_MOVE || phase_ == PH_RAY || (phase_ == PH_HOLD && status_ == S_UNBOUNDED)) {
            plot_.drawLine(x0, y0, px, py, ui::C_NIXIE);
            plot_.drawLine(x0 + 1, y0, px + 1, py, ui::C_NIXIE);
        }
        if (phase_ == PH_HOLD && status_ == S_OPTIMAL) {
            plot_.drawCircle(px, py, 7, ui::C_OK);
            plot_.drawCircle(px, py, 8, ui::C_OK);
        }
        plot_.fillCircle(px, py, 4, ui::C_TEXT);
    }

    // ------------------------------------------------ text

    static void varName(int j, int n, char *b, int len)
    {
        if (j < 0) {
            snprintf(b, len, "-");
        } else if (j < n) {
            snprintf(b, len, "x%d", j + 1);
        } else {
            snprintf(b, len, "s%d", j - n + 1);
        }
    }

    void header()
    {
        char b[64];
        snprintf(b, sizeof(b), "LP %d/%d  %s (%d variables)        ", lp_ + 1, NLP, lp().name, n());
        ui::text(b, PX, ui::AREA_Y + 10, ui::C_TEXT, ui::C_BG, &fonts::Font2, middle_left);
    }

    void line(int row, const char *s, uint16_t colour, const lgfx::IFont *font = &fonts::Font0)
    {
        char b[24];
        snprintf(b, sizeof(b), "%-17s", s);
        ui::text(b, RX, PY + row, colour, ui::C_BG, font, top_left);
    }

    // The text panel: redrawn when the pivot changes.
    void panel()
    {
        const Step &s = steps_[k_];
        int pivots = nSteps_ - 1;
        char b[48], e[12], l[12];
        snprintf(b, sizeof(b), "pivot %d of %d", k_, pivots);
        line(0, b, ui::C_TEXT, &fonts::Font2);
        varName(s.enter, n(), e, sizeof(e));
        varName(s.leave, n(), l, sizeof(l));
        snprintf(b, sizeof(b), "enters %s", e);
        line(22, k_ ? b : "start at 0", ui::C_DIM);
        snprintf(b, sizeof(b), "leaves %s", l);
        line(34, k_ ? b : "", ui::C_DIM);
        snprintf(b, sizeof(b), "z = %.4g", s.z);
        line(50, b, ui::C_NIXIE, &fonts::Font2);
        if (n() == 2) {
            snprintf(b, sizeof(b), "x = (%.3g, %.3g)", s.x[0], s.x[1]);
        } else {
            snprintf(b, sizeof(b), "x=(%.3g,%.3g,%.3g)", s.x[0], s.x[1], s.x[2]);
        }
        line(70, b, ui::C_DIM);
        bool last = k_ + 1 >= nSteps_;
        bool degen = k_ > 0 && same(steps_[k_ - 1].x, s.x);
        const char *what = degen ? "degenerate pivot" : last ? (status_ == S_OPTIMAL ? "optimal" : "unbounded") : "";
        if (degen && last) {
            what = "degenerate; optimal";
        }
        line(86, what, last && status_ == S_UNBOUNDED ? ui::C_BAD : degen ? ui::C_WARN : ui::C_OK);
        if (last && status_ == S_UNBOUNDED) {
            varName(rayEnter_, n(), e, sizeof(e));
            snprintf(b, sizeof(b), "%s: no row limits", e);
            line(98, b, ui::C_DIM);
        } else {
            line(98, last && status_ == S_OPTIMAL ? "all costs >= 0" : "", ui::C_DIM);
        }
    }

    void show()
    {
        nixc::Frame f = nixc::blankFrame();
        int pivot = phase_ == PH_START ? 0 : (phase_ == PH_TURN || phase_ == PH_MOVE) ? k_ - 1 : k_;
        f.digit[0] = pivot / 10 % 10;
        f.digit[1] = pivot % 10;
        int d = zRef_ < 10 ? 3 : zRef_ < 100 ? 2 : zRef_ < 1000 ? 1 : 0; // decimals to fit four tubes
        long v = lroundf(zNow() * powf(10, d));
        v = v < 0 ? 0 : v > 9999 ? 9999 : v;
        for (int t = 5; t >= 2; t--, v /= 10) {
            f.digit[t] = v % 10;
        }
        if (d) {
            f.points = nix::pointRight(6 - d);
        }
        app::show(f);
    }

    int lp_ = 0;
    Step steps_[MAXSTEP];
    int nSteps_ = 0;
    Status status_ = S_OPTIMAL;
    float ray_[MAXN] = {};
    int rayEnter_ = -1;
    V3 vx_[MAXV];
    int nV_ = 0;
    uint8_t edge_[MAXE][2];
    int nE_ = 0;
    float zMin_ = 0, zMax_ = 1, zRef_ = 1;
    // the plane
    float scale_ = 1;
    int16_t spanL_[PH], spanR_[PH];
    // the projection
    float u_[3] = {1, 1, 1}, up_[3] = {0, 0, 1}, g_[3] = {}, kx_ = 1, h_[3] = {1, 0, 0};
    float hStep_[MAXSTEP][3];
    // the walk
    Phase phase_ = PH_START;
    float phaseT_ = 0;
    int k_ = 0;
    float pt_[MAXN] = {};
    bool paused_ = false, spun_ = false;
    uint32_t lastMs_ = 0, frameMs_ = 0;
    LGFX_Sprite plot_;
    bool ready_ = false;
};

} // namespace

Mode &simplexMode()
{
    static SimplexMode m;
    return m;
}
