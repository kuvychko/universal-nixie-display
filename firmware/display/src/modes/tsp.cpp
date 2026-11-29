// The travelling salesman: the same random cities, solved twice from the same random tour, 2-opt on
// the left and Lin-Kernighan on the right, with the same work budget each.
// * Both use the 8 nearest neighbours of each city as candidates and a queue of cities to look
//   at (the "don't-look bits" of Bentley, and of Johnson and McGeoch). A city leaves the queue when
//   nothing improves from it, and the ends of every edge a move changes go back on.
// * 2-opt: remove two edges and reconnect the two paths the other way round (reverse a segment),
//   the first improving such move from the city.
// * Lin-Kernighan, in Johnson and McGeoch's form: from t1, remove the tour edge (t1, t2) and keep
//   a path from t1 to a free end t2. Add an edge (t2, t3) to a candidate t3 while the gain so far
//   stays positive, and remove the edge from t3 towards t2, so the path's free end moves to t4.
//   Each such step is one 2-opt flip of the tour. Closing the path from t4 to t1 at the best point
//   along the chain gives the move, which may exchange many edges at once (a k-opt move). The
//   first two levels try 5 candidates each, deeper levels only the best; at most 50 flips; an
//   edge the chain has added is never removed again.
// Work: one unit per distance evaluated and per pair of cities swapped in reversing a segment.
// Each side gets the same budget of it (times the speed). A search from one city runs whole, at
// once, and its cost is then paid from the budget: until it is paid the map shows the tour as it
// was, the search's trial chains are replayed in step with the payment (the city it starts from
// ringed, the edges it tries drawn faintly), a bar under the map fills, and only then does the
// move appear. One LK search can cost thousands of units, so this is where LK spends its time.
// Each side gets 0.016 N units a ms at x1, so a run takes about as long for any N up to 200: 2-opt
// is done in 1-5 s and LK in 6-32 s. More cities take longer: at 500, 2-opt 9 s and LK 50 s.
// A model of this mode on the PC (2026-11-29, 30 random sets of cities for each N, the reference
// the best of a chained LK run with N to 4N double-bridge kicks) found, on average:
//   N                       10     20     50    100    200
//   2-opt above the ref.  0.6%   2.2%   5.3%   6.7%   8.6%
//   LK above the ref.     0.0%   0.2%   0.7%   1.0%   1.2%
//   2-opt's work           170    460   1.8k   4.9k  14.8k
//   LK's work              900   3.1k  15.5k  40.4k   103k
//   LK when 2-opt is done  6.5%  15%    22%    24%    26%  (above the reference)
// So 2-opt finishes first with a good tour, and LK, behind at that moment, goes on to a better
// one. In the model LK found the optimum (Held-Karp) for 59 of 60 sets of 10 and 12 cities, 2-opt
// for 43. This file's own code, run on the PC from 20 random tours each: on a 6 x 6 grid LK found
// the optimum 18 times and 2-opt twice; on 40 points on a circle both found it every time. From 30
// random sets each, the 2-opt tour ended above LK's by 6.8% at N = 200, 8.2% at 300, 9.7% at 400
// and 10.0% at 500 (work 74k against 399k at 500; the longest LK search there, 39k units).
// Tubes 1-3 show the 2-opt tour's length, tubes 4-6 LK's (in widths of the map: 7.41). The
// dekatron is a gauge of how much longer the 2-opt tour is, 1% per cathode, and spins once when
// both are done. The knob sets the number of cities, 10 to 500 (the same seed: more cities are
// added to the same ones); a touch makes new cities, and new ones follow 8 s after both are done.
// SPDX-License-Identifier: MIT
#include <esp_random.h>
#include <math.h>
#include <new>
#include <stdlib.h>
#include <string.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"
#include "rng.h"

