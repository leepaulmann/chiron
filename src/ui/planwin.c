// The plan window, the game's PlanWin: a MapWin (the main map) that shows a few lines drawn on the map between two squares or two
// bases, with the bases and a unit symbol at the ends of each line (the Console's "go to" routine and the battle plans use it, to show
// where a unit is bound and what the AI plans; blink_timer and line_timer make the ends blink and redraw it). It is one global object
// (0x834d70) of a class with the MapWin as its base and a GraphicWin and a Buffer as virtual bases, so the functions get the object (the
// ones the game calls by name) or its GraphicWin base (0x22050 into it: the virtual calls, the redraw) as `this`.
//
// The object is far larger than what this class adds; the class's own fields lie at the end, from 0x21a68: whether the window is on, whether
// the blink is in its lit half, a Buffer of its own (the map as it was before the lines were drawn), the count of lines, the four colours and
// four lines (x1, y1, x2, y2: squares). The MapWin's own words used here: 0x1dd70 (the drawing flags), 0x1dd78, 0x1dd98 (the zoom, set to
// -14), and 0x1ddbc and 0x1ddc0 (the offset of the map on the window).
//
// Rebuilt from the original (see "Rebuilding a screen" in CLAUDE.md): the whole class is here; CHIRON_SKIP=planwin gives it back.
// Each hooked function was switched on after a planted wrong value in it changed a snap of planwin.scene or planwin_mono.scene.
// Written but NOT hooked: the destructor, the scalar deleting destructor and the two deleting entries of the virtual tables. The
// game reaches the destructor only from the atexit handler (0x48ae20), as the game exits, after a scene's last snap, and the
// deleting entries never (nothing deletes the global object), so no plant in them can change a snap; they stay with the
// original. (A plant that wrote to the log from the destructor printed nothing in a scene's run: a scene ends before it runs.)
// Also NOT hooked: blink. The main screen's blink timer (0x50ea9e) calls it on every tick while the window is up, so whatever
// it does shows as pixels that change within a snap's burst, which snapcheck leaves out as animated: a planted blink that
// never flips changed no snap. It stays with the original.
// Also NOT hooked: draw_line, draw_line_base and unk1 (the window's Buffer copied to the class's). The plan window lies under
// the main map's window: only a sliver of it shows (about (782..789, 599..605), and where its bases are drawn, at the
// panel's right), so what these three put into its Buffer never reaches a snap. Planted wrong values (the line in another
// colour and moved by four squares, a line across the map from (-30, -24) to (30, 24) squares off the first unit, the copy
// left out) changed no snap on any attempt; they stay with the original.
// Differences from the original that can't be seen: the "is it a window" test of the GraphicWin's address (never null) is left out.
// Differences from OpenSMACX/Thinker: they have none of these bodies; the names of the fields are our own.
#include "planwin.h"

#include <stddef.h>
#include <stdint.h>

#include "../engine/buffer.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/font.h"
#include "../engine/win.h"
#include "../engine/game.h"
#include "../engine/veh.h"

// ---- Pure parts ------------------------------------------------------------------------------------------

int planwin_base_shown(int omniscient, uint32_t faction_flags, uint8_t tile_visibility, int base_faction, uint8_t base_visibility, int player) {
    if (omniscient) return 1;
    if (!(faction_flags & 0x200) && !(tile_visibility & (1u << player))) return 0;
    if (base_faction != player && !(base_visibility & (1u << player))) return 0;
    return 1;
}

int planwin_on_line(const int32_t *lines, int count, int x, int y) {
    int hit = 0;
    for (int k = 0; k < count; k++) {
        if (x == lines[4 * k] && y == lines[4 * k + 1]) hit = 1;
        if (x == lines[4 * k + 2] && y == lines[4 * k + 3]) hit = 1;
    }
    return hit;
}

uint32_t planwin_marker_flags(int blink_on, int on_line) { return (blink_on && on_line ? 0x200u : 0u) | 0x100u; }

int planwin_mid_x(int a, int b, int width, int flat) {
    int d = b - a < 0 ? a - b : b - a;
    if (!flat && d > width / 2) {
        int m = (d - width / 2) / 2 + (a > b ? a : b);
        if (m < 0) return m + width;
        return m >= width ? m - width : m;
    }
    int m = d / 2 + (a < b ? a : b);
    if (flat) return m;
    if (m < 0) return m + width;
    return m >= width ? m - width : m;
}

