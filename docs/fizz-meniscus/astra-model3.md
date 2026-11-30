**5. Use a numerical shape fit in \(b=Bo_{\rm eff}\), then anchor the drawing at the local film rim.**

\[
\boxed{b=G\left(\frac{r_{\rm mm}}{\texttt{capLength}_{\rm mm}}\right)^2}
\]

Here \(r\) is the **equivalent-volume radius**, corresponding to the bubble’s radius before it reaches the surface. Use the actual size-class radius and existing mm/px conversion. Do not substitute water’s 2.7 mm for the preset’s `capLength = 5.4`.

Distinguish these dimensions, all normalized by \(r\):

| Symbol | Meaning |
|---|---|
| \(H\) | Apex height above the far-field liquid level |
| \(\rho_0\) | Cavity radius where it crosses that far-field level |
| \(d\) | Bottom depth below the far-field level |
| \(\rho\) | Radius of the **film rim**, where cap, cavity and surrounding meniscus join |
| \(R_f\) | Film cap’s spherical curvature radius |
| \(m\) | Maximum cavity radius |

The film rim is elevated. Its height \(\eta\), and the dome height \(F\) above that rim, are

\[
\boxed{F=\frac{\rho^2}{R_f+\sqrt{R_f^2-\rho^2}}},
\qquad
\boxed{\eta=H-F}.
\]

The stable quotient avoids subtracting nearly equal radii.

