#!/usr/bin/env python3
"""Painted seam for the small pebble's shells (AMOLED, the big N1 x 0.75), as seam_shell.py does it for the big one:
an edge route up the back along the relief's ridges where the outer skin is a loop of its own, and a strip up the
cavity's back wall at x = XC where the skin and the cavity are one loop (the slots, the USB slot). Seam = aligned + scarf.
seam_shell's code, with the route's reach across the back scaled (XLIM 12 -> 9) and the cavity strip at x 8 (clear of the
11 wide USB slot, as round E's).
    ~/.venvs/cad/bin/python cad/desk/seam_small.py                  routes -> to-print/<shell>-seam-route.csv + picture
    ~/.venvs/cad/bin/python cad/desk/seam_small.py check [0.12]     one plate per shell at that layer height, sliced, and
                                                                    seam_shell's check on it (out-amoled/slice/seam-*)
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
    if sys.argv[1:2] == ["check"]:
        check(sys.argv[2] if len(sys.argv) > 2 else "0.08")
    else:
        build()
