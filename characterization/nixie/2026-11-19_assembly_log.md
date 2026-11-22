# Nixie controller/mount — assembly log, board 1

Working copy of [assembly.md](../../hardware/nixie/assembly.md) as of 2026-11-19, filled in
during the build. The checklist itself is maintained there; this file records what was done and
measured on this board.

> [!WARNING]
> High voltage (~175 V), at your own risk. Read the [README safety section](../../README.md#safety-read-this-first)
> before Stage 4.

The board is populated one section at a time, with the [bring-up](../../docs/bringup.md#nixie-subsystem-phase-2)
step for that section run before the next one is soldered, as on the
[dekatron board](../../hardware/dekatron/assembly.md). Side A (F.Cu) carries every part except the tubes;
the six IN-14s go on side B last, once everything on side A has passed its gate, because the
board no longer lies flat on side B once they are fitted. Within each stage the order is
fine-pitch ICs, then small passives batched by part, then discretes, then through-hole.

The RTC (ZS-042) and the WWVB receiver (ES100 carrier) are not on the board: they are mounted in
the enclosure and wired to J302 and J303 there (Stage 6), as is the front-panel encoder (J301).
Their on-board pull resistors and filter are fitted earlier, at Stage 3, while side A is still
easy to reach.

Every part comes from [`bom.csv`](../../hardware/nixie/bom.csv). Each line below is one reel or bag: value, part
number, package, references. Rules:

* **Batch by part number, not by value.** Three different 12k parts: R106 (`ERJ-8ENF1202V`, 1 %
  1206), R108 (12k 1 % 1206, kit only if the kit is 1 %) and the six MRS25 anode resistors
  (through-hole). Three different 10 µF parts: C101 and C301 are 16 V tantalum (polarized, 5 V
  rail); C305 is 25 V X7R ceramic on the 12 V logic rail and must not be a tantalum.
* **Unmarked 1206 capacitors:** 0.1 µF, 0.01 µF, 3.3 µF and 10 µF all look alike. Open one bag at
  a time.
* **Same package, different part:** Q102 (MMBT3904) and D101 (BAT54S) are both SOT-23; check the
  marking.
* **Kit resistors** (no part number in the BOM) are batched by value. R309 is **two 1k stacked**
  on one 1206 footprint (500 Ω; user, 2026-11-21): ≈ 0.14 W in each at the 24 V input clamp, so
  use kit parts rated ≥ 0.25 W.
* **R305-R308 (ES100 pulls):** R305 and R306 are not fitted (the carrier has 10k I2C pull-ups);
  R307 and R308 are 10k from the kit ([carrier log](../../characterization/nixie/2026-11-19_es100_carrier.md)).
* **Decimal-point resistors:** the value is chosen on the bench (Stage 5.0) and confirmed on tube
  1's pair (R211, R212) at Gate 5a before the other ten are fitted.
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
- [x] Nixie HV module: trimmer set to **175 V** on the bench and fixed with glue (never toward its
  maximum: it may have no overvoltage protection; [hardware.md](../../docs/hardware.md#nixie-board-electrical-design-phase-1a-draft-2026-10-26), HV limit).
  Set with a 10k 2 W load (≈ 17.5 mA; dissipates ≈ 3.1 W at 175 V, above its rating, so
  setpoint to be rechecked on a cooler load)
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

## Stage 0 — module switch, drivers and level shifter on the bare board

Q101 (DPAK) goes on first: its tab is reflowed with paste and hot air (as the dekatron board's
Q102), and it sits in the 11 mm gap between U201 and U202, so hot air there later would disturb
their leads. The three HV5622s follow. They are the board's only fine-pitch parts (PQFP-44,
0.8 mm, no exposed pad). U302 goes on last. Q101's gate stays floating until R101 is fitted at
Stage 2, which is harmless because no 12 V reaches the board before then.

- [ ] IPD50P04P4L-11, `IPD50P04P4L11ATMA2`, TO-252: Q101, paste on the tab pad, reflowed with hot
  air, then the gate and source leads touched up with the iron
- [ ] HV5622, `HV5622PG-G`, PQFP-44: U201, U202, U203 (3; no spare ordered): pin 1 aligned, all four
  sides tacked and checked before soldering the rest
- [ ] CD40109B, `CD40109BNSRE4`, SOP-16 (5.3 mm body): U302, pin 1 aligned

**Gate 0**

- [ ] Q101: tab wetted along its edge, solder visible at the leads (microscope); +12V_SW (TP102) to
  +12V_IN (TP101) not shorted, diode test red on TP102 reads one diode drop (body diode) ___ V
- [ ] No bridges between pins on any of the four chips (microscope, every side)
- [ ] No pin lifted: each lead wetted to its pad (microscope)
- [ ] Each HV5622: VDD to VSS not shorted (meter)
- [ ] Flux cleaned, especially between the HVOUT pins

## Stage 1 — 5 V, 3.3 V, MCU, blanking pull-downs

The 5 V landing, the RP2040-Zero (its own regulator makes +3V3), U302's 3.3 V bypass and the two
`BL` pull-downs, so the tubes-dark default is in place as soon as the MCU is fitted.

Capacitors

- [ ] 0.1 µF 50 V X7R, `CC1206JPX7R9BB104`, 1206: C302, C304 (2)
- [ ] 10 µF 16 V tantalum, `F911C106MAAAJ6`, 3216-18: C101, C301 (2, **polarized**, + to +5V)

Resistors, 1206

- [ ] 10k (kit): R301 (`DRV_BL` pull-down)
- [ ] 100k (kit): R310 (`DRV12_BL` pull-down)

MCU module

- [ ] RP2040-Zero: U301, USB-C toward the right board edge, castellations centred on their pads.
  As on the dekatron board: tack two opposite corners, check it sits level, then stand a cut-off
  1/4 W resistor lead in each castellation, solder it to the board pad and the castellation, trim
  flush. Check each joint with a meter, castellation to its board trace

Harness

- [ ] NIX_LV: J101 (harness to the dekatron board's J302, or bench leads for now): +5V, GND, SDA,
  SCL, GND, NIX_SPARE, through its cable-tie hole

**Gate 1 — bring-up step 1** (acceptance: rails in tolerance, tubes-dark default in reset)

- [ ] Flux cleaned
- [ ] Unpowered, to GND (not a short): +5V (TP104) ___ Ω, +3V3 (TP305) ___ Ω
- [ ] Bench 5 V on J101, current limit set low: ___ mA
- [ ] +5V (TP104) ___ V; +3V3 (TP305) ___ V; input current ___ mA
- [ ] RP2040-Zero enumerates over USB (BOOTSEL)
- [ ] In BOOTSEL (RP2040 not running code): `DRV_BL` (TP310) ___ V (≈ 0 V, R301)
- [ ] USB only, J101 unpowered: +5V (TP104) ___ V (noted only; on the clock, the dekatron board's
  ideal diode U104 stops this reaching its rail)
- [ ] Result copied into bringup.md step 1

## Stage 2 — 12 V input, 12 V logic rail, module switch

The 12 V landing, the HV5622 / CD40109B logic supply (R309, D301, C305 and the chip bypasses),
the module's 12 V switch with its soft start, and the switched-12 V sense. The module is not
connected yet (J103 and J104 stay empty until Stage 4).

Capacitors, 1206

- [ ] 0.1 µF 50 V X7R, `CC1206JPX7R9BB104`: C104, C201, C202, C203, C303 (5)
- [ ] 3.3 µF 25 V X7R, `CGA5L1X7R1E335K160AC`: C102
- [ ] 10 µF 25 V X7R, `C1206C106K3RAC7210`: C305 (ceramic, not the tantalum)

Resistors, 1206

- [ ] 47k (kit): R101, R102, R104 (3)
- [ ] 10k (kit): R103
- [ ] 100k (kit): R107
- [ ] 12k 1 % (kit if 1 %): R108
- [ ] 1k, ≥ 0.25 W (kit): R309, two stacked: one on the pads, the second soldered on top, end to end

Discretes

- [ ] MMBT3904, SOT-23: Q102
- [ ] MMSZ5243B (13 V), SOD-123: D301 (cathode band)
- (Q101 is already fitted, at Stage 0)

Harness

- [ ] 12V_IN: J102 (harness to the dekatron board's NIX_12V, or bench leads for now)

**Gate 2 — bring-up step 2** (acceptance: logic rail in range; switch off by default and on only
by command)

- [ ] Flux cleaned
- [ ] Unpowered, to GND (not a short): +12V_IN (TP101) ___ Ω, +12V_SW (TP102) ___ Ω, +12V_LOGIC (TP306) ___ Ω
- [ ] Bench 12 V on J102 (current limit low ___ mA) and 5 V on J101
- [ ] +12V_IN (TP101) ___ V; +12V_LOGIC (TP306) ___ V (design ≈ 0.23 V below +12V_IN: R309 at
  ≈ 0.45 mA; HV5622 VDD range 10.8-13.2 V); 12 V input current ___ mA
- [ ] RP2040 in BOOTSEL: +12V_SW (TP102) ___ V (≈ 0 V: R101 holds Q101 off, R104 holds Q102 off)
- [ ] 12 V applied with 5 V absent: +12V_SW ___ V (≈ 0 V); `DRV12_BL` (at an HV5622 `BL` pin)
  ___ V, held low by R310
- [ ] Bring-up firmware flashed. `NIX12_EN` on, no load: +12V_SW ___ V; NIX12_SENSE (TP302) ___ V
  (design 1.29 V at 12 V) and the firmware's reading ___ V
- [ ] `NIX12_EN` off: +12V_SW falls back toward 0 V
- [ ] Result copied into bringup.md step 2

## Stage 3 — driver logic, readback, encoder filter, time-module pulls (no HV)

Everything left on side A except the HV parts: the readback divider, the encoder filter and the
ES100 pulls. Then the drivers are exercised with the logic rail up and no HV.

Capacitors, 1206

- [ ] 0.01 µF 25 V X7R, `12063C103JAT2A`: C308, C309, C310 (3)

Resistors, 1206

- [ ] 100k (kit): R314
- [ ] 33k (kit): R315
- [ ] 10k (kit): R302, R303, R304, R311, R312, R313 (6, encoder filter)
- [ ] 10k (kit): R307 (`WWVB_IRQ` pull-up), R308 (`WWVB_EN` pull-down). R305, R306 not fitted

**Gate 3 — bring-up step 3** (acceptance: frames shift, latch and read back; every output
switches; tubes dark at start-up)

- [ ] Flux cleaned (cathode area especially)
- [ ] 12 V and 5 V on, J104 empty (no HV), tubes not fitted
- [ ] At boot: `DRV_BL` (TP310) low until the firmware has shifted and latched a blank frame
- [ ] TP307 (`DRV_DATA`), TP308 (`DRV_CLK`), TP309 (`DRV_LE`) during a frame (scope): clock ≤ 1 MHz,
  data changes on the rising edge, `LE` pulse after the 96th clock ___
- [ ] Readback: a frame shifted twice returns on GP12 unchanged (several patterns: all 0, all 1,
  walking 1) ___. `DRV_DOUT` (TP301) high ___ V (design 2.43-3.39 V), low ___ V (≤ 0.25 V)
- [ ] Output walk, one output on at a time: a 10k from +3V3 (TP305) to the pad under test reads
  ≈ 0 V when its output is on and ≈ 3.3 V when off (HV5622 off-state leakage ≤ 10 µA). The 60
  digit cathodes at the tube footprint pads; the 12 decimal-point outputs at the HV5622-side pad of
  R2n1 / R2n2 (not fitted yet; find the pad by continuity). Against the HV_MAP table in
  [hardware.md](../../docs/hardware.md#nixie-board-electrical-design-phase-1a-draft-2026-10-26):
  tube 1 ___ 2 ___ 3 ___ 4 ___ 5 ___ 6 ___. A pad that also goes low for a neighbour's output is
  a bridge at the HV5622
- [ ] `BL` low with a frame latched: every pad reads ≈ 3.3 V
- [ ] PWM on `DRV_BL`: TP310 and the HV5622 side follow (scope) ___
- [ ] Encoder filter: ENC_A / ENC_B / ENC_SW at 3.3 V idle; J301 pins 1-3 to pin 4 (GND) shorted
  briefly with a lead: each GPIO goes low ___
- [ ] ES100 lines with nothing on J303: `WWVB_EN` low; `WWVB_IRQ`, `WWVB_SDA`, `WWVB_SCL` high where
  their pulls are fitted ___
- [ ] Result copied into bringup.md step 3

## Stage 4 — HV monitor, anode resistors, HV module (no tubes)

> [!WARNING]
> From here the board carries ~175 V. Rated probes, one hand, nothing touched while powered.

Capacitors, discretes

- [ ] 0.1 µF 50 V X7R, `CC1206JPX7R9BB104`, 1206: C103
- [ ] BAT54S, `BAT54S RFG`, SOT-23: D101

Resistors

- [ ] 12k 1 %, `ERJ-8ENF1202V`, 1206: R106
- [ ] 1M HHV-50, `HHV-50FT-52-1M`, through-hole: R105
- [ ] 12k MRS25, `MRS25000C1202FRP00`, through-hole: R210, R220, R230, R240, R250, R260 (6)
- [ ] Before J104 is wired, unpowered: NIX_HV (TP103) to GND ___ Ω (≈ 1.01 MΩ, R105 + R106)

Harness to the module

- [ ] 12V_MODULE: J103 (+12V_SW, GND) to the module's 12 V input
- [ ] HV_MODULE: J104 (NIX_HV, GND) from the module's output; HV-insulated wire (as the dekatron's
  anode wire, e.g. UL1015)

**Gate 4 — bring-up step 4** (acceptance: HV at the setpoint, monitor agrees with the meter,
firmware cut-off works, HV off by default)

Safety first:

- [ ] Discharge check before every touch: NIX_HV (TP103) below 30 V. R105 (1 MΩ) is the bleeder:
  the module alone fell below 30 V in about 2-3 s through 1 MΩ on the bench
  ([log](../../characterization/nixie/2026-11-01_hv_module.md)); here ___ s
- [ ] Flux cleaned, HV side especially

HV off by default:

- [ ] 12 V and 5 V on, RP2040 in BOOTSEL: NIX_HV ___ V (0 V); +12V_SW ___ V (0 V)
- [ ] RP2040 flashed while 12 V is on: NIX_HV stays at 0 V throughout ___

HV on (bring-up firmware, auto-off set):

- [ ] Switch-on ramp (scope on +12V_SW, the 12 V current through a 1 Ω shunt as on the bench):
  delay after enable ___ ms, 10-90 % ramp ___ ms, current peak ___ A (simulation: 34-57 ms,
  5.5-7.3 ms, 1.6-1.9 A with the dekatron PTC in the path)
- [ ] NIX_HV (TP103, meter) ___ V (175 V set); firmware `NIX_HV_SENSE` ___ V (≈ 2.08 V at 175 V,
  ratio 84.3); NIX12_SENSE ___ V
- [ ] 12 V input current, no tubes ___ mA (bench: 13 mA at 176 V into 1 MΩ)
- [ ] Ripple on TP103 ___; overshoot at switch-on ___
- [ ] Cut-off: `trip 150` (below the 175 V setpoint), then `on`: `NIX12_EN` drops, `FAULT hv_over`
  latched, and HV decays ___; `trip 200` (or reset) restores the threshold, `clear`
- [ ] Off: NIX_HV below 30 V in ___ s
- [ ] Result copied into bringup.md step 4

## Stage 5 — tubes

Tubes go on side B with their plastic lead spacers, standing vertical, leads through to side A
and soldered there. The height is set by the standard lead spacers supplied with the tubes (user,
2026-11-19): leads trimmed with a good margin before seating, then cut to size on side A after
soldering, so no cut length is decided in advance. Pin 1 (anode, square pad) is at the back; the tube's front (between digits 5
and 6, the arrow in the glass bottom marks pin 1) faces the board's front edge. The footprint was
checked against the spacer on a 1:1 print (2026-11-11). From here, rest the board on standoffs in
its M3 holes, never on the tubes.

**5.0 — bench test, before any tube is soldered**

The leads cannot be unsoldered without shortening them, so each tube is checked first on the HV
lab supply (voltage regulated, adjustable current limit), wired as on the board: anode through a
12k (as R2n0) to the supply's +, cathodes to its − in turn. Clip leads (insulated mini-grabbers),
not solder; if a joint is soldered, only at the lead tip, which is trimmed off at Stage 5, away
from the glass seal. Pins from the board's N1 footprint (checked against the spacer on the 1:1 print), pin 1
the anode (arrow in the glass bottom).

- [ ] Each change of a clip lead: output off, voltage below 30 V first
- [ ] Current limit set just above one digit's 2.5 mA (design), at the lowest setting that lets
  a digit run; the 12k stays in the anode lead as well
- [ ] Per tube, one digit connected, voltage raised slowly from below the strike: strike voltage
  ___ V (IN-14 ≤ 170 V; the board runs at 175 V)
- [ ] Per tube at 175 V: each digit 0-9 lights fully, glow covers the whole digit ___; both points
  light ___; voltage across the 12k with one digit ___ V (design ≈ 30 V). A digit that lights
  unevenly: run it for a while and recheck (cathode poisoning in old stock)
- [ ] Decimal-point resistor, on one tube: point to − through 150k (kit, as R2n1 / R2n2). Voltage
  across the 150k with the point alone ___ V and with a digit also lit (digit cathode to −) ___ V.
  Acceptance ≤ 0.3 mA alone (≤ 45 V across 150k); design ≈ 0.27 mA alone, ≈ 0.09 mA beside a
  digit. Too bright → next kit value up, and repeat. Value chosen ___, recorded in
  [hardware.md](../../docs/hardware.md#nixie-board-electrical-design-phase-1a-draft-2026-10-26)
- [ ] Readings into `characterization/nixie/` as a dated file, one row per tube

**5a — tube 1 and its decimal-point resistors**

- [ ] Point resistors, value from 5.0, 1206: R211, R212
- [ ] N1: leads trimmed with a good margin, standard spacer fitted, seated, orientation checked,
  leads soldered on side A, then trimmed to size there
- [ ] Flux cleaned around the lead ring

**Gate 5a — bring-up step 5**

- [ ] Discharge checked; HV on
- [ ] Strike: each digit 0-9 lights fully at 175 V ___ (IN-14 ignition ≤ 170 V)
- [ ] Digit current: voltage across R210 ___ V with one digit lit (design ≈ 30 V: 2.5 mA,
  (175 − 145) V / 12k; IN-14 ≤ 2.5 mA)
- [ ] Decimal points, confirming the bench value on the board: voltage across R211 / R212 with
  the point alone ___ V and with a digit lit ___ V; same acceptance as 5.0 (≤ 0.3 mA alone). Dim
  beside a digit → noted (the shared anode resistor limits it). If it differs from the bench,
  change the value here, before the other ten are fitted
- [ ] Result copied into bringup.md step 5

**5b — tubes 2-6**

- [ ] Decimal-point resistors, value from 5a: R221, R222, R231, R232, R241, R242, R251, R252, R261, R262 (10)
- [ ] N2, N3, N4, N5, N6: as N1
- [ ] Flux cleaned around every lead ring

**Gate 5b — bring-up step 6** (acceptance: every digit and point on every tube; dark start-up;
stable at full load)

- [ ] Discharge checked; HV on
- [ ] Every digit and both points on each tube, in the HV_MAP order: tube 1 ___ 2 ___ 3 ___ 4 ___ 5 ___ 6 ___
- [ ] Start-up dark: 12 V applied with the RP2040 in BOOTSEL and with the firmware booting: no
  digit flashes ___
- [ ] Full load, one digit lit on every tube: NIX_HV ___ V; 12 V input current ___ A (budget
  0.39 A; bench 0.329 A at 175 V into the 11 kΩ dummy); module and Q101 temperature after a
  warm-up run of ___ min ___
- [ ] Dimming: PWM on `DRV_BL`, frequency ___ and minimum duty ___ at which every digit still
  ignites without flicker; NIX_HV stays in regulation (`NIX_HV_SENSE`, scope on TP103); no audible
  noise ___. Recorded in hardware.md
- [ ] Result copied into bringup.md step 6

## Stage 6 — encoder, RTC and WWVB harnesses (in the enclosure)

The encoder (front panel), the ZS-042 and the ES100 carrier are mounted in the enclosure and the
harnesses are cut to length there. Board end: wires soldered to J301 / J302 / J303 through their
cable-tie holes. Module end: single-pin female jacks on the module headers, each wire with a
printed label naming its signal; jacks go on **by the module's silk names, never by position**.
J302 and J303 carry only +3V3 and 3.3 V logic.

- [ ] Encoder (PEC11R): J301 pin 1 A, 2 B, 3 switch, 4 GND (to the encoder's common C and switch
  pin 2). Solder the encoder terminals quickly (Bourns: hand soldering not recommended)
- [ ] RTC (ZS-042): J302 pin 1 +3V3, 2 GND, 3 SDA, 4 SCL
- [ ] WWVB (ES100): J303 pin 1 +3V3, 2 GND, 3 WWVB_SDA, 4 WWVB_SCL, 5 WWVB_EN, 6 WWVB_IRQ; supply
  pair (+3V3, GND) twisted; harness routed apart from the HV wiring and the module
- [ ] ES100 antennas: orthogonal to each other and parallel to the floor (AN-005), as far as the
  enclosure allows from the Nixie HV module and the dekatron board's L102

**Gate 6 — bring-up step 7**

- [ ] Unpowered continuity, each wire from its board pad to the named module pin ___; no pad-to-pad
  shorts; +3V3 to GND not a short at each module ___ Ω
- [ ] Encoder: turns count both ways with no missed detents; push switch ___
- [ ] ES100: with `WWVB_EN` high, register 0x0D at address 0x32 reads 0x10 ___; with `WWVB_EN` low,
  no answer (shutdown); `WWVB_IRQ` idles high ___
- [ ] RTC on the main bus (needs an I2C controller and the bus pull-ups: the dekatron board's pair
  over NIX_LV, or the ZS-042's own if kept): it answers at its address ___ (DS3231 address
  `_open_` in hardware.md until its datasheet is in `docs/datasheets/`)
- [ ] Result copied into bringup.md step 7

## After the board

- [ ] With the dekatron board: NIX_LV (J101 ↔ dekatron J302) and NIX_12V (J102 ↔ dekatron J102)
  harness continuity; Nixie RP2040 answers as an I2C target on the main bus; both boards power up
  dark
- [ ] A WWVB reception with both HV supplies off (Phase 3/4)
- [ ] Flashing access in the enclosure: side A faces down, so U301's USB-C and BOOT face into the
  enclosure (service access or a USB extension, Phase 4)
- [ ] Final flux clean and inspection before the board goes into the enclosure
