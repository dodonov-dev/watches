# Params direction: fewer knobs, engine-like behaviour

Goal (user, 2026-12-04): the look moves toward an engine that derives behaviour from physics and a few design
choices, not toward more sliders. Fewer params over time.

- New look features: derive from what the engine already knows (shape weight q, liquid colour / transparency,
  back luma, depth). Add a param only for a real taste choice, with a visible effect over its whole range.
- A param whose effect is invisible or dominated by other pieces is a bug in the model, not a tuning problem:
  fix the model or remove the param.
- Physical presets already work this way (`docs/physical-renderer.md`: material + design -> Params).
- Candidates to fold into derived behaviour once the board look settles: `fizzDomeDark`, `fizzDomeWidth` (the
  dome's upper arc; its weight is the shape's q, so only floated bubbles show it). Their effect is modest: the rim
  colour is already dark, so darker-of-dark changes little.
- Done 2026-12-04: the surfaced bubble's lower ring fades by q_c = sqrt(1 - rho^2 / m^2) from the shape (how far the
  cavity bulges past the waterline), not a hand-set constant (was 1 - 0.8 q). fizzFloat stays the one lever: it
  exaggerates the Bond number so small fizz reaches the surface, and the ring follows the shape it gives.
