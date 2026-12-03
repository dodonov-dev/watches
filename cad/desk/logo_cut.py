#!/usr/bin/env python3
"""Cut-through E+H logo for dark bodies (user, 2026-12-03): the letters cut through the wall of the pebble E relief N1
shell and the roly-poly round 8 + keeper 3 body, one translucent insert per housing pressed in from inside. No AMS
change: the AMS co-print (plates _23/_24) gave ragged 0.72 strips on the face. The pocket (glow-through) versions stay
as they are; the roly-poly keeper body had its pocket closed, so its open-pocket version is written here too.

A mesh post-step (manifold3d) on the printed STLs, which are only read:
  hole      the letters (housing.letters_mm(14), seen from outside, not mirrored) extruded along the logo's axis n from
            1 mm outside through the wall (translucent_logo_coupons.py's frames and prism): body - prism
  pillars   breakaway posts inside the holes under the overhangs that start in mid-air when the wall prints standing
            (the cut coupons of 2026-11-17 failed there): the E's two arms (one-sided cantilevers 3.8 / 2.2 / 1.7) and
            the H's top notch (an island). Each post stands on the hole's floor, PIL_W wide, PIL_IN short of the outer
            face (its scar stays inside, under the insert), through to the inner face (the leaning overhang's first layer
            starts there; Astra, 2026-12-03), PIL_GAP below the overhang along v. Snap them out with
            tweezers before the insert goes in.
  insert    one piece, translucent: the two letters shrunk CLR (CLR_TOP more at their tops: the hole ceilings are
            bridges) from the outer surface (flush) back to a plate whose back is flat, square to n, PLATE_T behind the
            wall's deepest inner point over the plate, and whose front lies on the inner face (pebble: the glow pocket's
            flat floor, inside its outline; roly-poly: the curved inner wall). Pressed in from inside until the plate
            sits: the faces are then flush. Glue the plate.

  ~/.venvs/cad/bin/python cad/desk/logo_cut.py          (~2 min; xvfb-run -a for the views)
Writes to-print/{pebble-E-shell-relief-N1-mag3-logo-cut (cut from the 3 x 1 magnet shell, pebble_mag3.py), pebble-E-logo-insert, rolypoly-r8-body-logo-cut,
rolypoly-r8-body-pocket, rolypoly-r8-logo-insert}.stl (bodies in their source frame, inserts plate down), the plates
_27 (pebble shell + fork, from _18), _28 (roly-poly body, from _25), _29 (both inserts, translucent), out-logo-cut/.
"""
import sys, os, re, math, json, pathlib, subprocess, zipfile
import numpy as np
import manifold3d as m3

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import housing as hw
import translucent_logo_coupons as tlc
from translucent_logo_coupons import check, load, tm, frame_mat

TP = HERE / "to-print"
OUT = HERE / "out-logo-cut"
KEEP = HERE / "out-rolypoly" / "keeper"

CLR, CLR_TOP = 0.10, 0.20              # insert letters to hole, per side; + this at their tops (ceilings are bridges)
PLATE_M = 1.0                          # plate beyond the letters' box, all round (= the pebble's STENCIL_MARGIN)
PLATE_R = 1.0                          # plate corner radius before CLR (= STENCIL_R)
PLATE_T = 0.6                          # plate thickness
PIL_W, PIL_IN, PIL_GAP = 0.6, 0.3, 0.12  # post width (u), short of the OUTER face (its scar stays inside), gap under the
                                         # overhang (v). Through to the inner face: the overhangs lean (pebble 15 deg, roly
                                         # ~8 deg), their lowest edge, where the first layer starts, is at the inner face
PIL_ROOT = 0.1                         # post this far down into the hole's floor (fused)
# posts (letters_mm(14) frame, u right / v up from outside): name, u range, overhang (ceiling) v, floor v
PILLARS = (("E lower arm tip", (-4.05, -3.45), -2.010, -4.415),
           ("E upper arm, left tip", (-4.06, -3.46), 1.202, -1.185),
           ("E upper arm, right tip", (-0.25, 0.35), 1.192, -1.195),
           ("H top notch (island)", (3.43, 4.03), 1.178, -1.195))
