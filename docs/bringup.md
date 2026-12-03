# Bring-up

Section-by-section procedures and acceptance results. Raw measurements go in
`characterization/<module>/` as dated files; this document records the procedure and the verdict.

## Dekatron controller/PSU (Phase 1D)

One PCB, brought up in order. Keep MCU outputs in defined states during power tests. Any external
bench-HV connection must not back-feed the onboard converter. Use rated probes for HV. The board
is populated section by section, each followed by its bring-up step, using the
[assembly and bring-up checklist](../hardware/dekatron/assembly.md).

| Step | Section | Acceptance | Result |
|---|---|---|---|
| −1 | Before ordering boards | Print the PCB 1:1 and lay a real RP2040-Zero on the U301 footprint: castellations centred on their pads, USB toward the board edge | — |
| 0 | All harnesses, unpowered, tube removed | Continuity from each board pad to its far end per [hardware.md Harness landings](hardware.md#harness-landings-d14); for `TUBE`, to the socket pins per [A101 pinout](hardware.md#a101-pinout): anode 8, index K1 13, G1 5, G2 10, and RTN to each of the nine cathodes tied at the socket (1-4, 6, 7, 9, 11, 12), none of them to K1. Socket numbering is easy to mirror (top vs. underside view). No pad-to-pad shorts, especially anode to anything | **`TUBE` harness works** (2026-10-09): the same harness passed the 0b bench test. K1 to RTN open (2026-10-24, meter, tube removed), which the bench test could not show since it tied them together |
| 0b | Optional: A101 bench test on the harness, before the board ([below](#optional-a101-bench-test)) | Strikes at ≤ 450 V; steps both ways with ~−50 to −65 V guide pulses; glow reaches K1 once per 10 steps | **Tube and harness work** (2026-10-09): strikes at 289 V (reliably at 300 V), steps both ways without missed steps at 386-400 V; see results below |
| 1 | 12 V input, 5 V and 3.3 V rails | Rails in tolerance, no back-feed from USB | **Pass** (2026-10-24, board 1): buck 4.98 V (design 4.95 V), +3V3 3.31 V, 6 mA from 12 V; HV_EN at 0 V with JP101 lifted; USB only: +5V and VIN_PROT 0.04 V. [Log](../characterization/dekatron/2026-10-24_assembly_log.md) |
| 2 | HV converter with the tripler connected, link LK4 open, HV dummy load (Yageo HHV-50 1M, off-board) soldered across TP108 and GND. **Never power the boost with LK3 open** (feedback and OVP sense HV) | Output, ripple, startup overshoot, load response, temperature, input power, discharge time recorded within limits defined in 1B; power-up inductor current; OVP trips (lift the feedback string's top resistor with HV inhibited, then release) | **Partial** (2026-10-24, board 1): regulates at 449 V (design 451.0 V), V_B 152 V, 0.45 W in at 12 V (≈ 79 %), HV_STACK below 50 V in 0.67 s with the 1M load; JP101 and firmware inhibit confirmed; OVP trips at ≈ 545-546 V (board peak 549.4 V, design 543.7 V) and the firmware latches HV off. **Deferred:** ripple, overshoot, inductor current, load response, temperature, V_B discharge. [Log](../characterization/dekatron/2026-10-24_assembly_log.md) |
| 3 | Bias/guide drive and index sensing | Guide waveforms and index signal at 3.3 V as designed | **Partial** (2026-10-25, board 1): RTN 49 V, G+ 89.3 V (40.3 V above RTN); each guide 0 V when driven; tube strikes, NDX 2.83 V with the glow on K1; steps both ways with exact index counts up to 200 steps/s (500 µs phase). With the tube lit HV first sat at ≈ 415 V, PGOOD low, COMP at its clamp: the cycles ended early at ≈ 0.29 A, below the current limit, on noise at the CS pin. Fixed on board 1 (2026-10-26) with 470 pF at U106's CS pin, 470k across R111 (199 kHz) and 1 Ω across R117 (0.18 Ω): **452.7 V, PGOOD high, COMP 1.94 V**, 0.82 W in (see [hardware.md](hardware.md#hv-boost-stage)). **Open:** guide waveforms deferred (scope); reset check of the guide driver bases. A G1-K4 leak inside the tube (96.6 kΩ, bare tube) cleared during the HV runs. [Log](../characterization/dekatron/2026-10-24_assembly_log.md) |
| 3a | Step-rate and guide-phase limits (speed sweep, separate experiment) | Find where counts are lost vs. rate and phase, both directions | **Done** (2026-11-12, board 1, 453 V): clean for phases 50-500 µs up to 3000 steps/s (highest tried) with rest ≥ 67 µs; steps lost at 30 µs phase (1-9 per 1000) and 20 µs (39-299 per 1000) at any rate, miscounts at rests of 33-50 µs. K1 index valid from 30-40 µs after the guide releases. HV 452-453 V and PGOOD high throughout. [Log](../characterization/dekatron/2026-11-12_speed_sweep.md). Follow-up (2026-11-15, 452.6-454.1 V): 50 µs phase clean at 4000 steps/s (rest 100 µs) and fails at 5000 (rest 50 µs, 9-14 steps lost per 1000); 40 µs phase marginal (1 step lost in 3 of 18 runs, rev only). [Log](../characterization/dekatron/2026-11-15_speed_sweep.md). Guide overlap (2026-11-15, 100 µs solo, 2000 steps/s): clean from 100 µs of overlap down to a 20 µs gap with neither guide on, fails at a 30 µs gap, and from 50 µs the glow falls back to its cathode; two-phase steps (no overlap) at 50 µs clean up to 5000 steps/s. The controller keeps the three-phase step. [Log](../characterization/dekatron/2026-11-15_overlap_soak.md) |
| 4 | Firmware motion | Homes, steps both ways, holds positions, reports faults. Power-up: note whether two cathodes glow at switch-on and that homing clears it. Strike time in a dark enclosure within 5 s. Static-glow protection (plan §5): the tube goes dark at the hold limit (30 min); no idle timeout (user, 2026-11-12) | **Motion done** (2026-11-13, board 1, 453 V, controller firmware v0.1 over the USB console): strike and home in 0.2 s (room light); five moves (shortest path, forced direction, ±relative) end on the commanded cathode; rotate at 200, −2000 and 1.5 steps/s, swing, bounce, arc, gauge and a 30-turn spin to 2000 steps/s and back, each stopped cleanly; 1761 index passes expected, 1761 seen, no mismatch; out-of-range and HV-on `bootsel` refused; PGOOD high throughout. Two firmware bugs found and fixed on the way (a clock-stamp wrap that faulted `LIGHT` at once, and 8-bit rate bins). Wedge (2026-11-13): solid, fractional-bookend, slow, across-K1 and full-ring wedges, a centred eye opening and closing with 234 in-place updates, and a gauge ramp; 8573 of 8573 index passes, no mismatch; smooth and even by eye (user). Showcase rehearsal (`tools/dekatron_showcase.py`, 1:30): a late index (glow on K1 more than 100 µs after release, about 1 in 14000 passes, with the glow turning back next to K1) stopped the eye; fixed with a recheck 170 µs after release and an immediate re-home for effects; then 14068 of 14068 passes, one late arrival caught. Periodic index check and skip recovery (2026-11-14, firmware 0.2): no unintended mismatch; an injected lost step caught 58 s later (limit 60 s) and recovered in 100 ms; a blinded index went dark with `index_lost` after 3 re-homes ([log](../characterization/dekatron/2026-11-14_index_check.md)). Soak (2026-11-15, firmware 0.2, 452.3-454.5 V): one hour of rotation at 2000 steps/s, 30 min each way, 710,471 index crossings checked, **0 skips**; 5 sense misses (re-homed at offset 0) and 27 late indexes, both from the 100 µs index sample, not the glow ([log](../characterization/dekatron/2026-11-15_overlap_soak.md)). **Still to do:** watch for a double glow at switch-on, strike time in a dark enclosure, hold limit, fault paths, master loss and the I2C bench test (`tools/display_i2c_test.py`); the I2C path itself runs in the assembled display since 2026-11-28 |
| 5 | Homing characterization | All 10 positions × both directions; ≥1000 home/reposition trials; latency distribution; timeout fault exercised; warm, supply-cycling and USB-attach cases | — |

### Optional: A101 bench test

> [!WARNING]
> High voltage, at your own risk. Read the [README safety section](../README.md#safety-read-this-first)
> before doing this test.

Checks the tube and the soldered `TUBE` harness with a bench HV supply (0-450 V) before the board
exists. It copies the board's drive scheme: main cathodes raised to RTN ≈ 50 V, guides biased
about +40 V above them, and a guide pulled to GND for a pulse of about −50 to −65 V against the
cathodes. The guides swing about 90 V, from their bias to GND: about half to two-thirds of the
original datasheet's 135-200 V control pulse, which is a swing from the bias
([A101 operating point](hardware.md#a101-operating-point-d1)). So this test also answers early
whether the tube transfers its glow with it (plan §9).

```
 HV+ (450 V) ──R_A 680k──────────────────────────── ANODE wire (pin 8)

 HV+ ──R1 330k──┬── G+ (~93-106 V)
                │
                ├──R_G1 470k──┬── G1 wire (pin 5)  ──[S1]── GND
                ├──R_G2 470k──┼── G2 wire (pin 10) ──[S2]── GND
                │
               R2 39k
                │
                ├── RTN (~51-65 V) ─────────────── RTN wire (K0, K2-K9)
                │                       └───────── K1 wire (pin 13, index)
               R3 47k
                │
 HV− ───────────┴── GND
```

S1 and S2 are normally-open pushbuttons. K1 is tied to RTN: on the bench it is just another main
cathode, and the glow is watched by eye.

| Part | Value | Rating |
|---|---|---|
| R_A (anode) | 680k, or 2 × 330k in series | ≥ 400 V total, ≥ 0.25 W |
| R1 | 330k | Sees 320-360 V and 0.3-0.4 W at 400-450 V. Use two in series (e.g. 2 × 160k-180k): most 1/4 W leaded resistors are rated 250-350 V, so a single part (or a parallel pair) is over its voltage rating |
| R2 / R3 | 39k / 47k | 1/4 W |
| R_G1, R_G2 | 470k | 1/4 W (the board's guide pull-ups) |

Expected at 450 V, calculated from these values (the divider is deliberately not stiff, as in the
AD01 reference: the tube current lifts RTN and G+ together):

| Quantity | Unlit | Glow on a main cathode |
|---|---|---|
| RTN | 51 V | ~65 V |
| G+ | 93 V | ~106 V |
| Guide bias (G+ − RTN) | 42 V | ~41 V (datasheet +36 to +44 V) |
| Tube current | — | ~315-375 µA for V_m 130-170 V (datasheet 300-450 µA) |
| Supply current | ~1.1 mA | ~1.4 mA |

Procedure:

1. Build on a terminal strip or perfboard, not a solderless breadboard; keep the anode node clear
   of everything else. Supply current limit about 2-3 mA.
2. **Strike:** ramp the supply slowly to 450 V, no higher. The glow should settle on one cathode
   as a single spot. If it sits on a guide, press and release S1 or S2.
3. **Step:** press S1, press S2 (S1 still held), release S1, release S2: one step. Starting with
   S2 steps the other way. Go round at least once in each direction.
4. **Index:** the glow lands on K1 (pin 13) once per 10 steps. For an electrical reading instead,
   put 33k (the datasheet's index-output resistor) between K1 and RTN: a meter across it reads
   about 11-12 V with the glow on K1 and about 0 V elsewhere.
5. **Operating point:** measure RTN and G+, and the voltage across R_A (÷ 680k = tube current).
   Note the supply voltage at which the tube strikes.

If the glow does not step, a larger R3 (e.g. 68k) raises RTN and with it the pulse amplitude;
that would mean raising RTN on the board too (D8).

The user's build is on a 30 × 70 mm perf board in a printed clamshell
([enclosure/dekatron-bench-test](../enclosure/README.md#dekatron-bench-test-a101-bench-test-fixture)).

<img src="../website/assets/dekatron-bench-test.jpg" alt="The assembled A101 bench fixture: the tube in its printed socket housing and shroud, wired to the white clamshell holding the perf board, with two pushbuttons on top and the HV leads" height="300">

Safety: the anode wire and R_A are at up to 450 V, and every other wire sits at 50-106 V; none is
ground. Switch off and let the supply's output discharge before touching anything; press the
buttons by their insulated caps, one hand only.

Results (2026-10-09, user's bench supply; stepping first at 386 V, measurements at 400 V; voltages
measured from GND). Parts used, all 1/4 W: R_A 2 × 330k in series, R1 2 × 680k in parallel
(340k), R2 33k + 5.1k in series (38.1k), R3 47k. R1's two parts each saw about 320 V, above the
usual 1/4 W rating; see the parts table.

| Quantity | Measured |
|---|---|
| Strike voltage (supply) | **289 V**; strikes reliably at 300 V. Before striking no current flows, so the anode sits at the supply and RTN at the divider's ≈ 33 V (calculated): ≈ 256 V across the tube |
| RTN, glow on a main cathode, 400 V supply | **63 V** (calculated 56 V with the parts used; G+ not measured) |
| Anode (tube pin 8), 400 V supply | **210 V** |
| Maintaining voltage (anode − RTN) | **147 V** (datasheet 130-170 V) |
| Tube current, (400 − 210 V) / R_A | **288 µA** (R_A = 2 × 330k); datasheet 300-450 µA |
| Guide pulse (guide at GND − RTN) | **≈ −63 V** against the cathodes |
| Stepping | **Reliable in both directions, no missed steps seen by eye** (manual stepping is fiddly; no step count or index check recorded). S1 → S2 → release S1 → release S2 moves the glow one cathode; starting with S2 steps the other way. One button alone moves the glow onto that guide, and on release it returns to the cathode it came from, as expected for a two-guide tube |
| Glow on K1 once per 10 steps | **Not recorded** (step 4): the bench test is partially complete |

**So the tube strikes far below the board's supply and steps reliably, by eye, with the guides
swinging about 91 V (calculated) to about −63 V against the cathodes: about half to two-thirds of
the original datasheet's 135-200 V control pulse swing, at a tube current just below the datasheet
minimum.**
The board runs at 450 V with RTN ≈ 50 V: more current (≈ 315-445 µA) and a pulse of about −50 V.
The pulse is the one figure with less margin than on the bench; bring-up step 3 checks stepping
on the board itself, and raising RTN (D8) deepens it if needed.

## Nixie subsystem (Phase 2)

Purchased PSU at no load and ~15-20 mA, plus startup/blanking load steps: voltage,
ripple/overshoot, audible noise, temperature. Then all digits and decimal points, default-dark
startup, full-load stability.

First module data, 2026-11-01: input current, efficiency and decay in the
[bench log](../characterization/nixie/2026-11-01_hv_module.md). Inrush measured 2026-11-06 (same log); ripple and overshoot not yet measured.

### Nixie controller/mount board

Built in three soldering passes (side A and the tubes on the bench, on temporary leads; then the
harnesses in the enclosure) and brought up gate by gate
with the [assembly and bring-up checklist](../hardware/nixie/assembly.md); the HV module is
connected only once the low-voltage gates pass.
HV off and tubes dark are the hardware default: `NIX12_EN` and `DRV_BL` are pulled down, so the
module has no 12 V and the HV5622s are blanked while the RP2040 is in reset or being flashed. The
RTC is mounted in the enclosure and wired to the board there (step 7); the ES100 was too, until
WWVB was dropped (2026-12-02, [hardware.md](hardware.md#time-sources)).

| Step | Section | Acceptance | Result |
|---|---|---|---|
| −1 | Before ordering boards | 1:1 print: IN-14 lead spacer on the footprint; RP2040-Zero castellations centred on U301's pads, USB-C at the right edge | **IN-14 footprint matches** (2026-11-11, user: spacing and orientation). RP2040-Zero: — |
| 0 | Before assembly | Nixie HV module trimmer at 175 V (glued after the full assembly); ZS-042 and ES100 carrier inspected (header order, pull-ups, coin-cell charging), R305-R308 values chosen | **Done** (2026-11-19, [log](../characterization/nixie/2026-11-19_assembly_log.md)): bare board and HV-node checks pass; HV module at 175 V, not yet glued (user, 2026-11-21: glued after the full assembly; set on a 10k 2 W load, recheck on a cooler load); ZS-042 pull-ups kept, LIR2032; R305/R306 not fitted, R307/R308 10k |
| 1 | 5 V, 3.3 V, RP2040-Zero (checklist Gate 2) | Rails in tolerance; enumerates over USB; `DRV_BL` low in BOOTSEL | **Pass** ([log](../characterization/nixie/2026-11-19_assembly_log.md)): +5V 4.99 V, +3V3 3.29 V, 30 mA at 5 V; enumerates in BOOTSEL; `DRV_BL` 0.9 mV in BOOTSEL. |
| 2 | 12 V input, 12 V logic rail, module switch (Gate 2) | `+12V_LOGIC` within the HV5622's 10.8-13.2 V; `+12V_SW` off in reset and with 5 V absent, on only by command; `NIX12_SENSE` scale | **Pass** (2026-11-26, [log](../characterization/nixie/2026-11-19_assembly_log.md)): +12V_LOGIC 12.003 V at 12.003 V in; +12V_SW 5 mV in BOOTSEL and with 5 V absent, 12.004 V on command, 0.03 V off; NIX12_SENSE 1.2828 V (ratio 9.358, design 9.333), firmware reads 12.06 V |
| 3 | Driver logic, no HV (Gate 2) | Frames shift, latch and read back on GP12; every output switches, matching `HV_MAP`, no bridges; blank frame latched before `BL` is released; encoder filter and ES100 idle levels | **Pass** (2026-11-26, [log](../characterization/nixie/2026-11-19_assembly_log.md)): `chain` 197 patterns, 0 fails; 1153 frames read back with no mismatch; clock ≈ 240 kHz; `DRV_DOUT` 2.966 V / 0.001 V; all 72 outputs switch per `HV_MAP`, no bridges; `BL` low blanks; 20 kHz PWM follows; encoder lines and ES100 idle levels correct |
| 4 | HV module and monitor, no tubes (Gate 3) | HV off in reset and while flashing; 12 V ramp against the simulation; 175 V at TP103, `NIX_HV_SENSE` agrees with the meter; 200 V firmware cut-off exercised (below); ripple, overshoot, decay | **Pass** (2026-11-27, [log](../characterization/nixie/2026-11-19_assembly_log.md)): NIX_HV 0 V in BOOTSEL and while flashing with 12 V on; 171.3 V on the meter (set 170.7 V unloaded), firmware 174-175 V (≈ 2 % high, safe direction); 12 mA at 12 V, no tubes; ripple 4.33 V p-p at 870 Hz on 1 MΩ (likely burst mode; recheck under load); `trip 150` drops `NIX12_EN` at 150.6 V and latches `hv_over`; below 30 V ≈ 6 s after off. Ramp not scoped (skipped). Firmware single-reading peaks ≈ +8 V only during USB traffic: measurement glitches |
| 5 | Tubes on the bench (bench tube test, before Stage 2) | HV lab supply through 12k: each tube's strike voltage ≤ 170 V, every digit and point lights, decimal-point resistor value chosen (below) | **Pass**, all six tubes ([bench log](../characterization/nixie/2026-11-21_tube_bench.md)): reliable strike 140 V on each; every digit and both points light; 150k chosen for the points (2026-11-21); tube 1: 2.67 mA at 175 V |
| 6 | All six tubes (Stage 2, Gate 4) | Every digit and point strikes at 175 V; digit current ≤ 2.5 mA; point value confirmed on tube 1; dark start-up; full-load stability and current; dimming frequency and minimum duty (below) | **Pass** (2026-11-28, [log](../characterization/nixie/2026-11-19_assembly_log.md)): every digit and point on all six tubes; 2.20-2.51 mA per digit at the 170.7 V setpoint (kept); full load 168.53 V, 0.271 A at 12 V, no warming after 11 min, whine barely audible; dark in BOOTSEL and through a boot with 12 V on; dimming 500 Hz, duty 8-255 (20 kHz only 64-255). Point value closed on the bench data (0.24 mA alone; user) and every point lighting on the board. A scope ground on board GND gave false `hv_over` trips |
| 7 | Into the enclosure: harnesses, encoder, RTC, ES100 (Stage 3, Gate 5) | Harness continuity by silk name; final harness powers up dark and reaches the HV setpoint; encoder counts both ways; RTC answers on the main bus (the ES100 check is dropped with WWVB) | — |

Details for steps 4-6:

* **HV setpoint and overvoltage cut-off.** Set the module's trimmer to 175 V on the bench; fix it
  with glue after the full assembly, once the setpoint is checked at full load (user, 2026-11-21); do not turn it toward its maximum (the module may have no
  overvoltage protection). Check the firmware cut-off: `NIX12_EN` drops when `NIX_HV_SENSE` reads
  above 200 V, by lowering the threshold with the bring-up firmware's `trip` command rather than raising the HV
  ([hardware.md](hardware.md), HV limit).
* **Dimming (PWM on `DRV_BL`).** Sweep frequency and duty: all digits ignite at the lowest duty, no
  flicker, and the HV module keeps regulation (`NIX_HV_SENSE`, scope on TP103) with no audible
  noise. Record the chosen frequency and minimum duty in [hardware.md](hardware.md).
* **Decimal-point resistors (R2n1/R2n2): 150k, chosen 2026-11-21** after the bench test on tube 1
  ([bench log](../characterization/nixie/2026-11-21_tube_bench.md)). Chosen on the bench before any
  tube is soldered (HV lab supply, anode through 12k as on the board), then confirmed on tube 1
  at Gate 4. On one tube, measure the current
  in the point's series resistor (voltage across it) with the point alone and with a digit lit.
  Acceptance: ≤ 0.3 mA with the point alone (IN-14 data sheet); point visibly lit with a digit on.
  Too bright → larger resistor; dim beside a digit → note it, since the shared anode resistor
  limits it (design estimate ≈ 0.27 mA alone, ≈ 0.09 mA with a digit). Record the chosen value in
  [hardware.md](hardware.md). All twelve go on with side A (or with the tubes); if the board
  reading on tube 1 differs, change them there, on side A.
