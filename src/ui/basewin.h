// The base screen (BaseWin): the object's layout and the pure helpers of basewin.c. See basewin.c for what the window is.
//
// The struct overlays the original's object (the global at 0x6a7628, 0x47838 bytes), which the rest of the game reaches by
// absolute address (the production picker inside it, its 22 buttons, its current base). Field names say what a field holds
// as far as the code read so far shows; a name marked "(Thinker)" is Thinker's and has not been checked against the
// disassembly yet.
#pragma once

#include <stdint.h>

#include "../engine/game.h"
#include "../engine/text.h"
#include "ui.h"

enum {
    BW_BUTTONS = 22,              // the screen's row of FlatButtons (OK, RENAME, the tabs, CHANGE, HURRY, ...)
    BW_SCROLLS = 3,
    BW_SCROLL_SIZE = 0x214c,      // a Scroll as the base screen holds it (Chiron's struct game_scroll is padded to 0x2150)
    BW_PRODPICKER_SIZE = 0xa840,  // src/ui/prodpicker.c
    BW_GRAPHIC_WIN_SIZE = 0xa14,
    BW_MODEL_SIZE = 0x14d0,       // the 3-D model viewer, as in DesignWin
    BW_RENDER_SIZE = 0x22480,     // the map view of the base's surroundings (a Console-like object with a MapWin at 0x21a6c in it)
    BW_RENDER_MAPWIN = 0x21a6c,
};

// The button whose place the alien factions' button takes, and the one shown only in the scenario editor's mode.
enum { BW_BUTTON_ALIEN_SWAP = 16, BW_BUTTON_EDITOR = 21 };
// The governor's buttons: its four priorities (explore, discover, build, conquer: 4 to 7) and the governor itself (8).
enum { BW_BUTTON_GOV_FIRST = 4, BW_BUTTON_GOVERNOR = 8 };
// The panels' frames, by their place in `rects` (Thinker's names, not all checked against the drawing yet).
enum {
    BW_RECT_SUPPORT_1, BW_RECT_SUPPORT_2, BW_RECT_SUPPORT_TAB, BW_RECT_RES_WINDOW, BW_RECT_FACILITY_1, BW_RECT_FACILITY_2,
    BW_RECT_FACILITY_3, BW_RECT_COMMERCE, BW_RECT_COMMERCE_LABEL, BW_RECT_GOVERNOR, BW_RECT_NUTRIENT_1, BW_RECT_NUTRIENT_2,
    BW_RECT_NUTRIENT_3, BW_RECT_GARRISON, BW_RECT_ENERGY_ALLOC, BW_RECT_EXPENSES, BW_RECT_POP, BW_RECT_PRODUCTION,
    BW_RECT_QUEUE_TITLE, BW_RECT_QUEUE_LIST, BW_RECT_QUEUE_PANEL, BW_RECT_BASE_NAME, BW_RECT_INEFFIC, BW_RECTS
};
// The three tabs of the resource panel (buttons 10, 11 and 9 for tabs 0, 1 and 2).
enum { BW_TAB_BUTTON_0 = 10, BW_TAB_BUTTON_1 = 11, BW_TAB_BUTTON_2 = 9 };

