"""Small pebble: board keeper variants (concept). Back views (seen from behind, as keeper-views.png) at the keeper's
depth, the scaled shell's wall there, and a horizontal section through the board at the upper standoffs.
  A  round E's frame fork, pads on the 4 standoff tops, ribs on the side walls behind it (sand the pads to fit)
  B  a carrier frame screwed to the 4 standoffs (M2), the board + carrier slide in as one; ribs behind its wings
  C  no fork: two rails on the side walls hook over the PCB's edge strip (outside the pin-header holes), the board
     slides up between them and the pocket floor
    ~/.venvs/cad/bin/python keeper.py      -> images/pebble-amoled/keeper-variants.png, battery room on stdout
"""
from common import *

SB = (CASE_S0, CASE_S1)
HS = HOLE_S
TFS = (CASE_S1 - TF_FROM_TOP[1], CASE_S1 - TF_FROM_TOP[0])
BHS = (CASE_S0 + BATHDR_FROM_BOT[0], CASE_S0 + BATHDR_FROM_BOT[1])
PCB_BACK = GLASS_T0 + PCB_BACK_T                               # measured 5.75
ST_TOP = GLASS_T0 + STANDOFF_T
SS = np.arange(5.0, 80.0, 0.5)


def wall_x(t0, t1):
    """Half width of the cavity over t0..t1, per s."""
    out = []
    for s in SS:
        cp = cavity_poly(s)
        lo, hi = 0.0, 40.0
        for _ in range(22):
            w = (lo + hi) / 2
            (lo, hi) = (w, hi) if cp is not None and cp.contains_box(-w, t0, w, t1, n=12) else (lo, w)
        out.append(lo)
    return np.array(out)


def board(ax):
    ax.add_patch(Rectangle((-CASE_W / 2, SB[0]), CASE_W, CASE_L, fc="#2f3a33", ec="k", lw=0.6))
    for sx in (-1, 1):
        ax.add_patch(Rectangle((sx * 8.89 - 0.9, SB[0] + 3.4), 1.8, 48.26 + 0.6, fc="none", ec="#777", lw=0.4, ls=":"))
        for hs in HS:
            ax.add_patch(Circle((sx * HOLE_DX / 2, hs), STANDOFF_D / 2, fc="#c9a227", ec="k", lw=0.5))
        ax.add_patch(Rectangle((sx * BTN_X[0] if sx > 0 else -BTN_X[1], SB[0] + BTN_FROM_BOT[0]), BTN_X[1] - BTN_X[0],
                               BTN_FROM_BOT[1] - BTN_FROM_BOT[0], fc="#b33", ec="k", lw=0.4))
    ax.add_patch(Rectangle((TF_X[0], TFS[0]), TF_X[1] - TF_X[0], TFS[1] - TFS[0], fc="#999", ec="k", lw=0.4))
    ax.add_patch(Rectangle((BATHDR_X[0], BHS[0]), BATHDR_X[1] - BATHDR_X[0], BHS[1] - BHS[0], fc="#eee", ec="k", lw=0.4))
    ax.add_patch(Rectangle((-USB_W / 2, SB[0] - USB_PROUD), USB_W, 7.4, fc="#bbb", ec="k", lw=0.4))
    ax.add_patch(Rectangle((-USB_W / 2 + 1, SB[0] - PLUG_REACH), USB_W - 2, PLUG_REACH - USB_PROUD, fc="#6b3f8f", ec="k",
                           lw=0.4, alpha=0.7))
    e = CASE_S1 - ESP_FROM_TOP
    ax.add_patch(Polygon([(0, e - 5), (5, e), (0, e + 5), (-5, e)], fc="#444", ec="k", lw=0.4))


def outline(ax, wx, label):
    w = np.where(wx > 1, wx, np.nan)                          # no closed cavity loop where the old rim notch cuts it
    ax.plot(w, SS, color="k", lw=1.2); ax.plot(-w, SS, color="k", lw=1.2)
    ax.text(0, 2, label, ha="center", fontsize=7)


