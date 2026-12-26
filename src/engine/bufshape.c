// Two Buffer drawing methods that no game code calls, and the edge set-up of the first: a polygon filled with a
// shade that runs across each row (0x5deb20, with its edge walker 0x5dea20), and a pie chart drawn with GDI
// (0x5defe0). Reimplemented from terranx.exe 2.0's disassembly; neither OpenSMACX nor Thinker has them, and the
// names are our own.
//
// The shaded polygon (buffer_fill_shaded): the vertices are (x, y) pairs and each has a shade (an int, used as
// 16.16 after a shift). The Buffer is locked as the drawing primitives lock it, the x87 is reset (finit), the
// arguments, the pitch and the clip rectangle go into globals (0x9b37d0..0x9b3a48, kept as the original leaves
// them), and the polygon is walked from its top vertex down both sides (shade_edge_setup steps an edge with
// Bresenham and a 16.16 shade step from fixed_div). Each row's shade step is (right shade - left shade) /
// ((right x - left x) << 16) times 256, worked out on the x87 with the precision cut to 24 bits and rounding by
// chopping (the control word the original sets), stored as an int16, and taken for the next row only when that
// row is wider than nothing; a row is drawn left to right from left x to its clipped right end inclusive (one
// pixel more than the width), each pixel the high byte of a 16-bit sum, the shade's whole part wrapping at 256.
// The rows are those of the edges' state before they step, and the row where an edge runs out is still drawn.
// The x87 is reset again at the end, so the control word is left at 0x37f. The colour and flag arguments are
// stored but never used.
//
// The pie (buffer_pie): a filled ellipse in the rectangle with a slice of part/whole of it (from the top,
// clockwise, SetArcDirection 2) in the first colour and the rest in the second, drawn twice: first lowered by
// `depth` as a shadow, with a band of the same height filled across the middle, then the parts in place; between
// them the pixels of the first colour in the rectangle up to the slice's edge are turned into the second colour.
// The angles and the slice's edge are x87 code calling the game's C runtime (sin, cos, sqrt, ftol), done here in
// assembly in the original's order. The rectangle is changed while it draws and put back.
//
// No shadow checks (one draws with GDI, both lock and change the Buffer and the x87 control word): scene.c's
// `host gw_call 8` and `9` draw with them into the network debug window's Buffer (graphicwin_frame.scene).
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../ui/ui.h"
#include "game.h"

typedef struct game_buffer buffer_t;

enum {
    G_SHADE = 0x9b37d0, G_PITCH = 0x9b37d4, G_COUNT = 0x9b39c0, G_END = 0x9b39c4, G_XL = 0x9b39e0, G_CLIP_L = 0x9b39f0,
    G_CLIP_T = 0x9b39f4, G_BASE = 0x9b3a00, G_XR = 0x9b3a04, G_VERTS = 0x9b3a0c, G_SHADES = 0x9b3a18, G_COLOR = 0x9b3a20,
    G_ROW = 0x9b3a24, G_FLAG = 0x9b3a3c, G_STEP = 0x9b3a3e, G_CLIP_R = 0x9b3a44, G_CLIP_B = 0x9b3a48,
    FIXED_DIV = 0x628ad0, BUFFER_LOCK = 0x5e3373, FILL_RECT = 0x5dfcd0, PALETTE = 0x9b8180,
    CRT_SIN = 0x6463e4, CRT_COS = 0x646494, CRT_SQRT = 0x646544, CRT_FTOL = 0x6458c8,
    K_HALF = 0x66fc18, K_TWO_PI = 0x66d8bc, K_HALF_D = 0x66fc08, K_256 = 0x66fdb8,
    IMP_SET_ARC_DIRECTION = 0x6690c8, IMP_CREATE_SOLID_BRUSH = 0x6690cc, IMP_SELECT_OBJECT = 0x669060,
    IMP_GET_STOCK_OBJECT = 0x6690c0, IMP_PIE = 0x6690d0, IMP_ELLIPSE = 0x6690d8, IMP_DELETE_OBJECT = 0x669058,
    IMP_SET_RECT = 0x669274, IMP_INTERSECT_RECT = 0x669338,
    // The Buffer's words this file uses past game_buffer's named ones.
    B_DC_NOW = 0x60, B_MEM_DC = 0x64, B_DC_COUNT = 0x68,
    // Slots: the Buffer's vtable (byte offsets) and a DirectDraw surface's.
    VT_UNLOCK = 0x4, DD_GET_DC = 0x44, DD_LOCK = 0x64, DD_RELEASE_DC = 0x68, DD_UNLOCK = 0x80,
};

