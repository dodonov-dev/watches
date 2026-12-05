#!/usr/bin/env python3
"""Plate _39: one big ivory plate (user, 2026-12-04), all in one filament (PLA Matte, ivory), 0.08 layers (the template's):
  small pebble   pebble-amoled-N1-light-shell.stl (stencil pocket, corner steps, guard rails, USB notch, 3 x 1 magnets),
                 its lid and stencil; supports + painted seam as on _32
  big pebble     pebble-E-shell-relief-N1-mag3.stl (3 x 1 magnets, pebble_mag3.py), its lid pebble-E-lid-mag3.stl, the
                 stencil set logo-stencils-pebble-C.stl (strips 0.72 / 1.00 / 1.40) and the fork; supports + seam as on _18
  roly-poly cup  keeper 3's cup as on _26 (its mesh, its turn on the plate, its enforcer and per-object settings, taken from
                 the 3mf); not _26's cast plug
    ~/.venvs/cad/bin/python cad/desk/ivory_plate.py          -> to-print/_39_plate_ivory_pebbles_cup.3mf
    PARTS=... ~/.venvs/cad/bin/python cad/desk/ivory_plate.py  -> a part plate (letters: B big pebble, S small pebble, C cup,
        f fork, b big lid, l small lid, t big stencils, s small stencil; a single object goes to the bed's centre):
        PARTS=S    _40_plate_ivory_small_pebble.3mf             the reprint after _39 stopped at z ~10 (2026-12-05: the small
        PARTS=BCs  _41_plate_ivory_big_pebble_cup.3mf           pebble's tree fell over; the lids, fork, stencils were done)
Writes to-print/rolypoly-r8-cup-k3-turned.stl + rolypoly-r8-cup-k3-enforcer.stl (the cup as it lies on _26, its enforcer alike).
"""
import json, os, re, subprocess, sys, zipfile, pathlib
import numpy as np
import trimesh

HERE = pathlib.Path(__file__).resolve().parent
TP = HERE / "to-print"
PLATE = "_39_plate_ivory_pebbles_cup.3mf"
CUP_PLATE = TP / "_26_plate_roly_poly_r8_keeper3_cup.3mf"
IVORY = [dict(settings_id="Bambu PLA Matte @BBL X1C", filament_id="GFA01", colour="#F2EBDC", set={})]   # Matte Ivory White

SUP = {"enable_support": "1", "support_type": "tree(manual)", "support_on_build_plate_only": "1", "enable_overhang_speed": "0,0",
       "tree_support_branch_angle": "10", "support_object_xy_distance": "0.7"}                 # make_plate.SUP
# the small pebble's tree: its trunk thickens 15 deg downward (default 5) with 2 walls: 10 -> 19.6 across at the base, same
# contact at the slot ends (6.6 x 2.1 at most); the 10-wide trunk fell over at z ~10 on plate _39 (2026-12-05)
TRUNK = {"tree_support_branch_diameter_angle": "15", "tree_support_wall_count": "2"}
SEAM = {"seam_position": "aligned", "override_filament_scarf_seam_setting": "1", "seam_slope_type": "external"}

# ---- the cup from _26: object 4's parts turned by its build item (3MF: row vector p' = p R + t; t dropped) ----
z = zipfile.ZipFile(CUP_PLATE)
model, cfg = z.read("3D/3dmodel.model").decode(), z.read("Metadata/model_settings.config").decode()
cup_id = re.search(r'<object id="(\d+)">\s*<metadata key="name" value="rolypoly-r8-cup-rock.stl"/>', cfg).group(1)
m = np.array(re.search(rf'<item objectid="{cup_id}"[^>]*transform="([^"]+)"', model).group(1).split(), float)
R = m[:9].reshape(3, 3)
om = z.read("3D/Objects/object_2.model").decode()
parts = {}
for oid, body in re.findall(r'<object id="(\d+)"[^>]*>(.*?)</object>', om, re.S):
    V = np.array(re.findall(r'<vertex x="([^"]+)" y="([^"]+)" z="([^"]+)"', body), float)
    F = np.array(re.findall(r'<triangle v1="(\d+)" v2="(\d+)" v3="(\d+)"', body), int)
    parts[oid] = (V, F)
