// The main screen's Console, the game's map window of the main screen with the turn flow, the cursor, the unit orders and the
// menu bar (Thinker calls the class Console; the object is game_map_wins[0]). It is one global object (0x9156b0, 0x247a8 bytes)
// built by a static initializer: a MapWin (mapwin.c) with a GraphicWin, a Buffer, a Time, the main menu (an AlphaMenu: a Menu, a
// Buffer and four Sprites) and the fields of the turn flow added after it, and its own GraphicWin as a virtual base at 0x23d94. The
// functions the game calls by name get the object as `this`; the class's own virtual overrides get the GraphicWin base.
//
// The rest of the game reads the Console's fields all over (the player's faction at 0x23bd4 is read in more than a hundred
// functions; the selected unit, the selection mode, the cursor ring and the network words by many), and load_daemon saves the cursor
// ring: every word of state lives in the object, none in C statics.
//
// Rebuilt from the original as one class in phases (see "Rebuilding a screen" in CLAUDE.md and the survey's phase table):
// CHIRON_SKIP=console gives every function here back. The game functions it calls that Chiron has not rebuilt are called at
// their game addresses (the `call_*` wrappers below), which also keeps quiet.c's shadow-only hooks on them in front.
//
// STATUS. Hooked, each proven by a planted wrong value that changed a scene's snaps or state:
// - the constructor (0x50f460; the virtual base's displacement word off by 8: console_cursor.scene's state con_vb),
// - init (0x51d890; the main window's second height word one more: state desk),
// - close (0x51d7d0, reached first thing from init; 0x23bc8 set to -2: state con_word),
// - menu_daemon (0x51d720; the fourth pick dropped: console_cursor.scene's "zoom" snap, the map not zoomed),
// - pfncProcZoomKey (0x5150d0; zoom in by 4: console_map_menu.scene's zoom_in snap and the main map's state).
// Proven by console_orders.scene (unit mode: the scout clicked in the unit bar, letter orders as a key and its character; each
// plant, given with each, changed that scene's state or frames):
// - cursor_next (0x5109b0; the ring's y two more: the cursor snap), focus (0x5108a0; group_count 4: every snap from scout on),
//   update_data (0x514880; group_count 5), set_move (0x511520; the unit's state bit 0x10: the scout's state from the scout snap),
//   ready (0x510f50; group_count 3: the wait snap, the next unit made ready), ready_search (0x510ce0; 0x23d24 set to 3: no unit
//   is made ready, the turn's first unit is not shown and the scene goes no further), wait (0x4d04a0; state bit 4 as well as 2),
//   hold (0x4d24c0; three more turns: the hold snap's order_turns), sentry (0x4d2220; order_turns 5), go_home (0x4d7de0; the
//   next base as home), road_to (0x4d7be0; the message for land units at sea in place of the formers' one: the road snap's
//   frame), set_patrol (0x4d7ee0; two waypoints), cursor_on_2 (0x510490; the pick's range 7), selecting (0x5105c0; the cursor of
//   kind 1 in place of the patrol's 8: patrol-pick's map_cursor), selected (0x5107e0; the pick's kind left at 9: patrol-set).
// Written but NOT hooked (kept compiled in console_unhooked):
// - the MAP menu's toggles, survey, base labels, cursor ring and centre (toggle_flatten, toggle_grid, toggle_base_grid,
//   toggle_dest, toggle_patrol, survey, base_names, prev_cursor, next_cursor, center): console_map_menu.scene and
//   console_cursor.scene pick every one of these lines and the original's frames show each take effect, but no plant in these
//   functions changed anything: the menu's commands do the same work inline in menu_proc (the toggles have no caller at all;
//   veh_key's Shift+P also inlines the patrol toggle). They need a path that reaches them (keys through on_key_click) first.
// - unload (0x4d04e0; the scout has no cargo and no carrier ability, so the early return runs and nothing a snap
//   could see happens — a transport made by a scene's host step would carry units, but the order's own path needs the
//   carrier selected and its cargo woken, more machine than the order is worth),
// - cursor_on (0x510400; no caller in the game's code), cursor_off (0x510520; a second p does not reach it, the pick stays),
//   move_cursor (0x5148b0; reached only through a table, not by the arrow keys outside unit mode), set_view (0x511480),
//   set_cursor (0x5147e0), cursor_to (0x510c90), skip (0x4d0450; space cannot be sent as a character from a scene), explore
//   (0x4d8f40; reached by /, but the scout then wanders off and nothing after it in the scene can use it, so it is left out):
//   the others' plants changed nothing in console_orders.scene.
// - on_sys_close (slot 0x38): a scene's `close` ends the process in DefWindowProc, so nothing can see it.
// - set_*preferences, set_ai, survey2, menu_detail/simple, base_me, menu_update, 0x51d760, 0x515430, clear_group: not reached by
//   any scene yet (several have no static caller).
//
// Differences from OpenSMACX/Thinker: neither has these bodies; the field names are Thinker's where it has one (cOwner,
// InVehMode, VehID, the cursor ring), our own elsewhere.
#include "console.h"

#include <stddef.h>
#include <stdint.h>

#include "../engine/base.h"
#include "../engine/bufobj.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/move.h"
#include "../engine/score.h"
#include "../engine/sprite.h"
#include "../engine/strlist.h"
#include "../engine/tech.h"
#include "../engine/veh.h"
#include "../engine/win.h"
#include "ui.h"

// ---- Pure parts -------------------------------------------------------------------------------------------------

int console_ring_next(int slot) {
    int n = (slot + 1) % 32;
    return n;
}

int console_ring_prev(int slot) { return slot - 1 < 0 ? 31 : slot - 1; }

// The column difference the short way round the map, as the original takes it: |dx|, or the width less it when the map wraps
// and |dx| is more than the game's half width.
static int column_span(int dx, const struct console_map *m) {
    int a = dx < 0 ? -dx : dx;
    if (!m->flat && a > m->half) return m->width - a;
    return a;
}

int console_distance(int dx, int dy, const struct console_map *m) {
    int a = column_span(dx, m), b = dy < 0 ? -dy : dy;
    return (a + b) >> 1;
}

int console_base_rank(int dx, int dy, const struct console_map *m) {
    int a = column_span(dx, m), b = dy < 0 ? -dy : dy;
    if (a < 0) a = -a;
    int hi = a > b ? a : b, lo = a < b ? a : b;
    return hi - ((((a + b) >> 1) - lo + 1) >> 1);
}

int console_step(int x, int y, int dx, int dy, const struct console_map *m, int *nx, int *ny) {
    int cx = x + dx;
    if (!m->flat) {
        if (cx < 0) cx += m->width;
        else if (cx >= m->width) cx -= m->width;
    }
    int cy = y + dy;
    if (cy < 0 || cy >= m->height || cx < 0 || cx >= m->width) return 0;
    *nx = cx, *ny = cy;
    return 1;
}

uint32_t console_ai_bits(const int32_t words[4]) {
    uint32_t v = 0;
    for (int i = 0; i < 4; i++)
        if (words[i]) v |= 1u << i;
    return v;
}

// ---- The object -------------------------------------------------------------------------------------------------

enum { CONSOLE_BASE = 0x9156b0, CONSOLE_WIN = 0x23d94, RING = 32 };

// The main menu (an AlphaMenu): a Menu with a Buffer and four Sprites after it.
struct game_alpha_menu {
    struct game_menu menu;            // 0x0 (its own tables 0x66ed88 and 0x66ed80)
    struct game_buffer buf;           // 0xb64
    struct game_sprite sprite;        // 0x10ec
    struct game_sprite sprites[3];    // 0x1118
};
_Static_assert(sizeof(struct game_alpha_menu) == 0x119c, "layout of the game's AlphaMenu");

struct game_console {
    uint8_t map[0x21a68];             // 0x0: the MapWin part (mapwin.c); its first word points to the table of virtual bases
    struct game_win view_win;         // 0x21a68: a GraphicWin over the map window's client area (StatusWin and others draw in it)
    struct game_buffer view_buf;      // 0x21eac
    GAME_PAD(0x22434, 0x2247c);
    struct game_buffer canvas;        // 0x2247c
    struct game_time timer;           // 0x22a04
    struct game_alpha_menu main_menu; // 0x22a2c: the menu bar
    int32_t word_23bc8;               // 0x23bc8: -1 from the constructor and close
    int32_t screen_w, screen_h;       // 0x23bcc: the screen's size, the menu bar's height taken off the height
    int32_t player;                   // 0x23bd4: the human player's faction (cOwner)
    int32_t veh_mode;                 // 0x23bd8: a unit is selected for orders (InVehMode)
    int32_t veh;                      // 0x23bdc: the selected unit (VehID)
    int32_t ready_veh;                // 0x23be0: -1 from init (control_game, veh_kill)
    int32_t turn_state;               // 0x23be4 (load_daemon, the network turn)
    int32_t word_23be8;               // 0x23be8 (load_daemon, the network turn)
    int32_t word_23bec;               // 0x23bec: 0 from init (BaseWin_garrison_click)
    int32_t word_23bf0;               // 0x23bf0 (action_airdrop, order_veh)
    int32_t moved;                    // 0x23bf4: set_move has run
    int32_t view_a, view_b;           // 0x23bf8: the map view's two "redraw the cursor" words (set_view sets both)
    int32_t survey;                   // 0x23c00: the survey mode, 0 to 3 (the map drawn without some layers)
    int32_t word_23c04;               // 0x23c04
    int32_t ring_index, ring_last;    // 0x23c08: the cursor ring: where the cursor is and the newest slot
    int32_t ring_x[RING], ring_y[RING];  // 0x23c10
    int32_t cursor_type;              // 0x23d10: the mouse cursor for a pick on the map (0 none, 1 a plain look)
    int32_t cursor_range;             // 0x23d14: how far from the unit a pick may go, or -1
    int32_t word_23d18;               // 0x23d18
    int32_t group_count;              // 0x23d1c: the units of the group move (clear_group)
    int32_t word_23d20, word_23d24;   // 0x23d20 (MessageWin, game_data)
    struct game_sprite sprite_a;      // 0x23d28: the frame's two pictures (the nonclient handlers)
    struct game_sprite sprite_b;      // 0x23d54
    int32_t frame[4];                 // 0x23d80: desktop_init's four frame words
    int32_t vb_shift;                 // 0x23d90: the virtual base's displacement word (0)
    struct game_win win;              // 0x23d94: the GraphicWin virtual base
    struct game_buffer buf;           // 0x241d8
    GAME_PAD(0x24760, 0x247a8);
};
GAME_AT(struct game_console, view_win, 0x21a68);
GAME_AT(struct game_console, view_buf, 0x21eac);
GAME_AT(struct game_console, canvas, 0x2247c);
GAME_AT(struct game_console, timer, 0x22a04);
GAME_AT(struct game_console, main_menu, 0x22a2c);
GAME_AT(struct game_console, word_23bc8, 0x23bc8);
GAME_AT(struct game_console, player, 0x23bd4);
GAME_AT(struct game_console, veh_mode, 0x23bd8);
GAME_AT(struct game_console, veh, 0x23bdc);
GAME_AT(struct game_console, ready_veh, 0x23be0);
GAME_AT(struct game_console, moved, 0x23bf4);
GAME_AT(struct game_console, view_a, 0x23bf8);
GAME_AT(struct game_console, survey, 0x23c00);
GAME_AT(struct game_console, ring_index, 0x23c08);
GAME_AT(struct game_console, ring_x, 0x23c10);
GAME_AT(struct game_console, ring_y, 0x23c90);
GAME_AT(struct game_console, cursor_type, 0x23d10);
GAME_AT(struct game_console, group_count, 0x23d1c);
GAME_AT(struct game_console, sprite_a, 0x23d28);
GAME_AT(struct game_console, sprite_b, 0x23d54);
GAME_AT(struct game_console, frame, 0x23d80);
GAME_AT(struct game_console, vb_shift, 0x23d90);
GAME_AT(struct game_console, win, CONSOLE_WIN);
_Static_assert(sizeof(struct game_console) == 0x247a8, "layout of the game's Console");

