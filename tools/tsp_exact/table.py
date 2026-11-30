"""The site table: the firmware's 2-opt and LK against the exact optimum, per number of cities.

    python tools/tsp_exact/table.py inst_dir
"""
# SPDX-License-Identifier: MIT
import csv
import sys
from collections import defaultdict

d = sys.argv[1]
res = {(int(r["n"]), int(r["seed"])): r for r in csv.DictReader(open(d + "/results.csv"))}
rows = defaultdict(list)
other = defaultdict(int)
for r in csv.DictReader(open(d + "/exact.csv")):
    k = (int(r["n"]), int(r["seed"]))
    if r["status"] != "optimal":
        other[k[0]] += 1
        continue
    rows[k[0]].append((float(r["opt"]), res[k], float(r["seconds"])))

print("n   sets  2-opt   LK     LK@2opt  work x  2opt=opt LK=opt  LK<2opt  2opt<LK  mean s  max s  not proven")
for n in sorted(set(rows) | set(other)):
    v = rows[n]
    k = len(v)
    if not k:
        print(f"{n:<4}{0:>4}{'':>66}{other[n]:>8}")
        continue
    g2 = sum(max(0.0, float(r["two_opt"]) / o - 1) for o, r, _ in v) / k
    gl = sum(max(0.0, float(r["lk"]) / o - 1) for o, r, _ in v) / k
    ga = sum(float(r["lk_at_two_opt_done"]) / o - 1 for o, r, _ in v) / k
    wx = sum(int(r["work_lk"]) / int(r["work_two_opt"]) for o, r, _ in v) / k
    e2 = sum(float(r["two_opt"]) <= o * (1 + 1e-7) for o, r, _ in v)
    el = sum(float(r["lk"]) <= o * (1 + 1e-7) for o, r, _ in v)
    lw = sum(float(r["lk"]) < float(r["two_opt"]) * (1 - 1e-7) for o, r, _ in v)
    tw = sum(float(r["two_opt"]) < float(r["lk"]) * (1 - 1e-7) for o, r, _ in v)
    ms = sum(s for _, _, s in v) / k
    mx = max(s for _, _, s in v)
    print(f"{n:<4}{k:>4}  {100*g2:5.2f}% {100*gl:5.2f}% {100*ga:6.1f}%  {wx:5.1f}  {e2:>6}  {el:>6}  {lw:>7}  {tw:>7}  {ms:6.1f} {mx:6.0f}  {other[n]:>8}")