SEG = 64

PEB_SRC = TP / "pebble-E-shell-relief-N1-mag3.stl"      # 3 x 1 magnets (pebble_mag3.py)
PEB_3MF_SRC = TP / "pebble-E-shell-relief-N1.stl"      # the shell inside _18's project
ROLY_SRC = KEEP / "body.stl"
PEB_PLATE_SRC, PEB_PLATE = TP / "_18_plate_pebble_E_N1_fork.3mf", "_27_plate_pebble_E_N1_mag3_logo_cut.3mf"
ROLY_PLATE_SRC, ROLY_PLATE = TP / "_25_plate_roly_poly_r8_keeper3_body.3mf", "_28_plate_roly_poly_r8_keeper3_body_logo_cut.3mf"
INS_PLATE = "_29_plate_logo_inserts.3mf"


# ---- 2D -------------------------------------------------------------------------------------------------------------
def letters_cs():
    return m3.CrossSection([np.asarray(p, float) for p in hw.letters_mm(tlc.BOX_W)], m3.FillRule.NonZero)


def insert_cs(cs):
    """Shrunk CLR all round, CLR_TOP more where an edge faces up (the shape and itself moved down CLR_TOP, intersected)."""
    s = cs.offset(-CLR, m3.JoinType.Miter, 2.0, SEG)
    return s ^ s.translate((0.0, -CLR_TOP))


def rrect(w, h, r):
    return m3.CrossSection.square((w - 2 * r, h - 2 * r), True).offset(r, m3.JoinType.Round, 2.0, SEG)


def check_pillars(cs):
    """Each post: a horizontal letters edge at its ceiling v and at its floor v spanning its u range, the hole below the
    ceiling and above the floor (inside the letters), body above the ceiling and below the floor."""
    edges = [(np.asarray(p)[i], np.asarray(p)[(i + 1) % len(p)]) for p in hw.letters_mm(tlc.BOX_W) for i in range(len(p))]
    for name, (u0, u1), vc, vf in PILLARS:
        for v in (vc, vf):
            ok = any(abs(a[1] - v) < 2e-3 and abs(b[1] - v) < 2e-3 and min(a[0], b[0]) <= u0 and max(a[0], b[0]) >= u1 for a, b in edges)
            check(ok, f"post {name}: no letters edge at v {v} over u {u0}..{u1}")
        um = (u0 + u1) / 2
        inside = lambda u, v: (cs ^ m3.CrossSection.square((0.02, 0.02), True).translate((u, v))).area() > 3.9e-4
        check(inside(um, vc - 0.05) and inside(um, vf + 0.05) and not inside(um, vc + 0.05) and not inside(um, vf - 0.05),
              f"post {name}: not a ceiling over a floor in the hole")


# ---- 3D helpers ----------------------------------------------------------------------------------------------------
def frame_box(F, u, v, w):
    """Box in the logo frame (u, v, w ranges; w along n, 0 at the tangent plane) -> print frame."""
    B = m3.Manifold.cube((u[1] - u[0], v[1] - v[0], w[1] - w[0])).translate((u[0], v[0], w[0]))
    return B.transform(frame_mat(F))


def frame_extrude(F, cs, w0, w1):
    return m3.Manifold.extrude(cs, w1 - w0).translate((0, 0, w0)).transform(frame_mat(F))


def to_frame(F, M):
    inv = np.linalg.inv(np.r_[frame_mat(F), [[0, 0, 0, 1]]])[:3]
    return M.transform(inv)


def wbounds(F, M):
    V = np.asarray(to_frame(F, M).to_mesh().vert_properties)[:, :3]
    return V.min(0), V.max(0)


def hits_w(M, F, u, v):
    """w of every crossing of M along -n through (u, v), from 20 outside."""
    C, n, xd, up = F
    q = C + u * xd + v * up
    return [20.0 - 40.0 * h.distance for h in M.ray_cast(tuple(q + 20 * n), tuple(q - 20 * n))]


