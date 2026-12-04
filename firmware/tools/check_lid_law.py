#!/usr/bin/env python3
"""The desk-view lid's law, firmware (src/lid_law.h) vs sim (sim/src/lidLaw.ts), host only, no board.

  python3 firmware/tools/check_lid_law.py [--laws 300] [--points 200] [--seed 1] [--no-asan]

A seeded job: laws over tau -0.5..0.6 rad, delta 0..1.3 rad, contactAngle 0..120 (20, 70, 89, 90 included) and
liquidTransparency 0..1 (0, 0.08, 0.8, 1 included), each with points q 0..1, u -0.1..1.1 (the ends included) and, for
the law's own coordinate (lo + hi) / 2w (negative by up to hw / w on a thin row), u -6..3; and lidKey on (angle, key)
pairs: angles on and an ulp or two around the step boundaries (n + 0.5) / 1024 and the hold edges key +- 0.6 / 1024, keys
NaN / the angle's step / a neighbour step / random. Every input is a float32 (hex bits) both sides read. Compared (float32 bits from both, -ffp-contract=off):
  - the tables (lam, keep, hm, the light's gl) with the native sample loop fed the sim's tanT / tanD / sd / cd / cth =
    cos theta (and its k8 / inv1t): bit for bit;
  - lidOpacity / lidWet / lidGloss on the sim's tables: bit for bit;
  - each side from its own trig (the firmware's float32 tanf / sinf / cosf / logf, the sim's double ones rounded, an ulp
    apart on ~1-3 % of arguments): laws whose trig agree, tables within 2e-6 relative and points within 1e-5; where an
    input differs, the dish's root near the back line is ill-conditioned (z + 1 -> 0, a near-tangent discriminant), so a
    one-ulp input moves lam there by up to ~1e-4 relative on the sim's own maths too. Those laws are held to the native
    loop's measured sensitivity, that law's own and that entry's: 2 x sum over inputs k of (ulps apart in k) x (the
    largest move one ulp of k makes in the entry, both signs: the native loop fed the sim's trig, nudged) + 2e-6
    relative; the points to the first-order bound of their tables' differences (+ 2e-6). The plain 2e-6 / 1e-5 counts
    are printed too;
  - lidKey: bit for bit;
  - hm (the meniscus rise / R) with the tables (fed: bit for bit; own trig: the tables' bound, its own one-ulp
    sensitivity) and lidRimW(law, R) for R 4..60 px (20 and 26.5 included) on every law: bit for bit given the same hm
    (the native one on the sim's hm; each side's own against a float32 model of it), own trig within the bound of the
    hm difference;
  - both sides: every value finite, lam in [0, 4] and non-increasing over u, keep / opacity / wet / gloss in [0, 1], gl
    in [0, 1] and non-decreasing over u.
Pinned second-to-last law, the front-wall branch (review 1: tau 0, delta 75 deg, contactAngle 20, transparency 0.08):
lam > 1 at u = 1 / 16, non-increasing, no 0 before the last entry, on both sides.
Pinned last law, the board pose (tau 13 deg, delta 11 deg, contactAngle 70, transparency 0.08): lam at u 0 / .25 / .5 /
.75 / 1 = 1.528 / 0.662 / 0.369 / 0.164 / 0 and F = 1 - keep at u .25 / .5 = 0.109 / 0.057, within 2e-3 on both sides
(docs/lid-fill/model.md); hm 0.1763 (tan 10 deg) within 1e-4 and lidRimW at R 20 = 1.234 within 2e-3. The back contact
band's clamps: contactAngle 20 (the front-wall law) at R 20 -> 3 (LID_RIM_MAX), contactAngle 89 (a pinned law) -> 0.5
(LID_RIM_MIN), on both sides.
Pinned light laws (the board pose, contactAngle 64 / 45 / 85): gl at the back contact line (the last entry) 0.829 within
2e-3 / 1 / 0, on both sides (docs/lid-fill/model.md "Dense lid").
The lid's rows through the thick glass (lidRowsSamples / lidRowsBuild, sim lidRowsBuild), every law at the geometries
GEOMS (bore r, outer radius Ro, rows H; Ro <= r the thin wall): fed the sim's trig bit for bit, own trig bit for bit where
the trig agrees, else within 1e-3 px / 1e-4 in q; finite, q in [0, 1]. The stand pose law (STAND9: tau 13, delta 9 deg),
every geometry: sB >= sF on the lid's rows, sF non-decreasing in |b| from the centre outward. Pins (lidRowSample):
r 16.5, Ro 25: b / r 0 / .5 / 1 / 1.2 / 1.33723 -> sF -6.878 / -6.237 / -3.997 / -2.327 / -0.639, sB 5.968 / 4.872 /
-3.997 within 5e-3; thin wall (Ro = r): sF = -T sqrt(r^2 - b^2), sB = +T sqrt(r^2 - b^2) within 1e-4.
Floating foam (docs/fizz-meniscus/brief-impl2.md; Astra astra-model3.md): lidFoam's pose constants (D, K, Ja, Js, Jw,
Kw, Tw, 1 / cos delta) bit for bit on the grid and pinned at the board pose (tau 13, delta 6 deg) to Astra's J_a, K, J_w,
K_w, J_s, a, D within 5e-6; lidFloatShape on 417 b in [0, 50] bit for bit, pinned at b 0.01 / 0.1 / 1 / 3 / 10 to her H,
rho0, d, rho, eta, F (and C, v at 0 .. 10) within 1e-3, b 0 the round limits exactly, no jump at the 0.01 seam, b > 10
= 10; lidFloatPf on 907 (pose, b) bit for bit, the board pose's pf(b) within 1e-3 of hers, b 0 = lidFoamPf.
The foam's pf (lidFoamPf, sim lidFoamPf) and lidFoam's a, R, hz, wb (docs/fizz-meniscus/model.md): a grid of tau -0.5..0.6, delta -0.5..1.3 rad bit for bit; pins tau 13 deg,
delta 9 deg -> 0.309 within 3e-3 (and a double model's D 0.455 / a 0.528 within 2e-3), tau 0 / e 10 -> 0.44 and
tau 25 / e 22 -> 0.22 within 1e-2.
The water's reach (lidReachL, b_L = min(Ro, r W / C), W = sqrt(n_l^2 - p^2), n_l 4/3): every row past it holds b_L's
front line (bits); tables with tau >= 0: no row above it; pin r 16.5, Ro 25, stand: b 22.1205 / 23 / 24 / 25 -> -0.5877
within 5e-3, all equal. The eye at the 75 deg clamp (D75): the largest row-to-row front-line step, printed (r 16.5, Ro 25).
The meniscus' light all round (glR, lidRowLight): the law's zc / cth in its tables (bit for bit, fed); glR on the first
GLR_GEOMS geometries of every law, fed bit for bit, own trig within 1e-4, finite in [0, 1]; the centre row equals the law's
gl at u_j within 2e-6 (every law, so the board pose's contactAngle 64 / 45 / 85 too; the centre row's light is the
cap intersection now, the same dish point by another float32 root: gl is up to 8.3e-7 off a float64 trace, glR 1.0e-6); the board pose with contactAngle
60, b / r 0.9: the side lit near u 0.5 (> 0.5). Its front (u 0) is not 0 there: the centre plane's front point is
z_c(0) = 0.554, so the row's point is 0.22 of the way along its chord, (0.81, 0.46): |y| > z, a side, lit 0.345 by the
weight as specified; the front reads 0 on the centre row.
Also a native run under ASan / UBSan (--no-asan skips it). Exits 1 on any failure.
"""
import argparse, math, os, random, struct, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SIM = ROOT / 'sim'
DRIVER = r'''
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "lid_law.h"
static float fh(const char *s) { uint32_t u = (uint32_t)strtoul(s, nullptr, 16); float f; memcpy(&f, &u, 4); return f; }
static void ph(float f) { uint32_t u; memcpy(&u, &f, 4); printf(" %08x", u); }
static int words(char *line, char **w, int n) {
  int k = 0; for (char *t = strtok(line, " \t\r\n"); t && k < n; t = strtok(nullptr, " \t\r\n")) w[k++] = t; return k;
}
#define LWORDS (1 + 7 + 5 * (LID_N + 1) + 2)
// "L tanT tanD sd cd cth k8 inv1t lam keep hm gl" of the sim's output (fed mode)
static bool readLaw(FILE *f, float *trig, LidLaw &L) {
  static char line[8192]; char *w[LWORDS + 4];
  while (fgets(line, sizeof line, f)) {
    if (line[0] != 'L') continue;
    if (words(line, w, LWORDS + 4) != LWORDS) return false;
    int k = 1; for (int i = 0; i < 5; i++) trig[i] = fh(w[k++]);
    L.k8 = fh(w[k++]); L.inv1t = fh(w[k++]);
    for (float &v : L.lam) v = fh(w[k++]);
    for (float &v : L.keep) v = fh(w[k++]);
    L.hm = fh(w[k++]);
    for (float &v : L.gl) v = fh(w[k++]);
    for (float &v : L.zc) v = fh(w[k++]);
    L.cth = fh(w[k++]);
    for (float &v : L.dS) v = fh(w[k++]);
    return true;
  }
  return false;
}
#define RMAX 64
// "Rw tanT tanD p C ..." of the sim's output (fed mode): its trig
static bool readRows(FILE *f, float *tr) {
  static char line[16384]; char *w[8];
  while (fgets(line, sizeof line, f)) {
    if (strncmp(line, "Rw ", 3)) continue;
    if (words(line, w, 5) != 5) return false;
    for (int i = 0; i < 4; i++) tr[i] = fh(w[i + 1]);
    return true;
  }
  return false;
}
static void printReach(const float *tr, float r, float Ro) {   // "Rl": the front line at the water's own reach
  float sF, sB, q; lidRowSample(lidReachL(r, Ro > r ? Ro : r, tr[2], tr[3]), tr[0], tr[1], tr[2], tr[3], r, Ro, sF, sB, q);
  printf("Rl"); ph(sF); printf("\n");
}
static float glR[RMAX * LID_GLR_N1];
static void printGlR(int H) { printf("Rg"); for (int i = 0; i < H * LID_GLR_N1; i++) { ph(glR[i]); } printf("\n"); }
static void printRows(const LidLaw &law, const float *tr, float r, float Ro, int H, bool g) {
  static float sF[RMAX], sB[RMAX], q[RMAX], dY[RMAX]; LidRowsK k;
  lidRowsSamples(sF, sB, q, glR, H, k, law, tr[0], tr[1], tr[2], tr[3], r, Ro, nullptr, dY);
  printf("Rw"); for (int i = 0; i < 4; i++) ph(tr[i]); ph(k.tg); ph(k.sB0); ph(k.sFr);
  for (int i = 0; i < H; i++) { ph(sF[i]); }
  for (int i = 0; i < H; i++) { ph(sB[i]); }
  for (int i = 0; i < H; i++) { ph(q[i]); }
  for (int i = 0; i < H; i++) { ph(dY[i]); }
  printf("\n");
  printReach(tr, r, Ro);
  if (g) printGlR(H);
}
int main(int argc, char **argv) {
  if (argc < 3) return 2;
  const bool nudge = !strcmp(argv[1], "nudge"), fedMode = nudge || !strcmp(argv[1], "fed");
  FILE *job = fopen(argv[2], "r"); if (!job) return 2;
  FILE *fed = fedMode ? fopen(argv[3], "r") : nullptr, *fedR = fedMode ? fopen(argv[3], "r") : nullptr;
  if (fedMode && !(fed && fedR)) return 2;
  char line[1024]; char *w[8]; LidLaw L{}, S{}; bool have = false; float tauW = 0, deltaW = 0, trigW[5] = {0, 0, 0, 0, 0};
  while (fgets(line, sizeof line, job)) {
    const int n = words(line, w, 8);
    if (n == 6 && !strcmp(w[0], "W")) {
      const float tau = fh(w[1]), delta = fh(w[2]), th = fh(w[3]), tr = fh(w[4]), ror = fh(w[5]);
      float trig[5]; tauW = tau; deltaW = delta;
      if (fedMode) {   // the sample loop from the sim's trig; the points on the sim's own tables
        if (!readLaw(fed, trig, S)) { fprintf(stderr, "fed: sim law missing\n"); return 3; }
        lidLawSamples(L, trig[0], trig[1], trig[2], trig[3], trig[4], ror); L.k8 = S.k8; L.inv1t = S.inv1t;   // S.hm: the sim's
        if (nudge) {   // the sample loop's sensitivity: each input one ulp up / down ("N input sign lam keep")
          for (int i = 0; i < 5; i++) for (int sg = -1; sg <= 1; sg += 2) {
            float t2[5]; memcpy(t2, trig, sizeof t2); t2[i] = nextafterf(t2[i], sg * INFINITY);
            LidLaw V{}; lidLawSamples(V, t2[0], t2[1], t2[2], t2[3], t2[4], ror);
            printf("N %d %d", i, sg); for (float v : V.lam) ph(v); for (float v : V.keep) ph(v); ph(V.hm); for (float v : V.gl) ph(v); for (float v : V.zc) ph(v); ph(V.cth); for (float v : V.dS) ph(v); printf("\n");
          }
          continue;
        }
      } else {
        lidLawBuild(L, tau, delta, th, tr, ror);
        const float thr = fizzMx(20, fizzMn(89, th)) * (float)(M_PI / 180);
        trig[0] = tanf(tau); trig[1] = tanf(delta); trig[2] = sinf(delta); trig[3] = cosf(delta); trig[4] = cosf(thr);
        S = L;
      }
      memcpy(trigW, trig, sizeof trigW);
      printf("L"); for (float v : trig) ph(v); ph(L.k8); ph(L.inv1t); for (float v : L.lam) ph(v); for (float v : L.keep) ph(v); ph(L.hm); for (float v : L.gl) ph(v); for (float v : L.zc) ph(v); ph(L.cth); for (float v : L.dS) ph(v); printf("\n");
      have = true;
    } else if ((n == 4 || n == 5) && !strcmp(w[0], "G") && have && !nudge) {   // the lid's rows (fed: the sim's trig of them)
      const float r = fh(w[1]), Ro = fh(w[2]); const int H = atoi(w[3]); if (H > RMAX) return 4;
      const bool g = n == 5 && !strcmp(w[4], "g");
      float tr[4];
      if (fedMode) { if (!readRows(fedR, tr)) { fprintf(stderr, "fed: sim rows missing\n"); return 3; } }
      else {   // lidRowsBuild itself, and its trig printed
        static float sF[RMAX], sB[RMAX], q[RMAX], dY[RMAX]; LidRowsK k; lidRowsBuild(sF, sB, q, glR, H, k, L, tauW, deltaW, r, Ro, nullptr, dY);
        tr[0] = tanf(tauW); tr[1] = tanf(deltaW); tr[2] = sinf(deltaW); tr[3] = cosf(deltaW);
        printf("Rw"); for (int i = 0; i < 4; i++) ph(tr[i]); ph(k.tg); ph(k.sB0); ph(k.sFr);
        for (int i = 0; i < H; i++) { ph(sF[i]); }
  for (int i = 0; i < H; i++) { ph(sB[i]); }
  for (int i = 0; i < H; i++) { ph(q[i]); }
  for (int i = 0; i < H; i++) { ph(dY[i]); }
  printf("\n");
        printReach(tr, r, Ro);
        if (g) printGlR(H);
        continue;
      }
      printRows(L, tr, r, Ro, H, g);
    } else if (n == 4 && !strcmp(w[0], "S") && have && !nudge) {   // one row at b (the law's trig: fed the sim's, else its own)
      const float b = fh(w[1]), r = fh(w[2]), Ro = fh(w[3]);
      const float tr[4] = {fedMode ? trigW[0] : tanf(tauW), fedMode ? trigW[1] : tanf(deltaW), fedMode ? trigW[2] : sinf(deltaW), fedMode ? trigW[3] : cosf(deltaW)};
      float sF, sB, q; lidRowSample(b, tr[0], tr[1], tr[2], tr[3], r, Ro, sF, sB, q);
      printf("Sr"); ph(sF); ph(sB); ph(q); printf("\n");
    } else if (n == 4 && !strcmp(w[0], "X") && have && !nudge) {   // the light along a row at b (the law's trig as for S)
      const float b = fh(w[1]), r = fh(w[2]), Ro = fh(w[3]);
      const float tr[4] = {fedMode ? trigW[0] : tanf(tauW), fedMode ? trigW[1] : tanf(deltaW), fedMode ? trigW[2] : sinf(deltaW), fedMode ? trigW[3] : cosf(deltaW)};
      float o[LID_GLR_N1]; lidRowLightSample(L, b, tr[0], tr[1], tr[2], tr[3], r, Ro, o);
      printf("Xg"); for (float v : o) ph(v); printf("\n");
    } else if (n == 3 && !strcmp(w[0], "Q") && !nudge) {   // the foam's pf (no libm: the same on both modes)
      const LidFoam lf = lidFoam(fh(w[1]), fh(w[2]));
      printf("Pf"); ph(lf.pf); ph(lf.a); ph(lf.R); ph(lf.hz); ph(lf.wb); ph(lf.D); ph(lf.K); ph(lf.Ja); ph(lf.Js); ph(lf.Jw); ph(lf.Kw); ph(lf.Tw); ph(lf.icd);
      ph(lidFoamPf(fh(w[1]), fh(w[2]))); printf("\n");
    } else if (n == 2 && !strcmp(w[0], "B") && !nudge) {   // the floating foam's shape (lidFloatShape)
      const LidFloat sh = lidFloatShape(fh(w[1]));
      printf("Bs"); ph(sh.b); ph(sh.H); ph(sh.rho0); ph(sh.d); ph(sh.rho); ph(sh.Rf); ph(sh.m); ph(sh.F); ph(sh.eta); ph(sh.v); ph(sh.C); ph(sh.q); printf("\n");
    } else if (n == 4 && !strcmp(w[0], "BP") && !nudge) {   // its park position (lidFloatPf)
      printf("Bp"); ph(lidFloatPf(lidFoam(fh(w[1]), fh(w[2])), lidFloatShape(fh(w[3])))); printf("\n");
    } else if (n == 3 && !strcmp(w[0], "K") && !nudge) {
      printf("Y"); ph(lidKey(fh(w[1]), fh(w[2]))); printf("\n");
    } else if (n == 2 && !strcmp(w[0], "R") && have && !nudge) {   // the back contact band on S's hm (fed: the sim's)
      printf("M"); ph(lidRimW(S, fh(w[1]))); printf("\n");
    } else if (n == 3 && !strcmp(w[0], "P") && have && !nudge) {
      const float q = fh(w[1]), u = fh(w[2]);
      printf("O"); ph(lidOpacity(S, q, u)); ph(lidWet(S, q, u)); ph(lidGloss(S, u)); printf("\n");
    }
  }
  return 0;
}
'''

