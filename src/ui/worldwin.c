// The world map, the game's WorldWin: the whole planet drawn small in the main screen's bottom panel, in place of the
// spare map window game_map_wins[1] (the panel's button pair 0x3ee/0x3ef of the MainInterface's ButtonGroup chooses which
// of the two is shown). It is one global object (0x8e9f60) built by a static initializer: a GraphicWin (the window
// itself), two work Buffers and an embedded MapWin, zoomed all the way out, that draws the planet. on_redraw has the
// MapWin draw the terrain into one Buffer and the bases over a copy of it in the other, puts that into the window
// (centred, or stretched when the window is smaller than the planet) and draws the box of what the main map shows.
// A left click centres the main map on the square under the mouse (with Shift, the spare map window is shown again
// instead, centred where the main map is); a right click opens a menu.
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md); CHIRON_SKIP=worldwin gives every
// function here back. The object keeps the original's layout; the embedded MapWin's functions (draw_map,
// gen_bases_only, set_center, its constructor) are called through the game's addresses, so mapwin.c's versions answer
// where it hooks them. console.c (proc_zoom_key) calls pixel_to_square by address and mapwin.c (set_center) calls
// follow by address: both reach the functions here through the hooks.
//
// STATUS. Hooked, each with the plant that changed a snap of tests/scenes/worldwin.scene (pixels or the state of the
// object's words): open (0x4c3990; the mode word 2: every snap's state, since Console_human_turn opens it on loading),
// close (0x4c3950; the mode word 0: "close"), show_all (0x4c39d0; the two maps swapped: "show-all"), hide_all
// (0x4c3a40; the world button chosen: "hide-all"), right_menu (0x4c3ab0; the first separator left out: "menu"), click
// (0x4c3d40; the main map centred two columns east: "click"; the Shift path's mode word 0: "shift-click"),
// on_left_click (0x4c3e50; the pixel 20 east: "click"), on_right_click (0x4c3e70; taken as a left click: "menu"),
// follow (0x4c3ea0; not drawn: the view box left behind in "click"), on_redraw (0x4c3ec0; the stretched copy 3
// pixels narrower: "revealed" on), pixel_to_square (0x4c43f0; x one more: "click-west"), map_to_world (0x4c44e0; x
// one more: the view box in every snap), redraw_update (0x4c45f0; not drawn: "revealed"), draw_view_box (0x4c4630;
// the colour 0xfe: every snap; the wrapped box's lines moved: "click-west"), init (0x4c49a0; the word 0x239c0 set to
// 5: the state of every snap) and the constructor (0x4c4bf0; the MapWin built with flag 0: the game crashed before the
// first snap).
// Written from the disassembly, not shown by a plant (on paths of hooked functions): the centred path of on_redraw and
// the offset paths of pixel_to_square and map_to_world (the panel's window, 239 by 119, is always smaller than the
// planet, 320 by 152 for the smallest maps, so the picture is stretched and the offsets are 0; the unit test checks the
// arithmetic); the window cleared before the terrain is drawn again (left out: no snap changed, the whole planet is
// drawn over it) and right_menu's last button_group_set (left out: no snap changed).
// Two functions nothing calls are hooked and reached by scene.c's `host worldwin 8` and `9`, which hash the window's
// three Buffers (0x444, 0xa1c, 0xfa4) into a state region `ww_bufs`: the full terrain redraw 0x4c4230 (with and
// without its resize argument) and draw_view_box's twin 0x4c47f0 (drawn only while the word 0x239d0 is set, from the
// main MapWin 0x7d3c40's view words); worldwin.scene's steps from 213 on.
// The destructor (0x4c4a70), the scalar deleting destructor (0x4c4c70) and the Buffer's operator-delete thunk
// (0x4c4ca0) are hooked in uilife2.c and checked there against spies; the static initializer (0x4c38b0) and its
// atexit thunk (0x4c38d0) are statinit.c's.
// The other dead functions, which nothing calls and no table holds (coverage.py sees them by the padding before them),
// are written below and hooked in uilife2.c, whose sweep checks them against spies and a recorder vtable: 0x4c38e0 and
// 0x4c3910 (the world/map switch's two halves without the mode word), 0x4c3a70 (the video rectangle, inlined in
// init) and 0x4c4610 (redraw_update's twin). 0x4c4cb0, once listed here as a window-list append, is the append of an
// abstract item class after WorldWin's code (uilife2.c).
// Not hooked (still the original's): on_left_double_click (0x4c3e90, `ret 8`) and clear_terrain (0x4c45e0, `ret`,
// called by world_climate): shorter than a jump.
//
// Differences from the original that can't be seen: the exception frames are not reproduced.
// Differences from OpenSMACX/Thinker: neither has these functions' bodies; the names are our own.
#include "worldwin.h"

#include <stddef.h>
#include <stdint.h>

