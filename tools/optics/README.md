# Blender optical bench

Phase one models a 2D display behind a solid acrylic half-round, including camera
angle, assembly tilt, an optional display cover and a side mask. It is an independent
Cycles reference for the watch optics. Liquid volumes and fluid motion are later
phases; the reference-image example is a picture displayed behind acrylic.

Implemented and checked with Ubuntu Blender **4.0.2**, CPU rendering. The builder
currently accepts the 4.0.x API; other versions require validation before use.
The dimensions and PMMA index are exploratory/nominal, not measurements of the
current hardware. The existing firmware and simulator are unchanged.

## Run

From the `blender-optics-bench` worktree:

```bash
/usr/bin/blender --background --factory-startup -noaudio --threads 4 \
  --python-exit-code 1 --python tools/optics/scene.py -- \
  --config tools/optics/configs/rod.json --out tools/optics/out/rod
```

Open the editable result as your normal user:

```bash
/usr/bin/blender tools/optics/out/rod/scene.blend
```

The scene opens in camera view. Use F12 for the Cycles render; NumPad 0 toggles the
camera view. Select `Assembly (rotate to tilt)` to rotate the display, cover, mask
and rod together. Save interactive experiments to a separate file and copy useful
settings back into JSON. The builder resets Blender to an empty scene; use a fresh
background process for reproducible runs.

Each output directory contains:

- `scene.blend`: editable scene, with image textures packed into the file.
- `render.png`: Standard view transform, fixed exposure, no denoising by default.
- `render.exr`: 32-bit scene-linear radiance for numeric inspection.
- `config.json`: resolved configuration; all dimensions and controls are explicit.
- `run.json`: Blender/version/device, code hash and Git revision/dirty state,
  camera framing, rod mesh checks, image hash where applicable, and elapsed time.

Large outputs stay in ignored `out/`. Selected comparison sheets and numeric
results are kept in `docs/optics-phase1/` after review.

## Comparisons

System Python needs Pillow; it is already present on the inspected host. Blender's
Python includes NumPy. No pip environment or MCP server is needed.

```bash
python3 tools/optics/compare.py --group geometry
python3 tools/optics/compare.py --group angles
python3 tools/optics/compare.py --group image
```

Omit `--group` to render all groups. Outputs go to `tools/optics/out/phase1/`:

| Sheet | Cases |
| --- | --- |
| `geometry.png` | Bare display; 6 and 8 mm rods; 0.05, 0.5 and 1 mm gaps; 0.7 mm cover |
| `angles.png` | Normal and 15/30 degree side views; 25 degree elevated view; desk tilt; mask |
| `image.png` | Existing liquid reference image without/with the rod, and at a side angle |

The comparisons use identical lighting, exposure and target dimensions except for
the variable named in each caption. Diagnostic target squares are 1 mm;
the bottom strip alternates every 0.25 mm. Coloured lines are fixed target markings,
not simulated wavelength dispersion. Fine structures are useful for examining
distortion and aliasing, not a reconstruction of actual LCD subpixels.

Batch controls: `--samples 96`, `--threads 4`, `--out DIR`, `--blender PATH`.
Each case has its own `input.json`, Blender log and saved scene. Rerunning rebuilds
the requested cases. A failed render raises an error pointing to its log.

## Configuration and coordinates

Copy `configs/rod.json` and change its values. Unknown/missing keys, invalid ranges,
missing image files, and unsupported exact-contact geometry fail explicitly.

- One Blender unit is **one metre**. JSON lengths are millimetres, converted once.
- X runs across the rod, Y along its length, Z from the emitting plane towards the viewer.
- The display emitting plane is Z=0. `rod.gap_mm` is the air gap from the **cover top**
  to the rod's flat base; with no cover it is measured from the emitting plane.
- A cover's bottom face is the emitting substrate. Its top/sides are dielectric;
  there are no duplicate coincident glass/display faces at the bottom.
- A positive rod gap is required. `0.05` mm is the near-contact comparison; it is
  not silently substituted for zero. Actual index-matched/adhesive contact is later work.
- `camera.across_deg` moves the eye sideways around the rod. `elevation_deg` moves
  it above the assembly. The orthographic camera targets the emitting-plane centre.
- `pose.stand_tilt_deg` rotates the assembly about X: negative tilts its top away.
  The desk case uses camera elevation +25 degrees and stand tilt -15 degrees.
- `camera.ortho_height_mm` fixes the visible vertical extent; image aspect determines
  the horizontal extent. No finite-pupil or focus model is included.
- `rod.arc_segments` controls the semicircle mesh. Analytic radial shading normals
  keep the curved surface smooth while retaining sharp base and end boundaries.
- The optional mask is an ideal opaque pair of side strips at the cover level,
  not a reproduction of the complete housing or its aperture tolerances.

For your own screenshot, set `display.target` to `image` and `display.image_path`
to its path, relative to the config file (absolute paths also work). Set physical
display width/height to the area represented by the image. The full image maps to
that rectangle; mismatched aspect ratios stretch it. PNG/JPEG colour is interpreted
through Blender's image colour space, normally sRGB. Export the screen's original
pixels rather than a photograph through the rod to avoid applying lens distortion twice.

## Validation

```bash
/usr/bin/blender --background --factory-startup -noaudio --threads 4 \
  --python-exit-code 1 --python tools/optics/validate.py
```

These are rendered-image tests, not just a second evaluation of the same formula.
An emissive target encodes source X in red and a constant reference in green.
The R/G ratio of the linear EXR recovers the source coordinate, cancelling Fresnel
attenuation. Dark surroundings and zero reflected-path bounces isolate transmitted
paths for comparison with `docs/physical-tube-model.py`. The presentation scenes
retain reflections and studio lighting.

Checks include bare-display and IOR=1 identity; 6/8 mm rod magnification at different
gaps; cover-glass optical thickness; exact Snell source positions near the axis;
closed, outward-facing rod geometry; mesh refinement; and a same-seed scene rebuild.
`out/validation/report.json` records results. Near-axis magnification must agree
within 0.3%; the 256-to-512 segment refinement must move sampled source positions
by less than 0.001 mm. These checks do not establish accuracy at every edge or pose.

The phase-one results put the 8 mm / 0.5 mm case at about **1.6395×**, versus
**1.6396×** analytically. With a 0.7 mm, n=1.5 cover it is about **1.8094×**, versus
**1.8092×** analytically. These are ideal optical results, not measured hardware values.

## Next phase

Build the separate hollow-vial scene with a flat liquid surface and explicit
glass/liquid boundaries; validate absorption before adding a prescribed meniscus.
Then add settled tilt poses and, separately, dynamic liquid simulation. Current
tilt examples rotate the physical optics; they do not simulate liquid motion.

Dispersion, real subpixel geometry, surface defects, diffusers, contact-angle
hysteresis and calibration to physical vials remain outside phase one.