struct game_basewin {
    struct game_win win;     // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;  // 0x444
    GAME_PAD(0x9cc, 0xa14);
    void **iface_vtable;     // 0xa14: the sub interface, which makes the main screen send its clicks and moves here
    int32_t iface_mode;      // 0xa18
    uint8_t prodpicker[BW_PRODPICKER_SIZE];  // 0xa1c: the production picker (src/ui/prodpicker.c)
    uint8_t panel_win[BW_GRAPHIC_WIN_SIZE];  // 0xb25c: a second GraphicWin
    struct game_sprite sprite_a[2];          // 0xbc70
    struct game_sprite sprite_b[2];          // 0xbcc8
    struct game_sprite sprite_c[2];          // 0xbd20
    struct game_sprite sprite_d, sprite_e, sprite_f;  // 0xbd78
    struct game_sprite sprite_g[3];          // 0xbdfc
    struct game_flat_button alien_button;    // 0xbe80: shown in button 16's place for an alien faction's base
    struct game_sprite sprite_h[42];         // 0xc9cc
    struct game_sprite sprite_i[7];          // 0xd104
    struct game_buffer buffer_a;             // 0xd238
    struct game_flat_button button[BW_BUTTONS];  // 0xd7c0
    int32_t words_1d048[64];                 // 0x1d048
    struct game_time timer;                  // 0x1d148
    uint8_t model[BW_MODEL_SIZE];            // 0x1d170
    float angles[3];                         // 0x1e640: the model's view, as angles (init: 0, 0, 0.785)
    float matrix[9];                         // 0x1e64c: the view's matrix made from them (its last row turned round)
    int32_t f1e670;
    uint8_t render[BW_RENDER_SIZE];          // 0x1e674
    int32_t f40af4, f40af8;                  // init puts 0 in both
    int32_t res_tab;                         // 0x40afc: the resource panel's tab (0, 1 or 2), which on_redraw shows on buttons 10, 11 and 9
    int32_t hover_tile_id, hover_tile_state; // 0x40b00 (Thinker; init puts -1 in the first)
    int32_t f40b08;
    int32_t base_id;                         // 0x40b0c: the base shown
    int32_t facility_scroll;                 // 0x40b10: the facility list's first line (on_scrolled sets it)
    int32_t support_scroll;                  // 0x40b14: the supported units' first (on_iface_scrolled sets it)
    int32_t words_40b18[15];                 // 0x40b18 .. 0x40b50 (Thinker: support_overflow_flag, zoom_active, queue_count, ...);
                                             // init puts -1 in 1, 2 and 3 and 0 in 5, 6 and 10
    int32_t hover;                           // 0x40b54: what the mouse is over; on_status puts -1 in it
    int32_t f40b58;                          // init puts 0xdf in it
    struct ui_rect rects[BW_RECTS];          // 0x40b5c: the panels' frames (BW_RECT_*), laid out by init
    int32_t words_40ccc[4];
    struct ui_rect rect_tut_support;         // 0x40cdc (Thinker)
    int32_t words_40cec[12];
    struct ui_rect rect_misc;                // 0x40d1c (Thinker), laid out by init
    struct ui_rect button_rect[BW_BUTTONS];  // 0x40d2c: where init puts each button (those of 14 and 15 are left alone, and 17's is
                                             // set only on an 800-pixel-wide screen); the alien button takes 16's
    struct font font;                        // 0x40e8c
    struct game_spot spot_a, spot_b;         // 0x40eb4
    struct game_buffer buffer_b;             // 0x40ecc
    uint8_t scroll[BW_SCROLLS][BW_SCROLL_SIZE];  // 0x41454: the facility list's, ... (the second is hidden when the screen closes)
};
GAME_AT(struct game_basewin, iface_vtable, 0xa14);
GAME_AT(struct game_basewin, prodpicker, 0xa1c);
GAME_AT(struct game_basewin, panel_win, 0xb25c);
GAME_AT(struct game_basewin, sprite_a, 0xbc70);
GAME_AT(struct game_basewin, sprite_b, 0xbcc8);
GAME_AT(struct game_basewin, sprite_c, 0xbd20);
GAME_AT(struct game_basewin, sprite_d, 0xbd78);
GAME_AT(struct game_basewin, sprite_e, 0xbda4);
GAME_AT(struct game_basewin, sprite_f, 0xbdd0);
GAME_AT(struct game_basewin, sprite_g, 0xbdfc);
GAME_AT(struct game_basewin, alien_button, 0xbe80);
GAME_AT(struct game_basewin, sprite_h, 0xc9cc);
GAME_AT(struct game_basewin, sprite_i, 0xd104);
GAME_AT(struct game_basewin, buffer_a, 0xd238);
GAME_AT(struct game_basewin, button, 0xd7c0);
GAME_AT(struct game_basewin, words_1d048, 0x1d048);
GAME_AT(struct game_basewin, timer, 0x1d148);
GAME_AT(struct game_basewin, model, 0x1d170);
GAME_AT(struct game_basewin, render, 0x1e674);
GAME_AT(struct game_basewin, res_tab, 0x40afc);
GAME_AT(struct game_basewin, base_id, 0x40b0c);
GAME_AT(struct game_basewin, facility_scroll, 0x40b10);
GAME_AT(struct game_basewin, support_scroll, 0x40b14);
GAME_AT(struct game_basewin, hover, 0x40b54);
GAME_AT(struct game_basewin, rects, 0x40b5c);
GAME_AT(struct game_basewin, words_40ccc, 0x40ccc);
GAME_AT(struct game_basewin, rect_tut_support, 0x40cdc);
GAME_AT(struct game_basewin, rect_misc, 0x40d1c);
GAME_AT(struct game_basewin, button_rect, 0x40d2c);
GAME_AT(struct game_basewin, angles, 0x1e640);
GAME_AT(struct game_basewin, matrix, 0x1e64c);
GAME_AT(struct game_basewin, words_40b18, 0x40b18);
GAME_AT(struct game_basewin, font, 0x40e8c);
GAME_AT(struct game_basewin, spot_a, 0x40eb4);
GAME_AT(struct game_basewin, spot_b, 0x40ec0);
GAME_AT(struct game_basewin, buffer_b, 0x40ecc);
GAME_AT(struct game_basewin, scroll, 0x41454);
_Static_assert(sizeof(struct game_basewin) == 0x47838, "layout of the game's BaseWin");

