---
description: Ten thousand digits of π and of e, computed live by spigot algorithms on the ESP32, with a running count of how often each digit appears.
image: assets/demos/digits-pi.png
image_alt: "The digits of pi demonstration's touchscreen: a bar chart of how often each digit 0-9 has come up, and the digits so far"
---

# Digits of π and e

**Can a small microcontroller compute ten thousand digits of π as we watch, and do the digits
of π and e come up equally often?**

There are two modes, **Digits of π** and **Digits of e**, with the same three-display
presentation. Each computes its constant live, from the first digit, with nothing stored in
advance.

## Digits of π { #digits-of-pi }

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/digits-pi.png">
<img src="../../assets/demos/digits-pi.gif" alt="The digits of pi demonstration's touchscreen, animated: a bar for each digit 0 to 9 grows as digits are computed, each with a white mark at the count an even split would give; the newest digit's bar is orange; underneath, the digits so far, 3.14159265 followed by the newest ones" width="320" height="240">
</picture>
<figcaption>The first 493 digits of π, at 50 a second. The touchscreen, rendered on a PC from display
firmware v0.3's own drawing code; not a recording.</figcaption>
</figure>

## Digits of e { #digits-of-e }

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/digits-e.png">
<img src="../../assets/demos/digits-e.gif" alt="The same display for e: the digit counts grow nearly evenly, and the digits so far begin 2.71828182" width="320" height="240">
</picture>
<figcaption>The first 493 digits of e, at 50 a second. The touchscreen, rendered on a PC from display
firmware v0.3's own drawing code; not a recording.</figcaption>
</figure>

## Try it on the display

- Choose **Digits of π** or **Digits of e** in the menu.
- Turn the knob for 1, 2, 5, 10, 20, 50 or 100 digits a second.
- Touch the screen to swap the histogram for a page on how the digits are computed.
- After 10,000 digits the display holds for ten seconds, then starts over.

## What you are seeing

- **Nixies:** the newest six digits, scrolling in from the right. While the leading 3 (or 2) is
  still in view, its decimal point is lit.
- **Dekatron:** the glow moves the shortest way round the ring to the newest digit's cathode, so
  a run of digits becomes a dance round the ring (at most ten moves a second).
- **Touchscreen:** how often each digit has come up so far, with a white mark on each bar at the
  count an even split would give. Above it, the **chi-squared** statistic against an even split.
  Below it, the digits so far: once the line is full, the first nine, an ellipsis and the newest
  27.

## The mathematics

**Spigot algorithms** produce the digits of a constant one after another, using only integer
arithmetic, and never need the digits again once they are out.
- **e** = 1 + 1/1! + 1/2! + 1/3! + ... is the easier one. Written in a "mixed radix", whose
  *k*-th place is worth 1/*k*! (just as the *k*-th decimal place is worth 1/10ᵏ), every digit of
  e is 1. Converting that representation to decimal, one multiplication by 10 at a time, gives
  the decimal digits.
- **π** uses the same idea on a series of Euler's, with Rabinowitz and Wagon's 1995 spigot in
  Dik Winter's compact form, producing four digits at a time.

**Are the digits evenly spread?** In the first 10,000 digits of each constant, every digit comes
up close to 1,000 times. The chi-squared statistic measures how far the counts stray from an
even split. With ten digits it averages about 9 for truly random digits, and is above 16.9 only
5 % of the time. π and e stay in that ordinary range.

That is evidence, not proof. A number is **normal** in base 10 if every digit, and every block
of digits, appears with its fair share in the long run. Almost every real number is normal, but
no one has proved it for π or for e. Finite counts, however long, cannot settle it.

## Things to explore

- Watch the chi-squared statistic early on: with few digits it swings widely, then settles.
- Compare the two constants at the same number of digits.
- Find π's famous run of six 9s, the **Feynman point**, at digit 762 (counting after the decimal point).

## Under the hood

Both spigots run in integer arithmetic on the ESP32.
- **π:** 35,028 terms, held in 140 kB of memory in 16 kB blocks, freed when you leave the mode.
- **e:** 3,300 places of the mixed radix (3,300! is larger than 10¹⁰⁰⁰⁰).

The results were checked twice:
- **On a PC** (2026-11-28), the same code gave all 10,000 digits of each constant correctly, and
  π's largest intermediate value, 1.38 × 10⁹, fits in 32 bits.
- **On the display,** the tubes matched the reference digits at 85, 165 and 245 digits in both
  modes.

Source:
[`modes/digits.cpp`](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/src/modes/digits.cpp).
