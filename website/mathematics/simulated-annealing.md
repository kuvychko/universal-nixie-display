---
description: Simulated annealing on a landscape of hills and wells. Cool it well and the walker finds the deepest well; quench it and it freezes, keep it too hot and it never settles.
image: assets/demos/anneal.png
image_alt: "The simulated annealing demonstration's touchscreen: a heat map of wells and hills with contour lines, the walker resting in the deepest well, ringed in blue, labelled found the global min"
---

# Simulated annealing

**How can a search that sometimes goes the wrong way find the lowest point that a search going
only downhill misses, and how can it still fail?**

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/anneal.png">
<img src="../../assets/demos/anneal.gif" alt="The annealing demonstration's touchscreen, animated, in the good regime: a heat map, orange plateau with darker wells ringed by contour lines; the white walker starts in a small well near the bottom right, leaps across the map while hot, leaving a grey trail and red dots for refused steps, and settles into the deepest well at the left as the temperature trace falls; a blue ring appears there and the panel reads found the global min" width="320" height="240">
</picture>
<figcaption>The good regime (T from 0.3 to 0.001 in 10 s), shown at twice the normal speed. The walker
starts outside the deepest well's basin, climbs out and settles in it. At the end the Nixies show
<code>.001.000</code>: T = 0.001, E = 0.000. The touchscreen, rendered on a PC from display firmware
v0.4's own drawing code; not a recording.</figcaption>
</figure>

!!! warning "Not yet on the display"
    This demonstration is new in display firmware v0.4. It builds, and it runs in the PC renderer
    that drew these pictures, but this version has not yet been run on the assembled display.

## Try it on the display

- Choose **Annealing** in the menu. It draws a random landscape and starts the walker somewhere
  outside the deepest well's basin, so that going only downhill cannot succeed.
- Turn the knob to choose the **regime**. Each starts again on the same landscape, from the same
  point:

  | Regime | Temperature | Length | What usually happens |
  |---|---|---|---|
  | quench | 0.01 → 0.001 | 1 s | frozen in a nearby well |
  | good | 0.3 → 0.001 | 10 s | finds the deepest well |
  | slow | 0.3 → 0.001 | 30 s | finds the deepest well |
  | too hot | 0.3 → 0.2 | 10 s | never settles |

- Touch the screen for a new landscape. A new one also follows six seconds after each run ends.
- A long push sets the speed, from a quarter to eight times the normal 500 steps a second.

## What you are seeing

- **Nixies:** the temperature T on tubes 1-3 (`.300` falling to `.001`) and the walker's energy
  E on tubes 4-6, from 0 at the lowest point to 1 at the highest.
- **Dekatron:** a gauge of the temperature on a log scale: a full ring at 0.3, empty at 0.001.
  In the too-hot regime it barely moves.
- **Touchscreen:**
  - the landscape as a heat map, dark low and bright high, with ten contour bands;
  - the walker in white, with a trail of its recent steps;
  - a red dot for the latest step it refused, and a green cross at the lowest point it has found
    so far;
  - a blue line when it jumps back to that best point;
  - at the end, the true lowest point ringed in blue, and the verdict: "found the global min",
    "frozen in a local min" or "too hot: never settled".

  At the right are the temperature against time on a log scale, and the spread of E in each
  moment of the run. Below them are the share of the last 100 proposals that were accepted, the
  number of uphill steps taken, and the number of returns to the best point.

## The mathematics

The task is to find the lowest point of a function with many valleys. The obvious method,
**greedy descent**, takes any step that goes down and refuses any that goes up. It ends in the
bottom of whichever valley it started in: a **local minimum**, not necessarily the **global**
one.

**Simulated annealing** (Kirkpatrick, Gelatt and Vecchi, 1983) also accepts some uphill steps.
At each step it proposes a small random move, which changes the energy by ΔE:
- if ΔE ≤ 0 (downhill), it always takes it;
- if ΔE > 0 (uphill), it takes it with probability **exp(−ΔE / T)**.

This is the **Metropolis rule** (1953), first used to simulate atoms in thermal equilibrium at
temperature T. At high T almost every move is accepted, and the walker wanders over hills and
wells alike. At low T uphill moves become rare, and the method turns into greedy descent. In
between, the walker spends more of its time in deep wells than shallow ones, because climbing out
of a deep well needs a larger ΔE.

