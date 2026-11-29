# The display

Six IN-14 Nixies showing digits, one A101 dekatron showing a moving glow, a 2.8" touchscreen and
a rotary encoder for local control, and a USB serial port for a computer to send numbers to it.

![The assembled display in its clock mode: six IN-14 Nixies on top of the black printed enclosure showing 19 10 09, the A101 dekatron end-on in its housing at the right of the row, and on the front the touchscreen showing the time, the date and the status of each part, with the knob to its right](assets/display-finished.jpg)

*The display assembled, 2026-11-28, in its clock mode.*

The touchscreen decides **what** is shown. Two small controller boards, one for the dekatron and
one for the Nixies, decide **how**: they generate the pulses and switching the tubes need, so that
the timing never depends on the user interface. See the
[architecture](https://github.com/kuvychko/universal-nixie-display/blob/main/docs/architecture.md) for the full picture.

## What "universal" means

The Nixies show a number; the dekatron shows motion or a count; the touchscreen carries what the
tubes cannot, such as a label, a plot or the working behind a number. The display has modes of
its own built in, and a computer can take the tubes over through the USB port.

## Built in

Each mode uses all three: the digits on the Nixies, a moving glow on the dekatron, and the
picture and the explanation on the touchscreen. Everything below runs on the assembled display,
under [display firmware](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/README.md)
v0.3 (2026-11-28).

- **Clock.** The local time on the Nixies, from a temperature-compensated real-time clock; the
  dekatron steps one cathode a second, one turn every ten seconds. The touchscreen gives the
  date and the state of each part. Setting the clock from the WWVB time signal is built and
  scheduled nightly, but no reception has succeeded yet.
- **Collatz hailstones.** Halve the number if even, triple it and add one if odd, and repeat. The
  Nixies show each value, the dekatron fills like a gauge with the number's size, and the
  touchscreen plots the trajectory and shows the arithmetic of each step (27 takes 111 steps and
  peaks at 9232).
- **Primes.** The Nixies hold the last prime found, the dekatron fills with the gap since it and
  spins on a twin prime, and the touchscreen lights the primes on an Ulam spiral.
- **Kaprekar's routine.** Sort a number's digits high-first and low-first and subtract; repeat.
  Every four-digit number with at least two different digits reaches 6174 within seven steps.
  The touchscreen animates each step with digit tiles and charts how many steps all 9,990 starts
  take; the routine also runs in bases 2 to 10, where most bases end in cycles instead.
- **Monte Carlo π.** Random points land in a square; the share inside the quarter circle gives
  π. The Nixies show the estimate, and the dekatron's glow narrows like a magic eye as the error
  shrinks.
- **The logistic map.** x → r·x(1−x): steady, then oscillating, then chaotic as r rises. The
  dekatron is a gauge of x, and the touchscreen draws either the cobweb diagram or the
  bifurcation diagram.
- **The digits of π and of e,** to 10,000 places, worked out live. The Nixies scroll the newest
  digits, the dekatron moves to each digit's cathode, and the touchscreen counts how often each
  digit comes up.
- **A pendulum** with its period on the Nixies and its swing on the dekatron, and **a double
  pendulum** whose two copies, started a hair apart, soon go their own ways: chaos.
- **Number bases.** The repeating digits of 1/n drawn as star patterns on a ring, and Pascal's
  triangle coloured by remainders, for any base from 2 to 10.

**Controls:** the knob turns and pushes; a long push sets each mode's speed. The touchscreen has
the same controls as buttons, and a tap switches some modes' views. The tubes go dark after a
chosen idle time and through the night hours, to save their life.

## Driven by a computer

Over USB, a computer, Raspberry Pi or experiment uses simple text commands
([command list](https://github.com/kuvychko/universal-nixie-display/blob/main/docs/host_interface.md)).
It can already choose a mode, set the exact digits on the Nixies, and move, spin or fill the
dekatron's glow. Some of the uses in mind, not yet shown:

- **An experiment's readout.** A script reads an instrument and sends the value; the Nixies show
  it, the touchscreen its name and units.
- **A computer-controlled counter.** Events counted on a computer (a Geiger counter's clicks, say)
  step the dekatron one place each, while the Nixies keep the running total.
- **Progress you can watch.** A long computation or a timer drives the dekatron's glow round the
  ring as it advances, with the time left on the Nixies.

These will appear here with photographs as they work, and so will a timer and stopwatch.

![The display on the bench among the tools that built it: the six Nixies showing the time, the dekatron lit, the clock on the touchscreen](assets/display-finished-bench.jpg)

*On the bench where it was built, 2026-11-28. How it went together:
[Build and investigate](build.md#assembling-the-display).*
