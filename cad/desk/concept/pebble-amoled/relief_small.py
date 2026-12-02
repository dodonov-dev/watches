"""N1 "knapped" stone relief for the small pebble (0.75 x the round pebble's outer form): relief_natural.py's N1 on
relief_c.py's mesh pass (ovaltilt-sketch), with the masks, the body scale and the stone's feature scale as parameters.

Two stages, so the stone does not depend on the mesh it is applied to:
  place   the flakes are placed on a REFERENCE outer skin (default noslots-big.stl x 0.75: the pure outer form, no slots)
          from the seed and the analytic masks only (openings span, logo patch, rim band), and written to a small JSON
          (relief-small-features-<tag>.json, beside this script; keep it: it IS the stone)
  apply   any smooth shell with that outer form (stand-in or final, openings cut or not) is refined to ~h on its outer
          skin and displaced by the field those flakes define (a function of position); the shell's own exclusions
          (its overhang features near the rim, the hull-depth "outer" mask) only fade the field locally
Same features file -> the same stone on the outer skin, whatever the interior / tessellation of the shell.

    ~/.venvs/cad/bin/python relief_small.py SMOOTH.stl RELIEF.stl [--variant c] [--src-scale 1.0] [masks ...]
    ~/.venvs/cad/bin/python relief_small.py variants [SMOOTH.stl]   # a, b, c -> out-relief/small-relief-{a,b,c}.stl
                                                                    # (default shell: out-amoled/shell-smooth.stl)

Knobs (relative to the big N1): --feature-scale = plan size of the flakes (widths, lengths, edge wobble, ripples),
--depth-scale = heights (skin lift 0.30, scar depths 0.42-0.70, arris radius, the -0.40 floor). --body-scale (0.75)
scales what belongs to the body: the mask margins / fades and the neighbourhoods geometry is measured over.
Masks exactly as the big N1: relief everywhere but the openings band + the bridge ("nose") between them, the logo
patch (never below the smooth skin) and the rim band. Kept too: the overhang limit (LIM 45 deg printed standing
rim-down, flakes made shallower or skipped where the shell leans, a safety net on the triangles). The cavity is not
touched.
Wall: per vertex the smooth shell's local wall (distance from the outer skin to the nearest inner surface, the
openings' own walls apart) is measured; the relief never goes below -(wall - --wall-min (1.2)) there, 0 where the wall
is already thinner. Thin spots stay flaked: where a flake would cut too deep, the base under it is lifted outward by
that amount, as a smooth envelope fading over ~5 mm (no calm strip, rib or clipped floor along a thin line).
Caches (refined bases, local walls, variant STLs) go to out-relief/ here.
"""
import sys, math, json, pathlib, argparse, hashlib
import numpy as np
import pyvista as pv
from scipy.spatial import ConvexHull, cKDTree

HERE = pathlib.Path(__file__).resolve().parent
_argv, sys.argv = sys.argv, sys.argv[:1]                                 # (relief.py reads argv[1] at import)
sys.path.insert(0, str(HERE.parent / "ovaltilt-sketch"))
import relief_c as rc
from relief_c import ss, body, rect_dist, faces, mesh, subdivide, flips, log
from relief_natural import curvature
sys.argv = _argv

CACHE = HERE / "out-relief"
REF = HERE / "noslots-big.stl"                                           # the big pebble's slotless shell (outer form)
SHELL = HERE.parents[1] / "out-amoled/shell-smooth.stl"                  # the small pebble's smooth shell ("variants")
LIM = 45.0
NONMANIFOLD_OK = False                                                   # --allow-nonmanifold
REV = 3                                                                  # bump when the placement changes (new stones)
# the big N1 (relief_natural.VARIANTS["N1"]), lengths in mm on the big stone
N1 = dict(lift=0.30, k=0.025, cand=5000, sp=0.70, D=(0.42, 0.70), b=(2.2, 8.0), amax=18.0, el=(1.2, 3.4), mk=(1.1, 1.8),
          sizes=((1.0, 0.60), (0.7, 0.28), (0.45, 0.12)), m=(0.10, 0.42), tau=(0.0, 0.30), scatter=28, rip=(0.25, 0.07), dmin=0.18,
          floor=0.40)
