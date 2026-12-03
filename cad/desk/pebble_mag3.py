#!/usr/bin/env python3
"""Pebble lid magnets 2 x 1 -> 3 x 1 (user, 2026-12-03: the 2 x 1 were hard to handle). A mesh post-step (manifold3d) on the
printed round-E shells and the lid, which are only read (their magnet spots come from smooth.py's PEBBLE MAG_DEPTH 2.3 /
MAG_PHI; the shells are round C's relief meshes + keeper_to_print's post-steps, so a smooth.py change would not reach them):

  each of the 4 spots   found in the mesh (the old D2.1 holes), moved SHIFT further inside along the rim's inward normal
                        (a D3.1 hole at the old axis would leave ~0.27 of lid round it); the old hole filled; the boss inside
                        the rim grown to BOSS_R (wall round the hole as before, 0.80); the new hole D(3 + 0.1) x (1 + 0.2)
  lid                   the same spots: old holes filled, new holes cut (from its inner face z 0 down)

  ~/.venvs/cad/bin/python cad/desk/pebble_mag3.py        (~1 min; xvfb-run -a for the view)
Writes to-print/pebble-E-shell-relief-N1-mag3.stl, pebble-E-lid-mag3.stl, the plates _30 (N1 shell + fork, from _18) and
_31 (lid, flipped, from _11), out-smooth/pebble/mag3-report.txt, mag3-sections.png.
"""
import sys, re, math, pathlib, zipfile
import numpy as np
import manifold3d as m3
import trimesh

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from translucent_logo_coupons import check, load, tm
import logo_cut as lc

TP = HERE / "to-print"
OUT = HERE / "out-smooth" / "pebble"
OLD_R, OLD_H = 1.05, 1.2                 # hw.MAG_D 2.0 + 0.1, MAG_H 1.0 + 0.2
MAG_D, MAG_H, CLR_D, CLR_H = 3.0, 1.0, 0.1, 0.2
NEW_R, NEW_H = (MAG_D + CLR_D) / 2, MAG_H + CLR_H
SHIFT = 0.5                              # = the radius grown: the wall round the hole on the outer side as before
FRONT_ARC = 1.0                          # the front pair also moved this far along the rim towards the side walls: inward
                                         # alone, the front-left boss met the buttons' way in (Astra, 2026-12-03; the old
                                         # boss passed them at 0.25)
WAY_MIN = 0.25                           # every part on the board's way in, to the boss material: at least (the old 0.25)
LID_MEAT3D_MIN = 0.4                     # the lid round a hole in 3D (its rounded edge comes under the holes; old 0.44)
OLD_BOSS_R, BOSS_H = 1.85, 3.0           # smooth.py PEBBLE BOSS_R / BOSS_H
BOSS_R = OLD_BOSS_R + SHIFT              # 2.35: 0.80 round the D3.1 hole, as before round the D2.1
MEAT_MIN = 0.4                           # hw.MAG_MEAT_MIN
SEG = 96

SHELL_SRC, SHELL_OUT = TP / "pebble-E-shell-relief-N1.stl", TP / "pebble-E-shell-relief-N1-mag3.stl"
LID_SRC, LID_OUT = TP / "pebble-C-lid.stl", TP / "pebble-E-lid-mag3.stl"
SHELL_PLATE_SRC, SHELL_PLATE = TP / "_18_plate_pebble_E_N1_fork.3mf", "_30_plate_pebble_E_N1_mag3_fork.3mf"
LID_PLATE_SRC, LID_PLATE = TP / "_11_plate_pebble_C_lid_flipped.3mf", "_31_plate_pebble_E_lid_mag3_flipped.3mf"


def cyl(c, r, z0, z1):
    return m3.Manifold.cylinder(z1 - z0, r, r, SEG).translate((float(c[0]), float(c[1]), z0))


def loops(T, z):
    """Closed section loops of T at height z: [(points (n, 2), centre, mean radius)]."""
    sec = T.section(plane_origin=[0, 0, z], plane_normal=[0, 0, 1])
    out = []
    for d in sec.discrete:
        P = np.asarray(d)[:, :2]
        c = P.mean(0)
        out.append((P, c, float(np.linalg.norm(P - c, axis=1).mean())))
    return out


def holes(T, z, r):
    H = [c for P, c, rr in loops(T, z) if abs(rr - r) < 0.06 and len(P) > 8]
    return sorted(H, key=lambda c: (c[0], c[1]))


