# Small pebble (Waveshare ESP32-S3-AMOLED-1.91) — handoff

The big N1 pebble scaled ×0.75 around the AMOLED board (non-touch SKU 28872). It has two 6 × 3 half-round rods (the big one uses 8 × 4), 13.5 c-c, and an E+H logo 12.5 wide. The board numbers are in `hardware-handoff.md` and `parts-sourcing.md`.

## Build

```
~/.venvs/cad/bin/python cad/desk/pebble_amoled.py                    # smooth shell, rails, lid, pins -> out-amoled/ (+ report.txt, views.png)
cd cad/desk/concept/pebble-amoled && ~/.venvs/cad/bin/python relief_small.py ../../out-amoled/shell-smooth.stl out-relief/small-relief-final.stl
~/.venvs/cad/bin/python cad/desk/pebble_amoled_print.py              # both logo versions -> to-print/pebble-amoled-*.stl (+ out-amoled/print-report.txt)
~/.venvs/cad/bin/python cad/desk/pebble_amoled_plates.py             # plates _27, _28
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
| Keeper C | Rails on the side walls behind the PCB: 0.4 off it above s 48, 1.25 below (so the board can tilt past the rim: it needs 1.01 at the corbel with the board pushed sideways, 0.26 at the upper face). 45° corbel below. Two sprung tongues per side, 12 × 2.5; tips at s 35.7 (t 1.0, 0.52 N, 2.0 % strain when fully pressed) and s 62.7 (t 1.2, 0.90 N), 0.3 preload each |
| USB-C | Slot 11 × 5.5 in the lid side, 2.5 above the rim |
| Lid | 4 magnets D2 × 1 (holes D2.1 × 1.2), axes 3.8 inside the rim (the big one: 2.3); the front pair at −45° (−60° would come within 0.2 of the channel). The lid's underside curls up toward the edge, so only 0.80 covers each lid pocket (shell: 2.75). 2 separate pins (posts 2.5 × 2.9, 2.0 × 1.8 × 1.0 peg with a 1.0 corner key, socket +0.15) stop the board 0.3 under its case, so it can't slide down off the rods when the pebble stands. They are separate because the lid prints inner face down. Turned, a pin won't seat |

## Logo versions

1. **Black + translucent:** `pebble-amoled-N1-black-body.stl` plus `-translucent-logo.stl`. The letters run through the wall and are an exact complement of the body. AMS: filament 1 is black matte, filament 2 is translucent.
2. **Light:** `pebble-amoled-N1-light-shell.stl` plus `pebble-amoled-stencil.stl`.
   - The pocket sits inside, 14.5 × 9.88. Its floor is a plane tilted −2.9° to follow the face; the skin is 1.0..1.6 (the big pebble has 1.3).
   - The stencil is 1.2 thick, printed black on plate _27.
   - Its lower edge stands 0.4 proud of the floor, so it goes in **after** the board, from below. It clears the board, the USB plug and the pins.

## Plates

- **_27** (black + translucent): the body, the lid (flipped), the pins (on their side) and the light version's stencil.
- **_28** (light): the shell, the lid and the pins.
- **Supports:** shells get manual tree supports from the plate, with the enforcer over the slot top end walls scaled ×0.75. The branch settings are the big pebble's (8 mm branches came 7.2 across at the 6.1 slot ends: too big). One trunk (10–11 across) splits at z ~20 into two branches, one per slot end (5.2–6.8 across, as on the big pebble's _18: 5.6–6.8), which reach the slot ends at z 66. Nothing else is supported.
- **_29** (everything black + translucent, `black_translucent_plate.py`): _27's objects plus the big pebble E N1 and the roly-poly r8 keeper 3, each with the E+H letters (14 wide) through the wall in translucent, and the big pebble's lid (`pebble-C-lid.stl`). No fork: the grey one fits.
  - **Big pebble:** the letters go through the 1.3 skin into the glow pocket. Supports and painted seam as on _18.
  - **Roly-poly:** the letters go through the closed wall. Settings and enforcer are taken from _25's 3mf (same mesh, checked).
  - **Supports:** the trees match the shells' own plates, with branches 5.2–6 mm across at z 60–80.
  - **Sliced:** 28 h 06 min, 216 g black + 88 g translucent, ~210 colour changes (flush alone ~6 h, the prime tower 1.3 h).
- **_30** (`PARTS=Bbc`, the reference print): the big pebble E N1 black + translucent and two big lids; settings as _29. Sliced 13 h 40 min, 106 g black + 47 g translucent, 114 colour changes. Supports as on _18.
- **_31** (`PARTS=BbcKlpt`): _30 plus the small pebble set all black, to test its geometry (body and letters both filament 1), lid, pins, stencil. Sliced 18 h 33 min, 142 g black + 47 g translucent, still 114 colour changes.
- **_32** (`PARTS=Wlpt LAYER=…`): the small pebble's light version, a workable one: the shell with the stencil pocket, lid, pins and stencil, all in one light filament (white PLA Basic as _28; any light colour), no colour changes. `_0.08`: 4 h 59 min, 34 g. `_0.12`: 3 h 22 min, 34 g; its support branches come 4.0–4.4 across at z 43–50 (5.6 at 0.08), and the stencil comes 1.16 thick.
- **Timing other combinations** (big + small pebble pair, sliced): 19 h 23 min as is; 18 h 38 min with the purge back to black at 107 mm³ and flushing into infill; with the logo band z 3.6–16.4 at 0.12 / 0.16 / 0.2 mm on top of that: 16 h 52 min / 15 h 27 min / 14 h 40 min (a layer range on every object: the prime tower needs equal layers). A colour change is ~80 s of cut and reload whatever the purge. Adaptive layers gain nothing: the relief has near-flat facets at nearly every height.
- **Times (sliced):** _27 9 h 15 min, 106 colour changes (mostly flush); _28 4 h 58 min.
- **Seam** (`seam_small.py`, as `seam_shell.py` on the big N1): painted, aligned, scarf. Edge routes up the back along the relief's ridges where the skin is a loop of its own (rim band z 0–2.7, z 7.8–24.3 below the slots, the dome z 65.6–80.4), a strip up the cavity's back wall at x 8 where skin and cavity are one loop (the USB slot, the slot zone). Routes: `to-print/pebble-amoled-N1-{black-body,light-shell}-seam-route.csv`, picture `images/pebble-amoled/seam-small-routes.png`. The routes reach across the back ±9 (the big one's ±12 × 0.75).
  - **Checked on sliced G-code** (`seam_small.py check [0.12]`): every layer has a seam on a strip; on the skin elsewhere, 9 starts in 5 layers of the slot zone. The pillar between the slots puts its seam up its inner corner (2.2 under the outline), as on the big one.
  - **Black + translucent body:** at z 7.8–11.2 the letter holes join skin and cavity in one loop, so the seam sits on the cavity strip there. Each letter, and each piece of the body inside a letter, is an island with its own seam on the face: ~115 starts at z 0–11.5. Unavoidable with through-wall letters (the big N1 has the same).
  - **Cost:** +20–25 min a plate (the scarf).

## Open

- **Keeper C is untested.** If the tongues hold, port them to the big pebble and the roly-poly.
- **Not built:** a firmware preset for 6 mm tubes, 7.5 gap.
- **Sideways play:** the board has ±0.3 in the channel, so up to 0.15 of a rod's edge can fall outside the active area (Astra). Not addressed.
- **Review:** Astra (codex, 2026-12-02). Fixed from it: the tilt clearance at the corbel, the magnet cover, keyed pins, _28's colour. Not taken: the smooth rim band (the big N1 has it too).
