// A high-resolution text layer, on by default (CHIRON_TEXT_HIRES=0 turns it off, and so does CHIRON_TEXT_AA, whose
// smoothed glyphs it cannot vouch for; the host skips it while the window shows the frame at its own size). The game draws its text into 8-bit Buffers at 1024x768,
// which the window then blows up, so 10-pixel letters come out blocky. With the layer on, each string TextOutA draws is
// also recorded (font, characters, colour, and the pixels it set) against the surface it was drawn on, and the record
// follows the pixels as they are copied: through an unscaled SRCCOPY BitBlt or StretchBlt here, and through Chiron's
// Buffer copies (buffer.c, bufdraw.c tell us): buffer_copy_full and buffer_copy_mask, and unscaled buffer_draw,
// buffer_draw_2 and the buffer_draw_dest pair (the title menu's windows: colour 0 goes through a table, the rest is
// copied). Scaled copies and draws through colour tables are not followed. When the window is presented, each record is
// checked against the frame: every pixel the string set must still have the string's colour (or lie under a newer string
// that passes), and there must not be much more of that colour in and around its box than when it was drawn. A record
// that passes has its pixels painted out of a copy of the frame, with the background taken from alongside, and the
// string is drawn again at the window's own resolution into an overlay (sdl_host.c composites it). A record that fails is
// left alone, so that text looks as it does without the layer. It is for display only: no surface, no game memory and
// nothing a snapshot captures is changed.
//
// Screens seen covered: the panels, popups and tutorial notes, the title menu and its dialogs, the base screen and
// production picker, unit popups, map labels, menus, ticker and message list, the Datalinks, design workshop, social
// engineering, comm and trade windows, Council, reports, preferences, load and save box and Hall of Fame, at 1024x768
// and 800x600. Seen falling back: text something is drawn across (the map cursor over a base's name, a weapon's picture
// over its title), the inverted selection in the load and save box, and the credits, whose letters are colour 0 drawn
// through a tint table (each pixel takes its colour from the picture behind).
//
// CHIRON_TEXT_HIRES_STATS=1 prints the cost every 200 presents; =2 also lists, at each output snapshot, the strings
// shown, those rejected and why, and those that never reached the window; =3 also draws the layer's text in magenta.
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "gdi32.h"
#include "gdi32_hires.h"
#include FT_OUTLINE_H

#define MAX_RUNS 768  // per surface; the oldest go first

struct shape {
    int refs;
    FT_Face face;
    int em_x, em_y, fake_bold;
    int w, h;            // the box of the pixels set
    int ox, oy;          // the pen's start and the baseline, from the box's corner
    int width;           // the string's advance in low-resolution pixels
    int underline, strikeout;
    int missing;         // drawn as its own pixels blown up, since a font's "no glyph" box looks different when large
    int n, count;        // characters, and pixels set
    uint32_t *cp;
    long *advance;
    char *text;
    uint8_t *mask;  // w * h
};

struct run {
    struct shape *shape;
    int x, y;    // the box's corner in the surface
    RECT clip;   // what the DC's clipping allowed, from the box's corner
    uint32_t raw;  // the text's colour as the surface has it
    int extra;     // pixels of that colour in the box that the string did not set
    uint64_t seq;
};

struct tracked {
    struct surface *s;
    struct run *runs;
    int n, cap;
    struct tracked *next;
};

static struct tracked *surfaces;
static uint64_t next_seq;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

int hires_on(void) {
    static int on = -1;
    if (on < 0) {
        const char *v = getenv("CHIRON_TEXT_HIRES"), *aa = getenv("CHIRON_TEXT_AA");
        on = !(v && !strcmp(v, "0")) && !(aa && *aa && strcmp(aa, "0"));
    }
    return on;
}

static int stats_level(void) {
    static int level = -1;
    if (level < 0) level = getenv("CHIRON_TEXT_HIRES_STATS") ? atoi(getenv("CHIRON_TEXT_HIRES_STATS")) : 0;
    return level;
}

static void shape_drop(struct shape *s) {
    if (--s->refs) return;
    free(s->cp), free(s->advance), free(s->text), free(s->mask), free(s);
}

