#!/usr/bin/env python3
"""Translucent-logo coupons (AMS co-print test, X1E): slices of the printed housings round their logo spot, the logo
running through the wall in translucent PLA (filament 2), the rest in black matte PLA (filament 1), all six on one
plate. {pebble E relief N1, roly-poly round 8 + keeper} x {E+H, Schleiferbock simple wheel, gear}.

  logo prism   the 2D outline in the logo's tangent plane (u right, v up, both seen from OUTSIDE: it reads as drawn),
               extruded along the logo's outward axis n from 1 mm outside the shell to past its inner side
  slice        the housing mesh, print frame, cut by planes in the logo frame: |u| <= box/2 + MARGIN, v <= box/2 + MARGIN,
               a horizontal bottom BOTTOM below the logo part's lowest point (or the rim, if that is higher), and a back
               cut (pebble: the plane t = FRONT - BACK_TRIM, just inside the flat inner face, so the pocket stops are not
               taken; roly-poly: a plane far behind, then the biggest piece only: the wall, nothing loose behind it)
  parts        logo = slice & prism, body = slice - prism (manifold3d: exact complement)

Frames (print frame = the STL's own: pebble rim on the bed; roly-poly seam ring on the bed = body frame z - SEAM):
  pebble     smooth.py's PebbleModel: letters 14 x 8.83 centred on x 0, s = PEB_ZC (front_logo_wz), body frame t along the
             pocket's axis (n = -t = world (0, -cos15, sin15)), u = world x, v = s (up the face)
  roly-poly  rolypoly.logo_axes(): centre on the outer surface at (LOGO_X, LOGO_ZC), n, xd (horizontal), up

  ~/.venvs/cad/bin/python cad/desk/translucent_logo_coupons.py            (~1 min; --frame also re-derives the pebble's
                                                                           logo centre from smooth.py: +3 min)
Writes to-print/logo-coupon-translucent-{pebble,rolypoly}-{eh,wheel,gear}-{body,logo}.stl, the plate
to-print/_23_plate_translucent_logo_coupons.3mf (through make_plate.py) and out-coupons/translucent-logo-coupons.{txt,png},
out-coupons/translucent-logo-plate.png.
  ... --mini   only the small plate PLATE_MINI from the STLs already written (roly-poly gear: the curved wall, pebble E+H:
               the flat face), 0.2 layers: ~2 h (the 0.08 plates spend most of their time in one colour change a layer
               through the logo band; 0.2 has 46 changes instead of 112)
"""
import sys, os, math, json, pathlib, subprocess
import numpy as np
import manifold3d as m3
import trimesh
import xml.etree.ElementTree as ET
from svgpathtools import parse_path, Line

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE))
import housing as hw

TP = HERE / "to-print"
OUT = HERE / "out-coupons"
LOGO_DIR = ROOT / "images" / "schleiferbock-logo"
BOX_W = 14.0                                   # the logo box: E+H letters' width / Schleiferbock SVG's box
BOX_H = hw.LETTERS_ASPECT * BOX_W              # 8.83
MARGIN = 6.0                                   # coupon beyond the logo box, all round on the surface (u, v)
BOTTOM = 4.0                                   # flat bottom cut this far below the logo part's lowest point
OUT_W = 1.0                                    # the prism starts this far outside the tangent plane
SEG = 96
MIN_W = 0.5                                    # thinnest logo feature / body strip wanted (0.4 nozzle)
PLATE = "_23_plate_translucent_logo_coupons.3mf"       # filament 1 black matte (all bodies), 2 translucent (all logos)
PLATE_MINI = "_24_plate_translucent_logo_mini.3mf"     # --mini: the two coupons below at MINI_LAYER, near the prime tower
MINI = (("rolypoly", "gear", 120.0, 180.0), ("pebble", "eh", 150.0, 180.0))
MINI_LAYER = "0.2"

# pebble (smooth.py, round E = C's logo): FRONT_LOGO "front", 14 x 8.83 letters, centre s from front_logo_wz (B, 2026-11-23)
PEB_STL = TP / "pebble-E-shell-relief-N1.stl"
PEB_TILT = 15.0
PEB_ZC = 12.31013693301352                     # PebbleModel().front_logo_wz()[1]: letters' centre along the face (s); --frame
PEB_W = 14.0                                   # ... [0]
PEB_FRONT = 3.392                              # the front's flat inner face (t), = PebbleModel().FRONT
PEB_FLOOR = 1.6883587481984328                 # the glow pocket's floor (t), = PebbleModel().pocket()["floor"]
BACK_TRIM = 0.02                               # pebble back cut this far inside the inner face (t 3.372): the pocket
                                               # stops' bottom corners (|x| 10..15.75, t 3.39..5.99) stay out