def frame(ax, wx, col, s_lo, s_hi, inner_x, alpha=0.75):
    """A frame from wall to wall (0.5 inside), bars over each standoff row, side bars outside the pin-header rows."""
    w = lambda s: float(np.interp(s, SS, wx)) - 0.5
    for s0, s1 in s_lo + s_hi:
        xs = [w(s0), w(s1)]
        ax.add_patch(Polygon([(-xs[0], s0), (xs[0], s0), (xs[1], s1), (-xs[1], s1)], fc=col, ec="k", lw=0.5, alpha=alpha))
    s0, s1 = s_lo[0][1], s_hi[0][0]
    for sx in (-1, 1):
        ax.add_patch(Polygon([(sx * inner_x, s0), (sx * w(s0), s0), (sx * w(s1), s1), (sx * inner_x, s1)],
                             fc=col, ec="k", lw=0.5, alpha=alpha))


def ribs(ax, wx, spans, depth=3.0):
    for s0, s1 in spans:
        for sx in (-1, 1):
            x0 = [float(np.interp(s, SS, wx)) for s in (s0, s1)]
            ax.add_patch(Polygon([(sx * (x0[0] + 1), s0), (sx * (x0[0] - depth), s0), (sx * (x0[1] - depth), s1),
                                  (sx * (x0[1] + 1), s1)], fc="#d9cbb0", ec="k", lw=0.5, hatch="///"))


fig, axs = plt.subplots(1, 4, figsize=(22, 9.5), gridspec_kw=dict(width_ratios=[1, 1, 1, 1.1]))
T_FORK = (ST_TOP + 1.5, ST_TOP + 1.5 + 2.5)                    # A: pads 1.5 (round E), fork 2.5
T_CAR = (ST_TOP, ST_TOP + 2.0)                                 # B: carrier on the standoffs
T_RAIL = (PCB_BACK + 0.1, PCB_BACK + 0.1 + 2.0)                # C: rail lip behind the PCB's edge strip
WA, WB, WC = wall_x(*T_FORK), wall_x(*T_CAR), wall_x(*T_RAIL)
LOW_BAR = (SB[0] + 7.0, BHS[0] - 0.4)                          # under the battery header, above the buttons / port

# A
ax = axs[0]; board(ax)
frame(ax, WA, "#e08a3a", [LOW_BAR], [(HS[1] - 2.5, HS[1] + 3.0)], 8.89 + 1.3)
for sx in (-1, 1):
    for hs in HS:
        ax.add_patch(Rectangle((sx * 5.95 - 2.05, hs - 2.0), 4.1, 4.0, fc="#ffb060", ec="k", lw=0.6))
ribs(ax, WA, [(LOW_BAR[0] - 1, LOW_BAR[1]), (HS[1] - 2.5, HS[1] + 3.0)])
outline(ax, WA, f"wall at the fork's depth t {T_FORK[0]:.1f}..{T_FORK[1]:.1f}")
ax.set_title("A  fork, pads on the standoffs (round E)\nwindow over TF + battery header; sand pads to fit", fontsize=9)
# B
ax = axs[1]; board(ax)
frame(ax, WB, "#4a90c8", [(HS[0] - 2.5, HS[0] + 2.5)], [(HS[1] - 2.5, HS[1] + 2.5)], 8.89 + 1.3)
for sx in (-1, 1):
    for hs in HS:
        ax.add_patch(Circle((sx * HOLE_DX / 2, hs), 1.1, fc="w", ec="k", lw=0.6))
ribs(ax, WB, [(HS[0] - 2.5, HS[0] + 2.5), (HS[1] - 2.5, HS[1] + 2.5)])
outline(ax, WB, f"wall at the carrier's depth t {T_CAR[0]:.1f}..{T_CAR[1]:.1f}")
ax.set_title("B  carrier screwed to the standoffs (4 x M2)\nbars clear of TF; lower bar over the battery header!", fontsize=9)
# C
ax = axs[2]; board(ax)
rail_s = (SB[0] + BTN_FROM_BOT[1] + 1.0, SB[1] + 0.3)
for sx in (-1, 1):
    x0 = [float(np.interp(s, SS, WC)) for s in rail_s]
    ax.add_patch(Polygon([(sx * (x0[0] + 1), rail_s[0]), (sx * 10.25, rail_s[0]), (sx * 10.25, rail_s[1]),
                          (sx * (x0[1] + 1), rail_s[1])], fc="#5fae6e", ec="k", lw=0.6, alpha=0.8))