#include "../engine/buffer.h"
#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- Pure parts -----------------------------------------------------------------------------------------------

int worldwin_square_unit(int lift, int lift_div) {
    int unit = lift > 0 ? lift * 50 / lift_div : 6;
    return (unit + 1) / 4 * 4;
}

void worldwin_planet_size(int map_w, int map_h, int unit, int32_t *w, int32_t *h) {
    *w = map_w / 2 * unit * 2;
    *h = (map_h / 2 - 2) * unit;
}

void worldwin_center(int win_w, int win_h, int pw, int ph, int32_t *off_x, int32_t *off_y) {
    *off_x = (win_w - pw) / 2;
    *off_y = -((-win_h + ph) / 2);  // (the original keeps the height negative)
}

int worldwin_pixel_square(const struct worldwin_geom *g, int px, int py, int32_t *x, int32_t *y) {
    int w, h;
    if (!g->off_x && !g->off_y) {
        w = g->win_w, h = g->win_h;
    } else {
        if (px < g->off_x || py < g->off_y || px >= g->view_w + g->off_x || py >= g->off_y + g->view_h) return 1;
        px -= g->off_x, py -= g->off_y;
        w = g->view_w, h = g->view_h;
    }
    *x = g->map_w * px / w;
    int sy = g->map_h * py / h;
    *y = sy;
    sy = (*x & 1) ? sy | 1 : sy & ~1;
    *y = sy;
    return !(sy >= 0 && sy < g->map_h && *x >= 0 && *x < g->map_w);
}

int worldwin_square_pixel(const struct worldwin_geom *g, int x, int y, int32_t *px, int32_t *py) {
    if (!g->flat) {
        if (x < 0) x += g->map_w;
        else if (x >= g->map_w) x -= g->map_w;
    }
    int last = g->map_h - 1;
    if (y < 0 || last < 0) y = 0;
    else if (y > last) y = last;
    if (y < 0 || y >= g->map_h || x < 0 || x >= g->map_w) return 1;
    if (!g->off_x && !g->off_y) {
        *px = g->win_w * x / g->map_w;
        *py = -(-g->win_h * y / g->map_h);
    } else {
        *px = g->view_w * x / g->map_w + g->off_x;
        *py = g->off_y - (-g->view_h * y / g->map_h);
    }
    return 0;
}

// ---- The object -----------------------------------------------------------------------------------------------

enum { WORLDWIN_BASE = 0x8e9f60, MAPWIN_SIZE = 0x22480 };

// draw_flags: what on_redraw has to do.
enum {
    WW_BASES = 0x1,    // the bases drawn again (over the kept terrain, which is drawn again too)
    WW_BASES_2 = 0x2,  // the bases drawn again over the kept terrain
    WW_TERRAIN = 0x4,  // the terrain drawn again from nothing
    WW_RESIZE = 0x8,   // the planet's size worked out again (then the terrain too)
};

struct game_worldwin {
    struct game_win win;               // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;            // 0x444
    GAME_PAD(0x9cc, 0xa14);
    int32_t planet_w, planet_h;        // 0xa14: the planet picture's size
    struct game_buffer with_bases;     // 0xa1c: the terrain with the bases over it, put into the window
    struct game_buffer terrain;        // 0xfa4: the terrain alone, kept between redraws
    uint8_t map[MAPWIN_SIZE];          // 0x152c: the MapWin that draws the planet (mapwin.c)
    GAME_PAD(0x239ac, 0x239bc);
    int32_t draw_flags;                // 0x239bc
    int32_t unused_c0;                 // 0x239c0: zeroed by init
    int32_t off_x, off_y;              // 0x239c4: where the planet picture is in the window (0, 0 when stretched)
    int32_t map_shown;                 // 0x239cc: 1 when the spare map window is shown in the panel instead
    int32_t unused_d0;                 // 0x239d0: zeroed by init
};
GAME_AT(struct game_worldwin, buf, 0x444);
GAME_AT(struct game_worldwin, planet_w, 0xa14);
GAME_AT(struct game_worldwin, with_bases, 0xa1c);
GAME_AT(struct game_worldwin, terrain, 0xfa4);
GAME_AT(struct game_worldwin, map, 0x152c);
GAME_AT(struct game_worldwin, draw_flags, 0x239bc);
GAME_AT(struct game_worldwin, off_x, 0x239c4);
GAME_AT(struct game_worldwin, map_shown, 0x239cc);
_Static_assert(sizeof(struct game_worldwin) == 0x239d4, "layout of the game's WorldWin");

// The slots of the window's vtable used here (byte offsets), and the vtables the constructor sets.
enum { VT_SHOW = 0x4, VT_HIDE = 0x8, VT_RESIZE = 0xc, VT_REDRAW = 0x30 };
enum { VTABLE_WIN = 0x66df30, VTABLE_BUF = 0x66df28 };