# roly-poly (rolypoly.py round 8 + roly_keeper.py: logo pocket closed)
ROLY_STL = HERE / "out-rolypoly" / "keeper" / "body.stl"   # = rolypoly-r8-body.stl on plate _22 (same mesh, checked)
ROLY_BACK = 16.0                               # back cut plane this far behind the tangent plane (the wall turns away on +u)

KINDS = ("eh", "wheel", "gear")


def check(c, msg):
    if not c:
        raise SystemExit("CHECK FAILED: " + msg)


# ---- 2D logos (u right, v up, seen from outside; bounding box centred on 0) -----------------------------------------
def svg_rings(path):
    """Each <path> as a list of closed polylines (SVG units, y down), as schleiferbock_stencils.svg_paths."""
    out = []
    for el in ET.parse(path).getroot().iter("{http://www.w3.org/2000/svg}path"):
        rings, cur = [], []
        for seg in parse_path(el.get("d")):
            if cur and abs(seg.start - cur[-1]) > 1e-6:
                rings.append(cur)
                cur = []
            n = 1 if isinstance(seg, Line) else max(8, int(seg.length() / 0.02 * 0.11))
            if not cur:
                cur.append(seg.start)
            cur += [seg.point(i / n) for i in range(1, n + 1)]
        rings.append(cur)
        out.append([[(z.real, z.imag) for z in r] for r in rings])
    return out


def logo_cs(kind):
    """CrossSection of the logo, u right / v up as seen from OUTSIDE (no mirror: the SVGs and letters_mm are drawn so)."""
    if kind == "eh":
        polys = hw.letters_mm(BOX_W)
        return m3.CrossSection([np.asarray(p, float) for p in polys], m3.FillRule.NonZero)
    paths = svg_rings(LOGO_DIR / f"schleiferbock-simple-{kind}.svg")
    pts = np.vstack([np.array(r) for p in paths for r in p])
    (x0, y0), (x1, y1) = pts.min(0), pts.max(0)
    check(x1 - x0 <= BOX_W + 1e-6 and y1 - y0 <= BOX_H + 1e-6, f"{kind}: {(x1 - x0, y1 - y0)} outside the logo box")
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    parts = [m3.CrossSection([np.array([(x - cx, -(y - cy)) for x, y in r]) for r in p], m3.FillRule.EvenOdd) for p in paths]
    return m3.CrossSection.batch_boolean(parts, m3.OpType.Add)


def opening(c, r):
    return c.offset(-r, m3.JoinType.Round, 2.0, SEG).offset(r, m3.JoinType.Round, 2.0, SEG)


CORNER = 1.0                                   # residue pieces below CORNER r^2 are corner slivers (a corner of angle a
                                               # leaves r^2 (cot(a/2) - (pi - a)/2): < 1.0 r^2 for corners over ~50 deg)


def thin_at(c, w):
    """Pieces of c a disc of diameter w cannot reach (the opening's residue), corner slivers skipped."""
    r = w / 2
    return [p for p in (c - opening(c, r)).decompose() if p.area() >= CORNER * r * r]


def thinnest(c, hi=3.0):
    """Largest w (0.005) with no thin piece: the region's thinnest feature, and where (u, v) it sits just below that."""
    lo = 0.02
    if thin_at(c, lo):
        return lo, None
    for _ in range(20):
        mid = (lo + hi) / 2
        lo, hi = (lo, mid) if thin_at(c, mid) else (mid, hi)
    bad = thin_at(c, hi)
    where = None
    if bad:
        P = np.vstack([np.asarray(q) for q in bad[0].to_polygons()])
        where = tuple(round(float(q), 2) for q in P.mean(0))
    return lo, where


def strips_cs(logo):
    """The body between the logo's islands and notches: a frame 3 wide round the logo's box, less the logo."""
    b = logo.bounds()
    rect = m3.CrossSection.square((b[2] - b[0] + 6, b[3] - b[1] + 6)).translate((b[0] - 3, b[1] - 3))
    return rect - logo