// ---- The object ------------------------------------------------------------------------------------------

struct planwin_line {
    int32_t x1, y1, x2, y2;
};

// What the class adds, from 0x21a68 into the object.
struct planwin_tail {
    int32_t active;           // the window is on
    int32_t blink_on;         // the lit half of the blink
    struct game_buffer back;  // the map, before the lines
    int32_t count;
    int32_t color[PLANWIN_LINES];
    struct planwin_line line[PLANWIN_LINES];
};
enum { PLANWIN_TAIL = 0x21a68, PLANWIN_WIN = 0x22050 };
GAME_AT(struct planwin_tail, back, 8);
GAME_AT(struct planwin_tail, count, 8 + 0x588);
GAME_AT(struct planwin_tail, line, 0x2200c - PLANWIN_TAIL);
_Static_assert(sizeof(struct planwin_tail) == 0x2204c - PLANWIN_TAIL, "PlanWin tail size");

static struct planwin_tail *tail_of(void *obj) { return (struct planwin_tail *)((char *)obj + PLANWIN_TAIL); }
static int32_t *map_word(void *obj, uint32_t off) { return (int32_t *)((char *)obj + off); }

// The GraphicWin base: where the object's virtual base table says it is, and its Buffer (at 0x444 into it).
static char *win_base(void *obj) { return (char *)obj + (*(int32_t **)obj)[1]; }
static struct game_buffer *win_buffer(void *obj) { return (struct game_buffer *)(win_base(obj) + 0x444); }

// ---- Lines -----------------------------------------------------------------------------------------------

static void UI_THIS planwin_add_line(void *obj, int x1, int y1, int x2, int y2, int color) {
    struct planwin_tail *t = tail_of(obj);
    if (t->count >= PLANWIN_LINES) return;
    t->line[t->count] = (struct planwin_line){x1, y1, x2, y2};
    t->color[t->count] = color;
    t->count++;
}

static void UI_THIS planwin_add_line_2(void *obj, int base_a, int base_b, int color) {
    struct planwin_tail *t = tail_of(obj);
    const struct base *a = &game_bases[base_a], *b = &game_bases[base_b];
    int32_t ax = a->x, ay = a->y, bx = b->x, by = b->y;
    if (t->count >= PLANWIN_LINES) return;
    t->line[t->count] = (struct planwin_line){ax, ay, bx, by};
    t->color[t->count] = color;
    t->count++;
}

static void UI_THIS planwin_clear_lines(void *obj) { tail_of(obj)->count = 0; }

// The line's pixels: a dashed line (pattern 4, 4) in the colour, between two squares' centres, moved by the map's offset on the window.
static void draw_between(void *obj, int tx1, int ty1, int tx2, int ty2, int color) {
    int p1x, p1y, p2x, p2y;
    game_map_win_tile_to_pixel(obj, tx1, ty1, &p1x, &p1y);
    game_map_win_tile_to_pixel(obj, tx2, ty2, &p2x, &p2y);
    int ox = *map_word(obj, 0x1ddbc), oy = *map_word(obj, 0x1ddc0);
    buffer_pat_line(win_buffer(obj), p1x + ox, p1y + oy, p2x + ox, p2y + oy, 0, color, 4, 4, *game_line_phase);
}

static __attribute__((unused)) void UI_THIS planwin_draw_line_base(void *obj, int base_a, int base_b, int color) {
    draw_between(obj, game_bases[base_a].x, game_bases[base_a].y, game_bases[base_b].x, game_bases[base_b].y, color);
}

static __attribute__((unused)) void UI_THIS planwin_draw_line(void *obj, int x1, int y1, int x2, int y2, int color) { draw_between(obj, x1, y1, x2, y2, color); }

// ---- The window ------------------------------------------------------------------------------------------

static int base_visible_here(const struct base *b, int player) {
    uint32_t flags = game_factions[player].flags;
    int omni = (*game_state & 0x80) != 0;
    uint8_t vis = 0;
    if (!omni && !(flags & 0x200)) vis = (*game_map)[(int)b->y * *game_map_half_width + (b->x >> 1)].visibility;
    return planwin_base_shown(omni, flags, vis, b->faction, b->visibility, player);
}