// The embedded MapWin's fields.
enum {
    MW_FLAGS = 0x1dd70, MW_TOGGLE_B = 0x1dd78, MW_ZOOM = 0x1dd98, MW_CENTER_X = 0x1dd9c, MW_CENTER_Y = 0x1dda0,
    MW_PIXEL_LEFT = 0x1ddac, MW_PIXEL_TOP = 0x1ddb0,
    MW_FLAGS_TERRAIN = (int32_t)0x80000000, MW_FLAGS_BASES = (int32_t)0x80000080, MW_ZOOM_PLANET = -14,
};

// The game's words read by address.
enum {
    MAP_W = 0x949870, MAP_H = 0x949874, MAP_TOGGLE_FLAT = 0x94988c,
    LIFT_SCALE = 0x691e6c, LIFT_SCALE_DIV = 0x691e70,
    // The Console's view (its MapWin's fields): the first square shown, the pixel offset of the scroll, the squares across
    // and down (the odd rows' and the even rows').
    VIEW_TILE_LEFT = 0x933454, VIEW_TILE_TOP = 0x933458, VIEW_PIXEL_LEFT = 0x93345c, VIEW_PIXEL_TOP = 0x933460,
    VIEW_COLS_A = 0x93347c, VIEW_ROWS_A = 0x933480, VIEW_COLS_B = 0x933484, VIEW_ROWS_B = 0x933488,
    BUTTON_GROUP = 0x7cd12c, ID_WORLD = 0x3ee, ID_MAP = 0x3ef,  // the panel's button pair
    GAME_FLAGS = 0x9a64c0,                                      // bit 0x800: menus answer nothing
    CLICK_WORD = 0x6e8150,                                      // cleared by a click
    POPUP_CALLBACK = 0x539920,
    VIDEO_FLAGS = 0x939ed8, VIDEO_RECT = 0x7af51c, WIN_RECT = 0x939f08, INIT_DONE = 0x90d938, MAIN_INTERFACE = 0x7ae820,
    BOX_COLOR = 0xff,
    MAIN_MAPWIN = 0x7d3c40,  // MapWin *: the main map
    REDRAW_BUSY = 0x90d93c,  // set while redraw_terrain runs
};
// The menu's lines (labels.txt entries, by byte offset as the original reads them) and ids.
enum { MENU_ID_GOTO = 1, MENU_ID_REDRAW = 2, MENU_ID_MAP = 4, MENU_ID_HELP = 0x14, MENU_SEPARATOR = 0x63 };
enum { LABEL_MAP = 0xc00, LABEL_GOTO = 0x910, LABEL_REDRAW = 0x914, LABEL_HELP = 0x8fc };

static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static int32_t *word_at(uint32_t addr) { return game_at(addr); }
static const char *label(int byte_offset) { return game_label(byte_offset / 4); }
static int32_t *mw_word(struct game_worldwin *ww, uint32_t off) { return (int32_t *)(ww->map + off); }
// A map window's GraphicWin (its virtual base), and that window's Buffer.
static struct game_win *mw_win(uint8_t *mw) { return (struct game_win *)(mw + ((int32_t *)*(uint32_t **)mw)[1]); }
static struct game_buffer *win_buf(struct game_win *w) { return (struct game_buffer *)((uint8_t *)w + 0x444); }
static uint8_t *map_win(int i) { return (uint8_t *)game_map_wins[i]; }

typedef void(UI_THIS *mw_fn)(void *mw);
typedef void(UI_THIS *mw_int_fn)(void *mw, int a);
typedef void(UI_THIS *win_init_2_fn)(void *w, const void *rect, int a, int flags, void *parent, int b, int c);
typedef void(UI_THIS *win_size_fn)(void *w, int width, int height, int repaint);
typedef void(UI_THIS *win_show_fn)(void *w, int a);
typedef void(UI_THIS *win_fn)(void *w);
typedef int(__attribute__((stdcall)) *stretch_mode_fn)(void *dc, int mode);
enum {
    MAPWIN_CTOR = 0x4626e0, MAPWIN_CLEAR = 0x462870, MAPWIN_INIT_2 = 0x470a90, MAPWIN_DRAW_MAP = 0x46a550,
    MAPWIN_GEN_BASES_ONLY = 0x469b40, MAPWIN_SET_CENTER = 0x46b1f0, GRAPHIC_WIN_INIT_2 = 0x5d50a0,
    SET_DIRTY = 0x592a80, SET_DIRTY_QUIET = 0x592af0, IMPORT_SET_STRETCH_BLT_MODE = 0x6690d4,
};

static void set_center(uint8_t *mw, int x, int y) {
    ((void(UI_THIS *)(void *, int, int, int))game_at(MAPWIN_SET_CENTER))(mw, x, y, 1);
}
// The spare map window shown or hidden (its Win's virtual show and hide).
static void spare_map_show(void) { UI_VCALL(win_show_fn, mw_win(map_win(1)), VT_SHOW, 0); }
static void spare_map_hide(void) { UI_VCALL(win_fn, mw_win(map_win(1)), VT_HIDE); }