// The tables the constructor sets: the table of virtual bases, the GraphicWin's and its Buffer's, the main menu's.
enum { VBTABLE = 0x66ef04, VTABLE_WIN = 0x66ec18, VTABLE_BUF = 0x66ec10, VTABLE_MENU = 0x66ed88, VTABLE_MENU_BUF = 0x66ed80 };

// ---- Game words and functions it uses (by address) ----------------------------------------------------------------

enum {
    MAP_WINS = 0x7d3c3c,       // the eight map windows (the Console first)
    MAPWIN_ON = 0x1dd74,       // a map window's words (mapwin.c)
    MAPWIN_FLAGS = 0x1dd70,
    MAPWIN_ZOOM = 0x1dd98,
    MAPWIN_CENTER_X = 0x1dd9c,
    MAPWIN_CENTER_Y = 0x1dda0,
    MAPWIN_CURSOR = 0x1ef4c,   // the mouse cursor a map window has set, and its shape
    MAPWIN_CURSOR_SHAPE = 0x1ef50,
    SCREEN_W = 0x9b7b1c, SCREEN_H = 0x9b7b20, MENU_H = 0x7af59c,
    DESKTOP_RECT = 0x939ee8,   // the main window's rectangle (left, top, right, bottom), and the words beside it
    DESKTOP_W = 0x939e5c, DESKTOP_H = 0x939e58, DESKTOP_H2 = 0x939ef4, DESKTOP_FLAGS = 0x939ed8,
    QUITTING = 0x9b2068,       // set by on_sys_close
    MAIN_WIN = 0x9b8dd0,       // the main window (the Console's GraphicWin)
    GAME_STRINGS = 0x9b90d8, GAME_LABELS = 0x9b90f8,
    VEH_TOTAL = 0x9a64c8,
    GAME_PREFS = 0x9a6494, GAME_MORE_PREFS = 0x9a6490, PREFS_COPY = 0x94b468, MORE_PREFS_COPY = 0x94b464,
    PREFWIN = 0x8578d8,
};
static int32_t *word_at(uint32_t addr) { return (int32_t *)game_at(addr); }
static uint8_t *map_win(int i) { return ((uint8_t **)game_at(MAP_WINS))[i]; }
static int32_t *mw_word(uint8_t *mw, uint32_t off) { return (int32_t *)(mw + off); }

typedef void(UI_THIS *menu_proc_fn)(struct game_console *c, int id);
typedef void(UI_THIS *menu_update_fn)(struct game_menu *m, int veh);
typedef int(UI_THIS *alpha_menu_init_fn)(struct game_alpha_menu *m);
typedef void(UI_CDECL *void_fn)(void);

static void call_menu_proc(struct game_console *c, int id) { ((menu_proc_fn)game_at(0x51bc70))(c, id); }
// pfncMainMenuUpdateVisible (0x460dd0): the menu bar's items shown and enabled for the selected unit.
static void call_menu_update(struct game_console *c, int veh) { ((menu_update_fn)game_at(0x460dd0))(&c->main_menu.menu, veh); }

// ---- Life cycle -------------------------------------------------------------------------------------------------

static void console_clear_fields(struct game_console *c);

// The constructor (`most_derived` set for the global object, whose virtual base it builds first): the GraphicWin base, the MapWin
// part, the class's GraphicWin, Buffer, Time and main menu (whose own tables it sets), the two Sprites, this class's tables on the
// GraphicWin and its Buffer, the displacement word, and the fields of the turn flow cleared.
static void *UI_THIS console_ctor(struct game_console *c, int most_derived) {
    if (most_derived) {
        *(uint32_t *)c->map = game_va(VBTABLE);
        graphic_win_ctor(&c->win);
    }
    game_basewin_render_ctor(c, 0);
    graphic_win_ctor(&c->view_win);
    buffer_ctor(&c->canvas);
    time_ctor(&c->timer);
    struct game_alpha_menu *m = &c->main_menu;
    menu_ctor(&m->menu);
    buffer_ctor(&m->buf);
    sprite_ctor(&m->sprite);
    for (int i = 0; i < 3; i++) sprite_ctor(&m->sprites[i]);
    *(uint32_t *)&m->menu = game_va(VTABLE_MENU);
    *(uint32_t *)((uint8_t *)&m->menu + 0x444) = game_va(VTABLE_MENU_BUF);
    sprite_ctor(&c->sprite_a);
    sprite_ctor(&c->sprite_b);
    int32_t vb = ((int32_t *)*(uint32_t **)c)[1];
    *(uint32_t *)((uint8_t *)c + vb) = game_va(VTABLE_WIN);
    *(uint32_t *)((uint8_t *)c + vb + 0x444) = game_va(VTABLE_BUF);
    *(int32_t *)((uint8_t *)c + vb - 4) = vb - CONSOLE_WIN;
    console_clear_fields(c);
    return c;
}

// What the constructor and close clear: 0x23bc8 to -1, the selection, the network words, the survey, the cursor ring (each slot
// cleared at the ring's current index, as the original's loop does: with the index just set to 0, slot 0 thirty-two times),
// the pick cursor, and desktop_init's four frame words.
static void console_clear_fields(struct game_console *c) {
    c->word_23bc8 = -1;
    c->veh_mode = 0;
    c->turn_state = 0;
    c->word_23be8 = 0;
    c->word_23bf0 = 0;
    c->moved = 0;
    c->survey = 0;
    c->word_23c04 = 0;
    c->view_b = 0;
    c->view_a = 0;
    c->ring_index = 0;
    for (int i = 0; i < RING; i++) {
        c->ring_x[c->ring_index] = 0;
        c->ring_y[c->ring_index] = 0;
    }
    c->cursor_type = 0;
    c->word_23d18 = 0;
    c->frame[2] = 0;
    c->frame[0] = 0;
    c->frame[3] = 0;
    c->frame[1] = 0;
}

// The main window's rectangle and size from the screen's (the menu bar's height taken off), and the "set" bit of its flags.
static void console_desktop_rect(struct game_console *c) {
    int32_t w = *word_at(SCREEN_W);
    c->screen_w = w;
    int32_t h = *word_at(SCREEN_H) - *word_at(MENU_H);
    *word_at(DESKTOP_W) = w;
    c->screen_h = h;
    *word_at(DESKTOP_H) = h;
    *word_at(DESKTOP_H2) = h;
    word_at(DESKTOP_RECT)[0] = 0;
    word_at(DESKTOP_RECT)[1] = 0;
    word_at(DESKTOP_RECT)[2] = *word_at(DESKTOP_W);
    *word_at(DESKTOP_FLAGS) |= 1;
}

// 0x51d760 (no static caller): the main window's rectangle set again from the screen's.
static void UI_THIS console_reset_rect(struct game_console *c) { console_desktop_rect(c); }

// close (0x51d7d0, from system_close): the fields cleared as the constructor clears them, the class's Buffer and Time closed, the
// main menu's window closed, and the MapWin part cleared.
static void UI_THIS console_close(struct game_console *c) {
    console_clear_fields(c);
    buffer_close(&c->canvas);
    time_close(&c->timer);
    graphic_win_close(&c->main_menu.menu.win);
    game_map_win_clear_all(c, 0);
}

// init (0x51d890, from system_init; its argument is not used): closed first, the ready unit to -1, the main window's rectangle
// set from the screen's unless it is already, the window made with its title (label 28) and the main menu as its owner, the
// map's GraphicWin made over its client area, the default focus, the main menu built with menu_daemon as its callback, the map
// cursors loaded (0x454fc0), and the window kept as the game's main window.
static void UI_THIS console_init(struct game_console *c, int arg) {
    (void)arg;
    console_close(c);
    c->ready_veh = -1;
    c->word_23bec = 0;
    if (!(*word_at(DESKTOP_FLAGS) & 1)) console_desktop_rect(c);
    const char *title = game_label(28);
    int32_t *r = word_at(DESKTOP_RECT);
    graphic_win_init(&c->win, r[0], r[1], r[2] - r[0], r[3] - r[1], title, 0x2400000, NULL, &c->main_menu.menu.win, NULL);
    graphic_win_init(&c->view_win, 0, 0, c->buf.width, -c->buf.neg_height, NULL, 0x1000022, &c->win, NULL, NULL);
    win_set_def_focus(&c->win);
    ((alpha_menu_init_fn)game_at(0x45fb20))(&c->main_menu);
    menu_set_menu_proc(&c->main_menu.menu, (void(__attribute__((cdecl)) *)(int))game_at(0x51d720));
    ((void_fn)game_at(0x454fc0))();
    *(struct game_win **)game_at(MAIN_WIN) = &c->win;
}

// The main menu's callback (0x51d720, cdecl): the command to menu_proc on the Console.
static void UI_CDECL console_menu_daemon(int id) { call_menu_proc(game_at(CONSOLE_BASE), id); }

// menu_update (0x51d740, no static caller): the menu bar updated for the selected unit.
static void UI_THIS console_menu_update(struct game_console *c) { call_menu_update(c, c->veh); }

// on_sys_close (slot 0x38, `this` the GraphicWin base): the game told to quit.
static void UI_THIS console_on_sys_close(struct game_win *w) {
    (void)w;
    *word_at(QUITTING) = 1;
}

// clear_group (0x50f650, from assemble): the group move emptied and every unit's "in the group" bit (0x08000000) cleared.
static void UI_THIS console_clear_group(struct game_console *c) {
    c->group_count = 0;
    int n = *word_at(VEH_TOTAL);
    for (int i = 0; i < n; i++) game_vehs[i].state &= ~0x08000000u;
}

// ---- Map commands and toggles (the MAP menu and its keys) ------------------------------------------------------

enum {
    WORLD_WIN = 0x8e9f60,          // the world map window (the small map on the main screen's panel); its Buffer's size
    WORLD_W = 0x8ea424, WORLD_NEG_H = 0x8ea428,
    FACTION_FLAGS = 0x96c9e0, FACTION_SIZE = 0x20cc,  // a faction's flags word (0x200: sees the whole map)
    VIEW_FLAGS = 0x9a64c0,         // 0x80: everything visible (the editor's view)
    MAP_SQUARES = 0x94a30c,        // the map squares, 0x2c bytes each; byte 4 the factions that have seen it
    TUTWIN = 0x8c6e68,
    BASEWIN = 0x6a7628,
};

typedef void(UI_THIS *mw_int_fn)(uint8_t *mw, int a);
typedef void(UI_THIS *mw_center_fn)(uint8_t *mw, int x, int y, int flag);
typedef int(UI_THIS *pixel_to_square_fn)(void *w, int px, int py, int32_t *x, int32_t *y);
typedef void(UI_CDECL *int_fn)(int a);
typedef int(UI_CDECL *int_ret_fn)(int a);
typedef int(UI_CDECL *x_pop_fn)(const char *label, int a);
typedef void(UI_THIS *win_fn)(void *w);
typedef void(UI_THIS *prefwin_fn)(void *w, int page);

static uint8_t *console_map(void) { return map_win(0); }
// The Console itself, for the functions that use its address rather than `this`.
static struct game_console *console(void) { return game_at(CONSOLE_BASE); }
// The map cursor: the cursor ring's current place.
static int cursor_x(const struct game_console *c) { return c->ring_x[c->ring_index]; }
static int cursor_y(const struct game_console *c) { return c->ring_y[c->ring_index]; }
static void draw_map(uint8_t *mw) { ((mw_int_fn)game_at(0x46a550))(mw, 1); }
static void draw_map_all(void) { ((int_fn)game_at(0x46b190))(1); }
static void prefs_save(void) { ((int_fn)game_at(0x59e5d0))(0); }

