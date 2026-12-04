// The map window class, the game's MapWin (phase M1: the life cycle's small parts, the virtual-table entries and the tiny
// helpers). A MapWin is the base of the main screen's Console (0x9156b0, which is also game_map_wins[0]), of the seven spare map
// windows (game_map_wins[1..7], 0x22480 bytes each on the heap), of PlanWin, of the map inside BaseWin (0x6c5c9c) and of a static
// dummy (0x7d4060). Its GraphicWin is a virtual base at +0x21a6c, so the functions reached through the Win part's virtual table get
// that part as `this` and step back to the object's start; the methods the game calls by name get the object's start.
//
// Rebuilt from the original (see "Rebuilding a screen" in CLAUDE.md); CHIRON_SKIP=mapwin gives every function here back.
// STATUS (M1). Hooked, with the plant that changed a snap: clear (0x462870; the view centred four rows lower changed the "back"
// snap of tests/scenes/planwin.scene, where PlanWin_init clears the plan window, at the main panel's right).
// Written but NOT hooked: on_redraw (0x46b1d0) and main_caption (0x46fb10). Planted wrong values (the map not drawn again; the
// caption one character short) changed no snap of tests/scenes/first_turn.scene or basewin_hurry.scene (which path draws the
// main map there and where the caption shows, if at all, is not yet known). They stay with the original.
// Hooked by their bytes, as tiny helpers that no plant can show: is_console (0x462960, the object compared with the Console's
// address), unk2 (0x462970, returns 0), the empty handlers on_left_double_click (0x46ebd0) and on_left_up (0x46eff0), both
// `ret 8`, do_image_buttons (0x46fb80) and 0x467960, each a lone `ret`, and on_resize (0x46fa00), which calls only
// do_image_buttons.
// Not hooked (still the original's): on_sys_close and on_lose_mouse_capture (no scene resizes, closes or loses the
// capture of a map window), the rest of the life cycle (ctor 0x4626e0, dtor, init, init_2, init_dummy, close, the system set-up and
// shut-down, terrain_fixup: run before a scene's first step or after its last, so no plant can show), clear_terrain and
// clear_alt (quiet.c holds them in shadow mode), get_relative_alt, and the virtual-table thunks at 0x421820..0x421950 (they only
// step `this` back by the word before it, which is 0, and jump; they stay as the original's bytes).
// Differences from OpenSMACX/Thinker: none of these bodies is in either; the names are theirs where they have one.
#include "mapwin.h"

#include <stdint.h>

#include "../engine/game.h"
#include "../engine/hooks.h"
#include "ui.h"

enum {
    MAPWIN_ON = 0x1dd74, MAPWIN_TOGGLE_B = 0x1dd78, MAPWIN_ZOOM = 0x1dd98, MAPWIN_CENTER_X = 0x1dd9c, MAPWIN_CENTER_Y = 0x1dda0,
    MAPWIN_CURSOR = 0x1ef4c, MAPWIN_CURSOR_SHAPE = 0x1ef50, SCREEN_WIDTH = 0x939e5c, PLAYER = 0x9392b8, START_X = 0x9392c0,
    START_Y = 0x939340,
};
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
enum { MAPWIN_WIN = 0x21a6c, MAPWIN_CACHE = 0x4, MAPWIN_FLAGS = 0x1dd70, FLAGS_NO_BUTTONS = 0x80000000, CONSOLE = 0x9156b0, STR_BUFFER = 0x9b86a0 };

// ---- Pure parts -------------------------------------------------------------------------------------------------

void mapwin_middle(int width, int height, int *x, int *y) {
    int cy = height / 2, cx = width / 2;
    *y = cy;
    *x = cx ^ ((cx ^ cy) & 1);
}

// ---- Virtual-table entries (this = the Win part) ------------------------------------------------------------

// Draws the whole map again if the window has its cache (the squares' corner heights) set up.
static void UI_THIS mapwin_on_redraw(uint8_t *win) {
    uint8_t *mw = win - MAPWIN_WIN;
    if (*(uint32_t *)(mw + MAPWIN_CACHE)) game_map_win_draw_map(mw, 1);
}

static void UI_THIS mapwin_nothing(void *mw);

// The window's size changed: its image buttons are placed again (an empty function in this version) unless the map is drawn
// without them (the drawing flags' top bit).
static void UI_THIS mapwin_on_resize(uint8_t *win, int a, int b) {
    (void)a;
    (void)b;
    if (!(*(uint32_t *)(win - MAPWIN_WIN + MAPWIN_FLAGS) & FLAGS_NO_BUTTONS)) mapwin_nothing(win - MAPWIN_WIN);
}

static void UI_THIS mapwin_nothing_2(void *win, int a, int b) {
    (void)win;
    (void)a;
    (void)b;
}

