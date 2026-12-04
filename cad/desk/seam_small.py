#!/usr/bin/env python3
"""Painted seam for the small pebble's shells (AMOLED, the big N1 x 0.75), as seam_shell.py does it for the big one:
an edge route up the back along the relief's ridges where the outer skin is a loop of its own, and a strip up the
cavity's back wall at x = XC where the skin and the cavity are one loop (the slots, the USB slot). Seam = aligned + scarf.
seam_shell's code, with the route's reach across the back scaled (XLIM 12 -> 9) and the cavity strip at x 8 (clear of the
11 wide USB slot, as round E's).
    ~/.venvs/cad/bin/python cad/desk/seam_small.py                  routes -> to-print/<shell>-seam-route.csv + picture
    ~/.venvs/cad/bin/python cad/desk/seam_small.py check [0.12]     one plate per shell at that layer height, sliced, and
                                                                    seam_shell's check on it (out-amoled/slice/seam-*)
    ~/.venvs/cad/bin/python cad/desk/seam_small.py coupon         plate _33: the light shell's band z COUPON_Z (where the
                                                                    first print showed the seam: the skin its own loop) 3 times
                                                                    at 0.08, A painted ridge route + scarf (as printed), B random,
                                                                    C painted, no scarf; sliced (out-amoled/slice/_33*)
The plate scripts (pebble_amoled_plates.py, black_translucent_plate.py) put these routes on the small shells.
"""
import os, sys, json, pathlib, subprocess
HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import seam_coupon as sc
import seam_shell as ss

K = 0.75
SHELLS = ["pebble-amoled-N1-black-body", "pebble-amoled-N1-light-shell"]
SEAM = ss.SEAM
sc.XLIM = 12.0 * K
ss.XC = 8.0
ss.STL, ss.ROUTE = "{}.stl", "{}-seam-route.csv"
ss.IMG = HERE.parents[1] / "images" / "pebble-amoled"
ss.IMG.mkdir(exist_ok=True)


def route_name(shell):
    return ss.ROUTE.format(shell)


def build():
    M = {sh: ss.routes(sh) for sh in SHELLS}
    ss.picture(M)
    os.replace(ss.IMG / "seam-shell-routes.png", ss.IMG / "seam-small-routes.png")
    print("picture:", ss.IMG / "seam-small-routes.png")


COUPON_Z = (12.0, 17.0)                                        # 5 mm: the three ~1 h at 0.08
COUPON = "_33_plate_pebble_amoled_seam_coupon.3mf"


def coupon():
    """the light shell's band COUPON_Z, put down at z 0, with its route clipped and moved alike; three seam strategies"""
    import numpy as np, manifold3d as m3, trimesh
    sys.path.insert(0, str(HERE)); import smooth as sm
    sh = SHELLS[1]
    t = trimesh.load(str(ss.TP / f"{sh}.stl"))
    M = m3.Manifold(m3.Mesh(vert_properties=np.asarray(t.vertices, np.float32), tri_verts=np.asarray(t.faces, np.uint32)))
    z0, z1 = COUPON_Z
    band = M.trim_by_plane([0, 0, 1], z0).trim_by_plane([0, 0, -1], -z1).translate([0, 0, -z0])
    n = len(band.decompose())
    assert n == 1, f"band: {n} pieces"
    sm.write_manifold_stl(band.simplify(1e-4), ss.TP / "pebble-amoled-seam-coupon.stl")
    A = np.loadtxt(ss.TP / route_name(sh), delimiter=",")
    A = A[(A[:, 2] > z0 - 1.0) & (A[:, 2] < z1 + 1.0)]; A[:, 2] -= z0
    np.savetxt(ss.TP / "pebble-amoled-seam-coupon-route.csv", A, delimiter=",", fmt="%.4f")
    L = {"layer_height": "0.08", "enable_overhang_speed": "0,0"}
    objs = [["A painted ridge + scarf (as printed)", "pebble-amoled-seam-coupon.stl", {**L, **SEAM}, 60, 128, False, "pebble-amoled-seam-coupon-route.csv"],
            ["B random", "pebble-amoled-seam-coupon.stl", {**L, **SEAM, "seam_position": "random"}, 128, 128, False],
            ["C painted ridge, no scarf", "pebble-amoled-seam-coupon.stl", {**L, **SEAM, "seam_slope_type": "none"}, 196, 128, False,
             "pebble-amoled-seam-coupon-route.csv"]]
    fil = [dict(settings_id="Bambu PLA Basic @BBL X1C", filament_id="GFA00", colour="#FFFFFF", set={})]
    subprocess.run([sys.executable, str(HERE / "make_plate.py")], check=True, env={**os.environ, "PLATE_OUT": COUPON,
                   "PLATE_OBJECTS": json.dumps(objs), "PLATE_FILAMENTS": json.dumps(fil)})
    out = HERE / "out-amoled" / "slice" / COUPON[:-4]
    out.mkdir(parents=True, exist_ok=True)
    subprocess.run(["flatpak", "run", "--command=bambu-studio", "com.bambulab.BambuStudio", "--slice", "1", "--outputdir", str(out),
                    str(ss.TP / COUPON)], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    print("sliced:", out)


def check(layer):
    for sh in SHELLS:
        n = f"_seam_{sh}_{layer}.3mf"
        objs = [[sh, f"{sh}.stl", {**ss.SUP, **SEAM, "layer_height": layer}, 128, 128, K, route_name(sh)]]
        subprocess.run([sys.executable, str(HERE / "make_plate.py")], check=True,
                       env={**os.environ, "PLATE_OUT": n, "PLATE_OBJECTS": json.dumps(objs)}, stdout=subprocess.DEVNULL)
        out = HERE / "out-amoled" / "slice" / f"seam-{sh}-{layer}"
        out.mkdir(parents=True, exist_ok=True)
        os.replace(ss.TP / n, out / n)
        subprocess.run(["flatpak", "run", "--command=bambu-studio", "com.bambulab.BambuStudio", "--slice", "1", "--outputdir", str(out), str(out / n)],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        ss.SHELLS, ss.EXTRA = [(sh, sh, 128, 128)], []
        print(f"== {sh} at {layer}")
        ss.check(str(out / "plate_1.gcode"))


if __name__ == "__main__":
    if sys.argv[1:2] == ["coupon"]:
        coupon()
    elif sys.argv[1:2] == ["check"]:
        check(sys.argv[2] if len(sys.argv) > 2 else "0.08")
    else:
        build()
