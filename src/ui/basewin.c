// The base screen, the game's BaseWin: the window a base is managed in (its map of worked squares, citizens, production and queue,
// facilities, the units it supports and those inside it, the energy allocation, the governor, and so on). It is one global object
// (0x6a7628, 0x47838 bytes) built by a static initializer (0x4083b0) and destroyed by an atexit handler (0x4083d0, a jump to the
// destructor), with the Win base, its Buffer, and a sub interface at 0xa14 that makes the main screen send its clicks and moves here.
// It holds the production picker (src/ui/prodpicker.c) at 0xa1c, a second GraphicWin, sprites, 22 FlatButtons and one more (the alien
// factions' replacement for button 16), a Time, the 3-D model viewer, a map view of the base's surroundings (0x1e674, 0x22480 bytes), the
// panels' rectangles and numbers, a Font, two Spots, a Buffer and three Scrolls.
//
// SURVEY (phase 1; the full table, with callers, is in the scratch notes basewin/xref.txt). Window vtable 0x66a40c (byte offsets): 0x00
// scalar destructor 0x4213d0, 0x04 show, 0x08 hide, 0x0c GraphicWin_resize, 0x30 on_redraw, 0x40 GraphicWin_on_mouse_move, 0x44
// on_mouse_move, 0x48 on_mouse_leave, 0x4c on_left_click, 0x50 on_left_down, 0x54 on_left_up, 0x58 on_right_click, 0x64 on_key_click,
// 0x70 on_left_double_click, 0xb0 on_button_clicked, 0xb4 on_button_toggled, 0xc0 on_scrolled, 0xc4 on_scrolling, 0xe4/0xe8 Win's
// set/release modal, 0xf8 GraphicWin_redraw. Buffer vtable 0x66a404 (slot 0: operator_delete 0x421810). Sub interface vtable 0x66a3b8
// (17 slots): on_status, scrolled, scrolling, left click, right click, left down, left up, right down, mouse move, mouse leave,
// selected, left and right double click, button clicked, (0x38 a base no-op), button toggled. The constructor first sets the sub
// interface's base vtable 0x66a6e4. The timer callback (0x41af40, a lone ret) is the one function pointer the class hands the game
// (init pushes it).
//
// The class (0x408470 .. 0x421810, about 130 functions counting the ones Thinker leaves unnamed; 92 named BaseWin_* in Thinker, about
// 95 KB) falls into these groups, in the proposed order of work:
//   1. Life cycle and dispatch (this phase): ctor, dtor, scalar dtor, operator_delete, close, show, hide, on_status, on_redraw, the
//      thin window handlers (key, left/right/double click, mouse leave, scrolled, scrolling, button toggled, timer) and the sub
//      interface's thin handlers (scrolled, scrolling, left/right/double clicks, right down, selected, button clicked/toggled), UNK5.
//   2. init (0x41e8d0, 8560 bytes: the layout of every panel, the buttons, the scrolls) and on_nc_hittest, update_gov_buttons.
//   3. Drawing, panel by panel: draw_production, draw_queue, draw_info, draw_misc, draw_farm (pfncDrawCityMap), draw_pop,
//      draw_facilities, draw_commerce, draw_nutrients, draw_energy_alloc, draw_expenses (5.8 KB), draw_supported, draw_garrison,
//      draw_flash, draw_psych/psych_row, draw_support, and their unnamed helpers (0x408880, 0x408c70, 0x40c2a0, 0x40c680,
//      0x40cef0, 0x40d840, 0x40d8b0, 0x40e670, 0x40ed60, 0x40f2a0, 0x410100, 0x4101c0, 0x4115d0, 0x4115f0, 0x411be0, 0x412170,
//      0x412470, 0x414150, 0x414180, 0x4142c0, 0x415620, 0x415b00).
//   4. Input: click, iface_click, on_mouse_move, on_iface_mouse_move/leave, on_left_up/down, on_iface_left_up/down, farm_click,
//      pop_click, garrison_click (3.9 KB), facilities_click, queue_click, farm_get, bubble_me_elmo2(_2), on_button_clicked.
//   5. The production queue and actions: production (3.5 KB), add_queue, delete_queue, hurry (3.2 KB), governor, gov_on,
//      gov_activate, recompute, rename, prev, next, exit, nerve_staple, zoom, soft_zoom, focus, base_killed, check_base/loc/veh,
//      and the unnamed 0x416740, 0x417de0, 0x418630, 0x418b20, 0x419b50, 0x419bb0, 0x41a650, 0x41a840, 0x41d7d0, 0x41d8b0.
//   6. The scenario editor's base editor: base_editor (3.4 KB), base_editor_fac, _proj, _copy and helpers (0x41b620, 0x41b680,
//      0x41ba00, 0x41c670, 0x4216f0).
// Outside callers: the static initializer (ctor), the atexit handler (dtor), 0x58ee.. (init, close), the world map and the
// console (zoom, soft_zoom, focus, check_*, the governor's and production's entry points), and draw_farm from the interface
// (0x4bae86 on). prodpicker.c, statuswin.c and tutwin.c read the object by address.
//
// STATUS (phase 1). Every function below is written; only those a planted wrong value showed in a snap of
// tests/scenes/basewin.scene are hooked, the rest are commented out in the table with the reason. Hooked and caught: the
// constructor (its run crashes before the screen opens), show, on_status (its showing half: a button left hidden), on_redraw (a
// panel left undrawn), on_left_click and on_right_click (a click moved or dropped on the map of worked squares), the sub
// interface's left click (the queue's line no longer opens the picker) and right click (the help bubble of the units supported
// doesn't come up). Not caught, so unhooked: hide and on_status's hiding half (the hiding plants changed nothing: Escape closes the
// screen by another path, BaseWin_exit, phase 5, and the buttons are hidden with the window), on_key_click (Escape doesn't reach
// it), on_left_double_click (the double click on a square looks the same without it), and the functions no scene step reaches yet
// (the destructors, close, the timer callback, UNK5, mouse leave, the Scrolls' handlers, the toggles, the sub interface's double
// clicks and button handlers). on_status is hooked whole on the strength of its showing half.
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=basewin gives the functions
// rebuilt so far back. The object keeps the original's layout (basewin.h), the toolkit is called directly, and what is not
// rebuilt yet (the drawing, the click handlers, the production picker's life cycle, the map view) is called at the original's
// address through game_basewin_* pointers, so it reaches whichever code is there.
//
// Differences from the original that can't be seen: the exception frames are not reproduced; the destructor's inlined copies of the
// production picker's, the map view's and the Scrolls' destructors are calls of those destructors (the same calls in the same order);
// the vector constructors and destructors of the sprite and button arrays are loops.
// Differences from OpenSMACX/Thinker: they have none of these functions' bodies; the names are Thinker's.
#include "basewin.h"