static int shape_same(const struct shape *a, const struct shape *b) {
    return a == b || (a->face == b->face && a->em_x == b->em_x && a->em_y == b->em_y && a->w == b->w && a->h == b->h &&
                      a->n == b->n && a->ox == b->ox && a->oy == b->oy && !strcmp(a->text, b->text) &&
                      !memcmp(a->mask, b->mask, (size_t)a->w * a->h));
}

static struct tracked *find(const struct surface *s) {
    for (struct tracked *t = surfaces; t; t = t->next)
        if (t->s == s) return t;
    return NULL;
}

static struct tracked *track(struct surface *s) {
    struct tracked *t = find(s);
    if (t) return t;
    t = calloc(1, sizeof(*t));
    t->s = s;
    t->next = surfaces;
    surfaces = t;
    return t;
}

void hires_surface_new(struct surface *s) {
    if (!hires_on()) return;
    pthread_mutex_lock(&lock);
    track(s);
    pthread_mutex_unlock(&lock);
}

static void remove_run(struct tracked *t, int i) {
    shape_drop(t->runs[i].shape);
    memmove(&t->runs[i], &t->runs[i + 1], (size_t)(--t->n - i) * sizeof(*t->runs));
}

void hires_surface_gone(struct surface *s) {
    if (!hires_on()) return;
    pthread_mutex_lock(&lock);
    for (struct tracked **p = &surfaces; *p; p = &(*p)->next)
        if ((*p)->s == s) {
            struct tracked *t = *p;
            while (t->n) remove_run(t, t->n - 1);
            *p = t->next;
            free(t->runs), free(t);
            break;
        }
    pthread_mutex_unlock(&lock);
}

// Adds a run (taking a reference to its shape), replacing one of the same string at the same place.
static void add_run(struct tracked *t, const struct run *r) {
    r->shape->refs++;
    for (int i = 0; i < t->n; i++)
        if (t->runs[i].x == r->x && t->runs[i].y == r->y && shape_same(t->runs[i].shape, r->shape)) {
            remove_run(t, i);
            break;
        }
    if (t->n == MAX_RUNS) {
        int old = 0;
        for (int i = 1; i < t->n; i++)
            if (t->runs[i].seq < t->runs[old].seq) old = i;
        remove_run(t, old);
    }
    if (t->n == t->cap) {
        t->cap = t->cap ? t->cap * 2 : 16;
        t->runs = realloc(t->runs, (size_t)t->cap * sizeof(*t->runs));
    }
    t->runs[t->n++] = *r;
}

static uint32_t rgb_at(const struct surface *s, int x, int y) {
    return gdi_raw_to_rgb(s, gdi_get_raw(s, x, y)) & 0xffffff;
}

static int set_by(const struct shape *h, int x, int y) { return x >= 0 && y >= 0 && x < h->w && y < h->h && h->mask[y * h->w + x]; }

// Pixels of the run's colour that the string did not set, in its box and a pixel around it (a string such as "-" fills
// its box, so only the surroundings tell it from a patch of that colour).
static int count_extra(const struct surface *s, const struct run *r) {
    const struct shape *h = r->shape;
    uint32_t rgb = gdi_raw_to_rgb(s, r->raw) & 0xffffff;
    int n = 0;
    for (int y = -1; y <= h->h; y++)
        for (int x = -1; x <= h->w; x++) {
            int sx = r->x + x, sy = r->y + y;
            if (set_by(h, x, y) || sx < 0 || sy < 0 || sx >= s->width || sy >= s->height) continue;
            n += rgb_at(s, sx, sy) == rgb;
        }
    return n;
}

// ---- Recording ------------------------------------------------------------

static struct span { int x0, x1, y; } *spans;
static int n_spans, cap_spans;

void hires_text_begin(void) { n_spans = 0; }

void hires_text_span(int x0, int x1, int y) {
    if (x0 >= x1) return;
    if (n_spans == cap_spans) {
        cap_spans = cap_spans ? cap_spans * 2 : 1024;
        spans = realloc(spans, (size_t)cap_spans * sizeof(*spans));
    }
    spans[n_spans++] = (struct span){x0, x1, y};
}

