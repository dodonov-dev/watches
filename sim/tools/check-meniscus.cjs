// Full-render regression checks. Invoked by firmware/tools/check_meniscus.py.
const fs = require('fs');
const assert = require('assert/strict');
const path = require('path');
const [cache, out, root] = process.argv.slice(2);
const R = require(path.join(cache, 'sim/src/render.js'));
const { DEFAULT_PARAMS, migrateParams } = require(path.join(cache, 'sim/src/params.js'));
// Contact angle whose spherical cap has wall depth `depth` px in the 61 px test tube (R = 30).
const ang = (depth) => 90 - 2 * Math.atan(depth / 30) * 180 / Math.PI;
const { newTube, columnLen, mirrored } = require(path.join(cache, 'sim/src/physics.js'));
const { lidWet, lidRowsBuild, newLidRows, newLidLaw, lidLawBuild } = require(path.join(cache, 'sim/src/lidLaw.js'));
const jobs = [];
// Sprite sheets decoded by check_meniscus.py (sprites/<name>.rgba), metadata from the sim's assets.
R.SPRITE_SHEETS.forEach((name, i) => {
  const rgba = path.join(out, 'sprites', name + '.rgba');
  if (!fs.existsSync(rgba)) return;
  const meta = JSON.parse(fs.readFileSync(path.join(root, 'sim/public/assets', name + '.png.json'), 'utf8'));
  const data = new Uint8ClampedArray(fs.readFileSync(rgba));
  const w = meta.cellW * 10, h = data.length / 4 / w;
  R.setSprite(i, { cellW: meta.cellW, cellH: meta.cellH, widths: meta.widths, data, w, h });
});
const base = { ...DEFAULT_PARAMS, tubeHeight: 61, hoursY: 0, minutesY: 100,
  freeLiquid: true, remaining: false, contactAngle: ang(12), contactHyst: 0, contactDyn: 0,
  meniscusLens: 0, surfaceBand: 0.8, surfaceRim: 0.8,
  surfaceWidth: 4, surfaceTone: 0, edgeSoft: 4, frontBright: 0, edgeGlow: 0,
  wetFilm: 0, traces: false, bubble: false, fizz: false, glassReflect: 0,
  lens: 0, highlightInset: 0, digits: false, ticksH: false, ticksM: false,
  liquid: '#226688', liquidHi: '#eeffff', liquidLo: '#113344',
  tubeBack: '#ffffff', tubeBack2: '#ffffff' };
// A state that moves an edge (fillVel / slugVel) stands for steady motion: its contact lines are dragged
// at that speed, seated on the advancing / receding edge of their band — the pinned-line state stepTube
// leaves behind (a large pin saturates the band whatever the tilt).
function steady(p, state) {
  if (!('fillVel' in state || 'slugVel' in state) || 'pinFree' in state) return state;
  const recede = p.remaining ? 1 : -1, vF = -recede * ((state.fillVel ?? 0) + (state.slugVel ?? 0)), vH = recede * (state.slugVel ?? 0);
  return { ...state, pinFree: Math.sign(vF) * 1000, lineVFree: vF, pinHome: Math.sign(vH) * 1000, lineVHome: vH };
}
function render(name, changes = {}, state = {}, preset = base, residue = false) {
  const p = { ...preset, ...changes };
  state = steady(p, state);
  const s = { ...newTube(), fillTarget: 0.5, slugPos: 134, ...state };
  // residue: true = a fresh deposit on every column, [lo, hi] = on those panel columns only
  if (residue) { const [lo, hi] = residue === true ? [0, 536] : residue; s.trace.fill(0xff00, lo, hi); s.traceLo = lo; s.traceHi = hi; }
  R.fb.fill(0);
  R.drawTube(0, 0, s, p, R.buildPalette(p, R.lightKeyFor(0, s.light), R.highlightTop(p, R.tubeLayout(p).H, s.light)), 12);   // the firmware's palette key (renderTube 0, scene by scene)
  const frame = R.fb.slice(0, 536 * R.tubeLayout(p).H);
  fs.writeFileSync(path.join(out, name + '.bin'), Buffer.from(frame.buffer));
  const params = Object.fromEntries(Object.entries(p).filter(([k, v]) => v !== DEFAULT_PARAMS[k]));
  jobs.push({ name, params, state: { fillTarget: 0.5, slugPos: 134, ...state }, residue, height: R.tubeLayout(p).H });
  return frame;
}
function rgb(v) { return [(v >> 11) * 255 / 31, ((v >> 5) & 63) * 255 / 63, (v & 31) * 255 / 31]; }
function delta(a, b) { let d = 0; for (let i = 0; i < a.length; i++) {
  const A = rgb(a[i]), B = rgb(b[i]); for (let c = 0; c < 3; c++) d = Math.max(d, Math.abs(A[c] - B[c]));
} return d; }
const symmetric = render('symmetric');
for (let y = 0; y < 61; y++) for (let x = 100; x < 170; x++)
  assert.equal(symmetric[y * 536 + x], symmetric[y * 536 + 535 - x], `mirror row ${y}, x ${x}`);
const a = render('subpixel-before', {}, { fillPos: 0.49 });
const b = render('subpixel-after', {}, { fillPos: 0.51 });
assert(delta(a, b) <= 17, 'surface/rim must move without a one-pixel brightness jump');
const flatA = render('flatten-before', { contactAngle: ang(0.49) });
const flatB = render('flatten-after', { contactAngle: ang(0.51) });
assert(delta(flatA, flatB) <= 17, 'flattening surface must not pop at half a pixel');
const clean = render('band-disabled', { surfaceBand: 0, traces: true, traceAmount: 2 }, {}, base, true);
const faint = render('band-faint', { surfaceBand: 0.005, traces: true, traceAmount: 2 }, {}, base, true);
assert(delta(clean, faint) <= 9, 'faint band must not cut a hole in residue');
const marks = { digits: true, digitFont: 0, liquidTransparency: 0 };
const marksOff = render('marks-disabled', { ...marks, surfaceBand: 0 });
const marksFaint = render('marks-faint', { ...marks, surfaceBand: 0.005 });
assert(delta(marksOff, marksFaint) <= 9, 'faint band must not switch rear marks to a different plane');
const receding = render('receding', {}, { filmFree: 1, filmHome: 1 });
assert.equal(delta(receding, symmetric), 0, 'wet film must not fade the concave surface: it only changes shape');
// Receding at speed (dynamic contact angle ~0): the outer dish runs into the trail, no rim or outline
// past the body's AA ramp; the same edge at rest has its full band back at once, film or not.
const trail = { traces: true, traceAmount: 2 };
const fast = render('receding-fast', trail, { fillVel: -30, filmFree: 1 }, base, true);
const fastOff = render('receding-fast-disabled', { ...trail, surfaceBand: 0 }, { fillVel: -30, filmFree: 1 }, base, true);
for (let x = 405; x < 409; x++) assert(delta([fast[30 * 536 + x]], [fastOff[30 * 536 + x]]) <= 9, 'receding surface must not outline the trail');
const stopped = render('receding-stopped', trail, { filmFree: 1 }, base, true);
assert(delta(stopped.slice(30 * 536 + 403, 30 * 536 + 409), fastOff.slice(30 * 536 + 403, 30 * 536 + 409)) > 9, 'stopped edge must show its band');
// Rear marks under the concave band are composited per pixel by the dish's own layer opacities (no
// >= 0.5 threshold): with an opaque liquid a settled opaque band hides the mark behind it exactly like the
// body; a fast-receding edge's band thins into its trail and shows it; a flattening band (ring a fraction
// of a px off the profile) is barely there and shows it; the rim keeps most of its colour over a dark
// mark; fill 0.49 -> 0.51 moves nothing by more than a rounding step. Both edges, both fill directions.
// Wide black ticks the full tube height make the whole rear wall a mark; contrast 0 lets the through-
// liquid colour vanish at transparency 0.
const markScene = { ...marks, digits: false, markContrast: 0, ticksH: true, tickStepH: 1, tickMinorWidthH: 60, tickMajorWidthH: 60,
  tickMinorHeightH: 61, tickMajorHeightH: 61, tickColorH: '#000000', tickMajorColorH: '#000000' };
const black = 0;
for (const remaining of [false, true]) for (const home of [false, true]) {
  const recede = remaining ? 1 : -1;
  const moving = home ? { slugVel: -recede * 30 } : { fillVel: recede * 30 };
  const side = home ? 1 : 0, tag = `${remaining}/${home}`;
  // Band geometry at row 30 from the settled band-on frame (the edge does not move between these shots):
  // the 3 fully covered px past the profile, and the outer px where the rim sits (rimCoverage 1).
  render(`marks-${remaining}-${home}-geometry`, { ...markScene, remaining }, {});
  const b = R.markBounds[0].band, xm = b.xm[side][30], w0 = b.w[side][30];
  const dir = side === 0 ? 1 : -1, first = side === 0 ? Math.ceil(xm) : Math.ceil(xm) - 1;
  const at = (f, xr) => f[30 * 536 + (b.mirror ? b.L - 1 - xr : xr)];
  const shot = (changes, state) => {
    const f = render(`marks-${remaining}-${home}-${JSON.stringify(state)}-${JSON.stringify(changes)}`, { ...markScene, remaining, ...changes }, state);
    return { f, zone: [0, 1, 2].map((i) => at(f, first + dir * i)), rim: at(f, side === 0 ? Math.ceil(xm + 2.5) : Math.floor(xm - 3.5)) };
  };
  const zoneDelta = (a, b) => Math.max(...a.zone.map((v, i) => delta([v], [b.zone[i]])));
  const bare = shot({ surfaceBand: 0 }, {}), bareNoTicks = shot({ surfaceBand: 0, ticksH: false }, {});
  assert(zoneDelta(bare, bareNoTicks) > 150, `test scene must put a mark under the band (${tag})`);
  const rest = shot({}, {}), restNoTicks = shot({ ticksH: false }, {});
  assert(w0 >= 3.5, `settled band must reach its full width at the centre row (${tag}: ${w0})`);
  assert.equal(zoneDelta(rest, restNoTicks), 0, `settled opaque band must hide rear marks like the body (${tag})`);
  const pulled = shot({}, moving), pulledNoTicks = shot({ ticksH: false }, moving);
  assert(zoneDelta(pulled, pulledNoTicks) > 100, `receding band thinning into its trail must not hide rear marks (${tag})`);
  for (const depth of [0.2, 0.45]) {
    const contactAngle = ang(depth);
    const flat = shot({ contactAngle }, {}), flatNoTicks = shot({ contactAngle, ticksH: false }, {});
    assert(delta([flat.zone[0]], [flatNoTicks.zone[0]]) > 150, `flattening band must not hide rear marks (${tag}, depth ${depth})`);
  }
  // See-through dish (surfaceFill 0): the rim is drawn over the mark, not erased by it.
  const open = shot({ surfaceFill: 0 }, {}), openNoTicks = shot({ surfaceFill: 0, ticksH: false }, {});
  const kept = delta([open.rim], [openNoTicks.rim]), tick = delta([openNoTicks.rim], [black]);
  assert(tick > 100 && kept < 0.4 * tick, `rim must stay on top of rear marks (${tag}: moved ${kept} of ${tick})`);
  const fillA = shot({ surfaceFill: 0.49 }, {}), fillB = shot({ surfaceFill: 0.51 }, {});
  assert(delta(fillA.f, fillB.f) <= 17, `rear marks must follow the fill opacity without a jump (${tag})`);
  // The band overlaps the body by edgeSoft/2: the blick on the first body pixel inside the profile is also
  // kept over a black mark, whatever the liquid's transparency. The blick tent is taller than the body's
  // highlight strip, so it shows on that pixel a few rows off the highlight row: take the row where it does.
  const glossy = { surfaceFill: 0, surfaceRim: 0, surfaceBlick: 1, liquidTransparency: 1 };
  const innerAt = (f, row) => { const xmr = b.xm[side][row], xr = side === 0 ? Math.ceil(xmr) - 1 : Math.ceil(xmr); return f[row * 536 + (b.mirror ? b.L - 1 - xr : xr)]; };
  const gl = shot(glossy, {}), glNoTicks = shot({ ...glossy, ticksH: false }, {}), glNoBlick = shot({ ...glossy, ticksH: false, surfaceBlick: 0 }, {});
  let row = 30, blick = 0;
  for (let r = 15; r <= 45; r++) { const d = delta([innerAt(glNoTicks.f, r)], [innerAt(glNoBlick.f, r)]); if (d > blick) { blick = d; row = r; } }
  const inner = (sh) => innerAt(sh.f, row);
  const keptB = delta([inner(gl)], [inner(glNoTicks)]), tickB = delta([inner(glNoTicks)], [black]);
  assert(blick > 30, `test scene must put a blick on the first body pixel (${tag}: ${blick})`);
  assert(keptB < 0.75 * tickB, `blick must stay on top of rear marks inside the softened edge (${tag}: moved ${keptB} of ${tickB})`);
}
// Parity scenes with the blick and a see-through fill over ordinary marks (both edges' bands over ticks and
// digits): the mark compositor's wet/dry mix must round once, like the firmware.
for (const remaining of [false, true])
  render(`marks-blick-${remaining}`, { ...marks, ticksH: true, ticksM: true, tickStepH: 1, remaining,
    surfaceFill: 0.35, surfaceBlick: 0.8, liquidTransparency: 0.5 });
