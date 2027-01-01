/*
 * fpvos_layers.h — the HUD as layers, put together and sent only where it changed.
 *
 * The screen layer is 1920 x 1080 x 4 bytes, and most of it is clear. An "ink" says which parts of a picture
 * may not be: one span a row in each half of the screen. Clearing, composing and copying work on those spans
 * only. The side panels are a layer of their own under everything else, so that they can be moved (fpvos_motion.h)
 * without drawing anything again.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef FPVOS_LAYERS_INCLUDED
#define FPVOS_LAYERS_INCLUDED

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define FPVOS_INK_W    1920
#define FPVOS_INK_H    1080
#define FPVOS_INK_HALF (FPVOS_INK_W / 2)

/* The panels are drawn wider and taller than the screen, so that no gap opens at its edges when they are moved: columns past each side, rows past the foot. */
#define FPVOS_PAN_MX       320
#define FPVOS_PAN_MB       96
#define FPVOS_PAN_STRIDE   (FPVOS_INK_W + 2 * FPVOS_PAN_MX)
#define FPVOS_PAN_ROWS(y0) (FPVOS_INK_H - (y0) + FPVOS_PAN_MB)

/* [from, to) of each row's two halves; from >= to: nothing there */
typedef struct {
    int16_t from[FPVOS_INK_H][2], to[FPVOS_INK_H][2];
} fpvos_ink;

/* the side panels as drawn last, not moved: rows y0 to the bottom of the screen, straight alpha */
typedef struct {
    const uint32_t *px; /* FPVOS_INK_W + 2 * mx wide; the screen's column 0 is its column mx */
    int y0;
    int mx, rows;       /* rows: how many px has, 0: those down to the screen's foot */
    int on[2];          /* 0: that side shows none */
    int dy[2];          /* each panel's own lift or sink */
    int16_t from[2][FPVOS_INK_H], to[2][FPVOS_INK_H]; /* the screen's columns of px's rows that each panel reaches */
    uint8_t fresh[2][FPVOS_INK_H]; /* px's rows that are not as they were the last time */
} fpvos_panels;

static inline void fpvos_ink_reset(fpvos_ink *k) { memset(k, 0, sizeof *k); }

static inline void fpvos_ink_full(fpvos_ink *k) {
    for (int y = 0; y < FPVOS_INK_H; y++)
        for (int s = 0; s < 2; s++)
            k->from[y][s] = (int16_t)(s * FPVOS_INK_HALF), k->to[y][s] = (int16_t)((s + 1) * FPVOS_INK_HALF);
}

/* [x0, x1) of row y, anything outside the screen left off */
static inline void fpvos_ink_add(fpvos_ink *k, int y, int x0, int x1) {
    if (y < 0 || y >= FPVOS_INK_H) return;
    for (int s = 0; s < 2; s++) {
        const int lo = s * FPVOS_INK_HALF, hi = lo + FPVOS_INK_HALF;
        const int a = x0 > lo ? x0 : lo, b = x1 < hi ? x1 : hi;
        if (a >= b) continue;
        if (k->from[y][s] >= k->to[y][s]) k->from[y][s] = (int16_t)a, k->to[y][s] = (int16_t)b;
        else {
            if (a < k->from[y][s]) k->from[y][s] = (int16_t)a;
            if (b > k->to[y][s]) k->to[y][s] = (int16_t)b;
        }
    }
}

static inline void fpvos_ink_or(fpvos_ink *k, const fpvos_ink *more) {
    for (int y = 0; y < FPVOS_INK_H; y++)
        for (int s = 0; s < 2; s++)
            if (more->from[y][s] < more->to[y][s]) fpvos_ink_add(k, y, more->from[y][s], more->to[y][s]);
}

static inline uint64_t fpvos_ink_two(const uint32_t *p) {
    uint64_t v;
    memcpy(&v, p, sizeof v);
    return v;
}

/* 1: 64 pixels are all clear */
typedef uint32_t fpvos_ink_four __attribute__((vector_size(16), aligned(4), may_alias));
static inline int fpvos_ink_none(const uint32_t *p) {
    const fpvos_ink_four *v = (const fpvos_ink_four *)p;
    const fpvos_ink_four any = v[0] | v[1] | v[2] | v[3] | v[4] | v[5] | v[6] | v[7] | v[8] | v[9] | v[10] | v[11] | v[12] | v[13] | v[14] | v[15];
    return !(any[0] | any[1] | any[2] | any[3]);
}