// ---- Pure helpers (tests/ui_basewin.c) -------------------------------------------------------------------------------

// What on_status shows in the place of button `i` when the screen opens: BW_SHOW_BUTTON (the button), BW_SHOW_ALIEN (the alien
// faction's button instead of button 16) or BW_SHOW_NONE (button 21, outside the scenario editor's mode, stays as it was).
enum { BW_SHOW_NONE = 0, BW_SHOW_BUTTON = 1, BW_SHOW_ALIEN = 2 };
int basewin_status_shows(int i, int alien_faction, int editor_mode);

// The state on_redraw gives the resource panel's tab button `button` (9, 10 or 11) for the tab shown: 1 for the tab's own button.
int basewin_tab_button_state(int button, int tab);

// Whether the governor's priority button `k` (0 to 3: explore, discover, build, conquer) is shown set: for a human faction's base,
// when the base's governor word has the priority's bit (0x1000000 << k) and is on (its top bit); for an AI's, when the faction's
// AI weight for it (ai_growth, ai_tech, ai_wealth, ai_power) is nonzero.
int basewin_gov_button_on(int k, uint32_t governor, int human, int32_t ai_weight);

// The main interface's panels the layout is fitted to (0x7af5a0, 0x7af5b0, 0x7af5c0 and 0x7af5d0).
enum { BW_PANEL_A, BW_PANEL_B, BW_PANEL_C, BW_PANEL_D, BW_PANELS };
// Init's layout: the panels' frames (rects, rect_misc) and the places of buttons 0, 1, 12, 13, 16, 20 and 21, for a screen 800
// pixels wide (`wide` 0) or wider, the main interface's panels and the room above its top (`room`, used only when 800 wide). Also
// zeroes words_40b18[5] and [6], as init does at that point. Returns the window's height.
int basewin_layout(struct game_basewin *bw, int wide, const struct ui_rect panel[BW_PANELS], int room);

