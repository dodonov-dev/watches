CRITICAL: none.  
HIGH: none.

Three MEDIUM findings. Repros use the meniscus-check base: vertical, non-free liquid, half-full, H=51, glassWall=6.5, contactAngle=60°, transparency=1; black font-0 digits, shadow/dry lens/wet lens/fill/rim/blick disabled.

1. **MEDIUM — Grazing guard makes marks jump.** [firmware/src/lid_law.h:108](/home/aadod/_PROJECTS/watches/firmware/src/lid_law.h:108), [sim/src/lidLaw.ts:119](/home/aadod/_PROJECTS/watches/sim/src/lidLaw.ts:119).  
   At elevation 20°, fillPos=20, initialise τ=−43.6°, then −43.56° → −43.55°. Column 255’s offset jumps **0 → 19.3125 px**, share unchanged at 79. Native rendering changes 111 pixels, maximum **239/255**. The rear-ray cutoff switches directly between zero and saturated displacement. **Fix:** make the grazing/visibility transition continuous before disabling the rear-wall warp.

2. **MEDIUM — Integer lid coverage causes visible temporal steps.** [firmware/src/render.cpp:1429](/home/aadod/_PROJECTS/watches/firmware/src/render.cpp:1429), [sim/src/render.ts:913](/home/aadod/_PROJECTS/watches/sim/src/render.ts:913).  
   Elevation 22°, τ=13°, fillPos **0.367 → 0.368 px**: column 254’s offset changes **2.4375 → 1.5 px**; native maximum pixel change **124/255**. Quantising the final offset to 1/16 px cannot smooth binary row membership. **Fix:** accumulate fractional pixel overlap for coverage, then quantise the final offset. Also decouple axial-offset eligibility from rounded wet share: H=61, elevation 10°, τ=−45°, fillPos=.001 produces column 268 with offset **.1875 px but share=0**, silently discarded by `offAt`.

3. **MEDIUM — Ticks use the displacement field in the wrong direction.** [firmware/src/render.cpp:3676](/home/aadod/_PROJECTS/watches/firmware/src/render.cpp:3676), [sim/src/render.ts:1158](/home/aadod/_PROJECTS/watches/sim/src/render.ts:1158).  
   Elevation 22°, τ=13°, fillPos=10; one-pixel rear tick at source column 268. Ticks evaluate `off[268]=7.25` and draw at **275**. Glyphs sample `source=destination−off[destination]`; the same source lands around **272**. Wide ticks additionally translate rigidly instead of compressing. **Fix:** rasterise ticks through the same destination-to-source mapping and fractional coverage as glyphs.

The previous medium is **settled**: its exact repro now changes zero pixels. No new `lidFade`/`lidT` disagreement found; remaining consumers use `lidT` as an enable flag and consume published geometry. Stand-pose `dS` gives **+9.13/+4.99/+2.81/+1.95 px**: sign, outer rear wall and slab agree with review 6. Light-root selection, monotone clamp, centre-row sample agreement, glyph-range expansion, cache revalidation and per-tube boot allocation look sound; no new hot-path doubles found.

Checks passed: **566 existing + 6 targeted native/sim frames**, maximum difference 9/255; law parity and sanitizers passed. The table-reconstruction checks do **not** establish consumer correctness; the continuity sweeps disable marks. Host builds also disable FP contraction, so they do not prove board integer identity at rounding boundaries.

Likely FPS costs: unconditional wet-share rebuilding under a lid; additional columns entering expensive glyph ramp sampling plus `offMax`-expanded planning; **17 quadratic/light samples per bore row on rekey**; larger PSRAM tables; and `bandVeil` moving `q × dens` from row preparation into pixel work. These are suspects, not measured attribution.

Repository unchanged; artifacts stayed under `/tmp`.