The name comes from metallurgy. Cool a metal slowly (**anneal** it) and its atoms have time to
settle into an ordered, low-energy crystal. Cool it suddenly (**quench** it) and they freeze
wherever they are. Here the temperature falls geometrically, T = T₀ (T₁/T₀)^(t / length), so
each second takes off the same fraction.

### Two ways to fail

**Too cold, too soon.** The quench drops the walker straight into the cold. It can only go
downhill, so it slides into the nearest well and stays.

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/anneal-quench.png">
<img src="../../assets/demos/anneal-quench.gif" alt="The same landscape and starting point on the touchscreen, animated, quenched: the walker sits in a small well near the bottom right of the map and jitters there; the temperature trace starts low and falls; at the end the blue ring marks the deeper well at the left and the panel reads frozen in a local min, E = 0.482" width="320" height="240">
</picture>
<figcaption>The same landscape and starting point, quenched (T from 0.01 to 0.001 in 1 s), shown at
a quarter speed. The walker freezes in the well beside its start. The Nixies end on
<code>.001.482</code>. Rendered on a PC from display firmware v0.4's own drawing code; not a
recording.</figcaption>
</figure>

**Never cold enough.** In the too-hot regime the walker crosses the whole map, and it may well
pass through the deepest well, but nothing makes it stay. Where it ends is luck.

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/anneal-hot.png">
<img src="../../assets/demos/anneal-hot.gif" alt="The same landscape and starting point on the touchscreen, animated, too hot: the walker leaps all over the map, its E trace a dense band from top to bottom; blue lines show it jumping back to the best point, which is in the deepest well, but it leaves again at once; at the end it is in a shallow well at the top left, and the panel reads too hot: never settled, while the green best-so-far cross sits inside the blue ring of the deepest well" width="320" height="240">
</picture>
<figcaption>The same landscape and start, too hot (T from 0.3 to 0.2 in 10 s), shown at twice the
normal speed. It passed through the deepest well, as the green cross shows, but ended in another.
The Nixies end on <code>.200.486</code>. Rendered on a PC from display firmware v0.4's own drawing
code; not a recording.</figcaption>
</figure>

### Remembering the best point

A walker can find the deepest well and then wander out of it again. So, in the second half of
the schedule, every twentieth of the way through, the display sends the walker back to the best
point it has seen if it has drifted somewhere worse. At the end it **polishes** where it is with
200 small downhill-only steps. The run is judged by where the walker *ends*, not by the best
point it saw on the way. Judged by the best point seen, the too-hot regime would nearly always
"succeed", because a hot walk that remembers is just a random search, and on a small map a
random search eventually steps on the answer.

How slow is slow enough? With a slow enough schedule (logarithmic in time), annealing is
certain to find the global minimum in the limit, but that limit is impractically long. Real uses
trade certainty for time. In a model of this demonstration run on a PC over 30 random
landscapes per regime, the walker ended in the deepest well this often:

| Regime | Found |
|---|---|
| quench | 3 of 30 |
| good | 29 of 30 |
| good, without the returns to the best point | 22 of 30 |
| slow | 30 of 30 |
| too hot | 8 of 30 |

!!! note "One run is not a statistic"
    Each run is random. A quench can be lucky and a good schedule unlucky, so try several
    landscapes before drawing a conclusion.

## Things to explore

- On one landscape, try all four regimes. Watch where each one ends, and the green cross: in the
  too-hot regime it often marks the deepest well that the walker passed through and then left.
- Watch the acceptance rate. While hot, nearly every step is taken; near the end of a good run,
  almost none are. The interesting work happens in between.
- Watch the blue jumps back to the best point in the good regime, and how in the too-hot regime
  the walker leaves again at once.
- Watch the dekatron: in the good regime the walker settles into its final well long before the
  ring is empty.

## Under the hood

The landscape is a weak bowl plus eight Gaussian wells of similar depth and two hills, normalised
so E runs from 0 to 1 over the map. The true lowest point is found by evaluating every pixel of
the heat map, and the start is chosen so that steepest descent over the pixels from it does not
end there. Steps are Gaussian, about 0.015 + 0.12 √T of the map's width in each direction, and
reflect at the edges. A run counts as found when the end point is within 0.01 of the lowest
energy. Each landscape comes from one random seed, so the same landscape and starting point can
be run again in another regime. Source:
[`modes/anneal.cpp`](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/src/modes/anneal.cpp).
