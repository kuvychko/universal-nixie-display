# universal-nixie-display

**Mathematics in motion, with Nixies and a dekatron.** Universal Nixie Display is an open-source
desktop clock and interactive mathematical playground, built with six IN-14 Nixies, an A101
dekatron, a 2.8" ESP32 touchscreen and a rotary encoder, in a matte PLA enclosure. Thirteen built-in
mathematical demonstrations combine glowing digits, a moving discharge and graphical
explanations, from prime numbers to deterministic chaos and optimization. The display can also be driven by a
computer, Raspberry Pi or experiment over USB, with a small SCPI-style command set.

**Companion site:** [kuvychko.github.io/universal-nixie-display](https://kuvychko.github.io/universal-nixie-display/)
· [Mathematics in motion](https://kuvychko.github.io/universal-nixie-display/mathematics/)
· [The clock & display](https://kuvychko.github.io/universal-nixie-display/display/)
· [How a dekatron counts](https://kuvychko.github.io/universal-nixie-display/how-it-works/dekatron/) (interactive)

## The finished display

<img src="website/assets/display-hero.jpg" alt="The display in its clock mode: six IN-14 Nixies on top of the black printed enclosure showing 19 35 43, the A101 dekatron end-on in its housing at the right of the row with its glow lit, and on the front the touchscreen showing the time, Friday 2026-12-11, the last NTP sync and the RTC's temperature and drift, with the knob to its right" width="640">

*The display in its clock mode, 2026-12-11: the Nixies show the time, the dekatron's glow steps
one cathode a second (one turn every ten seconds), and the touchscreen gives the date, the last
network sync and the RTC's measured drift.*

<a href="https://youtube.com/shorts/MowrdO3rhWQ"><img src="website/assets/display-video-still.jpg" alt="Still from the video: the finished display in its logistic-map mode, six lit IN-14s showing 357507, the A101's glow on the ring at the right, the cobweb diagram at r = 3.57 on the touchscreen; title card: Universal Nixie Display, Mathematics in motion" height="400"></a>

*A short video walk-through of the finished display: [watch on YouTube](https://youtube.com/shorts/MowrdO3rhWQ).*

It runs the [display firmware](firmware/display/README.md) v0.9 on the ESP32 touchscreen, which
drives the Nixie and dekatron controllers over I2C. Built in: a clock on the DS3231, and thirteen
demonstrations (Collatz, primes, Kaprekar's routine in bases 2-10, Monte Carlo π, the logistic
map, the digits of π and e, a pendulum, a double pendulum, number bases, the simplex method,
simulated annealing and the travelling salesman), each using the
Nixies, the dekatron and the screen together. Knob and touch control, a speed setting per mode,
sleep when idle, dark night hours, and [SCPI commands](docs/host_interface.md) over USB. The
time comes from a daily network (NTP) sync and a battery-backed clock. Each demonstration, with its mathematics and what
to try: [Mathematics in motion](https://kuvychko.github.io/universal-nixie-display/mathematics/).

<img src="website/assets/display-open-no-wwvb.jpg" alt="The display open and running, from above: the top panel turned over at the left with the Nixie board underneath, the six IN-14s and the A101 lit; the dekatron board on its mount on the base plate at the right, and the touchscreen and knob in the front panel along the bottom" height="300"> <img src="website/assets/nixie-board-tubes-lit.jpg" alt="The Nixie board on the bench before it went into the enclosure, the six IN-14s lit showing 1 2 3 4 5 6" height="300">

*Open for service and running, with the WWVB receiver gone from the base plate (2026-12-03), and
the Nixie board on the bench before it went in (2026-11-28). How it
went together, step by step, with more photos:
[Build and investigate](https://kuvychko.github.io/universal-nixie-display/build/#assembling-the-display).*

## Architecture

```mermaid
flowchart LR
    host(["Computer, Raspberry Pi<br/>or experiment (optional)"])
    adapter(["12 V DC adapter"])
    subgraph front["Front panel"]
        cyd["<b>ESP32 touchscreen</b> (CYD)<br/>modes, UI, time, host commands<br/>the only I2C master"]
        enc["Rotary encoder"]
    end
    subgraph base["Base plate"]
        dek["<b>Dekatron controller/PSU</b><br/>RP2040-Zero, ≈450 V converter,<br/>guide drivers, index sense, 5 V buck"]
        hv["Nixie HV module<br/>(purchased, ≈170-180 V)"]
        rtc["DS3231 RTC<br/>(ZS-042, backup cell)"]
    end
    subgraph top["Top panel"]
        nix["<b>Nixie controller/mount</b><br/>RP2040-Zero, 3 × HV5622,<br/>12 V switch, HV monitor"]
        tubes["6 × IN-14 Nixie"]
        a101["A101 dekatron"]
    end
    host <-->|USB serial, SCPI| cyd
    adapter -->|12 V| dek
    dek -->|5 V| cyd
    dek -->|"5 V, 12 V"| nix
    nix -->|switched 12 V| hv
    hv -->|HV| nix
    nix --> tubes
    dek -->|anode, guides, index| a101
    cyd -.-|main I2C| dek
    dek -.-|main I2C| nix
    nix -.-|main I2C| rtc
    enc --> nix
```

*Solid lines: power and drive. Dotted: I2C. The main bus runs from the ESP32 through the dekatron
board's harness to the Nixie board and the RTC. HV never shares a connector with I2C.*

The ESP32 owns *what* is displayed; the RP2040 controllers own time-sensitive sequences and
hardware state, and never decide content. By design the HV is off and the tubes dark while any
MCU is in reset or being flashed. See [docs/architecture.md](docs/architecture.md).

| Component | Role | Source |
|---|---|---|
| ESP32-2432S028R ("CYD"), 2.8" ILI9341 touchscreen | Runs the display: modes, menus, touch, time keeping, USB host commands; I2C master | Purchased |
| Dekatron controller/PSU | Generates the A101's ≈450 V and bias supplies, drives its guides, senses the index cathode; 5 V for the whole display | Custom PCB ([hardware/dekatron/](hardware/dekatron/)), fabricated by PCBWay |
| Nixie controller/mount | Holds the six tubes; three HV5622 shift registers drive every digit and decimal point; switches the HV module's 12 V and monitors its output; reads the encoder | Custom PCB ([hardware/nixie/](hardware/nixie/)), fabricated by PCBWay |
| Nixie HV module | ≈170-180 V for the IN-14 anodes | Purchased ([bench log](characterization/nixie/2026-11-01_hv_module.md)) |
| 6 × IN-14, 1 × A101 | The tubes; the A101 in a printed socket housing and shroud | Purchased; the A101's PL30-2p socket was already on hand (it is rare) |
| DS3231 RTC (ZS-042) | Time across power-off | Purchased module |
| PEC11R rotary encoder | Turn and push, read by the Nixie board | Purchased |
| Enclosure | Base plate, board mount, front, back and top panels | Printed matte PLA ([enclosure/](enclosure/README.md)) |

## Status

**The display is assembled and running (2026-11-28).** The Nixie board is built: all six IN-14s
light every digit and both points, it held full load with no fault, and it starts dark
([assembly log](characterization/nixie/2026-11-19_assembly_log.md)). In the enclosure the ESP32
display drives both controllers over I2C; [display firmware](firmware/display/README.md) v0.9
runs the clock and its thirteen demonstrations with no bus errors. The dekatron controller/PSU is as
it was after its one-hour soak at 2000 steps/s without a count error
([soak](characterization/dekatron/2026-11-15_overlap_soak.md)); its step-rate limits are in the
[logs](characterization/dekatron/2026-11-12_speed_sweep.md)
([2026-11-15](characterization/dekatron/2026-11-15_speed_sweep.md)).

Since display firmware v0.6 the clock also syncs daily over the house Wi-Fi (NTP, first sync
2026-11-30), which measures the RTC's drift. The WWVB receiver (ES100) was dropped on
2026-12-02: it never received inside the enclosure, though it did 20 cm outside it, so NTP
and the RTC are the time sources ([tests and decision](docs/hardware.md#time-sources)).

Still open: the rest of Gate 5 in the enclosure (harness continuity, the HV checks with the final
routing); both
controllers counting two boots for one power-up, cause not established; and the Nixie HV
module's trimmer, to be glued. The planning baseline is
[docs/project_plan.md](docs/project_plan.md); design decisions and open items are in
[docs/hardware.md](docs/hardware.md), results in [docs/bringup.md](docs/bringup.md).

| Phase | Deliverable | State |
|---|---|---|
| 1A | Dekatron board architecture and power budget for 12 VDC input | Done |
| 1B | Hierarchical schematics and simulation evidence | Done (open simulation items in `docs/hardware.md`) |
| 1C | Dekatron controller/PSU PCB, BOM, fab files | Done: boards and parts received 2026-10-15/16 |
| 1D | Sectional bring-up and standalone firmware | **In progress:** board 1 brought up (steps 1-3), step-rate limits measured (3a); motion, index check and a one-hour soak with HV (step 4); driven over I2C by the display since 2026-11-28; the remaining step 5 tests open |
| 2 | Nixie PSU qualification and six-tube controller/mount | **Built:** board 1 assembled, tubes fitted and Gate 4 passed (2026-11-28); in the enclosure, Gate 5 partly done |
| 3 | ESP32 UI, encoder, I2C master, USB host commands | **In progress:** display firmware v0.9 in the assembled display (clock, thirteen demonstrations, knob and touch, sleep, SCPI, network time); WWVB dropped 2026-12-02 |
| 4 | Enclosure | **Assembled** (2026-11-28): base plate, board mount, front, back and top panels printed and fitted, the parts still in design; the tilt base dropped (user, 2026-11-28) |
| 5 | Rev A release | Not started |

## The boards

### Dekatron controller/PSU at a glance

Readable without KiCad. Board as fabricated (commit f4fd414, ordered 2026-10-09); the schematic
title block still reads "Rev A draft". Board 1 runs the A101 in the assembled display, its HV at
the setpoint under load after reworks to the current sense and switching frequency. Bring-up is
not complete: homing characterization and some firmware checks are open (Phase 1D,
[docs/bringup.md](docs/bringup.md)).

| What | File |
|---|---|
| Schematic (PDF, 4 sheets) | [hardware/dekatron/docs/dekatron-schematic.pdf](hardware/dekatron/docs/dekatron-schematic.pdf) |
| Board renders | [top](hardware/dekatron/docs/dekatron-pcb-top.png), [bottom](hardware/dekatron/docs/dekatron-pcb-bottom.png) |
| Bill of materials | [hardware/dekatron/bom.csv](hardware/dekatron/bom.csv) |
| Assembly checklist | [hardware/dekatron/assembly.md](hardware/dekatron/assembly.md) |
| Gerbers and drill files | [hardware/dekatron/fab/](hardware/dekatron/fab/README.md) |
| Bring-up results | [docs/bringup.md](docs/bringup.md) |

<img src="hardware/dekatron/docs/dekatron-pcb-top.png" alt="3D render of the dekatron controller/PSU board, top side" height="300"> <img src="website/assets/dekatron-board-assembled.jpg" alt="The assembled board 1, top side, in the same orientation: RP2040-Zero soldered in at the lower left, the five red film capacitors of the HV stage at the right, and a yellow 470 pF disc capacitor added beside U106" height="300">

*Render and board 1 as assembled by hand (2026-10-27). The yellow disc capacitor beside U106 is a
bring-up rework: 470 pF at the converter's current-sense pin.*

### Nixie controller/mount at a glance

Six IN-14s, three HV5622 drivers and an RP2040 on one 164 x 53 mm board, fabricated by PCBWay
(ordered 2026-11-11, received 2026-11-17). Board 1 was assembled from 2026-11-19 and runs in the display: every digit
and decimal point lights on all six tubes, it held full load with no fault, and it starts dark.
The enclosure wiring checks (Gate 5) are partly done
([assembly log](characterization/nixie/2026-11-19_assembly_log.md)).

| What | File |
|---|---|
| Schematic (PDF, 3 sheets) | [hardware/nixie/docs/nixie-schematic.pdf](hardware/nixie/docs/nixie-schematic.pdf) |
| Board renders | [top](hardware/nixie/docs/nixie-pcb-top.png), [bottom](hardware/nixie/docs/nixie-pcb-bottom.png) |
| Bill of materials | [hardware/nixie/bom.csv](hardware/nixie/bom.csv) |
| Assembly checklist | [hardware/nixie/assembly.md](hardware/nixie/assembly.md) |
| Gerbers and drill files | [hardware/nixie/fab/](hardware/nixie/fab/README.md) |
| Assembly log, board 1 | [characterization/nixie/2026-11-19_assembly_log.md](characterization/nixie/2026-11-19_assembly_log.md) |

<img src="hardware/nixie/docs/nixie-pcb-top.png" alt="3D render of the Nixie controller/mount board, top side: six IN-14 sockets in a row along the top edge, three HV5622 drivers between them, the RP2040 module footprint at the right and the harness and I2C connectors along the bottom edge" width="600">

<img src="website/assets/nixie-board-side-a.jpg" alt="Board 1 as built, component side, on the bench: the three HV5622 drivers, the RP2040-Zero at the right with its USB cable, temporary red and black leads, and the six tubes soldered to the other side showing as dark shapes behind the board" width="600">

*Render and board 1 as built (2026-11-28), component side. The tubes are soldered to the other
side, so they stand on top of the enclosure while the board hangs underneath the top panel.*

## How it got here

The dekatron came first, on a bench fixture and then on its own board; the Nixie board and the
enclosure followed ([Build and investigate](https://kuvychko.github.io/universal-nixie-display/build/) on the
companion site has the whole story in photographs).

### The dekatron on the bench

The first tube to run is the A101, on a bench fixture: a printed housing for its socket, a shroud
over the tube, and a white clamshell around a perf board with a resistor divider and two step
buttons ([bench test](docs/bringup.md#optional-a101-bench-test)). It strikes, holds its glow and
steps reliably in both directions; the video shows it stepping from a 400 V supply.

<img src="website/assets/dekatron-bench-lit-closeup.jpg" alt="The lit A101 from above: the orange glow near the edge of the ring, the tube in its black socket housing, and the colour-coded wires running to the white clamshell" height="300"> <a href="https://youtube.com/shorts/yVVf5zhSL-M"><img src="website/assets/dekatron-video-still.jpg" alt="Still from the video: the A101 in its shroud, lit, the orange glow on one cathode at the left of the ring" height="300"></a>

*The bench fixture running from a 400 V supply (2026-10-20), and a still from the
[video](https://youtube.com/shorts/yVVf5zhSL-M) of the tube stepping (2026-10-19).*

The socket housing and shroud are not just for the bench: they go into the finished display as
they are, with the dekatron held horizontally, its end facing the viewer. The M3 inserts in the
housing's side faces are its mounting points in the enclosure. Print files and hardware are in
[enclosure/](enclosure/README.md#dekatron-bench-test-a101-bench-test-fixture).

### The dekatron on its own board

On 2026-10-25 the A101 ran from the first assembled controller/PSU board: the board's own HV
converter, bias supplies and guide drivers, with the RP2040 stepping the glow and counting its
passes over the index cathode. The video shows a demo loop: glow held still, slow rotation both
ways, speeding up to 200 steps/s, and a back-and-forth swing
([`tools/dekatron_demo.py`](tools/dekatron_demo.py), on the
[bring-up firmware](firmware/dekatron-bringup/README.md)). Stepping runs of up to 200 steps/s
in both directions counted every index pass exactly. With the tube lit the converter first held
only about 415 V of its 451 V setpoint; noise at the current-sense pin was ending its cycles
early. Since 2026-10-26, after three small reworks with kit parts, it regulates at the setpoint
with the tube lit ([assembly log](characterization/dekatron/2026-10-24_assembly_log.md)).

<a href="https://youtu.be/51U_WKXrzoA"><img src="website/assets/dekatron-board-video-still.jpg" alt="Still from the video: the assembled controller/PSU board on a blue mat with scope probes attached, wired to the A101 in its socket housing, the glow lit; two bare boards lie alongside" height="300"></a>

*The first controller/PSU board driving the A101
([video](https://youtu.be/51U_WKXrzoA), 2026-10-25).*

## Documentation

| Document | Contents |
|---|---|
| [docs/project_plan.md](docs/project_plan.md) | Planning baseline: scope, decisions, phases and acceptance gates |
| [docs/architecture.md](docs/architecture.md) | Power distribution, board boundaries, ownership |
| [docs/hardware.md](docs/hardware.md) | Electrical design, open decisions, harness tables |
| [docs/i2c_protocol.md](docs/i2c_protocol.md) | Versioned controller command/status contracts |
| [docs/host_interface.md](docs/host_interface.md) | USB serial / SCPI-style host contract |
| [docs/bringup.md](docs/bringup.md) | Module bring-up procedures and acceptance results |
| [docs/development.md](docs/development.md) | Toolchains, KiCad workflow, generated-file policy |
| [docs/references.md](docs/references.md) | Datasheets, source designs, attribution and reuse terms |
| [docs/companion_site.md](docs/companion_site.md) | Plan for the companion website (`website/`); the published site is [here](https://kuvychko.github.io/universal-nixie-display/) |
| [docs/rebranding.md](docs/rebranding.md) | The site's repositioning as a clock and mathematics in motion (2026-11-28) |

## Repository layout

| Path | Contents |
|---|---|
| `hardware/dekatron/` | Dekatron controller/PSU KiCad project; `simulation/` holds supply and drive/sense models |
| `hardware/nixie/` | Nixie controller/mount KiCad project; board 1 built (2026-11-28) |
| `hardware/power/` | Placeholder (empty): the purchased Nixie HV module's bench results are in `characterization/nixie/`, the power harness in [docs/hardware.md](docs/hardware.md) |
| `hardware/lib/` | Shared symbols and footprints (planned; the dekatron board's own library is in `hardware/dekatron/lib/`) |
| `firmware/display/` | ESP32 main application, PlatformIO: [modes, controls and commands](firmware/display/README.md), v0.9 (Phase 3) |
| `firmware/dekatron/` | RP2040 dekatron controller and standalone diagnostics: [spec and build](firmware/dekatron/README.md), v0.2 (Phase 1D) |
| `firmware/dekatron-bringup/` | Dekatron board bring-up firmware: HV enable, guide drive, status over USB serial |
| `firmware/nixie/` | RP2040 Nixie controller: [spec and build](firmware/nixie/README.md), v0.1 (Phase 2) |
| `firmware/nixie-bringup/` | Nixie board bring-up firmware |
| `firmware/common/` | Shared protocol definitions: [`dekatron_protocol.h`](firmware/common/dekatron_protocol.h), [`nixie_protocol.h`](firmware/common/nixie_protocol.h) |
| `enclosure/` | Printed parts, one folder per assembly (SOLIDWORKS source, STEP, 3MF); index and print settings in its README |
| `tools/` | KiCad generators (schematic, placement, routing, silkscreen), the site checker, and the [TFT renderer](tools/tft_render/README.md) that draws the site's demo animations from the display firmware's own code; dekatron bring-up, demo and test scripts (`hv_bringup.py`, `dekatron_demo.py`, `dekatron_soak.py`, `display_i2c_test.py`), scope photo tool |
| `characterization/` | Dated measurements: dekatron board 1 assembly log, step-rate sweeps and soak; Nixie HV module bench log, tube bench test, RTC and ES100 checks, Nixie board 1 assembly log |
| `tests/` | Host protocol/formatting tests, hardware test scripts (planned) |
| `website/` | Companion site source (MkDocs Material; `mkdocs.yml` at the root) |

## Safety: read this first

> [!WARNING]
> **This project uses dangerous voltages.** The dekatron runs from about 450 V DC and the Nixies
> from about 170-180 V DC. A shock at these voltages can cause serious injury or death, and
> capacitors can hold a charge after the power is off. If you build, test or copy anything here,
> you do so **entirely at your own risk**. Work on it only if you understand high-voltage
> circuits and know what you are doing. The designs and documents are provided as is, without
> warranty of any kind (see [LICENSE](LICENSE)).

The **A101 bench test** ([docs/bringup.md](docs/bringup.md#optional-a101-bench-test);
[video](https://youtube.com/shorts/yVVf5zhSL-M)) is the most
exposed part of the project: open wiring on a perf board, the anode at up to 450 V and every other
wire at 50-106 V, none of them at ground. If you try it:

* **One hand.** While anything is powered, keep one hand away from the circuit, for example in a
  pocket. Operate buttons by their insulated caps.
* **Limit the current.** Use a bench supply with an adjustable current limit, set to a few
  milliamps (2-3 mA for the bench test).
* **Power off to touch.** Make and change connections only with the supply off and its output
  discharged; measure before you touch anything.
* **Rated equipment.** Use meters, probes and leads rated for the voltage. Clip leads on before
  powering up rather than holding probes on live nodes.
* **Not alone, not tired.** Work with someone nearby, and stop when you are not concentrating.

On the boards, discharge paths, clearances and probe ratings are design requirements, not
afterthoughts (project plan §4). Printed plastic parts keep fingers away; they are not
high-voltage insulation.

## Acknowledgements

Both custom boards in the display, the dekatron controller/PSU and the Nixie controller/mount,
were made by [PCBWay](https://www.pcbway.com/), who sponsored their fabrication, and both now run
in the finished display. Ordering was easy and smooth: upload the Gerber zip from
[`hardware/dekatron/fab/`](hardware/dekatron/fab/), pick the options and go. What stands out is
how much information their website gives, from exactly what you are ordering to where your order
is in production. There is even a full walk-through of how a board is made, step by step:
[PCB manufacturing process](https://www.pcbway.com/pcb-service.html). Beyond bare boards they
also make SMD stencils and offer assembly, CNC machining and 3D printing.

The dekatron boards' Gerbers went up on the evening of 2026-10-08 and the five boards were on the
bench on 2026-10-15, a week later. They came sealed in bubble wrap with a silica-gel desiccant pack, and the
label lists the order, the uploaded file, size, layer count, thickness and quantity. The edges are
milled clean: no break-away tab remnants to file, so the boards were ready to use straight out of
the bag.

The Nixie controller/mount boards followed the same way: ordered on 2026-11-11 from
[`hardware/nixie/fab/`](hardware/nixie/fab/) and received on 2026-11-17, six days from order to
delivery, shipping included. Assembly started two days later, and board 1 carries the six IN-14s
on top of the finished display.

Thank you, PCBWay, for supporting an open-source hardware project!

<img src="website/assets/nixie-pcbs.jpg" alt="Two bare Nixie controller/mount boards: the component side above and the tube side, with its six IN-14 footprints, below" width="640">

*The Nixie boards as received, 2026-11-19: component side (top) and tube side (bottom).*

<img src="website/assets/dekatron-pcbs-packaged.jpg" alt="The dekatron boards as delivered: sealed in bubble wrap with a silica-gel desiccant pack and PCBWay's order labels (QR code blurred)" height="380"> <img src="website/assets/dekatron-pcbs.jpg" alt="The five bare dekatron controller/PSU boards: four top side up and one bottom side up, with clean milled edges" height="380">

## Licence

Hardware, enclosure, documentation and the companion site's content: CERN-OHL-P v2. Firmware,
tools, tests and the site's JavaScript: MIT. See [LICENSE](LICENSE).
