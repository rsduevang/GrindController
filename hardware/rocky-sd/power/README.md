# Battery scales and one-USB charging

Design proposal, not an assembled or electrically validated circuit. Tracked in [milestone 7](https://github.com/rsduevang/GrindController/milestone/7), [battery power #38](https://github.com/rsduevang/GrindController/issues/38), [dock #39](https://github.com/rsduevang/GrindController/issues/39) and [switches #41](https://github.com/rsduevang/GrindController/issues/41).

Each scale gets one slim, flat 1S LiPo, USB-C charging, a TP4056 charger and its own rocker switch. The switch disconnects the system regulator, ESP and display; charging continues with the switch OFF. The coffee scale exports 5 V to the water scale **only while upstream USB power is present**. Its battery never powers the dock. Put both scales together to charge from one USB supply.

## Functional power paths

```mermaid
flowchart TD
  USB[Coffee USB-C 5 V] --> PROT[Input protection and source-current budget]
  PROT --> CC[Coffee TP4056 charger]
  CC --> CB[Protected coffee LiPo]
  PROT --> CP[External coffee power path]
  CB --> CP
  CP --> CS[Rocker OFF disconnects system]
  CS --> CR[Regulator and system UVLO]
  CR --> S3[S3 / OLED / HX711]
  PROT --> DOCK[USB-present-only enable / current limit / reverse blocking]
  DOCK --> CONTACT[Keyed recessed 5 V and GND contacts]
  CONTACT --> OR[Water input isolation / OR]
  WUSB[Water USB-C 5 V] --> OR
  OR --> WC[Water TP4056 charger]
  WC --> WB[Protected water LiPo]
  OR --> WP[External water power path]
  WB --> WP
  WP --> WS[Rocker OFF disconnects system]
  WS --> WR[Regulator and system UVLO]
  WR --> C3[C3 / HX711]
```

These are functional blocks, not wiring instructions. Select and review the external power-path, input isolation, current limiter and regulators before building. Prevent either USB input from backfeeding the other. Keep battery packs separate: the dock transfers regulated input power, never connects cells in parallel. Isolate service USB VBUS so plugging into an ESP does not bypass its rocker or backfeed the new supply.

TP4056 battery protection outputs do **not** implement load sharing. A real external power path must supply the running load without corrupting charge termination. Charge current, total USB current, cell temperature and simultaneous operation require measurement. USB-C sockets also need correct CC implementation; test C-to-C cables in both orientations.

## Candidate shopping list

Supplier facts checked 2026-12-29. Prices are indicative DKK, not a quotation. Prefer Let-Elektronik for a single basket; unresolved components mean the basket is not yet complete. Buy only after mechanical and electrical selection. No purchases made.

| Item / quantity | Candidate | Status |
| --- | --- | --- |
| USB-C TP4056 charger, 2 | [Let DFR0668](https://let-elektronik.dk/lipo-charger-type-c), 67 kr each, 16.5 × 28 mm | 50/200/500 mA selectable; use **200 mA** for the 750 mAh candidate below. Charger only; external power path required. Special order; verify availability and CC wiring. |
| Alternative charger, 2 | [Let TP4056 USB-C with protection](https://let-elektronik.dk/li-ion-charger-cell-1a-with-protection.-module-with-ic-tp4056-usb-c), 35 kr, 25 × 16.5 mm | Default 1 A is too high for the 750 mAh candidate; must modify/verify charge current. Protection is not a power path. |
| Compact flat pack, 2 | [Let LIP503048 750 mAh](https://let-elektronik.dk/lithium-ion-polymer-battery-3.7v-750mah-rechargeable-cables-70mm), 79 kr, **5.5 × 30.8 × 51 mm** | Candidate for layout. Datasheet max charge/continuous discharge 375 mA, pulse 750 mA. Measure ESP radio peaks and runtime before approval. Verify delivered pack protection. |
| Larger flat-pack alternative, 2 | [Let LIP475083 2500 mAh](https://let-elektronik.dk/lithium-ion-polymer-rechargeable-battery-3.7v.-2500mah-cables-70mm), 135 kr, **5 × 51 × 86 mm** | Larger footprint but slimmer. Protection, current ratings and fit still to verify; not interchangeable without checking layout. |
| Female socket strips | [Let SparkFun PRT-00115](https://let-elektronik.dk/female-headers), 40 ways, 2.54 mm | Cut for actual ESP pin rows. Listed 6 mm is receptacle depth, not total assembly height. |
| Right-angle male strips | [Let 1×40, 2.54 mm](https://let-elektronik.dk/40-pin-1x40-2.54mm-pin-header-right-angle), 3 kr | For low side-exit harnesses. Socketed ESPs need downward mating pins; see [interface](../interface/). |
| Rocker switches, 2 | [BitByg rectangular candidate](https://bitbyg.dk/shop/rocker-switch-5a-250v-10a-125v/) | Exact DC rating, body depth and panel cutout unresolved. AC ratings alone do not select a DC switch. Prefer a suitable Let equivalent if found. |
| Alignment magnets, provisional 4 | [BitByg N35](https://bitbyg.dk/shop/rare-earth-neodymium-n35-staerk-cylinder-magnet/), D6×1 or D5×3 variants | Alignment/retention only. Pull force and fit untested. Separate rated electrical contacts required. |
| SSR, 1, separate mains enclosure | [Let COM-13015 40 A](https://let-elektronik.dk/solid-state-relay-40a-3-32v-dc-input), 99 kr; [BitByg SSR-25 DA](https://bitbyg.dk/shop/solid-state-relae-ssr-da-25a/), 82.50 kr | Candidates for [#10](https://github.com/rsduevang/GrindController/issues/10), not approved for the grinder motor. Driver, motor/inrush rating, heatsink, fuse and enclosure review outstanding. Keep mains outside both scales. |
| Regulator candidate | [Let DFR0568, 3.3 V buck-boost](https://let-elektronik.dk/dc-dc-automatic-step-up-down-power-module-2.515v-to-3.3v-600ma), 41.50 kr, 17×13 mm | Advertised **600 mA peak**, not guaranteed continuous. Not selected for S3 until transient/thermal tests pass. |

Still to source: adequate regulators and UVLO; power-path stages; isolated USB inputs; rated recessed charging contacts; current-limited/reverse-blocking dock switch; verified small DC rockers; suitable USB supply/cable; SSR driver/heatsink/fusing/enclosure. Do not treat this list as a complete order.

## Mechanical and electrical acceptance

Mount dock magnets and contacts on fixed housing walls, never weighing plates or load-cell moving ends. Key the dock against reversed polarity and recess energized contacts. Keep conductive objects away with a protected contact design. Check attachment force, hot plugging, a dock short and both USB inputs connected. Test tare drift with docking, undocking and both batteries charging. None of these tests is complete: no load cells are connected on the bench.

Retain clearance above and around the pouch for the pack maker's installation requirements; no screws, sharp edges or clamping pressure on it. The original 24.7 mm housing is a starting envelope, not proof that the battery/socket/wiring stack fits. An 18650 is excluded by the owner's low-profile requirement. The compact pack datasheet recommends a 3.0 V discharge endpoint; its protection cutoff is lower, so include a system low-battery cutoff rather than relying solely on the protection board.

## Primary references

- [TP4056 manufacturer datasheet](https://www.toppwr.com/uploadfile/file/20230304/640301eae1260.pdf): 1S 4.2 V charger and termination behavior.
- [DFRobot DFR0668](https://wiki.dfrobot.com/dfr0668/) and [schematic](https://dfimg.dfrobot.com/wiki/17410/DFR0668_tp4056x-module_schematics_V1.0.pdf).
- [WellLink LIP503048 datasheet](https://www.image.micros.com.pl/_dane_techniczne_auto/ak%20lip503048.pdf): current, voltage and temperature limits.
- [Microchip AN1149](https://ww1.microchip.com/downloads/en/AppNotes/01149a.pdf): external load-sharing principles.
- [USB-C CC sink implementation](https://onlinedocs.microchip.com/oxy/GUID-DAF68E19-EB64-4E93-83DB-9E883647B776-en-US-1/GUID-02E3AD6F-2676-4B83-9D2E-31D93E162FA3.html).
