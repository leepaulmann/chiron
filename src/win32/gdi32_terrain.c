// A high-resolution terrain layer (CHIRON_TERRAIN_HIRES=N, 2 to 4; 2 by default, 0 turns it off). The map's ground is drawn by the
// Texture class's polygon fills (engine/texture.c) at 1024x768, but its textures hold more detail than that shows: the
// game's own largest zoom brings out finer rock, river and ground. With the layer on, each fill is made a second time
// on a plane N times the surface's size (the same fill, its corners multiplied by N), so every surface a fill draws on
// gets a picture of its terrain at N times the resolution (and the units' 3D models, which model.c renders a second time
// at N times their scale the same way), and the picture follows the pixels as they are copied, the
// way the text layer's strings do (gdi32_hires.c): through unscaled SRCCOPY blits and Chiron's Buffer copies. At the
// window, terrain_compose builds the frame at N times its size: each pixel that still has the value the layer has for
// it, with no neighbour that has lost its value, is drawn from the plane, and every other pixel (units, bases, text,
// the cursor, anything drawn some other way) is the frame's own pixel blown up (smoothly for the window's smooth
// scalings, as a block for the crisp ones). It is for display only: no surface, no
// game memory and nothing a snapshot captures is changed, and the fills leave the game's scratch as they found it.
//
// Each layer keeps, per surface pixel, whether its plane block is good and the value the surface had then (`expect`);
// a pixel that something else draws over no longer has that value, so it is caught at the window even if nothing told
// the layer. A fill tells the layer which pixels it changed (by comparing with a copy of the part it could touch made
// before it), and only those pixels' blocks are drawn again: each is first filled with the pixel's new value, so that
// the parts of a block outside the polygon at the higher resolution keep the colour the surface shows, and the second
// fill then draws over it (a fill that reads what is under it, mask_dest, is given the old block instead).
//
// CHIRON_TERRAIN_HIRES_STATS=1 prints, every 200 composes, how many pixels were drawn from the planes and how many had
// a plane but had lost its value, and the time taken; =3 also tints the pixels not drawn from a plane magenta.
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "gdi32.h"
#include "gdi32_terrain.h"

struct layer {
    struct surface *s;
    int w, h, size;  // the surface's size, and bytes per pixel (1 or 4)
    uint8_t *plane;  // (w * N) x (h * N) pixels
    uint8_t *expect; // w x h pixels: the value the surface had when its block was right
    uint8_t *good;   // w x h
    int dx0, dy0, dx1, dy1;  // the part whose blocks changed since the last compose
};

static void dirty(struct layer *l, int x0, int y0, int x1, int y1) {
    if (x0 >= x1 || y0 >= y1) return;
    if (l->dx0 >= l->dx1) {
        l->dx0 = x0, l->dy0 = y0, l->dx1 = x1, l->dy1 = y1;
        return;
    }
    if (x0 < l->dx0) l->dx0 = x0;
    if (y0 < l->dy0) l->dy0 = y0;
    if (x1 > l->dx1) l->dx1 = x1;
    if (y1 > l->dy1) l->dy1 = y1;
}

struct entry {
    struct surface *s;
    struct layer *l;
    struct entry *next;
};

static struct entry *entries;
// Recursive: a fill's own copies (a model's onto its Buffer) come back here while the fill holds it.
static pthread_mutex_t lock = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
static int N;

int terrain_hires_scale(void) {
    static int scale = -1;
    if (scale < 0) {
        const char *v = getenv("CHIRON_TERRAIN_HIRES");
        scale = v && *v ? atoi(v) : 2;
        if (scale == 1) scale = 2;
        if (scale < 0 || scale > 4) scale = 0;
        N = scale;
    }
    return scale;
}

static struct entry *find(const struct surface *s) {
    for (struct entry *e = entries; e; e = e->next)
        if (e->s == s) return e;
    return NULL;
}

static void layer_free(struct layer *l) {
    if (!l) return;
    free(l->plane), free(l->expect), free(l->good), free(l);
}

void terrain_surface_new(struct surface *s) {
    if (!terrain_hires_scale()) return;
    pthread_mutex_lock(&lock);
    if (!find(s)) {
        struct entry *e = calloc(1, sizeof(*e));
        e->s = s;
        e->next = entries;
        entries = e;
    }
    pthread_mutex_unlock(&lock);
}

