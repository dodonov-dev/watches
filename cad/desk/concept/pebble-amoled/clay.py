"""Clay views: the small pebble (round E's slotless shell x 0.75, 6 x 3 rods c-c 13.5, logo 12.5) next to the big one at
true scale. The shell is the real tessellated STEP; slots, rods and logo are decals / solids projected onto its face.
    ~/.venvs/cad/bin/python clay.py      -> images/pebble-amoled/clay-hero.png, clay-ortho.png
"""
from common import *
import pyvista as pv
import manifold3d

LOGO_W = 12.5
BIG = dict(k=1.0, slot=(8.1, 66.85, 18.0, BIG_SLOT_S[1]), rod=(8.0, 4.0), floor=BIG_FLOOR_T, logo=(14.0, 17.925 - 1.2))
SMALL = dict(k=K, slot=(SLOT_W, SLOT_L, TUBE_CC, SLOT_S1), rod=(ROD_W, ROD_H), floor=GLASS_T0, logo=(LOGO_W, CASE_S0 - 1.2))
Rinv = np.linalg.inv(R)


_SEC = {}


def face_t(mesh_b, x, s):
    """Front-most t of the body-frame mesh at (x, s), from s-plane sections (s snapped to 0.05)."""
    t = np.full(len(x), np.nan)
    for i, (xi, si) in enumerate(zip(x, s)):
        key = (id(mesh_b), round(si / 0.05))
        if key not in _SEC:
            _SEC[key] = loops(mesh_b, [0, 0, key[1] * 0.05], [0, 0, 1], [0, 1])
        best = np.inf
        for L in _SEC[key]:
            a, b = L[:-1], L[1:]
            m = (a[:, 0] - xi) * (b[:, 0] - xi) <= 0
            for (x0, t0), (x1, t1) in zip(a[m], b[m]):
                tt = t0 if x1 == x0 else t0 + (t1 - t0) * (xi - x0) / (x1 - x0)
                best = min(best, tt)
        t[i] = best
    return t


def to_world(P, dx):
    P = np.c_[P, np.ones(len(P))] @ Rinv.T
    return P[:, :3] + [dx, 0, 0]


def decal(mesh_b, x0, x1, s0, s1, off, dx, nx=10, ns=60):
    xs, ss = np.linspace(x0, x1, nx), np.linspace(s0, s1, ns)
    X, Sg = np.meshgrid(xs, ss)
    T = face_t(mesh_b, X.ravel(), Sg.ravel()) - off
    P = to_world(np.c_[X.ravel(), T, Sg.ravel()], dx)
    g = pv.StructuredGrid(*P.reshape(ns, nx, 3).transpose(2, 1, 0))
    return g.extract_surface().triangulate()


def rod(xc, s0, s1, w, h, floor, dx):
    """Half-round rod, flat face on the glass (t = floor), dome towards the face."""
    a = np.linspace(0, np.pi, 40)
    ring = np.c_[xc + w / 2 * np.cos(a), floor - h * np.sin(a)]
    P = [np.c_[ring[:, 0], ring[:, 1], np.full(len(a), s)] for s in (s0, s1)]
    P = np.vstack(P)
    n = len(a); f = []
    for j in range(n - 1):
        f += [4, j, j + 1, n + j + 1, n + j]
    f += [n] + list(range(n)) + [n] + list(range(2 * n - 1, n - 1, -1))
    return pv.PolyData(to_world(P, dx), np.array(f)).triangulate()


def logo(mesh_b, w, top, dx):
    """Letters triangulated flat, subdivided to 0.3 mm, then each vertex put 0.08 in front of the (bowed) face."""
    h = w * hw.LETTERS_ASPECT
    out = []
    for p in map(np.asarray, hw.letters_mm(w)):
        if np.sum(p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1]) < 0:
            p = p[::-1]                                        # manifold3d wants CCW
        tri = np.asarray(manifold3d.triangulate([p.astype(np.float64)]))
        v, f = trimesh.remesh.subdivide_to_size(np.c_[p, np.zeros(len(p))], tri, 0.3)
        x, s = v[:, 0], v[:, 1] + top - h / 2
        t = face_t(mesh_b, x, s) - 0.08
        out.append(pv.PolyData(to_world(np.c_[x, t, s], dx), np.c_[np.full(len(f), 3), f].ravel()))
    return pv.merge(out)


def pebble(cfg, dx):
    m = trimesh.load(NOSLOTS); m.apply_scale(cfg["k"])
    mb = m.copy(); mb.apply_transform(R)
    m.apply_translation([dx, 0, 0])
    sw, sl, cc, s1 = cfg["slot"]; rw, rh = cfg["rod"]
    parts = {"body": pv.wrap(m)}
    for sx in (-1, 1):
        xc = sx * cc / 2
        parts[f"slot{sx}"] = decal(mb, xc - sw / 2, xc + sw / 2, s1 - sl, s1, 0.04, dx)
        parts[f"rod{sx}"] = rod(xc, s1 - sl + 0.1, s1 - 0.1, rw, rh, cfg["floor"], dx)
    parts["logo"] = logo(mb, cfg["logo"][0], cfg["logo"][1], dx)
    return parts


parts = {}
for name, cfg, dx in (("s", SMALL, 0.0), ("b", BIG, 75.0)):
    for k, v in pebble(cfg, dx).items():
        parts[name + k] = v
COL = {k: ("#ece6d8" if "body" in k else "#3a3a3a" if "slot" in k else "#cfe8f0" if "rod" in k else "#ffb347")
       for k in parts}
allm = pv.merge(list(parts.values())); c = list(allm.center)
VIEWS = {"hero": (-0.62, -1.0, 0.36), "left": (-1.0, -0.38, 0.30), "rear": (0.8, 1.0, 0.38),
         "front": (0, -1, 0), "side": (-1, 0, 0)}


def shot(names, fname, par=False, size=(1100, 800)):
    pl = pv.Plotter(off_screen=True, window_size=(size[0], size[1] * len(names)), shape=(len(names), 1))
    for i, n in enumerate(names):
        d = VIEWS[n]; pl.subplot(i, 0)
        pl.set_background("#d8d5cf", top="#f3f1ed")
        for k, m in parts.items():
            pl.add_mesh(m.compute_normals(feature_angle=60) if "logo" not in k else m, color=COL[k],
                        smooth_shading="logo" not in k, specular=0.08, specular_power=8, ambient=0.28, diffuse=0.8)
        pl.add_mesh(pv.Plane(center=(c[0], c[1], -0.05), direction=(0, 0, 1), i_size=600, j_size=600),
                    color="#cfcac2", ambient=0.5, diffuse=0.6)
        nrm = sum(x * x for x in d) ** 0.5; dist = allm.length * 3.0
        pl.camera_position = [tuple(c[j] + d[j] / nrm * dist for j in range(3)), tuple(c), (0, 0, 1)]
        if par:
            pl.camera.parallel_projection = True; pl.camera.parallel_scale = allm.length * 0.36
        else:
            pl.camera.view_angle = 22
        pl.add_text(f"{n}: small (AMOLED, x0.75, logo {LOGO_W}) | big (round E, logo 14)", font_size=10, color="black")
        pl.reset_camera_clipping_range()
    pl.enable_anti_aliasing("ssaa"); pl.screenshot(str(OUT / fname)); pl.close(); print(OUT / fname)


shot(["hero", "left"], "clay-hero.png")
shot(["front", "side"], "clay-ortho.png", par=True)
