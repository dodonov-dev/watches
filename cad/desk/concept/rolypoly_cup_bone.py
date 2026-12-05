#!/usr/bin/env python3
"""Concept: bone-like relief on the roly-poly's rocking cup (keeper 3's out-rolypoly/keeper/cup-rock.stl), for a dark
body over an ivory cup. Variants only: nothing in rolypoly.py / roly_keeper.py changes.

The relief is carved INTO the wall (never proud: the rocking arc and the seam section stay), on the belt under the
seam, and is zero
  - where the cup rolls: wherever the outer normal is within ROLL[0] deg of straight down (the table touches there
    at tilts up to that angle), fading in to ROLL[1];
  - at the rim (RIM: zero within 0.4 of the seam, full from 1.6), so body and cup sections still meet;
  - round the USB socket's notch, and on the back (BACK: it hangs on the plate, lies on brim and supports and is sanded);
  - where the wall already overhangs on the plate (cup on its back, tipped CUP_TILT);
  - where a magnet / pin hole or the notch leaves less than KEEP behind the carved surface.
Features are paths marched on the surface (grain along the belt), each with a half-width and depth along it; the
field is their maximum. The carved cup = cup - a band solid between the surface moved 0.4 out and the carved surface.
Checked on the cut mesh itself (its facets that come from the band), and asserted: overhang on the plate <= LIM (the carve
is scaled down where a facet would hang more), wall behind the carve >= KEEP, no carve on a keeper facet nearer than
ROLL[0] to straight down, none within RIM[0] of the seam; closed, one piece.

  ~/.venvs/cad/bin/python cad/desk/concept/rolypoly_cup_bone.py [variants, e.g. A,C]
Writes images/rolypoly-bone-cup/{bone-cup-clay,bone-cup-sections,bone-cup-zone}.png and the variants' STLs to
cad/desk/concept/out-bone-cup/ (not tracked).
"""
import sys, math, time, pathlib
HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import numpy as np
import pyvista as pv
import manifold3d as m3
from scipy.spatial import cKDTree
from scipy.spatial.distance import cdist
from scipy.ndimage import maximum_filter, gaussian_filter
import rolypoly as rp

D = HERE.parent / "out-rolypoly" / "keeper"
OUT = HERE.parent.parent.parent / "images" / "rolypoly-bone-cup"
STL = HERE / "out-bone-cup"
OUT.mkdir(parents=True, exist_ok=True); STL.mkdir(parents=True, exist_ok=True)
T0 = time.time()

ROLL = (36.0, 48.0)            # deg from straight down: no relief below, full relief above
FACET = 3.5                    # ... the weight starts this much later: the STL's facets turn up to 0.1 rad / 2 off the surface's normal
RIM = (0.4, 1.6)               # mm below the seam: zero, full
NOTCH = dict(x=(0.1, 11.1), z=(rp.SEAM - 5.5, rp.SEAM), near=(1.0, 3.0))   # USB socket notch (back), fade round it
CUP_TILT = -35.0               # mkplate8.py: on its back, tipped toward the rim
BACK = (15.0, 50.0)            # deg of the outward normal's turn from the x axis toward the back: full relief, none
OH = (28.0, 38.0)              # overhang on the plate (deg from vertical): full relief below, none above
KEEP = 1.0                     # wall left behind the carved surface at holes / notch (MEAT_MIN 0.8 + 0.2)
SLACK = 0.03                   # ... planned with this much to spare (the carved skin is flat between grid points)
LIM = 45.0                     # overhang of a carved facet on the plate, at most
DMAX = 0.38                    # deepest carve (wall 2.4 -> 2.0)
EPS = 0.03                     # the band's inner skin stands this far outside the cup where nothing is carved
NJ, DZ = 1400, 0.09            # grid: columns round the section (evenly spaced along it), row spacing in z


def log(*a): print(f"[{time.time() - T0:6.1f}s]", *a, flush=True)
def ss(t): t = np.clip(t, 0.0, 1.0); return t * t * (3 - 2 * t)
def unit(v): return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def Rx(d):
    t = math.radians(d); return np.array([[1, 0, 0], [0, math.cos(t), -math.sin(t)], [0, math.sin(t), math.cos(t)]])


PLATE = Rx(CUP_TILT) @ np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]])          # mkplate8.py's Rx(CUP_TILT) @ ON_BACK


def overhang(N):
    """deg from vertical on the plate (0 for walls and up-facing faces)"""
    return np.degrees(np.arcsin(np.clip(-(N @ PLATE.T)[..., 2], 0.0, 1.0)))


def normals(G):
    Tj = (np.roll(G, -1, 1) - np.roll(G, 1, 1)) / 2
    Ti = np.gradient(G, axis=0)
    N = unit(np.cross(Tj, Ti))
    k = len(G) // 2
    if np.mean(np.sum(N[k, :, :2] * (G[k, :, :2] - G[k, :, :2].mean(0)), -1)) < 0: N = -N
    return N, Tj, Ti


