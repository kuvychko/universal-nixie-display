# Exact optimum for the travelling-salesman demo

These tools measure the display's 2-opt and Lin-Kernighan (`firmware/display/src/modes/tsp.cpp`)
against the proven optimum. They also compare two integer-programming formulations of the
travelling salesman. The results are on the site page
`website/mathematics/travelling-salesman.md`, in the firmware README ("TSP numerics") and in the
header comment of `tsp.cpp`.

| File | What it does |
|---|---|
| `dump.cpp`, `build.sh` | The firmware's own `tsp.cpp`, compiled on the PC. Runs 2-opt and LK on 30 random sets of cities for each N (10 to 500, the same seeds as the firmware test) and writes each set and both results |
| `exact.py` | The proven optimum of each set, with HiGHS: Dantzig–Fulkerson–Johnson (one 0/1 variable per pair of cities, degree 2 at each city). Subtour constraints are added as needed: first on the LP relaxation, then solve, forbid each loop of the answer, solve again. 4 h per set |
| `mtz.py` | The same sets with Miller–Tucker–Zemlin (directed arcs, order variables) for comparison. Also computes three LP bounds: degree constraints alone, MTZ, and DFJ with every violated subtour constraint (min-cut separation) |
| `table.py`, `figure.py` | The summary table, and the site figure `website/assets/tsp-optimum-gap.svg` |
| `results/` | `results.csv` (2-opt, LK, work), `exact.csv` (optimum, status, time, cuts) and `mtz.csv`, from the run of 2026-11-29/30 |

## Running it

```sh
bash tools/tft_render/build.sh             # once, for the LovyanGFX library
bash tools/tsp_exact/build.sh
tools/tsp_exact/build/dump inst            # 330 city sets and results.csv
uv run --with highspy python tools/tsp_exact/exact.py inst 12 200    # workers, largest N
uv run --with highspy python tools/tsp_exact/exact.py inst 5 500     # resumes; skips sets done
uv run --with highspy python tools/tsp_exact/mtz.py inst 6 50 900    # workers, largest N, s per set
python tools/tsp_exact/table.py inst
python tools/tsp_exact/figure.py inst website/assets/tsp-optimum-gap.svg
```

`dump` is deterministic: a rebuild reproduces `results/results.csv` byte for byte. HiGHS runs
single-threaded per set, with one set per worker process.

## Results (HiGHS 1.16, one core per set)

- **DFJ** proved the optimum for 328 of 330 sets. One set of 400 cities (seed 26) was not proven
  within 4 h, and one set of 500 cities (seed 3) has no row in `exact.csv`: no result was
  recorded for it. Median time: under 1 s up to 50 cities, 59 s at 200, 10 min at 300, 19 min at 400
  and 40 min at 500 (longest 2.4 h). At 500 cities, 130 to 262 subtour constraints were needed.
- **MTZ** found the same optimum wherever it finished. Within 15 minutes it proved 30 of 30 sets at
  10 and 20 cities, 29 of 30 at 30 and 21 of 30 at 50. Median time: 0.4 s, 7 s, 36 s, and at 50 at
  least 5.8 min (the nine sets not proven counted at the 15-minute limit, so the true median is
  longer). For one set of 50 (seed 10), the worker never returned a result, so it is counted as not
  proven.
- **LP bound below the optimum**, mean, for N = 10, 20, 30 and 50:
  - degree constraints alone: 3.6, 5.2, 7.8 and 7.7 %;
  - MTZ: 17.5, 19.8, 21.2 and 20.5 %;
  - DFJ with all subtour constraints: 0.00, 0.25, 0.62 and 0.71 %.

So MTZ is compact (about n² constraints), but its relaxation is weaker than the degree
constraints alone, and the solver has to branch its way to the answer. DFJ has 2ⁿ constraints in
principle, but only a few hundred are ever needed, and its relaxation is within 1 % of the optimum.
For a constraint-programming solver, OR-tools CP-SAT has `AddCircuit`, which handles subtours
inside the solver and needs neither formulation.
