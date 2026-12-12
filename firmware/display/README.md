# Display firmware

ESP32 firmware for the ESP32-2432S028R display board ("CYD"), the instrument's sole I2C master. It
decides what is displayed; the controllers own timing and hardware state
([architecture](../../docs/architecture.md#ownership)).

**Version 0.9 (2026-12-11): running in the assembled display; the drift view checked in the
renderer with made-up numbers at 10, 60, 150 and 256 measurements.** The 10 measurements under
0.8 loaded unchanged. `DIAG:NVS?` after the update: 113 of 630 entries used, 517 free; a full
history takes about 130 and twice that while it is rewritten, inside the some 500 that NVS can use
(it keeps one of its five pages free).
The drift history keeps 256 measurements instead of 30, one per pixel column of the chart (about
8.5 months of daily syncs), then rolls. A 0.8 history loads as it is; going back to 0.8 would drop
a history of more than 30. New since 0.8:
* the drift chart's time axis grows with the history as before, and past about 80 days it is
  labelled by month instead of day; the markers shrink as the points crowd, and points outside the
  control limits are drawn last and never at the smallest size;
* the chart and `NTP:DRIF?` read the history in place: a copy of it (4 kB) on the loop's stack
  would not have been safe;
* `NTP:DRIF? [max]`: the newest 30 by default, as before, up to all 256;
* `DIAG:NVS?`: the room in the settings partition, and whether the last write of the history
  succeeded (the history is now a 4 kB blob there).

**Version 0.8 (2026-12-03): running in the assembled display (`*IDN?`, 2026-12-11).** The 2026-12-03 sync set the clock 161 ms off NTP but added no drift
measurement: something had set the clock less than 12 h before, which 0.7 did not report. New since
0.7:
* the drift view is a scatter against time: both axes fit the data (a week across at least), with
  the mean and individuals-chart (XmR) control limits, and the points outside them in red;
* 30 measurements kept instead of 14, and running statistics of every measurement since the last
  `NTP:DRIF:CLE` beside them, so what rolls off still counts toward the mean and the limits
  (`NTP:DRIF:STAT?`; seeded from the history at the first boot of 0.8);
* when a good sync adds no measurement, the drift view and `NTP:STAT?` say why (set too recently,
  set by hand, no RTC, time unset);
* a WWVB set is no longer accepted as the base of a measurement.

**Version 0.7 (2026-12-02): running in the assembled display, against Nixie firmware 0.2
(protocol 2; `NIX:STAT?` checked).** WWVB removed: the ES100 never received in the enclosure, and
the user dropped it ([hardware.md](../../docs/hardware.md#time-sources)). Gone: the reception
window, **Sync WWVB now** in the menu, the `WWVB` indicator, the `WWVB:*` commands and the WWVB
fields of `NIX:STAT?`. The Clock screen shows the last NTP sync and the daily sync time. The WWVB
settings are deleted from NVS at boot. NTP and the RTC are the time sources.

**Version 0.6 (2026-11-30): running in the assembled display. The first NTP sync succeeded on
the house network (RSSI −35 dBm; the RTC, last set by hand, was 118 ms fast), with no I2C errors
over the sync; the sync took about 50 kB of internal RAM at its peak (`DIAG:HEAP?` least free
281 kB before, 231 kB after), and the free RAM stayed 17 kB lower after the radio went off,
to be watched over the next syncs. Not yet seen: a drift measurement, a sync in the digits
modes, a WWVB window aborting a sync.** New since 0.5:
* network time: a daily NTP sync over the house Wi-Fi, beside WWVB, with the radio on only
  for the sync ([Clock and time sync](#clock-and-time-sync), Network time);
* the RTC's drift, measured at each sync against NTP: on the Clock screen, and as a history of the
  last 14 (touch the Clock screen);
* an `NTP` indicator in the status bar, and **Sync network now** in the menu.

**Version 0.5 (2026-11-29): running in the assembled display.** New since 0.4:
* a third optimization mode, Travelling salesman: 2-opt and Lin-Kernighan on the same cities, side
  by side, with the same work budget (knob: 10-500 cities);
* one rule for every mode that reaches an end: the result is held 8 s, in real time at any speed,
  before the mode starts over (`Mode::RESULT_HOLD_MS`). Collatz, Kaprekar, Bases and Simplex held
  3-5 s before, Annealing and Travelling salesman 6 s; Digits keeps its 10 s.

**Version 0.4 (2026-11-29): running in the assembled display. Simplex, Annealing and Pendulum
ran over SCPI with no I2C errors (with the digits of pi between them, which need the heap the new
modes free); the modes checked by the user on the display.** New since 0.3:
* two optimization modes: Simplex method and Annealing (knob regimes quench, good, slow, too hot);
* the pendulum swings 25° either way, where the small-angle period holds to 1.2 %; the dekatron
  still sweeps 90° either way.

**Version 0.3 (2026-11-28): running in the assembled display. All eleven modes ran over SCPI with no
I2C errors; sleep and wake checked over SCPI; touch and the modes checked by the user on the
display. WWVB reception not yet.** New since 0.2:
* full touch control: a bottom bar (`-` `<` `Menu` `>` `+`) and tappable menu rows;
* sleep after 5-60 min without knob or touch input;
* the four demos use the dekatron's effects: gauge, eye and spin;
* six new modes: logistic map, digits of pi and of e, pendulum, double pendulum, bases.

New in 0.2, since 0.1:
* the TFT and touch;
* the Nixie controller client and the DS3231 time;
* WWVB sync through the Nixie controller;
* the app layer, with the clock and four mathematical demos (plan §7.5);
* the SCPI commands for all of these.

Version 0.1's I2C path (the dekatron client) is unchanged in behaviour, now on a client shared
with the Nixie controller.

> [!WARNING]
> **At boot it lights the tubes.** In PRESET (the default) the app switches the Nixie HV on and
> lights the dekatron as soon as both controllers answer. For bench work where that is unwanted,
> send `DISP:MODE REMOTE` once; it is saved and holds across power-off.

## Build and flash

```
pio run -d firmware/display
pio run -d firmware/display -t upload --upload-port COMx
```

The platform is pinned to `espressif32@7.1.3` (Arduino core 2.0.17), and LovyanGFX to 1.2.30, as in
nanovolt-divider. Core logging is compiled out, because it would land in the SCPI response stream.
The firmware's own unsolicited lines start with `# `.

## I2C

* The bus is SDA = IO27 and SCL = IO18, on the module's SPI connector, at 100 kHz. The pull-ups are
  on the dekatron board and the RTC module ([i2c_protocol.md](../../docs/i2c_protocol.md)).
* IO18 is also the microSD clock. The card is held deselected, with its command line idle.
* **The controller client** ([`src/controller_client.h`](src/controller_client.h)) serves both
  controllers: the dekatron at 0x20 and the Nixie board at 0x21. Their framing and the first
  12 status bytes are the same.
  * **Every write is confirmed.** The client reads the 12-byte status header, writes the frame,
    and polls the header until `cmd_seq` moves on (up to 50 ms). The command's result is then
    `last_error`. A confirmed write costs about 4 ms of bus time.
  * **Bus failures are reported separately.** A missing ACK, a short read, or a status block from
    another module is `bus`. A write that never shows in `cmd_seq` is `timeout`.
  * **Status is read every 100 ms** from each controller. That keeps both master-loss timers fed
    (5 s) and gives the app the encoder count.
* **The RTC** (DS3231 at 0x68): its seconds register is read every 20 ms, and the change marks the
  second edge; the full time, the oscillator-stop flag (OSF) and the temperature are read at each
  edge. The RTC holds UTC.

## The app

Every input (encoder, touch, SCPI) goes through one path ([`src/app.h`](src/app.h)).

* **PRESET** (the default): the app owns the tubes.
  * It runs one mode. It switches the Nixie HV on, keeps the brightness, and lights the dekatron.
  * It never clears a latched fault by itself. A fault shows as a red indicator in the status bar
    and in `NIX:STAT?` or `DEK:STAT?`. To clear it, choose **Clear faults** in the menu (selected,
    it names the latched faults), or send `NIX:CLE` / `DEK:CLE`; in PRESET both clear whichever
    controller has a fault. The app then brings the tubes back, and a fault still present latches
    again.
  * A refused `HV_ON` is retried every 3 s. A dark dekatron is lit again every 15 s, up to 5 tries
    per mode change.
  * Frames go out only when they change, at most 25 per second.
* **REMOTE:** the host owns the tubes over SCPI. The app only draws the TFT (the latched Nixie frame,
  the dekatron state) and keeps polling.
* **Screen:** a status bar, the mode's area, and a bar of five buttons.
  * Status bar indicators: `NIX`, `DEK`, `RTC`, `NTP` and `REM`. Green is good, amber is
    off or not trusted, red is a fault or no contact. `NTP` is dim before its first sync, green
    within 26 h of the last, amber after, blue while a sync runs, and hidden with no network set.
  * The buttons, `-` `<` `Menu` `>` `+`, do everything the knob does. `-` and `+` are one detent
    down or up, `Menu` is a push (held 0.6 s, a long push), and `<` and `>` go to the previous or
    next mode. Changing mode
    also takes the display back to PRESET.
* **Encoder** (on the Nixie board, read from its status):
  * Push opens the menu, on release: Mode, Speed, Nixie bright, Screen bright, Sleep after, Night dark,
    Sync network now, Clear faults, Close. **Mode**
    opens the list of the thirteen modes, with Back at the end. While the menu is open the mode keeps
    running on the tubes, but its drawing is held; it repaints on close.
  * Turn moves through it; push picks. On the screen, a tap on a row picks it.
  * On Nixie bright, Screen bright or Sleep after, push (or tap) and then turn (or `-`/`+`) adjusts the value, and
    a second push saves it. Nixie bright sets the tubes only and Screen bright the TFT backlight only, each in steps of 8 (8-255; the screen shows each step as you turn); Sleep after is never, 5, 15, 30
    or 60 min.
  * **Speed:** a long push (held 0.6 s), or Speed in the menu, opens the speed screen; turn (or
    `-`/`+`) changes it, a push or tap closes it. Collatz, Kaprekar, Bases, Logistic, the two
    pendulums, Simplex, Annealing and Travelling salesman run at x1/4, x1/2, x1, x2, x4 or x8 (the pendulums in slow
    motion or fast); Digits, pi and Primes set the same rate their knob does. Kept for each mode in NVS; the clock has none
    (a long push there opens the menu). Nixie frames stay at most 25/s however fast a mode runs.
  * With the menu closed, turning goes to the mode.
  * One count per detent, clockwise up (Nixie firmware, measured on board 1).
* **Night hours** (PRESET only; on by default, 22:00-05:00 local, the user's night, 2026-11-28):
  at the start the tubes go dark, as in sleep below, and at the end they come back by themselves.
  A push or touch in between wakes them, and after 5 min without input they go dark again. A
  display switched on at night starts dark. Changing the setting takes effect at the next start or
  end, never under the operator's hand. The EXERCISE runs inside the night as usual. The menu's **Night dark** turns it on or off; `SYST:NIGHt` sets the hours.
* **Sleep** (PRESET only; REMOTE never sleeps): with no knob or touch input for the Sleep after
  time, the Nixie HV goes off and the dekatron goes dark. The TFT dims (backlight 30 of 255, a
  proposal, or Screen bright if that is lower) and shows the time. SCPI does not count as input. The first push, turn or touch only
  wakes it: the tubes come back, and the dekatron takes 5-10 s to strike and home. A nightly EXERCISE that is due still runs: the dekatron is lit for
  it and goes dark again afterwards.
* **Dekatron ring as mounted** (user, 2026-11-28): cathode 0 sits at about 12:30 seen from the
  front, and positions count clockwise. So the bottom of the ring is cathode 4.58
  (`app::DEK_BOTTOM`), and whole-cathode effects centre on 5. The pendulums use this, streaming fractional positions.

### Modes

A mode that reaches an end (a sequence that finishes, a search that converges) holds the result
8 s before it starts over (`Mode::RESULT_HOLD_MS`), in real time whatever the speed, so it can
be read; Digits holds 10 s after 10,000 digits.

| Mode | Nixies | Dekatron | TFT | Encoder / touch |
|---|---|---|---|---|
| Clock | Local `HHMMSS`; right points of tubes 2 and 4 lit for the first half of each second | Steps to the units of the seconds once a second (one turn per 10 s) | Time, date, UTC offset and DST, last NTP sync, RTC temperature and its last measured drift, the daily sync time. Drift view: the last 256 measurements in ppm against the date (up: the RTC runs fast), the newest orange, both axes fitted to the data (days, or months past about 80 days), the markers smaller as they crowd; from 5 measurements, the mean (solid) and the XmR control limits (dashed) of all since the last clear, points outside them red; the last in ppm and s/day with its interval and the RTC temperature; the count, mean and limits; why the last sync added nothing, if it did not | Touch: the drift view and back |
| Collatz | n, right-aligned | Gauge of log10 n (6 decades fill the ring); spins 2 turns on reaching 1 | The rule on top (even: n -> n/2, odd: n -> 3n+1), the branch just taken lit; under it the step's arithmetic (41 odd: 3x41+1 = 124); the trajectory, scaled to its length and peak | Turn: start value (restarts) |
| Primes | The last prime, held until the next (the count runs at 5 per second by default) | Gauge of the gap since the last prime (½ cathode per count, full at 20); spins once on a twin prime | Ulam spiral, primes lit; count, primes (twins), last prime | Turn: rate 1-20 per second |
| Kaprekar | Tubes 1-4 the number with leading zeroes (in base b), tube 6 the step | Gauge of the steps so far out of the most any start needs; spins once at a constant; steps round a cycle while the tubes show its members | Base 2-10, 3 or 4 digits, on the top line. Steps view: the number as digit tiles; copies slide into high-first order and then low-first, the difference appears under a line and becomes the next number; the journey so far in a column, its end (fixed point or cycle) lit when a number comes back. Every-number view (touch): the steps each start needs to its end, the current start's bar lit and labelled "your start", and where they end (a constant, or which cycle, with counts) | Steps view: turn for the start (repdigits skipped). Every-number view: turn for the base. Touch: the other view; touch the top line: 3/4 digits |
| Monte Carlo π | The estimate as `3.14159` (right point of tube 1) | Eye at the bottom of the ring, half-width = error × 50 cathodes (0.1-5): it closes as the estimate converges | Points in the unit square, quarter circle; points, estimate, error | Turn: 10-5000 points/s; touch the plot: restart |
| Logistic map | r on tubes 1-3 (`3.57`), x on tubes 4-6 (`.834`) | Gauge of x, 10 iterations/s | Two views, swapped by a touch: the cobweb (the parabola and y = x, the iteration as a staircase between them, newest steps bright, and x against time beside it), or the bifurcation diagram for r 2.50-4.00 with the current r marked and x followed on a strip. Period or "chaotic" in the header | Turn: r in steps of 0.01; touch: the other view |
| Digits of π, of e | The newest six digits, scrolling in from the right; the point after the leading 3 or 2 while it is in view | Moves the shortest way to the newest digit's cathode, at most 10 moves/s | How often each digit has come up, a white mark on each bar at the even-split count, and χ² against an even split (about 9 expected); the digits so far, then the first 9, "...", and the newest 27. A touch swaps the histogram for a page on how the digits are computed | Turn: 1-100 digits/s. After 10,000 digits it holds for 10 s, then starts over |
| Pendulum | L in m on tubes 1-3, T in s on tubes 4-6 (`1.00 2.01`) | A narrow wedge streamed at the bob's angle magnified 3.6 times: 90° either way of the true bottom (3 o'clock to 9 o'clock), period T = 2π√(L/g). A whole-cathode SWING cannot centre on the bottom, which falls between cathodes 4 and 5 | The pendulum at its true angle, 25° either way (where the small-angle period is 1.2 % short of the true one: 2K(sin 12.5°)/π = 1.0120), with the ends of the swing marked, and its phase portrait, from the same clock as the tube | Turn: L, 0.10-10.0 m |
| Double pendulum | The two arm angles in degrees, 0-359 | Narrow wedge (0.8 cathode) pointing where the lower arm points, streamed | Both arms and the lower bob's trail, a ghost started 0.0006° away, time, energy drift (`E drift`: the integrator's error, since energy is conserved), a bar of kinetic against potential energy, "diverged: t s" | Turn: start angle 30-179° (steps of 1); touch the picture: restart |
| Bases | Stars: the newest digits of 1/n. Pascal: row and count of nonzero entries (`85.086`) | Stars: moves to each digit's cathode (base b uses cathodes 0 to b−1). Pascal: gauge of the share of nonzero entries in the row being drawn | Stars: the digits of 1/n in base b joined in order on a circle of b points, the part before the repeat dim, the cycle orange and replayed in white; the expansion (`0.(142857)`) and why it ends or repeats; n runs 2-19. Pascal: Pascal's triangle mod b ending on a row with no zero mod b, so the pattern is complete (128 rows for 2, 4, 6, 8, 10; 125 for 5; 98 for 7; 81 for 3 and 9), scaled to the same height, 0 black and each remainder its own colour; prime, prime power or composite | Turn: base 2-10. Stars: touch the circle for the next n, the panel for Pascal. Pascal: touch for stars |
| Simplex method | Tubes 1-2 the pivot, tubes 3-6 the objective z, with the point placed for the problem's scale (`05 64.15`, `07 0125`) | Gauge of z against the optimum; one spin at the optimum, four when unbounded | Six problems, maximise c·x with A x ≤ b, x ≥ 0, b ≥ 0 (so the walk starts at the origin): plain (2 pivots), a long walk up a chain of uneven edges (5), degenerate (three lines meet at a corner on the way: the third of 4 pivots changes the basis, not the point), the Klee-Minty cube (all 8 corners, 7 pivots), a 3-variable polytope (3), unbounded (after 2). Two variables: the feasible polygon, every constraint's line faint, c, the level line c·x = z through the point, the path. Three: a parallel projection with height = z and each axis scaled to its range; before each pivot the view turns about the vertical so the next edge lies across the picture. The panel: pivot, entering and leaving variables, z, x, optimal / degenerate / unbounded | Turn: the problem. Touch: pause; while paused, a touch steps one pivot, a touch on the header resumes |
| Annealing | T on tubes 1-3 (`.300` to `.001`), E on tubes 4-6 (`.482`) | Gauge of T on a log scale: full at 0.3, empty at 0.001 | A random landscape (a weak bowl, eight Gaussian wells, two hills; E normalised to 0-1) as a heat map with ten contour bands. The walker starts outside the deepest well's basin. Metropolis: downhill always, uphill with probability exp(−ΔE/T); from 40 % of the schedule, every 5 %, back to the best point seen if the walker is somewhere worse (a blue jump); at the end 200 downhill-only steps from where it is. The trail, the latest rejected proposal in red, the best so far as a green cross; at the end the true minimum ringed and "found the global min", "frozen in a local min" or "too hot: never settled", judged by where the walker ends. T (log) and the spread of E against time; acceptance over the last 100 proposals, uphill moves taken, returns to the best point | Turn: the regime, on the same landscape and start: quench (T 0.01 to 0.001 in 1 s), good (0.3 to 0.001 in 10 s, the default), slow (0.3 to 0.001 in 30 s), too hot (0.3 to 0.2 in 10 s). Touch: a new landscape; a new one also follows 8 s after the end |
| Travelling salesman | The 2-opt tour's length on tubes 1-3, LK's on tubes 4-6, three figures each in widths of the map (`6.235.87`) | Gauge of how much longer the 2-opt tour is than LK's, 1 % per cathode (empty while LK's is the longer); one spin when both are done | N random cities and one random tour, solved twice side by side: 2-opt on the left (the first improving segment reversal from each city), Lin-Kernighan on the right (Johnson and McGeoch's form: chains of up to 50 flips, 5 candidates at the first two levels, 1 deeper). Both use each city's 8 nearest neighbours and a queue of cities to look at, and get the same work budget, 0.016 N units a ms at x1 (a unit: one distance, or one pair of cities swapped). A search runs at once and is then paid for from the budget; its move appears when paid. For 0.4 s after a move, the edges it removed are drawn dark red and those it added green. While a search costing more than 200 units is paid for, the city it starts from is ringed in yellow and a yellow bar under the map fills; on the LK side its trial chains are replayed in yellow, in step with the payment. Under each map: the length, moves, work, and "last k-opt" (LK) or "local opt" when no move improves; at the end the 2-opt tour's excess over LK's | Turn: N = 10, 20, 30, 50, 75, 100, 150, 200, 300, 400 or 500 (the same seed, so the same cities and more of them). Touch: new cities; new ones also follow 8 s after both are done |

* **Dekatron effects in the modes.** GAUGE, EYE and WEDGE are streamed: they are sent only when the
  value changes, at most 20 times a second. SPIN is one-shot, and is skipped while a spin is still
  running. Every mode change sends `STOP` first, so no effect outlives its mode.
* **Double pendulum numerics:** equal arms of 1 m and masses of 1 kg, RK4 in 2 ms steps, in single
  precision. A PC run of the same code in float32 (2026-11-28):

  | Start angle | Ghost diverges after | Energy drift after 60 s |
  |---|---|---|
  | 60° | never: the motion is regular | 7×10⁻⁶ |
  | 120° | 10.1 s | 4×10⁻⁵ |
  | 170° | 5.5 s | 2×10⁻⁴ |
* **Simplex numerics:** a dense tableau in single precision, Dantzig's rule (most negative reduced
  cost) with Bland's lowest index on ties, so the degenerate problem cannot cycle. The corners are
  found by solving every n-subset of the constraints and keeping the feasible ones. All six
  problems were checked on the PC against scipy's `linprog` and against brute-force vertex
  enumeration in exact arithmetic (2026-11-29). Optima: 30, 72.88, 46, 125 (z of the Klee-Minty
  cube, after 7 pivots through all 8 corners), 32; the sixth is unbounded.
* **Annealing:** 500 proposals a second at x1, steps of 0.015 + 0.12√T in each direction
  (reflected at the edges), T = T0 · (T1/T0)^(t/length). A Python model of the mode (2026-11-29,
  30 random landscapes each, judged by the polished end point within 0.01 of the minimum) found
  the deepest well 3 times with the quench, 29 with good, 30 with slow and 8 with too hot; good
  without the returns to the best point, 22. Judged by the best point seen instead, too hot
  succeeded 30 times out of 30 (a hot random walk that remembers is a random search), which is
  why the end point is judged.
* **Travelling salesman:** the firmware's own code, compiled on the PC (2026-11-30; 30 random sets
  of cities for each N), against the shortest tour proven by an exact solver
  ([`tools/tsp_exact`](../../tools/tsp_exact/README.md): HiGHS, subtour constraints added as
  needed; 328 of the 330 sets proven: one set of 400 not within 4 h, and no result recorded for one set of
  500), on average:

  | N | 10 | 20 | 50 | 100 | 200 | 500 |
  |---|---|---|---|---|---|---|
  | 2-opt above the optimum | 0.3 % | 2.3 % | 6.0 % | 7.1 % | 8.2 % | 11.5 % |
  | LK above the optimum | 0.0 % | 0.0 % | 0.5 % | 1.0 % | 1.3 % | 1.5 % |
  | sets ending on the optimum, 2-opt / LK | 25 / 30 | 8 / 29 | 0 / 18 | 0 / 2 | 0 / 0 | 0 / 0 |
  | 2-opt's work (units) | 180 | 490 | 1.8 k | 4.9 k | 14.8 k | 74 k |
  | LK's work (units) | 1.1 k | 3.1 k | 13.6 k | 40 k | 99 k | 399 k |
  | LK when 2-opt is done | 21 % | 30 % | 33 % | 26 % | 25 % | 27 % |

  So 2-opt finishes first, and LK is behind at that moment; it spends 5-8 times the work and ends
  shorter. On a 6 × 6 grid from 20 random tours LK found the optimum 18 times and 2-opt twice; on
  40 points on a circle both found it every time; over the same 30 sets for each N the 2-opt tour ended longer than LK's by 5.5 % at N = 50, 6.8 %
  at 200, 8.2 % at 300, 9.7 % at 400 and 10.0 % at 500 (work 74 k against 399 k at 500, so about
  9 s for 2-opt and 50 s for LK at x1); every tour stayed a valid permutation, and the running
  length agreed with a recount to 2×10⁻⁵. One LK search from one city can cost up to about
  15,000 units at N = 200 and 39,000 at 500 (seconds at x1): that is the time the replay of its
  trial chains fills, using at most 1,322 of the 2,048 events kept per search on the PC. Cities
  are 16-bit; the cities, neighbour lists, tours and the LK search (about 38 kB at N ≤ 500) are
  allocated when the mode starts and freed when it ends, with the 23 kB map sprite.
* **The spigots** compute 10,000 digits live, in integer arithmetic. π uses Rabinowitz and Wagon's
  algorithm in Dik Winter's form: four digits a pass, 35,028 terms (140 kB on the heap in 16 kB
  blocks, freed on leaving the mode). e uses the mixed-radix spigot with 3,300 places. Checked
  on the PC against reference values (2026-11-28): all 10,000 digits of each are correct, and π's
  largest intermediate value is 1.38×10⁹, inside 32 bits. On the display, the tubes matched the
  reference at 85, 165 and 245 digits in both modes.

* **Overflow is never wrapped (plan §6).** A Collatz value over 999999 blanks the tubes, flags it
  on the TFT, and moves on to the next start value. The prime count stops at 999999 and says so.
* **Time not set** (no RTC with OSF clear, and no SYST:TIME/DATE or NTP since boot): the
  clock blinks `000000`, and the TFT says how to set it.

### Clock and time sync

* **Local time** = UTC + the standard offset (`SYST:TZ`), plus one hour under the US rule when
  chosen. The US rule runs from 02:00 local standard time on the second Sunday of March to 02:00
  local daylight time on the first Sunday of November (15 U.S.C. 260a).
* **Network time** (user, 2026-11-30): NTP over the house Wi-Fi, the time source since WWVB
  was dropped (0.7).
  1. **The network** is set once over USB, `SYST:WIFI "ssid","password"`, and saved in NVS (in the
     clear; never reported back). Until then nothing here runs, and the radio stays off.
  2. **When:** once a day at the NTP time (`NTP:TIME`, 04:15 local by default), or at the first pass after it on a display switched on later. A sync day runs from
     that time to the next, so reboots do not repeat it. With the time unknown it is tried 5 s
     after boot. It runs in PRESET and REMOTE, asleep or not, and leaves the tubes lit.
  3. **The radio is on only during a sync:** station mode, connect, ask the server (lwIP's SNTP),
     then Wi-Fi off and its stack freed. A mode change aborts a running sync, so the mode gets the
     RAM.
  4. **Setting the clock:** at the next second boundary after the answer, written to
     the RTC there. lwIP's SNTP as built does not correct for the round trip, so the time is late
     by the one-way network delay.
  5. **Failures** (`NTP:STAT?`): `no_wifi` (not connected in 20 s), `no_reply` (no answer in
     40 s: lwIP sends the first request 0-5 s after it starts and asks again after 15 s),
     `low_heap` (not started: under 60 kB of internal RAM free, or no 16 kB block; the digits
     modes hold 140 kB), `radio`, `aborted`. A failed sync is tried again after 10 min, up to 6 times
     a day.
  6. **RTC drift:** each sync first measures the clock against NTP. If the clock was last set by NTP
     (a hand-set time is good only to a second; WWVB sets counted up to 0.7) 12 h or more before,
     with the RTC carrying it, that difference over the interval is the RTC's drift. A manual sync or
     a hand set therefore starts the next interval over. Otherwise `NTP:STAT?` and the drift view
     say why nothing was added. The last 256 are kept in NVS with the RTC temperature (`NTP:DRIF?`).
     Running statistics of every measurement since the last `NTP:DRIF:CLE` are kept beside them
     (`NTP:DRIF:STAT?`), so the measurements that roll off still count. From 5 measurements the
     view draws the individuals-chart (XmR) limits, the mean ± 2.66 × the mean moving range. The
     moving range follows day-to-day scatter, not a slow trend such as ageing. The usual rule asks
     20-25 points before limits are trusted. Clear the statistics when the RTC or its battery
     changes. The timekeeper finds the RTC's second edge to within its 20 ms
     poll, so a day's measurement resolves about 0.2 ppm. No spec band is drawn until the fitted
     chip's marking (DS3231SN or DS3231M) is read: their datasheets differ.
* **Dekatron EXERCISE:** the clock's 1 step/s counts as slow running, so the controller raises
  `exercise_due`. When it is due, the app sends `EXERCISE` (20 min at 200 steps/s) at the nightly
  exercise time. Mode moves are held while it runs.

### Settings

They are kept in NVS (namespace `und`) and survive power-off and reflashing.
* **Saved:** the mode, PRESET/REMOTE, Nixie and screen brightness, sleep time, night hours, time zone and DST rule, the time
  of the last good NTP sync, the network, the NTP server and time,
  when and by what the clock was last set, the drift history, and the touch calibration.
* **Proposed defaults, not measurements:**
  * EXERCISE at 04:30;
  * NTP sync at 04:15, server `pool.ntp.org`;
  * Nixie brightness 255; screen brightness 255 (user, 2026-11-30);
  * sleep: never, until chosen;
  * UTC with no DST until `SYST:TZ`.
* **The network limits are proposals too** (20 s to connect, 40 s for
  an answer, 60 kB and a 16 kB block of RAM, retry after 10 min, 6 a day, 5 s after boot):
  `DIAG:HEAP?` measures the RAM on the display, with and without a sync running.
* **WWVB (0.2-0.6), dropped 2026-12-02.** A nightly window (01:00-04:00) switched both HV supplies
  off, darkened the tubes, turned the backlight off and paused the bus, then had the Nixie
  controller run the ES100. In the enclosure it never decoded a frame: first nightly window
  (2026-11-28/29) `timeout` after 81 attempts; 2026-11-29 at dawn, with the backlight at 200 and
  then off, and with the DS3231's 32K and SQW outputs off (`RTC?` control 0x1C, status 0x00), none
  good; the second nightly window (2026-11-29/30, v0.5), a night on a clean bench supply, and the
  enclosure open, none good either (user). The same carrier received 20 cm outside the enclosure.
  The tests and the decision: [hardware.md](../../docs/hardware.md#time-sources). The 32K and SQW
  outputs stay off.

### Touch and orientation

The screen runs at rotation 3, landscape turned 180 degrees from the module's usual way, as it
sits on the front plate (user, 2026-11-28). The default touch mapping was measured on this
display with the corners held (2026-11-28): the touch axes are swapped against the screen's, so
nanovolt-divider's default does not fit. To calibrate, hold the screen at power-up or send `DIAG:TOUC:CAL`, then tap the three
crosses. `DIAG:TOUC?` reports the raw and mapped coordinates.

## Host interface (SCPI)

USB serial at 115200 baud, one program message per line. The parser is nanovolt-divider's:
* `;` separates commands, and a leading `:` is optional.
* Headers work in long or short form, in any case.
* Errors go to the queue (`SYST:ERR?`), never to the response stream.

The spellings follow the drafts in [host_interface.md](../../docs/host_interface.md). Values out of
range are sent on to the controller, which rejects them (`range`); nothing is clamped. Only a number
that cannot fit its field at all is refused locally (-222). **Output commands** (`NIX:` and `DEK:`
except `PING`, `CLEar` and the queries, and `DIAG:DEK:RAW?`) need `DISP:MODE REMOTE`. In PRESET they get
-221, `Settings conflict;display in PRESET mode`.

| Command | Does |
|---|---|
| `*IDN?` | `UND,Universal Nixie Display,<MAC>,<version>` |
| `SYST:ERR?` | Next queued error. Controller results come back as `-200,"Execution error;dekatron <error>"` (or `nixie`); a bus failure as `-240,"Hardware error;dekatron I2C"` or `...;dekatron no confirmation"` |
| `DISP:MODE PRES\|REM`, `DISP:MODE?` | Ownership of the tubes; saved |
| `DISP:PRES CLOC\|COLL\|PRIM\|KAPR\|PI\|LOG\|DIGP\|DIGE\|PEND\|DPEN\|BAS\|SIMP\|ANN`, `DISP:PRES?` | Run a mode; also selects PRESET; saved |
| `DISP:SPEed i`, `DISP:SPEed?` | The current mode's speed, 0 to count-1 (x1/4 ... x8, or the mode's rates), saved per mode; -221 in a mode with none. The query gives `index,count,label`, `-1,0,none` without |
| `DISP:BRIG d`, `DISP:BRIG?` | TFT backlight while awake, 8-255 (saved; default 255). Asleep it is at most 30 |
| `DISP:SLEep`, `DISP:WAKE`, `DISP:SLEep?` | Sleep now (PRESET only, else -221); wake; `1` while asleep |
| `SYST:SLEep 0\|5\|15\|30\|60`, `SYST:SLEep?` | Minutes without knob or touch input before sleep; 0 never; saved |
| `SYST:NIGHt h,m,h,m` / `SYST:NIGHt ON\|OFF`, `SYST:NIGHt?` | Night hours, local time (setting them turns them on); `?` gives `ON\|OFF,h,m,h,m`; saved |
| `SYST:TIME h,m,s`, `SYST:TIME?` | UTC time of day, written to the RTC (the date is kept; 2000-01-01 if none is known) |
| `SYST:DATE y,m,d`, `SYST:DATE?` | UTC date, 2000-2099 (the time of day is kept) |
| `SYST:TZ min[,US\|NONE]`, `SYST:TZ?` | Standard offset from UTC in minutes (-720 to 840), and the DST rule |
| `RTC?` | `<UTC ISO 8601 or ->,<osf 0/1>,<temp °C>,<present 0/1>,<control 0x0E>,<status 0x0F>` (the app keeps the 32K and SQW outputs off) |
| `SYST:WIFI "ssid"[,"password"]` / `SYST:WIFI OFF`, `SYST:WIFI?` | The network for NTP, saved. No password: an open network; else 8-64 characters; neither may contain `"`. `?` gives `"ssid",<1 if a password is saved>` or `OFF`, never the password |
| `NTP:SYNC` | Sync now (-200 with no network set, short of RAM, or while one runs) |
| `NTP:ABOR` | Cancel a sync (one already setting the clock finishes) |
| `NTP:STAT?` | `<phase>,<last result>,<last sync UTC>,<clock minus NTP in ms, or ->,<RSSI dBm at the last connect, or ->,<drift measure>,<base source>,<base age s>`; phases `idle`, `connecting`, `asking`, `setting`. Drift measure: what the last good sync did with its difference, `added`, `short` (the clock set under 12 h before), `not_ntp` (last set by hand or WWVB), `no_rtc`, `unset`, or `none` (no good sync since boot); measured against the set by `<base source>` (`ntp`, `manual`, `wwvb`, `none`) `<base age>` before |
| `NTP:TIME h,m` / `NTP:TIME OFF`, `NTP:TIME?` | The daily sync, local time; OFF stops it (a display that does not know the time still tries) |
| `NTP:SERV "host"`, `NTP:SERV?` | NTP server, saved |
| `NTP:DRIF? [max]` | The drift history, the newest 30, or `max` of them up to all 256: the count, then for each, newest first, `utc,delta_ms,interval_s,ppm,temp_c`. The whole history is about 12 kB, a second on the port, and the display waits on it meanwhile |
| `NTP:DRIF:STAT?` | Every measurement since the last clear: `count,since_utc,mean_ppm,sd_ppm,mr_bar_ppm,lcl_ppm,ucl_ppm` (`-` where too few; the limits from 5) |
| `NTP:DRIF:CLE` | Forget the drift history and its statistics (after the RTC or its battery changes) |
| `DIAG:HEAP?` | Internal RAM free, its largest free block, and the least free since boot, in bytes |
| `DIAG:NVS?` | The settings partition in 32-byte entries, `used,free,total,namespaces`, then `1` if the last write of the drift history succeeded, else `0`. A full history takes about 130 entries, twice that while it is rewritten |
| `NIX:HV ON\|OFF` | `HV_ON` / `HV_OFF` |
| `NIX:RAW "012345"[,points]` | `FRAME`, tube 1 first; `-` or a space is dark; points as a number (`0x` for hex), bit 2(t-1) left and 2(t-1)+1 right point of tube t |
| `NIX:BRIG d`, `NIX:BRIG?` | REMOTE: `BRIGHTNESS` (0 or 8-255, judged by the controller). PRESET: the saved brightness, 8-255 |
| `NIX:CLE`, `NIX:PING` | `CLEAR_FAULT`, `PING`. In PRESET, `NIX:CLE` and `DEK:CLE` clear both controllers (as the menu) |
| `NIX:STAT?` | The decoded status block as `key=value` fields, named as on the controller's console |
| `DEK:LIGHt`, `DEK:DARK`, `DEK:HOME`, `DEK:STOP`, `DEK:CLEar`, `DEK:EXERcise`, `DEK:PING` | As the ops |
| `DEK:POSition k[,SHORt\|FWD\|REV]` | `MOVE_TO` |
| `DEK:STEP n` | `MOVE_RELATIVE` |
| `DEK:ROTate r` | `ROTATE`, in steps/s with decimals |
| `DEK:MOTion rate,accel` | `SET_MOTION` |
| `DEK:EFFect SWING,centre,amp,period_s` / `BOUNCE,a,b,rate` / `SPIN,start,end,accel,turns` | Local animations |
| `DEK:WEDGe a,b[,rate]` / `DEK:EYE centre,half_width[,rate]` / `DEK:GAUGe v` | In cathodes, 0.01 resolution. The rate defaults to 2000 steps/s |
| `DEK:IDXcheck open_ms,limit_ms` | `SET_INDEX_CHECK` |
| `DEK:STATus?` | The decoded status block as `key=value` fields, named as on the controller's console |
| `DIAG:I2C?` | Bus counters since boot, `dek_*` then `nix_*` |
| `DIAG:DEK:RAW? "hex"` | Sends any frame and returns the controller's verdict, e.g. `bad_len` (error-path tests) |
| `DIAG:DEK:POLL ON\|OFF` | Stops the dekatron status polling, to test master loss |
| `DIAG:TOUC:CAL`, `DIAG:TOUC?` | Touch calibration; `0` or `1,raw_x,raw_y,x,y` |