#include <stddef.h>
#include <stdint.h>

#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/scroll.h"
#include "../engine/sprite.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- Pure helpers ------------------------------------------------------------------------------------------------------------

int basewin_status_shows(int i, int alien_faction, int editor_mode) {
    if (i == BW_BUTTON_ALIEN_SWAP && alien_faction) return BW_SHOW_ALIEN;
    if (i == BW_BUTTON_EDITOR && !editor_mode) return BW_SHOW_NONE;
    return BW_SHOW_BUTTON;
}

int basewin_tab_button_state(int button, int tab) {
    switch (button) {
    case BW_TAB_BUTTON_0: return tab == 0;
    case BW_TAB_BUTTON_1: return tab == 1;
    case BW_TAB_BUTTON_2: return tab == 2;
    default: return 0;
    }
}

// ---- The object and the game's data it reads ---------------------------------------------------------------------------------

enum { BASEWIN_BASE = 0x6a7628 };
enum { VTABLE_WIN = 0x66a40c, VTABLE_BUF = 0x66a404, VTABLE_IFACE = 0x66a3b8, VTABLE_IFACE_BASE = 0x66a6e4 };
// The window's vtable slots it calls (byte offsets), and a button's.
enum { VT_ON_REDRAW = 0x30, VT_BUTTON_CLICKED = 0xb0, VT_BUTTON_TOGGLED = 0xb4, VT_SCROLLED = 0xc0, VT_SHOW = 0x4, VT_HIDE = 0x8 };
enum {
    MAIN_WIN = 0x7ae820,       // the main interface's window
    MODE_TABLE = 0x7ae778,     // a word by the interface's mode: 3 while the base screen is the screen shown
    MODE_INDEX = 0x7d392c,
    CONSOLE = 0x939444,        // the console, which takes the screen's keys
    WORLD_WINS = 0x8e9f60,
    SOUND = 0x6eee68,          // the music player; its Wave is played and faded with the screen
    CLOSE_WAVE = 0x74d960,     // the sound of the screen closing
    SOUND_FLAGS = 0x9a6490,    // the preferences; 0x400 is the base screen's music
    AMBIENCE_OPEN = 0xcd,
    AMBIENCE_CLOSE = 0xce,
};
enum { MODE_BASE = 3, PREF_BASE_MUSIC = 0x400, STATE_EDITOR = 0x40, RULE_ALIEN = 0x80 };

