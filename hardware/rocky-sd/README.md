# Rocky SD · dual scale fit prototype

**New revision in progress — water scale on the LEFT:** [battery-scale layout preview](revision-b/), [printable BACK/CONFIRM button test kit](interface/buttons/), [USB-C power and candidate parts](power/), [direct existing-hole mount](mounting/) and [JLCPCB carrier plan](pcb/). The owner has rejected the old slide-over attachment after test printing. The full-housing STL kit and illustrations below are historical prototypes with the previous orientation and do not include these new features.

**Unverified dimensions. Print the dock test piece first once measured.** The default dock has no pins. Do not drill the grinder. The parts are a space and fit study, not a finished electrical enclosure.

[![Split assembly with the coffee scale and controls on the left and the independent water scale on the right](Rocky.jpg)](Rocky.jpg)

## Preferred layout

Use the split assembly with **water on the left and coffee on the right**, as shown in the [revision B preview](revision-b/). `Rocky.scad` defaults to `water_side = -1`; its old exported STLs and pictures have not been regenerated into the new battery housings. See the [power plan](power/) for charging and the [wireless schematic](wiring/) for data. The single-piece Duo is a historical alternate prototype.

## Inside both enclosures

Select either picture for a full-size view with the weighing plate removed.

| Coffee scale · left | Water scale · right |
| :---: | :---: |
| [![Coffee enclosure with the ESP32-S3 at front left, HX711 at front right and grinder mounts at the rear](Rocky-coffee-left.jpg)](Rocky-coffee-left.jpg) | [![Water enclosure with the HX711 at rear left and ESP32-C3 at rear right](water-open.jpg)](water-open.jpg) |
| Proposed left-side USB-C revision | Rear USB-C opening |

**Coffee scale revision.** The proposed board position leaves the front console available for the display and encoder. The [print kit in this repository](Rocky-fit.zip) still uses the console opening shown in the earlier layout below. Board outlines and wiring are illustrative.

<details>
<summary>Earlier coffee layout with the ESP32-S3 in the console</summary>

[![Coffee load cell and HX711 wired to the ESP32-S3 inside the front console](coffee-open.jpg)](coffee-open.jpg)

</details>

## Front cover interior

[![Proposed combined OLED and encoder board mounted behind the lid](cover-inside.jpg)](cover-inside.jpg)

The display and knob face outward. This view shows the back of a proposed board. The connector, mounting posts and screw locations are illustrative. Verify the PCB dimensions and clearances before printing mounts.

[![Underside of the current printed cover without electronics](cover-bare.jpg)](cover-bare.jpg)

The current cover.stl has a window, shaft opening and four outer case holes. It has no internal PCB posts.

## Layout

- The grounds module sits where the removable tray was. Its 120 × 120 mm base bolts to a 120 × 68 mm front console. The detachable rear rail adds 7 mm. Set the coffee platform centre under the chute before fixing the rail depth.
- The 150 × 150 mm water housing has a rear USB-C opening. The C3 reads the water HX711 locally. The console keeps its left USB opening. The old water cable ports are removed. The illustrated 12 mm gap is optional.
- Both platforms are 24.7 mm above their undersides before screw heads and pads. Allow another 3–5 mm for feet that clear the underside fasteners. Align the rear pins only after including these pads. The counter carries all loads.
- Plan for two bar cells and two HX711 boards, one per scale. The compartment is for low voltage only. ESP32, PCB mounts, display cutout, knob and cable retention need actual dimensions. Keep water away from openings. No spill seal is provided. Render text, screen and knob are illustrative.

## Water module • print the USB test first

[Print kit](Rocky-fit.zip) · [USB test STL](usb_check.stl) · [Parametric model](Rocky.scad)