# ---- meshes ----------------------------------------------------------------------------------------------------------
def load(path, dz=0.0):
    t = trimesh.load(str(path), process=True)
    t.merge_vertices()
    v = np.asarray(t.vertices, np.float64) + [0, 0, dz]
    M = m3.Manifold(m3.Mesh(vert_properties=v.astype(np.float32), tri_verts=np.asarray(t.faces, np.uint32)))
    check(M.status() == m3.Error.NoError, f"{path.name}: {M.status()}")
    return M


def tm(M):
    mm = M.to_mesh()
    return trimesh.Trimesh(np.asarray(mm.vert_properties)[:, :3].astype(np.float64), np.asarray(mm.tri_verts), process=False)


def frame_mat(F):
    """3x4: logo frame (u, v, w) -> print frame."""
    C, n, xd, up = F
    return np.c_[xd, up, n, C]


class Housing:
    def __init__(self, key, name, mesh, F, rim_z, back):
        self.key, self.name, self.M, self.F, self.rim_z, self.back = key, name, mesh, F, rim_z, back

    def surface_pt(self, u, v):
        """The outer surface's point seen at (u, v) along -n (first hit from 20 outside)."""
        C, n, xd, up = self.F
        q = C + u * xd + v * up
        h = self.M.ray_cast(tuple(q + 20 * n), tuple(q - 20 * n))
        check(len(h) > 0, f"{self.key}: no surface at ({u}, {v})")
        return q + (20 - 40 * h[0].distance) * n

    def planes(self, z_bottom=None):
        """Cut planes (unit normal pointing into the coupon, point on the plane): the two sides vertical and square to the
        wall where it crosses u = +-hu at v 0 (its horizontal tangent there: the roly-poly's belly turns ~30 deg at +u,
        a plane square to n would meet it at a shallow angle), the top v = hv, the back, the bottom."""
        if "planes_" not in self.__dict__:
            C, n, xd, up = self.F
            hu, hv = BOX_W / 2 + MARGIN, BOX_H / 2 + MARGIN
            P = []
            for sg in (-1, 1):
                Q = self.surface_pt(sg * hu, 0.0)
                tg = self.surface_pt(sg * hu + 0.25, 0.0) - self.surface_pt(sg * hu - 0.25, 0.0)
                tg[2] = 0.0
                tg /= np.linalg.norm(tg)
                P.append(("side", -sg * tg, Q))
            P.append(("top", -up, C + hv * up))
            kind, a = self.back
            P.append(("back", n, C - a * n))
            self.planes_ = P
        P = list(self.planes_)
        if z_bottom is not None:
            P.append(("bottom", np.array([0.0, 0.0, 1.0]), np.array([0.0, 0.0, z_bottom])))
        return P

    def region_cut(self, M, z_bottom=None):
        for _, nrm, q in self.planes(z_bottom):
            M = M.trim_by_plane(tuple(map(float, nrm)), float(nrm @ q))
        if self.back[1] > 10:                     # far back plane: only the wall's piece (nothing loose behind it)
            M = sorted(M.decompose(), key=lambda p: -p.volume())[0]
        return M

    def prism(self, cs, depth_in):
        P = m3.Manifold.extrude(cs, OUT_W + depth_in).translate((0, 0, -depth_in))
        return P.transform(frame_mat(self.F))


def pebble_frame(M):
    """Logo frame on the pebble from smooth.py's numbers; the centre's t measured on the relief mesh (the relief dips to
    0 over the pocket). Checks the glow pocket's floor behind the logo in the mesh."""
    th = math.radians(PEB_TILT)
    c, sn = math.cos(th), math.sin(th)
    world = lambda x, t, s: np.array([x, t * c + s * sn, -t * sn + s * c])
    def hits(x, s):
        o, e = world(x, -5.0, s), world(x, 10.0, s)
        return [-5.0 + 15.0 * h.distance for h in M.ray_cast(tuple(o), tuple(e))]
    h0 = hits(0.0, PEB_ZC)
    check(len(h0) >= 2 and abs(h0[1] - PEB_FLOOR) < 0.01, f"pebble: no pocket floor at t {PEB_FLOOR:.3f} behind the logo centre: {h0}")
    for x in (-PEB_W / 2, PEB_W / 2):
        for s in (PEB_ZC - BOX_H / 2, PEB_ZC + BOX_H / 2):
            h = hits(x, s)
            check(len(h) >= 2 and abs(h[1] - PEB_FLOOR) < 0.01, f"pebble: the logo box corner ({x}, {s:.2f}) is off the pocket floor: {h}")
    t0 = h0[0]
    n = np.array([0.0, -c, sn])
    return (world(0.0, t0, PEB_ZC), n, np.array([1.0, 0.0, 0.0]), np.array([0.0, sn, c])), dict(t0=t0, floor=h0[1], c=c, sn=sn)


