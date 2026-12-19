# Rocky SD · dual scale fit prototype

**Unverified dimensions. Print the dock test piece first once measured.** The default dock has no pins. Do not drill the grinder. The parts are a space and fit study, not a finished electrical enclosure.

![Concept render with illustrative labels, OLED and knob](Rocky.jpg)

## Preferred layout

Use the split assembly as shown, with coffee on the left and water on the right. Keep water_side = 1. See the [wiring sheets](wiring/) for the four-wire water cable. The single-piece Duo is an alternate prototype.

## Layout

- The grounds module sits where the removable tray was. Its 120 × 120 mm base bolts to a 120 × 68 mm front console. The detachable rear rail adds 7 mm. Set the coffee platform centre under the chute before fixing the rail depth.
- Water gets a separate 150 × 150 mm platform, movable to either side. Use water_side = -1 to mirror the cable exits. Mount HX711 B on the stationary part of the water scale. Route a slack four-core digital cable around the outside. Leave room for bends. The illustrated 12 mm gap is adjustable.
- Both platforms are 24.7 mm above their undersides before screw heads and pads. Allow another 3–5 mm for feet that clear the underside fasteners. Align the rear pins only after including these pads. The counter carries all loads.
- Plan for two bar cells and two HX711 boards, one per scale. The compartment is for low voltage only. ESP32, PCB mounts, display cutout, knob and cable retention need actual dimensions. Keep water away from openings. No spill seal is provided. Render text, screen and knob are illustrative.

## Measure before printing

1. Unplug the grinder and remove its tray. Photograph the sockets straight on and the original tabs from above and the side with a ruler. Record shape, spacing centre-to-centre, height of centres above the counter, lateral offset, original tab length and diameter or width × height. Do not probe inside the grinder.
2. Measure the horizontal distance from the mounting face to the chute centre, available width, counter-to-fork and counter-to-chute height, cup height and cup diameter. Check the original tray support underneath. The draft assumes a flat counter and a vertical mounting face 67 mm behind the scale centre.
3. Check water vessel base, filled mass, tray weight and counter space. Measure both cells including hole spacing and threads. The draft assumes identical 80 × 12.7 × 12.7 mm bars. Measure the OLED board, shaft and window offsets, board heights, plugs and headers. Verify clearances with a paper template.
4. For two horizontal round pins only, enter pin_pitch, pin_z, pin_length, pin_d and pin_offset in Rocky.scad. Start undersize and short, test the dock by itself and never force it. For clips, tapered tabs, other orientations or conflicting screws, redesign the dock first.
5. The console lid uses four M3 clearance holes with pilot holes in posts. The rear rail takes short screws through the coffee base. Use M3 bolts and nuts between the two facing front walls. Allow space for screw heads and cables. Adjust all holes for your hardware.

## Printing and checking

In OpenSCAD select a part, render with F6 and export STL. The ZIP contains eight default STL designs in mm. Print four spacers total and one of every other part. Never print the assembly preview. Start with PETG, 0.2 mm layers and four walls. Check horizontal cable openings for bridging. Use a rigid, flat plate if a printed platform flexes.

One spacer goes under the fixed left end of each bar and one above the right end. Use the cell maker's mounting orientation and screw depth. Check the unloaded and loaded gap all around the platform. No screw, wire, tray edge or cup may touch a fixed part. Test zero return and repeatability with known masses on each platform, then load one while observing the other. Keep the motor disconnected during bench development.