def f32(v):
    return struct.unpack('<f', struct.pack('<f', v))[0]

def hx(v):
    return '%08x' % struct.unpack('<I', struct.pack('<f', f32(v)))[0]

def fl(h):
    return struct.unpack('<f', struct.pack('<I', int(h, 16)))[0]

PIN = (math.radians(13), math.radians(11), 70, 0.08)
FRONT = (0, math.radians(75), 20, 0.08)   # review 1: the refracted ray runs to the front wall
# poses whose table takes the front-wall path below the cap of 4 (rare: ~1 in 10^4 of a tau x delta x theta grid), so the
# fed comparison holds that branch's arithmetic bit for bit
FRONT_LOW = [(0.49, 0.8775, 29, 0.08), (0.2333, 0.8612, 35, 0.08), (0.16, 0.8775, 35, 0.5)]
PIN_LAM = [(0, 1.528), (8, 0.662), (16, 0.369), (24, 0.164), (32, 0.0)]   # table index (u = i / 32), lam
PIN_F = [(8, 0.109), (16, 0.057)]                                            # 1 - keep
TH89 = (0, math.radians(11), 89, 0.08)   # the back contact band's floor (lidRimW 0.5 at R 20)
RADII = [4, 4.5, 5, 6, 7.25, 8, 10, 12.5, 15, 17.75, 20, 22, 26.5, 30, 33.3, 40, 47.1, 52, 60]   # lidRimW's R, px
PIN_HM, PIN_RIM, R_PIN = 0.1763, 1.234, RADII.index(20)
# the lid's rows: (r, Ro, H) per law; the stand pose of model.md (tau 13, delta 9 deg) and its pins
GEOMS = [(16.5, 25, 51), (16.5, 16.5, 34), (10, 13, 27), (20.25, 26.5, 54), (4, 7.5, 16), (1, 1.5, 4), (8, 6, 13), (19.5, 26.5, 54)]
STAND9 = (math.radians(13), math.radians(9), 70, 0.08)
ROW_PINS = [(0, -6.878, 5.968), (0.5, -6.237, 4.872), (1.0, -3.997, -3.997), (1.2, -2.327, None), (1.33723, -0.639, None)]
THIN_B = [0, 0.25, 0.5, 0.75, 0.9, 1.0]
# past the water's own reach b_L = r W / C (W = sqrt(n_l^2 - p^2), n_l 4/3: 22.1204 px at the stand) the front line is held
# at its value there: rows b 23 / 24 / 25 (Ro) equal b_L's (22.1205: just past it, clamped to it)
WATER_B, WATER_SF = [22.1205, 23, 24, 25], -0.5877
D75 = (math.radians(13), math.radians(75), 70, 0.08)   # the eye at the clamp (lidAngles' 75 deg): the row-to-row step
# the meniscus' light all round (glR, lidRowLight): its table on the first GLR_GEOMS geometries of every law; the board pose
# with contactAngle 60 (CA60): a row at b / r = 0.9 lit on its side near u = 0.5 (> 0.5), not at its front (u = 0: 0)
GLR_GEOMS = 2
# the warp through the surface (dS): the stand (tau 13, e 22 -> delta 9 deg), r 18.5, Ro 25, contactAngle 60; Astra's
# outer-rear-wall displacements at u .25 / .5 / .75 / .9 (astra-review6.md part 2), px at r 18.5, within 0.3 px
DS_PIN = (math.radians(13), math.radians(9), 60, 0.86, 25 / 18.5)
DS_U, DS_WANT, DS_R = [0.25, 0.5, 0.75, 0.9], [9.12, 4.99, 2.81, 1.95], 18.5
CA60, CA60_B = (math.radians(13), math.radians(11), 60, 0.08), [0.9]
PF_PINS = [((math.radians(13), math.radians(9)), 0.309, 3e-3), ((0.0, math.radians(10)), 0.44, 1e-2), ((math.radians(25), math.radians(-3)), 0.22, 1e-2)]
# the light on the lid: gl at the back contact line on the board pose for contactAngle 64 / 45 / 85 (docs/lid-fill/model.md)
GL_PINS = [((math.radians(13), math.radians(11), 64, 0.08), 0.829, 2e-3), ((math.radians(13), math.radians(11), 45, 0.08), 1.0, 0.0),
           ((math.radians(13), math.radians(11), 85, 0.08), 0.0, 0.0)]