def outline(T, z):
    """The section's outer loop (largest)."""
    return max(loops(T, z), key=lambda l: np.ptp(l[0][:, 0]) * np.ptp(l[0][:, 1]))[0]


def seg_dist(p, P):
    A, B = P, np.roll(P, -1, axis=0)
    AB = B - A
    t = np.clip(((p - A) * AB).sum(1) / np.maximum((AB * AB).sum(1), 1e-12), 0, 1)
    return float(np.linalg.norm(A + t[:, None] * AB - p, axis=1).min())


def meat(T, z, c, r):
    """Wall round a hole of radius r at c: the nearest section boundary other than the hole's own loop, less r."""
    d = []
    for P, cc, rr in loops(T, z):
        if np.abs(np.linalg.norm(P - c, axis=1) - r).max() < 0.05:   # the hole's own loop (the section may split it)
            continue
        d.append(seg_dist(c, P))
    return min(d) - r


def main():
    S = load(SHELL_SRC)
    ST = tm(S)
    L = load(LID_SRC)
    LT = tm(L)
    old = holes(ST, 0.6, OLD_R)
    check(len(old) == 4, f"shell: {len(old)} old magnet holes found at z 0.6")
    old_l = holes(LT, -0.6, OLD_R)
    check(len(old_l) == 4 and max(np.linalg.norm(a - b) for a, b in zip(old, old_l)) < 0.02, f"lid holes {old_l} vs shell {old}")
    rim = outline(ST, 0.6)                                        # above the 0.5 bottom break
    spots, nin = [], []
    for c in old:
        k = np.argmin(np.linalg.norm(rim - c, axis=1))
        A, B = rim[k - 1], rim[(k + 1) % len(rim)]
        t = (B - A) / np.linalg.norm(B - A)
        n = np.array([t[1], -t[0]])
        if np.dot(n, c - rim[k]) < 0:
            n = -n
        nin.append(n)
        sp = c + SHIFT * n
        if c[1] < 30.0:                                           # the front pair: along the rim, towards |x| larger
            tg = t if t[0] * c[0] > 0 else -t
            sp = sp + FRONT_ARC * tg
        spots.append(sp)
    hull = S.hull()
    # shell
    S2 = S
    for c, s in zip(old, spots):
        S2 = S2 + cyl(c, OLD_R + 0.02, 0.0, OLD_H + 0.02)        # old hole filled
        S2 = S2 + (cyl(s, BOSS_R, 0.0, BOSS_H) ^ hull)            # boss grown, kept inside the shell's envelope (the
                                                                  # rim's 0.5 bottom break: smooth.py's bosses & shell_env)
    for s in spots:
        S2 = S2 - cyl(s, NEW_R, -0.01, NEW_H)
    check(len(S2.decompose()) == 1 and S2.status() == m3.Error.NoError, "shell after the magnet change")
    out_added = ((S2 - S) - hull).volume()                       # (S - hull(S) itself is ~5e-4: round-off)
    check(out_added < 1e-4, f"shell: {out_added:.2e} mm3 outside the old shell's hull")
    dv = S2.volume() - S.volume()
    # lid
    L2 = L
    for c, s in zip(old, spots):
        L2 = L2 + cyl(c, OLD_R + 0.02, -OLD_H - 0.02, 0.0)
    for s in spots:
        L2 = L2 - cyl(s, NEW_R, -NEW_H, 0.01)
    check(len(L2.decompose()) == 1 and L2.status() == m3.Error.NoError, "lid after the magnet change")
    check((L2 - L.hull()).volume() < 1e-6, "lid: material outside")
    S2T, L2T = tm(S2), tm(L2)
    m_shell = [meat(S2T, 0.6, s, NEW_R) for s in spots]
    m_shell_old = [meat(ST, 0.6, c, OLD_R) for c in old]
    m_lid = [meat(L2T, -NEW_H + 0.05, s, NEW_R) for s in spots]
    m_lid_old = [meat(LT, -OLD_H + 0.05, c, OLD_R) for c in old]
    m3d_lid = [lid_meat3d(L2T, s, NEW_R, NEW_H) for s in spots]
    m3d_lid_old = [lid_meat3d(LT, c, OLD_R, OLD_H) for c in old]
    check(min(m3d_lid) >= LID_MEAT3D_MIN, f"lid round the holes in 3D: {m3d_lid}")
    check(min(m_shell) >= MEAT_MIN and min(m_lid) >= MEAT_MIN, f"magnet meat shell {m_shell}, lid {m_lid}")
    # the bosses against what sits or moves near them: the dummies (seated) and their way in (the board, glass and adapter
    # slide in up the face: the dummy moved back down along s, up to 110)
    th = math.radians(15.0)
    s_dir = np.array([0.0, math.sin(th), math.cos(th)])
    boss_new = None
    for s in spots:
        b = cyl(s, BOSS_R, 0.0, BOSS_H) - S                       # the part that sticks into the cavity
        boss_new = b if boss_new is None else boss_new + b
    boss_old = None
    for c in old:
        b = S ^ cyl(c, OLD_BOSS_R + 0.01, 0.0, BOSS_H)            # the printed boss material round the old hole
        boss_old = b if boss_old is None else boss_old + b
    gaps = []
    # every dummy: board, glass, buttons, plugs, adapter, rods (the RTC plug's way crosses the old bores too: it is not on
    # the board when it goes in; reported, not checked)
    for p in sorted(OUT.glob("dummy-*.stl")) + [OUT / "ribs.stl", OUT / "stops.stl"]:
        f = p.name
        D = load(p)
        g_seat = D.min_gap(boss_new, 20.0)
        g_way, g_way_old = g_seat, D.min_gap(boss_old, 20.0)
        if f.startswith("dummy-"):
            for d in np.arange(0.5, 111.0, 0.5):
                Dt = D.translate(tuple(-d * s_dir))
                g_way = min(g_way, Dt.min_gap(boss_new, 20.0))
                g_way_old = min(g_way_old, Dt.min_gap(boss_old, 20.0))
        gaps.append((f, g_seat, g_way, g_way_old))
    for f, g, w, wo in gaps:
        if f == "dummy-plug-rtc.stl":
            continue
        check(g > 0.2 and w >= min(WAY_MIN, wo) - 1e-3, f"boss {g:.2f} seated / {w:.2f} on the way in from {f} (old {wo:.2f})")

    lc.tlc.export(S2, SHELL_OUT)
    lc.tlc.export(L2, LID_OUT)
    # plates: the shell into _18's project (fork kept); the lid into _11's (its mesh there is flipped 180 deg about x)
    f18 = lc.first_object_file(SHELL_PLATE_SRC, SHELL_SRC.name)
    sw = lc.swap_mesh(SHELL_PLATE_SRC, TP / SHELL_PLATE, f18, SHELL_SRC, SHELL_SRC.name, S2, SHELL_OUT.name)
    check(sw["painted_new"] >= 0.99 * sw["painted_old"], f"seam paint {sw}")
    flip = np.array([[1, 0, 0, 0], [0, -1, 0, 0], [0, 0, -1, 0]], float)
    lid_flipped_old = trimesh.Trimesh(*_tm(L.transform(flip)))
    tmp_old = OUT / "_lid-flipped-old.stl"
    lid_flipped_old.export(str(tmp_old))
    f11 = lc.first_object_file(LID_PLATE_SRC, LID_SRC.name)
    swl = lc.swap_mesh(LID_PLATE_SRC, TP / LID_PLATE, f11, tmp_old, LID_SRC.name, L2.transform(flip), LID_OUT.name + " (flipped)")
    tmp_old.unlink()

    R = ["PEBBLE MAGNETS 3 x 1 (pebble_mag3.py, 2026-12-03; user: the 2 x 1 were hard to handle)",
         f"[m] measured on the meshes. Holes D{2 * NEW_R:.1f} x {NEW_H:.1f} (magnet D{MAG_D} x {MAG_H}, glue room as before), the 4 spots "
         f"moved {SHIFT} further inside along the rim's inward normal, bosses D{2 * BOSS_R:.1f} x {BOSS_H} (were D{2 * OLD_BOSS_R:.1f}), old holes filled",
         f"the front pair also {FRONT_ARC} along the rim towards the side walls (clear of the buttons' way in)",
         "spot          old (x, y)          new (x, y)          wall round the hole: shell at z 0.6, lid at the hole's floor (2D), lid in 3D (its rounded edge): old -> new"]
    for c, s, a, b, cc, d, e, f_ in zip(old, spots, m_shell_old, m_shell, m_lid_old, m_lid, m3d_lid_old, m3d_lid):
        R.append(f"              ({c[0]:7.2f}, {c[1]:6.2f})   ({s[0]:7.2f}, {s[1]:6.2f})   {a:.2f} -> {b:.2f}, {cc:.2f} -> {d:.2f}, {e:.2f} -> {f_:.2f}")
    R.append(f"shell         {SHELL_OUT.name}: +{dv:.1f} mm3, one piece, nothing outside the old shell's hull; {SHELL_SRC.name} unchanged")
    R.append(f"lid           {LID_OUT.name}: holes {NEW_H} deep from its inner face over its rounded edge (3D wall above); {LID_SRC.name} unchanged")
    R.append("bosses        smallest gap seated / on the way in (slid back down the face up to 110), old bosses on the way in: " +
             "; ".join(f"{f} {g:.2f} / {w:.2f}, {wo:.2f}" for f, g, w, wo in gaps) +
             " (RTC plug: crosses the old holes too, so it goes on after the board)")
    R.append(f"plates        {SHELL_PLATE} (= _18 with this shell: seam paint {sw['painted_new']} of {sw['painted_old']}, fork as it was); "
             f"{LID_PLATE} (= _11 with this lid, flipped)")
    R.append("not updated   pebble-E-shell-relief-W.stl, pebble-E-shell.stl (smooth), smooth.py's own magnet numbers (still 2 x 1)")
    (OUT / "mag3-report.txt").write_text("\n".join(R) + "\n")
    print("\n".join(R))
    if "--no-views" not in sys.argv:
        view(ST, S2T, LT, L2T, old, spots)


