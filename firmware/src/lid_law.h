// The desk-view lid's liquid (docs/lid-fill/model.md): sim/src/lidLaw.ts in float32, operation for operation and in the
// same order (the sim rounds with Math.fround after every operation of its sample loop). tools/check_lid_law.py holds
// the two sides to the same numbers (the tables bit for bit when the samples start from the sim's trig; lidOpacity /
// lidWet bit for bit on the same tables).
// A ray to lid position u (0 the front contact line .. 1 the back one) meets the dish (a spherical cap of radius
// R / cos(theta), sheared onto the level plane), a share F mirrors off (Fresnel), the rest refracts and runs through the
// liquid to the wall it runs to (the back one; at extreme poses the front one): opacity keep(u) (1 - t^(q lam(u))), lam
// the path / 2R on the centre plane, q the row's chord.
// Include after fizz_light.h (its FIZZ_ATT table and fizzAtt, fizzMn / fizzMx). No double anywhere: the constants are
// float literals or double expressions folded to float by the compiler. lidLawBuild runs when the pose's step (lidKey) or
// the look changes (flash, noinline; 0.14-0.2 ms on the S3): its roots by LID_SQRT (default
// sqrtf; an includer's override must round correctly). render.cpp keeps sqrtf: its inline sqrtExact here (six copies),
// or out of line, moved GCC's inlining across the unit (an IRAM band kernel lost an inlined blend565T, a fizz kernel
// grew 108 B; 2026-11-27, lcd316@320w8-8). lidOpacity / lidWet per
// pixel take + - * /, compares and the tables only. Build with -ffp-contract=off (or the optimize attribute) to keep the
// sim's roundings.
#pragma once
#include "fizz_light.h"
#include <string.h>
#ifndef LID_SQRT
#define LID_SQRT sqrtf
#endif

#define LID_N 32                          // samples over u: LID_N + 1 entries
#define LID_NW ((float)(4.0 / 3))         // water against air (sim F(4 / 3))
#define LID_RW 0.75f                      // 1 / n (exact)
// The law is built for the pose in steps of 1 / LID_KEY_STEPS rad, re-keyed when the pose leaves its step by more than
// LID_KEY_HOLD of one (the IMU's noise at rest would rebuild it every frame). surfaceBand's share of the absorption:
// min(1, stroke opacity / LID_BAND_FULL) (sim LID_BAND_FULL, a double literal: (float)0.16 as Math.fround'd).
#define LID_KEY_STEPS 1024
#define LID_KEY_HOLD_F ((float)(0.6 / LID_KEY_STEPS))   // sim F(LID_KEY_HOLD / LID_KEY_STEPS)
#define LID_BAND_FULL ((float)0.16)

// lam[i]: the liquid path / 2R under lid position u = i / LID_N on the centre row; keep[i]: 1 - the share the surface
// mirrors of the dry tube back; k8: -8 ln t; inv1t: 1 / (1 - t), 0 for t ~ 1; hm: the meniscus rise at the wall / R;
// gl[i]: the light's weight (lidGloss) (sim LidLaw). gl last: the others' offsets unchanged.
struct LidLaw { float lam[LID_N + 1], keep[LID_N + 1]; float k8, inv1t; float hm; float gl[LID_N + 1]; float zc[LID_N + 1]; float cth; float dS[LID_N + 1]; };
// dS[i]: a rear mark seen through the surface, R units: its image's displacement along the tube toward the back contact
// line under u = i / LID_N (the dry ray's landing on the outer rear wall less the refracted one's, the back glass a flat
// slab; sim LidLaw.dS). LID_WARP_W26: a lid row's weight in a column's wet share, 1/256 of a row (sim).
#define LID_WARP_W26 26
#define LID_NGL 1.5f   // the back glass (dS)
#define LID_DS_TZ0 0.05f   // dS fades in over -tz from LID_DS_TZ0 to LID_DS_TZ0 + 1 / LID_DS_TZINV (sim)
#define LID_DS_TZINV 5.0f
// (zc[i]: the centre plane's dish point z at u = i / LID_N, bore radius 1, +1 front .. -1 back; cth = cos theta: the rows'
// light, lidRowLight)
// The lid's body: surfaceFill multiplies the liquid's optical depth under the lid by 1 + LID_DENS x stroke opacity x
// surfaceFill (sim LID_DENS).
#define LID_DENS 4.0f
// The light on the lid (surfaceBlick): gl[i] = clamp((sin phi - sin 8 deg) / (sin 30 deg - sin 8 deg), 0, 1), sin phi =
// -z cos theta on the cap: how far the dish tilts toward the viewer (sim LID_GL_S0 / LID_GL_INV, double literals: as
// Math.fround'd).
#define LID_GL_S0 ((float)0.1391731)
#define LID_GL_INV ((float)2.771412)
// The back contact band (the meniscus climbing the back wall, seen from above): LID_RIM_K of the meniscus rise hm R px,
// LID_RIM_MIN .. LID_RIM_MAX; the key light on the lid (surfaceBlick, lidGloss) runs up to it (sim lidRimW).
#define LID_RIM_K 0.35f
#define LID_RIM_MIN 0.5f
#define LID_RIM_MAX 3.0f
static inline float lidRimW(const LidLaw &o, float R) { return fizzMx(LID_RIM_MIN, fizzMn(LID_RIM_MAX, (o.hm * R) * LID_RIM_K)); }

