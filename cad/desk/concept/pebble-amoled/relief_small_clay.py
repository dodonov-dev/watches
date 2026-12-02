"""Clay views of the small pebble's N1 relief (out-relief/small-relief-final.stl = variant c, full coverage; a and b from
relief_small.py variants for the scale comparison) next to the big N1 (to-print/pebble-C-shell-relief-N1.stl) at true
scale. Matte stone, dark slabs behind the slots, the logo as a flat decal (it is cut after the relief).
    ~/.venvs/cad/bin/python relief_small_clay.py [pair ortho face abc]
-> images/pebble-amoled/relief-c-full-{pair,ortho,face,abc}.png
"""
import sys, math, pathlib
import numpy as np
import pyvista as pv
import trimesh, manifold3d
from scipy.spatial import cKDTree

HERE = pathlib.Path(__file__).resolve().parent
DESK = HERE.parents[1]
OUT = DESK.parents[1] / "images" / "pebble-amoled"
sys.path.insert(0, str(DESK))
import housing as hw                                          # letters only
_argv, sys.argv = sys.argv, sys.argv[:1]
import relief_small as rs
sys.argv = _argv

C15, S15 = math.cos(math.radians(15)), math.sin(math.radians(15))
STONE, DARK, LOGO = "#d9d3c6", "#2b2b2b", "#8f8a80"
DX = 75.0                                                     # the big one beside the small (as clay.py)
# openings |x|, s; slab t; logo letters' width, centre s
BIG = dict(k=1.0, open_x=(2.25, 15.02), open_s=(24.70, 91.55), slab_t=2.6, logo=(14.0, 12.31))
SMALL = dict(k=0.75, open_x=(1.675, 11.28), open_s=(25.24, 68.66), slab_t=1.95, logo=(12.5, 8.57))


def world(x, t, s, dx=0.0):
    return np.c_[np.asarray(x) + dx, t * C15 + s * S15, -t * S15 + s * C15]


def dress(path, cfg, dx):
    """the shell (split normals for crisp arrises), a dark slab behind the slots, the logo decal on the face"""
    m = pv.read(path); P = np.asarray(m.points)
    x, t, s = P[:, 0], P[:, 1] * C15 - P[:, 2] * S15, P[:, 1] * S15 + P[:, 2] * C15
    fr = np.where((t < 1.3 * cfg["k"]) & (np.abs(x) < 12) & (s < 30))[0]; tr = cKDTree(np.c_[x[fr], s[fr]])
    out = []
    w, sc = cfg["logo"]; h = w * hw.LETTERS_ASPECT
    for p in map(np.asarray, hw.letters_mm(w)):
        if np.sum(p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1]) < 0: p = p[::-1]
        tri = np.asarray(manifold3d.triangulate([p.astype(np.float64)]))
        v, f = trimesh.remesh.subdivide_to_size(np.c_[p, np.zeros(len(p))], tri, 0.4)
        lx, ls = v[:, 0], v[:, 1] + sc
        lt = t[fr[tr.query(np.c_[lx, ls])[1]]] - 0.06
        out.append(pv.PolyData(world(lx, lt, ls, dx), np.c_[np.full(len(f), 3), f].ravel()))
    ox, os_, st = cfg["open_x"], cfg["open_s"], cfg["slab_t"]
    q = world([-ox[1] - 1, ox[1] + 1, ox[1] + 1, -ox[1] - 1], st, np.array([os_[0] - 1, os_[0] - 1, os_[1] + 1, os_[1] + 1]), dx)
    slab = pv.PolyData(q, np.array([4, 0, 1, 2, 3])).triangulate()
    m.points = P + [dx, 0, 0]
    m = m.compute_normals(cell_normals=False, split_vertices=True, feature_angle=32, auto_orient_normals=True)
    return dict(body=m, slab=slab, logo=pv.merge(out))


def add(pl, parts):
    pl.add_mesh(parts["body"], color=STONE, smooth_shading=True, specular=0.04, specular_power=8, ambient=0.14, diffuse=0.92)
    pl.add_mesh(parts["slab"], color=DARK, ambient=0.6, diffuse=0.3)
    pl.add_mesh(parts["logo"], color=LOGO, ambient=0.5, diffuse=0.5)


def lights(pl, foc, key, k=0.95):
    key = np.array(key, float); fills = ((0.7, -0.9, 0.25), (0.2, 1.0, 0.6)) if key[1] <= 0.3 else ((-0.7, 0.9, 0.25), (-0.2, -1.0, 0.6))
    for pos, it in ((key, k), (fills[0], 0.13), (fills[1], 0.10)):
        pl.add_light(pv.Light(position=tuple(foc + np.array(pos) * 500), focal_point=tuple(foc), intensity=it), only_active=True)