void hires_text_end(struct surface *s, const struct hires_string *str, const RECT *clip, uint32_t raw) {
    if (!n_spans || str->n <= 0) return;
    int l = spans[0].x0, r = spans[0].x1, top = spans[0].y, bottom = spans[0].y + 1;
    for (int i = 1; i < n_spans; i++) {
        if (spans[i].x0 < l) l = spans[i].x0;
        if (spans[i].x1 > r) r = spans[i].x1;
        if (spans[i].y < top) top = spans[i].y;
        if (spans[i].y >= bottom) bottom = spans[i].y + 1;
    }
    struct shape *h = calloc(1, sizeof(*h));
    h->refs = 1;
    h->face = str->face, h->em_x = str->em_x, h->em_y = str->em_y, h->fake_bold = str->fake_bold;
    h->w = r - l, h->h = bottom - top;
    h->ox = str->x - l, h->oy = str->baseline - top;
    h->width = str->width, h->underline = str->underline, h->strikeout = str->strikeout;
    h->missing = str->missing;
    h->n = str->n;
    h->cp = malloc((size_t)h->n * sizeof(*h->cp));
    memcpy(h->cp, str->cp, (size_t)h->n * sizeof(*h->cp));
    h->advance = malloc((size_t)h->n * sizeof(*h->advance));
    memcpy(h->advance, str->advance, (size_t)h->n * sizeof(*h->advance));
    h->text = strdup(str->text);
    h->mask = calloc((size_t)h->w, (size_t)h->h);
    for (int i = 0; i < n_spans; i++)
        memset(h->mask + (spans[i].y - top) * h->w + spans[i].x0 - l, 1, (size_t)(spans[i].x1 - spans[i].x0));
    for (int i = 0; i < h->w * h->h; i++) h->count += h->mask[i];

    struct run run = {h, l, top, {clip->left - l, clip->top - top, clip->right - l, clip->bottom - top}, raw, 0, 0};
    pthread_mutex_lock(&lock);
    struct tracked *t = track(s);
    run.seq = ++next_seq;
    // Forget older strings here that this one has drawn over and that no longer stand.
    for (int i = t->n - 1; i >= 0; i--) {
        struct run *o = &t->runs[i];
        const struct shape *q = o->shape;
        if (o->x >= r || o->x + q->w <= l || o->y >= bottom || o->y + q->h <= top) continue;
        uint32_t rgb = gdi_raw_to_rgb(s, o->raw) & 0xffffff;
        int gone = 0;
        for (int y = 0; y < q->h && !gone; y++)
            for (int x = 0; x < q->w && !gone; x++) {
                int sx = o->x + x, sy = o->y + y;
                if (!q->mask[y * q->w + x] || sx < 0 || sy < 0 || sx >= s->width || sy >= s->height) continue;
                if (sx >= l && sx < r && sy >= top && sy < bottom && h->mask[(sy - top) * h->w + sx - l]) continue;
                gone = rgb_at(s, sx, sy) != rgb;
            }
        if (gone) remove_run(t, i);
    }
    run.extra = count_extra(s, &run);
    add_run(t, &run);
    pthread_mutex_unlock(&lock);
    shape_drop(h);
}

// ---- Following copies -----------------------------------------------------

// The rectangle (sx, sy) w by h of `src` has been copied to (dx, dy) of `dst`, both inside their surfaces. With
// `over` the copy only wrote some of the destination's pixels (a colour key).
static void follow(struct tracked *src, int sx, int sy, struct tracked *dst, int dx, int dy, int w, int h, int over) {
    static struct run *moved;
    static int cap;
    int n = 0;
    for (int i = 0; src && i < src->n; i++) {
        struct run r = src->runs[i];
        if (r.x >= sx + w || r.x + r.shape->w <= sx || r.y >= sy + h || r.y + r.shape->h <= sy) continue;
        r.x += dx - sx, r.y += dy - sy;
        if (src->s != dst->s) {
            // The same colour in the destination: the index itself between 8-bit surfaces, else its RGB.
            if (src->s->bpp > 8 || dst->s->bpp > 8)
                r.raw = gdi_rgb_to_raw(dst->s, gdi_raw_to_rgb(src->s, r.raw) & 0xffffff);
        }
        if (n == cap) {
            cap = cap ? cap * 2 : 64;
            moved = realloc(moved, (size_t)cap * sizeof(*moved));
        }
        r.shape->refs++;
        moved[n++] = r;
    }
    if (!over)
        for (int i = dst->n - 1; i >= 0; i--) {
            struct run *o = &dst->runs[i];
            if (o->x >= dx && o->y >= dy && o->x + o->shape->w <= dx + w && o->y + o->shape->h <= dy + h)
                remove_run(dst, i);
        }
    for (int i = 0; i < n; i++) {
        add_run(dst, &moved[i]);
        shape_drop(moved[i].shape);
    }
}