#define G32(a) (*(int32_t *)game_at(a))
#define STD __attribute__((stdcall))

static void *import(uint32_t addr) { return *(void **)game_at(addr); }
static int32_t *word(buffer_t *b, int off) { return (int32_t *)((uint8_t *)b + off); }
static void **vtbl(void *o) { return *(void ***)o; }

// ---- The shaded polygon ------------------------------------------------------------------------------------

struct shade_edge {
    int32_t dir;   // +1 or -1: which way round the vertices the edge goes
    int32_t dy;    // rows left
    int32_t next;  // the vertex the edge runs to
    int32_t unused[4];
    int32_t x, x_step, x_sign, err, rem, den;  // Bresenham: x, whole step, sign, error, remainder, denominator
    int32_t shade, shade_step;                 // 16.16
};
_Static_assert(sizeof(struct shade_edge) == 0x3c, "the shaded polygon's edge");
_Static_assert(offsetof(struct shade_edge, x) == 0x1c, "edge x");
_Static_assert(offsetof(struct shade_edge, shade) == 0x34, "edge shade");

// 0x5dea20: the edge from vertex i in the edge's direction: flat edges skipped, 0 when the walk reaches the bottom
// vertex (0x9b39c4) or goes up; else the rows, the end vertex, the start x, the Bresenham steps and the shade and
// its step per row, and 1.
static int UI_CDECL shade_edge_setup(struct shade_edge *e, int i) {
    if (i == G32(G_END)) return 0;
    const int32_t *v;
    int j;
    for (;;) {
        j = e->dir + i;
        int last = G32(G_COUNT) - 1;
        if (j > last) j = 0;
        else if (j < 0) j = last;
        v = *(const int32_t **)game_at(G_VERTS);
        e->dy = v[2 * j + 1] - v[2 * i + 1];
        if (e->dy) break;
        i = j;
        if (j == G32(G_END)) return 0;
    }
    if (e->dy < 0) return 0;
    e->next = j;
    int32_t rows = (int32_t)((uint32_t)e->dy << 16);
    e->x = v[2 * i];
    int dx = v[2 * j] - v[2 * i];
    if (dx < 0) {
        e->x_sign = -1;
        e->err = 1 - e->dy;
        dx = -dx;
        e->x_step = -(dx / e->dy);
    } else {
        e->x_sign = 1;
        e->x_step = dx / e->dy;
        e->err = 0;
    }
    e->rem = dx % e->dy;
    e->den = e->dy;
    const int32_t *s = *(const int32_t **)game_at(G_SHADES);
    e->shade = (int32_t)((uint32_t)s[i] << 16);
    int32_t diff = (int32_t)((uint32_t)s[j] << 16) - e->shade;
    e->shade_step = ((int(UI_CDECL *)(int, int))game_at(FIXED_DIV))(diff, rows);
    return 1;
}

static int edge(struct shade_edge *e, int i) {
    return ((int(UI_CDECL *)(struct shade_edge *, int))game_at(0x5dea20))(e, i);
}

// One row's shade step: diff / width16 times 256, stored as an int16 by fistp under the control word in force.
static int16_t row_step(int32_t diff, int32_t width16) {
    int16_t out;
    const float *k = game_at(K_256);
    __asm__ volatile("fildl %1\n\t"
                     "fildl %2\n\t"
                     ".byte 0xde, 0xf9\n\t"  // fdivp st(1), st: diff / width16
                     "fmuls %3\n\t"
                     "fistps %0"
                     : "=m"(out)
                     : "m"(diff), "m"(width16), "m"(*k));
    return out;
}

static void lock_end(buffer_t *b) {
    if (!b->dd) {
        if (--b->locks <= 0) b->base = NULL, b->locks = 0;
        return;
    }
    int n = --b->locks;
    if (!b->base || n > 0) return;
    ((int(STD *)(void *, void *))vtbl(b->dd)[DD_UNLOCK / 4])(b->dd, b->base);
    b->base = NULL, b->locks = 0;
}

