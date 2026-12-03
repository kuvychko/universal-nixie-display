# Hardware

Electrical design, open decisions and harness tables. Values here are design records: an entry is
only filled in once it has a source (datasheet, measurement, simulation or explicit decision).

## Board revisions

Record the exact revision of every purchased module before footprints or pin maps depend on it.

| Item | Assumed | Confirmed revision / evidence |
|---|---|---|
| ESP32 display board | ESP32-2432S028R family (as in nanovolt-divider) | **Confirmed** (user, 2026-10-05): same module as nanovolt-divider — ESP32, CH340 USB serial, 320×240 ILI9341, XPT2046-type resistive touch, microSD. See [Display harness](#display-harness) |
| Controller MCU | RP2040-Zero (Waveshare) | **Confirmed** (user, 2026-10-05): RP2040-Zero, headerless. Mount by its castellated edge pads soldered directly to the carrier (no header stack height); footprint must also leave the USB-C connector and BOOT/RESET buttons reachable |
| A101 socket | Existing socket on hand | **Confirmed** (user, 2026-10-06): stock socket for the A-101; pin numbering per the tube. Mounting dimensions: enclosure phase. **Availability:** A101 tubes are easy to buy (eBay, at reasonable prices), but the original PL30-2p (ПЛ30-2п) socket is very rare; the user found none for sale (2026-10-11). A reproduction will probably need a different or custom socket (see D10). Candidate, untested here: a 3D-printable PL30-2p replacement for the A-101 / A-102 on [Printables](https://www.printables.com/model/1337925-dekatron-nixie-tube-socket-pl30-2p-for-a-101-a-102); the user's first choice for a reproduction |
| Nixie HV module | Amazon B09D94N3MX | Bench data 2026-11-01 ([log](../characterization/nixie/2026-11-01_hv_module.md)): 150-204 V by trimmer, about 70 % efficient. Inrush 7.3 A peak through a 1 Ω shunt, decays in ≈ 1.2 ms, then ≈ 0.6 A for ≈ 40 ms until the output is up; 0.329 A steady (2026-11-06, same log; read from scope cursors, approximate). Ripple _open_ |
| 12 V adapter | Isolated 12 VDC | Connector **confirmed** (user, 2026-10-05): 2.1 mm barrel plug into a chassis-mounted jack the user already has; jack wired to the board. Adapter not yet bought: rating to be specified generously from the power budget (D5). Assume centre-positive, but D4 must survive reversed polarity |

## Dekatron controller/PSU

First deliverable. One KiCad project in `hardware/dekatron/` with hierarchical sheets:
**power** (12 V input, 5 V/3.3 V, HV converter), **tube** (bias, guide drivers, index sense),
**mcu** (RP2040-Zero, USB, I2C, links/test points).

### Phase 1A decision register

Exit criterion (plan §9): voltage/current requirements, logic levels, USB power paths, socket
pinout and sectional test provisions defined.

| ID | Decision | Status | Notes / inputs needed |
|---|---|---|---|
| D1 | A101 operating point: anode supply, anode resistor, tube current, guide bias and pulse amplitude | **Decided** 2026-10-05 | HV rated for 500 V, set to 450 V at first bring-up; see [A101 operating point](#a101-operating-point-d1) |
| D2 | HV converter topology (direct boost / boost + multiplier / flyback / 12→5 V + AD01A-style) | **Proposed** | Boost to HV/3 plus Cockcroft-Walton tripler, LM5156H controller; see [HV converter](#hv-converter-d2) |
| D3 | HV output current budget (tube + bias + dividers) and margin | **Proposed** | 1 mA at HV, about 4.4 mA at the boost node; see [HV load budget](#hv-load-budget-d3) |
| D4 | 12 V input protection: reverse polarity, fuse/PTC, TVS, inrush | **Proposed** | Barrel adapters of either polarity exist, so reverse-polarity protection is mandatory. Input arrives by wire from the chassis jack, not a board-mounted jack |
| D5 | 5 V buck capacity | **Proposed** | ≈ 0.63 A peak estimate, buck rated 2 A; 12 V adapter 2 A; see [Power budget](#power-budget) |
| D6 | USB power paths: VBUS isolation/selection for ESP32 USB and standalone RP2040 debug | **Decided** 2026-10-06 | Ideal diode on every external 5 V feed (one design block); no reliance on a USB isolator; see [USB power paths](#usb-power-paths-d6) |
| D7 | HV enable default and defined tube state while the RP2040 is in reset/BOOTSEL | **Proposed** (HV part) | LM5156H EN/UVLO pulled down; the RP2040 `HV_EN` drives it directly; see [Controller IC](#controller-ic). Guide drivers: base pull-downs so reset = guides at rest. RP2040 GPIO reset state confirmed (pulled-down inputs) |
| D8 | Guide driver circuit and its input current at 3.3 V | **Proposed** | MMBTA42 low-side switch per guide; 0.24 mA from the RP2040; see [Guide drivers](#guide-drivers-d8) |
| D9 | Index sense: threshold, level translation to 3.3 V, protection | **Proposed** | MMBTA92 level shifter, 220k/13k divider, Schottky clamp; 2.67-2.95 V out; see [Index sense](#index-sense-d9) |
| D10 | A101 socket pinout, verified against the tube drawing | **Decided** 2026-10-06 | User's tube is an A-101 in a stock socket for this tube (RSH30 base / PL30-2p socket), so the socket follows the tube pinout in [A101 pinout](#a101-pinout). Wiring check before first HV: [bringup.md](bringup.md). The original socket is rare (see the socket row above): a substitute must keep this pinout and the anode wire's separation, and the printed socket housing (`enclosure/dekatron-bench-test/`) fits the original socket only |
| D11 | Sectional test provisions: removable links, test points, dummy-load landing | **Proposed** | Links L1-L14, HV inhibit jumper, dummy-load footprints, test-point list; see [Test provisions](#test-provisions-d11) |
| D12 | Discharge path and target discharge time | **Proposed** | No dedicated bleeder: the always-connected feedback and monitor / OVP dividers (2.71 / 2.71 MΩ) discharge HV, < 50 V in 1.1 s (2.0 s with one divider open; simulated); target < 50 V within 10 s without firmware; see [Discharge](#discharge-d12) |
| D13 | Clearance/creepage rules for ~450 V, component voltage ratings | **Proposed** | Four net classes, `HV` ≥ 3.0 mm; one leaded HHV-25 / HHV-50 per high-voltage leg (2026-10-07); see [Clearance and ratings](#clearance-and-ratings-d13) |
| D14 | Connectors: 12 V in, 5 V out, I2C, programming access | **Decided** 2026-10-06 (approach) | Harness wires solder directly to board pads; connectors only at the far end where a module needs one. Dekatron harness soldered at both ends. See [Harness landings](#harness-landings-d14) |

### A101 operating point (D1)

**Tube data** (tube-tester.com A101 page; see [references.md](references.md)):

| Parameter | Value |
|---|---|
| Operating (supply) voltage | 425 V min, 450 V typ |
| Maintaining voltage | 130-170 V |
| Anode/cathode current | 300-450 µA, 400 µA typ |
| Guide bias (guides vs. main cathodes) | +36 to +44 V |
| Guide pulse | −150 Vp |
| Output (index) voltage | 20 V, with 33 kΩ cathode resistor typ |
| Max counting speed | 1 kHz |
| Base / socket | RSH30 (РШ30) / PL30-2p (ПЛ30-2п), 13 pins |

**Original datasheet** (Reflector (Sovtek) A-101 product sheet, "этикетка", accepted December
1989; `docs/datasheets/dekatrons/A-101_02.pdf`, see [references.md](references.md)). It
supersedes the summary above where they differ:

| Parameter (limiting operating values) | Datasheet | Summary above |
|---|---|---|
| Supply voltage | ≥ 420 V | 425 V min, 450 V typ |
| Guide bias (control electrodes vs. indicator cathodes) | 36-44 V, set with no control pulses applied | +36 to +44 V |
| Control pulse amplitude | 135-200 V: the swing of the pulse at the test circuit's input (see note) | −150 Vp |
| Control pulse duration | 200-1000 µs | — |
| Counting rate | 0.01-1000 Hz; maximum ≤ 1 / (3 × control pulse duration) | 1 kHz |
| Working current | 0.3-0.45 mA, measured in the cathode circuit | 300-450 µA |
| Overload current / time | ≤ 1.5 mA / ≤ 5 min | — |
| Output pulse amplitude | ≤ 20 V | 20 V with 33 kΩ |
| Readiness time in darkness | ≤ 5 s | — |
| Maintaining voltage | not given | 130-170 V |

Datasheet notes and application instructions, translated:

* **Slow counting is limited.** Operation at counting rates below 0.01 Hz (one step per 100 s)
  is allowed for **no more than 1 hour**.
* **Exercise after slow running.** After operation at ≤ 1 Hz, the tube should be "trained" at
  ≥ 100 Hz for at least 20 minutes.
* **Two glows at switch-on.** When the anode voltage is applied, two indicator cathodes may glow
  at once; this should clear after a reset pulse.
* Operating position any, natural cooling. Its test circuit uses a 510 kΩ anode resistor mounted
  at the tube socket, 33 kΩ cathode resistors and a stabilised 400-500 V supply.
* **What the control pulse amplitude measures** (read from the test circuit, not stated in the
  sheet). The voltmeter reads the "управляющий импульс" at its source; C2 couples it onto a node
  that VD1 clamps to the bias +U_см, and it reaches guide 1 through R3 ∥ C1 and guide 2 through
  R4 / C3. So 135-200 V is the guides' **swing** from their bias, not their voltage against the
  cathodes. Applied in full from a +40 V bias it would take a guide to about −95 to −160 V
  against the cathodes; the coupling network delivers somewhat less.

Consequences for this design:

* **The control pulse is the largest deviation.** Our guides swing about 90 V, from +40 V to
  about −50 V against the cathodes (bench: about 91 V calculated, to −63 V; it stepped reliably by
  eye). That swing is about half to two-thirds of the datasheet's 135-200 V, and the depth below
  the cathodes a third to a half of what the full swing would reach. Known and accepted (see the
  reference circuit below); bring-up step 3 confirms margin on the board.
* **Phase durations.** Start the firmware's guide phases inside the datasheet's 200-1000 µs. By
  its 1 / (3 × duration) rule, 200 steps/s allows phases up to 1.67 ms, so the homing target is
  compatible with the whole 200-1000 µs range.
  **Measured** (board 1, 2026-11-12, 453 V, warm tube; [speed sweep](../characterization/dekatron/2026-11-12_speed_sweep.md)): clean in both
  directions for every phase from 50 to 500 µs, up to 3000 steps/s at 50-75 µs phase, as long as
  the rest after the step (period − 3 × phase) was ≥ 67 µs. Steps were lost at 30 µs phase at
  any rate and at 20 µs nearly always; miscounts at rests of 33-50 µs. NDX crosses 2.0 V
  30-40 µs after the second guide releases. Follow-up (2026-11-15,
  [speed sweep](../characterization/dekatron/2026-11-15_speed_sweep.md)): 50 µs phase clean at
  4000 steps/s (rest 100 µs), failing at 5000 (rest 50 µs); 40 µs phase marginal. Guide overlap
  ([log](../characterization/dekatron/2026-11-15_overlap_soak.md)): at 100 µs per guide and
  2000 steps/s the handover is clean from full overlap down to a 20 µs gap with neither guide
  driven, and fails from 30 µs. The firmware's operating phase and maximum rate are chosen from
  these with margin (firmware/dekatron/README.md); a one-hour soak at that point lost no count.
* **Static glow is a tube-life limit, not just a display choice.** See plan §5: the controller
  must not leave the discharge on one electrode for long; it exercises the tube or turns HV off.
* **Strike timeout.** Allow at least 5 s for the first strike in a dark enclosure before
  reporting a fault.
* **Power-up state.** A double glow can follow switch-on. Homing must not trust the index or the
  position until the tube has been stepped and one glow confirmed (plan §5).

**Reference circuit** (AD01 Dekatron Shield, M. Moorrees 2017, schematic and BOM images):
MC34063 driving paralleled 2N5551 from 5 V to 140 V, a BAV21 tripler to ~420 V (unloaded
maximum), anode resistor 470 kΩ. A divider from 140 V (33k / 47k / 47k) makes **G+ ≈ 104 V**
and **RTN ≈ 52 V**: the main cathodes return to RTN, not ground. Each guide is pulled up to G+
through 470 kΩ and pulled to ~0 V by an MPSA42 (10 kΩ base resistor). Index K1 drives the emitter
of an MPSA92 PNP whose base sits at RTN; its collector feeds 220k / 22k to the logic input.

Consequences, computed from those values:

* **Elevated cathodes are what let ground-referenced NPN switches drive the guides.** Guide rest =
  G+ − RTN ≈ +52 V (datasheet +36-44 V); guide pulled to 0 V = −RTN ≈ −52 V, a swing of
  ≈ 104 V. That is under the original datasheet's 135-200 V control pulse swing (the summary's
  −150 Vp); the reference
  demonstrates it transfers the glow. We keep the scheme and treat the reduced pulse as a known
  deviation to confirm at bring-up.
* **The divider is not stiff.** The tube's ~0.4 mA flows *into* RTN, whose Thevenin resistance is
  29.6 kΩ, so lighting the tube moves RTN from 51.8 to 63.7 V and G+ from 103.6 to 108.5 V.
  Bias and pulse depend on whether the tube is lit. **Proposed:** derive RTN with a shunt element
  (zener or TL431 + HV transistor) that sinks the tube current, and G+ as RTN + 40 V from a
  supply that can source the guide pull-up current.
* **Reference anode current runs high.** (420 − 52 − V_m)/470k = 422-507 µA for V_m = 130-170 V
  with RTN unloaded; the 420 V figure is the unloaded maximum, which loading pulls down.
* **Index output at 3.3 V.** The PNP collector saturates near RTN, so the input sees
  RTN × R16/(R15 + R16): 4.6 V with 22k. With R15 = 220k, R16 = 13k gives 2.8 V at RTN = 50 V
  (RP2040 V_IH = 2.0 V) and 3.1 V at 55 V. Add a clamp to 3V3; the 220k limits fault current.
* **Guide drive at 3.3 V works.** 10 kΩ base resistors give (3.3 − 0.7)/10k = 0.26 mA base
  current. The collector carries the 470k pull-up current (~0.2 mA) plus the glow current while the
  glow sits on that guide (~0.4 mA), so forced beta ≈ 2.3: saturated with wide margin.

**Proposal:**

| Parameter | Proposed | Basis |
|---|---|---|
| RTN (main-cathode return) | +50 V, regulated | Reference ≈ 52 V, made load-independent |
| G+ (guide rest) | RTN + 40 V = +90 V | Centre of datasheet bias range |
| Guide pulse | Guide switched to ~0 V: −50 V vs. cathodes, a 90 V swing | Reference practice; original datasheet says a 135-200 V swing, 200-1000 µs |
| Anode supply HV | **Option A:** 450 V to ground (400 V above RTN); **Option B:** 500 V to ground (450 V above RTN) | See below |
| Anode resistor | A: 660 kΩ (2 × 330k HHV-50); B: 800 kΩ (330k + 470k) | Keeps 300-450 µA across V_m 130-170 V and HV ±5 % |
| Tube current | A: 314-443 µA (379 typ); B: ≈ 319-431 µA | Within datasheet 300-450 µA |
| Step rate | ≤ 200 steps/s for homing (plan §5) | Datasheet 0.01-1000 Hz; below 0.01 Hz for ≤ 1 h only (plan §5) |

The datasheet supply figure (425 min / 450 typ) is referred to the cathodes. With cathodes at
+50 V, Option A gives the tube 400 V, below the datasheet minimum but more than the reference's
≤ 368 V, which works. Option B meets the datasheet typical. Anode resistor dissipation is ~0.1 W
in either case.

**Decision (user, 2026-10-05):** rate every HV component, clearance and the converter for
Option B (500 V), and set the regulator for Option A (450 V) at first bring-up. Raise the setpoint
only if striking or glow transfer is marginal. The setpoint is fixed by the feedback resistor, and
the anode resistor is paired with it. It was designed as **660 kΩ at 450 V** (314-443 µA) and
**810 kΩ at 500 V** (315-426 µA), both within 300-450 µA over V_m 130-170 V and HV ±5 %. Since the
0207 rework (2026-10-07, [Component conventions](#component-conventions)) it is two Yageo HHV-50
in series, in E12 values (HHV stock follows E12; 332k and 402k were not stocked): **2 × 330k =
660 kΩ**, the design value, and **330k + 470k = 800 kΩ** for 500 V (1.2 % below 810 kΩ: currents
≈ 319-431 µA), inside 300-450 µA. Two parts rather than one because a shorted anode puts the full
550 V across the leg: 0.46 W, which two 0.5 W parts share at 0.23 W each (500 V option: 0.16 W in
the 330k, 0.22 W in the 470k). In normal operation each dissipates 67 mW at 0.45 mA.

### HV converter (D2)

| Candidate | Assessment |
|---|---|
| Direct boost 12 → 450 V | Conversion ratio 37.5: duty ≈ 97 % in continuous mode, switch rated > 500 V plus ringing. Rejected |
| **Boost 12 → HV/3, CW tripler** | Duty ≈ 92 %, workable (the same class as common 12 → 170 V Nixie supplies). Switch sees only ~150-167 V. The boost node also supplies G+ and RTN directly, as in the reference. **Proposed** |
| Flyback 12 → 450 V | One magnetic, but a custom or scarce transformer, and G+/RTN would be derived from 450 V dissipatively. Not worth it at < 1 W |
| 12 → 5 V buck + reference AD01 circuit | Proven, but its 160 V 2N5551 switches cap the tripler at ~420 V, below the decided 450-500 V. Fallback only |

Proposed structure, to be refined and simulated in Phase 1B:

* Boost stage, **feedback taken from HV** (changed in Phase 1B). Regulating V_b, as the reference
  does, left HV at 442 V with a dark tube: the controller idles once V_b is satisfied while the
  always-connected HV loads drain the stack top, and the stack runs ~8 V per stage short of 3 × V_b. With HV
  feedback V_b floats to ~157 V for 450 V. The RP2040 also measures HV for diagnostics.
* Switch: an external MOSFET rated ≥ 250 V, driven from 12 V (the 5 V-input reason the reference
  used bipolar switches does not apply here).
* Controller IC: **TI LM5156H** proposed; see [Controller IC](#controller-ic).
* Multiplier diodes and capacitors rated for the 500 V case with margin (e.g. ≥ 600 V diodes,
  since the 250 V BAV21 used in the reference has too little margin at V_b = 167 V).

### Controller IC

Requirements: runs from the protected 12 V input; drives an external low-side MOSFET; has a
shutdown input that can be made to default **off** whenever the RP2040 is in reset, unpowered or
being flashed (D7); cycle-by-cycle current limit; actively produced; a package that can be hand-
soldered; and a simulation model that runs in ngspice (Phase 1B).

| Candidate | Status | Supply | Shutdown | Model | Verdict |
|---|---|---|---|---|---|
| MAX1771 | Not recommended for new designs (ADI) | 2-16.5 V | SHDN pin | None found | Rejected: lifecycle |
| LT3757 | Active | 2.9-40 V | SHDN/UVLO pin | Encrypted LTspice only; ngspice cannot run encrypted models | Rejected: no usable model |
| MC34063 + gate driver | Active | 3-40 V | None | Generic | Rejected: no shutdown, two parts, voltage-mode |
| UC3843 / UCC28C43 | Active | UVLO 8.4 V on / 7.6 V off; UC3843 recommended **12-28 V** | None: gate VCC or pull COMP low | Unencrypted PSpice transient (UCCx8C43) | Rejected: 12 V input minus protection drop is below the recommended minimum |
| LM3478 | Active | 2.97-40 V | FA/SD: **high** = off, abs max 7 V | Unencrypted PSpice transient (rev. B) | Alternate: default-off needs a clamped pull-up from 12 V plus an inverter; 325-600 ns minimum on-time |
| **LM5156H** (LM51561H) | Active (datasheet SNVSBV2, 2020) | 2.97-16 V with BIAS = VCC; 3.5-60 V otherwise | EN/UVLO: **low** = off, rated to V_BIAS | Unencrypted LM5156-Q1 PSpice transient (rev. H) | **Proposed** (user suggestion, 2026-10-06) |

Why the LM5156H: the enable pin is active-high and rated to the full input, so a pull-down resistor
alone makes HV default off and the RP2040 drives it directly. Its light-load behaviour is better
(minimum on-time ~180 ns at 100 kHz, with documented pulse skipping), and it adds a ±1 %
reference, a ±7 % current limit, adjustable soft-start and a PGOOD output. The LM51561H is the
same part with hiccup-mode overload protection, on the same footprint.

Datasheet values that constrain the design (LM5156H, SNVSBV2):

| Parameter | Value | Design consequence |
|---|---|---|
| FB reference | 1.00 V ±1 % | Sets V_b through the feedback divider |
| Switching frequency | 100 kHz-2.2 MHz set by RT (220 kΩ → 100 kHz) | Run near the low end: DCM at our light load, lower switching loss at 150 V |
| Maximum duty cycle | 93 % typ, 90 % min at 100 kHz (85 % at 2.2 MHz) | CCM at full load would need 93 %, so the boost **must operate in DCM**. At the 4.4 mA design load DCM needs D ≈ 0.33 (100 µH, 100 kHz, illustrative values). Verify at startup and low input |
| Minimum on-time | ~180 ns at 100 kHz (Fig. 8-12); 50 ns at 2.2 MHz | Even 0.5 mA load needs ~1.1 µs on-time: margin |
| Gate drive (VCC) | 6.85 V typ (6.5-7.0 V) | MOSFET must be specified at V_GS ≤ 6 V, rated ≥ 250 V |
| Current-limit threshold | 100 mV ±7 % (CS abs max 0.3 V) | Sense resistor sets the cycle-by-cycle limit |
| EN/UVLO | On above 0.52 V (0.4-0.7 V); switching above UVLO 1.5 V; abs max V_BIAS + 0.3 V; must not float | Pull-down resistor plus direct RP2040 drive (3.3 V > 1.575 V max) |
| Shutdown current | 2.6 µA typ at 12 V | |
| OVP | FB above 110 % of V_REF | Tracks FB, so it does **not** cover an open feedback divider |
| PGOOD | Open drain, low when FB < 90 % of V_REF; abs max 18 V | Pull up to 3V3 and read on an RP2040 input |
| Package | HTSSOP-14 (PWP), 0.65 mm pitch, exposed pad to AGND | **Accepted** (user, 2026-10-06): hand assembly with solder paste under a microscope, at the limit of the user's skill. Footprint: paste-reduced exposed-pad aperture, thermal vias to the bottom ground plane so the pad can also be reflowed from the back, and generous fanout so reworking it is practical |

**Shutdown (D7), proposed scheme:** a pull-down resistor on EN/UVLO and the RP2040's `HV_EN` output
drives it through a series resistor. Unpowered, in reset or in BOOTSEL, the pin is low and the
converter is off. No line UVLO divider: a divider from 12 V would turn the converter on without
the RP2040. The RP2040 measures the 12 V input itself and withholds `HV_EN` when it is low.

**Independent overvoltage shutdown:** if the top resistor of the feedback divider fails open, FB
falls to 0 and the converter runs to its current limit with no voltage limit. A second, independent
divider from **HV** (the regulated quantity since Phase 1B) drives a TLV3011 comparator, which pulls
EN/UVLO low above **543.7 V**. Since the 0207 rework (2026-10-07) this divider is shared with the HV
monitor: HV → HHV-25 2.7M → `HV_SENSE` tap → 7.87k → OVP tap → 6.2k → GND, so the OVP trips at
1.242 V × 2.71407 MΩ / 6.2 kΩ = 543.7 V and `HV_SENSE` reads HV / 192.9 (2.7M top since 2026-10-07:
the stocked HHV-25 value; 6.2k, an E24 value, since 2026-10-08, was 6.19k for 544.6 V; earlier
4.64M / 14.0k / 10.5k, 551.8 V, then 4.7M / 14.0k / 10.7k, 548.4 V). Feedback stays on its own
divider: if one divider served both, its top resistor opening would blind the OVP at the same moment
it removes feedback. Sharing monitor and OVP leaves one weak point, a monitor clamp diode shorted to
GND, which also blinds the OVP tap; that takes a second fault (feedback must also fail) to matter.
Simulated with the feedback divider open (`fault_fbopen.cir`): HV ramps at ~7 V/ms at the current
limit. With 100 nF on `HV_SENSE` the OVP tap lagged HV by the equivalent of 15.8 V (trip near
568 V), so that capacitor became 10 nF (1.6 V lag). With the tube dark (`fault_fbopen_dark.cir`,
near-ideal comparator, 2.7M / 7.87k / 6.2k divider) the OVP trips at **545.1 V**, then bursts the
converter with HV between 542.7 and 544.5 V; V_b peaks at 185.6 V (below its own trip, 200.7 V) and
the switch node at 186.5 V (MOSFET 500 V, 2.7×). 545.2 V needs 2.73 mm under the D13 rule, inside
the 3.0 mm used. (Earlier dividers: 6.19k bottom tripped at 545.8 V, 4.64M / 10.5k at 553.4 V,
4.7M / 10.7k at 550.3 V.) (An
earlier tube-lit run that "levelled at 546.9 V" was the comparator model's soft edge clamping EN.)
**The OVP does not latch**, as simulated: with the feedback divider open, HV sits at the trip
until firmware drops `HV_EN` on seeing `OVP_TRIP` low (review item 5 below). `HV_SENSE` gives a
second check: 2.82 V at the trip against 2.34 V at 451.0 V and 2.60 V at 501.0 V.
**A further divider watches V_b** (added in the Phase 1B review): with
feedback from HV, an open tripler diode or capacitor makes HV fall while the controller drives V_b
upward, unseen by the HV OVP. A second TLV3011 trips at **200.7 V** (HHV-25 2.2M / 13.7k: 1.242 V × 2.2137 MΩ / 13.7 kΩ; was 2.0M / 12.4k, 201.6 V, until those values proved unstocked; V_b is ≈ 157 V
at 450 V and ≈ 175 V at 500 V), wired-OR on the same EN/UVLO node. The RP2040 also measures HV and can drop `HV_EN`,
but that does not replace a hardware limit.

**R112 (0 Ω) joins the EN/UVLO node to GP8 (`OVP_TRIP`).** It is fitted from Stage 1, but as a
part rather than a trace so the RP2040 can be taken off the HV-safety node without cutting
copper. The pull-down, `HV_EN` drive, both comparators and the LM5156 EN pin all meet on EN/UVLO,
and the MCU is the one thing on it that can load it unexpectedly (review item 4: GP8's default
pull-down). Lifting R112 separates that from the converter when EN reads low or HV will not start.
The pad can also take a series resistor if GP8 ever needs current limiting into EN/UVLO (the same
hazard as `HV_EN` under [USB power paths](#usb-power-paths-d6)); value _open_, none planned.
(Rationale recorded 2026-10-23 from the design, not a measurement.)

**Variant choice (LM5156H vs LM51561H):** hiccup mode limits stress during a sustained HV short
(a probe slip or arc), but may also trip while the tripler capacitors charge at startup. Simulate
startup in 1B with the slowest soft-start that is acceptable; decide the population option from
that. Both fit the same footprint.

### HV load budget (D3)

| Load | At HV (450 V) | Basis |
|---|---|---|
| Tube via anode resistor | ≤ 0.43 mA | D1 worst case |
| Feedback divider 2.71 MΩ | 167 µA | Feedback moved to HV in Phase 1B; HHV-25 2.7M + 2 × 3.0k |
| Monitor / OVP divider 2.71 MΩ | 167 µA | `HV_SENSE` and the independent OVP share it (0207 rework); also the HV discharge path with the feedback divider (D12) |
| V_b OVP divider 2.21 MΩ | 71 µA at V_b | Review fix; loads V_b, not HV |
| **Total / design value** | ≈ 0.77 mA / **1 mA** | ~1.3× margin. No dedicated bleeder since the 0207 rework; the 2.7M divider tops (stocked; 4.7M had a 10-week lead time) draw 0.15 mA more than 4.7M would |

| Load at boost node V_b | Current | Basis |
|---|---|---|
| Tripler, reflected | 3 mA | 3 × 1 mA design value |
| G+ / RTN regulator feed | 1.7 mA (2.1 mA at 500 V) | 40.2k from V_b (tube sheet); includes the guide pull-up current |
| **Total** | **≈ 4.7 mA, 0.74 W at 157 V (0.89 W at 175 V)** | |

At an assumed 75 % efficiency that is ~75-80 mA from 12 V. The HV section is a small part of the
12 V budget; the 5 V rail and the Nixie module dominate (D5).

### Guide drivers (D8)

One identical channel per guide (G1, G2):

```
G+ (90 V) ──[R_PU 470k]──┬──────────── guide pin (G1 = pin 5, G2 = pin 10)
                         │
                         C
 GUIDE_n ──[R_B 10k]──┬──B  Q: MMBTA42 (NPN, 300 V, SOT-23)
 (RP2040)             │  E
                  [R_BE 47k]│
                      │  │
                     GND GND
```

| Item | Value | Basis |
|---|---|---|
| Rest | Guide at G+ = RTN + 40 V (D1) | Transistor off |
| Pulse | Guide pulled to V_CE(sat) ≈ 0 V, i.e. −50 V vs. the cathodes | Reference practice (D1) |
| Collector current, on | 0.62 mA: 0.19 mA pull-up + ≤ 0.43 mA glow current while the glow sits on the guide | D1 worst-case tube current |
| Base current | 0.24 mA from 3.3 V: (3.3 − 0.75)/10k minus 0.75/47k | Forced β ≈ 2.6 against h_FE ≥ 25 at 1 mA (Nexperia MMBTA42): deep saturation |
| RP2040 load | 0.24 mA per pin | Trivial |
| Voltage stress | V_CE ≤ G+ = 90 V | MMBTA42 V_CEO 300 V |
| Release (rise) | τ = 470k × (C_re ≤ 3 pF + electrode and wiring) ≈ 5-9 µs for 10-20 pF; 10-90 % in 10-21 µs | Small against the 5 ms step period at 200 steps/s |
| Reset state | R_BE holds Q off: both guides at rest while the RP2040 is unpowered, in reset or in BOOTSEL | D7 |

* **Why the glow moves on.** While the glow sits on a guide, its current flows through Q to ground.
  When Q releases, the guide can only rise through 470 kΩ; 0.4 mA through 470 kΩ would need
  188 V, more than G+, so the glow cannot stay and transfers to the next main cathode.
* **RTN must not depend on tube current.** While the glow is on a guide, the tube current bypasses
  RTN entirely. The RTN shunt regulator therefore needs its own bias feed, sized so it stays in
  regulation with zero tube current (the 1 mA allowance in D3). Simulate this in 1B.
* **Step sequence** (one main-cathode step clockwise; reverse the order for the other direction):
  G1 on → G2 on → G1 off → G2 off, all from rest. Phase durations are firmware parameters, set at
  bring-up within the 200 steps/s budget, starting inside the datasheet's 200-1000 µs control
  pulse; the datasheet limits counting to 1 kHz and to 1 / (3 × pulse duration). Measured
  limits on board 1: [A101 operating point](#a101-operating-point-d1), phase durations.
* **Resistor voltage ratings.** The 470 kΩ pull-up sees up to 90 V, within a 1206 part's rating
  (see [Component conventions](#component-conventions)).

### Index sense (D9)

```
RTN (50 V) ──┬───────────────[R_E 220k]──┐
             │                           │
             B   Q: MMBTA92 (PNP, 300 V) E ──── K1 (pin 13, index cathode)
                                         C
                                         │
                                   [R15 220k]
                                         │
 NDX (RP2040, ADC-capable pin) ──────────┼──[C 1 nF]── GND
                                         ├──[R16 13k]── GND
                                         └──|>|── 3V3   (Schottky clamp)
```

| Item | Value | Basis |
|---|---|---|
| Glow on K1 | K1 rises to RTN + V_EB; Q saturates; collector ≈ RTN + 0.4 V | Reference circuit topology |
| Output high | (RTN + 0.4) × 13k / 233k = **2.67 / 2.81 / 2.95 V** at RTN = 47.5 / 50 / 52.5 V (±5 % zener) | RP2040 V_IH = 2.0 V min at IOVDD 3.3 V (datasheet Table 625) |
| Output low | 0 V: R_E holds K1 at RTN, Q off, R16 pulls down | |
| Current split, glow on K1 | 0.22 mA through the divider, the rest of the ~0.4 mA via the base into RTN | RTN regulator sinks it (D8 note) |
| Fault: RTN regulator fails to V_b (167 V) | Unclamped output 9.3 V; the clamp conducts 0.74 mA through R15 into 3V3 | Clamp is mandatory. R15 is one HHV-25 220k (rated 1600 V) for the 167 V fault |
| Filter | 1 nF with 12.3 kΩ Thevenin: τ = 12 µs | Sample ≥ 60 µs (5τ) after both guides return to rest (plan §5: check index only at a settled phase). Measured: NDX above 2.0 V from 30-40 µs after release, glow transfer and filter together (board 1, 453 V, [speed sweep](../characterization/dekatron/2026-11-12_speed_sweep.md)) |
| Reset/unpowered | Q is driven by the tube only; with the RP2040 unpowered the clamp to an unpowered 3V3 rail limits the pin | Check the RP2040's unpowered-pin limits in 1B |

* **Use an ADC-capable pin** (RP2040 GPIO26-29). Firmware normally reads it digitally (Schmitt
  input), and the analog level is available for diagnostics, e.g. a weak or intermittent glow.
* The other nine cathodes return to RTN directly. Per plan §5, each is broken out through a link or
  test pad so more sensing channels can be added later without a respin.

### Test provisions (D11)

Plan §9 brings the board up section by section on the final PCB, so each section can be cut off.
Schematic references: L1-L5 below are `LK1`-`LK5` (`LK` avoids clashing with inductor references).
Links are **0 Ω 1206** on low-voltage nets and **wire-link footprints at ≥ 7.62 mm pitch** on HV
nets (desolder to open; the open gap then meets the HV clearance rule).

| Link | Opens | Used in bring-up step |
|---|---|---|
| L1 | Protected 12 V → HV boost (BIAS and inductor) | 1: low-voltage rails without the converter |
| L2 | 5 V buck output → board 5 V loads and external feeds | 1: check the buck unloaded |
| L3 | V_b → tripler DC column | Fault isolation only, **never powered open**: with feedback and OVP on HV, an open L3 leaves the boost unregulated (review, Phase 1B) |
| L4 | Tripler output (after the HV dividers) → anode resistor string | 2: HV on a dummy load, tube section isolated |
| L5 | V_b → G+ / RTN regulators | 3: bias rails brought up separately |
| JP_HVINH | 2-pin header: shunt fitted = EN/UVLO held low | Any time: HV cannot start, whatever the firmware does |

* **HV dummy load, off-board** (no footprint since Phase 1C: it could not sit next to HV_STACK
  without crowding a mounting hole or the board edge): one Yageo HHV-50 1M (0.5 W,
  3500 V) soldered across TP108 (`HV_STACK`) and a GND point with L4 open; 0.46 mA and 0.21 W at
  455 V. Removed after step 2. (The V_b dummy load
  was removed in the Phase 1B review: the boost cannot be run without the tripler.)
* **Test points**: `VIN_PROT`, `5V`, `3V3`, `VCC` (LM5156), `SW` (switch node, with an adjacent
  ground for a short scope-ground spring), `V_B`, `HV` (`HV`-class clearance, silkscreen warning),
  `G+`, `RTN`, `G1`, `G2`, `NDX`, `HV_EN`, `PGOOD`, and a `GND` point at each section. HV test
  points are for bring-up with rated probes only; in the enclosure all HV nodes are inaccessible
  (plan §4).

### Discharge (D12)

* **No dedicated bleeder** (user, 2026-10-07). The two always-connected HV dividers, feedback
  (2.71 MΩ) and monitor / OVP (2.71 MΩ), sit directly across the tripler output upstream of link L4,
  so they stay connected whatever is isolated. Together they are 2.36 MΩ, less than the 4.8 MΩ
  bleeder they replace. Neither is ever switched, so discharge needs no firmware, and either one
  alone still meets the target.
* **V_b node:** discharged by its own 2.2 MΩ bleeder (HHV-25) and the 2.21 MΩ V_b OVP divider. G+
  and RTN discharge through their regulators and feeds.
* **Target:** every node **below 50 V within 10 s** after `HV_EN` falls or 12 V is lost, by the
  passive path alone.
* **Capacitance budget:** sized for a single fault, one HV divider open: τ = 2.71 MΩ × C_eff, so
  550 V (OVP trip) → 50 V in 10 s requires **C_eff ≤ 0.87 µF** as seen from the HV node.
* **Simulated** (`hv_discharge.cir`, from 450 V, passive paths only): HV below 50 V in **1.10 s**
  with both dividers, **2.23 s** with the feedback divider open and **2.03 s** with the monitor
  divider open; V_b below 50 V in 0.22-0.30 s (2.7M divider tops; 4.7M tops gave 1.94 / 3.93 /
  3.47 s). The feedback-open case read 2.03 s before the 6.19k → 6.2k change, which alters that
  case's discharge path by 0.01 %: the tube-extinction model makes it sensitive, so read ±0.2 s.
* **Measured in 1D** (plan §9): discharge curve from 450 V and from the 500 V setting.
* Optional, decide in 1B: a neon indicator across HV through its own string, which glows while HV
  is present without firmware. It costs about 0.3 mA of HV load.

### Clearance and ratings (D13)

**The board is uncoated:** no credit is taken for solder mask or conformal coating, so rules use
the IPC-2221B **B2** column (external conductors, uncoated, sea level to 3050 m). 301-500 V row:
2.5 mm, plus 0.005 mm per volt above 500 V (Altium and Viox IPC-2221B calculators).

| Net class | Members | Design maximum | IPC-2221B B2 | Rule (to any other class) |
|---|---|---|---|---|
| `HV` | Tripler stage nodes, HV output, HV divider tops, anode string, tube anode | 550 V (OVP trip, 110 % of the 500 V rating) | 2.75 mm | **3.0 mm** |
| `VB` | V_b, switch node | 200 V (≈ 195 V at the 550 V OVP trip with HV feedback) | 1.25 mm (151-300 V row, *verify*) | **1.5 mm** |
| `BIAS` | G+, RTN, guides, cathodes, index high side | 100 V | 0.6 mm (51-100 V row, *verify*) | **0.8 mm** |
| `LV` | 12 V and below | 25 V (TVS clamp) | 0.1 mm | Fab minimum |

* *Verify*: these rows were not legible in the sources consulted. Check them against the IPC-2221B
  table before freezing the KiCad rules; the rules above already carry margin.
* **HV to HV, VB or HVSTR: 1.5 mm** (Phase 1C correction). Adjacent tripler and string nodes differ by
  ≤ ~300 V (IPC-2221B B2 151-300 V row: 1.25 mm), and a 3.0 mm rule cannot be met inside the parts that
  join them: a tripler SMA diode has ≈ 2 mm between its pads. The 3.0 mm
  rule applies between HV and bias or logic nets (up to ~450 V). Implemented as pair rules in
  `hardware/dekatron/dekatron.kicad_dru`; the project's net classes carry only the 0.2 mm base.
* **High-voltage resistor legs** are single leaded parts since the 0207 rework: an HHV-25 on a
  DIN0207 footprint at 10.16 mm pitch has ≈ 8 mm between its pads, an HHV-50 at 15.24 mm ≈ 12 mm,
  so the 3.0 mm `HV` rule holds across the part itself. The `HVSTR` class (1.5 mm) now covers only
  the node between the two anode resistors (`STR_A1`).
* Implemented as KiCad net classes plus custom rules (`.kicad_dru`), recorded in development.md.
* **Component ratings:** every part rated ≥ 1.5 × its maximum simulated voltage at OVP trip.
  Multiplier diodes ≥ 600 V (D2). Capacitor ratings follow from the 1B tripler simulation (a
  capacitor across the full HV needs a 630 V part or a series pair). Resistors: one rated leaded
  part per high-voltage leg ([Component conventions](#component-conventions)).
* **Wire:** harness conductors that carry HV are 600 V-insulated (e.g. UL1015).

### Harness landings (D14)

**Decision (user, 2026-10-06):** wires solder directly to the board, with connectors only at the far
end where a module needs one. The dekatron harness is soldered at both ends, to the board and to
the socket. This saves space and avoids connector voltage ratings; it follows nanovolt-divider's
display harness. The tube itself still plugs into its socket, so a tube can be swapped.

| Landing | Wires | Far end |
|---|---|---|
| `PWR_IN` | `+12V_IN`, `GND` | Panel switch, then the chassis barrel jack |
| `NIX_12V` | `+12V_NIX`, `GND` (after its resettable fuse) | Purchased Nixie HV module input |
| `DISP` | `5V_DISP`, `GND` (power), `GND` (I2C), `SCL`, `SDA` | The display module's UART/power plug (5V, GND) and SPI plug (IO18 = SCL, IO27 = SDA), plus the 3V3 plug's GND ([Display harness](#display-harness)) |
| `NIX_LV` | `5V_NIX`, `GND`, `SDA`, `SCL`, `GND`, spare (e.g. global blank) | Nixie controller board (Phase 2) |
| `TUBE` | Anode (J201, alone), G1, G2, K1 (index), RTN (J202): 5 wires | A101 socket, soldered; K0, K2-K9 tied together at the socket onto the RTN wire |
| `JP_HVINH` | 2.54 mm header + shunt (a bench jumper, not a harness) | — |
| — | RP2040-Zero programming: its own USB-C, BOOT and RESET at the board edge; no SWD on its edge pads | — |

Rules for every landing:

* **Silkscreen signal names at every pad, never only numbers.** nanovolt-divider's numbered silk
  did not match its module and invited a reversed 5 V.
* **Strain relief at the board:** each harness passes through a relief hole (wire through a
  larger hole, then back to its pad) or a cable-tie slot before it reaches its pads, so pulling the
  harness never loads a solder joint. Same at the socket end of `TUBE`.
* **Pads sized for the wire:** plated through-holes sized for the chosen gauge; power pads
  (`PWR_IN`, `NIX_12V`) larger than signal pads.
* **Grouping:** each landing is one contiguous group, in harness order, matching the module's pin
  order where the far end is a module plug.
* **`TUBE` spacing:** the anode pad sits apart from the other twelve by at least the 3.0 mm `HV`
  rule, with its own silkscreen HV mark. Anode wire is 600 V-insulated (e.g. UL1015); the other
  tube wires carry ≤ 100 V but use the same wire for simplicity. The anode resistor string stays
  on the board, so the harness only carries current-limited HV (≤ 0.7 mA into a short).
* **Cathodes tied at the socket** (user decision, 2026-10-06, as in the AD01 reference): K0 and
  K2-K9 are joined at the socket and return on one RTN wire, so the tube harness is 5 wires. This
  drops plan §5's optional per-cathode links: they cost nine parts, eight harness wires and board
  area, and Rev A senses only K1. Sensing more cathodes later means re-wiring at the socket.
* **Verification:** a wrong pad replaces a wrong socket as the risk, so every harness gets an
  unpowered continuity check against this table before first power ([bringup.md](bringup.md),
  step 0).
* With this board unpowered, the I2C bus idles low through the pull-ups to an unpowered rail.
  Firmware on both sides treats a missing peer as absent without hanging (plan Phase 3 exit
  criterion).

### RP2040-Zero pin assignment

Only the castellated edge pads are used: **GP0-GP15 and GP26-GP29** (20 GPIOs; Waveshare
schematic, header P1). GP17-GP25 exist only as pads under the module, which a headerless module
soldered by its edges cannot reliably reach. GP16 drives the module's WS2812 LED, which firmware
keeps dim or off (D5).

| Pin | Signal | Dir | Function | Notes |
|---|---|---|---|---|
| GP0 | `UART_TX` | out | UART0 TX | Test pad: debug console that keeps working while USB is busy flashing or enumerating |
| GP1 | `UART_RX` | in | UART0 RX | Test pad |
| GP2 | `SDA` | bidir | I2C1 SDA (target) | To `DISP` and `NIX_LV`; 4.7 kΩ pull-up to this board's 3V3 |
| GP3 | `SCL` | bidir | I2C1 SCL (target) | Same |
| GP4 | `GUIDE1` | out | PIO | G1 driver base (D8) |
| GP5 | `GUIDE2` | out | PIO | G2 driver base (D8); adjacent to GP4 so one PIO program drives both |
| GP6 | `HV_EN` | out | GPIO | LM5156 EN/UVLO through its series resistor; external pull-down (D7) |
| GP7 | `PGOOD` | in | GPIO | LM5156 PGOOD, open drain, 10 kΩ pull-up to 3V3 |
| GP8 | `OVP_TRIP` | in | GPIO | Independent OVP comparator output, so firmware can report why HV dropped (D2) |
| GP12 | `NIX_SPARE` | — | GPIO | To the `NIX_LV` spare wire through a 0 Ω link (e.g. global blank) |
| GP9-GP11, GP13-GP15 | — | — | spare | Broken out to test pads. (GP9-GP11 were the encoder fallback; the encoder moved to the Nixie board) |
| GP16 | `LED` | out | WS2812 | On the module |
| GP26 | `NDX` | in | ADC0 / Schmitt input | Index (D9); digital read normally, analog level for diagnostics |
| GP27 | `VIN_SENSE` | in | ADC1 | Protected 12 V: 100k / 12k → 1.29 V at 12 V, 2.57 V at the 24 V TVS clamp |
| GP28 | `HV_SENSE` | in | ADC2 | HV: HHV-25 2.7M / (7.87k + 6.2k) → 2.34 V at 451.0 V, 2.82 V at the 543.7 V OVP trip; the divider is shared with the OVP comparator (D2) |
| GP29 | `RTN_SENSE` | in | ADC3 | RTN: HHV-25 200k / 10k → 2.38 V at 50 V, 2.86 V at 60 V |

Facts this relies on, from the RP2040 datasheet:

* **Reset state** (Table 341, PADS_BANK0): every GPIO resets as an input with the pull-down
  enabled (PDE = 1, PUE = 0, IE = 1, Schmitt on). The board does not rely on this: `HV_EN` and the
  guide bases have external resistors that hold the safe state while the
  module is unpowered.
* **Input thresholds at IOVDD = 3.3 V** (Table 625): V_IH 2.0 V min, V_IL 0.8 V max, 0.2 V
  hysteresis with Schmitt enabled. The index output's worst case, 2.67 V (D9), clears V_IH by
  0.67 V.
* **ADC reference:** the Zero feeds ADC_VREF from its 3.3 V LDO through 200 Ω (Waveshare
  schematic), so readings are ratiometric to that rail, good to a few percent. That is enough
  for diagnostics; nothing here regulates from ADC readings.

Rules for the analog inputs:

* Every ADC input whose source can exceed 3.3 V in a fault (`NDX`, `HV_SENSE`, `RTN_SENSE`,
  `VIN_SENSE`) gets a Schottky clamp to 3V3. For example, an open `RTN_SENSE` bottom resistor
  would otherwise present 7.95 V with RTN failed to V_b.
* Each ADC input gets a local capacitor (~100 nF; 1 nF on `NDX`, which needs speed, D9; 10 nF on
  `HV_SENSE`, whose divider also feeds the OVP tap) so the ADC's sampling charge comes from the
  capacitor, not from the high-impedance divider.
* Firmware disables the digital input buffer on ADC pins that are read only as analog
  (`VIN_SENSE`, `HV_SENSE`, `RTN_SENSE`).
* The HV monitor / OVP divider is always connected and adds 167 µA at 453 V to the HV load (D3).
  With the feedback divider it is the HV discharge path (D12).

### A101 pinout

| Pin | Electrode | Role here |
|---|---|---|
| 1 | K0 | Main cathode → RTN |
| 2 | K9 | Main cathode → RTN |
| 3 | K8 | Main cathode → RTN |
| 4 | K7 | Main cathode → RTN |
| 5 | G1 | Guide 1 |
| 6 | K6 | Main cathode → RTN |
| 7 | K5 | Main cathode → RTN |
| 8 | Anode | Via anode resistor to HV |
| 9 | K4 | Main cathode → RTN |
| 10 | G2 | Guide 2 |
| 11 | K3 | Main cathode → RTN |
| 12 | K2 | Main cathode → RTN |
| 13 | K1 | **Index** (sensed) |

Applies to the user's stock A-101 socket (D10). Sources: tube-tester.com pin list, and the AD01 "Dekatron Hook-up" table (A101: anode 8, index 13,
RTN 1-4, 6, 7, 9, 11, 12, G1 5, G2 10). They agree. The AD01 page text once calls the index
"pin 12", contradicting both. The nine non-index cathodes are tied together at the socket (D14) and return on
one RTN wire.

### Tube orientation

Observed by the user on board 1, 2026-11-13, with the glow parked by the controller firmware:

* **The index cathode K1 (pin 13), firmware position 0, is at 1 o'clock.**
* **Forward steps move the glow clockwise:** positions 1, 2, … (`MOVE_RELATIVE` +n, positive
  `ROTATE`, `fwd` in `MOVE_TO`).
* Viewing direction and 12 o'clock reference: _open_.

### 12 V input protection (D4)

The input arrives by wire from the chassis barrel jack and carries everything: this board, and
12 V onward to the purchased Nixie HV module. In order from the input connector:

| Element | Proposal | Reason |
|---|---|---|
| Power switch | Panel switch in series with the +12 V wire between jack and board, rated ≥ 3 A DC | Plan §4. Placement decided with the enclosure |
| Fuse | 2 A slow-blow on the board input | Input is ≈ 0.75 A estimated (below); slow-blow survives bulk-capacitor inrush |
| Reverse polarity | P-channel MOSFET, gate to ground through a resistor with a gate-source zener | Adapters of either polarity exist. A Schottky would waste ~0.3 W at 0.75 A |
| TVS | SMBJ15A-class (15 V standoff) after the MOSFET | Clamps hot-plug ringing. Every 12 V consumer must be rated above the clamp voltage (~24 V): LM5156 BIAS (65 V abs max) and the 5 V buck (choose ≥ 28 V input) |
| Bulk capacitance | Electrolytic, ~100 µF, plus local ceramics | Damps the LC ringing that ceramic-only input capacitance causes when a live adapter is plugged in |
| Nixie module branch | Separate resettable fuse (~0.75 A hold) on the 12 V output to the Nixie module | A fault in the purchased module must not blow the main fuse or reach this board's input |
| Input monitoring | Divider from protected 12 V to an RP2040 ADC (`VIN_SENSE`) | Firmware withholds `HV_EN` while 12 V is low or absent (D7) |

### Power budget

Estimates for sizing; each has its basis, and measurement replaces it in 1D.

| Load | Rail | Peak estimate | Basis |
|---|---|---|---|
| ESP32 display board | 5 V | 350 mA | ~115 mA measured with backlight at 100 % (mischianti.org CYD page); ESP32 Wi-Fi transmit adds up to ~240 mA if Wi-Fi is enabled. **Measure on the actual board** |
| RP2040-Zero, dekatron board | 5 V | 50 mA | RP2040 plus its on-board WS2812 LED, which firmware keeps dim or off |
| RP2040-Zero, Nixie board | 5 V | 50 mA | Same |
| Nixie board logic, dekatron logic | 5 V | 30 mA | Allowance |
| **5 V total** | | **≈ 480 mA** | Buck rated **2 A** (> 4× margin, covers Wi-Fi bursts and estimate error). Was 630 mA with six K155ID1s (150 mA), dropped 2026-11-06 |
| 5 V buck input | 12 V | 0.24 A | 480 mA × 5 V / 85 % |
| Nixie board HV5622 × 3, CD40109B | 12 V | < 1 mA | 100 µA quiescent each (datasheet); up to 15 mA each only while clocking at 8 MHz |
| HV converter | 12 V | 0.08 A | D3 at 75 % efficiency |
| Purchased Nixie HV module | 12 V | 0.39 A | 18.6 mA (6 digits, 12 points) × 175 V / 70 % measured efficiency (calculated); 0.329 A measured at 175 V, 15.9 mA |
| **12 V total** | | **≈ 0.71 A** | Adapter: **12 V, 2 A regulated**, 2.1 mm centre-positive (still protected against reversal) |

5 V buck (nominal setpoint **4.9 V**, see D6): a 12 V → 5 V synchronous buck IC rated 2 A with ≥ 28 V input rating, chosen in 1B
(e.g. TPS54202-class in SOT-23-6, which is easy to hand-solder). Its output feeds this board's
logic and the two external 5 V feeds below.

### USB power paths (D6)

Both 5 V modules have their own USB connector, and both are plugged into a computer at some
point (ESP32 host interface; RP2040 flashing and debug). What their schematics show:

**ESP32-2432S028R** (original V0.1 schematic, `docs/datasheets/cyd/ESP32-2432S028-MCU.jpg`):

* USB VBUS → **1N5819W Schottky** (D1) → module 5V net. The host is protected from back-feed.
* P1 `VIN` → **AO3401 P-MOSFET** (Q1, gate grounded) → module 5V net. This is reverse-polarity
  protection, not reverse blocking: once its body diode conducts, the MOSFET turns on and passes
  current **both ways**.
* Consequence: with USB plugged in and this board unpowered, the module drives ~4.6 V *out* of
  its P1 `VIN` pin into our 5 V rail, trying to power our logic from the computer's USB port.

**RP2040-Zero** (Waveshare `RP2040_Zero.pdf`, `docs/datasheets/rp2040_zero_sch.pdf`):

* USB-C VBUS connects **directly** to `VSYS` (header pin 23, the "5V" pin), which feeds the
  RT9013-33 LDO. **No diode.** (Some summaries online claim diode separation; the schematic shows
  none.)
* Consequence: feeding the Zero's 5V pin from our rail while its USB is plugged in ties our 5 V
  supply to the computer's VBUS.

**Decision (user, 2026-10-06):** every 5 V feed to a module with its own USB goes through a
**reverse-blocking ideal diode**, one reused design block: TI **LM66100** (1.5-5.5 V, 1.5 A,
79 mΩ; datasheet SLVSEZ8A checked 2026-10-07). **CE (pin 3) is tied to VOUT**, the datasheet's
"always-on reverse current blocking" connection (§8.3.2, Figure 13): the switch turns off when
VOUT rises 0-80 mV above VIN and back on when VOUT falls 80-250 mV below it. (The first layout had
CE grounded, which is the datasheet's always-on mode *without* reverse blocking, §8.3.1: found in
the datasheet check before ordering and fixed.) ST (pin 5, open drain, unused) goes to GND as the
pin table asks; ERC reports that as an open-collector-to-power pin conflict (three expected
entries, see `docs/development.md`). How it behaves per feed:

| Feed | Normal (12 V on) | Module USB plugged, 12 V on | Module USB plugged, 12 V off |
|---|---|---|---|
| `5V_DISP` → CYD P1 `VIN` | Board powers CYD | The higher source supplies the CYD 5V net; CYD's D1 protects the host, our ideal diode protects our rail | CYD runs from USB; ideal diode blocks back-feed into our board |
| `5V_MCU` → RP2040-Zero `VSYS` | Board powers Zero | The higher source wins: if VBUS is higher, our diode blocks. If ours is higher, current flows toward the host's VBUS (see residual case below) | Zero runs from USB (standalone debug); our side stays dark |

**Residual case (accepted, mitigated):** the Zero's VBUS and VSYS are one net, so no diode on our
side can stop *our* rail from feeding a host whose VBUS is lower than ours while both are
connected. Mitigation: set the 5 V rail to **4.9 V nominal**, inside the K155ID1 supply range
(4.75-5.25 V; the K155ID1s were dropped 2026-11-06, the setpoint stays) and below a typical host VBUS (5.0-5.1 V), so the host normally wins and our ideal
diode blocks. Verify in 1D by measuring current in the `5V_MCU` feed with the Zero's USB attached.

**No isolator required.** The instrument must be safe and correct with a plain USB cable to the
host. The 12 V adapter is isolated, so connecting a host adds one ground reference and no ground
loop. A USB isolator is a test-bench accessory only (user, 2026-10-06).

Alternatives considered (standard practice for VBUS back-feed): Schottky diode-OR (Raspberry Pi
Pico style; its drop would give the host priority on the Zero feed), power-multiplexer ICs
(TPS2116/TPS2121 class), VBUS-blocking cables, and USB isolators. Ideal diodes everywhere were
chosen for one uniform design block.

A Schottky diode instead of an ideal diode would drop ~0.3-0.4 V. That leaves the CYD's
AMS1117-3.3 (≈ 1.1 V dropout) with little margin, so an ideal diode is preferred for both feeds.

**Cross-domain hazard to design out:** with the Zero powered from USB and 12 V off, RP2040 outputs
can drive into unpowered circuits. LM5156 EN/UVLO has an abs max of V_BIAS + 0.3 V, i.e. 0.3 V
when unpowered. The series resistor on `HV_EN` must limit that current, and firmware must never
assert `HV_EN` without `VIN_SENSE` reading a valid 12 V. Check the same for I2C pull-ups and guide
driver bases in 1B.

Verify on the user's actual module that it matches the V0.1 schematic: with only USB connected,
P1 `VIN` reading ~4.6 V confirms the back-feed path.

## Component conventions

* **Passives are 1206 SMD by default** (user, 2026-10-06): easier hand soldering and more voltage
  margin. Deviate only with a recorded reason (e.g. a part available only in another package).
* **High-voltage legs use one leaded resistor each** (user, 2026-10-07; replaced the earlier rule
  of 1206 series strings at ≤ 150 V per part, which took 25 more parts and more board area). A
  plain 1/4 W carbon-film part is not enough on its own: those are rated about 250 V working
  (e.g. Yageo CFR-25). The parts used:
  * **Yageo HHV-25**: 0207-size body (6.3 × 2.4 mm), 100 kΩ-68 MΩ, 1 % in E24/E96, 0.25 W at
    70 °C, **1600 V DC** working (3000 V overload), ±200 ppm/K (datasheet HHV V.3, 2024-04-03).
    Footprint `R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal`.
  * **Yageo HHV-50**: 9.0 × 3.3 mm body, 0.5 W, **3500 V DC**; footprint
    `R_Axial_DIN0411_L9.9mm_D3.6mm_P15.24mm_Horizontal`. Used where a fault can dissipate more
    than 0.25 W.
  * **Vishay MRS25**: 0207 metal film, 0.6 W, 350 V, 1 %, ±50 ppm/K, for a leg below 100 kΩ (the
    HHV range starts at 100 kΩ) that needs power rather than voltage.
  * The HHV parts replaced the **Vishay HVR25 / HVR37** (2026-10-07: out of stock at Mouser; the
    user orders from one distributor). Same ratings, bodies no larger, same footprints.
* **Voltage rating needed** (1.5× rule, D13), per part: the two HV divider tops see up to 546 V
  (the OVP trip as simulated), so **≥ 820 V**; the anode resistors 275 V each if the anode shorts,
  **≥ 415 V** and 0.5 W; the V_b-side parts (bleeder, V_b OVP top, RTN_SENSE top, index top)
  ≤ 202 V, **≥ 303 V**. So 1600 V is more than needed everywhere; only the divider tops need a
  genuine high-voltage part. A 350 V part (e.g. MRS25) would do for the V_b side if a value is
  out of stock, but not for the divider tops or the anode string.
* **Stocked E12 values only** for the HHV parts (2026-10-07): Mouser stocks HHV-25 2.2M and 2.7M but
  not 2.0M or 2.4M, and 4.7M has a 10-week lead time, so the divider tops are 2.7M. Precision trims go in the 1206 bottom resistors, where E96
  values are routine.
* Ordering codes follow the HHV datasheet: `HHV-25` / `HHV-50` + tolerance (`F` = 1 %) +
  packing (`T` = box) + `-52-` (52.4 mm tape) + value (`4M75`, `332K`). Check Mouser stock per
  value before ordering; it was not verified here (Mouser blocks automated lookups).

| Resistor | Voltage / power | Part |
|---|---|---|
| Feedback divider top (D2) | Up to 550 V; 0.11 W at 550 V | HHV-25 2.7M `HHV-25FR-52-2M7`; bottom 2 × 3.0k (0805) sets 451.0 V (2 × 2.7k for 500 V: 501.0 V) |
| Monitor / OVP divider top (D2) | Up to 550 V; 0.11 W | HHV-25 2.7M `HHV-25FR-52-2M7`; 7.87k + 6.2k below (trip 543.7 V) |
| HV dummy load (D11, off-board, bring-up only) | 455 V; 0.21 W | HHV-50 1M `HHV-50FT-52-1M` |
| Anode resistor (D1) | 250-300 V while conducting; 550 V if the anode shorts (0.46 W) | 2 × HHV-50 330k `HHV-50FR-52-330K` (500 V: replace one with 470k `HHV-50FR-52-470K`) |
| V_b bleeder | ≤ 202 V | HHV-25 2.2M `HHV-25FT-52-2M2` (was 2.4M: not stocked) |
| V_b OVP divider top | ≤ 202 V | HHV-25 2.2M `HHV-25FT-52-2M2`; 13.7k below, trip 200.7 V (was 2.0M / 12.4k: 2.0M not stocked) |
| G+ / RTN feed | V_b − 90 V: 0.18 W at V_b 175 V, 0.31 W at the 202 V V_b OVP trip | MRS25 40.2k `MRS25000C4022FCT00` (was 2 × 20k: 2.13 mA vs 2.10 mA at V_b 175 V) |
| RTN_SENSE top (D9 rules) | 51 V; 175 V if RTN fails to V_b | HHV-25 200k `HHV-25FR-52-200K` (E24, but stocked: already ordered) |
| Index R15 (D9) | 50 V; 167 V if the RTN regulator fails | HHV-25 220k `HHV-25FR-52-220K` |
| Guide pull-ups 470k (D8) | ≤ 90 V | 1206, single part |

## Display harness

The ESP32-2432S028R exposes three 4-pin connectors (signals in the order printed on the module):

| Module connector | Signals |
|---|---|
| UART / power | RXD, TXD, GND, 5V |
| 3V3 | 3.3V, IO35, *(nc)*, GND |
| SPI | IO23 (MOSI), IO19 (MISO), IO18 (SCK), IO27 (CS) |

Carried over from nanovolt-divider (its `docs/hardware.md`, "Display harness"):

| Signal | Module pin | Notes |
|---|---|---|
| +5V | UART / power: **5V** | Here supplied *to* the module by the dekatron board's buck (see D6) |
| GND | UART / power: **GND** | Power return |
| +3V3 | 3V3: **3.3V** | Module's own regulator output |
| GND | 3V3: **GND** | I2C return |
| SDA | SPI: **IO27** | `Wire.begin(/*SDA*/ 27, /*SCL*/ 18)` |
| SCL | SPI: **IO18** | Also the microSD SCK |

* **Land wires by signal name, never by pad number** (the divider's silk numbers did not match the
  module, and a reversed 5 V is one wrong pad away).
* IO35 cannot drive I2C (GPIO34-39 are input-only), and RXD/TXD carry the USB-serial host
  interface, which is why the bus lives on the SPI connector.
* **The module has no pull-ups on IO18/IO27.** The bus pull-up must be on a controller board;
  proposed: on the dekatron board, the one board always present in a standalone build.
* **IO18 is shared with microSD SCK.** Rev A omits microSD (plan §8), so no bus arbitration is
  needed as long as the card's CS (IO5) stays deasserted.

### Encoder

**Decision (user, 2026-10-06):** the rotary encoder mounts on the **Nixie controller board**, not
on the dekatron board. The Nixie board's RP2040 decodes it and reports a cumulative detent count
and button events over I2C ([i2c_protocol.md](i2c_protocol.md#nixie-controller)); the ESP32 owns
their meaning (plan §8). A cumulative count lets the ESP32 poll without losing detents.

**Mounting (user, 2026-10-26):** the encoder itself sits on the front panel, to the right of the
TFT (plan §2), as a panel-mount part (threaded bushing and nut) needing no board of its own. A
harness soldered to the Nixie board carries A, B, the push switch and GND to it; pull-ups and any
debounce filter sit on the Nixie board. **Part: Bourns PEC11R** with push switch (user,
2026-11-07; `docs/datasheets/pec11r.pdf`): 2-bit quadrature, contacts 10 mA at 5 V DC, bounce
≤ 2.0 ms at 15 RPM, 60 RPM max., M7 bushing with nut and washer. Ordering code (terminals,
detents, shaft length) _open_ until the panel and knob are drawn. Filter on the Nixie board, per
the data sheet's "Suggested Filter Circuit" (the data sheet's ratings are measured with it): 10k
pull-up at the encoder pin (R302-R304, to 3V3: RP2040 inputs), 10k series to the RP2040 input
(R311-R313), 0.01 µF at the input (C308-C310); the push switch gets the same filter (the data sheet
shows none for it). The data sheet says hand soldering "not recommended": the harness wires go on
quickly, with the encoder body kept cool.

The display module's IO19, IO23 and IO35 stay unused (free for later), and microSD stays omitted
(plan §8).

## Power sheet (Phase 1B)

Draft values for the `power` hierarchical sheet: 12 V input, 5 V, and the HV converter. The G+
and RTN regulators belong to the `tube` sheet. Simulation benches live in
`hardware/dekatron/simulation/` ([README](../hardware/dekatron/simulation/README.md)).

### HV boost stage

| Item | Value | Basis |
|---|---|---|
| Controller | LM5156H (D2) | |
| Switching frequency | **~150 kHz, R_T = 147 kΩ** (was 100 kHz / 220 kΩ) | Raised with the kit inductor's lower current limit (below) |
| Inductor | **100 µH ±10 % from the user's 6 × 8 mm radial kit: rated 0.71 A, DCR 0.35 Ω** (was SRR1260-101M) | User's kit (2026-10-06); see Kit inductor below |
| Sense resistor | **0.22 Ω → cycle limit 0.42-0.49 A** (100 mV ±7 %) | Inside the kit inductor's 0.71 A rating. Board 1 reworked to 0.18 Ω and ≈ 199 kHz (see Board 1 below) |
| DCM margin | t_on + t_off = L·I_pk·(1/V_IN + 1/(V_b − V_IN)) ≈ 5.3 µs < 6.7 µs at 0.49 A, 110 µH, 10.8 V in | Stays DCM at the current limit, +10 % inductance and −10 % input |
| CS filter | 100 Ω + 470 pF (47 ns) | **Required:** see pump surge below |
| MOSFET | **Infineon IPD70R1K4P7S (CoolMOS P7, `IPD70R1K4P7SAUMA1`): 700 V**, 1.4 Ω max (1.15 typ.) at V_GS = 10 V, V_th 2.5-3.5 V, Q_g 4.7 nC typ., V_GS ±16 V static, 8.2 A pulsed, DPAK (G 1, D tab, S 3); datasheet Rev. 2.2 | 3.6× margin at the worst case (below). Replaced the IPD50R1K4CE (500 V, 1.4 Ω, 8.2 nC; End of Life at Mouser, user 2026-10-08), which had replaced the AOS AOD5N40 (400 V, 1.6 Ω, not stocked by Mouser). Same R_DS(on) and threshold, so the simulations (generic model) stand. Chosen over logic-level parts (user, 2026-10-06) |
| Gate drive | **10 V**: LM5156 in BIAS = VCC mode (datasheet: 2.97-16 V), fed by an **LP2951** (30 V max input, 100 mA, 380 mV dropout, adjustable, SOIC-8) from the protected 12 V | Internal VCC (6.85 V) is too low for a 4.5 V-threshold MOSFET. Load ≈ 1 mA (Q_g × f + bias). The LP2951 input rating covers the ≈ 24 V TVS clamp |
| Boost diode | ES1J: 600 V, 1 A, t_rr 35 ns, SMA | |
| Soft-start | C_SS = 47 nF (10 µA → 4.7 ms ramp) | LM5156H (no hiccup); start-up is energy-limited anyway |
| Compensation | 10 kΩ + 10 nF, 100 pF to ground | Smoke-test values; load-step check pending |
| Feedback | **From HV:** HHV-25 2.7M / (3.0k + 3.0k, R130 + R144, 0805) → HV = 451.0 V (1.00 V ref); 500 V option: 2.7k + 2.7k → 501.0 V. Two common E24 values in series because no single one lands near 450 V (5.6k: 483 V, 6.2k: 436 V; user, 2026-10-08) | Moved from V_b in simulation (see results); one HHV-25 since the 0207 rework (the simulations use 4.4M / 9.8k, the same 450 V setpoint) |
| V_b bleeder | HHV-25 2.2M (68 µA at 150 V) | V_b's own discharge path when link L3 separates the boost from the tripler (D11) |

**Kit inductor (2026-10-06).** The user's kit 100 µH part is rated 0.71 A (DCR 0.35 Ω), below the
original 0.71-0.82 A current limit. The limit drops to 0.42-0.49 A (0.22 Ω) and the frequency
rises to ~150 kHz: at the low end of the limit and −10 % inductance, DCM delivers
½ × 90 µH × 0.423² × 150 kHz ≈ 1.2 W against ≈ 0.92 W needed. Simulated (`hv_warm.cir`, 90 µH,
0.35 Ω): HV 450.9 V, 4.1 V p-p ripple, tube 381 µA, inductor peak 0.464 A, switch node 158 V,
CS ≤ 0.10 V, PGOOD high. Cold start (`hv_startup.cir`, same values): tube strikes at 18.5 ms
(9.5 ms with the old 0.82 A limit); at 38-40 ms HV 449.9 V, 0.12 V p-p, tube 379 µA, PGOOD high,
switch node 159 V.

**Board 1: HV short with the tube lit, and the rework (2026-10-25/26).** As built, board 1
regulated at 452 V with the tube out but sagged to ≈ 415 V with it lit, COMP at its clamp and
≈ 0.67 W in. The gate on-time was smeared and no cycle reached the current limit: they ended at
≈ 0.29 A, where the CS ramp plus pickup at U106 pin 7 (+400 mV spikes at turn-on, −300 mV dips
after turn-off, measured at the pin) reached the 100 mV threshold. So the ≈ 1.2 W capacity above
is not available on this layout. Three reworks with kit parts, measured one at a time (board ADC,
tube lit): 470 pF across U106 pins 7 and 5/6 → 430.6 V, COMP still clamped; 470k across R111
(R_T 112k, 199 kHz measured) → ≈ 428.5 V warm, only +8 % input power; 1 Ω across R117 (0.18 Ω,
limit 0.52-0.59 A, inside L102's 0.71 A) → **452.7 V, PGOOD high, COMP 1.94 V, 0.82 W in**.
Details in the [assembly log](../characterization/dekatron/2026-10-24_assembly_log.md). Whether
board 2 takes the same values or a layout fix (CS filter at the pin, Kelvin sense, R117 ground
close to U106, L102 away from R118/C119) is _open_. Lessons for anyone building the board again:
[rev2.md](../hardware/dekatron/rev2.md).

**Power-up inrush through the inductor.** The run's largest inductor current, 0.775 A, occurs at
10 µs, *before* the converter is enabled: when 12 V appears, current flows through the inductor and
boost diode to charge the empty output capacitors (an LC charge every boost has). It exceeds the
kit part's 0.71 A rating once, for microseconds, which does not damage a drum inductor; the ES1J
surge rating is 30 A. The bench steps 12 V instantly; on the board VIN_PROT rises over tens of µs,
which lowers the peak. Switching current stays at the 0.42-0.49 A limit. Measure the power-up
inductor current in bring-up step 2. Alternative offered by the user: two kit 47 µH parts in series (94 µH,
rated 0.80 A); kept as a fallback since one part meets the requirement.

**With the tube-sheet bias load** (G+/RTN feed, 1.7 mA from V_b, added after the 2 × 20k change):
`hv_warm.cir` gives HV 451.5 V, 5.8 V p-p ripple, tube 382 µA, inductor ≤ 0.464 A, PGOOD high.
**500 V setting, simulated (`hv_500.cir`, 2026-10-08, E24 values):** on the current design (no
dedicated bleeder, 2.7M / 2 × 2.7k feedback, 330k + 470k anode, 40.2k G+/RTN feed) the earlier
≈ 0.89 W estimate no longer applies. Setpoint 501.0 V; at 10.8 V in, the current limit 7 % low
(0.43 A peak) and 90 µH, HV settles at 500.9 V by 12 ms with the tube at 377 µA; the inductor
peaks at 0.39 A at 7.5-8 ms while HV is still settling and 0.33 A at 12 ms (out of current limit,
1.1-1.3× headroom). Nominal: 500.9 V, 0.33 A, 0.71 W from the input. Peaks: HV 504.6 V (39 V below
the 543.7 V OVP trip), V_b 172.8 V (V_b OVP 200.7 V), switch node 173.6 V, capacitors ≤ 172 V,
diode reverse ≤ 167 V, CS ≤ 0.10 V. (Before the E24 change, 2.7M / 5.49k for 492.8 V: inductor
0.33-0.34 A, peak HV 496.4 V.) The tube going
out gave 0.5 V of overshoot (first run, 499 V setting). The kit 100 µH part
is enough; the 2 × 47 µH fallback is not needed for 500 V.

**MOSFET margin: resolved with a 400 V part.** With HV feedback the stack's per-stage shortfall
pushes V_b up: the simulated switch-node peak is 161-163 V at the 450 V setting, and scaling to the
500 V setting during an OVP trip (550 V) gives about 195 V. A 250 V logic-level part would have
had 1.28×, below the 1.5× rule (D13). Logic-level options at ≥ 300 V are small-signal parts: the
Nexperia BSP130 (300 V) is rated 350 mA continuous, 10 Ω max at V_GS 2.4 V, and 83 K/W, which
cannot carry the 0.82 A current limit through a long current-limited start or a shorted output.
Instead the gate drive rises to 10 V, and the AOD5N40 (400 V) gave 400/195 = 2.05×; its
Mouser-stocked replacement, the IPD50R1K4CE (500 V), gave 2.56×, and its successor on the board,
the **IPD70R1K4P7S (700 V), gives 700/195 = 3.6×** with lower R_DS(on) than the AOD5N40 (1.4 vs
1.6 Ω) and a lower threshold (2.5-3.5 V), so the simulations below (generic 4.0 V-threshold model)
remain conservative.
Simulated (`hv_warm.cir`, 4.0 V threshold model, 10 V drive): HV 449.1 V, tube 378 µA, switch
node 161 V, CS ≤ 0.10 V, the same as the logic-level design.

### Tripler

Series-stack Cockcroft-Walton driven from the switch node: pump capacitors CP1-CP2 in series from
the switch node, DC capacitors C1-C3 stacked from ground, diodes D1-D5 (ES1J). **Every capacitor
and diode sees at most V_b** (≈ 195 V at the 550 V OVP trip with HV feedback), so HV ≈ 3 × V_b
with no part across the full HV.

| Item | Value | Basis |
|---|---|---|
| Capacitors | 0.47 µF, 400 V, PET film, THT: WIMA MKS4G034704F00MSSD (18 × 8 mm body, 15 mm tall, 15 mm pitch; user choice, Mouser stock) | 400 V = 2.05 × 195 V. Film instead of MLCC: no DC-bias capacitance loss, no piezo noise from a pulse-skipping supply. Deviation from the 1206 default, recorded here |
| Diodes | ES1J (600 V) | 3.1× V_b at OVP |
| Pump surge resistor | **47 Ω** between the switch node and CP1 | **Required:** see below |
| Ripple | < 1 V at 0.58 mA (I/(f·C) ≈ 12 mV per stage) | Checked in simulation |

**Pump surge (found in simulation).** At every turn-on the switch node falls and the pump
capacitors recharge from V_b *through the MOSFET and the sense resistor*. Without limiting, the
switch carried a 14 A spike and the CS pin saw 0.99 V even through the RC filter, above its 0.3 V
absolute maximum and ten times the current-limit threshold, so every cycle ended early. A 47 Ω
surge resistor brings the spike to ~1.9 A and the CS pin to ≤ 0.1 V. It costs little: average
pump current is ~1.2 mA. 100 Ω also works but charges the stack about half as fast.

### Simulation results

| Bench | Case | Result |
|---|---|---|
| `hv_discharge.cir` | Stop from 450 V, passive paths only (current design, 2026-10-08) | **HV < 50 V in 1.10 s** with both HV dividers; 2.23 s with the feedback divider open, 2.03 s with the monitor divider open; V_b in 0.22-0.30 s (D12 target 10 s; see [Discharge](#discharge-d12)). Settles near 11 V while 12 V is present (input reaches the stack through the inductor and boost diode). *Superseded:* every tripler node < 50 V in 1.47 s (2026-10-06, with the 4.8 MΩ bleeder and the 1.51 MΩ V_b divider since removed) |
| `hv_warm.cir` | Steady state, HV feedback, tube lit (stack precharged to 435 V) | **HV 449.2 V, 2.8 V p-p ripple, tube 378 µA** (D1 predicts 379 µA), V_b 156.8 V, PGOOD high |
| `hv_warm.cir`, tube held dark | Steady state with no tube current | **HV 453.3 V, 1.7 V p-p**, V_b 157.9 V, PGOOD high. Load regulation dark → lit 0.9 % |
| `hv_warm.cir`, V_b feedback (superseded) | Same, regulating V_b = 150 V | HV only 442 V with the tube dark: the reason feedback moved to HV |
| `hv_warm.cir` stresses | Peaks over the run | Switch node 161 V; capacitors ≤ 159 V (400 V parts); diode reverse ≤ 149 V (600 V); CS pin ≤ 0.10 V (0.3 V abs max); switch current spike 1.86 A with the 47 Ω pump resistor |
| `hv_500.cir` | 500 V setting, warm start, 12 ms: 12 V nominal; 10.8 V with the current limit −7 %; tube out at 8 ms | **HV 500.9 V (setpoint 501.0 V), tube 377 µA, inductor ≤ 0.39 A** (limit 0.43-0.46 A); peaks HV 504.6 V, V_b 173 V, switch node 174 V; 0.5 V overshoot on tube-out (first run) |
| `fault_fbopen_dark.cir` | Feedback divider open, tube dark, from 540 V | **OVP trips at 545.1 V** (543.7 V + tap lag), then bursts at 542.7-544.5 V (no latch); V_b ≤ 185.6 V, switch node ≤ 186.5 V |
| `hv_startup.cir` | Cold start from 0 V, 40 ms, HV feedback, 400 V MOSFET with 10 V drive | **Completes:** tube strikes at 9.5 ms; at 38-40 ms HV 449.9 V, 0.11 V p-p ripple, tube 379 µA, PGOOD high; switch node 163 V, CS ≤ 0.10 V, switch spike 1.84 A, inductor 0.76 A at the current limit during start-up. (The earlier logic-level configuration gave the same figures within 1 %.) |

Model limitations: generic MOSFET and diode models (AOD5N40- and ES1J-like; the board now uses the IPD70R1K4P7S, see HV boost stage), film capacitors as
C + 0.1 Ω ESR (ESL omitted: nH parasitics ring faster than the 5 ns step resolves), and a
behavioural tube whose 380 V strike voltage is an assumption, not tube data (the user's A101
struck at 289 V supply on the bench, ≈ 256 V across the tube, so the assumption is conservative). Efficiency is not
measured yet: the 1 ms averaging window falls inside the converter's burst pauses.

### 5 V buck

**TPS54302 (TPS54302DDCR), from TI's reference design** (datasheet SLVSDG6C, Figure 7-1: 8-28 V in,
5 V / 3 A out, 400 kHz). It replaced the TPS54202 (backordered at Mouser, user 2026-10-08): same
pins (GND 1, SW 2, VIN 3, FB 4, EN 5, BOOT 6), same 0.581-0.611 V reference and 28 V input (30 V
abs. max), and TI's 5 V reference design for it uses this board's values (100k / 13.3k vs 13.7k
here, 511k / 105k EN, 75 pF, 49.9 Ω, 2 × 22 µF). Differences: 400 kHz (290-510 kHz) instead of
500 kHz, and a 4-6 A high-side current limit instead of 2.5-3.9 A. TI's transient model for the
TPS54202 is encrypted despite being listed as "Unencrypted", so ngspice cannot run it; the design
follows the datasheet procedure instead and is verified at bring-up. The part is internally
compensated, which makes that low-risk.

| Item | Value | Basis |
|---|---|---|
| Inductor | **15 µH from the user's radial kit, rated 1.31 A, 4 mm pitch** (was SRR1260-150M) | TPS54302 reference design: 10 µH (L_min 9.78 µH at K_IND 0.35). Ripple at 12.6 V in: 0.50 A p-p at 400 kHz (0.69 A at the 290 kHz minimum), so the peak is ≈ 0.88-0.98 A at the 0.63 A load estimate (TPS54202 at 500 kHz: 0.40 A, 0.83 A). The 5 V rail is limited to ≈ 1.3 A by the inductor; an overload or short drives it past its rating up to the TPS54302's 4-6 A current limit |
| Output capacitors | 2 × 22 µF 25 V X7R (1210) | Reference design; Eq. 11-13 |
| Input capacitors | 10 µF 35 V X7R + 0.1 µF | Reference design; 35 V > TVS clamp |
| Bootstrap | 0.1 µF ceramic | Datasheet 7.2.3.2 |
| Feedback | 100k / 13.7k → **4.95 V** (V_ref 0.596 V); 49.9 Ω loop-injection resistor; 75 pF feed-forward | D6 target 4.9 V; 13.7k is the nearest E96. V_ref tolerance (0.581-0.611 V) gives 4.82-5.07 V, inside the K155ID1 4.75-5.25 V range |
| EN / UVLO | 511k / 105k | Reference design values |

### Input protection results

`input_protect.cir`: hot-plug of a live 12 V adapter through its lead, with the loads as
constant-power sinks (5 V buck input 3.7 W, HV ≈ 1 W, Nixie HV module 4.5 W behind its PTC; the
measured module now gives 4.65 W at the full 18.6 mA, not re-simulated). The bench assumes 47 µF
at the module; the measured module has 470 µF, but it sits behind the Nixie board's Q101, which is
off at plug-in, so it does not load the hot-plug (module switch-on: `hardware/nixie/simulation`).

| Case | Rail peak | Inrush peak | Fuse I²t | Notes |
|---|---|---|---|---|
| Lead 1 µH / 0.1 Ω, with bulk capacitor | 11.9 V | 42.2 A | 0.050 A²s | |
| Lead 2 µH / 0.02 Ω (worst), with bulk | **12.0 V** | **47.9 A** | **0.070 A²s** | TVS never conducts (breakdown 16.7 V) |
| Same, without the bulk electrolytic | 13.7 V | 41 A | 0.034 A²s | Shows why the lossy electrolytic is there |

Bulk capacitor: Panasonic EEE-FK1V101XP (100 µF 35 V, 6.3 × 7.7 mm, 340 mΩ at 100 kHz, 280 mA
ripple at 100 kHz / 105 °C; distributor listings, user choice 2026-10-08). It replaced the
EEE-FK1V101P (8 × 10.2 mm, 160 mΩ, 600 mA), which gave 12.5 V / 52.5 A / 0.088 A²s on the worst
lead: the higher ESR damps the plug-in ringing better. Its ripple rating is not simulated; the
ceramics beside the converters carry the switching ripple (HV boost inductor peak 0.34 A).
| Adapter reversed | 0 V | 12 mA blip | — | Blocked |

* **Fuse:** 0.070 A²s is 14 % of the 0468002's 0.506 A²s nominal melting I²t: survives repeated
  plug-ins.
* **Reverse-polarity MOSFET changed:** the SOT-23 DMP3098L is rated only 11-14 A pulsed, far below
  the 52.5 A inrush. The AOD4185 (DPAK, −40 V, 15 mΩ, 115 A pulsed, V_GS ±20 V) had 2.2× margin;
  Mouser does not stock it, so the board uses the **Infineon IPD50P04P4L-11** (DPAK, G 1 / D tab /
  S 3, −40 V, 10.6 mΩ max at −10 V, **200 A pulsed: 3.8×**, V_GS **+5 / −16 V**; datasheet Rev. 1.1,
  intended for reverse-battery protection). Gate: 10k to ground and a 10 V zener (BZT52C10)
  gate-source. Re-simulated with its resistance (8.2 mΩ typ.), worst lead: inrush 52.5 A, rail
  12.6 V, fuse I²t 0.089 A²s, V_GS −9.97 to +0.14 V (inside +5 / −16 V); reversed adapter blocked,
  V_GS −1.3 to 0 V. With the EEE-FK1V101XP bulk capacitor: 47.9 A, 12.1 V, 0.070 A²s, V_GS min
  −9.96 V.
* Model limitations: generic MOSFET, TVS and zener models; adapter lead values are assumptions;
  the adapter's own output impedance (which would lower the inrush) is ignored.

### Power sheet parts

The schematic generator writes the board BOM with references, functions, MPNs and ratings:
[`hardware/dekatron/bom.csv`](../hardware/dekatron/bom.csv) (power, tube and mcu sheets; the
bring-up HV dummy load is off-board and not in it).

**BOM frozen 2026-10-08** (user, at ordering): every purchased part carries the exact manufacturer
part number from the Mouser order, `hardware/dekatron/Cart_Oct08_0432PM.xls` (55 lines; table
`ORDERED_PARTS` in `tools/gen_schematics.py`, which overrides the design-time MPNs). Not in the
order: the user's kit parts (generic 1206 resistors and the 0 Ω links, by value, no MPN), the
radial kit inductors, the RP2040-Zero module, the JP101 header, wire links and test pads.
Not on the board: the HV dummy load `HHV-50FT-52-1M` and the 500 V-option resistors
(`HHV-50FR-52-470K`, 2 × 2.7k 0805). The HHV parts were ordered as "FR" (reel) where the codes
below give "FT" (tape box): packaging only. A part change from here on is a BOM change: update
`ORDERED_PARTS` with the new order.

| Function | Part |
|---|---|
| HV controller | TI **LM5156HPWPR** |
| HV MOSFET / gate-drive LDO | Infineon **IPD70R1K4P7S** / onsemi **LP2951ACDR2G** (143k / 20.0k → 10.07 V) |
| HV inductor / diodes | **Kit 100 µH radial** (0.71 A, 0.35 Ω) / onsemi **ES1J** × 5 |
| HV capacitors | 0.47 µF 400 V PET film × 5 (WIMA MKS4G034704F00MSSD, 18 × 8 × 15 mm) |
| OVP comparators | 2 × TI **TLV3011AIDBVR** (open-drain): HV 543.7 V, V_b 200.7 V |
| High-voltage resistors | Yageo **HHV-25** × 6, **HHV-50** × 2 (+ 1 off-board bring-up load), Vishay **MRS25** × 1 (see [Component conventions](#component-conventions)) |
| 5 V buck / inductor | TI **TPS54302DDCR** / **kit 15 µH radial** (1.31 A) |
| Ideal diodes | TI **LM66100DCKR** × 3 |
| Fuse / PTC | Littelfuse **0468002.NRHF** / **1812L075/33DR** |
| Reverse polarity / TVS | Infineon **IPD50P04P4L-11** + BZT52C10 / Littelfuse **SMBJ15A** |
| Bulk capacitor | Panasonic **EEE-FK1V101XP** (6.3 × 7.7 mm) |

TI's own store showed the TI parts out of stock on 2026-10-06; check Mouser stock when ordering.

## Tube sheet (Phase 1B)

`tube.kicad_sch`: G+ / RTN bias, guide drivers (D8), index sense (D9), anode string (D1), cathode
links (D11) and the soldered tube harness (D14).

**G+ / RTN regulator.** A zener stack fed from `V_B_BIAS` (link LK5): V_b → 40.2k → **G+** → 39 V
zener → **RTN** → 51 V zener → GND.

| Item | Value | Basis |
|---|---|---|
| RTN | 51 V (MMSZ5262B: onsemi MMSZ5262BT1G, ±5 %) | Shunt: sinks the tube current (≤ 0.43 mA) into the zener |
| G+ | RTN + 39 V = 90 V (MMSZ5259B) | Guide bias 39 V, inside the 36-44 V datasheet range |
| Feed | **40.2k MRS25** (2 × 20k until the 0207 rework; 56k before that): 1.5 mA at V_b 150 V, 1.7 mA at 157 V, 2.1 mA at 175 V (500 V setting) | Worst case for the 51 V zener: both guide pull-ups (0.38 mA) and the RTN_SENSE divider (0.24 mA) loading it with no tube current: 0.87 mA, above the 0.5 mA knee (I_ZK, Yangjie MMSZ52xx datasheet). 56k left 0.45 mA, below the knee |
| Dissipation | Feed ≤ 0.18 W (0.6 W part; 0.31 W at the V_b OVP trip); 51 V zener ≤ 118 mW, 39 V ≤ 83 mW (500 mW parts) | 500 V setting, tube lit |
| Bypass | 0.1 µF 100 V across G+-RTN; 1 µF 100 V RTN-GND | Absorbs guide and tube current steps |
| RTN_SENSE | HHV-25 200k / 10k → 2.43 V at 51 V | ADC (GP29); clamp at the RP2040 (mcu sheet) |

**Simulation** (`tube_section.cir`: ideal V_b and HV sources, scheduled glow K0 → G1 → G2 → K1 → G1 →
G2 → K2 at 200 steps/s, generic MMBTA42/92, zener and BAT54S models from datasheet values):

| Case | RTN | G+ − RTN (min) | NDX, glow on K1 | 51 V zener current | 39 V zener (min) |
|---|---|---|---|---|---|
| V_b 157 V (450 V setting) | 51.17-51.32 V | 39.16 V | 2.895 V | 1.04-1.79 mA | 1.28 mA |
| V_b 150 V | 51.13-51.29 V | 39.13 V | 2.893 V | 0.87-1.62 mA | 1.11 mA |
| V_b 175 V (500 V setting) | 51.26-51.42 V | 39.22 V | 2.902 V | 1.49-2.31 mA | 1.73 mA |
| 51 V zener open (fault) | 105-109 V | 35.36 V | 3.43 V, clamped | — | — |

* Zener models use the datasheet values: I_ZT 2 mA, Z_ZT 180 Ω (51 V) / 130 Ω (39 V).
* RTN moves ≤ 0.16 V whether the tube current returns through the cathodes, K1 or a guide (zero
  RTN current): D8's requirement holds.
* Guides: 23 mV when pulled low, 90.2 V at rest, back above 78 V 7-11 µs after release. GPIO base
  current 0.265 mA. Tube current 375 µA.
* NDX: 2.886 V on K1, ≤ 2.4 mV otherwise; crosses 2.0 V 3 µs after the glow arrives and 0.8 V
  18 µs after it leaves, inside the 60 µs read budget (D9). RTN_SENSE 2.436 V.
* **Found and fixed in simulation:** with the original 56k feed the 51 V zener fell to 0.45 mA at
  V_b 150 V with the glow on a guide. The earlier estimate (≥ 0.82 mA) missed the RTN_SENSE
  divider's 0.24 mA, and the knee current is 0.5 mA (datasheet), so the feed became 2 × 20k (now
  one 40.2k, 0.7 % less current; the simulation keeps 2 × 20k).
* **Fault, 51 V zener open:** RTN rises to ~107 V; the BAT54S clamps hold NDX at 3.43 V and
  RTN_SENSE at 3.48 V. Firmware reads RTN_SENSE over range and drops `HV_EN`.
* Not modelled: whether the A101 transfers its glow at −50 V guide pulses (bring-up, plan §9).
  **Bench result (2026-10-09, [bringup.md](bringup.md#optional-a101-bench-test)):** it does. The
  user's A101 steps reliably both ways, judged by eye (the index check is not recorded yet), with
  two-button guide pulses of about −63 V (measured RTN
  63 V at a 400 V supply), at 288 µA and a 147 V maintaining voltage. The board's pulse is about
  −50 V (RTN 50 V); bring-up step 3 confirms stepping there.

With the 51 V zener's tolerance (48.5-53.6 V) the index output spans **2.73-3.01 V** (D9 table used
47.5-52.5 V): still ≥ 0.73 V above the RP2040's 2.0 V V_IH.

**Harness landings** (D14): the anode on its own pad (J201) kept ≥ 3 mm from the others, and G1,
G2, K1 and RTN on one 4-pad group (J202); the cathodes K0, K2-K9 are tied together at the socket.
Silkscreen carries signal names and tube pin numbers.

## MCU sheet (Phase 1B)

`mcu.kicad_sch`: RP2040-Zero, ADC conditioning, I2C pull-ups, `DISP` and `NIX_LV` harness landings.

* **RP2040-Zero:** project symbol and footprint (no stock part). Pin order from Waveshare's top-view
  pinout (USB up: left column 5V, GND, 3V3, GP29, GP28, GP27, GP26, GP15, GP14; right column
  GP0-GP8; bottom row GP13-GP9). Geometry from Waveshare's STEP model: 2.54 mm pitch, side
  columns 15.24 mm apart, bottom row level with the lowest side pads, board 18 × 23.5 mm. The pad
  pattern is left-right symmetric, so the STEP model's orientation does not affect it. Carrier
  pads are 1.5 × 3.2 mm, extending ~1.4 mm past the module edge. No exposed copper under the
  module: its underside carries GP17-GP25 and GND pads.
* **Pin map** as in [RP2040-Zero pin assignment](#rp2040-zero-pin-assignment); GP9-GP11 and
  GP13-GP15 go to test pads, GP12 to the `NIX_LV` spare wire through LK15.
* **ADC inputs** (`VIN_SENSE`, `HV_SENSE`, `RTN_SENSE`, `NDX`): BAT54S clamp to 3V3 and GND at each
  pin, 100 nF reservoir on the three analog-only inputs (`NDX` keeps its 1 nF filter on the tube
  sheet). `VIN_SENSE` divider 100k / 12k is on this sheet.
* **I2C:** the instrument's single pull-up pair, 4.7 kΩ to this board's 3V3.
* **Harness landings:** `DISP` (J301, 5 wires) and `NIX_LV` (J302, 6 wires), soldered wire pads with
  strain relief (D14).

## Schematic review (Phase 1B, 2026-10-06)

Checked against D1-D14 with KiCad's exported netlist (`kicad-cli sch export netlist`) and a design
review of failure modes and the bring-up procedure.

**Mechanical checks**

* 117 nets; the only single-pin nets are intentional no-connects (LM66100 NC, LP2951
  SENSE/VTAP/ERROR, LM5156 NC).
* 91 pin-to-net checks across D2, D4, D7, D8, D9, D11 and the mcu sheet: all correct. All 20
  RP2040-Zero GPIO pads match the Phase 1A pin map.
* Net classes from the D13 patterns: every net above 25 V is in HV, VB, HVSTR or BIAS.

**Findings and fixes**

| # | Finding | Fix |
|---|---|---|
| 1 | **No limit on V_b.** With feedback and OVP both on HV, an open tripler diode or capacitor (or link L3 open) lets the controller drive V_b up at full current limit, unseen, toward the 400 V parts' ratings | Second TLV3011 on V_b, trip 200.7 V (2.2M / 13.7k), wired-OR on EN/UVLO. Simulated (`fault_d5open.cir`: top tripler diode open, fault fully developed): V_b held at ≤ 198.4 V and the switch node at ≤ 199.3 V (400 V parts), HV 384 V, PGOOD low. Without it V_b rose ≈ 4.5 V/ms with no limit |
| 2 | Bring-up step 2 ran the boost alone with L3 open: unregulated for the same reason | Step 2 now keeps the tripler connected, opens L4 and fits the HV dummy load; V_b dummy-load footprints removed; L3 is fault isolation only |
| 3 | Net-class pattern `*SW` also matched the buck's `BUCK_SW`, which would give the buck's 0.95 mm-pitch pins a 1.5 mm rule | Pattern changed to `*/SW` |
| 4 | `OVP_TRIP` (GP8) reads the EN/UVLO node; the RP2040's default pull-down loads it | Firmware disables GP8's pull-down (EN still reaches 2.55 V with it enabled) |
| 5 | Without firmware, an OVP trip makes the converter cycle at the trip point instead of latching | Firmware latches: drops `HV_EN` when `OVP_TRIP` reads low with `HV_EN` high |
| 6 | 500 V setting power margin is thin with the kit inductor | **Resolved** (2026-10-07): `hv_500.cir` regulates at the 500 V setting (501.0 V with 2.7M / 2 × 2.7k) out of current limit even at 10.8 V in with the limit 7 % low (see HV boost stage) |

## Nixie controller/mount

Phase 2. Six IN-14 tubes, current limiting, decimal points, blanking (plan §4 named six K155ID1s;
replaced by three HV5622s, decision below). Static drive preferred. Six BCD decoders need 24 signals plus DP and blanking, more than
an RP2040-Zero exposes comfortably.

**Decision (user, 2026-10-26): RP2040-Zero + shift registers.** An expander-only board (no MCU)
was considered and dropped: the encoder would lose detents when polled over I2C, and frames could
not be applied atomically. The RP2040 keeps the encoder (see [Encoder](#encoder)) and drives the
tube lines through latched shift registers, so a whole frame applies at once.

**Decision (user, 2026-11-06): 3 × HV5622 instead of 6 × K155ID1 + 5 × 74HCT595 + 12 decimal-point
transistors.** The HV5622 is a 32-channel shift register with latches and 220 V open-drain
outputs: it drives every digit cathode and decimal point directly. Reasons:

* **Sourcing and reliability (user, 2026-11-30).** The user has K155ID1s on hand but chose not to
  build on them. They are obsolete Soviet-era parts, no longer made, untested, and of unknown
  reliability and provenance. Project policy is that the tubes (IN-14, A101) are the only
  hard-to-source parts. Everything else is current production from a normal distributor, and the
  HV5622PG-G is an active Microchip part that was in stock at Mouser.
* **Decimal points.** A K155ID1 only decodes BCD to the ten digits, so the 12 decimal points would
  need 12 separate HV switching transistors with their resistors. That works, but it adds parts
  and board area. On the HV5622 the points are just more channels: 60 digit cathodes and 12 points
  on 96 outputs.
* **One shift-register chain.** Three chips replace 6 decoders, 5 × 74HCT595 and 12 transistors,
  on one serial bus from the RP2040, and a latched frame applies all 96 outputs at once.
* **Readback.** The last driver's `DATA OUT` returns to the RP2040 (see the
  Readback bullet under [Nixie board electrical design](#nixie-board-electrical-design-phase-1a-draft-2026-10-26),
  added 2026-11-11). Every frame is checked before it
  is latched, and a mismatch blanks the tubes and switches HV off
  ([firmware/nixie](../firmware/nixie/README.md)). The K155ID1 path has no equivalent self check.
* **Off-state voltage.** The K155ID1's off outputs must stay ≤ 55 V (unmeasured with this module,
  and fixing it means a resistor or zener network on every cathode).
* **Size.** Fewer parts (BOM 129 → 85 parts) and a smaller logic area.

Cost: three chips at about $7-8.30 each (third-party snapshots
of Mouser listings, 2026-11-06; the user confirmed HV5622PG-G in stock at Mouser the same day), a 12 V logic supply and a
level shifter. Package: PQFP-44 at 0.8 mm pitch (HV5622PG-G), chosen by the user over the PLCC
(HV5622PJ-G). The HV5122 / HV5222 (same family, no latches, and an active-low "all on" strobe
input) were rejected. Global blanking: the HV5622's `BL`.

**Board scope (user, 2026-10-26; drivers changed 2026-11-06):** the RP2040-Zero, the three HV5622
tube drivers and their level shifter, the six IN-14s (soldered to the back side of the board with their spacers), the encoder interface and the
Nixie HV module's 12 V switch. The encoder (on the front panel), the RTC and the WWVB receiver are
wired to it on harnesses (see [Encoder](#encoder) and [Time sources](#time-sources)).

**Geometry (user, 2026-10-26):**

* Side A (F.Cu, KiCad front) carries all the components. In the enclosure the board is
  horizontal with **side A facing down**, so the Nixie HV parts and the tube solder joints face
  into the enclosure.
* Side B carries only the six IN-14s, soldered with their spacers, standing vertically. They run
  in one row **along the board's front edge**.
* The top cover sits over side B, with holes for the tubes and the mounting holes for the A101
  socket housing (`enclosure/dekatron-bench-test/`).
* **Custom IN-14 footprint**, placed on B.Cu by flipping the footprint, not by mirroring the
  pinout. **Equal row pitch 24 mm** (19 mm glass + 5 mm between envelopes; user, 2026-11-06: a
  universal display, so no HH MM SS grouping). Tube centres 12 mm from the front edge (layout
  proposal). Tube height above the board set by the standard lead spacers supplied with the tubes
  (user, 2026-11-19); the height above the cover follows from the enclosure.
* **Outline:** compact, set after routing (user, 2026-11-06): **164 × 50 mm** (2026-11-10: longer
  and shallower, user; 150 × 70 on 2026-11-07, 150 × 80 first pass). The RP2040-Zero sits right of
  tube 6, toward the back, USB-C at the right edge; the 12 V switch (Q101) and the level shifter
  (U302) fill the gaps between the drivers; the encoder filter sits by its harness pads (J301);
  the harness wire pads stay along the back edge. Depth is set by the tubes, the drivers and the
  wire-pad band; the RP2040-Zero ends just clear of the back-right corner hole. **M3 holes:** four
  at the corners (user, 2026-11-06), as the dekatron board, plus a pair at the middle of the long
  edges against flexing (user, 2026-11-10), at x = 75 mm, between tubes 3 and 4.
* **Driver placement** (2026-11-06, from routing trials): each HV5622 sits between its two tubes,
  centre 25 mm from the front edge, just behind the lead rings; each tube's 12k anode resistor
  stands behind that tube (side A, clear of its courtyard). With the chips at 40 mm the cathode
  tracks totalled ≈ 2.2-2.4 m; at 25 mm ≈ 1.3 m with fewer vias.

**IN-14 data sheet** (`docs/datasheets/in-14/`, local copy, not redistributed; a 4-page scan
compiled from several sources, no text layer):

* Body Ø19 mm, glass 45 mm long (55 mm with the tip), 35 mm flexible wire leads. Row pitch
  therefore > 19 mm.
* 13 leads: 1 anode, 2 and 13 decimal points, 3-11 digits 1-9, 12 digit 0.
* Page 4 (a later diagram, "as viewed from bottom of nixie tube") shows the leads in a U: anode
  at the back, the decimal points beside it, digits 1-5 up one side and 6-0 down the other, and
  the viewing direction on the 5/6 side. Pages 2-3 (the original drawing) give the same order.
* Electrical (for the Phase 2 anode resistors): ignition ≤ 170 V; digits ≤ 2.5 mA, decimal points
  ≤ 0.3 mA on the summary table, while page 1 also gives 2-3.5 mA (digits) and ≤ 0.7 mA (points)
  for DC operation. The operating point is chosen in Phase 2 against the Nixie module's measured
  output.

**IN-14 outline and pinout** ([tube-tester.com IN-14 page](https://www.tube-tester.com/sites/nixie/data/in-14/in-14.htm),
"Outline/Pinout"; agrees with the data sheet where both give a value):

* Ø19 mm × 54.5 mm glass, digit height 18 mm; 13 wire leads, **Ø0.5 mm**, 35 mm long.
* Pinout drawing, **bottom view:** leads on a **Ø11 mm circle** (Ø18.5 mm glass bottom), pin 1
  (anode) at the back, marked by an arrow in the glass bottom; **front ("pin 7 and 8 at front")**
  between digits 5 and 6, as the data sheet's page 4. Pin 2 = left decimal point (PL), pin 13 =
  right (PR); in the bottom view PL is on the page's right, so it is the viewer's left, again as
  page 4.
* Lead angles are not dimensioned (the drawing is not to scale). **The leads are equally spaced,
  360/13 = 27.7°** (checked by the user on the tubes, 2026-10-26, along with the other sizes):
  2.63 mm between adjacent lead centres.
* Footprint: `hardware/nixie/lib/nixie.pretty/IN-14.kicad_mod`, drawn as seen from the tube's
  top (the mirror of the bottom view) for flipping onto B.Cu; pin 1 square, front toward +Y and
  marked. Drill 0.8 mm and pad 1.4 mm (1.2 mm copper gap between adjacent pads). **Checked by the
  user (2026-11-11):** a 1:1 print of the layout matches the IN-14's plastic lead spacer, lead
  spacing and orientation both correct. Courtyard Ø19.5 mm.
* Typical maintaining voltage 145 V; current 2.5 mA (decimal point 0.3 mA).
* Side A facing down puts the RP2040-Zero's USB-C and BOOT button inside the enclosure: flashing
  needs service access from below or a USB extension (Phase 4).

**Nixie HV module 12 V switch (user, 2026-10-26).** The purchased module has no enable input, so
the Nixie board switches its 12 V feed (from the dekatron board's `NIX_12V` output, J102) and
passes it on to the module:

* High side: a P-channel MOSFET in the +12 V line, its gate driven from a Nixie RP2040 GPIO
  through an NPN or N-MOSFET level shifter. The module's ground is not switched: it is the HV
  return the tubes and HV5622s share.
* **Off by default:** a gate pull-up to 12 V holds the P-FET off, and a pull-down on the driver's
  input keeps it off while the RP2040 is in reset or being flashed. With the module unpowered
  there is no Nixie HV, so startup is dark whatever the drivers' latches hold.
* Soft turn-on (RC on the P-FET gate) to limit the module's input-capacitor inrush within the
  `NIX_12V` branch's resettable fuse.
* **Values (simulation, 2026-11-06):** Q101 **Infineon IPD50P04P4L-11** (DPAK, as the dekatron
  board's reverse-polarity FET: one part type), R101 = R102 = **47k**, C102 = **3.3 µF** 25 V X7R
  gate-source. V_GS is −6 V at 12 V and −12 V at the 24 V TVS clamp (rating +5/−16 V); R_DS(on)
  ≤ 17.2 mΩ at −4.5 V. Basis: [`nix12_switch.cir`](../hardware/nixie/simulation/nix12_switch.cir),
  module as its measured 470 µF input plus the 7.2 W start-up plateau, Q101 as a generic model
  fitted to the data sheet's transfer curve, threshold ±0.5 V:

  | C102 | Delay after enable | 10-90 % ramp | PTC peak | Rail min | Q101 peak / energy on | Off: delay to 8 V, peak |
  |---|---|---|---|---|---|---|
  | 1 µF | 11-18 ms | 2.4-2.9 ms | 2.8-3.4 A | 11.39 V | 10.9-13.2 W / 30-32 mJ | 30-50 ms, 0.3-0.4 W |
  | **3.3 µF** | **34-57 ms** | **5.5-7.3 ms** | **1.6-1.9 A** | **11.63 V** | **5.2-6.4 W / 35-38 mJ** | **97-156 ms, 0.9-1.1 W** |

  The 1 µF row brackets X7R DC-bias loss on C102: the result stays acceptable. Q101's energy is
  mostly the ½CV² of the module's capacitor (34 mJ) whatever the ramp; at ≤ 6.4 W the DPAK is
  far inside its 1 ms SOA line (the data sheet gives none longer). A gate-drain (Miller)
  capacitor gave a gentler ramp (1.1-1.3 A, 3.2-4.0 W) but was not chosen: on hot-plug it couples
  the rising input onto the gate (≈ 1 V of V_GS at the 24 V clamp, against a 1.2 V minimum threshold) and slows
  turn-off. Firmware waits for `NIX_HV_SENSE` rather than a fixed delay.
* **`NIX_12V` PTC, 1812L075/33DR** (Littelfuse 1812L datasheet, rev. 06/10/24): I_hold 0.75 A,
  I_trip 1.50 A, 33 V max, 20 A I_max, R 0.11-0.40 Ω, time to trip at most 0.20 s at 8 A (all at
  20 °C).
  * Switch-on does not trip it. The soft-start pulse is 1.6-1.9 A for a few ms, I²t ≈ 0.02 A²s.
    The average time-current curve (read roughly) puts 8 A at about 0.05-0.1 s, i.e. 3-6 A²s,
    and 1.5-2 A at seconds or longer: two orders of margin. The unsoftened bench inrush (7.3 A
    peak decaying in ≈ 1 ms, ≈ 0.01 A²s) would also pass.
  * Hold current falls with ambient temperature: 0.66 A at 40 °C, 0.60 A at 50 °C, 0.56 A at 60 °C,
    0.47 A at 70 °C, 0.36 A at 85 °C. Against the 0.39 A full-display budget (0.329 A measured at
    175 V) that leaves margin up to about 70 °C next to the PTC on the dekatron board. The user
    expects the enclosure to stay well below 40 °C at 25 °C room temperature (2026-11-06);
    confirm with a temperature reading in Phase 2.
* Open: a bench check of the ramp on the built board.
* Measured (2026-11-01, [log](../characterization/nixie/2026-11-01_hv_module.md)): 0.329 A at
  175 V into 11 kΩ, 13 mA with 1 MΩ; with 12 V removed the output falls below 30 V in about 2-3 s
  through 1 MΩ. Inrush (2026-11-06, same log): 7.3 A peak through a 1 Ω shunt, ≈ 1.2 ms; module
  input capacitor 470 µF 25 V. These set the values above.
* Also used to turn the Nixie HV off for WWVB reception windows, until WWVB was dropped (see
  [Time sources](#time-sources)).

### Nixie board electrical design (Phase 1A, draft 2026-10-26)

Packages: leaded parts only, no exposed pads at ≤ 0.65 mm pitch: U106 on the dekatron board (LM5156,
0.65 mm HTSSOP with exposed pad) was the one part that was hard to hand-solder (user, 2026-10-26).
Leaded 0.65-0.8 mm parts are fine (user, 2026-11-06: 0.65 mm went well on the dekatron board).
Q101 is a DPAK, as the dekatron board's Q101, for its thermal mass in the soft start.

* **5 V** arrives on `NIX_LV` from the dekatron board, which already feeds it through an ideal
  diode (U104, LM66100). The Nixie RP2040-Zero's USB therefore cannot back-feed the dekatron
  rail, and this board needs no second ideal diode. The D6 residual case (our rail feeding a
  host's VBUS) applies here as on the dekatron board.
* **12 V switch** for the Nixie HV module: see above. IPD50P04P4L-11, 47k / 47k / 3.3 µF from
  simulation of the measured module.
* **Tube drivers: 3 × Microchip HV5622PG-G** (decision below), PQFP-44 10 × 10 mm, 0.8 mm pitch,
  no exposed pad; datasheet DS20005854A (`docs/datasheets/hv5622.pdf`):
  * 32 open-drain outputs each, **220 V** recommended maximum (230 V absolute), 100 mA sink;
    off-state leakage ≤ 10 µA. Each chip drives two tubes (96 outputs, 72 used). Outputs are
    assigned from the PCB geometry (2026-11-06, chips 25 mm from the front edge; `HV_MAP` in
    `tools/gen_nixie_schematics.py`: tube pads sorted by angle from the chip centre, matched to the
    best 24-pin window of the output arc), the
    same on all three chips; firmware owns the map. "a" = the left tube of the chip's pair (U201:
    tubes 1/2, U202: 3/4, U203: 5/6), "b" = the right one; HVOUT1-5 and 30-32 spare:

    | HVOUT | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 | 17 |
    |---|---|---|---|---|---|---|---|---|---|---|---|---|
    | Drives | a LDP | a K1 | a K2 | a RDP | a K3 | a K4 | a K0 | a K5 | a K6 | a K9 | a K7 | a K8 |

    | HVOUT | 18 | 19 | 20 | 21 | 22 | 23 | 24 | 25 | 26 | 27 | 28 | 29 |
    |---|---|---|---|---|---|---|---|---|---|---|---|---|
    | Drives | b K3 | b K4 | b K2 | b K5 | b K6 | b K1 | b K7 | b K8 | b LDP | b K9 | b K0 | b RDP |
  * 32-bit shift register (data shifts on the falling `CLK` edge) and 32 latches: `LE` high loads
    the latches, so a whole 96-bit frame applies at once. Chain U201 → U202 → U203 by `DATA OUT`.
  * **Readback (user, 2026-11-11):** U203's `DATA OUT` (`DRV12_DOUT`) returns to GP12 (SPI1 RX)
    through a kit 1206 divider, R314 100k over R315 33k (ratio 0.248). Basis: `DATA OUT` V_OH ≥
    VDD − 1 V and V_OL ≤ 1 V at 100 µA (HV5622 DC characteristics); VDD 10.8 V minimum (recommended
    operating conditions) up to 13.65 V (D301's maximum); RP2040 V_IH ≥ 2 V, V_IL ≤ 0.8 V, input at
    most IOVDD + 0.3 V (Table 625). Result: high 2.43-3.39 V, low ≤ 0.25 V, ≈ 100 µA divider
    load, ≈ 25 kΩ source impedance. Each frame clocked in returns the previous one on SPI RX, so
    firmware can check the chain on every update. With 12 V present and 3V3 absent, at most
    ≈ 0.1 mA flows into GP12's clamp (not covered by the RP2040 data sheet).
  * **Dark by default:** `BL` low with `POL` high turns every output off (Table 3-2). `POL` is tied
    to VDD; `BL` is pulled down on both sides of the level shifter (below). The 12 V switch also
    keeps the Nixie HV off while the RP2040 is in reset.
  * Logic supply **VDD 10.8-13.2 V** (abs max 15 V); inputs need **V_IH ≥ VDD − 2 V**, so the
    RP2040's 3.3 V lines go through a level shifter. Power-up order per Table 3-1: ground, VDD,
    then inputs to a known state; the shifter's outputs follow VDD, and `BL` is held low.
  * **HV limit:** the module's output must stay ≤ 220 V. Its trimmer reached 204 V on the bench;
    its maximum will not be measured: the module may have no internal overvoltage protection, so
    the user will not turn it further (2026-11-06). Treat the trimmer range as able to exceed
    220 V. Protection: (1) set the trimmer to 175 V on the bench, then glue it (user, 2026-11-06)
    before the module goes into the clock, after the full board assembly (user, 2026-11-21); (2) firmware: the RP2040 reads `NIX_HV_SENSE` (scale
    to 333 V) and drops `NIX12_EN` above **200 V** (user, 2026-11-06), which also
    catches a module fault. The firmware check is not a hardware guarantee; a comparator on the
    divider that pulls the 12 V switch off is an option if that is wanted (not in the schematic).
    An off cathode cannot rise above the HV rail, so 220 V outputs remove the K155ID1's off-state
    concern below.
  * Adjacent output pins are 0.8 mm apart and can differ by up to the HV rail when one cathode is
    lit and its neighbour off; the part is rated for it. Layout: fan the cathode traces straight out
    of the pads; `NCATH` clearance 0.25 mm (Clearance rules below).
* **Level shifter: TI CD40109B** (U302, datasheet SCHS099B): four non-inverting low-to-high
  shifters, VCC and VDD 3-18 V each, no supply-sequencing restriction. VCC = 3V3, VDD = the 12 V
  logic rail, enables tied to 3V3. `DRV_DATA` / `DRV_CLK` / `DRV_LE` / `DRV_BL` from the RP2040
  become `DRV12_*`. Propagation 300-600 ns at VCC 5 V / VDD 10 V (the datasheet does not
  characterize VCC 3.3 V; thresholds scale with VCC): clock the chain at ≤ 1 MHz, 96 bits in
  ≈ 0.1 ms. Pull-downs: R301 10k on `DRV_BL` (RP2040 in reset) and R310 100k on `DRV12_BL` (3V3
  absent: the enables then put U302's outputs in high impedance). Part **CD40109BNSRE4**, SOP-16
  (TI NS0016A: 5.2-5.4 × 10.0-10.4 mm body, 7.4-8.2 mm lead span, 1.27 mm pitch, no exposed pad;
  user's choice, 2026-11-06, available and plentiful); footprint KiCad
  `SO-16_5.3x10.2mm_P1.27mm`. KiCad's symbol is the TSSOP `CD40109BPW`, same pinout.
* **12 V logic rail** `+12V_LOGIC`: R309 from `+12V_IN`, D301 MMSZ5243B (13 V: 12.35-13.65 V,
  500 mW), C305 10 µF 25 V. The HV5622's 15 V VDD maximum is below the 24 V TVS clamp on the 12 V
  input (D4: every 12 V consumer must be rated above the clamp, or protected). **R309: two 1k 1206
  stacked in parallel, 500 Ω** (user, 2026-11-21; was one 470 Ω 1206), so the clamp dissipation
  is shared. At the clamp the zener carries at most (24 − 13.65) / 500 ≈ 21 mA (0.28 W); R309 takes
  at most (24 − 12.35)² / 500 ≈ 0.27 W, ≈ 0.14 W in each 1k (the earlier 0.23 W for a single
  470 Ω assumed the zener at 13.65 V; at 12.35 V it is 0.29 W, over a 0.25 W 1206). Kit parts
  rated 0.25 W each; stacked, the top one's heat passes through the bottom one. Normal load
  ≈ 0.45 mA average (3 × 100 µA quiescent HV5622, CD40109B, R310) → ≈ 0.23 V drop; the shift
  bursts come from C305 and the 0.1 µF at each chip. With ≈ 11.6-11.8 V at `+12V_IN`, VDD
  ≈ 11.4-11.6 V, above the 10.8 V minimum.
* **Decimal points:** driven by the HV5622s directly; each needs only its series resistor
  (R2n1/R2n2), because the point shares the tube's 12k anode resistor with the digits. **150k,
  chosen** (user, 2026-11-21; starting value 2026-11-06), from the bench tube test on tube 1
  ([bench log](../characterization/nixie/2026-11-21_tube_bench.md)): at 175 V the point alone drops 36 V across the 150k (0.24 mA, within
  ≤ 0.3 mA) and strikes at ≈ 138 V; beside a lit digit the 12k carries ≈ 0.17 mA more, so the
  point stays lit. A lit point maintains ≈ 136 V (calculated). Before the test: the right value depends on the point's
  maintaining voltage, which the IN-14 data here does not give (data sheet ≤ 0.3 mA). Basis: the
  IN-12B figures below imply ≈ 131 V across a lit point; at 175 V through 12k + 150k that gives
  ≈ 0.27 mA for the point alone and ≈ 0.09 mA with a digit lit (the anode node then sits near
  145 V), so the point will look dimmer beside a digit. Nearest published design (2026-11-06):
  axtar Nixie-Calculator, IN-12 display board Rev 2 (github.com/axtar/Nixie-Calculator,
  `Schematics/`): IN-12B with HV5622 drivers, 15k anode and **82k DP cathode resistor** (R30-R43),
  same topology as here. Its author reports, at 170 V (neonixie-l, "IN-12B decimal point",
  2025-09-12): DP alone 0.401 mA, DP with a digit lit 0.143 mA (the shared anode resistor dims
  the point). Different tube, so a starting point only.
* **HV setpoint 175 V, anode resistor 12 kΩ per tube** (user, 2026-11-01): R = (175 V − 145 V) /
  2.5 mA (IN-14 typical maintaining voltage), about 75 mW, 1/4 W leaded part. 175 V is 5 V above
  the IN-14's maximum ignition voltage (≤ 170 V): check strike on all six tubes, and the operating
  point on a real tube, in Phase 2. Tube 1 on the bench (2026-11-21, [bench log](../characterization/nixie/2026-11-21_tube_bench.md)):
  strike 140 V; 32 V across the 12k at 175 V, so 2.67 mA and ≈ 143 V maintaining. **The final
  setpoint may be lower than 175 V,** chosen at Gate 4 by acceptable brightness (user,
  2026-11-21); the trimmer is glued after that. Digit current ≈ (V − 143 V) / 12k (tube 1), so
  2.5 mA at ≈ 173 V and 2.0 mA (page 1's DC minimum) at ≈ 167 V; the setpoint also has to stay
  above every tube's strike with margin. **Starting point 170.7 V** (unloaded, 1M; user,
  2026-11-27, after trying 165.8 V): ≈ 2.3 mA by the formula, inside page 1's 2-3.5 mA and the
  summary table's ≤ 2.5 mA, and above the 170 V maximum ignition. **Kept as the final setpoint**
  (user, 2026-11-28): on board 1 the six tubes draw 2.20-2.51 mA (one digit each, ≈ 170.5 V),
  168.53 V at full load, 0.271 A from 12 V; brightness is set by dimming.
* **K155ID1 (dropped 2026-11-06, kept for the record).** From the chipdip data sheet
  (`docs/datasheets/k155id1/`): codes 10-15 not displayed; 5 V ± 5 %, ≤ 25 mA each; off-state
  output ≤ 60 V (abs max), and the application note asks for ≤ 55 V on the off outputs (external
  resistors / zeners or a diode matrix), since running the internal clamp zeners above 60 V cuts
  the IC's life to 500 h. That limit, still unmeasured with the module, is one reason the board
  moved to HV5622s. The main one is sourcing: the user's K155ID1s are obsolete, old and untested,
  and the tubes are meant to be the only hard-to-source parts (see the decision under
  [Nixie controller/mount](#nixie-controllermount)).
* **Dimming** (user, 2026-11-06): PWM on `DRV_BL` (GP8), after the reference design below
  (20 kHz, duty 40-255 of 255 there). No hardware change: U302's 300-600 ns propagation and the
  HV5622's t_ON ≤ 500 ns are small against a 50 µs period. The RP2040 runs the PWM; the ESP32 only
  sends a brightness level (ESP32 owns what is shown, RP2040 owns timing). Frequency and minimum
  duty _open_, set at bring-up: the purchased HV module sees a pulsed load at that frequency.
  Measured on board 1 (2026-11-28, all six tubes, ≈ 170 V; [log](../characterization/nixie/2026-11-19_assembly_log.md)):
  at 20 kHz the digits go partial below duty 64 (12.5 µs on), only a 4:1 range; at 500 Hz they
  light fully down to duty 8 (62.5 µs on, 32:1) and go partial at 4 (31 µs on). The glow needs
  roughly 30-60 µs per pulse to cover the digit, so the frequency has to be low. **Decided: 500 Hz,
  duty 8-255 of 255** (user, 2026-11-28): no whine or flicker noticed.
* **No HV output fuse** (user, 2026-11-06). Considered after the reference design's 40 mA fuse,
  then dropped: no fuse at 40-100 mA with a maker's DC rating ≥ 300 V was found (small radial and
  SMD fuses are rated 250 V AC or ≤ 125 V DC; telecom PTCs carry ≈ 60 V DC continuous). Protection
  stays the 12 V-side PTC, the 200 V firmware cut-off and the per-tube anode resistors.
* **Clearance rules** (user, 2026-11-06): each class gets the smallest copper gap already inside
  the parts it lands on, since a wider rule cannot make the board safer than its own parts.
  `NCATH` (cathodes, decimal-point drives) **0.25 mm**: HV5622 PQFP-44 pads, 0.8 mm pitch − 0.55 mm
  pad (KiCad `Microchip_PQFP-44_10x10mm_P0.8mm`). `NHV` (`NIX_HV`, anodes) **1.25 mm**, the
  IPC-2221B B2 figure for 151-300 V (D13; user, 2026-11-07, after the HV trace review: routed HV
  track had run 1.15-1.2 mm from a 12 V data line for ≈ 21 mm, and tracks are not bound by the
  tube's pads). The IN-14 footprint's own pads keep **1.15 mm** by a rule in `nixie.kicad_dru`:
  square 1.4 mm anode pad to the round decimal-point pads beside it, 1.156 mm by KiCad DRC (1.4 mm
  pads on the 11 mm lead circle), rounded down so the part passes its own DRC; it follows the IN-14
  pad size (checked against the spacer on a 1:1 print, user 2026-11-11). Between classes KiCad applies the larger
  value. Classes set in `nixie.kicad_pro`, so Freerouting reads them directly (it logs the IN-14
  pad pairs as fixed pin-to-pin violations). `NCATH` is below B2, as on the reference design
  (0.15-0.2 mm).
* **HV trace** (164 × 53 mm routing, 2026-11-10): `NIX_HV` runs ≈ 193 mm from the module
  landing (J104, left edge) past the divider R105 along the anode-resistor row, in a lane kept
  free of parts behind the drivers (y 35-39 mm; the 12 V switch and the level shifter sit in front
  of it), no vias. Clearance ≥ 1.25 mm to all foreign copper by DRC (`NHV` class). Width 0.3 mm
  (0.225 mm at a few pad entries, Freerouting neck-downs) for ≤ 6 × 2.5 mA plus the divider; current is not the limit. The 2026-11-11 re-route (readback,
  12 V sense) keeps this path as locked copper. (150 × 70 mm routing, review
  2026-11-07: ≈ 190 mm, no vias, nearest foreign copper 1.25-1.5 mm.)
* **GND pours** (2026-11-07): both layers, whole board, zone clearance 0.3 mm (net classes raise
  it: 1.25 mm to `NHV`). None inside the tube lead rings (radius 7.5 mm): the hand-soldered tube
  leads keep their own spacing, and the pour would only leave slivers between the cathode tracks
  there. **GND stitching** (user, 2026-11-07: 2.5 mm grid with strategic placement; the fab does
  not charge for via count): first a via within 3 mm of each SMD GND pad and each Default-class
  signal via (the return current changes layer with the signal; `NCATH` and `NHV` are DC or slowly
  multiplexed), then the 2.5 mm grid wherever both pours have solid copper, as on the dekatron
  board. 0.7/0.35 mm vias, ≈ 30 targeted + ≈ 485 grid. Coverage on the 2026-11-07 routing: 19 of
  26 SMD GND pads and 34 of 56 signal vias have a GND via within 3 mm; the rest, in the dense
  logic area where routing leaves no solid copper on both layers, have one within 3-9 mm. Spacing
  limit, rule of thumb λ/20 at the fastest edges (RP2040 GPIO, a few ns, ≈ 100-350 MHz): ≈ 20 mm.
* **HV monitor** (user, 2026-10-26; values user, 2026-11-01): 1 MΩ HHV-50 (R105) over R106 to an
  RP2040 ADC. **R106 10k from the kit** (user, 2026-11-21; was a 12k 1 %, which went to R108):
  ratio 101, 1.73 V at 175 V, 1.98 V at the 200 V cut-off, 3.3 V at about 333 V (above the 204 V
  measured; the trimmer's maximum will not be measured, see HV limit); 0.08 V per ADC step.
  The kit is well inside 1 % (user, 2026-11-21), so the firmware uses the nominal ratio and
  Gate 3 checks it against the meter. Also the input of the firmware overvoltage cut-off. Reports whether the module is running and when its output has decayed after
  switch-off. The same 1 MΩ gave below 30 V in about 2-3 s on the bench, and draws about 31 mW at
  175 V.
* **Switched 12 V sense** (user, 2026-11-11): `+12V_SW` (Q101's drain, the module's input) through
  R107 100k over R108 12k (kit 1206, the dekatron `VIN_SENSE` divider) and C104 100 nF to ADC1
  (GP27, `NIX12_SENSE`): 1.29 V at 12 V, 2.57 V at the 24 V TVS clamp. With the HV monitor it tells
  a switch fault from a module fault, and shows the 12 V at the module's start-up.
* Main I2C pull-ups stay on the dekatron board (one pair for the bus).

**RP2040-Zero pin assignment (proposed):**

| GPIO | Signal | Notes |
|---|---|---|
| GP0 | `NIX12_EN` | 12 V switch driver; pull-down, off in reset |
| GP1 | `NIX_SPARE` | From the dekatron board's GP12 via its LK15; pull-down, use _open_ |
| GP2 / GP3 | `SDA` / `SCL` | I2C1 target, main bus (as on the dekatron board) |
| GP4 / GP5 | `WWVB_SDA` / `WWVB_SCL` | I2C0 controller, ES100 only; pull-ups here. Unused since WWVB was dropped (2026-12-02) |
| GP6 | `WWVB_EN` | Pull-down: ES100 in shutdown while unplugged or in reset. Held low by the firmware since 2026-12-02 |
| GP7 | `WWVB_IRQ` | Pull-up; the edge was timestamped. Unused since 2026-12-02 |
| GP8 | `DRV_BL` | HV5622 blanking via U302; pull-down (tubes off in reset); PWM for dimming |
| GP9 | `DRV_LE` | HV5622 latch enable via U302 |
| GP10 / GP11 | `DRV_CLK` / `DRV_DATA` | SPI1 SCK / TX via U302; the HV5622 shifts on the falling clock edge |
| GP13 / GP14 / GP15 | `ENC_A` / `ENC_B` / `ENC_SW` | PEC11R filter: 10k pull-up, 10k series, 0.01 µF (Encoder above) |
| GP16 | WS2812 | On the module |
| GP12 | `DRV_DOUT` | SPI1 RX: U203 `DATA OUT` readback through R314 / R315 (user, 2026-11-11) |
| GP26 | `NIX_HV_SENSE` | ADC0, HV monitor |
| GP27 | `NIX12_SENSE` | ADC1, switched 12 V sense (user, 2026-11-11) |
| GP28 / GP29 | — | Spare, test pads TP303 / TP304 |

**Harness landings** (D14 style, wires soldered to pads): `NIX_LV` from the dekatron board (5V,
GND, SDA, SCL, GND, spare); 12 V in from `NIX_12V`; 12 V out to the module; HV in from the module;
encoder (4); RTC (4); ES100 (6).

**Tools:** schematics from `tools/gen_nixie_schematics.py` (reuses `tools/gen_schematics.py`'s
core); routing with FreeRouting (Specctra DSN/SES) instead of the dekatron board's
`route_pcb.py` (proposed, 2026-10-26).

**Schematic draft (2026-10-26):** `hardware/nixie/` (power, logic, tubes sheets), ERC clean.
Values marked `_open_` in the schematics and `bom.csv`: ES100 pull resistors (R305-R308): 1206
pads, values chosen at assembly from the kit or left unfitted, depending on what the ES100 carrier
already has (user, 2026-11-07); chosen 2026-11-19 (below, Time sources: ES100). Decided 2026-11-07: C101 (+5V bulk at the harness landing) 10 µF
16 V tantalum, the same part as C301 (user: "a reasonable one"); the encoder filter (above). Values carried over with their basis: 0.1 µF bypass and 10 µF module
bulk (as the dekatron board), 100 nF ADC reservoir and BAT54S clamp (as the dekatron ADC inputs).
Redrawn for the HV5622 drivers 2026-11-06 (tubes and logic sheets), ERC clean. Decimal-point series
resistors (R211-R262) 150k as a starting value (2026-11-06), chosen after the bench tube test
(2026-11-21).

**Parts list (2026-11-07):** `NIXIE_PARTS` in `tools/gen_nixie_schematics.py` gives the
manufacturer part numbers written into the schematics, `bom.csv` and the board's footprint fields:
the exact MPNs already ordered for the dekatron board wherever the Nixie part has the same value,
rating and footprint (0.1 µF bypass and ADC reservoirs, 10 µF tantalum, BAT54S, IPD50P04P4L-11, 12k 1 %), plus the
Nixie-only parts (HV5622PG-G, CD40109BNSRE4, RP2040-Zero, HHV-50FT-52-1M); the encoder filter's
0.01 µF is the dekatron board's 12063C103JAT2A (25 V X7R). Kit resistors stay
generic 1206 by value (R107/R108 and R314/R315 added 2026-11-11 from the kit; C104 is one more
0.1 µF than the seven ordered, from the dekatron leftovers). Still to pick at ordering: MMBT3904, MMSZ5243B, 3.3 µF and 10 µF 25 V X7R
1206. The 12k MRS25 anode resistors R210-R260 are `MRS25000C1202FRP00` (user's order,
2026-11-10; same resistor as the `FCT00` first guessed, different packaging suffix).

#### Cross-check against a published HV5622 design (2026-11-06)

Reference: axtar / HighVoltGlow **Nixie-Calculator** (https://github.com/axtar/Nixie-Calculator),
IN-12 driver and display boards Rev 2 (2025-06-09), controller Rev 2a, HV PSU Rev 2, firmware
`Firmware/Controller/main/DisplayDriver.hpp`. Six HV5622PG-G in PQFP-44 driving IN-12B tubes from an
ESP32; built and in use. Read from the published schematic PDFs, EasyEDA source projects and
firmware (MIT licence for the software); nothing copied. One hobby design: where it and a datasheet
disagree, the datasheet wins.

| Item | This board | Reference | Verdict |
|---|---|---|---|
| HV5622 pin map (PQFP-44) | `HV5622_OUT` in the generator | Same pin numbers and names on its symbol | **Matches** |
| POL, VDD, VSS | POL and VDD to `+12V_LOGIC`, VSS to GND | POL and VDD to +12V, VSS to GND | **Matches.** POL must stay high: BL low with POL low is "all on" (Table 3-2) |
| Chain, unused pins | DOUT → next DIN, last DOUT and NC pins open | Same | **Matches** |
| Bypass | 0.1 µF per HV5622, 10 µF on the rail (C305) | 100 nF per HV5622; 220 µF on the controller's 12 V | **Matches** |
| Level shifter | CD40109B, VCC 3V3, VDD 12 V, all enables to VCC | **Same part**, same wiring; VDD jumper 12 V / 5 V (5 V for its LED variant) | **Matches** |
| VDD protection | R309 + 13 V zener (24 V TVS on the input) | LTC4365 over/undervoltage cut-off on the 12 V input | Different method, same goal; no change |
| Dark during MCU reset | BL pulled down on both sides of U302 (R301, R310) | No pull on BLANK; firmware drives it high at start-up | **Ours stronger;** keep |
| Anode / DP wiring | 12k anode; DP cathode via 150k to its own output | 15k anode; DP via 82k to its own output | Same topology; values per tube (above) |
| Shift clock | ≤ 1 MHz (CD40109B propagation 300-600 ns, uncharacterized at 3.3 V) | 2 MHz SPI through the same CD40109B | **Keep ≤ 1 MHz.** Clock and data pass through different U302 channels: the HV5622 needs 25 ns setup and 10 ns hold before CLK falls; at 1 MHz there are 500 ns between the data change and the falling edge, more than any channel-to-channel skew within the datasheet's delay range. 2 MHz works on their board but has no datasheet margin |
| Clock phase | Data shifts on the falling CLK edge | SPI mode 1, MSB first (data set on the rising edge, sampled on the falling) | **Firmware note:** use the same phase |
| LE handling | (firmware not written) | LE idle high (latches transparent), low while shifting, high to commit | **Firmware note:** LE high = transparent, LE low = hold (Table 3-2). Prefer LE idle low with a pulse after each frame, so a register that is still shifting never shows |
| Start-up | BL held low by hardware | BL driven high before the first frame is shifted | **Firmware note:** shift a blank frame and latch it before releasing BL |
| **Dimming** | Not planned before this check | **PWM on BL**, 20 kHz, duty 40-255 of 255 | **Adopted** (user, 2026-11-06), at **500 Hz, duty 8-255** (user, 2026-11-28, measured: 20 kHz gives only 64-255): see Dimming above |
| HV output fusing | PTC on the module's 12 V input only | 40 mA fast fuse in series with the HV output | **Not adopted** (user, 2026-11-06): no fuse with a ≥ 300 V DC rating at this current; see No HV output fuse |
| HV setpoint | Trimmer set to 175 V and fixed | Own PSU: trimmer, or a fixed resistor for a fixed voltage | **Kept the trimmer**, glued (user, 2026-11-06) |
| Cathode clearance | `NCATH` rule _open_ | Board defaults: 0.2 mm (driver) and 0.15 mm (display); cathode tracks 0.41 mm (driver) and 0.64 mm (display); HV tracks 1.0-1.5 mm | Ours: `NCATH` 0.25 mm from the driver's own pad gap, `NHV` 1.25 mm (IPC B2; IN-14 pads 1.15 mm) (Clearance rules above) |

### Time sources

**Decision (user, 2026-10-26):** a battery-backed RTC and a WWVB receiver, both owned by the ESP32
(plan §3: the ESP32 owns the time source). The RTC carries the time between WWVB syncs.

**NTP added (user, 2026-11-30)** while WWVB reception in the enclosure is still open: the ESP32's
own Wi-Fi, a daily sync to the house network, WWVB kept as it is. No hardware change: the 5 V
budget below already allows for Wi-Fi transmit bursts. The radio is on only for the few seconds of
a sync, and never during a WWVB window, so it adds no 2.4 GHz transmitter or supply transients
next to the ES100 while it listens ([display firmware](../firmware/display/README.md#clock-and-time-sync)).

**WWVB dropped (user, 2026-12-02).** The ES100 is taken out of the display and out of the
firmware; NTP and the RTC are the time sources. In the enclosure it never decoded a frame, and the
tests below place the cause in noise from the display itself, not in the signal or the harness:

| Test (2026-11-29 to 2026-12-02, user) | Result |
|---|---|
| Nightly windows in the enclosure (01:00-04:00), backlight off, DS3231 32K / SQW off | No good frame |
| A night on a clean bench supply instead of the 12 V wall adapter | No good frame |
| Top cover with the Nixie board off, dekatron board moved away | No good frame |
| Module and antennas 20 cm outside the enclosure, same harness | **Received** (18:35 Pacific) |
| Module 5 cm from the enclosure, antennas at 45° to the front face (as built) | No good frame |
| 5 cm, one antenna parallel to the front face, the other orthogonal | **Received** |
| Inside the enclosure, that orientation, with and without the Nixie board | No good frame |

With both HV converters already off during a window, what still runs is the 5 V buck (TPS54302
with its unshielded 15 µH radial inductor on the dekatron board), the ESP32 module with its panel,
both RP2040s and the 12 V adapter. The sensitivity to antenna orientation points to one local
magnetic source; the buck inductor is the likely one but was not confirmed with a probe. Making it
work would mean a shielded inductor, a remote antenna on its own lead, or both, for a source the
daily NTP sync already covers.

What stays: the Nixie board's ES100 landing (GP4-GP7, R307 / R308 fitted) and its harness, unused.
The Nixie firmware holds `WWVB_EN` low, so a carrier plugged in later stays in shutdown. The
receiver kit is kept, not fitted. The ES100 notes below are kept as the record of the design.

**Optional modules on harnesses (user, 2026-10-26).** Both are add-ons on their own boards, not
parts of the Nixie board; the display works without them. Each module already has header pins
fitted, so the harness wires are soldered directly to the Nixie board and end in single-pin
female jacks on the module headers, each wire with a printed label naming its signal.

* One harness per module: the RTC's carries 3.3 V, GND and the main bus SDA/SCL; the ES100's
  carries 3.3 V, GND, its private SDA/SCL, EN and IRQ-. The harnesses carry only 3.3 V and 3.3 V
  logic, so a misplaced jack cannot put 5 V or 12 V on a module.
* Jacks go on by the module's silk-screen signal names, never by position (as for the display
  harness). Header pin order of each module _open_ until read off the boards.
* Pull-ups and pull-downs sit on the Nixie board, so an unplugged module leaves defined levels:
  ES100 EN pulled down (shutdown), IRQ- and private-bus pull-ups (unless the carrier has them;
  to be checked). Values _open_.
* Harness length and routing _open_ (Phase 4): short, apart from HV wiring and clear of the
  antenna rods. Supply pair bundled side by side with the rest, not twisted (user, 2026-11-23:
  reception runs with both converters off, so the data sheet's p. 25 advice of twisted supply
  wires is held in reserve; twist them if reception is poor).
* The Nixie RP2040 detected the ES100 by its device ID (register 0x0D = 0x10) and reported
  "no receiver" when it was absent (firmware 0.1; removed in 0.2 with WWVB).

* **RTC: ZS-042 module (DS3231),** the user's part, run with RTClib's `RTC_DS3231` in an earlier
  sketch. On the main I2C bus, through its harness from the Nixie board. Open, pending the DS3231
  datasheet (not yet in `docs/datasheets/`): address, accuracy, supply range. The user's module
  (measured 2026-11-19, [log](../characterization/nixie/2026-11-19_zs042_rtc.md)): header SCL,
  SDA, VCC, GND. On board 1 (2026-11-28, bring-up firmware `rtc`): answers at **0x68** (measured),
  kept time through a ≈ 2 min power-down on its LIR2032.
  * **I2C pull-ups:** 4.7 kΩ on SDA and SCL to its VCC (two 3-resistor SMD arrays). **Kept**
    (user, 2026-11-19), counted in parallel with the dekatron board's 4.7 kΩ pair: ≈ 2.35 kΩ,
    ≈ 1.4 mA sink at 3.3 V, within the I2C 3 mA (UM10204). The DS3231's own sink rating is _open_
    (datasheet).
  * **Coin cell:** the module's charging path (diode + resistor from VCC) is present and kept;
    the cell is an **LIR2032** (rechargeable; user, 2026-11-19). The charge voltage it reaches
    from a 3.3 V VCC and the DS3231 VBAT range are _open_ (datasheets).
* **WWVB: EverSet ES100-MOD** (dropped 2026-12-02, above; kept as the design record) on Universal Solder's carrier board, with two 60 × 10 mm ferrite
  antennas and a 90° holder (the user's kit, verified over I2C). From the ES100 data sheet v0.97
  (`docs/datasheets/es100/`, local copy, not redistributed):
  * Supply 2.0-3.6 V (abs max 3.6 V): the 3.3 V rail. Receive 8 mA, processing 28 mA, idle
    2.5 mA, shutdown 0.1 µA (typ).
  * I2C target at **0x32**, ≤ 400 kHz; device ID register 0x0D reads 0x10. Plus **EN** (low =
    shutdown) and **IRQ-** (active-low, data ready). Digital pins float in shutdown: EN needs a
    pull-down (receiver off while the host is in reset) and IRQ- a pull-up.
  * **Carrier pulls (measured 2026-11-19, [log](../characterization/nixie/2026-11-19_es100_carrier.md)):**
    10 kΩ I2C pull-ups on SDA and SCL; IRQ- and EN 5 MΩ and 15 MΩ, effectively unpulled.
    **Chosen (user, 2026-11-19):** R305/R306 not fitted (the carrier's 10k pair is the bus's only
    pull-up; private bus run at 100 kHz, where 10k allows ≈ 118 pF for the 1000 ns rise time of
    UM10204); R307 (IRQ- up) and R308 (EN down) **10k** from the kit.
  * **Dedicated I2C bus:** "The ES100 should be placed on a dedicated serial interface so that
    reception is not compromised by serial interface traffic directed at another device." So it
    does not go on the main bus. **Decided (user, 2026-10-26):** the Nixie RP2040 hosts it on its
    second I2C controller (the first is the main-bus target), with EN and IRQ- on GPIOs, through
    its harness. The RP2040 timestamps the IRQ- edge (the second boundary); the ESP32 reads the
    result from the Nixie controller's status. This also leaves the display module's IO19, IO23
    and IO35 free.
  * Reception: full 1-minute frame ≈ 134 s; tracking ≈ 24.5 s, corrects the second only, needs
    the clock within ±4 s and the start written at second :55. With the RTC holding time, routine
    syncs can be tracking receptions.
  * Interference (data sheet p. 25): avoid wire-wound inductors carrying time-varying current,
    and clocks or periodic operations with a 60 kHz harmonic; antennas as far as possible from
    anything active during reception; twisted supply wires. AN-005: the two antennas orthogonal
    and parallel to the floor, so one is always within 3 dB of best.
  * **Reception windows (decided, user, 2026-11-22):** only in the middle of the night, when
    reception is best, with both HV converters off (dekatron `HV_EN` low, the Nixie board's 12 V
    switch open), tubes dark, shift-register and I2C traffic paused; the ESP32 schedules them.
    That is what keeps the converters from interfering. Placement: the ES100 carrier is on the
    enclosure's base plate with the dekatron board, the ZS-042 and the Nixie HV module (user,
    2026-11-22; [enclosure](../enclosure/README.md)), antennas as far from L102 and the Nixie PSU
    as the plate allows.

## Harness tables

_Defined in Phase 1A/2._ Every connector: pin, signal name, voltage, direction, keying.