static struct worldwin_geom geom_of(struct game_worldwin *ww) {
    struct game_buffer *view = win_buf(mw_win(ww->map));
    return (struct worldwin_geom){ww->off_x, ww->off_y, ww->buf.width, -ww->buf.neg_height, view->width, -view->neg_height,
                                  word(MAP_W), word(MAP_H), *(uint8_t *)game_at(MAP_TOGGLE_FLAT) & 1};
}

// ---- Showing and hiding ---------------------------------------------------------------------------------------

// The spare map window shown in the panel in place of the world map (the button pair set to the map's).
static void show_map(struct game_worldwin *ww) {
    (void)ww;
    button_group_set(game_at(BUTTON_GROUP), ID_MAP, 0);
    spare_map_show();
    game_win_hide(game_at(WORLDWIN_BASE));
}

// The world map shown in the panel in place of the spare map window.
static void show_world(struct game_worldwin *ww) {
    (void)ww;
    button_group_set(game_at(BUTTON_GROUP), ID_WORLD, 0);
    spare_map_hide();
    game_win_show(game_at(WORLDWIN_BASE), 0);
}

void UI_THIS worldwin_close(struct game_worldwin *ww) {
    ww->map_shown = 1;
    show_map(ww);
}

void UI_THIS worldwin_open(struct game_worldwin *ww) {
    ww->map_shown = 0;
    show_world(ww);
}

// The one of the two the mode says shown again (after the panel was covered).
void UI_THIS worldwin_show_all(struct game_worldwin *ww) {
    if (ww->map_shown) show_map(ww);
    else show_world(ww);
}

// Both hidden: no button of the pair chosen.
void UI_THIS worldwin_hide_all(struct game_worldwin *ww) {
    (void)ww;
    button_group_set(game_at(BUTTON_GROUP), -1, 0);
    spare_map_hide();
    game_win_hide(game_at(WORLDWIN_BASE));
}

// ---- Geometry -------------------------------------------------------------------------------------------------

int UI_THIS worldwin_pixel_to_square(struct game_worldwin *ww, int px, int py, int32_t *x, int32_t *y) {
    struct worldwin_geom g = geom_of(ww);
    return worldwin_pixel_square(&g, px, py, x, y);
}

int UI_THIS worldwin_map_to_world(struct game_worldwin *ww, int x, int y, int32_t *px, int32_t *py) {
    struct worldwin_geom g = geom_of(ww);
    return worldwin_square_pixel(&g, x, y, px, py);
}

// ---- Drawing --------------------------------------------------------------------------------------------------

// The box of the squares the main map shows, drawn into the window's Buffer, when the main map is not scrolled by
// pixels. A box that does not cross the map's east edge is one rectangle; one that does is drawn as its two ends, each
// open towards the edge of the planet picture.
static void view_box(struct game_worldwin *ww, const int32_t r[4], int color) {
    struct game_buffer *b = &ww->buf;
    int left = r[0], top = r[1], right = r[2] - 1, bottom = r[3] - 1;
    if (left <= r[2]) {
        buffer_box_rect(b, (int32_t *)r, color, color);
        return;
    }
    // The western end, from the picture's left edge to the box's right.
    buffer_hline(b, ww->off_x, right, top, color);
    buffer_hline(b, ww->off_x, right - 1, bottom, color);
    buffer_vline(b, right, top + 1, bottom, color);
    // The eastern end, from the box's left to the picture's right edge.
    int edge = ww->off_x ? win_buf(mw_win(ww->map))->width + ww->off_x - 1 : ww->buf.width - 1;
    buffer_hline(b, left + 1, edge, top, color);
    buffer_hline(b, left, edge, bottom, color);
    buffer_vline(b, left, top, bottom - 1, color);
}

void UI_THIS worldwin_draw_view_box(struct game_worldwin *ww) {
    if (!word(VIEW_COLS_A) || word(VIEW_PIXEL_LEFT) || word(VIEW_PIXEL_TOP)) return;
    int32_t r[4];  // left, top, right, bottom
    if (worldwin_map_to_world(ww, word(VIEW_TILE_LEFT), word(VIEW_TILE_TOP), &r[0], &r[1])) return;
    if (worldwin_map_to_world(ww, word(VIEW_TILE_LEFT) + word(VIEW_COLS_B) + word(VIEW_COLS_A),
                              word(VIEW_TILE_TOP) + word(VIEW_ROWS_B) + word(VIEW_ROWS_A), &r[2], &r[3]))
        return;
    view_box(ww, r, BOX_COLOR);
}

