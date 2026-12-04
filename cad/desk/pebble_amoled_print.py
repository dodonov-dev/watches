#!/usr/bin/env python3
"""Small pebble (AMOLED) to print: the N1 relief shell (concept/pebble-amoled/relief_small.py on out-amoled/shell-smooth.stl)
+ keeper C's rails - the USB-C slot, in two logo versions (user, 2026-12-02):
  translucent   black body + the letters through the wall in translucent PLA (AMS co-print, as plates _23/_24): body and
                logo as two STLs, an exact complement (manifold3d)
  stencil       light body: a pocket from inside behind a skin (the big pebble's: floor = letters' box + STENCIL_MARGIN, R
                STENCIL_R corners, the two vertical sides flared LOGO_FLARE_DEG towards the cavity, top and bottom square) and
                a separate stencil (smooth.make_stencils). The face curls back towards the rim under the logo, so the floor
                is a plane tilted to follow it (skin >= SKIN_MIN everywhere, as even as a plane allows); the stencil is
                STENCIL_T thick and stands up to ~0.5 proud of the floor inside: it goes in AFTER the board, from below
Plus the lid (out-amoled/). Lean checks: one closed piece each, the logo's skin, the stencil's room. The guard rails and
corner steps (out-amoled/guards.stl) go in with the rails; in the light version the pocket's 45 deg flare trims the steps'
inner ends.
    ~/.venvs/cad/bin/python cad/desk/pebble_amoled_print.py [RELIEF.stl]      -> to-print/pebble-amoled-*.stl, out-amoled/print-report.txt
"""
import math, pathlib, sys
import numpy as np
import manifold3d as m3
import trimesh

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import smooth as sm
import housing as hw

OUT, TP = HERE / "out-amoled", HERE / "to-print"
SRC = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / "concept" / "pebble-amoled" / "out-relief" / "small-relief-final.stl"
A = math.radians(15.0); C, S = math.cos(A), math.sin(A)
B2W = [[1, 0, 0, 0], [0, C, S, 0], [0, -S, C, 0]]
W2B = [[1, 0, 0, 0], [0, C, -S, 0], [0, S, C, 0]]
FRONT = 3.392 * 0.75
CASE_S0 = 91.55 * 0.75 + 0.4 + 2.35 - 57.7
LOGO_W = 12.5
LOGO_H = hw.LETTERS_ASPECT * LOGO_W
LOGO_TOP = CASE_S0 - 0.2 - sm.STENCIL_MARGIN                 # letters' top: the pocket's top 0.2 under the case
LOGO_SC = LOGO_TOP - LOGO_H / 2
SKIN_MIN = 1.0                                               # stencil version: the skin over the pocket, at least (big: 1.3;
                                                             # the small front is 2.54)
STENCIL_T = 1.2                                              # PEBBLE["STENCIL_MIN_T"]
STEP_H, STEP_CLR, STEP_RAMP = 1.0, 0.05, 2.0                 # pebble_amoled.STEP (the corner steps' height, top under the case, ramp)
LIP_MIN = 0.8                                                # light version: the steps' inner ends cut back to where the pocket's
                                                             # flare leaves at least this under them (Astra 2026-12-04: 0.05 at |x| 8)
LINES = []


def log(s):
    print(s); LINES.append(s)


def check(ok, msg):
    if not ok:
        raise SystemExit("CHECK FAILED: " + msg)


def load(p):
    t = trimesh.load(str(p))
    M = m3.Manifold(m3.Mesh(vert_properties=np.asarray(t.vertices, np.float32), tri_verts=np.asarray(t.faces, np.uint32)))
    check(M.status() == m3.Error.NoError and not M.is_empty(), f"{p.name}: {M.status()}")
    return M


def ok(M, what, pieces=None):
    check(M.status() == m3.Error.NoError and not M.is_empty(), f"{what}: {M.status()}")
    if pieces is not None:
        n = len(M.decompose())
        check(n == pieces, f"{what}: {n} pieces, expected {pieces}")
    return M


def save(M, name):
    M = M.simplify(1e-4)                                       # sub-0.1 um slivers weld into non-manifold edges in the STL
    sm.write_manifold_stl(M, TP / name)
    check(trimesh.load(str(TP / name)).is_watertight, f"{name}: not watertight")
    log(f"wrote to-print/{name}  {M.volume() / 1000:.2f} cm3")


def rrect(w, h, r, n=12):
    """rounded rectangle, centred, ccw"""
    P = []
    for cx, cy, a0 in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270)):
        for a in np.radians(np.linspace(a0, a0 + 90, n)):
            P.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return np.array(P)


check(SRC.exists(), f"no relief shell {SRC} (run concept/pebble-amoled/relief_small.py first)")
relief = ok(load(SRC), "relief shell", 1)
rails = ok(load(OUT / "keeper-rails.stl"), "rails", 2)
guards = ok(load(OUT / "guards.stl"), "guards", 2)
usb = ok(load(OUT / "usb-cutter.stl"), "usb cutter", 1)
shell = ok((relief + rails + guards) - usb, "shell", 1)
log(f"shell: {SRC.name} + keeper C rails + guard rails / corner steps - USB-C slot: {shell.volume() / 1000:.2f} cm3")
env = load(OUT / "shell-smooth.stl")                          # its outer skin = the relief's over the logo (masked)

