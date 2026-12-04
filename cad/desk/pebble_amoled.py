#!/usr/bin/env python3
"""Small pebble for the AMOLED board (Waveshare ESP32-S3-AMOLED-1.91, SKU 28872): round E's pebble at 0.75, smooth shell
and lid (the N1 relief goes on the smooth shell's outer skin afterwards: concept/pebble-amoled/relief_small.py).

Built on meshes (manifold3d), body frame as smooth.py (x across, t inwards from the face, s up the face, 15 deg lean):
  outer form, cavity   smooth.py's PebbleModel shell_env() / cavity(seat=False), scaled K about the rim centre: the
                       same stone at 0.75, the flat inner face at FRONT = 3.392 K = 2.544
  board channel        replaces the LCD's glass seat and stops: |x| <= case/2 + CH_CLR, from the flat inner face back to
                       the rails' face, from below the rim up to the case top + TOP_CLR; its top end rises SEAT_TOP_DEG
                       from the face's normal (45 deg from vertical printed), as the big seat's. The board (case 24.5 wide,
                       the PCB as wide) slides up in it along the front wall, glass on 0.1 film on the floor
  slots                PebbleModel's slot cutter (round A's lips, flat ends) scaled K, trimmed to the AMOLED's slot length
                       (AA 44.22 - 1 rod + 0.2), the through-slot widened to SLOT_W (6.1 for the 6.0 rods; K gives 6.075)
  keeper C             two rails on the side walls over the PCB's bare edge strip (|x| 10.25..12.25), face RAIL_GAP off the
                       PCB back (a hard stop); in each two sprung tongues (U slit, root low, tip up, thinned behind), a
                       bump with its land at the tip and a 45 deg ramp below; a 45 deg corbel below each rail (as the big
                       ribs'), starting high enough to clear BOOT / RST; the slit's top a 45 deg roof (no bridge)
  USB-C notch          the extension's socket end (11 x 5.5, round ends) in a notch open at the rim (user 2026-12-04: the
                       closed slot at 2.5 printed too small): it sits on the lid, which squeezes it up into the notch's top
  magnets              real size (D3 x 1, as the big one's pebble_mag3.py: the 2 x 1 were hard to handle): holes D3.1 x 1.2,
                       their axes pushed inside the small rim outline until the lid and shell keep MAG_COVER, bosses R
                       BOSS_R (the big one's + 0.5, as mag3)
  guard rails, steps   the big seat's side rails along the case's sides (|x| 12.4, 3.0 over the floor, lead-in), filling the
                       front corners to the side wall; two corner steps (|x| 7.6..12.55, outside the logo) 1.0 over the floor
                       with their flat top 0.05 under the case: the board's lower end rides back over them and clicks
                       forward, the tongues hold it there. Out as guards.stl (inside the cavity: the relief is not touched)
  lid                  PebbleModel's lid scaled K (2.25), real magnet holes (the board rests on the steps: no lid pins)
The logo is not cut here yet (stencil or translucent through the wall: the user's pick).

    ~/.venvs/cad/bin/python cad/desk/pebble_amoled.py      -> out-amoled/{shell-smooth,keeper-rails,lid}.stl, report.txt,
                                                               views.png
"""
import math, pathlib, sys
import numpy as np
import manifold3d as m3

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE / "out-amoled"
OUT.mkdir(exist_ok=True)
sys.path.insert(0, str(HERE))
import smooth as sm
import housing as hw

K = 0.75
A = math.radians(15.0); C, S = math.cos(A), math.sin(A)
B2W = [[1, 0, 0, 0], [0, C, S, 0], [0, -S, C, 0]]          # body (x, t, s) -> world
W2B = [[1, 0, 0, 0], [0, C, -S, 0], [0, S, C, 0]]

# ---- the AMOLED board (docs/hardware-handoff.md; user's calipers 2026-12-01/02) ----
CASE_W, CASE_L = 24.5, 57.7
AA_L, AA_TOP = 44.22, 2.35
FILM = 0.1                                                  # between the floor and the glass
PCB_BACK_T = 5.75                                           # glass front -> PCB back
MOD_T = 4.0
BTN_X, BTN_S = (9.5, 12.0), (1.5, 6.3)                      # BOOT / RST, |x| and above the case bottom (on the PCB back)
STRIP_X0 = 10.25                                            # the PCB's bare edge strip: |x| 10.25 .. 12.25
HOLE_S = (12.0, 50.0)                                       # the standoff rows above the case bottom
# ---- rods, slots ----
ROD_W, ROD_H = 6.0, 3.0
ROD_L = AA_L - 1.0
SLOT_W, SLOT_L = 6.1, ROD_L + 0.2
TUBE_CC = 18.0 * K
# ---- layout (body frame, small) ----
FRONT = 3.392 * K                                           # the flat inner face (= the floor the glass sits on)
GLASS_T0 = FRONT + FILM
PCB_BACK = GLASS_T0 + PCB_BACK_T
SLOT_S1 = 91.55 * K                                         # the slots' top end where the scaled pebble has it
SLOT_S0 = SLOT_S1 - SLOT_L
CASE_S1 = SLOT_S1 + 0.4 + AA_TOP                            # rods 0.1 short of each slot end; AA 0.1 beyond the rods
CASE_S0 = CASE_S1 - CASE_L
# ---- channel, keeper ----
CH_CLR, TOP_CLR, SEAT_TOP_DEG = 0.3, 0.3, 60.0
CH_WALL_MIN = 1.2                                           # named exception: the channel's front edges (1.24 there)
RAIL_GAP, RAIL_D, RAIL_EMBED = 0.5, 2.0, 1.0                # upper part: the rigid face this far off the PCB back
RAIL_GAP_LO, RAIL_SPLIT = 1.35, 49.0                        # lower part (below s RAIL_SPLIT): further off, so the board can
                                                            # tilt back while its lower end passes the rim (see W_RIM)
                                                            # and the steps (STEP)
