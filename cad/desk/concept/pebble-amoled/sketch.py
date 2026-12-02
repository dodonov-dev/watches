"""Small pebble for the AMOLED board: side sections, front views and logo sizes (concept, true geometry).
    ~/.venvs/cad/bin/python sketch.py      -> images/pebble-amoled/sketch-*.png, sketch-numbers.txt
"""
from common import *

# ---- numbers ----
lines = []
P = lambda *a: lines.append(" ".join(str(x) for x in a))
bb = st.bounds
P(f"scale {K}: shell {bb[1,0]-bb[0,0]:.1f} W x {bb[1,1]:.1f} D x {bb[1,2]:.2f} H (+ lid {3*K:.2f})")
P(f"slots s {SLOT_S0:.2f}..{SLOT_S1:.2f} ({SLOT_L:.2f}), x +-{TUBE_CC/2:.2f}; AA s {AA_S1-AA_L:.2f}..{AA_S1:.2f}; "
  f"case s {CASE_S0:.2f}..{CASE_S1:.2f}; port end {CASE_S0-USB_PROUD:.2f}; plug end >= {CASE_S0-PLUG_REACH:.2f}")
P(f"glass front t {GLASS_T0:.3f}; case back {GLASS_T0+MOD_T:.2f}; standoffs {GLASS_T0+STANDOFF_T:.2f}; TF {GLASS_T0+TF_T:.2f}")
# room above the board: the case's top corners against the cavity
# the scaled glass pocket is the LCD glass's (31.2 x 0.75 = 23.4 wide): test behind its side steps (0.9) and on the floor
for s in (CASE_S0 + 1, 40.0, CASE_S1 - 1, CASE_S1, CASE_S1 + 0.5, CASE_S1 + 1.0, CASE_S1 + 2.0, CASE_S1 + 3.0):
    cp = cavity_poly(s)
    ok1 = cp is not None and cp.contains_box(-CASE_W / 2, GLASS_T0 + 0.95, CASE_W / 2, GLASS_T0 + MOD_T)
    ok2 = cp is not None and cp.contains_box(-CASE_W / 2 + 1.2, GLASS_T0 + 0.01, CASE_W / 2 - 1.2, GLASS_T0 + MOD_T)
    P(f"case at s {s:.2f}: full width behind the steps {ok1}, 1.2 in from its edges on the floor {ok2}")
# battery room: centred box [x +-w/2, t0..t0+T, s0..s1], above z 0.5 at its back-bottom edge, below the case's top
SS = np.arange(2.0, 84.0, 0.5)
CAV = {s: cavity_poly(s) for s in SS}


def max_w(s, t0, t1):
    cp = CAV.get(round(s * 2) / 2)
    if cp is None:
        return 0.0
    lo, hi = 0.0, 60.0
    for _ in range(30):
        w = (lo + hi) / 2
        (lo, hi) = (w, hi) if cp.contains_box(-w / 2, t0, w / 2, t1) else (lo, w)
    return lo


bat_rows = []
for name, t0 in (("A pads + fork 2.5 (fork back + 0.3)", GLASS_T0 + STANDOFF_T + 1.5 + 2.5 + 0.3),
                 ("B screwed carrier 2.0 (+ 0.3)", GLASS_T0 + STANDOFF_T + 2.0 + 0.3)):
    for T in (5.0, 6.0, 8.0, 10.0):
        t1 = t0 + T
        ws = np.array([max_w(s, t0, t1) for s in SS])
        zlow = -t1 * S + SS * C                                 # the box's back-bottom edge, world z
        best = None
        for wmin in (20, 25, 30, 34, 38):
            ok = (ws >= wmin) & (zlow >= 0.5)
            # longest run
            run, b0, bl = 0, None, (0, None)
            for i, v in enumerate(ok):
                run = run + 1 if v else 0
                if run > bl[0]:
                    bl = (run, i - run + 1)
            if bl[0]:
                h = bl[0] * 0.5
                best = (wmin, h, SS[bl[1]]) if best is None or wmin * h > best[0] * best[1] else best
                bat_rows.append((name, T, wmin, h, SS[bl[1]]))
        P(f"battery behind {name}, t {t0:.2f}..{t1:.2f} (T {T}): " +
          ", ".join(f"{w} x {h:.1f}" for (n, TT, w, h, _) in bat_rows if n == name and TT == T))

