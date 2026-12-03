// The desk-view lid's liquid (docs/lid-fill/model.md; firmware/src/lid_law.h is the same maths in float32).
// The lid is the free surface seen from above: a ray to lid position u (0 the front contact line .. 1 the back one)
// meets the meniscus, a little of it mirrors off (Fresnel), the rest refracts and runs through the liquid to the back
// wall, where the tube back shows. So the liquid's opacity there is 1 - t^(path / 2R), t = liquidTransparency: an
// absorbing liquid reads as itself from the front line on and thins out to the backing at the back line, a clear one
// stays a faint wedge. The surface is the renderer's own dish: a spherical cap of radius R / cos(theta) (theta =
// contactAngle) sheared onto the level plane, traced on the centre plane; other rows scale the path by their chord.
// Built when the pose or the look changes (a square root or two a sample), read per pixel by one interpolation.
const F = Math.fround;
export const LID_N = 32;                     // samples over u: LID_N + 1 entries
/** The law is built for the pose in steps of 1 / LID_KEY_STEPS rad, re-keyed when the pose leaves its step by more than
 *  LID_KEY_HOLD of one (the IMU's noise at rest would rebuild it every frame: ~0.15 ms a tube on the S3). Steps of
 *  1 / 1024 rad (0.056 deg): near a grazing refracted ray the path is steep in the pose, and 1 / 128 rad steps showed as
 *  jumps there (review 2: tau -44.5 deg, e 20, theta 89: 33/255). lidKey: the step an angle takes from its last key
 *  (NaN: none yet). Firmware lidKey. */
export const LID_KEY_STEPS = 1024, LID_KEY_HOLD = 0.6;
export function lidKey(angle: number, key: number): number {
  const a = F(angle);
  if (Math.abs(F(a - key)) <= F(LID_KEY_HOLD / LID_KEY_STEPS)) return key;   // (a NaN key fails the test: keyed afresh)
  return F(Math.floor(F(F(a * LID_KEY_STEPS) + 0.5)) / LID_KEY_STEPS);
}
/** surfaceBand's share of the liquid under the lid: the whole absorption from a stroke opacity of LID_BAND_FULL on (a
 *  surfaceBand of 0.1), fading with it to nothing below (surfaceBand 0 is no lid at all: no jump on the way there). */
export const LID_BAND_FULL = 0.16;
const NW = F(4 / 3), RW = F(0.75);           // water against air
const NG32 = F(1.5);                         // the back glass (dS)
const ATT_N = 64;                            // exp(-i / 8) by the float32 recurrence of fizzLight.ts / fizz_light.h
const ATT: Float32Array = (() => { const t = new Float32Array(ATT_N + 2), c = F(0.8824969); t[0] = 1; for (let i = 1; i <= ATT_N + 1; i++) t[i] = F(t[i - 1] * c); return t; })();
/** exp(-v / 8) for v >= 0 (0 past the table). */
function att8(v: number): number {
  if (!(v < ATT_N)) return 0;
  const i = Math.trunc(v), f = F(v - i);
  return F(ATT[i] + F(F(ATT[i + 1] - ATT[i]) * f));
}

/** lam[i]: the liquid path / 2R under lid position u = i / LID_N on the centre row; keep[i]: 1 - the share the surface
 *  mirrors of the dry tube back above the liquid (the same colour as what the liquid lets through, so it only thins the
 *  liquid's opacity); k8: 8 x the optical depth of a bore diameter, -8 ln t; inv1t: 1 / (1 - t), 0 for t ~ 1. */
export interface LidLaw { lam: Float32Array; keep: Float32Array; k8: number; inv1t: number; hm: number; gl: Float32Array; zc: Float32Array; cth: number; dS: Float32Array }   // hm: the meniscus rise at the wall / R; gl: lidGloss; zc / cth: lidRowLight; dS: the warp through the surface
export const newLidLaw = (): LidLaw => ({ lam: new Float32Array(LID_N + 1), keep: new Float32Array(LID_N + 1), k8: 0, inv1t: 0, hm: 0, gl: new Float32Array(LID_N + 1), zc: new Float32Array(LID_N + 1), cth: 0, dS: new Float32Array(LID_N + 1) });
/** A rear mark seen through the surface (model.md "Revised after Astra"; astra-review6.md part 2): dS[i], R units, the
 *  image's displacement along the tube toward the back contact line under lid position u = i / LID_N on the centre plane:
 *  the dry ray's landing on the outer rear wall less the refracted one's (both from the surface point, the back glass a
 *  flat slab of (Ro − r) / r, the tangential optical momentum kept into it), |dS| ≤ 1, 0 where the refracted ray runs to
 *  the front wall. LID_WARP_W: a lid row's weight in a column's wet share (1/256 of a row), the across warp the surface
 *  gives (Astra: ~0.1 of the behind-liquid one). Firmware LID_WARP_W26. */
export const LID_WARP_W26 = 26;
/** dS fades in over the refracted ray's rear-ward component -tz from LID_DS_TZ0 (none) to LID_DS_TZ0 + 1 / LID_DS_TZINV
 *  (full). Firmware the same. */
export const LID_DS_TZ0 = 0.05, LID_DS_TZINV = 5;
/** The lid's body: surfaceFill multiplies the liquid's optical depth under the lid by 1 + LID_DENS x stroke opacity x
 *  surfaceFill (0: the liquid's own absorption; 1: opaque to the rim). Firmware LID_DENS. */