sub = dict(re.findall(r'<part id="(\d+)" subtype="([^"]+)"', re.search(rf'<object id="{cup_id}">(.*?)</object>', cfg, re.S).group(1)))
nid = next(k for k, v in sub.items() if v == "normal_part"); eid = next(k for k, v in sub.items() if v == "support_enforcer")
for pid, nm in ((nid, "rolypoly-r8-cup-k3-turned.stl"), (eid, "rolypoly-r8-cup-k3-enforcer.stl")):
    V, F = parts[pid]
    trimesh.Trimesh(V @ R, F, process=False).export(str(TP / nm))
cup_t = trimesh.load(str(TP / "rolypoly-r8-cup-k3-turned.stl"))      # (not closed by trimesh's test, as keeper/cup-rock.stl
                                                                      # itself: _26 printed from it as it is)
cup_obj = re.search(rf'<object id="{cup_id}">(.*?)<part', cfg, re.S).group(1)
CUP_SET = {k: v for k, v in re.findall(r'<metadata key="([^"]+)" value="([^"]*)"/>', cup_obj) if k not in ("name", "extruder")}
src = trimesh.load(str(HERE / "out-rolypoly" / "keeper" / "cup-rock.stl"))
d_ = abs(float(np.ptp(src.vertices @ R, axis=0)[2]) - float(cup_t.extents[2]))
assert d_ < 0.01 and abs(len(src.faces) - len(parts[nid][1])) < 10, "_26's cup is not keeper/cup-rock.stl"
print(f"cup from _26: {len(parts[nid][1])} triangles (keeper/cup-rock.stl {len(src.faces)}), turned extents {cup_t.extents.round(1)}, "
      f"settings {CUP_SET}")

# ---- the plate (X1C, 256 x 256); centres chosen by footprint (cup + its 8 brim) ----
objs = [
    ["pebble-E N1 3 x 1 (stencil pocket)", "pebble-E-shell-relief-N1-mag3.stl", {**SUP, **SEAM}, 46, 205, True, "pebble-E-seam-route-N1.csv"],
    ["pebble-amoled N1 light (stencil pocket)", "pebble-amoled-N1-light-shell.stl", {**SUP, **SEAM, **TRUNK}, 126, 210, 0.75,
     "pebble-amoled-N1-light-shell-seam-route.csv"],
    ["rolypoly-r8 keeper 3 cup (as _26)", "rolypoly-r8-cup-k3-turned.stl", CUP_SET, 205, 205, "rolypoly-r8-cup-k3-enforcer.stl"],
    ["pebble-E fork (pads up: sand them to fit)", "pebble-E-fork.stl", {}, 36, 95, False],
    ["pebble-E lid 3 x 1 (flipped)", "pebble-E-lid-mag3.stl", {}, 105, 125, False],
    ["pebble-amoled lid (flipped)", "pebble-amoled-lid.stl", {}, 172, 128, False],
    ["pebble-E stencils (strips 0.72 / 1.00 / 1.40)", "logo-stencils-pebble-C.stl", {}, 228, 128, False],
    ["pebble-amoled stencil", "pebble-amoled-stencil.stl", {}, 228, 90, False],
]
GROUP = "BSCfblts"
sel = os.environ.get("PARTS")
if sel:
    objs = [o for o, g in zip(objs, GROUP) if g in sel]
    PLATE = {"S": "_40_plate_ivory_small_pebble.3mf", "BCs": "_41_plate_ivory_big_pebble_cup.3mf"}.get(
        sel, os.environ.get("PLATE_OUT", f"_39{sel}_plate_ivory.3mf"))
    if len(objs) == 1:
        objs[0][3:5] = [128, 128]
    if sel == "BCs":                                           # close together round the centre: big pebble x 61.8..128.3, the
        for o, xy in zip(objs, ([95, 128], [186, 128], [186, 84])):   # cup + its 8 brim x 140..232, y 100.5..155.5; stencil under it
            o[3:5] = xy
subprocess.run([sys.executable, str(HERE / "make_plate.py")], check=True,
               env=dict(os.environ, PLATE_OUT=PLATE, PLATE_OBJECTS=json.dumps(objs), PLATE_FILAMENTS=json.dumps(IVORY)))