// Whether the player's faction has seen the square (x, y), or sees the whole map, or everything is shown.
static int square_seen(int x, int y) {
    int f = console()->player;
    if (*word_at(FACTION_FLAGS + FACTION_SIZE * f) & 0x200) return 1;
    uint8_t *sq = *(uint8_t **)game_at(MAP_SQUARES) + (*word_at(0x68faf0) * y + (x >> 1)) * 0x2c;
    if (sq[4] & (1u << f)) return 1;
    return (*word_at(VIEW_FLAGS) & 0x80) != 0;
}

static int on_map(int x, int y) { return y >= 0 && y < *game_map_height && x >= 0 && x < *game_map_width; }

// The six preference pages (0x514ef0..0x514f40): the preferences window opened at a page.
static void open_prefs(int page) { ((prefwin_fn)game_at(0x48fa00))(game_at(PREFWIN), page); }
static void UI_CDECL console_set_preferences(void) { open_prefs(0); }
static void UI_CDECL console_set_adv_preferences(void) { open_prefs(1); }
static void UI_CDECL console_set_auto_preferences(void) { open_prefs(3); }
static void UI_CDECL console_set_base_preferences(void) { open_prefs(2); }
static void UI_CDECL console_set_av_preferences(void) { open_prefs(4); }
static void UI_CDECL console_set_map_preferences(void) { open_prefs(5); }

// pfncProcZoomKey (0x5150d0; its `this` is not used): a zoom command (0x203 in by 2 up to 16, 0x204 out by 2 down to -14, 0x205
// the standard 0, 0x206 the standard out -6, 0x207 all the way in 16, 0x208 all the way out -14) for map window `which`, or,
// when `which` is negative, for the window under the mouse: first the world map (whose square under the mouse, if the faction has
// seen it, becomes the main map's centre), else the first zoomed-out map window (its zoom below 0) with the mouse over a seen
// square, which becomes its centre. If neither, every map window that is on (the Console always) zooms. Each zoomed window is
// drawn again, then the world map.
static void UI_THIS console_proc_zoom_key(void *unused, int key, int which) {
    (void)unused;
    if (which < 0) {
        int32_t px, py, x, y;
        struct game_win *world = game_at(WORLD_WIN);
        win_get_mouse_pos(world, &px, &py);
        if (in_box(px, py, 0, 0, *word_at(WORLD_W), -*word_at(WORLD_NEG_H))
            && !((pixel_to_square_fn)game_at(0x4c43f0))(world, px, py, &x, &y) && on_map(x, y) && square_seen(x, y)) {
            *mw_word(console_map(), MAPWIN_CENTER_X) = x;
            *mw_word(console_map(), MAPWIN_CENTER_Y) = y;
            which = 0;
        } else {
            for (int i = 0; i < 8; i++) {
                uint8_t *mw = map_win(i);
                if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
                if (*mw_word(mw, MAPWIN_ZOOM) >= 0) continue;
                uint8_t *w = mw + ((int32_t *)*(uint32_t **)mw)[1];
                win_get_mouse_pos((struct game_win *)w, &px, &py);
                if (!in_box(px, py, 0, 0, *(int32_t *)(w + 0x4c4), -*(int32_t *)(w + 0x4c8))) continue;
                if (((pixel_to_square_fn)game_at(0x463040))(mw, px, py, &x, &y) || !on_map(x, y)) continue;
                if (!square_seen(x, y)) continue;
                *mw_word(map_win(i), MAPWIN_CENTER_X) = x;
                *mw_word(map_win(i), MAPWIN_CENTER_Y) = y;
                which = i;
                break;
            }
        }
    }
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if (which >= 0 && i != which) continue;
        int32_t *zoom = mw_word(mw, MAPWIN_ZOOM);
        switch (key) {
        case 0x203: if (*zoom < 16) *zoom += 2; break;
        case 0x204: if (*zoom > -14) *zoom -= 2; break;
        case 0x205: *zoom = 0; break;
        case 0x206: *zoom = -6; break;
        case 0x207: *zoom = 16; break;
        case 0x208: *zoom = -14; break;
        }
        draw_map(map_win(i));
    }
    ((win_fn)game_at(0x5d5a70))(game_at(WORLD_WIN));
}

// center (0x515400, "Center screen", C): the main map centred on the map cursor (the Console's by its address).
static void UI_CDECL console_center(void) {
    struct game_console *c = console();
    ((mw_center_fn)game_at(0x46b1f0))(console_map(), cursor_x(c), cursor_y(c), 1);
}

// 0x515430 (no static caller): the desktop laid out again (its rectangle's "set" bit cleared, desktop_init).
static void UI_CDECL console_desktop_again(void) {
    *word_at(DESKTOP_FLAGS) = 0;
    ((int_fn)game_at(0x58ee60))(1);
}

// The main map drawn once with the drawing flags `flags`, its own flags put back after.
static void draw_with_flags(uint32_t flags) {
    int32_t *f = mw_word(console_map(), MAPWIN_FLAGS);
    int32_t keep = *f;
    *f = (int32_t)flags;
    draw_map(console_map());
    *mw_word(console_map(), MAPWIN_FLAGS) = keep;
}

// survey (0x515450, "Terrain Survey", T): the survey mode one on, 0 to 1 to 2 to 3 to 0; the main map is drawn with the mode's
// flags (1: 0x623, 2: 0x603, 3: 0x402), or, back at 0, with its own.
static void UI_THIS console_survey(struct game_console *c) {
    switch (c->survey) {
    case 1: c->survey = 2; draw_with_flags(0x603); break;
    case 2: c->survey = 3; draw_with_flags(0x402); break;
    case 0: c->survey = 1; draw_with_flags(0x623); break;
    default: c->survey = 0; draw_map(console_map()); break;
    }
}

// survey2 (0x515530): the survey mode switched between 0 and 1; turning it on draws the main map with its own flags less 0x800
// and with 0x1000, then the tutorial's note on the survey at the cursor, if it is due.
static void UI_THIS console_survey2(struct game_console *c) {
    if (c->survey) {
        c->survey = 0;
        draw_map(console_map());
        return;
    }
    c->survey = 1;
    int32_t *f = mw_word(console_map(), MAPWIN_FLAGS);
    int32_t keep = *f;
    *f = keep & ~0x800;
    *mw_word(console_map(), MAPWIN_FLAGS) |= 0x1000;
    draw_map(console_map());
    *mw_word(console_map(), MAPWIN_FLAGS) = keep;
    *mw_word(console_map(), MAPWIN_FLAGS) &= ~0x1000;
    if (((int_ret_fn)game_at(0x4ba5f0))(0x400)) {
        game_tut_map(game_at(TUTWIN), (char *)game_at(0x68a8e0), cursor_x(console()), cursor_y(console()), -1, NULL, 0, -1, -1);
    }
}

// base_names (0x515600, "Hide/Show Names & Production", Ctrl+N): the base labels' two bits (0x2000 names, 0x1000 production)
// stepped none to names to both to none, kept in the saved preferences, and every map drawn again.
static void UI_CDECL console_base_names(void) {
    uint32_t p = (uint32_t)*word_at(GAME_PREFS);
    if (p & 0x1000) p &= ~0x3000u;
    else if (p & 0x2000) p |= 0x1000;
    else p |= 0x2000;
    *word_at(GAME_PREFS) = (int32_t)p;
    *word_at(PREFS_COPY) = (int32_t)p;
    prefs_save();
    draw_map_all();
}

// A preference bit switched, the menu line `item` (of the MAP menu, 2) checked or not to match, the word kept in the saved
// preferences, and every map drawn again.
static void toggle_pref(struct game_console *c, uint32_t word, uint32_t copy, uint32_t bit, int item) {
    uint32_t p = (uint32_t)*word_at(word) ^ bit;
    *word_at(word) = (int32_t)p;
    if (p & bit) menu_check_menu_item(&c->main_menu.menu, 2, item);
    else menu_uncheck_menu_item(&c->main_menu.menu, 2, item);
    *word_at(copy) = *word_at(word);
    prefs_save();
    draw_map_all();
}

// toggle_flatten (0x515640, Ctrl+Shift+X), toggle_grid (0x5156a0, Ctrl+G), toggle_base_grid (0x5156f0, Ctrl+Shift+G).
static void UI_THIS console_toggle_flatten(struct game_console *c) { toggle_pref(c, GAME_PREFS, PREFS_COPY, 0x10000, 0x209); }
static void UI_THIS console_toggle_grid(struct game_console *c) { toggle_pref(c, GAME_MORE_PREFS, MORE_PREFS_COPY, 0x100, 0x20a); }
static void UI_THIS console_toggle_base_grid(struct game_console *c) { toggle_pref(c, GAME_MORE_PREFS, MORE_PREFS_COPY, 0x200, 0x20b); }

// toggle_dest (0x515740, "Show autoforward routes"): the main map's flag 0x40000 switched, every map drawn again.
static void UI_CDECL console_toggle_dest(void) {
    *mw_word(console_map(), MAPWIN_FLAGS) ^= 0x40000;
    draw_map_all();
}

// toggle_patrol (0x515ef0, "Show patrol orders"): the flag 0x400000 set on every map window that is on (the Console always) when
// the main map has it clear, each then drawn with its patrol orders (0x467970), or cleared on each and each drawn again.
static void UI_CDECL console_toggle_patrol(void) {
    int on = *mw_word(console_map(), MAPWIN_FLAGS) & 0x400000;
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if (!on) {
            *mw_word(mw, MAPWIN_FLAGS) |= 0x400000;
            ((mw_int_fn)game_at(0x467970))(map_win(i), 1);
        } else {
            *mw_word(mw, MAPWIN_FLAGS) &= ~0x400000;
            draw_map(map_win(i));
        }
    }
}

// menu_detail (0x516930) and menu_simple (0x516970): the detailed menus' preference bit (0x200000) set or cleared, the menu bar
// updated for the selected unit, and the matching message shown.
static void UI_THIS console_menu_detail(struct game_console *c) {
    *word_at(GAME_PREFS) |= 0x200000;
    call_menu_update(c, c->veh);
    ((x_pop_fn)game_at(0x5bf310))((const char *)game_at(0x68a9c0), 0);
}

static void UI_THIS console_menu_simple(struct game_console *c) {
    *word_at(GAME_PREFS) &= ~0x200000;
    call_menu_update(c, c->veh);
    ((x_pop_fn)game_at(0x5bf310))((const char *)game_at(0x68a9cc), 0);
}

// base_me (0x5169b0): the base screen of the viewing faction's base at the cursor, if one is there.
static void UI_CDECL console_base_me(void) {
    struct game_console *c = console();
    int b = game_base_find2(cursor_x(c), cursor_y(c), c->player);
    if (b >= 0) game_base_win_zoom(game_at(BASEWIN), b, 0);
}

// ---- The map cursor ---------------------------------------------------------------------------------------------

enum { INFOWIN = 0x7ad2a0, STATUSWIN = 0x8c5568, FOCUS_ANYWAY = 0x93a938 };

typedef int(UI_THIS *mw_focus_fn)(uint8_t *mw, int x, int y);
typedef void(UI_THIS *mw_fn)(uint8_t *mw);
typedef void(UI_THIS *win_int_fn)(void *w, int a);
typedef void(UI_THIS *win_xy_fn)(void *w, int x, int y);

static int map_focus(uint8_t *mw, int x, int y) { return ((mw_focus_fn)game_at(0x46b310))(mw, x, y); }
static void draw_cursor(void) { ((mw_fn)game_at(0x46ad60))(console_map()); }
static void draw_cursor_all(void) { ((void_fn)game_at(0x46ae00))(); }
static void status_set_loc(int x, int y) { ((win_xy_fn)game_at(0x4b9f90))(game_at(STATUSWIN), x, y); }
static void status_redraw(void) { ((win_fn)game_at(0x4b9ea0))(game_at(STATUSWIN)); }
static void info_change(int a) { ((win_int_fn)game_at(0x458900))(game_at(INFOWIN), a); }
static void main_caption(void) { ((mw_fn)game_at(0x46fb10))(console_map()); }

// The survey mode switched off, the main map drawn again if it was on.
static void survey_off(struct game_console *c) {
    if (c->survey) {
        c->survey = 0;
        draw_map(console_map());
    }
}

