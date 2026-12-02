"""Shared numbers and the scaled shell for the small pebble's concept sketches. Small pebble for the AMOLED board (ESP32-S3-AMOLED-1.91), concept sketch at true geometry.
The round E pebble's slotless shell (out-smooth/pebble/shell-noslots.step, tessellated) scaled 0.75 about its origin
(rim centre), with the AMOLED board, 6 x 3 rods, USB plug, logo and the battery room drawn in. Body frame as smooth.py:
x across, t inwards from the face, s up the face (15 deg lean), world z = -t sin15 + s cos15.
"""
import math, pathlib, sys
import numpy as np
import trimesh
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle, Polygon
from matplotlib.path import Path as MPath

HERE = pathlib.Path(__file__).parent
DESK = HERE.parents[1]
OUT = DESK.parents[1] / "images" / "pebble-amoled"
OUT.mkdir(parents=True, exist_ok=True)
sys.path.insert(0, str(DESK))
import housing as hw                                          # letters only

K = 0.75                                                      # 6 / 8: tubes, and the AA's width 19.8 / 26.4
A = math.radians(15); C, S = math.cos(A), math.sin(A)

# ---- big pebble (round E) numbers, body frame ----
BIG_SLOT_S = (24.70, 91.55)
BIG_FLOOR_T = 3.392                                           # the glass pocket's floor = flat inner face
# ---- AMOLED board (drawing; user's calipers 2026-12-01) ----
CASE_W, CASE_L = 24.5, 57.7                                   # measured 57.7 (drawing 57.5); USB-C 0.5 beyond (58.2)
AA_W, AA_L, AA_TOP = 19.80, 44.22, 2.35                       # AA 2.35 below the case's top (far) edge
FILM = 0.1                                                    # film between the pocket floor and the glass (user)
PCB_BACK_T = 5.75                                             # glass front to the PCB's back face (user's calipers 2026-12-02)
MOD_T, STANDOFF_T, TF_T = 4.0, 8.7, 9.43                      # glass front to: case back (drawing), standoff tops, TF slot top
HOLE_DX, HOLE_DS, HOLE_ROW = 10.5, 38.0, 12.0                 # M2 standoffs (drawing: the '10.50' is the screws' pitch,
                                                              # 17.78 the pin-header rows'); lower row 12.0 above the USB edge
USB_W, USB_PROUD, PLUG_REACH = 9.3, 0.5, 10.0                 # plug + its bend reach at most 10 below the board (user)
PLUG_TH = 6.5                                                 # ASSUMED plug overmould thickness (port axis at the PCB back + 1.6)
ROD_W, ROD_H, ROD_L = 6.0, 3.0, AA_L - 1.0
SLOT_W, SLOT_L = 6.1, ROD_L + 0.2
TUBE_CC = 13.5                                                # 18 x 0.75; AA 19.8 leaves 0.15 beside each tube
USB_SLOT = (11.0, 5.5, 2.5)                                   # back wall: w, h, lower edge above the rim (as the pebble)

# placement: slots' top end where the scaled pebble has it
SLOT_S1 = BIG_SLOT_S[1] * K
SLOT_S0 = SLOT_S1 - SLOT_L
AA_S1 = SLOT_S1 + 0.4
CASE_S1 = AA_S1 + AA_TOP
CASE_S0 = CASE_S1 - CASE_L
FLOOR_T = BIG_FLOOR_T * K                                     # the glass pocket's floor
GLASS_T0 = FLOOR_T + FILM                                     # the glass front
HOLE_S = (CASE_S0 + HOLE_ROW, CASE_S0 + HOLE_ROW + HOLE_DS)

# ---- shell, in the body frame ----
NOSLOTS = HERE / "noslots-big.stl"                         # out-smooth/pebble/shell-noslots.step, tessellated (0.01 / 0.05)
if not NOSLOTS.exists():
    from build123d import import_step, export_stl
    export_stl(import_step(str(DESK / "out-smooth" / "pebble" / "shell-noslots.step")), str(NOSLOTS),
               tolerance=0.01, angular_tolerance=0.05)
st = trimesh.load(NOSLOTS)
st.apply_scale(K)
R = np.eye(4); R[1, 1:3] = (C, -S); R[2, 1:3] = (S, C)        # world (y, z) -> body (t, s)
sb = st.copy(); sb.apply_transform(R)


def loops(mesh, origin, normal, axes):
    sec = mesh.section(plane_origin=origin, plane_normal=normal)
    if sec is None:
        return []
    out = []
    for ent in sec.entities:
        P = sec.vertices[ent.points]
        out.append(P[:, axes])
    return out


def _area(p):
    return 0.5 * abs(np.dot(p[:, 0], np.roll(p[:, 1], 1)) - np.dot(p[:, 1], np.roll(p[:, 0], 1)))


class Cav:
    """Cavity section (x, t) at body s: the shell section's inner loops (anything inside the largest loop)."""
    def __init__(self, L):
        L = sorted([p for p in L if len(p) > 3], key=lambda p: -_area(p))
        outer = MPath(L[0])
        self.inner = [MPath(p) for p in L[1:] if outer.contains_point(p.mean(0))]

    def contains_box(self, x0, t0, x1, t1, n=40):
        u = np.linspace(0, 1, n)
        pts = np.r_[np.c_[x0 + (x1 - x0) * u, np.full(n, t0)], np.c_[x0 + (x1 - x0) * u, np.full(n, t1)],
                    np.c_[np.full(n, x0), t0 + (t1 - t0) * u], np.c_[np.full(n, x1), t0 + (t1 - t0) * u]]
        return any(p.contains_points(pts).all() for p in self.inner)


def cavity_poly(s):
    L = loops(sb, [0, 0, s], [0, 0, 1], [0, 1])
    if not L:
        return None
    c = Cav(L)
    return c if c.inner else None


# back of the board (drawing, measured off the back view): x across (as the front view), offsets from the case's top / bottom
TF_X, TF_FROM_TOP = (-6.0, 6.0), (20.3, 25.7)
BATHDR_X, BATHDR_FROM_BOT = (-3.6, 3.6), (11.4, 16.7)
BTN_X, BTN_FROM_BOT = (9.5, 12.0), (1.5, 6.3)                 # BOOT / RST at both bottom corners (|x|)
ESP_FROM_TOP = 14.6                                           # the S3's centre
STANDOFF_D = 3.5                                              # ASSUMED outer diameter
