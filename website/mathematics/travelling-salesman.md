---
description: The travelling salesman, solved twice on the same cities with the same work budget. 2-opt finishes first; Lin-Kernighan, behind at that moment, goes on to a shorter tour.
image: assets/demos/tsp.png
image_alt: "The travelling salesman demonstration's touchscreen: fifty cities on two maps, an orange 2-opt tour on the left and a blue Lin-Kernighan tour on the right, the 2-opt tour 6.1 % longer"
---

# The travelling salesman

**What is the shortest round trip through a set of cities, and what does a better search for it
cost?**

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/tsp.png">
<img src="../../assets/demos/tsp.gif" alt="The travelling salesman demonstration's touchscreen, animated, with 50 cities: both maps start from the same tangled random tour, 28.5 long. On the left, 2-opt untangles the tour one crossing at a time. On the right, Lin-Kernighan's search is replayed while its work is paid for: a yellow ring on the city it starts from, yellow trial edges growing and shrinking, and a bar filling under the map; then its first move rewires much of the tour at once, red lines for the edges it removed and green for those it added. 2-opt stops first at 6.229 after 82 moves, while Lin-Kernighan is still longer; Lin-Kernighan goes on and ends at 5.870 after 19 moves, and the left panel reads +6.1 %" width="320" height="240">
</picture>
<figcaption>Fifty cities, shown at twice the normal speed. 2-opt (left) is done first, at 6.229.
At that moment Lin-Kernighan (right) is still above 7, but it goes on to 5.870. At the end the Nixies
show <code>6.235.87</code>, and the dekatron gauge stands at 6 of 10 cathodes (the 2-opt tour is
6.1 % longer). The touchscreen, rendered on a PC from display firmware v0.5's own drawing code;
not a recording.</figcaption>
</figure>

## Try it on the display

- Choose **Travelling salesman** in the menu. It scatters cities at random and joins them in a
  random order. That tangled tour is where both methods start.
- Turn the knob to set the **number of cities**: 10, 20, 30, 50, 75, 100, 150, 200, 300, 400 or 500. The cities
  stay the same and are added to or taken away, and both methods start again.
- Touch the screen for new cities. New ones also follow eight seconds after both methods are done.
- A long push sets the speed, from a quarter to eight times normal. Both methods always get the
  same work.

## What you are seeing

- **Nixies:** the length of the 2-opt tour on tubes 1-3 and of the Lin-Kernighan tour on tubes
  4-6, three figures each. A length is measured in widths of the map, so `6.23` is a little over
  six widths.
- **Dekatron:** a gauge of how much longer the 2-opt tour is than Lin-Kernighan's, one cathode
  per percent. It stays empty while Lin-Kernighan's tour is the longer one, and it spins once when
  both methods are done.
- **Touchscreen:** the same cities on two maps, 2-opt in orange on the left and Lin-Kernighan in
  blue on the right. When a method makes a move, the edges it removed flash dark red and the edges
  it added flash green. A move appears only once its work has been paid for (see below). While
  Lin-Kernighan pays for a long search, the search is replayed on its map: the city it starts
  from is ringed in yellow, and the chain of edges it is trying at that point is drawn in yellow,
  growing as the chain goes deeper and shrinking as it backs off. Under each map:
  - the tour's length and the moves made so far;
  - the work spent (see below);
  - for Lin-Kernighan, the size of its last move ("last 5-opt"), and "local opt" once neither
    method can improve its tour;
  - for a long search, a thin yellow bar: how much of its cost has been paid.

  When both are done, the left panel shows how much longer the 2-opt tour is.

## The mathematics

A salesman must visit every city once and return home. Which order makes the trip shortest? For
n cities there are (n − 1)!/2 different round trips. With 10 cities that is 181,440, which a
computer can check one by one. With 50 it is a number with 63 digits. The problem is
**NP-hard**: no method is known that finds the shortest tour, for every set of cities, in a time
that grows only as a power of n. Most people who work on it doubt that one exists.

What works in practice is **local search**: start with any tour and keep making small changes
that shorten it, until no change of that kind helps. The result is a **local optimum**. Which
changes are allowed decides how fast the search is and how good its local optimum is.