// cursor_next (0x5109b0): the map cursor to (x, y). A square whose column and row differ in parity is not one (the debug log
// says so when the view's flag 0x1000 is set), and is moved to the even column of the pair and then one column on if the row is
// odd. The status window shows the square; if it is not where the cursor is, it becomes the newest place in the ring.
static void UI_THIS console_cursor_next(struct game_console *c, int x, int y) {
    if ((x ^ y) & 1) {
        if (*word_at(VIEW_FLAGS) & 0x1000) game_danger((const char *)game_at(0x68a5d0), (char *)game_at(0x939ff0), x, y, 0);
        if (x & 1) x--;
        if (y & 1) x++;
    }
    status_set_loc(x, y);
    if (x != cursor_x(c) || y != cursor_y(c)) {
        c->ring_last = console_ring_next(c->ring_last);
        c->ring_index = c->ring_last;
        c->ring_x[c->ring_last] = x;
        c->ring_y[c->ring_last] = y;
    }
}

// focus (0x5108a0): the map windows brought to (x, y). Each window that is on (the Console always) and shows the faction's
// view (its flags have 0x20000000 for the player's faction, 0x40000000 for another, either for a negative faction) focuses on
// the square; the Console moves its cursor there first (the Console's by its address), switches the survey off (then, if its
// map would not move, drawing it again), and is also reached without the flag when 0x93a938 is set. Answers whether the main map
// moved, after which the input waiting is flushed.
static int UI_THIS console_focus(struct game_console *c, int x, int y, int faction) {
    uint32_t mask = faction < 0 ? 0x60000000u : faction != c->player ? 0x40000000u : 0x20000000u;
    int moved = 0;
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if (!(mask & (uint32_t)*mw_word(mw, MAPWIN_FLAGS))) {
            if (i || !*word_at(FOCUS_ANYWAY)) continue;
        }
        if (i == 0) {
            console_cursor_next(console(), x, y);
            if (c->survey) {
                c->survey = 0;
                if (map_focus(console_map(), x, y)) moved = 1;
                else draw_map(console_map());
                continue;
            }
        }
        if (map_focus(map_win(i), x, y) && i == 0) moved = 1;
    }
    if (moved) game_flush_input();
    return moved;
}

// What prev_cursor and next_cursor do first: the view's "cursor drawn" word cleared, the survey off, the cursor drawn again; out
// of unit mode (with its sound, 30) if in it: the view words set, the cursors and the panels drawn again, the menu bar updated.
static void leave_for_cursor(struct game_console *c) {
    c->view_a = 0;
    survey_off(c);
    draw_cursor();
    if (!c->veh_mode) return;
    game_ambience(0x1e);
    c->veh_mode = 0;
    c->view_a = 1;
    c->view_b = 1;
    survey_off(c);
    draw_cursor_all();
    info_change(0);
    status_redraw();
    main_caption();
    call_menu_update(c, c->veh);
}

// prev_cursor (0x510a60, "Previous Cursor Position", Backspace): back one place in the ring (31 after 0), and the status
// window and the main map brought there.
static void UI_THIS console_prev_cursor(struct game_console *c) {
    leave_for_cursor(c);
    c->ring_index = console_ring_prev(c->ring_index);
    status_set_loc(cursor_x(c), cursor_y(c));
    map_focus(console_map(), cursor_x(c), cursor_y(c));
}

// next_cursor (0x510b70, "Next Cursor Position", Shift+Backspace): on one place, unless the cursor is at the newest.
static void UI_THIS console_next_cursor(struct game_console *c) {
    leave_for_cursor(c);
    if (c->ring_index == c->ring_last) return;
    c->ring_index = console_ring_next(c->ring_index);
    status_set_loc(cursor_x(c), cursor_y(c));
    map_focus(console_map(), cursor_x(c), cursor_y(c));
}

// 0x510c90: the cursor moved to (x, y) without unit mode's changes: the "cursor drawn" word cleared, the survey off, the cursor
// drawn again, then cursor_next. Answers 0.
static int UI_THIS console_cursor_to(struct game_console *c, int x, int y) {
    c->view_a = 0;
    survey_off(c);
    draw_cursor();
    console_cursor_next(c, x, y);
    return 0;
}

// set_view (0x511480): out of unit mode, when in it or when `force` is set, as leave_for_cursor does after its first steps.
static void UI_THIS console_set_view(struct game_console *c, int force) {
    if (!c->veh_mode && !force) return;
    game_ambience(0x1e);
    c->veh_mode = 0;
    c->view_a = 1;
    c->view_b = 1;
    if (c->survey) {
        c->survey = 0;
        draw_map(console_map());
    }
    draw_cursor_all();
    info_change(0);
    status_redraw();
    main_caption();
    call_menu_update(c, c->veh);
}

// set_cursor (0x5147e0): the cursor to (x, y) if it is on the map (else answers 1): the survey off, the cursor drawn, cursor_next,
// the status window drawn again, both view words set, and the cursor drawn again. Answers 0.
static int UI_THIS console_set_cursor(struct game_console *c, int x, int y) {
    if (!on_map(x, y)) return 1;
    c->view_a = 0;
    survey_off(c);
    draw_cursor();
    console_cursor_next(c, x, y);
    status_redraw();
    c->view_a = 1;
    c->view_b = 1;
    draw_cursor();
    return 0;
}

// update_data (0x514880): the info panel changed (`a` passed on), the status window and the main map's caption drawn again.
static void UI_THIS console_update_data(struct game_console *c, int a) {
    info_change(a);
    status_redraw();
    main_caption();
}

// ---- The mouse cursor on the maps --------------------------------------------------------------------------------

enum {
    CURSOR_SPRITES = 0x93aa70, CURSOR_SPRITE_SIZE = 0x2c,  // the map cursors' pictures, one by kind
    CURSOR_HOT_X = 0x93aa10, CURSOR_HOT_Y = 0x93aa40,      // and their hot spots
    CURSOR_OUT_OF_RANGE = 5,                               // the cursor of a pick beyond its range
    IDC_ARROW = 0x7f00,
};

typedef void(UI_THIS *win_cursor_sprite_fn)(void *w, void *sprite, int hx, int hy);

// A map window's GraphicWin (its virtual base).
static void *mw_win(uint8_t *mw) { return mw + ((int32_t *)*(uint32_t **)mw)[1]; }
// The mouse cursor shown again after a change (0x5fca30).
static void cursor_refresh(void) { ((void_fn)game_at(0x5fca30))(); }

// The map cursor of kind `type` set on every map window that is on (the Console always) and does not show it already, then
// the mouse cursor shown again.
static void set_map_cursors(int type) {
    uint8_t *sprite = (uint8_t *)game_at(CURSOR_SPRITES) + CURSOR_SPRITE_SIZE * type;
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if (*(uint8_t **)(mw + MAPWIN_CURSOR) == sprite) continue;
        ((win_cursor_sprite_fn)game_at(0x5ec740))(mw_win(mw), sprite, word_at(CURSOR_HOT_X)[type], word_at(CURSOR_HOT_Y)[type]);
        *(uint8_t **)(mw + MAPWIN_CURSOR) = sprite;
    }
    cursor_refresh();
}

// The map windows' cursors put back to the arrow: each window that is on (the Console always) and has a map cursor set, or a
// shape other than the arrow, gets the arrow; one that draws a pick's lines (flags 0xc40000) has them cleared and its map drawn
// again; and the mouse cursor is shown again after each window.
static void clear_map_cursors(void) {
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if (*mw_word(mw, MAPWIN_CURSOR) || *mw_word(mw, MAPWIN_CURSOR_SHAPE) != IDC_ARROW) {
            ((win_int_fn)game_at(0x5ec7c0))(mw_win(mw), IDC_ARROW);
            *mw_word(mw, MAPWIN_CURSOR_SHAPE) = IDC_ARROW;
            *mw_word(mw, MAPWIN_CURSOR) = 0;
        }
        int32_t *flags = mw_word(map_win(i), MAPWIN_FLAGS);
        if (*flags & 0xc40000) {
            *flags &= ~0xc40000;
            draw_map(map_win(i));
        }
        cursor_refresh();
    }
}

// cursor_on (0x510400): the map cursor of kind `type` on the map windows (the pick's kind is not kept).
static void UI_THIS console_cursor_on(struct game_console *c, int type) {
    (void)c;
    set_map_cursors(type);
}

// cursor_on_2 (0x510490): a pick begins: its kind and range (or -1) kept, and its map cursor on the map windows.
static void UI_THIS console_cursor_on_2(struct game_console *c, int type, int range) {
    c->cursor_range = range;
    c->cursor_type = type;
    set_map_cursors(type);
}

// cursor_off (0x510520): the pick ended, the map windows' cursors back to the arrow.
static void UI_THIS console_cursor_off(struct game_console *c) {
    c->cursor_type = 0;
    clear_map_cursors();
}

// selected (0x5107e0): as cursor_off, when a pick is on; answers the pick's kind (0 for none).
static int UI_THIS console_selected(struct game_console *c) {
    int type = c->cursor_type;
    if (!type) return 0;
    c->cursor_type = 0;
    clear_map_cursors();
    return type;
}

// selecting (0x5105c0): the mouse over the square (x, y) during a pick. With no pick answers 0, with a plain look (kind 1) 1.
// Otherwise the map cursor shows the pick's own kind, or the out-of-range cursor when the square is further from the selected
// unit than the pick's range (when it has one), or, for a patrol (kind 8), when valid_patrol refuses the square. Answers 1.
static int UI_THIS console_selecting(struct game_console *c, int x, int y) {
    int type = c->cursor_type;
    if (type == 1) return 1;
    if (!type) return 0;
    if (c->cursor_range >= 0) {
        const struct veh *v = &game_vehs[c->veh];
        struct console_map m = {*game_map_width, *game_map_height, *word_at(0x68faf0), *(uint8_t *)game_at(0x94988c) & 1};
        if (console_distance(x - v->x, y - v->y, &m) > c->cursor_range) {
            set_map_cursors(CURSOR_OUT_OF_RANGE);
            return 1;
        }
    }
    if (c->cursor_type == 8 && !((int (*)(int, int, int))game_at(0x4cd6a0))(c->veh, x, y)) {
        set_map_cursors(CURSOR_OUT_OF_RANGE);
        return 1;
    }
    set_map_cursors(c->cursor_type);
    return 1;
}

// ---- Selecting the unit ------------------------------------------------------------------------------------------

enum { NET_GAME = 0x93f660 };

static int call_veh_ready(int veh) { return ((int_ret_fn)game_at(0x5c1b70))(veh); }
static int call_veh_selectable(int veh) { return ((int_ret_fn)game_at(0x5c1a20))(veh); }
static void ambience_veh(int veh) { ((int_fn)game_at(0x446d10))(veh); }
static int not_my_turn(void) { return ((int (*)(void))game_at(0x52dc70))(); }

static int console_ready_search(struct game_console *c, int veh);
static int UI_THIS console_focus(struct game_console *c, int x, int y, int faction);