# ---- the cup, the surface grid on it, the zone ----------------------------------------------------------------------
def load_cup():
    m = pv.read(str(D / "cup-rock.stl")).clean(tolerance=1e-7).triangulate()
    P, F = np.asarray(m.points, np.float32), m.faces.reshape(-1, 4)[:, 1:].astype(np.uint32)
    M = m3.Manifold(m3.Mesh(P, F))
    assert M.status() == m3.Error.NoError and M.volume() > 0, M.status()
    return M, m


def base(cup_pv):
    zr = np.r_[np.arange(1.0, rp.SEAM - 1e-6, DZ), rp.SEAM, rp.SEAM + np.array([0.15, 0.3, 0.45, 0.6])]
    thd = rp.theta_of(np.linspace(0, 2 * np.pi, 20001))                       # columns evenly spaced along the section at z 16
    xd, yd, _ = rp.SH8.xyz(thd, np.full(len(thd), 16.0))
    sd = np.r_[0.0, np.cumsum(np.hypot(np.diff(xd), np.diff(yd)))]
    th = np.interp(np.linspace(0, sd[-1], NJ, endpoint=False), sd, thd)
    Z = np.repeat(zr[:, None], NJ, 1)
    X, Y, _ = rp.SH8.xyz(np.repeat(th[None], len(zr), 0), Z)
    G = np.stack([X, Y, Z], -1)
    N, _, _ = normals(G)
    # onto the cup's own skin (the loft is up to LOFT_TOL off the function): along the normal, rows up to the seam
    k = zr <= rp.SEAM + 1e-9
    _, cp = cup_pv.find_closest_cell(G[k].reshape(-1, 3), return_closest_point=True)
    dev = np.sum((cp.reshape(-1, NJ, 3) - G[k]) * N[k], -1)
    far = np.linalg.norm(cp.reshape(-1, NJ, 3) - G[k], axis=-1) > 0.12        # notch, rim: not the skin
    sp = np.linalg.norm(np.roll(G[k], -1, 1) - G[k], axis=-1)[zr[k] > 6.0]
    log(f"columns {sp.min():.2f}..{sp.max():.2f} apart above z 6")
    log(f"grid {G.shape[:2]}, loft off the function: median {np.median(np.abs(dev[~far])):.3f}, max {np.abs(dev[~far]).max():.3f}; {far.mean() * 100:.1f}% of points not on the skin")
    dev[far] = 0.0
    dev = np.vstack([dev, np.repeat(dev[-1:], (~k).sum(), 0)])
    G = G + dev[..., None] * N
    _, Tj, Ti = normals(G)                                                      # N stays the function's: smooth
    return dict(G=G, N=N, Tj=Tj, Ti=Ti, zr=zr, mid=int(np.argmin(np.abs(zr - 12.0))), far=np.vstack([far, np.zeros(((~k).sum(), NJ), bool)]))


def grid_mesh(P):
    NI = len(P)
    i, j = np.meshgrid(np.arange(NI - 1), np.arange(NJ), indexing="ij"); i, j = i.ravel(), j.ravel(); j1 = (j + 1) % NJ
    return pv.PolyData(P.reshape(-1, 3), np.c_[np.full(len(i), 4), i * NJ + j, i * NJ + j1, (i + 1) * NJ + j1, (i + 1) * NJ + j].ravel())


