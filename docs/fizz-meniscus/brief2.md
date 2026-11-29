# Brief 2 for Astra: foam "cut" by the surface, seen through the wall (2026-11-29)

Read-only. Scripts under /tmp only. Deliver file-ready markdown, numbers over prose. Context: your
docs/fizz-meniscus/astra-model.md and what was built from it, docs/fizz-meniscus/model.md (commit d438da4).

## The user's remark (after d438da4)
"Even if they are seen just through the wall, when they sit on the surface, they are 'cut' by it, and it doesn't depend
on the viewing angle, it's just how air behaves when pushing liquid to shape a bubble on the surface." Bubbles still
under the surface (rising): as now, round. So the claim is about parked foam at the front glass, seen through the wall,
which d438da4 left round ("its wall image, physically placed").

## Scale (the board's look, docs/lid-fill/board-look-7.json)
- Tube 8 mm across = tubeHeight 51 design px: 0.157 mm/px. Foam radius r = fizzSize / 2 x (1 +- fizzSizeVar) =
  3.25 px x (0.5..1.5) = 1.6..4.9 px = 0.26..0.77 mm. Water-like (n 4/3, contactAngle 50 deg on the glass).
- viewElevation 19 deg, stand tau 13 deg (delta = 6 deg), lid on; vertical tube, liquid below, the lid (surface seen
  from above) drawn between the front contact line S and the back line.
- Bo = (r / 2.7 mm)^2 = 0.009..0.08 for water; the capillary length of an oilier liquid ~1.8 mm gives up to 0.18.

## Questions
1. Cut: for r 0.26..0.77 mm, the shape of a bubble parked at the free surface: film cap radius, protrusion above the
   far-field level, the submerged part's flattening at the top. Is the user's "cut" (a flat top at the level, the bubble
   not round above it) visible at 1.6..4.9 px, and how wide is the flat (chord per r)? Same for a bubble in a monolayer
   raft (neighbours on all sides; rafts push bubbles up, do they protrude more?) and one pressed against the front
   glass inside the glass meniscus (contact angle 50 deg: the liquid climbs the glass above the level).
2. Where the wall image sits: read the code (sim/src/render.ts settleFoam / settleFoamV, fizzEndK32, the endpoint rule,
   P = r pf, lidLaw.ts lidFoamPf; step 5 drawing) and give, for front-glass foam (k 0) at the board's look, the drawn
   disc's span along the tube relative to the drawn front line S, and the true wall image's span (sphere hanging under
   the level at the glass, seen through the front wall at delta 6 deg, the glass meniscus in between). Your earlier
   note said front foam is placed "within 0.02 r" of its wall image; on the board the front foam discs straddle the
   lid's lower boundary by about half (picture: the round rings poke well up into the lid). Reconcile: which line is
   the lid's lower boundary on screen vs S, and how much of the drawn disc is above it.
3. The drawing rule. What should a parked bubble seen through the wall look like at this size: (a) round, its top at
   S (just moved down)? (b) round below a chord at S, nothing above (a flat cut)? (c) round below, the waterline's back
   half (an ellipse arc of height rho_w sin e) above, as the surface route would show it? (d) other? Say which is
   physical, and what the parts above S are seen through (the glass meniscus band, the lid). Include a continuous
   rule between front-glass foam (k 0) and foam out on the lid (k > 0, already drawn as the surface image, the
   squashed ellipse centred D r under its level line), so a bubble sliding back from the glass does not pop.
4. Anything about light at the cut (the waterline as a bright or dark line through the wall, the glass meniscus' veil
   over the top of the bubble) that reads at 1-2 px.

Keep it to what reads at 3-10 px bubbles. Formulas the implementer can build in float32 per frame / per bubble.

## Addendum (the user's decision, after your run started)
The user showed a photo of cm-sized bubbles floating as domes (cut flat at the waterline, bright ring there, the part
under the water barely visible) and decided: bend physics for the look, size-dependent: the biggest of our bubbles push
above the surface, the small ones hang under (all big -> all domes, all small -> none; fizzSizeVar spreads them).
So I need, beyond questions 1-4:
5. The floating bubble's shape as a function of Bo over the whole range (Bo 0.01 .. ~10): protrusion of the cap above
   the far-field level, the waterline radius, the submerged depth, per r; a float32 closed form or a small fit (error
   < 0.02 r) a per-frame / per-bubble code can evaluate. The look will use an exaggerated Bo_eff = Bo x G (G an
   artistic gain, one param; physics at G 1; capLength is the look's param in mm, 5.4 on the board, so do not rely on
   it being water's 2.7).
6. What the desk view shows of such a bubble through the wall at the front glass and out on the lid (dome above the
   level in air: its silhouette, the film's look — thin, mostly transparent, a reflection; the waterline ring; the
   submerged part through the wall vs through the surface), in drawable terms for 3-10 px: outline pieces, their
   contrast weights, where the bright waterline ring sits. Keep the continuity with today's surface image
   (d438da4) at Bo_eff -> 0.
