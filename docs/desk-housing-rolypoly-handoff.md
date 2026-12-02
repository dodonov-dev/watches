# Desk housing, track B: the roly-poly (handoff, 2026-11-15)

A soft, drop-shaped body (the "soft cairn") that rocks from side to side when pushed and settles with the tubes
plumb. No stand and no mechanism: a rounded, weighted underside. The liquid on the display reacts to the rocking.
Order of work: the decisions are settled and the clay views accepted; **the CAD for a cheap FDM print is built
(round 2, see "CAD state"); then the user's print test, then the final white body by SLA.**

## Lower ribs, fins out, pads back to 2.2 (2026-12-01); plate `_25`
- **Pads:** 3.0 as printed pressed too hard and cracked a board's display (user): back to the grey print's 2.2
  (`PAD_OVER` 0.2). The grey fork with the black body's (wider) upper ribs holds the top well (user).
- **Lower end loose** (user): the cell did not back the fork's lower block. Now two lower ribs, 3.5 thick (as the
  upper ones), right behind the lower block and its feet (|u| 12 to the wall, from the seam ring up to the block's top,
  196 mm2 bearing each), standing on the bed, no overhang. The two fins behind the cell are gone (user cut them off the
  printed body: the cell then left at least the fork's thickness free). The cell sits 0.2 behind the ribs, 3.7 further
  back than before, nothing behind it but the back wall; its ends are full half-rounds (photo): 0.35 to the wall (r 4
  would leave 0.07, a square box does not fit). Behind the USB opening the cell's back is now 10.2 from the wall's
  inner face: a socket end up to 12.8 long sits flush (was 14.5).
- **USB-C moved into the cup** (user, 2026-12-01: behind the cell a 24 mm socket end did not fit). The body has no
  opening any more (old slot not cut, old notch filled). The socket end (11 x 5.5, 24 rigid; plug 90 deg, measured: 8.6
  below the PCB, 16.1 long) lies in the cup with its top on the seam, in a notch 11 wide, 5.5 deep cut down from the
  cup's rim; the body's rim closes it and holds the socket. Off centre to the plug side (user: the piece is asymmetric
  anyway): outer face at x 5.6, inner end at x 7.2, turned 3.8 deg about z, 0.59 to the plug head (its 12 width ASSUMED)
  and 0.53 to the seam pin's boss. Cast plug: + a 0.3 channel under the socket (cast 0.2 cm3, 1 g less), one piece with
  the head's dimple, widened for the measured head (0.50 to the cast); the two first met in a 0.2 sliver only (user saw
  "two plugs" on `_26`): a web over the joint, from the slab's top to z 19.5, ties them to the handle (44 mm2 through
  the joint; above the cast, so no ballast lost). It also stops the notch while the last batch is
  poured, and it lifts straight out (checked). The ~70 mm ribbon is not modelled. Held along its axis only by the
  notch's fit and the body's rim, as on the pebble.
- **Astra review (codex, 2026-12-01), fixed:** the cast plug's channel bound under the cup's inner ledge on the way out
  (now cut to the cup's downward shadow); the measured head sat 0.40 from round 8's dimple (now 0.50); the report named
  only one of the two trim spots in the cell's seat (now both: x 17.2 and 25.7 must be stuck elsewhere). **To do by
  hand:** the trim layer's middle segment (x 2.2..14.2 on the cast) lies where the socket end is: place it right of the
  socket (x >= 13) when trimming. **Battery's way in:** it passes at every height, but near the seam only ~1.25 toward the
  plug side of its seat (a 0.25 window); then back. **Not taken:** the lower ribs block round 8's back-shifted board
  insertion (the board slides in along the front wall, user 2026-11-27).
- **Plates:** `to-print/_25_plate_roly_poly_r8_keeper3_body.3mf` = `_22`'s roly-poly body alone (its supports, enforcer
  and settings), the new mesh, plate centre; no fork (the grey one fits; add `keeper/fork-print-plate.stl` for a new one).
  Sliced 6 h 25, 66 g; two trunks, contact z 79.2..79.6 only, thinnest 6.4. `to-print/_26_plate_roly_poly_r8_keeper3_cup.3mf`
  (`ONLY=cup mkplate8.py`, keeper's cup + cast plug), supports changed from auto tree (thin twigs from the plate in
  through the rim, as on the never-printed `_21`) to tree(manual) + an enforcer on the one patch that needs it (inner front
  near the bottom, under the cast), branch diameter 6, 2 walls. Cast plug handle up, supports on (its channel's underside
  is 1.1 above the bed). Sliced 2 h 12, 18.7 g; cup: one trunk, contact z 44.5..46, thinnest 6.0; plug: z 0.2..1.8. `_21` is superseded.

## Grey print of plate `_20` (2026-11-28): spaghetti at z ~80; fit findings; plate `_22`
Photos and the printed gcode: `cad/desk/to-print/_20_plate_res/`. Both shells stopped at z ~80 of 106; both forks finished.
- **What failed:** the roly-poly body's tree supports (auto, from the plate only; kept since round 7, where they
  improved the slots' top ends). The slicer grew ONE free-standing trunk from the plate, 18 mm at the foot, on to a
  3 x 4.5 mm patch inside the crown (z 103.4); the supports for the two slot top ends (z 79.3..79.8) left it as twigs
  3..5 mm across from z 50. The twigs gave way at z 72..80; their loops were dragged across the body. The slicer said
  "Success", no warnings; I had not looked at the supports. The pebble's tree (two 6..8 mm branches) still stood.