void terrain_surface_gone(struct surface *s) {
    if (!terrain_hires_scale()) return;
    pthread_mutex_lock(&lock);
    for (struct entry **p = &entries; *p; p = &(*p)->next)
        if ((*p)->s == s) {
            struct entry *e = *p;
            *p = e->next;
            layer_free(e->l);
            free(e);
            break;
        }
    pthread_mutex_unlock(&lock);
}

// The surface's layer, made if `make` (only for 8 and 32-bit surfaces); dropped if the surface has changed size.
static struct layer *layer_of(struct surface *s, int make) {
    struct entry *e = find(s);
    if (!e) {
        if (!make) return NULL;
        e = calloc(1, sizeof(*e));
        e->s = s;
        e->next = entries;
        entries = e;
    }
    struct layer *l = e->l;
    if (l && (l->w != s->width || l->h != s->height || l->size * 8 != s->bpp)) layer_free(l), l = e->l = NULL;
    if (!l && make && (s->bpp == 8 || s->bpp == 32) && s->width > 0 && s->height > 0) {
        l = calloc(1, sizeof(*l));
        l->s = s, l->w = s->width, l->h = s->height, l->size = s->bpp / 8;
        l->plane = malloc((size_t)l->w * N * l->h * N * l->size + 64);  // a wrapping fill may draw a pixel past the end
        l->expect = malloc((size_t)l->w * l->h * l->size);
        l->good = calloc((size_t)l->w * l->h, 1);
        if (!l->plane || !l->expect || !l->good) layer_free(l), l = NULL;
        else dirty(l, 0, 0, l->w, l->h);
        e->l = l;
    }
    return l;
}

static inline uint32_t get_px(const struct layer *l, const uint8_t *p) { return l->size == 1 ? *p : *(const uint32_t *)p & 0xffffff; }
static inline void put_px(const struct layer *l, uint8_t *p, uint32_t v) {
    if (l->size == 1) *p = (uint8_t)v;
    else *(uint32_t *)p = v;
}
static inline uint8_t *plane_at(const struct layer *l, int x, int y) {
    return l->plane + ((size_t)y * N * l->w * N + (size_t)x * N) * l->size;
}
static inline uint8_t *surf_at(const struct layer *l, int x, int y) { return surface_row(l->s, y) + (size_t)x * l->size; }

static void block_fill(struct layer *l, int x, int y, uint32_t v) {
    uint8_t *p = plane_at(l, x, y);
    size_t pitch = (size_t)l->w * N * l->size;
    for (int j = 0; j < N; j++, p += pitch)
        if (l->size == 1) memset(p, (int)v, (size_t)N);
        else for (int i = 0; i < N; i++) ((uint32_t *)p)[i] = v;
}

// ---- The fills (texture.c) ------------------------------------------------

static struct {
    struct layer *l;
    int x0, y0, x1, y1;  // the part the fill could touch
    uint8_t *before, *good_before;  // the surface's pixels and the layer's good flags there, before the fill
    size_t before_cap;
} pass;

// The DIB whose pixels start at `bits` (top-down 8-bit surfaces only).
static struct surface *surface_at(const uint8_t *bits) {
    for (struct entry *e = entries; e; e = e->next)
        if (e->s->bits == bits && e->s->bpp == 8 && !e->s->bottom_up) return e->s;
    return NULL;
}

static int fill_begin(const uint8_t *bits, int pitch, int w, int h, const int32_t *rect) {
    pthread_mutex_lock(&lock);
    if (pass.l) {  // one pass at a time
        pthread_mutex_unlock(&lock);
        return 0;
    }
    struct surface *s = surface_at(bits);
    int x0 = rect[0] < 0 ? 0 : rect[0], y0 = rect[1] < 0 ? 0 : rect[1];
    int x1 = rect[2], y1 = rect[3];
    if (s) {
        if (x1 > s->width) x1 = s->width;
        if (y1 > s->height) y1 = s->height;
    }
    if (!s || s->stride != pitch || x0 >= x1 || y0 >= y1 || !(pass.l = layer_of(s, 1))) {
        pass.l = NULL;
        pthread_mutex_unlock(&lock);
        return 0;
    }
    pass.x0 = x0, pass.y0 = y0, pass.x1 = x1, pass.y1 = y1;
    size_t need = (size_t)(x1 - x0) * (y1 - y0);
    if (need > pass.before_cap) {
        pass.before = realloc(pass.before, need), pass.good_before = realloc(pass.good_before, need);
        pass.before_cap = need;
    }
    for (int y = y0; y < y1; y++) {
        memcpy(pass.before + (size_t)(y - y0) * (x1 - x0), surface_row(s, y) + x0, (size_t)(x1 - x0));
        memcpy(pass.good_before + (size_t)(y - y0) * (x1 - x0), pass.l->good + (size_t)y * pass.l->w + x0, (size_t)(x1 - x0));
    }
    return 1;  // the lock is held until fill_end
}

