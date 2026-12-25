// The front end and top menu (survey section H, 0x5882f0-0x589b60 and 0x58db30-0x58f4f0): what runs before a game and
// between games, and the little helpers next to it.
//
//  - find_font (0x5882f0): the game's font of the size nearest to the one asked for, in one of four styles, from the array of
//    12 sizes by 4 styles the start-up fills.
//  - The Scroll's looks (0x588340 default, 0x5883d0 the base screen's): the sprites a scroll bar draws with.
//  - The popups' looks: pop_style_default (0x588460, the fonts, colours and frames every popup, dialog and button starts
//    from, set at start-up and put back after a tutorial note), the tutorial notes' (0x5888e0), and the small font sets
//    0x588800, 0x5889c0 (the defaults, after the design workshop) and 0x588a30.
//  - fonts_setup (0x588aa0): the popups' text file, the font sizes and unit animation options from the preferences, the font
//    array made, and the fonts the popups and windows use picked from it.
//  - time_controls (0x589330): the TIMECONTROLS list put into a popup (a network game's time limits).
//  - faction_blurb (0x5898a0): the faction picker's callback, the popup with the chosen faction's description and portrait.
//  - splash_draw (0x589a30) and splash_close (0x589b20): the title screen's picture drawn into its window, and the window
//    taken down.
//  - net_start (0x58db30): a network game (or a hotseat or e-mail game) started: the network dialog, the host's settings
//    applied, the map and factions set up, and the network state cleared when it is left.
//  - front_end (0x58e360): the title screen and its menu (TOPMENU, or HOTSEAT for a hotseat or e-mail game) and what each line
//    leads to, until a game is set up or the player quits.
//  - desktop_init (0x58ee60) and interface_close (0x58eff0): the main screen's windows set up for a game, and closed after one.
//  - system_init (0x58f040) and system_close (0x58f250): the folders, language, strings, art, fonts and the main screen's
//    objects made at start-up, and freed at the end.
//  - game_init (0x58f2f0), strings_close (0x58f430) and game_reload (0x58f450): the random seeds, strings and art (re)loaded
//    and the game's data read; game_reload closes the interface first (a change of screen size, a new game from the main
//    loop) and sets the desktop up again.
//
// Not a screen class but free functions, kept together as one module (see "Rebuilding a screen" in CLAUDE.md), so
// CHIRON_SKIP=frontend gives them all back. front_end keeps a SetupWin and a Popup on its stack as setupdlg.c's dialogs do:
// the SetupWin's constructor, destructor and lists are called at their game addresses, and the Popup is taken down member by
// member as the original inlines it. The callees that are still the original's are called at their addresses.
//
// Checked by tests/scenes/frontend_*.scene (the title screen, its menu lines and their ways back, the new game from a loaded
// one, which runs interface_close, game_reload and front_end again, and the time controls list) and by every scene that
// loads a game (front_end's Load Game, desktop_init, game_init) or opens the faction picker (faction_blurb). Of net_start only
// the service list's CANCEL and the hotseat service are reached (no scene can play a network game); the rest is written from
// the disassembly alone.
//
// Written but SWITCHED OFF (left out of the hook table, so the original runs), since no scene reaches them: 0x588800 and
// 0x588a30 (nothing in the game calls them), system_close and strings_close (called only as the program ends).
// splash_close (called when the title window cannot be made, and at the end) is hooked since tests/scenes/splash.scene
// calls it by hand at the title (open entry splash_close), with the title window's word (0x945824) and the input window
// (0x9b8dd0) as state: input left with the title window changed `active_win`, and the window not deleted `splash_words`.
//
// Odd things the original does that are kept: front_end draws the title picture twice before the menu first shows (its set-up
// and the top of its loop each draw it); system_init and game_init upper-case the Cancel label (CharUpperA) only when the word
// 0x9bc054 is not 2, but the OK label always; net_start reads the world size table into an array of 32 on the stack and takes
// the size the host chose, or a random one of the first five, without checking that the table had that many lines (unread
// entries are 0 here); its random map draws a number it throws away; and when the game is to end or the network link has no
// game, it clears the network state twice. game_init seeds the random numbers with the clock (or, under CHIRON_FIXED_TIME, with
// 0, as patches.c makes the original do: the patch's bytes at 0x58f304 are read to tell).
//
// Differences from the original that can't be seen: the exception frames are not reproduced. Differences from
// OpenSMACX/Thinker: they have none of these functions' bodies (Thinker names find_font, system_init and game_init); the other
// names here are our own.
#include "frontend.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/dialog.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/screen.h"
#include "../engine/win.h"
#include "setupdlg.h"

// ---- The pure parts -----------------------------------------------------------------------------------------

int frontend_font_index(const int32_t *sizes, int count, int size) {
    int best = 0, nearest = 9999;
    for (int i = 0; i < count; i++) {
        int d = sizes[i] - size;
        if (d < 0) d = size - sizes[i];
        if (d < nearest) nearest = d, best = i;
    }
    return best;
}

void frontend_time_line(char *out, int line, const char *name, int a, int b, int c, const char *l_a, const char *l_b,
                        const char *l_c, const char *l_d, const char *l_none) {
    if (line)
        sprintf(out, "%s|(%d %s %s %d %s + %d %s)", name, a, l_a, l_b, b, l_c, c, l_d);
    else
        sprintf(out, "%s|(%s)", name, l_none);
}

int frontend_splash_pick(int expansion, int screen_width) { return (expansion ? 0 : 2) + (screen_width == 800 ? 0 : 1); }

uint8_t frontend_human_bits(const int8_t *factions, int count) {
    uint8_t bits = 0;
    for (int i = 0; i < count; i++) {
        int shift = factions[i] & 31;
        if (shift < 8) bits |= (uint8_t)(1u << shift);
    }
    return bits;
}

// ---- The game's data and functions --------------------------------------------------------------------------

#define GAME_FN(type, addr) ((type)(uintptr_t)game_va(addr))
#define CDECL_FN(ret, addr, ...) GAME_FN(ret(*)(__VA_ARGS__), addr)
#define THIS_FN(ret, addr, ...) GAME_FN(ret(UI_THIS *)(__VA_ARGS__), addr)

static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static char *text(uint32_t addr) { return (char *)game_at(addr); }
static void *ptr(uint32_t addr) { return *(void **)game_at(addr); }

enum {
    STRBUF = 0x9b86a0,      // the game's string buffer
    POP_FILE = 0x9b8aa8,    // the popups' text file
    FONT_SIZES = 0x68f220,  // [12] the font sizes, largest first
    FONT_STYLES = 0x68f250, // [4] each style's font flags
    FONTS = 0x93fc58,       // [12][4] Font (0x28 bytes each)
    FACE_SMALL = 0x691b2c,  // char *: the face of the fonts of 12 and less
    FACE_LARGE = 0x691b30,
    FONT_SIZE_COUNT = 12,
    FONT_STYLE_COUNT = 4,
    FONT_BYTES = 0x28,
    SCREEN_W = 0x9b7b1c,
    SCREEN_H = 0x9b7b20,
    TOP_WIN = 0x945824,     // the title screen's window, while it is up
    ACTIVE_WIN = 0x9b8dd0,  // the window input goes to
    CONSOLE = 0x9156b0,     // the Console, whose window is its virtual base
    PICKWIN = 0x822718,
    TOP_POPUP = 0x9403e0,   // the game's popup that the faction picker's description shows in
    OPENING_WAVE = 0x945780,
    PALETTE = 0x94c590,
    HALTED = 0x68f21c,
    NET = 0x93f660,         // a network game
    NET_HOST = 0x93e8c0,    // this machine is the host
    PBEM = 0x93a95c,        // a hotseat or e-mail game
    LEAVE = 0x9b2068,       // set when the game is to end
    LOADED_FACTION = 0x9b2070,
    LOAD_RELOAD = 0x9b2074,  // the game loaded needs the strings and data read again
    PLAYER = 0x939284,
    GAME_STATE = 0x9a64c0,
    GAME_RULES = 0x9a649c,
    PREFS = 0x9a6490,
    TOP_CHOICE = 0x94b360,  // the title menu's line last chosen
    LABELS = 0x9b90f8,
    STRINGS = 0x9b90d8,
};
enum { PREF_OPENING_SOUND = 0x800 };

