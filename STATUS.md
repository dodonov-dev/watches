# Liquid Watch — STATUS

## Blender optical bench phase one (2026-12-04)

- Continue on the next PC: [docs/optics-next-pc.md](docs/optics-next-pc.md) covers checkout,
  Blender/Pillow/font setup, regeneration of ignored scenes, checks, and the next physical-vial phase.
  User will push the branch; the assistant's push was rejected by automatic approval review.
- Dedicated branch/worktree: `blender-optics-bench`, based on `surface-corrections` at `2aeee1c`.
- Next-session brief: [docs/blender-optics-handoff.md](docs/blender-optics-handoff.md).
- Implemented: reproducible Blender/Cycles display + PMMA half-round, cover glass, mask, image import,
  independent camera and stand angles, comparison sheets and rendered-image validation.
- Commands and limits: [tools/optics/README.md](tools/optics/README.md). Selected results:
  [docs/optics-phase1/](docs/optics-phase1/). Liquid-vial geometry and fluid motion are the next phase.
- 14 presentation cases rendered and reviewed. Five central-magnification comparisons agree within
  0.02%; identity, mesh refinement, camera-up and same-seed rebuild checks pass. Saved `.blend` reopened
  in a fresh process with packed textures and identical PNG pixels. Scene outputs stay in ignored `out/`.
- Installer prepared: `sudo bash tools/setup/blender-sudo.sh` for the inspected Ubuntu 24.04 host;
  installs the distro Blender package, then checks Python and a Cycles CPU render as the invoking user.
  User installed Blender 4.0.2; the Python/Cycles render check passed. Fluid build support detected;
  fluid baking has not been tested. Firmware and the on-device look are unchanged.

_Firmware/rendering status below last updated: 2026-11-29 (lid: the warp seen through the surface, the meniscus lit at the back and both sides, reviews 6-7 fixed, board look tuned)_

## Lid fill (2026-11-27), branch `fizz-light`: the desk-view lid's liquid by absorption; on the board (lcd316@320w8-8)

- The user (black ink look, viewElevation 24): "the surface looks foggy instead of like the liquid ... surface fill
  affects only the front part to the middle". Cause: the lid's fill was surfaceBand x surfaceFill x (1 - u), whatever
  liquidTransparency: at most 0.28 on that look, a flat grey veil (luma 120-145 between a body of 18 and a back of 197).
