# Nixie controller/mount — assembly log, board 1

Working copy of [assembly.md](../../hardware/nixie/assembly.md), filled in during the build: taken
2026-11-19, restructured 2026-11-21 into three soldering passes as the checklist was. The
checklist itself is maintained there; this file records what was done and measured on this
board.

> [!WARNING]
> High voltage (~175 V), at your own risk. Read the [README safety section](../../README.md#safety-read-this-first)
> before Gate 3 and the bench tube test.

The board is built in three soldering passes, each followed by one flux clean and then its gates
(user, 2026-11-21: few parts, so fewer passes and fewer cleans):

1. **Stage 1: everything on side A (F.Cu) except the harnesses.** All parts but the tubes,
   including the HV monitor and the anode resistors. Gates 1-3 then run on the bench, on
   temporary leads in J101-J104: inspection unpowered, then low voltage (5 V, 12 V, drivers),
   then the HV module with no tubes.
2. **Stage 2: the six IN-14s on side B,** on the bench with the board out, each fitted only
   after it has passed the [bench tube test](#bench-tube-test-before-stage-2) on the HV lab
   supply. Then Gate 4, still on the temporary leads. The tubes go last because the board no
   longer lies flat on side B once they are fitted.
3. **Stage 3: into the enclosure** (user, 2026-11-22). Everything is mounted first and every
   harness is cut to length in place, with service loops; the temporary leads come off and the
   harness board ends are soldered with the board out. Then Gate 5.

Within Stage 1 the order is Q101 (hot air), then the fine-pitch ICs, then small passives batched
by part, then discretes, then through-hole. The
[bring-up](../../docs/bringup.md#nixie-subsystem-phase-2) steps map onto the gates (table there).

The RTC (ZS-042) and the WWVB receiver (ES100 carrier) are not on the board. They are mounted in
the enclosure and wired to J302 and J303 there (Stage 3), as is the front-panel encoder (J301).
Their on-board pull resistors and filter go on at Stage 1.

Every part comes from [`bom.csv`](../../hardware/nixie/bom.csv). Each line below is one reel or bag: value, part
number, package, references. Rules:

* **Batch by part number, not by value.**
  * Two different 12k parts: R108 (12k 1 % 1206) and the six MRS25 anode resistors
    (through-hole).
  * R106 (HV monitor, lower) is a kit 10k (user, 2026-11-21; the kit is well inside 1 %). It
    sets the scale of the 200 V cut-off: ratio 101, the firmware's `HV_SCALE`.
  * Three different 10 µF parts: C101 and C301 are 16 V tantalum (polarized, 5 V rail). C305 is
    25 V X7R ceramic on the 12 V logic rail and must not be a tantalum.
* **Unmarked 1206 capacitors:** 0.1 µF, 0.01 µF, 3.3 µF and 10 µF all look alike. Open one bag at
  a time.
* **Same package, different part:** Q102 (MMBT3904) and D101 (BAT54S) are both SOT-23; check the
  marking.
* **Kit resistors** (no part number in the BOM) are batched by value. R309 is **two 1k stacked**
  on one 1206 footprint (500 Ω; user, 2026-11-21): ≈ 0.14 W in each at the 24 V input clamp, so
  use kit parts rated ≥ 0.25 W.
* **R305-R308 (ES100 pulls):** R305 and R306 are not fitted, because the carrier has 10k I2C
  pull-ups. R307 and R308 are 10k from the kit
  ([carrier log](../../characterization/nixie/2026-11-19_es100_carrier.md)).
* **Decimal-point resistors (R2n1 / R2n2, 12): 150k (kit),** chosen at the bench tube test on
  tube 1 (user, 2026-11-21).
  * Bench test done before Stage 1 is finished: fit all twelve at Stage 1.
  * Otherwise: fit them at Stage 2. They are on side A, which stays reachable with the board on
    its standoffs.
  * Either way, the value is confirmed on tube 1 at Gate 4.
* Test points (`TP…`) are bare plated pads; nothing to fit.
* Clean the flux after each stage (IPA). The board takes no clearance credit for solder mask or
  coating, so flux left between the cathode tracks (0.25 mm) or on the HV side is a leakage path.

Record readings in the blanks, then copy the verdict into the Result column of
[bringup.md](../../docs/bringup.md#nixie-subsystem-phase-2) and the raw data into
`characterization/nixie/` as dated files.

## Before starting

- [x] Bare board inspected: no visible shorts or damage, silkscreen legible
- [x] Bare board, meter: NIX_HV (TP103) to GND (TP105) open, and to +12V_IN (TP101) open
- [x] Tools: microscope, solder paste and hot air (Q101; the PQFP-44s too if wanted), flux, solder
  wick, fine iron tip, IPA, ESD mat and strap
- [x] All parts on hand and checked against `bom.csv`, including the 0.1 µF
  taken from the dekatron leftovers (C104)
- [x] Nixie HV module: trimmer set to **175 V** on the bench (never toward its
  maximum: it may have no overvoltage protection; [hardware.md](../../docs/hardware.md#nixie-board-electrical-design-phase-1a-draft-2026-10-26), HV limit).
  Set with a 10k 2 W load (≈ 17.5 mA; dissipates ≈ 3.1 W at 175 V, above its rating, so
  setpoint to be rechecked on a cooler load). **Not glued yet:** glued after the full assembly
  (user, 2026-11-21; [After the board](#after-the-board))
  - **Reset to 170.7 V unloaded** (1M load; user, 2026-11-27, after trying 165.8 V): the starting
    point for the brightness-chosen setpoint at Gate 4. Derived from tube 1's bench data (digit
    maintains ≈ 143 V): ≈ 2.3 mA per digit through the 12k, if the module holds 170.7 V under
    load (165.8 V would give ≈ 1.9 mA, under page 1's 2.0 mA DC minimum); to be checked at
    Gate 4
- [x] ZS-042 (RTC): header pin order and silk names read off the board: SCL, SDA, VCC, GND; its
  I2C pull-ups: present, 4.7k (two 3-resistor arrays); decision: kept, counted in parallel with
  the dekatron board's 4.7k pair; coin-cell charging path (resistor + diode from VCC): present,
  kept: LIR2032 (rechargeable) used ([log](2026-11-19_zs042_rtc.md))
- [x] ES100 carrier: header pin order and silk names checked; pull-ups on SDA / SCL / IRQ-, and any pull
  on EN, as found: SDA, SCL 10k up; IRQ- 5 MΩ, EN 15 MΩ (effectively none). Values chosen for
  R305 (SDA up) not fitted, R306 (SCL up) not fitted, R307 (IRQ- up) 10k, R308 (EN down) 10k;
  recorded in [hardware.md](../../docs/hardware.md#time-sources) ([log](2026-11-19_es100_carrier.md))
- [x] Tube height: set by the standard lead spacers supplied with the tubes (user, 2026-11-19);
  leads trimmed with margin, then cut to size on the board after soldering. No longer a gate
- [x] Bring-up firmware for the Nixie RP2040 built ([`firmware/nixie-bringup/`](../../firmware/nixie-bringup/README.md),
  as the [dekatron's](../../firmware/dekatron-bringup/README.md); written 2026-11-19, run on the
  bare module 2026-11-20, below). Needed from Gate 2: `NIX12_EN` low at boot and on only by command with an auto-off
  timeout; `NIX12_EN` dropped above 200 V on `NIX_HV_SENSE` (`trip` lowers it for the test);
  blank frame shifted and latched before `BL` is released; frames shifted at ≤ 1 MHz, data
  shifted on the falling clock edge, `LE` idle low and pulsed per frame; readback compared on
  GP12; one-output walk; PWM on `DRV_BL`; ADC status; I2C probe of the ES100 on I2C0
- [x] RP2040-Zero for U301, checked bare on USB before soldering (2026-11-20; added to this log,
  not an assembly.md item):
  * Boot ROM: enumerates in BOOTSEL as the RPI-RP2 drive, `INFO_UF2.TXT` "UF2 Bootloader v3.0"
  * Flash: three UF2s written by copying to the drive, each booted from flash; returns as a USB
    serial port after every reset, and the 1200-baud touch drops it back into BOOTSEL. (`pio -t
    upload` fails at picotool on this PC: the RP2 Boot interface has no WinUSB driver (Zadig);
    copying the UF2 works.)
  * Clock 133 MHz, `t_ms` in step with the wall clock; die temperature 30.9 °C
  * GPIO pin test (scratch sketch, not kept): GP0-GP15 and GP26-GP29 (20 pins) each pulled up and
    down alone, then driven high and low with all others on the opposite pull: every pin follows
    its own pull and drive, no other pin follows. **PASS**, 0 fails (no shorts between pins)
  * Bring-up firmware: answers `help` / `status`; `blank` gives `ERR chain` (readback all 0, no
    HV5622s) and keeps `BL` low, as designed; GP26 / GP27 floating (`hv` 64, `sw12` ≈ 6, not
    meaningful)
  * `on 5`: LED flashes red (seen), then `FAULT sw12_low` 200 ms later drops `NIX12_EN` (no 12 V on
    a bare module): the switched-12 V check works

## Bench tube test (before Stage 2)

This test needs no board, so it can run at any time before the tubes are soldered. If it runs
before Stage 1 is finished, the decimal-point resistors go on with the rest of side A. A tube that
fails is not fitted.

The leads cannot be unsoldered without shortening them, so each tube is checked first on the HV
lab supply (voltage regulated, adjustable current limit). Wire it as on the board: anode through
a 12k (as R2n0) to the supply's +, cathodes to its − in turn.

* Use clip leads (insulated mini-grabbers), not solder. If a joint is soldered, solder only at the
  lead tip, which is trimmed off at Stage 2, away from the glass seal.
* Pin numbers are those of the board's N1 footprint (checked against the spacer on the 1:1
  print). Pin 1 is the anode (arrow in the glass bottom).

- [x] Each change of a clip lead: output off, voltage below 30 V first
- [x] Current limit set just above one digit's 2.5 mA (design), at the lowest setting that lets
  a digit run; the 12k stays in the anode lead as well
- [x] Per tube, one digit connected, voltage raised slowly from below the strike: strike voltage
  ___ V (IN-14 ≤ 170 V; the board runs at 175 V). 2026-11-21: tube 1 reliable strike **140 V**.
  2026-11-27: the other five tubes (the user's tubes 1-5, for N1-N5) reliable strike **140 V**
  each; below that the digits do not light fully (user)
- [x] Per tube at 175 V:
  - Each digit 0-9 lights fully, glow covers the whole digit: tube 1 **yes**; the other five
    **pass** (user, 2026-11-27: bench test passed)
  - Both points light: tube 1 **yes** (through 150k); the other five **yes**
  - Voltage across the 12k with one digit lit: tube 1 **32 V** (2.67 mA); the other five not
    recorded (design ≈ 30 V)
  - A digit that lights unevenly: run it for a while and recheck (cathode poisoning in old stock)
- [x] Decimal-point resistor, on one tube: point to − through 150k (kit, as R2n1 / R2n2)
  - Voltage across the 150k with the point alone **36 V** at 175 V (0.24 mA; point strikes at
    ≈ 138 V), and with a digit also lit (digit cathode to −) ___ V
    ([bench log](2026-11-21_tube_bench.md))
  - Acceptance: ≤ 0.3 mA alone (≤ 45 V across 150k). Design: ≈ 0.27 mA alone, ≈ 0.09 mA beside a
    digit
  - Too bright: next kit value up, and repeat
  - Value chosen **150k** (user, 2026-11-21), recorded in
    [hardware.md](../../docs/hardware.md#nixie-board-electrical-design-phase-1a-draft-2026-10-26)
- [ ] Readings into `characterization/nixie/` as a dated file, one row per tube
- [ ] Result copied into bringup.md step 5

## Stage 1 — side A, everything but the tubes

**Q101 (DPAK) goes on first.** Its tab is reflowed with paste and hot air, as the dekatron
board's Q102 was. It sits in the 11 mm gap between U201 and U202, so hot air there later would
disturb their leads.

**Then the ICs.** The three HV5622s are the board's only fine-pitch parts (PQFP-44, 0.8 mm, no
exposed pad). U302 follows them.

**No harnesses in this stage.** They are cut to length in the enclosure (Stage 3). Until then
the board runs on temporary bench leads soldered into the J101-J104 holes, and the HV module
stays disconnected until Gate 3.

Fitted by 2026-11-21 in the earlier stage order (Stages 0-2 of the old checklist, through D301),
before the restructure; none of the old gates was run, so Gate 1 covers them. Ticked below.

ICs and the module switch

- [x] IPD50P04P4L-11, `IPD50P04P4L11ATMA2`, TO-252: Q101. Paste on the tab pad, reflowed with hot
  air, then the gate and source leads touched up with the iron
- [x] HV5622, `HV5622PG-G`, PQFP-44: U201, U202, U203 (3; no spare ordered). Pin 1 aligned; all
  four sides tacked and checked before soldering the rest
- [x] CD40109B, `CD40109BNSRE4`, SOP-16 (5.3 mm body): U302, pin 1 aligned

Capacitors, 1206

- [x] 0.1 µF 50 V X7R, `CC1206JPX7R9BB104`: C103, C104, C201, C202, C203, C302, C303, C304 (8)
- [x] 0.01 µF 25 V X7R, `12063C103JAT2A`: C308, C309, C310 (3)
- [x] 3.3 µF 25 V X7R, `CGA5L1X7R1E335K160AC`: C102
- [x] 10 µF 25 V X7R, `C1206C106K3RAC7210`: C305 (ceramic, not the tantalum)
- [x] 10 µF 16 V tantalum, `F911C106MAAAJ6`, 3216-18: C101, C301 (2, **polarized**, + to +5V)

Resistors, 1206

- [x] 10k (kit): R103, R301, R302, R303, R304, R307, R308, R311, R312, R313 (10)
  - R301 is the `DRV_BL` pull-down
  - R302-R304 and R311-R313 are the encoder filter
  - R307 is the `WWVB_IRQ` pull-up, R308 the `WWVB_EN` pull-down
  - R305 and R306 are not fitted
- [x] 100k (kit): R107, R310, R314 (3). R310 is the `DRV12_BL` pull-down
- [x] 47k (kit): R101, R102, R104 (3)
- [x] 33k (kit): R315
- [x] 12k 1 % (kit if 1 %): R108
- [x] 10k (kit, within 1 %): R106 (HV monitor, lower; ratio 101)
- [x] 1k, ≥ 0.25 W (kit): R309, two stacked: one on the pads, the second soldered on top, end to end
- [x] Decimal-point resistors, 150k (kit): R211, R212, R221, R222, R231, R232,
  R241, R242, R251, R252, R261, R262 (12), or at Stage 2

Discretes

- [x] MMBT3904, SOT-23: Q102
- [x] BAT54S, `BAT54S RFG`, SOT-23: D101
- [x] MMSZ5243B (13 V), SOD-123: D301 (cathode band)

MCU module

- [x] RP2040-Zero: U301, USB-C toward the right board edge, castellations centred on their pads.
  As on the dekatron board:
  - Tack two opposite corners and check that it sits level
  - Stand a cut-off 1/4 W resistor lead in each castellation, solder it to the board pad and the
    castellation, and trim flush
  - Check each joint with a meter, castellation to its board trace

Through-hole

- [x] 1M HHV-50, `HHV-50FT-52-1M`: R105
- [x] 12k MRS25, `MRS25000C1202FRP00`: R210, R220, R230, R240, R250, R260 (6)

Temporary bench leads (removed at Stage 3)

- [x] J101: +5V and GND to the bench 5 V supply (SDA, SCL, NIX_SPARE left open)
- [x] J102: +12V_IN and GND to the bench 12 V supply
- [ ] J103 (+12V_SW, GND) and J104 (NIX_HV, GND), for the HV module at Gate 3; J104 in
  HV-insulated wire (as the dekatron's anode wire, e.g. UL1015). Module ends insulated until
  Gate 3: J103 carries `+12V_SW` whenever `NIX12_EN` is on at Gate 2
- [ ] Flux cleaned, the cathode area and the HV side especially

**Gate 1 — inspection, unpowered**

- [x] Q101: tab wetted along its edge, solder visible at the leads (microscope); +12V_SW (TP102) to
  +12V_IN (TP101) not shorted, diode test red on TP102 reads one diode drop (body diode) ___ V
- [x] No bridges between pins on any of the four chips (microscope, every side)
- [x] No pin lifted: each lead wetted to its pad (microscope)
- [x] Each HV5622: VDD to VSS not shorted (meter)
- [x] To GND, not a short: +5V (TP104) 208 Ω, +3V3 (TP305) 15k Ω, +12V_IN (TP101) 211 Ω,
  +12V_SW (TP102) 109k Ω, +12V_LOGIC (TP306) 700 Ω
- [x] NIX_HV (TP103) to GND 1M Ω (≈ 1.01 MΩ, R105 + R106; module not connected)

**Gate 2 — low voltage, HV module not connected (bring-up steps 1-3)**

5 V and 3.3 V (step 1; acceptance: rails in tolerance, tubes-dark default in reset):

- [x] Bench 5 V on J101, current limit set low: 50 mA
- [x] +5V (TP104) 4.99 V; +3V3 (TP305) 3.29 V (read 2026-11-26); input current 30 mA
- [x] RP2040-Zero enumerates over USB (BOOTSEL)
- [x] In BOOTSEL (RP2040 not running code): `DRV_BL` (TP310) 0.0009 V (≈ 0 V, R301)
- [x] USB only, J101 unpowered: +5V (TP104) 5.100 V. Noted only: on the clock, the dekatron board's
  ideal diode U104 stops this reaching its rail

12 V, logic rail, module switch (step 2; acceptance: logic rail in range, switch off by default
and on only by command):

- [x] Bench 12 V on J102 (current limit low 20 mA) and 5 V on J101
- [x] +12V_IN (TP101) 12.003 V; 12 V input current 0 mA
- [x] +12V_LOGIC (TP306) 12.003 V. Design: ≈ 0.23 V below +12V_IN (R309 at ≈ 0.45 mA); HV5622 VDD
  range 10.8-13.2 V
- [x] RP2040 in BOOTSEL: +12V_SW (TP102) 0.005 V (≈ 0 V: R101 holds Q101 off, R104 holds Q102 off)
- [x] 12 V applied with 5 V absent: +12V_SW 0.005 V (≈ 0 V); `DRV12_BL` (at an HV5622 `BL` pin)
  0.0002 V, held low by R310
- [x] Bring-up firmware flashed (2026-11-26, UF2 copy; `chain=1` at boot). `NIX12_EN` on, no load:
  - +12V_SW 12.004 V (+12V_IN 12.003 V: no measurable drop across Q101); 12 V input current
    0 mA (below the bench supply's resolution)
  - NIX12_SENSE (TP302) 1.2828 V (design 1.29 V at 12 V); the firmware's reading 12.06 V.
    Derived: divider ratio 12.004 / 1.2828 = 9.358 (design 9.333, +0.3 %); the firmware reads
    0.5 % high (well clear of the 10.8 V `sw12_low` threshold)
- [x] `NIX12_EN` off (the `on 90` timer): +12V_SW 0.03 V (firmware reading), `nix12_en=0`, no fault

Driver logic, no HV (step 3; acceptance: frames shift, latch and read back; every output
switches; tubes dark at start-up):

- [ ] At boot: `DRV_BL` (TP310) low until the firmware has shifted and latched a blank frame
- [x] TP307 (`DRV_DATA`), TP308 (`DRV_CLK`), TP309 (`DRV_LE`) during a frame (scope): clock ≤ 1 MHz,
  data changes on the rising edge, `LE` pulse after the 96th clock. 2026-11-26, frames
  `raw AAAAAAAA F0F0F0F0 00000001` every 100 ms, `BL` low:
  - TP307: data pattern present, looks right (user)
  - TP308: clock ≈ 240 kHz, varying slightly (firmware 2 µs half periods plus loop overhead;
    limit 1 MHz)
  - Data-to-clock edge timing and the `LE` pulse not scoped (skipped, user: the readback below
    covers the chain)
  - Readback over both runs: 1153 frames, 0 mismatches
- [x] Readback: a frame shifted twice returns on GP12 unchanged. Patterns: all 0, all 1,
  walking 1. 2026-11-26, `chain`: all 0, all 1, 0xAA…, 0x55…, walking 1 and walking 0 over all 96
  bits: `tests=197 fails=0`
- [x] `DRV_DOUT` (TP301): high 2.966 V (design 2.43-3.39 V), low 0.001 V (≤ 0.25 V); static, all 1
  / all 0 latched, `BL` low (2026-11-26)
- [x] Output walk, one output on at a time:
  - A 10k from +3V3 (TP305) to the pad under test reads ≈ 0 V when its output is on and ≈ 3.3 V
    when off (HV5622 off-state leakage ≤ 10 µA)
  - The 60 digit cathodes are tested at the tube footprint pads
  - The 12 decimal-point outputs are tested at the HV5622-side pad of R2n1 / R2n2, fitted or not
    (find the pad by continuity)
  - Check against the HV_MAP table in
    [hardware.md](../../docs/hardware.md#nixie-board-electrical-design-phase-1a-draft-2026-10-26):
    tube 1 ✓ 2 ✓ 3 ✓ 4 ✓ 5 ✓ 6 ✓
  - A pad that also goes low for a neighbour's output is a bridge at the HV5622
  - 2026-11-26: walked one element at a time on all six tubes together (`show 000000` …
    `show 999999`, `LLLLLL`, `RRRRRR`, `BL` high): all 72 pads low when on (≈ 0.05 V), the
    neighbours 3.3 V; no bridges. Points read at the HV5622 end of R2n1 / R2n2 (at the tube pin
    the 150k makes an "on" output read ≈ 3.1 V)
- [x] `BL` low with a frame latched: every pad reads ≈ 3.3 V. 2026-11-26: `8L8L8L` latched,
  `bl 0`: K8 (tubes 1, 3, 5) and the left points (R221, R241, R261) all 3.3 V
- [x] PWM on `DRV_BL`: TP310 and the HV5622 side follow (scope). 2026-11-26, `bl 128`: 20 kHz
  square wave, looks good (user)
- [x] Encoder filter: ENC_A / ENC_B / ENC_SW at 3.3 V idle. Short J301 pins 1-3 to pin 4 (GND)
  briefly with a lead: each GPIO goes low. 2026-11-26: idle `enc_a=1 enc_b=1 enc_sw=1`; pin 1
  pulls only `enc_a` low, pin 2 only `enc_b`, pin 3 only `enc_sw`, each returning to 1 (firmware
  polled every ≈ 50 ms; no crosstalk)
- [x] ES100 lines with nothing on J303: `WWVB_EN` low; `WWVB_IRQ` high (R307); `WWVB_SDA`,
  `WWVB_SCL` float (R305/R306 not fitted). 2026-11-26: `wwvb_en=0`, `wwvb_irq=1` (firmware);
  SDA and SCL float, no pull-up on either (user, meter)
- [x] Results copied into bringup.md steps 1-3 (2026-11-26)

> [!WARNING]
> From Gate 3 the board carries ~175 V. Rated probes, one hand, nothing touched while powered.

**Gate 3 — HV module, no tubes (bring-up step 4)** (acceptance: HV at the setpoint, monitor
agrees with the meter, firmware cut-off works, HV off by default)

Connect and check safety first:

- [x] 12 V and 5 V off: the temporary J103 leads connected to the module's 12 V input, the J104
  leads to its output (2026-11-27; 12 V bench limit raised to 1 A)
- [ ] Discharge check before every touch: NIX_HV (TP103) below 30 V. R105 (1 MΩ) is the bleeder:
  the module alone fell below 30 V in about 2-3 s through 1 MΩ on the bench
  ([log](../../characterization/nixie/2026-11-01_hv_module.md)); here ≈ 6 s (see Off below)

HV off by default:

- [x] 12 V and 5 V on, RP2040 in BOOTSEL: NIX_HV 0 V (0 V); +12V_SW 0 V (0 V)
- [x] RP2040 flashed while 12 V is on: NIX_HV stays at 0 V throughout (meter on TP103; after
  restart `nix12_en=0`, `chain=1`)

HV on (bring-up firmware, auto-off set):

- [ ] Switch-on ramp: scope on +12V_SW, and the 12 V current through a 1 Ω shunt as on the bench
  - Delay after enable ___ ms (simulation 34-57 ms)
  - 10-90 % ramp ___ ms (simulation 5.5-7.3 ms)
  - Current peak ___ A (simulation 1.6-1.9 A, with the dekatron PTC in the path)
  - Not scoped (user, 2026-11-27: skipped). Start-up worked on a 1 A bench limit
- [x] NIX_HV (TP103, meter) 171.3 V (170.7 V set unloaded, 2026-11-27)
- [x] Firmware readings: `NIX_HV_SENSE` ___ V (≈ 1.69 V at 170.7 V, ratio 101); NIX12_SENSE ___ V
  - Firmware `hv` 174.3-175.0 V against the meter's 171.3 V: ≈ 2 % high. Accounted for by the
    ADC offset (0.7 V read with no HV), the ADC gain (+0.5 % on the 12 V channel) and ≈ 1 % in
    the R105 / R106 tolerances. Safe direction: the 200 V cut-off trips at ≈ 196 V on the meter
  - `sw12` 12.05-12.06 V
  - `peak` 180.9-184.4 V, still rising during steady running, but only while the host polled
    `status` over USB every second. With no serial traffic for ≈ 100 s the peak rose only to
    176.6 V, the mean plus half the ripple. So the ≈ +8 V single readings are measurement
    glitches from USB activity (the ADC's reference is the RP2040-Zero's 3V3), not HV spikes.
    A 100 Hz log over 10 s: mean 174.25 V, s.d. 0.21 V, range 173.9-174.8 V. Product firmware:
    trip the cut-off on several consecutive readings, not one
- [x] 12 V input current, no tubes 12 mA (bench: 13 mA at 176 V into 1 MΩ)
- [x] Ripple on TP103 ___; overshoot at switch-on ___
  - Ripple 4.33 V p-p at 870 Hz (scope, AC-coupled, ×10 probe), 1 MΩ load only: likely burst mode
    at light load. Recheck under tube load at Gate 4 (ripple, and audible noise at this rate)
  - Overshoot at switch-on not scoped
- [x] Cut-off: `trip 150` (below the 170.7 V setpoint), then `on`. `NIX12_EN` drops, `FAULT hv_over`
  is latched, and HV decays ___. Then `trip 200` (or reset) restores the threshold, and `clear`
  - 2026-11-27: `trip 150`, `on 30`: `FAULT hv_over hv=150.6 sw12=11.87`, `nix12_en=0` at once,
    fault latched; HV decayed (firmware readings) 121 → 80 → 57 → 41 → 29 → 21 V at ≈ 1.3 s
    steps. `trip 200` and `clear` restored
- [x] Off: NIX_HV below 30 V in ≈ 6 s from 150 V (firmware readings, after the cut-off; time
  constant ≈ 3.1 s, so ≈ 5.5 s from 171 V). Slower than the module alone on the bench (2-3 s
  through 1 MΩ). Cause not known: the board has no capacitance on NIX_HV (BOM). Meter check of
  the decay ___
- [x] Result copied into bringup.md step 4 (2026-11-27)

## Stage 2 — tubes

Only tubes that passed the [bench tube test](#bench-tube-test-before-stage-2) are fitted.

**Fitting.** Tubes go on side B with their plastic lead spacers, standing vertical, leads through
to side A and soldered there.
* The height is set by the standard lead spacers supplied with the tubes (user, 2026-11-19).
* Trim the leads with a good margin before seating, then cut them to size on side A after
  soldering, so no cut length is decided in advance.
* **Trim them as a ladder** (user, 2026-11-27): each lead a few mm longer than the one before,
  starting with the decimal point as the shortest and going round the circle, so the anode is
  the last and the longest. The leads then enter their holes one at a time, the tube seats
  easily, and it is easy to see each lead go into its own hole.

**Orientation.**
* Pin 1 (anode, square pad) is at the back. The arrow in the glass bottom marks pin 1.
* The tube's front (between digits 5 and 6) faces the board's front edge.
* The footprint was checked against the spacer on a 1:1 print (2026-11-11).

From here, rest the board on standoffs in its M3 holes, never on the tubes.

- [ ] Decimal-point resistors, if not fitted at Stage 1: R211, R212, R221, R222, R231, R232, R241,
  R242, R251, R252, R261, R262 (12, 150k, 1206)
- [x] N1-N6: each with its leads trimmed with a good margin, standard spacer fitted, seated,
  orientation checked, leads soldered on side A, then trimmed to size there
  - N6 fitted (user, 2026-11-27): bench tube 1 ([bench log](2026-11-21_tube_bench.md))
  - N5 fitted (user, 2026-11-27)
  - N4 fitted (user, 2026-11-27)
  - N3 fitted (user, 2026-11-27)
  - N2 fitted (user, 2026-11-28)
  - N1 fitted (user, 2026-11-28)
- [ ] Flux cleaned around every lead ring

**Gate 4 — bring-up step 6** (acceptance: every digit and point on every tube; dark start-up;
stable at full load)

- [x] Discharge checked; HV on
- [x] Every digit 0-9 lights fully at 175 V, and both points, on each tube, in the HV_MAP order
  (IN-14 ignition ≤ 170 V): tube 1 ✓ 2 ✓ 3 ✓ 4 ✓ 5 ✓ 6 ✓
  - Tube 1 (2026-11-28): 0-9, L, R at ≈ 3 s each, `bl 255`: every digit and both points lit
    fully, in order (user); firmware `hv` 173.5 V, no fault
  - Tube 2 (2026-11-28, first lit test of U201): 0-9, L, R at ≈ 3 s each, `bl 255`: every digit
    and both points lit fully, in order (user); firmware `hv` 173.7 V, no fault
  - Tube 3 (2026-11-27): 0-9, L, R at ≈ 3 s each, `bl 255`: every digit and both points lit
    fully, in order (user); firmware `hv` 173.5 V, no fault
  - Tube 4 (2026-11-27, first lit test of U202): 0-9, L, R at ≈ 3 s each, `bl 255`: every digit
    and both points lit fully, in order (user); firmware `hv` 173.7 V, no fault
  - Tube 5 (2026-11-27): 0-9, L, R at ≈ 3 s each, `bl 255`: every digit and both points lit
    fully, in order (user); firmware `hv` 173.7 V, no fault
  - Tube 6 (2026-11-27, setpoint 170.7 V, ≈ 171.3 V on the meter at Gate 3): `tube 6 0`, then
    1-9, L, R at ≈ 3 s each, `bl 255`: every digit and both points lit fully, in order (user);
    firmware `hv` 173.5-174.5 V throughout, no fault. At boot (USB before 12 V) `chain=0` kept
    `BL` locked until `blank` passed
- [x] Digit current: voltage across R210 with one digit lit ___ V. Design ≈ 30 V: 2.5 mA,
  (175 − 145) V / 12k; IN-14 ≤ 2.5 mA
  - N6 (bench tube 1), digit 0 alone, `bl 255`, 2026-11-27: **30.10 V across R260**, NIX_HV
    (TP103, meter) **170.48 V**; firmware `hv` 174.3 V. Derived: 2.51 mA; maintaining
    170.48 − 30.10 = **140.4 V** (bench: ≈ 143 V at 2.67 mA, from the lab supply's setting).
    By I ≈ (V − 140.4) / 12k: 2.3 mA at ≈ 168 V, 2.0 mA at ≈ 164.4 V
  - N5, digit 0 alone, 2026-11-27: **28.15 V across R250**, so 2.35 mA (TP103 not read; firmware
    `hv` 173.7 V, as with N6, so about 170.5 V on the meter). Maintaining ≈ 142 V, if so
  - N4, digit 0 alone, 2026-11-27: **26.35 V across R240**, so 2.20 mA (TP103 not read; firmware
    `hv` 173.7 V). Maintaining ≈ 144 V, on the same assumption
  - N3, digit 0 alone, 2026-11-27: **27.98 V across R230**, so 2.33 mA (TP103 not read; firmware
    `hv` 173.5 V). Maintaining ≈ 142.5 V, on the same assumption
  - N2, digit 0 alone, 2026-11-28: **28.86 V across R220**, so 2.41 mA (TP103 not read; firmware
    `hv` 173.7 V). Maintaining ≈ 141.6 V, on the same assumption
  - N1, digit 0 alone, 2026-11-28: **28.18 V across R210**, so 2.35 mA (TP103 not read; firmware
    `hv` 173.5 V). Maintaining ≈ 142.3 V, on the same assumption
  - Spread over the six tubes at the 170.7 V setpoint: 2.20 mA (N4) to 2.51 mA (N6)
  - **Final setpoint: 170.7 V kept** (user, 2026-11-28); brightness is set by dimming
- [x] Decimal points, confirming the bench value on bench tube 1 (fitted at N6, so R261 / R262):
  - Voltage across R261 / R262 with the point alone ___ V, and with a digit lit ___ V
  - Closed on the bench data (user, 2026-11-28): not measured on the board (hard to reach). Bench
    tube 1 through 150k: 36 V with the point alone at 175 V (0.24 mA, within 0.3 mA); on the
    board every point on all six tubes lit fully. 150k kept
  - Same acceptance as the bench test (≤ 0.3 mA alone)
  - Dim beside a digit: noted (the shared anode resistor limits it)
  - If the value differs from the bench, change all twelve on side A
- [x] Start-up dark: 12 V applied with the RP2040 in BOOTSEL and with the firmware booting: no
  digit flashes. 2026-11-28, all six tubes fitted (user watching): 12 V and 5 V switched on with
  the RP2040 in BOOTSEL: dark. With 12 V on, reset to BOOTSEL (1200-baud touch), firmware copied,
  boot (`chain=1`, `nix12_en=0`, `bl=0`): dark throughout
- [x] Full load, one digit lit on every tube:
  - NIX_HV ___ V
  - 12 V input current ___ A (budget 0.39 A; bench 0.329 A at 175 V into the 11 kΩ dummy)
  - 2026-11-28, `show 123456`, `bl 255`, `on 600`: NIX_HV (TP103, meter) **168.53 V** (171.3 V
    with no tubes, 170.48 V with one); 12 V input **0.271 A** (3.25 W; `sw12` 11.98 V). Firmware
    `hv` 172.8-174.0 V (≈ 2.5 % high). Module whine barely audible (user: likely silent with the
    cover on). Ripple under load not scoped (skipped)
  - Firmware `peak` reached **193.0 V** within ≈ 100 s with no serial traffic: 7 V below the
    200 V trip. Single readings well above the meter's 168.5 V, so a false `hv_over` trip is
    possible under load. Product firmware: trip on several consecutive readings
  - **Scope ground on board GND gives false `hv_over` trips** (2026-11-28). With the scope probe
    on TP103 and its ground clip on board GND: a trip at `peak` 296.4 V as the probe was
    connected, then a trip at every switch-on (`hv` ≈ 200.3 V), tubes dark. The scope showed
    TP103 rising smoothly to ≈ 170 V with no overshoot, so the HV was fine and the reading
    ≈ 18 % high. Scope disconnected: clean switch-on (`peak` 177.4 V), and full load for 60 s
    with no serial traffic: `hv` 173.0 V, `peak` 177.0 V. Likely a ground loop (scope earth and
    the PC's USB ground) shifting the ADC's ground. The 193.0 V peak above may have had the
    same cause, if the probe was still connected from Gate 3. Measure HV with the meter, or a
    scope on a floating supply / differential probe
  - Module and Q101 temperature after a warm-up run of ___ min ___
  - 2026-11-28: `123456`, `bl 255`, `on 660` (11 min): module and Q101 at room temperature to the
    touch, no warming noticed (user). Firmware at 10 min: `hv` 171.2 V (173.9 V at the start,
    so ≈ 2.7 V lower; meter not read: module drift or the reading, not known), `peak` 178.6 V,
    `sw12` 11.99 V, no fault
- [x] Dimming, PWM on `DRV_BL`. Recorded in hardware.md:
  - Frequency ___ and minimum duty ___ at which every digit still ignites without flicker
  - NIX_HV stays in regulation (`NIX_HV_SENSE`, scope on TP103)
  - No audible noise ___
  - 2026-11-28, `123456`, sweep at **20 kHz**, duty 255 → 128 → 64 → 32 → 16 → 8 → 4 (6 s
    each): full at 255, 128 and 64; **partial from 32** (6.3 µs on per 50 µs period; user,
    repeated sweep). Minimum usable duty at 20 kHz: 64 (25 %), only a 4:1 range. `hv`
    172.1-172.3 V, no fault
  - Same sweep at **500 Hz**, adding 2 and 1: very good dimming down to **8** (3 %, 62.5 µs on
    per 2 ms); **partial from 4** (31 µs on) (user). A 32:1 range. `hv` 172.3 V, no fault
  - **Decided: 500 Hz, duty 8-255** (user, 2026-11-28). No whine or flicker noticed (user).
    Regulation: `hv` steady through both sweeps (TP103 not scoped)
- [x] Result copied into bringup.md step 6 (2026-11-28)

## Stage 3 — into the enclosure: harnesses, encoder, RTC and WWVB

**Arrangement** (user, 2026-11-22; [enclosure](../../enclosure/README.md)):
* Base plate: the dekatron controller board, the ZS-042 (RTC), the ES100 carrier and the Nixie
  HV module.
* Front plate: the display module (CYD) and the encoder.
* Top cover: the Nixie board and the dekatron's housing. The Nixie board is held by machine
  screws in knurled brass inserts, so it comes out for service.

**Harnesses:**
* Mount everything first, then cut each harness to length in place, with a service loop so the
  top cover can be lifted and the Nixie board turned over to reach side A.
* Board ends are soldered with the Nixie board out of the cover (printed plastic softens near
  the iron), after the temporary leads are removed; then the board goes back on its screws.
* Board end: wires soldered through the landing holes, each through its cable-tie hole.
* Wire: silicone-insulated 26 AWG (user, 2026-11-23); J104 needs 600 V-rated insulation
  ([hardware.md](../../docs/hardware.md), harness wire).
* **Every supply wire runs with its own GND wire**, side by side and zip-tied along the route
  (twisting is awkward with silicone wire). Keep all the GND wires: J102's GND carries the
  module's input current (0.33 A steady, 7.3 A inrush peak), which would otherwise return
  through J101's GND, the I2C reference. J104's GND keeps the HV return beside `NIX_HV`.
  J101 and J102 run together as one bundle to the dekatron board, and so do J103 and J104 to
  the module (user, 2026-11-23).
* Module end: single-pin female jacks on the module headers, each wire with a printed label
  naming its signal.
* Jacks go on **by the module's silk names, never by position**.
* J302 and J303 carry only +3V3 and 3.3 V logic.

- [ ] Temporary leads removed from J101-J104, holes cleared
- [x] NIX_LV: J101 to the dekatron board's J302: +5V, GND, SDA, SCL, GND, NIX_SPARE
  - Soldered (user, 2026-11-28). Colours: GND black, SDA green, SCL white, NIX_SPARE yellow,
    +5V red. SDA green and SCL white on every harness (user's convention)
- [x] 12V_IN: J102 (+12V_IN, GND) to the dekatron board's NIX_12V; bundled with J101, zip-tied
  - Soldered (user, 2026-11-28); J101 not yet, so the RP2040 ran from USB. Fed from a 12 V
    adapter into the dekatron board's PWR_IN: `chain` 197 tests, 0 fails. HV on: `sw12` 12.32 V
    blanked, 12.12 V with `123456` at bl 255 / 500 Hz; NIX_HV 174.4 / 173.8 V (firmware, about
    2 % high); all six tubes lit fully; no fault. Off on the 10 s timeout: 74.3 V 4 s later
- [ ] 12V_MODULE: J103 (+12V_SW, GND) to the module's 12 V input
- [ ] HV_MODULE: J104 (NIX_HV, GND) from the module's output; 600 V-rated insulation, strain
  relief at both ends; bundled with J103, zip-tied, routed apart from the ES100 harness
- [ ] Display module (CYD), on the dekatron board, not this one: the dekatron board's `DISP`
  (J301) to the CYD's plugs, by the module's printed names. J301 pin 1 `5V_DISP` to the UART /
  power plug **5V**; 2 `GND` (power) to that plug's **GND**; 3 `GND` (I2C return) to the 3V3
  plug's **GND**; 4 `SCL` to the SPI plug's **IO18**; 5 `SDA` to its **IO27**. RXD, TXD, 3.3V,
  IO35, IO19 and IO23 unconnected; no microSD card. `SDA`, `SCL` and their `GND` bundled, `5V`
  with its `GND`; service loop for the front plate; routed apart from the HV wiring and the
  ES100 ([hardware.md](../../docs/hardware.md#display-harness))
- [x] Encoder (PEC11R): J301 pin 1 A, 2 B, 3 switch, 4 GND (to the encoder's common C and switch
  pin 2). Solder the encoder terminals quickly (Bourns: hand soldering not recommended)
  - Encoder end soldered (user, 2026-11-27); board end at J301 soldered (user, 2026-11-28).
    Colours: pin 1 A yellow, 2 B green, 3 switch blue, 4 GND black (to C, jumpered to the other
    switch pin)
- [x] RTC (ZS-042): J302 pin 1 +3V3, 2 GND, 3 SDA, 4 SCL
  - Wired by silk name (user, 2026-11-28), on the bench before the enclosure: VCC red, GND black,
    SDA green, SCL white; module end on jacks
- [x] WWVB (ES100): J303 pin 1 +3V3, 2 GND, 3 WWVB_SDA, 4 WWVB_SCL, 5 WWVB_EN, 6 WWVB_IRQ. Supply
  pair (+3V3, GND) bundled side by side like the others, not twisted (user, 2026-11-23; the data
  sheet, p. 25, advises twisted supply wires: twist them if reception is poor); harness kept clear
  of the antenna rods and routed apart from the HV wiring and the module
  - Soldered (user, 2026-11-28); routing in the enclosure still to do. Colours: +3V3 red, GND
    black, WWVB_SDA green, WWVB_SCL white, WWVB_EN blue, WWVB_IRQ yellow
- [x] ES100 antennas: orthogonal to each other and parallel to the floor (AN-005), as far as the
  enclosure allows from the Nixie HV module and the dekatron board's L102 (reception runs only
  with both converters off, at night; [hardware.md](../../docs/hardware.md#time-sources))
  - Positioned (user, 2026-11-29): orthogonal, parallel to the floor, as far from the wiring as
    the enclosure allows
- [ ] Flux cleaned at the harness landings

**Gate 5 — bring-up step 7**

- [ ] Unpowered continuity, each wire from its board pad to the named module pin ___; no pad-to-pad
  shorts; +3V3 to GND not a short at each module ___ Ω
- [ ] With the dekatron board: NIX_LV and NIX_12V continuity ___; the Nixie RP2040 answers as an
  I2C target on the main bus ___; both boards power up dark ___
  - Not yet measured: continuity and power-up dark. The I2C part: on 2026-11-28, with display
    firmware v0.2 on the CYD (USB) and the 12 V adapter into the dekatron board's PWR_IN, the
    RP2040 answered at 0x21 and the DS3231 at 0x68 through J101. Bench run: RTC read, Nixie HV on,
    `213714` UTC on the tubes with separators blinking, dekatron lit and sweeping at 1 step/s.
    Then in the assembled enclosure: Nixie 173.1 V, `sw12` 12.15 V, no fault; dekatron lit, index
    10/10, no skips. Bus counters since boot: 1445 reads and 168 confirmed writes, no read,
    write, status or confirmation errors. RTC to the PC's UTC within the same second, OSF clear
    after the power-down. Time zone set to `SYST:TZ -480,US` (Pacific).
  - 12 V adapter unplugged and replugged with both tubes lit (bench, CYD on USB): Nixie latched
    `sw12_low` and the dekatron `vin`, both dark, as designed. Neither controller rebooted (boot
    counts unchanged): their logic stayed powered, presumably from the CYD's USB 5 V back through
    `5V_DISP` and J101. Whether the CYD blocks that path (a diode on USB 5 V) is _open_. Cleared
    from the CYD's menu (Clear faults); both tubes came back.
  - After the enclosure power-down, both boot counters read 1 (the dekatron's was 19, the
    Nixie's 2). The code increments and commits a flash record every boot; a write cut short at
    power-up would reset it, but the cause is not established. Check: two power cycles from the
    adapter, counts expected 2 then 3
  - Power cycle of the adapter with the CYD's USB left in: neither controller restarted (uptime
    unbroken), both latched their supply fault, and were cleared from the menu. A full unplug
    (USB and adapter, 10 s) then: both counters **3** (from 1), uptime ≈ 40 s, no watchdog
    reset. The count persists across power-off; but both boards counted two boots for one
    power-up, cause not established (a bounce of the 5 V rail as the adapter went in is one
    candidate). Watch on later power-ups
- [ ] Final harness, HV: 12 V applied with the RP2040 in BOOTSEL: tubes dark, NIX_HV 0 V ___; HV
  on: NIX_HV at the setpoint ___ V, every tube lights ___
  - 2026-11-28, firmware/nixie v0.1 on USB, 12 V through the dekatron board, no I2C master:
    `show 123456`, `bl 255`, `on`: all six tubes lit (user). At 1.4 s `hv_on=1`, NIX_HV 175.0 V (peak 176.2; firmware, about
    2 % high), `sw12` 12.12 V, no trip on the 3-reading filter. Master loss 5 s after `HV_ON`:
    HV off, frame blanked, `off_reason=master_loss`; NIX_HV 95.6 V 0.7 s later. A first run
    tripped master loss at once (the timer counted from boot with no master): fixed, `HV_ON` now
    restarts it. Trip filter with HV off: `inject` 1 and 2 readings no trip, 3 latched `hv_over`,
    `clear` released it. Boot with 12 V off: `chain=0`, then 1 without a command once 12 V came up
- [x] Encoder: turns count both ways with no missed detents; push switch
  - 2026-11-28, firmware/nixie v0.1, status polled over USB: one detent CW `enc` +1, one CCW -1,
    three CW +3 (one count per detent, clockwise up); push and release each counted once, button
    level 1 while held. Repeat with the knob in the front plate
- [ ] ES100:
  - With `WWVB_EN` high, register 0x0D at address 0x32 reads 0x10 ___
  - With `WWVB_EN` low, no answer (shutdown)
  - `WWVB_IRQ` idles high ___
  - Bench, 2026-11-28, on the new J303 harness (12 V off, the RP2040 as master on I2C0, firmware
    `es100`, run twice): `WWVB_EN` high, **ID 0x10**; `WWVB_EN` low, no answer (shutdown);
    `WWVB_IRQ` high in both states; `wwvb_en=0` at rest. Repeat in the enclosure with the final
    routing
- [ ] RTC on the main bus: it answers at its address ___
  - Bench, 2026-11-28 (no display module; the RP2040 as master on I2C1 for the command, firmware
    `rtc` / `rtcset`; ZS-042's own pull-ups only): **answers at 0x68**. First read 2000-01-01
    00:01:54 with `osf=1` (never set, or the cell flat). Set to UTC 2026-11-28 16:38:05: `osf=0`,
    ticking (16:38:10 at the PC's 16:38:10.9). Temperature 23.00 °C. **Cell backup:** 12 V, 5 V
    and USB off for ≈ 2 min, then 16:40:28 at the PC's 16:40:28.8, `osf=0`: time kept on the
    LIR2032. Still to do: with the ESP32 as master, in the enclosure
  - Needs an I2C controller and the bus pull-ups: the dekatron board's pair over NIX_LV, or the
    ZS-042's own if kept
  - DS3231 address `_open_` in hardware.md until its datasheet is in `docs/datasheets/`
- [ ] Result copied into bringup.md step 7

## After the board

- [ ] Nixie HV module trimmer: final setpoint chosen at Gate 4 (full load, by brightness), then
  fixed with glue once the clock is fully assembled (user, 2026-11-21)
- [ ] A WWVB reception with both HV supplies off (Phase 3/4)
- [ ] Flashing access in the enclosure: side A faces down, so U301's USB-C and BOOT face into the
  enclosure (service access or a USB extension, Phase 4)
