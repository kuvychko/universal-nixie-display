"""Exact TSP optimum for the dumped city sets, with HiGHS: the symmetric 2-index formulation (each city
degree 2), subtour elimination added as cuts until the solution is one tour. First on the LP
relaxation (cuts from the connected components of the fractional support), then on the MIP: solve,
forbid each loop of the answer, solve again. The firmware LK tour is an upper bound, used only to
check the result.

    uv run --with highspy python tools/tsp_exact/exact.py inst_dir [workers] [max_n]

Appends to inst_dir/exact.csv: n,seed,opt,status,seconds,rounds,cuts. Already-solved sets are skipped,
so a stopped run can be resumed.
"""
# SPDX-License-Identifier: MIT
import csv
import math
import os
import sys
import time
from multiprocessing import Pool

TIME_LIMIT = 4 * 3600.0  # per city set


def load(path):
    with open(path) as f:
        n = int(f.readline())
        pts = [tuple(map(float, f.readline().split())) for _ in range(n)]
    return pts


def components(n, edges):
    parent = list(range(n))

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a
    for a, b in edges:
        ra, rb = find(a), find(b)
        if ra != rb:
            parent[ra] = rb
    comp = {}
    for v in range(n):
        comp.setdefault(find(v), []).append(v)
    return list(comp.values())


def solve(job):
    import highspy
    n, seed, path, ub_len = job
    t0 = time.time()
    pts = load(path)
    idx = {}
    cost = []
    pairs = []
    for i in range(n):
        for j in range(i + 1, n):
            idx[(i, j)] = len(pairs)
            pairs.append((i, j))
            cost.append(math.dist(pts[i], pts[j]))
    m = len(pairs)
    inf = highspy.kHighsInf
    h = highspy.Highs()
    h.setOptionValue("output_flag", False)
    h.setOptionValue("threads", 1)
    h.setOptionValue("mip_rel_gap", 0.0)
    h.setOptionValue("mip_abs_gap", 1e-9)
    h.addVars(m, [0.0] * m, [1.0] * m)
    h.changeColsCost(m, list(range(m)), cost)
    for v in range(n):
        cols = [idx[(min(v, u), max(v, u))] for u in range(n) if u != v]
        h.addRow(2.0, 2.0, len(cols), cols, [1.0] * len(cols))

    def eid(a, b):
        return idx[(a, b) if a < b else (b, a)]

    def cut(S):
        S = set(S)
        if len(S) <= n // 2:  # inside S at most |S| - 1 edges
            cols = [eid(a, b) for a in S for b in S if a < b]
            h.addRow(-inf, len(S) - 1.0, len(cols), cols, [1.0] * len(cols))
        else:  # equivalently: the complement
            T = [v for v in range(n) if v not in S]
            cols = [eid(a, b) for a in T for b in T if a < b]
            h.addRow(-inf, len(T) - 1.0, len(cols), cols, [1.0] * len(cols))

    rounds = cuts = 0
    # LP rounds
    while True:
        h.run()
        x = h.getSolution().col_value
        comps = components(n, [pairs[e] for e in range(m) if x[e] > 1e-6])
        rounds += 1
        if len(comps) == 1:
            break
        for S in comps:
            cut(S)
            cuts += 1
    # MIP rounds
    h.changeColsIntegrality(m, list(range(m)), [highspy.HighsVarType.kInteger] * m)
    status = "optimal"
    while True:
        left = TIME_LIMIT - (time.time() - t0)
        if left <= 0:
            status = "timeout"
            break
        h.setOptionValue("time_limit", left)
        h.run()
        if h.getModelStatus() != highspy.HighsModelStatus.kOptimal:
            status = "timeout"
            break
        x = h.getSolution().col_value
        chosen = [pairs[e] for e in range(m) if x[e] > 0.5]
        comps = components(n, chosen)
        rounds += 1
        if len(comps) == 1:
            break
        for S in comps:
            cut(S)
            cuts += 1
    opt = float("nan")
    if status == "optimal":
        opt = sum(math.dist(pts[a], pts[b]) for a, b in chosen)
        if len(chosen) != n or opt > ub_len + 1e-6:
            status = "check"
    return n, seed, opt, status, time.time() - t0, rounds, cuts


def main():
    d = sys.argv[1]
    workers = int(sys.argv[2]) if len(sys.argv) > 2 else 12
    max_n = int(sys.argv[3]) if len(sys.argv) > 3 else 10 ** 9
    out = os.path.join(d, "exact.csv")
    done = set()
    if os.path.exists(out):
        with open(out) as f:
            for r in csv.DictReader(f):
                done.add((int(r["n"]), int(r["seed"])))
    else:
        with open(out, "w") as f:
            f.write("n,seed,opt,status,seconds,rounds,cuts\n")
    jobs = []
    with open(os.path.join(d, "results.csv")) as f:
        for r in csv.DictReader(f):
            n, s = int(r["n"]), int(r["seed"])
            if (n, s) not in done and n <= max_n:
                jobs.append((n, s, os.path.join(d, f"n{n}_s{s}.txt"), float(r["lk"])))
    jobs.sort()
    print(f"{len(jobs)} sets to solve, {workers} workers", flush=True)
    with Pool(workers) as pool:
        for n, s, opt, status, secs, rounds, cuts in pool.imap_unordered(solve, jobs):
            with open(out, "a") as f:
                f.write(f"{n},{s},{opt:.9f},{status},{secs:.1f},{rounds},{cuts}\n")
            print(f"n={n} s={s} opt={opt:.6f} {status} {secs:.1f}s rounds={rounds} cuts={cuts}", flush=True)


if __name__ == "__main__":
    main()