// The redraw (`win` is the GraphicWin base): the saved map copied onto the window's Buffer, then the bases the player knows of, a unit
// symbol at each end of a line that has no base, and the lines.
static void UI_THIS planwin_on_redraw(void *win) {
    void *obj = (char *)win - PLANWIN_WIN;
    struct planwin_tail *t = tail_of(obj);
    if (!t->active) return;
    struct game_buffer *wbuf = win_buffer(obj);
    buffer_copy(&t->back, wbuf, 0, 0, wbuf->width, -wbuf->neg_height);

    int player = *game_current_faction;
    for (int i = 0; i < *game_base_count; i++) {
        const struct base *b = &game_bases[i];
        if (!base_visible_here(b, player)) continue;
        int hit = 0;
        if (t->blink_on && t->count > 0) hit = planwin_on_line(&t->line[0].x1, t->count, b->x, b->y);
        int px, py;
        game_map_win_tile_to_pixel(obj, b->x, b->y, &px, &py);
        game_base_draw(win_buffer(obj), i, px, py - *map_word(obj, 0x1ddc0), *map_word(obj, 0x1dd98), (int)planwin_marker_flags(t->blink_on, hit));
        player = *game_current_faction;
    }

    for (int k = 0; k < t->count; k++) {
        for (int pass = 0; pass < 2; pass++) {
            int x = pass == 0 ? t->line[k].x2 : t->line[k].x1;
            int y = pass == 0 ? t->line[k].y2 : t->line[k].y1;
            int found = 0;
            for (int j = 0; j < *game_base_count; j++) {
                const struct base *b = &game_bases[j];
                if (!base_visible_here(b, player)) continue;
                if (b->x == x && b->y == y) {
                    found = 1;
                    break;
                }
            }
            if (found) continue;
            int px, py;
            game_map_win_tile_to_pixel(obj, x, y, &px, &py);
            py -= *map_word(obj, 0x1ddc0);
            int veh = veh_fake(2, *game_current_faction);
            game_veh_draw(win_buffer(obj), veh, px, py, *map_word(obj, 0x1dd98), t->blink_on ? 0x300 : 0x100, 1);
            player = *game_current_faction;
        }
    }

    for (int k = 0; k < t->count; k++) draw_between(obj, t->line[k].x1, t->line[k].y1, t->line[k].x2, t->line[k].y2, t->color[k]);

    UI_VCALL(void(UI_THIS *)(void *), win_base(obj), 0xfc);
}

// The window's Buffer copied into the class's own (the map as it is, before the lines).
static __attribute__((unused)) void UI_THIS planwin_unk1(void *obj) {
    struct game_buffer *wbuf = win_buffer(obj);
    buffer_copy(wbuf, &tail_of(obj)->back, 0, 0, wbuf->width, -wbuf->neg_height);
}

// The map drawn again into the window's Buffer, and copied to the class's own.
static void UI_THIS planwin_back_redraw(void *obj) {
    *map_word(obj, 0x1dd70) = (int32_t)0x84010002;
    graphic_win_fill((struct game_win *)win_base(obj), 0);
    game_map_win_draw_map(obj, 0);
    struct game_buffer *wbuf = win_buffer(obj);
    buffer_copy(wbuf, &tail_of(obj)->back, 0, 0, wbuf->width, -wbuf->neg_height);
}

// Whether every square of the first `n` of the radius table around (x, y) that lies on the map falls inside the squares the window shows
// (MapWin's top row 0x1dda8 and the rows below it, 0x1ddd0 + 0x1ddd8; its left column 0x1dda4 and the columns after it, 0x1ddcc + 0x1ddd4,
// with the map's wrap when it isn't flat). Monocenter and opticenter share it.
static int fits_around(void *obj, int x, int y, int n) {
    int wrap = !(*game_map_flat & 1), w = *game_map_width;
    for (int k = 0; k < n; k++) {
        int ax = game_radius_x[k] + x;
        if (wrap) {
            if (ax < 0) ax += w;
            else if (ax >= w) ax -= w;
        }
        int ay = game_radius_y[k] + y;
        if (ay < 0 || ay >= *game_map_height || ax < 0 || ax >= w) continue;
        int top = *map_word(obj, 0x1dda8);
        if (ay < top || ay >= top + *map_word(obj, 0x1ddd0) + *map_word(obj, 0x1ddd8)) return 0;
        int left = *map_word(obj, 0x1dda4), right = left + *map_word(obj, 0x1ddcc) + *map_word(obj, 0x1ddd4);
        if (wrap) {
            if (ax < left) ax += w;
            if (ax >= right) ax -= w;
        }
        if (ax < left || ax >= right) return 0;
    }
    return 1;
}

