**Verdict: (d). A parked bubble has a shallow film cap, but the board’s large apparent overlap is primarily a placement and meniscus-image issue. Cutting the current disc at the visible lower edge would confuse three different boundaries.**

| Boundary | Meaning |
|---|---|
| Bubble’s film rim | Where its submerged cavity joins its thin cap; generally above the undisturbed liquid level |
| `S` | Drawn front-glass contact line; lower boundary of the lid’s **upper face** |
| `U` | Lower boundary of the meniscus image seen through the wet front wall; **below `S`** |

At the board pose, centre row: **`U = S − 2.419 px`**. A disc can overlap that lower strip substantially without protruding above the front contact line.

All screen coordinates below increase along the tube toward the back contact line. Numbers use `d438da4`, `board-look-7.json`, \(e=19^\circ,\tau=13^\circ,\delta=6^\circ,n=4/3\), and an unclipped, stationary lid. Across-tube lens magnification is excluded from the optical comparisons.

**1. Physical shape: how much is actually “cut”?**

For an isolated, long-lived surface bubble, distinguish cavity radius \(r\), film curvature radius \(R_f\), and film footprint radius \(\rho_c\).

To leading order at small \(Bo=r^2/\ell_c^2\),

\[
\frac{4\gamma}{R_f}\simeq\frac{2\gamma}{r}
\quad\Rightarrow\quad R_f\simeq2r,
\]

\[
\boxed{\frac{\rho_c}{r}\simeq\sqrt{\frac{4Bo}{3}}},
\qquad
\boxed{\frac{h_f}{r}\simeq\frac{Bo}{3}}.
\]

