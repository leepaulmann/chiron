// The game's Texture class: the polygon fills that draw the terrain textures
// of the map, and the edge set-up they share. Reimplemented from terranx.exe
// 2.0's disassembly; the class is called Texture in OpenSMACX
// (GPL-3.0-or-later), which names the functions but has none of the logic.
//
// A fill takes a polygon (x, y pairs), the texture's own (u, v) pair for each
// corner, and draws it on a buffer one row at a time. The polygon is walked
// down the page by two edges, the left one (direction -1) and the right one
// (+1), each set up by setup_edge (or setup_edge_gouraud, which also carries
// a shading value) as a start and a step for u, v and x, with x walked like
// a line (a whole step and an error term). A row is then a span from the left
// edge to the right with a step for u and v (and shading) worked out by the
// FPU, in 16.16 fixed point. Sixteen versions of the fill exist that the game
// calls (and a second family that nothing calls, described further down), which differ
// in
//   how the texture is read    wrapping at 256 by 256 (the two plain "trans"
//                              fills), or from a texture of any width, one
//                              texel offset at a time from a table of two
//                              steps (whole, and whole plus a row);
//   what is done to a pixel    copy; copy but for a key colour; add a shading
//                              value; a shading value on a key; look the
//                              pixel up in a table (mask_dest) or two
//                              (coast); fill with a colour;
//   whether alternate rows are solid ("dither": the odd rows are textured,
//                              the even ones a plain colour or a silhouette).
// All of them keep their working values in globals, which the originals
// leave behind; those are written here too (named by address below), so a
// later call that reads a stale one, or a check that compares them, sees the
// same. The one thing left out is the stack pointer the loops save in
// 0x9bb4ac: a loop's counter lives in esp, and the original keeps the real
// one there to put back.
//
// Quirks of the originals that are reproduced:
//   - the two wrapping fills draw one pixel more than the other fills do (a
//     row is A.x to B.x inclusive), which on the right edge of the clip is
//     one pixel past it;
//   - the wrapping fills address the texture as (data & 0xffff0000) | v << 8 |
//     (data's low byte + u) & 0xff: the texture must be 64 KB aligned;
//   - draw_3 (the dithered fill with shading) reloads a texel before it moves
//     on, so each pixel is drawn from the previous pixel's texel;
//   - draw's shading test is a signed byte compare against the threshold;
//   - mask_dest does not interpolate or clip the shading value, and reads
//     the pointer to the shading array that the last fill that set it left
//     (its own edges are set up with that array);
//   - an early exit in mask_dest, coast and coast_2 unlocks a buffer it never
//     locked.
// The FPU is the original's: finit, then single precision and truncation,
// and finit again at the end, so what the original leaves in the control
// word is left here too.
//
// DirectDraw buffers, and buffers with no pixels, go to the original (which
// locks the surface through its methods).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shadow.h"
#include "texlayer.h"
#include "texture.h"

extern struct hook_module texture_module;
#define TEXTURE (&texture_module)

typedef struct game_texture tex_t;
typedef struct game_buffer buf_t;

// The scratch: a word, an int, a byte or a short at the game's address.
#define S8 (game_tex_scratch)
#define T(a) (*(uint32_t *)(S8 + ((a)-0x9bb490)))
#define TI(a) (*(int32_t *)(S8 + ((a)-0x9bb490)))
#define TB(a) (*(uint8_t *)(S8 + ((a)-0x9bb490)))
#define TW(a) (*(uint16_t *)(S8 + ((a)-0x9bb490)))
// 0x6972c4, 0x6972c8: the two steps; 0x6972cc, 0x6972d0: the limits of the shading values.
#define TBL(i) (game_tex_tbl[i])
#define P32(p) ((uint32_t)(uintptr_t)(p))
#define PTR(v) ((uint8_t *)(uintptr_t)(uint32_t)(v))

// The scratch addresses by what they hold, for the reader of the disassembly.
//   9bb490 uv table     9bb498 shading (edge, then span)   9bb49c buffer pitch
//   9bb4a4 saved edx    9bb4a8 texture pitch               9bb4b0 corner count
//   9bb4b4 lowest corner (index)                           9bb4c0 unused copy of texture height
//   9bb4c4, 9bb530, 9bb4f0 right edge u, v, x of the row   9bb4f8, 9bb53c, 9bb4cc left edge u, v, x
//   9bb4c8 v step       9bb4e4 u step      9bb52c shading step (16 bits)
//   9bb4d0 parity of the row   9bb4dc, 9bb534 clip left, right  9bb4e0 clip top (then its row pointer)
//   9bb4ec buffer pixels  9bb4f4 points table  9bb4fc shading table  9bb504 texel of the row start
//   9bb508 row pointer    9bb50c texture pitch (copy)  9bb514 key colour or threshold
//   9bb528 v step as the low half of a word   9bb538 clip bottom (then its row pointer)
//   9bb544 texture data   9bb550 mask table   9bb554 coast texture data  9bb558 its texel of the row start
//   9bb564 second table (mask_dest)   9bb494 colour (a byte)   9bb548 the key colour the caller set

static inline void finit(void) { __asm__ volatile("finit" ::: "memory"); }

// The buffer's lock, the way the original counts it for a DIB.
static inline void lock_dib(buf_t *b) {
    b->base = b->bits;
    b->locks++;
}
static inline void unlock_dib(buf_t *b) {
    if (--b->locks <= 0) b->base = NULL, b->locks = 0;
}

// A buffer the fills draw on themselves: a DIB with pixels.
#define NEEDS_ORIG(b) (!(b) || (b)->dd || !(b)->bits)

SHADOW_DECLARE_T(void, texture_draw_trans, (tex_t * t, buf_t *b, const int32_t *pts, int n, const int32_t *uv))
SHADOW_DECLARE_T(void, texture_draw_trans_2, (tex_t * t, buf_t *b, const int32_t *pts, int big))
SHADOW_DECLARE_T(void, texture_draw_trans_3, (tex_t * t, buf_t *b, const int32_t *pts, int big))
SHADOW_DECLARE_T(void, texture_draw_upper_threshold_trans, (tex_t * t, buf_t *b, const int32_t *pts, int n, const int32_t *uv))
SHADOW_DECLARE_T(void, texture_draw, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr))
SHADOW_DECLARE_T(void, texture_draw_2, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv))
SHADOW_DECLARE_T(void, texture_draw_trans_4, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv))
SHADOW_DECLARE_T(void, texture_draw_mask_dest, (tex_t * t, buf_t *b, const int32_t *pts, const uint8_t *mask, const uint8_t *table, int n, const int32_t *uv))
SHADOW_DECLARE_T(void, texture_draw_coast, (tex_t * t, buf_t *b, const int32_t *pts, const int32_t *z, const tex_t *over, const uint8_t *table, int n, const int32_t *uv))
SHADOW_DECLARE_T(void, texture_draw_trans_5, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int color))
SHADOW_DECLARE_T(void, texture_draw_3, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int color))
SHADOW_DECLARE_T(void, texture_draw_trans_6, (tex_t * t, buf_t *b, const int32_t *pts, int n, const int32_t *uv, int color))
SHADOW_DECLARE_T(void, texture_draw_upper_threshold_trans_2, (tex_t * t, buf_t *b, const int32_t *pts, int n, const int32_t *uv, int color))
SHADOW_DECLARE_T(void, texture_draw_coast_2, (tex_t * t, buf_t *b, const int32_t *pts, const int32_t *z, const tex_t *over, const uint8_t *table, int n, const int32_t *uv, int color))
SHADOW_DECLARE_T(void *, texture_ctor, (tex_t * t))
SHADOW_DECLARE_T(void, texture_dtor, (tex_t * t))
SHADOW_DECLARE_T(void, texture_close, (tex_t * t))
SHADOW_DECLARE_T(int, texture_extract_2, (tex_t * t, buf_t *b, int x, int y, int w, int h, void *pool))
SHADOW_DECLARE_T(int, texture_extract, (tex_t * t, buf_t *b, const int32_t *rect, void *unused))
SHADOW_DECLARE(int, texture_quad, (buf_t * b, const int32_t *pts, const int32_t *z))
SHADOW_DECLARE(int, texture_quad_edge, (int32_t * e, int idx))
SHADOW_DECLARE_T(void, texture_draw_4, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr, int color))
SHADOW_DECLARE_T(void, texture_wrap_shade_key, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int big))
SHADOW_DECLARE_T(void, texture_wrap_shade, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int big))
SHADOW_DECLARE_T(void, texture_wrap_coast, (tex_t * t, buf_t *b, const int32_t *pts, const tex_t *over, const uint8_t *table, int n, const int32_t *uv))
SHADOW_DECLARE_T(void, texture_wrap_coast_own, (tex_t * t, buf_t *b, const int32_t *pts, const tex_t *over, const uint8_t *table, int big))
SHADOW_DECLARE_T(void, texture_wrap_coast_2, (tex_t * t, buf_t *b, const int32_t *pts, const tex_t *over, const uint8_t *table, int n, const int32_t *uv, int color))
SHADOW_DECLARE_T(void, texture_wrap_coast_shade, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int big))
SHADOW_DECLARE_T(void, texture_wrap_coast_dark, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int n, const int32_t *uv, int thr, const uint8_t *table2))
SHADOW_DECLARE_T(void, texture_wrap_coast_dark_2, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int n, const int32_t *uv, int thr, const uint8_t *table2, int color))
SHADOW_DECLARE_T(void, texture_rows_coast, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, const uint8_t *words, int big))
SHADOW_DECLARE_T(void, texture_cwrap_key, (tex_t * t, buf_t *b, const int32_t *pts, int n, const int32_t *uv, uint8_t *cache))
SHADOW_DECLARE_T(void, texture_cwrap_shade_key, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache))
SHADOW_DECLARE_T(void, texture_cwrap_shade_key_2, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache))
SHADOW_DECLARE_T(void, texture_cwrap_coast, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int n, const int32_t *uv, uint8_t *cache))
SHADOW_DECLARE_T(void, texture_cwrap_thr, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr, uint8_t *cache))

// ---- Edges ------------------------------------------------------------------------

// A fixed-point divide: a / b with a 16.16 result. (The original divides a 64-bit a << 16, and faults when the answer does not fit.)
static int32_t fixdiv(int32_t a, int32_t b) {
    if (b == 0) return 0;
    return (int32_t)(((int64_t)a * 65536) / b);
}
static inline int32_t shl16(int32_t v) { return (int32_t)((uint32_t)v << 16); }

// An edge: dir (+1 right, -1 left), rows left, the corner it ends at, then u, v,
// their steps, x and its step (a whole part, the sign of an extra step, the
// error term and what it grows by, and the rows it is spread over), and for
// the shaded edges the shading and its step.
struct edge {
    int32_t dir, rows, next, u, v, du, dv, x, dxq, xstep, err, rem, den, z, dz;
};
_Static_assert(sizeof(struct edge) == 0x3c, "edge");

// Walks from corner idx in the edge's direction (round the polygon, from the
// last corner to the first and back) to the first corner lower than this one,
// and sets up the edge for it. Edges that go up, and all the way to the lowest corner, are
// no edge: 0.
static int edge_setup_bias(int32_t *e, int idx, int gouraud, int32_t bias) {
    int32_t maxidx = TI(0x9bb4b4);
    if (idx == maxidx) return 0;
    const int32_t *pts = (const int32_t *)PTR(T(0x9bb4f4));
    const int32_t *uv = (const int32_t *)PTR(T(0x9bb490));
    int edi;
    int32_t dy;
    for (;;) {
        edi = idx + e[0];
        int last = TI(0x9bb4b0) - 1;
        if (edi > last)
            edi = 0;
        else if (edi < 0)
            edi = last;
        dy = pts[edi * 2 + 1] - pts[idx * 2 + 1];
        e[1] = dy;
        if (dy != 0) break;
        idx = edi;
        if (edi == maxidx) return 0;
    }
    if (dy < 0) return 0;
    e[2] = edi;
    int32_t dy16 = shl16(dy);
    e[3] = shl16(uv[idx * 2]) + bias;
    e[4] = shl16(uv[idx * 2 + 1]) + bias;
    e[5] = fixdiv(shl16(uv[edi * 2]) - e[3], dy16);
    e[6] = fixdiv(shl16(uv[edi * 2 + 1]) - e[4], dy16);
    e[7] = pts[idx * 2];
    int32_t dx = pts[edi * 2] - pts[idx * 2];
    // The plain one divides the magnitude and negates, the shaded one divides
    // the signed value: the same answer.
    e[8] = dx / dy;
    if (dx < 0) {
        e[9] = -1;
        e[10] = 1 - dy;
        dx = -dx;
    } else {
        e[9] = 1;
        e[10] = 0;
    }
    e[11] = dx % dy;
    e[12] = dy;
    if (gouraud) {
        const int32_t *z = (const int32_t *)PTR(T(0x9bb4fc));
        e[13] = shl16(z[idx]);
        e[14] = fixdiv(shl16(z[edi]) - e[13], dy16);
    }
    return 1;
}
// The plain set-up has no half-pixel bias; the shaded one adds half a texel to u and v (but for
// the second copy of it, setup_edge_gouraud_2).
static int edge_setup(int32_t *e, int idx, int gouraud) { return edge_setup_bias(e, idx, gouraud, gouraud ? 0x8000 : 0); }
int texture_setup_edge(int32_t *e, int idx) { return edge_setup(e, idx, 0); }
int texture_setup_edge_gouraud(int32_t *e, int idx) { return edge_setup(e, idx, 1); }

// One row down an edge.
static inline void edge_step(struct edge *e, int gouraud) {
    e->u = (int32_t)((uint32_t)e->u + (uint32_t)e->du);
    e->v = (int32_t)((uint32_t)e->v + (uint32_t)e->dv);
    if (gouraud) e->z = (int32_t)((uint32_t)e->z + (uint32_t)e->dz);
    e->x = (int32_t)((uint32_t)e->x + (uint32_t)e->dxq);
    e->err = (int32_t)((uint32_t)e->err + (uint32_t)e->rem);
    if (e->err > 0) {
        e->x = (int32_t)((uint32_t)e->x + (uint32_t)e->xstep);
        e->err = (int32_t)((uint32_t)e->err - (uint32_t)e->den);
    }
}

// ---- The FPU ----------------------------------------------------------------------

// What the originals keep on the FPU stack between rows: the width of the
// span (in 16.16) and what u, v and the shading change by across it.
struct pend {
    int32_t w, du, dv, dz;
};

// Divides the changes by the width and scales them to the 16.16 steps, in
// the original's FPU state (what finit leaves, with single precision and
// truncation set): du and dv by 65536 and, for the shaded fills, dz by 256
// kept in 16 bits.
static inline void fpu_steps(const struct pend *p, int shaded) {
    static const float k65536 = 65536.0f, k256 = 256.0f;
    static const uint16_t cw = 0x0c7f;  // 0x037f, with the precision cleared to single and rounding set to truncate
    int32_t w = p->w, u = p->du, v = p->dv, z = p->dz;
    uint32_t *ou = &T(0x9bb4e4), *ov = &T(0x9bb4c8);
    uint16_t *oz = &TW(0x9bb52c);
    if (!shaded) {
        __asm__ volatile("fldcw %[cw]\n\t"
                         "fld1\n\t"
                         "fildl %[v]\n\t"
                         "fildl %[u]\n\t"
                         "fildl %[w]\n\t"
                         "fdivr %%st(3), %%st\n\t"
                         "fmul %%st, %%st(1)\n\t"
                         "fmulp %%st, %%st(2)\n\t"
                         "fmuls %[k]\n\t"
                         "fistpl %[ou]\n\t"
                         "fmuls %[k]\n\t"
                         "fistpl %[ov]\n\t"
                         "fstp %%st(0)\n\t"
                         : [ou] "=m"(*ou), [ov] "=m"(*ov)
                         : [cw] "m"(cw), [v] "m"(v), [u] "m"(u), [w] "m"(w), [k] "m"(k65536)
                         : "memory", "st", "st(1)", "st(2)", "st(3)", "st(4)");
    } else {
        __asm__ volatile("fldcw %[cw]\n\t"
                         "fld1\n\t"
                         "fildl %[z]\n\t"
                         "fildl %[v]\n\t"
                         "fildl %[u]\n\t"
                         "fildl %[w]\n\t"
                         "fdivr %%st(4), %%st\n\t"
                         "fmul %%st, %%st(1)\n\t"
                         "fmul %%st, %%st(2)\n\t"
                         "fmulp %%st, %%st(3)\n\t"
                         "fmuls %[k]\n\t"
                         "fistpl %[ou]\n\t"
                         "fmuls %[k]\n\t"
                         "fistpl %[ov]\n\t"
                         "fmuls %[k2]\n\t"
                         "fistps %[oz]\n\t"
                         "fstp %%st(0)\n\t"
                         : [ou] "=m"(*ou), [ov] "=m"(*ov), [oz] "=m"(*oz)
                         : [cw] "m"(cw), [z] "m"(z), [v] "m"(v), [u] "m"(u), [w] "m"(w), [k] "m"(k65536), [k2] "m"(k256)
                         : "memory", "st", "st(1)", "st(2)", "st(3)", "st(4)", "st(5)");
    }
}

// ---- The fill ---------------------------------------------------------------------

enum loop { LP_WRAP, LP_KEY, LP_SHADE_THR, LP_SHADE, LP_SHADE_DELAY, LP_SHADE_KEY, LP_MASK, LP_COAST };
enum even { EV_NONE, EV_FILL_EARLY, EV_FILL, EV_SIL_KEY, EV_SIL_MASK };
struct variant {
    uint8_t gouraud;    // edges with a shading value (and the FPU works it out)
    uint8_t zclip;      // the shading value is moved on to where the clip cuts a row, and halved into a 16-bit
    uint8_t ready;      // gives up if the texture's ready word is 0
    uint8_t loop;       // what an odd row (or any row) does
    uint8_t dither;     // rows alternate
    uint8_t even;       // what an even row does
};
static const struct variant V_TRANS = {0, 0, 1, LP_WRAP, 0, EV_NONE};
static const struct variant V_TRANS_3 = {0, 0, 0, LP_KEY, 0, EV_NONE};
static const struct variant V_UTT_2 = {0, 0, 0, LP_KEY, 1, EV_SIL_KEY};
static const struct variant V_DRAW = {1, 1, 0, LP_SHADE_THR, 0, EV_NONE};
static const struct variant V_DRAW_2 = {1, 1, 0, LP_SHADE, 0, EV_NONE};
static const struct variant V_TRANS_4 = {1, 1, 0, LP_SHADE_KEY, 0, EV_NONE};
static const struct variant V_MASK = {1, 0, 0, LP_MASK, 0, EV_NONE};
static const struct variant V_COAST = {1, 1, 0, LP_COAST, 0, EV_NONE};
static const struct variant V_TRANS_5 = {1, 1, 0, LP_SHADE_KEY, 1, EV_SIL_KEY};
static const struct variant V_DRAW_3 = {1, 1, 0, LP_SHADE_DELAY, 1, EV_FILL_EARLY};
static const struct variant V_COAST_2 = {1, 1, 0, LP_COAST, 1, EV_SIL_MASK};
static const struct variant V_DRAW_4 = {1, 1, 0, LP_SHADE_THR, 1, EV_FILL};

#define TEXB(i) (*(const uint8_t *)PTR(ebx + (uint32_t)(i)))

// A row of a texture that wraps: the pixels from A.x to B.x inclusive.
static void row_wrap(int32_t count, uint32_t dst) {
    uint32_t ebx = T(0x9bb544);
    ebx = (ebx & ~0xff00u) | (((T(0x9bb53c) >> 16) & 0xff) << 8);
    ebx = (ebx & ~0xffu) | ((ebx + ((T(0x9bb4f8) >> 16) & 0xff)) & 0xff);
    uint32_t u_frac = T(0x9bb4f8) << 16, step_u = T(0x9bb4e4) << 16;
    uint32_t v_frac = T(0x9bb53c) << 16, step_v = T(0x9bb4c8) << 16;
    uint8_t dl = (T(0x9bb4e4) >> 16) & 0xff, dh = (T(0x9bb4c8) >> 16) & 0xff;
    int32_t ecx = (int32_t)((uint32_t)count & 0xffff);
    uint8_t *edi = PTR(dst);
    do {
        uint8_t al = *PTR(ebx);
        uint32_t t = u_frac + step_u;
        unsigned c1 = t < u_frac;
        u_frac = t;
        *edi = al;
        uint32_t bl = (ebx & 0xff) + dl + c1;
        ebx = (ebx & ~0xffu) | (bl & 0xff);
        t = v_frac + step_v;
        unsigned c3 = t < v_frac;
        v_frac = t;
        uint32_t bh = ((ebx >> 8) & 0xff) + dh + c3;
        ebx = (ebx & ~0xff00u) | ((bh & 0xff) << 8);
        edi++;
    } while (--ecx >= 0);
}

