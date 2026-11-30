**Verdict: (c).** Continue the wet/dry contact boundary outward, with reflected wall imagery above it and a narrow meniscus image **below** it. A dry-wall TIR bounce does **not** produce an extension of the lid’s upper face. The weaker path involving an additional outer-wall reflection does not join the lens tip or converge to the front endpoint.

All positions below are px relative to the contact-ring height; positive = upward. \(e=22^\circ\), \(r=18.5\), \(R_o=25\), \(n_l=1.333\), \(n_g=1.5\), \(\theta=50^\circ\). Physical geometry, before presentation fade/gain.

**Geometry correction.** The brief’s outer-end height of approximately −0.6 px belongs to the earlier radius configuration.

| \(\tau\) | \(\delta=e-\tau\) | \(b_L\) | \(b_L/r\) | \(b_{\rm glass}\) | \(s_F(b_L)\) |
|---:|---:|---:|---:|---:|---:|
| 0° | 22° | 25.000 | 1.351351 | 25.000 | +2.550 |
| 13° | 9° | 24.795 | 1.340290 | 25.000 | +1.622 |
| 30° | −8° | 24.767 | 1.338743 | 25.000 | +2.043 |

\[
h_m=\frac{r\cos\theta}{1+\sin\theta}=6.73345.
\]

**1. After the dry-wall reflection.** Use the existing thick-cylinder quantities:

\[
p=\sin\delta,\quad C=\cos\delta,\quad
G=\sqrt{n_g^2-p^2},\quad W=\sqrt{n_l^2-p^2},\quad J=Cb.
\]

At every cylindrical interface, axial optical momentum \(p\) and transverse angular momentum \(J\) remain conserved.

\[
n_g^2\sin^2 i_{\rm inner}=p^2+(J/r)^2>1
\quad\Longleftrightarrow\quad |b|>r.
\]

The reflected ray stays in glass. Its next encounter is the **outer wall**, where

\[
n_g^2\sin^2 i_{\rm outer}=p^2+(J/R_o)^2<1
\qquad(|b|<R_o).
\]