export const LID_DENS = 4;
/** The light on the lid (surfaceBlick): gl[i], its weight at lid position u = i / LID_N, is how far the dish there tilts
 *  toward the viewer, sin phi = -z cos theta on the cap (z the dish point, bore radius 1), from sin 8 deg (none) to
 *  sin 30 deg (full): a flat surface (theta >= ~82 deg) has none, a strongly wetting one a broad sweep. Firmware
 *  LID_GL_S0 / LID_GL_INV. */
export const LID_GL_S0 = 0.1391731, LID_GL_INV = 2.771412;   // sin 8 deg, 1 / (sin 30 deg - sin 8 deg)
const GL_S0 = F(LID_GL_S0), GL_INV = F(LID_GL_INV);
/** The back contact band: the meniscus climbing the back wall, seen from above. Its width px is LID_RIM_K of the
 *  meniscus rise hm R (R tan(45 deg - theta / 2): 3.5 px at theta 70 on a 20 px bore, so 1.2 px; more wetting, a taller
 *  meniscus, a wider band), between LID_RIM_MIN (the old hairline) and LID_RIM_MAX. The key light on the lid
 *  (surfaceBlick) runs up to its front edge, weighted by lidGloss. Firmware lidRimW. */
export const LID_RIM_K = 0.35, LID_RIM_MIN = 0.5, LID_RIM_MAX = 3;
export function lidRimW(o: LidLaw, R: number): number {
  return Math.max(LID_RIM_MIN, Math.min(LID_RIM_MAX, F(F(o.hm * F(R)) * F(LID_RIM_K))));
}
/** tau: the stand's back tilt, delta: the eye above the screen normal (rad, lidAngles); thetaDeg: contactAngle;
 *  transparency: liquidTransparency. Trig and a log here only; the samples take + - x /, sqrt and clamps. */