W_RIM, S_LOW, RIM_WIN, W_EDGE, TILT_MARGIN = 0.9, 7.0, 1.5, 0.3, 0.1                                    # below S_LOW the channel's floor keeps W_RIM of wall to the outer
                                                            # skin (the face curves back towards the rim): NAMED EXCEPTION
T_RAMP = 3.0                                                # the channel's top ramp only this deep (it breached the dome)
RAIL_S0 = CASE_S0 + BTN_S[1] + 2.5                          # the corbel (45 deg in x) reaches |x| 12.25 2 below: 0.5 over BOOT/RST
RAIL_S1 = CASE_S1 + TOP_CLR
TONGUE = dict(L=12.0, w=2.5, slit=0.6, land=(1.2, 0.2), r_root=0.3)
TONGUE_TIPS = (CASE_S0 + HOLE_S[0] + 10.0, CASE_S0 + HOLE_S[1] - 1.0)
TONGUE_TH = (1.0, 1.2)                                      # lower (in the 1.0-off part), upper
TONGUE_PRELOAD = 0.5                                        # user 2026-12-04: 0.3 held, "can be a little tighter"
TONGUE_BUMP = (RAIL_GAP_LO + TONGUE_PRELOAD, RAIL_GAP + TONGUE_PRELOAD)
# ---- guard rails + corner steps (user 2026-12-04: they replace the lid pins, which needed glue) ----
GUARD = dict(clr=0.15, h=3.0, lead=0.6, embed=0.4, s0=8.0, slope=29.5, flare=(0.8, 4.0))
                                                            # the big seat's rails: inner face clr off the case, h over the
                                                            # floor, lead-in on the inner top edge; embed into the side wall;
                                                            # from s0 (floor) up, the lower end's under-slope `slope` to the
                                                            # face (+ the 15 deg lean = 44.5 printed); its inner face flared
                                                            # out by flare[0] over the lowest flare[1] (the board's top enters)
STEP = dict(h=1.0, clr=0.05, x0=7.6, ramp=2.0)              # two corner steps on the floor under the case's bottom edge,
                                                            # outside the logo (|x| <= 7.25), flat top clr under the case;
                                                            # underside ramp rises h over `ramp`. The board clicks over them:
                                                            # its lower end rides h back (the tilt it already needs at the rim)
USB_SLOT = sm.PEBBLE["USB_SLOT"]                            # (w, h, z0): the socket end 11 x 5.5; z0 no longer used
NOTCH = dict(clr_w=0.1, squeeze=0.05)                       # a side in width; the lid presses the socket up this much
MAG_DEPTH, BOSS_R, BOSS_H = sm.PEBBLE["MAG_DEPTH"], sm.PEBBLE["BOSS_R"] + 0.5, sm.PEBBLE["BOSS_H"]
MAG_D, MAG_H = 3.0, 1.0                                     # user 2026-12-04: as the big pebble's mag3 (was hw.MAG_D 2.0)
MAG_PHI = (-45.0, sm.PEBBLE["MAG_PHI"][1])                    # the front pair further round than the big one's -60: 3.8 inside
                                                             # the rim (MAG_COVER), at -60 they come within 0.2 of the board channel
MAG_COVER = (0.8, 1.0)                                       # material between a magnet hole and the outside, at least: lid
                                                             # (2.25 thick, its underside curls up to the rim: 1.05 at most under
                                                             # a 1.2 hole; printed flipped, the floor is 10 layers over a 2.1 bridge),
                                                             # shell
R_LINES = []


def log(s):
    print(s); R_LINES.append(s)


def check(ok, msg):
    if not ok:
        raise SystemExit("CHECK FAILED: " + msg)


def ccw(P):
    P = np.asarray(P, float)
    a = 0.5 * np.sum(P[:, 0] * np.roll(P[:, 1], -1) - np.roll(P[:, 0], -1) * P[:, 1])
    return (P if a > 0 else P[::-1]).tolist()


def bbox(x0, x1, t0, t1, s0, s1):
    """body-frame box -> world"""
    return m3.Manifold.cube([x1 - x0, t1 - t0, s1 - s0]).translate([x0, t0, s0]).transform(B2W)


def prism_ts(P, x0, x1):
    """(t, s) profile extruded along x, body frame -> world"""
    M = m3.Manifold.extrude(m3.CrossSection([ccw(P)]), x1 - x0)              # (t, s, x)
    return M.transform([[0, 0, 1, x0], [1, 0, 0, 0], [0, 1, 0, 0]]).transform(B2W)


def prism_sx(P, t0, t1):
    """(s, x) profile extruded along t, body frame -> world"""
    M = m3.Manifold.extrude(m3.CrossSection([ccw(P)]), t1 - t0)              # (s, x, t)
    return M.transform([[0, 1, 0, 0], [0, 0, 1, t0], [1, 0, 0, 0]]).transform(B2W)


def ok(M, what, pieces=None):
    check(M.status() == m3.Error.NoError and not M.is_empty(), f"{what}: {M.status()}")
    if pieces is not None:
        n = len(M.decompose())
        check(n == pieces, f"{what}: {n} pieces, expected {pieces}")
    return M


def save(M, path, tol=1e-4):
    M = M.simplify(tol) if tol else M                                      # sub-0.1 um slivers from the booleans weld into non-manifold
    sm.write_manifold_stl(M, path)                             # edges in the float32 STL
    tm = trimesh.load(str(path))
    check(tm.is_watertight, f"{path.name}: not watertight after writing (coincident faces in a boolean?)")
    log(f"wrote {path.relative_to(HERE)}  {M.volume() / 1000:.2f} cm3, {M.num_tri()} triangles")