Thus it can exit into the exterior. It exits moving radially outward; it does not subsequently intersect the bore. TIR means unit reflection into the incident medium, not transmission into the bore. [Fresnel equations and TIR](https://interactivetextbooks.tudelft.nl/tn2421/content/Chap1_Basics/Basics_2022_01Clean.html).

| Path | Image |
|---|---|
| Outer transmission → dry-inner TIR → outer transmission | Exterior scene reflected by the inner wall |
| Same path, but reflection at the second outer encounter | A weaker ray returning to another inner-wall point |
| Any number of dry cylindrical reflections | Still cannot enter bore air for \(|b|>r\) |
| Later encounter with a wet inner-wall point | Can enter liquid for \(|b|<b_L\); approaches the meniscus from below |

**There is no mirrored upper-face back-contact function \(s_{B,\mathrm{mirror}}(b)\) for the proposed single-TIR route.**

The band “between \(s_F\) and the ring” also disappears where \(s_F>0\). At the stand, \(s_F=0\) at \(b/r=1.28994\).

**The first secondary contact image.** This is computable cheaply, but is a different wall contact—not the lid’s back edge.

Let \(F=(Y_F,Z_F)\), with \(s_\alpha,c_\alpha,h_g,\ell_g,A_g\) from `astra-model2.md`. All following vectors are transverse \((y,z)\):

\[
d=(-s_\alpha,-c_\alpha),
\qquad
d_1=d+2\frac{h_g}{r^2}F,
\]
\[
E=F+\ell_gd_1,\qquad
d_2=d_1-2\frac{E\cdot d_1}{R_o^2}E,
\qquad F_2=E+\ell_gd_2,
\]
\[
\boxed{s_G=-Z_2\tan\tau+A_g+2\ell_g\,p/G.}
\]

The first encounter is dry and the second wet when \(s_F<s<s_G\). The second encounter then reveals liquid/body imagery; only a narrow part encounters the meniscus.

| \(b/r\) | \(s_F,\tau=0\) | \(s_G,\tau=0\) | \(s_F,\tau=13\) | \(s_G,\tau=13\) | \(s_F,\tau=30\) | \(s_G,\tau=30\) |
|---:|---:|---:|---:|---:|---:|---:|
| 1.00 | −4.783 | −0.763 | −3.977 | −0.608 | −3.736 | −0.939 |
| 1.05 | −4.301 | −0.185 | −3.507 | +0.085 | −3.213 | −0.005 |
| 1.10 | −3.755 | +0.468 | −2.978 | +0.848 | −2.628 | +0.995 |
| 1.15 | −3.131 | +1.216 | −2.376 | +1.693 | −1.969 | +2.064 |
| 1.20 | −2.400 | +2.089 | −1.677 | +2.635 | −1.212 | +3.197 |
| Each pose’s \(b_L/r\) | +2.550 | +7.649 | +1.622 | +6.331 | +2.043 | +6.520 |

At the stand:

- At \(b=r\), \(s_G-s_F=3.369\) px: the secondary image does not start at the lens tip.
- At \(b=b_L\), \(s_G-s_F=4.709\) px: it does not meet the front endpoint.
- Its transmitted liquid contribution vanishes at \(b_L\).

**2. Meniscus outline inside and outside the bore.** The direct upper face remains

\[
\boxed{s_{\rm bottom}=s_F,\qquad s_{\rm top}=s_B}
\quad(|b|<r,\ s_B>s_F).
\]

The sheared cap is convex along every bore chord. A ray entering through the dry front wall encounters its upper face precisely within this interval. The front wall hides the lower projected part of the dish. Consequently, the \(6.733\)-px capillary rise changes the surface shape and normals, but adds **no extra rise** to contact lines already referenced to the contact ring.

There is also a distinct surface image through the **wet** front wall, below \(s_F\).

For either bore medium, define \(N=\sqrt{n^2-p^2}\), with \(n=1\) for air or \(n=n_l\) for liquid:

\[
\beta=\frac{Cb}{N},\quad h=\sqrt{r^2-\beta^2},
\]
\[
D=\frac{-hF+\beta(Z_F,-Y_F)}{r^2},
\qquad m=\frac pN-\tan\tau\,D_z,
\]
\[
a=\frac r{\cos\theta},\qquad a_h=\sqrt{a^2-r^2}=a-h_m.
\]

The projected cap along the chord, \(0\le t\le2h\), has the cancellation-resistant form

\[
\boxed{
H_n(t)=s_F+mt+
\frac{t(t-2h)}
{a_h+\sqrt{a_h^2+t(2h-t)}}.
}
\]

Its endpoints are the contact images. Its minimum is at

\[
t_*=\operatorname{clamp}\!\left(
h-\frac{m\sqrt{a^2-\beta^2}}{\sqrt{1+m^2}},
\,0,\,2h\right).
\]

For the liquid route:

\[
\boxed{s_U=H_{n_l}(t_*),\qquad
\text{meniscus underside interval }[s_U,s_F].}
\]

If \(s_U=s_F\), that interval is empty. This is an image from below; it must not use the upper lid’s transmission/absorption law.

Stand-pose outlines:

| \(b/r\) | Underside bottom \(s_U\) | Shared contact \(s_F\) | Upper-face top \(s_B\) | Upper-face height |
|---:|---:|---:|---:|---:|
| 0.85 | −5.935 | −5.122 | +2.402 | 7.524 |
| 0.90 | −5.462 | −4.778 | +1.418 | 6.197 |
| 0.95 | −4.951 | −4.398 | −0.003 | 4.395 |
| 0.98 | −4.625 | −4.151 | −1.390 | 2.761 |
| 0.99 | −4.513 | −4.065 | −2.128 | 1.937 |
| 1.00 | −4.398 | −3.977 | −3.977 | 0 |

The upper face pinches closed. The combined surface image retains a **0.421-px underside strip** at that row.

| \(b/r\) | Underside height, \(\tau=0\) | \(\tau=13\) | \(\tau=30\) |
|---:|---:|---:|---:|
| 1.00 | 0.756 | 0.421 | 0.083 |
| 1.05 | 0.595 | 0.294 | 0.034 |
| 1.10 | 0.435 | 0.176 | 0.004 |
| 1.15 | 0.282 | 0.077 | 0 |
| 1.20 | 0.144 | 0.011 | 0 |
| Each pose’s \(b_L/r\) | 0 | 0 | 0 |

| \(\tau\) | Underside disappears at \(b/r\) | Distance inside \(b_L\), px |
|---:|---:|---:|
| 0° | 1.293006 | 1.079 |
| 13° | 1.225497 | 2.124 |
| 30° | 1.124365 | 3.966 |

At these side rows the underside encounter is itself **water–air TIR**: it reflects submerged imagery. It is not a transmitted view of the room through the meniscus.

**3. Drawing and weight.**

| Region | Draw |
|---|---|
| \(|b|<r,\ s_F<s<s_B\) | Existing upper lid: fill, surface reflection, back rim |
| \(|b|<b_L,\ s_U<s<s_F\) | Narrow reflected meniscus image within the body; absorption along its liquid path |
| \(r<|b|<b_L,\ s=s_F\) | Continue the wet/dry boundary from the lens tip toward the outer front endpoint |
| \(r<|b|<b_{\rm glass},\ s>s_F\) | Reflected exterior/wall imagery; no upper-lid fill |
| Optional secondary branch | Weak contact image at \(s_G\), with its own liquid/meniscus shading |

The continuous **liquid-plus-upper-lid envelope** is already

\[
s_{\rm envelope}(b)=
\begin{cases}
s_B(b),& |b|\le r,\\
s_F(b),& r<|b|\le b_L.
\end{cases}
\]

Carrying the contour/contrast across the second branch can make the perceived outline continue outward. Filling above \(s_F\) with the lid’s colour would invent surface coverage.

For scalar unpolarized Fresnel shading, let \(R_o^{F}\) be outer-interface reflectance and \(T_{gw}\) wet-inner transmission:

\[
c_o=\sqrt{1-(b/R_o)^2},\qquad
R_o^{F}=\operatorname{Fresnel}(1,n_g,Cc_o),
\]
\[
T_{gw}=1-\operatorname{Fresnel}
\left(n_g,n_l,\frac{Gh_g}{n_gr}\right).
\]

Useful approximate throughput coefficients:

\[
w_{\rm exterior}\simeq(1-R_o^{F})^2,
\qquad
w_{\rm secondary,entry}\simeq
(1-R_o^{F})R_o^{F}T_{gw}.
\]

The second coefficient is **before** subsequent liquid absorption and exit losses; neither coefficient is a white-light opacity. Products of averaged Fresnel coefficients are a scalar-renderer approximation.

Stand:

| \(b/r\) | \(R_o^{F}\) | \(w_{\rm exterior}\) | \(w_{\rm secondary,entry}\) | Secondary meniscus height, px |
|---:|---:|---:|---:|---:|
| 1.00 | .0548 | .8933 | .0515 | .598 |
| 1.05 | .0608 | .8821 | .0566 | .470 |
| 1.10 | .0697 | .8655 | .0641 | .343 |
| 1.15 | .0834 | .8401 | .0752 | .220 |
| 1.20 | .1061 | .7991 | .0923 | .107 |
| 1.340290 | .4970 | .2530 | 0 | 0 |

Secondary meniscus bounds use the same \(H_n\) formula with \(F\to F_2\), \(A_g\to A_g+2\ell_gp/G\); clip to \(s>s_F\).

There is no universal “meniscus twice × glass twice” transmission factor:

- The principal dry-wall mirror path crosses **no meniscus**.
- The side underside path **reflects** at the meniscus, with \(R=1\) here.
- Its brightness requires the reflected scene and liquid attenuation, approximately \(\prod T_i\,e^{-\mu L}\).
- A bright rim on clear liquid need not remain bright on absorbing ink.

For the cheapest implementation: retain the direct lid, continue the contact boundary, and coverage-integrate the below-contact strip. Omit the secondary ghost unless its separate image is wanted. Do not expand a 0.01–0.4-px physical strip into a fully covered pixel.

Build \(s_U\) and any optional secondary bounds with the existing pose-keyed rows; square roots only after pose trigonometry. Preallocate maximum row storage. Apply the same presentation transform to every boundary:

\[
s_{\rm draw}=\mathrm{ring}+k\,s.
\]

**Verification:** 10,000 independent 3D traces; maximum position/minimum error \(2.9\times10^{-13}\) px. Float32 checks: 10,614 row/pose combinations, maximum tested error \(3.0\times10^{-6}\) px. All tracer files were written and run under `/tmp`; this analysis wrote no repository files.