def zone(B, cup_pv):
    """the relief's weight (0..1) and the depth allowed at every grid point"""
    G, N = B["G"], B["N"]
    ang = np.degrees(np.arccos(np.clip(-N[..., 2], -1, 1)))
    w_roll = ss((ang - ROLL[0] - FACET) / (ROLL[1] - ROLL[0] - FACET))
    w_rim = ss((rp.SEAM - G[..., 2] - RIM[0]) / (RIM[1] - RIM[0]))
    dx = np.maximum(np.maximum(NOTCH["x"][0] - G[..., 0], G[..., 0] - NOTCH["x"][1]), 0)
    dz = np.maximum(NOTCH["z"][0] - G[..., 2], 0)
    dn = np.where(G[..., 1] > 0, np.hypot(dx, dz), np.inf)
    w_notch = ss((dn - NOTCH["near"][0]) / (NOTCH["near"][1] - NOTCH["near"][0]))
    oh = overhang(N)
    w_oh = ss((OH[1] - oh) / (OH[1] - OH[0]))
    az = np.degrees(np.arctan2(N[..., 1], np.abs(N[..., 0])))                   # 90 = straight back
    w_back = ss((BACK[1] - az) / (BACK[1] - BACK[0]))
    # wall behind the skin: distance to the cup's faces that are not its outer skin (holes, notch, inner surface)
    V = np.asarray(cup_pv.points, float); F = cup_pv.faces.reshape(-1, 4)[:, 1:]
    _, cp = grid_mesh(G).triangulate().find_closest_cell(V, return_closest_point=True)
    skin = (np.linalg.norm(cp - V, axis=1) < 0.06) | (V[:, 2] < 1.2)             # (the grid starts at z 1; no inner face that low)
    seam = V[:, 2] > rp.SEAM - 0.01                                             # the seam face itself is not a wall to keep
    keep = ~(skin[F].all(1) | seam[F].all(1))
    inner = pv.PolyData(V, np.c_[np.full(keep.sum(), 3), F[keep]].ravel())
    _, cq = inner.find_closest_cell(G.reshape(-1, 3), return_closest_point=True)
    t = np.linalg.norm(cq - G.reshape(-1, 3), axis=1).reshape(G.shape[:2])
    allow = np.clip(np.minimum(t - KEEP - SLACK, DMAX), 0, None)
    W = w_roll * w_rim * w_notch * w_oh * w_back
    W[B["far"]] = 0.0
    m = B["mid"]
    for nm, j in (("front", int(np.argmin(G[B["mid"], :, 1]))), ("back", int(np.argmax(G[B["mid"], :, 1]))), ("end +x", int(np.argmax(G[B["mid"], :, 0]))),
                  ("front corner", int(np.argmin(np.abs(G[B["mid"], :, 0] - 24) + 1e3 * (G[B["mid"], :, 1] > 0))))):
        z = G[:, j, 2]; on = W[:, j] > 0.5
        log(f"zone at the {nm}: relief z {z[on].min() if on.any() else 0:.1f}..{z[on].max() if on.any() else 0:.1f}; normal {ROLL[0]:g} deg from down at z {np.interp(ROLL[0], ang[:, j], z):.1f}; plate overhang up to {oh[:, j].max():.0f}; wall {t[:, j].min():.2f}..{np.median(t[:, j]):.2f}")
    return dict(W=W, allow=allow, ang=ang, oh=oh, t=t, w_roll=w_roll, w_oh=w_oh, inner=inner)


# ---- features: paths on the surface -----------------------------------------------------------------------------------
class Surf:
    def __init__(self, B, Z):
        self.B, self.Z = B, Z
        self.NI = B["G"].shape[0]
        self.P = B["G"].reshape(-1, 3)
        self.on = np.where(Z["W"].ravel() > 0)[0]
        self.tree = cKDTree(self.P[self.on])

    def at(self, A, fi, fj):
        i0 = min(max(int(math.floor(fi)), 0), self.NI - 2); a = fi - i0
        j0 = int(math.floor(fj)); b = fj - j0; j0 %= NJ; j1 = (j0 + 1) % NJ
        return A[i0, j0] * (1 - a) * (1 - b) + A[i0 + 1, j0] * a * (1 - b) + A[i0, j1] * (1 - a) * b + A[i0 + 1, j1] * a * b

    def march(self, fi, fj, L, alpha, ds=0.15):
        """points every ds along a path of length L from (fi, fj); alpha(t): its angle to the horizontal (deg, + up)"""
        B = self.B; out = []
        for k in range(int(L / ds) + 1):
            if not (1 <= fi <= self.NI - 2) or self.at(self.Z["W"], fi, fj) < 0.03: break
            out.append(self.at(B["G"], fi, fj))
            Tj, Ti, n = self.at(B["Tj"], fi, fj), self.at(B["Ti"], fi, fj), self.at(B["N"], fi, fj)
            eh = Tj / np.linalg.norm(Tj); ev = np.cross(n, eh); ev = ev if ev[2] > 0 else -ev
            a = math.radians(alpha(k * ds, out[-1])); d = (math.cos(a) * eh + math.sin(a) * ev) * ds
            c = np.linalg.lstsq(np.c_[Tj, Ti], d, rcond=None)[0]
            fj += c[0]; fi += c[1]
        return np.array(out).reshape(-1, 3)

    def path(self, fi, fj, L, alpha):
        """through (fi, fj), L / 2 each way"""
        a = self.march(fi, fj, L / 2, lambda t, p: alpha(-t, p) + 180.0)[::-1]
        b = self.march(fi, fj, L / 2, alpha)
        return np.vstack([a[:-1], b]) if len(a) and len(b) else np.zeros((0, 3))


def waves(P, g, n, lam):
    k = unit(g.normal(size=(n, 3))) * (2 * math.pi / g.uniform(*lam, n))[:, None]
    return np.sin(P @ k.T + g.uniform(0, 2 * math.pi, n)).sum(1) * math.sqrt(2.0 / n)