static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static struct game_basewin *from_iface(void *iface) {
    return (struct game_basewin *)((uint8_t *)iface - offsetof(struct game_basewin, iface_vtable));
}
static void *main_win(void) { return game_at(MAIN_WIN); }
static struct game_win *panel_win(struct game_basewin *bw) { return (struct game_win *)bw->panel_win; }
static struct game_scroll *scroll(struct game_basewin *bw, int i) { return (struct game_scroll *)bw->scroll[i]; }
static void vshow(void *w, int flags) { UI_VCALL(void(UI_THIS *)(void *, int), w, VT_SHOW, flags); }
static void vhide(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_HIDE); }

// ---- Construction ------------------------------------------------------------------------------------------------------------

static void *UI_THIS basewin_ctor(struct game_basewin *bw) {
    graphic_win_ctor(&bw->win);
    bw->iface_vtable = (void **)(uintptr_t)game_va(VTABLE_IFACE_BASE);
    game_basewin_prodpicker_ctor(bw->prodpicker);
    graphic_win_ctor(panel_win(bw));
    for (int i = 0; i < 2; i++) sprite_ctor(&bw->sprite_a[i]);
    for (int i = 0; i < 2; i++) sprite_ctor(&bw->sprite_b[i]);
    for (int i = 0; i < 2; i++) sprite_ctor(&bw->sprite_c[i]);
    sprite_ctor(&bw->sprite_d);
    sprite_ctor(&bw->sprite_e);
    sprite_ctor(&bw->sprite_f);
    for (int i = 0; i < 3; i++) sprite_ctor(&bw->sprite_g[i]);
    flat_button_ctor(&bw->alien_button);
    for (int i = 0; i < 42; i++) sprite_ctor(&bw->sprite_h[i]);
    for (int i = 0; i < 7; i++) sprite_ctor(&bw->sprite_i[i]);
    buffer_ctor(&bw->buffer_a);
    for (int i = 0; i < BW_BUTTONS; i++) flat_button_ctor(&bw->button[i]);
    time_ctor(&bw->timer);
    game_model_ctor(bw->model);
    game_basewin_render_ctor(bw->render, 1);
    font_ctor(&bw->font);
    spot_ctor(&bw->spot_a);
    spot_ctor(&bw->spot_b);
    buffer_ctor(&bw->buffer_b);
    for (int i = 0; i < BW_SCROLLS; i++) scroll_ctor(scroll(bw, i));
    bw->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    bw->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    bw->iface_vtable = (void **)(uintptr_t)game_va(VTABLE_IFACE);
    return bw;
}

