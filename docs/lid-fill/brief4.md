# Model request 4 (read-only): the lid's ends near the walls

Branch fizz-light at ba8bb51; background docs/lid-fill/model.md (from "The lid through the thick glass" on),
astra-model2.md (your thick-cylinder closed forms), the user's photos docs/lid-fill/photo-board-2026-11-29b.png and
photo-vial-2026-11-29.png.

User (2026-11-29): "the ends should not be a perfect oval / lens of the back size, but slightly warp towards almost
meeting the front ends (model)".

What is drawn now (stand: e 22, tau 13, bore r 18.5, Ro 25, glassWall 6.5, contactAngle 50, n_l 1.333, n_g 1.5):
- rows inside the bore (|b| <= r): the lid between the front contact line s_F(b) and the back one s_B(b) (your closed
  forms; they meet at |b| = r about 4 px under the ring's height): a lens whose tips close at the bore's edge.
- rows past the bore (r < |b| <= b_L, the liquid's reach): no lid; the body's top edge is s_F(b) carried outward, rising
  to ~0.6 px under the ring at b_L (the "front ends"); above it the dry wall band. Your astra-model2: "between s_F and
  the ring height: generally reflected wall-band imagery (total internal reflection at the dry wall), not a directly
  viewed surface extension".
My reading of the user: the back contour should not close in a lens tip at the bore's edge; near the walls it should
bend toward the front line's outer ends (at b_L), almost meeting them — the meniscus' outline carrying on round the
side walls, as in the vial photo.

Questions:
1. In the rows r < |b| <= b_glass, what does the eye see between the front line s_F(b) and the ring height: trace the
   ray after its total reflection at the dry inner wall; does it reach the free surface / the meniscus (from above,
   i.e. a mirrored view of the lid and its back contact line), and where on screen does the mirrored back contact line
   appear as a function of b (closed form or a cheap fit, float32-friendly)? Does it run from the lens tip toward the
   front line's outer end, i.e. "almost meeting the front ends"? Numbers at the stand pose for b / r = 1.0, 1.05, 1.1,
   1.15, 1.2, b_L / r, and at tau 0 / 30.
2. Inside the bore near the edge (b / r 0.85 .. 1): does the meniscus' rise at the side wall (h_m = r cos theta /
   (1 + sin theta), 6.8 px at theta 50) change the visible outline (the dish's silhouette / the contact line's image)
   so the tips are not a lens: e.g. does the lid's visible back edge near the wall follow the meniscus up, or the
   front edge? Give the visible region's outline (top and bottom) per row near the edge.
3. What should be drawn there, cheaply: (a) the lid's region extended past the bore between s_F and the mirrored back
   line (fill, light, faint rim as the lid's own), (b) only a faint contour + light, (c) something else; and what weight
   (a mirror's reflectance at TIR is 1; the image passes the meniscus and the glass twice: transmission).
Deliver file-ready markdown, terse, numbers over prose, closed forms usable per row (built with the rows when the pose
key changes).
