"""Keeper C in detail (picked 2026-12-02): no fork. Two rails on the side walls hook over the PCB's bare edge strip
(|x| 10.25..12.25, outside the pin-header pads), each with two sprung tongues; the board slides up between them and the
pocket floor. The tongues set the pressure (their bending), not the print tolerance; the rails behind them are a hard
stop 0.4 off the PCB. Top: the wedge at the case top + 0.3; bottom: two lid posts under the module's lower edge.
    ~/.venvs/cad/bin/python keeper_c.py      -> images/pebble-amoled/keeper-c.png, numbers on stdout
"""
from common import *

PCB_BACK = GLASS_T0 + PCB_BACK_T
TF_BACK = GLASS_T0 + TF_T
STRIP = (10.25, CASE_W / 2)                                    # PCB edge strip, outside the header pads (8.89 + 0.9)
RAIL_GAP = 0.4                                                 # rigid rail face off the PCB back: the most play there is
RAIL_D = 2.0                                                   # rail depth in t
TONGUE = dict(L=12.0, th=1.2, w=STRIP[1] - STRIP[0] + 0.5, bump=0.7, slit=0.6, land=(1.2, 0.2))   # root low, tip up;
# the bump's flat land sits at the free tip (1.2..0.2 below it), its 45 deg ramp below that (Astra: contact further down
# the tongue doubles the force and the root strain); slit ends rounded (r 0.3) against a sharp root
PRELOAD = TONGUE["bump"] - RAIL_GAP
RAIL_S = (CASE_S0 + BTN_FROM_BOT[1] + 1.0, CASE_S1 + 0.3)      # above BOOT / RST, up to the top wedge
TONGUE_TIPS = (HOLE_S[0] + 10.0, HOLE_S[1] - 1.0)               # two per side, spread along the board
POST = dict(x=(7.5, 10.5), t=(GLASS_T0 + 0.5, GLASS_T0 + 3.5), gap=0.3)
SS = np.arange(5.0, 80.0, 0.25)


def half_w(t0, t1, s):
    cp = cavity_poly(s)
    lo, hi = 0.0, 40.0
    for _ in range(22):
        w = (lo + hi) / 2
        (lo, hi) = (w, hi) if cp is not None and cp.contains_box(-w, t0, w, t1, n=12) else (lo, w)
    return lo


# ---- numbers ----
E, I = 3500.0, TONGUE["w"] * TONGUE["th"] ** 3 / 12           # PLA / PETG-ish modulus, MPa
LC = TONGUE["L"] - TONGUE["land"][0]                          # contact: the land's lowest point (worst case)
k = 3 * E * I / LC ** 3                                        # N/mm at the contact
strain = lambda d: 1.5 * TONGUE["th"] * d / LC ** 2
rail_t = (PCB_BACK + RAIL_GAP, PCB_BACK + RAIL_GAP + RAIL_D)
lines = [f"PCB back t {PCB_BACK:.2f} (glass front {GLASS_T0:.3f} = floor {FLOOR_T:.3f} + film {FILM}); rail face t {rail_t[0]:.2f}, "
         f"back {rail_t[1]:.2f}; rail s {RAIL_S[0]:.2f}..{RAIL_S[1]:.2f}",
         f"tongue {TONGUE['L']} x {TONGUE['th']} (t) x {TONGUE['w']:.2f} (x): {k:.2f} N/mm; preload {PRELOAD:.2f} -> "
         f"{k*PRELOAD:.2f} N each, {4*k*PRELOAD:.1f} N total; bottomed out (bump flush, {TONGUE['bump']}) {k*TONGUE['bump']:.2f} N, "
         f"strain {strain(TONGUE['bump'])*100:.2f} % (PLA yields ~2-3 %); contact {LC:.1f} from the root",
         "rail's lower end: 45 deg corbel into the side wall outboard of |x| 12.75, the lip's underside chamfered 45 deg in x "
         "(the lip starts 1 above BOOT/RST), so it prints rim-down without a mid-air first layer",
         f"print tolerance +-0.2 on the gap -> preload {PRELOAD-0.2:.2f}..{PRELOAD+0.2:.2f} -> {4*k*(PRELOAD-0.2):.1f}..{4*k*(PRELOAD+0.2):.1f} N total"]