### 2-opt: undo a crossing

Remove two edges of the tour. This leaves two paths, and there is one other way to join them back
into a single round trip, which is to reverse one of the paths. If the new pair of edges is
shorter than the old pair, keep the change. When two edges cross, this move always uncrosses
them, so a 2-opt tour never crosses itself.

The display tries each city in turn and makes the first improving 2-opt move it finds there.
2-opt is fast and simple, but it can get stuck: often no single exchange of two edges helps,
while an exchange of three or four edges at once would.

### Lin-Kernighan: a chain of exchanges

Shen Lin and Brian Kernighan (1973) let the number of edges exchanged grow as long as it pays.
Remove one edge of the tour, and the tour becomes a path with a loose end. Join the loose end to a
nearby city, then break the edge at that city that leaves a path again, so there is a new loose
end. Repeat this while the total so far still shows a gain. At each step, note how long the tour
would be if the loose end were joined back to the start. Then keep the chain up to its best point,
which may exchange 3, 5 or 20 edges at once (a **k-opt move**), and undo the rest.

Each step of the chain is itself a 2-opt reversal. Lin-Kernighan is therefore not a different kind
of move from 2-opt. It is a search over sequences of 2-opt moves in which each step need not
improve the tour, as long as the whole chain does. On a random tour, its first move often rewires
much of the tour at once: in the clip above it is a 39-opt move.

### Equal work, unequal results

Both sides get the same budget of **work**, counted as one unit for each distance computed and
one for each pair of cities swapped when a path is reversed. A Lin-Kernighan search can try many
chains and throw them away, so it costs more. The display runs each search at once, then pays
for it out of that side's budget, and shows the move only when the bill is paid. One search from
one city can cost thousands of units, which at normal speed takes seconds to pay. That is the
pause you see on the right, and the replay shows what the search was doing.

