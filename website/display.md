---
description: A Nixie clock with a dekatron seconds hand, thirteen mathematical demonstrations, knob and touch control, and a USB port for a computer.
image: assets/og-display.jpg
image_alt: "The finished display: six lit IN-14 Nixies and the A101 dekatron on top of a black printed enclosure, with a touchscreen and a knob on the front"
---

# The clock & display

Six IN-14 Nixies showing digits, one A101 dekatron showing a moving glow, a 2.8" touchscreen and
a rotary encoder for local control, and a USB serial port for a computer to send numbers to it.

![The display in its clock mode: six IN-14 Nixies on top of the black printed enclosure showing 19 35 43, the A101 dekatron end-on in its housing at the right of the row with its glow lit, and on the front the touchscreen showing the time, Friday 2026-12-11, the last NTP sync and the RTC's temperature and drift, with the knob to its right](assets/display-hero.jpg)

*The display in its clock mode, 2026-12-11.*

[![Still from the video: the finished display in its logistic-map mode, six lit IN-14s showing 357507, the A101's glow on the ring at the right, the cobweb diagram at r = 3.57 on the touchscreen; title card: Universal Nixie Display, Mathematics in motion](assets/display-video-still.jpg){ width="320" }](https://youtube.com/shorts/MowrdO3rhWQ)

*A short video walk-through of the display ([watch on YouTube](https://youtube.com/shorts/MowrdO3rhWQ)).*

The touchscreen decides **what** is shown. Two small controller boards, one for the dekatron and
one for the Nixies, decide **how**: they generate the pulses and switching the tubes need, so that
the timing never depends on the user interface. See the
[architecture](https://github.com/kuvychko/universal-nixie-display/blob/main/docs/architecture.md) for the full picture.

## The clock

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../assets/demos/clock.png">
<img src="../assets/demos/clock.gif" alt="The clock's touchscreen, animated: the time 19:10:00 to 19:10:09 in large orange digits, the date Saturday 2026-11-28, the UTC offset, a note that no network is set, the RTC's temperature and a hint to touch for the drift view" width="320" height="240">
</picture>
<figcaption>The clock's touchscreen. Rendered on a PC from display firmware v0.6's own drawing
code, not a recording; the time zone is the firmware's default, UTC.</figcaption>
</figure>

- **Time on the Nixies:** local hours, minutes and seconds, `HH MM SS`. The decimal points
  between the pairs blink, lit for the first half of each second.
- **A dekatron seconds hand:** the glow steps one cathode a second, to the units of the seconds,
  so it goes round once every ten seconds.
- **The date and more on the touchscreen:** the date, the offset from UTC and whether daylight
  saving time is in force, the last time signal sync, and the clock chip's temperature.
- **Accurate between syncs:** a DS3231 real-time clock, temperature-compensated, keeps the time
  (in UTC) with its own backup cell.
- **Local time:** a fixed offset from UTC plus, if chosen, the US daylight saving rule.
- **Kind to the tubes:** they can go dark after a chosen time without use (5 to 60 minutes) and
  through the night hours (22:00-05:00 by default). A push or a touch wakes them; the dekatron
  takes 5-10 s to strike again.

**Radio time signal: dropped.** The display was built with an ES100 receiver for the US WWVB
time signal, set to listen every night with the tubes and their high-voltage supplies off. Inside
the enclosure it never decoded a frame, though the same receiver did 20 cm outside it: something
in the display itself drowns the 60 kHz signal. Rather than redesign around it, the receiver was
taken out (December 2026), and the clock now sets itself from the network.

**Network time: running since 2026-11-30 (firmware v0.6).** Once given the house Wi-Fi
over USB, the display asks an internet time server once a day, with its radio switched on only for
those few seconds. Each sync also measures how far the
real-time clock drifted since the last; a touch on the clock screen shows the last 256 of them, over eight
months of daily syncs, against the date, with control limits drawn from every measurement so far.

## Controls { #controls }

The **knob** turns and pushes. The touchscreen has the same controls as buttons along its
bottom edge (`-` `<` `Menu` `>` `+`) and a tap on a menu row selects it.

- **Push:** opens the menu: Mode, Speed, Nixie bright, Screen bright (each dims only the tubes or only the screen), Sleep after, Night dark, Sync network now, Clear faults, Close. Turn to move through it and push to choose.
- **Turn,** with the menu closed: changes the current mode's main setting, such as a start value,
  a rate, a length or a base.
- **Long push** (held about 0.6 s): sets the current mode's speed, from a quarter to eight times
  normal, or its rate. Each mode remembers its own speed.
- **`<` and `>`** on the touchscreen: the previous or next mode.
- **A touch on the picture:** in some modes, switches to a second view or starts again.

When a demonstration reaches its result, it holds it for eight seconds, at any speed, before it
starts over, so there is time to read it.

The display remembers its mode and settings through a power cut.

## Built in { #built-in }

Beyond the clock, thirteen mathematical demonstrations are built in. Each uses all three displays:
the digits on the Nixies, a moving glow on the dekatron, and the picture and the explanation on
the touchscreen. All of them run on the assembled display, under
[display firmware](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/README.md)
v0.6 (2026-11-30).

- **[Collatz hailstones](mathematics/collatz.md):** halve if even, triple and add one if odd.
- **[Primes](mathematics/primes.md):** counting up, the primes lit on an Ulam spiral.
- **[Kaprekar's routine](mathematics/kaprekar.md):** sort, subtract, repeat; 6174, and cycles in
  other bases.
- **[Monte Carlo π](mathematics/monte-carlo-pi.md):** π from random points.
- **[The logistic map](mathematics/logistic-map.md):** from a steady state to chaos.
- **[Digits of π and of e](mathematics/digits.md):** 10,000 of each, computed live.
- **[A pendulum](mathematics/pendulum.md)** and **[a double pendulum](mathematics/double-pendulum.md):**
  order, then chaos.
- **[Number bases](mathematics/number-bases.md):** repeating digits as stars, and Pascal's
  triangle by remainders.
- **[The simplex method](mathematics/simplex.md)** and **[simulated annealing](mathematics/simulated-annealing.md):**
  optimization, corner to corner and by a cooling random walk.
- **[The travelling salesman](mathematics/travelling-salesman.md):** 2-opt against
  Lin-Kernighan on the same cities (new in display firmware v0.5).

Pictures, explanations and things to try: **[Mathematics in motion](mathematics/index.md)**.

## What "universal" means

The Nixies show a number; the dekatron shows motion or a count; the touchscreen carries what the
tubes cannot, such as a label, a plot or the working behind a number. The display has modes of
its own built in, and a computer can take the tubes over through the USB port.

## Driven by a computer

Over USB, a computer, Raspberry Pi or experiment uses simple text commands
([command list](https://github.com/kuvychko/universal-nixie-display/blob/main/docs/host_interface.md)).
It can already choose a mode, set the time, set the exact digits on the Nixies, and move, spin or
fill the dekatron's glow. Some of the uses in mind, not yet shown:

- **An experiment's readout.** A script reads an instrument and sends the value; the Nixies show
  it, the touchscreen its name and units.
- **A computer-controlled counter.** Events counted on a computer (a Geiger counter's clicks, say)
  step the dekatron one place each, while the Nixies keep the running total.
- **Progress you can watch.** A long computation drives the dekatron's glow round the ring as it
  advances, with the time left on the Nixies.

These will appear here with photographs as they work.

![The display on the bench among the tools that built it: the six Nixies showing the time, the dekatron lit, the clock on the touchscreen](assets/display-finished-bench.jpg)

*On the bench where it was built, 2026-11-28. How it went together:
[Build and investigate](build.md#assembling-the-display).*