def panel(pl, parts, c, d, key, scale=None, angle=17, dist=400.0, ground=False, text=""):
    pl.set_background("#d8d5cf", top="#f3f1ed"); lights(pl, c, key)
    for q in parts: add(pl, q)
    if ground: pl.add_mesh(pv.Plane(center=(c[0], c[1], -0.05), direction=(0, 0, 1), i_size=700, j_size=700), color="#cfcac2", ambient=0.5, diffuse=0.6)
    d = np.array(d, float) / np.linalg.norm(d); pl.camera_position = [tuple(c + d * dist), tuple(c), (0, 0, 1)]
    if scale: pl.camera.parallel_projection = True; pl.camera.parallel_scale = scale
    else: pl.camera.view_angle = angle
    pl.add_text(text, font_size=10, color="black"); pl.reset_camera_clipping_range()


def shot(pl, name):
    pl.enable_anti_aliasing("ssaa"); p = OUT / f"relief-c-full-{name}.png"; pl.screenshot(str(p)); pl.close(); print(p)


TOP, SIDE = (-0.25, -0.12, 1.0), (-1.0, 0.15, 0.45)                       # raking keys: from above, from the left


def pair(small, big):
    """the two on a desk: soft key, raking light, from behind"""
    views = [((-0.62, -1.0, 0.36), (-1.0, -0.45, 0.75), "front-left, soft key"), ((-0.62, -1.0, 0.36), TOP, "front-left, raking light from above"),
             ((-0.75, 1.0, 0.38), SIDE, "rear-left, raking light from the side")]
    pl = pv.Plotter(off_screen=True, window_size=(3 * 900, 860), shape=(1, 3), lighting="none"); c = np.array([DX / 2 + 6, 28.0, 46.0])
    for j, (d, key, cap) in enumerate(views):
        pl.subplot(0, j); panel(pl, [small, big], c, d, key, dist=525.0, ground=True, text=f"small N1 (c, full coverage)  |  big N1\n{cap}")
    shot(pl, "pair")


def ortho(small, big):
    """each alone, same mm per pixel, raking light: small on top, big below"""
    views = [((-0.75, -1.0, 0.25), TOP, "front-left"), ((0.75, -1.0, 0.25), (0.25, -0.12, 1.0), "front-right"), ((-1.0, 0.0, 0.12), (-0.3, -1.0, 0.7), "left side"),
             ((0.55, 1.0, 0.25), (1.0, 0.25, 0.5), "back-right"), ((-0.55, 1.0, 0.25), (-1.0, 0.25, 0.5), "back-left")]
    pl = pv.Plotter(off_screen=True, window_size=(5 * 560, 760 + 980), shape=(2, 5), row_weights=[760, 980], lighting="none")
    for i, (parts, dx, k, nm) in enumerate(((small, 0.0, 0.75, "small N1 (c)"), (big, DX, 1.0, "big N1"))):
        for j, (d, key, cap) in enumerate(views):
            pl.subplot(i, j); panel(pl, [parts], np.array([dx, 30.0 * k, 53.0 * k]), d, key, scale=47.0 if i == 0 else 60.6, text=f"{nm}: {cap}")
    shot(pl, "ortho")


def face(small, big):
    """the front at the same scale, two lights: relief everywhere but the band with the nose, the logo, the rim"""
    views = [((0.0, -1.0, 0.12), (-1.0, -0.35, 0.6), "light from the left"), ((0.0, -1.0, 0.12), TOP, "light from above"), ((-0.45, -1.0, 0.15), (1.0, -0.3, 0.5), "light from the right")]
    pl = pv.Plotter(off_screen=True, window_size=(6 * 470, 900), shape=(1, 6), lighting="none")
    for j, (d, key, cap) in enumerate(views):
        for i, (parts, dx, nm) in enumerate(((small, 0.0, "small N1 (c)"), (big, DX, "big N1"))):
            pl.subplot(0, 2 * j + i); panel(pl, [parts], np.array([dx, 30.0, 53.0]), d, key, scale=58.0, text=f"{nm}\n{cap}")
    shot(pl, "face")


def abc(big):
    """the scale question again with full coverage: a, b, c and the big one, same mm per pixel"""
    cols = [(dress(rs.CACHE / f"small-relief-{nm}.stl", SMALL, 0.0), 0.0, rs.VARIANTS[nm]["title"]) for nm in rs.VARIANTS] + [(big, DX, "big N1 (reference)")]
    rows = [((-0.75, -1.0, 0.25), TOP, "front-left"), ((0.55, 1.0, 0.25), (1.0, 0.25, 0.5), "back-right")]
    pl = pv.Plotter(off_screen=True, window_size=(4 * 680, 2 * 900), shape=(2, 4), lighting="none")
    for i, (d, key, cap) in enumerate(rows):
        for j, (parts, dx, title) in enumerate(cols):
            pl.subplot(i, j); panel(pl, [parts], np.array([dx, 30.0, 53.0]), d, key, scale=60.0, text=f"{title}\n{cap}, same scale")
    shot(pl, "abc")


if __name__ == "__main__":
    todo = sys.argv[1:] or ["pair", "ortho", "face", "abc"]
    small = dress(rs.CACHE / "small-relief-final.stl", SMALL, 0.0); big = dress(DESK / "to-print/pebble-C-shell-relief-N1.stl", BIG, DX)
    for v in todo: {"pair": lambda: pair(small, big), "ortho": lambda: ortho(small, big), "face": lambda: face(small, big), "abc": lambda: abc(big)}[v]()
