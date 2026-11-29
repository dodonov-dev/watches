#!/usr/bin/env python3
"""Clay massing of the half-hunter pocket tin (concept F5), three poses: closed, read (lid folded behind),
standing (lid as the easel leg).  ~/.venvs/cad/bin/python cad/pocket/concept/hunter.py [KEY=value ...]

Rough massing only: true outer sizes, the double-pivot (link) hinge at the top end, peek slits in the lid.
x across, y depth (front face towards -y), z up.  Outputs go to out-hunter/ next to this script.
"""
import sys, math, pathlib, tempfile
from build123d import Box, Cylinder, Pos, Rot, Axis, fillet, export_stl
import pyvista as pv

P = dict(W=46.0, H=96.0, D=16.0, T=3.0, PLATE=0.4, RK=2.3, KZ=1.2, LEAN=15.0, TUBE_C=20.5, ROD_W=8.0,
         ROD_L=66.65, SLOT_ZC=50.0, SLIT_W=5.0, SLIT_L=62.0, HOURS=0.625, MINUTES=0.45)
for a in sys.argv[1:]:
    k, v = a.split("=")
    P[k] = float(v)
W, H, D, T, PL, RK, KZ = (P[k] for k in ("W", "H", "D", "T", "PLATE", "RK", "KZ"))
OUT = pathlib.Path(__file__).parent / "out-hunter"
OUT.mkdir(exist_ok=True)


def rbox(w, d, h, r, e, y0, z0):
    """w x d x h box, outline corners (edges along y) rounded r, the other edges e; y from y0, z from z0."""
    b = Pos(0, y0 + d / 2, z0 + h / 2) * Box(w, d, h)
    b = fillet(b.edges().filter_by(Axis.Y), r)
    if e > 0:
        b = fillet(b.faces().sort_by(Axis.Y)[0].edges() + b.faces().sort_by(Axis.Y)[-1].edges(), e)
    return b


def xcyl(r, length, x, y, z):
    return Pos(x, y, z) * Rot(0, 90, 0) * Cylinder(r, length)


# --- body: tray with a blued face plate, two slots, the rods ------------------------------------------------
xs = (-P["TUBE_C"] / 2, P["TUBE_C"] / 2)
z0s, z1s = P["SLOT_ZC"] - P["ROD_L"] / 2, P["SLOT_ZC"] + P["ROD_L"] / 2
body = rbox(W, D, H, 5.0, 1.4, 0, 0)
plate = rbox(W - 7, PL, H - 9, 3.0, 0, -PL, 4.5)
for x in xs:
    slot = Pos(x, 2.0 - PL, P["SLOT_ZC"]) * Box(P["ROD_W"] + 0.4, 4.0 + 2 * PL, P["ROD_L"])
    body, plate = body - slot, plate - slot
rods = {"rod-blue": [], "rod-cream": []}
r = P["ROD_W"] / 2
for x, lvl in zip(xs, (P["HOURS"], P["MINUTES"])):
    zl = z0s + lvl * P["ROD_L"]
    for name, za, zb in (("rod-blue", z0s, zl), ("rod-cream", zl, z1s)):
        c = Pos(x, -PL + r, (za + zb) / 2) * Cylinder(r, zb - za)
        rods[name].append(c - Pos(x, -PL + r + 10, (za + zb) / 2) * Box(30, 20, 200))  # half-round, flat side back
# side ring for a chain (vesta-case style), on the right flank near the top
ring = [Pos(W / 2 + 0.8, D / 2, H - 12) * Rot(0, 90, 0) * Cylinder(1.6, 2.4),
        Pos(W / 2 + 6.0, D / 2, H - 12) * Rot(90, 0, 0) * (Cylinder(4.6, 1.6) - Cylinder(3.0, 2))]

# --- hinge: body knuckle A on the top end, lid knuckles B, two links A-B ------------------------------------
A = (D / 2, H + KZ)                 # (y, z) of the body pivot
B = (-PL - T / 2, H + KZ)           # (y, z) of the lid pivot, closed
kn_body = xcyl(RK, W - 18, 0, A[0], A[1])
xl = W / 2 - 4.6                     # lid knuckles at the outer ends, links just inside them
kn_lid = [xcyl(RK, 6.0, sx * xl, B[0], B[1]) for sx in (-1, 1)]
links = []
for sx in (-1, 1):
    xm = sx * (W / 2 - 8.3)
    L = A[0] - B[0]
    links.append(xcyl(RK, 1.4, xm, A[0], A[1]) + xcyl(RK, 1.4, xm, B[0], B[1])
                 + Pos(xm, (A[0] + B[0]) / 2, A[1]) * Box(1.4, L, 2 * RK))
    links.append(xcyl(0.9, 9.0, sx * (W / 2 - 7.6), A[0], A[1]))   # pins
    links.append(xcyl(0.9, 9.0, sx * (W / 2 - 7.6), B[0], B[1]))

# --- lid: plate with two peek slits over the tubes, a thumb lift at the bottom ------------------------------
lid = rbox(W, T, H, 5.0, 0.9, -PL - T, 0)
for x in xs:
    lid = lid - Pos(x, -PL - T / 2, P["SLOT_ZC"]) * Box(P["SLIT_W"], T + 2, P["SLIT_L"])
lid = lid + Pos(0, -PL - T - 0.6, 1.5) * Box(9, 1.6, 3.0)

GROUPS = {"body": [body], "plate": [plate], "rod-blue": rods["rod-blue"], "rod-cream": rods["rod-cream"],
          "ring": ring, "kn-body": [kn_body], "link": links, "lid": [lid] + kn_lid}