export function lidLawBuild(o: LidLaw, tau: number, delta: number, thetaDeg: number, transparency: number, ror = 1): void {
  const t = Math.max(0.01, Math.min(1, transparency));
  o.k8 = F(-8 * F(Math.log(t))); o.inv1t = t < 0.999 ? F(1 / F(1 - t)) : 0;
  const th = F(Math.max(20, Math.min(89, thetaDeg)) * F(Math.PI / 180));   // concave dishes; 90 = flat (a cap too wide to tell)
  const tanT = F(Math.tan(tau)), tanD = F(Math.tan(delta)), T = F(tanT + tanD);
  const sd = F(Math.sin(delta)), cd = F(Math.cos(delta));
  // bore radius 1: the cap's radius A = 1 / cos theta, its rise at the wall hm = A - sqrt(A^2 - 1)
  const cth = F(Math.cos(th)), A = F(1 / cth), A2 = F(A * A), hm = F(A - F(Math.sqrt(F(A2 - 1))));
  o.hm = hm; o.cth = cth;
  const xF = F(hm - T), W = F(2 * T);                 // the front line's screen x, the lid's height
  const xRing = F(hm + tanT);                         // the back contact ring on the back wall (tube x)
  const dx = F(-sd), dz = F(-cd);                     // the ray, from the eye
  const a = F(1 + F(T * T));
  let zPrev = 1;
  for (let i = 0; i <= LID_N; i++) {
    const u = F(i / LID_N), xs = F(xF + F(u * W)), b = F(A - xs);
    // the dish at screen x: (1 + T^2) z^2 - 2 b T z + b^2 - A^2 = 0; its lower root is on the cap (the other one on the
    // far side of the cap's sphere)
    const bT = F(b * T), disc = F(F(bT * bT) - F(a * F(F(b * b) - A2)));
    let z = zPrev;
    if (disc >= 0) { const zz = F(F(bT - F(Math.sqrt(disc))) / a); z = Math.max(-1, Math.min(1, zz)); }
    if (z > zPrev) z = zPrev;                         // monotone toward the back (a folded dish: the last one seen)
    zPrev = z; o.zc[i] = z;   // the centre plane's dish point (bore radius 1, +1 front .. -1 back): lidRowLight
    o.gl[i] = Math.max(0, Math.min(1, F(F(F(F(-z) * cth) - GL_S0) * GL_INV)));   // the light's weight (lidGloss)
    const s = F(Math.sqrt(Math.max(1e-6, F(A2 - F(z * z)))));
    const x = F(F(A - s) - F(z * tanT));              // the surface point (tube frame)
    // its normal into the air, n ~ (1, -f'), f' = z / s - tan tau
    const fp = F(F(z / s) - tanT), nn = F(1 / F(Math.sqrt(F(1 + F(fp * fp))))), nx = nn, nz = F(-fp * nn);
    const ci = Math.max(0, F(-F(F(dx * nx) + F(dz * nz))));
    // Fresnel, air to water
    const s2 = F(F(RW * RW) * F(1 - F(ci * ci))), ct = F(Math.sqrt(Math.max(0, F(1 - s2))));
    const rs = F(F(ci - F(NW * ct)) / F(ci + F(NW * ct))), rp = F(F(ct - F(NW * ci)) / F(ct + F(NW * ci)));
    const fr = F(F(F(rs * rs) + F(rp * rp)) * 0.5);
    // refracted ray to the back wall z = -1
    const k = F(F(RW * ci) - ct), tx = F(F(RW * dx) + F(k * nx)), tz = F(F(RW * dz) + F(k * nz));
    const lz = F(z + 1);
    // its path / 2R to the wall it runs to (|t| = 1 up to rounding): the back wall, at extreme poses the front one
    // (the eye far above a deep dish: review 1); along the tube it never leaves the liquid (4: opaque)
    const tl = F(F(0.5) * F(Math.sqrt(F(F(tx * tx) + F(tz * tz)))));
    let lam = 4;
    if (tz < -1e-3) lam = F(F(lz / F(-tz)) * tl);
    else if (tz > 1e-3) lam = F(F(F(1 - z) / tz) * tl);
    o.lam[i] = Math.min(4, lam);
    // the mirror ray: toward the dry back wall above the ring it shows the tube back (weight ramps in over 0.15 R);
    // lower it meets the dish again and shows liquid, back toward the viewer the room: neither thins the liquid
    const mx = F(dx + F(F(2 * ci) * nx)), mz = F(dz + F(F(2 * ci) * nz));
    let dry = 0;
    if (mz < -1e-3) { const xm = F(x + F(lz * F(mx / F(-mz)))); dry = Math.max(0, Math.min(1, F(F(xm - xRing) * F(1 / 0.15)))); }
    o.keep[i] = F(1 - F(fr * dry));
    // the warp through the surface: the refracted and the dry ray (the eye's, straight on) from the surface point to the
    // inner rear wall z = -1, then through the back glass (a flat slab, ror - 1 thick) to the outer one
    let dS = 0;
    if (tz < -1e-3) {
      const x1 = F(x + F(tx * F(lz / F(-tz)))), x1d = F(x + F(dx * F(lz / F(-dz))));
      const gx = F(F(NW * tx) / NG32), gxd = F(dx / NG32), Dg = F(ror - 1);
      const x2 = F(x1 + F(F(gx / F(Math.sqrt(Math.max(1e-6, F(1 - F(gx * gx)))))) * Dg));
      const x2d = F(x1d + F(F(gxd / F(Math.sqrt(Math.max(1e-6, F(1 - F(gxd * gxd)))))) * Dg));
      // faded out toward a grazing refracted ray (its landing runs off to infinity there: Astra review 7, a jump 0 -> the
      // clamp), so the warp vanishes continuously before the ray stops reaching the rear wall
      const g = Math.max(0, Math.min(1, F(F(F(-tz) - F(LID_DS_TZ0)) * LID_DS_TZINV)));
      dS = F(Math.max(-1, Math.min(1, F(x2d - x2))) * g);
    }
    o.dS[i] = dS;
  }
  // never less liquid nearer the front line (a ray that enters at the front wall itself, toward it, has no path of its own)
  // The back contact line itself has no liquid under it, whichever way the refracted ray runs: with the ray near the
  // tube's axis (the tube tipped far forward) its entry flipped 0 <-> 4 between two pose steps and the lid's back rim
  // line with it (review 3: e 40, theta 80, tau -41.26 deg). The last cell fades to it over half a px.
  o.lam[LID_N] = 0;
  for (let i = LID_N - 1; i >= 0; i--) if (o.lam[i] < o.lam[i + 1]) o.lam[i] = o.lam[i + 1];
}
/** The table at u in 0..1. */
function at(tab: Float32Array, u: number): number {
  const v = F(Math.max(0, Math.min(1, u)) * LID_N), i = Math.min(LID_N - 1, Math.trunc(v)), f = F(v - i);
  return F(tab[i] + F(F(tab[i + 1] - tab[i]) * f));
}
/** The liquid's opacity over the tube back at lid position u; q = the row's chord share (Z_F - Z_B) / 2r (the rows through the glass, lidRowsBuild). */
export function lidOpacity(o: LidLaw, q: number, u: number): number {
  return F(at(o.keep, u) * F(1 - att8(F(F(o.k8 * q) * at(o.lam, u)))));
}
/** The light's weight on the lid at u (the dish's slope toward the viewer, gl). */
export function lidGloss(o: LidLaw, u: number): number {
  return at(o.gl, u);
}
/** The image's displacement through the surface at u (R units; the law's dS, one interpolation). */
export function lidDS(o: LidLaw, u: number): number {
  return at(o.dS, u);
}
/** The share of "seen through the whole liquid" a rear mark takes under the lid at u (0 dry .. 1 as behind the body):
 *  (1 - t^lam) / (1 - t), the path itself for a clear liquid. */
export function lidWet(o: LidLaw, q: number, u: number): number {
  const l = F(q * at(o.lam, u));
  return Math.min(1, o.inv1t > 0 ? F(F(1 - att8(F(o.k8 * l))) * o.inv1t) : l);
}
/** A negative surfaceTone's deeper lid (model C of docs/fizz-meniscus/astra-model4-dark-overlap-tone.md; firmware
 *  lidWetDeep): the rear mark's transmission T_m' = T_m0 exp(-tau q_x lam) on top of the legacy path's T_m0 = 1 - lidWet(q0)
 *  (1 - t), as lidWet's share (1 - T_m') / (1 - t), which may pass 1 (the mark darker than through the body). q0: the
 *  legacy path's scale (q lidDens0), qx: the extra (q lidDens0 (M - 1)); omt: 1 - t, the law's t. */
export function lidWetDeep(o: LidLaw, q0: number, qx: number, u: number, omt: number): number {
  const w0 = lidWet(o, q0, u);
  if (!(o.inv1t > 0) || !(qx > 0)) return w0;
  const T0 = F(1 - F(w0 * omt)), Tm = F(T0 * att8(F(F(o.k8 * qx) * at(o.lam, u))));
  return F(F(1 - Tm) * o.inv1t);
}