static uint8_t *fill_again(int reads_dest, int *pitch, int *scale, int32_t *clip) {
    struct layer *l = pass.l;
    if (!l) return NULL;
    int w = pass.x1 - pass.x0, cx0 = pass.x1, cy0 = pass.y1, cx1 = pass.x0, cy1 = pass.y0;
    for (int y = pass.y0; y < pass.y1; y++) {
        const uint8_t *now = surface_row(l->s, y), *was = pass.before + (size_t)(y - pass.y0) * w;
        for (int x = pass.x0; x < pass.x1; x++) {
            uint8_t v = now[x], old = was[x - pass.x0];
            if (v == old) continue;
            size_t i = (size_t)y * l->w + x;
            if (!reads_dest) block_fill(l, x, y, v);
            else if (!pass.good_before[(size_t)(y - pass.y0) * w + x - pass.x0] || l->expect[i] != old) block_fill(l, x, y, old);
            l->good[i] = 1, l->expect[i] = v;
            if (x < cx0) cx0 = x;
            if (x >= cx1) cx1 = x + 1;
            if (y < cy0) cy0 = y;
            if (y >= cy1) cy1 = y + 1;
        }
    }
    if (cx0 >= cx1) return NULL;
    *pitch = l->w * N, *scale = N;
    clip[0] = cx0 * N, clip[1] = cy0 * N, clip[2] = cx1 * N, clip[3] = cy1 * N;
    return l->plane;
}

static void fill_end(void) {
    if (!pass.l) return;
    pass.l = NULL;
    pthread_mutex_unlock(&lock);
}

const struct texture_layer terrain_texture_layer = {fill_begin, fill_again, fill_end};

// ---- Following copies -----------------------------------------------------

static uint32_t lut[256];

// After pixels were copied from (sx, sy) of `sl`'s surface (or a surface with no layer, sl NULL) to (dx, dy) of `d`'s,
// w x h of them, all of them unless `over` (a colour key): each destination pixel whose value is the source's
// expected one takes the source's block; one that kept its own expected value keeps its block; the rest are not good.
static void follow(struct layer *sl, int sx, int sy, struct layer *dl, int dx, int dy, int w, int h, int over, int convert) {
    if (w <= 0 || h <= 0) return;
    size_t dpitch = (size_t)dl->w * N * dl->size, spitch = sl ? (size_t)sl->w * N * sl->size : 0;
    // A copy within one surface may overlap: take the source's part first.
    uint8_t *tmp_plane = NULL, *tmp_expect = NULL, *tmp_good = NULL;
    if (sl == dl) {
        tmp_plane = malloc((size_t)w * N * h * N * sl->size);
        tmp_expect = malloc((size_t)w * h * sl->size);
        tmp_good = malloc((size_t)w * h);
        for (int y = 0; y < h; y++) {
            memcpy(tmp_expect + (size_t)y * w * sl->size, sl->expect + ((size_t)(sy + y) * sl->w + sx) * sl->size, (size_t)w * sl->size);
            memcpy(tmp_good + (size_t)y * w, sl->good + (size_t)(sy + y) * sl->w + sx, (size_t)w);
            for (int j = 0; j < N; j++)
                memcpy(tmp_plane + ((size_t)(y * N + j) * w * N) * sl->size, plane_at(sl, sx, sy + y) + j * spitch,
                       (size_t)w * N * sl->size);
        }
    }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            size_t di = (size_t)(dy + y) * dl->w + dx + x;
            uint32_t now = get_px(dl, surf_at(dl, dx + x, dy + y));
            int sgood = 0;
            uint32_t sexp = 0;
            const uint8_t *sblock = NULL;
            size_t sbpitch = spitch;
            if (sl) {
                if (tmp_good) {
                    sgood = tmp_good[(size_t)y * w + x];
                    sexp = get_px(sl, tmp_expect + ((size_t)y * w + x) * sl->size);
                    sblock = tmp_plane + ((size_t)y * N * w * N + (size_t)x * N) * sl->size;
                    sbpitch = (size_t)w * N * sl->size;
                } else {
                    size_t si = (size_t)(sy + y) * sl->w + sx + x;
                    sgood = sl->good[si];
                    sexp = get_px(sl, sl->expect + si * sl->size);
                    sblock = plane_at(sl, sx + x, sy + y);
                }
                if (convert) sexp = lut[sexp & 0xff] & 0xffffff;
            }
            if (sgood && sexp == now) {
                uint8_t *db = plane_at(dl, dx + x, dy + y);
                for (int j = 0; j < N; j++, db += dpitch, sblock += sbpitch)
                    if (convert)
                        for (int i = 0; i < N; i++) ((uint32_t *)db)[i] = lut[sblock[i]];
                    else
                        memcpy(db, sblock, (size_t)N * dl->size);
                put_px(dl, dl->expect + di * dl->size, now);
                dl->good[di] = 1;
            } else if (!(over && dl->good[di] && get_px(dl, dl->expect + di * dl->size) == now)) {
                dl->good[di] = 0;
            }
        }
    free(tmp_plane), free(tmp_expect), free(tmp_good);
    dirty(dl, dx, dy, dx + w, dy + h);
}

