# Foam at the meniscus, seen from the desk view (2026-11-29)

Request: "Shading of the fizz when it reaches the meniscus, and maybe even the shape of individual fizz — I assume when
looking from above (our desk view elevation) the lower part should not be quite visible."
Brief to Astra: brief.md; her answer (verdicts, derivations, numbers): astra-model.md. This is what is built.
Sim: sim/src/render.ts step 5 (fizzLidF32, fizzLidSqQ, the surface image block), sim/src/lidLaw.ts lidFoam; firmware:
render.cpp planBubble / planBubbleLit / discOf / discRowT (DiscRow sq, sx), fizzLidF / fizzLidSqQ, lid_law.h lidFoam.

## Model (Astra, checked; centre row, flat surface, orthographic)
- The film cap of a Bo <= 0.01 bubble is sub-pixel (footprint 0.07 r, 0.7 px at r 3; 0.01 px above its rim): the
  bubble is a sphere hanging under the level. The dimple around it changes the surface's reflectance by at most ~0.04
  of the room over a sub-pixel ring: no bright ring is drawn.
- Through the surface the bubble images as an affine squash of itself: lateral r, axial a r, centre D r under the level
  line at its depth (stand e 22: a 0.528, D 0.455). Ring, core and pinpoint squash with it (the 1 px ring thins to
  ~0.5 px at the poles: coverage, not a restored rim). Today's round disc hung 2.1 px (r 3) below the image: that is the
  "lower part". Nothing else hides it: Fresnel transmission is uniform over the bundle; absorption differs top to
  bottom only in a murky liquid.
- The surface keeps 1 - R(90 - e) of the image's contrast (e 10 / 22 / 35: 0.65 / 0.89 / 0.96); 0 at grazing.
- The ring of a bubble seen through the flat surface cannot see the overhead room through that surface (every ring ray
  reaching it is totally reflected: i_min = 2 theta_c - theta_w > theta_c). So no lit side toward the key there.
- The pinpoint of an overhead key, seen along the refracted view: sin(theta_w / 2) r from the image centre toward the
  back line (0.375 r at the stand, before the squash), weight F(theta_w / 2) / F_ref x 48 / 49 = 0.454 of fizzBlick's
  calibration (before the surface transmission and absorption).