// A row of a texture of any width.
static void row_linear(const struct variant *V, int32_t count, uint32_t dst) {
    int odd = V->dither ? (int)(T(0x9bb4d0) & 1) : 1;
    int loop = odd ? V->loop : -1;
    uint8_t *edi = PTR(dst);
    if (V->even == EV_FILL_EARLY && !odd) {  // draw_3: no texture reads at all
        uint8_t c = TB(0x9bb494);
        for (int32_t i = count; i != 0; i--) *edi++ = c;
        return;
    }
    // The texel the row starts at.
    uint32_t ebx = T(0x9bb544) + T(0x9bb4a8) * ((T(0x9bb53c) >> 16) & 0xffff) + ((T(0x9bb4f8) >> 16) & 0xffff);
    T(0x9bb504) = ebx;
    if (V->loop == LP_COAST) T(0x9bb558) = T(0x9bb554) + (ebx - T(0x9bb544));
    if (V->zclip) TI(0x9bb498) = TI(0x9bb498) >> 8;
    int32_t steps = (int32_t)((uint32_t)(TI(0x9bb4c8) >> 16) * T(0x9bb4a8) + (uint32_t)(TI(0x9bb4e4) >> 16));
    TBL(1) = steps;
    TBL(0) = (int32_t)((uint32_t)steps + T(0x9bb4a8));
    T(0x9bb528) = (T(0x9bb4c8) & 0xffff) << 16;
    const uint32_t vstep = T(0x9bb528);
    uint32_t edx = ((T(0x9bb53c) & 0xffff) << 16) | (T(0x9bb4e4) & 0xffff);
    const uint32_t dxlow = edx & 0xffff;
    uint32_t sp = ((uint32_t)(count - 1) << 16) | (T(0x9bb4f8) & 0xffff);  // the u fraction and, in the top half, the count
    int32_t esi = 0;
    const uint8_t ah = TB(0x9bb514);
    const uint8_t cl = TB(0x9bb494);
    const uint16_t dz = TW(0x9bb52c);
    uint16_t cx = (uint16_t)T(0x9bb498);
    const uint8_t *mask = PTR(T(0x9bb550));
    uint8_t al = TEXB(esi);
    int32_t ebp;
    unsigned cu;

#define VADV()                         \
    do {                               \
        uint32_t t_ = edx + vstep;     \
        ebp = t_ < edx;                \
        edx = t_;                      \
    } while (0)
#define STEP()                                                  \
    do {                                                        \
        uint32_t s_ = (sp & 0xffff) + dxlow;                    \
        cu = s_ >> 16;                                          \
        sp = (sp & 0xffff0000u) | (s_ & 0xffff);                \
        esi += (ebp ? TBL(0) : TBL(1)) + (int32_t)cu;           \
    } while (0)
#define MORE() (!((sp -= 0x10000) & 0x80000000u))
#define CH ((uint8_t)(cx >> 8))

    if (loop == -1) {  // an even row
        switch (V->even) {
        case EV_FILL:
            al = cl;
            do {
                VADV();
                *edi = al;
                STEP();
                edi++;
            } while (MORE());
            break;
        case EV_SIL_KEY:
            do {
                VADV();
                if (al != ah) *edi = cl;
                STEP();
                edi++;
                al = TEXB(esi);
            } while (MORE());
            break;
        case EV_SIL_MASK: {
            const uint8_t *over = PTR(T(0x9bb558));
            do {
                T(0x9bb4a4) = edx;
                uint8_t m = mask[over[esi]];
                if (m != 0) *edi = cl;
                VADV();
                STEP();
                edi++;
                al = TEXB(esi);
            } while (MORE());
            break;
        }
        default: break;
        }
        return;
    }
    switch (loop) {
    case LP_KEY:
        do {
            VADV();
            if (al != ah) *edi = al;
            STEP();
            edi++;
            al = TEXB(esi);
        } while (MORE());
        break;
    case LP_SHADE_THR:
        do {
            uint8_t a = (uint8_t)(al + CH);
            VADV();
            if ((int8_t)CH < (int8_t)ah) *edi = a;
            STEP();
            cx = (uint16_t)(cx + dz);
            edi++;
            al = TEXB(esi);
        } while (MORE());
        break;
    case LP_SHADE:
        do {
            uint8_t a = (uint8_t)(al + CH);
            VADV();
            *edi = a;
            cx = (uint16_t)(cx + dz);
            STEP();
            edi++;
            al = TEXB(esi);
        } while (MORE());
        break;
    case LP_SHADE_DELAY:  // the texel is read before the step: each pixel is drawn from the one before's
        do {
            uint8_t a = (uint8_t)(al + CH);
            VADV();
            *edi = a;
            cx = (uint16_t)(cx + dz);
            al = TEXB(esi);
            STEP();
            edi++;
        } while (MORE());
        break;
    case LP_SHADE_KEY:
        do {
            VADV();
            if (al != ah) *edi = (uint8_t)(al + CH);
            cx = (uint16_t)(cx + dz);
            STEP();
            edi++;
            al = TEXB(esi);
        } while (MORE());
        break;
    case LP_MASK: {
        const uint8_t *table = PTR(T(0x9bb564));
        do {
            T(0x9bb4a4) = edx;
            uint8_t m = mask[al];
            if (m != 0) *edi = table[((uint32_t)(uint8_t)(m - 1) << 8) + *edi];
            VADV();
            STEP();
            edi++;
            al = TEXB(esi);
        } while (MORE());
        break;
    }
    case LP_COAST: {
        const uint8_t *over = PTR(T(0x9bb558));
        do {
            T(0x9bb4a4) = edx;
            uint8_t m = mask[over[esi]];
            if (m != 0) *edi = m == 1 ? (uint8_t)(al + CH) : m;
            cx = (uint16_t)(cx + dz);
            VADV();
            STEP();
            edi++;
            al = TEXB(esi);
        } while (MORE());
        break;
    }
    default: break;
    }
#undef VADV
#undef STEP
#undef MORE
#undef CH
}

// One row: the part of the span that the clip leaves.
static void draw_row(const struct variant *V) {
    int32_t bx = TI(0x9bb4f0), ax = TI(0x9bb4cc);
    int32_t left = TI(0x9bb4dc), right = TI(0x9bb534);
    if (bx <= left) return;
    if (ax >= right) return;
    if (bx <= ax) return;  // (sub and jle: a signed comparison, whatever the difference wraps to)
    int32_t eb = bx < right ? bx : right;
    int32_t ea = ax;
    if (ea < left) {
        // Starts left of the clip: u, v and the shading move on by the part that is cut.
        int32_t cut = shl16(left - ea);
        T(0x9bb4f8) += (uint32_t)(int32_t)(((int64_t)TI(0x9bb4e4) * cut) >> 16);
        T(0x9bb53c) += (uint32_t)(int32_t)(((int64_t)TI(0x9bb4c8) * cut) >> 16);
        if (V->zclip) T(0x9bb498) += (uint32_t)(int32_t)(((int64_t)TW(0x9bb52c) * cut) >> 8);
        ea = left;
        TI(0x9bb4cc) = left;
    }
    int32_t count = eb - ea;
    uint32_t dst = T(0x9bb508) + T(0x9bb4cc);
    if (V->loop == LP_WRAP)
        row_wrap(count, dst);
    else
        row_linear(V, count, dst);
}

// The fill, from the clip rectangle on. Everything else was set by the caller, in the scratch.
static void poly(const struct variant *V, buf_t *b, tex_t *t) {
    T(0x9bb534) = (uint32_t)b->clip[2];
    T(0x9bb4dc) = (uint32_t)b->clip[0];
    T(0x9bb538) = (uint32_t)b->clip[3];
    T(0x9bb4e0) = (uint32_t)b->clip[1];
    int32_t n = TI(0x9bb4b0);
    if (n <= 0) return;
    const int32_t *pts = (const int32_t *)PTR(T(0x9bb4f4));
    int32_t miny = 0x7fff, maxy = (int32_t)0xffff8003;
    int minidx = 0;
    for (int i = 0; i < n; i++) {
        int32_t y = pts[i * 2 + 1];
        if (y < miny) miny = y, minidx = i;
        if (y > maxy) maxy = y, TI(0x9bb4b4) = i;
    }
    if (miny >= maxy) return;
    uint32_t pitch = T(0x9bb49c), base = T(0x9bb4ec);
    T(0x9bb508) = base + (uint32_t)miny * pitch;
    T(0x9bb538) = base + T(0x9bb538) * pitch;
    T(0x9bb4e0) = base + T(0x9bb4e0) * pitch;
    if (V->dither) T(0x9bb4d0) = (uint32_t)miny & 1;
    struct edge A, B;
    int (*setup)(int32_t *, int) = V->gouraud ? texture_setup_edge_gouraud : texture_setup_edge;
    A.dir = -1;
    if (!setup(&A.dir, minidx)) return;
    B.dir = 1;
    if (!setup(&B.dir, minidx)) return;
    if (V->ready && !t->ready) return;

    struct pend pd = {0, 0, 0, 0};
    int32_t wcur = shl16(B.x - A.x);
#define CAPTURE()                                                \
    do {                                                         \
        wcur = shl16(B.x - A.x);                                 \
        if (wcur > 0) {                                          \
            pd.w = wcur;                                         \
            pd.du = (int32_t)((uint32_t)B.u - (uint32_t)A.u);    \
            pd.dv = (int32_t)((uint32_t)B.v - (uint32_t)A.v);    \
            pd.dz = (int32_t)((uint32_t)B.z - (uint32_t)A.z);    \
        }                                                        \
    } while (0)
    CAPTURE();
    if (TI(0x9bb508) >= TI(0x9bb538)) return;
    int done = 0;
    for (;;) {
        T(0x9bb4c4) = (uint32_t)B.u;
        T(0x9bb530) = (uint32_t)B.v;
        T(0x9bb4f0) = (uint32_t)B.x;
        T(0x9bb4f8) = (uint32_t)A.u;
        T(0x9bb53c) = (uint32_t)A.v;
        T(0x9bb4cc) = (uint32_t)A.x;
        if (V->gouraud) T(0x9bb498) = (uint32_t)A.z;
        if (--A.rows == 0) {
            if (!setup(&A.dir, A.next)) done = 1;
        } else {
            edge_step(&A, V->gouraud);
        }
        if (--B.rows == 0) {
            if (!setup(&B.dir, B.next)) done = 1;
        } else {
            edge_step(&B, V->gouraud);
        }
        if (wcur > 0) fpu_steps(&pd, V->gouraud);
        CAPTURE();
        if (TI(0x9bb508) >= TI(0x9bb538)) return;
        if (TI(0x9bb508) >= TI(0x9bb4e0)) draw_row(V);
        if (done) return;
        T(0x9bb508) += pitch;
        if (V->dither) T(0x9bb4d0)++;
    }
#undef CAPTURE
}

// ---- The fills --------------------------------------------------------------------

// What every fill starts with, after the buffer: the lock, the FPU reset, and the table of points.
static inline void begin(buf_t *b, const int32_t *pts) {
    lock_dib(b);
    T(0x9bb4ec) = P32(b->bits);
    finit();
    (void)pts;
}
static inline void end(buf_t *b) {
    unlock_dib(b);
    finit();
}

// The shading values are cut to the limits the game keeps (-256 and 256).
static void clamp_z(int32_t *z, int n) {
    for (int i = 0; i < n; i++) {
        int32_t v = z[i];
        if (v >= TBL(3)) v = TBL(3);
        z[i] = v;
        if (v <= TBL(2)) v = TBL(2);
        z[i] = v;
    }
}

// ---- The high-resolution terrain layer --------------------------------------------

// With CHIRON_TERRAIN_HIRES the layer (win32/gdi32_terrain.c) is told about each fill on a Buffer it follows, and the
// fill is made again on the layer's plane, a copy of the Buffer at a few times its size: the same polygon with its
// corners multiplied, the same texture coordinates and shading, so the texture's finer detail shows. The scratch the
// second fill leaves is put back as the first left it, so nothing the game sees changes.
const struct texture_layer *texture_layer;
static int layer_depth;

struct lpass {
    buf_t hb;
    int32_t pts[16];
    uint8_t scratch[0x9bb570 - 0x9bb490];
    int32_t tbl[4];
};

static int layer_begin(buf_t *b, const int32_t *pts, int n) {
    if (!texture_layer || layer_depth || !pts || n <= 0 || n > 8) return 0;
    int32_t x0 = 0x7fffffff, y0 = 0x7fffffff, x1 = -0x7fffffff, y1 = -0x7fffffff;
    for (int i = 0; i < n; i++) {
        int32_t x = pts[2 * i], y = pts[2 * i + 1];
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
    }
    // The wrapping fills draw a pixel more on the right, which can be one past the clip.
    int32_t r[4] = {x0, y0, x1 + 2, y1 + 1};
    if (r[0] < b->clip[0]) r[0] = b->clip[0];
    if (r[1] < b->clip[1]) r[1] = b->clip[1];
    if (r[2] > b->clip[2] + 1) r[2] = b->clip[2] + 1;
    if (r[3] > b->clip[3]) r[3] = b->clip[3];
    return texture_layer->begin(b->bits, b->pitch, b->width, -b->neg_height, r);
}

static buf_t *layer_again(struct lpass *p, buf_t *b, const int32_t *pts, int n, int reads_dest) {
    int pitch, sc;
    int32_t clip[4];
    uint8_t *plane = texture_layer->again(reads_dest, &pitch, &sc, clip);
    if (!plane) return NULL;
    p->hb = *b;
    p->hb.bits = plane;
    p->hb.base = NULL;
    p->hb.dd = NULL;
    p->hb.locks = 0;
    p->hb.pitch = pitch;
    p->hb.width = b->width * sc;
    p->hb.neg_height = b->neg_height * sc;
    memcpy(p->hb.clip, clip, sizeof(clip));
    for (int i = 0; i < 4; i++) p->hb.full[i] = b->full[i] * sc;
    for (int i = 0; i < 2 * n; i++) p->pts[i] = pts[i] * sc;
    memcpy(p->scratch, S8, sizeof(p->scratch));
    memcpy(p->tbl, game_tex_tbl, sizeof(p->tbl));
    return &p->hb;
}

static void layer_restore(const struct lpass *p) {
    memcpy(S8, p->scratch, sizeof(p->scratch));
    memcpy(game_tex_tbl, p->tbl, sizeof(p->tbl));
}

// At the top of a fill: if the layer follows its Buffer, make the fill (CALL, on LB and LP), then again on the plane.
#define LAYERED(B, PTS, N, READS, CALL)                       \
    if (layer_begin(B, PTS, N)) {                             \
        struct lpass lp_;                                     \
        buf_t *LB = B;                                        \
        const int32_t *LP = PTS;                              \
        layer_depth++;                                        \
        CALL;                                                 \
        if ((LB = layer_again(&lp_, B, PTS, N, READS))) {     \
            LP = lp_.pts;                                     \
            CALL;                                             \
            layer_restore(&lp_);                              \
        }                                                     \
        layer_depth--;                                        \
        texture_layer->end();                                 \
        return;                                               \
    }

void TEX_THIS texture_draw_trans(tex_t *t, buf_t *b, const int32_t *pts, int n, const int32_t *uv) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_trans(t, b, pts, n, uv);
        return;
    }
    LAYERED(b, pts, n, 0, texture_draw_trans(t, LB, LP, n, uv));
    begin(b, pts);
    T(0x9bb4f4) = P32(pts);
    T(0x9bb544) = P32(t->data);
    T(0x9bb50c) = (uint32_t)t->pitch;
    T(0x9bb4c0) = (uint32_t)t->height;
    T(0x9bb4b0) = (uint32_t)n;
    T(0x9bb490) = P32(uv);
    T(0x9bb49c) = (uint32_t)b->pitch;
    T(0x9bb4a8) = (uint32_t)t->pitch;
    poly(&V_TRANS, b, t);
    end(b);
}

// Both of these draw a 4-corner or an 8-corner polygon with the texture's own coordinates.
static inline void trans_2_3(const struct variant *V, tex_t *t, buf_t *b, const int32_t *pts, int big, int key) {
    begin(b, pts);
    T(0x9bb4f4) = P32(pts);
    T(0x9bb544) = P32(t->data);
    T(0x9bb50c) = (uint32_t)t->pitch;
    T(0x9bb4c0) = (uint32_t)t->height;
    if (big)
        T(0x9bb4b0) = 8, T(0x9bb490) = P32(t->uv8);
    else
        T(0x9bb4b0) = 4, T(0x9bb490) = P32(t->uv4);
    if (key) T(0x9bb514) = T(0x9bb548);
    T(0x9bb49c) = (uint32_t)b->pitch;
    T(0x9bb4a8) = (uint32_t)t->pitch;
    poly(V, b, t);
    end(b);
}
void TEX_THIS texture_draw_trans_2(tex_t *t, buf_t *b, const int32_t *pts, int big) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_trans_2(t, b, pts, big);
        return;
    }
    LAYERED(b, pts, big ? 8 : 4, 0, texture_draw_trans_2(t, LB, LP, big));
    trans_2_3(&V_TRANS, t, b, pts, big, 0);
}
void TEX_THIS texture_draw_trans_3(tex_t *t, buf_t *b, const int32_t *pts, int big) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_trans_3(t, b, pts, big);
        return;
    }
    LAYERED(b, pts, big ? 8 : 4, 0, texture_draw_trans_3(t, LB, LP, big));
    trans_2_3(&V_TRANS_3, t, b, pts, big, 1);
}

// The same as the plain fill but with a key colour (trans_3's with the points given).
static inline void utt(const struct variant *V, tex_t *t, buf_t *b, const int32_t *pts, int n, const int32_t *uv, int color, int dither) {
    begin(b, pts);
    if (dither) TB(0x9bb494) = (uint8_t)color;
    T(0x9bb4f4) = P32(pts);
    T(0x9bb544) = P32(t->data);
    T(0x9bb50c) = (uint32_t)t->pitch;
    T(0x9bb4c0) = (uint32_t)t->height;
    T(0x9bb490) = P32(uv);
    T(0x9bb4b0) = (uint32_t)n;
    T(0x9bb514) = T(0x9bb548);
    T(0x9bb49c) = (uint32_t)b->pitch;
    T(0x9bb4a8) = (uint32_t)t->pitch;
    poly(V, b, t);
    end(b);
}
void TEX_THIS texture_draw_upper_threshold_trans(tex_t *t, buf_t *b, const int32_t *pts, int n, const int32_t *uv) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_upper_threshold_trans(t, b, pts, n, uv);
        return;
    }
    LAYERED(b, pts, n, 0, texture_draw_upper_threshold_trans(t, LB, LP, n, uv));
    static const struct variant v = {0, 0, 0, LP_KEY, 0, EV_NONE};
    utt(&v, t, b, pts, n, uv, 0, 0);
}
void TEX_THIS texture_draw_upper_threshold_trans_2(tex_t *t, buf_t *b, const int32_t *pts, int n, const int32_t *uv, int color) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_upper_threshold_trans_2(t, b, pts, n, uv, color);
        return;
    }
    LAYERED(b, pts, n, 0, texture_draw_upper_threshold_trans_2(t, LB, LP, n, uv, color));
    if (color == -1) return texture_draw_upper_threshold_trans(t, b, pts, n, uv);
    utt(&V_UTT_2, t, b, pts, n, uv, color, 1);
}
void TEX_THIS texture_draw_trans_6(tex_t *t, buf_t *b, const int32_t *pts, int n, const int32_t *uv, int color) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_trans_6(t, b, pts, n, uv, color);
        return;
    }
    LAYERED(b, pts, n, 0, texture_draw_trans_6(t, LB, LP, n, uv, color));
    if (color == -1) texture_draw_trans(t, b, pts, n, uv);
}

// The fills with a shading table: the draws with a threshold stop at once if no corner is below it.
static inline void shaded(const struct variant *V, tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv,
                          int thr, int use_thr, int color, int dither) {
    begin(b, pts);
    T(0x9bb514) = use_thr ? (uint32_t)thr : T(0x9bb548);
    if (dither) TB(0x9bb494) = (uint8_t)color;
    T(0x9bb490) = P32(uv);
    T(0x9bb4f4) = P32(pts);
    T(0x9bb4b0) = (uint32_t)n;
    T(0x9bb4fc) = P32(z);
    T(0x9bb544) = P32(t->data);
    T(0x9bb49c) = (uint32_t)b->pitch;
    T(0x9bb4a8) = (uint32_t)t->pitch;
    if (use_thr) {
        int i = 0;
        if (n > 0)
            do {
                if (z[i] < thr) break;
                i++;
            } while (i < n);
        if (i == n) goto out;
    } else if (n > 0) {
        clamp_z(z, n);
    }
    poly(V, b, t);
out:
    end(b);
}
void TEX_THIS texture_draw(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw(t, b, pts, z, n, uv, thr);
        return;
    }
    LAYERED(b, pts, n, 0, texture_draw(t, LB, LP, z, n, uv, thr));
    shaded(&V_DRAW, t, b, pts, z, n, uv, thr, 1, 0, 0);
}
void TEX_THIS texture_draw_2(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_2(t, b, pts, z, n, uv);
        return;
    }
    LAYERED(b, pts, n, 0, texture_draw_2(t, LB, LP, z, n, uv));
    shaded(&V_DRAW_2, t, b, pts, z, n, uv, 0, 0, 0, 0);
}
void TEX_THIS texture_draw_trans_4(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_trans_4(t, b, pts, z, n, uv);
        return;
    }
    LAYERED(b, pts, n, 0, texture_draw_trans_4(t, LB, LP, z, n, uv));
    shaded(&V_TRANS_4, t, b, pts, z, n, uv, 0, 0, 0, 0);
}
void TEX_THIS texture_draw_trans_5(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int color) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_trans_5(t, b, pts, z, n, uv, color);
        return;
    }
    LAYERED(b, pts, n, 0, texture_draw_trans_5(t, LB, LP, z, n, uv, color));
    if (color == -1) return texture_draw_trans_4(t, b, pts, z, n, uv);
    shaded(&V_TRANS_5, t, b, pts, z, n, uv, 0, 0, color, 1);
}
void TEX_THIS texture_draw_3(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int color) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_3(t, b, pts, z, n, uv, color);
        return;
    }
    LAYERED(b, pts, n, 0, texture_draw_3(t, LB, LP, z, n, uv, color));
    if (color == -1) return texture_draw_2(t, b, pts, z, n, uv);
    shaded(&V_DRAW_3, t, b, pts, z, n, uv, 0, 0, color, 1);
}
void TEX_THIS texture_draw_4(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr, int color) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_4(t, b, pts, z, n, uv, thr, color);
        return;
    }
    LAYERED(b, pts, n, 0, texture_draw_4(t, LB, LP, z, n, uv, thr, color));
    if (color == -1) return texture_draw(t, b, pts, z, n, uv, thr);
    shaded(&V_DRAW_4, t, b, pts, z, n, uv, thr, 1, color, 1);
}