namespace {

constexpr int NMAX = 500;
constexpr int SIZES[] = {10, 20, 30, 50, 75, 100, 150, 200, 300, 400, 500};
constexpr int NSIZES = sizeof(SIZES) / sizeof(SIZES[0]);
constexpr int SIZE_DEFAULT = 3; // 50
constexpr int K = 8;            // candidate neighbours
constexpr int BREADTH = 5, BREADTH_LEVELS = 2, MAXDEPTH = 50;
constexpr float TINY = 1e-5f; // smaller gains are rounding

constexpr float WORK_PER_CITY_MS = 0.016f; // each side, at x1: 0.8 units a ms for 50 cities
constexpr uint32_t FRAME_MS = 40;
constexpr uint32_t FLASH_MS = 400; // a move's edges are marked this long
constexpr uint32_t BAR_MIN = 200;  // a search costing more than this gets a progress bar
constexpr int MAXTRACE = 2048;     // the events of one LK search kept for the replay (PC: at most 1322)

constexpr int MS = 152;                          // each map, square
constexpr int MY = ui::AREA_Y + 16;              // its top
constexpr int MX[2] = {4, ui::W - 4 - MS};       // left edges
constexpr int TY = MY + MS + 2;                  // two text rows under each map
constexpr int BAR_Y = TY + 20;                   // and a progress bar under them
constexpr int MARGIN = 4;                        // cities this far inside the map

constexpr uint16_t C_TOUR[2] = {ui::rgb(255, 140, 40), ui::rgb(80, 170, 255)};
constexpr uint16_t C_ADDED = ui::rgb(90, 240, 120);
constexpr uint16_t C_REMOVED = ui::rgb(150, 40, 35);
constexpr uint16_t C_CITY = ui::rgb(235, 235, 235);
constexpr uint16_t C_TRIAL = ui::rgb(200, 200, 120); // an edge a search is trying
constexpr uint16_t C_START = ui::rgb(255, 230, 80);  // the city it searches from

using City = uint16_t;

// The cities and each one's K nearest, on the heap while the mode runs (with the tours and the LK
// search, about 50 kB at NMAX = 500: other modes need the room).
struct Cities {
    float x[NMAX], y[NMAX];
    City nb[NMAX][K];
};
Cities *cities_ = nullptr;
float *X = nullptr, *Y = nullptr;
City (*NB)[K] = nullptr;
int N = 50;

bool citiesAlloc()
{
    if (!cities_) {
        cities_ = new (std::nothrow) Cities;
        if (cities_) {
            X = cities_->x, Y = cities_->y, NB = cities_->nb;
        }
    }
    return cities_ != nullptr;
}

void citiesFree()
{
    delete cities_;
    cities_ = nullptr;
    X = Y = nullptr, NB = nullptr;
}

// ------------------------------------------------ a tour, its queue and its count of work

struct Edge {
    City a, b;
};
constexpr int MAXEDGES = MAXDEPTH + 1;

struct Tour {
    City t[NMAX], p[NMAX]; // the cities in order, and each city's position
    City q[NMAX];          // the queue: a ring
    bool inq[NMAX];
    int qHead, qLen;
    uint32_t work, moves;
    float len;
    // the latest move made: the edges it removed and added
    Edge rem[MAXEDGES], add[MAXEDGES];
    int nRem, nAdd;

    void begin(const City *order)
    {
        memcpy(t, order, sizeof(City) * N);
        for (int i = 0; i < N; i++) {
            p[t[i]] = i;
            q[i] = t[i];
            inq[i] = true;
        }
        qHead = 0, qLen = N;
        work = moves = 0;
        nRem = nAdd = 0;
        len = 0;
        for (int i = 0; i < N; i++) {
            len += hypotf(X[t[i]] - X[t[(i + 1) % N]], Y[t[i]] - Y[t[(i + 1) % N]]);
        }
    }
    bool done() const { return qLen == 0; }
    int pop()
    {
        int a = q[qHead];
        qHead = (qHead + 1) % N;
        qLen--;
        inq[a] = false;
        return a;
    }
    void push(int a)
    {
        if (!inq[a]) {
            inq[a] = true;
            q[(qHead + qLen) % N] = a;
            qLen++;
        }
    }

    float d(int a, int b)
    {
        work++;
        return hypotf(X[a] - X[b], Y[a] - Y[b]);
    }
    int succ(int a) const { return t[p[a] + 1 < N ? p[a] + 1 : 0]; }
    int pred(int a) const { return t[p[a] ? p[a] - 1 : N - 1]; }

