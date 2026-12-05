# Small pebble (Waveshare ESP32-S3-AMOLED-1.91) — handoff

The big N1 pebble scaled ×0.75 around the AMOLED board (non-touch SKU 28872). It has two 6 × 3 half-round rods (the big one uses 8 × 4), 13.5 c-c, and an E+H logo 12.5 wide. The board numbers are in `hardware-handoff.md` and `parts-sourcing.md`.

## Build

```
~/.venvs/cad/bin/python cad/desk/pebble_amoled.py                    # smooth shell, rails, guards + steps, lid -> out-amoled/ (+ report.txt, views.png)
cd cad/desk/concept/pebble-amoled && ~/.venvs/cad/bin/python relief_small.py ../../out-amoled/shell-smooth.stl out-relief/small-relief-final.stl
~/.venvs/cad/bin/python cad/desk/pebble_amoled_print.py              # both logo versions -> to-print/pebble-amoled-*.stl (+ out-amoled/print-report.txt)
~/.venvs/cad/bin/python cad/desk/pebble_amoled_plates.py             # plates _34, _35
```

- **The stone:** it is fixed by `relief-small-features-fs0.87-ds1-s11-521534f1.json` (Fable's variant c: flakes ×0.87, depths ×1, no pits).
- **Where the relief goes:** everywhere except the logo patch, the openings band with its nose, and the rim band, as on the big N1. Where the wall is thin, the base is lifted instead of carved.

## Geometry

| | |
|---|---|
| Shell | 49.5 W × 45.0 D × 80.2 H, lid 2.25; flat inner face (floor) at t 2.544, film 0.1 |
| Slots | 6.1 × 43.42 at x ±6.75, s 25.24..68.66; rods loose in them, flat side flush with the floor |
| Board channel | \|x\| ≤ 12.55 from the floor. Top end: 60° ramp, 3 deep. Below s 7 the floor follows the skin, ≥ 0.9 wall (+0.3 below s 1.5), so the board's lower end clears the rim |
| Walls (named exceptions to the big seat's 1.9 × 0.75) | 1.25 along the channel's long front edges, 1.2 after the relief; ≥ 0.93 at the rim corners |
| Keeper C | Rails on the side walls behind the PCB: 0.5 off it above s 49, 1.35 below (so the board can tilt past the rim: worst at s 1.5 with the case against a guard, it needs 1.14 at the corbel, 0.27 at the upper face; over the steps 0.89 / 0.37). 45° corbel below. Two sprung tongues per side, 12 × 2.5; tips at s 35.7 (t 1.0, 0.87 N; root strain 0.64 % seated, 2.38 % fully pressed) and s 62.7 (t 1.2, 1.50 N; 0.77 % seated, 1.54 % fully pressed), 0.5 preload each (first print: 0.3 held, "can be a little tighter") |
| Guard rails | As the big seat's: inner face \|x\| 12.40 (case + 0.15), 3.0 over the floor, 0.6 lead-in, filling the front corners to the side wall (+0.4 into it), s 8.0..71.46; lower end under-sloped 29.5° to the face, its inner face flared out 0.8 over the lowest 4 (the board's top enters there). `out-amoled/guards.stl`, inside the cavity: the relief is untouched |
| Corner steps | The board's bottom support (replaces the lid pins, which needed glue): \|x\| 7.6..12.4 (outside the logo), 1.0 over the floor, flat top 0.05 under the case (s 13.66), 2.0 ramp below. The board's lower end rides 1.0 back over them (the tilt it already needs at the rim) and clicks forward; the tongues hold it. In the light shell they are cut back to \|x\| 10.3..12.4: the stencil pocket's 45° flare undercut their inner ends (0.05 left at \|x\| 8, Astra), now ≥ 0.8 of material under them |
| USB-C | Notch for the extension's socket end (11 × 5.5) in the back wall, open at the rim: 11.2 × 5.45 (0.1 a side; the lid's flat inner face presses the socket 0.05 up into the notch's round-ended top). Lay the cable in, close the lid. Until 2026-12-04 a closed slot 11 × 5.5 at 2.5 above the rim (no clearance: it printed too small) |
| Lid | 4 magnets D3 × 1 (holes D3.1 × 1.2, as the big pebble's mag3 on translucent-logos; D2 × 1 until 2026-12-04), axes 4.3 inside the rim (were 3.8; the big one: 2.3 + 0.5), bosses R 2.35; the front pair at −45° (−60° would come within 0.2 of the channel). The lid's underside curls up toward the edge, so only 0.80 covers each lid pocket (shell: 2.75). No pins any more (2026-12-04): the corner steps carry the board |

## Logo versions

1. **Black + translucent:** `pebble-amoled-N1-black-body.stl` plus `-translucent-logo.stl`. The letters run through the wall and are an exact complement of the body. AMS: filament 1 is black matte, filament 2 is translucent.
2. **Light:** `pebble-amoled-N1-light-shell.stl` plus `pebble-amoled-stencil.stl`.
   - The pocket sits inside, 14.5 × 9.88. Its floor is a plane tilted −2.9° to follow the face; the skin is 1.0..1.6 (the big pebble has 1.3).
   - The stencil is 1.2 thick, printed black on plate _34.
   - Its lower edge stands 0.4 proud of the floor, so it goes in **after** the board, from below. It clears the board, the USB plug and the corner steps.

## Plates

- **Numbers:** this branch's plates were _27–_31 until 2026-12-04; master's translucent-logos took _27–_31 too, so they are now _34–_38 (_32, _33 unchanged).
- **_34** (black + translucent): the body, the lid (flipped) and the light version's stencil.
- **_35** (light): the shell and the lid.
- **Supports:** shells get manual tree supports from the plate, with the enforcer over the slot top end walls scaled ×0.75. The branch settings are the big pebble's (8 mm branches came 7.2 across at the 6.1 slot ends: too big). One trunk (10–11 across) splits at z ~20 into two branches, one per slot end (5.2–6.8 across, as on the big pebble's _18: 5.6–6.8), which reach the slot ends at z 66. Nothing else is supported.
- **Timings below** were sliced before 2026-12-04 (with the pins, 2 × 1 magnets); print the rebuilt 3mfs, not old G-code.
- **_36** (everything black + translucent, `black_translucent_plate.py`): _34's objects plus the big pebble E N1 with 3 × 1 magnets (`pebble-E-shell-relief-N1-mag3.stl`, master's `pebble_mag3.py`) and the roly-poly r8 keeper 3, each with the E+H letters (14 wide) through the wall in translucent, and the big pebble's lid (`pebble-E-lid-mag3.stl`, 3 × 1). No fork: the grey one fits.
  - **Big pebble:** the letters go through the 1.3 skin into the glow pocket. Supports and painted seam as on _18.
  - **Roly-poly:** the letters go through the closed wall. Settings and enforcer are taken from _25's 3mf (same mesh, checked).
  - **Supports:** the trees match the shells' own plates, with branches 5.2–6 mm across at z 60–80.
  - **Sliced:** 28 h 06 min, 216 g black + 88 g translucent, ~210 colour changes (flush alone ~6 h, the prime tower 1.3 h).