VARIANTS = {   # fs = feature (plan) scale, ds = depth scale; c is the one (images/pebble-amoled/relief-c-full-*.png)
    "a": dict(fs=0.75, ds=0.75, seed=11, title="a: pure 0.75 (flakes x0.75, depths x0.75)"),
    "b": dict(fs=1.00, ds=1.00, seed=11, title="b: the big stone's grain (flakes x1, depths x1)"),
    "c": dict(fs=0.87, ds=1.00, seed=11, pit=0.2, title="c: flakes x0.87 (sqrt 0.75), depths x1, no pits"),   # pit: depth <= 0.2 x half width
}


class Masks:
    """the smooth exclusions on the face, body frame (x across, s up the face, t inwards), and the rim band (world z)"""
    def __init__(self, open_x, open_s, logo_c, logo_hw, z_clean, kb):
        f = lambda v: tuple(float(q) for q in v)                                   # (floats: one tag whoever calls)
        self.open_x, self.open_s, self.logo_c, self.logo_hw, self.z_clean, self.kb = f(open_x), f(open_s), f(logo_c), f(logo_hw), float(z_clean), float(kb)

    def key(self): return [self.open_x, self.open_s, self.logo_c, self.logo_hw, self.z_clean, self.kb]

    def __call__(self, P, depth):
        x, t, s = body(P); front = t < 5.0 * self.kb; ax = np.abs(x); lc, lh = self.logo_c, self.logo_hw
        d_open = np.where(front, rect_dist(ax, s, self.open_x, self.open_s), np.inf)
        d_span = np.where(front, rect_dist(ax, s, (0.0, self.open_x[1]), self.open_s), np.inf)     # + the bridge
        d_logo = np.where(front, rect_dist(np.abs(x - lc[0]), s, (0, lh[0]), (lc[1] - lh[1], lc[1] + lh[1])), np.inf)
        return dict(outer=depth < 0.6 * self.kb, d_open=d_open, d_span=d_span, d_logo=d_logo, z=P[:, 2], x=x, t=t, s=s)

    def sup_top(self, xc, tc, sc):
        """the openings' top end walls (bridged, the shell's own): not counted as relief overhang"""
        return ((np.abs(sc - self.open_s[1]) < 0.3) & (np.abs(xc) > self.open_x[0] - 0.25) & (np.abs(xc) < self.open_x[1] + 0.28)
                & (tc > -0.2) & (tc < 3.5 * self.kb))