// Gives the early exits the original makes before it has locked the buffer: it unlocks all the same.
static inline void unlock_unlocked(buf_t *b) {
    if (b) unlock_dib(b);
    finit();
}

void TEX_THIS texture_draw_mask_dest(tex_t *t, buf_t *b, const int32_t *pts, const uint8_t *mask, const uint8_t *table, int n,
                                     const int32_t *uv) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_mask_dest(t, b, pts, mask, table, n, uv);
        return;
    }
    LAYERED(b, pts, n, 1, texture_draw_mask_dest(t, LB, LP, mask, table, n, uv));
    if (!pts) return unlock_unlocked(b);
    if (!t->data || !mask) return unlock_unlocked(b);
    begin(b, pts);
    T(0x9bb4f4) = P32(pts);
    T(0x9bb550) = P32(mask);
    T(0x9bb544) = P32(t->data);
    T(0x9bb50c) = (uint32_t)t->pitch;
    T(0x9bb490) = P32(uv);
    T(0x9bb4c0) = (uint32_t)t->height;
    T(0x9bb4b0) = (uint32_t)n;
    T(0x9bb49c) = (uint32_t)b->pitch;
    T(0x9bb4a8) = (uint32_t)t->pitch;
    T(0x9bb564) = P32(table);
    poly(&V_MASK, b, t);
    end(b);
}

static inline void coast(const struct variant *V, tex_t *t, buf_t *b, const int32_t *pts, const int32_t *z, const tex_t *over,
                         const uint8_t *table, int n, const int32_t *uv, int color, int dither) {
    if (!pts) return unlock_unlocked(b);
    if (!t->data || !z || !table || !over) return unlock_unlocked(b);
    begin(b, pts);
    if (dither) TB(0x9bb494) = (uint8_t)color;
    T(0x9bb4f4) = P32(pts);
    T(0x9bb4fc) = P32(z);
    T(0x9bb550) = P32(table);
    T(0x9bb544) = P32(t->data);
    T(0x9bb50c) = (uint32_t)t->pitch;
    T(0x9bb4c0) = (uint32_t)t->height;
    T(0x9bb4b0) = (uint32_t)n;
    T(0x9bb490) = P32(uv);
    T(0x9bb49c) = (uint32_t)b->pitch;
    T(0x9bb4a8) = (uint32_t)t->pitch;
    T(0x9bb554) = P32(over->data);
    if (!over->data) return unlock_unlocked(b);
    poly(V, b, t);
    end(b);
}
void TEX_THIS texture_draw_coast(tex_t *t, buf_t *b, const int32_t *pts, const int32_t *z, const tex_t *over, const uint8_t *table,
                                 int n, const int32_t *uv) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_coast(t, b, pts, z, over, table, n, uv);
        return;
    }
    LAYERED(b, pts, n, 0, texture_draw_coast(t, LB, LP, z, over, table, n, uv));
    coast(&V_COAST, t, b, pts, z, over, table, n, uv, 0, 0);
}
void TEX_THIS texture_draw_coast_2(tex_t *t, buf_t *b, const int32_t *pts, const int32_t *z, const tex_t *over, const uint8_t *table,
                                   int n, const int32_t *uv, int color) {
    if (NEEDS_ORIG(b)) {
        orig_texture_draw_coast_2(t, b, pts, z, over, table, n, uv, color);
        return;
    }
    LAYERED(b, pts, n, 0, texture_draw_coast_2(t, LB, LP, z, over, table, n, uv, color));
    if (color == -1) return texture_draw_coast(t, b, pts, z, over, table, n, uv);
    coast(&V_COAST_2, t, b, pts, z, over, table, n, uv, color, 1);
}

// ---- The fills no game code calls -----------------------------------------------------------
//
// The class has a second family of fills that nothing in the game calls (no call, jump or
// pointer reaches them; each `color == -1` wrapper is uncalled as well). They are kept because
// they are part of the class, and checked by the sweep, which calls them directly. They come in
// three kinds:
//   - fills on the FPU, as above, that read a 256 by 256 texture that wraps (the pixel count of a
//     row is exact here, not one more); with a shading value, a key colour, or the coast tables of
//     a second texture (over), which must wrap too and be `ready` like the first;
//   - spans worked out with integer divides alone (no FPU) from two edges, which the first kind
//     falls back on when the texture is not `ready` and which also exist on their own (cdecl,
//     taking the two edges); and a coast fill made of such spans (rows_coast);
//   - fills whose edges go through a small cache (see "The fills with an edge cache" below).
// The spans address the texture with 16-bit arithmetic (the row offset is v times the pitch in
// 16 bits), keep v's fraction in 15 bits (a carry out of bit 15 moves a row), and step u's
// fraction with a carry; they read their pitch from 0x9bb50c, which the fills that fall back on
// them never set (an earlier fill's value is used).
//
// Quirks of the originals that are reproduced:
//   - the spans' shading divide uses whatever is in edx as the dividend's high word (the right
//     edge's x or its shading value, depending on the span), so with a shading value of a pixel
//     or more on a narrow row the original faults (#DE): the sweep runs ours first on a copy and
//     leaves out a case where a divide's quotient does not fit (`div_fault`);
//   - when u steps backwards, v's fraction is not halved (the shift lands on the local instead);
//   - the plain span adds a stale byte (from the step's sum) to each pixel when u steps backwards;
//   - the coast spans step the second texture's pointer with the carry added, also backwards,
//     where the others subtract it; the words span (rows_coast's) shifts u's change 8 bits too
//     far, moves its shading value on only where the word is set, and looks nothing up for the
//     first pixel when u steps backwards;
//   - rows_coast sets up its first edges with the half-pixel bias and the later ones without it,
//     and keeps the rows as numbers (0x9bb508 is the row, not its pointer);
//   - the plain wrapping coast fills write the shading slot of an edge that is never set (an
//     uninitialised local, 0x48 bytes below the entry stack pointer) to 0x9bb498: ours reads the
//     same word (texture_wrap_coast and _own are entered through a stub that fetches it). A
//     buffer that goes to the original (DirectDraw, no pixels) loses that word, since the original
//     then runs from our frame; the sweep plants the same word below both runs' entries
//     (texture_stale_call).

static inline uint32_t u32(int32_t v) { return (uint32_t)v; }
static inline int32_t add32(int32_t a, int32_t b) { return (int32_t)((uint32_t)a + (uint32_t)b); }
// idiv: the original faults where the quotient does not fit in 32 bits.
static int div_fault;  // a divide whose quotient does not fit, where the original faults (#DE)
static inline int32_t idiv64(int64_t n, int32_t d) {
    int64_t q = n / d;
    if (q != (int32_t)q) div_fault = 1;
    return (int32_t)q;
}
static inline int32_t mulhi16(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 16); }

// The word the stubs fetch from below the entry stack pointer.
uint32_t texture_stale_z;

// ---- Integer spans ----

enum ikind { IS_COPY, IS_KEY, IS_SHADE, IS_COAST, IS_WORDS };
struct ispan {
    int32_t au, av, ax, az, bu, bv, bx, bz;
    uint32_t hi;      // edx at the shading divide
    uint8_t kind;
    uint8_t ushift8;  // u's change shifted 8 bits too far (the words span)
    uint8_t rowidx;   // 0x9bb508 is a row number, not a row pointer
    uint8_t bias;     // u and v moved on by half a texel after the clip (the key span)
};

static void ispan(const struct ispan *s) {
    int32_t u = s->au, v = s->av, x = s->ax;
    const int kind = s->kind;
    const int shaded = kind == IS_SHADE || kind == IS_COAST || kind == IS_WORDS;
    if (shaded) TI(0x9bb518) = s->az, TI(0x9bb510) = s->bz;
    const int32_t left = TI(0x9bb4dc), right = TI(0x9bb534);
    if (s->bx <= left || x >= right) return;
    if (s->bx <= x) return;
    int32_t w = (int32_t)((u32(s->bx) - u32(x)) << 16);
    if (shaded) {
        uint32_t lo = u32(TI(0x9bb510) - TI(0x9bb518)) << 8;
        TW(0x9bb52c) = (uint16_t)idiv64((int64_t)(((uint64_t)s->hi << 32) | lo), w);
    }
    int32_t d = (int32_t)(u32(s->bu) - u32(u));
    if (s->ushift8) d = (int32_t)(u32(d) << 8);
    const int32_t du = idiv64((int64_t)d * 65536, w);
    int32_t usign = 1, t = du;
    if (t < 0) {
        usign = -1;
        if (t & 0xffff) t = add32(t, 0x10000);
    }
    const int32_t uwhole = t >> 16;
    u = add32(u, t >> 1);
    d = (int32_t)(u32(s->bv) - u32(v));
    int32_t dv = idiv64((int64_t)d * 65536, w);
    int32_t vp = TI(0x9bb50c);
    t = dv;
    if (t < 0) {
        vp = -vp;
        if (t & 0xffff) t = add32(t, 0x10000);
    }
    TI(0x9bb4e8) = vp;
    const int32_t vrow = (int32_t)(u32(t >> 16) * T(0x9bb50c));
    v = add32(v, t >> 1);
    int32_t eb = s->bx < right ? s->bx : right;
    if (x < left) {
        int32_t cut = (int32_t)(u32(left - x) << 16);
        u = add32(u, mulhi16(du, cut));
        v = add32(v, mulhi16(dv, cut));
        if (shaded) T(0x9bb518) += u32(mulhi16((int32_t)(uint32_t)TW(0x9bb52c), cut));
        x = left;
    }
    int32_t count = eb - x;
    if (s->bias) v = add32(v, 0x8000), u = add32(u, 0x8000);
    uint32_t off = (u32(u) >> 16) + (uint16_t)((u32(v) >> 16) * (uint16_t)T(0x9bb50c));
    uint32_t esi = off + T(0x9bb544);
    if (kind == IS_COAST || kind == IS_WORDS) T(0x9bb558) = off + T(0x9bb554);
    uint8_t *edi = PTR(s->rowidx ? T(0x9bb508) * T(0x9bb49c) + u32(x) + T(0x9bb4ec) : T(0x9bb508) + u32(x));
    if (TI(0x9bb4e8) < 0) dv = -dv, v = ~v;
    uint32_t acc, stepw;
    int32_t step;
    const int back = usign < 0;
    if (!back) {
        acc = (u32(u) << 16) | ((u32(v) & 0xffff) >> 1);
        stepw = (u32(du) << 16) | ((u32(dv) & 0xffff) >> 1);
        step = add32(uwhole, vrow);
    } else {
        stepw = (u32(-du) << 16) | ((u32(dv) & 0xffff) >> 1);
        acc = (~u32(u) << 16) | (u32(v) & 0xffff);
        step = -add32(uwhole, vrow);
    }
    T(0x9bb4b8) = u32(step);
    if (kind == IS_KEY) T(0x9bb51c) = stepw;
    const uint32_t pitchstep = T(0x9bb4e8);
#define ACC_STEP(c) \
    do {                                  \
        uint32_t a_ = acc + stepw;        \
        c = a_ < acc;                     \
        acc = a_;                         \
    } while (0)
#define ROW_CARRY(extra)                                      \
    do {                                                      \
        if (acc & 0x8000) {                                   \
            acc &= ~0x8000u;                                  \
            esi += pitchstep;                                 \
            extra;                                            \
        }                                                     \
    } while (0)
    unsigned c;
    switch (kind) {
    case IS_COPY: {
        const uint8_t stale = (uint8_t)(u32(add32(uwhole, vrow)) >> 8);
        do {
            uint8_t al = *PTR(esi);
            if (back) al = (uint8_t)(al + stale);
            ACC_STEP(c);
            esi = back ? esi - u32(step) - c : esi + u32(step) + c;
            *edi = al;
            ROW_CARRY((void)0);
            edi++;
        } while (--count);
        break;
    }
    case IS_KEY: {
        const uint8_t key = TB(0x9bb514);
        do {
            uint8_t al = *PTR(esi);
            if (al != key) *edi = al;
            ACC_STEP(c);
            esi = back ? esi - u32(step) - c : esi + u32(step) + c;
            ROW_CARRY((void)0);
            edi++;
        } while (--count);
        break;
    }
    case IS_SHADE: {
        uint8_t al = (uint8_t)(T(0x9bb518) >> 8);
        do {
            uint8_t ah = (uint8_t)(*PTR(esi) + al);
            ACC_STEP(c);
            esi = back ? esi - u32(step) - c : esi + u32(step) + c;
            *edi = ah;
            ROW_CARRY((void)0);
            T(0x9bb518) = (T(0x9bb518) & 0xffff0000u) | (uint16_t)(T(0x9bb518) + TW(0x9bb52c));
            al = (uint8_t)(T(0x9bb518) >> 8);
            edi++;
        } while (--count);
        break;
    }
    case IS_COAST:
    case IS_WORDS: {
        const uint32_t *table = (const uint32_t *)PTR(T(0x9bb550));
        const uint32_t words = T(0x9bb55c);
        uint32_t e;
        if (kind == IS_WORDS) {
            uint32_t wd = *(const uint32_t *)PTR(words + *PTR(esi));
            e = wd ? T(0x9bb518) >> 8 : 0;
        } else {
            e = T(0x9bb518) >> 8;
        }
        if (!back) {
            T(0x9bb4d8) = e;
            e = table[*PTR(T(0x9bb558))] + T(0x9bb4d8);
        }
        do {
            uint8_t ah = (uint8_t)(*PTR(esi) + (uint8_t)e);
            e = (e & 0xffff00ffu) | ((uint32_t)ah << 8);
            ACC_STEP(c);
            if (c) T(0x9bb558)++, esi++;
            if (back)
                T(0x9bb558) -= u32(step), esi -= u32(step);
            else
                T(0x9bb558) += u32(step), esi += u32(step);
            *edi = ah;
            ROW_CARRY((T(0x9bb4d8) = e, T(0x9bb558) += pitchstep));
            if (kind == IS_WORDS) {
                uint32_t wd = *(const uint32_t *)PTR(words + *PTR(esi));
                e = 0;
                if (wd) {
                    T(0x9bb518) = (T(0x9bb518) & 0xffff0000u) | (uint16_t)(T(0x9bb518) + TW(0x9bb52c));
                    e = T(0x9bb518) >> 8;
                }
            } else {
                T(0x9bb518) = (T(0x9bb518) & 0xffff0000u) | (uint16_t)(T(0x9bb518) + TW(0x9bb52c));
                e = T(0x9bb518) >> 8;
            }
            T(0x9bb4d8) = e;
            e = table[*PTR(T(0x9bb558))] + T(0x9bb4d8);
            edi++;
        } while (--count);
        break;
    }
    default: break;
    }
#undef ACC_STEP
#undef ROW_CARRY
}

// The spans on their own: edges with u at +0xc, v at +0x10, x at +0x1c and the shading value at +0x34.
static void span_of(int kind, const int32_t *a, const int32_t *b, int hi_is_z, int rowidx, int ushift8, int bias) {
    struct ispan s = {a[3], a[4], a[7], a[13], b[3], b[4], b[7], b[13], 0, (uint8_t)kind, (uint8_t)ushift8, (uint8_t)rowidx, (uint8_t)bias};
    s.hi = u32(hi_is_z ? b[13] : b[7]);
    ispan(&s);
}
void texture_span_copy(const int32_t *a, const int32_t *b) { span_of(IS_COPY, a, b, 0, 1, 0, 0); }
void texture_span_key(const int32_t *a, const int32_t *b) { span_of(IS_KEY, a, b, 0, 1, 0, 1); }
void texture_span_shade(const int32_t *a, const int32_t *b) { span_of(IS_SHADE, a, b, 1, 0, 0, 0); }
void texture_span_coast(const int32_t *a, const int32_t *b) { span_of(IS_COAST, a, b, 0, 1, 0, 0); }
void texture_span_words(const int32_t *a, const int32_t *b) { span_of(IS_WORDS, a, b, 0, 1, 1, 0); }

// ---- Edges ----

// The shaded edge set-up without the half-pixel bias (rows_coast's later edges).
int texture_setup_edge_gouraud_2(int32_t *e, int idx) { return edge_setup_bias(e, idx, 1, 0); }
// One row down an edge, or the next edge when this one ends: 0 when there is none.
int texture_edge_next(int32_t *e) {
    struct edge *E = (struct edge *)e;
    if (--E->rows == 0) return texture_setup_edge(e, E->next) != 0;
    edge_step(E, 0);
    return 1;
}
int texture_edge_next_gouraud(int32_t *e) {
    struct edge *E = (struct edge *)e;
    if (--E->rows == 0) return texture_setup_edge_gouraud(e, E->next) != 0;
    edge_step(E, 1);
    return 1;
}
int texture_edge_next_gouraud_2(int32_t *e) {
    struct edge *E = (struct edge *)e;
    if (--E->rows == 0) return texture_setup_edge_gouraud_2(e, E->next) != 0;
    edge_step(E, 1);
    return 1;
}

// ---- The wrapping fills ----

enum wrow { WR_SHADE_KEY, WR_SHADE, WR_COAST, WR_COAST5, WR_DARK, WR_KEY, WR_COAST_SH, WR_THR };
enum wfall { WF_NONE, WF_SHADE, WF_KEY };
struct wvariant {
    uint8_t gouraud;     // shaded edges (with the half-pixel bias)
    uint8_t row;         // what a row does
    uint8_t zstale;      // writes the unset shading slot of the left edge to 0x9bb498 each row
    uint8_t ready_over;  // gives up unless the second texture is ready too
    uint8_t fallback;    // what draws a texture that is not ready: nothing, or integer spans
};

// A row of a 256 by 256 texture that wraps: count pixels from the left edge's u and v.
static void row_wrap2(const struct wvariant *V, int32_t count, uint8_t *dst) {
    uint32_t ebx = T(0x9bb544);
    ebx = (ebx & ~0xff00u) | ((uint32_t)TB(0x9bb53e) << 8);
    ebx = (ebx & ~0xffu) | ((ebx + TB(0x9bb4fa)) & 0xff);
    const int shaded = V->row != WR_COAST && V->row != WR_KEY;
    if (shaded) TI(0x9bb498) = TI(0x9bb498) >> 8;
    uint32_t u_frac = T(0x9bb4f8) << 16, step_u = T(0x9bb4e4) << 16;
    uint32_t v_frac = T(0x9bb53c) << 16, step_v = T(0x9bb4c8) << 16;
    const uint8_t dl = TB(0x9bb4e6), dh = TB(0x9bb4ca);
    uint16_t cx = (uint16_t)T(0x9bb498);
    const uint16_t dz = TW(0x9bb52c);
    const uint8_t key = TB(0x9bb514);
    const uint8_t *mask = PTR(T(0x9bb550));
    const uint32_t over_hi = T(0x9bb554) & 0xffff0000u;
    uint32_t c = (u32(count) << 16) - 0x10000;
    do {
        uint8_t tx = *PTR(ebx);
        uint8_t ch = (uint8_t)(cx >> 8);
        switch (V->row) {
        case WR_SHADE_KEY:
            if (tx != key) *dst = (uint8_t)(tx + ch);
            break;
        case WR_SHADE: *dst = (uint8_t)(tx + ch); break;
        case WR_KEY:
            if (tx != key) *dst = tx;
            break;
        case WR_THR:
            if ((int8_t)ch < (int8_t)key) *dst = (uint8_t)(tx + ch);
            break;
        case WR_COAST_SH: {
            uint8_t m = mask[*PTR(over_hi | (ebx & 0xffff))];
            if (m) *dst = m == 1 ? (uint8_t)(tx + ch) : m;
            break;
        }
        case WR_COAST: {
            uint8_t m = mask[*PTR(over_hi | (ebx & 0xffff))];
            if (m) *dst = m == 1 ? tx : m;
            break;
        }
        case WR_COAST5: {
            uint8_t m = *PTR(over_hi | (ebx & 0xffff));
            *dst = m < 5 ? (uint8_t)(tx + ch + mask[m]) : mask[m];
            break;
        }
        case WR_DARK: {
            uint8_t m = mask[*PTR(over_hi | (ebx & 0xffff))];
            if (m) {
                uint8_t a = m;
                if (m == 1) {
                    a = (uint8_t)(tx + ch);
                    if ((int8_t)ch < (int8_t)TB(0x9bb560)) a = *PTR(T(0x9bb564) + ((uint32_t)ch << 8) + *dst);
                }
                *dst = a;
            }
            break;
        }
        default: break;
        }
        if (shaded) cx = (uint16_t)(cx + dz);
        uint32_t t = u_frac + step_u;
        unsigned c1 = t < u_frac;
        u_frac = t;
        ebx = (ebx & ~0xffu) | (((ebx & 0xff) + dl + c1) & 0xff);
        t = v_frac + step_v;
        unsigned c2 = t < v_frac;
        v_frac = t;
        ebx = (ebx & ~0xff00u) | (((((ebx >> 8) & 0xff) + dh + c2) & 0xff) << 8);
        dst++;
        c -= 0x10000;
    } while (!(c & 0x80000000u));
}

