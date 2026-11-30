**Result:** fade the existing light with `min(1, lidFade)`. Keep the side reflection. The central surface image is approximately dry width; wet-sized exceptions exist in narrow, strongly distorted regions. Increasing one uniform lid weight cannot reproduce them.

**1. Light**

`T_geo` is a screen-coordinate slope, not `sin α`:

\[
T_{\rm geo}=\frac{\sin(\tau+\delta)}{\cos\tau\cos\delta}.
\]

At fixed \(e=22^\circ\), changing \(\tau\) does **not** lower the physical eye elevation over a level surface. `lidFade` is presentation geometry.

If an effective elevation is needed:

\[
\boxed{\sin\alpha_{\rm eff}
=\operatorname{clamp}\!\left(k\sin(\tau+\delta),0,1\right)},\qquad k=\texttt{lidFade}.
\]

Do not use `k*T_geo`: at \(\tau=-30^\circ\), it implies **57.5°**, versus **26.7°** with the coordinate correction.

For an ideal dish whose maximum normal tilt is \(\phi_{\max}=90^\circ-\theta\):

\[
\phi_* =45^\circ-\alpha/2,\qquad
\boxed{\alpha_c=2\theta-90^\circ}.
\]

The vertical point key leaves the dish when \(\alpha<\alpha_c\).

| \(\theta\) | \(\phi_{\max}\) | Key leaves below \(\alpha_c\) | At \(\alpha=22^\circ\) |
|---:|---:|---:|---|
| 50° | 40° | 10° | Highlight available |
| 64° | 26° | 38° | No vertical point-key highlight |

A finite lamp does not necessarily dim the resolved highlight’s peak: its footprint moves and is clipped. For a uniform circular lamp of angular radius \(\beta\), a local straight-edge approximation gives the surviving fraction:

\[
t=\operatorname{clamp}\!\left(\frac{\alpha-\alpha_c}{\beta},-1,1\right),\qquad
C(t)=\frac{\arccos(-t)+t\sqrt{1-t^2}}{\pi}.
\]

- No overlap: \(\alpha\le\alpha_c-\beta\).
- Full overlap: \(\alpha\ge\alpha_c+\beta\).
- Near disappearance: overlap \(\propto(\alpha-\alpha_c+\beta)^{3/2}\).
- Cheap approximation: \(C(t)\approx S((t+1)/2)\), where \(S(x)=x^2(3-2x)\).

Lamp size is unspecified; no unique physical fade rate follows.

**The renderer’s sheared cap differs from the ideal dish.** Its back-rim normal tilt relative to world up is

\[
\phi_B=\arctan(\tan\tau+\cot\theta)-\tau.
\]

At \(\tau=13^\circ\): **33.936° / 22.701°**, for \(\theta=50^\circ/64^\circ\); the vertical key requires **34°**. For \(\theta=50^\circ\), the point highlight exits at **\(\tau=12.874^\circ\)**. The \(\theta=64^\circ\) cap never reaches 34° over these poses. Away from the centre, use the viewing direction **after front-glass refraction**.

For room reflection:

\[
c=N\cdot V_{\rm bore},\qquad R=2cN-V_{\rm bore},\qquad
L_{\rm reflected}=F(c)L_{\rm room}(R).
\]

