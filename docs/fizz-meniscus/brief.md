# Brief for Astra: foam at the surface seen from the desk view (2026-11-29)

Read-only. Scripts under /tmp only. Deliver file-ready markdown, numbers over prose.

## The request
The user: "Shading of the fizz when it reaches the meniscus, and maybe even the shape of individual fizz — I assume when
looking from above (our desk view elevation) the lower part should not be quite visible."
Taste rule: correctness first (containment, continuity, a recognisable subject), simple-correct beats rich-flawed;
bubbles are 3–8 px across (radius r_b 1.5–4 px), so only what reads at that size matters.

## What is drawn now (repo /home/aadod/_PROJECTS/watches)
- The tube is vertical, tilted back by tau (stand 13 deg). Eye elevation e above horizontal (params viewElevation; the
  user's 22 deg), delta = min(e - tau, 75 deg) the view's angle above the screen normal. Tube frame: x up the tube
  (screen up on the display), y across, z toward the viewer. Screen chart (unrefracted, through dry air / thin glass):
  x' = x - z tan delta. Bore radius R = 16.5 px (outer glass radius 25 px, n_g 1.5); water n_l = 4/3.
- The free surface seen from above is drawn as a "lid" between the front contact line S (screen) and the back one
  S + B (B the lid's drawn height per row: 2 z_R T, T = (tan tau + tan delta) x a presentation fade/gain k_p in
  [0, 1.2], 1 at the stand; thick-glass rows in docs/lid-fill/model.md). Below S the screen shows the liquid body seen
  through the front glass. The level line at body depth z is L = S + k B, k = (z_R - z) / 2 z_R (0 front glass, 1 back).
- A bubble (sim/src/render.ts step 5; firmware/src/render.cpp planBubble / bubbleRows / maskRows / discRowT): a round
  anti-aliased disc of radius r (across the tube the rows are pre-squashed by the cylinder lens, ignore that), a 1 px
  ring coloured toward the rim colour, a see-through core (shifted toward one side: the ring thicker on its lit side),
  a white pinpoint. `fizzPhys` (docs/fizz-light/model.md, sim/src/fizzLight.ts) lights it physically: the ring is the
  TIR annulus rho > r / n seen along V = screen normal, four probe rays sample the mirrored cone, each lit by the room
  if it leaves through an open surface / the bore wall, dark through an end glass. Under the lid the view path is
  min(z_R - z, clearance x cos tau / cos theta_w) (refracted).
- Foam (a bubble parked at the surface, any depth k) sits with its disc centre at L - r + pf r,
  pf = (1 + a) / 2 - D (sim/src/lidLaw.ts lidFoamPf), your astra-model2.md part B: image centre D r under the level
  line, axial semi-axis a r (stand D 0.456, a 0.529). So the round disc spans [L - 1.69 r, L + 0.31 r] at the stand,
  while the true image spans [L - 0.985 r, L + 0.073 r]: the drawn disc hangs 0.7 r too low. Foam at the front glass
  (k = 0, L = S) therefore hangs mostly below the front line, into the body.
- Rising bubbles move in the same screen chart (x' continuous); a bubble at depth k rises through the body region,
  crosses S and parks at its level line (above S for k > 0). Today nothing in its look changes when it crosses S.
- Foam under the lid is drawn over the lid's layers unveiled (no front-glass wedge, no surface fill over it).

## Questions
1. Cap: a bubble of r_b 0.15–0.4 mm (Bo <= 0.01) at the surface. Confirm (or correct) my estimate: film cap radius
   r_c = r_b sqrt(2 Bo / 3) (~0.08 r_b), protrusion ~ r_b Bo / 6, the free surface leaving the cap rim at the film's
   slope (~2 deg), so the bubble is fully submerged, top at the level, and the dimple around it tilts the surface by
   at most a couple of degrees. Does the dimple's ring of tilted surface change the surface reflectance enough to read
   (Fresnel at the view's incidence 90 - e, +-tilt), e.g. a bright crescent on the far side? Give the luminance change
   per unit room radiance at e 22, 35 (tau 13).
2. Shape: under a flat surface, a parallel view bundle refracts once, so I believe the screen image of the bubble is
   an affine image of the bubble's orthographic projection perpendicular to the in-water ray: an ellipse, lateral r,
   axial a r, centre D r under L, with ring / core / pinpoint all squashed by the same factor along the tube axis.
   Confirm, and say whether the image's axes are exactly along / across the tube at the centre row (no shear in x').
3. Light: seen through the surface, what changes in the bubble's look? (a) Fresnel transmission at the surface,
   1 - R(90 - e), as a factor on the bubble's contrast (numbers at e 10, 22, 35); (b) the ring mirrors a cone around
   -V_w (V_w the refracted view direction, ~44 deg from the surface normal at the stand) instead of around -V: which
   side of the ring (toward the surface / the back line vs toward the front / below) is bright and which dark, given
   that rays reflected up to the surface from below at incidence > 48.6 deg are totally reflected (they mirror the
   liquid, not the room)? I want a qualitative and a rough quantitative answer: the ring's brightness on its upper vs
   lower side in screen terms, at the stand, for a clear liquid lit from above (room: ambient 0.35 + key from up).
   (c) Is "the lower part should not be quite visible" physically true in any sense beyond the squash (e.g. the lower
   part's ring dark, the image's lower part seen through more liquid, the surface's reflectance)?
4. Front glass vs open lid, and the transition: for foam at the front glass you showed the surface route is blocked
   (opens from e ~34 deg at tau 13) and the bubble is seen through the wall. For a rising bubble at depth k behind the
   front glass my 2D estimate is: the wall route sees it while its height under the level h > w tan(tau + delta_w)
   (delta_w = asin(sin delta / n_l), w the distance behind the front wall), the surface route while
   h < w tan(90 - theta_w) (theta_w the refracted angle), so between them it is seen twice (wall image just under S,
   surface image coming out of S into the lid). Check this. Then judge my cheap continuous rule (no double image): draw
   one disc, squashed along the tube by sq = 1 + (min(1, a) - 1) f about the point r/2 above the disc's drawn centre
   (so a parked bubble's drawn ellipse is exactly the image: centre L - D r, semi-axis a r, given pf as now),
   f = the share of the would-be squashed image above the front line, clamp((c + a r - S) / (2 a r), 0, 1),
   c = fx + (1 - a) r / 2. Is f a sound proxy for "seen through the surface" (vs through the wall)? Propose a better
   cheap weight if not (per bubble, a few dozen flops).
5. Presentation: the drawn lid is k_p x the physical one (fade / gain). Should the squash a follow it (e.g.
   a_draw = 1 + (a - 1) k_p or a stays physical)? And e -> 0 (a -> 0, R -> 1): what should the drawn foam do?
6. Anything else at 3–8 px that would make foam at the meniscus read right (e.g. the dark core tint, the pinpoint:
   the key's reflection off the bubble seen through the surface at incidence ~44 deg in water — where on the ellipse,
   how strong vs today's fizzBlick calibration at the stand's 77 deg between light and view)?

## Constraints
ESP32-S3, float32. Per bubble a few dozen flops, at most ~2 sqrt and 1 division, no exp/pow/trig per bubble; per frame
anything; tables built when params change are fine. Give numbers at the stand (e 22, tau 13) and at e 35, tau 13, and
e 10, tau 13, for r_b = 3 px where px matter.