# ---- logo room: letters between FRONT_LOGO_RIM 3.0 above the rim and 0.2 + stencil margin 1.0 below the case ----
LOGO_TOP = CASE_S0 - 0.2 - 1.0
logo_h_max = LOGO_TOP - 3.0
P(f"logo: letters' top s {LOGO_TOP:.2f}, room {logo_h_max:.2f} high -> up to {logo_h_max/hw.LETTERS_ASPECT:.1f} wide "
  f"(big pebble 14.0 = {14/66*100:.0f}% of its width; 10.5 / 12 / 14 here = "
  f"{10.5/(bb[1,0]-bb[0,0])*100:.0f} / {12/(bb[1,0]-bb[0,0])*100:.0f} / {14/(bb[1,0]-bb[0,0])*100:.0f}%)")
print("\n".join(lines))
(OUT / "sketch-numbers.txt").write_text("\n".join(lines) + "\n")

# ================= sheet 1: side sections + front view, both pebbles =================
big = trimesh.load(DESK / "out-smooth" / "pebble" / "shell.stl"); big.apply_transform(R)


def draw_section(ax, mesh, x, **kw):
    for p in loops(mesh, [x, 0, 0], [1, 0, 0], [1, 2]):
        ax.plot(p[:, 0], p[:, 1], **kw)


fig, axs = plt.subplots(1, 4, figsize=(22, 9), gridspec_kw=dict(width_ratios=[1, 1, 1.05, 1.05]))
LID_T = 3.0 * K


def rim_lines(ax, D, lid):
    # the rim (world z 0) and the lid's foot in the body frame: s = t tan15 + z / cos15
    tt = np.array([-2, D + 2])
    ax.plot(tt, tt * S / C, color="0.4", lw=0.8, ls="--")
    ax.plot(tt, tt * S / C - lid / C, color="0.6", lw=0.8, ls=":")


# (a) small, section at x = 0
ax = axs[0]
draw_section(ax, sb, 0.0, color="k", lw=1.2)
draw_section(ax, sb, TUBE_CC / 2, color="0.55", lw=0.8)
rim_lines(ax, 45, LID_T)
ax.add_patch(Rectangle((GLASS_T0, CASE_S0), MOD_T, CASE_L, fc="#3d5a45", ec="k", lw=0.6, label="AMOLED module 4.0"))
for hs in HOLE_S:
    ax.add_patch(Rectangle((GLASS_T0 + MOD_T, hs - 1.75), STANDOFF_T - MOD_T, 3.5, fc="#c9a227", ec="k", lw=0.5))
ax.add_patch(Rectangle((GLASS_T0 + MOD_T, CASE_S1 - 25.7), TF_T - MOD_T, 5.4, fc="#8a8a8a", ec="k", lw=0.5, label="TF slot (9.43)"))
ax.add_patch(Rectangle((GLASS_T0 + MOD_T - 1.6 - PLUG_TH / 2 + 1.6, CASE_S0 - PLUG_REACH), PLUG_TH, PLUG_REACH,
                       fc="#6b3f8f", ec="k", lw=0.5, alpha=0.8, label="USB-C plug + bend, 10 (thickness assumed)"))
ax.add_patch(Rectangle((GLASS_T0 - ROD_H, SLOT_S0 + 0.1), ROD_H, ROD_L, fc="#9fd3e6", ec="k", lw=0.5, label="rod 6 x 3 (x +-6.75)"))
# USB opening in the back wall (world z 2.5..8, at the back)
yb = 45.0
for z in (USB_SLOT[2], USB_SLOT[2] + USB_SLOT[1]):
    t = yb * C - z * S; s_ = yb * S + z * C
    ax.plot([t - 4, t + 1], [s_ - 4 * S / C, s_ + S / C], color="#d0601a", lw=2)
ax.set_title(f"small pebble ({K}): section x 0 (black), x 6.75 tube (grey)")
ax.legend(loc="upper right", fontsize=7)