static char *label(int i) { return game_strings_get(game_at(STRINGS), ((char **)ptr(LABELS))[i]); }
static struct font *font_at(int index, int style) {
    return (struct font *)game_at(FONTS + (uint32_t)(index * FONT_STYLE_COUNT + style) * FONT_BYTES);
}
// The Console's window: the Console's virtual base, at the offset its virtual base table gives.
static void *console_win(void) { return (uint8_t *)game_at(CONSOLE) + ((int32_t *)ptr(CONSOLE))[1]; }
static void *game_new(size_t n) { return CDECL_FN(void *, 0x64558a, size_t)(n); }
static void strings_close_inline(void) {
    CDECL_FN(void, 0x50f440, void)();
    CDECL_FN(void, 0x6169d0, void)();
    THIS_FN(void, 0x616950, void *)(game_at(STRINGS));
}

// ---- find_font (0x5882f0) -----------------------------------------------------------------------------------------

static struct font *find_font(int size, int style) {
    return font_at(frontend_font_index(game_at(FONT_SIZES), FONT_SIZE_COUNT, size), style);
}

// ---- The Scroll's looks (0x588340, 0x5883d0) ---------------------------------------------------------------------------

// The Scroll's look words: its pieces' sprites, the thumb's sprite and the button size.
static const uint32_t scroll_look_word[14] = {0x9b8df4, 0x9b8df8, 0x9b8dfc, 0x9b8e0c, 0x9b8e10, 0x9b8e14, 0x9b8de8,
                                               0x9b8dec, 0x9b8df0, 0x9b8e00, 0x9b8e04, 0x9b8e08, 0x9b8e1c, 0x9b8dd4};
static const uint32_t scroll_look_default_value[14] = {0x791d88, 0x791db4, 0x791de0, 0x791e0c, 0x791e38, 0x791e64, 0x791e90,
                                                        0x791ebc, 0x791ee8, 0x791f14, 0x791f40, 0x791f6c, 0x79a5e8, 0x14};
static const uint32_t scroll_look_basewin_value[14] = {0x78de30, 0x78de5c, 0x78de88, 0x78deb4, 0x78dee0, 0x78df0c, 0x78df38,
                                                        0x78df64, 0x78df90, 0x78dfbc, 0x78dfe8, 0x78e014, 0x7796b0, 0xc};

static void scroll_look_set(const uint32_t *value) {
    for (int i = 0; i < 14; i++) *word(scroll_look_word[i]) = (int32_t)(i < 13 ? game_va(value[i]) : value[i]);
}
static void scroll_look_default(void) { scroll_look_set(scroll_look_default_value); }
static void scroll_look_basewin(void) { scroll_look_set(scroll_look_basewin_value); }

// ---- The popups' looks (0x588460, 0x588800, 0x5888e0, 0x5889c0, 0x588a30) ------------------------------------------------

// The fonts the start-up picks (fonts_setup), by size and style.
enum {
    F_MAIN_0 = 0x9403d8, F_MAIN_1 = 0x94575c, F_MAIN_2 = 0x945760,      // the main font size
    F_INTER_0 = 0x945770, F_INTER_1 = 0x9457fc, F_INTER_2 = 0x9457f8,   // the interlude font size
    F_16_0 = 0x94576c, F_16_1 = 0x94580c, F_16_2 = 0x945808,            // 16
    F_16B_0 = 0x945774, F_16B_1 = 0x945804, F_16B_2 = 0x945800,         // 16 again
    F_TITLE_0 = 0x9457ec, F_TITLE_1 = 0x945764, F_TITLE_2 = 0x945768,   // 12 at 800 by 600, else 16
    F_12_0 = 0x9403dc, F_12_1 = 0x9457f4, F_12_2 = 0x9457f0,            // 12
    F_12B_1 = 0x945810,                                                 // 12 again
    F_10_1 = 0x945778,                                                  // 10
};
enum { POP_LOOK = 0x6a721c };  // which of the looks below is set

static struct font *font_word(uint32_t addr) { return (struct font *)ptr(addr); }