// The parts unbuilt in the reverse order: the Scrolls, the Buffer, the Spots, the Font, the map view (its MapWin, then that as a
// GraphicWin), the model, the Time, the buttons, the sprites, the alien button, the second GraphicWin, the production picker, and
// the window.
static void UI_THIS basewin_dtor(struct game_basewin *bw) {
    bw->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    bw->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    bw->iface_vtable = (void **)(uintptr_t)game_va(VTABLE_IFACE);
    for (int i = BW_SCROLLS - 1; i >= 0; i--) scroll_dtor(scroll(bw, i));
    buffer_dtor(&bw->buffer_b);
    spot_dtor(&bw->spot_b);
    spot_dtor(&bw->spot_a);
    font_dtor(&bw->font);
    struct game_win *map = (struct game_win *)(bw->render + BW_RENDER_MAPWIN);
    game_basewin_mapwin_dtor(map);
    graphic_win_dtor(map);
    game_model_close(bw->model);
    time_dtor(&bw->timer);
    for (int i = BW_BUTTONS - 1; i >= 0; i--) flat_button_dtor(&bw->button[i]);
    buffer_dtor(&bw->buffer_a);
    for (int i = 6; i >= 0; i--) sprite_close(&bw->sprite_i[i]);
    for (int i = 41; i >= 0; i--) sprite_close(&bw->sprite_h[i]);
    flat_button_dtor(&bw->alien_button);
    for (int i = 2; i >= 0; i--) sprite_close(&bw->sprite_g[i]);
    sprite_close(&bw->sprite_f);
    sprite_close(&bw->sprite_e);
    sprite_close(&bw->sprite_d);
    for (int i = 1; i >= 0; i--) sprite_close(&bw->sprite_c[i]);
    for (int i = 1; i >= 0; i--) sprite_close(&bw->sprite_b[i]);
    for (int i = 1; i >= 0; i--) sprite_close(&bw->sprite_a[i]);
    graphic_win_dtor(panel_win(bw));
    game_basewin_prodpicker_dtor(bw->prodpicker);
    graphic_win_dtor(&bw->win);
}

static void *UI_THIS basewin_scalar_dtor(struct game_basewin *bw, int flags) {
    basewin_dtor(bw);
    if (flags & 1) game_free(bw);
    return bw;
}

// The Buffer's deleting destructor: the Buffer is the window's second part.
static void *UI_THIS basewin_operator_delete(struct game_buffer *buf, int flags) {
    return basewin_scalar_dtor((struct game_basewin *)((uint8_t *)buf - offsetof(struct game_basewin, buf)), flags);
}

// Called by the game's set-up and reload around init; the original's does nothing.
static void UI_THIS basewin_close(struct game_basewin *bw) { (void)bw; }

// The timer callback init hands the game, and UNK5: both do nothing.
static void UI_CDECL basewin_timer_callback(void) {}
static void UI_THIS basewin_unk5(struct game_basewin *bw, int a) { (void)bw, (void)a; }

// ---- Showing and hiding ------------------------------------------------------------------------------------------------------

// Show and hide take the screen's interface mode, which brings the sub interface's on_status.
static void UI_THIS basewin_show(struct game_basewin *bw, int unused) {
    (void)unused;
    if (!win_is_visible(&bw->win)) game_set_iface_mode(&bw->iface_vtable);
}

static void UI_THIS basewin_hide(struct game_basewin *bw) {
    if (win_is_visible(&bw->win)) game_release_iface_mode(&bw->iface_vtable);
}

// The sub interface is shown: the world's windows hidden, the screen drawn, its 22 buttons shown (an alien faction's base shows its
// own button in the place of button 16, and button 21 is shown only in the scenario editor's mode), the main window brought up to
// date, the base music started, the window slid in and shown; or hidden: the buttons and the second Scroll hidden, the closing
// sound, the window slid away.
static void UI_THIS basewin_on_status(void *iface, int shown) {
    struct game_basewin *bw = from_iface(iface);
    if (shown) {
        game_worldwin_hide_all(game_at(WORLD_WINS));
        UI_VCALL(void(UI_THIS *)(void *), bw, VT_ON_REDRAW);
        int alien = (game_faction_defs[game_bases[bw->base_id].faction].rule_flags & RULE_ALIEN) != 0;
        for (int i = 0; i < BW_BUTTONS; i++) {
            switch (basewin_status_shows(i, alien, (*game_state & STATE_EDITOR) != 0)) {
            case BW_SHOW_ALIEN: vshow(&bw->alien_button, 4); break;
            case BW_SHOW_BUTTON: vshow(&bw->button[i], 4); break;
            default: break;
            }
        }
        graphic_win_update_3(main_win(), 0);
        bw->hover = -1;
        if (word(SOUND_FLAGS) & PREF_BASE_MUSIC && !game_wave_is_playing(game_at(SOUND))) game_wave_play(game_at(SOUND));
        game_ambience(AMBIENCE_OPEN);
        game_do_all_draws();
        game_slide_show(bw, 0);
        game_win_show(bw, 3);
        if (word(SOUND_FLAGS) & PREF_BASE_MUSIC) game_sound_fade_all(game_at(SOUND));
    } else {
        for (int i = 0; i < BW_BUTTONS; i++) {
            if (i == BW_BUTTON_ALIEN_SWAP) vhide(&bw->alien_button);
            vhide(&bw->button[i]);
        }
        vhide(scroll(bw, 1));
        game_ambience(AMBIENCE_CLOSE);
        game_wave_play(game_at(CLOSE_WAVE));
        game_slide_hide(bw, 0);
        game_win_hide(bw);
        game_do_all_draws();
    }
}