    void reverse(int i, int j) // positions i..j, cyclic
    {
        int m = ((j - i + N) % N + 1) / 2;
        work += m;
        for (; m > 0; m--) {
            City a = t[i], b = t[j];
            t[i] = b, t[j] = a;
            p[b] = i, p[a] = j;
            i = i + 1 < N ? i + 1 : 0;
            j = j ? j - 1 : N - 1;
        }
    }
    // b = succ(a), d = succ(c): replace (a, b), (c, d) with (a, c), (b, d), reversing the shorter side.
    void move(int a, int b, int c, int dd)
    {
        int inner = (p[c] - p[b] + N) % N + 1;
        if (inner * 2 <= N) {
            reverse(p[b], p[c]);
        } else {
            reverse(p[dd], p[a]);
        }
    }
};

// ------------------------------------------------ 2-opt

// The first improving 2-opt move from a, in either direction; true if one was made.
bool twoOpt(Tour &T, int a)
{
    for (int dir = 0; dir < 2; dir++) {
        int b = dir ? T.pred(a) : T.succ(a);
        float dab = T.d(a, b);
        for (int k = 0; k < K && k < N - 1; k++) {
            int c = NB[a][k];
            float dac = T.d(a, c);
            if (dac >= dab - TINY) {
                break;
            }
            int dd = dir ? T.pred(c) : T.succ(c);
            if (c == b || dd == a) {
                continue;
            }
            float delta = dac + T.d(b, dd) - dab - T.d(c, dd);
            if (delta < -TINY) {
                if (!dir) {
                    T.move(a, b, c, dd);
                } else {
                    T.move(b, a, dd, c);
                }
                T.len += delta;
                T.rem[0] = {(City)a, (City)b}, T.rem[1] = {(City)c, (City)dd};
                T.add[0] = {(City)a, (City)c}, T.add[1] = {(City)b, (City)dd};
                T.nRem = T.nAdd = 2;
                T.push(a), T.push(b), T.push(c), T.push(dd);
                return true;
            }
        }
    }
    return false;
}

// ------------------------------------------------ Lin-Kernighan

class Lk {
public:
    // One search from t1; true if the tour was improved.
    bool from(Tour &T, int t1)
    {
        T_ = &T;
        t1_ = t1;
        base_ = T.work;
        nEv_ = 0;
        for (int r = 0; r < 2; r++) {
            rev_ = r;
            nf_ = nAdded_ = 0;
            best_ = TINY;
            bestLen_ = 0;
            search(1, T.d(t1, nxt(t1)));
            if (bestLen_) {
                while (nf_ > bestLen_) {
                    unflip();
                }
                T.len -= best_;
                record();
                return true;
            }
            while (nf_) {
                unflip();
            }
        }
        return false;
    }

    int lastFlips() const { return lastFlips_; }

    // The last search as events, for the replay: an edge added to the chain (a, b), or the chain's
    // last edge taken back (a = POP), each at the work spent so far in the search.
    static constexpr City POP = 0xFFFF;
    struct Ev {
        City a, b;
        uint32_t w;
    };
    int events() const { return nEv_; }
    const Ev &event(int i) const { return ev_[i]; }

private:
    void note(City a, City b)
    {
        if (nEv_ < MAXTRACE) { // past this the replay stops early: the move still appears when paid
            ev_[nEv_++] = {a, b, T_->work - base_};
        }
    }

    struct Flip {
        City t1, t2, t3, t4;
    };
    struct Cand {
        float score; // the gain so far after this step, before closing
        City t3, t4;
    };

    int nxt(int a) const { return rev_ ? T_->pred(a) : T_->succ(a); }
    int prv(int a) const { return rev_ ? T_->succ(a) : T_->pred(a); }