// 0x4c47f0 (nothing calls it): the view box's twin: drawn only while the word 0x239d0 is set (init clears it), from the
// main map's words read through its pointer (0x7d3c40) whatever its pixel scroll, in colour 0xfb.
void UI_THIS worldwin_draw_view_box_2(struct game_worldwin *ww) {
    if (!ww->unused_d0) return;
    uint8_t *main = *(uint8_t **)game_at(MAIN_MAPWIN);
    int32_t r[4];
    int32_t *m = (int32_t *)main;
    if (worldwin_map_to_world(ww, m[0x1dda4 / 4], m[0x1dda8 / 4], &r[0], &r[1])) return;
    if (worldwin_map_to_world(ww, m[0x1ddd4 / 4] + m[0x1ddcc / 4] + m[0x1dda4 / 4], m[0x1ddd8 / 4] + m[0x1ddd0 / 4] + m[0x1dda8 / 4],
                              &r[2], &r[3]))
        return;
    view_box(ww, r, 0xfb);
}

// 0x4c4230 (nothing calls it): a redraw of the terrain alone, kept from re-entering by the word 0x90d93c: the planet's
// size worked out and the MapWin set to the whole map, zoomed out; with `resize` the view window and both Buffers sized
// to the picture and the window cleared, else the window's picture copied into the terrain Buffer first; then the
// terrain drawn and the terrain Buffer copied back over it (so without `resize` the window ends as it was).
void UI_THIS worldwin_redraw_terrain(struct game_worldwin *ww, int resize) {
    int32_t *busy = word_at(REDRAW_BUSY);
    if (*busy) return;
    *busy = 1;
    int unit = worldwin_square_unit(word(LIFT_SCALE), word(LIFT_SCALE_DIV));
    worldwin_planet_size(word(MAP_W), word(MAP_H), unit, &ww->planet_w, &ww->planet_h);
    *mw_word(ww, MW_CENTER_X) = word(MAP_W) / 2;
    *mw_word(ww, MW_ZOOM) = MW_ZOOM_PLANET;
    *mw_word(ww, MW_CENTER_Y) = word(MAP_H) / 2;
    *mw_word(ww, MW_FLAGS) = MW_FLAGS_TERRAIN;
    uint8_t *mw = ww->map;
    struct game_win *view = mw_win(mw);
    struct game_buffer *view_buf = win_buf(view);
    if (resize) {
        ((void (*)(void))game_at(SET_DIRTY))();
        UI_VCALL(win_size_fn, view, VT_RESIZE, ww->planet_w, ww->planet_h, 1);
        buffer_resize(&ww->terrain, ww->planet_w, ww->planet_h);
        buffer_resize(&ww->with_bases, ww->planet_w, ww->planet_h);
        graphic_win_fill(view, 0);
    } else {
        buffer_copy_full(&ww->terrain, view_buf, 0, 0, 0, 0, ww->planet_w, ww->planet_h);
    }
    *mw_word(ww, MW_FLAGS) = MW_FLAGS_TERRAIN;
    ((mw_int_fn)game_at(MAPWIN_DRAW_MAP))(mw, 0);
    buffer_copy_full(view_buf, &ww->terrain, 0, 0, 0, 0, ww->planet_w, ww->planet_h);
    ((void (*)(void))game_at(SET_DIRTY_QUIET))();
    *busy = 0;
}