- **Now:** the body's supports are manual, as the pebble's: an enforcer over the middle 6 mm of each slot top end
  (`keeper/slot-top-enforcer.stl`), tree(manual) from the plate, branch angle 5 deg (the face leans 8: at the default
  45 one tree stood OUTSIDE and came in through the slots), 2 walls, branch diameter 5, xy distance 0.7. Sliced: two
  trunks inside the body, 16 mm at the foot, no island under 6.4 across, contact at z 79.2..79.6 only. Nothing for the
  crown's inside or the USB opening's 9.3 mm roof (both hidden). On this plate the pebble's tree also has 2 walls and
  branch diameter 5 (thinnest 6.4 across above z 20, was 5.6); its own plate `_18` is unchanged (see KAIZEN).
  `to-print/gcode_supports.py` reads a sliced plate and lists every object's support (height, contact layers, thinnest
  island per 10 mm): run it on every plate before it goes out, and look where the trunks stand.
- **Fork loose** (user): pads were 2.2 as printed, 0.2 over the plate's seat without the foam strips. Now 3.0 as printed
  (2.0 to the plate as assembled + 1.0 proud, sand to fit). The fork's lower end has no ribs; the cell and the fins stop
  it: fins now 0.3 behind the cell (were 0.6, for tape).
- **USB-C:** both extensions go in, with effort (their rigid ends are about equally long). The opening is the pebble's
  (`4e6806c`): 11 x 5.5, round-ended, tight on purpose (sand to fit), for the socket end (11 x 5.5) to sit in the wall;
  still 2.5 above the seam.
- **Logo pocket closed** (user: the body will be black, and the pocket showed from outside): `roly_logo_fill.py` (~2 min)
  takes round 8's own pocket cutter from `rolypoly.py`, grows it 4 % and writes `keeper/logo-fill.stl`; `roly_keeper.py`
  unions it in. The wall there is 2.2 (was the 1.0 skin), a 0.2 dip is left on the inside, the outer surface is
  untouched. No stencil, no LEDs behind it. `rolypoly.py` itself still cuts the pocket.
- **Plate:** `to-print/_22_plate_pebble_E_N1_roly_poly_r8_keeper2.3mf` (as `_20`: the pebble's rebuilt `_18` with the
  11 x 5.5 slot + body + fork + the pebble's E+H stencils (`logo-stencils-pebble-C.stl`, three web widths, at 150, 55;
  user: to see them in black); sliced: 15.25 h, 145.1 g with the file's PLA Basic, supports as above). The cup plate `_21`
  is unchanged. The body-only plate `_19` is deleted: it carried the auto supports that failed, the 2.2 pads and the pocket.
- **Open:** the cast under the port. The extension's straight plug head (~13.5 long) reaches about 9.5 below the seam plus
  the ribbon's bend; the cast's top is 5.4 below the seam there (round 8's dimple is for the old right-angle head). Not
  checked with a cup on; needs the head's length and a deeper pocket in `rolypoly.py`'s cast plug.

## Board keeper on round 8 (2026-11-27): built, plate `_19` ready
The pebble's round E keeper carried over (`cad/desk/roly_keeper.py`, a mesh post-step on round 8's `out-rolypoly/body.stl`,
~1 min, no shell rebuild; outputs, numbers and picture in `out-rolypoly/keeper/`: `report.txt`, `keeper-views.png`).
The branch is rebased on `desk-housing`'s round E (`4c235ab`).
- **Why:** the rods are not glued to the glass and the board slides in along the front wall (user, 2026-11-27), so the
  shell has to locate and hold the board; round 8 had only gasket tape and a foam pad.
- **Fork:** the pebble's frame fork (top bar across both upper screws, the button side's prong, a lower block across
  both lower screws, 4 pads printed +0.7: sand to fit, no foam strips). 56.7 x 82 x 4.7, printed flat, pads up.
- **In the body:** two upper ribs behind the bar (button side to |u| 11, plug side a 45 deg wedge), glass stops on the
  front wall (rails 0.15 from the glass, a top wedge, bottom corners from the seam ring), two fins from the back wall
  behind the cell. +5.2 g, steepest added face 44.4 deg, no supports for them. Outside unchanged but for the USB slot.
- **Cell:** measured 66.8 x 36 x 9.75 (user; the model had 68 x 35 x 10). It now sits on its long edge right behind
  the fork, 4.0 behind the plate instead of 1.0 (0.56 spare a side as a square box). It fills the width there, so the
  pebble's lower side ribs have no room: the fork's lower block is backed by the cell, the cell by the fins (0.6 gap:
  foam or tape as needed). The earlier "the cell cannot move back" came from the model's insertion sweep, not from
  the seated room.
- **Order:** board (up along the front wall, over the bottom corners, forward into the stops), fork, I2C plug through
  the fork's open side, USB head (the fork's lower block rests 0.3 above it), cell, cup. UART and J5 stay empty: their
  plugs would stand in the cell's face.
- **USB-C slot (user, 2026-11-27: the short bendable extension's socket end sits in it, as on the pebble; all in the
  body, which will be black):** 11 x 5, round-ended, level through the body's back wall at x -5.5..5.5, world z
  24.5..29.5 (2.5 above the seam), closed all round. The old round notch at x -5 (split by the seam) is filled in the
  body and in the cup (`keeper/cup-rock.stl`: round 8's cup + 66 mm3, by a hull of the wall beside the notch: a
  ~0.1 chord across its 5.6 on the outside). Fins moved to x -9.9 and 7.75 (0.75 beside the socket's way; the right
  one steps down under the x 13 trim spot). **Open, needs the cable's measurements:** the cell's back is 14.0 behind
  the wall there, so a socket end over 16.5 long stands proud outside or meets the cell; the plug end has 9.4 under
  the port to the cast (the cast plug's dimple is still the old right-angle head's); the checks' USB head and cable
  are still round 8's.