void hires_blit(const struct surface *src, int sx, int sy, struct surface *dst, int dx, int dy, int w, int h) {
    if (!hires_on() || w <= 0 || h <= 0) return;
    pthread_mutex_lock(&lock);
    struct tracked *s = find(src), *d = s && s->n ? track(dst) : find(dst);
    if (d) follow(s, sx, sy, d, dx, dy, w, h, 0);
    pthread_mutex_unlock(&lock);
}

// The DIB whose pixels hold `p`, and where in it.
static struct tracked *locate(const uint8_t *p, int *x, int *y) {
    for (struct tracked *t = surfaces; t; t = t->next) {
        const struct surface *s = t->s;
        if (s->bpp != 8 || !s->bits || p < s->bits || p >= s->bits + (size_t)s->stride * s->height) continue;
        size_t off = (size_t)(p - s->bits);
        *x = (int)(off % s->stride);
        *y = s->bottom_up ? s->height - 1 - (int)(off / s->stride) : (int)(off / s->stride);
        return t;
    }
    return NULL;
}

void hires_engine_copy(const uint8_t *src, const uint8_t *dst, int w, int h, int over) {
    if (!hires_on() || w <= 0 || h <= 0) return;
    pthread_mutex_lock(&lock);
    int sx = 0, sy = 0, dx, dy;
    struct tracked *d = locate(dst, &dx, &dy);
    struct tracked *s = d ? locate(src, &sx, &sy) : NULL;
    if (d) follow(s, sx, sy, d, dx, dy, w, h, over);
    pthread_mutex_unlock(&lock);
}

// ---- Checking against the frame -------------------------------------------

static struct run **shown;  // the runs that passed, oldest first
static int n_shown, cap_shown, n_rejected;
static uint32_t *claim;  // per pixel: the generation that claimed it
static int claim_size;
static uint32_t generation;

static int by_seq(const void *a, const void *b) {
    uint64_t x = (*(struct run *const *)a)->seq, y = (*(struct run *const *)b)->seq;
    return x < y ? -1 : x > y;
}

#define FB(x, y) (((const uint32_t *)surface_row(fb, (y)))[x] & 0xffffff)

// Whether every pixel the run set is inside the frame and either has its colour or is already claimed by a newer one,
// and enough of them are its own to see.
static int stands(const struct surface *fb, const struct run *r) {
    const struct shape *h = r->shape;
    if (r->x < 0 || r->y < 0 || r->x + h->w > fb->width || r->y + h->h > fb->height) return 0;
    uint32_t rgb = r->raw & 0xffffff;
    int own = 0;
    for (int y = 0; y < h->h; y++)
        for (int x = 0; x < h->w; x++) {
            if (!h->mask[y * h->w + x] || claim[(r->y + y) * fb->width + r->x + x] == generation) continue;
            if (FB(r->x + x, r->y + y) != rgb) return 0;
            own++;
        }
    return own >= 3 && own * 3 >= h->count;
}

// Whether much more of the run's colour lies around it than when it was drawn, as when a patch of that colour has taken
// its place. A few such pixels are let by: a menu line's underlined letter is ruled after the text, right under it.
static int crowded(const struct surface *fb, const struct run *r) {
    const struct shape *h = r->shape;
    uint32_t rgb = r->raw & 0xffffff;
    int n = 0, allowed = r->extra + (h->w + h->h) / 2;
    for (int y = -1; y <= h->h; y++)
        for (int x = -1; x <= h->w; x++) {
            int fx = r->x + x, fy = r->y + y;
            if (set_by(h, x, y) || fx < 0 || fy < 0 || fx >= fb->width || fy >= fb->height) continue;
            if (claim[fy * fb->width + fx] != generation && FB(fx, fy) == rgb && ++n > allowed) return 1;
        }
    return 0;
}