[Reflection, refraction and Fresnel equations](https://www.pbr-book.org/4ed/Reflection_Models/Specular_Reflection_and_Transmission).

| Flat-surface eye elevation | 22° | 10° | 2° | 0° |
|---|---:|---:|---:|---:|
| Air–water Fresnel | .112 | .348 | .804 | 1 |

A dim horizon can outweigh the Fresnel increase; a uniformly lit room cannot. Nor does every meniscus reflection approach the horizon: the ideal back-rim reflected elevation is \(\alpha+2\phi_{\max}\), approaching **80° / 52°** for these contact angles.

**Recommended cheap law:**

```c
float g = fminf(1.0f, lidFade);
float blickK = g * fmaxf(keyRow, sideRow) * lightScale;
```

One float32 scalar per frame; no additional table. This is a presentation fade, not a Fresnel law.

| \(\tau\) | \(k\) | Drawn slope \(kT_{\rm geo}\) | \(\alpha_{\rm eff}\) | Peak mask × \(g\), θ50 | Peak mask × \(g\), θ64 |
|---:|---:|---:|---:|---:|---:|
| −30° | 1.2000 | .8431 | 26.71° | 1.0000 | .8292 |
| 0° | 1.0000 | .4040 | 22.00° | 1.0000 | .8292 |
| 13° | 1.0000 | .3893 | 22.00° | 1.0000 | .8292 |
| 20° | .9259 | .3693 | 20.30° | .9259 | .7678 |
| 30° | .5000 | .2184 | 10.80° | .5000 | .4146 |
| 40° | .0741 | .0381 | 1.59° | .0741 | .0614 |

Peak masks exclude `blickRow`, coverage and dimming. Their unfaded values are **1 / .8292**.

The side term `0.5*(b/r)^4` should receive **the same presentation fade**, but **not the overhead-key availability gate**. If modelling a particular lamp, gate the key before `max(key, side)`.

Existing subpixel attenuation already matters: `a = strokeA*min(1,w)` and coverage introduce approximately **\(w^2\)** attenuation for a contained sliver. The missing attenuation is principally while the shrinking lid remains resolved.

**2. Across magnification**

Trace assumptions: \(r=18.5,\ R_o=25,\ n_g=1.5,\ n_l=1.333,\ \theta=50^\circ,\ e=22^\circ,\tau=13^\circ\); renderer’s sheared spherical cap; both glass walls.

Here \(u=0…1\) spans each row’s front/back contact images. Main table uses the outer rear wall’s Cartesian source coordinates, consistent with review 6:

\[
J=\frac{\partial(X_{\rm source},Y_{\rm source})}{\partial(s,b)},\qquad
M=(J^{-1})_{bb}.
\]

Thus \(M\) measures horizontal image displacement for a horizontal source mark at fixed source height; it includes the effect of shear.

| \(b/r\) | Physical dry \(M_d\) | Physical wet \(M_w\) | Renderer dry | Renderer wet |
|---:|---:|---:|---:|---:|
| 0 | .8081 | 1.8140 | 1.1111 | 1.8975 |
| .5 | .7480 | 1.8033 | 1.0644 | 1.4011 |
| .8 | .6284 | 1.7581 | .9989 | .9950 |

The last two columns are **local magnifications**, not whole-mark widths.

| \(b/r\) | \(u\) | Surface \(M\) | \(M/M_d\) | \(M/M_w\) | Required renderer share \(w_*\) |
|---:|---:|---:|---:|---:|---:|
| 0 | .25 | .7124 | .8816 | .3927 | −.324 |
| 0 | .50 | .7653 | .9470 | .4219 | −.135 |
| 0 | .75 | .7995 | .9893 | .4407 | −.026 |
| 0 | .90 | .8151 | 1.0087 | .4494 | .021 |
| .5 | .25 | .6598 | .8821 | .3659 | −.556 |
| .5 | .50 | .7166 | .9581 | .3974 | −.182 |
| .5 | .75 | .7520 | 1.0053 | .4170 | .022 |
| .5 | .90 | .7677 | 1.0264 | .4257 | .107 |
| .8 | .25 | .5954 | .9475 | .3387 | 14.068 |
| .8 | .50 | .6399 | 1.0184 | .3640 | −4.582 |
| .8 | .75 | .6639 | 1.0565 | .3776 | −13.581 |
| .8 | .90 | .6738 | 1.0722 | .3833 | −17.115 |

Shares preserve the renderer’s dry calibration. Values outside **[0,1] mean no exact match**. The nearest allowed share is their clamp: principally **0**, with **.02–.11** near the back on central rows.

The front of the main lid is **more compressed**, not more wet-sized: at \(u=.01\), \(M=.611/.543/.410\) for \(b/r=0/.5/.8\).

**Why the renderer cannot match the sides by changing share**

For positive lens strength \(l\), `markWarp` gives

\[
Y_l(b)=(1-l)b+l\frac{b^3}{25.5^2},\qquad
D_l(b)=\frac{dY_l}{db}=1-l+3l(b/25.5)^2.
\]

A column’s constant share \(w\) produces

\[
\boxed{M_{\rm render}(b,w)=
\frac1{D_{.1}(b)+w[D_{.473}(b)-D_{.1}(b)]}}.
\]

For desired physical ratio \(q=M/M_d\):

\[
\boxed{w_*=
\frac{D_{.1}(b)(1/q-1)}
{D_{.473}(b)-D_{.1}(b)}}.
\]

The denominator vanishes at

\[
|b|=25.5/\sqrt3=14.7224,\qquad |b|/r=.7958.
\]

At approximately **80% of the bore radius**, share has essentially **no local width authority**. Farther out, increasing wet share **reduces** local magnification. Do not divide near this zero or interpret clamping as a successful optical fit.

Also, lid-row weight is not column share:

\[
w_{\rm col}=\frac{N_{\rm wet}+w_{\rm lid}N_{\rm lid}}{H},\qquad
\boxed{w_{\rm lid}=\frac{Hw_*-N_{\rm wet}}{N_{\rm lid}}}.
\]

With \(H=51\), at most **37** rows contain a lid. Their present `26/256` contribution adds at most **.0737** to column share. With no body contribution, that changes central width by at most **+3.15%**.

**Where wet-sized exceptions occur**

| Region | Example | Result |
|---|---|---|
| Outer rear-wall source near side | \(b/r=.95,\ u=.25\) | \(M=1.313\); dry=.663, wet=1.681: closer to wet |
| Same ray, external flat backing | Same position | Rear glass→air TIR: no direct backing image |
| Flat backing tangent at \(z=-25\) | \(b/r=.95,\ u=.50\) | \(M=1.739\); dry=.093, wet=2.358: closer to wet, strongly sheared |
| Below front contact, reflected underside | Centre, 1.90 px below front | \(M=1.356\), **1.678× dry / .748× wet** |

The side examples occupy a lid only **4.40 px** high. They are local distortions, not a uniformly enlarged continuation. A wrapped mark also requires an arc-length source coordinate; projected \(Y\) exaggerates apparent magnification near the cylinder’s side.

Backing placement changes even moderate off-axis results. For a tangent flat backing:

| \(b/r\) | \(M\), \(u=.25/.50/.75/.90\) | Relative to local dry |
|---:|---|---|
| .5 | .707 / .733 / .755 / .766 | 1.037 / 1.075 / 1.107 / 1.123 |
| .8 | .831 / .661 / .625 / .616 | 2.276 / 1.808 / 1.712 / 1.686 |

These remain closer to the corresponding **physical dry** magnification than to wet. “Approximately dry everywhere” is nevertheless too broad.

**Front band:** above the front contact, the main table already includes **glass → air → surface → liquid**. Immediately below it, the route starts **glass → liquid → underside of surface**. Sampled surface encounters totally reflect; they do not transmit into air.

| \(b/r\) | Depth of underside-reflection band below front |
|---:|---:|
| 0 | 1.979 px |
| .5 | 1.563 px |
| .8 | .938 px |
| .95 | .552 px |

The centre example at **1.90 px** has equivalent calibrated column share **.975**. It lies below the lid’s front boundary, so increasing `LID_WARP_W26` cannot control it. Most of this band is more compressed; wet-like magnification appears near its lower transition.

**Implementation conclusion:** retain a small central lid weight; a single larger weight cannot match central compression, side shear and the underside-reflection band. The supplied scalar/warp formulas require only float32 arithmetic and existing per-frame values; no new runtime allocation.

**Verification:** scripts ran under `/tmp`; no repository writes by this analysis. Across-magnification finite differences at \(10^{-3}\) versus \(10^{-4}\) px differed by at most **\(8.3\times10^{-6}\)** over the checked samples.