Here \(h_f\) is the cap height **above its own rim**, not above the distant liquid level. These are the small-bubble asymptotes, with the length normalization converted to the brief’s \(r\). [Yeom, floating-bubble shape calculations](https://www.mdpi.com/2076-3417/12/4/1804).

An isolated-bubble estimate for the surrounding surface’s rise at the rim is

\[
\frac{\eta_c}{r}\simeq
\frac{2Bo}{3}
\left[\ln\frac{2\ell_c}{\rho_c}-\gamma_E\right],
\qquad
z_{\rm apex}\simeq\eta_c+h_f.
\]

The following are calculations from these leading-order formulas, not exact finite-\(Bo\) solutions:

| \(r\), mm | \(r\), px | \(Bo\) | \(R_f\), mm | Cap width \(2\rho_c/r\) | Cap width, px | Cap height above rim, px | Apex above distant level, px |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 0.26 | 1.66 | 0.0093 | 0.52 | 0.222 | 0.37 | 0.005 | 0.053 |
| 0.51 | 3.25 | 0.0357 | 1.02 | 0.436 | 1.42 | 0.039 | 0.294 |
| 0.77 | 4.91 | 0.0813 | 1.54 | 0.659 | 3.23 | 0.133 | 0.793 |
| 0.77, \(\ell_c=1.8\) mm | 4.91 | 0.1830 | ≈1.54 | ≈0.988 | ≈4.85 | ≈0.299 | ≈1.300 |

The last row is an order-of-magnitude extrapolation; \(Bo=0.18\) is not an asymptotically small value.

The spherical cavity’s missing top, measured above the film-rim plane, is approximately

\[
d_{\rm removed}
=r-\sqrt{r^2-\rho_c^2}
\simeq\frac{2Bo}{3}r.
\]

For the three water cases this is **0.010, 0.078, 0.274 px**. The film replaces that portion with a shallower cap; it does not leave an open, flat hole.

Consequences at this resolution:

- **The user is right about a physical change of curvature.** The cap is flatter than the cavity.
- **It is not a hemisphere chopped at the distant liquid level.**
- At the largest requested water bubble, a roughly **3 px-wide flattening** can influence antialiasing, but its vertical departure from a sphere is only a fraction of a pixel.
- A horizontal section at the distant level is wider than the film footprint. It is not another physical edge and should not receive a drawn chord.

There is also a scale correction in the code. `fizzV32` samples

\[
v_j=0.5+\frac{j+0.5}{12},
\qquad
r_j=3.25[1+0.5(v_j-1)].
\]

Thus ordinary generated bubbles in this preset have **\(r=2.505\ldots3.995\) px**, or **0.393–0.627 mm**, rather than 1.6–4.9 px. Their estimated water-cap widths are **0.84–2.14 px**, heights above the rim **0.018–0.072 px**, and apex elevations **0.15–0.49 px**. The wider requested range remains useful as a conservative envelope.

**A monolayer raft**

Neighbours can raise a bubble relative to the distant bath by raising its surrounding meniscus. They do not impose a universal “half above water” shape. This mechanism is capillary interaction through the deformed surface. [Vella and Mahadevan, *The Cheerios effect*](https://softmath.seas.harvard.edu/wp-content/uploads/2019/10/2005-13.pdf).

For an illustrative weak-deformation cluster of six equal neighbours at centre distance \(2r\), linear superposition gives

\[
\boxed{\frac{\Delta\eta_6}{r}
\simeq4Bo\,K_0(2\sqrt{Bo})}.
\]

| Water bubble radius | Additional elevation from six neighbours | Isolated apex + that elevation |
|---:|---:|---:|
| 0.26 mm | 0.11 px | 0.16 px |
| 0.51 mm | 0.54 px | 0.83 px |
| 0.77 mm | 1.31 px | 2.10 px |

These are **cluster estimates**, not a rule for arbitrary packed foam. The superposition approach assumes small deformations; raft extent, compression, drainage and liquid fraction matter. [Floating-bubble interaction model, §4.2](https://www.cambridge.org/core/journals/journal-of-fluid-mechanics/article/direct-numerical-simulations-of-noncoalescing-floating-bubbles-geometry-and-selforganisation/B381687A66B8F340AF390C49216B41B2).

More elevation above the distant bath does **not** imply the same increase in cap height above the local rim. Do not derive a new cut depth merely from neighbour count.

**At wet front glass**

The bubble climbs the glass meniscus and sits beneath an inclined local surface. Its film junction is tilted and potentially asymmetric. The free-surface contact angle of \(50^\circ\) does not, by itself, specify a bubble pinned directly to glass: that additionally requires its attachment/wetting conditions.

For the renderer’s existing dish,

\[
R=\frac{51-1}{2}-6=19\ {\rm px},
\]

\[
A_m=\frac{R}{\cos50^\circ}=29.56\ {\rm px},
\qquad
h_m=R\tan20^\circ=6.915\ {\rm px}.
\]

This is the **renderer’s spherical-cap meniscus**, not a gravity-resolved equilibrium profile. Its rise and slope must nevertheless be included when claiming that a bubble is physically placed within that rendered meniscus.

A film rim there is not generally a horizontal chord at `S`. In particular, its orientation can put the small cap behind the cavity’s wall-view silhouette.

**2. What the code draws, and where it really sits**

The two coefficients called “front” must not be interchanged:

| Code path | Coefficient |
|---|---|
| `fizzEndK32`, ordinary surface band | \(1\) at front glass, fading inward |
| `fizzLidK32`, active time-edge lid | \(k=(z_R-z)/(2z_R)\), nominally \(0\) at the front wall |

The active lid uses the second rule. A contained sphere touching the glass has its **centre** one radius inside it. At the centre row,

\[
\boxed{k_{\rm touching}=\frac{r}{2R}},
\]

not zero. A finite sphere with its centre at literal `k = 0` would intersect the wall.

`settleFoamV` uses the endpoint support

\[
x_0=\min_y\left[S(y)+kB(y)+r\,p_f-h(y)\right].
\]

On a locally flat row this becomes

\[
\boxed{x_0=S+kB+(p_f-1)r}.
\]

The landscape `settleFoam` rule is not the active rule for this vertical board look.

The compiled float32 lid law gives:

| Quantity | Value |
|---|---:|
| \(p_f\) | 0.327320 |
| Surface axial semiaxis factor \(a\) | 0.464297 |
| Surface centre-depth factor \(D\) | 0.404829 |
| Surface reflectance | 0.146165 |
| Centre-row lid width \(B\) | 12.766423 px |
| Meniscus underside height \(S-U\) | 2.419235 px |
| Presentation gain/fade | 1 |

Step 5 then applies

\[
q=\frac{x_0-S}{r},\qquad
f=C_{\rm cubic}(q),
\]

\[
s_q=1+(a-1)f,\qquad
c_{\rm draw}=x_0+\frac{1-s_q}{2}r,
\]

with `sq` quantized to \(1/16384\).

Therefore even literal `k = 0` is **not exactly round**:

| Case | \(q\) before squash | \(f\) | \(s_q\) | Final span relative to `S`, in \(r\) |
|---|---:|---:|---:|---:|
| Literal `k = 0` | −0.672680 | 0.113344 | 0.939270 | **[−1.581585, +0.296955]** |
| Centre of a front-touching sphere | −0.336721 | 0.290852 | 0.844177 | **[−1.102987, +0.585367]** |

For \(r=3.25\) px:

| Case | Final span relative to `S`, px | Height above `S` | Area above `S` | Height above `U` | Area above `U` |
|---|---:|---:|---:|---:|---:|
| Literal `k = 0` | **[−5.140, +0.965]** | 15.8% | 10.1% | **55.4%** | **56.9%** |
| Front-touching centre | **[−3.585, +1.902]** | 34.7% | 30.8% | **78.8%** | **84.5%** |

These are geometric silhouette fractions, before pixel coverage and lighting.

**Which lower boundary is visible?**

The code draws:

- Upper lid face: principally `S` to `S + B`.
- Meniscus underside: `U` to `S`, through `lidUnder`.
- Soft overlap of the upper-face fill: down to `S − 1 px`, because `edgeSoft = 2.4` rounds to a 2 px ramp.

Thus the combined visible feature can begin at **`U`, 2.419 px below `S`**. The reported “about half” overlap is consistent with the nominal literal-`k = 0` disc measured against that boundary. It is not evidence that half of that disc lies above `S`.

The underside width also varies across the tube:

| Offset from centre row, px | \(S-U\), px |
|---:|---:|
| 0 | 2.419 |
| 10 | 1.896 |
| 15 | 1.257 |
| 19 | 0.611 |

**The wall image under the earlier flat-surface approximation**

Let \(w\) be tube-depth distance behind the front wall and \(h\) normal depth below a flat level plane. Then

\[
\delta_w=\arcsin\frac{\sin\delta}{n}=4.49639^\circ,
\]

\[
b_w=\sin\tau+\cos\tau\tan\delta_w=0.301574,
\qquad
a_w=\sec\delta_w=1.003087,
\]

\[
\boxed{c_w-S=\frac{b_ww-h}{\cos\tau}}.
\]

For \(w=h=r\),

\[
c_w-S=-0.716798r,
\]

giving the **unrestricted mathematical ellipse**

\[
[S-1.719885r,\ S+0.286290r].
\]

But its portion above `S` is not a direct wet-wall image: the front wall is dry there. In the flat-interface model the wall component is cropped at `S`; any image above it belongs to another optical route.

That optical crop has chord width **\(1.399r\)**. This is quite different from the physical film footprint, **\(0.22\ldots0.66r\)** across the requested water range.

**The wall image inside the actual drawn meniscus**

A useful, well-defined comparison is a sphere tangent beneath the renderer’s dish and tangent to the front wall, before adding its small film deformation.

In tube coordinates,

\[
g(z)=A_m-\sqrt{A_m^2-z^2}-z\tan\tau.
\]

Set \(z_c=R-r\). Solve the scalar tangency condition

\[
z_c=z_t+
r\frac{g'(z_t)}{\sqrt{1+g'(z_t)^2}},
\]

then

\[
x_c=g(z_t)-\frac{r}{\sqrt{1+g'(z_t)^2}},
\]

\[
\boxed{c_w-S=x_c-g(R)+r\tan\delta_w}.
\]

| \(r\), px | Wall-image span relative to `S`, px | Top above `U`, px |
|---:|---:|---:|
| 1.625 | **[−4.195, −0.935]** | 1.484 |
| 3.250 | **[−8.088, −1.568]** | 0.851 |
| 4.875 | **[−11.769, −1.989]** | 0.430 |

Direct centre-plane ray checks confirm these front bubbles are encountered before the meniscus; their wall silhouettes remain visible. No direct upper-surface image appeared for these front-touching spheres.

These are **tangent-sphere results within the drawn dish**, not an exact solution for a deformable bubble, raft and glass together. They nevertheless show why the flat-plane placement argument does not establish the board’s physical placement.

**Correction to “within \(0.02r\)”**

That statement compared the **unsquashed literal-`k = 0` centre** with a **flat-interface** wall-image centre at \(e=22^\circ\). Their difference there is \(0.0134r\).

At the requested \(e=19^\circ\):

- Unsquashed literal-`k = 0` centre error: **\(0.0441r\)**.
- After step 5: **\(0.0745r\)**.
- Actual front-touching centre after step 5: **\(0.4580r\)** against that same flat-interface reference.
- Including the drawn wetting meniscus changes the reference substantially again.

**The earlier physical-placement claim should be withdrawn for this board look.**

**3. Drawing rule**

| Option | Assessment |
|---|---|
| **(a) Round, top at `S`** | A reasonable simple appearance convention. It is not the computed position inside this meniscus. |
| **(b) Round below a chord at `S`, nothing above** | Correct for the **wall-route component** when its optical domain ends at `S`. Not a universal physical truncation of the bubble. |
| **(c) Round below plus an upper waterline ellipse arc** | Only justified by a separately projected, visible film rim. Do not attach an arc derived from the full bubble radius to the wall image. |
| **(d) Near-round cavity, shallow cap, route-dependent visibility** | **Physical choice.** At this size, omit the cap’s resolved height and retain its coverage only if useful. |

For a horizontal film-rim circle viewed through air, its projected half-height is \(\rho_c\sin e\). At \(e=19^\circ\), the three water cases give **0.060, 0.231, 0.526 px**. These are not full-radius semicircles. Near the glass, use the local rim orientation and viewing route instead.

The regions mean:

| Screen region | What the view can encounter |
|---|---|
| Below `U` | Wet wall and liquid; direct bubble image where unobstructed |
| Between `U` and `S` | Wet wall, then either the nearby bubble **or** the meniscus underside |
| Above `S` | Dry front wall, bore air, then the upper surface or an exposed film |

**The underside strip is not an opaque curtain over every bubble.** A front bubble can lie in front of the reflecting meniscus and cover its background image. A deeper bubble can be hidden when the meniscus is encountered first.

**Continuous physical transition**

Use the same continuous physical bubble position for both routes. Do not switch on `k == 0`, or assume every positive `k` means “surface image”.

In the flat-surface approximation already used for the lid ellipse, precompute

\[
T=\tan\tau+\tan\delta,
\qquad
A=\sin\tau+\cos\tau\tan\theta_w,
\qquad
\sin\theta_w=\frac{\cos e}{n}.
\]

Then

\[
c_s=S+T(w-Ah),\qquad r_s=ar,
\]

\[
c_w=S+\frac{b_ww-h}{\cos\tau},\qquad r_w=a_wr.
\]

For parked \(h=r\), \(c_s=L-Dr\), recovering the existing surface target.

Draw the wall contribution in its wet-wall domain and the surface contribution in its surface domain, with pixel-integrated coverage. As the bubble moves, both supports change continuously; neither route needs a discrete appearance event.

For the curved meniscus, additionally reject a wall ray when the meniscus is reached before the bubble. The elementary first-hit calculation is

\[
q=O-C,\qquad
\Delta=(q\cdot v)^2-(q\cdot q-r^2),
\]

\[
t_b=-q\cdot v-\sqrt{\Delta}.
\]

The direct bubble contribution exists when \(\Delta\ge0\), \(t_b\ge0\), and

\[
\boxed{t_b<t_{\rm meniscus}}.
\]

Surface-route rays start at their first visible surface intersection and refract according to its local normal. This also explains why a curved-meniscus image need not remain an exact affine ellipse. [Snell, Fresnel and total-reflection relations](https://www.pbr-book.org/4ed/Reflection_Models/Specular_Reflection_and_Transmission).

The dish intersections and refracted directions can be tabulated with the existing pose-dependent lid samples. Use fixed-capacity storage allocated statically or at boot.

**If one sprite must be retained**

Use an explicitly approximate blend of the two visible images:

\[
W_w=a_wF_w,\qquad W_s=aF_s,\qquad
\beta=\frac{W_s}{W_w+W_s},
\]

\[
\boxed{c=(1-\beta)c_w+\beta c_s},
\qquad
\boxed{r_x=[(1-\beta)a_w+\beta a]r}.
\]

For flat-interface masks,

\[
F_w=C\!\left(\frac{S-c_w}{a_wr}\right),\qquad
F_s=C\!\left(\frac{c_s-S}{ar}\right),
\]

using the existing inexpensive cubic

\[
C(q)\approx
\frac12+\frac2\pi q+
\left(\frac12-\frac2\pi\right)q^3,
\]

clamped to 0/1 outside \([-1,1]\). Its maximum fraction error is about 0.009.

For this strongly wetting meniscus, route coverage must account for the curved surface’s first-hit visibility; substituting the flat fractions is an appearance approximation. In particular, the front tangent-sphere example has **no visible surface contribution**, whereas the flat model assigns one.

This blend:

- Ends at the wall image when only that route is visible.
- Ends at the existing \(L-Dr,\ ar\) surface ellipse when only the surface route remains.
- Changes continuously while sliding.
- Cannot reproduce two separated physical images.

Do not renormalize a vanishing total contribution into a bright sprite. Blend lighting with geometry, and retain coverage/transmission loss.

Keep rising bubbles round as requested. Correct the endpoint used by catch/settle together with parked placement; let the existing bounded following motion approach it. Any parked-only optical activation should ease continuously rather than reset the rendered pose when `life` changes.

**4. What light at the cut can read at 1–2 px**

| Feature | Treatment |
|---|---|
| Film-rim brightness | Optional subpixel coverage modulation across \(\rho_c\), not a full-diameter white bar |
| Film-cap height | Omit as resolved geometry for the actual board sizes |
| Waterline colour | Scene-dependent: reflection can make it bright or dark; no universal black/white chord |
| Surface-route bubble contrast | Flat board law retains **0.853835** of contrast before other attenuation |
| Meniscus underside | Reflected underwater scenery; use first-hit ordering, not uniform foreground opacity |
| Front contact rim | Preserve its existing coverage without inventing a second heavy line through every bubble |

There is a relevant compositing detail in step 5: under a lid, `fizzEndClampX` returns front veil exemption **1**, and non-popping front foam consequently bypasses `bandVeil`’s attenuation. The underside strip itself is not included in that veil’s lid-layer calculation.

This explains how bright bubble rings can overwrite the composed meniscus feature. It does **not** justify applying a blanket veil: the nearby bubble can physically be in front of the underside reflection. Apply attenuation or hiding according to the route and depth order.

For the present 5–8 px generated bubbles, prioritize **placement, correct distinction between `U` and `S`, and continuous visibility**. The physical cap contributes a roughly 1–2 px-wide coverage detail; it does not justify removing half the bubble.

*Verification: compiled the repository’s float32 `lidLaw.ts` into `/tmp`; evaluated its board-pose outputs and step-5 geometry; independently checked centre-plane sphere/meniscus ray intersections. Repository contents were unchanged.*