def shift(M, d):
    return M.translate(tuple(float(x) for x in d))


# ---- build ---------------------------------------------------------------------------------------------------------
def build(key, M, F, depth_in, plate_cs, src_name):
    C, n, xd, up = F
    cs = letters_cs()
    prism = frame_extrude(F, cs, -depth_in, tlc.OUT_W)
    removed = M ^ prism
    body = M - prism
    # the hole only takes the wall (two pieces, one a letter, nothing behind the wall)
    pcs = removed.decompose()
    check(len(pcs) == 2, f"{key}: the letters cut {len(pcs)} pieces of the wall (want 2)")
    lo, hi = wbounds(F, removed)
    # the wall over the plate's footprint: outer (first hit) and inner (second) w on a grid
    b = plate_cs.bounds()
    grid = [(u, v) for u in np.linspace(b[0] + 0.05, b[2] - 0.05, 41) for v in np.linspace(b[1] + 0.05, b[3] - 0.05, 27)
            if (plate_cs ^ m3.CrossSection.square((0.02, 0.02), True).translate((u, v))).area() > 3.9e-4]
    W = np.array([hits_w(M, F, u, v)[:2] for u, v in grid])
    w_out, w_in = W[:, 0], W[:, 1]
    d_plate = float(-w_in.min())                          # the plate's front face: the deepest inner point
    check(lo[2] > -d_plate - 1e-3, f"{key}: the hole cut deeper than the wall ({lo[2]:.3f} vs {-d_plate:.3f})")
    check(w_out.min() > w_in.max() + 0.5, f"{key}: outer and inner surface overlap in depth over the logo")

    # posts
    posts, post_info = [], []
    core = M ^ shift(M, -PIL_IN * n)                                 # the wall, PIL_IN short of the outer face along n
    for name, (u0, u1), vc, vf in PILLARS:
        hole = removed + shift(removed, -PIL_ROOT * up)              # + PIL_ROOT down into the floor: fused, not touching
        col = frame_box(F, (u0, u1), (vf - 0.5, vc + 0.5), (-depth_in, tlc.OUT_W)) ^ hole ^ core
        for dn in (-0.15, 0.0, 0.15):                                # PIL_GAP under the overhang (along v), also where the
            col = col - shift(body, -PIL_GAP * up + dn * n)          # inner face curves away under it (no edge contact)
        pc = col.decompose()
        check(len(pc) == 1, f"{key} post {name}: {len(pc)} pieces")
        lo_, hi_ = wbounds(F, col)
        posts.append(col)
        post_info.append((name, col.volume(), hi_[1] - lo_[1], hi_[2] - lo_[2]))
    body_out = body
    for p in posts:
        body_out = body_out + p
    check(len(body_out.decompose()) == 1, f"{key}: body in {len(body_out.decompose())} pieces")
    check(body_out.genus() == body.genus(), f"{key}: a post adds a handle (genus {body.genus()} -> {body_out.genus()})")
    for p, (name, *_r) in zip(posts, post_info):                    # rooted in the floor, free under the overhang
        check((p ^ body).volume() > 1e-3, f"{key} post {name}: not rooted in its floor")   # the gap: by construction

    # insert: letters from the outer surface to the plate, then the plate
    ics = insert_cs(cs)
    fill = M + frame_box(F, (b[0] - 1, b[2] + 1), (b[1] - 1, b[3] + 1), (-d_plate - 1e-3, float(w_in.max()) + 0.02))
    letters = frame_extrude(F, ics, -d_plate - 1e-3, tlc.OUT_W) ^ fill
    # the plate: flat back PLATE_T behind the deepest inner point, its front on the inner face (roly-poly: it follows
    # the wall's curve, a full-area stop and glue face; pebble: the flat pocket floor)
    pcs_ins = plate_cs.offset(-CLR, m3.JoinType.Round, 2.0, SEG)
    pcs_ins = pcs_ins ^ pcs_ins.translate((0.0, -CLR_TOP))           # + CLR_TOP at the top (the pocket's top is a bridge)
    plate = frame_extrude(F, pcs_ins, -d_plate - PLATE_T, float(w_in.max()) + 0.02) - M
    ins = letters + plate
    check(len(ins.decompose()) == 1, f"{key}: insert in {len(ins.decompose())} pieces")
    st = ins.status()
    check(st == m3.Error.NoError, f"{key}: insert {st}")
    # fit: nothing of the insert in the body; the letters CLR clear of the hole's sides
    check((ins ^ body).volume() < 1e-6, f"{key}: insert in the body ({(ins ^ body).volume():.2e} mm3)")
    gap_body = ins.min_gap(body, 1.0)
    gap_letters = letters.min_gap(body, 1.0)
    check(gap_letters > CLR - 0.005, f"{key}: letters {gap_letters:.3f} from the hole (CLR {CLR})")
    # flush: the insert's face against the housing's outer surface along n
    fl = []
    for u, v in grid:
        if (ics ^ m3.CrossSection.square((0.02, 0.02), True).translate((u, v))).area() > 3.9e-4:
            hi_ins = hits_w(ins, F, u, v)
            fl.append(hi_ins[0] - hits_w(M, F, u, v)[0])
    fl = np.array(fl)
    check(len(fl) > 50 and np.abs(fl).max() < 2e-3, f"{key}: insert face not flush with the outer surface: {np.abs(fl).max() if len(fl) else None}")
    plate_gap = plate.min_gap(body, 2.0)
    check(plate_gap < 1e-4, f"{key}: the plate does not reach the wall ({plate_gap:.3f})")
    # the plate's contact: its front pushed 0.01 along n into the wall, the overlap / 0.01 = the bearing area
    contact = (shift(plate, 0.01 * n) ^ body).volume() / 0.01
    ring = (pcs_ins - cs).area()                                     # the plate less the holes
    check(contact > 0.85 * ring, f"{key}: the plate bears on {contact:.1f} of {ring:.1f} mm2 round the letters")

    info = dict(key=key, src=src_name, n_removed=len(pcs), removed=removed.volume(), wall=(-hi[2], -lo[2]),
                w_out=(w_out.min(), w_out.max()), w_in=(w_in.min(), w_in.max()), d_plate=d_plate,
                posts=post_info, ins_vol=ins.volume(), letters_len=(float(-w_in.max() + w_out.min()), d_plate + w_out.max()),
                flush=float(np.abs(fl).max()), n_flush=len(fl), gap_body=gap_body, gap_letters=gap_letters, plate_gap=plate_gap,
                contact=contact, plate_area=ring)
    return dict(body=body_out, cut=body, posts=posts, ins=ins, letters=letters, plate=plate, prism=prism, F=F, info=info,
                ics=ics, cs=cs)


