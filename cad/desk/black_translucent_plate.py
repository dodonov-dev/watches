#!/usr/bin/env python3
"""Plate _36: every housing in black + translucent E+H (AMS: filament 1 black matte, 2 translucent, as _34):
  small pebble (AMOLED)   plate _34's objects as they are: body + logo, lid, the light version's stencil
  big pebble E N1         pebble-E-shell-relief-N1-mag3.stl (3 x 1 magnets, pebble_mag3.py) with the letters through its 1.3 skin into the glow pocket (the
                          coupons' frame, translucent_logo_coupons.pebble_frame), _18's settings and painted seam; its lid
                          (pebble-E-lid-mag3.stl, 3 x 1)
  roly-poly r8 keeper 3   out-rolypoly/keeper/body.stl with the letters through its closed wall (rolypoly.logo_axes);
                          _25's per-object settings and support enforcer (taken from the 3mf, same mesh: checked)
The logo prism is the coupons' (letters 14 wide); body = shell - prism, logo = shell & prism (exact complement). Its
depth stops just past the wall (pebble: 0.3 into the pocket; roly-poly: 1.0 behind the wall); a deeper prism must take
nothing more (checked), so no rib or stop behind the logo turns translucent.
    [PARTS=RBbSlt] [LAYER=0.12] [PLATE_OUT=name.3mf] ~/.venvs/cad/bin/python cad/desk/black_translucent_plate.py   (see GROUP)
Writes to-print/{pebble-E-N1-mag3,rolypoly-r8}-{black-body,translucent-logo}.stl, rolypoly-r8-body-enforcer.stl and
to-print/_36_plate_all_black_translucent.3mf."""
import json, os, re, subprocess, sys, zipfile, pathlib
import numpy as np
import manifold3d as m3
import trimesh

HERE = pathlib.Path(__file__).resolve().parent
TP = HERE / "to-print"
sys.path.insert(0, str(HERE))
import translucent_logo_coupons as tlc
import rolypoly as rp
import smooth as sm

PLATE = "_36_plate_all_black_translucent.3mf"
ROLY_PLATE = TP / "_25_plate_roly_poly_r8_keeper3_body.3mf"


def split(name, M, H, depth, deeper):
    cs = tlc.logo_cs("eh")
    P, P2 = H.prism(cs, depth), H.prism(cs, deeper)
    logo, body = M ^ P, M - P
    extra = (M ^ P2).volume() - logo.volume()
    tlc.check(abs(extra) < 1e-3, f"{name}: a deeper prism takes {extra:.4f} mm3 more (something behind the wall)")
    tlc.check((body ^ logo).volume() < 1e-3 and abs(body.volume() + logo.volume() - M.volume()) < 1e-3, f"{name}: not a complement")
    sb, sg = tlc.stats_mesh(body), tlc.stats_mesh(logo)
    tlc.check(sb["pieces"] == 1, f"{name}: body in {sb['pieces']} pieces")
    for nm, s in (("body", sb), ("logo", sg)):
        tlc.check(s["watertight"] and s["winding"] and s["bad_edges"] == 0, f"{name} {nm}: {s}")
    d, _ = tlc.flush_check(H, logo, M)
    print(f"{name}: logo {sg['vol']:.1f} mm3 in {sg['pieces']} pieces, body {sb['vol']:.0f} mm3; deeper prism +{extra:.4f}; "
          f"logo flush to the skin within {np.abs(d).max():.4f}")
    sm.write_manifold_stl(body.simplify(1e-4), TP / f"{name}-black-body.stl")
    sm.write_manifold_stl(logo.simplify(1e-4), TP / f"{name}-translucent-logo.stl")
    for part in ("black-body", "translucent-logo"):
        t = trimesh.load(str(TP / f"{name}-{part}.stl"))
        tlc.check(t.is_watertight, f"{name}-{part}.stl not watertight")