// The zoom search both centring functions end with: -13, -12, -11 and -10 in turn, keeping the last at which `fit` holds; at the first
// zoom where it doesn't, one step back (to -14 when even -13 doesn't fit). MapWin's view is worked out again for each zoom tried and for
// the one kept. When `force` is set or anything changed (the zoom, or MapWin's view centre 0x1dd9c and 0x1dda0 against the saved ones),
// the map is drawn again and copied to the class's Buffer, as back_redraw does.
static void pick_zoom(void *obj, int x1, int y1, int x2, int y2, int n, int two, int force, int32_t zoom0, int32_t a0, int32_t b0) {
    int32_t *zoom = map_word(obj, 0x1dd98);
    *zoom = -14;
    for (;;) {
        ++*zoom;
        game_map_win_calc_view(obj);
        if (!fits_around(obj, x1, y1, n) || (two && !fits_around(obj, x2, y2, n))) {
            --*zoom;
            break;
        }
        if (*zoom >= -10) break;
    }
    game_map_win_calc_view(obj);
    if (!force && a0 == *map_word(obj, 0x1dd9c) && b0 == *map_word(obj, 0x1dda0) && zoom0 == *zoom) return;
    planwin_back_redraw(obj);
}

// Monocenter moves nothing but picks the zoom at which the 81-square radius around (x, y) fits.
static void UI_THIS planwin_monocenter(void *obj, int x, int y, int force) {
    pick_zoom(obj, x, y, 0, 0, 81, 0, force, *map_word(obj, 0x1dd98), *map_word(obj, 0x1dd9c), *map_word(obj, 0x1dda0));
}

// Opticenter centres the view on the first square (the original works out the middle of the two squares' columns, then sets the view on
// (x1, y1) all the same: the middle is never used) and picks the zoom at which the 25-square radius around both squares fits.
static void UI_THIS planwin_opticenter(void *obj, int x1, int y1, int x2, int y2, int force) {
    int32_t zoom0 = *map_word(obj, 0x1dd98), a0 = *map_word(obj, 0x1dd9c), b0 = *map_word(obj, 0x1dda0);
    *map_word(obj, 0x1dd9c) = x1;
    *map_word(obj, 0x1dda0) = y1;
    pick_zoom(obj, x1, y1, x2, y2, 25, 1, force, zoom0, a0, b0);
}

// Find_view sets MapWin's view centre (0x1dd9c, 0x1dda0) to the middle of two lines' middles: the rows are plain halves, the columns
// planwin_mid_x's. Nothing is drawn.
static void UI_THIS planwin_find_view(void *obj, int x1, int y1, int x2, int y2, int x3, int y3, int x4, int y4) {
    int w = *game_map_width, flat = *game_map_flat & 1;
    int ya = (y2 + y1) / 2, xa = planwin_mid_x(x1, x2, w, flat);
    int yb = (y4 + y3) / 2, xb = planwin_mid_x(x3, x4, w, flat);
    *map_word(obj, 0x1dd9c) = planwin_mid_x(xa, xb, w, flat);
    *map_word(obj, 0x1dda0) = (ya + yb) / 2;
}

// The blink: the lit half flips, and the GraphicWin base is asked (virtual slot 0x30) to show what changed.
static __attribute__((unused)) int UI_THIS planwin_blink(void *obj) {
    struct planwin_tail *t = tail_of(obj);
    if (!t->active) return 0;
    t->blink_on = t->blink_on == 0;
    return ((int(UI_THIS *)(void *))((*(void ***)win_base(obj))[0x30 / 4]))(win_base(obj));
}

static void UI_THIS planwin_close(void *obj) {
    tail_of(obj)->active = 0;
    game_map_win_close(obj);
}

static void UI_THIS planwin_init(void *obj, int unused) {
    (void)unused;
    struct planwin_tail *t = tail_of(obj);
    t->active = 1;
    t->count = 0;
    *map_word(obj, 0x1dd78) = 1;
    game_map_win_clear_all(obj, 1);
    game_map_win_init_2(obj, 3, 0);
    *map_word(obj, 0x1dd98) = -14;
    struct game_buffer *wbuf = win_buffer(obj);
    buffer_init(&t->back, wbuf->width, -wbuf->neg_height, 0, 0);
}