    // t2 = nxt(t1), t4 = prv(t3): remove (t1, t2), (t4, t3), add (t2, t3), (t4, t1).
    void flip(int t1, int t2, int t3, int t4)
    {
        if (!rev_) {
            T_->move(t1, t2, t4, t3);
        } else {
            T_->move(t2, t1, t3, t4);
        }
        f_[nf_++] = {(City)t1, (City)t2, (City)t3, (City)t4};
        rev_ = T_->pred(t1) == t4; // t4 is now nxt(t1)
    }
    void unflip()
    {
        note(POP, 0);
        Flip f = f_[--nf_];
        // the tour has (t2, t3) and (t4, t1); put back (t1, t2) and (t4, t3)
        if (T_->succ(f.t1) == f.t4) { // t1 -> t4 ... t2 -> t3
            T_->move(f.t1, f.t4, f.t2, f.t3);
        } else { // t3 -> t2 ... t4 -> t1
            T_->move(f.t3, f.t2, f.t4, f.t1);
        }
        rev_ = T_->pred(f.t1) == f.t2;
    }

    bool addedHas(int a, int b) const
    {
        for (int i = 0; i < nAdded_; i++) {
            if ((added_[i].a == a && added_[i].b == b) || (added_[i].a == b && added_[i].b == a)) {
                return true;
            }
        }
        return false;
    }

    // The candidate steps from the free end, best first.
    int cands(float G, Cand *c)
    {
        Tour &T = *T_;
        int t2 = nxt(t1_), n = 0;
        for (int k = 0; k < K && k < N - 1; k++) {
            int t3 = NB[t2][k];
            float g1 = G - T.d(t2, t3);
            if (g1 <= TINY) {
                break;
            }
            if (t3 == t1_ || t3 == nxt(t2)) {
                continue;
            }
            int t4 = prv(t3);
            if (t4 == t2 || addedHas(t3, t4)) {
                continue;
            }
            Cand x = {g1 + T.d(t3, t4), (City)t3, (City)t4};
            int i = n++;
            for (; i > 0 && c[i - 1].score < x.score; i--) {
                c[i] = c[i - 1];
            }
            c[i] = x;
        }
        return n;
    }

    // Take step c at this level: flip, and note the gain if the path were closed here.
    void take(const Cand &c)
    {
        int t2 = nxt(t1_);
        flip(t1_, t2, c.t3, c.t4);
        added_[nAdded_++] = {(City)t2, c.t3};
        note((City)t2, c.t3);
        float closed = c.score - T_->d(c.t4, t1_);
        if (closed > best_) {
            best_ = closed;
            bestLen_ = nf_;
        }
    }

    void search(int level, float G)
    {
        if (level > BREADTH_LEVELS) {
            deepen(level, G);
            return;
        }
        Cand c[K];
        int n = cands(G, c);
        for (int i = 0; i < n && i < BREADTH; i++) {
            take(c[i]);
            search(level + 1, c[i].score);
            if (bestLen_) {
                return;
            }
            nAdded_--;
            unflip();
        }
    }

    // The deeper levels: only the best step each time, so a loop.
    void deepen(int level, float G)
    {
        int base = nf_;
        Cand c[K];
        for (; level <= MAXDEPTH; level++) {
            if (!cands(G, c)) {
                break;
            }
            take(c[0]);
            G = c[0].score;
        }
        if (bestLen_) {
            return;
        }
        while (nf_ > base) {
            nAdded_--;
            unflip();
        }
    }

    // The move as edges: what the kept flips removed and added, less what one added and a later
    // one removed again (each flip's closing edge (t4, t1) is the next one's first removal).
    void record()
    {
        Tour &T = *T_;
        T.nRem = T.nAdd = 0;
        for (int i = 0; i < nf_; i++) {
            const Flip &f = f_[i];
            putEdge(T.rem, T.nRem, T.add, T.nAdd, f.t1, f.t2);
            putEdge(T.rem, T.nRem, T.add, T.nAdd, f.t4, f.t3);
            putEdge(T.add, T.nAdd, T.rem, T.nRem, f.t2, f.t3);
            putEdge(T.add, T.nAdd, T.rem, T.nRem, f.t4, f.t1);
        }
        for (int i = 0; i < nf_; i++) {
            T.push(f_[i].t1), T.push(f_[i].t2), T.push(f_[i].t3), T.push(f_[i].t4);
        }
        lastFlips_ = nf_;
    }
    // Into list e, unless it is in list o, in which case the two cancel.
    static void putEdge(Edge *e, int &ne, Edge *o, int &no, int a, int b)
    {
        for (int i = 0; i < no; i++) {
            if ((o[i].a == a && o[i].b == b) || (o[i].a == b && o[i].b == a)) {
                o[i] = o[--no];
                return;
            }
        }
        if (ne < MAXEDGES) {
            e[ne++] = {(City)a, (City)b};
        }
    }

