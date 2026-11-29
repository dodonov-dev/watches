**PART 1 — Committed review: `dd0e5bf..478d06f`**

CRITICAL: none.  
HIGH: none.

**MEDIUM — Independent pose keys can collapse the lid at positive elevation.**  
`sim/src/render.ts:2421`; `firmware/src/render.cpp:5706`.

- **Input:** vertical, `viewElevation=0.05°`, H=51, glassWall=6.5, contactAngle=60°, half full, non-free liquid. Initialise τ=−30°, then render −29.964° → −29.963°. Fractional elevations are accepted.
- The held keys change from `(−0.5234375, 0.5244140625)` to `(−0.5234375, 0.5234375)`. Consequently, keyed `tg` changes **0.00130254 → 0**, and `lidK` becomes zero despite positive actual elevation.
- Row 7’s lid height changes **0.33663 → 0 px**; row 1’s front changes **268.54248 → 268 px**. With digits, ticks, bubbles and traces disabled, the simulator changes **548 pixels**, maximum **65.8/255**, for **0.001°** of motion.
- **Fix:** use the bounded presentation fade/gain directly instead of dividing by independently quantised, nearly cancelling slopes. Preserve positive viewing elevation when constructing the keyed angle pair. Add this positive, near-zero-elevation render regression; the existing frame sweep uses e=20°.

No additional medium findings. No new firmware allocation, per-frame double arithmetic, cache invalidation or per-tube ownership violation found.

Validation: **564 simulator/native frames passed**, maximum channel difference **9/255**; law/row parity and **5,099 foam coefficients passed**; four selected lid stepper jobs passed. ASan/UBSan passed with LeakSanitizer disabled because it cannot operate under this environment’s ptrace. Repository untouched; builds and calculations stayed under `/tmp`.

**PART 2 — Proposed surface warp and lighting**

Independent float64 Snell trace: specified stand pose and dish, glass index **1.5**, including both glass walls. `u=0…1` runs from front to back contact image. Magnifications below are image/source; positive axial displacement is upward, toward the back contact line.

**(a) Warp**

**Full wet weight is substantially wrong for this dish.** The concave surface contributes a diverging lens; the result need not lie between dry and fully submerged images.

Centre-row results, marks on the **outer rear wall**:

| u | Across magnification | Along-tube magnification | Axial displacement from dry image |
|---:|---:|---:|---:|
| .25 | .703 | .372 | +9.12 px |
| .50 | .764 | .558 | +4.99 px |
| .75 | .802 | .685 | +2.81 px |
| .90 | .819 | .743 | +1.95 px |

Physical dry/wet cylinder baselines: across **.808 / 1.814**; along **1 / 1**; wet displacement from dry **−1.49 px**.

The renderer’s board preset uses `digitDryLens=.1`, `bottomLens=.473`. At the axis, `markWarp` therefore gives **1.111 / 1.898** magnification. Relative to dry:

- Renderer full wet: **1.708× wider**.
- Surface trace: **.871 / .946 / .993 / 1.014×** at the four positions above.

Thus full wet exaggerates central width by roughly **68–96% after preserving the renderer’s dry calibration**.

Rear-mark placement matters: on the **inner** rear wall, the corresponding axial shifts are **+6.54 / +2.93 / +1.08 / +0.37 px**. The conclusion survives either placement.

The renderer’s axial parallax is transient and settles to **zero**; its wet value is merely dry/`liquidIor` (`physics.ts:502–527`). Increasing wet share cannot produce the static upward displacement or axial compression above.

**Cheap compromise:** use **`w_lid≈0.1` for the lateral blend**, separately from axial displacement. A whole-lid fit gives approximately **.065**, preserving the existing dry map and using a tangent backing plane with transmission weighting. This remains an approximation: central compression and side distortions require different weights. No single dry/wet interpolation reproduces the axial optics.

**(b) Light**

**Back-and-side emphasis is plausible; the proposed angular mask is an artistic illumination assumption.** The vial supports broad reflections, but its bright front rim also shows that “front dark” is not universal.

At the visible contact ring, including the front-glass change of viewing direction:

| Position | Surface Fresnel reflectance | Reflected direction’s elevation inside bore |
|---|---:|---:|
| Back | 2.57% | 73.9° |
| Back/side, 45° | 3.26% | 52.1° |
| Side | 7.30% | 25.7° |

The side samples room light; the back can sample a broad overhead light. A narrow exactly vertical key is **16° away** from the back’s reflected direction. Equal incident room radiance makes the side about **2.8×** stronger than the back. The central front contact point faces away from the direct surface-view ray.

A Fresnel-weighted version is

\[
G_F=g(\rho\cos\theta)\,W(y,z)\,F(c)\,L_{\rm room+key}(R),
\quad c=N\cdot V_{\rm bore},\quad R=2cN-V_{\rm bore}.
\]

Apply visibility separately; use the viewing direction **after front-glass refraction**. Fresnel weights reflected radiance, rather than selecting which wall is illuminated. [Fresnel/refraction reference](https://www.pbr-book.org/4ed/Reflection_Models/Specular_Reflection_and_Transmission).

Cheap approximation:

\[
F(c)\approx0.02037+0.97963(1-c)^5.
\]

At the sampled back/sides, its error contributes **<1/255** with `surfaceBlick=.45`, before artistic renormalisation. Exact Fresnel versus this approximation is negligible at 3–8 px; the **side/back intensity ratio** remains visible.

**Centre-plane `z_c(u)` mapped onto each chord:** tolerable for a broad glow, inaccurate for positioning highlights. At the specified pose:

- `b/r=.5`: projected position error up to **0.50 px**.
- `b/r=.9`: up to **1.12 px** in a **6.20 px** lid; proposed light weight differs by **.23** at `u=.1`.

A better cached calculation costs one quadratic intersection per row/sample. With normalised chord `P(t)=F+t(B−F)`, `w=(s_B−s_F)/r`, and cap radius `A=1/cosθ`, solve

\[
|P(t)|^2+[A-h_m-w(u-t)]^2=A^2
\]

for the first visible cap intersection. This removes the centre-plane substitution without adding per-pixel tracing.