// ---- Drawing -----------------------------------------------------------------------------------------------------------------

// While the base screen is the interface's mode: the main window's background put back, the governor's buttons brought up to date,
// the resource panel's three tab buttons set for the tab shown, every panel drawn, and the window and the main window put on screen.
static void UI_THIS basewin_on_redraw(struct game_basewin *bw) {
    if (((int32_t *)game_at(MODE_TABLE))[word(MODE_INDEX)] != MODE_BASE) return;
    game_main_interface_restore_back(main_win(), 1);
    game_basewin_update_gov_buttons(bw);
    static const int tabs[] = {BW_TAB_BUTTON_0, BW_TAB_BUTTON_1, BW_TAB_BUTTON_2};
    for (int i = 0; i < 3; i++) button_set(&bw->button[tabs[i]].base, basewin_tab_button_state(tabs[i], bw->res_tab));
    game_basewin_draw_production(bw, 0);
    game_basewin_draw_expenses(bw, 0);
    game_basewin_draw_queue(bw, 0);
    game_basewin_draw_info(bw, 0);
    game_basewin_draw_misc(bw, 0);
    game_basewin_draw_farm(bw, 0);
    game_basewin_draw_pop(bw, 0);
    game_basewin_draw_facilities(bw, 0);
    game_basewin_draw_commerce(bw, 0);
    game_basewin_draw_nutrients(bw, 0);
    game_basewin_draw_supported(bw, 0);
    game_basewin_draw_garrison(bw, 0);
    graphic_win_soft_update_2(&bw->win);
    graphic_win_soft_update_2(main_win());
}

// ---- The window's input ------------------------------------------------------------------------------------------------------

// The screen's keys are the console's.
static int UI_THIS basewin_on_key_click(struct game_basewin *bw, int key, int aux) {
    (void)bw;
    return ((int(UI_THIS *)(void *, int, int))game_console_on_key_click)(game_at(CONSOLE), key, aux);
}

static void UI_THIS basewin_on_left_click(struct game_basewin *bw, int x, int y) { game_basewin_click(bw, x, y, 0, 0); }
static void UI_THIS basewin_on_right_click(struct game_basewin *bw, int x, int y) { game_basewin_click(bw, x, y, 1, 0); }
static void UI_THIS basewin_on_left_double_click(struct game_basewin *bw, int x, int y) { game_basewin_click(bw, x, y, 0, 1); }

// The mouse left the window: the help bubble taken away (twice, as the original does).
static void UI_THIS basewin_on_mouse_leave(struct game_basewin *bw, int x, int y) {
    (void)bw, (void)x, (void)y;
    game_win_clear_bubble();
    game_win_clear_bubble();
}

// The facility list's Scroll (id 1) moved: the list's first line kept and the list drawn again.
static void UI_THIS basewin_on_scrolled(struct game_basewin *bw, int id, int pos) {
    if (id != 1) return;
    bw->facility_scroll = pos;
    game_basewin_draw_facilities(bw, 1);
}

static void UI_THIS basewin_on_scrolling(struct game_basewin *bw, int id, int pos) {
    UI_VCALL(void(UI_THIS *)(void *, int, int), bw, VT_SCROLLED, id, pos);
}

static void UI_THIS basewin_on_button_toggled(struct game_basewin *bw, int a, int b) { (void)bw, (void)a, (void)b; }