// The window drawn: the planet's size worked out again if asked (the MapWin set to the whole map, zoomed out, and its
// window and both Buffers sized to the picture), the terrain drawn again or the kept one put back, the bases drawn over
// a copy, that put into the window (centred, or stretched over it when it is smaller), and the view box.
void UI_THIS worldwin_on_redraw(struct game_worldwin *ww) {
    int unit = worldwin_square_unit(word(LIFT_SCALE), word(LIFT_SCALE_DIV));
    uint8_t *mw = ww->map;
    struct game_win *view = mw_win(mw);
    struct game_buffer *view_buf = win_buf(view);
    if (ww->draw_flags & WW_RESIZE) {
        ww->draw_flags |= WW_TERRAIN;
        worldwin_planet_size(word(MAP_W), word(MAP_H), unit, &ww->planet_w, &ww->planet_h);
        *mw_word(ww, MW_PIXEL_LEFT) = 0;
        *mw_word(ww, MW_PIXEL_TOP) = 0;
        *mw_word(ww, MW_CENTER_X) = word(MAP_W) / 2;
        *mw_word(ww, MW_ZOOM) = MW_ZOOM_PLANET;
        *mw_word(ww, MW_CENTER_Y) = word(MAP_H) / 2;
        *mw_word(ww, MW_FLAGS) = MW_FLAGS_TERRAIN;
        UI_VCALL(win_size_fn, view, VT_RESIZE, ww->planet_w, ww->planet_h, 1);
        buffer_init(&ww->terrain, ww->planet_w, ww->planet_h, 0, NULL);
        buffer_sync_to_palette(&ww->terrain, *game_palette_copy);
        buffer_init(&ww->with_bases, ww->planet_w, ww->planet_h, 0, NULL);
        buffer_sync_to_palette(&ww->with_bases, *game_palette_copy);
    }
    if (ww->draw_flags & (WW_BASES | WW_TERRAIN)) {
        if (ww->draw_flags & WW_TERRAIN) {
            ((void (*)(void))game_at(SET_DIRTY))();
            graphic_win_fill(view, 0);
        } else {
            buffer_copy_full(&ww->terrain, view_buf, 0, 0, 0, 0, ww->planet_w, ww->planet_h);
        }
        *mw_word(ww, MW_FLAGS) = MW_FLAGS_TERRAIN;
        ((mw_int_fn)game_at(MAPWIN_DRAW_MAP))(mw, 0);
        buffer_copy_full(view_buf, &ww->terrain, 0, 0, 0, 0, ww->planet_w, ww->planet_h);
        ((void (*)(void))game_at(SET_DIRTY_QUIET))();
    }
    if (ww->draw_flags & (WW_BASES_2 | WW_TERRAIN)) {
        buffer_copy_full(&ww->terrain, view_buf, 0, 0, 0, 0, ww->planet_w, ww->planet_h);
        *mw_word(ww, MW_FLAGS) = MW_FLAGS_BASES;
        ((mw_fn)game_at(MAPWIN_GEN_BASES_ONLY))(mw);
        buffer_copy_full(view_buf, &ww->with_bases, 0, 0, 0, 0, ww->planet_w, ww->planet_h);
    }
    if (ww->buf.width >= ww->planet_w && -ww->buf.neg_height >= ww->planet_h) {
        worldwin_center(ww->buf.width, -ww->buf.neg_height, ww->planet_w, ww->planet_h, &ww->off_x, &ww->off_y);
        buffer_copy_full(&ww->with_bases, &ww->buf, 0, 0, ww->off_x, ww->off_y, view_buf->width, -view_buf->neg_height);
    } else {
        // (the original sets stretching mode 0, which Windows refuses, on the window's DC)
        ((stretch_mode_fn) * (void **)game_at(IMPORT_SET_STRETCH_BLT_MODE))(buffer_get_hdc(&ww->buf), 0);
        buffer_release_hdc(&ww->buf, 1);
        buffer_copy_3(&ww->with_bases, &ww->buf, 0, 0, ww->planet_w, ww->planet_h, 0, 0, ww->buf.width, -ww->buf.neg_height);
        ww->off_x = 0;
        ww->off_y = 0;
    }
    worldwin_draw_view_box(ww);
    ww->draw_flags = 0;
}

// Drawn again and put on screen (the arguments, a square, are not used): after the main map was centred (follow, from
// set_center), and from the map's menu (redraw_update).
void UI_THIS worldwin_follow(struct game_worldwin *ww, int x, int y) {
    (void)x, (void)y;
    UI_VCALL(win_fn, ww, VT_REDRAW);
    graphic_win_soft_update_2(&ww->win);
}

void UI_THIS worldwin_redraw_update(struct game_worldwin *ww, int x, int y) {
    (void)x, (void)y;
    UI_VCALL(win_fn, ww, VT_REDRAW);
    graphic_win_soft_update_2(&ww->win);
}

// ---- The mouse ------------------------------------------------------------------------------------------------

// The right click's menu: the spare map window back (with the main map's centre), and when the mouse is on the planet
// "go to" (the main map centred there) and "redraw"; then help.
static void UI_THIS worldwin_right_menu(struct game_worldwin *ww, int px, int py) {
    struct game_pulldown menu;
    pulldown_ctor(&menu);
    int32_t x = 0, y = 0;  // (left as they were when the mouse is off the planet; then only `on_planet` reads them)
    int on_planet = !worldwin_pixel_to_square(ww, px, py, &x, &y);
    if (y < 0 || y >= word(MAP_H) || x < 0 || x >= word(MAP_W)) on_planet = 0;
    int32_t sx = px, sy = py;
    win_client_to_screen_2(&ww->win, &sx, &sy);
    pulldown_init(&menu.win, 0);
    game_pulldown_add_item(&menu, MENU_ID_MAP, label(LABEL_MAP));
    pulldown_add_separator(&menu, MENU_SEPARATOR);
    if (on_planet) {
        game_pulldown_add_item(&menu, MENU_ID_GOTO, label(LABEL_GOTO));
        game_pulldown_add_item(&menu, MENU_ID_REDRAW, label(LABEL_REDRAW));
    }
    pulldown_add_separator(&menu, MENU_SEPARATOR);
    game_pulldown_add_item(&menu, MENU_ID_HELP, label(LABEL_HELP));
    game_pulldown_show(&menu, sx, sy, game_at(POPUP_CALLBACK));
    if (!(word(GAME_FLAGS) & 0x800)) {
        int selected = pulldown_get_selected(&menu);
        int id = selected < 0x40 ? ((int32_t *)&menu)[(0xa20 + selected * 0x14) / 4] : -1;
        switch (id) {
        case MENU_ID_GOTO:
            set_center(map_win(0), x, y);
            break;
        case MENU_ID_REDRAW:
            UI_VCALL(win_fn, ww, VT_REDRAW);
            graphic_win_soft_update_2(&ww->win);
            break;
        case MENU_ID_MAP:
            set_center(map_win(1), *(int32_t *)(map_win(0) + MW_CENTER_X), *(int32_t *)(map_win(0) + MW_CENTER_Y));
            ww->map_shown = 1;
            show_map(ww);
            button_group_set(game_at(BUTTON_GROUP), ID_MAP, 1);
            break;
        case MENU_ID_HELP:
            game_open_help();
            break;
        default:
            break;
        }
    }
    pulldown_dtor(&menu);
}