static void choose(const struct surface *fb, struct tracked *t) {
    static struct run **order;
    static uint8_t *bad;
    static int cap;
    n_shown = n_rejected = 0;
    if (!t || !t->n || fb->bpp != 32) return;
    if (claim_size != fb->width * fb->height) {
        claim_size = fb->width * fb->height;
        free(claim);
        claim = calloc((size_t)claim_size, sizeof(*claim));
    }
    if (cap < t->n) {
        cap = MAX_RUNS;
        order = realloc(order, (size_t)cap * sizeof(*order));
        bad = realloc(bad, (size_t)cap);
    }
    if (cap_shown < t->n) {
        cap_shown = MAX_RUNS;
        shown = realloc(shown, (size_t)cap_shown * sizeof(*shown));
    }
    for (int i = 0; i < t->n; i++) order[i] = &t->runs[i];
    qsort(order, (size_t)t->n, sizeof(*order), by_seq);
    memset(bad, 0, (size_t)t->n);
    // A run that turns out to be crowded takes its claim with it, so go round again without it. (Only the runs that stood
    // this round are asked: their pixels are claimed now, so they would no longer stand on their own.)
    for (int again = 1, round = 0; again; round++) {
        again = 0;
        generation++;
        n_shown = 0;
        for (int i = t->n - 1; i >= 0; i--) {
            struct run *r = order[i];
            if (bad[r - t->runs] || !stands(fb, r)) continue;
            const struct shape *h = r->shape;
            for (int y = 0; y < h->h; y++)
                for (int x = 0; x < h->w; x++)
                    if (h->mask[y * h->w + x]) claim[(r->y + y) * fb->width + r->x + x] = generation;
            shown[n_shown++] = r;
        }
        for (int i = 0; i < n_shown; i++)
            if (crowded(fb, shown[i])) bad[shown[i] - t->runs] = 1, again = 1;
        if (round == 3 && again) {
            n_shown = 0;
            break;
        }
    }
    qsort(shown, (size_t)n_shown, sizeof(*shown), by_seq);
    n_rejected = t->n - n_shown;
}