def scatter(S, g, n, make, sp, frac, wmin=0.7, tries=40, where=None, cluster=None):
    """n features: make(fi, fj) -> dict(pts, w, d, p) or None; one is dropped if more than frac of its points lie within sp of
    the ones before it"""
    W = S.Z["W"]; ok = np.argwhere(W > wmin)
    if where is not None: ok = ok[where(S.B["G"][ok[:, 0], ok[:, 1]])]
    if cluster is not None: ok = ok[cluster[ok[:, 0], ok[:, 1]] + g.normal(0, 0.4, len(ok)) > 0.3]
    feats, pts = [], np.zeros((0, 3))
    for _ in range(n * tries):
        if len(feats) >= n: break
        i, j = ok[g.integers(len(ok))]
        f = make(float(i), float(j))
        if f is None or len(f["pts"]) < 2: continue
        if len(pts) and np.mean(cKDTree(pts).query(f["pts"])[0] < sp) > frac: continue
        feats.append(f); pts = np.vstack([pts, f["pts"]])
    return feats


def carve(S, feats):
    depth = np.zeros(len(S.P))
    for f in feats:
        near = S.tree.query_ball_point(f["pts"][::3], float(f["w"].max()) + 0.25)
        idx = S.on[np.unique(np.concatenate([np.asarray(q, int) for q in near]))] if len(near) else []
        if not len(idx): continue
        q = cdist(S.P[idx], f["pts"]) / f["w"][None]
        depth[idx] = np.maximum(depth[idx], (f["d"][None] * np.clip(1 - q * q, 0, None) ** f["p"]).max(1))
    return depth.reshape(S.B["G"].shape[:2])


def wander(g, a0, amp, lam, flow=None):
    """a path's angle along it: a0 + a wobble (+ the grain's flow where it is: paths that follow it never cross)"""
    ph = g.uniform(0, 2 * math.pi, 2)
    return lambda t, p: (a0 + amp * (0.7 * math.sin(2 * math.pi * t / lam + ph[0]) + 0.3 * math.sin(2 * math.pi * t / (0.37 * lam) + ph[1]))
                         + (flow(p) if flow else 0.0))


def flow_field(g, amp=7.0, lam=(30.0, 70.0), n=4):
    """the grain's direction (deg off the horizontal) as a slow function of place"""
    k = unit(g.normal(size=(n, 3))) * (2 * math.pi / g.uniform(*lam, n))[:, None]; ph = g.uniform(0, 2 * math.pi, n)
    return lambda p: amp * float(np.sin(k @ p + ph).sum()) * math.sqrt(2.0 / n) / 1.5


def groove(S, g, flow, L=(5, 40), w=(0.24, 0.40), d=(0.12, 0.26), tilt=1.5, amp=(0.5, 2.5), lam=(8, 20)):
    """a spindle-shaped groove along the grain"""
    def make(fi, fj):
        Lf = float(np.clip(g.lognormal(math.log(0.3 * (L[0] + L[1])), 0.6), *L))
        p = S.path(fi, fj, Lf, wander(g, g.normal(0, tilt), g.uniform(*amp), g.uniform(*lam), flow))
        if len(p) < 8: return None
        s = np.sin(np.pi * np.linspace(0.02, 0.98, len(p)))
        k = 0.55 + 0.45 * min(1.0, len(p) * 0.15 / 14.0)                        # short ones are shallower
        return dict(pts=p, w=g.uniform(*w) * (0.35 + 0.65 * s ** 0.6), d=g.uniform(*d) * k * s ** 0.8, p=1.0)
    return make


def pit(S, g, flow, L=(0.5, 2.0), w=(0.30, 0.50), d=(0.22, 0.34), tilt=12.0):
    """an oval pore, drawn out along the grain"""
    def make(fi, fj):
        p = S.path(fi, fj, g.uniform(*L), wander(g, g.normal(0, tilt), 0.0, 10.0, flow))
        if len(p) < 2: return None
        s = np.sqrt(np.clip(1 - np.linspace(-0.9, 0.9, len(p)) ** 2, 0, None))
        return dict(pts=p, w=g.uniform(*w) * s, d=g.uniform(*d) * s, p=1.0)
    return make


def scoop(S, g, a=(3.0, 8.5), b=(1.1, 2.6), d=(0.14, 0.32), tilt=14.0):
    """a shallow drawn-out dish, deepest toward one end: a scraper's or knife's facet"""
    def make(fi, fj):
        bb = g.uniform(*b); aa = float(np.clip(bb * g.uniform(2.2, 3.8), *a))
        p = S.path(fi, fj, 2 * aa, wander(g, g.normal(0, tilt), g.uniform(0, 4), g.uniform(10, 25)))
        if len(p) < 12: return None
        s = np.linspace(-0.97, 0.97, len(p)); e = np.clip(1 - s * s, 0, None)
        return dict(pts=p, w=bb * np.sqrt(e), d=g.uniform(*d) * (bb / b[1]) ** 0.5 * e * (1 + 0.35 * s * g.choice([-1, 1])), p=1.0)
    return make