void terrain_blit(const struct surface *src, int sx, int sy, struct surface *dst, int dx, int dy, int w, int h) {
    if (!terrain_hires_scale() || w <= 0 || h <= 0) return;
    pthread_mutex_lock(&lock);
    struct layer *sl = layer_of((struct surface *)src, 0);
    if (sl && !(sl->size == 1 || dst->bpp == 32)) sl = NULL;  // 32-bit to 8-bit is not followed
    struct layer *dl = layer_of(dst, sl != NULL);
    if (dl && sx >= 0 && sy >= 0 && dx >= 0 && dy >= 0 && dx + w <= dl->w && dy + h <= dl->h &&
        (!sl || (sx + w <= sl->w && sy + h <= sl->h))) {
        int convert = sl && sl->size == 1 && dl->size == 4;
        if (convert)
            for (int i = 0; i < 256; i++) lut[i] = gdi_rgb_to_raw(dst, gdi_raw_to_rgb(src, (uint32_t)i));
        follow(sl, sx, sy, dl, dx, dy, w, h, 0, convert);
    }
    pthread_mutex_unlock(&lock);
}

// The top-down 8-bit DIB whose pixels hold `p`, and where in it.
static struct entry *locate(const uint8_t *p, int *x, int *y) {
    for (struct entry *e = entries; e; e = e->next) {
        const struct surface *s = e->s;
        if (s->bpp != 8 || s->bottom_up || !s->bits || p < s->bits || p >= s->bits + (size_t)s->stride * s->height) continue;
        size_t off = (size_t)(p - s->bits);
        *x = (int)(off % s->stride);
        *y = (int)(off / s->stride);
        return e;
    }
    return NULL;
}

void terrain_engine_copy(const uint8_t *src, const uint8_t *dst, int w, int h, int over) {
    if (!terrain_hires_scale() || w <= 0 || h <= 0) return;
    pthread_mutex_lock(&lock);
    int sx = 0, sy = 0, dx, dy;
    struct entry *de = locate(dst, &dx, &dy), *se = locate(src, &sx, &sy);
    struct layer *sl = se ? layer_of(se->s, 0) : NULL;
    struct layer *dl = de ? layer_of(de->s, sl != NULL) : NULL;
    if (dl && dx + w <= dl->w && dy + h <= dl->h && (!sl || (sx + w <= sl->w && sy + h <= sl->h)))
        follow(sl, sx, sy, dl, dx, dy, w, h, over, 0);
    pthread_mutex_unlock(&lock);
}

// ---- The window ------------------------------------------------------------

// 9/16 of a, 3/16 of b and c and 1/16 of d: the bilinear sample a quarter pixel from a's centre towards b (across),
// c (down) and d (both).
static inline uint32_t mix4(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    uint32_t rb = ((a & 0xff00ff) * 9 + ((b & 0xff00ff) + (c & 0xff00ff)) * 3 + (d & 0xff00ff) + 0x80008) >> 4 & 0xff00ff;
    uint32_t g = ((a & 0xff00) * 9 + ((b & 0xff00) + (c & 0xff00)) * 3 + (d & 0xff00) + 0x800) >> 4 & 0xff00;
    return rb | g;
}