static void pop_style_default(void) {
    *word(POP_LOOK) = 0;
    *word(0x9b8dcc) = 0x1000080;
    *word(0x9b8d88) = 0x1a;
    *word(0x9b8d8c) = 0x3a;
    *word(0x9b8d90) = 0x32;
    *word(0x9b8d94) = 3;
    pop_set_def_string_font(font_word(F_MAIN_0), (int)(intptr_t)font_word(F_MAIN_1), (int)(intptr_t)font_word(F_MAIN_2), 0);
    dialog_set_def_font(font_word(F_MAIN_0), (int)(intptr_t)font_word(F_MAIN_1), (int)(intptr_t)font_word(F_MAIN_2));
    pop_set_def_button_font(font_word(F_16_0), (int)(intptr_t)font_word(F_16_1), (int)(intptr_t)font_word(F_16_2));
    int32_t c_a0 = *word(0x68a5a0), c_a4 = *word(0x68a5a4), c_ac = *word(0x68a5ac);
    *word(0x696d50) = c_a0;
    *word(0x696ed0) = 0;
    *word(0x696ed4) = 4;
    *word(0x696d34) = 0;
    *word(0x9b7afc) = c_ac;
    *word(0x9b7af8) = c_a4 & 0xff;
    *word(0x696d3c) = 0;
    *word(0x696d40) = 1;
    *word(0x696d44) = 1;
    *(uint8_t *)game_at(0x696f54) = *(uint8_t *)game_at(0x68a5b8);
    pop_set_def_button_color(0, -1, 1, 1);
    pop_set_def_button_color2(0, -1, 1, 1);
    pop_set_def_button_color3(0, -1, 1, 1);
    pop_set_def_string_color(*word(0x68a5a4), -1, 1, 1);
    pop_set_def_string_color2(*word(0x68a5a4), -1, 1, 1);
    pop_set_def_string_color3(*word(0x68a5a4), -1, 1, 1);
    pop_set_def_string_color_hyper(2, -1, 1, 1);
    int32_t c_b8 = *word(0x68a5b8), c_bc = *word(0x68a5bc), c_c0 = *word(0x68a5c0);
    *word(0x9b8db8) = c_b8;
    *word(0x9b7b8c) = c_b8;
    *word(0x9b7b90) = *word(0x68a5a4);
    *word(0x696e38) = *word(0x68a5c4);
    *word(0x696d4c) = *word(0x779644);
    *word(0x696d38) = *word(0x75ade8);
    *word(0x696ee0) = 0;
    *word(0x696f58) = c_bc;
    *word(0x696f5c) = c_c0;
    *word(0x9b8db4) = 0;
    *word(0x696e30) = 0;
    *word(0x696e34) = 0;
    *word(0x696d48) = *word(0x759e20);
    *word(0x697058) = 2;
    *word(0x697050) = c_bc;
    *word(0x697054) = c_c0;
    button_set_def_text_color(0, -1, 1, 1);
    *word(0x69704c) = *word(0x68a5b8);
    *word(0x9b8e2c) = 0;
    button_set_def_font(NULL, NULL, NULL);
    *word(0x9b8e30) = *word(0x68a5a8);
    *word(0x9b7b60) = *word(0x8c6bfc);
    *word(0x696e08) = *word(0x8c6bf4);
    *word(0x9b7b64) = *word(0x8c6c04);
    *word(0x696e10) = *word(0x8c6c14);
    *word(0x696e0c) = *word(0x8c6c0c);
    *word(0x696e14) = *word(0x8c6c1c);
    *word(0x696e18) = *word(0x8c6c1c);
    *word(0x696e1c) = 1;
    *word(0x9b7b68) = *word(F_TITLE_0);
    *word(0x6970a8) = 0;
    dialog_set_def_text_color(0xe0, -1, 1, 1, 0);
    c_bc = *word(0x68a5bc), c_c0 = *word(0x68a5c0);
    *word(0x9b8ecc) = c_bc;
    *word(0x9b8ed0) = c_c0;
    *word(0x6970e0) = c_bc;
    c_b8 = *word(0x68a5b8);
    *word(0x9b8ee0) = c_c0;
    *word(0x9b8ed4) = 1;
    *word(0x9b8ed8) = -1;
    *word(0x6970ec) = c_b8;
    *word(0x6970e8) = 0x41;
    *word(0x6971f4) = c_b8;
    c_a0 = *word(0x68a5a0), c_ac = *word(0x68a5ac);
    *word(0x6971f8) = 0;
    *word(0x697040) = 0;
    *word(0x69702c) = -1;
    *word(0x69703c) = 0x41;
    *word(0x697034) = 0x41;
    *word(0x697038) = 0x41;
    scroll_look_default();
    *word(0x9b8fc4) = c_a0;
    *word(0x9b90b8) = c_a0;
    *word(0x9b90bc) = c_ac;
}

// The text and button fonts of a small look (the tutorial notes' and another), and its colours.
static void pop_style_small(int look, uint32_t f0, uint32_t f1, uint32_t f2, uint32_t b0, uint32_t b1, uint32_t b2) {
    *word(POP_LOOK) = look;
    pop_set_def_string_font(font_word(f0), (int)(intptr_t)font_word(f1), (int)(intptr_t)font_word(f2), 0);
    dialog_set_def_font(font_word(f0), (int)(intptr_t)font_word(f1), (int)(intptr_t)font_word(f2));
    pop_set_def_button_font(font_word(b0), (int)(intptr_t)font_word(b1), (int)(intptr_t)font_word(b2));
    *word(0x696ed0) = 3;
    *word(0x696ed4) = 3;
    *word(0x696ee0) = 0;
    pop_set_def_string_color(*word(0x68a5a4), -1, 1, 1);
    pop_set_def_string_color2(*word(0x68a5a4), -1, 1, 1);
    pop_set_def_string_color3(*word(0x68a5a4), -1, 1, 1);
    *word(0x697058) = 1;
    button_set_def_font(font_word(F_12_0), NULL, NULL);
    button_set_def_text_color(0, -1, 1, 1);
    *word(0x69704c) = *word(0x68a5b8);
}
static void pop_style_small_12(void) { pop_style_small(1, F_12_0, F_12_1, F_12_2, F_12_0, F_12_1, F_12_2); }  // 0x588800
static void pop_style_tutorial(void) { pop_style_small(2, F_INTER_0, F_INTER_1, F_INTER_2, F_16_0, F_16_1, F_16_2); }

// The text, dialog and button fonts alone, and the popups' two margins.
static void pop_fonts(int look, uint32_t f0, uint32_t f1, uint32_t f2) {
    *word(POP_LOOK) = look;
    pop_set_def_string_font(font_word(f0), (int)(intptr_t)font_word(f1), (int)(intptr_t)font_word(f2), 0);
    dialog_set_def_font(font_word(f0), (int)(intptr_t)font_word(f1), (int)(intptr_t)font_word(f2));
    pop_set_def_button_font(font_word(F_16_0), (int)(intptr_t)font_word(F_16_1), (int)(intptr_t)font_word(F_16_2));
    *word(0x696ed0) = 2;
    *word(0x696ed4) = 2;
}
static void pop_fonts_default(void) { pop_fonts(3, F_16_0, F_16_1, F_16_2); }
static void pop_fonts_interlude(void) { pop_fonts(4, F_INTER_0, F_INTER_1, F_INTER_2); }  // 0x588a30 (uncalled)

// ---- fonts_setup (0x588aa0) ----------------------------------------------------------------------------------------------

static void fonts_setup(void) {
    *word(0x939e5c) = *word(SCREEN_W);
    *word(0x939e58) = *word(SCREEN_H);
    char *s = text(STRBUF);
    s[0] = 0;
    strcat(s, (char *)ptr(0x691b0c));
    strcat(s, text(0x68f4a4));
    pop_set_def_file(s);
    int main_size = game_prefs_get_2(text(0x68f4ac), 0x10, 0);
    int inter_size = game_prefs_get_2(text(0x68f4bc), 0x10, 0);
    int32_t *fast = word(0x94581c);
    *fast = game_prefs_get_2(text(0x68f4d0), 0, 0);
    game_prefs_put_2(text(0x68f4e0), *fast, 0);
    if (!*fast && game_prefs_get_2(text(0x68f4f0), 0, 0)) *fast = -1;
    game_prefs_put_2(text(0x68f500), *fast < 0, 0);
    game_prefs_put_2(text(0x68f510), main_size, 0);
    game_prefs_put_2(text(0x68f520), inter_size, 0);
    if (*word(SCREEN_W) == 800) main_size -= 2, inter_size -= 2;

    const int32_t *sizes = game_at(FONT_SIZES), *styles = game_at(FONT_STYLES);
    for (int i = 0; i < FONT_SIZE_COUNT; i++)
        for (int j = 0; j < FONT_STYLE_COUNT; j++) {
            int size = sizes[i];
            const char *face = (const char *)ptr(size > 12 ? FACE_LARGE : FACE_SMALL);
            font_init(font_at(i, j), face, size, (size > 12) | styles[j]);
        }

    *word(F_MAIN_0) = (int32_t)(intptr_t)find_font(main_size, 0);
    *word(F_MAIN_2) = (int32_t)(intptr_t)find_font(main_size, 2);
    *word(F_MAIN_1) = (int32_t)(intptr_t)find_font(main_size, 1);
    *word(F_INTER_0) = (int32_t)(intptr_t)find_font(inter_size, 0);
    *word(F_INTER_2) = (int32_t)(intptr_t)find_font(inter_size, 2);
    *word(F_INTER_1) = (int32_t)(intptr_t)find_font(inter_size, 1);
    *word(F_16_0) = (int32_t)(intptr_t)find_font(16, 0);
    *word(F_16_2) = (int32_t)(intptr_t)find_font(16, 2);
    *word(F_16_1) = (int32_t)(intptr_t)find_font(16, 1);
    *word(F_16B_0) = (int32_t)(intptr_t)find_font(16, 0);
    *word(F_16B_2) = (int32_t)(intptr_t)find_font(16, 2);
    *word(F_16B_1) = (int32_t)(intptr_t)find_font(16, 1);
    int title = *word(SCREEN_W) == 800 ? 12 : 16;
    *word(F_TITLE_0) = (int32_t)(intptr_t)find_font(title, 0);
    *word(F_TITLE_2) = (int32_t)(intptr_t)find_font(title, 2);
    *word(F_TITLE_1) = (int32_t)(intptr_t)find_font(title, 1);
    *word(F_12_0) = (int32_t)(intptr_t)find_font(12, 0);
    *word(F_12_2) = (int32_t)(intptr_t)find_font(12, 2);
    *word(F_12_1) = (int32_t)(intptr_t)find_font(12, 1);
    *word(0x9b7a54) = *word(F_12_0);
    *word(F_12B_1) = (int32_t)(intptr_t)find_font(12, 1);
    *word(F_10_1) = (int32_t)(intptr_t)find_font(10, 1);
    CDECL_FN(void, 0x5faee0, void *)(ptr(F_TITLE_0));
    *word(0x9b7b68) = *word(F_TITLE_0);
    *word(0x9b7af4) = *word(F_12B_1);
    pop_style_default();
}