# (b) big, section x 0, same scale
ax = axs[1]
draw_section(ax, big, 0.0, color="k", lw=1.2)
draw_section(ax, big, 9.0, color="0.55", lw=0.8)
rim_lines(ax, 60, 3.0)
ax.add_patch(Rectangle((BIG_FLOOR_T, 16.8), 9.15, 78.85, fc="#3d5a45", ec="k", lw=0.6))
ax.add_patch(Rectangle((BIG_FLOOR_T - 4, 24.8), 4, 66.65, fc="#9fd3e6", ec="k", lw=0.5))
ax.set_title("big pebble (LCD 3.16, round E), x 0 and x 9, same scale")

for ax in axs[:2]:
    ax.set_aspect("equal"); ax.set_xlim(-6, 62); ax.set_ylim(-6, 112); ax.grid(alpha=0.2)
    ax.set_xlabel("t (into the body)"); ax.set_ylabel("s (up the face)")


def front_view(ax, mesh, slots, logo_w, logo_s1, case=None, title=""):
    V = mesh.vertices
    ss, xl, xr = [], [], []
    for sv in np.arange(V[:, 2].min() + 0.05, V[:, 2].max() - 0.02, 0.5):
        L = loops(mesh, [0, 0, sv], [0, 0, 1], [0, 1])
        if L:
            xx = np.concatenate([p[:, 0] for p in L])
            ss.append(sv); xl.append(xx.min()); xr.append(xx.max())
    ax.fill(np.r_[xl, xr[::-1]], np.r_[ss, ss[::-1]], fc="#efe9dc", ec="k", lw=1.0)
    for (x0, x1, s0, s1) in slots:
        ax.add_patch(Rectangle((x0, s0), x1 - x0, s1 - s0, fc="#7fc8a9", ec="k", lw=0.5))
    if case:
        ax.add_patch(Rectangle((case[0], case[2]), case[1] - case[0], case[3] - case[2], fill=False, ec="0.4", ls="--", lw=0.8))
    for w, col in logo_w:
        h = hw.LETTERS_ASPECT * w
        for p in map(np.asarray, hw.letters_mm(w)):
            ax.add_patch(Polygon(np.c_[p[:, 0], p[:, 1] + logo_s1 - h / 2], closed=True, fc=col, ec="none", alpha=0.8))
    ax.set_aspect("equal"); ax.set_title(title); ax.grid(alpha=0.2)


# (c) small front view (seen along t), logo 12 (relatively larger than 14 x 0.75 = 10.5)
front_view(axs[2], sb, [(s * TUBE_CC / 2 - SLOT_W / 2, s * TUBE_CC / 2 + SLOT_W / 2, SLOT_S0, SLOT_S1) for s in (-1, 1)],
           [(12.0, "#555")], LOGO_TOP, (-CASE_W / 2, CASE_W / 2, CASE_S0, CASE_S1),
           f"small: front (along t); slots 6.1 x {SLOT_L:.1f} c-c 13.5; logo 12")
axs[2].set_xlim(-36, 36); axs[2].set_ylim(-6, 112)
# (d) big front view
front_view(axs[3], big, [(s * 9 - 4.05, s * 9 + 4.05, 24.7, 91.55) for s in (-1, 1)], [(14.0, "#555")],
           17.925 - 0.2 - 1.0, (-33.35 / 2, 33.35 / 2, 16.8, 95.65), "big: front; slots 8.1 x 66.85 c-c 18; logo 14")
axs[3].set_xlim(-36, 36); axs[3].set_ylim(-6, 112)
fig.tight_layout()
fig.savefig(OUT / "sketch-sections.png", dpi=110)

# ================= sheet 2: logo sizes on the small one =================
fig, axs = plt.subplots(1, 3, figsize=(15, 7))
for ax, w in zip(axs, (10.5, 12.0, 14.0)):
    front_view(ax, sb, [(s * TUBE_CC / 2 - SLOT_W / 2, s * TUBE_CC / 2 + SLOT_W / 2, SLOT_S0, SLOT_S1) for s in (-1, 1)],
               [(w, "#555")], LOGO_TOP, None,
               f"logo {w} ({w/(bb[1,0]-bb[0,0])*100:.0f}% of the width; big: 21%)")
    ax.set_xlim(-27, 27); ax.set_ylim(-3, 84)
fig.tight_layout()
fig.savefig(OUT / "sketch-logo.png", dpi=110)
print("wrote", OUT)
