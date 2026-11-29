# The desk-view lid's liquid (2026-11-27)

Request and Astra's ray trace: brief.md, astra-model.md. Built: sim/src/lidLaw.ts + render.ts lid() / markFn; firmware
firmware/src/lid_law.h + render.cpp (lidRow, the mark kernels' lid branch).

## What was wrong
The lid's fill was a (surfaceBand) x surfaceFill x (1 - u): at most 0.28 on the board's ink look, linear to 0 at the back
line, whatever liquidTransparency. Black ink read as a flat grey veil (luma 120-145 between a body of 18 and a back of
197). Rear marks under the lid took the same a (1 - u) as their liquid path.

## Physics (my trace and Astra's agree)
A ray to lid position u (0 front contact line .. 1 back) meets the dish (the renderer's cap of radius R / cos theta,
theta = contactAngle, sheared onto the level plane), mirrors a share F (Fresnel, air to water), refracts and runs to the
back wall; there the tube back shows. Path / 2R on the centre row, board pose (e 24, tau 13, theta 70):
u 0 1.53, 0.25 0.66, 0.5 0.37, 0.75 0.16, 0.9 0.06, 1 0 (a flat level plane would give 1.2 (1 - u): the dish shortens the
back half's paths by 40-50 %). F: 11 % at u 0.25, 6 % mid-lid, 3-4 % at the back; in the first ~2 px the mirror ray
meets the dish again (no light from the tube back).
Ink (t 0.08) on the pale back, luma: 48 / 57 / 87 / 135 / 171 / 198 at u 0 / .25 / .5 / .75 / .9 / 1 (Astra's trace).
So the lid of a dark liquid is its own colour at the front and thins out to the backing toward the back contact line: a
gradient, never a uniform veil; a clear liquid (t 0.8) stays a faint wedge (opacity 0.29 .. 0), as it was drawn.

## The law
- lidLawBuild (per tube, when tau, delta, contactAngle or liquidTransparency change): 33 samples over u of the centre
  plane: the dish point by a quadratic, its normal, Fresnel, the refracted path lam(u) = l / 2R, and keep(u) = 1 - F
  where the mirror ray reaches the dry back wall above the ring (ramping in over 0.15 R), else 1.
- Opacity of the liquid at (u, row): keep(u) (1 - t^(q lam(u))), q = the row's chord share z_R / R; t^x by the
  exp(-i / 8) table of the fizz light. The mirrored tube back is the colour the liquid lets through, so it only thins
  the opacity.
- Lid fill: af = max(a fill (1 - u), min(1, w) opacity) x coverage x (1 - pull us): the shaded fill of surfaceBand /
  surfaceFill stays as a floor (a clear liquid's lid as before), the absorption does not depend on them.
- Rear marks under the lid: wet = max(a (1 - u), min(1, w) (1 - t^(q lam)) / (1 - t)) (the share of "seen through the
  whole liquid"; the path itself for t ~ 1).
- Kept as they were: the blick (it takes liquidHi's luma: black on a look with liquidHi #000000), the front rim, the back
  contour (physically the back line recovers the backing with no dark stroke; the contour is the line the time is read
  at, scaled by surfaceRim), the fill's colours, the foam veil's lid branch (a popping bubble's fade target only).
- theta is clamped to 20..89 deg (a flat surface is a cap too wide to tell); rows off centre scale the path by the chord
  (an approximation near the walls).
- The law's coordinate is its own: 0 at the front line itself, (lo + hi) / 2w of the pixel's footprint; the artistic
  layers keep the stroke's u (which starts edgeSoft / 2 inside the body). Review 1.
- surfaceBand's share (lidPb = min(1, strokeA / 0.16), strokeA = min(1, 1.6 surfaceBand)): the whole absorption from
  surfaceBand 0.1 on, fading to nothing with it (surfaceBand 0 is no lid at all, the side view: no jump on the way; Astra
  asked for absorption even at 0, not taken: 0 means the surface is not drawn). Review 1.
- A refracted ray that runs toward the front wall (the eye far above a deep dish: delta 75 deg, theta 20) takes its path
  to that wall, along the tube 4 (opaque); the table never has less liquid nearer the front line. Review 1.
- The pose key: the law is built for tau and delta in steps of 1 / 1024 rad (0.056 deg), re-keyed when the exact angle
  leaves its step by more than 0.6 of one (lidKey). One build is 0.14-0.2 ms on the S3 (a throwaway build repeating it
  20 times a frame: +3.85 ms), and the IMU's noise changed the exact angles every frame. 1 / 128 rad steps showed as
  jumps where the refracted ray grazes the tube axis (review 2: tau -44.5 deg, e 20, theta 89: 33/255 on a re-key).
- The back contact line's entry lam(1) is 0 by definition (no liquid under the contact line), whichever wall the
  refracted ray runs to: left to the trace it flipped 0 <-> 4 with the ray's direction when the tube is tipped far
  forward (review 3: e 40, theta 80, tau -41.26 deg: the lid's back rim line jumped). A sweep of tau -45..45 deg in
  0.002 deg steps now moves the opacity by at most 5.7/255 a re-key there, <= 11/255 at the extremes, 1.6/255 at the
  board's e 24 / theta 70.

## Board (lcd316@320w8-8, the tuned ink look board-look-tuned.json, stand pose pinned, fizz on; 2026-11-27)
- Final build: 43.2 fps / render 22.50 ms. The per-pixel law costs ~0.4 ms of it (the same build with the law compiled
  out, -DLID_LAW_OFF: 22.09 ms); a law rebuild 0.14-0.2 ms a tube, only when the pose leaves its key step.
- Against the firmware before the lid change (f61144f): 20.5 / 21.5 / 21.8 ms in three runs (fizz is random), so the new
  build reads 0.7-2 ms slower; ~0.4 ms of that is the law, the rest could not be told from run-to-run and build-layout
  noise (with the lid off, viewElevation 0, the two builds read 17.7 vs 18.8 ms in one run and 20.0 in another; with
  surfaceBand 0 they agree, 18.60 vs 18.62).

## Liquid, not fog (2026-11-27, the user after the law: "shading is okay now, but too foggy, not liquid-ish; the back
rim should be a little wider, probably by the wall wetting")
The absorption gradient is what a liquid with 7 % transmission a bore diameter does over a pale back; it stays. What made
it read as fog is what fog has and a surface does not: no edge (the fill fades out to a 0.5 px hairline) and no gloss
(the blick was off: it took liquidHi's luma, black on this look). A translucent liquid reads as liquid by its meniscus
and its reflections.
- The back contact band: the meniscus climbing the back wall. Width = 0.35 of its rise R tan(45 deg - theta / 2),
  0.5..3 px: theta 70 on a 20 px bore 1.2 px, theta 45 3 px (more wetting, taller meniscus, wider band). Colour and
  weight as the old contour (deep liquid tint, surfaceRim).
- The lid's light: the key light mirrored in the meniscus. A lamp above needs the surface tilted toward the eye by
  (elevation - e) / 2, more than the dish has away from the back wall, so the reflection sits on the back meniscus: a
  crescent as wide as the band, just in front of it, on the blick's rows, white through the panel dimmer;
  surfaceBlick is its strength. The side view's blick (a soft patch mid-dish at liquidHi's luma) is not drawn on the lid.
- Band and crescent are each at most a third of the lid's height on a row (the lid pinches to nothing at the walls).
- Rear marks under the lid take the same band and crescent; the foam veil's lid branch keeps the old ones.
- Not built: refraction of the rear marks under the lid (a mark on the back wall is seen ~0.6x compressed along the tube
  through the surface, with a kink at the back contact line: the straw-in-a-glass cue), a lid denser than the body's
  transparency says (it read more liquid in a prototype at 2-3x the path, but it is not what the liquid would do).
Picture: lid-rim-gloss.png (before | band, surfaceBlick 0 | surfaceBlick 0.6 | contactAngle 45).

## Checks
check_lid_law.py (tables bit for bit on the sim's trig, lidOpacity / lidWet, lidKey, the board pose's numbers);
test_compare_device.py on the lid look and the board's ink looks (sim vs native pixels); check_meniscus.py (560 lid /
meniscus scenes, sim vs native, and rear marks under the lid against the law); lid off: check_render_frames byte-identical.

## Dense lid, light by the meniscus slope (2026-11-28, the user's board photo: "pretty good, but too light in the back,
## and it does not respect wall wetting / contact angle, so losing some of the 3d-ish-ness")
Concept (Fable; picture lid-dense-slope.png, the sim on the board look: surfaceFill 0 = before | 0.4, contactAngle 64 | 45 | 85):
- The pale back is the physical thin wedge of a liquid that lets 1.5-7 % through a bore diameter. The user reads the
  liquid as ink: its transparency is there for the ghost of the rear marks in the body, not as its real density. So
  surfaceFill becomes the surface's body: the lid's optical depth is x (1 + LID_DENS strokeA surfaceFill), LID_DENS 4
  (fill 0: the liquid's own absorption, as before; 0.4: dark with a slightly lighter back; 1: opaque to the rim). It
  replaces the old linear floor a fill (1 - u), which a clear liquid's lid comes out close to (t 0.8, fill 0.7: 0.86 /
  0.38 / 0.19 at u 0 / .5 / .75 against 0.7 / 0.35 / 0.18). Rear marks under the lid take the same depth.
- The light on the lid follows the dish: its weight at a lid position is how far the surface there tilts toward the
  viewer, gl = clamp((sin phi - sin 8 deg) / (sin 30 deg - sin 8 deg), 0, 1), sin phi = -z cos theta on the cap (z the
  dish point, bore radius 1). A flat surface (theta >= 82 deg) has none, theta 64 a sweep over the back quarter rising
  to 0.83 at the rim, theta 45 a broad full one: the contact angle is what shapes it. It replaces the fixed crescent
  band; still on the blick's rows, white through the panel dimmer, surfaceBlick its strength, under the back band.
  (Stylised: it treats the tube as open to the room's light from above; strictly, mirror rays off a shallow dish meet
  the tube's own back wall.)
- The back contact band stays (0.35 of the meniscus rise).

## The lid through the thick glass; foam through the surface (2026-11-28; maths: astra-model2.md)
The user, on a transparent preset: the surface is too narrow against the liquid column and does not follow the wall
wetting; "it might be a little narrower and definitely foggier, but it should then warp near the walls to almost reach
the front liquid"; and foam should sit slightly more on the surface, by the view elevation.

### Geometry (Astra's closed forms, checked against 10,000 3D Snell traces)
The tube is thick walled (outer radius Ro = (H - 1) / 2, bore r = Ro - glassWall) and every sight line bends at the outer
surface. For a row at apparent lateral offset b, with p = sin delta, C = cos delta, G = sqrt(n_g^2 - p^2), n_g = 1.5:
  q = C b / G, u = b / Ro, v = q / Ro, c_o = sqrt(1 - u^2), c_g = sqrt(1 - v^2),
  s_a = u c_g - v c_o, c_a = c_o c_g + u v, h_g = sqrt(r^2 - q^2), l_g = (Ro^2 - r^2) / (Ro c_g + h_g),
  Y_F = q c_a + h_g s_a, Z_F = h_g c_a - q s_a            (the bore-wall point the ray meets),
  A_g = -Ro c_o tan delta + (p / G) l_g,
  s_F = -Z_F tan tau + A_g                                 (the front contact line, relative to the ring),
and for |b| <= r (the dry bore's own view), h_a = sqrt(r^2 - b^2),
  V = (-h_a Z_F - b Y_F) / r^2, Z_B = Z_F + 2 h_a V,
  s_B = -Z_B tan tau + A_g + 2 h_a tan delta               (the back contact line).
Valid for |b| <= b_glass = min(Ro, r G / C); beyond it the row takes the value at b_glass.
Stand pose (e 22, tau 13, r 16.5, Ro 25), px from the ring: b / r 0: s_F -6.88, s_B +5.97; 0.5: -6.24, +4.87;
1.0: -4.00 = -4.00 (the two lines meet 4 px under the ring's height: the lid's tips droop to the front liquid);
1.2: s_F -2.33; 1.337 (water's own edge): -0.64. So: the lid is the dry bore's width, its far edge comes down to its
near edge at the walls, and the liquid's top edge carries on outward and up to the ring's height at the column's edge.
A thin wall (glassWall 0) gives today's ellipse back.
What is drawn: per row front = ring + k s_F, back = ring + k s_B (|b| <= r; else no lid: the body ends at the front
line), k = lidT / T_geo(key) (the presentation's fade / gain, about the ring), the ring placed so the back line's apex
stays on the time edge; lidEnd and the home-profile budget as before. The rows' tables are built with the law, for its
pose key. The law's chord share of a row is (Z_F - Z_B) / 2r.

### Foam
Through the flat surface a bubble hanging under it (depth d = r_b) images as an ellipse: centre D r_b under the level
line at its depth, axial semi-axis a r_b, with e = tau + delta, Q = sqrt(n_l^2 - cos^2 e), K = sin e / cos delta,
rho = K cos e / Q, T_geo = tan tau + tan delta, D = sin tau T_geo + rho, a = n_l sin e / (cos delta Q)
(stand: D 0.456, a 0.529; unrefracted: 1.03 and 1). The disc stays round; it is centred halfway between the image's
centre and the place that keeps its top on the image's top: pf = (1 + a) / 2 - D (stand +0.31 r_b, was -0.014), in
fizzLidOf. Taste, not the full optics: a bubble against the front glass is really seen through the wall (the surface
route opens for it only from e ~34 deg at tau 13) and would not rise; one pf for all foam keeps the stepper's rule.

## Seen through the surface; the meniscus lit all round (2026-11-29)
The user, with a photo of the board (docs/lid-fill/photo-board-2026-11-29.png) and of a real vial
(photo-vial-2026-11-29.png): "in general the back side of the surface should be shown more, with blicks on the side and
on the back, and distortion — less with a thin distinguished line, as our rim. Yes, the rim should be there, but what is
gone now (I think it was present before) is the liquid warp when seeing through the surface."

What the sim shows (board-look-3-tuned, 10:46, the minutes lid over "45"): the part of a digit under the lid is the
behind-air image (narrow, unshifted) and continues straight into the behind-liquid image (wider) below the front line;
the side view warps the whole digit. Cause: a mark column's warp is its wet share (the share of its rows inside the
liquid body, [lo, hi)); lid rows count as dry. The thick-glass lid (3d6981e) lowered the share further: the wall-band
rows past the bore now end at the front line instead of the ring's height.

Physics: a rear mark under the lid is seen through the surface: the ray enters the liquid there and runs through it to
the back wall, so it takes the liquid's refraction (its across warp at the back interface, its apparent depth: the wet
parallax), plus the meniscus' own lens near the walls. In the vial the background seen through the surface is visibly
warped, strongest toward the walls.
1. Warp: lid rows count as wet in a column's share (the run [lo, hi) extended over the lid, [hi, hi + lidH]). A mark
   fully under the lid takes the behind-liquid warp and parallax; the share falls over the back contact line's curve
   (apex to the side tips, ~10 px on the stand), so a mark warps progressively as the back line passes it: the
   distortion at the back. Full weight is a choice (the true across lens is between the dry and the wet one: the ray's
   front half is in air) made for a visible read, as in the vial.
2. Light all round: the meniscus climbs every wall, and its steep ring reflects the room: bright at the back (tilted
   toward the viewer: the key light) and at the sides (tilted sideways: the room at grazing incidence), not at the front
   (tilted away; mostly hidden). The light's weight at a surface point with bore coordinates (y, z) (bore radius 1,
   z toward the viewer) is ramp(rho cos theta; sin 8 deg .. sin 30 deg) x clamp((|y| - z) / rho, 0, 1),
   rho = sqrt(y^2 + z^2): the dish's tilt toward the wall, times "the wall it climbs is a side or the back". On the
   centre row (y = 0) this is today's gl(u). The point under lid position u of row b lies on that row's chord in the dry
   bore, F + s (B - F), F = (Y_F, Z_F) / r, B = (Y_B, Z_B) / r (the thick-glass rows' contact points), s = (1 - z_c(u)) / 2
   from the centre plane's own trace. Tabulated per row when the rows or the law change; read per pixel as gl is now.
   The rim (back contact band) stays.

### Revised after Astra (astra-review6.md part 2), 2026-11-29
- The full behind-liquid warp under the lid (c2ea5df) is wrong for this dish: the concave surface is a diverging lens.
  A float64 trace at the stand pose (outer rear wall) gives, relative to the dry image: across x0.87 / 0.95 / 0.99 /
  1.01 at u .25 / .5 / .75 / .9 (the renderer's full wet: x1.71), along the tube x0.37 / 0.56 / 0.69 / 0.74 and the
  image displaced toward the back line by +9.1 / +5.0 / +2.8 / +2.0 px. The liquid warp seen through the surface is an
  along-tube one: marks under the lid look squashed and lifted toward the back contact line, sharply below the front
  line (where the image jumps to the body's) and fading toward the back; across they stay about as dry.
- So: lid rows count LID_WARP_W = 0.1 of a wet row in a column's share (Astra's whole-lid fit 0.065..0.1); and a rear
  mark column under the lid takes an extra along-tube offset dS(u) R (px), u the column's position on the centre row's
  lid, from a new law table: the refracted ray's landing point on the outer rear wall minus the dry ray's (centre plane,
  the back glass as a flat slab), weighted by the column's lid coverage. The compression follows from dS falling with u.
- Light: kept (bright back and sides is plausible; an artistic illumination, Astra: the sides would be ~2.8x the back
  under an even room by Fresnel), but the dish point of row b at u is the row chord's first cap intersection
  (Astra's quadratic) instead of the centre plane's z_c(u) mapped onto the chord (up to 1.1 px off at b / r 0.9).

### The sides (2026-11-29)
The user, after the rim went faint (surfaceRim 0.08): the light "adds to the perceived shape because it's present at the
sides, where backs warp (that's also slightly missing) into fronts, and at the back"; surfaceBlick 0.6 is enough.
- The lid's light had both terms of glR (back and sides) but was multiplied by blickRow, the key light's band of rows
  around the cylinder's highlight: one side lit, the other dim. The side term is the room mirrored by the side
  meniscus, not the key light, so the light's row weight is max(blickRow, surfaceBlick x 0.5 x min(1, (b / r)^4)):
  half the blick at the walls on both sides, the key light's band in the middle (firmware lidTerms).
- Tried and dropped: a light strip past the bore between the body's edge and a top rising from the lid's tip to the
  ring's height (the dry side wall's total reflection, Astra review 2's "reflected wall-band imagery"). The front line
  rises too fast there: the strip was < 1 px and added ~4/255.

### Light with the lid's size; the ends; the tilt (2026-11-29; Astra: astra-model3.md, astra-model4.md)
The user: "when the meniscus gets smaller through tilt the blick should become less strong (model)"; "the ends should
not be a perfect oval / lens of the back size but slightly warp towards almost meeting the front ends (model)"; the
reaction to forward / back tilt "should be slightly less twitchy, now it behaves closer to a fluttering gel"; and,
having seen the physics, "if physics says it should be almost air-size, it's fine" (the image through the surface).
- Light: tilting does not change the eye's elevation over the level surface (T_geo is a screen slope); the shrinking is
  the presentation (lidFade). The light follows it: blickK x min(1, lidFade), the side term too (Astra: one scalar a
  frame; stand 1, tau 30 deg 0.5, 40 deg 0.07).
- The ends: no mirrored back contour exists past the bore (a dry-wall total reflection never re-enters the bore). The
  physical continuation is the meniscus seen from below through the wet front wall, a narrow band under the front
  contact line [s_U, s_F] (total reflection at the water-air surface: a mirror of the lit liquid), ~2 px at the
  centre, 0.42 px at the lens tips, carried past them toward the walls (to b / r ~1.23 on the stand). Drawn as a light
  band, coverage-integrated, under the front line: the front edge runs on past where the back closes. s_U per row from
  Astra's closed form (H_n(t*) with the liquid's transverse index), built with the rows.
- Tilt: the lid's tau follows the stand's through the contact line's pinning (contact-angle hysteresis): changes within
  0.75 deg move nothing (tremor flexes the meniscus, the line stays), beyond it tau slides after it one-pole at 4 Hz.