// ---- time_controls (0x589330) -------------------------------------------------------------------------------------------

enum { TIME_TABLE = 0x94f1b8, TIME_ENTRY = 0x20, TIME_LINES = 6, POP_DIALOGS = 0x21d0 };

static void time_controls(uint8_t *pop) {
    game_popup_start(pop, text(POP_FILE), text(0x68f57c), -1, 0, 0x40, 0);
    for (int i = 0; i < TIME_LINES; i++) {
        const int32_t *e = game_at(TIME_TABLE + (uint32_t)i * TIME_ENTRY);
        char *s = text(STRBUF);
        // The labels are fetched in the original's order (the string table hands out its own buffers).
        char name[0x200], la[0x100] = "", lb[0x100] = "", lc[0x100] = "", ld[0x100] = "", none[0x100] = "";
        snprintf(name, sizeof name, "%s", game_strings_get(game_at(STRINGS), (char *)(intptr_t)e[0]));
        if (i) {
            snprintf(la, sizeof la, "%s", label(0x11a));
            snprintf(lb, sizeof lb, "%s", label(0x425));
            snprintf(lc, sizeof lc, "%s", label(0x11b));
            snprintf(ld, sizeof ld, "%s", label(0x11c));
        } else {
            snprintf(none, sizeof none, "%s", label(0x11d));
        }
        frontend_time_line(s, i, name, e[1], e[2], e[3], la, lb, lc, ld, none);
        game_dialogs_item(pop + POP_DIALOGS, s, i);
    }
}

// ---- faction_blurb (0x5898a0) -------------------------------------------------------------------------------------------

enum { NAMES_FLAG = 0x945818, FACTION_PORTRAITS = 0x78ee48, PORTRAIT_BYTES = 0x65c, PORTRAIT_BOX = 0x942620,
       PORTRAIT_SHOWN = 0x942524, PORTRAIT_OFF = 0x942654, POPUP_UP = 0x9469fc };

static void UI_CDECL faction_blurb(int f) {
    struct faction_def *d = &game_faction_defs[f];
    if (*game_expansion) {
        game_graphic_win_redraw(game_at(PICKWIN));
        if (!strcmp(d->filename, text(0x68f5b8))) {  // that one faction's pick closes the popup; any other shows the blurb
            game_popup_close(game_at(TOP_POPUP));
            return;
        }
    }
    char *s = text(STRBUF);
    s[0] = 0;
    strcat(s, text(*word(NAMES_FLAG) ? 0x68f5c0 : 0x68f5cc));
    void *pop = game_at(TOP_POPUP);
    game_popup_start(pop, d->filename, s, -1, 0, 0x10500, 0);
    if (*word(NAMES_FLAG)) {
        s[0] = 0;
        strcat(s, text(0x68f5d4));
        game_popup_start(pop, d->filename, s, -1, 0, 0x80, 0);
    }
    void *portrait = game_at(FACTION_PORTRAITS + (uint32_t)f * PORTRAIT_BYTES);
    *word(PORTRAIT_SHOWN) = *word(PORTRAIT_OFF) ? 0 : (int32_t)(intptr_t)portrait;
    game_sprite_box_sprite(game_at(PORTRAIT_BOX), portrait, 0, 0);
    win_set_caption(pop, (char *)game_at(0x946dd4 + (uint32_t)f * 0x59c));
    pop_set_string_font(pop, font_word(F_TITLE_0), (int)(intptr_t)font_word(F_TITLE_1), (int)(intptr_t)font_word(F_TITLE_2), 0);
    *word(POPUP_UP) = 1;
    pop_set_loc(pop, 5, 0x136);
    game_base_pop_exec_3(pop, 0, 0);
    *word(POPUP_UP) = 0;
}

// ---- splash_draw (0x589a30), splash_close (0x589b20) --------------------------------------------------------------------

static int splash_draw(const char *name) {
    struct game_buffer pic;
    buffer_ctor(&pic);
    struct game_win *win = ptr(TOP_WIN);
    if (!win) {
        buffer_dtor(&pic);
        return 7;
    }
    buffer_load_pcx(&pic, name, NULL, 0xa, 0xec);
    win = ptr(TOP_WIN);
    struct game_buffer *to = win ? (struct game_buffer *)((uint8_t *)win + 0x444) : NULL;
    buffer_copy_3(&pic, to, 0, 0, pic.width, -pic.neg_height, 0, 0, to->width, -to->neg_height);
    win = ptr(TOP_WIN);
    UI_VCALL(void(UI_THIS *)(void *), win, 0xfc);
    buffer_dtor(&pic);
    return 0;
}

static void top_win_free(void) {
    void *win = ptr(TOP_WIN);
    if (win) {
        UI_VCALL(void(UI_THIS *)(void *, int), win, 0, 1);
        *word(TOP_WIN) = 0;
    }
}

static void splash_close(void) {
    *word(ACTIVE_WIN) = (int32_t)(intptr_t)console_win();
    top_win_free();
}

// ---- interface_close (0x58eff0) and desktop_init (0x58ee60) -------------------------------------------------------------

static void interface_close(void) {
    THIS_FN(void, 0x43c1a0, void *)(game_at(0x71f2b0));
    THIS_FN(void, 0x408710, void *)(game_at(0x6a7628));
    CDECL_FN(void, 0x4710e0, void)();
    THIS_FN(void, 0x4b9f80, void *)(game_at(0x8c5568));
    graphic_win_close(game_at(0x8e9f60));
    graphic_win_close(game_at(0x7fd648));
    game_win_hide(game_at(0x7ae820));
}

