"""The site figure: each city set's 2-opt and Lin-Kernighan tour, as % above the proven optimum, by
number of cities. A static SVG on a white plate, as the site's other figures.

    python tools/tsp_exact/figure.py inst_dir out.svg
"""
# SPDX-License-Identifier: MIT
import csv
import math
import sys
from collections import defaultdict

C2, CL = "#e0700b", "#1f6fd1"  # 2-opt, Lin-Kernighan (the display's orange and blue, for white)
INK, INK2, GRID = "#222", "#555", "#e4e4e4"
W, H = 680, 400
L, R, T, B = 74, 14, 44, 70
R_DOT = 3.2


def load(d):
    res = {(int(r["n"]), int(r["seed"])): r for r in csv.DictReader(open(d + "/results.csv"))}
    data = defaultdict(lambda: ([], []))
    for r in csv.DictReader(open(d + "/exact.csv")):
        if r["status"] != "optimal":
            continue
        k = (int(r["n"]), int(r["seed"]))
        o = float(r["opt"])
        two, lk = data[k[0]]
        two.append(max(0.0, float(res[k]["two_opt"]) / o - 1) * 100)
        lk.append(max(0.0, float(res[k]["lk"]) / o - 1) * 100)
    return dict(sorted(data.items()))


def swarm(values, cx, half, y):
    """Dots in value order, each at the free offset nearest the strip's centre (a beeswarm); where
    the strip is full, the least-crowded place."""
    placed = []
    out = []
    step = R_DOT * 1.1
    for v in sorted(values):
        py = y(v)
        best, best_hits = cx, None
        k = 0
        while True:
            for off in ([0] if k == 0 else [k * step, -k * step]):
                px = cx + off
                hits = sum(1 for qx, qy in placed if (qx - px) ** 2 + (qy - py) ** 2 < (2 * R_DOT + 0.6) ** 2)
                if hits == 0:
                    best, best_hits = px, 0
                    break
                if best_hits is None or hits < best_hits:
                    best, best_hits = px, hits
            if best_hits == 0 or (k + 1) * step > half - R_DOT:
                break
            k += 1
        placed.append((best, py))
        out.append((best, py, v))
    return out


def main():
    d, path = sys.argv[1], sys.argv[2]
    data = load(d)
    ns = list(data)
    top = max(max(a + b) for a, b in data.values())
    ymax = 4 * math.ceil(top / 4 + 0.01)
    pw, ph = W - L - R, H - T - B

    def y(v):
        return T + ph * (1 - v / ymax)
    band = pw / len(ns)
    s = []
    a = s.append
    a(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" '
      f'font-family="system-ui, sans-serif" font-size="13">')
    a("<title>Each city set's 2-opt and Lin-Kernighan tour, as a percentage above the proven optimum, "
      "for each number of cities</title>")
    a(f'<rect width="{W}" height="{H}" fill="#fff"/>')
    # grid and y axis
    for g in range(0, ymax + 1, 4):
        yy = y(g)
        a(f'<path d="M{L} {yy:.1f}H{W - R}" stroke="{GRID if g else "#bbb"}" stroke-width="1"/>')
        a(f'<text x="{L - 8}" y="{yy + 4:.1f}" text-anchor="end" fill="{INK2}">{g} %</text>')
    a(f'<text transform="translate(16 {T + ph / 2:.0f}) rotate(-90)" text-anchor="middle" fill="{INK2}">'
      'above the optimum</text>')
    # the strips
    for i, n in enumerate(ns):
        two, lk = data[n]
        cx = L + band * (i + 0.5)
        half = band / 4 - 1
        for vals, c, col in ((two, cx - band / 4, C2), (lk, cx + band / 4, CL)):
            for px, py, v in swarm(vals, c, half, y):
                a(f'<circle cx="{px:.1f}" cy="{py:.1f}" r="{R_DOT}" fill="{col}" fill-opacity="0.85" '
                  f'stroke="#fff" stroke-width="0.8"/>')
            m = sum(vals) / len(vals)
            a(f'<path d="M{c - half:.1f} {y(m):.1f}H{c + half:.1f}" stroke="{INK}" stroke-width="2" '
              'stroke-linecap="round"/>')
        a(f'<text x="{cx:.1f}" y="{T + ph + 18}" text-anchor="middle" fill="{INK}">{n}</text>')
        o2 = sum(v < 1e-5 for v in two)
        ol = sum(v < 1e-5 for v in lk)
        a(f'<text x="{cx - band / 4:.1f}" y="{T + ph + 36}" text-anchor="middle" font-size="11" '
          f'fill="{INK2}">{o2}</text>')
        a(f'<text x="{cx + band / 4:.1f}" y="{T + ph + 36}" text-anchor="middle" font-size="11" '
          f'fill="{INK2}">{ol}</text>')
    a(f'<text x="{L - 8}" y="{T + ph + 18}" text-anchor="end" fill="{INK2}">cities</text>')
    a(f'<text x="{L - 8}" y="{T + ph + 36}" text-anchor="end" font-size="11" fill="{INK2}">optimal</text>')
    a(f'<text x="{L + pw / 2:.0f}" y="{H - 10}" text-anchor="middle" font-size="11" fill="{INK2}">'
      'Each dot is one set of random cities, 30 per size. "optimal": how many sets ended on the optimum.</text>')
    # legend
    lx = L
    for label, col in (("2-opt", C2), ("Lin-Kernighan", CL)):
        a(f'<circle cx="{lx + 5}" cy="{T - 22}" r="{R_DOT + 0.8}" fill="{col}"/>')
        a(f'<text x="{lx + 14}" y="{T - 18}" fill="{INK}">{label}</text>')
        lx += 14 + 7 * len(label) + 22
    a(f'<path d="M{lx} {T - 22}H{lx + 18}" stroke="{INK}" stroke-width="2" stroke-linecap="round"/>')
    a(f'<text x="{lx + 24}" y="{T - 18}" fill="{INK}">mean</text>')
    a("</svg>")
    open(path, "w", encoding="utf-8", newline="\n").write("\n".join(s) + "\n")
    print("wrote", path, "sizes", ns)


if __name__ == "__main__":
    main()