// 0x5deb20.
int UI_THIS buffer_fill_shaded(buffer_t *b, const int32_t *verts, const int32_t *shades, int count, int color, int flag) {
    if (!verts) return 0x10;
    uint8_t *base;
    if (!b->dd) {
        base = b->bits;
        b->base = base;
        if (base) b->locks++;
    } else if (b->base) {
        b->locks++;
        base = b->base;
    } else {
        uint32_t desc[0x6c / 4];
        desc[0] = 0x6c;
        if (((int(STD *)(void *, void *, void *, int, void *))vtbl(b->dd)[DD_LOCK / 4])(b->dd, NULL, desc, 1, NULL)) {
            base = NULL;
        } else {
            b->locks++;
            b->pitch = (int32_t)desc[0x10 / 4];
            base = (uint8_t *)(uintptr_t)desc[0x24 / 4];
            b->base = base;
        }
    }
    G32(G_BASE) = (int32_t)(uintptr_t)base;
    if (!base) goto out;
    __asm__ volatile("finit");
    G32(G_VERTS) = (int32_t)(uintptr_t)verts;
    G32(G_SHADES) = (int32_t)(uintptr_t)shades;
    G32(G_COLOR) = color;
    G32(G_PITCH) = b->pitch;
    G32(G_COUNT) = count;
    *(uint8_t *)game_at(G_FLAG) = (uint8_t)flag;
    G32(G_CLIP_R) = b->clip[2];
    G32(G_CLIP_L) = b->clip[0];
    int clip_b = b->clip[3], clip_t = b->clip[1];
    G32(G_CLIP_B) = clip_b;
    G32(G_CLIP_T) = clip_t;
    int miny = 0x7fff, maxy = -0x7ffd, minx = 0x7fff, maxx = -0x7ffd, top = 0;
    (void)minx, (void)maxx;  // worked out by the original and never used
    if (count <= 0) goto out;
    for (int k = 0; k < count; k++) {
        int y = verts[2 * k + 1], x = verts[2 * k];
        if (y < miny) miny = y, top = k;
        if (y > maxy) maxy = y, G32(G_END) = k;
        if (x < minx) minx = x;
        if (x > maxx) maxx = x;
    }
    if (miny >= maxy) goto out;
    uint32_t pitch = (uint32_t)G32(G_PITCH), at = (uint32_t)(uintptr_t)base;
    G32(G_ROW) = (int32_t)((uint32_t)miny * pitch + at);
    G32(G_CLIP_B) = (int32_t)((uint32_t)clip_b * pitch + at);
    G32(G_CLIP_T) = (int32_t)((uint32_t)clip_t * pitch + at);
    struct shade_edge left, right;
    left.dir = -1;
    if (!edge(&left, top)) goto out;
    right.dir = 1;
    if (!edge(&right, top)) goto out;
    uint16_t cw;
    __asm__ volatile("fstcw %0" : "=m"(cw));
    cw = (uint16_t)((cw & 0xfcff) | 0xc00);  // 24-bit precision, chop
    __asm__ volatile("fldcw %0" : : "m"(cw));
    int32_t width16 = (int32_t)((uint32_t)(right.x - left.x) << 16), next16;
    int16_t pending = 0;
    if (width16 > 0) pending = row_step(right.shade - left.shade, width16);
    if (G32(G_ROW) >= G32(G_CLIP_B)) goto out;
    for (;;) {
        int done = 0;
        G32(G_XR) = right.x;
        G32(G_XL) = left.x;
        G32(G_SHADE) = left.shade;
        if (--left.dy == 0) {
            if (!edge(&left, left.next)) {
                done = 1;
                goto stepped;
            }
        } else {
            left.shade += left.shade_step;
            left.x += left.x_step;
            left.err += left.rem;
            if (left.err > 0) left.x += left.x_sign, left.err -= left.den;
        }
        if (--right.dy == 0) {
            if (!edge(&right, right.next)) done = 1;
        } else {
            right.x += right.x_step;
            right.shade += right.shade_step;
            right.err += right.rem;
            if (right.err > 0) right.x += right.x_sign, right.err -= right.den;
        }
    stepped:
        if (width16 > 0) *(int16_t *)game_at(G_STEP) = pending;
        next16 = (int32_t)((uint32_t)(right.x - left.x) << 16);
        if (next16 > 0) pending = row_step(right.shade - left.shade, next16);
        int32_t row = G32(G_ROW);
        if (row >= G32(G_CLIP_B)) goto out;
        if (row >= G32(G_CLIP_T)) {
            int xr = G32(G_XR), xl = G32(G_XL);
            if (xr > G32(G_CLIP_L) && xl < G32(G_CLIP_R) && xr - xl > 0) {
                int end = xr >= G32(G_CLIP_R) ? G32(G_CLIP_R) : xr;
                if (xl < G32(G_CLIP_L)) {
                    uint16_t step = *(uint16_t *)game_at(G_STEP);
                    int64_t cut = (int64_t)(G32(G_CLIP_L) - xl) * step;
                    G32(G_SHADE) += (int32_t)(uint32_t)((uint64_t)cut >> 8);
                    G32(G_XL) = G32(G_CLIP_L);
                }
                int n = end - G32(G_XL);
                uint8_t *p = (uint8_t *)(uintptr_t)(uint32_t)(row + G32(G_XL));
                uint32_t a = (uint32_t)G32(G_SHADE) >> 8;
                uint16_t step = *(uint16_t *)game_at(G_STEP);
                do {
                    *p++ = (uint8_t)(a >> 8);
                    a = (a & 0xffff0000u) | ((a + step) & 0xffffu);
                } while (--n >= 0);
            }
        }
        if (done) goto out;
        G32(G_ROW) = row + G32(G_PITCH);
        width16 = next16;
    }
out:
    lock_end(b);
    __asm__ volatile("finit");
    return 0;
}