# =============================== the scaled form ===============================
m = sm.PebbleModel()
check(abs(m.FRONT - 3.392) < 1e-9 and abs(m.SLOT_S[1] - 91.55) < 1e-6, "PebbleModel: FRONT / slots moved")
env = ok(sm.occ_to_manifold(m.shell_env()).scale([K, K, K]), "env")
cav = ok(sm.occ_to_manifold(m.cavity(seat=False)).scale([K, K, K]), "cavity")
lid_env = ok(sm.occ_to_manifold(m.lid_env()).scale([K, K, K]), "lid")
bb = env.bounding_box()
W_, D_, H_ = bb[3] - bb[0], bb[4], bb[5]
log(f"small pebble: {W_:.2f} W x {D_:.2f} D x {H_:.2f} H (+ lid {sm.LID_T * K:.2f}); flat inner face t {FRONT:.3f}")

# board channel: |x| <= 12.55, t FRONT .. the lower rails' face, from S_LOW to the case top + 0.3; its top end a 60 deg ramp
# (45 from vertical printed) only T_RAMP deep (deeper it came out through the dome). Below S_LOW down through the rim: lofted
# sections whose floor keeps W_RIM to the outer skin, which curves back behind the floor plane there
xc = CASE_W / 2 + CH_CLR
t_ch1 = PCB_BACK + RAIL_GAP_LO
s_top = CASE_S1 + TOP_CLR
k60 = math.tan(math.radians(SEAT_TOP_DEG))
t_r = FRONT + T_RAMP
CH_EPS = 0.01                                                 # the channel's floor this far behind the cavity's flat face: coplanar
                                                              # floors leave zero-thickness sheets (non-manifold edges) in the STL
channel = prism_ts([(FRONT + CH_EPS, S_LOW - 0.5), (t_ch1, S_LOW - 0.5), (t_ch1, s_top), (t_r, s_top), (t_r, s_top + T_RAMP * k60), (FRONT + CH_EPS, s_top)], -xc, xc)
EB = env.transform(W2B)
XS = np.linspace(-xc, xc, 41)


def outer_front(s):
    """t of the outer front at XS on the body plane s (nan where the plane misses it)"""
    out = np.full(len(XS), np.nan)
    for p in EB.slice(s).to_polygons():
        p = np.asarray(p); q = np.roll(p, -1, axis=0)
        for j, x in enumerate(XS):
            k = ((p[:, 0] - x) * (q[:, 0] - x) <= 0) & (p[:, 0] != q[:, 0])   # (a vertex exactly on x counts)
            if k.any():
                t = p[k, 1] + (x - p[k, 0]) * (q[k, 1] - p[k, 1]) / (q[k, 0] - p[k, 0])
                t = t[t < 20.0]                                       # the front only (not the rim plane, not the back)
                out[j] = np.nanmin([out[j], t.min()])
    return out


def floor_low(s):
    """the floor keeps W_RIM to the outer front of this section and of the sections up to RIM_WIN below it (near the rim
    the skin curls under towards the lid: in 3D it is closer than in the section's own plane)"""
    fs = [outer_front(s_) for s_ in np.arange(s, s - RIM_WIN - 1e-9, -0.25)]
    check(not np.isnan(fs[0]).any(), f"channel: no outer front at s {s}")
    f = np.nanmax(np.array(fs), axis=0)
    w = W_RIM + (W_EDGE if s <= 1.5 else 0.0)                 # the lowest layers: the skin curls under fastest there
    return np.minimum(np.maximum(FRONT + 2 * CH_EPS, f + w), t_ch1 - 1.0)   # 2 eps: not coplanar with the prism either


secs, fl = [], {}
for s_ in (S_LOW, 6.0, 5.0, 4.0, 3.0, 2.5, 2.0, 1.5, 1.0):
    fl[s_] = floor_low(s_)
fl[-3.0] = fl[1.0] + 4.0 * 1.2                              # below the rim: keep receding (nothing left to cut there)
low = None
keys = sorted(fl)
for s0_, s1_ in zip(keys, keys[1:]):
    pts = []
    for s_ in (s0_, s1_):
        P2 = np.r_[np.c_[XS, fl[s_]], [[xc, t_ch1], [-xc, t_ch1]]]
        pts += [[x, t, s_] for x, t in P2]
    h = m3.Manifold.hull_points(pts)
    low = h if low is None else low + h
channel = channel + low.transform(B2W)
# the tilt: when the board's lower edge passes the rim (front edge at s ~1..2.5), its top is in the upper rails (pivot at
# the board's top front edge); its case must be d back there (the floor under its edge, the case pushed sideways
# against a guard rail: |x| <= case/2 + GUARD clr), so the lower rails' face at s moves back by d (top - s) / (top - s_e);
# the worst rim section counts (Astra 2026-12-04: at s 1.5, |x| 12.4 it needed 1.13, not s 1's 1.01)
x_e = CASE_W / 2 + GUARD["clr"]
s_lo = RAIL_S0 - (xc - STRIP_X0)                            # the 45 deg corbel reaches the channel's edge (the board pushed
s_hi = RAIL_SPLIT + (RAIL_GAP_LO - RAIL_GAP)                 # sideways); the upper (rigid) face starts after the 45 deg step
need = need_hi = -1.0
for s_e in (k_ for k_ in keys if 0.9 <= k_ <= 2.6):
    d_ = max(float(fl[s_e][np.abs(XS) <= x_e].max()), *(float(np.interp(sx * x_e, XS, fl[s_e])) for sx in (-1, 1))) - GLASS_T0
    n_lo, n_hi = (d_ * (s_e + CASE_L - s_) / CASE_L for s_ in (s_lo, s_hi))
    if n_lo > need:
        need, need_hi, DELTA, S_E = n_lo, n_hi, d_, s_e
log(f"tilt at the rim (worst of s 1..2.5, the case against a guard): the case {DELTA:.2f} back at s {S_E:g} -> {need:.2f} at the "
    f"corbel's reach of the channel edge (s {s_lo:.2f}, lower gap {RAIL_GAP_LO}), {need_hi:.2f} at the upper face's start "
    f"(s {s_hi:.2f}, gap {RAIL_GAP}); tongues not counted")
