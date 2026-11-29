---
description: Six IN-14 Nixies and an A101 dekatron. How a glow in a gas-filled tube displays a number, and how one remembers it.
image: assets/og-display.jpg
image_alt: "The finished display: six lit IN-14 Nixies and the A101 dekatron on top of a black printed enclosure, with a touchscreen and a knob on the front"
---

# Universal Nixie Display

Six IN-14 Nixie tubes in a row, one A101 dekatron and a small touchscreen, in a desktop
enclosure. On its own it is a clock and a set of mathematical demonstrations; over USB it is a
numeric display for a computer or an experiment.

![The assembled display in its clock mode: six IN-14 Nixies on top of the black printed enclosure showing 19 10 09, the A101 dekatron end-on in its housing at the right of the row, and on the front the touchscreen showing the time, the date and the status of each part, with the knob to its right](assets/display-finished.jpg)

*The display assembled, 2026-11-28, in its clock mode: the Nixies show the time, the dekatron's
glow steps one cathode a second, and the touchscreen gives the date. What it does:
[The display](display.md); how it went together: [Build and investigate](build.md#assembling-the-display).*

**How can a glow in a gas-filled tube display a number, or remember and count one?**

[![Still from the video: the A101 in its shroud, lit, the orange glow on one cathode at the left of the ring](assets/dekatron-video-still.jpg){ width="240" align=right }](https://youtube.com/shorts/yVVf5zhSL-M)

The two kinds of tube answer that question in opposite ways. A **Nixie** is stateless: it lights
whichever numeral its driver selects, and forgets it the moment the drive changes. A **dekatron**
is stateful: a spot of glow sits on one of ten cathodes, and pulses move it one place round the
ring, forwards or backwards. The position of the glow *is* the number, and the tube holds it by
itself between pulses. One tube shows a number; the other remembers one.

*Right: the project's A101 stepping on the bench, from a 400 V supply
([watch on YouTube](https://youtube.com/shorts/yVVf5zhSL-M), recorded 2026-10-19). How it works,
with a ring you can step yourself: [How a dekatron counts](how-it-works/dekatron.md).*

!!! danger "High voltage"
    The tubes run at 170-450 V DC, which can cause serious injury or death. Anything you build or
    try from this project is at your own risk: read the [safety notes](safety.md) first.

## Two ways in

**[Explore the display](display.md).** What the finished instrument does: its controls and its
modes, each shown working.

**[Understand the tubes](how-it-works/dekatron.md).** Start with the dekatron: an interactive
ring you can step through, why only one glow can exist, how it moves, the bench circuit that
drives it, how fast it can count, why the tube is a memory, and a short history. Then
[the Nixie](how-it-works/nixie.md).

!!! info "Status"
    The display is assembled and running (2026-11-28): both controller boards (fabrication
    sponsored by [PCBWay](about.md#acknowledgements)), the six IN-14s, the A101 and the ESP32
    touchscreen, in the printed enclosure. It runs a clock and ten demonstrations, controlled by
    the knob, the touchscreen or a computer over USB. Still to come: a first WWVB time signal
    reception, the remaining checks of the enclosure wiring, and a build guide. See
    [Build and investigate](build.md).