/* where px is not clear; rows: only those that are not 0 there are looked at, the others are known to be clear. NULL: all */
static inline void fpvos_ink_scan_rows(fpvos_ink *k, const uint32_t *px, const uint8_t *rows) {
    for (int y = 0; y < FPVOS_INK_H; y++)
        for (int s = 0; s < 2; s++) {
            if (rows && !rows[y]) {
                k->from[y][s] = k->to[y][s] = 0;
                continue;
            }
            const uint32_t *p = px + y * FPVOS_INK_W + s * FPVOS_INK_HALF;
            int a = 0, b = FPVOS_INK_HALF;
            while (a + 64 <= b && fpvos_ink_none(p + a)) a += 64;
            while (b - 64 >= a && fpvos_ink_none(p + b - 64)) b -= 64;
            while (a + 16 <= b && !(fpvos_ink_two(p + a) | fpvos_ink_two(p + a + 2) | fpvos_ink_two(p + a + 4) |
                                    fpvos_ink_two(p + a + 6) | fpvos_ink_two(p + a + 8) | fpvos_ink_two(p + a + 10) |
                                    fpvos_ink_two(p + a + 12) | fpvos_ink_two(p + a + 14)))
                a += 16;
            while (a < b && !p[a]) a++;
            while (b - 16 >= a && !(fpvos_ink_two(p + b - 2) | fpvos_ink_two(p + b - 4) | fpvos_ink_two(p + b - 6) |
                                    fpvos_ink_two(p + b - 8) | fpvos_ink_two(p + b - 10) | fpvos_ink_two(p + b - 12) |
                                    fpvos_ink_two(p + b - 14) | fpvos_ink_two(p + b - 16)))
                b -= 16;
            while (b > a && !p[b - 1]) b--;
            k->from[y][s] = (int16_t)(a < b ? s * FPVOS_INK_HALF + a : 0);
            k->to[y][s] = (int16_t)(a < b ? s * FPVOS_INK_HALF + b : 0);
        }
}

static inline void fpvos_ink_scan(fpvos_ink *k, const uint32_t *px) { fpvos_ink_scan_rows(k, px, NULL); }

static inline void fpvos_ink_clear(uint32_t *px, const fpvos_ink *k) {
    for (int y = 0; y < FPVOS_INK_H; y++)
        for (int s = 0; s < 2; s++)
            if (k->from[y][s] < k->to[y][s])
                memset(px + y * FPVOS_INK_W + k->from[y][s], 0, (size_t)(k->to[y][s] - k->from[y][s]) * 4u);
}

static inline void fpvos_ink_copy(uint32_t *to, const uint32_t *from, const fpvos_ink *k) {
    for (int y = 0; y < FPVOS_INK_H; y++)
        for (int s = 0; s < 2; s++)
            if (k->from[y][s] < k->to[y][s]) {
                const int at = y * FPVOS_INK_W + k->from[y][s];
                memcpy(to + at, from + at, (size_t)(k->to[y][s] - k->from[y][s]) * 4u);
            }
}

static inline int fpvos_layers_round(float v) { return (int)(v < 0.0f ? v - 0.5f : v + 0.5f); }

/* The panels moved by (ox, oy): into `out` (NULL: not drawn), and where they land into `k` (NULL: not wanted) */
static inline void fpvos_panels_put(uint32_t *out, fpvos_ink *k, const fpvos_panels *p, int ox, int oy) {
    for (int side = 0; side < 2; side++) {
        if (!p || !p->on[side]) continue;
        const int rows = p->rows ? p->rows : FPVOS_INK_H - p->y0, stride = FPVOS_INK_W + 2 * p->mx;
        for (int r = 0; r < rows; r++) {
            if (p->from[side][r] >= p->to[side][r]) continue;
            const int y = r + p->y0 + p->dy[side] + oy;
            if (y < 0 || y >= FPVOS_INK_H) continue;
            int from = p->from[side][r] + ox, to = p->to[side][r] + ox;
            if (from < 0) from = 0;
            if (to > FPVOS_INK_W) to = FPVOS_INK_W;
            if (from >= to) continue;
            if (out) memcpy(out + y * FPVOS_INK_W + from, p->px + r * stride + p->mx + from - ox, (size_t)(to - from) * 4u);
            if (k) fpvos_ink_add(k, y, from, to);
        }
    }
}

/* straight alpha: f over b */
static inline uint32_t fpvos_over(uint32_t f, uint32_t b) {
    const uint32_t fa = f >> 24, ba = b >> 24;
    if (!fa) return b;
    if (fa == 255u || !ba) return f;
    const uint32_t under = (ba * (255u - fa) + 127u) / 255u, a = fa + under;
    uint32_t out = a << 24;
    for (int sh = 0; sh < 24; sh += 8)
        out |= (((f >> sh & 255u) * fa + (b >> sh & 255u) * under + a / 2u) / a) << sh;
    return out;
}