def frame_from_smooth():
    import smooth as sm
    m = sm.PebbleModel()
    w, zc = m.front_logo_wz()
    P = m.pocket()
    check(abs(w - PEB_W) < 1e-9 and abs(zc - PEB_ZC) < 1e-9 and abs(P["floor"] - PEB_FLOOR) < 1e-9 and abs(m.FRONT - PEB_FRONT) < 1e-9
          and abs(m.tilt - PEB_TILT) < 1e-9, f"pebble logo frame changed in smooth.py: w {w}, zc {zc}, floor {P['floor']}, FRONT {m.FRONT}")
    return zc, m.front_out_t(0.0, zc)


# ---- build -----------------------------------------------------------------------------------------------------------
def build_coupon(H, kind, cs, depth_in):
    prism = H.prism(cs, depth_in)
    full = H.region_cut(H.M)
    lg0 = full ^ prism
    zlow = float(np.asarray(lg0.to_mesh().vert_properties)[:, 2].min())
    zb = max(zlow - BOTTOM, H.rim_z)
    rim = zb == H.rim_z
    sl = H.region_cut(H.M, None if rim else zb)
    logo = sl ^ prism
    body = sl - prism
    return dict(slice=sl, logo=logo, body=body, prism=prism, z_bottom=zb, at_rim=rim, zlow=zlow)