def insert_print(F, ins):
    """The insert as printed: plate down (n -> +z, u -> x), on z 0, centred on x, y."""
    C, n, xd, up = F
    R = np.vstack([xd, np.cross(n, xd), n])                          # rows: new x, y, z
    check(abs(np.linalg.det(R) - 1) < 1e-9, "insert print turn not a rotation")
    T = np.c_[R, -R @ C]
    P = ins.transform(T)
    V = np.asarray(P.to_mesh().vert_properties)[:, :3]
    c = (V.min(0) + V.max(0)) / 2
    return P.translate((-float(c[0]), -float(c[1]), -float(V[:, 2].min())))


def overhangs_up(M, F):
    """Steepest downward face of M in print frame (deg from vertical, bed face excepted)."""
    T = tm(M)
    nz = T.face_normals[:, 2]
    zc = T.triangles_center[:, 2]
    sel = (nz < -1e-6) & (zc > 0.05)
    return float(np.degrees(np.arcsin(-nz[sel])).max()) if sel.any() else 0.0


# ---- dummies (room behind the logo) ---------------------------------------------------------------------------------
def room(key, ins, F):
    """Smallest gap from the insert to the parts that sit behind the logo (their STLs in the body's frame)."""
    files = {"pebble": [HERE / "out-smooth" / "pebble" / f for f in ("dummy-board.stl", "dummy-glass.stl", "dummy-fork.stl")],
             "rolypoly": [KEEP / f for f in ("dummy-board.stl", "dummy-cell.stl", "dummy-glass.stl", "fork.stl")]}[key]
    out = []
    for f in files:
        if f.exists():
            D = load(f)
            out.append((f.name, ins.min_gap(D, 30.0)))
    return out