// ---- Methods (this = the object) ----------------------------------------------------------------------------

// The main screen's caption set to the text in the game's string buffer.
static void UI_THIS mapwin_main_caption(void *mw) {
    (void)mw;
    game_main_interface_set_date(game_main_interface, (int)(intptr_t)game_at(STR_BUFFER));
}

// Puts the window back as a new one: off when `spare` (a spare window), its flags none, the zoom -6 on a screen narrower than 1000
// pixels and 0 on a wider one, the view centred on the map (on a square of the centre row's parity) or, for the main window, on
// the player's start, the cursor none, and its cache freed.
static void UI_THIS mapwin_clear(uint8_t *mw, int spare) {
    *(int32_t *)(mw + MAPWIN_TOGGLE_B) = spare;
    *(uint32_t *)(mw + MAPWIN_FLAGS) = 0;
    *(int32_t *)(mw + MAPWIN_ZOOM) = word(SCREEN_WIDTH) < 1000 ? -6 : 0;
    *(int32_t *)(mw + MAPWIN_ON) = spare == 0;
    int cx, cy;
    mapwin_middle(*game_map_width, *game_map_height, &cx, &cy);
    *(int32_t *)(mw + MAPWIN_CENTER_Y) = cy;
    *(int32_t *)(mw + MAPWIN_CENTER_X) = cx;
    if (!spare) {
        int p = word(PLAYER);
        int y = ((int32_t *)game_at(START_Y))[p], x = ((int32_t *)game_at(START_X))[p];
        if (y >= 0 && y < *game_map_height && x >= 0 && x < *game_map_width) {
            *(int32_t *)(mw + MAPWIN_CENTER_X) = x;
            *(int32_t *)(mw + MAPWIN_CENTER_Y) = ((int32_t *)game_at(START_Y))[word(PLAYER)];
        }
    }
    *(int32_t *)(mw + MAPWIN_CURSOR_SHAPE) = 0x7f00;
    *(uint32_t *)(mw + MAPWIN_CURSOR) = 0;
    void **cache = (void **)(mw + MAPWIN_CACHE);
    if (*cache) {
        game_free(*cache);
        *cache = NULL;
    }
}

static int UI_THIS mapwin_is_console(void *mw) { return mw == game_at(CONSOLE); }

static int UI_THIS mapwin_unk2(void *mw) {
    (void)mw;
    return 0;
}

static void UI_THIS mapwin_nothing(void *mw) { (void)mw; }

// ---- Hooks ----------------------------------------------------------------------------------------------------

#define LONE_RET 0xc3, 0x90, 0x90, 0x90, 0x90
#define RET8 0xc2, 0x08, 0x00, 0x90, 0x90

static const struct hook mapwin_hooks[] = {
    UI_HOOK(0x462870, mapwin_clear, 0x55, 0x8b, 0xec, 0x56, 0x57, 0x8b, 0x7d, 0x08),  // push ebp; mov ebp, esp; push esi; push edi; mov edi, [ebp+8]
    UI_HOOK(0x462960, mapwin_is_console, 0x33, 0xc0, 0x81, 0xf9, 0xb0, 0x56, 0x91, 0x00),  // xor eax, eax; cmp ecx, the Console
    UI_HOOK(0x462970, mapwin_unk2, 0x33, 0xc0, 0xc3, 0x90, 0x90),                         // xor eax, eax; ret
    UI_HOOK(0x467960, mapwin_nothing, LONE_RET),
    // NOT HOOKED (no plant showed, see the header): UI_HOOK(0x46b1d0, mapwin_on_redraw, 0x8b, 0x81, 0x98, 0xe5, 0xfd, 0xff),  // mov eax, [ecx-0x21a68]
    UI_HOOK(0x46ebd0, mapwin_nothing_2, RET8),                                // on_left_double_click
    UI_HOOK(0x46eff0, mapwin_nothing_2, RET8),                                // on_left_up
    UI_HOOK(0x46fa00, mapwin_on_resize, 0xf7, 0x81, 0x04, 0xc3, 0xff, 0xff, 0x00, 0x00, 0x00, 0x80),  // test [ecx-0x3cfc], ...
    // NOT HOOKED (no plant showed, see the header): UI_HOOK(0x46fb10, mapwin_main_caption, 0x68, 0xa0, 0x86, 0x9b, 0x00),     // push the string buffer
    UI_HOOK(0x46fb80, mapwin_nothing, LONE_RET),                              // do_image_buttons
};

// Written but not hooked (kept compiled).
void *mapwin_unhooked[] = {(void *)mapwin_on_redraw, (void *)mapwin_main_caption};

struct hook_module mapwin_module = {"mapwin", mapwin_hooks, UI_HOOK_COUNT(mapwin_hooks), NULL, NULL, -1};