// The frame's own pixel (x, y), blown up smoothly (bilinear) rather than as a block, so that it looks as it does
// without the layer once the window's scaling has been applied.
static void smooth_block(const uint32_t *pixels, int stride, int W, int H, int x, int y, uint32_t *o, int OW, int tint) {
    const uint32_t *row = (const uint32_t *)((const uint8_t *)pixels + (size_t)y * stride);
    if (N == 2) {
        int xl = x > 0 ? x - 1 : x, xr = x < W - 1 ? x + 1 : x;
        const uint32_t *up = y > 0 ? (const uint32_t *)((const uint8_t *)row - stride) : row;
        const uint32_t *dn = y < H - 1 ? (const uint32_t *)((const uint8_t *)row + stride) : row;
        uint32_t c = row[x], v[4] = {mix4(c, row[xl], up[x], up[xl]), mix4(c, row[xr], up[x], up[xr]),
                                     mix4(c, row[xl], dn[x], dn[xl]), mix4(c, row[xr], dn[x], dn[xr])};
        if (tint)
            for (int k = 0; k < 4; k++) v[k] = (v[k] >> 1 & 0x7f7f7f) | 0x800080;
        o[2 * x] = v[0], o[2 * x + 1] = v[1], o[OW + 2 * x] = v[2], o[OW + 2 * x + 1] = v[3];
        return;
    }
    for (int j = 0; j < N; j++) {
        int fy = (2 * j + 1 - N) * 256 / (2 * N);  // the sample's offset from the pixel's centre, /256
        int ny = fy < 0 ? (y > 0 ? y - 1 : y) : (y < H - 1 ? y + 1 : y), wy = fy < 0 ? -fy : fy;
        const uint32_t *row2 = (const uint32_t *)((const uint8_t *)pixels + (size_t)ny * stride);
        for (int i = 0; i < N; i++) {
            int fx = (2 * i + 1 - N) * 256 / (2 * N);
            int nx = fx < 0 ? (x > 0 ? x - 1 : x) : (x < W - 1 ? x + 1 : x), wx = fx < 0 ? -fx : fx;
            uint32_t a = row[x], b = row[nx], c = row2[x], d = row2[nx], v = 0;
            for (int sh = 0; sh < 24; sh += 8) {
                int top = (int)(a >> sh & 255) * (256 - wx) + (int)(b >> sh & 255) * wx;
                int bot = (int)(c >> sh & 255) * (256 - wx) + (int)(d >> sh & 255) * wx;
                v |= (uint32_t)((top * (256 - wy) + bot * wy + 32768) >> 16) << sh;
            }
            if (tint) v = (v >> 1 & 0x7f7f7f) | 0x800080;
            o[(size_t)j * OW + x * N + i] = v;
        }
    }
}

