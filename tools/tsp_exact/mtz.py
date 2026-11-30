"""The same city sets with the compact Miller-Tucker-Zemlin formulation, in HiGHS, for comparison with
the cut formulation of exact.py (Dantzig-Fulkerson-Johnson, subtour cuts added as needed).

MTZ: directed arcs x_ij (each city entered once and left once), and an order u_i for each city but
city 0, with u_i - u_j + (n - 1) x_ij <= n - 2 for i, j != 0: along any used arc the order rises,
which a cycle not through city 0 cannot do.

Per set: the LP bounds (degree constraints alone, MTZ, and DFJ with the cuts exact.py's loop adds)
as % below the optimum, and the time for MTZ to prove the optimum.

    uv run --with highspy python tools/tsp_exact/mtz.py inst_dir workers max_n [time_limit_s]
Appends to inst_dir/mtz.csv.
"""
# SPDX-License-Identifier: MIT
import csv
import math
import os
import sys
import time
from multiprocessing import Pool

from exact import components, load


def min_cut(w):
    """Stoer-Wagner: the lightest cut of the weighted graph w (n x n), and one side of it."""
    n = len(w)
    w = [row[:] for row in w]
    groups = [[v] for v in range(n)]
    alive = list(range(n))
    best, best_side = float("inf"), None
    while len(alive) > 1:
        added = [alive[0]]
        conn = {v: w[alive[0]][v] for v in alive[1:]}
        prev = alive[0]
        while conn:
            v = max(conn, key=conn.get)
            cut_of_phase = conn.pop(v)
            if not conn:
                if cut_of_phase < best:
                    best, best_side = cut_of_phase, list(groups[v])
                # merge v into prev
                groups[prev] += groups[v]
                for u in alive:
                    if u != v and u != prev:
                        w[prev][u] += w[v][u]
                        w[u][prev] = w[prev][u]
                alive.remove(v)
                break
            for u in conn:
                conn[u] += w[v][u]
            prev = v
            added.append(v)
    return best, best_side


def lp_degree_and_dfj(pts):
    import highspy
    n = len(pts)
    pairs = [(i, j) for i in range(n) for j in range(i + 1, n)]
    idx = {p: k for k, p in enumerate(pairs)}
    m = len(pairs)
    h = highspy.Highs()
    h.setOptionValue("output_flag", False)
    h.setOptionValue("threads", 1)
    h.addVars(m, [0.0] * m, [1.0] * m)
    h.changeColsCost(m, list(range(m)), [math.dist(pts[a], pts[b]) for a, b in pairs])
    for v in range(n):
        cols = [idx[(min(v, u), max(v, u))] for u in range(n) if u != v]
        h.addRow(2.0, 2.0, len(cols), cols, [1.0] * len(cols))
    h.run()
    deg = h.getInfo().objective_function_value
    while True:
        x = h.getSolution().col_value
        comps = components(n, [pairs[e] for e in range(m) if x[e] > 1e-6])
        if len(comps) == 1:  # connected: the lightest cut, if it is under 2, is a violated subtour
            w = [[0.0] * n for _ in range(n)]
            for e in range(m):
                if x[e] > 1e-9:
                    a, b = pairs[e]
                    w[a][b] = w[b][a] = x[e]
            cut, S = min_cut(w)
            if cut >= 2 - 1e-6:
                break
            comps = [S]
        for S in comps:
            cols = [idx[(a, b)] for a in S for b in S if a < b]
            h.addRow(-highspy.kHighsInf, len(S) - 1.0, len(cols), cols, [1.0] * len(cols))
        h.run()
    return deg, h.getInfo().objective_function_value


def mtz(job):
    import highspy
    n, seed, path, opt, limit = job
    pts = load(path)
    deg, dfj = lp_degree_and_dfj(pts)
    arcs = [(i, j) for i in range(n) for j in range(n) if i != j]
    aid = {a: k for k, a in enumerate(arcs)}
    m = len(arcs)
    inf = highspy.kHighsInf
    h = highspy.Highs()
    h.setOptionValue("output_flag", False)
    h.setOptionValue("threads", 1)
    h.setOptionValue("mip_rel_gap", 0.0)
    h.setOptionValue("mip_abs_gap", 1e-9)
    h.addVars(m, [0.0] * m, [1.0] * m)
    h.changeColsCost(m, list(range(m)), [math.dist(pts[i], pts[j]) for i, j in arcs])
    h.addVars(n - 1, [1.0] * (n - 1), [n - 1.0] * (n - 1))  # u_1 .. u_{n-1}, columns m ..

    def u(i):
        return m + i - 1
    for v in range(n):
        out = [aid[(v, w)] for w in range(n) if w != v]
        inn = [aid[(w, v)] for w in range(n) if w != v]
        h.addRow(1.0, 1.0, len(out), out, [1.0] * len(out))
        h.addRow(1.0, 1.0, len(inn), inn, [1.0] * len(inn))
    for i in range(1, n):
        for j in range(1, n):
            if i != j:
                h.addRow(-inf, n - 2.0, 3, [u(i), u(j), aid[(i, j)]], [1.0, -1.0, n - 1.0])
    h.run()
    mtz_lp = h.getInfo().objective_function_value
    h.changeColsIntegrality(m, list(range(m)), [highspy.HighsVarType.kInteger] * m)
    h.setOptionValue("time_limit", float(limit))
    t0 = time.time()
    h.run()
    secs = time.time() - t0
    ok = h.getModelStatus() == highspy.HighsModelStatus.kOptimal
    val = h.getInfo().objective_function_value if ok else float("nan")
    return n, seed, opt, deg, mtz_lp, dfj, val, "optimal" if ok else "timeout", secs


def main():
    d, workers, max_n = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    limit = float(sys.argv[4]) if len(sys.argv) > 4 else 600
    out = os.path.join(d, "mtz.csv")
    done = set()
    if os.path.exists(out):
        done = {(int(r["n"]), int(r["seed"])) for r in csv.DictReader(open(out))}
    else:
        open(out, "w").write("n,seed,opt,lp_degree,lp_mtz,lp_dfj,mtz_opt,status,mtz_seconds\n")
    jobs = []
    for r in csv.DictReader(open(os.path.join(d, "exact.csv"))):
        n, s = int(r["n"]), int(r["seed"])
        if r["status"] == "optimal" and n <= max_n and (n, s) not in done:
            jobs.append((n, s, os.path.join(d, f"n{n}_s{s}.txt"), float(r["opt"]), limit))
    jobs.sort()
    print(f"{len(jobs)} sets, {workers} workers", flush=True)
    with Pool(workers) as pool:
        for row in pool.imap_unordered(mtz, jobs):
            n, s, opt, deg, ml, dl, val, st, secs = row
            open(out, "a").write(f"{n},{s},{opt:.9f},{deg:.9f},{ml:.9f},{dl:.9f},{val:.9f},{st},{secs:.1f}\n")
            print(f"n={n} s={s} mtz {st} {secs:.1f}s  LP below opt: degree {100*(1-deg/opt):.1f}% "
                  f"MTZ {100*(1-ml/opt):.1f}% DFJ {100*(1-dl/opt):.2f}%", flush=True)


if __name__ == "__main__":
    main()
