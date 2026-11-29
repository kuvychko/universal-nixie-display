---
description: Random points in a square estimate π. The Nixies show the estimate, and the dekatron's glow narrows like a magic eye as the error shrinks.
image: assets/demos/monte-carlo-pi.png
image_alt: "The Monte Carlo pi demonstration's touchscreen: random points in a square, orange inside the quarter circle and blue outside, with the estimate"
---

# Monte Carlo π

**How can random points tell us something precise about a circle?**

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/monte-carlo-pi.png">
<img src="../../assets/demos/monte-carlo-pi.gif" alt="The Monte Carlo pi demonstration's touchscreen, animated: random points fill a square, orange inside the quarter circle and blue outside it, while the count of points, the estimate of pi and its error update beside it" width="320" height="240">
</picture>
<figcaption>A thousand points a second, for ten seconds. After 9,750 points the estimate is 3.16390, 0.0223
too high, and the Nixies show <code>3.16390</code>. The touchscreen, rendered on a PC from display
firmware v0.3's own drawing code, with a seeded random generator in place of the ESP32's hardware
one; not a recording.</figcaption>
</figure>

## Try it on the display

- Choose **Monte Carlo π** in the menu.
- Turn the knob for 10, 50, 200, 1,000 or 5,000 points a second.
- Touch the plot to start again with no points. Every run wanders differently.

## What you are seeing

- **Nixies:** the current estimate, as `3.14159`, with the decimal point on the first tube.
- **Dekatron:** a "magic eye" centred at the bottom of the ring. Its half-width is the estimate's
  actual error, at 50 cathodes per unit (between 0.1 and 5 cathodes). As the estimate improves,
  the eye closes.
- **Touchscreen:** the unit square with its quarter circle, every point plotted (orange inside,
  blue outside), and the count of points, the estimate and its error.

## The mathematics

A quarter circle of radius 1 has area π/4, and it sits inside a unit square of area 1. A point
chosen uniformly at random in the square lands inside the quarter circle, where *x*² + *y*² < 1,
with probability π/4. So if *k* of *N* random points land inside, 4*k*/*N* estimates π.

The estimate is random, and so is its error. On average the error shrinks like 1/√*N*: its
standard deviation is 4√(*p*(1 − *p*)/*N*) with *p* = π/4, about 1.64/√*N*. After 10,000 points
that is about ±0.016; after a million, ±0.0016. Each extra correct digit costs a hundred times
as many points. That is why Monte Carlo methods are used where nothing better exists, not to
compute π.

On any one run the error does **not** fall steadily. It drifts up and down as luck runs for and
against the estimate, so the eye opens as well as closes; only the typical size of the error
falls.

## Things to explore

- Watch the eye at the fastest rate: it narrows quickly at first, then ever more slowly.
- Restart several times and compare where the estimate stands after the same number of points.
- The eye shows the error against the true value of π, which the display knows. A real Monte
  Carlo calculation does not know the answer; it can only quote a statistical uncertainty, like
  the ±1.64/√*N* above.

## Under the hood

The points come from the ESP32's hardware random number generator, as single-precision
coordinates. The estimate is shown on the Nixies and the eye updated four times a second. Source:
[`modes/pi.cpp`](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/src/modes/pi.cpp).