// Paint the shown strings out of `frame`, a copy of the framebuffer, taking each pixel from the nearest one in its row
// (or else its column) that no string set.
static void erase(uint32_t *frame, int w, int height) {
    for (int i = 0; i < n_shown; i++) {
        const struct run *r = shown[i];
        const struct shape *h = r->shape;
        for (int y = 0; y < h->h; y++)
            for (int x = 0; x < h->w; x++) {
                int px = r->x + x, py = r->y + y;
                if (!h->mask[y * h->w + x]) continue;
                int found = 0;
                for (int d = 1; d <= 12 && !found; d++) {
                    static const int step[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
                    for (int k = 0; k < (d <= 6 ? 2 : 4) && !found; k++) {
                        int e = d <= 6 ? d : d - 6;
                        int qx = px + step[k][0] * e, qy = py + step[k][1] * e;
                        if (qx < 0 || qy < 0 || qx >= w || qy >= height || claim[qy * w + qx] == generation) continue;
                        frame[py * w + px] = frame[qy * w + qx];
                        found = 1;
                    }
                }
            }
    }
}

// ---- Drawing at the window's resolution -----------------------------------

struct big_glyph {
    FT_Face face;
    int size_x, size_y, bold, frac;  // size in 26.6 output pixels; the pen's fraction in quarters
    uint32_t cp;
    int left, top, w, h;
    uint8_t *a;
    struct big_glyph *next;
};

#define BUCKETS 1024
static struct big_glyph *cache[BUCKETS];
static int cached;
static uint8_t weight[256];  // coverage, darkened a little: thin light strokes on dark fade otherwise

static struct big_glyph *big_glyph(FT_Face face, int size_x, int size_y, int bold, int frac, uint32_t cp) {
    unsigned k = (unsigned)((uintptr_t)face >> 4) + cp * 31u + (unsigned)size_y * 131u + (unsigned)(bold * 7 + frac) * 1031u;
    struct big_glyph **b = &cache[k % BUCKETS];
    for (struct big_glyph *g = *b; g; g = g->next)
        if (g->face == face && g->cp == cp && g->size_x == size_x && g->size_y == size_y && g->bold == bold && g->frac == frac)
            return g;
    if (cached > 8000) {  // a window being resized makes many sizes
        for (int i = 0; i < BUCKETS; i++)
            while (cache[i]) {
                struct big_glyph *g = cache[i];
                cache[i] = g->next;
                free(g->a), free(g);
            }
        cached = 0;
    }
    struct big_glyph *g = calloc(1, sizeof(*g));
    *g = (struct big_glyph){face, size_x, size_y, bold, frac, cp, 0, 0, 0, 0, NULL, *b};
    *b = g;
    cached++;
    if (FT_Set_Char_Size(face, size_x, size_y, 72, 72) ||
        FT_Load_Char(face, cp, FT_LOAD_NO_BITMAP | FT_LOAD_TARGET_LIGHT))
        return g;
    FT_GlyphSlot s = face->glyph;
    if (s->format == FT_GLYPH_FORMAT_OUTLINE) {
        if (bold) FT_Outline_EmboldenXY(&s->outline, bold, 0);
        FT_Outline_Translate(&s->outline, frac * 16, 0);
    }
    if (FT_Render_Glyph(s, FT_RENDER_MODE_NORMAL) || s->bitmap.pixel_mode != FT_PIXEL_MODE_GRAY) return g;
    g->left = s->bitmap_left, g->top = s->bitmap_top, g->w = s->bitmap.width, g->h = s->bitmap.rows;
    g->a = malloc((size_t)g->w * g->h + 1);
    for (int y = 0; y < g->h; y++) memcpy(g->a + y * g->w, s->bitmap.buffer + y * s->bitmap.pitch, (size_t)g->w);
    return g;
}

static void blend(uint32_t *out, uint32_t rgb, unsigned a) {
    unsigned da = *out >> 24;
    if (!a) return;
    if (a == 255 || !da) {
        *out = a << 24 | rgb;
        return;
    }
    unsigned under = da * (255 - a) / 255, oa = a + under;
    uint32_t v = 0;
    for (int sh = 0; sh < 24; sh += 8) v |= (((rgb >> sh & 0xff) * a + (*out >> sh & 0xff) * under) / oa) << sh;
    *out = oa << 24 | v;
}

static void draw_run(uint32_t *argb, int ow, int oh, double sx, double sy, const struct run *r, RECT *box) {
    const struct shape *h = r->shape;
    uint32_t rgb = r->raw & 0xffffff;
    if (stats_level() >= 3) rgb = 0xff00ff;  // what the layer draws stands out from what it left alone
    RECT c = {(LONG)lround((r->x + r->clip.left) * sx), (LONG)lround((r->y + r->clip.top) * sy),
              (LONG)lround((r->x + r->clip.right) * sx), (LONG)lround((r->y + r->clip.bottom) * sy)};
    if (c.left < 0) c.left = 0;
    if (c.top < 0) c.top = 0;
    if (c.right > ow) c.right = ow;
    if (c.bottom > oh) c.bottom = oh;
    int size_x = (int)lround(h->em_x * sx * 64), size_y = (int)lround(h->em_y * sy * 64);
    int bold = h->fake_bold ? (int)lround(sx * 64) : 0;
    double origin = r->x + h->ox;
    int base = (int)lround((r->y + h->oy) * sy);
    long long total = 0, cum = 0;
    for (int i = 0; i < h->n; i++) total += h->advance[i];
    *box = (RECT){ow, oh, 0, 0};
#define TOUCH(x, y)                          \
    do {                                     \
        if ((x) < box->left) box->left = (x); \
        if ((y) < box->top) box->top = (y);   \
        if ((x) >= box->right) box->right = (x) + 1;   \
        if ((y) >= box->bottom) box->bottom = (y) + 1; \
    } while (0)
    if (h->missing)
        for (int my = 0; my < h->h; my++)
            for (int mx = 0; mx < h->w; mx++) {
                if (!h->mask[my * h->w + mx]) continue;
                int x0 = (int)lround((r->x + mx) * sx), x1 = (int)lround((r->x + mx + 1) * sx);
                int y0 = (int)lround((r->y + my) * sy), y1 = (int)lround((r->y + my + 1) * sy);
                for (int y = y0 < c.top ? c.top : y0; y < y1 && y < c.bottom; y++)
                    for (int x = x0 < c.left ? c.left : x0; x < x1 && x < c.right; x++) {
                        blend(&argb[y * ow + x], rgb, 255);
                        TOUCH(x, y);
                    }
            }
    for (int i = 0; !h->missing && i < h->n; i++) {
        // Each character starts where its unhinted advance puts it, scaled so that the string ends where it did.
        double pen = (origin + (total > 0 ? (double)cum * h->width / total : 0)) * sx;
        cum += h->advance[i];
        int quarter = (int)lround(pen * 4), ix = quarter >> 2;
        const struct big_glyph *g = big_glyph(h->face, size_x, size_y, bold, quarter & 3, h->cp[i]);
        for (int y = 0; y < g->h; y++) {
            int ty = base - g->top + y;
            if (ty < c.top || ty >= c.bottom) continue;
            for (int x = 0; x < g->w; x++) {
                int tx = ix + g->left + x;
                if (tx < c.left || tx >= c.right || !g->a[y * g->w + x]) continue;
                blend(&argb[ty * ow + tx], rgb, weight[g->a[y * g->w + x]]);
                TOUCH(tx, ty);
            }
        }
    }
    const int rows[2] = {h->underline, h->strikeout};
    for (int k = 0; k < 2; k++) {
        if (rows[k] == INT32_MIN) continue;
        int y0 = (int)lround((r->y + h->oy + rows[k]) * sy), y1 = (int)lround((r->y + h->oy + rows[k] + 1) * sy);
        int x0 = (int)lround(origin * sx), x1 = (int)lround((origin + h->width) * sx);
        for (int y = y0 < c.top ? c.top : y0; y < y1 && y < c.bottom; y++)
            for (int x = x0 < c.left ? c.left : x0; x < x1 && x < c.right; x++) {
                blend(&argb[y * ow + x], rgb, 255);
                TOUCH(x, y);
            }
    }
}

static double now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static struct {
    int presents, redraws;
    double check, draw, worst;
    int shown, rejected;
} cost;

static void count_cost(double ms) {
    if (!stats_level()) return;
    cost.presents++;
    if (ms > cost.worst) cost.worst = ms;
    if (cost.presents < 200) return;
    fprintf(stderr,
            "chiron: hires: %d presents, check and erase %.2f ms each, %d overlay redraws %.2f ms each, worst %.2f ms; "
            "%d strings shown, %d not\n",
            cost.presents, cost.check / cost.presents, cost.redraws, cost.redraws ? cost.draw / cost.redraws : 0,
            cost.worst, cost.shown, cost.rejected);
    memset(&cost, 0, sizeof(cost));
}

int hires_compose(const struct surface *fb, uint32_t *frame, int ow, int oh, uint32_t **overlay, RECT *dirty) {
    static uint32_t *out;
    static int out_w, out_h;
    static uint64_t signature;
    static RECT drawn;  // the overlay's non-empty part
    if (!hires_on() || ow <= 0 || oh <= 0) return 0;
    double start = now_ms();
    pthread_mutex_lock(&lock);
    choose(fb, find(fb));
    int fresh = out_w != ow || out_h != oh;
    if (fresh) {
        free(out);
        out = calloc((size_t)ow * oh, 4);
        out_w = ow, out_h = oh;
        drawn = (RECT){ow, oh, 0, 0};
        signature = 0;
    }
    if (n_shown) {
        for (int y = 0; y < fb->height; y++) memcpy(frame + y * fb->width, surface_row(fb, y), (size_t)fb->width * 4);
        erase(frame, fb->width, fb->height);
    }
    uint64_t sig = 0xcbf29ce484222325u;
#define MIX(v) sig = (sig ^ (uint64_t)(v)) * 0x100000001b3u
    for (int i = 0; i < n_shown; i++) MIX(shown[i]->seq), MIX(shown[i]->x), MIX(shown[i]->y), MIX(shown[i]->raw);
    double checked = now_ms();
    cost.check += checked - start;
    cost.shown = n_shown, cost.rejected = n_rejected;
    *dirty = (RECT){0, 0, 0, 0};
    if (fresh || sig != signature) {
        signature = sig;
        if (!weight[255])
            for (int i = 0; i < 256; i++) weight[i] = (uint8_t)lround(255 * pow(i / 255.0, 0.8));
        RECT now = {ow, oh, 0, 0};
        for (int y = drawn.top; y < drawn.bottom; y++)
            if (drawn.right > drawn.left) memset(out + y * ow + drawn.left, 0, (size_t)(drawn.right - drawn.left) * 4);
        for (int i = 0; i < n_shown; i++) {
            RECT b;
            draw_run(out, ow, oh, (double)ow / fb->width, (double)oh / fb->height, shown[i], &b);
            if (b.left < now.left) now.left = b.left;
            if (b.top < now.top) now.top = b.top;
            if (b.right > now.right) now.right = b.right;
            if (b.bottom > now.bottom) now.bottom = b.bottom;
        }
        // What must reach the texture: what was cleared and what was drawn.
        RECT d = drawn;
        if (now.left < d.left) d.left = now.left;
        if (now.top < d.top) d.top = now.top;
        if (now.right > d.right) d.right = now.right;
        if (now.bottom > d.bottom) d.bottom = now.bottom;
        if (fresh) d = (RECT){0, 0, ow, oh};
        if (d.right > d.left && d.bottom > d.top) *dirty = d;
        drawn = now;
        cost.redraws++;
        cost.draw += now_ms() - checked;
    }
    *overlay = out;
    int n = n_shown;
    pthread_mutex_unlock(&lock);
    count_cost(now_ms() - start);
    return n;
}

// Why a run on the window was not shown, for the report.
static const char *why_not(const struct surface *fb, const struct run *r) {
    static char text[96];
    const struct shape *h = r->shape;
    if (r->x < 0 || r->y < 0 || r->x + h->w > fb->width || r->y + h->h > fb->height) return "leaves the window";
    int wrong = 0, under = 0, fx = 0, fy = 0;
    uint32_t got = 0, rgb = r->raw & 0xffffff;
    for (int y = 0; y < h->h; y++)
        for (int x = 0; x < h->w; x++) {
            if (!h->mask[y * h->w + x]) continue;
            if (claim[(r->y + y) * fb->width + r->x + x] == generation) under++;
            else if (FB(r->x + x, r->y + y) != rgb && !wrong++) fx = r->x + x, fy = r->y + y, got = FB(r->x + x, r->y + y);
        }
    if (wrong)
        snprintf(text, sizeof(text), "%d of %d pixels changed, first (%d,%d) %06x not %06x", wrong, h->count, fx, fy, got, rgb);
    else if ((h->count - under) < 3 || (h->count - under) * 3 < h->count)
        snprintf(text, sizeof(text), "%d of %d pixels under newer text", under, h->count);
    else
        snprintf(text, sizeof(text), "its colour %06x around it (%d allowed)", rgb, r->extra);
    return text;
}

void hires_report(const struct surface *fb) {
    if (stats_level() < 2 || !hires_on()) return;
    pthread_mutex_lock(&lock);
    choose(fb, find(fb));
    struct tracked *screen = find(fb);
    fprintf(stderr, "chiron: hires report: %d shown of %d on the window\n", n_shown, screen ? screen->n : 0);
    for (struct tracked *t = surfaces; t; t = t->next)
        for (int i = 0; i < t->n; i++) {
            const struct run *r = &t->runs[i];
            int on = 0;
            for (int k = 0; k < n_shown; k++) on |= shown[k] == r;
            int reached = 0;
            for (int k = 0; screen && t != screen && k < screen->n; k++) reached |= shape_same(screen->runs[k].shape, r->shape);
            if (t == screen)
                fprintf(stderr, "chiron: hires  %s (%d,%d) \"%s\"%s%s\n", on ? "shown " : "reject", r->x, r->y,
                        r->shape->text, on ? "" : ": ", on ? "" : why_not(fb, r));
            else if (!reached)
                fprintf(stderr, "chiron: hires  unseen %dx%d (%d,%d) \"%s\"\n", t->s->width, t->s->height, r->x, r->y,
                        r->shape->text);
        }
    pthread_mutex_unlock(&lock);
}
