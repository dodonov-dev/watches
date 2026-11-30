**Assumptions:** \(R_o=25\) px, \(r=16.5\) px, \(n_g=1.5\), \(n_l=1.33\); orthographic view; concentric cylindrical walls. Numbers use the brief’s radii. Cylinder results include front-glass thickness; foam numbers use a flat surface and the centre-plane viewing direction.

**Verdicts**

| Item | Verdict |
|---|---|
| A1: width limits | Correct at \(\delta=0\); oblique viewing requires effective transverse indices. `wallWet = 1` is an artistic width, not water’s optical width. |
| A2: wall azimuth | Correct at \(\delta=0\), including the quoted approximate points. A square-root-only form works at arbitrary \(\delta\). |
| A3: stretched front, unchanged back | Not a consistent optical model. Both contact lines refract through the front glass. The directly viewed lid still pinches closed at \(|b|=r\). |
| Meniscus upturn | Yes relative to the dish centre; no additional rise on a contact ring that already includes \(h_m\). |
| B: \(\rho\) | Correct relative to the bubble centre’s **normal foot on the surface**, not the renderer’s level line at the centre’s \(z\). |
| B: ellipse / round-disc placement | Height is not \(2\rho r_b\). Retaining today’s top anchoring gives a substantially smaller displacement than centre anchoring. |
| One `pf` for all foam | Artistic approximation only. Front-wall bubbles can be seen through liquid and glass while their direct surface route is blocked. |

**A. Thick-cylinder closed forms**

Let \(b=y_{\rm app}\), and define

\[
p=\sin\delta,\quad C=\cos\delta,\quad
G=\sqrt{n_g^2-p^2},\quad W=\sqrt{n_l^2-p^2}.
\]