# ---- 3MF mesh swap (settings, item transforms, enforcer parts and seam paint kept) -----------------------------------
def swap_mesh(src3mf, out3mf, obj_file, old_stl, src_name, new_M, name):
    """Replace the first <object>'s mesh in obj_file of src3mf by new_M (same frame as old_stl). The 3MF holds the STL's
    points less their bounding-box centre; triangles that match an old one (same three points) keep its attributes
    (paint_seam)."""
    import trimesh
    z = zipfile.ZipFile(src3mf)
    xml = z.read(obj_file).decode()
    i0, i1 = xml.index("<mesh>"), xml.index("</mesh>") + len("</mesh>")
    mesh = xml[i0:i1]
    Vo = np.array(re.findall(r'<vertex x="([^"]+)" y="([^"]+)" z="([^"]+)"', mesh), float)
    tri = re.findall(r'<triangle v1="(\d+)" v2="(\d+)" v3="(\d+)"([^/]*)/>', mesh)
    old = trimesh.load(str(old_stl), process=True)
    cen = (old.vertices.min(0) + old.vertices.max(0)) / 2
    from scipy.spatial import cKDTree
    d_o = cKDTree(np.asarray(old.vertices) - cen).query(Vo)[0]
    d_s = cKDTree(Vo).query(np.asarray(old.vertices) - cen)[0]
    check(d_o.max() < 1e-4 and d_s.max() < 1e-4,
          f"{src3mf.name}: its mesh is not {old_stl.name} less its centre ({len(Vo)} / {len(old.vertices)} points, "
          f"off by up to {max(d_o.max(), d_s.max()):.2e})")
    T = tm(new_M)
    Vn = np.asarray(T.vertices) - cen
    check(np.allclose(Vn.min(0), Vo.min(0), atol=1e-4) and np.allclose(Vn.max(0), Vo.max(0), atol=1e-4), "the new mesh's box moved")
    d, near = cKDTree(Vo).query(Vn)
    near = np.where(d < 1e-4, near, -1 - np.arange(len(Vn)))          # unmatched: a key no old triangle has
    attrs = {}
    for a, b_, c, extra in tri:
        if extra.strip():
            attrs[tuple(sorted((int(a), int(b_), int(c))))] = extra.strip()
    F = np.asarray(T.faces)
    kept = 0
    lines = []
    for f in F:
        ex = attrs.get(tuple(sorted(int(x) for x in near[f])), "")
        kept += bool(ex)
        lines.append(f'     <triangle v1="{f[0]}" v2="{f[1]}" v3="{f[2]}"' + (f" {ex}" if ex else "") + "/>")
    new_mesh = ("<mesh>\n    <vertices>\n" + "\n".join(f'     <vertex x="{a:.6f}" y="{b_:.6f}" z="{c:.6f}"/>' for a, b_, c in Vn)
                + "\n    </vertices>\n    <triangles>\n" + "\n".join(lines) + "\n    </triangles>\n   </mesh>")
    xml2 = xml[:i0] + new_mesh + xml[i1:]
    cfg = z.read("Metadata/model_settings.config").decode()
    # the object holding the body (its normal part's source_file): its face_count by the body's change, that part's
    # source_file renamed; the other parts (the support enforcer) untouched
    objs = [(m.start(), m.end(), m.group(0)) for m in re.finditer(r'<object id="\d+">.*?</object>', cfg, re.S)]
    hit = [o for o in objs if re.search(r'<part id="\d+" subtype="normal_part"[^>]*>(?:(?!</part>).)*key="source_file" value="'
                                         + re.escape(src_name) + '"', o[2], re.S)]
    check(len(hit) == 1, f"{src3mf.name}: {len(hit)} objects with a normal part from {src_name}")
    a0, a1, ob = hit[0]
    fc = int(re.search(r'face_count="(\d+)"', ob).group(1))
    ob2 = re.sub(r'face_count="\d+"', f'face_count="{fc - len(tri) + len(F)}"', ob, count=1)
    pm = re.search(r'<part id="\d+" subtype="normal_part"[^>]*>(?:(?!</part>).)*key="source_file" value="' + re.escape(src_name)
                   + r'"(?:(?!</part>).)*</part>', ob2, re.S)
    part = pm.group(0).replace(f'key="source_file" value="{src_name}"', f'key="source_file" value="{name}"')
    part = re.sub(r'(<mesh_stat face_count=")(\d+)"', lambda m_: f'{m_.group(1)}{int(m_.group(2)) - len(tri) + len(F)}"', part)
    ob2 = ob2[:pm.start()] + part + ob2[pm.end():]
    cfg = cfg[:a0] + ob2 + cfg[a1:]
    skip = {n_ for n_ in z.namelist() if n_.endswith(".png") or n_.endswith(".gcode") or n_.endswith(".md5")}
    with zipfile.ZipFile(out3mf, "w", zipfile.ZIP_DEFLATED) as zo:
        for n_ in z.namelist():
            if n_ in skip:
                continue
            if n_ == obj_file:
                zo.writestr(n_, xml2)
            elif n_ == "Metadata/model_settings.config":
                zo.writestr(n_, cfg)
            else:
                zo.writestr(n_, z.read(n_))
    return dict(painted_old=len(attrs), painted_new=kept, faces=len(F))