static int desktop_init(int fresh) {
    game_voice_start(*word(PLAYER));
    THIS_FN(void, 0x4592a0, void *)(game_at(0x7ad2a0));
    THIS_FN(void, 0x4c49a0, void *, int)(game_at(0x8e9f60), fresh);
    THIS_FN(void, 0x4b9fc0, void *)(game_at(0x8c5568));
    CDECL_FN(void, 0x471030, int)(fresh);
    THIS_FN(void, 0x479f90, void *)(game_at(0x7fd648));
    THIS_FN(void, 0x41e8d0, void *)(game_at(0x6a7628));
    THIS_FN(void, 0x43c270, void *)(game_at(0x71f2b0));
    THIS_FN(void, 0x440700, void *)(game_at(0x733990));
    THIS_FN(void, 0x4a3460, void *)(game_at(0x885f38));
    THIS_FN(void, 0x48d840, void *)(game_at(0x8578d8));
    // The map's margins in the Console's window: 10 from each side, the right one also leaving room for the
    // Commlink panel in a network game.
    const struct game_buffer *cb = (const struct game_buffer *)((uint8_t *)console_win() + 0x444);
    *word(0x939430) = 10;
    *word(0x939430) = *word(0x938230) - *word(0x938228) + 10;
    int32_t right = cb->width - 10;
    *word(0x939434) = right;
    if (*word(NET)) *word(0x939434) = right + *word(0x7fd794) - *word(0x7fd79c);
    *word(0x939438) = 10;
    *word(0x93943c) = -10 - cb->neg_height;
    if (*game_turn) game_draw_map(1);
    game_win_show(game_at(0x7ae820), 0);
    game_win_show(console_win(), 0);
    if (*word(PBEM)) {
        graphic_win_fill(game_at(0x937118), 0);
        game_win_show(game_at(0x937118), 0);
    }
    game_do_all_non_input();
    *word(ACTIVE_WIN) = (int32_t)(intptr_t)console_win();
    top_win_free();
    game_do_all_non_input();
    return 0;
}

// ---- system_init (0x58f040), system_close (0x58f250) ----------------------------------------------------------------------

static int game_init(int strings, int data);

// The OK and Cancel labels for the popups' buttons, upper-cased through the game's import of CharUpperA (the Cancel one only
// when the word 0x9bc054 is not 2).
static void button_labels(void) {
    void(__attribute__((stdcall)) * fix)(char *) = ptr(0x66931c);
    char *s = text(STRBUF);
    s[0] = 0;
    strcat(s, label(0x66));
    if (*word(0x9bc054) != 2) fix(s);
    pop_set_def_cancel_text(s);
    s[0] = 0;
    strcat(s, label(0x65));
    fix(s);
    pop_set_def_ok_text(s);
}

enum { MAPWINS = 0x7d3c40, MAPWINS_END = 0x7d3c5c, MAPWIN_BYTES = 0x22480 };

static int system_init(void) {
    CDECL_FN(int, 0x646829, const char *)(text(0x68f9bc));
    CDECL_FN(int, 0x646829, const char *)(text(0x68f9c4));
    CDECL_FN(int, 0x646829, const char *)(text(0x68f9d0));
    CDECL_FN(int, 0x646829, const char *)(text(0x68f9d8));
    *word(HALTED) = 1;
    CDECL_FN(void, 0x626450, int)(0);
    CDECL_FN(void, 0x627100, int)(game_prefs_get_2(text(0x68f9e4), 0, 0));
    CDECL_FN(void, 0x4ba220, void)();
    THIS_FN(void, 0x6168f0, void *, int)(game_at(STRINGS), 0xc320);
    if (CDECL_FN(int, 0x616a00, void)()) return 1;
    button_labels();
    CDECL_FN(void, 0x455e80, void)();
    fonts_setup();
    for (uint32_t p = MAPWINS; p < MAPWINS_END; p += 4) {
        void *m = game_new(MAPWIN_BYTES);
        *word(p) = m ? (int32_t)(intptr_t)THIS_FN(void *, 0x4626e0, void *, int)(m, 1) : 0;
    }
    int32_t bits = *word(0x933420) & (int32_t)0xfffff73f;
    *word(0x7d3c3c) = (int32_t)game_va(CONSOLE);
    *word(0x933420) = bits;
    THIS_FN(void, 0x459680, void *, int)(game_at(0x7ae820), 0);
    THIS_FN(void, 0x4219e0, void *)(game_at(0x6eeed8));
    THIS_FN(void, 0x51d890, void *, int)(game_at(CONSOLE), 0);
    THIS_FN(void, 0x5c9860, void *, void *, void *, void *)(game_at(0x9b22f0), game_at(0x93cd90), console_win(), game_at(0x6f107c));
    THIS_FN(void, 0x471d50, void *)(game_at(0x7f67f8));
    THIS_FN(void, 0x429300, void *)(game_at(0x703ea0));
    CDECL_FN(void, 0x4595c0, void)();
    return 0;
}

static void system_close(void) {
    CDECL_FN(void, 0x4c5d90, void)();
    splash_close();
    THIS_FN(void, 0x43c1a0, void *)(game_at(0x71f2b0));
    THIS_FN(void, 0x5c98e0, void *)(game_at(0x9b22f0));
    THIS_FN(void, 0x51d7d0, void *)(game_at(CONSOLE));
    THIS_FN(void, 0x59a2d0, void *)(game_at(0x945b00));
    CDECL_FN(void, 0x590e90, void)();
    for (uint32_t p = MAPWINS; p < MAPWINS_END; p += 4) {
        uint8_t *m = ptr(p);
        if (!m) continue;
        // The MapWin's deleting destructor, through its virtual base's vtable.
        int32_t off = (*(int32_t **)m)[1];
        uint8_t *base = m + off;
        UI_VCALL(void(UI_THIS *)(void *, int), base, 0, 1);
        *word(p) = 0;
    }
}

// ---- game_init (0x58f2f0), strings_close (0x58f430), game_reload (0x58f450) ------------------------------------------------

// The clock reading the random seeds take: the timer, or 0 when patches.c has put "xor eax, eax" over the original's calls
// (CHIRON_FIXED_TIME).
static uint32_t seed_clock(uint32_t site) {
    const uint8_t *code = game_at(site);
    return code[0] == 0x31 && code[1] == 0xc0 ? 0 : game_time_get_time();
}

static int game_init(int strings, int data) {
    *word(HALTED) = 1;
    CDECL_FN(void, 0x538fb0, uint32_t)(seed_clock(0x58f304));
    CDECL_FN(void, 0x6257e0, uint32_t)(seed_clock(0x58f30f));
    if (!strings) {
        CDECL_FN(void, 0x626450, int)(0);
    } else {
        THIS_FN(void, 0x6168f0, void *, int)(game_at(STRINGS), 0xc320);
        if (CDECL_FN(int, 0x616a00, void)()) return 1;
        button_labels();
    }
    CDECL_FN(void, 0x455eb0, void)();
    if (CDECL_FN(int, 0x5873c0, int)(data)) return 1;
    CDECL_FN(void, 0x50f3d0, void)();
    *word(0x9b7b00) = (int32_t)game_va(0x75ae4c);
    *word(0x9b7b04) = (int32_t)game_va(0x75ae78);
    *word(0x9b7b0c) = (int32_t)game_va(0x75ae20);
    return 0;
}

static void strings_close(void) { strings_close_inline(); }

static int game_reload(int rebuild, int data) {
    if (rebuild) interface_close();
    strings_close_inline();
    if (game_init(1, data)) return 1;
    if (rebuild) desktop_init(1);
    *word(HALTED) = 0;
    return 0;
}

