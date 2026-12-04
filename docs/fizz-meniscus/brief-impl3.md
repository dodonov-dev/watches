# Brief impl 3: surface foam darkening, overlapping bubbles, tone as depth (branch surface-corrections)

Repo /home/aadod/_PROJECTS/watches, branch `surface-corrections` (HEAD bdfc37c), work in the main checkout (no
worktree). Sim `sim/src/render.ts` (+ `lidLaw.ts`, `fizzLight.ts`) is the reference; `firmware/src/render.cpp`
(+ `lid_law.h`) mirrors it in float32. Read CLAUDE.md (KAIZEN.md for side findings, laconic; static memory only:
every buffer static or allocated once at boot (render_init), sized for the worst case, fail visibly). Xtensa: no
per-pixel division / sqrt / pow in hot loops (fmn/fmx, reciprocals, existing LUTs). Two render cores (hours core 0,
minutes core 1): per-frame scratch per Tube, never file-static.

Model: `docs/fizz-meniscus/astra-model4-dark-overlap-tone.md` (A, B, C). Reviews that found the bugs: Astra (4
medium) and Fable, summarised in step 1 below. User decisions: the floating domes stand out above the surface on
purpose (an artistic exaggeration: do NOT shrink them or boost the submerged half); the dark outline at fizzDomeDark 1
/ fizzDomeWidth 1 should read as a closed dark outline (Fable's prototype: `scratchpad/fable/px.mjs`, picture
`/tmp/claude-1000/s/150574362670/scratchpad/fable/cmp_proposed.png`); darker-of for overlaps everywhere; negative tone =
optical depth.

## Steps (commit after each, message ends with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`)

1. Dome outline fixes (sim render.ts ~3397-3455, firmware ~6977 / 7074 / 7164 / 7408):
   - outline weight qO = min(1, 2 q) (was q), still 0 at b -> 0;
   - the band on the silhouette of cap ∪ waterline disc measured along the tube, so fizzDomeWidth's px fit even when
     the cap strip is thinner: aO = 0.85 qO covD(o) (1 - covD(o + width)) wallT0 (Fable; widen the drawn bounds if the
     band reaches outward; firmware: covD(o + width) is the same row's neighbour, keep a short history);
   - darkness separate from coverage: colour toward the target, opacity from geometry;
   - waterline ring dark over a light back as the lid rim does (backKs): aRd = aR backK joins the dark weight,
     aR (1 - backK) stays light;
   - dark drawn after light: wO = aO, wL = aL (1 - aO);
   - firmware mask path: core/rim classification from the unsnapped centre (Astra finding 4: up to 132/255 off at
     (561, 263) with the live look + the 46-bubble fixture).
2. Model A (dark targets): dome cap outline toward D_air (room dark, neutral; E = 0.03 I_room), submerged cavity and
   body bubbles' dark toward D_wet (liquid-tinted, by transparency, back luma). Precomputed per row / look, no
   per-pixel pow.
3. Model B (overlaps, side view too): three phases core dark -> light -> final dark contours, per phase min (dark) /
   max (light) per RGB channel over the bubbles' covered candidates, a static per-Tube row snapshot (2 x PANEL_W bytes
   a tube; place it where measured cheapest). All bubble kinds: analytic discs, mask path, domes, cavity, both depth
   passes. Duplicate bubble = idempotent; no seams on AA crossings.
4. Model C (tone < 0 as optical depth): tone >= 0 code path byte-identical to now; M = 1 + 0.65 n + 3.35 n^2; lid qD',
   side band / nose colours C' = C0 T^(M-1), fill' for the concave band, rear marks under the lid T_m', veilA from
   fill'; BandInfo / LidLawState publish the effective density (marks, foam veil, lid all agree).

## Checks (host only: do NOT flash or open the serial port; the user does board checks with me)
- `cd sim && npx tsc --noEmit`.
- `python3 firmware/tools/check_board_render.py` (all presets; glycerol-dark 182 px fails on master too) and with the
  user's look: `--angle 0 --back-tilt 0.2 /tmp/claude-1000/s/150574362670/scratchpad/live.json` (and a yellow variant
  from it: liquid #cec950, tubeBack #c2c2c2, transparency 0.71, surfaceTone -0.15, surfaceFill 0.75); `--tiles` too.
- `python3 firmware/tools/check_fizz_steps.py --sim --board lcd316 --res 320f` (sim vs firmware fizz state) and
  `--reference <copy of render.cpp before your step>` to see what each step changes.
- `python3 firmware/tools/check_lid_law.py` after step 4.
- Step 4: prove tone 0 / positive byte-identical (check_render_frames.py --reference with the pre-step render.cpp,
  `--list-diffs`: only negative-tone scenes differ).
- Perf (host proxy only): note what each step adds per bubble; flag anything that looks > ~0.3 ms a frame on the board.
- Pictures: before/after sim shots of the live look's surface foam (fizz on, zoom x8 nearest) per step, in
  /tmp/claude-1000/s/150574362670/scratchpad/impl3/ (run-sim skill: .claude/skills/run-sim/SKILL.md; helpers
  scratchpad/q.py, scratchpad/full.mjs; the Vite server on :5190 is up).

## Report
Per step: commit sha, what changed (sim / firmware lines), check results (numbers), picture paths, open questions.
Anything you could not make match the model: say so, don't paper over it.
