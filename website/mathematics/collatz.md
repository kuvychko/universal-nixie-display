---
description: Halve it if even, triple it and add one if odd. 27 climbs to 9232 before falling to 1, shown on Nixies, a dekatron gauge and a plot.
image: assets/demos/collatz.png
image_alt: "The Collatz demonstration's touchscreen: the trajectory of 27, rising to 9232 and falling back to 1 after 111 steps"
---

# Collatz hailstones

**Halve the number if it is even; triple it and add one if it is odd. Repeat. Why does 27 climb
past nine thousand before it comes down?**

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/collatz.png">
<img src="../../assets/demos/collatz.gif" alt="The Collatz demonstration's touchscreen, animated: the rule at the top with the branch just taken lit, the arithmetic of each step, and the trajectory of 27 drawn step by step, a jagged line that wanders, shoots up to 9232 and falls to 1 after 111 steps" width="320" height="240">
</picture>
<figcaption>Starting from 27, at four times the normal speed. The touchscreen, rendered on a PC from
display firmware v0.3's own drawing code; not a recording. At the end the Nixies show 1
and the dekatron spins two turns.</figcaption>
</figure>

## Try it on the display

- Choose **Collatz** in the menu. It starts at 27.
- Turn the knob to choose another start; the run begins again at once. After each run reaches 1,
  the display holds it for eight seconds and moves on to the next start.
- A long push sets the speed, from a quarter to eight times the normal step of 0.2 s.

## What you are seeing

- **Nixies:** the current value, right-aligned.
- **Dekatron:** a gauge of how high the hailstone is, on a logarithmic scale: the ring fills by
  one decade per 1.67 cathodes, so 10 fills a sixth of it and 999,999 nearly all of it. On reaching 1 the glow spins two turns.
- **Touchscreen:** the rule on the top line, with the branch just taken lit; under it the step's
  arithmetic (`41 odd: 3x41+1 = 124`); and the whole trajectory so far, scaled to its length and
  peak.

## The mathematics

The rule is simple: *n* → *n*/2 if *n* is even, and *n* → 3*n* + 1 if *n* is odd. The sequence it produces is not. Odd steps push the number up by roughly a factor of three, even
steps pull it down by two, and which comes next depends on the number's binary digits in a way
that looks random. The values rise and fall like a hailstone in a storm cloud, which gives the
sequences their nickname.

27 is the famous example. It takes **111 steps** to reach 1, and on the way it climbs to
**9232**, more than 340 times where it started. Its neighbours 26 and 28 take 10 and 18 steps.

The **Collatz conjecture** says that every positive start eventually reaches 1. It has been
checked by computer for every start up to beyond 10²⁰, but it has never been proved. The display
can only show finite runs; it cannot settle the question.

## Things to explore

- Turn from 27 to its neighbours and compare the shapes of their trajectories.
- Look for starts whose peak is much higher than the start, and for long runs that never rise
  very far.
- The tubes have six digits. A start whose trajectory passes 999,999 cannot be shown: the
  display blanks the tubes, says so on the screen, and moves to the next start. It never wraps a
  value round to a wrong one.

## Under the hood

The values are computed in 64-bit integers, so nothing overflows before the six-digit display
limit is reached. Source:
[`modes/collatz.cpp`](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/src/modes/collatz.cpp).
