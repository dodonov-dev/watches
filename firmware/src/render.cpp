#include <climits>
#include <atomic>
#include <new>
#include "render.h"
#include "gen/sprites_gen.h"
#include "layout.h"
#include "tiles.h"
#include "rod.h"
#ifdef ROD_RAYS_GEN
#include "rod_rays_gen.h"   // ROD_GEN / ROD_GEN_R / ROD_GEN_OF / ROD_GEN_PITCH: tools/gen_rod_rays.py (pre-build), const = flash
static_assert(sizeof(ROD_GEN_OF) / sizeof(ROD_GEN_OF[0]) == TUBE_COUNT, "rod_rays_gen.h: generated for another tube count");
#endif
#if defined(BOARD_LCD316) && defined(__XTENSA__)
#include "esp_cache.h"   // the edge shade's spare rows (drawTube): written back for the push's DMA
#endif
#ifdef DIGIT_PROF
#include "esp_timer.h"
#include "esp_cpu.h"
#endif
#ifdef __XTENSA__
#include "esp_timer.h"   // the edge shade's factor rebuild time (render_shade_build)
#define SHADE_NOW() esp_timer_get_time()
#else
#define SHADE_NOW() (int64_t)0
#endif
#ifdef DIGIT_VERIFY
#include "esp_cpu.h"
#endif
#ifdef TICK_PROF
#include "esp_cpu.h"
#endif
#ifdef FIZZ_PROF
#include "esp_cpu.h"
#define FZ_T0(v) const uint32_t v = esp_cpu_get_cycle_count()
#define FZ_ADD(a, i, v) ((a)[i] += esp_cpu_get_cycle_count() - (v))
#else
#define FZ_T0(v)
#define FZ_ADD(a, i, v) ((void)0)
#endif
#if defined(TUBE_PROF) || defined(TUBE_VERIFY) || defined(TILE_VERIFY)
#include "esp_cpu.h"
#endif
#if defined(FIZZ_PROF) && FIZZ_PROF >= 2
#define FZC(i) (d.prof[i]++)
#else
#define FZC(i) ((void)0)
#endif
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
// The tick kernels in IRAM on the LCD (drawTicks): the 16 KB instruction cache is shared by both render cores. AMOLED
// and host builds: flash (the AMOLED has no internal RAM to spare).
#if defined(BOARD_LCD316) && defined(__XTENSA__)
#include "esp_attr.h"
#define TICK_IRAM IRAM_ATTR
#define FIZZ_IRAM IRAM_ATTR   // the fizz kernels likewise (step 5)
#ifndef TUBE_IRAM_OFF
#define TUBE_IRAM IRAM_ATTR   // drawTube's per-row kernels likewise (step 6)
#else
#define TUBE_IRAM
#endif
#else
#define TICK_IRAM
#define FIZZ_IRAM
#define TUBE_IRAM
#endif
// Sprite digit blends on the S3's SIMD (PIE) on the LCD build (see pieBlend); AMOLED and host builds: scalar.
#if defined(BOARD_LCD316) && defined(__XTENSA__)
#define DIGIT_PIE 1
#else
#define DIGIT_PIE 0
#endif

// ---------------------------------------------------------------------------------------------
// helpers — same maths as the sim (colours are float RGB triplets, quantised to 565 at the end)
// ---------------------------------------------------------------------------------------------
// The ESP32-S3 FPU has no min/max/floor/ceil (nor divide or sqrt) instructions: libm fminf/fmaxf/floorf/ceilf
// are out-of-line calls, a dozen per pixel in the edge loops. These inline forms return the same value for
// every non-NaN input (floor/ceil keep NaN; ffloor(-0) is +0, which no caller can tell apart).
static inline float fmn(float a, float b) { return b < a ? b : a; }
static inline float fmx(float a, float b) { return a < b ? b : a; }
static inline float ffloor(float x) {
  if (!(fabsf(x) < 8388608.0f)) return x;   // |x| >= 2^23 is already integral (or inf / NaN)
  const float t = (float)(int)x;
  return t > x ? t - 1 : t;
}
static inline float fceil(float x) {
  if (!(fabsf(x) < 8388608.0f)) return x;
  const float t = (float)(int)x;
  return t < x ? t + 1 : t;
}
struct RGB { float r, g, b; };
static inline float jround(float x) { return ffloor(x + 0.5f); }           // JS Math.round
static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline RGB hexToRgb(uint32_t v) { return { (float)((v >> 16) & 0xff), (float)((v >> 8) & 0xff), (float)(v & 0xff) }; }
static inline RGB mix(RGB a, RGB b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
static inline RGB scale(RGB a, float k) { return { a.r * k, a.g * k, a.b * k }; }
static inline uint16_t rgb565(int r, int g, int b) { return (uint16_t)(((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3)); }
// (int)jround(v) of a clamped channel: v + 0.5 lies in [0.5, 255.5] (or is NaN, both trunc it), where floor is trunc.
static inline uint16_t q(RGB c) {
  return rgb565((int)(clampf(c.r, 0, 255) + 0.5f), (int)(clampf(c.g, 0, 255) + 0.5f), (int)(clampf(c.b, 0, 255) + 0.5f));
}
static inline RGB to888(uint16_t c) {
  int r5 = (c >> 11) & 0x1f, g6 = (c >> 5) & 0x3f, b5 = c & 0x1f;
  return { (float)((r5 << 3) | (r5 >> 2)), (float)((g6 << 2) | (g6 >> 4)), (float)((b5 << 3) | (b5 >> 2)) };
}
// Integer lerp between two 565 colours. t is quantised to 1/256; rounding matches the sim's
// jround(a + (b-a)*t), expanding channels to RGB888 and using +128 for round-half-up.
static inline void expand565(uint16_t c, int &r, int &g, int &b) {
  int r5 = (c >> 11) & 0x1f, g6 = (c >> 5) & 0x3f, b5 = c & 0x1f;
  r = (r5 << 3) | (r5 >> 2); g = (g6 << 2) | (g6 >> 4); b = (b5 << 3) | (b5 >> 2);
}
// Same exact RGB888 interpolation, with red and blue in separate 16-bit lanes.
static inline uint16_t blend565T(uint16_t a, uint16_t b, int T) {
  if (T <= 0) return a;
  if (T >= 256) return b;
  const uint32_t a5 = ((a >> 8) & 0xf8u) | ((uint32_t)(a & 31) << 19);
  const uint32_t b5 = ((b >> 8) & 0xf8u) | ((uint32_t)(b & 31) << 19);
  const uint32_t arb = a5 | ((a5 >> 5) & 0x00070007u), brb = b5 | ((b5 >> 5) & 0x00070007u);
  const uint32_t ag6 = (a >> 5) & 63, bg6 = (b >> 5) & 63;
  const uint32_t ag = (ag6 << 2) | (ag6 >> 4), bg = (bg6 << 2) | (bg6 >> 4);
  // A lane never exceeds 255*256+128. Unsigned wrap preserves packed-lane borrows.
  const uint32_t rb = (arb << 8) + (brb - arb) * (uint32_t)T + 0x00800080u;
  const uint32_t g = (ag << 8) + (bg - ag) * (uint32_t)T + 128;
  return (uint16_t)((rb & 0xf800u) | ((g >> 5) & 0x07e0u) | (rb >> 27));
}
static inline uint16_t blend565(uint16_t a, uint16_t b, float t) {
  return blend565T(a, b, (int)(t * 256 + 0.5f));
}
// The residue of one strip row (drawTube step 3d). Depth: a coat of film path coefficient A = eta (2 - eta) 2^16
// (per column) crossed by this row's rays (path weight K = 256 / (1 - u^2), capped) takes the annular path
// fraction f = FILM_PHI[(A K + 2^15) >> 16] of the chord, times traceAmount (G, 1/256): T = min(256, f G / 256),
// the same integers as the sim. Colour: a dried dye stain is a Beer-Lambert tint of the tube back B toward the
// body row C, B^(1-T/256) C^(T/256) per channel in linear light, from the two rows' logs (FILM_LG); same index math
// as the sim's filmMix: lgB + ((dl T + 128) >> 8) == (lgB (256 - T) + lgC T + 128) >> 8. T >= 256 = the body row.
struct ResidueTint {
  int lgB0, lgB1, lgB2, dl0, dl1, dl2;   // log of B, log C - log B per channel (Q8)
  const uint8_t *ex;                     // FILM_EX
  const uint16_t *phi;                   // FILM_PHI
  uint32_t K; int G;                     // row path weight (1/256, capped at 2^18), traceAmount (1/256)
  float kq;                              // K / 2^16, for interpolated A
  uint16_t full;                         // C (rgb565; edge-shaded: its row's shaded body)
  int shT = 0;                           // edge shade: the tint from the unshaded rows, then darkened by the row's factor
  uint16_t at(int T) const {             // 0 < T
    if (T >= 256) return full;
    const uint16_t c = rgb565(ex[lgB0 + ((dl0 * T + 128) >> 8)], ex[lgB1 + ((dl1 * T + 128) >> 8)], ex[lgB2 + ((dl2 * T + 128) >> 8)]);
    return shT ? blend565T(c, 0, shT) : c;     // (the log mix would magnify the shaded endpoints' rounding)
  }
  int depthT(uint32_t A) const {         // stain depth 1/256 of a column's coat (sim: Math.floor(depth(A) + 0.5))
    const uint32_t i = (A * K + 32768u) >> 16;
    const int T = ((i >= 256 ? 256 : phi[i]) * G + 128) >> 8;
    return T < 256 ? T : 256;
  }
  float depthF(float A) const {          // the same for A interpolated between columns, unrounded (sim depth)
    const float i = A * kq;
    return fmn(256, (i >= 255.5f ? 256 : phi[(int)(i + 0.5f)]) * G * (1.0f / 256));
  }
};
// Dried-trace fill of one strip row over [x0, x1) and [x2, x3) over the tube back (the only layer under it),
// written in the strip's byte-swapped layout. aLo / aHi = the smallest non-zero / largest traceA of the span, so
// every depth lies in [depthT(aLo), depthT(aHi)] (monotone in A): when the spans are long against that band, the
// row's colours come from a LUT built once for both spans (any width: TRACE_LUT covers every T), otherwise per
// pixel. (Step 6: the LUT used to stop at 48 depths, so the grazing rows, whose path weight spreads the depths
// over ~100 steps, took the per-pixel colour: 4 ms of the minutes core.)
// noinline: inside drawTube the loop shared a register file with hundreds of locals and spilled every
// iteration; on its own it stays in registers.
#define TRACE_LUT 257   // T 0..256; PSRAM, one per tube (render_init)
#define TRACE_BLK 16    // columns per traceFillLutI skip block (TraceMemo::blkMax)
#ifndef TUBE_BAND
#if TILE_RENDER
#define TUBE_BAND TILE_ROWS   // a band is a tile (tiles.h): internal RAM, copied out when done
#else
#define TUBE_BAND 8   // drawTube's row band: strip rows the base stages run over together (cache-resident)
#endif
#endif
#if TILE_RENDER && TUBE_BAND != TILE_ROWS
#error "tiled render: the band is the tile"
#endif
#if TILE_RENDER && !(defined(BOARD_LCD316) && defined(__XTENSA__))
// Host sink (check_render_frames.py --tiles): memcpy, so the tiled band loop is proven pixel for pixel off the board.
static uint16_t hostTile[2][2][TILE_ROWS * PANEL_W];
bool tiles_init() { return true; }
uint16_t *tile_slot(int idx, int slot) { return hostTile[idx & 1][slot & 1]; }
void tile_begin(int, uint16_t *, int) {}
void tile_put(int idx, int slot, uint16_t *dst, int rows) { memcpy(dst, hostTile[idx & 1][slot & 1], (size_t)rows * PANEL_W * 2); }
void tile_put_rows(int idx, int slot, uint16_t *dst, int rows) { tile_put(idx, slot, dst, rows); }
void tile_end(int) {}
const uint32_t *tile_prof(int) { static const uint32_t z[5] = {}; return z; }
#endif
#if TILE_RENDER
// The change record of one finished tile (tiles.h TileDirty): per column pair p the hash of its `rows` words (the tile's
// strip rows; a word = columns 2p, 2p + 1) against hash[p], the tube's last hashed render of this tile; a pair that
// differs takes the new hash and sets bit p % 32 of bits[p / 32]. Per word but the last h = F(h ^ w), F(x) = x K1, x ^= x
// >> 16, x K2; the last word only h ^= w (F is a bijection: it would collide the same). A bijection per word, so one
// changed word always changes the hash; F mixes every bit into every other (the push's chain, x K, x ^= x >> 15, keeps a
// high-bit change in a few high bits: host scenes 2026-11-05, 4.6 M changed 4-word units, its low 20 bits collided
// 14,286 times and the whole hash once (2 words, 1-3 bits each), F's 1 and 0 times; 4.4 expected of an ideal 20 bits).
// A collision left is repaired by the push's rolling refresh. Two pairs at a time: independent chains overlap the
// multiplies' latency. Reads the slot while its copy runs.
static_assert(TILE_ROWS == 4 && TILE_PAIRS % 2 == 0, "tileHashes: 4-row tiles, pairs two at a time");
static void __attribute__((noinline)) tileHashes(const uint32_t *tile, int rows, uint32_t *hash, uint32_t *bits) {
  constexpr int P = TILE_PAIRS; constexpr uint32_t K1 = 0x9E3779B1u, K2 = 0x85EBCA6Bu, H0 = 0x811C9DC5u;
#define TH_ROUND(h, w) do { h = ((h) ^ (w)) * K1; h ^= h >> 16; h *= K2; } while (0)
  for (int j = 0; j < TILE_PAIR_WORDS; j++) {
    const int p0 = 32 * j, p1 = p0 + 32 < P ? p0 + 32 : P;
    uint32_t m = 0;
    if (rows == TILE_ROWS) {   // one pointer a row (1,640 B apart: past l32i's offsets), the pair's bit kept shifted
      const uint32_t *w0 = tile + p0, *w1 = w0 + P, *w2 = w1 + P, *w3 = w2 + P;
      uint32_t *hp = hash + p0, bit = 1;
      for (int n = (p1 - p0) >> 1; n > 0; n--, w0 += 2, w1 += 2, w2 += 2, w3 += 2, hp += 2, bit <<= 2) {
        uint32_t a = H0, b = H0;
        TH_ROUND(a, w0[0]); TH_ROUND(b, w0[1]);
        TH_ROUND(a, w1[0]); TH_ROUND(b, w1[1]);
        TH_ROUND(a, w2[0]); TH_ROUND(b, w2[1]);
        a ^= w3[0]; b ^= w3[1];
        if (a != hp[0]) { hp[0] = a; m |= bit; }
        if (b != hp[1]) { hp[1] = b; m |= bit << 1; }
      }
    }
    else for (int p = p0; p < p1; p++) {   // the tube's last tile, short of TILE_ROWS
      uint32_t h = H0;
      for (int r = 0; r + 1 < rows; r++) TH_ROUND(h, tile[r * P + p]);
      h ^= tile[(rows - 1) * P + p];
      if (h != hash[p]) { hash[p] = h; m |= 1u << (p - p0); }
    }
    bits[j] = m;
  }
#undef TH_ROUND
}
#endif
// -DTILE_CLIP_CHECK (tiled builds, board and host): every strip write of drawTube (and the reads around it) is checked
// against the memory the render may touch now: the band's tile slot during a tile, the strip after the band loop. A
// write outside would land in other internal RAM (the stages' row tests still see the whole strip): stop at once.
// Per core: both tubes render at once (debug only, so file-static is fine here).
#if TILE_RENDER && defined(TILE_CLIP_CHECK)
#ifdef __XTENSA__
#include "esp_cpu.h"
#include "esp_system.h"
static inline int clipCore() { return esp_cpu_get_core_id() & 1; }
static void __attribute__((noinline)) tileClipFail(const void *, int) { esp_system_abort("TILE_CLIP_CHECK: a strip write outside the tile slot"); }
#else
#include <cstdio>
static inline int clipCore() { return 0; }
static void __attribute__((noinline)) tileClipFail(const void *p, int n) { std::fprintf(stderr, "TILE_CLIP_CHECK: %d px at %p outside the tile slot\n", n, p); abort(); }
#endif
static const uint16_t *tileClipLo[2], *tileClipHi[2];
#define TCLIP(p, n) do { const uint16_t *p_ = (const uint16_t *)(p); const int c_ = clipCore(); \
                         if (p_ < tileClipLo[c_] || p_ + (n) > tileClipHi[c_]) tileClipFail(p_, (n)); } while (0)
#define TCLIP_SET(lo, hi) do { const int c_ = clipCore(); tileClipLo[c_] = (lo); tileClipHi[c_] = (hi); } while (0)
#else
#define TCLIP(p, n) ((void)0)
#define TCLIP_SET(lo, hi) ((void)0)
#endif
TUBE_IRAM static void __attribute__((noinline)) traceFillLut(uint16_t *row, const uint16_t *traceA, int x0, int x1, const ResidueTint &t,
                                                    int Tlo, const uint16_t *lut) {
  for (int x = x0; x < x1; x++) {
    if (!traceA[x]) continue;
    const int T = t.depthT(traceA[x]);
    if (T) row[x] = lut[T - Tlo];
  }
}
// The same fill with the colour indexed by i = (A K + 2^15) >> 16 (depthT's phi index, clamped at 256) instead of T:
// lutI[i - iZ] = the colour of T(i) for i in [iZ, i1]; T(i) is non-decreasing in i (FILM_PHI is), so T > 0 exactly
// from iZ on. Saves depthT's phi load and gain multiply per pixel (step 6). With no wrap of A K over the span and
// iZ >= 1, "A != 0 and i >= iZ" is exactly A >= aMin = ceil((iZ 2^16 - 2^15) / K): a column below costs one compare,
// and a TRACE_BLK block whose largest coat (blkMax, traceBlur) is below aMin one compare in all (the thin coat between
// the deposits, ~half the minutes tube's residue columns while it swings).
TUBE_IRAM static void __attribute__((noinline)) traceFillLutI(uint16_t *row, const uint16_t *traceA, int x0, int x1, uint32_t K, int iZ,
                                                     uint32_t aMin, const uint16_t *blkMax, const uint16_t *lutI) {
  for (int x = x0; x < x1;) {
    const int b = (unsigned)x / TRACE_BLK, e = (b + 1) * TRACE_BLK, xe = e < x1 ? e : x1;
    if (blkMax[b] < aMin) { x = xe; continue; }
    for (; x < xe; x++) {
      const uint32_t A = traceA[x];
      if (A < aMin) continue;
      uint32_t i = (A * K + 32768u) >> 16; if (i > 256) i = 256;
      row[x] = lutI[i - iZ];
    }
  }
}
// traceFillRow's colour lookups, out of line in flash (where the compiler had placed them; the desk-view lid's code
// tipped its inliner into copying them into the IRAM kernel: +382 B internal, the BLE window's).
static uint16_t __attribute__((noinline)) residueAt(const ResidueTint &t, int T) { return t.at(T); }
// iZ0: the first phi index of a visible depth (T > 0) at this traceAmount (drawTube, per frame); blkMax: TraceMemo's.
// The tube back of one strip row (drawTube's band loop): colour c over [0, sa) and [sb, L) (0 <= sa <= sb <= L <= PANEL_W),
// the stores hspan makes. Out of line: one copy in IRAM for both pieces.
TUBE_IRAM static void __attribute__((noinline)) backRow(uint16_t *row, int sa, int sb, int L, uint16_t c) {
  const uint16_t s = __builtin_bswap16(c);
  const uint32_t ss = (uint32_t)s | ((uint32_t)s << 16);
  for (int k = 0; k < 2; k++) {
    uint16_t *p = row + (k ? sb : 0);
    int n = k ? L - sb : sa;
    if (n <= 0) continue;
    TCLIP(p, n);
    if (((uintptr_t)p & 2) && n) { *p++ = s; n--; }
    uint32_t *p32 = (uint32_t *)p;
    for (; n >= 2; n -= 2) *p32++ = ss;
    if (n) *(uint16_t *)p32 = s;
  }
}
TUBE_IRAM static void __attribute__((noinline)) traceFillRow(uint16_t *row, const uint16_t *traceA, int x0, int x1, int x2, int x3,
                                                    const ResidueTint &tint, int aLo, int aHi, int iZ0, const uint16_t *blkMax,
                                                    uint16_t *lut) {   // lut: 2 x TRACE_LUT entries, the tube's own
  const ResidueTint t = tint;
  const int Tlo = t.depthT((uint32_t)aLo), Thi = t.depthT((uint32_t)aHi);
  const int n = (x1 > x0 ? x1 - x0 : 0) + (x3 > x2 ? x3 - x2 : 0);
  // i of the span's extremes; no 32-bit wrap of A K there (then i is monotone in A over the span)
  const uint64_t qLo = (uint64_t)(uint32_t)aLo * t.K + 32768u, qHi = (uint64_t)(uint32_t)aHi * t.K + 32768u;
  if (aHi >= aLo && qHi < (1ull << 32) && n > 0) {
    const int iLo = (int)(qLo >> 16) > 256 ? 256 : (int)(qLo >> 16), i1 = (int)(qHi >> 16) > 256 ? 256 : (int)(qHi >> 16);
    auto Ti = [&](int i) { const int T = ((i >= 256 ? 256 : t.phi[i]) * t.G + 128) >> 8; return T < 256 ? T : 256; };   // depthT from i
    // the first i >= iLo of T > 0 (T(i) non-decreasing, 0 exactly below iZ0)
    const int iZ = iLo > iZ0 ? iLo : iZ0;
    if (iZ > i1) return;   // every pixel of the spans takes T 0: nothing to write (the paths below write nothing either)
    if (n > (i1 - iZ + 1) + (Thi - Tlo + 1)) {
      uint16_t *const lutI = lut + TRACE_LUT;
      // T(i) runs through [T(iZ), Thi] non-decreasing: one colour per depth reached, as lut[T - Tlo] held it
      uint16_t c = 0;
      for (int i = iZ, Tp = -1; i <= i1; i++) { const int T = Ti(i); if (T != Tp) { Tp = T; c = __builtin_bswap16(residueAt(t, T)); } lutI[i - iZ] = c; }
      const uint32_t aMin = ((uint32_t)iZ * 65536u - 32768u + t.K - 1) / t.K;
      traceFillLutI(row, traceA, x0, x1, t.K, iZ, aMin, blkMax, lutI);
      traceFillLutI(row, traceA, x2, x3, t.K, iZ, aMin, blkMax, lutI);
      return;
    }
  }
  if (n > Thi - Tlo + 1) {
    for (int T = Tlo; T <= Thi; T++) lut[T - Tlo] = T ? __builtin_bswap16(residueAt(t, T)) : 0;
    traceFillLut(row, traceA, x0, x1, t, Tlo, lut);
    traceFillLut(row, traceA, x2, x3, t, Tlo, lut);
    return;
  }
  for (int k = 0; k < 2; k++) for (int x = k ? x2 : x0, xe = k ? x3 : x1; x < xe; x++) {
    if (!traceA[x]) continue;
    const int T = t.depthT(traceA[x]);
    if (T) row[x] = __builtin_bswap16(residueAt(t, T));
  }
}
static inline int alphaT(float t) { return (int)(t * 256 + 0.5f); }
// Sheared dry residue of one strip row over [x0, x1) (drawTube step 3d): the imminent smear past an edge's
// wet reach, sampled sh * w back (w = 1 - smoothstep(out * invZ), out = px outward of the edge at e),
// linear between columns, tinted as the general zone loop does these pixels, where the midpoint share is
// 0 / 1 and the film weight is 0. noinline for the same reason as traceFillRow.
TUBE_IRAM static void __attribute__((noinline)) traceShearRow(uint16_t *row, const uint16_t *traceA, int a0, int a1, int x0, int x1,
                                                     const ResidueTint &tint, float e, bool home, float sh, float invZ) {
  for (int x = x0; x < x1; x++) {
    const float o = home ? e - x - 0.5f : x + 0.5f - e;
    const float s = clampf(o * invZ, 0, 1), xf = x - sh * (1 - s * s * (3 - 2 * s));
    const int i0 = (int)ffloor(xf);
    const float ft = xf - i0;
    const float r0 = i0 >= a0 && i0 < a1 ? (float)traceA[i0] : 0.0f, r1 = i0 + 1 >= a0 && i0 + 1 < a1 ? (float)traceA[i0 + 1] : 0.0f;
    const int T = r0 + r1 > 0 ? (int)(tint.depthF(r0 + (r1 - r0) * ft) + 0.5f) : 0;
    if (T > 0) row[x] = __builtin_bswap16(tint.at(T));
  }
}
// Per-row edge loops of drawTube, noinline for the same reason as traceFillRow (register pressure in the
// giant function). `row` is the strip row (byte-swapped 565); each is the exact loop it replaced.
static inline void rowPxa(uint16_t *row, int x, uint16_t c, float t) {   // Tube::pxa on a strip row
  row[x] = __builtin_bswap16(t >= 1 ? c : blend565(__builtin_bswap16(row[x]), c, t));
}
// Channelwise min of two RGB565 colours (the fizz's submerged dark never lightens: min(X, D_wet); sim min565).
static inline uint16_t min565(uint16_t a, uint16_t b) {
  const uint32_t r = (a & 0xf800u) < (b & 0xf800u) ? a & 0xf800u : b & 0xf800u, g = (a & 0x07e0u) < (b & 0x07e0u) ? a & 0x07e0u : b & 0x07e0u;
  return (uint16_t)(r | g | ((a & 0x1fu) < (b & 0x1fu) ? a & 0x1fu : b & 0x1fu));
}
#ifdef TUBE_VERIFY
// The step-5 ramps, verbatim (TUBE_VERIFY: the SIMD path is compared against them).
// Step 3 soft-edge AA ramp plus folded glow, time edge: rightwards from a0 until the alpha reaches 0.
static void __attribute__((noinline)) rampRowRScalar(uint16_t *row, int a0, int aEnd, float ex, float hw, float invW, float invGlow,
                                               bool glow, float glowStrength, float lightK, int x0, int solidLo, int solidHi,
                                               bool trace, uint16_t back, uint16_t fg) {
  for (int x = a0; x <= aEnd; x++) {
    float t = glow ? fmx(0, 1 - (x + 0.5f - ex) * invGlow) : 0;
    float a = fmn(1, clampf((ex + hw - x - 0.5f) * invW, 0, 1) + t * t * glowStrength * lightK);
    if (a <= 0) break;
    if (a >= 1 && x >= solidLo && x < solidHi) continue;   // the span already drew it full
    if (x >= x0 && x < PANEL_W) {
      if (trace) rowPxa(row, x, fg, a);
      else row[x] = __builtin_bswap16(blend565(back, fg, a));
    }
  }
}
// Same, home edge: leftwards from xStart; only [x0, xi) is drawn.
static void __attribute__((noinline)) rampRowLScalar(uint16_t *row, int xStart, int bEnd, float exL, float hw, float invW, float invGlow,
                                               bool glow, float glowStrength, float lightKL, int x0, int xi, int solidLo, int solidHi,
                                               bool trace, uint16_t back, uint16_t fg) {
  if (bEnd < x0) bEnd = x0;   // walking left: every x < x0 is skipped anyway
  for (int x = xStart; x >= bEnd; x--) {
    float t = glow ? fmx(0, 1 - (exL - (x + 0.5f)) * invGlow) : 0;
    float a = fmn(1, clampf((x + 0.5f - exL + hw) * invW, 0, 1) + t * t * glowStrength * lightKL);
    if (a <= 0) break;
    if (x < x0 || x >= xi || x >= PANEL_W) continue;
    if (a >= 1 && x >= solidLo && x < solidHi) continue;
    if (trace) rowPxa(row, x, fg, a);
    else row[x] = __builtin_bswap16(blend565(back, fg, a));
  }
}
#endif
#if DIGIT_PIE
static bool rampPieR(uint16_t *row, int a0, int aEnd, float ex, float hw, float invW, float invGlow, bool glow, float glowStrength,
                     float lightK, int x0, int solidLo, int solidHi, uint16_t fg, const uint16_t *lo, const uint16_t *hi);
static bool rampPieL(uint16_t *row, int xStart, int bEnd, float exL, float hw, float invW, float invGlow, bool glow, float glowStrength,
                     float lightKL, int x0, int xi, int solidLo, int solidHi, uint16_t fg, const uint16_t *lo, const uint16_t *hi);
#endif
// Step 3 soft-edge AA ramp plus folded glow, time edge: rightwards from a0 until the alpha reaches 0. lo / hi: the strip
// (the LCD's SIMD path, rampPieR, blends whole blocks inside it).
TUBE_IRAM static void __attribute__((noinline)) rampRowR(uint16_t *row, int a0, int aEnd, float ex, float hw, float invW, float invGlow,
                                               bool glow, float glowStrength, float lightK, int x0, int solidLo, int solidHi,
                                               bool trace, uint16_t back, uint16_t fg, const uint16_t *lo, const uint16_t *hi) {
#if DIGIT_PIE
  if (trace && rampPieR(row, a0, aEnd, ex, hw, invW, invGlow, glow, glowStrength, lightK, x0, solidLo, solidHi, fg, lo, hi)) return;
#else
  (void)lo; (void)hi;
#endif
  for (int x = a0; x <= aEnd; x++) {
    float t = glow ? fmx(0, 1 - (x + 0.5f - ex) * invGlow) : 0;
    float a = fmn(1, clampf((ex + hw - x - 0.5f) * invW, 0, 1) + t * t * glowStrength * lightK);
    if (a <= 0) break;
    // trace: blended over the pixel, T 0 leaves it as it is, and the alpha never rises along the walk (cov and the
    // glow fall monotonically with x, also as rounded): stop at the first T 0 (step 6). Not without trace: the
    // pixel is set from `back` there.
    if (trace && a < 1 && (int)(a * 256 + 0.5f) <= 0) break;
    if (a >= 1 && x >= solidLo && x < solidHi) continue;   // the span already drew it full
    if (x >= x0 && x < PANEL_W) {
      if (trace) rowPxa(row, x, fg, a);
      else row[x] = __builtin_bswap16(blend565(back, fg, a));
    }
  }
}
// Same, home edge: leftwards from xStart; only [x0, xi) is drawn.
TUBE_IRAM static void __attribute__((noinline)) rampRowL(uint16_t *row, int xStart, int bEnd, float exL, float hw, float invW, float invGlow,
                                               bool glow, float glowStrength, float lightKL, int x0, int xi, int solidLo, int solidHi,
                                               bool trace, uint16_t back, uint16_t fg, const uint16_t *lo, const uint16_t *hi) {
#if DIGIT_PIE
  if (trace && rampPieL(row, xStart, bEnd, exL, hw, invW, invGlow, glow, glowStrength, lightKL, x0, xi, solidLo, solidHi, fg, lo, hi)) return;
#else
  (void)lo; (void)hi;
#endif
  if (bEnd < x0) bEnd = x0;   // walking left: every x < x0 is skipped anyway
  for (int x = xStart; x >= bEnd; x--) {
    float t = glow ? fmx(0, 1 - (exL - (x + 0.5f)) * invGlow) : 0;
    float a = fmn(1, clampf((x + 0.5f - exL + hw) * invW, 0, 1) + t * t * glowStrength * lightKL);
    if (a <= 0) break;
    if (trace && a < 1 && (int)(a * 256 + 0.5f) <= 0) break;   // as in rampRowR (alpha falls leftwards)
    if (x < x0 || x >= xi || x >= PANEL_W) continue;
    if (a >= 1 && x >= solidLo && x < solidHi) continue;
    if (trace) rowPxa(row, x, fg, a);
    else row[x] = __builtin_bswap16(blend565(back, fg, a));
  }
}
// sqrtf is two out-of-line calls here (see sqrtExact). Reciprocal-sqrt seed + 3 Newton steps: relative error <= 2.1e-7
// against sqrtf for 1e-30 <= x < 1200 (below that it returns < 1e-10); as an 8-bit coverage it moved 1 step in
// 2.5e-7 of the samples. The vertical fizz's clamps take rsqrtApprox inside its contraction pin: the sim's rsqrt32 is the
// same float32 sequence (bit casts, three Newton steps), so those match bit for bit; elsewhere it is not matched.
// The bits move with __builtin_bit_cast: the build has -fno-builtin-memcpy, so a memcpy here was two out-of-line calls
// (and window spills) per root — most of the fizz kernel's time (step 5, 2026-10-29).
static inline float rsqrtApprox(float x) {   // 1/sqrt(x), same seed and Newton steps as sqrtApprox
  float y = __builtin_bit_cast(float, 0x5f3759dfu - (__builtin_bit_cast(uint32_t, x) >> 1));
  const float hx = 0.5f * x;
  y = y * (1.5f - hx * y * y); y = y * (1.5f - hx * y * y); y = y * (1.5f - hx * y * y);
  return y;
}
static inline float sqrtApprox(float x) {
  float y = __builtin_bit_cast(float, 0x5f3759dfu - (__builtin_bit_cast(uint32_t, x) >> 1));
  const float hx = 0.5f * x;
  y = y * (1.5f - hx * y * y); y = y * (1.5f - hx * y * y); y = y * (1.5f - hx * y * y);
  return x * y;
}
// sqrtf for x >= 0, bit for bit: on the S3 newlib's sqrtf is a wrapper (NaN / negative checks, errno) around
// __ieee754_sqrtf, the FPU's correctly rounded sqrt0.s / maddn.s / divn.s sequence; that sequence inline, no calls (two
// windowed calls a root: the fizz physics takes one per disc row in discFit). Host builds: sqrtf.
static inline float sqrtExact(float x) {
#ifdef __XTENSA__
  float f0, f1 = x, f2, f3, f4, f5, f6, f7;
  __asm__("sqrt0.s %[f2], %[f1]\n\tconst.s %[f3], 0\n\tmaddn.s %[f3], %[f2], %[f2]\n\tnexp01.s %[f4], %[f1]\n\t"
          "const.s %[f0], 3\n\taddexp.s %[f4], %[f0]\n\tmaddn.s %[f0], %[f3], %[f4]\n\tnexp01.s %[f3], %[f1]\n\t"
          "neg.s %[f5], %[f3]\n\tmaddn.s %[f2], %[f0], %[f2]\n\tconst.s %[f0], 0\n\tconst.s %[f6], 0\n\t"
          "const.s %[f7], 0\n\tmaddn.s %[f0], %[f5], %[f2]\n\tmaddn.s %[f6], %[f2], %[f4]\n\tconst.s %[f4], 3\n\t"
          "maddn.s %[f7], %[f4], %[f2]\n\tmaddn.s %[f3], %[f0], %[f0]\n\tmaddn.s %[f4], %[f6], %[f2]\n\tneg.s %[f2], %[f7]\n\t"
          "maddn.s %[f0], %[f3], %[f2]\n\tmaddn.s %[f7], %[f4], %[f7]\n\tmksadj.s %[f2], %[f1]\n\tnexp01.s %[f1], %[f1]\n\t"
          "maddn.s %[f1], %[f0], %[f0]\n\tneg.s %[f3], %[f7]\n\taddexpm.s %[f0], %[f2]\n\taddexp.s %[f3], %[f2]\n\t"
          "divn.s %[f0], %[f1], %[f3]"
          : [f0] "=&f"(f0), [f1] "+f"(f1), [f2] "=&f"(f2), [f3] "=&f"(f3), [f4] "=&f"(f4), [f5] "=&f"(f5), [f6] "=&f"(f6), [f7] "=&f"(f7));
  return f0;
#else
  return sqrtf(x);
#endif
}
#define FIZZ_SQRT sqrtExact   // fizzPhys's per-bubble kernel (fizzLit): the exact root, inline
#include "fizz_light.h"
#include "lid_law.h"      // the desk-view lid's liquid (lidRow, Mark::bandMark's lid branch)
// Step 5 fizz: one row of an AA bubble disc (see drawTube). Coverage and core are decided from squared distances
// with a 1e-4 relative margin that float rounding cannot cross; a root is taken only in the anti-aliased ring
// (approximate, see sqrtApprox) and in the core's margin (exact).
// The surface band over one bubble row (the foam veil): a bubble past the profile is seen through the band's layers.
// The fill veils it by its front-glass wedge (veilA, thickest at the profile, gone at the outer rim); the blick and the
// rim by their drawn opacity over the pixel's footprint (bandRow's expressions), so a parked bubble no longer cuts a
// hole into the highlight. popA < 1 (a vertical bubble popping, its fade a): the band's footprint coverage C_B fades it
// further toward the composed band, x [1 - C_B (1 - a)]. kV: the endpoint coefficient's front exemption from the veil
// (tilted-fizz point 7: every vertical bubble, veil opacity x (1 - k); k a while popping; fizzVeilK). See sim step 5.
#define LID_BACK_W 0.5f   // px: the lid's back contour, thinner than the front rim's 1 px (sim LID_BACK_W)
#define LID_UNDER 0.35f   // the meniscus seen from below: its light relative to the stroke (sim LID_UNDER, lidUnder)
// The desk-view lid's liquid per tube (sim lidLaws / lidLawKey / lidQs): the law, what it was built for (lidTau, lidDelta,
// contactAngle, liquidTransparency; the angles as their steps, lidKey; NaN before the first build) and per row the
// chord share q = (Z_F - Z_B) / 2r (lidRowsBuild). PSRAM, one per tube
// (render_init): not in the Tube (internal RAM on the LCD), never file-static (the two tubes render at once).
// pb: this frame's lidPb, rimW its back contact band's width px (lidRimW), gloss the light's colour (white through the
// panel dimmer, sim lidGlossN), dens the lid's depth (sim lidDens): lidDraw and the foam veil (bandVeil) read them here (no capture).
// The rows through the thick glass (lid_law.h lidRowsBuild, sim lidRowsT): sF / sB / q per row and rk, for the law's pose
// key; key[4..6] the bore, the outer radius and the rows they were built for. New fields last: the others' offsets kept.
struct LidLawState { LidLaw law; float key[4]; float pb; float q[TUBE_HEIGHT_MAX]; float rimW; uint16_t gloss; float dens;
                     float sF[TUBE_HEIGHT_MAX], sB[TUBE_HEIGHT_MAX]; LidRowsK rk; float keyG[3];
                     float glR[TUBE_HEIGHT_MAX * LID_GLR_N1];   // glR: the rows' light (lidRowsSamples), LID_GLR_N1 a row
                     // the rear marks' along-tube offset through the surface per panel column (1/16 px), its largest whole px,
                     // and the lid rows' run (buildWetShare; sim lidOff16 / lidOffMax / wetRunL)
                     int16_t off[PANEL_W]; int16_t runL[PANEL_W + 1]; int offMax;
                     float cov[PANEL_W];   // cov: the lid rows' fractional overlap per column (sim lidCov)
                     float uS[TUBE_HEIGHT_MAX];   // the meniscus seen from below: its band's height per row (sim lidRows uS)
                     float dY[TUBE_HEIGHT_MAX]; };   // the back line's extra lead per unit of sideways skew (sim lidRows dY)
struct BandVeil {
  float sR, sL, bR, bL, veilA, pullR, pullL;   // surface fronts, band widths, FOAM_VEIL x stroke opacity, pulls
  float pR, pL, hw, bkR, bkL, rmR, rmL, ivR, ivL;   // the band's profiles in the bubble's columns, its overlap into the body, blick / rim weights, 1 / (width + hw)
  float popA, kV;
  const LidLawState *lidR; int iyR; float lbR;   // desk view: the time edge's band is the lid (lidRow's layers; null: none), the bubble row (its q, its light), its back contour weight
};
struct DiscRow {
  float fx, dy, r, in2, out2, offX, offY, kc, core2Lo, core2Hi, wallT;
  float sq, sx;                                 // the surface image's squash along the tube and 1 / it (1: a round disc; docs/fizz-meniscus/model.md)
  BandVeil v;
  int veilLo, veilHi;                           // first ix the time-edge band can veil / last ix + 1 the home-edge band can (INT_MAX / INT_MIN when no band)
  float blickK, bX, bY, rbOut, bIn2, bOut2;    // pinpoint: fizzBlick, centre offset, rb + 0.5, (rb - 0.5)^2 and (rb + 0.5)^2 with margins
  float tintA;                                  // bubbleDark x depthK: opacity of the dark tint over the see-through interior
  bool core, mirror, blick; int xsI, L; uint16_t cRim, cBlick;
  uint16_t cWet;                                // the core's dark target D_wet on this row (model A; the tint blends toward min(X, D_wet))
#ifdef FIZZ_PROF
  uint32_t *prof;                               // the tube's fizzProf (FZC: FIZZ_PROF=2 pixel classes)
#endif
};
#define FIZZ_SIZES 12   // size classes, depth levels: see fizzV / fizzZ
#define FIZZ_DEPTHS 4
#define FIZZ_RIM_LEVELS (FIZZ_DEPTHS > FIZZ_LIGHTS ? FIZZ_DEPTHS : FIZZ_LIGHTS)   // FizzLook cRim: depth levels or fizzPhys's light levels
#define FIZZ_MQ 4       // the masks' |dx| steps a px (4: maskRows shifts by 2), |dy| steps a px: see FizzClass
#define FIZZ_MDY 8
// Veil of one disc pixel by the pixel's footprint over each surface band (BandVeil): continuous as the edge moves.
// Out of the pixel loops (noinline) so its floats are not live there; a division per veiled pixel only (bubbles
// touching a band). Multiplies cov in the sim's order, so the fill's veil alone is bit-identical to before.
static float __attribute__((noinline)) bandVeil(int ix, const BandVeil &v, float cov) {   // returns the veiled cov, sim order
  float fR = 1, fL = 1;   // the fill's wedge, per edge
  if (ix + 1 > v.sR && v.bR > 0 && !v.lidR) { const float a1 = fmn(ix + 1, v.sR + v.bR), a0 = fmx(ix, v.sR);
    if (a1 > a0) { const float q = ((a0 + a1) / 2 - v.sR) / v.bR; fR = 1 - v.veilA * (a1 - a0) * (1 - q) * (1 - v.pullR * q); } }
  if (ix < v.sL && v.bL > 0) { const float a1 = fmn(ix + 1, v.sL), a0 = fmx(ix, v.sL - v.bL);
    if (a1 > a0) { const float q = (v.sL - (a0 + a1) / 2) / v.bL; fL = 1 - v.veilA * (a1 - a0) * (1 - q) * (1 - v.pullL * q); } }
  // blick and rim over the band's footprint [-hw, width] (t outward from the profile), and that footprint's coverage
  float keep = 1, cB = 0;
  auto layers = [&](float t, float w, float bk, float rm, float iv, const LidLawState *lid) __attribute__((always_inline)) {
    const float lo = fmx(t - 0.5f, -v.hw), hi = fmn(t + 0.5f, w), c = hi - lo;
    if (!(c > 0)) return;
    cB += c;
    if (lid) {   // the lid as lidRow draws it: the liquid's fill (its law at the law's own coordinate up), the light up to the
      // back contact band (lidGlossRow: the row's light), the front rim on the front line, the back contact band (rw at most w / 3). up: a
      // division per veiled lid pixel (the side view's fill wedge above pays one too; veilRow is inlined into IRAM kernels)
      const LidLawState &ls = *v.lidR;
      const float u = clampf(((lo + hi) * 0.5f + v.hw) * iv, 0, 1), us = u * u * (3 - 2 * u), up = (lo + hi) / (2 * w);
      const float rw = fmn(ls.rimW, w * (1.0f / 3));
      const float af = fmn(1, ls.pb * fmn(1, w) * lidOpacity(ls.law, ls.q[v.iyR] * ls.dens, up) * c * (1 - v.pullR * us));
      const float ab = fmn(1, bk * lidGlossRow(ls.glR + v.iyR * LID_GLR_N1, up) * fmx(0, fmn(hi, w - rw) - lo));
      const float arF = fmn(1, rm * fmx(0, fmn(hi, 0.5f) - fmx(lo, -0.5f))), arB = fmn(1, v.lbR * fmx(0, hi - fmx(lo, w - rw)));
      keep *= (1 - af) * (1 - ab) * (1 - arF) * (1 - arB);
    } else if (bk > 0 || rm > 0) {
      const float u = clampf(((lo + hi) * 0.5f + v.hw) * iv, 0, 1);
      const float ab = fmn(1, bk * c * 4 * u * (1 - u)), ar = fmn(1, rm * fmx(0, hi - fmx(lo, fmx(0, w - 1))));
      keep *= (1 - ab) * (1 - ar);
    }
  };
  if (v.bR > 0) layers(ix + 0.5f - v.pR, v.bR, v.bkR, v.rmR, v.ivR, v.lidR);
  if (v.bL > 0) layers(v.pL - (ix + 0.5f), v.bL, v.bkL, v.rmL, v.ivL, nullptr);
  if (v.kV > 0) cov *= 1 - (1 - v.kV) * (1 - fR * fL * keep);   // the front exemption (tilted-fizz points 5, 7)
  else { cov *= fR; cov *= fL; cov *= keep; }
  if (v.popA < 1) cov *= 1 - fmn(1, cB) * (1 - v.popA);   // a vertical pop fades toward the composed band
  return cov;
}
// blend565T(a, b, T) with b's lanes expanded once (a disc row blends every ring pixel toward the same rim colour).
struct RimLanes { uint32_t rb, g; uint16_t c; };
static inline RimLanes rimLanes(uint16_t b) {
  const uint32_t b5 = ((b >> 8) & 0xf8u) | ((uint32_t)(b & 31) << 19), bg6 = (b >> 5) & 63;
  return { b5 | ((b5 >> 5) & 0x00070007u), (bg6 << 2) | (bg6 >> 4), b };
}
static inline uint16_t blend565L(uint16_t a, const RimLanes &B, int T) {   // == blend565T(a, B.c, T), same integers
  if (T <= 0) return a;
  if (T >= 256) return B.c;
  const uint32_t a5 = ((a >> 8) & 0xf8u) | ((uint32_t)(a & 31) << 19);
  const uint32_t arb = a5 | ((a5 >> 5) & 0x00070007u);
  const uint32_t ag6 = (a >> 5) & 63, ag = (ag6 << 2) | (ag6 >> 4);
  const uint32_t rb = (arb << 8) + (B.rb - arb) * (uint32_t)T + 0x00800080u;
  const uint32_t g = (ag << 8) + (B.g - ag) * (uint32_t)T + 128;
  return (uint16_t)((rb & 0xf800u) | ((g >> 5) & 0x07e0u) | (rb >> 27));
}
// Two instantiations: BLICK false is the plain disc (small bubbles, fizzBlick 0, and every row the pinpoint cannot
// reach) and carries none of the pinpoint state in its pixel loop.
// Profile (2026-10-29, LCD wide, user preset, -DFIZZ_PROF): ~10 px visited a row, half of them outside the disc;
// ~100 cycles a pixel of tests and spills, ~90 a ring root, ~130 a blend. So a row visits only what it can draw:
// the chord (|dx| beyond its half-width plus a margin far above float rounding has d2 >= out2), clipped to the panel,
// minus the certainly-core pixels that write nothing (no tint, out of the pinpoint's reach), each pixel then taking
// the exact tests it took before. Output-neutral: every pixel left out reached `continue` without a write.
template <bool BLICK>
static void __attribute__((noinline)) discRowT(uint16_t *row, int ixa, int ixb, const DiscRow &d) {
  const float fx = d.fx, dy = d.dy, dy2 = dy * dy, r = d.r, in2 = d.in2, out2 = d.out2, offX = d.offX, offY = d.offY, wallT = d.wallT;
  const float sq = d.sq, sx = d.sx;   // dx in the bubble's frame: (ix + 0.5 - fx) sx; its spans on the panel x sq
  if (dy2 >= out2) return;   // every d2 = dx² + dy2 >= dy2 >= out2: nothing on this row
  const float bdy = BLICK ? dy - d.bY : 0, bRem = BLICK ? d.bOut2 - bdy * bdy : 0;   // pinpoint reach left for dx² on this row
  if (BLICK && !(bRem > 0)) { discRowT<false>(row, ixa, ixb, d); return; }   // out of the pinpoint's reach: the plain disc
  { const float w = sqrtApprox(out2 - dy2) * sq + 0.01f;   // the chord's half-width, plus margin
    const int lo = (int)fceil(fx - 0.5f - w), hi = (int)ffloor(fx - 0.5f + w);
    if (lo > ixa) ixa = lo; if (hi < ixb) ixb = hi; }
  const int x0 = d.mirror ? d.L - 1 - d.xsI : d.xsI, step = d.mirror ? -1 : 1;   // panel x = x0 + step * ix
  { const int lo = d.mirror ? x0 - (PANEL_W - 1) : -x0, hi = d.mirror ? x0 : PANEL_W - 1 - x0;
    if (lo > ixa) ixa = lo; if (hi < ixb) ixb = hi; }
  if (ixa > ixb) return;
  // Certainly inside the core (dc2 < core2Lo with margin) and writing nothing (no tint; minus the pinpoint's reach on
  // its rows): up to two spans jumped over.
  int cut[4], nc = 0;
  if (d.core && d.tintA <= 0) {
    const float cy = dy - offY, rem = d.core2Lo * (1 - 1e-4f) - cy * cy;
    if (rem > 0) { const float hw = sqrtApprox(rem) * sq - 0.01f; if (hw > 0) {
      const int a = (int)fceil(fx + offX * sq - hw - 0.5f), b = (int)ffloor(fx + offX * sq + hw - 0.5f);
      if (BLICK) {
        const float bw = sqrtApprox(bRem) * sq + 0.01f;
        const int pa = (int)ffloor(fx + d.bX * sq - bw - 0.5f), pb = (int)fceil(fx + d.bX * sq + bw - 0.5f);
        const int b0 = b < pa - 1 ? b : pa - 1, a1 = a > pb + 1 ? a : pb + 1;
        if (a <= b0) { cut[nc++] = a; cut[nc++] = b0; }
        if (a1 <= b) { cut[nc++] = a1; cut[nc++] = b; }
      } else if (a <= b) { cut[nc++] = a; cut[nc++] = b; }
    } }
  }
  int spanA[3], spanB[3], ns = 0;
  { int a = ixa;
    for (int i = 0; i < nc; i += 2) {
      const int e = cut[i] - 1 < ixb ? cut[i] - 1 : ixb;
      if (a <= e) { spanA[ns] = a; spanB[ns++] = e; }
      if (cut[i + 1] + 1 > a) a = cut[i + 1] + 1;
#if defined(FIZZ_PROF) && FIZZ_PROF >= 2
      { const int sa = cut[i] > ixa ? cut[i] : ixa, sb = cut[i + 1] < ixb ? cut[i + 1] : ixb; if (sb >= sa) d.prof[FZ_PX_SKIP] += sb - sa + 1; }
#endif
    }
    if (a <= ixb) { spanA[ns] = a; spanB[ns++] = ixb; } }
  const int veilLo = d.veilLo, veilHi = d.veilHi;
  const RimLanes rim = rimLanes(d.cRim);
  for (int k = 0; k < ns; k++)
  for (int ix = spanA[k]; ix <= spanB[k]; ix++) {
    FZC(FZ_PX_VISIT);
    const float dx = (ix + 0.5f - fx) * sx;
    const float d2 = dx * dx + dy2;
    if (d2 >= out2) { FZC(FZ_PX_OUT); continue; }   // d > r + 0.5: no coverage
    float cov = (d2 <= in2 ? 1.0f : fmn(1, r + 0.5f - sqrtApprox(d2))) * wallT;
    if (cov <= 0) { FZC(FZ_PX_COV0); continue; }
#if defined(FIZZ_PROF) && FIZZ_PROF >= 2
    if (d2 > in2) FZC(FZ_PX_AA);
#endif
    if (ix >= veilLo || ix < veilHi) { FZC(FZ_PX_VEIL); cov = bandVeil(ix, d.v, cov); }   // only bubbles at a surface band pay for the veil
    const float cx = dx - offX, cy = dy - offY, dc2 = cx * cx + cy * cy;
#if defined(FIZZ_PROF) && FIZZ_PROF >= 2
    if (d.core && dc2 >= d.core2Lo && dc2 <= d.core2Hi) FZC(FZ_PX_SQRT);
#endif
    const bool inCore = d.core && (dc2 < d.core2Lo || (dc2 <= d.core2Hi && sqrtExact(dc2) < d.kc));
    float g = 0;
    if (BLICK) {   // pinpoint weight
      const float bdx = dx - d.bX, bdx2 = bdx * bdx;
      if (bdx2 < bRem) { const float db2 = bdx2 + bdy * bdy; g = d.blickK * (db2 <= d.bIn2 ? 1.0f : clampf(d.rbOut - sqrtApprox(db2), 0, 1)); }
    }
#if defined(FIZZ_PROF) && FIZZ_PROF >= 2
    if (g > 0) FZC(FZ_PX_BLICK);
#endif
    uint16_t *px = row + (x0 + step * ix);
    if (inCore) {   // see-through interior (sim): the pinpoint or the dark tint over the liquid as-is, one write, nothing at tint 0
      FZC(FZ_PX_CORE);
      const uint16_t cD = d.tintA > 0 ? min565(__builtin_bswap16(*px), d.cWet) : 0;   // the tint's target min(X, D_wet) (model A)
      if (g > 0) { FZC(FZ_PX_COREW); const float w = g + d.tintA * (1 - g); rowPxa(px, 0, d.tintA > 0 ? blend565(cD, d.cBlick, g / w) : d.cBlick, cov * w); }   // fused with the tint (sim)
      else if (d.tintA > 0) { FZC(FZ_PX_COREW); rowPxa(px, 0, cD, cov * d.tintA); }
      continue;
    }
    FZC(FZ_PX_RING);
#if defined(FIZZ_PROF) && FIZZ_PROF >= 2
    if (cov >= 1 && g <= 0) FZC(FZ_PX_SOLID);
#endif
    if (g > 0) rowPxa(px, 0, blend565(d.cRim, d.cBlick, g), cov);   // ring, pinpoint mixed in 888 before the one blend
    else *px = __builtin_bswap16(cov >= 1 ? rim.c : blend565L(__builtin_bswap16(*px), rim, (int)(cov * 256 + 0.5f)));   // rowPxa toward the rim
  }
}
static inline void discRow(uint16_t *row, int ixa, int ixb, const DiscRow &d) {
  if (d.blick) discRowT<true>(row, ixa, ixb, d); else discRowT<false>(row, ixa, ixb, d);
}
// A size-class bubble's row by its mask (FizzLook): what maskRow / maskPx read, on maskRows' stack.
struct MaskRowK {
  const uint8_t *m;          // the mask's |dy| row: coverage 0..255 of tube column ix at m[|FIZZ_MQ ix + base|]
  int base;
  int W256, tint256;         // the row's wall transmission and the core's dark tint, x 256
  int c0, c1;                // the core: [c0, c1], see-through (empty: c0 > c1)
  int x0, step;              // panel x = x0 + step * ix
  RimLanes rim;
  uint16_t wet;              // the core tint's target D_wet on this row (toward min(X, D_wet))
};
static inline int maskT(int t8, int W256) { return ((t8 + (t8 >> 7)) * W256 + 128) >> 8; }   // 0..255 coverage x wall: blend565's T
// Columns [a, b] of a class bubble's row outside the pinpoint's reach: the ring blended toward the rim by its coverage,
// the core left as it is or tinted.
FIZZ_IRAM static void __attribute__((noinline)) maskRow(uint16_t *row, int a, int b, const MaskRowK &k) {
  const uint8_t *const m = k.m; const int W = k.W256, step = k.step, base = k.base; const RimLanes rim = k.rim;
  auto ring = [&](int ia, int ib) {
    uint16_t *px = row + k.x0 + step * ia;
    for (int ix = ia, v = FIZZ_MQ * ia + base; ix <= ib; ix++, px += step, v += FIZZ_MQ) {
      const int t8 = m[v < 0 ? -v : v];
      if (!t8) continue;
      const int T = maskT(t8, W);
      *px = __builtin_bswap16(T >= 256 ? rim.c : blend565L(__builtin_bswap16(*px), rim, T));
    }
  };
  const int c0 = k.c0 > a ? k.c0 : a, c1 = k.c1 < b ? k.c1 : b;
  if (c0 > c1) { ring(a, b); return; }
  ring(a, c0 - 1);
  if (k.tint256 > 0) {   // see-through interior: the dark tint over the liquid as is
    uint16_t *px = row + k.x0 + step * c0;
    for (int ix = c0, v = FIZZ_MQ * c0 + base; ix <= c1; ix++, px += step, v += FIZZ_MQ) {
      const int t8 = m[v < 0 ? -v : v];
      if (t8) { const uint16_t X = __builtin_bswap16(*px); *px = __builtin_bswap16(blend565T(X, min565(X, k.wet), (maskT(t8, W) * k.tint256 + 128) >> 8)); }
    }
  }
  ring(c1 + 1, b);
}
// Columns [a, b] a surface band veils or the pinpoint can reach: discRowT's per-pixel veil (on the mask's coverage),
// pinpoint and one write.
struct MaskPxK {
  float fx, bX, bdy2, bRem, bIn2, rbOut, blickK, tintA;   // pinpoint (bRem <= 0: out of reach)
  const BandVeil *v; int veilLo, veilHi;   // the veil (bandVeil)
  uint16_t cRim, cBlick, cWet;
};
FIZZ_IRAM static void __attribute__((noinline)) maskPx(uint16_t *row, int a, int b, const MaskRowK &k, const MaskPxK &q) {
  for (int ix = a; ix <= b; ix++) {
    const int v = FIZZ_MQ * ix + k.base, t8 = k.m[v < 0 ? -v : v];
    if (!t8) continue;
    const int T0 = maskT(t8, k.W256);
    if (T0 <= 0) continue;
    float cov = T0 * (1.0f / 256);
    if (ix >= q.veilLo || ix < q.veilHi) {   // bandVeil: the pixel's footprint over each surface band
      cov = bandVeil(ix, *q.v, cov);
      if (cov <= 0) continue;
    }
    float g = 0;
    if (q.bRem > 0) {
      const float bdx = ix + 0.5f - q.fx - q.bX, bdx2 = bdx * bdx;
      if (bdx2 < q.bRem) { const float db2 = bdx2 + q.bdy2; g = q.blickK * (db2 <= q.bIn2 ? 1.0f : clampf(q.rbOut - sqrtApprox(db2), 0, 1)); }
    }
    uint16_t *px = row + (k.x0 + k.step * ix);
    if (ix >= k.c0 && ix <= k.c1) {   // see-through interior (sim): the pinpoint or the dark tint, one write
      const uint16_t cD = q.tintA > 0 ? min565(__builtin_bswap16(*px), q.cWet) : 0;   // min(X, D_wet)
      if (g > 0) { const float w = g + q.tintA * (1 - g); rowPxa(px, 0, q.tintA > 0 ? blend565(cD, q.cBlick, g / w) : q.cBlick, cov * w); }
      else if (q.tintA > 0) rowPxa(px, 0, cD, cov * q.tintA);
      continue;
    }
    if (g > 0) rowPxa(px, 0, blend565(q.cRim, q.cBlick, g), cov);   // ring, pinpoint mixed in 888 before the one blend
    else rowPxa(px, 0, q.cRim, cov);
  }
}
// Step 3e concave surface band over [xa, xb): pixel-footprint stroke from the inner shoulder to the outer
// colour at interior opacity `fill` (surfaceFill), thinned by the receding pull, the blick (`blickK`: this
// row's specular weight, peaking mid-dish; `blickC`: the neutral room light) and the lit rim. See sim.
TUBE_IRAM static void __attribute__((noinline)) bandRow(uint16_t *row, int xa, int xb, float xm, int dir, float hw, float wEff, float invWidth,
                                              float a, float fill, float blickK, float pull, float rimK, uint16_t inner, uint16_t outer, uint16_t liquid, uint16_t blickC, uint16_t rimC) {
  if (xa < 0) xa = 0; if (xb > PANEL_W) xb = PANEL_W;
  const float rimLo = fmx(0, wEff - 1);
  for (int x = xa; x < xb; x++) {
    const float t = dir * (x + 0.5f - xm);
    const float lo = fmx(t - 0.5f, -hw), hi = fmn(t + 0.5f, wEff);
    const float coverage = fmx(0, hi - lo);
    if (coverage <= 0) continue;
    const float u = clampf(((lo + hi) * 0.5f + hw) * invWidth, 0, 1);
    const float us = u * u * (3 - 2 * u);
    const uint16_t c = blend565(inner, outer, us);
    const float af = a * fill * coverage * (1 - pull * us);
    const float ab = a * blickK * coverage * 4 * u * (1 - u);
    const float rimCoverage = fmx(0, hi - fmx(lo, rimLo));
    const float ar = a * rimK * rimCoverage;
    // fill, blick and rim composite as ONE write per pixel (premultiplied sum), so the fixed-point
    // rounding is taken once; a single layer takes the plain path (see sim). The division runs only
    // on multi-layer pixels: the 1-2 rim px per row and the blick rows.
    RGB P{0, 0, 0}; float A = 0; int nL = 0; uint16_t cLast = 0;
    auto layer = [&](uint16_t col, float al) {
      if (al < 1 / 255.0f) return;
      const RGB C = to888(col); const float k = 1 - al;
      P.r = P.r * k + C.r * al; P.g = P.g * k + C.g * al; P.b = P.b * k + C.b * al;
      A = A * k + al; nL++; cLast = col;
    };
    layer(pull > 0 ? blend565(c, liquid, pull) : c, af); layer(blickC, fmn(1, ab)); layer(rimC, fmn(1, ar));
    if (nL == 1) rowPxa(row, x, cLast, A);
    else if (nL > 1) { const float inv = 1 / A; rowPxa(row, x, q({P.r * inv, P.g * inv, P.b * inv}), A); }
  }
}
// a + (b - a) num / den per 888 channel, rounded half up, as RGB565: the sim's blend565(a, b, num / den) (a double mix and
// Math.round) for a constant share, exactly (a tie of the double product rounds onto the tie; the integers hit it too).
static inline uint16_t mix565Q(uint16_t a, uint16_t b, int num, int den) {
  int ar, ag, ab, br, bg, bb; expand565(a, ar, ag, ab); expand565(b, br, bg, bb);
  auto ch = [&](int x, int y) { return (2 * (x * den + (y - x) * num) + den) / (2 * den); };   // >= 0: division is floor
  return rgb565(ch(ar, br), ch(ag, bg), ch(ab, bb));
}
// Desk view: the lid over [xa, xb) from its front contact line xm, w px tall (sim drawTube lid()): the band's colours,
// the fill: the liquid's opacity along its refracted path (lid_law.h: law, lq the row's chord share x the lid's depth
// lidDens, lidPb surfaceBand's share of it, read at the law's own coordinate (lo + hi) / 2w: 0 at the front line itself),
// today's rim on the front line (rimK, 1 px centred on it), a liquid-tinted back contact band on the back line (rimBK,
// rimW px: lid_law.h lidRimW, by the meniscus rise) and the key light up to it, weighted by the dish's slope toward the
// viewer, all round (blickK x lidGlossRow on glRow, the row's light, blickC: the light's colour). One write per pixel: a single layer as
// bandRow, several bg (1 - A) + P (premultiplied, no division). In flash: drawn only with params viewElevation on.
static void __attribute__((noinline)) lidRow(uint16_t *row, int xa, int xb, float xm, float hw, float w, float invWidth, float a,
                                             float blickK, float pull, float rimK, float rimBK, uint16_t inner,
                                             uint16_t outer, uint16_t liquid, uint16_t blickC, uint16_t rimC, uint16_t rimBC,
                                             const LidLaw &law, float lq, float lidPb, float rimW, const float *glRow) {
  if (xa < 0) xa = 0; if (xb > PANEL_W) xb = PANEL_W;
  // (the band at most a third of the lid's height on this row: sim lid())
  const float rw = fmn(rimW, w * (1.0f / 3)), bLo = w - rw, pw = lidPb * fmn(1, w), invW2 = 0.5f / w;   // a division per row, none per pixel
  for (int x = xa; x < xb; x++) {
    const float t = x + 0.5f - xm;
    const float lo = fmx(t - 0.5f, -hw), hi = fmn(t + 0.5f, w);
    const float coverage = fmx(0, hi - lo);
    if (coverage <= 0) continue;
    const float u = clampf(((lo + hi) * 0.5f + hw) * invWidth, 0, 1);
    const float us = u * u * (3 - 2 * u);
    const uint16_t c = blend565(inner, outer, us);
    const float up = (lo + hi) * invW2;
    const float af = pw * lidOpacity(law, lq, up) * coverage * (1 - pull * us);
    const float ab = a * blickK * lidGlossRow(glRow, up) * fmx(0, fmn(hi, bLo) - lo);   // the light, the row's (sim lid())
    const float arF = a * rimK * fmx(0, fmn(hi, 0.5f) - fmx(lo, -0.5f));
    const float arB = a * rimBK * fmx(0, hi - fmx(lo, bLo));
    RGB P{0, 0, 0}; float A = 0; int nL = 0; uint16_t cLast = 0;
    auto layer = [&](uint16_t col, float al) __attribute__((always_inline)) {
      if (al < 1 / 255.0f) return;
      const RGB C = to888(col); const float k = 1 - al;
      P.r = P.r * k + C.r * al; P.g = P.g * k + C.g * al; P.b = P.b * k + C.b * al;
      A = A * k + al; nL++; cLast = col;
    };
    layer(pull > 0 ? blend565(c, liquid, pull) : c, af); layer(blickC, fmn(1, ab));
    layer(rimC, fmn(1, arF)); layer(rimBC, fmn(1, arB));
    if (nL == 1) rowPxa(row, x, cLast, A);
    else if (nL > 1) {
      const RGB B = to888(__builtin_bswap16(row[x])); const float k = 1 - A;
      row[x] = __builtin_bswap16(q({B.r * k + P.r, B.g * k + P.g, B.b * k + P.b}));
    }
  }
}
static inline float luma(RGB c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b; }

// Ambient-light desaturation (params.ambientLight, sim ambientize): a colour brighter than the
// diffuse body luma reads as a reflection of the neutral room light — grey of the same luma —
// instead of the liquid glowing brighter in its own colour. Full desaturation at twice the body luma.
// Callers scale amt by the liquid's opacity (ambientAmt): bright areas of a transparent liquid are
// mostly light transmitted through it (tinted), so full desaturation would leave it colourless.
static inline RGB ambientize(RGB c, float bodyL, float amt) {
  if (amt <= 0) return c;
  float l = luma(c);
  float k = amt * fmn(1, fmx(0, (l - bodyL) / bodyL));
  return k > 0 ? mix(c, RGB{l, l, l}, k) : c;
}
// Diffuse body luma: the ambientize reference (sim ambientBodyL).
static inline float ambientBodyL(const Params &p) {
  return fmx(1, luma(scale(hexToRgb(p.liquid), p.brightness * p.liquidBright)));
}
// Effective ambientize amount: the knob, scaled down by transparency (sim ambientAmt).
static inline float ambientAmt(const Params &p) {
  return p.ambientLight * (1 - clampf(p.liquidTransparency, 0, 1));
}

// Per-column streak factor 0.82..1 for the dried traces (subtle texture, not stripes) — the same
// integer hash as the sim's traceStreak, so both smears show identical striations (no shimmer).
static inline float traceStreak(uint32_t n) {
  uint32_t h = n * 2654435761u + 0x9E3779B9u;
  h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
  return 0.82f + 0.18f * ((h >> 16) * (1.0f / 65535.0f));
}
// Wet film (step 3d, see sim): the film a fully drawn receding line leaves, h = eta * R, eta = filmEta(p)
// (physics.cpp, once per frame per tube).
// Film tables, immutable once render_init built them (PSRAM: internal RAM has no 5 KB to spare):
// FILM_PHI[i] = path fraction 1/256 through the annular film at (2 eta - eta^2)/(1 - u^2) = i/256;
// FILM_LG[v] = -log2 of the decoded sRGB channel v, Q8; FILM_EX[m] = sRGB encoding of 2^(-m/256). Same
// formulas, rounding and index math as the sim, so D^(1-f) C^f (linear light) comes out the same on both sides.
// The residue takes the same law, B^(1-tau) C^tau against the tube back (ResidueTint).
static uint16_t *FILM_PHI = nullptr, *FILM_LG = nullptr;
static uint8_t *FILM_EX = nullptr;
static double srgbLin(double c) { return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4); }
static double srgbEnc(double l) { return l <= 0.0031308 ? 12.92 * l : 1.055 * pow(l, 1 / 2.4) - 0.055; }
static void buildFilmLuts() {
  for (int i = 0; i <= 256; i++) FILM_PHI[i] = (uint16_t)floor(256 * (1 - sqrt(1 - i / 256.0)) + 0.5);
  for (int v = 0; v < 256; v++) { const double lg = floor(-log2(srgbLin((v < 1 ? 1 : v) / 255.0)) * 256 + 0.5); FILM_LG[v] = (uint16_t)(lg > 4095 ? 4095 : lg); }
  for (int m = 0; m < 4096; m++) FILM_EX[m] = (uint8_t)floor(255 * srgbEnc(pow(2.0, -m / 256.0)) + 0.5);
}
// The fizz's dark targets (impl3 step 2, model A of docs/fizz-meniscus/astra-model4-dark-overlap-tone.md; sim
// fizzDarkTargets, the same doubles): D_wet = [(1 - b) E + b B] T^l per channel (E = 0.03 I_room the room's dark share,
// B the panel-dimmed tube back, T = t + (1 - t) L, linear light; b 0.35, l 2 bore diameters), the submerged dark; D_air =
// 0.03 I_room in display space (~6/255), the dry cap's outline. Per look (planFizz's depth levels), not per pixel.
static void fizzDarkTargets(const Params &p, uint16_t &wet, uint16_t &air) {
  const double E = 0.03 * srgbLin(clampf(p.brightness, 0, 1)), t = clampf(p.liquidTransparency, 0, 1);
  const RGB L = hexToRgb(p.liquid), B = scale(hexToRgb(p.tubeBack), p.brightness);
  const float Lc[3] = {L.r, L.g, L.b}, Bc[3] = {B.r, B.g, B.b}; float w[3];
  for (int c = 0; c < 3; c++) {
    const double T = t + (1 - t) * srgbLin(Lc[c] / 255.0), Bl = srgbLin(clampf(Bc[c], 0, 255) / 255.0);
    w[c] = (float)(255 * srgbEnc((0.65 * E + 0.35 * Bl) * (T * T)));
  }
  const float a = 255 * 0.03f * clampf(p.brightness, 0, 1);   // D_air: 0.03 I_room in display space (near-black; sim)
  wet = q(RGB{w[0], w[1], w[2]}); air = q(RGB{a, a, a});
}
// A negative surfaceTone as optical depth (impl3 step 4, model C of docs/fizz-meniscus/astra-model4-dark-overlap-tone.md;
// sim surfaceDepth): n = clamp(-tone, 0, 1), M = 1 + 0.65 n + 3.35 n^2, per channel K_c = round(256 (M - 1) (-log2 T_c)),
// T_c = t + (1 - t) L_c (linear): depthFilter takes a colour through the extra path, C0 T^(M - 1) (FILM_LG / FILM_EX).
static void surfaceDepth(const Params &p, bool &on, float &M, int K[3]) {
  on = p.surfaceTone < 0; M = 1; K[0] = K[1] = K[2] = 0;
  if (!on) return;
  const float n = fmn(1, -p.surfaceTone); M = (1 + 0.65f * n) + (3.35f * n) * n;
  const double t = clampf(p.liquidTransparency, 0, 1); const RGB L = hexToRgb(p.liquid); const float Lc[3] = {L.r, L.g, L.b};
  for (int c = 0; c < 3; c++) {
    const double T = t + (1 - t) * srgbLin(Lc[c] / 255.0);
    K[c] = T > 0 ? (int)fmn(4095, (float)floor(256 * ((double)M - 1) * -log2(T) + 0.5)) : 4095;
  }
}
static uint16_t depthFilter(uint16_t c, const int K[3]) {
  const RGB C = to888(c);
  auto ch = [&](int v, int k) -> int { if (v <= 0) return 0; const int i = FILM_LG[v] + k; return FILM_EX[i > 4095 ? 4095 : i]; };
  return rgb565(ch((int)C.r, K[0]), ch((int)C.g, K[1]), ch((int)C.b, K[2]));
}
// The film path fraction through a row, 1/256, for thickness eta (sim filmRowT).
static inline int filmRowT(float eta, float kRow) {
  if (eta <= 0) return 0;
  const float q = eta * (2 - eta) * kRow;
  return q >= 1 ? 256 : FILM_PHI[(int)(q * 256 + 0.5f)];
}
// 1 - smoothstep(t), t clamped to 0..1 (sim ease): the imminent zone's eases, 1 at the line, 0 at its reach.
static inline float ease(float t) { const float s = clampf(t, 0, 1); return 1 - s * s * (3 - 2 * s); }
// The residue zones of one strip row (drawTube step 3d, [z0, z1)): the soft ramp over plain residue, or near a
// sheared / filmed edge the imminent residue and the wet film (see the comments at the call). Step 6: out of drawTube
// (noinline): inline, its ~40 live values spilled every pixel. The same expressions, in the same order.
// The residue blur's cross-frame memo (drawTube, step 6): the key of the last traceA (filmV; the columns computed
// [a0, a1) and read [c0, c1) of traceRaw) and the per-frame dirty flags. PSRAM, one per tube (render_init).
// blkMax: the largest traceA of each TRACE_BLK-column block over [a0, a1) (traceFillLutI's skip test).
struct TraceMemo { bool valid; float filmV; int a0, a1, c0, c1, aLo, aHi; uint8_t dirty[TUBE_LENGTH_PX];
                   uint16_t blkMax[(TUBE_LENGTH_PX + TRACE_BLK - 1) / TRACE_BLK]; };
// mode (a segment's: residueRowMode / residueZones): on a thin row or segment every residue sample has depthF + 0.5 < 1,
// so T = (int)(fmx(dF, fw) + 0.5) is (int)(fw + 0.5) (fw >= dF wherever that shows, else both give 0): the sampling goes,
// and with it the shift (it only moves the sample), and the film term of a side whose term is exactly +0 on the row.
struct ZoneRow {
  const uint16_t *traceA; const ResidueTint *tint;
  float ex, exL, hw, invSoftW, xm, invBW, invN, shL, shR, invZL, invZR, etaL, etaR, kRow, visL, visR;
  int softW, xrL, xr, a0, a1; bool rowPlain;
  // the segment modes' inputs (residueRowMode / residueZones): the span's largest coat, trZ, TraceMemo::blkMax, and the
  // two zone segments [zl0, zl1) and [zr0, zr1)
  int aHi, trZ; const uint16_t *blkMax; int zl0, zl1, zr0, zr1;
};
TUBE_IRAM static void __attribute__((noinline)) traceZoneRow(uint16_t *row, int z0, int z1, const ZoneRow &z, int mode) {
  const ResidueTint &tint = *z.tint; const uint16_t *traceA = z.traceA;
  const float ex = z.ex, exL = z.exL, hw = z.hw, invSoftW = z.invSoftW, xm = z.xm, invBW = z.invBW, invN = z.invN;
  const bool thin = mode & 1;
  const float shL = thin ? 0.0f : z.shL, shR = thin ? 0.0f : z.shR, invZL = z.invZL, invZR = z.invZR, kRow = z.kRow;
  const float etaL = thin && !(mode & 2) ? 0.0f : z.etaL, etaR = thin && !(mode & 4) ? 0.0f : z.etaR;
  const float visL = z.visL, visR = z.visR;
  const int softW = z.softW, xrL = z.xrL, xr = z.xr, a0 = z.a0, a1 = z.a1; const bool rowPlain = z.rowPlain;
  for (int x = z0; x < z1; x++) {
    const float cr = ex + hw - x - 0.5f, cl = x + 0.5f - exL + hw;
    const float cov = softW > 0
      ? clampf((cr < cl ? cr : cl) * invSoftW, 0, 1)
      : (x >= xrL && x < xr ? 1.0f : 0.0f);
    if (cov >= 1) continue;
    if (rowPlain) {
      const int T = traceA[x] ? tint.depthT(traceA[x]) : 0;
      if (T > 0) row[x] = __builtin_bswap16(tint.at(T));
      continue;
    }
    const float oL = exL - x - 0.5f, oR = x + 0.5f - ex, bt = clampf((x + 0.5f - xm) * invBW + 0.5f, 0, 1);
    float sh = 0, fw = 0;
    if (bt < 1) { const float k = 1 - bt, wN = ease(oL * invN); if (shL != 0) sh += k * shL * ease(oL * invZL); if (etaL > 0) fw += k * filmRowT(etaL * wN, kRow) * wN * visL; }
    if (bt > 0) { const float wN = ease(oR * invN); if (shR != 0) sh += bt * shR * ease(oR * invZR); if (etaR > 0) fw += bt * filmRowT(etaR * wN, kRow) * wN * visR; }
    int T;
    if (thin) T = (int)(fw + 0.5f);   // see ZoneRow
    else {
      const float xf = x - sh;
      const int i0 = (int)ffloor(xf);
      const float ft = xf - i0;
      const float r0 = i0 >= a0 && i0 < a1 ? (float)traceA[i0] : 0.0f, r1 = i0 + 1 >= a0 && i0 + 1 < a1 ? (float)traceA[i0 + 1] : 0.0f;
      T = (int)(fmx(r0 + r1 > 0 ? tint.depthF(r0 + (r1 - r0) * ft) : 0.0f, fw) + 0.5f);
    }
    if (T > 0) row[x] = __builtin_bswap16(tint.at(T));
  }
}

// drawTube 3d, per residue row: bit 1 = thin (no coat of the span [a0, a1) shows on the row: every depth it samples, in the
// fill, the sheared spans and the zone, is of a coat A <= aHi, a column or interpolated between two, and depthT / depthF
// are non-decreasing in A, so each is 0 when aHi's phi index is below trZ; the fill and sheared spans write nothing then,
// the zone only its film: ZoneRow::thin). That index is floor(v), v = (aHi K + 2^15) / 2^16, in depthT; depthF's float
// forms of it (rounded product + 0.5, or fused) stay within ~5e-5 of v below index 257, so they can only reach floor(v) + 1
// when v is within 2^-10 of it: the bound takes that one then. Bits 2 / 4, on a thin row: the home / time edge's film term
// can be non-zero. It is exactly +0 when that film is off, or when every filmRowT index it takes is 0: eta wN <= eta <= 1
// (wN <= 1) and eta (2 - eta) kRow rises with eta, so the index stays 0 while the bound is below a quarter of the rounding
// step (its own rounding: a few ulp). Flash: once a row, no IRAM to spare.
static int coatMode(uint32_t aMax, const ZoneRow &z) {   // aMax: the largest coat any sample can take
  const uint64_t v = (uint64_t)aMax * z.tint->K + 32768u;
  const uint64_t idx = (v >> 16) + ((v & 0xffffu) >= 0xffffu - 63 ? 1 : 0);
  if ((idx < 256 ? (int)idx : 256) >= z.trZ) return 0;
  const float kRow = z.kRow;
  auto film = [kRow](float eta) { return !(eta <= 0 || (eta <= 1 && eta * (2 - eta) * kRow * 256 < 0.25f)); };
  return 1 | (film(z.etaL) ? 2 : 0) | (film(z.etaR) ? 4 : 0);
}
static int __attribute__((noinline)) residueRowMode(const ZoneRow &z) { return coatMode((uint32_t)z.aHi, z); }
// The row's two zone segments (drawTube 3d), each by its mode: the row's, or on a row that is not thin the segment's own:
// its samples lie within S >= |shL| + |shR| + 1 px of it (the shift sums shL and shR scaled by weights <= 1; a sample takes
// the floor column and the next), so the largest coat they can take is the largest blkMax over those columns in [a0, a1)
// (0 past them). A thin segment writes only a film (ZoneRow): none on a plain row. Flash, like residueRowMode.
static void __attribute__((noinline)) residueZones(uint16_t *row, const ZoneRow &z, int rowMode) {
  const float shAbs = fabsf(z.shL) + fabsf(z.shR);
  const int S = shAbs < (float)TUBE_LENGTH_PX ? (int)shAbs + 2 : TUBE_LENGTH_PX + 2;
  for (int seg = 0; seg < 2; seg++) {
    const int z0 = seg ? z.zr0 : z.zl0, z1 = seg ? z.zr1 : z.zl1;
    if (z1 <= z0) continue;
    int mode = rowMode;
    if (!mode) {
      const int c0 = z0 - S > z.a0 ? z0 - S : z.a0, c1 = z1 + S < z.a1 ? z1 + S : z.a1;
      uint32_t m = 0;
      for (int b = c0 / TRACE_BLK; b * TRACE_BLK < c1; b++) if (z.blkMax[b] > m) m = z.blkMax[b];
      mode = coatMode(m, z);
    }
    if (mode == 0 || (mode > 1 && !z.rowPlain)) traceZoneRow(row, z0, z1, z, mode);
  }
}

// Per-channel LUTs built once with the exact float formulas they replace (bit-exact with the sim):
// sprite alpha 0..255 -> blend fraction; tick emboss highlight / shadow of an expanded 565 channel.
static uint16_t LUT_alphaT16[256];
static uint8_t LUT_embHi[256], LUT_embLo[256];
// A 565 colour as expand565's three 8-bit channels in one word, r | g << 8 | b << 16: EXP565[2 hi] | EXP565[2 lo + 1]
// for its high / low byte (each byte's bits land in disjoint places, g's from both; interleaved: one base register).
// The sprite digit runs blend with it (blendLanesSw): no per-pixel unpacking, and a strip pixel is read in its
// byte-swapped layout as it is. 2 KB, PSRAM, built once by render_init (always cache-hot in the digit pass).
static uint32_t *EXP565 = nullptr;
static void buildLuts() {
  for (int v = 0; v < 256; v++) {
    LUT_alphaT16[v] = (uint16_t)alphaT(v / 255.0f);
    LUT_embHi[v] = (uint8_t)jround(clampf((float)v + (255.0f - (float)v) * 0.7f, 0, 255));
    LUT_embLo[v] = (uint8_t)jround(clampf((float)v * 0.25f, 0, 255));
  }
  if (EXP565) for (int v = 0; v < 256; v++) {
    const uint32_t r5 = v >> 3, gh = v & 7, gl = v >> 5, b5 = v & 31;   // high byte: r5 g[5:3]; low byte: g[2:0] b5
    EXP565[2 * v] = ((r5 << 3) | (r5 >> 2)) | (((gh << 5) | (gh >> 1)) << 8);
    EXP565[2 * v + 1] = ((gl << 2) << 8) | (((b5 << 3) | (b5 >> 2)) << 16);
  }
}
static inline uint32_t lanes565(uint16_t c) { return EXP565[(c >> 8) * 2] | EXP565[(c & 0xff) * 2 + 1]; }
static inline uint32_t lanesSw(uint16_t s) { return EXP565[(s & 0xff) * 2] | EXP565[(s >> 8) * 2 + 1]; }   // a strip pixel (byte-swapped)
// blend565T(a, b, T) for 0 < T < 256 on lanes (a = lanes of the pixel behind, b = of the mark), in the strip's
// byte-swapped layout: the same lane arithmetic, the result packed straight into the swapped bit positions.
static inline uint16_t blendLanesSw(uint32_t a, uint32_t b, uint32_t T) {
  const uint32_t arb = a & 0x00ff00ffu, ag = (a >> 8) & 0xff;
  const uint32_t rb = (arb << 8) + ((b & 0x00ff00ffu) - arb) * T + 0x00800080u;   // lanes as blend565T
  const uint32_t g = (ag << 8) + (((b >> 8) & 0xff) - ag) * T + 128;
  return (uint16_t)(((rb >> 8) & 0xf8) | ((rb >> 19) & 0x1f00) | ((g >> 13) & 7) | ((g << 3) & 0xe000));
}
static inline uint16_t embossHi(uint16_t c) { int r, g, b; expand565(c, r, g, b); return rgb565(LUT_embHi[r], LUT_embHi[g], LUT_embHi[b]); }
static inline uint16_t embossLo(uint16_t c) { int r, g, b; expand565(c, r, g, b); return rgb565(LUT_embLo[r], LUT_embLo[g], LUT_embLo[b]); }
// Edge shade, folded into the producers (STATUS "Edge shade"): a colour of a row darkened toward black by the row's
// factor T (1/256) is blend565T(c, 0, T), the integers of the old post-pass; m = 256 - T. Every stage takes its colours
// darkened this way (palette rows, mark colours) and the constants it mixes in (white, the contrast floor) by m.
static inline uint16_t shade565(uint16_t c, int T) { return blend565T(c, 0, T); }
// The emboss highlight of a darkened mark: toward the row's white W = (255 m + 128) >> 8 by 179/256 (embossHi's 0.7),
// integers (sim embossOf). m = 256: embossHi itself.
static inline uint16_t embossHiM(uint16_t c, int m) {
  if (m >= 256) return embossHi(c);
  int r, g, b; expand565(c, r, g, b); const int W = (255 * m + 128) >> 8;
  return rgb565(r + (((W - r) * 179 + 128) >> 8), g + (((W - g) * 179 + 128) >> 8), b + (((W - b) * 179 + 128) >> 8));
}
// shade565 as channel tables for the per-pixel colours (sprite digit texels): SHADE_LUT + 128 T, [0, 32) red, [32, 96)
// green, [96, 128) blue, each in its 565 place. 257 x 128 x 2 B = 64.3 KB, PSRAM, built once by render_init.
static uint16_t *SHADE_LUT = nullptr;
static inline const uint16_t *shadeLutOf(int T) { return T > 0 ? SHADE_LUT + 128 * (T < 256 ? T : 256) : nullptr; }
static inline uint16_t shadeL(const uint16_t *l, uint16_t c) { return l[c >> 11] | l[32 + ((c >> 5) & 63)] | l[96 + (c & 31)]; }
static void buildShadeLut() {
  for (int T = 0; T <= 256; T++) {
    uint16_t *l = SHADE_LUT + 128 * T;
    for (int c = 0; c < 32; c++) { l[c] = shade565((uint16_t)(c << 11), T); l[96 + c] = shade565((uint16_t)c, T); }
    for (int c = 0; c < 64; c++) l[32 + c] = shade565((uint16_t)(c << 5), T);
  }
}

TubeLayout tubeLayout(const Params &p) {
  int H = (int)jround(p.tubeHeight); H = H < 4 ? 4 : H > TUBE_HEIGHT_MAX ? TUBE_HEIGHT_MAX : H;
  auto y = [&](float v) { int r = (int)jround(v); return r < 0 ? 0 : r > PANEL_H - H ? PANEL_H - H : r; };
  return { H, y(p.hoursY), y(p.minutesY) };
}

// Each tube is drawn into an H x PANEL_W strip buffer (H ≤ TUBE_HEIGHT_MAX); panel-row y maps to
// strip row y - baseY. Anything outside the strip is clipped (the sim never draws there either).
// All working state lives in a per-tube `Tube` context (below) so the two tubes can render on
// different cores at the same time; nothing in this file is file-static and mutable per frame.
static const int L = TUBE_LENGTH_PX;
struct Tube;

// ---------------------------------------------------------------------------------------------
// palette
// ---------------------------------------------------------------------------------------------
// perf-cheap A': the palette's colour light in steps of LIGHT_KEY_Q (a held key moves a palette entry by <= 2 RGB565 LSB,
// sampled max on a 1/64 deg grid:
// docs/perf-cheap/tools/palstep.cpp), re-keyed when the exact light leaves the key by LIGHT_KEY_HYST (0.6 step). See sim.
#define LIGHT_KEY_Q 0.125f
#define LIGHT_KEY_HYST 0.075f
struct Palette {
  uint16_t rows[TUBE_HEIGHT_MAX], bubbleIn[TUBE_HEIGHT_MAX], tubeBackRows[TUBE_HEIGHT_MAX];
  uint16_t bubbleRimRows[TUBE_HEIGHT_MAX];   // fizz ring colour per row, dimmed by the cylinder's light (scalar bubbleRim: spirit bubble, pinpoint)
  uint16_t body, tubeBack, bubbleRim;
  float rowK[TUBE_HEIGHT_MAX];   // luma weight per row for front brightening (sim step 3a)
  uint16_t dryT[TUBE_HEIGHT_MAX]; // 1/256: what an empty tube transmits of the back per row (0 inside the wall band); fades rear marks behind air
  // cache key: light = the light its colours were made for (renderTube's lightKey, perf-cheap A'), hiTop = the highlight
  // band's row (from the exact light), gen, H
  uint32_t gen = 0; int H = 0; float light = 0; int hiTop = 0; bool valid = false;
  uint32_t ver = 0;   // counts the builds (ShadePal's key)
};
// The base stages' colours of an edge-shaded tube (the shade folded in, RowCache shadeF): per drawn row the palette's
// rows and the constant colours the stages mix in, darkened by the row's factor (shade565). Rebuilt with the palette
// (its band rows included) or the factors. PSRAM, one per tube (render_init).
struct ShadePal {
  uint32_t palVer = 0, shadeVer = 0; bool valid = false;
  uint16_t rows[TUBE_HEIGHT_MAX], tubeBackRows[TUBE_HEIGHT_MAX], bubbleIn[TUBE_HEIGHT_MAX], bubbleRim[TUBE_HEIGHT_MAX];
  uint16_t hiC[TUBE_HEIGHT_MAX], toneC[TUBE_HEIGHT_MAX], bandInner[TUBE_HEIGHT_MAX], bandRimC[TUBE_HEIGHT_MAX];
};

// buildPalette's light-independent library results per row, kept per (gen, H) (step 6: a moving light rebuilds the
// palette every frame, ~1-2 ms a tube, mostly these calls). Only the raw call results are kept: every expression
// that consumes them is evaluated as before, so the board's fused multiply-adds see the same operands.
// PSRAM, one per tube (render_init).
struct PalCache {
  uint32_t gen = 0; int H = 0; bool valid = false;
  float rimPow[TUBE_HEIGHT_MAX], dryExp[TUBE_HEIGHT_MAX], asinY[TUBE_HEIGHT_MAX], chord[TUBE_HEIGHT_MAX];
  float ambCos[TUBE_HEIGHT_MAX], reflExp[TUBE_HEIGHT_MAX];   // glassW
  // light-independent row terms of buildPalette, the same expressions: wall glow + rim, over the contents, dryT, the
  // back gradient and the body shading before the light mix
  float wall[TUBE_HEIGHT_MAX], wetRim[TUBE_HEIGHT_MAX], dryT[TUBE_HEIGHT_MAX]; RGB back[TUBE_HEIGHT_MAX], c0[TUBE_HEIGHT_MAX];
  float liqDry[TUBE_HEIGHT_MAX];   // weight of the empty tube's row over the contents: past their edge liqU (sim liqT)
  uint16_t wetT[TUBE_HEIGHT_MAX];  // 1/256: how much of a row over the contents shows them (sim pal.wetT; all 256 at wallWet 1): fades rear ticks behind them
  // 3e concave band colours per row, a function of the palette and the row cache only (buildBandRows, rebuilt with the
  // palette): inner shoulder, the lens / body mix under the outer colour, the rim colour, the back's luma weight
  uint16_t bandInner[TUBE_HEIGHT_MAX], bandLensMix[TUBE_HEIGHT_MAX], bandRimC[TUBE_HEIGHT_MAX]; float bandBackK[TUBE_HEIGHT_MAX];
  // the palette rows those band colours were made of (bandValid: since this pc's (gen, H)): a row whose body and back
  // colours did not change keeps them (a moving light changes ~1 row in 10 a frame)
  uint16_t bandKeyRow[TUBE_HEIGHT_MAX], bandKeyBack[TUBE_HEIGHT_MAX]; bool bandValid = false;
  float u[TUBE_HEIGHT_MAX];   // buildPalette's row position u (rim light), the same expression
};

// ---------------------------------------------------------------------------------------------
// bitmap fonts (digitFont 0..4)
// ---------------------------------------------------------------------------------------------
struct Font { uint8_t w, h; uint8_t g[10][8]; };
static const Font FONTS[] = {
  {3, 5, {{7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},{7,4,7,1,7},{7,4,7,5,7},{7,1,1,1,1},{7,5,7,5,7},{7,5,7,1,7}}},
  {4, 6, {{6,9,9,9,9,6},{2,6,2,2,2,7},{6,9,1,2,4,15},{14,1,6,1,9,6},{2,6,10,15,2,2},{15,8,14,1,9,6},{6,8,14,9,9,6},{15,1,2,4,4,4},{6,9,6,9,9,6},{6,9,9,7,1,6}}},
  {5, 7, {{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{31,2,4,2,1,17,14},{2,6,10,18,31,2,2},{31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12}}},
  {5, 7, {{31,17,17,17,17,17,31},{1,1,1,1,1,1,1},{31,1,1,31,16,16,31},{31,1,1,31,1,1,31},{17,17,17,31,1,1,1},{31,16,16,31,1,1,31},{31,16,16,31,17,17,31},{31,1,1,1,1,1,1},{31,17,17,31,17,17,31},{31,17,17,31,1,1,31}}},
  {6, 8, {{30,51,51,51,51,51,51,30},{12,28,12,12,12,12,12,63},{30,51,3,6,12,24,48,63},{62,3,3,30,3,3,51,30},{6,14,30,54,63,6,6,6},{63,48,48,62,3,3,51,30},{30,48,48,62,51,51,51,30},{63,3,6,12,24,24,24,24},{30,51,51,30,51,51,51,30},{30,51,51,31,3,3,3,30}}},
};
static const int NUM_FONTS = sizeof(FONTS) / sizeof(FONTS[0]);
static const int SPRITE_FONT = NUM_FONTS;

// ---------------------------------------------------------------------------------------------
// sprite glyphs: box-filtered from the flash sheet into the device box, cached per tube
// ---------------------------------------------------------------------------------------------
// Fixed pool per tube (3 B/px), allocated once at boot (render_init) in PSRAM: deterministic footprint, no
// heap traffic on param changes. Internal RAM cannot take it: the two DMA strips + BT controller leave
// <60 KB there. GLYPH_POOL_PX is sized for the sliders' worst case (sim PARAM_META): 10 glyphs of at most
// bw x bh = (GLYPH_EM_W x GLYPH_EM_H) * DIGIT_SCALE_MAX texels, each grown by DIGIT_SHADOW_OFFSET_MAX on the right and
// below, two planes (behind air / behind liquid) when the shadow is baked in; scale and offset are design px, so the wider tube's px scale (PX_SCALE_MAX) grows both sides (rounded up).
// A set that does not fit (values pushed past the sliders over serial) drops the glyphs past the budget
// (visible, not silent).
// The sheet the glyphs are filtered from has SPRITE_CELL_H rows (layout.h): at least the texels per pixel of the design
// (64 rows at px scale 1) on the widest tube.
static_assert(SPRITE_CELL_H >= 64 * PX_SCALE_MAX, "digit sprite sheets too small for the widest tube (layout.h SPRITE_CELL_H)");
#define GLYPH_CEIL(v) ((int)(v) + ((float)(int)(v) < (v)))
#define GLYPH_OFF_PX GLYPH_CEIL(DIGIT_SHADOW_OFFSET_MAX * PX_SCALE_MAX)
#define GLYPH_POOL_PX (10 * 2 * (GLYPH_CEIL(GLYPH_EM_W * DIGIT_SCALE_MAX * PX_SCALE_MAX) + GLYPH_OFF_PX) * (GLYPH_CEIL(GLYPH_EM_H * DIGIT_SCALE_MAX * PX_SCALE_MAX) + GLYPH_OFF_PX))
#define GLYPH_POOL_CAPS MALLOC_CAP_SPIRAM
// w x h texels (body plus the baked shadow margin); `adv` is the body width the layout advances by.
// Vertical watch (ScaledSet::rot): the planes are stored as the panel shows them — the glyph turned a quarter
// clockwise, its bottom row in column 0 — so w x h is the turned box and the draw pass needs no special case.
// c/a: the glyph as drawn behind air; cw/aw: as drawn behind liquid (the shadow composite depends on the
// liquid's transparency, see bakeShadow). Without a shadow both pairs alias the same plane.
// span[plane]: per row the first and one-past-last column with coverage (both 0 = empty row), so the
// compositor skips the transparent margins; nullptr when the glyph is taller than the span table.
struct ScaledGlyph { int w, h, adv; uint16_t *c, *cw; uint8_t *a, *aw; const uint8_t *span[2]; };
// Span table per tube (boot-time, PSRAM like the pool): 10 glyphs x 2 planes x GLYPH_SPAN_ROWS rows x 2 B.
// GLYPH_SPAN_ROWS covers GLYPH_BH_CAP plus the largest slider shadow offset; a glyph pushed taller
// (or wider than 255 columns) over serial draws without spans (full rows), never past the table.
#define GLYPH_BH_CAP 96   // tallest glyph drawn, rows (Labels::rows); the slider's worst case fits, more over serial is cut
#define GLYPH_SPAN_ROWS 128
static_assert(GLYPH_EM_H * DIGIT_SCALE_MAX * PX_SCALE_MAX <= GLYPH_BH_CAP && GLYPH_BH_CAP + GLYPH_OFF_PX <= GLYPH_SPAN_ROWS, "glyph caps vs the sliders");
#define GLYPH_SPAN_BYTES (10 * 2 * GLYPH_SPAN_ROWS * 2)
struct ScaledSet {
  int sheet = -1, bw = 0, bh = 0; float brightness = -1, tintAmt = -1, tone = 0; uint32_t tint = 0;
  int shadow = -2, shadowOff = 0; float shadowA = -1, transK = -1; bool rot = false;
  float floorC = -1; uint16_t floorR = 0;   // contrast floor baked into the behind-liquid plane (bakeFloor), 0 = none
  ScaledGlyph g[10] = {};
  uint16_t *poolC = nullptr; uint8_t *poolA = nullptr; uint8_t *poolS = nullptr;
};
// ---------------------------------------------------------------------------------------------
// marks (ticks + labels) seen through the liquid
// ---------------------------------------------------------------------------------------------
// Integer version of the sim's throughLiquid (luma in 1/1000 units, blend fractions in 1/256).
// T = liquidTransparency in 1/256, C = contrast in 1/1000 (both hoisted into Mark).
static uint16_t throughLiquid(uint16_t bg, uint16_t mark, int T, int C) {
  if (C <= 0) return blend565T(bg, mark, T);   // no contrast floor: skip both luminance calculations
  int Br, Bg, Bb, Mr, Mg, Mb;
  expand565(bg, Br, Bg, Bb); expand565(mark, Mr, Mg, Mb);
  int cr = Br + (((Mr - Br) * T + 128) >> 8), cg = Bg + (((Mg - Bg) * T + 128) >> 8), cb = Bb + (((Mb - Bb) * T + 128) >> 8);
  int lb = 299 * Br + 587 * Bg + 114 * Bb, lc = 299 * cr + 587 * cg + 114 * cb, d = lc - lb;
  if (abs(d) >= C) return rgb565(cr, cg, cb);
  int dir = d != 0 ? (d > 0 ? 1 : -1) : (lb > 110000 ? -1 : 1);
  int target = lb + dir * C; if (target < 0) target = 0; if (target > 255000) target = 255000;
  if (dir < 0) {
    int den = lc < 1000 ? 1000 : lc;   // scale toward black
    cr = (cr * target + den / 2) / den; cg = (cg * target + den / 2) / den; cb = (cb * target + den / 2) / den;
  } else {
    int den = 255000 - lc; if (den < 1000) den = 1000;   // mix toward white
    int K = (target - lc) * 256 / den; if (K > 256) K = 256; if (K < 0) K = 0;
    cr += ((255 - cr) * K + 128) >> 8; cg += ((255 - cg) * K + 128) >> 8; cb += ((255 - cb) * K + 128) >> 8;
  }
  if (cr > 255) cr = 255; if (cg > 255) cg = 255; if (cb > 255) cb = 255;
  return rgb565(cr, cg, cb);
}
// The same on an edge-shaded row (m = 256 - the row's factor, < 256): bg and mark arrive darkened by m / 256, so every
// constant of the floor is too (contrast, the near-black test, white): the result is the unshaded one darkened, up to
// rounding (sim throughLiquidM, the same integers). u: the mark's own colour before the shade (low half) and its row's
// unshaded body colour (high half). Over the body (the usual case: a mark over the liquid), the floor is the unshaded
// one darkened, exactly: its direction is the original pixel's and ink's whatever the quantisation did. Elsewhere the
// pixel behind before the shade is not kept anywhere: the floor runs on the darkened pair, and where the shade made them
// one colour its direction comes from markU's luma against the pixel behind brought back up (lb 256 / m).
static uint16_t __attribute__((noinline)) throughLiquidM(uint16_t bg, uint16_t mark, int T, int C, int m, uint32_t u) {
  if (C <= 0) return blend565T(bg, mark, T);
  {   // the pixel behind is the row's body and the mark its own colour, both darkened: the unshaded result, darkened
    const uint16_t markU = (uint16_t)u, bodyU = (uint16_t)(u >> 16);
    if (bg == blend565T(bodyU, 0, 256 - m) && mark == blend565T(markU, 0, 256 - m)) return blend565T(throughLiquid(bodyU, markU, T, C), 0, 256 - m);
  }
  int Br, Bg, Bb, Mr, Mg, Mb;
  expand565(bg, Br, Bg, Bb); expand565(mark, Mr, Mg, Mb);
  int cr = Br + (((Mr - Br) * T + 128) >> 8), cg = Bg + (((Mg - Bg) * T + 128) >> 8), cb = Bb + (((Mb - Bb) * T + 128) >> 8);
  int lb = 299 * Br + 587 * Bg + 114 * Bb, lc = 299 * cr + 587 * cg + 114 * cb, d = lc - lb;
  const int Cm = (C * m + 128) >> 8, W = (255 * m + 128) >> 8, top = 1000 * W, dark = (110000 * m + 128) >> 8, den0 = ((1000 * m + 128) >> 8) + 1;
  if (abs(d) >= Cm) return rgb565(cr, cg, cb);
  int dir = d != 0 ? (d > 0 ? 1 : -1) : (lb > dark ? -1 : 1);
  if (d == 0 && T > 0) {
    const uint16_t markU = (uint16_t)u, bodyU = (uint16_t)(u >> 16);
    int Ur, Ug, Ub; expand565(markU, Ur, Ug, Ub);
    if (bg == blend565T(bodyU, 0, 256 - m)) {   // the unshaded floor's own test on the body
      int Pr, Pg, Pb; expand565(bodyU, Pr, Pg, Pb);
      const int lr = Pr + (((Ur - Pr) * T + 128) >> 8), lg = Pg + (((Ug - Pg) * T + 128) >> 8), lbb = Pb + (((Ub - Pb) * T + 128) >> 8);
      const int lU = 299 * Pr + 587 * Pg + 114 * Pb, dU = 299 * lr + 587 * lg + 114 * lbb - lU;
      dir = dU != 0 ? (dU > 0 ? 1 : -1) : (lU > 110000 ? -1 : 1);
    } else {
      const int e = 299 * Ur + 587 * Ug + 114 * Ub - lb * 256 / m;
      if (e != 0) dir = e > 0 ? 1 : -1;
    }
  }
  int target = lb + dir * Cm; if (target < 0) target = 0; if (target > top) target = top;
  if (dir < 0) {
    int den = lc < den0 ? den0 : lc;   // scale toward black
    cr = (cr * target + den / 2) / den; cg = (cg * target + den / 2) / den; cb = (cb * target + den / 2) / den;
  } else {
    int den = top - lc; if (den < den0) den = den0;   // mix toward the row's white
    int K = (target - lc) * 256 / den; if (K > 256) K = 256; if (K < 0) K = 0;
    cr += ((W - cr) * K + 128) >> 8; cg += ((W - cg) * K + 128) >> 8; cb += ((W - cb) * K + 128) >> 8;
  }
  if (cr > 255) cr = 255; if (cg > 255) cg = 255; if (cb > 255) cb = 255;
  return rgb565(cr, cg, cb);
}
// m: 256 = an unshaded row (the plain integers); u: the mark's colour before the shade | its row's body << 16 (throughLiquidM).
static inline uint16_t throughLiquid(uint16_t bg, uint16_t mark, int T, int C, int m, uint32_t u) {
  return m < 256 ? throughLiquidM(bg, mark, T, C, m, u) : throughLiquid(bg, mark, T, C);
}

// rel = +1 / -1: emboss highlight / shadow of body colour c, derived after the liquid pass.
// Liquid column bounds per tube row in panel coordinates: liquid where lo <= x < hi.
// Concave surface band of one tube for the rear-mark compositor (render frame, before the `remaining`
// mirror; 0 = time edge, dir +1, 1 = home edge, dir -1): per row the profile x, the outward stroke width
// (0 = no band) and the fill / blick / rim weights, stroke opacity included. See sim BandInfo / markFn.
// lid (desk view, drawTube lidRow): the time edge's band is the lid, xm[0] its front contact line, w[0] its height,
// fill[0] its opacity a (not x surfaceFill: the marks' liquid path), rimB its back contour's weight per a x min(1, w / 2),
// law / lidQ its liquid (lid_law.h) and per row the chord share q (Tube::lidLaw; null without a lid), lidPb surfaceBand's
// share of it (min(1, strokeA / LID_BAND_FULL); 0 without a lid), lidRimW its back contact band's width px (lidRimW;
// the light runs up to it, lidGloss; LID_BACK_W without a lid), lidDens the lid's depth (1 + LID_DENS strokeA
// surfaceFill; 1 without a lid). The new fields last:
// the hot kernels' offsets of the others unchanged.
struct BandInfo { const float *xm[2], *w[2], *fill[2], *blick[2], *rim[2]; float pull[2], hw; bool mirror; int L; bool lid; float rimB;
                  const LidLaw *law; const float *lidQ; float lidPb; float lidRimW; float lidDens; const float *lidGlR;   // lidGlR: the rows' light (LidLawState glR)
                  float lidDens0, lidX, omt;   // model C (surfaceTone < 0): the legacy depth, its extra lidDens0 (M - 1) (0: off), 1 - the law's t
                  // model C: a convex nose's extra path for the rear marks under it (its lead tw < 0 in fill[side][ry] where w is
                  // 0; opacity noseK (1 - sqrt(t / tw)) min(1, -tw), the path's transmission noseTX = t^(M - 1)); noseK 0: off
                  float noseK, noseTX; };
// Liquid body bounds per tube row (panel frame) plus, when drawn, the surface band past them.
struct Edges { const float *lo, *hi; const BandInfo *band = nullptr; };
struct Mark {
  Tube &t; int y0; Edges edges; bool onTop; int T, C;   // T: transparency 1/256, C: contrast 1/1000
  int Cin;       // the floor inside the liquid: C, or 0 where it is baked into the plane (bakeFloor)
  bool bakedT;   // the mark's coverage already includes the liquid's transparency (sprite digits with a baked shadow, see bakeShadow)
  const uint16_t *wetT = nullptr;   // rear ticks: behind the contents the mark fades as they do (PalCache::wetT, sim markFn wetT)
  const uint16_t *shade = nullptr;  // edge shade per tube row (Tube::shF, or rc.shadeT after a strip lens): the mark's colours darkened by it, null = none
  Mark(Tube &t_, int y0_, Edges e, const Params &p, bool onTop_, float contrast, bool bakedT_ = false, bool floorBaked = false) : t(t_), y0(y0_), edges(e), onTop(onTop_), bakedT(bakedT_) {
    T = (int)(p.liquidTransparency * 256 + 0.5f); if (T < 0) T = 0; if (T > 256) T = 256;
    C = (int)(contrast * 1000 + 0.5f); Cin = floorBaked ? 0 : C;
  }
  // covT: coverage in 1/256 (256 = opaque)
  inline void operator()(int x, int y, uint16_t c, int covT = 256, int rel = 0) const;
#ifdef TICK_PROF
  uint32_t *prof = nullptr;   // -DTICK_PROF: the tick layer's counters (Tube::tickProf); null for every other mark
  void profPixel(int x, int y, uint16_t c, int covT, int rel) const;
#endif
  // A rear mark within the concave surface band's footprint (see sim markFn); false when the pixel is outside
  // it, or inside the body where the band lets everything through — the plain paths then apply.
  bool bandMark(int x, int y, int ry, uint16_t c, int covT, int rel, bool inside, int m, uint32_t cU) const;
  // Whether the mark at (x, tube row ry) is composited through the liquid — the same test operator() applies.
  inline bool inLiquid(int x, int ry) const { return !onTop && x >= edges.lo[ry] && x < edges.hi[ry]; }
  // A mark pixel over the liquid: its colour through the liquid (contrast floor included); covT is updated.
  inline uint16_t wetColour(uint16_t bg, uint16_t c, int &covT, int m = 256, uint32_t cU = 0) const { return wetColourT(bg, c, covT, T, Cin, bakedT, 0, m, cU); }
  // bakedT: the texel as is without a floor; with one, the colour the glyph shows at full glyph coverage —
  // the texel over the liquid at a = max(T, cov) — is floored and blended by the rest, cov / a (sim markFn).
  // recipT (optional, from recipOf(T)): the division by T as a multiply.
  // m: the row's edge shade (throughLiquid), 256 = none.
  static inline uint16_t wetColourT(uint16_t bg, uint16_t c, int &covT, int T, int C, bool bakedT, uint32_t recipT = 0, int m = 256, uint32_t cU = 0) {
    if (!bakedT) return throughLiquid(bg, c, T, C, m, cU);
    if (C <= 0) return c;
    if (covT >= T) { const int a = covT; covT = 256; return throughLiquid(bg, c, a, C, m, cU); }   // (cov * 256 + cov / 2) / cov
    const uint32_t n = (uint32_t)(covT * 256 + (T >> 1));
    covT = recipT ? (int)(((uint64_t)n * recipT) >> 32) : (int)(n / T);
    return throughLiquid(bg, c, T, C, m, cU);
  }
  // ceil(2^32 / d) for 1 <= d <= 256: (n * recipOf(d)) >> 32 == n / d exactly for n < 2^24.
  static inline uint32_t recipOf(int d) { return d > 0 ? 0xFFFFFFFFu / (uint32_t)d + 1 : 0; }
};

#define PIE_LANES 144     // a SIMD run's lanes: <= FRAC_RUN_MAX pixels plus <= 7 lanes before it, in whole 16-B blocks
#define FRAC_RUN_MAX 130  // a run's part: a copy spans at most gw + 1 <= 129 columns (gw is capped at 128)
// The digit kernels' scratch, one per Tube (both tubes render at once, one per core), allocated once by render_init,
// 16-B aligned: internal RAM in LCD fast mode (the SIMD lanes are rewritten every run), else PSRAM (the BLE window, the
// AMOLED). 1,119 B a tube with the alignment slack, 1,407 B with -DDIGIT_VERIFY. Never on the render tasks' stacks (4 KB,
// several frames deep under these kernels).
struct DigitScratch {
  int16_t T[PIE_LANES] __attribute__((aligned(16)));    // SIMD lanes: coverage (PieRun)
  uint16_t C[PIE_LANES] __attribute__((aligned(16)));   // SIMD lanes: colour (PieRun)
  uint32_t row[FRAC_RUN_MAX];                           // scalar fractional run: covT << 16 | colour
#ifdef DIGIT_VERIFY
  uint16_t want[PIE_LANES];                             // -DDIGIT_VERIFY: the scalar blend PieRun::end compares with
#endif
};
#if DIGIT_PIE
// The last fractional run's taps (spriteRunFrac, SIMD path): under a magnifying lens neighbouring strip rows sample the
// same source row, so a glyph row repeats the one before it with the same run and only the blend is new. Reset by
// planLabels every frame (a memo within the digit pass, never across frames). Keyed on the tap weights too: the dry
// and the wet copy take different ones.
#define FRAC_MEMO_MAX FRAC_RUN_MAX
struct FracMemo {
  const uint8_t *a0, *a1; const uint16_t *cq; int m, nIn, p0, p1, q0, q1, scaleT, mode, w00, w10, w01, w11; bool valid;
  int16_t T[FRAC_MEMO_MAX]; uint16_t C[FRAC_MEMO_MAX];
};
#endif
#define LABELS_MAX 12   // a tube's labels: 12 h at step 1, 60 min at step 5 (the sliders' smallest); more over serial is cut
struct Label { int x0, y; char text[3]; int len; int adv[2]; };   // y: panel row of the first glyph's top
struct Labels {
  Label list[LABELS_MAX]; int n; int bw, bh, ry0, ry1, yTop; ScaledGlyph *sprite; const Font *font; int gap;
  uint16_t rows[GLYPH_BH_CAP]; int16_t sourceRows[TUBE_HEIGHT_MAX]; int shadow, shadowT, shadowOff;   // shadow colour (-1 = none), opacity 1/256, px offset
  int16_t drySourceRows[TUBE_HEIGHT_MAX]; int dryRy0, dryRy1;   // rear digits behind air (digitDryLens)
  // Vertical watch: glyphs turned to read upright, a label's digits advance across the tube (panel y) from
  // Label::y, Label::x0 is where the glyph body starts along it; bw x bh stay the glyph as read (sim Labels).
  bool vertical = false;
  // View-angle parallax of the rear wall (sim Labels): behind air (d) and behind liquid (w, / liquidIor), 1/16 px, x along
  // the panel, y in rows down; 0 on top. Set every frame (shiftTap takes the taps).
  int sx16d = 0, sx16w = 0, sy16d = 0, sy16w = 0;
  // cache key: everything above is a function of (params gen, H) plus these motion-derived ints (the parallax enters
  // only through the row spans: whole rows and overhang of the dry and the wet copy)
  uint32_t gen = 0; int H = 0, bottomOff = 0, first = -1, keyRowD = 0, keyRowW = 0; bool valid = false, have = false;
};
// The rear parallax of a column of wet share k (1/256; sim shiftTap): the dry shift d16 moved toward the wet one w16 (1/16
// px) by k, as whole px i and the far tap's weight w1 (1/256; destination c samples source c - i - w1/256). 1/4096 px ints.
// Premultiplied bilinear colour of a resampled pixel (sim mix565): each 565 channel of the four taps weighted by its
// tap's alpha x weight m, divided by the pixel's coverage a = (sum m + 32768) >> 16 (1..255) through a reciprocal table
// (no divide: ((S + 128) >> 8) * floor(2^24 / a), rounded >> 32, clamped). One tap at full weight gives its own colour.
struct MixRecip { uint32_t v[256]; constexpr MixRecip() : v() { for (int a = 1; a < 256; a++) v[a] = (1u << 24) / (uint32_t)a; } };
static constexpr MixRecip MIX_RECIP{};
static inline uint32_t mixCh(uint32_t S, uint64_t R, uint32_t mx) {
  const uint32_t v = (uint32_t)(((uint64_t)((S + 128) >> 8) * R + (1ull << 31)) >> 32);
  return v > mx ? mx : v;
}
static inline uint16_t mix565(uint32_t m00, uint32_t m10, uint32_t m01, uint32_t m11, uint32_t c00, uint32_t c10, uint32_t c01, uint32_t c11, int a) {
  const uint64_t R = MIX_RECIP.v[a];
  const uint32_t r = mixCh(m00 * (c00 >> 11) + m10 * (c10 >> 11) + m01 * (c01 >> 11) + m11 * (c11 >> 11), R, 31);
  const uint32_t g = mixCh(m00 * ((c00 >> 5) & 63) + m10 * ((c10 >> 5) & 63) + m01 * ((c01 >> 5) & 63) + m11 * ((c11 >> 5) & 63), R, 63);
  const uint32_t b = mixCh(m00 * (c00 & 31) + m10 * (c10 & 31) + m01 * (c01 & 31) + m11 * (c11 & 31), R, 31);
  return (uint16_t)(r << 11 | g << 5 | b);
}
struct ShiftTap { int i, w1; };
static inline ShiftTap shiftTap(int d16, int w16, int k, int o16 = 0) {   // o16: the column's lid offset (Warp::offAt), 1/16 px
  const int v = d16 * 256 + (w16 - d16) * k + o16 * 256;
  ShiftTap t; t.i = v >> 12; t.w1 = ((v & 4095) + 8) >> 4;
  if (t.w1 == 256) { t.i++; t.w1 = 0; }
  return t;
}

// Cylinder warp of an independently warped mark (sim markWarp): |row offset from the axis| 0..1 -> the source's.
struct MarkWarp {
  float strength, signedCurve, exponent;
  MarkWarp(float lens, float curve = 1) {
    strength = fabsf(clampf(lens, -1, 1));
    signedCurve = lens < 0 ? -clampf(curve, -3, 3) : clampf(curve, -3, 3);
    exponent = signedCurve > 0 ? 1 + signedCurve * 2 : 1 / (1 - signedCurve * 2);
  }
  inline float at(float u) const { return signedCurve == 0 ? u : (1 - strength) * u + strength * powf(u, exponent); }
  float inv(float w) const {   // monotone on 0..1: bisection (sim markUnwarp)
    float lo = 0, hi = 1;
    for (int i = 0; i < 32; i++) { float m = (lo + hi) / 2; if (at(m) < w) lo = m; else hi = m; }
    return (lo + hi) / 2;
  }
};
static void markSourceRows(int height, float lens, int16_t *out, float curve = 1) {
  const MarkWarp warp(lens, curve);
  for (int yd = 0; yd < height; yd++) {
    float d = (yd + 0.5f - height / 2.0f) / (height / 2.0f);
    float s = (d < 0 ? -1 : 1) * warp.at(fabsf(d));
    out[yd] = (int16_t)clampf(ffloor(height / 2.0f + s * height / 2.0f), 0, height - 1);
  }
}
// markSourceRows before it is rounded to rows: the source's offset from the tube axis, in rows (sim
// markSourceOffsets); offsetRow = its markSourceRows row.
static void markSourceOffsets(int height, float lens, float *out) {
  const MarkWarp warp(lens);
  for (int yd = 0; yd < height; yd++) {
    float d = (yd + 0.5f - height / 2.0f) / (height / 2.0f);
    float s = (d < 0 ? -1 : 1) * warp.at(fabsf(d));
    out[yd] = s * height / 2.0f;
  }
}
static inline int offsetRow(int height, float off) { return (int)clampf(ffloor(height / 2.0f + off), 0, height - 1); }
// Vertical watch, rear ticks under rear digits: one wall, one axis across the tube, so the liquid moves both by
// the digits' remap (digitDryLens -> bottomLens) and a tick clear of a label behind air stays clear of it behind
// liquid, at every wet share (sim TickFollow; tickLens has no say).
static inline bool rearTicksFollowDigits(const Params &p) { return p.vertical && p.digits && !p.digitsOnTop && !p.ticksOnTop; }

static void digitRowColors(const Params &p, int bh, uint16_t *out) {
  int n = bh < 1 ? 1 : bh; if (n > 96) n = 96;
  RGB a = hexToRgb(p.digitColor), b = hexToRgb(p.digitColor2);
  for (int i = 0; i < n; i++) {
    float t = n == 1 ? 0 : (float)i / (n - 1); float u = t < 0.8f ? t / 0.8f : 1 - (t - 0.8f) / 0.2f * 0.35f;
    out[i] = q(scale(mix(a, b, u), p.brightness * p.digitBright));
  }
}

// Which column is behind liquid; edges null (digits on top) = all wet.
// Wet share of each panel column in 1/256 (sim wetShare): how many tube rows are liquid there (lo <= x < hi,
// Mark's own test; the desk view's lid rows too, [hi, hi + lid height): a rear mark under it is seen through the surface)
// — 256 where every row is, 0 where none is, the meniscus in between. A rear mark takes that
// share of the liquid's refraction (source rows blended from the behind-air warp toward the behind-liquid one,
// parallax scaled), so the warp grows as the surface passes over it. Built by drawTube into its own Tube's
// table (Tube::wetShare, PSRAM from render_init): the two tubes render at the same time, one per core.
// The share is a function of H and the rows' column pairs (a, b) only: key[2 ry], key[2 ry + 1] hold the pairs it was
// last built from (keyH: its H, -1 = none), so a frame whose pairs all repeat keeps it (perf-cheap B3).
// The desk view's lid (ls: its state, r the bore px, k the rows' px scale; sim buildWetShare): its rows [hi, hi + lid height)
// count LID_WARP_W26 / 256 of a row each, and a column under it takes the along-tube offset dS(u_c) r k c (1/16 px,
// ls->off; u_c the column's place on the centre row's lid, c = min(1, lid rows / 2r)); no cache then (the offsets move
// with the pose).
static void buildWetShare(const Edges &e, int H, uint16_t *share, int16_t *run, int16_t *key, int &keyH, LidLawState *ls = nullptr,
                          float r = 0, float k = 0) {
  const float *lid = e.band && e.band->lid && ls ? e.band->w[0] : nullptr;   // the lid on the time edge (never mirrored)
  bool same = keyH == H && !lid;   // false: the key holds no pairs for these rows (first use, another H, a lid): written, never read
  for (int ry = 0; ry < H; ry++) {
    const int a = (int)fceil(clampf(e.lo[ry], 0, PANEL_W)), b = (int)fceil(clampf(e.hi[ry], 0, PANEL_W));
    if (!same || key[2 * ry] != a || key[2 * ry + 1] != b) { same = false; key[2 * ry] = (int16_t)a; key[2 * ry + 1] = (int16_t)b; }
  }
  if (same) return;
  keyH = lid ? -1 : H;   // (a lid's frame is never a cache: the next frame rebuilds)
  memset(run, 0, (PANEL_W + 1) * sizeof(int16_t));
  for (int ry = 0; ry < H; ry++) { const int a = key[2 * ry], b = key[2 * ry + 1]; if (b > a) { run[a]++; run[b]--; } }
  if (!lid) {
    for (int x = 0, n = 0; x < PANEL_W; x++) { n += run[x]; share[x] = (uint16_t)((n * 256 + (H >> 1)) / H); }
    return;
  }
  int16_t *runL = ls->runL, *off = ls->off; float *cov = ls->cov;
  memset(runL, 0, (PANEL_W + 1) * sizeof(int16_t)); memset(off, 0, PANEL_W * sizeof(int16_t)); ls->offMax = 0;
  for (int x = 0; x < PANEL_W; x++) cov[x] = 0;
  for (int ry = 0; ry < H; ry++) {   // its rows, up to the back contact line (sim: the same float sum)
    const float hiW = e.hi[ry] + lid[ry];
    const int a = key[2 * ry], b = key[2 * ry + 1], b0 = a > b ? a : b, c = (int)fceil(clampf(hiW, 0, PANEL_W));
    if (c > b0) { runL[b0]++; runL[c]--; }
    if (hiW > e.hi[ry]) {   // the row's fractional overlap of each column it covers, [hi, hi + lid) (sim lidCov)
      const float s0 = e.hi[ry];
      const int xa = (int)ffloor(s0), xb = (int)fceil(hiW);
      for (int x = xa < 0 ? 0 : xa, x1 = xb > PANEL_W ? PANEL_W : xb; x < x1; x++) cov[x] += fmn(hiW, (float)(x + 1)) - fmx(s0, (float)x);
    }
  }
  const int ryc = (H - 1) >> 1; const float xmC = e.hi[ryc], wC = lid[ryc], twoR = 2 * r;
  for (int x = 0, n = 0, nL = 0; x < PANEL_W; x++) {
    n += run[x]; nL += runL[x];
    int kS = (n * 256 + nL * LID_WARP_W26 + (H >> 1)) / H;
    if (cov[x] > 0) {
      const float c = fmn(1, cov[x] / twoR), uc = wC > 0 ? clampf(((x + 0.5f) - xmC) / wC, 0, 1) : 0.0f;
      const int o16 = (int)ffloor((((lidAt(ls->law.dS, uc) * r) * k) * c) * 16 + 0.5f);
      off[x] = (int16_t)o16; const int m = ((o16 < 0 ? -o16 : o16) + 15) >> 4; if (m > ls->offMax) ls->offMax = m;
      if (o16 != 0) kS = kS < 1 ? 1 : kS > 255 ? 255 : kS;   // the ramp path, which takes the offset (sim)
    }
    share[x] = (uint16_t)kS;
  }
}
// Source row for wet share k (1/256): the behind-air row moved toward the behind-liquid one.
static inline int blendRow(int dry, int wet, int k) { return dry + (((wet - dry) * k + 128) >> 8); }
// A column's wet share from its tube's table; null = 256 everywhere (digits on top).
// With the desk view's lid: off the columns' along-tube offset (1/16 px, LidLawState off), offMax its largest whole px.
struct Warp {
  const uint16_t *share; const int16_t *off; int offMax;
  explicit Warp(const uint16_t *share_, const int16_t *off_ = nullptr, int offMax_ = 0) : share(share_), off(off_), offMax(offMax_) {}
  bool all() const { return !share; }
  int operator()(int x) const { return !share ? 256 : x < 0 || x >= PANEL_W ? 0 : share[x]; }
  // a column's lid offset for share k: only strictly inside 0..256 (sim lidOffAt)
  int offAt(int x, int k) const { return off && k > 0 && k < 256 && x >= 0 && x < PANEL_W ? off[x] : 0; }
};

// ---------------------------------------------------------------------------------------------
// per-tube render context
// ---------------------------------------------------------------------------------------------
// Bubbles per tube: FIZZ_POOL (layout.h). A count pushed past the sliders over serial (or a spring needing more) is
// capped and reported (fizzOverflow), not silently dropped.
static std::atomic<int> fizzOverflowPeak{0};   // largest count requested past FIZZ_POOL (0 = everything fitted), see fizzOverflow(); both cores step
static std::atomic<int> tickRunOverflowN{0};   // rear ticks under the lid whose mapping had more runs than TICK_RUNS_MAX (planTicks), see tickRunOverflow()
static inline void atomicMax(std::atomic<int> &a, int v) { int c = a.load(std::memory_order_relaxed); while (v > c && !a.compare_exchange_weak(c, v, std::memory_order_relaxed)) {} }
// px in the liquid frame; v = size/speed factor, 0 = an idle slot (a spring's pool: not drawn, not moved);
// life != 0 = parked under a surface, |life| s left before it pops: > 0 under the time edge, < 0 under the home
// edge of a free slug.
struct Fizz { float x, y, v, life, z; };   // z: depth in the bore (0 front wall, 1 back), drawn at spawn and every recycle
// Vertical watch (tilted fizz, docs/tilted-fizz-plan.md): a bubble's physical place in the bore's cross-section, slot for
// slot beside its Fizz (Tube::body). y across the tube, z toward the viewer, tube px from the bore centre: a whole
// sphere of radius r keeps its centre in y^2 + z^2 <= (R - r)^2, R = boreR (its (H - 1) / 2 row-centre geometry). The
// Fizz row and tint level are derived from it (stepFizzVertical). contact: FIZZ_C_WALL on the bore wall (centre on the
// circle of radius R - r), FIZZ_C_END against a closed glass end (the disc whole inside it), 0 free; FIZZ_C_HELD: a free
// bubble pressed into the foam this step (stepFizzVertical's held contact; settleFoam moves the resident aside);
// FIZZ_C_BURST: a foam bubble that burst (fizzBurst: stranded by the liquid, or past the monolayer): popping, out of the
// packing and the contacts.
#define FIZZ_C_WALL 1
#define FIZZ_C_END 2
#define FIZZ_C_HELD 4
#define FIZZ_C_BURST 8
struct FizzBody { float y, z; uint8_t contact, rsv[3]; };
static_assert(sizeof(FizzBody) == 12, "FizzBody: 12 B a slot");
// Desk view (docs/tilted-fizz-deskview.md "Fizz"): the time edge's endpoint rule under the lid, derived from the frame's
// T, tau, delta (fizzLidOf; drawTube publishes them with fizzSurf / strokeR). on: the lid is drawn (T > 0, vertical,
// viewElevation > 0, not mirrored); R the un-eroded bore radius; pf (signed; lid_law.h lidFoamPf: the bubble seen through
// the flat surface, the round disc halfway between its image's centre and top), the rim's protrusion P = r pf over the
// level line at the bubble centre's depth (delta <= LID_DELTA_MAX); tanT = tan tau, the level plane's slope (the drift's
// sigma_z = -tanT). Off: the band rule.
struct FizzLid { bool on; float R, pf, tanT; const float *pfK; };   // pfK: per size class pf(b_k) (fizzFloat; FizzLook flPfK), null: pf for all
// Foam constants (mirror sim/src/render.ts): pop swell + fade time, slide speed along the surface as a
// fraction of fizzSpeed per px/row of meniscus slope, lag rate behind an advancing surface (also how a caught
// bubble glides onto the surface), how far short of the profile a free bubble's rim is caught (or recycled, at
// a surface foam can't form on), how much a concave surface band veils the foam behind it at the profile.
#define FOAM_POP_T 0.3f
// Tilted-fizz points 5 and 7: a vertical bubble's exemption from the band's veil (veil opacity x (1 - k)), its endpoint
// coefficient k (1 on the front glass, 0 from mid-bore back): the k of the surface it is foam at (kR time edge, kL home
// edge: planBubble's, from its body and this frame's bands, fizzEndK), a free bubble's the nearer surface's at its centre
// row (sR, sL: fizzSurf / fizzSurfL there; a bubble sits under one band at a time). A vertical pop takes k a (bandVeil).
static inline float fizzVeilK(const Fizz &f, float kR, float kL, float fx, float sR, float sL) {
  return f.life > 0 ? kR : f.life < 0 ? kL : fx + fx >= sR + sL ? kR : kL;
}
#define FOAM_SLIDE 0.5f
#define FOAM_FOLLOW 6.0f
#define FOAM_CATCH (2.0f * PX_SCALE_FIZZ)   // the liquid's px
#define FOAM_VEIL 0.7f
#define BLICK_H 0.18f   // surface blick tent half-height / tube height (sim BLICK_H)
#define FOAM_RELAX 3   // packing sweeps per step
// A spring is fixed in the tube (mirror sim/src/render.ts): fizzSourceX of the column as it sits at home. While the
// liquid covers it, it takes every birth, whatever the tilt; a free slug sliding off it leaves it dry, and every
// birth goes scattered. Covered again, it takes its births back over SPRING_BACK s (a share ramping to 0), so a
// slug bouncing at home does not flip the stream. Births only: nothing in flight moves.
// It emits at a steady cadence, fizzSourceRate bubbles/s, into idle slots of the pool (fizzCount does not apply):
// how many are in flight follows from their path, so a tilt that shortens it shows fewer.
// Glass holds the gas a spring's rise carries into it (fizzFoamLife > 0), so the stream bends along the glass
// instead of ending there: at the bore wall a bubble stays against the glass and slides along it with the along
// drive (one pace for all, so a train keeps its gaps) until it lets go — at random, on average after fizzFoamLife
// s, sooner when shaken — and slips behind the wall band; one arriving onto a bubble already held there coalesces
// into it. At a closed end (the tube's end glass, not a surface) it parks as foam does, slides along the glass
// with the across rise and pops after its life.
#define SPRING_BACK 3.0f

// Everything that depends only on (params, H): rebuilt when the generation counter moves.
struct RowCache {
  uint32_t gen = 0; int H = 0; bool valid = false;
  int16_t tickWet[TUBE_HEIGHT_MAX], tickDry[TUBE_HEIGHT_MAX];   // tick source-row warps
  bool tickFollow; float tickEdge[2][2];                         // sim TickFollow: on, and edge(h) per [minutes][major]
  int16_t lensSrc[TUBE_HEIGHT_MAX]; bool lensOn; bool lensPos;   // applyLens row map
  // Edge shade (buildShade): shadeT per shown row (after the lens) the blend toward black in 1/256 (0: row untouched).
  // Folded into the producers per drawn row: shadeF, the factor of the shown rows the lens maps onto the row, the
  // lightest of them where they differ (shadeConf). A darker shown row of such a row is darkened on the rest of the way
  // afterwards, postT (0 elsewhere): on the strip after a strip lens, or (the push applies the lens) as one of spareN
  // copies the render writes at strip rows spareS0 .. (spareOk: room in the strip), the push's row map lensMap pointing
  // those shown rows there. shadeVer counts the builds.
  uint16_t shadeT[TUBE_HEIGHT_MAX], shadeF[TUBE_HEIGHT_MAX], postT[TUBE_HEIGHT_MAX]; int16_t lensMap[TUBE_HEIGHT_MAX];
  bool shadeOn, shadeConf, spareOk; int shadeY0, spareS0, spareN; uint32_t shadeVer;   // shadeY0: the tube's top row they were built for
  float mag[TUBE_HEIGHT_MAX];                                    // lensMagRows (fizz squash)
  int16_t capX0[TUBE_HEIGHT_MAX];                                // rounded-corner mask
  // edge profile terms (sim edgeCap): d = boreRow(row), u2 = d^2; boreR = bore radius (sim boreR)
  float rowD[TUBE_HEIGHT_MAX], rowU2[TUBE_HEIGHT_MAX], boreR;
  uint16_t hiC;                                                  // front-bright colour
  uint16_t blickN;                                               // surface blick: neutral grey at hiC's luma (sim blickN)
  uint16_t lensC;                                                // concave surface stroke colour (sim lensC)
  uint16_t darkC;                                                // deep liquid colour (sim darkC): dark tone target, unlit stroke shade
  uint16_t toneC; int toneT;                                     // surfaceTone >= 0: its target colour and blend 1/256 (sim toneC/toneK)
  bool depthOn; float depthM; int depthK[3];                     // surfaceTone < 0: optical depth (model C; sim surfaceDepth): M, the filter's K_c
};
// One end's meniscus for this frame (sim CapShape): cosT = cos of its contact angle (> 0 concave), h = px
// its contact ring leads the surface centre, asym = across sag, cap = wobble, k = short-column scale.
struct CapShape { float cosT, h, asym, cap, k; };
// Edge-effect blend tables: (row, k) -> 565, a function of the palette and lightK only. Rebuilt when
// lightK moves (exact compare: at rest it is constant, in motion it changes every frame anyway).
#define EFFECT_MAX 16
struct EffectTable { uint32_t gen = 0, sv = 0, pv = 0; int H = 0; float lightK = -1; bool valid = false; uint16_t c[TUBE_HEIGHT_MAX * EFFECT_MAX]; };

// Per-row facts of the rear-mark compositors, the same for every glyph / tick of the layer (markRowFacts): the row's
// liquid interval [Li, Hi) (empty when Hi <= Li) and where the surface band may touch it, nb footprints [b0, b1),
// sorted (a conservative superset of Mark::bandMark's own test: the per-pixel compositor runs there). depth and tm:
// the ticks' lens depth of the row and TickMemo (drawTicks), unused by the digits.
// TickMemo, per row and kind (0 behind air or on top, 1 behind liquid): what one tick row (drawTicks) writes over a
// pixel behind `raw` (strip layout) for tick colour c and edge share fT (0: a plot row, see tickRow), per column:
// o[0] x - 1, o[1] x, o[2] x + 1 .. x + w - 1, o[3] x + w, o[4] x + w + 1 (strip layout). fT -1: empty.
struct TickMemo { uint16_t raw, c; int16_t fT; uint16_t o[5]; };
struct DigitRow { int Li, Hi, nb, b0[2], b1[2]; float depth; TickMemo tm[2]; };
static_assert(sizeof(DigitRow) == 64, "a DigitRow fills one 64-B cache line (render_init aligns the table)");

#ifdef TICK_PROF
// -DTICK_PROF tick counters per tube (render_tick_profile; main prints them in `f`, per frame): frames; cycles of the
// layer, its row facts (+ depth table), tick row ranges, tickRow calls (with their strip line fills), pixels through
// the per-pixel compositor; tick rows (all, wholly behind air / behind liquid / pixel by pixel), memo fills, per-pixel
// compositor pixels, segments, ticks; cycles of the memo fills (part of the tickRow calls).
enum { TP_FRAMES, TP_CYC, TP_CYC_FACTS, TP_CYC_RANGE, TP_CYC_ROWS, TP_CYC_GEN, TP_ROWS, TP_ROW_DRY, TP_ROW_WET, TP_ROW_MIX,
       TP_FILLS, TP_PX_GEN, TP_SEGS, TP_TICKS, TP_CYC_FILLS, TP_N };
#endif
#ifdef TUBE_PROF
// -DTUBE_PROF drawTube stage cycles per tube (render_tube_profile; main prints them in `f`, per frame): frames; the
// whole render call; palette + row cache (renderTube); edges + tube back; residue prep (blur), residue rows; nose
// backing; body + soft ramps; 3a; 3b; 3c; 4; 3e band; bounds / mirror / wet share; label layout; rear ticks; rear
// digits; fizz; bubble + top marks + lens. TU_TR*: residue rows split (fill, shear, zone); TU_RAMP the soft ramps
// (part of the body), TU_BANDK the 3e kernel (part of the band), TU_PALB / TU_PALP band rows / buildPalette (part of pal),
// TU_HASH the tiles' change records (tileHashes).
enum { TU_FRAMES, TU_ALL, TU_PAL, TU_BACK, TU_TRPREP, TU_TRROWS, TU_BACKING, TU_BODY, TU_FRONT, TU_GLOW, TU_FILM, TU_INSET,
       TU_BAND, TU_BOUNDS, TU_LABELS, TU_TICKS, TU_DIGITS, TU_FIZZ, TU_TOP, TU_TRFILL, TU_TRSHEAR, TU_TRZONE, TU_RAMP, TU_BANDK, TU_PALB, TU_PALP, TU_TILE, TU_HASH, TU_N };
#define TU_T0() uint32_t tuT = esp_cpu_get_cycle_count()
#define TU_MARK(i) do { const uint32_t tuN = esp_cpu_get_cycle_count(); tubeProf[i] += tuN - tuT; tuT = tuN; } while (0)
#define TU_SUB0(v) const uint32_t v = esp_cpu_get_cycle_count()
#define TU_SUB(i, v) (tubeProf[i] += esp_cpu_get_cycle_count() - (v))
#else
#define TU_T0()
#define TU_MARK(i) ((void)0)
#define TU_SUB0(v)
#define TU_SUB(i, v) ((void)0)
#endif
#ifdef TUBE_VERIFY
// -DTUBE_VERIFY (LCD board, off by default): the step-5 code of the step-6 float-path changes runs next to the new
// code and the results are compared bitwise (render_tube_verify; main prints them in `f`): TV_ZONE residue row
// columns (fill + shear calls and the old inline zone loop on a row copy: covers the thin-row skips too), TV_PAL
// palette entries (the old buildPalette).
enum { TV_ZONE, TV_PAL, TV_BAND, TV_TRACE, TV_RAMP, TV_N };
static volatile uint32_t tubeVerifyN[2][TV_N], tubeVerifyBad[2][TV_N];   // per core
static inline void tubeVerify(int k, int n, int bad) { const int c = esp_cpu_get_core_id() & 1; tubeVerifyN[c][k] += n; tubeVerifyBad[c][k] += bad; }
void render_tube_verify(int k, uint32_t &n, uint32_t &bad) { n = tubeVerifyN[0][k] + tubeVerifyN[1][k]; bad = tubeVerifyBad[0][k] + tubeVerifyBad[1][k]; }
#endif
#if TILE_RENDER && defined(TILE_VERIFY)
static volatile uint32_t tileVerifyN[2], tileVerifyBad[2];   // per core
static inline void tileVerify(uint32_t n, uint32_t bad) { const int c = esp_cpu_get_core_id() & 1; tileVerifyN[c] += n; tileVerifyBad[c] += bad; }
void render_tile_verify(uint32_t &n, uint32_t &bad) { n = tileVerifyN[0] + tileVerifyN[1]; bad = tileVerifyBad[0] + tileVerifyBad[1]; }
#endif
// Step 5: what every bubble of one tube shares in a frame (drawTube -> planBubble).
struct FizzFrame {
  const float *mag;                    // lensMagRows (fizz squash)
  float yHi, invHalfH, lxSign;         // highlight row, 2 / H, light x sign (mirrored liquid frame)
  float veilA, pullR, pullL;           // surface band veil opacity, receding pulls
  int xsI, L; uint16_t blickC; bool mir;
};
struct MarkPlan;   // step 9, after the mark kernels
// The edge shade's perceptual profile (buildShade, sim render.ts edgeShadeRows): the rays of the tube's rod (rod.h
// RodRays: generated into flash by tools/gen_rod_rays.py, -DROD_RAYS_GEN; else built at init, one per distinct rod in
// PSRAM; immutable either way, shared by the tubes of one rod). Per strength / shape / fold cover / tube position the rays are summed per row group in
// single precision (rodSums, the FPU) and each group's code factor solved (RodCache F, rows from `plateau` on one pooled
// group). Sized for the largest tube: a canvas row covers at most two panel rows (RENDER_H >= 240), so a group
// per panel row of half the tube is at most TUBE_HEIGHT_MAX + 1.
#define ROD_GROUPS (TUBE_HEIGHT_MAX + 2)
struct RodCache {
  int y0 = -1, H = 0; float k = -1, fold = -1; int q2 = 0;   // the key: position, rows, strength, fold cover, shape x 2,
  float end = -1, endW = -1;                                  // edge end, its width
  int plateau = 0;                                            // groups [0, plateau] solved, rows from `plateau` on pooled
  float num[ROD_GROUPS], den[ROD_GROUPS];                     // per group: sum tau Y_t, sum tau^2 (rodSums)
  double F[ROD_GROUPS];                                       // per group: the code factor
  double G[ROD_GROUPS];                                       // per panel row j < groups: F with the edge end
  float cutFold = -1; double dP = 0, sE = 0;                  // the fold cover's row and its inner ray, for cutFold
};
// The last factor rebuild per tube (us, board only), the largest since boot, rebuilds since boot; the rays at boot (us).
static uint32_t shadeBuildUs[3], shadeBuildMaxUs[3], shadeBuilds[3], shadeRaysUs[3];
#ifdef BOARD_LCD316
static_assert(LCD_PANEL_H <= 2 * PANEL_H, "RodCache: a canvas row covers at most two panel rows");
#endif
// All mutable state of one tube's renderer (hours = tubes[0], minutes = tubes[1], seconds = *tubeS: tubeAt). Two of
// these are static (fixed footprint, ~9 KB each), the seconds tube's in PSRAM (render_init); the strip pointer / geometry
// are set per call by renderTube. Nothing here is shared between the tubes, so they can render concurrently on both
// cores. lane: the scratch the render borrows per core (tiles.h slots and copy channel): hours 0, minutes and seconds 1
// (one after the other on core 1, main renderBoth), so tube identity (idx: px scale, residue streak) and lane differ.
struct Tube {
  uint16_t *FB = nullptr; int baseY = 0, H = TUBE_HEIGHT_PX; int idx = 0;
#if TUBE_COUNT == 3
  int lane = 0;
#else
  static constexpr int lane = -1;   // unused: two tubes, the lane is idx (laneOf)
#endif
  inline int laneOf() const { return TUBE_COUNT == 3 ? lane : idx; }
  const int16_t **lensRowsOut = nullptr;   // set by renderTube: hand the lens row map to the caller instead of applying it
  Palette pal; RowCache rc; Labels labels; ScaledSet set;
  PalCache *palCache = nullptr;   // PSRAM, render_init
  ShadePal *palS = nullptr;       // PSRAM, render_init: the base colours with the edge shade folded in (rc.shadeOn)
  const uint16_t *shF = nullptr;  // drawTube: the drawn rows' shade factors (rc.shadeF) while the shade is on, else null
  TraceMemo *traceMemo = nullptr; // PSRAM, render_init
  float *traceStreakTab = nullptr; // traceStreak(x + idx 6151) per column, TUBE_LENGTH_PX, PSRAM, render_init
#ifdef TUBE_VERIFY
  uint16_t *verifyRow = nullptr;  // PANEL_W, PSRAM, render_init
  Palette *verifyPal = nullptr;   // PSRAM, render_init
  float glassWRef(const Params &p, int y, int hiTop, float lam) const;
  void buildPaletteRef(const Params &p, float lightDeg, int hiTop, Palette &pal) const;
#endif
#ifdef TICK_PROF
  mutable uint32_t tickProf[TP_N] = {};   // -DTICK_PROF: accumulated until render_tick_profile_reset
#endif
#ifdef FIZZ_PROF
  uint32_t fizzProf[FZ_N] = {};           // -DFIZZ_PROF: accumulated until render_fizz_profile_reset
#endif
#ifdef TUBE_PROF
  uint32_t tubeProf[TU_N] = {};           // -DTUBE_PROF: accumulated until render_tube_profile_reset
#endif
#ifdef DIGIT_PROF
  // slow (band) px / cycles stay 0 since step 8 of the LCD perf plan (no band over sprite digits); frac px count the
  // sub-pixel parallax runs (rear parallax, 2026-11-06)
  mutable uint32_t prof[11] = {};     // per frame: glyphs, rows, int px plain, int px liquid, frac px plain, frac px liquid, slow px, runs; us: layoutLabels, rear ticks, rear digits
  mutable uint32_t profCyc[3] = {};   // CPU cycles: plain runs, band (slow) runs, ramp columns
#endif
#ifdef BOARD_LCD316
  EffectTable *glowT = nullptr;   // [2], PSRAM, render_init: 6.8 KB a tube of internal RAM on the LCD (step 7: the tiles'
                                  // room), and only the hard-edge glow (edgeSoft 0, no residue) reads it
#else
  EffectTable glowT[2];                                       // 0 = time edge, 1 = home edge
#endif
#if TILE_RENDER && defined(TILE_VERIFY)
  uint16_t *tileVerifyStrip = nullptr;   // TUBE_HEIGHT_MAX x PANEL_W, PSRAM, render_init (-DTILE_VERIFY)
#endif
  float edges[TUBE_HEIGHT_MAX], edgesL[TUBE_HEIGHT_MAX];      // render-frame liquid edges per row
  // rear-mark wet share per panel column (buildWetShare) + its scratch: PANEL_W / PANEL_W + 1 entries, PSRAM,
  // allocated once by render_init (internal RAM is ~2.7 KB from full once BLE is up; 4.3 KB here hung its init)
  uint16_t *wetShare = nullptr; int16_t *wetRun = nullptr;
  int16_t *wetKey = nullptr; int wetKeyH = -1;   // buildWetShare's key: the rows' column pairs, 2 x TUBE_HEIGHT_MAX, PSRAM
  // digit source offset from the axis per row behind air, then behind liquid (sim TickFollow dry / wet):
  // 2 x TUBE_HEIGHT_MAX, PSRAM, allocated once by render_init
  float *digitOff = nullptr;
  DigitRow *digitRows = nullptr;   // TUBE_HEIGHT_MAX, PSRAM, allocated once by render_init (spriteRowFacts, tickBand)
  float boundLo[TUBE_HEIGHT_MAX], boundHi[TUBE_HEIGHT_MAX];   // panel-frame bounds for the mark compositor (edges + surface stroke)
  float strokeR[TUBE_HEIGHT_MAX], strokeL[TUBE_HEIGHT_MAX];   // outward extent of the concave surface stroke per edge (sim strokeR/L)
  int16_t solidLoB[TUBE_BAND], solidHiB[TUBE_BAND];   // drawTube's band loop: the band's solid spans, clipped to [0, PANEL_W] (as hspan)
  float fizzLidT = 0, fizzLidTau = 0, fizzLidDelta = 0;      // desk view: the frame's lid slope T (0 = off), tau, delta (drawTube, with strokeR; sim fizzLidT / Tau / Delta)
  FizzLid lid = {false, 0, 0, 0};                             // the time edge's endpoint rule they give (fizzLidOf): stepFizzVertical, settleFoam, fizzEndClampX
  float bandFill[2][TUBE_HEIGHT_MAX], bandBlick[2][TUBE_HEIGHT_MAX], bandRim[2][TUBE_HEIGHT_MAX];   // its layer weights per row, 0 = time edge, 1 = home: rear-mark compositor (sim BandInfo)
  uint16_t backR[TUBE_HEIGHT_MAX], backL[TUBE_HEIGHT_MAX];    // local backing past each edge before body/glow: convex nose (sim backR/L)
  Fizz *fizz = nullptr; int fizzN = 0; float fizzLen = 0;     // fizz: FIZZ_POOL slots, PSRAM, render_init; fizzLen: liquid length px, set by drawTube
  FizzBody *body = nullptr;                                   // the vertical watch's physical state per fizz slot: FIZZ_POOL, PSRAM, render_init
  int bodyH = 0;                                              // tube rows the bodies describe (0: none; the landscape step drops them)
  uint32_t fizzBlocked = 0;                                   // vertical births postponed since boot: no bubble of the drawn size fits the bore, or no span of the column (also bodies retired by a geometry change)
  float bodyR = 0, bodySize = 0, bodyVar = 0;                 // with bodyH: the containment inputs the bodies were constrained for (boreR, fizzSize, fizzSizeVar)
  float fizzSurf[TUBE_HEIGHT_MAX], fizzSurfL[TUBE_HEIGHT_MAX]; // liquid-frame surface front per row (profile = edges - xs, the inner rim of a surface band), time / home edge, set by drawTube: where foam parks
  int surfH = 0;                                              // the rows fizzSurf / fizzSurfL / strokeR / strokeL describe (0: none drawn yet)
  uint8_t fizzExposed = 0;                                    // bit 1 = time edge short of the far end, bit 2 = home edge of a free slug off the near end
  float fizzShift = 0;                                        // px the liquid frame sits off its home (a free slug that slid away; 0 pinned), set by drawTube
  float springScatter = 0;                                    // share of spring births born scattered instead (0 = all at the spring), advanced by stepFizz
  float springClock = 0;                                      // bubbles the spring may release now (its cadence accrued)
  struct FoamWork *foam = nullptr;                            // stepFizz / settleFoam work space (sweep order kept between steps, grid), PSRAM, render_init
  struct FizzLook *look = nullptr;                            // the fizz's size classes and depth-level colours (planFizz), PSRAM, render_init
  uint16_t traceA[TUBE_LENGTH_PX];                            // dried-trace residue depth per column, 1/256 with headroom (traceAmount > 1)
  uint16_t traceRaw[TUBE_LENGTH_PX];                          // render-frame residue copy, input to the taper blur
  uint16_t *traceLut = nullptr;                               // traceFillRow's per-row colour table, TRACE_LUT entries (one per tube: both cores render), PSRAM, render_init
  MarkPlan *plan = nullptr;                                   // the marks' per-frame plans (step 9), PSRAM, render_init
#if DIGIT_PIE
  FracMemo *fracMemo = nullptr;                               // the digits' last fractional run (spriteRunFracPie), PSRAM, render_init
#endif
  DigitScratch *scratch = nullptr;                            // the digit kernels' lanes and rows (16-B aligned), render_init: internal (LCD fast mode) / PSRAM
  // The fizz's per-frame constants (planFizz, read per bubble row): surface band veil opacity, receding pulls,
  // fizzBlick, the mirrored liquid frame's x map; per row the veil bounds (DiscRow veilLo / veilHi).
  float fzVeilA = 0, fzPullR = 0, fzPullL = 0; int fzXsI = 0, fzL = 0; bool fzMir = false;
  bool fzLid = false; float fzLidUnused = 0, fzLidRimB = 0;   // desk view: the time edge's band is the lid (bandVeil), (no longer read: kept, the Tube's layout and with it the IRAM kernels' code), the back contour's weight per a x min(1, w / 2)   // per row: FizzLook veilLo / veilHi
  float fzBandDx = 0, fzBandHw = 0;   // the band's profile in the bubbles' columns: fizzSurf + fzBandDx (xs - xsI); its overlap into the body (edgeSoft / 2)
  // Panel rows [rowLo, rowHi) the pixel helpers may touch (inStrip, hspan): the strip, or the band being drawn (step 9:
  // the marks run band by band, each stage clipped to the band's rows; on the tiled LCD the band is a tile slot).
  int rowLo = 0, rowHi = 0;
#if TILE_RENDER
  // Strips the tube's last renders wrote by DMA only (tile_strip_clean), one entry per strip buffer: the three-tube LCD
  // pushes one strip while the other core renders the tube into its other one, so a render never writes the entry the
  // push of the other strip reads (both directions of a lost update only cost a writeback). Else null.
  const uint16_t *volatile cleanStrip[2] = {nullptr, nullptr};
  // Change records (tiles.h TileDirty): per tile and column pair the hash of the last render that hashed its tiles
  // (TILE_MAX x TILE_PAIRS, PSRAM), the rows that render had (-1: no valid table); one record per strip buffer (PSRAM).
  // All allocated by render_init. renderSeq counts every render of the tube.
  uint32_t *tileHash = nullptr; int hashH = -1; uint32_t renderSeq = 0, hashShadeVer = 0;   // hashShadeVer: rc.shadeVer of that render
  TileDirty *dirty[2] = {nullptr, nullptr};
  TileDirty *dirtyFor(const uint16_t *strip) {   // strip's record; a strip without one takes a free entry, else the first
    const int e = dirty[0]->strip == strip ? 0 : dirty[1]->strip == strip ? 1 : !dirty[0]->strip || dirty[1]->strip ? 0 : 1;
    dirty[e]->strip = strip;
    return dirty[e];
  }
#endif

  inline bool inStrip(int x, int y) const { return x >= 0 && x < PANEL_W && y >= rowLo && y < rowHi; }
  inline uint16_t rd(int x, int y) const { TCLIP(FB + (y - baseY) * PANEL_W + x, 1); return __builtin_bswap16(FB[(y - baseY) * PANEL_W + x]); }
  inline void wr(int x, int y, uint16_t c) const { TCLIP(FB + (y - baseY) * PANEL_W + x, 1); FB[(y - baseY) * PANEL_W + x] = __builtin_bswap16(c); }
  void hspan(int y, int x0, int x1, uint16_t c) const {
    if (y < rowLo || y >= rowHi) return;
    if (x0 < 0) x0 = 0; if (x1 > PANEL_W) x1 = PANEL_W;
    if (x1 <= x0) return;
    uint16_t s = __builtin_bswap16(c);
    uint16_t *p = FB + (y - baseY) * PANEL_W + x0;
    TCLIP(p, x1 - x0);
    int n = x1 - x0;
    if (((uintptr_t)p & 2) && n) { *p++ = s; n--; }
    uint32_t ss = (uint32_t)s | ((uint32_t)s << 16);
    uint32_t *p32 = (uint32_t *)p;
    for (; n >= 2; n -= 2) *p32++ = ss;
    if (n) *(uint16_t *)p32 = s;
  }
  inline void px(int x, int y, uint16_t c) const { if (inStrip(x, y)) wr(x, y, c); }
  inline void pxa(int x, int y, uint16_t c, float t) const {
    if (!inStrip(x, y)) return;
    wr(x, y, t >= 1 ? c : blend565(rd(x, y), c, t));
  }
  inline void pxaT(int x, int y, uint16_t c, int T) const {
    if (!inStrip(x, y)) return;
    wr(x, y, T >= 256 ? c : blend565T(rd(x, y), c, T));
  }

  float glassW(const Params &p, int y, int hiTop, float lam, const PalCache &pc) const;
  int highlightTop(const Params &p, float lightDeg) const;
  // perf-cheap A': the light the palette's colours are made for, lightKey = the exact light in LIGHT_KEY_Q steps, re-keyed only
  // when the light leaves it by LIGHT_KEY_HYST (renderTube); lightKeyOk false: none yet
  float lightKey = 0; bool lightKeyOk = false;
  void buildPalCache(const Params &p, uint32_t gen, PalCache &pc) const;
  void buildBandRows(PalCache &pc) const;
  void buildPalette(const Params &p, float lightDeg, int hiTop, Palette &pal, const PalCache &pc) const;
  ScaledGlyph *scaledGlyphs(int sheetIdx, int bw, int bh, float brightness, uint32_t tintHex, float tintAmt, float tone, int shadow, float shadowA, int shadowOff, float transK, bool rot, float floorC, uint16_t floorR);
  bool layoutLabels(int y0, const Params &p, uint32_t gen, int ticksN, const TubeState &st, float fill, Labels &lb);
  void spriteRowFacts(int y0, const Labels &lb, const Mark &mark, int r0, int r1) const;
  void spriteGlyphRows(const struct GlyphPlan &gp, int y0, const Labels &lb, const Warp &warp, const Mark &mark, int r0, int r1) const;
  // Step 9: the marks planned once a frame (planTicks / planLabels / planFizz, before the band loop: they read no
  // pixel), then drawn band by band (tickBand / labelBand / fizzBand: rows [r0, r1) only, r0 a band's first row and r1
  // its end, or the whole tube [0, H)). Per pixel the ops and their order are the frame-at-once draw's.
  bool planTicks(int y0, const Params &p, int ticksN, const int16_t *wetRows, const int16_t *dryRows,
                 const Edges *edges, const Mark &mark, float dxFull = 0, float dyFull = 0) const;
  void tickBand(int y0, const Mark &mark, int r0, int r1) const;
  void planLabels(const Labels &lb, const Warp &warp, int y0) const;
  void labelBand(int y0, const Labels &lb, const Warp &warp, const Mark &mark, bool rowFacts, int r0, int r1) const;
  void planFizz(const Params &p, const FizzFrame &ff, float light);
  void fizzBand(int r0, int r1);
  float planBubble(const Fizz &f, const Params &p, const FizzFrame &ff, struct BubblePlan &b, const FizzBody *bd);
  void planBubbleLit(const Fizz &f, const Params &p, const FizzFrame &ff, struct BubblePlan &b, const FizzBody *bd, float fx, int slot);
  void bubbleRows(const struct BubblePlan &b, int r0, int r1);
  void discOf(const struct BubblePlan &b, DiscRow &d) const;
  inline void discRowOf(const struct BubblePlan &b, DiscRow &d, int iy, float wallT, float dy);
  inline void veilRow(BandVeil &v, int iy) const;
  void maskRows(const struct BubblePlan &b, int iy0, int iy1);
  void domeRows(const struct BubblePlan &b, int r0, int r1);
  void ensureFizz(const Params &p, float len, float agitation);
  inline float fizzSquashRow(const Params &p, int y) const;
  void lensMagRows(const Params &p, float *rows) const;
  CapShape capShape(const Params &p, float len, float tilt, float side, float cap, float pin, float lineV) const;
  inline float edgeCap(int ry, const CapShape &c) const;
  inline float wallCap(int ry, const CapShape &c) const;
  inline float wallX(int ry, float xe, float tanA, const CapShape &c) const;
  inline float wallXL(int ry, float xs, float tanA, const CapShape &c) const;
  inline float edgeX(int ry, float xe, float tanA, const CapShape &c) const;
  inline float edgeXL(int ry, float xs, float tanA, const CapShape &c) const;
  void buildRowCache(const Params &p, uint32_t gen);
  void buildShade(const Params &p);
  double rodR = 0, rodSF = 0, rodST = 0;   // the edge shade's rod: radius mm (TUBE_ROD_MM / 2), its fold and TIR onset (rodFold), render_init
  struct RodCache *rod = nullptr;          // its row factors (buildShade), PSRAM, render_init
  const RodRays *rays = nullptr;           // its rod's rays (rod.h): generated into flash, or shared PSRAM (render_init)
  void buildShadePal();
  void applyLens(const Params &p);
  void shadeRowTo(uint16_t *d, const uint16_t *s, int t);
  void postShade();
  void spareRows(uint16_t *strip, const uint16_t *rows, int r0, int r1);
  uint16_t shadeLutS[128]; int shadeLutT = -1;                // shadeRowTo's channel tables for factor shadeLutT (32 R, 64 G, 32 B), strip byte order
  const uint16_t *effectTable(EffectTable &T, const Params &p, const uint16_t *back, const uint16_t *rows, uint32_t gen, float lightK, bool glow) const;
  void drawTube(int y0, const TubeState &st, const Params &p, uint32_t gen, int ticksN);
  void traceBlur(const uint16_t *trace, bool mir, int a0, int a1, int c0, int c1, float filmV, int &aLo, int &aHi);
  LidLawState *lidLaw = nullptr;   // the desk-view lid's liquid (drawTube, Mark::bandMark), PSRAM, render_init; last: no other member moves
};
static Tube tubes[2];
static bool renderOk = false;   // render_init succeeded: every tube exists (the profile resets visit them all)
#if TUBE_COUNT == 3
static Tube *tubeS = nullptr;   // the seconds tube (~16 KB at 10-8-6): internal in fast mode, else PSRAM (render_init)
static inline Tube &tubeAt(int idx) { return idx == 2 ? *tubeS : tubes[idx & 1]; }
#else
static inline Tube &tubeAt(int idx) { return tubes[idx & 1]; }
#endif
#define TUBE_LANE(idx) ((idx) ? 1 : 0)   // the scratch lane of tube idx (Tube::lane)

inline void Mark::operator()(int x, int y, uint16_t c, int covT, int rel) const {
#ifdef TICK_PROF
  if (prof) { profPixel(x, y, c, covT, rel); return; }
#endif
  if (!t.inStrip(x, y)) return;
  int ry = y - y0;
  int m = 256; const uint32_t cU = c | (uint32_t)t.pal.rows[ry] << 16;   // edge shade: the colour darkened as the pixel behind it, the floor's constants by m (sim markFn)
  if (shade) { const int sT = shade[ry]; if (sT) { c = shade565(c, sT); m = 256 - sT; } }
  const bool inside = !onTop && x >= edges.lo[ry] && x < edges.hi[ry];
  if (!onTop && edges.band && bandMark(x, y, ry, c, covT, rel, inside, m, cU)) return;
  if (inside) {
    c = wetColour(t.rd(x, y), c, covT, m, cU);
    if (rel) { covT = covT * T >> 8; if (covT <= 0) return; }   // rear relief fades with the liquid's opacity (sim markFn)
    if (wetT) { covT = covT * wetT[ry] >> 8; if (covT <= 0) return; }   // past the contents' edge the row is the empty tube's wall
  } else if (!onTop) { covT = covT * t.pal.dryT[ry] >> 8; if (covT <= 0) return; }   // rear marks vanish behind the wall band
  if (rel > 0) c = embossHiM(c, m);
  else if (rel < 0) c = embossLo(c);
  t.wr(x, y, covT >= 256 ? c : blend565T(t.rd(x, y), c, covT));
}
#ifdef TICK_PROF
// A tick pixel through the per-pixel compositor (band footprints, rows across the liquid's edge), timed.
void __attribute__((noinline)) Mark::profPixel(int x, int y, uint16_t c, int covT, int rel) const {
  const uint32_t c0 = esp_cpu_get_cycle_count();
  Mark m = *this; m.prof = nullptr;
  m(x, y, c, covT, rel);
  prof[TP_CYC_GEN] += esp_cpu_get_cycle_count() - c0; prof[TP_PX_GEN]++;
}
#endif
// The wet share of a rear mark past the body under the lid (sim markFn): the lid's absorption path at its depth
// (lidWet on q x lidDens, x surfaceBand's share lidPb, at the law's own coordinate (lo + hi) / 2 wEff: 0 at the front line itself).
// Its own noinline flash call, taken on lid pixels only (and its division): bandMark stays as it was.
// Model C (surfaceTone < 0, lidX > 0): the legacy path's transmission and the extra path's (lidWetDeep); past the body's,
// deepT its transmission (else -1: the mark's T).
static float __attribute__((noinline, optimize("fp-contract=off"))) lidMarkWet(const BandInfo &b, int ry, float u, float us, float wEff, float coverage,
                                                                              float lo, float hi, float &deepT) {
  deepT = -1;
  float lw = 0;
  if (b.law) {
    const float up = (lo + hi) / (2 * wEff);
    if (b.lidX > 0) { lw = lidWetDeep(*b.law, b.lidQ[ry] * b.lidDens0, b.lidQ[ry] * b.lidX, up, b.omt); if (lw > 1) { deepT = fmx(0, 1 - lw * b.omt); lw = 1; } }
    else lw = lidWet(*b.law, b.lidQ[ry] * b.lidDens, up);
    lw = b.lidPb * fmn(1, wEff) * lw;
  }
  return fmn(1, lw * coverage * (1 - b.pull[0] * us));
}
// The concave surface band's footprint at a rear-mark pixel — it overlaps the body by hw inside the profile:
// its rim and blick stay on top of the mark (the write is scaled by what they let through; approximation as
// in the sim: the layers' own colour also yields by that share). Past the body the rear wall is seen through
// the dish: the mark is liquid-tinted as far as the fill is opaque there (its own per-pixel opacity, no
// threshold), dry for the rest; the band's plane is the behind-air one, so the coverage never has the
// transparency baked in and the wet part applies it itself. The wet/dry colour mix and the blend over the
// pixel are taken in 888 and rounded ONCE (parity with the sim). Out of the hot operator (noinline): the
// divisions run only on the few mark pixels under a band.
bool __attribute__((noinline)) Mark::bandMark(int x, int y, int ry, uint16_t c, int covT, int rel, bool inside, int m, uint32_t cU) const {
  const BandInfo &b = *edges.band;
  const int xr = b.mirror ? b.L - 1 - x : x;
  const float hw = b.hw;
  if (inside && b.noseK > 0) {   // model C: under a convex nose the mark crosses its extra path too: T x (1 - a (1 - t^(M - 1))) (sim markFn)
    for (int sd = 0; sd < 2; sd++) {
      const float tw = b.fill[sd][ry];
      if (b.w[sd][ry] > 0 || !(tw < 0)) continue;
      const float tt = (sd == 0 ? 1 : -1) * (xr + 0.5f - b.xm[sd][ry]);
      if (tt > -hw) continue;
      const float a = b.noseK * fmn(1, -tw) * (1 - sqrtf(fmx(0, tt / tw)));   // (the nose's drawn opacity)
      if (!(a >= 1 / 255.0f)) continue;
      const float kN = 1 - fmn(1, a) * (1 - b.noseTX);
      Mark mk = *this; mk.edges.band = nullptr; mk.T = (int)(((T * (1 / 256.0f)) * kN) * 256 + 0.5f);
      mk(x, y, (uint16_t)cU, covT, rel);   // the plain body path at that transparency (cU's low half: the mark's own colour)
      return true;
    }
  }
  // the edge whose footprint (hw inside the profile to the stroke width past it) can hold this pixel
  const int side = xr + 0.5f > b.xm[0][ry] - hw ? 0 : 1;
  const float wEff = b.w[side][ry];   // 0: no band on that side; a far pixel gets no coverage below
  if (wEff <= 0) return false;
  const float tt = (side == 0 ? 1 : -1) * (xr + 0.5f - b.xm[side][ry]);
  const float lo = fmx(tt - 0.5f, -hw), hi = fmn(tt + 0.5f, wEff), coverage = hi - lo;
  if (coverage <= 0) return false;
  const float u = clampf(((lo + hi) * 0.5f + hw) / (wEff + hw), 0, 1), us = u * u * (3 - 2 * u);
  const bool lid = b.lid && side == 0;   // the lid: front rim, back contact band, the liquid path thinning to the back line (sim)
  float through;
  if (lid) {
    // the lid's light runs up to its back contact band, weighted by the dish's slope toward the viewer (lidRow,
    // the row's light all round, lidGlossRow at the law's own coordinate), not the band's mid-dish patch
    const float rw = fmn(b.lidRimW, wEff * (1.0f / 3));   // (at most a third of the lid's height there, as lidRow)
    const float ab = fmn(1, b.blick[0][ry] * lidGlossRow(b.lidGlR + ry * LID_GLR_N1, (lo + hi) / (2 * wEff)) * fmx(0, fmn(hi, wEff - rw) - lo));
    const float arF = fmn(1, b.rim[0][ry] * fmx(0, fmn(hi, 0.5f) - fmx(lo, -0.5f)));
    const float arB = fmn(1, b.fill[0][ry] * fmn(1, wEff / 2) * b.rimB * fmx(0, hi - fmx(lo, wEff - rw)));
    through = (1 - ab) * (1 - arF) * (1 - arB);
  } else {
    const float ab = fmn(1, b.blick[side][ry] * coverage * 4 * u * (1 - u));
    const float ar = fmn(1, b.rim[side][ry] * fmx(0, hi - fmx(lo, fmx(0, wEff - 1))));
    through = (1 - ab) * (1 - ar);
  }
  const float wallK = wetT ? wetT[ry] * (1 / 256.0f) : 1;   // sim wallQ / 256
  if (inside) {
    if (through >= 1) return false;   // nothing on top here: the plain body path, byte-identical
    c = wetColour(t.rd(x, y), c, covT, m, cU);
    if (rel) covT = covT * T >> 8;
    covT = (int)(covT * through * wallK + 0.5f); if (covT <= 0) return true;
    if (rel > 0) c = embossHiM(c, m); else if (rel < 0) c = embossLo(c);
    t.wr(x, y, covT >= 256 ? c : blend565T(t.rd(x, y), c, covT));
    return true;
  }
  float deepT = -1;
  const float wet = lid ? lidMarkWet(b, ry, u, us, wEff, coverage, lo, hi, deepT) : fmn(1, b.fill[side][ry] * coverage * (1 - b.pull[side] * us));
  const float cov = covT * (1 / 256.0f);
  const float aw = cov * wet * (rel ? (deepT >= 0 ? deepT : T * (1 / 256.0f)) : 1) * wallK, ad = cov * (1 - wet) * (t.pal.dryT[ry] * (1 / 256.0f));   // (the relief through a deep lid's path too)
  const float al = (aw + ad) * through;
  if (al < 1 / 255.0f) return true;
  const uint16_t bg = t.rd(x, y);
  RGB M = to888(c);
  if (aw > 0) {
    const RGB CT = to888(throughLiquid(bg, c, deepT >= 0 ? (int)(deepT * 256 + 0.5f) : T, C, m, cU));   // (a deep lid's: past the body's)
    M = ad > 0 ? mix(M, CT, aw / (aw + ad)) : CT;
  }
  if (rel > 0) M = to888(embossHiM(q(M), m)); else if (rel < 0) M = to888(embossLo(q(M)));
  t.wr(x, y, al >= 1 ? q(M) : q(mix(to888(bg), M, al)));
  return true;
}

// Glass wall shading weight 0..1 per row (sim: glassW): ambient cylinder shade, specular tent on the
// top wall, faint band on the lower wall. The wall band and rim live in buildPalette.
float Tube::glassW(const Params &p, int y, int hiTop, float lam, const PalCache &pc) const {   // pc: valid for this (gen, H)
  float amb = 0.5f + 0.5f * pc.ambCos[y];
  float w = p.glassBody * (amb + (lam - amb) * p.lightPhys);
  if (y >= hiTop && y < hiTop + p.highlightH)
    w += p.glassHiBright * powf(1 - fabsf((y - hiTop) / fmx(1, p.highlightH - 1) - 0.5f) * 2, p.highlightSharp);
  w += p.glassReflect * pc.reflExp[y];
  return fmn(1, w);
}
// The 3e band's per-row colours (PalCache), after buildPalette and buildRowCache: the expressions drawTube's surface()
// evaluated per row and edge.
void Tube::buildBandRows(PalCache &pc) const {
  auto tone = [&](uint16_t c) -> uint16_t { return rc.depthOn ? depthFilter(c, rc.depthK) : rc.toneT > 0 ? blend565T(c, rc.toneC, rc.toneT) : c; };   // sim toneD
  // A row's four colours are a function of its palette row and back row and rc (keyed on the same (gen, H) as pc).
  for (int ry = 0; ry < H; ry++) {
    if (pc.bandValid && pc.bandKeyRow[ry] == pal.rows[ry] && pc.bandKeyBack[ry] == pal.tubeBackRows[ry]) continue;
    pc.bandKeyRow[ry] = pal.rows[ry]; pc.bandKeyBack[ry] = pal.tubeBackRows[ry];
    pc.bandInner[ry] = tone(blend565(pal.rows[ry], rc.darkC, 0.3f));
    pc.bandLensMix[ry] = blend565(rc.lensC, pal.rows[ry], 0.2f);
    pc.bandBackK[ry] = fmn(1, luma(to888(pal.tubeBackRows[ry])) / 255.0f);
    pc.bandRimC[ry] = q(mix(to888(rc.hiC), to888(q(mix(to888(pal.rows[ry]), to888(rc.darkC), 0.75f))), pc.bandBackK[ry]));
  }
  pc.bandValid = true;
}
// Contents index the palette's thin-edge chord refracts by (water; params carry no index). Sim THIN_IOR.
static constexpr float THIN_IOR = 1.333f;
// Fill pc for (p, H): the same calls on the same arguments as buildPalette / glassW made inline.
void Tube::buildPalCache(const Params &p, uint32_t gen, PalCache &pc) const {
  if (pc.valid && pc.gen == gen && pc.H == H) return;
  pc.valid = true; pc.gen = gen; pc.H = H; pc.bandValid = false;
  const float yc = (H - 1) / 2.0f, wallU = 1 - 2 * fmx(1, p.glassWall) / H;
  // sim buildPalette thinK: the refracted chord √(1 − (u·R/(n·r))²), floored by the wall
  const float thinK = 1 / (THIN_IOR * fmx(1e-3f, 1 - 2 * fmx(0, p.glassWall) / H));
  for (int y = 0; y < H; y++) {
    const float t = (float)y / (H - 1);
    const float u = (y + 0.5f - H / 2.0f) / (H / 2.0f), au = fabsf(u);
    pc.u[y] = u;
    pc.rimPow[y] = powf(fmx(0, (au - wallU) / (1 - wallU)), 2.5f);
    pc.dryExp[y] = p.glassWall <= 0 || au >= wallU ? 0 : expf(-(wallU - au) / 0.04f);
    pc.asinY[y] = asinf(clampf((yc - y) / yc, -1, 1));
    const float ku = u * thinK;
    pc.chord[y] = p.liquidThin > 0 ? sqrtf(fmx(0, 1 - ku * ku)) : 0;
    pc.ambCos[y] = cosf((t - 0.3f) * (float)M_PI * 1.6f);
    const float d = (t - 0.82f) / 0.07f;
    pc.reflExp[y] = expf(-d * d);
  }
  const float wet = clampf(p.wallWet, 0, 1);
  // sim liqU / liqT: the contents fill the share wallWet of the band; past their edge the empty tube's row
  const float liqU = wallU + wet * (1 - wallU);
  RGB body = hexToRgb(p.liquid), lo = hexToRgb(p.liquidLo), tubeBack = hexToRgb(p.tubeBack), tubeBack2 = hexToRgb(p.tubeBack2);
  for (int y = 0; y < H; y++) {   // buildPalette's loop, its light-independent part
    float t = (float)y / (H - 1);
    float u = (y + 0.5f - H / 2.0f) / (H / 2.0f), au = fabsf(u);
    float rim = p.glassRim * pc.rimPow[y];
    float glow = p.glassWallGlow * clampf(0.4f + 3 * (au - wallU) / (1 - wallU), 0, 1);
    pc.wall[y] = glow + rim - glow * rim;
    const float gW = glow * (1 - wet); pc.wetRim[y] = gW + rim - gW * rim;
    pc.dryT[y] = p.glassWall <= 0 ? 1 : au >= wallU ? 0 : 1 - pc.dryExp[y];
    pc.liqDry[y] = p.glassWall <= 0 ? 0 : au >= liqU ? 1 : expf(-(liqU - au) / 0.04f);
    pc.wetT[y] = (uint16_t)((wet < 1 ? 1 - pc.liqDry[y] : 1) * 256 + 0.5f);
    int gradient = (int)jround(p.tubeBackGradient);
    float backMix = gradient == 1 ? t : gradient == 2 ? 1 - fabsf(t * 2 - 1)
      : gradient == 3 ? fabsf(t * 2 - 1) : 0;
    pc.back[y] = mix(tubeBack, tubeBack2, backMix);
    RGB c;
    if (t < 0.33f) c = mix(mix(body, lo, 0.25f), body, t / 0.33f);
    else c = mix(body, lo, ((t - 0.33f) / 0.67f) * p.shadeDepth);
    pc.c0[y] = c;
  }
}

// Top row of the highlight band for highlight angle lightDeg (sim highlightTop).
int Tube::highlightTop(const Params &p, float lightDeg) const {
  float yc = (H - 1) / 2.0f;
  return (int)jround(yc - yc * sinf(lightDeg * (float)M_PI / 180) - (p.highlightH - 1) / 2);
}

#ifdef TUBE_VERIFY
// The step-5 palette code, verbatim (TUBE_VERIFY).
float Tube::glassWRef(const Params &p, int y, int hiTop, float lam) const {
  float t = (float)y / (H - 1);
  float amb = 0.5f + 0.5f * cosf((t - 0.3f) * (float)M_PI * 1.6f);
  float w = p.glassBody * (amb + (lam - amb) * p.lightPhys);
  if (y >= hiTop && y < hiTop + p.highlightH)
    w += p.glassHiBright * powf(1 - fabsf((y - hiTop) / fmx(1, p.highlightH - 1) - 0.5f) * 2, p.highlightSharp);
  float d = (t - 0.82f) / 0.07f;
  w += p.glassReflect * expf(-d * d);
  return fmn(1, w);
}
void Tube::buildPaletteRef(const Params &p, float lightDeg, int hiTop, Palette &pal) const {
  RGB body = hexToRgb(p.liquid), hi = hexToRgb(p.liquidHi), lo = hexToRgb(p.liquidLo);
  RGB tubeBack = hexToRgb(p.tubeBack), tubeBack2 = hexToRgb(p.tubeBack2), ghi = hexToRgb(p.glassHi);
  float br = p.brightness * p.liquidBright;
  RGB liquidHiScaled = scale(hi, br), glassHiScaled = scale(ghi, p.brightness);
  const RGB rimTint = scale(hexToRgb(p.rimTint), p.brightness);
  float bodyL = ambientBodyL(p), ambAmt = ambientAmt(p);
  float yc = (H - 1) / 2.0f, lightRad = 2 * lightDeg * (float)M_PI / 180;
  const RGB rimC = hexToRgb(p.bubbleRim);
  const RGB rimLit = { fmn(255, rimC.r * br), fmn(255, rimC.g * br), fmn(255, rimC.b * br) };   // clipped lit rim (sim rimLit)
  float rowL[TUBE_HEIGHT_MAX];   // per-row body-shading luma (fixed-size local, sim rowL)
  // Wall band (sim buildPalette): rows whose ray misses the bore never reach the back (dryT 0),
  // ramping up over a few rows inside; the liquid still shows through there. A neutral grazing
  // rim rises toward the silhouette on both sides (glassRim). glassWall 0 keeps a one-row rim.
  float wallU = 1 - 2 * fmx(1, p.glassWall) / H;
  RGB glassEdge = scale(mix(ghi, {180, 190, 195}, 0.72f), p.brightness);
  const float wet = clampf(p.wallWet, 0, 1);   // sim: a gas (0) keeps the glow and the empty tube's band over its column
  const float liqU = wallU + wet * (1 - wallU);   // sim liqU: the contents' edge
  const float thinK = 1 / (THIN_IOR * fmx(1e-3f, 1 - 2 * fmx(0, p.glassWall) / H));   // sim thinK
  for (int y = 0; y < H; y++) {
    float t = (float)y / (H - 1);
    float u = (y + 0.5f - H / 2.0f) / (H / 2.0f), au = fabsf(u);
    float rim = p.glassRim * powf(fmx(0, (au - wallU) / (1 - wallU)), 2.5f);
    // Wall glow (sim glowW/wallW): light piped along the wall lights the band itself; plateau with a
    // short ramp starting just inside the band, the grazing rim on top. Dry glass only, as far as the contents
    // wet the wall (wallWet): a liquid frustrates the internal reflection and fills the band (rim alone over it).
    float glow = p.glassWallGlow * clampf(0.4f + 3 * (au - wallU) / (1 - wallU), 0, 1);
    const float wall = glow + rim - glow * rim;
    const float gW = glow * (1 - wet), wetRim = gW + rim - gW * rim;   // over the contents: the glow they leave piped, the rim
    float dryT = p.glassWall <= 0 ? 1 : au >= wallU ? 0 : 1 - expf(-(wallU - au) / 0.04f);
    pal.dryT[y] = (uint16_t)(dryT * 256 + 0.5f);
    int gradient = (int)jround(p.tubeBackGradient);
    float backMix = gradient == 1 ? t : gradient == 2 ? 1 - fabsf(t * 2 - 1)
      : gradient == 3 ? fabsf(t * 2 - 1) : 0;
    RGB back = mix(tubeBack, tubeBack2, backMix);
    float lam = fmx(0, cosf(asinf(clampf((yc - y) / yc, -1, 1)) - lightRad));
    RGB c;
    if (t < 0.33f) c = mix(mix(body, lo, 0.25f), body, t / 0.33f);
    else c = mix(body, lo, ((t - 0.33f) / 0.67f) * p.shadeDepth);
    if (p.lightPhys > 0) c = mix(c, mix(lo, body, 1 - p.shadeDepth * (1 - lam)), p.lightPhys);
    // Thin edge: shorter chord toward the walls absorbs less, the colour drifts to a grey of its
    // own peak channel, strongest on the outermost rows.
    if (p.liquidThin > 0) {
      float ku = u * thinK, chord = sqrtf(fmx(0, 1 - ku * ku)), m = fmx(c.r, fmx(c.g, c.b));
      c = mix(c, {m, m, m}, p.liquidThin * (1 - chord) * (1 - chord));
    }
    rowL[y] = luma(c);   // the light inside the liquid at this row (before backing, highlight, glass: they do not light a bubble)
    // Transparent liquid shows the per-row tube-back gradient. The highlight remains a surface
    // reflection and goes on after it.
    c = scale(c, br);
    c = mix(c, scale(back, p.brightness), p.liquidTransparency);
    // Side-lit rim (sim rimLight/rimTint): rises as u^2 toward the walls.
    if (p.rimLight > 0) {
      float rk = p.rimLight * u * u;
      c = {fmn(255, c.r + rk * rimTint.r), fmn(255, c.g + rk * rimTint.g), fmn(255, c.b + rk * rimTint.b)};
    }
    if (y >= hiTop && y < hiTop + p.highlightH) {
      float k = powf(1 - fabsf((y - hiTop) / fmx(1, p.highlightH - 1) - 0.5f) * 2, p.highlightSharp);
      c = mix(c, liquidHiScaled, fmn(1, (0.35f + 0.65f * k) * p.highlightBright));
    }
    float gw = glassWRef(p, y, hiTop, lam);
    float wetK = p.glassOverLiquid + (1 - p.glassOverLiquid) * p.liquidTransparency, glassWet = gw * wetK;
    // Empty tube: back only where the ray reaches it (wall band dark), glass over it, glow + rim on top.
    const RGB dryRow = mix(scale(mix(scale(back, dryT), ghi, gw), p.brightness), glassEdge, wall);
    pal.tubeBackRows[y] = q(dryRow);
    // Glass weight rises to the dry-side one with transparency; the grazing rim is the outer surface's
    // reflection, full weight over the liquid (sim).
    c = ambientize(mix(mix(c, glassHiScaled, glassWet), glassEdge, wetRim), bodyL, ambAmt);
    if (wet < 1) c = mix(c, dryRow, p.glassWall <= 0 ? 0 : au >= liqU ? 1 : expf(-(liqU - au) / 0.04f));   // past the contents' edge: the empty tube's row
    pal.rows[y] = q(c);
    pal.bubbleIn[y] = q(mix(c, {0, 0, 0}, p.bubbleDark));
  }
  // Fizz ring: the lit rim shaded as the liquid is lit at that row (body shading relative to its brightest row), cap 0.8 (sim).
  float rowLMax = 1; for (int y = 0; y < H; y++) rowLMax = fmx(rowLMax, rowL[y]);
  for (int y = 0; y < H; y++) pal.bubbleRimRows[y] = q(ambientize(scale(rimLit, 0.8f * rowL[y] / rowLMax), bodyL, ambAmt));
  pal.body = q(scale(body, br));
  pal.tubeBack = q(scale(tubeBack, p.brightness));
  pal.bubbleRim = q(ambientize(scale(rimC, br), bodyL, ambAmt));
  float lmax = 1;
  for (int y = 0; y < H; y++) { pal.rowK[y] = luma(to888(pal.rows[y])); lmax = fmx(lmax, pal.rowK[y]); }
  for (int y = 0; y < H; y++) pal.rowK[y] /= lmax;
}
#endif
// Style top light blended (lightPhys) with a Lambert cylinder lit from 2*light (sim buildPalette). lightDeg: the light the
// colours are made for (renderTube's lightKey); hiTop: the highlight band's row, from the exact light (highlightTop). The
// light's only other consumers here are colours: the Lambert weight lam (body shading, glassW's glass weight) and what
// follows from it (rowL -> bubbleRimRows, rowK); the band's rows and its tent take hiTop.
void Tube::buildPalette(const Params &p, float lightDeg, int hiTop, Palette &pal, const PalCache &pc) const {
  RGB body = hexToRgb(p.liquid), hi = hexToRgb(p.liquidHi), lo = hexToRgb(p.liquidLo);
  RGB tubeBack = hexToRgb(p.tubeBack), tubeBack2 = hexToRgb(p.tubeBack2), ghi = hexToRgb(p.glassHi);
  float br = p.brightness * p.liquidBright;
  RGB liquidHiScaled = scale(hi, br), glassHiScaled = scale(ghi, p.brightness);
  const RGB rimTint = scale(hexToRgb(p.rimTint), p.brightness);
  float bodyL = ambientBodyL(p), ambAmt = ambientAmt(p);
  float yc = (H - 1) / 2.0f, lightRad = 2 * lightDeg * (float)M_PI / 180;
  const RGB rimC = hexToRgb(p.bubbleRim);
  const RGB rimLit = { fmn(255, rimC.r * br), fmn(255, rimC.g * br), fmn(255, rimC.b * br) };   // clipped lit rim (sim rimLit)
  float rowL[TUBE_HEIGHT_MAX];   // per-row body-shading luma (fixed-size local, sim rowL)
  // Wall band (sim buildPalette): rows whose ray misses the bore never reach the back (dryT 0),
  // ramping up over a few rows inside; the liquid still shows through there. A neutral grazing
  // rim rises toward the silhouette on both sides (glassRim). glassWall 0 keeps a one-row rim.
  float wallU = 1 - 2 * fmx(1, p.glassWall) / H;
  RGB glassEdge = scale(mix(ghi, {180, 190, 195}, 0.72f), p.brightness);
  const float wet = clampf(p.wallWet, 0, 1);   // sim: a gas (0) keeps the glow and the empty tube's band over its column
  for (int y = 0; y < H; y++) {
    const float u = pc.u[y];   // (y + 0.5 - H / 2) / (H / 2), from pc: a division a row less
    // Wall glow (sim glowW/wallW): light piped along the wall lights the band itself; plateau with a
    // short ramp starting just inside the band, the grazing rim on top. Dry glass only, as far as the contents
    // wet the wall (wallWet): a liquid frustrates the internal reflection and fills the band (rim alone over it).
    // Over the contents (wetRim): the glow they leave piped, the rim. These, dryT, the back gradient and the body
    // shading before the light come from pc (buildPalCache: the same expressions, once per generation).
    const float wall = pc.wall[y], wetRim = pc.wetRim[y], dryT = pc.dryT[y];
    pal.dryT[y] = (uint16_t)(dryT * 256 + 0.5f);
    const RGB back = pc.back[y];
    float lam = fmx(0, cosf(pc.asinY[y] - lightRad));
    RGB c = pc.c0[y];
    if (p.lightPhys > 0) c = mix(c, mix(lo, body, 1 - p.shadeDepth * (1 - lam)), p.lightPhys);
    // Thin edge: shorter chord toward the walls absorbs less, the colour drifts to a grey of its
    // own peak channel, strongest on the outermost rows.
    if (p.liquidThin > 0) {
      float chord = pc.chord[y], m = fmx(c.r, fmx(c.g, c.b));
      c = mix(c, {m, m, m}, p.liquidThin * (1 - chord) * (1 - chord));
    }
    rowL[y] = luma(c);   // the light inside the liquid at this row (before backing, highlight, glass: they do not light a bubble)
    // Transparent liquid shows the per-row tube-back gradient. The highlight remains a surface
    // reflection and goes on after it.
    c = scale(c, br);
    c = mix(c, scale(back, p.brightness), p.liquidTransparency);
    // Side-lit rim (sim rimLight/rimTint): rises as u^2 toward the walls.
    if (p.rimLight > 0) {
      float rk = p.rimLight * u * u;
      c = {fmn(255, c.r + rk * rimTint.r), fmn(255, c.g + rk * rimTint.g), fmn(255, c.b + rk * rimTint.b)};
    }
    if (y >= hiTop && y < hiTop + p.highlightH) {
      float k = powf(1 - fabsf((y - hiTop) / fmx(1, p.highlightH - 1) - 0.5f) * 2, p.highlightSharp);
      c = mix(c, liquidHiScaled, fmn(1, (0.35f + 0.65f * k) * p.highlightBright));
    }
    float gw = glassW(p, y, hiTop, lam, pc);
    float wetK = p.glassOverLiquid + (1 - p.glassOverLiquid) * p.liquidTransparency, glassWet = gw * wetK;
    // Empty tube: back only where the ray reaches it (wall band dark), glass over it, glow + rim on top.
    const RGB dryRow = mix(scale(mix(scale(back, dryT), ghi, gw), p.brightness), glassEdge, wall);
    pal.tubeBackRows[y] = q(dryRow);
    // Glass weight rises to the dry-side one with transparency; the grazing rim is the outer surface's
    // reflection, full weight over the liquid (sim).
    c = ambientize(mix(mix(c, glassHiScaled, glassWet), glassEdge, wetRim), bodyL, ambAmt);
    if (wet < 1) c = mix(c, dryRow, pc.liqDry[y]);   // past the contents' edge: the empty tube's row
    pal.rows[y] = q(c);
    pal.bubbleIn[y] = q(mix(c, {0, 0, 0}, p.bubbleDark));
  }
  // Fizz ring: the lit rim shaded as the liquid is lit at that row (body shading relative to its brightest row), cap 0.8 (sim).
  float rowLMax = 1; for (int y = 0; y < H; y++) rowLMax = fmx(rowLMax, rowL[y]);
  for (int y = 0; y < H; y++) pal.bubbleRimRows[y] = q(ambientize(scale(rimLit, 0.8f * rowL[y] / rowLMax), bodyL, ambAmt));
  pal.body = q(scale(body, br));
  pal.tubeBack = q(scale(tubeBack, p.brightness));
  pal.bubbleRim = q(ambientize(scale(rimC, br), bodyL, ambAmt));
  float lmax = 1;
  for (int y = 0; y < H; y++) { pal.rowK[y] = luma(to888(pal.rows[y])); lmax = fmx(lmax, pal.rowK[y]); }
  for (int y = 0; y < H; y++) pal.rowK[y] /= lmax;
}


// Bake the digit shadow into one plane (w x h texels c/a holding the body at the top-left, see sim
// bakeShadow): the shadow copy, offset `off` px down-right in the shadow colour at `shadowA`, composited
// UNDER the body. The draw pass used to blend the two copies one after the other, each at its coverage
// times the factor k the compositor applies to a mark behind liquid (liquidTransparency; 1 behind air):
// out = bg(1 - k*s)(1 - k*b) + shadowC*k*s*(1 - k*b) + bodyC*k*b. That is one blend of the composite with
// alpha A = 1 - (1 - k*s)(1 - k*b) and colour (shadowC*k*s*(1 - k*b) + bodyC*k*b) / A — the transparency
// INCLUDED, because two layers at k reach an opacity (up to 1 - (1-k)^2) a single mark at k never could.
// So a plane is baked per context: behind air with k = 1, behind liquid with k = transparency, and the
// Mark skips its own transparency step for these glyphs (Mark::bakedT). Exact to within one quantisation
// step at half the per-frame work; the approximations are the wall-band fade rows behind air (their
// factor varies per row) and a non-zero markContrast (floored on the composite instead of per layer).
// Texels are visited bottom-right to top-left so the body texel a shadow sample reads, (x-off, y-off),
// has not been rewritten yet.
// Index of texel (x, y) of a w x h glyph as the viewer reads it; rot: stored turned (see ScaledGlyph, sim texel).
static inline int texel(int x, int y, int w, int h, bool rot) { return rot ? x * h + (h - 1 - y) : y * w + x; }
// The contrast floor (markContrast) baked into the behind-liquid plane against one liquid colour R, the body (sim
// bakeFloor): per texel the colour that, blended over R by its coverage as is, gives what the per-pixel floor would
// have made of it over R, c' = R + (floor(mix(R, c, a)) - R) / a with a = max(T, cov). Drawn without a floor
// (Mark::Cin), so the liquid behind still shows through by the same coverage.
static void bakeFloor(uint16_t *c, const uint8_t *a, int n, float transK, float contrast, uint16_t floorR) {
  const RGB R = to888(floorR); const float lb = luma(R);
  for (int i = 0; i < n; i++) {
    if (!a[i]) continue;
    const float ak = fmx(transK, a[i] / 255.0f);
    if (ak <= 0) continue;
    RGB m = mix(R, to888(c[i]), ak);
    const float lc = luma(m), d = lc - lb;
    if (fabsf(d) >= contrast) continue;   // already apart: the texel as is
    const int dir = d != 0 ? (d > 0 ? 1 : -1) : (lb > 110 ? -1 : 1);
    const float target = clampf(lb + dir * contrast, 0, 255);
    m = dir < 0 ? scale(m, target / fmx(1, lc)) : mix(m, RGB{255, 255, 255}, fmn(1, (target - lc) / fmx(1, 255 - lc)));
    c[i] = q(RGB{R.r + (m.r - R.r) / ak, R.g + (m.g - R.g) / ak, R.b + (m.b - R.b) / ak});
  }
}
// Contrast floor of the rear sprite digits baked into their behind-liquid plane (sim floorBake): C and the body
// colour, or C = 0 (no floor, digits on top, no baked shadow plane).
static void floorBake(const Params &p, float &C, uint16_t &R) {
  C = p.markContrast * p.digitBright; R = 0;
  if (!(C > 0) || p.digitsOnTop || !(p.digitShadow && p.digitShadowStrength > 0)) { C = 0; return; }
  R = q(scale(hexToRgb(p.liquid), p.brightness * p.liquidBright));
}
static void bakeShadow(uint16_t *c, uint8_t *a, int w, int h, int bw, int bh, int off, uint16_t shadowC, float shadowA, float k, bool rot) {
  const RGB sc = to888(shadowC);
  for (int y = h - 1; y >= 0; y--) for (int x = w - 1; x >= 0; x--) {
    const int i = texel(x, y, w, h, rot);
    const int as = x >= off && y >= off ? a[texel(x - off, y - off, w, h, rot)] : 0;
    const int ab = x < bw && y < bh ? a[i] : 0;
    if (!as && (!ab || k >= 1)) continue;                // empty, or a body-only texel behind air: unchanged
    const float s = as * shadowA * (1.0f / 255) * k, b = ab * (1.0f / 255) * k, A = 1 - (1 - s) * (1 - b);
    if (A <= 0) { c[i] = 0; a[i] = 0; continue; }        // fully transparent (k = 0: opaque liquid hides the mark)
    const float ws = s * (1 - b) / A, wb = b / A;
    const RGB bc = ab ? to888(c[i]) : RGB{ 0, 0, 0 };
    c[i] = q({ sc.r * ws + bc.r * wb, sc.g * ws + bc.g * wb, sc.b * ws + bc.b * wb });
    a[i] = (uint8_t)jround(A * 255);
  }
}

// shadow: 565 colour of the baked digit shadow (-1 = none), shadowA its opacity, shadowOff its px offset,
// transK the liquid transparency the behind-liquid plane is baked for (clamped float, as in the sim).
ScaledGlyph *Tube::scaledGlyphs(int sheetIdx, int bw, int bh, float brightness, uint32_t tintHex, float tintAmt, float tone,
                                int shadow, float shadowA, int shadowOff, float transK, bool rot, float floorC, uint16_t floorR) {
  if (sheetIdx < 0 || sheetIdx >= NUM_SPRITE_SHEETS) return nullptr;
  ScaledSet &S = set;
  if (!S.poolC || !S.poolA || !EXP565 || !digitRows) return nullptr;   // render_init failed: no sprite digits (visible)
  if (S.sheet == sheetIdx && S.bw == bw && S.bh == bh && S.brightness == brightness && S.tint == tintHex && S.tintAmt == tintAmt && S.tone == tone
      && S.shadow == shadow && S.shadowA == shadowA && S.shadowOff == shadowOff && S.transK == transK && S.rot == rot
      && S.floorC == floorC && S.floorR == floorR) return S.g;
  const int off = shadow >= 0 ? shadowOff : 0;   // baked shadow margin (right and bottom)
  const SpriteSheet &sp = *SPRITE_SHEETS[sheetIdx];
  RGB tint = hexToRgb(tintHex);
  auto tm = [&](float v, float ch) { return v * (1 - tintAmt) + v * (ch / 255.0f) * tintAmt; };
  float t = fmx(-1, fmn(1, tone));
  auto tn = [&](float v) { return t < 0 ? v * (1 + t) : v + (255 - v) * t; };
  int used = 0;
  for (int d = 0; d < 10; d++) {
    int gw = (int)fmx(1, jround(sp.widths[d] * (float)bw / sp.cellW));
    float cx0 = d * sp.cellW + (sp.cellW - sp.widths[d]) / 2.0f;
    const int tw = gw + off, th = bh + off, planes = off > 0 ? 2 : 1;
    if (used + planes * tw * th > GLYPH_POOL_PX) { S.g[d] = { 0, 0, 0, S.poolC, S.poolC, S.poolA, S.poolA, { nullptr, nullptr } }; continue; }   // over budget: glyph dropped
    S.g[d].w = rot ? th : tw; S.g[d].h = rot ? tw : th; S.g[d].adv = gw;
    S.g[d].c = S.poolC + used; S.g[d].a = S.poolA + used; used += tw * th;
    if (planes == 2) { S.g[d].cw = S.poolC + used; S.g[d].aw = S.poolA + used; used += tw * th; }
    else { S.g[d].cw = S.g[d].c; S.g[d].aw = S.g[d].a; }
    memset(S.g[d].c, 0, tw * th * 2); memset(S.g[d].a, 0, tw * th);
    // Box bounds as exact ratios (x * width / gw, not x / sx): the reciprocal form lands a hair below an
    // integer in float and a hair above in the sim's doubles, dropping the glyph's last sheet column here.
    for (int y = 0; y < bh; y++) for (int x = 0; x < gw; x++) {
      int X0 = (int)ffloor(cx0 + (float)(x * sp.widths[d]) / gw), X1 = (int)fmx(X0 + 1, ffloor(cx0 + (float)((x + 1) * sp.widths[d]) / gw));
      int Y0 = (int)ffloor((float)(y * sp.cellH) / bh), Y1 = (int)fmx(Y0 + 1, ffloor((float)((y + 1) * sp.cellH) / bh));
      float r = 0, g = 0, b = 0, al = 0; int n = 0;
      for (int Y = Y0; Y < Y1; Y++) for (int X = X0; X < X1; X++) {
        if (X < 0 || X >= sp.w || Y < 0 || Y >= sp.h) { n++; continue; }
        const uint8_t *px4 = sp.rgba + ((size_t)Y * sp.w + X) * 4; float pa = px4[3];
        r += px4[0] * pa; g += px4[1] * pa; b += px4[2] * pa; al += pa; n++;
      }
      int k = texel(x, y, tw, th, rot);
      if (al > 0) {
        S.g[d].c[k] = q(scale({ tn(tm(r / al, tint.r)), tn(tm(g / al, tint.g)), tn(tm(b / al, tint.b)) }, brightness));
        S.g[d].a[k] = (uint8_t)jround(al / n);
      }
    }
    if (planes == 2) {
      memcpy(S.g[d].cw, S.g[d].c, tw * th * 2); memcpy(S.g[d].aw, S.g[d].a, tw * th);
      bakeShadow(S.g[d].c, S.g[d].a, tw, th, gw, bh, off, (uint16_t)shadow, shadowA, 1.0f, rot);
      bakeShadow(S.g[d].cw, S.g[d].aw, tw, th, gw, bh, off, (uint16_t)shadow, shadowA, transK, rot);
      if (floorC > 0) bakeFloor(S.g[d].cw, S.g[d].aw, tw * th, transK, floorC, floorR);
    }
    // Row spans of both planes (the behind-liquid plane can be all-transparent at transparency 0).
    S.g[d].span[0] = S.g[d].span[1] = nullptr;
    const int sw = S.g[d].w, sh = S.g[d].h;   // the stored (panel-frame) box
    if (S.poolS && sh <= GLYPH_SPAN_ROWS && sw <= 255) {   // endpoints are bytes: a wider glyph draws full rows
      for (int pl = 0; pl < planes; pl++) {
        uint8_t *sp = S.poolS + (d * 2 + pl) * GLYPH_SPAN_ROWS * 2; const uint8_t *ap = pl ? S.g[d].aw : S.g[d].a;
        for (int y = 0; y < sh; y++) {
          int x0 = 0, x1 = 0;
          for (int x = 0; x < sw; x++) if (ap[y * sw + x]) { if (x1 == 0) x0 = x; x1 = x + 1; }
          sp[y * 2] = (uint8_t)x0; sp[y * 2 + 1] = (uint8_t)x1;
        }
        S.g[d].span[pl] = sp;
      }
      if (planes == 1) S.g[d].span[1] = S.g[d].span[0];
    }
  }
  S.sheet = sheetIdx; S.bw = bw; S.bh = bh; S.brightness = brightness; S.tint = tintHex; S.tintAmt = tintAmt; S.tone = tone;
  S.shadow = shadow; S.shadowA = shadowA; S.shadowOff = shadowOff; S.transK = transK; S.rot = rot; S.floorC = floorC; S.floorR = floorR;
  return S.g;
}


bool Tube::layoutLabels(int y0, const Params &p, uint32_t gen, int ticksN, const TubeState &st, float fill, Labels &lb) {
  const float acrossTilt = st.acrossTilt;
  bool minutes = ticksN == 60;
  int every = (int)fmx(1, jround(minutes ? p.digitMinuteStep : p.digitHourStep));
  // Motion-dependent parts of the layout, folded into the cache key.
  int bottomOff = p.digitsOnTop ? (int)jround(acrossTilt * p.topParallax) : 0;
  // View-angle parallax (sim layoutLabels): the rear wall's shift behind air and behind liquid, 1/16 px, quantised by the
  // physics step (TubeState rearX16 … rearY16w).
  {
    const bool rear = !p.digitsOnTop;
    lb.sx16d = rear ? st.rearX16 : 0; lb.sy16d = rear ? st.rearY16 : 0; lb.sx16w = rear ? st.rearX16w : 0; lb.sy16w = rear ? st.rearY16w : 0;
  }
  const ShiftTap tyD = shiftTap(lb.sy16d, lb.sy16w, 0), tyW = shiftTap(lb.sy16d, lb.sy16w, 256);
  const int keyRowD = tyD.i * 2 + (tyD.w1 ? 1 : 0), keyRowW = tyW.i * 2 + (tyW.w1 ? 1 : 0);
  int start = (int)jround(minutes ? p.digitMinuteStart : p.digitHourStart); if (start <= 0) start = every;
  int first = start, last = ticksN - 1;
  if (minutes ? p.digitsLastOnlyM : p.digitsLastOnlyH) {
    float f = fill < 0 ? 0 : fill * ticksN; if (f > ticksN - 1e-3f) f = ticksN - 1e-3f;
    int s = minutes ? every : 1; first = last = (int)f / s * s;
    if (first == 0) first = 1;
  }
  if (lb.valid && lb.gen == gen && lb.H == H && lb.bottomOff == bottomOff && lb.first == first && lb.keyRowD == keyRowD && lb.keyRowW == keyRowW) return lb.have;
  lb.valid = true; lb.gen = gen; lb.H = H; lb.bottomOff = bottomOff; lb.first = first; lb.keyRowD = keyRowD; lb.keyRowW = keyRowW; lb.have = false;
  if (!p.digits) return false;
  float kx = minutes ? p.digitScaleXMin : p.digitScaleX, ky = minutes ? p.digitScaleYMin : p.digitScaleY;
  float bottom = (minutes ? p.digitBottomMin : p.digitBottom) + bottomOff;
  int idx = (int)jround(p.digitFont); bool useSprite = idx >= SPRITE_FONT;
  const Font *font = &FONTS[idx < 0 ? 0 : idx >= NUM_FONTS ? NUM_FONTS - 1 : idx];
  // Vertical watch: the glyph's width lies across the tube and its height along it, so the scales swap roles.
  const bool V = p.vertical; const float kw = V ? ky : kx;
  int bw = (int)fmx(1, jround((useSprite ? GLYPH_EM_W : font->w) * kw));
  int bh = (int)fmx(1, jround((useSprite ? GLYPH_EM_H : font->h) * (V ? kx : ky)));
  if (bh > GLYPH_BH_CAP) bh = GLYPH_BH_CAP;
  float shadowA = clampf(p.digitShadowStrength, 0, 1); int shadowOff = (int)fmx(1, jround(p.digitShadowOffset));
  int shadow = p.digitShadow && shadowA > 0 ? q(scale(hexToRgb(p.digitShadowColor), p.brightness * p.digitBright)) : -1;
  // Sprite glyphs carry the shadow baked in (one draw pass); bitmap glyphs still draw it as a second pass.
  // The behind-liquid plane is baked for the liquid transparency itself (the Mark skips its own step for
  // these glyphs): the unquantised float, as in the sim, so both bakes round the same way.
  float floorC; uint16_t floorR; floorBake(p, floorC, floorR);
  ScaledGlyph *sprite = useSprite ? scaledGlyphs(idx - SPRITE_FONT, bw, bh, p.brightness * p.digitBright, p.digitTint, p.digitTintAmount, p.digitTone, shadow, shadowA, shadowOff, clampf(p.liquidTransparency, 0, 1), V, floorC, floorR) : nullptr;
  int gap = sprite ? (int)fmx(1, jround(bw / 5.0f)) : (int)fmx(1, jround(kw));
  int yBase = y0 + H - 1 - (int)bottom, yTop = yBase - bh + 1;
  // NB: sim uses yBase = y0+H-1-bottom with fractional `bottom` possible; presets use integers.
  if (p.digitsOnTop) { markSourceRows(H, p.topLens, lb.sourceRows, p.lensCurve); memcpy(lb.drySourceRows, lb.sourceRows, sizeof(lb.sourceRows)); }
  else { markSourceRows(H, p.bottomLens, lb.sourceRows); markSourceRows(H, p.digitDryLens, lb.drySourceRows); }
  lb.n = 0;
  const bool flip = V && p.remaining;   // vertical + remaining: the scale runs from the top (right) end
  int yMin = yBase + 1, yMax = yBase;   // vertical: the labels' extent across the tube
  for (int i = first; i <= last && lb.n < LABELS_MAX; i += every) {
    Label &l = lb.list[lb.n++];
    if (minutes && p.digitsLeadingZero) { l.text[0] = '0' + i / 10; l.text[1] = '0' + i % 10; l.len = 2; }
    else if (i >= 10) { l.text[0] = '0' + i / 10; l.text[1] = '0' + i % 10; l.len = 2; }
    else { l.text[0] = '0' + i; l.len = 1; }
    int w = -gap;
    for (int k = 0; k < l.len; k++) { l.adv[k] = sprite ? sprite[l.text[k] - '0'].adv : bw; w += l.adv[k] + gap; }
    int m = (int)jround(p.cornerR);
    if (V) {
      // centred on its tick along the tube and on the tube's axis across it (`digitBottom` has no say; the front
      // parallax still shifts it); a label too wide for the tube starts at the near wall
      const float cc = (float)i * L / ticksN;
      int x0 = (int)jround((flip ? L - cc : cc) - bh / 2.0f);
      l.x0 = x0 < m ? m : x0 > L - bh - m ? L - bh - m : x0;
      l.y = y0 + ((H - w) >> 1) - bottomOff; if (l.y < y0) l.y = y0;
      if (l.y < yMin) yMin = l.y;
      if (l.y + w - 1 > yMax) yMax = l.y + w - 1;
      continue;
    }
    int x0 = (int)jround((float)i * L / ticksN - w / 2.0f);
    l.x0 = x0 < m ? m : x0 > L - w - m ? L - w - m : x0; l.y = yTop;
  }
  int sourceRy0 = (V ? yMin : yTop) - y0, sourceRy1 = (V ? yMax : yBase) - y0 + (shadow >= 0 ? shadowOff : 0);
  lb.ry0 = H; lb.ry1 = -1; lb.dryRy0 = H; lb.dryRy1 = -1;
  // a copy's rows: its source rows before the vertical shift, one more for a fractional overhang (sim rowSpan)
  const int loW = sourceRy0 + tyW.i, hiW = sourceRy1 + tyW.i + (tyW.w1 ? 1 : 0);
  const int loD = sourceRy0 + tyD.i, hiD = sourceRy1 + tyD.i + (tyD.w1 ? 1 : 0);
  for (int ry = 0; ry < H; ry++) {
    if (lb.sourceRows[ry] >= loW && lb.sourceRows[ry] <= hiW) {
      if (ry < lb.ry0) lb.ry0 = ry;
      if (ry > lb.ry1) lb.ry1 = ry;
    }
    if (lb.drySourceRows[ry] >= loD && lb.drySourceRows[ry] <= hiD) {
      if (ry < lb.dryRy0) lb.dryRy0 = ry;
      if (ry > lb.dryRy1) lb.dryRy1 = ry;
    }
  }
  lb.bw = bw; lb.bh = bh; lb.yTop = yTop; lb.vertical = V;
  lb.sprite = sprite; lb.font = font; lb.gap = gap; lb.shadow = shadow; lb.shadowT = alphaT(shadowA); lb.shadowOff = shadowOff;
  digitRowColors(p, bh, lb.rows);
  lb.have = true;
  return true;
}

// Coverage (0..255) and colour of glyph pixel (cx, cy); both only defined inside w x h.
struct BitmapSampler {
  const uint8_t *g; const Font &f; const Labels &lb; int w, h, msb; bool rot;
  // rot (vertical watch): turned a quarter — panel (cx, cy) reads glyph column cy, row bh - 1 - cx
  BitmapSampler(const Font &ff, int d, const Labels &l) : g(ff.g[d]), f(ff), lb(l), w(l.vertical ? l.bh : l.bw), h(l.vertical ? l.bw : l.bh), msb(1 << (ff.w - 1)), rot(l.vertical) {}
  int a(int cx, int cy) const {
    const int gx = rot ? cy : cx, gy = rot ? lb.bh - 1 - cx : cy;
    int col = gx * f.w / lb.bw; if (col > f.w - 1) col = f.w - 1;
    int row = gy * f.h / lb.bh; if (row > f.h - 1) row = f.h - 1;
    return (g[row] & (msb >> col)) ? 255 : 0;
  }
  uint16_t c(int cx, int cy) const { return lb.rows[rot ? lb.bh - 1 - cx : cy]; }
  int aw(int cx, int cy) const { return a(cx, cy); }                  // no baked shadow: one plane
  uint16_t cw(int cx, int cy) const { return c(cx, cy); }
};
struct SpriteSampler {
  const ScaledGlyph &g; int w, h;
  explicit SpriteSampler(const ScaledGlyph &gg) : g(gg), w(gg.w), h(gg.h) {}
  int a(int cx, int cy) const { return g.a[cy * g.w + cx]; }
  uint16_t c(int cx, int cy) const { return g.c[cy * g.w + cx]; }
  int aw(int cx, int cy) const { return g.aw[cy * g.w + cx]; }
  uint16_t cw(int cx, int cy) const { return g.cw[cy * g.w + cx]; }
};
// One destination column xd across the meniscus (0 < wet share k < 256; sim drawGlyph): every tube row, its source row
// blended from the dry warp toward the wet one by k, the parallax likewise (shiftTap), bilinear taps (weights 1/65536)
// of the plane the Mark picks per pixel: coverage and premultiplied colour (mix565). xg: the copy's panel x (glyph x plus
// the shadow offset). Only the columns under a meniscus take this per-pixel path.
// Tube rows [r0, r1) only (step 9: band by band; 0, lb.H = every row).
template <class S>
static void __attribute__((noinline)) drawRampColumn(const S &s, int xg, int xd, int k, int y0, int yTop, const Labels &lb, const Mark &mark, bool shadowPass,
                                                     int r0, int r1, int o16) {   // o16: the column's lid offset (Warp::offAt)
  const ShiftTap tx = shiftTap(lb.sx16d, lb.sx16w, k, o16), ty = shiftTap(lb.sy16d, lb.sy16w, k);
  const int cx = xd - xg - tx.i; if (cx < 0 || cx > s.w) return;
  const int sourceTop = yTop - y0 + (shadowPass ? lb.shadowOff : 0) + ty.i;
  auto covOf = [&](int a) { return shadowPass ? LUT_alphaT16[a] * lb.shadowT >> 8 : LUT_alphaT16[a]; };
  if (!tx.w1 && !ty.w1) {   // whole px: the one tap
    if (cx >= s.w) return;
    for (int ry = r0; ry < r1; ry++) {
      const int cy = blendRow(lb.drySourceRows[ry], lb.sourceRows[ry], k) - sourceTop; if (cy < 0 || cy >= s.h) continue;
      const bool L = mark.inLiquid(xd, ry);
      const int a = L ? s.aw(cx, cy) : s.a(cx, cy); if (!a) continue;
      mark(xd, y0 + ry, shadowPass ? (uint16_t)lb.shadow : L ? s.cw(cx, cy) : s.c(cx, cy), covOf(a));
    }
    return;
  }
  const int wx0 = 256 - tx.w1, wy0 = 256 - ty.w1;
  const int w00 = wx0 * wy0, w10 = tx.w1 * wy0, w01 = wx0 * ty.w1, w11 = tx.w1 * ty.w1;
  for (int ry = r0; ry < r1; ry++) {
    const int cy = blendRow(lb.drySourceRows[ry], lb.sourceRows[ry], k) - sourceTop; if (cy < 0 || cy > s.h) continue;
    const bool L = mark.inLiquid(xd, ry);
    auto tap = [&](int u, int v) -> int { return u < 0 || v < 0 || u >= s.w || v >= s.h ? 0 : L ? s.aw(u, v) : s.a(u, v); };
    auto col = [&](int m, int u, int v) -> uint32_t { return m ? (L ? s.cw(u, v) : s.c(u, v)) : 0; };   // a weighted tap lies inside
    const int a00 = tap(cx, cy) * w00, a10 = tap(cx - 1, cy) * w10, a01 = tap(cx, cy - 1) * w01, a11 = tap(cx - 1, cy - 1) * w11;
    const int a = (a00 + a10 + a01 + a11 + 32768) >> 16; if (!a) continue;
    const uint16_t c = shadowPass ? (uint16_t)lb.shadow
      : mix565(a00, a10, a01, a11, col(a00, cx, cy), col(a10, cx - 1, cy), col(a01, cx, cy - 1), col(a11, cx - 1, cy - 1), a);
    mark(xd, y0 + ry, c, covOf(a));
  }
}
// The rows drawRampColumn can draw for this column (its row test alone), widened into [lo, hi].
static void __attribute__((noinline)) rampColumnRows(int sw, int sh, int xg, int xd, int k, int y0, int yTop, const Labels &lb, bool shadowPass,
                                                     int16_t &lo, int16_t &hi, int o16) {
  const ShiftTap tx = shiftTap(lb.sx16d, lb.sx16w, k, o16), ty = shiftTap(lb.sy16d, lb.sy16w, k);
  const int cx = xd - xg - tx.i; if (cx < 0 || cx > sw || (cx == sw && !tx.w1)) return;
  const int sourceTop = yTop - y0 + (shadowPass ? lb.shadowOff : 0) + ty.i;
  for (int ry = 0; ry < lb.H; ry++) {
    const int cy = blendRow(lb.drySourceRows[ry], lb.sourceRows[ry], k) - sourceTop; if (cy < 0 || cy > sh || (cy == sh && !ty.w1)) continue;
    if (ry < lo) lo = (int16_t)ry;
    if (ry > hi) hi = (int16_t)ry;
  }
}
// Step 9: one glyph pass, planned once a frame (Tube::planLabels; the marks are then drawn band by band): which columns
// its copies draw, its meniscus (ramp) columns and the rows those can draw. PSRAM (MarkPlan).
struct GlyphPlan {
  const ScaledGlyph *g;                 // sprite glyph (pass 0); null for a bitmap pass
  uint8_t pass, d;                      // 0 sprite, 1 bitmap shadow copy, 2 bitmap body; the digit (bitmap)
  bool anyDry, anyWet;
  int16_t x, yTop;                      // the glyph's panel x (sprite: after the vertical margin), its label row
  int16_t rampLo, rampHi, rampR0, rampR1;   // ramp columns [rampLo, rampHi] (none: rampLo > rampHi), their rows [rampR0, rampR1]
  int16_t dA0, dA1, dB0, dB1, w0, w1;   // sprite: the copies' glyph columns
  int16_t xg;                           // bitmap: the copy's panel x
  int16_t ixD, iyD, wxD, wyD, ixW, iyW, wxW, wyW;   // the dry / wet copy's parallax taps (shiftTap at share 0 / 256)
  uint32_t dcol[5], wcol[5];            // bitmap: glyph columns 0..128 the dry / wet copy draws
};
static inline bool bit(const uint32_t *m, int i) { return (m[i >> 5] >> (i & 31)) & 1; }
// The plan of one bitmap glyph pass (drawGlyph's set-up). A glyph (see sim drawGlyph): a panel column shows one image,
// chosen by its wet share: behind air (0) the dry copy (digitDryLens rows) at the dry parallax, behind liquid (256) the
// wet copy (bottomLens rows) at the wet one, sub-pixel parallax bilinearly resampled (weights 1/256: coverage and
// premultiplied colour, mix565) so it glides; across the meniscus drawRampColumn. Rows outer (glyph memory is
// row-major); every pixel is written at most once.
// The dry and the wet copy's parallax taps (share 0 / 256).
static inline void planTaps(const Labels &lb, GlyphPlan &gp) {
  const ShiftTap dx = shiftTap(lb.sx16d, lb.sx16w, 0), dy = shiftTap(lb.sy16d, lb.sy16w, 0);
  const ShiftTap wx = shiftTap(lb.sx16d, lb.sx16w, 256), wy = shiftTap(lb.sy16d, lb.sy16w, 256);
  gp.ixD = (int16_t)dx.i; gp.wxD = (int16_t)dx.w1; gp.iyD = (int16_t)dy.i; gp.wyD = (int16_t)dy.w1;
  gp.ixW = (int16_t)wx.i; gp.wxW = (int16_t)wx.w1; gp.iyW = (int16_t)wy.i; gp.wyW = (int16_t)wy.w1;
}
template <class S>
static void planGlyph(const S &s, int x, int y0, int yTop, const Labels &lb, const Warp &warp, bool shadowPass, GlyphPlan &gp) {
  // the shadow copy sits down-right as read: a vertical watch's down is the panel's left
  const int off = shadowPass ? lb.shadowOff : 0, xg = x + (lb.vertical ? -off : off);
  const int gw = s.w > 128 ? 128 : s.w;
  gp.g = nullptr; gp.pass = shadowPass ? 1 : 2; gp.x = (int16_t)x; gp.yTop = (int16_t)yTop; gp.xg = (int16_t)xg;
  planTaps(lb, gp);
  memset(gp.dcol, 0, sizeof(gp.dcol)); memset(gp.wcol, 0, sizeof(gp.wcol));
  bool anyDry = false, anyWet = false;
  // copy column c lies at panel xg + i + c; one more for a fractional overhang
  for (int cx = 0, n = gw + (gp.wxD ? 1 : 0); cx < n; cx++)
    if (warp(xg + gp.ixD + cx) == 0) { gp.dcol[cx >> 5] |= 1u << (cx & 31); anyDry = true; }
  for (int cx = 0, n = gw + (gp.wxW ? 1 : 0); cx < n; cx++)
    if (warp(xg + gp.ixW + cx) == 256) { gp.wcol[cx >> 5] |= 1u << (cx & 31); anyWet = true; }
  gp.anyDry = anyDry; gp.anyWet = anyWet;
  gp.rampLo = 1; gp.rampHi = 0; gp.rampR0 = (int16_t)lb.H; gp.rampR1 = -1;
  if (warp.all()) return;
  const int xr1 = xg + gw + (gp.ixD > gp.ixW ? gp.ixD : gp.ixW) + warp.offMax;   // (widened by the lid's offsets)
  for (int xd = xg + (gp.ixD < gp.ixW ? gp.ixD : gp.ixW) - warp.offMax; xd <= xr1; xd++) {
    const int k = warp(xd);
    if (!(k > 0 && k < 256)) continue;
    if (gp.rampLo > gp.rampHi) gp.rampLo = (int16_t)xd;
    gp.rampHi = (int16_t)xd;
    rampColumnRows(s.w, s.h, xg, xd, k, y0, yTop, lb, shadowPass, gp.rampR0, gp.rampR1, warp.offAt(xd, k));
  }
}
// A planned bitmap glyph pass over tube rows [r0, r1).
template <class S>
static void drawGlyphRows(const S &s, const GlyphPlan &gp, int y0, const Labels &lb, const Warp &warp, const Mark &mark, int r0, int r1) {
  const bool shadowPass = gp.pass == 1;
  const int off = shadowPass ? lb.shadowOff : 0, xg = gp.xg, sourceTop = gp.yTop - y0 + off;
  auto covT = [&](int a) { return shadowPass ? LUT_alphaT16[a] * lb.shadowT >> 8 : LUT_alphaT16[a]; };   // shadow copy at its own opacity
  const int gw = s.w > 128 ? 128 : s.w;
  const bool anyDry = gp.anyDry, anyWet = gp.anyWet;
  // Plane per PIXEL: the behind-liquid plane (aw/cw) exactly where the Mark composites through the liquid,
  // the behind-air plane elsewhere. The column's wet share above decides which image (warp and parallax) it shows;
  // the meniscus makes rows of one column differ, and there the Mark's per-row test picks the plane.
  auto A = [&](bool L, int cx, int cy) -> int { return L ? s.aw(cx, cy) : s.a(cx, cy); };
  auto Cc = [&](bool L, int cx, int cy) -> uint16_t { return L ? s.cw(cx, cy) : s.c(cx, cy); };
  auto tap = [&](bool L, int cx, int cy) -> int { return cx < 0 || cy < 0 || cx >= s.w || cy >= s.h ? 0 : A(L, cx, cy); };
  // One copy's glyph row: copy column c at panel xg + ix + c samples source (c - fx, cy - fy) (taps at columns c / c-1,
  // rows cy / cy-1); whole px: the one tap with its own colour.
  auto copyRow = [&](const uint32_t *cols, int ix, int wx1, int wy1, int cy, int ry, int y) {
    if (!wx1 && !wy1) {
      if (cy >= s.h) return;
      for (int cx = 0; cx < gw; cx++) {
        if (!bit(cols, cx)) continue;
        const bool L = mark.inLiquid(xg + ix + cx, ry); int a = A(L, cx, cy); if (!a) continue;
        mark(xg + ix + cx, y, shadowPass ? (uint16_t)lb.shadow : Cc(L, cx, cy), covT(a));
      }
      return;
    }
    const int wx0 = 256 - wx1, wy0 = 256 - wy1;
    const int w00 = wx0 * wy0, w10 = wx1 * wy0, w01 = wx0 * wy1, w11 = wx1 * wy1;
    for (int cx = 0, n = gw + (wx1 ? 1 : 0); cx < n; cx++) {
      if (!bit(cols, cx)) continue;
      const bool L = mark.inLiquid(xg + ix + cx, ry);
      int a00 = tap(L, cx, cy) * w00, a10 = tap(L, cx - 1, cy) * w10;
      int a01 = tap(L, cx, cy - 1) * w01, a11 = tap(L, cx - 1, cy - 1) * w11;
      int a = (a00 + a10 + a01 + a11 + 32768) >> 16; if (!a) continue;
      auto col = [&](int m, int u, int v) -> uint32_t { return m ? Cc(L, u, v) : 0; };   // a weighted tap lies inside
      const uint16_t c = shadowPass ? (uint16_t)lb.shadow
        : mix565(a00, a10, a01, a11, col(a00, cx, cy), col(a10, cx - 1, cy), col(a01, cx, cy - 1), col(a11, cx - 1, cy - 1), a);
      mark(xg + ix + cx, y, c, covT(a));
    }
  };
  int a0 = lb.dryRy0 < lb.ry0 ? lb.dryRy0 : lb.ry0, a1 = lb.dryRy1 > lb.ry1 ? lb.dryRy1 : lb.ry1;
  if (a0 < r0) a0 = r0; if (a1 > r1 - 1) a1 = r1 - 1;
  for (int ry = a0; ry <= a1; ry++) {
    const int y = y0 + ry;
    const int cyD = lb.drySourceRows[ry] - sourceTop - gp.iyD;
    if (anyDry && ry >= lb.dryRy0 && ry <= lb.dryRy1 && cyD >= 0 && cyD <= s.h) copyRow(gp.dcol, gp.ixD, gp.wxD, gp.wyD, cyD, ry, y);
    const int cy = lb.sourceRows[ry] - sourceTop - gp.iyW;
    if (anyWet && ry >= lb.ry0 && ry <= lb.ry1 && cy >= 0 && cy <= s.h) copyRow(gp.wcol, gp.ixW, gp.wxW, gp.wyW, cy, ry, y);
  }
  const int ra = r0 > gp.rampR0 ? r0 : gp.rampR0, rb = r1 < gp.rampR1 + 1 ? r1 : gp.rampR1 + 1;
  if (ra >= rb) return;
  for (int xd = gp.rampLo; xd <= gp.rampHi; xd++) {
    const int k = warp(xd);
    if (k > 0 && k < 256) drawRampColumn(s, xg, xd, k, y0, gp.yTop, lb, mark, shadowPass, ra, rb, warp.offAt(xd, k));
  }
}
// ---------------------------------------------------------------------------------------------
// sprite glyphs: row-run compositor
// ---------------------------------------------------------------------------------------------
// The generic path classifies every texel on its own (edge test, band test, strip test, plane choice),
// which is branchy enough to spill on Xtensa. Here a glyph row is cut once into runs on which every
// decision is constant — top / behind air / behind liquid — and each run goes through a small loop.
// Sprite digits differ from drawGlyph<SpriteSampler> in one look decision (step 8 of the LCD perf plan,
// 2026-10-30; sim drawDigitLayer): no surface band is composited over them, so no pixel needs the per-pixel
// compositor outside the ramp.

// MODE 0: on top or behind air (coverage scaled by scaleT: 256 on top, the row's dryT behind air).
// MODE 1: behind liquid, transparency baked into the plane and no contrast floor: the texel colour as is.
// MODE 2: behind liquid, general (throughLiquid per pixel).
// MODE 3: behind liquid, transparency baked into the plane, with a contrast floor (Mark::wetColourT).
// The through-liquid colour (MODE 2 / 3) of the last texel: along a glyph row the liquid behind is mostly one
// colour and neighbouring texels repeat, and throughLiquid with a contrast floor is two lumas and up to four
// divisions. Exact: same inputs, same outputs.
struct LiquidMemo {
  uint16_t bg = 0, c = 0, out = 0; uint32_t cu = 0; int cov = -1, covOut = 0;
  uint32_t recipT = 0;
  // m: the row's edge shade (one per memo), cU: the texel before it (256: c itself, unused)
  inline uint16_t get(uint16_t bg_, uint16_t c_, int &covT, int T, int C, bool baked, int m, uint32_t cU = 0) {
    if (bg_ == bg && c_ == c && covT == cov && cU == cu) { covT = covOut; return out; }
    bg = bg_; c = c_; cov = covT; cu = cU;
    if (baked && !recipT) recipT = Mark::recipOf(T);
    out = baked ? Mark::wetColourT(bg_, c_, covT, T, C, true, recipT, m, cU) : throughLiquid(bg_, c_, T, C, m, cU);
    covOut = covT; return out;
  }
};
// Profile (2026-10-29, LCD native, wide tubes, user preset; -DDIGIT_PROF and throwaway re-draw probes): the digit
// pass is ~90 % compute, not PSRAM — each run drawn a second time right away (everything cached) costs 85-89 % of the
// first draw, a whole glyph 92 % — at ~1.5-2 cycles an instruction. So fewer instructions per pixel: the scalar blend
// on byte lanes from EXP565 (no unpacking of either colour, the strip pixel read and written byte-swapped as it lies),
// the SIMD blend below on the LCD, the fractional taps in their own pass (gone with step 8's whole-px parallax),
// the per-row band / liquid facts once per row instead of once per glyph row (DigitRow). Hours tube, pinned: rear
// digits 12.7-13.2 -> 9.7-10.1 ms, run kernels 0.97 -> 0.65 us a pixel; digit stage cost 14.9 -> 7.7 ms of the render.
// Byte-identical (check_render_frames; the LCD SIMD path on the board, -DDIGIT_VERIFY).
// The blend of MODE 0 / 1 runs on the LCD build: the S3's 128-bit SIMD (PIE), 8 strip pixels a step. Per pixel the
// scalar part only finds the coverage T (0..256) and colour; the blend is blend565T's exactly, on 16-bit lanes:
// channels expanded as expand565, out = a + floor((d T + 128) / 256) with d = b - a, computed as
// floor(2 d T / 256) - floor(d T / 256) (ee.vmul.s16 = the product shifted right by SAR, floor; SAR = 8 throughout,
// field shifts are multiplies by powers of two). T = 0 rewrites a pixel bit for bit and T = 256 gives the colour, so
// a run is blended in whole 16-B blocks of its strip row with T = 0 around it (the core owns the row; a run whose
// blocks would leave the row takes the scalar loop). Semantics probed on the board (2026-10-29: vmul floors the
// shifted 32-bit product, keeps its low 16 bits); equal to the scalar path on every run (-DDIGIT_VERIFY).
// AMOLED builds keep the scalar path (check_render_frames proves it on the host).
#if DIGIT_PIE
// The broadcast constants pieBlend reads, in its order (one ee.vldbc.16 each: no spare q registers to keep them).
static const int16_t __attribute__((aligned(16))) PIE_K[24] = {
  0x00f8, 1, 8, 0x00f8,                                                        // red
  0x1f00, 8, 0x001f, 2048, 64, 0x00f8, 8192,                                   // blue
  0x0007, 8192, 128, (int16_t)0xe000, 1, 32, 0x07e0, 32, 4, 8, 0x001c, 16384, 8192 };   // green
// nb blocks of 8 strip pixels at d (16-B aligned, byte-swapped 565) blended toward colours C (565) by T (int16, 0..256).
// q0 strip, q1 colour, q2 T, q5 result, q3 q4 q6 q7 scratch.
TUBE_IRAM static void __attribute__((noinline)) pieBlend(uint16_t *d, const int16_t *T, const uint16_t *C, int nb) {
  const int16_t *k;
  asm volatile(
    "ssai 8\n"
    "1:\n"
    "mov %[k], %[k0]\n"
    "ee.vld.128.ip q0, %[d], 0\n"
    "ee.vld.128.ip q1, %[C], 16\n"
    "ee.vld.128.ip q2, %[T], 16\n"
    // red: strip r5 << 3 sits at bits 3-7 (byte-swapped), the colour's at 11-15
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 0x00f8
    "ee.andq q5, q0, q4\n"
    "ee.vldbc.16.ip q6, %[k], 2\n"   // 1
    "ee.vmul.u16 q7, q1, q6\n"       // c >> 8
    "ee.andq q7, q7, q4\n"
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 8
    "ee.vmul.s16 q6, q5, q4\n"       // >> 5
    "ee.orq q5, q5, q6\n"            // a = r8 behind
    "ee.vmul.s16 q6, q7, q4\n"
    "ee.orq q7, q7, q6\n"            // b = r8 of the mark
    "ee.vsubs.s16 q7, q7, q5\n"      // d
    "ee.vadds.s16 q6, q7, q7\n"
    "ee.vmul.s16 q6, q6, q2\n"       // floor(2 d T / 256)
    "ee.vmul.s16 q7, q7, q2\n"       // floor(d T / 256)
    "ee.vsubs.s16 q6, q6, q7\n"
    "ee.vadds.s16 q5, q5, q6\n"      // r8 out
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 0x00f8
    "ee.andq q5, q5, q4\n"           // r5 << 3: bits 3-7
    // blue: strip b5 at bits 8-12, the colour's at 0-4
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 0x1f00
    "ee.andq q6, q0, q4\n"
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 8
    "ee.vmul.s16 q6, q6, q4\n"       // b5 << 3
    "ee.vmul.s16 q7, q6, q4\n"       // b5 >> 2
    "ee.orq q6, q6, q7\n"            // a
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 0x001f
    "ee.andq q7, q1, q4\n"
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 2048
    "ee.vmul.s16 q3, q7, q4\n"       // b5 << 3
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 64
    "ee.vmul.s16 q7, q7, q4\n"       // b5 >> 2
    "ee.orq q7, q3, q7\n"            // b
    "ee.vsubs.s16 q7, q7, q6\n"
    "ee.vadds.s16 q3, q7, q7\n"
    "ee.vmul.s16 q3, q3, q2\n"
    "ee.vmul.s16 q7, q7, q2\n"
    "ee.vsubs.s16 q3, q3, q7\n"
    "ee.vadds.s16 q6, q6, q3\n"      // b8 out
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 0x00f8
    "ee.andq q6, q6, q4\n"
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 8192
    "ee.vmul.s16 q6, q6, q4\n"       // << 5: b5 at bits 8-12
    "ee.orq q5, q5, q6\n"
    // green: strip g[5:3] at bits 0-2, g[2:0] at 13-15; the colour's g6 at 5-10
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 0x0007
    "ee.andq q6, q0, q4\n"
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 8192
    "ee.vmul.s16 q7, q6, q4\n"       // << 5
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 128
    "ee.vmul.s16 q6, q6, q4\n"       // >> 1
    "ee.orq q6, q6, q7\n"
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 0xe000
    "ee.andq q7, q0, q4\n"
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 1
    "ee.vmul.u16 q7, q7, q4\n"       // >> 8 (unsigned)
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 32
    "ee.vmul.s16 q7, q7, q4\n"       // >> 3: g[2:0] << 2
    "ee.orq q6, q6, q7\n"            // a = g8 behind
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 0x07e0
    "ee.andq q7, q1, q4\n"
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 32
    "ee.vmul.s16 q7, q7, q4\n"       // g6 << 2
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 4
    "ee.vmul.s16 q3, q7, q4\n"       // g6 >> 4
    "ee.orq q7, q7, q3\n"            // b
    "ee.vsubs.s16 q7, q7, q6\n"
    "ee.vadds.s16 q3, q7, q7\n"
    "ee.vmul.s16 q3, q3, q2\n"
    "ee.vmul.s16 q7, q7, q2\n"
    "ee.vsubs.s16 q3, q3, q7\n"
    "ee.vadds.s16 q6, q6, q3\n"      // g8 out
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 8
    "ee.vmul.s16 q7, q6, q4\n"       // >> 5: g[5:3] at bits 0-2
    "ee.orq q5, q5, q7\n"
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 0x001c
    "ee.andq q6, q6, q4\n"
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 16384
    "ee.vmul.s16 q6, q6, q4\n"       // << 6
    "ee.vldbc.16.ip q4, %[k], 2\n"   // 8192
    "ee.vmul.u16 q6, q6, q4\n"       // << 5 (unsigned): g[2:0] at bits 13-15
    "ee.orq q5, q5, q6\n"
    "ee.vst.128.ip q5, %[d], 16\n"
    "addi %[nb], %[nb], -1\n"
    "bnez %[nb], 1b\n"
    : [d] "+r"(d), [T] "+r"(T), [C] "+r"(C), [nb] "+r"(nb), [k] "=&r"(k)
    : [k0] "r"(PIE_K)
    : "memory");
}
#if DIGIT_PIE
// Step 6: drawTube's soft ramp + folded glow (rampRowR / rampRowL, trace mode: blended over the residue) on the SIMD
// blend. The same alpha per pixel as the scalar loop, as T (a >= 1: 256, else (int)(a 256 + 0.5), what rowPxa's blend565
// takes) into the lanes of the whole 16-B blocks around the drawn columns; skipped columns and lanes outside keep T 0
// (pieBlend leaves them as they are). false (nothing written): the blocks would leave the strip [lo, hi) or the lanes.
#define RAMP_LANES 144
TUBE_IRAM static bool __attribute__((noinline)) rampPieR(uint16_t *row, int a0, int aEnd, float ex, float hw, float invW, float invGlow,
                                               bool glow, float glowStrength, float lightK, int x0, int solidLo, int solidHi,
                                               uint16_t fg, const uint16_t *lo, const uint16_t *hi) {
  const int xa = a0 > x0 ? a0 : x0, xb = aEnd + 1 < PANEL_W ? aEnd + 1 : PANEL_W;   // the columns the loop may draw
  if (xb <= xa) return true;
  uint16_t *const blk = (uint16_t *)((uintptr_t)(row + xa) & ~(uintptr_t)15);
  const int lead = (int)(row + xa - blk), nb = (lead + xb - xa + 7) >> 3;
  if (blk < lo || blk + 8 * nb > hi || 8 * nb > RAMP_LANES) return false;
  int16_t T[RAMP_LANES] __attribute__((aligned(16))); uint16_t C[RAMP_LANES] __attribute__((aligned(16)));
  for (int i = 0; i < 8 * nb; i++) { T[i] = 0; C[i] = fg; }
  int xl = xa;   // one past the last column reached
  for (int x = a0; x <= aEnd; x++) {
    float t = glow ? fmx(0, 1 - (x + 0.5f - ex) * invGlow) : 0;
    float a = fmn(1, clampf((ex + hw - x - 0.5f) * invW, 0, 1) + t * t * glowStrength * lightK);
    if (a <= 0) break;
    if (a >= 1 && x >= solidLo && x < solidHi) continue;
    const int Tx = a >= 1 ? 256 : (int)(a * 256 + 0.5f);
    if (Tx <= 0) break;   // the alpha never rises along the walk (see rampRowR): every pixel from here on stays as it is
    if (x >= x0 && x < PANEL_W) { T[lead + x - xa] = (int16_t)Tx; xl = x + 1; }
  }
  if (xl > xa) pieBlend(blk, T, C, (lead + xl - xa + 7) >> 3);
  return true;
}
TUBE_IRAM static bool __attribute__((noinline)) rampPieL(uint16_t *row, int xStart, int bEnd, float exL, float hw, float invW, float invGlow,
                                               bool glow, float glowStrength, float lightKL, int x0, int xi, int solidLo, int solidHi,
                                               uint16_t fg, const uint16_t *lo, const uint16_t *hi) {
  if (bEnd < x0) bEnd = x0;
  int xa = bEnd, xb = xStart + 1; if (xb > xi) xb = xi; if (xb > PANEL_W) xb = PANEL_W;   // drawn columns lie in [xa, xb)
  if (xb <= xa) return true;
  uint16_t *const blk = (uint16_t *)((uintptr_t)(row + xa) & ~(uintptr_t)15);
  const int lead = (int)(row + xa - blk), nb = (lead + xb - xa + 7) >> 3;
  if (blk < lo || blk + 8 * nb > hi || 8 * nb > RAMP_LANES) return false;
  int16_t T[RAMP_LANES] __attribute__((aligned(16))); uint16_t C[RAMP_LANES] __attribute__((aligned(16)));
  for (int i = 0; i < 8 * nb; i++) { T[i] = 0; C[i] = fg; }
  int xf = xb;   // the lowest column reached
  for (int x = xStart; x >= bEnd; x--) {
    float t = glow ? fmx(0, 1 - (exL - (x + 0.5f)) * invGlow) : 0;
    float a = fmn(1, clampf((x + 0.5f - exL + hw) * invW, 0, 1) + t * t * glowStrength * lightKL);
    if (a <= 0) break;
    const int Tx = a >= 1 ? 256 : (int)(a * 256 + 0.5f);
    if (Tx <= 0) break;   // as in rampPieR
    if (x < x0 || x >= xi || x >= PANEL_W) continue;
    if (a >= 1 && x >= solidLo && x < solidHi) continue;
    T[lead + x - xa] = (int16_t)Tx; xf = x;
  }
  if (xf < xb) {   // blocks from the one holding xf to the one holding xb - 1
    const int i0 = (lead + xf - xa) & ~7;
    pieBlend(blk + i0, T + i0, C + i0, ((lead + xb - xa + 7) >> 3) - (i0 >> 3));
  }
  return true;
}
#endif
#ifdef DIGIT_VERIFY
// -DDIGIT_VERIFY: every pieBlend checked against the scalar blend (render_digit_verify, printed by `f`).
static volatile uint32_t digitVerifyPx[2], digitVerifyBad[2];   // per core: both render at once
static inline void digitVerify(int px, int bad) { const int k = esp_cpu_get_core_id() & 1; digitVerifyPx[k] += px; digitVerifyBad[k] += bad; }
void render_digit_verify(uint32_t &px, uint32_t &bad) { px = digitVerifyPx[0] + digitVerifyPx[1]; bad = digitVerifyBad[0] + digitVerifyBad[1]; }
#endif
// A run's lanes for pieBlend: the whole 16-B blocks of its strip row around it, T = 0 outside the run. The lanes are the
// Tube's DigitScratch (never the stack).
struct PieRun {
  int16_t *T; uint16_t *C;
#ifdef DIGIT_VERIFY
  uint16_t *want;
#endif
  uint16_t *blk; int lead, nb;
  explicit PieRun(DigitScratch &ds) : T(ds.T), C(ds.C) {
#ifdef DIGIT_VERIFY
    want = ds.want;
#endif
  }
  // fb: the run's first strip pixel, column px0, n pixels. false: its blocks would leave the strip row (scalar path).
  static inline bool fits(const uint16_t *fb, int px0, int n) {
    const int lead = (int)(((uintptr_t)fb & 15) >> 1), nb = (lead + n + 7) >> 3;
    return px0 - lead >= 0 && px0 - lead + nb * 8 <= PANEL_W && nb * 8 <= PIE_LANES;
  }
  inline bool begin(uint16_t *fb, int px0, int n) {
    if (!fits(fb, px0, n)) return false;
    lead = (int)(((uintptr_t)fb & 15) >> 1); nb = (lead + n + 7) >> 3;
    blk = fb - lead;
    for (int i = 0; i < lead; i++) T[i] = 0;
    for (int i = lead + n; i < nb * 8; i++) T[i] = 0;
    return true;
  }
  inline void end() {
#ifdef DIGIT_VERIFY
    for (int i = 0; i < nb * 8; i++) {
      const int t = T[i];
      want[i] = t <= 0 ? blk[i] : t >= 256 ? __builtin_bswap16(C[i]) : blendLanesSw(lanesSw(blk[i]), lanes565(C[i]), t);
    }
#endif
    pieBlend(blk, T, C, nb);
#ifdef DIGIT_VERIFY
    int bad = 0; for (int i = 0; i < nb * 8; i++) bad += blk[i] != want[i];
    digitVerify(nb * 8, bad);
#endif
  }
};
#endif
// fb: the run's first strip pixel (column px0), n pixels from glyph texel a / c on. scaleT: MODE 0's coverage scale.
template <int MODE>
static void __attribute__((noinline)) spriteRunInt(uint16_t *fb, int px0, int n, const uint8_t *a, const uint16_t *c, int scaleT, int T, int C,
                                                   DigitScratch &ds) {
#if DIGIT_PIE
  if (MODE < 2) {
    PieRun r(ds);
    if (r.begin(fb, px0, n)) {
      int16_t *t = r.T + r.lead; uint16_t *cc = r.C + r.lead;
      for (int i = 0; i < n; i++) {
        int covT = LUT_alphaT16[a[i]];   // 0 for alpha 0
        if (MODE == 0) covT = covT * scaleT >> 8;
        t[i] = (int16_t)covT; cc[i] = c[i];
      }
      r.end();
      return;
    }
  }
#endif
  LiquidMemo memo;
  for (int i = 0; i < n; i++) {
    const int al = a[i]; if (!al) continue;
    int covT = LUT_alphaT16[al];
    if (MODE == 0) { covT = covT * scaleT >> 8; if (covT <= 0) continue; }
    if (MODE >= 2) {
      const uint16_t bg = __builtin_bswap16(fb[i]), col = memo.get(bg, c[i], covT, T, C, MODE == 3, 256);
      fb[i] = __builtin_bswap16(covT >= 256 ? col : blend565T(bg, col, covT));
    } else fb[i] = covT >= 256 ? __builtin_bswap16(c[i]) : blendLanesSw(lanesSw(fb[i]), lanes565(c[i]), covT);
  }
}
// The same on an edge-shaded row (its own copy: the plain one keeps its code): sl the row's tables (shadeLutOf), each
// texel colour darkened (sim markFn), m = 256 - its factor.
template <int MODE>
static void __attribute__((noinline)) spriteRunIntS(uint16_t *fb, int px0, int n, const uint8_t *a, const uint16_t *c, int scaleT, int T, int C,
                                                    DigitScratch &ds, const uint16_t *sl, int m, uint32_t body) {   // body: the row's unshaded body << 16
#if DIGIT_PIE
  if (MODE < 2) {
    PieRun r(ds);
    if (r.begin(fb, px0, n)) {
      int16_t *t = r.T + r.lead; uint16_t *cc = r.C + r.lead;
      for (int i = 0; i < n; i++) {
        int covT = LUT_alphaT16[a[i]];   // 0 for alpha 0
        if (MODE == 0) covT = covT * scaleT >> 8;
        t[i] = (int16_t)covT; cc[i] = shadeL(sl, c[i]);
      }
      r.end();
      return;
    }
  }
#endif
  LiquidMemo memo;
  for (int i = 0; i < n; i++) {
    const int al = a[i]; if (!al) continue;
    int covT = LUT_alphaT16[al];
    if (MODE == 0) { covT = covT * scaleT >> 8; if (covT <= 0) continue; }
    const uint16_t ci = shadeL(sl, c[i]);
    if (MODE >= 2) {
      const uint16_t bg = __builtin_bswap16(fb[i]), col = memo.get(bg, ci, covT, T, C, MODE == 3, m, c[i] | body);
      fb[i] = __builtin_bswap16(covT >= 256 ? col : blend565T(bg, col, covT));
    } else fb[i] = covT >= 256 ? __builtin_bswap16(ci) : blendLanesSw(lanesSw(fb[i]), lanes565(ci), covT);
  }
}

static inline int clampI(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
// Sub-pixel parallax (sprite digits): destination column cx samples taps (cx, cy), (cx-1, cy), (cx, cy-1),
// (cx-1, cy-1) of one plane (weights 1/65536, taps outside the glyph are 0): coverage and premultiplied colour
// (mix565, divide-free), as the generic path. The taps take their own pass over a run (the left taps' alphas and colours carried):
// each pixel's coverage and colour, then the blend (SIMD lanes, or a scalar second pass). In one loop the weights,
// carries, row pointers and the blend did not fit the register file and spilled every pixel.
// Zero rows stand in for rows outside the glyph (a glyph is at most 128 columns wide in the draw, see gw).
static const uint8_t ZERO_A[256] = {};
static const uint16_t ZERO_C[256] = {};
struct FracRun {
  const uint8_t *a0, *a1;    // alpha rows cy, cy - 1 at the run's first column (ZERO_A outside the glyph)
  const uint16_t *c0, *c1;   // their colours (ZERO_C outside the glyph)
  int nIn;                   // columns whose own taps lie in the glyph (cx < w); the rest (the overhang) read 0
  int p0, p1, q0, q1;        // the first column's left alphas and colours
  int w00, w10, w01, w11, scaleT, T, C;
  const uint16_t *sl; int m; uint32_t body;   // the row's edge shade (spriteRunIntS), null / 256 = none; its unshaded body << 16
  DigitScratch *ds;
#if DIGIT_PIE
  FracMemo *memo;
#endif
};
// The taps of one destination column: its coverage (0 = nothing) and, when covered, its colour. p0 / p1 / q0 / q1 carry
// the column's own taps to the next one as its left taps.
template <int MODE>
static inline __attribute__((always_inline)) int fracTap(int n0, int n1, uint32_t k0, uint32_t k1, int &p0, int &p1, int &q0, int &q1,
                                                          int w00, int w10, int w01, int w11, int scaleT, uint16_t &col) {
  const int a00 = n0 * w00, a10 = p0 * w10, a01 = n1 * w01, a11 = p1 * w11;
  const int al = (a00 + a10 + a01 + a11 + 32768) >> 16;
  int covT = al ? LUT_alphaT16[al] : 0;
  if (MODE == 0) covT = covT * scaleT >> 8;
  if (covT > 0) col = mix565(a00, a10, a01, a11, k0, (uint32_t)q0, k1, (uint32_t)q1, al);
  p0 = n0; p1 = n1; q0 = (int)k0; q1 = (int)k1;
  return covT;
}
#if DIGIT_PIE
static_assert(FRAC_MEMO_MAX == FRAC_RUN_MAX, "FracMemo holds one run part");
#endif
// Scalar: the taps into the scratch row (covT << 16 | colour), then the blend. AMOLED, and runs the SIMD path does not take.
template <int MODE, bool SH>   // SH: an edge-shaded row (f.sl, f.m), its own copy
static void __attribute__((noinline)) spriteRunFracScalar(uint16_t *fb, int n, const FracRun &f) {
  const uint8_t *a0 = f.a0, *a1 = f.a1; const uint16_t *c0 = f.c0, *c1 = f.c1;
  const int w00 = f.w00, w10 = f.w10, w01 = f.w01, w11 = f.w11, scaleT = f.scaleT;
  int p0 = f.p0, p1 = f.p1, q0 = f.q0, q1 = f.q1, nIn = f.nIn;
  uint32_t *const row = f.ds->row;   // covT << 16 | colour, 0 = nothing
  LiquidMemo memo;
  while (n > 0) {
    const int m = n < FRAC_RUN_MAX ? n : FRAC_RUN_MAX, mIn = nIn < m ? nIn : m;
    uint32_t *o = row;
    for (int i = 0; i < mIn; i++) {
      uint16_t col = 0; const int covT = fracTap<MODE>(a0[i], a1[i], c0[i], c1[i], p0, p1, q0, q1, w00, w10, w01, w11, scaleT, col);
      *o++ = covT > 0 ? (uint32_t)covT << 16 | col : 0;
    }
    for (int i = mIn; i < m; i++) {
      uint16_t col = 0; const int covT = fracTap<MODE>(0, 0, 0, 0, p0, p1, q0, q1, w00, w10, w01, w11, scaleT, col);
      *o++ = covT > 0 ? (uint32_t)covT << 16 | col : 0;
    }
    for (int i = 0; i < m; i++) {
      const uint32_t v = row[i]; if (!v) continue;
      const int covT = (int)(v >> 16); const uint16_t col = (uint16_t)(v & 0xffff);
      const uint16_t cs = SH ? shadeL(f.sl, col) : col;
      if (MODE >= 2) {
        int cT = covT; const uint16_t bg = __builtin_bswap16(fb[i]), cc = memo.get(bg, cs, cT, f.T, f.C, MODE == 3, SH ? f.m : 256, col | f.body);
        fb[i] = __builtin_bswap16(cT >= 256 ? cc : blend565T(bg, cc, cT));
      } else fb[i] = covT >= 256 ? __builtin_bswap16(cs) : blendLanesSw(lanesSw(fb[i]), lanes565(cs), covT);
    }
    fb += m; a0 += m; a1 += m; c0 += m; c1 += m; n -= m; nIn -= mIn;
  }
}
#if DIGIT_PIE
// SIMD (MODE 0 / 1, one part): the taps straight into the lanes; a run repeating the last one's source row and
// columns (FracMemo) takes its lanes from there and only blends. Memo hits: ~1/3 of the hours wet rows under the user
// preset's bottomLens; hours run kernels 7.2 -> 6.4 ms (2026-10-29, same boot, memo off / on).
template <int MODE>
static void __attribute__((noinline)) spriteRunFracPie(uint16_t *fb, int px0, int n, const FracRun &f) {
  const uint8_t *a0 = f.a0, *a1 = f.a1; const uint16_t *c0 = f.c0, *c1 = f.c1;
  const int w00 = f.w00, w10 = f.w10, w01 = f.w01, w11 = f.w11, scaleT = f.scaleT, nIn = f.nIn;
  int p0 = f.p0, p1 = f.p1, q0 = f.q0, q1 = f.q1;
  PieRun r(*f.ds); r.begin(fb, px0, n);   // fits: checked by spriteRunFrac
  FracMemo *mm = f.memo;
  if (mm && mm->valid && mm->a0 == a0 && mm->a1 == a1 && mm->cq == c0 && mm->m == n && mm->nIn == nIn && mm->p0 == p0 && mm->p1 == p1
      && mm->q0 == q0 && mm->q1 == q1 && mm->scaleT == scaleT && mm->mode == MODE && mm->w00 == w00 && mm->w10 == w10 && mm->w01 == w01 && mm->w11 == w11) {
    memcpy(r.T + r.lead, mm->T, n * sizeof(int16_t)); memcpy(r.C + r.lead, mm->C, n * sizeof(uint16_t));
#ifdef DIGIT_VERIFY
    { int bad = 0;   // the taps again: the memo must equal them
      for (int i = 0; i < n; i++) {
        uint16_t col = 0;
        const int covT = fracTap<MODE>(i < nIn ? a0[i] : 0, i < nIn ? a1[i] : 0, i < nIn ? c0[i] : 0, i < nIn ? c1[i] : 0, p0, p1, q0, q1,
                                       w00, w10, w01, w11, scaleT, col);
        const int want = covT > 0 ? covT : 0;
        bad += r.T[r.lead + i] != want || (want && r.C[r.lead + i] != col);
      }
      digitVerify(n, bad); }
#endif
  } else {
    if (mm) { mm->a0 = a0; mm->a1 = a1; mm->cq = c0; mm->m = n; mm->nIn = nIn; mm->p0 = p0; mm->p1 = p1; mm->q0 = q0; mm->q1 = q1;
              mm->scaleT = scaleT; mm->mode = MODE; mm->w00 = w00; mm->w10 = w10; mm->w01 = w01; mm->w11 = w11; }
    int16_t *t = r.T + r.lead; uint16_t *cc = r.C + r.lead;
    for (int i = 0; i < nIn; i++) {
      uint16_t col = 0; const int covT = fracTap<MODE>(a0[i], a1[i], c0[i], c1[i], p0, p1, q0, q1, w00, w10, w01, w11, scaleT, col);
      t[i] = (int16_t)(covT > 0 ? covT : 0); if (covT > 0) cc[i] = col;
    }
    for (int i = nIn; i < n; i++) {
      uint16_t col = 0; const int covT = fracTap<MODE>(0, 0, 0, 0, p0, p1, q0, q1, w00, w10, w01, w11, scaleT, col);
      t[i] = (int16_t)(covT > 0 ? covT : 0); if (covT > 0) cc[i] = col;
    }
    if (mm) { memcpy(mm->T, r.T + r.lead, n * sizeof(int16_t)); memcpy(mm->C, r.C + r.lead, n * sizeof(uint16_t)); mm->valid = true; }
  }
  if (f.sl) {   // edge shade: the tap colours darkened after the memo (it keeps them as drawn unshaded)
    const int16_t *t = r.T + r.lead; uint16_t *cc = r.C + r.lead;
    for (int i = 0; i < n; i++) if (t[i] > 0) cc[i] = shadeL(f.sl, cc[i]);
  }
  r.end();
}
#endif
// fb: the run's first strip pixel (column px0), n pixels. The scalar row and the SIMD lanes are the Tube's scratch.
template <int MODE>
static inline void spriteRunFrac(uint16_t *fb, int px0, int n, const FracRun &f) {
#if DIGIT_PIE
  if (MODE < 2 && n <= FRAC_RUN_MAX && PieRun::fits(fb, px0, n)) { spriteRunFracPie<MODE>(fb, px0, n, f); return; }
#endif
  if (f.sl) spriteRunFracScalar<MODE, true>(fb, n, f); else spriteRunFracScalar<MODE, false>(fb, n, f);
}
// One glyph row of one copy (dry or wet, each at its parallax): panel columns [px0, px1) map to glyph
// columns from cx0; cut into runs and blit. run / plain inline into copies (one call per glyph row); seg is one
// function for every mode (its four templated copies inlined three times made copies ~17 KB, more than the 16 KB
// instruction cache).
struct SpriteRow {
  const Tube &t; const Mark &mark; const ScaledGlyph &g; int y, ry;
  uint16_t *fb;          // strip row y
  const DigitRow *dr;    // this row's liquid interval
  int liqMode, Tuse;
  int xD, xW, dA0, dA1, dB0, dB1, w0, w1;   // the glyph's copies at their whole-px parallax (planSpriteGlyph)
  // A copy's tap weights (1/65536: w00 own tap, w10 left, w01 above, w11 above-left; frac false: the one tap).
  struct Taps { int w00, w10, w01, w11; bool frac; } tD, tW;
  void __attribute__((noinline)) copies(bool dry, int cyD, bool wet, int cy) const {
    if (dry) {
      if (dA1 > dA0) run(xD + dA0, xD + dA1, dA0, cyD, tD);
      if (dB1 > dB0) run(xD + dB0, xD + dB1, dB0, cyD, tD);
    }
    if (wet) run(xW + w0, xW + w1, w0, cy, tW);
  }
  inline __attribute__((always_inline)) void run(int px0, int px1, int cx0, int cy, const Taps &tp) const {
    if (px0 < 0) { cx0 += -px0; px0 = 0; }
    if (px1 > PANEL_W) px1 = PANEL_W;
    if (px0 < px1) plain(px0, px1, cx0, cy, tp);
  }
  inline __attribute__((always_inline)) void plain(int px0, int px1, int cx0, int cy, const Taps &tp) const {
    if (mark.onTop) { seg(0, px0, px1, cx0, cy, false, 256, tp); return; }
    const int dT = t.pal.dryT[ry], Li = dr->Li, Hi = dr->Hi;
    if (Hi <= Li || px1 <= Li || px0 >= Hi) { seg(0, px0, px1, cx0, cy, false, dT, tp); return; }
    if (px0 < Li) { seg(0, px0, Li, cx0, cy, false, dT, tp); cx0 += Li - px0; px0 = Li; }
    const int e = Hi < px1 ? Hi : px1;
    seg(liqMode, px0, e, cx0, cy, true, 256, tp);
    cx0 += e - px0; px0 = e;
    if (px0 < px1) seg(0, px0, px1, cx0, cy, false, dT, tp);
  }
  // A run on one plane (L: behind liquid) and compositor mode, clipped to the glyph row's covered columns.
  void __attribute__((noinline)) seg(int mode, int px0, int px1, int cx0, int cy, bool L, int scaleT, const Taps &tp) const {
    if (px0 >= px1) return;
    const uint8_t *aP = L ? g.aw : g.a; const uint16_t *cP = L ? g.cw : g.c;
    const bool frac = tp.frac;
    if (const uint8_t *sp = g.span[L ? 1 : 0]) {   // clip to the columns that have coverage
      int s0 = 0, s1 = 0;
      if (!frac) { s0 = sp[cy * 2]; s1 = sp[cy * 2 + 1]; }
      else {   // destination cx draws taps cx and cx - 1 of rows cy and cy - 1: the union of their spans, one wider
        s0 = 1 << 30; s1 = 0;
        if (cy < g.h && sp[cy * 2 + 1] > sp[cy * 2]) { s0 = sp[cy * 2]; s1 = sp[cy * 2 + 1] + 1; }
        if (cy > 0 && sp[cy * 2 - 1] > sp[cy * 2 - 2]) { if (sp[cy * 2 - 2] < s0) s0 = sp[cy * 2 - 2]; if (sp[cy * 2 - 1] + 1 > s1) s1 = sp[cy * 2 - 1] + 1; }
      }
      if (s1 <= s0) return;
      const int lo = px0 + (s0 - cx0), hi = px0 + (s1 - cx0);
      if (lo > px0) { cx0 += lo - px0; px0 = lo; }
      if (hi < px1) px1 = hi;
      if (px0 >= px1) return;
    }
#ifdef DIGIT_PROF
    t.prof[(frac ? 4 : 2) + (mode ? 1 : 0)] += px1 - px0; t.prof[7]++;
#endif
#ifdef DIGIT_PROF
    const uint32_t c0 = esp_cpu_get_cycle_count();
#endif
    uint16_t *const d = fb + px0; const int n = px1 - px0;
    const int sT = mark.shade ? mark.shade[ry] : 0; const uint16_t *const sl = shadeLutOf(sT); const int sm = 256 - sT;   // edge shade
    if (!frac) {
      const uint8_t *a = aP + cy * g.w + cx0; const uint16_t *c = cP + cy * g.w + cx0;
      switch (mode) {
        case 0: if (sl) spriteRunIntS<0>(d, px0, n, a, c, scaleT, Tuse, mark.Cin, *t.scratch, sl, sm, (uint32_t)t.pal.rows[ry] << 16); else spriteRunInt<0>(d, px0, n, a, c, scaleT, Tuse, mark.Cin, *t.scratch); break;
        case 1: if (sl) spriteRunIntS<1>(d, px0, n, a, c, scaleT, Tuse, mark.Cin, *t.scratch, sl, sm, (uint32_t)t.pal.rows[ry] << 16); else spriteRunInt<1>(d, px0, n, a, c, scaleT, Tuse, mark.Cin, *t.scratch); break;
        case 2: if (sl) spriteRunIntS<2>(d, px0, n, a, c, scaleT, Tuse, mark.Cin, *t.scratch, sl, sm, (uint32_t)t.pal.rows[ry] << 16); else spriteRunInt<2>(d, px0, n, a, c, scaleT, Tuse, mark.Cin, *t.scratch); break;
        default: if (sl) spriteRunIntS<3>(d, px0, n, a, c, scaleT, Tuse, mark.Cin, *t.scratch, sl, sm, (uint32_t)t.pal.rows[ry] << 16); else spriteRunInt<3>(d, px0, n, a, c, scaleT, Tuse, mark.Cin, *t.scratch); break;
      }
    } else {
      const bool r0 = cy >= 0 && cy < g.h, r1 = cy >= 1 && cy - 1 < g.h;
      const int wz = r0 || r1 ? g.w : 256;   // zero rows: any column reads 0
      FracRun f;
      f.a0 = (r0 ? aP + cy * g.w : ZERO_A) + cx0; f.a1 = (r1 ? aP + (cy - 1) * g.w : ZERO_A) + cx0;
      f.c0 = (r0 ? cP + cy * g.w : ZERO_C) + cx0; f.c1 = (r1 ? cP + (cy - 1) * g.w : ZERO_C) + cx0;
      f.nIn = clampI(wz - cx0, 0, n);
      const bool left = cx0 >= 1 && cx0 - 1 < wz;
      f.p0 = left ? f.a0[-1] : 0; f.p1 = left ? f.a1[-1] : 0; f.q0 = left ? f.c0[-1] : 0; f.q1 = left ? f.c1[-1] : 0;
      f.w00 = tp.w00; f.w10 = tp.w10; f.w01 = tp.w01; f.w11 = tp.w11; f.scaleT = scaleT; f.T = Tuse; f.C = mark.Cin; f.sl = sl; f.m = sm; f.body = (uint32_t)t.pal.rows[ry] << 16; f.ds = t.scratch;
#if DIGIT_PIE
      f.memo = t.fracMemo;
#endif
      switch (mode) {
        case 0: spriteRunFrac<0>(d, px0, n, f); break;
        case 1: spriteRunFrac<1>(d, px0, n, f); break;
        case 2: spriteRunFrac<2>(d, px0, n, f); break;
        default: spriteRunFrac<3>(d, px0, n, f); break;
      }
    }
#ifdef DIGIT_PROF
    t.profCyc[0] += esp_cpu_get_cycle_count() - c0;
#endif
  }
};

// One row's facts (DigitRow, all but depth) for a mark layer.
TICK_IRAM static void __attribute__((noinline)) markRowFacts(DigitRow &r, int ry, const Mark &mark) {
  const BandInfo *band = mark.onTop ? nullptr : mark.edges.band;
  r.Li = r.Hi = 0;
  if (!mark.onTop) { r.Li = (int)fceil(mark.edges.lo[ry]); r.Hi = (int)fceil(mark.edges.hi[ry]); }
  r.nb = 0;
  if (!band) return;
  // Where bandMark can return true on this row: per side with a stroke, its footprint in the render
  // frame is -hw - 0.5 < tt < w + 0.5 (see bandMark); widened by a pixel each way and mirrored back.
  for (int side = 0; side < 2; side++) {
    const float wEff = band->w[side][ry], xm = band->xm[side][ry], hw = band->hw;
    float lo, hi;
    if (wEff > 0) { lo = side == 0 ? xm - hw - 1 : xm - wEff - 1; hi = side == 0 ? xm + wEff : xm + hw; }
    else if (band->noseK > 0 && band->fill[side][ry] < 0) {   // model C: a convex nose (tw < 0), t in [tw, -hw] (bandMark)
      const float tw = band->fill[side][ry];
      lo = side == 0 ? xm + tw - 1 : xm + hw - 1; hi = side == 0 ? xm - hw : xm - tw;
    } else continue;
    int r0 = (int)ffloor(lo) - 1, r1 = (int)fceil(hi) + 1;
    if (band->mirror) { const int t0 = band->L - 1 - r1, t1 = band->L - 1 - r0; r0 = t0; r1 = t1; }
    r.b0[r.nb] = r0; r.b1[r.nb] = r1 + 1; r.nb++;
  }
  if (r.nb == 2 && r.b0[1] < r.b0[0]) { int t0 = r.b0[0], t1 = r.b1[0]; r.b0[0] = r.b0[1]; r.b1[0] = r.b1[1]; r.b0[1] = t0; r.b1[1] = t1; }
  if (r.nb == 2 && r.b0[1] < r.b1[0]) { if (r.b1[1] > r.b1[0]) r.b1[0] = r.b1[1]; r.nb = 1; }   // overlapping: one footprint
}
// The row facts every glyph of a sprite layer shares (DigitRow), for the rows spriteGlyphRows visits in [r0, r1).
void Tube::spriteRowFacts(int y0, const Labels &lb, const Mark &mark, int r0, int r1) const {
  int a0 = lb.dryRy0 < lb.ry0 ? lb.dryRy0 : lb.ry0, a1 = lb.dryRy1 > lb.ry1 ? lb.dryRy1 : lb.ry1;
  if (a0 < r0) a0 = r0; if (a1 > r1 - 1) a1 = r1 - 1;
  for (int ry = a0; ry <= a1; ry++) {
    const int y = y0 + ry;
    if (y < baseY || y >= baseY + H) continue;
    markRowFacts(digitRows[ry], ry, mark);
  }
}
// The plan of one sprite glyph (its column set-up): false = the glyph draws nothing.
// Column ranges of the two copies from the wet shares (generic path: dcol / wcol): the dry copy on the columns before
// the first and after the last one with any liquid, the wet copy on the columns that are liquid on every row (an
// interval: the rows' intervals intersected). Every other column is under a meniscus and takes drawRampColumn (a share-0
// column between two meniscus ones included: there it draws what the dry copy would). A column shows one image.
static bool planSpriteGlyph(const ScaledGlyph &g, int x, int y0, int yTop, const Labels &lb, const Warp &warp, GlyphPlan &gp) {
  if (lb.vertical) x -= g.w - lb.bh;   // the baked shadow margin lies below the body as read: left of it on the panel
  const int gw = g.w > 128 ? 128 : g.w;
  planTaps(lb, gp);
  // copy columns c at panel x + i + c (each copy at its whole-px parallax), one more for a fractional overhang
  const int xD = x + gp.ixD, xW = x + gp.ixW, gwD = gw + (gp.wxD ? 1 : 0), gwW = gw + (gp.wxW ? 1 : 0);
  int dA0 = 0, dA1 = 0, dB0 = gwD, dB1 = gwD, w0 = 0, w1 = gwW;
  if (!warp.all()) {
    while (dA1 < gwD && warp(xD + dA1) == 0) dA1++;
    if (dA1 < gwD) while (warp(xD + dB0 - 1) == 0) dB0--;   // stops at dA1, whose share is > 0
    int a = w0; while (a < w1 && warp(xW + a) != 256) a++;
    int b = a; while (b < w1 && warp(xW + b) == 256) b++;
    w0 = a; w1 = b;
  }
  // under a meniscus: every column that neither copy draws (shares strictly between, or 0 between two such columns)
  const int xr0 = x + (gp.ixD < gp.ixW ? gp.ixD : gp.ixW) - warp.offMax, xr1 = x + gw + (gp.ixD > gp.ixW ? gp.ixD : gp.ixW) + warp.offMax;   // (widened by the lid's offsets)
  auto ramp = [&](int xd, int k) { return k != 256 && (k != 0 || (xd - xD >= dA1 && xd - xD < dB0)); };
  gp.rampLo = 1; gp.rampHi = 0; gp.rampR0 = (int16_t)lb.H; gp.rampR1 = -1;
  if (!warp.all()) for (int xd = xr0; xd <= xr1; xd++) {
    const int k = warp(xd);
    if (!ramp(xd, k)) continue;
    if (gp.rampLo > gp.rampHi) gp.rampLo = (int16_t)xd;
    gp.rampHi = (int16_t)xd;
    rampColumnRows(g.w, g.h, x, xd, k, y0, yTop, lb, false, gp.rampR0, gp.rampR1, warp.offAt(xd, k));
  }
  const bool anyRamp = gp.rampLo <= gp.rampHi;
  const bool anyDry = dA1 > dA0 || dB1 > dB0, anyWet = w1 > w0;
  if (!anyDry && !anyWet && !anyRamp) return false;
  gp.g = &g; gp.pass = 0; gp.d = 0; gp.anyDry = anyDry; gp.anyWet = anyWet; gp.x = (int16_t)x; gp.yTop = (int16_t)yTop;
  gp.dA0 = (int16_t)dA0; gp.dA1 = (int16_t)dA1; gp.dB0 = (int16_t)dB0; gp.dB1 = (int16_t)dB1; gp.w0 = (int16_t)w0; gp.w1 = (int16_t)w1;
  return true;
}
// A planned sprite glyph over tube rows [r0, r1): its copies' glyph rows, then its meniscus columns.
void Tube::spriteGlyphRows(const GlyphPlan &gp, int y0, const Labels &lb, const Warp &warp, const Mark &mark, int r0, int r1) const {
  const ScaledGlyph &g = *gp.g;
  const int x = gp.x, yTop = gp.yTop, sourceTop = yTop - y0;
  const bool anyDry = gp.anyDry, anyWet = gp.anyWet;
  auto taps = [](int wx1, int wy1) {
    const int wx0 = 256 - wx1, wy0 = 256 - wy1;
    return SpriteRow::Taps{wx0 * wy0, wx1 * wy0, wx0 * wy1, wx1 * wy1, wx1 != 0 || wy1 != 0};
  };
  SpriteRow r{*this, mark, g, 0, 0, nullptr, nullptr, !mark.bakedT ? 2 : mark.Cin <= 0 ? 1 : 3, mark.T, x + gp.ixD, x + gp.ixW,
              gp.dA0, gp.dA1, gp.dB0, gp.dB1, gp.w0, gp.w1, taps(gp.wxD, gp.wyD), taps(gp.wxW, gp.wyW)};
  int a0 = lb.dryRy0 < lb.ry0 ? lb.dryRy0 : lb.ry0, a1 = lb.dryRy1 > lb.ry1 ? lb.dryRy1 : lb.ry1;
  if (a0 < r0) a0 = r0; if (a1 > r1 - 1) a1 = r1 - 1;
  for (int ry = a0; ry <= a1; ry++) {
    const int y = y0 + ry;
    if (y < baseY || y >= baseY + H) continue;
#ifdef DIGIT_PROF
    prof[1]++;
#endif
    const int cyD = lb.drySourceRows[ry] - sourceTop - gp.iyD, cy = lb.sourceRows[ry] - sourceTop - gp.iyW;
    const bool dry = anyDry && ry >= lb.dryRy0 && ry <= lb.dryRy1 && cyD >= 0 && (cyD < g.h || (cyD == g.h && gp.wyD));
    const bool wet = anyWet && ry >= lb.ry0 && ry <= lb.ry1 && cy >= 0 && (cy < g.h || (cy == g.h && gp.wyW));
    if (!dry && !wet) continue;
    r.y = y; r.ry = ry; r.fb = FB + (y - baseY) * PANEL_W; r.dr = digitRows + ry;
    TCLIP(r.fb, PANEL_W);
    r.copies(dry, cyD, wet, cy);
  }
  const int ra = r0 > gp.rampR0 ? r0 : gp.rampR0, rb = r1 < gp.rampR1 + 1 ? r1 : gp.rampR1 + 1;
  if (ra >= rb) return;
  const int dA1 = gp.dA1, dB0 = gp.dB0, xD = x + gp.ixD;
  auto ramp = [&](int xd, int k) { return k != 256 && (k != 0 || (xd - xD >= dA1 && xd - xD < dB0)); };
  const SpriteSampler ss(g);
#ifdef DIGIT_PROF
  const uint32_t c0 = esp_cpu_get_cycle_count();
#endif
  for (int xd = gp.rampLo; xd <= gp.rampHi; xd++) { const int k = warp(xd); if (ramp(xd, k)) drawRampColumn(ss, x, xd, k, y0, yTop, lb, mark, false, ra, rb, warp.offAt(xd, k)); }
#ifdef DIGIT_PROF
  profCyc[2] += esp_cpu_get_cycle_count() - c0;
#endif
}

// ---------------------------------------------------------------------------------------------
// ticks: one call per tick row
// ---------------------------------------------------------------------------------------------
// Profile (2026-10-29, LCD native, wide tubes, user preset; -DTICK_PROF): ~3.8 ms a tube for ~320 tick rows (~1,600
// px), compute-bound (a row drawn again at once: 93 % of its first draw) plus one PSRAM line fill a row (~1.3 us).
// Through Mark::operator() a pixel was ~575 cycles: the out-of-line operator, bandMark's footprint test on every pixel
// while the surface band is on, wetColourT -> throughLiquid (two lumas), the emboss, blend565T. Hours, pinned, now
// ~1.5 ms: line fills, the row facts, memo fills. The kernels sit in IRAM on the LCD (TICK_IRAM): from flash, behind
// the 16 KB instruction cache both render cores share, the same rows took ~1.7x as long. Here a plot / plotF row is one call. A row wholly
// behind liquid or wholly not, clear of the band footprints and of the strip's ends (nearly all of them), writes per
// pixel what TickMemo holds for the pixel behind: along a row the pixel behind is the liquid's (or the back's) row
// colour, so after the first pixel each one is a load, a compare and a store. Other rows go pixel by pixel (tickPx),
// band-footprint pixels through Mark::operator(). A pixel's ops read and write only that pixel, so pixels may go in any
// order, the two ops of one pixel (plotF's edge columns: emboss, then body) in theirs. Byte-identical (check_render_frames).
// a tick colour and its emboss highlight / shadow; m: its row's edge shade (256 = none), u: the colour before it | the row's
// unshaded body << 16 (throughLiquidM); k: minor 0 / major 1
struct TickInk { uint16_t c, hi, lo; int16_t m = 256; uint32_t u = 0; uint8_t k = 0; };
struct TickRows {
  const Mark &mark; uint16_t *fb; DigitRow *rows; const uint16_t *dryT, *wetT;   // fb: strip row of tick row 0; wetT: Mark::wetT
  int y0, H, T, C, embT; float emb; bool rear, emboss;   // emb: tickEmboss clamped (plotF's edge-column shares)
  bool generic;   // every pixel through Mark::operator() (no row facts: render_init failed, or a baked mark)
  bool depth;     // rows[].depth holds the lens depth of every row (else computed per base row)
  int r0 = 0, r1 = 0;   // the tube rows this call draws (step 9: a band, or 0, H)
  const TickInk (*inkRow)[2] = nullptr;   // edge shade: per row the inks darkened (MarkPlan::inkRow), null = none
#ifdef TICK_PROF
  uint32_t *prof;
#endif
};
// One tick op over the pixel behind bg (565) of a known kind: Mark::operator()'s colour and coverage (w: bg's colour
// through the liquid, when wet; dT: the row's fade for that kind, pal.dryT behind air, wetT behind the contents). blend565T gives bg for a coverage <= 0, where Mark::operator() writes nothing.
static inline uint16_t tickOp(const TickRows &k, const TickInk &ink, bool wet, int dT, uint16_t bg, uint16_t w, int covT, int rel) {
  uint16_t col; int cv = covT;
  if (wet) { col = rel > 0 ? embossHiM(w, ink.m) : rel < 0 ? embossLo(w) : w; if (rel) cv = cv * k.T >> 8; cv = cv * dT >> 8; }   // rear relief fades with the liquid's opacity
  else { col = rel > 0 ? ink.hi : rel < 0 ? ink.lo : ink.c; if (k.rear) cv = cv * dT >> 8; }        // rear marks vanish behind the wall band
  return blend565T(bg, col, cv);
}
// Column class i of a row (TickMemo::o) over the pixel behind bg: its ops in their order (w0: bg through the liquid).
static uint16_t tickColumn(const TickRows &k, const TickInk &ink, bool wet, int dT, uint16_t bg, uint16_t w0, int i, int fT, int eA, int eF) {
  auto wc = [&](uint16_t b) { return wet ? throughLiquid(b, ink.c, k.T, k.C, ink.m, ink.u) : (uint16_t)0; };
  switch (i) {
    case 0: return tickOp(k, ink, wet, dT, bg, w0, eA, 1);
    case 1:
      if (!fT) return tickOp(k, ink, wet, dT, bg, w0, 256, 0);
      if (k.emboss) { const uint16_t b = tickOp(k, ink, wet, dT, bg, w0, eF, 1); return tickOp(k, ink, wet, dT, b, wc(b), 256 - fT, 0); }
      return tickOp(k, ink, wet, dT, bg, w0, 256 - fT, 0);
    case 2: return tickOp(k, ink, wet, dT, bg, w0, 256, 0);
    case 3:
      if (!fT) return tickOp(k, ink, wet, dT, bg, w0, eA, -1);
      if (k.emboss) { const uint16_t b = tickOp(k, ink, wet, dT, bg, w0, eA, -1); return tickOp(k, ink, wet, dT, b, wc(b), fT, 0); }
      return tickOp(k, ink, wet, dT, bg, w0, fT, 0);
    default: return tickOp(k, ink, wet, dT, bg, w0, eF, -1);
  }
}
// The memo for the pixel behind raw: every column class the row has (plot: no x + w + 1; without emboss no x - 1).
TICK_IRAM static void __attribute__((noinline)) tickMemoFill(const TickRows &k, const TickInk &ink, TickMemo &m, bool wet, int dT, uint16_t raw,
                                                             int fT, int eA, int eF) {
  const uint16_t bg = __builtin_bswap16(raw), w0 = wet ? throughLiquid(bg, ink.c, k.T, k.C, ink.m, ink.u) : 0;
  m.raw = raw; m.c = (uint16_t)ink.u; m.fT = (int16_t)fT;   // (u: the colour before the edge shade; = c on unshaded rows)
  for (int i = 0; i < 5; i++)
    m.o[i] = (i == 0 && !k.emboss) || (i == 4 && (!fT || !k.emboss)) ? 0 : __builtin_bswap16(tickColumn(k, ink, wet, dT, bg, w0, i, fT, eA, eF));
}
// A pixel of a memo row that shows another pixel behind than the memo's (strip layout in and out).
static uint16_t __attribute__((noinline)) tickColumnRaw(const TickRows &k, const TickInk &ink, bool wet, int dT, uint16_t raw, int i, int fT, int eA, int eF) {
  const uint16_t bg = __builtin_bswap16(raw);
  return __builtin_bswap16(tickColumn(k, ink, wet, dT, bg, wet ? throughLiquid(bg, ink.c, k.T, k.C, ink.m, ink.u) : 0, i, fT, eA, eF));
}
// One op of a row that straddles the liquid's edge, a band footprint or the strip's ends: Mark::operator() given the
// row's facts.
// ink: the row's (edge-shaded), cU: the tick's own colour for Mark::operator() (which shades it itself).
TICK_IRAM static void __attribute__((noinline)) tickPx(const TickRows &k, const TickInk &ink, uint16_t cU, const DigitRow &r, int dT, int wT, uint16_t *row,
                                              int y, int px, int covT, int rel) {
  if (r.nb && ((px >= r.b0[0] && px < r.b1[0]) || (r.nb > 1 && px >= r.b0[1] && px < r.b1[1]))) { k.mark(px, y, cU, covT, rel); return; }
  if ((unsigned)px >= (unsigned)PANEL_W) return;
  uint16_t *const d = row + px;
  const uint16_t bg = __builtin_bswap16(*d);
  uint16_t col; int cv = covT;
  if (k.rear && px >= r.Li && px < r.Hi) {
    col = throughLiquid(bg, ink.c, k.T, k.C, ink.m, ink.u);
    if (rel) { col = rel > 0 ? embossHiM(col, ink.m) : embossLo(col); cv = cv * k.T >> 8; }   // rear relief fades with the liquid's opacity
    cv = cv * wT >> 8;   // past the contents' edge the row is the empty tube's wall
  } else {
    if (k.rear) cv = cv * dT >> 8;   // rear marks vanish behind the wall band
    col = rel > 0 ? ink.hi : rel < 0 ? ink.lo : ink.c;
  }
  if (cv <= 0) return;   // on top Mark::operator() writes the pixel back unchanged
  *d = __builtin_bswap16(cv >= 256 ? col : blend565T(bg, col, cv));
}
// One plot (fT 0: columns x .. x + w - 1, emboss eA at x - 1 / x + w) or plotF row (edge columns x / x + w at
// 256 - fT / fT, emboss eA at x - 1 / x + w and eF at x / x + w + 1) of tick row ry (0 <= ry < H, checked by the caller).
TICK_IRAM static void __attribute__((noinline)) tickRow(const TickRows &k, const TickInk &inkU, int ry, int x, int w, int fT, int eA, int eF) {
  const int y = k.y0 + ry;
  const uint16_t cU = inkU.c;   // Mark::operator() takes the tick's own colour (it shades it itself)
  // the direct paths: the row's colours, edge-shaded (sim markFn: the colour, then its emboss)
  const TickInk &ink = k.inkRow && k.mark.shade[ry] ? k.inkRow[ry][inkU.k] : inkU;
  const bool emb = k.emboss;
  if (k.generic) {
    const uint16_t c = cU;
    if (!fT) {
      if (emb) { k.mark(x - 1, y, c, eA, 1); k.mark(x + w, y, c, eA, -1); }
      for (int i = 0; i < w; i++) k.mark(x + i, y, c);
      return;
    }
    if (emb) { k.mark(x - 1, y, c, eA, 1); k.mark(x, y, c, eF, 1); k.mark(x + w, y, c, eA, -1); k.mark(x + w + 1, y, c, eF, -1); }
    k.mark(x, y, c, 256 - fT);
    for (int i = 1; i < w; i++) k.mark(x + i, y, c);
    k.mark(x + w, y, c, fT);
    return;
  }
  uint16_t *const row = k.fb + ry * PANEL_W;
  TCLIP(row, PANEL_W);
  DigitRow &r = k.rows[ry];
  const int dT = k.rear ? k.dryT[ry] : 256, wT = k.rear ? k.wetT[ry] : 256;
  if (dT <= 0 && wT <= 0) return;   // a rear tick row past the contents' edge: no pixel of it writes, wet or dry
  const int xa = emb ? x - 1 : x, xb = x + w - 1 + (fT ? 1 : 0) + (emb ? 1 : 0);   // the row's pixels, inclusive
  int kind = -1;   // 0: every pixel behind air (or on top), 1: every pixel behind liquid; -1: pixel by pixel
  if (xa >= 0 && xb < PANEL_W && !(r.nb && ((xa < r.b1[0] && xb >= r.b0[0]) || (r.nb > 1 && xa < r.b1[1] && xb >= r.b0[1])))) {
    if (!k.rear || xb < r.Li || xa >= r.Hi) kind = 0;
    else if (xa >= r.Li && xb < r.Hi) kind = 1;
  }
#ifdef TICK_PROF
  if (k.prof) k.prof[kind < 0 ? TP_ROW_MIX : kind ? TP_ROW_WET : TP_ROW_DRY]++;
#endif
  if (kind < 0) {
    if (!fT) {
      if (emb) { tickPx(k, ink, cU, r, dT, wT, row, y, x - 1, eA, 1); tickPx(k, ink, cU, r, dT, wT, row, y, x + w, eA, -1); }
      for (int i = 0; i < w; i++) tickPx(k, ink, cU, r, dT, wT, row, y, x + i, 256, 0);
      return;
    }
    if (emb) {
      tickPx(k, ink, cU, r, dT, wT, row, y, x - 1, eA, 1); tickPx(k, ink, cU, r, dT, wT, row, y, x, eF, 1);
      tickPx(k, ink, cU, r, dT, wT, row, y, x + w, eA, -1); tickPx(k, ink, cU, r, dT, wT, row, y, x + w + 1, eF, -1);
    }
    tickPx(k, ink, cU, r, dT, wT, row, y, x, 256 - fT, 0);
    for (int i = 1; i < w; i++) tickPx(k, ink, cU, r, dT, wT, row, y, x + i, 256, 0);
    tickPx(k, ink, cU, r, dT, wT, row, y, x + w, fT, 0);
    return;
  }
  // Every pixel of the row is one column class of TickMemo: written from the memo when it shows the pixel behind the
  // memo was made for (along a row nearly all do, and the next ticks' rows too: same pixel behind, same fT), else on its own.
  const bool wet = kind;
  const int sT = wet ? wT : dT;
  TickMemo &m = r.tm[kind];
  uint16_t *const d = row + x;
  const uint16_t raw0 = d[emb ? -1 : 0];
  if (!(m.fT == fT && m.raw == raw0 && m.c == (uint16_t)ink.u)) {   // keyed by the tick's own colour: two inks can shade to one
#ifdef TICK_PROF
    const uint32_t f0 = esp_cpu_get_cycle_count();
#endif
    tickMemoFill(k, ink, m, wet, sT, raw0, fT, eA, eF);
#ifdef TICK_PROF
    if (k.prof) { k.prof[TP_FILLS]++; k.prof[TP_CYC_FILLS] += esp_cpu_get_cycle_count() - f0; }
#endif
  }
  const uint16_t key = m.raw;
#define TICK_PIX(q, i) do { const uint16_t rq = *(q); *(q) = rq == key ? m.o[i] : tickColumnRaw(k, ink, wet, sT, rq, i, fT, eA, eF); } while (0)
  if (emb) TICK_PIX(d - 1, 0);
  TICK_PIX(d, 1);
  for (int i = 1; i < w; i++) TICK_PIX(d + i, 2);
  if (fT || emb) TICK_PIX(d + w, 3);
  if (fT && emb) TICK_PIX(d + w + 1, 4);
#undef TICK_PIX
}

// The lens depth of tick row by (sim drawTicks point): the same expression as the table planTicks fills.
static inline float tickDepth(int by, int H) {
  const float radius = fmx(1, (H - 1) / 2.0f), centre = (H - 1) / 2.0f;
  const float qy = (by - centre) / radius;
  return sqrtf(fmx(0, 1 - qy * qy));
}
// One segment of a tick (sim drawTicks): rows outer .. inner, each at its subpixel position x0 + dx * depth (rows
// whole, shifted by dy * depth; a jump of more than one row is filled in between), edge columns antialiased. One
// call per segment: the per-row bookkeeping in registers, one tickRow call a row.
// Step 9: only the walk's steps f .. l (base rows, in the walk's order; outer .. inner = all of it) and of their rows
// only those in [k.r0, k.r1). A walk resumed at f takes the state of step f - dir from the same expressions the walk
// carries (x0 + dx * depth, by + round(dy * depth)), so every row it plots is the full walk's.
TICK_IRAM static void __attribute__((noinline)) tickSegment(const TickRows &k, const TickInk &ink, int x0, int w, int outer, int inner, float dx, float dy,
                                                            int f, int l) {
  const int H = k.H, dir = inner >= outer ? 1 : -1;
  auto plotF = [&](float xf, int ry) __attribute__((always_inline)) {
    if (ry < k.r0 || ry >= k.r1) return;
    const int x = (int)ffloor(xf), fT = (int)jround((xf - x) * 256);
#ifdef TICK_PROF
    if (k.prof) k.prof[TP_ROWS]++;
    const uint32_t k0 = esp_cpu_get_cycle_count();
#endif
    if (fT == 0 || fT == 256) tickRow(k, ink, ry, x + (fT >> 8), w, 0, k.embT, 0);
    else {
      const int a = 256 - fT;   // left share of the edge columns; fT the right one
      tickRow(k, ink, ry, x, w, fT, k.emboss ? alphaT(k.emb * (a * (1 / 256.0f))) : 0, k.emboss ? alphaT(k.emb * (fT * (1 / 256.0f))) : 0);   // sim emboss * share / 256
    }
#ifdef TICK_PROF
    if (k.prof) k.prof[TP_CYC_ROWS] += esp_cpu_get_cycle_count() - k0;
#endif
  };
  // Without parallax every segment is vertical: no lens-depth or line interpolation needed (f .. l: rows in the band).
  if (dx == 0 && dy == 0) {
    for (int ry = f;; ry += dir) {
#ifdef TICK_PROF
      if (k.prof) k.prof[TP_ROWS]++;
      const uint32_t k0 = esp_cpu_get_cycle_count();
#endif
      tickRow(k, ink, ry, x0, w, 0, k.embT, 0);   // plot: rows outer .. inner lie in the strip
#ifdef TICK_PROF
      if (k.prof) k.prof[TP_CYC_ROWS] += esp_cpu_get_cycle_count() - k0;
#endif
      if (ry == l) break;
    }
    return;
  }
  auto depth = [&](int by) __attribute__((always_inline)) { return k.depth ? k.rows[by].depth : tickDepth(by, H); };
  float px0; int py0, by;
  if (f == outer) {
    const float d = depth(outer);
    px0 = x0 + dx * d; py0 = outer + (int)jround(dy * d);
    plotF(px0, py0);
    if (outer == inner || l == outer) return;
    by = outer + dir;
  } else {
    const int b = f - dir; const float d = depth(b);
    px0 = x0 + dx * d; py0 = b + (int)jround(dy * d);
    by = f;
  }
  for (;; by += dir) {
    const float d = depth(by);
    const float px1 = x0 + dx * d; const int py1 = by + (int)jround(dy * d);
    int n = abs(py1 - py0); if (n < 1) n = 1;
    if (n == 1) plotF(px1, py1);   // one row on (also preserves repeated rows)
    else for (int j = 1; j <= n; j++) plotF(px0 + (px1 - px0) * j / n, (int)jround(py0 + (float)(py1 - py0) * j / n));
    px0 = px1; py0 = py1;
    if (by == l) break;
  }
}

// ---------------------------------------------------------------------------------------------
// step 9: the marks' plans (once a frame) and their bands
// ---------------------------------------------------------------------------------------------
// On the tiled LCD (step 7) the base stages render 4-row tiles in internal RAM; the marks (ticks, digits, fizz, bubble,
// top layers) used to run after the last tile, reading and writing the PSRAM strip through the data cache on lines the
// tiles had left cold. Now every mark stage runs per tile, on the tile's rows only, in the frame's stage order, right
// after the tile's base stages: no CPU access to the strip at all (unless the strip lens runs, below). A mark op reads
// and writes only its own pixel (row facts and plans are per row or per frame), so restricting each stage to a band's
// rows and running the bands in turn keeps every pixel's ops and their order: the pixels are identical. What is set up
// per frame and per item (a tick's segments, a glyph's columns, a bubble's disc) is planned once a frame, here, into
// the tube's MarkPlan (PSRAM, render_init; sized for the worst case), so no set-up repeats per band. Non-tiled builds
// (AMOLED, -DTILE_OFF) draw every stage once over the whole tube [0, H), after the band loop, as before.
#define TICK_RUNS_MAX 3      // a rear tick under the lid: its mapping's runs drawn, at most (sim TICK_RUNS_MAX; more: tickRunOverflow)
#define MAX_TICK_SEGS (59 * 2 * TICK_RUNS_MAX)   // a layer: < 60 ticks (step >= 1, i < ticksN <= 60) x 2 segments x the runs
#define MAX_GLYPH_PLANS (LABELS_MAX * 2 * 2)   // labels x 2 digits x 2 passes (a bitmap glyph with its shadow copy)
#define MARK_BANDS ((TUBE_HEIGHT_MAX + TUBE_BAND - 1) / TUBE_BAND)
static_assert(TUBE_HEIGHT_MAX <= 127 && FIZZ_POOL * MARK_BANDS <= 32767, "MarkPlan indexes rows by int8, band lists by int16");
struct TickSeg { float dx, dy; int16_t x0, w, outer, inner; uint8_t ink; };
// A bubble's disc set-up (drawTube step 5), one 64-B cache line: what planBubble computes per bubble. bubbleRows
// derives the rest of its DiscRow per band (the same expressions as before, so the same values), on its stack, and
// fills the per-row fields there (the plan stays in PSRAM, written once a frame).
struct alignas(64) BubblePlan {
  float fx, r, offX, offY, bX, bY, tintA, y, m, pop;   // pop: the fade (wall transmission factor) of a popping bubble, else 1 (vPop: its a), x the surface image's transmission
  float blickK, kV;                                     // the pinpoint's weight (fizzBlick, x depth vertical); the veil's k (k a popping; BandVeil)
  int16_t ixa, ixb, iyA, iyB;
  uint16_t cBlick; bool blick; int8_t cls; uint8_t lvl; bool vPop; int16_t qt;   // size class (-1: none, a popping bubble swells), depth level, a vertical pop (BandVeil popA = pop); masked: x = qt / FIZZ_MQ, analytic (cls -1): its squash x 16384 (the surface image)
};
// The fizz look of one tube (PSRAM, render_init): per size class (FIZZ_SIZES, v = 0.5 + (k + 0.5) / FIZZ_SIZES) the disc
// set-up a bubble of that size takes (planBubble / bubbleRows took it per bubble) and its AA ring's coverage by d2,
// rebuilt when the size or shading params change; per depth level (z = (l + 0.5) / FIZZ_DEPTHS) the colours a bubble
// mixes toward the body per row, every frame (planFizz).
// Its masks: per class one quadrant of the disc's coverage 0..255 as discRowT computes it per pixel (outside out2: 0,
// inside in2: 255, between: the AA ring min(1, r + 0.5 - sqrt(d2))), by |dx| in steps of 1 / FIZZ_MQ px (a class
// bubble's x is rounded to them, so a pixel's |dx| is one: |FIZZ_MQ ix + FIZZ_MQ / 2 - qt| steps for x = qt / FIZZ_MQ)
// and |dy| in steps of 1 / FIZZ_MDY px (a row's distance from the centre, squashed, rounded to one), each |dy| row with
// its widest covered step. A class bubble's row takes its coverage by index; the core and the pinpoint stay per bubble
// (they follow the light), decided per row by their chords. In one pool per tube (PSRAM, render_init: small enough to
// stay in the cache), shared by both tubes (fizzMasks): internal RAM while they fit FIZZ_MASK_INTL (user-fav and most
// presets: a PSRAM table misses the cache the bands share, ~1 us a bubble row), else a PSRAM pool sized at boot for the
// sliders' largest bubbles; params past those draw every bubble analytically (fizzMaskOverflow).
struct FizzClass {
  float r, in2, out2, kc, core2Lo, core2Hi, off, bk, rbOut, bIn2, bOut2;
  bool core, blick;
  int xw, dyl, maskOff;   // mask: dyl |dy| rows of xw |dx| steps at pool + maskOff, then dyl bytes: each row's widest step (255: none)
};
#define FIZZ_LIT_EVERY 4    // frames between a slot's fizzLit (planBubbleLit)
#define FIZZ_LIT_JUMP 6.0f  // px along the tube: farther from where its light was taken = another bubble's place
#define FIZZ_LIT_SIDE 2.0f  // px across the bore / in depth likewise (a slot reborn at the same height, elsewhere in the bore: review 3)
// x, y, z: where it was taken (y, z: the body's; without bodies the row and the depth level x 2R); frame: litFrame then (0: never)
// r: the radius it was taken for (another size in the slot: another bubble)
struct FizzLitMemo { FizzLit o; float x, y, z, r; uint32_t frame; };
static_assert(sizeof(FizzLitMemo) == 44, "FIZZ_POOL x 44 B a tube");
struct FizzLook {
  float key[4]; bool valid, masks;   // fizzSize, fizzSizeVar, fizzShadeOff, fizzBlick the classes were built for; masks fit
  FizzClass k[FIZZ_SIZES];
  const uint8_t *mask; int need;      // this frame's masks (fizzMasks, shared); bytes the classes' masks take
  bool sane;                         // every class a real disc (masks can be built)
  float tintA[FIZZ_DEPTHS];
  // rim per row and level (fizzPhys 0: FIZZ_DEPTHS depth levels; > 0: FIZZ_LIGHTS light levels); pinpoint by the centre row
  uint16_t cRim[FIZZ_RIM_LEVELS][TUBE_HEIGHT_MAX], cBlick[FIZZ_DEPTHS][TUBE_HEIGHT_MAX];
  // model A's dark targets per row in the edge shade (fizzDarkTargets): the submerged dark D_wet (cores, the cavity: toward
  // min(X, D_wet)) and the dry cap's outline D_air; built with cRim
  uint16_t cWet[TUBE_HEIGHT_MAX], cAir[TUBE_HEIGHT_MAX];
  // what tintA / cRim / cBlick were built from (planFizz): the palette build, the edge shade's (0: none), the rows and the
  // params and colour they mix with, fizzPhys's light levels (-1: the depth levels; else physT); depthValid false = not built yet
  uint32_t depthPalVer, depthShadeVer; int depthH; float depthKey[3]; uint16_t depthBlickC; bool depthValid, depthShaded; int depthPhysT;
  int16_t veilLo[TUBE_HEIGHT_MAX], veilHi[TUBE_HEIGHT_MAX];   // per row: DiscRow veilLo / veilHi (no band: never)
  // fizzPhys (planFizz, every frame): clamp(fizzPhys, 0, 1), round(256 phys), the lit rim (0.8 x the scalar bubbleRim) and,
  // phys > 0, the frame's light (fizz_light.h); here, not on the render stack
  float phys; int physT; uint16_t rimLit; FizzLight lit;
  // what lit was built from (fizzLightFrame's arguments; litKeyI: lid | exposed << 1): a resting board repeats them, and
  // the set-up (trig, a log, divisions) is then skipped; litValid false = not built yet
  float litKey[7]; int litKeyI; bool litValid;
  // A bubble's light changes slowly (it moves ~1-2 px a frame; the light's scale is tens of px), and fizzLit is ~5.6 us a
  // bubble on the S3 (2026-11-26, FIZZ_PROF): each slot keeps its last FizzLit (litMemo: FIZZ_POOL entries, PSRAM,
  // render_init) and takes a new one every FIZZ_LIT_EVERY-th frame, slots staggered, or at once when it is older than
  // that or the bubble is not where it was in the bore (a slot reborn elsewhere: > FIZZ_LIT_JUMP along the tube or
  // > FIZZ_LIT_SIDE across / in depth; within that box the light is the same to a level). The blend runs every
  // frame. The sim computes every bubble every frame.
  struct FizzLitMemo *litMemo; uint32_t litFrame;
  // the pose's up (tube frame) as the fizz was last stepped (stepFizzTube; face up before the first): fizzPhys's key light
  // (sim fizzUp). Here, not in Tube: a Tube 12 B bigger changed the code of every tubes[idx] in IRAM (sizeof multiplies)
  Pose fizzUp;
  // desk view, this frame's lid (drawTube, with Tube::lid; sim FizzLid sq / refl / hz / wb): the surface image's squash
  // min(1, a), the surface's reflectance, the pinpoint's place and weight (lid_law.h lidFoam; docs/fizz-meniscus/model.md)
  float lfSq, lfRefl, lfHz, lfWb;
  // floating foam (fizzFloat; docs/fizz-meniscus/brief-impl2.md; sim fizzFloatCls32 / FizzLid views): per size class its
  // effective Bond number and shape (lid_law.h lidFloatShape), rebuilt when fizzFloat, fizzSize, fizzSizeVar or capLength
  // change (flKey; flOn: fizzFloat > 0); this frame's park positions pf(b_k) under the lid (Tube::lid.pfK points here
  // while the lid is on and flOn) and lidFoam's pose constants (lfF: the drawn pieces). fizzFloatFrame, drawTube.
  float flKey[4]; bool flValid, flOn; LidFloat flCls[FIZZ_SIZES]; float flPfK[FIZZ_SIZES]; LidFoam lfF;
  // the floating foam's gap in the front contact line per row, 0..1 (planFizz, from the planned domes; sim fizzRimGap32):
  // the lid's front rim and the meniscus underside x (1 - rimGap) (lidDraw, bandRim). rimGapAny false: none this frame.
  float rimGap[TUBE_HEIGHT_MAX]; bool rimGapAny;
};
static_assert(FIZZ_DEPTHS <= FIZZ_RIM_LEVELS && FIZZ_LIGHTS <= FIZZ_RIM_LEVELS && FIZZ_RIM_LEVELS <= 255, "cRim holds every level b.lvl names");
static_assert(sizeof(BubblePlan) == 64, "one cache line a bubble");
// A floating foam bubble's pieces (fizzFloat; planBubble, its BubblePlan cls -2 and qt the index here; sim step 5's
// floating block; docs/fizz-meniscus/brief-impl2.md), in its chart: o = sd (x - b.fx) px outward of the cavity's drawn
// centre b.fx, dy across in the lens's frame. The cavity: dx sxC (axC its axial semi-axis per r), dy syC against the
// disc (the round disc's DiscRow), cut at o <= Xc, with the waterline disc (semi-axes Aw, Bw; its capsule's half-length
// Lh, blended to the ellipse (iW, jW) by sW; in the cavity x kW); the dome (dry air, semi-axes axA, ayA): ((o - oA)^2 iA + dy^2 jA
// <= 1) at o >= Xa, with that disc; its highlight at oH (1 / ex^2, 1 / ey^2, peak hAmp); the ring's stroke tR; the
// weight qW; the cavity's contrast cavK; popD the fade without the surface's transmission (the dry pieces); cLight the
// light's colour (white through the dimmer: the pinpoint's).
struct DomePlan {
  float sd, axC, sxC, syC, Xc, oL, Aw, Bw, Lh, sW, kW, iW, jW, oA, axA, ayA, iA, jA, Xa, oH, iex2, iey2, hAmp, tR, qW, cavK, popD;
  float wF, qO;              // the outline: fizzDomeWidth's fraction past wI (its band reads covD at o + wI, lerped toward o + wI + 1), its weight min(1, 2 q)
  float mFx;                 // today's masked bubble's centre before the mask's rounding (its core and pinpoint; Astra impl3 finding 4)
  int8_t wI;                 // fizzDomeWidth's whole px (1 or 2)
  float AwC, LhC, sWC, iWC;  // the cavity's own closing disc (its route's Ke rho r: semi-axis, capsule half-length, blend, 1 / AwC^2)
  float hand, act;           // the dome's share against today's masked bubble (FIZZ_DOME_HANDOFF_B; 1: none), the activation
  int16_t mq; int8_t mCls;   // today's masked bubble: its anchor qt (x = mq / FIZZ_MQ) and size class (-1: not masked)
  int16_t mIyA, mIyB;        // its rows (planBubble's: maskRows draws only these)
  uint16_t cLight; int16_t tDark;   // tDark: the outline's rim colour toward black, fizzDomeDark in 1/256 (0: the rim colour)
};

struct MarkPlan {
  // the tick layer (one a frame: ticksOnTop picks rear or top)
  bool tickOn, tickGeneric, tickDepth, tickEmboss; int tickEmbT; float tickEmb; TickInk ink[2];
  TickInk inkRow[TUBE_HEIGHT_MAX][2];   // edge shade: ink per row darkened by Mark::shade (planTicks), the rows with a factor
  int nSeg; TickSeg seg[MAX_TICK_SEGS];
#if TILE_RENDER
  int8_t segBy[MAX_TICK_SEGS][MARK_BANDS][2];   // a slanted segment: its first / last walk step (base row) plotting into a band, -1 none
#endif
  // the digit layer (one a frame: digitsOnTop picks it); rows [labelR0, labelR1] hold all it draws
  int nGlyph, labelR0, labelR1; GlyphPlan glyph[MAX_GLYPH_PLANS];
  // fizz
  int nBub; BubblePlan bub[FIZZ_POOL];
  int nDome; DomePlan dome[FIZZ_POOL];   // floating foam (fizzFloat): a BubblePlan's (cls -2) pieces, one at most a bubble
#if TILE_RENDER
  int16_t bandStart[MARK_BANDS + 1]; uint16_t bandBub[FIZZ_POOL * MARK_BANDS];   // per band: the bubbles with a row in it, in plan order
#endif
};
// The tick layer's plan (sim drawTicks). wetRows/dryRows: source-row tables behind liquid vs behind air, blended by a
// tick's wet share (wetShare, built by drawTube for these edges); edges null = all wet. Parallax is liquid-only. True:
// tickBand leaves every row's facts for this mark (markRowFacts) in digitRows, for a digit layer with an equal mark.
bool Tube::planTicks(int y0, const Params &p, int ticksN, const int16_t *wetRows, const int16_t *dryRows,
                     const Edges *edges, const Mark &mark, float dxFull, float dyFull) const {
  MarkPlan &mp = *plan;
  mp.tickOn = false; mp.nSeg = 0;
  const bool lidOn = edges && edges->band && edges->band->lid && lidLaw;   // the lid's offsets (buildWetShare this frame)
  bool minutes = ticksN == 60;
  if (!(minutes ? p.ticksM : p.ticksH)) return false;
  int step = (int)fmx(1, jround(minutes ? p.tickStepM : p.tickStepH));
  int majorEvery = (int)fmx(0, jround(minutes ? p.tickMajorEveryM : p.tickMajorEveryH));
  int hMin = (int)fmx(0, jround(minutes ? p.tickMinorHeightM : p.tickMinorHeightH));
  int hMaj = (int)fmx(0, jround(minutes ? p.tickMajorHeightM : p.tickMajorHeightH));
  int wMin = (int)fmx(1, jround(minutes ? p.tickMinorWidthM : p.tickMinorWidthH));
  int wMaj = (int)fmx(1, jround(minutes ? p.tickMajorWidthM : p.tickMajorWidthH));
  float br = p.brightness * p.tickBright;
  uint16_t cMin = q(scale(hexToRgb(minutes ? p.tickColorM : p.tickColorH), br));
  uint16_t cMaj = q(scale(hexToRgb(minutes ? p.tickMajorColorM : p.tickMajorColorH), br));
  int pos = (int)jround(minutes ? p.tickPosM : p.tickPosH);
  auto warpedRange = [&](const int16_t *sourceRows, int sourceA, int sourceB, int &a, int &b) {
    a = H; b = -1;
    for (int ry = 0; ry < H; ry++) if (sourceRows[ry] >= sourceA && sourceRows[ry] <= sourceB) {
      if (ry < a) a = ry;
      if (ry > b) b = ry;
    }
  };
  // The row kernels' context (tickBand): the facts of every row (the strip rows are the tick rows: y0 is the strip's
  // first row) with an empty TickMemo, the lens depth table when there is parallax; the generic per-pixel path without them.
  mp.tickOn = true;
  mp.tickEmbT = alphaT(clampf(p.tickEmboss, 0, 1)); mp.tickEmb = clampf(p.tickEmboss, 0, 1); mp.tickEmboss = p.tickEmboss > 0;
  mp.tickGeneric = !digitRows || mark.bakedT || y0 != baseY;
  mp.tickDepth = digitRows && (dxFull != 0 || dyFull != 0);
#ifdef TICK_PROF
  const uint32_t f0 = esp_cpu_get_cycle_count();
#endif
  if (mp.tickDepth) for (int ry = 0; ry < H; ry++) digitRows[ry].depth = tickDepth(ry, H);
#ifdef TICK_PROF
  if (mark.prof) mark.prof[TP_CYC_FACTS] += esp_cpu_get_cycle_count() - f0;
#endif
  mp.ink[0] = {cMin, embossHi(cMin), embossLo(cMin), 256, cMin, 0}; mp.ink[1] = {cMaj, embossHi(cMaj), embossLo(cMaj), 256, cMaj, 1};
  if (mark.shade) for (int ry = 0; ry < H; ry++) if (const int sT = mark.shade[ry]) for (int j = 0; j < 2; j++) {   // sim markFn: the colour, then its emboss
    TickInk &e = mp.inkRow[ry][j]; e.u = mp.ink[j].c | (uint32_t)pal.rows[ry] << 16; e.c = shade565(mp.ink[j].c, sT); e.m = (int16_t)(256 - sT); e.hi = embossHiM(e.c, e.m); e.lo = embossLo(e.c); e.k = (uint8_t)j;
  }
  auto addSegment = [&](int x0, int w, uint16_t c, int rangeA, int rangeB, bool top, float k) {
    if (rangeB < 0) return;
#ifdef TICK_PROF
    if (mark.prof) mark.prof[TP_SEGS]++;
#endif
    const int outer = top ? 0 : H - 1;
    int inner = top ? rangeB : rangeA; if (inner < 0) inner = 0; if (inner >= H) inner = H - 1;
    if (mp.nSeg >= MAX_TICK_SEGS) abort();   // cannot happen (MAX_TICK_SEGS)
    const int n = mp.nSeg++;
    TickSeg &s = mp.seg[n];
    s.dx = dxFull * k; s.dy = dyFull * k; s.x0 = (int16_t)x0; s.w = (int16_t)w; s.outer = (int16_t)outer; s.inner = (int16_t)inner;
    s.ink = c == cMin ? 0 : 1;
#if TILE_RENDER
    if (s.dx == 0 && s.dy == 0) return;   // vertical: tickBand clips its rows directly
    // The walk's rows (tickSegment: step `by` plots rows between the last row and by + round(dy depth)): per band the
    // first and last step that can plot into it.
    int8_t (*const by)[2] = mp.segBy[n];
    for (int b = 0; b < MARK_BANDS; b++) by[b][0] = by[b][1] = -1;
    auto touch = [&](int st, int lo, int hi) {
      if (lo < 0) lo = 0; if (hi > H - 1) hi = H - 1;
      for (int b = lo / TUBE_BAND; lo <= hi && b <= hi / TUBE_BAND; b++) { if (by[b][0] < 0) by[b][0] = (int8_t)st; by[b][1] = (int8_t)st; }
    };
    auto depth = [&](int r) { return mp.tickDepth ? digitRows[r].depth : tickDepth(r, H); };
    const int dir = inner >= outer ? 1 : -1;
    int py0 = outer + (int)jround(s.dy * depth(outer));
    touch(outer, py0, py0);
    if (outer != inner) for (int b = outer + dir;; b += dir) {
      const int py1 = b + (int)jround(s.dy * depth(b));
      touch(b, py0 < py1 ? py0 : py1, py0 < py1 ? py1 : py0);
      py0 = py1;
      if (b == inner) break;
    }
#endif
  };
  // Where wet, the ticks follow the digits' remap (sim tickFollowRange): rows of a tick ending at `edge` in a
  // column of wet share `share`, [0, topB] from the near wall and [botA, H - 1] from the far one.
  const bool follow = edges && rc.tickFollow;
  auto followRange = [&](float edge, int share, int &topA, int &topB, int &botA, int &botB) {
    const float *dry = digitOff, *wet = digitOff + TUBE_HEIGHT_MAX;
    const float k = share * (1 / 256.0f), E = H / 2.0f + edge;
    const int last = (int)fceil(E) - 1, first = (int)ffloor(H - E);
    auto off = [&](int ry) { return dry[ry] + (wet[ry] - dry[ry]) * k; };
    auto row = [&](int ry) { return blendRow(offsetRow(H, dry[ry]), offsetRow(H, wet[ry]), share); };
    int b = -1, a = H;
    while (b + 1 < H && off(b + 1) < edge && row(b + 1) <= last) b++;
    while (a > 0 && off(a - 1) > -edge && row(a - 1) >= first) a--;
    topA = b < 0 ? H : 0; topB = b; botA = a; botB = a < H ? H - 1 : -1;
  };
  // Warped row ranges depend only on (wet/dry table, minor/major height): 8 ranges, computed once.
#ifdef TICK_PROF
  const uint32_t r0 = esp_cpu_get_cycle_count();
#endif
  int rng[2][2][4];   // [wet][major][topA, topB, botA, botB]
  for (int wi = 0; wi < 2; wi++) for (int mj = 0; mj < 2; mj++) {
    const int16_t *rows = wi ? wetRows : dryRows; int h = mj ? hMaj : hMin;
    if (h <= 0 || (mj && majorEvery <= 0)) continue;   // no major tick: their ranges are never read
    if (wi && follow) { followRange(rc.tickEdge[minutes][mj], 256, rng[wi][mj][0], rng[wi][mj][1], rng[wi][mj][2], rng[wi][mj][3]); continue; }
    warpedRange(rows, 0, h - 1, rng[wi][mj][0], rng[wi][mj][1]); warpedRange(rows, H - h, H - 1, rng[wi][mj][2], rng[wi][mj][3]);
  }
#ifdef TICK_PROF
  if (mark.prof) mark.prof[TP_CYC_RANGE] += esp_cpu_get_cycle_count() - r0;
#endif
  const bool flip = p.vertical && p.remaining;   // the scale runs from the top (right) end
  for (int i = step; i < ticksN; i += step) {
    int xc = (int)jround((float)i * L / ticksN); if (flip) xc = L - xc;
    bool major = majorEvery > 0 && i % majorEvery == 0;
    int h = major ? hMaj : hMin; if (h <= 0) continue;
    int w = major ? wMaj : wMin, x0 = xc - ((w - 1) >> 1); uint16_t c = major ? cMaj : cMin;
    const Warp tw(edges ? wetShare : nullptr, edges && lidOn ? lidLaw->off : nullptr, edges && lidOn ? lidLaw->offMax : 0);
    const int share = tw(xc);
    // under the lid: destination column d shows source d - off(d), the glyphs' mapping (sim tickLidSpan, Astra review 7):
    // each maximal run of destinations landing in the tick's source columns its own span (a fold: two thin copies, not
    // one hull), at most TICK_RUNS_MAX (more: the first, counted), each at most floor(1.5 w) (around its column nearest the
    // middle source column); none: the one nearest the middle, 1 wide
    int runX[TICK_RUNS_MAX], runW[TICK_RUNS_MAX], nRuns = 1; runX[0] = x0; runW[0] = w;
    if (tw.offMax > 0) {
      const int xs = x0, mid2 = 2 * xs + w - 1, cap = (3 * w) >> 1;   // floor(1.5 w)
      int best = 0, bestD = 1 << 30, a = 0, aBest = 0, aBestD = 1 << 30; bool inRun = false, over = false; nRuns = 0;
      auto close = [&](int b) {
        if (nRuns == TICK_RUNS_MAX) { over = true; return; }
        int rx = a, len = b - a + 1;
        if (len > cap) { rx = aBest - ((cap - 1) >> 1); if (rx > b - cap + 1) rx = b - cap + 1; if (rx < a) rx = a; len = cap; }
        runX[nRuns] = rx; runW[nRuns] = len; nRuns++;
      };
      const int dEnd = xs + w + tw.offMax;
      for (int d = xs - tw.offMax - 1; d <= dEnd; d++) {
        const int sd = d - ((tw.offAt(d, tw(d)) + 8) >> 4);
        const int m = 2 * sd - mid2 < 0 ? mid2 - 2 * sd : 2 * sd - mid2;
        if (sd >= xs && sd < xs + w) {
          if (!inRun) { inRun = true; a = d; aBestD = 1 << 30; }
          if (m < aBestD) { aBestD = m; aBest = d; }
        } else if (inRun) { inRun = false; close(d - 1); }
        if (m < bestD) { bestD = m; best = d; }
      }
      if (inRun) close(dEnd);
      if (over) tickRunOverflowN.fetch_add(1, std::memory_order_relaxed);
      if (nRuns == 0) { runX[0] = best; runW[0] = 1; nRuns = 1; }
    }
    int topA, topB, botA, botB;
#ifdef TICK_PROF
    const uint32_t r1 = esp_cpu_get_cycle_count();
    if (mark.prof) mark.prof[TP_TICKS]++;
#endif
    if (share == 0 || share == 256) { const int *R = rng[share ? 1 : 0][major ? 1 : 0]; topA = R[0]; topB = R[1]; botA = R[2]; botB = R[3]; }
    else if (follow) followRange(rc.tickEdge[minutes][major], share, topA, topB, botA, botB);
    else {   // across the meniscus: the tick's own source rows (sim drawTicks)
      int16_t rows[TUBE_HEIGHT_MAX];
      for (int ry = 0; ry < H; ry++) rows[ry] = (int16_t)blendRow(dryRows[ry], wetRows[ry], share);
      warpedRange(rows, 0, h - 1, topA, topB); warpedRange(rows, H - h, H - 1, botA, botB);
    }
#ifdef TICK_PROF
    if (mark.prof) mark.prof[TP_CYC_RANGE] += esp_cpu_get_cycle_count() - r1;
#endif
    const float k = share * (1 / 256.0f);   // air refracts nothing: the parallax grows with the wet share
    for (int j = 0; j < nRuns; j++) {   // each run its own span, top then bottom (sim drawTicks)
      if (pos != 1) addSegment(runX[j], runW[j], c, topA, topB, true, k);
      if (pos != 0) addSegment(runX[j], runW[j], c, botA, botB, false, k);
    }
  }
  return !mp.tickGeneric;
}
// The planned tick layer over tube rows [r0, r1) (a band, or 0, H): the rows' facts with an empty TickMemo, then every
// segment's rows in the band in plan order.
void Tube::tickBand(int y0, const Mark &mark, int r0, int r1) const {
  const MarkPlan &mp = *plan;
  if (!mp.tickOn) return;
  TickRows K{mark, FB + (y0 - baseY) * PANEL_W, digitRows, pal.dryT, mark.wetT, y0, H, mark.T, mark.Cin, mp.tickEmbT, mp.tickEmb,
             !mark.onTop, mp.tickEmboss, mp.tickGeneric, mp.tickDepth, r0, r1};
  if (mark.shade) K.inkRow = mp.inkRow;
#ifdef TICK_PROF
  K.prof = mark.prof;
  const uint32_t f0 = esp_cpu_get_cycle_count();
#endif
  if (!K.generic) for (int ry = r0; ry < r1; ry++) {
    DigitRow &r = digitRows[ry];
    markRowFacts(r, ry, mark); r.tm[0].fT = r.tm[1].fT = -1;
  }
#ifdef TICK_PROF
  if (mark.prof) mark.prof[TP_CYC_FACTS] += esp_cpu_get_cycle_count() - f0;
#endif
  const bool whole = r0 == 0 && r1 == H;
  for (int i = 0; i < mp.nSeg; i++) {
    const TickSeg &s = mp.seg[i];
    int f, l;
    if (s.dx == 0 && s.dy == 0) {   // vertical: rows outer .. inner, clipped to the band
      if (s.inner >= s.outer) { f = s.outer > r0 ? s.outer : r0; l = s.inner < r1 - 1 ? s.inner : r1 - 1; if (f > l) continue; }
      else { f = s.outer < r1 - 1 ? s.outer : r1 - 1; l = s.inner > r0 ? s.inner : r0; if (f < l) continue; }
    } else if (whole) { f = s.outer; l = s.inner; }
    else {
#if TILE_RENDER
      const int8_t *b = mp.segBy[i][r0 / TUBE_BAND];
      if (b[0] < 0) continue;
      f = b[0]; l = b[1];
#else
      f = s.outer; l = s.inner;   // (bands are whole tubes here)
#endif
    }
    tickSegment(K, mp.ink[s.ink], s.x0, s.w, s.outer, s.inner, s.dx, s.dy, f, l);
  }
#ifdef TICK_PROF
  if (mark.prof) mark.prof[TP_CYC] += esp_cpu_get_cycle_count() - f0;   // the band's share of the layer (the plan adds its own)
#endif
}
// The digit layer's plan: every glyph (pass) in draw order (sim drawDigitLayer).
void Tube::planLabels(const Labels &lb, const Warp &warp, int y0) const {
  MarkPlan &mp = *plan;
#if DIGIT_PIE
  if (fracMemo) fracMemo->valid = false;   // the planes may have been rebaked since the last frame
#endif
  mp.nGlyph = 0;
  int r0 = lb.dryRy0 < lb.ry0 ? lb.dryRy0 : lb.ry0, r1 = lb.dryRy1 > lb.ry1 ? lb.dryRy1 : lb.ry1;
  for (int i = 0; i < lb.n; i++) {
    const Label &l = lb.list[i]; int x = l.x0, y = l.y;
    for (int k = 0; k < l.len; k++) {
      const int d = l.text[k] - '0';
      if (mp.nGlyph + 2 > MAX_GLYPH_PLANS) abort();   // cannot happen (MAX_GLYPH_PLANS)
      if (lb.sprite) {
        if (planSpriteGlyph(lb.sprite[d], x, y0, y, lb, warp, mp.glyph[mp.nGlyph])) {
#ifdef DIGIT_PROF
          prof[0]++;
#endif
          mp.nGlyph++;
        }
      } else {
        const BitmapSampler s(*lb.font, d, lb);
        if (lb.shadow >= 0) { planGlyph(s, x, y0, y, lb, warp, true, mp.glyph[mp.nGlyph]); mp.glyph[mp.nGlyph++].d = (uint8_t)d; }   // 1 px shadow copy offset down-right, then the body
        planGlyph(s, x, y0, y, lb, warp, false, mp.glyph[mp.nGlyph]); mp.glyph[mp.nGlyph++].d = (uint8_t)d;
      }
      if (lb.vertical) y += l.adv[k] + lb.gap; else x += l.adv[k] + lb.gap;
    }
  }
  for (int i = 0; i < mp.nGlyph; i++) {
    const GlyphPlan &gp = mp.glyph[i];
    if (gp.rampR0 <= gp.rampR1) { if (gp.rampR0 < r0) r0 = gp.rampR0; if (gp.rampR1 > r1) r1 = gp.rampR1; }
  }
  mp.labelR0 = r0; mp.labelR1 = r1;
}
// The planned digit layer over tube rows [r0, r1). rowFacts: digitRows already holds these rows' facts for an equal mark
// (the rear ticks' layer drew this band just before).
void Tube::labelBand(int y0, const Labels &lb, const Warp &warp, const Mark &mark, bool rowFacts, int r0, int r1) const {
  const MarkPlan &mp = *plan;
  if (r1 <= mp.labelR0 || r0 > mp.labelR1 || !mp.nGlyph) return;
  if (lb.sprite && !rowFacts) spriteRowFacts(y0, lb, mark, r0, r1);
  for (int i = 0; i < mp.nGlyph; i++) {
    const GlyphPlan &gp = mp.glyph[i];
    if (gp.pass == 0) spriteGlyphRows(gp, y0, lb, warp, mark, r0, r1);
    else { const BitmapSampler s(*lb.font, gp.d, lb); drawGlyphRows(s, gp, y0, lb, warp, mark, r0, r1); }
  }
}

// ---------------------------------------------------------------------------------------------
// fizz
// ---------------------------------------------------------------------------------------------
// The fizz's random draws. LCD: a xorshift32 per core (frand runs in stepFizz on core 1 and, for scattered presets, in
// both renders), seeded from the hardware RNG once (render_init). esp_random() itself waits until ~22 us passed since
// its previous call (S3: 1778 APB cycles, a 45 kHz cap), and a fizz step draws 5-15 times in a burst (step 5,
// 2026-10-29). AMOLED (no static RAM to spare) and host builds: esp_random.
#if defined(BOARD_LCD316) && defined(__XTENSA__)
#include "esp_cpu.h"
static uint32_t fizzRng[2] = {0x9e3779b9u, 0x7f4a7c15u};
static inline uint32_t fizzDraw() { uint32_t &x = fizzRng[esp_cpu_get_core_id() & 1]; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
static void fizzSeed() { for (int i = 0; i < 2; i++) { uint32_t v; do v = esp_random(); while (!v); fizzRng[i] = v; } }
static bool fizzReseed(uint32_t seed) { fizzRng[0] = seed | 1; fizzRng[1] = (seed * 2654435761u) | 1; return true; }
#else
static inline uint32_t fizzDraw() { return esp_random(); }
static void fizzSeed() {}
static bool fizzReseed(uint32_t) { return false; }
#endif
#ifdef FIZZ_PROF
static uint32_t fizzStepProfCore[2][FS_N], fizzStepProf[FS_N];   // stepFizz counters per core (each tube steps on its render's core), summed when read
#define FS_P (fizzStepProfCore[esp_cpu_get_core_id() & 1])
static inline float frand() {
  const uint32_t c0 = esp_cpu_get_cycle_count(), v = fizzDraw();
  FS_P[FS_CYC_RAND] += esp_cpu_get_cycle_count() - c0; FS_P[FS_RANDS]++;
  return (v >> 8) / 16777216.0f;
}
#define FS_ADD(i, v) FZ_ADD(FS_P, i, v)
#define FS_CNT(i, n) (FS_P[i] += (n))
#else
static inline float frand() { return (fizzDraw() >> 8) / 16777216.0f; }
#define FS_ADD(i, v) ((void)0)
#define FS_CNT(i, n) ((void)0)
#endif
static inline float fizzR(const Params &p, float v) { return p.fizzSize / 2 * (1 + (v - 1) * p.fizzSizeVar); }
// Size classes and depth levels (fizz perf, 2026-11-03): a bubble's size factor v and depth z take FIZZ_SIZES /
// FIZZ_DEPTHS values, one draw each as before, so the render shares a class's disc set-up and coverage table and a
// level's colours (planFizz). See sim fizzV / fizzZ.
static inline float fizzV() { return 0.5f + ((int)(frand() * FIZZ_SIZES) + 0.5f) * (1.0f / FIZZ_SIZES); }
static inline float fizzZ() { return ((int)(frand() * FIZZ_DEPTHS) + 0.5f) * (1.0f / FIZZ_DEPTHS); }
static inline int fizzClass(float v) { const int k = (int)((v - 0.5f) * FIZZ_SIZES); return k < 0 ? 0 : k >= FIZZ_SIZES ? FIZZ_SIZES - 1 : k; }
static inline int fizzLevel(float z) { const int l = (int)(z * FIZZ_DEPTHS); return l < 0 ? 0 : l >= FIZZ_DEPTHS ? FIZZ_DEPTHS - 1 : l; }
static inline float fizzWall(const Params &p) { return p.glassWall > 0 ? fmx(1, p.glassWall) : 0; }   // band px per side (buildPalette wallU)
// Row where a bubble of size v is fully behind the wall band (respawn/turnaround bound); 3 px without a band.
static inline float fizzHideY(const Params &p, float v) { float w = fizzWall(p); return w > 0 ? fmx(0, w - fizzR(p, v)) : 3; }
// Random row with the whole bubble in the bore, so bubbles never sit half behind the wall.
static inline float fizzSpawnY(const Params &p, int H, float v) { float lo = fizzWall(p) + fizzR(p, v), hi = H - lo; return hi <= lo ? H / 2.0f : lo + frand() * (hi - lo); }
// Surface front `surf` (liquid frame) at float row y, in u = side * x: where a parked bubble's centre sits.
// The fizz stepping (from foamFront to stepFizz, both kernels; the vertical one is bit-matched to the sim's float32 port,
// check_fizz_steps --sim) without fused multiply-add: the LCD build contracts float products into madd.s by default,
// and which products a rewrite fuses then moves the board's last bits off the host's (tilted-fizz point 9: the X
// sequence from frame 239). Pinned off here, every function and lambda of the region (0 madd.s / msub.s, objdump),
// the board computes what the host's -ffp-contract=off build does (check_board_steps.py). Helpers defined in here and
// used outside (fizzEndClampX: its own pin) do not inline into differently optimised callers.
#pragma GCC push_options
#pragma GCC optimize("fp-contract=off")
FIZZ_IRAM static float foamFront(const float *surf, int H, float y, int side) {
  const float yc = clampf(y, 0, H - 1); const int i = (int)ffloor(yc), j = i + 1 < H ? i + 1 : H - 1;
  return side * (surf[i] + (surf[j] - surf[i]) * (yc - i));
}
#ifdef FIZZ_BOUND_CHECK
// Host only (-DFIZZ_BOUND_CHECK, never the board): every skip and lower bound of the fizz against the exact value it stands
// for (bound <= exact, a skipped decision the same as the computed one). Counts appended to $FIZZ_BOUND_LOG at exit.
#include <cstdio>
#include <cstdlib>
static long fbcN = 0, fbcBad = 0;
static void fbcCheck(bool ok, const char *what, float bound, float exact) {
  fbcN++;
  if (!ok && fbcBad++ < 20) fprintf(stderr, "FIZZ_BOUND_CHECK %s: bound %.9g exact %.9g\n", what, bound, exact);
}
static struct FbcReport {
  ~FbcReport() {
    const char *f = getenv("FIZZ_BOUND_LOG"); FILE *o = f ? fopen(f, "a") : nullptr;
    if (o) { fprintf(o, "checks %ld fails %ld\n", fbcN, fbcBad); fclose(o); }
  }
} fbcReport;
#endif
// Furthest centre (in u = side * x) a bubble of radius r at row y can take with its whole disc inside the
// surface `surf` (liquid frame): the tightest row of the disc. See sim discFit.
// Rows whose term provably exceeds the term of the row nearest y (B) cannot be the minimum: they skip their root
// (side * surf - B > root, checked by squares with an absolute margin far above float rounding). The minimum over the
// rows left is the minimum over all of them, bit for bit (a skipped term is strictly greater than one that is kept).
FIZZ_IRAM static float discFitRows(const float *surf, int a, int b, float y, float r, int side) {
  const int ic = (int)clampf(jround(y), (float)a, (float)b);
  const float dyc = ic - y, B = side * surf[ic] - sqrtExact(fmx(0, r * r - dyc * dyc));
  float u = INFINITY;
  for (int iy = a; iy <= b; iy++) {
    const float dy = iy - y, rem = fmx(0, r * r - dy * dy);   // as the all-rows loop wrote it (the board fuses one product)
    if (iy != ic) { const float e = side * surf[iy] - B - 1e-3f; if (e > 0 && e * e > rem * 1.00001f) continue; }
    u = fmn(u, side * surf[iy] - sqrtExact(rem));
  }
  return u;
}
FIZZ_IRAM static float discFit(const float *surf, int H, float y, float r, int side) {
  FZ_T0(c0);
  const int a = (int)fmx(0, fceil(y - r)), b = (int)fmn(H - 1, ffloor(y + r));
  const float u = a > b ? foamFront(surf, H, y, side) - r : discFitRows(surf, a, b, y, r, side);
  FS_ADD(FS_CYC_FIT, c0); FS_CNT(FS_FITS, 1); FS_CNT(FS_FIT_ROWS, b >= a ? b - a + 1 : 0);
  return u;
}
// A lower bound of discFit without its roots: every row's root is at most r (rounded up to r1 here), so each row's
// term side * surf - root is at least side * surf - r1 (rounding is monotone), and so is their minimum. Lets stepFizz
// skip discFit for a bubble far from the surface: f.x <= low - FOAM_CATCH implies f.x <= discFit - FOAM_CATCH.
static inline float discFitLow(const float *surf, int H, float y, float r, int side) {
  const int a = (int)fmx(0, fceil(y - r)), b = (int)fmn(H - 1, ffloor(y + r));
  if (a > b) return -INFINITY;   // discFit takes another path there: no bound
  const float r1 = r + r * 1e-6f;   // >= the float above r, >= any rounded root of r * r - dy * dy
  float u = INFINITY;
  for (int iy = a; iy <= b; iy++) u = fmn(u, side * surf[iy] - r1);
#ifdef FIZZ_BOUND_CHECK
  { const float e = discFit(surf, H, y, r, side); fbcCheck(u <= e, "discFitLow <= discFit", u, e); }
#endif
  return u;
}
// The foam's work space, one per tube (PSRAM, render_init): the parked bubbles (settleFoam) or touchesFoam's candidates
// (stepFizz) as a slot list with each one's fizzR, in a grid over (u = side * x, y) so a pair test only visits bubbles
// within reach: the foam lines the surface front across the whole bore and packs back from it in layers, and the free
// bubbles fill the tube behind it. The grid holds each slot at the (u, y) it had when it was built (u0, y0); `drift`
// bounds how far any has moved since, so a query widened by it still finds every bubble a pair test could accept: what
// it leaves out is farther than the contact distance m on one axis alone, where every test it would have taken fails.
// Each pass visits what it did before, in the same order: the results are bit-identical to the all-pairs scans.
// `order` (the packing sweep order) is kept from step to step: it is re-sorted, not rebuilt from slot order.
#define FOAM_CELLS 1024   // grid cells (u x y) at most: the u cells widen past it
#define FOAM_BRUTE 8      // up to this many bubbles a grid costs more than it saves: every pass scans them all
#ifndef FOAM_BRUTE_V
#define FOAM_BRUTE_V 24   // the vertical packing's (3D tests, a gather per bubble and sweep: lcd316, stand pose, 2026-11-22)
#endif
struct FoamWork {
  int16_t order[FIZZ_POOL]; int nOrder;       // the packing sweep order (parked, front first), kept between steps
  int16_t list[FIZZ_POOL]; int nList;         // settleFoam: the parked in slot order; stepFizz: touchesFoam's candidates
  int16_t pos[FIZZ_POOL];                     // slot -> its index in order (packing sweep)
  int16_t next[FIZZ_POOL], head[FOAM_CELLS];  // the grid: per cell (row-major, nu a row) a linked list of slots, -1 ends
  uint32_t mark[(FIZZ_POOL + 31) / 32];       // one bubble's gathered partners: their sweep indices as bits
  uint8_t inOrder[FIZZ_POOL];                 // slot kept in order from the last step (settleFoam, cleared after use)
  float R[FIZZ_POOL];                         // fizzR per slot of list: only bounds the reach (rMax); the tests call fizzR,
                                              // whose products fuse into their sums on the board as before
  float u0[FIZZ_POOL], y0[FIZZ_POOL];         // the slot's (u, y) at the grid's build
  // vertical watch (settleFoam vert): per parked slot the lowest endpoint target a move in the surface plane may give it
  // (eLo: min(uS - fizzSpeed dt, its target at the step's start)) and its u and body (y, z) at the step's start (its
  // move back and its move in the surface plane are bounded from there)
  float eLo[FIZZ_POOL], yS[FIZZ_POOL], zS[FIZZ_POOL];
  float uS[FIZZ_POOL];
  float LB[FIZZ_POOL], LBh[FIZZ_POOL];         // settleFoam (vertical), per parked slot: fizzEndLowBox's bound, its box's half size
  float rC[FIZZ_SIZES], aC[FIZZ_SIZES], iaC[FIZZ_SIZES];   // stepFizzVertical, per size class: r, the eroded radius a, 1 / a
  float uLo, invCu, invCy, cell;              // grid origin in u, 1 / cell size in u and y, cell size in y
  float uMin, uMax, drift, rMax;              // u extent of everything in it; bound on |u - u0|, |y - y0| (a bubble moving
                                              // farther is moved to its new cell); largest R
  int nu, ny, side; bool moved;               // nu 0: no grid (few bubbles); a bubble changed cells (a gather made before is stale)
};
// The cell of u / y, clamped to the grid (monotone in u / y; NaN: cell 0, no float-to-int conversion of it).
static inline int foamCell(float t, int n) { return t >= 0 ? (t < n - 1 ? (int)t : n - 1) : 0; }
static inline int foamCu(const FoamWork &w, float u) { return foamCell((u - w.uLo) * w.invCu, w.nu); }
static inline int foamCy(const FoamWork &w, float y) { return foamCell(y * w.invCy, w.ny); }
static inline void foamAdd(FoamWork &w, int s, float u, float y) {   // into the grid (nu > 0)
  w.u0[s] = u; w.y0[s] = y; const int c = foamCy(w, y) * w.nu + foamCu(w, u); w.next[s] = w.head[c]; w.head[c] = (int16_t)s;
}
// A grid over list[0, nList) at its current (u, y) (R set), or none for a few bubbles. Cells: the largest R + 0.5 high,
// so a contact reach spans about five; as wide, or wider when the foam is long. bd (vertical settleFoam): y is the
// physical row yc + body y (no display bias), else the Fizz row.
static void foamGridBuild(FoamWork &w, const Fizz *fz, int H, int side, bool moving, const FizzBody *bd = nullptr, float yc = 0) {
  w.side = side; w.drift = 0; w.rMax = 0; w.uMin = INFINITY; w.uMax = -INFINITY; w.moved = false;
  for (int i = 0; i < w.nList; i++) { const int s = w.list[i]; const float u = side * fz[s].x; w.rMax = fmx(w.rMax, w.R[s]); w.uMin = fmn(w.uMin, u); w.uMax = fmx(w.uMax, u); }
  if (w.nList <= (bd ? FOAM_BRUTE_V : FOAM_BRUTE)) { w.nu = 0; return; }
  w.cell = fmx(1, w.rMax + 0.5f); w.invCy = 1 / w.cell; w.drift = moving ? 0.5f * w.cell : 0;
  w.ny = (int)(H * w.invCy) + 2; if (w.ny > FOAM_CELLS / 4) w.ny = FOAM_CELLS / 4;
  const float span = w.uMax - w.uMin;
  if (!(span < 65536)) { w.nu = 0; return; }   // NaN or an absurd spread: every pass scans them all (the same answers)
  int nu = (int)(span * w.invCy) + 2;
  if (nu * w.ny > FOAM_CELLS) { nu = FOAM_CELLS / w.ny; w.invCu = (nu - 1) / (span + 1); } else w.invCu = w.invCy;
  w.nu = nu; w.uLo = w.uMin;
  for (int c = 0; c < nu * w.ny; c++) w.head[c] = -1;
  for (int i = w.nList - 1; i >= 0; i--) { const int s = w.list[i]; foamAdd(w, s, side * fz[s].x, bd ? yc + bd[s].y : fz[s].y); }
}
// Bubble s moved to (u, y) (settleFoam) past the drift bound from where the grid holds it: to its cell there.
static void __attribute__((noinline)) foamMove(FoamWork &w, int s, float u, float y) {
  int16_t *link = &w.head[foamCy(w, w.y0[s]) * w.nu + foamCu(w, w.u0[s])];
  while (*link != s) link = &w.next[*link];
  *link = w.next[s];
  foamAdd(w, s, u, y); w.moved = true;
}
// The grid cells within reach of (u, y): every bubble a contact test with one of radius r there can accept.
struct FoamRange { int u0, u1, y0, y1; };
static inline FoamRange foamRange(const FoamWork &w, float u, float y, float r) {
  const float reach = r + w.rMax + 0.5f + w.drift + 0.01f;   // >= any pair's m plus the drift, with a margin over rounding
  return {foamCu(w, u - reach), foamCu(w, u + reach), foamCy(w, y - reach), foamCy(w, y + reach)};
}
// A free bubble f (radius r) touching foam parked on `side` — not foam on the other edge, nor foam this tick is
// still to release (its life still carries the old side).
// Scans the candidates (stepFizz keeps them in the foam work space: every slot that is foam on `side` now, where it
// parked, which no foam leaves before settleFoam), only the cells within reach and nothing when the bubble is farther
// than any contact from all of them in u; others are skipped by the same test as before. The answer is an OR over that
// set, so the order of the scan does not matter.
FIZZ_IRAM static bool touchesFoam(const Tube &t, const FoamWork &w, const Fizz &f, float r, const Params &p, int side) {
  FS_CNT(FS_TOUCHES, 1);
  const float uq = side * f.x, reach = r + w.rMax + 0.5f + 0.01f;   // >= any candidate's m, with a margin far above float rounding
  if (uq + reach < w.uMin || uq - reach > w.uMax) return false;    // |dx| > m from all of them
  auto hit = [&](int j) {
    const Fizz &g = t.fizz[j];
    if (g.life * side <= 0) return false;
    const float m = r + fizzR(p, g.v) + 0.5f, dx = g.x - f.x, dy = g.y - f.y;   // fizzR here, not R: the same fused ops as before
    return fabsf(dx) < m && fabsf(dy) < m && dx * dx + dy * dy < m * m;
  };
  if (w.nu == 0) {
    FS_CNT(FS_TOUCH_SCAN, w.nList);
    for (int c = 0; c < w.nList; c++) if (hit(w.list[c])) return true;
    return false;
  }
  const FoamRange q = foamRange(w, uq, f.y, r);
  for (int cy = q.y0; cy <= q.y1; cy++)
    for (int cu = q.u0; cu <= q.u1; cu++)
      for (int j = w.head[cy * w.nu + cu]; j >= 0; j = w.next[j]) { FS_CNT(FS_TOUCH_SCAN, 1); if (hit(j)) return true; }
  return false;
}
// The vertical watch's contact of a free bubble f (body b, radius r) with the foam parked on `side` (docs/tilted-fizz-plan
// .md point 6): in 3D, along the tube and the body's (y, z), so bubbles at different depths do not touch; the candidates
// are touchesFoam's (the foam at the step's start, still foam there). The deepest contact (the smallest distance /
// contact distance; ties: the lowest slot), or -1: the same answer whatever order the grid visits them in. The grid holds
// display rows (the row bias in): its reach widens by the largest bias difference, bias2.
FIZZ_IRAM static int foamContactV(const Tube &t, const FoamWork &w, const Fizz &f, const FizzBody &b, float r, const Params &p, int side, float bias2) {
  const float uq = side * f.x, reach = r + bias2 + w.rMax + 0.5f + 0.01f;
  if (uq + reach < w.uMin || uq - reach > w.uMax) return -1;
  int best = -1; float bd2 = 0, bm2 = 1;
  auto hit = [&](int j) {
    const Fizz &g = t.fizz[j];
    if (g.life * side <= 0) return;
    const FizzBody &q = t.body[j];
    const float m = r + fizzR(p, g.v) + 0.5f, dx = f.x - g.x, dy = b.y - q.y, dz = b.z - q.z;
    if (!(fabsf(dx) < m && fabsf(dy) < m && fabsf(dz) < m)) return;
    const float d2 = dx * dx + dy * dy + dz * dz, m2 = m * m;
    if (!(d2 < m2)) return;
    const float l = d2 * bm2, rr = bd2 * m2;
    if (best < 0 || l < rr || (l == rr && j < best)) { best = j; bd2 = d2; bm2 = m2; }
  };
  if (w.nu == 0) { for (int c = 0; c < w.nList; c++) hit(w.list[c]); return best; }
  const FoamRange q = foamRange(w, uq, f.y, r + bias2);
  for (int cy = q.y0; cy <= q.y1; cy++)
    for (int cu = q.u0; cu <= q.u1; cu++)
      for (int j = w.head[cy * w.nu + cu]; j >= 0; j = w.next[j]) hit(j);
  return best;
}
// Respawn x in the liquid of the bubble's (new) row: at < 0 random, 0 just inside the time edge, > 0 just
// inside the home edge (the side the flow comes from). See sim stepFizz respawn.
static void __attribute__((noinline)) fizzRespawnX(const Tube &t, const Params &p, Fizz &f, int at) {   // births / respawns: rare, flash
  const float r = fizzR(p, f.v);
  const float lo = -discFit(t.fizzSurfL, t.H, f.y, r, -1) + FOAM_CATCH, hi = discFit(t.fizzSurf, t.H, f.y, r, 1) - FOAM_CATCH;
  f.x = hi <= lo ? (lo + hi) / 2 : at < 0 ? lo + frand() * (hi - lo) : at > 0 ? lo : hi;
}
// Spring (fizzSource 1): a new size and depth, born at the spring — fizzSourceY across the bore (whole disc
// inside), fizzSourceX along that row's liquid (between the surfaces, as a respawn) as it sits at home, so
// fizzShift px back in a slug that slid away — each axis jittered by up to ±fizzSourceSpread px, kept in the
// liquid. See sim springSpawn.
static void __attribute__((noinline)) springSpawn(const Tube &t, const Params &p, Fizz &f) {
  f.v = fizzV(); f.z = fizzZ(); f.life = 0;
  const float r = fizzR(p, f.v), s = p.fizzSourceSpread, lo = fizzWall(p) + r, hi = t.H - lo;
  f.y = hi <= lo ? t.H / 2.0f : clampf(lo + p.fizzSourceY * (hi - lo) + (2 * frand() - 1) * s, lo, hi);
  const float xl = -discFit(t.fizzSurfL, t.H, f.y, r, -1) + FOAM_CATCH, xh = discFit(t.fizzSurf, t.H, f.y, r, 1) - FOAM_CATCH;
  f.x = xh <= xl ? (xl + xh) / 2 : clampf(xl + p.fizzSourceX * (xh - xl) - t.fizzShift + (2 * frand() - 1) * s, xl, xh);
}
// Scattered birth: a new size and depth anywhere in the liquid. See sim stepFizz scatter.
static void __attribute__((noinline)) fizzScatter(const Tube &t, const Params &p, Fizz &f) {
  f.life = 0; f.v = fizzV(); f.y = fizzSpawnY(p, t.H, f.v); fizzRespawnX(t, p, f, -1); f.z = fizzZ();
}
// A spring's bubble leaving or popping: its slot goes idle until the cadence fills it.
static inline void fizzFree(Fizz &f) { f.v = 0; f.life = 0; }
// This spring birth in tube t comes from the spring itself (covered by the liquid), not scattered. See sim springBirth.
static inline bool springBirth(const Tube &t) { return t.springScatter <= 0 || frand() >= t.springScatter; }
// The vertical watch's births and geometry (docs/tilted-fizz-plan.md points 3-5; see FizzBody). The Fizz row is derived
// from the physical y: f.y = yc + clamp(y + bias, -a, a), yc = (H - 1) / 2 (boreR's row centres; the lens stays in the
// render, which reads f.y as before), a = R - r, bias the bubble's stable display-row offset (fizzRowBias: a rope is not
// ruler-straight; display only, never in the body); the tint level from z: f.z = the FIZZ_DEPTHS level centre of
// (a - z) / 2a (0 at the front glass, 1 at the back). A birth needs room: a size that does not fit the bore (a <= 0) or a
// row without a span of the column between its surfaces (fizzSpanV) is not born: the slot stays idle, fizzBlocked
// counts it. See sim fizzDisc32 / scatterV / springV.
#define FIZZ_KW 0.6f         // wall mobility: a bubble pressed on the glass slides along it at FIZZ_KW x its free rise (one documented constant)
#define FIZZ_STIR 3.0f       // stirring: agitation 1 kicks a bubble across the bore by up to FIZZ_STIR x fizzSpeed x dt a step (zero mean)
#define FIZZ_ROW_BIAS 0.75f  // design px: the largest display-row offset of a bubble (x the tube's px scale)
#define FIZZ_WALL_TOL 1e-3f  // px: a body this close to its eroded circle counts as on the wall (the held contact's correction)
#define FIZZ_END_BISECT 6    // settleFoam: halvings of a move in the surface plane that would sink a bubble's endpoint too fast
#ifndef FIZZ_PARK_HOOK
#define FIZZ_PARK_HOOK(t, k, u, uc) ((void)0)   // host tests: a bubble k of tube t parks at u, its zone from uc - FOAM_CATCH
#endif
#ifndef FIZZ_BIRTH_HOOK
#define FIZZ_BIRTH_HOOK(t, k) ((void)0)         // host tests: slot k of tube t was just born (fizzScatterV / springSpawnV)
#endif
#ifndef FIZZ_HELD_HOOK
#define FIZZ_HELD_HOOK(t, k, dx) ((void)0)      // host tests: free bubble k held by the foam, moved dx along the tube by it
#endif
#ifndef FIZZ_PACK_HOOK
#define FIZZ_PACK_HOOK(t, k, j, kind) ((void)0) // host tests: settleFoam (vertical) moves foam k for j (kind 0 parting in the plane, 1 waits behind it, 2 aside for held arrival j)
#endif
#ifndef FIZZ_PHASE_HOOK
#define FIZZ_PHASE_HOOK(t, ph) ((void)0)        // host tests: stepFizzVertical's phase ph done (0 the bubbles, 1 births, 2 foam)
#endif
#ifndef FIZZ_PLACE_HOOK
#define FIZZ_PLACE_HOOK(t, s) ((void)0)         // host tests: settleFoam places slot s (its cost: placements per step)
#endif
#define FOAM_PUSH 0.35355339f  // vertical packing: a contact parts a bubble in the surface plane at most FOAM_PUSH x its own rise
                               // U_i dt a step: an arrival under a resident, each moves U sin(phi) cos(phi) / (1 + sin^2(phi)),
                               // at most U / (2 sqrt 2) (docs/tilted-fizz-surface-model.md)
#define FOAM_SEAT 0.5f         // px: a foam bubble this close to its endpoint target is seated (at the surface: a resident)
#ifndef FOAM_MONO
#define FOAM_MONO 0.82f        // vertical: a surface's monolayer capacity, foam sum r^2 <= FOAM_MONO R^2 (~0.82 (R / r)^2 bubbles,
                               // docs/tilted-fizz-surface-model.md); an arrival past it bursts (fizzBurst), nothing layers
#endif
#define FOAM_GAP 0.01f       // vertical packing: pairs pushed to m + FOAM_GAP and tested at < m, so a contact a sweep left is never decided by rounding
static inline float fizzYc(int H) { return (H - 1) * 0.5f; }
// The level is floor(4 q) of q = (a - z) / 2a (clamped): q >= 1/4, 1/2, 3/4 where a - z >= a / 2, a, 3a / 2. Where a - z is
// clear of every threshold by a relative 1e-5 (far above the quotient's rounding, 6e-8) the comparisons give the
// quotient's level without the division (a call on the S3); near one, the division as before. Bit for bit the same.
static inline float fizzLevelOf(float z, float a) {
  const float x = a - z;
  if (a > 0 && x == x) {
    const float t1 = 0.5f * a, t3 = 1.5f * a;
    int l = -1;
    if (x < t1 * (1 - 1e-5f)) l = 0;
    else if (x > t1 * (1 + 1e-5f) && x < a * (1 - 1e-5f)) l = 1;
    else if (x > a * (1 + 1e-5f) && x < t3 * (1 - 1e-5f)) l = 2;
    else if (x > t3 * (1 + 1e-5f)) l = 3;
    if (l >= 0) return (l + 0.5f) * (1.0f / FIZZ_DEPTHS);
  }
  return (fizzLevel(x / (2 * a)) + 0.5f) * (1.0f / FIZZ_DEPTHS);
}
// The stable display-row offset of the bubble in slot k with size v: a hash of both, in [-bias0, bias0).
static inline float fizzRowBias(int k, float v, float bias0) {
  uint32_t h = (uint32_t)k * 0x9E3779B1u + (uint32_t)fizzClass(v) * 0x85EBCA77u;
  h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12;
  return ((h >> 8) * (1.0f / 16777216) * 2 - 1) * bias0;
}
static inline float fizzBias0(const Tube &t) { return FIZZ_ROW_BIAS * TUBE_PX_SCALE(t.idx); }
static inline float fizzRowOf(int H, float y, float a, float bias) { return fizzYc(H) + clampf(y + bias, -a, a); }
// (fizzSinCos: lid_law.h, with the foam's pf under the lid)
// A point uniform over the disc of radius a > 0 without rejection: rho = a sqrt(u), phi = 2 pi v (two draws).
static void fizzDisc(float a, float &y, float &z) {
  const float rho = a * sqrtExact(frand()), phi = 6.28318531f * frand();
  float s, c; fizzSinCos(phi, s, c);
  y = rho * c; z = rho * s;
}
// The column's span on row y for a bubble of radius r: centres with the whole disc FOAM_CATCH inside both surfaces.
// False: none (a short column, a steep or curved profile pinching the row).
static inline bool fizzSpanV(const Tube &t, float y, float r, float &lo, float &hi) {
  if (t.surfH != t.H) { lo = hi = 0; return false; }   // no surfaces of these rows drawn yet
  lo = -discFit(t.fizzSurfL, t.H, y, r, -1) + FOAM_CATCH; hi = discFit(t.fizzSurf, t.H, y, r, 1) - FOAM_CATCH;
  return hi > lo;
}
// Scattered birth into slot k: a new size, uniform over the bore's cross-section, x in its row's span: at < 0 random,
// 0 at the time edge's end, > 0 at the home edge's (the side the rise comes from). False: postponed (idle slot).
static bool __attribute__((noinline)) fizzScatterV(Tube &t, const Params &p, Fizz &f, FizzBody &b, int k, int at) {
  f.life = 0; f.v = fizzV();
  const float r = fizzR(p, f.v), a = boreR(p) - r;
  if (!(a > 0)) { f.v = 0; t.fizzBlocked++; return false; }
  float y, z; fizzDisc(a, y, z);
  b.y = y; b.z = z; b.contact = 0;
  f.y = fizzRowOf(t.H, y, a, fizzRowBias(k, f.v, fizzBias0(t))); f.z = fizzLevelOf(z, a);
  float lo, hi;
  if (!fizzSpanV(t, f.y, r, lo, hi)) { f.v = 0; t.fizzBlocked++; return false; }
  f.x = at < 0 ? lo + frand() * (hi - lo) : at > 0 ? lo : hi;
  FIZZ_BIRTH_HOOK(t, k);
  return true;
}
// Spring birth into slot k: at a fixed depth, z = 0 (no depth param: the bore's mid-plane), across at fizzSourceY of the
// eroded disc's diameter; y and z each jittered by up to +-fizzSourceSpread px and pulled back radially into the disc;
// x as springSpawn, inside its row's span. The spring's dry test (stepFizzVertical) uses the same point. False:
// postponed (idle slot).
static bool __attribute__((noinline)) springSpawnV(Tube &t, const Params &p, Fizz &f, FizzBody &b, int k) {
  f.v = fizzV(); f.life = 0;
  const float r = fizzR(p, f.v), a = boreR(p) - r, s = p.fizzSourceSpread;
  if (!(a > 0)) { f.v = 0; t.fizzBlocked++; return false; }
  float y = (2 * p.fizzSourceY - 1) * a + (2 * frand() - 1) * s;
  float z = (2 * frand() - 1) * s;
  const float d2 = y * y + z * z;
  if (d2 > a * a) { const float q = a / sqrtExact(d2); y = y * q; z = z * q; }
  b.y = y; b.z = z; b.contact = 0;
  f.y = fizzRowOf(t.H, y, a, fizzRowBias(k, f.v, fizzBias0(t))); f.z = fizzLevelOf(z, a);
  float xl, xh;
  const bool span = fizzSpanV(t, f.y, r, xl, xh);
  const float jx = (2 * frand() - 1) * s;
  if (!span) { f.v = 0; t.fizzBlocked++; return false; }
  f.x = clampf(xl + p.fizzSourceX * (xh - xl) - t.fizzShift + jx, xl, xh);
  FIZZ_BIRTH_HOOK(t, k);
  return true;
}
// The bodies, once they do not describe this geometry (the first vertical step or render, a change of the tube's rows,
// glassWall, fizzSize or fizzSizeVar, a return from the landscape kernel): bodies of an earlier vertical geometry keep
// their continuous (y, z), others (none yet, the landscape's rows) start from the row and the tint level's depth; then
// a centre outside the eroded disc is pulled radially onto it, and a size that no longer fits is retired (idle slot,
// counted in fizzBlocked). Row and tint level derived again; contact free (the next step finds the wall). No draws.
static void __attribute__((noinline)) fizzBodiesFor(Tube &t, const Params &p) {
  const float R = boreR(p);
  if (t.bodyH == t.H && t.bodyR == R && t.bodySize == p.fizzSize && t.bodyVar == p.fizzSizeVar) return;
  const bool kept = t.bodyH != 0;   // bodies of a vertical geometry: continuous
  const float yc = fizzYc(t.H), bias0 = fizzBias0(t);
  for (int k = 0; k < t.fizzN; k++) {
    Fizz &f = t.fizz[k]; FizzBody &b = t.body[k];
    if (f.v == 0) { b.y = b.z = 0; b.contact = 0; continue; }
    const float a = R - fizzR(p, f.v);
    if (!kept) { b.y = f.y - yc; b.z = a * (1 - 2 * f.z); }
    b.contact = 0;
    if (!(a > 0)) { fizzFree(f); b.y = b.z = 0; t.fizzBlocked++; continue; }
    const float d2 = b.y * b.y + b.z * b.z;
    if (d2 > a * a) { const float q = a / sqrtExact(d2); b.y = b.y * q; b.z = b.z * q; }
    f.y = fizzRowOf(t.H, b.y, a, fizzRowBias(k, f.v, bias0)); f.z = fizzLevelOf(b.z, a);
  }
  t.bodyH = t.H; t.bodyR = R; t.bodySize = p.fizzSize; t.bodyVar = p.fizzSizeVar;
}
// The endpoint rule (docs/tilted-fizz-plan.md "Exact endpoint rule"; one helper set, see sim fizzEndK32 / fizzEndSupport32).
// Side s (+1 time edge, -1 home edge) in outward u = s x: the surface profile S (fizzSurf / fizzSurfL, u = s S) and the
// local positive stroke width B (strokeR / strokeL, canvas px, 0 where no concave band is drawn), both published by
// drawTube for the frame the step reads. k: the bubble's endpoint coefficient, 1 on the front glass, fading over at most
// B0 + r of depth (B0 the band at its row), 0 from mid-bore back; L = S + k B the local contact boundary; P =
// r max(0.3, 1 - B / 2r) the leading rim's allowed protrusion past it.
static inline float rowLerp(const float *v, int H, float y) {   // v at float row y (foamFront without the side)
  const float yc = clampf(y, 0, H - 1); const int i = (int)ffloor(yc), j = i + 1 < H ? i + 1 : H - 1;
  return v[i] + (v[j] - v[i]) * (yc - i);
}
static inline float fizzEndK(float y, float z, float a, float r, float B0) {
  const float zc = sqrtExact(fmx(0, a * a - y * y)), d = zc - z, w = fmn(zc, B0 + r);
  if (!(w > 1e-4f)) return 0;
  const float tt = clampf(1 - d / w, 0, 1);
  return tt * tt * (3 - 2 * tt);
}
// Desk view (docs/tilted-fizz-deskview.md "Fizz"): under the lid the time edge's S is the front contact line and B (its rows through the glass)
// the lid's height (S + B the back line), so L = S + k B with k = clamp((z_R - z) / 2 z_R, 0, 1), z_R = sqrt(R^2 - y^2) of
// the un-eroded bore R, is the level line at the body's depth: 0 on the front glass, 1 on the back. P = r pf (FizzLid).
static inline float fizzLidK(float y, float z, float R) {
  const float zR = sqrtExact(fmx(0, R * R - y * y));
  if (!(zR > 0)) return 0;
  return clampf((zR - z) / (2 * zR), 0, 1);
}
// The endpoint coefficient on side s of a body (y, z) on display row yr: the lid's (l on, the time edge), else fizzEndK
// with the band B at the row.
static inline float fizzEndKS(const FizzLid *l, int s, float y, float z, float a, float r, const float *B, int H, float yr) {
  return l && l->on && s > 0 ? fizzLidK(y, z, l->R) : fizzEndK(y, z, a, r, rowLerp(B, H, yr));
}
// Side s's protrusion rule for the support: the lid (P = r pf, the same on every row, signed), or nullptr: the band rule
// (P = r max(0.3, 1 - B / 2r)). The flag is the pointer (pf may be any sign).
static inline const FizzLid *fizzEndLp(const FizzLid *l, int s) { return l && l->on && s > 0 ? l : nullptr; }
// The rim's protrusion on a row of stroke b (inv2r = 1 / 2r): the lid's r pf, else the band's r max(0.3, 1 - b / 2r).
static inline float fizzEndP(float r, float b, float inv2r, const FizzLid *lp) { return lp ? r * lp->pf : r * fmx(0.3f, 1 - b * inv2r); }
// What side s's target may sit below every row's s S - h (the skips by s S - r, discFitLow, the least row): the lid's
// -P when negative, plus FIZZ_END_SLACK over the support's rounding; 0 for P >= 0 (the band rule: P >= 0.3 r).
#define FIZZ_END_SLACK 1e-2f
static inline float fizzEndNegP(const FizzLid *l, int s, float r) { return l && l->on && s > 0 && l->pf < 0 ? -r * l->pf + FIZZ_END_SLACK : 0.0f; }
// A bubble's own lid (floating foam, fizzFloat; sim fizzLidV32): its size class's park position pf(b_k) (l->pfK, drawTube's
// fizzFloatFrame), as a copy in tmp; l itself without the table (fizzFloat 0: every class's pf is the lid's).
static inline const FizzLid *fizzLidV(const FizzLid *l, float v, FizzLid &tmp) {
  if (!l || !l->pfK) return l;
  tmp = *l; tmp.pf = l->pfK[fizzClass(v)]; return &tmp;
}
// The lid's rule from the frame's T, tau (signed), delta (fizzSinCos: the sim's float32 port gives the same bits; once a
// frame): pf through the flat surface (lid_law.h lidFoamPf), tanT the level plane's slope.
// foam: lidFoam's values for the drawn foam (the surface image: docs/fizz-meniscus/model.md), kept by the caller in FizzLook
// (a bigger Tube changes the code of every tubes[idx] in IRAM).
static FizzLid fizzLidOf(float T, float tau, float delta, float R, LidFoam &foam) {
  if (!(T > 0)) { foam = {0, 1, 0, 0, 0}; return {false, 0, 0, 0}; }
  float st, ct; lidSinCosS(tau, st, ct);   // tau signed (< 0 forward); |delta| <= 75 deg
  foam = lidFoam(tau, delta);
  return {true, R, foam.pf, st / ct};
}
// Floating foam (docs/fizz-meniscus/brief-impl2.md; sim fizzFloatB32): a bubble of radius r px's effective Bond number
// min(10, fizzFloat (r_mm / capLength)^2), r_mm = r x the liquid's mm per px (DESIGN_MM_PER_PX / PX_SCALE_FIZZ).
#define FIZZ_MM_PX (DESIGN_MM_PER_PX / PX_SCALE_FIZZ)
static inline float fizzFloatB(const Params &p, float r) {
  const float x = (r * FIZZ_MM_PX) / fmx(0.1f, p.capLength), b = p.fizzFloat * (x * x);
  return b < LID_FLOAT_BMAX ? b : LID_FLOAT_BMAX;
}
// Once a frame (drawTube, after fizzLidOf): the size classes' shapes when their inputs changed (sim fizzFloatCls32: v_k
// as fizzV draws it, r_k = fizzR), lidFoam's pose constants, and under the lid each class's pf(b_k) (lid.pfK; none:
// fizzFloat 0, every class the lid's pf, as before). Pinned (no fused multiply-add): the host checks' sim values.
static void __attribute__((noinline, optimize("fp-contract=off"))) fizzFloatFrame(FizzLook &fl, const Params &p, const LidFoam &lf, FizzLid &lid) {
  if (!(fl.flValid && fl.flKey[0] == p.fizzFloat && fl.flKey[1] == p.fizzSize && fl.flKey[2] == p.fizzSizeVar && fl.flKey[3] == p.capLength)) {
    fl.flValid = true; fl.flKey[0] = p.fizzFloat; fl.flKey[1] = p.fizzSize; fl.flKey[2] = p.fizzSizeVar; fl.flKey[3] = p.capLength;
    fl.flOn = p.fizzFloat > 0;
    for (int k = 0; k < FIZZ_SIZES; k++) fl.flCls[k] = lidFloatShape(fl.flOn ? fizzFloatB(p, fizzR(p, 0.5f + (k + 0.5f) * (1.0f / FIZZ_SIZES))) : 0.0f);
  }
  fl.lfF = lf;
  if (lid.on && fl.flOn) { for (int k = 0; k < FIZZ_SIZES; k++) fl.flPfK[k] = lidFloatPf(lf, fl.flCls[k]); lid.pfK = fl.flPfK; }
  else lid.pfK = nullptr;
}
// Desk view (docs/fizz-meniscus/model.md; sim fizzLidF32): the share of a bubble drawn at x (radius r, its row's front line
// S) that is its image through the surface, the drawn disc's area above S: C(q) = 1/2 + 2q/pi + (1/2 - 2/pi) q^3,
// q = (x - S) / r (0 at q <= -1, 1 at q >= 1). One division.
static inline __attribute__((always_inline)) float fizzLidF(float x, float S, float r) {
#ifdef FIZZ_MENISCUS_OFF   // the parity check's control (tools/test_compare_device.py): the surface image off
  return 0;
#endif
  const float q = (x - S) / r;
  if (!(q > -1)) return 0;
  if (q >= 1) return 1;
  return clampf((0.5f + q * 0.636619772f) + ((q * q) * q) * -0.136619772f, 0, 1);
}
// The drawn squash at share f, 1 + (sq - 1) f in 1 / 16384 (BubblePlan::qt of an analytic bubble), at least 1.
static inline __attribute__((always_inline)) int fizzLidSqQ(float sq, float f) {
  const float v = 1 + (sq - 1) * f;
  const int q = (int)ffloor(v * 16384 + 0.5f);
  return q > 1 ? q : 1;
}
// Whole-disc support of a bubble of radius r at display row yr: uc = min over its rows of L - h (its rim reaches L: the
// endpoint zone starts FOAM_CATCH short of it), ut = min of L + P - h (where its centre parks), h the footprint's axial
// half chord at the row. The footprint: r along the tube, ry across (rows yr +- ry), h = sqrt(r^2 - (m dy)^2), m = r /
// ry: the stepper's is the physical circle (fizzEndSupport: ry = r, m = 1, the discFit footprint), the render's the
// disc as drawn, squashed across by the lens (fizzEndClampX). A disc between two rows: the centre row's interpolation.
// lp (the lid, fizzEndLp): P = r lp->pf on every row.
FIZZ_IRAM static void fizzEndSupportE(const float *S, const float *B, int H, int s, float yr, float r, float ry, float m, float k, float &uc, float &ut,
                                      const FizzLid *lp = nullptr) {
  const int a0 = (int)fmx(0, fceil(yr - ry)), b0 = (int)fmn(H - 1, ffloor(yr + ry));
  const float inv2r = 0.5f / r;
  if (a0 > b0) {
    const float Bc = rowLerp(B, H, yr);
    uc = foamFront(S, H, yr, s) + k * Bc - r; ut = uc + fizzEndP(r, Bc, inv2r, lp);
    return;
  }
  float c = INFINITY, t = INFINITY;
  if (lp) {
    const float P = r * lp->pf;
    for (int iy = a0; iy <= b0; iy++) {
      const float dy = (iy - yr) * m, h = sqrtExact(fmx(0, r * r - dy * dy)), L = s * S[iy] + k * B[iy];
      c = fmn(c, L - h); t = fmn(t, L + P - h);
    }
  } else {
    for (int iy = a0; iy <= b0; iy++) {
      const float dy = (iy - yr) * m, h = sqrtExact(fmx(0, r * r - dy * dy)), L = s * S[iy] + k * B[iy];
      c = fmn(c, L - h); t = fmn(t, L + fizzEndP(r, B[iy], inv2r, nullptr) - h);
    }
  }
  uc = c; ut = t;
}
static inline void fizzEndSupport(const float *S, const float *B, int H, int s, float yr, float r, float k, float &uc, float &ut, const FizzLid *lp = nullptr) {
  fizzEndSupportE(S, B, H, s, yr, r, r, 1, k, uc, ut, lp);
}
// Lower bounds lc <= uc, lt <= ut of the stepper's endpoint support of a body (y, z) (k from it, as fizzEndK) on display
// row yr, without the support's roots: a row's half chord sqrt(r^2 - dy^2) is at most r - dy^2 / 2r, so each row's term
// is at least L (+ P) - r + dy^2 / 2r. Less FIZZ_END_SLACK, far above the float rounding of either side (coordinates of
// a few thousand px at most; this k's last bit against the caller's), their minima bound the support's. A caller whose
// decision a bound settles skips the support (the same answers, bit for bit), otherwise it computes it as before. No rows
// (the support's centre-row path) or no radius: -inf (no bound). Its own function: none of its roundings reach a caller.
// kOut: its k (fizzEndKS), for the caller's support (the same k bit for bit, whatever a compiler contracts: review 4).
static void __attribute__((noinline)) fizzEndLow(const float *S, const float *B, int H, int s, float y, float z, float a, float yr, float r,
                                                 float &lc, float &lt, const FizzLid *lid = nullptr, float *kOut = nullptr) {
  const float k = fizzEndKS(lid, s, y, z, a, r, B, H, yr);
  if (kOut) *kOut = k;
  const int a0 = (int)fmx(0, fceil(yr - r)), b0 = (int)fmn(H - 1, ffloor(yr + r));
  if (a0 > b0 || !(r > 0)) { lc = lt = -INFINITY; return; }
  const float inv2r = 0.5f / r; const FizzLid *const lp = fizzEndLp(lid, s);
  float c = INFINITY, t = INFINITY;
  for (int iy = a0; iy <= b0; iy++) {
    const float dy = iy - yr, q = dy * dy * inv2r - r, L = s * S[iy] + k * B[iy];
    c = fmn(c, L + q); t = fmn(t, L + fizzEndP(r, B[iy], inv2r, lp) + q);
  }
  lc = c - FIZZ_END_SLACK; lt = t - FIZZ_END_SLACK;
#ifdef FIZZ_BOUND_CHECK
  { float uc, ut; fizzEndSupport(S, B, H, s, yr, r, k, uc, ut, lp); fbcCheck(lc <= uc, "fizzEndLow lc <= uc", lc, uc); fbcCheck(lt <= ut, "fizzEndLow lt <= ut", lt, ut); }
#endif
}
// fizzEndLow's lt over a whole box: a bound <= the stepper's endpoint target ut of every body (y, z) with |y - y0|,
// |z - z0| <= h on any display row yr in [fizzRowOf(y0 - h), fizzRowOf(y0 + h)] (row bias `bias`): k at least its least
// value over the box (kLo: the circle's depth zc and the fade's width w bounded over the box's y, the ramp's B0 over its
// rows; a fade narrower than half a px: 0), every row's half chord at most r - dmin^2 / 2r (dmin: the row's distance to
// the rows' interval). Margins far above the rounding of either side. settleFoam takes it once a step per parked bubble
// for every placement inside its in-plane bound (FOAM_PUSH U_i dt), instead of a bound per placement. -inf: none (a
// bubble under 1 px, a row interval off the tube).
static float __attribute__((noinline)) fizzEndLowBox(const float *S, const float *B, int H, int s, float y0, float z0, float h, float a, float r,
                                                     float bias, const FizzLid *lid = nullptr) {
  const float yLo = y0 - h, yHi = y0 + h, zLo = z0 - h, rLo = fizzRowOf(H, yLo, a, bias) - 1e-3f, rHi = fizzRowOf(H, yHi, a, bias) + 1e-3f;
  if (!(a > 0) || !(r >= 0.5f) || !(rLo >= 0) || !(rHi <= H - 1)) return -INFINITY;   // r >= 0.5: every row interval of 2r holds a row
  const int a0 = (int)fmx(0, fceil(rLo - r)), b0 = (int)fmn(H - 1, ffloor(rHi + r));
  if (a0 > b0) return -INFINITY;
  // kLo: d = zc - z at most zcMax - zLo, w = min(zc, B0 + r) at least min(zcMin, B0min + r)
  const float ay = yLo <= 0 && yHi >= 0 ? 0 : fmn(fabsf(yLo), fabsf(yHi)), by = fmx(fabsf(yLo), fabsf(yHi));
  const float zcMax = sqrtExact(fmx(0, a * a - ay * ay)) * (1 + 1e-5f) + 1e-3f, zcMin = sqrtExact(fmx(0, a * a - by * by)) * (1 - 1e-5f) - 1e-3f;
  float B0 = INFINITY, bad = 0;   // B0: the least stroke of the rows rowLerp reads over [rLo, rHi]
  for (int iy = (int)ffloor(rLo), j = (int)fmn(H - 1, fceil(rHi)); iy <= j; iy++) B0 = fmn(B0, B[iy]);
  const float wMin = fmn(zcMin, B0 + r) * (1 - 1e-5f) - 1e-3f;
  float kLo = 0;
  const FizzLid *const lp = fizzEndLp(lid, s);
  if (lp) {   // the lid: k = 1/2 - z / 2 z_R is least at the box's deepest-front z (zHi) and, for zHi >= 0, the least z_R
    const float zHi = z0 + h, RR = lid->R * lid->R;
    const float zRLo = sqrtExact(fmx(0, RR - by * by)) * (1 - 1e-5f) - 1e-3f, zRHi = sqrtExact(fmx(0, RR - ay * ay)) * (1 + 1e-5f) + 1e-3f;
    if (zHi < 0) kLo = fmx(0, fmn(1, 0.5f - zHi / (2 * zRHi)) - 1e-5f);
    else if (zRLo >= 0.5f) kLo = fmx(0, fmn(1, 0.5f - zHi / (2 * zRLo)) - 1e-5f);
  } else if (wMin >= 0.5f) {
    const float tt = clampf(1 - fmx(0, zcMax - zLo) / wMin, 0, 1);
    kLo = fmx(0, tt * tt * (3 - 2 * tt) - 1e-5f);
  }
  const float inv2r = 0.5f / r;
  float t = INFINITY;
  for (int iy = a0; iy <= b0; iy++) {
    const float d = iy < rLo ? rLo - iy : iy > rHi ? iy - rHi : 0, b = B[iy];
    t = fmn(t, s * S[iy] + (b >= 0 ? kLo : 1) * b + fizzEndP(r, b, inv2r, lp) - r + d * d * inv2r);
    bad = b == b ? bad : 1;
  }
  return bad ? -INFINITY : t - FIZZ_END_SLACK;
}
int fizzBlocked(int idx) {
#if TUBE_COUNT == 3
  if (idx == 2 && !tubeS) return 0;
#endif
  return (int)tubeAt(idx).fizzBlocked;
}
// Bubbles a column of `len` px holds: fizzCount is a full tube's, up to doubled by shaking; past the fixed pool it
// is capped and reported (fizzOverflow). See sim fizzWant.
static int fizzWant(const Params &p, float len, float agitation) {
  int want = (int)ffloor(p.fizzCount * (len / L) * (1 + (agitation < 0.05f ? 0 : agitation))); if (want < 0) want = 0;
  if (want > FIZZ_POOL) { atomicMax(fizzOverflowPeak, want); want = FIZZ_POOL; }
  return want;
}
// A spring fills its pool at its cadence instead, up to the same count (stepFizz).
void Tube::ensureFizz(const Params &p, float len, float agitation) {
  fizzLen = len;
  if (p.fizzSource == 1) return;
  const int want = fizzWant(p, len, agitation);
  if (p.vertical) {   // the vertical watch: (y, z) uniform over the bore's disc, x in its row's span (fizzScatterV; idle: the step tries again)
    fizzBodiesFor(*this, p);
    while (fizzN < want) {
      const int k = fizzN++; Fizz &f = fizz[k]; FizzBody &b = body[k];
      f = {0, 0, 0, 0, 0}; b = {0, 0, 0, {0, 0, 0}};
      fizzScatterV(*this, p, f, b, k, -1);
    }
  }
  while (fizzN < want) { float v = fizzV(); fizz[fizzN++] = { frand() * len, fizzSpawnY(p, H, v), v, 0, fizzZ() }; }
  fizzN = want;
}
// The vertical watch's drain (docs/tilted-fizz-surface-model.md "Drain"): foam is a film the liquid holds. A bubble the
// liquid left (stranded: its endpoint target sank more than its radius below where its rise step could follow it, or
// the tube emptied) or one arriving at a full monolayer (FOAM_MONO) bursts: it starts its pop (the last FOAM_POP_T s the
// render presents; a pop already under way keeps its own) on its foam side, else on s, and leaves the packing and the
// contacts at once (FIZZ_C_BURST). See sim fizzBurst32.
static inline void fizzBurst(Fizz &f, FizzBody &b, int s) {
  const float l = fabsf(f.life);
  f.life = (f.life > 0 ? 1.0f : f.life < 0 ? -1.0f : (float)s) * (l > 0 && l < FOAM_POP_T ? l : FOAM_POP_T);
  b.contact = FIZZ_C_BURST;
}
// An empty tube (no column, fizzLen 0): every bubble is stranded; its pop runs out (shaking speeds it, as foam's), then
// its slot goes idle (a spring's trailing slots drop). No births, no motion. See sim fizzEmptyV.
static void __attribute__((noinline)) fizzEmptyV(Tube &t, float dt, float agitation, int side, bool spring) {
  const float agK = 1 + 3 * agitation;
  for (int k = 0; k < t.fizzN; k++) {
    Fizz &f = t.fizz[k]; FizzBody &b = t.body[k];
    if (f.v == 0) continue;
    if (!(b.contact & FIZZ_C_BURST)) fizzBurst(f, b, side);
    const float left = fabsf(f.life) - dt * agK;
    if (left > 0) f.life = f.life > 0 ? left : -left;
    else fizzFree(f);
  }
  if (spring) while (t.fizzN > 0 && t.fizz[t.fizzN - 1].v == 0) t.fizzN--;
}
// settleFoam (vertical), slot s (fz, bd its Fizz and body; w.R, yS, zS set): its box, the in-plane bound FOAM_PUSH U_i dt
// about where its step starts (U_i dt = k2 r^2, k2 = fizzSpeed dt / r_ref^2), and fizzEndLowBox's bound of its target
// over it. Out of settleFoam (IRAM): once a step per parked bubble.
static void __attribute__((noinline)) foamBox(FoamWork &w, const Fizz &f, const FizzBody &b, int s, const float *surf, const float *band, int H,
                                              int side, float R, float bias0, float k2, const FizzLid *lid) {
  const float r = w.R[s], h = FOAM_PUSH * (k2 * (r * r)) * (1 + 1e-5f) + 1e-4f;
  FizzLid lt; lid = fizzLidV(lid, f.v, lt);   // its size class's pf (fizzFloat)
  w.LBh[s] = h; w.LB[s] = fizzEndLowBox(surf, band, H, side, b.y, b.z, h, R - r, r, fizzRowBias(s, f.v, bias0), lid);
}
// settleFoam (vertical): a bound <= slot s's endpoint target at its body now (radius r): its box's (foamBox) while the
// body is inside the box on its derived row, else fizzEndLow's.
static float __attribute__((noinline)) foamLowNow(const FoamWork &w, const Fizz &f, const FizzBody &b, int s, float r, const float *surf,
                                                  const float *band, int H, int side, float R, float bias0, const FizzLid *lid) {
  const float h = w.LBh[s];
  float lc, lt;
  FizzLid lv; lid = fizzLidV(lid, f.v, lv);   // its size class's pf (fizzFloat)
  if (fabsf(b.y - w.yS[s]) <= h && fabsf(b.z - w.zS[s]) <= h && f.y == fizzRowOf(H, b.y, R - w.R[s], fizzRowBias(s, f.v, bias0))) lt = w.LB[s];
  else fizzEndLow(surf, band, H, side, b.y, b.z, R - r, f.y, r, lc, lt, lid);
#ifdef FIZZ_BOUND_CHECK
  { float uc, ut; fizzEndSupport(surf, band, H, side, f.y, r, fizzEndKS(lid, side, b.y, b.z, R - r, r, band, H, f.y), uc, ut, fizzEndLp(lid, side));
    fbcCheck(lt <= ut, "foamLowNow <= target", lt, ut); }
#endif
  return lt;
}
// Parked bubbles: sit centred on the surface front — foam floats half out of the liquid — lagging behind an
// advance (and gliding on after being caught) no faster than the rise, pushed back by a recession; slide along
// the meniscus toward the higher contact line (the corners: the foam ring) and pack, late arrivals filling the
// meniscus from its front backward. Against a closed end (glass: glassVy = the across rise px/s) the whole disc
// stays inside and the bubbles slide along the glass with the rise instead. Works in u = side * x, so the home
// edge (side -1) is the time edge mirrored. See sim settleFoam.
// Vertical watch (band: the side's stroke widths, strokeR / strokeL; docs/tilted-fizz-surface-model.md): a bubble's
// front is its own endpoint target (the whole-disc support of L + P, fizzEndSupport, k from its current body, on its
// display row: what the render draws); it works in physical coordinates: u and the body's (y, z), kept current at every
// placement (display row and tint level derived, fizzRowOf / fizzLevelOf: the row bias moves nothing), each bubble at
// its own rise speed U_i = fizzSpeed (r / r_ref)^2. Drift: buoyancy (bu, by, bz: b along u and across) tangential to
// the surface it rides, h(y, z) = S + k B: v = k_w U_i [b_perp + sigma (bu - sigma . b_perp) / (1 + sigma^2)], sigma_y
// the profile's row slope, sigma_z = B0 6 t (1 - t) / w (fizzEndK's t, w), its approach to the deepest foam contact
// removed, back into the eroded disc. Contact (two touch at a 3D distance < m): a pair parts in the surface plane (y, z)
// toward the in-plane sqrt((m + FOAM_GAP)^2 - du^2) at their u, shared equally, a bubble's whole in-plane step (drift
// and contacts) at most FOAM_PUSH U_i dt from where it began (FoamWork yS / zS); an arrival pressed into a resident from
// below (FIZZ_C_HELD) moves it aside by the resident's share; along the tube nobody is pushed: a seated bubble (within FOAM_SEAT
// of its target) follows only its endpoint, and in the last sweep the rear of a pair still touching, if not seated,
// waits behind the front (at touching distance, never below where its step began). The endpoint: always the current
// body's k; a move in the plane that would sink its target below eLo = min(uS - fizzSpeed dt, its target at the step's
// start) is shortened to the farthest of FIZZ_END_BISECT halvings that keeps it (none: it stays). Along the tube (the glide,
// that bound) the common rise step fizzSpeed dt, as before. See sim settleFoamV.
FIZZ_IRAM static void __attribute__((noinline)) settleFoam(Tube &t, const Params &p, float speed, const float *surf, int side, float dt, bool glass, float glassVy,
                                                           const float *band = nullptr, float bu = 0, float by = 0, float bz = 0) {
  const int H = t.H; const float wall = fizzWall(p), follow = fmn(1, FOAM_FOLLOW * dt);
  FoamWork &w = *t.foam; Fizz *const fz = t.fizz; FizzBody *const bd = band ? t.body : nullptr;
  const float yc = fizzYc(H), R = band ? boreR(p) : 0, bias0 = band ? fizzBias0(t) : 0;
  // vertical: the time edge's rule under the desk view's lid (FizzLid; off: the band rule)
  const FizzLid *const lid = band && t.lid.on && side > 0 ? &t.lid : nullptr;   // (a slot's own pf: slotLid)
  // vertical: a bubble's own rise step U_i dt (stepFizzVertical's U: the drift and the contacts' in-plane bound); the
  // in-plane bound's factor (0: none, the drift); along the tube the common rise step `back` (glide, push-back bound)
  const float rref = fizzR(p, 1), invRef2 = rref > 0 ? 1 / (rref * rref) : 0, back = speed * dt;
  auto stepOf = [&](float r) { return speed * (r * r) * invRef2 * dt; };
  float push = band ? FOAM_PUSH : 0;   // vertical: a bubble's whole in-plane step (drift and contacts) at most FOAM_PUSH U_i dt from where it began (review 4)
  // a slot's transverse coordinate in the packing (vertical: the body's physical y) and in the grid (its physical row)
  auto py = [&](int s) { return bd ? bd[s].y : fz[s].y; };
  auto pz = [&](int s) { return bd ? bd[s].z : 0.0f; };   // vertical: the body's depth (landscape: unused)
  auto gy = [&](int s) { return bd ? yc + bd[s].y : fz[s].y; };
  // vertical: the endpoint target of a body (y, z) on display row yr (k from the body)
  // lps: the slot's own protrusion rule (fizzEndLp of slotLid: its size class's pf, fizzFloat)
  auto endK = [&](float yr, float r, float k, const FizzLid *lps) { float uc, ut; fizzEndSupport(surf, band, H, side, yr, r, k, uc, ut, lps); return ut; };
  auto endAt = [&](float y, float z, float yr, float r, const FizzLid *lps) { return endK(yr, r, fizzEndKS(lid, side, y, z, R - r, r, band, H, yr), lps); };
  auto slotLid = [&](int s, FizzLid &tmp) { return fizzLidV(lid, fz[s].v, tmp); };   // slot s's lid (its pf)
  // vertical: the bound of slot s's target at its body now (<= front: foamLowNow)
  auto lowNow = [&](int s, float r) { return foamLowNow(w, fz[s], bd[s], s, r, surf, band, H, side, R, bias0, lid); };
  auto front = [&](int s, float y, float r) {
    if (band) { FizzLid tmp; return endAt(bd[s].y, bd[s].z, y, r, fizzEndLp(slotLid(s, tmp), side)); }
    return glass ? discFit(surf, H, y, r, side) : foamFront(surf, H, y, side);
  };
  auto place = [&](int s, float u, float y, float z) {   // in the bore and not past the front of its row (y: py's coordinate)
    Fizz &f = fz[s]; const float r = fizzR(p, f.v);
    FIZZ_PLACE_HOOK(t, s);
    float yq, un;   // its grid row, its new u (side * x: side is +-1)
    if (band) {   // the body's (y, z): at most push U_i dt from (yS, zS), inside the eroded disc; row and level derived
      const float a = R - r, bias = fizzRowBias(s, f.v, bias0), su = stepOf(r);
      FizzLid lt0; const FizzLid *const lidS = slotLid(s, lt0), *const lps = fizzEndLp(lidS, side);   // its own pf
      float yp = y, zp = z;
      if (push > 0) {
        const float ey = y - w.yS[s], ez = z - w.zS[s], e2 = ey * ey + ez * ez, lim = push * su;
        if (e2 > lim * lim) { const float q = lim * rsqrtApprox(e2); yp = w.yS[s] + ey * q; zp = w.zS[s] + ez * q; }   // (sim rsqrt32)
      }
      const float d2 = yp * yp + zp * zp;
      if (d2 > a * a) { const float q = a * rsqrtApprox(d2); yp = yp * q; zp = zp * q; }
      float yr = fizzRowOf(H, yp, a, bias);
      // overdamped: back at most the rise step from where the step began, the surface's own recession excepted (its target
      // holds): un = min(A, ut). The target's bound (fizzEndLow, <= ut) at or above A and eLo settles both: un = A, no
      // shortening, ut unread.
      const float A = fmx(u, w.uS[s] - back), need = fmx(A, w.eLo[s]);
      float lc, lt, kp;
      if (fabsf(yp - w.yS[s]) <= w.LBh[s] && fabsf(zp - w.zS[s]) <= w.LBh[s] && w.LB[s] >= need) {   // its box's bound (yr: fizzRowOf of yp)
        un = A;
#ifdef FIZZ_BOUND_CHECK
        { const float e = endAt(yp, zp, yr, r, lps); fbcCheck(w.LB[s] <= e, "foamBox LB <= target (placement)", w.LB[s], e); }
#endif
      }
      else if (fizzEndLow(surf, band, H, side, yp, zp, a, yr, r, lc, lt, lidS, &kp), lt >= need) un = A;
      else {
        float ut = endK(yr, r, kp, lps);   // fizzEndLow's k
        if (ut < w.eLo[s]) {   // the move would sink its endpoint faster than it may sink: shortened from where it is (t 0)
          const float y0 = bd[s].y, z0 = bd[s].z, dy = yp - y0, dz = zp - z0; float lo = 0, hi = 1;
          for (int it = 0; it < FIZZ_END_BISECT; it++) {
            const float mid = (lo + hi) * 0.5f, ym = y0 + dy * mid, zm = z0 + dz * mid;
            if (endAt(ym, zm, fizzRowOf(H, ym, a, bias), r, lps) >= w.eLo[s]) lo = mid; else hi = mid;
          }
          yp = y0 + dy * lo; zp = z0 + dz * lo; yr = fizzRowOf(H, yp, a, bias); ut = endAt(yp, zp, yr, r, lps);
        }
        un = fmn(fmx(u, w.uS[s] - back), ut);
      }
      bd[s].y = yp; bd[s].z = zp; f.y = yr; f.z = fizzLevelOf(zp, a); yq = yc + yp;
    } else { const float lo = wall + r, hi = H - lo; f.y = hi <= lo ? H / 2.0f : clampf(y, lo, hi); yq = f.y; un = fmn(u, front(s, f.y, r)); }
    f.x = side * un;
    const float d = fmx(fabsf(un - w.u0[s]), fabsf(yq - w.y0[s])); if (d > w.drift && w.nu) foamMove(w, s, un, yq);
  };
  // The parked bubbles, in slot order (none parks or leaves in here): the slide pass and the packing sweep run over them.
  // Vertical: not the burst ones (fizzBurst: popping, out of the packing).
  auto settles = [&](int s) { return fz[s].life != 0 && !(bd && (bd[s].contact & FIZZ_C_BURST)); };
  int n = 0;
  for (int i = 0; i < t.fizzN; i++) if (settles(i)) { w.list[n++] = (int16_t)i; w.R[i] = fizzR(p, fz[i].v); }
  w.nList = n;
  if (band) {   // per parked bubble: where the step starts, and the lowest target a move in the plane may give it
    int kept = 0;
    for (int a = 0; a < n; a++) {
      const int i = w.list[a];
      w.yS[i] = bd[i].y; w.zS[i] = bd[i].z; w.uS[i] = side * fz[i].x;
      foamBox(w, fz[i], bd[i], i, surf, band, H, side, R, bias0, speed * invRef2 * dt, lid);   // its target's bound over its in-plane box
      const float A = w.uS[i] - back;   // eLo = min(A, its target): A when the target's bound is at or above it (then ut >= A)
      if (lowNow(i, w.R[i]) >= A) w.eLo[i] = A;
      else {
        const float ut = front(i, fz[i].y, w.R[i]);
        // the drain: stranded, its target more than its radius below where its rise step could follow it this step
        if (ut < A - w.R[i]) { fizzBurst(fz[i], bd[i], side); continue; }
        w.eLo[i] = fmn(A, ut);
      }
      w.list[kept++] = (int16_t)i;
    }
    n = kept; w.nList = n;
  }
  foamGridBuild(w, fz, H, side, true, bd, yc);
  // vertical: the deepest foam contact of a body at (u, y, z), radius r (not slot `self`): the smallest distance /
  // contact distance, ties the lowest slot (foamContactV's rule: the same answer whatever order the grid visits)
  auto deepAt = [&](int self, float u, float y, float z, float r) {
    int jb = -1; float jd2 = 0, jm2 = 1;
    auto deep = [&](int j) {
      if (j == self) return;
      const float m = r + fizzR(p, fz[j].v) + 0.5f, du = u - side * fz[j].x, ey = y - bd[j].y, ez = z - bd[j].z;
      if (!(fabsf(du) < m && fabsf(ey) < m && fabsf(ez) < m)) return;
      const float d2 = du * du + ey * ey + ez * ez, m2 = m * m;
      if (!(d2 < m2)) return;
      const float l = d2 * jm2, rr = jd2 * m2;
      if (jb < 0 || l < rr || (l == rr && j < jb)) { jb = j; jd2 = d2; jm2 = m2; }
    };
    if (w.nu == 0) { for (int b = 0; b < n; b++) deep(w.list[b]); }
    else {
      const FoamRange q = foamRange(w, u, yc + y, r);
      for (int cy = q.y0; cy <= q.y1; cy++)
        for (int cu = q.u0; cu <= q.u1; cu++)
          for (int j = w.head[cy * w.nu + cu]; j >= 0; j = w.next[j]) deep(j);
    }
    return jb;
  };
  for (int a = 0; a < n; a++) {
    const int i = w.list[a];
    Fizz &f = fz[i];
    const float r = fizzR(p, f.v);
    const int fy = (int)clampf(jround(f.y), 0, H - 1);
    float u = side * f.x;
    // vertical: its endpoint coefficient k now and the band's depth slope sigma_z: one root and division for the drift and
    // its target (fizzEndK's zc, w, t: the same expressions, so the same k as front() would take)
    float kS = 0, szB = 0;
    if (band) {
      const float y = bd[i].y, z = bd[i].z;
      if (lid) kS = fizzLidK(y, z, lid->R);
      else {
        const float ar = R - r, B0 = rowLerp(band, H, f.y);
        const float zc = sqrtExact(fmx(0, ar * ar - y * y)), ww = fmn(zc, B0 + r);
        if (ww > 1e-4f) { const float tt = clampf(1 - (zc - z) / ww, 0, 1); szB = B0 * (6 * tt * (1 - tt)) / ww; kS = tt * tt * (3 - 2 * tt); }
      }
    }
    float lt;   // vertical: far enough below its target's bound (<= tu) it takes the whole rise step, tu unread
    if (band && u < (lt = lowNow(i, r)) && (lt - u) * follow >= speed * dt) u = u + fmn((lt - u) * follow, speed * dt);
    else { FizzLid lt0; const float tu = band ? endK(f.y, r, kS, fizzEndLp(slotLid(i, lt0), side)) : front(i, f.y, r); u = u < tu ? u + fmn((tu - u) * follow, speed * dt) : tu; }   // buoyancy: no faster than the rise
    const float slope = side * (surf[fy + 1 < H ? fy + 1 : H - 1] - surf[fy > 0 ? fy - 1 : 0]) / 2;   // px per row
    if (band) {   // vertical: the drift along the surface it rides (see above)
      const float y = bd[i].y, z = bd[i].z;
      float sz = 0, sy = slope;
      if (lid) {   // the lid: the level plane (sigma_z = -tan tau: buoyancy normal to it, no drift from its slope), sigma_y the
                   // meniscus only: the row slope of its mid line S + B / 2 (the ring's tilt skew and across sag, not the ellipse)
        const int ra = fy + 1 < H ? fy + 1 : H - 1, rb = fy > 0 ? fy - 1 : 0;
        sz = -lid->tanT; sy = ((surf[ra] + 0.5f * band[ra]) - (surf[rb] + 0.5f * band[rb])) / 2;
      } else sz = szB;
      const float slope = sy;
      const float sb = slope * by + sz * bz, cc = (bu - sb) / (1 + slope * slope + sz * sz), st = FIZZ_KW * stepOf(r);
      float dy = st * (by + slope * cc), dz = st * (bz + sz * cc);
      // its approach to the deepest foam contact removed (3D normal, the in-plane part applied)
      const int jb = deepAt(i, u, y, z, r);
      if (jb >= 0) {
        const float nu = u - side * fz[jb].x, ny = y - bd[jb].y, nz = z - bd[jb].z, n2 = nu * nu + ny * ny + nz * nz, sn = dy * ny + dz * nz;
        if (sn < 0 && n2 > 1e-8f) { const float qn = sn / n2; dy = dy - qn * ny; dz = dz - qn * nz; }
      }
      place(i, u, y + dy, z + dz);
      continue;
    }
    float slide = glass ? glassVy * dt : FOAM_SLIDE * speed * clampf(2 * slope, -1, 1) * dt;
    // Touching a neighbour on the slide side: line up along the surface. Slide 0 skips every neighbour anyway.
    auto touch = [&](int j) {
      const Fizz &g = fz[j];
      if (j == i || slide * (g.y - f.y) <= 0) return false;
      const float m = r + fizzR(p, g.v) + 0.5f, du = side * g.x - u, dy = g.y - f.y;
      return du * du + dy * dy < m * m;
    };
    if (slide != 0) {
      if (w.nu == 0) { for (int b = 0; b < n; b++) if (touch(w.list[b])) { slide = 0; break; } }
      else {
        const FoamRange q = foamRange(w, u, gy(i), r);
        for (int cy = q.y0; cy <= q.y1 && slide != 0; cy++)
          for (int cu = q.u0; cu <= q.u1 && slide != 0; cu++)
            for (int j = w.head[cy * w.nu + cu]; j >= 0; j = w.next[j]) if (touch(j)) { slide = 0; break; }
      }
    }
    place(i, u, py(i) + slide, pz(i));
  }
  if (band) {   // the contacts (the in-plane bound holds from the drift on)
    // An arrival pressed into a resident from below (a free bubble held this step, FIZZ_C_HELD): the resident's share
    // of the parting, U_h dt sin(phi) cos(phi) / (1 + sin^2(phi)) away from it in the plane (phi: the contact normal's
    // angle to the tube; exactly beneath: none, a symmetric rest), never along the tube (its u follows its endpoint).
    for (int h = 0; h < t.fizzN; h++) {
      const Fizz &fh = fz[h];
      if (fh.v == 0 || fh.life != 0 || !(bd[h].contact & FIZZ_C_HELD)) continue;
      const float rh = fizzR(p, fh.v), uh = side * fh.x, yh = bd[h].y, zh = bd[h].z;
      const int j = deepAt(-1, uh, yh, zh, rh);
      if (j < 0) continue;
      const float du = uh - side * fz[j].x, ey = bd[j].y - yh, ez = bd[j].z - zh, q2 = ey * ey + ez * ez, d2 = du * du + q2;
      if (!(q2 > 1e-8f)) continue;
      const float q = sqrtExact(q2), v = stepOf(rh) * (q * fabsf(du) / d2) / (1 + q2 / d2), k = v / q;
      FIZZ_PACK_HOOK(t, j, h, 2);
      place(j, side * fz[j].x, bd[j].y + k * ey, bd[j].z + k * ez);
    }
  }
  // The sweep order: last step's, those still parked, then the newly parked in slot order. The first sort orders it
  // by u, front first, ties by slot: what a stable sort of slot order gives (the sim's), from a nearly sorted start.
  {
    int m = 0;
    for (int a = 0; a < w.nOrder; a++) { const int s = w.order[a]; if (s < t.fizzN && settles(s) && !w.inOrder[s]) { w.inOrder[s] = 1; w.order[m++] = (int16_t)s; } }
    for (int a = 0; a < n; a++) { const int s = w.list[a]; if (!w.inOrder[s]) w.order[m++] = (int16_t)s; else w.inOrder[s] = 0; }
    w.nOrder = m;   // == n
  }
  int16_t *const order = w.order;
  uint32_t *const mark = w.mark;
  // Pack: pairwise relaxation swept front to back; an overlapping pair is pushed apart, clamped to the bore
  // and the front, and whatever overlap the clamps leave the rear one takes by stepping back. See sim.
  for (int it = 0; it < FOAM_RELAX; it++) {
    int contacts = 0;   // vertical: a sweep without one moved nothing, so the rest (the last's waits included) would find none
    for (int a = 1; a < n; a++) {   // insertion sort: nearly sorted (the last sweep's order; the first: the last step's)
      const int16_t k = order[a]; const float uk = side * fz[k].x; int b = a - 1;
      if (it == 0) while (b >= 0 && (side * fz[order[b]].x < uk || (side * fz[order[b]].x == uk && order[b] > k))) { order[b + 1] = order[b]; b--; }
      else while (b >= 0 && side * fz[order[b]].x < uk) { order[b + 1] = order[b]; b--; }
      order[b + 1] = k;
    }
    for (int a = 0; a < n; a++) w.pos[order[a]] = (int16_t)a;
    for (int a = 0; a < n; a++) {
      const int fi = order[a]; Fizz &f = fz[fi]; const float rf = fizzR(p, f.v);
      // a's partners later in the sweep, visited in sweep order: all of them, or those in the cells within reach (as
      // bits of mark), gathered again past `after` whenever a move widens the reach or the grid is rebuilt.
      FoamRange q{0, -1, 0, -1}; int qb = a;   // the gather's cells; the partner visited last
      auto gather = [&](int after) {
        const int w0 = (after + 1) >> 5, w1 = (n - 1) >> 5;
        for (int k = w0; k <= w1; k++) mark[k] = 0;
        if (w.nu == 0) {
          for (int k = w0; k <= w1; k++) mark[k] = ~0u;
        } else {
          q = foamRange(w, side * f.x, gy(fi), rf);
          for (int cy = q.y0; cy <= q.y1; cy++)
            for (int cu = q.u0; cu <= q.u1; cu++)
              for (int j = w.head[cy * w.nu + cu]; j >= 0; j = w.next[j]) { const int b = w.pos[j]; if (b > after) mark[b >> 5] |= 1u << (b & 31); }
        }
        if (w0 <= w1) mark[w0] &= ~0u << ((after + 1) & 31);   // only past `after`
        if (((n - 1) & 31) != 31 && w0 <= w1) mark[w1] &= ~(~0u << (((n - 1) & 31) + 1));   // not past the last
      };
      gather(a);
      for (;;) {
        // the next partner past qb: the lowest set bit at or after qb + 1
        int k = (qb + 1) >> 5; if (k > (n - 1) >> 5) break;
        uint32_t bits = mark[k] & (~0u << ((qb + 1) & 31));
        while (!bits && ++k <= (n - 1) >> 5) bits = mark[k];
        if (!bits) break;
        qb = (k << 5) + __builtin_ctz(bits);
        const int gs = order[qb]; Fizz &g = fz[gs];
        const float m = rf + fizzR(p, g.v) + 0.5f;
        float du = side * (g.x - f.x), dy = py(gs) - py(fi);
        if (bd) {   // vertical: in 3D; parted in the surface plane (y, z) at their u, stacked only where that is blocked
          float dz = bd[gs].z - bd[fi].z;
          if (fabsf(du) >= m || fabsf(dy) >= m || !(fabsf(dz) < m) || du * du + dy * dy + dz * dz >= m * m) continue;
          contacts++;
          const float g1 = m + FOAM_GAP, g2 = g1 * g1, rho = sqrtExact(dy * dy + dz * dz), kk = (sqrtExact(g2 - du * du) - rho) / 2;
          float ny, nz;
          if (rho > 1e-4f) { const float inv = 1 / rho; ny = dy * inv; nz = dz * inv; }
          else {   // one above the other: along the bore wall's tangent where the front one sits (across at the centre), g
                   // to the side its slot's parity picks
            const float y0 = py(fi), z0 = bd[fi].z, c2 = y0 * y0 + z0 * z0, sg = (gs & 1) ? 1.0f : -1.0f;
            if (c2 > 1e-8f) { const float q = sg / sqrtExact(c2); ny = -z0 * q; nz = y0 * q; } else { ny = sg; nz = 0; }
          }
          FIZZ_PACK_HOOK(t, fi, gs, 0); place(fi, side * f.x, py(fi) - kk * ny, bd[fi].z - kk * nz);
          FIZZ_PACK_HOOK(t, gs, fi, 0); place(gs, side * g.x, py(gs) + kk * ny, bd[gs].z + kk * nz);
          if (it == FOAM_RELAX - 1) {   // what the plane left (the wall, other foam, the step's bounds): the rear one, if
                                        // not seated, waits behind the front (touching, never below its step's start)
            du = side * (g.x - f.x); dy = py(gs) - py(fi); dz = bd[gs].z - bd[fi].z;
            const float q2 = dy * dy + dz * dz;
            if (du * du + q2 < m * m) {
              const bool fBack = du > 0; const int rs = fBack ? fi : gs; const Fizz &fr = fBack ? g : f;
              const float ur = side * fz[rs].x, uw = fmx(w.uS[rs], fmn(ur, side * fr.x - sqrtExact(fmx(0, g2 - q2))));
              // short of its seat: below its target's bound less FOAM_SEAT settles it (lt <= the target)
              if (uw != ur && (ur < lowNow(rs, fizzR(p, fz[rs].v)) - FOAM_SEAT || ur < front(rs, fz[rs].y, fizzR(p, fz[rs].v)) - FOAM_SEAT)) { FIZZ_PACK_HOOK(t, rs, fBack ? gs : fi, 1); place(rs, uw, py(rs), bd[rs].z); }
            }
          }
        } else {   // landscape: in (u, y), parted to m
          if (fabsf(du) >= m || fabsf(dy) >= m || du * du + dy * dy >= m * m) continue;
          const float d = sqrtExact(du * du + dy * dy), kk = (m - d) / 2;
          const float nu = d > 1e-4f ? du / d : -1, ny = d > 1e-4f ? dy / d : 0;   // coincident: g (later in the sweep) steps back
          place(fi, side * f.x - kk * nu, py(fi) - kk * ny, 0);
          place(gs, side * g.x + kk * nu, py(gs) + kk * ny, 0);
          du = side * (g.x - f.x); dy = py(gs) - py(fi);
          if (du * du + dy * dy < m * m) {
            const bool gFront = du > 0; const int rs = gFront ? fi : gs; const Fizz &fr = gFront ? g : f;
            place(rs, side * fr.x - sqrtExact(fmx(0, m * m - dy * dy)), py(rs), 0);
          }
        }
        if (w.nu) {   // moves: a bubble that changed cells, or a's wider reach, may bring partners the gather left out
          const FoamRange c = foamRange(w, side * f.x, gy(fi), rf);
          if (w.moved || c.u0 < q.u0 || c.u1 > q.u1 || c.y0 < q.y0 || c.y1 > q.y1) { w.moved = false; gather(qb); }
        }
      }
    }
    if (bd && contacts == 0) break;   // exact: no placement this sweep, the same state for the next
  }
}
// Rises against in-plane gravity at fizzSpeed px/s on both axes; face up = slow screen-up rise plus a drift
// toward the exposed surface (the time edge, or the home edge of a free slug whose time edge sits against
// the far end). While the rise points at an exposed surface and fizzFoamLife > 0, a bubble reaching it parks
// in its meniscus (settleFoam) and pops later; otherwise it respawns at the far side. A spring (fizzSource 1)
// takes every birth instead, at its cadence (springClock), so the bubbles rise as a stream; a bubble leaving or
// popping frees its slot. A slug sliding off the spring leaves it dry, and its births go scattered instead
// (springScatter). The glass holds a spring's bubbles (see SPRING_BACK). See sim stepFizz.
int fizzOverflow() { return fizzOverflowPeak.load(std::memory_order_relaxed); }
int tickRunOverflow() { return tickRunOverflowN.load(std::memory_order_relaxed); }
// The stepped fizz state of tube idx (live slots' Fizz words, spring clocks, slot count) as one FNV-1a hash: the board's
// `X` lines carry it, so the stepper is compared with the host's (check_fizz_steps.py HARNESS fizzHash: the same
// formula) apart from the strips, whose render the board contracts into madd.s and the host does not.
uint32_t fizzStateHash(int idx) {
#if TUBE_COUNT == 3
  if (idx == 2 && !tubeS) return 0;
#endif
  const Tube &t = tubeAt(idx);
  // the floats' bytes in memory order (__builtin_bit_cast: a uint16_t view of them is undefined under strict aliasing,
  // and the LCD build then hashed stale words)
  auto fnv = [](uint32_t h, float f) { const uint32_t u = __builtin_bit_cast(uint32_t, f);
    for (int b = 0; b < 32; b += 8) h = (h ^ ((u >> b) & 0xff)) * 16777619u; return h; };
  uint32_t h = 2166136261u;
  for (int k = 0; t.fizz && k < t.fizzN; k++) { const Fizz &f = t.fizz[k]; h = fnv(fnv(fnv(fnv(fnv(h, f.x), f.y), f.v), f.life), f.z); }
  static_assert(sizeof(Fizz) == 5 * sizeof(float), "Fizz: five floats");
  return h ^ fnv(fnv(2166136261u, t.springScatter), t.springClock) * 31u ^ (uint32_t)t.fizzN;
}
int fizzCounts(int idx, int &foam, int &slots) {
  foam = slots = 0;
#if TUBE_COUNT == 3
  if (idx == 2 && !tubeS) return 0;   // its allocation failed at boot (render_init): no seconds renderer
#endif
  const Tube &t = tubeAt(idx); int live = 0; slots = t.fizzN;
  if (!t.fizz) return 0;
  for (int i = 0; i < t.fizzN; i++) { if (t.fizz[i].v != 0) live++; if (t.fizz[i].life != 0) foam++; }
  return live;
}

// A bubble's move across the bore for one step (stepFizzVertical, docs/tilted-fizz-plan.md point 4): (y, z) its body,
// c its contact, a = R - r the eroded radius, U its rise speed, (by, bz) the buoyancy direction's transverse part, inv
// = 1 / |(by, bz)| (0 when the pose is exactly along the tube). Free: a straight line at U (by, bz), to its first contact
// with the bore wall (fizzFlyV), then the rest of the step on the wall; on the wall while the buoyancy presses outward:
// the tangential part of it at FIZZ_KW U, never past the ridge (y*, z*) = a (by, bz) / |b|, back onto the circle;
// released into the liquid once the buoyancy turns inward: free flight for the rest of the step, again to its first
// contact (the far wall at most: never through it), then the remaining time on the wall there (one release a step).
// Against a closed end (FIZZ_C_END) the glass slows the transverse motion to FIZZ_KW too. Returns the step's
// time-weighted axial mobility tx: the centre moves U bx tx along the tube (dt free, FIZZ_KW dt on the wall).
// Free flight from (y, z) at (wy, wz) for tw: true = it stays inside the eroded disc (moved to its end); false = it meets
// the circle after th (moved there, contact set). The contact is the forward root of |p + w t| = a: from inside (C < 0)
// the exit; from on or past the circle moving inward (B < 0: a release, or a stirring kick past the wall) the far side,
// never the start; moving outward from on or past it, where it is (th 0).
static inline bool fizzFlyV(float &y, float &z, uint8_t &c, float a, float wy, float wz, float tw, float &th) {
  const float y1 = y + wy * tw, z1 = z + wz * tw;
  if (y1 * y1 + z1 * z1 <= a * a) { y = y1; z = z1; return true; }
  const float A = wy * wy + wz * wz, B = y * wy + z * wz, C = y * y + z * z - a * a;
  th = 0;
  if (A > 0 && (C < 0 || B < 0)) th = clampf((-B + sqrtExact(fmx(0, B * B - A * C))) / A, 0, tw);
  y = y + wy * th; z = z + wz * th; c |= FIZZ_C_WALL;
  return false;
}
static inline float fizzMoveVI(float &y, float &z, uint8_t &c, float a, float inva, float U, float by, float bz, float inv, float dt) {   // inva = 1 / a
  const float mob = (c & FIZZ_C_END) ? FIZZ_KW : 1, wy = mob * U * by, wz = mob * U * bz;
  float tFree = 0, th;
  if (!(c & FIZZ_C_WALL)) { if (fizzFlyV(y, z, c, a, wy, wz, dt, th)) return dt; tFree = th; }
  for (int pass = 0;; pass++) {
    const float d2 = y * y + z * z;
    if (!(d2 > 0)) { c &= ~FIZZ_C_WALL; return tFree; }   // a bore of one point: nowhere to go
    const float q = a * rsqrtApprox(d2); y = y * q; z = z * q;   // on the circle (the clamps' a / |p|: a reciprocal root, no division; sim rsqrt32)
    const float bn = (by * y + bz * z) * inva, tw = dt - tFree;
    if (bn < 0 && pass == 0) {   // the buoyancy turned inward: released into the liquid for the rest of the step
      c &= ~FIZZ_C_WALL;
      if (fizzFlyV(y, z, c, a, wy, wz, tw, th)) return dt;
      tFree = tFree + th; continue;   // across the bore onto the far wall: the rest of the step there
    }
    const float ty = by - bn * y * inva, tz = bz - bn * z * inva, s = FIZZ_KW * U * tw;
    float y1 = y + s * ty, z1 = z + s * tz;
    if ((y * bz - z * by) * (y1 * bz - z1 * by) < 0) { y1 = by * a * inv; z1 = bz * a * inv; }   // across the ridge: on it
    const float d1 = y1 * y1 + z1 * z1;
    if (d1 > 0) { const float q1 = a * rsqrtApprox(d1); y = y1 * q1; z = z1 * q1; }
    return tFree + FIZZ_KW * tw;
  }
}
static inline float fizzMoveV(float &y, float &z, uint8_t &c, float a, float U, float by, float bz, float inv, float dt) {
  return fizzMoveVI(y, z, c, a, 1 / a, U, by, bz, inv, dt);
}
// The vertical watch's step (p.vertical; docs/tilted-fizz-plan.md points 4-6), on the physical state (FizzBody) and the
// gain-free pose (b = the buoyancy direction: x along the tube toward its top, y across, z toward the viewer; the liquid
// frame's x mirrored with it). An overdamped bubble rises at U = fizzSpeed (r / r_ref)^2 (r_ref the mean size's radius)
// along b: free flight, wall sliding and release (fizzMoveV); agitation stirs it across the bore (zero mean, bounded by
// the bore), never along. fizzFlatRise / fizzEdgeRise / fizzDriftGain / fizzAcrossGain are not read: the pose alone
// sets the direction. Its display row f.y and tint level f.z are derived from the body after every move.
// Along the tube: the end the rise heads for (side = sign bx) stops it. A closed end (the column against the glass) is a
// physical constraint: the whole disc stays inside (discFit), the bubble rests on the glass (FIZZ_C_END), submerged:
// no foam life. A free surface: a bubble reaching its own endpoint zone (fizzEndSupport: its rim FOAM_CATCH short of
// L = S + k B) parks as foam there (fizzFoamLife > 0; without foam it pops at once), and settleFoam glides it to its
// target L + P; a bubble that only touches the foam (depth-aware, the step's starting foam: those parking now recruit
// nobody) is held back where it was (point 6), never parked by the contact. Foam leaves the surface when the pose turns
// away from it or the column closes it, and pops after its life. At the other end the centre stays inside (its own
// endpoint target, the whole-disc support of L + P against the profile it steps on; a closed end, discFit). Face up
// exactly (bx 0): no axial motion, nothing parks; the pool fills to its cap and births wait (no drift, no teleport).
// See sim stepFizzVertical.
// In flash, not IRAM (lcd316@320w8-8, stand pose, 2026-11-22): IRAM cost 7.4 KB of internal heap and the B1 BLE window
// then failed to start (BLE_INIT malloc failed -> panic); flash: fizz step 1.27 -> 1.50 ms, 53.5 -> 53.0 fps. Keeping
// only foamContactV in IRAM gained nothing (1.51 ms).
static void __attribute__((noinline)) stepFizzVertical(Tube &t, const Params &p, float dt, const Pose &pose, float agitation) {
  const float bx = mirrored(p) ? -pose.x : pose.x, by = pose.y, bz = pose.z;
  const bool spring = p.fizzSource == 1, foamOn = p.fizzFoamLife > 0;
  const float len = t.fizzLen; const int H = t.H; const int exposed = t.fizzExposed;
  if (t.surfH != H) return;   // no surfaces for these rows yet (drawTube publishes them)
  if (len <= 0) { fizzEmptyV(t, dt, agitation, bx < 0 ? -1 : 1, spring); return; }   // the drain emptied it: what is left bursts
  FZ_T0(sp0);
  fizzBodiesFor(t, p);
  FizzBody *const body = t.body;
  const float yc = fizzYc(H), R = boreR(p), bias0 = fizzBias0(t);
  const float rref = fizzR(p, 1), invRef2 = rref > 0 ? 1 / (rref * rref) : 0, U0 = fmx(0, p.fizzSpeed);
  const float stir = agitation > 0 ? FIZZ_STIR * U0 * agitation * dt : 0, agK = 1 + 3 * agitation;
  const float bp2 = by * by + bz * bz, inv = bp2 > 0 ? 1 / sqrtExact(bp2) : 0;
  // The spring point (springSpawnV's, a mean bubble, no jitter): row sy at depth 0, dry once the slug slides it past
  // its home surface.
  const float sr = fizzR(p, 1), sy = yc + (2 * p.fizzSourceY - 1) * fmx(0, R - sr);
  const float sxl = spring ? -discFit(t.fizzSurfL, H, sy, sr, -1) + FOAM_CATCH : 0, sxh = spring ? discFit(t.fizzSurf, H, sy, sr, 1) - FOAM_CATCH : 0;
  const float sx = sxl + p.fizzSourceX * fmx(0, sxh - sxl) - t.fizzShift;
  if (spring) t.springScatter = sx <= -foamFront(t.fizzSurfL, H, sy, -1) ? 1 : fmx(0, t.springScatter - dt / SPRING_BACK);
  const int side = bx > 0 ? 1 : bx < 0 ? -1 : 0;   // the end the rise heads for
  const bool open = side != 0 && (exposed & (side > 0 ? 1 : 2));   // a free surface there
  const int park = open && foamOn ? side : 0;
  const float *const S = side >= 0 ? t.fizzSurf : t.fizzSurfL, *const B = side >= 0 ? t.strokeR : t.strokeL;
  const FizzLid *const lid = t.lid.on ? &t.lid : nullptr;   // the time edge under the desk view's lid (fizzEndKS / fizzEndLp: s > 0 only)
  FS_ADD(FS_CYC_SPRINGPT, sp0); FS_CNT(FS_SLOTS, t.fizzN);
  // touchesFoam's candidates: the foam on that surface at the step's start (a snapshot: a bubble parking now recruits
  // nobody this step; foam that pops or leaves meanwhile drops out by its life), not the burst; with their sum r^2, the
  // monolayer's fill (FOAM_MONO R^2 its capacity: an arrival past it bursts)
  FoamWork &w = *t.foam;
  w.nList = 0;
  float foamA = 0; const float foamCap = FOAM_MONO * (R * R);
  if (park) {
    for (int j = 0; j < t.fizzN; j++) if (t.fizz[j].life * park > 0 && !(body[j].contact & FIZZ_C_BURST)) {
      const float rj = fizzR(p, t.fizz[j].v);
      w.list[w.nList++] = (int16_t)j; w.R[j] = rj; foamA = foamA + rj * rj;
    }
  }
  foamGridBuild(w, t.fizz, H, park, false);
  for (int cl = 0; cl < FIZZ_SIZES; cl++) {   // per size class: the eroded radius a of its v (fizzV's) and 1 / a
    const float v = 0.5f + (cl + 0.5f) * (1.0f / FIZZ_SIZES), r = fizzR(p, v), a = R - r;
    w.rC[cl] = r; w.aC[cl] = a; w.iaC[cl] = 1 / a;   // r kept: a plain difference, as the bubble loop's
  }
  // The least s * surf over all rows, per side ([1] the time edge, [0] the home edge): a bubble's discFitLow on that side
  // is at least it less r (and a margin over r1's rounding and this sum's), so the bubbles far from a surface (most of the
  // column) skip its rows: the same answers. Rows of its disc: r > 0.5 on a row of the tube.
  float gLow[2] = {INFINITY, INFINITY};
  for (int iy = 0; iy < H; iy++) { gLow[1] = fmn(gLow[1], t.fizzSurf[iy]); gLow[0] = fmn(gLow[0], -t.fizzSurfL[iy]); }
  auto farFrom = [&](int s, float u, float y, float r, float gap) {   // u <= discFitLow(surf of s, H, y, r, s) - gap, by the least row
    const bool far = r >= 0.51f && y >= 0 && y <= H - 1 && u <= gLow[s > 0] - r * (1 + 4e-6f) - 1e-3f - gap;
#ifdef FIZZ_BOUND_CHECK
    if (far) { const float e = discFitLow(s > 0 ? t.fizzSurf : t.fizzSurfL, H, y, r, s) - gap; fbcCheck(u <= e, "farFrom", u, e); }
#endif
    return far;
  };
  FZ_T0(lp0);
  for (int k = 0; k < t.fizzN; k++) {
    Fizz &f = t.fizz[k]; FizzBody &b = body[k];
    if (f.v == 0) { if (!spring) fizzScatterV(t, p, f, b, k, -1); continue; }
    FS_CNT(FS_LIVE, 1);
    if (f.life != 0) {
      const int was = f.life > 0 ? 1 : -1;
      // the surface turned away or closed: into the flow (a burst one pops on)
      if (!(b.contact & FIZZ_C_BURST) && (!foamOn || !(exposed & (was > 0 ? 1 : 2)) || was * bx < 0)) { f.life = 0; b.contact = 0; }
      else {
        const float left = fabsf(f.life) - dt * agK;   // shaking pops the foam
        if (left > 0) f.life = was * left;
        else if (spring) fizzFree(f);
        else fizzScatterV(t, p, f, b, k, -1);
        continue;
      }
    }
    const float r = fizzR(p, f.v), a = R - r, U = U0 * (r * r) * invRef2;
    FizzLid lidT; const FizzLid *const lidB = fizzLidV(lid, f.v, lidT);   // its size class's pf (fizzFloat)
    float y = b.y, z = b.z; uint8_t c = b.contact;
    const float x0 = f.x, y0 = y, z0 = z;   // where the step starts (the foam contact removes its approach)
    if (stir > 0) { y = y + stir * (2 * frand() - 1); z = z + stir * (2 * frand() - 1); c &= ~FIZZ_C_WALL; }
    const int cl = fizzClass(f.v);   // 1 / a: its size class's, the same a (else divided)
    const float tx = fizzMoveVI(y, z, c, a, a == w.aC[cl] ? w.iaC[cl] : 1 / a, U, by, bz, inv, dt);
    c &= ~(FIZZ_C_END | FIZZ_C_HELD);
    f.x = f.x + U * bx * tx;
    const float bias = fizzRowBias(k, f.v, bias0);
    f.y = fizzRowOf(H, y, a, bias);
    b.y = y; b.z = z; f.z = fizzLevelOf(z, a);
    if (park) {   // pressed into the foam ahead (point 6): an overdamped contact, never a repulsion
      // The deepest contact's normal n (from the foam bubble to this one): the step's displacement s loses its part
      // along -n (s.n < 0: the approach), so the bubble stops against the foam, or slides along it; it never moves
      // farther than its own step, nor down the tube past where the step began. An overlap it started in stays (the
      // foam settles; nothing is shot out of it).
      const int j = foamContactV(t, w, f, b, r, p, park, 2 * bias0);
      if (j >= 0) {
        FS_CNT(FS_HELD, 1);
        const Fizz &g = t.fizz[j]; const FizzBody &q = body[j];
        const float nx = f.x - g.x, ny = y - q.y, nz = z - q.z, n2 = nx * nx + ny * ny + nz * nz;
        const float sn = (f.x - x0) * nx + (y - y0) * ny + (z - z0) * nz;
        if (sn < 0 && n2 > 1e-8f) {
          const float qn = sn / n2;   // a division per held bubble
          const float qp = qn * (n2 / (n2 + (ny * ny + nz * nz)));   // in the plane: its share, 1 / (1 + sin^2 phi) of the fixed-obstacle slide (the resident takes the other)
          float px = -qn * nx;
          if (park * (f.x + px - x0) < 0) px = x0 - f.x;   // never back down the tube past the step's start
          FIZZ_HELD_HOOK(t, k, px); c |= FIZZ_C_HELD;
          f.x = f.x + px; y = y - qp * ny; z = z - qp * nz;
          // its wall contact follows where the correction put it: on the circle (projected back from past it, or within
          // FIZZ_WALL_TOL of it) on the wall, inside it free (fizzMoveV would put a deflected bubble back on the wall)
          const float d2 = y * y + z * z, ai = fmx(0, a - FIZZ_WALL_TOL);
          if (d2 > a * a) { const float qq = a * rsqrtApprox(d2); y = y * qq; z = z * qq; c |= FIZZ_C_WALL; }
          else if (d2 >= ai * ai) c |= FIZZ_C_WALL;
          else c &= ~FIZZ_C_WALL;
          f.y = fizzRowOf(H, y, a, bias); b.y = y; b.z = z; f.z = fizzLevelOf(z, a);
        }
      }
    }
    if (side != 0) {   // the end the rise heads for
      const float u = side * f.x;
      if (!open) {   // closed: the glass, the whole disc inside
        if (!farFrom(side, u, f.y, r, 0) && u > discFitLow(S, H, f.y, r, side)) { const float lim = discFit(S, H, f.y, r, side); if (u > lim) { f.x = side * lim; c |= FIZZ_C_END; } }
#ifdef FIZZ_BOUND_CHECK
        else { const float e = discFit(S, H, f.y, r, side); fbcCheck(!(u > e), "closed end skipped", u, e); }
#endif
      } else {
        bool zone = false; float uc = INFINITY, ut = INFINITY;
        float lc, lt, ke;   // else short of uc - FOAM_CATCH (k B >= 0; ut unread: P's sign plays no part); then of uc's bound (lc <= uc)
        if (!farFrom(side, u, f.y, r, FOAM_CATCH) && u > discFitLow(S, H, f.y, r, side) - FOAM_CATCH && (fizzEndLow(S, B, H, side, y, z, a, f.y, r, lc, lt, lidB, &ke), u > lc - FOAM_CATCH)) {
          fizzEndSupport(S, B, H, side, f.y, r, ke, uc, ut, fizzEndLp(lidB, side));   // fizzEndLow's k
          zone = u > uc - FOAM_CATCH;
        }
#ifdef FIZZ_BOUND_CHECK
        else { float ec, et; fizzEndSupport(S, B, H, side, f.y, r, fizzEndKS(lidB, side, y, z, a, r, B, H, f.y), ec, et, fizzEndLp(lidB, side));
          fbcCheck(!(u > ec - FOAM_CATCH), "endpoint zone skipped", u, ec - FOAM_CATCH); }
#endif
        if (zone) {   // its own endpoint zone: foam, or (no foam) it pops
          if (!foamOn) { if (spring) fizzFree(f); else fizzScatterV(t, p, f, b, k, side < 0 ? 0 : 1); b.contact = 0; continue; }
          FIZZ_PARK_HOOK(t, k, u, uc);
          f.x = side * fmn(u, ut);
          // the drain: stranded on arrival (the surface already sank more than its radius below it), or the monolayer full
          const float r2 = r * r;
          if (u - ut > r || foamA + r2 > foamCap) { fizzBurst(f, b, side); c = FIZZ_C_BURST; }
          else { f.life = side * p.fizzFoamLife * (0.5f + frand()); foamA = foamA + r2; }
        }
      }
    }
    for (int s = -1; s <= 1; s += 2) {   // the other end (both, face up): the centre stays inside
      if (s == side || f.life != 0) continue;
      const float *const Ss = s > 0 ? t.fizzSurf : t.fizzSurfL;
      const float u = s * f.x;
      const bool openS = exposed & (s > 0 ? 1 : 2);
      const float neg = openS ? fizzEndNegP(lidB, s, r) : 0.0f;   // the lid's P < 0: its target may sit below s S - h by -P
      if (farFrom(s, u, f.y, r, neg)) {   // short of either bound below
#ifdef FIZZ_BOUND_CHECK
        const float *const Bs = s > 0 ? t.strokeR : t.strokeL; float ec, et;
        if (openS) fizzEndSupport(Ss, Bs, H, s, f.y, r, fizzEndKS(lidB, s, y, z, a, r, Bs, H, f.y), ec, et, fizzEndLp(lidB, s)); else et = discFit(Ss, H, f.y, r, s);
        fbcCheck(!(u > et), "other end skipped (least row)", u, et);
#endif
      } else if (!openS) {
        if (u > discFitLow(Ss, H, f.y, r, s)) { const float lim = discFit(Ss, H, f.y, r, s); if (u > lim) { f.x = s * lim; c |= FIZZ_C_END; } }
      } else if (u > discFitLow(Ss, H, f.y, r, s) - neg) {   // else short of its target (every row's L + P - h >= s S - h + min(0, P))
        const float *const Bs = s > 0 ? t.strokeR : t.strokeL;
        float lc, lt, ke; fizzEndLow(Ss, Bs, H, s, y, z, a, f.y, r, lc, lt, lidB, &ke);
        if (u > lt) {   // else short of its target's bound (lt <= ut)
          float uc, ut; fizzEndSupport(Ss, Bs, H, s, f.y, r, ke, uc, ut, fizzEndLp(lidB, s));
          if (u > ut) f.x = s * ut;
        }
      }
#ifdef FIZZ_BOUND_CHECK
      else if (openS) { const float *const Bs = s > 0 ? t.strokeR : t.strokeL; float ec, et;
        fizzEndSupport(Ss, Bs, H, s, f.y, r, fizzEndKS(lidB, s, y, z, a, r, Bs, H, f.y), ec, et, fizzEndLp(lidB, s));
        fbcCheck(!(u > et), "other end skipped (discFitLow - neg)", u, et); }
#endif
    }
    b.contact = c;
  }
  FS_ADD(FS_CYC_LOOP, lp0); FIZZ_PHASE_HOOK(t, 0);
  FZ_T0(cd0);
  if (spring) {   // stepFizzTube's cadence; a postponed birth (no room) keeps its one birth of credit
    const int cap = fizzWant(p, len, agitation);
    int live = 0;
    for (int k = 0; k < t.fizzN; k++) if (t.fizz[k].v != 0) live++;
    t.springClock += fmx(0, p.fizzSourceRate) * (1 + (agitation < 0.05f ? 0 : agitation)) * dt;
    // a spring point without a span of the column (a column shorter than a mean bubble and both menisci there: just after
    // the clock wrapped) waits, its credit kept: no draws, no postponed birth counted every step until the column holds one
    const bool room = sxh > sxl;
    int slot = 0;
    while (t.springClock >= 1) {
      if (live >= cap || !room) { t.springClock = 1; break; }
      while (slot < t.fizzN && t.fizz[slot].v != 0) slot++;
      if (slot == t.fizzN) { t.fizz[t.fizzN] = {0, 0, 0, 0, 0}; body[t.fizzN] = {0, 0, 0, {0, 0, 0}}; t.fizzN++; }
      const bool born = springBirth(t) ? springSpawnV(t, p, t.fizz[slot], body[slot], slot) : fizzScatterV(t, p, t.fizz[slot], body[slot], slot, -1);
      if (!born) { t.springClock = 1; break; }
      t.springClock -= 1; live++;
    }
    while (t.fizzN > 0 && t.fizz[t.fizzN - 1].v == 0) t.fizzN--;
  }
  FS_ADD(FS_CYC_CADENCE, cd0); FIZZ_PHASE_HOOK(t, 1);
  FZ_T0(se0);
  if (park) settleFoam(t, p, U0, S, park, dt, false, 0, B, park * bx, by, bz);   // packs the foam over the surface plane (y, z) first, stacked only where blocked
  FS_ADD(FS_CYC_SETTLE, se0); FIZZ_PHASE_HOOK(t, 2);
}
// One tube's step (idx): each tube steps only its own state, so two may step at once on two cores (main: each on the
// core that renders it); stepFizz steps all, one after the other.
// The step's kernel (stepFizzTube, below: the pose first).
FIZZ_IRAM void __attribute__((noinline)) stepFizzTubeK(int idx, const Params &p, float dt, float along, float across, float agitation, const Pose &pose) {
  FZ_T0(st0); if (idx == 1) FS_CNT(FS_STEPS, 1);   // a step: both tubes
  if (p.vertical) { stepFizzVertical(tubeAt(idx), p, dt, pose, agitation); FS_ADD(FS_CYC, st0); return; }   // the pose alone: no along / across
  if (mirrored(p)) along = -along;   // fizz lives in the mirrored liquid frame (see drawTube)
  const float speed = p.fizzSpeed * (1 + 3 * agitation);
  const float up = sqrtExact(fmx(0.0f, 1 - along * along - across * across));
  const float a = clampf(across * p.fizzAcrossGain, -1, 1), al = clampf(along * p.fizzDriftGain, -1, 1);
  // Vertical watch: the viewer's up is the tube's top end (+x), so the face-up rise goes along the tube, not across it.
  const float flat = up * p.fizzFlatRise; const bool V = p.vertical;
  const float vy = -speed * ((V ? 0 : (1 - fabsf(a)) * flat) + a);
  const float vxTilt = -speed * (al - (V ? (1 - fabsf(al)) * flat : 0));
  const bool spring = p.fizzSource == 1; const float wall = fizzWall(p);
  const bool hold = spring && p.fizzFoamLife > 0 && vy != 0;   // the bore wall the rise points at holds the stream
  const float letGo = hold ? dt * (1 + 3 * agitation) / p.fizzFoamLife : 0;   // per-step chance a held bubble lets go
  {
    Tube &t = tubeAt(idx); const float len = t.fizzLen; const int H = t.H; const int exposed = t.fizzExposed;
    t.bodyH = 0;   // the landscape kernel moves rows only: a later vertical step rebuilds the bodies (fizzBodiesFor)
    if (len <= 0) return;   // no liquid drawn yet: no surfaces
    FZ_T0(sp0);
    // The spring point: a mean bubble's centre as springSpawn places it (row sy, in the span sxl..sxh), dry once
    // the slug slides it past its home surface.
    const float sr = fizzR(p, 1), slo = fizzWall(p) + sr, sy = H - slo <= slo ? H / 2.0f : slo + p.fizzSourceY * (H - 2 * slo);
    const float sxl = spring ? -discFit(t.fizzSurfL, H, sy, sr, -1) + FOAM_CATCH : 0, sxh = spring ? discFit(t.fizzSurf, H, sy, sr, 1) - FOAM_CATCH : 0;
    const float sx = sxl + p.fizzSourceX * fmx(0, sxh - sxl) - t.fizzShift;
    if (spring) t.springScatter = sx <= -foamFront(t.fizzSurfL, H, sy, -1) ? 1 : fmx(0, t.springScatter - dt / SPRING_BACK);
    const int dir = exposed & 1 ? 1 : exposed & 2 ? -1 : 0;   // +x = the time edge
    const float vx = vxTilt + speed * up * p.fizzEdgeRise * dir;
    // The surface the rise heads for, if exposed and foam is on: +1 time edge, -1 home edge, 0 none; a spring's
    // foam also parks against a closed end (glass).
    const int side = p.fizzFoamLife <= 0 ? 0 : vx > 0 && (spring || (exposed & 1)) ? 1 : vx < 0 && (spring || (exposed & 2)) ? -1 : 0;
    const bool glass = side != 0 && !(exposed & (side > 0 ? 1 : 2));
    // On the bore wall the rise points at (row wallY: the disc touching the glass), held by it.
    auto wallY = [&](const Fizz &g) { return vy < 0 ? wall + fizzR(p, g.v) : H - wall - fizzR(p, g.v); };
    auto held = [&](const Fizz &g) { return g.v != 0 && g.life == 0 && fabsf(g.y - wallY(g)) < 1e-3f; };
    FS_ADD(FS_CYC_SPRINGPT, sp0); FS_CNT(FS_SLOTS, t.fizzN);
    // touchesFoam's candidates (the foam work space, free until settleFoam below): the foam on `side` now, plus every
    // bubble that parks during the loop (only bubble k changes in step k; foam does not move before settleFoam).
    FoamWork &w = *t.foam;
    w.nList = 0;
    if (side != 0) {
      for (int j = 0; j < t.fizzN; j++) if (t.fizz[j].life * side > 0) { w.list[w.nList++] = (int16_t)j; w.R[j] = fizzR(p, t.fizz[j].v); }
    }
    foamGridBuild(w, t.fizz, H, side, false);   // side 0: empty (no candidates, no touchesFoam); the candidates stay put
    auto parked = [&](int k, float r) {   // bubble k (radius r) parked: a candidate from now on
      const float u = side * t.fizz[k].x;
      w.R[k] = r; w.rMax = fmx(w.rMax, r); w.uMin = fmn(w.uMin, u); w.uMax = fmx(w.uMax, u);
      if (w.nu == 0) w.list[w.nList++] = (int16_t)k; else foamAdd(w, k, u, t.fizz[k].y);
    };
    FZ_T0(lp0);
    for (int k = 0; k < t.fizzN; k++) {
      Fizz &f = t.fizz[k];
      if (f.v == 0) { if (!spring) fizzScatter(t, p, f); continue; }   // idle: the spring's cadence fills it below
      FS_CNT(FS_LIVE, 1);
      if (f.life != 0) {
        const int was = f.life > 0 ? 1 : -1;
        if (was != side) {   // the surface tilted away: the foam releases into the flow, from where it is drawn
          f.x = was * fmn(was * f.x, foamFront(was > 0 ? t.fizzSurf : t.fizzSurfL, H, f.y, was));
          f.life = 0;
        }
        else {
          const float left = fabsf(f.life) - dt * (1 + 3 * agitation);   // shaking pops the foam
          if (left > 0) f.life = side * left;
          else if (spring) fizzFree(f);
          else fizzScatter(t, p, f);
          continue;
        }
      }
      const float r = fizzR(p, f.v), wlo = wall + r, whi = H - wlo; const bool grip = hold && whi > wlo;
#ifdef FIZZ_PROF
      if (grip && held(f)) FS_CNT(FS_HELD, 1);
#endif
      if (grip && held(f) && frand() >= letGo) f.x += vx * dt;   // held by the glass: slides along it
      else {
        const bool inBore = f.y > wlo && f.y < whi;   // not one letting go, already on the glass row
        f.y += vy * f.v * dt;
        f.x += vx * f.v * dt;
        if (grip && inBore && (vy < 0 ? f.y < wlo : f.y > whi)) {   // carried into the glass: held, or coalesces into a held bubble
          f.y = vy < 0 ? wlo : whi;
          bool merge = false;
          FZ_T0(mg0);
          for (int j = 0; j < t.fizzN; j++) {
            const Fizz &g = t.fizz[j];
            if (j == k || !held(g)) continue;
            const float m = r + fizzR(p, g.v) + 0.5f, dx = g.x - f.x, dy = g.y - f.y;
            if (dx * dx + dy * dy < m * m) { merge = true; break; }
          }
          FS_ADD(FS_CYC_MERGE, mg0);
          if (merge) { fizzFree(f); continue; }
        }
      }
      // Vertical exit: once fully behind the wall band, respawn fully behind the opposite one and rise out of it.
      const float hide = fizzHideY(p, f.v);
      if (f.y < hide || f.y >= H - hide) {
        if (spring) fizzFree(f);
        else { f.v = fizzV(); const float h = fizzHideY(p, f.v); f.y = vy <= 0 ? H - h : h; fizzRespawnX(t, p, f, -1); f.z = fizzZ(); }
        continue;
      }
      // The flow carrying its rim within FOAM_CATCH of a surface (the whole disc, so big bubbles never poke
      // through), or into the foam already there (it joins at the back): at the surface the rise heads for it
      // parks (settleFoam); anywhere else it is recycled at the side the flow comes from. A bubble the flow does
      // not carry into a surface only rides it, centre held inside, floating half out like the foam.
      const bool outR = vx > 0 && f.x > discFitLow(t.fizzSurf, H, f.y, r, 1) - FOAM_CATCH && f.x > discFit(t.fizzSurf, H, f.y, r, 1) - FOAM_CATCH,
                 outL = vx < 0 && -f.x > discFitLow(t.fizzSurfL, H, f.y, r, -1) - FOAM_CATCH && -f.x > discFit(t.fizzSurfL, H, f.y, r, -1) - FOAM_CATCH;
#ifdef FIZZ_PROF
      FZ_T0(tf0);
      const bool touch = (side > 0 && outR) || (side < 0 && outL) || (side != 0 && touchesFoam(t, w, f, r, p, side));
      FS_ADD(FS_CYC_TOUCH, tf0);
      if (touch) { f.life = side * p.fizzFoamLife * (0.5f + frand()); parked(k, r); }
#else
      if ((side > 0 && outR) || (side < 0 && outL) || (side != 0 && touchesFoam(t, w, f, r, p, side))) {
        f.life = side * p.fizzFoamLife * (0.5f + frand()); parked(k, r);
      }
#endif
      else if ((outR || outL) && spring) fizzFree(f);
      else if (outR || outL) { f.v = fizzV(); f.y = fizzSpawnY(p, H, f.v); fizzRespawnX(t, p, f, vx < 0 ? 0 : 1); f.z = fizzZ(); }
      else f.x = fmx(-foamFront(t.fizzSurfL, H, f.y, -1), fmn(foamFront(t.fizzSurf, H, f.y, 1), f.x));
    }
    FS_ADD(FS_CYC_LOOP, lp0);
    FZ_T0(cd0);
    if (spring) {
      // Cadence: fizzSourceRate bubbles/s (shaking nucleates up to twice as many), each into an idle slot (the first,
      // else a new one); idle slots at the end are dropped, so the loops stay as short as the bubbles in flight.
      // The tube holds at most its fizzCount share (fizzWant, foam included): at it a birth waits for a bubble to
      // leave, keeping one birth of credit and no more, so a stream the tilt keeps in the liquid (a drift that
      // stalls or keeps reversing) thins out instead of filling the pool, and no burst follows. Bubbles already
      // over a count that dropped (a shorter column) live on. See sim.
      const int cap = fizzWant(p, len, agitation);   // <= FIZZ_POOL: a slot is always there below it
      int live = 0;
      for (int k = 0; k < t.fizzN; k++) if (t.fizz[k].v != 0) live++;
      t.springClock += fmx(0, p.fizzSourceRate) * (1 + (agitation < 0.05f ? 0 : agitation)) * dt;
      int slot = 0;
      while (t.springClock >= 1) {
        if (live >= cap) { t.springClock = 1; break; }
        while (slot < t.fizzN && t.fizz[slot].v != 0) slot++;
        if (slot == t.fizzN) t.fizz[t.fizzN++] = { 0, 0, 0, 0, 0 };
        if (springBirth(t)) springSpawn(t, p, t.fizz[slot]); else fizzScatter(t, p, t.fizz[slot]);
        t.springClock -= 1; live++;
      }
      while (t.fizzN > 0 && t.fizz[t.fizzN - 1].v == 0) t.fizzN--;
    }
    FS_ADD(FS_CYC_CADENCE, cd0);
    FZ_T0(se0);
    if (side != 0) settleFoam(t, p, speed, side > 0 ? t.fizzSurf : t.fizzSurfL, side, dt, glass, vy);
    FS_ADD(FS_CYC_SETTLE, se0);
  }
  FS_ADD(FS_CYC, st0);
}
// The pose a tube's fizz is stepped with is fizzPhys's key light (FizzLook::fizzUp; sim stepFizzTube). Stored out of IRAM, in
// this wrapper: in the kernel (inline or by a call) its code grew by 40..100 B, and IRAM is internal RAM.
void stepFizzTube(int idx, const Params &p, float dt, float along, float across, float agitation, const Pose &pose) {
  if (FizzLook *const l = tubeAt(idx).look) l->fizzUp = pose;   // (render_init allocates it)
  stepFizzTubeK(idx, p, dt, along, across, agitation, pose);
}
void stepFizz(const Params &pH, const Params &pM, float dt, float along, float across, float agitation, const Pose &pose) {
  stepFizzTube(0, pH, dt, along, across, agitation, pose); stepFizzTube(1, pM, dt, along, across, agitation, pose);
}
#if TUBE_COUNT == 3
void stepFizz(const Params &pH, const Params &pM, const Params &pS, float dt, float along, float across, float agitation, const Pose &pose) {
  stepFizz(pH, pM, dt, along, across, agitation, pose); stepFizzTube(2, pS, dt, along, across, agitation, pose);
}
#endif

// Magnification for a bubble of radius r at float row y: mean of the row table over the rows the
// pre-squashed sprite covers, iterated once (see sim fizzMag). Single-row reads snap between rows.
#pragma GCC pop_options
static float fizzMag(const float *mag, int H, float y, float r) {
  float m = 1;
  for (int it = 0; it < 2; it++) {
    // Clamp into the tube with a <= b: a bubble stranded past a shrunken tube (tubeHeight pushed while fizz
    // is on) otherwise gets an empty range, magnification 0 and an unbounded draw loop (task-wdt on core 0).
    float ry = r / m;
    int a = (int)fmn(H - 1, fmx(0, ffloor(y - ry))), b = (int)fmx(a, fmn(H - 1, fceil(y + ry)));
    float s = 0; for (int i = a; i <= b; i++) s += mag[i];
    m = s / (b - a + 1);
  }
  return m;
}
// Lens magnification per row: rendered lens (supersampled row map, per source row) x physical glass
// (topLens, continuous) x center-weighted fizzSquash. See sim lensMagRows.
inline float Tube::fizzSquashRow(const Params &p, int y) const {
  float d = (y + 0.5f - H / 2.0f) / (H / 2.0f);   // full fizzSquash at mid-height, ~1 at the edges
  return 1 + (p.fizzSquash - 1) * (1 - d * d);
}
static bool lensExponent(float lens, float curve, float &strength, float &e) {
  float signedCurve = lens < 0 ? -curve : curve; strength = fabsf(lens);
  if (strength == 0 || signedCurve == 0) return false;
  e = signedCurve > 0 ? 1 + signedCurve * 2 : 1 / (1 - signedCurve * 2);
  return true;
}
void Tube::lensMagRows(const Params &p, float *rows) const {
  for (int y = 0; y < H; y++) rows[y] = 1;
  float curve = clampf(p.lensCurve, -3, 3), strength, e;
  if (lensExponent(clampf(p.lens, -1, 1), curve, strength, e)) {
    // Supersampled row map averaged per source row (see sim); dropped rows inherit the previous row.
    const int N = 8;
    float sum[TUBE_HEIGHT_MAX] = {0}, cnt[TUBE_HEIGHT_MAX] = {0};
    for (int i = 0; i < H * N; i++) {
      float d = ((i + 0.5f) / N - H / 2.0f) / (H / 2.0f), u = fabsf(d);
      float s = (d < 0 ? -1 : 1) * ((1 - strength) * u + strength * powf(u, e));
      int src = (int)clampf(ffloor(H / 2.0f + s * H / 2.0f), 0, H - 1);
      sum[src] += 1 / ((1 - strength) + strength * e * powf(u, e - 1)); cnt[src]++;
    }
    float last = 1;
    for (int y = 0; y < H; y++) if (cnt[y] > 0) { last = sum[y] / cnt[y]; break; }
    for (int y = 0; y < H; y++) rows[y] = cnt[y] > 0 ? (last = sum[y] / cnt[y]) : last;
  }
  if (lensExponent(clampf(p.topLens, -1, 1), curve, strength, e)) {
    for (int y = 0; y < H; y++) {
      float u = fmx(1.0f / H, fabsf((y + 0.5f - H / 2.0f) / (H / 2.0f)));
      rows[y] /= (1 - strength) + strength * e * powf(u, e - 1);
    }
  }
  for (int y = 0; y < H; y++) rows[y] = clampf(rows[y] * fizzSquashRow(p, y), 0.2f, 5);
}

// ---------------------------------------------------------------------------------------------
// tube
// ---------------------------------------------------------------------------------------------
// Row coordinate -1..1 as seen through the physical glass (meniscusLens, same warp as topLens).
static float lensRow(float d, const Params &p) {
  float lens = clampf(p.meniscusLens, -1, 1), strength = fabsf(lens);
  float curve = clampf(p.lensCurve, -3, 3), signedCurve = lens < 0 ? -curve : curve;
  if (strength == 0 || signedCurve == 0) return d;
  float exponent = signedCurve > 0 ? 1 + signedCurve * 2 : 1 / (1 - signedCurve * 2);
  float u = fabsf(d);
  return (d < 0 ? -1 : 1) * ((1 - strength) * u + strength * powf(u, exponent));
}
// Contact-angle meniscus, the same for both ends of a slug (sim capShape): a spherical cap set by the
// end's contact angle — the static angle moved by the hydrostatic head along the slug (tilt = along
// follower into this end) and by the column's travel against the pinned wall ring (pin, px), held within
// the hysteresis band; a dragged line (lineV = outward px/s, 0 while held) is pushed further by
// Cox–Voinov. side = across follower (sag ∝ Bond number), cap = wobble, k = per-end short-column limit
// (sim capScale).
#define MENISCUS_SAG_K 1.0f
// Pinned like the fizz stepping (no fused multiply-add): its shape feeds the fizz's frame inputs (drawTube).
__attribute__((optimize("fp-contract=off"))) CapShape Tube::capShape(const Params &p, float len, float tilt, float side, float cap, float pin, float lineV) const {
  const ContactLeads cl = contactLeads(p, len, tilt, MM_PER_PX_AT(TUBE_PX_SCALE(idx)));
  const float R = cl.R, rad = (float)M_PI / 180, PI = (float)M_PI;
  // the held ring's lead inside the band, back to its angle (lead = R·tan(pi/4 - theta/2))
  float th = PI / 2 - 2 * atanf(clampf(cl.rest - pin, cl.adv, cl.rec) / R);
  float dyn = fmx(0, p.contactDyn) * rad, g = dyn * dyn * dyn / FILM_FULL_PX_S_AT(TUBE_PX_SCALE(idx));
  th = cbrtf(clampf(th * th * th + g * lineV, 0, PI * PI * PI));
  float lc = fmx(0.1f, p.capLength), Rmm = R * MM_PER_PX_AT(TUBE_PX_SCALE(idx));
  CapShape c;
  c.cosT = cosf(th);
  float sinT = sinf(th);
  c.h = R * c.cosT / (1 + sinT);
  c.asym = MENISCUS_SAG_K * (Rmm / lc) * (Rmm / lc) * side * (c.cosT < 0 ? -1.0f : c.cosT > 0 ? 1.0f : 0.0f);
  c.cap = cap;
  c.k = fmn(1, fmx(0, len) / 2 / fmx(1, fabsf(c.h) * (1 + fabsf(c.asym)) + fabsf(cap)));
  return c;
}
// Cap profile: px the surface at row ry leads the surface centre along +x: the spherical cap through
// the ring (stable form), sagged by the across tilt (clamped at 0), minus the wobble mode u^2. See sim edgeCap.
inline float Tube::edgeCap(int ry, const CapShape &c) const {
  const float R = rc.boreR, u2 = rc.rowU2[ry];
  float sphere = c.cosT * R * u2 / (1 + sqrtf(fmx(0, 1 - c.cosT * c.cosT * u2)));
  return sphere * fmx(0, 1 + c.asym * rc.rowD[ry]) - c.cap * u2;
}
// Px an end's cap can reach into the column at a wall row (0 for a concave cap at rest): what the two leans of
// a free slug have to leave of the gap between the edge centres (sim edgeSkews).
static inline float capReach(const CapShape &c) {
  return c.k * fmx(0, fabsf(c.h * c.asym) + fabsf(c.cap) - c.h);
}
// tanA = the end's skew, px per row, hoisted per tube (was recomputed per row).
inline float Tube::edgeX(int ry, float xe, float tanA, const CapShape &c) const {
  const float yc = (H - 1) / 2.0f;
  return xe + tanA * (ry - yc) + c.k * edgeCap(ry, c);
}
// Home-end edge of a free slug centred at xs: mirror image of edgeX (its CapShape takes the mirrored
// forcing, tanA is the home end's own skew), flattening onto the end cap.
inline float Tube::edgeXL(int ry, float xs, float tanA, const CapShape &c) const {
  const float yc = (H - 1) / 2.0f;
  return xs + fmn(1, xs / 8) * (tanA * (ry - yc) - c.k * edgeCap(ry, c));
}
// Wall-ring lead: the contact ring all round the bore (edgeCap at u = 1, across sag interpolated
// by the row's d) — one x per row seen side-on; the visible surface at a row is the lens between
// edgeCap (the mid-depth section) and this. Meets edgeCap at the wall rows. See sim wallCap.
inline float Tube::wallCap(int ry, const CapShape &c) const {
  return c.h * fmx(0, 1 + c.asym * rc.rowD[ry]) - c.cap;
}
inline float Tube::wallX(int ry, float xe, float tanA, const CapShape &c) const {
  const float yc = (H - 1) / 2.0f;
  return xe + tanA * (ry - yc) + c.k * wallCap(ry, c);
}
inline float Tube::wallXL(int ry, float xs, float tanA, const CapShape &c) const {
  const float yc = (H - 1) / 2.0f;
  return xs + fmn(1, xs / 8) * (tanA * (ry - yc) - c.k * wallCap(ry, c));
}
// Desk view (sim lidSlope, docs/tilted-fizz-deskview.md): the lid's slope T = tan tau + tan(e - tau), tau = the stand's
// back tilt (TubeState.backTilt), e = viewElevation; 0 = off (landscape, or viewElevation 0).
// lidAngles: tau clamped to poseBackTilt's range (t) and delta = e - t, the view's elevation above the screen normal,
// at most LID_DELTA_MAX: tipped forward past e - 75 deg the eye would graze the glass (tan delta -> inf at 90 deg: T and
// the fizz's 1 / cos delta blow up); bounded there, continuous in tau, used by T and the fizz alike (fizzLidOf).
#define LID_DELTA_MAX 75.0f
// delta for a tilt t: the eye's elevation e (not keyed: a positive e stays positive) less t, at most LID_DELTA_MAX (sim
// lidDeltaOf): the law and the rows take it for the keyed t (Astra review 6: keyed independently, t and delta could cancel
// to a zero slope at a small positive e).
static inline float lidDeltaOf(const Params &p, float t) {
  const float rad = (float)M_PI / 180, e = fmn(80, p.viewElevation) * rad;
  return fmn(e - t, LID_DELTA_MAX * rad);
}
static inline void lidAngles(const Params &p, float tau, float &t, float &d) {
  const float rad = (float)M_PI / 180, hi = BACK_TILT_MAX_DEG * rad;
  t = fmn(hi, fmx(-hi, tau)); d = lidDeltaOf(p, t);   // poseBackTilt's range (signed: < 0 forward)
}
// The viewing angle is unknown: the lid assumes the eye at viewElevation e and scales with the stand's tilt tau (sim
// lidSlope): far back the eye sits below the screen normal and looks along the tube's end, the capillary-held end
// meniscus edge-on, so the lid fades out, 1 - smoothstep(lo, lo + LID_BACK_FADE_W, tau), lo = min(e + LID_BACK_FADE0,
// BACK_TILT_MAX_DEG - LID_BACK_FADE_W): the fade ends by tau's clamp (e > 20: it would stop part-way, a lid left face up);
// e <= 20 (the user's look): lo = e + LID_BACK_FADE0 as before, bit for bit (the branch is picked in degrees);
// tipped forward (the user tilts it to look in) it grows, 1 + LID_FWD_GAIN smoothstep(0, LID_FWD_FULL, -tau).
#define LID_BACK_FADE0 -5.0f
#define LID_BACK_FADE_W 30.0f
#define LID_FWD_GAIN 0.2f
#define LID_FWD_FULL 30.0f
static inline float lidSmooth(float x) { const float t = clampf(x, 0, 1); return t * t * (3 - 2 * t); }
// The presentation's fade and gain (back x fwd, in [0, 1.2]; sim lidFade): the drawn lid is the keyed pose's rows times
// this (lidK), never divided by a keyed slope.
static inline void lidFadeTerms(const Params &p, float tau, float &t, float &d, float &back, float &fwd) {
  const float rad = (float)M_PI / 180, e = fmn(80, p.viewElevation) * rad;
  lidAngles(p, tau, t, d);
  const float loMax = BACK_TILT_MAX_DEG - LID_BACK_FADE_W, lo = fmn(80, p.viewElevation) + LID_BACK_FADE0 <= loMax ? e + LID_BACK_FADE0 * rad : loMax * rad;
  back = 1 - lidSmooth((t - lo) * (1 / (LID_BACK_FADE_W * rad)));
  fwd = 1 + LID_FWD_GAIN * lidSmooth(-t * (1 / (LID_FWD_FULL * rad)));
}
static inline float lidSlope(const Params &p, float tau) {
  if (!p.vertical || !(p.viewElevation > 0)) return 0;
  float t, d, back, fwd; lidFadeTerms(p, tau, t, d, back, fwd);
  const float geo = tanf(t) + tanf(d);
  return fmx(1e-6f, geo * back * fwd);   // on stays on (a faded lid is a flat line, not the side view's band: no jump)
}
static inline float lidFade(const Params &p, float tau) {
  float t, d, back, fwd; lidFadeTerms(p, tau, t, d, back, fwd);
  return back * fwd;
}


// applyLens's nearest-row map (shown row yd shows drawn row src[yd]), float32 step by step, no fused multiply-add (the LCD
// build contracts float products into madd.s by default: H 25, lens 0.25 / curve 0.5 then picked another row on the board
// than the sim's float32 map, render.ts lensSourceRows, and the host's). On / pos: the lens is on, its curve positive.
static void __attribute__((noinline, optimize("fp-contract=off"))) lensRowMap(const Params &p, int H, int16_t *src, bool &on, bool &pos) {
  float lens = clampf(p.lens, -1, 1), curve = clampf(p.lensCurve, -3, 3);
  float signedCurve = lens < 0 ? -curve : curve, strength = fabsf(lens);
  on = !(strength == 0 || signedCurve == 0); pos = signedCurve > 0;
  float exponent = signedCurve > 0 ? 1 + signedCurve * 2 : 1 / (1 - signedCurve * 2);
  for (int yd = 0; yd < H; yd++) {
    float d = (yd + 0.5f - H / 2.0f) / (H / 2.0f), u = fabsf(d);
    float s = (d < 0 ? -1 : 1) * ((1 - strength) * u + strength * powf(u, exponent));
    src[yd] = (int16_t)clampf(ffloor(H / 2.0f + s * H / 2.0f), 0, H - 1);
  }
}
void Tube::buildRowCache(const Params &p, uint32_t gen) {
  if (rc.valid && rc.gen == gen && rc.H == H) { if (rc.shadeY0 != baseY) buildShade(p); return; }
  rc.valid = true; rc.gen = gen; rc.H = H;
  markSourceRows(H, p.tickLens, rc.tickWet);
  markSourceRows(H, p.tickDryLens, rc.tickDry);
  rc.tickFollow = rearTicksFollowDigits(p);
  if (rc.tickFollow) {
    markSourceOffsets(H, p.digitDryLens, digitOff); markSourceOffsets(H, p.bottomLens, digitOff + TUBE_HEIGHT_MAX);
    const MarkWarp tick(p.tickDryLens), digit(p.digitDryLens);
    const float heights[2][2] = {{p.tickMinorHeightH, p.tickMajorHeightH}, {p.tickMinorHeightM, p.tickMajorHeightM}};
    for (int m = 0; m < 2; m++) for (int j = 0; j < 2; j++) {
      const float h = fmx(0, jround(heights[m][j])), t = clampf((h - H / 2.0f) / (H / 2.0f), -1, 1), u = tick.inv(fabsf(t));
      rc.tickEdge[m][j] = (t < 0 ? -1 : t > 0 ? 1 : 0) * digit.at(u) * H / 2.0f;
    }
  }
  lensMagRows(p, rc.mag);
  lensRowMap(p, H, rc.lensSrc, rc.lensOn, rc.lensPos);
  buildShade(p);
  const float yc = (H - 1) / 2.0f;
  rc.boreR = boreR(p);
  // wall-band ease (sim boreRow): D = outer / bore radius, eased from a0 onto 1 at the outer edge
  // with g(s) = (4 - n)s^3 + (n - 3)s^4 (n <= 4) or s^n: no s^2 term, so a 0°/180° cap meets the edge flat
  const float easeD = yc / rc.boreR, easeA0 = fmx(0, 2 - easeD), easeDl = 1 - easeA0, easeTau = easeD - easeA0;
  const float easeN = easeTau / easeDl;
  for (int ry = 0; ry < H; ry++) {
    int x0 = 0;
    if (p.cornerR > 0) {
      float r = fmn(p.cornerR, H / 2.0f), dy = fabsf(ry - yc);
      if (dy > yc - r) { float k = (dy - (yc - r)) / r; x0 = (int)jround(r - sqrtf(fmx(0, 1 - k * k)) * r); }
    }
    rc.capX0[ry] = x0;
    // across the bore; the wall band eases C1 onto the contact ring at the outer edge (sim boreRow)
    const float a = fabsf(ry - yc) / rc.boreR;
    float ua = easeD <= 1 ? fmn(1, a) : a;
    if (easeD > 1 && a > easeA0) {
      const float s = fmx(0, easeD - a) / easeTau, s3 = s * s * s;
      ua = 1 - easeDl * (easeN <= 4 ? (4 - easeN) * s3 + (easeN - 3) * s3 * s : powf(s, easeN));
    }
    float d = lensRow(ry < yc ? -ua : ua, p), u = fabsf(d);
    rc.rowD[ry] = d; rc.rowU2[ry] = u * u;
  }
  RGB hi888 = ambientize(scale(hexToRgb(p.liquidHi), p.brightness * p.liquidBright), ambientBodyL(p), ambientAmt(p));
  rc.hiC = q(hi888);
  { const float l = luma(hi888); rc.blickN = q({l, l, l}); }   // the blick: no hue, the old liquidHi blick's brightness (sim)
  // pure liquid colour (no transparency mix) halfway to the highlight: brighter and more saturated than the body
  RGB liquid888 = scale(hexToRgb(p.liquid), p.brightness * p.liquidBright);
  rc.lensC = q(mix(liquid888, hi888, 0.55f));
  rc.darkC = q(scale(liquid888, 0.35f));
  // surfaceTone >= 0: a lighter surface goes to the highlight; < 0: optical depth (model C, surfaceDepth), no black mix
  rc.toneC = rc.hiC; rc.toneT = p.surfaceTone < 0 ? 0 : alphaT(fmn(1, fabsf(p.surfaceTone)));
  surfaceDepth(p, rc.depthOn, rc.depthM, rc.depthK);
}

void Tube::applyLens(const Params &p) {
  if (!rc.lensOn) return;
  auto copyRow = [&](int yd) {
    int sy = rc.lensSrc[yd];
    if (sy != yd) memcpy(FB + (size_t)yd * PANEL_W, FB + (size_t)sy * PANEL_W, PANEL_W * 2);
  };
  if (rc.lensPos) {
    for (int yd = 0; yd < H / 2; yd++) copyRow(yd);
    for (int yd = H - 1; yd >= H / 2; yd--) copyRow(yd);
  } else {
    for (int yd = H / 2 - 1; yd >= 0; yd--) copyRow(yd);
    for (int yd = H / 2; yd < H; yd++) copyRow(yd);
  }
}

// The per-group sums of one rebuild (single precision, every operation rounded: sim edgeShadeRows Math.fround; no fused
// multiply-add): rays landing on the drawn tube (J: RodRays j for the tube's parity, j < groups; past TIR never), rows
// from `plateau` on pooled into group `plateau`; w = min(r cE, 1) = sqrt(min(x / x_e, 1)) (cE infinite: x_e 0, every
// ray at the edge's target), the target L* = Lc - D w^q2, its luminance Y_t, num += tau Y_t, den += tau^2.
static void __attribute__((noinline, optimize("fp-contract=off"))) rodSums(const RodRays &ry, const int16_t *J, int groups, int plateau, float cE, float Lc,
                                                                          float D, int q2, float *num, float *den) {
  const float k116 = (float)(1.0 / 116), k903 = (float)(27.0 / 24389);
  for (int j = 0; j <= plateau; j++) num[j] = den[j] = 0;
  for (int i = 0; i < ROD_RAYS; i++) {
    int j = J[i];
    if (j >= groups) continue;   // off the drawn tube, past TIR (ROD_NOROW)
    if (j > plateau) j = plateau;
    float w = ry.r[i] * cE; if (w > 1.0f) w = 1.0f;
    float vq = w;
    for (int m = 1; m < q2; m++) vq = vq * w;
    const float L = Lc - D * vq;
    float Y;
    if (L > 8.0f) { const float t = (L + 16.0f) * k116; Y = t * t * t; } else Y = L * k903;
    num[j] = num[j] + ry.tau[i] * Y; den[j] = den[j] + ry.tau2[i];
  }
}
// The code factor of a linear panel factor a (gamma 2.2: F^2.2 = a, i.e. F^11 = a^5), fixed 24-step bisection.
static double rodGammaInv(double a) {
  if (!(a > 0)) return 0;
  if (a >= 1) return 1;
  const double a2 = a * a, a5 = a2 * a2 * a;
  double lo = 0, hi = 1;
  for (int i = 0; i < 24; i++) {
    const double m = (lo + hi) / 2, m2 = m * m, m4 = m2 * m2, m8 = m4 * m4;
    if (m8 * m2 * m < a5) lo = m; else hi = m;
  }
  return (lo + hi) / 2;
}
// The edge end's lightness (sim render.ts rodLightness / rodLightnessInv, the same operations): CIE L* of the code factor
// F on the gamma 2.2 panel, Y = F^2.2 (Y^5 = F^11) and Y^(1/3) by fixed 32-step bisections; and the code factor of a
// lightness L (Y exact, then rodGammaInv).
static double rodLightness(double F) {
  if (!(F > 0)) return 0;
  if (F >= 1) return 100;
  const double F2 = F * F, F4 = F2 * F2, F11 = F4 * F4 * F2 * F;
  double lo = 0, hi = 1;
  for (int i = 0; i < 32; i++) { const double m = (lo + hi) / 2, m2 = m * m; if (m2 * m2 * m < F11) lo = m; else hi = m; }
  const double Y = (lo + hi) / 2;
  if (!(Y > 216.0 / 24389)) return Y * (24389.0 / 27);
  lo = 0; hi = 1;
  for (int i = 0; i < 32; i++) { const double m = (lo + hi) / 2; if (m * m * m < Y) lo = m; else hi = m; }
  return 116 * ((lo + hi) / 2) - 16;
}
static double rodLightnessInv(double L) {
  if (!(L > 8)) return rodGammaInv(L * 27 / 24389);
  const double t = (L + 16) / 116;
  return rodGammaInv(t * t * t);
}
// Edge shade factors (sim edgeShadeRows) for the tube at canvas rows [baseY, baseY + H): the perceptual profile of
// docs/edge-shade-session/astra-model.md section 3, the same operations in the same order on both sides (doubles; the
// ray sums in single precision, rodSums), fixed steps.
// Target lightness along the apparent offset x: L*(x) = Lc - (Lc - Le) min(x / x_e, 1)^q, Le = 100 (1 - s), Lc = 100 -
// 12 s (s edgeShade, q edgeShadeShape in half steps: sqrt and products), x_e the inner ray of the fold cover's row dP
// (edgeShadeFold, as before); Y_t its CIE luminance. Each panel row's group (rays that land on it, rows from the row
// boundary nearest dP on are one pooled group, the plateau) takes the least-squares linear factor a = sum tau Y_t / sum
// tau^2, its code factor F = clip(a^(1/2.2), 1 - s, 1); a row no ray reaches the plateau's (an empty plateau 1 - s:
// a tube shorter than one row past the cut). Rays off the drawn tube and past TIR count nowhere. A canvas row covers the panel's
// rows [bs(y), bs(y + 1)) (display_lcd316.cpp bStart; one each at 320 and on the AMOLED): its factor the mean of
// theirs, T = 256 - round(256 F). The edge end first (edgeShadeEnd e, edgeShadeEndWidth w), on each panel row r rows in
// from the outermost (its own group, also inside the pooled plateau), in L*: b the last row of the run from the edge
// whose rounded F0 equals the edge's (the old grey band), W = max(w (b + 1), 1) rows, D = (1 - min(r / W, 1))^2, target
// L*_r = L*(F0_r) - (L*(F0_r) - L*(F0_0) (1 - 0.75 e)) D, F_r = min(F(L*_r), F0_r) (rodLightness); rows from W on and
// e 0: F0 as is. Shading on with either strength (F0 1 at edgeShade 0). Again with the row cache (gen) and when the
// tube moves; ~ROD_RAYS ray steps a tube.
void Tube::buildShade(const Params &p) {
  rc.shadeY0 = baseY;
#ifdef BOARD_LCD316
  const int R = LCD_PANEL_H;
#else
  const int R = PANEL_H;
#endif
  auto bs = [&](int y) { return (y * R + PANEL_H - 1) / PANEL_H; };
  const float k = p.edgeShade > 0 ? p.edgeShade < 1 ? p.edgeShade : 1.0f : 0.0f;
  const float fold = !(p.edgeShadeFold == p.edgeShadeFold) ? 0.4f : p.edgeShadeFold < 0 ? 0.0f : p.edgeShadeFold > 1 ? 1.0f : p.edgeShadeFold;
  const float sh = !(p.edgeShadeShape == p.edgeShadeShape) ? 1.5f : p.edgeShadeShape < 0.5f ? 0.5f : p.edgeShadeShape > 3 ? 3.0f : p.edgeShadeShape;
  const int q2 = (int)floorf(sh * 2 + 0.5f);   // half steps (clamped before the cast); a stored NaN: 1.5
  const float e = p.edgeShadeEnd > 0 ? p.edgeShadeEnd < 1 ? p.edgeShadeEnd : 1.0f : 0.0f;   // (a NaN: 0)
  const float ew = !(p.edgeShadeEndWidth == p.edgeShadeEndWidth) ? 1.0f : p.edgeShadeEndWidth < 0.05f ? 0.05f : p.edgeShadeEndWidth > 1 ? 1.0f : p.edgeShadeEndWidth;
  const int p0t = bs(baseY), p1t = bs(baseY + H), span = p1t - p0t;
  const double c = (p0t + p1t) / 2.0, pitch = shadePitch(), o = span % 2 == 0 ? 0.5 : 0.0;
  rc.shadeOn = k > 0 || e > 0;
  RodCache &rd = *rod;
  if (rc.shadeOn && !(rd.y0 == baseY && rd.H == H && rd.k == k && rd.fold == fold && rd.q2 == q2 && rd.end == e && rd.endW == ew)) {
    const int64_t t0 = SHADE_NOW();
    const double s = k;
    if (rd.cutFold != fold) {   // (a strength or shape drag keeps them)
      double d = rodScreen(rodSF + (double)fold * (rodST - rodSF), rodR, ROD_GAP_MM, ROD_N);
      if (!(d > 0)) d = 0;   // a cover reaching past the fold-back's turn through the centre: the whole tube at full depth
      rd.dP = d; rd.sE = d > 0 ? rodInner(d, rodR, ROD_GAP_MM, ROD_N, rodSF) : 0; rd.cutFold = fold;
    }
    const double dP = rd.dP, sE = rd.sE;
    int plateau = (int)floor(dP / pitch - o + 1.0); if (plateau < 0) plateau = 0;   // the row boundary nearest dP
    const int groups = (span + 1) / 2;
    if (plateau > groups) plateau = groups;
    if (groups >= ROD_GROUPS) abort();   // cannot happen (ROD_GROUPS): a tube taller than the strip
    rodSums(*rays, rays->j[span % 2], groups, plateau, sE > 0 ? (float)sqrt(1 / sE) : INFINITY, (float)(100 - 12 * s),
            (float)((100 - 12 * s) - 100 * (1 - s)), q2, rd.num, rd.den);
    auto solve = [&](int j, double empty) {
      if (!(rd.den[j] > 0)) return empty;
      const double F = rodGammaInv((double)rd.num[j] / (double)rd.den[j]);
      return F < 1 - s ? 1 - s : F > 1 ? 1 : F;
    };
    rd.F[plateau] = solve(plateau, 1 - s);
    for (int j = 0; j < plateau; j++) rd.F[j] = solve(j, rd.F[plateau]);
    for (int j = 0; j < groups; j++) rd.G[j] = rd.F[j < plateau ? j : plateau];
    if (e > 0 && groups > 0) {   // the edge end, binary64 in the spec's order (no contraction: the file's fp flags)
      const int top = groups - 1;
      const double K0 = floor(256 * rd.G[top] + 0.5);
      int b = 0;
      while (b < top && floor(256 * rd.G[top - b - 1] + 0.5) == K0) b++;
      double W = (double)ew * (b + 1); if (W < 1) W = 1;
      const double Le = rodLightness(rd.G[top]) * (1 - 0.75 * (double)e);   // never black: e 1 = a quarter of the band's L*
      for (int r = 0; r <= top && r < W; r++) {
        const double u = 1 - r / W, D = u * u, F0 = rd.G[top - r], L0 = rodLightness(F0);
        const double F = rodLightnessInv(L0 - (L0 - Le) * D);
        if (F < F0) rd.G[top - r] = F;
      }
    }
    rd.plateau = plateau;
    rd.y0 = baseY; rd.H = H; rd.k = k; rd.fold = fold; rd.q2 = q2; rd.end = e; rd.endW = ew;
    const uint32_t us = (uint32_t)(SHADE_NOW() - t0);
    shadeBuildUs[idx] = us; if (us > shadeBuildMaxUs[idx]) shadeBuildMaxUs[idx] = us; shadeBuilds[idx]++;
  }
  for (int y = 0; y < H; y++) {
    int T = 0;
    if (rc.shadeOn) {
      const int p0 = bs(baseY + y), p1 = bs(baseY + y + 1);
      double sum = 0;
      for (int q = p0; q < p1; q++) {
        const int j = (int)floor(fabs(q + 0.5 - c) - o + 0.5);   // < groups
        sum += rd.G[j];
      }
      T = 256 - (int)floor(256 * (sum / (p1 - p0)) + 0.5);
    }
    rc.shadeT[y] = (uint16_t)T;
  }
  // Folded per drawn row (RowCache shadeF / postT / lensMap); sim edgeShadeFold the same.
  rc.shadeVer++; rc.shadeConf = false; rc.spareN = 0; rc.spareS0 = (H + 7) & ~7; rc.spareOk = true;
  for (int y = 0; y < H; y++) rc.postT[y] = 0;
  if (!rc.lensOn) { memcpy(rc.shadeF, rc.shadeT, H * sizeof(uint16_t)); return; }
  for (int y = 0; y < H; y++) rc.shadeF[y] = 0xffff;
  for (int y = 0; y < H; y++) {   // a drawn row takes the lightest factor of its shown rows
    uint16_t &t = rc.shadeF[rc.lensSrc[y]];
    if (t == 0xffff || rc.shadeT[y] < t) t = rc.shadeT[y];
  }
  for (int y = 0; y < H; y++) if (rc.shadeF[y] == 0xffff) rc.shadeF[y] = 0;   // no shown row: never seen
  // A darker shown row of a conflict: its drawn row (folded at the lighter factor F) darkened on by postT, the rest of
  // the way: (256 - postT) / 256 = (256 - T) / (256 - F), rounded (one more rounding step, sim the same). As spare rows
  // from a whole 8-row boundary past the tube (the tiles' DMA writes whole 4-row tiles: no cache line shared with
  // them), within the strip's TUBE_HEIGHT_MAX rows.
  for (int y = 0; y < H; y++) {
    const int s = rc.lensSrc[y], F = rc.shadeF[s], T = rc.shadeT[y];
    rc.lensMap[y] = (int16_t)s;
    if (T == F) continue;   // (every shown row of a row without a conflict)
    const int base = 256 - F, keep = 256 - T;   // base > keep >= 0 (F < T <= 256)
    rc.postT[y] = (uint16_t)(256 - (keep * 256 + base / 2) / base);
    rc.shadeConf = true;
    rc.lensMap[y] = (int16_t)(rc.spareS0 + rc.spareN++);
  }
  rc.spareOk = rc.spareS0 + ((rc.spareN + TILE_ROWS - 1) & ~(TILE_ROWS - 1)) <= TUBE_HEIGHT_MAX;   // whole tiles (tile_put)
}

// One row toward black by the channel tables of edgeShade (strip byte order: v = bswap(c), so R5 sits in bits 3..7,
// G in bits 0..2 (high 3) and 13..15 (low 3), B5 in bits 8..12), from src into dst (the same row, or a spare row).
// Two pixels a word where both rows are 4-byte aligned (820-px canvases: every strip and tile row), else one at a time.
TUBE_IRAM static void __attribute__((noinline)) shadeRow(uint16_t *dst, const uint16_t *src, int n, const uint16_t *lut) {
  const uint16_t *const lr = lut, *const lg = lut + 32, *const lb = lut + 96;
  int x = 0;
  if (!(((uintptr_t)src | (uintptr_t)dst) & 2)) {
    const uint32_t *s = (const uint32_t *)src; uint32_t *d = (uint32_t *)dst;
    for (int i = 0, e = n >> 1; i < e; i++) {
      const uint32_t w = s[i];
      const uint32_t a = lr[(w >> 3) & 31] | lg[((w & 7) << 3) | ((w >> 13) & 7)] | lb[(w >> 8) & 31];
      const uint32_t b = lr[(w >> 19) & 31] | lg[((w >> 13) & 0x38) | (w >> 29)] | lb[(w >> 24) & 31];
      d[i] = a | b << 16;
    }
    x = n & ~1;
  }
  for (; x < n; x++) {
    const uint32_t v = src[x];
    dst[x] = lr[(v >> 3) & 31] | lg[((v & 7) << 3) | (v >> 13)] | lb[(v >> 8) & 31];
  }
}
// Row src blended toward black by t into row dst (sim applyEdgeShade's blend565T(c, 0, t) as per-channel tables, the
// same integers: out8 = (in8 (256 - t) + 128) >> 8, in8 the channel expanded to 8 bits).
void Tube::shadeRowTo(uint16_t *d, const uint16_t *s, int t) {
  if (t <= 0) { if (d != s) memcpy(d, s, PANEL_W * 2); return; }
  if (t >= 256) { memset(d, 0, PANEL_W * 2); return; }
  if (t != shadeLutT) {
    const int k = 256 - t;
    for (int c = 0; c < 32; c++) {
      const int o = (((c << 3) | (c >> 2)) * k + 128) >> 11;   // 5-bit channel out
      shadeLutS[c] = (uint16_t)(o << 3); shadeLutS[96 + c] = (uint16_t)(o << 8);
    }
    for (int c = 0; c < 64; c++) {
      const int o = (((c << 2) | (c >> 4)) * k + 128) >> 10;   // 6-bit
      shadeLutS[32 + c] = (uint16_t)((o >> 3) | ((o & 7) << 13));
    }
    shadeLutT = t;
  }
  shadeRow(d, s, PANEL_W, shadeLutS);
}
// The darker shown rows of a conflict (RowCache postT), on the strip after a strip lens: each row in place.
void Tube::postShade() {
  for (int y = 0; y < H; y++) if (rc.postT[y]) { uint16_t *const r = FB + (size_t)y * PANEL_W; TCLIP(r, PANEL_W); shadeRowTo(r, r, rc.postT[y]); }
}
// The push applies the lens (lensOut): the darker shown rows of a conflict as copies at the spare rows lensMap points to,
// for the drawn rows [r0, r1) of rows `rows` (FB's: the band's tile, or the strip), written to the strip `strip`.
void Tube::spareRows(uint16_t *strip, const uint16_t *rows, int r0, int r1) {
  for (int y = 0; y < H; y++) if (rc.postT[y] && rc.lensSrc[y] >= r0 && rc.lensSrc[y] < r1)
    shadeRowTo(strip + (size_t)rc.lensMap[y] * PANEL_W, rows + (size_t)rc.lensSrc[y] * PANEL_W, rc.postT[y]);
}

// ShadePal from the palette, its band rows and the row cache's colours, each darkened by its row's factor.
void Tube::buildShadePal() {
  ShadePal &sp = *palS; const PalCache &pc = *palCache;
  for (int y = 0; y < H; y++) {
    const int T = rc.shadeF[y];
    sp.rows[y] = shade565(pal.rows[y], T); sp.tubeBackRows[y] = shade565(pal.tubeBackRows[y], T);
    sp.bubbleIn[y] = shade565(pal.bubbleIn[y], T); sp.bubbleRim[y] = shade565(pal.bubbleRim, T);
    sp.hiC[y] = shade565(rc.hiC, T); sp.toneC[y] = shade565(rc.toneC, T);
    sp.bandInner[y] = shade565(pc.bandInner[y], T); sp.bandRimC[y] = shade565(pc.bandRimC[y], T);
  }
  sp.valid = true; sp.palVer = pal.ver; sp.shadeVer = rc.shadeVer;
}

// `remaining`: liquid at the right end, draining. Its base is rendered in a mirrored frame, then
// flipped before panel-coordinate marks and bubbles are composited.
// Edge-effect blend tables: (row, k) -> 565, a function of the palette and lightK only. Rebuilt when
// lightK moves (exact compare: at rest it is constant, in motion it changes every frame anyway).
// Front brightening has no table (frontBright is wider than EFFECT_MAX in practice); it takes the direct path below.
// glow: blend(tubeBack, row, min(1, t*t*glowStrength*lightK)) as 565; front: alphaT(min(1, t*t*0.85*lightK*rowK)).
// Index [ry * EFFECT_MAX + k]. Returns nullptr when the effect is wider than the table (caller computes directly).
const uint16_t *Tube::effectTable(EffectTable &T, const Params &p, const uint16_t *back, const uint16_t *rows, uint32_t gen, float lightK, bool glow) const {
  int n = glow ? (int)fceil(p.edgeGlow) : (int)p.frontBright;
  if (n > EFFECT_MAX) return nullptr;
  const uint32_t sv = rc.shadeOn ? rc.shadeVer : 0, pv = rc.shadeOn ? pal.ver : 0;   // the shaded rows (ShadePal) are their own key
  if (T.valid && T.gen == gen && T.H == H && T.lightK == lightK && T.sv == sv && T.pv == pv) return T.c;
  T.valid = true; T.gen = gen; T.H = H; T.lightK = lightK; T.sv = sv; T.pv = pv;
  for (int ry = 0; ry < H; ry++) for (int k = 0; k < n; k++) {
    uint16_t *o = T.c + ry * EFFECT_MAX + k;
    if (glow) { float t = 1 - k / p.edgeGlow; *o = blend565(back[ry], rows[ry], fmn(1, t * t * p.glowStrength * lightK)); }
    else { float t = 1 - (k + 1) / p.frontBright; *o = (uint16_t)alphaT(fmn(1, t * t * 0.85f * lightK * pal.rowK[ry])); }
  }
  return T.c;
}

// No fused multiply-add here (its pixel kernels keep theirs): the fizz's frame inputs it publishes (fizzSurf / strokes,
// fizzLen, the lid) are then the host's, so the board's fizz state matches the host's (`X`, check_fizz_steps HARNESS).
__attribute__((optimize("fp-contract=off"))) void Tube::drawTube(int y0, const TubeState &st, const Params &p, uint32_t gen, int ticksN) {
  TU_T0();
  TubeState s = st;
  const bool mir = mirrored(p);
  if (mir) { s.fillPos = -st.fillPos; s.edgeLight = -st.edgeLight; s.cap = -st.cap; }
  float len = columnLen(s.fillTarget, p);
  float xs = p.freeLiquid ? (mir ? L - len - s.slugPos : s.slugPos) : 0;   // home-end edge centre
  float xe = xs + len + clampf(s.fillPos, -len, len);                                // time-edge centre; slosh can't exceed the volume
  float lightK = fmx(0.25f, 1 + p.edgeLightGain * s.edgeLight) * (1 + s.agitation);
  float lightKL = fmx(0.25f, 1 - p.edgeLightGain * s.edgeLight) * (1 + s.agitation);
  int xsI = (int)jround(xs);
  // Per-end meniscus: the home end takes the mirrored forcing; the pinned-line state is already in each
  // end's own outward sense (physics). See sim drawTube.
  const CapShape capR = capShape(p, len, s.edgeLight, s.acrossTilt, s.cap, s.pinFree, s.lineVFree);
  const CapShape capL = capShape(p, len, -s.edgeLight, s.acrossTilt, -s.cap, s.pinHome, s.lineVHome);
  // Skew per end: the liquid lies on the low wall at both, so the home end leans the other way; off the
  // end cap the two leans share what the gap has left past both caps and the time edge's remaining free lean
  // (one budget for the pair), so the lean never makes the ends cross. See sim edgeSkews.
  const float tanA = tanf(s.angle * (float)M_PI / 180), ycA = fmx(1, (H - 1) / 2.0f), offA = clampf(xs / 8, 0, 1);
  const float leanLim = fmx(0, xe - xs - capReach(capR) - offA * capReach(capL) - (1 - offA) * fabsf(tanA) * ycA) / (2 * ycA);
  const float lean = clampf(tanA, -leanLim, leanLim);
  const float tanR = tanA + offA * (lean - tanA), tanL = -lean;
  const bool hasLiquid = xe - xs >= 0.5f;   // an empty column draws nothing, not even an AA sliver
  fizzShift = xs;
  ensureFizz(p, clampf(xe - xs - 6, 0, L), s.agitation);
  fizzExposed = (xe < L - 0.5f ? 1 : 0) | (p.freeLiquid && xs > 0.5f ? 2 : 0);

  int softW = p.edgeSoft > 0 ? (int)fmx(1, jround(p.edgeSoft)) : 0;
  const bool traceMode = p.traces && p.traceAmount > 0 && st.trace;
  // The edge shade folded in (RowCache shadeF): the base stages draw from ShadePal, the marks darken their own colours by
  // the drawn rows' factors (Mark::shade, shF); the shown rows of a conflict take their own after the lens (postShade /
  // spareRows).
  const ShadePal *const sp = rc.shadeOn ? palS : nullptr;
  shF = rc.shadeOn ? rc.shadeF : nullptr;
  const uint16_t *const bRows = sp ? sp->rows : pal.rows, *const bBack = sp ? sp->tubeBackRows : pal.tubeBackRows;

  // Cached edge geometry, before the residue backing and liquid body.
  const int16_t *capX0 = rc.capX0;
  // Desk view (sim drawTube): the time edge is the lid's front contact line; its height per row goes to strokeR until the
  // band facts below (which keep it where the lid is drawn). One sqrtf a row.
  // The back line keeps the time: the ring normalised by its whole centre-row lead k (h - cap) (its row shape kept), its
  // apex at xe. The lid (back line - front line) is budgeted: the back line never behind the home profile and the lid
  // only what is left between them, so home <= front <= back on every row, a zero-width row too (a short slug under a
  // tall lid: its edge rows sit home = front = back), and shrinking to nothing as the time edge closes against the end glass (fizzExposed: xe
  // >= L - 0.5), over 2 R tan tau of fill: the fill over which the level plane meets the glass (at least 1 px).
  const float lidT = mir || !(hasLiquid && p.surfaceBand > 0) ? 0.0f : lidSlope(p, st.backTilt), lidR = rc.boreR, lidYc = (H - 1) / 2.0f;   // only where the band is drawn
  float lidTau = 0, lidDelta = 0, lidEnd = 1;
  if (lidT > 0) { lidAngles(p, st.backTilt, lidTau, lidDelta); lidEnd = clampf((L - 0.5f - xe) / fmx(1, 2 * lidR * fabsf(tanf(lidTau))), 0, 1); }
  fizzLidT = lidT; fizzLidTau = lidT > 0 ? lidTau : 0; fizzLidDelta = lidT > 0 ? lidDelta : 0;   // the stepper's lid inputs (with strokeR)
  { LidFoam lf; lid = fizzLidOf(fizzLidT, fizzLidTau, fizzLidDelta, boreR(p), lf);
    if (look) { look->lfSq = lf.a < 1 ? lf.a : 1.0f; look->lfRefl = lf.R; look->lfHz = lf.hz; look->lfWb = lf.wb; fizzFloatFrame(*look, p, lf, lid); } }
  // The liquid under the lid (lid_law.h; docs/lid-fill/model.md): its law when the pose's step or the look changed, and its
  // rows through the thick glass (lidRowsBuild: front / back line and the chord share q per row) when the pose's step or
  // the geometry changed. The drawn lid takes the rows' shape at the drawn slope, k = lidT / tg, about the ring xw - k sB0
  // (the back line's centre apex where it was). Sim the lid block of step 1.
  float *const lidQ = lidT > 0 ? lidLaw->q : nullptr;
  float lidK = 0;
  // the key light's colour: white through the panel dimmer (sim blickC / lidGlossN; the fizz's pinpoint, the lid's light)
  const uint16_t lightC = q({255 * p.brightness, 255 * p.brightness, 255 * p.brightness});
  if (lidT > 0) {
    // built for the pose's step (lidKey: held against the IMU's noise), the contact angle and the transparency
    LidLawState &ls = *lidLaw;
    const float kT = lidKey(lidTau, ls.key[0]), kD = lidDeltaOf(p, kT);   // delta from the unkeyed e (review 6)
    // the law (its dS takes the back glass's thickness, Ro / r) and the rows with their light (glR: from the law's zc /
    // cth too), both when anything of the key changed (sim)
    if (!(ls.key[0] == kT && ls.key[1] == kD && ls.key[2] == p.contactAngle && ls.key[3] == p.liquidTransparency && ls.keyG[0] == lidR &&
          ls.keyG[1] == lidYc && ls.keyG[2] == (float)H)) {
      lidLawBuild(ls.law, kT, kD, p.contactAngle, p.liquidTransparency, lidYc > lidR ? lidYc / lidR : 1.0f);
      lidRowsBuild(ls.sF, ls.sB, ls.q, ls.glR, H, ls.rk, ls.law, kT, kD, lidR, lidYc, ls.uS, ls.dY);
    }
    ls.key[0] = kT; ls.key[1] = kD; ls.key[2] = p.contactAngle; ls.key[3] = p.liquidTransparency;
    ls.keyG[0] = lidR; ls.keyG[1] = lidYc; ls.keyG[2] = (float)H;
    lidK = lidFade(p, st.backTilt);   // the presentation's bounded fade / gain: the rows are the keyed pose's px
    // the back contact band's width (by the meniscus rise) and the light's colour (sim lidRimPx / lidGlossN)
    ls.rimW = lidRimW(ls.law, lidR); ls.gloss = lightC;
  }
  for (int ry = 0; ry < H; ry++) {
    float ex;
    const float exL = p.freeLiquid ? edgeXL(ry, xs, tanL, capL) : 0;
    if (lidT > 0) {
      const LidLawState &ls = *lidLaw;
      const float xw = wallX(ry, xe, tanR, capR) - capR.k * (capR.h - capR.cap), ring = xw - lidK * ls.rk.sB0, sF = ls.sF[ry];
      if (fabsf(ry - lidYc) <= lidR) {   // inside the bore: front and back line
        const float xb = fmx(exL, ring + lidK * ls.sB[ry]);   // the back line, never behind the home profile
        const float w = fmn((lidK * fmx(0, ls.sB[ry] - sF)) * lidEnd, fmx(0, xb - exL));   // the lid: what is left of the body
        // rolled sideways the back line leads the front line's skew by tanR dY (sim lidRows dY), with the lid's fades; the
        // front line (the body's edge) stays where it is
        const float roll = (lidK * (tanR * ls.dY[ry])) * lidEnd;
        ex = xb - w; strokeR[ry] = fmx(0, w + roll);
      } else {   // past the bore (seen through the glass only): no lid, the body's edge the front line carried outward
        ex = fmx(exL, ring + lidK * (ls.rk.sFr + (sF - ls.rk.sFr) * lidEnd)); strokeR[ry] = 0;
      }
    } else ex = edgeX(ry, xe, tanR, capR);
    edges[ry] = ex; edgesL[ry] = exL;
    fizzSurf[ry] = ex - xs; fizzSurfL[ry] = exL - xs;   // surface fronts for stepFizz (foam parks on the profile)
  }
  surfH = H;   // the rows they (and strokeR / strokeL, below) describe
  TU_MARK(TU_BACK);

  // Residue and wet film form the backing UNDER the liquid. Paint them first, then
  // blend the body AA over that backing once. Masking residue by (1 - coverage)
  // over an already-AA body leaks the bare tube colour at their junction.
  // The residue's per-frame terms (computed here once; its rows are drawn band by band below).
  bool trRows = false, bandR = false, bandL = false, shearR = false, shearL = false;
  int trN = 0, trA0 = 0, trA1 = 0, aLo = 65535, aHi = 0, trG = 0, trZ = 257;   // aLo / aHi: path coefficient band of the span (traceFillRow's LUT); trZ: first visible phi index
  float invSoftW = 0, invN = 0, invBW = 1, etaR = 0, etaL = 0, visR = 0, visL = 0, ZR = 1, ZL = 1, invZR = 1, invZL = 1;
  if (traceMode) {
    const float hw = softW * 0.5f;
    const int N = p.wetFilm > 0 ? (int)fmx(1, jround(p.wetFilm)) : 0; trN = N;
    bandR = hasLiquid && N > 0 && s.filmFree > 0.02f;
    bandL = hasLiquid && N > 0 && p.freeLiquid && s.filmHome > 0.02f;
    invSoftW = softW > 0 ? 1.0f / softW : 0.0f;
    invN = N > 0 ? 1.0f / N : 0.0f; invBW = 1.0f / (softW > 1 ? softW : 1);
    // film thickness per edge (eta * follower) and its visibility, fading out with the follower from 0.2 to
    // the 0.02 gate (see sim: a tangent row sees a vanishing film at full chord)
    const float filmFull = FILM_FULL_PX_S_AT(TUBE_PX_SCALE(idx)), eta = filmEta(p, filmFull, filmFull); etaR = bandR ? eta * s.filmFree : 0.0f; etaL = bandL ? eta * s.filmHome : 0.0f;
    visR = bandR ? ease((0.2f - s.filmFree) * (1.0f / 0.18f)) : 0.0f; visL = bandL ? ease((0.2f - s.filmHome) * (1.0f / 0.18f)) : 0.0f;
    // Columns that may receive residue or band: the occupied residue range (physics keeps
    // [traceLo, traceHi) tight) mirrored into the render frame, plus each band's reach over all rows.
    // Permanent film (traceFilm, a share of the thin-film cap, see sim): every column carries residue at least
    // that thick, so the range is the whole tube and the per-column thickness floors there.
    const float filmV = p.traceFilm > 0 ? fmn(1.0f, p.traceFilm) : 0.0f;
    int lo = L, hi = 0;
    if (filmV > 0) { lo = 0; hi = L; }
    else if (st.traceHi > st.traceLo) { lo = mir ? L - st.traceHi : st.traceLo; hi = mir ? L - st.traceLo : st.traceHi; }
    // Imminent residue (see sim): within Z = 2 max|Delta| px of a liquid edge the residue is sampled
    // Delta * w back, Delta = this row's contact line minus the edge centre physics deposits at, so the
    // fresh smear hugs the meniscus — only where a deposit lies within reach and on rows with |Delta| >= 1/8.
    float dR = 0, dL = 0, eR0 = L, eR1 = 0, eL0 = L, eL1 = 0;
    for (int ry = 0; ry < H; ry++) {
      dR = fmx(dR, fabsf(edges[ry] - xe)); eR0 = fmn(eR0, edges[ry]); eR1 = fmx(eR1, edges[ry]);
      dL = fmx(dL, fabsf(edgesL[ry] - xs)); eL0 = fmn(eL0, edgesL[ry]); eL1 = fmx(eL1, edgesL[ry]);
    }
    ZR = fmx(1, 2 * dR); ZL = fmx(1, 2 * dL); invZR = 1.0f / ZR; invZL = 1.0f / ZL;
    const int depLo = mir ? L - st.traceHi : st.traceLo, depHi = mir ? L - st.traceLo : st.traceHi;
    auto nearDep = [depLo, depHi](float e0, float e1, float z) { return depHi > depLo && depLo < e1 + z + 4 && depHi > e0 - z - 4; };
    shearR = hasLiquid && dR >= 0.125f && nearDep(eR0, eR1, ZR);
    shearL = hasLiquid && p.freeLiquid && dL >= 0.125f && nearDep(eL0, eL1, ZL);
    const float extR = fmx(bandR ? (float)N : 0.0f, shearR ? ZR : 0.0f), extL = fmx(bandL ? (float)N : 0.0f, shearL ? ZL : 0.0f);
    if (extL > 0 || extR > 0) for (int ry = 0; ry < H; ry++) {
      if (extL > 0) { int a = (int)ffloor(edgesL[ry] - extL), b = (int)fceil(edgesL[ry] + hw) + 1; if (a < lo) lo = a; if (b > hi) hi = b; }
      if (extR > 0) { int a = (int)ffloor(edges[ry] - hw), b = (int)fceil(edges[ry] + extR) + 1; if (a < lo) lo = a; if (b > hi) hi = b; }
    }
    if (hi > lo) {
      // widened +-4 for the blur reach (and 4 more for the columns the blur reads); columns outside
      // the residue range are guaranteed zero and the band only reads its own columns.
      const int a0 = lo - 4 < 0 ? 0 : lo - 4, a1 = hi + 4 > L ? L : hi + 4;
      const int c0 = a0 - 4 < 0 ? 0 : a0 - 4, c1 = a1 + 4 > L ? L : a1 + 4;
      // Memo across frames (step 6): traceA[x] is a function of traceRaw over [x - 4, x + 4] (clamped), filmV, x and
      // the tube only, so a column is recomputed only where its window holds a changed or unknown value or it was not
      // computed last frame (pinned, the stain dried: none; the blur and streak were ~1.1 ms a tube).
      traceBlur(st.trace, mir, a0, a1, c0, c1, filmV, aLo, aHi);
      trRows = true; trA0 = a0; trA1 = a1;
      trG = (int)(p.traceAmount * 256 + 0.5f);   // stain depth gain 1/256
      // the first phi index whose depth shows (T > 0, depthT's rounding) at this gain: FILM_PHI is non-decreasing, so
      // every coat whose index is below it takes T 0 (depthT and depthF alike)
      trZ = 1;   // FILM_PHI[0] = 0
      while (trZ <= 256 && (((trZ >= 256 ? 256 : FILM_PHI[trZ]) * trG + 128) >> 8) == 0) trZ++;
    }
  }
  TU_MARK(TU_TRPREP);
  float strokeA = 0, pullR = 0, pullL = 0, veilA = 0;   // 3e: the stroke's opacity; receding pull per edge; foam veil opacity

  // Step 9, facts first: what the marks read per row, before the band loop (the tiled marks run inside it). The 3e
  // band's per-frame terms and, per row and edge, its stroke width and layer weights (strokeR / L, bandFill / Blick /
  // Rim: the band loop draws the stroke from the same expressions, concave()), the mark bounds, the wet share, the
  // label layout and the marks' plans. None of them reads a pixel.
  const bool band3e = hasLiquid && p.surfaceBand > 0;
  // interior opacity of the dish (surfaceFill; rim and blick keep their own) and the blick's per-row
  // weight: a tent centred at the light angle's highlight row, BLICK_H of the tube tall (see sim blickRow)
  const float fill0 = clampf(p.surfaceFill, 0, 1);
  // model C: a deeper liquid fills more of the dish, fill' = 1 - (1 - fill) t^(M - 1) (sim; once a frame)
  const float fill = rc.depthOn ? (float)(1 - (1 - (double)fill0) * pow((double)clampf(p.liquidTransparency, 0, 1), (double)rc.depthM - 1)) : fill0;
  float blickY = 0, blickInvH = 0;
  if (band3e) {
    // opaque from surfaceBand ~0.6 whatever the light; the unlit edge gets a darker stroke; motion
    // never fades it, only reshapes the dish through TubeState.cap (see sim)
    strokeA = fmn(1, 1.6f * p.surfaceBand);
    // dynamic contact angle: a receding line (~0° by half the full-film speed) is liquid thinning into
    // its film — liquid colour, no shoulder or rim; instantaneous edge speed, so both are back once the
    // line stops (see sim)
    const float recede = mir ? 1 : -1;
    const float filmFull = FILM_FULL_PX_S_AT(TUBE_PX_SCALE(idx));
    pullR = clampf(2 * recede * (s.fillVel + s.slugVel) / filmFull, 0, 1);
    pullL = p.freeLiquid ? clampf(-2 * recede * s.slugVel / filmFull, 0, 1) : 0.0f;
    veilA = FOAM_VEIL * strokeA * fill;
    const float yc = (H - 1) / 2.0f;
    blickY = yc - yc * sinf(s.light * (float)M_PI / 180); blickInvH = 1 / fmx(2, BLICK_H * H);
  }
  auto blickRow = [&](int ry) __attribute__((always_inline)) -> float {
    return p.surfaceBlick > 0 ? p.surfaceBlick * fmx(0, 1 - fabsf(ry - blickY) * blickInvH) : 0.0f; };
  // A concave ring (tw > 0: its lead in the edge's outward sense): its opacity a, width wEff, blick and rim weights;
  // false = below visible opacity (no stroke, rim or band for the marks).
  auto concave = [&](int ry, float tw, int dir, float lk, float &a, float &wEff, float &blickK, float &rimK) __attribute__((always_inline)) -> bool {
    a = strokeA * fmn(1, tw);
    if (a < 1 / 255.0f) return false;
    wEff = fmn(p.surfaceWidth, tw);
    const float pull = dir > 0 ? pullR : pullL;
    blickK = blickRow(ry) * fmn(1, lk) * (1 - pull);
    // the ring is a thin liquid lens: lit (light side, row shaded) over a dark back, a deep liquid tone
    // at light-independent opacity over a light one; backK blends the two (sim rimK / rimC)
    const float backK = palCache->bandBackK[ry];
    rimK = p.surfaceRim * fmn(1, wEff / 2) * (1 - pull) * ((1 - backK) * (0.5f + 0.5f * pal.rowK[ry]) * fmn(1, lk) + backK);
    return true;
  };
  // the lid (desk view): its opacity a and per row its blick and front rim weights (lidTerms: the facts and lidRow)
  const float lidRimB = p.surfaceRim * (1 - pullR);   // the back contour's weight per a x min(1, w / 2)
  const float lidPb = lidT > 0 ? fmn(1, strokeA / LID_BAND_FULL) : 0.0f;   // surfaceBand's share of the lid's absorption (1 from 0.1 on)
  const float lidDens0 = 1 + LID_DENS * strokeA * fill0;   // the lid's legacy depth (sim lidDens0)
  if (lidT > 0) { lidLaw->pb = lidPb; lidLaw->dens = rc.depthOn ? lidDens0 * rc.depthM : lidDens0; }   // the lid's depth (sim lidDens; model C: x M)
  auto lidTerms = [&](int ry, float w, float lk, float &a, float &blickK, float &rimK) __attribute__((always_inline)) -> bool {
    a = strokeA * fmn(1, w);
    if (a < 1 / 255.0f) return false;
    // the key light's rows and, toward the walls, the side meniscus on both sides, half the blick at the walls (sim lid())
    const float bS = fabsf(ry - lidYc) / lidR, bS2 = bS * bS;
    blickK = fmx(blickRow(ry), p.surfaceBlick * 0.5f * fmn(1, bS2 * bS2)) * fmn(1, lk) * (1 - pullR) * fmn(1, lidK);   // (the lid's size: sim)
    const float backK = palCache->bandBackK[ry];
    rimK = p.surfaceRim * fmn(1, w / 2) * (1 - pullR) * ((1 - backK) * (0.5f + 0.5f * pal.rowK[ry]) * fmn(1, lk) + backK);
    return true;
  };
  for (int ry = 0; ry < H; ry++) {
    const float lidW = lidT > 0 ? strokeR[ry] : 0.0f;   // the lid's height (edges loop)
    strokeR[ry] = strokeL[ry] = 0;
    bandFill[0][ry] = bandFill[1][ry] = bandBlick[0][ry] = bandBlick[1][ry] = bandRim[0][ry] = bandRim[1][ry] = 0;
    if (band3e && lidT > 0) {   // the lid: the marks' weights (Mark::bandMark, bandFill = a) and its height
      float a, blickK, rimK;
      if (lidW > 0 && lidTerms(ry, lidW, lightK, a, blickK, rimK)) { bandFill[0][ry] = a; bandBlick[0][ry] = a * blickK; bandRim[0][ry] = a * rimK; strokeR[ry] = lidW; }
      if (p.freeLiquid) {   // the home edge keeps its band
        const float tw = -(wallXL(ry, xs, tanL, capL) - edgesL[ry]);
        float aL, wEff, bk, rk;
        if (tw > 0 && concave(ry, tw, -1, lightKL, aL, wEff, bk, rk)) { bandFill[1][ry] = aL * fill; bandBlick[1][ry] = aL * bk; bandRim[1][ry] = aL * rk; strokeL[ry] = wEff; }
        else if (tw < 0 && rc.depthOn) bandFill[1][ry] = tw;   // model C: the convex nose's lead for the rear marks (BandInfo noseK)
      }
    } else if (band3e) {   // the rear-mark compositor's layer weights (Mark::bandMark) and the strokes (fizz veil)
      auto facts = [&](float xm, float xw, int dir, float lk, int side, float *stroke) __attribute__((always_inline)) {
        const float tw = dir * (xw - xm);
        if (tw < 0 && rc.depthOn) bandFill[side][ry] = tw;   // model C: the convex nose's lead for the rear marks (BandInfo noseK)
        if (!(tw > 0)) return;   // flat or convex: no stroke
        float a, wEff, blickK, rimK;
        if (!concave(ry, tw, dir, lk, a, wEff, blickK, rimK)) return;
        bandFill[side][ry] = a * fill; bandBlick[side][ry] = a * blickK; bandRim[side][ry] = a * rimK;
        stroke[ry] = wEff;
      };
      facts(edges[ry], wallX(ry, xe, tanR, capR), 1, lightK, 0, strokeR);
      if (p.freeLiquid) facts(edgesL[ry], wallXL(ry, xs, tanL, capL), -1, lightKL, 1, strokeL);
    }
    // Panel-frame column bounds for the mark compositor (liquid where lo <= x < hi): the body only. The
    // concave band past it is composited per pixel by its own layer opacities (Mark::bandMark, render
    // frame), so a faint or receding band never hides a mark as liquid and there is no threshold (see sim).
    const float lo = edgesL[ry], hi = edges[ry];
    if (mir) { boundLo[ry] = L - hi; boundHi[ry] = L - lo; } else { boundLo[ry] = lo; boundHi[ry] = hi; }
  }
  const BandInfo band{{edges, edgesL}, {strokeR, strokeL}, {bandFill[0], bandFill[1]}, {bandBlick[0], bandBlick[1]},
                      {bandRim[0], bandRim[1]}, {pullR, pullL}, softW * 0.5f, mir, L, lidT > 0, lidT > 0 ? lidRimB : 0.0f,
                      lidT > 0 ? &lidLaw->law : nullptr, lidQ, lidPb, lidT > 0 ? lidLaw->rimW : LID_BACK_W, lidT > 0 ? lidLaw->dens : 1.0f,
                      lidT > 0 ? lidLaw->glR : nullptr, lidDens0, lidT > 0 && rc.depthOn ? lidDens0 * (rc.depthM - 1) : 0.0f,
                      1 - fmx(0.01f, fmn(1, p.liquidTransparency)), rc.depthOn ? p.surfaceBand : 0.0f,
                      rc.depthOn ? (float)pow((double)clampf(p.liquidTransparency, 0, 1), (double)rc.depthM - 1) : 1.0f};
  Edges bounds{boundLo, boundHi, hasLiquid && p.surfaceBand > 0 ? &band : nullptr};
  if (!p.ticksOnTop || !p.digitsOnTop) buildWetShare(bounds, H, wetShare, wetRun, wetKey, wetKeyH, lidT > 0 ? lidLaw : nullptr, lidR, lidK);
  TU_MARK(TU_BOUNDS);

  // The marks' plans (MarkPlan), all before bubbles; the tick and digit layers each sit behind or on top (one each).
#ifdef DIGIT_PROF
  uint32_t profT = esp_timer_get_time();
#endif
  const bool haveLabels = layoutLabels(y0, p, gen, ticksN, st, st.fillTarget, labels);
#ifdef DIGIT_PROF
  prof[8] = esp_timer_get_time() - profT;
#endif
  Mark tickMark(*this, y0, bounds, p, p.ticksOnTop, p.markContrast * p.tickBright);
  if (!p.ticksOnTop) tickMark.wetT = palCache->wetT;
  tickMark.shade = shF;
#ifdef TICK_PROF
  tickMark.prof = tickProf;
  const uint32_t tc0 = esp_cpu_get_cycle_count();
#endif
  const bool tickFacts = planTicks(y0, p, ticksN, rc.tickWet, p.ticksOnTop ? rc.tickWet : rc.tickDry, p.ticksOnTop ? nullptr : &bounds, tickMark,
                                   p.ticksOnTop ? 0 : -st.edgeLight * p.tickParallax, p.ticksOnTop ? 0 : st.acrossTilt * p.tickParallax);
#ifdef TICK_PROF
  tickProf[TP_CYC] += esp_cpu_get_cycle_count() - tc0; tickProf[TP_FRAMES]++;
#endif
  const bool rearFacts = !p.ticksOnTop && tickFacts;   // the rear tick layer leaves each band's row facts for the rear digits
  const bool bakedD = haveLabels && labels.sprite && labels.shadow >= 0;
  float floorC; uint16_t floorR; floorBake(p, floorC, floorR);
  Mark digitMark(*this, y0, bounds, p, p.digitsOnTop, p.markContrast * p.digitBright, bakedD, bakedD && floorC > 0);
  // Sprite digits take no surface band (sim drawDigitLayer): its rim, blick and dish are not layered over them
  // (step 8 of the LCD perf plan, a look decision: the runs need no per-pixel band test). Bitmap digits keep it.
  if (haveLabels && labels.sprite) digitMark.edges.band = nullptr;
  digitMark.shade = shF;   // the top digits after a strip lens: the shown rows' (rc.shadeT)
  const Warp digitWarp(p.digitsOnTop ? nullptr : wetShare, !p.digitsOnTop && lidT > 0 ? lidLaw->off : nullptr, !p.digitsOnTop && lidT > 0 ? lidLaw->offMax : 0);
  if (haveLabels) planLabels(labels, digitWarp, y0);
  // 5: fizz — AA discs, pre-squashed by the local lens magnification (see sim step 5)
  if (look) look->rimGapAny = false;   // (planFizz: this frame's)
  if (p.fizz) {
    FZ_T0(fz0);
#ifdef FIZZ_PROF
    fizzProf[FZ_FRAMES]++;
#endif
    const FizzFrame ff{rc.mag,
                       (H - 1) / 2.0f * (1 - sinf(st.light * (float)M_PI / 180)),   // highlight row (continuous, from the light angle): the core shifts away from it, the pinpoint toward it (see sim)
                       2.0f / H,                // one division per tube, not per bubble
                       mir ? -1.0f : 1.0f,      // liquid frame mirrored under remaining
                       veilA, pullR, pullL, xsI, L,
                       lightC,                  // sim blickC
                       mir};
    fzBandDx = xs - xsI; fzBandHw = softW * 0.5f;   // the band's footprint for the foam veil (bandVeil)
    fzLid = lidT > 0; fzLidRimB = lidT > 0 ? lidRimB : 0.0f;
    planFizz(p, ff, st.light);
    if (look->rimGapAny) for (int ry = 0; ry < H; ry++) bandRim[0][ry] *= 1 - look->rimGap[ry];   // (sim lid(): a x rimK x (1 - gap))
    FZ_ADD(fizzProf, FZ_CYC, fz0);
  }
  // 6: bubble
  const float bx = xe - p.bubbleGap - s.edgeLight * p.bubbleTiltGain, by = (H - 1) * p.bubbleY - (H - 1) / 2.0f * s.acrossTilt * p.bubbleRollGain;
  const float brx = p.bubbleW / 2, bry = p.bubbleH / 2;
  const bool bubbleOn = p.bubble && bx - brx > xs + 2;
  // The strip lens (applyLens) maps rows onto others: where it runs on the strip (digits printed over it, or an edge
  // shade conflict with no spare rows left: !spareOk), it and those digits stay after the band loop, on the strip, and the
  // conflicts' shown rows take their shade there (postShade); the push applies it otherwise (lensRowsOut), the conflicts'
  // shown rows then darkened copies past the tube (spareRows, the map rc.lensMap). The rest of the edge shade is folded
  // into every stage (shF, ShadePal): no pass over the rows.
  const bool lensOut = lensRowsOut && !(haveLabels && p.digitsOnTop) && (!rc.shadeConf || rc.spareOk);
  const bool stripLens = !lensOut && rc.lensOn;
  const bool spareOn = lensOut && rc.shadeConf;   // spare rows (spareRows) for the push's lens map
  TU_MARK(TU_LABELS);
  auto mapX = [&](int x) { return mir ? L - 1 - x : x; };
  auto span = [&](int y, int xa, int xb, uint16_t c) {
    if (mir) hspan(y, L - 1 - xb, L - xa, c);
    else hspan(y, xa, xb + 1, c);
  };
  // Every mark stage over tube rows [r0, r1) (a band, or the whole tube), in the frame's order: rear ticks, rear digits,
  // fizz, bubble, top ticks, and (topDigits) the top digits.
  auto marks = [&](const int r0, const int r1, const bool topDigits) {
#ifdef DIGIT_PROF
    uint32_t profM = esp_timer_get_time();
#endif
    if (!p.ticksOnTop) tickBand(y0, tickMark, r0, r1);
    TU_MARK(TU_TICKS);
#ifdef DIGIT_PROF
    prof[9] += esp_timer_get_time() - profM; profM = esp_timer_get_time();
#endif
    if (haveLabels && !p.digitsOnTop) labelBand(y0, labels, digitWarp, digitMark, rearFacts, r0, r1);
    TU_MARK(TU_DIGITS);
#ifdef DIGIT_PROF
    prof[10] += esp_timer_get_time() - profM;
#endif
    if (p.fizz) {
      FZ_T0(fz1);
      fizzBand(r0, r1);
      FZ_ADD(fizzProf, FZ_CYC, fz1);
    }
    TU_MARK(TU_FIZZ);
    if (bubbleOn) {
      const int ya = (int)ffloor(by - bry), yb = (int)fceil(by + bry);
      for (int yy = ya > r0 ? ya : r0; yy <= yb && yy < r1; yy++) {
        float dy = (yy - by) / bry;
        if (fabsf(dy) > 1) continue;
        float hw = sqrtf(1 - dy * dy) * brx;
        int xa = (int)jround(bx - hw), xb = (int)jround(bx + hw);
        int ryi = yy < 0 ? 0 : yy > H - 1 ? H - 1 : yy;
        span(y0 + yy, xa, xb, sp ? sp->bubbleIn[ryi] : pal.bubbleIn[ryi]);
        const uint16_t rim = sp ? sp->bubbleRim[ryi] : pal.bubbleRim;
        px(mapX(xa), y0 + yy, rim); px(mapX(xb), y0 + yy, rim);
      }
      int yt = (int)jround(by - bry), ybt = (int)jround(by + bry);   // the spans clip to the rows being drawn
      auto rimAt = [&](int yy) { return sp ? sp->bubbleRim[yy < 0 ? 0 : yy > H - 1 ? H - 1 : yy] : pal.bubbleRim; };
      span(y0 + yt, (int)jround(bx - brx * 0.45f), (int)jround(bx + brx * 0.45f), rimAt(yt));
      span(y0 + ybt, (int)jround(bx - brx * 0.45f), (int)jround(bx + brx * 0.45f), rimAt(ybt));
    }
    if (p.ticksOnTop) tickBand(y0, tickMark, r0, r1);
    if (topDigits && haveLabels && p.digitsOnTop) labelBand(y0, labels, digitWarp, digitMark, false, r0, r1);
    TU_MARK(TU_TOP);
  };

  // Everything up to the marks, row band by row band: each stage below writes and reads only its own row, so running
  // them over TUBE_BAND rows at a time (stage order kept within every row) gives the same pixels while the band's strip
  // rows stay in the data cache (one pass over the whole strip per stage missed every line each time, 2026-10-29).
  // The band's code is a lambda, in IRAM on the LCD (12.6 KB): from flash, all of it went through the instruction
  // cache again for every band (+1 fps, step 6). -DTUBE_BAND_INLINE keeps it inline in flash (gives the IRAM back).
  // The rows a band's SIMD ramps may blend whole 16-B blocks in (rampPieR / L): the strip, or the band's tile.
  const uint16_t *bandLo = FB, *bandHi = FB + H * PANEL_W;
#if TILE_RENDER
  // Tiled (tiles.h): each band renders into a tile slot (FB points so that its rows land there), then (step 9) every
  // mark stage on the band's rows, copied to the strip while the next band renders into the other slot. A slot's rows
  // start 16-B aligned like the strip's (TILE_ROWS 4, rows of 1,640 B), so the ramps and the digit runs take the same
  // SIMD / scalar path as on the strip. The pixel helpers clip to the band's rows (rowLo / rowHi).
  uint16_t *const stripFB = FB;
  int tileSlot = 0;
  // Change record of this strip (tiles.h TileDirty): every finished tile hashed against the tube's last render, unless
  // the CPU rewrites the strip after the tiles (stripLens: no record). Usable by the push when that last render hashed
  // the same rows (hashH).
  TileDirty *const rec = dirtyFor(stripFB);
  const bool hashOn = !stripLens;
  rec->valid = false;
  tile_begin(laneOf(), stripFB, spareOn ? rc.spareS0 + rc.spareN : H);   // the spare rows' lines too (tiles below)
  TU_MARK(TU_TILE);
#define TILE_BAND_START(rb0) do { uint16_t *const t_ = tile_slot(laneOf(), tileSlot); const int e_ = (rb0) + TILE_ROWS < H ? (rb0) + TILE_ROWS : H; \
                                  FB = t_ - (rb0) * PANEL_W; bandLo = t_; bandHi = t_ + TILE_ROWS * PANEL_W; rowLo = baseY + (rb0); rowHi = baseY + e_; \
                                  TCLIP_SET(t_, t_ + (e_ - (rb0)) * PANEL_W); } while (0)
#define TILE_BAND_MARKS(rb0, rb1) marks(rb0, rb1, !stripLens)
  // The conflicts' darker shown rows (spareOn, RowCache lensMap): copies past the tube, tile by tile as the bands' (no CPU
  // write to the PSRAM strip, ~70 us a row), each once the bands its drawn rows lie in have landed: before a band's copy
  // (every earlier band's copy has landed by then, drawing it took far longer), in the previous band's slot, from the
  // strip; the copy of the band then waits only for this short one. The rest after the loop.
  int spareNext = rc.spareS0, spareNeed = -1;   // spareNeed: the last drawn row the next spare tile reads (-1: not known yet)
  const int spareEnd = spareOn ? rc.spareS0 + rc.spareN : spareNext;   // none when the spares were not taken (spareOk, strip lens)
  auto spareTiles = [&](int done, int slot, bool one) {   // done: the drawn rows [0, done) have landed in the strip
    while (spareNext < spareEnd) {
      const int r = spareNext, m = spareEnd - r < TILE_ROWS ? spareEnd - r : TILE_ROWS;
      if (spareNeed < 0)
        for (int y = 0; y < H; y++) if (rc.postT[y] && rc.lensMap[y] >= r && rc.lensMap[y] < r + m && rc.lensSrc[y] > spareNeed) spareNeed = rc.lensSrc[y];
      if (spareNeed >= done) return;
      tile_end(laneOf());   // the slot's last copy (landed long ago in the band loop)
      uint16_t *const t = tile_slot(laneOf(), slot);
      for (int y = 0; y < H; y++) if (rc.postT[y] && rc.lensMap[y] >= r && rc.lensMap[y] < r + m)
        shadeRowTo(t + (size_t)(rc.lensMap[y] - r) * PANEL_W, stripFB + (size_t)rc.lensSrc[y] * PANEL_W, rc.postT[y]);
      tile_put_rows(laneOf(), slot, stripFB + (size_t)r * PANEL_W, m);   // only its rows: a short copy
      // Its change record without a hash: a spare pixel is a function of its drawn row's pixel alone and postT, so a pair
      // can change only where the drawn row's tile marks it in this render, while postT stays (a new postT is a new
      // shadeVer: that render's record is not valid, below).
      if (hashOn) {
        uint32_t *const bits = rec->bits[r / TILE_ROWS];
        for (int j = 0; j < TILE_PAIR_WORDS; j++) bits[j] = 0;
        for (int y = 0; y < H; y++) if (rc.postT[y] && rc.lensMap[y] >= r && rc.lensMap[y] < r + m) {
          const uint32_t *const src = rec->bits[rc.lensSrc[y] / TILE_ROWS];
          for (int j = 0; j < TILE_PAIR_WORDS; j++) bits[j] |= src[j];
        }
      }
      spareNext += m; spareNeed = -1;
      if (one) return;   // the band's own slot is next
    }
  };
// done: the landed rows in whole 8-row blocks only (whole cache lines: a CPU read of a row next to one still being copied
// would cache that one's stale bytes)
#define TILE_BAND_SPARES(rb0, rb1) do { if (spareOn && (rb0) >= 8) { spareTiles((rb0) & ~7, tileSlot ^ 1, true); TU_MARK(TU_TOP); } } while (0)
#define TILE_BAND_END(rb0, rb1) do { tile_put(laneOf(), tileSlot, stripFB + (rb0) * PANEL_W, (rb1) - (rb0)); TU_MARK(TU_TILE); \
                                     if (hashOn) tileHashes((const uint32_t *)tile_slot(laneOf(), tileSlot), (rb1) - (rb0), \
                                                            tileHash + (rb0) / TILE_ROWS * TILE_PAIRS, rec->bits[(rb0) / TILE_ROWS]); \
                                     tileSlot ^= 1; TU_MARK(TU_HASH); } while (0)
#else
#define TILE_BAND_START(rb0) ((void)0)
#define TILE_BAND_MARKS(rb0, rb1) ((void)0)
#define TILE_BAND_END(rb0, rb1) ((void)0)
#define TILE_BAND_SPARES(rb0, rb1) ((void)0)
#endif
  // The liquid body's solid span of row ry, [lo, hi): written at full body colour before its soft-edge ramps; in trace
  // mode the partially covered pixels keep their underlay until the AA pass blends them.
  auto solidSpan = [&](int ry, int &lo, int &hi) __attribute__((always_inline)) {
    const float ex = edges[ry], exL = edgesL[ry];
    const int x0 = capX0[ry], xi = (int)ffloor(ex), xiL = (int)ffloor(exL), xa = x0 > xiL + 1 ? x0 : xiL + 1;
    lo = traceMode && softW > 0 ? (int)fmx(xa, fceil(exL + softW * 0.5f - 0.5f)) : xa;
    hi = traceMode && softW > 0 ? (int)fmn(xi, ffloor(ex - softW * 0.5f - 0.5f) + 1) : xi;
  };
#ifndef TUBE_BAND_INLINE
  auto bandRows = [&](const int rb0, const int rb1) TUBE_IRAM {
#else
  for (int rb0 = 0; rb0 < H; rb0 += TUBE_BAND) {
  const int rb1 = rb0 + TUBE_BAND < H ? rb0 + TUBE_BAND : H;
  TILE_BAND_START(rb0);
#endif
  // The tube back, but not under the liquid body's solid span (solidSpan): the body's hspan below rewrites those pixels and
  // nothing between reads them (the residue and the nose backing work outside the edges' ramps), so they were dead stores.
  for (int ry = rb0; ry < rb1; ry++) {
    int sa = L, sb = L;   // the back over [0, sa) and [sb, L): the whole row unless a body span lies inside it
    if (hasLiquid) {
      // the span clipped to [0, PANEL_W] as hspan clips it (so it fits int16_t for any accepted param, and the body's
      // write is the same), the back's piece further to [0, L]
      int lo, hi; solidSpan(ry, lo, hi);
      lo = lo < 0 ? 0 : lo > PANEL_W ? PANEL_W : lo; hi = hi < 0 ? 0 : hi > PANEL_W ? PANEL_W : hi;
      solidLoB[ry - rb0] = (int16_t)lo; solidHiB[ry - rb0] = (int16_t)hi;
      if (hi > L) hi = L;
#ifndef TUBE_VERIFY
      if (hi > lo) { sa = lo; sb = hi; }   // (TUBE_VERIFY: the whole row, its residue check compares every word of it)
#endif
    }
    backRow(FB + ry * PANEL_W, sa, sb, L, bBack[ry]);
  }
  TU_MARK(TU_BACK);
  if (trRows) {
      const float hw = softW * 0.5f;
      const int N = trN, a0 = trA0, a1 = trA1, G = trG;
      for (int ry = rb0; ry < rb1; ry++) {
        const int y = y0 + ry;
        const float ex = edges[ry], exL = edgesL[ry], xm = (ex + exL) * 0.5f;
        // film path weight 1/(1 - u^2) of this row (sim kRow); the outermost rows graze the wall. K: the same
        // in 1/256, capped where any coat fills the row (sim)
        const float gr = 1 - rc.rowU2[ry], kRow = gr > 1e-6f ? 1.0f / gr : 1e6f;
        const uint32_t K = kRow >= 1024 ? 262144u : (uint32_t)(kRow * 256 + 0.5f);
        // the residue is the first layer over the tube back: B^(1-tau) C^tau from the two rows' logs
        int Br, Bg, Bb, Cr, Cg, Cb;
        expand565(pal.tubeBackRows[ry], Br, Bg, Bb); expand565(pal.rows[ry], Cr, Cg, Cb);   // unshaded: at() shades the tint
        ResidueTint tint;
        tint.lgB0 = FILM_LG[Br]; tint.lgB1 = FILM_LG[Bg]; tint.lgB2 = FILM_LG[Bb];
        tint.dl0 = FILM_LG[Cr] - tint.lgB0; tint.dl1 = FILM_LG[Cg] - tint.lgB1; tint.dl2 = FILM_LG[Cb] - tint.lgB2;
        tint.ex = FILM_EX; tint.phi = FILM_PHI; tint.K = K; tint.G = G; tint.kq = K * (1.0f / 65536); tint.full = bRows[ry]; tint.shT = sp ? rc.shadeF[ry] : 0;
        const int xr = (int)jround(ex), xrL = (int)jround(exL);   // hard edge: liquid where xrL <= x < xr
        // this row's Delta per edge, where the smear is sheared at all
        const float shR = shearR && fabsf(ex - xe) >= 0.125f ? ex - xe : 0.0f, shL = shearL && fabsf(exL - xs) >= 0.125f ? exL - xs : 0.0f;
        // Row split into segments so the per-pixel coverage/band math only runs near the edges (see
        // sim): [a0, pl1) plain residue . [pl1, zl0) home-edge sheared dry residue . [zl0, zl1) home-edge
        // zone . [zl1, zr0) fully covered, skipped . [zr0, zr1) time-edge zone . [zr1, pr0) time-edge sheared
        // dry residue . [pr0, a1) plain residue. A zone reaches the soft ramp, and the wet reach N while a film
        // is up; the sheared spans carry it on to Z (the sim runs them as zone: same pixels).
        int pl1 = a1, zl0 = a1, zl1 = a1, zr0 = a1, zr1 = a1, pr0 = a1;
        if (hasLiquid) {
          // at least half a pixel even for hard edges: the midpoint blend bt spans max(1, softW) px
          const float hz = fmx(0.5f, hw);
          float gl = fmx(hz, bandL ? (float)N : 0.0f), gr = fmx(hz, bandR ? (float)N : 0.0f);
          const float dl = fmx(gl, shL != 0 ? ZL : 0.0f), dr = fmx(gr, shR != 0 ? ZR : 0.0f);
          // The sheared dry spans equal the general zone only for ordered edges (exL <= ex: past each reach the
          // midpoint share is 0 / 1). A short convex slug compressed by slosh can cross them on a row: keep the
          // whole reach in the general zone there (no dry spans), as the sim does everywhere.
          if (exL > ex) { gl = dl; gr = dr; }
          auto clampx = [a0, a1](int v) { return v < a0 ? a0 : v > a1 ? a1 : v; };
          pl1 = clampx((int)ffloor(exL - dl - 0.5f) + 1);
          zl0 = clampx((int)ffloor(exL - gl - 0.5f) + 1);
          const int sk0 = clampx(softW > 0 ? (int)fceil(exL + hw - 0.5f) : xrL);       // first fully covered column
          const int sk1 = clampx(softW > 0 ? (int)ffloor(ex - hw - 0.5f) + 1 : xr);   // one past the last
          zr1 = clampx((int)fceil(ex + gr - 0.5f));
          pr0 = clampx((int)fceil(ex + dr - 0.5f));
          zl1 = sk0 < zr1 ? sk0 : zr1; zr0 = sk1 > zl1 ? sk1 : zl1;
        }
        // Plain residue is the hot loop of a smeared tube (up to L x H blends a frame): it writes the
        // strip row directly — y is inside the strip (drawTube's y0 is baseY), [a0, a1) inside [0, PANEL_W).
        static_assert(TUBE_LENGTH_PX <= PANEL_W, "trace columns index the strip row directly");
        uint16_t *const row = FB + ry * PANEL_W;
        // a row with no shear and no film up: the zone is only the soft ramp over plain residue
        const bool rowPlain = shL == 0 && shR == 0 && !bandL && !bandR;
        const ZoneRow zr{traceA, &tint, ex, exL, hw, invSoftW, xm, invBW, invN, shL, shR, invZL, invZR, etaL, etaR, kRow, visL, visR,
                         softW, xrL, xr, a0, a1, rowPlain, aHi, trZ, traceMemo->blkMax, zl0, zl1, zr0, zr1};
        // thin row (no coat of the span shows on it) and its films: residueRowMode
        const int mode = residueRowMode(zr);
        const bool thin = mode & 1;   // (a thin row's fill and sheared spans write nothing)
#ifdef TUBE_VERIFY
        memcpy(verifyRow, row, PANEL_W * 2);
#endif
        TU_SUB0(tuF);
        if (!thin) traceFillRow(row, traceA, a0, pl1, pr0, a1, tint, aLo, aHi, trZ, traceMemo->blkMax, traceLut);
        TU_SUB(TU_TRFILL, tuF); TU_SUB0(tuS);
        if (!thin && zl0 > pl1) traceShearRow(row, traceA, a0, a1, pl1, zl0, tint, exL, true, shL, invZL);
        if (!thin && pr0 > zr1) traceShearRow(row, traceA, a0, a1, zr1, pr0, tint, ex, false, shR, invZR);
        TU_SUB(TU_TRSHEAR, tuS); TU_SUB0(tuZ);
        {
          residueZones(row, zr, mode);   // not thin as a row: each segment may still be (the deposits lie elsewhere)
#ifdef TUBE_VERIFY
          { uint16_t *const keep = FB; FB = verifyRow - ry * PANEL_W;   // step 6's fill and shear calls, then the step-5 loop, on the copy (px writes FB)
            traceFillRow(verifyRow, traceA, a0, pl1, pr0, a1, tint, aLo, aHi, trZ, traceMemo->blkMax, traceLut);
            if (zl0 > pl1) traceShearRow(verifyRow, traceA, a0, a1, pl1, zl0, tint, exL, true, shL, invZL);
            if (pr0 > zr1) traceShearRow(verifyRow, traceA, a0, a1, zr1, pr0, tint, ex, false, shR, invZR);
        for (int seg = 0; seg < 2; seg++) {
          const int z0 = seg ? zr0 : zl0, z1 = seg ? zr1 : zl1;
          for (int x = z0; x < z1; x++) {
            // liquid coverage the body pass will paint: full inside, the soft-edge ramp across each edge
            // Both coverage ramps share a width: take the smaller numerator before scaling and
            // clamp once. Reciprocals above avoid software float division in this pixel loop.
            const float cr = ex + hw - x - 0.5f, cl = x + 0.5f - exL + hw;
            const float cov = softW > 0
              ? clampf((cr < cl ? cr : cl) * invSoftW, 0, 1)
              : (x >= xrL && x < xr ? 1.0f : 0.0f);
            if (cov >= 1) continue;
            if (rowPlain) {   // the general path below reduces to exactly this
              const int T = traceA[x] ? tint.depthT(traceA[x]) : 0;
              if (T > 0) px(x, y0 + ry, tint.at(T));
              continue;
            }
            // px outward of each contact line; bt = the time edge's share, 0 / 1 on each half, blended across
            // a softW-wide window at the midpoint (short slug, overlapping ramps: the warps join continuously)
            const float oL = exL - x - 0.5f, oR = x + 0.5f - ex, bt = clampf((x + 0.5f - xm) * invBW + 0.5f, 0, 1);
            // shift toward the edge centre and film weight 1/256; the film eases to 0 at N px out, thinning there
            // too (eta * wN: legs) with visibility wN * vis on top (see sim)
            float sh = 0, fw = 0;
            if (bt < 1) { const float k = 1 - bt, wN = ease(oL * invN); if (shL != 0) sh += k * shL * ease(oL * invZL); if (etaL > 0) fw += k * filmRowT(etaL * wN, kRow) * wN * visL; }
            if (bt > 0) { const float wN = ease(oR * invN); if (shR != 0) sh += bt * shR * ease(oR * invZR); if (etaR > 0) fw += bt * filmRowT(etaR * wN, kRow) * wN * visR; }
            // imminent residue sampled at the shifted column, linear between columns
            const float xf = x - sh;
            const int i0 = (int)ffloor(xf);
            const float ft = xf - i0;
            const float r0 = i0 >= a0 && i0 < a1 ? (float)traceA[i0] : 0.0f, r1 = i0 + 1 >= a0 && i0 + 1 < a1 ? (float)traceA[i0 + 1] : 0.0f;
            // the residue the line just laid and the wet film behind it are one coat, counted once: the deeper
            // of the two, never lighter than the residue beside it (see sim)
            const int T = (int)(fmx(r0 + r1 > 0 ? tint.depthF(r0 + (r1 - r0) * ft) : 0.0f, fw) + 0.5f);
            if (T > 0) px(x, y0 + ry, tint.at(T));
          }
        }
            FB = keep; int bad = 0; for (int x = 0; x < PANEL_W; x++) bad += verifyRow[x] != row[x];
            tubeVerify(TV_ZONE, a1 - a0, bad); }
#endif
        }
        TU_SUB(TU_TRZONE, tuZ);
      }
  }
  TU_MARK(TU_TRROWS);

  // Local backing per row and edge for the convex nose (3e): first pixel past the soft ramp, before the
  // body and glow paint it, plus the first pixel of the 3c wet film. See sim.
  if (hasLiquid) {
    const float hw = softW * 0.5f, yc = (H - 1) / 2.0f;
    const bool film3c = !traceMode && p.wetFilm > 0;
    for (int ry = rb0; ry < rb1; ry++) {
      const int y = y0 + ry; const float d = (ry - yc) / yc, rowW = 0.4f + 0.6f * d * d;
      const int xr = (int)ffloor(edges[ry] + hw - 0.5f) + 1, xl = (int)fceil(edgesL[ry] - hw - 0.5f) - 1;
      uint16_t bR = xr >= 0 && xr < L && inStrip(xr, y) ? rd(xr, y) : bBack[ry];
      uint16_t bL = xl >= capX0[ry] && xl < L && inStrip(xl, y) ? rd(xl, y) : bBack[ry];
      if (film3c && s.filmFree > 0.02f && jround(p.wetFilm * s.filmFree) > 0) bR = blend565(bR, bRows[ry], 0.35f * s.filmFree * rowW);
      if (film3c && p.freeLiquid && s.filmHome > 0.02f && jround(p.wetFilm * s.filmHome) > 0) bL = blend565(bL, bRows[ry], 0.35f * s.filmHome * rowW);
      backR[ry] = bR; backL[ry] = bL;
    }
  }
  TU_MARK(TU_BACKING);

  // Liquid body and its soft edge, over the residue backing.
  for (int ry = rb0; ry < rb1; ry++) {
    const float ex = edges[ry], exL = edgesL[ry];
    const int x0 = capX0[ry];
    if (!hasLiquid) continue;
    int xi = (int)ffloor(ex); float frac = ex - xi;
    int xiL = (int)ffloor(exL); float fracL = exL - xiL;
    const int solidLo = solidLoB[ry - rb0], solidHi = solidHiB[ry - rb0];
    hspan(y0 + ry, solidLo, solidHi, bRows[ry]);
    if (p.edgeSoft > 0) {  // soft edge: a coverage ramp `w` px wide centred on the geometric edge.
      // The glow (if any) folds into the same per-pixel alpha min(1, cov + g), anchored to the
      // sub-pixel edge: no integer snapping, so no seam before the glow and no 1-px stepping
      // while the edge moves. alpha is monotone in x by construction (cov and g both decline).
      int w = (int)fmx(1, jround(p.edgeSoft)); float hw = w * 0.5f;
      bool glow = p.edgeGlow > 0 && p.glowStrength > 0;
      const float invW = 1.0f / w, invGlow = glow ? 1 / p.edgeGlow : 0;   // no FP divide unit: multiply in the pixel loops
      // A bead shorter than the two AA ramps composites once using their intersection.
      if (traceMode && ex - exL < w) {
        const float reach = hw + (glow ? p.edgeGlow : 0);
        const int first = (int)fmx(x0, ffloor(exL - reach)), end = (int)fmn(L, fceil(ex + reach));
        for (int x = first; x < end; x++) {
          const float gr = glow ? fmx(0, 1 - (x + 0.5f - ex) * invGlow) : 0;
          const float gl = glow ? fmx(0, 1 - (exL - x - 0.5f) * invGlow) : 0;
          const float ar = fmx(0, (ex + hw - x - 0.5f) * invW) + gr * gr * p.glowStrength * lightK;
          const float al = fmx(0, (x + 0.5f - exL + hw) * invW) + gl * gl * p.glowStrength * lightKL;
          const float a = fmn(1, fmn(ar, al));
          if (a > 0) pxa(x, y0 + ry, bRows[ry], a);
        }
        continue;
      }
      int a0 = (int)ffloor(ex - hw - 0.5f) + 1;
      int aEnd = glow ? (int)fceil(ex + hw - 0.5f + p.edgeGlow) : (int)fceil(ex + hw - 0.5f) - 1;
      uint16_t *const row = FB + ry * PANEL_W;
      TU_SUB0(tuR);
#ifdef TUBE_VERIFY
      memcpy(verifyRow, row, PANEL_W * 2);
      rampRowRScalar(verifyRow, a0, aEnd, ex, hw, invW, invGlow, glow, p.glowStrength, lightK, x0, solidLo, solidHi,
                     traceMode, bBack[ry], bRows[ry]);
#endif
      rampRowR(row, a0, aEnd, ex, hw, invW, invGlow, glow, p.glowStrength, lightK, x0, solidLo, solidHi,
               traceMode, bBack[ry], bRows[ry], bandLo, bandHi);
      int b0 = (int)ffloor(exL - hw - 0.5f) + 1;
      int bEnd = glow ? (int)ffloor(exL - hw - 0.5f - p.edgeGlow) : b0;  // home edge: glow to the left
#ifdef TUBE_VERIFY
      rampRowLScalar(verifyRow, (int)fceil(exL + hw - 0.5f) - 1, bEnd, exL, hw, invW, invGlow, glow, p.glowStrength, lightKL, x0, xi,
                     solidLo, solidHi, traceMode, bBack[ry], bRows[ry]);
#endif
      rampRowL(row, (int)fceil(exL + hw - 0.5f) - 1, bEnd, exL, hw, invW, invGlow, glow, p.glowStrength, lightKL, x0, xi,
               solidLo, solidHi, traceMode, bBack[ry], bRows[ry], bandLo, bandHi);
#ifdef TUBE_VERIFY
      { int bad = 0; for (int x = 0; x < PANEL_W; x++) bad += verifyRow[x] != row[x]; tubeVerify(TV_RAMP, 1, bad); }
#endif
      TU_SUB(TU_RAMP, tuR);
    } else {
      if (frac >= 0.5f) px(xi, y0 + ry, bRows[ry]);
      if (fracL < 0.5f && xiL >= x0) px(xiL, y0 + ry, bRows[ry]);
    }
  }

  TU_MARK(TU_BODY);
  // 3a: front brightening, weighted by row luma
  if (hasLiquid && p.frontBright > 0) {
    const float invFront = 1 / p.frontBright;
    const uint16_t *fT = nullptr, *fTL = nullptr; const bool tab = false;
    for (int ry = rb0; ry < rb1; ry++) {
      const uint16_t hiC = sp ? sp->hiC[ry] : rc.hiC;
      int xi = (int)ffloor(edges[ry]); float rowK = pal.rowK[ry];
      int xiL = (int)ffloor(edgesL[ry]);
      for (int k = 1; k <= p.frontBright; k++) {
        int x = xi - k; if (x < 0) break;
        if (x >= L) continue;
        int T; if (tab) T = fT[ry * EFFECT_MAX + k - 1]; else { float t = 1 - k * invFront; T = alphaT(fmn(1, t * t * 0.85f * lightK * rowK)); }
        px(x, y0 + ry, blend565T(rd(x, y0 + ry), hiC, T));
      }
      if (!p.freeLiquid) continue;
      for (int k = 1; k <= p.frontBright; k++) {   // home edge: lit by the opposite tilt
        int x = xiL + k; if (x >= xi - p.frontBright) break;
        if (x < 0 || x >= L) continue;
        int T; if (tab) T = fTL[ry * EFFECT_MAX + k - 1]; else { float t = 1 - k * invFront; T = alphaT(fmn(1, t * t * 0.85f * lightKL * rowK)); }
        px(x, y0 + ry, blend565T(rd(x, y0 + ry), hiC, T));
      }
    }
  }

  TU_MARK(TU_FRONT);
  // 3b: edge glow — a few px past the edge. Hard-edge path only (edgeSoft = 0); with a soft
  // edge the glow is folded into the step-3 per-pixel alpha.
  if (hasLiquid && p.edgeSoft <= 0 && p.edgeGlow > 0 && p.glowStrength > 0) {
    const float invGlow = 1 / p.edgeGlow;
    const uint16_t *gT = traceMode ? nullptr : effectTable(glowT[0], p, bBack, bRows, gen, lightK, true);
    const uint16_t *gTL = !traceMode && p.freeLiquid ? effectTable(glowT[1], p, bBack, bRows, gen, lightKL, true) : nullptr;
    const bool tab = gT && (!p.freeLiquid || gTL);
    for (int ry = rb0; ry < rb1; ry++) {
      // glow starts at the first px past the RENDERED hard edge (round(ex)), never leaving a
      // 1-px tube-back gap that flickers as frac crosses 0.5
      int xg = (int)jround(edges[ry]), xgL = (int)jround(edgesL[ry]) - 1;
      for (int k = 0; k < p.edgeGlow; k++) {
        int xr = xg + k, xl = xgL - k;
        if (xr < L) {
          if (traceMode) { float t = 1 - k * invGlow; pxa(xr, y0 + ry, bRows[ry], fmn(1, t * t * p.glowStrength * lightK)); }
          else {
            uint16_t c; if (tab) c = gT[ry * EFFECT_MAX + k]; else { float t = 1 - k * invGlow; c = blend565(bBack[ry], bRows[ry], fmn(1, t * t * p.glowStrength * lightK)); }
            px(xr, y0 + ry, c);
          }
        }
        if (p.freeLiquid && xl >= capX0[ry]) {
          if (traceMode) { float t = 1 - k * invGlow; pxa(xl, y0 + ry, bRows[ry], fmn(1, t * t * p.glowStrength * lightKL)); }
          else {
            uint16_t c; if (tab) c = gTL[ry * EFFECT_MAX + k]; else { float t = 1 - k * invGlow; c = blend565(bBack[ry], bRows[ry], fmn(1, t * t * p.glowStrength * lightKL)); }
            px(xl, y0 + ry, c);
          }
        }
      }
    }
  }

  TU_MARK(TU_GLOW);
  // 3c: wet film left by a receding edge (see sim step 3c). In trace mode the film is the wet band
  // of 3d instead (full liquid at the edge, thinning into the residue), so this faint one is skipped.
  if (!traceMode && hasLiquid && p.wetFilm > 0 && (s.filmFree > 0.02f || (p.freeLiquid && s.filmHome > 0.02f))) {
    const float yc = (H - 1) / 2.0f;
    for (int ry = rb0; ry < rb1; ry++) {
      float d = (ry - yc) / yc, rowW = 0.4f + 0.6f * d * d;
      int nR = (int)jround(p.wetFilm * s.filmFree), nL = p.freeLiquid ? (int)jround(p.wetFilm * s.filmHome) : 0;
      int xg = softW > 0 ? (int)fceil(edges[ry] + softW * 0.5f - 0.5f) : (int)fceil(edges[ry]);
      int xgL = softW > 0 ? (int)ffloor(edgesL[ry] - softW * 0.5f - 0.5f) : (int)ffloor(edgesL[ry]);
      for (int k = 0; k < nR; k++) if (xg + k < L) pxa(xg + k, y0 + ry, bRows[ry], 0.35f * s.filmFree * rowW * (1 - (float)k / nR));
      for (int k = 0; k < nL; k++) if (xgL - k >= capX0[ry]) pxa(xgL - k, y0 + ry, bRows[ry], 0.35f * s.filmHome * rowW * (1 - (float)k / nL));
    }
  }

  TU_MARK(TU_FILM);
  // 4: highlight inset
  if (hasLiquid && p.highlightInset > 0) {
    int hiTop = highlightTop(p, s.light);
    for (int ry = hiTop > rb0 ? hiTop : rb0; ry < hiTop + p.highlightH && ry < rb1; ry++) {
      if (ry < 0) continue;
      float ex = edges[ry];
      int bi = hiTop + (int)p.highlightH + 1; if (bi > H - 1) bi = H - 1;
      uint16_t bodyRow = sp ? shade565(pal.rows[bi], rc.shadeF[ry]) : pal.rows[bi];   // the other row's colour, in this row's shade
      int xl = (int)fmx(0, ffloor(edgesL[ry]));   // home edge (0 unless the liquid is free)
      for (int x = (int)ffloor(ex - p.highlightInset); x < (int)ffloor(ex); x++) {
        if (x < xl) continue;   // never outside the column
        float t = (x - (ex - p.highlightInset)) / p.highlightInset;
        px(x, y0 + ry, blend565(bRows[ry], bodyRow, t));
      }
      for (int x = xl; x < xl + p.highlightInset && x < ex; x++) {
        float t = 1 - (float)(x - xl) / p.highlightInset;
        px(x, y0 + ry, blend565(bRows[ry], bodyRow, t));
      }
    }
  }

  TU_MARK(TU_INSET);
  // 3e: meniscus surface, over residue and the inset highlight. Concave bands grade from
  // a dark inner shoulder to a lit rim with subpixel coverage; convex noses shade inward.
  // Alpha-over blends the stroke over the actual smear. Both branches fade as the ring
  // meets the profile. See sim step 3e. No extra buffers or allocations. Its per-frame terms and the marks' facts
  // per row (strokes, layer weights) come from before the band loop (step 9; concave() there and here).
  if (band3e) {
    const float hw = softW * 0.5f, transK = clampf(p.liquidTransparency, 0, 1);
    const uint16_t blickN = rc.blickN;   // the blick reflects the room light: neutral, at liquidHi's luma (buildRowCache)
    auto tone = [&](uint16_t c) -> uint16_t { return rc.toneT > 0 ? blend565T(c, rc.toneC, rc.toneT) : c; };   // the lid's (model C: untoned at a negative tone)
    auto toneD = [&](uint16_t c) -> uint16_t { return rc.depthOn ? depthFilter(c, rc.depthK) : tone(c); };   // the side band's (sim toneD)
    // the same toward the row's shaded tone colour (the convex nose mixes shaded colours); a negative tone: the extra path
    auto toneS = [&](uint16_t c, int ry) -> uint16_t { return rc.depthOn ? depthFilter(c, rc.depthK) : rc.toneT > 0 ? blend565T(c, sp ? sp->toneC[ry] : rc.toneC, rc.toneT) : c; };
    auto surface = [&](int ry, float xm, float xw, int dir, float lk, int xlo, int xhi) TUBE_IRAM {
      const int y = y0 + ry; const float tw = dir * (xw - xm);   // ring lead in the edge's own outward sense
      if (tw == 0) return;
      const float lo = fmn(xm, xw), hi = fmx(xm, xw);   // pixel centres in [lo, hi)
      int x0 = (int)fceil(lo - 0.5f), x1 = (int)fceil(hi - 0.5f); if (x0 < xlo) x0 = xlo; if (x1 > xhi) x1 = xhi;
      if (tw > 0) {   // concave: shaded surfaceWidth-px band, clipped to the wall ring
        // Overlap the body's AA ramp so it joins the shoulder without a bare-glass seam.
        float a, wEff, blickK, rimK;
        if (!concave(ry, tw, dir, lk, a, wEff, blickK, rimK)) return;   // below visible opacity
        const float shade = 0.6f * (1 - fmn(1, lk));   // unlit edge: toward the deep liquid colour
        const PalCache &pc = *palCache;   // per-row colours (buildBandRows)
        const uint16_t blickC = sp ? shade565(blickN, rc.shadeF[ry]) : blickN;   // the blick: neutral room light, row shaded (sim)
        const uint16_t inner = sp ? sp->bandInner[ry] : pc.bandInner[ry];
        const uint16_t outer = sp ? shade565(toneD(blend565(pc.bandLensMix[ry], rc.darkC, shade)), rc.shadeF[ry]) : toneD(blend565(pc.bandLensMix[ry], rc.darkC, shade));
        const float invWidth = 1 / (wEff + hw);
        const float pull = dir > 0 ? pullR : pullL;
        // Float mixes once per row, like the sim's blend565.
        const uint16_t rimC = sp ? sp->bandRimC[ry] : pc.bandRimC[ry];
#ifdef TUBE_VERIFY
        {
          const float backK = pc.bandBackK[ry];
          const float backK0 = fmn(1, luma(to888(pal.tubeBackRows[ry])) / 255.0f);
          const uint16_t inner0 = toneD(blend565(pal.rows[ry], rc.darkC, 0.3f));
          const uint16_t outer0 = toneD(blend565(blend565(rc.lensC, pal.rows[ry], 0.2f), rc.darkC, shade));
          const uint16_t rimC0 = q(mix(to888(rc.hiC), to888(q(mix(to888(pal.rows[ry]), to888(rc.darkC), 0.75f))), backK0));
          tubeVerify(TV_BAND, 4, (inner0 != pc.bandInner[ry]) + (outer0 != toneD(blend565(pc.bandLensMix[ry], rc.darkC, shade))) + (rimC0 != pc.bandRimC[ry]) + (memcmp(&backK0, &backK, 4) != 0));
        }
#endif
        // Pixel-footprint coverage for the stroke and rim; no integer-column snapping. See sim.
        const float cLo = dir > 0 ? xm - hw : xm - wEff, cHi = dir > 0 ? xm + wEff : xm + hw;
        int xa = (int)ffloor(cLo), xb = (int)fceil(cHi); if (xa < xlo) xa = xlo; if (xb > xhi) xb = xhi;
        TU_SUB0(tuB);
        TCLIP(FB + ry * PANEL_W, PANEL_W);
        bandRow(FB + ry * PANEL_W, xa, xb, xm, dir, hw, wEff, invWidth, a, fill, blickK, pull, rimK, inner, outer, bRows[ry], blickC, rimC);
        TU_SUB(TU_BANDK, tuB);
      } else {   // convex: thin nose inside the profile back to the ring
        // The thin nose shows the local backing sampled before body and glow (bare back, or a receding
        // edge's liquid-coloured film / residue: no pale crescent). Motion never fades it. See sim.
        const float noseK = p.surfaceBand;
        const uint16_t back = dir > 0 ? backR[ry] : backL[ry];
        const uint16_t c = toneS(blend565(blend565(bRows[ry], back, 0.55f), sp ? sp->hiC[ry] : rc.hiC, 0.5f * transK), ry);
        const float invTw = 1 / tw;
        for (int x = x0; x < x1; x++) {
          float t = dir * (x + 0.5f - xm); if (t > -hw) continue;
          float a = noseK * fmn(1, -tw) * (1 - sqrtf(fmx(0, t * invTw)));   // t/tw: 1 at the ring, 0 at the tip
          if (a >= 1 / 255.0f) pxa(x, y, c, fmn(1, a));
        }
      }
    };
    // the lid (desk view): per row its terms and colours, then lidRow (sim lid()). noinline: out of the IRAM band loop
    // (flash; internal RAM is the BLE window's)
    auto lidDraw = [&](int ry, int xlo, int xhi) __attribute__((noinline)) {
      const float w = strokeR[ry], xm = edges[ry];
      float a, blickK, rimK;
      {   // the meniscus seen from below under the front line, on every row it reaches (sim lidUnder)
        const float hU = lidK * lidLaw->uS[ry];
        if (hU > 0) {
          float kU = ((strokeA * LID_UNDER) * (fmn(1, lightK) * (1 - pullR))) * fmn(1, lidK);
          if (look->rimGapAny && look->rimGap[ry] > 0) kU = kU * (1 - look->rimGap[ry]);   // the floating foam's gap (fizzRimGap)
          if (kU >= 1 / 255.0f) {
            const uint16_t gloss = lidLaw->gloss, cU = sp ? shade565(gloss, rc.shadeF[ry]) : gloss;
            uint16_t *row = FB + ry * PANEL_W;
            TCLIP(row, PANEL_W);
            const float x0 = xm - hU;
            const int xa0 = (int)ffloor(x0), xb0 = (int)fceil(xm);
            for (int x = xa0 > xlo ? xa0 : xlo, xe = xb0 < xhi ? xb0 : xhi; x < xe; x++) {
              const float cov = fmn((float)(x + 1), xm) - fmx((float)x, x0);
              if (cov > 0) rowPxa(row, x, cU, fmn(1, kU * cov));
            }
          }
        }
      }
      if (!(w > 0)) return;
      if (!lidTerms(ry, w, lightK, a, blickK, rimK)) return;
      if (look->rimGapAny && look->rimGap[ry] > 0) rimK = rimK * (1 - look->rimGap[ry]);   // the front rim breaks under a dome at the front line
      const float shade = 0.6f * (1 - fmn(1, lightK));
      const PalCache &pc = *palCache;
      const uint16_t gloss = lidLaw->gloss, blickC = sp ? shade565(gloss, rc.shadeF[ry]) : gloss;   // the light (sim lidGlossN)
      // the colours as the sim mixes them (its blend565: in 888, rounded once, half up), not by the band cache's 1/256
      // steps (pc.bandInner / bandLensMix, the side view's band): the lid is near opaque on a dark liquid or at a steep
      // pose, where a step's 1 LSB showed (check_meniscus lid-60--0.6-0-0.97: 17 / 255). The constant shares in integers
      // (mix565Q: the sim's double rounds a tie of 0.3 up, a float 0.3f down); the shade's by a float mix. Flash, a lid row.
      const uint16_t inner0 = tone(mix565Q(pal.rows[ry], rc.darkC, 3, 10));
      const uint16_t outer0 = tone(q(mix(to888(mix565Q(rc.lensC, pal.rows[ry], 1, 5)), to888(rc.darkC), shade)));
      const uint16_t inner = sp ? shade565(inner0, rc.shadeF[ry]) : inner0, outer = sp ? shade565(outer0, rc.shadeF[ry]) : outer0;
      const uint16_t rimC = sp ? sp->bandRimC[ry] : pc.bandRimC[ry];
      const uint16_t rimB0 = mix565Q(pal.rows[ry], rc.darkC, 3, 4), rimBC = sp ? shade565(rimB0, rc.shadeF[ry]) : rimB0;
      int xa = (int)ffloor(xm - hw), xb = (int)fceil(xm + w); if (xa < xlo) xa = xlo; if (xb > xhi) xb = xhi;
      TCLIP(FB + ry * PANEL_W, PANEL_W);
      lidRow(FB + ry * PANEL_W, xa, xb, xm, hw, w, 1 / (w + hw), a, blickK, pullR, rimK, lidRimB * fmn(1, w / 2), inner, outer, bRows[ry], blickC, rimC, rimBC,
             lidLaw->law, lidLaw->q[ry] * lidLaw->dens, lidLaw->pb, lidLaw->rimW, lidLaw->glR + ry * LID_GLR_N1);
    };
    for (int ry = rb0; ry < rb1; ry++) {
      int xi = (int)ffloor(edges[ry]), xa = (int)ffloor(edgesL[ry]) + 1; if (xa < capX0[ry]) xa = capX0[ry];
      if (lidT > 0) lidDraw(ry, xa, L);
      else surface(ry, edges[ry], wallX(ry, xe, tanR, capR), 1, lightK, xa, L);
      if (p.freeLiquid) surface(ry, edgesL[ry], wallXL(ry, xs, tanL, capL), -1, lightKL, capX0[ry], xi);
    }
  }

  TU_MARK(TU_BAND);
  // remaining: the base rendered mirrored, flipped here (the mark bounds came mirrored from before the loop)
  if (mir) for (int ry = rb0; ry < rb1; ry++) {
    uint16_t *row = FB + ry * PANEL_W;
    TCLIP(row, PANEL_W);
    for (int a = 0, b = L - 1; a < b; a++, b--) { uint16_t t = row[a]; row[a] = row[b]; row[b] = t; }
  }
  TU_MARK(TU_BOUNDS);
#ifndef TUBE_BAND_INLINE
  };
  for (int rb0 = 0; rb0 < H; rb0 += TUBE_BAND) {
    const int rb1 = rb0 + TUBE_BAND < H ? rb0 + TUBE_BAND : H;
    TILE_BAND_START(rb0);
    bandRows(rb0, rb1);
    TILE_BAND_MARKS(rb0, rb1);
    TILE_BAND_SPARES(rb0, rb1);
    TILE_BAND_END(rb0, rb1);
  }
#else
  TILE_BAND_MARKS(rb0, rb1);
  TILE_BAND_SPARES(rb0, rb1);
  TILE_BAND_END(rb0, rb1);
  }   // row bands
#endif
#undef TILE_BAND_START
#undef TILE_BAND_MARKS
#undef TILE_BAND_END
#undef TILE_BAND_SPARES
#if TILE_RENDER
  FB = stripFB; bandLo = FB; bandHi = FB + H * PANEL_W; rowLo = baseY; rowHi = baseY + H;
  TCLIP_SET(stripFB, stripFB + (size_t)H * PANEL_W);
  tile_end(laneOf());   // nothing touched the strip since tile_begin: every mark ran in the tiles
  if (spareNext < spareEnd) { spareTiles(H, tileSlot, false); tile_end(laneOf()); }   // spare rows left: every drawn row landed
  TU_MARK(TU_TILE);
  if (stripLens) {   // reads other rows: on the strip, the conflicts' edge shade, then the digits printed over it (the push writes the lines back)
    applyLens(p);
    if (rc.shadeConf) postShade();
    if (haveLabels && p.digitsOnTop) { digitMark.shade = rc.shadeOn ? rc.shadeT : nullptr; labelBand(y0, labels, digitWarp, digitMark, false, 0, H); digitMark.shade = shF; }
    TU_MARK(TU_TOP);
  }
  {
    const int e = cleanStrip[0] == stripFB ? 0 : cleanStrip[1] == stripFB ? 1 : cleanStrip[0] == nullptr ? 0 : 1;
    cleanStrip[e] = stripLens ? nullptr : stripFB;
  }
  rec->tube = (int8_t)idx; rec->seq = renderSeq; rec->rows = (int16_t)H;
  rec->valid = hashOn && hashH == H && hashShadeVer == rc.shadeVer;   // the table held the tube's last render (renderSeq - 1), the same rows and edge shade
  hashH = hashOn ? H : -1; hashShadeVer = rc.shadeVer;
#if defined(TILE_VERIFY) && !defined(TUBE_BAND_INLINE)
  {   // the whole render again straight into a PSRAM copy of the strip (the step-6 path: bands, then every mark over the
      // whole tube, the lens, the top digits), compared with what the tiles left
    FB = tileVerifyStrip; bandLo = FB; bandHi = FB + H * PANEL_W;
    TCLIP_SET(tileVerifyStrip, tileVerifyStrip + (size_t)H * PANEL_W);
    for (int rb0 = 0; rb0 < H; rb0 += TUBE_BAND) bandRows(rb0, rb0 + TUBE_BAND < H ? rb0 + TUBE_BAND : H);
    marks(0, H, false);
    if (stripLens) { applyLens(p); if (rc.shadeConf) postShade(); }
    if (haveLabels && p.digitsOnTop) { if (stripLens) digitMark.shade = rc.shadeOn ? rc.shadeT : nullptr; labelBand(y0, labels, digitWarp, digitMark, false, 0, H); digitMark.shade = shF; }
    uint32_t bad = 0;
    for (int i = 0; i < H * PANEL_W; i++) bad += tileVerifyStrip[i] != stripFB[i];
    tileVerify((uint32_t)H * PANEL_W, bad);
    if (spareOn) {   // the spare rows the bands left, against the same copies of the re-render
      spareRows(tileVerifyStrip, tileVerifyStrip, 0, H); bad = 0;
      for (size_t i = (size_t)rc.spareS0 * PANEL_W, e = (size_t)(rc.spareS0 + rc.spareN) * PANEL_W; i < e; i++) bad += tileVerifyStrip[i] != stripFB[i];
      tileVerify((uint32_t)rc.spareN * PANEL_W, bad);
    }
    FB = stripFB; bandLo = FB; bandHi = FB + H * PANEL_W;
    TCLIP_SET(stripFB, stripFB + (size_t)H * PANEL_W);
    TU_MARK(TU_TILE);
  }
#endif
#else
  marks(0, H, false);   // the strip path: every mark stage over the whole tube
  if (stripLens) { applyLens(p); if (rc.shadeConf) postShade(); }   // the conflicts' shown rows take their own edge shade
  if (haveLabels && p.digitsOnTop) { if (stripLens) digitMark.shade = rc.shadeOn ? rc.shadeT : nullptr; labelBand(y0, labels, digitWarp, digitMark, false, 0, H); }
  if (spareOn) {   // the push applies the lens: the conflicts' darker shown rows as copies (RowCache lensMap)
    spareRows(FB, FB, 0, H);
#if defined(BOARD_LCD316) && defined(__XTENSA__)
    // past the rows the push writes back (strip_to_psram): its DMA reads PSRAM (whole lines of their own, RowCache spareS0)
    esp_cache_msync(FB + (size_t)rc.spareS0 * PANEL_W, (size_t)rc.spareN * PANEL_W * 2, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
#endif
  }
  TU_MARK(TU_TOP);
#endif
  if (lensOut) *lensRowsOut = rc.lensOn ? rc.shadeConf ? rc.lensMap : rc.lensSrc : nullptr;   // the push applies it
}

// A class's mask geometry for a radius r (dyl |dy| rows of xw |dx| steps, plus a byte a row): its bytes.
static inline int fizzMaskGeom(float r, int &xw, int &dyl) {
  const float rOut = r + 0.5f; xw = (int)(rOut * FIZZ_MQ) + 2; dyl = (int)(rOut * FIZZ_MDY) + 2;
  return dyl * (xw + 1);
}
static std::atomic<int> fizzMaskPeak{0};   // bytes a size push asked for past the pool (0: none; INT_MAX: radii no mask can hold), reported by main
int fizzMaskOverflow() { return fizzMaskPeak.load(std::memory_order_relaxed); }
static void buildFizzClasses(FizzLook &fl, const Params &p) {
  int need = 0; bool sane = true;   // every class a real disc (fizzSizeVar past 2 would make the small ones negative)
  fl.masks = false;
  for (int k = 0; k < FIZZ_SIZES; k++) {
    FizzClass &c = fl.k[k];
    const float r = fizzR(p, 0.5f + (k + 0.5f) * (1.0f / FIZZ_SIZES)), rIn = r - 0.5f, rOut = r + 0.5f, kc = r - 1;   // fizzV's values
    c.r = r; c.kc = kc;
    c.in2 = rIn >= 1 ? rIn * rIn * (1 - 1e-4f) : -1; c.out2 = rOut * rOut * (1 + 1e-4f);
    c.core = r >= 1.5f && kc > 0; c.core2Lo = kc * kc * (1 - 1e-4f); c.core2Hi = kc * kc * (1 + 1e-4f);
    c.off = fmn(r * p.fizzShadeOff, r - 1);   // core shift, centre kept in the disc (sim)
    c.blick = r >= 2.5f && p.fizzBlick > 0;
    const float rb = fmx(0.6f, r * 0.25f), rbIn = rb - 0.5f;
    c.bk = 0.4f * (r - 1); c.rbOut = rb + 0.5f; c.bIn2 = rbIn * rbIn * (1 - 1e-4f); c.bOut2 = c.rbOut * c.rbOut * (1 + 1e-4f);
    // A mask holds 0 < r < 62 (a row's widest |dx| step is a byte); past that (sizes pushed beyond the sliders) no
    // size arithmetic is done and every bubble draws analytically.
    const bool ok = r > 0 && r < 62;
    sane = sane && ok;
    c.maskOff = need;
    if (ok) need += fizzMaskGeom(r, c.xw, c.dyl); else c.xw = c.dyl = 0;
  }
  fl.need = need; fl.sane = sane;
  fl.key[0] = p.fizzSize; fl.key[1] = p.fizzSizeVar; fl.key[2] = p.fizzShadeOff; fl.key[3] = p.fizzBlick; fl.valid = true;
}
// The masks both tubes share: the first tube to find them stale for its size params (re)builds them (planFizz); a tube
// takes them only while they match its params, and one that finds the other building draws analytically that frame
// (the two cores render at once; both tubes have the same params, so neither is drawing from them then).
// ready: release / acquire, so a tube that sees them ready for its params sees every byte of them.
#ifndef MALLOC_CAP_INTERNAL   // host builds
#define MALLOC_CAP_INTERNAL 0
#define MALLOC_CAP_8BIT 0
#endif
#ifdef BOARD_LCD316
#define FIZZ_MASK_INTL 8192   // internal RAM: user-fav needs 8123 B, the median preset ~2 KB
#else
#define FIZZ_MASK_INTL 0      // the AMOLED keeps its internal RAM
#endif
static struct {
  std::atomic<bool> ready{false}, building{false};
  float key[2] = {0, 0};                      // fizzSize, fizzSizeVar they are built for
  uint8_t *intl = nullptr, *ps = nullptr;     // the internal pool (FIZZ_MASK_INTL), the PSRAM one (fizzMaskWorst), render_init
  int psCap = 0;
  const uint8_t *pool = nullptr;              // the pool they are in
} fizzMasks;
static void writeFizzMasks(const FizzLook &fl, uint8_t *pool) {
  for (int k = 0; k < FIZZ_SIZES; k++) {
      const FizzClass &c = fl.k[k];
      uint8_t *const m = pool + c.maskOff, *const wide = m + c.dyl * c.xw;
      for (int dq = 0; dq < c.dyl; dq++) {
        const float dy = dq * (1.0f / FIZZ_MDY); int xm = 255;
        for (int i = 0; i < c.xw; i++) {
          const float dx = i * (1.0f / FIZZ_MQ), d2 = dx * dx + dy * dy;
          const float cov = d2 >= c.out2 ? 0 : d2 <= c.in2 ? 1 : clampf(c.r + 0.5f - sqrtExact(d2), 0, 1);
          const int t8 = (int)(cov * 255 + 0.5f);
          m[dq * c.xw + i] = (uint8_t)t8;
          if (t8) xm = i;
        }
        wide[dq] = (uint8_t)xm;
      }
  }
}
// This frame's masks for a tube (planFizz, before its bubbles are planned).
static void takeFizzMasks(FizzLook &fl, const Params &p) {
  const bool intl = fl.need <= FIZZ_MASK_INTL && fizzMasks.intl, fits = fl.sane && (intl || fl.need <= fizzMasks.psCap);
  if (!fits) { atomicMax(fizzMaskPeak, fl.sane ? fl.need : INT_MAX); fl.masks = false; return; }
  auto match = [&]() { return fizzMasks.ready.load(std::memory_order_acquire) && fizzMasks.key[0] == p.fizzSize && fizzMasks.key[1] == p.fizzSizeVar; };
  bool idle = false;
  if (!match() && fizzMasks.building.compare_exchange_strong(idle, true, std::memory_order_acquire)) {
    if (!match()) {   // still stale (the other tube may have built them meanwhile)
      fizzMasks.ready.store(false, std::memory_order_release);
      uint8_t *const pool = intl ? fizzMasks.intl : fizzMasks.ps;
      writeFizzMasks(fl, pool);
      fizzMasks.pool = pool; fizzMasks.key[0] = p.fizzSize; fizzMasks.key[1] = p.fizzSizeVar;
      fizzMasks.ready.store(true, std::memory_order_release);
    }
    fizzMasks.building.store(false, std::memory_order_release);
  }
  fl.masks = match(); fl.mask = fl.masks ? fizzMasks.pool : nullptr;
}
// The live loop renders both tubes at once: it prepares the masks here first, on one core (main renderBoth), so no
// tube builds them while the other draws; sequential callers (host checks, `X`) may skip it (planFizz builds them).
void render_fizz_prepare(const Params &p) {
  if (!p.fizz) return;
  FizzLook &fl = *tubes[0].look;
  if (!fl.valid || fl.key[0] != p.fizzSize || fl.key[1] != p.fizzSizeVar || fl.key[2] != p.fizzShadeOff || fl.key[3] != p.fizzBlick) buildFizzClasses(fl, p);
  takeFizzMasks(fl, p);
}
// The mask pool's bytes for the sliders' largest bubbles (fizzSize 16 design px, fizzSizeVar 0..1): per class the
// bigger of its sizes at spread 0 and 1 (a class's radius is linear in the spread and its mask grows with the radius),
// so no slider setting needs more (render_init). +0.5 px: the board's px scaling may round.
static int fizzMaskWorst() {
  const float size = 16 * PX_SCALE_MAX + 0.5f; int worst = 0;
  for (int k = 0; k < FIZZ_SIZES; k++) {
    int xw, dl, most = 0;
    for (int e = 0; e <= 1; e++) { const int b = fizzMaskGeom(size / 2 * (1 + (0.5f + (k + 0.5f) * (1.0f / FIZZ_SIZES) - 1) * e), xw, dl); if (b > most) most = b; }
    worst += most;
  }
  return worst;
}
// The render-time endpoint clamp of a vertical bubble (planBubble; docs/tilted-fizz-plan.md point 5): its centre u = s x
// at most its own endpoint target on each edge, the whole-disc support of L + P (fizzEndSupportE) against this frame's
// profiles and bands (the stepper ran on an older frame's), over the footprint it is drawn with: r along the tube, r / m
// across (m = fizzMag: the lens magnifies the rows, so the sprite is pre-squashed). Once per bubble; an edge farther
// than r from every row of the footprint (u <= min s S - r + min(0, P) <= every row's L + P - h; fizzEndNegP) skips its roots.
// kR / kL: its endpoint coefficients (the body, the band at its row; the veil's front exemption). See sim fizzEndClampX.
// Pinned like the stepper (no fused multiply-add; its helpers inline into it): the drawn endpoint the host computes.
// tgt, cap: side `need`'s target and capture boundary (its zone's start, uc - FOAM_CATCH) in outward u = s x, by the
// stepper's own support (where it parks and catches the bubble: the floating foam's activation; its roots always taken;
// need 0: none, NaN).
static float __attribute__((noinline, optimize("fp-contract=off"))) fizzEndClampX(const Tube &t, const Params &p, const Fizz &f, const FizzBody &bd, const float *mag, float &kR, float &kL,
                                                                                 int need = 0, float *tgt = nullptr, float *cap = nullptr) {
  const int H = t.H; const float r = fizzR(p, f.v), a = boreR(p) - r, m = fizzMag(mag, H, f.y, r), ry = r / m;
  FizzLid lt; const FizzLid *const lid = fizzLidV(t.lid.on ? &t.lid : nullptr, f.v, lt);   // its size class's pf (fizzFloat)
  kR = fizzEndKS(lid, 1, bd.y, bd.z, a, r, t.strokeR, H, f.y); kL = fizzEndK(bd.y, bd.z, a, r, rowLerp(t.strokeL, H, f.y));
  const int a0 = (int)fmx(0, fceil(f.y - ry)), b0 = (int)fmn(H - 1, ffloor(f.y + ry));
  float x = f.x; if (tgt) *tgt = *cap = NAN;
  for (int s = 1; s >= -1; s -= 2) {   // the time edge, then the home edge (the last word, as before)
    const float *const S = s > 0 ? t.fizzSurf : t.fizzSurfL, *const B = s > 0 ? t.strokeR : t.strokeL; const float u = s * x;
    if (s != need && a0 <= b0) {
      float lo = INFINITY; for (int iy = a0; iy <= b0; iy++) lo = fmn(lo, s * S[iy]);
      if (!(u > lo - r - fizzEndNegP(lid, s, r))) {
#ifdef FIZZ_BOUND_CHECK
        float ec, et; fizzEndSupportE(S, B, H, s, f.y, r, ry, m, s > 0 ? kR : kL, ec, et, fizzEndLp(lid, s)); fbcCheck(!(u > et), "render clamp skipped", u, et);
#endif
        continue;
      }
    }
    float uc, ut; fizzEndSupportE(S, B, H, s, f.y, r, ry, m, s > 0 ? kR : kL, uc, ut, fizzEndLp(lid, s));
    if (s == need && tgt) {   // the stepper's own support (its footprint: r across, no lens), where it captures and parks
      float ucS, utS; fizzEndSupport(S, B, H, s, f.y, r, s > 0 ? kR : kL, ucS, utS, fizzEndLp(lid, s)); *tgt = utS; *cap = ucS - FOAM_CATCH;
    }
    if (u > ut) x = s * ut;
  }
  if (lid) kR = 1;   // the veil's exemption: under the lid the foam is seen from above through the surface, no wedge in front (veil x 0)
  return x;
}
// The b_draw over which a masked bubble hands over to its dome (planDome, domeRowT; the sim has no masks: its limit is
// today's analytic disc).
#define FIZZ_DOME_HANDOFF_B 0.02f
// The floating cavity's contrast x (1 - this q): the dome's lower contour (sim FIZZ_CAVITY_FADE).
#define FIZZ_CAVITY_FADE 0.8f
// Floating foam (fizzFloat; docs/fizz-meniscus/brief-impl2.md; Astra astra-model3.md; sim step 5's floating block): a
// parked bubble's activation act = smoothstep(clamp(t x 1.1))^2 (t: the stepped body from its capture boundary to its target) (stateless; 0 far from its endpoint
// target; 1 within 0.09 r of it: the render's target and the stepper's differ by the lens), its size class's b x act its
// shape (the class's at act 1, else lidFloatShape: per morphing bubble), and with b_draw > 0 its pieces in one sprite
// (DomePlan; b.cls -2, b.qt its index; b.fx the cavity's drawn centre). Under the lid (the time edge) the cavity's route
// lerps by sF from the wall (Jw, Kw) to the surface (Js, K), scaled to today's squash sqQ, its centre today's pivot; the
// dome and the ring take the dry-air chart (Ja, K, 1 / cos delta). No lid (or the home edge): the side view (J 1, K 0),
// the waterline pinned to today's disc top. b_draw 0: the bubble stays today's (byte for byte). -DFIZZ_FLOAT_DRAW_OFF
// (test_compare_device's limit check): parked at pf(b), drawn as today.
static void __attribute__((noinline)) planDome(const FizzLook &fl, const Fizz &f, BubblePlan &b, MarkPlan &mp, float fx, float tgt, float cap, float r, float m,
                                               float sF, int sqQ, float popD, uint16_t blickC, bool lidOn, const Params &p) {
#ifdef FIZZ_FLOAT_DRAW_OFF
  return;
#endif
  // the stepped body (f.x) from the capture boundary (0) to its target (1), both the stepper's; x 1.1: act exactly 1
  // within 9 % of that run below the target
  const int sd = f.life > 0 ? 1 : -1;
  const float t = clampf(((sd * f.x - cap) / fmx(tgt - cap, 1e-3f)) * 1.1f, 0, 1), ss = (t * t) * (3 - 2 * t), act = ss * ss;   // s^2: a slow start (the capture step)
  const LidFloat &shK = fl.flCls[fizzClass(f.v)];
  const float bD = shK.b * act;
  if (!(bD > 0)) return;
  // today's bubble drawn by its mask (a class bubble, masks built: planBubble left b.cls / b.qt): handed over to the
  // dome over b_draw 0 .. FIZZ_DOME_HANDOFF_B, both drawn in one write (domeRowT); else the dome's limit is today's disc
  const bool masked = b.cls >= 0 && fl.masks;
  const float hb = clampf(bD * (1 / FIZZ_DOME_HANDOFF_B), 0, 1);
  LidFloat shM; const LidFloat &sh = act >= 1 ? shK : (shM = lidFloatShape(bD));
  const bool onLid = lidOn && sd > 0;
  const LidFoam &lf = fl.lfF;
  const float Jr = onLid ? lf.Jw + (lf.Js - lf.Jw) * sF : 1.0f, Kr = onLid ? lf.Kw + (lf.K - lf.Kw) * sF : 0.0f;
  const float Ja = onLid ? lf.Ja : 1.0f, Kd = onLid ? lf.K : 0.0f, icd = onLid ? lf.icd : 1.0f;
  const float gR = (sqQ * (1.0f / 16384)) * rsqrtApprox(Jr * Jr + Kr * Kr), Je = Jr * gR, Ke = Kr * gR;
  const float jv = Je * sh.v, km = Ke * sh.m, axC = sqrtApprox(jv * jv + km * km);
  const float cC = onLid ? fx + (sd * ((1 - axC) * r)) * 0.5f : fx + sd * ((1 + sh.C) * r);
  DomePlan &dp = mp.dome[mp.nDome];
  dp.act = act; dp.hand = masked ? (hb * hb) * (3 - 2 * hb) : 1.0f; dp.mq = masked ? b.qt : 0; dp.mCls = (int8_t)(masked ? b.cls : -1);
  dp.mIyA = b.iyA; dp.mIyB = b.iyB;
  dp.sd = (float)sd; dp.axC = axC; dp.sxC = 1 / axC; dp.syC = 1 / sh.m;
  const float oL = (-Je * sh.C) * r;
  dp.oL = oL;
  dp.Xc = Je > 1e-4f ? ((-sh.C * r) * (axC * axC)) / (Je * (sh.v * sh.v)) : 1e30f;
  const float Aw = (Kd * sh.rho) * r, Bw = sh.rho * r;
  dp.Aw = Aw; dp.Bw = Bw; dp.Lh = fmx(0, Bw - Aw);
  const float s0 = clampf((Aw - 0.5f) * (1 / 0.75f), 0, 1), k0 = fmn(1, Bw);
  dp.sW = (s0 * s0) * (3 - 2 * s0); dp.kW = (k0 * k0) * (3 - 2 * k0);
  dp.iW = dp.sW > 0 ? 1 / (Aw * Aw) : 0; dp.jW = 1 / fmx(Bw * Bw, 1e-12f);
  const float AwC = (Ke * sh.rho) * r, c0 = clampf((AwC - 0.5f) * (1 / 0.75f), 0, 1);   // the cavity's closing disc: its route's Ke
  dp.AwC = AwC; dp.LhC = fmx(0, Bw - AwC); dp.sWC = (c0 * c0) * (3 - 2 * c0); dp.iWC = dp.sWC > 0 ? 1 / (AwC * AwC) : 0;
  const float oA = oL + (Ja * (sh.F - sh.Rf)) * r, axA = (sh.Rf * r) * icd, ayA = sh.Rf * r;
  dp.oA = oA; dp.axA = axA; dp.ayA = ayA; dp.iA = 1 / (axA * axA); dp.jA = 1 / (ayA * ayA);
  dp.Xa = oL + ((((sh.Rf - sh.F) * (Kd * Kd)) / Ja) * r);
  dp.oH = oL + ((0.7f * (Ja * sh.F)) * r);
  const float hx = (0.2f * (Ja * sh.F)) * r, hy = (0.25f * sh.rho) * r, ex2 = hx * hx + 0.25f, ey2 = hy * hy + 0.25f;
  dp.iex2 = 1 / ex2; dp.iey2 = 1 / ey2; dp.hAmp = 0.3f * (sh.q * fmn(1, (2 * (hx * hy)) * rsqrtApprox(ex2 * ey2)));
  dp.tR = fmn(0.45f, (0.18f * sh.rho) * r); dp.qW = sh.q; dp.cavK = 1 - FIZZ_CAVITY_FADE * sh.q; dp.popD = popD; dp.cLight = blickC;
  { const float Wd = clampf(p.fizzDomeWidth, 1, 2); dp.wI = (int8_t)(int)ffloor(Wd); dp.wF = Wd - dp.wI; }
  dp.qO = fmn(1, 2 * sh.q); dp.mFx = fx; dp.tDark = (int16_t)(int)(clampf(p.fizzDomeDark, 0, 1) * 256 + 0.5f);   // (inside the cap: no wider support)
  // the support: every piece's reach (the cavity's AA 1 px, the waterline's and the dome's first-order distance 2 px)
  const float AwM = fmx(Aw, AwC), mk = masked ? 1.0f : 0.0f;   // (today's masked disc: within 1 px of the cavity's)
  const float oMax = fmx(fmx(axC * r + 1 + mk, oL + AwM + 2), oA + axA + 2), oMin = fmn(-axC * r - 1 - mk, oL - AwM - 2);
  const float latR = fmx(fmx(sh.m * r + 1, Bw + 2), ayA + 2);
  const float xa = sd > 0 ? cC + oMin : cC - oMax, xb = sd > 0 ? cC + oMax : cC - oMin;
  b.fx = cC; b.cls = -2; b.qt = (int16_t)mp.nDome++;
  b.ixa = (int16_t)(int)ffloor(xa); b.ixb = (int16_t)(int)fceil(xb);
  const int iyA = (int)ffloor(f.y - latR / m), iyB = (int)fceil(f.y + latR / m);
  b.iyA = (int16_t)(masked && dp.mIyA < iyA ? dp.mIyA : iyA); b.iyB = (int16_t)(masked && dp.mIyB > iyB ? dp.mIyB : iyB);   // (and today's rows)
}
// The dome's outline weight x q (bubble rim colour; a thin film reflects most near grazing: its silhouette is the film's
// strongest feature; sim FIZZ_DOME_OUTLINE).
#define FIZZ_DOME_OUTLINE 0.85f
// The signed distance px of (u, w) to the ellipse u^2 iA + w^2 iB = 1, first order: (n^2 - 1) / |grad n^2|.
static inline float domeDist(float u, float w, float iA, float iB) {
  const float n2 = u * u * iA + w * w * iB, gx = u * iA, gy = w * iB, g2 = gx * gx + gy * gy;
  return g2 > 1e-12f ? (n2 - 1) * 0.5f * rsqrtApprox(g2) : -1e9f;
}
// A band of half-width h at distance c from the pixel's centre: its share of the pixel (box filter).
static inline float domeCover(float c, float h) { return fmx(0, fmn(0.5f, c + h) - fmx(-0.5f, c - h)); }
static inline float domeRecip(float x) { const float q = rsqrtApprox(x); return q * q; }   // 1 / x, x > 0 (no division)
// Today's masked bubble on one row (domeRows: maskRows's row set-up), for the dome's handoff: its mask row m (null: none
// on this row) up to |FIZZ_MQ ix + base| <= xm, the wall's W256, the core's chord [c0, c1], the pinpoint's reach [p0, p1]
// (its pixels and the veiled ones take maskPx's float tint, the rest maskRow's integer one) and its geometry at the
// centre before the mask's rounding mfx (its core and pinpoint; the coverage by the mask's anchor, base).
struct DomeMask { const uint8_t *m; int base, xm, W256, tint256, c0, c1, p0, p1; float mfx, bdy2, bRem, bIn2, rbOut; };
// One row of a floating foam bubble (domeRows; sim step 5's floating block): every piece composed, one write a pixel;
// the row visits the union of its pieces' chords only. d: the cavity's disc (discOf, discRowOf's per-row fields: wallT
// the cavity's, x the surface's transmission and cavK), wallT0 the dry pieces' fade, cRim / cLight this row's colours,
// dm today's masked bubble (null: none; its contribution x (1 - hand), the dome's cavity x hand). A pixel whose dry
// pieces are all under 1e-3: the cavity's write alone, as discRowT. No division, no exact root per pixel (the core by its
// chord, per row). Flash (few bubbles), noinline.
static void __attribute__((noinline)) domeRowT(uint16_t *row, int ixa, int ixb, const DiscRow &d, const DomePlan &dp, float wallT0, float backK, uint16_t cLight, uint16_t cOut,
                                               const DomeMask *dm) {
  const float dy = d.dy, ady = fabsf(dy), Y = dy * dp.syC, Y2 = Y * Y, r = d.r, wallT = d.wallT, qW = dp.qW, hand = dp.hand;
  // the row's reach in o: the cavity's chord (today's masked disc: 1 px more), the waterline's box, the dome's box past Xa
  float lo = 1e30f, hi = -1e30f;
  if (Y2 < d.out2 || dm) { const float w = dp.axC * sqrtApprox(fmx(0, d.out2 - Y2)) + (dm ? 1.01f : 0.01f); lo = -w; hi = w; }
  const float AwM = fmx(dp.Aw, dp.AwC);
  if (ady < dp.Bw + 2) { lo = fmn(lo, dp.oL - AwM - 2); hi = fmx(hi, dp.oL + AwM + 2); }
  if (ady < dp.ayA + 2) { lo = fmn(lo, fmx(dp.oA - dp.axA - 2, dp.Xa - 1)); hi = fmx(hi, dp.oA + dp.axA + 2); }
  if (!(lo <= hi)) return;
  { const float xl = dp.sd > 0 ? d.fx + lo : d.fx - hi, xh = dp.sd > 0 ? d.fx + hi : d.fx - lo;   // o = sd (ix + 0.5 - fx)
    const int a = (int)ffloor(xl - 0.5f), b = (int)fceil(xh - 0.5f);
    if (a > ixa) ixa = a; if (b < ixb) ixb = b; }
  const int x0 = d.mirror ? d.L - 1 - d.xsI : d.xsI, step = d.mirror ? -1 : 1;
  { const int plo = d.mirror ? x0 - (PANEL_W - 1) : -x0, phi = d.mirror ? x0 : PANEL_W - 1 - x0;
    if (plo > ixa) ixa = plo; if (phi < ixb) ixb = phi; }
  const float bdy = d.blick ? Y - d.bY : 0, hR = dp.tR * 0.5f;
  const float dyL = fmx(0, ady - dp.Lh), dyL2 = dyL * dyL, dyC = fmx(0, ady - dp.LhC), dyC2 = dyC * dyC;
  // the core: dc^2 < kc^2 (discRowT's sqrt(dc^2) < kc without the root; per row its cy^2 and kc^2)
  const float cyq = Y - d.offY, cy2 = cyq * cyq, kc2 = d.core ? d.kc * d.kc : -1.0f;
  if (ixa > ixb) return;
  // the outline's band (sim step 5): covD(o) (1 - covD(o + Wd)), covD at o + wI (+ 1) the outward neighbours' on this row:
  // the row runs inward (o falls) and keeps the last two covD (h[0]: o + 1, h[1]: o + 2), started on the pixels past its end
  const int dir = dp.sd > 0 ? -1 : 1, ix0 = dir < 0 ? ixb : ixa, nPx = ixb - ixa;
  float h[2] = {0, 0};
  for (int k = dp.wI + (dp.wF > 0 ? 1 : 0); k >= 1; k--) {   // (the same expressions as covD below)
    const float o = dp.sd * ((ix0 - dir * k) + 0.5f - d.fx), u = o - dp.oL;
    float cW = domeCover(sqrtApprox(u * u + dyL2), dp.Aw);
    if (dp.sW > 0) cW += (clampf(0.5f - domeDist(u, dy, dp.iW, dp.jW), 0, 1) - cW) * dp.sW;
    h[k - 1] = fmx(clampf(0.5f - domeDist(o - dp.oA, dy, dp.iA, dp.jA), 0, 1) * clampf(o - dp.Xa + 0.5f, 0, 1), cW);
  }
  for (int n = 0, ix = ix0; n <= nPx; n++, ix += dir) {
    const float xr = ix + 0.5f - d.fx, o = dp.sd * xr, dx = xr * dp.sxC, d2 = dx * dx + Y2;
    // the waterline: its disc and its ring's stroke (the capsule's below a px of minor semi-axis); the cavity's own disc
    const float u = o - dp.oL, dS = sqrtApprox(u * u + dyL2);
    float covW = domeCover(dS, dp.Aw), sR = domeCover(dS, hR);
    if (dp.sW > 0) { const float dW = domeDist(u, dy, dp.iW, dp.jW); covW += (clampf(0.5f - dW, 0, 1) - covW) * dp.sW; sR += (domeCover(dW, hR) - sR) * dp.sW; }
    float covWC = domeCover(sqrtApprox(u * u + dyC2), dp.AwC);
    if (dp.sWC > 0) covWC += (clampf(0.5f - domeDist(u, dy, dp.iWC, dp.jW), 0, 1) - covWC) * dp.sWC;
    const float covE = d2 >= d.out2 ? 0.0f : d2 <= d.in2 ? 1.0f : clampf(r + 0.5f - sqrtApprox(d2), 0, 1);
    float cov = fmx(covE * (1 - dp.kW * (1 - clampf(dp.Xc - o + 0.5f, 0, 1))), covWC * dp.kW) * wallT, a1 = 0; uint16_t c1 = 0;   // (the clip and the disc fade in with the waterline)
    const uint16_t cD = d.tintA > 0 ? min565(__builtin_bswap16(row[x0 + step * ix]), d.cWet) : 0;   // the cores' tint target min(X, D_wet)
    const bool veiled = ix >= d.veilLo || ix < d.veilHi;
    if (cov > 0) {   // the cavity: as discRowT
      if (veiled) cov = bandVeil(ix, d.v, cov);
      float g = 0;
      if (d.blick) { const float bdx = dx - d.bX, db2 = bdx * bdx + bdy * bdy; if (db2 < d.bOut2) g = d.blickK * (db2 <= d.bIn2 ? 1.0f : clampf(d.rbOut - sqrtApprox(db2), 0, 1)); }
      const float cxq = dx - d.offX;
      if (cxq * cxq + cy2 < kc2) {
        if (g > 0) { const float w = g + d.tintA * (1 - g); c1 = d.tintA > 0 ? blend565(cD, d.cBlick, g * domeRecip(w)) : d.cBlick; a1 = cov * w; }
        else if (d.tintA > 0) { c1 = cD; a1 = cov * d.tintA; }
      } else { c1 = g > 0 ? blend565(d.cRim, d.cBlick, g) : d.cRim; a1 = cov; }
    }
    if (dm) {   // today's masked bubble (maskRow / maskPx), handed over: (1 - hand) of it, hand of the dome's cavity
      float am = 0; uint16_t cm = 0;
      int v = FIZZ_MQ * ix + dm->base; v = v < 0 ? -v : v;
      const int t8 = dm->m && v <= dm->xm ? dm->m[v] : 0, T0 = t8 ? maskT(t8, dm->W256) : 0;
      if (T0 > 0) {
        float cv = T0 * (1.0f / 256);
        if (veiled) cv = bandVeil(ix, d.v, cv);
        if (cv > 0) {
          float g = 0;
          if (dm->bRem > 0) { const float bdx = ix + 0.5f - dm->mfx - d.bX, bdx2 = bdx * bdx;
            if (bdx2 < dm->bRem) { const float db2 = bdx2 + dm->bdy2; g = d.blickK * (db2 <= dm->bIn2 ? 1.0f : clampf(dm->rbOut - sqrtApprox(db2), 0, 1)); } }
          if (ix >= dm->c0 && ix <= dm->c1) {
            if (g > 0) { const float w = g + d.tintA * (1 - g); cm = d.tintA > 0 ? blend565(cD, d.cBlick, g * domeRecip(w)) : d.cBlick; am = cv * w; }
            else if (d.tintA > 0) { cm = cD; am = veiled || (ix >= dm->p0 && ix <= dm->p1) ? cv * d.tintA : ((T0 * dm->tint256 + 128) >> 8) * (1.0f / 256); }
          } else { cm = g > 0 ? blend565(d.cRim, d.cBlick, g) : d.cRim; am = cv; }
        }
      }
      const float aD = a1 * hand, aM = am * (1 - hand), aS = aM + aD;
      c1 = aD > 0 && aM > 0 ? blend565(cm, c1, aD * domeRecip(aS)) : aD > 0 ? c1 : cm; a1 = aS;
    }
    // the dome (its outline, film, highlight) and the waterline ring, through dry air
    const float dA = domeDist(o - dp.oA, dy, dp.iA, dp.jA), clipA = clampf(o - dp.Xa + 0.5f, 0, 1), inA = clampf(0.5f - dA, 0, 1);
    const float covD = fmx(inA * clipA, covW);
    const float cW1 = h[dp.wI - 1], cWo = dp.wF > 0 ? cW1 + (h[dp.wI] - cW1) * dp.wF : cW1;   // covD at o + Wd
    h[1] = h[0]; h[0] = covD;
    const float aO = FIZZ_DOME_OUTLINE * dp.qO * covD * (1 - cWo) * wallT0;
    const float uh = o - dp.oH, nh = uh * uh * dp.iex2 + dy * dy * dp.iey2;
    const float aF = 0.025f * qW * covD * wallT0, aH = dp.hAmp * fmx(0, 1 - nh) * covD * wallT0;
    // the waterline ring: dark over a light back as the lid's rim (backK): its aR backK joins the outline's weight
    // (its dark a wet reflection: toward D_wet, its own layer over the cap's outline; sim)
    const float aR0 = qW * (0.35f + 0.35f * clampf(0.5f - u, 0, 1)) * sR * wallT0, aR = aR0 * (1 - backK), aW = aR0 * backK;
    const float aL = 1 - (1 - aF) * (1 - aH) * (1 - aR);
    uint16_t *const px = row + (x0 + step * ix);
    if (!(aO >= 1e-3f) && !(aL >= 1e-3f) && !(aW >= 1e-3f)) { if (a1 > 0) rowPxa(px, 0, c1, a1); continue; }   // the cavity alone: discRowT's write
    const float kD = 1 - aW, wL = aL * (1 - aO) * kD, wC = a1 * (1 - aO) * (1 - aL) * kD, wO = aO * kD, A = wC + wO + wL + aW;   // the dark over the light
    uint16_t cX = wO > 0 ? (wC > 0 ? blend565(c1, cOut, wO * domeRecip(wC + wO)) : cOut) : c1;
    if (aW > 0) cX = wC + wO > 0 ? blend565(cX, d.cWet, aW * domeRecip(wC + wO + aW)) : d.cWet;
    rowPxa(px, 0, wL > 0 ? blend565(cX, cLight, wL * domeRecip(A)) : cX, A);
  }
}
// The floating foam's gap in the front contact line (planFizz, after the bubbles are planned; sim fizzRimGap32): per row
// 0..1, the max over the time edge's domes of q x their pop fade x their waterline's closeness to the front line, 1 -
// smoothstep(clamp((L - Aw) - S, 0, 1)) (L the waterline's centre, Aw the dry ring's axial semi-axis, S the front line
// on its row: 1 while the ring reaches S, 0 a px behind it) x the rows' coverage clamp(rho r + 0.5 - |dy|, 0, 1).
static void __attribute__((noinline)) fizzRimGap(FizzLook &fl, const MarkPlan &mp, int H, const float *S) {
  bool any = false;
#ifdef FIZZ_RIM_GAP_OFF   // test_compare_device's control: the rim drawn whole
  fl.rimGapAny = false; return;
#endif
  for (int i = 0; i < mp.nBub; i++) {
    const BubblePlan &b = mp.bub[i];
    if (b.cls != -2) continue;
    const DomePlan &dp = mp.dome[b.qt];
    if (!(dp.sd > 0)) continue;
    const int fy = (int)clampf(jround(b.y), 0, H - 1);
    const float L = b.fx + dp.oL, c0 = clampf((L - dp.Aw) - S[fy], 0, 1), w = ((1 - (c0 * c0) * (3 - 2 * c0)) * dp.qW) * dp.popD;
    if (!(w > 0)) continue;
    const float m = b.m, Bw = dp.Bw;
    const int a = (int)fmx(0, ffloor(b.y - (Bw + 1) / m)), e = (int)fmn(H - 1, fceil(b.y + (Bw + 1) / m));
    for (int iy = a; iy <= e; iy++) {
      const float k = w * clampf((Bw + 0.5f) - fabsf((iy + 0.5f - b.y) * m), 0, 1);
      if (k > 0) { if (!any) { for (int j = 0; j < H; j++) fl.rimGap[j] = 0; any = true; } if (k > fl.rimGap[iy]) fl.rimGap[iy] = k; }
    }
  }
  fl.rimGapAny = any;
}
// Step 5, one bubble (drawTube): its disc setup (planBubble, once a frame), then its rows (bubbleRows, discRow; step 9:
// band by band). Out of drawTube (noinline, in IRAM on the LCD): inside it the setup spilled and its code competed for
// the instruction cache with the other core's render.
FIZZ_IRAM float __attribute__((noinline)) Tube::planBubble(const Fizz &f, const Params &p, const FizzFrame &ff, BubblePlan &b, const FizzBody *bd) {
  const float *mag = ff.mag; const float yHi = ff.yHi, invHalfH = ff.invHalfH, lxSign = ff.lxSign;
  const float lxS = -0.7f;   // light from screen-left (a constant, as it was in drawTube: lxS * lxS folds)
  const FizzLook &fl = *look;
  FZ_T0(fb0);
  int fy = (int)clampf(jround(f.y), 0, H - 1);
  // Centres stay inside this frame's surfaces (the stepper ran on an older one, so a receding surface pushes
  // them back here): whatever touches a surface floats at most half out of it, like the foam.
  // Vertical (bd: its body; tilted-fizz point 5): its own endpoint targets instead, the whole drawn disc against this
  // frame's profiles (fizzEndClampX; k per edge from its body and this frame's bands).
  // Its continuous depth zc, 0 on the front glass .. 1 on the back (the body's (a - z) / 2a; else the level's f.z).
  float fx, kR = 0, kL = 0, zc = f.z, tgt = NAN, cap = NAN;
  if (bd) {
    fx = fizzEndClampX(*this, p, f, *bd, mag, kR, kL, fl.flOn && f.life != 0 ? (f.life > 0 ? 1 : -1) : 0, &tgt, &cap);   // a parked bubble's target: floating foam
    const float a0 = boreR(p) - fizzR(p, f.v);
    if (a0 > 0) zc = clampf((a0 - bd->z) / (2 * a0), 0, 1);   // a division per bubble
  } else fx = fmx(-foamFront(fizzSurfL, H, f.y, -1), fmn(foamFront(fizzSurf, H, f.y, 1), f.x));
  // A parked bubble in its last FOAM_POP_T s pops: swells and fades out, breaking the surface (no size class then).
  // Vertical (tilted-fizz point 8): no swell, a smoothstep fade a, and toward the composed band where the band covers
  // it (bandVeil: x [1 - C_B (1 - a)]), the veil's front exemption k a (fizzVeilK). See sim. Point 7: every vertical
  // bubble's veil opacity x (1 - k), popping or not; the pinpoint fades toward the back by its continuous depth zc.
  const float pop = f.life != 0 && fabsf(f.life) < FOAM_POP_T ? fabsf(f.life) / FOAM_POP_T : 1;
  const bool vPop = p.vertical && pop < 1;
  const float popA = vPop ? pop * pop * (3 - 2 * pop) : 1;
  const int cls = fizzClass(f.v), lvl = fizzLevel(f.z);
  const FizzClass &c = fl.k[cls];
  const float r = pop < 1 ? (vPop ? fizzR(p, f.v) : fizzR(p, f.v) * (1 + 0.6f * (1 - pop))) : c.r;
  const float m = fizzMag(mag, H, f.y, r), ry = r / m, off = pop < 1 ? fmn(r * p.fizzShadeOff, r - 1) : c.off;   // core shift, centre kept in the disc (sim)
  // Desk view (docs/fizz-meniscus/model.md; sim step 5): the share sF of the drawn disc above its row's front line is its
  // image through the surface: squashed along the tube toward lfSq about r / 2 above the drawn centre, its contrast
  // x (1 - sF R). Such a bubble is drawn analytically (its qt: the squash x 16384); sF 0: as before.
  float sF = 0; int sqQ = 16384;
  if (bd && lid.on && fx > fizzSurf[fy] - r) {
    sF = fizzLidF(fx, fizzSurf[fy], r);
    if (sF > 0) sqQ = fizzLidSqQ(fl.lfSq, sF);
  }
  // Light direction in unsquashed disc space (liquid frame): x fixed toward screen-left, y toward the highlight row.
  const float ly = clampf((yHi - f.y) * invHalfH, -1, 1), nrm = rsqrtApprox(lxS * lxS + ly * ly);   // sim: exact 1/sqrt; <= 2.1e-7 rel.
  const float dirX = lxSign * lxS * nrm, dirY = ly * nrm;
  b.fx = fx; b.r = r; b.offX = -dirX * off; b.offY = -dirY * off;   // dark core shifted away from the light
  // Specular pinpoint on the lit side (r >= 2.5, fizzBlick > 0), depth-tinted (sim cBlickD); vertical: its weight
  // fizzBlick (1 - zc)^2, none on the back glass (sim blickK).
  b.blickK = p.vertical ? p.fizzBlick * ((1 - zc) * (1 - zc)) : p.fizzBlick;
  b.blick = (pop < 1 ? r >= 2.5f && p.fizzBlick > 0 : c.blick) && b.blickK > 0;
  if (b.blick) { const float bk = pop < 1 ? 0.4f * (r - 1) : c.bk; b.bX = dirX * bk; b.bY = dirY * bk; b.cBlick = fl.cBlick[lvl][fy]; }
  else { b.bX = b.bY = 0; b.cBlick = 0; }
  b.tintA = fl.tintA[lvl];   // sim tintA
  b.cls = (int8_t)(pop < 1 || sF > 0 ? -1 : cls); b.lvl = (uint8_t)lvl;
  if (b.cls >= 0 && fl.masks) {   // by its mask: x rounded to the mask's steps
    const int qt = (int)ffloor(fx * FIZZ_MQ + 0.5f);
    b.qt = (int16_t)qt; b.fx = qt * (1.0f / FIZZ_MQ);
  } else {
    b.qt = (int16_t)sqQ;   // analytic: the squash (discOf)
    if (sF > 0) b.fx = fx + ((1 - sqQ * (1.0f / 16384)) * r) * 0.5f;   // about r / 2 above the drawn centre (sim fxD)
  }
  b.ixa = (int16_t)(int)ffloor(b.fx - r - 1); b.ixb = (int16_t)(int)fceil(b.fx + r);
  b.iyA = (int16_t)(int)ffloor(f.y - ry - 1); b.iyB = (int16_t)(int)fceil(f.y + ry);
  b.y = f.y; b.m = m; b.pop = vPop ? popA : pop;
  if (sF > 0) b.pop = b.pop * (1 - sF * fl.lfRefl);   // the surface's transmission (sim popW)
  if (bd && fl.flOn && f.life != 0 && tgt == tgt) planDome(fl, f, b, *plan, fx, tgt, cap, r, m, sF, sqQ, vPop ? popA : pop, ff.blickC, lid.on, p);   // floating foam
  b.vPop = vPop; b.kV = p.vertical ? fizzVeilK(f, kR, kL, fx, fizzSurf[fy], fizzSurfL[fy]) * popA : 0;
#ifdef FIZZ_PROF
  fizzProf[FZ_BUBBLES]++; FZ_ADD(fizzProf, FZ_CYC_SETUP, fb0);
#endif
  return fx;   // its centre before the mask's rounding (fizzPhys: planFizz -> planBubbleLit)
}
// fizzPhys > 0 (planFizz, after planBubble; fx its centre before the mask rounded b.fx): the bubble's own light (fizz_light.h fizzLit) at its place in
// the bore (vertical: its body; else its row and depth level), blended with the explicit values by fizzPhys (sim step 5):
// the ring's mix weight K, one of FIZZ_LIGHTS levels (b.lvl, planFizz's light levels), toward the lit rim; the core's shift
// along the ring's thick side, at most FIZZ_RING_KEEP; the pinpoint where the bubble mirrors the key, its weight by the
// key's path in and the view path out (white, blickC: the weight carries the depth); the tint by the view path, gone in
// foam at an open surface. The explicit side is the old per-bubble look: depthK from the level's z, the offsets and the
// pinpoint's place (also when the old pinpoint was off) by planBubble's expressions. Plain flash (not FIZZ_IRAM), called
// from planFizz (flash): the phys 0 path in IRAM pays planBubble's return value only. fp-contract off: fizzLit keeps the
// sim's roundings (a fused multiply-add rounds once; tools/check_fizz_light.py holds the kernel to the sim bit for bit).
FIZZ_IRAM void __attribute__((noinline, optimize("fp-contract=off"))) Tube::planBubbleLit(const Fizz &f, const Params &p, const FizzFrame &ff, BubblePlan &b, const FizzBody *bd, float fx, int slot) {
  const FizzLook &fl = *look; const FizzLight &lit = fl.lit; const float phys = fl.phys;
  const float lxS = -0.7f;
  const int fy = (int)clampf(jround(f.y), 0, H - 1);
  const float pop = f.life != 0 && fabsf(f.life) < FOAM_POP_T ? fabsf(f.life) / FOAM_POP_T : 1;
  const FizzClass &c = fl.k[fizzClass(f.v)];
  const float r = b.r;   // fx: the drawn centre before the mask's rounding (b.fx)
  const float off = pop < 1 ? fmn(r * p.fizzShadeOff, r - 1) : c.off;
  const float ly = clampf((ff.yHi - f.y) * ff.invHalfH, -1, 1), nrm = rsqrtApprox(lxS * lxS + ly * ly);
  const float dirX = ff.lxSign * lxS * nrm, dirY = ly * nrm;
  const float bk = pop < 1 ? 0.4f * (r - 1) : c.bk;
  const float depthK = 1 - p.fizzDepth * f.z * (1 - p.liquidTransparency), tint0 = p.bubbleDark * depthK;   // the explicit look's (sim depthK, tintA)
  // its light: this slot's turn (one frame in FIZZ_LIT_EVERY), or its memo is older than that or from another place
  FizzLitMemo &mm = fl.litMemo[slot];
  const uint32_t age = fl.litFrame - mm.frame;
  const float my = bd ? bd->y : f.y, mz = bd ? bd->z : f.z * (2 * lit.R);   // its place across the bore and in depth, px
  const float dx = fx - mm.x, dy = my - mm.y, dz = mz - mm.z;
  // (a NaN place fails every <= below: retaken every frame)
  const bool here = dx <= FIZZ_LIT_JUMP && dx >= -FIZZ_LIT_JUMP && dy <= FIZZ_LIT_SIDE && dy >= -FIZZ_LIT_SIDE && dz <= FIZZ_LIT_SIDE && dz >= -FIZZ_LIT_SIDE;
  if (mm.frame == 0 || age >= FIZZ_LIT_EVERY || ((fl.litFrame + (uint32_t)slot) & (FIZZ_LIT_EVERY - 1)) == 0 || !here || !(mm.r == r)) {
    float yb, zb;
    if (bd) { yb = bd->y; zb = bd->z; }
    else {
      const float a = fmx(0, lit.R - r); yb = clampf(f.y - (H - 1) * 0.5f, -a, a);
      const float zm = sqrtExact(fmx(0, a * a - yb * yb)); zb = clampf(a * (1 - 2 * f.z), -zm, zm);
    }
    fizzLit(lit, fx, yb, zb, r, fizzSurf[fy], fizzSurfL[fy], fzLid ? strokeR[fy] : 0.0f, mm.o);
    mm.x = fx; mm.y = my; mm.z = mz; mm.r = r; mm.frame = fl.litFrame;
  }
  const FizzLit &o = mm.o;
  const float K = depthK + (o.K - depthK) * phys;
  const int lvl = (int)(K * (FIZZ_LIGHTS - 1) + 0.5f);
  b.lvl = (uint8_t)(lvl < 0 ? 0 : lvl > FIZZ_LIGHTS - 1 ? FIZZ_LIGHTS - 1 : lvl);   // (K in [0, 1]: a guard)
  const float offP = fmn(off, FIZZ_RING_KEEP);   // the ring thins, never opens
  // the surface image (its share sF, planBubble's): the overhead key cannot reach its ring through the surface (total
  // reflection there): no lit side; its pinpoint at hz r toward the back line, weight wb x the view path's (sim step 5)
  float lcx = o.cx, lcy = o.cy, lhx = r * lit.hx, lhy = r * lit.hy, lwl = o.wl;
  if (bd && lid.on && fx > fizzSurf[fy] - r) {
    const float sF = fizzLidF(fx, fizzSurf[fy], r);
    if (sF > 0) {
      const float k1 = 1 - sF;
      lcx = lcx * k1; lcy = lcy * k1;
      lhx = lhx + ((r * fl.lfHz) - lhx) * sF; lhy = lhy - lhy * sF;
      lwl = lwl + ((fl.lfWb * o.tv) - lwl) * sF;
    }
  }
  b.offX = b.offX + ((-offP * lcx) - b.offX) * phys; b.offY = b.offY + ((-offP * lcy) - b.offY) * phys;
  const float bX0 = dirX * bk, bY0 = dirY * bk;
  const float bk0 = b.blickK * depthK;
  b.blickK = bk0 + (p.fizzBlick * lwl - bk0) * phys;
  b.tintA = tint0 + ((p.bubbleDark * o.tv) * o.sk - tint0) * phys;
  b.blick = (pop < 1 ? r >= 2.5f && p.fizzBlick > 0 : c.blick) && b.blickK > 0;
  if (b.blick) { b.bX = bX0 + (lhx - bX0) * phys; b.bY = bY0 + (lhy - bY0) * phys; b.cBlick = ff.blickC; }
  else { b.bX = b.bY = 0; b.cBlick = 0; }
}
// A planned bubble's rows in [r0, r1): its DiscRow on the stack, the disc set-up derived from the plan as planBubble
// derived it before (the same expressions, so the same values), then each row's fields.
// A planned bubble's disc set-up, every DiscRow field but the per-row ones: the size class's, or (popping) derived from
// its own radius as planBubble derived it before (the same expressions, so the same values).
void Tube::discOf(const BubblePlan &b, DiscRow &d) const {
  d.fx = b.fx; d.offX = b.offX; d.offY = b.offY;
  d.sq = 1; d.sx = 1;   // an analytic bubble's qt: its squash x 16384 (planBubble; 16384 none)
  if (b.cls == -1 && b.qt != 16384) { d.sq = b.qt * (1.0f / 16384); d.sx = 1 / d.sq; }   // (cls -2: its DomePlan's)
  d.blick = b.blick;
  if (b.cls >= 0) {
    const FizzClass &c = look->k[b.cls];
    d.r = c.r; d.kc = c.kc; d.in2 = c.in2; d.out2 = c.out2; d.core = c.core; d.core2Lo = c.core2Lo; d.core2Hi = c.core2Hi;
    d.rbOut = c.rbOut; d.bIn2 = c.bIn2; d.bOut2 = c.bOut2;
  } else {
    const float r = b.r, rIn = r - 0.5f, rOut = r + 0.5f, kc = r - 1;   // ring 1 px at its thinnest; the offset only shifts the core
    const float rb = fmx(0.6f, r * 0.25f), rbIn = rb - 0.5f;
    d.r = r; d.kc = kc;
    d.in2 = rIn >= 1 ? rIn * rIn * (1 - 1e-4f) : -1; d.out2 = rOut * rOut * (1 + 1e-4f);
    d.core = r >= 1.5f && kc > 0; d.core2Lo = kc * kc * (1 - 1e-4f); d.core2Hi = kc * kc * (1 + 1e-4f);
    d.rbOut = rb + 0.5f; d.bIn2 = rbIn * rbIn * (1 - 1e-4f); d.bOut2 = d.rbOut * d.rbOut * (1 + 1e-4f);
  }
  if (b.blick) { d.blickK = b.blickK; d.bX = b.bX; d.bY = b.bY; } else { d.blickK = d.bX = d.bY = d.rbOut = d.bIn2 = d.bOut2 = 0; }
  d.cBlick = b.cBlick;
  d.v.popA = b.vPop ? b.pop : 1; d.v.kV = b.kV;
  d.mirror = fzMir; d.xsI = fzXsI; d.L = fzL; d.tintA = b.tintA;
#ifdef FIZZ_PROF
  d.prof = const_cast<uint32_t *>(fizzProf);
#endif
}
// One row of a planned bubble, analytic (discRowT): its DiscRow d with this row's fields filled in.
inline void Tube::discRowOf(const BubblePlan &b, DiscRow &d, int iy, float wallT, float dy) {
  d.wallT = wallT; d.dy = dy;
  // Past the profile a bubble is seen through the concave band's front-glass wedge, thickest at the
  // profile and gone at the band's outer rim.
  veilRow(d.v, iy);
  d.veilLo = look->veilLo[iy]; d.veilHi = look->veilHi[iy];
  if (b.vPop && b.pop < 1) {   // a vertical pop fades over the band's whole footprint, hw into the body too (bandVeil)
    if (d.v.bR > 0) { const int lo = (int)ffloor(d.v.pR - d.v.hw); if (lo < d.veilLo) d.veilLo = lo; }
    if (d.v.bL > 0) { const int hi = (int)fceil(d.v.pL + d.v.hw); if (hi > d.veilHi) d.veilHi = hi; }
  }
  d.cRim = look->cRim[b.lvl][iy]; d.cWet = look->cWet[iy];
  d.cBlick = shF ? shade565(b.cBlick, shF[iy]) : b.cBlick;   // the centre row's pinpoint in this row's edge shade
  TCLIP(FB + iy * PANEL_W, PANEL_W);
  discRow(FB + iy * PANEL_W, b.ixa, b.ixb, d);
}
// The surface band over bubble row iy (BandVeil), all but the bubble's own popA / kV.
inline void Tube::veilRow(BandVeil &v, int iy) const {
  v.sR = fizzSurf[iy]; v.sL = fizzSurfL[iy]; v.bR = strokeR[iy]; v.bL = strokeL[iy];   // stroke widths: 0 where no band is drawn
  v.veilA = fzVeilA; v.pullR = fzPullR; v.pullL = fzPullL;
  v.pR = v.sR + fzBandDx; v.pL = v.sL + fzBandDx; v.hw = fzBandHw;
  v.bkR = bandBlick[0][iy]; v.bkL = bandBlick[1][iy]; v.rmR = bandRim[0][iy]; v.rmL = bandRim[1][iy];
  v.lidR = fzLid ? lidLaw : nullptr; v.iyR = iy; v.lbR = fzLid ? bandFill[0][iy] * fmn(1, v.bR / 2) * fzLidRimB : 0;
  v.ivR = v.bR > 0 && (v.lidR || v.bkR > 0 || v.rmR > 0) ? 1 / (v.bR + v.hw) : 0;   // a division per veiled bubble row, not per pixel
  v.ivL = v.bL > 0 && (v.bkL > 0 || v.rmL > 0) ? 1 / (v.bL + v.hw) : 0;
}
// A planned bubble's rows in [r0, r1). A size class's (masks built) by its mask: the coverage by index, the core and the
// pinpoint by their chords on each row, analytic (discRowT) on a row a surface band veils; a popping one analytic.
FIZZ_IRAM void __attribute__((noinline)) Tube::bubbleRows(const BubblePlan &b, int r0, int r1) {
  FZ_T0(fp0);
  const int iy0 = b.iyA > r0 ? b.iyA : r0, iy1 = b.iyB < r1 - 1 ? b.iyB : r1 - 1;
  DiscRow d;
  if (b.cls == -2) { domeRows(b, r0, r1); return; }   // floating foam (planDome)
  if (b.cls >= 0 && look->masks) { maskRows(b, iy0, iy1); return; }
  {
    discOf(b, d);
    FZ_ADD(fizzProf, FZ_CYC_SETUP, fp0);
    for (int iy = iy0; iy <= iy1; iy++) {
      if (iy < 0 || iy >= H) continue;
      const float wallT = pal.dryT[iy] / 256.0f * b.pop;   // bubbles live in the bore: invisible where the ray only sees the wall band
      if (wallT <= 0) continue;
      const float dy = (iy + 0.5f - b.y) * b.m;
      if (dy * dy >= d.out2) continue;     // the disc misses this row (discRowT would return at once)
      FZ_T0(fr1);
      discRowOf(b, d, iy, wallT, dy);
      FZ_ADD(fizzProf, FZ_CYC_DISC, fr1);
#ifdef FIZZ_PROF
      fizzProf[FZ_ROWS]++;
#endif
    }
  }
}
// A floating foam bubble's rows in [r0, r1) (b.cls -2: its DomePlan): the round disc's DiscRow (discOf) for the cavity,
// each row's veil and colours (discRowOf's), then domeRowT.
void Tube::domeRows(const BubblePlan &b, int r0, int r1) {
  const DomePlan &dp = plan->dome[b.qt];
  const int iy0 = b.iyA > r0 ? b.iyA : r0, iy1 = b.iyB < r1 - 1 ? b.iyB : r1 - 1;
  DiscRow d; discOf(b, d);
  for (int iy = iy0; iy <= iy1; iy++) {
    if (iy < 0 || iy >= H) continue;
    const float dry = pal.dryT[iy] / 256.0f, wallT0 = dry * dp.popD;
    if (wallT0 <= 0) continue;
    d.wallT = dry * b.pop * dp.cavK; d.dy = (iy + 0.5f - b.y) * b.m;
    veilRow(d.v, iy);
    d.veilLo = look->veilLo[iy]; d.veilHi = look->veilHi[iy];
    if (b.vPop && b.pop < 1) {   // as discRowOf
      if (d.v.bR > 0) { const int lo = (int)ffloor(d.v.pR - d.v.hw); if (lo < d.veilLo) d.veilLo = lo; }
      if (d.v.bL > 0) { const int hi = (int)fceil(d.v.pL + d.v.hw); if (hi > d.veilHi) d.veilHi = hi; }
    }
    d.cRim = look->cRim[b.lvl][iy]; d.cWet = look->cWet[iy];
    d.cBlick = shF ? shade565(b.cBlick, shF[iy]) : b.cBlick;
    DomeMask dm, *dmp = nullptr;
    if (dp.mCls >= 0 && dp.hand < 1 && iy >= dp.mIyA && iy <= dp.mIyB) {   // today's masked bubble on this row (maskRows's set-up), for the handoff
      const FizzClass &c = look->k[dp.mCls];
      const uint8_t *const mk = look->mask + c.maskOff, *const wide = mk + c.dyl * c.xw;
      const float dyr = d.dy;
      const int dq = (int)(fabsf(dyr) * FIZZ_MDY + 0.5f), xm = dq < c.dyl ? wide[dq] : 255;
      dm.m = xm != 255 ? mk + dq * c.xw : nullptr; dm.xm = xm; dm.base = FIZZ_MQ / 2 - dp.mq; dm.mfx = dp.mFx;
      dm.W256 = pal.dryT[iy]; dm.tint256 = (int)(b.tintA * 256 + 0.5f); dm.bIn2 = c.bIn2; dm.rbOut = c.rbOut;
      dm.c0 = 1; dm.c1 = 0;
      if (c.core) { const float cy = dyr - b.offY, rem = c.kc * c.kc - cy * cy;
        if (rem > 0) { const float hw = sqrtApprox(rem), cxc = dm.mfx + b.offX - 0.5f; dm.c0 = (int)ffloor(cxc - hw) + 1; dm.c1 = (int)fceil(cxc + hw) - 1; } }
      dm.p0 = 1; dm.p1 = 0; dm.bdy2 = 0; dm.bRem = 0;
      if (b.blick) { const float bdy = dyr - b.bY; dm.bdy2 = bdy * bdy; dm.bRem = c.bOut2 - dm.bdy2;
        if (dm.bRem > 0) { const float bw = sqrtApprox(dm.bRem) + 0.01f; dm.p0 = (int)ffloor(dm.mfx + b.bX - bw - 0.5f); dm.p1 = (int)fceil(dm.mfx + b.bX + bw - 0.5f); }
        else dm.bRem = 0; }
      dmp = &dm;
    }
    TCLIP(FB + iy * PANEL_W, PANEL_W);
    domeRowT(FB + iy * PANEL_W, b.ixa, b.ixb, d, dp, wallT0, palCache->bandBackK[iy], shF ? shade565(dp.cLight, shF[iy]) : dp.cLight,
             dp.tDark > 0 ? blend565T(d.cRim, look->cAir[iy], dp.tDark) : d.cRim, dmp);   // the outline's colour: toward D_air by fizzDomeDark
  }
}
static inline int ifloor(float x) { const int i = (int)x; return i - (x < i); }   // floor for |x| < 2^31
static inline int iceil(float x) { const int i = (int)x; return i + (x > i); }
// A size-class bubble's rows [iy0, iy1] by its mask (masks built): the coverage by index, the core and the pinpoint
// by their chords on each row; a row a surface band veils analytic (discRowT). Out of bubbleRows so that its few live
// values stay in registers.
FIZZ_IRAM void __attribute__((noinline)) Tube::maskRows(const BubblePlan &b, int iy0, int iy1) {
  FZ_T0(fp0);
  const FizzClass &c = look->k[b.cls];
  const uint8_t *const mk = look->mask + c.maskOff, *const wide = mk + c.dyl * c.xw;
  const int xw = c.dyl > 0 ? c.xw : 0, dyl = c.dyl, qt = b.qt;   // the bubble's x = qt / FIZZ_MQ (planBubble)
  MaskRowK k; k.base = FIZZ_MQ / 2 - qt;
  k.tint256 = (int)(b.tintA * 256 + 0.5f); k.x0 = fzMir ? fzL - 1 - fzXsI : fzXsI; k.step = fzMir ? -1 : 1;
  const int pLo = fzMir ? k.x0 - (PANEL_W - 1) : -k.x0, pHi = fzMir ? k.x0 : PANEL_W - 1 - k.x0;   // the tube columns on the panel
  const uint16_t *const cRim = look->cRim[b.lvl];
  const int16_t *const vLo = look->veilLo, *const vHi = look->veilHi;
  const float cxc = b.fx + b.offX - 0.5f, kc2 = c.kc * c.kc, m = b.m, offY = b.offY;   // the core's centre column, its radius squared
  const bool core = c.core, blick = b.blick;
  if (iy0 < 0) iy0 = 0; if (iy1 > H - 1) iy1 = H - 1;
  FZ_ADD(fizzProf, FZ_CYC_SETUP, fp0);
  for (int iy = iy0; iy <= iy1; iy++) {
    FZ_T0(fr0);
    const float dy = (iy + 0.5f - b.y) * m;   // per row, not stepped: the tiled bands start anywhere
    const int W = pal.dryT[iy];   // the wall's transmission x 256 (bubbles live in the bore)
    if (W <= 0) continue;
    const int dq = (int)(fabsf(dy) * FIZZ_MDY + 0.5f);
    if (dq >= dyl) continue;
    const int xm = wide[dq];
    if (xm == 255) continue;   // nothing covered on this row
    // the columns with |FIZZ_MQ ix + base| <= xm
    int a = (qt - FIZZ_MQ / 2 - xm + FIZZ_MQ - 1) >> 2, e = (qt - FIZZ_MQ / 2 + xm) >> 2;
    static_assert(FIZZ_MQ == 4, "the shifts divide by FIZZ_MQ");
    if (a < pLo) a = pLo; if (e > pHi) e = pHi;
    if (a > e) continue;   // nothing covered (or off the panel)
#ifdef FIZZ_PROF
    fizzProf[FZ_ROWS]++;
#endif
    uint16_t *const row = FB + iy * PANEL_W;
    TCLIP(row, PANEL_W);
    k.m = mk + dq * xw; k.W256 = W; k.rim = rimLanes(cRim[iy]); k.wet = look->cWet[iy];
    k.c0 = 1; k.c1 = 0;
    if (core) { const float cy = dy - offY, rem = kc2 - cy * cy; if (rem > 0) { const float hw = sqrtApprox(rem); k.c0 = ifloor(cxc - hw) + 1; k.c1 = iceil(cxc + hw) - 1; } }
    // Unveiled columns [lo, hi] (a surface band veils ix >= veilLo and ix < veilHi), the pinpoint's reach [p0, p1]
    // within them: maskRow; everything else maskPx.
    const int veilLo = vLo[iy], veilHi = vHi[iy];
    const int lo = a > veilHi ? a : veilHi, hi = e < veilLo - 1 ? e : veilLo - 1;
    int p0 = 1, p1 = 0; float bdy2 = 0, bRem = 0;
    if (blick) {
      const float bdy = dy - b.bY; bdy2 = bdy * bdy; bRem = c.bOut2 - bdy2;
      if (bRem > 0) { const float bw = sqrtApprox(bRem) + 0.01f; p0 = ifloor(b.fx + b.bX - bw - 0.5f); p1 = iceil(b.fx + b.bX + bw - 0.5f); }
      else bRem = 0;
    }
    if (p0 <= p1) { if (p0 < lo) p0 = lo; if (p1 > hi) p1 = hi; if (p0 > p1) { p0 = 1; p1 = 0; } }   // its part in [lo, hi]
    const bool pin = p0 <= p1;
    FZ_ADD(fizzProf, FZ_CYC_ROWPREP, fr0);
    FZ_T0(fr1);
    if (!pin && lo == a && hi == e) maskRow(row, a, e, k);   // the common row: nothing veiled, out of the pinpoint's reach
    else {
      BandVeil v; veilRow(v, iy); v.popA = 1; v.kV = b.kV;   // a class bubble does not pop
      MaskPxK q{b.fx, b.bX, bdy2, bRem, c.bIn2, c.rbOut, b.blickK, b.tintA,
                &v, veilLo, veilHi, cRim[iy], shF ? shade565(b.cBlick, shF[iy]) : b.cBlick, k.wet};
      if (lo > hi) maskPx(row, a, e, k, q);
      else {
        if (a < lo) maskPx(row, a, lo - 1, k, q);
        if (!pin) maskRow(row, lo, hi, k);
        else { if (lo < p0) maskRow(row, lo, p0 - 1, k); maskPx(row, p0, p1, k, q); if (p1 < hi) maskRow(row, p1 + 1, hi, k); }
        if (hi < e) maskPx(row, hi + 1, e, k, q);
      }
    }
    FZ_ADD(fizzProf, FZ_CYC_DISC, fr1);
  }
}
// blend565T out of line for fizzPhys's per-frame tables: one call site of blend565T, so GCC's inlining of it into the
// pixel kernels (maskPx, tickPx, traceZoneRow) stays as it was (three more sites moved those out of line, into flash).
static uint16_t __attribute__((noinline)) blend565TCold(uint16_t a, uint16_t b, int T) { return blend565T(a, b, T); }
// The frame's bubbles, planned in slot order (idle slots: v 0), and (tiled) each band's list of them.
void Tube::planFizz(const Params &p, const FizzFrame &ff, float light) {
  MarkPlan &mp = *plan;
  fzVeilA = ff.veilA; fzPullR = ff.pullR; fzPullL = ff.pullL; fzXsI = ff.xsI; fzL = ff.L; fzMir = ff.mir;
  FizzLook &fl = *look;
  if (!fl.valid || fl.key[0] != p.fizzSize || fl.key[1] != p.fizzSizeVar || fl.key[2] != p.fizzShadeOff || fl.key[3] != p.fizzBlick) buildFizzClasses(fl, p);
  takeFizzMasks(fl, p);
  // fizzPhys > 0: each bubble lit where it is (fizz_light.h; docs/fizz-light/model.md). The key light: world-up along the
  // tube (the pose the fizz was stepped with, liquid frame), the palette's light in the cross-section. 0: the explicit look.
  const bool physWas0 = !(fl.phys > 0);
  fl.phys = clampf(p.fizzPhys, 0, 1);
  if (fl.phys > 0) {
    // the memos' clock: 0 marks a memo never taken (after the wrap every memo reads as old); switched on again, every memo is old
    fl.litFrame += physWas0 ? FIZZ_LIT_EVERY + 1 : 1;
    if (fl.litFrame <= FIZZ_LIT_EVERY) fl.litFrame = 2 * FIZZ_LIT_EVERY + 1;
    fl.physT = (int)jround(fl.phys * 256);
    fl.rimLit = blend565TCold(0, pal.bubbleRim, 205);   // the lit rim, 0.8 of the scalar rim so the pinpoint reads above it
    const float lk[7] = {p.liquidTransparency, boreR(p), ff.mir ? -fl.fizzUp.x : fl.fizzUp.x, light, fizzLidTau, fizzLidDelta,
                         fizzTone(fl.rimLit, pal.rows[H >> 2], pal.rows[H - 1 - (H >> 2)])};
    const int lkI = (fzLid ? 1 : 0) | (fizzExposed << 1);
    bool same = fl.litValid && fl.litKeyI == lkI;
    for (int i = 0; same && i < 7; i++) same = fl.litKey[i] == lk[i];   // (a NaN never matches: rebuilt every frame)
    if (!same) {
      // not the pose or the light moving but the scene changing (the liquid, the bore, the ring's tone, a lid or an end
      // opening): every memo is old at once (planBubbleLit), not up to FIZZ_LIT_EVERY - 1 frames later
      if (fl.litValid && !(fl.litKeyI == lkI && fl.litKey[0] == lk[0] && fl.litKey[1] == lk[1] && fl.litKey[6] == lk[6])) fl.litFrame += FIZZ_LIT_EVERY;
      fizzLightFrame(fl.lit, lk[0], lk[1], lk[2], lk[3], fzLid, lk[4], lk[5], fizzExposed, lk[6]);
      for (int i = 0; i < 7; i++) fl.litKey[i] = lk[i];
      fl.litKeyI = lkI; fl.litValid = true;
    }
  }
  const int physKey = fl.phys > 0 ? fl.physT : -1;   // the ring's levels: depth (-1) or light at physT
  // A depth level's colours: functions of the palette rows, the edge shade, the params below and blickC only (no bubble or
  // fill state), so rebuilt when one of those changes, not every frame (perf-cheap B2).
  const uint32_t shadeKey = shF ? rc.shadeVer : 0;
  if (!(fl.depthValid && fl.depthPalVer == pal.ver && fl.depthShaded == (shF != nullptr) && fl.depthShadeVer == shadeKey && fl.depthH == H
        && fl.depthKey[0] == p.fizzDepth && fl.depthKey[1] == p.liquidTransparency && fl.depthKey[2] == p.bubbleDark && fl.depthBlickC == ff.blickC
        && fl.depthPhysT == physKey)) {
  fl.depthValid = true; fl.depthPalVer = pal.ver; fl.depthShaded = shF != nullptr; fl.depthShadeVer = shadeKey; fl.depthH = H;
  fl.depthKey[0] = p.fizzDepth; fl.depthKey[1] = p.liquidTransparency; fl.depthKey[2] = p.bubbleDark; fl.depthBlickC = ff.blickC;
  fl.depthPhysT = physKey;
  { uint16_t dWet, dAir; fizzDarkTargets(p, dWet, dAir);   // model A (sim fizzDarkTargets)
    for (int iy = 0; iy < H; iy++) { fl.cWet[iy] = shF ? shade565(dWet, shF[iy]) : dWet; fl.cAir[iy] = shF ? shade565(dAir, shF[iy]) : dAir; } }
  // fizzPhys > 0: the ring's FIZZ_LIGHTS light levels, liquid .. the rim mixed toward the lit rim by phys (sim KT, cRimD);
  // the pinpoint (blickC) and the tint are per bubble then (planBubbleLit): cBlick / tintA are not read
  if (physKey >= 0) for (int l = 0; l < FIZZ_LIGHTS; l++) {
    const int KT = (512 * l + FIZZ_LIGHTS - 1) / (2 * (FIZZ_LIGHTS - 1));   // round(l 256 / (FIZZ_LIGHTS - 1)), half up (sim Math.round)
    for (int iy = 0; iy < H; iy++) {
      fl.cRim[l][iy] = blend565TCold(pal.rows[iy], blend565TCold(pal.bubbleRimRows[iy], fl.rimLit, fl.physT), KT);
      if (shF) fl.cRim[l][iy] = shade565(fl.cRim[l][iy], shF[iy]);
    }
  }
  else for (int l = 0; l < FIZZ_DEPTHS; l++) {   // a depth level's colours: as planBubble / bubbleRows mixed them per bubble (sim cRimD / cBlickD)
    const float z = (l + 0.5f) * (1.0f / FIZZ_DEPTHS), depthK = 1 - p.fizzDepth * z * (1 - p.liquidTransparency);   // fizzZ's values
    const int depthT = depthK < 1 ? (int)(depthK * 256 + 0.5f) : 256;
    fl.tintA[l] = p.bubbleDark * depthK;
    for (int iy = 0; iy < H; iy++) {
      fl.cRim[l][iy] = blend565T(pal.rows[iy], pal.bubbleRimRows[iy], depthT);
      if (shF) fl.cRim[l][iy] = shade565(fl.cRim[l][iy], shF[iy]);   // edge shade: the row's (the pinpoint per row where drawn)
      fl.cBlick[l][iy] = depthK < 1 ? blend565(pal.rows[iy], ff.blickC, depthK) : ff.blickC;
    }
  }
  }
  for (int iy = 0; iy < H; iy++) {   // ix + 1 > sR  <=>  ix >= floor(sR); ix < sL  <=>  ix < ceil(sL); no band: never (|ix| < PANEL_W)
    float lo = ffloor(fizzSurf[iy]), hi = fceil(fizzSurfL[iy]);   // clamped to int16: the same answers for |ix| < PANEL_W
    // a blick or a rim veils over the band's whole footprint, hw into the body too (bandVeil)
    if (bandBlick[0][iy] > 0 || bandRim[0][iy] > 0 || fzLid) lo = fmn(lo, ffloor(fizzSurf[iy] + fzBandDx - fzBandHw));   // the lid's fill too
    if (bandBlick[1][iy] > 0 || bandRim[1][iy] > 0) hi = fmx(hi, fceil(fizzSurfL[iy] + fzBandDx + fzBandHw));
    look->veilLo[iy] = strokeR[iy] > 0 ? (int16_t)(int)clampf(lo, -32767, 32767) : INT16_MAX;
    look->veilHi[iy] = strokeL[iy] > 0 ? (int16_t)(int)clampf(hi, -32767, 32767) : INT16_MIN;
  }
  mp.nBub = 0; mp.nDome = 0;
  const bool vb = p.vertical && bodyH == H;   // the bodies describe these rows (the render-time endpoint clamp)
  // Vertical (tilted-fizz point 7): back to front without a sort, two passes over the pool: the back half (tint levels
  // FIZZ_DEPTHS / 2 and deeper, physical z <= 0) first, then the front half, slot order within each; the band lists
  // below keep the plan's order. Landscape: one pass, slot order.
  for (int pass = p.vertical ? 0 : 1; pass < 2; pass++)
    for (int k = 0; k < fizzN; k++)
      if (fizz[k].v != 0 && (!p.vertical || (fizzLevel(fizz[k].z) >= FIZZ_DEPTHS / 2) == (pass == 0))) {
        BubblePlan &b = mp.bub[mp.nBub++]; const FizzBody *const bd = vb ? &body[k] : nullptr;
        const float fx = planBubble(fizz[k], p, ff, b, bd);
        if (fl.phys > 0) planBubbleLit(fizz[k], p, ff, b, bd, fx, k);   // fizzPhys: lit where it is
        // by its mask (x on 1 / FIZZ_MQ px): its core and pinpoint stay at the centre before the rounding (Astra impl3
        // finding 4: a snapped core turned whole dark rim pixels into background); maskRows reads them as b.fx + offset
        if (b.cls >= 0 && fl.masks) { const float res = fx - b.fx; b.offX += res; if (b.blick) b.bX += res; }
      }
  if (mp.nDome && lid.on) fizzRimGap(fl, mp, H, fizzSurf);   // the domes at the front line break its rim (lidDraw)
#if TILE_RENDER
  const int nb = (H + TUBE_BAND - 1) / TUBE_BAND;
  int16_t *const start = mp.bandStart;
  for (int b = 0; b <= nb; b++) start[b] = 0;
  auto bands = [&](const BubblePlan &u, int &b0, int &b1) {
    const int lo = u.iyA > 0 ? u.iyA : 0, hi = u.iyB < H - 1 ? u.iyB : H - 1;
    b0 = lo / TUBE_BAND; b1 = lo <= hi ? hi / TUBE_BAND : b0 - 1;
  };
  for (int i = 0; i < mp.nBub; i++) { int b0, b1; bands(mp.bub[i], b0, b1); for (int b = b0; b <= b1; b++) start[b + 1]++; }
  for (int b = 0; b < nb; b++) start[b + 1] += start[b];
  int16_t at[MARK_BANDS];
  for (int b = 0; b < nb; b++) at[b] = start[b];
  for (int i = 0; i < mp.nBub; i++) { int b0, b1; bands(mp.bub[i], b0, b1); for (int b = b0; b <= b1; b++) mp.bandBub[at[b]++] = (uint16_t)i; }
#endif
}
// The planned bubbles over tube rows [r0, r1): a band's list, or all of them over the whole tube.
void Tube::fizzBand(int r0, int r1) {
  MarkPlan &mp = *plan;
  if (r0 == 0 && r1 == H) { for (int i = 0; i < mp.nBub; i++) bubbleRows(mp.bub[i], r0, r1); return; }
#if TILE_RENDER
  const int b = r0 / TUBE_BAND;
  for (int j = mp.bandStart[b]; j < mp.bandStart[b + 1]; j++) bubbleRows(mp.bub[mp.bandBub[j]], r0, r1);
#endif
}

bool render_init(bool fast) {
  fizzSeed();
  fizzMasks.psCap = fizzMaskWorst();   // the sliders' largest bubbles (~55 KB on the LCD)
  fizzMasks.ps = (uint8_t *)heap_caps_malloc(fizzMasks.psCap, MALLOC_CAP_SPIRAM);
  if (FIZZ_MASK_INTL && fast) fizzMasks.intl = (uint8_t *)heap_caps_malloc(FIZZ_MASK_INTL, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  EXP565 = (uint32_t *)heap_caps_malloc(512 * sizeof(uint32_t), MALLOC_CAP_SPIRAM);
  buildLuts();
  SHADE_LUT = (uint16_t *)heap_caps_malloc(257 * 128 * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
  if (SHADE_LUT) buildShadeLut();
  bool ok = EXP565 != nullptr && SHADE_LUT && fizzMasks.ps && (!FIZZ_MASK_INTL || !fast || fizzMasks.intl);
#if TUBE_COUNT == 3
#ifdef BOARD_LCD316
  const uint32_t tubeSCaps = fast ? MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT : MALLOC_CAP_SPIRAM;   // fast: hot per-row arrays internal
#else
  const uint32_t tubeSCaps = MALLOC_CAP_SPIRAM;
#endif
  if (void *mem = heap_caps_malloc(sizeof(Tube), tubeSCaps)) tubeS = new (mem) Tube();   // never freed
  if (!tubeS) return false;
  for (int i = 0; i < 3; i++) tubeAt(i).lane = TUBE_LANE(i);
#endif
  for (int i = 0; i < TUBE_COUNT; i++) {
    Tube &tb = tubeAt(i);
    tb.idx = i;   // the tube's px scale (TUBE_PX_SCALE) before its first render: stepFizzTube reads it
    tb.set.poolC = (uint16_t *)heap_caps_malloc(GLYPH_POOL_PX * 2, GLYPH_POOL_CAPS);
    tb.set.poolA = (uint8_t *)heap_caps_malloc(GLYPH_POOL_PX, GLYPH_POOL_CAPS);
    tb.set.poolS = (uint8_t *)heap_caps_malloc(GLYPH_SPAN_BYTES, MALLOC_CAP_SPIRAM);
    tb.wetShare = (uint16_t *)heap_caps_malloc(PANEL_W * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    tb.wetRun = (int16_t *)heap_caps_malloc((PANEL_W + 1) * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    tb.wetKey = (int16_t *)heap_caps_malloc(2 * TUBE_HEIGHT_MAX * sizeof(int16_t), MALLOC_CAP_SPIRAM); tb.wetKeyH = -1;
    tb.digitOff = (float *)heap_caps_malloc(2 * TUBE_HEIGHT_MAX * sizeof(float), MALLOC_CAP_SPIRAM);
    tb.traceLut = (uint16_t *)heap_caps_malloc(2 * TRACE_LUT * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    tb.fizz = (Fizz *)heap_caps_malloc(FIZZ_POOL * sizeof(Fizz), MALLOC_CAP_SPIRAM);
    tb.body = (FizzBody *)heap_caps_malloc(FIZZ_POOL * sizeof(FizzBody), MALLOC_CAP_SPIRAM);   // 5,760 B a tube
    ok = ok && tb.body;
    tb.palCache = (PalCache *)heap_caps_malloc(sizeof(PalCache), MALLOC_CAP_SPIRAM);
    tb.palS = (ShadePal *)heap_caps_malloc(sizeof(ShadePal), MALLOC_CAP_SPIRAM);   // ~1.7 KB
    tb.rod = (RodCache *)heap_caps_malloc(sizeof(RodCache), MALLOC_CAP_SPIRAM);   // ~2.4 KB
    if (tb.rod) { tb.rod->y0 = -1; tb.rod->H = 0; tb.rod->k = -1; tb.rod->end = tb.rod->endW = -1; tb.rod->cutFold = -1; }
    tb.rodR = TUBE_ROD_MM(i) / 2; rodFold(tb.rodR, ROD_GAP_MM, ROD_N, tb.rodSF, tb.rodST);
#ifdef ROD_RAYS_GEN
    // the build's tables (flash): the generator's rod and pitch must be this build's, else the face does not start
    tb.rays = ROD_GEN_R[ROD_GEN_OF[i]] == tb.rodR && ROD_GEN_PITCH == shadePitch() ? &ROD_GEN[ROD_GEN_OF[i]] : nullptr;
#else
    // one immutable table per distinct rod (128 KB PSRAM, ROD_RAYS x 16 B), built by the first tube with it
    for (int k = 0; k < i && !tb.rays; k++) if (tubeAt(k).rodR == tb.rodR) tb.rays = tubeAt(k).rays;
    if (!tb.rays) {
      if (RodRays *r = (RodRays *)heap_caps_malloc(sizeof(RodRays), MALLOC_CAP_SPIRAM)) {
        const int64_t t0 = SHADE_NOW(); rodRays(tb.rodR, ROD_GAP_MM, ROD_N, shadePitch(), *r); shadeRaysUs[i] = (uint32_t)(SHADE_NOW() - t0);
        tb.rays = r;
      }
    }
#endif
    ok = ok && tb.rod && tb.rays;
    if (tb.palS) tb.palS->valid = false;
    ok = ok && tb.palS;
    {   // step 9; bubble plans one 64-B cache line each: aligned by hand (never freed)
      const uintptr_t raw = (uintptr_t)heap_caps_malloc(sizeof(MarkPlan) + 63, MALLOC_CAP_SPIRAM);
      tb.plan = raw ? (MarkPlan *)((raw + 63) & ~(uintptr_t)63) : nullptr;
    }
    ok = ok && tb.plan;
    {   // 16-B aligned by hand (never freed). LCD fast mode: internal RAM (the SIMD lanes are rewritten every run; in PSRAM they
        // cost the pinned render ~1.5 ms, 2026-11-06); the BLE window and the AMOLED: PSRAM
#ifdef BOARD_LCD316
      const uint32_t scratchCaps = fast ? MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT : MALLOC_CAP_SPIRAM;
#else
      const uint32_t scratchCaps = MALLOC_CAP_SPIRAM;
#endif
      const uintptr_t raw = (uintptr_t)heap_caps_malloc(sizeof(DigitScratch) + 15, scratchCaps);
      tb.scratch = raw ? (DigitScratch *)((raw + 15) & ~(uintptr_t)15) : nullptr;
    }
    ok = ok && tb.scratch;
#if DIGIT_PIE
    tb.fracMemo = (FracMemo *)heap_caps_malloc(sizeof(FracMemo), MALLOC_CAP_SPIRAM);
    if (tb.fracMemo) tb.fracMemo->valid = false;
    ok = ok && tb.fracMemo;
#endif
    tb.look = (FizzLook *)heap_caps_malloc(sizeof(FizzLook), MALLOC_CAP_SPIRAM);   // ~5 KB
    if (tb.look) {
      FizzLook &fl = *tb.look;
      fl.valid = fl.masks = fl.depthValid = fl.litValid = fl.flValid = fl.flOn = fl.rimGapAny = false; fl.mask = nullptr; fl.phys = 0; fl.depthPhysT = -1; fl.fizzUp = POSE_DEFAULT;
      fl.litFrame = 0;
      fl.litMemo = (FizzLitMemo *)heap_caps_malloc(FIZZ_POOL * sizeof(FizzLitMemo), MALLOC_CAP_SPIRAM);   // 21,120 B a tube
      if (fl.litMemo) memset(fl.litMemo, 0, FIZZ_POOL * sizeof(FizzLitMemo));   // frame 0: never taken
    }
    ok = ok && tb.look && tb.look->litMemo;
    ok = ok && tb.look;
    tb.foam = (FoamWork *)heap_caps_malloc(sizeof(FoamWork), MALLOC_CAP_SPIRAM);   // ~12 KB
    if (tb.foam) memset(tb.foam, 0, sizeof(FoamWork));
    ok = ok && tb.foam;
#ifdef BOARD_LCD316
    tb.glowT = (EffectTable *)heap_caps_malloc(2 * sizeof(EffectTable), MALLOC_CAP_SPIRAM);
    if (tb.glowT) for (int k = 0; k < 2; k++) tb.glowT[k].valid = false;
    ok = ok && tb.glowT;
#endif
#if TILE_RENDER && defined(TILE_VERIFY)
    tb.tileVerifyStrip = (uint16_t *)heap_caps_malloc((size_t)TUBE_HEIGHT_MAX * PANEL_W * 2, MALLOC_CAP_SPIRAM);
    ok = ok && tb.tileVerifyStrip;
#endif
#if TILE_RENDER
    tb.tileHash = (uint32_t *)heap_caps_malloc((size_t)TILE_MAX * TILE_PAIRS * sizeof(uint32_t), MALLOC_CAP_SPIRAM);   // ~51 KB
    for (int e = 0; e < 2; e++) {
      tb.dirty[e] = (TileDirty *)heap_caps_malloc(sizeof(TileDirty), MALLOC_CAP_SPIRAM);   // ~1.6 KB
      if (tb.dirty[e]) { tb.dirty[e]->strip = nullptr; tb.dirty[e]->valid = false; }
    }
    ok = ok && tb.tileHash && tb.dirty[0] && tb.dirty[1];
#endif
#ifdef TUBE_VERIFY
    tb.verifyRow = (uint16_t *)heap_caps_malloc(PANEL_W * 2, MALLOC_CAP_SPIRAM);
    tb.verifyPal = (Palette *)heap_caps_malloc(sizeof(Palette), MALLOC_CAP_SPIRAM);
    ok = ok && tb.verifyRow && tb.verifyPal;
#endif
    if (tb.palCache) tb.palCache->valid = false;
    tb.traceMemo = (TraceMemo *)heap_caps_malloc(sizeof(TraceMemo), MALLOC_CAP_SPIRAM);
    if (tb.traceMemo) tb.traceMemo->valid = false;
    tb.traceStreakTab = (float *)heap_caps_malloc(TUBE_LENGTH_PX * sizeof(float), MALLOC_CAP_SPIRAM);
    if ((tb.lidLaw = (LidLawState *)heap_caps_malloc(sizeof(LidLawState), MALLOC_CAP_SPIRAM))) {   // < 12 KB a tube (glR: 9.2 KB of it)
      for (float &k : tb.lidLaw->key) k = NAN;   // no law yet: the first build keys afresh (sim lidLawKey NaN)
      for (float &k : tb.lidLaw->keyG) k = NAN;
    }
    ok = ok && tb.lidLaw;
    if (tb.traceStreakTab) for (int x = 0; x < TUBE_LENGTH_PX; x++) tb.traceStreakTab[x] = traceStreak(x + (uint32_t)i * 6151u);
    ok = ok && tb.traceStreakTab;
    if (uint8_t *rows = (uint8_t *)heap_caps_malloc(TUBE_HEIGHT_MAX * sizeof(DigitRow) + 63, MALLOC_CAP_SPIRAM))   // one row per cache line
      tb.digitRows = (DigitRow *)(((uintptr_t)rows + 63) & ~(uintptr_t)63);
    ok = ok && tb.fizz && tb.set.poolC && tb.set.poolA && tb.set.poolS && tb.wetShare && tb.wetRun && tb.wetKey && tb.digitOff
         && tb.digitRows && tb.traceLut && tb.palCache && tb.traceMemo;
  }
  FILM_PHI = (uint16_t *)heap_caps_malloc(257 * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
  FILM_LG = (uint16_t *)heap_caps_malloc(256 * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
  FILM_EX = (uint8_t *)heap_caps_malloc(4096, MALLOC_CAP_SPIRAM);
  ok = ok && FILM_PHI && FILM_LG && FILM_EX;
  if (FILM_PHI && FILM_LG && FILM_EX) buildFilmLuts();
#if TILE_RENDER
  ok = tiles_init() && ok;   // the tile slots and their copy engine (tiles.h)
#endif
  renderOk = ok;
  return ok;
}

// traceFillLutI's block bounds: the largest traceA of each TRACE_BLK block over [a0, a1). Once a frame a tube: flash
// (no IRAM to spare).
static void __attribute__((noinline)) traceBlockMax(const uint16_t *traceA, int a0, int a1, uint16_t *blkMax) {
  for (int b = a0 / TRACE_BLK; b * TRACE_BLK < a1; b++) {
    const int x0 = b * TRACE_BLK > a0 ? b * TRACE_BLK : a0, x1 = (b + 1) * TRACE_BLK < a1 ? (b + 1) * TRACE_BLK : a1;
    uint16_t m = 0;
    for (int x = x0; x < x1; x++) if (traceA[x] > m) m = traceA[x];
    blkMax[b] = m;
  }
}
// drawTube 3d's residue blur and streak (traceA over [a0, a1), and its non-zero range aLo / aHi), with its memo across
// frames (TraceMemo): traceA[x] is a function of traceRaw over [x - 4, x + 4] (clamped), filmV, x and the tube only, so a
// column is recomputed only where its window holds a changed or unknown value or it was not computed last frame; a frame
// with no change at all over the same range keeps last frame's aLo / aHi too (pinned, the stain dried: the whole blur
// was ~1.1 ms a tube, step 6). The streak per column comes from a table built once (traceStreakTab, the same function).
TUBE_IRAM void __attribute__((noinline)) Tube::traceBlur(const uint16_t *trace, bool mir, int a0, int a1, int c0, int c1, float filmV,
                                                           int &aLoOut, int &aHiOut) {
  TraceMemo &tm = *traceMemo;
  const bool memo = tm.valid && __builtin_bit_cast(uint32_t, tm.filmV) == __builtin_bit_cast(uint32_t, filmV);
#ifdef TUBE_VERIFY
  bool fastHit = false; const int keepLo = tm.aLo, keepHi = tm.aHi;
#endif
  if (memo && a0 == tm.a0 && a1 == tm.a1 && c0 == tm.c0 && c1 == tm.c1) {
    uint32_t diff = 0;
    for (int x = c0; x < c1; x++) diff |= (uint32_t)(trace[mir ? L - 1 - x : x] ^ traceRaw[x]);
#ifndef TUBE_VERIFY
    if (!diff) { aLoOut = tm.aLo; aHiOut = tm.aHi; return; }
#else
    fastHit = !diff;   // verify: recompute every column (all memo hits, checked below) and the range
#endif
  }
  uint8_t *const dirty = tm.dirty;
  for (int x = a0; x < a1; x++) dirty[x] = !memo || x < tm.a0 || x >= tm.a1;
  for (int x = c0; x < c1; x++) {
    const uint16_t v = trace[mir ? L - 1 - x : x];
    if (!memo || x < tm.c0 || x >= tm.c1 || v != traceRaw[x]) {
      const int d0 = x - 4 < a0 ? a0 : x - 4, d1 = x + 5 > a1 ? a1 : x + 5;
      for (int d = d0; d < d1; d++) dirty[d] = 1;
    }
    traceRaw[x] = v;
  }
  tm.valid = true; tm.filmV = filmV; tm.a0 = a0; tm.a1 = a1; tm.c0 = c0; tm.c1 = c1;
  int aLo = 65535, aHi = 0;
  // +-4 px triangular blur before the streak texture (see sim): tapers the smear's outer end
  // (dense turnaround deposit next to bare glass) into a tide mark instead of a 1-px cliff. The streak
  // scatters the coat's thickness; A = eta (2 - eta) 2^16 is the column's film path coefficient.
  // Columns 4 .. L - 5 read their window without clamping (the same indices).
  const float *const streak = traceStreakTab;
  for (int x = a0; x < a1; x++) {
#ifndef TUBE_VERIFY
    if (!dirty[x]) { const int ta = traceA[x]; if (ta) { if (ta < aLo) aLo = ta; if (ta > aHi) aHi = ta; } continue; }
#endif
    uint32_t acc = 5u * traceRaw[x];
    if (x >= 4 && x <= L - 5) {
      const uint16_t *r = traceRaw + x;
      acc += 4u * (r[-1] + r[1]) + 3u * (r[-2] + r[2]) + 2u * (r[-3] + r[3]) + (uint32_t)(r[-4] + r[4]);
    } else for (int d = 1; d <= 4; d++) {
      const int m = x < d ? 0 : x - d, q2 = x > L - 1 - d ? L - 1 : x + d;
      acc += (uint32_t)(5 - d) * (traceRaw[m] + traceRaw[q2]);
    }
    const float v = acc * (1.0f / 25.0f);
    const float eta = FILM_ETA_MAX * fmx(v * (1.0f / TRACE_FULL), filmV) * streak[x];
    const int ta = (int)(eta * (2 - eta) * 65536.0f + 0.5f);
#ifdef TUBE_VERIFY
    if (!dirty[x]) tubeVerify(TV_TRACE, 1, traceA[x] != (uint16_t)ta);
    { const float sk = traceStreak(x + (uint32_t)idx * 6151u); tubeVerify(TV_TRACE, 1, __builtin_bit_cast(uint32_t, sk) != __builtin_bit_cast(uint32_t, streak[x])); }
#endif
    traceA[x] = (uint16_t)ta;
    if (ta) { if (ta < aLo) aLo = ta; if (ta > aHi) aHi = ta; }
  }
#ifdef TUBE_VERIFY
  if (fastHit) tubeVerify(TV_TRACE, 2, (keepLo != aLo) + (keepHi != aHi));
#endif
  tm.aLo = aLo; tm.aHi = aHi;
  aLoOut = aLo; aHiOut = aHi;
  traceBlockMax(traceA, a0, a1, tm.blkMax);
}

uint32_t render_palette_builds(int idx) { return tubeAt(idx).pal.ver; }
float render_light_key(int idx) { const Tube &t = tubeAt(idx); return t.lightKeyOk ? t.lightKey : NAN; }
int render_hi_top(int idx) { const Tube &t = tubeAt(idx); return t.pal.valid ? t.pal.hiTop : INT_MIN; }
void render_set_light_key(int idx, float key) { Tube &t = tubeAt(idx); t.lightKey = key; t.lightKeyOk = key == key; }
// Safe to call for tubes on different lanes (hours and minutes / seconds) concurrently from different tasks: each touches
// only tubeAt(idx), its lane's scratch and its own strip; params / state are read-only for the duration of the call.
void renderTube(int idx, const TubeState &s, const Params &p, uint32_t gen, uint16_t *strip, const int16_t **lensRows, int y0) {
  Tube &t = tubeAt(idx);
#ifdef DIGIT_PROF
  memset(t.prof, 0, sizeof(t.prof)); memset(t.profCyc, 0, sizeof(t.profCyc));
#endif
#ifdef TUBE_PROF
  const uint32_t tu0 = esp_cpu_get_cycle_count();
#endif
  TubeLayout lay = tubeLayout(p);
  t.FB = strip; t.H = lay.H; t.baseY = y0 >= 0 ? y0 : idx == 0 ? lay.yH : lay.yM; t.idx = TUBE_COUNT == 3 ? idx : idx & 1;
  t.rowLo = t.baseY; t.rowHi = t.baseY + t.H;
  TCLIP_SET(strip, strip + (size_t)t.H * PANEL_W);
  t.lensRowsOut = lensRows; if (lensRows) *lensRows = nullptr;
  t.buildRowCache(p, gen);
  Palette &pal = t.pal;
  // perf-cheap A': the colours from the light in LIGHT_KEY_Q steps with hysteresis (a still watch's sensor noise no longer
  // rebuilds the palette every frame: a held key moves a palette entry by <= 2 RGB565 LSB, sampled max, STATUS); every decision the
  // light takes stays on the exact light (the highlight row here, highlightTop; blickY, the fizz's highlight row, the inset)
  if (!t.lightKeyOk || fabsf(s.light - t.lightKey) > LIGHT_KEY_HYST) { t.lightKey = floorf(s.light / LIGHT_KEY_Q + 0.5f) * LIGHT_KEY_Q; t.lightKeyOk = true; }
  const float lightKey = t.lightKey; const int hiTop = t.highlightTop(p, s.light);
  if (!(pal.valid && pal.gen == gen && pal.H == t.H && pal.light == lightKey && pal.hiTop == hiTop)) {
    t.buildPalCache(p, gen, *t.palCache);
#ifdef TUBE_PROF
    const uint32_t tp0 = esp_cpu_get_cycle_count();
#endif
    t.buildPalette(p, lightKey, hiTop, pal, *t.palCache);
#ifdef TUBE_PROF
    const uint32_t tp1 = esp_cpu_get_cycle_count(); t.tubeProf[TU_PALP] += tp1 - tp0;
#endif
    t.buildBandRows(*t.palCache);
#ifdef TUBE_PROF
    t.tubeProf[TU_PALB] += esp_cpu_get_cycle_count() - tp1;
#endif
#ifdef TUBE_VERIFY
    {
      Palette &r = *t.verifyPal; t.buildPaletteRef(p, lightKey, hiTop, r); int bad = 0;
      for (int y = 0; y < t.H; y++)
        bad += (r.rows[y] != pal.rows[y]) + (r.bubbleIn[y] != pal.bubbleIn[y]) + (r.tubeBackRows[y] != pal.tubeBackRows[y])
               + (r.bubbleRimRows[y] != pal.bubbleRimRows[y]) + (memcmp(&r.rowK[y], &pal.rowK[y], 4) != 0) + (r.dryT[y] != pal.dryT[y]);
      bad += (r.body != pal.body) + (r.tubeBack != pal.tubeBack) + (r.bubbleRim != pal.bubbleRim);
      tubeVerify(TV_PAL, 6 * t.H + 3, bad);
    }
#endif
    pal.valid = true; pal.gen = gen; pal.H = t.H; pal.light = lightKey; pal.hiTop = hiTop; pal.ver++;
  }
  if (t.rc.shadeOn && !(t.palS->valid && t.palS->palVer == pal.ver && t.palS->shadeVer == t.rc.shadeVer)) t.buildShadePal();
#ifdef TUBE_PROF
  t.tubeProf[TU_PAL] += esp_cpu_get_cycle_count() - tu0;
#endif
#if TILE_RENDER
  t.renderSeq++;   // the change records (tiles.h) count every render
#endif
  t.drawTube(t.baseY, s, p, gen, idx == 0 ? 12 : 60);
#ifdef TUBE_PROF
  t.tubeProf[TU_ALL] += esp_cpu_get_cycle_count() - tu0; t.tubeProf[TU_FRAMES]++;
#endif
}

#ifdef FIZZ_PROF
const uint32_t *render_fizz_profile(int idx) { return tubeAt(idx).fizzProf; }
const uint32_t *render_fizz_step_profile() { for (int i = 0; i < FS_N; i++) fizzStepProf[i] = fizzStepProfCore[0][i] + fizzStepProfCore[1][i]; return fizzStepProf; }
void render_fizz_profile_reset() { if (!renderOk) return; for (int i = 0; i < TUBE_COUNT; i++) memset(tubeAt(i).fizzProf, 0, sizeof(tubeAt(i).fizzProf)); memset(fizzStepProfCore, 0, sizeof(fizzStepProfCore)); }
#endif
void render_shade_build(int idx, uint32_t &last, uint32_t &max, uint32_t &n, uint32_t &rays) {
  last = shadeBuildUs[idx]; max = shadeBuildMaxUs[idx]; n = shadeBuilds[idx]; rays = shadeRaysUs[idx];
}
#ifdef TUBE_PROF
const uint32_t *render_tube_profile(int idx) { return tubeAt(idx).tubeProf; }
void render_tube_profile_reset() { if (!renderOk) return; for (int i = 0; i < TUBE_COUNT; i++) memset(tubeAt(i).tubeProf, 0, sizeof(tubeAt(i).tubeProf)); }
#endif
#ifdef TICK_PROF
const uint32_t *render_tick_profile(int idx) { return tubeAt(idx).tickProf; }
void render_tick_profile_reset() { if (!renderOk) return; for (int i = 0; i < TUBE_COUNT; i++) memset(tubeAt(i).tickProf, 0, sizeof(tubeAt(i).tickProf)); }
#endif
#if TILE_RENDER
const TileDirty *tile_dirty(const uint16_t *strip) {
  for (int i = 0; i < TUBE_COUNT; i++)
    for (int e = 0; e < 2; e++) { const TileDirty *d = tubeAt(i).dirty[e]; if (strip && d && d->strip == strip) return d; }
  return nullptr;
}
bool tile_strip_clean(const uint16_t *strip) {
  for (int i = 0; i < TUBE_COUNT; i++)
    for (int e = 0; e < 2; e++) { Tube &t = tubeAt(i); if (strip && t.cleanStrip[e] == strip) { t.cleanStrip[e] = nullptr; return true; } }
  return false;
}
#endif
#ifdef SHADE_ROWS_DUMP
// Host check (tools/check_shade_rows.py): the edge shade factors of tube idx's shown rows as its last render built them.
const uint16_t *render_shade_rows(int idx, int &H) { Tube &t = tubeAt(idx); H = t.H; return t.rc.shadeOn ? t.rc.shadeT : nullptr; }
const int16_t *render_lens_rows(int idx) { Tube &t = tubeAt(idx); return t.rc.lensOn ? t.rc.lensSrc : nullptr; }   // its lens map
int render_spare_rows(int idx) { return tubeAt(idx).rc.spareN; }   // the spare rows its edge shade asked for (taken or not)
#endif
bool render_seq_reset(uint32_t seed) {
  for (int i = 0; i < TUBE_COUNT; i++) { Tube &t = tubeAt(i); t.fizzN = 0; t.fizzLen = 0; t.springScatter = 0; t.springClock = 0; t.bodyH = 0; if (t.foam) t.foam->nOrder = 0;
    t.lightKeyOk = false;   // perf-cheap A': a sequence keys its palette afresh (`X` frame hashes repeatable)
    // fizzPhys: the pose before the first step and the light memos start over too
    if (t.look) { FizzLook &fl = *t.look; fl.fizzUp = POSE_DEFAULT; fl.phys = 0; fl.litFrame = 0; if (fl.litMemo) memset(fl.litMemo, 0, FIZZ_POOL * sizeof(FizzLitMemo)); } }
  return fizzReseed(seed);
}
#ifdef DIGIT_PROF
const uint32_t *render_profile(int idx) { return tubeAt(idx).prof; }
const uint32_t *render_profile_cycles(int idx) { return tubeAt(idx).profCyc; }
#endif