def crack(S, g, L=(4, 10), w=0.30, d=0.34):
    """an age crack from under the rim downward, jagged, thinning to its tip; half of them fork"""
    out = []
    def one(fi, fj, a0, Lf, w0, d0):
        p = S.march(fi, fj, Lf, wander(g, a0, g.uniform(8, 18), g.uniform(2.5, 6)))
        if len(p) < 8: return None, None
        t = np.linspace(0, 1, len(p))
        return dict(pts=p, w=w0 * (1 - 0.55 * t), d=d0 * (1 - t) ** 0.5, p=1.0), p
    def make(fi, fj):
        a0 = -90.0 + g.normal(0, 18)
        f, p = one(fi, fj, a0, g.uniform(*L), w, d)
        if f is None: return None
        if g.random() < 0.5 and len(p) > 30:
            k = int(len(p) * g.uniform(0.3, 0.6))
            q = S.tree.query(p[k])[1]; i, j = divmod(int(S.on[q]), NJ)
            f2, p2 = one(float(i), float(j), a0 + g.choice([-1, 1]) * g.uniform(28, 45), g.uniform(2, 5), w * 0.7, d * 0.8)
            if f2 is not None: f = {k_: (np.vstack if k_ == "pts" else np.concatenate)([f[k_], f2[k_]]) if k_ != "p" else 1.0 for k_ in f}
        return f
    return make


def variant(nm, S):
    g = np.random.default_rng(dict(A=4, B=7, C=3, D=9)[nm])
    clus = waves(S.P, g, 5, (25.0, 60.0)).reshape(S.B["G"].shape[:2])
    top = lambda Q: (Q[:, 2] > rp.SEAM - 1.9) & (Q[:, 2] < rp.SEAM - 1.0)
    fl = flow_field(g)
    if nm == "A":
        return "A  grain: fine grooves along the belt", scatter(S, g, 190, groove(S, g, fl), 0.6, 0.2, tries=12)
    if nm == "B":
        return "B  grain + pores", (scatter(S, g, 70, groove(S, g, fl, L=(4, 22), d=(0.10, 0.20)), 0.8, 0.2, tries=12)
                                    + scatter(S, g, 60, pit(S, g, fl), 0.9, 0.15, cluster=clus)
                                    + scatter(S, g, 80, pit(S, g, fl, L=(0.3, 0.45), w=(0.25, 0.40), d=(0.18, 0.30)), 0.8, 0.15, cluster=clus))
    if nm == "C":
        return "C  worked: overlapping scraped facets", scatter(S, g, 200, scoop(S, g), 0.9, 0.42, wmin=0.5, tries=8)
    if nm == "D":
        return "D  aged: sparse deep hairlines, a few cracks from the rim, pits", (
            scatter(S, g, 34, groove(S, g, fl, L=(14, 45), w=(0.22, 0.30), d=(0.24, 0.34)), 2.0, 0.1, tries=12)
            + scatter(S, g, 8, crack(S, g), 4.0, 0.1, wmin=0.3, where=top)
            + scatter(S, g, 16, pit(S, g, fl, L=(0.4, 1.4), w=(0.30, 0.48), d=(0.22, 0.32)), 2.0, 0.2, cluster=clus))


# ---- the carved cup ---------------------------------------------------------------------------------------------------
WRAP = ("nearest", "wrap")


def cut_offset(depth):
    """the band's inner skin along the normal: -depth at every grid point that is carved or next to one (so a facet of the
    cut is the field's own), EPS outside the cup elsewhere"""
    return np.where(maximum_filter((depth > 0).astype(np.uint8), size=3, mode=WRAP) > 0, -depth, EPS)


def facet_overhang(B, depth):
    """plate overhang of the carved skin's facets, per grid cell (the worse of its two triangles)"""
    P = B["G"] - depth[..., None] * B["N"]
    a, b, c, d = P[:-1], np.roll(P[:-1], -1, 1), np.roll(P[1:], -1, 1), P[1:]
    n = np.stack([np.cross(b - a, c - a), np.cross(c - a, d - a)], 2)
    if np.sum(n[:, :, 0] * B["N"][:-1]) < 0: n = -n
    return overhang(unit(n)).max(2)


def relax(B, depth):
    """scale the carve down (smoothly, round the spot) wherever one of its facets would hang more than LIM - 1 on the plate"""
    for it in range(80):
        c = (facet_overhang(B, depth) > LIM - 1.0)
        cd = np.maximum(np.maximum(depth[:-1], depth[1:]), np.maximum(np.roll(depth[:-1], -1, 1), np.roll(depth[1:], -1, 1)))
        c &= cd > 0
        if not c.any(): return depth, it
        bad = np.zeros(depth.shape, bool)
        bad[:-1] |= c | np.roll(c, 1, 1); bad[1:] |= c | np.roll(c, 1, 1)
        f = gaussian_filter(maximum_filter(bad.astype(float), size=7, mode=WRAP), 1.5, mode=WRAP)
        depth = depth * (1 - 0.3 * np.clip(f, 0, 1))
    return depth, it


