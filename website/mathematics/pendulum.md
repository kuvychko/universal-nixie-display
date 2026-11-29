---
description: A pendulum on a ring of glow. The dekatron swings with the simulated bob, the Nixies show its length and period, and the screen draws its phase portrait.
image: assets/demos/pendulum.png
image_alt: "The pendulum demonstration's touchscreen: a pendulum and its phase portrait, a circle traced by an orange dot"
---

# Pendulum

**How does a pendulum's length set its period, and why does its motion trace a circle?**

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/pendulum.png">
<img src="../../assets/demos/pendulum.gif" alt="The pendulum demonstration's touchscreen, animated: a bob swings 90 degrees either way below its pivot, and beside it a dot runs round a circle, its phase portrait, angle across and speed up; underneath, L = 1.00 m and T = 2 pi sqrt(L/g) = 2.01 s" width="320" height="240">
</picture>
<figcaption>A 1 m pendulum, period 2.01 s. The Nixies show <code>1.002.01</code>, and the dekatron's glow
swings in step with the bob. The touchscreen, rendered on a PC from display firmware v0.3's own
drawing code; not a recording.</figcaption>
</figure>

## Try it on the display

- Choose **Pendulum** in the menu.
- Turn the knob to change the length, from 0.10 m to 10.0 m in twenty steps. The period follows.
- A long push sets the speed, from slow motion (a quarter) to eight times as fast.

## What you are seeing

- **Nixies:** the length L in metres on tubes 1-3, and the period T in seconds on tubes 4-6, as
  in `1.00 2.01`.
- **Dekatron:** a narrow wedge of glow at the bob's angle, swinging from 3 o'clock to 9 o'clock
  round the bottom of the ring. The motion is computed on the ESP32 and streamed to the tube: the
  glow *is* the pendulum.
- **Touchscreen:** the pendulum, and its **phase portrait** (angle across, angular speed up),
  both driven by the same clock as the tube.

## The mathematics

For small swings, a pendulum of length *L* has the period

> *T* = 2π √(*L*/*g*)

with *g* = 9.80665 m/s². The mass does not appear, and neither does the size of the swing. A
1 m pendulum takes 2.01 s; four times the length doubles the period.

In the phase portrait the motion becomes a closed curve. Angle and angular speed rise and fall a
quarter of a period apart: when the bob is at the end of its swing it stops, and it is fastest at
the bottom. Scaled to their peaks, they trace a circle once a period. Energy moves back and forth
between height and speed, and the closed curve is the record of that exchange.

!!! note "A small-angle pendulum, swinging wide"
    The display uses the small-swing formula, and moves the bob as an exact sine wave, but it
    swings it 90° either way so the glow covers half the ring. A real pendulum that swings that
    far is slower: the period grows with the amplitude, and at 90° it is about **18 % longer**
    (1.18 × 2.01 = 2.37 s for 1 m). Its phase portrait is no longer an ellipse, either. So the
    display shows the textbook model, not the true large-swing motion. The
    [double pendulum](double-pendulum.md) is integrated in full.

## Things to explore

- Find the length with a period of about 2 s (1 m: early metre definitions were proposed this
  way), and the length at which the period is 1 s.
- Compare 0.25 m, 1 m and 4 m: the periods are in the ratio 1 : 2 : 4.
- Watch the glow and the phase portrait together: the dot on the circle is at the top or the
  bottom exactly when the bob passes the lowest point.

## Under the hood

The ring is mounted with cathode 0 at about 12:30 seen from the front, so the bottom of the ring
lies between two cathodes, at 4.58. Effects that work in whole cathodes cannot centre on it, so
the display streams the wedge's fractional position itself, up to 20 times a second. Source:
[`modes/pendulum.cpp`](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/src/modes/pendulum.cpp).