render('marks-blick-moving', { ...marks, ticksH: true, ticksM: true, tickStepH: 1, surfaceFill: 0.35, surfaceBlick: 0.8, liquidTransparency: 0.5 },
  { edgeLight: 0.4, acrossTilt: -0.2, cap: 3, fillVel: -30 });
const gradient = render('gradient', { surfaceRim: 0 });
assert(new Set(gradient.slice(30 * 536 + 400, 30 * 536 + 406)).size >= 4, 'surface needs shading across its width');
const covered = render('opaque-residue', { traces: true, traceAmount: 2 }, {}, base, true);
for (let x = 400; x < 406; x++) assert.equal(covered[30 * 536 + x], symmetric[30 * 536 + x], 'opaque surface must cover residue');
for (const film of [0.1, 0.5, 0.9]) render('settling-' + film, { traces: true, wetFilm: 15 }, { filmFree: film, filmHome: film }, base, true);
// Imminent residue: a strongly skewed slug (a vertical watch held sideways) receding at both ends, with a smear
// that stops short of the tube ends — the residue near each line is sampled along its contact line, wet.
// contactDyn 40 gives the film a thickness (η ≈ 0.02), so the annular-path lookup runs too.
for (const remaining of [false, true]) for (const film of [0.4, 1]) for (const contactDyn of [0, 40])
  render(`imminent-tilt-${remaining}-${film}-${contactDyn}`, { traces: true, wetFilm: 15, traceAmount: 1.5, contactDyn, remaining, freeLiquid: true },
    { angle: 40, slugVel: (remaining ? 1 : -1) * 60, filmFree: film, filmHome: film }, base, [40, 470]);
// The film fades out with its follower: no pop where the follower crosses the 0.02 gate (a tangent row sees
// even a vanishing film at full chord), and none along the wall where it hands over to the residue.
{
  const gate = { traces: true, wetFilm: 15, traceAmount: 0.5, contactDyn: 20, tubeHeight: 60 };
  const above = render('film-gate-above', gate, { filmFree: 0.0201, filmHome: 0.0201 }, base, true);
  const below = render('film-gate-below', gate, { filmFree: 0.0199, filmHome: 0.0199 }, base, true);
  assert(delta(above, below) <= 9, 'wet film must fade out, not pop, at the follower gate');
}
// A 2 px slug whose AA ramps overlap, skewed over a smear: the two edges' warps meet mid-slug and must join
// continuously — a hair's slide may not jump the backing between them.
{
  const tiny = { traces: true, wetFilm: 15, tubeHeight: 60, contactAngle: 90, edgeSoft: 4, liquid: '#000000', liquidHi: '#000000', liquidLo: '#000000' };
  const st = { fillTarget: 2 / 536, angle: 40 };
  const a = render('short-slug-warp-a', tiny, { ...st, slugPos: 267.4999 }, base, [268, 536]);
  const b = render('short-slug-warp-b', tiny, { ...st, slugPos: 267.5001 }, base, [268, 536]);
  assert(delta(a, b) <= 9, 'warped residue must join continuously between the two edges of a short slug');
}
// Crossed edges: a short convex slug compressed by slosh has rows where the home edge passes the time edge.
// The firmware's sheared dry spans assume ordered edges and must fall back to the general zone there (native
// parity runs it; a one-step error is below the tolerance — check_render_frames against a pre-split
// reference is the exact gate). The assertion keeps the scene crossing.
for (const remaining of [false, true]) {
  const cross = { traces: true, traceAmount: 1.5, wetFilm: 15, contactAngle: 140, remaining };
  render(`crossed-slug-${remaining}`, cross, { fillTarget: remaining ? 1 - 6 / 536 : 6 / 536, fillPos: remaining ? 4 : -4, slugPos: 200, angle: 20, filmFree: 0.6 }, base, [150, 260]);
  const b = R.markBounds[0];
  let crossed = 0;
  for (let y = 0; y < 61; y++) if (b.lo[y] > b.hi[y]) crossed++;
  assert(crossed > 0, 'crossed-slug scene must have rows where the edges cross');
}
// Hard edges (edgeSoft 0): the midpoint blend still spans a pixel. A 0.6 px slug (home edge 100.6, time edge
// 101.2 in the render frame) with only its time edge's film up: pixel 100 lies on the home side but takes
// a tenth of the time edge's film, so it must not be painted as plain residue. No residue under it: the film
// and a coat are one layer (the deeper counts), and a full coat would hide this thin share of film.
for (const remaining of [false, true]) {
  const hard = { traces: true, wetFilm: 15, contactDyn: 40, edgeSoft: 0, tubeHeight: 60, contactAngle: 90, remaining };
  const st = { fillTarget: remaining ? 1 - 0.6 / 536 : 0.6 / 536, slugPos: remaining ? 536 - 0.6 - 100.6 : 100.6, filmHome: 0 };
  const on = render(`hard-slug-film-${remaining}`, hard, { ...st, filmFree: 1 }, base);
  const off = render(`hard-slug-dry-${remaining}`, hard, { ...st, filmFree: 0 }, base);
  const col = remaining ? 535 - 100 : 100;
  let differs = false;
  for (let y = 0; y < 60; y++) differs ||= on[y * 536 + col] !== off[y * 536 + col];
  assert(differs, 'a hard-edged slug must blend its time edge film into the pixel the home side owns');
}
for (const angle of [0, 45, 89.9, 90, 90.1, 140, 180]) for (const remaining of [false, true])
  render(`angle-${angle}-${remaining}`, { contactAngle: angle, remaining }, { edgeLight: 0.4, acrossTilt: -0.2, cap: 3 });
// Hysteresis band under tilt pressure, and moving lines (advancing / receding, Cox–Voinov) at both ends.
for (const angle of [30, 140]) for (const remaining of [false, true])
  for (const [tag, state] of [['tilt', { edgeLight: 0.6, acrossTilt: 0.5 }], ['slide', { slugVel: 40, fillVel: -10, cap: -2 }]])
    render(`contact-${angle}-${remaining}-${tag}`, { contactAngle: angle, contactHyst: 12, contactDyn: 20, remaining }, state);
for (const n of ['cryo', 'olive-oil', 'blood', 'mercury']) {
  const preset = { ...DEFAULT_PARAMS, ...migrateParams(JSON.parse(fs.readFileSync(path.join(root, 'presets', n + '.json')))),
    fizz: false, bubble: false, digits: false, ticksH: false, ticksM: false, hoursY: 0 };
  render(n + '-settled', {}, {}, preset);
  render(n + '-moving', {}, { edgeLight: 0.4, cap: 2, filmHome: 0.6 }, preset, true);
}
for (const H of [4, 80]) for (const fill of [0, 0.001, 1])
  render(`limit-${H}-${fill}`, { tubeHeight: H }, { fillTarget: fill, slugPos: 0 });
// Reported white trailing crescent: white tube back, strong tilt bulge, remaining mode.
// A reversal can make the receding edge convex while the previous wet film is still up.
const trailingPreset = { ...DEFAULT_PARAMS,
  ...migrateParams(JSON.parse(fs.readFileSync(path.join(__dirname, 'fixtures/meniscus-trailing.json')))),
  fizz: false, bubble: false, digits: false, ticksH: false, ticksM: false };