// ---- The pie -----------------------------------------------------------------------------------------------

// The pie's x87 work, laid out for the assembly below (offsets in the comments).
struct pie_math {
    int32_t w, h, cx, cy, part, whole;  // 0, 4, 8, 12, 16, 20
    float fw, rw, rh, sw, ratio;        // 24, 28, 32, 36, 40: w, the radii, sin * w, cos / sin
    uint32_t angle[2];                  // 44: the slice's angle (a double)
    int32_t x2, y2, twice, edge;        // 52, 56, 60, 64: the slice's end point, part * 2, the edge's x from the centre
    void *sin, *cos, *ftol, *sqrt;      // 68, 72, 76, 80: the game's C runtime
    const float *half, *two_pi;         // 84, 88
    const double *half_d;               // 92
};
_Static_assert(offsetof(struct pie_math, half_d) == 92, "pie_math layout");

void pie_angles(struct pie_math *m);
void pie_edge(struct pie_math *m);
__asm__(".text\n"
        ".globl pie_angles\n"
        "pie_angles:\n"
        "  push %ebx\n"
        "  mov 8(%esp), %ebx\n"
        "  fildl 0(%ebx)\n"
        "  fsts 24(%ebx)\n"
        "  mov 84(%ebx), %eax\n"
        "  fmuls (%eax)\n"
        "  fstps 28(%ebx)\n"
        "  fildl 4(%ebx)\n"
        "  fmuls (%eax)\n"
        "  fstps 32(%ebx)\n"
        "  fildl 16(%ebx)\n"
        "  mov 88(%ebx), %eax\n"
        "  fmuls (%eax)\n"
        "  fidivl 20(%ebx)\n"
        "  fstpl 44(%ebx)\n"
        "  pushl 48(%ebx)\n"
        "  pushl 44(%ebx)\n"
        "  call *68(%ebx)\n"
        "  fmuls 24(%ebx)\n"
        "  pushl 48(%ebx)\n"
        "  pushl 44(%ebx)\n"
        "  fstps 36(%ebx)\n"
        "  call *72(%ebx)\n"
        "  fmuls 24(%ebx)\n"
        "  fildl 8(%ebx)\n"
        "  add $16, %esp\n"
        "  fadds 36(%ebx)\n"
        "  call *76(%ebx)\n"
        "  fildl 12(%ebx)\n"
        "  mov %eax, 52(%ebx)\n"
        "  .byte 0xd8, 0xe1\n"  // fsub st, st(1): cy - cos * w
        "  call *76(%ebx)\n"
        "  fdivs 36(%ebx)\n"
        "  mov %eax, 56(%ebx)\n"
        "  fstps 40(%ebx)\n"
        "  pop %ebx\n"
        "  ret\n"
        ".globl pie_edge\n"
        "pie_edge:\n"
        "  push %ebx\n"
        "  mov 8(%esp), %ebx\n"
        "  flds 32(%ebx)\n"
        "  fmuls 32(%ebx)\n"
        "  sub $8, %esp\n"
        "  .byte 0xd9, 0xc0\n"  // fld st(0)
        "  fmuls 28(%ebx)\n"
        "  fmuls 28(%ebx)\n"
        "  flds 40(%ebx)\n"
        "  fmuls 40(%ebx)\n"
        "  fmuls 28(%ebx)\n"
        "  fmuls 28(%ebx)\n"
        "  .byte 0xd8, 0xc2\n"  // fadd st, st(2)
        "  .byte 0xde, 0xf9\n"  // fdivp st(1), st
        "  fstpl (%esp)\n"
        "  .byte 0xdd, 0xd8\n"  // fstp st(0)
        "  call *80(%ebx)\n"
        "  add $8, %esp\n"
        "  mov 92(%ebx), %eax\n"
        "  faddl (%eax)\n"
        "  mov 60(%ebx), %eax\n"
        "  cmp 20(%ebx), %eax\n"
        "  jle 1f\n"
        "  fchs\n"
        "1:\n"
        "  call *76(%ebx)\n"
        "  mov %eax, 64(%ebx)\n"
        "  pop %ebx\n"
        "  ret\n");

