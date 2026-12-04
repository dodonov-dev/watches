# First optical models

Blender 4.0.2 / Cycles CPU, 96 samples, fixed lighting and exposure, no denoising.
These are exploratory models of a display behind an ideal acrylic half-round.
They do not yet contain a simulated liquid volume.

- [Geometry comparisons](geometry.png): bare display, 6/8 mm diameter, air gaps and cover glass.
- [Angle comparisons](angles.png): side views, view from above, desk tilt and a mask.
- [Image import](image.png): the existing project reference picture displayed behind acrylic.
- [Render inputs and provenance](runs.json): 14 resolved cases, including exact scene-builder hashes.
- [Optical validation](validation.json): numerical measurements from Cycles renders and saved-scene check.

The saved editable scenes are in `tools/optics/out/phase1/<case>/scene.blend` in
this worktree. Start with `rod8/scene.blend` or `desk15/scene.blend`. Their textures
are packed. The generated scenes and full-resolution EXRs are ignored by Git;
the [bench README](../../tools/optics/README.md) explains how to rebuild them.

## What the first results establish

| Ideal case | Rendered central magnification | Analytic prediction |
| --- | --- | --- |
| 8 mm rod, 0.05 mm gap | 1.5035× | 1.5037× |
| 8 mm rod, 0.50 mm gap | 1.6395× | 1.6396× |
| 8 mm rod, 1.00 mm gap | 1.8229× | 1.8227× |
| 6 mm rod, 0.50 mm gap | 1.6965× | 1.6964× |
| 8 mm rod, 0.50 mm air plus 0.70 mm cover | 1.8094× | 1.8092× |

All five cases agree within 0.02%. The identity and mesh-refinement checks pass.
A saved scene reopened in a fresh Blender process reproduced identical PNG pixels,
and the display texture was verified to be packed into the file. Camera orientation
checks cover four oblique poses; the final comparison sheets were visually inspected.

The image-plane examples show how much a real rod can stretch an already-rendered
liquid picture. The angle comparisons also show why matching only the front view
cannot establish the desk-view appearance. These observations concern ideal optics:
surface defects, spectral dispersion, actual subpixels and measured hardware
dimensions are not included.

Next: a separate hollow vial with clear/absorbing liquid, followed by a prescribed
meniscus and settled tilt poses. Dynamic liquid motion remains a separate phase.