// A saturated residue (traceAmount 16: a full coat's centre-row path fraction ≥ 0.082 reaches the chord on every
// row, whatever the streak) under a fully wet receding
// line is, at the line, liquid of the full chord — the body colour — so the inner half of the body AA and
// the backing are the same colour. Their junction must not expose the white tube back.
for (const remaining of [false, true]) {
  const changes = { remaining, surfaceBand: 0, lens: 0, traceAmount: 16 };
  const p = { ...trailingPreset, ...changes };
  const joined = render(`wet-junction-${remaining}`, changes, { filmHome: 1, filmFree: 1 }, trailingPreset, true);
  const pal = R.buildPalette(p, 0), rest = R.capShape(p, 0, 0, 0, 0, 0, 0, 1);   // the static shape at px scale 1 (AMOLED)
  for (const row of [15, 25, 30, 40]) {
    const left = Math.floor(R.edgeXL(row, 134, 0, p, rest) - 0.5) + 1;
    const right = Math.ceil(R.edgeX(row, 402, 0, p, rest) - 0.5) - 1;
    for (const x of [left, right]) assert.equal(joined[row * 536 + (remaining ? 535 - x : x)], pal.rows[row],
      'liquid/wet-film junction must not leak white background through overlapping alpha ramps');
  }
}
// The same junction over the fixture's own, unsaturated residue: the wet residue at the line is then a tint
// lighter than the body, and its per-column streak varies, so the junction pixel may be as light as the
// lightest backing just past the ramp — but no lighter (a white leak through overlapping ramps is far more).
for (const remaining of [false, true]) {
  const changes = { remaining, surfaceBand: 0, lens: 0 };
  const p = { ...trailingPreset, ...changes };
  const joined = render(`wet-junction-unsat-${remaining}`, changes, { filmHome: 1, filmFree: 1 }, trailingPreset, true);
  const pal = R.buildPalette(p, 0), rest = R.capShape(p, 0, 0, 0, 0, 0, 0, 1);   // the static shape at px scale 1 (AMOLED)
  for (const row of [15, 25, 30, 40]) {
    const bk = rgb(pal.tubeBackRows[row]), at = (x) => joined[row * 536 + (remaining ? 535 - x : x)];
    const far = (x) => { const c = rgb(at(x)); return Math.abs(c[0] - bk[0]) + Math.abs(c[1] - bk[1]) + Math.abs(c[2] - bk[2]); };
    const left = Math.floor(R.edgeXL(row, 134, 0, p, rest) - 0.5) + 1;
    const right = Math.ceil(R.edgeX(row, 402, 0, p, rest) - 0.5) - 1;
    for (const [x, out] of [[left, -1], [right, 1]]) {
      let backing = far(x - 3 * out);
      for (let k = 3; k <= 8; k++) backing = Math.min(backing, far(x + k * out));
      assert(far(x) >= backing - 24, 'unsaturated liquid/wet-film junction must not leak white background');
    }
  }
}
function half(frame, right) {
  const a = [];
  for (let y = 0; y < trailingPreset.tubeHeight; y++)
    for (let x = right ? 268 : 0; x < (right ? 536 : 268); x++) a.push(frame[y * 536 + x]);
  return a;
}
// A wide glow must not move the nose's backing off the wet trail (the sample is taken before the glow).
for (const remaining of [false, true]) for (const home of [false, true]) for (const edgeGlow of [0, 12]) {
  const sign = (remaining ? -1 : 1) * (home ? -1 : 1);
  const state = { edgeLight: sign * 0.65, cap: sign * 12, acrossTilt: 0.25, angle: 3,
    slugVel: -sign * 80, filmHome: home ? 1 : 0, filmFree: home ? 0 : 1 };
  const key = `trailing-${remaining}-${home}-glow${edgeGlow}`, glow = { edgeGlow, glowStrength: 0.6 };
  const on = render(key, { remaining, ...glow }, state, trailingPreset, true);
  const off = render(key + '-disabled', { remaining, ...glow, surfaceBand: 0 }, state, trailingPreset, true);
  const right = home === remaining;
  // The nose stays (motion never fades a surface) but thins toward the wet film behind it, not
  // the white back: only the clear liquid's faint highlight tint may remain.
  assert(delta(half(on, right), half(off, right)) <= 9,
    'receding convex surface must not add a white crescent over the wet film');
  assert(delta(half(on, !right), half(off, !right)) > 9, 'advancing surface must remain visible');
}
for (const remaining of [false, true]) for (const edgeGlow of [0, 5]) {
  const bead = render(`wet-bead-${remaining}-${edgeGlow}`,
    { remaining, edgeGlow, traces: true, traceFilm: 0, contactAngle: 90, surfaceBand: 0 },
    { fillTarget: remaining ? 1 - 2 / 536 : 2 / 536, slugPos: 267 }, base);
  for (let y = 0; y < 61; y++) for (let x = 263; x < 268; x++)
    assert.equal(bead[y * 536 + x], bead[y * 536 + 535 - x], 'overlapping AA ramps must composite a bead symmetrically');
}
// Rear marks across the meniscus (wetShare): ticks and labels the surface is passing over take part of the
// liquid's refraction (rows blended dry -> wet, parallax scaled). Both slug edges at several offsets over the
// labels, both frames, bitmap digits with a shadow pass and sprite digits with a baked one. No contrast floor
// and no surface band here: the floor's direction at a near-tie luma (mark ~ liquid) is decided by rounding,
// differently on each side, and a mark under the band's dish differs by two 565 steps (16-17/255) — both
// already so before the wet share (see KAIZEN), neither to do with the warp.
const across = { ...base, liquidTransparency: 0.4, markContrast: 0, surfaceBand: 0,
  ticksH: true, tickStepH: 1, ticksOnTop: false, tickLens: 0.6, tickDryLens: -0.4, tickParallax: 5,
  digits: true, digitsOnTop: false, digitHourStep: 1, bottomLens: 0.6, digitDryLens: -0.4 };
for (const digitFont of [0, 6]) for (const slugPos of [120, 127, 134]) for (const remaining of [false, true])
  render(`marks-across-${digitFont}-${slugPos}-${remaining}`, { digitFont, remaining }, { slugPos, edgeLight: 0.4, acrossTilt: 0.3, angle: 2 }, across);
// Rear (view-angle) parallax: the dry and the wet copy at their own shifts (whole, fractional in x and / or y; the wet
// one / liquidIor), the meniscus columns between, the slug edges over the labels, over the rear ticks (a resampled digit
// pixel on a tick's antialiased / embossed edge: two mark writes on one pixel, each the firmware's exactly since markFn
// takes Mark::operator()'s integer coverage steps and blend565T).
for (const digitFont of [0, 6]) for (const slugPos of [120, 127, 134]) for (const remaining of [false, true])
  // [rearX16, rearY16, rearX16w, rearY16w] (1/16 px, as the physics step quantises them): fractional, whole, half px,
  // and taps on rounding boundaries (an odd 1/16 split by the meniscus share, a far weight carried to the next px)
  for (const [rearX16, rearY16, rearX16w, rearY16w] of [[22, -13, 16, -10], [-42, 37, -26, 23], [48, -32, 48, -32], [6, 0, 4, 0],
    [8, -8, 6, -6], [15, 1, 16, 0], [-1, 23, 0, 17], [38, 1, 28, 1]])
    render(`marks-rear-${digitFont}-${slugPos}-${remaining}-${rearX16}-${rearY16}-${rearX16w}-${rearY16w}`, { digitFont, remaining },
      { slugPos, edgeLight: 0.4, acrossTilt: 0.3, angle: 2, rearX16, rearY16, rearX16w, rearY16w }, across);
for (const digitFont of [0, 6]) for (const slugPos of [120, 134])
  render(`marks-rear-vertical-${digitFont}-${slugPos}`, { digitFont, vertical: true, digitScaleX: 2.5, digitScaleY: 2, digitBottom: 3, ticksH: false },
    { slugPos, edgeLight: 0.4, acrossTilt: 0.3, angle: 2, rearX16: -27, rearY16: 19, rearX16w: -20, rearY16w: 14 }, across);
// Vertical watch: digits turned to read upright (bitmap with its shadow pass, sprite with a baked one), one- and
// two-digit labels advancing across the tube, the scale from either end (`remaining` flips the scale there, the
// liquid stays put), the slug edges over the labels.
for (const digitFont of [0, 6]) for (const slugPos of [120, 134]) for (const remaining of [false, true])
  render(`marks-vertical-${digitFont}-${slugPos}-${remaining}`, { digitFont, remaining, vertical: true, digitScaleX: 2.5, digitScaleY: 2, digitBottom: 3 },
    { slugPos, edgeLight: 0.4, acrossTilt: 0.3, angle: 2 }, across);
// Vertical, ticks and digits with different lenses: behind liquid the ticks follow the digits' remap (tickLens unused).
for (const slugPos of [120, 134])
  render(`marks-vertical-lenses-${slugPos}`, { digitFont: 6, vertical: true, digitScaleX: 2.5, digitScaleY: 2, tickMinorHeightH: 14,
    tickLens: 0.85, tickDryLens: 1, bottomLens: 0.45, digitDryLens: 0.1 }, { slugPos, edgeLight: 0.4, acrossTilt: 0.3, angle: 2 }, across);
// The contrast floor on sprite digits with a baked shadow (Mark::wetColourT): light numerals over a dark liquid,
// no surface band, the slug over whole labels and across two.
const floorScene = { ...across, liquid: '#102030', liquidHi: '#406080', liquidLo: '#081018', markContrast: 60, surfaceBand: 0,
  ticksH: false, digitFont: 6, digitShadowColor: '#000000', digitColor: '#e0e0e0' };
for (const slugPos of [120, 134]) render(`marks-floor-${slugPos}`, {}, { slugPos, edgeLight: 0.4, acrossTilt: 0.3 }, floorScene);
// Vertical, rear ticks under rear digits (TickFollow), on the row tables: a tick and a centred label `labelW`
// source rows wide, per wet share 0..256 — the tick's inner ends from either wall and the label's rows.
function tickAndLabel(H, lenses, h, labelW) {
  const p = { ...base, vertical: true, digits: true, digitsOnTop: false, ticksOnTop: false, ...lenses };
  const f = R.tickFollow(p, H), edge = f.edge(h), tick = R.markSourceRows(H, p.tickDryLens);
  const dry = R.markSourceRows(H, p.digitDryLens), wet = R.markSourceRows(H, p.bottomLens);
  const a = (H - labelW) >> 1, b = a + labelW - 1, shares = [];
  for (let share = 0; share <= 256; share++) {
    let top = -1, bot = H, lo = H, hi = -1;
    if (share) { top = R.tickFollowRange(f, H, edge, share, true)[1]; bot = R.tickFollowRange(f, H, edge, share, false)[0]; }
    else for (let ry = 0; ry < H; ry++) { if (tick[ry] <= h - 1) top = ry; if (tick[ry] >= H - h && bot === H) bot = ry; }
    for (let ry = 0; ry < H; ry++) {
      const row = dry[ry] + (((wet[ry] - dry[ry]) * share + 128) >> 8);
      if (row >= a && row <= b) { lo = Math.min(lo, ry); hi = Math.max(hi, ry); }
    }
    // No seam where the dry row table hands over to the remap: at share 0 the remap gives the table's ends.
    if (!share) assert.deepEqual([R.tickFollowRange(f, H, edge, 0, true)[1], R.tickFollowRange(f, H, edge, 0, false)[0]], [top, bot], `remap at share 0 is not the dry tick ${JSON.stringify({ H, lenses, h })}`);
    shares.push({ top, bot, lo, hi });
  }
  return shares;
}
// Liquid that lenses like the air moves nothing, however many rows share a source row.
for (const s of tickAndLabel(80, { digitDryLens: 1, bottomLens: 1, tickDryLens: 0 }, 30, 20)) assert.deepEqual([s.top, s.bot], [29, 50], 'tick moved behind liquid with identical wet/dry optics');
// A tick one clear row short of its label behind air stays off it at every wet share of the meniscus.
let followCases = 0;
for (const H of [37, 46, 60, 61, 80]) for (const digitDryLens of [-1, -0.4, 0, 0.1, 0.5, 1]) for (const bottomLens of [0, 0.45, 0.6, 1])
  for (const tickDryLens of [-1, -0.4, 0, 0.35, 1]) for (let h = 2; h <= H >> 1; h += 3) for (const labelW of [5, 11, 21, 29]) {
    if (labelW >= H) continue;
    const shares = tickAndLabel(H, { digitDryLens, bottomLens, tickDryLens }, h, labelW), d = shares[0];
    const where = JSON.stringify({ H, digitDryLens, bottomLens, tickDryLens, h, labelW });
    if (digitDryLens === bottomLens) for (const s of shares) assert.deepEqual([s.top, s.bot], [d.top, d.bot], `tick moved with identical optics ${where}`);
    if (d.hi < 0 || d.lo - d.top < 2 || d.bot - d.hi < 2) continue;
    followCases++;
    shares.forEach((s, share) => assert.ok(s.hi < 0 || (s.top < s.lo && s.bot > s.hi), `tick on its label at share ${share}: ${JSON.stringify(s)} ${where}`));
  }