/* What is in `out`, between one composing and the next */
typedef struct {
    fpvos_ink ink;    /* where `out` is not clear */
    fpvos_ink panels; /* where its panels are */
    int grounded;     /* it is of fpvos_compose_ground(), with the panels so: */
    int on[2], dy[2];
} fpvos_composed;

/*
 * `out` = the panels (NULL: none) moved by (ox, oy), with `fixed` over them. `whole` 0: only the panels
 * have moved, so only where they were and are now is done again; 1: `fixed` or the panels have been drawn anew.
 * `dirty` comes back as what of `out` was written.
 */
/* [x0, x1) x [y0, y1) of the screen; empty from x0 >= x1 */
typedef struct {
    int x0, y0, x1, y1;
} fpvos_area;

static inline fpvos_area fpvos_area_clip(fpvos_area a) {
    if (a.x0 < 0) a.x0 = 0;
    if (a.y0 < 0) a.y0 = 0;
    if (a.x1 > FPVOS_INK_W) a.x1 = FPVOS_INK_W;
    if (a.y1 > FPVOS_INK_H) a.y1 = FPVOS_INK_H;
    if (a.x0 >= a.x1 || a.y0 >= a.y1) a = (fpvos_area){ 0, 0, 0, 0 };
    return a;
}

static inline int fpvos_area_meets(fpvos_area a, fpvos_area b) {
    return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1;
}

/* 1: all of `in` is within `a` */
static inline int fpvos_area_holds(fpvos_area a, fpvos_area in) {
    return in.x0 >= in.x1 || (in.x0 >= a.x0 && in.y0 >= a.y0 && in.x1 <= a.x1 && in.y1 <= a.y1);
}

static inline void fpvos_ink_area(fpvos_ink *k, fpvos_area a) {
    for (int y = a.y0; y < a.y1; y++) fpvos_ink_add(k, y, a.x0, a.x1);
}

/* an area of the screen into `kept`, which has room for it (row after row), and back */
static inline void fpvos_area_keep(uint32_t *kept, const uint32_t *px, fpvos_area a) {
    const size_t w = (size_t)(a.x1 - a.x0);
    for (int y = a.y0; y < a.y1; y++, kept += w) memcpy(kept, px + y * FPVOS_INK_W + a.x0, w * 4u);
}
static inline void fpvos_area_put(uint32_t *px, const uint32_t *kept, fpvos_area a) {
    const size_t w = (size_t)(a.x1 - a.x0);
    for (int y = a.y0; y < a.y1; y++, kept += w) memcpy(px + y * FPVOS_INK_W + a.x0, kept, w * 4u);
}

/* What fpvos_compose() makes of `fixed`, for that area only; right only while no panel is shown (`c->panels` is empty). */
static inline void fpvos_compose_area(fpvos_composed *c, uint32_t *out, const uint32_t *fixed, fpvos_area a, fpvos_ink *dirty) {
    if (a.x0 >= a.x1) return;
    for (int y = a.y0; y < a.y1; y++)
        memcpy(out + y * FPVOS_INK_W + a.x0, fixed + y * FPVOS_INK_W + a.x0, (size_t)(a.x1 - a.x0) * 4u);
    fpvos_ink_area(dirty, a);
    fpvos_ink_area(&c->ink, a);
}

static inline void fpvos_compose(fpvos_composed *c, uint32_t *out, const fpvos_panels *p, const uint32_t *fixed,
                                 const fpvos_ink *fixed_ink, int ox, int oy, int whole, fpvos_ink *dirty) {
    fpvos_ink now;
    c->grounded = 0;
    fpvos_ink_reset(&now);
    fpvos_panels_put(NULL, &now, p, ox, oy);
    if (whole) {
        *dirty = c->ink;
        fpvos_ink_or(dirty, fixed_ink);
    } else *dirty = c->panels;
    fpvos_ink_or(dirty, &now);
    if (!p->on[0] && !p->on[1]) { /* only `fixed`, which is clear outside its ink */
        fpvos_ink_copy(out, fixed, dirty);
        c->panels = now;
        c->ink = *fixed_ink;
        return;
    }
    fpvos_ink_clear(out, dirty);
    fpvos_panels_put(out, NULL, p, ox, oy);
    for (int y = 0; y < FPVOS_INK_H; y++)
        for (int s = 0; s < 2; s++) {
            const int a = dirty->from[y][s] > fixed_ink->from[y][s] ? dirty->from[y][s] : fixed_ink->from[y][s];
            const int b = dirty->to[y][s] < fixed_ink->to[y][s] ? dirty->to[y][s] : fixed_ink->to[y][s];
            for (int x = a; x < b; x++) {
                const uint32_t f = fixed[y * FPVOS_INK_W + x];
                if (f) out[y * FPVOS_INK_W + x] = fpvos_over(f, out[y * FPVOS_INK_W + x]);
            }
        }
    c->panels = now;
    c->ink = *fixed_ink;
    fpvos_ink_or(&c->ink, &now);
}