ws = [half_w(*rail_t, s) for s in (RAIL_S[0], 40.0, 60.0, RAIL_S[1] - 1.0)]
lines.append("cavity half width at the rail's depth (s rail start / 40 / 60 / top-1): " + ", ".join(f"{w:.2f}" for w in ws)
             + f"  -> rail {min(ws) - STRIP[0]:.2f}..{max(ws) - STRIP[0]:.2f} from the wall to |x| {STRIP[0]}")
zb = -np.array(POST["t"]) * S + (CASE_S0 - POST["gap"]) * C
lines.append(f"lid posts x +-{POST['x'][0]}..{POST['x'][1]}, t {POST['t'][0]:.2f}..{POST['t'][1]:.2f}, top 0.3 under the module "
             f"(s {CASE_S0 - POST['gap']:.2f}): world z {zb[1]:.2f}..{zb[0]:.2f} above the rim (+ lid {2.25})")
t0 = TF_BACK + 0.3
for T in (8.0, 10.0):
    for wmin in (30, 34, 38):
        best = run = 0
        for s in np.arange(5.0, 80.0, 0.5):
            ok = 2 * half_w(t0, t0 + T, s) >= wmin and (-(t0 + T) * S + s * C) >= 0.5
            run = run + 1 if ok else 0; best = max(best, run)
        lines.append(f"battery behind C (t from {t0:.2f}): {T:.0f} x {wmin} x {best * 0.5:.1f}")
print("\n".join(lines))
(OUT / "keeper-c-numbers.txt").write_text("\n".join(lines) + "\n")

# ---- sheet ----
fig, axs = plt.subplots(1, 3, figsize=(20, 10), gridspec_kw=dict(width_ratios=[1, 0.9, 1.1]))
# (a) back view
ax = axs[0]
ax.add_patch(Rectangle((-CASE_W / 2, CASE_S0), CASE_W, CASE_L, fc="#2f3a33", ec="k", lw=0.6))
for sx in (-1, 1):
    ax.add_patch(Rectangle((sx * 8.89 - 0.9, CASE_S0 + 3.4), 1.8, 48.86, fc="none", ec="#999", lw=0.4, ls=":"))
    for hs in HOLE_S:
        ax.add_patch(Circle((sx * HOLE_DX / 2, hs), STANDOFF_D / 2, fc="#c9a227", ec="k", lw=0.5))
    ax.add_patch(Rectangle((sx * BTN_X[0] if sx > 0 else -BTN_X[1], CASE_S0 + BTN_FROM_BOT[0]), BTN_X[1] - BTN_X[0],
                           BTN_FROM_BOT[1] - BTN_FROM_BOT[0], fc="#b33", ec="k", lw=0.4))
