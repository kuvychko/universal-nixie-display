---
description: A Nixie clock and mathematics in motion. Six IN-14 Nixies, an A101 dekatron and a touchscreen bring numbers, patterns and chaos to life.
image: assets/og-display.jpg
image_alt: "The finished display: six lit IN-14 Nixies and the A101 dekatron on top of a black printed enclosure, with a touchscreen and a knob on the front"
---

# Universal Nixie Display

**Mathematics in motion, with Nixies and a dekatron.**

Six IN-14 Nixie tubes, an A101 dekatron and a small touchscreen make an unusual desktop
instrument. Most of the time it is a clock. Turn the knob and it becomes a way to explore
mathematics, from prime numbers and curious arithmetic sequences to probability, oscillations
and chaos.
{ .lead }

![The display in its clock mode: six IN-14 Nixies on top of the black printed enclosure showing 19 35 43, the A101 dekatron end-on in its housing at the right of the row with its glow lit, and on the front the touchscreen showing the time, Friday 2026-12-11, the last NTP sync and the RTC's temperature and drift, with the knob to its right](assets/display-hero.jpg)

*The display in its clock mode, 2026-12-11: the Nixies show the time, the dekatron's glow steps
one cathode a second, and the touchscreen gives the date.*

**[Explore mathematics in motion](mathematics/index.md)** · **[Discover the clock and display](display.md)** · **[Watch the video](https://youtube.com/shorts/MowrdO3rhWQ)**

[![Still from the video: the finished display in its logistic-map mode, six lit IN-14s showing 357507, the A101's glow on the ring at the right, the cobweb diagram at r = 3.57 on the touchscreen; title card: Universal Nixie Display, Mathematics in motion](assets/display-video-still.jpg){ width="320" }](https://youtube.com/shorts/MowrdO3rhWQ)

*A short video walk-through of the finished display
([watch on YouTube](https://youtube.com/shorts/MowrdO3rhWQ)).*

## Mathematics in motion

The Nixies give numbers a physical presence, the dekatron expresses motion and size through a
moving glow, and the screen reveals the structure behind them. Thirteen demonstrations are built
in; four of them:

<div class="grid cards" markdown>

-   <picture>
    <source media="(prefers-reduced-motion: reduce)" srcset="assets/demos/double-pendulum.png">
    <img class="tft" src="assets/demos/double-pendulum.gif" alt="The double pendulum on the touchscreen, animated: a two-armed pendulum released from 170 degrees whirls and flips, and a blue ghost started 0.0006 degrees away follows it, then separates after 5.5 seconds" width="320" height="240">
    </picture>

    **[Double pendulum](mathematics/double-pendulum.md)**

    Two starts a ten-thousandth of a degree apart. For a few seconds they move as one.

-   ![The logistic map on the touchscreen: a cobweb diagram at r = 3.90, a staircase bouncing irregularly between a parabola and the diagonal, labelled chaotic](assets/demos/logistic-map.png){ .tft }

    **[The logistic map](mathematics/logistic-map.md)**

    Turn one number up, and a simple quadratic goes from steady to chaotic.

-   ![The pendulum on the touchscreen: a swinging bob and its phase portrait, a circle](assets/demos/pendulum.png){ .tft }

    **[Pendulum](mathematics/pendulum.md)**

    The dekatron's glow swings in step with a simulated pendulum.

-   ![The number bases demonstration on the touchscreen: Pascal's triangle coloured by remainders mod 5, triangles within triangles](assets/demos/bases-pascal.png){ .tft }

    **[Number bases](mathematics/number-bases.md)**

    Repeating digits as stars, and Pascal's triangle by remainders, in any base from 2 to 10.

</div>

*Touchscreen images rendered on a PC from the display firmware's own drawing code, not
recordings. [All thirteen demonstrations](mathematics/index.md).*

## Three displays in one instrument

**How can a glow in a gas-filled tube display a number, or remember and count one?**

[![Still from the video: the A101 in its shroud, lit, the orange glow on one cathode at the left of the ring](assets/dekatron-video-still.jpg){ width="240" align=right }](https://youtube.com/shorts/yVVf5zhSL-M)

The two kinds of tube answer that question in opposite ways. A **Nixie** is stateless: it lights
whichever numeral its driver selects, and forgets it the moment the drive changes. A **dekatron**
is stateful: a spot of glow sits on one of ten cathodes, and pulses move it one place round the
ring, forwards or backwards. The position of the glow *is* the number, and the tube holds it by
itself between pulses. One tube shows a number; the other remembers one. The touchscreen adds
what neither tube can: a plot, a pattern, the working behind a number.

*Right: the project's A101 stepping on the bench, from a 400 V supply
([watch on YouTube](https://youtube.com/shorts/yVVf5zhSL-M), recorded 2026-10-19).*

## Go deeper

**[Understand the tubes](how-it-works/dekatron.md).** Start with the dekatron: an interactive
ring you can step through, why only one glow can exist, how it moves, the bench circuit that
drives it, how fast it can count, why the tube is a memory, and a short history. Then
[the Nixie](how-it-works/nixie.md).

**[Build and investigate](build.md).** How the instrument was designed and put together, with
photographs of every stage, and links to the open hardware, firmware and measurements.

## Boards by PCBWay

Both custom circuit boards in the display, the dekatron controller/power supply and the Nixie
controller/mount, were fabricated by [PCBWay](https://www.pcbway.com/), who sponsored them. The
Nixie boards arrived six days after the order, shipping included, and both boards run in the
finished display. [More about the boards and the ordering](about.md#pcbway).

!!! danger "High voltage"
    The tubes run at 170-450 V DC, which can cause serious injury or death. Anything you build or
    try from this project is at your own risk: read the [safety notes](safety.md) first.

!!! info "Status"
    The display is assembled and running (2026-11-28): both controller boards (fabrication
    sponsored by [PCBWay](about.md#pcbway)), the six IN-14s, the A101 and the ESP32
    touchscreen, in the printed enclosure. It runs a clock and thirteen demonstrations, controlled by
    the knob, the touchscreen or a computer over USB. Still to come: the remaining checks of the enclosure wiring, and a build guide. The design is
    open: [source on GitHub](https://github.com/kuvychko/universal-nixie-display).