# ---- big pebble E N1 ----
PM = tlc.load(TP / "pebble-E-shell-relief-N1-mag3.stl")              # 3 x 1 magnets (pebble_mag3.py)
Fp, pinfo = tlc.pebble_frame(PM)
peb = tlc.Housing("pebble", "pebble E relief N1", PM, Fp, 0.0, ("plane", 0.0))
split("pebble-E-N1-mag3", PM, peb, tlc.PEB_FLOOR + 0.3 - pinfo["t0"], tlc.PEB_FLOOR + 1.0 - pinfo["t0"])

# ---- roly-poly r8 keeper 3 (z 0 = the seam ring, as the coupons) ----
RM = tlc.load(tlc.ROLY_STL, -rp.SEAM)
p, n, xd, up = rp.logo_axes()
Fr = (np.asarray(p, float) - [0, 0, rp.SEAM], np.asarray(n, float), np.asarray(xd, float), np.asarray(up, float))
roly = tlc.Housing("rolypoly", "roly-poly r8 keeper 3", RM, Fr, 0.0, ("plane", tlc.ROLY_BACK))
split("rolypoly-r8", RM, roly, rp.WALL + 1.0, rp.WALL + 4.0)

# _25's body object: its mesh = body.stl centred on its bounding box (checked), so its enforcer goes back to body.stl's frame
z = zipfile.ZipFile(ROLY_PLATE)
om = z.read(next(n_ for n_ in z.namelist() if n_.startswith("3D/Objects/"))).decode()
mesh = {}
for oid, body in re.findall(r'<object id="(\d+)"[^>]*>(.*?)</object>', om, re.S):
    mesh[oid] = (np.array(re.findall(r'<vertex x="([^"]+)" y="([^"]+)" z="([^"]+)"', body), float),
                 np.array(re.findall(r'<triangle v1="(\d+)" v2="(\d+)" v3="(\d+)"', body), int))
cfg = z.read("Metadata/model_settings.config").decode()
part_ids = dict((sub, pid) for pid, sub in re.findall(r'<part id="(\d+)" subtype="([^"]+)"', cfg))
V25, F25 = mesh[part_ids["normal_part"]]
S = np.asarray(trimesh.load(str(tlc.ROLY_STL)).vertices) - [0, 0, rp.SEAM]
ctr = (S.min(0) + S.max(0)) / 2
from scipy.spatial import cKDTree
dmax = cKDTree(S).query(V25[:: 20] + ctr)[0].max()
tlc.check(dmax < 1e-4, f"_25's body is not body.stl moved: {dmax}")
Ve, Fe = mesh[part_ids["support_enforcer"]]
trimesh.Trimesh(Ve + ctr, Fe, process=False).export(str(TP / "rolypoly-r8-body-enforcer.stl"))
obj_cfg = re.search(r'<object id="\d+">(.*?)<part', cfg, re.S).group(1)
ROLY_SET = {k: v for k, v in re.findall(r'<metadata key="([^"]+)" value="([^"]*)"/>', obj_cfg) if k not in ("name", "extruder")}
print(f"roly-poly: _25's body = body.stl moved (max {dmax:.1e}); its settings {ROLY_SET}")

# ---- the plate ----
SUP = {"enable_support": "1", "support_type": "tree(manual)", "support_on_build_plate_only": "1", "enable_overhang_speed": "0,0",
       "tree_support_branch_angle": "10", "support_object_xy_distance": "0.7"}                 # make_plate.SUP