// A click at a pixel of the window: the right button opens the menu; the left centres the main map on the square
// there, or, with Shift held (or `shift` set), shows the spare map window again centred where the main map is (the
// square clicked is not used).
void UI_THIS worldwin_click(struct game_worldwin *ww, int px, int py, int right, int shift) {
    *word_at(CLICK_WORD) = 0;
    if (right) {
        worldwin_right_menu(ww, px, py);
        return;
    }
    if ((game_get_async_key_state(0x10) >> 8) & 0xff) shift = 1;  // VK_SHIFT
    int32_t x = 0, y = 0;
    if (worldwin_pixel_to_square(ww, px, py, &x, &y)) return;
    if (y < 0 || y >= word(MAP_H) || x < 0 || x >= word(MAP_W)) return;
    if (!shift) {
        set_center(map_win(0), x, y);
        return;
    }
    set_center(map_win(1), *(int32_t *)(map_win(0) + MW_CENTER_X), *(int32_t *)(map_win(0) + MW_CENTER_Y));
    ww->map_shown = 1;
    show_map(ww);
}

void UI_THIS worldwin_on_left_click(struct game_worldwin *ww, int px, int py) { worldwin_click(ww, px, py, 0, 0); }
void UI_THIS worldwin_on_right_click(struct game_worldwin *ww, int px, int py) { worldwin_click(ww, px, py, 1, 0); }

// ---- Code nothing calls ---------------------------------------------------------------------------------------
//
// Four functions no code, vtable or table refers to, checked by uilife2.c's sweep against spies (so they call what
// they call by its game address, where the spies sit). They ignore `this` and work on the global object.

// 0x4c38e0: show_map without the mode word (close's body): the button pair set to the map's, the spare map window
// shown, the world map hidden.
void UI_THIS worldwin_show_map_2(struct game_worldwin *ww) {
    (void)ww;
    ((void(UI_THIS *)(void *, int, int))game_at(0x62b870))(game_at(BUTTON_GROUP), ID_MAP, 0);
    UI_VCALL(win_show_fn, mw_win(map_win(1)), VT_SHOW, 0);
    ((win_fn)game_at(0x5edcd0))(game_at(WORLDWIN_BASE));
}

// 0x4c3910: show_world without the mode word (open's body).
void UI_THIS worldwin_show_world_2(struct game_worldwin *ww) {
    (void)ww;
    ((void(UI_THIS *)(void *, int, int))game_at(0x62b870))(game_at(BUTTON_GROUP), ID_WORLD, 0);
    UI_VCALL(win_fn, mw_win(map_win(1)), VT_HIDE);
    ((win_show_fn)game_at(0x5ed9d0))(game_at(WORLDWIN_BASE), 0);
}

// 0x4c3a70: the window's rectangle taken from the video rectangle and the flag set (init's first step, inlined there).
// The words are copied in the original's order: left, top, bottom, right.
void worldwin_video_rect(void) {
    int32_t *from = word_at(VIDEO_RECT), *to = word_at(WIN_RECT);
    to[0] = from[0], to[1] = from[1], to[3] = from[3], to[2] = from[2];
    *word_at(VIDEO_FLAGS) |= 8;
}

// 0x4c4610: redraw_update's twin: drawn again (the vtable's redraw) and put on screen.
void UI_THIS worldwin_redraw_update_2(struct game_worldwin *ww, int x, int y) {
    (void)x, (void)y;
    UI_VCALL(win_fn, ww, VT_REDRAW);
    ((win_fn)game_at(0x5d5890))(ww);
}

// ---- Life cycle -----------------------------------------------------------------------------------------------

