# About

A project by [Igor Kuvychko](https://igorkuvychko.com/) ([LinkedIn](https://www.linkedin.com/in/igor-kuvychko)): a desktop display that is enjoyable as an object and useful as an
instrument, and an excuse to understand two kinds of cold-cathode tube properly. Once it worked,
it turned out to be something more: a clock on an ordinary day, and on another a place to try out
a mathematical idea and watch it move. The hardware has a natural end; the
[mathematics](mathematics/index.md) does not.

## Sources

- John and Robin Acton, [Dekatron – The Story of an Invention](https://www.computerconservationsociety.org/resurrection/res61.htm),
  *Resurrection* 61, Computer Conservation Society.
- The National Museum of Computing, [The Harwell Dekatron / WITCH](https://www.tnmoc.org/witch).
- [Ericsson 1954 Dekatron catalogue](https://electricstuff.co.uk/dekatron.html), transcribed on
  electricstuff.co.uk.
- Industrial Alchemy, [Dekatron glow-transfer counting tubes](https://www.industrialalchemy.org/tubepage.php?item=15):
  dekatron types, speeds and fill gases.
- [Threeneurons' Dekatron Shield](https://threeneurons.wordpress.com/arduino/dekatron-shield-kit/),
  the reference A101 design for this project's operating values and circuit topology.
- Datasheets and design references are listed in the repository's
  [references](https://github.com/kuvychko/universal-nixie-display/blob/main/docs/references.md).

## Acknowledgements

### PCBWay

Both custom circuit boards in the display, the dekatron controller/power supply and the Nixie
controller/mount, were made by [PCBWay](https://www.pcbway.com/), who sponsored their
fabrication. Both now run in the assembled display. Thank you, PCBWay, for supporting an
open-source hardware project!

Ordering was easy and smooth: upload the Gerber files, pick the options and go. Their website
gives a lot of information along the way, from exactly what you are ordering to where your order
is in production, and even a step-by-step
[walk-through of how a board is made](https://www.pcbway.com/pcb-service.html). Beyond bare
boards they also make SMD stencils and offer assembly, CNC machining and 3D printing.

| Board | Ordered | Received | Order to delivery |
|---|---|---|---|
| Dekatron controller/power supply | 2026-10-08 | 2026-10-15 | One week |
| Nixie controller/mount | 2026-11-11 | 2026-11-17 | Six days, shipping included |

The boards came sealed in bubble wrap with a desiccant pack and clearly labelled, with clean
milled edges (no break-away tab remnants to file), ready to use straight out of the bag.

![The dekatron boards as delivered: sealed in bubble wrap with a silica-gel desiccant pack and PCBWay's order labels](assets/dekatron-pcbs-packaged.jpg){ width="360" }

*As delivered, October 2026 (QR code blurred).*

![Two bare Nixie controller/mount boards: the component side above and the tube side, with its six IN-14 footprints, below](assets/nixie-pcbs.jpg){ width="480" }

*The Nixie boards as received: component side (top) and tube side (bottom), photographed
2026-11-19.*

## Licences

- **Text, diagrams, photographs and hardware:** [CERN-OHL-P v2](https://ohwr.org/cern_ohl_p_v2.txt).
- **Code** (firmware, tools, and this site's JavaScript): MIT.

Third-party datasheets, historical documents and images keep their own rights; this site links to
them rather than copying them.