# floating foam (docs/fizz-meniscus/brief-impl2.md; Astra astra-model3.md): the board pose (e 19, tau 13, delta 6 deg) and her
# pose constants there (J_a, K, J_w, K_w, J_s; a, D), her shape table (b: H, rho0, d, rho, eta, F; C, v) and her pf(b)
BOARD_POSE = (math.radians(13), math.radians(6))
FLOAT_POSE_PINS = {'Ja': 0.950727, 'K': 0.327361, 'Jw': 0.956680, 'Kw': 0.301574, 'Js': 0.329251, 'a': 0.464297, 'D': 0.404829}
FLOAT_SHAPE_PINS = {0.01: (0.034, 0.292, 1.947, 0.115, 0.031, 0.003), 0.1: (0.188, 0.682, 1.703, 0.353, 0.155, 0.033),
                    1: (0.638, 1.099, 0.987, 0.870, 0.381, 0.257), 3: (0.882, 1.160, 0.589, 1.097, 0.386, 0.496),
                    10: (1.074, 1.155, 0.263, 1.227, 0.302, 0.772)}
FLOAT_CV_PINS = {0: (-1.000, 1.000), 0.01: (-0.986, 0.992), 0.1: (-0.899, 0.959), 0.3: (-0.770, 0.921), 1: (-0.522, 0.847),
                 3: (-0.265, 0.710), 10: (-0.086, 0.479)}
FLOAT_PF_PINS = [(0.0, 0.327320), (0.01, 0.332428), (0.1, 0.365234), (0.3, 0.416677), (1.0, 0.517212), (3.0, 0.618815), (10.0, 0.684114)]
FLOAT_BS = sorted({0.0, 1e-6, 1e-4, 0.003, 0.0099, 0.0099999, 0.01, 0.0100001, 0.03, 0.1, 0.3, 1.0, 3.0, 9.99, 10.0, 10.5, 50.0}
                  | {10 ** (-6 + 7 * i / 400) for i in range(401)})

ROR_SET = [1, 25 / 18.5, 1.25, 1.5, 2.0]   # Ro / r of the laws' back glass (dS), by law index: no rnd draw
def Wl(v, ror=1):   # a law line: tau delta contactAngle transparency Ro / r
    return 'W ' + ' '.join(hx(x) for x in (*v[:4], v[4] if len(v) > 4 else ror))
def make_job(laws, points, seed):
    rnd = random.Random(seed)
    lines = []
    def pick(special, lo, hi, p=0.25):
        return rnd.choice(special) if rnd.random() < p else rnd.uniform(lo, hi)
    def pts():
        for k in range(points):
            q = pick([0, 1, 0.5], 0, 1, 0.1)
            if k < 14: u = (-0.1, 0, 1, 1.1, 0.5, 1 / 32, 31 / 32, -6, -1, -0.5, -0.01, 1.01, 1.5, 3)[k]
            elif k % 4 == 0: u = rnd.uniform(-6, 3)    # the law's own coordinate (lo + hi) / 2w: below 0 by up to hw / w
            else: u = rnd.uniform(-0.1, 1.1)
            lines.append('P ' + hx(q) + ' ' + hx(u))
        lines.extend('R ' + hx(r) for r in RADII)   # no rnd: the key job below keeps its draws
        lines.extend(f'G {hx(r)} {hx(ro)} {h}' + (' g' if gi < GLR_GEOMS else '') for gi, (r, ro, h) in enumerate(GEOMS))
    for _ in range(laws):
        tau = pick([0, -0.5, 0.6, math.radians(13)], -0.5, 0.6)
        delta = pick([0, 1.3, math.radians(11)], 0, 1.3)
        theta = pick([0, 20, 70, 89, 90, 120], 0, 120, 0.4)
        t = pick([0, 0.08, 0.8, 1, 0.01, 0.999], 0, 1, 0.4)
        lines.append(Wl((tau, delta, theta, t), ROR_SET[_ % len(ROR_SET)]))
        pts()
    for w, _, _ in GL_PINS:   # (no rnd in pts' fixed part: the draws of the laws above and the key job keep theirs)
        lines.append(Wl(w))
        pts()
    lines.append(Wl(STAND9))
    pts()
    lines.extend(f'S {hx(b * 16.5)} {hx(16.5)} {hx(25)}' for b, _, _ in ROW_PINS)
    lines.extend(f'S {hx(b * 16.5)} {hx(16.5)} {hx(16.5)}' for b in THIN_B)
    lines.extend(f'S {hx(b)} {hx(16.5)} {hx(25)}' for b in WATER_B)
    lines.append(Wl(D75))
    pts()
    lines.append(Wl(CA60))
    pts()
    lines.extend(f'X {hx(b * 16.5)} {hx(16.5)} {hx(25)}' for b in CA60_B)
    lines.append(Wl(DS_PIN))
    pts()
    lines.append(Wl(TH89))
    pts()
    for w in FRONT_LOW:
        lines.append(Wl(w))
        pts()
    lines.append(Wl(FRONT))
    pts()
    lines.append(Wl(PIN))
    pts()
    lines += key_job(rnd)
    lines.extend(f'Q {hx(t)} {hx(d)}' for (t, d), _, _ in PF_PINS)
    lines.extend(f'Q {hx(-0.5 + 0.02 * i)} {hx(-0.5 + 0.02 * j)}' for i in range(56) for j in range(91))
    lines.append(f'Q {hx(BOARD_POSE[0])} {hx(BOARD_POSE[1])}')   # the floating foam's board pose (Astra astra-model3)
    lines.extend(f'B {hx(b)}' for b in FLOAT_BS)
    lines.extend(f'BP {hx(BOARD_POSE[0])} {hx(BOARD_POSE[1])} {hx(b)}' for b, _ in FLOAT_PF_PINS)
    lines.extend(f'BP {hx(-0.4 + 0.1 * i)} {hx(-0.4 + 0.1 * j)} {hx(b)}' for i in range(10) for j in range(15) for b in (0.0, 0.004, 0.05, 0.7, 4.0, 12.0))
    return '\n'.join(lines) + '\n'

