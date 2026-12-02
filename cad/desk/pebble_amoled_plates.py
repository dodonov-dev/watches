#!/usr/bin/env python3
"""Small pebble (AMOLED) print plates, from pebble_amoled_print.py's to-print STLs:
  _27  black + translucent (AMS, filament 1 black matte, 2 translucent, as plates _23/_24): the N1 body with its letters
       through the wall, its lid (flipped), the two lid pins (on their side) and the stencil for the light version
  _28  light (the template's one filament, Bambu PLA Basic, set to white): the N1 shell with the stencil pocket, its lid (flipped), the two lid pins
Shells: manual tree supports from the plate (make_plate.SUP) with an enforcer over the two slot top end walls (the big
pebble's, x 0.75); the painted seam along the relief's ridges at the back (seam_small.py's routes). Writes to-print/pebble-amoled-lid-pins-flat.stl (the pins laid on a side face).
    ~/.venvs/cad/bin/python cad/desk/pebble_amoled_plates.py
"""
import json, os, pathlib, subprocess, sys
import numpy as np
import manifold3d as m3
import trimesh

HERE = pathlib.Path(__file__).resolve().parent
TP = HERE / "to-print"
sys.path.insert(0, str(HERE))
import smooth as sm

SUP = {"enable_support": "1", "support_type": "tree(manual)", "support_on_build_plate_only": "1", "enable_overhang_speed": "0,0",
       "tree_support_branch_angle": "10", "support_object_xy_distance": "0.7",
       "seam_position": "aligned", "override_filament_scarf_seam_setting": "1", "seam_slope_type": "external"}
                                                            # make_plate.SUP + seam_shell.SEAM (painted routes: seam_small.py); branches as the big pebble's (template 2):
                                                            # thicker ones (8) came 7.2 across at the 6.1 slot ends (user: too big)


def load(p):
    t = trimesh.load(str(p))
    return m3.Manifold(m3.Mesh(vert_properties=np.asarray(t.vertices, np.float32), tri_verts=np.asarray(t.faces, np.uint32)))


# the pins: each laid on its -x face (posts are boxes in x: that face is flat; the 2.0 peg sits 0.5 above it, a short bridge)
pins = load(TP / "pebble-amoled-lid-pins.stl").decompose()
assert len(pins) == 2, f"{len(pins)} pins"
flat = None
for i, p in enumerate(pins):
    q = p.rotate([0, 90, 0])                                   # x -> -z: the -x face goes down
    b = q.bounding_box()
    q = q.translate([-(b[0] + b[3]) / 2, -(b[1] + b[4]) / 2 + i * 8.0, -b[2]])
    flat = q if flat is None else flat + q
sm.write_manifold_stl(flat.simplify(1e-4), TP / "pebble-amoled-lid-pins-flat.stl")
bb = flat.bounding_box()
print(f"pins laid flat: {bb[3] - bb[0]:.1f} x {bb[4] - bb[1]:.1f} x {bb[5] - bb[2]:.1f}")

FIL = json.loads((TP / "filaments-black-translucent.json").read_text())
plates = {
    "_27_plate_pebble_amoled_N1_black_translucent.3mf": (
        [["pebble-amoled N1 black + translucent logo",
          [["pebble-amoled-N1-black-body.stl", 1, "body (black)"], ["pebble-amoled-N1-translucent-logo.stl", 2, "logo (translucent)"]],
          SUP, 80, 110, 0.75, "pebble-amoled-N1-black-body-seam-route.csv"],
         ["pebble-amoled lid (flipped)", [["pebble-amoled-lid.stl", 1, "lid"]], {}, 150, 80, False],
         ["pebble-amoled lid pins", [["pebble-amoled-lid-pins-flat.stl", 1, "pins"]], {}, 150, 125, False],
         ["pebble-amoled stencil (for the light shell)", [["pebble-amoled-stencil.stl", 1, "stencil"]], {}, 190, 80, False]],
        FIL),
    "_28_plate_pebble_amoled_N1_light.3mf": (
        [["pebble-amoled N1 light (stencil pocket)", "pebble-amoled-N1-light-shell.stl", SUP, 80, 110, 0.75,
          "pebble-amoled-N1-light-shell-seam-route.csv"],
         ["pebble-amoled lid (flipped)", "pebble-amoled-lid.stl", {}, 150, 80, False],
         ["pebble-amoled lid pins", "pebble-amoled-lid-pins-flat.stl", {}, 150, 125, False]],
        [dict(settings_id="Bambu PLA Basic @BBL X1C", filament_id="GFA00", colour="#FFFFFF", set={})]),   # the template's, white
}
for name, (objs, fil) in plates.items():
    env = dict(os.environ, PLATE_OUT=name, PLATE_OBJECTS=json.dumps(objs))
    if fil:
        env["PLATE_FILAMENTS"] = json.dumps(fil)
    subprocess.run([sys.executable, str(HERE / "make_plate.py")], env=env, check=True)