// ready_search (0x510ce0): the player's unit to give orders to next, or -1. The search is from the unit `veh` if it is the
// player's (else from the map cursor, `veh` then counting as -1): the nearest ready unit (veh_ready) not waiting (state bit 2), by
// console_base_rank; of two as near the earlier, unless the later is the selected unit. A network game searches first only among
// units on an order or automated (state 0x200 or 0x4000, or 0x1000200), and before that takes the unit kept ready (0x23be0,
// then cleared) if it is still the player's and ready. When a pass finds none, every unit's waiting bit is cleared (but the
// selected unit's, on the first pass, when the search is from a unit) and the search is made again, three passes in all.
// 0x23d24 tells whether the find was the network's first pass.
static int UI_THIS console_ready_search_entry(struct game_console *c, int veh) { return console_ready_search(c, veh); }
static int console_ready_search(struct game_console *c, int veh) {
    int best = 9999, found = -1, cx, cy;
    int player = console()->player;
    if (veh >= 0 && game_vehs[veh].faction == player) {
        cx = game_vehs[veh].x;
        cy = game_vehs[veh].y;
    } else {
        veh = -1;
        cx = cursor_x(console());
        cy = cursor_y(console());
    }
    struct console_map m = {*game_map_width, *game_map_height, *word_at(0x68faf0), *(uint8_t *)game_at(0x94988c) & 1};
    int pass = *word_at(NET_GAME) ? -1 : 0;
    for (; pass < 3; pass++) {
        int total = *word_at(VEH_TOTAL);
        if (*word_at(NET_GAME) && pass == 0 && c->ready_veh >= 0 && c->ready_veh < total
            && game_vehs[c->ready_veh].faction == console()->player && call_veh_ready(c->ready_veh)) {
            found = c->ready_veh;
            c->ready_veh = -1;
            break;
        }
        for (int i = 0; i < *word_at(VEH_TOTAL); i++) {
            if (!call_veh_ready(i)) continue;
            uint32_t st = game_vehs[i].state;
            if (pass < 0 && !(st & 0x200) && (st & 0x1000200) != 0x1000200 && !(st & 0x4000) && !game_vehs[i].order) continue;
            if (game_vehs[i].state & 2) continue;
            int rank = console_base_rank(cx - game_vehs[i].x, cy - game_vehs[i].y, &m);
            if (rank < best) {
                best = rank;
                found = i;
            } else if (rank == best && i == c->veh) {
                found = i;
            }
        }
        if (found >= 0) break;
        if (pass >= 0) {
            int n = *word_at(VEH_TOTAL);
            for (int i = 0; i < n; i++)
                if (pass || i != c->veh || veh < 0) game_vehs[i].state &= ~2u;
        }
    }
    c->word_23d24 = *word_at(NET_GAME) && pass < 0;
    return found;
}

// Whether the square (x, y) is far enough inside the Console's view that the map need not move to show a unit there: three
// squares in from each edge (the columns taken round the map when it wraps). A square of high ground (altitude 4 up) is drawn
// higher, so it needs its altitude in more rows from the top.
static int in_view(struct game_console *c, int x, int y) {
    uint8_t *mw = (uint8_t *)c;
    int w = *game_map_width;
    if (y >= 0 && y < *game_map_height && x >= 0 && x < w) {
        uint8_t climate = (*game_map)[(*word_at(0x68faf0) * y + (x >> 1))].climate;
        if ((climate & 0xe0) > 0x60 && y - (climate >> 5) + 3 < *mw_word(mw, 0x1dda8) + 3) return 0;
    }
    int top = *mw_word(mw, 0x1dda8);
    if (y < top + 3) return 0;
    if (y >= *mw_word(mw, 0x1ddd8) + *mw_word(mw, 0x1ddd0) + top - 3) return 0;
    int left = *mw_word(mw, 0x1dda4);
    if (!(*(uint8_t *)game_at(0x94988c) & 1)) {
        if (x < left + 3) x += w;
        if (x >= *mw_word(mw, 0x1ddd4) + *mw_word(mw, 0x1ddcc) + left - 3) x -= w;
    }
    if (x < left + 3) return 0;
    return x < *mw_word(mw, 0x1ddd4) + *mw_word(mw, 0x1ddcc) + left - 3;
}

// ready (0x510f50): the next unit made the selected one (ready_search from the selected unit, or from the cursor when 0x23d18 says
// so). In unit mode, a unit not on an order (or on one from 0x18 up, the moves to a place) gets the cursor, the panels and the
// caption, and the map moves to it (focus; or, if focus did not move it and the unit is near the edge of the view, the view is
// centred on it), unless the preference 0x80000 keeps the view for a unit on an order; then the menu bar is updated, the input
// flushed and the unit's count of tries cleared. Then a unit of the player's in a base with an autoforward route for its kind of
// unit (and not on an order) is sent there (order 0x18), and one just built (flag 0x1000) plays its sound (by its kind and arms).
// Its ambient sound is played and the input flushed.
static void UI_THIS console_ready(struct game_console *c) {
    c->view_a = 0;
    draw_cursor_all();
    int v = console_ready_search(c, c->word_23d18 ? -1 : c->veh);
    c->veh = v;
    c->word_23d18 = 0;
    if (v < 0 || !console()->veh_mode) return;
    struct veh *u = &game_vehs[v];
    if (!u->order || (int8_t)u->order >= 0x18) {
        int x = u->x, y = u->y;
        c->view_a = 0;
        survey_off(c);
        draw_cursor();
        console_cursor_next(c, x, y);
        info_change(0);
        status_redraw();
        main_caption();
        u = &game_vehs[c->veh];
        int keep = (*word_at(GAME_MORE_PREFS) & 0x80000)
            && (u->order || (u->state & 0x200) || (u->state & 0x1000200) == 0x1000200);
        if (!keep && !console_focus(c, u->x, u->y, u->faction)) {
            u = &game_vehs[c->veh];
            if (!in_view(c, u->x, u->y)) ((mw_center_fn)game_at(0x46b1f0))((uint8_t *)c, u->x, u->y, 1);
        }
        call_menu_update(c, c->veh);
        game_flush_input();
        game_vehs[c->veh].iter_count = 0;
    }
    u = &game_vehs[c->veh];
    int base = game_base_at(u->x, u->y);
    u = &game_vehs[c->veh];
    if (!u->order && !(u->state & 0x200) && (u->state & 0x1000200) != 0x1000200 && !(u->state & 0x4000) && base >= 0) {
        int triad = game_chassis[game_protos[u->proto].chassis].triad;
        int16_t dest = *(int16_t *)((uint8_t *)&game_bases[base] + 0x110 + 2 * triad);
        if (dest >= 0 && dest != base) {
            u->order = 0x18;
            game_vehs[c->veh].waypoint_x[0] = (int16_t)game_bases[dest].x;
            game_vehs[c->veh].waypoint_y0 = (int16_t)game_bases[dest].y;
        }
    }
    u = &game_vehs[c->veh];
    if (u->faction == console()->player && (u->flags & 0x1000) && !u->order && !(u->state & 0x200)) {
        u->flags &= ~0x1000;
        u = &game_vehs[c->veh];
        const struct unit_proto *p = &game_protos[u->proto];
        int chassis = p->chassis, armed = game_weapons[p->weapon].offense != 0, sound;
        switch (game_chassis[chassis].triad) {
        case 0: sound = !chassis && armed ? 0x40 : armed ? 0x41 : 0x42; break;
        case 1: sound = armed ? 0x45 : 0x46; break;
        case 2: sound = !game_chassis[chassis].range ? 0x43 : game_chassis[chassis].range == 1 ? 0x44 : 0x47; break;
        default: sound = -1; break;
        }
        if (sound >= 0) game_fx_play_loc(game_at(0x749cf8), sound, u->x, u->y);
    }
    ambience_veh(c->veh);
    game_flush_input();
}

// set_move (0x511520): unit mode for the selected unit. A network game does nothing while another player moves (0x93a938,
// 0x93e944, and either not_my_turn in a simultaneous game or the faction's bit of 0x93e8ec, or 0x93e8e0). Out of unit mode, or
// with `force`, unit mode begins (the cursors drawn again around it, the turn's state word cleared). A unit that cannot be
// selected gives way to the next (ready); else its ambient sound plays. The unit then, if it can be selected, is seen around
// (spot_all, at the start of its move in a single player game) and gets the cursor; at the start of unit mode also the panels, the
// caption, the map's focus and the menu bar. With no unit, unit mode ends (sound 30, as set_view) and the status window and the
// map go to the cursor.
static void UI_THIS console_set_move(struct game_console *c, int force) {
    int began = 0;
    if (*word_at(NET_GAME)) {
        if (*word_at(FOCUS_ANYWAY) || *word_at(0x93e944)) return;
        if (*word_at(0x9a681c) & 0x10) {
            if (not_my_turn()) return;
        } else if ((*word_at(0x93e8ec) & (1 << c->player)) || *word_at(0x93e8e0)) {
            return;
        }
    }
    if (!console()->veh_mode || force) {
        c->veh_mode = 0;
        c->view_a = 0;
        c->view_b = 1;
        began = 1;
        survey_off(c);
        draw_cursor_all();
        c->veh_mode = 1;
        c->turn_state = 0;
    }
    if (!call_veh_selectable(c->veh)) {
        console_ready(c);
        began = 0;
    } else {
        ambience_veh(c->veh);
    }
    if (c->veh >= 0 && call_veh_selectable(c->veh)) {
        if (!game_vehs[c->veh].moves_spent && !*word_at(NET_GAME)) ((void (*)(int, int))game_at(0x5b6260))(c->veh, 0);
        int x = game_vehs[c->veh].x, y = game_vehs[c->veh].y;
        c->view_a = 0;
        survey_off(c);
        draw_cursor();
        console_cursor_next(c, x, y);
        if (began) {
            info_change(0);
            status_redraw();
            main_caption();
            console_focus(c, cursor_x(console()), cursor_y(console()), game_vehs[c->veh].faction);
            call_menu_update(c, c->veh);
        }
        c->moved = 1;
        return;
    }
    c->turn_state = 0;
    if (console()->veh_mode) {
        game_ambience(0x1e);
        c->veh_mode = 0;
        c->view_a = 1;
        c->view_b = 1;
        survey_off(c);
        draw_cursor_all();
        info_change(0);
        status_redraw();
        main_caption();
        call_menu_update(c, c->veh);
    }
    status_set_loc(cursor_x(console()), cursor_y(console()));
    console_focus(c, cursor_x(console()), cursor_y(console()), c->player);
}

// move_cursor (0x5148b0): the map cursor one square in direction `dir` (the game's tables of steps), if that is on the map
// (round it when it wraps): the cursor drawn there, the status window drawn again, both view words set, the cursor drawn again,
// and the main map's focus there.
static void UI_THIS console_move_cursor(struct game_console *c, int dir) {
    struct console_map m = {*game_map_width, *game_map_height, *word_at(0x68faf0), *(uint8_t *)game_at(0x94988c) & 1};
    int x, y;
    if (!console_step(cursor_x(console()), cursor_y(console()), word_at(0x66ef50)[dir], word_at(0x66ef74)[dir], &m, &x, &y)) return;
    c->view_a = 0;
    survey_off(c);
    draw_cursor();
    console_cursor_next(c, x, y);
    status_redraw();
    c->view_a = 1;
    c->view_b = 1;
    draw_cursor();
    map_focus(console_map(), x, y);
}

// ---- Small unit orders ------------------------------------------------------------------------------------------

enum { NET_DAEMON = 0x93cd90 };

typedef int(UI_THIS *this_fn)(void *self);

// skip (0x4d0450, Space): a unit that is ready, on the player's own turn, is sent to the network daemon's "order" with no
// direction (its turn skipped the way a network game would have it); otherwise the turn's state word is cleared.
static void UI_THIS console_skip(struct game_console *c, int veh) {
    if (((int_ret_fn)game_at(0x5c1b70))(veh)) {
        int r = ((int (*)(void))game_at(0x52dc70))();
        if (!r) {
            game_net_order_veh(game_at(NET_DAEMON), veh, -1, r);
            return;
        }
    }
    c->turn_state = 0;
}

// wait (0x4d04a0, W): the unit marked as waiting (its state's bit 2), the "keep this unit" word cleared, the next unit made
// ready (ready, 0x510f50), and the turn's state word cleared.
static void UI_THIS console_wait(struct game_console *c, int veh) {
    c->word_23d18 = 0;
    game_vehs[veh].state |= 2;
    ((this_fn)game_at(0x510f50))(c);
    c->turn_state = 0;
}

