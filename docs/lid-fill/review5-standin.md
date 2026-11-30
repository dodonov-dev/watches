# Lid review 5 (2026-11-28): dd0e5bf..3d6981e, a stand-in for Astra

Astra could not run: the Codex workspace was out of credits ("Your workspace is out of credits"), and the cli-proxy
lane's token had expired. A fresh Opus agent that had not written the code reviewed the range instead, read-only, with
its own 3D Snell trace. Astra's review of this range is still owed.

Critical: none. High: none.

## Medium 1: rows past the water's own edge
lidRowsBuild clamped b at the glass's reach min(Ro, r G / C), not at the liquid's, min(Ro, r W / C), W = sqrt(n_l^2 -
p^2): past it the wet wall totally reflects as well, and s_F kept climbing above the ring (r 16.5, Ro 25, e 22, tau 13:
rows b = 23 / 24 / 25 at ring +0.31 / +1.66 / +4.31 px against -0.59 at the water's edge; at delta ~75 deg the last two
rows jumped by 25 px). Default look: up to 36/255 in a few silhouette pixels; the board look (glassWall 6.5): the
outermost row only, pixels identical. Fix: clamp at the liquid's reach (the front line is held past it).

## Medium 2: a dead assertion (from 901197f)
sim/tools/check-meniscus.cjs: in the tau sweep, `worstD = dd` sat inside a `//` comment, so the frame-step limit
(<= 17/255) never fired ("frame step <= 0/255" in the log). With the comment closed the real worst step was 16.45/255.

## Settled / found sound
- Review 4's two findings (the foam veil's lid branch; the density in the marks check): settled.
- The closed forms against an independent 3D trace (s_F, s_B, q to 3 decimals at tau / delta 13 / 9, 13 / -10,
  -30 / 50, 30 / -25); the thin-wall limit; the ring anchor; continuity at |b| = r for any lidEnd; pose sweeps (0.03 deg
  steps, tau +-45 deg, e 1 / 5 / 22 / 60): worst edge step 0.3 px a frame, nothing at key flips, tg -> 0 or the clamp.
- Sim vs firmware: float32 order, keys (NaN at start), per-tube PSRAM state, no fused multiply-adds in the ELF's
  lidRowAt / lidRowsBuild / drawTube, libm trig only on a key change.
- Foam pf against the double model bit for bit; the stepper, fizzLight's clearance and rear marks consume the new
  S / B / q consistently.
