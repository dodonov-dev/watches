# Kaizen — continuous-improvement backlog

- AMOLED: QSPI pushes get no panel ack, so a dead/disconnected panel looks healthy (fps, `x`). Add a serial panel-ID read
  (RDDID over QSPI) to tell no response from a controller that answers but shows nothing.
- Host parity checks: sandboxed Node `spawnSync` can hang or report EPERM despite child output;
  the approved run outside the sandbox completes normally.

## Visual / layout
- Tilt pose currently uses the two in-plane gravity axes; face-down horizontal is indistinguishable
  from face-up. Carry signed normal gravity through the input pipeline if upside-down release is wanted.
- Vertical watch tilted back θ: the free surface stays level, so in the tube it slopes front-to-back (front lower by
  D·tanθ, ~1.6 mm at 15° in a 6 mm bore). Seen from the front it should read as an elliptical band, not a line. Done as
  the desk-view lid (params viewElevation, 2026-11-22); off by default.
- Rear ticks still round their parallax to whole pixels (each tick at its own depth, so the ladder steps one tick at a time). The same bilinear placement would smooth the ticks.
- `tickParallax` has no physical basis (2026-11-06 verdict that removed `digitParallax`: with the eye fixed to the watch the liquid
  fills the bore and gravity does not change the path behind a full column). The digits' gated view-angle model
  (`rearParallax`, TubeState rearX16 … rearY16w) covers digits only; adapting it to ticks is a separate, later topic (issue 3).
  Until then rear ticks slide with absolute tilt against labels that move only on slow tilts.
- Under the meniscus the liquid wedge is a prism: a rear mark there would shift along the tube with the surface's slope.
  The renderer only blends dry → wet rows by wet share there; not modelled.