// ---- The sub interface's input (this is the sub interface, 0xa14 into the window) ----------------------------------------------

// The supported units' Scroll (id 2) moved: their first kept and the panel drawn again.
static void UI_THIS basewin_iface_scrolled(void *iface, int id, int pos) {
    if (id != 2) return;
    struct game_basewin *bw = from_iface(iface);
    bw->support_scroll = pos;
    game_basewin_draw_supported(bw, 1);
}

// Passed to the sub interface's own scrolled (its slot 4).
static void UI_THIS basewin_iface_scrolling(void *iface, int id, int pos) { UI_VCALL(void(UI_THIS *)(void *, int, int), iface, 0x4, id, pos); }

static void UI_THIS basewin_iface_left_click(void *iface, int x, int y) { game_basewin_iface_click(from_iface(iface), x, y, 0, 0); }
static void UI_THIS basewin_iface_right_click(void *iface, int x, int y) { game_basewin_iface_click(from_iface(iface), x, y, 1, 0); }
static void UI_THIS basewin_iface_left_double_click(void *iface, int x, int y) { game_basewin_iface_click(from_iface(iface), x, y, 0, 1); }
static void UI_THIS basewin_iface_right_double_click(void *iface, int x, int y) { game_basewin_iface_click(from_iface(iface), x, y, 1, 1); }
static void UI_THIS basewin_iface_nothing_2(void *iface, int a, int b) { (void)iface, (void)a, (void)b; }

// A button on the main screen's panel was clicked or toggled: the window's own handlers take it.
static void UI_THIS basewin_iface_button_clicked(void *iface, int id) {
    struct game_basewin *bw = from_iface(iface);
    UI_VCALL(void(UI_THIS *)(void *, int), bw, VT_BUTTON_CLICKED, id);
}

static void UI_THIS basewin_iface_button_toggled(void *iface, int a, int b) {
    struct game_basewin *bw = from_iface(iface);
    UI_VCALL(void(UI_THIS *)(void *, int, int), bw, VT_BUTTON_TOGGLED, a, b);
}

// ---- Hooks -------------------------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec              // push ebp; mov ebp, esp
#define SEH_PROLOGUE PROLOGUE, 0x6a, 0xff, 0x68  // ...; push -1; push the handler
#define LONE_RET 0xc3, 0x90, 0x90, 0x90, 0x90
#define RET4 0xc2, 0x04, 0x00, 0x90, 0x90
#define RET8 0xc2, 0x08, 0x00, 0x90, 0x90
// The four thin click handlers: x and y loaded, then the flags pushed (0x6a 0x00 or 0x6a 0x01).
#define CLICK_ARGS 0x8b, 0x45, 0x0c, 0x8b, 0x55, 0x08

// The functions written but not hooked yet (commented out in the table: no plant in them was caught by a scene, see STATUS at
// the top), kept referenced so that they compile.
static void *const basewin_unhooked[] __attribute__((unused)) = {
    (void *)basewin_close,
    (void *)basewin_unk5,
    (void *)basewin_timer_callback,
    (void *)basewin_on_key_click,
    (void *)basewin_on_left_double_click,
    (void *)basewin_on_mouse_leave,
    (void *)basewin_on_scrolled,
    (void *)basewin_on_scrolling,
    (void *)basewin_on_button_toggled,
    (void *)basewin_iface_scrolled,
    (void *)basewin_iface_scrolling,
    (void *)basewin_iface_nothing_2,
    (void *)basewin_iface_left_double_click,
    (void *)basewin_iface_right_double_click,
    (void *)basewin_iface_button_clicked,
    (void *)basewin_iface_button_toggled,
    (void *)basewin_hide,
    (void *)basewin_dtor,
    (void *)basewin_scalar_dtor,
    (void *)basewin_operator_delete,
};

