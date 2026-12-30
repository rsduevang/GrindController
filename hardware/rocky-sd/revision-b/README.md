# Revision B layout study

**Orientation: water scale LEFT of the coffee scale when viewed from the front.** The CAD study mirrors the component and fixed-frame dock arrangement accordingly. Old illustrations below the main enclosure README show the previous orientation.

![Battery-scale layout](layout-preview.png)

[Full-size PNG](layout-preview.png) · [Vector SVG](layout-preview.svg) · [3D OpenSCAD envelope model](layout.scad) · [Printable button test kit](../interface/buttons/)

This replaces the old slide-over direction: flat batteries, USB-C charging on both scales, rocker switches, removable socketed ESPs, separate BACK/CONFIRM button caps and a USB-only magnetic charging dock. The coffee scale uses the grinder's existing attachment holes once their actual geometry is recovered. Old full-housing STLs do not implement this revision.

Coffee base is 120×120 mm plus a 120×68 mm console; water base is 150×150 mm. A provisional 4 mm case gap leaves space for a fixed-frame contact bridge; it is not a validated dock clearance. The 750 mAh pack uses supplier dimensions of 51×30.8×5.5 mm. S3 carrier, HX711, power-stage and interface envelopes are provisional; do not make mounting holes from their outlines.

The existing housing envelope is 24.7 mm before feet. That does not establish available stack height over socketed ESPs, battery wiring, converters or moving plates. Keep magnets, contacts and carrier supports on stationary frames. No load-cell or charging-drift test has been performed.

Next: [power circuit and supplier candidates](../power/), [direct grinder attachment](../mounting/), [socket/button interface](../interface/) and [JLCPCB carrier plan](../pcb/). Those pages distinguish recorded requirements from verified geometry and remaining tests.

Reproduce the PNG/SVG and button meshes with `python hardware/rocky-sd/revision-b/build_preview.py` from the repository root. Install prebuilt `manifold3d`, `trimesh`, `networkx`, `numpy`, `matplotlib` and `pillow`. Generated STL checks are in [mesh-checks.json](../interface/buttons/mesh-checks.json). No firmware compiler or printer is invoked.