- **Trim segments:** the one at x 27.5 (placed by `rolypoly.py` for the old cell) now touches the cell's back: stick it
  higher or further along the wall. The fins stand clear of all three spots (0.98), of the USB head (2.1) and cable.
- **Reviewed** by a Claude agent (the Astra agent is not available outside the proxy session): the port's offsets,
  sides, transforms and checks found right; fixed after it: a fin stood in the x 13 trim spot, the other 0.15 from a
  pin boss; fins are now checked against the head, cable, spots and seam holes; each stop is tested for its hold in
  the wall on its own. The USB slot, the notch fills and the fins' move came after the review.
- **Cup plate:** `to-print/_21_plate_roly_poly_r8_keeper_cup.3mf` (`ONLY=cup`, the cup with the closed notch + the cast plug; not sliced here).
- **Plate:** `to-print/_19_plate_roly_poly_r8_keeper_body_fork.3mf` (`ONLY=body LID=.../keeper/fork-print-plate.stl
  mkplate8.py`: the body with round 7's settings, the fork flat beside it). Not sliced here. The cup is unchanged.
- **One plate with the pebble (user, 2026-11-27, for one overnight print):**
  `to-print/_20_plate_pebble_E_N1_roly_poly_r8_keeper.3mf` = the pebble's plate `_18` as it is (shell with seam paint and
  slot supports, fork; same places) + this body and fork (`to-print/mkplate_merge.py`; the two projects' settings are
  identical, the parts keep their per-object settings). Sliced once (Bambu Studio CLI): 15 h 11 min, 140 g, no
  warnings; the pebble's seam check was not re-run on it.
- **Not updated:** `rolypoly.py` itself (its battery is still 68 x 35 x 10 at 1.0 behind the plate, its plugs side
  plugs, its 0.5 gasket; so `report.txt`'s masses, `build-sheet.txt` and the dummies there are round 8's). The cell's
  47 g sit 3 mm further back; ballast by feel as before.
- Options sketched before (`cad/desk/concept/rolypoly_keeper*.py`, `images/rolypoly-keeper/`): of their day; the
  section sheet still shows round D's one-prong fork.

## Start here: round 8 built, plate ready; wavy seam next (2026-11-25), worktree `../watches-rolypoly`, branch `rolypoly-print`
Round 8 = face, tubes, board and battery tilted back 8 deg (`TILT`, pivot at the board's bottom back edge); the front is
the body's own superellipse sections with a flat only as wide as the slots need (x -22.3..+12.3), fading into the head
over 25 mm (polish pass: no band, no shoulder kink); pebble-A slot lips (0.6 land, quarter-ellipse 2.75 x 2.40, 7.00
strip); body above the seam leans back to z 100; body and cup cut from one surface (seam 0.012); logo moved to x 27,
z 38; new `cast-plug.stl` dimples the cast under the tilted USB head; cup-flat dropped. Checks: front 3.000 at the slot
edges, outside overhang 0, min radius 4.78, battery way in 0.36. Masses weighed (board 34, battery 47, misc ~10; printed
body 56 / cup 17 = the model); all rocking checks are report-only (nominal margin 8.72, fwd 33.2 / back 25.8).
Views: `out-rolypoly/compare-r7-r8.png`, `band-before-after.png`, `tilt-compare.png`, `face-views.png`.
- **Plate:** `to-print/_9_plate_roly_poly_r8.3mf` (builder `to-print/mkplate8.py`; sliced 7 h 18 min, 74 g): body as
  round 7's settings; cup-rock on its back tipped 35 deg toward the rim (`CUP_TILT`): round 7's ring patch moves to the
  lower front by the keel, supports mostly inside the bowl, brim on the rim's back edge (at 40 deg it hangs on its
  supports). Fallback `_9_plate_roly_poly_r8_cup-as-r7.3mf` (cup as round 7). The 3MFs carry PLA Basic: switch to Matte.
- **User rules (2026-11-24/25):** shape and printability first; few checks, few builds; mass sim report-only, ballast
  by feel. Scars hidden (low, back) or artistic: the through-cut + inlay logo was rejected (its fit line).
- **Next: wavy seam.** The cup's rim rises toward the front in a smooth S (cubic / tanh-like, user's sketch: low and
  level at the back, rising to the front), so the logo can sit in the ivory cup in a black-over-ivory "Dead Poly"
  colourway and glow through the skin as now. Variants first (side sections + clay), then CAD. Masses unaffected.
- **Later:** AMS-translucent logo coupon (user ordering translucent filament; also black outer skin over a white core
  with a bright LED).

