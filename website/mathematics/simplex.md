---
description: The simplex method walks from corner to corner of a polygon or polyhedron, uphill all the way, to the best point. Six problems, including the Klee-Minty cube.
image: assets/demos/simplex.png
image_alt: "The simplex demonstration's touchscreen: a feasible polygon with uneven edges, the path from the origin along its boundary to the optimum, ringed in green"
---

# The simplex method

**How do you find the best point in a region bounded by dozens of straight lines without
checking them all?**

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/simplex.png">
<img src="../../assets/demos/simplex.gif" alt="The simplex demonstration's touchscreen, animated: a navy polygon bounded by the two axes and a chain of uneven edges, each constraint's whole line drawn faintly; a white point starts at the origin, slides along the bottom edge to the corner at x = 10, then climbs corner by corner up the chain, leaving an orange path, while an amber level line moves with it; after five pivots it stops at z = 72.88 and is ringed in green, labelled optimal" width="320" height="240">
</picture>
<figcaption>Problem 2, "long walk": maximise 5x + 4y over a polygon whose right side is a chain of
uneven edges. Five pivots from the origin to the optimum. At the end the Nixies show
<code>0572.88</code>: pivot 5, z = 72.88. The touchscreen, rendered on a PC from display firmware v0.4's own drawing
code; not a recording.</figcaption>
</figure>

!!! warning "Not yet on the display"
    This demonstration is new in display firmware v0.4. It builds, and it runs in the PC renderer
    that drew these pictures, but it has not yet been run on the assembled display.

## Try it on the display

- Choose **Simplex method** in the menu. It starts with problem 1 and replays its walk, holding
  three seconds at the end.
- Turn the knob to step through the six problems.
- Touch the screen to pause. While paused, each touch makes one pivot; a touch on the header
  line resumes.
- A long push sets the speed, from a quarter to eight times the normal pace of about two seconds
  a pivot.

## What you are seeing

- **Nixies:** the pivot number on tubes 1-2 and the value of the objective z on tubes 3-6, with
  the decimal point placed to suit the problem, as in `0572.88` or `07125.0`.
- **Dekatron:** a gauge of z against the best value, filling as the walk climbs. It spins once
  when the optimum is reached, and four times when the problem turns out to be unbounded.
- **Touchscreen:** the problem number and name at the top. Beside the picture, the pivot, the
  variable that **enters** and the one that **leaves**, z, the point x, and the verdict:
  optimal, degenerate pivot or unbounded.
  - With **two variables**: the feasible region in navy, every constraint's whole line drawn
    faintly (so you can see where three of them meet), the direction c of improvement as a
    blue arrow, the **level line** c·x = z through the point in amber, and the path walked in
    orange.
  - With **three variables**: the edges of the solid, with **height = z**, so the walk always
    climbs up the picture and the level plane is seen edge-on as a horizontal line. Each axis is
    stretched to fill the picture. Before each pivot the view turns about the vertical, so the
    edge about to be walked lies across the screen.

## The six problems

| | Problem | Variables | Pivots | What it shows |
|---|---|---|---|---|
| 1 | plain | 2 | 2 | a hexagon: along one edge, then up the next |
| 2 | long walk | 2 | 5 | a chain of uneven edges; the walk climbs five corners of it |
| 3 | degenerate | 2 | 4 | three lines meet at one corner on the way; there the third pivot changes the basis but not the point |
| 4 | Klee-Minty cube | 3 | 7 | a squashed cube on which this rule visits all 8 corners |
| 5 | polytope | 3 | 3 | a solid with 14 corners, crossed in three pivots |
| 6 | unbounded | 2 | 2 | then no limit: z can grow without end |

