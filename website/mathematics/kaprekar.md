---
description: Sort a number's digits, subtract, repeat. Every four-digit number reaches 6174 within seven steps; in other bases, cycles appear.
image: assets/demos/kaprekar.png
image_alt: "The Kaprekar demonstration's touchscreen: a number's digits as tiles, sorted high-first and low-first, and the subtraction"
---

# Kaprekar's routine

**Take any four-digit number whose digits are not all the same. Sort its digits high-first and
low-first, and subtract. Repeat. Why do you always end at 6174?**

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/kaprekar.png">
<img src="../../assets/demos/kaprekar.gif" alt="The Kaprekar demonstration's touchscreen, animated: a four-digit number shown as digit tiles; copies of the tiles slide into high-first order and then low-first order beneath, the difference appears under a line and becomes the next number, and a column on the left records the journey" width="320" height="240">
</picture>
<figcaption>Steps view, at twice the normal speed. The touchscreen, rendered on a PC from display
firmware v0.3's own drawing code; not a recording.</figcaption>
</figure>

## Try it on the display

- Choose **Kaprekar** in the menu. In the steps view, turn the knob to choose the start; numbers
  with all four digits the same (1111, 2222, ...) are skipped, because they give 0.
- Touch the screen to switch to the **every-number** view, and back.
- In the every-number view, turn the knob to change the **base**, from 2 to 10.
- Touch the top line to switch between **four and three digits**.

## What you are seeing

- **Nixies:** tubes 1-4 show the number, with its leading zeros, in the current base; tube 6
  shows the step.
- **Dekatron:** a gauge of the steps so far, out of the most any start needs. It spins when the
  routine reaches a constant. If the routine ends in a cycle instead, the glow steps round the
  ring while the tubes show the cycle's members.
- **Touchscreen:** in the steps view, the digit tiles sort themselves and subtract, with the
  journey so far in a column on the left; its end, a fixed point or a cycle, is lit when a number
  comes back. In the every-number view, a bar chart of how many steps each start needs, with your
  start's bar lit, and where all the starts end.

## The mathematics

D. R. Kaprekar described the routine in 1949. Start from 3524:

| Step | High-first | Low-first | Difference |
|---|---|---|---|
| 1 | 5432 | 2345 | 3087 |
| 2 | 8730 | 0378 | 8352 |
| 3 | 8532 | 2358 | 6174 |
| 4 | 7641 | 1467 | 6174 |

6174 maps to itself: it is a **fixed point**, now called Kaprekar's constant. Two conventions
matter. Leading zeros are kept, so 0378 counts as a four-digit number (2111 → 2111 − 1112 =
0999 → 9990 − 0999 = 8991 → ...). And repdigits are excluded, since they give 0 at once.

With those rules, all 9,990 eligible starts reach 6174 within seven steps. The display's
every-number view counts them:

<figure class="tft">
<img src="../../assets/demos/kaprekar-all.png" alt="The every-number view: a bar chart of the 9,990 four-digit starts by the number of steps they need to reach 6174. 1 start needs 0 steps, 383 need 1, 576 need 2, 2,400 need 3, 1,272 need 4, 1,518 need 5, 1,656 need 6, and 2,184 need 7" width="320" height="240">
<figcaption>Every four-digit start in base 10, by steps to 6174. The touchscreen, rendered on a PC
from display firmware v0.3's own drawing code; not a recording.</figcaption>
</figure>

Why it works is a finite fact rather than a deep theorem. The difference of the sorted numbers
depends only on the differences between the digits, so there are only a few dozen distinct
values after the first step. Following them all shows that every path ends at 6174.

## Things to explore

The routine is a function on a finite set, so every start must end in a fixed point or a cycle.
Changing the base or the number of digits changes which:
- With **four digits**, only bases 5 and 10 end on a single constant. The other bases fall into
  cycles, some into two different ones.
- With **three digits**, even bases end on one constant (base 10: 495), and odd bases on a
  2-cycle.

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/kaprekar-base5.png">
<img src="../../assets/demos/kaprekar-base5.gif" alt="The steps view in base 5 with four digits: a journey that ends when 3032 comes back, 3320 minus 0233 giving 3032 again" width="320" height="240">
</picture>
<figcaption>Base 5, four digits: this journey ends on 3032, base 5's constant. The touchscreen,
rendered on a PC from display firmware v0.3's own drawing code; not a recording.</figcaption>
</figure>

## Under the hood

The arithmetic is done digit by digit in the chosen base. The statements about other bases come
from checking every start on a PC, as noted in the source:
[`modes/kaprekar.cpp`](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/src/modes/kaprekar.cpp).
