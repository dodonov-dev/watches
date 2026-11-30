| Question | Verdict |
|---|---|
| 1. Cap | Negligible for the silhouette, but the coefficients need correction: rim radius \(r_c\simeq r_b\sqrt{4Bo/3}\), cap height **above its rim** \(h_c\simeq r_bBo/3\). The surrounding surface is slightly raised; the bubble is not exactly submerged beneath the undisturbed level. |
| 1. Dimple reflection | A small reflectance modulation is real. At \(Bo=0.01,\ e=22^\circ\), the maximum local change is approximately \(+0.038/-0.027\) per unit reflected room radiance. It occurs around a subpixel cap, not around the full bubble silhouette. |
| 2. Shape | Correct for a sphere, a flat interface and orthographic viewing: lateral radius \(r_b\), axial radius \(ar_b\), centre \(L-Dr_b\). Axes align along/across the tube at the centre row. Relight in the refracted view before applying the affine squash. |
| 3. Light | Surface transmission reduces contrast. **The TIR annulus cannot directly reflect the overhead room through the same flat surface.** Neither a bright upper ring nor an invisible lower ring follows automatically. |
| 4. Two viewing routes | Correct that both routes can coexist. The proposed inequalities mix coordinate conventions; corrected forms are below. The two images can be separated by more than a bubble diameter. |
| 4. Proposed squash | The pivot algebra is correct when \(f=1\). The proposed \(f\) is a height fraction, not an area fraction or a comparison of viewing routes. Use the visible projected areas of both routes for a cheap continuous approximation. |
| 5. Presentation | Keep physical optics independent of \(k_p\). A literal axial presentation scaling requires \(a_{\rm draw}=k_pa\), not \(1+(a-1)k_p\). An appearance fade is a separate operation. |
| 6. Useful small-scale changes | Prioritize ellipse geometry, continuous placement, surface transmission and a weaker pinpoint. At the stand, the pinpoint belongs about **0.59 px above the ellipse centre**, with roughly **0.40× today’s calibrated weight**, before absorption. |