def verify(out, bid, Z, cup_pv):
    """on the cut mesh's facets that come from the band: plate overhang, wall behind them, the keeper facet they were cut
    from (its angle from straight down), their top"""
    me = out.to_mesh(); P = np.asarray(me.vert_properties, float)[:, :3]; F = np.asarray(me.tri_verts, np.int64)
    ri, ro = np.asarray(me.run_index, np.int64), np.asarray(me.run_original_id)
    if ri[-1] == 3 * len(F): ri = ri // 3
    cutf = np.zeros(len(F), bool)
    for k in np.where(ro == bid)[0]: cutf[ri[k]:ri[k + 1]] = True
    T = P[F[cutf]]; n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); ar = np.linalg.norm(n, axis=1) / 2
    ok = ar > 1e-5
    oh = overhang(unit(n[ok]))
    vi = np.unique(F[cutf])
    _, c0 = cup_pv.find_closest_cell(P[vi], return_closest_point=True)
    vi = vi[np.linalg.norm(c0 - P[vi], axis=1) > 0.005]                         # below the keeper's skin (not the cut's own edge on it)
    _, cq = Z["inner"].find_closest_cell(P[vi], return_closest_point=True)
    Vc = np.asarray(cup_pv.points, float); Fc = cup_pv.faces.reshape(-1, 4)[:, 1:]
    nc = unit(np.cross(Vc[Fc[:, 1]] - Vc[Fc[:, 0]], Vc[Fc[:, 2]] - Vc[Fc[:, 0]]))
    under = cup_pv.find_closest_cell(T[ok].mean(1))
    return dict(area=float(ar.sum()), oh=float(oh.max()), oh_area=float(ar[ok][oh > LIM].sum()), wall=float(np.linalg.norm(cq - P[vi], axis=1).min()),
                roll=float(np.degrees(np.arccos(np.clip(-nc[under, 2], -1, 1))).min()), top=float(P[vi, 2].max()))


def band(B, depth):
    """closed ring between the skin moved 0.4 out and the carved skin (EPS outside the cup where nothing is carved)"""
    G, N = B["G"], B["N"]; NI = len(G)
    off = cut_offset(depth)
    V = np.vstack([(G + 0.4 * N).reshape(-1, 3), (G + off[..., None] * N).reshape(-1, 3)])
    i, j = np.meshgrid(np.arange(NI - 1), np.arange(NJ), indexing="ij"); i, j = i.ravel(), j.ravel(); j1 = (j + 1) % NJ
    a, b, c, d = i * NJ + j, i * NJ + j1, (i + 1) * NJ + j1, (i + 1) * NJ + j
    o = np.r_[np.c_[a, b, c], np.c_[a, c, d]]
    n = NI * NJ; jj = np.arange(NJ); jn = (jj + 1) % NJ; t = (NI - 1) * NJ
    F = np.vstack([o, o[:, ::-1] + n,
                   np.c_[jj, n + jj, n + jn], np.c_[jj, n + jn, jn],                 # bottom strip
                   np.c_[t + jj, t + jn, n + t + jn], np.c_[t + jj, n + t + jn, n + t + jj]])
    M = m3.Manifold(m3.Mesh(V.astype(np.float32), F.astype(np.uint32)))
    if M.status() == m3.Error.NoError and M.volume() < 0:
        M = m3.Manifold(m3.Mesh(V.astype(np.float32), F[:, ::-1].astype(np.uint32)))
    assert M.status() == m3.Error.NoError and M.volume() > 0, M.status()
    return M


def to_pv(M):
    me = M.to_mesh(); P = np.asarray(me.vert_properties, float)[:, :3]; F = np.asarray(me.tri_verts, np.int64)
    return pv.PolyData(P, np.c_[np.full(len(F), 3), F].ravel())