assert.ok(followCases > 1000, `tick/label clearance cases: ${followCases}`);
assert.ok(tickAndLabel(37, { digitDryLens: -1, bottomLens: 0.6, tickDryLens: 0 }, 14, 21)[0].lo - 13 === 2, 'the review case has one clear dry row');
// In-plane skew: the liquid lies on the low wall at both ends — the home end of a slug leans the other way —
// and the two leans of a short slug off its home end never cross, whatever the cap (concave, convex, wobble).
let skewCases = 0;
for (const [tag, mode] of [['land', {}], ['land-rem', { remaining: true }], ['vert', { vertical: true }]])
  for (const contactAngle of [30, 140]) for (const column of [0.5, 0.06, 0.02]) for (const slugPos of [3, 134]) for (const angle of [40, -40]) {
    const changes = { ...mode, contactAngle, contactHyst: 12 }, p = { ...base, ...changes };
    const fillTarget = p.remaining ? 1 - column : column;   // the column's share of the tube, either scale
    const state = { fillTarget, slugPos, angle, acrossTilt: Math.sign(angle) * 0.5, cap: 3 };
    render(`skew-${tag}-${contactAngle}-${column}-${slugPos}-${angle}`, changes, state);
    const mir = mirrored(p), len = columnLen(fillTarget, p), xs = mir ? 536 - len - slugPos : slugPos, xe = xs + len, H = R.tubeLayout(p).H;
    const cR = R.capShape(p, len, 0, state.acrossTilt, mir ? -3 : 3, 0, 0, 1), cL = R.capShape(p, len, 0, state.acrossTilt, mir ? 3 : -3, 0, 0, 1);
    const kR = R.capScale(len, cR), kL = R.capScale(len, cL), [tanR, tanL] = R.edgeSkews(angle, H, xe - xs, xs, cR, kR, cL, kL);
    const span = (ry) => R.edgeX(ry, xe, tanR, p, cR, kR) - R.edgeXL(ry, xs, tanL, p, cL, kL), where = JSON.stringify({ tag, ...state, contactAngle });
    assert.ok(tanR * angle >= 0 && tanL * angle <= 0 && (len < 60 || tanL === -tanR), `home end must lean the other way ${where}`);
    for (let ry = 0; ry < H; ry++) {
      if (slugPos >= 8) assert.ok(span(ry) >= -1e-6, `slug ends cross at row ${ry} ${where}`);
      if (ry < H >> 1) assert.ok((span(H - 1 - ry) - span(ry)) * angle > 0, `liquid must be longer on the low wall, row ${ry} ${where}`);
    }
    skewCases++;
  }
assert.ok(skewCases === 72, `skew cases: ${skewCases}`);
// Unlike caps under slosh (review case: convex, tilt pressure and sag make the home cap overshoot its half of a
// 35 px gap): the lean takes only what both caps leave of the real gap, so it never crosses the ends — where the
// caps alone already meet, the slug keeps their shape.
let sloshCases = 0;
for (const contactAngle of [140, 100, 30]) for (const len of [20, 40, 60]) for (const fillPos of [-5, 0, 5]) for (const edgeLight of [-0.4, 0.4])
  for (const acrossTilt of [0.75, -0.75]) for (const angle of [4.125, -40]) for (const cap of [0, 6]) for (const slugPos of [4, 100]) {
    const changes = { contactAngle, contactHyst: 15 }, p = { ...base, ...changes }, H = R.tubeLayout(p).H;
    const state = { fillTarget: len / 536, slugPos, fillPos, edgeLight, acrossTilt, angle, cap }, xe = slugPos + len + fillPos;
    const cR = R.capShape(p, len, edgeLight, acrossTilt, cap, 0, 0, 1), cL = R.capShape(p, len, -edgeLight, acrossTilt, -cap, 0, 0, 1);
    const kR = R.capScale(len, cR), kL = R.capScale(len, cL), [tanR, tanL] = R.edgeSkews(angle, H, xe - slugPos, slugPos, cR, kR, cL, kL);
    const tanA = Math.tan(angle * Math.PI / 180), off = Math.min(1, slugPos / 8);
    for (let ry = 0; ry < H; ry++) {
      const eL = (t) => R.edgeXL(ry, slugPos, t, p, cL, kL), span = R.edgeX(ry, xe, tanR, p, cR, kR) - eL(tanL);
      // the width the caps alone leave (off the end cap: no lean; lifting off it: the free lean the cap clips)
      const capsOnly = R.edgeX(ry, xe, (1 - off) * tanA, p, cR, kR) - eL(0);
      assert.ok(span >= Math.min(0, capsOnly) - 1e-6, `lean crosses the slug ends at row ${ry}: ${span} (caps alone ${capsOnly}) ${JSON.stringify({ contactAngle, len, ...state })}`);
    }
    if (len === 40 && slugPos === 100 && cap === 0) render(`skew-slosh-${contactAngle}-${fillPos}-${edgeLight}-${acrossTilt}-${angle}`, changes, state);
    sloshCases++;
  }
assert.ok(sloshCases === 864, `slosh cases: ${sloshCases}`);
// Desk view (docs/tilted-fizz-deskview.md): a vertical watch with viewElevation draws the time edge's surface as the lid
// between its front contact line (the body ends there) and its back one, whose centre-row apex is the time edge's
// centre. Geometry per row (docs/lid-fill/model.md "The lid through the thick glass"): the lines seen through the thick
// glass, front + lid height = back, the height k (sB - sF) (lidLaw.ts rows at the law's pose key, k = T / tg, T the drawn
// slope), the two lines meeting at the bore's edge rows; off (viewElevation 0) byte-identical to the side view; the marks
// behind it see liquid only where the path has liquid (most at the front line, none at the back line).
const lidBase = { vertical: true, freeLiquid: false };
// The rows the last frame of tube 0 drew, rebuilt here from its pose key with the check's own bore and outer radius
// (and held against the renderer's): [rows, tg]; lidH(T, rows, ry) the unbudgeted lid height of a row at slope T.
const lidRowsNow = (Rb, H, tag) => {
  const { rows, key } = R.lidTestRows(0), o = newLidRows(H), law = newLidLaw();
  lidLawBuild(law, key[0], key[1], key[2], key[3], (H - 1) / 2 > Rb ? Math.fround(((H - 1) / 2) / Rb) : 1);   // the rows' light takes the law's zc / cth
  lidRowsBuild(o, law, H, key[0], key[1], Rb, (H - 1) / 2);
  for (let ry = 0; ry < H; ry++) assert.ok(o.sF[ry] === rows.sF[ry] && o.sB[ry] === rows.sB[ry] && o.q[ry] === rows.q[ry], `the renderer's lid rows (${tag}, row ${ry})`);
  for (let i = 0; i < H * 17; i++) assert.ok(o.glR[i] === rows.glR[i], `the renderer's lid rows' light (${tag}, entry ${i})`);
  o.law = law;
  return o;
};
// the drawn height of a row: the presentation's fade / gain k (render lidFade: back x fwd, not the slope over the keyed
// one; Astra review 6) times the keyed rows' sB - sF
const lidHk = (k, o, ry) => k * Math.max(0, o.sB[ry] - o.sF[ry]);
const lidFadeC = (e, tau) => { const t = Math.max(-45 * DEG, Math.min(45 * DEG, tau)), lo = Math.min(e - 5, 15) * DEG;
  return (1 - lidSS((t - lo) / (30 * DEG))) * (1 + 0.2 * lidSS(-t / (30 * DEG))); };
// T = (tan τ + tan δ) · (1 − smoothstep(lo, lo + 30°, τ)) · (1 + 0.2 smoothstep(0°, 30°, −τ)), τ in ±45°, δ = min(e − τ, 75°),
// lo = min(e − 5°, 15°) (render lidSlope)
const lidSS = (x) => { const t = Math.max(0, Math.min(1, x)); return t * t * (3 - 2 * t); }, DEG = Math.PI / 180;
const lidT = (e, tau) => { const t = Math.max(-45 * DEG, Math.min(45 * DEG, tau)), d = Math.min(e * DEG - t, 75 * DEG), lo = Math.min(e - 5, 15) * DEG;
  return Math.max(1e-6, (Math.tan(t) + Math.tan(d)) * (1 - lidSS((t - lo) / (30 * DEG))) * (1 + 0.2 * lidSS(-t / (30 * DEG)))); };