// The unit's square: a base of some faction is there (a base's square has the base bit and an owner 0 to 7).
static int veh_in_base(const struct map_tile *sq) {
    int owner = sq->owner_site & 0xf;
    return (sq->bits & MAP_BASE) && owner < 8 && owner >= 0;
}
static struct map_tile *veh_square(int veh) {
    return &(*game_map)[*word_at(0x68faf0) * game_vehs[veh].y + (game_vehs[veh].x >> 1)];
}
static int veh_triad(int veh) { return game_chassis[game_protos[game_vehs[veh].proto].chassis].triad; }
// The network daemon's lock on a unit (0 when it is taken), and its release.
static int lock_veh(int *veh) { return game_net_lock_veh(game_at(NET_DAEMON), veh, 0, -1, -1, 0); }
static void unlock_veh(void) { game_net_unlock_veh(game_at(NET_DAEMON)); }

// hold (0x4d24c0, h with `turns` 0, H with 10; its `this` is not used): the unit put on hold (order 2) for `turns` turns, once the
// network daemon lets go of it. A land unit at sea may hold only in a base; an air unit with a range only in a base or at an
// airbase (0x40000). The unit is then synchronised, the base screen told, its square drawn again, and a supply unit (plan 12) in a
// base of its own faction is sent on (the network's order with no direction).
static void UI_THIS console_hold(struct game_console *c, int veh, int turns) {
    (void)c;
    if (lock_veh(&veh)) return;
    struct map_tile *sq = veh_square(veh);
    int x = game_vehs[veh].x, y = game_vehs[veh].y;
    int triad = veh_triad(veh);
    if ((sq->climate & 0xe0) < 0x60 && triad == 0 && !veh_in_base(sq)) {
        unlock_veh();
        return;
    }
    const struct rules_chassis *ch = &game_chassis[game_protos[game_vehs[veh].proto].chassis];
    if (ch->triad == 2 && ch->range && !veh_in_base(sq) && !(sq->bits & 0x40000)) {
        unlock_veh();
        return;
    }
    game_vehs[veh].order_turns = (int16_t)(turns);
    game_vehs[veh].order = 2;
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    unlock_veh();
    game_base_win_check_veh(game_at(BASEWIN), veh);
    game_draw_tile(x, y, 1);
    if (game_protos[game_vehs[veh].proto].plan != 12) return;
    sq = &(*game_map)[*word_at(0x68faf0) * y + (x >> 1)];
    int owner = (sq->bits & MAP_BASE) && (sq->owner_site & 0xf) < 8 ? sq->owner_site & 0xf : -1;
    if (owner == game_vehs[veh].faction) game_net_order_veh(game_at(NET_DAEMON), veh, -1, 0);
}

// sentry (0x4d2220, l): the unit on sentry (veh_sleep) for `turns` turns (0 for no end). An air unit out of a base and off an
// airbase is asked about first (stack_check: unless something carries it, popp; a no leaves it as it is). A land unit out of a
// base and off an airbase whose stack has an air unit of plan 7 is asked about too, in the words for the player's kind of faction
// (its rule flag 0x80). Then the unit is synchronised, the turn's state word cleared and its square drawn again.
static void UI_THIS console_sentry(struct game_console *c, int veh, int turns) {
    if (veh_triad(veh) == 2) {
        struct map_tile *sq = veh_square(veh);
        if (!veh_in_base(sq) && !(sq->bits & 0x40000) && !game_stack_check(veh, 6, 0x80, -1, -1)) return;
    }
    if (veh_triad(veh) == 0) {
        struct map_tile *sq = veh_square(veh);
        if (!veh_in_base(sq) && !(sq->bits & 0x40000) && veh >= 0) {
            int top = veh;
            while (game_vehs[top].prev_in_stack >= 0) top = game_vehs[top].prev_in_stack;
            for (int v = top; v >= 0; v = game_vehs[v].next_in_stack) {
                const struct unit_proto *p = &game_protos[game_vehs[v].proto];
                if (game_chassis[p->chassis].triad != 2 || p->plan != 7) continue;
                int alien = ((uint8_t *)&game_faction_defs[c->player])[0x508] & 0x80;
                if (!game_popp(*game_script_file, (char *)game_at(alien ? 0x6887c4 : 0x6887d8), 0,
                               (char *)game_at(alien ? 0x6887b4 : 0x6887cc), 0))
                    return;
                break;
            }
        }
    }
    if (lock_veh(&veh)) return;
    game_veh_sleep(veh);
    if (turns) game_vehs[veh].order_turns = (int16_t)turns;
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    unlock_veh();
    c->turn_state = 0;
    game_draw_tile(game_vehs[veh].x, game_vehs[veh].y, 1);
}

// set_patrol (0x4d7ee0, P): the unit's patrol points cleared and, unless a patrol pick is on already (then it ends:
// cursor_off), every map window that is on (the Console always) shows the patrol orders (flag 0x400000, drawn with them) and the
// pick of the patrol's square begins (cursor_on_2 on the Console by its address: kind 8, no range).
static void UI_THIS console_set_patrol(struct game_console *c, int veh) {
    game_vehs[veh].waypoint_count = 0;
    if (c->cursor_type == 8) {
        console_cursor_off(c);
        return;
    }
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        *mw_word(mw, MAPWIN_FLAGS) |= 0x400000;
        ((mw_int_fn)game_at(0x467970))(map_win(i), 1);
    }
    console_cursor_on_2(console(), 8, -1);
}

// explore (0x4d8f40, /): the unit's order cleared and its state set to explore (0x4000), synchronised through the network
// daemon.
static void UI_THIS console_explore(struct game_console *c, int veh) {
    (void)c;
    if (lock_veh(&veh)) return;
    game_vehs[veh].order = 0;
    game_vehs[veh].state |= 0x4000;
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    unlock_veh();
}

// go_home (0x4d7de0, Shift+G): in a base of its own faction the unit takes the base as its home (the base screen told about its
// old home, if it had one, and the new, and the panels updated: update_data); in another faction's base nothing; out of a base
// it is sent home (action_home). Each change is synchronised through the network daemon.
static void UI_THIS console_go_home(struct game_console *c, int veh) {
    if (lock_veh(&veh)) return;
    int base = game_base_at(game_vehs[veh].x, game_vehs[veh].y);
    if (base < 0) {
        ((void (*)(int, int))game_at(0x4cbaa0))(veh, 0);
        game_synch_veh(veh);
        game_net_await_synch(game_at(NET_DAEMON));
        unlock_veh();
        return;
    }
    if (game_bases[base].faction != game_vehs[veh].faction) {
        unlock_veh();
        return;
    }
    int old = game_vehs[veh].home_base;
    game_vehs[veh].home_base = (int16_t)(base);
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    unlock_veh();
    if (old >= 0) game_base_win_check_base(game_at(BASEWIN), old);
    game_base_win_check_base(game_at(BASEWIN), base);
    console_update_data(c, 0);
}

// road_to (0x4d7be0, R with 0x1b, Shift+R with 0x1c a magtube): a pick of where to build a road to, for a former (plan 9) on
// land; any other unit gets the network message that says why not (not a former, not a land unit, at sea). A magtube needs its
// tech (0x691940) first, and then nothing happens without it. The pick is kind 3 for a magtube, 2 for a road, with no range
// (cursor_on_2 on the Console by its address).
static void netmsg(uint32_t label) { game_netmsg_pop(game_at(0x805338), (char *)game_at(label), 5000, 0, NULL); }
static void UI_THIS console_road_to(struct game_console *c, int veh, int order) {
    (void)c;
    const struct unit_proto *p = &game_protos[game_vehs[veh].proto];
    if (p->plan != 9) {
        netmsg(0x688e18);
        return;
    }
    if (game_chassis[p->chassis].triad) {
        netmsg(0x688e2c);
        return;
    }
    if ((veh_square(veh)->climate & 0xe0) < 0x60) {
        netmsg(0x688e38);
        return;
    }
    if (order == 0x1c && !has_tech(*word_at(0x691940), game_vehs[veh].faction)) return;
    console_cursor_on_2(console(), order == 0x1c ? 3 : 2, -1);
}

// designate (0x4d7cf0, Ctrl+D; its `this` is not used): the unit's "designated" bit (state 0x80) switched for an armed
// unit (a weapon with offense, as every order that hands the unit over gates on), and a message that says which way it
// went, with the unit's name. Nothing else: the bit is what messages and the score read.
static void UI_THIS console_designate(struct game_console *c, int veh) {
    (void)c;
    if (!game_weapons[game_protos[game_vehs[veh].proto].weapon].offense) return;
    if (lock_veh(&veh)) return;
    game_vehs[veh].state ^= 0x80u;
    game_synch_veh(veh);
    unlock_veh();
    game_parse_says(0, (char *)&game_protos[game_vehs[veh].proto], -1, -1);
    netmsg(game_vehs[veh].state & 0x80 ? 0x688e44 : 0x688e50);
}

// automate (0x4d8a70; A with type 0, the terraform keys with the kind of automation, menu items for the rest; its
// `this` is not used): the unit put on automation of `type`, kept in its order_auto_type byte. A former (plan 9) is
// checked first: kinds 1 and 2 (roads) only for a land former on land, 2 (a magtube network) only with the tech
// (0x691940), 4 and 5 only where no faction's base stands. Kind 0xa instead begins a pick on the map (cursor kind
// 0xb) for an air unit with a weapon — where to automate. Otherwise the unit's destination waypoints are cleared
// (kind 0xb sends it home first, by action_home, when its chassis has a range, keeping the move order's waypoint),
// its order and waypoint count cleared, and its state put on an order (bit 0x200, the two goal bits cleared).
static void UI_THIS console_automate(struct game_console *c, int veh, int type) {
    (void)c;
    const struct unit_proto *p = &game_protos[game_vehs[veh].proto];
    if (p->plan == 9) {
        if (type == 1 || type == 2) {
            if (veh_triad(veh)) return;
            if ((veh_square(veh)->climate & 0xe0) < 0x60) return;
        }
        if (type == 2) {
            if (!has_tech(*word_at(0x691940), game_vehs[veh].faction)) return;
        } else if (type == 4 || type == 5) {
            struct map_tile *sq = veh_square(veh);
            if ((sq->bits & MAP_BASE) && (sq->owner_site & 0xf) < 8) return;
        }
    }
    if (type == 0xa) {
        if (game_chassis[p->chassis].triad != 2 || !game_weapons[p->weapon].offense) return;
        game_vehs[veh].order = 0;
        console_cursor_on_2(console(), 0xa, -1);
        return;
    }
    if (lock_veh(&veh)) return;
    if (type == 0xb) {
        struct veh *v = &game_vehs[veh];
        v->waypoint_x[1] = v->x;
        v->waypoint_y[1] = v->y;
        if (game_chassis[game_protos[v->proto].chassis].range) {
            ((void (*)(int, int))game_at(0x4cbaa0))(veh, 0);  // action_home
            v = &game_vehs[veh];
            if (v->order == 0x18) {
                v->waypoint_x[1] = v->waypoint_x[0];
                v->waypoint_y[1] = v->waypoint_y0;
            }
        }
        game_vehs[veh].order = 0;
    }
    struct veh *v = &game_vehs[veh];
    v->order_auto_type = (uint8_t)type;
    v->order = 0;
    v->state = (v->state & ~0x03000000u) | 0x200;
    v->waypoint_count = 0;
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    unlock_veh();
}