def lid_meat3d(T, c, R, H):
    """The lid round a hole in 3D: the nearest point of its other surfaces (dense samples; the hole's own wall and floor,
    within R + 0.06, and the inner face z 0 left out) to the hole's wall and floor."""
    from scipy.spatial import cKDTree
    th = np.linspace(0, 2 * np.pi, 360, endpoint=False)
    side = np.vstack([np.c_[c[0] + R * np.cos(th), c[1] + R * np.sin(th), np.full(len(th), z)] for z in np.linspace(-0.05, -H, 25)])
    rr, tt = np.meshgrid(np.linspace(0, R, 15), th[::3])
    floor = np.c_[c[0] + (rr * np.cos(tt)).ravel(), c[1] + (rr * np.sin(tt)).ravel(), np.full(rr.size, -H)]
    C = T.triangles_center
    r = np.hypot(C[:, 0] - c[0], C[:, 1] - c[1])
    keep = (r < R + 4) & ~((r < R + 0.06) & (C[:, 2] > -H - 0.02)) & (C[:, 2] < -0.01)
    sub = T.submesh([np.nonzero(keep)[0]], append=True)
    Q, _ = trimesh.sample.sample_surface_even(sub, 400000, seed=1)
    return float(cKDTree(Q).query(np.r_[side, floor])[0].min())