    Tour *T_ = nullptr;
    int t1_ = 0;
    bool rev_ = false;
    Flip f_[MAXDEPTH];
    int nf_ = 0;
    Edge added_[MAXDEPTH];
    int nAdded_ = 0;
    float best_ = 0;
    int bestLen_ = 0;
    int lastFlips_ = 0;
    uint32_t base_ = 0;
    Ev ev_[MAXTRACE];
    int nEv_ = 0;
};

// ------------------------------------------------ the mode

class TspMode : public Mode {
public:
    const char *title() const override { return "Salesman (TSP)"; } // the status bar fits 17 characters
    int speedCount() const override { return SPEED_MULTS; }

    void enter() override
    {
        if (alloc()) {
            newCities();
        }
    }

    void leave() override
    {
        if (ready_) { // 23 kB back to the heap
            map_.deleteSprite();
            ready_ = false;
        }
        delete[] tour_; // and the cities, the tours and the search
        tour_ = nullptr;
        delete lk_;
        lk_ = nullptr;
        delete[] snap_;
        snap_ = nullptr;
        citiesFree();
    }

    void draw() override
    {
        header();
        for (int s = 0; s < 2; s++) {
            ui::gfx().drawRect(MX[s] - 1, MY - 1, MS + 2, MS + 2, ui::C_GRID);
            if (!buffers() || !tour_) {
                ui::text("no memory", MX[s] + MS / 2, MY + MS / 2, ui::C_BAD, ui::C_BG, &fonts::Font2,
                         middle_center);
            }
            dirty_[s] = true;
        }
        frame(millis());
    }

    void tick() override
    {
        if (!tour_) {
            return;
        }
        uint32_t now = millis();
        uint32_t dt = now - lastMs_;
        lastMs_ = now;
        if (dt > 200) { // the menu was over the mode, or the loop was held up
            dt = 200;
        }
        float budget = WORK_PER_CITY_MS * N * dt * speedX();
        for (int s = 0; s < 2; s++) {
            if (!sideDone(s)) {
                credit_[s] += budget;
                run(s, now);
            }
        }
        bool both = sideDone(0) && sideDone(1);
        if (both && !doneMs_) {
            doneMs_ = now ? now : 1;
            app::dekSpin(100, 1500, 3000, 1);
            dirty_[0] = dirty_[1] = true;
        } else if (both && now - doneMs_ >= RESULT_HOLD_MS) {
            newCities();
            ui::clearArea();
            draw();
            return;
        }
        float g = gap(); // %, 1 a cathode
        app::dekGauge(g < 0 ? 0 : g > 10 ? 10 : g);
        if (now - frameMs_ >= FRAME_MS) {
            frame(now);
        }
    }

    void onEncoder(int d) override
    {
        int s = size_ + d;
        s = s < 0 ? 0 : s >= NSIZES ? NSIZES - 1 : s;
        if (s == size_ || !tour_) {
            return;
        }
        size_ = s;
        restart(); // the same seed: the same cities, and more or fewer of them
        ui::clearArea();
        draw();
    }

    void onTouch(int16_t x, int16_t y) override
    {
        (void)x;
        if (tour_ && y >= ui::AREA_Y && y < ui::AREA_Y + ui::AREA_H) {
            newCities();
            ui::clearArea();
            draw();
        }
    }

private:
    bool alloc()
    {
        if (!tour_) {
            tour_ = new (std::nothrow) Tour[2];
        }
        if (!lk_) {
            lk_ = new (std::nothrow) Lk;
        }
        if (!snap_) {
            snap_ = new (std::nothrow) City[2][NMAX];
        }
        if (citiesAlloc() && tour_ && lk_ && snap_) {
            return true;
        }
        leave();
        return false;
    }

    void newCities()
    {
        seed_ = esp_random();
        restart();
    }