check(need <= RAIL_GAP_LO - TILT_MARGIN and need_hi <= RAIL_GAP - TILT_MARGIN, "the board cannot tilt past the rim")
# the steps: seated but for its lower end, the case rides STEP h back over them (pivot at its top front edge, CASE_S1)
st_lo, st_hi = (STEP["h"] * (CASE_S1 - s_) / CASE_L for s_ in (s_lo, s_hi))
log(f"tilt over the steps: the case {STEP['h']} back at its lower end -> {st_lo:.2f} at the corbel's reach (gap {RAIL_GAP_LO}), "
    f"{st_hi:.2f} at the upper face's start (gap {RAIL_GAP}); tongues not counted")
check(st_lo <= RAIL_GAP_LO - TILT_MARGIN and st_hi <= RAIL_GAP - TILT_MARGIN, "the board cannot tilt over the steps")
log(f"channel floor near the rim (body t at |x| {xc:.2f} / 0): " + ", ".join(f"s {k_:g}: {fl[k_][0]:.2f}/{fl[k_][20]:.2f}" for k_ in keys[::-1]))
ok(channel, "channel", 1)

# slots: PebbleModel's cutter (both slots) scaled, trimmed to the AMOLED's length, the through-slot widened
slots = ok(m.slot_cutter_mesh().scale([K, K, K]), "slot cutter")
nb = np.array([0.0, S, C])                                                    # body s = (0, S, C) . world
slots = slots.trim_by_plane(nb.tolist(), SLOT_S0)                             # keep s >= SLOT_S0 (flat lower end)
P = m.slot_params()
L_land = P["L"] * K
widen = None
for sx in (-1, 1):
    b = bbox(sx * TUBE_CC / 2 - SLOT_W / 2, sx * TUBE_CC / 2 + SLOT_W / 2, L_land - 0.01, FRONT + 1.0, SLOT_S0, SLOT_S1)
    widen = b if widen is None else widen + b
slots = ok(slots + widen, "slots", 2)
log(f"slots: {SLOT_W} x {SLOT_L:.2f} at x +-{TUBE_CC / 2}, s {SLOT_S0:.2f}..{SLOT_S1:.2f}; land t {L_land:.3f}; lips as round A's x {K}")

# magnets: real size, MAG_DEPTH inside the small rim outline along its normal at MAG_PHI (as PebbleModel.magnet_spots)
Pr = m.shape.section(0.0, 150) * K
d = np.roll(Pr, -1, axis=0) - np.roll(Pr, 1, axis=0)
nrm = np.c_[d[:, 1], -d[:, 0]]; nrm /= np.linalg.norm(nrm, axis=1)[:, None]
ang = np.degrees(np.arctan2(nrm[:, 1], nrm[:, 0]))
hole_r, hole_h = (MAG_D + hw.MAG_CLR_D) / 2, MAG_H + hw.MAG_CLR_H


