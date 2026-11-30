# Cheap renderer optimizations + sensor-input rounding (branch `perf-cheap`)

Worktree: /home/andrey/_PROJECTS/watches-perf-cheap (branch `perf-cheap`, based on origin/tilted_rise 87f19af, which
contains edge-shade fully). Work only here. Never touch /home/andrey/_PROJECTS/watches (busy with 3D modelling) or
other worktrees. Rules: CLAUDE.md / AGENTS.md (static/boot memory only, no lazy allocation; side findings and
workarounds -> KAIZEN.md, laconic; sim Params changes mirrored in firmware codegen and presets).

## Background (read first)
- docs/edge-shade-session/astra-audit.md: Astra's precompute audit, written at 6df29da (before tilted_rise: the lid,
  tilted fizz, depth passes are new since). Line numbers are stale; re-verify each item against the current code.
- docs/edge-shade-session/HANDOFF.md "Perf audits": Fable's condensed list.
- STATUS.md top sections (tilted_rise state, board numbers: stand bench 41.6 fps, fizz step 2.37 ms).
- Measured 2026-11-20 on the board, still board: live IMU (inputGain 1) 53.8/52.9 fps, render 17.25/17.53 ms, push
  2.13/2.06 ms vs pinned (inputGain 0) 56.5/56.9 fps, 16.40/16.28 ms, 1.54/1.59 ms. Cause: the palette cache key is
  the exact float light (`pal.light == s.light`, render.cpp ~6969); the accelerometer path (`accelLpHz` 15.2 Hz
  two-stage LP, physics.cpp ~365; the user's look has `deadzone` 0) plus the light spring never settle to the exact
  same float, so the palette rebuilds every frame and sub-LSB shimmer marks extra tiles dirty for the push.

## Scope
A. Sensor-input rounding (the user's priority, item "2"): quantise what the renderer reads from physics/sensors so
   invisible jitter stops causing rebuilds and dirty tiles: the light angle (steps with hysteresis, step chosen so a
   step is below one RGB565 colour step on every palette row: prove it), and edge positions / other per-frame inputs
   the audits name (edge to 1/16 px, as rear shifts already are) where that removes real work. Hysteresis must not
   make a slow real tilt look steppy or lag visibly. Decide where it belongs (physics -> TubeState boundary is
   preferred so sim and firmware share it). Mirror in the sim exactly (float32 / Math.fround discipline as the rest;
   parity rules in STATUS/KAIZEN). If a light deadzone or the accel LP is the cleaner lever, argue it with numbers.
B. Cheap, preferably byte-exact items (verify each still applies on the current code; skip with a reason if not):
   1. Skip the tube-back fill under the guaranteed opaque liquid body (Astra #3, Fable agrees): exact dead-store removal.
   2. Fizz depth colours (cRim/cBlick per level x row) rebuilt only on palette invalidation, not per frame (Astra #6).
   3. Wet-share and tick/label plans kept across frames, rebuilt on changed inputs (Astra #4).
   4. Residue row constants / settled visibility cached (Astra #7), if still cheap after the tilted_rise changes.
   5. Hash only tiles that can have changed (Fable).
   6. Soft-edge ramp + glow alpha from a phase table (Fable; Astra #2 is the cache variant): only if exact or the sim
      mirrors it with 0 px > 12/255 and the visual change is nil.
   7. Other cheap memo items from Fable's list (per-frame plans, bubble squash table, band rows memo, skipping a frame
      with no physics step and no input change) if they are small and safe.
   Out of scope: the "keep the pre-fizz image" change, rear-digit run reuse (big PSRAM planes), fizz-step physics work
   (the tilted_rise session owns that), BACKLOG behaviour items.
   Keep changes local and minimal: the tilted_rise branch may still get commits and this branch will be rebased.

## Exactness
Items in B must keep output byte-identical to 87f19af (check_render_frames incl. --tiles, check_board_render 320w8-8
strip / --tiles / --tiles --push-lens, 240f, amoled191, check_fizz_steps, check:meniscus, check_mirrors, sim tsc/build,
check:presets). Item A changes pixels by design: sim and firmware must stay equal to each other (host checks 0 px
> 12/255, ideally byte-equal), and you must show the change vs 87f19af is invisible (max per-pixel delta, count).
Commit A separately from B (one commit per item or small group is fine), so each can be measured and reverted alone.

## Board
lcd316@320w8-8, the board is yours (skill firmware-e2e; tools/e2e.sh, bench.py, compare-device.py; flash builds need
PLATFORMIO_PACKAGES_DIR=~/.platformio/packages-lcd316, flash.sh sets it). The port may be held by the user's browser
(sim Web Serial in Chrome): if it is busy, stop and report rather than killing anything. Before the first flash read
the user's look (`p?` via tools/device.py) and save it to docs/perf-cheap/board-look-before.json; restore it after
every flash that drops NVS and diff `p?` (docs/edge-shade-session/restore.py <look.json> <port>, run from firmware/).
If the board stays in download mode after a flash: `~/.platformio/penv/bin/python
~/.platformio/packages-lcd316/tool-esptoolpy/esptool.py --port <p> --before no-reset --after watchdog-reset chip-id`.
Measure: baseline 87f19af vs each step: pinned bench (fixed pose) for B; for A a still board with the live IMU
(inputGain 1) vs pinned, alternating runs, as in the 2026-11-20 measurement; plus one motion run (swing / tilt tool)
to show motion is not worse. Stage costs (--stages) where useful. compare-device at the end. Leave the board on the
final build with the user's look.

## Deliver
Commits in this worktree (trailer `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`), not pushed. STATUS.md
section on top for this branch. Report: per item done/skipped (reason), design of A (step size, hysteresis, proof
of invisibility), verbatim check results, board numbers before/after (fps, render, push; live-IMU still, pinned,
motion), memory deltas (RAM/IRAM/flash). An Astra review (Codex) follows, so make the commits reviewable.