// The entries commented out are written but not verified yet (see STATUS at the top).
static const struct hook basewin_hooks[] = {
    UI_HOOK(0x408490, basewin_ctor, SEH_PROLOGUE, 0x5d, 0x15, 0x65, 0x00),
    // UI_HOOK(0x408710, basewin_close, LONE_RET),
    // UI_HOOK(0x41a610, basewin_unk5, RET4),
    // UI_HOOK(0x41af40, basewin_timer_callback, LONE_RET),
    // UI_HOOK(0x41af50, basewin_on_key_click, PROLOGUE, 0x8b, 0x45, 0x0c, 0x8b, 0x4d, 0x08),
    UI_HOOK(0x41af70, basewin_on_left_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x00, 0x6a, 0x00),
    UI_HOOK(0x41af90, basewin_on_right_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x00, 0x6a, 0x01),
    // UI_HOOK(0x41afb0, basewin_on_left_double_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x01, 0x6a, 0x00),
    // UI_HOOK_CALL(0x41b1e0, basewin_on_mouse_leave, 0xe8, 0x1b, 0xd3, 0x1d, 0x00),  // call Win_clear_bubble_text
    // UI_HOOK(0x41b4a0, basewin_on_scrolled, PROLOGUE, 0x8b, 0x45, 0x08, 0x48, 0x75, 0x10),
    // UI_HOOK(0x41b4c0, basewin_on_scrolling, PROLOGUE, 0x8b, 0x55, 0x0c, 0x8b, 0x01),
    // UI_HOOK(0x41b4e0, basewin_on_button_toggled, RET8),
    UI_HOOK(0x41dad0, basewin_on_status, PROLOGUE, 0x8b, 0x45, 0x08, 0x56, 0x57),
    // UI_HOOK(0x41dc80, basewin_iface_scrolled, PROLOGUE, 0x8b, 0x45, 0x08, 0x83, 0xe8, 0x02),
    // UI_HOOK(0x41dcb0, basewin_iface_scrolling, PROLOGUE, 0x8b, 0x55, 0x0c, 0x8b, 0x01),
    UI_HOOK(0x41dcd0, basewin_iface_left_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x00, 0x6a, 0x00),
    UI_HOOK(0x41dcf0, basewin_iface_right_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x00, 0x6a, 0x01),
    // UI_HOOK(0x41df40, basewin_iface_nothing_2, RET8),  // right down
    // UI_HOOK(0x41e4c0, basewin_iface_nothing_2, RET8),  // selected
    // UI_HOOK(0x41e4d0, basewin_iface_left_double_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x01, 0x6a, 0x00),
    // UI_HOOK(0x41e4f0, basewin_iface_right_double_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x01, 0x6a, 0x01),
    // UI_HOOK(0x41e510, basewin_iface_button_clicked, PROLOGUE, 0x8b, 0x55, 0x08, 0x8b, 0x81, 0xec, 0xf5, 0xff, 0xff),
    // UI_HOOK(0x41e530, basewin_iface_button_toggled, PROLOGUE, 0x8b, 0x55, 0x0c, 0x8b, 0x81, 0xec, 0xf5, 0xff, 0xff),
    UI_HOOK(0x41e790, basewin_on_redraw, 0xa1, 0x2c, 0x39, 0x7d, 0x00, 0x56, 0x8b, 0xf1),  // mov eax, [0x7d392c]; push esi; mov esi, ecx
    UI_HOOK_CALL(0x41e890, basewin_show, 0x56, 0x8b, 0xf1, 0xe8, 0xf8, 0x95, 0x1d, 0x00),  // push esi; mov esi, ecx; call Win_is_visible
    // UI_HOOK_CALL(0x41e8b0, basewin_hide, 0x56, 0x8b, 0xf1, 0xe8, 0xd8, 0x95, 0x1d, 0x00),
    // UI_HOOK(0x420a70, basewin_dtor, SEH_PROLOGUE, 0x7a, 0x11, 0x65, 0x00),
    // push ebp; mov ebp, esp; push esi; mov esi, ecx; call the destructor
    // UI_HOOK_CALL(0x4213d0, basewin_scalar_dtor, PROLOGUE, 0x56, 0x8b, 0xf1, 0xe8, 0x95, 0xf6, 0xff, 0xff),
    // UI_HOOK(0x421810, basewin_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),  // sub ecx, 0x444 (then a jump to the scalar destructor)
};

struct hook_module basewin_module = {"basewin", basewin_hooks, UI_HOOK_COUNT(basewin_hooks), NULL, NULL, -1};