def flush_check(H, logo, sl):
    """Logo part's outer faces against the housing's outer surface: for each vertex of a face facing out (n_face . n_local >
    0.5, within 0.3 of the outermost logo point along n), cast along -n through the whole housing from 1 mm out; the first
    hit's offset from the vertex. Also the body part's ring round the logo."""
    T = tm(logo)
    C, n = H.F[0], H.F[1]
    fn = T.face_normals
    w = (T.vertices - C) @ n
    out_f = np.where(fn @ n > 0.5)[0]
    vs = np.unique(T.faces[out_f].ravel())
    d = []
    for i in vs[:: max(1, len(vs) // 600)]:
        p = T.vertices[i]
        o, e = p + 1.0 * n, p - 1.0 * n
        hh = H.M.ray_cast(tuple(map(float, o)), tuple(map(float, e)))
        if hh:
            d.append(2.0 * hh[0].distance - 1.0)        # + = logo proud of the shell, - = sunk
    d = np.array(d)
    return d, len(vs)


def stats_mesh(M):
    T = tm(M)
    edges = T.edges_sorted
    _, cnt = np.unique(edges, axis=0, return_counts=True)
    return dict(tris=len(T.faces), watertight=bool(T.is_watertight), winding=bool(T.is_winding_consistent),
                bad_edges=int((cnt != 2).sum()), vol=float(M.volume()), pieces=len(M.decompose()), status=str(M.status()).split(".")[-1])


def overhang(M, H, zb):
    """Steepest downward-facing face (deg from vertical, faces > 1e-4 mm2), the bed face excepted: (on a cut plane, where;
    on the housing's own surface, where)."""
    T = tm(M)
    fz = T.face_normals[:, 2]
    ctr = T.triangles_center
    ang = np.degrees(np.arcsin(np.clip(-fz, -1, 1)))
    on_cut = np.zeros(len(ctr), bool)
    for kind, nrm, q in H.planes(zb):
        on_cut |= np.abs((ctr - q) @ nrm) < 1e-3
    ok = T.area_faces > 1e-4
    out = []
    for sel in (ok & on_cut & (ctr[:, 2] > zb + 1e-3), ok & ~on_cut):
        i = np.where(sel)[0][np.argmax(ang[sel])]
        out.append((float(ang[i]), tuple(round(float(c), 2) for c in ctr[i])))
    return out


def export(M, path):
    T = tm(M)
    T.export(str(path))
    return path


def main():
    OUT.mkdir(exist_ok=True)
    args = sys.argv[1:]
    if "--mini" in args:
        return plate_mini()
    import rolypoly as rp
    lines, rows = [], []
    # housings
    PM = load(PEB_STL)
    Fp, pinfo = pebble_frame(PM)
    if "--frame" in args:
        zc, t_srf = frame_from_smooth()
        lines.append(f"pebble frame re-derived from smooth.py: zc {zc:.6f}, outer t at the centre {t_srf:.4f} (mesh {pinfo['t0']:.4f})")
    th = math.radians(PEB_TILT)
    t_back = PEB_FRONT - BACK_TRIM
    peb = Housing("pebble", "pebble E relief N1", PM, Fp, 0.0, ("plane", t_back - pinfo["t0"]))
    RM = load(ROLY_STL, -rp.SEAM)
    p, n, xd, up = rp.logo_axes()
    Fr = (np.asarray(p, float) - [0, 0, rp.SEAM], np.asarray(n, float), np.asarray(xd, float), np.asarray(up, float))
    roly = Housing("rolypoly", "roly-poly r8 + keeper", RM, Fr, 0.0, ("plane", ROLY_BACK))
    for F in (Fp, Fr):
        check(abs(np.linalg.det(np.c_[F[2], F[3], F[1]]) - 1) < 1e-6, "logo frame not right-handed (u x v = n)")
    depth = {"pebble": PEB_FRONT + 1.0, "rolypoly": rp.WALL + 4.0}

    logos = {k: logo_cs(k) for k in KINDS}
    results = {}
    for H in (peb, roly):
        for k in KINDS:
            r = build_coupon(H, k, logos[k], depth[H.key])
            sl, lg, bd = r["slice"], r["logo"], r["body"]
            # exact complement
            ov = (bd ^ lg).volume()
            vsum = bd.volume() + lg.volume() - sl.volume()
            check(ov < 1e-3 and abs(vsum) < 1e-3, f"{H.key} {k}: overlap {ov}, sum {vsum}")
            sb, sg = stats_mesh(bd), stats_mesh(lg)
            check(sb["pieces"] == 1, f"{H.key} {k}: body in {sb['pieces']} pieces")
            for nm, s in (("body", sb), ("logo", sg)):
                check(s["watertight"] and s["winding"] and s["bad_edges"] == 0 and s["status"] == "NoError", f"{H.key} {k} {nm}: {s}")
            # flush
            d, nv = flush_check(H, lg, sl)
            # in-plane: logo as cut (silhouette along n) and the strips between
            inv = np.linalg.inv(np.r_[frame_mat(H.F), [[0, 0, 0, 1]]])[:3]
            sil = lg.transform(inv).project()
            tw_d, tw_d_at = thinnest(logos[k])
            st_d, st_d_at = thinnest(strips_cs(logos[k]))
            tw_m, _ = thinnest(sil)
            st_m, st_m_at = thinnest(strips_cs(sil))
            area_d, area_m = logos[k].area(), sil.area()
            # z bands (plate: bottom on the bed)
            zl = np.asarray(lg.to_mesh().vert_properties)[:, 2]
            zall = np.asarray(sl.to_mesh().vert_properties)[:, 2]
            zb = float(zall.min())
            oh = overhang(sl, H, zb)
            # footprint on the bed
            foot = sl.slice(zb + 0.1)
            fb = foot.bounds()
            foot_w = thinnest(foot, hi=8.0)[0]
            res = dict(H=H, k=k, r=r, sb=sb, sg=sg, ov=ov, vsum=vsum, flush=d, nflush=nv, tw=(tw_d, tw_m, tw_d_at),
                       st=(st_d, st_m, st_d_at, st_m_at), area=(area_d, area_m), band=(float(zl.min() - zb), float(zl.max() - zb)),
                       height=float(zall.max() - zb), oh=oh, foot=(foot.area(), fb, foot_w))
            results[(H.key, k)] = res
            for part, M in (("body", bd), ("logo", lg)):
                export(M, TP / f"logo-coupon-translucent-{H.key}-{k}-{part}.stl")
            print(f"{H.key:8s} {k:5s} body {sb['vol']:.1f} logo {sg['vol']:.2f} mm3, overlap {ov:.1e}, flush {np.abs(d).max():.4f}, "
                  f"logo thinnest {tw_m:.3f}, strips {st_m:.3f}, band {res['band'][0]:.2f}..{res['band'][1]:.2f}, h {res['height']:.2f}, "
                  f"overhang cut {oh[0][0]:.1f} / own {oh[1][0]:.1f} at {oh[1][1]}, foot {foot.area():.1f} mm2 / {foot_w:.2f} wide", flush=True)
    write_report(results, peb, roly, pinfo, lines)
    render(results)
    plate(results)


# ---- report / pictures / plate ---------------------------------------------------------------------------------------
def write_report(R, peb, roly, pinfo, extra):
    import rolypoly as rp
    L = ["TRANSLUCENT LOGO COUPONS (translucent_logo_coupons.py, 2026-11-30): AMS co-print test, X1E 0.4, plate " + PLATE,
         "[d] designed, [m] measured on the exported meshes. Print frame = the housing's own (pebble rim on the bed, 15 deg leaning "
         "face; roly-poly seam ring on the bed = body z - 22); each coupon keeps it, its bottom a flat cut on the bed.",
         f"sources      pebble {PEB_STL.relative_to(HERE)} (on plate _22); roly-poly {ROLY_STL.relative_to(HERE)} (= rolypoly-r8-body.stl "
         "on plate _22: same 148610 triangles, vertices within 3e-6 after the plate's centring; logo pocket closed)",
         f"logos        [d] 14 x {BOX_H:.2f} box, seen from outside as drawn: E+H = housing.letters_mm(14); Schleiferbock simple wheel / "
         "gear = images/schleiferbock-logo/schleiferbock-simple-*.svg (1 unit = 1 mm, y down -> v up, NOT mirrored), centred on "
         "their bounding box",
         f"frames       pebble [d] smooth.py PebbleModel: letters centred x 0, s {PEB_ZC:.4f} (front_logo_wz), axis n = -t = (0, -cos15, "
         f"sin15), u = x, v = up the face; [m] outer surface at the centre t {pinfo['t0']:.4f}, pocket floor behind it t {pinfo['floor']:.4f} "
         f"(design {PEB_FLOOR:.4f}), the 4 letter-box corners on the floor too",
         f"             roly-poly [d] rolypoly.logo_axes(): centre ({', '.join(f'{v:.3f}' for v in roly.F[0] + [0, 0, rp.SEAM])}) body frame, "
         f"n ({', '.join(f'{v:.4f}' for v in roly.F[1])}), u ({', '.join(f'{v:.4f}' for v in roly.F[2])})",
         f"geometry     [d] prism from {OUT_W} outside the tangent plane to {PEB_FRONT + 1:.3f} (pebble: through the {1.3}-{PEB_FLOOR:.2f} skin into "
         f"the glow pocket, which stays as the LEDs' room) / {rp.WALL + 4:.1f} (roly-poly: through the closed {rp.WALL} wall) behind it; "
         f"logo = slice & prism, body = slice - prism. Slice: |u| <= {BOX_W / 2 + MARGIN:.1f}, v <= {BOX_H / 2 + MARGIN:.2f} (planes in the "
         f"logo frame), bottom z = logo's lowest point - {BOTTOM} (the rim is lower on both), back: pebble t <= {PEB_FRONT - BACK_TRIM:.3f} "
         f"({BACK_TRIM} inside the flat inner face: leaves out the pocket stops' bottom corners at |x| 10..13; near the bottom the inner "
         f"face ramps towards the rim's thickening and is cut there too), roly-poly a plane {ROLY_BACK} behind + the biggest piece (a "
         f"loose sliver of the slot land at u -13, v > 8 dropped)",
         ""]
    L += extra
    hdr = f"{'coupon':18s} {'body/logo mm3 [m]':>18s} {'overlap':>8s} {'sum err':>8s} {'flush max|d| [m]':>16s} {'logo thin [d]/[m]':>17s} {'strip [d]/[m]':>14s} {'band on plate [m]':>17s} {'h':>6s} {'overhang':>8s} {'foot':>14s}"
    L.append(hdr)
    for (hk, k), r in R.items():
        d = r["flush"]
        L.append(f"{hk + ' ' + k:18s} {r['sb']['vol']:9.1f}/{r['sg']['vol']:7.2f} {r['ov']:8.0e} {r['vsum']:8.0e} {np.abs(d).max():10.1e} ({len(d):4d}) "
                 f"{r['tw'][0]:8.3f}/{r['tw'][1]:.3f} {r['st'][0]:7.3f}/{r['st'][1]:.3f} {r['band'][0]:8.2f}..{r['band'][1]:5.2f} {r['height']:6.2f} "
                 f"{r['oh'][0][0]:5.1f}/{r['oh'][1][0]:4.1f}d {r['foot'][0]:5.1f}mm2/{r['foot'][2]:.2f}")
    L += ["",
          "columns      every part closed (watertight, consistent winding, every edge in 2 faces, manifold3d NoError, 1 piece per body); "
          "overlap = vol(body & logo), sum err = vol(body) + vol(logo) - vol(slice) (mm3); flush = offset along n of the logo's outer "
          "vertices from the housing's own outer surface (ray along -n through the uncut housing; + proud, - sunk; vertices sampled); "
          "thin / strip = thinnest logo feature / body strip between the logo's islands and in its notches, in the tangent plane, "
          "[d] on the 2D design, [m] on the logo part's silhouette along n (a disc of that diameter reaches everywhere; corner "
          "slivers < 1.0 r^2 ignored: corners over ~50 deg); band = the logo's z range above the bed; h = coupon height; overhang = the steepest "
          "downward face of the coupon, deg from vertical (bed face excepted; limit 45); foot = bed contact area / its thinnest "
          "width",
          "overhangs    [m] cut / own: the steepest face on a cut plane (sides vertical, top facing up, back = the wall's lean) / "
          "on the housing's own surfaces in the coupon. Own: " + "; ".join(f"{hk} {k} {r['oh'][1][0]:.1f} deg at {r['oh'][1][1]}"
          for (hk, k), r in R.items() if k == "eh") + " (pebble: the glow pocket's top, a bridge in the housing too; roly-poly: "
          "its inner face). No new face steeper than the wall's own lean.",
          "where thin   " + "; ".join(f"{hk} {k}: logo at {r['tw'][2]}, strip at {r['st'][2]}" for (hk, k), r in R.items() if hk == "pebble"),
          ]
    sliced = OUT / "translucent-logo-slice.txt"           # slicer numbers, written by hand after slicing the plate
    if sliced.exists():
        L += ["", sliced.read_text().rstrip()]
    (OUT / "translucent-logo-coupons.txt").write_text("\n".join(L) + "\n")
    print("\n".join(L))


def render(R):
    import pyvista as pv
    pl = pv.Plotter(off_screen=True, window_size=(3 * 700, 2 * 560), shape=(2, 3))
    for i, (hk, k) in enumerate(R):
        r = R[(hk, k)]
        H = r["H"]
        pl.subplot(i // 3, i % 3)
        C, n, xd, up = H.F
        for part, col in (("body", "#2b2b2b"), ("logo", "#33d6ff")):
            T = tm(r["r"][part])
            pl.add_mesh(pv.wrap(T), color=col, smooth_shading=False, specular=0.2)
        pl.add_text(f"{hk} {k}: seen from outside along -n", font_size=11, color="black")
        pl.camera_position = [tuple(C + 120 * n), tuple(C), tuple(up)]
        pl.camera.parallel_projection = True
        pl.camera.parallel_scale = 12.5
        pl.set_background("#9aa7b5")
    pl.screenshot(str(OUT / "translucent-logo-coupons.png"))


def plate(R):
    """All six on one plate, two filaments (1 = black matte bodies, 2 = translucent logos): roly-poly row at the back, pebble
    row in front, in front of the template's prime tower (164.9, 214.9; ~35 wide), brims clear of its brim."""
    import pyvista as pv
    xs, ys = (50.0, 90.0, 130.0), {"rolypoly": 195.0, "pebble": 165.0}
    objs = []
    for (hk, k), r in R.items():
        stem = f"logo-coupon-translucent-{hk}-{k}"
        cfg = {"brim_type": "outer_only", "brim_width": "5"} if r["height"] / max(r["foot"][2], 1e-6) > 4 else {}
        r["brim"] = bool(cfg)
        objs.append([f"translucent logo {hk} {k}", [[f"{stem}-body.stl", 1, f"{hk} body"], [f"{stem}-logo.stl", 2, "logo (translucent)"]],
                     cfg, xs[KINDS.index(k)], ys[hk], False])
    env = dict(os.environ, PLATE_OUT=PLATE, PLATE_OBJECTS=json.dumps(objs), PLATE_FILAMENTS=json.dumps(filaments()))
    subprocess.run([sys.executable, str(HERE / "make_plate.py")], env=env, check=True)
    # top view
    pl = pv.Plotter(off_screen=True, window_size=(1100, 1100))
    pl.add_mesh(pv.Box(bounds=(0, 256, 0, 256, -1, 0)), color="#cfd3d6")
    pl.add_mesh(pv.Box(bounds=(164.864, 164.864 + 35, 214.915, 214.915 + 25, 0, 2)), color="#b04040", opacity=0.5)
    for (hk, k), r in R.items():
        x, y = xs[KINDS.index(k)], ys[hk]
        allv = np.vstack([np.asarray(r["r"][p].to_mesh().vert_properties)[:, :3] for p in ("body", "logo")])
        c = (allv.min(0) + allv.max(0)) / 2
        for part, cl in (("body", "#2b2b2b"), ("logo", "#33d6ff")):
            T = tm(r["r"][part])
            T.vertices = T.vertices - [c[0] - x, c[1] - y, allv[:, 2].min()]
            pl.add_mesh(pv.wrap(T), color=cl)
        pl.add_point_labels([[x, y - 13, 25]], [f"{hk} {k}"], font_size=12, shape_opacity=0.0, always_visible=True)
    pl.add_text(f"{PLATE} top view (bed 256; red: prime tower ~35 wide at 164.9, 214.9)", font_size=10, color="black")
    pl.view_xy()
    pl.camera.parallel_projection = True
    pl.screenshot(str(OUT / "translucent-logo-plate.png"))


def filaments():
    return [dict(settings_id="Bambu PLA Matte @BBL X1C", colour="#000000", **MATTE),
            dict(settings_id="Bambu PLA Translucent @BBL X1C", colour="#CFE8F2", **TRANSLUCENT)]


def plate_mini():
    """The small plate: MINI coupons from to-print (written by a full run), brims 5 as on _23, layer height MINI_LAYER."""
    objs = []
    for hk, k, x, y in MINI:
        stem = f"logo-coupon-translucent-{hk}-{k}"
        for part in ("body", "logo"):
            check((TP / f"{stem}-{part}.stl").exists(), f"{stem}-{part}.stl missing: run without --mini first")
        objs.append([f"translucent logo {hk} {k}", [[f"{stem}-body.stl", 1, f"{hk} body"], [f"{stem}-logo.stl", 2, "logo (translucent)"]],
                     {"brim_type": "outer_only", "brim_width": "5", "layer_height": MINI_LAYER}, x, y, False])
    env = dict(os.environ, PLATE_OUT=PLATE_MINI, PLATE_OBJECTS=json.dumps(objs), PLATE_FILAMENTS=json.dumps(filaments()))
    subprocess.run([sys.executable, str(HERE / "make_plate.py")], env=env, check=True)


# Bambu's filament presets (BambuStudio resources/profiles/BBL/filament, master 2026-11-30): what the resolved "Bambu PLA
# Matte / Translucent @BBL X1C" differ in from the template's resolved "Bambu PLA Basic @BBL X1C" (+ their ids / types);
# per filament, one value or one per extruder variant (Direct Drive Standard, High Flow) as in the template.
MATTE = dict(filament_id="GFA01", set={
    "filament_change_length": ["10"], "filament_density": ["1.32"], "filament_deretraction_speed": ["nil", "40"],
    "filament_flow_ratio": ["0.98", "0.985"], "filament_max_volumetric_speed": ["22", "29"], "filament_prime_volume": ["45"],
    "filament_retraction_speed": ["nil", "40"], "filament_scarf_height": ["5%"], "impact_strength_z": ["6.6"]})
TRANSLUCENT = dict(filament_id="GFA17", set={
    "filament_change_length": ["10"], "filament_density": ["1.22"], "filament_long_retractions_when_cut": ["nil", "nil"],
    "filament_max_volumetric_speed": ["12", "12"], "filament_prime_volume": ["45"], "filament_retract_before_wipe": ["0", "0"],
    "filament_retraction_distances_when_cut": ["nil", "nil"], "filament_retraction_length": ["nil", "nil"], "filament_scarf_gap": ["15%"],
    "filament_z_hop": ["nil", "nil"], "impact_strength_z": ["10.0"], "nozzle_temperature_range_low": ["200"],
    "slow_down_layer_time": ["8"], "textured_plate_temp_initial_layer": ["60"],
    "filament_start_gcode": ["; filament start gcode\n{if  (bed_temperature[current_extruder] >55)||(bed_temperature_initial_layer[current_extruder] >55)}M106 P3 S200\n{elsif(bed_temperature[current_extruder] >50)||(bed_temperature_initial_layer[current_extruder] >50)}M106 P3 S150\n{elsif(bed_temperature[current_extruder] >45)||(bed_temperature_initial_layer[current_extruder] >45)}M106 P3 S50\n{endif}\n\n{if activate_air_filtration[current_extruder] && support_air_filtration}\nM106 P3 S{during_print_exhaust_fan_speed_num[current_extruder]} \n{endif}"]})


if __name__ == "__main__":
    main()