def hull_depth(P0, P):
    g = np.random.default_rng(11)
    E = ConvexHull(P0[g.choice(len(P0), min(12000, len(P0)), replace=False)]).equations
    return np.concatenate([-(c @ E[:, :3].T + E[:, 3]).max(1) for c in np.array_split(P, max(1, len(P) * len(E) // 40_000_000))])


def inner_faces(P, F, R, M):
    """the triangles the wall is measured to: all but the outer skin and the openings' own (through) walls"""
    x, t, s = body(P[F].mean(1))
    own = (t < 5.0 * M.kb) & (rect_dist(np.abs(x), s, M.open_x, M.open_s) < 0.15)
    return ~R["outer"][F].all(1) & ~own


def wall_to(P, F, R, M, X):
    """distance from the points X to the shell's inner surface"""
    return np.abs(pv.PolyData(X).compute_implicit_distance(mesh(P, F[inner_faces(P, F, R, M)])).point_data["implicit_distance"])


def load_base(path, scale, M, h, wall=False):
    """the shell, its outer skin above the rim band refined to ~h (cached per file content / scale / masks / h): points, faces,
    vertex normals, mask fields, printed overhang; wall: + the local wall under the outer skin's vertices"""
    path = pathlib.Path(path).resolve()                    # (keyed by the file's content: a re-export of the same shell hits)
    key = hashlib.sha1(json.dumps([hashlib.sha1(path.read_bytes()).hexdigest(), scale, h, M.open_x, M.open_s, M.z_clean, M.kb]).encode()).hexdigest()[:12]
    cache = CACHE / f"base-{path.stem}-{key}.npz"; CACHE.mkdir(exist_ok=True)
    if cache.exists():
        z = np.load(cache); P, F, depth = z["P"], z["F"], z["depth"]
    else:
        src = pv.read(path).clean(tolerance=1e-7, absolute=True)
        for kind in ("boundary", "non_manifold"):
            e = src.extract_feature_edges(boundary_edges=kind == "boundary", non_manifold_edges=kind != "boundary", feature_edges=False, manifold_edges=False)
            if not e.n_cells: continue
            xb, tb, sb = body(np.asarray(e.points, float) * scale)
            msg = (f"{path.name}: {e.n_cells} {kind.replace('_', '-')} edges at x {xb.min():.2f}..{xb.max():.2f}, t {tb.min():.2f}..{tb.max():.2f}, "
                   f"s {sb.min():.2f}..{sb.max():.2f}: the smooth shell must be a closed manifold")
            if kind == "boundary" or not NONMANIFOLD_OK: sys.exit(msg + ("" if kind == "boundary" else " (--allow-nonmanifold: go on, they stay as they are)"))
            log("WARNING:", msg, "- going on, they stay as they are")
        P0 = np.asarray(src.points, float) * scale; F0 = faces(src).copy()
        zone = lambda P, R: R["outer"] & (R["z"] > M.z_clean - 0.5) & (R["d_open"] > 0.2)
        P, F, _ = subdivide(P0, F0, zone(P0, M(P0, hull_depth(P0, P0)))[F0].any(1), h)
        depth = hull_depth(P0, P)
        F, nf = flips(P, F, zone(P, M(P, depth)))
        log(f"{path.name} x {scale}: {len(F0)} -> {len(F)} triangles ({nf} flips)"); np.savez(cache, P=P, F=F, depth=depth)
    m = mesh(P, F).compute_normals(cell_normals=False, split_vertices=False, consistent_normals=True, auto_orient_normals=True)
    N = np.asarray(m.point_data["Normals"], float); F = faces(m).copy(); R = M(P, depth)
    oh = np.degrees(np.arcsin(np.clip(-N[:, 2], 0, 1)))
    B = dict(P=P, F=F, N=N, R=R, oh=oh, name=path.name, scale=scale)
    if wall:
        wc = CACHE / f"wall-{path.stem}-{key}.npy"
        if wc.exists(): B["wall"] = np.load(wc)
        else:
            o = np.where(R["outer"])[0]; B["wall"] = np.full(len(P), np.inf); B["wall"][o] = wall_to(P, F, R, M, P[o])
            np.save(wc, B["wall"]); log("local wall measured")
    return B


def wave_params(g, n, lam):
    k = g.normal(size=(n, 3)); k /= np.linalg.norm(k, axis=1)[:, None]
    return k * (2 * math.pi / g.uniform(*lam, n))[:, None], g.uniform(0, 2 * math.pi, n)


def wave_eval(P, k, ph): return np.sin(P @ k.T + ph).sum(1) * math.sqrt(2.0 / len(ph))


def shape(X, f, wob, fs):
    """relief_natural.shape ("bowl"): a flake's unit profile (-1 at the deepest point, 0 on its outline, > 0 outside)"""
    q = X - f["c"]; u = (q @ f["e1"]) / f["a"]; v = q @ f["e2"]; w = q @ f["n"]
    U = (u + f["m"]) / np.clip(1 + f["m"] * u, 0.25, None)                         # deepest at u = -m: steep struck end
    V = v / (f["b"] * np.clip(1 + f["tau"] * u, 0.35, None))                       # fans out to the far end
    g = (U * U + V * V) * (1 + f["wob"] * wob) ** 2 + (w / (0.6 * f["a"] + fs)) ** 2 - 1
    if f["rip"] > 0:
        r = np.linalg.norm(q + 0.9 * f["a"] * f["e1"], axis=1)
        g = g + f["rip"] * np.sin(2 * math.pi * r / f["lam"] + f["ph"]) * ss((1 - np.sqrt(g + 1)) / 0.35) * ss((u + 0.5) / 0.7)
    return g


def fields(B, M, ds, wk, wph, dfeat=None):
    """the masks' weights on a base: db = distance into the relief region, wf = where flakes show, E/lift = the skin"""
    R, kb = B["R"], M.kb; rw = kb                            # margins and fades as the big stone's, at the body's scale
    db = np.minimum(R["d_span"] - 0.3, R["z"] - M.z_clean)
    wW = R["outer"] * ss((R["d_open"] - 0.3) / 0.5) * ss((R["z"] - M.z_clean) / 0.5)
    if dfeat is not None:                                                          # the shell's own overhang features
        db = np.minimum(db, dfeat - 1.0 * kb); wW = wW * ss((dfeat - 1.0 * kb) / (4.0 * rw))
    wob = wave_eval(B["P"], wk, wph); wc = np.clip(wob, -1, 1)
    calm = ss((8.0 * rw - R["d_logo"]) / (8.0 * rw))                                # the logo patch keeps its skin
    skin = ss(db / (6.0 * rw)) * ss((40.0 - B["oh"]) / 10.0) * (1 - calm)           # x lift
    wf = ss((db - (0.9 + 0.6 * wc) * kb) / (2.0 * rw)) * ss((R["d_logo"] - (1.2 - 0.6 * wc) * kb) / (2.0 * rw))
    return dict(db=db, wW=wW, wob=wob, skin=skin, wf=wf, logo=ss((2.5 * kb - R["d_logo"]) / (1.5 * kb)))


def place(B, M, V):
    """relief_natural.build's placement loop for N1 on the reference skin; returns the flakes + the wobble waves"""
    fs, ds, kb = V["fs"], V["ds"], M.kb; C = N1; g = np.random.default_rng(V["seed"])
    P, N, R, oh = B["P"], B["N"], B["R"], B["oh"]
    wk, wph = wave_params(g, 10, (5.0 * fs, 13.0 * fs))
    W = fields(B, M, ds, wk, wph); wf, wob = W["wf"], W["wob"]; k = C["k"] * ds
    zi = np.where((W["wW"] > 0) & (W["db"] > 0))[0]; tz = cKDTree(P[zi])
    sub = zi[g.choice(len(zi), min(70000, len(zi)), replace=False)]; tsub = cKDTree(P[sub]); psub = P[sub]
    T = -np.array([0.0, 0.0, 1.0]) + N * N[:, 2:3]; T /= np.maximum(np.linalg.norm(T, axis=1), 1e-9)[:, None]   # down the wall
    ok = zi[wf[zi] > 0.5]
    cand = g.choice(ok, int(round(C["cand"] * (kb / fs) ** 2)), replace=False)      # the big stone's candidates per flake area
    sz = np.array([q[0] for q in C["sizes"]])[g.choice(len(C["sizes"]), len(cand), p=[q[1] for q in C["sizes"]])]
    cand = cand[np.argsort(-sz * g.uniform(0.85, 1.15, len(cand)), kind="stable")]; sz = -np.sort(-sz)
    acc, AC, AR = [], np.zeros((0, 3)), np.zeros(0); skipped = pits = 0
    for i, gs in zip(cand, sz):
        kk, dd = curvature(P, N, tsub, psub, i, rho=5.0 * kb); n = N[i]
        if oh[i] > 12: e1 = -T[i]; th = g.normal(0, math.radians(12)); m = g.uniform(max(C["m"][0], 0.25), max(C["m"][1], 0.45))
        else: e1 = dd[0] * g.choice([-1, 1]); th = g.normal(0, math.radians(C["scatter"])); m = g.uniform(*C["m"])
        e1 = e1 * math.cos(th) + np.cross(n, e1) * math.sin(th)
        if not np.linalg.norm(e1) > 1e-9: continue
        e1 /= np.linalg.norm(e1); e2 = np.cross(n, e1)
        kap = lambda e: max(kk[0] * (e @ dd[0]) ** 2 + kk[1] * (e @ dd[1]) ** 2, 0.0)
        D = g.uniform(*C["D"]) * ds * math.sqrt(gs); flat = ds / (fs * fs)         # (the flat-face curvature floors)
        b = float(np.clip(math.sqrt(2 * D / (g.uniform(*C["mk"]) * kap(e2) + flat / 250)), C["b"][0] * fs, C["b"][1] * fs)) * gs
        if V.get("pit"):                                                           # no craters: a narrow flake is a shallow one
            D = min(D, V["pit"] * b)
            if D < C["dmin"] * ds: pits += 1; continue
        a = max(b, min(b * g.uniform(*C["el"]), C["amax"] * fs * gs, math.sqrt(2 * D / (1.2 * kap(e1) + flat / 400))))
        r = math.sqrt(a * b)
        if len(AR) and (np.linalg.norm(AC - P[i], axis=1) < C["sp"] * (r + AR)).any(): continue
        rip = g.uniform(0.6, 1.0) * C["rip"][1] if (a > 6.5 * fs and g.random() < C["rip"][0]) else 0.0
        f = dict(c=P[i], n=n, e1=e1, e2=e2, a=a, b=b, D=D, m=m, tau=g.uniform(*C["tau"]), wob=0.13, rip=rip,
                 lam=g.uniform(1.9, 2.8) * fs, ph=g.uniform(0, 6.28))
        idx = zi[tz.query_ball_point(P[i], 1.3 * a * math.sqrt(1 + 6 * k / D))]
        gv = shape(P[idx], f, wob[idx], fs); act = gv < 0.05
        if not act.any(): continue
        # printed standing: the flake may add atan(-dh/ds) down the wall to the shell's overhang
        st = 0.15 * kb; inc = -(shape(P[idx] + st * T[idx], f, wob[idx], fs) - gv) / st * D * wf[idx]
        al = np.tan(np.radians(np.clip(42.5 - oh[idx], 0.0, 80.0)))
        fac = min(1.0, float((al[act] / np.maximum(inc[act], 1e-9)).min()))
        if fac * D < C["dmin"] * ds: skipped += 1; continue
        f["D"] = fac * D; f["fac"] = fac; f["R"] = 1.3 * a * math.sqrt(1 + 6 * k / D)
        acc.append(f); AC = np.vstack([AC, P[i]]); AR = np.append(AR, r)
    A = np.array([[f["a"], f["b"], f["D"], f["fac"]] for f in acc])
    log(f"placed {len(acc)} flakes of {len(cand)} candidates ({skipped} skipped on overhang, {pits} as pits, {(A[:, 3] < 0.999).sum()} made shallower, "
        f"{sum(f['rip'] > 0 for f in acc)} rippled)")
    return acc, wk, wph


def flake_stats(feats):
    A = np.array([[f["a"], f["b"], f["D"]] for f in feats]); L, Wd = 2 * A[:, 0], 2 * A[:, 1]
    return (f"{len(feats)} flakes: length {L.min():.1f}-{L.max():.1f} (median {np.median(L):.1f}), width {Wd.min():.1f}-{Wd.max():.1f} "
            f"(median {np.median(Wd):.1f}), depth below the skin {A[:, 2].min():.2f}-{A[:, 2].max():.2f} (median {np.median(A[:, 2]):.2f})")


def features(V, M, ref, ref_scale, h, path=None, regen=False):
    """the stone: load relief-small-features-<tag>.json, or place the flakes on the reference skin and write it"""
    meta = dict(rev=REV, fs=V["fs"], ds=V["ds"], seed=V["seed"], pit=V.get("pit"), masks=M.key(), n1=N1)
    tag = f"fs{V['fs']:g}-ds{V['ds']:g}-s{V['seed']}-" + hashlib.sha1(json.dumps(meta, sort_keys=True).encode()).hexdigest()[:8]
    path = pathlib.Path(path) if path else HERE / f"relief-small-features-{tag}.json"
    if path.exists() and not regen:
        J = json.loads(path.read_text())
        if json.loads(json.dumps(meta)) != J["meta"]:
            sys.exit(f"{path.name} was made with other parameters / masks:\n  file {J['meta']}\n  now  {meta}\n(--regen places a new stone)")
        log("stone:", path.name, f"(placed on {J['ref']})")
    else:
        B = load_base(ref, ref_scale, M, h); log(f"placing on the reference skin {B['name']} x {ref_scale}")
        acc, wk, wph = place(B, M, V)
        J = dict(meta=meta, ref=f"{B['name']} x {ref_scale}", wave_k=wk.tolist(), wave_ph=wph.tolist(),
                 feats=[{k: (v.tolist() if isinstance(v, np.ndarray) else float(v)) for k, v in f.items()} for f in acc])
        path.write_text(json.dumps(J)); log("stone written:", path.name)
    feats = [{k: (np.array(v) if isinstance(v, list) else v) for k, v in f.items()} for f in J["feats"]]
    return feats, np.array(J["wave_k"]), np.array(J["wave_ph"]), path


def envelope(P, q, cand, r=5.0, top=1.1, a=0.5, blur=0.6):
    """a smooth field >= q (>= 0, given at the vertices; 0 beyond r of where q > 0): the max over sources (q's maximum per
    a-voxel, at the voxel's centre) of q_j x a flat-topped (radius top) smooth bump reaching r, then a box blur of
    radius blur; top >= blur + the voxel's half diagonal keeps the result >= q. Evaluated on the vertices cand"""
    out = np.zeros(len(P)); src = cand[q[cand] > 1e-4]
    if not len(src): return out
    vox = np.floor(P[src] / a).astype(np.int64); uv, inv = np.unique(vox, axis=0, return_inverse=True); inv = inv.ravel()
    qs = np.zeros(len(uv)); np.maximum.at(qs, inv, q[src]); S = (uv + 0.5) * a; ts = cKDTree(S)
    rc_ = cand[ts.query(P[cand], distance_upper_bound=r + blur)[0] < np.inf]; tr = cKDTree(P[rc_])
    D = tr.sparse_distance_matrix(ts, r, output_type="coo_matrix")
    env = np.zeros(len(rc_)); np.maximum.at(env, D.row, qs[D.col] * ss((r - D.data) / (r - top)))
    Bm = tr.sparse_distance_matrix(tr, blur, output_type="coo_matrix")              # (pairs incl. the vertex itself)
    acc = np.zeros(len(rc_)); cnt = np.zeros(len(rc_)); np.add.at(acc, Bm.row, env[Bm.col]); np.add.at(cnt, Bm.row, 1.0)
    out[rc_] = acc / np.maximum(cnt, 1.0)
    return out


def apply(B, M, V, feats, wk, wph, wall_min):
    """the displacement of a shell's outer skin by the stone; returns (mesh, d, report lines)"""
    fs, ds, kb = V["fs"], V["ds"], M.kb; P, F, N, R = B["P"], B["F"], B["N"], B["R"]; rep = []
    # the shell's own overhang features on / at the outer skin (a notch or ledge near the rim, the edge of any other
    # opening; the big shell only had them below z 50): the relief keeps clear of them
    nr = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); ar = np.linalg.norm(nr, axis=1); ctr = P[F].mean(1)
    nsup = ~M.sup_top(*body(ctr))
    feat = (ar > 1e-8) & (-nr[:, 2] > math.sin(math.radians(LIM - 0.5)) * ar) & (ctr[:, 2] > 0.01) & R["outer"][F].any(1) & nsup
    dfeat = cKDTree(ctr[feat]).query(P)[0] if feat.any() else np.full(len(P), np.inf)
    W = fields(B, M, ds, wk, wph, dfeat); wW, wf = W["wW"], W["wf"]; k = N1["k"] * ds
    zi = np.where((wW > 0) & (W["db"] > 0))[0]; tz = cKDTree(P[zi]); S = np.ones(len(P))
    for f in feats:
        idx = zi[tz.query_ball_point(f["c"], f["R"])]
        S[idx] += np.exp(-f["D"] * shape(P[idx], f, W["wob"][idx], fs) / k)
    c = -k * np.log(S); raw = N1["lift"] * ds * W["skin"] + c * wf
    # the wall stays >= wall_min (or what it is, if thinner): d >= -allow. Where a flake would cut deeper the base is
    # lifted: a smooth envelope over the shortfall, going to 0 over 1.5 kb at the masks (where the flakes fade anyway)
    allow = np.clip(B["wall"] - wall_min, 0.0, None)
    g = ss(W["db"] / (1.5 * kb)) * ss(R["d_logo"] / (1.5 * kb))
    need = np.where(wW > 0, np.clip(-allow - raw, 0.0, None), 0.0)
    L = envelope(P, need / np.maximum(g, 0.2), np.where(wW > 0)[0]) * g
    d0 = (raw + L) * wW
    d0 = d0 - np.minimum(d0, 0) * W["logo"]                                        # never below the skin on the logo patch
    d0 = np.maximum(d0, -N1["floor"] * ds)
    nclip = int((d0 < -allow - 1e-9).sum()); d0 = np.maximum(d0, -allow)           # (the guarantee; the envelope leaves ~none)
    # safety net: where a triangle still overhangs past the limit, the relief is locally faded out
    att = np.ones(len(P))
    for it in range(40):
        d = d0 * att; Q = P + N * d[:, None]
        nq = np.cross(Q[F[:, 1]] - Q[F[:, 0]], Q[F[:, 2]] - Q[F[:, 0]]); aq = np.linalg.norm(nq, axis=1)
        o = np.degrees(np.arcsin(np.clip(-nq[:, 2] / np.maximum(aq, 1e-12), 0, 1)))
        bad = (aq > 0.02) & nsup & (np.abs(d[F]) > 1e-9).any(1) & (o > LIM - 0.15)
        if not bad.any(): break
        dist = cKDTree(Q[F[bad]].mean(1)).query(P, distance_upper_bound=3.0 * kb)[0]
        att *= 1 - 0.5 * ss(1 - np.clip(dist, 0, 3.0 * kb) / (3.0 * kb))
    assert (d >= -allow - 1e-9).all(), "carve below the allowed depth"
    on = wW > 0.95; x, t, s = R["x"], R["t"], R["s"]; lg = R["d_logo"] <= 0.0; lf = L * wW > 0.02
    br = (t < 5 * kb) & (np.abs(x) < M.open_x[1]) & (s > M.open_s[0]) & (s < M.open_s[1]) & R["outer"]
    rep.append(flake_stats(feats))
    rep.append(f"displacement on the relief region: min {d[on].min():+.3f}, 5% {np.percentile(d[on], 5):+.3f}, median {np.median(d[on]):+.3f}, "
               f"95% {np.percentile(d[on], 95):+.3f}, max {d[on].max():+.3f}; cortex (untouched skin, within 0.03 of the lift) "
               f"{np.mean(c[on & (wf > 0.95)] > -0.03):.0%}; safety net {it} passes, {(att < 0.999).sum()} vertices faded ({(att < 0.5).sum()} by more than half)")
    rep.append(f"masks: logo patch |d| max {np.abs(d[lg]).max() if lg.any() else 0:.4f} ({lg.sum()} vertices), openings band + bridge |d| max "
               f"{np.abs(d[br]).max() if br.any() else 0:.4f} ({br.sum()} vertices), rim band z < {M.z_clean:g} |d| max {np.abs(d[R['z'] < M.z_clean]).max():.4f}; "
               f"shell's own overhang features at the outer skin: {int(feat.sum())} triangles (z {ctr[feat][:, 2].min() if feat.any() else 0:.1f}..{ctr[feat][:, 2].max() if feat.any() else 0:.1f}); thin wall: base lifted (> 0.02) on {lf.sum() / max(1, on.sum()):.1%} of the relief skin, max {float((L * wW).max()):.3f}, "
               f"mean where lifted {float((L * wW)[lf].mean()) if lf.any() else 0:.3f}; vertices clipped at the allowed depth instead: {nclip}; "
               f"flaked skin (flakes at > 90 % strength): {(wf[on] > 0.9).mean():.0%} of the relief region")
    mm = mesh(Q, F)
    return mm, d, rep, nsup


def wall_check(mm, B, M, d, wall_min):
    """the local wall (distance to the inner surface) under the relief skin's vertices, against the smooth shell's"""
    P, F, R = B["P"], B["F"], B["R"]; Q = np.asarray(mm.points); w0 = B["wall"]
    rel = np.where(R["outer"] & (np.abs(d) > 1e-6))[0]; w1 = wall_to(P, F, R, M, Q[rel])
    zone = R["outer"] & (R["z"] > M.z_clean); i0 = np.where(zone)[0][np.argmin(w0[zone])]
    j = np.argmin(w1); i = rel[j]; cv = d[rel] < -1e-6; jc = np.where(cv)[0][np.argmin(w1[cv])]; ic = rel[jc]
    at = lambda i: "(x {:.2f}, t {:.2f}, s {:.2f})".format(*[float(v[0]) for v in body(P[i][None])])
    warn = ""
    for nm, mk in (("above the rim band", zone), ("in the rim band (z 0.6.., no relief there)", R["outer"] & (R["z"] > 0.6) & (R["z"] <= M.z_clean))):
        br = mk & (w0 < 0.3)
        if br.any():
            xb, tb, sb = body(P[br]); warn += (f"WARNING: the smooth shell is breached / paper-thin {nm}: {br.sum()} skin vertices with wall < 0.3 (min {w0[br].min():.2f}) "
                                             f"in |x| {np.abs(xb).min():.1f}..{np.abs(xb).max():.1f}, t {tb.min():.1f}..{tb.max():.1f}, s {sb.min():.1f}..{sb.max():.1f}\n")
    return warn + (f"wall (distance from the skin to the inner surface, openings' own walls apart): smooth shell above the rim band min {w0[i0]:.3f} at {at(i0)}; "
            f"after the relief: min over the displaced skin {w1[j]:.3f} at {at(i)} (d {d[i]:+.3f}, smooth there {w0[i]:.3f}); min where carved (d < 0) "
            f"{w1[jc]:.3f} at {at(ic)} (d {d[ic]:+.3f}, smooth there {w0[ic]:.3f}); displaced vertices with the wall under min({wall_min:g}, the smooth wall there): {(w1 < np.minimum(wall_min, w0[rel]) - 2e-3).sum()}; "
            f"wall where carved: 1% {np.percentile(w1[cv], 1):.2f}, median {np.median(w1[cv]):.2f}; smooth wall median {np.median(w0[zone]):.2f}")


def skin_check(B, ref, ref_scale, on, n=20000):
    r = pv.read(ref).clean(tolerance=1e-7, absolute=True); r.points = np.asarray(r.points) * ref_scale
    i = np.random.default_rng(2).choice(np.where(on)[0], min(n, int(on.sum())), replace=False)
    dv = np.abs(pv.PolyData(B["P"][i]).compute_implicit_distance(r).point_data["implicit_distance"])
    return f"outer skin vs the reference skin ({pathlib.Path(ref).name} x {ref_scale}): max {dv.max():.3f}, 99% {np.percentile(dv, 99):.3f} mm"


def run(src, out, V, M, a):
    feats, wk, wph, fpath = features(V, M, a.ref, a.ref_scale, a.h, a.features, a.regen)
    B = load_base(src, a.src_scale, M, a.h, wall=True); log(f"shell {B['name']} x {a.src_scale}: {len(B['P'])} vertices")
    mm, d, rep, nsup = apply(B, M, V, feats, wk, wph, a.wall_min)
    out = pathlib.Path(out); out.parent.mkdir(parents=True, exist_ok=True); mm.save(out, binary=True)
    sup = lambda xc, tc, sc: M.sup_top(xc, tc, sc)
    rep.append(rc.check(mm, out.name, d, sup))
    rep.append(wall_check(mm, B, M, d, a.wall_min))
    rep.append(skin_check(B, a.ref, a.ref_scale, B["R"]["outer"] & (B["R"]["z"] > M.z_clean)))
    head = f"{out.name}: fs {V['fs']:g}, ds {V['ds']:g}, seed {V['seed']}; stone {fpath.name}; shell {B['name']} x {a.src_scale}"
    for l in [head] + rep[:3] + rep[4:]: log(l)
    out.with_suffix(".txt").write_text("\n".join([head] + rep) + "\n")
    return mm


def args():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("src", help="smooth shell STL (closed manifold, world frame, rim on z 0), or 'variants' [SHELL.stl]")
    p.add_argument("out", nargs="?", help="relief STL (a .txt report is written beside it)")
    p.add_argument("--src-scale", type=float, default=1.0, help="scale applied to SRC about the origin (0.75 for a big shell as stand-in)")
    p.add_argument("--variant", choices=list(VARIANTS), default="c")
    p.add_argument("--feature-scale", type=float, help="plan size of the flakes vs the big N1 (overrides the variant's)")
    p.add_argument("--depth-scale", type=float, help="heights vs the big N1: lift, scar depths, arris radius (overrides the variant's)")
    p.add_argument("--seed", type=int)
    p.add_argument("--pit", type=float, help="cap a flake's depth at PIT x its half width (variant c: 0.2; 0 = off)")
    p.add_argument("--body-scale", type=float, default=0.75, help="the body vs the big pebble: mask margins, neighbourhoods")
    p.add_argument("--open-x", type=float, nargs=2, default=(1.675, 11.28), help="|x| range of the slot openings on the face")
    p.add_argument("--open-s", type=float, nargs=2, default=(25.24, 68.66))
    p.add_argument("--logo-c", type=float, nargs=2, default=(0.0, 8.57), help="logo patch centre (x, s)")
    p.add_argument("--logo-hw", type=float, nargs=2, default=(7.25, 4.95), help="logo patch half sizes")
    p.add_argument("--z-clean", type=float, default=3.75, help="smooth rim band height")
    p.add_argument("--wall-min", type=float, default=1.2, help="the relief never carves the local wall below this")
    p.add_argument("--h", type=float, default=0.4, help="refined edge length on the relief region")
    p.add_argument("--ref", default=str(REF), help="reference outer skin the flakes are placed on")
    p.add_argument("--ref-scale", type=float, default=0.75)
    p.add_argument("--features", help="the stone's JSON (default: relief-small-features-<tag>.json beside the script)")
    p.add_argument("--regen", action="store_true", help="place the flakes anew even if the JSON exists")
    p.add_argument("--allow-nonmanifold", action="store_true", help="go on with non-manifold edges in the shell (they stay; open edges still stop)")
    return p.parse_args()


if __name__ == "__main__":
    a = args(); NONMANIFOLD_OK = a.allow_nonmanifold
    M = Masks(a.open_x, a.open_s, a.logo_c, a.logo_hw, a.z_clean, a.body_scale)
    def variant(nm):
        V = dict(VARIANTS[nm])
        if a.feature_scale is not None: V["fs"] = a.feature_scale
        if a.depth_scale is not None: V["ds"] = a.depth_scale
        if a.seed is not None: V["seed"] = a.seed
        if a.pit is not None: V["pit"] = a.pit or None
        return V
    if a.src == "variants":
        for nm in VARIANTS: run(a.out or SHELL, CACHE / f"small-relief-{nm}.stl", variant(nm), M, a)
    else:
        if not a.out: sys.exit("relief_small.py SMOOTH.stl RELIEF.stl [...]")
        run(a.src, a.out, variant(a.variant), M, a)