def first_object_file(src3mf, source_file):
    """The object model file whose first object carries source_file (model_settings: part source_file -> object id)."""
    z = zipfile.ZipFile(src3mf)
    model = z.read("3D/3dmodel.model").decode()
    cfg = z.read("Metadata/model_settings.config").decode()
    for oid, body in re.findall(r'<object id="(\d+)">(.*?)</object>', cfg, re.S):
        if f'value="{source_file}"' in body:
            comp = re.search(rf'<object id="{oid}"[^>]*>\s*<components>\s*<component p:path="/([^"]+)"', model)
            return comp.group(1)
    raise SystemExit(f"CHECK FAILED: {source_file} not in {src3mf.name}")


# ---- views ---------------------------------------------------------------------------------------------------------
def render(R):
    """Per housing: from outside as printed (posts orange), with the insert in place (posts out), and sections across
    the H's notch post (u 3.73) as printed and as assembled; the outside to the right."""
    import pyvista as pv
    pl = pv.Plotter(off_screen=True, window_size=(4 * 520, 2 * 470), shape=(2, 4))
    for row, (key, r) in enumerate(R.items()):
        C, n, xd, up = r["F"]
        posts = r["posts"][0]
        for q in r["posts"][1:]:
            posts = posts + q
        r["posts_m"] = posts
        views = (("as printed, from outside (posts orange)", [("cut", "#2b2b2b"), ("posts_m", "#ff8c1a")], False),
                 ("insert in place, from outside", [("cut", "#2b2b2b"), ("ins", "#33d6ff")], False),
                 ("section at the H notch post, as printed", [("cut", "#2b2b2b"), ("posts_m", "#ff8c1a")], True),
                 ("section at the H notch post, assembled", [("cut", "#2b2b2b"), ("ins", "#33d6ff")], True))
        for col, (title, parts, sec) in enumerate(views):
            pl.subplot(row, col)
            o = C + 3.73 * xd
            for p, c in parts:
                m = pv.wrap(tm(r[p]))
                if sec:
                    m = m.clip(normal=tuple(-xd), origin=tuple(o))
                pl.add_mesh(m, color=c, smooth_shading=False, specular=0.2)
            if sec:
                pl.camera_position = [tuple(o - 60 * xd), tuple(C - 1.5 * n), tuple(up)]
                pl.camera.parallel_scale = 6.0
            else:
                pl.camera_position = [tuple(C + 120 * n), tuple(C), tuple(up)]
                pl.camera.parallel_scale = 8.0
            pl.camera.parallel_projection = True
            pl.add_text(f"{key}: {title}", font_size=10, color="black")
            pl.set_background("#9aa7b5")
    pl.screenshot(str(OUT / "logo-cut-views.png"))