I integrated the axisymmetric Young–Laplace cavity and surrounding meniscus, using the equivalent-volume normalization and junction conditions in [Yeom’s floating-bubble model](https://www.mdpi.com/2076-3417/12/4/1804). The resulting dimensions are:

| \(b\) | \(H\) | \(\rho_0\) | \(d\) | Film-rim radius \(\rho\) | Rim elevation \(\eta\) | Dome height \(F\) |
|---:|---:|---:|---:|---:|---:|---:|
| 0.01 | 0.034 | 0.292 | 1.947 | 0.115 | 0.031 | 0.003 |
| 0.03 | 0.080 | 0.449 | 1.875 | 0.198 | 0.070 | 0.010 |
| 0.1 | 0.188 | 0.682 | 1.703 | 0.353 | 0.155 | 0.033 |
| 0.3 | 0.367 | 0.913 | 1.418 | 0.573 | 0.273 | 0.095 |
| 1 | 0.638 | 1.099 | 0.987 | 0.870 | 0.381 | 0.257 |
| 3 | 0.882 | 1.160 | 0.589 | 1.097 | 0.386 | 0.496 |
| 10 | 1.074 | 1.155 | 0.263 | 1.227 | 0.302 | 0.772 |

**The bright ring should use \(\rho\), not \(\rho_0\).** Multiplying \(Bo\) does not make the film junction coincide with the far-field plane.

For the requested appearance, **pin that local film rim to the drawn waterline**. Relative to this local waterline:

- Dome height: \(Fr\).
- Cavity bottom: \(-(d+\eta)r\).
- Ring radius: \(\rho r\).

This is the explicit placement convention for the drawing below. The table above still supplies the physical dimensions relative to the far-field level.

**Float32 fit**

For \(0.01\le b\le10\), set

\[
t=\frac{\log_{10}b+0.5}{1.5},
\qquad
f(t)=\sum_{j=0}^{8}c_jT_j(t).
\]

The six rows below return \(H,\rho_0,d,\rho,R_f,m\), respectively:

```cpp
static constexpr float shapeC[6][9] = {
  { 0.481691569f,  0.558628023f,  0.085736118f, -0.041553609f,
   -0.015581638f,  0.002941158f,  0.002212939f, -0.000126828f,
   -0.000281227f },

  { 0.810928047f,  0.474072486f, -0.099370703f, -0.049318675f,
    0.012538719f,  0.008040707f, -0.000878665f, -0.001167782f,
    0.000040506f },

  { 1.228757977f, -0.900743127f, -0.145267159f,  0.062389296f,
    0.024091115f, -0.004268937f, -0.003054602f,  0.000362261f,
    0.000417258f },

  { 0.643670380f,  0.609444082f,  0.039624076f, -0.058768686f,
   -0.014978213f,  0.005494642f,  0.003299087f, -0.000192877f,
   -0.000553141f },

  { 1.713724852f, -0.342855632f, -0.047974411f,  0.033453394f,
    0.010021182f, -0.004055803f, -0.001770575f,  0.000505579f,
    0.000266250f },

  { 1.092284083f,  0.128623068f,  0.039303973f, -0.004600134f,
   -0.007972692f, -0.001775876f,  0.000805655f,  0.000540955f,
    0.000000376f }
};

float shapeEval(const float* c, float t) {
  float b1 = 0, b2 = 0;
  for (int j = 8; j >= 1; --j) {
    const float b0 = 2*t*b1 - b2 + c[j];
    b2 = b1;
    b1 = b0;
  }
  return t*b1 - b2 + c[0];
}
```

The coefficient storage is **216 bytes**. Evaluate once per existing size class when size, gain or capillary length changes; keep the results in a fixed-capacity array.

Against **407 independent numerical shapes**, the maximum observed float32 errors were:

| Output | Maximum error, in \(r\) |
|---|---:|
| \(H\) | 0.000055 |
| \(\rho_0\) | 0.000236 |
| \(d\) | 0.000103 |
| \(\rho\) | 0.000186 |
| \(R_f\) | 0.000114 |
| \(m\) | 0.000109 |

Thus the requested **\(0.02r\) dimensional tolerance has substantial margin**. This is a numerical validation, not an analytic error proof.

For \(0<b<0.01\), let \(\lambda=b/0.01\), and let subscript 1 denote the fit at 0.01:

\[
\begin{aligned}
H&=\lambda H_1,&
\rho_0&=\sqrt\lambda\,\rho_{0,1},&
d&=2+\lambda(d_1-2),\\
\rho&=\sqrt\lambda\,\rho_1,&
R_f&=2+\lambda(R_{f,1}-2),&
m&=1+\lambda(m_1-1).
\end{aligned}
\]

This continuation is continuous at 0.01 and has the correct zero-size limits. Its largest measured dimensional error below 0.01 was **\(0.0176r\)**, in \(\rho_0\). At \(b=0\), assign the limits directly.

For this style, intentionally saturate \(b\) at 10. Do not extrapolate the polynomial beyond its fitted range.

**Gain at the board’s scale**

A useful initial look is **\(G=220\)** with `capLength = 5.4 mm`:

| Radius, design px | \(b\) | Dome height above its ring, px | Ring diameter, px |
|---:|---:|---:|---:|
| 1.625, brief’s lower bound | 0.490 | 0.24 | 2.25 |
| 2.505, actual smallest class | 1.165 | 0.72 | 4.54 |
| 3.250 | 1.961 | 1.29 | 6.64 |
| 3.995, actual largest class | 2.963 | 1.97 | 8.75 |
| 4.875, brief’s upper bound | 4.412 | 2.87 | 11.24 |

The actual sampler’s \(b_{\max}/b_{\min}\) is only **2.54**. One gain cannot simultaneously make its smallest class satisfy \(b\ll0.1\) and its largest satisfy \(b\gtrsim3\). Nevertheless, the **absolute dome height** gives a useful visual distinction: subpixel at the small end, about 2 px at the large end.

**6. One sprite plan containing cavity, dome and ring pieces**

Use one bubble state, one bounding box and one compositing pass. The sprite evaluates several analytic pieces; it is not one globally squashed circle.

The cap below is an exact spherical-cap projection within the flat local-plane approximation. The cavity is an ellipsoid surrogate matching its rim radius, maximum radius and depth. **The dimensional fit’s \(0.02r\) accuracy does not claim that this artistic cavity ellipse reproduces the complete Young–Laplace contour to \(0.02r\).**

**Shape in the bubble’s local frame**

Take the local film-rim plane as height zero. Define

\[
q_c=\sqrt{\max\left(0,1-\frac{\rho^2}{m^2}\right)},
\]

\[
\boxed{v=\frac{d+\eta}{1+q_c}},
\qquad
\boxed{C=-q_cv}.
\]

The submerged proxy is an axisymmetric ellipsoid with:

- Horizontal semiaxes \(mr\).
- Vertical semiaxis \(vr\).
- Centre height \(Cr\).
- Clip plane: height \(\le0\).

Its section at the clip plane has radius \(\rho r\), and its bottom is exactly \(-(d+\eta)r\).

The dome is a spherical cap with:

- Sphere radius \(R_fr\).
- Sphere centre height \((F-R_f)r\).
- Clip plane: height \(\ge0\).

It has the same base circle, \(\rho r\). The cavity and dome therefore meet at one waterline ring.

| \(b\) | Cavity centre \(C\), per \(r\) below local ring | Vertical semiaxis \(v\) |
|---:|---:|---:|
| 0 | −1.000 | 1.000 |
| 0.01 | −0.986 | 0.992 |
| 0.1 | −0.899 | 0.959 |
| 0.3 | −0.770 | 0.921 |
| 1 | −0.522 | 0.847 |
| 3 | −0.265 | 0.710 |
| 10 | −0.086 | 0.479 |

**A large dome bubble’s cavity centre approaches the waterline. It should not remain one radius below it.** There is no common spherical centre for cap and cavity.

**Pose constants**

The chart uses axial coordinate \(x\), increasing toward the back contact line, and lateral coordinate \(y\).

Precompute once per pose:

\[
T=\tan\tau+\tan\delta,\qquad
K=\frac{\sin e}{\cos\delta},\qquad
J_a=\frac{\cos e}{\cos\delta},
\]

\[
\delta_w=\arcsin\frac{\sin\delta}{n},
\qquad
T_w=\tan\tau+\tan\delta_w,
\]

\[
J_w=\cos\tau-\sin\tau\tan\delta_w,
\qquad
K_w=\sin\tau+\cos\tau\tan\delta_w,
\]

\[
\boxed{J_s=D-T\sin\tau=K\tan\theta_w},
\qquad K_s=K.
\]

The subscripts denote dry air, wet wall and surface routes.

At the board pose:

| Constant | Value |
|---|---:|
| \(J_a\) | 0.950727 |
| \(K\) | 0.327361 |
| \(J_w\) | 0.956680 |
| \(K_w\) | 0.301574 |
| \(J_s\) | 0.329251 |
| \(a\) | 0.464297 |
| \(D\) | 0.404829 |

**Waterline placement and the meaning of `k`**

Keep the code’s body-centre depth coefficient:

\[
L_0=S+kB,\qquad w=2z_Rk.
\]

A normal displacement of the cavity centre also changes the depth of its rim centre. Account for that with

\[
w_r=w+\sin\tau\,Cr.
\]

The dry-air/surface waterline image centre is

\[
\boxed{L_a=L_0+T\sin\tau\,Cr}.
\]

The corresponding wet-wall waterline image centre is

\[
\boxed{L_w=S+T_ww_r}.
\]

These are centre-row flat-interface projections, anchored to the renderer’s supplied `S` and `B`. They are not a new exact solution of the curved glass meniscus.

For the surface cavity centre this gives

\[
\boxed{c_s=L_a+J_sCr=L_0+DCr}.
\]

Consequently, \(C\to-1\) recovers **\(L_0-Dr\)**, today’s fully developed surface-image centre.

As before, a physically contained front-touching sphere has a nonzero body-centre `k`; literal `k = 0` remains the chart’s formal front limit.

**Drawable pieces**

Write

\[
E(c,a_x,a_y):
\quad
\frac{(x-c)^2}{a_x^2}
+\frac{(y-y_c)^2}{a_y^2}\le1.
\]

Every piece shares \(y_c\). Apply the existing across-tube lens compensation consistently.

For each cavity route \(j\), use:

| Route \(j\) | Waterline centre \(L_j\) | Vertical coefficient \(J_j\) | Horizontal coefficient \(K_j\) |
|---|---:|---:|---:|
| Wall | \(L_w\) | \(J_w\) | \(K_w\) |
| Surface | \(L_a\) | \(J_s\) | \(K\) |

Its full projected ellipsoid is

\[
\boxed{c_j=L_j+J_jCr},
\]

\[
\boxed{a_{x,j}=r\sqrt{(J_jv)^2+(K_jm)^2}},
\qquad
\boxed{a_y=mr}.
\]

Its submerged projection is the union

\[
\boxed{
\left[E(c_j,a_{x,j},mr)\cap\{x\le X_j\}\right]
\ \cup\
E(L_j,K_j\rho r,\rho r)
}
\]

where

\[
\boxed{
X_j=L_j-\frac{C K_j^2m^2}{J_jv^2}r.
}
\]

This is a clipped ellipse plus the projected waterline disc. The latter closes the projected shape correctly at an oblique view.

Then apply the optical-route masks:

- Wall component: wet-front-wall domain, approximately \(x\le S\).
- Surface component: upper-surface domain, approximately \(x\ge S\), inside the lid/bore bounds.

Use pixel coverage at the boundary. These masks make the wall/surface contribution change continuously while the bubble slides.

For the **dry-air dome**, use

\[
\boxed{c_a=L_a+J_a(F-R_f)r},
\]

\[
\boxed{a_{x,a}=\frac{R_fr}{\cos\delta}},
\qquad
\boxed{a_{y,a}=R_fr}.
\]

Its projected cap is

\[
\boxed{
\left[E(c_a,a_{x,a},a_{y,a})\cap\{x\ge X_a\}\right]
\ \cup\
E(L_a,K\rho r,\rho r)
}
\]

with

\[
\boxed{
X_a=L_a+\frac{(R_f-F)K^2}{J_a}r.
}
\]

Finally apply the **dry-front-wall mask \(x\ge S\)** and the glass/bore silhouette.

These unions give ellipse-arc boundaries. **Do not stroke the construction clip lines \(X_j\) or \(X_a\).** Stroke the boundary of the union; the waterline ring is drawn separately.

For a route whose projected area vanishes at grazing, skip it instead of dividing by a vanishing \(J_s\). Fade its contribution with coverage and transmission.

**The bright waterline ring**

Use the boundaries of:

\[
\boxed{E(L_a,K\rho r,\rho r)}
\quad\text{through dry air},
\]

\[
\boxed{E(L_w,K_w\rho r,\rho r)}
\quad\text{through the wet wall}.
\]

Apply the same dry/wet route masks. Render the ring once in each visible domain, not once per overlapping cavity/dome fill.

Its near half is \(x<L_j\); its far half is \(x>L_j\). This produces the thin elliptical waterline rather than a full-radius semicircle attached to a round bubble.

**Yes: a front-glass dome can be seen above `S` through dry air.** The path there is outer glass → bore air → film. That part should not receive the lid’s water–air transmission loss or a generic meniscus veil.

`U` remains the lower edge of the wet meniscus image. It is **not** the dome’s clip plane, the bubble’s waterline, or the dry/wet front-wall boundary. At the board centre row, `U = S − 2.419 px`.

**Contrast weights for the photo look**

Use one fixed appearance weight derived from the cap height:

\[
p=\operatorname{clamp}(F/0.5,0,1),
\qquad
\boxed{q=p^2(3-2p)}.
\]

Suggested initial constants:

| Part | Contrast/opacity rule |
|---|---|
| Cavity through wall | Existing cavity contrast × \((1-0.90q)\) |
| Cavity through surface | Existing cavity contrast × \((1-0.90q)(1-R_s)\) |
| Dome interior | Background-preserving tint, opacity \(0.025q\) |
| Dome curved outline | Opacity \(0.12q\) |
| Upper-film reflection | Soft highlight, peak opacity \(0.30q\) |
| Waterline near arc | Opacity \(0.70q\) |
| Waterline far arc | Opacity \(0.35q\) |

These are **appearance constants**, not claims about universal physical brightness.

At \(b\approx3\), the cavity keeps about **10%** of its original contrast, while the dome remains almost entirely transparent and the waterline becomes the strongest feature.

For a simple upper-film reflection patch:

- Centre it inside the dome near \(L_a+0.7J_aFr\).
- Give it lateral radius about \(0.25\rho r\).
- Give it axial radius about \(0.2J_aFr\).
- Clip it to the dome mask.
- Preserve subpixel coverage; do not impose a minimum opaque highlight.

The implied environment is a bright broad feature reflected in the upper film. A specific compact light requires its actual reflection direction instead.

Use a waterline stroke width such as

\[
\boxed{t_{\rm ring}=\min(0.45,\ 0.18\rho r)\ {\rm px}},
\]

with coverage integration. A tiny cap must not acquire a minimum 1 px bright ring.

Composite cavity → transparent film → reflection → waterline. Apply contrast changes to the already composed background, rather than multiplying the background RGB.

**Exact continuity to `d438da4`**

The new flat-route geometry cannot reproduce today’s front placement automatically: that placement already differs from the physical wall image, as established in `astra-model2.md`.

Preserve the old limit explicitly:

\[
u=\operatorname{clamp}(b/0.1,0,1),
\qquad
\boxed{\chi=u^2(3-2u)}.
\]

Let \(\Delta_{\rm old}\) be today’s complete bubble contribution and \(\Delta_{\rm new}\) the composite described above. Within the same sprite pass, use

\[
\boxed{
\Delta=(1-\chi)\Delta_{\rm old}+\chi\Delta_{\rm new}.
}
\]

Blend contributions relative to the same underlying background; do not alpha-over two complete bubbles.

This gives:

- \(b=0\): today’s geometry and light exactly.
- \(b\ge0.1\): the new model.
- Continuous intermediate shapes and placement.
- Continuous dependence on `k`, without a front-glass/surface mode switch.

Keep rising bubbles on today’s round path. On capture, ease the parked-model activation from zero using fixed per-slot state or an existing suitable age variable. Multiply \(\chi\) by that activation. Do not change the rendered pose instantaneously when `life` changes.

**Park position: the new `pf`**

The stored `f.x` is a placement anchor, not the physical cavity centre.

Keep its existing pivot convention. Let

\[
v_s=\sqrt{(J_sv)^2+(Km)^2}
\]

be the surface cavity’s axial semiaxis per \(r\). Then

\[
\boxed{
p_f(b,e,\tau)=\frac{1+v_s}{2}+DC.
}
\]

The stepper’s locally flat target remains

\[
\boxed{x_{\rm target}=L_0+[p_f(b)-1]r}.
\]

The surface cavity centre is

\[
c_s=x_{\rm target}+\frac{1-v_s}{2}r
=L_0+DCr.
\]

At \(b\to0\), \(m,v\to1,\ C\to-1,\ v_s\to a\), so

\[
\boxed{p_f\to(1+a)/2-D},
\]

exactly the existing `lidFoamPf`.

Board-pose values:

| \(b\) | New \(p_f\) | Stored target relative to \(L_0\), per \(r\) |
|---:|---:|---:|
| 0 | 0.327320 | −0.672680 |
| 0.01 | 0.332428 | −0.667572 |
| 0.1 | 0.365234 | −0.634766 |
| 0.3 | 0.416677 | −0.583323 |
| 1 | 0.517212 | −0.482788 |
| 3 | 0.618815 | −0.381185 |
| 10 | 0.684114 | −0.315886 |

Use the same size-dependent `pf` in catch, settle and render-time endpoint calculations. For a bubble still following its target, translate **every** sprite piece by

\[
\Delta x=f.x-x_{\rm target}.
\]

On curved row profiles, use the actual endpoint-support result for \(x_{\rm target}\). This preserves the existing bounded following motion and prevents the dome, cavity and ring from separating.

Finally, replace the old disc-only support bounds with the union of the visible pieces. The dome must not be cropped back to the old disc. Maximum cavity width reaches about **\(2.5r\)** over this fitted range. Keep all shape caches, sprite plans and activation state fixed-capacity; no per-bubble allocation.

*Validation: the numerical solver reproduced the published reference cases; halving its integration steps changed the checked normalized dimensions by less than \(6\times10^{-9}\). The fit was checked in float32, and the clipped-ellipse projection construction was checked independently. Scripts and generated files remained under `/tmp`; the repository was unchanged.*