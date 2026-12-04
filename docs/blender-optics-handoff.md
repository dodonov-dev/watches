# Blender optical bench handoff

Continuing on another PC: start with [the transfer and next-phase checklist](optics-next-pc.md).

## Purpose and current state

Build an independent optical reference for the liquid watch. The user currently judges
liquid appearance by experience and a few physical vials, and wants to explore lenses,
glass thickness, objects and 2D images behind glass, and liquid appearance with AI help.
The agreed direction is Blender with Cycles, driven by Python; MCP is optional for
interaction with a running Blender session.

Phase one is implemented in `tools/optics/`: the display/solid-rod scene, optional
cover and mask, independent camera/assembly angles, diagnostic and imported images,
and rendered-image optical checks. See `tools/optics/README.md` for commands and
`docs/optics-phase1/` for retained results. The separate hollow-vial scene and liquid
motion are still pending. Blender 4.0.2 was installed by the user; its CPU render
smoke check passed. MCP is not configured or required.

- Date: 2026-12-04.
- Branch: `blender-optics-bench`.
- Worktree: `/home/aadod/_PROJECTS/watches/.claude/worktrees/blender-optics-bench`.
- Base: `2aeee1c` on `surface-corrections`, the user's current committed checkout.
- The parent checkout's untracked editor settings and film photos were not copied.
- Work in this worktree. Keep firmware, board settings and the existing simulator
  unchanged during the reference-bench work.

## Why this approach

The housing uses build123d for geometry, PyVista/VTK for previews, and some
trimesh/manifold3d operations. Reuse appropriate exported housing geometry later,
but use Cycles for the optical reference. Ordinary CAD previews are not evidence
for transmission through a thick glass wall or liquid.

The current simulator has real optical components: Snell refraction, Fresnel
reflection and Beer–Lambert absorption. Its cylinder trace follows a single
transmitted path and omits internal reflected paths; its material layer derives
parameters for an artistic renderer with deliberately adjusted dynamics. An
independent 3D reference can help identify which visual cues that renderer needs.
Do not tune the new reference to reproduce the existing approximation by default.

Python scripts and explicit configuration are the source of truth. They should
build the scene from a clean state, render images and save an inspectable `.blend`.
MCP may execute those scripts, inspect the scene and return previews. Persist useful
interactive changes back into code/configuration so the next run reproduces them.

Mitsuba 3 is a credible Python rendering alternative, but do not build a second
backend now. Reconsider only if a concrete limitation of Cycles blocks the task.

## Two scenes

### Reference vial

A real hollow tube containing a liquid volume, air above it, a shaped meniscus,
optional immersed bubbles, and rear graduations or an image. Start with one tube
and a simple controlled light. Provide an opaque 3D object behind it as well as a
2D target, so refraction can be inspected independently of the watch graphics.

Explore wall thickness, liquid absorption, curvature, backing distance and viewing
angle. The first liquid surface is prescribed geometry. Its shape is an explicit
input, not a claim that Blender has solved wetting equilibrium. Add a flat-surface
case before introducing a curved meniscus. Add bubbles after the vessel works.

### Display through the physical rod

An emissive rectangular image plane represents the display. Place the actual solid
acrylic half-round in front of it, with independently specified cover layers, air
gap and mask. Import a screenshot from the existing simulator as the texture.
The liquid in this scene is already drawn on the display; do not insert an extra
physical liquid volume between the screen and rod.

Provide a diagnostic grid, digits and thin lines before trying a full watch frame.
Compare the bare display against the rod at normal and oblique views. Historical
hardware notes mention 6 mm and 8 mm half-rounds; use these as candidate cases,
and verify the active assembly's dimensions before calling a result calibrated.

## Inputs and outputs

Use a small JSON configuration with explicit units and documented conventions.
Distinguish measured values from nominal material values and exploratory settings.

| Group | Inputs |
| --- | --- |
| Geometry | Tube outer diameter, wall and bottom thickness, length, fill level, meniscus shape; rod profile and dimensions |
| Optical materials | Refractive index of each medium, liquid absorption coefficients, optional scattering and surface roughness |
| Objects and backing | Image path, physical dimensions, placement, reflective versus emissive material; optional 3D test object |
| Assembly | Cover thickness/index, each air gap, mask opening, rod alignment |
| View and light | Camera pose and projection, vessel pose, light position/size/intensity, environment, exposure and colour transform |
| Rendering | Resolution, sample count, seed, bounce limits and denoising setting |

Keep camera elevation independent of stand tilt. Fix camera, lighting, exposure and
colour management across a comparison unless one of them is the tested variable.
Use a documented conversion from millimetres to Blender coordinates; absorption
coefficients must use the corresponding inverse length unit. Merely changing the
unit label must not change optical depth.

Layout (rod scene and comparisons implemented; vial is the next phase):

```text
tools/optics/
  README.md             setup, version, commands and conventions
  scene.py              Blender entry point and scene construction
  compare.py            batch variants and labelled comparison sheets, if needed
  configs/              small reproducible baseline and comparison cases
  assets/               small diagnostic targets or generation code
  out/                  generated renders, .blend files and run metadata
```

Each run should save its resolved configuration, Blender version, render device,
settings and source revision alongside the images. Keep large generated outputs
ignored; retain selected review images with their configurations. Fail clearly on
missing assets, invalid dimensions or unavailable requested render settings.

