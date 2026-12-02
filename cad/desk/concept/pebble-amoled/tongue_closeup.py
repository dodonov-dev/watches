"""Close-up of one rail with a sprung tongue (keeper C), cut free on three sides by a U slit, attached at its bottom.
    ~/.venvs/cad/bin/python tongue_closeup.py   -> images/pebble-amoled/tongue-closeup.png
Local frame: x across (board edge at 12.25), y = t (towards the back), z = s (up the face).
"""
import pathlib
import numpy as np, pyvista as pv
from manifold3d import Manifold

OUT = pathlib.Path(__file__).parents[4] / "images" / "pebble-amoled"
PCB_BACK, GAP, RAIL_D = 8.39, 0.4, 2.0
X0, XW = 10.25, 17.0                                   # rail's inner edge .. wall
TW, TH, TL, SLIT, BUMP = 2.5, 1.2, 12.0, 0.6, 0.7
S0, S1, TIP = 20.0, 42.0, 36.0
t0 = PCB_BACK + GAP


def box(x0, x1, y0, y1, z0, z1):
    return Manifold.cube([x1 - x0, y1 - y0, z1 - z0]).translate([x0, y0, z0])


rail = box(X0, XW, t0, t0 + RAIL_D, S0, S1)
slit_side = box(X0 + TW, X0 + TW + SLIT, t0 - 1, t0 + RAIL_D + 1, TIP - TL, TIP + SLIT)
slit_top = box(X0 - 1, X0 + TW + SLIT, t0 - 1, t0 + RAIL_D + 1, TIP, TIP + SLIT)
thin = box(X0 - 1, X0 + TW, t0 + TH, t0 + RAIL_D + 1, TIP - TL, TIP)       # tongue only 1.2 thick: it bends
rail = rail - slit_side - slit_top - thin
# bump on the tip's front face, ramp below (the board comes up from below)
prof = [(t0, TIP - 1.2 - BUMP), (t0 - BUMP, TIP - 1.2), (t0 - BUMP, TIP - 0.2), (t0, TIP - 0.2)]   # land at the tip
from manifold3d import CrossSection
bump = Manifold.extrude(CrossSection([prof[::-1]]), TW).rotate([90, 0, 90]).translate([X0, 0, 0])
part = rail + bump
pcb = box(5.0, 12.25, PCB_BACK - 1.6, PCB_BACK, S0 - 2, S1 + 2)
module = box(5.0, 12.25, PCB_BACK - 5.75, PCB_BACK - 1.75, S0 - 2, S1 + 2)
wall = box(XW, XW + 2.25, t0 - 3, t0 + RAIL_D + 3, S0 - 2, S1 + 2)


def pv_of(m):
    g = m.to_mesh(); v = np.asarray(g.vert_properties)[:, :3]; f = np.asarray(g.tri_verts)
    return pv.PolyData(v, np.c_[np.full(len(f), 3), f].ravel())


pl = pv.Plotter(off_screen=True, window_size=(1800, 900), shape=(1, 2))
for i, (d, title) in enumerate((((-0.9, 1.0, 0.45), "from behind the board (as you'd see it with the shell cut open)"),
                                ((1.0, -0.15, 0.25), "from the side: the tongue is thinner than the rail (1.2 vs 2.0), so it can bend back"))):
    pl.subplot(0, i); pl.set_background("#eeeae2")
    pl.add_mesh(pv_of(pcb), color="#c7c35a"); pl.add_mesh(pv_of(module), color="#2f3a33")
    pl.add_mesh(pv_of(wall), color="#ece6d8", opacity=0.35)
    pl.add_mesh(pv_of(part), color="#5fae6e", smooth_shading=False)
    pl.add_text(title, font_size=11, color="black")
    c = np.array([11.5, t0, 30.0]); dd = np.array(d) / np.linalg.norm(d)
    pl.camera_position = [tuple(c + dd * 48), tuple(c), (0, 0, 1)]; pl.camera.view_angle = 30
    pl.add_point_labels([[X0 + 1.2, t0 - BUMP - 0.3, TIP - 2.2], [X0 + 1.2, t0 + 0.6, TIP - TL + 2],
                         [X0 + TW + 0.3, t0 + 1, TIP + 0.3], [15.5, t0 + 1, 24.0], [8.0, PCB_BACK - 0.8, S1 + 1.5]],
                        ["bump (touches PCB)", "tongue root (attached)", "U slit", "rail (rigid)", "PCB"],
                        font_size=14, point_size=1, shape_opacity=0.7, always_visible=True)
pl.screenshot(str(OUT / "tongue-closeup.png")); print(OUT / "tongue-closeup.png")