/** sin / cos of φ ≥ 0 with float32 + − × only (firmware fizzSinCos, the same bits; |error| < 1e-6): the fizz's and the
 *  foam's under the lid (lidFoamPf). */
export function fizzSinCos32(phi: number): [number, number] {
  const q = Math.floor(F(F(phi * F(0.636619772)) + 0.5)), k = q & 3;
  const x = F(F(phi - F(q * F(1.57079637))) + F(q * F(4.37113883e-8))), x2 = F(x * x);
  const sp = F(x + F(F(x * x2) * F(F(-0.166666667) + F(x2 * F(F(0.00833333333) + F(x2 * F(-0.000198412698)))))));
  const cp = F(1 + F(x2 * F(-0.5 + F(x2 * F(F(0.0416666667) + F(x2 * F(F(-0.00138888889) + F(x2 * F(0.0000248015873)))))))));
  return k === 0 ? [sp, cp] : k === 1 ? [cp, -sp] : k === 2 ? [-sp, -cp] : [-cp, sp];
}
/** sin / cos of a signed angle by fizzSinCos32 (the sine's sign the angle's). */
function sinCosS32(a: number): [number, number] {
  const [s, c] = fizzSinCos32(Math.abs(a));
  return [a < 0 ? -s : s, c];
}

/** The lid's contact lines through the thick glass (docs/lid-fill/model.md "The lid through the thick glass";
 *  astra-model2.md A). The tube's outer radius Ro (the rows' (H − 1) / 2), its bore r; a row at apparent offset b from
 *  the axis is seen through the outer surface (refracted, n_g 1.5): its front contact line sF and, inside the bore
 *  (b ≤ r), its back one sB, px relative to the contact ring, for the stand's tilt τ and the eye's δ (the law's pose key).
 *  q: the row's chord share for the law, (Z_F − Z_B) / 2r. tg = tan τ + tan δ (the lid's slope at that pose, the drawn
 *  slope's divisor), sB0 = sB at b = 0, sFr = sF at b = r (where the two lines meet). A thin wall (Ro = r) gives the
 *  ellipse ±tg √(r² − b²). Float32, the firmware's order (lid_law.h lidRowsSamples). */
export interface LidRows { sF: Float32Array; sB: Float32Array; q: Float32Array; tg: number; sB0: number; sFr: number; glR: Float32Array; uS: Float32Array; dY: Float32Array }
export const newLidRows = (n: number): LidRows => ({ sF: new Float32Array(n), sB: new Float32Array(n), q: new Float32Array(n), tg: 0, sB0: 0, sFr: 0, glR: new Float32Array(n * (LID_GLR_N + 1)), uS: new Float32Array(n), dY: new Float32Array(n) });
/** The sideways tilt's extra lead of the back line on a row at offset b (signed by the row's side; 0 past the bore): a
 *  level surface rolled by φ rises tan φ · Y at bore offset Y, and through the thick glass the row's back contact point
 *  sits further out (Y_B) than its front one (Y_F). The front line's skew is the drawn tanA · b, so tan φ = tanA · b / Y_F
 *  and the back line leads it by tanA · dY, dY = b (Y_B − Y_F) / Y_F (the ellipse, Ro = r: Y_B = Y_F, 0). */
function lidRowDY(b: number, r: number, Fy: number, By: number): number {
  return b <= r && Fy > 1e-4 ? F(F(b * F(By - Fy)) / Fy) : 0;
}
/** The meniscus seen from below through the wet front wall (model.md "Light with the lid's size; the ends"; Astra
 *  astra-model4.md): the band [s_U, s_F] under the front contact line, a mirror of the lit liquid (total reflection at the
 *  water-air surface); its height s_F - s_U px per row (0 past the water's reach). The liquid's transverse index
 *  W = √(n_l² − p²), β = C b / W, h = √(r² − β²), D_z = (−h Z_F − β Y_F) / r², m = p / W − tan τ D_z, a = r / cos θ,
 *  a_h = √(a² − r²); t* = clamp(h − m √(a² − β²) / √(1 + m²), 0, 2h); s_U = s_F + m t* + t*(t* − 2h) / (a_h +
 *  √(a_h² + t*(2h − t*))). Firmware lidUnderAt. */
function lidUnderAt(b: number, r: number, tanT: number, p: number, C: number, W: number, YF: number, ZF: number, sF: number, a: number, ah: number): number {
  const beta = F(F(C * b) / W);
  if (!(beta < r)) return 0;
  const r2 = F(r * r), h = F(Math.sqrt(Math.max(0, F(r2 - F(beta * beta))))), h2 = F(2 * h);
  const Dz = F(F(F(-h * ZF) - F(beta * YF)) / r2), m = F(F(p / W) - F(tanT * Dz));
  const t0 = F(h - F(F(m * F(Math.sqrt(Math.max(0, F(F(a * a) - F(beta * beta)))))) / F(Math.sqrt(F(1 + F(m * m))))));
  const ts = t0 < 0 ? 0 : t0 > h2 ? h2 : t0;
  const sU = F(F(sF + F(m * ts)) + F(F(ts * F(ts - h2)) / F(ah + F(Math.sqrt(Math.max(0, F(F(ah * ah) + F(ts * F(h2 - ts)))))))));
  return Math.max(0, F(sF - sU));
}
/** The meniscus' light all round (model.md "Seen through the surface; the meniscus lit all round"): per lid row,
 *  LID_GLR_N + 1 samples over the law's u (every other sample of its LID_N: u_j hits the law's own zc there), glR. */
