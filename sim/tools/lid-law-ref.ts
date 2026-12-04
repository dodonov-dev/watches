// The desk-view lid's law (src/lidLaw.ts) on a job file (argv[2]), the sim side of firmware/tools/check_lid_law.py.
// Input lines: "W tau delta thetaDeg transparency ror" (a law; ror = Ro / r, the back glass of dS), "P q u" (a point of the last law), "R radius" (lidRimW of the
// last law), "K angle key" (lidKey); numbers as float32 bits in hex (the check's generator).
// Output: per law "L tanT tanD sd cd cth k8 inv1t lam[LID_N + 1] keep[LID_N + 1] hm gl[LID_N + 1]", per point
// "O lidOpacity lidWet lidGloss", per radius "M lidRimW", per key "Y lidKey": float32 bits in hex. The lid's rows: "G r Ro H"
// (after a law: its pose; "G r Ro H g" also "Rg glR[H x 17]") -> "Rw tanT tanD p C tg sB0 sFr sF[H] sB[H] q[H]" and "Rl sF at the
// water's reach"; "X b r Ro" -> "Xg" the light along that row (lidRowLightSample); L lines end with zc[LID_N + 1] cth; "S b r Ro" (the last law's pose) -> "Sr sF sB q";
// the foam: "Q tau delta" -> "Pf" lidFoam's 13 words, lidFoamPf; "B b" -> "Bs" lidFloatShape's 12; "BP tau delta b" -> "Bp" lidFloatPf. tanT .. cth are lidLawBuild's own first lines (the inputs of its sample loop, which the native side can be
// fed): if they drifted from lidLaw.ts the fed tables would stop matching the sim's bit for bit.
const fs = require('fs'); declare const process: any; declare function require(m: string): any;
import { LID_N, lidFloatPf, lidFloatShape, lidFoam, lidFoamPf, lidGloss, lidKey, lidLawBuild, lidOpacity, lidReachL, lidRimW, lidRowLightSample, lidRowSample, lidRowsBuild, lidWet, newLidLaw, newLidRows } from '../src/lidLaw';
const F = Math.fround;
const buf = new DataView(new ArrayBuffer(4));
const fromHex = (h: string): number => { buf.setUint32(0, parseInt(h, 16)); return buf.getFloat32(0); };
const hex = (v: number): string => { buf.setFloat32(0, v); return buf.getUint32(0).toString(16).padStart(8, '0'); };
const out: string[] = [];
const law = newLidLaw(); let have = false, pose = [0, 0];
for (const line of fs.readFileSync(process.argv[2], 'utf8').split('\n')) {
  const w = line.trim().split(/\s+/);
  if (w[0] === 'W') {
    const [tau, delta, thetaDeg, transparency, ror] = w.slice(1).map(fromHex);
    lidLawBuild(law, tau, delta, thetaDeg, transparency, ror); pose = [tau, delta];
    const th = F(Math.max(20, Math.min(89, thetaDeg)) * F(Math.PI / 180));
    const trig = [F(Math.tan(tau)), F(Math.tan(delta)), F(Math.sin(delta)), F(Math.cos(delta)), F(Math.cos(th))];
    if (law.lam.length !== LID_N + 1 || law.gl.length !== LID_N + 1) throw new Error('LID_N');
    out.push(['L', ...trig.map(hex), hex(law.k8), hex(law.inv1t), ...Array.from(law.lam, hex), ...Array.from(law.keep, hex), hex(law.hm), ...Array.from(law.gl, hex), ...Array.from(law.zc, hex), hex(law.cth), ...Array.from(law.dS, hex)].join(' '));
    have = true;
  } else if (w[0] === 'G' && have) {
    const [r, Ro] = w.slice(1, 3).map(fromHex), H = +w[3], o = newLidRows(H);
    lidRowsBuild(o, law, H, pose[0], pose[1], r, Ro);
    const tr = [F(Math.tan(pose[0])), F(Math.tan(pose[1])), F(Math.sin(pose[1])), F(Math.cos(pose[1]))];
    out.push(['Rw', ...tr.map(hex), hex(o.tg), hex(o.sB0), hex(o.sFr), ...Array.from(o.sF, hex), ...Array.from(o.sB, hex), ...Array.from(o.q, hex), ...Array.from(o.dY, hex)].join(' '));
    // the front line at the water's own reach (lidReachL): no row above it
    out.push('Rl ' + hex(lidRowSample(lidReachL(F(r), F(Ro) > F(r) ? F(Ro) : F(r), tr[2], tr[3]), tr[0], tr[1], tr[2], tr[3], F(r), F(Ro))[0]));
    if (w[4] === 'g') out.push(['Rg', ...Array.from(o.glR, hex)].join(' '));   // the rows' light (asked for: H x (LID_GLR_N + 1))
  } else if (w[0] === 'X' && have) {   // the light along a row at offset b of the last law
    const [b, r, Ro] = w.slice(1).map(fromHex);
    out.push(['Xg', ...Array.from(lidRowLightSample(law, b, F(Math.tan(pose[0])), F(Math.tan(pose[1])), F(Math.sin(pose[1])), F(Math.cos(pose[1])), r, Ro), hex)].join(' '));
  } else if (w[0] === 'S' && have) {
    const [b, r, Ro] = w.slice(1).map(fromHex);
    out.push(['Sr', ...lidRowSample(b, F(Math.tan(pose[0])), F(Math.tan(pose[1])), F(Math.sin(pose[1])), F(Math.cos(pose[1])), r, Ro).map(hex)].join(' '));
  } else if (w[0] === 'Q') {
    const [tau, delta] = w.slice(1).map(fromHex);
    out.push(['Pf', ...lidFoam(tau, delta).map(hex), hex(lidFoamPf(tau, delta))].join(' '));
  } else if (w[0] === 'B') {   // the floating foam's shape at b (lidFloatShape): its 12 words
    const sh = lidFloatShape(fromHex(w[1]));
    out.push(['Bs', ...[sh.b, sh.H, sh.rho0, sh.d, sh.rho, sh.Rf, sh.m, sh.F, sh.eta, sh.v, sh.C, sh.q].map(hex)].join(' '));
  } else if (w[0] === 'BP') {   // its park position at a pose (lidFloatPf)
    const [tau, delta, b] = w.slice(1).map(fromHex);
    out.push('Bp ' + hex(lidFloatPf(lidFoam(tau, delta), lidFloatShape(b))));
  } else if (w[0] === 'K') {
    const [angle, key] = w.slice(1).map(fromHex);
    out.push('Y ' + hex(lidKey(angle, key)));
  } else if (w[0] === 'R' && have) {
    out.push('M ' + hex(lidRimW(law, fromHex(w[1]))));
  } else if (w[0] === 'P' && have) {
    const [q, u] = w.slice(1).map(fromHex);
    out.push(['O', hex(lidOpacity(law, q, u)), hex(lidWet(law, q, u)), hex(lidGloss(law, u))].join(' '));
  }
}
process.stdout.write(out.join('\n') + '\n');