# ---- main ----------------------------------------------------------------------------------------------------------
def main():
    import rolypoly as rp
    OUT.mkdir(exist_ok=True)
    cs = letters_cs()
    check_pillars(cs)
    box_cs = rrect(tlc.BOX_W + 2 * PLATE_M, tlc.BOX_H + 2 * PLATE_M, PLATE_R)
    # pebble: its plate is the glow pocket's floor outline (letters' box + STENCIL_MARGIN, STENCIL_R), less CLR
    import smooth as sm
    check(abs(sm.STENCIL_MARGIN - PLATE_M) < 1e-9 and abs(sm.STENCIL_R - PLATE_R) < 1e-9, "pebble pocket outline changed in smooth.py")
    PM = load(PEB_SRC)
    Fp, pinfo = tlc.pebble_frame(PM)
    RM = load(ROLY_SRC)
    p, n, xd, up = rp.logo_axes()
    Fr = tuple(np.asarray(a, float) for a in (p, n, xd, up))
    R = {}
    R["pebble"] = build("pebble", PM, Fp, tlc.PEB_FRONT + 1.0, box_cs, PEB_SRC.name)
    R["rolypoly"] = build("rolypoly", RM, Fr, rp.WALL + 4.0, box_cs, ROLY_SRC.name)
    # pebble: the plate lies on the glow pocket's floor
    check(abs(R["pebble"]["info"]["d_plate"] - (tlc.PEB_FLOOR - pinfo["t0"])) < 0.01,
          f"pebble: plate at {R['pebble']['info']['d_plate']:.3f}, the pocket floor at {tlc.PEB_FLOOR - pinfo['t0']:.3f}")

    # roly-poly: the open-pocket body (round 8's pocket, the keeper's fill taken out again)
    pocket = load(KEEP / "logo-pocket.stl")
    body_pocket = RM - pocket
    dv_pocket = RM.volume() - body_pocket.volume()
    check(len(body_pocket.decompose()) == 1 and dv_pocket > 100.0, f"roly-poly pocket body: {dv_pocket:.1f} mm3 out")
    skin = hits_w(body_pocket, Fr, 0.0, 0.0)
    check(abs((skin[0] - skin[1]) - rp.LOGO_SKIN) < 0.05, f"roly-poly pocket skin at the centre {skin[0] - skin[1]:.3f}")

    files = {"pebble": ("pebble-E-shell-relief-N1-mag3-logo-cut.stl", "pebble-E-logo-insert.stl"),
             "rolypoly": ("rolypoly-r8-body-logo-cut.stl", "rolypoly-r8-logo-insert.stl")}
    for key, r in R.items():
        tlc.export(r["body"], TP / files[key][0])
        r["ins_print"] = insert_print(r["F"], r["ins"])
        tlc.export(r["ins_print"], TP / files[key][1])
        tlc.export(r["ins"], OUT / files[key][1].replace(".stl", "-in-place.stl"))
        r["room"] = room(key, r["ins"], r["F"])
        r["oh_ins"] = overhangs_up(r["ins_print"], None)
    tlc.export(body_pocket, TP / "rolypoly-r8-body-pocket.stl")

    # plates: the bodies swapped into their last projects; the inserts on their own (translucent)
    sw = {}
    f18 = first_object_file(PEB_PLATE_SRC, PEB_3MF_SRC.name)
    sw["pebble"] = swap_mesh(PEB_PLATE_SRC, TP / PEB_PLATE, f18, PEB_3MF_SRC, PEB_3MF_SRC.name, R["pebble"]["body"], files["pebble"][0])
    f25 = first_object_file(ROLY_PLATE_SRC, "rolypoly-r8-body.stl")
    sw["rolypoly"] = swap_mesh(ROLY_PLATE_SRC, TP / ROLY_PLATE, f25, ROLY_SRC, "rolypoly-r8-body.stl", R["rolypoly"]["body"], files["rolypoly"][0])
    for k, s in sw.items():
        # a few slivers re-meshed by the boolean lose theirs (pebble: 10 at the rim, z 0..2.5, far from the logo)
        check(s["painted_new"] >= 0.99 * s["painted_old"], f"{k}: seam paint {s['painted_old']} -> {s['painted_new']} triangles")
    objs = [["pebble E logo insert (plate down)", files["pebble"][1], {}, 110.0, 128.0, False],
            ["roly-poly logo insert (plate down)", files["rolypoly"][1], {}, 146.0, 128.0, False]]
    env = dict(os.environ, PLATE_OUT=INS_PLATE, PLATE_OBJECTS=json.dumps(objs),
               PLATE_FILAMENTS=json.dumps([dict(settings_id="Bambu PLA Translucent @BBL X1C", colour="#CFE8F2", **tlc.TRANSLUCENT)]))
    subprocess.run([sys.executable, str(HERE / "make_plate.py")], env=env, check=True)

    report(R, sw, dv_pocket, skin)
    if "--no-views" not in sys.argv:
        render(R)