export const LID_GLR_N = 16;
export const LID_NG = 1.5;   // the glass
/** The water's own reach across the rows, min(Ro, r W / C), W = √(n_l² − p²) (NW, the law's water): R = the outer radius
 *  (≥ r), p = sin δ, C = cos δ. Firmware lidReachL. */
export function lidReachL(r: number, R: number, p: number, C: number): number {
  const W = F(Math.sqrt(Math.max(0, F(F(NW * NW) - F(p * p)))));
  return Math.min(R, F(F(r * W) / C));
}
/** One row at offset b ≥ 0: [sF, sB, q, Fy, Fz, By, Bz] (sB = sF past the bore: no lid there; F / B the contact points'
 *  bore coordinates / r, B = F past the bore). The pose's terms: tanT, tanD, p = sin δ,
 *  C = cos δ, G = √(n_g² − p²), pG = p / G, bL the water's own reach min(Ro, r W / C), W = √(n_l² − p²) (< G: within the
 *  glass's): past it the wet wall totally reflects too, the front line held at its value there. */
function lidRowAt(b: number, r: number, Ro: number, tanT: number, tanD: number, p: number, C: number, G: number, pG: number, bL: number): number[] {
  const bb = Math.min(b, bL);
  const q = F(F(C * bb) / G), u = F(bb / Ro), v = F(q / Ro);
  const co = F(Math.sqrt(Math.max(0, F(1 - F(u * u))))), cg = F(Math.sqrt(Math.max(0, F(1 - F(v * v)))));
  const sa = F(F(u * cg) - F(v * co)), ca = F(F(co * cg) + F(u * v));
  const r2 = F(r * r), hg = F(Math.sqrt(Math.max(0, F(r2 - F(q * q))))), den = F(F(Ro * cg) + hg);
  const lg = den > 0 ? F(F(F(Ro * Ro) - r2) / den) : 0;
  const YF = F(F(q * ca) + F(hg * sa)), ZF = F(F(hg * ca) - F(q * sa));
  const Ag = F(F(F(-Ro * co) * tanD) + F(pG * lg));
  const sF = F(F(-ZF * tanT) + Ag);
  const Fy = F(YF / r), Fz = F(ZF / r);
  if (!(b <= r)) return [sF, sF, 0, Fy, Fz, Fy, Fz];
  const ha = F(Math.sqrt(Math.max(0, F(r2 - F(b * b))))), V = F(F(F(-ha * ZF) - F(b * YF)) / r2);
  const U = F(F(F(-ha * YF) + F(b * ZF)) / r2);
  const ha2 = F(2 * ha), ZB = F(ZF + F(ha2 * V)), YB = F(YF + F(ha2 * U));
  const sB = F(F(F(-ZB * tanT) + Ag) + F(ha2 * tanD));
  const qr = F(F(ZF - ZB) / F(2 * r));
  return [sF, sB, qr < 0 ? 0 : qr > 1 ? 1 : qr, Fy, Fz, F(YB / r), F(ZB / r)];
}
/** The light along a lid row (LID_GLR_N + 1 entries at out[off..]): at u_j = j / LID_GLR_N the surface point under it lies
 *  on the row's chord in the dry bore, F + t (B − F), t where the row's sight line meets the dish (the cap intersection,
 *  Astra review 6; on the centre row the law's own trace); its
 *  weight ramp(ρ cos θ; sin 8° .. sin 30°) × clamp((|y| − z) / ρ, 0, 1), ρ = √(y² + z²): the dish's tilt toward the
 *  wall, times "the wall it climbs is a side or the back" (ρ < 1e-4: 0). On the centre row (y = 0) the law's gl. */
function lidRowLight(law: LidLaw, Fy: number, Fz: number, By: number, Bz: number, w: number, out: Float32Array, off: number): void {
  const dy = F(By - Fy), dz = F(Bz - Fz);
  // the sight line of lid position u in (chord t, height) along the row: height h_m + w (u - t) (w = (s_B - s_F) / r, F at
  // t 0, B at t 1); the dish (the cap of radius A = 1 / cos theta): |P(t)|^2 + (A - h)^2 = A^2 (Astra review 6). Its
  // larger root, clamped to [0, 1] and monotone in u (the law's: the dish point where the line passes below the surface;
  // none: the last one), as the centre plane's trace takes it
  const A = F(1 / law.cth), A2 = F(A * A), Ah = F(A - law.hm);
  const a2 = F(F(F(dy * dy) + F(dz * dz)) + F(w * w)), FD = F(F(Fy * dy) + F(Fz * dz)), F2 = F(F(Fy * Fy) + F(Fz * Fz));
  let tPrev = 0;
  for (let j = 0; j <= LID_GLR_N; j++) {
    const C0 = F(Ah - F(w * F(j / LID_GLR_N)));
    const a1 = F(2 * F(FD + F(C0 * w))), a0 = F(F(F2 + F(C0 * C0)) - A2), disc = F(F(a1 * a1) - F(F(4 * a2) * a0));
    let t = tPrev;
    if (disc >= 0 && a2 > 0) { const tt = F(F(-a1 + F(Math.sqrt(disc))) / F(2 * a2)); t = Math.max(0, Math.min(1, tt)); }
    if (t < tPrev) t = tPrev;
    tPrev = t;
    const y = F(Fy + F(t * dy)), z = F(Fz + F(t * dz));
    const rho = F(Math.sqrt(F(F(y * y) + F(z * z))));
    if (!(rho >= F(1e-4))) { out[off + j] = 0; continue; }
    const w1 = Math.max(0, Math.min(1, F(F(F(rho * law.cth) - GL_S0) * GL_INV)));
    const w2 = Math.max(0, Math.min(1, F(F(Math.abs(y) - z) / rho)));
    out[off + j] = F(w1 * w2);
  }
}
/** The rows from the pose's trig (tanT = tan τ, tanD = tan δ, p = sin δ, C = cos δ) and the law (its zc, cth: the
 *  rows' light glR): the sample loop lidRowsBuild runs. */
