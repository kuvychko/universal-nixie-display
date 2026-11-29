---
description: Two double pendulums started 0.0006° apart. For a few seconds they move as one, then go their own ways. Chaos, on a ring of glow.
image: assets/demos/double-pendulum.png
image_alt: "The double pendulum demonstration's touchscreen: two arms and the trail of the lower bob, a ghost pendulum, and the time they diverged"
---

# Double pendulum

**How can two nearly identical starts lead to completely different motion?**

<figure class="tft">
<picture>
<source media="(prefers-reduced-motion: reduce)" srcset="../../assets/demos/double-pendulum.png">
<img src="../../assets/demos/double-pendulum.gif" alt="The double pendulum demonstration's touchscreen, animated: a pendulum of two arms, released from 170 degrees, whirls and flips, leaving a dotted trail; a blue ghost pendulum started 0.0006 degrees away follows it exactly at first, then separates; the panel reports diverged: 5.5 s, the energy drift and the balance of kinetic and potential energy" width="320" height="240">
</picture>
<figcaption>Released from 170°: the ghost separates after 5.5 s. The touchscreen, rendered on a PC from
display firmware v0.3's own drawing code; not a recording.</figcaption>
</figure>

## Try it on the display

- Choose **Double pendulum** in the menu. Both arms start at rest at the same angle, 120° by
  default.
- Turn the knob to change the start angle, from 30° to 179°, one degree a detent; each change
  starts the motion again.
- Touch the picture to start again from the same angle.
- A long push sets the speed, from slow motion to eight times as fast.

## What you are seeing

- **Nixies:** the two arm angles in degrees, 0-359, the upper arm on tubes 1-3 and the lower on
  tubes 4-6.
- **Dekatron:** a narrow wedge of glow pointing where the lower arm points, streamed as it
  moves.
- **Touchscreen:** both arms and the lower bob's trail. A **ghost** pendulum (blue) starts with
  its lower arm 0.0006° away. The panel shows the time, the energy drift, a bar of kinetic against
  potential energy, and, once the two lower bobs are more than an arm's length apart, the time
  they **diverged**.

## The mathematics

A double pendulum is fully deterministic: the same start always gives the same motion. Yet at
large angles it is **chaotic**. Any small difference in the start grows roughly exponentially,
until the two motions have nothing in common. In practice its future can be predicted only as
far as its start is known.

The ghost makes this visible. Started a ten-thousandth of a degree away, it is indistinguishable
from the real pendulum for a while, then suddenly isn't. The bigger the swing, the sooner:

| Start angle | Ghost diverges after | Energy drift after 60 s |
|---|---|---|
| 60° | never: the motion is regular | 7 × 10⁻⁶ |
| 120° | 10.1 s | 4 × 10⁻⁵ |
| 170° | 5.5 s | 2 × 10⁻⁴ |

*From a PC run of the display's code in the same single precision, 2026-11-28.*

At small angles the double pendulum behaves like two coupled ordinary pendulums. Its motion is
regular, and the ghost never separates.

## Is it chaos, or numerical error?

Both pendulums are computed numerically, so rounding errors could in principle be mistaken for
chaos. Two checks guard against that:
- **Energy.** With no friction, the total energy should stay constant. Its drift measures the
  integrator's own error, and it stays tiny: a few parts in ten thousand after a minute even at
  170°.
- **The size of the nudge.** The ghost starts 10⁻⁵ radian away, a hundred times the roughly
  10⁻⁷ radian of single-precision rounding. The separation you see comes from the nudge, not from
  the arithmetic.

## Things to explore

- Lower the start angle step by step and find where the ghost stops separating.
- Watch the energy bar: kinetic and potential energy trade places, while their sum stays put.
- Touch to restart and check that the motion repeats exactly: deterministic, yet unpredictable.

## Under the hood

Equal arms of 1 m and equal masses of 1 kg, no friction, integrated with fourth-order Runge-Kutta
in 2 ms steps, in single precision. Source:
[`modes/double_pendulum.cpp`](https://github.com/kuvychko/universal-nixie-display/blob/main/firmware/display/src/modes/double_pendulum.cpp).