Current command interface:

```bash
blender --background --python tools/optics/scene.py -- \
  --config tools/optics/configs/rod.json --out tools/optics/out/rod
```

## Optical correctness

- Model actual wall thickness and explicitly account for air–glass, glass–liquid
  and liquid–air boundaries. Verify the chosen Blender version's handling of
  adjoining refractive media. Avoid accidental air slivers, duplicate interfaces
  or blindly overlapping meshes. Use a simple layered test before the full vial.
- Inspect normals and mesh smoothness. Refine curved geometry until visible
  refraction stops changing materially; faceting can create false stripes.
- Use volume absorption for depth-dependent liquid colour. Surface tint alone
  cannot establish the expected darkening with optical path length.
- Confirm enough transmission bounces for the wall/liquid stack. Black regions
  may indicate terminated paths or wrong interfaces rather than the intended look.
- Treat caustics and dispersion as features to verify, not automatic guarantees
  of a renderer advertised as physically based. Record relevant settings and
  limitations. A colour-fringe study needs verified wavelength-dependent refraction.
- Compare a sufficiently sampled raw render against denoised output before judging
  small meniscus highlights, bubble rims or fine lines. Denoising can alter them.
- An image plane is suitable for the overall appearance study. Predicting actual
  display pixel/subpixel stripes requires the panel layout, sampling and optical
  geometry to be modelled explicitly; a smooth texture does not establish that result.

## Implementation sequence and acceptance

1. Inspect available Blender installations and hardware. Choose and record a
   supported version. Establish background Python execution and a small Cycles
   render before considering MCP. Keep dependencies local to this workflow.
2. Build the diagnostic image plane and solid rod scene. Check the no-rod baseline
   and a zero-contrast interface case (equal refractive indices), then compare
   near-axis magnification against the existing analytic rod model under matching
   geometry and camera assumptions.
3. Build the hollow vial with clear liquid and a flat surface. Check correct media
   transitions and finite wall thickness, then add coloured absorption. A simple
   slab test should show decreasing transmission as absorption or depth increases.
4. Add the prescribed meniscus and immersed bubbles. Produce labelled comparison
   sheets varying one parameter at a time: wall thickness, absorption, viewing
   angle, then screen gap for the rod scene. Include normal and desk-view angles.
5. Match one physical vial under repeatable lighting and camera pose. Use existing
   photos as qualitative references first. Request missing measurements only when
   needed for calibration; keep the exploratory bench useful meanwhile.
6. Deliver runnable scripts/configs, a saved Blender scene, selected comparison
   images, commands, and a short account of verified behaviour and remaining
   mismatches. Rebuild a baseline from a fresh Blender process and verify that the
   resolved settings and result agree within render noise.

Acceptance is a repeatable optical experiment that the user and AI can inspect and
vary, with visible distortion of 2D/3D targets through the glass and depth-dependent
liquid colour. Calibration against one vial is a separate, clearly identified
milestone if physical measurements are unavailable. Renderer plausibility alone
does not validate the actual assembly.

## Scope and later work

Begin with static appearance. Fluid motion, contact-line hysteresis, foam dynamics,
inverse material fitting, automated firmware changes and a custom GUI are outside
the initial bench. Keep any unrelated ideas or necessary workarounds as short
entries in `KAIZEN.md`; do not pursue them in this task.

Future transfer into firmware must preserve the project rule: every buffer, cache
and table is static or allocated once at boot, sized for worst case, with visible
failure on capacity limits and no fallback heap. The desktop reference does not
justify changing that constraint.

## Repository references

- `liquid-watch-handoff.md`: original concept; some hardware/layout information is historical.
- `STATUS.md`: recent visual work; the checkout also contains later commits than its dated entries.
- `docs/physical-renderer.md`: physical-material mapping and deliberate compromises.
- `sim/src/material/optics/optics.ts` and `geometry.ts`: existing optical primitives and trace limits.
- `docs/physical-tube-optics.md` and `docs/physical-tube-model.py`: half-round model and assumptions.
- `docs/tilted-fizz-deskview.md`: camera/stand geometry and surface visibility questions.
- `docs/lid-fill/model.md` and `docs/lid-fill/photo-*-2026-11-29.png`: surface work and physical/board references.
- `docs/edge-shade-session/HANDOFF.md`: rod/display observations, including historical gap settings.
- `cad/desk/housing.py`, `render.py`, `smooth.py`, `rolypoly.py`: housing geometry and preview pipeline.
- `tools/setup/README.md`: existing CAD environment.

## External references

- [Blender background scripting](https://docs.blender.org/api/main/info_tips_and_tricks.html)
- [Blender Python API](https://docs.blender.org/api/current/)
- [Glass shader](https://docs.blender.org/manual/en/5.0/render/shader_nodes/shader/glass.html)
- [Volume absorption](https://docs.blender.org/manual/en/4.4/render/shader_nodes/shader/volume_absorption.html)
- [Community MCP for Blender](https://github.com/ahujasid/mcp-for-blender): add-on/server bridge,
  independent of the Blender Foundation; optional and not configured by this handoff.
- [Mitsuba Python scenes](https://mitsuba.readthedocs.io/en/latest/src/key_topics/scene_format.html)

Use documentation matching the installed version when implementing; the links
above explain the approach and do not pin a tested software combination.