- sim markFn takes Mark::operator()'s integer coverage steps and blend565T (2026-11-06: a sub-pixel digit over a tick's AA /
  emboss edge stacked to 17/255). Left in float: the band-footprint branch (bandMark mirrors it in float) and the baked
  contrast-floor branch (cov / a vs the firmware's covT * 256 / T): each still one 565 step apart at worst.
- 2026-11-06 80 MHz: the -DDIGIT_VERIFY build of the round-2 rear-parallax tree went silent right after bench.py ended (params
  restored, live IMU); esptool then "No serial data received" twice = the reset wedge (BOOT + RST needed). Prime suspect: the
  fractional kernels' stack scratch (520 + 576 + 288 B) on the 4 KB render task: with it in per-Tube DigitScratch the verify build
  survived the same bench + swing (digit-verify bad 0). `v` / `s` print both render tasks' stack high-water marks.
  2026-11-09: Hang 1 (rear-parallax round-2, 80 MHz, 2026-11-06) **parked: not reproduced** (H1.4 2026-11-09: reconstructed round-2 tree + DIGIT_VERIFY, bench + 60 s swing, render0 492 B free, digit-verify 0 bad of 109 M px, the closing esptool reset clean; no coredump from it, E0). The hang diagnostics (src/diag.cpp: RTC boot record, panic breadcrumb, cached coredump summary, `v` / `C`) are in the production LCD build and will record it if it recurs; -DLOOP_WDT and -DSTACK_GUARD=1152 stay opt-in (docs/hang-investigation-plan.md).
- LCD board vs sim, presets/1.json, the board lying flat after a bench (compare-device, 2026-11-06): 66 px > 12/255 in column 0 of
  the tubes (rear tick 0 just below x = 0 under tickParallax), plus (685,12) at 17/255 (red only: device 49 vs sim 66; unchanged with
  digits off) and (69,140) at 16. All three already on the pre-issue HEAD build in the same state with its own sim. Host renders of
  the dumped job (strip, tiles, -mfma) equal the sim in column 0: something board-only (TICK_IRAM / SIMD / dump path?).
- compare-device.py compiles render-ref into sim/node_modules/.cache/render-ref and recompiles only when a source is newer than the
  .js: a worktree with a symlinked node_modules silently renders with the other tree's sim. Key the cache on the sim's path, or
  compile into the worktree.
- e2e.sh straight after swing.py ("bridge did not exit, killed"): esptool found COM7 busy (Access denied) and exited 2; free
  seconds later. flash-win.sh could wait / retry the port.
- `npm run check:presets` runs `node_modules/.cache/check-presets/tools/check-presets.js`, but tsc writes `.../sim/tools/`; the script fails (MODULE_NOT_FOUND).
- Rear-mark compositors index row bounds before checking that the row is in range; clip `ry` first in sim and firmware.
- Even if hour has passed, edge might be before it, example is 06:01
- Empty space at the top and bottom of the real screen? Move tubes further away from one another?
- Now that edgeSoft is a real ramp (glow folded into its alpha), emissive presets (xenon, molten —
  both edgeSoft 0) could revisit edgeSoft 1–2 for a genuinely soft self-lit edge.
- `markContrast 0` does not hide marks (it only zeroes rear-mark throughLiquid blending); ticks/digits
  draw their own colours regardless. To suppress marks in a test harness, pass `ticksN = 0`.
- Firmware glow effectTable now serves only the edgeSoft 0 path; soft-edge glow is per-pixel float
  (same cost as the existing direct path — presets with edgeGlow > EFFECT_MAX already bypassed the table).
- Sprite fonts have no emboss shadow (`digitShadow` is bitmap-only), so light sprite numerals over a
  light liquid rely on `markContrast` alone.
- Glass wall band is drawn in the palette (pre-lens), so a strong `lens` curve squeezes/stretches the
  band with the rest of the tube; a post-lens rim would keep it a fixed px width, but needs post-lens
  edge bounds (the earlier post-lens rim pass indexed pre-lens `bounds` rows — removed for that).
- `liquidThin` is a Beer-Lambert cue; opaque or self-lit presets (blood, milk, molten, xenon) inherit
  the 0.4 default and could set it to 0 if the greyed silhouette rows look wrong on the device.
- Physical lab's area-light highlight is a broad Gaussian band at 2·(light angle); the legacy tent
  highlight (`highlightH`/`highlightSharp`) could take that profile to match the lab look further.

- Rear marks under the band (markFn / Mark::bandMark) keep the rim and blick by scaling the mark's write by
  what they let through; the layers' own colour also yields by that share. Exact compositing needs the back
  as it was before step 3e (a ~8 px × H × 2 cache per tube) — only worth it if the faint mark seen "in" a
  strong rim ever bothers.
- The rim sits at `min(surfaceWidth, ring lead)`, not at the wall contact ring: with a deep dish and a narrow
  band (depth 12, width 4) it is drawn ~8 px short of the real ring, more so while motion deepens the dish.
  `surfaceWidth` ≥ depth·(1 + tiltGain) keeps them together; a mode grading the shoulder over the whole
  lead and pinning the rim on the ring would be the faithful option (changes every preset's band width).
- Blick and rim-tint are cues, not optics: the blick is a row tent at the highlight row (`light` is already the
  cylinder highlight-normal angle, so no 2·light shift applies), the rim swaps reflection for absorption by
  backdrop luma instead of by Fresnel/viewing angle (pbr-book 4ed, Dielectric BSDF). A per-pixel dielectric
  term on a 1-px rim is not worth the S3 cycles; a separate blick colour (white blick on a coloured
  `liquidHi`) is the cheap win.
- Parity tolerance (12/255) assumes one quantised blend per pixel per stage; any stage that writes the same
  pixel twice in the same direction can stack to 2 LSB (17/255). Compose layers before writing (as step 3e
  now does) rather than widening the tolerance.

- The time edge does not flatten onto the far end cap (the home edge does, `edgeXL` `xs / 8`): a slug parked at
  the far end with a lean leaves an air wedge in the corner.
- Cap amplitudes are scaled against the nominal column (`capScale(len)`), not the real gap: under negative slosh
  two convex caps of a short slug can cross on their own (lean or not). Scaling by the gap changes non-free strips.
- A slug's hanging (gravity-ward) end leans as much as the level upper one (one `angle`); a weaker lean there
  (Bond number) would be closer to a capillary.
- `throughLiquid`'s contrast floor picks its direction by sign(mark luma − liquid luma): where they are equal (cola-big's
  tick vs its 2nd tube row on lcd 320w9-7-5+t3) sim float and firmware integer luma pick opposite sides, ±24 → 58/255
  parity outlier. Inherent to any threshold unless both sides compute the same integer luma.
- `boreRow` maps display rows 1:1 onto the bore, then eases onto the ring in the wall band. A filled tube
  magnifies by n_l instead (a ray at display y gets no closer to the axis than y/n_l), so a physical meniscus
  lens never closes at the silhouette: the outermost row reaches only u = R/(n_l·r), 0.85 on preset 1.

## Tooling / firmware
- `check_meniscus.py` raises on the first over-tolerance pixel: later scenes go uncompared. Report all
  over-tolerance scenes instead.
- Push all writes fields one at a time, so the board renders transient combinations (e.g. new
  `tubeHeight` with the old fizz positions, which used to hit the task watchdog). A `Pbegin`/`Pcommit`
  transaction like the retired physical renderer's would apply a whole preset atomically.
- Internal heap on the board idled at ~19 KB free (`s`: heap 19676) with the (retired 2026-09-25) physical
  renderer's 343 KB PSRAM layers resident; re-measure; watch it before adding anything that allocates at runtime (BLE, NVS writes).
- A task-wdt reboot while the browser holds the serial port leaves the panel black until a manual
  reset (host DTR/RTS state during re-enumeration); the sim could detect the boot banner and reconnect.
  Same root as the close-reset: on the S3's USB-serial-JTAG, DTR low with RTS high is a reset.
- A host harness for the legacy renderer (stub `esp_heap_caps.h`/`esp_random.h`, replay `name=value`
  writes with physics steps) reproduces push-all sequences without the board; worth keeping in tools/.
- Existing `scaledGlyphs()` silently drops glyphs when `GLYPH_POOL_PX` overflows; report the unsupported
  size visibly instead of leaving missing digits. Found during the physical-renderer planning audit.
- `f` now includes whole-frame p95 and the physics / fizz step, strip push and loop-rest costs; IMU I2C and serial poll are still lumped in `rest`.
- Fixed clock (`d0` + `t`/`T`) can sit milliseconds before the requested second because demo offset
  advances on fixed physics ticks; at a minute boundary `s` can consequently show the preceding minute.
- COM6 bridge reopen reverted the (now retired) volatile physical mode to legacy during testing. Audit the Windows driver's close/open reset behavior separately.
- `device.py` now dwells 2.5 s on close after any `p` write (NVS autosave) and drops RTS before DTR on
  close (no reset). Other serial clients (the browser's Web Serial) still reset the board on close, so
  a preset pushed from the sim and closed within 2 s is lost the same way.
- `device.py` `close()` waits 5 s for the Windows bridge to exit; once it took longer and `bench.py`
  died with TimeoutExpired after its work was done, which aborted `e2e.sh` before the parity step.
  Treat a slow bridge exit as non-fatal (or lengthen the wait).
- `p!` resets to the compiled preset and 2 s later overwrites the NVS-tuned params; a `p!` that does not
  persist (or a "revert to NVS") would be safer for scripts.
- Board keeps flipping between Windows COM6 and WSL `/dev/ttyACM0` (usbipd auto-attach?); re-enumeration
  looks like a reset from the firmware side. Decide one home for it.
- Clock is lost on every esptool flash (no RTC battery) — `flash.sh` could re-send `T <epoch>` afterwards.
- run-sim shots are not repeatable: two `material=honey&settle=1&fresh=1` shots differ in ~170 px (fizz/bubble positions are
  unseeded), so before/after pixel diffs carry that noise; a `seed=` URL param would make shot comparisons exact.
- `f` on the LCD: `render` now includes both pushes (staggered), `push` = both cores' push time, overlapped; earlier
  log lines (serial push) are not directly comparable on those two fields, only fps.

## Rendering: incrementality / optimisation — primarily for POWER (memory wins too)
_Added 2026-08-20 after Phase 3 (liquid face live, 38–40 fps)._

**Why:** the face currently redraws both full 72×536 strips every frame and streams them over QSPI at
~40 fps even when nothing visible changes. At rest the minutes edge moves ~0.15 px/s and the hours edge
~0.012 px/s; the only continuously animated thing is the fizz. So >95 % of the CPU (≈18 ms/frame at
240 MHz) and the panel DMA traffic is spent repainting identical pixels. On a wrist-worn battery device that
is the dominant controllable power cost after the AMOLED itself. It also dictates the memory layout
(two 77 KB internal DMA strips kept resident just so render and DMA can overlap).

**Levers, in the order we would take them:**
1. **Frame skipping at rest** — render only when something changed: any edge moved ≥ 1 px (compare the
   per-row `edges[]` against the last pushed set, or just `xe`, `angle`, `edgeLight`, `light`
   quantised), a param changed, or fizz is on. Idle → CPU sleeps between IMU samples. Cheapest, biggest win.
2. **Dirty-rect push** — when only the edge region moved, push only the columns
   `[min(oldEdge, newEdge) − frontBright, max(...) + edgeGlow]` (panel supports arbitrary column windows
   via 0x2A/0x2B). Cuts DMA time from ~7 ms to < 1 ms per frame and removes the need for full-width strips.
3. **Static-layer cache** — ticks + digits + glass never change between param edits; keep them in a
   pre-composited per-tube background (PSRAM is fine) and only paint the column + edge effects over it
   each frame. Removes the ~8 ms of mark compositing (`throughLiquid` per glyph pixel) from the hot path.
4. **LUT-ify the edge effects** — front-bright / glow blends are functions of (row, k, lightK): a
   72×(21+15) 565 table rebuilt only when `lightK` changes by > 1/64. Turns ~6 k blends/frame into
   table lookups.
5. **Fizz as a power setting** — it forces continuous repaint; make it off-by-default on battery, or
   animate it at 10 Hz in a small dirty rect.
6. **Memory follow-through** — with 1–3 in place the second internal strip (77 KB) and possibly the whole
   PSRAM canvas go away; that is the headroom Wi-Fi SoftAP needs (see docs/companion-handoff.md).
7. **Measure, don't guess** — add a `s`-style power line: frames rendered / pushed per second, ms per
   frame, and once battery hardware exists the ADC on GPIO1. Optimisations get accepted on those numbers.

**Not doing yet:** any of it before the look is signed off and the companion's param path works —
incrementality makes every render bug harder to see, so it comes after the visuals are stable.

## Other
- Sim screenshot validation: port 5190 was occupied but unreachable, and headless Chromium intermittently aborted during sandbox shutdown; used 5191 and retried. Check stale listeners/processes if either recurs.
- Sim `flick →` button is nearly invisible: 400 dps raw → ~60 dps after gyro HP 5 Hz + LP 12 Hz + deadzone, so
  `fillPos` moves 0.3 px. Either shape the button burst like a real flick (100+ ms) or show the raw kick on the scope.
- Reading gesture (`readTurn`) sums |gyroAlong|+|gyroAcross|; which IMU axis is the forearm roll on the wrist is
  unmeasured — record a real wrist-raise with `i` and pick the axis / threshold from it.
- `lens` is rendered by the firmware *and* the acrylic rod magnifies on top: with the rod fitted, device `lens`
  probably wants 0 (or negative) while the sim keeps 0.6 as a preview; `meniscusLens` / `topLens` are the
  per-layer compensations and should be calibrated together.
- Fizz respawn ignores the free slug's motion (bubbles are in the liquid frame, fine) but a bouncing slug should
  nucleate bubbles like `agitation` does — hook `slugAcc` into `ensureFizz`.
- `x` STATE now dumps 12 values per tube (acrossTilt, cap, films, slugPos, reading added); compare-device.py updated,
  anything else parsing STATE must follow.
- Light model (`lightPhys`): physical mode ignores the light's along-axis component (it only dims, does not move the highlight) and the face-down case (`n` clamped ≥ 0).
- `edgeLight -> lightK` is a proxy: pressure into the end fills the cap (modelled via `meniscusTiltGain`);
  the brightness change stands in for the stronger caustic of a fuller cap.
- Gyro about the screen normal (IMU z) is dropped in both mains; it is the rate that physically kicks the
  in-plane front skew (`angle`). Plumb it as `gyroNormal` in `TiltInput` and add an impulse term.
- Serial command parser lives in `main.cpp`; extract to `command.cpp` with an output sink before it grows
  a second transport (BLE/HTTP) — planned in docs/companion-handoff.md.
- Param writes are unvalidated on device; clamp with the sim's `PARAM_META` min/max before exposing to
  the companion.

## Companion / transport
_Added 2026-08-21 with Transport 0 (Web Serial)._
- Serial writes are one per render frame (~26 ms): "push all" = 87 × 26 ms ≈ 2.3 s. Add a batch command
  (`p {json}` or `p a=1,b=2`) on the firmware, or parse several lines per `loop()`.
- Reply matching relies on the echoed command line being intact; an IMU CSV line could in theory split
  the echo (firmware echoes per char between `imu_poll` calls). Fix firmware-side: drop echo when a
  stream is on, or prefix replies (`> ok`).
- `s` reports ~23 fps with BLE built in (STATUS says ~40). Not measured without BLE on the same build; check whether the
  BT controller task or the smaller strips cost it.
- BLE: `x` hex dump and echo-per-char are wasteful over NUS; BLE-side flow control absent (notify drops if the
  central is slow). BLE always on — measure its idle draw before the power-management work.
- `t HH:MM:SS` loses the date; `T <epoch> <tz>` + `settimeofday` per companion-handoff.md.
- FW power management: light sleep when still (QMI8658 wake-on-motion on INT1/INT2 = GPIO45/46; not RTC pins → light sleep only, not deep), AMOLED SLPIN while asleep, partial window updates for the two bar strips only, tick rate 1–2 Hz once liquid settled. Target avg <15 mA → 500 mAh cell lasts days.
  Two-stage wake: (1) QMI8658 WoM threshold/debounce tuned so walking/typing don't trip it, accel-only low-power mode; (2) on wake, gyro burst 100 Hz, classify wrist-raise (forearm-axis rotation 60–90° in 300–600 ms ending glass-up + 200 ms still) before panel on; no match → back to sleep. Tilt-away blanks early. Tune thresholds from `i` CSV recordings.

## Power / clock
- Low battery → AMOLED off + deep sleep: RTC domain (~10 µA) keeps the time until the cell is flat, not until the display can no longer run.

## Vial optic
- `lensSmooth` / `gloss` are simulator-only. Port smoothing only if nearest-row bands are visible through the acrylic rod.
- codex exec in parallel background jobs needs `</dev/null`, else stdin race (EAGAIN) kills ~half the jobs.
- Image lanes (see pigeon_drop skills): cursor `agent -p -f --model cursor-grok-4.5-high-fast "<prompt + output path>"`; cursor `agent -p` hangs headlessly (even text-only). agy: `agy --mode accept-edits --print="Use your generate_image tool… Do not run shell commands. Reply with the full saved path."`; file lands in ~/.gemini/antigravity-cli/brain/<id>/, copy it out. Gemini image quota exhausts after ~10 parallel renders.

## Presets / materials (2026-08-27)
- Residue opacity parity: firmware clamps `traceAmount` before wall attenuation; sim clamps after it,
  so amounts above 1 (including olive oil) can render stronger at mid-height in the sim.
- `liquidTransparency` conflates tint and clarity: it mixes the body toward the tube back, so a coloured
  *clear* liquid (urine, champagne) turns khaki above ~0.6. A separate tint/absorption term (multiply the
  back by the body colour, then add the lit body) would let tinted liquids stay clear.
- Rear sprite digits at `digitScaleY` 5 / `digitBottom` 16 clip at the tube's top row (the "3" loses its
  top) in honey/malt/cola; either cap the scale from the tube height or clamp the baseline.
- `check:presets` ranges (tools/check-presets.ts) are hand-set from the 14 looks; if a new mechanic lands,
  add its coherence rule there rather than tuning presets ad hoc.
- Milk: opaque white with marks printed on the glass — no single mark colour reads well on both the white
  column and the black dry side (mid-blue chosen). A per-side mark colour (wet/dry) would fix it.
- Free slug + rear digits: at `readFaceUp` 1 the time is only true while the slug is home; presets inherit
  the user's read settings (turn 125 dps, hold 11 s) — revisit once the wrist-turn detector is tuned on the board.

## Rear-wall decals removed (2026-08-27)
- Procedural texture = free to generate, not free to composite: one `blend565` per textured pixel (~26k/frame
  for a dense grain) is ~10 ms on the S3. A sparse-list + baked-dry-strip cache (PSRAM) was tried and FPS
  was still poor even with decals off — suspect the extra PSRAM traffic / `memcpy` per row or heap pressure
  rather than the blend count; not diagnosed. If revisited: measure with `f` first, keep the bake in internal
  RAM at real H, and re-check that step 1 is still a plain `hspan` when no decal is active.
- Baseline frame rate with decals removed is a steady ~18 fps on the device (`f`). Stable, so it does not
  read as stutter, but it caps how much per-pixel work any future back texture can add. First split
  `render` vs `push-wait` from `f`: if push-wait dominates, the strip DMA/SPI clock is the limit, not
  rendering; if render dominates, profile per stage (palette, liquid spans, marks/digits, fizz, lens).

## Perf hand-off 1 (2026-08-27)
- Internal RAM is the wall: 37 KB free after BLE init. TUBE_HEIGHT_MAX 80→72 would return 17 KB (strips are
  2 × 536 × 80 × 2 B); with that, the sprite glyph pools (2 × 18 KB) could move from PSRAM to internal (~2 ms/frame).
- Unexplained ~2 ms between two builds with identical hot loops (static internal glyph pool 38.3 fps vs heap
  internal 42.0 fps). Suspect flash icache layout of render.cpp; try `IRAM_ATTR` on `drawSpriteGlyph` /
  `Mark::operator()` / `throughLiquid` and measure — or accept the swing and always compare medians of ≥5.
- Parity pre-existing (not from hand-off 1): `cryo` preset 132 px > 12/255 on the minutes sprite labels,
  `free` 1 px, `free`+`remaining` 36–72 px (slug-state dependent). Diff pngs: run
  `compare-device.py` after applying the preset; investigate sim `render.ts` vs `render.cpp` sprite rows for
  digitFont 5 at that scale.
- `compare-device.py` doesn't pin the scene (`inputGain`, `t`) so the mismatch count drifts 160–230 with the
  live IMU; give it the same pin as bench.py so "must not grow" is a real bar.
- Front-bright has no cached table (frontBright 21–23 in presets > EFFECT_MAX 16, memory-bound); if a preset
  turns it on, the direct per-pixel path costs ~4 ms — a per-k `T` hoist (row-independent part) is cheap.
- `free` preset edgeGlow = 40 > EFFECT_MAX 16 → direct path; either raise the table (10 KB internal per +16
  columns) or cap the param.
- Dual-core render is core-0-bound: hours 14.7 ms vs minutes 10.6 ms (sum 25 > 22 sequential). Two levers:
  (a) balance work, e.g. give core 1 the hours labels or split by rows instead of tubes; (b) find why core 0
  is slower per tube — try a `-DNO_BLE` build and IRAM_ATTR on the hot mark path (BT controller interrupts
  and shared flash cache are the suspects).
- Hand-off 2 "not now" items still open: triple buffering, physics on core 0, a separate fizz task.
- ~~Trace decay scans all 536 columns per tube every tick even with an empty buffer~~ — done:
  `TubeState.traceLo/traceHi` occupied range, physics + render both skip/range-restrict (2026-09-01).
- Heavy residue (~585 live columns) still costs ~14 ms/frame: pure per-pixel `pxaT` blend (~42 k px).
  If that matters, next wins: skip rows where `traceA·rowW` rounds to 0, or blend row-batched spans.
- `digitFont 5` + `tubeHeight 72` has a traces-unrelated parity gap: ~1715 px mismatched, 169 px
  >12/255, all in the digit rows (25–70 / 204–239). Sprite-font/mark path, worth a separate look.
- `bench.py` median-of-5 has ~±0.5 ms noise on-device — enough to fake a cost for a free stage;
  an interleaved A/B min-of-samples mode would make small deltas trustworthy.

## Verification pass on the traces uint16 rework (2026-09-01)
- **Render task hangs (task-wdt reset) when `tubeHeight` shrinks while `fizz` is on.** Reproduced on the
  board: `ptubeHeight=72` → `ptubeHeight=55` with `pfizz=1` resets ~2/6 tries (fizz=0: 0/6); it also fires
  ~3/5 times when a preset push crosses the same transition (any green→blood style switch). Verbatim:
  `task_wdt: - IDLE0 (CPU 0) … CPU 0: render0` , backtrace `0x42025ee9` →
  `Tube::drawTube … render.cpp:984`, i.e. the fizz particle loop
  `for (int iy = floorf(f.y - ry - 1); iy <= ceilf(f.y + ry); iy++)` with `ry = r / fizzMag(...)`.
  Fizz positions still carry the *old* H when the layout changes, so `m` can go ~0/negative and `ry`
  explodes → the loop runs to INT_MAX. Not caused by the traces work (`p.traces` is false at the crash
  instant). Fix: clamp `ry` (and `m`) and/or reseed `fizz[]` on a geometry change.
  **Fixed** (a13f41a, 2026-09-18: fizzMag's row range clamped into the tube; since then the bubble row loops are
  also clamped to the band / tube rows). Host repro 2026-11-06 (docs/hang-investigation-plan.md, hang 3): clean.
- Trace render layer is ~3.0 ms/frame (46.9 → 40.9 fps on the pinned scene); the physics decay loop is
  ~0.07 ms, i.e. free. If traces need to be cheaper, the win is in `drawTube` step 3d (full L×H scan with
  a `pxaT` per non-liquid pixel), not in the decay loop.
- Trace layer is the dominant source of ≤1-LSB sim parity drift (41 px without it, ~600–645 px with heavy
  residue, all ≤9/255). Suspect the `traceA[x] = (uint8_t)(a + 0.5f)` + `(traceA[x] * rowW) >> 8` integer
  path vs the sim's float alpha; worth a bit-exact LUT if the parity bar tightens.
- `tools/device.py` cannot recover when the board re-enumerates: the Windows COM bridge dies
  (`RuntimeError: bridge died`) and every later call fails. A reconnect/retry in `Device.raw` would make
  crash hunting far less painful.
- `ambientLight` desaturates only what is brighter than the diffuse body, so over-driven emissive
  presets (glow/xenon: body luma already ≥ display max) are untouched. If those should also go
  "ambient", the knob would need a second stage that compresses the body toward an ambient level —
  overlaps with brightness/liquidBright, left out.
- Panel HBM (RM67162 B0h bit1): enabling it turns the liquid face bright cyan and a lit face trips the
  ESP32-S3 brownout detector (USB supply sags). Not a usable brightness step; 0x51=0xFF is the ceiling.
  The HBM bit survives the RESX line and a reflash; init now writes B0h=0x04 explicitly.
  `H1` serial command left in for experiments only. QSPI register readback (opcode 0x03) returns 0x00
  for everything with the sh8601 panel_io; needs dummy-cycle config if ever wanted.
- Fizz now hides behind the wall band (clipped by dryT, turnaround at wall-r): with a wide band (glassWall 10 @ H 60) each bubble spends ~wall-r rows invisible per pass, so perceived density drops a little; scale fizzCount by bore/H if that reads as thin.
- Any `p<name>=<value>` write persists: `paramsTouch()` + `paramsFlush()` store the whole blob to NVS
  2 s later (device.py even sleeps 2.5 s on close to let it land), so `p!` is not the only destructive
  command — a plain param set silently replaces the saved copy too. A read-only "try this value without
  saving" path (or a `--no-save`/session-only flag in device.py) would make board experiments safe.
- Thin dark curved arcs run across the olive-oil tubes at fixed columns (visible with traces off, so not
  residue); source not identified — check the glass / lens overlays.
- The residue wet band tapers linearly over `wetFilm` px; a preset wanting a longer fade than its film
  would need its own width param.
- Sim `blend565`/`pxa` allocate three tuples per pixel; the residue pass calls it for every dry-side
  column of the residue range every frame. An integer 565 blend (like the firmware's `blend565T`)
  would cut the GC churn when a smear covers the whole tube.
- `tools/device.py` close from WSL: the python.exe bridge does not exit within `wait(5)` after stdin
  closes, so every session ends in `TimeoutExpired` (params were already restored; unclear whether the
  port then closes with the RTS-then-DTR order). Make the bridge exit on EOF, or kill it and re-check
  the reset banner.
- `tools/bench.py` cannot measure the dried-trace stage: the pinned scene (d0, inputGain 0) has no
  receding edge, so the residue dries out within `traceDry` and `--stage traces=0` reads ~0. A residue
  scene needs `traceDry` pinned high and a demo-speed drain first (see the scratch tracepin.py recipe).
- `traceFilm` (permanent film) costs ~9 ms per fully dry tube (every dry pixel goes through the
  blend: ~57 cycles/px, close to the loop's op count; the 5.7 ms "fully smeared" figure was helped
  by the opaque fast path). Cheaper design if the film becomes always-on: bake it into the tube
  back — a per-row film-over-back LUT keyed by a quantized streak level (8 levels x H), paint the
  back with it in step 1 and blend only pixels that are not the plain back (marks). Needs the sim
  mirrored; ~0 per-pixel cost.
- `x` pixel dumps over the Windows bridge can be incomplete despite an `END` marker
  (108/120 complete rows during the 2026-09-22 residue benchmark); reject incomplete
  captures before comparing pixels. The existing bridge-close timeout also recurred after
  settings were successfully restored and verified.
- Parallel PlatformIO builds in the same output directory removed objects during compilation;
  use distinct `PLATFORMIO_BUILD_DIR` paths for concurrent builds.
- `ble.cpp`: `NimBLEService::start()` is deprecated and now a no-op; remove separately.
- Digit shadow bake (2026-09-22) only covers sprite fonts; bitmap fonts (`digitFont` < SPRITE_FONT) still
  draw the shadow as a second glyph pass. Bake them the same way if anyone uses them with a shadow.
- Baked shadow approximations, both sim and firmware alike: in the wall-band fade rows behind air the
  two layers used to be scaled per row before compositing (worst ~50/255 on a few edge texels of the
  host scene set); with `markContrast` > 0 the luma floor now acts on the composite instead of per
  layer (presets free / cola / champagne / malt / cryo). Revisit only if someone sees it on the panel.
- Step 3e convex nose still calls newlib `sqrtf` (bit-by-bit software, ~250 cycles) per nose pixel. Only
  convex presets pay it; `sqrtApprox` (fizz ring) would do if 1/256 alpha steps are acceptable there.
- Meniscus `surfaceWidth` is not derived from the tube diameter; `-big` presets may want a wider band.
- Sim drawTube allocates `strokeR/strokeL` (and the compositor bounds) per frame like `edges`; fold into
  one reused scratch set if GC churn ever shows.
- run-sim has no way to load a user-exported JSON; a 3-line node helper turning the JSON into `p.<key>=` URL params worked (2026-09-23) and belongs in the skill.
- Cuvée also uses the current renderer's tuned values outside historical material ranges; its visual
  checks and JSON parity pass, but `check:presets` skips it. A modern material profile is still needed.
- Contact-angle meniscus (2026-09-24): the flick wobble (`cap`, ±12 px) still rides on top of the cap and can
  turn a near-90° end over for a moment (physical slosh); presets got class-default angles, not per-liquid values.
- Perf ceiling (2026-09-24, `e2e.sh --bare` = no BLE/IMU): spritz 34.9 fps / 21.4 ms (normal build 29.4), preset 1
  45.4 / 14.7 (39.1). BLE+IMU cost ~3–4 ms/frame. Spritz stages on bare: digits 13.0 ms, surface band 6.5, meniscus 3.3,
  fizz 2.1, minute ticks 2.1. Normal build `f` showed cores h 16 / m 27 ms — the minutes tube on core 1 sets the frame;
  rebalancing work between the cores is a candidate — see docs/perf-core-balance.md.
- Standalone HTML preview (2026-09-24): Chromium cannot start inside the sandbox (`sandbox_host_linux.cc`, EPERM); browser verification ran with approved escalation.
- Digit row-run compositor (2026-09-24) only covers sprite fonts; bitmap fonts (`digitFont` < SPRITE_FONT) still go
  through the generic per-texel `drawGlyph` template. Same row-run treatment would apply.
- Ticks (`drawTicks`) still call `Mark::operator()` per pixel, so every rear tick pixel runs the surface-band
  test; the conservative per-row band footprint from `drawSpriteGlyph` would let ticks use plain runs too
  (ticksM 2.9 ms, surfaceBand 4.7 ms on the current preset).
- Surface band costs ~3.2 ms per tube on its own (board, live tilt, digitParallax fixed): (a) band 0.3 → 0 took the hours core
  11.35 → 8.07 ms and minutes 18.07 → 14.87. Its own drawing (`bandRow`, per-row float mixes), not the marks.
- Parity for motion-only paths (trace-mode wet band, film > 0) can't be checked by compare-device.py, which
  snapshots the board at rest. A host harness rendering one `job.json` state through both render-ref.ts
  and a native render.cpp build would cover them without the board.
- The wet-band fix adds one float division (`b / A`) per band pixel in render.cpp; only ~32 px per row while
  a film is live, but it is a call on the S3 — fold into a reciprocal if the band loop ever shows in a trace.
- Parity 2026-09-25 (grey preset, board tilted: acrossTilt -0.98, angle -6, light -41): 4215 px mismatched
  (7.3%), all <= 12/255 but one at the tube's left edge, spread over every row and column band. Pre-existing:
  the reference is byte-identical before and after the wet-band fix and the film was below the band threshold.
  Sweep this pose against the pinned scene to find which pass drifts under across-tilt.
- Fizz shading (2026-09-25) leftovers: no draw-order sort by depth `z`, so a faded back bubble can paint over a front one where
  they overlap (common in packed foam); a 4-bucket counting sort over the static pool would fix it cheaply.
- Fizz ring is uniformly bright around the bubble; a per-pixel cos(angle to the light) modulation (one dot product with 1/r
  hoisted) would give the real dark-ring / lit-arc look at big sizes. Also: cylinder optics (deeper bubbles magnified more),
  scattering blur with depth, depth-dependent drift speed — none modelled.
- `compare-device.py`'s ">12/255 off" count swings ±50 px between runs of the same build (the meniscus crescents, liquid
  position dependent), so it cannot be a strict pass/fail number without pinning the liquid state.
- Fizz depth fade tints the core and pinpoint toward the CENTRE row's body colour (one blend per bubble; the rim per row): at
  full extinction a big bubble across the highlight band leaves a faint flat-coloured footprint. Per-row targets fix it at
  ~0.4 ms on a 240-bubble scene (Astra review, 2026-09-25); a 4-level depth quantisation with per-row tint tables would be free.
- The retired physical renderer's `Pbegin`/`P k=v`/`Pcommit` was the only batch; legacy `p` params have none, so
  `bench.py --preset` sends ~100 single `p` writes (each re-renders a half-applied look and re-arms the NVS autosave).
  A legacy `pbegin`/`pcommit` would make a preset load atomic.
- `e2e.sh --ref` across a PARAMS_SCHEMA_CRC change loses the board's NVS-tuned params (each flash resets them);
  a `p?` save before and replay after the A/B would keep them.
- Fizz kernel cost is per bounding-box pixel (~60 cycles), not per drawn pixel: a 16 px bubble's box is ~450 px for a
  ~150 px ring. Clipping each row to the outer disc chord (one sqrtApprox per row) would drop the ~250 outside pixels;
  the see-through interior skip already jumps the core. Heavy scenes (120 bubbles of size 16) stay ~25 ms regardless.
- PRESETS.md rules drift from coherence.ts: translucent shadeDepth doc 0.5–0.85 vs code 0.4–0.85; emissive liquidBright doc 1.15–1.35 vs code 1.15–1.5.
- coherence.ts fizz range messages say "for <viscosity>" (e.g. "for watery") where the range comes from the gas class; unclear wording.
- coherence.ts luma(#101010) = 15.999… so a grey-16 tube back passes the emissive "luma < 16" rule (float edge).
- coherence.ts `check` had an unused `id` param (dropped in coherenceIssues); tsc CLI tool builds (check:presets etc.) run non-strict.
- material/model.ts validateDesign checks only the JS type (+ hex for strings) of design numbers: Params has no bounds metadata, so `tubeHeight: 9999` passes; bounds would need a Params range table (gen_params.py has some).
- Two exported `Material` types now: params.ts (class tags viscosity/opacity/…) and material/model.ts (30 physical numbers); renaming the params.ts one (e.g. `MaterialClass`) would avoid alias imports.
- Physical materials (2026-09-25): the coherence checker's opacity bands leave gaps (0.12–0.25, 0.55–0.7); the derivation snaps
  a computed transparency to the nearer band edge, a visible jump while sliding absorption. Continuous bands would remove it.
- The checker's emissive rules are binary (lightPhys 0, dark backing); a weakly self-lit liquid in room light (the tide look)
  cannot be expressed by the derivation — `lightPhys ∝ 1 − emission share` would need the rule relaxed.
- The legacy palette cannot show a haze brighter than (1 − T)·255 on a clear liquid (its colour and mark visibility share
  `liquidTransparency`), so the derived body of clear liquids clamps; a separate haze term in `buildPalette` would fix it.
- Fixture numbers in docs/physical-renderer.md came from a Python prototype in the session scratchpad; derive.ts is the
  reference from block B on.
- derive: the KM ground reflectance lin(back)·E_b/E_l is capped at 1 (a near-white backing under a low wide light gives up
  to 1.41 and makes the K→0 branch singular); an illumination-split two-flux model would not need the cap.
- derive: the emissive dark-backing rejection uses luma ≥ 16 (the checker's `< 16`), the doc says "brighter than 16".
- derive: rejection 11 (coherence) is evaluated only when no material rejection (1–6, 8–10) fired, so a rejected
  material lists its own reason, not the checker's echo of it; a design error on a rejected material shows up on retry.
- derive: surfaceBlick = 0.9·highlightBright gives 1.17 for metal (highlightBright 1.3), above the UI range 0..1.
- Material mode: the legacy compositor's scalar `liquidTransparency` mixes the raw backing, so a tinted liquid on a light
  backing (spritz, pinot, phosphor on paper) derives opaque and its rear marks vanish behind the liquid; physically they show
  through the least-absorbed channel. A per-channel transparency in `buildPalette`/`throughLiquid` would restore them.
- Legacy LAYOUT_WIDE (tubeHeight 55, minutesY 224) and olive-oil (60 px at 185) rely on tubeLayout's silent clamp; derive rejects
  them (rejection 7), so material presets write the clamped row (185 / 180). Normalising the legacy presets would remove the gap.
- Legacy olive-oil preset has digitBright 2.0, above the coherence trim range [0.8, 1.8] (it has no `mat`, so nothing checks it).
- main.ts `flush()` is not serialised: a push batch that takes > 50 ms can overlap the next one. Material mode pushes every key
  on a whole-state change (mode entry, preset, import), so a slow BLE link would see interleaved batches.
- Legacy panel number twins print raw floats (derived values show e.g. 0.525130…); a per-step display format would read better.
- Legacy cuvee tickBright 1.5 and pinot/spritz tickBright/digitBright 2 sit outside the coherence trim ranges (no `mat`, unchecked).
- Material mode, body emission was added in encoded 8-bit space (molten iron derived cream instead of orange); the fix sums
  C + E in linear light before encoding. Any future "add light" law must add in linear.
- Material mode: T_up lets a pre-image reach 255 levels, but rejection 9 fires at luma 248 (the highlight floor's headroom);
  a T_up ceiling of ~247 would turn those rejections into a lower T (the self-lit boundary fixture moved 0.5 → 0.3 for it).
- Emissive bodies now shade only their reflected share (liquidLo ≈ liquid for glow/tide/xenon): with lightPhys 0 they read flat;
  a small emission-side falloff toward the walls (limb darkening of a glowing column) would restore depth.
- Glow derives opaque now (T_up holds a bright emitter near opaque), so its rear digits vanish (markContrast 0); its design
  may want digits on top (or, since markContrast is a design key, a floor up to 120·T).
- check:meniscus has no rimLight > 0 scene; an ad-hoc run (6 physical presets × 3 scenes) gave the same parity as rimLight 0
  (2106 vs 2228 differing px, max 9/255). Add one when the parity baseline is next re-counted.
- Glow's wall row overshoots the target in blue by one RGB565 step (8 levels) at rim tint 0: a ~1.8-level real miss of the
  luma-only shadeDepth fit, magnified by 5-bit truncation. Reported as `rim.bodyOver`, not rejection 12; a per-channel wall fit would close it.
- Wall targets go through `q565` (rgb565 truncates, not nearest): the 5-level tolerance sits below the 8-level 5-bit step, so
  any channel the fit cannot move reads 0 or 8. Comparing the RGB565 row to the unquantised target would be a fairer metric.
- Material `name`/`provenance` stay as loaded when a field is edited in the UI or by `?m.`: an edited value keeps its preset's
  "measured". Dropping the edited key's provenance (or the name) on edit would keep exports honest.
- `e2e.sh --preset` benches the pinned preset but bench.py restores the board's saved params before `compare-device.py`,
  so the logged parity line is always the board's default look, not the preset; keep the preset applied through the parity
  step (or pass it to compare-device.py) so `--preset` runs log their own parity (found on the honey run, 2026-09-25).
- groundReflectance caps Rg at 1, so for lin(back) > E_l (parchment #f1e6cf at the defaults: 0.88 > 0.70) E_l·Rg falls short of lin(back) and the "displayed colour is ground truth" law silently breaks for light backings; decide whether to let Rg exceed 1 or reject.
- bubbleRim on a white backing: 0.35·C0 carries the backing through a clear body, so frizzante's ring is luma 219 on #ffffff (faint), not the ≈0.45 grey the E_s term alone suggests; consider C⁰ (backing-free body) instead of C0.
- Material UI: a rejected design edit leaves the legacy input showing the refused value (params restored, panel not refreshed); refresh the row on rejection.
- material/ui.ts `warn` branch is unreachable: deriveReport already turns every coherence failure into rejection 11. Drop it or make coherence advisory.
- coherence.ts messages name some keys only in prose ("tube back", "contact angle", "a liquid"); derive.ts maps them with aliases. Returning `{ keys, text }` from coherenceIssues would remove the parsing.
- WSL headless Chromium has no emoji font (⛔ renders as tofu), so the status bar draws its markers in CSS; installing fonts-noto-color-emoji would make emoji shots honest.
- Material head row: the preset select is squeezed to "custo▾" at the 340 px panel width; give it its own line or shorten the checkbox label.
- Material fizz size is now free (2·r_b·pxPerMm, 1–16 px), but count stays class-bound (carbonated ≥ 30): big bubbles at
  the count floor may crowd the bore — consider scaling fizzCount by bubble area if a large-bead look reads busy.
- Big / dense material fizz raises per-frame fill on the board (trapped now up to 120 bubbles: glycerine 120 × 2.9 px, aerated-oil 90); bench `glycerine` before shipping it.
- Still (trapped) fizz under ~2 px reads as dust, not bubbles (1-px ring = one AA pixel); a size floor for slow fizz might help.
- Palette parity (firmware `Tube::buildPalette` rows vs sim `buildPalette`, via `#include "render.cpp"` + gen_params into a temp
  tree) was built ad hoc for the fizz-ring change and matched 27/27 palettes exactly; worth committing as a check (no board needed).
- Scalar `liquidTransparency` cannot show a saturated translucent filter over a light backing: T ≤ minᵢ targetᵢ/backᵢ, so a
  liquid that nearly kills one channel derives opaque on white (old spritz: T 0.0002). Transparent spritz now = paler
  absorption (B 0.3/mm caps T at 0.29); per-channel transmission in the mix would lift the trade-off.
- T_max counts backing channels ≥ 8 levels, so a near-black backing (cola's gradient, G = 8) snaps a dark-red body opaque
  over a 2-level miss; a threshold relative to the target (or ~16 levels) would stop that.
- Side-light rim uses only the view chord Tr(d_w) (≈2.4 mm), not the light's in-path, so caramel-spectrum liquids get bright
  gold edges (malt edges #e6dfbd, old cola #deca84); cola was darkened via exposure 0.8 instead.
- `check:materials` derives each material only on its own design, but the dropdown keeps the user's design: cola
  (absorptionR 0.01) passed its check yet was rejected (12, wall 9 levels over) on spritz's white design. A material ×
  every-preset-design sweep in the checker would catch that (xenon's design rejects every liquid by rule 11, exempt it).
- Contrast-floor direction at a near-tie luma (mark ≈ liquid behind it): sim (float luma) and firmware (1/1000 integer)
  can pick opposite directions → 66/255 parity misses (bitmap digits, markContrast 40, T 0.4). A shared integer luma or a
  small dead band would fix it; check:meniscus's marks-across scenes run with markContrast 0 because of it.
- Rear marks under the surface-band dish differ sim↔firmware by 16–17/255 (two 565 steps; remaining mode even with
  markContrast 0). check:meniscus's marks-across scenes run with surfaceBand 0 because of it.
- markContrast ceiling 120·T (coherence MARK_CONTRAST_PER_T) is a first guess at "to some degree"; retune on the panel.
- Wet share weighs every tube row alike, so across a concave meniscus it falls as 1 − √((x − xe)/cap): half the warp
  change happens in the first quarter of the meniscus. Weighting rows by their lens depth might read smoother.
- check_render_frames.py only proves pure refactors; a "neutralise feature X" flag (like --no-fizz) would show that only
  the intended scenes changed after a behaviour change (the wet share changed 3523 / 9136 strips).
- Meniscus-ramp columns use the per-pixel generic mark path (drawRampColumn): host +8–10 % render with digits under both
  menisci. Rows are constant per column there, so a column-run variant of the sprite runs would cut it if the board shows it.
- Device parity with a moving free slug is dominated by frame/state skew; the wet share doubles its >12/255 count per
  sub-pixel skew. Dumping the state at the frame's physics step (or pausing physics for the dump) would make it a gate again.
- Internal RAM is ~2.7 KB from full once BLE is up (`s` heap 2684, 1940 after a compare-device session): any new static
  in render.cpp/Tube hangs BLE init (black screen, no `ready.`). A boot-time check that fails visibly when the internal
  heap after ble_init drops under a margin would turn the hang into a message.
- IMU runs at 500 Hz ODR with the QMI8658 LPF off (imu.cpp CTRL5 = 0) and is read at 50 Hz: everything above 25 Hz
  aliases into the physics band, and `accelLpHz` 15.2 at 50 Hz barely filters (85 % per pole per tick). Enabling the chip
  LPF (or a lower ODR) is a free anti-alias before any accelLpHz trade-off.
- `check_render_frames.py --reference` must point at a copy outside `firmware/src` (e.g. a scratch file): a render.cpp
  inside a worktree's `firmware/src` includes that tree's own headers, so a header change on one side yields thousands of
  bogus diffs (TubeState layout mismatch). The tool could copy the reference into its tempdir itself.
- Rear ticks and rear digits share one wall, yet their lenses are separate keys (tickLens/bottomLens,
  tickDryLens/digitDryLens). Presets were aligned by hand (2026-09-26); nothing keeps them aligned — a
  coherenceIssues rule (or one dry-lens key derived from the vessel) would. Parallax: rear digits take the gated view-angle
  shift (`rearParallax`), rear ticks absolute tilt (`tickParallax`): they slide against each other (issue 3). Was: none since
  2026-11-06 (`digitParallax` removed); rear ticks still slide with `tickParallax` against them (issue 3).
- Tick heights at digit positions were clamped by a throwaway script (2026-09-26): ≥2 source rows and ≥1 screen
  row clear of the digit (incl. shadow) under both lenses. check-presets could assert the same so new presets
  and design edits can't reintroduce ticks running into digits.
- Phylactery photo study: local `sim` could not import Playwright; used the saved renderer screenshot as the image-generation reference. Capture a fresh frame when preview dependencies are available.
- Fizz spring (`fizzSource` 1): the plume is a straight bead line — no lateral wobble/widening as it rises; a
  few springs (or a spring line) would read more like an aquarium. Only Subtle soda (gas `spring-pearls`) uses it.
- Fizz spring rebirth x: firmware ensureFizz treats "surfaces published" as `fizzLen > 0`, sim as
  `fizzSurf.length === H` — they differ for one frame after a tubeHeight change (stale rows in firmware).

## Presets / gas (2026-09-27)
- Only a preset's signature gas is coherence-checked; switching a checked preset to foam-ring (80) or pearl-bead
  (64) leaves the carbonated 30–60 count range. Check every listed gas, or trim those models, if it matters.
- `presets/1.json` is a stale dump with no PRESETS entry (dump:presets never deletes files).
- Preset `note`s still describe the signature bead ("fine bead", "trapped air"), which reads odd with another gas picked.
- `presets.zip` (+ `:Zone.Identifier`) is still in the repo root; its keepers now live in `params.ts`.

- Legacy preset → tick loads the physical twin only within the page session (the pick is not persisted; after a reload the tick uses the stored material). `-big` legacy presets have no twin id, so they fall back too.
- The legacy preset dropdown keeps showing the last pick after a device pull (only reset/import clear it).

## Wall glow dry-only (2026-09-28)
- `wallWet` < 1 (Xenon) reaches the palette only: rear marks in the band over a gas column still composite through
  the contents instead of fading by dryT as behind air (Mark path, sim markFn + firmware Mark and sprite fast paths).
- `wallWet` between 0 and 1 blends the liquid and empty-tube rows; physically the contents' reach edge moves through the band.
- The glass's glow ignores light an emissive contents pipes into it (plasma, bioluminescent): only the side light `E_s` feeds it.

## Spring fizz covered/dry (2026-09-28)
- Subtle soda has `freeHomeK` 0: after a slide the slug stays wherever it stopped, so the spring stays dry until the home end is tilted down.
- SPRING_BACK (3 s) is a constant in both renders, not a param.

## Spring stream held by glass (2026-09-29)
- Moving the Fizz pools (static, 2 x 4.8 KB internal) to PSRAM in render_init measured +9.8 KB free internal heap on the board (2.2 -> 12 KB, BLE fine).
- `sim/src/material/model.ts` is generated from spec/material-schema.json; a new design key goes in the schema, then `npm run gen:material`.

## Meniscus on the bore (2026-09-29)
- Wall band now eases the cap C1 onto the ring at the outer edge (was a vertical cut); the dry band past the ring still gets no film/refraction of its own.
- Spherical cap assumes bore ≪ capillary length; several presets are outside that regime (flattened, gravity-shaped menisci not modelled).

## Meniscus help text (2026-09-29)
- `PARAM_META` help is stale vs derive: `contactDyn` says "honey 180°" (derive clamps to 90); `capLength` says "water 2.7, oils ~1.9" (derived display-scaled values are 2.17 / 1.5–1.8 since the bore-radius change).

## Vertical watch mode (2026-10-01)
- Vertical: fizz core/pinpoint light still comes from panel-left (= from below as worn); `lxS` could follow the pose.
- Vertical: phone "device orientation" input is mapped for landscape only.
- Vertical: leather overlay lighting/gloss just rotates with the panel; calibration / hello faces on the board stay landscape.
- Vertical: labels are centred across the tube with no offset knob (`digitBottom*` unused); two-digit labels can sit on long ticks or clip in narrow tubes.
- Vertical mode could switch by itself from the IMU pose (auto / hysteresis) instead of a param.
- Vertical: rear ticks slide with absolute across-tilt (`tickParallax`), rear digits only with slow view-angle changes (`rearParallax`): a hard across-tilt can close the tick–label gap by a few px.
- Landscape: `tickLens` ≠ `bottomLens` (or the dry pair) can still slide ticks onto labels behind liquid only; same one-wall remap would fix it but changes existing presets' look.
- Vertical: a tick takes one wet share (its centre column) while a label takes one per column; under a steep meniscus the two can sit a share apart over a wide label.
- Rear tick ends are whole rows: across the meniscus an end travelling N rows (strong lenses: 6 at H=37) moves in N one-row steps, the first as early as share 1/256 when the dry end sits on a row centre (2.9 % of a sweep). Not a table→remap seam (remap at share 0 = dry table, checked). Sub-row coverage on the end row would smooth it — both modes, changes the dry look.

## Fizz fps collapse (2026-10-02)
- Fixed: spring births wait at the tube's `fizzCount` share (sim + firmware). Worst case on the board (pitching, across ~0, `fizzCount 120`) is now 21-25 fps, was 5-10; left over at ~210 live bubbles: render +10 ms, fizz step 3-4 ms x 2.2 steps.
- `liquid_tick` runs `stepFizz` once per 50 Hz catch-up step (up to 5 a frame): a slow step feeds back into itself. Fizz is cosmetic — one call per frame with the summed dt would break the loop.
- `settleFoam` packs pairwise over all parked bubbles (3 sweeps, `discFit` + `sqrtf` per placement): ~8 ms a step at 124 parked, 20-30 ms at 200. The sweep is sorted front to back, so it can stop at the first pair farther apart than two max radii.
- `stepFizz` free bubbles cost ~15 us each per step (`discFit` = a `sqrtf` per disc row, `touchesFoam` scans every slot).
- `stepFizz` runs with `fizz=0` too (measured 1.4 ms a step, bubbles keep accumulating), so bench.py's `fizz=0` stage only sees the draw cost.
- One long-lived bubble in a high slot keeps `fizzN` at its high-water mark (seen: 45 live in 226 slots); every per-step loop walks the idle slots.
- `display_push_strip_async` blocks ~6.2 ms a frame (each band's window command waits for the band before it); it is in neither `render` nor `push-wait`.
- `tools/tilt.py` swings are open-loop host timing (serial round trip per pose); a firmware-side pose script would give repeatable phases.
- No check exercises `stepFizz` on either side (compare-device turns fizz off, check_render_frames never steps it, replay-check only `stepTube`): a host/sim population check under a reversing tilt would catch a spring-block divergence.

## Failing checks fixed (2026-10-02)
- Sim glyph coverage now uses the firmware's 1/256 steps (`drawGlyph`); the rest of `markFn` is still float where the firmware truncates (`cov * through`, `* transK`, `* dryT`, bakedT `cov / a`), and so are tick emboss coverages: the same one-step class, can stack where a tick and a digit share a pixel.
- `check:imu` material loop: no preset is `vertical`, so the vertical home path is only covered by the default-params block.
- 10 presets are always free (`freeHomeK` 0, `readTilt` 0/1): held level they never park, so the time reads only with the home end down.

## Imminent residue (2026-10-02)
- Hand-off for the residue physics items below (deposit law, dried colour, drainage): `docs/residue-physics-handoff.md`.
- Residue deposit skew is not stored: physics lays each deposit at the edge's mid-row centre, the renderer only bends the smear onto the contact line within Z of it. A per-column skew byte (tanA at deposit time) would keep an old smear slanted where it was laid; it costs the plain-residue fast path a per-row gather.
- ~~`traceThin` makes fast recession deposit less; entrained films go the other way (Bretherton, h ∝ Ca^⅔). Flipping it with traceAmount 2 painted the whole smear opaque green: the dried endpoint `traceRows` (opaque shading × 0.85) reads denser than the column; a dried dye stain is a Beer–Lambert tint too.~~ — done 2026-10-02: deposit = `filmEta(p, U)`, stain = B^(1−τ)·C^τ, `traceThin` retired (v26).
- ~~Upright tubes dry the residue up to 5× faster (`TRACE_TILT_DRY`); gravity drains a film (signed flux toward the low end, conservative), it does not evaporate it. Drain-back by distance (`traceFollow`) ignores gravity's sign.~~ — done 2026-10-02: `traceWet` + `drainTrace` (upwind, h³, integer-conservative); drying tilt-independent.
- The wet film rides the edge's `film*` follower (one value per edge, decays 2/s once the line stops); a per-column film thickness (L × u16) would let a stopped film thin from the top down instead of all at once.
- Sweep mode (`minutes sweep`) moves the edge through `fillTarget`, which `edgeVel` does not see: no wet film, no pull, no dynamic angle during a sweep drain.
- Step 3c (traces off) still draws the old faint 0.35 · film band instead of the film law.
- e2e.sh `--ref` copies `.pio/libdeps` into the temp worktree, yet PlatformIO still reinstalls the libraries there on every ref build (seen 2026-10-02).

## Residue physics (2026-10-02)
- Flat watch: no capillary pull toward the meniscus, so the wet film now dries in place (it used to drain back by distance). A short-range pull near the line would bring that back.
- One colour law for every liquid (Beer–Lambert). A scattering one (blood, milk) would want coverage or Kubelka–Munk; Params carries no scattering key to choose by.
- ~~`traceFilm` keeps its `(1 − liquidTransparency) / traceAmount` cap~~ / ~~`traceGamma` (0.65) lifts a physical thickness~~ — done (Astra review): the stain depth is the coat's annular path × traceAmount; gamma and cap gone.
- The stain fades at the solvent's drying rate (Astra: a non-volatile dye would stay). Kept by choice: a separate, slower fade or a stain that waits for the liquid are the options.
- Hand-made presets get `legacyTraceDrain` from contactDyn/capLength: contactDyn tops out at 90°, so a syrup drains ~5× faster than its material would (honey 1.16 vs 0.19 px/s), and a hand-made "glycerol" with contactDyn 8° drains like water.
- The drain flux is floor-quantised: films thinner than ~(TRACE_FULL² / (traceDrain·dt/3))^⅓ never move (a honey film below ~22 % of the cap; at 0.2 px/s it would not move visibly anyway). They dry in place.
- The dry stain under an advancing liquid is not dissolved (only the wet part merges). It is hidden by the body and overwritten when that column is uncovered again.
- The user's repro preset (contactDyn 8°) is watery by its own dynamics: its residue is now wall lines at most, mostly invisible.
- `docs/residue-physics/tiltshot.mjs` is wall-clock timed, so before/after shots of a sliding slug never line up. A fixed-step replay would make A/B frames comparable.
- `docs/hardware-handoff.md` slot geometry is stale (4 mm bridge, slots at 5.0/14.9 mm): `spec/layout.h` / preset 1 now have hours y 0–72, minutes y 168–240 → 8 mm bridge, and tubeHeight/hoursY/minutesY are per-preset runtime params.

## Boards / native LCD canvas (2026-10-27)
- Pre-existing sim/firmware render gaps: `check_board_render.py --board amoled191` (pinned scene, fizz off) puts 22 of 77
  presets beyond 12/255 on a few px (glycerol-dark 178 px, physical/honey 10, free 10; worst 99/255), identical at HEAD.
  The same class shows on the LCD canvas. Find the term (likely a float threshold at the meniscus / band).
- Only the named px constants scale with PX_SCALE (FILL_SLOSH / CAP_DYN / FILM_FULL / TRACE_DEPOSIT / FOAM_CATCH, glyph
  pool); inline px literals in render (1-px rims, `xs + 2`, blick rows …) stay canvas px.
- `TRACE_DRAIN_MAX_PX_S` (48) is a stability bound in canvas px, so on the 4/3 canvas the fastest drain is 3/4 as fast
  in design terms. Raise `TRACE_DRAIN_STEPS` with PX_SCALE to keep it.
- Upscaled canvases (RENDER_H < 320) are nearest-neighbour: every 3rd / 4th / 9th line doubled. Bilinear in the push
  would be smoother, at a per-pixel cost in a PSRAM-bound loop.
- `check_meniscus.py` and `check_render_frames.py` are AMOLED-only (536 hard-coded); `check_board_render.py` covers the
  LCD canvases preset by preset but no motion / residue scenes.
- Leather overlay (`overlay.ts`) pads are AMOLED px; on the LCD canvas the cuff is relatively thinner.
- `device.py` bridge: 3 of 7 e2e runs (2026-10-27 sweep) had the Windows bridge not exit within 20 s after bench.py
  ("bridge did not exit, killed"), and compare-device.py then hit "Access is denied" on COM11; a retry loop on open
  (40 × 0.25 s) is too short for that case.

## LCD perf follow-ups (steps 1-8, triaged 2026-10-30)
Facts / lessons moved to the firmware-e2e skill; dead ends to docs/lcd316-perf-plan.md ("Dead ends").

### Bench / tooling / host checks
- Host emulation of the ~10 PIE ops used (digits, ramps): the host tools prove the scalar path only, the SIMD one is
  proven on the board (-DDIGIT_VERIFY).
- The USB serial path loses whole lines of long replies now and then (`X`: 8 of 350, in pairs; the `x` dump's rows)
  with room in the CDC ring; likely sFlush skipping while `Serial.isConnected()` reads false over a Windows host read
  gap (unverified). check_board_steps tolerates it; the `x` dump is only re-asked.
- `compare-device.py` never closes its Device (no bridge cleanup, no dwell after a `p` write).
- `X` / check_board_steps.py can only A/B builds that have `X` (2026-10-30 on): no board reference for older commits.
- No preset's spring is slid dry by the seq.h script (springScatter stays 0): only check_fizz_steps' built-in spring
  scenes reach that path.

### Structural perf (next: 1-4 in order)
1. (Done: step 9, docs/lcd316-perf-plan.md Log.) Marks (ticks, digits), fizz, bubble, top into the tiles: they still run on the PSRAM strip through the cache after
   the tiles, on lines the tiles left cold (wet int digit px ~0.55 us on the hours core vs ~0.32 dry on core 1). Per
   tile: a facts pass first (band layer weights / strokes, wet share for every row), a row clip in drawLabels /
   drawTicks / drawBubble; then the strip is DMA-only (no writeback before the gather).
2. Hash each tile at render time (internal RAM) per line pair: the push skips gathering unchanged segments (pinned
   ~85 %); a hash table per strip, the lens row map folded into the segment test. Replaces the push hash pass (~10
   instructions a strip word; else two interleaved chains or PIE, ~1 ms a frame).
3. Push store phase ~2.6 ms a strip swinging (~500 changed segments: fbuf line fill + writeback through the cache):
   GDMA-scatter of whole interior segments into fbuf; needs per-line invalidates against the refill ISR's cached reads
   and no CPU-dirty fbuf lines in those segments. Untried alternative: ROM `Cache_Occupy_Addr` (allocate without
   fill? "do not call", semantics unverified).
4. Tile copies to PSRAM at ~26 MB/s (32-B bursts: RX into PSRAM must be burst-aligned, a 4-row tile of 1,640-B rows is
   only whole in 32 B); 64-B bursts read at ~43 MB/s. Strip stride 1,664 B (or 8-row tiles): hours put-wait ~1 ms
   swinging, ~2 ms pinned (the minutes gather competes on PSRAM).
5. Physics on core 0 next to core 1 (the worker idles during the steps): stepFizz is per tube independent apart from
   foamOrder and the draws; ~0.3 ms a frame pinned, ~1.5 swinging.
6. `CONFIG_ESP32S3_INSTRUCTION_CACHE_32KB` on the LCD: the 16 KB I-cache is shared by both render cores and the render
   code is several times that (2 KB of ticks into IRAM moved the pinned render ~2.5 ms). Costs 16 KB internal RAM; may
   replace part of the IRAM code.

- Step 9 follow-ups (marks in the tiles): the strip-lens case (digits printed on top + lens) still draws lens and
  top digits on the strip after the tiles (and the push writes them back); a lens row map applied inside the push
  plus top digits per tile would need the source rows' tiles first. AMOLED / -DTILE_OFF could run the marks per
  8-row band too (cache-resident strip rows; exact, not measured). Bitmap-font digits re-test their column bitsets
  per band (not benched). tile_end still waits for the last tile's copy at the end of each render (~0.3 ms on the
  minutes core); only CPU readers (X, `x`, verify, strip lens, the push's per-pixel fallback) need it.
  Plans give back ~2 ms of the hours core swinging: tick plan 0.8 (flash; try IRAM), fizz plan 0.75 (14 us a bubble:
  160 B per bubble written to cold PSRAM lines; compact it), digit plan 0.45; the 3e facts run twice (+0.3 ms: `concave()`).

### Exact kernel levers (backlog, ~0.2-1 ms each)
- Exact inline divide (div0.s / divn.s, like sqrtExact): buildPalette (~1.0 ms a tube per light change: cosf,
  ~5 __divsf3 a row, of them u now from PalCache), drawBubble's 4-5 __divsf3 a bubble, the 3e setup. libgcc's
  __divsf3 already is that sequence: an inline copy saves only the call (~15 cycles), not the ~25-op chain.
  buildPalette also: cosf is skippable where |asinY - lightRad| > pi/2 + 1e-5 (lam 0: ~15 % of the rows at 22.5 deg);
  rowK's divide is memoisable on (rows[y], lmax) like the band rows (~90 % of rows keep their 565 while swinging).
- Ramps (soft edge + glow) are bound by their per-pixel float alpha chain (~100 cycles): rows with bitwise-equal edges
  (symmetric halves of a level tube) could share one T run (memo keyed on ex and the frame's terms); pinned, ~0.6 ms a core.
- Residue zone (~2 ms a tube swinging, ~330 cycles a px): thin rows / segments (no coat shows, lever B) take the film
  only. Left on the other ~45 %: per-row T -> colour memo (stamped, PSRAM) hits 72 % of the writes but only ~38 % of the
  px write: ~4 %; a sh == 0 shortcut (sample column x itself, no floor / interpolation, exact) on ~40 % of the px: ~5 %.
  The sheared spans of a non-thin row could take residueZones' per-segment bound too (skip traceShearRow).
- Residue fill LUT: a non-thin row builds ~29 at() + ~72 lutI entries (~2k cycles): ~0.28 ms a frame on the minutes
  core swinging. Lazy lutI (stamped) or incremental channel indices.
- Trace prep (trprep) measures 0.7-0.8 ms a tube swinging, but its loops count ~60-80 k cycles (~135-485 dirty
  columns of 820 a frame): the rest is likely cache misses (drawTube's flash code once a frame, PSRAM dirty / streak
  tables). Fusing traceBlur's 4 passes into one lagged pass (dirty(d) = last change >= d - 4) saves only ~0.05 ms.
- IRAM: traceBlur (~830 B) runs once a frame a tube; in flash it would give that back at a few I-cache misses a call.
- Disc kernel ~7 us a row on the hours core for ~4-5 px (AA root ~90 cycles, blend ~130, tests ~100): two px a step to
  overlap the root chains, 1-iteration bounds for chord / core / reach (conservative margins).
- 3e band kernel (bandRow) ~280 cycles a px: first layer's premultiplied sum lazily (exact: first P = C a, A = a),
  inner / outer lanes hoisted; ~0.2 ms a core.
- pieBlend (byte-swapped 565 run toward per-px colours by T 0..256; ramps / glow / traces since step 6): ticks could
  feed it the same lanes.
- settleFoam's pack (3 sweeps, pairwise, place() with discFit) is the largest physics part in motion (~130-290 us a
  step with 40-60 parked); see the dead ends before touching it.
- Sprite digits no longer read DigitRow::nb / b0 / b1: the shared tick facts still compute them.

### Memory / BLE
- Free heap with BLE ~4.4 KB on the wide LCD build; a BLE connection at this heap is untested (Windows python has no
  `bleak`). Known room: `-DTUBE_BAND_INLINE` +13 KB (~2 fps), PushSlots 16.4 KB to PSRAM (cost untested), settleFoam
  IRAM 2.3 KB (~50-90 us a step), the 32 KB I-cache option (structural 6).

### Look options (each needs a board round)
- Fizz reuse levers (user idea, code read 2026-11-02, none measured). Steps: settleFoam's sort starts from slot order every step though its comment says "nearly sorted from the last step" (keep the order between steps); neighbour list reused between sweeps and steps (foam barely moves); catch-up steps in a frame see the same fizzSurf (spring point, discFit once a frame, or one summed step); per-slot radius instead of fizzR per pair. Render, exact: per-row table instead of copying sR / sL / bR / bL / veil / wallT per bubble row; light direction per row. Render, needs a look check: size classes + depth levels sharing disc set-up and coverage sprites. Render is linear at ~85 us a bubble (hours core); not bit-exact on the board (fused math), sim mirrors.
- Fizz pool 480 (FIZZ_COUNT_MAX 240, layout.h): pool now in PSRAM; fused math rounds differently than the array (x86 `--fma`: pixels 46 of 80 same over 350 frames, ULP only). Full tube, scattered, wide LCD, pinned / swinging: 120 bubbles 33.9 / 35.9 fps, 240 18.1 / 25.4, 480 5.4 / 11.7. The fizz step grows faster than the count (pinned 2.05 -> 6.39 -> 25.2 ms a step, catch-up steps 1.5 -> 2.8 -> 5): the foam packing is the first lever before 240 is usable at a full tube. Spring at 480 not measured (hours pool stayed at 33 slots, not understood).
- Sim has no LABELS_MAX / GLYPH_BH_CAP cap (firmware cuts past the sliders): parity only over serial-pushed values. coherence / derive `trapped` fizz count stay 120: a material law, not the slider.
- `fizzCount` is per tube: the LCD tube is 901 design px long at physical size (615 with LCD_FILL; 536 on the
  AMOLED), so bubbles are ~40 % sparser along it. User wants it scaled (separate chat).
- Per-radius / subpixel-phase coverage sprites for the fizz: per-px work ~2-3x less; ~0.8 ms of ~1.2 pinned to gain,
  swinging ~4.6 ms at ~70 bubbles.

### Robustness / parity
- LCD: an NVS save holds the bounce refill ISR off ~14 ms (cache off during the flash write): one bad frame per param
  change since `RESTART_IN_VSYNC=n`. Save only while the face is still / off, or PSRAM XIP so flash writes keep the
  cache on.
- check:meniscus `marks-floor-120` fails on one px (17/255): the body's soft-edge ramp is one 565 step off there before
  any mark (sim a5b7 / fw a5b8, also at HEAD: 9/255), a whole-px digit blend stacks on it. Lever: the edge ramp's
  rounding parity.
- IDF 5.5.5 esp_restart_noos does not wait for a running D-cache preload (fixed here in preload_shutdown); the stock
  RGB driver's bounce refill preloads the same way: worth an upstream issue.

### Notes
- `FB_BOUNCE_LINES 0` (DMA from PSRAM) lost its VSYNC restart with `LCD_RGB_RESTART_IN_VSYNC=n`: a DMA underrun there
  drifts until reboot. Call `esp_lcd_rgb_panel_restart()` per frame in that mode if it is ever used again.
- The skipping push is native-only (1:1, USB_LEFT 1): scaled canvases (RENDER_H < 320), USB_LEFT 0 and the A/B face keep
  the per-pixel loop.
- AMOLED keeps esp_random for the fizz draws (8 B static RAM for the per-core xorshift); ~16 B left under its 88.4 KB bar.

## Fizz perf (2026-11-03, docs/fizz-perf-handoff.md Log)
- Free heap with BLE now ~4.5 KB (was 14.7): the shared fizz masks take 8 KB internal (FIZZ_MASK_INTL), IRAM kernels
  ~1.3 KB more. BLE connect at this heap untested (Windows python has no `bleak`). Room: FIZZ_MASK_INTL 4 KB keeps
  presets up to fizzSize ~4 internal; maskPx (1.5 KB) or settleFoam (3.3 KB) to flash.
- User accepts less fizz size variety: fewer size classes (e.g. 6) roughly halve the 8 KB internal mask pool (heap for
  BLE); no fps change (per-bubble cost is per bubble, not per class). Sim fizzV mirrors FIZZ_SIZES.
- Spring at glass (fizzSourceRate 20, ~120 parked a tube): settleFoam still ~6 ms a step (grid reach + regathers in
  dense foam). Next: cells of rMax/2, a gather that keeps its bits across small moves, or settle every other step.
- planBubble ~10 us a bubble (4 divisions, 2 foamFront calls, the plan line): a per-class fizzMag by row, cached while
  the lens table is unchanged, would drop most of it. A Newton reciprocal was slower than the S3's division (measured).
- Host `--fma` and the board fuse a * b + c by basic block: a branch added inside an inlined helper (settleFoam place)
  moves one fusion and states diverge by 1 ULP. Exact rewrites that add control flow there cannot stay board-exact.
- check_fizz_steps `--tiles` builds only the current side tiled: a strip/tile mismatch reads as a diff against the
  reference. Compare `--tiles` against a copy of the current file to tell them apart (found the stepped-dy bug).
- fizz_bench's spring row runs after the 480 rows: the slot high-water mark and the parked count depend on them (spring
  live 55..133 in one session). Run `--counts 240` alone for a stable spring number.
- sim settleFoam's "insertion sort: nearly sorted from the last step" is false in the sim (it sorts slot order each
  step); harmless, the firmware now keeps the order.
- Draw order is still slot order, not by depth (old note above); with depth levels a 4-bucket sort is cheap now and
  would group same-class bubbles (mask cache locality).
- A NaN fizz param (e.g. `p~fizzSizeVar=nan`) crashes the render in foamFront (clampf keeps NaN, then an int index),
  also at a3ad26c; setParam could reject non-finite floats.

## Board switch / per-tube widths (2026-11-03)
- AB_COMPARE builds fail since e9099b7: render.cpp's `#include <atomic>` lands inside `namespace ab` (render_ab.cpp).
  Include <atomic> in render_ab.cpp before the namespace.
- check_render_frames / check_fizz_steps take a reference render.cpp only, built against the current headers and
  physics.cpp: references from before the per-tube API (stepTube k, contactLeads mmPerPx, filmEta full, stepFizz pH/pM)
  no longer build. A `--reference-tree DIR` (git archive of the old commit) would compare across API changes.
- Host builds share one fizz RNG for both tubes (fizzRng per core, one core on the host): with fizz on, one tube's draws
  shift the other's. Board: per core = per tube. A per-tube RNG would make host checks per-tube exact.
- bench.py leaves the board clock at its scene time (10:09:30 + run time; the LCD's RTC too): restore it at the end
  (`T <epoch> <tz_min>`, as the sim's connect does).
- e2e's parity right after a flash (liquid still settling) showed 230-510 px > 12/255 on the LCD; settled re-runs of the
  same builds 0. Parity could wait for the fills to settle (or snap them) before the `x` dump.
- Mixed-width LCD builds: +688 B internal RAM (effM) on ~4 KB free heap with BLE (3.0-3.8 KB measured on 320fh); a BLE
  connect at that heap is untested.
- Physically the meniscus too would differ in a wider bore (capillary length fixed in mm): wide tubes still compute it
  as the AMOLED bore magnified (MM_PER_PX_AT(k)). Same for the spirit bubble and the wet film.

## Seconds tube (2026-11-04)
- `check:meniscus` fails marks-floor-120 (channel delta 17 > 12) already at fb3491c.
- check_render_frames.py / check_fizz_steps.py build `--reference` against the current headers: an API change (renderTube's
  y0) breaks the reference build. A `--reference-root` (a worktree: its own headers, physics.cpp, harness) would keep them usable.
- 3-tube schedule: core 1 pushes minutes + seconds and renders both, core 0 only hours. Rendering seconds on core 0 after
  the hours push (lanes by core, a hand-off before core 1 pushes its strip) may balance better when hours is narrow.
- Seconds `Tube` lives in PSRAM (no internal RAM next to BLE): its per-row arrays are hot; move it internal in the memory pass.
- Seconds wraps every minute: the 2 s retract of a full column deposits residue each time (presets with residue on).
- AB_COMPARE and LCD_SCAN are two-tube only (#error with TUBE_COUNT 3).
- `f` with -DTUBE_PROF / FIZZ_PROF / TICK_PROF / DIGIT_PROF still prints hours and minutes only; the seconds tube's counters exist (index 2), unprinted.
- e2e.sh's parity runs right after the bench, while the slug still slides home after the pose is released: 250-300 px >
  12/255 at fb3491c too, 0 twenty seconds later. Wait for the springs to settle (or keep the pose) before `x`.
- AMOLED 3-tube is serialized (seconds renders after the hours push, core 0 idle): 35.5 fps vs ~61 with two tubes.
- LCD 320fh+t3 (38.7 fps): core 1 is the bottleneck (pushes minutes + seconds, renders both: ~26 ms) while core 0 idles
  ~7 ms after hours. Pushing seconds from core 0 (gather lane by pushing core, a second seconds strip so core 1 can render
  the next one meanwhile, +177 KB PSRAM) would split ~22 / ~22 ms (~44 fps). Hours render rose 12.9 -> 14.5 ms (PSRAM traffic).

## Tube widths in mm (2026-11-04)
- Host parity at exactly 9.0 mm (k 1.36513, hours 320w9-7-5 / 320w9-6): seltzer 7 px > 12/255 (worst 83) in one meniscus
  stroke column at the bore's top / bottom rows; 8.9 / 9.1 / 10 are clean. A sim/firmware edge-rounding coincidence at
  that scale, not the 3-tube logic.
- Width cap 10 mm comes from MarkPlan's int8 rows (TUBE_HEIGHT_MAX <= 127; 10.4 mm max at 320 rows). Wider: int16 rows.
- Three-tube TUBE_HEIGHT_MAX is still sized for tubeHeight 80 at the widest tube even where its share cap is lower.
- Two pio builds of lcd316 at once (two worktrees) break each other in packages-lcd316 (CMake: no such file 'LICENSE').

## New-machine setup (2026-11-05)
- pioarduino platform 55.03.311 + the latest pioarduino core (6.2.0.post1, installed into ~/.platformio/penv by the
  platform's penv_setup) disagree on tool-scons (platform 4.8.1, core 4.11.1): the platform deletes the core's copy
  mid-build (`No module named 'SCons.Tool.FortranCommon'`). Fix used: `uv pip install --python ~/.platformio/penv/bin/python
  pioarduino==6.1.19`. Pin it in the setup notes (docs/lcd316-perf-plan.md "New machine setup").
- penv needs a Python with ensurepip (Ubuntu's lacks python3-venv): pio installed via `uv tool install --python 3.12
  --python-preference only-managed platformio`. tools/pkgdir.sh copies ~/.platformio/packages, which a fresh pioarduino
  setup never creates (tools live in ~/.platformio/tools): an empty packages-lcd316 dir works.
- No Windows Python on the corporate box (winget source blocked): a uv venv at C:\Users\<user>\lwtools\py (pyserial,
  esptool) plus a `~/.local/bin/python.exe` shim to it serves device.py's bridge and flash-win.sh.

## LCD 3-tube perf (2026-11-05, docs/lcd316-3tube-perf.md)
- Bounce refill by GDMA (ISR starts an fbuf -> bounce-buffer M2M copy; pushes write fbuf back per block): at 80 MHz the
  renders got ~3 ms faster a core (no fbuf streaming through the D-cache) but the push ~5 ms slower (gathers behind the
  refill DMA on PSRAM + esp_cache_msync walks); at flash + PSRAM 120 MHz the build wedged at boot (no serial, no USB
  reset into download; BOOT + RST needed). Removed; patch: docs/lcd316-refill-dma.patch (-DREFILL_DMA=1).
- Push hash chain (display_lcd316.cpp turn_segs / turn_segs_gather: h = (h ^ w) K, h ^= h >> 15) is weak on structured
  2-word changes: host scenes, 4.6 M changed 4-word units: its low 20 bits collided 14,286x (ideal 4.4), the whole hash
  1x (2 words, 1-3 high bits each). The change records' round (x K1, x ^= x >> 16, x K2; render.cpp tileHashes) is ideal.
  Pushes without a record (stripLens looks, the first push after a gap) still hash the old way: switch to that round.
- Change records (lever 1): swinging, the render-side tile hashes (+2.2 ms hours core, +2.9 m + s; pinned +1.5 / +2.5)
  cancel the push saving (11.9 -> 6.6 ms): fps flat (~29.3), pinned +2.2 (44.3 -> 46.5). The push is now mostly fbuf
  stores (5.8 ms swinging, 2 lines per changed pair-segment; same as before). Rebalance next: all three pushes on core
  0 after the hours render (core 1: render m + s only; swing ~30 / ~30 by the profile).
- Record proofs on the host (scratch check_dirty.py / check_dirty_seq.py: bits == changed (pair, tile) units, every
  preset through seq.h, lens maps handed out): could become check_fizz_steps.py --records.
- Free internal heap with the records: boot 456 B, after a swing 188 (base 504-524 / 256-272; +64 B static).
- -DTUBE_PROF -DPUSH_PROF builds of today's tree (c2 + 120 MHz + physics on core 0) boot-loop: `BLE_INIT: Malloc
  failed`, then `reset int-wdt` (no TUBE_PROF profile possible); esptool first "No serial data received", the next try
  flashed. PUSH_PROF alone boots. After flashing, the IMU read exactly 0 once (`r` fixed it).
- CONFIG_SPIRAM_TIMING_TUNING_POINT_VIA_TEMPERATURE_SENSOR (120 MHz octal PSRAM retuning task, flash vendor 0x20 here):
  the board wedged ~3 min into a swing bench with it (no serial, no USB reset into download); never without it at
  120 MHz (hours of runs). Not reproduced (each wedge costs the user BOOT + RST); left off. Retuning live MSPI timing
  under heavy GDMA PSRAM traffic is the suspect.
- After a manual BOOT + RST, esptool's USB-JTAG reset leaves the S3 in ROM download mode (straps latched): the app only
  starts after RST (or a replug). `esptool --before no-reset chip-id` connects = still in download mode.
- device.py's Windows bridge (python.exe --bridge COMx) outlives its WSL parent when that is killed (e.g. `timeout`)
  and holds the port ("Access is denied" / "port is busy"); stop it by PID (Get-CimInstance Win32_Process ...).
  device.py could kill its bridge on SIGTERM / atexit.

## Hang investigation, desk (2026-11-06, docs/hang-investigation-plan.md)
- seq.h / check_fizz_steps never change tubeHeight mid-sequence: a shrink scene would keep the fizz/tubeHeight fix covered.
- pioarduino's hybrid compile rebuilds the libs but not the bootloader ELFs (libs bin/bootloader_*.elf dated Jul 20):
  bootloader-side custom_sdkconfig options (BOOTLOADER_FLASH_DC_AWARE, bootloader log level / WDT) never reach the board.
- IDF log level ERROR hides the boot's HPM / MSPI-tuning warnings ("High performance mode of this flash model hasn't been
  supported"): read the state into `v` rather than raising the log level.
- flash-win.sh --full writes the merged factory image from 0x0: the NVS gap at 0x9000 is probably overwritten (params
  reset). Unverified. (lcd316 since 2026-11-09: separate images, NVS not written; the AMOLED still takes the factory bin.)
- No direct "did it reboot?" field: `s` going `ble off` -> `ble on` (fast mode lasts one boot) is the only tell. Uptime in `s`.
- Arduino's `Print::printf` mallocs (and frees) for any line of 64 B or more, and silently drops it if malloc fails:
  `s`, `f`, the `x` LAYOUT / state lines and the `X` frame lines do this every call. diag_printf (src/diag.cpp) is the
  static-buffer pattern; move them over in the memory pass.
- A pio build of env lcd316 in a fresh git worktree made the Tool Manager re-install esp32-core 3.3.11 + libs into the
  shared packages-lcd316 and recompile the libs (5 min; the custom_sdkconfig came out the same). Expect that, and never
  build two trees at once.
- USB CDC TX-stall watchdog (HWCDC ring buffer full for N s while `connected`): not added. With the port enumerated but
  no host app reading, a full buffer is normal, and a watchdog that re-enumerates would flap the COM port every N s.
  Only worth it with a "host is reading" signal (OUT traffic, DTR).
- The CPU-only-reset USB re-enumeration (src/diag.cpp diag_usb_reenum) is LCD-only, like the rest of diag; the AMOLED
  uses the same USB-Serial-JTAG and could take it once it has the RAM / code budget (none of it is RAM).

## 120 MHz default (2026-11-09)
- pio's lcd316 `firmware.factory.bin` still carries Arduino's bootloader (merge-bin also patches its header to DIO):
  unused now, a trap if flashed by hand. `board_build.arduino.custom_bootloader` + a "keep" merge would fix it.
- e2e.sh --ref onto a commit before the 120 MHz switch: its custom_sdkconfig differs, so the shared libs rebuild twice
  (~6 min each) per A/B.
- boot-dc only warns. The app could clear the flash DC bits in a shutdown handler before esp_restart, so a wrong bootloader
  survived software restarts (not panics / watchdogs).
- The banner after a re-enumeration only reaches a host that re-opens within setup()'s 2.5 s `Serial` wait; a slower
  re-open loses it (rloop then reports 0 banners).
- bootloader-dc.sh pins SOURCE_DATE_EPOCH to the tested image's compile time; a rebuilt bootloader needs a new pin or
  COMPILE_TIME_DATE off.
- `codex exec "<prompt>"` from a non-tty shell blocks on "Reading additional input from stdin": give it `< /dev/null`.
- device.py's Windows bridge prints a SerialException traceback when a plain talk (no reopen) hits a handle staled by a
  re-enumeration (bench.py's first `s` after `B0`); harmless (bench.py re-opens), noisy.
- Digit sheets (2026-11-10): `gen/sprites_gen.h` is 7.1 MB of tracked decimal text (both cell heights; render.cpp host
  compile ~6 s). A binary blob per height (`.incbin` / embed_files) would keep git and the compile light.
- Digit sheets: a middle cell height (80 rows) would save ~0.6 MB of flash on faces up to 1.25 x (288f, 8 mm); two
  heights kept for fewer assets.
- Digit box filter (scaledGlyphs) snaps its box to whole sheet texels: below ~2 texels per pixel the strokes go uneven
  (preset 1 at scale 6 x 5 sits at 1.4 to 1.9 on every board). Fractional box weights would fix it at any sheet size.
- `digits-steel-sheet.png` has the least source resolution (176 px of glyph height; brass 206, the rest 244+): the first
  to regenerate if a cut above ~128 rows is ever needed.
- check_meniscus.py decodes every `digits-*.png` (now also the -100 cuts) though the AMOLED side only reads the 64-row ones.
- Past the liquid's edge (`wallWet` < 1, 2026-11-10): rear ticks fade there (`wetT`), rear digits still do not (sprite
  run kernels MODE 1-3 take no row scale); only a digit tall enough to reach the wall band shows it.
- Tick heights count from the silhouette, so a thick wall hides `glassWall` px of every rear tick (claret: 25 px tick,
  10 px wall). Count them from the bore edge?
- Legacy presets pin `wallWet` 1 whatever `glassWall` (claret 10 px, olive-white 9): the optics give (n − 1)·r / wall.

## Stacked tubes (2026-11-10)
- `npm run check:presets` fails on HEAD: tsc writes `.cache/check-presets/sim/tools/check-presets.js` (it imports
  `../../spec`), the script runs `.cache/check-presets/tools/…`. The compiled file run by hand passes.
- The sim dev server (5190, up since before the edit) kept serving the old `spec/layout.ts` after it changed (new export
  missing, page dead until vite restarts); `sim/src` edits were picked up. Vite does not seem to watch `../spec`.
- `tubeStack` / `tubeGap` are per preset like `hoursY` / `minutesY`: loading a preset un-stacks. Glued rods are the
  watch's, not the look's: a device-level setting (NVS next to `demo`, sim board bar) would survive presets.
- The stack is always centred; no offset (rods glued off-centre).
- Stacked at 0 mm the sim's leather still leaves a 4 px seam between tubes (`slotPad` -2 per slot).
- check_board_render lcd316 320w8-8-8+t3: malt 1 px at 16 > 12/255 on HEAD too.

## Desk housing (2026-11-13)
- LCD-3.16 mm/px: the Waveshare drawing gives AA 26.40 × 67.65 mm → 0.0825 mm/px, but `spec/layout.h` uses 0.0912
  (nominal 3.16" diagonal). tubeGap mm and every "mm on the glass" are off by ~10%. Caliper-check, then fix
  PX_SCALE_NARROW / PX_PER_MM. See docs/lcd316-mechanical.md. (Taken: LCD_MM_PER_PX 0.0825, confirmed with a ruler.)

## LCD pitch 0.0825 (2026-11-13)
- At 320 rows a tube wider than 9.3 mm no longer builds: render.cpp `SPRITE_CELL_H >= 64 * PX_SCALE_MAX` (100-row cut,
  k <= 1.5625), then MarkPlan int8 rows (TUBE_HEIGHT_MAX <= 127) and tiles.h TILE_MAX <= 32. `320w10-8-6+t3` (the
  board's build, README / flash.sh / e2e.sh examples, STATUS) is refused at compile. The sim, boardtag.py and
  check:layout (MM_TAGS 10-6, 10-10, 10-8-6, 10-f-10, 6-6-9.5 at 320) still take 3 to 10 mm at every row count: a
  per-rows mm max in parseRes / boardtag, or a taller sheet cut + int16 MarkPlan rows + 64-bit tile masks.
- Today's px on the board (old "10-8-6") is ≈ `320w9-7.2-5.4` in true mm.
- lcd316@320 narrow is now px scale 1.006 > 1, so it takes the 100-row digit sheets (~+1 MB flash) for 0.6 % upscaling.
  A threshold with a margin (e.g. > 1.02) would keep the 64-row cut there.
- glycerol-dark now misses parity on lcd316@320 narrow (182 px > 12/255, worst 124) exactly as on amoled191: its tube
  is 54 rows again, the same known gap (Boards / native LCD canvas). The 1-2 px at 16-17/255 class moves between
  presets with the scale (240: 1, malt-big, glycerine; 288: cryo; 256 lost bottle, mercury).
- pio here: pioarduino 6.2.0.post1 is back in ~/.platformio/penv, so env lcd316 dies on `SCons.Tool.FortranCommon` (see
  New-machine setup; the 6.1.19 pin did not stick).

## Linux machine setup (2026-11-13)
- Port 5190 is held here by the user's `hub` (node hub.mjs): run-sim's "curl 200 → reuse" would screenshot Hub, and
  vite's strictPort start fails. The check should look for the sim (e.g. `window.sim` / page title), or move the port.
- npm 11 `allowScripts`: esbuild's postinstall is not approved in sim/; vite works without it (platform binary found).
- FreeCAD is gone from Ubuntu 26.04 apt: snap (tools/setup/linux-sudo.sh).
- agy (print mode) for shopping links: in `--mode plan` it stopped after its progress notes. When resumed, most URLs
  were 404 or the wrong product, and it presented "verified specs" it had invented. Always re-verify its links
  (WebFetch) before passing them on.

## WSL CAD setup (2026-11-14)
- `cad/desk/housing.py` test-strip labels use `Text()` with the system default font (here fc-match Arial → Nimbus
  Sans): teststrip.stl/.step differ per machine (volume 23670.89 vs 23670.55). Pin a font file in the repo.
- Every rebuild rewrites the STEP header timestamp → 4 spurious diffs. Strip / fix the FILE_NAME date on export.

## Desk housing v2 concept (2026-11-14)
- Rod ends: the flat-cut half-rounds will read as cut bars, not as tubes (the renders draw domed test tubes). Try a
  polished 30–45° bevel on a scrap piece, or clear SLA lenses with domed ends.
- Concept renders: codex follows a clay massing view (`cad/desk/concept/`) for the shape, but drifts on the tube
  position, the tube ends and the digits. Check every render against the clay.
- Tilted housings (wedge 20–30°, yoke): fizz keeps rising along the tube when the face lies back (user, 2026-11-14).
  Try `fizzEdgeRise` / `fizzFlatRise` at 30° and face-up before touching code; then a fizz pass if they don't cover it.

## Desk housing smooth shells (2026-11-15)
- tilt15 USB: cable through a rim notch for now. Later (user): a USB-C breakout or panel socket in the back wall.
- tilt15 board height is set by the MOGOOD adapter's box (12 × 7 × 21). Set it from the real right-angle plug head.
- Rear magnets: 0.51 of wall round the holes. Steel discs or local bosses would allow R7 cavity corners (~0.5 less depth).
- Rod ends have 0.1 play per end; 0.11 off already collides in the model. Jig or more end play if prints come short.
- Upright USB hole (15 × 8.5 R4.2) leaves ~0 for a square 12 × 6.5 overmould. Check the real plug, or R3 corners.
- Ceiling joins (R2, R3) pass 45° over ~1.4 mm. Sharp joins if the print sags there.
- `smooth.py` rebuild takes ~50 s and rewrites STEP timestamps, as v1 does.
- Logo light: addressable RGB (SK6812 / WS2812, 2–3 behind the letters) instead of warm white: match the liquid
  colour, time of day, charge state. One free GPIO + a small firmware addition; ~1 mA each when dark. Pin not checked.
- Oval shell: only 2.88 of face between the slot openings (thick centre wall × 45°). Steeper inner bevels widen it.
- Oval ceiling bridge is 14.45; a taller taper shortens it.
- Preview STLs facet the R6 edge; a finer tessellation for renders only.
- Small front logo: only 2.2 between the wall and the adapter on upright; rods sweep past at |x| ≥ 6.2. LEDs beside the adapter.
- A slot coupon for upright / tilt15 printed standing like the shell (the v3 strip prints face up).

## Desk housing roly-poly (2026-11-15)
- Magnetic breakaway USB-C tip in the back socket: the cable snaps off when the clock is rocked. Data not guaranteed.
- Wireless charging: the coil's place is taken by steel ballast on a curved underside. A coil in the back wall?
- Staggered tubes (one lower, both shorter) need a per-tube offset along the axis + a shorter tube in firmware. Dropped.
- Study's alcove flare: its ~1 mm shoulder and the crease at the upper sides force a wider inner flare in CAD (thick wall under the logo's left end). Smooth the flare in the study.
- Belly logo at x 32: its right end is turned 51° from the front. 12 mm letters at x ~31.5 keep it at ~46°.
- `ThruSections` default degree → invalid face after a STEP round trip; `SetMaxDegree(3)` fixes it. A pole vertex closes cleanly.
- Pole-vertex loft leaves a ±0.25° closing cone; a degree-2 cap would remove it.
- OCC's integrated volume is unreliable on lofted faces (track A's checks and `housing.volume_common` use it).
- Fore-aft limit needs the crest seen from the rest angle, not the first decrease from upright.
- `rolypoly.py` takes ~8 min; cache the lofts.
- Trim: tungsten putty instead of the high segment on the bulkhead; or cure the cast with the cup tilted so its centre sits right.
- Stick-on segments standing on edge pack denser than flat (not tried).
- Flat-cup tip crests are broad and faceted (ranges in the report); a finer support-function method would tighten them.
- Service loops as a CAD sweep once the plugged board and the leads are measured.
- Fore-aft crests move ±0.2° with tiny mass changes (faceted mesh): read the limits to ±0.3°.
- `report.txt`'s first line still says "round 2".
- OCC booleans on near-coincident faces (logo roofs): a roof starting exactly at the skin leaked the STL; a fuzzy cut (1e-4) works. Reuse for pocket features.
- Slicer check as a repo tool: OrcaSlicer CLI + generic profile + G-code reader (recipe in `docs/desk-housing-reviews/6-rolypoly-slicer.md`; scripts were scratch).
- Door opening's top edge (29.5 mm) is held by trees leaning in over the alcove; an arched or 45° top inside would print without them.
- Orca prints `Not precalculated Placeable areas requested` on the body's tree supports; not looked into.

## 2026-11-17 setup audit
- `sim/` locked dependencies: `npm ci` reports two high-severity advisories; review separately from workstation setup.
- pioarduino debug registry ZIPs are metadata; resolve with the platform installer and register its binary package to preserve the documented canonical paths.
- Smooth shells' STLs (upright, tilt15) carry two zero-volume specks each near the top (x ±22, z ~101 / ~97): mesh export artefacts; slicers ignore or "repair" them.
- Bambu Studio flatpak: blank web dialogs, WebKitWebProcess at 100 % CPU. Cause: `cache-12` fontconfig files in `~/.cache/fontconfig` (written by Chrome / Playwright Chromium) loop the runtime's WebKit (OrcaSlicer #16576, BambuStudio #12414). Fix: move the dir aside (done 2026-11-17, backup `~/.cache/fontconfig.bak-2026-11-17`); returns after the next Chromium run. Durable: a FONTCONFIG_FILE override for the flatpak without `/run/host/user-fonts-cache`. The WEBKIT_DISABLE_* overrides set first did not help.

## 2026-11-19 smooth shells: slot land, flared logo pocket
- Oval report still prints the cut-style `recess` and `bow ... inlay` lines; in stencil style the recess lies inside the pocket (no-op).
- Oval pocket is 3.36 deep, stencils 1.9: the stencil sits 1.46 inside the mouth; an oval-specific thicker stencil would fill it.
- (`to-print/oval-teststrip.stl` refreshed by the parent.)
- tilt15 side pocket's mouth (30) is longer than the inner side flat (~24): it runs into both cavity corner rounds (short straight notches, 2.88 wall by the R5). A smaller side logo would keep it in the flat.
- Desk A2: a 15° printed shoe under the existing oval print would show the leaning look and tipping in hand within an hour, before CAD (Fable).
- Desk A2: steel lid / low ballast (roly-poly's steel shot) would give the leaning shells stone-like heft and ~5° more tipping margin.
- Desk A2 pebble: a lip over the rods' outer sides against moiré (the other chat's moiré work) — user unsure, parked; the round lip (A) could grow into it.
- `images/schleiferbock-logo/r.sh` hardcodes another session's scratchpad path for its temp HTML; use `mktemp`.
- `logo-stencils-pebble.txt` says the pebble stencil is "1.60" thick; it is 1.6036 (pocket depth less 0.1). A plate rebuilt from 1.60 misses the E+H one; `schleiferbock_stencils.py` reads it from the STEP.
- Schleiferbock SVGs: the ear bar is ~0.1 mm at its root at 13 mm logo width (the stencil script strokes it to 0.30); widen it in the SVG/generator instead.

## 2026-11-24 pebble C relief (F5 / F9 / W)
- F5/F9 (tangent-plane envelope, relief.facets): on the near-cylindrical flanks, the far tilted planes undercut the near ones. A k-nearest cut-off makes cracks, and a distance penalty makes scalloped, scaly edges and vertical strips. F was later rebuilt on W's construction with lifted vertices. That leaves small rounded humps where the chords dip under the -0.1 clamp (F9 ~7% of vertices, on the dome). A larger vertex-lift floor, at least the full chord sag, would remove them but raise the median depth.
- pebble-C-shell.stl has zero-area triangles at the top (x ±2.27, z ~107) and 0.01 mm² slivers at the back cable notch's ceiling (z 6). They are harmless, but they need area filters in overhang checks.
- relief_c.py caches the refined base in concept/ovaltilt-sketch/out-coupon/relief-c-base.npz (~24 MB, untracked). A run still spends ~4–8 min on the convex-hull depth test. Cache the depth too, or use a cheaper outer test.

## 2026-11-24 pebble C natural relief (N1 / N2 / N3, relief_natural.py)
- A raised quartz vein (0.2 proud, oblique round the body) would be a strong pebble cue for N2; not tried.
- The lifted skin dips to 0 over the logo pocket (wide 8 mm dish) to keep its 1.3 skin for the glow. If the dish shows on the print, lift the pocket floor in CAD instead.
- N1's ripples (0.02–0.05) may read as FDM ringing; `rip=(0, 0)` in VARIANTS turns them off.
- Depth budget caps scar width: at 0.7 total relief a scar wider than ~9 mm on the R30 flanks is no longer concave. Bigger scars need a deeper budget or a thicker wall.
- relief_natural.py caches the hull depth (out-coupon/relief-c-natural-depth.npy): a build takes ~3 s. relief_c.py could read the same cache.

## 2026-11-25 pebble logo LED hotspot (side note)
- Schleiferbock "sparks" slits (0.3–0.4 wide in a 1.6 stencil) will pass little light under any indirect/diffuse logo lighting; they need a thin mask zone (Fable).

## 2026-11-26 seam coupon (plate _13)
- Slicer CLIs drop a changed project setting unless it is also listed in `different_settings_to_system` (OrcaSlicer 2.5.0; seen with `wall_sequence`). Per-object keys in `model_settings.config` are taken as is.
- Bambu Studio's flatpak slices from the command line (`flatpak run --command=bambu-studio com.bambulab.BambuStudio --slice 1 --outputdir <dir under $HOME> plate.3mf`, ~1 min for plate _10): use it, not Orca, for slicer checks. It sees only $HOME, not /tmp.
- G-code readers: `; FEATURE:` is not repeated when the next object starts in the same role; find loop starts by travel moves (`seam_coupon.py check`).
- OrcaSlicer's "inner-outer-inner" with Arachne came out as outer-first on the shell; not looked into.
- `make_plate.py` could paint the full shells too: cavity wall in the slot and notch zones, edge routes in the foot and dome bands; plus a seam blocker over the front as a safety net (untested).
- Seam route finder works on y(x) of the back contour: fine within ~0.45 of the half width, artefacts on the shoulders.
- The coupon STLs differ only in the id notches (5 MB each); one STL plus notch modifiers on the plate would do.

## 2026-11-26 simplified Schleiferbock stencils
- Stencil glow previews blur by a guessed 0.3 mm; measure the real spread from a photo of a lit stencil behind the 1.3 skin.
- `schleiferbock_stencils.inscribed_w` caps at 4.0 (search limit 2.0): wrong for anything wider.
- Simplified Schleiferbock stencils have no STEP (polyline apertures made the old one 9 MB); export splines if a STEP is wanted.
- Simplified goat head has no eye: an island needs bridges; in the "sparks" type it could stand on the floor.

## 2026-11-26 seam on the full shells (plate _15)
- Bambu Studio's CLI places the shells 2.00 mm off in y from make_plate's nominal position (object centre), cause unknown; `seam_shell.py check` takes the frame from the outer walls' bounding box instead.
- The pillar's inner face (and other flat CAD faces) are a few huge triangles: per-triangle seam paint cannot mark a line there. Would need a local subdivision in make_plate (keeping the mesh closed) or Bambu's sub-triangle paint code.
- W's back skin has a jagged patch at z 8–9, x −2..4 (strong +-15 deg speckle in `seam-shell-routes.png`): a relief mesh artefact, not looked into.
- Route finder: where edges are faint (W) it still wanders up to 12 mm sideways for a 3 deg edge; a higher sideways price or a minimum edge strength would give a straighter line.
- With the scarf on, the apex's last tiny loops are drawn in several pieces (many loop starts in 3 of the top 12 layers); same settings as coupon 2, which printed fine.
- Bambu Studio CLI, sliced 3mf: `--export-3mf name.gcode.3mf` takes a bare file name (it is joined to --outputdir). No thumbnails (no OpenGL from the command line), `printer_model_id` empty in slice_info, the model is kept in the file (32 MB). A single object gets no `; start printing object` labels.

## 2026-11-26 pebble board retention: fork chosen, alternatives not pursued
- Chosen and built (round D, `smooth.py`'s `KEEPER`): keeper fork + side-wall ribs; first sketch `cad/desk/concept/board-bracket/keeper_clay.py` (still two prongs). Not pursued, sketches kept beside it:
- Strap + battery tray (`strap_clay.py`): one wall-to-wall strap in the shell, the battery in a printed tray fills the gap. Fewer shell features, but a bigger part and a 58 mm bridge.
- Strap + battery on foam strips (same script): no printed part, but the hold goes through the pouch and the foam; squeeze is the size of the tolerances.
- Wedge sled on the back wall (`crutch_clay.py`): needs no shell change; borderline self-locking, bears on a curved wall.
- `smooth.py pebble` rebuilds the upright / tilt15 stencils too and touches their STEPs (timestamps only).
- `PEB_FULL_CHECKS` still places the battery on the board; with the keeper it is off the board. Move or drop its checks before turning the flag on.

## 2026-11-27 pebble round E (frame fork, wide ribs, USB slot, pocket stops)
- The model still has `hw.GASKET` 0.5 under the glass; the user assembles without the foam strips. Worked round: pads +0.7, top wedge laid out for the glass on the pocket's floor. Proper: a per-variant gasket (moves the board, port and adapter 0.5 forward; the adapter's chin clearance is 0.09 now).
- `insert_shift` / the back-shifted up move and `Rod` + `TAPE` as the board's location are model history: the board slides in along the front wall, the rods are loose. The standard "rods in the slots" clearance and `PEB_FULL_CHECKS`' sweeps still assume them; the cable path there still ends at the old rim notch.
- Plate `_17` print: a thin horizontal ridge on the body's outer wall ~76 mm up, not in the G-code. Cause open (filament / stall / Z); compare on the next print.
- `keeper_to_print.py` rebuilds the relief shells from round C's by mesh edits (notch foot filled, slot cut, ribs and stops added). Regenerating the relief on the new shell would be cleaner; `relief_natural.py` is tied to the C shell's cached base.
- Relief shells for round E have no seam plate for W (only N1, plate `_18`).
- `keeper_clay.py` / `keeper_e_clay.py` / `pocket_sketch.py` repeat the model's numbers by hand; they are sketches of their day, not kept in step.
- `gcode_supports.py` (the sliced supports reader) lives only on `rolypoly-print`; run from that worktree for pebble plate `_18`. Belongs next to `seam_shell.py` once the branches meet.

## 2026-11-20 roly-poly round 6
- Cast top lowered globally (17.9 -> 17.0) for the USB head: a level pour can't dip locally without a printed dam (a well round the head's footprint, its own fill target); worth ~0.4 mm of margin if wanted.
- Cable leaves at x -5 (port under the board's centre), not on the rocking centre line: its weight/pull leans the clock slightly; a cable bent to x 0 inside, or a hole at x 0, untested.
- Battery's way up now needs a ~0.85 mm sideways step at 1.5 mm above the seam (straight up leaves -0.07 per side): a 1 mm narrower cell (or a 0.5 mm wider seam) would make it straight again.
- Plug's sweep up into the port is geometrically the same test as the seated head (nothing of the body lies below the head's bottom); kept as a separate assert for the assembly order.
- Mass-model asserts are now collected and raised after the report is written (a failing case still fails the build, with numbers on paper).

## 2026-11-21 roly-poly round 7
- A vertical face plane must sit behind the natural surface at the slots' top-left corner, where the body has already leaned back ~4 mm: the zone ends up 2-6.6 mm recessed. A plane tilted with the front's lean (a few degrees) would need far less recess; not pursued (vertical asked).
- The printed cups carry round 6's alcove flare at their front rim: the body meets it exactly at the seam, with a slope change across the parting line. A cup reprint without the flare would let the front run smooth through the seam.
- Rods could be dropped in through the slots from the front after the board is in (8.0 into 8.1): the board's up-move would then need only ~1 mm behind its seat instead of 4.05.
- `misc` (10 g: wires, USB head, LEDs) stays at the study's (0, 8, 35) though the head moved ~1.4 forward.
- Two surfaces (round 6 for the cups, round 7 for the body) are lofted every build: ~2 extra minutes; cache the cups (they are fixed now) or load them from the STEP.
- Trim-spot placement (0.5 mm z search with OCC overlaps per step) takes ~10 min of the ~25 min build: search on the designed sections first, confirm once on the solid.
- The flat zone fades into the cups' flare over 6 mm above the seam: from the front the cup's dent reads as a small shelf at the parting line (face-views.png, right panel).
- Bad case (board 52 g) still misses the 8 mm margin (6.16) and rests on its side at ~101 deg; it now needs a third trim spot (x +20, above the other two) for plumb.
- `face-views.png`'s slot cut panel is hard to read (camera inside the cavity); a 2D section plot would be clearer.
- Closure line (ring test 2026-11-21: B = no overhang slowdown best, still a faint line): try slot tops that are not one flat z (arched/pointed), so the closure spreads over many layers.

## 2026-11-23 roly-poly round 7b (logo stencil)
- The belly turns ~33 deg across the 14 mm letters: a flat stencil floor would leave 1.0..~3.4 of skin (more than the 2.4 wall). The stencil's front follows the floor instead (flat back). A logo on a flatter spot, or a narrower one, would allow a plain flat stencil.
- The front seam boss (x 22.5) sits right behind the pocket's lower left corner: the logo moved up 1 mm. That boss 2 mm further left (at the next cup reprint) would free the logo's height.
- The stencil is up to ~3 mm thick at its centre: flare the letter holes towards the back (or paint only the front face) so the LEDs' oblique light reaches the outer strokes.
- The stencil's curved front prints as 0.08 terraces against the smooth floor; try ironing / finer top layers if the letter edges halo.
- overlap() against the whole body takes ~100 s per call; clipping the body to a local box first would speed the logo and trim checks.

## 2026-11-23 roly-poly round 8 (tilted face, pebble-like front)
- The tilted USB head's far end dips ~1.9 into the cast's level: solved with a printed cast plug (dimple). A shorter / flatter right-angle head, or the head turned to send its cable sideways, would need none.
- Battery's way in is set by its top corners against the narrowing back once tilted: the body above the seam leans fully with the face to give 0.5 a side. A 2000 mAh / shorter cell would free the lean as a pure design choice.
- The belly below the face is an S-curve (convex keel, concave waist, plane): a slightly smaller belly (keel corner at z 5-15) would calm it further, at some cast mass.
- `misc` (10 g) still at the study's (0, 8, 35): it does not tilt with the board.
- The front_check's column sampling evaluates the full section per z (slow, ~1 min): sample only the front half near the column.
- The logo moved to x 27, z 38 for its pocket's flanks and the LEDs' room; the surface turns less there: a plain flat stencil could do.
- slot_land_measure / front_thickness / land checks take ~15 min on the lipped body (many facet faces): section a local box of the front once and reuse it.
- The build stalled ~21 h once in make_body (machine asleep or heavy swap?); a per-stage timer in the log would show it.
- Trim spots are fixed x positions, so plumb comes in 5 g steps (round 8: the third moved 20 -> 18 for the nominal case, the bad case now misses by 0.02 mm): let the plan slide the last spot along the wall.
- Round 8 lets the body above the seam lean back (smoothstep to z 70) mainly for the battery's way in; at 10 deg the head needs the full lean or its WALL offset folds at the crown.
- Look: the head's round-over starts right above the slots (z 103): a soft horizontal band shows there in the clay views, and the crown is narrow in the side view. A lower slot top or a longer head would let it round over sooner and fuller.
- A cached-report mode (pickle the report's inputs) would let mass or wording changes skip the 30-min build.
- Polish (round 8): the flat's left edge still reads faintly where the left shoulder narrows (curve only ~10 mm wide there); a slightly wider left shoulder (A2L) would soften it.
- Roly-poly colourway "Dead Poly" (Totes Stehaufmännchen / Мёртвая неваляшка): black body, ivory cup (split at the seam, so it costs nothing), dark liquid with sparkling fizz, vertical remaining-time mode. In black, the logo does not glow through the 1.0 skin. Options: (a) through-cut + light inlay (REJECTED by the user: the fit line around the logo is a visible scar that is not artistic); (d) one colour change by height in the body (ivory below, black above; a single AMS swap, a crisp level line; the logo sits in the ivory band and glows through the skin as now; the body-cup seam then lies inside the ivory, less visible; needs the logo below the line, e.g. under the slots); (b) AMS logo in natural/translucent PLA (crisp, flush, but ~1 swap per layer over ~11 mm: est. ~140 swaps, ~3 h, ~80 g purge; acceptable to the user: test a coupon once the translucent filament arrives, incl. a black outer skin over a white core lit by a bright LED); (c) seam as a wave rising in front so the logo sits in the ivory cup (a design change: magnets, board way in, seam fit).

## 2026-11-25 roly-poly round 9 (wavy seam study)
- Logo in the cup: its LEDs could ride on a small carrier on the board's lower right edge (wired to I2C), so nothing is glued into the cup; the rising cup rim needs them >= 7 mm behind the letters.
- A 0.4 x 45 deg V-groove on both parts at the seam would keep the black/ivory line crisp and hide support marks and fit tolerance.
- A front rim of 28 (cast down to 15) leaves no room for a 14 mm logo between the cast and the rim; a 12 mm logo would fit there.

## 2026-11-27 roly-poly board keeper (pebble round E carried over)
- `rolypoly.py` still has the cell as 68 x 35 x 10, 1.0 behind the plate (measured 66.8 x 36 x 9.75, now behind the fork), side plugs in `board_bodies_b()`, `hw.GASKET` 0.5 and `Rod` / tape as the board's location. Fold `roly_keeper.py` into its build at the next shell rebuild.
- `battery_path()`'s way-in margin read as "the cell cannot move back"; the seated room said otherwise. Sweep margins are not fit limits.
- Not pursued: a stick with a leg behind the cell (soft lower hold), the cell upright behind the fork (centre of mass up), a smaller cell (103450), stub ribs under the cell (they block its way in), tabs on the cup backing the fork's feet.
- The fork has no STEP (built on the mesh); the fins and corners are cut at the seam plane, so a wavy seam (round 9) moves them.
- The Astra agent needs the proxy session (`gpt-6.2-astra` not found here); the keeper was reviewed by a Claude agent instead.
- `mkplate8.py`'s `LID=` slot places any extra part at (128, 205) unturned; the fork needed a pre-turned copy (`fork-print-plate.stl`).
- `rolypoly.py`'s trim spot at x 27.5 touches the moved cell (0.00); re-place the spots when the keeper is folded into the build.
- Roly-poly USB-C slot: the new bendable extension is not modelled (socket end's length, plug's depth under the port, cable); the cast plug's dimple and the head / cable dummies are the old right-angle one's. Model it in `rolypoly.py` with the measured cable, and cut the cup without the notch there instead of the hull fill.
- `cup-rock.stl` (round 8) carries two zero-volume slivers at the bottom pole.

## 2026-11-28 plate `_20` spaghetti (grey print)
- `mkplate8.py`'s template gives the roly-poly body auto tree supports (one trunk to the crown, twigs to the slot tops: plate `_20`'s failure); manual + enforcer only on the merged plate (`mkplate_merge.py ENF: / SET:`). `_19` / `_9` body plates and `rolypoly.py`'s build sheet still say auto.
- I first switched the body's supports off altogether (read the twigs as needless); the user: the slot tops need them, as on the pebble (dent). Check what a support is for before removing it.
- Pebble plate `_18` (main checkout): its tree stands 88 mm with branches 5.6..8.4 across; on `_22` it got 2 walls and branch diameter 5. If it fails there too: a printed-in breakaway post in each slot instead of a tree.
- The grey pebble's centre bar shows shifted layers in its upper half (photo `15-37-32.jpg`): it stands free until the slots' top ends.
- `gcode_supports.py` counts islands by bounding box; a leaning branch reads wider than it is.
- Roly-poly cast plug: no pocket for the straight USB-C plug head (see the handoff's "Open").
- `roly_keeper.py`'s fork still checks against round 8's right-angle USB head dummy.
- Bambu Studio's CLI prints the global support settings in the gcode header even when an object overrides them.
- build123d's `Shape.scale()` scales about the origin even after a `Pos` move: the first logo filler sat 1.4 off. `gp_Trsf.SetScale(point, f)` instead.
- `rolypoly.py` still cuts the logo pocket and exports the stencil; the black body closes it in the mesh (`roly_logo_fill.py`). Drop pocket, stencil and their checks at the next shell rebuild if black stays.
- Roly-poly USB opening is a copy of `PEBBLE["USB_SLOT"]` (11 x 5.5), not an import; it goes stale if the pebble's changes again.
- No roly-poly-only body plate now (`_19` deleted); `mkplate_merge.py` needs a base plate.

## 2026-12-01 roly-poly lower ribs (plate `_25`)
- `gcode_supports.py` prints nothing (exit 0) on a one-object plate: the gcode then has no "start printing object" labels. Fall back to one object.
- The cell has nothing behind it now (fins gone): if it rattles, a foam pad on the back wall.
- `translucent_logo_coupons.py`'s note "ROLY_STL = rolypoly-r8-body.stl on plate _22" is stale: `keeper/body.stl` changed (lower ribs; the logo area is untouched).
- `rolypoly.py`'s trim spots at x 17.2 and 25.7 touch the cell (now 3.7 further back).
- `mkplate8.py` gives the cup auto tree supports (thin twigs in through the rim) and turns the cast plug by its largest face (with the channel: onto its handle); `_26` was fixed by a scratch post-step (enforcer + tree(manual) on the cup, plug handle up with supports). Put both into `mkplate8.py`.
- `rolypoly.py`'s trim plan puts a trim-layer segment where the cup's USB socket end now lies; re-plan the trim with the socket in.
- `rolypoly.py` still models the old right-angle head (21 long) and a straight cable to the old notch; the measured 90 deg extension (head 16.1, ribbon ~70, socket end 24) lives only in `roly_keeper.py`. Fold it in at the next shell rebuild.
- `roly_keeper.py`'s other checks (fork, ribs, cell) still use round 8's head dummy (21 long, a superset of the measured one).

## Edge shade (2026-11-19)
- liquidThin: no visible effect on the board's look (glassWall 10, wallWet 0.79, user 2026-11-19); unchecked.
- Edge shade where the lens cannot stay with the push (`!shadeSrcOk`: a drawn row shown on two rows with different
  factors, e.g. lens -0.4 / curve 0.6; -0.2 / 0.2 at ~55-66 LCD rows): strip lens + strip pass, no change record. A per-row factor in the push
  (turn_rows) would keep it deferred.
- After flash-win.sh the board stayed in ROM download mode (stub running, app silent); `esptool --before no-reset
  --after watchdog-reset chip-id` started the app without BOOT + RST (port ACM0 -> ACM1).
- The board went silent right after a ~2 min bench of the first edge-shade build (shade at 0.6 for half of it), after the
  bench's restores: USB serial up, no reply, esptool's USB reset "No serial data received" / RTS ioctl EPROTO. Cause
  unknown; not reproduced (cf. 2026-11-06, silent right after bench.py too).
- The board's look before this flash was not the brief's saved look (subtle-soda with 9 changes, 42 keys off); both
  JSONs are in the session scratchpad.
- `npm run check:presets` still fails on its path (KAIZEN 2026-11-10); the compiled file run by hand passes.
- `-DAB_COMPARE` lcd316 build fails in toolchain headers (functional_hash.h: declval / __void_t) on the edge-shade parent too (2026-11-20); the main.cpp AB top-strip call now passes frameLayout.yH, compiled unchecked.

## Edge shade folded (2026-11-20)
- effectTable (hard-edge glow table) is keyed on gen / H / lightK only, not the palette's light (`pal.light`): a light
  change at a constant lightK keeps the old rows' glow. Unshaded rows still (shaded: keyed on pal.ver since the review;
  check_shade_frames palette, 523 words on 438ccc9).
- `x` (compare-device) renders the strips without the push's lens map (strip lens + postShade): the spare-row path of
  the push (lensMap) is proven on the host only (check_board_render --tiles --push-lens) and by PUSH_VERIFY.
- Sim throughLiquid (float) and the firmware's (integer) can disagree on the floor's direction where the luma
  difference is ~0; on shaded rows that happens more (26 px on cola, AMOLED), so the sim takes the firmware's integers
  there (throughLiquidM). Unshaded rows keep the float path (edgeShade 0 byte-identical).
- Worker stack free fell 1036 -> 952 B with the fold (buildShade's conflict flags on the stack, larger kernels' frames).
- Spare rows still cost ~0.2 ms a core on the user's look (2 rows: a PSRAM read, the shade, a copy); a band-time copy
  from the tile into a third (internal) slot would drop the read, at ~6.5 KB internal a lane.
- The contrast floor's direction on shaded rows is restored only where the shade made mark and pixel one colour (d = 0);
  a small nonzero d whose sign the quantisation flipped keeps the flipped direction.
- Lens row maps: firmware float32 + powf (newlib on the board, glibc on the host), sim doubles. A strong lens (1 / 3)
  places rows differently on the host at edgeShade 0 (963 px > 12/255, user1120-lens1c3); the board agreed with the sim's
  double map on the user's look where a float32 emulation did not. A double, powf-free map on both sides would settle it
  (changes the firmware at edgeShade 0).
- Rod profile: digits cost +0.7 ms a core on the user's look (sprite texels shaded one by one on nearly every row); a SIMD
  multiply of the colour lanes in pieBlend would cut it.
- Perceptual edge shade: the ray grid (ROD_RAYS 8192) is not converged to the last code: vs 65536 rays ~15% of looks have a
  row 1/256 apart (rounding ties; 32768 still differs). Harmless; a finer grid costs rebuild time and 128 KB PSRAM a step.
- Edge shade floor off the body: the folded framebuffer cannot tell a body pixel from a highlight that shades to the same
  565 (Astra review 6 item 2: 4a69 vs 2124). Exact output needs shading deferred on those rows until rear marks are done.
- Edge shade rebuild 5-8 ms a tube (PSRAM ray table + rodInner); an internal-RAM table or fewer groups would cut it.
- NVS migration covers v31 -> v32 only (main.cpp paramsLoad, static_assert on the CRC); a general per-version field map
  would carry looks across every schema change.
- Edge shade: the generated ray tables put 128 KB a rod in the image (flash time); rodFold still runs at boot (~ms).
- Fizz parity: the legacy settleFoam packing tests contacts its last sweep left at exactly touching distance, so doubles
  (sim) and floats (firmware) take or skip a push / slide there; free-running shared jobs drift apart after ~200 steps
  (check_fizz_steps.py --sim --free). A float32-ordered landscape kernel in the sim would make them exact.
- Fizz: legacy (landscape) foam / spawn bounds are [wall + r, H - wall - r] (centre H/2), half a pixel off boreR's
  (H - 1)/2 rows and 1 px past the bore on the far wall (the vertical kernel uses the eroded disc since block 2).
- Fizz drawing has no sim-vs-firmware pixel check (check_board_render fizz off, check_render_frames never steps it, no
  vertical scenes): the vertical pop / foam veil are mirrored by reading only. Point 1's shared fizz-state jobs could feed it.
- sim blend565 (float t, unquantised) still feeds other band / edge colours; the firmware rounds t to 1/256. Each such mix
  is a 1-step parity seed that a stacked write can cross a 565 boundary with (nocturne@240f, 2026-11-22).
- The fill's foam veil is a front-glass wedge (FOAM_VEIL, linear across the band), not the fill as drawn (smoothstep,
  coverage); blick and rim veil by their drawn opacity since 2026-11-22. One model for all three would be simpler.
- Tilted fizz --free feeds the firmware frame's fizz inputs (surf, strokes, len, shift) to the sim kernel: sim drawTube
  edges are doubles (ulps off), and packing contacts amplify ulps. A float32 edge pipeline would let surfaces run free too.
- Vertical fizz: free bubbles never collide with each other (only with foam), so a pushed-aside cluster can overlap.
- Vertical fizz: a centred spring (fizzSourceSpread 1) gives a ruler-straight rope / upright file; the funnel of the art
  direction needs spread births (look decision, not physics).
- Vertical fizz: bubbles resting on a closed glass end never leave (no gas loss): a full tube or upside down fills the pool.
- check_fizz_steps job 'height + mode changes' runs the legacy landscape kernel mid-job: diagnostic only under --free.
- Point 8 (neutral blick, every preset) changed landscape pixels: byte-identity checks now take 4842d1d as reference.
- Vertical fizz frames, sim vs firmware (scratch harness, firmware state loaded into the sim, point 7): worst 148/255,
  ~2k px > 12 over 23 back-15 frames, the same before point 7: unexplained residue (placement? mask x rounding?).
- Vertical endpoint rule: stepper on the physical circle, render clamp on the drawn lens footprint (r / fizzMag rows): where m < 1 it pulls parked foam back each frame; mag rows published with the surfaces would let the stepper agree.
- fizzEndClampX computes fizzMag that planBubble computes again right after (one extra per vertical bubble per frame).
- Vertical foam: a free bubble held behind a lone foam bubble on the ridge waits for it to pop (stand pose 60 s: 44 holds >= 0.5 s, longest 1 s); a held contact that also nudges the foam aside in the surface plane would let it surface.
- IRAM_ATTR does not reach lambdas: settleFoam's (and stepFizzVertical's) lambdas link to flash while the body is IRAM.
- BLE window (lcd316@320w8-8, 2 tubes, stepFizzVertical in flash): 4.9 KB internal free advertising, min 3.2 KB / largest
  block 2.0 KB under BLE traffic; any new internal buffer or IRAM kernel breaks B1 (BLE_INIT malloc fails -> panic).
- BLE window with a central + traffic: 9-24 fps, frame-p95 up to 255 ms (live IMU, serial polls too); unmeasured pinned.
- Vertical fizz step grows superlinearly with the pool at the stand pose (fizz_bench, both tubes full): 120 -> 2.8-3.1 ms, 240 -> 7.3-8.0, 480 -> 16-19 ms
  (480 swing hits the 5-step cap, ~10-12 fps).
- Vertical foam: near-centred arrivals behind a lone ridge foam bubble escape only at the frictionless rate (e-fold m / k_w U b_x ~0.2 s); a small bounded perturbation would shorten them (look decision).
- Vertical foam (surface model): the drift gathers a layered 6-8 cap on the front ridge where the rope arrives; arrivals queue under it (stand 60 s: 118 waits >= 0.5 s vs 44 on c6e77da). Fuller-width foam (a count / life matter) or the fringe map (model point 5) would give them room.
- Vertical foam: the glide and push-back along the tube use the common fizzSpeed dt, the surface model U_i only in the plane (per-bubble U_i axially moved big ones 1.46x fizzSpeed dt down, past the stand job bound).
- Desk-view lid: sprite digits take no band (step-8 look decision), so under the lid they draw dry over its wash and its front rim (the line passes behind the digit); bitmap digits and ticks composite through it.
- Desk-view lid: surfaceBlick is the side view's mid-band patch; the spec's thin crescent at the back rim is not done.
- Vertical fizz perf (bit-exact pass, 2026-11-22): ~1 ms for the board look is not reachable without a behaviour change: the
  bubble loop alone is ~0.6 ms (~1000 cycles a bubble: 2 roots + 2 divisions on the wall, ~50 / 33 cycles each), the packing
  ~10 placements per foam bubble a step (3 fixed sweeps of a jammed cap). Levers left that change bits: fewer FOAM_RELAX
  sweeps once nothing moved, k shared between the drift and its target (one root + division a foam bubble; the board may fuse
  the two copies differently), reciprocals for the clamps' a / sqrt.
- Board-only last-bit differences: restructuring settleFoam's placement (target bound before the support) moved the board's
  madd.s contraction (X sequence: first 238 frames identical, minutes tube from frame 239; host x86 --fma: the board look
  from frame 25); host contract-off stays bit-identical. Pinning contraction per expression would make such rewrites provable.
- Shared ~/.platformio/packages-lcd316: concurrent agents' hybrid lib rebuilds break each other's links ("file format not
  recognized", missing partitions csv); a lock in flash.sh / pkgdir.sh would serialize them.
- check_board_steps across a lib rebuild: same source, other elf; compare A/B only from one build environment.
- Packing with ~40+ foam a tube (fizz_bench 240 / 480) stays superlinear: contacts per foam bubble grow with the pile
  (240: ~16 placements a foam bubble a step); a gather costs ~1100 cycles (grid range scan, PSRAM lists).
- Desk-view lid fizz: sigma_y under the lid is the mid line's row slope (the ring), the dish's own rise toward the side walls is not published there.
- Desk-view lid: the closed-end transition shrinks the lid over 2 R tan tau of fill (a geometric stand-in for the plane meeting the end glass, not a volume model).
- Board vs host fizz state (`X` state hashes, seqhost-style host build, contract off): equal through frame 119 of 350 on the board look and the lid fixture, then the hours tube differs in X's pitching phase (2nd foam wave). Unproven cause; likely newlib vs glibc libm in physics.cpp (asinf / cosf / sinf of the contact leads and tilt) - a libm-free physics path would settle it.
- Board `X` strip hashes never matched the host's (the render's pixel kernels keep madd.s); only the new state hashes are host-comparable.
- check_board_steps.py is a board A/B tool; a --host mode (build the seq harness with the board's X seed, compare state hashes) would make the host == board check one command.
- Vertical fizz perf after part C (lid look, stand, lcd316@320w8-8): 2.25 ms a step (target 1.2). FIZZ_PROF split: bubble loop ~770 us (165 bubbles, ~4.6 us each), settle ~1260 us for ~20 foam (prep / box bounds ~320, glide + drift ~360, sweeps ~585: ~54 contacts, 63 gathers), ~60 us a foam bubble a step for ~8 placements - far more than its arithmetic. Unexplained: profile place() / fizzEndLowBox per call on the board next; candidates an internal-RAM AoS foam slot (7 PSRAM arrays a placement), settleFoam's lambdas in flash, or one fizz step per frame (dt = the frame's steps).
- Vertical foam: a monolayer raft stays in contact (m = r1 + r2 + 0.5 margin, arrivals keep compressing it): ~6 parting placements a foam bubble a step on the lid look; physical, but every one costs a full placement.
- Sim side-view frame geometry (capShape, edgeX / wallX / edgeXL, xe, xs) still doubles, rounded once into the lid's float32 rows: non-lid vertical jobs' independent pipeline still drifts (steps 203-433); a float32 port in render.cpp's order would close it.
- libm: host glibc 2.39 tanf != correctly rounded tan (the sim's fround(Math.tan)) on ~0.1 % of floats in +-90 deg (2.16 M of 2.14 G); lidSlope / lidEnd tan per frame can differ by a last bit sim vs host (and newlib on the board); none seen in the lid jobs.
- check_fizz_steps --sim with -mfma -ffp-contract=fast forced onto the harness (CXX wrapper): SELFTEST rebuild fails 8 (fizzBodiesFor row / level not derived, slots at |y| ~ a); the tool pins --sim to contract off, the lid code is not involved.
- Board crash triage: a task-watchdog abort (IDLE0 starved > 5 s) prints a backtrace in the hot loop and a stale EXCVADDR; `f` could report render0's longest step so a seconds-long fizz step shows before the panic.
- Full-monolayer settle (~50 jammed foam right after an end opens over a pile): ~6.3K placements a step (host 0.46 ms, ~0.2 s on the S3) for ~0.5 s; a cheaper jam rule (seated pairs skip the parting) would smooth it.
- fizzBodiesFor's geometry rebuild clears FIZZ_C_BURST (contact = 0): a popping bubble then settles as foam for its last <= 0.3 s.
- check_fizz_steps: the board/host settle cost ratio (~250-500x on the drain) is only inferred from frame logs; a FIZZ_PROF placement counter on the board would pin it.
- Drain start with ~150 live bubbles: one 77-142 ms frame (stranded-foam bursts in one step at retract 0.03-0.08); spreading the bursts over steps would hide it.

## perf-cheap (2026-11-24)
- IMU: QMI8658 at 500 Hz ODR, no LPF (CTRL5 0), read once per 20 ms step: the rest noise (~0.4 mg, 1 mg `i` resolution) is
  the full 250 Hz band aliased. The chip's accel LPF or averaging the samples per step would cut it ~2-3x at no lag cost.
- Vertical watch flat on its back: angleRest = min(1, 2|g_inplane|) atan2 of the in-plane noise: ~0.2 deg p2p of edge skew
  from noise alone (now held by quantHyst; the rest pose itself is arbitrary there).
- Lying on its side (along ~0.06 g), the vertical watch's free slug slides along at rest (reading 0): the minutes tube redraws
  every frame for real motion, not noise (the board's pose during the 2026-11-24 benches).
- check:presets (npm script) runs node_modules/.cache/check-presets/tools/check-presets.js but tsc emits sim/tools/...
  there (the script imports outside sim/): fails on a fresh checkout; run the emitted path.
- B1 changed GCC's inlining of tickPx / stepFizzTube (+256 B IRAM, no code of theirs touched): the IRAM budget moves with
  unrelated edits in render.cpp's translation unit.
- perf-cheap A (holding the physics' light / skew / back tilt, reverted in 338b7ee): any held physics output feeds hard
  thresholds downstream (highlight row, wet share, the lid's end factor); reviews 1-3 found a new failure each round. A' keys
  only the palette's colours instead. The edge skew still shimmers with the IMU noise at rest (a few edge tiles a frame).
- Host checks allocate with calloc (check_board_render, check_render_frames): uninitialised PSRAM reads stay hidden. A
  0xa5-filled stub changes what they read but cannot detect the read itself (review 2); valgrind / MSan on the host
  harness would.
- 9 mm tubes (H 121): one 1/32 deg skew step moves the end rows 0.065 px (just over 1/16).
- Not done (brief B): hash only possibly-changed tiles (needs every stage's per-band inputs proven equal: palette, shade,
  edges / strokes, residue columns, mark plans, this and last frame's fizz lists, lens); ramp alpha from a phase table
  (edges are arbitrary floats per row, no exact phase key); tick / label plan memo (rear shifts, parallax floats, inkRow,
  planTicks' digitRows depth side effect: a wide key for O(ticks + glyphs) work); residue row constants (2 divisions, 2
  expand565 and 6 table loads a row); skipping frames with no input change (fizz on in the user's look: never idle).
- perf-cheap A' (review 4): a rear tick's contrast floor picks lighter / darker from the quantised backing colour, so a
  1-LSB body-row step (a held palette key) can flip a tick grey <-> black. Not reached on the user's look or cola at stand
  / flat with the board's noise (same-instant max 8/255, 0 px > 12/255 against 87f19af); a known bound.
- Pre-existing (review 4): the hard-edge glow table (effectTable) keys on pv = 0 when the edge shade is off, so with
  edgeSoft 0, 0 < edgeGlow <= 16 and edgeLight / agitation constant it can keep the previous highlight row's colours across
  a palette rebuild; its key needs pal.ver on the unshaded path too.
- The sim builds its palette every animation frame, also when paused or when the key and row repeat (review 4-sim): a
  per-tube palette cache keyed on (params, key, row) would save it.
- render.cpp contracts floating point on the board outside its fp-contract=off regions (only the fizz stepping, capShape,
  drawTube, the lens / rod maps are pinned): the LCD build fuses highlightTop's yc - yc * sinf(...) into msub.s while the
  host checks build -ffp-contract=off (review 5: H 72, highlightH 11, light 34.28989 deg: row 10 on the board, 11 on the host).
  Pre-existing; the `x` dump's HITOP line covers replay. A whole-file pin (or -ffp-contract=off for the LCD) would close it.
- edge-ends 2026-11-25: after the lcd316 app flash (flash.sh -> flash-win.sh, /dev/ttyACM0), the board stayed silent (no
  reply to `v`) until `esptool chip-id` reset it. Then it booted normally. flash-win.sh could finish with that reset.
- edge-ends: the NVS recovery covers a v35 blob left under an older CRC; a v34 blob left under the v33 CRC by an
  interrupted save of the earlier v34 firmware is still dropped (no board is known in that state).

## Fizz light (fizzPhys, 2026-11-25)
- Not built (docs/fizz-light/astra-model.md f): the surface's mirror image of a bubble from below (total reflection past
  48.6 deg), a brighter core where the bubble removes absorbing path (x1.3 on the centre ray in ink), a per-pixel ring
  gradient instead of the shifted core, the bubble's shadow / caustic on the back.
- No sim-vs-firmware PIXEL check exists for fizz (check_board_render and compare-device switch it off; check_fizz_steps
  --sim compares state). check_fizz_light.py compares the light kernel's numbers only.
- A black liquid has bubbleRimRows = 0 on every row (rowL / rowLMax of a zero luma): with fizzPhys 0 its rings are black
  and only the pinpoints show. fizzPhys mixes in the unshaded rim; the explicit path was left as it is.
- The view axis for the ring's cone and the pinpoint is the screen normal; the desk view's eye (delta above it, refracted
  to ~5 deg in the liquid) is ignored there, and the lid's projected x is used as the axial position.
- fizzPhys reads the pose from the last fizz step (Tube::fizzUp / sim fizzUp); a frame rendered before any step is lit
  face-up. Not in the `x` dump: a replayed frame with fizz would need it (fizz is off in compare-device).
- fizzPhys perf (2026-11-26): fizzLit is ~5.6 us a bubble on the S3 (4 inline roots, a soft-float division or two, no
  fused multiply-add in its fp-contract=off region). Left: 1 / E by rsqrt, sqrtApprox with a sim mirror, the lid's
  k B from fizzEndClampX (it computes k and drops it). The per-slot memo (every 4th frame) is firmware only: the sim
  lights every bubble every frame.
- A double in a per-frame firmware path is soft float (the Fresnel term of fizzLightFrame was most of ~0.38 ms a tube a
  frame); bench.py's cores h / m lines showed it as a cost that did not scale with the bubble count.
- `B1` on the lcd316 build of 2026-11-26 answered but `s` still read `ble off` 20 s later (heap unchanged): the BLE
  window was not checked with the 3.2 KB of new IRAM.

## Lid fill (2026-11-27)
- Not built (docs/lid-fill/astra-model.md): the fill's colour still mixes the body row (which already holds the back's
  share) instead of the intrinsic liquid colour; the near-side grazing shoulder (~2 px of strong reflection off the dish,
  mirroring the dish itself) and a mirror ray that reaches the room instead of the tube back; rows off centre scale the
  path by the chord only; the foam veil's lid branch (a popping bubble's fade target) keeps the linear fill.
- The lid's blick takes liquidHi's luma: on a look with liquidHi #000000 it is a black patch mid-lid, not a reflection.
- The back contour (0.5 px, surfaceRim) has no physical counterpart on a dark liquid over a light back (the liquid thins
  out to the backing there); it stays as the line the time is read at.
- check_render_frames has no lid scenes (vertical / viewElevation never set): the lid is covered by check_meniscus and
  test_compare_device only.
- render.cpp's inlining sits at GCC's budget limit: small additions flip blend565T / tickOp inlining in unrelated kernels
  (the lid port had to use sqrtf in lidLawBuild: sqrtExact there de-inlined a blend in the IRAM surface() lambda).
- The lid itself costs ~2.5 ms of render on the ink look (lid on 14.4 ms vs viewElevation 0 11.8 ms, fizz off, pinned
  stand pose): not looked into.
- Lid perf (2026-11-27): the per-pixel law is ~0.4 ms a frame on the ink look (two table lerps + the exp table a lid
  pixel, in flash). Levers not tried: a 9-entry opacity table per lid row, lidRow in IRAM, the row's colours from the
  band cache again. bench.py across two builds could not resolve < 1 ms on this look: the old build's base read 20.5,
  21.5 and 21.8 ms in three runs (random fizz under the lid); an in-function cycle counter (TU_MARK around lidDraw) would.
- Lid, 2026-11-27 (band + crescent): no repo check draws the light's crescent over rear marks under the lid (the port
  was checked with a throwaway harness: 144 lid scenes with thin ticks, surfaceBlick 1); such scenes also give lone
  17/255 pixels in 27 frames (ticks under the lid, float / double geometry; the same before the change), more than
  check_meniscus's allowance of 2, so they cannot simply be added to it.
- Lid: refraction of rear marks under it is not drawn (a mark on the back wall is seen ~0.6x compressed along the tube
  through the surface, kinked at the back contact line); the foam veil's lid branch still uses the old 0.5 px contour and
  the mid-dish blick.
- A clean firmware build (fresh .pio/libdeps) pulls NimBLE-Arduino 2.6.0 (platformio.ini `^2.2.3`), which defines
  `bleInUse` as src/ble.cpp does: the link fails. The working tree builds only because its libdeps hold 2.5.2. Pin the
  version or rename ours.
- Lid 2026-11-28: LID_GL_INV is 2.771412 (1 / (sin 30 - sin 8 deg)); the brief's 2.7714329 was a typo. bandMark grew by
  60 B of flash (one more division, the law's coordinate); two rearrangements to avoid it moved IRAM kernels instead.
- render.cpp's codegen is order-sensitive at the object level: one unused 3-line function near the top changes 21
  function sizes (IRAM kernels by +-1..16 B); the same function at the end changes none. "IRAM byte-identical" is not a
  usable acceptance test for an edit; callee sets and section totals are. Tube::fzLidUnused is a dead member kept
  because removing it shifted the Tube's layout (IRAM +60 B, stepFizzTubeK +68 B).
- A non-popping foam bubble under the lid differs sim vs firmware by 1-5 disc-edge px beyond 12/255 in a throwaway
  harness (the same on dd0e5bf; none with the lid off): probably the masked bubble's 1/4-px position against the bright
  tube back; not chased.
- Foam's k rule under the lid (fizzLidK) still scales depth by the un-eroded z_R = sqrt(R^2 - y^2) while the lid's
  height per row is now the thick-glass k (sB - sF): an approximation away from the centre row.
- check_*.py --reference with a render.cpp older than the thick-glass lid needs that commit's lid_law.h beside it
  (fizzSinCos moved into lid_law.h).
- Exact foam optics not built: the image through the surface is an ellipse (axial semi-axis a r_b), and a bubble at the
  front glass is seen through the wall, not the surface (below e ~34 deg at tau 13); one round disc and one pf for all.
- Thick-glass lid, the silhouette row (b = Ro, the outer surface grazed): its front line steps against the next row by
  ~Ro c_o tan delta (1 px on the stand; 27 px at delta 75 deg, i.e. a near top view with wallWet ~1). Sample the row
  inside its pixel (b <= Ro - 0.5) or average over it. check_lid_law prints the delta 75 deg step, no limit.
- check-meniscus' tau sweep: worst frame step 16.45/255 against the 17 limit (tau -44.95 deg, e 20): 0.55 of margin.
- Board A/B of the thick-glass lid against 9c46fdc not measured (the agent's baseline flash was not permitted);
  steady state on the user's transparent look, new build: ~44 fps, render 21.1 ms, 86 + 91 bubbles.
- Lid warp perf (Astra review 7, suspects, not measured): the board went ~40-42 -> ~38.6 fps on the user's look with
  c2ea5df + c7d4e0d (cores h 19.4 -> 21.0, m 16.9 -> 18.2 ms). Suspects: the wet share rebuilt every frame under a
  lid (its cache disabled), more columns on the glyph ramp path + offMax-widened planning, bandVeil's q x dens per
  pixel, 17 quadratic samples per row on a re-key. Price each with a -D switch in one build.
- Lid warp, ticks: whole-px destination mapping only (no fractional coverage as the glyphs have): a thin tick under a
  strongly compressed lid can snap a column frame to frame.
- Lid warp, per row: the along-tube offset is per column (u_c on the centre row); the side rows' own distortion through
  the steep side meniscus is not modelled.
- Foam at the meniscus (docs/fizz-meniscus): fizzLit counts an exposed surface as lit past the escape cone (Astra Q3b);
  the bubble masks round x to 1/4 px (vs the sim up to ~124/255 on overlapping foam at fizzPhys 1; pre-existing);
  not built: the double image near the front line, foam faded with the lid's presentation; squashed foam is drawn
  analytically (off the mask path): its board cost unmeasured beyond the frame-rate reading.

- Floating foam (fizzFloat, docs/fizz-meniscus/brief-impl2.md), not built: front foam's placement vs its physical wall
  image (drawn ~0.5 r high, astra-model2); bright rings overwrite the meniscus underside band (fizzEndClampX's veil
  exemption k 1 under the lid); two-route double images; raft elevation.
- fizzFloat's mm/px: DESIGN_MM_PER_PX (0.083) gives board-look-7's classes b 0.33..0.83 at G 220; Astra's G 220 table
  assumed ~0.157 mm/px (b 1.17..2.96, ~G 790 here). Calibrate G by eye.
- fizzFloat: a resting parked bubble whose render target (lens-squashed support) sits above the stepper's has act just
  under 1 and re-evaluates its shape every frame (lidFloatShape, ~1-2 us on the S3): snap or cache if the board shows it.
- fizzFloat under the lid: the cavity keeps today's pivot (Astra's c_s at sF 1); at sF 0 (the wall route) its waterline
  drifts ~0.34 r from the wall image's (review M2). The side chart (no lid / home edge) pins it to today's disc top.

- Ticks under the lid drawn per run of the mapping (TICK_RUNS_MAX 3): MAX_TICK_SEGS sized for 3 runs on every tick
  (~15-20 KB PSRAM a tube at boot); only ticks near the front line's fold use more than one: a per-layer budget would do.
  With tickEmboss two runs 1 px apart read as one wider mark (emboss fills the gap; board-look-7 e 50: 11 px vs dry 6).
  Pre-existing on f102c80: check_board_render glycerol-dark 182 px > 12/255; check_board_render --res 320w10-8-6
  --tubes 3 does not compile (static asserts: SPRITE_CELL_H, MarkPlan; pio with boardtag's flags: tiles.h too) - how is
  the 10-8-6 board built?; test_compare_device at viewElevation 50 fails its "limit act -> 0+ (0 dome)" line.

## 2026-11-22 pebble digit fonts 12/13 (cave-digits)
- make-digit-sprites.py splits on empty columns only: overlapping-but-separate glyphs (cave-ochre 7|8) needed a manual connected-component repack; cut by components instead.
- digit-sprites skill: paths say /home/andrey; codex image_gen returns ~3:1 even when asked 5:1 (harmless).
- Sprite digits under liquid lose narrow counters/notches (3's notch, 6's opening fill in) — not the shadow (digitShadow=0 same); any sprite font, default preset @ lcd316 320w10-8-6 (2026-11-22). Check the wet-digit path.
- `pio run -e lcd316` with `boardtag.py flags 320w10-8-6 3` + -DTUBE_COUNT=3 (the board's tag) fails static asserts at d471f2d, firmware = tilted_rise b5222ad: SPRITE_CELL_H vs widest tube (render.cpp:1018), MarkPlan int8 rows (render.cpp:3275), tiles.h:58 strip rows. Either flags differ from how the board was built, or the config broke since 11-04.

## 2026-11-30 branch integration (Astra review of the merges)
- `firmware/tools/check_render_frames.py` (~178): the every-font grid stops at font 11; fonts 12/13 (ochre pebble/stroke) are not in it.
- `cad/desk/concept/rolypoly_seam_r9.py`: `--back-high` makes a directory named after the flag, then writes to another one that may not exist; parse flags before mkdir.
- `mkplate_merge.py` STL:/ENF:/SET: names go into the 3mf XML unescaped (`E&H` gives invalid metadata); escape them.
- `docs/edge-shade-session/scripts/*` (archived) hardcode the removed `watches-edge-shade` worktree path.
- `cad/desk/make_plate.py`'s template `_7_plate_roly_poly_pebble.3mf` (round 7, untracked until this merge) could be replaced by the tracked `_7_..._ringE.3mf` if their print settings agree.

## 2026-11-30 translucent logo coupons (plate `_23`)
- This machine has no flatpak / Bambu Studio (the 11-26 CLI note is from the other box); `_23` was sliced with the Windows OrcaSlicer CLI from WSL (needs `--allow-newer-file` for the 02.09 template; prints nothing, exit code = Utils.hpp CLI_*). Re-slice in Bambu Studio before printing.
- `~/.venvs/cad` here lacked manifold3d (stencil / slot / coupon scripts need it): installed 3.5.5 with uv. trimesh's path sections need networkx (not installed).
- `make_plate.py`'s STL folder was hard-coded to /home/andrey (5b0c5b5 fixed only the template): now beside the script.
- Flush matrix: Bambu's colour formula only (no measured pairs / GenericFlushPredictor); Bambu Studio's auto-calc may differ. Matte / Translucent values are diffs from BambuStudio master profiles, not the template's 02.09.01.70.
- Pebble coupon's back cut (0.02 inside the flat inner face) also trims the inner ramp near the rim, in the bottom margin.
- White and black bodies on one plate cost a change on every layer (347 changes, 157 g purge, 14 h); now all bodies black (user). The black -> translucent purge (637 mm3, ~0.5 g a change) is most of `_23`'s 59 g; a measured Bambu flush value may be lower.
- A translucent through-wall logo at 0.08 costs one AMS change a layer over its ~9 mm band: ~112 changes, ~3 h on its own (OrcaSlicer, 637 mm3 black -> translucent). That applies to the real housings too; levers to weigh: coarser layers in the logo band only, a smaller flush once measured, or a logo that runs through fewer layers.
- lcd316 flash on native Linux (2026-12-02): after esptool's RTS hard reset the board stayed silent (ROM download mode); `esptool --after watchdog-reset read-mac` started the app. flash-win.sh could reset via watchdog on a Linux tty.
- Logo cut (2026-12-03): the insert's tops are 0.3 short of the hole ceilings (bridges may sag), so a 0.3 dark line runs under every black strip on the face (0.72 strips read ~1.0 at their lower edge); tighten after the first print if the ceilings come out clean.
- Logo cut: the roly-poly keeper body has no LEDs behind the logo (keeper round: "no stencil, no LEDs"); the cut letters only glow with ambient light until an LED spot is placed (round 8's LED room function still exists).
- Logo cut plates: manifold's boolean re-meshes a few sliver triangles at the pebble's rim (z 0..2.5), which lose their seam paint (3885 of 3895 kept).
- Bambu Studio flatpak CLI cannot write `--outputdir` under /tmp (private /tmp in the sandbox): slice into a folder under home.
- Pebble magnets 3 x 1 (2026-12-03) live only in pebble_mag3.py's post-step (N1 shell + lid); smooth.py / housing.py still say 2 x 1 (MAG_D, BOSS_R), and the W relief and smooth E shells keep 2 x 1. The front pair also moved 1.0 along the rim (buttons' way in: 0.37, was 0.25). The lid's wall round the holes is set by its rounded edge, 0.42 in 3D (2 x 1: 0.44): any deeper magnet needs a thicker lid there. The RTC plug's way in crosses the magnet bores (old and new): it goes on after the board.

## 2026-12-03 surface corrections (surface-corrections)
- Sim manual `across` tilt (URL / slider) in the desk view fades the lid out entirely (master too): the browser can't show the lid under a sideways roll; checked via `check_board_render.py --angle/--back-tilt --tolerance -1 --out` PNGs instead. Find why the manual pose kills lidT/lidK.
- Lid tilt: the front line's skew stays tanA·b (screen rows); physically it is tan φ·Y_F (~0.89 b at b = 12 through 6 px glass). The back line's extra lead is calibrated against it, so only the overall tilt gain is approximate.
- Review tooling: `check_lid_law.py` numerical checks pass here, but LeakSanitizer aborts under the sandbox's ptrace setup; rerun the sanitizer stage outside that environment.
- `test_compare_device.py`'s default fixture (bubbleDark 0, its look) never showed Astra finding 4 (mask core snapping, worst 132 on the live look); its d438da4 byte-identity guard stayed green through the fix. Pass the live look as the fixture (`-- live.json`) when touching mask kernels.
- Sim before/after shots of one fizz state: `fizzTestState` / `fizzTestLoad` via a dynamic import of the HMR-versioned `/src/render.ts?t=` URL (performance entries); a plain `import('/src/render.ts')` gets a second, empty module instance.
- impl3 step 3 (model B, overlap darker-of) deferred, user picks next session. Problem: "light phase = per-channel max" deletes body rims wherever they are darker than the liquid (live look: rim ~(52,52,45) over ~(100,200,180)); rims need per-channel sorting (darker channels to the dark reduction; order-free rule with fb + snapshot only: any dark candidate wins, else lighter-of; small jump where a dark AA fringe meets another bubble's light). Firmware draws bubble-major per band, so a 2×PANEL_W row snapshot needs a row-major rewrite of discRowT / maskRow / maskPx / domeRowT into 3 phase passes, or band snapshots (2×820×TUBE_BAND B a tube, PSRAM misses); ~2-3× fizz draw. Options: (a) sim reference first (whole-tube snapshot), look check, firmware after; (b) cheap: darker-of only for dark pieces (core tints, dome outline, ring dark), rims/light as today, one snapshot pass; (c) full model with band snapshots, board-profiled.
- impl3 step 4 (model C): `check_lid_law.py` does not cover `lidWetDeep`, nor any check the nose's extra path on rear marks (BandInfo noseK / noseTX); only the board-render parity on tone < 0 looks does. The nose's lead tw rides in bandFill (negative where w = 0): a reader of fill without the w > 0 guard would see it.
- `test_compare_device.py` default run: "native (masks) equals d438da4's byte for byte" FAILs at 0f05b38 already (both fizzPhys, fizzFloat 0; analytic still equal): the masked path changed on purpose (finding 4's unsnapped core). Re-baseline `--foam-ref` to a commit after it.
- test_compare_device's arrival sweep bubble sits on the hours lid's front rim: its cap is hidden there, so it shows nothing of the dome outline. A sweep bubble mid-lid would make dome-look changes visible.

- 2026-12-04: `NimBLE-Arduino @ ^2.2.3` lets a fresh worktree resolve 2.6.0, which defines its own `bleInUse` → link clash with `src/ble.cpp:41`. 2.6.0's is a strong `return true` (keeps BT RAM every boot, breaks fast mode), so renaming ours is no fix. Pinned `@ 2.5.2` (2.6.0 only adds Arduino 4.x support). With the Arduino 4.x move: drop our hook, call Arduino's `btMemRelease(BT_MODE_BLE)` first thing in setup() when !ble_on(), check fast-mode heap / heap-big + a BLE session.
- 2026-12-04 pinned-ring lid: an edge-on lid (delta at its 2 deg floor) over floating foam leaves a lone sim/native pixel (58/255, analytic, fizzPhys 1 / fizzFloat 220, the fixture at its old viewElevation 10); the fixture moved to 25 (a real lid). Foam squash a -> 0 there is degenerate; not chased.
- 2026-12-04: viewElevation 0 no longer switches the lid off; there is no way left to get the side-view band on a vertical watch. Add an explicit switch if wanted.

## 2026-12-02 small pebble (AMOLED, x0.75)
- Big N1 relief can't be regenerated: `relief-c-base.npz` is missing and flakes are placed by vertex index; store features in world/body coords (as relief_small.py's JSON).
- relief.py parses argv at import; relief caches pile up under out-relief/ with no cleanup.
- Slot cutter from smooth.py is too narrow for 6 mm tubes after scaling; widened with extra boxes in pebble_amoled.py. A `slot_cutter_mesh(w=...)` parameter would be cleaner.
- Firmware has no tubeGap 7.5 / 6 mm tube preset for the AMOLED pebble.
- Keeper C (tongues) is untested in print; if it works, port it to the big pebble and the roly-poly.
- trimesh ray queries need rtree (not installed in ~/.venvs/cad); section-based face lookups used instead.
- Plate _27 (now _34; black + translucent logo): 106 filament changes, ~44 g translucent mostly flush, +3 h; flush into infill/objects or a taller layer for the logo band would cut it.
- Small pebble's board has ±0.3 sideways play in the channel (Astra): up to 0.15 of a rod's edge can sit outside the active area; a top-only locator (narrower channel near the seated top) could centre it.
- Plate _29 (now _36) takes the roly-poly's per-object settings and slot enforcer from _25's 3mf: no script writes that enforcer as an STL (mkplate8 copies it from round 7's plate).
- Plate _29 (now _36): ~210 AMS changes, ~6 h of flush; the three logo bands sit at different heights. Separate plates, or flushing into infill, would save most of it.

## 2026-12-04 small pebble after the first print
- Corner steps + tilt-in replace the lid pins on the small pebble; if they hold, the big pebble / roly-poly could drop their lower stops the same way.
- `pebble_amoled.py` guards: lofted hull sections and the step / channel-top planes coincide easily (non-manifold STL); sections are offset (s0 - 1.13) and the guards end 0.25 under the channel top to dodge it. A loft that skips coincident planes would be sturdier.
- `pebble_amoled_plates.py` keeps an unused `load()` (it was for the pins).