// ---- Life cycle ------------------------------------------------------------------------------------------

// The constructor (`most_derived` is the flag the compiler passes: set for the global object, whose virtual bases it builds first): the
// GraphicWin base, then the MapWin part, the class's Buffer, the GraphicWin's and its Buffer's tables of this class, the word before the
// GraphicWin (its displacement from where MapWin expects it), and the window off.
static void *UI_THIS planwin_ctor(void *obj, int most_derived) {
    if (most_derived) {
        *(uint32_t *)obj = game_va(0x66d414);
        graphic_win_ctor((struct game_win *)((char *)obj + PLANWIN_WIN));
    }
    game_basewin_render_ctor(obj, 0);
    buffer_ctor(&tail_of(obj)->back);
    int32_t vb = (*(int32_t **)obj)[1];
    *(uint32_t *)((char *)obj + vb) = game_va(0x66d2ac);
    *(uint32_t *)((char *)obj + vb + 0x444) = game_va(0x66d2a4);
    *(int32_t *)((char *)obj + vb - 4) = vb - PLANWIN_WIN;
    tail_of(obj)->blink_on = 0;
    tail_of(obj)->active = 0;
    return obj;
}

// The two small objects' destructor the MapWin part's arrays use (0x6252b0): it sets their first two words to 3 and 0.
static void small_dtor(void *o) {
    ((int32_t *)o)[0] = 3;
    ((int32_t *)o)[1] = 0;
}

// The destructor (`win` is the GraphicWin base): the class's Buffer, then the MapWin part as the compiler inlined its destructor (MapWin's
// tables put back, its clear_all(0), and its members from the last: four image buttons, three fonts, three Buffers, and the small objects
// of its two arrays and the one between them, each array from its last element).
static void UI_THIS planwin_dtor(void *win) {
    char *obj = (char *)win - PLANWIN_WIN;
    buffer_dtor(&tail_of(obj)->back);
    int32_t vb = (*(int32_t **)obj)[1];
    *(uint32_t *)(obj + vb) = game_va(0x66a57c);
    *(uint32_t *)(obj + vb + 0x444) = game_va(0x66a574);
    *(int32_t *)(obj + vb - 4) = vb - PLANWIN_TAIL - 4;
    game_map_win_clear_all(obj, 0);
    for (int i = 3; i >= 0; i--) image_button_dtor((struct game_button *)(obj + 0x1ef54 + i * 0xabc));
    font_dtor((struct font *)(obj + 0x1ef20));
    font_dtor((struct font *)(obj + 0x1eef4));
    font_dtor((struct font *)(obj + 0x1eec8));
    buffer_dtor((struct game_buffer *)(obj + 0x1e938));
    buffer_dtor((struct game_buffer *)(obj + 0x1e3b0));
    buffer_dtor((struct game_buffer *)(obj + 0x1de28));
    small_dtor(obj + 0x1db0c);
    for (int i = 0xc4 - 1; i >= 0; i--) small_dtor(obj + 0x98c + i * 0x260);
    for (int i = 4 - 1; i >= 0; i--) small_dtor(obj + 0xc + i * 0x260);
}

// The scalar deleting destructor (`win` is the GraphicWin base): the destructor, the GraphicWin's, and the object freed when bit 0 is set.
static void *UI_THIS planwin_scalar_dtor(void *win, int flags) {
    char *obj = (char *)win - PLANWIN_WIN;
    planwin_dtor(win);
    graphic_win_dtor((struct game_win *)win);
    if (flags & 1) game_free(obj);
    return obj;
}

// The deleting entries of the virtual tables: the GraphicWin's (`this` less the displacement word before it) and its Buffer's (0x444
// further, and its own displacement word).
static __attribute__((unused)) void *UI_THIS planwin_operator_delete(void *win, int flags) {
    return planwin_scalar_dtor((char *)win - ((int32_t *)win)[-1], flags);
}
static __attribute__((unused)) void *UI_THIS planwin_buffer_delete(void *buf, int flags) {
    char *win = (char *)buf - *(int32_t *)((char *)buf - 0x448);
    return planwin_scalar_dtor(win - 0x444, flags);
}