// The sample loop from the pose's trig (tanT = tan tau, tanD = tan delta, sd / cd = sin / cos delta) and cth = cos theta
// (the cap's radius A = 1 / cth, bore radius 1). The sim's double literals as float tests that answer the same for every float:
// (float)1e-3 is the first float above 1e-3, so x < -1e-3 (double) is x <= -1e-3f; (float)1e-6 is the last float below
// 1e-6, so max(1e-6, x) and fizzMx(1e-6f, x) differ only below 1e-6f, where both roots round to the same float (1e-3f;
// A^2 - z^2 >= A^2 - 1 > 0.13 here anyway).
static inline void lidLawSamples(LidLaw &o, float tanT, float tanD, float sd, float cd, float cth, float ror) {
  const float T = tanT + tanD, A = 1 / cth;
  const float A2 = A * A, hm = A - LID_SQRT(A2 - 1);
  o.hm = hm; o.cth = cth;
  const float xF = hm - T, W = 2 * T;           // the front line's screen x, the lid's height
  const float xRing = hm + tanT;                // the back contact ring on the back wall (tube x)
  const float dx = -sd, dz = -cd;               // the ray, from the eye
  const float a = 1 + T * T;
  float zPrev = 1;
  for (int i = 0; i <= LID_N; i++) {
    const float u = (float)i / LID_N, xs = xF + u * W, b = A - xs;
    // the dish at screen x: (1 + T^2) z^2 - 2 b T z + b^2 - A^2 = 0, its lower root
    const float bT = b * T, disc = bT * bT - a * (b * b - A2);
    float z = zPrev;
    if (disc >= 0) { const float zz = (bT - LID_SQRT(disc)) / a; z = fizzMx(-1, fizzMn(1, zz)); }
    if (z > zPrev) z = zPrev;                   // monotone toward the back
    zPrev = z; o.zc[i] = z;   // the centre plane's dish point (lidRowLight)
    o.gl[i] = fizzMx(0, fizzMn(1, ((-z) * cth - LID_GL_S0) * LID_GL_INV));   // the light's weight (lidGloss)
    const float s = LID_SQRT(fizzMx(1e-6f, A2 - z * z));
    const float x = (A - s) - z * tanT;         // the surface point (tube frame)
    const float fp = z / s - tanT, nn = 1 / LID_SQRT(1 + fp * fp), nx = nn, nz = -fp * nn;
    const float ci = fizzMx(0, -(dx * nx + dz * nz));
    // Fresnel, air to water
    const float s2 = (LID_RW * LID_RW) * (1 - ci * ci), ct = LID_SQRT(fizzMx(0, 1 - s2));
    const float rs = (ci - LID_NW * ct) / (ci + LID_NW * ct), rp = (ct - LID_NW * ci) / (ct + LID_NW * ci);
    const float fr = (rs * rs + rp * rp) * 0.5f;
    // refracted ray to the back wall z = -1
    const float k = LID_RW * ci - ct, tx = LID_RW * dx + k * nx, tz = LID_RW * dz + k * nz;
    const float lz = z + 1;
    // its path / 2R to the wall it runs to: the back wall, at extreme poses the front one; along the tube it never leaves
    // the liquid (4: opaque). tz > 1e-3 (double) is tz >= 1e-3f, as above; a NaN keeps 4, as in the sim
    const float tl = 0.5f * LID_SQRT(tx * tx + tz * tz);
    float lam = 4;
    if (tz <= -1e-3f) lam = (lz / -tz) * tl;
    else if (tz >= 1e-3f) lam = ((1 - z) / tz) * tl;
    o.lam[i] = fizzMn(4, lam);
    // the mirror ray: toward the dry back wall above the ring it shows the tube back (weight ramps in over 0.15 R)
    const float mx = dx + (2 * ci) * nx, mz = dz + (2 * ci) * nz;
    float dry = 0;
    if (mz <= -1e-3f) { const float xm = x + lz * (mx / -mz); dry = fizzMx(0, fizzMn(1, (xm - xRing) * (float)(1 / 0.15))); }
    o.keep[i] = 1 - fr * dry;
    // the warp through the surface (sim lidLawBuild): the refracted and the dry ray from the surface point to the inner
    // rear wall, then through the back glass (a flat slab, ror - 1 thick) to the outer one
    float dS = 0;
    if (tz <= -1e-3f) {
      const float x1 = x + tx * (lz / -tz), x1d = x + dx * (lz / -dz);
      const float gx = (LID_NW * tx) / LID_NGL, gxd = dx / LID_NGL, Dg = ror - 1;
      const float x2 = x1 + (gx / LID_SQRT(fizzMx(1e-6f, 1 - gx * gx))) * Dg;
      const float x2d = x1d + (gxd / LID_SQRT(fizzMx(1e-6f, 1 - gxd * gxd))) * Dg;
      // faded out toward a grazing refracted ray (sim: Astra review 7)
      const float g = fizzMx(0, fizzMn(1, (-tz - LID_DS_TZ0) * LID_DS_TZINV));
      dS = fizzMx(-1, fizzMn(1, x2d - x2)) * g;
    }
    o.dS[i] = dS;
  }
  // never less liquid nearer the front line (a ray that enters at the front wall itself, toward it, has no path of its own)
  // The back contact line itself has no liquid under it, whichever way the refracted ray runs: with the ray near the
  // tube's axis (the tube tipped far forward) its entry flipped 0 <-> 4 between two pose steps and the lid's back rim
  // line with it (review 3: e 40, theta 80, tau -41.26 deg). The last cell fades to it over half a px.
  o.lam[LID_N] = 0;
  for (int i = LID_N - 1; i >= 0; i--) if (o.lam[i] < o.lam[i + 1]) o.lam[i] = o.lam[i + 1];
}
// tau: the stand's back tilt, delta: the eye above the screen normal (rad, lidAngles); thetaDeg: contactAngle;
// transparency: liquidTransparency. Float transcendentals (the sim takes double ones and rounds: an ulp apart at most).
// t < 0.999 (double) is t < 0.999f: (float)0.999 is the first float above 0.999. The floor 0.01 (double in the sim):
// (float)0.01 is below it, but -8 ln and 1 / (1 - t) round to the same floats from either (36.841362, 1.0101010).
static void __attribute__((noinline, optimize("fp-contract=off"))) lidLawBuild(LidLaw &o, float tau, float delta, float thetaDeg, float transparency,
                                                                               float ror = 1) {
  const float t = fizzMx(0.01f, fizzMn(1, transparency));
  o.k8 = -8 * logf(t); o.inv1t = t < 0.999f ? 1 / (1 - t) : 0;
  const float th = fizzMx(20, fizzMn(89, thetaDeg)) * (float)(M_PI / 180);   // concave dishes; 90 = flat
  lidLawSamples(o, tanf(tau), tanf(delta), sinf(delta), cosf(delta), cosf(th), ror);
}
// floor without the libm call (render.cpp ffloor): |x| >= 2^23 is already integral (or inf / NaN)
static inline float lidFloor(float x) {
  if (!(fabsf(x) < 8388608.0f)) return x;
  const float t = (float)(int)x;
  return t > x ? t - 1 : t;
}
// The step an angle takes from its last key (sim lidKey; NaN: none yet, keyed afresh): the key while the angle stays
// within LID_KEY_HOLD of a step of it, else the nearest step, floor(a S + 0.5) / S, S = LID_KEY_STEPS (x S and / S exact in float:
// the sim's roundings, one at the + 0.5).
static inline float lidKey(float angle, float key) {
  if (fabsf(angle - key) <= LID_KEY_HOLD_F) return key;
  return lidFloor(angle * LID_KEY_STEPS + 0.5f) * (1.0f / LID_KEY_STEPS);
}
// The table at u in 0..1 (sim at()).
static inline float lidAt(const float *tab, float u) {
  const float v = fizzMx(0, fizzMn(1, u)) * LID_N;
  int i = (int)v; if (i > LID_N - 1) i = LID_N - 1;
  const float f = v - (float)i;
  return tab[i] + (tab[i + 1] - tab[i]) * f;
}
// The liquid's opacity over the tube back at lid position u; q = the row's chord share (Z_F - Z_B) / 2r (the rows through the glass, lidRowsBuild).
static inline float lidOpacity(const LidLaw &o, float q, float u) {
  // lidAt(o.keep, u) x (1 - fizzAtt(o.k8 q, lidAt(o.lam, u))) with the place in the tables taken once (the same values)
  const float v = fizzMx(0, fizzMn(1, u)) * LID_N;
  int i = (int)v; if (i > LID_N - 1) i = LID_N - 1;
  const float f = v - (float)i;
  const float keep = o.keep[i] + (o.keep[i + 1] - o.keep[i]) * f, lam = o.lam[i] + (o.lam[i + 1] - o.lam[i]) * f;
  return keep * (1 - fizzAtt(o.k8 * q, lam));
}
// The light's weight on the lid at u: the dish's slope toward the viewer (sim lidGloss).
static inline float lidGloss(const LidLaw &o, float u) { return lidAt(o.gl, u); }
#define LID_GLR_N 16
#define LID_GLR_N1 (LID_GLR_N + 1)
// The light's weight on a lid row at u (its LID_GLR_N + 1 entries, lidRowLight; per pixel one interpolation, as lidGloss; sim lidGlossRow). Here, outside
// the fp-contract=off region below, as lidGloss: a function of other options does not inline into lidRow / bandMark / bandVeil.
static inline float lidGlossRow(const float *row, float u) {
  const float v = fizzMx(0, fizzMn(1, u)) * LID_GLR_N;
  int i = (int)v; if (i > LID_GLR_N - 1) i = LID_GLR_N - 1;
  const float f = v - (float)i;
  return row[i] + (row[i + 1] - row[i]) * f;
}
// The share of "seen through the whole liquid" a rear mark takes under the lid at u: (1 - t^lam) / (1 - t), the path
// itself for a clear liquid.
static inline float lidWet(const LidLaw &o, float q, float u) {
  const float l = q * lidAt(o.lam, u);
  return fizzMn(1, o.inv1t > 0 ? (1 - fizzAtt(o.k8, l)) * o.inv1t : l);
}

