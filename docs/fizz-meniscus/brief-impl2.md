# Implementation brief: floating foam, size-dependent domes (2026-11-29)

Repo /home/aadod/_PROJECTS/watches, branch fizz-light at d438da4 (+ docs only). Sim (TypeScript, sim/) and ESP32-S3
firmware (firmware/) must stay in parity. Read first: CLAUDE.md, docs/fizz-meniscus/model.md (what d438da4 built),
astra-model2.md (placement, S vs U, routes), astra-model3.md (the shape fit, the pieces, pf(b)) — this brief is the
concept owner's cut of astra-model3; where they differ, this brief wins.

## The user's request
Foam sitting on the surface is "cut" by it. Bubbles still under the surface stay round, as now. Physics may be bent
for the look: the bigger of our bubbles float as domes on the surface (like soap-film bubbles on water: a thin
mostly transparent dome, a bright thin ring at the waterline, the part under the water faded), the small ones hang
under; size-dependent in absolute terms (all big -> all domes, all small -> none; fizzSizeVar spreads them).

## Concept (build this)
1. New param `fizzFloat` (G, 0..1000, step 1; preset default 0). b = G (r_mm / capLength_mm)^2, r_mm from the bubble's
   radius in design px x the existing mm/px (DESIGN_MM_PER_PX), clamp b to 10. G 0 must reproduce d438da4 byte for
   byte (sim and firmware; prove it). Params mirror: memory rule — sim/src/params.ts (+ UI slider in the fizz
   group), schema bump + migration, firmware/tools/gen_params.py FIELDS, presets/1.json, `npm run dump:presets`,
   gen_params regen, render.cpp. Grep the whole repo for another fizz param to find every place.
2. Shape per size class (fizzV32's 12 classes, or per bubble if radius is continuous: check), recomputed only when
   G, fizzSize, fizzSizeVar or capLength change: Astra's Chebyshev fit (H, rho, d, R_f, m; rho0 unused) with her
   b < 0.01 continuation, then F, eta, v, C (astra-model3 §5-6). Float32, same order of operations both sides, a
   static table (firmware: no lazy allocation; small, internal RAM is tight ~2.7 KB free: put tables where the
   existing fizz tables live).
3. Activation, stateless: act = smoothstep(clamp(1 - |f.x - x_target| / r, 0, 1)) for a parked bubble (life != 0), 0
   for a rising one; b_draw = b x act drives every piece's geometry and weights. So a bubble arriving on the surface
   morphs from today's round disc continuously, and a rising bubble is exactly today's path. (No chi blend of old and
   new: at b_draw -> 0 the pieces below must reduce to today's drawing exactly; make that true, then G 0 and rising
   bubbles are byte-identical.) If x_target is not cheaply available at draw time, propose the cheapest continuous
   substitute before building.
4. Park position: pf(b) = (1 + v_s) / 2 + D C (astra-model3 "Park position"), using b (not b_draw: the stepper's
   target must not depend on its own distance), in catch, settle and the endpoint rule, sim and firmware, so the
   stepper's parity holds (check_fizz_steps). b 0 -> today's lidFoamPf exactly. Only where the lid is on (pf exists);
   without a lid keep today's placement and draw the pieces with the lid-less chart's level = the surface front.
5. Pieces (one sprite pass per bubble, on the existing analytic path of d438da4 — DiscRow / discRowT — extended; masks
   stay for round bubbles), all translated by the bubble's Δx = f.x - x_target:
   a. Cavity: Astra's ellipsoid surrogate (lateral m r, axial a_x per route, centre c_j, clip X_j ∪ the waterline
      disc), the route by d438da4's existing sF lerp between the wall and the surface projections (do not build two
      separate route sprites). Contrast x (1 - 0.90 q), q = smoothstep(clamp(F / 0.5)) with F from b_draw; surface
      share keeps d438da4's x (1 - sF R). Ring / core / pinpoint / fizzPhys light as today on the cavity.
   b. Waterline ring: the outline of E(L_a, K rho r, rho r) (one ring, the dry-air chart, for all k), stroke width
      min(0.45, 0.18 rho r) px with coverage, near half (toward the viewer, lower on screen) 0.70 q, far half 0.35 q,
      in the lid's light colour (the colour the underside band / blick use).
   c. Dome: spherical cap through dry air (c_a, a_x,a, a_y,a, clip X_a ∪ the waterline disc): outline 0.12 q in the
      bubble rim colour, interior 0.025 q tint toward the light colour, a soft highlight 0.30 q (centre L_a + 0.7 J_a F r,
      radii 0.25 rho r lateral, 0.2 J_a F r axial, clipped to the dome) in the light colour. No lid transmission loss,
      no band veil on the dome (dry air).
   Composite: cavity, film, highlight, ring — as one write per pixel where possible (memory: two same-direction writes on
   one pixel cost parity, compose first). Support bounds: the union of pieces (the dome must not be cropped to the old
   disc); the plan's bbox grows accordingly.
6. Pose constants (T, K, J_a, J_w, K_w, J_s, delta_w, T_w) per frame with the existing lidFoam (lidLaw.ts /
   lid_law.h), float32, check_lid_law pins.

Out of scope (write to KAIZEN.md laconically, do not build): front foam's placement vs its physical wall image
(astra-model2: the drawn disc sits ~0.5 r high), bright rings overwriting the meniscus underside band (fizzEndClampX
veil exemption), two-route double images, raft elevation.

## Checks (all must pass; report numbers)
- tsc; check_lid_law.py (new constants pinned to astra-model3's board-pose table: J_a 0.950727, K 0.327361, J_w
  0.956680, K_w 0.301574, J_s 0.329251); the shape fit pinned at b 0.01, 0.1, 1, 3, 10 against astra-model3's table
  (tolerance 1e-3).
- check_fizz_steps (--sim, --free, --reference --tiles): stepper parity with fizzFloat 0 and > 0.
- test_compare_device.py: board-look-7 replay; the foam scene at fizzFloat 0 (must equal d438da4's native output
  byte for byte: build d438da4 natively for the reference) and at fizzFloat 220 within 12/255; control: the scene at
  220 vs 0 must differ visibly.
- check_render_frames, check_board_render.py, check-meniscus.cjs.
- Pictures for the concept owner (scratchpad: /tmp/claude-1000/-home-aadod--PROJECTS-watches/a5f31284-053e-4e4d-8543-ab33bae2a0f3/scratchpad/float/):
  the foam scene with board-look-7 at G 0, 110, 220, 440, zoomed x6 (zoom.py in the scratchpad), and a sweep of one
  large bubble arriving at the surface (act 0 -> 1), sim and native side by side.
- Firmware: pio build for env lcd316 (tools/flash.sh's build without flashing, or pio run -e lcd316), report IRAM /
  DRAM deltas. Do NOT flash; do NOT commit (the concept owner reviews, commits and flashes).

Report: what you built (files), any place you deviated from this brief and why, check results, sizes, picture paths.