// One row of a wrapping fill: the part of the span the clip leaves.
static void draw_row_wrap(const struct wvariant *V) {
    int32_t bx = TI(0x9bb4f0), ax = TI(0x9bb4cc);
    int32_t left = TI(0x9bb4dc), right = TI(0x9bb534);
    if (bx <= left || ax >= right) return;
    if (bx <= ax) return;
    int32_t eb = bx < right ? bx : right;
    int32_t ea = ax;
    if (ea < left) {
        int32_t cut = shl16(left - ea);
        T(0x9bb4f8) += u32(mulhi16(TI(0x9bb4e4), cut));
        T(0x9bb53c) += u32(mulhi16(TI(0x9bb4c8), cut));
        if (V->gouraud) T(0x9bb498) += u32((int32_t)(((int64_t)TW(0x9bb52c) * cut) >> 8));
        ea = left;
        TI(0x9bb4cc) = left;
    }
    row_wrap2(V, eb - ea, PTR(T(0x9bb508) + T(0x9bb4cc)));
}

// The fall-back: integer spans straight from the edges, a row at a time, the edges stepped by
// the plain set-ups (not the cache). The shaded one draws at the row's pointer; the key one
// takes 0x9bb508 for a row number although it holds the row's pointer (the address it draws at
// is the pointer times the pitch, plus x and the pixels' base).
static void poly_int(int kind, struct edge *A, struct edge *B) {
    const uint32_t pitch = T(0x9bb49c);
    const int g = kind == WF_SHADE;
    int (*setup)(int32_t *, int) = g ? texture_setup_edge_gouraud : texture_setup_edge;
    if (TI(0x9bb508) >= TI(0x9bb538)) return;
    do {
        if (TI(0x9bb508) >= TI(0x9bb4e0)) {
            struct ispan s = {A->u, A->v, A->x, A->z, B->u, B->v, B->x, B->z, u32(B->x), (uint8_t)(g ? IS_SHADE : IS_KEY), 0, (uint8_t)!g,
                              (uint8_t)!g};
            ispan(&s);
        }
        if (--A->rows == 0) {
            if (!setup(&A->dir, A->next)) return;
        } else {
            edge_step(A, g);
        }
        if (--B->rows == 0) {
            if (!setup(&B->dir, B->next)) return;
        } else {
            edge_step(B, g);
        }
        T(0x9bb508) += pitch;
    } while (TI(0x9bb508) < TI(0x9bb538));
}

// The fill, from the clip rectangle on (poly's, with the wrapping rows).
// With a cache (the fills of the next section), the first edges and those of the FPU rows go
// through it, and the answer is whether the polygon lies inside the clip rectangle (it is worked
// out only if the polygon has rows; 0 otherwise).
static int poly_wrap(const struct wvariant *V, buf_t *b, tex_t *t, const tex_t *over, uint8_t *cache) {
    T(0x9bb534) = (uint32_t)b->clip[2];
    T(0x9bb4dc) = (uint32_t)b->clip[0];
    T(0x9bb538) = (uint32_t)b->clip[3];
    T(0x9bb4e0) = (uint32_t)b->clip[1];
    int32_t n = TI(0x9bb4b0);
    if (n <= 0) return 0;
    const int32_t *pts = (const int32_t *)PTR(T(0x9bb4f4));
    int32_t miny = 0x7fff, maxy = (int32_t)0xffff8003, minx = 0x7fff, maxx = (int32_t)0xffff8003;
    int minidx = 0;
    for (int i = 0; i < n; i++) {
        int32_t y = pts[i * 2 + 1], x = pts[i * 2];
        if (y < miny) miny = y, minidx = i;
        if (y > maxy) maxy = y, TI(0x9bb4b4) = i;
        if (x < minx) minx = x;
        if (x > maxx) maxx = x;
    }
    if (miny >= maxy) return 0;
    const int inside = minx >= TI(0x9bb4dc) && miny >= TI(0x9bb4e0) && maxx <= TI(0x9bb534) && maxy <= TI(0x9bb538);
    uint32_t pitch = T(0x9bb49c), base = T(0x9bb4ec);
    T(0x9bb508) = base + (uint32_t)miny * pitch;
    T(0x9bb538) = base + T(0x9bb538) * pitch;
    T(0x9bb4e0) = base + T(0x9bb4e0) * pitch;
    struct edge A, B;
    A.z = (int32_t)texture_stale_z;  // never set by the plain edge set-up
    int (*setup)(int32_t *, int) = V->gouraud ? texture_setup_edge_gouraud : texture_setup_edge;
    int (*setup_c)(int32_t *, int, uint8_t *) = V->gouraud ? texture_setup_edge_gouraud_cached : texture_setup_edge_cached;
#define SETUP(e, i) (cache ? setup_c(&(e).dir, (i), cache) : setup(&(e).dir, (i)))
    A.dir = -1;
    if (!SETUP(A, minidx)) return inside;
    B.dir = 1;
    if (!SETUP(B, minidx)) return inside;
    if (!t->ready) {
        if (V->fallback) poly_int(V->fallback, &A, &B);
        return inside;
    }
    if (V->ready_over && !over->ready) return inside;
    struct pend pd = {0, 0, 0, 0};
    int32_t wcur;
#define CAPTURE()                                                    \
    do {                                                             \
        wcur = shl16(B.x - A.x);                                     \
        if (wcur > 0) {                                              \
            pd.w = wcur;                                             \
            pd.du = (int32_t)(u32(B.u) - u32(A.u));                  \
            pd.dv = (int32_t)(u32(B.v) - u32(A.v));                  \
            if (V->gouraud) pd.dz = (int32_t)(u32(B.z) - u32(A.z));  \
        }                                                            \
    } while (0)
    CAPTURE();
    if (TI(0x9bb508) >= TI(0x9bb538)) return inside;
    int done = 0;
    for (;;) {
        T(0x9bb4c4) = u32(B.u);
        T(0x9bb530) = u32(B.v);
        T(0x9bb4f0) = u32(B.x);
        T(0x9bb4f8) = u32(A.u);
        T(0x9bb53c) = u32(A.v);
        T(0x9bb4cc) = u32(A.x);
        if (V->gouraud || V->zstale) T(0x9bb498) = u32(A.z);
        if (--A.rows == 0) {
            if (!SETUP(A, A.next)) done = 1;  // (and the right edge stays as it is)
        } else {
            edge_step(&A, V->gouraud);
        }
        if (done) {
        } else if (--B.rows == 0) {
            if (!SETUP(B, B.next)) done = 1;
        } else {
            edge_step(&B, V->gouraud);
        }
        if (wcur > 0) fpu_steps(&pd, V->gouraud);
        CAPTURE();
        if (TI(0x9bb508) >= TI(0x9bb538)) return inside;
        if (TI(0x9bb508) >= TI(0x9bb4e0)) draw_row_wrap(V);
        if (done) return inside;
        T(0x9bb508) += pitch;
    }
#undef CAPTURE
#undef SETUP
}

static const struct wvariant WV_SHADE_KEY = {1, WR_SHADE_KEY, 0, 0, WF_SHADE};
static const struct wvariant WV_SHADE = {1, WR_SHADE, 0, 0, WF_SHADE};
static const struct wvariant WV_COAST = {0, WR_COAST, 1, 1, WF_NONE};
static const struct wvariant WV_COAST5 = {1, WR_COAST5, 0, 1, WF_NONE};
static const struct wvariant WV_DARK = {1, WR_DARK, 0, 1, WF_NONE};

// The texture's own corners (4, or 8 if big), the points and the shading values.
static inline void own_corners(tex_t *t, int big) {
    if (big)
        T(0x9bb4b0) = 8, T(0x9bb490) = P32(t->uv8);
    else
        T(0x9bb4b0) = 4, T(0x9bb490) = P32(t->uv4);
}

static inline void wrap_shade(const struct wvariant *V, tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int big) {
    begin(b, pts);
    if (V->row == WR_SHADE_KEY) T(0x9bb514) = T(0x9bb548);
    T(0x9bb4f4) = P32(pts);
    own_corners(t, big);
    T(0x9bb4fc) = P32(z);
    T(0x9bb544) = P32(t->data);
    T(0x9bb49c) = (uint32_t)b->pitch;
    T(0x9bb4a8) = (uint32_t)t->pitch;
    poly_wrap(V, b, t, NULL, NULL);
    end(b);
}
void TEX_THIS texture_wrap_shade_key(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int big) {
    if (NEEDS_ORIG(b)) return orig_texture_wrap_shade_key(t, b, pts, z, big);
    wrap_shade(&WV_SHADE_KEY, t, b, pts, z, big);
}
void TEX_THIS texture_wrap_shade(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int big) {
    if (NEEDS_ORIG(b)) return orig_texture_wrap_shade(t, b, pts, z, big);
    wrap_shade(&WV_SHADE, t, b, pts, z, big);
}

// The coast fills: the second texture's pixel at the same place picks what is drawn through the table.
static inline void wrap_coast(const struct wvariant *V, tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over,
                              const uint8_t *table, int n, const int32_t *uv, int own, int thr, const uint8_t *table2) {
    begin(b, pts);
    if (V->row == WR_DARK) TB(0x9bb560) = (uint8_t)thr, T(0x9bb564) = P32(table2);
    T(0x9bb4f4) = P32(pts);
    if (V->gouraud) T(0x9bb4fc) = P32(z);
    T(0x9bb550) = P32(table);
    T(0x9bb544) = P32(t->data);
    T(0x9bb50c) = (uint32_t)t->pitch;
    T(0x9bb4c0) = (uint32_t)t->height;
    if (own) {
        own_corners(t, n);
    } else {
        T(0x9bb4b0) = (uint32_t)n;
        T(0x9bb490) = P32(uv);
    }
    T(0x9bb49c) = (uint32_t)b->pitch;
    T(0x9bb4a8) = (uint32_t)t->pitch;
    T(0x9bb554) = P32(over->data);
    if (over->data) poly_wrap(V, b, t, over, NULL);
    end(b);
}
void TEX_THIS texture_wrap_coast_c(tex_t *t, buf_t *b, const int32_t *pts, const tex_t *over, const uint8_t *table, int n, const int32_t *uv) {
    if (NEEDS_ORIG(b)) return orig_texture_wrap_coast(t, b, pts, over, table, n, uv);
    if (!pts || !t->data || !table || !over) return unlock_unlocked(b);
    wrap_coast(&WV_COAST, t, b, pts, NULL, over, table, n, uv, 0, 0, NULL);
}
void TEX_THIS texture_wrap_coast_own_c(tex_t *t, buf_t *b, const int32_t *pts, const tex_t *over, const uint8_t *table, int big) {
    if (NEEDS_ORIG(b)) return orig_texture_wrap_coast_own(t, b, pts, over, table, big);
    if (!pts || !t->data || !table || !over) return unlock_unlocked(b);
    wrap_coast(&WV_COAST, t, b, pts, NULL, over, table, big, NULL, 1, 0, NULL);
}
void TEX_THIS texture_wrap_coast_shade(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int big) {
    if (NEEDS_ORIG(b)) return orig_texture_wrap_coast_shade(t, b, pts, z, over, table, big);
    if (!pts || !t->data || !z || !table || !over) return unlock_unlocked(b);
    wrap_coast(&WV_COAST5, t, b, pts, z, over, table, big, NULL, 1, 0, NULL);
}
void TEX_THIS texture_wrap_coast_dark(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int n,
                                      const int32_t *uv, int thr, const uint8_t *table2) {
    if (NEEDS_ORIG(b)) return orig_texture_wrap_coast_dark(t, b, pts, z, over, table, n, uv, thr, table2);
    if (!pts || !t->data || !z || !table || !over || !table2) return unlock_unlocked(b);
    wrap_coast(&WV_DARK, t, b, pts, z, over, table, n, uv, 0, thr, table2);
}
// The `color == -1` wrappers: with any other colour they draw nothing.
void TEX_THIS texture_wrap_coast_2_c(tex_t *t, buf_t *b, const int32_t *pts, const tex_t *over, const uint8_t *table, int n, const int32_t *uv,
                                     int color) {
    if (color == -1) texture_wrap_coast_c(t, b, pts, over, table, n, uv);
}
void TEX_THIS texture_wrap_coast_dark_2(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int n,
                                        const int32_t *uv, int thr, const uint8_t *table2, int color) {
    if (color == -1) texture_wrap_coast_dark(t, b, pts, z, over, table, n, uv, thr, table2);
}

// The coast fill of integer spans: rows by number, the words span on each, no FPU and no finit.
void TEX_THIS texture_rows_coast(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table,
                                 const uint8_t *words, int big) {
    if (NEEDS_ORIG(b)) return orig_texture_rows_coast(t, b, pts, z, over, table, words, big);
    if (!pts || !t->data || !z || !table || !over || !words) {
        unlock_dib(b);
        return;
    }
    lock_dib(b);
    T(0x9bb4ec) = P32(b->bits);
    T(0x9bb4fc) = P32(z);
    T(0x9bb4f4) = P32(pts);
    T(0x9bb550) = P32(table);
    T(0x9bb544) = P32(t->data);
    T(0x9bb50c) = (uint32_t)t->pitch;
    T(0x9bb4c0) = (uint32_t)t->height;
    own_corners(t, big);
    T(0x9bb49c) = (uint32_t)b->pitch;
    T(0x9bb4a8) = (uint32_t)t->pitch;
    T(0x9bb55c) = P32(words);
    T(0x9bb554) = P32(over->data);
    if (!over->data) goto out;
    T(0x9bb534) = (uint32_t)b->clip[2];
    T(0x9bb4dc) = (uint32_t)b->clip[0];
    T(0x9bb538) = (uint32_t)b->clip[3];
    T(0x9bb4e0) = (uint32_t)b->clip[1];
    int32_t n = TI(0x9bb4b0), miny = 0x7fff, maxy = (int32_t)0xffff8003;
    int minidx = 0;
    for (int i = 0; i < n; i++) {
        int32_t y = pts[i * 2 + 1];
        if (y < miny) miny = y, minidx = i;
        if (y > maxy) maxy = y, TI(0x9bb4b4) = i;
    }
    if (miny >= maxy) goto out;
    TI(0x9bb508) = miny;
    struct edge A, B;
    A.dir = -1;
    if (!texture_setup_edge_gouraud(&A.dir, minidx)) goto out;
    B.dir = 1;
    if (!texture_setup_edge_gouraud(&B.dir, minidx)) goto out;
    if (TI(0x9bb508) >= TI(0x9bb538)) goto out;
    do {
        if (TI(0x9bb508) >= TI(0x9bb4e0)) {
            struct ispan s = {A.u, A.v, A.x, A.z, B.u, B.v, B.x, B.z, u32(B.z), IS_WORDS, 1, 1, 0};
            ispan(&s);
        }
        if (!texture_edge_next_gouraud_2(&A.dir)) goto out;
        if (!texture_edge_next_gouraud_2(&B.dir)) goto out;
        T(0x9bb508)++;
    } while (TI(0x9bb508) < TI(0x9bb538));
out:
    unlock_dib(b);
}

// The stubs that fetch the unset word for the plain wrapping coast fills: 0x48 bytes below the
// entry stack pointer, or for the wrapper, which pushes six arguments and calls, 0x64.
__asm__(".text\n"
        ".globl texture_wrap_coast\n"
        "texture_wrap_coast:\n"
        "    movl -0x48(%esp), %eax\n"
        "    movl %eax, texture_stale_z\n"
        "    jmp texture_wrap_coast_c\n"
        ".globl texture_wrap_coast_own\n"
        "texture_wrap_coast_own:\n"
        "    movl -0x48(%esp), %eax\n"
        "    movl %eax, texture_stale_z\n"
        "    jmp texture_wrap_coast_own_c\n"
        ".globl texture_wrap_coast_2\n"
        "texture_wrap_coast_2:\n"
        "    movl -0x64(%esp), %eax\n"
        "    movl %eax, texture_stale_z\n"
        "    jmp texture_wrap_coast_2_c\n");


// ---- The fills with an edge cache -----------------------------------------------------------
//
// A third family, uncalled too, sets its edges up through a cache: a flags word (bit 1: work the
// steps out and keep them; clear: take them from the cache; bit 0, for the shaded edges, the
// same for the shading) and ten slots of an edge each, used round in turn (the index at +4,
// which every fill sets to 0 first). Each fill then writes 0 to the flags word (1 for the key
// fill) if the polygon lay inside the clip rectangle, so the next call with the same cache takes
// the edges it kept. The fills are the wrapping ones above, shaded or not, with a key, a coast
// table or a threshold; the key fill and one of the shaded ones fall back on integer spans, whose
// edges are stepped without the cache.

static int edge_walk(const int32_t *e0, int *pidx, int *pnext) {
    int32_t *e = (int32_t *)e0;
    int idx = *pidx;
    int32_t maxidx = TI(0x9bb4b4);
    if (idx == maxidx) return 0;
    const int32_t *pts = (const int32_t *)PTR(T(0x9bb4f4));
    int edi;
    int32_t dy;
    for (;;) {
        edi = idx + e[0];
        int last = TI(0x9bb4b0) - 1;
        if (edi > last)
            edi = 0;
        else if (edi < 0)
            edi = last;
        dy = pts[edi * 2 + 1] - pts[idx * 2 + 1];
        e[1] = dy;
        if (dy != 0) break;
        idx = edi;
        if (edi == maxidx) return 0;
    }
    if (dy < 0) return 0;
    *pidx = idx, *pnext = edi;
    return 1;
}

static int edge_setup_cached(int32_t *e, int idx, uint8_t *cache, int gouraud) {
    int edi;
    if (!edge_walk(e, &idx, &edi)) return 0;
    int32_t *ci = (int32_t *)(cache + 4);
    int32_t *slot = (int32_t *)(cache + 8 + 0x3c * *ci);
    if (++*ci == 10) *ci = 0;
    const int32_t *pts = (const int32_t *)PTR(T(0x9bb4f4));
    const int32_t *uv = (const int32_t *)PTR(T(0x9bb490));
    const int32_t dy = e[1], dy16 = shl16(dy), bias = gouraud ? 0x8000 : 0;
    const uint8_t flags = cache[0];
    e[2] = edi;
    e[3] = shl16(uv[idx * 2]) + bias;
    e[4] = shl16(uv[idx * 2 + 1]) + bias;
    if (flags & 2) {
        slot[5] = e[5] = fixdiv(shl16(uv[edi * 2]) - e[3], dy16);
        slot[6] = e[6] = fixdiv(shl16(uv[edi * 2 + 1]) - e[4], dy16);
    } else {
        e[5] = slot[5], e[6] = slot[6];
    }
    e[7] = pts[idx * 2];
    int32_t dx = pts[edi * 2] - pts[idx * 2];
    if (flags & 2) slot[8] = e[8] = dx / dy;
    else e[8] = slot[8];
    if (dx < 0) {
        e[9] = -1, e[10] = 1 - dy;
        dx = -dx;
    } else {
        e[9] = 1, e[10] = 0;
    }
    if (flags & 2) slot[11] = e[11] = dx % dy;
    else e[11] = slot[11];
    e[12] = dy;
    if (gouraud) {
        if (flags & 1) {
            const int32_t *z = (const int32_t *)PTR(T(0x9bb4fc));
            slot[13] = e[13] = shl16(z[idx]);
            slot[14] = e[14] = fixdiv(shl16(z[edi]) - e[13], dy16);
        } else {
            e[13] = slot[13], e[14] = slot[14];
        }
    }
    return 1;
}
int texture_setup_edge_cached(int32_t *e, int idx, uint8_t *cache) { return edge_setup_cached(e, idx, cache, 0); }
int texture_setup_edge_gouraud_cached(int32_t *e, int idx, uint8_t *cache) { return edge_setup_cached(e, idx, cache, 1); }