// A negative surfaceTone's deeper lid (model C; sim lidWetDeep): the rear mark's transmission T_m' = T_m0 exp(-tau qx lam)
// past the legacy path's T_m0 = 1 - lidWet(q0) (1 - t), as lidWet's share (1 - T_m') / (1 - t) (may pass 1: the mark
// darker than through the body). q0 = q lidDens0, qx = q lidDens0 (M - 1), omt = 1 - the law's t.
static inline float lidWetDeep(const LidLaw &o, float q0, float qx, float u, float omt) {
  const float w0 = lidWet(o, q0, u);
  if (!(o.inv1t > 0) || !(qx > 0)) return w0;
  const float T0 = 1 - w0 * omt, Tm = T0 * fizzAtt(o.k8 * qx, lidAt(o.lam, u));
  return (1 - Tm) * o.inv1t;
}

// The foam's and the lid's rows' code below keeps the sim's roundings everywhere it is inlined (the fizz's sincos was
// in render.cpp's fp-contract=off region; it moved here with that option).
#pragma GCC push_options
#pragma GCC optimize("fp-contract=off")
// sin / cos of phi >= 0 with float + - x only (no libm: the sim's float32 port fizzSinCos32 gives the same bits; |error| <
// 1e-6): the quadrant k of round(phi / (pi / 2)), x = phi - k pi / 2 in two parts, Taylor polynomials to x^7 / x^8.
static inline void fizzSinCos(float phi, float &s, float &c) {
  const float q = lidFloor(phi * 0.636619772f + 0.5f); const int k = (int)q & 3;
  const float x = (phi - q * 1.57079637f) + q * 4.37113883e-8f, x2 = x * x;
  const float sp = x + x * x2 * (-0.166666667f + x2 * (0.00833333333f + x2 * -0.000198412698f));
  const float cp = 1 + x2 * (-0.5f + x2 * (0.0416666667f + x2 * (-0.00138888889f + x2 * 0.0000248015873f)));
  s = k == 0 ? sp : k == 1 ? cp : k == 2 ? -sp : -cp; c = k == 0 ? cp : k == 1 ? -sp : k == 2 ? -cp : sp;
}
// sin / cos of a signed angle by fizzSinCos (the sine's sign the angle's; sim sinCosS32).
static inline void lidSinCosS(float a, float &s, float &c) { fizzSinCos(fabsf(a), s, c); if (a < 0) s = -s; }