def mag_spot(i, depth):
    """magnet i (right front, left front, right rear, left rear): depth inside the rim outline along its normal"""
    phi, sx = MAG_PHI[i // 2], (1, -1)[i % 2]
    ph = phi if sx > 0 else 180 - phi
    j = int(np.argmin(np.abs((ang - ph + 180) % 360 - 180)))
    return float(Pr[j, 0] - depth * nrm[j, 0]), float(Pr[j, 1] - depth * nrm[j, 1])


def skin_of(M, keep):
    import pyvista as pv
    V, F = sm.manifold_arrays(M)
    pd_ = pv.PolyData(V, np.c_[np.full(len(F), 3), F].ravel())
    return pd_.extract_cells(np.where(keep(np.asarray(pd_.cell_centers().points)[:, 2]))[0]).extract_surface()


def mag_cover(spots, sks):
    """per magnet, the least material between its holes and the outside: the lid's (its underside and side; holes z
    -hole_h..0) and the shell's (its outer skin; holes z 0..hole_h), sampled on each hole's floor disc and wall"""
    import pyvista as pv
    a = np.radians(np.arange(0, 360, 15))
    res = []
    for x, y in spots:
        row = []
        for sk, zf, zs in zip(sks, (-hole_h, hole_h), (np.linspace(-hole_h, -0.05, 5), np.linspace(0.05, hole_h, 5))):
            P = [[x + r * np.cos(t), y + r * np.sin(t), zf] for r in (0.0, hole_r / 2, hole_r) for t in a]
            P += [[x + hole_r * np.cos(t), y + hole_r * np.sin(t), z] for t in a for z in zs]
            row.append(float(np.abs(np.asarray(pv.PolyData(np.array(P)).compute_implicit_distance(sk)["implicit_distance"])).min()))
        res.append(row)
    return res


SKS = (skin_of(lid_env, lambda z: z < -0.01), skin_of(env, lambda z: z > 0.01))
depths, spots, covs = [], [], []
for i in range(4):
    d_ = MAG_DEPTH
    while True:
        c_ = mag_cover([mag_spot(i, d_)], SKS)[0]
        if (c_[0] >= MAG_COVER[0] and c_[1] >= MAG_COVER[1]) or d_ > MAG_DEPTH + 3.5:
            break
        d_ += 0.1
    check(c_[0] >= MAG_COVER[0] and c_[1] >= MAG_COVER[1], f"magnet {i}: cover {c_} < {MAG_COVER} even {d_:.1f} inside the rim")
    depths.append(d_); spots.append(mag_spot(i, d_)); covs.append(c_)
cov = np.array(covs).min(axis=0)
log(f"magnet axes {', '.join(f'{d_:.1f}' for d_ in depths)} inside the rim outline (big: {MAG_DEPTH} x 1.0; the lid's underside curls up there): cover "
    f"lid {cov[0]:.2f}, shell {cov[1]:.2f} (min {MAG_COVER[0]} / {MAG_COVER[1]})")
bosses = holes = holes_lid = None
for x, y in spots:
    b = m3.Manifold.cylinder(BOSS_H, BOSS_R, BOSS_R, 64).translate([x, y, 0])
    h = m3.Manifold.cylinder(hole_h, hole_r, hole_r, 64).translate([x, y, 0])
    hl = m3.Manifold.cylinder(hole_h, hole_r, hole_r, 64).translate([x, y, -hole_h])
    bosses = b if bosses is None else bosses + b
    holes = h if holes is None else holes + h
    holes_lid = hl if holes_lid is None else holes_lid + hl
bosses = bosses ^ env
log("magnets (x, y): " + ", ".join(f"({x:+.2f}, {y:.2f})" for x, y in spots) + f"; D{MAG_D} x {MAG_H}, holes D{2 * hole_r:.1f} x {hole_h:.1f}")

# USB-C notch: the socket end's round-ended outline (+ clr_w a side, squeeze off its height) standing on the rim plane
# (the lid's inner face), level through the back wall at x 0, open below the rim
w, h, _ = USB_SLOT
wn, hn = w + 2 * NOTCH["clr_w"], h - NOTCH["squeeze"]
r_ = hn / 2; a_ = wn / 2 - r_
y0, y1 = D_ * 0.5, D_ + 2.0
usb = m3.Manifold.cube([2 * a_, y1 - y0, hn + 1.0]).translate([-a_, y0, -1.0]) + \
      m3.Manifold.cube([wn, y1 - y0, r_ + 1.0]).translate([-wn / 2, y0, -1.0])
for sx in (-1, 1):
    usb = usb + m3.Manifold.cylinder(y1 - y0, r_, r_, 64).transform([[1, 0, 0, sx * a_], [0, 0, 1, y0], [0, -1, 0, r_]])
ok(usb, "usb notch", 1)
log(f"USB-C notch: {wn:.1f} x {hn:.2f} (socket end {w} x {h}, + {NOTCH['clr_w']} a side, {NOTCH['squeeze']} squeezed by the lid), "
    f"round ends R {r_:.3f}, open at the rim, back wall at x 0")

shell0 = ok(((env - cav) + bosses) - channel, "shell core")                   # the walls the rails are read off
smooth = ok(shell0 - slots - holes, "smooth shell")

# =============================== keeper C: rails + tongues ===============================
Mb = shell0.transform(W2B)                                                    # body (x, t, s): slice at s


def wall_x(s, ts):
    """the cavity's side wall (+x side) at s: the innermost crossing at each depth in ts, the outermost of those"""
    polys = [np.asarray(p) for p in Mb.slice(s).to_polygons()]
    out = []
    for t0 in ts:
        xs = []
        for p in polys:
            q = np.roll(p, -1, axis=0)
            k = (p[:, 1] - t0) * (q[:, 1] - t0) < 0
            x = p[k, 0] + (t0 - p[k, 1]) * (q[k, 0] - p[k, 0]) / (q[k, 1] - p[k, 1])
            xs += x[x > CASE_W / 2 + 0.5].tolist()
        check(len(xs) >= 2, f"rail: the wall at s {s:.2f}, t {t0:.2f} crosses {len(xs)} times")
        out.append(min(xs))
    return max(out)


T0, T1 = PCB_BACK + RAIL_GAP, PCB_BACK + RAIL_GAP + RAIL_D
T0L = PCB_BACK + RAIL_GAP_LO
ts = (T0, (T0 + T1) / 2, T1)
x_in, s_a, s_b = STRIP_X0, RAIL_S0, RAIL_S1
emb = lambda s: x_in + (s_a - s) - (wall_x(s, ts) + RAIL_EMBED)               # > 0: the corbel's line is inside the wall
lo = s_a - 0.5
while emb(lo) < 0:
    lo -= 0.5
hi = lo + 0.5
for _ in range(40):
    mid = 0.5 * (lo + hi); lo, hi = (mid, hi) if emb(mid) >= 0 else (lo, mid)
s_c = 0.5 * (lo + hi)
check(m.to_world(T1, s_c)[1] > 1.0, f"rail corbel reaches the rim (s {s_c:.2f})")
side = [(float(s), wall_x(float(s), ts) + RAIL_EMBED) for s in np.arange(s_b, s_c, -0.5)]
rail = prism_sx([(s_a, x_in), (s_b, x_in)] + side + [(s_c, x_in + (s_a - s_c))], T0, T1)
lowcut = prism_ts([(T0 - 1.0, s_c - 5.0), (T0L, s_c - 5.0), (T0L, RAIL_SPLIT), (T0, RAIL_SPLIT + (T0L - T0)),
                   (T0 - 1.0, RAIL_SPLIT + (T0L - T0) + 1.0)], 0.0, 40.0)   # the lower part's face further back; 45 deg step
rail = rail - lowcut
ok(rail, "rail", 1)
wall_lo, wall_hi = min(x for _, x in side) - RAIL_EMBED, max(x for _, x in side) - RAIL_EMBED

# tongues: U slit (outer side + a 45 deg roof over the tip), thinned behind, rounded slit root; bump with its land at the tip
Tg = TONGUE
xw = x_in + Tg["w"]
cut = bump = None
for tip, th, bh in zip(TONGUE_TIPS, TONGUE_TH, TONGUE_BUMP):
    root = tip - Tg["L"]
    T0t = T0L if tip < RAIL_SPLIT else T0
    sl = bbox(xw, xw + Tg["slit"], T0 - 1, T1 + 1, root, tip + Tg["slit"])
    roof = prism_sx([(tip, x_in - 1.0), (tip, xw + Tg["slit"]), (tip + Tg["slit"], xw + Tg["slit"]),
                     (tip + Tg["slit"] + (xw + Tg["slit"] - x_in + 1.0), x_in - 1.0)], T0 - 1, T1 + 1)
    rr = Tg["slit"] / 2
    rnd = m3.Manifold.cylinder(T1 - T0 + 2, rr, rr, 32).rotate([-90, 0, 0]).translate([xw + rr, T0 - 1, root]).transform(B2W)
    thin = bbox(x_in - 1.0, xw, T0t + th, T1 + 1.0, root, tip + 0.01)
    c_ = m3.Manifold.batch_hull([sl, rnd]) + roof + thin      # hull: the round root is tangent to the slit's sides
    cut = c_ if cut is None else cut + c_
    l0, l1 = tip - Tg["land"][0], tip - Tg["land"][1]
    bp = prism_ts([(T0t + 0.01, l0 - bh), (T0t - bh, l0), (T0t - bh, l1), (T0t + 0.01, l1)], x_in, xw)
    bump = bp if bump is None else bump + bp
rail = ok((rail - cut) + bump, "rail with tongues", 1)
rails = ok(rail + rail.mirror([1, 0, 0]), "rails", 2)
log(f"keeper C rails: t {T0:.2f}..{T1:.2f} (PCB back {PCB_BACK:.2f} + {RAIL_GAP}; below s {RAIL_SPLIT}: + {RAIL_GAP_LO}), |x| {x_in}..wall ({wall_lo:.2f}..{wall_hi:.2f}) "
    f"+ {RAIL_EMBED} in it, s {s_a:.2f}..{s_b:.2f}, 45 deg corbel down to s {s_c:.2f}")
E_ = 3500.0
for tip, th, bh, g in zip(TONGUE_TIPS, TONGUE_TH, TONGUE_BUMP, (RAIL_GAP_LO, RAIL_GAP)):
    Lc = Tg["L"] - Tg["land"][0]; k_ = 3 * E_ * (Tg["w"] * th ** 3 / 12) / Lc ** 3
    log(f"tongue tip s {tip:.2f}: {Tg['L']} x {th} x {Tg['w']}, bump {bh:.1f} (preload {bh - g:.1f}): {k_ * (bh - g):.2f} N; "
        f"bottomed {k_ * bh:.2f} N, root strain {1.5 * th * bh / Lc ** 2 * 100:.2f} %")

# =============================== guard rails + corner steps ===============================
G = GUARD
xg, tg1 = CASE_W / 2 + G["clr"], FRONT + G["h"]
TG = np.linspace(FRONT + 0.03, tg1, 7)                         # just above the channel's floor (FRONT + CH_EPS) .. the top


def wall_in(s, t0):
    """the +x side wall's inner face at body (s, t0): the first crossing beyond the guard's face (the channel's side
    where it cut the wall, else the cavity's own corner)"""
    xs = []
    for p in Mb.slice(s).to_polygons():
        p = np.asarray(p); q = np.roll(p, -1, axis=0)
        k = (p[:, 1] - t0) * (q[:, 1] - t0) < 0
        x = p[k, 0] + (t0 - p[k, 1]) * (q[k, 0] - p[k, 0]) / (q[k, 1] - p[k, 1])
        xs += x[x > xg + 0.05].tolist()
    check(len(xs) > 0, f"guard: no side wall at s {s:.2f}, t {t0:.2f}")
    return min(xs)


g_secs = []
s_g1 = s_top - 0.25                                            # the guards' top: 0.05 above the case, off the channel's top corner
for s_ in np.r_[np.arange(G["s0"] - 1.13, s_g1, 1.0), s_g1]:            # (sections off the step's edges)
    wx = [max(wall_in(float(s_), t_) + G["embed"], xg + G["lead"] + 0.1) for t_ in TG]
    P2 = [(xg, FRONT - 0.3), (xg, tg1 - G["lead"]), (xg + G["lead"], tg1)] + [(x_, t_) for x_, t_ in zip(wx[::-1], TG[::-1])] + [(wx[0], FRONT - 0.3)]
    g_secs.append([[x_, t_, float(s_)] for x_, t_ in P2])
guard = None
for a_, b_ in zip(g_secs, g_secs[1:]):
    h_ = m3.Manifold.hull_points(a_ + b_)
    guard = h_ if guard is None else guard + h_
tn = math.tan(math.radians(G["slope"])); kn = math.hypot(1.0, tn)
guard = guard.trim_by_plane([0.0, -1.0 / kn, tn / kn], (tn * G["s0"] - FRONT) / kn)   # keep t - FRONT <= (s - s0) tan
fl0, fl1 = G["flare"]
flare = m3.Manifold.extrude(m3.CrossSection([ccw([(G["s0"] - 2, xg - 1), (G["s0"] - 2, xg + fl0 * (1 + 2 / fl1)), (G["s0"] + fl1, xg),
                                                  (G["s0"] + fl1, xg - 1)])]), 8.0).transform([[0, 1, 0, 0], [0, 0, 1, FRONT - 1], [1, 0, 0, 0]])
guard = ok(guard - flare, "guard rail", 1)                    # (body frame; flare: (s, x) profile along t)
s_st = CASE_S0 - STEP["clr"]
h_, L_ = STEP["h"], STEP["ramp"]
step = m3.Manifold.extrude(m3.CrossSection([ccw([(FRONT - 0.5, s_st - (h_ + 0.5) * L_ / h_), (FRONT + h_, s_st), (FRONT - 0.5, s_st)])]),
                           xg + 1.0 - STEP["x0"]).transform([[0, 0, 1, STEP["x0"]], [1, 0, 0, 0], [0, 1, 0, 0]])
side_g = ok(guard + step, "guard + step", 1)
guards = ok((side_g + side_g.mirror([1, 0, 0])).transform(B2W) ^ env, "guards", 2)
log(f"guard rails: inner face |x| {xg:.2f} (case + {G['clr']}), {G['h']} over the floor (lead-in {G['lead']}), filling the front "
    f"corners to the side wall + {G['embed']}, s {G['s0']}..{s_g1:.2f} (under-slope {G['slope']} deg to the face; the lowest "
    f"{fl1} flared out {fl0}); corner steps |x| {STEP['x0']}..{xg:.2f}, {h_} over the floor, flat top s {s_st:.2f} "
    f"({STEP['clr']} under the case), ramp {L_} below")
shell = ok(smooth + rails + guards, "shell (smooth, with the rails and guards)", 1)

# =============================== lid ===============================
lid = ok(lid_env - holes_lid, "lid", 1)

# =============================== lean checks ===============================
board = bbox(-CASE_W / 2, CASE_W / 2, GLASS_T0, PCB_BACK, CASE_S0, CASE_S1)
iv = (board ^ shell).volume()
bump_v = (board ^ bump).volume() * 2
log(f"seated board (case + PCB box) vs shell: {iv:.3f} mm3 overlap, of which the bumps' preload {bump_v:.3f}")
check(abs(iv - bump_v) < 0.05, "the seated board meets the shell outside the bumps")
rods = None
for sx in (-1, 1):
    a = np.linspace(0, np.pi, 64)
    prof = np.c_[FRONT - ROD_H * np.sin(a), sx * TUBE_CC / 2 + ROD_W / 2 * np.cos(a)]   # (t, x): flat side flush with the
                                                                                         # floor (user: rods sit in the openings)
    r = m3.Manifold.extrude(m3.CrossSection([ccw(prof)]), ROD_L).transform([[0, 1, 0, 0], [1, 0, 0, 0], [0, 0, 1, SLOT_S0 + 0.1]])
    rods = r.transform(B2W) if rods is None else rods + r.transform(B2W)
floor = bbox(-CASE_W / 2, CASE_W / 2, FRONT - 0.02, FRONT - 0.005, CASE_S0, CASE_S1) - slots
fv = (floor ^ shell).volume() / floor.volume()
log(f"the floor under the board (t {FRONT - 0.02:.3f}..{FRONT - 0.005:.3f}, slots apart) is {fv * 100:.2f} % solid")
check(fv > 0.999, "the board channel cut into the floor")
log(f"seated rods vs shell: {(rods ^ shell).volume():.4f} mm3 overlap")
check((rods ^ shell).volume() < 1e-3, "rods meet the shell")
check((rods ^ board).volume() < 1e-6, "rods meet the board (flush with the floor, the glass on 0.1 film behind)")
grown = None
for x, y in spots:
    g_ = m3.Manifold.cylinder(hole_h, hole_r + MAG_COVER[1], hole_r + MAG_COVER[1], 64).translate([x, y, 0])
    grown = g_ if grown is None else grown + g_
v_g = (guards ^ grown).volume()
log(f"guards vs the magnet holes + {MAG_COVER[1]}: {v_g:.3f} mm3")
check(v_g < 1e-3, "a guard comes within MAG_COVER of a magnet hole")
v_u = (usb ^ grown).volume()
log(f"USB-C notch vs the magnet holes + {MAG_COVER[1]}: {v_u:.3f} mm3")
check(v_u < 1e-3, "the USB-C notch comes within MAG_COVER of a magnet hole")
v_ = (channel ^ grown).volume()
log(f"channel vs bosses: {(channel ^ bosses).volume():.3f} mm3 removed from them; vs the magnet holes + {MAG_COVER[1]}: {v_:.3f} mm3")
check(v_ < 1e-3, "the board channel comes within MAG_COVER of a magnet hole")

# thinnest wall the channel leaves: points sampled on the channel's surface where it removed shell material (inside the
# form, outside the scaled cavity), distance to the outer envelope; a sample outside the form above the rim is a breach (0)
import pyvista as pv, trimesh
def pvm(M):
    V, F = sm.manifold_arrays(M)
    return pv.PolyData(V, np.c_[np.full(len(F), 3), F].ravel())
Vc, Fc = sm.manifold_arrays(channel)
smp, _ = trimesh.sample.sample_surface_even(trimesh.Trimesh(Vc, Fc, process=False), 60000, seed=1)
outer, cavp = pvm(env), pvm(cav)
skin = outer.extract_cells(np.where(np.asarray(outer.cell_centers().points)[:, 2] > 0.01)[0]).extract_surface()   # not the rim face
dE = np.asarray(pv.PolyData(smp).compute_implicit_distance(outer)["implicit_distance"])     # < 0 inside the form
dC = np.asarray(pv.PolyData(smp).compute_implicit_distance(cavp)["implicit_distance"])      # < 0 inside the cavity
above = smp[:, 2] > 0.05
breach = above & (dE > 0.02)
inmat = above & (dE <= 0.02) & (dC > 0.01)
log(f"channel breaches through the skin: {breach.sum()} of {len(smp)} surface samples")
check(not breach.any(), f"the channel comes out through the skin at world " + (str(np.round(smp[breach][:3], 2)) if breach.any() else ""))
ww = np.abs(np.asarray(pv.PolyData(smp[inmat]).compute_implicit_distance(skin)["implicit_distance"])); Bs = smp[inmat] @ np.array(W2B)[:, :3].T
for nm, sel in (("near the rim (s < S_LOW)", Bs[:, 2] < S_LOW), ("along the board", (Bs[:, 2] >= S_LOW) & (Bs[:, 2] <= s_top)),
                ("top ramp", Bs[:, 2] > s_top)):
    if sel.any():
        i = int(np.argmin(np.where(sel, ww, np.inf)))
        log(f"channel wall {nm}: thinnest {ww[i]:.2f} at body (x {Bs[i, 0]:+.2f}, t {Bs[i, 1]:.2f}, s {Bs[i, 2]:.2f})")
thin = ww < W_RIM - 0.05
if thin.any():
    Q = np.c_[Bs[thin], ww[thin], smp[inmat][thin][:, 2]]
    for q in Q[np.argsort(Q[:, 3])][:12]:
        print(f"  thin: x {q[0]:+.2f} t {q[1]:.2f} s {q[2]:.2f} wall {q[3]:.2f} z {q[4]:.2f}")
log(f"NAMED EXCEPTIONS (the big seat's {sm.PEBBLE['SEAT_WALL_MIN']} = {sm.PEBBLE['SEAT_WALL_MIN'] * K:.2f} scaled): the channel's "
    f"two long front edges (>= {CH_WALL_MIN}; the AMOLED case is 0.65 wider than the scaled glass seat and the bowed face curves "
    f"back there) and its rim corners (>= {W_RIM - 0.05:.2f}); the relief lifts rather than carves where the wall is thin")
check(ww[Bs[:, 2] >= S_LOW].min() >= CH_WALL_MIN and ww.min() >= W_RIM - 0.05, "channel wall below its named minimum")

# overhangs of what was added / cut here (world z up, printed rim down): faces facing down more than 45 deg from vertical
def down_faces(M):
    V, F = sm.manifold_arrays(M)
    n = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]); a = np.linalg.norm(n, axis=1)
    k = (a > 1e-9) & (-n[:, 2] > math.sin(math.radians(45.5)) * a)
    return V[F[k]].mean(1), a[k] / 2