- Front glass vs open lid: a bubble near the front glass is seen through the wall (round, just under the front line;
  today's placement of front foam is that image within 0.02 r); one out on the lid only through the surface. In between
  both routes can see it at once (the aquarium double image, centres up to a bubble diameter or more apart).

## Drawing rule
Per bubble of a vertical body under the lid (time edge), sF = the share of its drawn disc above its row's front line S:
the circular-segment area C(q) ~ 1/2 + 2q/pi + (1/2 - 2/pi) q^3, q = (x - S) / r (Astra's cubic, error <= 0.009).
sF 0 (every bubble whose disc lies below S, every bubble without a lid): the old path, byte for byte.
- Shape: squash along the tube sq = 1 + (min(1, a) - 1) sF (kept to 1/16384), about the point r / 2 above the drawn
  centre: a parked bubble's ellipse is exactly the image (centre L - D r, semi-axis a r) with today's pf; a rising one
  flattens continuously as it crosses the front line. Both fizzPhys 0 and > 0 (it is geometry).
- Contrast: coverage x (1 - sF R) (the surface's reflectance; the lid's layers under it show through). Both looks.
- fizzPhys > 0 only (light): the ring's thick side x (1 - sF) (no lit side through the surface); the pinpoint's place
  lerps by sF to hz r toward the back line (across 0) and its weight to wb x the view path's transmission.
- The stepper, the park position (pf), the endpoint clamp and the support bounds are unchanged: the drawn ellipse stays
  inside the disc they assume (a <= 1 is clamped there).
Per frame (lidFoam, float32, both sides bit for bit): a, R, hz, wb with pf. Per surface bubble: the cubic, one division
for q, one for 1 / sq (only when sF > 0); no sqrt, no trig.

## Taste calls (simple over rich)
- The weight is the drawn disc's area above the front line, not Astra's two-route weight (each route's visible image
  area, from the bubble's physical depth h and wall distance w): the stepper's x is not a physical depth (it carries
  the image placement), and her blended position would move a deep rising bubble toward a surface image where nothing
  is drawn. The drawn chart's own rule: "above the front line is seen through the surface".
- No double image (a wall image under the front line and a surface image above it at once): physically right, but two
  sprites per bubble near the surface, twice the plans; left for a look decision.
- Front-glass foam stays round and hangs where it hangs: that is its wall image, physically placed. The user's "lower
  part" reads only for foam out on the lid.
- The lid's presentation fade (k_p) does not scale a (Astra: a_draw = 1 + (a - 1) k_p has no optical meaning); at a
  faded lid the foam sits on the front line and flattens little (sF ~ 0.1).
- No meniscus ring around a floating bubble (sub-pixel, <= 4 % of the room).

## Firmware
- A bubble with sF > 0 is drawn analytically (discRowT; DiscRow sq / sx: dx in the bubble's frame, its spans x sq), its
  BubblePlan::qt holding the squash (cls -1), b.pop x (1 - sF R); masks stay for round bubbles.
- FizzLook: lfSq, lfRefl, lfHz, lfWb (drawTube, with Tube::lid; the Tube struct unchanged).
- Costs: see the report (IRAM +1000 B: planBubble +420, planBubbleLit +324, the band lambda +209 as layout noise with
  its callee set unchanged). Surface foam now pays the analytic per-pixel path instead of the masks.

## Checks
- check_lid_law.py: lidFoam's pf, a, R, hz, wb bit for bit sim vs native on the pose grid, pinned to Astra's stand values.
- test_compare_device.py: a foam scene (46 bubbles placed under both tubes' lids: parked at four depths, rising
  across the front line, one popping), sim replay vs native (analytic) within 12/255 at the fixture's fizzPhys and 1;
  control: native -DFIZZ_MENISCUS_OFF must differ (it does by ~850 px).

# Floating foam: size-dependent domes (fizzFloat, 2026-11-29)

Request: foam sitting on the surface is "cut" by it, whatever the view; bubbles still under stay round. The user bent
physics for the look: the bigger bubbles float as domes (soap-film-on-water photo), the small ones hang under.
Briefs: brief2.md (Astra), brief-impl2.md (implementation, binding); Astra: astra-model2.md (true-scale cap is
sub-pixel; S vs U: the lid's visible lower edge is the underside band U = S - 2.4 px, not the waterline; front foam
sits ~0.5 r higher than its physical wall image), astra-model3.md (shape fit in Bo, pieces, pf(b)).

- `fizzFloat` = G: b = G (r_mm / capLength)^2, r_mm = r DESIGN_MM_PER_PX / PX_SCALE_FIZZ, b <= 10. G 0 = d438da4
  byte for byte. Board look: G ~800 gives Astra's intended domes (her G 220 table assumed 0.157 mm/px).
- Shape per size class: Astra's Chebyshev fit (H, rho, d, R_f, m) + her b < 0.01 continuation -> F, eta, v, C, the look
  weight q = smoothstep(F / 0.5); rebuilt when G, fizzSize, fizzSizeVar or capLength change.
- Stepper: pf(b) = (1 + v_s) / 2 + D C per class (b 0: lidFoamPf) in catch, settle and the endpoint rules.
- Drawing: act = smoothstep(clamp((1 - |f.x - x_target| / r) 1.1)) for parked foam (0 rising), b_draw = b act.
  Pieces anchored on today's disc pivot (= Astra's c_s / L_a at sF 1; without a lid the waterline is today's disc top):
  cavity (ellipsoid surrogate, wall/surface by d438da4's sF, contrast x (1 - 0.9 q)); waterline ring (dry-air ellipse,
  near 0.70 q / far 0.35 q, light colour; a capsule below ~1 px minor axis); dome (outline FIZZ_DOME_OUTLINE 0.85 q (0.60, then the user: "a little darker"); colour x (1 - fizzDomeDark), band width fizzDomeWidth 1..2 px (params v38; width adds no per-pixel work)
  in the rim colour — taste: the film's grazing reflection is its silhouette; 0.12 vanished on the cream lid — film
  0.025 q, highlight 0.30 q). One write per pixel. Firmware: planDome / DomePlan (PSRAM, per tube) / domeRowT (flash).
- Astra review (d438da4..f102c80): masks handoff over b_draw 0..0.02, the cavity's own closing disc (K_e), act from the stepper's capture boundary with act = smoothstep(t)^2 (capture jump 0.28 -> 0.08 at 0.02 s), no per-pixel division/root left — fixed.
- Stand-in review (Opus; Astra out of credits): M1 waterline blob at b -> 0 and doubled edge-on ring, M2 side-chart
  waterline drift, M3 per-frame shape fit (deadband), M4 per-pixel divisions — all fixed; act -> 0 check added.
- Board check (user): the lower contour a little more (cavity fade FIZZ_CAVITY_FADE 0.8, was 0.9); the front rim breaks
  under front foam (physically: a bubble at the glass keeps the liquid off it, the contact line wraps around it): per row
  g = max over parked domes (q x pop fade x closeness of the waterline ellipse to S over 1 px x row coverage rho r + 0.5);
  the front rim stroke and the underside band x (1 - g). G 0 byte-identical.