    void restart()
    {
        N = SIZES[size_];
        Rng r(seed_);
        for (int i = 0; i < NMAX; i++) { // all of them, so the first N are the same for every N
            X[i] = r.uniform();
            Y[i] = r.uniform();
        }
        neighbours();
        City *order = snap_[0]; // free until the first search
        for (int i = 0; i < N; i++) {
            order[i] = i;
        }
        Rng s(seed_ ^ 0x2545F491u ^ (uint32_t)N);
        for (int i = N - 1; i > 0; i--) { // a random tour, the same for both
            int j = s.next() % (i + 1);
            City v = order[i];
            order[i] = order[j], order[j] = v;
        }
        for (int t = 0; t < 2; t++) {
            tour_[t].begin(order);
            credit_[t] = 0;
            pend_[t] = 0;
            cost_[t] = 0;
            moved_[t] = false;
            flashMs_[t] = 0;
            nShRem_[t] = nShAdd_[t] = 0;
            dirty_[t] = true;
        }
        startLen_ = tour_[0].len;
        shownK_ = 0;
        doneMs_ = 0;
        lastMs_ = frameMs_ = millis();
    }

    // Each city's K nearest, nearest first (not counted as work: both sides share them).
    void neighbours()
    {
        for (int a = 0; a < N; a++) {
            float dk[K];
            int n = 0;
            for (int b = 0; b < N; b++) {
                if (b == a) {
                    continue;
                }
                float dx = X[a] - X[b], dy = Y[a] - Y[b], dd = dx * dx + dy * dy; // squared: the order is enough
                if (n == K && dd >= dk[K - 1]) {
                    continue;
                }
                int i = n < K ? n++ : K - 1;
                for (; i > 0 && dk[i - 1] > dd; i--) {
                    dk[i] = dk[i - 1];
                    NB[a][i] = NB[a][i - 1];
                }
                dk[i] = dd;
                NB[a][i] = b;
            }
        }
    }

    // Side s while it has credit: pays for the search in hand, shows its move once it is paid,
    // then starts the next search from the front of the queue.
    void run(int s, uint32_t now)
    {
        Tour &T = tour_[s];
        while (credit_[s] > 0) {
            if (pend_[s] > 0) {
                float pay = credit_[s] < pend_[s] ? credit_[s] : pend_[s];
                pend_[s] -= pay;
                credit_[s] -= pay;
                if (pend_[s] > 0) {
                    break;
                }
                reveal(s, now);
                continue;
            }
            if (T.done()) {
                break;
            }
            memcpy(snap_[s], T.t, sizeof(City) * N); // the tour as shown until this search is paid for
            snapLen_[s] = T.len;
            uint32_t w = T.work;
            int a = T.pop();
            moved_[s] = s == 0 ? twoOpt(T, a) : lk_->from(T, a);
            if (moved_[s] && s == 1) {
                pendK_ = lk_->lastFlips() + 1;
            }
            cost_[s] = pend_[s] = (float)(T.work - w);
            from_[s] = a;
        }
        if (sideDone(s)) {
            dirty_[s] = true;
        }
    }

    // The search in hand is paid for: its move, if it made one, appears.
    void reveal(int s, uint32_t now)
    {
        Tour &T = tour_[s];
        if (moved_[s]) {
            T.moves++;
            memcpy(shRem_[s], T.rem, sizeof(Edge) * T.nRem);
            memcpy(shAdd_[s], T.add, sizeof(Edge) * T.nAdd);
            nShRem_[s] = T.nRem, nShAdd_[s] = T.nAdd;
            flashMs_[s] = now ? now : 1;
            if (s == 1) {
                shownK_ = pendK_;
            }
            moved_[s] = false;
            dirty_[s] = true;
        }
        if (cost_[s] > BAR_MIN) { // its replay and bar are over
            dirty_[s] = true;
        }
    }

    bool sideDone(int s) const { return tour_[s].done() && pend_[s] <= 0; }
    bool paying(int s) const { return pend_[s] > 0; }
    bool replaying(int s) const { return paying(s) && cost_[s] > BAR_MIN; }
    const City *shownTour(int s) const { return paying(s) ? snap_[s] : tour_[s].t; }
    float shownLen(int s) const { return paying(s) ? snapLen_[s] : tour_[s].len; }
    uint32_t shownWork(int s) const { return tour_[s].work - (uint32_t)pend_[s]; }
    float gap() const { return (shownLen(0) - shownLen(1)) / shownLen(1) * 100; }