cen, ar = down_faces(shell)
cb = cen @ np.array(W2B)[:, :3].T
new = ((np.abs(cb[:, 0]) <= xc + 0.5) & (cb[:, 1] < t_ch1 + 0.5) & (cb[:, 2] > 0.3)) | ((np.abs(cb[:, 0]) > x_in - 0.5) &
       (cb[:, 1] > T0 - 1) & (cb[:, 1] < T1 + 0.5) & (cb[:, 2] > s_c - 1) & (cb[:, 2] < s_b + 1)) | ((np.abs(cb[:, 0]) > STEP["x0"] - 0.5) &
       (cb[:, 1] < tg1 + 0.5) & (cb[:, 2] > G["s0"] - 1.5) & (cb[:, 2] < s_top + 1))
for lo_, hi_ in ((-1, 3), (3, 12), (12, 60), (60, 75), (75, 90)):
    k = new & (cb[:, 2] >= lo_) & (cb[:, 2] < hi_)
    if k.any():
        print(f"  overhang s {lo_}..{hi_}: {ar[k].sum():.1f} mm2, x {cb[k,0].min():.1f}..{cb[k,0].max():.1f}, t {cb[k,1].min():.1f}..{cb[k,1].max():.1f}, s {cb[k,2].min():.1f}..{cb[k,2].max():.1f}, z {cen[k,2].min():.1f}..{cen[k,2].max():.1f}")