SEAM = {"seam_position": "aligned", "override_filament_scarf_seam_setting": "1", "seam_slope_type": "external"}   # seam_shell.py's
# the small pebble's tree: its trunk thickens 15 deg downward (default 5) with 2 walls: 10 -> 19.6 across at the base, same
# contact at the slot ends (6.6 x 2.1 at most); the 10-wide trunk fell over at z ~10 on plate _39 (2026-12-05)
TRUNK = {"tree_support_branch_diameter_angle": "15", "tree_support_wall_count": "2"}
SMALL = {**SUP, **SEAM, **TRUNK}                                                                        # + the painted seam (seam_small.py)
objs = [
    ["rolypoly-r8 keeper 3 black + translucent logo",
     [["rolypoly-r8-black-body.stl", 1, "body (black)"], ["rolypoly-r8-translucent-logo.stl", 2, "logo (translucent)"]],
     ROLY_SET, 62, 205, "rolypoly-r8-body-enforcer.stl"],
    ["pebble-E N1 black + translucent logo",
     [["pebble-E-N1-mag3-black-body.stl", 1, "body (black)"], ["pebble-E-N1-mag3-translucent-logo.stl", 2, "logo (translucent)"]],
     {**SUP, **SEAM}, 62, 130, True, "pebble-E-seam-route-N1.csv"],
    ["pebble-E lid 3 x 1 (flipped)", [["pebble-E-lid-mag3.stl", 1, "lid"]], {}, 142, 60, False],
    ["pebble-amoled N1 black + translucent logo",
     [["pebble-amoled-N1-black-body.stl", 1, "body (black)"], ["pebble-amoled-N1-translucent-logo.stl", 2, "logo (translucent)"]],
     SMALL, 62, 58, 0.75, "pebble-amoled-N1-black-body-seam-route.csv"],
    ["pebble-amoled lid (flipped)", [["pebble-amoled-lid.stl", 1, "lid"]], {}, 142, 130, False],
    ["pebble-amoled stencil (for the light shell)", [["pebble-amoled-stencil.stl", 1, "stencil"]], {}, 200, 150, False],
    ["pebble-E lid 3 x 1 2 (flipped)", [["pebble-E-lid-mag3.stl", 1, "lid"]], {}, 130, 195, False],
    ["pebble-amoled N1 all black (geometry test)",
     [["pebble-amoled-N1-black-body.stl", 1, "body (black)"], ["pebble-amoled-N1-translucent-logo.stl", 1, "logo (black)"]],
     SMALL, 62, 58, 0.75, "pebble-amoled-N1-black-body-seam-route.csv"],
    ["pebble-amoled N1 light (stencil pocket)", [["pebble-amoled-N1-light-shell.stl", 1, "shell (light)"]], SMALL, 62, 58, 0.75,
     "pebble-amoled-N1-light-shell-seam-route.csv"],
    ["pebble-amoled stencil (black, for the light shell)", [["pebble-amoled-stencil.stl", 2, "stencil (black)"]], {}, 200, 150, False],
]
GROUP = "RBbSltcKWs"                    # R roly-poly, B big pebble, b its lid, S small pebble, l its lid, t stencil,
                                        # c a second big lid, K the small pebble all black (no colour changes),
                                        # W the small pebble's light shell, s its stencil in black (filament 2): with W the
                                        # plate's filament 1 is light (white PLA Basic, as _35), 2 black matte:
                                        # PARTS=Bbl etc. for a part plate (not GROUPS: bash owns it)
sel = os.environ.get("PARTS", "RBbSlt")
objs = [o for o, g in zip(objs, GROUP) if g in sel]
PLATE = os.environ.get("PLATE_OUT", PLATE)
FIL = json.loads((TP / "filaments-black-translucent.json").read_text())
if "W" in sel:
    FIL = [dict(settings_id="Bambu PLA Basic @BBL X1C", filament_id="GFA00", colour="#FFFFFF", set={})] + \
          ([FIL[0]] if any(part[1] == 2 for o in objs for part in o[1]) else [])     # PARTS=Wlt: all light, one filament
elif not any(part[1] == 2 for o in objs for part in o[1]):
    FIL = FIL[:1]                                               # black only: one filament, no prime tower
if os.environ.get("LAYER"):                                     # LAYER=0.12: every object's layer height (default: the template's 0.08)
    objs = [[o[0], o[1], {**o[2], "layer_height": os.environ["LAYER"]}, *o[3:]] for o in objs]
subprocess.run([sys.executable, str(HERE / "make_plate.py")], check=True,
               env=dict(os.environ, PLATE_OUT=PLATE, PLATE_OBJECTS=json.dumps(objs), PLATE_FILAMENTS=json.dumps(FIL)))