    // ------------------------------------------------ drawing

    bool buffers()
    {
        if (!ready_) {
            map_.setColorDepth(8);
            ready_ = map_.createSprite(MS, MS);
        }
        return ready_;
    }

    static int px(int c) { return MARGIN + (int)lroundf(X[c] * (MS - 1 - 2 * MARGIN)); }
    static int py(int c) { return MS - 1 - MARGIN - (int)lroundf(Y[c] * (MS - 1 - 2 * MARGIN)); }

    void frame(uint32_t now)
    {
        frameMs_ = now;
        if (!tour_) {
            return;
        }
        for (int s = 0; s < 2; s++) {
            if (flashMs_[s] && now - flashMs_[s] >= FLASH_MS) { // the marks are over: draw it plain
                flashMs_[s] = 0;
                dirty_[s] = true;
            }
            if (dirty_[s] || replaying(s)) {
                dirty_[s] = false;
                render(s);
                panel(s);
            }
        }
        show();
    }

    void render(int s)
    {
        if (!buffers() || !tour_) {
            return;
        }
        const City *t = shownTour(s);
        map_.fillSprite(ui::C_BG);
        bool marks = flashMs_[s] != 0;
        if (marks) {
            for (int i = 0; i < nShRem_[s]; i++) {
                edge(shRem_[s][i], C_REMOVED);
            }
        }
        for (int i = 0; i < N; i++) {
            int a = t[i], b = t[i + 1 < N ? i + 1 : 0];
            map_.drawLine(px(a), py(a), px(b), py(b), C_TOUR[s]);
        }
        if (marks) {
            for (int i = 0; i < nShAdd_[s]; i++) {
                edge(shAdd_[s][i], C_ADDED);
            }
        }
        if (replaying(s) && s == 1) {
            replay();
        }
        int r = N < 100 ? 3 : 2; // smaller cities where there are many
        for (int c = 0; c < N; c++) {
            map_.fillRect(px(c) - 1, py(c) - 1, r, r, C_CITY);
        }
        if (replaying(s)) {
            map_.drawCircle(px(from_[s]), py(from_[s]), 5, C_START);
        }
        map_.pushSprite(&ui::gfx(), MX[s], MY);
    }

    void edge(const Edge &e, uint16_t colour) { map_.drawLine(px(e.a), py(e.a), px(e.b), py(e.b), colour); }

    // LK's search as far as it has been paid for: the chain of edges it is trying at that point.
    void replay()
    {
        float paid = cost_[1] - pend_[1];
        Edge chain[MAXDEPTH];
        int n = 0;
        for (int i = 0; i < lk_->events(); i++) {
            const Lk::Ev &e = lk_->event(i);
            if (e.w > paid) {
                break;
            }
            if (e.a == Lk::POP) {
                n = n > 0 ? n - 1 : 0;
            } else if (n < MAXDEPTH) {
                chain[n++] = {e.a, e.b};
            }
        }
        for (int i = 0; i < n; i++) {
            edge(chain[i], C_TRIAL);
        }
    }

    void header()
    {
        ui::text("2-opt", MX[0], ui::AREA_Y + 8, C_TOUR[0], ui::C_BG, &fonts::Font2, middle_left);
        ui::text("Lin-Kernighan", MX[1], ui::AREA_Y + 8, C_TOUR[1], ui::C_BG, &fonts::Font2, middle_left);
        char b[16];
        snprintf(b, sizeof(b), "N %d", N);
        ui::text(b, MX[0] + MS - 1, ui::AREA_Y + 8, ui::C_TEXT, ui::C_BG, &fonts::Font2, middle_right);
        ui::text("touch: new", ui::W - 4, ui::AREA_Y + 8, ui::C_DIM, ui::C_BG, &fonts::Font0, middle_right);
    }

    void line(int s, int row, const char *str, uint16_t colour)
    {
        char b[28];
        snprintf(b, sizeof(b), "%-25.25s", str); // 25 characters fill the map's width
        ui::text(b, MX[s], TY + row * 10, colour, ui::C_BG, &fonts::Font0, top_left);
    }