// The lid's contact lines through the thick glass (docs/lid-fill/model.md "The lid through the thick glass"; sim
// LidRows): per row of offset b from the axis the front line sF and (b <= r) the back line sB, px from the contact ring,
// and the law's chord share q = (Z_F - Z_B) / 2r; tg = tan tau + tan delta, sB0 = sB at b = 0, sFr = sF at b = r. A thin
// wall (Ro = r) gives the ellipse +-tg sqrt(r^2 - b^2). Float32 in the sim's order (lidRowAt).
#define LID_NG 1.5f
struct LidRowsK { float tg, sB0, sFr; };
// The water's own reach across the rows, min(Ro, r W / C), W = sqrt(n_l^2 - p^2) (LID_NW): past it the wet wall totally
// reflects too, the front line held at its value there (W < G: within the glass's reach). Sim lidReachL.
static inline float lidReachL(float r, float R, float p, float C) {
  const float W = LID_SQRT(fizzMx(0, LID_NW * LID_NW - p * p));
  return fizzMn(R, (r * W) / C);
}
static inline void lidRowAt(float b, float r, float Ro, float tanT, float tanD, float p, float C, float G, float pG, float bL,
                            float &sFo, float &sBo, float &qo, float *FB = nullptr) {
  const float bb = fizzMn(b, bL);
  const float q = (C * bb) / G, u = bb / Ro, v = q / Ro;
  const float co = LID_SQRT(fizzMx(0, 1 - u * u)), cg = LID_SQRT(fizzMx(0, 1 - v * v));
  const float sa = u * cg - v * co, ca = co * cg + u * v;
  const float r2 = r * r, hg = LID_SQRT(fizzMx(0, r2 - q * q)), den = Ro * cg + hg;
  const float lg = den > 0 ? (Ro * Ro - r2) / den : 0.0f;
  const float YF = q * ca + hg * sa, ZF = hg * ca - q * sa;
  const float Ag = (-Ro * co) * tanD + pG * lg;
  const float sF = (-ZF) * tanT + Ag;
  sFo = sF;
  const float Fy = YF / r, Fz = ZF / r;   // (FB: the contact points' bore coordinates / r, Fy Fz By Bz; sim lidRowAt)
  if (!(b <= r)) { sBo = sF; qo = 0; if (FB) { FB[0] = FB[2] = Fy; FB[1] = FB[3] = Fz; } return; }
  const float ha = LID_SQRT(fizzMx(0, r2 - b * b)), V = ((-ha) * ZF - b * YF) / r2;
  const float U = ((-ha) * YF + b * ZF) / r2;
  const float ha2 = 2 * ha, ZB = ZF + ha2 * V, YB = YF + ha2 * U;
  sBo = ((-ZB) * tanT + Ag) + ha2 * tanD;
  qo = fizzMx(0, fizzMn(1, (ZF - ZB) / (2 * r)));
  if (FB) { FB[0] = Fy; FB[1] = Fz; FB[2] = YB / r; FB[3] = ZB / r; }
}
// The meniscus' light all round (sim LID_GLR_N, lidRowLight): per lid row LID_GLR_N + 1 samples over the law's u; at u_j
// the surface point lies on the row's chord in the dry bore, F + t (B - F), t where the row's sight line meets the dish;
// its weight
// ramp(rho cos theta; sin 8 .. sin 30 deg) x clamp((|y| - z) / rho, 0, 1), rho = sqrt(y^2 + z^2) (rho < 1e-4: 0). On
// the centre row (y = 0) the law's gl.
static inline void lidRowLight(const LidLaw &law, const float *FB, float w, float *out) {
  const float Fy = FB[0], Fz = FB[1], dy = FB[2] - Fy, dz = FB[3] - Fz;
  // the row's sight line meets the dish (Astra review 6): |P(t)|^2 + (A - h_m - w (u - t))^2 = A^2, its larger root,
  // clamped to [0, 1] and monotone in u (sim lidRowLight)
  const float A = 1 / law.cth, A2 = A * A, Ah = A - law.hm;
  const float a2 = (dy * dy + dz * dz) + w * w, FD = Fy * dy + Fz * dz, F2 = Fy * Fy + Fz * Fz;
  float tPrev = 0;
  for (int j = 0; j <= LID_GLR_N; j++) {
    const float C0 = Ah - w * ((float)j / LID_GLR_N);
    const float a1 = 2 * (FD + C0 * w), a0 = (F2 + C0 * C0) - A2, disc = a1 * a1 - (4 * a2) * a0;
    float t = tPrev;
    if (disc >= 0 && a2 > 0) { const float tt = (-a1 + LID_SQRT(disc)) / (2 * a2); t = fizzMx(0, fizzMn(1, tt)); }
    if (t < tPrev) t = tPrev;
    tPrev = t;
    const float y = Fy + t * dy, z = Fz + t * dz;
    const float rho = LID_SQRT(y * y + z * z);
    if (!(rho >= 1e-4f)) { out[j] = 0; continue; }
    const float w1 = fizzMx(0, fizzMn(1, (rho * law.cth - LID_GL_S0) * LID_GL_INV));
    const float w2 = fizzMx(0, fizzMn(1, (fabsf(y) - z) / rho));
    out[j] = w1 * w2;
  }
}
// The rows (sF, sB, q: H entries each; glR: H x LID_GLR_N1, the rows' light from the law's zc / cth) from the pose's trig
// (tanT = tan tau, tanD = tan delta, p = sin delta, C = cos delta), r the bore, Ro the outer radius (the rows' (H - 1) / 2;
// Ro <= r: no glass, the ellipse). Sim lidRowsSamples.
// The meniscus seen from below through the wet front wall (sim lidUnderAt, Astra astra-model4.md): the band under the
// front contact line, its height s_F - s_U px (0 past the water's reach).
static inline float lidUnderAt(float b, float r, float tanT, float p, float C, float W, float YF, float ZF, float sF, float a, float ah) {
  const float beta = (C * b) / W;
  if (!(beta < r)) return 0;
  const float r2 = r * r, h = LID_SQRT(fizzMx(0, r2 - beta * beta)), h2 = 2 * h;
  const float Dz = ((-h) * ZF - beta * YF) / r2, m = p / W - tanT * Dz;
  const float t0 = h - (m * LID_SQRT(fizzMx(0, a * a - beta * beta))) / LID_SQRT(1 + m * m);
  const float ts = t0 < 0 ? 0.0f : t0 > h2 ? h2 : t0;
  const float sU = (sF + m * ts) + (ts * (ts - h2)) / (ah + LID_SQRT(fizzMx(0, ah * ah + ts * (h2 - ts))));
  return fizzMx(0, sF - sU);
}
// The sideways tilt's extra lead of the back line on a row at offset b (sim lidRowDY): the rolled level surface rises
// tan phi Y at bore offset Y; the front line's drawn skew is tanA b, so tan phi = tanA b / Y_F and the back line leads it by
// tanA dY, dY = b (Y_B - Y_F) / Y_F (0 past the bore, and for the ellipse: Y_B = Y_F). Fy / By the points' Y / r.
static inline float lidRowDY(float b, float r, float Fy, float By) { return b <= r && Fy > 1e-4f ? (b * (By - Fy)) / Fy : 0.0f; }
static inline void lidRowsSamples(float *sF, float *sB, float *q, float *glR, int H, LidRowsK &k, const LidLaw &law, float tanT,
                                  float tanD, float p, float C, float r, float Ro, float *uS = nullptr, float *dY = nullptr) {
  k.tg = tanT + tanD;
  if (!(r > 0) || !(C > 0)) {
    for (int i = 0; i < H; i++) { sF[i] = sB[i] = q[i] = 0; if (uS) uS[i] = 0; if (dY) dY[i] = 0; }
    for (int i = 0; i < H * LID_GLR_N1; i++) glR[i] = 0;
    k.sB0 = k.sFr = 0; return;
  }
  const float R = Ro > r ? Ro : r;
  const float G = LID_SQRT(LID_NG * LID_NG - p * p), pG = p / G, bL = lidReachL(r, R, p, C);
  const float W = LID_SQRT(fizzMx(0, LID_NW * LID_NW - p * p)), aU = r / law.cth, ahU = LID_SQRT(fizzMx(0, aU * aU - r * r));
  const float yc = (H - 1) * 0.5f;
  for (int ry = 0; ry < H; ry++) {
    const float b = fabsf(ry - yc); float FB[4];
    lidRowAt(b, r, R, tanT, tanD, p, C, G, pG, bL, sF[ry], sB[ry], q[ry], FB);
    if (uS) uS[ry] = lidUnderAt(b, r, tanT, p, C, W, FB[0] * r, FB[1] * r, sF[ry], aU, ahU);
    if (dY) { const float d = lidRowDY(b, r, FB[0], FB[2]); dY[ry] = ry < yc ? -d : d; }
    if (b <= r) lidRowLight(law, FB, (sB[ry] - sF[ry]) / r, glR + ry * LID_GLR_N1);
    else for (int j = 0; j < LID_GLR_N1; j++) glR[ry * LID_GLR_N1 + j] = 0;   // no lid there
  }
  float t0, t1;
  lidRowAt(0, r, R, tanT, tanD, p, C, G, pG, bL, t0, k.sB0, t1);
  lidRowAt(r, r, R, tanT, tanD, p, C, G, pG, bL, k.sFr, t0, t1);
}
// One row at offset b from the pose's trig, as lidRowsSamples takes it (the checks' pins; sim lidRowSample).
static inline void lidRowSample(float b, float tanT, float tanD, float p, float C, float r, float Ro, float &sF, float &sB, float &q) {
  const float R = Ro > r ? Ro : r, G = LID_SQRT(LID_NG * LID_NG - p * p), pG = p / G, bL = lidReachL(r, R, p, C);
  lidRowAt(b, r, R, tanT, tanD, p, C, G, pG, bL, sF, sB, q);
}
// The light along a row at offset b (<= r), as lidRowsSamples tabulates it (the checks' pins; sim lidRowLightSample).
static inline void lidRowLightSample(const LidLaw &law, float b, float tanT, float tanD, float p, float C, float r, float Ro, float *out) {
  const float R = Ro > r ? Ro : r, G = LID_SQRT(LID_NG * LID_NG - p * p), pG = p / G, bL = lidReachL(r, R, p, C);
  float sF, sB, q, FB[4]; lidRowAt(b, r, R, tanT, tanD, p, C, G, pG, bL, sF, sB, q, FB);
  lidRowLight(law, FB, (sB - sF) / r, out);
}
// tau / delta: the law's pose key (rad). Float transcendentals (the sim's double ones rounded: an ulp apart at most;
// check_lid_law.py feeds the sim's to lidRowsSamples). When the law's key or the geometry changes (flash, noinline).
static void __attribute__((noinline)) lidRowsBuild(float *sF, float *sB, float *q, float *glR, int H, LidRowsK &k, const LidLaw &law,
                                                   float tau, float delta, float r, float Ro, float *uS = nullptr, float *dY = nullptr) {
  lidRowsSamples(sF, sB, q, glR, H, k, law, tanf(tau), tanf(delta), sinf(delta), cosf(delta), r, Ro, uS, dY);
}

