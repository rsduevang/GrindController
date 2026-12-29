# Direct existing-hole grinder mount

[Issue #40](https://github.com/rsduevang/GrindController/issues/40). The owner has test-printed the old pieces and rejected the slide-over style. Replace it with direct attachment to the existing grinder holes. Do not drill the grinder or assume these are threaded screw holes; the original tray may use locating tabs or pins.

## Recovered evidence

| Source | What it establishes | What it does not establish |
| --- | --- | --- |
| [Official Rocky manual, page 12](https://www.ranciliogroupna.com/wp-content/uploads/2025/07/46900111_MA_Rocky_AK_2023-01.pdf#page=12), “Mount the tray” | Original tray attachment illustration | No dimensioned hole pitch, thread, engagement depth or counter height |
| Earlier uploaded `Rocky-Tray-v2.stl` measurements retained in [rail-check](../rail-check/) | 121×117.5×30 mm envelope; 117 mm clear sides, 114 mm lips, 16.5 mm under-deck clearance | No paired rear mounting pins; tray cross-section cannot establish factory hole geometry |
| Existing `Rocky.scad` | `pin_pitch`, `pin_z`, `pin_d`, `pin_length` intentionally zero | Not measured factory geometry |
| Existing enclosure JPGs | Proposed component placement | Illustrations, not metrology photos |

Original grinder mounting photos and the original uploaded mesh were not recoverable in the current workspace. Do not convert an unverified assumption into a print-ready mount. Recover that source geometry before generating the new attachment and its small fit coupon. The layout preview marks a mounting zone only, with no manufactured pin or screw pattern.

The counter should carry the scale load. Attachment locates the stationary frame without preloading the load cell; keep the grinder's original button accessible. Verify the chute position, cup clearance and fixed-frame heights against the actual machine before a full housing print.
