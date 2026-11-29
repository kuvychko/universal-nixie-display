---
description: The same arithmetic in bases 2 to 10. Repeating digits of 1/n drawn as stars, and Pascal's triangle coloured by remainders, on Nixies, a dekatron and a touchscreen.
image: assets/demos/bases-pascal.png
image_alt: "The number bases demonstration's touchscreen: Pascal's triangle coloured by remainders mod 5"
---

# Number bases

**What changes, and what stays the same, when we change the base we count in?**

The **Bases** mode has two views, and both use the base *b* the knob sets, from 2 to 10, but in
different ways:
- the **stars** are about how numbers are *written* in base *b*;
- **Pascal's triangle** is about *remainders* when dividing by *b*.

## Stars: repeating digits

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/bases-stars.png">
<img src="../../assets/demos/bases-stars.gif" alt="The stars view in base 10, animated: ten points on a circle labelled 0 to 9; the digits of 1/n are joined in order, the part before the repeat dim and the repeating cycle orange; the panel gives the expansion and why it ends or repeats, and n moves on by itself" width="320" height="240">
</picture>
<figcaption>Base 10, as n moves on through 1/7 and 1/8. The touchscreen, rendered on a PC from
display firmware v0.3's own drawing code; not a recording.</figcaption>
</figure>

Place the digits 0 to *b* − 1 round a circle, write 1/*n* in base *b*, and join its digits in
order. In base 10, 1/7 = 0.142857 142857 ...: the cycle 1 → 4 → 2 → 8 → 5 → 7 closes on itself
and draws a star. 1/8 = 0.125 just stops.

Whether 1/*n* **ends or repeats** depends on the base, not on *n* alone. It ends exactly when
every prime factor of *n* divides *b*. In base 10 that means *n* built from 2s and 5s. In base
6, 1/3 = 0.2 ends, while 1/5 repeats; in base 2, only powers of two end.

When it repeats, the cycle has at most *n* − 1 digits. For 1/*n* with *n* sharing no factor with
*b*, its length is the smallest *k* for which *b*ᵏ leaves remainder 1 when divided by *n*.
For 1/7 in base 10 that is 6, the longest a cycle for 7 can be; in base 2, 1/7 = 0.001 001 ...
repeats after only 3 digits.

## Pascal's triangle by remainders

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/bases-pascal.png">
<img src="../../assets/demos/bases-pascal.gif" alt="Pascal's triangle mod 5 being drawn row by row: zeros black, each other remainder its own colour, forming triangles within triangles, five-fold" width="320" height="240">
</picture>
<figcaption>Pascal's triangle mod 5, 125 rows. The touchscreen, rendered on a PC from display
firmware v0.3's own drawing code; not a recording.</figcaption>
</figure>

Each entry of Pascal's triangle is the sum of the two above it. Colour each entry by its
remainder when divided by *b*, with remainder 0 in black. The numbers themselves do not change
with *b*; only the colouring does.
- For a **prime** *b*, the triangle becomes a **self-similar** pattern of triangles within
  triangles. For *b* = 2 it is Sierpiński's triangle. **Lucas' theorem** explains why: mod a
  prime *p*, an entry is nonzero exactly when each base-*p* digit of its position is at most
  the matching digit of its row.
- For a **prime power** such as 4, 8 or 9, the pattern is related to its prime's, but not the
  same.
- For a **composite** base such as 6 or 10, it mixes the patterns of its prime factors.

The display stops each triangle on a row with no zero entries, so the pattern is complete: 128
rows for bases 2, 4, 6, 8 and 10, 125 for 5, 98 for 7, and 81 for 3 and 9.

## Try it on the display

- Choose **Bases** in the menu. It starts in base 10 with the stars.
- Turn the knob to change the base, from 2 to 10.
- In the stars, n runs from 2 to 19 by itself; touch the circle to move to the next n.
- Touch the panel on the right to switch to Pascal's triangle, and touch again for the stars.

## What you are seeing

- **Nixies:** in the stars, the newest digits of 1/*n*. In Pascal's triangle, the row being drawn
  and how many of its entries are nonzero (`85.086`).
- **Dekatron:** in the stars, the glow moves to each digit's cathode as it is written; base *b*
  uses *b* of the ten cathodes. In Pascal's triangle, a gauge of the share of nonzero entries in
  the current row. For a prime base, it is full at row *b*ᵏ − 1 and nearly empty at row *b*ᵏ.
- **Touchscreen:** the star with its expansion and why it ends or repeats; or the triangle, with
  the base described as prime, prime power or composite.

## Things to explore

- Compare 1/7 in bases 10, 3 and 2: the same fraction, different cycles.
- Step the base through 2, 4 and 8 in Pascal's triangle, then 3 and 9.
- Compare a prime base, 5, with a composite one, 6.

## Under the hood

Bases above 10 are left out on purpose: the Nixies have only the digits 0 to 9, and the dekatron
has ten cathodes. Source:
[`modes/bases.cpp`](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/src/modes/bases.cpp).