// Astra review 5 items 1 + 3: T bounded through grazing incidence (δ ≤ 75°) and continuous in τ; the back fade complete
// by τ's clamp (45°) at every elevation; e ≤ 20 unchanged (the user's look)
for (const e of [10, 20, 30, 45, 60, 80]) {
  const p = { ...base, vertical: true, viewElevation: e };
  let prev = null, worst = 0, peak = 0;
  for (let q = -900; q <= 900; q++) {
    const T = R.lidSlope(p, q * 0.05 * DEG);
    assert.ok(Number.isFinite(T) && T > 0 && T <= 1.2 * (1 + Math.tan(75 * DEG)) + 1e-4, `lid slope bounded (e ${e}, tau ${q * 0.05}: ${T})`);
    assert.ok(Math.abs(T - lidT(e, q * 0.05 * DEG)) < 1e-4 * Math.max(1, T), `lid slope law (e ${e}, tau ${q * 0.05}: ${T} vs ${lidT(e, q * 0.05 * DEG)})`);
    if (prev !== null) worst = Math.max(worst, Math.abs(T - prev));   // steepest smooth step 1.2 (sec² 45° + sec² 75°) 0.05° ≈ 0.017; the singularity jumped 6872
    prev = T; peak = Math.max(peak, T);
  }
  assert.ok(worst < 0.03, `lid slope jumps in a 0.05 deg step (e ${e}: ${worst})`);
  assert.equal(R.lidSlope(p, 45 * DEG), Math.fround(1e-6), `lid faded out by tau's clamp (e ${e})`);
  assert.equal(R.lidSlope(p, 60 * DEG), Math.fround(1e-6), `lid faded out past tau's clamp (e ${e})`);
}
const lidOff = render('lid-off-ref', lidBase), lidZero = render('lid-off-0', { ...lidBase, viewElevation: 0 }, { backTilt: 0.3 });
assert.equal(delta(lidOff, lidZero), 0, 'viewElevation 0 must be the side view exactly');
let lidScenes = 0;
for (const e of [10, 20, 30, 60]) for (const backTilt of [-0.6, -0.3, 0, 0.26, 0.6, 0.785, 1.2]) for (const acrossTilt of [0, 0.6, -0.6]) for (const fillTarget of [0.03, 0.5, 0.97]) {
  const changes = { ...lidBase, viewElevation: e }, state = { backTilt, acrossTilt, fillTarget };
  const tag = JSON.stringify({ e, ...state }), p = { ...base, ...changes }, H = R.tubeLayout(p).H, Rb = (H - 1) / 2 - p.glassWall;
  // the side view of the same state: its time-edge profile at the centre row is the edge centre xe
  render('lid-geom-side', { ...changes, viewElevation: 0 }, state); jobs.pop();
  const side = R.markBounds[0].band.xm[0][30];
  const f = render(`lid-${e}-${backTilt}-${acrossTilt}-${fillTarget}`, changes, state);
  if (!(e === 20 || e === 60) || acrossTilt < 0) jobs.pop();   // parity on a subset (the native side builds every job)
  const b = R.markBounds[0].band, T = lidT(e, backTilt), rw = lidRowsNow(Rb, H, tag);
  assert.ok(b.lid, `lid flag (${tag})`);
  // the full lid where the column has room for it (mid fill: far from the home end and the end glass); budgeted (never
  // taller) at the ends of the fill range
  const full = fillTarget === 0.5 && lidHk(lidFadeC(e, backTilt), rw, 30) < side - 1;   // (a tall lid at e 60 tipped forward meets the home end: budgeted)
  if (acrossTilt === 0) {
    assert.ok(Math.abs(b.xm[0][30] + b.w[0][30] - side) < 1e-3, `back apex at the time edge (${tag}: ${b.xm[0][30] + b.w[0][30]} vs ${side})`);
    if (full) assert.ok(Math.abs(b.w[0][30] - lidHk(lidFadeC(e, backTilt), rw, 30)) < 1e-3, `lid height k (sB - sF) at the centre (${tag}: ${b.w[0][30]} vs ${lidHk(lidFadeC(e, backTilt), rw, 30)})`);
  }
  for (let ry = 0; ry < H; ry++) {
    const dy = ry - 30, w = b.w[0][ry];
    assert.ok(Number.isFinite(b.xm[0][ry]) && w >= 0, `finite lid (${tag}, row ${ry})`);
    if (Math.abs(dy) >= Rb) assert.equal(w, 0, `lid closed past the bore (${tag}, row ${ry})`);
    else if (w > 0 && full) assert.ok(Math.abs(w - lidHk(lidFadeC(e, backTilt), rw, ry)) < 1e-3, `lid height per row k (sB - sF) (${tag}, row ${ry}: ${w} vs ${lidHk(lidFadeC(e, backTilt), rw, ry)})`);
    else if (w > 0) assert.ok(w <= lidHk(lidFadeC(e, backTilt), rw, ry) + 1e-3, `lid no taller than its rows (${tag}, row ${ry})`);
  }
  // past the bore the body's edge is the front line carried outward: on a full lid with the column straight across
  // (acrossTilt 0), the first row past the bore continues the last lid row's front line by k (sF - sF) of the rows
  if (full && acrossTilt === 0) for (const [i, j] of [[Math.ceil(30 + Rb), Math.ceil(30 + Rb) - 1], [Math.floor(30 - Rb), Math.floor(30 - Rb) + 1]]) {
    if (i < 0 || i >= H) continue;
    const want = T / rw.tg * (rw.sF[i] - rw.sF[j]), got = b.xm[0][i] - b.xm[0][j];
    assert.ok(Math.abs(got - want) < 0.75, `the front line carried past the bore (${tag}, rows ${j} -> ${i}: ${got.toFixed(3)} vs ${want.toFixed(3)})`);
  }
  // nothing drawn past the back line (or the body's soft edge, edgeSoft / 2, where the lid is closed) + 1 px but the bare tube
  const bare = render('lid-bare', { ...changes, surfaceBand: 0 }, { ...state, fillTarget: 0 }); jobs.pop();
  for (let ry = 0; ry < H; ry++) {
    const end = Math.ceil(b.xm[0][ry] + Math.max(b.w[0][ry], p.edgeSoft / 2)) + 1;
    for (let x = Math.max(0, end); x < 536; x++) assert.equal(f[ry * 536 + x], bare[ry * 536 + x], `lid past its back line (${tag}, row ${ry}, x ${x})`);
  }
  lidScenes++;
}
// fill motion: the lid moves without a one-pixel jump; the stand tilting moves its height continuously
for (const e of [20, 30]) {
  const a = render(`lid-sub-a-${e}`, { ...lidBase, viewElevation: e }, { fillPos: 0.49, backTilt: 0.26 });
  const b = render(`lid-sub-b-${e}`, { ...lidBase, viewElevation: e }, { fillPos: 0.51, backTilt: 0.26 });
  assert.ok(delta(a, b) <= 17, `lid must move without a one-pixel brightness jump (e ${e})`);
  const t0 = render(`lid-tau-a-${e}`, { ...lidBase, viewElevation: e }, { backTilt: 0.25 }); jobs.pop();
  const t1 = render(`lid-tau-b-${e}`, { ...lidBase, viewElevation: e }, { backTilt: 0.252 }); jobs.pop();
  assert.ok(delta(t0, t1) <= 17, `lid height must follow the stand without a jump (e ${e})`);
}
// rear marks under the lid (opaque liquid, contrast 0, black full-height ticks; no rim or blick): hidden like the body
// just past the front line, shown at the back line; rim and contour drawn over a black mark. surfaceFill 0 (the
// liquid's own depth) and 0.5 (the lid's depth x 1 + LID_DENS strokeA surfaceFill = 3: near the back line, where the
// path thins out, the wet share stays below 1 and the depth shows: a mark there is hidden more than at surfaceFill 0)
const LID_DENS_T = 4;   // lidLaw.ts LID_DENS, restated: the check's own expectation of lidDens
for (const fillT of [0, 0.5]) for (const e of [20, 30]) {
  // ticks 30 px wide from one wall (the hours ladder's pitch is ~45 px: no overlaps, each pixel a mark at most once)
  const scene = { ...markScene, ...lidBase, viewElevation: e, surfaceFill: fillT, surfaceRim: 0, surfaceBlick: 0, tickMinorWidthH: 30, tickMajorWidthH: 30, tickPosH: 0 };
  const tag = `e ${e}, surfaceFill ${fillT}`, sfx = fillT ? `-fill${fillT}` : '';
  const f = render(`lid-marks-${e}${sfx}`, scene, { backTilt: 0.26 }), b = R.markBounds[0].band, xm = b.xm[0][30], w = b.w[0][30], hw = b.hw;
  // (through the surface a column shows the rear wall moved along the tube: destination x the source x - round(off / 16),
  // the ticks' mapping (render tickLidSpan); the dry frame has no lid, so its mark is read at the source column)
  const offF = Int16Array.from(R.lidOffTest()), srcX = (x) => x - ((offF[x] + 8) >> 4);
  const g = render(`lid-marks-noticks-${e}${sfx}`, { ...scene, ticksH: false }, { backTilt: 0.26 });
  // dry past the body: a band below visible opacity (strokeA < 1/255: no lid layers; surfaceBand 0 has no lid at all)
  const d = render('lid-marks-dry', { ...scene, surfaceBand: 0.002 }, { backTilt: 0.26 }); jobs.pop();
  const at = (fr, x) => fr[30 * 536 + x];
  // the lid's depth, independently of the renderer: 1 + LID_DENS x stroke opacity x surfaceFill
  const densT = 1 + LID_DENS_T * Math.min(1, 1.6 * { ...base, ...scene }.surfaceBand) * Math.max(0, Math.min(1, fillT));
  assert.ok(Math.abs(b.lidDens - densT) < 1e-12, `the lid's depth (${tag}: ${b.lidDens} vs ${densT})`);
  // under the lid (full pixel past the body ramp) the mark shows the dry share of what it shows dry: 1 - wet, wet the
  // liquid over the rear wall there, the absorption along the refracted path at the lid's depth (lidLaw.ts lidWet on
  // q x densT: this liquid is opaque, so a mark is hidden from the front line until the path thins out near the back
  // line); u = 0 at the body's ramp, 1 at the back line
  let n = 0, shown = 0, hidden = 0, deep = 0;
  assert.ok(b.law && b.lidQ, `the lid publishes its law (${tag})`);
  for (let x = Math.ceil(xm + hw); x + 1 <= xm + w; x++) {
    const dry = delta([at(d, srcX(x))], [at(g, x)]);
    if (dry < 150) continue;   // no mark there
    const u = (x + 0.5 - xm + hw) / (w + hw), seen = delta([at(f, x)], [at(g, x)]);
    // (the law's own coordinate: 0 at the front line itself; surfaceBand's share of it, lidPb)
    const wet = Math.min(1, b.lidPb * Math.min(1, w) * lidWet(b.law, b.lidQ[30] * densT, (x + 0.5 - xm) / w));
    assert.ok(Math.abs(seen - dry * (1 - wet)) <= 20, `mark under the lid seen through the liquid path (${tag}, x ${x}: ${seen} vs ${dry} x ${(1 - wet).toFixed(3)})`);
    if (u < 0.45) { assert.ok(seen <= 0.5 * dry, `an opaque liquid hides a mark under the lid's front part (${tag}, x ${x}, u ${u.toFixed(2)}: ${seen} of ${dry})`); hidden++; }
    if (u > 0.92 && fillT === 0) { assert.ok(seen >= 0.5 * dry, `the mark shows again where the liquid thins out at the back line (${tag}, x ${x}, u ${u.toFixed(2)}: ${seen} of ${dry})`); shown++; }
    // where the depth matters: the wet share at the liquid's own depth differs from the lid's by more than the tolerance
    const wet1 = Math.min(1, b.lidPb * Math.min(1, w) * lidWet(b.law, b.lidQ[30], (x + 0.5 - xm) / w));
    if (dry * (wet - wet1) > 40) deep++;
    n++;
  }
  // (surfaceFill 0.5: the dense lid's front part is near the mark's own black, so the test skips it as "no mark there")
  assert.ok(n >= 4 && (fillT > 0 || hidden + shown >= 1), `test scene must put a mark under the lid (${tag}: ${n} px, ${hidden} in its front part, ${shown} at the back line)`);
  if (fillT > 0) console.log(`Desk-view lid marks (${tag}): lidDens ${b.lidDens}, ${n} mark px under the lid, ${deep} where the depth moves the mark by > 40/255`);
  if (fillT > 0) assert.ok(deep >= 1, `test scene must show the lid's depth (${tag}: ${deep} px where it moves the mark by more than twice the tolerance)`);
  if (fillT > 0) continue;
  const r = render(`lid-marks-rim-${e}`, { ...scene, surfaceRim: 1 }, { backTilt: 0.26 }), rn = render(`lid-marks-rim-noticks-${e}`, { ...scene, surfaceRim: 1, ticksH: false }, { backTilt: 0.26 });
  const fl = Math.floor(xm);   // the pixel the front line crosses
  assert.ok(delta([at(r, fl)], [at(rn, fl)]) < delta([at(rn, fl)], [black]), `front rim kept over a black mark (e ${e})`);
}
// A rear tick the lid's front line sweeps over (the user: "when the surface covers the tick, it grows thick for a while
// (ca x5)" at a high viewElevation): through the surface destination d shows source d - round(off(d) / 16), and the
// offset's coverage ramp at the front line folds that mapping back, so a tick just below the front line is seen twice, in
// the body and again just past the front line. Each run of the mapping is its own span (render tickLidSpan, at most
// TICK_RUNS_MAX runs, each at most floor(1.5 w)): two thin copies, not one hull from the body image to the lid image (e 50:
// 3 px -> 20 px). The front line swept in 1/2 px steps over the tick at 268, transparent liquid, black ticks the full tube
// height, no emboss / parallax, the lid's own layers off: every drawn run at most 1.5x the dry width, at most 3 runs, the
// fold exercised (two runs seen); one frame per elevation goes to the native parity.
{
  const TICK_RUNS_MAX_T = 3;   // render.ts TICK_RUNS_MAX, restated
  const sc = { ...lidBase, digits: false, liquidTransparency: 1, markContrast: 0, surfaceFill: 0, surfaceRim: 0, surfaceBlick: 0,
    ticksH: true, tickStepH: 1, tickMinorHeightH: 61, tickMajorHeightH: 61, tickColorH: '#000000', tickMajorColorH: '#000000',
    tickEmboss: 0, tickParallax: 0, tickPosH: 0 };
  const XC = 268;   // round(6 x 536 / 12): the hours tick the sweep passes (the next ones 45 px away)
  const runsOf = (f, g) => { const out = []; let a = -1;   // the drawn tick's column runs near XC
    for (let x = XC - 22; x <= XC + 23; x++) { let on = false;
      if (x <= XC + 22) for (let ry = 2; ry < 59 && !on; ry++) on = delta([f[ry * 536 + x]], [g[ry * 536 + x]]) > 60;
      if (on && a < 0) a = x; else if (!on && a >= 0) { out.push(x - a); a = -1; } }
    return out; };
  const lines = []; let twoRuns = 0;
  const over0 = R.tickRunOverflow ? R.tickRunOverflow() : 0;
  for (const tw of [2, 3]) for (const e of [19, 25, 30, 40, 50]) {
    const scW = { ...sc, viewElevation: e, tickMinorWidthH: tw, tickMajorWidthH: tw };
    // dry: the front line far below the tick
    const dry = runsOf(render('lid-tickw-dry', scW, { backTilt: 0.26, fillPos: -120 }), render('lid-tickw-dry-n', { ...scW, ticksH: false }, { backTilt: 0.26, fillPos: -120 }));
    jobs.pop(); jobs.pop();
    assert.ok(dry.length === 1 && dry[0] === tw, `tick sweep: the dry tick is one ${tw} px run (e ${e}: ${dry})`);
    let worst = 0, worstAt = '', most = 0, mostAt = '', under = 0;
    for (let q = -20; q <= 160; q++) {   // the front line (268 + fillPos - the lid's height) from ~0.4 lid heights over the tick to 25 px past it
      const st = { backTilt: 0.26, fillPos: q * 0.5 };
      const f = render('lid-tickw', scW, st), off = R.lidOffTest(); let onTick = false;
      for (let x = XC - 22; x <= XC + 22; x++) if (off[x] !== 0) onTick = true;
      const g = render('lid-tickw-n', { ...scW, ticksH: false }, st);
      jobs.pop(); jobs.pop();
      if (onTick) under++;
      const runs = runsOf(f, g), w = Math.max(0, ...runs), at = `fillPos ${st.fillPos}, front line ${R.markBounds[0].hi[30].toFixed(2)}, runs ${runs.join(' ')}`;
      if (w > worst) { worst = w; worstAt = at; }
      if (runs.length > most) { most = runs.length; mostAt = at; }
      if (runs.length >= 2) twoRuns++;
    }
    lines.push(`e ${e} w ${tw}: run <= ${worst} px (${(worst / tw).toFixed(2)}x), <= ${most} runs`);
    assert.ok(under >= 20, `tick sweep: the lid's offsets reach the tick (e ${e}, w ${tw}: ${under} frames)`);
    assert.ok(worst <= 1.5 * tw, `tick sweep: a ${tw} px tick drawn as a ${worst} px run under the lid's front line (e ${e}, ${worstAt})`);
    assert.ok(most <= TICK_RUNS_MAX_T, `tick sweep: ${most} runs drawn, more than ${TICK_RUNS_MAX_T} (e ${e}, w ${tw}, ${mostAt})`);
    if (tw === 3) render(`lid-tickw-${e}`, scW, { backTilt: 0.26, fillPos: 0.6 * { 19: 17.5, 25: 23.1, 30: 27.9, 40: 38.2, 50: 50.4 }[e] + 12 });   // native parity: the tick ~12 px below the front line
  }
  assert.ok(twoRuns >= 10, `tick sweep: the fold must show the tick twice somewhere (${twoRuns} frames with two runs)`);
  assert.ok(!R.tickRunOverflow || R.tickRunOverflow() === over0, `tick sweep: a tick had more runs than TICK_RUNS_MAX (${R.tickRunOverflow && R.tickRunOverflow() - over0})`);
  console.log(`Desk-view tick under the sweeping front line (dry 2 / 3 px; ${twoRuns} frames show it twice): ${lines.join('; ')}`);
}
// A rear mark under the lid is seen through the surface (model.md "Revised after Astra"): its column's wet share counts the
// lid's rows, [max(ceil lo, ceil hi), ceil(hi + lid height)) (the drawn lid, band.w[0], up to the back contact line; the
// float32 sum the firmware takes), at 26/256 of a row each (LID_WARP_W26, restated here), the check's own count; and the
// column takes the along-tube offset round(16 dS(u_c) r k c) (1/16 px: the law's dS at the column's place u_c on the centre
// row's lid, r the bore, k the fade, c = min(1, lid rows / 2r)), rebuilt here from the renderer's key; both must change
// where the lid is over the marks (else this scene would not test them).
const LID_WARP_W26_T = 26;
for (const e of [20, 30]) {
  const scene = { ...markScene, ...lidBase, viewElevation: e, surfaceFill: 0, surfaceRim: 0, surfaceBlick: 0, tickMinorWidthH: 30, tickMajorWidthH: 30, tickPosH: 0 };
  render(`lid-share-${e}`, scene, { backTilt: 0.26 }); jobs.pop();
  const b = R.markBounds[0], w = b.band.w[0], H = R.tubeLayout({ ...base, ...scene }).H, share = R.wetShareTest();
  assert.ok(b.band && b.band.lid, `lid share scene draws its lid (e ${e})`);
  const nL = new Int32Array(536), cov = new Float32Array(536);
  for (let ry = 0; ry < H; ry++) {   // the lid rows' fractional overlap per column (Astra review 7: continuous coverage)
    const s0 = b.hi[ry], hiW = Math.fround(b.hi[ry] + w[ry]);
    if (hiW > s0) for (let x = Math.max(0, Math.floor(s0)); x < Math.min(536, Math.ceil(hiW)); x++) cov[x] = Math.fround(cov[x] + Math.fround(Math.min(hiW, x + 1) - Math.max(s0, x)));
  }
  const count = (ext) => { const n = new Int32Array(536 + 1), m = new Int32Array(536 + 1);
    for (let ry = 0; ry < H; ry++) {
      const a = Math.max(0, Math.min(536, Math.ceil(b.lo[ry]))), bb = Math.max(0, Math.min(536, Math.ceil(b.hi[ry])));
      if (bb > a) { n[a]++; n[bb]--; }
      const b0 = Math.max(a, bb), c = Math.max(0, Math.min(536, Math.ceil(Math.fround(b.hi[ry] + w[ry]))));
      if (ext && c > b0) { m[b0]++; m[c]--; }
    }
    const out = []; for (let x = 0, k = 0, l = 0; x < 536; x++) { k += n[x]; l += m[x]; if (ext) nL[x] = l; out.push(Math.floor((k * 256 + l * LID_WARP_W26_T + (H >> 1)) / H)); } return out; };
  const want = count(true), body = count(false);
  let moved = 0;
  const offR = R.lidOffTest();   // (a column with an offset keeps its share in 1..255: the ramp path takes the offset)
  for (let x = 0; x < 536; x++) { const wx = offR[x] !== 0 ? Math.max(1, Math.min(255, want[x])) : want[x]; assert.equal(share[x], wx, `wet share over the lid (e ${e}, column ${x}: ${share[x]} vs ${wx}, body only ${body[x]})`); if (want[x] !== body[x]) moved++; }
  assert.ok(moved >= 8, `the lid changes the share of the columns it covers (e ${e}: ${moved} columns)`);
  // the offsets: rebuilt from the renderer's key (its law's dS), the fade k, the bore r = Rb
  const Rb = (H - 1) / 2 - { ...base, ...scene }.glassWall, law = lidRowsNow(Rb, H, `share ${e}`).law, F = Math.fround;
  const k = lidFadeC(e, 0.26), off = R.lidOffTest(), xmC = b.hi[30], wC = w[30];
  const at = (tab, u) => { const v = F(Math.max(0, Math.min(1, u)) * 32), i = Math.min(31, Math.trunc(v)), f = F(v - i); return F(tab[i] + F(F(tab[i + 1] - tab[i]) * f)); };
  let offN = 0, offMax = 0, offWorst = 0;
  for (let x = 0; x < 536; x++) {
    let o16 = 0;
    if (cov[x] > 0) {
      const c = Math.min(1, F(cov[x] / F(2 * Rb))), uc = Math.max(0, Math.min(1, F(F(F(x + 0.5) - xmC) / wC)));
      o16 = Math.floor(F(F(F(F(F(at(law.dS, uc) * Rb) * F(k)) * c) * 16) + 0.5));
    }
    offWorst = Math.max(offWorst, Math.abs(off[x] - o16));   // (k: the check's own double fade, the renderer's float32: a 1/16 px step at most)
    if (o16) { offN++; offMax = Math.max(offMax, Math.abs(o16)); }
  }
  assert.ok(offWorst <= 1 && offN >= 8, `the lid's along-tube offsets (e ${e}: ${offN} columns, largest ${offMax / 16} px, worst ${offWorst}/16 off the check's own)`);
  console.log(`Desk-view lid wet share (e ${e}): ${moved} columns take the lid's rows at 26/256 (share at the centre line's back apex ${share[Math.floor(b.hi[30] + w[30]) - 1]} vs body only ${body[Math.floor(b.hi[30] + w[30]) - 1]}); ${offN} columns offset along the tube, up to ${(offMax / 16).toFixed(2)} px (renderer vs check: worst ${offWorst}/16)`);
}
// Astra review 6 (medium): the keyed pose must not collapse the lid at a small positive elevation. viewElevation 0.05 deg,
// H 51, glassWall 6.5, contactAngle 60, half full: tau -30 deg first, then -29.964 -> -29.963 deg (before: keyed delta
// 0.5244140625 -> 0.5234375 rad, tg 0.0013 -> 0, 548 px, 65.8/255). delta is now e less the keyed tau and the drawn lid
// the keyed rows times the fade: the step moves nothing beyond a rounding step; and a fine tau sweep there, and e down
// to 0+ at two tilts, move the frame continuously.
{
  const sc = { ...lidBase, tubeHeight: 51, glassWall: 6.5, contactAngle: 60 }, st = { fillTarget: 0.5 };
  render('astra6-init', { ...sc, viewElevation: 0.05 }, { ...st, backTilt: -30 * DEG }); jobs.pop();
  const f0 = render('astra6-a', { ...sc, viewElevation: 0.05 }, { ...st, backTilt: -29.964 * DEG });
  const f1 = render('astra6-b', { ...sc, viewElevation: 0.05 }, { ...st, backTilt: -29.963 * DEG });
  let n6 = 0; for (let i = 0; i < f0.length; i++) if (f0[i] !== f1[i]) n6++;
  const d6 = delta(f0, f1);
  assert.ok(d6 <= 4, `Astra review 6: 0.001 deg at e 0.05 deg moved ${n6} px by up to ${d6}/255`);
  let sw = 0, prev = null, swAt = null, prevKey = null;
  for (let q = -500; q <= 500; q++) {
    const tau = (-30 + q * 0.002) * DEG, f = render('astra6-sweep', { ...sc, viewElevation: 0.05 }, { ...st, backTilt: tau }); jobs.pop();
    const key = R.lidTestRows(0).key.slice(0, 2).join(',');
    if (prev) { const d = delta(prev, f); if (d > sw) { sw = d; let k = 0; for (let i = 0; i < f.length; i++) if (delta([f[i]], [prev[i]]) === d) { k = i; break; }
      swAt = `tau ${(tau / DEG).toFixed(3)} deg, px ${k % 536},${Math.floor(k / 536)}, ${R.markBounds[0].band ? 'w ' + R.markBounds[0].band.w[0][Math.floor(k / 536)].toFixed(3) : ''}, key ${prevKey} -> ${key}`; } }
    prev = f; prevKey = key;
  }
  // (a re-key of tau, 1/1024 rad, reshapes the keyed rows: at e 0.05 deg the lid is a few tenths of a px there; the same
  // bound as the e 20 sweep below)
  assert.ok(sw <= 17, `tau sweep at e 0.05 deg (-31..-29 deg, 0.002 deg steps): a frame step of ${sw}/255 at ${swAt}`);
  // e down to 0+ in 0.001 deg steps (0.3 .. 0.001 deg) at two tilts: the lid shrinks continuously to its e -> 0 shape
  // (viewElevation 0 itself is the side view, off by design)
  let ew = 0, ewAt = '', wEnd = [];
  for (const tau of [-30, 13]) { let pe = null; for (let i = 300; i >= 1; i--) { const e = i * 0.001, f = render('astra6-e', { ...sc, viewElevation: e }, { ...st, backTilt: tau * DEG }); jobs.pop();
    if (pe) { const d = delta(pe, f); if (d > ew) { ew = d; ewAt = `tau ${tau}, e ${e.toFixed(3)}`; } } pe = f; }
    wEnd.push(Math.max(...R.markBounds[0].band.w[0]).toFixed(3)); }
  assert.ok(ew <= 17, `e -> 0+ (0.3 .. 0.001 deg in 0.001 deg at tau -30 / 13): a frame step of ${ew}/255 at ${ewAt}`);
  console.log(`Astra review 6 scenario (e 0.05 deg, tau -29.964 -> -29.963): ${n6} px changed, up to ${d6.toFixed(2)}/255 (was 548 px, 65.8/255); tau sweep -31..-29 deg in 0.002 deg: <= ${sw.toFixed(2)}/255 a step (at ${swAt}); e 0.3 .. 0.001 deg in 0.001 deg at tau -30 / 13: <= ${ew.toFixed(2)}/255 a step (at ${ewAt}), the tallest lid row at e 0.001: ${wEnd.join(' / ')} px.`);
}
// Astra review 7 (two mediums): the along-tube offsets of rear marks under the lid move continuously. (1) Near a grazing
// refracted ray the law's dS fades out (was: 0 -> the clamp, column 255 0 -> 19.3 px for 0.01 deg at e 20, tau -43.6);
// (2) the lid's coverage of a column is its rows' fractional overlap (was whole rows: 2.44 -> 1.5 px for fillPos
// 0.367 -> 0.368 at e 22, tau 13). Marks on (digits), the lid's own layers off.
{
  const sc = { ...marks, ...lidBase, tubeHeight: 51, glassWall: 6.5, contactAngle: 60, liquidTransparency: 1, surfaceFill: 0, surfaceRim: 0, surfaceBlick: 0 };
  const offNow = () => Int16Array.from(R.lidOffTest());
  const step = (a, b) => { let m = 0; for (let x = 0; x < a.length; x++) m = Math.max(m, Math.abs(a[x] - b[x])); return m; };
  let w1 = 0, w1At = '', prev = null;
  for (let q = 0; q <= 100; q++) {
    const tau = (-44.1 + q * 0.01) * DEG; render('astra7-graze', { ...sc, viewElevation: 20 }, { fillPos: 20, backTilt: tau }); jobs.pop();
    const o = offNow(); if (prev) { const d = step(prev, o); if (d > w1) { w1 = d; w1At = (tau / DEG).toFixed(2); } } prev = o;
  }
  assert.ok(w1 <= 16, `Astra review 7 (1): an offset step of ${w1 / 16} px for 0.01 deg at tau ${w1At} deg (e 20, fillPos 20)`);
  let w2 = 0, w2At = ''; prev = null;
  for (let q = 0; q <= 200; q++) {
    const fp = q * 0.005; render('astra7-cov', { ...sc, viewElevation: 22 }, { fillPos: fp, backTilt: 13 * DEG }); jobs.pop();
    const o = offNow(); if (prev) { const d = step(prev, o); if (d > w2) { w2 = d; w2At = fp.toFixed(3); } } prev = o;
  }
  assert.ok(w2 <= 2, `Astra review 7 (2): an offset step of ${w2 / 16} px for fillPos + 0.005 px at ${w2At} (e 22, tau 13)`);
  const f0 = render('astra7-cov-a', { ...sc, viewElevation: 22 }, { fillPos: 0.367, backTilt: 13 * DEG });
  const f1 = render('astra7-cov-b', { ...sc, viewElevation: 22 }, { fillPos: 0.368, backTilt: 13 * DEG });
  console.log(`Astra review 7: grazing sweep (tau -44.1..-43.1 deg in 0.01, e 20) offset step <= ${w1 / 16} px (at ${w1At}); fillPos 0..1 in 0.005 (e 22, tau 13) <= ${w2 / 16} px (at ${w2At}); fillPos 0.367 -> 0.368: ${delta(f0, f1).toFixed(2)}/255`);
}
// The sides (model.md "The sides"): the lid's light toward the walls on both sides (the room mirrored by the side
// meniscus, half the blick at the walls), not only on the key light's rows. A dark liquid, so the white light reads; both
// scenes also go to the native parity.
{
  const sc = { ...lidBase, viewElevation: 22, glassWall: 6.5, contactAngle: 50, surfaceRim: 0, surfaceFill: 0, liquidTransparency: 0.9,
    liquid: '#203060', liquidHi: '#203060', liquidLo: '#203060', tubeBack: '#303030' };
  const f1 = render('lid-sides-blick', { ...sc, surfaceBlick: 1 }, { backTilt: 13 * DEG });
  const H = R.tubeLayout({ ...base, ...sc }).H, Rb = (H - 1) / 2 - 6.5, yc = (H - 1) / 2;
  const f0 = render('lid-sides-none', { ...sc, surfaceBlick: 0 }, { backTilt: 13 * DEG });
  const lit = [0, 0];
  for (let ry = 0; ry < H; ry++) {
    const d = Math.abs(ry - yc); if (!(d > Rb - 2.5 && d <= Rb)) continue;
    let m = 0; for (let x = 0; x < 536; x++) m = Math.max(m, delta([f1[ry * 536 + x]], [f0[ry * 536 + x]]));
    lit[ry < yc ? 0 : 1] = Math.max(lit[ry < yc ? 0 : 1], m);
  }
  // the light follows the lid's size (lidFade): tipped back to 30 deg (fade 0.5) the light is about half (both to the native parity)
  const g1 = render('lid-sides-blick-30', { ...sc, surfaceBlick: 1 }, { backTilt: 30 * DEG }), g0 = render('lid-sides-none-30', { ...sc, surfaceBlick: 0 }, { backTilt: 30 * DEG });
  let m13 = 0, m30 = 0; for (let i = 0; i < f1.length; i++) { m13 = Math.max(m13, delta([f1[i]], [f0[i]])); m30 = Math.max(m30, delta([g1[i]], [g0[i]])); }
  assert.ok(m30 < 0.75 * m13 && m30 > 0.2 * m13, `the light fades with the lid's size (tau 13: ${m13.toFixed(1)}, tau 30: ${m30.toFixed(1)})`);
  console.log(`Desk-view lid light by its size: the largest light ${m13.toFixed(1)}/255 at tau 13, ${m30.toFixed(1)}/255 at tau 30 (lidFade 0.5)`);
  assert.ok(lit[0] >= 30 && lit[1] >= 30, `the lid lit toward both walls (${lit.map((v) => v.toFixed(1)).join(' / ')}/255)`);
  console.log(`Desk-view lid sides: the light toward the walls ${lit.map((v) => v.toFixed(1)).join(' / ')}/255 (surfaceBlick 1 vs 0)`);
}
// The meniscus seen from below (model.md "Light with the lid's size; the ends"; Astra astra-model4.md): the rows' uS
// against the check's own double restatement of Astra's closed form, and her pins (stand, r 18.5, Ro 25, theta 50:
// 1.979 px at the centre, 0.421 px at b = r; 0 past the water's reach).
{
  const DEGR = Math.PI / 180, tau = 13 * DEGR, delta = 9 * DEGR, r = 18.5, Ro = 25, th = 50, H = 51, nl = 4 / 3, ng = 1.5;
  const law = newLidLaw(); lidLawBuild(law, tau, delta, th, 0.86, Ro / r);
  const o = newLidRows(H); lidRowsBuild(o, law, H, tau, delta, r, Ro);
  const ref = (b) => {
    const tT = Math.tan(tau), tD = Math.tan(delta), p = Math.sin(delta), C = Math.cos(delta), G = Math.sqrt(ng * ng - p * p), W = Math.sqrt(nl * nl - p * p);
    const bL = Math.min(Ro, r * W / C), bb = Math.min(b, bL), q = C * bb / G, u = bb / Ro, v = q / Ro, co = Math.sqrt(1 - u * u), cg = Math.sqrt(1 - v * v);
    const sa = u * cg - v * co, ca = co * cg + u * v, hg = Math.sqrt(Math.max(0, r * r - q * q)), lg = (Ro * Ro - r * r) / (Ro * cg + hg);
    const YF = q * ca + hg * sa, ZF = hg * ca - q * sa, sF = -ZF * tT + (-Ro * co * tD + p / G * lg), beta = C * b / W;
    if (beta >= r) return 0;
    const h = Math.sqrt(r * r - beta * beta), Dz = (-h * ZF - beta * YF) / (r * r), m = p / W - tT * Dz, a = r / Math.cos(th * DEGR), ah = Math.sqrt(a * a - r * r);
    const ts = Math.min(2 * h, Math.max(0, h - m * Math.sqrt(a * a - beta * beta) / Math.sqrt(1 + m * m)));
    return Math.max(0, sF - (sF + m * ts + ts * (ts - 2 * h) / (ah + Math.sqrt(ah * ah + ts * (2 * h - ts)))));
  };
  let worst = 0;
  for (let ry = 0; ry < H; ry++) worst = Math.max(worst, Math.abs(o.uS[ry] - ref(Math.abs(ry - (H - 1) / 2))));
  const c0 = ref(0), cr = ref(r);
  assert.ok(worst < 2e-3 && Math.abs(c0 - 1.979) < 0.01 && Math.abs(cr - 0.421) < 0.01 && ref(1.25 * r) === 0, `the meniscus seen from below (worst ${worst}, centre ${c0}, b = r ${cr})`);
  console.log(`Desk-view lid underside band: rows vs the check's restatement worst ${worst.toExponential(2)} px; centre ${c0.toFixed(3)}, b = r ${cr.toFixed(3)} px (Astra 1.979 / 0.421)`);
}
// The lid's budget (Astra review 4 item 1): the front line never passes the home profile (a short free slug keeps its
// body's bounds ordered; the stepper's surfaces too), the lid shuts as the time edge closes against the end glass
// (fizzExposed bit 1 clear: no lid published), empty columns finite, remaining mode (vertical: not mirrored) the same. Item 2: under a cap (+-,
// still and moving) the back line's centre apex stays at the time edge (the side view's centre-row edge).
let lidBudget = 0;
const lidCheck = (tag, changes, state) => {
  const ch = { ...lidBase, viewElevation: 20, ...changes }, p = { ...base, ...ch }, H = R.tubeLayout(p).H;
  render(`lid-budget-${tag}`, ch, state);
  const b = R.markBounds[0].band, st = R.fizzTestState(0);
  for (let ry = 0; ry < H; ry++) {
    assert.ok(Number.isFinite(st.surf[ry]) && Number.isFinite(st.surfL[ry]) && st.strokeR[ry] >= 0, `lid inputs finite (${tag}, row ${ry})`);
    // ordered on every row, zero width too (review 5 item 2): home <= front (body end) <= back line
    if (b && b.lid && p.freeLiquid) assert.ok(st.surf[ry] >= st.surfL[ry], `front line behind the home profile (${tag}, row ${ry}: ${st.surf[ry]} vs ${st.surfL[ry]}, width ${st.strokeR[ry]})`);
    if (b && b.lid && p.freeLiquid) assert.ok(b.xm[0][ry] >= b.xm[1][ry], `body bounds crossed (${tag}, row ${ry}: front ${b.xm[0][ry]} home ${b.xm[1][ry]}, width ${b.w[0][ry]})`);
    if (!(st.exposed & 1)) assert.equal(st.strokeR[ry], 0, `a lid at a closed time edge (${tag}, row ${ry})`);
  }
  lidBudget++;
  return { b, st };
};
for (const backTilt of [0, 0.26, 0.6]) for (const e of [20, 60]) {
  lidCheck(`slug16-${backTilt}-${e}`, { freeLiquid: true, glassWall: 3, viewElevation: e }, { backTilt, slugPos: 60, fillTarget: 16.08 / 536 });
  lidCheck(`slug4-${backTilt}-${e}`, { freeLiquid: true, glassWall: 3, viewElevation: e }, { backTilt, slugPos: 200, fillTarget: 4 / 536, slugVel: 30 }); jobs.pop();
  for (const fillTarget of [0, 0.002, 0.95, 0.99, 0.999, 1]) { lidCheck(`fill-${fillTarget}-${backTilt}-${e}`, { viewElevation: e }, { backTilt, fillTarget }); jobs.pop(); }
  const { b } = lidCheck(`remaining-${backTilt}-${e}`, { remaining: true, viewElevation: e }, { backTilt }); jobs.pop();
  assert.ok(b && b.lid, `remaining mode (vertical: not mirrored) keeps the lid (${backTilt}, ${e})`);
}
{   // Astra review 5 item 2: H 61, wall 3, contact angle 70°, e 60°, τ 0, free slug at 60 of length 16.08 (row 3 had home
    // 55.44 / front 29.31 / width 0: crossed by 26 px)
  const { b, st } = lidCheck('astra5-slug16-ca70', { freeLiquid: true, glassWall: 3, viewElevation: 60, contactAngle: 70 }, { backTilt: 0, slugPos: 60, fillTarget: 16.08 / 536 });
  assert.ok(b && b.lid && (st.exposed & 1), 'review 5 repro draws its lid');
  assert.ok(b.xm[0][3] >= b.xm[1][3] && st.surf[3] >= st.surfL[3], `review 5 repro: row 3 ordered (front ${b.xm[0][3]}, home ${b.xm[1][3]})`);
}
{   // full: closed, no lid at all
  const { st } = lidCheck('full-closed', { viewElevation: 60 }, { backTilt: 0.26, fillTarget: 1 }); jobs.pop();
  assert.ok(!(st.exposed & 1) && st.strokeR.every((v) => v === 0), 'full column: closed time edge, no lid');
}
for (const cap of [-4, 4]) for (const fillVel of [0, 10, -10]) {
  const state = { backTilt: 0.26, cap, fillVel };
  render('lid-cap-side', { ...lidBase, viewElevation: 0 }, state); jobs.pop();
  const side = R.markBounds[0].band ? R.markBounds[0].band.xm[0][30] : NaN;
  const { b } = lidCheck(`cap${cap}-${fillVel}`, {}, state);
  if (cap > 0 || fillVel !== 0) jobs.pop();
  assert.ok(Math.abs(b.xm[0][30] + b.w[0][30] - side) < 1e-3, `back apex at the time edge under a cap (cap ${cap}, fillVel ${fillVel}: ${b.xm[0][30] + b.w[0][30]} vs ${side})`);
}
// The stand's tilt (signed, < 0 forward) at e 20: the lid height 2 T R per τ (the user's table), and a continuous sweep
// of τ from -45° to 45° in 0.25° steps: the centre lid height and the frame move without a jump.
{
  const e = 20, Rb = (R.tubeLayout({ ...base, ...lidBase }).H - 1) / 2 - base.glassWall, rows = [];
  for (const deg of [-30, -10, 0, 13, e + 10, e + 20, e + 35]) {
    render(`lid-tau-${deg}`, { ...lidBase, viewElevation: e }, { backTilt: deg * DEG });
    const H = R.tubeLayout({ ...base, ...lidBase }).H, w = R.markBounds[0].band.w[0][30], T = lidT(e, deg * DEG), wT = lidHk(lidFadeC(e, deg * DEG), lidRowsNow(Rb, H, `tau ${deg}`), 30);
    assert.ok(Math.abs(w - wT) < 1e-3, `lid height at tau ${deg} deg: ${w} vs ${wT}`);
    rows.push(`${deg}° T ${T.toFixed(4)} (${w.toFixed(2)} px)`);
  }
  // (a frame step is allowed 17/255 plus half a full-contrast edge's sweep of the row's front line, 128 x |d xm|: the
  // meniscus' underside band under the front line (model.md "the ends") is a bright band whose soft front edge moves
  // with the line, an anti-aliased edge's motion, not a jump)
  let prev = null, prevW = null, prevXm = null, worstW = 0, worstD = 0, worstAt = 0, worstPx = null;
  for (let q = -900; q <= 900; q++) {   // 0.05 deg steps: the height follows T(tau) exactly, each frame within a rounding step of the last
    const tau = q * 0.05 * DEG, f = render('lid-sweep', { ...lidBase, viewElevation: e }, { backTilt: tau }); jobs.pop();
    const H = R.tubeLayout({ ...base, ...lidBase }).H, w = R.markBounds[0].band.w[0][30], wT = lidHk(lidFadeC(e, tau), lidRowsNow(Rb, H, `sweep ${q}`), 30);   // a lid under 1/255 opacity draws nothing (render lid())
    const wX = Math.min(1, 1.6 * { ...base, ...lidBase }.surfaceBand) * Math.min(1, wT) < 1 / 255 ? 0 : wT;
    assert.ok(Math.abs(w - wX) < 1e-3, `lid height off T(tau) at ${(tau / DEG).toFixed(2)} deg: ${w} vs ${wX}`);
    const xmNow = Float32Array.from(R.markBounds[0].band.xm[0]);
    if (prev) { worstW = Math.max(worstW, Math.abs(w - prevW));
      if (Math.abs(w - prevW) <= 0.2) for (let i = 0; i < f.length; i++) {   // (steeper steps: the front line itself moves; its height is checked above)
        const ry = Math.floor(i / 536), dd = Math.max(0, delta([f[i]], [prev[i]]) - 128 * Math.abs(xmNow[ry] - prevXm[ry]));
        if (dd > worstD) { worstD = dd; worstAt = tau / DEG; worstPx = [i % 536, ry, w]; }
      } }
    prev = f; prevW = w; prevXm = xmNow;
  }
  assert.ok(worstD <= 17, `lid frame jumps while tau sweeps: ${worstD}/255 (past the front line's sweep) in a 0.05 deg step moving the lid <= 0.2 px, at ${worstAt.toFixed(2)} deg, px ${worstPx}`);
  console.log(`Desk-view lid tilt (e ${e}): ${rows.join(', ')}; sweep -45..45 deg in 0.05 deg: height = k (sB - sF) throughout, worst step ${worstW.toFixed(3)} px, frame step <= ${worstD.toFixed(2)}/255 where the lid moves <= 0.2 px (at ${worstAt.toFixed(2)} deg, px ${worstPx}).`);
}
console.log(`Desk-view lid budget: ${lidBudget} scenes (short slugs, empty / full / closed, remaining, +-cap still and moving) passed.`);
// parity scenes: the user's look ingredients (light back, see-through wash, blick, bitmap rear digits, residue, a receding
// edge, the home edge of a free slug, hard edge, mirrored scale)
const lidLook = { ...lidBase, viewElevation: 20, surfaceFill: 0.25, surfaceBlick: 0.9, surfaceTone: 1, surfaceRim: 0.6, liquidTransparency: 0.72 };
render('lid-look', lidLook, { backTilt: 0.26 });
render('lid-look-digits', { ...lidLook, digits: true, digitFont: 0, digitScaleX: 2.5, digitScaleY: 2, ticksH: true, markContrast: 26 }, { backTilt: 0.26, fillTarget: 0.47 });
render('lid-look-residue', { ...lidLook, traces: true, traceAmount: 2, wetFilm: 8 }, { backTilt: 0.26, filmFree: 0.6 }, base, true);
render('lid-look-receding', lidLook, { backTilt: 0.26, fillVel: -10 });
render('lid-look-free', { ...lidLook, freeLiquid: true }, { backTilt: 0.26, slugPos: 60 });
render('lid-look-hard', { ...lidLook, edgeSoft: 0 }, { backTilt: 0.13, fillPos: 0.3 });
render('lid-look-remaining', { ...lidLook, remaining: true }, { backTilt: 0.4 });
render('lid-look-dark', { ...lidLook, tubeBack: '#000000', tubeBack2: '#000000' }, { backTilt: 0.26, edgeLight: 0.3 });
console.log(`Desk-view lid: ${lidScenes} geometry scenes (elevation x back tilt x across x fill) passed.`);
fs.writeFileSync(path.join(out, 'jobs.json'), JSON.stringify(jobs));
console.log(`Meniscus: symmetry, subpixel motion, flattening, residue, receding edge, gradient passed; ${jobs.length} parity scenes.`);