# ---- translucent: the letters through the wall ----
prism = None
for p in map(np.asarray, hw.letters_mm(LOGO_W)):
    P = p.copy(); P[:, 1] += LOGO_SC
    if np.sum(P[:, 0] * np.roll(P[:, 1], -1) - np.roll(P[:, 0], -1) * P[:, 1]) < 0:
        P = P[::-1]
    e = m3.Manifold.extrude(m3.CrossSection([P.tolist()]), FRONT + 4.0)              # (x, s, t + 3)
    e = e.transform([[1, 0, 0, 0], [0, 0, 1, -3.0], [0, 1, 0, 0]]).transform(B2W)
    prism = e if prism is None else prism + e
logo = ok(shell ^ prism, "translucent logo")
body = ok(shell - prism, "black body", 1)
check(abs(body.volume() + logo.volume() - shell.volume()) < 1e-3 * shell.volume(), "body + logo != shell")
log(f"translucent: letters {LOGO_W} x {LOGO_H:.2f}, centre s {LOGO_SC:.2f} (top {LOGO_TOP:.2f}, case bottom {CASE_S0:.2f}); "
    f"logo {logo.volume():.1f} mm3 in {len(logo.decompose())} pieces")
save(body, "pebble-amoled-N1-black-body.stl")
save(logo, "pebble-amoled-N1-translucent-logo.stl")

# ---- stencil: pocket from inside, floor a plane tilted to follow the face ----
pw, ph = LOGO_W + 2 * sm.STENCIL_MARGIN, LOGO_H + 2 * sm.STENCIL_MARGIN
s0, s1 = LOGO_SC - ph / 2, LOGO_SC + ph / 2
EB = env.transform(W2B)


def face_t(xs, s):
    out = []
    for x in xs:
        best = np.inf
        for p in EB.slice(s).to_polygons():
            p = np.asarray(p); q = np.roll(p, -1, axis=0)
            k = ((p[:, 0] - x) * (q[:, 0] - x) <= 0) & (p[:, 0] != q[:, 0])
            t = p[k, 1] + (x - p[k, 0]) * (q[k, 1] - p[k, 1]) / (q[k, 0] - p[k, 0])
            t = t[t < 3.0]
            if len(t):
                best = min(best, t.min())
        out.append(best)
    return np.array(out)


SS = np.linspace(s0, s1, 23)
XS = np.linspace(-pw / 2, pw / 2, 15)
need = np.array([face_t(XS, s).max() for s in SS]) + SKIN_MIN   # the floor's t, at least, per s
# the floor plane t = a + b (s - LOGO_SC): the frontmost plane behind every need, the slope with the evenest skin; then the
# skin measured in 3D (the face curls under towards the rim: closer than in its own section) and the need raised where short
import pyvista as pv
V, F = sm.manifold_arrays(env)
outer = pv.PolyData(V, np.c_[np.full(len(F), 3), F].ravel())
cb_ = np.asarray(outer.cell_centers().points) @ np.array(W2B)[:, :3].T
outer = outer.extract_cells(np.where((cb_[:, 1] < FRONT - 0.5) & (np.abs(cb_[:, 0]) < 20) & (cb_[:, 2] < 30))[0]).extract_surface()
# (the outer front skin only: the shell's own inner face is not the skin)
U, Vv = np.meshgrid(np.linspace(-pw / 2 + 0.3, pw / 2 - 0.3, 40), SS - LOGO_SC)


def fit(need):
    best = None
    for b in np.linspace(-0.15, 0.0, 151):
        a = float((need - b * (SS - LOGO_SC)).max())
        sk = a + b * (SS - LOGO_SC) - need
        if best is None or sk.max() - sk.min() < best[0]:
            best = (sk.max() - sk.min(), a, b)
    return best[1], best[2]


def skin3d(fa, fb):
    th = math.atan(fb); vb = np.array([math.sin(th), math.cos(th)])
    fp = np.c_[U.ravel(), fa + Vv.ravel() * vb[0], LOGO_SC + Vv.ravel() * vb[1]] @ np.array(B2W)[:, :3].T
    d = np.abs(np.asarray(pv.PolyData(fp).compute_implicit_distance(outer)["implicit_distance"]))
    return d.reshape(U.shape)


for it in range(25):
    fa, fb = fit(need)
    sk = skin3d(fa, fb)
    short = SKIN_MIN - sk.min(axis=1)
    if short.max() <= 0.005:
        break
    need = need + 1.5 * np.clip(short, 0, None) + 0.005
