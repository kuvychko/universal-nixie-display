---
description: x → r·x(1−x). Turn the knob and watch one quadratic go from a steady state through period doubling into chaos, as a cobweb and a bifurcation diagram.
image: assets/demos/logistic-map.png
image_alt: "The logistic map demonstration's touchscreen: a cobweb diagram at r = 3.90, labelled chaotic"
---

# The logistic map

**How does one simple quadratic rule move from stability to chaos as a single number is turned up?**

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/logistic-map.png">
<img src="../../assets/demos/logistic-map.gif" alt="The cobweb view, animated, as r is turned up from 2.80 to 3.90: at first the staircase between the parabola and the diagonal spirals into one point, then it settles into a square bouncing between two values, then four, and finally wanders all over the parabola, labelled chaotic; beside it, x plotted against time" width="320" height="240">
</picture>
<figcaption>The cobweb view, with r turned up from 2.80 to 3.90, one step of 0.01 every tenth of a second. At the end the Nixies show
<code>3.90.142</code>: r = 3.90 and x = 0.142. The touchscreen, rendered on a PC from display
firmware v0.3's own drawing code; not a recording.</figcaption>
</figure>

## Try it on the display

- Choose **Logistic map** in the menu. It starts at r = 3.57.
- Turn the knob to change r from 2.50 to 4.00 in steps of 0.01. Each change starts the iteration
  again from x = 0.5.
- Touch the screen to switch between the **cobweb** and the **bifurcation diagram**.
- A long push sets the speed, from a quarter to eight times the normal ten iterations a second.

## What you are seeing

- **Nixies:** r on tubes 1-3 and x on tubes 4-6, as in `3.57.834`.
- **Dekatron:** a gauge of x, from empty at 0 to full at 1, moving with every iteration. In the
  chaotic range it jumps unpredictably; in a cycle it beats in a steady rhythm.
- **Touchscreen:** the header gives r, x and the period the orbit settles into, or "chaotic".
  The cobweb shows the parabola *y* = *r x*(1 − *x*) and the diagonal *y* = *x*, with the
  iteration drawn as a staircase between them (newest steps bright, older ones fading), and *x*
  against time beside it. The bifurcation diagram shows, for every r, where the orbit settles,
  with the current r marked and x followed on a strip at the right.

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/logistic-bifurcation.png">
<img src="../../assets/demos/logistic-bifurcation.gif" alt="The bifurcation diagram for r from 2.50 to 4.00: a single line that splits into two, then four, then dissolves into a grey band of chaos crossed by white gaps, the periodic windows; a cursor moves across it as r is turned" width="320" height="240">
</picture>
<figcaption>The bifurcation view, with the same turn of the knob. The touchscreen, rendered on a PC
from display firmware v0.3's own drawing code; not a recording.</figcaption>
</figure>

## The mathematics

The logistic map, *x* → *r x*(1 − *x*), began as a crude model of a population with limited
food; Robert May made it famous in 1976 as an example of how simple rules can behave in very
complicated ways. As r rises:
- **below 3**, every orbit settles on a single fixed point, 1 − 1/*r*;
- **at 3** the fixed point loses its stability, and the orbit alternates between two values: a
  **period-2** cycle;
- **at about 3.449** it doubles again to period 4, then 8, 16 ... ever faster. The doublings
  pile up at **r ≈ 3.5699**, and their spacing shrinks by Feigenbaum's constant, 4.669..., the
  same for a whole family of maps;
- **beyond that** most values of r are **chaotic**: the orbit never repeats, and two starts that
  differ in the tenth decimal place soon disagree completely.

The chaotic range is not uniform. It is crossed by **periodic windows** where order returns, the
widest a period-3 window starting at r = 1 + √8 ≈ 3.828. They are the white gaps in the
bifurcation diagram.

## Things to explore

- Turn r slowly through 3.0 and watch the cobweb's spiral turn into a square.
- Find the period-3 window near 3.83, and watch the cycle double again inside it.
- Set r = 4.00: the orbit roams the whole interval from 0 to 1.

## Under the hood

The header's period comes from a numerical test, not a proof. After 2,000 iterations from 0.5,
the display looks for a return to within 10⁻⁴ in up to 64 steps. It reports "chaotic" if it finds
none, which could also mean a cycle longer than 64 or one still settling. The iteration runs
in single-precision floating point; in the chaotic range, rounding errors grow like any other
small difference, so the exact orbit shown is one of many equally typical ones. Source:
[`modes/logistic.cpp`](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/src/modes/logistic.cpp).
