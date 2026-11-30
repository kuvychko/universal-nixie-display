// Runs the firmware's 2-opt and LK (modes/tsp.cpp, included whole) on the PC test's city sets and
// writes each set and both results, for an exact solver to compare against. Build: build.sh.
//   dump out_dir   -> out_dir/n<N>_s<seed>.txt: "N", then N lines "x y" (double, as the firmware's floats)
//                     out_dir/results.csv: n,seed,two_opt,lk,lk_at_two_opt_done,work_two_opt,work_lk
// SPDX-License-Identifier: MIT
#include "modes/tsp.cpp"
#include <algorithm>
#include <cstdio>
#include <string>

static void nbrs()
{
    for (int a = 0; a < N; a++) {
        int idx[NMAX], m = 0;
        for (int b = 0; b < N; b++) if (b != a) idx[m++] = b;
        std::sort(idx, idx + m, [&](int u, int v) { return hypotf(X[a]-X[u],Y[a]-Y[u]) < hypotf(X[a]-X[v],Y[a]-Y[v]); });
        for (int k = 0; k < K && k < m; k++) NB[a][k] = idx[k];
    }
}
static double trueLen(const Tour &T)
{
    double s = 0;
    for (int i = 0; i < N; i++) { int a = T.t[i], b = T.t[(i + 1) % N]; s += hypot((double)X[a]-X[b], (double)Y[a]-Y[b]); }
    return s;
}
static void shuffled(City *o, uint32_t seed)
{
    for (int i = 0; i < N; i++) o[i] = i;
    Rng s(seed);
    for (int i = N - 1; i > 0; i--) { int j = s.next() % (i + 1); std::swap(o[i], o[j]); }
}
int main(int argc, char **argv)
{
    if (argc < 2) return 1;
    std::string dir = argv[1];
    FILE *csv = fopen((dir + "/results.csv").c_str(), "w");
    fprintf(csv, "n,seed,two_opt,lk,lk_at_two_opt_done,work_two_opt,work_lk\n");
    citiesAlloc();
    static Tour T[2];
    static Lk lk;
    City o[NMAX];
    for (int n : {10, 20, 30, 50, 75, 100, 150, 200, 300, 400, 500}) {
        for (int s = 1; s <= 30; s++) {
            N = n;
            Rng r(s * 7919u);
            for (int i = 0; i < NMAX; i++) { X[i] = r.uniform(); Y[i] = r.uniform(); }
            nbrs();
            shuffled(o, s);
            T[0].begin(o);
            while (!T[0].done()) { int a = T[0].pop(); twoOpt(T[0], a); }
            uint32_t w2 = T[0].work;
            T[1].begin(o);
            double atDone = trueLen(T[1]);
            while (!T[1].done()) {
                int a = T[1].pop();
                lk.from(T[1], a);
                if (T[1].work <= w2) atDone = trueLen(T[1]); // shown once paid: still within 2-opt's work
            }
            fprintf(csv, "%d,%d,%.9f,%.9f,%.9f,%u,%u\n", n, s, trueLen(T[0]), trueLen(T[1]), atDone, w2, T[1].work);
            char name[64];
            snprintf(name, sizeof(name), "/n%d_s%d.txt", n, s);
            FILE *f = fopen((dir + name).c_str(), "w");
            fprintf(f, "%d\n", n);
            for (int i = 0; i < n; i++) fprintf(f, "%.9g %.9g\n", (double)X[i], (double)Y[i]);
            fclose(f);
        }
    }
    fclose(csv);
    puts("dumped");
}