// convoy (0x4d8fa0, o for a supply unit): in a base the base's supply window opened (game_supply_options, with the
// attack-mode word 0x93e904 set to 3 for it). Out of a base the unit needs a home base and a square a convoy may cross
// (can_convoy: no former in the stack, no base working the square); the message then names the three resources the
// route would carry (counted by resource_yield from the home base, singular or plural) and its base, and the player
// picks what to convoy (X_pop's list, 0x40): the answer goes in the unit's order_auto_type and its order becomes a
// convoy (3).
static void UI_THIS console_convoy(struct game_console *c, int veh) {
    if (lock_veh(&veh)) return;
    struct veh *v = &game_vehs[veh];
    int base = game_base_at(v->x, v->y);

    if (base >= 0) {
        *game_veh_attack_flags = 3;
        game_supply_options(veh, base);
        unlock_veh();
        return;
    }
    if (v->home_base < 0) {
        unlock_veh();
        return;
    }
    if (!can_convoy(v->x, v->y)) {
        netmsg(0x688ed4);
        unlock_veh();
        return;
    }
    for (int i = 0; i < 3; i++) {
        int count = resource_yield(i, c->player, v->home_base, v->x, v->y);
        game_parse_num(0, count);
        game_parse_say(0, (int)(intptr_t) *(char **)(0x946158 + 8 * (size_t)i + (count == 1 ? 0 : 4)), -1, -1);
    }
    game_parse_says(3, game_bases[v->home_base].name, -1, -1);
    int answer = ((int (*)(char *, int, int))game_at(0x5bf3f0))((char *)game_at(0x688ee0), 0x40, 0);
    if (answer >= 0) {
        v = &game_vehs[veh];
        v->order = 3;
        v->order_auto_type = (uint8_t)answer;
        game_synch_veh(veh);
        game_net_await_synch(game_at(NET_DAEMON));
    }
    unlock_veh();
}

// arty (0x4d9170, f; its `this` is not used): an artillery duel begins, for a unit that can artillery (can_arty with
// sea allowed) that is ready on the player's own turn. At sea the unit must be air or in a base. The pick of the
// target square begins (cursor kind 0xa, the artillery range from the rules), and the map window is given the mouse's
// place at once, as a mouse move over it would. At sea only a sea unit (or one in a base) may duel.
static void UI_THIS console_arty(struct game_console *c, int veh) {
    (void)c;
    if (!can_arty(game_vehs[veh].proto, 1)) return;
    if (not_my_turn()) {
        netmsg(0x688ef0);
        return;
    }
    if (!veh_ready(veh)) {
        netmsg(0x688ef8);
        return;
    }
    struct map_tile *sq = veh_square(veh);
    if ((sq->climate & 0xe0) < 0x60 && veh_triad(veh) != 1 && !veh_in_base(sq)) {
        netmsg(0x688f04);
        return;
    }
    console_cursor_on_2(console(), 0xa, *word_at(0x949744));
    int32_t x, y;
    win_get_mouse_pos(&console()->win, &x, &y);
    UI_VCALL(void(UI_THIS *)(void *, int, int), &console()->win, 0x44, x, y);
}

// The parts of disband and its kin shared with the popups: the string built in the game's buffer (0x645470 is the
// CRT's strcat), and the alien rule flag of a faction (its faction_def byte 0x508).
static void cat_text(char *dst, uint32_t src) { ((char *(*)(char *, const char *))game_at(0x645470))(dst, (const char *)game_at(src)); }
static int alien_faction(int faction) { return ((uint8_t *)&game_faction_defs[faction])[0x508] & 0x80; }

// disband (0x4d2ac0, C in unit mode, the right-click menu, the Orders menu): a unit that may not be disbanded
// (flags 0x20; the editor's view-all lets it go anyway) tells the player so. Another faction's unit is only
// disbanded in a network game or the editor. The question names the unit (and the open country when out of a base)
// and its kind by the player's rules (alien or human words for air, sea and land); agreeing (the answer 1) adds the
// unit's cost as minerals to a base it stands in — half its cost times the cost factor, unless its weapon is psi or
// it is the fifteenth design, and only for a design of its own or any basic one... the original adds them for every
// prototype from 0x40 up and for the basic ones whose weapon's offense is not negative — and then the unit is gone
// (game_kill). The answer 2 takes the unit apart without the minerals (action_destruct); 0 leaves it.
static void UI_THIS console_disband(struct game_console *c, int veh) {
    if ((game_vehs[veh].flags & VEH_FLAG_UNK_20) && !(*word_at(0x9a64c0) & 0x40)) {
        netmsg(0x688898);
        return;
    }
    if (game_net_lock_veh(game_at(NET_DAEMON), &veh, 4, -1, -1, 0)) return;
    struct veh *v = &game_vehs[veh];
    if (v->faction != c->player && !*word_at(NET_GAME) && !(*word_at(0x9a64c0) & 0x80)) {
        unlock_veh();
        return;
    }
    c->turn_state = 0;
    v = &game_vehs[veh];
    int base = game_base_at(v->x, v->y);
    game_parse_says(0, (char *)&game_protos[v->proto], -1, -1);
    *game_str_buffer = 0;
    cat_text(game_str_buffer, 0x6888a4);
    if (base < 0) cat_text(game_str_buffer, 0x6888ac);
    int triad = veh_triad(veh);
    uint32_t label = alien_faction(c->player)
        ? (triad == 2 ? 0x6888b0 : triad == 1 ? 0x6888c0 : 0x6888d0)
        : (triad == 2 ? 0x6888e0 : triad == 1 ? 0x6888ec : 0x6888fc);
    int answer = game_popp(*game_script_file, game_str_buffer, 0, (char *)game_at(label), 0);

    if (!answer) {
        unlock_veh();
        return;
    }
    v = &game_vehs[veh];
    int minerals = answer != 2
        && (v->proto >= 0x40 || (game_weapons[game_protos[v->proto].weapon].offense >= 0 && v->proto != 0xf));
    if (base >= 0 && minerals) {
        struct base *b = &game_bases[base];
        int amount = cost_factor(v->faction, 1, -1) * game_protos[v->proto].cost / 2;
        b->minerals += amount;
        b->minerals_2 = b->minerals;
        b->production_last = b->queue_size;
        game_synch_base(base);
        game_base_win_check_base(game_at(BASEWIN), base);
    }
    if (*word_at(NET_GAME)) {
        game_message_veh(0x2407, veh, answer, 0);
        game_net_await_exec(game_at(NET_DAEMON), 1);
        return;
    }
    if (answer == 2) {
        action_destruct(veh);
        return;
    }
    game_kill(veh);
}

// disband_2 (0x4d2de0, C out of unit mode): the top unit on the square (x, y) disbanded (disband). With none there,
// the editor (the view-all bit 0x40, no network game) may take a whole base apart instead: after the game's own
// step before the deed (0x5abf20) the base is named, the question asked in the words of its faction's rules, and
// agreeing kills the base, redraws the map and the status window, and eliminates its faction.
static void UI_THIS console_disband_2(struct game_console *c, int x, int y) {
    int veh = game_veh_at(x, y);
    if (veh >= 0) {
        console_disband(c, veh);
        return;
    }
    if (!(*word_at(0x9a64c0) & 0x40)) return;
    if (*word_at(NET_GAME)) return;
    ((void (*)(void))game_at(0x5abf20))();
    int base = game_base_at(x, y);
    if (base < 0) return;
    game_parse_says(0, game_bases[base].name, -1, -1);
    int faction = game_bases[base].faction;
    int answer = game_popp(*game_script_file, (char *)game_at(alien_faction(faction) ? 0x688918 : 0x688930), 0,
                           (char *)game_at(alien_faction(faction) ? 0x688908 : 0x688920), 0);
    if (!answer) return;
    game_base_kill(base);
    draw_map_all();
    status_redraw();
    game_eliminate_player(faction, 0);
}

// oblit (0x4d5d30, b for an armed unit that is no colony pod or former): a base of the unit's own faction
// obliterated. Only on the player's own turn, with the unit ready, standing in such a base that holds no secret
// project (is_objective). The question names the base, in the words of the player's rules and with the atrocities
// count (0x949860) picking the angrier form; agreeing (in a network game the message carries it instead) calls the
// game's obliteration.
static void UI_THIS console_oblit(struct game_console *c, int veh) {
    (void)c;
    if (not_my_turn()) {
        netmsg(0x688ccc);
        return;
    }
    if (!veh_ready(veh)) {
        netmsg(0x688cd4);
        return;
    }
    struct veh *v = &game_vehs[veh];
    int base = game_base_at(v->x, v->y);
    if (base < 0) {
        netmsg(0x688ce0);
        return;
    }
    if (game_bases[base].faction != v->faction) {
        netmsg(0x688cec);
        return;
    }
    if (is_objective(base)) {
        netmsg(0x688cfc);
        return;
    }
    if (game_net_lock_veh(game_at(NET_DAEMON), &veh, 4, -1, -1, 0)) return;
    v = &game_vehs[veh];
    base = game_base_at(v->x, v->y);
    if (base < 0 || game_bases[base].faction != v->faction) return;
    game_parse_says(0, game_bases[base].name, -1, -1);
    int atrocities = *word_at(0x949860);
    uint32_t label = alien_faction(v->faction)
        ? (atrocities ? 0x688d20 : 0x688d28)
        : (atrocities ? 0x688d40 : 0x688d48);
    int answer = game_popp(*game_script_file, (char *)game_at(label), 0,
                           (char *)game_at(alien_faction(v->faction) ? 0x688d10 : 0x688d30), 0);

    if (!answer) {
        unlock_veh();
        return;
    }
    if (game_net_daemon_add_global(game_at(NET_DAEMON))) return;
    if (*word_at(NET_GAME)) {
        game_message_veh(0x2409, veh, base, 0);
        game_net_await_exec(game_at(NET_DAEMON), 1);
        return;
    }
    action_oblit(veh, base);
}

// give_veh (0x4d26a0, Ctrl+Shift+U): the unit handed to the faction whose territory it stands in, once that faction
// is known (the diplomacy word's bits 0x8 met and 0x10 clear; the unit's own faction, or none, or an unknown faction,
// goes on to the checks of the unit itself: a basic design may only be given when its weapon is psi — a negative
// offense — or it is the probe team, the fifteenth design). An air unit may not stand just anywhere (a faction's base
// or an airbase, else the message). The leader of the faction that would take it and the unit are named, and the
// question asked — one form for the psi and probe units, another with the unit's kind for the rest; the answer 2
// leaves the unit where it is (given to no one). A network game sends the message instead of the game's own give, and
// neither path releases the daemon's lock (the original does not either).
static void UI_THIS console_give_veh(struct game_console *c, int veh) {
    if (game_net_lock_veh(game_at(NET_DAEMON), &veh, 4, -1, -1, 0)) return;
    struct veh *v = &game_vehs[veh];
    int x = v->x, y = v->y, whose = *word_at(0x939284);
    if (v->faction != whose) {
        unlock_veh();
        return;
    }
    int other = game_whose_territory(whose, x, y, 0, 0);
    if (other == c->player || other < 0) goto checks;
    uint32_t diplo = game_factions[c->player].diplo_status[other];
    if (!(diplo & 0x8)) goto checks;
    if (!(diplo & 0x10)) goto leader;
checks:
    if (v->proto >= 0x40) goto refuse;
    if (game_weapons[game_protos[v->proto].weapon].offense >= 0 && v->proto != 0xf) goto refuse;
    other = 0;
leader:;
    int triad = game_chassis[game_protos[game_vehs[veh].proto].chassis].triad;
    if (triad == 2) {
        struct map_tile *sq = &(*game_map)[(*word_at(0x68faf0) * y + (x >> 1))];
        int owner = (sq->bits & 1) ? sq->owner_site & 0xf : 0xf;
        if (!(owner < 8 && owner >= 0) && !(sq->bits & 0x40000)) {
            unlock_veh();
            netmsg(0x6887ec);
            return;
        }
    }
    // the leader of the faction that would take it, then the unit, for the question's words
    uint8_t *fd = (uint8_t *)&game_faction_defs[other];
    *(uint32_t *)game_at(0x9bbfec) = *(uint32_t *)(fd + 0x2fc);
    *(uint32_t *)game_at(0x9bbff0) = *(uint32_t *)(fd + 0x300);
    game_parse_says(0, (char *)(fd + 0x2e4), -1, -1);
    game_parse_says(1, (char *)&game_protos[game_vehs[veh].proto], -1, -1);
    int answer;
    if (game_vehs[veh].proto < 0x40
        && (game_weapons[game_protos[game_vehs[veh].proto].weapon].offense < 0 || game_vehs[veh].proto == 0xf)) {
        // a psi or probe unit
        if (other) {
            answer = game_popp(*game_script_file, (char *)game_at(0x688808), 0, (char *)game_at(0x6887f8), 0);
            if (!answer) {
                unlock_veh();
                return;
            }
            if (answer == 2) other = 0;
        } else {
            answer = game_popp(*game_script_file, (char *)game_at(0x688824), 0, (char *)game_at(0x688814), 0);
            if (!answer) {
                unlock_veh();
                return;
            }
        }
    } else {
        uint32_t label = alien_faction(c->player)
            ? (triad == 2 ? 0x688830 : triad == 1 ? 0x688840 : 0x688850)
            : (triad == 2 ? 0x688868 : triad == 1 ? 0x688874 : 0x688884);
        answer = game_popp(*game_script_file, (char *)game_at(alien_faction(c->player) ? 0x688860 : 0x688890), 0,
                           (char *)game_at(label), 0);
        if (!answer) {
            unlock_veh();
            return;
        }
    }
    if (*word_at(NET_GAME)) {
        game_message_veh(0x2416, veh, other, 0);
        game_net_await_exec(game_at(NET_DAEMON), 1);
        return;
    }
    ((void (*)(int, int))game_at(0x4cede0))(veh, other);
    return;
refuse:
    unlock_veh();
    netmsg(0x6887e0);
}