## Round 7 (2026-11-23)
Round 7 = no door: board and battery in from below (cup off), battery taped to the board's back, no bulkhead, trim
spots on the back inner wall; front = a vertical flat zone (y -16.40) over the slots, 3.0 thick at the slot edges (rods
0.75 proud); cups byte-identical to round 6. Round 7b = logo as one rounded pocket (1.0 skin, curved floor) + a
separate black-painted stencil (`out-rolypoly/logo-stencil.stl`), logo at z 31. Faults 45/45. Nominal margin 8.57,
fwd 28.3 / back 31.1, upright only; bad case 6.17 (fails, as before). Plate: `to-print/_7_plate_roly_poly_pebble_ringE.3mf`
(builder `to-print/mkplate7.py`), body + `enable_overhang_speed` 0 (closure-ring test: B best).
- **Print results (2026-11-23, photos `to-print/_7_plate_res/`):** good overall. Slicer tree supports from the plate
  to the slot tops improved them (keep). Logo pocket faintly visible (letter pockets -> stencil, done in 7b). Rocking
  cup front shows topographic rings (turn it on the plate so that patch lands on the back). The vertical flat zone
  reads as a recess with a brow above and a shelf at the seam (the cups still carry round 6's alcove). Flat cup looks
  fat: dropped, the pebble is the flat version.
- **Round 8 (user):** face + tubes tilted back ~8 deg (angle to settle from CAD side views 6/8/10), front = the body's own
  smooth oval curve like pebble-A (rounded slot lips, 7 mm strip between the slots), no recess / brow / shelf; new
  rocking cup rim; no flat cup. Concepts: `images/rolypoly-r8/` (Codex did not show the tilt; front treatment only).
- Still open: weigh board + battery (bad case); the user is testing weights and magnets.

## Round 6 (2026-11-20)
Round 6 = first print: the USB extension plugs into the board's own port from below (breakout + J5 gone), cable out
through a Ø5.6 hole split by the seam at x -5, z 21; slots 8.1 with a 0.6 land; logo skin 1.0; battery up to z 27
(clears the plug head); cast top 17.0 (120 g), 4 trim segments in cup-rock (was 6), 7 in cup-flat (was 12); bad case
board 52 g; 5-minute-epoxy cast in three batches; X1E / Bambu Studio / PLA Matte white (door white too).
- **Build:** every geometry, fit and USB check passes; the STLs are identical over four builds and copied to
  `to-print/`. Fault injection (`cad/desk/rolypoly_faults.py` on a `ROLY_DUMP` pickle): all 14 faults fire, baselines
  silent. Plate: `to-print/_5_thith_plate_roly_poly_fixed.3mf` (cup turned onto its back with supports + brim; body
  6 walls, supports from the plate only); sliced headless: 10 h 17 min, 105 g at 0.08. The filament profile in it
  is still PLA Basic (the user switches to Matte).
- **Mass model fails (assumed masses), the build raises after writing report + build sheet:**
  nominal 8.11 mm, 1.10 s, fore-aft 28.5 / 29.7°, 315 g (passes) but a shallow rest lying on its side at ~94°
  (round 5: upright only); bad case (board 52 g) 5.85 mm, 1.34 s, 26.0° forward, plumb needs both spots.
  Masses change the fill and trim, not the print. **Weigh the board and battery.** Ideas if the margin is short: fill
  the cast to 17.9 by hand except under the head; more steel at the trim spots; a lower head (other extension) so
  the battery and cast go back down.
- **Next:** weigh; Astra review (critical only, reproduce from the exports); docs (`desk-housing-plan.md` round 6,
  `desk-housing-parts.md`: no breakout / J5 pigtail, the extension instead); commit; after the print: rocking, cable,
  logo glow, trim.

## Print round 6 results (user, 2026-11-21; photos `cad/desk/to-print/_5_thith_plate_res/`)
- PLA Matte white at 0.08 HQ looks like cast alabaster / unglazed porcelain: the material for this line.
- Rocking cup on its back: the rolling surface is perfect; the back is coarse from brim + supports (sand). The arc
  gauge is not needed.
- Door printed face down on textured PEI: the face took the plate's grain. Face up + ironing, or a smooth plate.
- Line at the layer where the opening's top closes, on the right side (pebble stronger, roly-poly weaker); in the
  first plates it was a ridge, now a trench. G-code of this plate: on that one layer the outer wall runs 10 mm/s
  "overhang wall" over the opening and 60 mm/s elsewhere; the filament profile was PLA Basic with Matte loaded.
  User: avoid it, or at least make it a ridge that can be sanded.
- User: drop the door; keep the separate bottom cup (it is what makes the rolling surface perfect); front like the
  oval / pebble. Codex concepts: `images/rolypoly-r7/r7-{1-inset,2-flush,3-facet}.png` (prompts beside them).

## Earlier start (2026-11-20, done: battery settled below, round 6 above)
The CAD below (round 5) is built but **not printed yet**. Before printing, the user wants to reconsider the battery:
lower, or lying flat, or a smaller cell (the 3000 mAh 10 × 35 × 68 is not a requirement). See "Open idea" at the end.
1. **Weigh** the real board and battery (the model assumes 30 g / 55 g; the rocking is most sensitive to them).
2. **Compare** battery positions and sizes with the mass model `cad/desk/concept/rolypoly.py` (centre of mass under
   the rocking centre, period, fore-aft tip limits, steel still needed). Numbers first, then the user picks.
3. Only then **rework the CAD** (`cad/desk/rolypoly.py`): bulkhead, insertion from below, breakout, LED room.
4. **Carry over from the smooth shells' print rounds** (end of `docs/desk-housing-plan.md`):
   - The door's slots: 8.1 with a 0.6 straight land at the inner face (the knife-edge E came out 0.8 wider on the
     X1E; `rolypoly.py` still takes `housing.SLOT_W` 8.6 and `flat_end_cutter`).
   - The glow-through logo: the per-letter pockets (0.8 skin, 45° roofs) are untested; on the shells, abrupt skin
     steps left sink lines and thin white PLA showed through unlit (1.0 skin + flared sides + stencil was the fix
     there). Print `cad/desk/to-print/rolypoly-logo-coupon.stl` in PLA Matte white before deciding.
   - Printing: Bambu X1E with Bambu Studio (the user's `.3mf` projects in `cad/desk/to-print/`), ironing on top
     surfaces, PLA Matte white (candidate for a pearl-like roly-poly). Ballast glue: 5-minute epoxy (2 × 50 ml);
     with it, glue first, then drop the balls in, in three small batches (not the build sheet's pour-over).
   - Review: Astra 6.2 via the Codex CLI (`-m gpt-6.2-astra -e high`), critical issues only, with fault injection
     on the checks.

Read first: `docs/desk-housing-handoff.md` (entry, decisions for every track, tools), `docs/lcd316-mechanical.md`
(board). Pictures: `images/desk-housing-v2/sheet-5.jpg` (18 at rest, 19 mid-rock, 20 plain FDM), `13-cairn-soft.jpg`
(the look), `clay-rolypoly-13-*.png` (the chosen outline) and `clay-stable-*.png` (the stable variant), both at true
proportions. Older: `clay-rolypoly-*.png` (symmetric), `clay-rolypoly-asym-*.png` (shoulders only).

## What the user said
- Loves the look of picture 13 (soft, "Dalí-ish, liquid-ish", round a flat screen). Rejected the layered cairn (12)
  and the yoke's stand (11), but likes that a clock can **move, because the liquid responds to the accelerometer**.
- "Make it a roly-poly toy (at least partly), with the tubes upright when it's balanced, because our liquid's upper
  part moves."
- **Asymmetric outline, symmetric in mass:** one side's curve narrows later than the other, as in the sketches.
- It must be **DIY**, without complex mechanical work.
- Material: not porcelain. "Better in resin", maybe a resin skin over a print, "maybe even vinyl, like Youtooz
  toys". Plan: **work out the sizes on FDM first, then order SLA** from another provider.
- Ballast and trim were "mysterious": explained as stick-on steel weights (below).
- On the squarer keel ("basically like a boat", stiff fore-aft, rolling sideways): "I guess it's good because it
  gets the point to the user who touches it, showing that it's meant to play with left and right" (2026-11-15).
- Firmware changes are easy and not ruled out; they are only kept out of the housing sessions (2026-11-15). A fizz
  pass comes later.

## The design so far
From the study `cad/desk/concept/rolypoly.py` (a numeric mass model on an analytic surface, not CAD).

- **Body:** about 86 wide × 50 deep × 128 tall. Plan sections are soft squares (superellipse, exponent 2.6).
- **Underside:** in the front view a circular arc of radius 44, the rocking radius. Fore-aft it is nearly flat. So
  it **rocks sideways only**, the direction that slants the liquid surface, and stands firm fore-aft.
- **Panel:** flat, dark, 40 × 79, vertical, set back in a soft-edged alcove (6.4 mm at its centre). It carries the
  two flat-end slots; the tubes are plumb when the body is at rest.
- **Inside:** the board behind the panel (PCB bottom at z 26 above the bottom pole), the battery on its long edge
  behind the board (from z 23), ballast in the bowl below (up to z 22, 37.5 cm³).
- **Logo:** about 14 mm, glowing through a thinned wall. With the panel centred there is no room beside the alcove
  (the study's default puts it on the left flank); the chosen outline frees the front of the belly on the right.
- **Opening:** the panel is a door held by magnets; the bottom is a separate cup (see "Decisions").

Run it: `~/.venvs/cad/bin/python cad/desk/concept/rolypoly.py [KEY=value …]` → `out-rolypoly/report.txt`, `body.stl`,
`clay-hero.png`, `clay-ortho.png`. Parameters are at the top of the file. `OUT=<tag>` writes to `out-rolypoly-<tag>/`.
- Chosen outline: `XOFF=-5 Z2L=90 A2L=28.5 Z2R=102 A2R=34 LOGO_X=28` (`OUT=13`).
- Stable variant: the same plus `CUT=12 BALLAST_TOP=18` (`OUT=stable12`).

## Numbers (study)
The study's numbers; the real geometry's are under "CAD state".
Masses of the board (30 g) and the battery (55 g) are **assumed**; weigh them. Shell: PLA, 2.4 mm wall, 68 g.

| Ballast (`BALLAST_TOP`) | Total | Centre of mass under the rocking centre | Period | Lean per 0.5 mm of imbalance | Falls forward beyond |
|---|---|---|---|---|---|
| 67 g (12) | 242 g | 4.3 mm | 1.65 s | 6.6° | 19° |
| 112 g (16) | 287 g | 8.3 mm | 1.10 s | 3.4° | 23° |
| 191 g (22, default) | 366 g | 11.4 mm | 0.87 s | 2.5° | 27° |

- Sideways it rights itself from any tilt (the widest point of the body is above the centre of mass).
- Fore-aft it rests upright on its flat-ish keel; pushed over beyond the limit it falls on its face or back and
  stays there. The backward limit is 3–4° higher than the forward one.
- A lighter shell helps: SLS or SLA at 2.0 mm and 1.0 g/cm³ gives 13.5 mm and 0.75 s with the default ballast.
- Heavier parts barely matter: board 40 g and battery 60 g give 10.5 mm and 0.92 s.
- **Asymmetry** (`Z2L=90 A2L=28.5 Z2R=104 A2R=35`: the left shoulder narrows early, the right stays wide): the
  shell's centre of mass moves 2.4 mm, the clock would lean 2.3° with centred ballast, and hangs plumb with the
  ballast's centre 0.9 mm off-centre. Righting and period are unchanged. Only the rocking arc, the bottom ~23 mm,
  must stay symmetric. A stronger pinch (`A2L=26` at `Z2L=84`) pushes the panel 11 mm deep: too much.
- **Liquid:** the sim's `vertical` mode keeps the surface level against a tilted tube up to 45°
  (`ANGLE_VERTICAL_MAX_DEG` in `sim/src/physics.ts`); `angleK` / `angleDamp` set how fast it follows. Not tested
  with rocking. While swinging, the sensor should read about 75–90 % of the true lean (my estimate).

## Ballast and trim
- **Stick-on steel balancing weights** (tyre shops, RC model shops): a strip is 12 × 5 g = 60 g, 139.9 × 19 × 3.8 mm
  (Wegmann type 37), so a segment is about 12 × 19 × 4. Segments snap apart.
- Segments alone are not enough: only 19 fit in a stepped bowl (95 g), which gives 5.5 mm and falls forward at 22°.
- **So the ballast is a cast:** 304 stainless balls 2–6 mm (the user's mixed set, about 165 g of them in that
  range) locked in slow casting epoxy in a smooth bowl, filled by weight: about 119 g of balls + 11 ml of epoxy,
  in two pours. Picture: `images/desk-housing-v2/rolypoly-ballast-fill.svg`. 304 does not stick to the magnets.
- **Trim:** a layer of up to 6 segments on the cast, plus one standing on the bulkhead's back on the right. On a
  level table, slide a segment towards the high side: 10 mm of travel changes the lean by about 0.8°. A phone
  spirit level on the flat panel shows when it is plumb. The stable cup takes 12 segments and no cast.
- Search terms: `Klebegewichte 5g Stahl Riegel`, `Trimmgewichte selbstklebend Stahl 12x5g`, `Stahl BBs 4,5 mm 1500
  Stück`. Höllein (hoelleinshop.com) lists single strips; its price was not confirmed. 4 strips cover ballast + trim.

## Finish
| Route | Result | Fits when |
|---|---|---|
| SLA print of the white body (tough, "ABS-like" resin) + a matte or satin clear coat with UV protection | smooth, toy-like, logo can glow through | one clock (the plan) |
| FDM print + brush-on resin coat, light sanding, paint | smooth and tougher; paint blocks the logo glow | printing at home |
| Silicone mould from one perfected master, cast polyurethane resin | perfect surface on every copy | several clocks |
| Vinyl as Youtooz makes it | needs metal moulds and a factory | not for a one-off |

- Only the white body goes to resin. The dark panel stays FDM (fabparts: PETG-CF black, or PLA Matte black), so the
  slot fits do not change.
- First FDM body: PLA Matte at 0.12 mm (or PLA Marble if left as printed). The underside must be sanded where it
  rolls, or get a thin smooth strip along the rocking line; layer steps there make it rock in notches.
- The wall that glows is material-specific: test it in PLA, then again on a chip of the actual resin.

## Carried over from track A (2026-11-15)
Track A (`cad/desk/smooth.py`: upright, 15° and oval shells) was built and reviewed the same day. What applies here:

- **Slot:** track A builds **E** (3 mm front, the 45° runs to a zero rim; the user's choice). F stays a switch.
- **Assembly there:** the board goes in with the rods on, the battery afterwards. Check the same order here.
- **USB:** the user is ordering a right-angle USB-C extension (plug + socket, head about 12 × 7 × 21) that goes
  straight into the board's port. It is a third option for decision 3.
- **Logo:** 14 mm cut-through letters print with 0.72 mm strips; the inlays exist
  (`cad/desk/out-smooth/logo-inlays-small.stl`, 3 mm thick, flat). On a curved wall they stand slightly proud.
- **CAD methods to reuse from `smooth.py`** (import or copy; do not edit it):
  - superellipse sections as periodic splines through points; an inner surface from the same points moved along
    the normal. Do **not** use OCC's 2D `offset()`: the STEP writer dropped those faces.
  - `write_step` re-imports every STEP (solid count, closed, volume); `check_stl` re-reads every STL. STL export
    with absolute deflection 0.01 and 0.1 rad: a relative tolerance thinned walls in the mesh.
  - the report marks each number as designed `[d]` or measured `[m]`; a test strip is a slice of the real shell.
- **How the work ran:** one Opus subagent (general-purpose, `model: opus`) wrote the CAD and was continued across
  rounds; the parent chat edited the shared docs. Review by GPT-6 Astra through the Codex CLI, in the background:
  `~/_PROJECTS/pigeon_drop/tools/codex-run.sh <run-dir> -m gpt-6-astra -e high [-r <session>] -C <repo> -- "<prompt>"`.
  Ask it to reproduce numbers from the exported files, not from the report. It found real faults in three of four passes.
- **Files to print** are collected as copies in `cad/desk/to-print/`.

## Decisions (user, 2026-11-15)
1. **Two variants from one body:** a roly-poly and a stable one. Picture 13 itself reads as stable.
2. **Two parts:** the body, and a separate bottom cup (seam at z 22, the top of the ballast). The user wants the cup
   mainly because the weights are easy to put in. It also gives a rolling surface free of support scars and a cheap
   reprint for another rocking radius.
   - Roly-poly cup: the rocking arc, a smooth bowl for the cast ballast with a step for the trim layer.
   - Stable cup: the same body cut flat at z 12, so 10 mm tall. Foot 60 × 47, clock 116 tall, tips beyond about 40°
     sideways and 34° fore-aft (study, with 44 g of weights). Round the foot's edge in CAD.
   - The SLA body may merge the cup once the sizes are known.
3. **Outline like picture 13:** the upper body and the panel sit 5 mm left of the rocking arc's centre (`XOFF`,
   blended in between z 23 and 62); the left shoulder narrows early, the right stays wide. Rocking numbers are those
   of the default (11.4 mm, 0.87 s). The battery stays near the centre; the ballast's centre sits 1.5 mm to the
   right. The panel is set back 8.0 mm at its centre.
4. **Logo:** on the front of the belly, right of the alcove (now x 25–38, z 30; first x 21–35), on a face that curves away.
   14 mm; the user finds it small and is unsure, so keep size and position parameters. **Glow-through, not cut
   through** (user, 2026-11-16), and moved right to x 32 because the E lay on the alcove's corner. Tried in clay
   (`clay-rolypoly-logo.png`): 18 mm wraps round the belly's corner, 24 mm on the right flank is hidden from the front.
5. **USB:** a USB-C breakout low at the back **on the centre line**, wired to J5 (MX1.25 4-pin pigtail, not yet
   sourced). Thin cable straight back. The user expects small swings to work plugged in: check on the print. The
   righting stiffness is only about 0.7 mN·m per degree, so a cable pulling sideways leans the clock.
6. **Opening:** the dark panel is the door, on magnets (42.5 × 82), carrying the board. Changed in CAD: the battery
   is not on the door (that gave 6 mm and 28°) but in the belly on a bulkhead, pushed in from below with the cup off.
7. **Wireless charging:** dropped for now (steel ballast and a curved underside where the coil would sit).
8. **Tubes level.** A stagger (one tube lower, both shorter) was tried in clay (`clay-rolypoly-stagger.png`) and
   dropped.
9. **Defaults taken, not objected to:** size 86 × 50 × 128, judged on the print; slot E with F as a switch; bowl sized
   for the heavy ballast case; one clock, so print, not casting.

10. **No hole for the power switch.** Switch the board on before closing the door; the user drills one if needed.
11. **Ballast from the user's 304 ball set** (see "Ballast and trim").

The user saw `clay-rolypoly-13-*.png` and `clay-stable-*.png`: "pretty good" (5 mm shift, cut at z 12).

Still open:
- The trim segment on the bulkhead and the cup printed on its back (see "CAD state"): the user has not judged
  them yet.
- Battery runtime: unknown, measure it.

## CAD state (round 5, 2026-11-16)
`~/.venvs/cad/bin/python cad/desk/rolypoly.py` (about 8 min) → `cad/desk/out-rolypoly/`: `body`, `cup-rock`,
`cup-flat`, `door`, `arc-gauge` as STL + STEP, `report.txt`, `build-sheet.txt` (print, assembly, cast, trim),
views (`render_rolypoly.py`). Every assert passes for the nominal masses and for a bad case (board 40 g, battery
60 g, cast 4.8 g/cm³). Review: `docs/desk-housing-reviews/5-rolypoly-cad-astra.md`. Astra's second pass
reproduced the numbers below and the fits: no CAD blocker, ready to print. Print copies:
`cad/desk/to-print/rolypoly-*.stl`.

| Calculated, masses assumed | Nominal | Bad case | Required |
|---|---|---|---|
| Total | 339 g | 341 g | |
| Centre of mass under the rocking centre | 10.1 mm | 8.4 mm | ≥ 8 |
| Falls forward / backward beyond | 31.0° / 31.5° | 29.0° / 30.0° | ≥ 28 / ≥ 25 forward |
| Period | 0.95 s | 1.07 s | |
| Righting stiffness | 0.59 mN·m/° | 0.49 mN·m/° | |
| Stable cup tips beyond (right / left / fore-aft) | 64° / 44° / 36° | 53° / 43° / 36° | |

- **Keel:** the side view's lower corner is squarer than the study's (corner exponent 4.5 instead of 3.2, below
  z 28). The study's keel fell forward at 25.0° (23.0° in the bad case). `KEEL = "study"` restores it;
  `keel-compare.png` shows both.
- **Rocking arc:** R44 through the bottom pole, no flat (off by 0.005 mm). The cup prints **standing on its back**
  so every layer draws the arc. It cannot stand on its own footprint: it needs a broad support cradle with a brim.
  `arc-gauge.stl` checks the arc against the light, unlined (sandpaper in it would change the radius).
- **Seam joint:** 6 pairs of Ø3 × 2 magnets + 2 dowel pins Ø3 × 10; magnets glued flush against a flat plate. About
  172 g hangs on it; the build sheet has a proof test before the ballast goes in.
- **Plumb:** the door and board sit 5 mm left, so with the cast in the clock leans left. One 5 g segment stands on
  the bulkhead's back at x +27.5, one or two trim segments on the left are left out, the rest slide. A rib in
  the bowl or a tilted pour would cost more margin (Astra's numbers in the review).
- **USB breakout:** no cradle. It comes up from below through a notch in the bulkhead, 2.5 mm in front of its seat,
  and slides back into the socket hole; glued. It goes in before the battery.
- **Logo:** 14 mm letters at x 32 (25.4–37.7), z 30, behind a 0.8 mm skin; both letters fully open to the cavity;
  two LEDs 4.5–8.5 mm behind its centre, fed from the I2C header. Moved from x 28 in round 4: there the E sat on
  the alcove's flare. Now 2.05 mm past the flare; the face turns 18 / 30 / 51° from the front at the logo's left
  end / centre / right end. `logo-compare.png` shows both. More frontal: 12 mm letters at x 31.5 (about 46°).
  The pockets' ceilings are 45° roofs (round 5), so the slicer puts no support in the letters; the top edges may
  glow softer for it.
- **Slicer check** (OrcaSlicer, generic 0.4 / 0.12 PLA profile): `docs/desk-housing-reviews/6-rolypoly-slicer.md`.
  The skin prints as two lines; supports only at the USB hole, the opening's top edge and a cap in the crown; the
  cup on its back rides on the slicer's support base. Body about 61 g and 6 h, rocking cup 21 g and 2.5 h.
- **Door:** comes off with a suction cup on its face, or pushed from below with the cup off. Cables have 40 mm loops.
- **Slots:** 8.6 × 66.85 for 66.65 rods (0.1 play per end, as track A). Board stack 9.0 as measured (drawing 9.3).
- Round 3 changed no geometry (the STLs are byte-identical to round 2): build-sheet corrections after Astra's
  second pass, and harder asserts (pole continuity, logo skin and openness, LED and tool clearances, trim layouts).
- Assumed, to check before gluing: the plugs stand 4 mm proud, and 40 mm of cable slack lets the door come out.
  The build sheet has a dry-fit step for it.
- Not verified: real masses and ball packing, the J5 plug's height, magnet pull, a real printer's profile, epoxy heat.

## Work steps
0. **Check the ground:** `git status`; run `rolypoly.py` and compare its report with the table above.
1. **Decisions:** settled above.
2. **Liquid test (user, with the board):** hold the bare board upright and rock it by hand at about one swing per
   second, `vertical` on. Does the surface stay level, with how much lag? Board checks need the user present.
3. **CAD (done, round 5):** `cad/desk/rolypoly.py`, outputs in `cad/desk/out-rolypoly/`.
   - Take the shape functions from the study (`a_side`, `bf_of`, `bb_of`, the panel plane). Import the hardware
     numbers and `flat_end_cutter` from `cad/desk/housing.py`; do not edit it.
   - The organic shell: first try build123d, lofting 30–40 section wires into an outer and an inner solid and
     subtracting (an offset or shell of a free-form body tends to fail). That gives STEP for the SLA provider. If the
     lofts fail, build a watertight mesh from the outer and inner surfaces and cut it with a mesh boolean library
     (`manifold3d` or `trimesh`, not installed yet): STL only.
   - The alcove is a smooth blend in the study; in CAD cut it as a flared pocket with a large fillet.
   - Parts: body, roly-poly cup (stepped ballast bowl), stable cup, panel with the two flat-end slots and the
     board + battery mounts, magnet seats, socket hole, thinned logo wall.
   - **Mass check on the real geometry** with asserts: centre of mass at least 8 mm under the rocking centre with
     the ballast that fits; rights itself from any sideways tilt; fore-aft limit at least 25°; the rocking arc
     symmetric; board and battery pass the opening and fit; how many 5 g segments fit. Reuse the study's formulas.
4. **Print set (done except the codex render):** STL (+ STEP) per part, `report.txt`, views, one codex render from the real model
   (`cad/desk/concept/codex-render.sh`, `prompts/rolypoly.txt`). Write the build sheet: print orientation, sanding
   the underside, ballast, trim.
5. **After the user's FDM test** (size, rocking, cable, falling forward, trim): adjust, then the SLA version of the
   body (about 2 mm walls, one opening, tough resin) and a logo test chip in that resin.
6. **Docs:** build notes at the end of `docs/desk-housing-plan.md`, the weights and prints in
   `docs/desk-housing-parts.md`, the entry handoff. Side ideas go to `KAIZEN.md`.

## Done when
- The build passes its asserts and writes the report with the rocking numbers of the real geometry.
- The user has the FDM print files, the build sheet and a render, and has seen the clay views.
- What only the print can tell is listed: how long it keeps rocking, the cable, falling forward, the feel of the
  size, the logo glow.

## Traps
- A squashed body of revolution does not work: scaling the depth by s shrinks the fore-aft radius of the underside
  to R·s² (about 14 mm here), far under the centre of mass, and it falls over. Design the underside: round
  sideways, flat-ish fore-aft.
- Little ballast rocks slowly but gets touchy (see the 67 g row).
- Codex draws the alcove smaller than it is, the tube ends rounded and the logo on the front. Compare with the clay.
- A hand-cast or thick shell raises the centre of mass; keep the upper walls thin.
- agy's image quota is small; use codex for consistent pictures.

## Battery study (2026-11-20): settled, keep the 3000 mAh on its edge
The user's idea: a smaller cell lying flat, low in the belly, to act as ballast. Study
`cad/desk/concept/rolypoly_battery.py` (round-5 meshes, cast integrated from the CAD's inner sections, trimmed plumb;
reproduces round 5: cast 132 g, 10.4 mm, 0.93 s). Board 30 g:

| Cell | On its edge behind the board | Flat on the seam behind the board | Flat in the bowl (lowest fit, cast round it) |
|---|---|---|---|
| 3000 mAh 10 × 35 × 68 (have) | 10.4 mm, 0.93 s, fwd 30.7° | does not fit (35 deep, 26 free) | 9.5 mm, 1.02 s (z 15–25) |
| 2000 mAh 103450 | 10.8 | does not fit | 9.6 |
| 1500 mAh 103048 | 11.2 | does not fit | 9.9 |
| 1000 mAh 102050 | 11.7 | 12.0 | 8.9 |

- The bowl is the worst place: a cell (~2.3 g/cm³) displaces the cast (5.1 g/cm³), and the bowl is too narrow low down
  (the cells fit only from z 13–16). The steel does the work; the battery moves the margin by 1.5 mm at most.
- With the board at 52 g (the user's figure from online; which part it belongs to is unclear): 3000 mAh on its edge
  8.5 mm, 1.07 s, forward 27.7°.
- **Decision: keep the 3000 mAh cell on its long edge behind the board; nothing to order.**

## Open idea (user, 2026-11-20): fewer parts after the FDM test
Not for round 6; decide after the first print (size, rocking, trim known).
- **One piece (body + cup), door kept:** suits the SLA body (no seam, no magnets or dowels). Ballast and trim go in
  through the door opening; the battery is tilted in through it (68 long, opening 43 wide). Loses the cheap cup reprint
  and the rock / stable swap. FDM is poor here: the rolling surface gets supports or a flat at the pole.
- **Smooth face, no door (like the oval), bottom cup kept:** everything goes in from below. Removes the door's
  seam, magnets, tabs and release tool; the dark panel becomes slots in the white face (a change of look). The seam can
  become a design line (not level, e.g. merging with the alcove's lower flare), as long as it stays a single height
  function over the plan (the cup comes off straight down). Limits: the seam opening must pass the battery (68 long
  needs it at z ~21 at the sides; a cell ≤ 50 long allows ~z 14), and a lower cup holds less cast (most of the
  132 g sits between z 10 and 18).