static const struct wvariant WV_C_KEY = {0, WR_KEY, 0, 0, WF_KEY};
static const struct wvariant WV_C_SHADE_KEY = {1, WR_SHADE_KEY, 0, 0, WF_NONE};
static const struct wvariant WV_C_SHADE_KEY_2 = {1, WR_SHADE_KEY, 0, 0, WF_SHADE};
static const struct wvariant WV_C_COAST = {1, WR_COAST_SH, 0, 1, WF_NONE};
static const struct wvariant WV_C_THR = {1, WR_THR, 0, 0, WF_NONE};

// The polygon was inside the clip: the flags word says so for the next call.
static inline void cache_end(uint8_t *cache, int inside, uint32_t value) {
    if (inside) *(uint32_t *)cache = value;
}

void TEX_THIS texture_cwrap_key(tex_t *t, buf_t *b, const int32_t *pts, int n, const int32_t *uv, uint8_t *cache) {
    if (NEEDS_ORIG(b)) return orig_texture_cwrap_key(t, b, pts, n, uv, cache);
    *(int32_t *)(cache + 4) = 0;
    begin(b, pts);
    T(0x9bb4f4) = P32(pts);
    T(0x9bb544) = P32(t->data);
    T(0x9bb50c) = (uint32_t)t->pitch;
    T(0x9bb4c0) = (uint32_t)t->height;
    T(0x9bb490) = P32(uv);
    T(0x9bb4b0) = (uint32_t)n;
    T(0x9bb514) = T(0x9bb548);
    T(0x9bb49c) = (uint32_t)b->pitch;
    T(0x9bb4a8) = (uint32_t)t->pitch;
    int inside = poly_wrap(&WV_C_KEY, b, t, NULL, cache);
    unlock_dib(b);
    cache_end(cache, inside, 1);
    finit();
}

static inline void cwrap_shade(const struct wvariant *V, tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv,
                               uint8_t *cache) {
    *(int32_t *)(cache + 4) = 0;
    begin(b, pts);
    T(0x9bb514) = T(0x9bb548);
    T(0x9bb490) = P32(uv);
    T(0x9bb4f4) = P32(pts);
    T(0x9bb4b0) = (uint32_t)n;
    T(0x9bb4fc) = P32(z);
    T(0x9bb544) = P32(t->data);
    T(0x9bb49c) = (uint32_t)b->pitch;
    T(0x9bb4a8) = (uint32_t)t->pitch;
    clamp_z(z, n);
    int inside = poly_wrap(V, b, t, NULL, cache);
    end(b);
    cache_end(cache, inside, 0);
}
void TEX_THIS texture_cwrap_shade_key(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache) {
    if (NEEDS_ORIG(b)) return orig_texture_cwrap_shade_key(t, b, pts, z, n, uv, cache);
    cwrap_shade(&WV_C_SHADE_KEY, t, b, pts, z, n, uv, cache);
}
void TEX_THIS texture_cwrap_shade_key_2(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache) {
    if (NEEDS_ORIG(b)) return orig_texture_cwrap_shade_key_2(t, b, pts, z, n, uv, cache);
    cwrap_shade(&WV_C_SHADE_KEY_2, t, b, pts, z, n, uv, cache);
}

void TEX_THIS texture_cwrap_coast(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int n,
                                  const int32_t *uv, uint8_t *cache) {
    if (NEEDS_ORIG(b)) return orig_texture_cwrap_coast(t, b, pts, z, over, table, n, uv, cache);
    if (!pts || !t->data || !z || !table || !over || !cache) return unlock_unlocked(b);
    *(int32_t *)(cache + 4) = 0;
    begin(b, pts);
    T(0x9bb4fc) = P32(z);
    T(0x9bb4f4) = P32(pts);
    T(0x9bb550) = P32(table);
    T(0x9bb544) = P32(t->data);
    T(0x9bb50c) = (uint32_t)t->pitch;
    T(0x9bb4c0) = (uint32_t)t->height;
    T(0x9bb4b0) = (uint32_t)n;
    T(0x9bb490) = P32(uv);
    T(0x9bb49c) = (uint32_t)b->pitch;
    T(0x9bb4a8) = (uint32_t)t->pitch;
    T(0x9bb554) = P32(over->data);
    int inside = over->data ? poly_wrap(&WV_C_COAST, b, t, over, cache) : 0;
    end(b);
    cache_end(cache, inside, 0);
}

// Draws nothing if no corner's shading value is under the threshold (which is also the key byte).
void TEX_THIS texture_cwrap_thr(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr, uint8_t *cache) {
    if (NEEDS_ORIG(b)) return orig_texture_cwrap_thr(t, b, pts, z, n, uv, thr, cache);
    *(int32_t *)(cache + 4) = 0;
    begin(b, pts);
    T(0x9bb514) = (uint32_t)thr;
    T(0x9bb490) = P32(uv);
    T(0x9bb4f4) = P32(pts);
    T(0x9bb4b0) = (uint32_t)n;
    T(0x9bb4fc) = P32(z);
    T(0x9bb544) = P32(t->data);
    T(0x9bb49c) = (uint32_t)b->pitch;
    T(0x9bb4a8) = (uint32_t)t->pitch;
    int i = 0;
    while (i < n && z[i] >= thr) i++;
    int inside = i != n ? poly_wrap(&WV_C_THR, b, t, NULL, cache) : 0;
    end(b);
    cache_end(cache, inside, 0);
}

// The `color == -1` wrappers.
void TEX_THIS texture_cwrap_key_2(tex_t *t, buf_t *b, const int32_t *pts, int n, const int32_t *uv, uint8_t *cache, int color) {
    if (color == -1) texture_cwrap_key(t, b, pts, n, uv, cache);
}
void TEX_THIS texture_cwrap_shade_key_3(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache,
                                        int color) {
    if (color == -1) texture_cwrap_shade_key(t, b, pts, z, n, uv, cache);
}
void TEX_THIS texture_cwrap_shade_key_4(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache,
                                        int color) {
    if (color == -1) texture_cwrap_shade_key_2(t, b, pts, z, n, uv, cache);
}
void TEX_THIS texture_cwrap_coast_2(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int n,
                                    const int32_t *uv, uint8_t *cache, int color) {
    if (color == -1) texture_cwrap_coast(t, b, pts, z, over, table, n, uv, cache);
}
void TEX_THIS texture_cwrap_thr_2(tex_t *t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr, uint8_t *cache,
                                  int color) {
    if (color == -1) texture_cwrap_thr(t, b, pts, z, n, uv, thr, cache);
}

// ---- Cutting a texture out of a Buffer -----------------------------------------------------
//
// Makes the texture from the rectangle (x, y, w, h) of the Buffer: a block of the game's heap
// holding the pixels row after row (what it held before is freed, unless it came from a pool),
// the size, and the corners of the picture for a four-point polygon and an eight-point one
// (the corners and the middles of the sides, in pixels). 0x10 if there is no Buffer, 3 if the
// rectangle is past the Buffer, 7 if the corner has no pixels behind it, 4 if memory ran out.
// A pool, and a Buffer drawing into a DirectDraw surface, are left to the original.
// A new Texture holds nothing (its corner coordinates are left as they were). Returns itself.
void *TEX_THIS texture_ctor(tex_t *t) {
    t->data = NULL, t->pitch = 0, t->height = 0, t->ready = 0;
    return t;
}
// The picture is freed unless it is another's (extract sets `ready` for a picture it was given),
// and then the pointer is cleared; one that is not freed is left in the pointer.
void TEX_THIS texture_dtor(tex_t *t) {
    if (t->data && !t->ready) game_free(t->data), t->data = NULL;
}
// The same, and the size and `ready` are cleared whatever happened.
void TEX_THIS texture_close(tex_t *t) {
    texture_dtor(t);
    t->pitch = 0, t->height = 0, t->ready = 0;
}

int TEX_THIS texture_extract_2(tex_t *t, buf_t *b, int x, int y, int w, int h, void *pool) {
    if (!b) return 0x10;
    if (b->dd || pool) return orig_texture_extract_2(t, b, x, y, w, h, pool);
    if (t->data && !t->ready) game_free(t->data), t->data = NULL;
    t->pitch = 0, t->height = 0, t->ready = 0;
    if (x + w > b->width || y + h > -b->neg_height) return 3;
    t->height = h, t->pitch = w;
    if (x >= b->width || y >= -b->neg_height) return 7;
    b->base = b->bits;
    if (!b->base) return 7;
    b->locks++;
    const uint8_t *src = b->base + (intptr_t)b->pitch * y + x;
    t->data = game_mem_get((size_t)h * w);
    if (!t->data) {
        t->pitch = 0, t->height = 0, t->ready = 0;
        unlock_dib(b);
        return 4;
    }
    uint8_t *dst = t->data;
    for (int r = h; r; r--, dst += w, src += b->pitch) memcpy(dst, src, (size_t)w);
    unlock_dib(b);
    int hw = w / 2 - 1, hh = h / 2 - 1;
    const int32_t uv4[8] = {0, 0, w - 1, 0, w - 1, h - 1, 0, h - 1};
    const int32_t uv8[16] = {0, 0, hw, 0, w - 1, 0, w - 1, hh, w - 1, h - 1, hw, h - 1, 0, h - 1, 0, hh};
    memcpy(t->uv4, uv4, sizeof uv4);
    memcpy(t->uv8, uv8, sizeof uv8);
    return 0;
}

// The same for a rectangle (left, top, right, bottom); 0x10 if there is none. (The third
// argument the game passes is not used.)
int TEX_THIS texture_extract(tex_t *t, buf_t *b, const int32_t *rect, void *unused) {
    (void)unused;
    if (!rect) return 0x10;
    return texture_extract_2(t, b, rect[0], rect[1], rect[2] - rect[0], rect[3] - rect[1], NULL);
}

// ---- Shadow checks ----------------------------------------------------------------
//
// A check puts back what a fill may write: the buffer object (its lock
// fields), the scratch, the little table, the shading values it cuts, and
// the pixels of the rows the polygon covers (a pixel past the clip's right
// edge for the fills that wrap). For a sweep's scratch buffer everything is,
// to catch a stray write as well.

static int sweep_everything;

static void writes_scratch(struct hook_writes *w) {
    // Everything but the stack pointer the loops keep at 0x9bb4ac.
    hooks_writes_add(w, S8, 0x9bb4ac - 0x9bb490);
    hooks_writes_add(w, S8 + (0x9bb4b0 - 0x9bb490), 0x9bb570 - 0x9bb4b0);
    hooks_writes_add(w, &TBL(0), 8);
}

static void writes_pixels(struct hook_writes *w, buf_t *b, const int32_t *pts, int n) {
    if (!b->bits || b->dd) return;
    int32_t rows = -b->neg_height;
    if (rows < 0) rows = 0;
    intptr_t pitch = b->pitch;
    if (sweep_everything) {
        size_t len = (size_t)(pitch > 0 ? pitch : -pitch) * (size_t)rows + 8;
        hooks_writes_add(w, pitch > 0 ? (void *)b->bits : (void *)(b->bits + pitch * (rows - 1)), len);
        return;
    }
    if (!pts || n <= 0) return;
    int32_t miny = 0x7fff, maxy = (int32_t)0xffff8003;
    for (int i = 0; i < n; i++) {
        int32_t y = pts[i * 2 + 1];
        if (y < miny) miny = y;
        if (y > maxy) maxy = y;
    }
    if (miny < b->clip[1]) miny = b->clip[1];
    if (maxy > b->clip[3]) maxy = b->clip[3];
    if (miny >= maxy) return;
    int32_t left = b->clip[0], right = b->clip[2];
    uint8_t *r0 = b->bits + pitch * miny + left, *r1 = b->bits + pitch * (maxy - 1) + right + 1;
    uint8_t *lo = r0 < r1 ? r0 : r1, *hi = r0 < r1 ? r1 : r0;
    hooks_writes_add(w, lo, (size_t)(hi - lo) + 1);
}

static void writes_fill(struct hook_writes *w, buf_t *b, const int32_t *pts, int n, int32_t *z, int clamp) {
    writes_scratch(w);
    if (!b) return;
    hooks_writes_add(w, (void *)b, sizeof *b);
    if (clamp && z && n > 0) hooks_writes_add(w, z, (size_t)n * 4);
    writes_pixels(w, b, pts, n);
}

#define TEX_WRITER(fn, params, args, writes, fmt, ...)                      \
    SHADOW_WRITER_BODY(void, fn, params, args, writes, fmt, __VA_ARGS__)    \
    static void THISCALL shadow_##fn params {                               \
        if (hooks_nested || NEEDS_ORIG(b)) {                                \
            orig_##fn args;                                                 \
            return;                                                         \
        }                                                                   \
        if (shadow_bypass()) {                                              \
            fn args;                                                        \
            return;                                                         \
        }                                                                   \
        stats_##fn.calls++;                                                 \
        shadow_tick(TEXTURE);                                               \
        check_##fn args;                                                    \
    }

// The fills with a number of corners and a table of them.
#define DETAIL_N(pts, n) (n), (pts) ? (pts)[0] : 0, (pts) ? (pts)[1] : 0, b->clip[0], b->clip[1], b->clip[2], b->clip[3]
#define FMT_N "n %d p0 %d,%d clip %d,%d,%d,%d"

TEX_WRITER(texture_draw_trans, (tex_t * t, buf_t *b, const int32_t *pts, int n, const int32_t *uv), (t, b, pts, n, uv),
           writes_fill(&w_, b, pts, n, NULL, 0), FMT_N, DETAIL_N(pts, n))
TEX_WRITER(texture_draw_trans_2, (tex_t * t, buf_t *b, const int32_t *pts, int big), (t, b, pts, big),
           writes_fill(&w_, b, pts, big ? 8 : 4, NULL, 0), FMT_N, DETAIL_N(pts, big ? 8 : 4))
TEX_WRITER(texture_draw_trans_3, (tex_t * t, buf_t *b, const int32_t *pts, int big), (t, b, pts, big),
           writes_fill(&w_, b, pts, big ? 8 : 4, NULL, 0), FMT_N, DETAIL_N(pts, big ? 8 : 4))
TEX_WRITER(texture_draw_upper_threshold_trans, (tex_t * t, buf_t *b, const int32_t *pts, int n, const int32_t *uv), (t, b, pts, n, uv),
           writes_fill(&w_, b, pts, n, NULL, 0), FMT_N, DETAIL_N(pts, n))
TEX_WRITER(texture_draw_trans_6, (tex_t * t, buf_t *b, const int32_t *pts, int n, const int32_t *uv, int color), (t, b, pts, n, uv, color),
           writes_fill(&w_, b, pts, n, NULL, 0), FMT_N " color %d", DETAIL_N(pts, n), color)
TEX_WRITER(texture_draw_upper_threshold_trans_2, (tex_t * t, buf_t *b, const int32_t *pts, int n, const int32_t *uv, int color),
           (t, b, pts, n, uv, color), writes_fill(&w_, b, pts, n, NULL, 0), FMT_N " color %d", DETAIL_N(pts, n), color)
TEX_WRITER(texture_draw, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr),
           (t, b, pts, z, n, uv, thr), writes_fill(&w_, b, pts, n, z, 0), FMT_N " thr %d", DETAIL_N(pts, n), thr)
TEX_WRITER(texture_draw_2, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv), (t, b, pts, z, n, uv),
           writes_fill(&w_, b, pts, n, z, 1), FMT_N, DETAIL_N(pts, n))
TEX_WRITER(texture_draw_trans_4, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv), (t, b, pts, z, n, uv),
           writes_fill(&w_, b, pts, n, z, 1), FMT_N, DETAIL_N(pts, n))
TEX_WRITER(texture_draw_trans_5, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int color),
           (t, b, pts, z, n, uv, color), writes_fill(&w_, b, pts, n, z, 1), FMT_N " color %d", DETAIL_N(pts, n), color)
TEX_WRITER(texture_draw_3, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int color),
           (t, b, pts, z, n, uv, color), writes_fill(&w_, b, pts, n, z, 1), FMT_N " color %d", DETAIL_N(pts, n), color)
TEX_WRITER(texture_draw_4, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr, int color),
           (t, b, pts, z, n, uv, thr, color), writes_fill(&w_, b, pts, n, z, 0), FMT_N " thr %d color %d", DETAIL_N(pts, n), thr, color)
TEX_WRITER(texture_draw_mask_dest, (tex_t * t, buf_t *b, const int32_t *pts, const uint8_t *mask, const uint8_t *table, int n, const int32_t *uv),
           (t, b, pts, mask, table, n, uv), writes_fill(&w_, b, pts, n, NULL, 0), FMT_N, DETAIL_N(pts, n))
TEX_WRITER(texture_draw_coast, (tex_t * t, buf_t *b, const int32_t *pts, const int32_t *z, const tex_t *over, const uint8_t *table, int n, const int32_t *uv),
           (t, b, pts, z, over, table, n, uv), writes_fill(&w_, b, pts, n, NULL, 0), FMT_N, DETAIL_N(pts, n))
TEX_WRITER(texture_draw_coast_2, (tex_t * t, buf_t *b, const int32_t *pts, const int32_t *z, const tex_t *over, const uint8_t *table, int n, const int32_t *uv, int color),
           (t, b, pts, z, over, table, n, uv, color), writes_fill(&w_, b, pts, n, NULL, 0), FMT_N " color %d", DETAIL_N(pts, n), color)

// The edge set-up writes the edge (13 ints, 15 for the shaded one).
SHADOW_WRITER(TEXTURE, int, texture_setup_edge, (int32_t * e, int idx), (e, idx), hooks_writes_add(&w_, e, 13 * 4), "idx %d dir %d", idx, e[0])
SHADOW_WRITER(TEXTURE, int, texture_setup_edge_gouraud, (int32_t * e, int idx), (e, idx), hooks_writes_add(&w_, e, 15 * 4), "idx %d dir %d", idx, e[0])


// ---- The shaded quad ------------------------------------------------------------------------
//
// 0x626a00, which nothing in the game calls either, fills a four-cornered polygon with a colour
// that changes smoothly from corner to corner (Gouraud shading of the palette index): each corner
// has an int, and every pixel gets the integer part of the value worked out for it. It keeps its
// state in words of its own at 0x9bc00c..0x9bc04b (`game_quad_vars`) and sets its edges up with a
// helper of its own, 0x626900, the shaded edge set-up with four corners and no texture.
//   9bc00c the locked pixels         9bc010 the lowest corner (the largest y, the first of them)
//   9bc014 right x of the row        9bc018 the corners           9bc01c, 9bc044 clip left, right
//   9bc020 clip top (then its row)   9bc024 shading of the row (16.16, then 24.8 once clipped)
//   9bc028 left x of the row         9bc02c the corners' shading values
//   9bc034 the shading step across the row (8.8, 16 bits)       9bc03c the row
//   9bc040 the pitch                 9bc048 clip bottom (then its row)
// Quirks kept: a row is drawn from its left x to its right x inclusive (one pixel more than the
// width, also at the clip's right edge); the step is made from the row's width and shading in
// single precision with truncation and stored as a 16-bit int (0x8000 when it does not fit); the
// clip's left cut moves the shading on by the step (read as an unsigned 16-bit 8.8 number) times the cut,
// shifted down 8 and added to the 16.16 shading, so by a fraction only, and the clipped row starts with
// the unclipped row's colour; when the left
// edge runs out the right edge is not stepped for that row; and the last row (where an edge runs
// out) is still drawn.

#define Q(a) (*(int32_t *)(game_quad_vars + ((a)-0x9bc00c)))
#define QW(a) (*(uint16_t *)(game_quad_vars + ((a)-0x9bc00c)))

int texture_quad_edge(int32_t *e, int idx) {
    if (idx == Q(0x9bc010)) return 0;
    const int32_t *pts = (const int32_t *)PTR(Q(0x9bc018));
    int next;
    int32_t dy;
    for (;;) {
        next = idx + e[0];
        if (next > 3)
            next = 0;
        else if (next < 0)
            next = 3;
        dy = pts[next * 2 + 1] - pts[idx * 2 + 1];
        e[1] = dy;
        if (dy != 0) break;
        idx = next;
        if (next == Q(0x9bc010)) return 0;
    }
    if (dy <= 0) return 0;
    int32_t dy16 = shl16(dy);
    e[2] = next;
    e[7] = pts[idx * 2];
    int32_t dx = pts[next * 2] - pts[idx * 2];
    e[8] = dx / e[1];
    if (dx < 0) {
        e[9] = -1;
        e[10] = 1 - e[1];
        dx = -dx;
    } else {
        e[9] = 1;
        e[10] = 0;
    }
    e[11] = dx % e[1];
    e[12] = e[1];
    const int32_t *z = (const int32_t *)PTR(Q(0x9bc02c));
    e[13] = shl16(z[idx]);
    e[14] = fixdiv(shl16(z[next]) - e[13], dy16);
    return 1;
}