check(short.max() <= 0.005, f"stencil floor: the skin still {sk.min():.2f} after {it + 1} fits")
th = math.atan(fb)                                            # the floor's tilt (t per s)
vb = np.array([math.sin(th), math.cos(th)]); nb = np.array([math.cos(th), -math.sin(th)])   # (t, s): along / normal (into the cavity)
k45 = math.tan(math.radians(sm.LOGO_FLARE_DEG))
dmax = FRONT + 1.0 - (fa - 0.5)                               # the pocket reaches through the floor into the cavity
pts = []
for w_, grow in ((0.0, 0.0), (dmax, dmax * k45)):
    R = rrect(pw + 2 * grow, ph, sm.STENCIL_R)
    for u, v in R:
        t_ = fa + v * vb[0] + w_ * nb[0]
        s_ = LOGO_SC + v * vb[1] + w_ * nb[1]
        pts.append([u, t_, s_])
pocket = m3.Manifold.hull_points(pts).transform(B2W)
# the pocket's 45 deg flare undercuts the corner steps' inner ends: cut them back to |x| x_cut, where the flare at the steps'
# top (t FRONT + STEP_H) plus LIP_MIN of material clears; the floor (t < FRONT) is not touched
s_st = CASE_S0 - STEP_CLR
s_sa = s_st - (STEP_H + 0.5) * STEP_RAMP / STEP_H
slab = m3.Manifold.cube([40.0, STEP_H + LIP_MIN, s_st - s_sa + 1.0]).translate([-20.0, FRONT - LIP_MIN + STEP_H - STEP_H, s_sa - 0.5]).transform(B2W)
fb = (pocket ^ slab).bounding_box()
x_cut = max(abs(fb[0]), abs(fb[3])) + LIP_MIN
trim = m3.Manifold.cube([2 * x_cut, STEP_H + 0.5, s_st - s_sa + 1.0]).translate([-x_cut, FRONT + 0.02, s_sa - 0.5]).transform(B2W)
light = ok(shell - pocket - trim, "light shell", 1)
log(f"light version: the corner steps cut back to |x| {x_cut:.2f} (the pocket's flare in t {FRONT - LIP_MIN:.2f}..{FRONT + STEP_H:.2f} "
    f"reaches |x| {x_cut - LIP_MIN:.2f}, + {LIP_MIN}); {(shell ^ trim).volume():.1f} mm3 off the steps")
proud = fa + np.array([-ph / 2, ph / 2]) * vb[0] + STENCIL_T - FRONT          # the stencil's back face vs the floor plane, at its ends
log(f"stencil pocket: {pw} x {ph:.2f} (R {sm.STENCIL_R}), s {s0:.2f}..{s1:.2f}; floor plane t {fa:.3f} at s {LOGO_SC:.2f}, tilt "
    f"{math.degrees(th):+.2f} deg; skin (3D) {sk.min():.2f}..{sk.max():.2f} (min {SKIN_MIN}; big 1.3); stencil {STENCIL_T} thick, "
    f"its back {proud[0]:+.2f} / {proud[1]:+.2f} off the floor (bottom / top; + = proud: it goes in after the board)")
check(sk.min() >= SKIN_MIN - 0.03, f"stencil skin {sk.min():.2f} < {SKIN_MIN}")
save(light, "pebble-amoled-N1-light-shell.stl")
# the stencil (smooth.py's), as printed: bed face = the face that meets the skin
from build123d import export_stl
st, info = sm.make_stencils(LOGO_W, [None], t=STENCIL_T)
export_stl(st, str(TP / "pebble-amoled-stencil.stl"))
log(f"wrote to-print/pebble-amoled-stencil.stl  {info['size'][0]:.2f} x {info['size'][1]:.2f} x {STENCIL_T} (letters mirrored, "
    f"bed face to the skin; strips {info['s0']:.2f})")
# the stencil seated (its block in the pocket) vs the light shell (guards / steps), the USB plug's room and the seated board
seat = m3.Manifold.hull_points([[u, fa + v * vb[0] + w_ * nb[0], LOGO_SC + v * vb[1] + w_ * nb[1]]
                                for w_, grow in ((0.0, 0.0), (STENCIL_T, STENCIL_T * k45))
                                for u, v in rrect(pw - 0.2 + 2 * grow, ph - 0.4, sm.STENCIL_R - 0.1)]).transform(B2W)
board = m3.Manifold.cube([24.5, 5.75 + 0.0, 57.7]).translate([-12.25, FRONT + 0.1, CASE_S0]).transform(B2W)
plug = m3.Manifold.cube([12.0, 6.5, 10.0]).translate([-6.0, FRONT + 0.1 + 5.75 - 1.6 - 1.0 - 0.0, CASE_S0 - 10.0]).transform(B2W)
for nm, M in (("light shell (corner steps, guards)", light), ("seated board", board), ("USB plug room (12 x 6.5, from 1 in front of the PCB)", plug)):
    v = (seat ^ M).volume()
    log(f"seated stencil vs {nm}: {v:.4f} mm3")
    check(v < 1e-3, f"the stencil meets the {nm}")

# ---- lid ----
save(load(OUT / "lid.stl"), "pebble-amoled-lid.stl")
(OUT / "print-report.txt").write_text("\n".join(LINES) + "\n")
