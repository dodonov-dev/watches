#!/usr/bin/env python3
"""Round 9 study (surface level, no CAD build): a wavy seam z(y) between a black body and an ivory cup, the logo moved
into the cup's front. Variants of the seam curve; per variant: the logo's feasible place (stencil pocket flanks, LEDs' room
over the cast and clear of the board), the body printed seam-down (where the rim hangs in the air, how steep the S is),
renders (side silhouette with the seam, front and three-quarter clay views in black over ivory with the logo marked).

  ~/.venvs/cad/bin/python cad/desk/concept/rolypoly_seam_r9.py [out dir]   (default images/rolypoly-r9)
"""
import sys, math, json, pathlib
HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import numpy as np
import rolypoly as rp
import housing as hw

OUT = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else HERE.parent.parent.parent / "images" / "rolypoly-r9"
OUT.mkdir(parents=True, exist_ok=True)
BLACK, IVORY, GLOW = (38, 38, 42), (233, 226, 211), (255, 170, 60)
CAST_TOP = 17.0
LOGO_MIN_FLANK = 15.0          # the stencil pocket's flanks at least this far from its axis (round 8: 26)


def smooth(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


def tanhlike(t, k=2.6):
    t = np.clip(t, 0, 1)
    f = lambda u: 0.5 * (1 + np.tanh(k * (2 * u - 1)))
    return (f(t) - f(0.0)) / (f(1.0) - f(0.0))


# seam: z_back behind y_lo, z_front in front of y_hi (y_hi < y_lo: the front is -y), the S in between
VARIANTS = {
    "A gentle S": dict(z_front=31.0, z_back=22.0, y_hi=-4.0, y_lo=12.0, curve="smooth"),
    "B steep S": dict(z_front=31.0, z_back=22.0, y_hi=-3.0, y_lo=6.0, curve="smooth"),
    "C tanh S": dict(z_front=31.0, z_back=22.0, y_hi=-5.0, y_lo=11.0, curve="tanh"),
    "D sketch-like": dict(z_front=31.0, z_back=19.0, y_hi=-4.0, y_lo=12.0, curve="smooth"),   # back as low as the cast allows
    # (tried: front 28 / back 20 with the cast down to 15: no room for the 14 mm logo between the cast and the rim)
}


def seam_z(y, v):
    t = (v["y_lo"] - np.asarray(y, float)) / (v["y_lo"] - v["y_hi"])
    s = smooth(t) if v["curve"] == "smooth" else tanhlike(t)
    return v["z_back"] + (v["z_front"] - v["z_back"]) * s


def max_slope_deg(v):
    y = np.linspace(v["y_hi"], v["y_lo"], 2001)
    return float(np.degrees(np.arctan(np.abs(np.gradient(seam_z(y, v), y)).max())))


def self_supporting_share(v, deg=45.0):
    """Share of the S (by y) whose slope is at least `deg` from horizontal: printed seam-down that part of the rim's
    underside needs no support; the rest (and the whole front level) does."""
    y = np.linspace(v["y_hi"], v["y_lo"], 2001)
    return float(np.mean(np.degrees(np.arctan(np.abs(np.gradient(seam_z(y, v), y)))) >= deg))


# ---- the logo: stencil pocket feasibility on the outer surface (rolypoly's pocket construction, its flanks only) ----
_BAND = {}


def band():
    if "b" not in _BAND:
        _BAND["b"] = rp.loft(rp.SH8.offset_rows(rp.LOGO_SKIN, rp.z_rows(8.0, 60.0, 40), outer=True))
    return _BAND["b"]


def logo_eval(x, zc):
    rp.LOGO_X, rp.LOGO_ZC = x, zc
    F = rp.logo_axes()
    p, n, xd, up = F
    h = hw.LETTERS_ASPECT * rp.LOGO_W
    pw, ph = rp.LOGO_W + 2 * rp.STENCIL_MARGIN, h + 2 * rp.STENCIL_MARGIN
    q, m = rp.rr_outline(pw, ph, rp.STENCIL_R)
    N = rp.floor_normals(band(), F, q)
    M = m[:, :1] * xd + m[:, 1:] * up
    L = M - np.sum(M * N, 1)[:, None] * N
    L /= np.linalg.norm(L, axis=1)[:, None]
    b_ = np.radians(rp.STENCIL_DEG + (rp.STENCIL_TOP_DEG - rp.STENCIL_DEG) * np.clip(m[:, 1], 0, 1))[:, None]
    dirs = -np.cos(b_) * N + np.sin(b_) * L
    widen = np.sum(dirs * M, 1) / np.sum(dirs * -n, 1)
    corners = np.array([rp.frame_pt(F, u, v, 0) for u in (-pw / 2, pw / 2) for v in (-ph / 2, ph / 2)])
    led_c = p - 6.5 * n
    led_z = (led_c[2] - (h - 2) / 2 * abs(up[2]) - 1.0, led_c[2] + (h - 2) / 2 * abs(up[2]) + 1.0)
    led_x = (led_c[0] - (rp.LOGO_W - 5) / 2, led_c[0] + (rp.LOGO_W - 5) / 2)
    return dict(x=x, zc=zc, flank=float(np.degrees(np.arctan(widen.min()))), z=(float(corners[:, 2].min()), float(corners[:, 2].max())),
                y=float(p[1]), led_z=led_z, led_x=led_x, p=p, n=n, xd=xd, up=up)


HEAD_X_RIGHT = rp.HEAD_BB[1]                                     # the USB head's right side (it hangs under the board's centre)
GLASS_Z = float(rp.to_world(rp.Y_GLASS0, rp.GLASS_Z0)[1])        # the glass's lower edge at its front


def place_logo(v):
    """The logo in the cup's front: the pocket under the front rim - 1.5 (at its y), its flanks >= LOGO_MIN_FLANK; the
    LEDs' room (on a carrier on the board's lower edge: it rides in with the board) over the cast + 0.5, right of the USB
    head + 1, under the glass's lower edge. The most frontal x first (the logo under the right tube), then the higher."""
    ct = v.get("cast_top", CAST_TOP)
    best, rows = None, []
    for x in (6.0, 8.0, 10.0, 12.0):
        for zc in np.arange(19.0, v["z_front"] - 5.0, 0.5):
            e = logo_eval(x, zc)
            ok = (e["z"][1] <= float(seam_z(e["y"], v)) - 1.5 and e["led_z"][0] >= ct + 0.5 and e["led_x"][0] >= HEAD_X_RIGHT + 1.0
                  and e["led_z"][1] <= GLASS_Z and e["flank"] >= LOGO_MIN_FLANK)
            rows.append((x, float(zc), round(e["flank"], 1), ok))
            if ok and (best is None or (x, -zc) < (best["x"], -best["zc"])):
                best = e
    return best, rows


# ---- renders -------------------------------------------------------------------------------------------------------
def surface_mesh():
    import pyvista as pv
    zs = rp.z_rows(0.01, rp.H - 0.05, 600)
    th = rp.theta_of(np.linspace(0, 2 * np.pi, 800, endpoint=False) + rp.V_SEAM)
    X, Y, Z = rp.body8_xyz(np.repeat(th[None], len(zs), 0), np.repeat(zs[:, None], len(th), 1))
    X, Y, Z = (np.c_[a, a[:, :1]] for a in (X, Y, Z))
    m = pv.StructuredGrid(X[..., None], Y[..., None], Z[..., None]).extract_surface(algorithm="dataset_surface").triangulate()
    return m.compute_normals(auto_orient_normals=True, point_normals=True, cell_normals=False)


def split(m, v):
    c = m.cell_centers().points
    body = c[:, 2] > seam_z(c[:, 1], v)
    return m.extract_cells(np.flatnonzero(body)).extract_surface(algorithm="dataset_surface"), \
        m.extract_cells(np.flatnonzero(~body)).extract_surface(algorithm="dataset_surface")


def logo_decal(e):
    """The letters as flat polygons 0.25 in front of the surface at the logo's centre (a marker, not the real decal)."""
    import pyvista as pv
    parts = []
    for poly in hw.letters_mm(rp.LOGO_W):
        P = np.array([e["p"] + 0.25 * e["n"] + u * e["xd"] + w * e["up"] for u, w in poly])
        faces = np.r_[len(P), np.arange(len(P))]
        parts.append(pv.PolyData(P, faces).triangulate())
    return pv.merge(parts)


def seam_line(m, v):
    import pyvista as pv
    d = m.points[:, 2] - seam_z(m.points[:, 1], v)
    mm = m.copy()
    mm.point_data["d"] = d
    return mm.contour([0.0], scalars="d")


VIEWS_FRONT = (((0, -1, 0.05), "front"), ((-0.55, -1.0, 0.3), "three-quarter left"), ((0.7, -1.0, 0.25), "three-quarter right"))
VIEWS_BACK_HIGH = (((-1, 0, 0.0), "side, from the left"), ((0, -1, 0.05), "front"), ((-0.55, -1.0, 0.3), "three-quarter front left"),
                   ((0.7, 1.0, 0.3), "three-quarter back right"), ((0, 1, 0.05), "back"))


def clay(m, v, e, label, fname, views=VIEWS_FRONT):
    import pyvista as pv
    import matplotlib.image as mpimg
    body, cup = split(m, v)
    imgs = []
    for d, vn in views:
        pl = pv.Plotter(off_screen=True, window_size=(520, 700))
        pl.set_background("#e9e6e0", top="#f6f4f0")
        pl.add_mesh(body, color=BLACK, smooth_shading=True, specular=0.25, specular_power=20, ambient=0.25, diffuse=0.7)
        pl.add_mesh(cup, color=IVORY, smooth_shading=True, specular=0.1, ambient=0.3, diffuse=0.75)
        sl = seam_line(m, v)
        if sl.n_points:
            pl.add_mesh(sl, color=(120, 120, 120), line_width=2)
        if e is not None:
            pl.add_mesh(logo_decal(e), color=GLOW, ambient=0.8)
        for r_ in RODS:
            pl.add_mesh(r_, color=(122, 190, 226), smooth_shading=True)
        pl.add_text(f"{label}: {vn}", font_size=10)
        cc = np.array([0.0, 0.0, 60.0])
        dd = np.array(d, float) / np.linalg.norm(d)
        pl.camera_position = [tuple(cc + 500 * dd), tuple(cc), (0, 0, 1)]
        pl.camera.parallel_projection = True
        pl.camera.parallel_scale = 70
        pl.enable_anti_aliasing("ssaa")
        imgs.append(pl.screenshot(None, return_img=True))
        pl.close()
    mpimg.imsave(str(fname), np.hstack(imgs))


def side_views(results, fname, title=None):
    """Side silhouettes (from the left, front to the right as in the user's sketch) with the seam drawn, the body black above
    it, the cup ivory below; the face plane, the slots' lower end, the logo's box and the cast's top marked."""
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    sil = rp.silhouette()
    z, f, b = np.array(sil["z"]), np.array(sil["front"]), np.array(sil["back"])
    fig, axs = plt.subplots(1, len(results), figsize=(4.0 * len(results), 6.6), sharey=True)
    for ax, (name, r) in zip(axs, results.items()):
        v = r["v"]
        yy = np.linspace(-30, 35, 600)
        zz = np.linspace(0, 130, 700)
        Yg, Zg = np.meshgrid(yy, zz)
        inside = (Yg >= np.interp(Zg, z, f)) & (Yg <= np.interp(Zg, z, b)) & (Zg <= z.max())
        col = np.where(Zg > seam_z(Yg, v), 0, 1)
        img = np.ones(Yg.shape + (3,))
        img[inside & (col == 0)] = np.array(BLACK) / 255
        img[inside & (col == 1)] = np.array(IVORY) / 255
        ax.imshow(img, origin="lower", extent=(-30, 35, 0, 130))
        ax.plot(f, z, color="0.4", lw=0.8)
        ax.plot(b, z, color="0.4", lw=0.8)
        ys = np.linspace(-25, 30, 300)
        ok = (ys >= np.interp(seam_z(ys, v), z, f)) & (ys <= np.interp(seam_z(ys, v), z, b))
        ax.plot(ys[ok], seam_z(ys[ok], v), color="tab:red", lw=1.5)
        ax.axhline(r["slot_z"], color="tab:blue", lw=0.8, ls="--")
        ax.axhline(v.get("cast_top", CAST_TOP), color="tab:brown", lw=0.8, ls=":")
        e = r["logo"]
        if e is not None:
            ax.plot([e["y"], e["y"]], e["z"], color="orange", lw=5, alpha=0.8)
        ax.set_xlim(35, -30)
        ax.set_ylim(0, 132)
        ax.set_aspect("equal")
        ax.set_title(f"{name}\nfront z {v['z_front']:g}, back z {v['z_back']:g}, S max {r['slope']:.0f} deg", fontsize=9)
        ax.set_xlabel("y (back left, front right)")
    axs[0].set_ylabel("z, mm")
    fig.suptitle(title or ("side view from the clock's left, front to the right (as the user's sketch); red: the seam; dashed blue: "
                           "the slots' lower end on the face; dotted: the cast's top; orange: the logo's pocket"), fontsize=9)
    fig.tight_layout()
    fig.savefig(str(fname), dpi=110)
    plt.close(fig)


RODS = []
# round 9 b (user, 2026-11-25): the wave the other way round: low and level at the front (round 8's 22), the S over the middle
# third, high and level over the back third; no logo in the ivory
VARIANTS_BACK_HIGH = {f"back {zb:g}": dict(z_front=22.0, z_back=zb, y_hi=-4.0, y_lo=11.5, curve="smooth") for zb in (38.0, 45.0, 52.0)}

if __name__ == "__main__" and "--back-high" in sys.argv:
    import pyvista as pv
    OUT = HERE.parent.parent.parent / "images" / "rolypoly-r9"
    RODS[:] = [pv.read(str(HERE.parent / "out-rolypoly" / f"dummy-rod-{s}.stl")) for s in "lr"]
    slot_z = float(rp.to_world(rp.FACE_Y, rp.SLOT_Z[0])[1])
    m = surface_mesh()
    res = {}
    for name, v in VARIANTS_BACK_HIGH.items():
        res[name] = dict(v=v, logo=None, slope=max_slope_deg(v), self_sup=self_supporting_share(v), slot_z=slot_z)
        print(f"{name}: S y {v['y_hi']}..{v['y_lo']}, max slope {res[name]['slope']:.0f} deg, self-supporting "
              f"{res[name]['self_sup'] * 100:.0f} % of the S; back rim {v['z_back'] - v['z_front']:.0f} over the bed", flush=True)
        clay(m, v, None, name, OUT / f"r9b-back{v['z_back']:g}-clay.png", VIEWS_BACK_HIGH)
    side_views(res, OUT / "r9b-side-views.png", "side view from the clock's left, front to the right; red: the seam (low at the "
               "front, high at the back); dashed blue: the slots' lower end on the face; dotted: the cast's top")
    sys.exit(0)

if __name__ == "__main__":
    import pyvista as pv
    RODS[:] = [pv.read(str(HERE.parent / "out-rolypoly" / f"dummy-rod-{s}.stl")) for s in "lr"]
    slot_z = float(rp.to_world(rp.FACE_Y, rp.SLOT_Z[0])[1])
    land_z = float(rp.to_world(rp.Y_LAND, rp.LAND_Z[0])[1])
    glass_z = float(rp.to_world(rp.Y_GLASS0, rp.GLASS_Z0)[1])
    m = surface_mesh()
    res = {}
    for name, v in VARIANTS.items():
        e, rows = place_logo(v)
        res[name] = dict(v=v, logo=e, slope=max_slope_deg(v), self_sup=self_supporting_share(v), slot_z=slot_z,
                         rim_air=v["z_front"] - v["z_back"])
        print(f"{name}: front {v['z_front']} / back {v['z_back']}, S y {v['y_hi']}..{v['y_lo']} ({v['curve']}), max slope "
              f"{res[name]['slope']:.0f} deg, self-supporting {res[name]['self_sup'] * 100:.0f} % of the S; front rim "
              f"{res[name]['rim_air']:.1f} over the bed; logo " + (f"x {e['x']:g} z {e['zc']:g} (pocket z {e['z'][0]:.1f}..{e['z'][1]:.1f}, "
              f"flanks {e['flank']:.0f} deg, LEDs z {e['led_z'][0]:.1f}..{e['led_z'][1]:.1f}, x {e['led_x'][0]:.1f}..)" if e else "NONE"), flush=True)
        clay(m, v, e, name, OUT / f"r9-{name.split()[0]}-clay.png")
    side_views(res, OUT / "r9-side-views.png")
    print(f"slots' lower end on the face z {slot_z:.2f}; the land's lower edge z {land_z:.2f}; the glass's lower edge z {glass_z:.2f}")
    (OUT / "r9-variants.json").write_text(json.dumps({k: dict(v=r["v"], slope=r["slope"], self_sup=r["self_sup"],
        logo=None if r["logo"] is None else dict(x=r["logo"]["x"], zc=r["logo"]["zc"], z=r["logo"]["z"], flank=r["logo"]["flank"],
        led_z=r["logo"]["led_z"])) for k, r in res.items()}, indent=1, default=float))