ax.add_patch(Rectangle((TF_X[0], CASE_S1 - TF_FROM_TOP[1]), 12, 5.4, fc="#999", ec="k", lw=0.4))
ax.add_patch(Rectangle((BATHDR_X[0], CASE_S0 + BATHDR_FROM_BOT[0]), 7.2, 5.3, fc="#eee", ec="k", lw=0.4))
ax.add_patch(Rectangle((-USB_W / 2, CASE_S0 - USB_PROUD), USB_W, 7.4, fc="#bbb", ec="k", lw=0.4))
ax.add_patch(Rectangle((-6, CASE_S0 - PLUG_REACH), 12, PLUG_REACH - USB_PROUD, fc="#6b3f8f", ec="k", lw=0.4, alpha=0.6))
wr = np.array([half_w(*rail_t, s) for s in SS])
ax.plot(np.where(wr > 1, wr, np.nan), SS, "k", lw=1.2); ax.plot(-np.where(wr > 1, wr, np.nan), SS, "k", lw=1.2)
for sx in (-1, 1):
    xo = [float(np.interp(s, SS, wr)) + 1 for s in RAIL_S]
    ax.add_patch(Polygon([(sx * xo[0], RAIL_S[0]), (sx * STRIP[0], RAIL_S[0]), (sx * STRIP[0], RAIL_S[1]), (sx * xo[1], RAIL_S[1])],
                         fc="#5fae6e", ec="k", lw=0.6, alpha=0.85))
    for tip in TONGUE_TIPS:
        x0 = STRIP[0]; x1 = STRIP[0] + TONGUE["w"]
        ax.add_patch(Rectangle((min(sx * x0, sx * x1), tip - TONGUE["L"]), TONGUE["w"], TONGUE["L"], fc="#a7e0b0", ec="k", lw=0.6))
        ax.add_patch(Rectangle((min(sx * (x1), sx * (x1 + TONGUE["slit"])), tip - TONGUE["L"]), TONGUE["slit"],
                               TONGUE["L"] + TONGUE["slit"], fc="w", ec="k", lw=0.3))
        ax.add_patch(Rectangle((min(sx * x0, sx * (x1 + TONGUE["slit"])), tip), TONGUE["w"] + TONGUE["slit"], TONGUE["slit"],
                               fc="w", ec="k", lw=0.3))
        ax.add_patch(Rectangle((min(sx * x0, sx * x1), tip - 2.5), TONGUE["w"], 2.0, fc="#2d7a3a", ec="none"))
    ax.add_patch(Rectangle((min(sx * POST["x"][0], sx * POST["x"][1]), 3.0), 3.0, CASE_S0 - POST["gap"] - 3.0, fc="#e0b05a",
                           ec="k", lw=0.5, hatch="..", alpha=0.8))
ax.text(0, CASE_S0 - PLUG_REACH + 1, "plug", ha="center", fontsize=7, color="w")
ax.set_aspect("equal"); ax.set_xlim(-26, 26); ax.set_ylim(0, 82); ax.invert_xaxis(); ax.grid(alpha=0.15)
ax.set_title("back view (from behind): rails (green), tongues (light, bump dark), lid posts (ochre)\n"
             "rails stop above BOOT/RST; nothing over the middle of the board", fontsize=9)
ax.set_xlabel("x (seen from behind)"); ax.set_ylabel("s")

# (b) horizontal section through the upper tongue's bump
ax = axs[1]
s0 = TONGUE_TIPS[1] - 1.5
for p in loops(sb, [0, 0, s0], [0, 0, 1], [0, 1]):
    ax.plot(p[:, 0], p[:, 1], "k", lw=1.0)
ax.add_patch(Rectangle((-CASE_W / 2, GLASS_T0), CASE_W, MOD_T, fc="#2f3a33", ec="k", lw=0.5, label="module 4.0"))
ax.add_patch(Rectangle((-CASE_W / 2, PCB_BACK - 1.6), CASE_W, 1.6, fc="#c7c35a", ec="k", lw=0.5, label="PCB (5.75 from the glass)"))
ax.add_patch(Rectangle((-CASE_W / 2, FLOOR_T), CASE_W, FILM, fc="#f0f", ec="none", label="film 0.1"))
ax.add_patch(Rectangle((TF_X[0], PCB_BACK), 12, TF_T - PCB_BACK_T, fc="#999", ec="k", lw=0.4, alpha=0.6, label="TF slot"))
for sx in (-1, 1):
    ax.add_patch(Rectangle((sx * TUBE_CC / 2 - ROD_W / 2, GLASS_T0 - ROD_H), ROD_W, ROD_H, fc="#9fd3e6", ec="k", lw=0.4))
    w = half_w(*rail_t, s0)
    xs = sorted([sx * (STRIP[0] + TONGUE["w"] + TONGUE["slit"]), sx * (w + 0.5)])
    ax.add_patch(Rectangle((xs[0], rail_t[0]), xs[1] - xs[0], RAIL_D, fc="#5fae6e", ec="k", lw=0.5,
                           label="rail (rigid, 0.4 off)" if sx > 0 else None))
    xt = sorted([sx * STRIP[0], sx * (STRIP[0] + TONGUE["w"])])
    ax.add_patch(Rectangle((xt[0], rail_t[0]), xt[1] - xt[0], TONGUE["th"], fc="#a7e0b0", ec="k", lw=0.5,
                           label="tongue 1.2" if sx > 0 else None))
    ax.add_patch(Rectangle((xt[0], rail_t[0] - TONGUE["bump"]), xt[1] - xt[0], TONGUE["bump"], fc="#2d7a3a", ec="k", lw=0.4,
                           label=f"bump {TONGUE['bump']} (preload {PRELOAD:.1f})" if sx > 0 else None))