The conserved quantities across the cylindrical interfaces are axial optical momentum \(p\) and transverse angular momentum \(J=Cb\). Thus the transverse version of Snell’s law uses \(N_j=\sqrt{n_j^2-p^2}\), not \(n_j\). [Snell’s law and critical-angle condition](https://openstax.org/books/physics/pages/16-2-refraction).

\[
b_{\rm glass}=\min(R_o,rG/C),\qquad
b_{\rm dry}=\min(R_o,r),
\]
\[
\boxed{b_{\rm liquid}=\min(R_o,rG/C,rW/C).}
\]

For \(r<|b|<b_{\rm glass}\), a **dry** inner-wall encounter totally reflects. Beyond \(b_{\rm glass}\), the ray misses the bore entirely.

| \(\delta\) | Glass reaches bore, \(|b|\le\) | Dry-bore width | Water width | Equivalent renderer `wallWet` |
|---:|---:|---:|---:|---:|
| \(0^\circ\) | 24.750 | 16.500 | 21.945 | 0.641 |
| \(9^\circ\) | 24.922 | 16.500 | 22.064 | 0.655 |

Widths are half-widths in px. Equivalent `wallWet` is \((b_{\rm liquid}-r)/(R_o-r)\).

At the stand pose, water extends **5.56 px per side beyond the direct dry-bore view**. That difference is physical; a uniformly widened surface lid is not.

For each valid glass-intersection row:

\[
q=\frac{Cb}{G},\quad
u=\frac b{R_o},\quad v=\frac q{R_o},\quad
c_o=\sqrt{1-u^2},\quad c_g=\sqrt{1-v^2},
\]
\[
s_\alpha=uc_g-vc_o,\qquad c_\alpha=c_oc_g+uv,
\]
\[
h_g=\sqrt{r^2-q^2},\qquad
\ell_g=\frac{R_o^2-r^2}{R_oc_g+h_g},
\]
\[
\boxed{Y_F=q c_\alpha+h_gs_\alpha,\qquad
Z_F=h_gc_\alpha-q s_\alpha.}
\]

Here \(\ell_g\) is transverse distance through glass. These formulas replace per-row inverse trig.

| \(b/r\) | \(Y_F/r,\ \delta=0^\circ\) | \(Z_F/r,\ \delta=0^\circ\) | \(Y_F/r,\ \delta=9^\circ\) | \(Z_F/r,\ \delta=9^\circ\) |
|---:|---:|---:|---:|---:|
| 0.5 | 0.4389 | 0.8986 | 0.4381 | 0.8989 |
| 1.0 | 0.8387 | 0.5445 | 0.8372 | 0.5469 |
| 1.33 | 0.9994 | 0.0346 | 0.9991 | 0.0427 |

At the stand’s actual water cutoff, \(b/r=1.33723\), \(Z_F/r=0.02631\): nearly the side, but not exactly.

Let the contact ring satisfy

\[
x=\mathcal R-z\tan\tau,\qquad \mathcal R=x_0+h_m.
\]

Including axial travel through the thick front glass,

\[
A_g=-R_oc_o\tan\delta+\frac pG\ell_g,
\qquad
\boxed{s_F=\mathcal R-Z_F\tan\tau+A_g.}
\]

Equivalently,

\[
s_F=\mathcal R-T_{\rm geo}Z_F+
\ell_g\left(\frac pG-c_\alpha\tan\delta\right),
\quad T_{\rm geo}=\tan\tau+\tan\delta.
\]

Thus \(s_F=\mathcal R-TZ_F\) also omits a glass-thickness correction.

For the back contact line, only \(|b|\le r\) has a direct dry-bore route:

\[
h_a=\sqrt{r^2-b^2},
\]
\[
U=\frac{-h_aY_F+bZ_F}{r^2},\qquad
V=\frac{-h_aZ_F-bY_F}{r^2},
\]
\[
Y_B=Y_F+2h_aU,\qquad Z_B=Z_F+2h_aV,
\]
\[
\boxed{s_B=\mathcal R-Z_B\tan\tau+A_g+2h_a\tan\delta.}
\]

Consequently,

\[
\boxed{s_B-s_F=2h_a(\tan\delta-\tan\tau V).}
\]

At \(|b|=r\), \(h_a=0\), so **the two direct contact images meet**. They meet at a refracted location, not at \(\mathcal R\). A negative interval means this route does not expose the upper surface; do not swap its endpoints and draw a lid.

Stand pose, \(e=22^\circ,\tau=13^\circ\); coordinates relative to \(\mathcal R\):

| \(b/r\) | Actual \(s_F-\mathcal R\), px | Actual \(s_B-\mathcal R\), px | Stretched front, \(m=1.33723\), px |
|---:|---:|---:|---:|
| 0 | −6.878 | +5.968 | −6.423 |
| 0.5 | −6.237 | +4.872 | −5.957 |
| 1.0 | −3.997 | −3.997 | −4.264 |
| 1.2 | −2.327 | — | −2.834 |
| 1.33723 | −0.639 | — | 0 |

The linear stretch is a tolerable **front-outline approximation for this particular pose**: maximum screen error \(0.64\) px, despite a \(2.57\) px maximum error in \(Z_F\). It is not the wall map, and its accuracy does not justify leaving the back line unchanged.

Pairing that stretch with the old back line produces an artificial lid height at \(b=r\):

\[
T_{\rm geo}r\sqrt{1-m^{-2}}
=\begin{cases}
4.264\ {\rm px},&m=1.33723,\\
4.825\ {\rm px},&m=R_o/r.
\end{cases}
\]

Clipping this height to zero immediately outside the bore creates a visible seam.

For \(r<|b|\le b_{\rm liquid}\):

| Screen position | First bore-wall interaction |
|---|---|
| \(s<s_F\) | Wet wall: transmitted liquid/body image |
| \(s>s_F\) | Dry wall: total internal reflection |
| Between \(s_F\) and the nominal ring height | Generally reflected wall-band imagery, **not a directly viewed surface extension** |

Multiple internal reflections can carry other images into that band; the direct-ray model does not resolve them.

**Meniscus**

The renderer’s cap, before its additional sag/wobble terms, is

\[
c(\varrho)=
\frac{\varrho^2\cos\theta}
{r+\sqrt{r^2-\varrho^2\cos^2\theta}},
\quad \varrho^2=y^2+z^2,
\]
\[
x=x_0-z\tan\tau+c(\varrho),\qquad
h_m=c(r)=\frac{r\cos\theta}{1+\sin\theta}.
\]

| Contact angle | Side rise above dish centre, \(h_m\) |
|---:|---:|
| \(64^\circ\) | 3.809 px |
| \(45^\circ\) | 6.835 px |

This raises the surface toward **every** wall. It does not add another \(h_m\) to either contact line once \(\mathcal R\) includes it. With the back contact line pinned to the time reading, the common translation is absorbed by that anchor.

The apparent front-arc upturn also contains the projected depth variation; it is not all capillary rise. At the stand, the unrefracted centre-to-side contribution is \(T_{\rm geo}r=6.423\) px. These cap heights are renderer-model values, not an exact hydrostatic solution at \(Bo\sim1\). `wallWet` and contact angle remain separate quantities.

**B. Foam through a flat surface**

Use the bubble centre’s tube depth \(z_c\), normal depth \(d\), and

\[
L_c=\mathcal R-T_{\rm geo}z_c.
\]

Define per frame:

\[
Q=\sqrt{n_l^2-\cos^2e},\qquad
\tan\theta_w=\frac{\cos e}{Q},
\]
\[
K=\sin\tau+\cos\tau\tan\delta
=\frac{\sin e}{\cos\delta}
=\cos\tau\,T_{\rm geo},
\]
\[
\boxed{\rho=K\frac{\cos e}{Q}.}
\]

The normal foot lies at \(z_f=z_c+d\sin\tau\). Therefore

\[
L_f=L_c-d\sin\tau\,T_{\rm geo},
\]
\[
\boxed{s_c=L_f-\rho d=L_c-Dd,\qquad
D=\sin\tau\,T_{\rm geo}+\rho.}
\]

Fable’s \(\rho\) has the correct sign and shear, but omits the foot displacement when used with the existing centre-depth coordinate.

For a spherical bubble tangent beneath the plane, \(d=r_b\). Its flat-interface image has lateral semiaxis \(r_b\) and axial semiaxis

\[
\boxed{a r_b,\qquad
a=K\sqrt{1+\tan^2\theta_w}
=\frac{n_l\sin e}{\cos\delta\,Q}.}
\]

Thus

\[
s_{\rm top}=L_c+(a-D)r_b,\qquad
s_{\rm bottom}=L_c-(a+D)r_b.
\]

The ellipse is **not** height \(2\rho r_b\), and its projected top is not generally on \(L_f\). Projection above that line does not mean the bubble physically protrudes into air.

For the existing round-disc convention \(s_{\rm disc}=L_c-r_b+p_fr_b\):

| Anchor | Correct coefficient | Consequence |
|---|---|---|
| Geometric centre / uniform ellipse centroid | \(\boxed{p_{f,c}=1-D}\) | Round sprite overshoots the actual top by \((1-a)r_b\) when \(a<1\). |
| Silhouette top | \(\boxed{p_{f,t}=a-D}\) | Preserves the convention used by today’s `fizzLidOf`. |
| Actual ellipse | Centre \(L_c-Dr_b\), axial radius \(ar_b\) | Preserves both centre and outline. |

A bubble’s **brightness** centroid additionally depends on illumination and its internal refraction.

At the stand:

\[
\rho=0.3688,\quad D=0.4564,\quad a=0.5290.
\]

The image centre is \(0.4564r_b\) below \(L_c\); its top is \(0.0727r_b\) above it. For a round sprite, recommend **top anchoring**, \(p_f=0.0727\), versus today’s \(-0.0138\). Centre anchoring gives \(0.5436\), exaggerating the top by \(0.4710r_b\).

**Requested foam numbers**

All coefficients are dimensionless; multiply positions and semiaxes by \(r_b\). No pose fade, lid gain or end clipping is applied.

| \(e\) | \(\tau\) | \(\rho\) | Centre drop \(D\) | Axial semiaxis \(a\) | \(p_{f,c}\) | \(p_{f,t}\) |
|---:|---:|---:|---:|---:|---:|---:|
| 10° | 0° | .1943 | .1943 | .2624 | .8057 | .0681 |
| 10° | 13° | .1916 | .2317 | .2587 | .7683 | .0270 |
| 10° | 25° | .1981 | .2819 | .2675 | .7181 | −.0144 |
| 22° | 0° | .3929 | .3929 | .5635 | .6071 | .1707 |
| 22° | 13° | .3688 | .4564 | .5290 | .5436 | .0727 |
| 22° | 25° | .3648 | .5397 | .5232 | .4603 | −.0165 |
| 30° | 0° | .4953 | .4953 | .7607 | .5047 | .2654 |
| 30° | 13° | .4486 | .5693 | .6889 | .4307 | .1196 |
| 30° | 25° | .4306 | .6647 | .6613 | .3353 | −.0033 |
| 45° | 0° | .6277 | .6277 | 1.1807 | .3723 | .5530 |
| 45° | 13° | .5234 | .7159 | .9845 | .2841 | .2686 |
| 45° | 25° | .4724 | .8232 | .8885 | .1768 | .0652 |
| 60° | 0° | .7027 | .7027 | 1.8692 | .2973 | 1.1665 |
| 60° | 13° | .5152 | .8083 | 1.3704 | .1917 | .5620 |
| 60° | 25° | .4289 | .9219 | 1.1409 | .0781 | .2190 |

Values \(a>1\) arise from the \(x'=x-z\tan\delta\) screen coordinate; “always squashed” is false.

**Glass versus surface route**

For a centre-plane outgoing surface ray, its surface intersection has

\[
z_s=z_c+d\left(\sin\tau+\cos\tau\tan\theta_w\right),\qquad y_s=y_c.
\]

The direct surface route exists only if

\[
\boxed{y_c^2+z_s^2<r^2.}
\]

Otherwise it encounters the cylindrical wall first. Test the bubble footprint, not merely its centre, when deciding visible coverage.

For a front-wall tangent bubble at \(y_c=0,\ z_c=r-r_b,\ d=r_b\), the centre’s surface route opens when

\[
\sin\tau+\cos\tau\tan\theta_w\le1,
\]
\[
e\ge\arccos\!\left[n_l\sin(45^\circ-\tau/2)\right].
\]

| \(\tau\) | Surface route opens for the front bubble’s centre |
|---:|---:|
| 0° | 19.87° |
| 13° | 34.11° |
| 25° | 44.39° |

At \(e=22^\circ,\tau=13^\circ\), that centre is **not visible through the flat surface**. Part of the bubble can nevertheless be visible there.

The wall route has different refraction. At \(y=0\), its centre image is

\[
s_{\rm wall}
=x_c-R_o\tan\delta
+\frac pG(R_o-r)+\frac pW(r-z_c),
\]

provided this ray reaches the wall below the surface. Today’s unrefracted `pf` is not an exact wall-optics solution either.

In screen space, the first-interface boundary is \(s_F(b)\). A finite bubble may contribute on both sides, potentially through two distinct optical paths. A hard per-bubble switch between two centre positions will pop; clip/composite the paths by their visible footprints.

Away from the centre row, use the refracted dry-bore direction and local meniscus normal. The flat-plane table is not an exact model of foam on the curved contact meniscus.

**Discontinuity and implementation notes**

| Boundary | Required treatment |
|---|---|
| \(|b|=r\) | Direct front/back contact images meet. The proposed stretched-front/old-back construction instead leaves a 4–5 px cliff. |
| Critical-angle and silhouette rows | Positions are continuous where the route exists; derivatives can diverge. Fresnel transmission tends to zero at critical/grazing incidence. Use coverage and transmission, not a full-opacity binary row cutoff. |
| Invalid square roots | Classify missing intersections/TIR first. Clamp only small roundoff errors; a negative physical radicand is not a valid zero-length ray. |
| `wallWet` variation | At fixed \(b\), the front wall point is independent of \(n_l\); the transmission cutoff changes. Varying a stretch factor moves the contour artistically. |
| \(e\to0^+\) | \(\theta_w\to\theta_{\rm critical}\) finitely; \(\rho,D,a\to0\). Surface Fresnel reflectance tends to 1. \(p_{f,c}\to1\), whereas \(p_{f,t}\to0\). Fade the surface-route contribution; do not retain a bright finite round disc at grazing incidence. |
| \(\delta=75^\circ\) clamp | Continuous value, derivative kink. Use \(e_*=\tau+\delta_{\rm clamped}\) throughout the optics; combining clamped shear with unclamped Snell elevation is inconsistent. |
| \(\tau<0\) | Preserve signed \(\sin\tau\). Do not clamp \(p_f\) to \([0,1]\); valid values can lie outside it. |
| Top view | \(\rho\to0\) relative to the normal foot. The \(x'\) chart becomes singular when \(\cos\delta\to0\); the renderer’s 75° clamp prevents reaching that limit. |
| Meniscus folds | Local incidence and visible branches change with position/contact angle. A flat-surface `pf` cannot model those transitions. |
| Renderer pose fades / `lidEnd` | These are presentation changes. Use \(T_{\rm geo}\) in the physical derivation; apply an explicit consistent presentation remap to lid and foam. |
| Changed ellipse or displacement | Update stepper, support bounds, clipping and rendering together. Existing support assumes the drawn disc’s axial radius. |
| Radius convention | Palette width uses \(H/2\); `boreR32` uses \((H-1)/2\). Share a radius/origin convention before comparing these numbers with raster rows. |

For reference, flat air–water Fresnel reflectance is \(34.69\%\), \(11.12\%\), \(5.91\%\), \(2.75\%\), \(2.11\%\) at \(e=10,22,30,45,60^\circ\).

All proposed row formulas use \(+,-,\times,/,\sqrt{\phantom{x}}\) after per-frame trig. Any cached rows should occupy fixed maximum-size arrays.

**Verification:** 10,000 independent 3D Snell traces matched the cylinder/contact-line forms within \(1.4\times10^{-12}\) px in float64; sampled sphere projections matched the ellipse extrema. Scripts ran under `/tmp`; no repository files were changed.