_Static_assert(offsetof(struct faction_def, leader_name) == 0x34 && offsetof(struct faction_def, leader_title) == 0x4c &&
                   offsetof(struct faction_def, noun) == 0x2e4 && offsetof(struct faction_def, noun_gender) == 0x2fc &&
                   offsetof(struct faction_def, noun_plural) == 0x300,
               "the faction words the parse slots take");

// ---- The scenario's opening message (in front_end and net_start) ----------------------------------------------------------

// The player's faction's words and the game's numbers put into the parse slots, and the scenario's INTRO popup. The
// hotseat start also fills slot 0 with the game's title.
static void scenario_intro(int also_slot_0) {
    int f = *word(PLAYER);
    struct faction_def *d = &game_faction_defs[f];
    *game_parse_plural = 0;
    *game_parse_gender = d->leader_female;
    game_parse_says(1, d->leader_title, -1, -1);
    *game_parse_plural = 0;
    *game_parse_gender = d->leader_female;
    game_parse_says(2, d->leader_name, -1, -1);
    *game_parse_gender = d->noun_gender;
    *game_parse_plural = d->noun_plural;
    game_parse_says(3, d->noun, -1, -1);
    char *s = text(STRBUF);
    s[0] = 0;
    strcat(s, label(0));
    strcat(s, text(0x682820));
    CDECL_FN(void, 0x5c89b0, char *)(s);
    game_parse_says(4, s, -1, -1);
    if (also_slot_0) game_parse_says(0, s, -1, -1);
    game_parse_num(0, *word(0x94b4c0));
    game_parse_num(1, *word(0x94b4c4));
    game_parse_num(2, CDECL_FN(int, 0x5ac110, int, int)(*word(PLAYER), *word(GAME_RULES) & 0x1000));
    game_parse_num(3, *word(0x94b4d4));
}

// ---- net_start (0x58db30) -------------------------------------------------------------------------------------------------

enum {
    NET_DAEMON = 0x93cd90,     // the network game's object
    NET_LINK = 0x80a6f8,
    NET_SETTINGS = 0x90e8e2,   // the host's settings as they came over the network (bytes, then words)
    NET_PLAYERS = 0x93d4f8,    // how many players
    NET_PLAYER_FACTION = 0x93d6bc,  // each player's faction (a byte, 0x19c apart)
    NET_PLAYER_BYTES = 0x19c,
    NET_KIND = 0x90e778,       // 0 a new random game, 2 and 3 a scenario or saved game
    NET_READY = 0x93e8d8,
    HUMANS = 0x9a64e8,
    MAP_SIZE = 0x94a2a0,       // the world size and its map's width and height
};

// The network state net_start clears when it leaves.
static const uint32_t net_clear_words[] = {0x93e8c0, 0x93e8c4, 0x93e8c8, 0x93e8cc, 0x93e8f0, 0x93e8ec, 0x93e8fc, 0x93e8f8,
                                            0x93e90c, 0x93e938, 0x93e930, 0x93e934, 0x93e95c, 0x93e958, 0x93e8e0, 0x93e8e4,
                                            0x93e8e8, 0x93e954, 0x93e950, 0x93e940, 0x93e93c, 0x93e944, 0x93e8d0, 0x93e8d4,
                                            0x93e968, 0x93e964, 0x93e8d8, 0x93e8dc};

static void net_clear(void) {
    for (size_t i = 0; i < sizeof net_clear_words / sizeof net_clear_words[0]; i++) *word(net_clear_words[i]) = 0;
    *word(0x93e960) = 0xff;
    *word(0x93e908) = 0;
    memset(game_at(0x93e910), 0, 0x20);
    THIS_FN(void, 0x5900d0, void *)(game_at(0x93e230));
    THIS_FN(void, 0x4e25b0, void *)(game_at(NET_DAEMON));
}

static void net_humans(void) {
    int n = *word(NET_PLAYERS);
    int8_t factions[64];
    if (n > 64) n = 64;
    for (int i = 0; i < n; i++) factions[i] = *(int8_t *)game_at(NET_PLAYER_FACTION + (uint32_t)i * NET_PLAYER_BYTES);
    *(uint8_t *)game_at(HUMANS) = n >= 1 ? frontend_human_bits(factions, n) : 0;
}

// The host's state bits and the Alien Crossfire option taken from the settings.
static void net_state_bits(void) {
    *game_state |= (uint32_t)*word(0x90e8f0) & 0x1800000;
    if (*(uint8_t *)game_at(0x90e8f4) & 0x10) *word(0x9a681c) |= 0x10;
    else *word(0x9a681c) &= ~0x10;
}

static int front_end(int hotseat);