// Set up by desktop_init: the window's rectangle taken from the video rectangle the first time, the state cleared, the
// MapWin cleared (when `clear`) and set up, the window made inside the MainInterface, and shown.
void UI_THIS worldwin_init(struct game_worldwin *ww, int clear) {
    if (!(*(uint8_t *)game_at(VIDEO_FLAGS) & 8)) {
        int32_t *from = word_at(VIDEO_RECT), *to = word_at(WIN_RECT);
        to[0] = from[0], to[1] = from[1], to[3] = from[3], to[2] = from[2];
        *word_at(VIDEO_FLAGS) |= 8;
    }
    *word_at(INIT_DONE) = 1;
    ww->draw_flags = 0;
    ww->unused_c0 = 0;
    ww->map_shown = 0;
    ww->unused_d0 = 0;
    *mw_word(ww, MW_TOGGLE_B) = 1;
    if (clear) ((mw_int_fn)game_at(MAPWIN_CLEAR))(ww->map, 1);
    ((void(UI_THIS *)(void *, int, int))game_at(MAPWIN_INIT_2))(ww->map, 1, 0);
    ww->draw_flags = WW_RESIZE;
    ((win_init_2_fn)game_at(GRAPHIC_WIN_INIT_2))(ww, game_at(WIN_RECT), 0, 0x20, game_at(MAIN_INTERFACE), 0, 0);
    UI_VCALL(win_show_fn, ww, VT_SHOW, 0);
}

void *UI_THIS worldwin_ctor(struct game_worldwin *ww) {
    graphic_win_ctor(&ww->win);
    buffer_ctor(&ww->with_bases);
    buffer_ctor(&ww->terrain);
    ((mw_int_fn)game_at(MAPWIN_CTOR))(ww->map, 1);
    ww->win.vtable = game_at(VTABLE_WIN);
    ww->buf.vtable = game_at(VTABLE_BUF);
    return ww;
}

// ---- Hooks ----------------------------------------------------------------------------------------------------

static const struct hook worldwin_hooks[] = {
    UI_HOOK(0x4c3950, worldwin_close, 0xc7, 0x81, 0xcc, 0x39, 0x02, 0x00, 0x01, 0x00, 0x00, 0x00),  // mov [ecx+0x239cc], 1
    UI_HOOK(0x4c3990, worldwin_open, 0xc7, 0x81, 0xcc, 0x39, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00),   // mov [ecx+0x239cc], 0
    UI_HOOK(0x4c39d0, worldwin_show_all, 0x8b, 0x81, 0xcc, 0x39, 0x02, 0x00),                       // mov eax, [ecx+0x239cc]
    UI_HOOK(0x4c3a40, worldwin_hide_all, 0x6a, 0x00, 0x6a, 0xff, 0xb9, 0x2c, 0xd1, 0x7c, 0x00),     // push 0; push -1; mov ecx, group
    UI_HOOK(0x4c3ab0, worldwin_right_menu, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x8b, 0x9e, 0x65, 0x00),  // push -1; push handler
    UI_HOOK(0x4c3d40, worldwin_click, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x10, 0x56),
    UI_HOOK(0x4c3e50, worldwin_on_left_click, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c, 0x8b, 0x55, 0x08),
    UI_HOOK(0x4c3e70, worldwin_on_right_click, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c, 0x8b, 0x55, 0x08),
    UI_HOOK(0x4c3ea0, worldwin_follow, 0x56, 0x8b, 0xf1, 0x8b, 0x06, 0xff, 0x50, 0x30),  // push esi; mov esi, ecx; mov eax, [esi]; call [eax+0x30]
    UI_HOOK(0x4c3ec0, worldwin_on_redraw, 0xa1, 0x6c, 0x1e, 0x69, 0x00),                 // mov eax, [0x691e6c]
    UI_HOOK(0x4c43f0, worldwin_pixel_to_square, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x99, 0xc4, 0x39, 0x02, 0x00),
    UI_HOOK(0x4c44e0, worldwin_map_to_world, 0x55, 0x8b, 0xec, 0xa0, 0x8c, 0x98, 0x94, 0x00),
    UI_HOOK(0x4c45f0, worldwin_redraw_update, 0x56, 0x8b, 0xf1, 0x8b, 0x06, 0xff, 0x50, 0x30),
    UI_HOOK(0x4c47f0, worldwin_draw_view_box_2, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x1c),  // push ebp; mov ebp, esp; sub esp, 0x1c
    UI_HOOK(0x4c4230, worldwin_redraw_terrain, 0x55, 0x8b, 0xec, 0xa1, 0x3c, 0xd9, 0x90, 0x00),  // ...; mov eax, [0x90d93c]
    UI_HOOK(0x4c4630, worldwin_draw_view_box, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x1c, 0xa1, 0x7c, 0x34, 0x93, 0x00),
    UI_HOOK(0x4c49a0, worldwin_init, 0x55, 0x8b, 0xec, 0xa0, 0xd8, 0x9e, 0x93, 0x00),
    UI_HOOK(0x4c4bf0, worldwin_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x74, 0x9e, 0x65, 0x00),
};

struct hook_module worldwin_module = {"worldwin", worldwin_hooks, UI_HOOK_COUNT(worldwin_hooks), NULL, NULL, -1};