- Print usb_check.stl at 100% in PETG, floor down. It reproduces the rear wall, 16 × 10 mm cable opening and C3 seat. Check the actual plug body, insertion depth, solder joints and board before printing the base.
- The [supplier drawing](https://ardustore.dk/wp-content/uploads/2026/04/ESP32-C3-Super-Mini-Plus-RGB-BLE5-Udviklingsboard-Datasheet.pdf#page=3) gives 22.52 × 18 mm. Check the Plus revision. Set c3_width, c3_length, board_gap, c3_rear, usb_z and the opening size to suit the actual board. The nominal port centre is 10 mm above the outside bottom, 46 mm right of centre.
- Place the C3 on the rear right ledge, USB facing out. Allow 1 mm of insulating mounting tape on the 3 mm raised pads. The rear left pad reserves 26 × 40 mm for the HX711. Confirm dimensions and fix both boards securely before inserting cables. Fit low-profile wiring without upright headers. The nominal gap above a 1.6 mm PCB is 13.1 mm before deflection. Leave additional clearance for moving parts.
- Keep the antenna away from metal, the load cell and wiring. Use a nonmetallic water plate and test reception with the filled vessel. Keep bridge leads slack. The rear opening is not splash-proof. Remove the vessel to fill it.
- In OpenSCAD select water_open to preview placement without the plate. Board shapes and USB plug are illustrative. No radio firmware is bundled. The previous wired version is in Git history.

## Tray and rail dimensions

[![Tray measurements and rail cross-section for the fit gauge](rail-check/dimensions.svg)](rail-check/)

See the [rail fit check](rail-check/) before testing the removable tray.

## Measure before printing

1. Unplug the grinder and remove its tray. Photograph the sockets straight on and the original tabs from above and the side with a ruler. Record shape, spacing centre-to-centre, height of centres above the counter, lateral offset, original tab length and diameter or width × height. Do not probe inside the grinder.
2. Measure the horizontal distance from the mounting face to the chute centre, available width, counter-to-fork and counter-to-chute height, cup height and cup diameter. Check the original tray support underneath. The draft assumes a flat counter and a vertical mounting face 67 mm behind the scale centre.
3. Check water vessel base, filled mass, tray weight and counter space. Measure both cells including hole spacing and threads. The draft assumes identical 80 × 12.7 × 12.7 mm bars. Measure the OLED board, shaft and window offsets, board heights, plugs and headers. Verify clearances with a paper template.
4. For two horizontal round pins only, enter pin_pitch, pin_z, pin_length, pin_d and pin_offset in Rocky.scad. Start undersize and short, test the dock by itself and never force it. For clips, tapered tabs, other orientations or conflicting screws, redesign the dock first.
5. The console lid uses four M3 clearance holes with pilot holes in posts. The rear rail takes short screws through the coffee base. Use M3 bolts and nuts between the two facing front walls. Allow space for screw heads and cables. Adjust all holes for your hardware.

## Printing and checking

### Printer settings

These are starting settings for **Polymaker PolyLite PETG, 1.75 mm**, with a 0.4 mm nozzle. They have not been validated by a physical test print. Use the same profile for the fit pieces and the parts they represent.

| Slicer setting | Starting value |
| --- | --- |
| Units and scale | mm, 100% on all axes |
| Nozzle / bed | 245 °C / 75 °C |
| Layer height | 0.20 mm, including the first layer |
| Speed | 20 mm/s first layer, 30 mm/s outer walls, 50 mm/s other moves that extrude material |
| Part cooling | Off for the first two layers, then 20% |
| Solid layers | 5 top and 5 bottom |
| Supports | Off to start. Inspect the USB and cable bridges in the slicer preview. |
| Adhesion | No brim by default. Use a 5 mm outer brim for the Duo base or if corners lift. |

Check your hotend's temperature limit and the build surface's PETG release instructions. Keep the printer profile's retraction settings until you test them. [Polymaker's filament guide](https://polymaker.com/product/polylite-petg/) lists the temperature range and drying instructions.

### Settings by part

Choose the split kit **or** the Duo. Counts are per build. Use gyroid for partial infill and solid rectilinear fill at 100%. Thin walls and small parts may already be solid in the slicer preview.

| Split kit file | Qty | Walls | Infill | Orientation and checks |
| --- | ---: | ---: | ---: | --- |
| `usb_check.stl` | 1 test | 4 | 25% | Floor down. Check the water board and plug before printing its base. |
| `coffee_base.stl` | 1 | 4 | 25% | Floor down, cavity up. Check the cable passage. |
| `water_base.stl` | 1 | 4 | 25% | Floor down, guides up. Inspect the USB bridge. |
| `console.stl` | 1 | 4 | 25% | Floor down, posts up. Keep the pilot holes clear. |
| `cover.stl` | 1 | 4 | 25% | Flat on the bed. Check the display and encoder openings. |
| `coffee_plate.stl` | 1 | 6 | 40% | Flat, countersinks up. Check that screw heads sit flush. |
| `water_plate.stl` | 1 | 6 | 40% | Flat, countersinks up. Check for lifted corners. |
| `spacer.stl` | 4 | 4 | 100% | Broad face down, holes vertical. Check equal thickness. |
| `dock.stl` | 1 | 5 | 40% | Flat mounting face down, pins up if enabled. Verify dimensions first. |

For the separate left-USB-C revision, print one `coffee_usb_check.stl` floor down with 4 walls and 25% infill. Use the same settings for the revised coffee base. This extra test piece is outside the nine-file [split kit](Rocky-fit.zip).

| [Duo](duo/) file | Qty | Walls | Infill | Orientation and checks |
| --- | ---: | ---: | ---: | --- |
| `base.stl` | 1 | 4 | 25% | Floor down. Centre the 210 × 190 mm footprint including the brim. Check clips and purge path. |
| `plate.stl` | 2 | 6 | 40% | Flat, countersinks up. Check that both plates move independently. |
| `cover.stl` | 1 | 4 | 25% | Flat on the bed, openings vertical. |
| `spacer.stl` | 4 | 4 | 100% | Broad face down, holes vertical. |
| `dock.stl` | 1 | 5 | 40% | Flat mounting face down, pins up if enabled. Use the Duo dock. |

**Optional [rail gauge](rail-check/).** Print one `rail-check.stl` with 4 walls and 25% infill, supports off. Keep the exported orientation with the U-shaped outline on the bed and a print height of 12 mm. Remove any brim before checking the fit.

### Assembly checks

In OpenSCAD select an individual part, render with F6 and export STL. Skip assembly and interior previews. Let the plates cool on the bed before removal. If a printed platform flexes under load, use a rigid, flat plate.

One spacer goes under the fixed left end of each bar and one above the right end. Use the cell maker's mounting orientation and screw depth. Check the unloaded and loaded gap all around the platform. No screw, wire, tray edge or cup may touch a fixed part. Test zero return and repeatability with known masses on each platform, then load one while observing the other. Keep the motor disconnected during bench development.

## Wiring diagrams

Select a diagram to open the full-size SVG. See the [wiring notes](wiring/) for pin assignments and bench checks.

### Coffee and water scales

[![Separate USB supplies and load cell connections for the two wireless scales](wiring/scales.png)](wiring/scales.svg)

### Grinder interface concept

[![Proposed grinder interface and factory switch](wiring/grinder.png)](wiring/grinder.svg)

## Alternative single-piece enclosure

[![Rocky Duo prototype with both weighing platforms in one housing](duo/Rocky-Duo.jpg)](duo/)

The [Duo prototype](duo/) combines both scales in one housing.