def _tm(M):
    mm = M.to_mesh()
    return np.asarray(mm.vert_properties)[:, :3].astype(np.float64), np.asarray(mm.tri_verts)


def view(ST, S2T, LT, L2T, old, spots):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    pick = [0, 1]                                                  # x < 0: front, rear (sorted by x then y)
    fig, axs = plt.subplots(2, 2, figsize=(11, 10))
    for col, k in enumerate(pick):
        c = old[k]
        for row, (T0, T1, z0, z1, lab) in enumerate(((ST, S2T, 0.6, 0.6, "shell, section z 0.6"),
                                                     (LT, L2T, -OLD_H + 0.05, -NEW_H + 0.05, "lid, section at the hole's floor"))):
            ax = axs[row, col]
            for T, z, colr, ls, nm in ((T0, z0, "0.6", "--", "2 x 1 (as printed)"), (T1, z1, "k", "-", "3 x 1")):
                for i, (P, cc, rr) in enumerate(loops(T, z)):
                    if np.linalg.norm(cc - c) > 12 and np.linalg.norm(P - c, axis=1).min() > 8:
                        continue
                    Q = np.r_[P, P[:1]]
                    ax.plot(Q[:, 0], Q[:, 1], ls, color=colr, lw=1.4, label=nm if i == 0 else None)
            ax.set_xlim(c[0] - 6, c[0] + 6)
            ax.set_ylim(c[1] - 6, c[1] + 6)
            ax.set_aspect("equal")
            ax.set_title(f"{lab}: {'front' if c[1] < 30 else 'rear'} left magnet")
            ax.legend(loc="lower right", fontsize=8)
    plt.tight_layout()
    plt.savefig(OUT / "mag3-sections.png", dpi=80)


if __name__ == "__main__":
    main()