- **_37** (`PARTS=Bbc PLATE_OUT=_37_…`, the reference print): the big pebble E N1 (3 × 1) black + translucent and two big lids (3 × 1); settings as _36. Sliced 13 h 41 min (3 × 1, 2026-12-04; supports as the 2 × 1 version's); earlier 106 g black + 47 g translucent, 114 colour changes. Supports as on _18.
- **_38** (`PARTS=BbcKlt PLATE_OUT=_38_…`, was `BbcKlpt` before the pins went): _37 plus the small pebble set all black, to test its geometry (body and letters both filament 1), lid, stencil. Sliced (with the pins) 18 h 33 min, 142 g black + 47 g translucent, still 114 colour changes.
- **_32** (`PARTS=Wlt LAYER=…`): the small pebble's light version, a workable one: the shell with the stencil pocket, lid and stencil, all in one light filament (white PLA Basic as _35; any light colour), no colour changes. `_0.08`: 5 h 08 min, 34 g (2026-12-04: steps, guards, 3 × 1 magnets; supports unchanged). `_0.12`: 3 h 22 min, 34 g; its support branches come 4.0–4.4 across at z 43–50 (5.6 at 0.08), and the stencil comes 1.16 thick.
- **Timing other combinations** (big + small pebble pair, sliced): 19 h 23 min as is; 18 h 38 min with the purge back to black at 107 mm³ and flushing into infill; with the logo band z 3.6–16.4 at 0.12 / 0.16 / 0.2 mm on top of that: 16 h 52 min / 15 h 27 min / 14 h 40 min (a layer range on every object: the prime tower needs equal layers). A colour change is ~80 s of cut and reload whatever the purge. Adaptive layers gain nothing: the relief has near-flat facets at nearly every height.
- **Times (sliced):** _34 9 h 15 min, 106 colour changes (mostly flush); _35 4 h 58 min.
- **First print (light, 2026-12-03):** tongues hold (a little loose); the lid pins needed glue and their sockets were too tight, so they're replaced by the corner steps; the 0.12 layers are only good enough for tests. The seam showed as two vertical lines up the back, exactly on the painted ridge routes at z 8–24 and z 66–80 (where the skin is its own loop). The ridges at ×0.75 are too soft to hide it in white. Nothing showed where the seam sits on the cavity strip.
- **_39** (`ivory_plate.py`, ivory PLA Matte, 0.08): small pebble + lid + stencil, big pebble E N1 3 × 1 + lid + stencils + fork, roly-poly keeper 3 cup (as _26). Printed 2026-12-04: stopped at z ~10 (Bambu's spaghetti detection); the small pebble's 10-wide support trunk fell over (the big pebble, on 15.6, printed clean; lids, fork, stencils done). Since then every small-pebble plate gives its tree `tree_support_branch_diameter_angle` 15 (default 5) and 2 walls: trunk 19.6 across at the base, ≥ 15.6 up to z 40, the same contact at the slot ends (6.6 × 2.1 at most), +8 min.
- **_40** (`PARTS=S`): the small pebble alone, centred, 5 h 02 min. **_41** (`PARTS=BCs`): big pebble E N1 3 × 1 + cup + a small stencil, close together, 10 h 04 min.
- **_33** (`seam_small.py coupon`): the light shell's band z 12–17, three times at 0.08, A painted ridge route + scarf (as printed), B random, C painted ridge route without scarf. 1 h 06 min, 6.9 g. Printed 2026-12-04: no seam visible on any of the three; B (random) looks more layered. So at 0.08 the painted ridge route + scarf (A, as on the shells) stays; the first print's lines were likely the 0.12 layers. To confirm on the full shell (_32 at 0.08).
- **Seam** (`seam_small.py`, as `seam_shell.py` on the big N1): painted, aligned, scarf. Edge routes up the back along the relief's ridges where the skin is a loop of its own (light shell z 5.4–24.3 between the USB notch and the slots, black body z 11.2–24.3; the dome z 65.6–80.4), a strip up the cavity's back wall at x 8 where skin and cavity are one loop (the USB notch from the rim, the slot zone). Routes: `to-print/pebble-amoled-N1-{black-body,light-shell}-seam-route.csv`, picture `images/pebble-amoled/seam-small-routes.png`. The routes reach across the back ±9 (the big one's ±12 × 0.75).
  - **Checked on sliced G-code** (`seam_small.py check [0.12]`): every layer has a seam on a strip; on the skin elsewhere, 9 starts in 5 layers of the slot zone. The pillar between the slots puts its seam up its inner corner (2.2 under the outline), as on the big one.
  - **Black + translucent body:** at z 7.8–11.2 the letter holes join skin and cavity in one loop, so the seam sits on the cavity strip there. Each letter, and each piece of the body inside a letter, is an island with its own seam on the face: ~115 starts at z 0–11.5. Unavoidable with through-wall letters (the big N1 has the same).
  - **Cost:** +20–25 min a plate (the scarf).

## Open

- **Keeper C:** the tongues held at 0.3 preload on the first print. 0.5 preload, the corner-step latch and the guard rails await a fit check. If they hold, port them to the big pebble and the roly-poly.
- **Not built:** a firmware preset for 6 mm tubes, 7.5 gap.
- **Sideways play:** ±0.15 between the guard rails (was ±0.3 in the channel).
- **Review:** Astra (codex, 2026-12-02). Fixed from it: the tilt clearance at the corbel, the magnet cover, keyed pins (gone since), _35's colour. Not taken: the smooth rim band (the big N1 has it too). Astra (codex, 2026-12-04) on the steps / guards / magnets: fixed the rim tilt check (worst rim section, case against a guard; lower gap 1.25 -> 1.35), the light shell's undercut step lips, stale timings and status.