// unload (0x4d04e0, u; NOT HOOKED, see the header): the units carried set down. A unit with no cargo and no carrier
// ability (0x80) does nothing. The stack under the carrier is walked: a unit on board (order 1) is taken off it, and
// one of the carrier's own medium wakes and is made the selected unit (set_move) when it has not moved; the message
// says when nothing could be unloaded.
static void UI_THIS console_unload(struct game_console *c, int veh) {
    if (lock_veh(&veh)) return;
    if (!game_veh_cargo(veh) && !game_has_abil(game_vehs[veh].proto, 0x80)) {
        unlock_veh();
        return;
    }
    int medium = game_has_abil(game_vehs[veh].proto, 0x80) ? 2 : 0;
    int v = veh;
    if (v >= 0)
        while (game_vehs[v].next_in_stack >= 0) v = game_vehs[v].next_in_stack;
    int found = 0;
    for (; v >= 0; v = game_vehs[v].prev_in_stack) {
        if (game_vehs[v].order == 1) {
            game_vehs[v].order = 0;
            game_synch_veh(v);
        }
        if (veh_triad(v) == medium) {
            found |= 1;
            if (veh_unmoved(v) && !game_vehs[v].order) {
                console()->veh = v;
                found |= 2;
            }
        }
    }
    unlock_veh();
    if (!found) {
        netmsg(0x688568);
        return;
    }
    if (!(found & 2)) {
        netmsg(0x688574);
        return;
    }
    c->turn_state = 0;
    console_set_move(c, 1);
}

// ---- Hooks ----------------------------------------------------------------------------------------------------

static const struct hook console_hooks[] = {
    UI_HOOK(0x50f460, console_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xe5, 0xd2, 0x65, 0x00),  // push ebp; mov ebp, esp; push -1; push handler
    UI_HOOK(0x51d7d0, console_close, 0x56, 0x57, 0x8b, 0xf1, 0x33, 0xff),                         // push esi; push edi; mov esi, ecx; xor edi, edi
    UI_HOOK_CALL(0x51d890, console_init, 0x53, 0x56, 0x8b, 0xf1, 0xe8, 0x37, 0xff, 0xff, 0xff),    // push ebx; push esi; mov esi, ecx; call close
    UI_HOOK(0x51d720, console_menu_daemon, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),                   // push ebp; mov ebp, esp; mov eax, [ebp+8]
    UI_HOOK(0x5150d0, console_proc_zoom_key, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),  // push ebp; mov ebp, esp; sub esp, 16
    UI_HOOK(0x510490, console_cursor_on_2, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c, 0x53),           // ...; mov eax, [ebp+12]; push ebx
    UI_HOOK(0x5105c0, console_selecting, 0x55, 0x8b, 0xec, 0x53, 0x56, 0x8b, 0xf1),             // ...; push ebx; push esi; mov esi, ecx
    UI_HOOK(0x5107e0, console_selected, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x81, 0x10, 0x3d, 0x02, 0x00),  // ...; push ecx; mov eax, [ecx+0x23d10]
    UI_HOOK(0x510ce0, console_ready_search_entry, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x1c),          // ...; sub esp, 28
    UI_HOOK(0x510f50, console_ready, 0x55, 0x8b, 0xec, 0x51, 0x56, 0x57),                       // ...; push ecx; push esi; push edi
    UI_HOOK(0x511520, console_set_move, 0x55, 0x8b, 0xec, 0x51, 0xa1, 0x60, 0xf6, 0x93, 0x00),  // ...; push ecx; mov eax, [0x93f660]
    UI_HOOK(0x4d24c0, console_hold, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),                        // ...; sub esp, 8
    UI_HOOK(0x4d2220, console_sentry, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x55, 0x08),                // ...; push ecx; mov edx, [ebp+8]
    UI_HOOK(0x4d7ee0, console_set_patrol, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),                  // ...; mov eax, [ebp+8]
    UI_HOOK(0x4d7de0, console_go_home, 0x55, 0x8b, 0xec, 0x53, 0x56, 0x6a, 0x00),               // ...; push ebx; push esi; push 0
    UI_HOOK(0x5109b0, console_cursor_next, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c, 0x53),  // ...; mov eax, [ebp+12]; push ebx
    UI_HOOK(0x5108a0, console_focus, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),  // ...; sub esp, 8
    UI_HOOK(0x514880, console_update_data, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xb9, 0xa0, 0xd2, 0x7a, 0x00),  // ...; mov eax, [ebp+8]; mov ecx, InfoWin
    UI_HOOK(0x4d04a0, console_wait, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x56),  // ...; mov eax, [ebp+8]; push esi
    UI_HOOK(0x4d7be0, console_road_to, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x56),              // ...; mov eax, [ebp+8]; push esi
    UI_HOOK(0x4d7cf0, console_designate, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x8d, 0x0c, 0x40),  // ...; lea ecx,[eax+eax*2]
    UI_HOOK(0x4d8a70, console_automate, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x53, 0x8b, 0x5d, 0x0c),  // ...; mov ebx,[ebp+12]
    UI_HOOK(0x4d8fa0, console_convoy, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x18, 0x6a, 0x00, 0x6a, 0xff),  // ...; sub esp,24; push 0; push -1
    UI_HOOK(0x4d9170, console_arty, 0x55, 0x8b, 0xec, 0x51, 0x56, 0x57, 0x8b, 0x7d, 0x08),    // ...; push ecx; push esi; push edi; mov edi,[ebp+8]
    UI_HOOK(0x4d2ac0, console_disband, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x08, 0x53, 0x56, 0x8b, 0xf1),  // ...; mov esi,ecx
    UI_HOOK(0x4d2de0, console_disband_2, 0x55, 0x8b, 0xec, 0x53, 0x56, 0x8b, 0x75, 0x0c),     // ...; mov esi,[ebp+12]
    UI_HOOK(0x4d5d30, console_oblit, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x33, 0xd2),         // ...; xor edx,edx
    UI_HOOK(0x4d26a0, console_give_veh, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56, 0x57, 0x6a, 0x00),  // ...; push 0
    // NOT HOOKED (written; no plant showed in a scene, see the header):
    // UI_HOOK(0x515400, console_center, 0xa1, 0xb8, 0x92, 0x93, 0x00, 0x6a, 0x01),    // mov eax, [0x9392b8]; push 1
    // UI_HOOK(0x515450, console_survey, 0x8b, 0x81, 0x00, 0x3c, 0x02, 0x00, 0x56),    // mov eax, [ecx+0x23c00]; push esi
    // UI_HOOK(0x515600, console_base_names, 0xa1, 0x94, 0x64, 0x9a, 0x00, 0xf6, 0xc4, 0x10),  // mov eax, [0x9a6494]; test ah, 0x10
    // UI_HOOK(0x515640, console_toggle_flatten, 0xa1, 0x94, 0x64, 0x9a, 0x00, 0x68, 0x09, 0x02),  // mov eax, [0x9a6494]; push 0x209
    // UI_HOOK(0x5156a0, console_toggle_grid, 0xa1, 0x90, 0x64, 0x9a, 0x00, 0x68, 0x0a, 0x02),     // mov eax, [0x9a6490]; push 0x20a
    // UI_HOOK(0x5156f0, console_toggle_base_grid, 0xa1, 0x90, 0x64, 0x9a, 0x00, 0x68, 0x0b, 0x02),  // mov eax, [0x9a6490]; push 0x20b
    // UI_HOOK(0x515740, console_toggle_dest, 0xa1, 0x3c, 0x3c, 0x7d, 0x00, 0x6a, 0x01),  // mov eax, [0x7d3c3c]; push 1
    // UI_HOOK(0x515ef0, console_toggle_patrol, 0xa1, 0x3c, 0x3c, 0x7d, 0x00, 0x56, 0x57),  // mov eax, [0x7d3c3c]; push esi; push edi
    // UI_HOOK(0x510a60, console_prev_cursor, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),          // push esi; mov esi, ecx; push edi; xor edi, edi
    // UI_HOOK(0x510b70, console_next_cursor, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    // UI_HOOK(0x510400, console_cursor_on, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x8b, 0x5d, 0x08),         // ...; push ecx; push ebx; mov ebx, [ebp+8]
    // UI_HOOK(0x510520, console_cursor_off, 0x56, 0x57, 0xc7, 0x81, 0x10, 0x3d, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00),  // push esi; push edi; mov [ecx+0x23d10], 0
    // UI_HOOK(0x5148b0, console_move_cursor, 0x55, 0x8b, 0xec, 0x8b, 0x15, 0xb8, 0x92, 0x93, 0x00),  // ...; mov edx, [0x9392b8]
    // UI_HOOK(0x4d8f40, console_explore, 0x55, 0x8b, 0xec, 0x6a, 0x00, 0x6a, 0xff),               // ...; push 0; push -1
    // UI_HOOK(0x510c90, console_cursor_to, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1, 0x33, 0xc0),  // ...; push esi; mov esi, ecx; xor eax, eax
    // UI_HOOK(0x511480, console_set_view, 0x55, 0x8b, 0xec, 0xa1, 0x88, 0x92, 0x93, 0x00),  // ...; mov eax, [0x939288]
    // UI_HOOK(0x5147e0, console_set_cursor, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c, 0x56),  // ...; mov eax, [ebp+12]; push esi
    // UI_HOOK(0x4d0450, console_skip, 0x55, 0x8b, 0xec, 0x56, 0x57, 0x8b, 0x7d, 0x08),  // ...; push esi; push edi; mov edi, [ebp+8]
};

// Written but not hooked (kept compiled; see the header).
void *console_unhooked[] = {(void *)console_menu_update, (void *)console_reset_rect, (void *)console_clear_group,
                            (void *)console_set_preferences, (void *)console_set_adv_preferences, (void *)console_set_auto_preferences,
                            (void *)console_set_base_preferences, (void *)console_set_av_preferences, (void *)console_set_map_preferences,
                            (void *)console_desktop_again, (void *)console_survey2, (void *)console_menu_detail,
                            (void *)console_menu_simple, (void *)console_base_me, (void *)console_on_sys_close,
                            (void *)console_center, (void *)console_survey, (void *)console_base_names, (void *)console_toggle_flatten,
                            (void *)console_toggle_grid, (void *)console_toggle_base_grid, (void *)console_toggle_dest,
                            (void *)console_toggle_patrol, (void *)console_prev_cursor, (void *)console_next_cursor,
                            (void *)console_cursor_to, (void *)console_set_view, (void *)console_set_cursor, (void *)console_skip,
                            (void *)console_cursor_on, (void *)console_cursor_off, (void *)console_move_cursor,
                            (void *)console_explore, (void *)console_unload};

struct hook_module console_module = {"console", console_hooks, UI_HOOK_COUNT(console_hooks), NULL, NULL, -1};
