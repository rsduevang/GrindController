# Removable boards and printed BACK / CONFIRM buttons

[Socket carriers #42](https://github.com/rsduevang/GrindController/issues/42) · [Buttons #43](https://github.com/rsduevang/GrindController/issues/43)

Use downward-facing male ESP pins with matching female sockets on a removable carrier. Right-angle headers are useful for side-exit wiring; outward-facing right-angle pins cannot press vertically into ordinary upright sockets. Verify both boards' actual row counts, spacing, antenna clearance, USB access and total stack height before soldering or printing the carriers. The [Let female strips](https://let-elektronik.dk/female-headers) and [right-angle headers](https://let-elektronik.dk/40-pin-1x40-2.54mm-pin-header-right-angle) are candidates, not a verified carrier kit.

The [existing OLED/EC11 module](https://ardustore.dk/produkt/display-oled-ec11-rotary-ecoder-module) has independent BACK and CONFIRM switches. Plan two separate lid openings, captive printed plungers and a removable harness from the beginning. Final centers and switch-to-lid distances must follow the actual PCB; the old cover illustrations have no dimensioned switch locations.

## Proposed harness reservation

| Function | S3 GPIO | State |
| --- | --- | --- |
| BACK | 13 | Proposed reservation only; check actual module pin label, common and polarity before wiring |
| CONFIRM | 15 | Proposed reservation only; check actual module pin label, common and polarity before wiring |
| OLED SDA / SCL | 8 / 9 | Existing bench connection |
| Encoder A / B / push | 10 / 11 / 12 | Existing working bench connection |
| Coffee HX711 DT / SCK | 4 / 5 | Reserved, no scale connected |
| Grind request | 14 | Reserved; disconnected bench |

Keep all logic at 3.3 V. Verify each button's electrical contacts with power disconnected; do not infer them from the encoder connector. Firmware currently handles the encoder push only. Separate button input/debounce diagnostics and future menu actions remain to implement; this document does not claim either button is physically wired.

## Print first

[Button test kit](buttons/) contains BACK arrow and CONFIRM tick caps, each with 2, 4 and 6 mm stems, plus a small lid-clearance gauge. These are printable mechanical test parts. They do not establish the final PCB position or the final enclosure geometry. Pick a stem with free clearance at rest and reliable switch travel without preload. Final housing needs captive retention and independently moving caps.

See the [new layout preview](../revision-b/) for the reserved interface area. The old full-housing STL kit does not contain these button openings or battery changes.
