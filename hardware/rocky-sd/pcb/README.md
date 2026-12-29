# Two carrier PCBs for JLCPCB

[Issue #44](https://github.com/rsduevang/GrindController/issues/44), [hardware milestone](https://github.com/rsduevang/GrindController/milestone/7). Owner's preferred manufacturer: [JLCPCB](https://cart.jlcpcb.com/). Design in KiCad with removable socketed ESP dev boards for the first prototype. This is a requirements plan; no schematic, routed board or production Gerbers have been released and no order has been placed.

| Coffee carrier | Water carrier |
| --- | --- |
| S3 sockets and accessible service USB | C3 sockets and accessible service USB |
| OLED/encoder + independent BACK/CONFIRM harness | Local sensor/service connectors |
| Coffee HX711 and bridge connector | Water HX711 and bridge connector |
| USB-C TP4056, external power path, protected flat LiPo, regulator and UVLO | USB-C TP4056, external power path, protected flat LiPo, regulator and UVLO |
| Rocker disconnects system but keeps charging available | Same rocker behavior |
| USB-present-only current-limited, reverse-blocked dock output | Dock/USB input isolation with no backfeed |
| Future low-voltage grinder-control connector | No mains on this board |

Choose onboard HX711 versus replaceable module after noise and layout review. Keep analog bridge traces and reference/ground return away from radio and switching-current loops. Preserve ESP antenna keepouts. Support insertion/removal forces with stationary-frame standoffs, not the load-cell moving structure. Plan labeled battery polarity, connector keying and test points from the start.

Verify actual module pin rows, stack height, switches, pouch dimensions, charger topology and mechanical interface before fixing PCB outlines. Prototype the power path and validate radio peaks, charging temperature, low-battery cutoff and dock faults before routing. Do not copy charger modules' protection outputs as a substitute for load sharing.

Release checks: schematic/ERC, exact manufacturer part and footprint matching, DRC against current JLCPCB capabilities, polarity/orientation, board outline and drill review, then Gerbers/drills/fabrication notes. If assembly is chosen, add verified BOM/CPL and JLC/LCSC part mappings; hand-fitted ESP modules and excluded parts must be marked. Inspect the manufacturing preview before a small prototype order. [JLCPCB's KiCad BOM/CPL guide](https://jlcpcb.com/help/article/how-to-generate-the-bom-and-centroid-file-from-kicad) describes the assembly inputs.

The current [layout](../revision-b/) reserves component zones; these are not PCB outlines or approved mounting-hole coordinates. A custom carrier can reduce wiring, but its final height still depends on socket and component selection.