log(f"overhangs > 45 deg near the channel / rails: {ar[new].sum():.2f} mm2 in {new.sum()} faces" +
    ("" if not new.any() else "; at body s " + ", ".join(f"{v:.1f}" for v in sorted(set(np.round(cb[new, 2], 0))))))

save(smooth, OUT / "shell-smooth.stl")
save(rails, OUT / "keeper-rails.stl")
save(guards, OUT / "guards.stl")
save(shell, OUT / "shell-smooth-keeper.stl")
save(lid, OUT / "lid.stl")
save(usb, OUT / "usb-cutter.stl")
(OUT / "report.txt").write_text("\n".join(R_LINES) + "\n")


# =============================== views ===============================
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Polygon as MPoly
Sb, Lb = shell.transform(W2B), lid.transform(W2B)
fig, axs = plt.subplots(1, 4, figsize=(26, 10), gridspec_kw=dict(width_ratios=[1, 1, 1.15, 1.15]))


def sec_x(ax, M, x, col="k"):
    for p in M.transform([[0, 1, 0, 0], [0, 0, 1, 0], [1, 0, 0, -x]]).slice(0.0).to_polygons():   # (t, s) at x
        p = np.asarray(p); p = np.r_[p, p[:1]]; ax.fill(p[:, 0], p[:, 1], fc=col, alpha=0.35, ec=col, lw=0.6)