- Physics (my ray trace and Astra's agree; docs/lid-fill/astra-model.md): under lid position u the ray refracts at the
  dish and runs to the back wall; path / 2R at the board pose 1.53 / 0.66 / 0.37 / 0.16 / 0.06 / 0 at u 0 / .25 / .5 /
  .75 / .9 / 1. Ink reads 48 / 57 / 87 / 135 / 171 / 198: its own colour at the front, thinning out to the backing at the
  back contact line. A gradient is right; a uniform veil was not, and "black to the rim" would not be either.
- Built (docs/lid-fill/model.md): sim/src/lidLaw.ts = firmware/src/lid_law.h: a 33-sample trace of the dish per pose
  step (tau, delta in 1/1024 rad steps, held against IMU noise), contactAngle and liquidTransparency; the lid's fill is
  at least keep(u) (1 - t^(q lam(u))) (the Fresnel share mirrored from the dry tube back only thins it), rear marks under
  the lid take the same path. surfaceBand / surfaceFill keep their shaded fill as a floor (a clear liquid's lid as
  before); surfaceBand scales the absorption only below 0.1. No new param, no schema change.
- Kept artistic: the back contour (the line the time is read at), the front rim, the blick (liquidHi's luma: black on a
  look with liquidHi #000000, so surfaceBlick darkens mid-lid there), the fill's colours.
- Sim on the board look: the lid 164 (back rim) .. 110 .. 75 .. 50 (front), was 132-147 flat
  (docs/lid-fill/lid-before-after.png: before | after | no marks | liquidTransparency 0.02).
- Astra: review 1 four medium (a refracted ray toward the front wall read as no liquid; a jump at the artistic layers'
  1/255 cutoff; the law looked up at the stroke's u, hw inside the front line; the parity check's job-wide tolerance),
  review 2 all settled + one medium (1/128 rad key steps showed as jumps near a grazing path: now 1/1024); review 3:
  that case settled (6/255 a re-key) + one medium (tipped far forward, e 40 / theta 80 / tau -41.26 deg, the table's back
  contact entry flipped 0 <-> 4 between two steps and the lid's back rim line with it): that entry is 0 by definition
  now; my sweep of tau -45..45 deg in 0.002 deg steps: at most 5.7/255 a re-key in that case, <= 11/255 at the extremes,
  1.6/255 at e 24 / theta 70. Not reviewed again (three rounds done): docs/lid-fill/astra-review1-3.md.
- Checks: check_lid_law (new: 305 laws and 61000 points bit for bit on the sim's tables, lidKey 16005 pairs);
  test_compare_device lid look 7 px off, ink looks 100 / 87 px off, all 0 > 12/255 (the old firmware against the new sim:
  1510 > 12/255); check_meniscus 560 native / sim frames (one lone two-step pixel from the float / double lid geometry,
  reported); lid off: check_render_frames vs 23c54f0 byte-identical; check_fizz_steps 80 of 80, --sim 27 of 27;
  check_board_render 75 of 77 as before. Build: IRAM -4 B, DRAM 0, flash +3.1 KB; PSRAM + ~0.8 KB a tube.
- Board (the user's tuned ink look, docs/lid-fill/board-look-tuned.json, stand pose pinned, fizz on): 43.2 fps / render
  22.50 ms; the per-pixel law ~0.4 ms of it; against the firmware before (20.5-21.8 ms over three runs) 0.7-2 ms slower,
  the part beyond the law's 0.4 ms not separable from run-to-run / build-layout noise (docs/lid-fill/model.md "Board").
  Left on the board: this build, the user's tuned look untouched, the clock set.
- 2026-11-27, later: the user: "shading is okay now, but too foggy, not liquid-ish; the back rim should be a little
  wider, probably by the wall wetting". Absorption kept; what fog has and a surface does not was added: the back contact
  band = 0.35 of the meniscus rise R tan(45 deg - theta / 2), 0.5..3 px (contactAngle 70: 1.2 px, 45: 3 px), and the lid's
  blick = the key light mirrored in the back meniscus, a crescent as wide just in front of the band, white through the
  panel dimmer (surfaceBlick; the user's look has it 0), each at most a third of the lid's height on a row. Rear marks
  under the lid take both. Sim a8bc44a + the firmware mirror; checks as above (check_lid_law with hm / lidRimW,
  check_meniscus 560 frames, test_compare_device 6 / 104 / 89 px off, 0 > 12/255, lid off byte-identical); build IRAM +0.
  Picture docs/lid-fill/lid-rim-gloss.png. Flashed 2026-11-28; surface params tuned on the board
  (docs/lid-fill/board-look-liquid.json, lid-liquid-look.png).
- 2026-11-28, the user's photo: "too light in the back (stays similar with a lower blick, just less glossy) and it does
  not respect wall wetting / contact angle". dd0e5bf: surfaceFill is the lid's body, a density on the liquid's optical
  depth under the lid (1 + 4 x stroke opacity x surfaceFill; the old shaded-fill floor is gone), and the light is
  weighted by the dish's slope toward the viewer (gl[], none on a flat surface, a broad sweep on a wetting one) instead
  of a fixed crescent (docs/lid-fill/model.md "Dense lid, light by the meniscus slope", lid-dense-slope.png). Flashed.
- Astra review 4 (d41f12f..dd0e5bf): no critical / high, two medium, fixed in 9c46fdc: the foam veil's lid branch still
  drew the removed linear fill and crescent (a popping bubble faded toward the old lid); check-meniscus forced
  surfaceFill 0, so the density was untested (now scenes at 0.5, lidDens asserted, mutation fails). Not flashed yet.
- 2026-11-28, a transparent look on the board (docs/lid-fill/board-look-3.json): the user: the surface is too narrow
  against the column and does not follow the wall wetting; "a little narrower and foggier is fine, but it should warp
  near the walls to almost reach the front liquid"; foam should sit more on the surface by the view elevation.
  3d6981e (maths: brief2.md, astra-model2.md; model.md last section): both contact lines imaged through the thick
  glass (lidRowsBuild: per-row s_F / s_B and chord share, keyed on pose + geometry); on the stand they meet ~4 px under
  the ring's height at the bore's edge, and past the bore the body's top edge carries on outward to the ring's height
  (held past the water's own reach). Foam's disc lifted to pf = (1 + a) / 2 - D (+0.31 r on the stand, was -0.014): a
  taste midpoint, not the full optics (KAIZEN). Picture lid-thick-glass.png.
- Review 5 (dd0e5bf..3d6981e): Astra could not run (Codex workspace out of credits; the proxy lane's token expired); a
  fresh Opus agent stood in (review5-standin.md): no critical / high; two medium, fixed: the front line past the
  water's reach; a dead frame-step assertion in check-meniscus' tau sweep (now live: 16.45/255 of 17). Astra's review
  of this range is owed.
- Checks: check_lid_law (rows bit for bit on the sim's trig, pins, water reach, pf grid); check_meniscus 564 frames, max
  9/255; test_compare_device default / board looks 5 / 14 / 15 / 19 px off, 0 > 12/255; check_fizz_steps --sim 27 of
  27, --free 25 of 25; lid off: check_render_frames vs 9c46fdc byte-identical; check_board_render 75 of 77.
  Build: IRAM +36 B, flash +2.0 KB against 9c46fdc.
- Board: flashed; the user's look with the surface tuned (board-look-3-tuned.json: contactAngle 77 -> 60, surfaceBlick
  0.1 -> 0.45, surfaceFill 0.45 -> 0.9, surfaceRim 0.65 -> 0.75; board-look-3.json is the look as found). Steady state
  ~44 fps, render 21.1 ms (86 + 91 bubbles); no A/B against 9c46fdc (KAIZEN).
- Process (the user, 2026-11-28): implementation by an Opus subagent, review by Astra via the codex CLI, Fable keeps
  taste and concept.
- 2026-11-29 (photos of the board and a real vial: docs/lid-fill/photo-*-2026-11-29.png): "the back side of the surface
  should show more, light on the sides and the back, distortion; the rim should be barely visible; the liquid warp seen
  through the surface is gone". Built (model.md "Seen through the surface", "Revised after Astra", "The sides"):
  - c2ea5df + c7d4e0d: rear marks under the lid seen through the surface: per Astra's trace the dish is a diverging lens,
    so the across warp stays about dry (lid rows 26/256 of a wet row) and the image is squashed and lifted along the tube
    toward the back line (law table dS: +9.1 / +5.0 / +2.8 / +2.0 px at u .25 / .5 / .75 / .9 on the stand), a per-column
    offset in the marks' parallax; near the surface a digit shows twice, as at a real water surface.
  - The meniscus' light per row (glR: back and sides, the dish point by the row chord's cap intersection), on both sides
    toward the walls (not only the key light's rows).
  - Astra review 6 (one medium: the keyed pose collapsed the lid near zero elevation) and review 7 (three medium: a
    grazing jump of the offsets, whole-row coverage steps, ticks mapped the wrong way) fixed (dbb3da6 and after).
  - Board look tuned with the user (board-look-5.json): surfaceRim 0.08, surfaceFill 0.3, contactAngle 50,
    surfaceBlick 0.6.
  - Cost: ~38.6 fps vs ~40-42 before on the user's look (KAIZEN: suspects, not measured).
- Open: the user's look check of the sides on the board; the warp's cost; per-row side distortion (KAIZEN).

## Fizz light (2026-11-25 / 26), branch `fizz-light` on edge-ends 41121d2: fizzPhys; board-benched (lcd316@320w8-8), look check pending

- Params v36: `fizzPhys` 0..1 (default 0, UI "· fizz physical light", after fizzBlick; a gas key). 0 = the explicit look,
  the old path byte for byte. > 0: each bubble's ring, core shift, pinpoint and tint follow the light it gets where it
  is, blended with the explicit values. Model: docs/fizz-light/model.md (Astra's physics check: astra-model.md).
  - Ring = total internal reflection: it mirrors what is beside and behind the bubble (four probes over that cone), each
    probe's light carried through the liquid (liquidTransparency -> absorption) from the bore wall, the open surface or an
    end. So in a dark liquid rings glow near the surface and the walls and fade in the depth; in a clear one little changes.
  - Pinpoint = the key light's Fresnel reflection (key = world-up from the pose along the tube, the palette's light across):
    on the upper side of every bubble on the stand, weak face-on, gone where the ink is in the way.
  - Desk-view lid: foam under it is seen from above through the surface (short view path): clear rings with glints.
  - A ring brighter than the liquid thickens toward the light, a darker one (the pale look's shade crescents) away from
    it; under fizzPhys the ring thins but never opens (core shift <= 0.6 px).
- Sim: sim/src/fizzLight.ts + render.ts step 5. Firmware: firmware/src/fizz_light.h, render.cpp planFizz / planBubbleLit
  (flash, not IRAM); the pose comes from the last fizz step (FizzLook fizzUp). Pictures (sim, old | new, the rod's stretch
  applied): docs/fizz-light/ink-lid-0-0.5-1.png, ink-tilted-0-1.png, pale-0-1.png.
- NVS: v35 blobs (732 B) migrate to v36 (fizzPhys 0); boot line `params: restored from nvs (v35 -> v36: fizzPhys 0)`.
- Checks: check_fizz_light (new: table and tone exact, frames 2e-7, fizzLit bit for bit on the sim's frames, 100000
  bubbles; ASan / UBSan clean); check_render_frames vs df7a94c default / --big-fizz / --tiles 13136 strips byte-identical;
  check_fizz_steps --reference amoled191 and lcd316@320w8-8 tiles 80 of 80, fizzPhys 1 / 0.5 strip = tiles 80 of 80;
  --sim lockstep 27 of 27, --free 25 of 25 vertical; test_params_nvs all ok; sim build, check:presets, check:materials
  1145 / 0, check:imu.
- Astra: review 1 two medium (an interrupted v34 -> v35 migration's blob was dropped by the v36 loader: the loader now
  takes a newer layout's blob by size + v under any older CRC, v33..v36; rows the lid does not cover took the lid's tilted
  plane for their rays: axial there), review 2 both settled, nothing else at medium or above
  (docs/fizz-light/astra-review1.md, astra-review2.md).
- Board (lcd316@320w8-8, the pale look docs/edge-shade-ends/board-look-before.json, stand pose pinned, 100 + 18 bubbles,
  medians of 3 runs x 5): fizzPhys 0 53.2-53.3 fps / render 18.2 ms; fizzPhys 1 52.1 fps / 18.61 ms (+0.39 ms) and, the final
  build, 51.6 fps / 18.77 ms (+0.57 ms, runs 0.05..0.79; the hours core 16.4 vs ~15.95 ms in both): -1.1 to -1.7 fps. The first port cost
  +0.94 ms (53.7 -> 51.0): a double-precision frame set-up (soft float), 3.6 KB of flash code refetched every frame and
  ~5.6 us a bubble (FIZZ_PROF). Now the set-up is float32 and keyed on its inputs, planBubbleLit is in IRAM (heap 29 KB
  free, was 32.9) and, firmware only, each slot's light is retaken every 4th frame (docs/fizz-light/model.md "Cost").
  Astra review 3 (medium): a reborn slot could keep the last bubble's light for up to 3 frames; the memo is now retaken
  whenever the bubble is not where it was taken (> 6 px along, > 2 px across / in depth).
  Review 4 (2026-11-27, after the Codex credits came back; docs/fizz-light/astra-review4.md): the place check and the
  radius / scene-change handling both settled, nothing at medium or above left at 2f24622.
- Left on the board: this branch's build, the pale look written to NVS with fizzPhys 1, the clock set.
- Open: the look check with the user (fizzPhys 0 / 0.5 / 1; viewElevation for the lid), live-IMU fps.

## Edge shade ends (2026-11-25), branch `edge-ends` on perf-cheap 5ef545f: edgeShadeEnd + width; board-checked (lcd316@320w8-8)

- Params v35: `edgeShadeEnd` 0..1 (default 0, UI "· edge end"), `edgeShadeEndWidth` 0.05..1 (default 1, "· edge end
  width"), after the fold cover. A perceptual fade in L*, never black, per physical row r from the outermost (before the
  bs() averaging and the lens): b the old grey band's last row (the edge run of equal rounded F0), W = max(width (b + 1),
  1), D = (1 - min(r / W, 1))^2, L*_end = L*(F0_0) (1 - 0.75 e), L*_r = L*_old - (L*_old - L*_end) D, F_r = min(F(L*_r),
  F0_r) (render.cpp / render.ts rodLightness: gamma 2.2 and cube root by fixed bisections, bit-identical); e 0 = today.
  Shading on with either strength.
- History: the side-view magnification weights (astra-model3, 0d0b835 / d313348) read as a black outline on the board
  (the user: "just shrinking the tube"), and a black edge row likewise; replaced by this fade, the count tables dropped.
- H 72, 0.4 / 3 / 0.4 (b 13), width 1, K rows 0..13 (14..35 unchanged: 164 .. 242):
  e 0.5: 94 102 109 116 122 128 133 138 142 146 148 151 152 153 (L* 39.6 .. 63.5);
  e 0.8: 63 74 85 95 105 114 122 129 135 141 145 149 152 153 (L* 25.5 .. 63.5);
  e 1:   44 57 70 82 93 104 114 123 131 138 143 148 151 153 (L* 15.9 .. 63.5); e 0: 154 x 14 (L* 63.9).
  e 0.8 at width 0.5: 63 85 105 122 135 145 152, then 154; width 0.2: 63 114 145, then 154.
- NVS: v34 / v33 / v32 / v31 blobs migrate to v35 (edgeShadeEndWidth 1; older: edgeShadeEnd 0, viewElevation 0); a
  migration's save cut between blob and CRC (a v35 blob, v 35, under an old CRC) loads and is relabelled.
- Checks: check_shade_rows lcd316@320w8-8 10701 looks, 1717916 rows, 0 differ, all pins ok; check_render_frames vs 5ef545f
  13136 strips byte-identical (e 0); test_params_nvs all ok; sim build (bundle 308 kB, as before the count tables).
- Board: v34 -> v35 migrated by itself ("v34 -> v35: edgeShadeEndWidth 1"), p? unchanged otherwise (the user's own
  edgeShadeFold 0.29 / edgeShadeEnd 0 kept); then edgeShadeEnd 0.8, width 1 set; compare-device 4 px, 0 > 12/255.

## perf-cheap (2026-11-24), branch `perf-cheap` on tilted_rise 87f19af: B (exact render memos) + A' (palette key); board-checked

- Why not A (the physics-side hold of light / skew / back tilt, commits ca2749a..86a1a01, reverted in 338b7ee): a held
  physics output feeds every hard threshold downstream (the highlight row, the edge rows' wet share, the lid's end factor),
  and each fix moved the failure (Astra reviews 1-3: a held light on the wrong highlight row at rest, a settle latching
  outside its envelope under vibration, an unstable shared exp at accelLpHz 600, a rejected material pull mutating state, a
  cap / mean cycle rebuilding the palette). The physics is 87f19af's again (no diff in physics.h / .cpp / physics.ts).
- A' (render.cpp aprime_patch.py, sim render.ts): the palette's colours are built for lightKey, the exact light in 1/8 deg
  steps, per tube as render state, re-keyed only when the exact light leaves it by 0.075 deg (float32: fabsf(light - key) >
  0.075f, key = floorf(light / 0.125f + 0.5f) * 0.125f); the palette is keyed on (lightKey, hiTop, gen, H). Every decision the
  light takes stays on the exact light, as in 87f19af: the highlight band's row (highlightTop; buildPalette's band rows and its
  tent take it), the surface blick's row, the fizz's highlight row, the inset. Colours only from the key: the Lambert weight lam
  (body shading, glassW's lam term), rowL -> bubbleRimRows, rowK. Colour bound (docs/perf-cheap/tools/palstep.cpp: the palette
  at every exact light, 1/64 deg over +-85 deg, against every key renderTube can hold for it, the same exact-light row on both
  sides): the user's look <= 1 RGB565 LSB per channel; cola <= 2 green LSB (bandRimC, 2 entries): A' moves colours by <= 2 LSB,
  a sampled max (the 1/64 deg grid reaches held offsets up to 0.0625 deg of the 0.075 deg the hysteresis allows).
  Known bound (KAIZEN): a rear tick's contrast floor can flip on a 1-LSB backing step; not reached in the evidence runs.
- Replay: the `x` dump prints the light with %.9g, an LKEY line (each tube's key after the dump's render) and a HITOP line (the
  highlight row the board computed: the LCD contracts highlightTop into msub.s, review 5); render-ref takes both as final for
  that frame; a dump or archived job without LKEY renders the palette at the exact light; the host checks that render the
  native renderTube alongside ask for the live rule ('live'). render_seq_reset clears the keys (`X` repeatable). The sim's
  highlightTop is render.cpp's float32 expression, uncontracted (live parity: an ulp apart at an exact boundary).
- Evidence vs 87f19af (noise.cpp / cmp.py, the board's recorded rest noise, lcd316 tiles, the shown rows, fizz off; the user's
  look = board-look-before.json): same-instant max 8 / 5 / 8 / 0 /255 and 0 px > 12/255 (user's look stand / flat, cola stand /
  flat); outside the old's last-second range 19.3 px a frame (max 8/255, user's look at the stand: whole palette rows a key step
  apart), else 0. Palette builds a frame per tube 1.0 -> 0.02 (user's look, stand), 1.0 -> 0 (the rest). Changed px a frame:
  user's look stand hours 4.0 -> 5.6, minutes 7.2 -> 16.3 (a re-key changes whole rows by 1 LSB), flat 52.7 / 15.7 -> 7.6 / 7.1,
  cola stand 26.9 / 8.1 -> 2.7 / 2.3. A' saves the palette builds on the render cores; the push still sees the edge noise.
- B1 (7eb1585, 86a3b26, bc56999): no tube-back fill under the body's solid span; one solidSpan per band row, both ends
  clipped to [0, PANEL_W] (hspan's own clip; byte-identical for the finite extremes tried: edgeSoft 40000 / 70000, edgeGlow
  50000, edgeSoft -5; edgeSoft 3e9 hits a pre-existing float-to-int UB earlier, in both revisions), the back through one
  noinline IRAM backRow, the band's spans in the Tube. B2 (19a5e33): fizz depth colours keyed on pal.ver / shade build / H /
  fizzDepth / liquidTransparency / bubbleDark / blickC. B3 (2f898cf, 6f35940): wet share kept while every row's (ceil lo,
  ceil hi) repeats; the key written without reads on first use or a new H. Skipped (KAIZEN): hash-only-changed tiles, ramp
  phase table, tick / label plan memo, residue row constants, idle-frame skip. Astra reviews 2-4: B1-B3 pass.
- Host (HEAD): check_render_frames (strip, --tiles, also --big-fizz / --no-fizz) and check_fizz_steps (amoled191, lcd316
  tiles) against 87f19af + aprime_patch.py: byte-identical (B exact); check_board_render 320w8-8: every line as 87f19af
  (75 / 77, cola / malt); test_compare_device; sim tsc / build; check:imu.
- Builds vs 87f19af, lcd316@320w8-8: IRAM +680 B (backRow 160, the band loop, GCC re-inlining tickPx / stepFizzTube), DRAM
  bss +64 B (the band span scratch, the key), flash text +1108 B, bin +1808 B; PSRAM +460 B a tube at boot (the wet-share key
  432 B, FizzLook key +28 B); render worker stack free 844 -> 828 B.
- Board (lcd316@320w8-8, the user's look, lying on its side: along 0.07 across 0.98; one session, builds alternated 87f19af /
  HEAD / 87f19af / HEAD; bench medians of 2 runs x 5 samples each, push = the median of the samples' push too):

  | | stand pose pinned | live IMU | inputGain 0 |
  |---|---|---|---|
  | 87f19af, 1st / 2nd | 51.6 fps, 18.79 ms, push 1.50 / 51.6, 18.79, 1.50 | 41.7, 22.48, 1.74 / 41.5, 22.55, 1.94 | 46.8, 20.10, 1.05 / 47.3, 19.86, 1.01 |
  | HEAD, 1st / 2nd | 53.4, 18.15, 1.44 / 53.1, 18.24, 1.45 | 44.1, 21.23, 1.62 / 44.0, 21.25, 1.71 | 49.0, 19.11, 1.00 / 49.2, 19.04, 1.00 |

  HEAD gains about 1.6 fps at the stand pose, 2.5 fps live and 2 fps with the IMU pinned; live minus pinned render 2.4-2.7 ms
  -> 2.1-2.2 ms (the rest: this pose's sliding minutes slug and the edge noise). With medians the side-pose push of the B builds
  is no higher than 87f19af's (0.995-1.00 vs 1.01-1.05 ms pinned): the earlier +0.35 ms was the last-window value, not a
  median (review 3). compare-device on HEAD: 21 px off, 0 > 12/255. The board is left on 04a75a1 (elf 8423fe49) with the
  user's look (`p?` = board-look-before.json); the later review-5 commit changes only the `x` dump (HITOP) and the `X`
  sequence reset, not what a frame renders.

## Tilted fizz / desk view, 2026-11-23, branch `tilted_rise` 2267723, board-checked (lcd316@320w8-8)

- Lid vs tilt (4ef9323): T = (tan τ + tan(e − τ))·(1 − smoothstep(e − 5°, e + 25°, τ))·(1 + 0.2 smoothstep(0°, 30°, −τ)), τ signed.
- Review 5 (docs/tilted-fizz-review5.md, fixes bee1a78 + ac09918): δ ≤ 75°; back fade ends by the 45° clamp (e ≤ 20 bit-identical);
  ordered body bounds on every row; float32 lid rows (lid jobs: independent pipeline sim == firmware); signed fizz protrusion
  P = r(1/cos δ − 1/cos τ), skips proven by host bound asserts (FIZZ_BOUND_CHECK, 0 fails in ~45 M checks).
- Drain (fc6b813, docs/tilted-fizz-surface-model.md "Drain"): stranded foam bursts, monolayer cap (Σr² ≤ 0.82 R²), empty tube
  clears, births wait without a span. Board: wrap drain 5-6 s at 1-5 fps -> 1.96 s at ~23 ms frames; no settleFoam panic in two
  fizz_bench runs (two watchdog aborts on 4ef9323); births postponed 0.
- Stand bench (user's look): 41.6 fps, fizz step 2.37 ms (edge-shade base 2fddb7c: 50.6 fps / 1.70 ms, no lid).
- Open: look check with the user; ~1.2 ms fizz target; one 77-142 ms frame at a drain's start with ~150 live bubbles (KAIZEN).

## Desk-view lid (2026-11-22), branch `tilted_rise`, host only (docs/tilted-fizz-deskview.md)

- Params v33 `viewElevation` (deg, 0 = off, UI 0-60, Shape group, design key; every preset 0, NVS schema CRC changed: the
  board drops its blob once). Vertical only; landscape and 0 are the side view exactly.
- τ = TubeState.backTilt: poseBackTilt(pose) = atan2(z, x) clamped to [0, 45°] (physics, sim + firmware), set by main's
  physics step per tube (and seq.h). T = tan τ + tan(e − τ) (lidSlope, τ clamped again). Firmware TubeState: the four bools
  grouped at the end, so backTilt costs no bytes.
- Geometry per row (plain y across the bore, R = boreR): front = wallX − k·h − T·R − T·√(R² − y²) (the body ends there:
  `edges`), lid height 2T√(R² − y²) (0 past the bore, round ends), back apex at the centre row = xe (the time edge).
  One sqrt per row; tilt skew and across sag come with wallX. Home edge of a free slug keeps its band.
- Lid drawing (sim lid(), firmware lidRow: noinline, flash): the band's colours (surfaceTone), fill a·surfaceFill·(1 − u)
  (1 at the front line, 0 at the back), blick as today, today's rim on the front line (1 px centred), a liquid-tinted
  contour on the back line (LID_BACK_W 0.5 px, surfaceRim, light-independent). One write per pixel; several layers
  bg (1 − A) + P (no division). surfaceWidth unused by the lid.
- Marks (markFn / Mark::bandMark, BandInfo lid + rimB): past the body the rear wall is seen through the liquid path
  a·(1 − u) (not × surfaceFill), the front rim and back contour stay on top. Sprite digits take no band (as before: KAIZEN).
- Fizz (not changed): publishes surf = the FRONT arc − xs (foam parks there), strokeR = the lid height per row.
- Proof: check_render_frames (also --tiles) vs tilted_rise: 13136 strips byte-identical. check_board_render 320w8-8
  (+ --tiles), 240f, amoled191: output identical to tilted_rise; board look 0 > 12/255; new fixture
  testdata/tilted-fizz-board-look-lid.json (the look at viewElevation 20) 0 > 12/255 (worst 8 / 8 / 8 / 9). check:meniscus 521
  scenes (was 439), max 9/255: lid geometry over e 10/20/30/60 × τ 0..1.2 × across ±0.6 × fill 0.03/0.5/0.97 (back apex =
  xe, height 2T√(R² − y²), closed past the bore, nothing past the back line), fill and τ motion without a jump, marks under
  the lid at their dry share u, front rim over a black mark. check_fizz_steps --sim --free 15 of 15 vertical jobs.
  check_mirrors: the two new constants mirrored. sim tsc / build, check:presets, check:materials.
- Builds: lcd316@320w8-8 RAM −16 B (TubeState −8 B each: the bools grouped), IRAM +52 B (the band loop's call; same
  256 B block, dram0 reserve unchanged), flash +3.9 KB; amoled191 RAM −16 B, IRAM 0, flash +3.9 KB. The lid kernels in flash
  (lidRow, lidDraw noinline out of the IRAM band loop); traceFillRow's ResidueTint::at calls pinned out of line
  (residueAt: the added code had tipped GCC into inlining them, +382 B IRAM). Firmware's v31 -> v32 NVS migration dropped.
- [Sim, board look at the stand pose (along −0.966, 06:27), viewElevation 0 / 20 / 30](docs/deskview-lid.png).
  Not flashed.

## Tilted fizz point 7: depth presentation (2026-11-22), branch `tilted_rise`, host only

- Vertical only (landscape byte-identical): two passes over the pool, back half (tint level >= 2, body z <= 0) then front
  half, slot order within each (sim drawTube step 5, firmware planFizz: the tile band lists keep the plan's order). Veil
  opacity x (1 - k) for every vertical bubble (fizzVeilK: foam its surface's k, a free bubble the nearer surface's; k a
  while popping). Pinpoint weight fizzBlick (1 - zc)^2, zc = (a - z) / 2a continuous from the body (none on the back glass).
- Tint stays on the 4 cached levels: board look per level step 1/2/1 565 LSB (R/G/B, ~8/255) at every light angle, the
  pinpoint colour 1/1/1; the full front-to-back range is 3-4 LSB, so interpolation could only halve the green steps. Not
  done. Depth at wall contact: back 15 job, 92 contacts, |dz| on the contact step <= a free step's, 0 level changes there.
- Proof: check_render_frames (also --tiles) byte-identical (13136 strips, no vertical scenes); check_fizz_steps --reference: only
  'spring, vertical' pixels differ (state identical); check_board_render 320w8-8 (+ --tiles), 240f, amoled191 output
  identical to tilted_rise (76/78: cola, malt known; board look 0 > 12/255); check_fizz_steps --sim lockstep 16/16,
  --free 14/16 (the two landscape-kernel jobs, as before). Scratch native harness: front/back pair on one spot is
  slot-order invariant, the front's full ring shows over the back (before: the back's); tiles == strip on 176 frames.
- Builds: lcd316@320w8-8 RAM +0, IRAM/DIRAM +148 B, flash +264 B; amoled191 RAM +0, flash +332 B. Not flashed.

## Tilted fizz point 8: the pulse where fizz meets the surface (2026-11-22), branch `tilted_rise`, host only

- Blick in neutral room light (every preset): the band's surfaceBlick patch is grey (no hue) at the luma of the liquidHi
  colour it used to be (dimmer, liquidBright, row shaded), not liquidHi; white was too glossy (user, same day): the
  board look's blick #3c8ad3 x 0.9 -> grey 111. Foam veil by the band's full layer opacity: the blick and the rim veil a
  bubble by their drawn opacity over the pixel (footprint hw into the body too); the fill keeps its wedge (fill-only looks
  byte-identical). Vertical pop: base radius, smoothstep fade a, x [1 - C_B (1 - a)] under the band, veil x (1 - k a)
  with k = fizzEndpointK (point 5 hook, 0). Landscape pop byte-identical.
- Sim, board look, fixed clock, 40 s at 30 fps, before -> after (across 0 / 0.05): bare band static (0/255); blick patch
  B-R std 2.95 -> 0.37 / 3.00 -> 0.40, p2p 13.0 -> 2.2 / 13.1 -> 2.1; patch |B-R - bare| mean 5.2 -> 0.7 / 5.8 -> 0.9;
  band change near pops 7.07 -> 6.08 / 4.55 -> 3.16 per px; last pop frame opacity mean 0.063 -> 0.016 (max 0.18 -> 0.09).
- Parity: check_board_render 320w8-8 (+ --tiles) 75 / 77 (cola, malt), 240f 75 / 77 (1, glycerol-dark), amoled191 75 / 77
  (frizzante-big, glycerol-dark), board look 0 > 12/255; px off 10591 -> 9780, 5935 -> 5494, 5891 -> 5464 (the sim's band
  shoulder mix now rounds to 1/256 like the firmware; nocturne@240f had crossed to 16/255 without it). check:meniscus 439
  scenes, max 9/255. check_fizz_steps: fizz state 80 / 80 identical; pixels differ in blick / rim + fizz presets.
  check_render_frames (also --tiles): only fizz-on scenes and the tube sequences' blick scenes differ.
- Builds: lcd316@320w8-8 RAM +0, flash +1696 B; amoled191 RAM +16 B, flash +2236 B. Not flashed: board look and the
  bandVeil cost (a noinline call per veiled bubble pixel, one reciprocal per veiled row) unmeasured.

## Edge shade: review 8 (2026-11-21), branch `edge-shade`

- Board (lcd316@320w8-8, elf 649a1632, 5299335): flashed; the app stayed in download mode until an esptool
  watchdog-reset (as before). Same schema as 27bfab50, so NVS kept: `p?` equal to before the flash (user's look,
  edgeShade 0.7 / shape 1.5 / fold 0.4). compare-device settled: 21 px off, 0 > 12/255. The v31 -> v32 NVS migration
  was not exercised (the board was already v32).

- NVS v31 -> v32: the old blob is read into a copy and used only if the whole of it was read; the CRC is relabelled
  only after the whole blob was written, success reported only when the CRC write returns 4 (errors printed otherwise).
- gen_rod_rays.py takes PlatformIO's own parse of build_flags (ParseFlagsExtended, in order; a repeated name resolves
  last-wins as in the firmware's compile; `-D NAME=V` kept): `-DRENDER_H=240 -DRENDER_H=288 -DRENDER_H=240` generates
  the 240 pitch. render.cpp static_asserts the generated tube map's length against TUBE_COUNT; render_ab.cpp undefines
  ROD_RAYS_GEN (its own canvas: tables built at init).
- milk-big (Astra's trace): the sim's hard-edge glow (non-trace) blends with the opacity rounded to 1/256 (blend565T,
  opacityT) as the firmware's blend565: 240f milk-big 130 -> 18 px off, 0 > 12/255.
- Host: check_shade_rows 0 differ on 9 builds (generated = init tables, pins ok); check_render_frames 13136
  byte-identical (also `--tiles`); check_fizz_steps 80 / 80; check_shade_frames ok; check:layout 74; check:materials 1145;
  tsc. 38 shaded looks: 38 / 38 on all seven paths. edgeShade 0, every preset (review 7 -> now): 320w8-8 12461 -> 10591
  px off (75 / 77: cola, malt as before), 240f 7031 -> 5935 (74 -> 75 / 77: 1, glycerol-dark as before), amoled191
  6983 -> 5891 (75 / 77: frizzante-big, glycerol-dark as before). Builds amoled191 1712563 B, lcd316@320w8-8 2787583 B.

## Edge shade: review 7 (2026-11-21), branch `edge-shade`, host only (not flashed)

- Pooled plateau (Astra review 7 item 1): rays off the drawn tube and past TIR count nowhere; rows from the boundary
  nearest d_p on are ONE least-squares group, solved and clipped once (was: forced to 1 - s); a row no ray reaches takes
  the plateau's value. 72-row 8 mm tube, q 1.5, fold 0.4, K rows 0..35: s 0.9 before `26 x13 38 48 59 70 81 91 101 111
  121 131 141 150 159 168 176 184 192 199 205 211 216 220 223`, after `35 x13 38 48 ...` (rest unchanged); s 0.7 / 0.3 / 1
  unchanged (77 / 179 / 0: the clip). check:layout's oracle pools the same way (s 0.9: plateau K 35); check_shade_rows pins
  it (rows 0 / 35: 35 / 223).
- Item 3: the sim's final surface-band write blends with the opacity rounded to 1/256 (pxaT, blend565T), as the
  firmware's rowPxa: blood-big passes (6 px off, 0 > 12/255). Item 4: edgeShadeShape clamped to [0.5, 3] before the int
  cast (firmware and sim). Item 5: one float32 opacity quantiser (opacityT) for the sim's floor transparency and Mark T.
- Item 2: NVS v31 -> v32 on the device: the v31 CRC 0x6bb6cdaf with the exact blob size is accepted, edgeShadeShape set
  to 1.5, v 32, saved at once under the new CRC; a static_assert on the current CRC forces a look at it on the next
  schema change. Not run on the board (no flash this round).
- Ray tables: rod.h (rod geometry, RodRays) shared by render.cpp and tools/gen_rod_rays.cpp; the PlatformIO pre-script
  tools/gen_rod_rays.py compiles that with the build's -D flags on the host and writes the build's tables, one per
  distinct rod, as const (flash) into $BUILD_DIR/rodgen/rod_rays_gen.h (-DROD_RAYS_GEN); render_init checks the
  generated rod radius and row pitch against the build's and refuses the face on a mismatch. Without the generated
  header (host tools) the tables are built at init, one per distinct rod in PSRAM. check_shade_rows builds both and
  requires identical rows. Sizes: image +131.6 KB a distinct rod (8192 x 16 B; amoled191 1580667 -> 1712315 B, lcd316
  320w8-8 2655495 -> 2787355 B); PSRAM 256 KB -> 0 at 8-8 (2 tubes, one rod); boot: the 2 x 475 ms ray build (board,
  last round) goes away (not measured: not flashed).
- Host: check_shade_rows 0 differ on 9 builds (5943 looks each, generated = init tables, pins ok); check_render_frames
  13136 byte-identical (also `--tiles`), check_fizz_steps 80 / 80, check_shade_frames ok, check:layout 74 ok,
  check:materials 1145, tsc. 38 shaded looks (looks/shade5): 38 / 38 within 12/255 on all seven paths (blood-big
  cleared). edgeShade 0, every preset, sim vs firmware px off (round 6 -> now): 320w8-8 13954 -> 12461 (75 / 77 both:
  cola, malt), 240f 7971 -> 7031 (75 -> 74 / 77: milk-big 1 px 16/255 new, with 1 and glycerol-dark as before),
  amoled191 7935 -> 6983 (74 -> 75 / 77: cryo cleared). Builds: amoled191, lcd316@320w8-8; 288w10-8-6+t3 (3 rods,
  3043559 B) builds too.
- milk-big at 240f (edgeShade 0): 1 px 16/255 after pxaT; cleared in review 8 (hard-edge glow).

## Edge shade: perceptual profile (2026-11-21), branch `edge-shade`

- Params v32 (material schema 4): `edgeShadePow` gives way to `edgeShadeShape` q (0.5..3 in steps of 0.5, default 1.5,
  UI "· shade shape"); `edgeShade` (s) and `edgeShadeFold` kept. Astra's model (docs/edge-shade-session/astra-model.md
  section 3): target L*(x) = L*_c - (L*_c - L*_e) min(x / x_e, 1)^q, L*_c = 100 - 12 s, L*_e = 100 (1 - s), x_e = x_in(d_p);
  the rod's Fresnel transfer tau (unpolarised, per-polarisation products, relative to the centre, 0 past TIR); 8192
  midpoint rays grouped by panel row (rows from the boundary nearest d_p on: the plateau at 1 - s; a row no ray reaches
  too); a = sum tau Y_t / sum tau^2, F = clip(a^(1/2.2), 1 - s, 1) by a 24-step bisection on F^11 = a^5; a canvas row
  takes the mean of its panel rows. No library call: q by sqrt and products.
- Firmware: RodRays per tube at boot (128 KB PSRAM: sqrt(x / R), tau, tau^2 as floats, the row of each ray for an even
  and an odd row count; 475 ms a tube, doubles), RodCache (factors, sums sized for the tallest tube, abort past it).
  Rebuild only at a strength / shape / cover / position change: the ray sums in single precision on the FPU (rodSums, no
  fused multiply-add: 0 madd.s), the cover's inner ray cached per cover. Board: 7.6 / 6.8 ms (h / m) on a cover change,
  5.9 / 5.1 ms on a strength or shape change (a double-precision first cut took 159 / 147 ms). `f` prints it
  (`shade-build h last/max us (count, rays us)`).
- 320w8-8, s 0.7, q 1.5, fold 0.4 (the user's look, 72-row tubes), K = 256 F per row 0..35 (36..71 mirrored):
  77 x13, 78 88 97 106 115 124 132 141 149 157 165 172 180 187 193 200 206 211 216 221 225 228 230: Astra's table
  exactly. Predicted L* (target / quantised rows) at x 0 / 1 / 2 / 2.5 / 2.7 / 3.48 / 3.68 / 3.8 / 3.9 / 3.96 mm: 91.6 /
  91.2, 82.1 / 82.9, 64.8 / 65.0, 54.2 / 55.2, 49.6 / 48.3, 30.1 / 31.6, 30.0 / 30.3, 30.0 / 29.4, 30.0 / 37.3, 30.0 /
  59.6 (the last two: the fold-back band near TIR, which the panel rows cannot darken further than 1 - s).
- Ray grid (double model, 8 rods x 37 spans x 10 strengths x 6 shapes x 6 covers): vs 65536 rays, 8192 / 16384 / 32768
  differ by 1/256 on some row in 15 / 9 / 5 % of looks, worst 1; 65536 vs 262144 still 3 %. Rounding ties, so no N gives
  identical rows; kept 8192.
- Review 6: the sim's unshaded contrast floor is the firmware's integers too (one floor calculation; edgeShade 0 px off
  at 320w8-8 15986 -> 13954, same presets within 12/255); renderer profiles and their resets only after a good boot;
  pow is gone; the fold cover's help says the profile reaches full depth with a finite slope. Items 1 (NVS across schema
  changes) and 2 (exact floor off the body): KAIZEN.
- Host: check_shade_rows 0 differ on 320w8-8, 240f, 320f+t3, amoled191, 320w3-3, 240w10-10, 240w3-f, 320, 288w10-8-6+t3
  (5942 looks each: strength 0.3 / 0.7 / 1 x shape 0.5 / 1 / 1.5 / 2 / 3 x fold 0 / 0.4 / 1 x geometry, lens sweep, pins);
  check_render_frames 13136 byte-identical (also `--tiles`), check_fizz_steps 80 / 80, check_shade_frames ok; check:layout
  74 ok, check:materials 1145. 38 shaded looks (looks/shade5): 38 / 38 within 12/255 at 240f (both) and amoled191, 37 / 38
  on the four 320w8-8 paths: blood-big (lens -0.05 / -3, s 0.6) has 1 px at 17/255 on the tube's right edge (rows 249 /
  250); gone at lens 0 or shape 1 (KAIZEN).
- Board (lcd316@320w8-8, elf 27bfab50; NVS reset by the schema CRC, the user's look from `p?` written back with s 0.7,
  shape 1.5, fold 0.4): `bench.py --fix-pose --runs 3`: 57.9 fps (16.78 ms); `--stage edgeShade=0`: 62.1 (15.63 ms),
  cost 1.15 ms (1.09-1.21). compare-device settled (g -1 0): 20 px off, 0 > 12/255.

## Edge shade: fold cover, smooth join (2026-11-21), branch `edge-shade`

- Params v31: `edgeShadeFold` (0..1, default 0.4, every preset; UI "· fold cover"): the full-depth cutoff on the rod's
  outer branch, x_c = x_fold + fold (x_tir - x_fold), d_p = source(x_c) (0: the fold's own row). The ramp joins full depth
  smoothly and rises sooner: t = x_in(d) / x_in(d_p), b = t^2, w = 1 - (1 - b^edgeShadePow)^2 (2b - b^2 at pow 1: no
  Mach band at the knee), 1 from d_p. Was: 0.8 of the zone and w = b^pow (a flat grey band with a knee; d_p 0.048 mm on a
  3 mm rod). `rodFold` (fold, TIR onset) at boot, `rodCut` per cover; RodCache keyed on position and cover.
- check:layout table (docs/physical-tube-model.py's trig): 8 mm fold x 3.6786 d 1.9216, TIR 3.9783; fold 0 / 0.4 / 0.8:
  d_p 1.9216 / 1.8794 / 1.4783, x_in(d_p) 3.6786 / 3.4845 / 2.6546. 3 mm: d_p 0.3333 / 0.3017 / 0.0483; 6 mm: 1.2376 /
  1.2004 / 0.8626; 10 mm: 2.6410 / 2.5932 / 2.1272. The user's 72-row tube spans 2.97 mm each way, the rod shows 1.92: rows
  0..12 and 59..71 lie past what the rod shows from the front and stay at full depth (42 % on their look, edgeShade
  0.42, pow 1.05, fold 0.4: 108 / 256), the rest ramps 107 105 102 97 91 84 78 70 63 56 49 42 35 29 23 18 14 10 6 4 2 1 0
  toward the centre.
- Review 5 (Astra): the firmware lens map in its own function without fused multiply-add (`optimize("fp-contract=off")`;
  the LCD build contracted it into madd.s: H 25, lens 0.25 / 0.5 picked row 3 for row 2; the new function has 0 madd.s,
  pinned in check_shade_rows; this moves the board's map toward the sim at edgeShade 0 too where madd.s rounded across
  a row boundary). Contrast floor over the row's body: the unshaded floor, darkened, exactly (both compositors); off the
  body the pixel behind before the shade is not kept anywhere, so there it is the shaded floor with the tie rule (I
  disagree that the original background can be passed: the fold never makes it). Tick memo keyed by the tick's own
  colour. Boot: the AMOLED's transfer semaphore, the render worker and the A/B renderer count for the liquid face; the
  seconds tube's fizz counts read 0 without its renderer. check_shade_frames' canary on every frame and tube;
  check_shade_rows asserts factor and map lengths against the layout's rows. persist.ts defaults the material version
  only when the key is absent.
- Host: edgeShade 0 as 6df29da on every path (75 / 75 / 75 of 77 at 320w8-8, 75 / 75 at 240f, 74 at amoled191);
  check_render_frames 13136 byte-identical (also `--tiles`); check_fizz_steps 80 / 80 (amoled191, lcd316 `--tiles`).
  edgeShade on, 34 looks (fold 0 / 0.4 / 0.8 / 1, pow 0.5): 34 of 34 within 12/255 on all seven paths. check_shade_rows
  (7922 looks each: geometry x strength x pow 0.25..4 x fold 0 / 0.4 / 0.8 / 1, a lens sweep, two pins): 320w8-8
  1271834 rows, 240f 946706, 320f+t3 1891551, amoled191 946706, 0 differ; lens maps 15844 / 15844 / 23766 / 15844, 0
  differ. check_shade_frames ok (spill 48 / 32 spare rows asked, canary kept). check:layout 74 ok; sim build,
  check:materials 1143, check:material-gen, check:imu ok.
- Board (lcd316@320w8-8, elf 3fd952dc; schema CRC changed: NVS reset at the flash, the user's look written back from
  their `p?` with edgeShadeFold 0.4): `bench.py --fix-pose --stage edgeShade=0 --runs 3`: 58.4 fps (16.63 ms) on, 62.5
  (15.55 ms) at 0: cost 1.08 ms (1.05-1.13). compare-device on the settled board: 31 / 34 px off, 0 > 12/255. Left on
  the look, `p?` equal.
- RAM (static, against 6df29da): lcd316@320w8-8 bss +768 B, IRAM -804 B; amoled191 +792 B.

## Edge shade: the rod profile (2026-11-20), branch `edge-shade`

- Params v30: `edgeShade` (strength) and `edgeShadePow` (0.25..4, default 1); `edgeShadeFrom` / `edgeShadeTo` are gone (the
  migration drops them, every preset `edgeShadePow` 1; a saved sim material design too: material schema v3, the stored
  session's material state now carries its version, an untagged one is migrated). The user's look: edgeShade 0.52,
  edgeShadePow 1, glassWallGlow 0.35 (their `p?`, kept across the flash).
- The profile is the rod's: per panel row d mm off the tube's centre (as before, the reduced canvas averaging included),
  the ray that lands there through the half-cylinder of the build's tube width (layout.h `TUBE_ROD_MM`: 8 mm on 320w8-8,
  6 on the AMOLED), its flat base `ROD_GAP_MM` 0.87 above the pixels (fitted from a photo, M ~ 1.77; verify with the `m`
  ruler face), n `ROD_N` 1.49: docs/physical-tube-model.py `source()` with its trigonometry written out in s = sin alpha
  (`rodScreen`, NaN past total internal reflection). `rodProfile` (at boot, fixed steps): the TIR onset sT by bisection,
  the fold sF by golden section, the cutoff on the outer branch sC = sF + 0.8 (sT - sF) with its screen offset dP, dP's
  inner ray sP. w = (s_in(d) / sP)^(2 edgeShadePow) below dP, 1 at and past it: past the fold the rod shows rows from
  further in again (8 mm: d 1.92 back to 0.9 mm), and those rows must read dark, not with their inner factor (the
  user's dark / light / dark strips at the edge). T = round(edgeShade w 256). Square roots and divisions only: sim and
  firmware agree bit for bit (pow only at edgeShadePow != 1). Bases per row cached per tube position (`RodCache`).
- 320w8-8 (check:layout, against an independent trig model, and docs/physical-tube-model.py): fold x 3.6786 mm (alpha
  66.88 deg) d 1.9216; TIR onset x 3.9783; cutoff x_c 3.9184, d_p 1.4783; x_in(d_p) 2.6546 (alpha 41.58). w 0.028 /
  0.112 / 0.252 / 0.450 / 0.708 at d 0.25 / 0.5 / 0.75 / 1 / 1.25 mm, 1 from 1.478.
- Review 4 (Astra): the sim's fold and lens copy take the firmware's float32 nearest-row map (lensSourceRows; a strong
  lens 1 / 3 shows drawn row 36 on rows 33..35, double gives 35; pinned in check_shade_rows); the earlier "5 px with the
  float map" was a capture of moving liquid (the same captured state renders identically with both maps; captures while
  the liquid moves show 300-500 px > 12/255 at edgeShade 0 too: compare-device only on a settled board). Contrast floor:
  where the shade left mark and pixel one colour, the direction is the unshaded floor's exactly when the pixel behind is
  the row's body darkened, else the luma estimate. setParam rejects nonfinite floats; a NaN edgeShadePow reads 1. No
  face, `x` or `X` without the display and its canvas (diagnostics only; `x` also needs its dump buffer).
- Host (all at HEAD): check_board_render, edgeShade 0, every path: 75 of 77 (320w8-8 strip, `--tiles`, `--tiles
  --push-lens`), 75 of 77 (240f, `--push-lens`), 74 of 77 (amoled191), the previous round's figures exactly;
  check_render_frames vs 6df29da (its From / To as constants) byte-identical (13136 strips, also `--tiles`);
  check_fizz_steps 80 of 80 (amoled191, lcd316@320w8-8 `--tiles`). edgeShade on, 29 looks (the earlier ones, a strong
  lens, bubble, residue, edgeShadePow 0.25 / 2.5 / 4): 29 of 29 within 12/255 on all seven paths. check_shade_rows (1981
  looks each: presets' geometry, a tubeHeight sweep, a lens sweep x 3 strengths x 5 powers): 320w8-8 318054 rows, 240f
  236748, 320f+t3 473031, amoled191 236748, 0 differ; lens maps 3962 / 3962 / 5943 / 3962, 0 differ; pin ok.
  check_shade_frames ok (spill: 36 and 28 spare rows asked for, canary kept; record x4; palette). check:layout 74
  configurations ok; sim build, check:materials 1143 ok, check:material-gen, check:imu ok.
- Board (lcd316@320w8-8, elf 8863125f, the user's look): `bench.py --fix-pose --stage edgeShade=0 --runs 3`: 58.9 fps
  (16.50 ms) on, 62.3 (15.60 ms) at 0: cost 0.90 ms (0.86-0.96). compare-device, settled: 38 / 37 px off, 0 > 12/255.
  TUBE_PROF (rod profile before the cutoff): the cost is the digits, +0.66-0.74 ms a core (sprite texels shaded per pixel
  on nearly every row), ticks +0.02-0.08. Left on the user's look, `p?` unchanged.
- RAM (static, against 6df29da): lcd316@320w8-8 bss +768 B, IRAM +668 B; amoled191 +824 B. PSRAM: SHADE_LUT 64.3 KB,
  ShadePal ~1.7 KB, RodCache 1.7 KB and MarkPlan::inkRow 3.4 KB a tube (108 rows, 16-B inks).

## Edge shade folded (2026-11-20), branch `edge-shade`

- Review fixes (Astra, 438ccc9): spare rows only when taken (`spareOn`: a 107-row tube's 40 spares past the strip, or
  a strip lens, drained them anyway); a new `shadeVer` invalidates the change record once (spare rows' record is ORed
  from their drawn rows': a shade-only change kept it); spare copies read drawn rows in whole landed 8-row blocks (a row
  next to one still being copied shares a cache line); no face / `x` / `X` after a failed boot allocation on two tubes
  too; the contrast floor keeps the unshaded direction where the shade left mark and pixel one colour (`markU`); the sim
  folds and copies by one lens map (the float32 one first; back to the sim's double one with the rod profile, above); the shaded glow table is keyed
  on the palette too; residue tints from the unshaded rows, then shaded (the log mix magnified the shaded endpoints'
  rounding: fold vs post-pass on a heavy-residue look 7419 -> 3227 px off); the sim's spirit bubble clips to the tube's
  rows as the firmware's. `tools/check_shade_frames.py` (ASan, the tiled push-lens path across frames): spill, record,
  palette; 438ccc9 fails 3 of 6 there.
- Why it cost 9.3-9.5 ms on the user's look (edge 0.67 / 1.15 / 2.85, lens -0.2 / 0.2; board, `--fix-pose`, runs 3):
  the lens shows drawn rows 9 and 62 (of 72) twice each, on shown rows needing factors 113 / 101; the old design then
  ran the lens and the shade on the PSRAM strip and dropped the tile change record, so the push hashed and gathered the
  whole strip (push 1.3 -> 7.5 ms, cores +5.7 / +3.3 ms). At 0.6 / 1.4 / 1.9 there was no such conflict: the 2.9 ms
  there was the per-pixel pass in the tiles (lens 0 now: 3.2 ms, ~20 cycles/px, ~34 k px a core).
- Now no pass over the rows: the factor is woven into every producer of a tube row's colour, per drawn row (RowCache
  `shadeF`: the factor of the shown rows the lens maps onto the row, the lightest where they differ). Base stages draw
  from `ShadePal` (palette rows, back rows, bubble colours, the band's inner / rim and the highlight / tone colours the
  stages mix in, each `shade565`'d by its row; rebuilt with the palette or the factors); the other row the inset mixes
  in and the band's outer colour are shaded per row as drawn. Marks darken their own colour (`Mark::shade`, sim
  `markFn` shade): Mark::operator / bandMark, tick inks per row (`MarkPlan::inkRow`), sprite texels (`SHADE_LUT`,
  257 x 128 channel tables, PSRAM), fizz rim / pinpoint per row. The constants they mix in scale too: the contrast floor
  (`throughLiquidM`: contrast, near-black test, white by m = 256 - T; the sim uses the same integers there) and the
  emboss white (`embossHiM`). Unshaded rows run the old code (`spriteRunInt` / `throughLiquid` kept as they were).
- A darker shown row of a conflict (`postT`): its drawn row darkened on the rest of the way, (256 - postT) / 256 =
  (256 - T) / (256 - F). Push lens (LCD): as spare rows past the tube (`spareS0` = H rounded to 8 rows, `lensMap` points
  the shown rows there), drawn in a tile slot before the next band's copy, copied by DMA (`tile_put_rows`), their change
  record ORed from their drawn rows' tiles; the push keeps going by record. Strip lens (AMOLED, digits on top, no room):
  the rows after the lens (`postShade`), then the top digits with the shown rows' factors. Sim `edgeShadeFold`, the same
  integers. A smooth sim lens keeps the old pass.
- Host, edgeShade 0: check_board_render lcd316@320w8-8 (strip, `--tiles`, `--tiles --push-lens`), 240f (strip,
  `--push-lens`), amoled191 print exactly the previous round's figures (75 / 75 / 75 of 77, 75 / 75 of 77, 74 of 77);
  check_render_frames vs 6df29da byte-identical (13136 strips, also `--tiles`); check_fizz_steps 80 of 80 identical
  (amoled191, lcd316@320w8-8 `--tiles`). edgeShade on: 23 looks (the 17 of 2026-11-19 + the user's look, with digits on
  top, ticks on top + bitmap digits, a strong lens, a heavy-conflict lens, claret at the user's band) 0 px > 12/255 on
  all seven paths except cola's old 2 px at 320w8-8; px off below the same looks' count at edgeShade 0 (user: 28 vs 52).
  Against the old post-pass (6df29da sim): worst 17/255 (two 5-bit steps of rounding). check:layout, sim build ok.
- Board (lcd316@320w8-8, elf a8a2c5f1): `bench.py --fix-pose --preset <user look at 0> --stage edgeShade=0.67 --runs 3`,
  same session: 6df29da 63.3 fps (15.34 ms) at 0, 39.7 (24.66 ms) at 0.67; now 62.9 (15.46 ms) at 0, 59.9 (16.24 ms) at
  0.67 (cost 0.75 ms, spread 0.70-0.85). With the lens off the shade costs ~0 (0.67 on: 15.55 ms vs 15.60 at 0 with
  it on). TUBE_PROF (user look): spare rows ~0.21-0.25 ms a core (2 rows: PSRAM read, shade, copy), ticks +~0.07, digits
  +~0.1. TILE_VERIFY / PUSH_VERIFY build: 0 bad (bands, spare rows, push). compare-device: 28 px off, 0 > 12/255.
  Left on the user's look (edge 0.67 / 1.15 / 2.85), `p?` equal to the saved look.
- RAM (static): lcd316@320w8-8 bss +704 B (RowCache postT / lensMap), IRAM +956 B; amoled191 +720 B. PSRAM: SHADE_LUT
  64.3 KB, ShadePal ~1.7 KB and MarkPlan::inkRow 3.4 KB a tube (108 rows, 16-B inks since review 4). Worker stack free 1036 -> 952 B.

## Edge shade (2026-11-19), branch `edge-shade`

- Params v29: `edgeShade` (0..1, 0 = off, every preset), `edgeShadeFrom` / `edgeShadeTo` (mm from the tube's centre
  line, 1.4 / 1.9). Darkens everything in the tube toward both long edges, hue kept: colour × (1 − edgeShade) at full
  depth, smoothstep From → To (To ≤ From: a step at From). Against the rod's stripes / rainbow near its edges.
- Real mm on the glass (layout `PX_PER_MM`, as `tubeGap`): the same band of the rod at any tube width. Shown rows
  (after the lens, top digits included), symmetric about the tube's centre on the panel; every tube, both boards.
- LCD below 320 rows (240f ...): a canvas row covers 1 or 2 panel rows (the push's nearest-neighbour upscale, bStart);
  its factor is the mean of those panel rows' (each by its mm off the tube's centre on the panel). One factor per canvas
  row, so mirrored panel rows can still differ by up to half a step (exact only per panel row, in the push). At 320
  rows and on the AMOLED: one panel row each, the plain profile.
- (Implementation of 2026-11-19, a pass after the marks; folded since 2026-11-20, above.) One factor per row in 1/256 (doubles from the float params on both sides), blended toward black with blend565T's
  integers (firmware: per-channel tables, exhaustively equal). Sim render.ts `edgeShadeRows` / `applyEdgeShade`;
  firmware render.cpp `Tube::buildShade` (with the row cache, again when the tube's top row moves), `Tube::edgeShade`,
  `shadeRow`; the sim caches one table per tube.
- LCD tiles: lens off, the shade runs in the tiles after the marks (drawn rows = shown rows). Lens on, it stays with the
  push when every shown row of a drawn row has the same factor (`shadeSrc`, most looks): the shade runs in the tiles on
  the drawn rows. Either way the change records / tile hashes carry it. Otherwise the lens runs on the strip and the
  shade after it (as for front-printed digits).
- check_board_render `--push-lens`: the lens row map handed to the push, applied when composing (that path had no host
  check). check:layout: every tube of every layout (72 configurations, 240..320 rows), each canvas row's factor within 1/256 of the
  mean of the ideal factors of the panel rows it covers (a first-covered-row mutation fails 47 of 72).
- Host, edgeShade 0: check_board_render lcd316@320w8-8 (strip, `--tiles`, `--tiles --push-lens`), 240f (strip, `--push-lens`)
  and amoled191 print exactly HEAD's figures (75 / 75 / 75, 75 / 75 of 77, 74 of 77: the old cola / malt, 1 /
  glycerol-dark, cryo / frizzante-big / glycerol-dark; 240f has no tile build, on HEAD neither);
  check_render_frames vs HEAD byte-identical (13136 strips, also `--tiles`); check_fizz_steps 80 of 80 identical.
  edgeShade 0.6: 17 looks (presets, the board's look, lens off, step, full depth) 0 px > 12/255 on every path (240f
  included) except cola's old 2 px at 320w8-8 (3 at 0).
- RAM (static): lcd316@320w8-8 +1,424 B (bss +1,408, data +16), IRAM +128 B; amoled191 +1,176 B.
- Board (lcd316@320w8-8, final build elf 6f66a9f9, 2026-11-20): the user's latest look (blue #5c85ff, glassWall 6.5)
  restored, `p?` equal. `bench.py --fix-pose --stage edgeShade=0.6 --runs 3`: 51.1 fps at 0 (render 19.0 ms), 45.4 at
  0.6 (21.45 ms, cost 2.9 ms). Left on edgeShade 0.6 / 1.4 / 1.9 (saved); compare-device 31 px off, 0 > 12/255.
  A first build (shade after a strip lens, per-pixel blend) cost 11 ms on the older purple look, then the board's USB
  went silent until a replug.

## Desk housing + LCD pitch (2026-11-14), branch `desk-housing`

- Desk housing for the LCD-3.16: the prototype CAD is ready to order. Start at `docs/desk-housing-handoff.md`.
- LCD pitch: `LCD_MM_PER_PX` 0.0825 (Waveshare drawing, ruler-confirmed; was 0.0912). Narrow LCD tubes are ~10.5 %
  wider in px. At 320 rows tubes over ~9.3 mm no longer compile (KAIZEN "LCD pitch 0.0825").
- Firmware: the `m` serial command shows a measuring face (frame on the outermost pixels, px rulers, mm rulers at the
  assumed pitch).
- New machine (Ubuntu 26.04): `tools/setup/README.md`. PlatformIO must stay at 6.1.19 (6.2 breaks env lcd316).

## Stacked tubes (2026-11-10)

- Params v28: `tubeStack` (bool) + `tubeGap` (mm, 0 = touching). On: the tubes lie `tubeGap` apart and the stack is
  centred on the face; `hoursY` / `minutesY` are not read. Off (every preset): rows as before.
- `tubeGap` is real mm on the glass (layout `PX_PER_MM`: 0.083 mm per AMOLED px, 0.0825 per LCD panel px, `LCD_MM_PER_PX`), not design
  px: the same distance at any tube width; cut to the rows the canvas has left.
- Run-time, no cost: sim `faceLayout` / firmware render.h `faceLayout` + `stackGap`; a layout change wipes the panel
  once (as `hoursY` did). Two-tube firmware now passes the face layout's rows to renderTube too.
- Schema CRC changed: the board's NVS params are dropped at the next flash (`--preset` to restore).
- Host: check:layout 72 configurations (stacked sweep: gap, centring, no overlap); check_board_render stacked 1 / malt /
  claret at 0 and 1.3 mm = their unstacked figures on amoled191, lcd316 288f, 320w8-8-8+t3, 320w10-8-6+t3 --tiles.
  Builds: lcd316@320w10-8-6+t3, amoled191.
- Board: lcd316@320w8-8-8+t3 flashed (elf 7a33ed4f), look restored from `p?`, IMU dead until `r`; stacking off, no bench,
  no compare-device. Flash variants: firmware/README.md.

## BLE off by default (2026-11-10)

- Every boot is fast mode; `B1` reboots into a BLE window for that one boot (180 s / 15 s grace, then fast mode).
  Was: every boot opened the window. Temporary while BLE is unused; to be revisited. bench.py's IMU reboot keeps the mode.

## Rear ticks past the liquid's edge (2026-11-10)

- Was: a rear tick behind the liquid ran to the silhouette, across the empty-tube wall rows past the contents' edge
  (`wallWet` < 1; behind air it already faded in the wall band by `dryT`).
- Now it fades as the contents do: `wetT` = liqT per row (all 1 at `wallWet` 1) — sim `Palette.wetT` / `markFn`,
  firmware `PalCache::wetT` (PSRAM) / `Mark::wetT`, `bandMark`, `tickOp` / `tickPx`; a tick row with nothing to show is
  skipped. Rear digits unchanged (KAIZEN).
- First try faded wet ticks by `dryT` (bore edge): on the board's look (vertical, wall 9, tickMinorHeight 15) the lens
  puts the whole wet tick inside the band, so none showed.
- Host: check_board_render lcd316 320w10-8-6 +t3 --tiles 75 / 77 (molten-big, pinot: 1 px at 17, known), the board's
  own params 0 > 12/255; amoled191 74 / 77 (the same three on HEAD); check_render_frames --tiles identical to strips.
- Board (lcd316@320w10-8-6+t3, elf 97104e34): flashed; no bench, no compare-device.

## Digit sheets per tube size (2026-11-10)

- Was: every canvas filtered its glyphs from the 64-row sheets. On the 10 mm tube a glyph is up to 64 px tall (preset 1:
  46 x 53 from a 43 x 64 cell), so the box filter point-sampled or stretched: stair-stepped strokes.
- Now two cuts of each source sheet (Lanczos, `sim/tools/make-digit-sprites.py <sheet> <out> 64 100`): `<name>.png`
  (64 rows, unchanged bytes) and `<name>-100.png`. `SPRITE_CELL_H` (layout.h / layout.ts) = 100 when a tube is drawn
  larger than design size (PX_SCALE_MAX > 1), else 64: the AMOLED's sheet texels per glyph pixel or more everywhere.
- Sim: `spriteFile` loads the canvas's sheet. Firmware: `gen/sprites_gen.h` holds both sets, SPRITE_SHEETS takes the
  build's, the other is not linked. lcd316@320w10-8-6+t3 firmware.bin 1.62 -> 2.65 MB (app slot 6.4 MB); AMOLED, narrow
  LCD and 240f unchanged (712 KB of sheets).
- Tools: `firmware/tools/spritesheets.py` (sheet names, cell heights, render-ref job entry `sprites`: every height, the
  reference renderer takes its canvas's); gen_params.py / compare-device.py / check_board_render.py read it.
- Checked on the host: check_board_render lcd316 320w10-8-6 t3 75 / 77 as before (molten-big, pinot: 1 px at 17, known);
  amoled191 output identical; check:meniscus 439 scenes; check_mirrors.
- Board (lcd316@320w10-8-6+t3, elf 4c36ab9e): flashed, 38.9 fps; compare-device at rest 46 px off, 0 > 12/255.
- No regeneration: the source sheets hold 176 (steel) to 281 px of glyph height, a 100-row cut looks the same as the
  full-size source at these glyph sizes.

## LCD 120 MHz by default (2026-11-09, uncommitted; docs/hang-investigation-plan.md H2.7)

- env lcd316: flash + PSRAM 120 MHz, in spec on the XMC XM25QH128C via HPM dummy-cycle mode (platformio.ini). lcd-1105,
  fast mode: pinned 48.3 fps (80 MHz 40.6), step swing 31.2 (26.8), smooth swing 33.9 (29.0); parity 0 > 12/255;
  30 / 30 restarts of every kind clean (tested build ef8b7a8b).
- Needs the DC-aware bootloader: firmware/bootloader-dc/ + tools/bootloader-dc.sh (byte-identical to the tested image).
  flash-win.sh `--full` writes and verifies it; app-only flashes refuse a board whose 0x0 differs; `pio run -t upload`
  refused for lcd316; `v` / banner: `boot-dc 1`, a loud warning on a mismatch.
- The old "wedges": out-of-spec flash plus a dead USB CDC after CPU-only resets (fixed: diag.cpp USB re-enumeration;
  the port drops ~0.1 s on r / B0 / B1 / window end; device.py / rloop.py re-open).
- Board check of the normal flash path (ELF 49217b75, app-only onto bootloader-dc): flash and bootloader verify OK, then
  `v` silent after the reset; open.

## LCD 3 tubes 10-8-6 mm: faster in motion, BLE window + fast mode (2026-11-05/06; docs/lcd316-3tube-perf.md)

- The board's look saved as firmware/bench/lcd-1105.json. Same session, pinned / swinging tilt (swing.py 60 s):
  baseline 31.5 / 22.9 fps -> committed (80 MHz) 40.7 / 27.6; 30 / 30 reboots fine.
- I-cache 32 KB, NimBLE heap in PSRAM (one connection), libs -O2 (platformio.ini custom_sdkconfig).
- Pushes swapped between cores, strips double-buffered (main.cpp renderBoth, pend[]); physics on core 0.
- Push by the render's change records (lever 1: tile hashes, records per strip buffer; push 10 -> 3 ms pinned).
- Motion stages exact (lever B: thin residue rows, fill block skip, palette row memo): swing +1.6 fps.
- BLE window + fast mode (ble.h): BLE on after every boot until 3 min without a central / 15 s after a disconnect, then
  reboot into fast mode (BLE memory released, seconds tube + fizz masks internal, heap ~25 KB); `B0` / `B1` / `B`, `s`
  shows temp and ble on|off; bench.py switches to fast mode. BLE connect tested in the window (heap 9 KB connected).
  Same on the AMOLED (shared code).
- Shelved: flash + PSRAM 120 MHz (48.5 / 31.8 fps, but the chip wedged at resets; default since 2026-11-09, above), GDMA
  bounce refill (docs/lcd316-refill-dma.patch), ESP-IDF's PSRAM temperature retuning (wedged once).
- Host checks identical to HEAD (render frames, stepped sequences 80 presets); TUBE_VERIFY / PUSH_VERIFY bad 0;
  AMOLED builds (76256 B, as before). Faster boards surveyed: docs/devkit-survey.md (ESP32-P4 kits first).

## Wall band over the contents (2026-11-04, uncommitted)

- Optics (2D trace of the cross-section, Fresnel at every interface): contents of index n are seen out to display n·r, so
  a wall thinner than (1 − 1/n)·R (a quarter for water, ≥ 9 px on a 72 px tube) is invisible over a liquid; thicker,
  the band beyond n·r is the empty tube's (internal reflection).
- Palette (sim buildPalette, firmware buildPalCache / buildPalette / TUBE_VERIFY ref): `wallWet` < 1 now ends the
  contents at liqU = wallU + wallWet·(1 − wallU) with the empty tube's row past it (bore-edge ramp), instead of a
  uniform `(1 − wallWet)·(1 − dryT)` blend; 0 and 1 unchanged. `liquidThin` uses the refracted chord
  √(1 − (u·R/(n·r))²), n = THIN_IOR 1.333: the edge stays coloured (0.54 of the centre chord at the silhouette, 4/72 px).
- Derived physical presets re-dumped (rimTint, one liquidThin); check:materials 1138/0, check:presets, check:layout ok.
- Host sim vs firmware: AMOLED 74/77 (= HEAD), lcd 320w9-7-5+t3 71/77 (HEAD 72: cola-big's tick contrast floor flips at
  equal luma, KAIZEN).
- Board (COM11, user-fav, fix-pose): 9-7-5 38.4 fps (= before), parity 303 px, 0 > 12/255; 10-8-6 33.7 fps (34.0
  before, spread 33.3–33.8), parity 337 px, 0 > 12/255. The board's own look now glassWall 9 / wallWet 0.65 (was 6.5 / 1,
  tubeHeight 54): ~3 design rows of wall over the liquid.

## LCD tube widths in mm (2026-11-04)

- Any width per tube: `LCD_MM_H` / `LCD_MM_M` / `LCD_MM_S` (3 to 10 mm, one decimal; overrides LCD_FILL_x) = px params at
  mm / 6 of the AMOLED's physical size: the presets' 6 mm tube (tubeHeight 72) drawn that wide, other tubes in
  proportion (user-fav, tubeHeight 54: x 0.75). 6 = narrow, wide ≈ 8.8. Res tag `w` + one width per tube, `-` between,
  `f` = wide: `320w10-8-6`, `320wf-7-5`, `320w7-6` (only when a tube is neither narrow nor wide; old tags unchanged).
  Same tag in `v`, sim `?res=`, LW_RES, `--res`; sim width selects 4..10 mm by 0.5 + wide.
- One params copy per distinct width (main.cpp, constexpr: three widths = two copies more). Three-tube height cap: a
  third of the canvas at equal widths, else each tube's share by scale (tube3HeightAt / TUBE3_HEIGHT_AT: the three always
  fit); before, every tube at a third (changes only a wide tube at 320 rows with tubeHeight 80: 107 rows, was 106).
- Proof: every layout constant of every old tag (AMOLED, LCD 240-320 x all letter tags, 2 / 3 tubes) identical to
  1944878 except the mixed 3-tube caps. check:layout 72 configs ok (mm faces included). Host sim vs firmware:
  320w10-8-6+t3 75/77, 320w9-7-5+t3 72/77 (17/255 stacked-blend px; seltzer at exactly 9.0 mm: one stroke column, KAIZEN).
- Static internal RAM (pio): 320fh+t3 122676 B (= 1944878), 320w9-7-5+t3 123940 (+1264: third params copy 692 + Tube rows
  107 -> 110), 320w10-8-6+t3 126308 (+3632: rows -> 122). Two-tube builds identical to 1944878 (320fh 122452 B, AMOLED 76256).
- Board (COM11, user-fav pinned, fix-pose): 10-8-6 **34.0 fps** (render 28.6 ms, cores h 17.0 / m 20.7, seconds 9.6, push
  13.9, p95 31), heap with BLE **96-216 B**; 9-7-5 **38.4 fps** (render 25.3, cores h 15.3 / m 18.1, seconds 8.3, push
  12.6, p95 27), heap 1984 B. Parity settled 0 px > 12/255 both. BLE connect not tested (10-8-6 has no heap left for it).
  LCD back on lcd316@320w10-8-6+t3 (2026-11-04 16:19, with the wall-band palette below); visual check pending.

## Seconds tube (2026-11-04, uncommitted)

- Compile-time third tube: `TUBE_COUNT 3` (firmware `-DTUBE_COUNT=3`, scripts `--tubes 3` / `LW_TUBES`, sim `?tubes=3` + the
  top-bar "tubes" select, remembered). Board tag adds `+t3` (`amoled191+t3`, `lcd316@320fh+t3`). Two-tube builds unchanged.
- Face top to bottom: hours / minutes / seconds. Presets unchanged: seconds takes the bottom slot (minutesY of its params),
  minutes is centred in the gap; a gap shorter than the minutes tube spreads the three (hours top edge, seconds bottom,
  rows left split evenly). 3-tube boardParams caps a tube at PANEL_H / 3 rows (wide 80 px at 320 rows: 107 -> 106).
  `npm run check:layout`: 50 board / res / tube-count configs x presets + height/row sweep, ordered and in bounds.
- Seconds fill = (s + fraction) / 60, wraps with the 2 s retract (followClock); draws with the minutes tube's ticks and
  digits (ticksN 60). Sim `set` time takes seconds (`?t=10:09:30`).
- LCD width: `LCD_FILL_S` (default LCD_FILL); res tags spell the wide tubes in h / m / s order: three tubes add `fs`,
  `fhm`, `fhs`, `fms` (`320`, `320f`, `320fh`, `320fm` mean the same). TS / boardtag.py / board.h agree on every combo.
- Firmware: seconds `Tube` (~15 KB), its residue buffers, strip (LCD), push-hash slot (LCD) in PSRAM at boot; +224 B
  static internal RAM (TubeState, counters). Core 1 renders seconds after minutes (tile / gather lane 1); LCD: core 1 pushes
  last frame's minutes + seconds next to the hours render, the hours push waits for them (pushesDone). AMOLED: seconds
  renders into the hours strip once its push has left it. A failed boot allocation keeps the face off (hello + error).
  AB_COMPARE / LCD_SCAN: two tubes only (#error). `x` dumps 3 tubes (LAYOUT gets yS Hs), `X` prints 3 hashes.
- Proof, two tubes vs fb3491c: RAM identical (AMOLED 76256 B, LCD 320fh 122452 B), flash -20 / -28 B; host render strips
  byte-identical (13136, also --tiles / --big-fizz), X sequences identical (80 x 350 frames: amoled191, 320fh tiles,
  320f), sim renders identical (77 presets x 2 states x 5 boards). Board AMOLED A/B fizz drawn off: 61.8 / 61.0 fps
  (render 9.86 / 10.04 ms, ranges overlap); parity right after a bench fails at fb3491c too (slug still sliding home).
- Proof, three tubes: host sim vs firmware 320fh+t3 76/77, 320+t3 77/77, amoled191+t3 74/77 (same presets as two
  tubes; xenon-big at 320f+t3 / 320fs+t3 = one edge px also failing with two tubes at fill 0.5); fizz sequences strip vs
  tiles identical. Board AMOLED amoled191+t3 (panel black, firmware-side): 35.5 fps (cores h 8.7 / m 17.6 ms, seconds
  8.1 ms), parity 0 px > 12/255 settled, heap 14.5 KB with BLE up.
- LCD board (COM11, user-fav pinned, fix-pose): two tubes vs fb3491c X sequence 350 / 350 frames identical, 57.3 vs
  57.5 fps (render 16.84 / 16.77 ms). 320fh+t3: **38.7 fps**, render 25.06 ms, cores h 14.47 / m 17.77 ms (seconds 9.25 of
  them), push 12.59 ms (three strips), frame-p95 27 ms; X sequence deterministic (2 runs agree); parity after the springs
  settle 0 px > 12/255 (seconds tube with residue); heap with BLE 3264 B (two tubes 3200). Verify build (PUSH_VERIFY,
  TILE_VERIFY, TILE_CLIP_CHECK) through a seconds wrap, `x`, a face switch and a layout change: tile-verify bad 0 of 175 M
  px, push-verify bad 0 of 176 M px, no reset. LCD left on lcd316@320fh+t3, AMOLED on amoled191.

## Per-tube tube widths, board selection (2026-11-03)

- LCD res tag = rows + tube widths, one name everywhere (`v`, sim `?res=`, `LW_RES`, `--res` of flash.sh / flash-win.sh /
  e2e.sh / check_board_render.py / check_fizz_steps.py; tools/boardtag.py): `320` both narrow, `320f` both wide, `320fh`
  hours wide, `320fm` minutes wide. Firmware: LCD_FILL (both), LCD_FILL_H / LCD_FILL_M (one tube).
- Each tube runs on its own params (boardParams at TUBE_PX_SCALE(i)) and px caps (stepTube k, contactLeads mmPerPx,
  filmEta full); equal widths share one params struct (no RAM, same code). Mixed widths: second params copy, +688 B.
- The fizz is the liquid's, not the tube's: bubble size, rise speed and spring spread (FIZZ_PX_KEYS, px code 3) use the
  wider tube's scale in both tubes (PX_SCALE_FIZZ), and a narrower tube holds fewer bubbles by volume, fizzCount x
  (k / kf)^2 (user-fav 320fh: 120 / 56). Both tubes share one fizz mask pool again. Equal widths unchanged.
  Board 320fh (user-fav, pinned): 57.5 fps, parity 0 px > 12/255 (right after the flash and settled), heap 3.2-3.9 KB.
  A spring's cadence (fizzSourceRate) is the nucleation site's and stays; only its population cap follows the volume.
- Sim top bar: board, rows, hours width, minutes width (reloads; remembered, the LCD choice too while on the AMOLED);
  connecting to a board with another tag says which settings to pick.
- flash.sh / flash-win.sh print the tag they build; they and device.py refuse to guess with several boards attached
  (Linux ttys and Windows COM ports together; LW_PORT), e2e.sh pins the port before any flash. e2e.sh checks the board's `v` after a flash (exit 4: the image did not take, or a --ref cannot build the
  tag) and builds --ref commits through the old scripts' plain-rows LW_RES.
- Proof (host): HEAD tree vs working tree, seq.h sequences over 80 presets/scenes: AMOLED, LCD 320, 320f, 240f tiles,
  320f --fma identical. Mixed builds, fizz off: each tube identical to the uniform build of its width (320fh, 256fm).
  Sim vs firmware: amoled191 74/77, 320 77/77, 320f 73/77 (as before), 320fh 76/77, 256fm 75/77 within 12/255.
- Board (2026-11-03, user-fav pinned, fix-pose): X sequence identical to HEAD e9099b7 on the LCD (320f) and the AMOLED
  (fizz off). fps: AMOLED 61.2 = HEAD 61.2; LCD 320f 51.6 (HEAD 49.1 in the same session, its minutes core had 7 foam
  bubbles), 320fh 56.9, 320fm 58.3, 320 73.1. Parity settled: 320f 0 / 320fm 0 / 320fh 0 / AMOLED 0 px > 12/255.
  Heap with BLE: 320f 3.8-4.5 KB, 320fh 3.0-3.8 KB, 320fm 3.2 KB (BLE connect not tested). LCD left on 320f.

## Board switch + full-screen LCD canvas (2026-10-27)

- One switch for board and canvas: `LW_BOARD` (amoled191 | lcd316) / `LW_RES` (lcd316 canvas rows RENDER_H 240 / 256 /
  288 / 320, default 320 = native) or `--env` / `--res` on flash.sh, flash-win.sh, e2e.sh (`--define NAME=V` for any -D).
  Sim: `?board=lcd316&res=320` or the "board" select in the top bar (reloads; remembered in localStorage); node tools
  read LW_BOARD / LW_RES. Firmware `v` → `board lcd316@320 canvas 820x320 panel 820x320`; the sim warns on connect
  when its canvas differs, compare-device.py takes the board's canvas from `v` and the `x` dump's `LAYOUT` line.
- `spec/layout.h|ts`: PANEL_W × PANEL_H is the canvas the face renders. LCD: the panel's 41:16 aspect, RENDER_H rows,
  tubes full length (820 px native) along both long edges, upscaled nearest-neighbour to 820×320 in the push.
- Params stay in design px (the AMOLED's 240-row canvas): presets, the panel, `p` writes, `p?`, NVS. `boardParams`
  (sim params.ts, firmware physics.h) scales the 41 PX_KEYS by the px scale (wide: RENDER_H / 240; narrow since 10-29:
  the pitch ratio; per tube since 11-03) and rounds the 22 whole-pixel
  ones (positions, tick / bubble sizes, baselines, shadow offset); gen_params.py reads both lists from params.ts
  (`ParamField::px`). Named px caps (slosh, cap, film speed, deposit, foam catch, glyph pool) scale too; MM_PER_PX is
  0.083 / PX_SCALE (same bore in mm). Material layer, migration and legacyTraceDrain use the design constants.
- AMOLED unchanged: check_render_frames vs HEAD byte-identical (9136 strips), check:meniscus identical to HEAD (339
  scenes), presets re-dump identical, RAM 88296 B as before (`eff` aliases `params` at scale 1).
- New `tools/check_board_render.py [--board B] [--res N]`: host sim-vs-firmware render of every preset on any canvas.
  lcd316@320: 54 of 77 within 12/255; the AMOLED has the same class of gaps in 22 presets at HEAD (KAIZEN).
- Board parity (preset 1): native 884 px off, 0 > 12/255; 256: 0; 240 / 288: 2–5 px > 12/255.
- LCD bench, pinned scene, preset 1 (`e2e.sh --env lcd316 --res N`; SI = strips in internal RAM):

  | RENDER_H | canvas | SI | fps | render ms | push ms | frame-p95 | heap free |
  |---|---|---|---|---|---|---|---|
  | 240 | 615×240 | 0 | 21.1 | 26.9 | 18.6 | 48 ms | 169.6 KB |
  | 240 | 615×240 | 1 | **28.0** | 17.7 | 16.2 | 37 ms | 67.1 KB |
  | 256 | 656×256 | 0 | 18.9 | 30.3 | 20.6 | 54 ms | 166.3 KB |
  | 256 | 656×256 | 1 | 25.3 | 19.9 | 17.8 | 40 ms | 51.3 KB |
  | 288 | 738×288 | 0 | 17.0 | 36.6 | 20.2 | 60 ms | 161.4 KB |
  | 288 | 738×288 | 1 | 23.3 | 24.0 | 17.0 | 44 ms | 13.9 KB |
  | 320 | 820×320 | 0 | 13.2 | 44.9 | 28.6 | 77 ms | 159.2 KB |

  Default SI per build since: 1 up to RENDER_H 288 (a strip ≤ 141.7 KB), 0 at native (175.5 KB does not fit).
  Two limits, both PSRAM bandwidth: PSRAM strips render ~1.4× slower (and two of them slow each other), and the
  push (the strips turned into the 525 KB framebuffer the LCD DMA scans) costs 16–29 ms at every resolution — it
  always writes 820×192 px. Next: replace the push (plan doc, "Display path").
- Native, user preset (scratch copy; tubeHeight 54, 120 fizz, residue, sprite digits behind liquid, markContrast 26):
  13.7 fps → 15.2 (lens row map applied in the push, not as a PSRAM row shuffle) → **18.0** (64 KB / 64-B-line data
  cache, env lcd316's own recompiled libs, see platformio.ini). Parity 0 px > 12/255 throughout.
  Tried and dropped: bounce-buffer scan-out (`LCD_SCAN=1`, kept for experiments: 39–50 % of a core in the fill ISR,
  no fps gain, tears), divisions out of throughLiquid, IRAM hot loops, glyph pool / strip alone in internal RAM, a
  per-texel through-liquid memo (KAIZEN). Digits are still 15 ms of 36; markContrast 5.8 ms of them.
- Contrast floor of rear sprite digits (with a baked shadow plane) baked into the behind-liquid plane against the liquid
  body colour (sim / firmware `bakeFloor`), drawn without a per-pixel floor: transparency and refraction as before, the
  floor no longer follows shading / bubbles / glow behind a digit. All boards. Native user preset **19.1 fps**,
  markContrast now ~0 ms; host parity better than before (AMOLED: 9 of 77 presets with a few px > 12/255, was 22).
  Awaiting the user's visual check.

## Second board: Waveshare ESP32-S3-LCD-3.16 (2026-10-27)

- Env `lcd316` (`pio run -e lcd316`; plain `pio run` and the tools still mean `amoled191`): ST7701 RGB LCD 320×820,
  `display_lcd316.cpp` = bit-banged 3-wire SPI init (Waveshare demo sequence) + esp_lcd RGB panel, framebuffer in PSRAM.
  The 536×240 canvas is shown **1:1, centred**, each strip turned a quarter into the portrait framebuffer on push.
  Sim, presets, parity tools unchanged. `board.h`: IMU pins (SDA 15 / SCL 7) and the IMU turned into the AMOLED's
  frame (180° about y), so the `i` stream and the sim read both boards alike.
- Pixel clock 16 MHz (46 Hz refresh): Waveshare's 18 MHz made the picture jump sideways and back now and then (the
  DMA falls behind reading PSRAM); 16 and 14 MHz steady by eye.
- Push = CPU quarter-turn, ~7.1 ms/frame, PSRAM-bound (32-bit stores and pushing from both cores gained nothing).
  Internal heap 3.6 KB free with BLE (ADC driver for the battery ~0.5 KB, allocated at boot).
- PCF85063 RTC (`rtc.cpp`, `board.h` `HAS_RTC`): `T` writes it, power-on restores the clock from it (before the NVS
  copy) when its oscillator ran and this firmware set it; without a backup cell in the RTC header it only bridges
  resets, not power-off. `s` ends with `bat X.XX V` (GPIO 4, 200k/200k). I2C `Wire.begin` moved from `imu_init` to `setup`.
- LCD black is backlit grey: margins and bridge glow; presets were tuned on AMOLED black.
- Single framebuffer written while scanned: no tear visible on a sloshing board; a VSYNC-locked push would cap fps at 46 / 23.
- Tools: `flash-win.sh --env lcd316 [--full] COMx` (`--full` once on a board with other firmware), `flash.sh --env`,
  `e2e.sh --env lcd316`. `device.py`: retries the port while Windows still holds it ("Access is denied"), waits up to
  20 s for the bridge to exit (it raised after 5 s and stopped e2e.sh before parity).
- Verified on the board: orientation and colours (`h`), IMU directions (liquid runs downhill both ways), no jump at
  16 MHz. `e2e.sh --env lcd316 --no-flash`: **47.5 fps**, render 11.89 ms (pinned 10:09:30, board NVS preset);
  parity 666 / 77184 px mismatched, 0 > 12/255. Pinned A/B of the clock: 50.0 fps at 16 MHz vs 50.8 at 14 MHz.
  RTC: `T`, then a simulated power-on (system time zeroed + `clockRestore`) 3.5 min later restored the exact time.
  AMOLED: `pio run -e amoled191` builds (RAM 88.3 KB, unchanged); not flashed (board not attached).
- Astra review (codex, serious bugs only, 2 rounds): flash scripts ignored `$LW_PORT` (wrong board with two attached;
  `e2e.sh --ref` now routes the old tree's flash itself), the RTC's I2C handle was allocated on the first `T` after a
  soft reset (now `rtc_init` at boot, calls refused if it failed). All fixed and re-flashed.
- Next: native 820×320, `docs/lcd316-native-plan.md` (firmware spike first, ≥ 30 fps gate; PSRAM bandwidth is the limit).

## Wrap retract (2026-10-27)

- A full tube no longer empties in one tick at the wrap (minutes at the hour, hours at 12): `followClock` (sim
  `physics.ts`, firmware `physics.cpp`) eases the column back over `RETRACT_S` = 2 s (smoothstep) onto the clock as
  it runs on. Wrap = the clock's fill falling back by over half the scale; `remaining` mode refills the same way.
- A clock set snaps: firmware `t` / `T` / NVS restore (`setClockLocal`), sim time controls (set / real / reset view).
  Sweep toggles and demo speed changes do not snap.
- Residue follows the retracting edge (blood: a faint film along the tube, dries in seconds).
- Verified: `check:imu`, `check:meniscus` (339 scenes, max 9/255, UBSan clean), `pio run` (RAM +12 B), sim
  screenshots through a 10:59 → 11:00 wrap (default, blood). Not flashed.

## Vertical watch mode (2026-10-01)

Param `vertical` (bool, Shape group, design key; default off): the watch worn upright, USB end down, hours tube on the left.
- **Liquid** always rests at the bottom (panel left end): the render/physics mirror is `mirrored(p) = remaining && !vertical`.
  `remaining` then only flips the scale and the column length: off = digits 1..11 / 5..55 bottom to top, liquid = time
  passed; on = digits top to bottom, liquid = time left.
- **Digits** are turned a quarter to read upright; a label's digits advance across the tube, centred on the tube's axis
  (`digitBottom*` unused; starting at the near wall if too wide) and on the tick along the tube. Scale X stays the
  along-tube scale (glyph height), Y the across one (glyph width). Sprite planes are baked already turned (same pool,
  no new buffers); bitmap fonts turn in the sampler; the shadow stays down-right as read.
- **Rear ticks under rear digits** share the wall and the axis across the tube, so the liquid moves both by one remap,
  the digits' (`digitDryLens` → `bottomLens`): where a column is wet, a row is tick when the digit source position it
  shows lies wallward of the one under the dry tick's end — unrounded maps (axis-relative float offsets), evaluated at
  the column's wet share, plus the labels' own row rounding as a bound (`TickFollow`, sim + firmware). `tickLens` is
  unused in this case; on-top ticks/digits and landscape unchanged. A tick one clear row short of a label behind air
  stays off it behind liquid and across the meniscus. Firmware: 2 x 80 floats per tube, PSRAM from `render_init`.
- **Physics**: along-gravity is carried by the tube's bottom end — no static edge offset or edge light from it; the
  free slug, film drying and the light angle still feel it; the light angle fades to `lightAngle` when the
  cross-section sees no gravity.
- **Pose**: upright (bottom end down) is the reading pose — only gravity toward the top end or across the tube counts
  as tilt. The front settles at the tube's in-plane tilt from the vertical (level upper surface, the liquid on the low wall whichever end is down, cap 45°, `angleTiltGain` /
  `angleMax` unused; `angleK` / `angleDamp` still set the speed). A slug pressed into the wall it rests on has no
  rebound (both modes): no residual `slugVel` / film.
- **Sim**: the panel is shown turned (drag-tilt remapped); manual input rests upright (along -1), "centre" and
  "raise wrist" follow. `?p.vertical=1`. `check:imu` has a vertical block (upright rest, ±30°, flat, turned over).
- Verified: landscape byte-identical to the previous renderer (`check_render_frames.py`, 9136 strips); 8 new vertical
  parity scenes in `check-meniscus.cjs` (sim vs native firmware, max 9/255); `pio run` builds. Params schema CRC
  changed (the board drops its saved blob once). Not flashed / not seen on the board yet.
- 2026-10-02, ticks follow the digits' remap: landscape still byte-identical (9136 strips); 10 vertical parity scenes
  (2 with different tick / digit lenses) within 12/255; `check-meniscus.cjs` table checks — identical wet/dry optics
  move no tick (plateau case H=80, lens 1), and a lens/height/label sweep keeps one-row dry clearance at every wet
  share 0..256; `pio run` builds. Not flashed.
- 2026-10-02, slug skew (both modes): `angle` is the time edge's lean onto the low wall; the home edge of a free slug
  leans the other way (`edgeSkews`, sim + firmware) — a trapezoid, not a parallelogram, so the gravity-ward end no
  longer has its long leg on the high wall. Vertical: the sign follows across alone (no flip when turned over, no
  ±0.15 g band; on its side the lean sits at the 45° cap). Off the end cap the two leans share one budget — the real
  gap (slosh included) less both caps' reach and the time edge's remaining free lean — so the lean never makes a
  short slug's ends cross. `check-meniscus.cjs`: 72 `skew-*` scenes (low wall longer, no crossing) and an 864-case
  slosh / unlike-caps sweep (never narrower than 0 unless the caps alone already are; 72 rendered), sim vs native
  within 12/255; non-free strips unchanged by construction (`check_render_frames.py`: only free-slug scenes differ,
  digit groups 0); `pio run` builds. Not flashed.

## Physical materials: liquids derived from physical properties (2026-09-25, astra-loop)

The physical simulator is finished as a **material layer over the legacy renderer**, not as the phase-1 standalone renderer
(retired the same day). A liquid is authored from 30 physical properties (`spec/material-schema.json`: refractive index,
absorption RGB in 1/mm, reduced scattering, emission, metallic, phase, density, viscosity, surface tension, contact angle
and hysteresis, solids fraction, drying time, gas mode/level/bubble radius/foam, bore radius, wall, wall index, light
elevation/size/intensity, ambient, exposure) plus a design object (marks, layout, backing, watch behaviour: the
`design.allow` list). `derive(material, design)` (`sim/src/material/derive.ts`, laws in `docs/physical-renderer.md`) fills
every legacy `Params` key — colour by two-flux Kubelka–Munk per channel on the cylinder trace, transparency as the two-pass
transmittance bounded by what the legacy scalar mix can show, dynamics through one viscosity coordinate `μ/(ρr²)`, Ohnesorge,
capillary number and capillary length (Cox–Voinov dynamic angle, Landau–Levich film, Stokes bubble rise) mapped onto the
watch's slowed regime by anchored monotone maps — and rejects (11 numbered reasons) instead of clamping. Every derived
`Params` passes the unchanged preset coherence rules (`sim/src/material/coherence.ts`, extracted from `check-presets.ts`),
so realism is by construction: `npm run check:materials` (≈1000 fixtures: doc fixtures, class boundaries, monotone
viscosity sweep, 800 seeded random materials × designs, real `buildPalette` centre and wall rows at 0 levels).
- **Sim**: "physical material" mode on the main page (`sim/src/material/ui.ts`): physical controls, derived legacy rows
  locked and shown live, design rows editable; the material dropdown changes the liquid only and keeps the user's design (a "preset's design" button takes the preset's), `?material=<id>&m.<key>=` takes both, envelope import/export, `check:material-ui`.
  Editor-style feedback (2026-09-26): a fixed bottom status bar (dot + summary + class/coords line; an "N problems" chip
  opens a problems panel listing every rejection with key chips — material / design / derived), and the rows a problem
  names are flagged red in the material group and the legacy panel (`DeriveReport.problems` carries the keys; clicking a
  problem reveals and focuses its first control).
- **Collection**: 22 material presets (`sim/src/material/presets.ts`, `presets/materials/*.json`, derived
  `presets/physical/*.json` for `gen_params.py` / `e2e.sh`), provenance per property; `images/presets/physical/`.
- **Renderer/firmware**: Params **v24** adds `rimLight`/`rimTint` (side-lit rim of a tinted liquid on a dark ground,
  additive `rimLight·u²·rimTint` per row; 0 in every legacy preset ⇒ byte-identical; mirrored in `render.cpp`,
  `gen_params.py`, presets regenerated; NVS schema CRC 0xb28ec40d → 0x91818d7f, the board drops its saved blob once).
  The phase-1 standalone renderer (`physical.html`, `firmware/src/physical`, `R physical` / `Pbegin…` protocol, 343 KB
  PSRAM layers) is removed; its TS optical kernel lives on under `sim/src/material/optics/`.
- **Board** (2026-09-25, e2e.sh, ESP32-S3 via WSL): `presets/physical/honey.json` flashed and pinned — 46.1 fps, render
  14.89 ms (median of 3 runs × 5), IMU alive, no reboots; parity against the sim on honey `mismatched 1158 of 49312
  (2.35 %), >12/255 off: 0`, the rim band visible on the device; blood 60.8 fps / 9.25 ms. The e2e log's own parity
  line (117 px > 12/255) was taken on the board's restored default preset, not honey (KAIZEN: e2e.sh --preset parity).
- Limits (KAIZEN): the legacy scalar transparency cannot show a colour-filtered backing, so tinted liquids on light backings
  derive opaque with the colour in the body (rear marks hidden); clear liquids' haze clamps in the mix; emissive bodies
  render flat; a weakly self-lit liquid cannot keep the room light (binary emissive rule).

## Per-bubble fizz shading (2026-09-25, astra-loop)

Every bubble used to be the same sprite: one rim colour, a dark core shifted lower-right. Now (sim `drawTube` step 5,
firmware `discRowT` + the per-bubble setup, both from the same formulas):
- **Depth** `Fizz.z` (0 front wall .. 1 back wall, drawn at spawn and every recycle, kept while moving/parking). The
  liquid in front tints a deeper bubble toward the body: `depthK = 1 − fizzDepth·z·(1 − liquidTransparency)`, applied
  as a colour mix toward `pal.rows` (core and pinpoint per bubble at the centre row, rim per row), not as an alpha —
  the disc interior stays an opaque store, rear marks are behind the bubble as before. Opaque liquid: only front
  bubbles show; clear liquid: all alike. Params **v23**: `fizzDepth` (0..1, default 0.7), `fizzBlick` (0..1, default
  0.6); migration fills defaults; the seven presets that pinned an old `v` in their source (pinot, spritz, cuvee,
  nocturne, tide, olive-oil ×2) lost the pin, so import no longer re-defaults their surface fill/blick.
- **Rim per row** `bubbleRimRows[y] = rimLit·(0.35 + 0.45·w)`, `w = amb + (lambert − amb)·lightPhys` (glassW's
  style/Lambert mix without the highlight tent and reflections), `rimLit` = the lit rim clipped to the panel (bright
  presets drive `rim·br` past white, so the factor goes on the clipped colour) and capped below white so the pinpoint
  reads. Firmware: one more per-row palette array (+320 B), light-keyed with the palette.
- **Core offset follows the light**: `yHi = (H−1)/2·(1 − sin(light))` (continuous from `TubeState.light`),
  `dir = normalise(−0.7, clamp((yHi − y)/(H/2)))` in screen space (x mirrored into the liquid frame under `remaining`);
  the core shifts by `−dir·r·fizzShadeOff` (magnitude as before). A bubble above the highlight row has its core up,
  below it down; the tilt sweeps flip nothing.
- **Pinpoint** for r ≥ 2.5 and `fizzBlick` > 0: radius `max(0.6, r/4)` at `dir·0.4·(r − 1)` (straddles the lit edge
  of the core; at 0.55 it sat on the bright ring and vanished), neutral white × `brightness`, depth-tinted, mixed into
  the pixel colour in 888 before the one blend. Firmware kernel templated on it so small bubbles pay nothing.
- Verified: sim tsc/build, `check:presets`, `check:meniscus` (151 frames, max 9/255, UBSan clean),
  `check_render_frames.py --no-fizz` byte-identical to the pre-change renderer (9136 strips; new `--no-fizz` and
  `--big-fizz` harness modes), `--big-fizz` UBSan clean. PlatformIO RAM 89 216 B (+2 240: `z` 1 920 + rim rows 320),
  flash 1 504 319 B (+2 328). Board (same params A/B against HEAD b193d05, IMU alive): default preset fizz stage
  +0.26 vs +0.22 ms; heavy scene (fizzCount 120, fizzSize 5, lightPhys 1) 5.83 vs 4.77 ms pinned, 5.92 vs 4.64 ms
  with the IMU live — about +1 ms at the extreme, accepted. Five kernel variants (alpha fade, template split, veil
  helper, interior fast path, colour mix) all measured within noise of each other on the S3 while the host shows no
  gap at all; the remaining cost is not in the pixel arithmetic that was changed. Last board build predates the
  pinpoint depth tint (one blend per bubble). Screenshots: `fizzSize 14` on cola/champagne, transparency 0/0.5/1,
  across ±0.8, remaining, free slug, real sizes on six presets.
- **See-through interiors (same day, from the user's board test):** a fizz bubble's interior is no longer filled.
  `bubbleDark` is now the opacity of a black tint over the liquid as-is (0 = bare ring; the spirit-level bubble keeps
  its filled `bubbleIn`), scaled by the depth factor; the pinpoint and the tint are fused into one premultiplied
  write (`blick·g/(g + tint·(1−g))` at `cov·(g + tint·(1−g))`, Astra's fix for the untinted hole under the
  pinpoint's AA fringe). Rear ticks/digits show through the rings. Firmware jumps over the interior span per row
  when tint 0 and no pinpoint on that row (output-neutral: `--big-fizz` now cycles bubbleDark 0/0.5/1 and is
  byte-identical against the kernel without the skip). Board, `e2e.sh --ref 1366e97` on the board's own preset
  (fizzSize 5.5, bubbleDark 0.27): opaque 5.34 ms vs see-through 5.64 ms, quick-mode noise. The user's extreme
  scene (120 bubbles of size 16, 92 % transparent): 26.6 ms opaque, 29.6 ms with a 0.06 tint (every interior
  pixel blends), 25.7 ms at tint 0 — the ring's bounding-box arithmetic dominates, not the interior (KAIZEN).
- **Rim shading and core rule (same day, user's olive preset: "bubbles sometimes too dark"):** the ring's row factor
  is now `0.8 · luma(rows[y]) / max luma` — the rim darkens exactly as the liquid does at that row, no more (the
  fixed 0.35–0.80 light ramp left bubbles darker than a shallow-shaded liquid around them when `bubbleRim` is
  darker than the body). The core radius is `r − 1` (ring 1 px at its thinnest) and `fizzShadeOff` only shifts
  it, clamped to `r − 1`: with a large offset small bubbles used to lose their core entirely (`r − 1 − off ≤ 0`)
  and drew as solid discs of rim colour; now they are lit crescents with a see-through interior. Board, user's
  preset: fizz stage 4.9 ms (quick mode).
- The morning's "baseline" (3.59 ms) was on a different preset: the v23 schema CRC reset NVS to `presets/1.json` at
  first flash. Leftovers (KAIZEN): no depth sort, uniform ring brightness around the bubble, centre-row tint target
  for core/pinpoint, bench tooling gaps (preset pinning, IMU-dead boots, live-IMU runs).

## Perf pass (2026-09-23)

Bench scene (board NVS preset, `bench.py` 10:09:30): **27.4 → 35.0 fps, render 28.06 → 20.73 ms**, parity
>12/255 off 2 → 0. Cause: on the ESP32-S3, libm `fminf/fmaxf/floorf/ceilf` are flash calls, float `/` is ROM
`__divsf3` and `sqrtf` is a software loop, and the meniscus / glow / foam loops made a dozen of them per pixel.
render.cpp now uses inline `fmn/fmx/ffloor/fceil` everywhere (same values), reciprocals for loop-invariant
divisors, and squared-distance tests in the fizz discs. The glow ramp, surface band and fizz disc pixel loops
are noinline row helpers (`rampRowR/L`, `bandRow`, `discRow`). Stage costs: edge glow 4.7 → 1.6 ms, surface band
3.7 → 2.0, fizz 2.3 → 0.9. `check_render_frames.py` (4000 host scenes) is byte-identical to the pre-pass
renderer; `check:meniscus` is unchanged (max 9/255). The fizz ring uses `sqrtApprox` (≤ 2.1e-7 relative error;
a 1/256 alpha step in 2.5e-7 of the samples). No new buffers. Remaining costs and ideas: KAIZEN (perf pass leftovers).

## See-through meniscus surface (2026-09-23, from the user's phosphor-vial photo)

The photo: the surface of a pale green liquid in a clear vial reads as an almost transparent ellipse — a
pale wash over what is behind, a slightly darker liquid-tinted line where the contact ring meets the far glass
against the white paper, a bright line along the front contact line and a soft white blick on the surface.
The filled, shaded band (`surfaceBand`) could not do that: its interior opacity was the only opacity, so the
rim faded with it. Params **v21** (migration fills defaults, NVS schema CRC changed → the device drops its blob):
- `surfaceFill` (0..1, default 1): opacity of the concave dish's shaded interior. The rim keeps its own opacity
  (`strokeA · surfaceRim …`), so at 0 the rim alone draws the surface. The foam veil scales with it.
- `surfaceBlick` (0..1, default 0): specular patch on the dish, `liquidHi` coloured, a row tent centred on the
  light angle's highlight row (same cylinder point as `highlightTop`) with its own height (`BLICK_H` 0.18 of the
  tube each side — independent of `highlightH`: the user's config had the body strip off and saw no blick),
  `4u(1−u)` across the band, × edge light, × (1 − pull); concave only. It needs a light `liquidHi`: a dull
  highlight colour reflects a dull blick.
- Rim colour and opacity now follow the backdrop (`backK` = luma of the tube-back row / 255): over a dark
  back the lit rim as before (`liquidHi`, light side only, row shaded — byte-identical there); over a light
  back a deep liquid contour, `blend(row, darkC, 0.75)`, at light-independent opacity (absorption along a
  grazing path, not a reflection). Alpine / spritz / cuvee: the white-on-white rim used to vanish; now a
  contour, as the far ring in the photo. A first pass with the body colour at 50 % was still too pale on
  paper (user: "light on white, hard to see").
- Fill, blick and rim are composited as ONE write per pixel (premultiplied sum, one division on multi-layer
  pixels only: the 1–2 rim px per row and the blick rows). Separate writes stacked the firmware's ±1 LSB
  blend rounding twice when two layers darken the same pixel (tinted rim over the fill on a white back:
  17/255 at a 13 %-covered end pixel). Single-layer pixels take the old path unchanged.
- Rear marks under the band (review finding, same day): the mark compositor used to count the dish as liquid
  only where ≥ 0.5 opaque (`bandMarkExtent`) and drew marks dry past that, so at `surfaceFill` 0 a black rear
  tick erased the rim and the blick, and fill 0.499 → 0.501 jumped the mark boundary by 4 px. Now the mark
  bounds are the body only and the band is composited per pixel (`markFn` / `Mark::bandMark`, from per-row
  `BandInfo`: profile, stroke width, fill/blick/rim weights, pull): the mark is liquid-tinted by the fill's
  own opacity there, dry for the rest, in one write scaled by what the rim and blick let through. The
  protection covers the band's whole footprint, including its `edgeSoft/2` overlap into the body (a second
  review round found the blick erased on the first body pixel: the body path ran first, and a body pixel
  below the time edge's profile was assigned to the home edge's band). The wet/dry colour mix and the blend
  are computed in 888 and rounded once — the first version rounded three times and hit 17/255 against the
  firmware with a blick over ordinary ticks. The wet/dry warp and the digit shadow plane switch at the body
  edge (was: edge + the ≥ 0.5 extent). Harness invariants are pixel-based now (hidden at rest under an
  opaque dish, shown when receding or flattening, rim and blick kept over a black mark, no jump across
  fill 0.5), both edges, both fill directions, plus parity scenes with blick 0.8 / fill 0.35 over marks.
- Verified: sim tsc/build, `check:presets`, `npm run check:meniscus` (invariants + 139 native/sim frames, max
  channel delta 9/255, UBSan clean), PlatformIO build (RAM 87.4 KB — six per-row weight arrays per tube —,
  flash 1.49 MB). Not flashed or benchmarked on-device: bandRow gained a lambda and a division on rim/blick
  pixels, bandMark two divisions per mark pixel within a band's footprint; expect the surface-band stage within ~0.1 ms
  of its 2.0 ms. Defaults reproduce the old look except the rim tint on light backs.
  [before / after](docs/meniscus-see-through.png): pale green on a light back, alpine, frizzante, cryo with
  `surfaceFill 0.25, surfaceTone 0.6, surfaceBlick 0.8, surfaceRim 0.9, surfaceWidth 5`. Existing presets unchanged;
  the new `phosphor` preset (Phosphor sample: the photo's pale green solution in a clear vial on white paper,
  marker labels on the glass, standard rod only) carries this look (`surfaceFill` 0.35, `surfaceTone` 0.3 for a faint green wash in the dish,
  `surfaceRim` 1, `surfaceBlick` 0.8) plus `frontBright` 4 for the bright front contact line. `check:presets` ok (watery, translucent, wetting, no gas).

## Forward meniscus plan (2026-09-22, from images/thick_meniscus.png + images/fizz_on_edge.jpg)

The trailing edge reads well since the residue; the leading edge was a 2D cutout with a flat
bright fringe (`frontBright`) and a dim glow. Two realism points, the first done in this session:

1. **Surface band ("film layer"), DONE — `surfaceBand` / `surfaceRim`.** Seen side-on, the meniscus
   is not a line: the contact ring on the glass wall projects to a (nearly) straight line at
   `xe + meniscusDepth − bulge`, while the drawn curved profile is the mid-depth section. The lens
   between them (thick at the centre row, closing to zero at the top/bottom walls, changing with
   the pressure bulge and contact-lag `cap`) is the visible dish:
   - concave (wall ring ahead of the profile): `surfaceWidth` limits a shaded band which
     closes at the wall ring. The inner shoulder blends the body toward the deep liquid colour;
     a smooth gradient leads to the lit outer rim (`surfaceRim`). `surfaceTone` still shifts the
     band toward dark liquid or the highlight. Stroke and rim use pixel-footprint coverage, so
     fractional motion does not snap a full-bright pixel on/off and both ends are symmetric.
     Both curvature branches fade below 1 px of ring/profile separation, removing the previous
     discontinuity at 0.5 px. The concave band no longer fades with the wet film (2026-09-22: a
     re-forming interface read as a fade-in while settling); motion only reshapes it through `cap`
     (a receding line deepens the dish). Dynamic contact angle: a line receding at speed (pull = instantaneous
     edge speed / 12.5 px/s, not the draining film) meets the glass tangentially, so the dish is liquid
     thinning into its film: band colour → liquid row by pull, alpha × (1 − pull·u) across the band, rim
     × (1 − pull) — no dark shoulder or lit outline over the trail; both are back the moment the line stops. Rear-mark bounds extend only over the part of the stroke
     whose drawn opacity a·(1 − pull·smoothstep) is ≥ 0.5 (`bandMarkExtent`, closed-form inverse
     smoothstep; per-row `markR/L`), so a thinning receding band doesn't hide ticks/digits as liquid;
     the foam veil follows the same pull profile. `a` is the curvature-adjusted opacity strokeA·min(1, tw),
     so a flattening/wobbling band (tw < 0.5 px at full strokeA) never hides a mark it doesn't visibly
     cover. Checks: bounds per edge × fill direction via `markBounds` (sim test hook), receding and
     flattening (depth 0.2 / 0.45). Its unlit edge darkens without reducing opacity.
     The surface now composites AFTER residue and the optional highlight inset. The old residue
     exclusions are removed: faint/re-forming bands blend over the actual smear rather than
     cutting a hole through it or having residue painted back over their rim. Rear-mark bounds
     extend only when stroke opacity (including `surfaceBand`) reaches 0.5.
     No extra firmware buffers, tables or allocations; existing static row arrays are reused.
     Trailing white fringe (user's white-glass preset): residue/wet film now paints BEFORE the
     body's anti-alias ramp. Previously it was masked by `(1 - coverage)` over a body already
     blended against white, leaking white at the junction even with surface shading disabled.
     Glow blends over the same residue backing; overlapping AA ramps of a tiny bead composite
     once. Convex noses never fade either (2026-09-22): the thin nose blends toward the local backing
     (`backR/L`, first pixel past the AA ramp, sampled after the residue/wet band and BEFORE the body
     and glow, plus the first step-3c wet-film pixel in non-trace mode) — bare back, or the receding
     edge's liquid-coloured wet film / residue — so no glow width can bring back a white crescent
     (checked with edgeGlow 0 and 12, both edges, both fill directions). Firmware: +4 static
     per-row arrays in the render context (2×float, 2×uint16 × TUBE_HEIGHT_MAX). Fixture: `sim/tools/fixtures/meniscus-trailing.json`.
     [Trailing edge before / after](docs/meniscus-trailing-fix.png) uses the supplied settings.
   - convex (wall ring behind the profile): the nose inside the profile is a thin lens, blended toward a
     pale "thin liquid" tone (weight 1 − √(1 − s)); the existing soft edge / frontBright keep the rim.
   Advance vs recede is carried by the bulge sign (`meniscusTiltGain · edgeLight` + `cap`).
   Not done: the far-wall contact line as a separate visible curve, or physically solved
   reflection/refraction. The shoulder and rim are an inexpensive shading approximation. Opaque
   convex liquids get limb darkening instead of the pale lens (weight = `liquidTransparency`).
   Params **v19**: `surfaceBand` (0.5) / `surfaceRim` (0.6) / `surfaceWidth` (4) / `surfaceTone` (0), migration fills defaults; the NVS
   schema CRC changed, so the device drops its saved blob on first boot (export first if needed).
   Verified: sim build and preset checks, PlatformIO build; `npm run check:meniscus` checks
   symmetry, subpixel motion, flattening, residue, faint-band rear marks, receding edges and
   gradients, trailing wet-film joins and tiny beads, then compares 54 native/sim frames (max channel difference 9/255; UBSan clean).
   With residue disabled and neither edge receding, 4000 native strips are byte-identical to
   the pre-fringe-fix renderer; another 4000 residue-enabled stress frames pass UBSan.
   Not flashed or benchmarked on-device (bench.py has the `surfaceBand` stage).
   Visual comparison: [before / after](docs/meniscus-surface-comparison.png).
2. **Fizz at the surface, DONE — `fizzEdgeRise` / `fizzFoamLife` (params v20).** A bubble
   reaching the fill edge used to respawn at the far side, so the surface was the one place fizz
   was never seen; the photo shows the opposite. Now:
   - `fizzEdgeRise` (0..1, default 0.3): the face-up rise gets a component toward the *exposed*
     surface, so bubbles reach it at rest. The exposed surface is the time edge, or the home edge
     of a free slug whose time edge sits against the far end (the user's `remaining` + `freeLiquid`
     + `freeHomeK` 0 look: the visible meniscus there is `edgeXL`, the time edge is at the panel
     border). `drawTube` publishes both per-row surfaces and an exposed mask for the stepper.
   - `fizzFoamLife` (s, default 6, 0 = old respawn): a bubble reaching an exposed surface parks
     *on* the meniscus: caught as its rim comes within 2 px of the surface profile (with a
     concave surface band, its inner rim: the foam floats on the liquid, not out on the band that
     climbs the wall to the contact ring), it glides on until its centre sits on the profile, half
     out of the liquid, so the
     foam forms the surface instead of collecting behind it; later arrivals pack behind
     (`Fizz.life` ≠ 0, sign = which edge; no new buffers beyond the per-row fronts). Free bubbles
     are checked with their whole disc (the tightest row), not the centre: a rim within 2 px of
     the profile is caught at the foam surface and recycled at any other edge, respawning inside
     the liquid of its new row; the render clips free-bubble pixels to the liquid (one-frame lag of
     a fast slosh) and clamps foam to the current profile. Before, tilting showed big bubbles
     poking up to 4 px past the edge and foam lagging a receding surface by up to 10 px (tilt
     harness: 46 → 1–3 cut, 0 outside, per 500 frames). Over a concave surface band the foam is
     seen through the liquid wedge climbing the front glass: veiled by the band (`FOAM_VEIL` 0.7 ×
     band opacity at the profile, fading to 0 at its outer rim). The column-end respawn (`len` = column − 6 px) no longer fires for a bubble heading
     to a surface: it used to recycle them before they reached the front on the middle rows, so
     foam could only park on the rows where the meniscus falls back (behind a convex dome).
     Parked bubbles follow the surface (lag behind an advance, pushed back by a
     recession), slide along the meniscus toward the higher contact line — the horns, where the
     foam ring forms — and pack: stopped behind a bubble in front (second layer), pushed apart
     from one beside, slide blocked by a touching neighbour so they line the surface. Pairs among
     parked bubbles only (≤ 64², 50 Hz, trivial). Life is random ±50 %; shaking counts it down
     4× faster; tilting the surface down (rise pointing away) releases the foam into the flow.
     The last 0.3 s is the pop: the disc swells 1.6× and fades, breaking the surface.
   - Fizzy presets: frizzante/champagne/cola (`fizzEdgeRise` 0.5, life 4–5), cryo (0.6, 2 s:
     boiling), honey/molten (0.2, 15–20 s: trapped air). Everything else inherits the defaults;
     with 8 slow bubbles the default look accumulates only occasionally.
   - Verified: sim build/tsc/check:presets, `npm run check:meniscus` (54 native/sim frames, max
     channel delta 9/255, UBSan clean; fizz is off there), a sanitized host stress of
     renderTube + stepFizz (9600 steps, 24 scenarios incl. mid-run `tubeHeight` changes and
     empty/full columns, ASan+UBSan clean, ~22 k parked-bubble-steps), PlatformIO build (+1 KB
     static: `life` per bubble). Browser runs: frizzante forms a ring at both corners, the user's
     preset lines the visible (home) meniscus, along-tilt toward the surface holds the foam,
     away releases it within 2 s. Not flashed or benchmarked on-device.
     Foam-in-meniscus follow-up: headless sim runs (frizzante, cola, the user's convex preset with
     more bubbles) show the foam on the band / dome front; a sanitized native stress of the
     firmware (50 scenarios, ~124 k parked-bubble-steps, concave/convex/flat, free/pinned,
     remaining, `tubeHeight` change mid-run) keeps every parked disc inside the front, ASan+UBSan
     clean; check:meniscus unchanged (54 frames, max delta 9/255); PlatformIO build OK.
     Limits raised: `fizzCount` UI max 60 → 120, `fizzSize` UI max 8 → 16. Pool per tube (sim
     `FIZZ_MAX`, firmware `MAX_FIZZ`) = 240, the sliders' worst case (120 × up to 2 with
     agitation ≤ 1); a count pushed past it over serial is capped and reported (sim console warning,
     firmware `error fizz pool:` line per new peak via `fizzOverflow()`). Not benchmarked on the
     device: 240 size-16 discs per tube are far beyond the old worst-case fizz pixel work.
   - Review round (four issues, all fixed and re-measured in sim and native firmware):
     band veil is weighted by each pixel's footprint over the band (the foam added a 136/255 step
     per 0.02 px edge move with the old per-pixel-centre test, 8/255 now); a bubble is recycled or
     caught only when the flow carries it into a surface, otherwise its centre just rides the
     surface (released foam drifts back in instead of respawning: 0 teleports); packing is a
     pairwise relaxation after the wall/front clamps, swept front to back (3 sweeps), the rear one
     stepping back when both are pinned, forward creep capped at the rise speed, and a free bubble
     touching the foam joins it at the back (120 × 8 px bubbles, 3000 ticks: overlaps > 25 % in
     17–100 ticks, mostly the initial mass catch, vs 2929 before; ~0.01 pairs/tick after warm-up).
     Every bubble is drawn with its centre inside this frame's surfaces (at most half out, like
     the foam); the per-pixel free-bubble clip is gone. A free bubble joins only foam parked on the
     side it heads for (not the other edge's, nor foam still to be released that tick): reversing a
     free slug caught 23 bubbles for the wrong surface before, 0 after (native, 40 runs).
   Not done: foam left on the residue behind a receding edge, bubbles nucleating on the glass
   (zero-speed state) — see KAIZEN.

## Play hold (2026-09-10)

- Substantial opposing tilt strokes within 2 s start a 5 s free-flow hold. Each stroke changes
  filtered in-plane gravity by at least 0.35 g; its direction must oppose the previous stroke
  (dot product < −0.5). After play starts, further substantial strokes refresh the hold.
- The hold overrides reading through gentle angles; once it expires, the existing smooth tilt
  response resumes. Steady hand-down, a single raise, small jitter and slow posture changes do
  not start or refresh a hold in replay tests. Real wrist motion still needs feel tuning.
- Params v17 adds `playHold` (0–30 s, default 5; 0 disables). Older settings gain the default
  while retaining their viewing angles. Pinned mode cancels play. Six scalar floats and a bool
  per tube track the gesture; all state remains statically owned, with no allocations.
- Verified: IMU/play replays, material checks, simulator build, native firmware motion checks,
  and PlatformIO build. Static RAM increased by 64 bytes. Not flashed or wrist-tested.

## Tilt-controlled reading (2026-09-09)

- `freeLiquid` now enables automatic flow: below `readTiltStart` (20°) the slug and slosh settle
  home; above `readTiltEnd` (50°) gravity moves it freely. Smooth interpolation and a 250 ms
  follower soften the transition. Both filtered gravity axes count, before input gain/deadzone.
- Reading persists while held, with no wrist gesture or timeout. Defaults and liquid presets enable
  it; `freeLiquid=false` remains an always-pinned override (also used by the xenon plasma preset).
- Params v16 replaces `readFaceUp/readAlongMax/readTurn/readHold` with the two angle controls.
  Imported/browser v15 settings receive the new angle defaults and retain their pinned override.
  Firmware's existing schema guard rejects the old NVS blob on first boot after flashing; export
  a custom device look before upgrading if it needs preserving, then import/push it via the simulator.
- Regression coverage: motion replays, both fill directions and fill extremes, minute-long viewing,
  both tilt axes/diagonals, artistic gains, preset settling, migration and overlapping thresholds.
  The initial tilt change reduced firmware state; no buffers or allocations added.
- Verified: `check:imu`, `check:presets`, simulator production build, browser tilt/read interaction,
  and PlatformIO firmware build. Native C++/sim comparison ran 45,000 physics frames with 180
  sampled states: maximum slug difference 0.00037 px. Not flashed or tested on the wrist yet.

## Toolchain (decided)
- **PlatformIO 6.1.19** (installed via `pipx`, binary `~/.local/bin/pio`) + **pioarduino platform 55.03.311**
  = Arduino core 3.3.11 on ESP-IDF 5.5.5. Stock `espressif32` platform is stuck on Arduino 2.x and can't
  build Waveshare's `esp_lcd`-based display driver; the wiki requires core ≥3.3.0.
- Board: `esp32-s3-devkitc-1` with overrides for the N16R8 module (16 MB QIO flash, 8 MB OPI PSRAM,
  `default_16MB.csv`, USB CDC on boot). No ready-made board JSON exists for this Waveshare board.
- Serial/flash port: `/dev/ttyACM0` (native USB-JTAG/serial, VID:PID 303A:1001). User is in `dialout`.
- Commands (from `firmware/`): `pio run` · `pio run -t upload` · `pio device monitor`
- Display path: Waveshare's `esp_lcd_sh8601` driver (copied verbatim into `firmware/lib/esp_lcd_sh8601/`),
  init sequence verbatim from their `03_LVGL_V8_Test.ino`. Drawing via Adafruit GFX into a 536×240 RGB565
  framebuffer in PSRAM, staged through two 72-row internal DMA strip buffers (owned by display.cpp).
  Note: the driver does NOT support `esp_lcd_panel_swap_xy` (aborts) — orientation comes from MADCTL (0x36).
  `-DUSB_LEFT=1` (default) uses MADCTL 0x30 = USB-C on the left; 0 gives Waveshare's 0xF0 (USB right).
  Panel wants big-endian RGB565: `PsramCanvas` stores pixels pre-byte-swapped so the push is a plain memcpy
  (swapping at push time cost ~20 % fps). Before the fix the green bars rendered blue.
- Serial monitor: `pio device monitor` is silent until you send a command (firmware only prints on request);
  `echo h > /dev/ttyACM0` also works.

## Pinout (verified from Waveshare demo code AND arduino-esp32 variant `waveshare_esp32_s3_touch_amoled_191`)
| Function | GPIO |
|---|---|
| AMOLED QSPI CS / PCLK | 6 / 47 |
| AMOLED QSPI D0 D1 D2 D3 | 18 7 48 5 |
| AMOLED RST | 17 |
| AMOLED TE / PWR_EN / backlight | none (-1) — brightness via cmd 0x51 |
| I2C SDA / SCL (QMI8658, also touch on touch SKU) | 40 / 39 |
| QMI8658 address | 0x6A or 0x6B (firmware probes both; WHO_AM_I = 0x05) |
| QMI8658 INT1 / INT2 | 45 / 46 (variant header) |
| Battery ADC | GPIO1 = ADC1_CH0, 12 dB atten, voltage ×2 divider |
| TF card (SDMMC 1-bit) | D0=8, CMD=42, CLK=9 |
| UART0 | TX 43, RX 44 |
| Panel QSPI clock | 40 MHz (demo default) |
RTC: the demos contain no external RTC driver — assume ESP32-S3 internal RTC only (verify on schematic in `vendor/waveshare/` if needed).

## What is flashed on the board right now
`firmware/` @ this commit. Boots into the **liquid face** (`l`) = 1:1 port of the sim renderer + physics
with `presets/1.json` baked in, driven by the live IMU at 50 Hz; **~40 fps**. Serial commands @115200
(newline-terminated): `l` liquid, `c` calibration face, `h` hello, `f` fps bench, `s` status line,
`i` IMU CSV stream, `t HH:MM[:SS]` set clock (no RTC battery — power-on resumes from the sim time saved to NVS on `T` and each minute, else 10:09:30),
`d<N>` demo speed (×N, `d0` freeze, `d1` real), `w<N>` minutes sweep (minutes tube empty→full→empty every N s, `w0` off; NVS), `p<name>=<value>` set ANY param live by its sim name
(`pliquid=#39ff14`, `pfizz=0`, `pcontactAngle=140`), `p?` dump params as JSON (sim-importable), `p!` reset
to the preset, `b<0-255>` panel dimmer, `r` reboot, `?` help. Same protocol over **BLE** (Nordic UART Service,
advertised as `liquid-watch`; NimBLE-Arduino, RX queued into `loop()`, replies notified in MTU-3 chunks).
`TUBE_HEIGHT_MAX` = 80: the two internal-DMA strips (2 × 536 × 80 × 2 B) must leave room for the BT controller,
else `display_init` fails at boot before `ble_init`.

## Firmware e2e testing (from `firmware/`)
- `tools/device.py [CMD ...]` — serial transport, auto-detects the board: `/dev/ttyACM*` when usbipd-attached
  to WSL, otherwise the Espressif COMx on Windows through a `python.exe` bridge (`$LW_PORT` overrides).
  Opens with DTR=RTS=1 — pyserial's default open sequence *resets the ESP32-S3* (DTR0/RTS1) on both OSes.
- `tools/bench.py [--stages] [--stage name=v]` — fps in a pinned scene (`t 10:09:30`, `d0`, `inputGain=0`),
  median of N 2-s windows; `--stages` toggles digits/ticks/fizz/glow/… off one at a time and prints each
  stage's cost in ms. Touched params are restored from a `p?` snapshot (not `p!`, which would clobber NVS).
- `tools/compare-device.py` — pixel parity of both strips vs the sim renderer (`x` dump); bar: mismatches
  must not grow, none > 12/255.
- `tools/flash.sh` — `pio upload` over `/dev/ttyACM*` or `flash-win.sh` when the board is on Windows.
- `tools/e2e.sh [--stages] [--no-ble] [--no-flash] [--label X]` — build → flash → bench → parity, appends to
  `firmware/.compare/e2e.log`. `--no-ble` builds with `-DNO_BLE` (stubs in ble.cpp).
- Boot banner now ends with `reset <reason>` (`esp_reset_reason`: poweron/sw/panic/task-wdt/brownout/usb/…);
  `device.py` prints `BOARD REBOOTED (<reason>)` whenever a banner shows up in a reply.
- BLE disconnect does **not** reboot the board: 6 connect→subscribe→disconnect cycles from Windows
  (`tools/ble-session.py`, bleak under `python.exe`; also does full command/notify round trips), serial shows `ble: connect` … `ble: disconnect 531`, no banner, clock intact.
- Serial-open resets: explicitly clearing DTR/RTS at open reset the board 5/5 in one session and 0/2 later
  (timing-dependent); DTR=RTS=1 never did. Keep device.py's open sequence.
- Scene matters: fps varies 19–25 with fill level / tilt, so only compare pinned-scene numbers.

## Perf baseline (2026-08-27, f0a3de7, `-Os`, BLE on, preset from NVS, sprite font 7 @ 3.5×3.25)

- **20.6 fps, render 44.4 ms, push-wait 0.02 ms** — entirely render-bound; ~4 ms/frame of non-render loop
  (physics, IMU, serial). No-BLE build: 20.0 fps / 46.1 ms → BLE costs nothing at render time.
- Stage costs (render ms saved when off): **digits 20.7**, edgeGlow 4.0, ticksH 3.9, fizz 2.7, ticksM 2.3,
  lens 0.8; digitShadow, meniscus, wetFilm, glass*, transparency ≤ 0.2 each.
  → the sprite-digit compositing is half the frame: hand-off 3 (layer cache) is the big lever, not the math.
- Parity: 163–221 of 77184 px differ by ≤ 1 LSB (digit glyph rounding), 0 px > 12/255.

## Perf hand-off 1 (2026-08-27, docs/perf-handoff-1-math.md) — 20.6 → 38.6 fps, bit-exact
| step | fps | render ms |
|---|---|---|
| baseline `-Os` | 20.6 | 44.4 |
| `-O2` (`build_unflags = -Os`) | 25.1 | 35.9 |
| + params generation counter, param-only caches, integer mark path, glyphs on internal heap (lazy) | 42.0 | 20.0 |
| same, but deterministic memory: glyph pool in PSRAM (boot-time), glow tables static | 36.0–38.6 | 22.0–23.9 |
- Stage costs after (ms, final run): digits 9.8 (was 20.7), edgeGlow 3.4, ticksH 2.1, fizz 1.4, ticksM 1.3, lens 0.4.
- `paramsGen` (main.cpp) is bumped on every `p` write, `p!`, NVS restore and passed to `renderTube`;
  every param-only table in render.cpp is keyed on (gen, H): tick/lens row warps, lens row map, fizz
  magnification, corner mask, meniscus row terms, label layout (+ its two motion-derived ints), palette
  (+ exact `light`), edge-glow 565 tables (+ exact `lightK`). Exact float keys instead of the ½° quantisation
  the hand-off suggested: hits at rest, bit-exact in motion.
- Mark path is integer: transparency/contrast hoisted into `Mark`, sprite alpha via a 256-entry LUT built
  from the float formula, tick emboss via per-channel LUTs, tick warped ranges once per (wet/dry, minor/major).
- Memory: internal heap after BLE init is **37 KB** free (59 KB static). Glyph pools (2 × 18 KB) therefore live in
  PSRAM, allocated once in `render_init()`; putting them in internal RAM is worth ~2 ms but the BT controller
  then fails to start (build with 100 KB static hung in `ble_init`). Rule: no lazy allocation (CLAUDE.md).
- Parity unchanged: preset 1 / mercury / glow 0 px > 12/255; cryo (132 px) and free (1 px) deviate identically
  on the pre-change firmware — pre-existing, see KAIZEN.

## Perf hand-off 2 (2026-08-27, docs/perf-handoff-2-dualcore.md) — 38.6 → 45.5 fps, bit-exact
| build | fps | render ms (wall) | cores h / m ms |
|---|---|---|---|
| hand-off 1 final (sequential) | 38.6 | 22.0 | — |
| one tube per core (worker stack 8 KB) | 45.5 (spread 43.5–46.0) | 13.9 | 14.7 / 10.6 |
| final: worker stack 4 KB (~1.5 KB used) | 44.1 (spread 42.1–44.6) | 14.6 | 14.7 / 10.6 |
- `render.cpp`: all per-frame mutable state (strip pointer/geometry, row cache, edge and bound arrays, palette,
  labels, glow tables, glyph pool, fizz) lives in a static per-tube `Tube` context (`tubes[2]`, ~9 KB each,
  fixed footprint); `Mark` carries a reference to its tube; LUTs are built once in `render_init()`. Only the
  read-only LUTs and `tubes[2]` remain file-static, so `renderTube(0)` and `renderTube(1)` may run concurrently.
- `main.cpp`: pinned core-0 task `render0` (prio 1, 4 KB stack, ~1.5 KB used) draws hours into `strip[0]` while
  `loop()` (core 1) draws minutes into `strip[1]`; task-notification hand-shake both ways. Outside `renderBoth()`
  the worker is blocked, so serial/BLE commands, param writes, physics and `x` need no snapshot. Both strips are
  pushed after the join; `display_wait_pending(display_bands(H))` frees the hours strip as soon as its own DMA
  bands finish while minutes' are still in flight (push-wait stays 0.01 ms).
- `f` prints `cores h / m` (per-core render ms); `s` prints `worker-stack-free` (bytes).
- Stage costs (ms of the wall time): digits 7.1, edgeGlow 2.2, ticksH 2.0, fizz 1.2, ticksM 0.5.
- Soak: `d60` for 60 s — no watchdog / reboot, heap and worker stack unchanged; worst frame 36 fps with both
  tubes filling (cores 19.1 / 17.8). BLE central connected: 41.0 fps vs 41.2 unconnected, NimBLE left on core 0.
- Parity: 191–209 px (bench) / 140 px (after soak) ≤ 1 LSB, 0 > 12/255. The 45.5 vs 44.1 gap is within the
  medians' spread (see KAIZEN from hand-off 1: always compare medians of ≥5).

## Push "crash" (2026-09-01, fixed) — DualOut blocked on a full CDC ring
- Symptom: pushing a preset (BLE push, or any push while the CDC host was gone with DTR still
  asserted) froze the board: replies stopped after ~7 `ok`s, fps collapsed to ~1.2 (render 13 ms —
  loop() itself crawled at ~10 bytes/s), minutes-long self-recovery; user-visible as a dead/black
  screen. Traces themselves were exonerated: traces=1 + d3600 sweep + full serial blood push were all clean.
- Root cause: `DualOut::write` wrote every reply byte to `Serial` unconditionally; with the CDC host
  absent (or a stale asserted DTR with no reader) the 256-byte HWCDC ring filled and each further
  byte cost `tx_timeout_ms` (default 100 ms) in `xRingbufferSend` — 5 KB of echo+replies per preset
  push = minutes of grind inside `loop()` (NimBLE host on core 0 compounded the render starvation).
- Fix: `Serial.setTxTimeoutMs(10)`, DualOut stages per line and flushes in one bulk
  `Serial.write(sBuf, n)` gated on `Serial.isConnected()`. (First attempt used timeout 0: a momentary
  host read-gap then dropped bytes mid-line — the `p?` JSON arrived truncated; per-byte writes are
  either wedge-prone or lossy, per-line bulk is neither.) Verified: serial push 150 params in 15 s @
  47 fps. BLE-push re-verification pending (Windows radio was off).

## Traces on glass (2026-09-01, sim + firmware, bit-exact pipeline)
_Deposit law, colour and drainage superseded by "Residue physics (2026-10-02)" below._
- A receding edge leaves a **residue** on the glass where the liquid has been (blood smear, syrup
  coating, legs); the wet part **drains back after the liquid**, the stain dries: `traces` (bool),
  `traceAmount` 0..2 (>1 boosts through the attenuation, clamped per pixel), `traceDry` 0.1–2 s
  when flat — tilting along the tube dries up to 5× faster (`TRACE_TILT_DRY`), `traceThin` 0–3
  (edge speed thins the deposit; at 1, 100 px/s halves it — `TRACE_THIN_REF_PX_S`),
  `traceFollow` 1/s (drain-back rate at 25 px from the liquid),
  `traceStain` 0..1 (fraction of a fresh deposit the drain-back leaves behind; on-screen stain
  opacity ≈ traceStain × traceAmount),
  `traceFilm` 0..1 (2026-09-22: permanent film over the whole glass as a residue level — the tube
  never looks perfectly clean; render-only floor of the per-column value after the blur, so it
  gets the streak, wall weight, under-liquid coverage and wet band like any residue; forces the
  full column range, i.e. the dry side is blended every frame: ~5.7 ms worst case per tube).
  Params v15 unchanged (additive keys; NVS CRC changes → stored params fall back to the preset).
- Physics (sim `stepTube` / fw `stepTube`, identical): per-tube residue `Uint16Array(536)` (8.8
  fixed point, high byte renders) in **panel-frame columns**; an edge that receded saturates
  (`TRACE_FULL` 0xff00) the columns it uncovered — mid-row edges only (`xt = slugPos + fillPos`
  mirrored / `xh + len + fillPos`, home edge for a free slug), deposit capped at 32 px/tick
  (`TRACE_DEPOSIT_MAX_PX`) and **thinned by the edge's speed** (÷(1 + traceThin·v/100 px/s)): a
  fast sweep stretches the film, so a slosh smear comes out faint at its far end and dense toward
  where the edge slowed — toward the liquid. Decay, per column ×tick (linearised, floor-rounded),
  **two-phase** so traceStain visibly matters at second-scale drying: the wet excess above the
  **stain floor** (traceStain·full × hash 0.7–1) settles ONTO the floor at
  `traceFollow · dist/25px + 1/traceDry` per second — dist from the current liquid span, so the far
  tail of a smear collapses first and the band visibly follows a receded edge — and only residue
  at/below the floor dries toward zero ×(1 − u·(1 + 4·|along|)·dt/traceDry), making the stain the
  plateau the fade pauses at; a second hash channel `u` 0.75–1.25 scatters the rates (`traceUneven`, same
  integer hash both sides, salted differently from the render's `traceStreak`). < 2·256 → 0; off →
  buffer zeroed on transition. **Why 16-bit + floor**: the v1 `Uint8` round-to-nearest stalled — at
  50 Hz any traceDry > ~10 s decrements < 0.5 LSB and 255 rounds back to 255, so blood never dried;
  floor is monotone (worst case 1 LSB/tick) and the faintest stain always clears. Buffers: sim
  `newTube()`, fw static `g_trace[2][536]` (uint16) assigned to `TubeState.trace` in `setup`.
- Render (sim step 3d / fw "3d", drawn after the glow + wet film, mirrored index for `remaining`):
  per column: residue → ±4 px triangular blur (tapers the smear's outer end — the dense turnaround
  deposit next to bare glass — into a tide mark instead of a 1-px cliff) → ^0.65 (`TRACE_GAMMA`
  value→alpha lift — a dried stain at ~0.2–0.5 of full
  would otherwise drown in the opacity stack) × `traceStreak(x + idx·6151)` (same integer hash both
  sides — static vertical texture, 0.82–1: subtle, not stripes) × wall weight `0.4 + 0.6·d²`, colour = liquid row
  × 0.85 (dried). Drawn late
  because the glow pass paints the dry side with plain overwrite — drawn earlier it wiped the smear
  off the band next to the edge (`edgeGlow` px gap). The residue is composited UNDER the liquid:
  per pixel × (1 − liquid coverage as step 3 painted it), so the anti-aliased meniscus ramps liquid →
  residue instead of liquid → tube back (no dark seam), and fully covered columns get none (an edge
  that advanced back over residue covers it again). Wet band: over the first `wetFilm` px behind a
  receding edge the residue's alpha and colour ramp up to the liquid's own (weight
  `film × (1 − d/wetFilm)`, gated by `filmFree`/`filmHome`), so the liquid thins out into its trail
  with no visible edge while it recedes; the faint step-3c film is skipped in trace mode. Cost bound: per-column alpha
  precomputed, rows skip a=0; fw uses the integer `pxaT` path; the gamma is a lerped 256-entry LUT
  (fw `LUT_traceGamma` built in `buildLuts`, sim mirrors) — no powf per column.
- Perf: `TubeState.traceLo/traceHi` track the occupied column range (deposits widen it, the decay
  pass re-tightens it every tick; lo ≥ hi = empty). The physics decay iterates only that range and
  the whole render layer is skipped when it's empty — copy/blur/alpha/draw loops run over the range
  ±4 px (blur reach) instead of all 536×H pixels, so no residue ⇒ ~zero cost (was ~3 ms/frame flat).
  On-device (interleaved A/B bench): traces-on-empty = traces-off to ±0.02 ms (was +3.02 ms); heavy
  residue (~585 columns) costs ~14 ms of pure `pxaT` blending — same as before, see KAIZEN. Parity
  with residue: all trace-attributable deltas are exactly 1 RGB565 LSB (the gamma-LUT lerp).
  `render-ref.ts` recovers the bounds by scanning the dumped buffer. NOTE: anything poking
  `trace[x]` directly (test scripts) must also widen `traceLo/traceHi` or the residue is ignored.
- Presets (amount / dry s / follow / stain / thin): blood (1.1 / 1.5 / 0.25 / 0.35 / 0.8), honey
  (0.7 / 2 / 0.08 / 0.45 / 0.3 — syrup barely crawls, coats thickly whatever the speed), ink (0.5 /
  1.2 / 0.5 / 0.4 / 1.5 — thin, snaps back to a stain), malt (0.45 / 0.6 / 0.35 / 0.2 / 1.2).
  `check:presets` rule: non-wetting/plasma must be off; on ⇒ amount 0.2–2, dry 0.1–2 s, follow 0–1
  (viscous ≤ 0.15, watery ≥ 0.2), stain 0.05–0.7, thin 0–3.
  Presets re-dumped, `params_gen.h` regenerated, `presets/1.json` patched (traces off).
- Parity: the `x` dump gained a `TRACE ` line (space-separated, **4 hex chars per column** — keep
  the separator, compare-device counts the tokens); `compare-device.py` passes it to
  `render-ref.ts` (decoded into `TubeState.trace`). Bench: `--stages` measures `traces` off.
  Parity with v1 residue live: 54 px mismatched, 0 > 12/255 (better than the pre-trace ~200 px
  baseline); re-verify after the 16-bit drain-back rework. Drain-back verified in sim (blood,
  seeded 160-px smear: far tail collapsed to its uneven stain floors in ~5 s while the band at the
  edge stayed wet, then slow fade; buffer values sampled at 0/6/18 s).

## Digit shadow baked into the sprite (2026-09-22, sim + firmware)
- The shadow (`digitShadow*`) was a full second glyph pass. It is now composited into the scaled sprite in
  `scaledGlyphs` (`bakeShadow`), once per parameter change; the draw pass runs once. All shadow params stay
  live (they are part of the sprite cache key). Bitmap fonts still use the two-pass path (see KAIZEN).
- Two planes per glyph: behind air (k = 1) and behind liquid with the liquid transparency folded into the
  alpha, because two layers each blended at T reach opacity 1 − (1 − T)² which one mark at T cannot; the
  Mark skips its own transparency for these glyphs (`Mark::bakedT` / markFn `bakedT`) and only the contrast
  floor applies. The plane is chosen per pixel with the compositor's own edge test (`Mark::inLiquid`), not
  per column — the meniscus rows near the walls differ from the middle-row column split.
  `GLYPH_POOL_PX` is now sized for the sliders' worst case (scale 6 × 6, offset 4, two planes): 31280
  texels, ~92 KB PSRAM per tube, boot-time as before. A zero transparency bakes a fully transparent
  behind-liquid plane (guarded: no 0/0).
- Fidelity vs the two-pass renderer (`firmware/tools/check_render_frames.py --tolerance N`, 4000 host
  scenes): 99% of the differing pixels are one 565 step; the rest sit in the wall-band fade rows behind
  air (their per-row factor is not bakeable), come from `markContrast` > 0 (floor on the composite), or
  are glyph-edge texels the box-filter fix below changed on purpose.
- Board (olive-oil params, film 0.17, shadow 0.8/1 px), median of 5 pinned samples:

| scene | before (two passes) | after (baked) | shadow cost before → after |
|---|---|---|---|
| 11:59:50 nearly dry, digits behind air | 35.2 fps / 20.81 ms | 39.7 fps / 17.65 ms | 4.98 → 1.21 ms |
| 10:09:30 default, digits behind liquid | 25.1 fps / 32.08 ms | 32.7 fps / 22.97 ms | 10.97 → −0.02 ms |

- Parity: a baked shadow puts a dark texel right next to a bright one, so two old sim/firmware rounding
  gaps that used to hide inside 1 LSB became visible 25–58/255 pixels and were fixed on both sides: (1) the
  sprite box filter computed its sheet-column bounds as `x / sx` (float vs double land on opposite sides
  of an integer, dropping the glyph's last sheet column on the board) — now exact ratios `x * width / gw`;
  (2) the bake uses the same clamped float transparency on both sides, and the sim picks the colour of the
  heaviest bilinear tap with the firmware's 1/256 weights so near-ties resolve alike. Host render of the
  firmware vs the sim reference: 0 px > 12/255 on four captured states; `compare-device` on the board
  likewise (see e2e log).

## Digit compositor: row runs (2026-09-24, firmware, pixel-exact)
- The sprite-digit draw (`drawSpriteGlyph`) no longer classifies every texel on its own. A glyph row is cut
  once into runs on which everything is constant — on top / behind air / behind liquid (the row's liquid
  interval as `ceil(lo)..ceil(hi)`, the same test `Mark::inLiquid` makes) — and each run goes through a
  small `noinline` loop (`spriteRunInt` / `spriteRunFrac`, MODE 0 plain, 1 baked-T liquid, 2 general). Only
  pixels under a possible surface-band footprint (a conservative superset of `Mark::bandMark`'s coverage
  test, both sides, mirrored) keep the per-pixel compositor. Bitmap fonts still use the generic path.
- Glyph row spans: `scaledGlyphs` bakes per plane the first/one-past-last covered column of every row
  (`GLYPH_SPAN_BYTES` = 5 KB per tube, PSRAM, boot-time, same `ok` check as the pool); runs are clipped to
  them, the fractional path to the union of rows cy / cy−1 one column wider. Glyphs taller than 128 rows
  or wider than 255 columns (only reachable over serial) draw full rows.
- Gate: `firmware/tools/check_render_frames.py --reference <frozen render.cpp> --tolerance 0` now runs
  9136 scenes (random 4000 with all 12 fonts; digit-grid 3456: fonts × top/rear × shadow variants ×
  transparency × contrast × 8 fill modes with rotating fractional shifts, scales, tube heights; sequences
  1680: base → mutation → base over motion frames) under UBSan, and kills the surviving renderer when one
  side crashes. Byte-identical for every step below.
- `-DDIGIT_PROF` (build flag) adds per-tube digit-path counters printed by `f` (`digit-prof h/m …`):
  glyphs, rows, pixels per path (int/frac × plain/liquid), band-slow pixels, runs. Zero cost otherwise.
- Board, spritz params, normal build, pinned 10:09:30 (median of 5):

| step | fps | render | digits stage |
|---|---|---|---|
| baseline | 29.3 | 25.94 ms | 17.86 ms |
| row runs | 38.3 | 18.05 ms | 8.36 ms |
| + row spans | 41.2 | 16.33 ms | 8.15 ms |
| + tightened frac loop (final) | 42.3 | 15.73 ms | 7.58 ms |

  11:59:50 (digits behind air): 44.5 → 61.1 fps. Bare build: 48.2 fps / 13.73 ms. Preset 1: 48.3 fps.
  Clock sweep pinned: 00:05 17.0 ms, 06:30 15.3, 11:55 11.7. Pinned parity 489 px ≤ 1 LSB (was 514),
  0 > 12/255. Live parity runs show a few fizz pixels > 12 — pin the scene (`d0`, `inputGain 0`) first.
- Live tilt (IMU on, board resting): the minutes tube draws ~8.2k digit pixels behind liquid per frame
  through the fractional refraction path and pays ~3.2 ms for it (digitParallax 5.5 → 0: 18.05 → 14.9 ms;
  hours tube 0.4 ms). Carrying the left taps (two loads per pixel, zero rows instead of bounds checks) did
  not move that number, and a per-tube resampled-tile cache would rebuild every frame with the live tilt
  over about as many texels as it saves, so it was not built. The remaining levers there are approximations
  (2-tap horizontal, quantised weights + tile cache) — not taken; see KAIZEN for the surface band (~3.3 ms
  per tube on its own).

## Rear marks through the liquid (2026-09-26, sim + firmware + material layer)
- `markContrast` is a design key in material mode (was derived: opaque 0, else 24 with rear marks). Realism rule:
  rear marks' floor ≤ 120 × liquidTransparency in every class (≤ 14 behind an opaque liquid, which used to force 0);
  clear still needs ≥ 16. The material presets pin the former derived values: presets/physical unchanged.
- Contrast floor on shadow-baked sprite digits: the plane's alpha already carries T, so the floor used to see the
  raw texel and never fired — raising markContrast brightened ticks but not digits. Now floored at full glyph
  coverage (a = max(T, cov), then blended by cov / a): sim markFn, firmware `Mark::wetColourT` + sprite-run MODE 3.
- Gradual warp across the meniscus: a per-column wet share (rows that are liquid there, 1/256, `wetShare`) blends
  the dry → wet source rows and scales the parallax, for ticks and digits (firmware: runs for share 0 / 256, a
  per-pixel `drawRampColumn` under the meniscus). Before, the whole mark flipped at the centre row's edge.
  The firmware table is per Tube (`Tube::wetShare`, PSRAM, allocated in render_init): a first build kept one
  static table, and the two cores (hours on core 0, minutes on core 1) overwrote each other's shares — full tubes
  flickered, end digits vanished; a second put 2 × 2.1 KB into the static Tubes and BLE init hung (black screen):
  internal RAM has ~2.7 KB free once BLE is up. Board after the fix: 36.6 fps (HEAD 37.0, same scene), internal
  heap 2684 B (as HEAD), parity at 11:59:40 (both tubes full) 0 px > 12/255.
- check:meniscus gained sprite sheets (decoded with PIL) and 14 mark scenes (marks-across-*, marks-floor-*):
  165 scenes, max 9/255.
- Board A/B (`e2e.sh --ref HEAD`, cola preset pinned, one run each): HEAD 50.4 fps / 12.79 ms, new 54.6 fps /
  11.32 ms — within run-to-run noise (the free slug moves under the pinned tilt; stage deltas swung ±4 ms). Host
  timing of the same scene, warm caches: +8–10 % render with digits under both menisci (~30 ramp columns each),
  +2–5 % otherwise. Device parity 218 px > 12/255, but host = sim exactly (0 px) on the dumped state: the rest is
  frame/state skew of the moving slug, which the gradual warp makes ~2× more visible to the count (0.25 px skew:
  43 → 97 px).

## Residue physics (2026-10-02, sim + firmware; docs/residue-physics-handoff.md)
- Deposit = the film the receding line leaves: `filmEta(p, U)` (Bretherton, η = 1.34 Ca^⅔/(1 + 3.35 Ca^⅔),
  Ca = θ_dyn³/(9·9.2) · U/25, cap 0.1), stored as η/0.1 in `trace`. Watery: microns, ∝ U^⅔ (barely stains);
  syrup: near the cap whatever the speed. Uncovered columns below `TRACE_MIN` are cleared (the liquid dissolved
  them). `traceThin` retired (Params v26).
- Colour: a dye stain is a Beer–Lambert tint, B^(1−τ)·C^τ (tube back → body row, linear light, `FILM_LG`/`FILM_EX`),
  τ = traceAmount × the coat's annular path fraction (the wet film's law): per column A = η(2−η)·2^16 (η from the
  stored thickness, scattered by the streak), per row K = 256/(1 − u²) capped at 2^18, f = `FILM_PHI[(A·K + 2^15) >> 16]`,
  T = min(256, f·G/256) — the same integers on both sides; ≤ 1 = the body row, so no smear reads denser than the
  column. A watery coat is wall lines; a syrup ~0.1 at the centre plus legs. Near a receding line the coat and the
  wet film count once (the deeper of the two). `traceFilm` = a share of the cap thickness (no gamma, no cap). The
  palette's opaque `traceRows` and the 0.65 trace gamma LUT are gone. Firmware: `ResidueTint` (depthT / depthF) in
  `traceFillRow` / `traceShearRow` / the zone loop; `check_residue.py` checks the tint vs the sim's `filmMix` and the
  depth law vs a reference.
- Drainage: wet part `traceWet` (≤ trace; sim `Uint16Array`, fw PSRAM from `physics_init`). Gravity (pose
  along, ±1 g) runs it down the tube: upwind flux c·w, c = traceDrain·|g|·(w/TRACE_FULL)², capped 48 px/s, 3
  substeps, integer and exactly conservative; into the liquid it rejoins it, at a tube end it pools. `traceDrain`
  (Params v27, replaces `traceFollow`) = ρg(R/10)²/3μ in px/s, the speed of a film at the thin-film cap: derived from
  density, viscosity and bore (water ~1600, olive oil ~17, honey ~0.2); hand-made presets take `legacyTraceDrain`
  (ρg/μ from capLength and contactDyn's Ca). A watery film of microns or a syrup barely moves before it dries; a
  fast oily film sags. Drying: wet evaporates at u/traceDry leaving `traceStain` of itself as stain, which fades at
  the same rate. `TRACE_TILT_DRY` and the distance drain-back are gone. Only a dry column below `TRACE_MIN` is
  dropped (a draining film's thin front stays). `check:imu` covers deposit vs speed, a drop's profile, upright
  drain, a thin film's mass while it drains, conservation/pooling, flat, tilt-independent drying.
- Device `x` dump: new `WET` line (compare-device / render-ref parse it; the render reads `trace` only).
- Perf: `traceFillRow` builds a per-row colour LUT (per Tube, static) when the span's depths fall in a narrow band
  (a uniform `traceFilm`), else tints per pixel; byte-identical to the per-pixel path. Physics loops use inline min /
  truncation (libm `fminf`/`floorf` per column cost ~1 ms a step under the sweep stress). Board A/B after the review fixes: pending (board detached 2026-10-03).

## Measurements
- CPU 240 MHz, PSRAM 8192 KB, free heap 332 KB at boot.
- **fps (full frame 536×240×16bpp):** 32.3 fps render+push, **41.7 fps push-only**, **71.4 fps pushing only
  the two 72-px tube strips**. Target ≥30 met; dirty-strip path gives plenty of headroom.
- IMU: QMI8658 at 500 Hz ODR, ±8 g / ±1024 dps, streamed at 50 Hz. Board flat on desk, screen up:
  a ≈ (-0.19, -0.06, +0.92) g, gyro bias ≈ (-1.4, 0, 0.4) dps. |a| ≈ 0.94 g (slight scale/offset, fine).

## Open problems / to verify with the user (need eyes on the panel)
- [x] Calibration face visible, centred lines OK (user confirmed 2026-08-20). Colour was blue → byte-order fixed.
- [x] Orientation confirmed (USB-C left) and R/G/B swatch order correct (user, 2026-08-20).
- [ ] USB-C side in the cuff: defaulting to LEFT (no cuff yet; flip with `-DUSB_LEFT=0` if that changes).
- [x] IMU axis mapping measured (see `spec/layout.h`): **Y along the tube** (USB end up → ay −0.64 g),
      **X across** (far edge up → ax −0.72 g), Z out of screen. |a| ≈ 0.94 g at rest → normalize, or
      calibrate scale later.
- [~] #5DCAA5 reads as mint/turquoise on the AMOLED — channel order verified correct, so this is the spec colour
      itself. Final shade tuning deferred to Phase 2/3 (serial palette-nudge mode).

## Next step
**Phase 1 complete** (calibration face confirmed visually by user, IMU streamed + axes mapped, fps recorded).
→ Phase 2: browser-based liquid simulation (Vite + TS + Canvas), `spec/layout.ts` mirroring `spec/layout.h`.

## Phase 2 — browser simulator (`sim/`)
- Vite + TS, no framework. `cd sim && npm install && npm run dev` → http://localhost:5173
- Renders into a real RGB565 `Uint16Array` framebuffer (exact 565 quantisation) using only row spans /
  pixels / a per-row colour LUT, so the routine ports 1:1 (`sim/src/render.ts` is the spec; `firmware/src/render.cpp` mirrors it).
- Fixed-step 50 Hz physics (`sim/src/physics.ts`), decoupled from rAF rendering. IMU axes mapped via `spec/layout.ts`.
- Inputs: sliders / drag on the panel, phone DeviceOrientation, **Web Serial or Web Bluetooth to the board's `i` stream** (Chrome; link picker in the Device box).
- Time: real / demo (×N) / set HH:MM. Leather-cuff overlay with slot inset, acrylic-vial lens remap and gloss
  (presentation only, not ported). Layout-grid toggle shows the bridge zone.
- All tunables in `sim/src/params.ts` (`DEFAULT_PARAMS`), live panel, export/import JSON.
  Current defaults: `sim/params.json`.
- **Presets** (`PRESETS` in `sim/src/params.ts`, picker in the panel bar, `?preset=<id>`): each is a whole
  look — liquid optics, glass, scale, labels and the physics of that liquid's density and viscosity — and is
  applied over `DEFAULT_PARAMS` (`presetParams`), so a preset is reproducible whatever the session held.
  All liquids share `MODERN_BASE` (from `examples/nice_meniscus.json`: thin tubes at the panel edges, lens −0.5,
  physical light, rear sprite digits every hour / 5 min, free slug); opaque ones and lab glass use `FRONT_PRINT`.
  Each preset declares a *material* (`mat`: viscosity class, opacity, emissive, wetting, gas) and
  `npm run check:presets` (`sim/tools/check-presets.ts`) enforces the ranges that material implies — spring
  ζ, slosh, meniscus stiffness/lag/film, transparency vs rear-vs-top marks, glow only when emissive, fizz
  only with gas… (rules and the full list: `presets/PRESETS.md`). 2026-08-27 set: `frizzante` (colourless
  sparkling water) · `urine` · `blood` · `milk` · `mercury` (etched scale on top: nothing shows through
  metal) · `honey` (overdamped, clings) · `cola` · `malt` · `champagne` · `cryo` · `ink` · `glow` (glow
  stick, emissive) · `xenon` (plasma, no inertia) · `molten` · `free` (user-tuned slug, exempt from the
  checker); each also as `<id>-big` for the wider rod (`bigLens()`, 72 px tubes, lens −0.05). Legacy `user1` / `mint` / `neon` / `concept` and `sparkling` are gone. Panel shots:
  `images/presets/<id>.png` / `<id>-big.png` (+ `contact-sheet.png`, `contact-sheet-big.png`).
  `npm run dump:presets` writes each as a full params JSON into `presets/<id>.json` — the input format of
  `firmware/tools/gen_params.py`.
- Brightness is layered: `brightness` = panel dimmer (0x51), plus per-layer trims `liquidBright` /
  `tickBright` / `digitBright` in the Colour group. Dimming the digits sits them in the shadow at the bottom
  wall of the tube; the trim also scales that layer's `markContrast` floor, so the shadow survives over the
  liquid. `tubeBack` follows the panel dimmer only.
- Tube backs use the same fast row LUT as the liquid: `tubeBack` / `tubeBack2` can render solid,
  top-to-bottom, centre-band, or edge-band gradients across the short axis. The procedural rear-wall decal
  layer was removed (2026-08-27): per-pixel blending of a dense texture cost ~10 ms/frame on the device and
  even the baked/cached variant hurt frame rate; see KAIZEN.
- Digits include five bitmap fonts and seven generated image fonts: steel, brass steampunk, copper gauge,
  forged iron, ivory enamel, carved slate, and amber resin. Image fonts remain behind the liquid/glass layers
  and support brightness, tint, and black-to-white tone controls in the simulator and firmware.
- **Autosave** (`sim/src/persist.ts`): every edit — params, including lens calibration, and view state (zoom, cuff/gloss, layout grid,
  pause, time mode, tilt) — is written to `localStorage['liquid-watch-session-v1']`, debounced 250 ms, flushed on
  pagehide. One delegated `input` listener on `#app` covers every control. Nothing is lost on reload, so
  **Export JSON is only for checkpointing a finished look into `sim/params.json`**, and it still exports params
  only — view state never pollutes the firmware contract. `reset view` button restores the view defaults.
  Caveat: a stored value always beats a changed `DEFAULT_PARAMS`, so after editing defaults in code open
  **`?fresh=1`** to see them (it ignores the store without clearing it). Input source (device / serial) is not
  persisted — those need a user gesture.
- Scale minor and major widths are independently configurable (`tickMinorWidth*`, `tickMajorWidth*`); majors are placed every N **units**
  (`tickMajorEvery*` counts hours/minutes, migrated from the old "every N-th minor" via `params.v`).
  `ticksOnTop` selects the rear/bottom or front/top surface. Both use the cylinder `tickLens` and follow the whole-tube lens. Tilt-driven
  `tickParallax` projects them through the circular rear-half depth, producing a bow while keeping the outer endpoint attached to the tube silhouette. `tickEmboss` adds glass-cut highlight/shadow edges.
  Rear digits take an approximate tilt-driven view-angle parallax (2026-11-06; replaces `digitParallax`), gated: with the head still, a turn of the wrist is read as the change of in-plane gravity, high-passed over `rearParallaxSettle` (s; artificial settling); the rear wall `rearParallax` px deep shifts by about depth · Δg behind air and by that / `liquidIor` behind liquid (small-angle). A swinging gate (physics REAR_*: tilt rate with a fast attack / 1 s decay; closing from 0.5 to 1.0 g/s, and 1.0 g/s latches it shut until 1 s of quiet below 0.5 g/s, so a sustained swing's reversals cannot reopen it) holds the shift at straight-on while the wrist keeps moving; it acts on slow tilts and while settling, eased (0.15 s) both ways. Quantised to 1/16 px in the physics step (TubeState rearX16 … rearY16w, carried by the `x` dump); the meniscus columns blend dry → wet. Sub-pixel: bilinear coverage and premultiplied colour (divide-free mix565); whole-px fast path at rest. LCD 320w10-8-6+t3, lcd-1105, vs no motion: pinned 40.6 / 41.3, step swing 26.8 / 27.1, smooth swing 29.0 / 29.4, slow-tilt ramp 25.5 / 33.8 fps; the kernels' scratch is per Tube (internal RAM in fast mode). Regression: firmware/tools/check_rear_gate.py.
  `tickPosH/M` independently select the top, bottom, or both edges.
  Marks inside the liquid keep a minimum luma distance from it (`markContrast`). Contract: `throughLiquid` in `sim/src/render.ts`.
- Layer order is rear ticks → rear digits → bubbles/fizz → front ticks → tube lens remap → front digits. Ticks are never dropped for label bounds; later marks overwrite only intersecting pixels. `lens` and `lensCurve` use the same nearest-row remap in the simulator and firmware; `lensSmooth` is a simulator view option. Top ticks follow the curved tube. Top digits stay outside the tube lens; signed `topLens` independently pre-distorts them to compensate physical glass.
- URL params, applied on top of the restored session: `?fresh=1&preset=frizzante&t=10:09&along=0.3&across=0&settle=1&cuff=0&lens=0.6&lenscurve=1&lenssmooth=1&leather=black&grid=1&scale=3&demo=120&p.<key>=<v>`.
- Parts sourcing research: `docs/parts-sourcing.md` (board is 57.5 × 24.5 mm; 8×4 mm acrylic half-round rod recommended).
- **Pinned-liquid model + IMU hardening (2026-08-20, session 3)** — real accelerometer input no longer sends
  the visuals crazy, and the liquid can never appear/disappear with motion: `serial.ts` normalises by a slow
  gravity EMA (`GravityNorm`) instead of per-sample `|a|` (which amplified jerks 3-5×); `ImuFilter` clips tilt
  at ±1.2 g and low-passes accel with two cascaded poles; `stepTube` hard-caps slosh at ±14 px and surface
  angle at ±12° (`FILL_SLOSH_MAX_PX` / `ANGLE_HARD_MAX_DEG`, structural — params only tighten). Tilt now mostly
  changes the *light*: `edgeLightGain` scales frontBright + edge glow via `TubeState.edgeLight`. Params **v3**:
  migration drops stored physics/IMU tunings so the new soft defaults (fillSloshGain 6, angleTiltGain 5,
  angleMax 8, accelLpHz 1.5 …) take effect even with autosave. Regression: `npm run check:imu`
  (`sim/tools/replay-check.ts`) replays rest / wrist-wave / 3 g flicks / free-fall / ±90° / shake; worst edge
  deviation 18.3 px (budget 31.2) at sustained ±90°. Follow-up same day: ALL input sources (manual
  sliders/drag, flick, shake — injected as raw pre-filter values) now run through `ImuFilter`, so the
  IMU-filter sliders are feelable in the browser without the board (drag = accel LP lag, flick/shake = gyro
  HP/deadzone/clamp); per-frame readouts (`#imuraw`, slider outputs, fps, serial status) got fixed boxes +
  fixed-format text so the control menus no longer twitch from reflow (root cause of the recurring Tilt-input twitch: fieldset's default `min-inline-size: min-content` let the variable-length raw-CSV line widen the box past `width: 340px` — now `min-inline-size: 0` + fixed-length raw text). A live **IMU scope** (canvas in the
  Tilt-input fieldset, ~6 s window) plots raw vs filtered accel (grey/mint, ±1 g) and gyro (dim/bright blue,
  ±gyroMax) — the liquid's response is deliberately tiny, so filter tuning is judged on the scope, not the
  tube. Flick button = decaying ~150 ms raw gyro pulse (a single-sample kick died in the deadzone). Drop-end realism: `meniscusTiltGain` (tilt into the end bulges the meniscus, away flattens) and `meniscusAsym` (bottom-cling: mild at rest, gone when end-down — cap fills round, max when end-up — draining tail clings to the bottom wall), both driven by the smoothed `edgeLight` tilt, formula in `edgeX` (`sim/src/render.ts`).
- Open: user sign-off on the look; final palette; leather texture asset (`sim/public/assets/leather-tile.jpg`,
  CSS falls back to procedural noise if missing).

## Phase 3 — firmware liquid face (2026-08-20, session 4)
- `firmware/src/render.cpp` / `physics.cpp` are line-for-line ports of `sim/src/render.ts` / `physics.ts`
  (incl. JS `Math.round` semantics, all 5 bitmap fonts, sprite digits box-filtered **on device** from the
  seven RGBA sheets embedded in flash — `gen/sprites_gen.h`, 712 KB raw — so `digitFont`/scale/tint stay live params).
  Only deliberate deviation: per-pixel blends (`blend565`, `throughLiquid`) are integer fixed-point
  (t in 1/256, luma in 1/1000) → ±1 LSB on gradient pixels, verified 0 pixels off by >12/255.
- `Params` is a runtime struct generated from the sim preset: `python3 firmware/tools/gen_params.py presets/1.json`
  → `src/gen/params_gen.h` (struct + `PARAM_FIELDS` name/type/offset table + `PRESET_1`; first file given
  becomes `PRESET_DEFAULT`). The same run embeds digit sprites in `sprites_gen.h`. Re-run after exporting a
  new preset, changing a digit asset, or adding a key to `params.ts`
  (also add it to `FIELDS` in the generator). The field table is what the later Wi-Fi / GATT / JSON control will use.
- Pipeline per frame: IMU → `GravityNorm` → `ImuFilter` → `stepTube` ×2 (50 Hz fixed step, catch-up ≤5) →
  `renderTube` into a 72-row strip in **internal DMA RAM** → `display_push_strip_async` (panel DMA reads
  the strip directly, no bounce copy) while the other tube renders. The two strips (2 × 77 KB, internal DMA
  RAM) are owned by `display.cpp` (`display_strip(i)`) and also stage the old full-frame pushes, so the
  Phase 1 bounce buffers are gone: **free internal heap after boot ≈ 175 KB**. Wi-Fi may still want one
  strip back (see KAIZEN.md / docs/companion-handoff.md).
- Timing: render 18 ms for both tubes (digits ≈ 6 ms, front-bright ≈ 4, glow ≈ 3, fills ≈ 5), DMA
  overlapped → 40 fps. Stage costs measured with `p…=0` toggles over serial, no rebuild needed.
- **Pixel check vs the sim**: `python3 firmware/tools/compare-device.py` (board connected) → sends `x`
  (dumps TubeState + both strips), renders the same state headless through the real `render.ts`
  (`sim/tools/render-ref.ts`, fizz off), writes `firmware/.compare/{device,ref,diff}.png` + mismatch count.
  Last run: 293 / 77184 px differ, all ≤ 1 LSB (0 above 12/255).
- Not ported: cuff/gloss and lens smoothing. Fizz uses `esp_random()`. Clock is software-only (set with `t`).
- Next: Wi-Fi SoftAP / BLE GATT param control + preset select using `PARAM_FIELDS`; NVS-persist params
  and clock; real RTC/NTP. Plan: `docs/companion-handoff.md`. Long-term backlog (power/incremental
  rendering): `KAIZEN.md`.