export function lidRowsSamples(o: LidRows, law: LidLaw, H: number, tanT: number, tanD: number, p: number, C: number, r: number, Ro: number): void {
  o.tg = F(tanT + tanD);
  if (!(r > 0) || !(C > 0)) { o.sF.fill(0, 0, H); o.sB.fill(0, 0, H); o.q.fill(0, 0, H); o.uS.fill(0, 0, H); o.dY.fill(0, 0, H); o.glR.fill(0, 0, H * (LID_GLR_N + 1)); o.sB0 = o.sFr = 0; return; }
  const R = Ro > r ? Ro : r;   // glassWall 0: no glass (l_g 0, the ellipse)
  const G = F(Math.sqrt(F(F(LID_NG * LID_NG) - F(p * p)))), pG = F(p / G), bL = lidReachL(r, R, p, C);
  const W = F(Math.sqrt(Math.max(0, F(F(NW * NW) - F(p * p))))), aU = F(r / law.cth), ahU = F(Math.sqrt(Math.max(0, F(F(aU * aU) - F(r * r)))));
  const yc = F((H - 1) / 2);
  for (let ry = 0; ry < H; ry++) {
    const b = F(Math.abs(F(ry - yc))), [sF, sB, q, Fy, Fz, By, Bz] = lidRowAt(b, r, R, tanT, tanD, p, C, G, pG, bL);
    o.sF[ry] = sF; o.sB[ry] = sB; o.q[ry] = q;
    const dY = lidRowDY(b, r, Fy, By); o.dY[ry] = ry < yc ? -dY : dY;
    o.uS[ry] = lidUnderAt(b, r, tanT, p, C, W, F(Fy * r), F(Fz * r), sF, aU, ahU);
    if (b <= r) lidRowLight(law, Fy, Fz, By, Bz, F(F(sB - sF) / r), o.glR, ry * (LID_GLR_N + 1));
    else o.glR.fill(0, ry * (LID_GLR_N + 1), (ry + 1) * (LID_GLR_N + 1));   // no lid there
  }
  o.sB0 = lidRowAt(0, r, R, tanT, tanD, p, C, G, pG, bL)[1];
  o.sFr = lidRowAt(r, r, R, tanT, tanD, p, C, G, pG, bL)[0];
}
/** One row at offset b from the pose's trig, as lidRowsSamples takes it (the checks' pins). */
export function lidRowSample(b: number, tanT: number, tanD: number, p: number, C: number, r: number, Ro: number): [number, number, number] {
  const R = Ro > r ? Ro : r, G = F(Math.sqrt(F(F(LID_NG * LID_NG) - F(p * p)))), pG = F(p / G), bL = lidReachL(r, R, p, C);
  const v = lidRowAt(F(b), r, R, tanT, tanD, p, C, G, pG, bL);
  return [v[0], v[1], v[2]];
}
/** The light along a row at offset b (≤ r), as lidRowsSamples tabulates it (the checks' pins). */
export function lidRowLightSample(law: LidLaw, b: number, tanT: number, tanD: number, p: number, C: number, r: number, Ro: number): Float32Array {
  const R = Ro > r ? Ro : r, G = F(Math.sqrt(F(F(LID_NG * LID_NG) - F(p * p)))), pG = F(p / G), bL = lidReachL(r, R, p, C);
  const v = lidRowAt(F(b), r, R, tanT, tanD, p, C, G, pG, bL), out = new Float32Array(LID_GLR_N + 1);
  lidRowLight(law, v[3], v[4], v[5], v[6], F(F(v[1] - v[0]) / r), out, 0);
  return out;
}
/** The light's weight on lid row ry at u (the row's glR; per pixel one interpolation, as lidGloss). */
export function lidGlossRow(o: LidRows, ry: number, u: number): number {
  const t = o.glR, b = ry * (LID_GLR_N + 1);
  const v = F(Math.max(0, Math.min(1, u)) * LID_GLR_N), i = Math.min(LID_GLR_N - 1, Math.trunc(v)), f = F(v - i);
  return F(t[b + i] + F(F(t[b + i + 1] - t[b + i]) * f));
}
/** tau / delta: the law's pose key (rad); r the bore, Ro the outer radius ((H − 1) / 2), H the tube's rows. Firmware
 *  lidRowsBuild. */
export function lidRowsBuild(o: LidRows, law: LidLaw, H: number, tau: number, delta: number, r: number, Ro: number): void {
  lidRowsSamples(o, law, H, F(Math.tan(tau)), F(Math.tan(delta)), F(Math.sin(delta)), F(Math.cos(delta)), F(r), F(Ro));
}

/** Foam under the lid (model.md "Foam"; astra-model2.md B): the drawn disc's protrusion over the level line at its
 *  centre's depth, pf r_b, for the stand's τ and the eye's δ (signed, clamped: lidAngles): through the flat surface a
 *  bubble hanging under it images as an ellipse, centre D r_b under the line, axial semi-axis a r_b, e = τ + δ,
 *  Q = √(n_l² − cos² e), K = sin e / cos δ, ρ = K cos e / Q, T = tan τ + tan δ, D = sin τ T + ρ, a = n_l sin e / (cos δ Q);
 *  the round disc halfway between the image's centre and its top: pf = (1 + a) / 2 − D. Float32 by fizzSinCos32
 *  (firmware lidFoamPf). */
