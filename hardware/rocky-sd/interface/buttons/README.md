# BACK and CONFIRM button test print

Print [button-test-set.stl](button-test-set.stl) at **100%, mm**: six independent caps and one lid-clearance gauge. [Download the complete ZIP](button-test-kit.zip). Source: [buttons.scad](buttons.scad); reproducible mesh generation: [build_preview.py](../../revision-b/build_preview.py).

![Button test pieces, face and stem views](button-preview.png)

The cap is 8×6 mm with rounded corners, a captive 9.5×7.5 mm flange and a 3×3 mm stem. Face-to-flange depth is 3.2 mm for a provisional 2.4 mm lid and 0.8 mm visible projection. Each symbol has **2, 4 and 6 mm stem** variants measured from the flange underside. Total heights are 6, 8 and 10 mm. Symbols are recessed 0.4 mm into the outward face. A BACK arrow and CONFIRM tick avoid tiny lettering.

In the combined STL, BACK is the front row, CONFIRM behind it. Within each row stems increase 2 / 4 / 6 mm from left to right. The gauge is at the back. Its openings increase left-to-right: 8.2×6.2, 8.4×6.4, 8.6×6.6 mm. Individual STLs are also included so the slicer need not split objects.

Start with PETG, 0.4 mm nozzle, 0.2 mm layers, 3 walls and 100% infill. Print the symbol face flat on the bed, stems upward, no supports. Inspect the 0.75 mm flange overhang in the slicer. Reuse the established filament temperature profile. Check elephant-foot compensation if the face binds in the gauge.

Pick a gauge clearance that slides freely without excessive rattle. Then check the actual OLED switch-to-lid gap: the stem must leave clearance at rest, allow the full switch travel and never hold the switch down. The flange is captured behind the lid; final PCB standoffs and retention must prevent the cap falling inward. Do not glue a plunger to a switch. Final button positions and housing openings remain unverified; this is a fit kit, not a finished replacement lid.

Meshes are checked for watertightness, consistent winding, positive volume and intended dimensions by the build script. Physical fit and printer tolerance remain to test in [#43](https://github.com/rsduevang/GrindController/issues/43). No print job has been sent to a printer.