def board_ts(ax):
    ax.add_patch(Rectangle((GLASS_T0, CASE_S0), MOD_T, CASE_L, fc="#2f3a33", alpha=0.8))
    ax.add_patch(Rectangle((PCB_BACK - 1.6, CASE_S0), 1.6, CASE_L, fc="#c7c35a", alpha=0.9))


for ax, x, ttl in ((axs[0], 0.0, "x 0"), (axs[1], 11.25, "x 11.25 (the PCB's edge strip: rail, tongues, corner step)")):
    sec_x(ax, Sb, x); sec_x(ax, Lb, x, "#b07a2a")
    board_ts(ax)
    if x == 0.0:
        a_ = np.linspace(0, np.pi, 30)
    ax.set_aspect("equal"); ax.set_xlim(-3, 47); ax.set_ylim(-4, 82); ax.grid(alpha=0.2); ax.set_title(f"side section {ttl}", fontsize=9)
    ax.set_xlabel("t"); ax.set_ylabel("s")
for ax, s0 in ((axs[2], TONGUE_TIPS[1] - 0.7), (axs[3], 40.0)):
    for p in Sb.slice(s0).to_polygons():
        p = np.asarray(p); p = np.r_[p, p[:1]]; ax.fill(p[:, 0], p[:, 1], fc="k", alpha=0.35, ec="k", lw=0.6)
    ax.add_patch(Rectangle((-CASE_W / 2, GLASS_T0), CASE_W, MOD_T, fc="#2f3a33", alpha=0.8))
    ax.add_patch(Rectangle((-CASE_W / 2, PCB_BACK - 1.6), CASE_W, 1.6, fc="#c7c35a", alpha=0.9))
    for sx in (-1, 1):
        a_ = np.linspace(0, np.pi, 30)
        ax.fill(sx * TUBE_CC / 2 + ROD_W / 2 * np.cos(a_), GLASS_T0 - ROD_H * np.sin(a_), fc="#9fd3e6", ec="k", lw=0.4)
    ax.set_aspect("equal"); ax.set_xlim(-27, 27); ax.set_ylim(47, -3); ax.grid(alpha=0.2)
    ax.set_title(f"horizontal section s {s0:.1f}" + (" (through the upper bumps)" if s0 > 50 else ""), fontsize=9)
    ax.set_xlabel("x (from above)"); ax.set_ylabel("t")
fig.tight_layout(); fig.savefig(OUT / "views.png", dpi=100); print("wrote", OUT / "views.png")
