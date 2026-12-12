# Build and investigate

The design is open: hardware under CERN-OHL-P v2, firmware and tools under MIT. Everything lives
in the [project repository](https://github.com/kuvychko/universal-nixie-display). This site explains; the repository documents.

| Where | What |
|---|---|
| [Project plan](https://github.com/kuvychko/universal-nixie-display/blob/main/docs/project_plan.md) | Scope, phases and acceptance gates |
| [Architecture](https://github.com/kuvychko/universal-nixie-display/blob/main/docs/architecture.md) | Power distribution, boards and who owns what |
| [Hardware design](https://github.com/kuvychko/universal-nixie-display/blob/main/docs/hardware.md) | Electrical design, decisions and their sources |
| [Bring-up and bench results](https://github.com/kuvychko/universal-nixie-display/blob/main/docs/bringup.md) | Test procedures and measurements, including the A101 bench test |
| [Dekatron board](https://github.com/kuvychko/universal-nixie-display/tree/main/hardware/dekatron) | KiCad project, simulations and fabrication files |
| [Dekatron schematic (PDF)](https://github.com/kuvychko/universal-nixie-display/blob/main/hardware/dekatron/docs/dekatron-schematic.pdf) and board renders ([top](https://github.com/kuvychko/universal-nixie-display/blob/main/hardware/dekatron/docs/dekatron-pcb-top.png), [bottom](https://github.com/kuvychko/universal-nixie-display/blob/main/hardware/dekatron/docs/dekatron-pcb-bottom.png)) | The board as fabricated, readable without KiCad. Board 1 is brought up and soaked, and runs in the display; the last bring-up tests are open (below) |
| [Bill of materials](https://github.com/kuvychko/universal-nixie-display/blob/main/hardware/dekatron/bom.csv) and [assembly checklist](https://github.com/kuvychko/universal-nixie-display/blob/main/hardware/dekatron/assembly.md) | Parts, and the order the board is built and tested in, section by section |
| [Nixie board](https://github.com/kuvychko/universal-nixie-display/tree/main/hardware/nixie) | KiCad project, simulations and fabrication files |
| [Nixie schematic (PDF)](https://github.com/kuvychko/universal-nixie-display/blob/main/hardware/nixie/docs/nixie-schematic.pdf) and board renders ([top](https://github.com/kuvychko/universal-nixie-display/blob/main/hardware/nixie/docs/nixie-pcb-top.png), [bottom](https://github.com/kuvychko/universal-nixie-display/blob/main/hardware/nixie/docs/nixie-pcb-bottom.png)) | The board as fabricated. Board 1 is built and passed its bench tests; it runs in the display |
| [Bill of materials](https://github.com/kuvychko/universal-nixie-display/blob/main/hardware/nixie/bom.csv) and [assembly checklist](https://github.com/kuvychko/universal-nixie-display/blob/main/hardware/nixie/assembly.md) | Parts, and the order the Nixie board is built and tested in |
| [Enclosure](https://github.com/kuvychko/universal-nixie-display/tree/main/enclosure) | Printed parts and print settings |

!!! warning "The A101 socket is rare"
    A101 dekatrons are easy to find, on eBay for reasonable money, but their original socket
    (PL30-2p, ПЛ30-2п) is not: this build uses one already on hand, and none could be found for
    sale. To reproduce the display, plan on a different or custom socket. It must keep the tube's
    pinout and keep the anode wire well away from the others; the printed socket housing would
    need redesigning to match. A promising route, not yet tried here, is a
    [3D-printable PL30-2p socket](https://www.printables.com/model/1337925-dekatron-nixie-tube-socket-pl30-2p-for-a-101-a-102) on Printables; if it is printed, the anode pin's
    clearance to its neighbours should come from air gap and rated wire, not from the plastic.

## The A101 bench fixture

The tube was first tested on a bench circuit before the controller board existed (see
[How a dekatron counts](how-it-works/dekatron.md#the-circuit-on-the-bench)). The fixture is three
printed parts: a white clamshell around the perf board with the resistor divider and the two
step buttons, a black housing that holds the A101's socket, and a shroud over the tube. The shroud
covers the pins even if the tube is partly pulled out of its socket, and gives the fixture one
colour, smooth lines and no visible hardware. The tube itself dissipates very little power (about
42 mW on the bench: 147 V at 288 µA), so ordinary PLA is fine. The parts are held together with
brass threaded inserts and M2/M3 machine screws; the print files and hardware list are in the
[enclosure folder](https://github.com/kuvychko/universal-nixie-display/tree/main/enclosure#dekatron-bench-test-a101-bench-test-fixture).

The socket housing and shroud are not just for the bench: they go into the finished display as
they are, with the dekatron held horizontally, its end facing the viewer. Only the clamshell
stays on the bench.

![The assembled A101 bench fixture: the tube in its black socket housing and shroud, wired to the white clamshell with two pushbuttons on top, and the red and black HV leads](assets/dekatron-bench-test.jpg)

*The assembled bench fixture, photographed 2026-10-18 (tube unlit).*

![The bench fixture running: the A101 lit in its socket housing, orange glow inside the glass, in front of the high-voltage bench supply that powers it, with the white clamshell and its two pushbuttons in the foreground](assets/dekatron-bench-lit-overview.jpg)

*Running, in front of the high-voltage bench supply that feeds it 400 V. Photographed 2026-10-20.*

![The lit A101 from above: the orange glow near the edge of the ring, the tube in its black socket housing, and the colour-coded wires running to the white clamshell](assets/dekatron-bench-lit-closeup.jpg){ width="480" }

*The same, from above.*

![The fixture taken apart: socket housing with its brass inserts, the PL30-2p socket with its wiring, the A101 tube, the shroud, and the opened clamshell showing the perf board with its resistors and pushbuttons](assets/dekatron-bench-test-exploded.jpg)

*Taken apart, left to right: socket housing, PL30-2p socket, A101, shroud, and the clamshell
opened to show the perf board.*

![The tube seated in its socket on the housing, the socket's metal bracket held by two screws, with the shroud set beside it](assets/dekatron-bench-test-no-shroud.jpg)

*Shroud off: the socket's bracket is screwed to the housing, and the shroud fits over the tube.*

!!! danger "High voltage, at your own risk"
    The display generates about 450 V for the dekatron and about 170-180 V for the Nixies, which
    can cause serious injury or death. Anything you build from this project is at your own risk.
    Read the [safety notes](safety.md), and the precautions in the build documents, before building
    or probing anything.

!!! info "Status"
    The display is assembled and running (2026-11-28): both controller boards, the six IN-14s, the
    A101 and the ESP32 touchscreen, in the printed enclosure, under display firmware v0.9. Still
    open: the rest of the enclosure wiring checks, and a build guide,
    which will follow a fully tested instrument. The dekatron board's bring-up is below; the
    [assembly](#assembling-the-display) comes after it.

    | Part | Shown so far | Still open |
    |---|---|---|
    | Dekatron controller/PSU | Brought up section by section; step-rate limits measured; an hour at 2,000 steps/s without a count error; driven by the display over I2C | The remaining bring-up tests (step 5) |
    | Nixie controller/mount | All six tubes light every digit and both points; full load with no fault; starts dark | Glue the HV module's trimmer |
    | Display (ESP32) | Clock and thirteen demonstrations; knob, touch and USB control; sleep and night hours; network time | — (WWVB dropped: it never received in the enclosure) |
    | Enclosure | Printed, assembled and running | Harness continuity, and the HV checks with the final wiring |

    It is a working instrument, not yet a qualified, reproducible design: that is the Rev A release,
    not started. Details: the [README's status](https://github.com/kuvychko/universal-nixie-display/blob/main/README.md#status).

[![Still from the video: the assembled controller/PSU board on a blue mat with scope probes attached, wired to the A101 in its socket housing, the glow lit; two bare boards lie alongside](assets/dekatron-board-video-still.jpg){ width="480" }](https://youtu.be/51U_WKXrzoA)

*The first controller/PSU board driving the A101 through a demo loop: still, slow both ways,
up to 200 steps/s, and a swing ([watch on YouTube](https://youtu.be/51U_WKXrzoA), 2026-10-25).*

![KiCad 3D render of the dekatron controller/PSU board, top side, with the RP2040-Zero shown only as its castellated pads](assets/dekatron-board-render.jpg){ width="360" }
![The assembled board 1, top side, in the same orientation: RP2040-Zero soldered in at the lower left, the five red film capacitors of the HV stage at the right, a yellow 470 pF disc capacitor added beside U106, wire links fitted and leads soldered to J101, J201 and J202](assets/dekatron-board-assembled.jpg){ width="360" }

*The design and the result: the KiCad render (left) and board 1 as assembled by hand (right),
2026-10-27. The yellow disc capacitor next to U106 is one of the bring-up reworks: 470 pF at the
converter's current-sense pin, which stopped noise from ending its switching cycles early.*

![The five bare dekatron controller/PSU boards: four top side up and one bottom side up](assets/dekatron-pcbs.jpg)

*The dekatron controller/PSU boards as received from [PCBWay](https://www.pcbway.com/), who
sponsored them, 2026-10-15, a week after the order: 100 × 85 mm, two layers, not yet assembled.*

## Assembling the display

The Nixie boards, sponsored by [PCBWay](https://www.pcbway.com/) like the dekatron boards, were
ordered on 2026-11-11 and arrived on 2026-11-17, six days later with shipping included
([about the boards](about.md#pcbway)). Board 1 was assembled by hand like the dekatron board,
with the six tubes soldered last
([assembly log](https://github.com/kuvychko/universal-nixie-display/blob/main/characterization/nixie/2026-11-19_assembly_log.md)).
Then everything went into the printed enclosure: the dekatron board, the real-time clock, the
WWVB receiver and the Nixie HV module on the base plate; the touchscreen and the knob on the front
panel; the Nixie board and the dekatron's housing on the top panel. Most of the photos are
from 2026-11-28, the day it came together.

![Two bare Nixie controller/mount boards: above, the component side with the pads for the three HV5622 drivers, the RP2040-Zero at the right and the harness connectors along the bottom edge; below, the tube side with six numbered IN-14 footprints, N6 to N1, each in a silkscreened circle](assets/nixie-pcbs.jpg)

*Two bare Nixie boards as received from [PCBWay](https://www.pcbway.com/), photographed
2026-11-19, the day assembly started: the component side (top) and the tube side (bottom),
164 × 53 mm, two layers.*

![The Nixie board on the bench, its component side up: three HV5622 driver chips, the RP2040-Zero at the right with its USB cable, and temporary red and black leads; the six tubes, soldered to the other side, show as dark shapes behind the board](assets/nixie-board-side-a.jpg)

*The Nixie board, component side: three HV5622 high-voltage shift registers, which drive every
digit and decimal point directly, and the RP2040 that runs them. The tubes are on the other side, so they stand on top of the enclosure while the
board hangs underneath.*

Why not the classic K155ID1, the Soviet decoder made for Nixies? There are some in the drawer,
but they are decades old, untested and no longer made, and this project keeps its scarce parts to
the tubes themselves. The HV5622s are also the simpler design. A K155ID1 only decodes the ten
digits, so the twelve decimal points would need twelve more high-voltage transistors. Three
HV5622s in one chain drive every digit and every decimal point. The end of the chain loops back
to the RP2040, so it checks each frame before the tubes show it, and if a frame comes back wrong
it blanks the tubes and switches the high voltage off
([the decision](https://github.com/kuvychko/universal-nixie-display/blob/main/docs/hardware.md#nixie-controllermount)).

![The Nixie board standing on the bench with the six IN-14 tubes lit, showing 1 2 3 4 5 6](assets/nixie-board-tubes-lit.jpg)

*All six tubes lit, still on the bench and on temporary leads. Every digit and both decimal
points were checked on each tube as it was fitted.*

![The whole system spread out on the bench: the Nixie board with its tubes on a blue mat, the dekatron controller board beside the base plate, the base plate in its frame with the HV module, the clock module and the WWVB receiver with its antennas, the touchscreen on the front panel, and the top panel with the A101 in its housing at one end, all joined by colour-coded wires](assets/display-system-on-bench.jpg)

*The whole system spread out on the bench: every supply wire runs with its own ground wire, and
the I2C pair is green (data) and white (clock) throughout.*

![The base plate inside the enclosure frame: the Nixie HV module with its trimmer, the clock module with its coin cell, and the WWVB receiver board with its two antenna rods at right angles; the touchscreen board edge-on along the front panel and the knob's encoder at the right; the dekatron board waits on the bench at the left](assets/display-base-plate.jpg)

*The base plate: the Nixie HV module, the clock with its coin cell, and the WWVB receiver with
its two antennas at right angles (since removed: it never received inside the enclosure). The touchscreen and the knob sit in the front panel.*

![The enclosure open from above: on the left, the dekatron board on its mount on the base plate behind the front panel with the knob; on the right, the top panel turned over, the Nixie board screwed underneath it, the tubes through its holes and the A101 at the end, the harness tied in bundles](assets/display-open-top.jpg)

*Open for service: the top panel lifts off and turns over, with enough slack in the harness to
reach the Nixie board, which is held by screws in brass inserts.*

![The display open and running, from above: on the left, the top panel turned over with the Nixie board underneath, the six IN-14s lit and the A101 glowing at the end of the row; on the right, the dekatron board on its mount on the base plate, the DC jack in the back panel, and an empty stretch of white base plate where the WWVB receiver was; the touchscreen and the knob in the front panel along the bottom](assets/display-open-no-wwvb.jpg)

*The same view on 2026-12-03, after the WWVB receiver came out: the right-hand end of the base
plate, where its board and antennas sat, is now empty. Running with the top panel turned over.*

![The display open, from the front: the touchscreen and knob in the front panel, the dekatron board on the base plate, and the top panel stood on its edge at the back with the Nixie board on its underside, the harness tied in bundles between them](assets/display-open-front.jpg)

*From the front, with the top panel stood up behind.*

![The display closed and running in its clock mode, the six Nixies showing the time, the A101 lit at the end of the row, the clock on the touchscreen](assets/display-finished.jpg)

*Closed up and running, the same evening. What it does: [The display](display.md).*