bw = 34.0
ax.add_patch(Rectangle((-bw / 2, TF_BACK + 0.3), bw, 8.0, fc="#ddd", ec="k", lw=0.5, ls="--", label="battery 8 x 34"))
ax.set_aspect("equal"); ax.set_xlim(-26, 26); ax.set_ylim(46, -4); ax.grid(alpha=0.15); ax.legend(fontsize=7, loc="lower center")
ax.set_title(f"horizontal section at s {s0:.1f} (through the upper bumps); t down", fontsize=9)
ax.set_xlabel("x (seen from above)"); ax.set_ylabel("t")

# (c) side section through the edge strip, x = 11.25
ax = axs[2]
xc = (STRIP[0] + STRIP[1]) / 2
for p in loops(sb, [xc, 0, 0], [1, 0, 0], [1, 2]):
    ax.plot(p[:, 0], p[:, 1], "k", lw=1.0)
ax.add_patch(Rectangle((GLASS_T0, CASE_S0), MOD_T, CASE_L, fc="#2f3a33", ec="k", lw=0.5))
ax.add_patch(Rectangle((PCB_BACK - 1.6, CASE_S0), 1.6, CASE_L, fc="#c7c35a", ec="k", lw=0.5))
ax.add_patch(Rectangle((rail_t[0], RAIL_S[0]), RAIL_D, RAIL_S[1] - RAIL_S[0], fc="#5fae6e", ec="k", lw=0.5, alpha=0.5))
for tip in TONGUE_TIPS:
    r = tip - TONGUE["L"]
    ax.add_patch(Rectangle((rail_t[0], r), TONGUE["th"], TONGUE["L"], fc="#a7e0b0", ec="k", lw=0.5))
    ax.add_patch(Rectangle((rail_t[0] + TONGUE["th"], r), RAIL_D - TONGUE["th"], TONGUE["L"] + TONGUE["slit"], fc="w", ec="k", lw=0.3))
    b = rail_t[0] - TONGUE["bump"]
    l0, l1 = tip - TONGUE["land"][0], tip - TONGUE["land"][1]
    ax.add_patch(Polygon([(rail_t[0], l0 - TONGUE["bump"]), (b, l0), (b, l1), (rail_t[0], l1)],
                         fc="#2d7a3a", ec="k", lw=0.4))
ax.add_patch(Rectangle((POST["t"][0], 0), POST["t"][1] - POST["t"][0], CASE_S0 - POST["gap"], fc="#e0b05a", ec="k", lw=0.5,
                       hatch="..", alpha=0.6))
ax.axhline(CASE_S1 + 0.3, color="r", lw=0.6, ls="--"); ax.text(30, CASE_S1 + 0.8, "top wedge (case top + 0.3)", fontsize=7, color="r")
ax.set_aspect("equal"); ax.set_xlim(-3, 48); ax.set_ylim(0, 82); ax.grid(alpha=0.15)
ax.set_title(f"side section x {xc:.2f} (edge strip): tongues root low, tip up, bump ramp faces the board coming up;\n"
             "lid post (vertical in the world, drawn along s) stops it sliding out", fontsize=9)
ax.set_xlabel("t"); ax.set_ylabel("s")
fig.tight_layout(); fig.savefig(OUT / "keeper-c.png", dpi=110)
print("wrote", OUT / "keeper-c.png")
