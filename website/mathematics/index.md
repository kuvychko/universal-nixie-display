---
description: Twelve mathematical demonstrations on six Nixies, a dekatron and a touchscreen, from Collatz hailstones and primes to chaos and optimization.
image: assets/og-display.jpg
image_alt: "The finished display: six lit IN-14 Nixies and the A101 dekatron on top of a black printed enclosure, with a touchscreen and a knob on the front"
---

# Mathematics in motion

Turn the knob away from the clock and the display becomes a place to try out a mathematical
idea. Each of its thirteen built-in demonstrations uses all three displays at once:
- the **Nixies** give the number itself;
- the **dekatron**'s glow shows a size, a position or a moment, as a gauge, a moving spot or a spin;
- the **touchscreen** draws the structure behind them: a plot, a pattern or the working of a step.

The knob changes what is being explored, and a touch switches some demonstrations to a second view.

The pictures below are the touchscreen, **rendered on a PC from the display firmware's own
drawing code** (v0.3; v0.4 for the pendulum, the simplex method and annealing; v0.5 for the travelling salesman), not recordings of the instrument
([how](https://github.com/kuvychko/universal-nixie-display/tree/main/tools/tft_render)). Each
page also says what the tubes show at that moment. Films of the instrument itself will follow.

<div class="grid cards" markdown>

-   ![The Collatz demonstration's touchscreen: the trajectory of 27, a jagged orange line rising to 9232 and falling back to 1 after 111 steps](../assets/demos/collatz.png){ .tft }

    **[Collatz hailstones](collatz.md)**

    How can two elementary rules of arithmetic lead to such unpredictable excursions?

-   ![The primes demonstration's touchscreen: an Ulam spiral with the primes lit in orange, and the count, the number of primes and twin primes, and the last prime](../assets/demos/primes.png){ .tft }

    **[Primes and the Ulam spiral](primes.md)**

    What happens when we arrange the integers in a spiral and mark the primes?

-   ![The Kaprekar demonstration's touchscreen: the digits of a number as tiles, sorted high-first and low-first, with the subtraction worked out below](../assets/demos/kaprekar.png){ .tft }

    **[Kaprekar's routine](kaprekar.md)**

    Why does rearranging and subtracting four digits always lead to 6174, and what changes in
    other bases?

-   ![The Monte Carlo pi demonstration's touchscreen: thousands of random points in a square, orange inside the quarter circle and blue outside, with the estimate 3.16390](../assets/demos/monte-carlo-pi.png){ .tft }

    **[Monte Carlo π](monte-carlo-pi.md)**

    How can random points tell us something precise about a circle?

-   ![The logistic map demonstration's touchscreen: the cobweb diagram at r = 3.90, a staircase bouncing between the parabola and the diagonal, labelled chaotic](../assets/demos/logistic-map.png){ .tft }

    **[The logistic map](logistic-map.md)**

    How does one simple quadratic iteration move from stability to chaos?

-   ![The digits of pi demonstration's touchscreen: a bar chart of how often each digit 0-9 has come up, nearly even, with the digits so far below](../assets/demos/digits-pi.png){ .tft }

    **[Digits of π](digits.md#digits-of-pi)**

    Can a small microcontroller compute ten thousand digits of π as we watch?

-   ![The digits of e demonstration's touchscreen: the same bar chart for the digits of e](../assets/demos/digits-e.png){ .tft }

    **[Digits of e](digits.md#digits-of-e)**

    Does a completely different constant show the same even spread of digits?

-   ![The pendulum demonstration's touchscreen: a pendulum swinging, and its phase portrait, a circle traced by an orange dot](../assets/demos/pendulum.png){ .tft }

    **[Pendulum](pendulum.md)**

    How does a pendulum's length set its period, and what does its motion look like as a circle?

-   ![The double pendulum demonstration's touchscreen: two arms and the dotted trail of the lower bob, with a blue ghost pendulum and the time they diverged, 5.5 s](../assets/demos/double-pendulum.png){ .tft }

    **[Double pendulum](double-pendulum.md)**

    How can two nearly identical starts lead to completely different motion?

-   ![The number bases demonstration's touchscreen: Pascal's triangle coloured by remainders mod 5, a pattern of triangles within triangles](../assets/demos/bases-pascal.png){ .tft }

    **[Number bases](number-bases.md)**

    What patterns change when we change the base of arithmetic?

</div>

## Optimization

Demonstrations of finding the best answer. Display firmware v0.4 added one exact method that
climbs from corner to corner and one random search that is allowed to go the wrong way. v0.5 adds
the travelling salesman, two local searches racing on the same cities. Gradient descent is planned next.

<div class="grid cards" markdown>

-   ![The simplex demonstration's touchscreen: a region bounded by tangents to a circle, and the path from the origin along its boundary to the optimum, ringed in green](../assets/demos/simplex.png){ .tft }

    **[The simplex method](simplex.md)**

    How do you find the best corner without checking them all, and when does that take forever?

-   ![The annealing demonstration's touchscreen: a heat map of wells and hills, the walker resting in the deepest well, ringed in blue](../assets/demos/anneal.png){ .tft }

    **[Simulated annealing](simulated-annealing.md)**

    Why does a search that sometimes goes uphill find the lowest point?

-   ![The travelling salesman demonstration's touchscreen: fifty cities on two maps, a 2-opt tour in orange and a Lin-Kernighan tour in blue](../assets/demos/tsp.png){ .tft }

    **[The travelling salesman](travelling-salesman.md)**

    What does a better search for the shortest round trip cost, and when is it worth it?

</div>

## Trying them on the display

Push the knob to open the menu, choose **Mode**, and pick a demonstration. The `<` and `>`
buttons on the touchscreen step through the modes, too. In a demonstration:
- turning the knob changes its main setting (a start value, a rate, r, a length or a base);
- a long push (held about half a second) sets its speed;
- a touch on the screen switches some demonstrations to their second view.

All the controls are on [The clock & display](../display.md#controls).

!!! info "What has been shown"
    All thirteen demonstrations run on the assembled display under
    [display firmware](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/README.md)
    v0.5 (2026-11-29). Each page gives the facts the firmware's documentation and sources
    support. The mathematical statements are labelled where they go beyond what a finite run can
    show.