COL = {"body": "#b8955a", "plate": "#2c3542", "rod-blue": "#5fa8d8", "rod-cream": "#ece4cf", "ring": "#8a6a3a",
       "kn-body": "#8a6a3a", "link": "#7a5c30", "lid": "#a8844c"}

tmp = pathlib.Path(tempfile.mkdtemp())
base = {}
for k, parts in GROUPS.items():
    ms = []
    for i, p in enumerate(parts):
        f = tmp / f"{k}{i}.stl"
        export_stl(p, str(f), tolerance=0.02, angular_tolerance=0.15)
        ms.append(pv.read(str(f)))
    base[k] = pv.merge(ms)


def pose(name):
    m = {k: v.copy() for k, v in base.items()}
    if name == "closed":
        return m
    if name.startswith("flip"):   # mid-way: lid turned up about B, then links + lid turned about A
        a = float(name[4:])
        m["lid"].rotate_x(180, point=(0, B[0], B[1]), inplace=True)
        for k in ("lid", "link"):
            m[k].rotate_x(-a, point=(0, A[0], A[1]), inplace=True)
        return m
    # flip over the top: the links turn 180 deg about A; two 180 deg turns about parallel axes = the lid translates
    m["link"].rotate_x(180, point=(0, A[0], A[1]), inplace=True)
    dy = 2 * (A[0] - B[0])
    m["lid"].translate((0, dy, 0), inplace=True)
    if name == "read":
        return m
    Bp = (0, B[0] + dy, B[1])

    def stand(phi):
        s = {k: v.copy() for k, v in m.items()}
        s["lid"].rotate_x(phi, point=Bp, inplace=True)
        for v in s.values():
            v.rotate_x(-P["LEAN"], point=(0, 0, 0), inplace=True)
        return s

    lo, hi = 0.0, 90.0   # lid angle off the back so that its foot reaches the desk with the body leaning LEAN
    for _ in range(40):
        phi = (lo + hi) / 2
        s = stand(phi)
        zb = min(s[k].bounds[4] for k in s if k != "lid")
        lo, hi = (phi, hi) if s["lid"].bounds[4] < zb else (lo, phi)   # foot still below the body: open more
    s = stand(phi)
    zmin = min(v.bounds[4] for v in s.values())
    for v in s.values():
        v.translate((0, 0, -zmin), inplace=True)
    print(f"standing: body leans {P['LEAN']:.0f} deg, lid {phi:.1f} deg off the back "
          f"(hinge stop at {180 - phi:.1f} deg from closed); footprint depth "
          f"{max(v.bounds[3] for v in s.values()) - min(v.bounds[2] for v in s.values()):.1f} mm")
    return s


def render(scenes, fname, size=(800, 1000)):
    pl = pv.Plotter(off_screen=True, window_size=(size[0] * len(scenes), size[1]), shape=(1, len(scenes)))
    for i, (title, ms, d, par) in enumerate(scenes):
        pl.subplot(0, i)
        pl.set_background("#d8d5cf", top="#f3f1ed")
        allm = pv.merge(list(ms.values()))
        c = list(allm.center)
        for k, mm in ms.items():
            rod = k.startswith("rod")
            pl.add_mesh(mm.compute_normals(feature_angle=30, split_vertices=True), color=COL[k], smooth_shading=True,
                        specular=0.6 if rod else 0.25, specular_power=40 if rod else 14, ambient=0.28, diffuse=0.8)
        ground = pv.Plane(center=(c[0], c[1], allm.bounds[4] - 0.05), direction=(0, 0, 1), i_size=500, j_size=500)
        pl.add_mesh(ground, color="#cfcac2", ambient=0.5, diffuse=0.6)
        nrm = sum(x * x for x in d) ** 0.5
        dist = 140 * (4.0 if not par else 2.5)
        pl.camera_position = [tuple(c[j] + d[j] / nrm * dist for j in range(3)), tuple(c), (0, 0, 1)]
        if par:
            pl.camera.parallel_projection = True
            pl.camera.parallel_scale = 62
        else:
            pl.camera.view_angle = 20
        pl.reset_camera_clipping_range()
        pl.add_text(title, position="upper_left", font_size=14, color="#333333")
    pl.enable_anti_aliasing("ssaa")
    pl.screenshot(str(OUT / fname))
    pl.close()
    print(OUT / fname)


closed, read, standing = pose("closed"), pose("read"), pose("standing")
hero = (-0.62, -1.0, 0.36)
render([("closed: read through the slits", closed, hero, False),
        ("open: lid folded behind", read, hero, False),
        ("standing: lid = easel leg", standing, (-0.75, -1.0, 0.30), False)], "clay-hunter-hero.png")
render([("closed", closed, (-1, 0, 0), True), ("open", read, (-1, 0, 0), True),
        ("standing", standing, (-1, 0, 0), True)], "clay-hunter-side.png", size=(700, 900))
render([("closed, from behind", closed, (0.8, 1.0, 0.45), False),
        ("open, from behind", read, (0.8, 1.0, 0.45), False),
        ("standing, from behind", standing, (0.8, 1.0, 0.40), False)], "clay-hunter-rear.png")
render([("1. lid swung up on its own pivot", pose("flip0"), hero, False),
        ("2. links swing over the top", pose("flip90"), (-1.0, -0.5, 0.25), False),
        ("3. lid drops behind the back", pose("flip180"), (-0.8, 1.0, 0.35), False)], "clay-hunter-flip.png")
print(f"outer: {W:.0f} x {H:.0f} x {D + T + PL:.1f} mm closed (body {D:.0f} + plate {PL} + lid {T:.0f}), "
      f"hinge knuckles {KZ + RK:.1f} mm above the top end")