outline(ax, WC, f"wall at the rails' depth t {T_RAIL[0]:.1f}..{T_RAIL[1]:.1f}")
ax.set_title("C  rails over the PCB's edge strip (|x| 10.25..12.25)\nno fork; board slides up into them; nothing to sand",
             fontsize=9)
for ax in axs[:3]:
    ax.set_aspect("equal"); ax.set_xlim(-26, 26); ax.set_ylim(0, 82); ax.grid(alpha=0.15)
    ax.invert_xaxis()                                          # seen from behind
    ax.set_xlabel("x (seen from behind)")

# horizontal section at the upper standoffs: stack depth per variant
ax = axs[3]
s0 = HS[1]
L = loops(sb, [0, 0, s0], [0, 0, 1], [0, 1])
for p in L:
    ax.plot(p[:, 0], p[:, 1], color="k", lw=1.0)
ax.add_patch(Rectangle((-CASE_W / 2, GLASS_T0), CASE_W, MOD_T, fc="#2f3a33", ec="k", lw=0.5))
for sx in (-1, 1):
    ax.add_patch(Rectangle((sx * HOLE_DX / 2 - STANDOFF_D / 2, PCB_BACK), STANDOFF_D, STANDOFF_T - PCB_BACK_T, fc="#c9a227", ec="k", lw=0.4))
    ax.add_patch(Rectangle((sx * TUBE_CC / 2 - ROD_W / 2, GLASS_T0 - ROD_H), ROD_W, ROD_H, fc="#9fd3e6", ec="k", lw=0.4))
ax.add_patch(Rectangle((TF_X[0], PCB_BACK), 12, TF_T - PCB_BACK_T, fc="#999", ec="k", lw=0.4, alpha=0.5))
w = float(np.interp(s0, SS, WA))
ax.add_patch(Rectangle((-w + 0.5, T_FORK[0]), 2 * w - 1, 2.5, fc="#e08a3a", ec="k", lw=0.4, alpha=0.6, label="A fork"))
w = float(np.interp(s0, SS, WB))
ax.add_patch(Rectangle((-w + 0.5, T_CAR[0]), 2 * w - 1, 2.0, fc="#4a90c8", ec="k", lw=0.4, alpha=0.5, label="B carrier"))
for sx in (-1, 1):
    w = float(np.interp(s0, SS, WC))
    ax.add_patch(Rectangle((min(sx * 10.25, sx * (w + 1)), T_RAIL[0]), abs(w + 1 - 10.25), 2.0, fc="#5fae6e", ec="k",
                           lw=0.4, alpha=0.8, label="C rail" if sx > 0 else None))
ax.set_aspect("equal"); ax.set_xlim(-27, 27); ax.set_ylim(48, -4); ax.grid(alpha=0.15); ax.legend(fontsize=7)
ax.set_title(f"horizontal section at the upper standoffs (s {s0:.1f}); t down", fontsize=9)
ax.set_xlabel("x (seen from above)"); ax.set_ylabel("t")
fig.tight_layout()
fig.savefig(OUT / "keeper-variants.png", dpi=110)

# battery room behind each variant
for name, t0 in (("A", T_FORK[1] + 0.3), ("B", T_CAR[1] + 0.3), ("C", GLASS_T0 + TF_T + 0.3)):
    rows = []
    for T in (6.0, 8.0, 10.0):
        ws = np.array([2 * x for x in wall_x(t0, t0 + T)])
        zlow = -(t0 + T) * S + SS * C
        for wmin in (30, 34, 38):
            ok = (ws >= wmin) & (zlow >= 0.5)
            run, best = 0, 0
            for v in ok:
                run = run + 1 if v else 0
                best = max(best, run)
            rows.append(f"{T:.0f} x {wmin} x {best*0.5:.1f}")
    print(f"battery behind {name} (t from {t0:.2f}): " + ", ".join(rows))
print("wrote", OUT / "keeper-variants.png")