def build(nm, S, cup, cup_pv):
    B, Z = S.B, S.Z
    title, feats = variant(nm, S)
    raw = carve(S, feats)
    want = raw * Z["W"]
    depth = np.minimum(want, Z["allow"]); depth[depth < 0.003] = 0.0
    depth, passes = relax(B, depth)
    bd = band(B, depth).as_original()
    out = cup - bd
    c = verify(out, bd.original_id(), Z, cup_pv)
    dv = cup.volume() - out.volume(); on = depth > 0.02
    w0 = float(Z["t"][Z["W"] > 0].min())
    rep = (f"{title}: {len(feats)} features; carved {dv:.0f} mm3 ({dv * 1.24e-3:.2f} g) over {c['area']:.0f} mm2 of facets; depth max {depth.max():.2f}, "
           f"median where carved {np.median(depth[on]):.2f}; held back for the wall at holes / notch: {np.mean(want[on] > Z['allow'][on] + 1e-6) * 100:.1f}% of the carved grid points. "
           f"On the cut mesh: wall behind the carve at least {c['wall']:.3f} (keep {KEEP:g}; the smooth cup's own least in the zone {w0:.3f}); plate overhang of the carved facets max {c['oh']:.1f} deg "
           f"({c['oh_area']:.2f} mm2 over {LIM:g}; {passes} passes scaled the carve down for it); nearest to the rolling zone: a keeper facet {c['roll']:.1f} deg from straight down "
           f"(none below {ROLL[0]:g}); highest carve {rp.SEAM - c['top']:.2f} below the seam (none within {RIM[0]:g}); "
           f"pieces {len(out.decompose())}, genus {out.genus()} (cup {cup.genus()}), status {out.status()}")
    log(rep)
    assert out.status() == m3.Error.NoError and len(out.decompose()) == 1 and out.genus() == cup.genus(), "not one closed piece"
    assert c["oh"] <= LIM + 0.05, f"a carved facet hangs {c['oh']:.1f} deg on the plate"
    assert c["wall"] >= min(KEEP, w0) - 1e-3, f"wall behind the carve {c['wall']:.3f}"
    assert c["roll"] >= ROLL[0] and c["top"] <= rp.SEAM - RIM[0] + 1e-3, "carve in the rolling zone or at the seam"
    m = to_pv(out); m.save(str(STL / f"cup-rock-bone-{nm}.stl"))
    return dict(title=title, mesh=m, depth=depth, rep=rep)


# ---- pictures ---------------------------------------------------------------------------------------------------------
IVORY, DARK = "#efe6d0", "#2f2d2c"
VIEWS = [("whole, front-left", (-150.0, -330.0, 120.0), (0.0, 0.0, 60.0), 22, True),
         ("front-left", (-95.0, -190.0, 42.0), (0.0, 0.0, 15.0), 17, True),
         ("right end: the relief stops toward the back", (190.0, 95.0, 45.0), (0.0, 3.0, 15.0), 17, True),
         ("front, close", (-28.0, -105.0, 22.0), (-8.0, -18.0, 13.0), 13, False)]


def shot(pl, cup, body, title, view):
    nm, cam, ctr, ang, _ = view
    pl.set_background("#cfcbc4", top="#eceae6")
    pl.remove_all_lights(only_active=True)                                    # (both default to every subplot)
    c = np.array(ctr)
    # key: high, on the camera's side (it rakes the leaning belt); the end's view: low from the front-right, the back filled
    L = ((((-140.0, -150.0, 260.0), 1.0), ((220.0, -160.0, 40.0), 0.30), ((cam[0], cam[1], 20.0), 0.22)) if cam[1] < 0 else
         (((240.0, 60.0, 100.0), 1.0), ((60.0, 260.0, 60.0), 0.45), ((cam[0], cam[1], 20.0), 0.25)))   # (the arc faces down there)
    for pos, k in L:
        pl.add_light(pv.Light(position=(c + pos).tolist(), focal_point=c.tolist(), intensity=k, light_type="scene light"), only_active=True)
    pl.add_mesh(cup, color=IVORY, ambient=0.16, diffuse=0.85, specular=0.05)   # flat: the cut leaves slivers that smooth shading fans out
    pl.add_mesh(body, color=DARK, ambient=0.25, diffuse=0.7, specular=0.12, smooth_shading=True, split_sharp_edges=True, feature_angle=40.0)
    pl.add_mesh(pv.Plane(center=(0, 0, -0.02), direction=(0, 0, 1), i_size=600, j_size=600), color="#bdb8b0", ambient=0.35, diffuse=0.6)
    pl.add_text(f"{title}\n{nm}", font_size=9, color="black")
    pl.camera_position = [(c + cam).tolist(), c.tolist(), (0, 0, 1)]
    pl.camera.view_angle = ang
    pl.reset_camera_clipping_range()


def clay(R, cup_pv):
    body = pv.read(str(D / "body.stl"))
    cols = [("now: smooth", cup_pv)] + [(r["title"], r["mesh"]) for r in R]
    pl = pv.Plotter(off_screen=True, window_size=(len(cols) * 640, len(VIEWS) * 560), shape=(len(VIEWS), len(cols)))
    for r, v in enumerate(VIEWS):
        for c, (t, m) in enumerate(cols):
            pl.subplot(r, c); shot(pl, m, body, t, v)
    pl.enable_anti_aliasing("ssaa")
    pl.screenshot(str(OUT / "bone-cup-clay.png")); pl.close()
    log("wrote", OUT / "bone-cup-clay.png")


