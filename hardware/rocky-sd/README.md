# Rocky SD · dual scale fit prototype

**Unverified dimensions. Print the dock test piece first once measured.** The default dock has no pins. Do not drill the grinder. The parts are a space and fit study, not a finished electrical enclosure.

[![Split assembly with the coffee scale and controls on the left and the independent water scale on the right](Rocky.jpg)](Rocky.jpg)

## Preferred layout

Use the split assembly as shown, with coffee on the left and water on the right. Keep water_side = 1. See the [wireless schematic](wiring/) for the two independently USB-powered modules. The single-piece Duo is an alternate prototype.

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

In OpenSCAD select a part, render with F6 and export STL. The ZIP contains nine STL designs including the USB test piece in mm. Print four spacers total and one of every other assembly part. Never print the assembly preview. Start with PETG, 0.2 mm layers and four walls. Check horizontal cable openings for bridging. Use a rigid, flat plate if a printed platform flexes.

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
