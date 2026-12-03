## A. Dark contour colour

**Physics.**  
(i) The cap seen from air reflects its surroundings increasingly at grazing incidence; its outer interface does **not** undergo liquid-to-air total internal reflection. Film interference can suppress reflection, but does not make the film an opaque black object.  
(ii) The submerged cavity and (iii) body bubbles can show total internal reflection at their liquid–air boundary: a mirror, not intrinsically a black rim. Its colour depends on what that mirror sees and absorption along the liquid paths.  
A dark room can give neutral black; a lit back viewed through absorbing liquid gives a coloured dark. Bulk liquid colour is generally inappropriate for the dry cap. [Fresnel reference](https://www.pbr-book.org/4ed/Reflection_Models/Specular_Reflection_and_Transmission), [thin-film reference](https://sciencedemonstrations.fas.harvard.edu/presentations/thin-film-interference).

**Drawable model.** Use this explicitly approximate environment model, rather than calling `0.35 × liquid` physically derived:

\[
T_c=t+(1-t)L_c,\qquad
D_{\rm wet,c}=[(1-\beta)E_c+\beta B_c]\,T_c^\ell
\]

Here \(L\) is the liquid’s normalized **linear RGB**, \(t\) transparency, \(B\) the illuminated tube back, and \(E\) the dark portion of the reflected room. Start with \(\beta=0.35,\ \ell=2\) bore diameters; \(E=0.03I_{\rm room}\). These constants are artistic approximations to missing reflected-ray geometry. For the dry cap use \(D_{\rm air}=E\), without bulk absorption.

- Dome: `Coutline = lerp(rimColour, Dair, fizzDomeDark)`. Keep darkness separate from the corrected outline coverage, including `min(1,2q)`.
- Submerged core: `candidate = lerp(X, min(X,Dwet), bubbleDark × V)`, componentwise. \(V\) retains existing depth, illumination and route visibility.
- Waterline: use the approved `backKs` blend between the light rim and wet dark target. Back luma selects contrast; it does **not** determine which environment direction is reflected.

Precompute targets per row/look/depth class; encode back into the existing palette space. No pixel-loop powers. The lid law’s scalar blend toward liquid is another useful appearance approximation, not spectral absorption.

**Edges.** Clear liquid should lose absorption tint. A black environment remains black without scattering; a lit-room reflection belongs in the light contribution. Apply surface transmission to the cavity, not the dry dome, and avoid applying depth visibility twice.

**Pins.** White/black backs; clear/ink/saturated liquid; light rotation; both cavity routes; darkness 0/1. Confirm that submerged tint strengthens with absorption while dry-cap colour remains room-driven.

## B. Overlapping bubbles

**Physics.**  
Real overlapping bubbles refract and occlude; neither repeated alpha darkening nor a minimum operator reproduces that optics.  
The requested minimum is a useful appearance rule: another bubble cannot deepen an existing dark beyond the strongest individual contribution.  
It preserves bright boundaries only if light and dark are resolved separately.

**Drawable model.** Resolve three phases: **core darkness → light → final dark contours**. At each phase freeze its input \(X\). For every bubble form its independently covered candidate:

\[
P_i=X+a_i(C_i-X).
\]

Dark phases output \(\min(X,P_1,\ldots)\); light outputs \(\max(X,P_1,\ldots)\), **per RGB channel**. This bounded light maximum preserves rims/pinpoints without whitening dense clusters. Never compare packed RGB565 integers.

For a common dark target, this reduces to \(a=\max_i a_i\). Differing targets require candidate-colour minima. All bubbles participate together, including both existing depth passes.

Coverage \(a_i\) includes AA, wall transmission, depth visibility, pop, cavity fade and veil exactly once. Split the currently fused pinpoint/core expression into these contributions. Preserve the mask–dome handoff **within one bubble before** reducing across bubbles; otherwise the handoff itself dims.

**Storage/cost.** A scanline implementation needs one static immutable RGB565 input row; the framebuffer holds the reduction. Copy it at each phase: **`2 × PANEL_W` bytes per concurrently rendered tube**. Existing band lists bound bubble traversal. A band implementation costs `2 × PANEL_W × TUBE_BAND`; a whole-strip snapshot costs `2 × PANEL_W × TUBE_HEIGHT_MAX`.

A pixel-major gather needs only registers, but repeatedly evaluates candidate bubbles. Prefer the scanline approach. Budget up to three geometry traversals, one existing blend plus three channel comparisons per emitted candidate, and three row copies; measure milliseconds with `fizz_bench.py`. No new division/root/power is required. Reserve storage statically/at boot and fail visibly on capacity failure.

**Edges.** Reduce *covered* weights, not binary membership or an uncovered “winning bubble”: equal-strength crossings remain continuous. Maximum of pixel-averaged coverage can under-cover complementary AA fragments; where visible, evaluate maximum at fixed subpixel samples, then average. Interpolate mask positions to remove existing snapping. Update `maskRow`, `maskPx`, analytic discs and domes together. Sizes ≥3 retain dark cores and bright rims.

**Pins.** Permute slots/depth passes; duplicate a bubble; cross two AA edges; overlap 10 bubbles; sweep mask phases, size classes and dome handoff. Duplicate geometry should be idempotent; cavity clipping must introduce no closing stroke.

## C. Negative tone as optical depth

**Physics.**  
Beer–Lambert transmission decreases exponentially with path length; channel-dependent absorption produces richer colour.  
Increasing depth must also suppress transmitted marks and submerged foam.  
Reflected gloss need not darken, and a zero-length path remains transparent.

**Drawable model.** Branch explicitly: `tone >= 0` executes today’s code unchanged. For negative tone remove the old black fill mix and use:

\[
n=\operatorname{clamp}(-tone,0,1),\quad
M=1+0.65n+3.35n^2,
\]
\[
qD'=lidQ\;lidDens_0\;M,\qquad
lidDens_0=1+4\,strokeA\,fill.
\]

Thus \(M(-0.15)=1.173\), \(M(-0.2)=1.264\), \(M(-1)=5\): gentle onset, substantial final depth. Keep the existing untoned liquid fill target; increased opacity replaces more pale backing with that colour. Preserve `keep`, gloss and geometry.

For side-band/nose fill colours \(C_0\), use A’s channel transmission:

\[
C'_c=C_{0,c}\,T_c^{M-1}.
\]

This is an additional one-bore reference path, not multiplication toward grey. For the concave band also increase its internal fill share:

\[
fill'=1-(1-fill)t^{M-1}.
\]

Keep stroke coverage/pull outside this expression. Precompute filtered inner/outer/nose colours and scalar transmission on look changes; use the existing exponential LUT with matching float32 evaluation.

**Consumers and edges.** Publish effective density through `BandInfo` and firmware `LidLawState`; lid drawing and lid foam veil must use identical `qD'`.

Simply changing `lidWet`’s argument is insufficient: its cap leaves marks at body transmission. For negative tone, retain the legacy baseline path transmission \(T_{m0}=\max(t,e^{-\tau\ell_0})\), then apply:

\[
T_m'=T_{m0}e^{-\tau\ell_0(M-1)},\qquad \tau=-\ln t.
\]

Use this in the existing covered wet/dry mark contribution, preserving contrast-floor policy. It is continuous from the legacy baseline and can fall below \(t\). Side marks must follow `fill'`; side `veilA` becomes `FOAM_VEIL × strokeA × fill'`. Publish nose attenuation too where rear marks overlap it.

**Pins.** Byte-identical tone 0 and positive frames; sweep −0.15/−0.2 against approved images; transparency 0/.7/1; zero-path back contact; receding bands; marks and foam crossing the lid. Keep current transparency clamps. Constants require visual acceptance; continuity alone does not guarantee identical small-negative appearance.