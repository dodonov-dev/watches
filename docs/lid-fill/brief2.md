# Model request 2: the lid's width / upturned sides, and foam seen through the surface (read-only: maths check)

User (2026-11-28, a transparent preset on the board, desk view): "surface / meniscus is too narrow and does not respect
width and shape extended with wall wetting, so I'd expect it to also slightly side up (but model); and fizz probably also
should be slightly more on the surface depending on the view elevation."

Scene as before (docs/lid-fill/brief.md, docs/tilted-fizz-deskview.md): a vertical glass tube tilted back tau (~13 deg),
eye elevation e (~22 deg), delta = e - tau; tube frame x up the tube, y across, z toward the viewer; orthographic,
x' = x - z tan delta; level surface, contact ring at the bore radius r, T = tan tau + tan delta. The tube is THICK walled:
outer radius Ro = H / 2 (25 px), bore radius r = Ro - glassWall (16.5 px on the board: r / Ro = 0.66).

## How the renderer draws widths today (sim/src/render.ts buildPalette, drawTube)
- Across the tube it draws per row y_app (apparent lateral position, |y_app| <= Ro). The dry bore (air inside) is shown
  between +-wallU Ro, wallU = r / Ro: unmagnified. Outside it the "wall band".
- The liquid body is "seen out to n r": it fills the rows out to liqU = wallU + wallWet (1 - wallU) (params wallWet 0..1:
  0 a gas, 1 the liquid reaching the silhouette); its edge ramps in over a few rows.
- The lid (the free surface seen from above) is drawn within the bore only: front contact line
  x'_F(y) = ring - T sqrt(r^2 - y^2), back contact line x'_B(y) = ring + T sqrt(r^2 - y^2), |y| <= r, y taken as the row
  itself (no magnification). In the wall-band rows (|y_app| > r) the liquid body ends flat at the ring's height.
  So with wallWet > 0 the body is wider than the lid sitting on it.

## Fable's derivations (check them; replace what is wrong; give the cheap closed forms)
A. Width and upturned sides.
 1. Through a thick glass cylinder (n_g 1.5) a ray leaving toward the eye with impact parameter b (the apparent lateral
    position) keeps n rho sin(theta) = b: it reaches the bore wall only if b <= n_g r, enters an AIR bore only if b <= r
    (so the dry bore is seen out to b = r: the renderer's wallU; beyond it the bore wall totally reflects), and a LIQUID
    bore if b <= n_l r (the renderer's liqU at wallWet 1 is min(n_l r, Ro) / Ro in spirit).
 2. The bore-wall point such a ray meets has azimuth phi from the view axis with b = n_g r sin(phi - alpha(b)),
    alpha = asin(b / Ro) - asin(b / (n_g Ro)) (the bend at the outer surface). For r / Ro = 0.66: b = 0.5 r -> wall y =
    0.44 r; b = r -> y = 0.84 r, z = 0.54 r; b = 1.33 r -> y = r, z ~ 0 (the side).
 3. The liquid body's top edge is where that wall point crosses the contact ring: x'_edge(b) = ring - T z_wall(b), for b
    from 0 to n_l r: the front contact line, imaged wider than the bore and reaching the ring's own height only at the
    liquid's apparent edge. Proposed cheap form: x'_F(y_app) = ring - T sqrt(r^2 - (y_app / m)^2), m = liqU / wallU
    (1 at wallWet 0: today's line). The back contact line (seen through the dry bore above the liquid) stays unmagnified,
    |y| <= r; in rows r < |y_app| <= m r there is body below the stretched front line and dry wall band above it, no lid.
    Inside the bore the lid then has a finite height at its side rows (back - front = T (sqrt(r^2 - y^2) +
    sqrt(r^2 - y^2 / m^2)) at... check) instead of pinching to a point: it tucks behind the wall band.
 Questions: is 1-3 right for this geometry (incl. the eye above the screen normal by delta, which I ignored in the
 cross-section argument)? Is a linear stretch m a fair stand-in for the true b <-> wall-azimuth map, or is there a
 better one-liner (e.g. z_wall(b) in closed form)? Should the BACK contact line also be imaged differently (it is seen
 through the front glass and the air bore: how far out does its image reach, and does it curve)? What is seen in the
 wall-band rows between the stretched front line and the ring height? Does the meniscus (the liquid climbing the wall
 by h_m = r tan(45 deg - theta / 2) all round) add a visible upturn at the sides beyond this, and how much in px
 (r = 16.5, theta 64 / 45)?
B. Foam seen through the surface.
 The renderer puts a surface bubble (radius rb, hanging under the level plane at depth z) with its centre at
 x' = L(z) - rb + P, L(z) the level line at its depth, P = rb (1 / cos delta - 1 / cos tau) (the unrefracted silhouette
 top on the line; ~ -0.014 rb on the stand). Seen from above through the flat surface the bubble's image is raised: a
 point d below the surface is seen along a ray that entered the surface d tan(theta_w) nearer the viewer,
 sin(theta_w) = cos(e) / n; that surface point lies at x' = L(z) - d tan(theta_w) (sin tau + cos tau tan delta). So the
 centre (d = rb) appears rho rb below its level line, rho = tan(theta_w) (sin tau + cos tau tan delta) (0.36 at e 22,
 tau 13, against 1 / cos tau = 1.03 unrefracted), and the image is squashed to ~rho along the tube. Proposed: keep the
 disc round, put its centre at the refracted place: P = rb (1 - rho), i.e. pf = 1 - tan(theta_w) (sin tau + cos tau
 tan delta) replaces pf = 1 / cos delta - 1 / cos tau in fizzLidOf (sim fizzLidOf32 ~l.1445 of sim/src/render.ts,
 firmware fizzLidOf). e 22 / tau 13: +0.64 rb; e 45: +0.48; e 10: +0.8; top view: 1 (centre on its surface point).
 Questions: is rho right (signs, the tube-frame shear, which T)? Is the centre the right point to anchor a round disc
 (or the image's centroid / its top at the line), given the true image is an ellipse of height ~2 rho rb hanging from
 the line? For a bubble against the FRONT glass (seen through the wall, not the surface), where does the switch between
 "through the glass" and "through the surface" fall and is a single pf for every surface bubble acceptable? Any
 discontinuity at tau or e extremes (theta_w -> critical at e -> 0; delta clamped at 75 deg; tau < 0)? Numbers for
 e 10 / 22 / 30 / 45 / 60 at tau 0 / 13 / 25.

## Deliver
A file-ready markdown: verdict per item, corrected formulas in closed form (float32-friendly: + - x / sqrt, per frame
trig allowed), the numbers asked, and anything that would produce a discontinuity over rows, pose or params. Terse.
