# Model request 3 (read-only): the meniscus light as the lid shrinks; the across size seen through the surface

Branch fizz-light at ba8bb51. Background: docs/lid-fill/model.md (all sections from "The lid through the thick glass"
on), astra-model2.md, astra-review6.md, astra-review7.md. The user's latest board photo: docs/lid-fill/photo-board-2026-11-29b.png.

User (2026-11-29): "1. When the meniscus gets smaller through tilt, the blick should also become less strong (I think at
least; model). 2. The duplication of part of the background looks nice, but the part visible through the meniscus itself
stays close to air size I think; it should be in-between, closer to the liquid size."

## 1. The light as the drawn lid shrinks
How the drawn lid's size changes with the stand tilt tau (sim/src/render.ts lidSlope / lidFade / lidAngles; the rows
lidRowsBuild): T_geo = tan tau + tan(e - tau) (delta = e - tau, at most 75 deg), times the presentation fade lidFade =
back x fwd: back = 1 - smoothstep(lo, lo + 30 deg, tau), lo = min(e - 5 deg, 15 deg); fwd = 1 + 0.2 smoothstep(0, 30 deg,
-tau). The drawn rows are the keyed pose's thick-glass rows times lidFade. So tilted back past ~e - 5 deg the lid is
faded to a line; forward it grows to 1.2x. The light today (render.ts lid(): ab = a x blickK x lidGlossRow(row, u) x
coverage): blickK = max(blickRow(ry), surfaceBlick x 0.5 x min(1, (b/r)^4)) x min(1, lightK) x (1 - pull); glR = ramp(rho
cos theta; sin 8 .. sin 30 deg) x clamp((|y| - z) / rho, 0, 1) at the dish point (a slope weight, view-independent).
Per pixel nothing depends on the lid's size, so a lid faded to a sliver keeps its full-strength light on it.
Questions: what does the physics say the light (a key light overhead + a lit room) does as the view of the level surface
gets more grazing (or, in the renderer's terms, as the drawn lid's aspect k T_geo shrinks, k = lidFade)? (a) the key's
specular: the half-vector between the overhead light and the eye needs a dish tilt phi* = 45 deg - alpha / 2 (alpha the
eye's elevation over the level surface); with the dish's tilts 0 .. 90 deg - theta, when does the key's highlight leave
the dish, and how fast does it fade (a lamp of finite size)? (b) the room's reflection: Fresnel rises toward grazing,
but the reflected direction drops toward the horizon (a dimmer part of a room). (c) Is "light x a function of the drawn
aspect" (e.g. of sin alpha_eff = k T_geo, or of k alone) a defensible cheap law; give one (per frame scalar, or a per-row
factor), with numbers at e 22 for tau -30 / 0 / 13 / 20 / 30 / 40 deg, theta 50 and 64. Also whether the side term
(0.5 (b/r)^4) should follow the same law.

## 2. The across size of a mark seen through the surface
Your review 6 trace: across magnification through the surface 0.70 / 0.76 / 0.80 / 0.82 (u .25 / .5 / .75 / .9) against
the dry cylinder's 0.808 and the wet's 1.814; the renderer now weighs a lid row 26/256 of a wet row in the column's
share. The user expects "in between, closer to the liquid size". Check once more, with the user's board look (glassWall
6.5, tubeHeight 51 -> bore r 18.5, Ro 25, contactAngle 50, liquidIor 1.333, e 22, tau 13) and the renderer's own dry
/ wet warps (markWarp with digitDryLens / bottomLens of docs/lid-fill/board-look-5.json): is the image through the
surface really about the dry width? Is there any visible region of the lid (near the walls, the steep meniscus, the
front band where the eye looks through the front glass AND then the surface) where the across size is closer to the
wet one? Give the across magnification (relative to dry and to wet) along u on the centre row and at b / r = 0.5 and
0.8, and say what weight (0..1 toward wet) the renderer's share would need to match it, per region if it differs.

## Deliver
File-ready markdown, terse, numbers over prose; closed forms the renderer can use (float32, per frame or per row).