// The step across a row: shading change / (width << 16), times 256, as the original's FPU makes
// it (single precision, truncation), stored as a 16-bit int.
static void quad_step(int32_t dz, int32_t w) {
    static const float k256 = 256.0f;
    static const uint16_t cw = 0x0c7f;
    __asm__ volatile("fldcw %[cw]\n\t"
                     "fildl %[dz]\n\t"
                     "fildl %[w]\n\t"
                     ".byte 0xde, 0xf9\n\t"  // fdivp st(1), st: dz / w
                     "fmuls %[k]\n\t"
                     "fistps %[o]\n\t"
                     : [o] "=m"(QW(0x9bc034))
                     : [cw] "m"(cw), [dz] "m"(dz), [w] "m"(w), [k] "m"(k256)
                     : "memory", "st", "st(1)");
}

static void quad_edge_step(struct edge *e) {
    e->z = (int32_t)((uint32_t)e->z + (uint32_t)e->dz);
    e->x = (int32_t)((uint32_t)e->x + (uint32_t)e->dxq);
    e->err = (int32_t)((uint32_t)e->err + (uint32_t)e->rem);
    if (e->err > 0) {
        e->x = (int32_t)((uint32_t)e->x + (uint32_t)e->xstep);
        e->err = (int32_t)((uint32_t)e->err - (uint32_t)e->den);
    }
}

// Two span fillers on the same words that nothing calls either (0x6265a0, 0x626d90): the row 9bc03c from x0 up to x1
// (x1 not included), cut to the clip's left and right; nothing when the span starts at or right of the clip's right
// edge, ends at or left of its left edge, or is empty. The first fills with the colour byte at 9bc008, the second
// passes each pixel through the table at 9bc030. Their row address is row * pitch (a 32-bit product) + x0 + pixels.
static uint8_t *quad_span(int x0, int x1, int *n) {
    if (x1 <= Q(0x9bc01c) || x0 >= Q(0x9bc044) || x1 - x0 <= 0) return NULL;
    if (x1 >= Q(0x9bc044)) x1 = Q(0x9bc044);
    if (x0 < Q(0x9bc01c)) x0 = Q(0x9bc01c);
    *n = x1 - x0;
    if (*n <= 0) return NULL;
    return (uint8_t *)PTR((uint32_t)(Q(0x9bc03c) * Q(0x9bc040) + x0 + Q(0x9bc00c)));
}
void texture_quad_span_fill(int x0, int x1) {
    int n;
    uint8_t *p = quad_span(x0, x1, &n);
    if (!p) return;
    uint8_t c = *(uint8_t *)(game_quad_vars + (0x9bc008 - 0x9bc00c));
    while (n--) *p++ = c;
}
void texture_quad_span_map(int x0, int x1) {
    int n;
    uint8_t *p = quad_span(x0, x1, &n);
    if (!p) return;
    const uint8_t *table = (const uint8_t *)PTR(Q(0x9bc030));
    for (; n--; p++) *p = table[*p];
}

int texture_quad(buf_t *b, const int32_t *pts, const int32_t *z) {
    if (!pts || !z) return 0x10;
    if (NEEDS_ORIG(b)) return orig_texture_quad(b, pts, z);
    lock_dib(b);
    Q(0x9bc00c) = (int32_t)P32(b->bits);
    finit();
    Q(0x9bc018) = (int32_t)P32(pts);
    Q(0x9bc02c) = (int32_t)P32(z);
    int32_t pitch = b->pitch;
    Q(0x9bc040) = pitch;
    Q(0x9bc044) = b->clip[2];
    Q(0x9bc01c) = b->clip[0];
    Q(0x9bc048) = b->clip[3];
    Q(0x9bc020) = b->clip[1];
    // The highest and lowest corners (the first of each).
    int32_t miny = 0x7fff, maxy = (int32_t)0xffff8003;
    int top = 0;
    for (int i = 0; i < 4; i++) {
        int32_t y = pts[i * 2 + 1];
        if (y < miny) miny = y, top = i;
        if (y > maxy) maxy = y, Q(0x9bc010) = i;
    }
    if (miny < maxy) {
        uint32_t px = P32(b->bits);
        Q(0x9bc03c) = (int32_t)(px + (uint32_t)(pitch * miny));
        Q(0x9bc048) = (int32_t)(px + (uint32_t)(pitch * Q(0x9bc048)));
        Q(0x9bc020) = (int32_t)(px + (uint32_t)(pitch * Q(0x9bc020)));
        struct edge A = {.dir = -1}, B = {.dir = 1};
        if (texture_quad_edge(&A.dir, top) && texture_quad_edge(&B.dir, top)) {
            int32_t w = shl16(B.x - A.x), dz = 0;
            if (w > 0) dz = B.z - A.z;
            int done = 0;
            // (The row is compared with the clip's bottom before the first row and after each
            // step, so a row past it still steps the edges.)
            if (Q(0x9bc03c) < Q(0x9bc048)) for (;;) {
                Q(0x9bc014) = B.x, Q(0x9bc028) = A.x, Q(0x9bc024) = A.z;
                if (--A.rows == 0) {
                    if (!texture_quad_edge(&A.dir, A.next)) done = 1;
                } else {
                    quad_edge_step(&A);
                }
                if (!done) {
                    if (--B.rows == 0) {
                        if (!texture_quad_edge(&B.dir, B.next)) done = 1;
                    } else {
                        quad_edge_step(&B);
                    }
                }
                if (w > 0) quad_step(dz, w);
                w = shl16(B.x - A.x);
                if (w > 0) dz = B.z - A.z;
                if (Q(0x9bc03c) >= Q(0x9bc048)) break;
                int32_t right = Q(0x9bc014), left = Q(0x9bc028);
                if (Q(0x9bc03c) >= Q(0x9bc020) && right > Q(0x9bc01c) && left < Q(0x9bc044) && right - left > 0) {
                    if (right >= Q(0x9bc044)) right = Q(0x9bc044);
                    if (left < Q(0x9bc01c)) {
                        int64_t cut = (int64_t)(uint32_t)QW(0x9bc034) * (int64_t)(Q(0x9bc01c) - left);
                        Q(0x9bc024) = (int32_t)((uint32_t)(cut >> 8) + (uint32_t)Q(0x9bc024));
                        left = Q(0x9bc01c);
                        Q(0x9bc028) = left;
                    }
                    uint8_t *p = PTR(Q(0x9bc03c) + Q(0x9bc028));
                    uint32_t v = (uint32_t)Q(0x9bc024) >> 8;
                    uint16_t step = QW(0x9bc034);
                    int32_t n = right - left;  // (at least one pixel, even when the clip is turned round)
                    do {
                        *p++ = (uint8_t)(v >> 8);
                        v = (v & 0xffff0000u) | (uint16_t)((uint16_t)v + step);
                    } while (--n >= 0);
                }
                if (done) break;
                Q(0x9bc03c) += pitch;
            }
        }
    }
    unlock_dib(b);
    finit();
    return 0;
}

// ---- Checks of the uncalled fills ----
//
// No game code reaches these: the sweep calls the checks directly.

#define CACHE_SIZE (8 + 10 * 0x3c)
#define WRITES_CACHE(c) ((c) ? hooks_writes_add(&w_, (c), CACHE_SIZE) : (void)0)
#define NBIG(big) ((big) ? 8 : 4)

TEX_WRITER(texture_wrap_shade_key, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int big), (t, b, pts, z, big),
           writes_fill(&w_, b, pts, NBIG(big), NULL, 0), FMT_N, DETAIL_N(pts, NBIG(big)))
TEX_WRITER(texture_wrap_shade, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int big), (t, b, pts, z, big),
           writes_fill(&w_, b, pts, NBIG(big), NULL, 0), FMT_N, DETAIL_N(pts, NBIG(big)))
TEX_WRITER(texture_wrap_coast_shade, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int big),
           (t, b, pts, z, over, table, big), writes_fill(&w_, b, pts, NBIG(big), NULL, 0), FMT_N, DETAIL_N(pts, NBIG(big)))
TEX_WRITER(texture_wrap_coast_dark,
           (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int n, const int32_t *uv, int thr,
            const uint8_t *table2),
           (t, b, pts, z, over, table, n, uv, thr, table2), writes_fill(&w_, b, pts, n, NULL, 0), FMT_N " thr %d", DETAIL_N(pts, n), thr)
TEX_WRITER(texture_wrap_coast_dark_2,
           (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int n, const int32_t *uv, int thr,
            const uint8_t *table2, int color),
           (t, b, pts, z, over, table, n, uv, thr, table2, color), writes_fill(&w_, b, pts, n, NULL, 0), FMT_N " color %d", DETAIL_N(pts, n),
           color)
TEX_WRITER(texture_rows_coast,
           (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, const uint8_t *words, int big),
           (t, b, pts, z, over, table, words, big), writes_fill(&w_, b, pts, NBIG(big), NULL, 0), FMT_N, DETAIL_N(pts, NBIG(big)))
TEX_WRITER(texture_cwrap_key, (tex_t * t, buf_t *b, const int32_t *pts, int n, const int32_t *uv, uint8_t *cache), (t, b, pts, n, uv, cache),
           (writes_fill(&w_, b, pts, n, NULL, 0), WRITES_CACHE(cache)), FMT_N " flags %d", DETAIL_N(pts, n), cache[0])
TEX_WRITER(texture_cwrap_shade_key, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache),
           (t, b, pts, z, n, uv, cache), (writes_fill(&w_, b, pts, n, z, 1), WRITES_CACHE(cache)), FMT_N " flags %d", DETAIL_N(pts, n),
           cache[0])
TEX_WRITER(texture_cwrap_shade_key_2, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache),
           (t, b, pts, z, n, uv, cache), (writes_fill(&w_, b, pts, n, z, 1), WRITES_CACHE(cache)), FMT_N " flags %d", DETAIL_N(pts, n),
           cache[0])
TEX_WRITER(texture_cwrap_coast,
           (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int n, const int32_t *uv,
            uint8_t *cache),
           (t, b, pts, z, over, table, n, uv, cache), (writes_fill(&w_, b, pts, n, NULL, 0), WRITES_CACHE(cache)), FMT_N, DETAIL_N(pts, n))
TEX_WRITER(texture_cwrap_thr, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr, uint8_t *cache),
           (t, b, pts, z, n, uv, thr, cache), (writes_fill(&w_, b, pts, n, NULL, 0), WRITES_CACHE(cache)), FMT_N " thr %d", DETAIL_N(pts, n),
           thr)

// The shaded quad writes its words, the buffer and the rows it covers; its edge set-up the edge.
static void writes_quad(struct hook_writes *w, buf_t *b, const int32_t *pts) {
    hooks_writes_add(w, game_quad_vars, 0x40);
    if (!b || !pts) return;
    hooks_writes_add(w, (void *)b, sizeof *b);
    writes_pixels(w, b, pts, 4);
}
// The span fillers write within the row they are given (the sweep's buffer).
static buf_t *span_fill_buf;
static void writes_quad_span(struct hook_writes *w) {
    if (span_fill_buf) hooks_writes_add(w, span_fill_buf->bits, (size_t)span_fill_buf->pitch * (size_t)-span_fill_buf->neg_height);
}
SHADOW_WRITER(TEXTURE, void, texture_quad_span_fill, (int x0, int x1), (x0, x1), writes_quad_span(&w_), "%d, %d", x0, x1)
SHADOW_WRITER(TEXTURE, void, texture_quad_span_map, (int x0, int x1), (x0, x1), writes_quad_span(&w_), "%d, %d", x0, x1)
SHADOW_WRITER_BODY(int, texture_quad, (buf_t * b, const int32_t *pts, const int32_t *z), (b, pts, z), writes_quad(&w_, b, pts),
                   FMT_N, DETAIL_N(pts, 4))
SHADOW_WRITER_ENTRY(TEXTURE, int, texture_quad, (buf_t * b, const int32_t *pts, const int32_t *z), (b, pts, z))
SHADOW_WRITER_BODY(int, texture_quad_edge, (int32_t * e, int idx), (e, idx), hooks_writes_add(&w_, e, 15 * 4), "idx %d dir %d", idx, e[0])
SHADOW_WRITER_ENTRY(TEXTURE, int, texture_quad_edge, (int32_t * e, int idx), (e, idx))

// The wrappers: the same with their colour argument.
SHADOW_DECLARE_T(void, texture_cwrap_key_2, (tex_t * t, buf_t *b, const int32_t *pts, int n, const int32_t *uv, uint8_t *cache, int color))
SHADOW_DECLARE_T(void, texture_cwrap_shade_key_3, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache, int color))
SHADOW_DECLARE_T(void, texture_cwrap_shade_key_4, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache, int color))
SHADOW_DECLARE_T(void, texture_cwrap_coast_2, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int n, const int32_t *uv, uint8_t *cache, int color))
SHADOW_DECLARE_T(void, texture_cwrap_thr_2, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr, uint8_t *cache, int color))
TEX_WRITER(texture_cwrap_key_2, (tex_t * t, buf_t *b, const int32_t *pts, int n, const int32_t *uv, uint8_t *cache, int color),
           (t, b, pts, n, uv, cache, color), (writes_fill(&w_, b, pts, n, NULL, 0), WRITES_CACHE(cache)), FMT_N " color %d",
           DETAIL_N(pts, n), color)
TEX_WRITER(texture_cwrap_shade_key_3, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache, int color),
           (t, b, pts, z, n, uv, cache, color), (writes_fill(&w_, b, pts, n, z, 1), WRITES_CACHE(cache)), FMT_N " color %d",
           DETAIL_N(pts, n), color)
TEX_WRITER(texture_cwrap_shade_key_4, (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache, int color),
           (t, b, pts, z, n, uv, cache, color), (writes_fill(&w_, b, pts, n, z, 1), WRITES_CACHE(cache)), FMT_N " color %d",
           DETAIL_N(pts, n), color)
TEX_WRITER(texture_cwrap_coast_2,
           (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, const tex_t *over, const uint8_t *table, int n, const int32_t *uv,
            uint8_t *cache, int color),
           (t, b, pts, z, over, table, n, uv, cache, color), (writes_fill(&w_, b, pts, n, NULL, 0), WRITES_CACHE(cache)), FMT_N " color %d",
           DETAIL_N(pts, n), color)
TEX_WRITER(texture_cwrap_thr_2,
           (tex_t * t, buf_t *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr, uint8_t *cache, int color),
           (t, b, pts, z, n, uv, thr, cache, color), (writes_fill(&w_, b, pts, n, NULL, 0), WRITES_CACHE(cache)), FMT_N " color %d",
           DETAIL_N(pts, n), color)

// The plain wrapping coast fills read a word below their entry stack pointer (see above): their
// checks call both runs through stale_call, which puts the same made-up word there first. A
// game call (there are none) runs the original.
uint32_t texture_stale_call(void *fn, void *self, const uint32_t *args, int nargs, uint32_t value, int off);
__asm__(".text\n"
        ".globl texture_stale_call\n"
        "texture_stale_call:\n"
        "    push %ebp\n"
        "    mov %esp, %ebp\n"
        "    push %esi\n"
        "    push %edi\n"
        "    push %ebx\n"
        "    mov 20(%ebp), %ecx\n"
        "    mov 16(%ebp), %esi\n"
        "    lea (%esi,%ecx,4), %edx\n"
        "1:  test %ecx, %ecx\n"
        "    jz 2f\n"
        "    sub $4, %edx\n"
        "    pushl (%edx)\n"
        "    dec %ecx\n"
        "    jmp 1b\n"
        "2:  mov 24(%ebp), %eax\n"
        "    mov 28(%ebp), %edx\n"
        "    lea -4(%esp), %ebx\n"
        "    sub %edx, %ebx\n"
        "    mov %eax, (%ebx)\n"
        "    mov 12(%ebp), %ecx\n"
        "    call *8(%ebp)\n"
        "    lea -12(%ebp), %esp\n"
        "    pop %ebx\n"
        "    pop %edi\n"
        "    pop %esi\n"
        "    pop %ebp\n"
        "    ret\n");
static uint32_t sweep_stale;

#define P_COAST (tex_t * t, buf_t *b, const int32_t *pts, const tex_t *over, const uint8_t *table, int n, const int32_t *uv)
#define P_COAST_OWN (tex_t * t, buf_t *b, const int32_t *pts, const tex_t *over, const uint8_t *table, int big)
#define P_COAST_2 (tex_t * t, buf_t *b, const int32_t *pts, const tex_t *over, const uint8_t *table, int n, const int32_t *uv, int color)
static void check_texture_wrap_coast P_COAST {
    const uint32_t args[] = {P32(b), P32(pts), P32(over), P32(table), (uint32_t)n, P32(uv)};
    struct hook_writes w_ = {0};
    writes_fill(&w_, b, pts, n, NULL, 0);
    hooks_writes_begin(&w_);
    hooks_nested++;
    texture_stale_call((void *)orig_texture_wrap_coast, t, args, 6, sweep_stale, 0x48);
    hooks_nested--;
    hooks_writes_middle(&w_);
    texture_stale_call((void *)texture_wrap_coast, t, args, 6, sweep_stale, 0x48);
    const char *diff_ = hooks_writes_end(&w_, 0, 0);
    if (diff_) hooks_mismatch(&stats_texture_wrap_coast, "(" FMT_N " stale 0x%x) %s", DETAIL_N(pts, n), sweep_stale, diff_);
    hooks_ui_release();
}
static void check_texture_wrap_coast_own P_COAST_OWN {
    const uint32_t args[] = {P32(b), P32(pts), P32(over), P32(table), (uint32_t)big};
    struct hook_writes w_ = {0};
    writes_fill(&w_, b, pts, NBIG(big), NULL, 0);
    hooks_writes_begin(&w_);
    hooks_nested++;
    texture_stale_call((void *)orig_texture_wrap_coast_own, t, args, 5, sweep_stale, 0x48);
    hooks_nested--;
    hooks_writes_middle(&w_);
    texture_stale_call((void *)texture_wrap_coast_own, t, args, 5, sweep_stale, 0x48);
    const char *diff_ = hooks_writes_end(&w_, 0, 0);
    if (diff_) hooks_mismatch(&stats_texture_wrap_coast_own, "(" FMT_N " stale 0x%x) %s", DETAIL_N(pts, NBIG(big)), sweep_stale, diff_);
    hooks_ui_release();
}
// The wrapper pushes its six arguments and calls: the word is 0x1c bytes further down.
static void check_texture_wrap_coast_2 P_COAST_2 {
    const uint32_t args[] = {P32(b), P32(pts), P32(over), P32(table), (uint32_t)n, P32(uv), (uint32_t)color};
    struct hook_writes w_ = {0};
    writes_fill(&w_, b, pts, n, NULL, 0);
    hooks_writes_begin(&w_);
    hooks_nested++;
    texture_stale_call((void *)orig_texture_wrap_coast_2, t, args, 7, sweep_stale, 0x64);
    hooks_nested--;
    hooks_writes_middle(&w_);
    texture_stale_call((void *)texture_wrap_coast_2, t, args, 7, sweep_stale, 0x64);
    const char *diff_ = hooks_writes_end(&w_, 0, 0);
    if (diff_) hooks_mismatch(&stats_texture_wrap_coast_2, "(" FMT_N " color %d stale 0x%x) %s", DETAIL_N(pts, n), color, sweep_stale, diff_);
    hooks_ui_release();
}
// Their shadow entries go straight to the original, with no frame of their own, so that the
// word below the stack pointer stays where the original reads it (the game never calls them; the
// original wrapper's call of 0x61c630 in a check's first run comes here).
void THISCALL shadow_texture_wrap_coast P_COAST;
void THISCALL shadow_texture_wrap_coast_own P_COAST_OWN;
void THISCALL shadow_texture_wrap_coast_2 P_COAST_2;
__asm__(".text\n"
        ".globl shadow_texture_wrap_coast\n"
        "shadow_texture_wrap_coast:\n"
        "    jmp *orig_texture_wrap_coast\n"
        ".globl shadow_texture_wrap_coast_own\n"
        "shadow_texture_wrap_coast_own:\n"
        "    jmp *orig_texture_wrap_coast_own\n"
        ".globl shadow_texture_wrap_coast_2\n"
        "shadow_texture_wrap_coast_2:\n"
        "    jmp *orig_texture_wrap_coast_2\n");

// The spans write the scratch and the sweep's buffer (they are given no Buffer).
static buf_t *span_buf;
static void writes_span(struct hook_writes *w) {
    writes_scratch(w);
    if (span_buf) writes_pixels(w, span_buf, NULL, 0);
}
#define SPAN_CHECK(fn)                                                                                              \
    SHADOW_WRITER(TEXTURE, void, fn, (const int32_t *a, const int32_t *b), (a, b), writes_span(&w_), "x %d..%d row 0x%x", a[7], b[7], \
                  T(0x9bb508))
SPAN_CHECK(texture_span_copy)
SPAN_CHECK(texture_span_key)
SPAN_CHECK(texture_span_shade)
SPAN_CHECK(texture_span_coast)
SPAN_CHECK(texture_span_words)

SHADOW_WRITER(TEXTURE, int, texture_setup_edge_gouraud_2, (int32_t * e, int idx), (e, idx), hooks_writes_add(&w_, e, 15 * 4), "idx %d dir %d",
              idx, e[0])
