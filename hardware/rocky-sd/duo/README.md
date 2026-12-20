# Rocky Duo · single PETG chassis

![Layout preview with illustrative text and knob](Rocky-Duo.jpg)

Fit prototype for the Ender 3 V2. One continuous 200 × 180 mm print holds two load cells and the control compartment. The moving plates each have a separate load path. Keep a 2 mm gap between them. The 7 mm rear adapter is replaceable. Finished surface height is 24.7 mm before feet, fasteners and knob.

**Check before printing** — cut a 200 × 180 mm cardboard template. From the rear left corner, mark cup centres 50 and 150 mm from the left edge, both 60 mm forward. Allow 7 mm behind the left half for the dock. Verify chute alignment, base clearance, cup height and room for both vessels. A wide carafe must not touch the coffee plate or grinder. The previous 150 mm water platform is reduced to 98 × 116 mm.

## Print list

| STL | Count | Notes |
| --- | ---: | --- |
| base | 1 | Flat bottom down. Two bays and front console in a single piece |
| plate | 2 | Countersinks facing up |
| cover | 1 | Verify OLED window and shaft centre distance before printing |
| spacer | 4 | Pair for each load cell |
| dock | 1 | Blank until the original tray tabs are measured |

Use the supplied STL orientations at 100% scale. Follow the [PolyLite PETG printer settings](../#printer-settings) and [Duo table](../#settings-by-part) for wall counts and infill. Follow spool and build-surface recommendations for temperatures and release layer. Centre the base with a 5 mm brim (210 × 190 mm). Check clips, purge path and cable-hole bridging in the slicer. Print other pieces separately.

## Fit checks

- Measure the original tray socket profile, spacing, height above counter and depth. The SCAD supports two rear-facing round pins only. Subtract foot height from the measured centre height. Print the dock alone after adjusting parameters. Redesign for other profiles. Never force it.
- Bar placeholders are 80 × 12.7 × 12.7 mm. Confirm threads, spacing and screw depths for each sensor. Place a spacer below the fixed left end and above the moving right end. Use flush plate screws and pads beneath the chassis to clear base fasteners. Support the centre divider as well as the corners to limit flex.
- Use two HX711 boards. Keep leads slack and clear of moving parts. Test each side with a known weight and check for reading changes on the unloaded side. Verify the 1.6 mm nominal vertical gap remains open at full load.
- Board retention, cable glands and splash protection are unfinished. Keep electronics dry. Use only low voltage and leave the grinder unplugged during fit tests. Plate legends, knob and display graphics are illustrative.