How good are the tours? The firmware's own code was compiled on a PC and run on 30 random sets of
cities for each size. Each set was then solved exactly (see
[the exact answer](#the-exact-answer) below), so every tour can be measured against the true
shortest one. On average the tours ended this far above it:

| Cities | 10 | 20 | 50 | 100 | 200 | 500 |
|---|---|---|---|---|---|---|
| 2-opt | 0.3 % | 2.3 % | 6.0 % | 7.1 % | 8.2 % | 11.5 % |
| Lin-Kernighan | 0.0 % | 0.0 % | 0.5 % | 1.0 % | 1.3 % | 1.5 % |
| Sets where 2-opt found the shortest tour | 25 of 30 | 8 | 0 | 0 | 0 | 0 |
| Sets where Lin-Kernighan found it | 30 of 30 | 29 | 18 | 2 | 0 | 0 |
| Lin-Kernighan's work, as a multiple of 2-opt's | 6 | 6 | 8 | 8 | 7 | 5 |
| Lin-Kernighan at the moment 2-opt is done | 21 % | 30 % | 33 % | 26 % | 25 % | 27 % |

So with an equal budget 2-opt finishes first, and at that moment it is ahead: Lin-Kernighan is
still a quarter to a third above the shortest tour. Given five to eight times the work,
Lin-Kernighan goes on to a tour within about 1.5 % of it. Which method is better depends on
whether you have the time.

![Dot chart: for each number of cities from 10 to 500, one orange dot per set of cities for 2-opt and one blue dot for Lin-Kernighan, at how far its tour ended above the proven shortest tour. The 2-opt dots rise and spread with more cities, from near 0 % at 10 cities to between 7.5 % and 24 % at 500, with a mean of 11.5 %. The Lin-Kernighan dots stay low, all under 4.1 % and above 50 cities under 2.8 %, with a mean of 1.5 % at 500 cities. Below the chart, the number of sets that ended exactly on the shortest tour: for 2-opt 25, 8 and 4 at 10, 20 and 30 cities and none beyond; for Lin-Kernighan 30, 29, 22, 18, 16, 2 and 1 up to 150 cities and none beyond.](../assets/tsp-optimum-gap.svg){ .figure-plate }

*Every set of cities, not only the averages. 2-opt's result depends a great deal on the set: with
100 cities one tour ended 0.5 % above the shortest and another 21 %. Lin-Kernighan's spread is much
narrower. Two sets are missing: one of 400 cities, which the exact solver did not finish in four
hours, and one of 500, for which no exact result was recorded.*

The more cities, the more Lin-Kernighan's extra work pays. Measured against each other, as the
dekatron does, the 2-opt tour ended longer than Lin-Kernighan's by 5.5 % on average with 50
cities, 6.8 % with 200, 8.2 % with 300, 9.7 % with 400 and 10.0 % with 500. In all 330 sets, 2-opt
ended with the shorter tour only three times, once each with 20, 30 and 100 cities. A run with 500
cities takes Lin-Kernighan about 50 seconds at normal speed.

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/tsp-200.png">
<img src="../../assets/demos/tsp-200.gif" alt="The travelling salesman demonstration's touchscreen, animated, with 200 cities: both maps start from the same dense random tangle. 2-opt on the left makes hundreds of small moves and is done at 11.58 after 435 moves; Lin-Kernighan on the right makes 61 larger moves and ends at 10.75; the left panel reads +7.8 %" width="320" height="240">
</picture>
<figcaption>Two hundred cities, shown at four times the normal speed. 2-opt ends at 11.58 after
435 moves and Lin-Kernighan at 10.75 after 61, so the 2-opt tour is 7.8 % longer. The Nixies end
on <code>11.610.7</code>. Rendered on a PC from display firmware v0.5's own drawing code; not a
recording.</figcaption>
</figure>

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/tsp-500.png">
<img src="../../assets/demos/tsp-500.gif" alt="The travelling salesman demonstration's touchscreen, animated, with 500 cities packed into each map: both start from the same random tangle. 2-opt on the left untangles it in over a thousand small moves and is done at 18.07; Lin-Kernighan on the right replays its long searches, makes 178 larger moves and ends at 16.97 after about ten times the work; the left panel reads +6.4 %" width="320" height="240">
</picture>
<figcaption>Five hundred cities, shown at eight times the normal speed. 2-opt ends at 18.07 after
1,061 moves and Lin-Kernighan at 16.97 after 178, with 699 k units of work against 71 k: the
2-opt tour is 6.4 % longer. The Nixies end on <code>18.117.0</code>. Rendered on a PC from display
firmware v0.5's own drawing code; not a recording.</figcaption>
</figure>

!!! note "One run is not a statistic"
    With 10 cities the two methods often find the same tour. Lin-Kernighan found the shortest
    possible tour for all 30 sets of 10 cities, and 2-opt for 25. With more cities the gap grows,
    but each set of cities is different, so try several.

### The exact answer

To know how far a tour is from the shortest, the shortest tour has to be found, and proven to be
the shortest. Trying every tour is hopeless beyond about 15 cities. What works is **integer
programming**: write the problem as a sum to make as small as possible, subject to linear
constraints, with variables that can only be 0 or 1, and hand it to a solver. The solver here is
[HiGHS](https://highs.dev), which is open source.

Writing the travelling salesman this way is less simple than it looks. Give each pair of cities a
variable x: 1 if the tour uses the road between them, 0 if not. The length of the tour is the
sum of each road's length times its x. Every city must have exactly two roads, so at each city the
x of its roads add up to 2. But that is not enough. Two or three separate loops also give every
city two roads, and they are usually shorter than a single round trip, so that is what the solver
returns. The hard part is to forbid these **subtours** with linear constraints. There are two
classic ways.

- **Dantzig, Fulkerson and Johnson (1954)** say it directly. A group of k cities may use at most
  k − 1 roads among themselves, because k roads inside the group would close a loop. Every group
  needs its own constraint, and n cities have 2ⁿ groups: for 50 cities, about 10¹⁵. That is far
  too many to write down, so the solver starts without them. It solves, looks at the answer, adds
  the constraint for each loop it finds, and solves again. Only a few hundred are ever needed: for
  500 cities, between 130 and 262.
- **Miller, Tucker and Zemlin (1960)** give the tour a direction and number its stops. The tour starts from
  city 1, and every other city gets an order number u, its place in the tour. If the tour goes from
  city i to city j, then u<sub>j</sub> must be at least u<sub>i</sub> + 1. Round a loop that
  misses city 1, the order numbers would have to rise all the way round and arrive back where they
  started, which is impossible. This needs only about n² constraints, written once.

Both describe exactly the same tours, and on every set of cities tried they gave the same answer.
What differs is how hard the solver must work to prove it. A solver leans on the
**relaxation**: the same problem with each x allowed to be any fraction from 0 to 1, which is quick
to solve. Its answer is a lower bound, since no tour can be shorter. The closer that bound is to
the shortest tour, the less the solver must search. With fractions allowed, Miller–Tucker–Zemlin's
order numbers hardly constrain anything: its bound is worse even than that of "two roads per city"
alone. On the same sets of cities, HiGHS on one core of a PC:

| Cities | 10 | 20 | 30 | 50 |
|---|---|---|---|---|
| Relaxation, below the shortest tour: two roads per city alone | 3.6 % | 5.2 % | 7.8 % | 7.7 % |
| Relaxation: Miller–Tucker–Zemlin | 17.5 % | 19.8 % | 21.2 % | 20.5 % |
| Relaxation: Dantzig–Fulkerson–Johnson, all its constraints | 0.0 % | 0.2 % | 0.6 % | 0.7 % |
| Time to prove the shortest tour, median: Miller–Tucker–Zemlin | 0.4 s | 7 s | 36 s | over 5.8 min |
| Time to prove it: Dantzig–Fulkerson–Johnson | 0.1 s | 0.1 s | 0.2 s | 0.7 s |

With 50 cities, Miller–Tucker–Zemlin did not finish 9 of the 30 sets within 15 minutes; counting
those at the 15-minute limit gives a median of 5.8 minutes, so the true median is longer.
Dantzig–Fulkerson–Johnson proved the shortest tour for every set up to 300 cities, and for all but
two of the 60 sets of 400 and 500 (one timed out at four hours; for one, no result was recorded); a set of 500 cities took 40 minutes (median). The record exact
solvers, such as Concorde, build on the same idea, with many more kinds of constraint added as they
are needed, and have proven the shortest tour through tens of thousands of cities.

## Things to explore

- Start with 10 cities. The two tours are often identical, and the dekatron stays dark. Then turn
  up to 500, and speed it up with a long push.
- Watch the first moves on the right. Lin-Kernighan's first search on a tangled tour is long:
  the replay shows it trying chain after chain, and then one move exchanges dozens of edges at
  once.
- Watch the dekatron: it fills while the 2-opt tour is the longer one. With 50 cities it usually
  stays dark until Lin-Kernighan overtakes. With 200 the lead can change hands a few times early
  on.
- Compare the move counts at the end. 2-opt makes many small moves and Lin-Kernighan a few large
  ones.

## Under the hood

The cities are uniform at random in the unit square, from one random seed, so changing their
number keeps the same cities. Each city has a list of its 8 nearest neighbours, and both methods
look only at those. Each method keeps a queue of cities to search from. A city leaves the queue
when nothing improves from it, and the ends of every edge a move changes go back on (Bentley's
"don't-look bits"). The tour is held as an array, and a reversal turns round whichever side of the
tour is shorter.

Lin-Kernighan follows the form described by David Johnson and Lyle McGeoch. The first two steps
of a chain try up to 5 candidates each, and deeper steps only the most promising one, up to 50
steps. An edge that the chain has added is never removed again. Each side gets 0.016 × (number
of cities) units of work per millisecond at normal speed, so up to 200 cities a run takes about
as long for any number of them; beyond that, the work per city grows and runs get longer. The firmware's own code was also compiled on a PC and checked: on a 6 × 6 grid
of cities, from 20 random starting tours, Lin-Kernighan found the shortest tour 18 times and
2-opt twice; on 40 cities round a circle, both always found it. Source:
[`modes/tsp.cpp`](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/src/modes/tsp.cpp).
The comparison with the exact answer, both formulations and all the results:
[`tools/tsp_exact`](https://github.com/kuvychko/universal-nixie-display/tree/main/tools/tsp_exact).