// Foam under the lid (model.md "Foam"; sim lidFoamPf): the drawn disc's protrusion over the level line at its centre's
// depth, pf r_b: e = tau + delta, Q = sqrt(n_l^2 - cos^2 e), K = sin e / cos delta, rho = K cos e / Q, T = tan tau +
// tan delta, D = sin tau T + rho, a = n_l sin e / (cos delta Q), pf = (1 + a) / 2 - D. tau / delta signed (lidAngles).
#define LID_NL ((float)(4.0 / 3))
// The foam seen through the surface (docs/fizz-meniscus/model.md; sim lidFoam), per frame: pf as above; a the image's axial
// semi-axis per r_b (the squash); R the surface's Fresnel reflectance at the view's incidence 90 - e; hz = sin(theta_w / 2)
// (cos theta_w = Q / n: the overhead key's pinpoint seen along the refracted view, per r_b toward the back line); wb its
// weight against fizzBlick's calibration, min(1, F(theta_w / 2) / F_ref) x 48 / 49.
#define LID_FREF 0.0463394f
#define LID_T0 ((float)(48.0 / 49))
// Then the floating foam's pose constants (Astra docs/fizz-meniscus/astra-model3.md section 6; sim lidFoam's words 5 ..
// 12): D (pf's), K = sin e / cos delta, Ja = cos e / cos delta (dry air), Js = D - T sin tau = rho (the surface route),
// Jw = cos tau - sin tau tan delta_w, Kw = sin tau + cos tau tan delta_w (the wet wall), Tw = tan tau + tan delta_w
// (sin delta_w = sin delta / n), icd = 1 / cos delta.
struct LidFoam { float pf, a, R, hz, wb, D, K, Ja, Js, Jw, Kw, Tw, icd; };
static inline LidFoam lidFoam(float tau, float delta) {
  float st, ct, sd, cd, se, ce; lidSinCosS(tau, st, ct); lidSinCosS(delta, sd, cd); lidSinCosS(tau + delta, se, ce);
  const float Q = LID_SQRT(LID_NL * LID_NL - ce * ce), K = se / cd, rho = (K * ce) / Q;
  const float Tg = st / ct + sd / cd, D = st * Tg + rho, a = (LID_NL * se) / (cd * Q);
  const float n2s = (LID_NL * LID_NL) * se, rs = (se - Q) / (se + Q), rp = (n2s - Q) / (n2s + Q);
  const float R = (rs * rs + rp * rp) * 0.5f;
  const float cw = Q / LID_NL, s2 = (1 - cw) * 0.5f, ci = LID_SQRT((1 + cw) * 0.5f), hz = LID_SQRT(s2);
  float fb = 1;
  const float t2 = (LID_NL * LID_NL) * s2;
  if (t2 < 1) {
    const float ctt = LID_SQRT(1 - t2), nci = LID_NL * ci, nct = LID_NL * ctt;
    const float bs = (nci - ctt) / (nci + ctt), bp = (ci - nct) / (ci + nct);
    fb = (bs * bs + bp * bp) * 0.5f;
  }
  const float q = fb / LID_FREF, wb = (q < 1 ? q : 1.0f) * LID_T0;
  const float sw = sd / LID_NL, tw = sw / LID_SQRT(1 - sw * sw);
  const float Ja = ce / cd, Jw = ct - st * tw, Kw = st + ct * tw, Tw = st / ct + tw, icd = 1 / cd;
  return {(1 + a) * 0.5f - D, a, R, hz, wb, D, K, Ja, rho, Jw, Kw, Tw, icd};
}
static inline float lidFoamPf(float tau, float delta) { return lidFoam(tau, delta).pf; }

