# Rocky SD · PETG rail check

**Historical reference:** the owner test-printed the old pieces and rejected the slide-over style. Do not print another rail as the preferred mount. See the [direct existing-hole replacement](../mounting/) and [revision B layout](../revision-b/). Measurements below are retained as source evidence.

This is a small **fit gauge**, not a mount. It checks whether the existing removable tray can accept a slide-on rail. The split design still has the coffee scale on the left and the independent water scale on the right. The direct-to-grinder adapter still needs actual socket measurements.

![Measured plan and cross-section](dimensions.svg)

## Measurements from Rocky-Tray-v2.stl

STL units assumed to be mm. The bounding box is 121 × 117.5 × 30. The open rear is treated as the grinder side. At Y = 50 the side walls have 117 mm clear between them, narrowing to 114 mm across the lips. The vertical clearance from the top of each lip to the underside of the deck is 16.5 mm. The left rear step measures 41 × 12 mm. Its purpose and the factory button's travel need verification. No paired mounting pins project from the back.

## Quick fit check

1. Print rail-check.stl at 100% in PETG as supplied (121 × 20 × 12 mm). Use the [PETG printer settings](../#printer-settings) with a 0.4 mm nozzle, 0.2 mm layers, 4 walls and 25% gyroid infill. Add a brim if needed. No supports. The thin bridge replaces the tray bowl for testing.
2. Unplug the grinder. Remove the original tray and hold the gauge like an upside-down U with the lips pointing inward at the bottom. Try sliding it onto the exposed tray edges from an open end. Do not force it or use it to carry a load. If the tray lacks matching edges, stop.
3. Report whether it slides freely, binds or rocks. This checks only the cross-section. It does not confirm that a scale can sit on the tray or engage the mounting holes.
4. For direct attachment, photograph the original tray's grinder-facing edge beside a ruler, from above and from the side. Check spacing, engagement length, height and shape. Keep the factory button accessible through its entire travel with the cup installed. Do not rely on the step for clearance.

Only the reference measurements and an independently drawn gauge are included. The uploaded mesh is not redistributed.