// ---- Hooks -------------------------------------------------------------------------------------------------

static const struct hook planwin_hooks[] = {
    UI_HOOK(0x48ae40, planwin_add_line, 0x55, 0x8b, 0xec, 0x8b, 0x81, 0xf8, 0x1f, 0x02, 0x00),  // push ebp; mov ebp, esp; mov eax, [ecx+0x21ff8]
    UI_HOOK(0x48ae90, planwin_add_line_2, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c, 0x53, 0x56),  // push ebp; mov ebp, esp; mov eax, [ebp+12]
    UI_HOOK(0x48af20, planwin_clear_lines, 0xc7, 0x81, 0xf8, 0x1f, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00),  // mov [ecx+0x21ff8], 0
    UI_HOOK(0x48af30, planwin_on_redraw, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x2c, 0x57, 0x8b, 0xf9),  // push ebp; mov ebp, esp; sub esp, 0x2c; push edi; mov edi, ecx
    // NOT HOOKED (see the header): UI_HOOK(0x48b3c0, planwin_unk1, 0x8b, 0x01, 0x8b, 0x50, 0x04, 0x8d, 0x04, 0x0a),  // mov eax, [ecx]; mov edx, [eax+4]; lea eax, [edx+ecx]
    UI_HOOK(0x48b3f0, planwin_back_redraw, 0x56, 0x8b, 0xf1, 0x6a, 0x00),  // push esi; mov esi, ecx; push 0
    UI_HOOK(0x48b8e0, planwin_monocenter, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14, 0x53, 0x56),  // push ebp; mov ebp, esp; sub esp, 0x14; push ebx; push esi
    // NOT HOOKED (see the header): UI_HOOK(0x48bab0, planwin_draw_line_base, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x0c, 0x8b, 0x45, 0x08),
    // NOT HOOKED (see the header): UI_HOOK(0x48bb80, planwin_draw_line, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08, 0x8b, 0x55, 0x0c),
    // NOT HOOKED (see the header): UI_HOOK(0x48bc20, planwin_blink, 0x8b, 0x81, 0x68, 0x1a, 0x02, 0x00, 0x85, 0xc0),  // mov eax, [ecx+0x21a68]; test eax, eax
    UI_HOOK(0x48bc50, planwin_close, 0xc7, 0x81, 0x68, 0x1a, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00),  // mov [ecx+0x21a68], 0 (then a jump to MapWin_close)
    UI_HOOK(0x48bc60, planwin_init, 0x56, 0x8b, 0xf1, 0xb8, 0x01, 0x00, 0x00, 0x00),  // push esi; mov esi, ecx; mov eax, 1
    UI_HOOK(0x48b450, planwin_find_view, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x14),  // push ebp; mov ebp, esp; push ecx; mov eax, [ebp+20]
    UI_HOOK(0x48b630, planwin_opticenter, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14, 0x53),  // push ebp; mov ebp, esp; sub esp, 0x14; push ebx
    UI_HOOK(0x48bcd0, planwin_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xfb, 0x81, 0x65, 0x00),  // push ebp; mov ebp, esp; push -1; push handler
    // NOT HOOKED (reached only at exit, see the header): UI_HOOK(0x48bd80, planwin_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xd4, 0x82, 0x65, 0x00),  // push ebp; mov ebp, esp; push -1; push handler
    // NOT HOOKED (reached only at exit, see the header): UI_HOOK(0x48bf20, planwin_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x8d, 0xb1, 0xb0, 0xdf, 0xfd, 0xff),  // push ebp; mov ebp, esp; push esi; lea esi, [ecx-0x22050]
    // NOT HOOKED (reached only at exit, see the header): UI_HOOK_CALL(0x48bf10, planwin_operator_delete, 0x2b, 0x49, 0xfc, 0xe9, 0x08, 0x00, 0x00, 0x00),  // sub ecx, [ecx-4]; jmp the scalar destructor
    // NOT HOOKED (reached only at exit, see the header): UI_HOOK(0x48c040, planwin_buffer_delete, 0x2b, 0x89, 0xb8, 0xfb, 0xff, 0xff),  // sub ecx, [ecx-0x448] (then sub ecx, 0x444 and a jump)
};

struct hook_module planwin_module = {"planwin", planwin_hooks, UI_HOOK_COUNT(planwin_hooks), NULL, NULL, -1};