static uint32_t colour(int c) {
    const uint8_t *pal = *(const uint8_t **)game_at(PALETTE);
    return (uint32_t)pal[c * 4] | (uint32_t)pal[c * 4 + 1] << 8 | (uint32_t)pal[c * 4 + 2] << 16;
}

// 0x5defe0: the 7th argument is never read.
int UI_THIS buffer_pie(buffer_t *b, int32_t *rect, int c1, int c2, int part, int whole, int depth, int unused) {
    (void)unused;
    typedef void *(STD * select_fn)(void *, void *);
    typedef int(STD * pie_fn)(void *, int, int, int, int, int, int, int, int);
    select_fn select = import(IMP_SELECT_OBJECT);
    pie_fn pie = import(IMP_PIE);
    void *(STD *stock)(int) = import(IMP_GET_STOCK_OBJECT);
    void *(STD *brush_of)(uint32_t) = import(IMP_CREATE_SOLID_BRUSH);
    int(STD *delete_object)(void *) = import(IMP_DELETE_OBJECT);
    if (!rect) return 0x10;
    int w = rect[2] - rect[0], h = rect[3] - rect[1];
    int cx = rect[0] + w / 2, cy = rect[1] + h / 2;
    if (part == 0) c1 = c2;
    else if (part == whole) c2 = c1;
    struct pie_math m = {.w = w, .h = h, .cx = cx, .cy = cy, .part = part, .whole = whole};
    m.sin = game_at(CRT_SIN), m.cos = game_at(CRT_COS), m.ftol = game_at(CRT_FTOL), m.sqrt = game_at(CRT_SQRT);
    m.half = game_at(K_HALF), m.two_pi = game_at(K_TWO_PI), m.half_d = game_at(K_HALF_D);
    pie_angles(&m);
    int32_t edge_rect[4] = {0, 0, 0, 0};  // the original leaves its top and bottom unset; with no width they don't count
    int quarter = part * 4;
    if (quarter >= whole && quarter <= whole * 3) {
        m.twice = part * 2;
        if (m.twice == whole) {
            memcpy(edge_rect, rect, sizeof edge_rect);
            edge_rect[2] = cx;
        } else {
            pie_edge(&m);
            memcpy(edge_rect, rect, sizeof edge_rect);
            edge_rect[2] = m.edge + cx;
        }
    }
    edge_rect[1] += depth, edge_rect[3] += depth;
    if (b->base) UI_VCALL(void(UI_THIS *)(void *), b, VT_UNLOCK);
    void *dc;
    if (!b->dd) {
        *word(b, B_DC_NOW) = *word(b, B_MEM_DC);
        ++*word(b, B_DC_COUNT);
        dc = (void *)(intptr_t)*word(b, B_MEM_DC);
    } else if (*word(b, B_DC_NOW)) {
        dc = (void *)(intptr_t)*word(b, B_DC_NOW);
        ++*word(b, B_DC_COUNT);
    } else {
        if (((int(STD *)(void *, void *))vtbl(b->dd)[DD_GET_DC / 4])(b->dd, word(b, B_DC_NOW)))
            UI_VCALL(void(UI_THIS *)(void *), b, VT_UNLOCK);
        ++*word(b, B_DC_COUNT);
        dc = (void *)(intptr_t)*word(b, B_DC_NOW);
    }
    ((int(STD *)(void *, int))import(IMP_SET_ARC_DIRECTION))(dc, 2);
    void *brush1 = brush_of(colour(c1));
    void *brush2 = brush_of(colour(c2));
    void *old_brush = select(dc, brush1);
    void *old_pen = select(dc, stock(8));  // NULL_PEN
    rect[3] += depth, rect[1] += depth;
    select(dc, quarter < whole ? brush2 : brush1);
    pie(dc, rect[0], rect[1], rect[2], rect[3], rect[2], rect[1], rect[2], rect[1]);
    rect[3] -= depth, rect[1] -= depth;
    int32_t band[4];
    ((int(STD *)(int32_t *, int, int, int, int))import(IMP_SET_RECT))(band, rect[0], cy, rect[0] + w, cy + depth);
    ((int(UI_THIS *)(buffer_t *, int32_t *, int))game_at(FILL_RECT))(b, band, quarter < whole ? c2 : c1);
    // The first colour turned into the second up to the slice's edge, in the shadow's place.
    int ew = edge_rect[2] - edge_rect[0], eh = edge_rect[3] - edge_rect[1];
    if (b->bits || b->dd) {
        edge_rect[2] = edge_rect[0] + ew;
        edge_rect[3] = edge_rect[1] + eh;
        if (((int(STD *)(int32_t *, const int32_t *, const int32_t *))import(IMP_INTERSECT_RECT))(edge_rect, b->clip, edge_rect) &&
            edge_rect[0] < b->width && edge_rect[1] < -b->neg_height &&
            ((int(UI_THIS *)(buffer_t *))game_at(BUFFER_LOCK))(b)) {
            uint8_t *p = (uint8_t *)(uintptr_t)((uint32_t)b->pitch * (uint32_t)edge_rect[1] + (uint32_t)edge_rect[0] +
                                                (uint32_t)(uintptr_t)b->base);
            if (p) {
                int cols = edge_rect[2] - edge_rect[0], rows = edge_rect[3] - edge_rect[1], gap = b->pitch - cols;
                uint8_t from = (uint8_t)c1, to = (uint8_t)c2;
                do {
                    int n = cols;
                    do {
                        if (*p == from) *p = to;
                        p++;
                    } while (--n);
                    p += gap;
                } while (--rows);
                lock_end(b);
            }
        }
    }
    select(dc, stock(7));  // BLACK_PEN
    if (part != whole && part != 0) {
        select(dc, brush2);
        pie(dc, rect[0], rect[1], rect[2], rect[3], cx, rect[1], m.x2, m.y2);
        select(dc, brush1);
        pie(dc, rect[0], rect[1], rect[2], rect[3], m.x2, m.y2, cx, rect[1]);
    } else {
        ((int(STD *)(void *, int, int, int, int))import(IMP_ELLIPSE))(dc, rect[0], rect[1], rect[2], rect[3]);
    }
    select(dc, old_brush);
    select(dc, old_pen);
    delete_object(brush1);
    delete_object(brush2);
    if (!b->dd) {
        if (--*word(b, B_DC_COUNT) <= 0) *word(b, B_DC_COUNT) = 0, *word(b, B_DC_NOW) = 0;
        return 0;
    }
    int n = --*word(b, B_DC_COUNT);
    if (!*word(b, B_DC_NOW) || n > 0) return 0;
    if (((int(STD *)(void *, void *))vtbl(b->dd)[DD_RELEASE_DC / 4])(b->dd, (void *)(intptr_t)*word(b, B_DC_NOW)))
        UI_VCALL(void(UI_THIS *)(void *), b, VT_UNLOCK);
    *word(b, B_DC_COUNT) = 0, *word(b, B_DC_NOW) = 0;
    return 0;
}

// ---- Hooks -------------------------------------------------------------------------------------------------

static const struct hook bufshape_hooks[] = {
    UI_HOOK(0x5dea20, shade_edge_setup, 0xa1, 0xc4, 0x39, 0x9b, 0x00),                 // mov eax, [0x9b39c4]
    UI_HOOK(0x5deb20, buffer_fill_shaded, 0x55, 0x8b, 0xec, 0x81, 0xec, 0xec, 0x00, 0x00, 0x00),  // ...; sub esp, 0xec
    UI_HOOK(0x5defe0, buffer_pie, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x58),                 // ...; sub esp, 0x58
};

struct hook_module bufshape_module = {"bufshape", bufshape_hooks, UI_HOOK_COUNT(bufshape_hooks), NULL, NULL, -1};