// Floating foam (docs/fizz-meniscus/brief-impl2.md; Astra astra-model3.md section 5; sim lidFloatShape): the shape of a
// bubble on the surface at effective Bond number b (0 .. LID_FLOAT_BMAX), per its equivalent radius: Astra's Chebyshev
// fit (0.01 <= b <= 10, t = (log10 b + 0.5) / 1.5) of H, rho0, d, rho, R_f, m; below 0.01 her continuation in lambda =
// b / 0.01 to the round limits; then F (the dome over the rim), eta = H - F, the cavity ellipsoid's v and C, the look's
// weight q = smoothstep(clamp(F / 0.5)). No libm but LID_SQRT; log10 by lidLog10. Per size class when its inputs change
// (FizzLook), per morphing bubble at its b_draw.
#define LID_FLOAT_BMAX 10.0f
static const float LID_SHAPE_C[6][9] = {
  { 0.481691569f,  0.558628023f,  0.085736118f, -0.041553609f, -0.015581638f,  0.002941158f,  0.002212939f, -0.000126828f, -0.000281227f },
  { 0.810928047f,  0.474072486f, -0.099370703f, -0.049318675f,  0.012538719f,  0.008040707f, -0.000878665f, -0.001167782f,  0.000040506f },
  { 1.228757977f, -0.900743127f, -0.145267159f,  0.062389296f,  0.024091115f, -0.004268937f, -0.003054602f,  0.000362261f,  0.000417258f },
  { 0.643670380f,  0.609444082f,  0.039624076f, -0.058768686f, -0.014978213f,  0.005494642f,  0.003299087f, -0.000192877f, -0.000553141f },
  { 1.713724852f, -0.342855632f, -0.047974411f,  0.033453394f,  0.010021182f, -0.004055803f, -0.001770575f,  0.000505579f,  0.000266250f },
  { 1.092284083f,  0.128623068f,  0.039303973f, -0.004600134f, -0.007972692f, -0.001775876f,  0.000805655f,  0.000540955f,  0.000000376f }
};
static inline float lidShapeEval(const float *c, float t) {   // Clenshaw (Astra's shapeEval)
  float b1 = 0, b2 = 0;
  for (int j = 8; j >= 1; --j) { const float b0 = 2 * t * b1 - b2 + c[j]; b2 = b1; b1 = b0; }
  return t * b1 - b2 + c[0];
}
// log10 x, x finite > 0 (sim lidLog10, the same bits): x = m 2^e, m in [sqrt 1/2, sqrt 2), ln m = 2 atanh s to s^9.
static inline float lidLog10(float x) {
  uint32_t u; memcpy(&u, &x, 4);
  int e = (int)((u >> 23) & 255) - 127;
  u = (u & 0x7fffffu) | 0x3f800000u; float m; memcpy(&m, &u, 4);
  if (m > 1.41421356f) { m = m * 0.5f; e += 1; }
  const float s = (m - 1) / (m + 1), s2 = s * s;
  const float p = (float)(1.0 / 3) + s2 * (0.2f + s2 * ((float)(1.0 / 7) + s2 * (float)(1.0 / 9)));
  const float ln = (2 * s) * (1 + s2 * p);
  return ((float)e * 0.693147181f + ln) * 0.434294482f;
}
struct LidFloat { float b, H, rho0, d, rho, Rf, m, F, eta, v, C, q; };
static inline LidFloat lidFloatShape(float b) {
  float H = 0, rho0 = 0, d = 2, rho = 0, Rf = 2, m = 1;
  b = b < LID_FLOAT_BMAX ? b : LID_FLOAT_BMAX;
  if (b >= 0.01f) {
    float t = (lidLog10(b) + 0.5f) / 1.5f; t = t < -1 ? -1 : t > 1 ? 1 : t;
    H = lidShapeEval(LID_SHAPE_C[0], t); rho0 = lidShapeEval(LID_SHAPE_C[1], t); d = lidShapeEval(LID_SHAPE_C[2], t);
    rho = lidShapeEval(LID_SHAPE_C[3], t); Rf = lidShapeEval(LID_SHAPE_C[4], t); m = lidShapeEval(LID_SHAPE_C[5], t);
  } else if (b > 0) {
    const float l = b * 100, sl = LID_SQRT(l), t = -1;
    H = l * lidShapeEval(LID_SHAPE_C[0], t); rho0 = sl * lidShapeEval(LID_SHAPE_C[1], t); d = 2 + l * (lidShapeEval(LID_SHAPE_C[2], t) - 2);
    rho = sl * lidShapeEval(LID_SHAPE_C[3], t); Rf = 2 + l * (lidShapeEval(LID_SHAPE_C[4], t) - 2); m = 1 + l * (lidShapeEval(LID_SHAPE_C[5], t) - 1);
  } else b = 0;
  const float r2 = rho * rho, rr = Rf * Rf - r2, Fd = r2 / (Rf + LID_SQRT(rr > 0 ? rr : 0)), eta = H - Fd;
  const float qq = 1 - r2 / (m * m), qc = LID_SQRT(qq > 0 ? qq : 0), v = (d + eta) / (1 + qc), C = -qc * v;
  const float pp = Fd * 2 < 1 ? Fd * 2 : 1.0f, q = (pp * pp) * (3 - 2 * pp);
  return {b, H, rho0, d, rho, Rf, m, Fd, eta, v, C, q};
}
// The park position of a floating bubble (Astra "Park position"; sim lidFloatPf): pf(b) = (1 + v_s) / 2 + D C, v_s =
// sqrt((Js v)^2 + (K m)^2); b 0: lidFoam's pf, bit for bit.
static inline float lidFloatPf(const LidFoam &lf, const LidFloat &sh) {
  if (!(sh.b > 0)) return lf.pf;
  const float jv = lf.Js * sh.v, km = lf.K * sh.m, vs = LID_SQRT(jv * jv + km * km);
  return (1 + vs) * 0.5f + lf.D * sh.C;
}
#pragma GCC pop_options