export const LID_NL = F(4 / 3);
export function lidFoamPf(tau: number, delta: number): number { return lidFoam(tau, delta)[0]; }
/** The foam seen through the surface (docs/fizz-meniscus/model.md; Astra docs/fizz-meniscus/astra-model.md), per frame:
 *  [pf, a, R, hz, wb]. pf as lidFoamPf; a the image's axial semi-axis per r_b (the squash); R the surface's Fresnel
 *  reflectance at the view's incidence 90° − e (unpolarised: ((sin e − Q) / (sin e + Q))², ((n² sin e − Q) / (n² sin e + Q))²
 *  averaged; the surface image keeps 1 − R of its contrast); hz = sin(θ_w / 2), cos θ_w = Q / n (the pinpoint of an
 *  overhead key seen along the refracted view, per r_b from the image centre toward the back line, before the squash);
 *  wb its weight against fizzBlick's calibration (the stand's 77° between light and view): min(1, F(θ_w / 2) / F_ref) x
 *  (1 − R(0)) = 48 / 49 (the key's entry), F water to air. Float32 by fizzSinCos32 (firmware lidFoam). */
const LID_FREF = F(0.0463394), LID_T0 = F(48 / 49);
/** lidFoam's values, in order: [pf, a, R, hz, wb] (above), then the pose constants of the floating foam (Astra
 *  docs/fizz-meniscus/astra-model3.md §6 "Pose constants"; brief-impl2.md point 6): D (the surface image's centre depth
 *  per r_b, pf's), K = sin e / cos δ, J_a = cos e / cos δ (dry air), J_s = D − T sin τ = ρ (the surface route), J_w = cos τ
 *  − sin τ tan δ_w, K_w = sin τ + cos τ tan δ_w (the wet wall), T_w = tan τ + tan δ_w, sin δ_w = sin δ / n, and 1 / cos δ
 *  (the dome's axial stretch). Float32 by fizzSinCos32 (firmware lidFoam). */
export const LID_FOAM_N = 13;
export function lidFoam(tau: number, delta: number): number[] {
  const [st, ct] = sinCosS32(tau), [sd, cd] = sinCosS32(delta), [se, ce] = sinCosS32(F(tau + delta));
  const Q = F(Math.sqrt(F(F(LID_NL * LID_NL) - F(ce * ce)))), K = F(se / cd), rho = F(F(K * ce) / Q);
  const Tg = F(F(st / ct) + F(sd / cd)), D = F(F(st * Tg) + rho), a = F(F(LID_NL * se) / F(cd * Q));
  const n2s = F(F(LID_NL * LID_NL) * se), rs = F(F(se - Q) / F(se + Q)), rp = F(F(n2s - Q) / F(n2s + Q));
  const R = F(F(F(rs * rs) + F(rp * rp)) * 0.5);
  const cw = F(Q / LID_NL), s2 = F(F(1 - cw) * 0.5), ci = F(Math.sqrt(F(F(1 + cw) * 0.5))), hz = F(Math.sqrt(s2));
  let fb = 1;
  const t2 = F(F(LID_NL * LID_NL) * s2);
  if (t2 < 1) {
    const ctt = F(Math.sqrt(F(1 - t2))), nci = F(LID_NL * ci), nct = F(LID_NL * ctt);
    const bs = F(F(nci - ctt) / F(nci + ctt)), bp = F(F(ci - nct) / F(ci + nct));
    fb = F(F(F(bs * bs) + F(bp * bp)) * 0.5);
  }
  const wb = F(Math.min(1, F(fb / LID_FREF)) * LID_T0);
  const sw = F(sd / LID_NL), tw = F(sw / F(Math.sqrt(F(1 - F(sw * sw)))));
  const Ja = F(ce / cd), Jw = F(ct - F(st * tw)), Kw = F(st + F(ct * tw)), Tw = F(F(st / ct) + tw), icd = F(1 / cd);
  return [F(F(F(1 + a) * 0.5) - D), a, R, hz, wb, D, K, Ja, rho, Jw, Kw, Tw, icd];
}

/** Floating foam (docs/fizz-meniscus/brief-impl2.md; Astra docs/fizz-meniscus/astra-model3.md §5): the shape of a bubble
 *  on the surface at effective Bond number b (0 .. LID_FLOAT_BMAX), per its equivalent radius r: Astra's Chebyshev fit
 *  of the Young-Laplace cavity and film (0.01 <= b <= 10; t = (log10 b + 0.5) / 1.5) for H (apex over the far level),
 *  rho0 (the cavity at that level), d (bottom depth), rho (the film rim), R_f (the film's radius), m (the widest cavity);
 *  below 0.01 her continuation in lambda = b / 0.01 to the round limits (H 0, rho0 / rho 0, d 2, R_f 2, m 1). Then the
 *  dome over the rim F = rho² / (R_f + √(R_f² − rho²)), the rim's rise eta = H − F, the cavity ellipsoid's vertical
 *  semi-axis v = (d + eta) / (1 + q_c) and centre C = −q_c v (q_c = √(1 − rho² / m²)), and the look's weight q =
 *  smoothstep(clamp(F / 0.5)). Float32, the firmware's order (lid_law.h lidFloatShape); log10 by lidLog10 (no libm). */