SHADOW_WRITER(TEXTURE, int, texture_edge_next, (int32_t * e), (e), hooks_writes_add(&w_, e, 13 * 4), "rows %d next %d", e[1], e[2])
SHADOW_WRITER(TEXTURE, int, texture_edge_next_gouraud, (int32_t * e), (e), hooks_writes_add(&w_, e, 15 * 4), "rows %d next %d", e[1], e[2])
SHADOW_WRITER(TEXTURE, int, texture_edge_next_gouraud_2, (int32_t * e), (e), hooks_writes_add(&w_, e, 15 * 4), "rows %d next %d", e[1],
              e[2])
SHADOW_WRITER(TEXTURE, int, texture_setup_edge_cached, (int32_t * e, int idx, uint8_t *cache), (e, idx, cache),
              (hooks_writes_add(&w_, e, 13 * 4), hooks_writes_add(&w_, cache, CACHE_SIZE)), "idx %d dir %d flags %d", idx, e[0], cache[0])
SHADOW_WRITER(TEXTURE, int, texture_setup_edge_gouraud_cached, (int32_t * e, int idx, uint8_t *cache), (e, idx, cache),
              (hooks_writes_add(&w_, e, 15 * 4), hooks_writes_add(&w_, cache, CACHE_SIZE)), "idx %d dir %d flags %d", idx, e[0], cache[0])

// ---- Sweep ------------------------------------------------------------------------
//
// Fills made-up polygons on a made-up buffer, every way: every fill, with
// the polygon cut by the clip rectangle on every side, with textures that
// wrap and with others of any width, key colours, shading values in and out
// of range, and the early exits of the fills that check their arguments.

enum { SW = 61, SH = 40, SPITCH = 64 };

static uint32_t rng_state = 1;
static uint32_t rnd(void) {
    rng_state ^= rng_state << 13, rng_state ^= rng_state >> 17, rng_state ^= rng_state << 5;
    return rng_state;
}
static int rnd_to(int n) { return (int)(rnd() % (uint32_t)n); }

static void reset_buffer(buf_t *b, uint8_t *pixels) {
    memset(b, 0, sizeof *b);
    for (int i = 0; i < SPITCH * SH + 8; i++) pixels[i] = (uint8_t)rnd();
    b->bits = pixels;
    b->width = SW, b->neg_height = -SH, b->pitch = SPITCH;
    b->full[2] = SW, b->full[3] = SH;
    b->clip[2] = SW, b->clip[3] = SH;
    if (rnd_to(3)) {
        int l = rnd_to(SW), t = rnd_to(SH);
        b->clip[0] = l, b->clip[1] = t, b->clip[2] = l + 1 + rnd_to(SW - l), b->clip[3] = t + 1 + rnd_to(SH - t);
    }
    int nested = rnd_to(4) == 0 ? 1 + rnd_to(2) : 0;
    b->locks = nested;
    b->base = nested ? pixels : NULL;
}

// Textures of 64 KB, aligned, as the wrapping fills need, with a little past the end.
static uint8_t tex_a[0x20100] __attribute__((aligned(0x10000)));  // (the integer spans can read up to 128 KB in)
static uint8_t tex_b[0x11000] __attribute__((aligned(0x10000)));

// ---- The uncalled fills, spans and edge helpers ----

// A pitch of 64 KB, three rows: the key fill's integer spans take a row's pointer for its number
// (see poly_int), and with this pitch and 64 KB-aligned pixels the address they draw at falls on
// the first row instead of anywhere in memory.
static uint8_t wide_pixels[0x30000 + 8] __attribute__((aligned(0x10000)));
static uint8_t sweep_cache[CACHE_SIZE];
static uint8_t sweep_table2[0x10000];
static uint8_t sweep_words[256 + 8];
static uint32_t sweep_dtable[256];

// Runs ours on a copy of the state first: the original faults on a divide whose quotient does
// not fit (the spans' shading divide, whose high word is an edge's shading value), and such a
// case is left out.
static struct {
    tex_t *t, *over;
    buf_t *b;
    const int32_t *pts, *a, *e;
    int32_t *z;
    int big;
} probe;
static void probe_rows(void) {
    texture_rows_coast(probe.t, probe.b, probe.pts, probe.z, probe.over, (const uint8_t *)sweep_dtable, sweep_words, probe.big);
}
static void probe_span(void) { texture_span_shade(probe.a, probe.e); }
static int faults(void (*run)(void), buf_t *b) {
    static uint8_t scratch[0x9bb570 - 0x9bb490], pixels[SPITCH * SH + 8];
    static buf_t keep;
    memcpy(scratch, S8, sizeof scratch);
    memcpy(&keep, b, sizeof keep);
    memcpy(pixels, b->bits, sizeof pixels);
    div_fault = 0;
    run();
    memcpy(S8, scratch, sizeof scratch);
    memcpy(b, &keep, sizeof keep);
    memcpy(b->bits, pixels, sizeof pixels);
    return div_fault;
}

static void sweep_uncalled(buf_t *b, tex_t *tex, tex_t *over, int32_t *pts, int32_t *uv, const int32_t *zs, int n, int big, int thr,
                           int color, uint8_t *mask, int round, int k) {
    static int32_t z[8];
    tex_t wt = *tex, wo = *over;
    wt.pitch = 256, wt.height = 254, wo.pitch = 256, wo.height = 254;
    wo.ready = rnd_to(6) != 0;
    for (unsigned i = 0; i < sizeof sweep_table2; i += 4) *(uint32_t *)(sweep_table2 + i) = rnd();
    for (unsigned i = 0; i < sizeof sweep_words; i++) sweep_words[i] = rnd_to(3) ? 0 : (uint8_t)rnd();
    for (int i = 0; i < 256; i++) sweep_dtable[i] = rnd_to(4) ? (uint32_t)rnd_to(8) : rnd();
    T(0x9bb50c) = rnd_to(2) ? 256 : (uint32_t)(100 + rnd_to(156));  // the integer spans' pitch, which these fills leave as it was
    sweep_stale = rnd();
    if (rnd_to(3) == 0) sweep_stale &= 0xffff;
    int32_t *pz = (memcpy(z, zs, sizeof z), z);
    check_texture_wrap_shade_key(&wt, b, pts, pz, big);
    check_texture_wrap_shade(&wt, b, pts, pz, big);
    check_texture_wrap_coast(&wt, b, pts, &wo, mask, n, uv);
    check_texture_wrap_coast_own(&wt, b, pts, &wo, mask, big);
    check_texture_wrap_coast_2(&wt, b, pts, &wo, mask, n, uv, color);
    check_texture_wrap_coast_shade(&wt, b, pts, pz, &wo, mask, big);
    check_texture_wrap_coast_dark(&wt, b, pts, pz, &wo, mask, n, uv, thr, sweep_table2);
    check_texture_wrap_coast_dark_2(&wt, b, pts, pz, &wo, mask, n, uv, thr, sweep_table2, color);
    probe.t = &wt, probe.over = &wo, probe.b = b, probe.pts = pts, probe.z = pz, probe.big = big;
    if (!faults(probe_rows, b)) check_texture_rows_coast(&wt, b, pts, pz, &wo, (const uint8_t *)sweep_dtable, sweep_words, big);
    // The cached ones: the cache keeps what the earlier calls left; its flags are made up.
    sweep_cache[0] = (uint8_t)rnd_to(4);
    int ready = wt.ready;
    wt.ready = 1;  // (the key fill's integer spans need the wide buffer below)
    check_texture_cwrap_key(&wt, b, pts, n, uv, sweep_cache);
    check_texture_cwrap_key_2(&wt, b, pts, n, uv, sweep_cache, color);
    wt.ready = ready;
    sweep_cache[0] = (uint8_t)rnd_to(4);
    check_texture_cwrap_shade_key(&wt, b, pts, (memcpy(z, zs, sizeof z), z), n, uv, sweep_cache);
    check_texture_cwrap_shade_key_2(&wt, b, pts, (memcpy(z, zs, sizeof z), z), n, uv, sweep_cache);
    check_texture_cwrap_shade_key_3(&wt, b, pts, (memcpy(z, zs, sizeof z), z), n, uv, sweep_cache, color);
    check_texture_cwrap_shade_key_4(&wt, b, pts, (memcpy(z, zs, sizeof z), z), n, uv, sweep_cache, color);
    sweep_cache[0] = (uint8_t)rnd_to(4);
    check_texture_cwrap_coast(&wt, b, pts, pz, &wo, mask, n, uv, sweep_cache);
    check_texture_cwrap_coast_2(&wt, b, pts, pz, &wo, mask, n, uv, sweep_cache, color);
    check_texture_cwrap_thr(&wt, b, pts, pz, n, uv, thr, sweep_cache);
    check_texture_cwrap_thr_2(&wt, b, pts, pz, n, uv, thr, sweep_cache, color);
    if (k == 0 && round % 3 == 0) {
        static buf_t wb;
        memset(&wb, 0, sizeof wb);
        for (int i = 0; i < 3; i++)
            for (int x = 0; x < SPITCH; x++) wide_pixels[i * 0x10000 + x] = (uint8_t)rnd();
        wb.bits = wide_pixels, wb.width = SW, wb.neg_height = -3, wb.pitch = 0x10000;
        wb.full[2] = SW, wb.full[3] = 3;
        wb.clip[0] = rnd_to(8), wb.clip[1] = rnd_to(2), wb.clip[2] = SW - rnd_to(8), wb.clip[3] = 2 + rnd_to(2);
        wt.ready = 0;
        sweep_cache[0] = (uint8_t)rnd_to(4);
        check_texture_cwrap_key(&wt, &wb, pts, n, uv, sweep_cache);
        check_texture_cwrap_key_2(&wt, &wb, pts, n, uv, sweep_cache, color);
        wt.ready = ready;
    }
    if (round % 4 == 1) {  // the early exits
        tex_t blank = wt;
        blank.data = NULL;
        check_texture_wrap_coast(&blank, b, pts, &wo, mask, n, uv);
        check_texture_wrap_coast_dark(&wt, b, pts, pz, &wo, NULL, n, uv, thr, sweep_table2);
        check_texture_rows_coast(&wt, b, pts, pz, &wo, (const uint8_t *)sweep_dtable, NULL, big);
        check_texture_cwrap_coast(&wt, b, pts, NULL, &wo, mask, n, uv, sweep_cache);
        tex_t nothing = wo;
        nothing.data = NULL;
        check_texture_wrap_coast_own(&wt, b, pts, &nothing, mask, big);
        check_texture_rows_coast(&wt, b, pts, pz, &nothing, (const uint8_t *)sweep_dtable, sweep_words, big);
        check_texture_cwrap_coast(&wt, b, pts, pz, &nothing, mask, n, uv, sweep_cache);
    }
    // The spans and edge helpers, on edges set up from the table.
    T(0x9bb4f4) = P32(pts), T(0x9bb490) = P32(uv), T(0x9bb4fc) = P32(zs), TI(0x9bb4b0) = n;
    TI(0x9bb4b4) = rnd_to(n);
    T(0x9bb544) = P32(tex_a), T(0x9bb554) = P32(tex_b), T(0x9bb550) = P32(sweep_dtable), T(0x9bb55c) = P32(sweep_words);
    T(0x9bb4ec) = P32(b->bits), T(0x9bb49c) = (uint32_t)b->pitch, T(0x9bb514) = rnd() & 0xff;
    T(0x9bb4dc) = (uint32_t)b->clip[0], T(0x9bb534) = (uint32_t)b->clip[2];
    span_buf = b;
    for (int j = 0; j < 3; j++) {
        static int32_t ea[15], eb[15];
        ea[0] = -1, eb[0] = 1;
        if (!edge_setup(ea, rnd_to(n), 1) || !edge_setup(eb, rnd_to(n), 1)) continue;
        if (rnd_to(2)) ea[13] = eb[13] = 0;
        int row = b->clip[1] + rnd_to(b->clip[3] - b->clip[1]);
        T(0x9bb508) = (uint32_t)row;
        check_texture_span_copy(ea, eb);
        check_texture_span_key(ea, eb);
        check_texture_span_coast(ea, eb);
        check_texture_span_words(ea, eb);
        T(0x9bb508) = P32(b->bits) + (uint32_t)(row * b->pitch);
        probe.a = ea, probe.e = eb;
        if (!faults(probe_span, b)) check_texture_span_shade(ea, eb);
    }
    span_buf = NULL;
    // The shaded quad: four of the corners, with the shading values for colours.
    {
        static int32_t q[8], qz[4];
        for (int i = 0; i < 4; i++) {
            q[i * 2] = pts[(i % n) * 2], q[i * 2 + 1] = pts[(i % n) * 2 + 1];
            qz[i] = rnd_to(3) ? (int32_t)rnd_to(256) : zs[i];
        }
        check_texture_quad(b, q, qz);
        // More quads, with corners of their own (some in line, some off the buffer) and steep shading.
        for (int j = 0; j < 8; j++) {
            for (int i = 0; i < 4; i++) {
                q[i * 2] = rnd_to(SW + 60) - 30, q[i * 2 + 1] = rnd_to(4) ? rnd_to(SH + 40) - 20 : q[((i + 3) % 4) * 2 + 1];
                qz[i] = rnd_to(4) ? (int32_t)rnd_to(256) : (int32_t)rnd_to(1200) - 600;
            }
            check_texture_quad(b, q, qz);
        }
        if (round % 4 == 1) check_texture_quad(b, NULL, qz), check_texture_quad(b, q, NULL);
        // The two span fillers, on rows of the buffer with clips that cut them or miss them.
        span_fill_buf = b;
        for (int j = 0; j < 8; j++) {
            Q(0x9bc00c) = (int32_t)P32(b->bits), Q(0x9bc040) = b->pitch, Q(0x9bc03c) = rnd_to(SH);
            Q(0x9bc01c) = rnd_to(SW / 2), Q(0x9bc044) = Q(0x9bc01c) + rnd_to(SW - Q(0x9bc01c) + 1);
            *(uint8_t *)(game_quad_vars + (0x9bc008 - 0x9bc00c)) = (uint8_t)rnd();
            Q(0x9bc030) = (int32_t)P32(sweep_dtable);
            int x0 = rnd_to(SW + 20) - 10, x1 = rnd_to(4) ? x0 + rnd_to(SW) - 4 : x0;
            check_texture_quad_span_fill(x0, x1);
            check_texture_quad_span_map(x0, x1);
        }
        span_fill_buf = NULL;
        // Its edge set-up, from every corner both ways, with the lowest corner made up.
        Q(0x9bc018) = (int32_t)P32(q), Q(0x9bc02c) = (int32_t)P32(qz), Q(0x9bc010) = rnd_to(4);
        for (int idx = 0; idx < 4; idx++)
            for (int dir = -1; dir <= 1; dir += 2) {
                int32_t e[15];
                memset(e, 0x55, sizeof e), e[0] = dir;
                check_texture_quad_edge(e, idx);
            }
    }
    for (int idx = 0; idx < n; idx++)
        for (int dir = -1; dir <= 1; dir += 2) {
            int32_t e[15];
            memset(e, 0x55, sizeof e), e[0] = dir;
            check_texture_setup_edge_gouraud_2(e, idx);
            sweep_cache[0] = (uint8_t)rnd_to(4);
            memset(e, 0x55, sizeof e), e[0] = dir;
            check_texture_setup_edge_cached(e, idx, sweep_cache);
            memset(e, 0x55, sizeof e), e[0] = dir;
            check_texture_setup_edge_gouraud_cached(e, idx, sweep_cache);
            memset(e, 0x55, sizeof e), e[0] = dir;
            if (!edge_setup(e, idx, 1)) continue;
            e[1] = 1 + rnd_to(3);
            check_texture_edge_next(e);
            check_texture_edge_next_gouraud(e);
            check_texture_edge_next_gouraud_2(e);
        }
}

static void sweep_fill(buf_t *b, int round) {
    static tex_t tex, over;
    static int32_t pts[16], uv[16], z[8], pts4[8], pts8[16];
    static uint8_t mask[256], table[1280];
    for (int i = 0; i < 0x11000; i++) tex_a[i] = (uint8_t)(rnd_to(4) ? rnd_to(8) : rnd());
    for (int i = 0; i < 0x11000; i++) tex_b[i] = (uint8_t)rnd_to(4);
    for (int i = 0; i < 256; i++) mask[i] = (uint8_t)(rnd_to(3) == 0 ? 0 : rnd_to(4));
    for (int i = 0; i < 1280; i++) table[i] = (uint8_t)rnd();
    TBL(2) = -256, TBL(3) = 256;
    static const int widths[] = {256, 256, 64, 100, 128, 200};
    for (int k = 0; k < 6; k++) {
        int w = widths[rnd_to(6)];
        int h = 0x10000 / w - 2;
        if (h > 250) h = 250;
        memset(&tex, 0, sizeof tex);
        memset(&over, 0, sizeof over);
        tex.data = tex_a, tex.pitch = w, tex.height = h, tex.ready = rnd_to(6) != 0;
        over.data = tex_b, over.pitch = w, over.height = h;
        // Corners: random, a few of them in line; the texture coordinates stay inside the picture.
        int n = 3 + rnd_to(6);
        int style = rnd_to(4);
        for (int i = 0; i < n; i++) {
            if (style == 0) {  // a diamond-ish quad, as the map's tiles are
                static const int dx[4] = {0, 1, 0, -1}, dy[4] = {-1, 0, 1, 0};
                int cx = rnd_to(SW + 20) - 10, cy = rnd_to(SH + 20) - 10, r = 2 + rnd_to(18);
                n = 4;
                pts[i * 2] = cx + dx[i & 3] * r * 2, pts[i * 2 + 1] = cy + dy[i & 3] * r;
            } else {
                pts[i * 2] = rnd_to(SW + 60) - 30, pts[i * 2 + 1] = rnd_to(SH + 40) - 20;
            }
            uv[i * 2] = 4 + rnd_to(w - 8), uv[i * 2 + 1] = 4 + rnd_to(h - 8);
        }
        for (int i = 0; i < 4; i++) tex.uv4[i * 2] = 4 + rnd_to(w - 8), tex.uv4[i * 2 + 1] = 4 + rnd_to(h - 8);
        for (int i = 0; i < 8; i++) tex.uv8[i * 2] = 4 + rnd_to(w - 8), tex.uv8[i * 2 + 1] = 4 + rnd_to(h - 8);
        for (int i = 0; i < 4; i++) pts4[i * 2] = pts[(i % n) * 2], pts4[i * 2 + 1] = pts[(i % n) * 2 + 1];
        for (int i = 0; i < 8; i++) pts8[i * 2] = pts[(i % n) * 2], pts8[i * 2 + 1] = pts[(i % n) * 2 + 1];
        if (style == 0 && n == 4)
            for (int i = 0; i < 4; i++) pts8[i * 2] = pts4[i * 2], pts8[i * 2 + 1] = pts4[i * 2 + 1];
        // Each fill gets a polygon of its own corner count, wrapping ones the 256-wide texture.
        T(0x9bb548) = (uint32_t)rnd() & 0xff;
        int thr = rnd_to(8) == 0 ? (int)(rnd() & 0xff) : (int)(rnd_to(600) - 300);
        int color = rnd_to(8) == 0 ? -1 : (int)(rnd() & 0xff);
        int big = rnd_to(2);
        int32_t zs[8];
        for (int i = 0; i < 8; i++) zs[i] = rnd_to(5) == 0 ? (int32_t)rnd_to(1200) - 600 : (int32_t)rnd_to(300) - 150;
        // Wrapping fills: a 256-wide texture only.
        tex_t wt = tex;
        wt.pitch = 256, wt.height = 254;
#define Z() (memcpy(z, zs, sizeof z), z)
        check_texture_draw_trans(&wt, b, pts, n, uv);
        check_texture_draw_trans_2(&wt, b, big ? pts8 : pts4, big);
        check_texture_draw_trans_3(&tex, b, big ? pts8 : pts4, big);
        check_texture_draw_upper_threshold_trans(&tex, b, pts, n, uv);
        check_texture_draw_trans_6(&tex, b, pts, n, uv, color);
        check_texture_draw_upper_threshold_trans_2(&tex, b, pts, n, uv, color);
        check_texture_draw(&tex, b, pts, Z(), n, uv, thr);
        check_texture_draw_2(&tex, b, pts, Z(), n, uv);
        check_texture_draw_trans_4(&tex, b, pts, Z(), n, uv);
        check_texture_draw_trans_5(&tex, b, pts, Z(), n, uv, color);
        check_texture_draw_3(&tex, b, pts, Z(), n, uv, color);
        check_texture_draw_4(&tex, b, pts, Z(), n, uv, thr, color);
        // These read the shading array through a pointer an earlier fill left; give it a valid one.
        T(0x9bb4fc) = P32(zs);
        check_texture_draw_mask_dest(&tex, b, pts, mask, table, n, uv);
        check_texture_draw_coast(&tex, b, pts, zs, &over, table, n, uv);
        check_texture_draw_coast_2(&tex, b, pts, zs, &over, table, n, uv, color);
        // The early exits.
        if (round % 4 == 0) {
            check_texture_draw_mask_dest(&tex, b, NULL, mask, table, n, uv);
            check_texture_draw_mask_dest(&tex, b, pts, NULL, table, n, uv);
            check_texture_draw_coast(&tex, b, pts, NULL, &over, table, n, uv);
            check_texture_draw_coast_2(&tex, b, pts, zs, NULL, table, n, uv, color);
            tex_t blank = tex;
            blank.data = NULL;
            check_texture_draw_coast(&blank, b, pts, zs, &over, table, n, uv);
            tex_t blank2 = over;
            blank2.data = NULL;
            check_texture_draw_coast(&tex, b, pts, zs, &blank2, table, n, uv);
        }
        sweep_uncalled(b, &tex, &over, pts, uv, zs, n, big, thr, color, mask, round, k);
        // Edges: from a made-up table, every corner both ways.
        T(0x9bb4f4) = P32(pts), T(0x9bb490) = P32(uv), T(0x9bb4fc) = P32(zs), TI(0x9bb4b0) = n;
        TI(0x9bb4b4) = rnd_to(n);
        for (int idx = 0; idx < n; idx++)
            for (int dir = -1; dir <= 1; dir += 2) {
                int32_t e[15];
                memset(e, 0x55, sizeof e);
                e[0] = dir;
                check_texture_setup_edge(e, idx);
                memset(e, 0x55, sizeof e);
                e[0] = dir;
                check_texture_setup_edge_gouraud(e, idx);
            }
    }
}