static int net_start(int lobby) {
    int result = 1;
    *word(NET) = 1;
    CDECL_FN(void, 0x626450, int)(0);
    THIS_FN(void, 0x481e90, void *)(game_at(NET_LINK));
    if (lobby) {
        *word(0x93cdd8) = 0xdc;
        *word(0x93cddc) = 0x100dc;
        *word(0x93ce68) |= 1;
    } else if (THIS_FN(int, 0x52df30, void *, int)(game_at(NET_DAEMON), 0)) {
        goto leave;
    }
    if (*word(PBEM)) {
        *word(NET) = 0;
        int r = front_end(1);
        if (r == 0) return 0;
        *word(PBEM) = 0;
        return r;
    }
    *word(NET_READY) = 0;
    if (*word(LEAVE) || THIS_FN(int, 0x482490, void *)(game_at(NET_LINK)) < 1) {
        net_clear();
        goto leave;
    }
    *word(0x9a64c4) = *(int8_t *)game_at(NET_SETTINGS);
    *word(GAME_RULES) = *word(0x90e8ec);
    net_state_bits();
    if (*word(NET_HOST)) {
        net_humans();
        if (*word(NET_KIND) == 0) {
            if (CDECL_FN(int, 0x5fd550, char *, char *)((char *)ptr(0x691afc), text(0x68f8cc))) {
                *word(MAP_SIZE) = 2;
                *word(0x949870) = 0x28;
                *word(0x949874) = 0x50;
            } else {
                int32_t w[32] = {0}, h[32] = {0};
                CDECL_FN(char *, 0x5fd570, void)();
                int n = CDECL_FN(int, 0x5fd740, void)();
                if (n > 32) n = 32;
                for (int i = 0; i < n; i++) {
                    CDECL_FN(char *, 0x5fd570, void)();
                    CDECL_FN(char *, 0x5fd670, void)();
                    w[i] = CDECL_FN(int, 0x5fd740, void)();
                    h[i] = CDECL_FN(int, 0x5fd740, void)();
                }
                int8_t chosen = *(int8_t *)game_at(0x90e8e6);
                int size = chosen == -1 ? game_rand() % 5 : chosen;
                *word(MAP_SIZE) = size;
                *word(0x949870) = w[size] * 2;
                *word(0x949874) = h[size];
            }
            CDECL_FN(void, 0x590ed0, void)();
            THIS_FN(void, 0x59a220, void *)(game_at(0x945b00));
            *word(0x90d91c) |= 8;
            int ocean = *word(NET) ? 0 : setupdlg_random_ocean(game_rand());
            game_map_settings[1] = ocean;
            game_map_settings[2] = 2 - ocean;
            game_rand();
            game_map_settings[1] = *(int8_t *)game_at(0x90e8e7);
            game_map_settings[4] = 1;
            game_map_settings[3] = *(int8_t *)game_at(0x90e8e8);
            game_map_settings[5] = *(int8_t *)game_at(0x90e8ea);
            game_map_settings[6] = *(int8_t *)game_at(0x90e8e9);
            CDECL_FN(void, 0x5c86e0, void)();
        }
        int kind = *word(NET_KIND);
        if (kind != 3 && kind != 2) {
            *word(0x9a64c8) = 0;
            CDECL_FN(void, 0x5b3920, int)(0);
        }
    }
    {
        int n = *word(NET_PLAYERS);
        for (int i = 0; i < n; i++) {
            int f = *(int8_t *)game_at(NET_PLAYER_FACTION + (uint32_t)i * NET_PLAYER_BYTES);
            *word(0x96ea68 + (uint32_t)f * 0x20cc) = *word(0x90de8c + (uint32_t)i * 0x17c);
        }
    }
    net_state_bits();
    *word(0x9a64e0) = *(uint8_t *)game_at(0x90e8e3);
    *word(PLAYER) = THIS_FN(int, 0x4e2610, void *, int)(game_at(NET_DAEMON), *word(0x93d4f0));
    if (*word(NET_KIND) == 3) {
        *game_state |= 0x10;
        if (THIS_FN(int, 0x52ed40, void *)(game_at(NET_DAEMON))) {
            CDECL_FN(void, 0x6272f0, void)();
            result = 1;
            goto leave;
        }
        if (*word(NET_HOST)) CDECL_FN(void, 0x5b0a30, void)();
    } else {
        *game_state &= ~0x10u;
    }
    CDECL_FN(void, 0x626230, void)();
    if (*word(NET_HOST)) {
        net_humans();
        THIS_FN(void, 0x52f520, void *)(game_at(NET_DAEMON));
        THIS_FN(void, 0x52e900, void *)(game_at(NET_DAEMON));
    } else {
        memcpy(game_at(0x68fb4c), game_at(0x68fb20), 0xb * 4);
        if (*word(NET_READY) < 8) {
            while (!*word(LEAVE)) {
                THIS_FN(void, 0x530320, void *)(game_at(NET_DAEMON));
                CDECL_FN(void, 0x5fc8f0, void)();
                if (*word(NET_READY) >= 8) break;
            }
        }
    }
    if (*word(NET_KIND) == 3) {
        interface_close();
        strings_close_inline();
        if (!game_init(1, 0)) {
            desktop_init(1);
            *word(HALTED) = 0;
        }
    }
    THIS_FN(void, 0x5900d0, void *)(game_at(0x93e230));
    if (!*word(LOADED_FACTION)) CDECL_FN(void, 0x589180, int)(*word(PLAYER));
    if (*word(NET_KIND) == 3) {
        scenario_intro(0);
        game_x_pop2(text(0x68f8e8), text(0x68f8e0), 0);
    }
    result = *word(LEAVE);
    if (!result) return 0;
leave:
    CDECL_FN(void, 0x626450, int)(0);
    net_clear();
    *word(NET) = 0;
    return result;
}

// ---- front_end (0x58e360) -------------------------------------------------------------------------------------------------

enum { POPUP_SIZE = 0x5400, POP_PICKED = 0xa44, SETUPWIN_SIZE = 0x16a0, SW_PARENT = 0xa40 };

static void popup_end(uint8_t *pop) {
    *(uint32_t *)pop = game_va(0x6695c8);
    *(uint32_t *)(pop + 0x444) = game_va(0x6695c0);
    game_popup_close(pop);
    *(uint32_t *)(pop + 0x3230) = game_va(0x669d58);
    *(uint32_t *)(pop + 0x3674) = game_va(0x669d50);
    game_scroll_close(pop + 0x3230);
    game_flat_button_dtor(pop + 0x4828);
    game_flat_button_dtor(pop + 0x3cdc);
    game_graphic_win_dtor(pop + 0x3230);
    game_base_pop_dtor(pop);
}

// The title screen's picture names, for front_end's set-up and for the top of its loop (the same names at other addresses).
static const uint32_t splash_names[2][4] = {{0x68f908, 0x68f918, 0x68f928, 0x68f938}, {0x68f948, 0x68f958, 0x68f968, 0x68f978}};

// The title screen's window made if it is not up (answering 0 when it cannot be made, after taking it down if its set-up
// failed), and the picture drawn into it and shown.
static struct game_win *splash_window(int at_loop) {
    const char *name = text(splash_names[at_loop][frontend_splash_pick(*game_expansion, *word(SCREEN_W))]);
    if (!ptr(TOP_WIN)) {
        void *p = game_new(0xa14);
        struct game_win *win = p ? graphic_win_ctor(p) : NULL;
        *word(TOP_WIN) = (int32_t)(intptr_t)win;
        if (!win) return NULL;
        if (graphic_win_init(win, 0, 0, *word(SCREEN_W), *word(SCREEN_H), NULL, 0x400000, NULL, NULL, NULL)) {
            splash_close();
            return ptr(TOP_WIN);
        }
    }
    graphic_win_fill(ptr(TOP_WIN), 0);
    splash_draw(name);
    palette_set(game_at(PALETTE));
    struct game_win *win = ptr(TOP_WIN);
    UI_VCALL(void(UI_THIS *)(void *, int), win, 0x4, 0);
    game_do_all_draws();
    *word(ACTIVE_WIN) = *word(TOP_WIN);
    return ptr(TOP_WIN);
}

static void sw_ctor(uint8_t *sw) { THIS_FN(void *, 0x4ad880, void *)(sw); }
static void sw_dtor(uint8_t *sw) { THIS_FN(void, 0x4ae790, void *)(sw); }

static void reload_after_load(void) {
    if (*word(LOAD_RELOAD)) {
        strings_close_inline();
        if (!game_init(1, 0)) *word(HALTED) = 0;
    }
}

static void enter_loaded_game(void) {
    *word(LOADED_FACTION) = *word(PLAYER);
    *game_state |= 0x80000e0;
}