// The nutrients panel's grid (draw_nutrients, 0x411240): the columns and rows of boxes for `total` boxes (the base's growth cost) in
// an area w by h, `factor` being the faction's cost factor. Narrow boxes: as many columns as the factor, doubled until the rows fit
// twice over in the height; otherwise the smallest square that holds them, and two more columns.
void basewin_box_grid(int total, int factor, int w, int h, int *cols, int *rows);
// The turns shown below the grid: 1 when the base needs nothing more; with a surplus, the turns to fill the rest and one more; with a
// loss, the turns to empty the store and one more; with neither, `fallback` (the original uses its flag argument there).
int basewin_growth_turns(int need, int surplus, int stored, int fallback);
// The citizens' panel (draw_pop, 0x414b40): the mood of worker `i` (0 talent, 1 content, 2 drone, 3 superdrone; the specialists
// are counted out of the drones and superdrones), and how far apart the citizens are drawn: the panel's height for one, else the
// room left after one over the others, at least 1 and at most the height.
int basewin_citizen_mood(int i, int pop, int specialists, int talents, int drones, int superdrones);
int basewin_citizen_step(int pop, int w, int h);
// The units-supported panel (draw_supported, 0x40c850): its columns (as many units as fit in the width less the Scroll's 12, 1 to
// 3) and rows (enough for `count`, 1 to 3).
void basewin_support_grid(int count, int area_w, int unit_w, int *cols, int *rows);
// The energy allocation (draw_energy_alloc, 0x411980): the base's energy (held to 0..9999) split as psych, economy and labs for
// the faction's allocation in tenths (economy the rest of ten): psych first, rounded; the economy rounded, out of what is left;
// the labs whatever remains.
void basewin_energy_split(int psych, int labs, int energy, int split[3]);
// The expenses' icons (draw_expenses, 0x412aa0): their step, `scale` (194) over the largest row held between `lo` and `hi` (1
// and 5; the original divides as floats and truncates), and how many fit in 194 pixels (one more than whole steps).
int basewin_icon_step(int most, float scale, float lo, float hi, int *fit);
// A change of production's retooling penalty (production, 0x417040): the rows a base keeps of `rows`, all of the first `exemption`
// and of the rest 100 - `penalty` percent (truncated).
int basewin_retool_kept(int rows, int exemption, int penalty);
// The map of the base's squares (draw_farm, 0x40f0f0): half a square's height in pixels at the icon scale num / den (50 when num
// is not above 0), as twice a quarter of one more than it.
int basewin_farm_half(int num, int den);
// A drag on the base screen (on_mouse_move, 0x41b1f0, and on_iface_mouse_move, 0x41df50): the hover word after a move over a
// spot of kind `kind`, the drag having been pressed on one of `press_kind` (0 a square of the resource map, 1 a citizen). 2 over
// another kind or another spot, 1 over the one pressed (`same`); for a square pressed off the map's squares (`known` 0) it stays
// `hover`.
int basewin_drag_hover(int hover, int press_kind, int kind, int same, int known);
// The cursor a drag shows (a sprite's address in the game): `type` 1 for a square, 4 + the specialist's type for a citizen; the
// alien factions' look or the human ones'; over the window or (`panel`) the larger ones over the main screen's panel.
uint32_t basewin_drag_cursor(int type, int alien, int panel);
// The resource map's diamond grid (farm_get, 0x409100): the cell under the point (x, y) of the map's frame `map` (the grid,
// 0x180 by 0xc0, centred in the frame's width at its top), as the offset (dx, dy) of the cell's middle square from the base, and
// the point within the cell (px, py: 96 by 48). Returns 0 off the grid.
int basewin_farm_cell(int x, int y, const struct ui_rect *map, int *dx, int *dy, int *px, int *py);

// A base gone (base_killed, 0x41a620), for the screen showing base `shown`: the screen's base number afterwards, the same one
// for a base after it, one less for a base before it, and -1 when it was the screen's own base (the screen is closed).
int basewin_after_kill(int shown, int killed);

// Whether a unit at (vx, vy) supported by base `home` concerns the screen showing base `shown` at (bx, by) (check_veh,
// 0x41a8b0): it stands on the base's square or the base supports it.
int basewin_veh_concerns(int vx, int vy, int home, int bx, int by, int shown);
