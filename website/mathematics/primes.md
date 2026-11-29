---
description: Counting up, with every prime lit on an Ulam spiral, the gap since the last prime as a dekatron gauge, and a spin for every twin prime.
image: assets/demos/primes.png
image_alt: "The primes demonstration's touchscreen: an Ulam spiral with the primes lit in orange, and the count, primes, twin primes and last prime"
---

# Primes and the Ulam spiral

**What happens when we write the integers in a spiral and light up the primes?**

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/primes.png">
<img src="../../assets/demos/primes.gif" alt="The primes demonstration's touchscreen, animated: the Ulam spiral growing outwards from its centre, primes lit orange and other numbers dark grey, with the count, the number of primes and twin pairs, and the last prime updating beside it" width="320" height="240">
</picture>
<figcaption>Counting at 20 a second, well into the spiral. The touchscreen, rendered on a PC from display
firmware v0.3's own drawing code; not a recording.</figcaption>
</figure>

## Try it on the display

- Choose **Primes** in the menu. It counts up from 1, five numbers a second.
- Turn the knob (or use the speed setting) for 1, 2, 5, 10 or 20 numbers a second.
- Watch the dekatron between primes: the gauge creeps up through each gap and drops back when
  the next prime arrives.

## What you are seeing

- **Nixies:** the last prime found, held until the next one.
- **Dekatron:** a gauge of the gap since the last prime, half a cathode per number, full at a
  gap of 20. It spins once when a prime is the second of a **twin pair**, two apart, like 41 and 43.
- **Touchscreen:** the Ulam spiral, with every number counted placed on a square spiral out from
  1 at the centre (primes orange, the rest dark), and the totals: numbers counted, primes, twin
  pairs, and the last prime.

## The mathematics

In 1963 Stanisław Ulam, doodling during a talk, wrote the integers in a square spiral and circled
the primes. They were not scattered evenly: they tended to line up along diagonals. A diagonal
on the spiral is a run of values of a quadratic, such as 4*n*² + *n* + 1, and some quadratics
produce far more primes than others. The spiral makes that visible at a glance.

The pattern is a picture, not a proof. Which quadratics are rich in primes, and how rich, is the
subject of conjectures (Hardy and Littlewood's Conjecture F) that are still unproved.

Twin primes are another open question: there seem to be infinitely many pairs *p*, *p* + 2 that
are both prime, but no one has proved it. (The best result so far, building on Yitang Zhang's
2013 breakthrough, is that infinitely many pairs of primes differ by at most 246.)

## Things to explore

- By the time the count reaches 1,000, the display has found 168 primes and 35 twin pairs. Watch
  how the share of primes thins out as the count grows: near *N*, about one number in ln *N* is
  prime.
- Look for the longest gauge fills: long gaps between primes are rare, but they keep growing.
- The square holds the first 8,836 numbers (94 × 94). After that the count goes on, but the
  spiral is full.

## Under the hood

Each number is tested for primality as it is counted; the spiral is replayed when the screen is
redrawn. The count stops at 999,999, the most the tubes can show, and says so rather than
wrapping. Source:
[`modes/primes.cpp`](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/src/modes/primes.cpp).