/* n pixels of f, straight alpha, over those of a solid ground; half: 127 rounds to the nearest, 0 down. A form the compiler takes many of at once. */
static inline void fpvos_over_solid(uint32_t *restrict out, const uint32_t *restrict f, int n, uint32_t half) {
    for (int i = 0; i < n; i++) {
        const uint32_t p = f[i], g = out[i], a = p >> 24, b = 255u - a;
        const uint32_t x = (p >> 16 & 255u) * a + (g >> 16 & 255u) * b + half + 1u, y = (p >> 8 & 255u) * a + (g >> 8 & 255u) * b + half + 1u,
                       z = (p & 255u) * a + (g & 255u) * b + half + 1u; /* / 255: (v + (v >> 8)) >> 8 of one more */
        out[i] = 0xff000000u | (x + (x >> 8)) >> 8 << 16 | (y + (y >> 8)) >> 8 << 8 | (z + (z >> 8)) >> 8;
    }
}

/*
 * `out` = a solid ground, the panels (not moved) over it and `fixed` over them: only where that changed, as the ground
 * is all of the screen. `redrawn`: the panels and `fixed` have been drawn anew, `fixed_was` is where the last one had
 * something. `dirty` comes with what else is to be done again, and goes back as all that was written.
 */
static inline void fpvos_compose_ground(fpvos_composed *c, uint32_t *out, const uint32_t *ground, const fpvos_panels *p, const uint32_t *fixed,
                                        const fpvos_ink *fixed_ink, const fpvos_ink *fixed_was, int redrawn, fpvos_ink *dirty) {
    const int rows = p->rows ? p->rows : FPVOS_INK_H - p->y0, stride = FPVOS_INK_W + 2 * p->mx;
    if (!c->grounded) fpvos_ink_full(dirty);
    if (redrawn) {
        fpvos_ink now;
        fpvos_ink_reset(&now);
        fpvos_panels_put(NULL, &now, p, 0, 0);
        for (int side = 0; side < 2; side++) { /* each panel keeps to its half */
            const int all = p->on[side] != c->on[side] || p->dy[side] != c->dy[side];
            for (int y = 0; y < FPVOS_INK_H; y++) {
                const int r = y - p->y0 - p->dy[side];
                if (!all && (r < 0 || r >= rows || !p->fresh[side][r])) continue;
                fpvos_ink_add(dirty, y, now.from[y][side], now.to[y][side]);
                fpvos_ink_add(dirty, y, c->panels.from[y][side], c->panels.to[y][side]);
            }
            c->on[side] = p->on[side], c->dy[side] = p->dy[side];
        }
        fpvos_ink_or(dirty, fixed_ink);
        fpvos_ink_or(dirty, fixed_was);
        c->panels = now;
    }
    for (int y = 0; y < FPVOS_INK_H; y++)
        for (int s = 0; s < 2; s++) {
            const int from = dirty->from[y][s], to = dirty->to[y][s];
            if (from >= to) continue;
            uint32_t *const row = out + y * FPVOS_INK_W;
            memcpy(row + from, ground + y * FPVOS_INK_W + from, (size_t)(to - from) * 4u);
            const int r = y - p->y0 - p->dy[s];
            if (p->on[s] && r >= 0 && r < rows) {
                const int a = from > p->from[s][r] ? from : p->from[s][r], b = to < p->to[s][r] ? to : p->to[s][r];
                if (a < b) fpvos_over_solid(row + a, p->px + r * stride + p->mx + a, b - a, 0u);
            }
            const int a = from > fixed_ink->from[y][s] ? from : fixed_ink->from[y][s], b = to < fixed_ink->to[y][s] ? to : fixed_ink->to[y][s];
            if (a < b) fpvos_over_solid(row + a, fixed + y * FPVOS_INK_W + a, b - a, 127u);
        }
    fpvos_ink_full(&c->ink);
    c->grounded = 1;
}

#endif /* FPVOS_LAYERS_INCLUDED */