def nextf(v, n):   # the float n ulps from float v (finite, n may be negative)
    i = struct.unpack('<i', struct.pack('<f', f32(v)))[0]
    i = i if i >= 0 else -(i & 0x7fffffff)   # ordered by value
    j = i + n
    return struct.unpack('<f', struct.pack('<i', j if j >= 0 else (-j) | -0x80000000))[0]

NAN_HEX = '7fc00000'
def key_job(rnd):
    out = []
    def K(angle, key): out.append('K ' + hx(angle) + ' ' + (key if isinstance(key, str) else hx(key)))
    STEPS = 1024   # lid_law.h / lidLaw.ts LID_KEY_STEPS
    step = lambda a: math.floor(f32(f32(a * STEPS) + 0.5)) / STEPS
    for _ in range(600):   # step boundaries (n + 0.5) / STEPS and an ulp or two around them
        b = (rnd.randint(-720, 1600) + 0.5) / STEPS
        for d in (-2, -1, 0, 1, 2):
            a = nextf(b, d)
            K(a, NAN_HEX); K(a, step(a)); K(a, step(a) + 1 / STEPS)
    for _ in range(600):   # the hold edges: key +- 0.6 / STEPS and an ulp or two around
        key = rnd.randint(-720, 1600) / STEPS
        for e in (f32(0.6 / STEPS), -f32(0.6 / STEPS)):
            for d in (-2, -1, 0, 1, 2): K(nextf(f32(key + e), d), key)
    for _ in range(1000):  # random angles and keys
        a = rnd.uniform(-0.6, 1.4)
        K(a, rnd.choice([NAN_HEX, step(a), step(a) - 1 / STEPS, rnd.uniform(-0.6, 1.4), a]))
    K(0.0, NAN_HEX); K(-0.0, NAN_HEX); K(0.0, -0.0); K(-0.5 / STEPS, NAN_HEX); K(0.5 / STEPS, NAN_HEX)
    return out

EXTRA = {}
def parse(text, tag=None):
    L = []; O = []; Y = []; M = []; X = {'Rw': [], 'Sr': [], 'Pf': [], 'Rl': [], 'Rg': [], 'Xg': [], 'Bs': [], 'Bp': []}
    for line in text.split('\n'):
        w = line.split()
        if not w: continue
        if w[0] == 'L': L.append(w[1:])
        elif w[0] == 'O': O.append(w[1:])
        elif w[0] == 'Y': Y.append(w[1])
        elif w[0] == 'M': M.append(w[1])
        elif w[0] in X: X[w[0]].append(w[1:])
    if tag: EXTRA[tag] = X
    return L, O, Y, M

N1 = 33
NV = 5 * N1 + 2   # the sample loop's values: lam, keep, hm, gl, zc, cth, dS
def fields(l):   # -> trig[5], k8, inv1t, lam[33], keep[33] as hex strings (hmOf: hm, glOf: gl)
    return l[:5], l[5], l[6], l[7:7 + N1], l[7 + N1:7 + 2 * N1]

def hmOf(l):
    return l[7 + 2 * N1]

def glOf(l):
    return l[8 + 2 * N1:8 + 3 * N1]

def zcOf(l):
    return l[8 + 3 * N1:8 + 4 * N1]

def cthOf(l):
    return l[8 + 4 * N1]

def dSOf(l):
    return l[9 + 4 * N1:9 + 5 * N1]

def valName(j):   # index into lam, keep, hm, gl, zc, cth -> (name, entry)
    return ('lam', j) if j < N1 else ('keep', j - N1) if j < 2 * N1 else ('hm', 0) if j == 2 * N1 else ('gl', j - 2 * N1 - 1) if j <= 3 * N1 \
        else ('zc', j - 3 * N1 - 1) if j <= 4 * N1 else ('cth', 0) if j == 4 * N1 + 1 else ('dS', j - 4 * N1 - 2)

def rimModel(hm, r):   # lidRimW in float32 (sim: max(0.5, min(3, F(F(hm F(R)) F(0.35)))))
    return max(0.5, min(3.0, f32(f32(hm * f32(r)) * f32(0.35))))

def sane(L, O, side):
    bad = 0
    for i, l in enumerate(L):
        _, k8, inv, lam, keep = fields(l)
        v = [fl(h) for h in [k8, inv, *lam, *keep]]
        lv = [fl(h) for h in lam]; gv = [fl(h) for h in glOf(l)]; zv = [fl(h) for h in zcOf(l)]; dv = [fl(h) for h in dSOf(l)]
        ok = all(math.isfinite(x) for x in v + gv + zv + [fl(cthOf(l))]) and len(zv) == N1 and all(-1 <= x <= 1 for x in zv) \
            and all(zv[j] >= zv[j + 1] for j in range(N1 - 1)) and 0 < fl(cthOf(l)) <= 1 and len(dv) == N1 and all(math.isfinite(x) and -1 <= x <= 1 for x in dv) and all(0 <= x <= 4 for x in lv) and all(0 <= fl(h) <= 1 for h in keep) \
            and all(lv[j] >= lv[j + 1] for j in range(N1 - 1)) and len(gv) == N1 and all(0 <= x <= 1 for x in gv) \
            and all(gv[j] <= gv[j + 1] for j in range(N1 - 1))
        if not ok:
            bad += 1
            if bad <= 3: print(f'{side} law {i}: out of range')
    for i, o in enumerate(O):
        v = [fl(h) for h in o]
        if not all(math.isfinite(x) and 0 <= x <= 1 for x in v):
            bad += 1
            if bad <= 3: print(f'{side} point {i}: out of range {v}')
    return bad

def check_glr(X, sL, nL, fL, nl, iGl, iStand, fails):
    """The rows' light (glR) and the law's zc behind it; returns the report lines."""
    out = []; S, N, Fd = X['sim'], X['own'], X['fed']; G1 = 17; ng = GLR_GEOMS
    if not (len(S['Rg']) == len(N['Rg']) == len(Fd['Rg']) == nl * ng):
        fails.append('glR (counts)'); return [f'glR: counts {len(S["Rg"])} / {len(N["Rg"])} / {len(Fd["Rg"])}, want {nl * ng}']
    fedDiff = sum(1 for a_, b_ in zip(S['Rg'], Fd['Rg']) for x, y in zip(a_, b_) if x != y)
    if fedDiff: fails.append('glR (sim trig, bits)')
    nv = eq = over = bad = 0; worst = 0.0
    for k, (a_, b_) in enumerate(zip(S['Rg'], N['Rg'])):
        li, gi = divmod(k, ng); same = S['Rw'][li * len(GEOMS) + gi][:4] == N['Rw'][li * len(GEOMS) + gi][:4] and sL[li][:5] == nL[li][:5]
        for x, y in zip(a_, b_):
            u, v = fl(x), fl(y); nv += 1; eq += x == y; worst = max(worst, abs(u - v))
            if not (math.isfinite(u) and math.isfinite(v) and 0 <= u <= 1 and 0 <= v <= 1): bad += 1
            if (same and x != y) or abs(u - v) > 1e-4: over += 1
    if over: fails.append('glR (own trig)')
    if bad: fails.append('glR (ranges)')
    out.append(f'glR: {nl} laws x {ng} geometries (rows x 17), the sim\'s trig: {fedDiff} values differ in a bit; own trig: {eq}/{nv} bit-identical, worst {worst:.3g}, '
               f'{over} over (bits where the trig agrees, else 1e-4); {bad} non-finite or out of [0, 1]')
    # the centre row (r 16.5, Ro 25, H 51: row 25, b = 0) is the law's gl at u_j = j / 16 (= gl[2 j]), every law, each side
    cw = 0.0; cBad = 0; cAt = None
    for side, X_, L_ in (('sim', S, sL), ('native', N, nL), ('native fed', Fd, fL)):
        for li in range(nl):
            row = X_['Rg'][li * ng][25 * G1:26 * G1]; gl = glOf(L_[li])
            for j in range(G1):
                d = abs(fl(row[j]) - fl(gl[2 * j]))
                if d > cw: cw, cAt = d, (side, li, j, fl(row[j]), fl(gl[2 * j]), fl(zcOf(L_[li])[2 * j]))
                if d > 2e-6: cBad += 1   # (both float32 roots of the same dish point: gl itself is up to 8.3e-7 off a float64 trace, glR 1.0e-6)
    pins = []
    for k, (w, _, _) in enumerate(GL_PINS):
        row = S['Rg'][(iGl + k) * ng][25 * G1:26 * G1]
        pins.append(f'contactAngle {w[2]}: ' + ' '.join(f'{fl(h):.3f}' for h in row[::4]))
    if cBad: fails.append('glR centre row = gl')
    out.append(f'glR centre row vs gl at u_j: {nl} laws x 3 sides, worst {cw:.2g} ({cAt[0]} law {cAt[1]} u_{cAt[2]}: glR {cAt[3]:.9g} gl {cAt[4]:.9g}, z_c {cAt[5]:.6g}), {cBad} over 2e-6; board pose (sim), u 0 / .25 / .5 / .75 / 1: ' + '; '.join(pins))
    # the side lit: board pose, contactAngle 60, b / r = 0.9
    sBad = 0; got = []
    for side, X_ in (('sim', S), ('native', N), ('native fed', Fd)):
        v = [fl(h) for h in X_['Xg'][0]]
        ok = v[8] > 0.5 and all(0 <= x <= 1 for x in v); sBad += not ok   # (u 0 is not 0 off the centre: see the docstring)
        got.append(f'{side} u 0 {v[0]:.3f}, .25 {v[4]:.3f}, .5 {v[8]:.3f}, .75 {v[12]:.3f}, 1 {v[16]:.3f}')
    if sBad: fails.append('glR side pin')
    out.append('glR side (board pose, contactAngle 60, b / r 0.9): ' + '; '.join(got) + f': want u .5 > 0.5 (the front, u 0, is 0 on the centre row: the gl check above): {"ok" if not sBad else "MOVED"}')
    return out