All calculations below use \(n_l=4/3,\ \tau=13^\circ\), a locally flat surface and the centre-plane geometry. Screen \(x'\) increases toward the back contact line. Cylinder magnification across the tube is excluded as requested. The earlier table used \(n_l=1.33\); that accounts for the small numerical differences.

**For question 1, distinguish the film’s curvature radius, its footprint radius and its height above the rim.**

Let

\[
Bo=\frac{\Delta\rho\,g r_b^2}{\gamma},
\qquad
\ell_c=\sqrt{\frac{\gamma}{\Delta\rho\,g}}.
\]

The thin cap has two interfaces. To leading order,

\[
\frac{4\gamma}{R_f}=\frac{2\gamma}{r_b}
\quad\Rightarrow\quad R_f\simeq2r_b.
\]

Balancing buoyancy against the vertical surface-tension force gives

\[
\frac43\pi r_b^3\Delta\rho g
\simeq2\pi r_c\gamma\sin\phi,
\qquad
\sin\phi\simeq\frac{r_c}{2r_b}.
\]

Therefore

\[
\boxed{\frac{r_c}{r_b}\simeq\sqrt{\frac{4Bo}{3}}},
\qquad
\boxed{\phi\simeq\sqrt{\frac{Bo}{3}}},
\qquad
\boxed{\frac{h_c}{r_b}\simeq\frac{Bo}{3}}.
\]

These coefficients agree with the small-\(Bo\) asymptotes in [Yeom, Table 6](https://www.mdpi.com/2076-3417/12/4/1804), after converting its length normalization.

| Quantity | \(Bo=0.00307\) | \(Bo=0.01\) |
|---|---:|---:|
| Cap footprint radius \(r_c/r_b\) | 0.0639 | 0.1155 |
| Rim slope \(\phi\) | \(1.83^\circ\) | \(3.31^\circ\) |
| Cap height above rim \(h_c/r_b\) | 0.00102 | 0.00333 |
| Cap footprint diameter, \(r_b=3\) px | 0.384 px | 0.693 px |
| Cap height above rim, \(r_b=3\) px | 0.0031 px | 0.0100 px |

For water-like \(\gamma=0.072\ {\rm N/m}\), \(\Delta\rho=1000\ {\rm kg/m^3}\):

\[
Bo(0.15{\rm\,mm})=0.00307,\qquad
Bo(0.40{\rm\,mm})=0.0218.
\]

Thus \(Bo\le0.01\) corresponds to \(r_b\lesssim0.271\) mm under those assumptions.

The surrounding meniscus rises toward the bubble. In the isolated, small-slope approximation,

\[
\eta(s)\simeq
\frac{2Bo\,r_b}{3}K_0(s/\ell_c),
\]

and, near its small rim,

\[
\frac{\eta(r_c)}{r_b}
\simeq
\frac{2Bo}{3}
\left[
\ln\frac{2\ell_c}{r_c}-\gamma_E
\right].
\]

At \(Bo=0.01\),

\[
\eta(r_c)\simeq0.0305r_b,\qquad
\eta(r_c)+h_c\simeq0.0338r_b.
\]

For \(r_b=3\) px, total elevation above the undisturbed plane is approximately **0.102 px**. The tube wall modifies the outer meniscus, so this is an isolated-bubble estimate. “Sphere tangent beneath the level” remains a useful raster approximation.

For unpolarized Fresnel reflectance,

\[
R(i)=\frac12
\left[
\left(\frac{\cos i-n_l\cos\theta}{\cos i+n_l\cos\theta}\right)^2+
\left(\frac{n_l\cos i-\cos\theta}{n_l\cos i+\cos\theta}\right)^2
\right],
\quad
\sin\theta=\frac{\sin i}{n_l}.
\]

The calculations use the standard [Fresnel and Snell relations](https://www.pbr-book.org/4ed/Reflection_Models/Specular_Reflection_and_Transmission).

For a locally uniform reflected room radiance, \(\Delta L/L_{\rm room}=\Delta R\):

| Elevation | Flat \(R(90^\circ-e)\) | Far side, \(2^\circ\) slope | Near side, \(2^\circ\) slope | Far side, \(3.31^\circ\) slope | Near side, \(3.31^\circ\) slope |
|---|---:|---:|---:|---:|---:|
| \(22^\circ\) | 0.11205 | +0.02152 | −0.01742 | +0.03828 | −0.02699 |
| \(35^\circ\) | 0.04343 | +0.00554 | −0.00450 | +0.00983 | −0.00698 |

Here “far side” means the outer slope of the **raised** meniscus: its normal tilts away from the viewer, increasing incidence.

Two scale checks matter:

\[
|\eta'(r_b)|\simeq\frac{2Bo}{3}
=0.382^\circ\quad(Bo=0.01).
\]

At that distance, the stand’s reflectance increase is only \(0.00377\). The cap footprint itself projects to about **0.143 px²** at \(r_b=3\) px and \(e=22^\circ\).

For the specified broad room model, \(L=0.35+0.65\max(0,q\cdot N)\), the reflected direction also changes. At the maximum \(3.31^\circ\) slope:

| Elevation | Flat reflected luminance | Far-side change | Near-side change |
|---|---:|---:|---:|
| \(22^\circ\) | 0.06650 | +0.01204 | −0.01025 |
| \(35^\circ\) | 0.03140 | +0.00370 | −0.00290 |

These are reflection-only changes; the transmitted background also contributes. A full-size bright crescent around the bubble would exaggerate this effect.

**For question 2, the affine image follows directly from the refracted parallel bundle.**

Define

\[
\delta=e-\tau,\qquad
\sin\theta_w=\frac{\cos e}{n_l},
\]

\[
T=\tan\tau+\tan\delta,\qquad
K=\frac{\sin e}{\cos\delta}=\cos\tau\,T,
\]

\[
A=\sin\tau+\cos\tau\tan\theta_w,
\qquad
\boxed{D=TA},
\qquad
\boxed{a=\frac{K}{\cos\theta_w}}.
\]

For bubble-centre normal depth \(h\),

\[
\boxed{c_s=L-Dh}.
\]

A tangent sphere has \(h=r_b\). Its image is

\[
\boxed{
\frac{(x'-c_s)^2}{(ar_b)^2}
+\frac{(y'-y_c)^2}{r_b^2}=1
}.
\]

With surface normal \(N\) and forward surface tangent \(H\),

\[
V_w=\cos\theta_w\,N+\sin\theta_w\,H,
\]

\[
U=\sin\theta_w\,N-\cos\theta_w\,H.
\]

The image map sends \(U\) to the axial screen direction with scale \(a\), and the across-tube direction to itself. Hence no cross-axis shear at the centre row. Flat-interface imagery elsewhere has the same property before the cylinder optics; a curved meniscus need not.

| \(e\) | \(\theta_w\) | \(D\) | \(a\) | Current \(p_f=(1+a)/2-D\) |
|---|---:|---:|---:|---:|
| \(10^\circ\) | \(47.613^\circ\) | 0.23066 | 0.25794 | 0.39831 |
| \(22^\circ\) | \(44.058^\circ\) | 0.45457 | 0.52777 | 0.30932 |
| \(35^\circ\) | \(37.906^\circ\) | 0.62450 | 0.78404 | 0.26751 |

For \(r_b=3\) px, positions relative to \(L\):

| \(e\) | Ellipse centre | Ellipse bottom | Ellipse top | Ellipse height | Current disc bottom |
|---|---:|---:|---:|---:|---:|
| \(10^\circ\) | −0.692 | −1.466 | +0.082 | 1.548 | −4.805 |
| \(22^\circ\) | −1.364 | −2.947 | +0.220 | 3.167 | −5.072 |
| \(35^\circ\) | −1.874 | −4.226 | +0.479 | 4.704 | −5.197 |

At the stand, today’s disc extends **2.125 px too low** relative to the full surface-route image.

Ring, core and pinpoint geometry undergo the same affine map. Their lighting must first be evaluated for \(V_w\); squashing today’s lighting preserves the wrong reflected directions.

**For question 3(a), surface transmission attenuates the bubble’s contrast against the underlying image.**

In air-equivalent radiance units,

\[
L_{\rm out}=R\,L_{\rm reflected}+(1-R)L_{\rm underlying},
\]

so, for an unchanged flat surface,

\[
\boxed{\Delta L_{\rm out}=(1-R)\Delta L_{\rm underlying}}.
\]

| \(e\) | Surface reflectance \(R\) | Contrast factor \(1-R\) |
|---|---:|---:|
| \(10^\circ\) | 0.34803 | 0.65197 |
| \(22^\circ\) | 0.11205 | 0.88795 |
| \(35^\circ\) | 0.04343 | 0.95657 |

Apply this to the bubble’s modification of the composed lid. Multiplying its entire RGB value would incorrectly dim the background too. For absolute in-water radiance, the exit radiance factor additionally contains \(1/n_l^2\); entry from the room supplies the reciprocal factor.

**For question 3(b), the TIR ring has a stronger restriction than merely rotating its probe cone.**

Let \(u=\rho/r_b\) be image radius before squash. For a sphere,

\[
u>\frac1{n_l}=\frac34
\]

is the TIR annulus. Its reflected environment direction is

\[
q=(1-2u^2)V_w+
2u\sqrt{1-u^2}
(\cos\varphi\,U+\sin\varphi\,W).
\]

Let \(\theta_c=\arcsin(1/n_l)=48.590^\circ\). The smallest possible incidence angle at the overlying surface is

\[
\boxed{i_{\min}=2\theta_c-\theta_w}.
\]

Because a surface-transmitted view has \(\theta_w<\theta_c\),

\[
i_{\min}>\theta_c.
\]

Thus **every annular ray that reaches the same flat free surface undergoes TIR there**. It cannot directly sample the overhead room.

| \(e\) | Minimum surface incidence from the ring | Critical angle |
|---|---:|---:|
| \(10^\circ\) | \(49.568^\circ\) | \(48.590^\circ\) |
| \(22^\circ\) | \(53.123^\circ\) | \(48.590^\circ\) |
| \(35^\circ\) | \(59.275^\circ\) | \(48.590^\circ\) |

For the existing representative probes,

\[
\mu=\frac9{16},\qquad \beta=\sqrt{1-\mu^2},
\]

\[
q_\pm=-\mu V_w\pm\beta U.
\]

At the stand:

| Probe | \(q\cdot N\) | Consequence |
|---|---:|---|
| Upper screen ring | +0.17071 | If it reaches the surface, incidence \(80.17^\circ\): TIR |
| Lower screen ring | −0.97918 | Travels almost vertically downward |
| Across-ring probes | −0.40423 | Travel downward |

Naively applying the room function to these directions gives upper/lower values \(0.461/0.350\). **That upper enhancement is not transmitted overhead light.**

A useful explicit approximation is:

- Ambient radiance \(0.35\) is supplied through the walls and liquid surroundings.
- The overhead key contributes no direct light to the TIR annulus through the flat lid.
- Secondary reflected scenery is represented by that ambient value.

Then:

| \(e\) | Upper ring after exit transmission | Lower ring after exit transmission |
|---|---:|---:|
| \(10^\circ\) | 0.2282 | 0.2282 |
| \(22^\circ\) | 0.3108 | 0.3108 |
| \(35^\circ\) | 0.3348 | 0.3348 |

These are conditional radiance estimates, not universal upper/lower values. Dark backing can darken the lower side; a bright wall can reverse the asymmetry. TIR redirects a ray—it does not destroy its radiance.

In `fizzLight.ts`, rotating the probes alone is therefore insufficient: a ray meeting an exposed surface must also pass the escape-cone test. The current “open surface means lit” classification misses this distinction.

**For question 3(c), there is no additional geometric rule hiding the lower half.**

For the upper and lower silhouette points of a tangent sphere, the liquid path to the surface is

\[
d_{v,\pm}=\frac{r_b(1\mp\sin\theta_w)}{\cos\theta_w}.
\]

| \(e\) | Upper path, \(r_b=3\) px | Centre path | Lower path | Lower/upper transmission if \(t=0.5\) across 33 px |
|---|---:|---:|---:|---:|
| \(10^\circ\) | 1.163 px | 4.450 px | 7.737 px | 0.871 |
| \(22^\circ\) | 1.272 px | 4.175 px | 7.078 px | 0.885 |
| \(35^\circ\) | 1.466 px | 3.802 px | 6.138 px | 0.907 |

The lower part can fade more in absorbing liquid. In perfectly clear liquid that difference vanishes. Flat-surface Fresnel transmission is uniform across the parallel bundle, so it does not selectively hide the lower part.

The user’s impression is best addressed by the **smaller axial silhouette**, with scene-dependent shading as a secondary effect. Do not cut away a hemisphere or clip the image at \(L\).

**For question 4, use a consistent definition of depth and wall distance.**

Let

\[
h=\text{normal depth below the free surface},
\qquad
w=z_R-z_c,
\]

where \(w\) is measured along tube \(z\), as in the bore coordinates.

For the wall route,

\[
\delta_w=\arcsin\frac{\sin\delta}{n_l},
\qquad
b_w=\sin\tau+\cos\tau\tan\delta_w.
\]

The bubble-centre ray reaches the wet front wall when

\[
\boxed{h>b_ww}.
\]

The surface ray reaches the surface before the wall when

\[
\boxed{h<\frac{w}{A}},
\qquad
A=\sin\tau+\cos\tau\tan\theta_w.
\]

If depth is instead measured along the tube axis, divide both thresholds by \(\cos\tau\).

| \(e\) | \(\delta_w\) | Wall route: \(h/w>\) | Surface route: \(h/w<\) | Both centre routes, \(w=16.5\) px |
|---|---:|---:|---:|---:|
| \(10^\circ\) | −\(2.250^\circ\) | 0.18668 | 0.77369 | \(3.080<h<12.766\) px |
| \(22^\circ\) | \(6.738^\circ\) | 0.34006 | 0.85631 | \(5.611<h<14.129\) px |
| \(35^\circ\) | \(16.317^\circ\) | 0.51019 | 1.01664 | \(8.418<h<16.775\) px |

The brief’s tangent formulas become correct if \(w\) means the **world-horizontal distance to the front contact point**. That distance is

\[
w_H=\frac{w-h\sin\tau}{\cos\tau},
\]

not the tube-coordinate distance behind the wall.

Using the same front-contact image \(S\), the two image centres are

\[
\boxed{c_s-S=T(w-Ah)},
\]

\[
\boxed{c_w-S=\frac{b_ww-h}{\cos\tau}}.
\]

The wall image’s axial semiaxis is approximately

\[
a_wr_b,\qquad a_w=\sec\delta_w.
\]

A concrete stand example:

\[
w=16.5{\rm\,px},\quad h=10{\rm\,px},\quad r_b=3{\rm\,px},
\]

\[
c_s-S=+1.877{\rm\,px},\qquad ar_b=1.583{\rm\,px},
\]

\[
c_w-S=-4.504{\rm\,px},\qquad a_wr_b=3.021{\rm\,px}.
\]

Both images fit completely on their respective sides of \(S\). Their centres are **6.381 px apart**. One smoothly deforming sprite cannot reproduce this case exactly.

For a front-wall tangent sphere, \(w=h=r_b\), the centre’s surface route opens at

\[
e_{\rm open}=
\arccos\!\left[n_l\sin(45^\circ-\tau/2)\right]
=\boxed{33.90^\circ}.
\]

The earlier \(34.11^\circ\) used \(n_l=1.33\). This is a centre-ray threshold; finite-image coverage starts earlier.

**The proposed pivot works algebraically, but its weight needs qualification.**

With pivot \(P=f_x+r_b/2\),

\[
s_q=1+(a-1)f,
\]

\[
c_{\rm draw}=f_x+\frac{(1-a)fr_b}{2}.
\]

At \(f=1\), the existing \(p_f\) gives exactly

\[
c_{\rm draw}=L-Dr_b,\qquad r_{\rm axial}=ar_b.
\]

At partial \(f\), it gives an interpolation. It does not guarantee the parked ellipse is the physical surface image.

For the brief’s convention \(L=S\),

\[
f=\frac{a-D}{2a}.
\]

| \(e\) | Proposed \(f\) | Resulting \(s_q\) |
|---|---:|---:|
| \(10^\circ\) | 0.0529 | 0.9608 |
| \(22^\circ\) | 0.0694 | 0.9673 |
| \(35^\circ\) | 0.1017 | 0.9780 |

That near-round result can suit a wall-dominated bubble, but it should not be described as the surface ellipse. Also distinguish the renderer’s normalized “front” label from physical centre distance: a contained front-wall tangent sphere has \(w=r_b\), not zero.

A better inexpensive weight compares the two routes’ visible projected areas. Define the circular-segment fraction

\[
C(q)=
\begin{cases}
0,&q\le-1,\\
\frac12+\frac{\arcsin q+q\sqrt{1-q^2}}{\pi},&|q|<1,\\
1,&q\ge1.
\end{cases}
\]

Then

\[
F_s=C\!\left(\frac{c_s-S}{ar_b}\right),
\qquad
F_w=C\!\left(\frac{S-c_w}{a_wr_b}\right),
\]

\[
\boxed{\beta=\frac{aF_s}{aF_s+a_wF_w}}.
\]

This is a projected-area proxy for choosing one sprite, not a probability that the bubble has one viewing path.

For front-wall tangent foam:

| \(e\) | Surface image visible fraction \(F_s\) | Wall image visible fraction \(F_w\) | Surface area weight \(\beta\) |
|---|---:|---:|---:|
| \(10^\circ\) | 0.3721 | 0.9605 | 0.0908 |
| \(22^\circ\) | 0.4214 | 0.8933 | 0.1982 |
| \(35^\circ\) | 0.5084 | 0.7948 | 0.3249 |

For a few-dozen-flop implementation, clamp \(q\) to \([-1,1]\) and use

\[
\boxed{
C(q)\approx
\frac12+\frac2\pi q+
\left(\frac12-\frac2\pi\right)q^3
}
\]

with maximum absolute fraction error **0.00875**.

Precompute \(a,a_w,A,T,b_w\), their required reciprocals, and inverse radii for the existing size classes. Two cubic evaluations and one division produce \(\beta\); no per-bubble trig or square roots are required.

Use \(\beta\) to interpolate geometry and lighting together. With physical centres available, a simple continuous approximation is

\[
c_{\rm draw}=(1-\beta)c_w+\beta c_s,
\]

\[
r_{\rm axial}=
\big[(1-\beta)a_w+\beta a\big]r_b.
\]

Keeping the existing pivot and substituting \(f=\beta\) is a smaller renderer change, but retains its artistic placement.

Crucially, compute \(h\) from physical state or a documented conversion. Today’s `fx` already contains image-placement offsets; \((L-f_x)\cos\tau\) is not automatically physical normal depth. Keep bore and lid containment masks independently of this weight.

**For question 5, decide whether \(k_p\) scales coordinates or fades an effect.**

If it literally scales the surface image axially about \(S\),

\[
x'_{\rm draw}=S+k_p(x'_{\rm phys}-S),
\]

then consistency requires

\[
\boxed{
c_{s,\rm draw}=S+k_p(c_s-S),\qquad
a_{\rm draw}=k_pa
}.
\]

The centre, ring, core, pinpoint and support bounds all receive that map.

If \(k_p\) only adjusts the lid’s presentation, retain physical \(a,D,\theta_w,R\), place the bubble against the presented level, and explicitly fade its surface contribution when the lid disappears. That is an artistic placement convention, not a new refractive index.

I would avoid

\[
a_{\rm draw}=1+(a-1)k_p.
\]

It has no optical interpretation; at \(k_p=1.2,\ a\to0\), it becomes negative.

As \(e\to0^+\),

\[
a\to0,\qquad D\to0,\qquad 1-R\to0.
\]

The surface image loses both projected area and contrast. Fade it away with proper subpixel coverage. Retain a wall-route contribution only where that route exists. Do not impose a minimum bright round surface bubble or normalize away the disappearance.

**For question 6, the pinpoint should move inward and weaken.**

For a compact key directly overhead, its in-water direction remains \(N\). The bubble reflection normal is

\[
H_b=\frac{N+V_w}{|N+V_w|}.
\]

Consequently,

\[
\frac{\rho_{\rm pin}}{r_b}=\sin(\theta_w/2),
\]

\[
\boxed{x'_{\rm pin}-c_s=ar_b\sin(\theta_w/2)},\qquad y'_{\rm pin}=y_c.
\]

The bubble’s reflection coefficient is water-to-air Fresnel at incidence \(\theta_w/2\).

| \(e\) | Unsquashed pinpoint radius \(\rho_{\rm pin}/r_b\) | Axial offset, \(r_b=3\) px | Bubble Fresnel | Relative to \(F_{\rm ref}=0.0463394\) | Including overhead entry and view exit |
|---|---:|---:|---:|---:|---:|
| \(10^\circ\) | 0.40365 | +0.312 px | 0.02196 | 0.4738 | 0.3026 |
| \(22^\circ\) | 0.37508 | +0.594 px | 0.02147 | 0.4634 | 0.4031 |
| \(35^\circ\) | 0.32479 | +0.764 px | 0.02094 | 0.4519 | 0.4234 |

The final column includes normal-incidence key entry transmission

\[
1-R(0)=\frac{48}{49}=0.97959
\]

and the surface-view transmission. Absorption further reduces it. A broad upward illumination lobe produces a broad reflection; a distinct pinpoint assumes a compact key.

At the stand, the current \(77^\circ\) light/view calibration puts the unsquashed reflection at

\[
r_b\sin38.5^\circ=1.868{\rm\,px}
\quad(r_b=3).
\]

Simply squashing that gives \(0.986\) px, still too far out compared with the correct **0.594 px**.

For the remaining raster decisions:

| Feature | Useful treatment at 3–8 px diameter |
|---|---|
| Ring thickness | The physical TIR annulus has radial width \(r_b/4\). At \(r_b=3\) px and the stand, its axial thickness is about **0.396 px**. Preserve coverage instead of restoring a 1 px axial rim after squash. |
| Core | A weak, transparent core is a reasonable approximation. Its physical brightness depends on the refracted background; reaching the surface does not require a black core or exactly zero tint. |
| Existing core fade | `sk = clr/(2*r)` does not actually vanish for parked foam: current placement gives approximately **0.345** at the stand. Treat it as an artistic fade, not physical depth. |
| Surface composition | Preserve the lid’s reflected contribution while attenuating the bubble’s contrast. Unveiled foam currently bypasses that optical loss. |
| Upper/lower shading | Use a modest scene-dependent asymmetry. Do not encode “upper bright, lower absent” as a consequence of surface refraction. |
| Cap crescent | Omit initially: its strongest slopes occupy a subpixel footprint. |
| Firmware memory | Store pose constants, size reciprocals and any optional coverage table in fixed-capacity storage; no per-bubble allocation. |

Numerical verification: 30,000 sampled plane-ray projections agreed with the affine formula within \(5.4\times10^{-15}\) px in float64. Sampled annular reflections respected the analytic escape-cone bound. Calculations ran under `/tmp`; this review wrote no repository files.