# Surface reacts to moving up and down (heave): idea (2026-12-03)

The user: "We change surface depending on the tilt, which is cool, but I'd think it can further improve faking realism if
we also react to moving up and down (and then smoothly settling to pre-defined)."

## Today
- Everything reacts to tilt (filtered gravity) and rotation (gyro). Pure translation is invisible: ImuFilter's two
  cascaded accel low-passes (and the ±1.2 g clip) treat linear acceleration as noise.
- Lifting / setting down a desk clock is exactly when a real vial shows most, so that is where the illusion is weakest.

## Model
Read vertical motion as a transient effective gravity g_eff = g·(1 + a_heave):
a_heave = (raw accel − filtered gravity) · b (b = the Pose's buoyancy direction, unit, already computed).
Every effect below springs back to its static shape (the "pre-defined" one) once the motion stops.

1. Meniscus bulge (nearly free): the cap / capVel spring already takes edgeAcc. Add the heave component along the tube:
   lift → the centre sags (liquid lags the pinned contact line), stop → rises, wobbles, settles on the existing
   meniscusK / meniscusDamp. Strongest cue for a vertical / upright watch.
2. Bubble rise speed: Stokes U ∝ g. Lift → bubbles briefly faster, lower → they hang. One multiplier on the fizz speed
   (clamped, never negative). Physical and readable.
3. Lid dish depth (desk view): the equilibrium depth depends on Bo ∝ g, so a step in g moves it and it springs back.
   In this bore capillarity dominates (true effect tiny) → needs exaggeration; keep subtle or skip.

## Risks
- Wrist noise: walking / arm swings give ±0.5–1 g linear transients. Needs a band-pass, deadzone and clamp, or the
  surface twitches constantly. Desk housings (roly-poly, pebble) give a much cleaner signal: gain per look.
- Tilt vs translation: accel alone confuses a fast tilt with heave. Light gyro correction, or gate heave while the gyro
  is busy.
- Cost: ~3 params (heaveGain, heaveDeadzone, heaveSettle), two inputs into stepTube, sim + firmware parity. No new
  buffers (memory rule unaffected).

## Plan
1. Sim first: effects 1 + 2 behind heaveGain = 0 by default (existing looks bit-identical).
2. Record real `i` streams (lifting the desk clock; walking with the watch on); tune deadzone / band on them.
3. Firmware port + the usual checks (check_fizz_steps, check_render_frames at gain 0 identical) + one board round.