    static void kilo(char *b, int n, uint32_t w)
    {
        if (w < 1000) {
            snprintf(b, n, "%lu", (unsigned long)w);
        } else if (w < 100000) {
            snprintf(b, n, "%.1fk", w / 1000.0);
        } else {
            snprintf(b, n, "%luk", (unsigned long)(w / 1000));
        }
    }

    void panel(int s)
    {
        bool both = sideDone(0) && sideDone(1);
        float L = shownLen(s);
        unsigned long moves = tour_[s].moves;
        char b[40], w[12];
        if (s == 0 && both) {
            float g = gap();
            snprintf(b, sizeof(b), "L %.*f %+.1f%%  %lu moves", L < 10 ? 3 : 2, L, g, moves); // 25 fit
            line(s, 0, b, g > 0.05f ? ui::C_WARN : ui::C_TEXT);
        } else {
            snprintf(b, sizeof(b), "L %.*f  %lu moves", L < 10 ? 3 : 2, L, moves);
            line(s, 0, b, ui::C_TEXT);
        }
        kilo(w, sizeof(w), shownWork(s));
        if (sideDone(s)) {
            snprintf(b, sizeof(b), "work %s  local opt", w);
            line(s, 1, b, ui::C_OK);
        } else if (s == 1 && shownK_) {
            snprintf(b, sizeof(b), "work %s  last %d-opt", w, shownK_);
            line(s, 1, b, ui::C_DIM);
        } else {
            snprintf(b, sizeof(b), "work %s  from %.1f", w, startLen_);
            line(s, 1, b, ui::C_DIM);
        }
        // the search in hand, when it is a long one: how much of its cost is paid
        auto &g = ui::gfx();
        int fill = replaying(s) ? (int)((cost_[s] - pend_[s]) / cost_[s] * MS) : 0;
        g.fillRect(MX[s], BAR_Y, fill, 2, C_START);
        g.fillRect(MX[s] + fill, BAR_Y, MS - fill, 2, replaying(s) ? ui::C_GRID : ui::C_BG);
    }

    // Three figures on three tubes, the point placed by size: 104, 10.4, 7.41. Tube t0 first.
    static void three(nixc::Frame &f, int t0, float v)
    {
        long n = lroundf(v * 100);
        int point = 1; // tube after which the point goes (of the three), 0: none
        if (n > 999) {
            n = lroundf(v * 10), point = 2;
        }
        if (n > 999) {
            n = lroundf(v), point = 0;
        }
        n = n > 999 ? 999 : n;
        f.digit[t0] = n / 100, f.digit[t0 + 1] = n / 10 % 10, f.digit[t0 + 2] = n % 10;
        if (point) {
            f.points |= nix::pointRight(t0 + point);
        }
    }

    void show()
    {
        nixc::Frame f = nixc::blankFrame();
        f.points = 0;
        three(f, 0, shownLen(0));
        three(f, 3, shownLen(1));
        app::show(f);
    }

    uint32_t seed_ = 1;
    int size_ = SIZE_DEFAULT;
    Tour *tour_ = nullptr; // the two sides, on the heap while the mode runs
    Lk *lk_ = nullptr;
    float credit_[2] = {};
    // the search in hand on each side: its cost, what is still to pay, whether it moved, the city
    // it started from, and the tour and its length as they were before it
    float cost_[2] = {}, pend_[2] = {};
    bool moved_[2] = {};
    int from_[2] = {};
    City (*snap_)[NMAX] = nullptr;
    float snapLen_[2] = {};
    int pendK_ = 0, shownK_ = 0; // LK's move in hand and the last one shown, as the k of k-opt
    // the last move shown, flashed for FLASH_MS
    Edge shRem_[2][MAXEDGES], shAdd_[2][MAXEDGES];
    int nShRem_[2] = {}, nShAdd_[2] = {};
    uint32_t flashMs_[2] = {};
    float startLen_ = 0;
    bool dirty_[2] = {true, true};
    uint32_t doneMs_ = 0, lastMs_ = 0, frameMs_ = 0;
    LGFX_Sprite map_;
    bool ready_ = false;
};

} // namespace

Mode &tspMode()
{
    static TspMode m;
    return m;
}