def check_rows(X, nl, iStand, fails):
    """The lid's rows, the row pins and the foam's pf (see the docstring); returns the report lines."""
    out = []
    S, N, Fd = X['sim'], X['own'], X['fed']
    ng = len(GEOMS)
    if not (len(S['Rw']) == len(N['Rw']) == len(Fd['Rw']) == nl * ng):
        fails.append('rows (counts)'); return [f'rows: counts {len(S["Rw"])} / {len(N["Rw"])} / {len(Fd["Rw"])}, want {nl * ng}']
    fedDiff = sum(1 for s_, f in zip(S['Rw'], Fd['Rw']) for x, y in zip(s_[4:], f[4:]) if x != y)
    if fedDiff: fails.append('rows (sim trig, bits)')
    nv = 0; eq = 0; worstPx = 0.0; worstQ = 0.0; over = 0; trigEq = 0; bad = 0
    for li in range(nl):
        for gi, (r, ro, H) in enumerate(GEOMS):
            s_, n = S['Rw'][li * ng + gi], N['Rw'][li * ng + gi]
            same = s_[:4] == n[:4]; trigEq += same
            for k, (x, y) in enumerate(zip(s_[4:], n[4:])):
                nv += 1; eq += x == y
                u, v = fl(x), fl(y); isQ = 3 + 2 * H <= k < 3 + 3 * H   # (then dY, px)
                if not (math.isfinite(u) and math.isfinite(v)) or (isQ and not (0 <= u <= 1 and 0 <= v <= 1)): bad += 1
                d = abs(u - v)
                if isQ: worstQ = max(worstQ, d)
                else: worstPx = max(worstPx, d)
                if (same and x != y) or d > (1e-4 if isQ else 1e-3): over += 1
    if over: fails.append('rows (own trig)')
    if bad: fails.append('rows (ranges)')
    out.append(f'lid rows: {nl} laws x {ng} geometries, the sim\'s trig: {fedDiff} values differ in a bit; own trig: {eq}/{nv} bit-identical '
               f'(trig bit-identical on {trigEq}/{nl * ng}), worst {worstPx:.3g} px / {worstQ:.3g} in q, {over} over (bits where the trig agrees, else 1e-3 px / 1e-4); {bad} non-finite or q out of [0, 1]')
    # the stand pose: sB >= sF on the lid's rows, sF non-decreasing in |b| outward (both halves), on every side and geometry
    stand = 0
    for side, X_ in (('sim', S), ('native', N), ('native fed', Fd)):
        for gi, (r, ro, H) in enumerate(GEOMS):
            w = X_['Rw'][iStand * ng + gi]; sF = [fl(h) for h in w[7:7 + H]]; sB = [fl(h) for h in w[7 + H:7 + 2 * H]]
            yc = (H - 1) / 2; rr = min(r, max(ro, r))
            ok1 = all(sB[i] >= sF[i] for i in range(H) if abs(i - yc) <= r)
            up = [i for i in range(H) if i >= yc]; dn = [i for i in range(H) if i <= yc][::-1]
            ok2 = all(sF[a] <= sF[b] for seq in (up, dn) for a, b in zip(seq, seq[1:]))
            if not (ok1 and ok2):
                stand += 1
                if stand <= 4: out.append(f'stand pose ({side}) r {r} Ro {ro} H {H}: sB >= sF {ok1}, sF non-decreasing outward {ok2}')
    if stand: fails.append('rows (stand pose order)')
    out.append(f'lid rows, stand pose (tau 13, delta 9 deg), {ng} geometries x 3 sides: sB >= sF on the lid rows and sF non-decreasing in |b|: {"ok" if not stand else f"{stand} FAILED"}')
    # pins
    T = math.tan(math.radians(13)) + math.tan(math.radians(9))
    pinBad = 0
    for side, X_ in (('sim', S), ('native', N), ('native fed', Fd)):
        sr = [[fl(h) for h in w] for w in X_['Sr']]
        got = []
        for (b, wF, wB), v in zip(ROW_PINS, sr[:len(ROW_PINS)]):
            ok = abs(v[0] - wF) <= 5e-3 and (wB is None or abs(v[1] - wB) <= 5e-3); pinBad += not ok
            got.append(f'{b:g}: {v[0]:.4f}' + (f' / {v[1]:.4f}' if wB is not None else ''))
        thin = []
        for b, v in zip(THIN_B, sr[len(ROW_PINS):]):
            e = T * math.sqrt(max(0, 16.5 ** 2 - (b * 16.5) ** 2))
            ok = abs(v[0] + e) <= 1e-4 and abs(v[1] - e) <= 1e-4; pinBad += not ok
            thin.append(max(abs(v[0] + e), abs(v[1] - e)))
        out.append(f'row pins ({side}), r 16.5 Ro 25, b / r: sF / sB ' + ', '.join(got) + f'; thin wall: worst |s -+ T sqrt(r^2 - b^2)| {max(thin):.2g}')
    out.append(f'row pins: want sF ' + ' / '.join(f'{x[1]}' for x in ROW_PINS) + ', sB ' + ' / '.join(f'{x[2]}' for x in ROW_PINS if x[2] is not None) + f' within 5e-3, thin 1e-4: {"ok" if not pinBad else "MOVED"}')
    # the water's reach: b_L and past it the same front line (bits), at its pinned value; no row of any law above it
    wBad = 0
    for side, X_ in (('sim', S), ('native', N), ('native fed', Fd)):
        ws = [X_['Sr'][len(ROW_PINS) + len(THIN_B) + k][0] for k in range(len(WATER_B))]
        v = fl(ws[0]); ok = len(set(ws)) == 1 and abs(v - WATER_SF) <= 5e-3; wBad += not ok
        out.append(f'water reach ({side}), r 16.5 Ro 25 stand: sF at b ' + ' / '.join(f'{b:g}' for b in WATER_B) + ' = ' + ' / '.join(f'{fl(h):.4f}' for h in ws) + f' (want {WATER_SF} within 5e-3, all equal): {"ok" if ok else "MOVED"}')
    if len(S['Rl']) != nl * ng or len(N['Rl']) != nl * ng or S['Rl'] != Fd['Rl']: wBad += 1; out.append(f'water reach: Rl counts {len(S["Rl"])} / {len(N["Rl"])}, fed equal {S["Rl"] == Fd["Rl"]}')
    # every row past b_L takes b_L's front line (bits); with the stand tilted back (tau >= 0) no row is above it (tipped
    # forward, tan tau < 0, the front line peaks on the centre row: -Z_F tan tau is largest there, a real shape)
    above = 0; worstAbove = -1e30; held = 0; heldN = 0; nBack = 0
    for X_ in (S, N, Fd):
        for li in range(nl):
            for gi, (r, ro, H) in enumerate(GEOMS):
                w = X_['Rw'][li * ng + gi]; topH = X_['Rl'][li * ng + gi][0]; top = fl(topH)
                p_, C_ = fl(w[2]), fl(w[3]); R_ = max(ro, r)
                bL = min(R_, r * math.sqrt(max(0, (4 / 3) ** 2 - p_ * p_)) / C_) if C_ > 0 and r > 0 else R_
                for i in range(H):
                    if abs(i - (H - 1) / 2) >= bL + 1e-3 and r > 0 and C_ > 0: heldN += 1; held += w[7 + i] != topH
                if fl(w[0]) >= 0:
                    nBack += 1; m = max(fl(h) for h in w[7:7 + H]) - top; worstAbove = max(worstAbove, m)
                    if m > 1e-4: above += 1
    if above or held: wBad += 1
    out.append(f'water reach: rows past b_L hold its front line: {held} of {heldN} rows differ in a bit; tau >= 0: no row above it, {nBack} tables, {above} over (worst {worstAbove:+.3g} px); the sim\'s trig: Rl {"bit-identical" if S["Rl"] == Fd["Rl"] else "DIFFERS"}')
    # the eye at the 75 deg clamp: the largest row-to-row step of the front line (r 16.5, Ro 25, H 51)
    iD = iStand + 1; gi = GEOMS.index((16.5, 25, 51))
    for side, X_ in (('sim', S), ('native', N)):
        sF = [fl(h) for h in X_['Rw'][iD * ng + gi][7:7 + 51]]
        steps = [abs(sF[i + 1] - sF[i]) for i in range(50)]; k = max(range(50), key=lambda i: steps[i])
        out.append(f'delta 75 deg ({side}), r 16.5 Ro 25: largest row-to-row front-line step {steps[k]:.3f} px (rows {k} -> {k + 1}, b {abs(k - 25)} -> {abs(k + 1 - 25)}), third largest {sorted(steps)[-3]:.3f} px')
    if wBad: fails.append('water reach')
    if pinBad: fails.append('row pins')
    # the warp through the surface: dS at the stand (DS_PIN, the law after CA60)
    iDS = iStand + 3; dsBad = 0; dsGot = []
    for side, Ls in (('sim', X['sim_L']), ('native', X['own_L']), ('native fed', X['fed_L'])):
        tab = [fl(h) for h in dSOf(Ls[iDS])]
        def at(u):
            v = min(1.0, max(0.0, u)) * 32; i = min(31, int(v)); return tab[i] + (tab[i + 1] - tab[i]) * (v - i)
        got = [at(u) * DS_R for u in DS_U]; dsBad += any(abs(g - w_) > 0.3 for g, w_ in zip(got, DS_WANT))
        dsGot.append(f'{side} ' + ' / '.join(f'{g:+.2f}' for g in got))
    if dsBad: fails.append('dS pin')
    out.append(f'dS (stand, r 18.5, Ro 25, contactAngle 60), px toward the back line at u .25 / .5 / .75 / .9: ' + '; '.join(dsGot)
               + f'; Astra +9.12 / +4.99 / +2.81 / +1.95 within 0.3: {"ok" if not dsBad else "MOVED"}')
    # pf
    pS, pN, pF = ([w[0] for w in X_['Pf']] for X_ in (S, N, Fd))
    pfDiff = sum(1 for x, y, z in zip(pS, pN, pF) if not (x == y == z)) + abs(len(pS) - len(pN))
    # lidFoam's other values (a, R, hz, wb; docs/fizz-meniscus/model.md) and lidFoamPf = its pf, every word bit for bit
    wS, wN, wF = (X_['Pf'] for X_ in (S, N, Fd))
    lfDiff = sum(1 for x, y, z in zip(wS, wN, wF) if not (x == y == z)) + sum(1 for w in wN if len(w) != 14 or w[13] != w[0])
    if lfDiff: fails.append('foam lidFoam (bits)')
    def foam(t, d):   # the double model: a, R(90 - e), sin(theta_w / 2), min(1, F(theta_w / 2) / F_ref) 48 / 49
        n = 4 / 3; e = t + d; Q = math.sqrt(n * n - math.cos(e) ** 2); se = math.sin(e)
        aa = n * se / (math.cos(d) * Q); R = (((se - Q) / (se + Q)) ** 2 + ((n * n * se - Q) / (n * n * se + Q)) ** 2) / 2
        cw = Q / n; hz = math.sqrt((1 - cw) / 2); ci = math.sqrt((1 + cw) / 2); s2 = 1 - ci * ci; fb = 1
        if n * n * s2 < 1:
            ct = math.sqrt(1 - n * n * s2); fb = (((n * ci - ct) / (n * ci + ct)) ** 2 + ((ci - n * ct) / (ci + n * ct)) ** 2) / 2
        return aa, R, hz, min(1, fb / 0.0463394) * 48 / 49
    lfBad = 0; lfGot = []
    for ((t, d), _, _), w in zip(PF_PINS, wS):
        v = [fl(h) for h in w[1:5]]; m = foam(t, d); lfBad += any(abs(x - y) > 2e-5 for x, y in zip(v, m))
        lfGot.append(f'tau {math.degrees(t):.0f} delta {math.degrees(d):.0f}: a {v[0]:.4f} R {v[1]:.4f} hz {v[2]:.4f} wb {v[3]:.4f}')
    sv = [fl(h) for h in wS[0][1:5]]   # the stand: Astra's 0.52777 / 0.11205 / 0.37508 / 0.4634 x 48 / 49
    lfBad += any(abs(x - y) > 1e-3 for x, y in zip(sv, (0.52777, 0.11205, 0.37508, 0.4634 * 48 / 49)))
    if lfBad: fails.append('foam lidFoam pins')
    out.append(f'foam lidFoam: {len(wS)} (tau, delta), sim vs native {lfDiff} differ in a bit (or lidFoamPf != its pf); ' + '; '.join(lfGot)
               + f'; stand want a 0.528 R 0.112 hz 0.375 wb 0.454 (Astra fizz-meniscus): {"ok" if not lfBad else "MOVED"}')
    if pfDiff or not pS: fails.append('foam pf (bits)')
    def model(t, d):
        n = 4 / 3; e = t + d; Q = math.sqrt(n * n - math.cos(e) ** 2); K = math.sin(e) / math.cos(d); rho = K * math.cos(e) / Q
        D = math.sin(t) * (math.tan(t) + math.tan(d)) + rho; aa = n * math.sin(e) / (math.cos(d) * Q); return D, aa, (1 + aa) / 2 - D
    pfBad = 0; got = []
    for ((t, d), want, tol), h in zip(PF_PINS, pS):
        v = fl(h); D, aa, pm = model(t, d); pfBad += abs(v - want) > tol or abs(v - pm) > 1e-5
        got.append(f'tau {math.degrees(t):.0f} delta {math.degrees(d):.0f}: {v:.4f} (model {pm:.4f}, D {D:.3f}, a {aa:.3f})')
    D, aa, _ = model(*PF_PINS[0][0]); pfBad += abs(D - 0.455) > 2e-3 or abs(aa - 0.528) > 2e-3
    if pfBad: fails.append('foam pf pins')
    out.append(f'foam pf: {len(pS)} (tau, delta), sim vs native {pfDiff} differ in a bit; ' + '; '.join(got) + f'; want 0.309 / 0.44 / 0.22: {"ok" if not pfBad else "MOVED"}')
    # floating foam: the pose constants at the board pose (the last Q line), the shape fit and pf(b), bit for bit and pinned
    bw = wS[-1]; names = ['pf', 'a', 'R', 'hz', 'wb', 'D', 'K', 'Ja', 'Js', 'Jw', 'Kw', 'Tw', 'icd']
    pv = {n: fl(h) for n, h in zip(names, bw)}
    poseBad = [n for n, w in FLOAT_POSE_PINS.items() if abs(pv[n] - w) > 5e-6]
    t, d = BOARD_POSE; tw = math.tan(math.asin(math.sin(d) / (4 / 3)))   # T_w and 1 / cos delta in double
    poseBad += [n for n, w in (('Tw', math.tan(t) + tw), ('icd', 1 / math.cos(d))) if abs(pv[n] - w) > 5e-6]
    if poseBad: fails.append('floating foam pose constants')
    out.append('floating foam, board pose (tau 13, delta 6 deg): ' + ' '.join(f'{n} {pv[n]:.6f}' for n in ('Ja', 'K', 'Jw', 'Kw', 'Js', 'a', 'D', 'Tw', 'icd'))
               + f'; Astra J_a 0.950727 K 0.327361 J_w 0.956680 K_w 0.301574 J_s 0.329251 a 0.464297 D 0.404829 within 5e-6: {"ok" if not poseBad else "MOVED " + str(poseBad)}')
    bS, bN, bF = (X_['Bs'] for X_ in (S, N, Fd))
    bDiff = sum(1 for x, y, z in zip(bS, bN, bF) if not (x == y == z)) + abs(len(bS) - len(bN)) + abs(len(bS) - len(FLOAT_BS)) + sum(1 for w in bN if len(w) != 12)
    if bDiff or not bS: fails.append('floating foam shape (bits)')
    shape = {round(b, 7): [fl(h) for h in w] for b, w in zip(FLOAT_BS, bS)}
    shBad = 0; shWorst = 0.0; shGot = []
    for b, want in FLOAT_SHAPE_PINS.items():
        v = shape[round(b, 7)]; got = (v[1], v[2], v[3], v[4], v[8], v[7])
        e = max(abs(x - y) for x, y in zip(got, want)); shWorst = max(shWorst, e); shBad += e > 1e-3
        shGot.append(f'b {b:g}: H {got[0]:.4f} rho0 {got[1]:.4f} d {got[2]:.4f} rho {got[3]:.4f} eta {got[4]:.4f} F {got[5]:.4f}')
    for b, (cw, vw) in FLOAT_CV_PINS.items():
        v = shape[round(b, 7)]; e = max(abs(v[10] - cw), abs(v[9] - vw)); shWorst = max(shWorst, e); shBad += e > 1e-3
    z = shape[0.0]; shBad += z[1:12] != [0, 0, 2, 0, 2, 1, 0, 0, 1, -1, 0]   # b 0: the round limits exactly
    # continuity: no jump between neighbouring b (the 0.01 seam, the cap at 10) larger than the grid's own steps allow
    seam = [shape[round(b, 7)] for b in (0.0099999, 0.01, 0.0100001)]
    jump = max(abs(a_ - b_) for a_, b_ in zip(seam[0][1:], seam[2][1:]))
    shBad += jump > 2e-4 or shape[round(10.5, 7)][1:] != shape[round(10.0, 7)][1:]
    if shBad: fails.append('floating foam shape pins')
    out.append(f'floating foam shape: {len(bS)} b, sim vs native {bDiff} differ in a bit; ' + '; '.join(shGot)
               + f'; worst vs Astra (H rho0 d rho eta F; C v) {shWorst:.2g}, the 0.01 seam {jump:.2g}, b > 10 = b 10: {"ok" if not shBad else "MOVED"}')
    pS2, pN2, pF2 = (X_['Bp'] for X_ in (S, N, Fd))
    bpDiff = sum(1 for x, y, z in zip(pS2, pN2, pF2) if not (x == y == z)) + abs(len(pS2) - len(pN2))
    if bpDiff or not pS2: fails.append('floating foam pf (bits)')
    bpGot = [(b, fl(w[0])) for (b, _), w in zip(FLOAT_PF_PINS, pS2)]
    bpBad = sum(abs(v - w) > 1e-3 for (b, v), (_, w) in zip(bpGot, FLOAT_PF_PINS)) + (pS2[0][0] != wS[-1][0])   # b 0: lidFoam's pf, bit for bit
    if bpBad: fails.append('floating foam pf pins')
    out.append(f'floating foam pf: {len(pS2)} (pose, b), sim vs native {bpDiff} differ in a bit; board pose ' + ', '.join(f'b {b:g} {v:.6f}' for b, v in bpGot)
               + f'; Astra 0.327320 / 0.332428 / 0.365234 / 0.416677 / 0.517212 / 0.618815 / 0.684114 within 1e-3, b 0 = lidFoamPf: {"ok" if not bpBad else "MOVED"}')
    return out

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--laws', type=int, default=300)
    ap.add_argument('--points', type=int, default=200)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--no-asan', action='store_true')
    a = ap.parse_args()
    fails = []
    with tempfile.TemporaryDirectory(prefix='watches-lidlaw-') as tmp:
        tmp = Path(tmp)
        (tmp / 'd.cpp').write_text(DRIVER)
        (tmp / 'job.txt').write_text(make_job(a.laws, a.points, a.seed))
        cxx = os.environ.get('CXX', 'c++')
        base = [cxx, '-std=c++17', '-ffp-contract=off', '-Wall', '-I', str(ROOT / 'firmware/src'), str(tmp / 'd.cpp')]
        subprocess.run([*base, '-O2', '-o', str(tmp / 'd')], check=True)
        if not a.no_asan: subprocess.run([*base, '-O1', '-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-o', str(tmp / 'da')], check=True)
        cache = tmp / 'sim'
        subprocess.run([str(SIM / 'node_modules/.bin/tsc'), '-p', str(SIM / 'tools/lid-law-ref.tsconfig.json'), '--outDir', str(cache)], check=True)
        (cache / 'package.json').write_text('{}')
        js = next(cache.rglob('lid-law-ref.js'))
        simOut = subprocess.run(['node', str(js), str(tmp / 'job.txt')], stdout=subprocess.PIPE, check=True).stdout.decode()
        (tmp / 'sim.txt').write_text(simOut)
        own = subprocess.run([str(tmp / 'd'), 'own', str(tmp / 'job.txt')], stdout=subprocess.PIPE, check=True).stdout.decode()
        fed = subprocess.run([str(tmp / 'd'), 'fed', str(tmp / 'job.txt'), str(tmp / 'sim.txt')], stdout=subprocess.PIPE, check=True).stdout.decode()
        nud = subprocess.run([str(tmp / 'd'), 'nudge', str(tmp / 'job.txt'), str(tmp / 'sim.txt')], stdout=subprocess.PIPE, check=True).stdout.decode()
        if not a.no_asan:
            r1 = subprocess.run([str(tmp / 'da'), 'own', str(tmp / 'job.txt')], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            r2 = subprocess.run([str(tmp / 'da'), 'fed', str(tmp / 'job.txt'), str(tmp / 'sim.txt')], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            if not (r1.returncode == 0 and r2.returncode == 0 and r1.stdout.decode() == own and r2.stdout.decode() == fed):
                fails.append('ASan / UBSan'); print(r1.stderr.decode()[-2000:], r2.stderr.decode()[-2000:])
    sL, sO, sY, sM = parse(simOut, 'sim'); nL, nO, nY, nM = parse(own, 'own'); fL, fO, fY, fM = parse(fed, 'fed')
    EXTRA['sim_L'], EXTRA['own_L'], EXTRA['fed_L'] = sL, nL, fL
    nl = a.laws + len(GL_PINS) + 4 + len(FRONT_LOW) + 3; npt = nl * a.points; nR = len(RADII)
    glrReport = check_glr(EXTRA, sL, nL, fL, nl, a.laws, a.laws + len(GL_PINS), fails)
    rowsReport = check_rows(EXTRA, nl, a.laws + len(GL_PINS), fails)
    if not (len(sM) == len(nM) == len(fM) == nl * nR): sys.exit(f'counts: lidRimW {len(sM)} / {len(nM)} / {len(fM)}')
    if not (len(sY) == len(nY) == len(fY) > 0): sys.exit(f'counts: lidKey {len(sY)} / {len(nY)} / {len(fY)}')
    keyDiff = [i for i, (x, y, z) in enumerate(zip(sY, nY, fY)) if not (x == y == z)]
    if keyDiff:
        fails.append('lidKey')
        kj = [l for l in make_job(a.laws, a.points, a.seed).split('\n') if l.startswith('K')]
        for i in keyDiff[:5]: print(f'lidKey: {kj[i]}: sim {sY[i]} native {nY[i]}')
    if not (nud.count('N ') == 10 * nl and len(sL) == len(nL) == len(fL) == nl and len(sO) == len(nO) == len(fO) == npt):
        sys.exit(f'counts: laws {len(sL)} / {len(nL)} / {len(fL)}, points {len(sO)} / {len(nO)} / {len(fO)}')
    # tables, own trig: the plain relative counts, and against the sensitivity bound where the trig inputs differ
    sens = [[[0.0] * NV for _ in range(5)] for _ in range(nl)]   # law, input, value (lam, keep, hm, gl): the largest one-ulp move
    jumps = []; nN = 0
    for line in nud.split('\n'):
        w = line.split()
        if w and w[0] == 'N':
            li = nN // 10; nN += 1   # 5 inputs x 2 signs a law
            base = sL[li][7:7 + NV]
            for j, (x, y) in enumerate(zip(base, w[3:])):
                d = abs(fl(x) - fl(y)); k = int(w[1])
                if d > 1e-3:   # a jump across a branch (the dish's discriminant, the cuts |tz| > 1e-3, the fold): counted, and in that entry's own bound
                    jumps.append((li, k, int(w[2]), *valName(j), fl(x), fl(y)))
                if d > sens[li][k][j]: sens[li][k][j] = d
    def ulps(x, y):   # float32 ulps between two finite floats of one sign (as here)
        return abs(struct.unpack('<i', struct.pack('<f', fl(x)))[0] - struct.unpack('<i', struct.pack('<f', fl(y)))[0])
    worstRel = 0.0; worstAt = None; over = 0; bitsEq = 0; nf = 0; trigEq = 0; overB = 0; worstB = 0.0; worstBAt = None
    dTab = []   # per law: |own - sim| of lam, keep, k8, inv1t, gl (for the points' bound)
    for i, (s_, n) in enumerate(zip(sL, nL)):
        st, sk, si, slam, skeep = fields(s_); nt, nk, ni, nlam, nkeep = fields(n)
        same = st == nt; trigEq += same
        du = [ulps(x, y) for x, y in zip(st, nt)]
        dTab.append(([abs(fl(x) - fl(y)) for x, y in zip(slam, nlam)], [abs(fl(x) - fl(y)) for x, y in zip(skeep, nkeep)],
                     abs(fl(sk) - fl(nk)), abs(fl(si) - fl(ni)), [abs(fl(x) - fl(y)) for x, y in zip(glOf(s_), glOf(n))]))
        for name, xs, ys, off in (('k8', [sk], [nk], None), ('inv1t', [si], [ni], None), ('lam', slam, nlam, 0), ('keep', skeep, nkeep, N1),
                                  ('hm', [hmOf(s_)], [hmOf(n)], 2 * N1), ('gl', glOf(s_), glOf(n), 2 * N1 + 1),
                                  ('zc', zcOf(s_), zcOf(n), 3 * N1 + 1), ('cth', [cthOf(s_)], [cthOf(n)], 4 * N1 + 1),
                                  ('dS', dSOf(s_), dSOf(n), 4 * N1 + 2)):
            for j, (x, y) in enumerate(zip(xs, ys)):
                nf += 1; bitsEq += x == y
                u, v = fl(x), fl(y)
                rel = 0.0 if u == v else abs(u - v) / max(abs(u), abs(v))
                if rel > worstRel: worstRel, worstAt = rel, (i, name, j, u, v)
                if rel > 2e-6: over += 1
                lim = 2e-6 * max(abs(u), abs(v))
                if off is not None and not same: lim += 2 * sum(du[k] * sens[i][k][off + j] for k in range(5))   # this law's, this entry's
                if abs(u - v) > lim:
                    overB += 1
                    if overB <= 5: print(f'own trig: law {i} {name}[{j}]: sim {u:.9g} native {v:.9g}, bound {lim:.3g} (inputs {du} ulps apart)')
                if lim > 0 and abs(u - v) / lim > worstB: worstB, worstBAt = abs(u - v) / lim, (i, name, j)
    if overB: fails.append('tables (own trig)')
    # tables, the sim's trig: bits
    fedDiff = [(i, k) for i, (s, f) in enumerate(zip(sL, fL)) for k, (x, y) in enumerate(zip(s[5:], f[5:])) if x != y]
    if fedDiff:
        fails.append('tables (sim trig, bits)')
        for i, k in fedDiff[:5]: print(f'fed: law {i} field {k}: sim {sL[i][5 + k]} native {fL[i][5 + k]}')
    # points, the sim's tables: bits; own tables: absolute
    ptDiff = [(i, k) for i, (s, f) in enumerate(zip(sO, fO)) for k in range(3) if s[k] != f[k]]
    if ptDiff:
        fails.append('lidOpacity / lidWet / lidGloss (sim tables, bits)')
        for i, k in ptDiff[:5]: print(f'fed: law {i // a.points} point {i % a.points} {("opacity", "wet", "gloss")[k]}: sim {sO[i][k]} native {fO[i][k]}')
    worstAbs = 0.0; absAt = None; overA = 0; ptEq = 0; overP = 0
    pts = [l.split()[1:] for l in make_job(a.laws, a.points, a.seed).split('\n') if l.startswith('P')]
    for i, (s_, n) in enumerate(zip(sO, nO)):
        ptEq += s_ == n
        li = i // a.points
        q, u = fl(pts[i][0]), fl(pts[i][1])
        v = min(1.0, max(0.0, u)) * 32; j = min(31, int(v))
        dlam, dkeep, dk8, dinv, dgl = dTab[li]
        _, sk, si, slam, _ = fields(sL[li])
        k8, inv1t, lamMax = fl(sk), fl(si), max(fl(slam[j]), fl(slam[j + 1]))
        dl, dkp = max(dlam[j], dlam[j + 1]), max(dkeep[j], dkeep[j + 1])
        dv = (k8 * q * dl + dk8 * q * lamMax) / 8   # the attenuation's argument / 8: its slope is at most 1 / 8
        bound = (dkp + dv + 2e-6, (dv * inv1t + dinv + 2e-6) if inv1t > 0 else q * dl + 2e-6, max(dgl[j], dgl[j + 1]) + 2e-6)
        for k in range(3):
            d = abs(fl(s_[k]) - fl(n[k]))
            if d > worstAbs: worstAbs, absAt = d, (li, i % a.points, ('opacity', 'wet', 'gloss')[k], fl(s_[k]), fl(n[k]))
            if d > 1e-5: overA += 1
            if d > max(1e-5 if sL[li][:5] == nL[li][:5] else 0, bound[k]):
                overP += 1
                if overP <= 5: print(f'own tables: law {li} point {i % a.points} {("opacity", "wet", "gloss")[k]}: sim {fl(s_[k]):.9g} native {fl(n[k]):.9g}, bound {bound[k]:.3g}')
    if overP: fails.append('lidOpacity / lidWet / lidGloss (own tables)')
    # the back contact band: fed bit for bit (the sim's hm), each side against the float32 model on its own hm, own trig
    # within the hm difference's bound
    rimFed = [i for i, (x, y) in enumerate(zip(sM, fM)) if x != y]
    rimModelOff = [(side, i) for side, (Ls, Ms) in (('sim', (sL, sM)), ('native', (nL, nM))) for i, m in enumerate(Ms)
                   if f32(rimModel(fl(hmOf(Ls[i // nR])), RADII[i % nR])) != fl(m)]
    rimOwn = 0; rimOwnEq = 0
    for i, (x, y) in enumerate(zip(sM, nM)):
        rimOwnEq += x == y
        dh = abs(fl(hmOf(sL[i // nR])) - fl(hmOf(nL[i // nR])))
        if abs(fl(x) - fl(y)) > dh * RADII[i % nR] * 0.35 + 2e-6 * max(abs(fl(x)), abs(fl(y))):
            rimOwn += 1
            if rimOwn <= 5: print(f'lidRimW own: law {i // nR} R {RADII[i % nR]}: sim {fl(x):.9g} native {fl(y):.9g}')
    for i in rimFed[:5]: print(f'lidRimW fed: law {i // nR} R {RADII[i % nR]}: sim {sM[i]} native {fM[i]}')
    for side, i in rimModelOff[:5]: print(f'lidRimW {side}: law {i // nR} R {RADII[i % nR]}: off the float32 model')
    if rimFed: fails.append('lidRimW (sim hm, bits)')
    if rimModelOff: fails.append('lidRimW (float32 model)')
    if rimOwn: fails.append('lidRimW (own trig)')
    # its pins: the board pose (last law), contactAngle 20 (the front-wall law, second to last), 89 (TH89)
    iTh89 = nl - 3 - len(FRONT_LOW)
    rimPin = []
    for Ls, Ms in ((sL, sM), (nL, nM)):
        rimPin.append((fl(hmOf(Ls[-1])), fl(Ms[(nl - 1) * nR + R_PIN]), fl(Ms[(nl - 2) * nR + R_PIN]), fl(Ms[iTh89 * nR + R_PIN])))
    rimPinOk = all(abs(hm - PIN_HM) <= 1e-4 and abs(r70 - PIN_RIM) <= 2e-3 and r20 == 3.0 and r89 == 0.5 for hm, r70, r20, r89 in rimPin)
    if not rimPinOk: fails.append('pinned back contact band')
    # the light's pins: gl at the back contact line (last entry) of the GL_PINS laws
    glPin = [[fl(glOf(Ls[a.laws + k])[-1]) for k in range(len(GL_PINS))] for Ls in (sL, nL, fL)]
    glPinOk = all(abs(v - want) <= tol for vs in glPin for v, (_, want, tol) in zip(vs, GL_PINS))
    if not glPinOk: fails.append('pinned light (gl)')
    badS = sane(sL, sO, 'sim'); badN = sane(nL, nO, 'native') + sane(fL, fO, 'native fed')
    if badS or badN: fails.append('ranges')
    # the board pose, last law
    pin = []
    for L in (sL, nL):
        _, _, _, lam, keep = fields(L[-1])
        pin.append(([fl(lam[i]) for i, _ in PIN_LAM], [1 - fl(keep[i]) for i, _ in PIN_F]))
    pinOk = all(abs(v - w) <= 2e-3 for lam, F in pin for v, w in zip(lam + F, [x for _, x in PIN_LAM] + [x for _, x in PIN_F]))
    if not pinOk: fails.append('pinned board pose')
    # the front-wall branch, second-to-last law
    front = []
    for L in (sL, nL, fL):
        lam = [fl(h) for h in fields(L[-2])[3]]
        front.append((lam[2], all(lam[j] >= lam[j + 1] for j in range(N1 - 1)), all(x > 0 for x in lam[:-1])))
    frontOk = all(l2 > 1 and mono and pos for l2, mono, pos in front)
    if not frontOk: fails.append('front-wall branch')
    print(f'tables, own trig: {nl} laws x {nf // nl} values, {bitsEq}/{nf} bit-identical, {over} over 2e-6 relative, worst {worstRel:.3g}'
          + (f' (law {worstAt[0]} {worstAt[1]}[{worstAt[2]}]: sim {worstAt[3]:.9g} native {worstAt[4]:.9g})' if worstAt else '')
          + f'; trig inputs bit-identical on {trigEq}/{nl} laws; {overB} over the per-value bound (2e-6 relative + where the trig differs 2 x sum_k ulps_k x that entry\'s one-ulp sensitivity to k; {len(jumps)} one-ulp moves over 1e-3 among them), worst {worstB:.2f} of it'
          + (f' (law {worstBAt[0]} {worstBAt[1]}[{worstBAt[2]}])' if worstBAt else ''))
    for j in jumps[:3]: print(f'one-ulp jump: law {j[0]} input {j[1]} {"+-"[j[2] < 0]}1 ulp: {j[3]}[{j[4]}] {j[5]:.6g} -> {j[6]:.6g}')
    print(f'lidKey: {len(sY)} (angle, key) pairs, {len(keyDiff)} differ in a bit')
    print(f'tables, the sim\'s trig: {nl} laws x {len(sL[0]) - 5} values (k8, inv1t, lam, keep, hm, gl, zc, cth, dS), {len(fedDiff)} differ in a bit')
    print(f'lidOpacity / lidWet / lidGloss, the sim\'s tables: {npt} points x 3, {len(ptDiff)} differ in a bit')
    print(f'lidOpacity / lidWet / lidGloss, own tables: {npt} points, {ptEq} bit-identical, {overA} outputs over 1e-5, worst {worstAbs:.3g}'
          + (f' (law {absAt[0]} point {absAt[1]} {absAt[2]}: sim {absAt[3]:.9g} native {absAt[4]:.9g})' if absAt else '')
          + f'; {overP} over the bound (1e-5 where the trig agrees, else the tables\' first-order bound)')
    print(f'lidRimW: {nl} laws x {nR} R (4..60 px), the sim\'s hm: {len(rimFed)} differ in a bit; off the float32 model on its own hm: {len(rimModelOff)}; '
          f'own trig: {rimOwnEq}/{len(sM)} bit-identical, {rimOwn} over the hm difference\'s bound')
    for side, (hm, r70, r20, r89) in zip(('sim', 'native'), rimPin):
        print(f'back contact band ({side}): hm {hm:.4f}, lidRimW at R 20: contactAngle 70 {r70:.4f}, 20 {r20:g}, 89 {r89:g}')
    for side, vs in zip(('sim', 'native', 'native fed'), glPin):
        print(f'light ({side}): gl at the back contact line, board pose: ' + ', '.join(f'contactAngle {w[2]} {v:.4f}' for v, (w, _, _) in zip(vs, GL_PINS)))
    print('light: want ' + ', '.join(f'{want:g}' + (f' within {tol:g}' if tol else '') for _, want, tol in GL_PINS) + f': {"ok" if glPinOk else "MOVED"}')
    print(f'back contact band: want hm {PIN_HM} within 1e-4, lidRimW {PIN_RIM} within 2e-3, 3, 0.5: {"ok" if rimPinOk else "MOVED"}')
    for side, (lam, F) in zip(('sim', 'native'), pin):
        print(f'board pose ({side}): lam ' + ' / '.join(f'{v:.3f}' for v in lam) + ', F ' + ' / '.join(f'{v:.3f}' for v in F))
    print(f'board pose: want lam ' + ' / '.join(str(x) for _, x in PIN_LAM) + ', F ' + ' / '.join(str(x) for _, x in PIN_F) + f' within 2e-3: {"ok" if pinOk else "MOVED"}')
    print('front wall (tau 0, delta 75 deg, contactAngle 20, t 0.08): ' + '; '.join(f'{side} lam(1/16) {l2:.3f}, non-increasing {mono}, no 0 before the last {pos}' for side, (l2, mono, pos) in zip(('sim', 'native', 'native fed'), front))
          + f': {"ok" if frontOk else "FAILED"}')
    print(f'ranges (finite, lam in [0, 4] and non-increasing, gl in [0, 1] and non-decreasing, keep / opacity / wet / gloss in [0, 1]): sim {badS}, native {badN} out' + ('' if a.no_asan else f'; ASan / UBSan {"clean" if "ASan / UBSan" not in fails else "FAILED"}'))
    for l in rowsReport + glrReport: print(l)
    print('lid law parity: ' + ('ok' if not fails else 'FAILED: ' + ', '.join(fails)))
    sys.exit(1 if fails else 0)

if __name__ == '__main__': main()