def zone_sheet(B, Z, cup_pv):
    """where the relief may go: the weight on the grid, from the front-left below, the back-right and straight below"""
    m = grid_mesh(B["G"] + 0.02 * B["N"]); m["relief"] = Z["W"].ravel()
    pl = pv.Plotter(off_screen=True, window_size=(3 * 760, 620), shape=(1, 3))
    for c, (t, cam) in enumerate((("front-left, from below the table", (-110.0, -170.0, -70.0)), ("back-right", (120.0, 185.0, 45.0)), ("straight from below", (0.0, -1.0, -260.0)))):
        pl.subplot(0, c); pl.set_background("#eceae6")
        pl.add_mesh(cup_pv, color="#d9d4ca", smooth_shading=True, split_sharp_edges=True)
        pl.add_mesh(m, scalars="relief", cmap="YlOrBr", clim=(0, 1), show_scalar_bar=(c == 2), scalar_bar_args=dict(title="relief weight (0 none, 1 full)", color="black"))
        pl.add_text(f"where the relief goes: {t}", font_size=10, color="black")
        ctr = np.array((0.0, 2.5, 12.0)); pl.camera_position = [(ctr + cam).tolist(), ctr.tolist(), (0, 0, 1) if c < 2 else (0, -1, 0)]
        pl.camera.view_angle = 20; pl.reset_camera_clipping_range()
    pl.enable_anti_aliasing("ssaa")
    pl.screenshot(str(OUT / "bone-cup-zone.png")); pl.close()
    log("wrote", OUT / "bone-cup-zone.png")


def sections(R, cup_pv):
    """the keeper cup and each variant cut by the same three vertical planes (the meshes themselves), true proportions"""
    import matplotlib; matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.collections import LineCollection
    d = unit(np.array([26.0, -19.5, 0.0]))                                      # from the centre (0, 2.5) to the front-right corner
    planes = [("front: plane x = -12", (1.0, 0.0, 0.0), (-12.0, 0.0, 0.0), lambda P: -P[:, 1], 7.0, 2.0),
              ("front-right corner: vertical plane through (0, 2.5) and (26, -17)", (-d[1], d[0], 0.0), (0.0, 2.5, 0.0), lambda P: (P - np.array([0.0, 2.5, 0.0])) @ d, 10.0, 6.0),
              ("right end: plane y = 3", (0.0, 1.0, 0.0), (0.0, 3.0, 0.0), lambda P: P[:, 0], 12.5, 9.5)]

    def segs(m, nrm, org, h):
        s = m.slice(normal=nrm, origin=org); P = np.asarray(s.points, float); L = s.lines.reshape(-1, 3)[:, 1:]
        return np.stack([np.c_[h(P)[L[:, 0]], P[L[:, 0], 2]], np.c_[h(P)[L[:, 1]], P[L[:, 1], 2]]], 1)

    fig, ax = plt.subplots(len(planes), len(R), figsize=(3.4 * len(R), 5.0 * len(planes)), squeeze=False)
    for a, (pn, nrm, org, h, span, z0) in enumerate(planes):
        base_ = segs(cup_pv, nrm, org, h); hmax = base_[base_[..., 1] > z0][:, 0].max()
        for b, r in enumerate(R):
            x = ax[a, b]
            x.add_collection(LineCollection(segs(r["mesh"], nrm, org, h), colors="k", linewidths=0.9, label="carved"))
            x.add_collection(LineCollection(base_, colors="#c0392b", linewidths=0.5, label="keeper cup now"))
            x.axhline(rp.SEAM, color="#555", lw=0.6, ls=":")
            x.set_aspect("equal"); x.set_ylim(z0, 23.0); x.set_xlim(hmax - span, hmax + 0.6)
            x.set_title(f"{r['title'].split(':')[0]}\n{pn}", fontsize=7); x.tick_params(labelsize=7)
            if a == 0 and b == 0: x.legend(fontsize=6, loc="lower left")
    fig.suptitle("The cup's wall cut by three fixed planes (mm, true proportions): outside to the right, seam dotted", fontsize=9)
    fig.tight_layout(rect=(0, 0, 1, 0.97)); fig.savefig(OUT / "bone-cup-sections.png", dpi=170); plt.close(fig)
    log("wrote", OUT / "bone-cup-sections.png")


def main():
    names = sys.argv[1].split(",") if len(sys.argv) > 1 else ["A", "B", "C", "D"]
    cup, cup_pv = load_cup()
    B = base(cup_pv); Z = zone(B, cup_pv); S = Surf(B, Z)
    R = [build(nm, S, cup, cup_pv) for nm in names]
    (OUT / "bone-cup-report.txt").write_text("\n".join(r["rep"] for r in R) + "\n")
    zone_sheet(B, Z, cup_pv); sections(R, cup_pv); clay(R, cup_pv)


if __name__ == "__main__":
    main()