export const LID_FLOAT_BMAX = 10;
const SHAPE_C: Float32Array[] = [
  [0.481691569, 0.558628023, 0.085736118, -0.041553609, -0.015581638, 0.002941158, 0.002212939, -0.000126828, -0.000281227],
  [0.810928047, 0.474072486, -0.099370703, -0.049318675, 0.012538719, 0.008040707, -0.000878665, -0.001167782, 0.000040506],
  [1.228757977, -0.900743127, -0.145267159, 0.062389296, 0.024091115, -0.004268937, -0.003054602, 0.000362261, 0.000417258],
  [0.643670380, 0.609444082, 0.039624076, -0.058768686, -0.014978213, 0.005494642, 0.003299087, -0.000192877, -0.000553141],
  [1.713724852, -0.342855632, -0.047974411, 0.033453394, 0.010021182, -0.004055803, -0.001770575, 0.000505579, 0.000266250],
  [1.092284083, 0.128623068, 0.039303973, -0.004600134, -0.007972692, -0.001775876, 0.000805655, 0.000540955, 0.000000376],
].map((r) => Float32Array.from(r));
function shapeEval32(c: Float32Array, t: number): number {   // Clenshaw (Astra's shapeEval)
  let b1 = 0, b2 = 0;
  for (let j = 8; j >= 1; j--) { const b0 = F(F(F(F(2 * t) * b1) - b2) + c[j]); b2 = b1; b1 = b0; }
  return F(F(F(t * b1) - b2) + c[0]);
}
const lgF = new Float32Array(1), lgU = new Uint32Array(lgF.buffer);
/** log10 x for a finite x > 0 in float32 + − × / only (firmware lidLog10, the same bits): x = m 2^e, m in [√½, √2),
 *  ln m = 2 atanh s, s = (m − 1) / (m + 1), to s⁹ (|s| < 0.172: error < 1e-8). */
export function lidLog10(x: number): number {
  lgF[0] = x; const u = lgU[0];
  let e = ((u >>> 23) & 255) - 127;
  lgU[0] = (u & 0x7fffff) | 0x3f800000; let m = lgF[0];
  if (m > F(1.41421356)) { m = F(m * 0.5); e += 1; }
  const s = F(F(m - 1) / F(m + 1)), s2 = F(s * s);
  const p = F(F(1 / 3) + F(s2 * F(F(0.2) + F(s2 * F(F(1 / 7) + F(s2 * F(1 / 9)))))));
  const ln = F(F(2 * s) * F(1 + F(s2 * p)));
  return F(F(F(e * F(0.693147181)) + ln) * F(0.434294482));
}
export interface LidFloatShape { b: number; H: number; rho0: number; d: number; rho: number; Rf: number; m: number; F: number; eta: number; v: number; C: number; q: number }
export function lidFloatShape(b: number): LidFloatShape {
  let H = 0, rho0 = 0, d = 2, rho = 0, Rf = 2, m = 1;
  b = F(Math.min(F(LID_FLOAT_BMAX), b));
  if (b >= F(0.01)) {
    const t = clamp1(F(F(lidLog10(b) + F(0.5)) / F(1.5)));
    H = shapeEval32(SHAPE_C[0], t); rho0 = shapeEval32(SHAPE_C[1], t); d = shapeEval32(SHAPE_C[2], t);
    rho = shapeEval32(SHAPE_C[3], t); Rf = shapeEval32(SHAPE_C[4], t); m = shapeEval32(SHAPE_C[5], t);
  } else if (b > 0) {
    const l = F(b * 100), sl = F(Math.sqrt(l)), t = -1;
    H = F(l * shapeEval32(SHAPE_C[0], t)); rho0 = F(sl * shapeEval32(SHAPE_C[1], t)); d = F(2 + F(l * F(shapeEval32(SHAPE_C[2], t) - 2)));
    rho = F(sl * shapeEval32(SHAPE_C[3], t)); Rf = F(2 + F(l * F(shapeEval32(SHAPE_C[4], t) - 2))); m = F(1 + F(l * F(shapeEval32(SHAPE_C[5], t) - 1)));
  } else b = 0;
  const r2 = F(rho * rho), Fd = F(r2 / F(Rf + F(Math.sqrt(Math.max(0, F(F(Rf * Rf) - r2)))))), eta = F(H - Fd);
  const qc = F(Math.sqrt(Math.max(0, F(1 - F(r2 / F(m * m)))))), v = F(F(d + eta) / F(1 + qc)), C = F(-qc * v);
  const pp = Math.min(1, F(Fd * 2)), q = F(F(pp * pp) * F(3 - F(2 * pp)));
  return { b, H, rho0, d, rho, Rf, m, F: Fd, eta, v, C, q };
}
const clamp1 = (t: number): number => t < -1 ? -1 : t > 1 ? 1 : t;
/** The park position of a floating bubble (Astra "Park position"): pf(b) = (1 + v_s) / 2 + D C, v_s = √((J_s v)² + (K m)²)
 *  the surface cavity's axial semi-axis per r_b; b 0: lidFoam's pf (bit for bit). lf: lidFoam's values. Firmware lidFloatPf. */
export function lidFloatPf(lf: number[], sh: LidFloatShape): number {
  if (!(sh.b > 0)) return lf[0];
  const jv = F(lf[8] * sh.v), km = F(lf[6] * sh.m), vs = F(Math.sqrt(F(F(jv * jv) + F(km * km))));
  return F(F(F(1 + vs) * 0.5) + F(lf[5] * sh.C));
}