All six were checked on a PC against a standard solver (scipy's `linprog`) and against a
brute-force search of every corner, in exact arithmetic.

## The mathematics

A **linear programme** asks for the largest value of a linear function, the **objective**
c·x = c₁x₁ + c₂x₂ + …, over the points x that satisfy a list of linear inequalities A x ≤ b, with
every xᵢ ≥ 0. Each inequality cuts space in half with a straight line (in two variables) or a
plane (in three); the points that satisfy all of them form a convex polygon or polyhedron, the
**feasible region**.

The level sets c·x = z are parallel lines (or planes). Sliding one across the region in the
direction of c, the last point it touches is the optimum, and if the region is bounded that last
contact always includes a **corner**. So the search can be restricted to corners. But a region
cut by m inequalities in n variables can have a great many corners.

George Dantzig's **simplex method** (1947) does not visit them all. From a corner it looks along
the edges leaving it, picks one along which z increases, and slides to the corner at its far end.
It repeats until no edge goes uphill. Because the region is convex, a corner with no uphill edge
is the optimum.

In the arithmetic, each corner is a **basis**: a choice of n of the constraints to hold as
equalities. A **pivot** swaps one of them for another. The **reduced costs** say how fast z
would change along each edge, so the method enters the variable with the most negative reduced
cost (Dantzig's rule) and finds the leaving one by the **ratio test**: whichever constraint
becomes tight first as the point moves. If none does, the edge runs on forever and z has no
maximum: the problem is **unbounded** (problem 6).

### Degenerate corners

At an ordinary corner of a polygon exactly two lines meet. If three or more pass through the
same point (problem 3), there is more than one basis for that corner, and a pivot can swap
between them without moving: a **degenerate pivot**. In problem 3 the lines x = 8, 3x + y = 27
and 5x + y = 43 all pass through (8, 3), the last one only touching the region there. The walk
reaches that corner, spends its third pivot there without moving, and then goes on to (7, 6). In unlucky cases the method could swap
round forever. The display breaks ties by the lowest index (**Bland's rule**, 1977), which
guarantees that cannot happen.

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/simplex-degenerate.png">
<img src="../../assets/demos/simplex-degenerate.gif" alt="The degenerate problem on the touchscreen, animated: a navy polygon with three faint lines crossing at one of its corners; the white point runs along the bottom to x = 8, climbs to the corner where the three lines meet, stays there for one pivot while the panel reads degenerate pivot, then climbs on to the optimum at (7, 6), z = 46" width="320" height="240">
</picture>
<figcaption>Problem 3 at its third pivot: the point stays at (8, 3), where three lines meet, while
s1 enters the basis and s3 leaves it. The Nixies show <code>0341.00</code>. Rendered on a PC from
display firmware v0.4's own drawing code; not a recording.</figcaption>
</figure>

### The Klee-Minty cube

How many pivots can the method take? Victor Klee and George Minty (1972) built a family of
squashed cubes on which Dantzig's rule visits every corner: 2ⁿ for n variables. Problem 4 is the
three-variable member,

> maximise 4x₁ + 2x₂ + x₃ subject to x₁ ≤ 5, 4x₁ + x₂ ≤ 25, 8x₁ + 4x₂ + x₃ ≤ 125,

and the walk takes 7 pivots through all 8 corners, z rising 0, 20, 30, 50, 75, 95, 105, 125.

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/simplex-klee-minty.png">
<img src="../../assets/demos/simplex-klee-minty.gif" alt="The Klee-Minty cube on the touchscreen, animated: a squashed cube drawn as blue edges, height standing for z; before each pivot the cube turns about the vertical, then the white point climbs one edge, leaving an orange path; it zigzags through all eight corners and stops at the top, ringed in green, z = 125 after pivot 7 of 7" width="320" height="240">
</picture>
<figcaption>Problem 4, the Klee-Minty cube, at twice the normal speed: 7 pivots, all 8 corners. The
Nixies end on <code>07125.0</code>. Rendered on a PC from display firmware v0.4's own drawing code;
not a recording.</figcaption>
</figure>

With fifty variables, the same construction would take more than 10¹⁵ pivots. Yet on the
problems that arise in practice the simplex method is fast, usually needing a small multiple of
the number of constraints. Explaining that gap occupied researchers for decades. Methods with a
guaranteed polynomial running time were found later: the ellipsoid method (Khachiyan, 1979) and
interior-point methods (Karmarkar, 1984), which travel through the inside of the region instead
of along its edges.

## Things to explore

- On problem 2, pause at the first corner and look at the amber level line. Every corner below
  it has a lower z. Step on and watch it sweep across the region.
- On problem 3, pause at the corner where three lines meet, and step. The point does not move,
  but the panel shows a different variable entering and leaving: the same corner, described
  another way. The next step moves on.
- On problem 4, follow the heights. Each pivot climbs, but the path doubles back and forth
  across the cube, never taking the direct edge to the top.
- On problem 6, the ratio test finds nothing to stop the entering variable, and the point leaves
  the picture.

## Under the hood

The tableau is dense and in single precision; with at most ten constraints it is solved in a
fraction of a millisecond when the problem is chosen, and the walk is then replayed. The corners
and edges are found by solving every set of n constraints and keeping the feasible points. In
three variables the picture is a parallel projection. Its vertical axis is the objective, and its
horizontal axis is the direction of the next edge, with its uphill part removed. Source:
[`modes/simplex.cpp`](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/src/modes/simplex.cpp).