int terrain_compose(struct surface *fb, const uint32_t *pixels, int stride, uint32_t *out, int smooth) {
    if (!terrain_hires_scale() || fb->bpp != 32) return 0;
    pthread_mutex_lock(&lock);
    struct layer *l = layer_of(fb, 0);
    int W = fb->width, H = fb->height, OW = W * N;
    static long n_hi, n_lost, n_composes;
    static double secs;
    static int stats = -1;
    if (stats < 0) stats = getenv("CHIRON_TERRAIN_HIRES_STATS") ? atoi(getenv("CHIRON_TERRAIN_HIRES_STATS")) : 0;
    struct timespec t0, t1;
    if (stats) clock_gettime(CLOCK_MONOTONIC, &t0);

    // Only the part that changed is made again: the frame's pixels that differ from last time's, and the blocks the
    // layer took since, and a pixel round them (a pixel's look depends on its neighbours).
    static uint32_t *prev, *last_out;
    static struct layer *last_l;
    static int last_w, last_h;
    static uint8_t *state;  // per pixel: 0 no block, 1 its block stands, 2 it has lost its value
    static int last_smooth = -1;
    int full = !prev || out != last_out || l != last_l || W != last_w || H != last_h || smooth != last_smooth;
    last_smooth = smooth;
    if (W != last_w || H != last_h) {
        free(prev), free(state);
        prev = malloc((size_t)W * H * 4);
        state = calloc((size_t)W * H, 1);
    }
    last_out = out, last_l = l, last_w = W, last_h = H;
    int x0 = W, y0 = H, x1 = 0, y1 = 0;
    for (int y = 0; y < H; y++) {
        const uint32_t *row = (const uint32_t *)((const uint8_t *)pixels + (size_t)y * stride);
        uint32_t *p = prev + (size_t)y * W;
        if (!full && !memcmp(row, p, (size_t)W * 4)) continue;
        int a = 0, b = W;
        if (!full) {
            while (row[a] == p[a]) a++;
            while (row[b - 1] == p[b - 1]) b--;
        }
        memcpy(p, row, (size_t)W * 4);
        if (a < x0) x0 = a;
        if (b > x1) x1 = b;
        if (y < y0) y0 = y;
        if (y >= y1) y1 = y + 1;
    }
    if (l && l->dx0 < l->dx1) {
        if (l->dx0 < x0) x0 = l->dx0;
        if (l->dy0 < y0) y0 = l->dy0;
        if (l->dx1 > x1) x1 = l->dx1;
        if (l->dy1 > y1) y1 = l->dy1;
        l->dx0 = l->dx1 = 0;
    }
    if (x0 < x1 && y0 < y1) {
        x0 = x0 > 0 ? x0 - 1 : 0, y0 = y0 > 0 ? y0 - 1 : 0;
        x1 = x1 < W ? x1 + 1 : W, y1 = y1 < H ? y1 + 1 : H;
        for (int y = y0 > 0 ? y0 - 1 : 0; y < (y1 < H ? y1 + 1 : H); y++) {
            const uint32_t *row = (const uint32_t *)((const uint8_t *)pixels + (size_t)y * stride);
            uint8_t *st = state + (size_t)y * W;
            int a = x0 > 0 ? x0 - 1 : 0, b = x1 < W ? x1 + 1 : W;
            if (!l) {
                memset(st + a, 0, (size_t)(b - a));
                continue;
            }
            const uint8_t *g = l->good + (size_t)y * W;
            const uint32_t *e = (const uint32_t *)l->expect + (size_t)y * W;
            for (int x = a; x < b; x++) st[x] = !g[x] ? 0 : (row[x] & 0xffffff) == (e[x] & 0xffffff) ? 1 : 2;
        }
        for (int y = y0; y < y1; y++) {
            uint32_t *o = out + (size_t)y * N * OW;
            for (int x = x0; x < x1; x++) {
                const uint8_t *st = state + (size_t)y * W + x;
                int hi = st[0] == 1 && (x == 0 || st[-1] != 2) && (x == W - 1 || st[1] != 2) && (y == 0 || st[-W] != 2) &&
                         (y == H - 1 || st[W] != 2);
                if (hi) {
                    const uint32_t *b = (const uint32_t *)plane_at(l, x, y);
                    for (int j = 0; j < N; j++) memcpy(o + (size_t)j * OW + x * N, b + (size_t)j * OW, (size_t)N * 4);
                } else if (smooth) {
                    smooth_block(pixels, stride, W, H, x, y, o, OW, stats >= 3 && l);
                } else {
                    uint32_t v = ((const uint32_t *)((const uint8_t *)pixels + (size_t)y * stride))[x];
                    if (stats >= 3 && l) v = (v >> 1 & 0x7f7f7f) | 0x800080;
                    for (int j = 0; j < N; j++)
                        for (int i = 0; i < N; i++) o[(size_t)j * OW + x * N + i] = v;
                }
            }
        }
    }
    if (stats) {
        clock_gettime(CLOCK_MONOTONIC, &t1);
        secs += (double)(t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) * 1e-9;
        for (size_t i = 0; l && i < (size_t)W * H; i++) n_lost += state[i] == 2, n_hi += state[i] == 1;
    }
    if (stats && ++n_composes % 200 == 0) {
        fprintf(stderr, "chiron: terrain layer: %ld pixels with a standing block, %ld lost, %.2f ms per compose\n",
                n_hi / 200, n_lost / 200, secs * 1000 / 200);
        n_hi = n_lost = 0, secs = 0;
    }
    pthread_mutex_unlock(&lock);
    return 1;
}