static int UI_CDECL front_end(int hotseat) {
    uint8_t sw[SETUPWIN_SIZE] __attribute__((aligned(16)));
    uint8_t pop[POPUP_SIZE] __attribute__((aligned(16)));
    sw_ctor(sw);
    game_popup_ctor(pop);
    if (!hotseat) {
        *word(PBEM) = 0;
        CDECL_FN(void, 0x51e3c0, void)();
    }
    game_prefs_load(0);
    game_prefs_use();
    if (!hotseat && (*word(PREFS) & PREF_OPENING_SOUND)) {
        game_wave_load_flags(game_at(OPENING_WAVE), text(0x68f8f4), 2);
        game_wave_play(game_at(OPENING_WAVE));
    }
    if (*word(0x94b464) & 0x20000000) *word(0x6970dc) &= ~4;
    else *word(0x6970dc) |= 4;
    *(int32_t *)(sw + SW_PARENT) = (int32_t)(intptr_t)splash_window(0);
    *word(0x945f48) = 0;

    int choice;
    for (;;) {
        // The top of the loop: the picture drawn again (the window made again if a dialog took it down).
        splash_window(1);
        *(int32_t *)(sw + SW_PARENT) = *word(TOP_WIN);
        game_prefs_load(0);
        game_prefs_use();
        game_popup_start(pop, text(POP_FILE), text(hotseat ? 0x68f988 : 0x68f990), -1, 0, 0, 0);
        if (!hotseat) *(int32_t *)(pop + POP_PICKED) = *word(TOP_CHOICE);
        choice = THIS_FN(int, 0x4adb20, void *, void *, int, int)(sw, pop, 1, 0);
        if (choice < 0 || choice == 6) {
            popup_end(pop);
            sw_dtor(sw);
            return 1;
        }
        if (!hotseat) {
            *word(TOP_CHOICE) = choice;
            game_prefs_save(0);
        } else if (choice > 0) {
            choice++;  // the hotseat menu has no Quick Start
        }

        int r;
        switch (choice) {
        case 0:  // Start Game
        case 1:  // Quick Start
            r = CDECL_FN(int, 0x58d6b0, int)(choice == 1);
            goto answered;
        case 2:  // Scenario
            if (hotseat) {
                r = 0;
                goto load_or_edit;
            }
            r = THIS_FN(int, 0x4adaf0, void *, char *, int, int)(sw, text(0x68f998), 1, 0);
            if (r < 0) goto again;
            if (r == 1) {
                CDECL_FN(int, 0x58ced0, int)(1);
                for (uint32_t a = 0x94a2a4; a <= 0x94a2b8; a += 4) *word(a) = 1;
                CDECL_FN(void, 0x591040, void)();
                CDECL_FN(int, 0x589d30, int)(3);
                *word(0x9a64c8) = 0;
                CDECL_FN(void, 0x5b3920, int)(1);
                enter_loaded_game();
                goto fade_always;
            }
            if (r == 2) {
                r = CDECL_FN(int, 0x5ab600, void)();
                if (r) goto again;
                CDECL_FN(int, 0x589d30, int)(3);
                *word(0x9a64c8) = 0;
                CDECL_FN(void, 0x5b3920, int)(1);
                enter_loaded_game();
                goto done;
            }
        load_or_edit: {
            // Load a scenario (r 0) or edit one (the scenario menu's other lines).
            int was_pbem = *word(PBEM);
            int loaded = CDECL_FN(int, 0x5aaab0, int, int)(1, 0);
            *word(PBEM) = was_pbem && !*word(NET) ? 1 : 0;
            if (loaded) goto again;
            reload_after_load();
            if (r) {
                enter_loaded_game();
                goto done;
            }
            r = CDECL_FN(int, 0x589d30, int)(2);
            if (r) {
                CDECL_FN(int, 0x5873c0, int)(1);
                goto again;
            }
            *word(LOADED_FACTION) = *word(PLAYER);
            scenario_intro(1);
            game_x_pop2(text(0x68f9b0), text(0x68f9a8), 0);
            game_console_set_move(game_at(CONSOLE), 1);
            goto done;
        }
        case 3:  // Load Game
            *word(0x945d78) = hotseat;
            r = CDECL_FN(int, 0x5aaab0, int, int)(0, 0);
            *word(0x945d78) = 0;
            if (r) goto again;
            *word(LOADED_FACTION) = *word(PLAYER);
            reload_after_load();
            goto done;
        case 4:  // Multiplayer
            r = net_start(0);
            goto answered;
        case 5:  // Credits
            game_show_credits();
            goto again;
        default:
            goto done;
        }
    answered:
        if (!r) goto done;
    again:
        if (*word(LEAVE)) goto done;
    }
done:
    if (hotseat) goto fade_if_playing;
fade_always:
    if (*word(PREFS) & PREF_OPENING_SOUND) goto fade;
fade_if_playing:
    if (!game_wave_is_playing(game_at(OPENING_WAVE))) goto end;
fade:
    game_sound_fade(game_at(OPENING_WAVE), 3000);
    game_wave_unload(game_at(OPENING_WAVE));
end:;
    int leave = *word(LEAVE);
    popup_end(pop);
    sw_dtor(sw);
    return leave;
}

// ---- Hooks ------------------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec  // push ebp; mov ebp, esp

static const struct hook frontend_hooks[] = {
    UI_HOOK(0x5882f0, find_font, PROLOGUE, 0x53, 0x56, 0x57),                                       // push ebx; push esi; push edi
    UI_HOOK(0x588340, scroll_look_default, 0xc7, 0x05, 0xf4, 0x8d, 0x9b, 0x00, 0x88, 0x1d, 0x79, 0x00),  // mov [0x9b8df4], ...
    UI_HOOK(0x5883d0, scroll_look_basewin, 0xc7, 0x05, 0xf4, 0x8d, 0x9b, 0x00, 0x30, 0xde, 0x78, 0x00),
    UI_HOOK(0x588460, pop_style_default, 0xa1, 0x60, 0x57, 0x94, 0x00),                             // mov eax, [0x945760]
    UI_HOOK(0x5888e0, pop_style_tutorial, 0xa1, 0xf8, 0x57, 0x94, 0x00),
    UI_HOOK(0x5889c0, pop_fonts_default, 0xa1, 0x08, 0x58, 0x94, 0x00),
    UI_HOOK(0x588aa0, fonts_setup, PROLOGUE, 0x83, 0xec, 0x08),                                    // sub esp, 8
    UI_HOOK(0x589330, time_controls, PROLOGUE, 0x81, 0xec, 0xf0, 0x00, 0x00, 0x00),                // sub esp, 0xf0
    UI_HOOK(0x5898a0, faction_blurb, PROLOGUE, 0xa1, 0x88, 0x64, 0x9a, 0x00),                      // mov eax, [0x9a6488]
    UI_HOOK(0x589b20, splash_close, 0xb8, 0xb0, 0x56, 0x91, 0x00),  // mov eax, 0x9156b0 (the Console)
    UI_HOOK(0x589a30, splash_draw, PROLOGUE, 0x6a, 0xff, 0x68, 0x60, 0x02, 0x66, 0x00),            // push -1; push handler
    UI_HOOK(0x58db30, net_start, PROLOGUE, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),                    // sub esp, 0x100
    UI_HOOK(0x58e360, front_end, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xff),        // mov eax, fs:[0]; push -1
    UI_HOOK(0x58ee60, desktop_init, PROLOGUE, 0xa1, 0x84, 0x92, 0x93, 0x00),                       // mov eax, [0x939284]
    UI_HOOK(0x58eff0, interface_close, 0xb9, 0xb0, 0xf2, 0x71, 0x00),                              // mov ecx, 0x71f2b0
    UI_HOOK(0x58f040, system_init, PROLOGUE, 0x6a, 0xff, 0x68, 0xe2, 0x0b, 0x66, 0x00),
    UI_HOOK(0x58f2f0, game_init, PROLOGUE, 0x56, 0x8b, 0x35, 0x68, 0x93, 0x66, 0x00),              // push esi; mov esi, [timeGetTime]
    UI_HOOK(0x58f450, game_reload, PROLOGUE, 0x56, 0x8b, 0x75, 0x08),                              // push esi; mov esi, [ebp+8]
};

// Written, not hooked (see the header): kept so the compiler checks them.
void (*const frontend_unhooked[])(void) = {pop_style_small_12, pop_fonts_interlude, system_close, strings_close};

struct hook_module frontend_module = {"frontend", frontend_hooks, UI_HOOK_COUNT(frontend_hooks), NULL, NULL, -1};