def report(R, sw, dv_pocket, skin):
    L = ["LOGO CUT (logo_cut.py, 2026-12-03): E+H cut through the wall of dark bodies, one translucent insert pressed in from inside",
         f"insert: letters less {CLR} a side (+{CLR_TOP} at their tops), plate {PLATE_T} thick = letters' box + {PLATE_M} (R {PLATE_R}) less {CLR} (+{CLR_TOP} at its top); "
         f"posts {PIL_W} wide, {PIL_IN} short of the outer face, through to the inner, {PIL_GAP} under the overhang (v)",
         "[m] measured on the meshes; w along the logo's axis n (0 = the tangent plane at the logo's centre, - = inward)", ""]
    for key, r in R.items():
        i = r["info"]
        L.append(f"{key}  ({i['src']})")
        L.append(f"  hole        {i['n_removed']} pieces of wall taken, {i['removed']:.1f} mm3; wall at the letters w {-i['wall'][0]:.3f}..{-i['wall'][1]:.3f}")
        L.append(f"  wall        over the plate: outer w {i['w_out'][0]:.3f}..{i['w_out'][1]:.3f}, inner w {i['w_in'][0]:.3f}..{i['w_in'][1]:.3f}; plate: back flat at w {-i['d_plate'] - PLATE_T:.3f}, front on the inner face")
        for name, vol, hv, hw_ in i["posts"]:
            L.append(f"  post        {name:24s} {vol:5.2f} mm3, {hv:.2f} tall (v), {hw_:.2f} deep (w)")
        L.append(f"  insert      {i['ins_vol']:.1f} mm3 ({i['ins_vol'] * 1.22e-3:.2f} g); letters {i['letters_len'][0]:.2f}..{i['letters_len'][1]:.2f} long; "
                 f"face flush within {i['flush']:.1e} ({i['n_flush']} rays); the plate bears on {i['contact']:.0f} of the {i['plate_area']:.0f} mm2 round the letters")
        L.append(f"  fit         letters to the hole's sides {i['gap_letters']:.3f} (CLR {CLR}); insert to the body {i['gap_body']:.3f}; "
                 f"printed plate down: steepest overhang {r['oh_ins']:.1f} deg")
        L.append("  room        " + ", ".join(f"{a} {b:.2f}" for a, b in r["room"]) + "  (smallest gap from the seated insert)")
        L.append(f"  plate       {sw[key]['faces']} faces, seam paint kept on {sw[key]['painted_new']} of {sw[key]['painted_old']} triangles")
        L.append("")
    L.append(f"roly-poly pocket body (glow-through, light bodies): keeper body - round 8's pocket = -{dv_pocket:.1f} mm3; skin at the logo's centre "
             f"{skin[0] - skin[1]:.3f}  -> to-print/rolypoly-r8-body-pocket.stl (no plate)")
    (OUT / "report.txt").write_text("\n".join(L) + "\n")
    print("\n".join(L))


if __name__ == "__main__":
    main()
