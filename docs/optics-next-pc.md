# Continue the optical bench on another PC

## Transfer and checkout

Continue branch **`blender-optics-bench`**. Phase one is committed as `2ce6ccd`;
this checklist is a subsequent commit. The user will push the branch to the existing
`origin` (`https://github.com/dodonov-dev/watches`). The assistant's push did not run:
automatic approval review rejected it because destination trust was not verified.
No remote publication is claimed.

On the current PC, push from the dedicated worktree after this checklist is committed:

```bash
git push -u origin blender-optics-bench
```

On the next PC, from the existing repository, if this branch does not yet exist locally:

```bash
git fetch origin
git worktree add --track -b blender-optics-bench ../watches-blender-optics-bench origin/blender-optics-bench
cd ../watches-blender-optics-bench
```

If the branch already exists locally and is not checked out elsewhere, use
`git worktree add ../watches-blender-optics-bench blender-optics-bench` instead.
The original absolute path in the handoff describes the old PC; use the new
worktree's location for all subsequent work.

Everything needed to rebuild phase one is committed: scripts, baseline config,
the reference image, comparison sheets and numeric reports. Generated `.blend`,
EXR and per-case output files under `tools/optics/out/` are intentionally ignored
and **will not arrive through Git**. Rebuild them below. The untracked film photos
and editor settings in the old parent checkout were not included and are not needed.

## Environment and first checks

The validated environment is Ubuntu 24.04 with Blender **4.0.2**, CPU rendering.
`scene.py` currently accepts Blender 4.0.x only. Do not silently run an unrelated
Blender version: install a compatible version or explicitly port and revalidate
the builder first. No MCP connection, CAD environment or GPU driver change is needed.

On Ubuntu/Kubuntu 24.04:

```bash
sudo bash tools/setup/blender-sudo.sh
sudo apt-get install python3-pil fonts-dejavu-core
```

The second command supplies the comparison-sheet dependencies that were already
present on the original PC. The installer targets 24.04; do not run the repository's
full 26.04 firmware/CAD setup to provision this bench. On another OS/version, use
its appropriate installation method and preserve the validated Blender API version.

Then, without sudo:

```bash
/usr/bin/blender --version
bash tools/setup/blender-sudo.sh --check
/usr/bin/blender --background --factory-startup -noaudio --threads 4 \
  --python-exit-code 1 --python tools/optics/validate.py
```

Use the actual Blender executable path if it differs from `/usr/bin/blender`.
The installer check assumes that path; the renderer accepts a direct executable
invocation and `compare.py` accepts `--blender PATH`.

The optical tests render a coordinate-encoded target and compare actual Cycles
output with the existing analytic rod model. Expect `OPTICS_VALIDATION_PASS` and
`tools/optics/out/validation/report.json`. The original five magnification cases
agreed within 0.02%; enforced tolerance is 0.3%. Cross-machine results need not
be bit-identical. Do not loosen a failed tolerance without finding its cause.

## Rebuild and inspect

```bash
python3 tools/optics/compare.py --group geometry
python3 tools/optics/compare.py --group angles
python3 tools/optics/compare.py --group image
/usr/bin/blender tools/optics/out/phase1/desk15/scene.blend
```

The output contains 14 distinct cases with packed textures, PNG, scene-linear EXR,
resolved config, run metadata and `.blend` files. F12 renders the opened scene.
The `Assembly (rotate to tilt)` object moves the rod and screen together; camera
position is independent. See [the bench README](../tools/optics/README.md) for all
coordinates, parameters and limitations. The presentation renders include reflected
paths; the numeric analytic comparison isolates transmission.

The current angle examples demonstrate **optical tilt only**. The green liquid
reference example is a 2D image behind acrylic, not a liquid simulation.

## Next modelling phase

Build the **separate physical-vial scene**. Preserve the existing rod scene and its
validation as a working reference. Start with one vessel, a flat liquid surface,
clear liquid, a backing grid and a small opaque 3D object behind it. Use explicit
millimetre dimensions and nominal indices, identifying every unmeasured input.

1. Establish the glass/air/liquid interface representation for Blender 4.0.2 with
   simple layered geometry. Check equal-index identity and refraction before using
   a hollow tube. Avoid coincident duplicate surfaces, false air gaps or unexplained
   overlapping refractive solids. Confirm the semantics instead of assuming them.
2. Model finite side-wall and bottom thickness, the liquid volume and the air above.
   Keep the display-behind-rod and actual-liquid-vial cases distinct.
3. Add volume absorption with explicit inverse-length units. Validate a simple
   slab against Beer–Lambert transmission; vary depth and absorption separately.
   Keep illumination, exposure and colour management fixed for comparisons.
4. Produce a small comparison sheet: clear versus tinted liquid, two wall
   thicknesses, front and elevated views. Save reproducible configs and `.blend`
   files. Review geometry and optics before adding bubbles or decorative lighting.
5. Add a prescribed meniscus and settled tilt poses. Keep liquid volume conserved;
   distinguish the prescribed meniscus model from a solved wetting equilibrium.
   Match one real vial when its geometry, camera pose and lighting are available.

Only then consider dynamic tilt: a scripted container motion, a cached fluid
simulation, and a rendered animation. A useful experiment is upright to 30 degrees
in 0.5 seconds, hold for 2 seconds, then return, with two viscosities. This is a
proposed experiment, not implemented behaviour. Validate millimetre-scale wetting,
resolution and surface tension before treating the motion as a physical prediction.

## Working constraints

- Keep code/configuration as the reproducible source; MCP remains optional.
- Continue in the dedicated worktree. No firmware changes, flashing or board-look
  updates are required for these reference scenes.
- Record unrelated ideas and workarounds briefly in `KAIZEN.md` without pursuing them.
- If results are later transferred to firmware, preserve static/boot-only allocation,
  worst-case sizing and visible failure on capacity limits.
- Retain selected review images/reports in Git; keep large regenerable outputs ignored.
  Update `STATUS.md` and the handoff at the end of the next phase.

Further context: [original handoff](blender-optics-handoff.md),
[phase-one findings](optics-phase1/README.md), and
[renderer commands and conventions](../tools/optics/README.md).