// ---- Twin check of extract -------------------------------------------------------------------
//
// Extract allocates from the game's heap, which a check can't rewind, so the game's calls run the
// original in shadow mode and the sweep makes two Buffers and two Textures alike, runs the
// original on one and ours on the other, and compares every field of the texture (its pixels by
// content), the Buffer's lock fields and pixels, and the result. The blocks are freed after.

#define PASS_TEX(ret, name, params, args)                                      \
    static ret TEX_THIS shadow_##name params {                                \
        if (!hooks_nested && !shadow_bypass()) {                               \
            stats_##name.calls++;                                              \
            shadow_tick(TEXTURE);                                              \
        }                                                                      \
        return orig_##name args;                                               \
    }
PASS_TEX(void *, texture_ctor, (tex_t * t), (t))
PASS_TEX(void, texture_dtor, (tex_t * t), (t))
PASS_TEX(void, texture_close, (tex_t * t), (t))
PASS_TEX(int, texture_extract_2, (tex_t * t, buf_t *b, int x, int y, int w, int h, void *pool), (t, b, x, y, w, h, pool))
PASS_TEX(int, texture_extract, (tex_t * t, buf_t *b, const int32_t *rect, void *unused), (t, b, rect, unused))

// A texture as it was before: nothing, pixels of its own from the heap, pixels of a pool's (not
// to be freed), or a stale size.
static uint8_t pool_pixels[64];
static void build_tex(tex_t *t, int variant, int w, int h) {
    memset(t, 0, sizeof *t);
    if (variant == 0) return;
    t->pitch = w, t->height = h;
    for (int i = 0; i < 16; i++) t->uv4[i % 8] = i, t->uv8[i] = -i;
    if (variant == 1) t->data = game_mem_get((size_t)w * h), memset(t->data, 7, (size_t)w * h);
    if (variant == 2) t->data = pool_pixels, t->ready = 1;
}
static void free_tex(tex_t *t) {
    if (t->data && !t->ready && t->data != pool_pixels) game_free(t->data);  // (a failed cut leaves the pool pointer)
    memset(t, 0, sizeof *t);
}
static const char *tex_diff(const tex_t *a, const tex_t *b) {
    static char msg[100];
    if (!a->data != !b->data) return "pixels set";
    if (a->ready != b->ready) return "ready";
    if (a->pitch != b->pitch || a->height != b->height) return "size";
    const int32_t *x = a->uv4, *y = b->uv4;  // uv4 and uv8 follow each other
    for (int i = 0; i < 24; i++)
        if (x[i] != y[i]) {
            snprintf(msg, sizeof msg, "field 0x%x = %d, original %d", 0xc + 4 * i, (int)y[i], (int)x[i]);
            return msg;
        }
    if (a->data && !a->ready && memcmp(a->data, b->data, (size_t)a->pitch * a->height)) return "pixel contents";
    return NULL;
}

static void buf_start(buf_t *b, uint8_t *pixels, int w, int h, int pitch, int locks) {
    memset(b, 0, sizeof *b);
    b->bits = pixels, b->width = w, b->neg_height = -h, b->pitch = pitch;
    b->locks = locks, b->base = locks ? pixels : NULL;
}

static void extract_sweep(void) {
    enum { PAD = 64, PIX = 28 * 20 + 2 * PAD };
    static buf_t ba, bb;
    static uint8_t pa[PIX], pb[PIX];
    static tex_t ta, tb;
    rng_state = 0x3c6ef372u ^ (uint32_t)*game_turn * 2654435761u;
    if (!rng_state) rng_state = 1;
    for (int i = 0; i < 64; i++) pool_pixels[i] = (uint8_t)rnd();
    for (int round = 0; round < 30; round++) {
        int W = 4 + rnd_to(20), H = 4 + rnd_to(14), pitch = (W + 3) & ~3;
        for (int i = 0; i < PIX; i++) pa[i] = (uint8_t)rnd();
        memcpy(pb, pa, sizeof pb);
        for (int k = 0; k < 6; k++) {
            int x, y, w, h;
            switch (rnd_to(7)) {
            case 0: x = 0, y = 0, w = W, h = H; break;
            case 1: w = 1 + rnd_to(W), x = W - w, h = 1 + rnd_to(H), y = H - h; break;
            case 2: x = 0, y = 0, w = 1 + rnd_to(W), h = 1 + rnd_to(H); break;
            case 3: x = rnd_to(W + 4) - 2, y = rnd_to(H + 4) - 2, w = 1 + rnd_to(W + 2), h = 1 + rnd_to(H + 2); break;
            case 4: x = rnd_to(W), y = rnd_to(H), w = 1, h = 1; break;
            case 5: x = W + rnd_to(3), y = rnd_to(H), w = 1, h = 1; break;  // the corner is past the Buffer
            default: x = rnd_to(W), y = rnd_to(H), w = 1 + rnd_to(W - x), h = 1 + rnd_to(H - y); break;
            }
            int variant = rnd_to(4), locks = rnd_to(4) == 0;
            int sw = 1 + rnd_to(6), sh = 1 + rnd_to(6);
            buf_start(&ba, pa + PAD, W, H, pitch, locks), buf_start(&bb, pb + PAD, W, H, pitch, locks);
            build_tex(&ta, variant, sw, sh), build_tex(&tb, variant, sw, sh);
            int want = orig_texture_extract_2(&ta, &ba, x, y, w, h, NULL);
            int got = texture_extract_2(&tb, &bb, x, y, w, h, NULL);
            const char *d = got != want ? "result" : tex_diff(&ta, &tb);
            if (!d && (ba.locks != bb.locks || !ba.base != !bb.base)) d = "buffer lock";
            if (!d && memcmp(pa, pb, sizeof pa)) d = "buffer pixels";
            if (d) hooks_mismatch(&stats_texture_extract_2, " (%d, %d, %d, %d on %dx%d, start %d): %s", x, y, w, h, W, H, variant, d);
            free_tex(&ta), free_tex(&tb);
            // The wrapper takes a rectangle.
            int32_t rect[4] = {x, y, x + w, y + h};
            buf_start(&ba, pa + PAD, W, H, pitch, locks), buf_start(&bb, pb + PAD, W, H, pitch, locks);
            build_tex(&ta, variant, sw, sh), build_tex(&tb, variant, sw, sh);
            want = orig_texture_extract(&ta, &ba, rect, NULL);
            got = texture_extract(&tb, &bb, rect, NULL);
            if (got != want || tex_diff(&ta, &tb) || ba.locks != bb.locks)
                hooks_mismatch(&stats_texture_extract, " (%d, %d, %d, %d on %dx%d)", x, y, w, h, W, H);
            free_tex(&ta), free_tex(&tb);
        }
    }
    // The lifecycle: a Texture of every kind of start, made new, closed or deleted (with its
    // corner coordinates left as they were: both start from the same bytes).
    for (int round = 0; round < 24; round++) {
        int variant = rnd_to(4), w = 1 + rnd_to(6), h = 1 + rnd_to(6);
        build_tex(&ta, variant, w, h), build_tex(&tb, variant, w, h);
        int kind = rnd_to(3);
        void *wa = NULL, *gb = NULL;
        struct hook_stats *st = kind == 0 ? &stats_texture_ctor : kind == 1 ? &stats_texture_dtor : &stats_texture_close;
        if (kind == 0) {
            wa = orig_texture_ctor(&ta);
            gb = texture_ctor(&tb);
            if ((wa == &ta) != (gb == &tb)) hooks_mismatch(st, " (result)");
        } else if (kind == 1) {
            orig_texture_dtor(&ta), texture_dtor(&tb);
        } else {
            orig_texture_close(&ta), texture_close(&tb);
        }
        if (tex_diff(&ta, &tb)) hooks_mismatch(st, " (start %d): %s", variant, tex_diff(&ta, &tb));
        free_tex(&ta), free_tex(&tb);
    }
    // No rectangle, no Buffer, and a Buffer with no pixels.
    buf_start(&ba, NULL, 8, 8, 8, 0), buf_start(&bb, NULL, 8, 8, 8, 0);
    build_tex(&ta, 1, 2, 2), build_tex(&tb, 1, 2, 2);
    int want = orig_texture_extract(&ta, &ba, NULL, NULL), got = texture_extract(&tb, &bb, NULL, NULL);
    if (got != want) hooks_mismatch(&stats_texture_extract, " (no rectangle)");
    want = orig_texture_extract_2(&ta, NULL, 0, 0, 2, 2, NULL), got = texture_extract_2(&tb, NULL, 0, 0, 2, 2, NULL);
    if (got != want) hooks_mismatch(&stats_texture_extract_2, " (no buffer)");
    want = orig_texture_extract_2(&ta, &ba, 0, 0, 2, 2, NULL), got = texture_extract_2(&tb, &bb, 0, 0, 2, 2, NULL);
    if (got != want || tex_diff(&ta, &tb)) hooks_mismatch(&stats_texture_extract_2, " (no pixels)");
    free_tex(&ta), free_tex(&tb);
}

static void texture_sweep(void) {
    static buf_t b;
    static uint8_t pixels[SPITCH * SH + 8];
    static uint8_t saved_scratch[0x9bb570 - 0x9bb490];
    int sweeping = hooks_sweeping;
    int32_t saved_tbl[4];
    memcpy(saved_scratch, S8, sizeof saved_scratch);
    memcpy(saved_tbl, game_tex_tbl, sizeof saved_tbl);
    hooks_sweeping = 1;
    sweep_everything = 1;
    rng_state = 0x2545f491u ^ (uint32_t)*game_turn * 2654435761u;
    if (!rng_state) rng_state = 1;
    for (int round = 0; round < 24; round++) {
        reset_buffer(&b, pixels);
        sweep_fill(&b, round);
    }
    // A buffer with no pixels or a DirectDraw one goes to the original: nothing to check.
    sweep_everything = 0;
    memcpy(S8, saved_scratch, sizeof saved_scratch);
    memcpy(game_tex_tbl, saved_tbl, sizeof saved_tbl);
    extract_sweep();
    hooks_sweeping = sweeping;
}

static const struct hook texture_hooks[] = {
    // mov eax, ecx; xor ecx, ecx; mov [eax], ecx
    HOOK(0x619650, texture_ctor, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x08),
    // push esi; mov esi, ecx; mov eax, [esi]; test eax, eax
    HOOK(0x619660, texture_dtor, 0x56, 0x8b, 0xf1, 0x8b, 0x06, 0x85, 0xc0),
    HOOK(0x619690, texture_close, 0x56, 0x8b, 0xf1, 0x8b, 0x06, 0x85, 0xc0),
    // push ebp; mov ebp, esp; sub esp, 0x84; push ebx; push esi; mov esi, [ebp+8]
    HOOK(0x6198e0, texture_draw_trans, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x84, 0x00, 0x00, 0x00, 0x53, 0x56, 0x8b, 0x75, 0x08),
    // push ebp; mov ebp, esp; sub esp, 0x84; push ebx; push esi; push edi
    HOOK(0x619d80, texture_draw_trans_2, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x84, 0x00, 0x00, 0x00, 0x53, 0x56, 0x57),
    // sub esp, 0x80
    HOOK(0x61a240, texture_draw_trans_3, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x80, 0x00, 0x00, 0x00, 0x53, 0x56, 0x57),
    HOOK(0x61a760, texture_draw_upper_threshold_trans, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x80, 0x00, 0x00, 0x00, 0x53, 0x56, 0x57),
    // sub esp, 0x78; push ebx; mov ebx, [ebp+8]
    HOOK(0x61ac60, texture_draw, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x78, 0x53, 0x8b, 0x5d, 0x08),
    // sub esp, 0x7c; push ebx; push esi; push edi
    HOOK(0x61b1f0, texture_draw_2, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x7c, 0x53, 0x56, 0x57),
    HOOK(0x61c090, texture_draw_trans_4, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x7c, 0x53, 0x56, 0x57),
    // sub esp, 0x7c; push ebx; mov ebx, [ebp+0xc]
    HOOK(0x61e540, texture_draw_mask_dest, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x7c, 0x53, 0x8b, 0x5d, 0x0c),
    // sub esp, 0x78; mov eax, [ebp+0xc]
    HOOK(0x61ead0, texture_draw_coast, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x78, 0x8b, 0x45, 0x0c),
    // sub esp, 0x78; push ebx; mov ebx, [ebp+0x1c]
    HOOK(0x622db0, texture_draw_trans_5, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x78, 0x53, 0x8b, 0x5d, 0x1c),
    HOOK(0x6233c0, texture_draw_3, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x78, 0x53, 0x8b, 0x5d, 0x1c),
    // cmp dword [esp+0x14], -1 (the jne after it is not copied)
    HOOK(0x6239b0, texture_draw_trans_6, 0x83, 0x7c, 0x24, 0x14, 0xff),
    // sub esp, 0x7c; push ebx; mov ebx, [ebp+0x18]
    HOOK(0x6239e0, texture_draw_upper_threshold_trans_2, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x7c, 0x53, 0x8b, 0x5d, 0x18),
    // sub esp, 0x78; mov eax, [ebp+0x24]
    HOOK(0x623f80, texture_draw_coast_2, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x78, 0x8b, 0x45, 0x24),
    // sub esp, 0x78; mov eax, [ebp+0x20]
    HOOK(0x624670, texture_draw_4, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x78, 0x8b, 0x45, 0x20),
    // mov eax, [0x9bb4b4]; push ebx; mov ebx, [esp+0xc]; push ebp; push esi
    // mov eax, [esp+8]; test eax, eax
    HOOK(0x6196d0, texture_extract, 0x8b, 0x44, 0x24, 0x08, 0x85, 0xc0),
    // push ebx, ebp, esi, edi; mov edi, [esp+0x14]
    HOOK(0x619710, texture_extract_2, 0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14),
    HOOK(0x624d80, texture_setup_edge, 0xa1, 0xb4, 0xb4, 0x9b, 0x00, 0x53, 0x8b, 0x5c, 0x24, 0x0c, 0x55, 0x56),
    HOOK(0x61fc90, texture_setup_edge_gouraud, 0xa1, 0xb4, 0xb4, 0x9b, 0x00, 0x53, 0x8b, 0x5c, 0x24, 0x0c, 0x55, 0x56),
    // The uncalled fills, spans and edge helpers.
    // push ebp; mov ebp, esp; sub esp, 0x98; push ebx
    HOOK(0x61b780, texture_wrap_shade_key, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x98, 0x00, 0x00, 0x00, 0x53),
    HOOK(0x61d090, texture_wrap_shade, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x98, 0x00, 0x00, 0x00, 0x53),
    // sub esp, 0x84; mov eax, [ebp+0xc]
    HOOK(0x61c630, texture_wrap_coast, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x84, 0x00, 0x00, 0x00, 0x8b, 0x45, 0x0c),
    HOOK(0x61cb50, texture_wrap_coast_own, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x84, 0x00, 0x00, 0x00, 0x8b, 0x45, 0x0c),
    // sub esp, 0x80; mov eax, [ebp+0xc]
    HOOK(0x61d990, texture_wrap_coast_shade, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x80, 0x00, 0x00, 0x00, 0x8b, 0x45, 0x0c),
    // sub esp, 0x7c; mov eax, [ebp+0xc]
    HOOK(0x61df60, texture_wrap_coast_dark, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x7c, 0x8b, 0x45, 0x0c),
    // sub esp, 0x8c; mov eax, [ebp+0xc]
    HOOK(0x61f0d0, texture_rows_coast, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x8c, 0x00, 0x00, 0x00, 0x8b, 0x45, 0x0c),
    // sub esp, 0x24; mov eax, [ebp+8]
    HOOK(0x61f800, texture_span_copy, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x24, 0x8b, 0x45, 0x08),
    HOOK(0x61fa30, texture_span_key, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x24, 0x8b, 0x45, 0x08),
    HOOK(0x61fe70, texture_span_shade, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x24, 0x8b, 0x45, 0x08),
    HOOK(0x6202e0, texture_span_coast, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x24, 0x8b, 0x45, 0x08),
    HOOK(0x620640, texture_span_words, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x24, 0x8b, 0x45, 0x08),
    HOOK(0x620100, texture_setup_edge_gouraud_2, 0xa1, 0xb4, 0xb4, 0x9b, 0x00, 0x53, 0x8b, 0x5c, 0x24, 0x0c, 0x55),
    // mov eax, [0x9bc010]; push ebx; mov ebx, [esp+0xc]; push ebp
    HOOK(0x626900, texture_quad_edge, 0xa1, 0x10, 0xc0, 0x9b, 0x00, 0x53, 0x8b, 0x5c, 0x24, 0x0c, 0x55),
    // push ebp; mov ebp, esp; sub esp, 0x80; push ebx
    HOOK(0x6265a0, texture_quad_span_fill, 0x55, 0x8b, 0xec, 0x53, 0x57, 0x57, 0x8b, 0x5d, 0x0c),  // push ebp; ...; push edi twice
    HOOK(0x626d90, texture_quad_span_map, 0x55, 0x8b, 0xec, 0x53, 0x57, 0x57, 0x8b, 0x5d, 0x0c),
    HOOK(0x626a00, texture_quad, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x80, 0x00, 0x00, 0x00, 0x53),
    // mov eax, [esp+4]; mov ecx, [eax+4]
    HOOK(0x61f790, texture_edge_next, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x48, 0x04),
    HOOK(0x61fdf0, texture_edge_next_gouraud, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x48, 0x04),
    HOOK(0x620260, texture_edge_next_gouraud_2, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x48, 0x04),
    // cmp dword [esp+0x1c], -1 (the wrappers: the jne after it is not copied)
    HOOK(0x623f50, texture_wrap_coast_2, 0x83, 0x7c, 0x24, 0x1c, 0xff),
    HOOK(0x624630, texture_wrap_coast_dark_2, 0x83, 0x7c, 0x24, 0x28, 0xff),
    // sub esp, 0x9c; mov eax, [ebp+0x18]
    HOOK(0x620a10, texture_cwrap_key, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x9c, 0x00, 0x00, 0x00, 0x8b, 0x45, 0x18),
    // sub esp, 0x80 / 0x98; mov eax, [ebp+0x1c]
    HOOK(0x6212b0, texture_cwrap_shade_key, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x80, 0x00, 0x00, 0x00, 0x8b, 0x45, 0x1c),
    HOOK(0x621870, texture_cwrap_shade_key_2, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x98, 0x00, 0x00, 0x00, 0x8b, 0x45, 0x1c),
    HOOK(0x622200, texture_cwrap_coast, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x80, 0x00, 0x00, 0x00, 0x8b, 0x45, 0x0c),
    HOOK(0x622810, texture_cwrap_thr, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x80, 0x00, 0x00, 0x00, 0x8b, 0x45, 0x20),
    HOOK(0x624ca0, texture_cwrap_key_2, 0x83, 0x7c, 0x24, 0x18, 0xff),
    HOOK(0x624c70, texture_cwrap_shade_key_3, 0x83, 0x7c, 0x24, 0x1c, 0xff),
    HOOK(0x624cd0, texture_cwrap_shade_key_4, 0x83, 0x7c, 0x24, 0x1c, 0xff),
    HOOK(0x624d00, texture_cwrap_coast_2, 0x83, 0x7c, 0x24, 0x24, 0xff),
    HOOK(0x624d40, texture_cwrap_thr_2, 0x83, 0x7c, 0x24, 0x20, 0xff),
    // mov eax, [0x9bb4b4]; push ebx; mov ebx, [esp+0xc] / push ebp
    HOOK(0x624eb0, texture_setup_edge_cached, 0xa1, 0xb4, 0xb4, 0x9b, 0x00, 0x53, 0x8b, 0x5c, 0x24, 0x0c),
    HOOK(0x625080, texture_setup_edge_gouraud_cached, 0xa1, 0xb4, 0xb4, 0x9b, 0x00, 0x53, 0x55),
};
struct hook_module texture_module = {"texture", texture_hooks, HOOK_COUNT(texture_hooks), texture_sweep, NULL, -1};
