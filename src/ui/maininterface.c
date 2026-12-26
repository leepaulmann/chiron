// The main screen's window, the game's MainInterface: one global object (0x7ae820, 0x25090 bytes) built by a static
// initializer and destroyed by an atexit handler. It is the window that covers the whole screen (its Buffer, 0x7aec64,
// is what every screen draws into) and it holds the bottom panel: the menu and mode buttons, the info boxes' frames,
// the end-turn button with its movie (turn.flc), the message ticker, the date box and, in the scenario editor, the
// editor's box and brush buttons.
//
// The window does not handle the mouse itself: the game keeps a stack of interface modes (0x7ae778, its top at
// 0x7d392c) and a table of sub interfaces by mode (0x7ae7f0, twelve of them: the main screen's own, the base screen's,
// the reports'...), and each of the window's mouse, button and list events is handed to the sub interface of the mode
// on top (unless the word at 0x68f21c holds the game's input). The main screen's own sub interface (mode 0) lives in
// the object at 0xa14; its vtable (0x66c544) holds the panel's handlers: becoming the one in front or leaving it, the
// clicks on the panel's boxes, the end-turn button and its bubble, the hover over the status strip, the group and
// button handlers. Pushing and popping modes (set_iface_mode and release_iface_mode, 0x45d310/0x45d380) and set_alert
// (0x45d2a0) belong to the transitions (see transitions.md) and are called through their game_* pointers.
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=maininterface gives
// every function here back. The object keeps the original's layout and the toolkit is called directly; the game
// functions Chiron has not rebuilt, and those of other screens, are called at their game addresses, so their hooks
// (and quiet.c's) stay in front.
//
// STATUS. Hooked, each proven by a planted wrong value that changed a scene's snaps or state (maininterface.scene,
// maininterface_calls.scene):
//   init 0x459680 (the end-turn font a size up: the panel's labels), ctor 0x45ef10 (the sub interface left with its
//   base vtable: the run stops at the first event), set_date 0x45be80 (energy + 1), ticker 0x45c0b0 and
//   ticker_short 0x45c0f0 (another line given to the message window), clock_callback 0x45c200 (the blink counted by
//   2: state), restore_back 0x45c290 (area 0 tiled for area 1), redraw_complete 0x45c3a0 (the other label),
//   editor_draw 0x45b550 (the map's width not halved), on_redraw 0x45bc50 (the panel's frame shrunk by 6);
//   the window's forwarders of the left click 0x45c700, left button down 0x45c780 (the turn not ended), mouse move
//   0x45c980 and mouse leave 0x45c9c0 (the hover word), button click 0x45c800, group 0x45c940, and the right click
//   0x45c740 and right button down 0x45c7c0 (both forward to the same slot, so either alone is covered by the other:
//   planted together, no menu);
//   the sub interface's activate 0x45ca40 (the ticker not shown or not hidden: its window flags), group_clicked
//   0x45ccb0 (no redraw, the world windows the other way, a brush one off), left_click 0x45cdc0 and right_click
//   0x45ce80 (the strip not told: no tile shown, no menu), left_down 0x45cf40, mouse_move 0x45d000 and mouse_leave
//   0x45d110 (hover 3 and 4), list_pos 0x45d140 (the message window not told: no menu), button_clicked 0x45d170 (the
//   menu and multiplayer windows the other way, promote for demote, the stack not walked).
// Hooked and checked by uirec.c's sweep against recorders, since no scene shows them (each plant caught there): the
//   bubble (slot 0x1c, 0x45cf80; the main screen never shows a bubble), the clock method 0x45c180 (nothing calls
//   it), the double click (slot 0x2c, 0x45cd80) and the forwarders 0x45c5c0, 0x45c600, 0x45c640, 0x45c680, 0x45c6c0,
//   0x45c830, 0x45c870, 0x45c8b0, 0x45c8f0 and 0x45ca00 (their slots do nothing in the main screen's sub interface,
//   or are reached another way); the sweep runs the scene-checked forwarders too.
// Left with the original's code: the destructor (0x45eb80, 0x45f1c0, 0x45f1f0) (the static
//   initializer's thunks, 0x459560 and 0x459580, are statinit.c's), run at the exit only (the bare ret stubs 0x45c170,
//   0x45cc80, 0x45cc90, 0x45cca0 and 0x45cdb0 are uirec.c's, hooked by their bytes); and set_alert and the mode stack's push and pop
//   (0x45d2a0, 0x45d2e0, 0x45d310, 0x45d380), which belong to the transitions.
//
// Differences from OpenSMACX/Thinker: neither has these bodies; the names are our own.
#include "maininterface.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/scroll.h"
#include "../engine/score.h"
#include "../engine/sprite.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/win.h"


// ---- Pure parts -------------------------------------------------------------------------------------------------

void maininterface_tile_rect(const struct ui_rect *r, int keep_left, int32_t out[4]) {
    int x = keep_left ? r->left : r->left + 1, y = r->top + 1;
    out[0] = x;
    out[1] = y;
    out[2] = r->right - 1 - x;
    out[3] = r->bottom - 1 - y;
}

struct ui_rect maininterface_shrink(const struct ui_rect *r, int by) {
    return (struct ui_rect){r->left + by, r->top + by, r->right - by, r->bottom - by};
}

int maininterface_editor_brush(int n, const int32_t *used, int count) {
    if (n < 0x11) return n - 0xb;
    int k = n - 0x11;
    for (int i = 0; i < count; i++)
        if (!used[i] && k >= i) k++;
    return k + 6;
}

// ---- The object -------------------------------------------------------------------------------------------------

enum { MAIN_IFACE = 0x7ae820, MAIN_BUF = 0x7aec64 };
enum { BUTTONS = 42, GROUPS = 4, FLIC_SIZE = 0xae4, STRINGBOX_SIZE = 0x2ba0 };

struct game_maininterface {
    struct game_win win;          // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;       // 0x444: the screen's Buffer, which every screen draws into
    GAME_PAD(0x9cc, 0xa14);
    void **sub_vtable;            // 0xa14: the main screen's sub interface (mode 0); its handlers get `this` here
    int32_t sub_mode;             // 0xa18
    struct ui_rect win_rect;      // 0xa1c: the window's place on the screen
    struct ui_rect button_rect[11];  // 0xa2c: the panel's buttons 0 to 10; 5 is the end-turn button's (a hit
                                     // rectangle and the movie, no button), 7 the date's frame takes in too
    struct ui_rect brush_rect[31];   // 0xadc: the editor's brush buttons (11 to 41)
    struct ui_rect tile_box;      // 0xccc: the status strip's three boxes (the strip reads them by address)
    struct ui_rect unit_box;      // 0xcdc
    struct ui_rect stack_box;     // 0xcec
    struct ui_rect under_turn;    // 0xcfc: the half of the right-hand box under the end-turn button
    struct ui_rect date_box;      // 0xd0c: the date's box
    struct ui_rect middle_box;    // 0xd1c: the middle box's inside, left of the mode buttons
    struct ui_rect top_strip;     // 0xd2c: read by other code
    struct ui_rect low_strip;     // 0xd3c: likewise
    struct ui_rect editor_frame;  // 0xd4c: round the editor's brushes
    struct ui_rect editor_frame2; // 0xd5c: round the editor's size buttons (not on a screen 800 wide)
    struct ui_rect editor_box;    // 0xd6c: the editor's text box
    int32_t fd7c;                 // 0xd7c: 0xd5
    struct ui_rect back[8];       // 0xd80: the panel's areas restore_back tiles (0, 1, 2 and 3 of them) and the
                                  // two the blink redraws (6 and 7)
    struct game_flat_button button[BUTTONS];   // 0xe00: 0 to 10 the panel's, 11 to 41 the editor's brushes
    struct game_button_group group[GROUPS];    // 0x1e878: the first chooses the panel's mode (1000 to 1002)
    int32_t f1eac8;
    uint8_t ticker[STRINGBOX_SIZE];            // 0x1eacc: a StringBox, the message ticker
    struct font font[3];          // 0x2166c: the end-turn button's, the date's, a third
    int32_t f216e4, f216e8;
    int32_t hover;                // 0x216ec: the mouse is over the end-turn button
    int32_t alert;                // 0x216f0: the alert's blink count (-1 when none)
    struct game_sprite spr_a[4];  // 0x216f4
    struct game_sprite spr_b[4];  // 0x217a4
    struct game_sprite spr_c[2];  // 0x21854
    struct game_sprite spr_d[2];  // 0x218ac
    struct game_sprite spr_e[10]; // 0x21904
    struct game_sprite spr_f[10]; // 0x21abc
    struct game_sprite spr_g[6];  // 0x21c74
    struct game_sprite spr_h[3];  // 0x21d7c
    struct game_sprite spr_i[0x4b];  // 0x21e00
    struct game_sprite spr_j[0x12];  // 0x22ae4
    struct game_sprite spr_k;        // 0x22dfc
    struct game_sprite spr_l[6];     // 0x22e28
    struct game_sprite spr_m[2];     // 0x22f30
    uint8_t flics[2][FLIC_SIZE];     // 0x22f88
    uint8_t turn_flic[FLIC_SIZE];    // 0x24550: turn.flc, the end-turn button's movie
    struct game_spot spots;          // 0x25034: the panel's hit rectangles (5 is the end-turn button)
    struct game_time clock;          // 0x25040: a one-shot of four seconds that only stops itself
    struct game_time blink;          // 0x25068: the alert's blink, every 100 ms
};
GAME_AT(struct game_maininterface, sub_vtable, 0xa14);
GAME_AT(struct game_maininterface, win_rect, 0xa1c);
GAME_AT(struct game_maininterface, brush_rect, 0xadc);
GAME_AT(struct game_maininterface, tile_box, 0xccc);
GAME_AT(struct game_maininterface, low_strip, 0xd3c);
GAME_AT(struct game_maininterface, date_box, 0xd0c);
GAME_AT(struct game_maininterface, editor_frame, 0xd4c);
GAME_AT(struct game_maininterface, editor_box, 0xd6c);
GAME_AT(struct game_maininterface, back, 0xd80);
GAME_AT(struct game_maininterface, button, 0xe00);
GAME_AT(struct game_maininterface, group, 0x1e878);
GAME_AT(struct game_maininterface, ticker, 0x1eacc);
GAME_AT(struct game_maininterface, font, 0x2166c);
GAME_AT(struct game_maininterface, hover, 0x216ec);
GAME_AT(struct game_maininterface, alert, 0x216f0);
GAME_AT(struct game_maininterface, spr_a, 0x216f4);
GAME_AT(struct game_maininterface, spr_i, 0x21e00);
GAME_AT(struct game_maininterface, spr_k, 0x22dfc);
GAME_AT(struct game_maininterface, flics, 0x22f88);
GAME_AT(struct game_maininterface, turn_flic, 0x24550);
GAME_AT(struct game_maininterface, spots, 0x25034);
GAME_AT(struct game_maininterface, clock, 0x25040);
GAME_AT(struct game_maininterface, blink, 0x25068);
_Static_assert(sizeof(struct game_maininterface) == 0x25090, "layout of the game's MainInterface");

enum { SUB = offsetof(struct game_maininterface, sub_vtable) };
// The turn movie's place, where the player keeps it (the Flic's own fields).
enum { FLIC_X = 0x5ac, FLIC_Y = 0x5b0 };
// The panel's modes, the first group's selection (the M and I buttons): the message box, the info boxes, the scenario
// editor's box.
enum { PANEL_MESSAGES = 1000, PANEL_INFO = 1001, PANEL_EDITOR = 1002 };
// The spot of the end-turn button.
enum { SPOT_END_TURN = 5 };

static struct game_maininterface *iface_of_sub(void *sub) { return (struct game_maininterface *)((uint8_t *)sub - SUB); }
static struct game_maininterface *the_iface(void) { return game_at(MAIN_IFACE); }

// ---- The game's data it reads (by address) ----------------------------------------------------------------------

enum {
    INPUT_HELD = 0x68f21c,   // while 1 the window's events go nowhere
    MODE_STACK = 0x7ae778,   // the interface modes, a stack
    MODE_TOP = 0x7d392c,     // its top
    SUB_IFACES = 0x7ae7f0,   // the sub interface of each mode (twelve)
    REPORT_KIND = 0x885f40,  // the report shown in mode 5
    SCREEN_W = 0x9b7b1c,
    BACK_TILE = 0x78d6b0,    // the Buffer (a pointer here) the panel's areas are tiled with
    BACK_ALT = 0x7d3930,     // which of two sets of areas restore_back tiles
    STACK_SORTED = 0x7d3934, // set around the status strip's redraw after a unit is moved in its stack
    BLINK_FRAMES = 0x7d3938, // a count of the end-turn button's redraws
    TIMERS_STOPPED = 0x7d3944,
    TURN_SHOWN = 0x68526c,   // the turn movie is playing
    GAME_FLAGS = 0x9a64c0,
    PBEM = 0x93f660, NET_FLAGS = 0x9a681c, NET_PLAYER = 0x9a6820, PLAYER = 0x939284, TURN_DONE = 0x939294,
    TURN_PENDING = 0x93e8ec,
    BATTLE_MODE = 0x7af238,
    DATE_COLOR = 0x68a5a4, DATE_COLOR2 = 0x68a5b0,
    FRAME_DATE = 0x78d870, FRAME_DATE_BOX = 0x78d7f8, FRAME_PANEL = 0x78d5a0, FRAME_INFO = 0x78d7f8,
    TEXT_COLON = 0x682820, TEXT_COLON_SPACE = 0x682e94,
    MSG_PRIORITY = 0x68fa30,  // the message window's flags by ticker kind
    // Other screens' objects and functions.
    CONSOLE = 0x9156b0,
    STATUS_WIN = 0x8c5568,     // the status panel at the lower left
    MESSAGE_VWIN = 0x7f685c,   // the message window's part (a pointer to a vbtable) whose window is the message box
    STATUS_SPOTS = 0x8c6b48, STATUS_HOVER_KIND = 0x8c6b30, STATUS_HOVER_ID = 0x8c6b2c,
    STATUS_X = 0x8c6b1c, STATUS_Y = 0x8c6b20,
    INFO_WIN = 0x7ad2a0, INFO_TIMER = 0x7ad2d0, INFO_RECT1 = 0x7ad2b0, INFO_RECT2 = 0x7ad2c0,
    RECT_STATUS1 = 0x7af4fc, RECT_STATUS2 = 0x7af50c, RECT_STATUS3 = 0x7af4ec,
    WORLD_WIN = 0x8e9f60, MESSAGE_WIN = 0x7f67f8,
    MULTI_WIN = 0x7fd648, MULTI_WIN_ON = 0x7fe06c, MENU_WIN = 0x9380dc,
    EDITOR_ENTRIES = 0x691888,  // the editor's twenty entries, 0x20 bytes each, used when the first word is set
    EDITOR_BRUSH = 0x945ae4,
};
enum {
    FN_STRINGBOX_TICK = 0x629710, FN_MESSAGE_ADD = 0x471530, FN_MESSAGE_SELECTED = 0x4718c0,
    FN_FLIC_RESET = 0x62a280,
    FN_STOP_TIMERS = 0x50f440, FN_START_TIMERS = 0x50f3d0,
    FN_STATUS_REDRAW = 0x4b8890, FN_STATUS_LEFT = 0x4b8e40, FN_STATUS_RIGHT = 0x4b9010,
    FN_STATUS_DRAW_ACTIVE = 0x4b4cf0, FN_STATUS_RESET_ACTIVE = 0x4b6530,
    FN_INFO_LEFT = 0x458930, FN_INFO_RIGHT = 0x458d40, FN_INFO_RESET = 0x459280,
    FN_CONSOLE_UPDATE_DATA = 0x514880, FN_CONSOLE_BRUSH = 0x4e0a50,
    FN_WORLD_SHOW = 0x4c3990, FN_WORLD_HIDE = 0x4c3950,
    FN_VEH_DEMOTE = 0x5c01d0, FN_VEH_PROMOTE = 0x5c0260,
    FN_MENU_CLOSE = 0x5fc620,
};

static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static void set_word(uint32_t addr, int32_t v) { *(int32_t *)game_at(addr) = v; }
static char *text(uint32_t addr) { return game_at(addr); }
static struct game_buffer *main_buf(void) { return game_at(MAIN_BUF); }
static const struct game_box_frame *frame(uint32_t addr) { return game_at(addr); }

static int mode_on_top(void) { return ((int32_t *)game_at(MODE_STACK))[word(MODE_TOP)]; }
static void *sub_in_front(void) { return ((void **)game_at(SUB_IFACES))[mode_on_top()]; }

typedef void(UI_THIS *this_fn)(void *);
typedef void(UI_THIS *this_int_fn)(void *, int);
typedef void(UI_THIS *this_xy_fn)(void *, int, int);
static void call_this(uint32_t fn, uint32_t obj) { ((this_fn)game_at(fn))(game_at(obj)); }
static void call_this_xy(uint32_t fn, uint32_t obj, int x, int y) { ((this_xy_fn)game_at(fn))(game_at(obj), x, y); }

// The message box is reached through a vbtable: the window part lies the displacement of its entry 1 in.
static void *message_box_win(void) {
    uint8_t *p = game_at(MESSAGE_VWIN);
    return p + ((int32_t *)*(void **)p)[1];
}

static void show(void *w) { UI_VCALL(void(UI_THIS *)(void *, int), w, 0x4, 0); }
static void hide(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, 0x8); }

// ---- Construction (I1) ------------------------------------------------------------------------------------------

enum { VTABLE_WIN = 0x66c598, VTABLE_BUF = 0x66c590, VTABLE_SUB = 0x66c544, VTABLE_SUB_BASE = 0x66a6e4 };

static void sprites(struct game_sprite *s, int n) {
    for (int i = 0; i < n; i++) sprite_ctor(&s[i]);
}

// The static initializer's constructor: the GraphicWin, then each part in the order of the layout; the sub interface's
// vtable is its base class's while the parts are made and the panel's own at the end, with the window's and the
// Buffer's.
static void *UI_THIS maininterface_ctor(struct game_maininterface *mi) {
    graphic_win_ctor(&mi->win);
    mi->sub_vtable = (void **)(uintptr_t)game_va(VTABLE_SUB_BASE);
    for (int i = 0; i < BUTTONS; i++) flat_button_ctor(&mi->button[i]);
    for (int i = 0; i < GROUPS; i++) button_group_ctor(&mi->group[i]);
    stringbox_ctor(mi->ticker);
    for (int i = 0; i < 3; i++) font_ctor(&mi->font[i]);
    sprites(mi->spr_a, 4);
    sprites(mi->spr_b, 4);
    sprites(mi->spr_c, 2);
    sprites(mi->spr_d, 2);
    sprites(mi->spr_e, 10);
    sprites(mi->spr_f, 10);
    sprites(mi->spr_g, 6);
    sprites(mi->spr_h, 3);
    sprites(mi->spr_i, 0x4b);
    sprites(mi->spr_j, 0x12);
    sprite_ctor(&mi->spr_k);
    sprites(mi->spr_l, 6);
    sprites(mi->spr_m, 2);
    for (int i = 0; i < 2; i++) game_flic_ctor(mi->flics[i]);
    game_flic_ctor(mi->turn_flic);
    spot_ctor(&mi->spots);
    time_ctor(&mi->clock);
    time_ctor(&mi->blink);
    mi->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    mi->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    mi->sub_vtable = (void **)(uintptr_t)game_va(VTABLE_SUB);
    return mi;
}

// ---- The panel's areas, the date, the ticker (I5) ---------------------------------------------------------------

static void tile(const struct ui_rect *r, int keep_left) {
    int32_t t[4];
    maininterface_tile_rect(r, keep_left, t);
    buffer_tile(main_buf(), *(struct game_buffer **)game_at(BACK_TILE), t[0], t[1], t[0], t[1], t[2], t[3]);
}

// Puts the panel's background back behind a window that closed: the Buffer's clip opened to the whole screen first
// if asked, then four areas tiled from the background picture, the middle two chosen by BACK_ALT.
static void UI_THIS maininterface_restore_back(struct game_maininterface *mi, int unclip) {
    if (unclip) buffer_set_clip(main_buf(), main_buf()->full);
    int alt = word(BACK_ALT) != 0;
    tile(&mi->back[0], 0);
    tile(&mi->back[alt ? 5 : 3], 1);
    tile(&mi->back[alt ? 4 : 2], 0);
    tile(&mi->back[1], 0);
}

// The date box (in the main screen and the battle view, or a report of kind 4 or 5): a frame round the box and the
// one beside it, the box's frame, then the year and the player's energy (credits less what hurrying has cost), and
// the frame's rectangle copied to the screen. The argument is not used.
static void UI_THIS maininterface_set_date(struct game_maininterface *mi, int unused) {
    (void)unused;
    int mode = mode_on_top();
    if (mode != 0 && mode != 10) {
        if (mode != 5) return;
        int kind = word(REPORT_KIND);
        if (kind != 4 && kind != 5) return;
    }
    struct game_buffer *b = &mi->buf;
    buffer_set_font(b, &mi->font[1], NULL, NULL, NULL);
    buffer_set_text_color(b, word(DATE_COLOR), word(DATE_COLOR2), 1, 1);
    struct ui_rect outer;
    ((int(__attribute__((stdcall)) *)(void *, const void *, const void *)) * (void **)game_at(0x669328))(&outer, &mi->date_box,
                                                                                                         &mi->button_rect[7]);
    outer = maininterface_shrink(&outer, -3);
    buffer_box_sprite(main_buf(), &outer.left, frame(FRAME_DATE));
    struct ui_rect saved = outer;
    buffer_box_sprite(main_buf(), &mi->date_box.left, frame(FRAME_DATE_BOX));
    struct ui_rect in = maininterface_shrink(&mi->date_box, 3);
    int x = in.left, y = in.top;

    char *s = game_str_buffer;
    s[0] = 0;
    strcat(s, game_label(0));
    strcat(s, text(TEXT_COLON));
    say_year(s);
    buffer_write_l_3(b, s, x, y, (int)strlen(s));
    y += buffer_text_line_height(b);

    s[0] = 0;
    strcat(s, game_label(0x24));
    strcat(s, text(TEXT_COLON_SPACE));
    const struct faction_data *f = &game_factions[word(PLAYER)];
    char num[0x60];
    ((char *(*)(int, char *, int))game_at(0x64fc88))(f->energy_credits - f->hurry_cost_total, num, 10);
    strcat(s, num);
    buffer_write_l_3(b, s, x, y, (int)strlen(s));
    graphic_win_soft_update_3(&mi->win, &saved.left);
}

// A line for the ticker (shown ten seconds) and the message window, whose flags the kind picks.
static void UI_THIS maininterface_ticker(struct game_maininterface *mi, const char *line, int kind) {
    ((void(UI_THIS *)(void *, const char *, int, int))game_at(FN_STRINGBOX_TICK))(mi->ticker, line, 10000, 2);
    ((void(UI_THIS *)(void *, const char *, int))game_at(FN_MESSAGE_ADD))(game_at(MESSAGE_WIN), line, *(int32_t *)game_at(MSG_PRIORITY + 4 * kind));
}

// The same for five seconds and plain flags; the other four arguments are not used. The original makes a Font on its
// stack and unmakes it, unused.
static void UI_THIS maininterface_ticker_short(struct game_maininterface *mi, const char *line, int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    struct font f;
    font_ctor(&f);
    ((void(UI_THIS *)(void *, const char *, int, int))game_at(FN_STRINGBOX_TICK))(mi->ticker, line, 5000, 2);
    ((void(UI_THIS *)(void *, const char *, int))game_at(FN_MESSAGE_ADD))(game_at(MESSAGE_WIN), line, 0);
    font_dtor(&f);
}

// The two clocks' work: the four-second one only stops itself; the blink (`which` 1) stops when there is no alert,
// else counts on and copies the two blinking areas to the screen.
static void blink_step(struct game_maininterface *mi, int which) {
    if (which == 0) {
        time_stop(&mi->clock);
    } else if (which == 1) {
        if (mi->alert == -1) {
            time_stop(&mi->blink);
            return;
        }
        mi->alert += 1;
        struct ui_rect u;
        ((int(__attribute__((stdcall)) *)(void *, const void *, const void *)) * (void **)game_at(0x669328))(&u, &mi->back[6], &mi->back[7]);
        graphic_win_soft_update_3(&mi->win, &u.left);
    }
}
static void UI_CDECL maininterface_clock_callback(int which, struct game_maininterface *mi) {
    if (mi) blink_step(mi, which);
}

// ---- The window's events, handed to the sub interface in front ------------------------------------------------

// Each of the window's handlers below calls the same slot of the sub interface of the mode on top, with the same
// arguments, unless the game holds the input. Those that answer give the sub interface's answer, or 0.
#define FORWARD2(name, slot)                                                             \
    static void UI_THIS name(struct game_maininterface *mi, int a, int b) {              \
        (void)mi;                                                                       \
        if (word(INPUT_HELD) == 1) return;                                          \
        void *s = sub_in_front();                                                       \
        if (s) UI_VCALL(void(UI_THIS *)(void *, int, int), s, slot, a, b);              \
    }
FORWARD2(maininterface_on_left_click, 0xc)        // 0x45c700, 0x4c
FORWARD2(maininterface_on_right_click, 0x10)      // 0x45c740, 0x58
FORWARD2(maininterface_on_right_down, 0x10)       // 0x45c7c0, 0x5c (the same slot as the right click)
FORWARD2(maininterface_on_left_down, 0x14)        // 0x45c780, 0x50
FORWARD2(maininterface_on_mouse_move, 0x20)       // 0x45c980, 0x44
FORWARD2(maininterface_on_mouse_leave, 0x24)      // 0x45c9c0, 0x48

static void UI_THIS maininterface_on_button_clicked(struct game_maininterface *mi, int id) {  // 0x45c800, 0xb0
    (void)mi;
    if (word(INPUT_HELD) == 1) return;
    void *s = sub_in_front();
    if (s) UI_VCALL(void(UI_THIS *)(void *, int), s, 0x34, id);
}

static void UI_THIS maininterface_on_group(struct game_maininterface *mi, int user, int old_id, int new_id) {  // 0x45c940, 0xb8
    (void)mi;
    if (word(INPUT_HELD) == 1) return;
    void *s = sub_in_front();
    if (s) UI_VCALL(void(UI_THIS *)(void *, int, int, int), s, 0x40, user, old_id, new_id);
}



// The forwarders no scene shows (see the header): the same shape, checked by uirec.c's sweep with recorders.
FORWARD2(maininterface_on_unk_08, 0x8)            // 0x45c5c0
FORWARD2(maininterface_on_unk_04, 0x4)            // 0x45c600
FORWARD2(maininterface_on_double_click, 0x2c)     // 0x45c640
FORWARD2(maininterface_on_unk_30, 0x30)           // 0x45c680
FORWARD2(maininterface_on_unk_18, 0x18)           // 0x45c6c0
FORWARD2(maininterface_on_unk_3c, 0x3c)           // 0x45c870
FORWARD2(maininterface_on_list, 0x28)             // 0x45ca00
#define FORWARD1_INT(name, slot)                                                         \
    static int UI_THIS name(struct game_maininterface *mi, int a) {                      \
        (void)mi;                                                                       \
        if (word(INPUT_HELD) == 1) return 0;                                            \
        void *s = sub_in_front();                                                       \
        return s ? UI_VCALL(int(UI_THIS *)(void *, int), s, slot, a) : 0;               \
    }
FORWARD1_INT(maininterface_on_unk_38, 0x38)       // 0x45c830
FORWARD1_INT(maininterface_on_unk_44, 0x44)       // 0x45c8b0
static int UI_THIS maininterface_on_unk_48(struct game_maininterface *mi, int a, int b, int c, int d) {  // 0x45c8f0
    (void)mi;
    if (word(INPUT_HELD) == 1) return 0;
    void *s = sub_in_front();
    return s ? UI_VCALL(int(UI_THIS *)(void *, int, int, int, int), s, 0x48, a, b, c, d) : 0;
}

// The clock method nothing calls (0x45c180): 0 restarts the Time at 0x25040; 1 restarts the one at 0x25068 when the
// alert word is -1, else counts the alert on and redraws the union of the two rectangles at 0xde0 and 0xdf0.
static void UI_THIS maininterface_clock(uint8_t *mi, int which) {
    if (which == 0) {
        ((void(UI_THIS *)(void *))game_at(0x616730))(mi + 0x25040);
    } else if (which == 1) {
        int32_t *alert = (int32_t *)(mi + 0x216f0);
        if (*alert == -1) {
            ((void(UI_THIS *)(void *))game_at(0x616730))(mi + 0x25068);
            return;
        }
        *alert += 1;
        int32_t u[4];
        ((int(__attribute__((stdcall)) *)(void *, const void *, const void *)) * (void **)game_at(0x669328))(u, mi + 0xde0, mi + 0xdf0);
        ((void(UI_THIS *)(void *, int32_t *))game_at(0x5d5930))(mi, u);
    }
}

// The sub interface's double click (slot 0x2c, 0x45cd80): on the strip's stack box, the strip (0x8c5568) told.
static void UI_THIS maininterface_double_click(void *iface, int x, int y) {
    (void)iface;
    if (((int(UI_CDECL *)(int, int, const void *))game_at(0x5fa7e0))(x, y, game_at(0x7af50c)))
        ((void(UI_THIS *)(void *, int, int))game_at(0x4b8990))(game_at(0x8c5568), x, y);
}

// The sub interface's bubble (slot 0x1c, 0x45cf80): over a hot spot of kind 5 in the panel's list (0x24620 into the
// sub interface), the bubble text of the point, in screen coordinates, shown by the window (0xa14 before it).
static void UI_THIS maininterface_bubble(uint8_t *iface, int x, int y) {
    int32_t kind;
    if (((int(UI_THIS *)(void *, int, int, int32_t *, int))game_at(0x5fab00))(iface + 0x24620, x, y, &kind, 0) == -1 ||
        kind != 5)
        return;
    uint8_t *mi = iface - 0xa14;
    ((void(UI_THIS *)(void *, int *, int *))game_at(0x5ed240))(mi, &x, &y);
    int32_t r[4] = {x, y, x, y};
    void *text = ((void *(UI_THIS *)(void *, int))game_at(0x6169a0))(game_at(0x9b90d8),
                                                                    *(int32_t *)(*(uint8_t **)game_at(0x9b90f8) + 0xc4c));
    ((void(UI_THIS *)(void *, void *, int32_t *))game_at(0x5f83d0))(mi, text, r);
}


// ---- Drawing the panel (I3) -------------------------------------------------------------------------------------

static void UI_THIS maininterface_redraw_complete(struct game_maininterface *mi);

static void UI_THIS maininterface_editor_draw(struct game_maininterface *mi);
static void editor_draw(struct game_maininterface *mi) { maininterface_editor_draw(mi); }

static void buttons_from(struct game_maininterface *mi, int first, int count, int on) {
    for (int i = first; i < first + count; i++)
        if (on) show(&mi->button[i].base.win);
        else hide(&mi->button[i].base.win);
}

// The window's redraw (slot 0x30), in the main screen only: the panel's background, then by the panel's mode its
// frames, the info boxes or the message box, the editor's brushes, then the Console's figures and the end-turn
// button.
static void UI_THIS maininterface_on_redraw(struct game_maininterface *mi) {
    if (mode_on_top() != 0) return;
    maininterface_restore_back(mi, 1);
    struct ui_rect r = maininterface_shrink(&mi->back[2], 4);
    struct game_buffer *b = &mi->buf;
    switch (mi->group[0].sel) {
    case PANEL_EDITOR:
        buffer_box_sprite(b, &mi->editor_frame.left, frame(FRAME_PANEL));
        if (word(SCREEN_W) != 0x320) buffer_box_sprite(b, &mi->editor_frame2.left, frame(FRAME_PANEL));
        game_win_hide(message_box_win());
        time_stop(game_at(INFO_TIMER));
        for (int i = 11; i < BUTTONS; i++) {
            if (word(SCREEN_W) == 0x320 && i == 0x24) break;
            show(&mi->button[i].base.win);
        }
        editor_draw(mi);
        break;
    case PANEL_INFO:
        buffer_box_sprite(b, &r.left, frame(FRAME_PANEL));
        buffer_box_sprite(b, game_at(INFO_RECT1), frame(FRAME_INFO));
        buffer_box_sprite(b, game_at(INFO_RECT2), frame(FRAME_INFO));
        call_this(FN_INFO_RESET, INFO_WIN);
        game_win_hide(message_box_win());
        time_start_3(game_at(INFO_TIMER));
        buttons_from(mi, 11, 31, 0);
        break;
    case PANEL_MESSAGES:
        buffer_box_sprite(b, &r.left, frame(FRAME_PANEL));
        time_stop(game_at(INFO_TIMER));
        game_win_show(message_box_win(), 0);
        buttons_from(mi, 11, 31, 0);
        break;
    default:
        break;
    }
    ((this_int_fn)game_at(FN_CONSOLE_UPDATE_DATA))(game_at(CONSOLE), 1);
    maininterface_redraw_complete(mi);
}

// Whether the end-turn button shows its movie: the game's flag 2 on, and the player's turn done (a network game's
// player by the net flags, or in a PBEM game with a turn pending).
static int turn_movie_on(void) {
    if (!(word(GAME_FLAGS) & 2)) return 0;
    int pbem = word(PBEM);
    if (pbem && (word(NET_FLAGS) & 0x10) && word(NET_PLAYER) != word(PLAYER)) return 0;
    if (word(TURN_DONE)) return 1;
    if (!pbem) return 0;
    int pending = word(TURN_PENDING);
    return pending != 0xff && pending != 0;
}

// The end-turn button: its movie's next frame (or its first, stopped), and its label in capitals over it (the label
// for a turn another player has yet to end when that is so). The original builds the label twice and sets it in
// capitals twice; the first is thrown away.
static void UI_THIS maininterface_redraw_complete(struct game_maininterface *mi) {
    if (mode_on_top() != 0 && word(BATTLE_MODE) != 10) return;
    struct game_buffer *b = main_buf();
    buffer_set_text_color(b, 0x65, -1, 1, 1);
    char label[0x100];
    label[0] = 0;
    strcat(label, game_label(0x1a));
    (*game_char_upper)(label);
    struct ui_rect r;
    spot_get_rect(&mi->spots, SPOT_END_TURN, 0, &r.left);
    buffer_set_font(b, &mi->font[0], NULL, NULL, NULL);
    uint8_t *flic = mi->turn_flic;
    if (turn_movie_on()) {
        game_flic_frame(flic, *(int32_t *)(flic + FLIC_X), *(int32_t *)(flic + FLIC_Y));
        set_word(TURN_SHOWN, 1);
    } else {
        ((this_fn)game_at(FN_FLIC_RESET))(flic);
        game_flic_frame(flic, *(int32_t *)(flic + FLIC_X), *(int32_t *)(flic + FLIC_Y));
        set_word(TURN_SHOWN, 0);
    }
    int waiting = word(PBEM) && (word(GAME_FLAGS) & 2) && !(word(NET_FLAGS) & 0x10) && word(TURN_PENDING) != 0xff &&
                  (word(TURN_PENDING) & (1 << word(PLAYER)));
    label[0] = 0;
    strcat(label, game_label(waiting ? 0xff : 0x1a));
    set_word(BLINK_FRAMES, word(BLINK_FRAMES) + 1);
    (*game_char_upper)(label);
    buffer_set_text_color(b, 0x65, -1, 1, 1);
    buffer_write_cent_l_7(b, label, &r.left, (int)strlen(label));
    graphic_win_soft_update_3(&the_iface()->win, &r.left);
}

// ---- The scenario editor's box (I3) -----------------------------------------------------------------------------

enum {
    EDIT_COLOR = 0x8c6bb4, EDIT_COLOR2 = 0x8c6bb8, FRAME_EDITOR = 0x78d528,
    EDIT_SCENARIO = 0x94a2bc,      // the scenario's name
    EDIT_BRUSH_KIND = 0x945ae0,    // what the brush paints
    EDIT_BRUSH_SIZE = 0x945ae4,
    EDIT_MAP_W2 = 0x949870, EDIT_MAP_H = 0x949874, EDIT_MAP_FLAGS = 0x94988c,
    EDIT_DIFFICULTY = 0x94a2b4,
    EDIT_ENTRY_NAMES = 0x691878,   // the editor's twenty entries' names (string ids), 0x20 bytes apart
    EDIT_NAME_26 = 0x94adf4, EDIT_NAME_27 = 0x94ae14, EDIT_NAME_28 = 0x94adfc, EDIT_NAME_29 = 0x94ae34,
    TEXT_EDIT_OPEN = 0x685364, TEXT_EDIT_CLOSE = 0x685368, TEXT_EDIT_BY = 0x68536c, TEXT_EDIT_OPEN2 = 0x685370,
    TEXT_EDIT_CLOSE2 = 0x685374, TEXT_EDIT_OPEN3 = 0x685378, TEXT_EDIT_CLOSE3 = 0x68537c,
};

static char *game_string(char *id) { return game_strings_get(game_strings, id); }

static void editor_line(char *s, int x, int *y) {
    buffer_write_l_3(main_buf(), s, x, *y, (int)strlen(s));
    *y += buffer_text_line_height(main_buf());
    s[0] = 0;
}

static void cat_num(char *s, int v) {
    char num[0x50];
    ((char *(*)(int, char *, int))game_at(0x64fc88))(v, num, 10);
    strcat(s, num);
}

// The editor's box (the editor panel on a screen 1024 wide or more): the scenario, the brush, its size, the map's size
// and whether it wraps, the difficulty, and whether the editor's keys are locked, a line each; then the box is copied to
// the screen. The fonts are looked up in the original's order (plain, then the second and first styles' as the third
// and second).
static void UI_THIS maininterface_editor_draw(struct game_maininterface *mi) {
    if (word(SCREEN_W) < 0x400 || mi->group[0].sel != PANEL_EDITOR) return;
    struct ui_rect r = mi->editor_box;
    struct game_buffer *b = main_buf();
    buffer_set_text_color(b, word(EDIT_COLOR), word(EDIT_COLOR2), 1, 1);
    void *f1 = game_find_font(10, 1), *f2 = game_find_font(10, 2), *f0 = game_find_font(10, 0);
    buffer_set_font(b, f0, f2, f1, NULL);
    buffer_box_sprite(b, &r.left, frame(FRAME_EDITOR));
    r = maininterface_shrink(&r, 4);
    int x = r.left, y = r.top;
    char s[0x100];

    s[0] = 0;
    strcat(s, game_label(0x1aa));
    strcat(s, text(TEXT_COLON_SPACE));
    strcat(s, text(TEXT_EDIT_OPEN));
    strcat(s, text(EDIT_SCENARIO));
    strcat(s, text(TEXT_EDIT_CLOSE));
    editor_line(s, x, &y);

    strcat(s, game_label(0x1a9));
    strcat(s, text(TEXT_COLON_SPACE));
    unsigned kind = (unsigned)word(EDIT_BRUSH_KIND);
    char *id;
    if (kind <= 5) id = (*game_labels)[0x3af + kind];
    else if (kind == 26) id = *(char **)game_at(EDIT_NAME_26);
    else if (kind == 27) id = *(char **)game_at(EDIT_NAME_27);
    else if (kind == 28) id = *(char **)game_at(EDIT_NAME_28);
    else if (kind == 29) id = *(char **)game_at(EDIT_NAME_29);
    else id = *(char **)game_at(EDIT_ENTRY_NAMES + ((kind - 6) << 5));
    strcat(s, game_string(id));
    editor_line(s, x, &y);

    strcat(s, game_label(0x1a1));
    strcat(s, text(TEXT_COLON_SPACE));
    int size = word(EDIT_BRUSH_SIZE);
    if (size == 1) strcat(s, game_label(0x1a2));
    else cat_num(s, size ? size - 1 : 0);
    editor_line(s, x, &y);

    strcat(s, game_label(0x35f));
    strcat(s, text(TEXT_COLON_SPACE));
    cat_num(s, word(EDIT_MAP_W2) / 2);
    strcat(s, text(TEXT_EDIT_BY));
    cat_num(s, word(EDIT_MAP_H));
    strcat(s, text(TEXT_COLON));
    strcat(s, game_label(*(uint8_t *)game_at(EDIT_MAP_FLAGS) & 1 ? 0x360 : 0x361));
    editor_line(s, x, &y);

    strcat(s, game_label(0x21));
    strcat(s, text(TEXT_COLON_SPACE));
    strcat(s, text(TEXT_EDIT_OPEN2));
    strcat(s, game_label(0x14 + word(EDIT_DIFFICULTY)));
    strcat(s, text(TEXT_EDIT_CLOSE2));
    editor_line(s, x, &y);

    strcat(s, text(TEXT_EDIT_OPEN3));
    int locked = (*(int16_t(__attribute__((stdcall)) **)(int))game_at(0x66932c))(0x91) & 1;
    if (locked) strcat(s, game_label(0x3d4));
    else if (((int(UI_THIS *)(void *))game_at(0x4e1f40))(game_at(CONSOLE))) strcat(s, game_label(0x408));
    else strcat(s, game_label(0x3d5));
    strcat(s, text(TEXT_EDIT_CLOSE3));
    editor_line(s, x, &y);
    graphic_win_soft_update_3(&mi->win, &mi->editor_box.left);
}

// ---- Setting up (I2) --------------------------------------------------------------------------------------------

enum {
    SCREEN_H = 0x9b7b20,
    FONT_FACE = 0x691b2c,          // a pointer to the face the panel's fonts use
    TURN_SOUND = 0x7d38b8,         // a Wave, the end-turn button's sound
    PIC_PANEL_800 = 0x685298, PIC_BUTTONS_800 = 0x6852a8, PIC_BUTTONS = 0x6852b8,
    PIC_BACK_800 = 0x6852c8, PIC_BACK2_800 = 0x6852d8, PIC_BACK = 0x6852ec, PIC_BACK2 = 0x6852fc,
    MOVIE_TURN = 0x685310, PIC_PARTS_800 = 0x68531c, PIC_PARTS = 0x68532c, PIC_EDITOR = 0x685340,
    SOUND_TURN = 0x685350,
    EDIT_NAME_A = 0x94adf4, EDIT_NAME_B = 0x94ae14, EDIT_NAME_C = 0x94adfc, EDIT_NAME_D = 0x94ae34,
    FRAME_ARROW = 0x78d960,        // the three frames of the I button (0x78d960, 0x78d988, 0x78d9b0)
};

static void set_rect(struct ui_rect *r, int left, int top, int right, int bottom) { *r = (struct ui_rect){left, top, right, bottom}; }
static void union_rect(struct ui_rect *dst, const struct ui_rect *a, const struct ui_rect *b) {
    ((int(__attribute__((stdcall)) *)(void *, const void *, const void *)) * (void **)game_at(0x669328))(dst, a, b);
}
static void cut(struct game_sprite *s, struct game_buffer *pic, int x, int y, int w, int h) {
    sprite_extract_2(s, pic, *game_flat_fill, x, y, w, h, NULL);
}
static void make_button(struct game_maininterface *mi, int i, const char *name, int id, const struct ui_rect *r) {
    game_base_button_init(&mi->button[i], name, id, r->left, r->top, r->right - r->left, r->bottom - r->top, mi, 0);
}
static void bubble(struct game_maininterface *mi, int i, const char *s) { base_button_set_bubble_text(&mi->button[i].base, s); }
static void pictures(struct game_flat_button *b, struct game_sprite *first) {
    for (int k = 0; k < 3; k++) b->pic[k] = &first[k];
}
static void refresh(struct game_flat_button *b) { UI_VCALL(void(UI_THIS *)(void *), &b->base.win, 0xf8); }
// The first letter of a label, in the game's string buffer (the mode buttons' names).
static char *initial(int label) {
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, game_label(label));
    game_str_buffer[1] = 0;
    return game_str_buffer;
}

// The panel's layout, by the screen's width (800, or anything else: the panel is then 1024 wide and centred).
static void layout(struct game_maininterface *mi, int w800, int sw, int sh) {
    mi->fd7c = 0xd5;
    mi->back[0].left = 4;
    mi->back[0].top = 0x38, mi->back[0].right = 0xf5, mi->back[0].bottom = 0xfc;
    if (w800) {
        set_rect(&mi->back[1], 0x22b, 0x39, 0x31c, 0xfd);
        set_rect(&mi->back[2], 0x105, 0x42, 0x21c, 0xac);
        set_rect(&mi->back[3], 0xf4, 0xbc, 0x220, 0xfc);
        set_rect(&mi->win_rect, 0, 0x157, 0x320, 0x258);
        set_rect(&mi->button_rect[3], 0xa, 0x14, 0x74, 0x22);
        set_rect(&mi->button_rect[4], 0x2ac, 0x16, 0x316, 0x24);
        set_rect(&mi->back[6], 0x74, 0, 0xf7, 0x33);
        set_rect(&mi->back[7], 0x204, 0x11, 0x2aa, 0x41);
        set_rect(&mi->top_strip, 0xfd, 0, 0x24a, 0x2b);
    } else {
        set_rect(&mi->back[1], 0x30b, 0x38, 0x3fc, 0xfc);
        set_rect(&mi->back[2], 0x106, 0x42, 0x2fb, 0xac);
        set_rect(&mi->back[3], 0xf4, 0xbc, 0x300, 0xfc);
        int x = (sw - 0x400) / 2;
        set_rect(&mi->win_rect, x, sh - 0x101, x + 0x400, sh);
        set_rect(&mi->button_rect[3], 0xb, 0x14, 0x75, 0x22);
        set_rect(&mi->button_rect[4], 0x38c, 0x16, 0x3f6, 0x24);
        set_rect(&mi->back[6], 0x76, 0, 0x11a, 0x3c);
        set_rect(&mi->back[7], 0x2e6, 0xa, 0x38a, 0x4a);
        set_rect(&mi->top_strip, 0x11a, 0, 0x313, 0x2a);
    }
}

// The rest of the layout, worked out from the first part.
static void layout2(struct game_maininterface *mi) {
    mi->back[4] = mi->back[2];
    mi->back[4].bottom += 0x3e;
    mi->back[5] = mi->back[3];
    mi->back[5].top += 0x3e;
    int h = mi->win_rect.bottom - mi->win_rect.top;
    set_rect(&mi->low_strip, 0xf4, h - 0x60, 0x30b, h);
    // The two mode buttons and the I button, at the middle box's right.
    const struct ui_rect *m = &mi->back[2];
    int right = m->right - 9, top = m->top + 9, bottom = m->bottom - 9;
    set_rect(&mi->button_rect[0], right - 0x14, top, right, top + 0x14);
    set_rect(&mi->button_rect[1], right - 0x14, bottom - 0x14, right, bottom);
    set_rect(&mi->button_rect[2], right - 0x14, mi->button_rect[0].bottom + 5, right, mi->button_rect[1].top - 5);
    set_rect(&mi->middle_box, m->left + 7, m->top + 7, mi->button_rect[1].left - 10, m->bottom - 7);
    // The status strip's boxes.
    mi->unit_box = mi->back[0];
    mi->unit_box.right = 7 * (mi->unit_box.right - mi->unit_box.left) / 12;
    mi->unit_box = maininterface_shrink(&mi->unit_box, 4);
    mi->stack_box = maininterface_shrink(&mi->back[3], 4);
    mi->stack_box.left = mi->unit_box.right + 3;
    mi->tile_box = maininterface_shrink(&mi->back[0], 4);
    mi->tile_box.left = mi->unit_box.right + 4;
    mi->tile_box.bottom = mi->stack_box.top - 3;
    // The end-turn button, the box under it, the globes and the date.
    const struct ui_rect *r = &mi->back[1];
    set_rect(&mi->button_rect[5], r->left + 4, r->top + 5, r->left + 4 + 0xe9, r->top + 5 + 0x17);
    int top2 = mi->button_rect[5].bottom + 4;
    set_rect(&mi->under_turn, r->left + 1, top2, r->right - 1, top2 + ((r->right - 1) - (r->left + 1)) / 2);
    set_rect(&mi->button_rect[7], r->right - 6 - 0x36, r->bottom - 6 - 0x20, r->right - 6, r->bottom - 6);
    const struct ui_rect *g = &mi->button_rect[7];
    int d = g->left - g->right - 2;
    set_rect(&mi->button_rect[6], g->left + d, g->top, g->right + d, g->bottom);
    set_rect(&mi->date_box, r->left + 6, r->bottom - 6 - 0x20, mi->button_rect[6].left - 3, r->bottom - 6);
}

// The window's set-up, once a game's screen is made: the tables of modes emptied and the main screen's sub interface
// put first, the layout, the fonts, the panel's pictures cut, the window made with the background copied in, the end-
// turn button's movie, the buttons and their groups, the editor's brushes, the two clocks and the end-turn sound.
// Answers 1 (with nothing more made) when a picture is missing.
static int UI_THIS maininterface_init(struct game_maininterface *mi, int unused) {
    (void)unused;
    struct game_buffer pic;
    buffer_ctor(&pic);
    int sh = word(SCREEN_H), sw = word(SCREEN_W), w800 = sw == 0x320;
    mi->f1eac8 = 0;
    memset(game_at(SUB_IFACES), 0, 12 * 4);
    memset(game_at(MODE_STACK), 0, 0x1e * 4);
    mi->sub_mode = 0;
    ((void **)game_at(SUB_IFACES))[0] = &mi->sub_vtable;
    mi->alert = -1;
    mi->f216e8 = 0;
    mi->hover = 0;
    mi->f216e4 = 0;
    mi->sub_mode = 0;
    spot_init(&mi->spots, 1);
    layout(mi, w800, sw, sh);
    if (w800 && buffer_load_pcx(&pic, text(PIC_PANEL_800), NULL, 10, 0xec)) goto missing;
    layout2(mi);
    const char *face = *(const char **)game_at(FONT_FACE);
    font_init(&mi->font[0], face, 0xe, 1);
    font_init(&mi->font[1], face, 0xc, 0);
    font_init(&mi->font[2], face, 0xc, 1);
    if (buffer_load_pcx(&pic, text(w800 ? PIC_BUTTONS_800 : PIC_BUTTONS), NULL, 10, 0xec)) goto missing;
    const struct ui_rect *t = &mi->button_rect[5];
    spot_add(&mi->spots, SPOT_END_TURN, 0, t->left, t->top, t->right - t->left, t->bottom - t->top);
    graphic_win_init(&mi->win, mi->win_rect.left, mi->win_rect.top, mi->win_rect.right - mi->win_rect.left,
                     mi->win_rect.bottom - mi->win_rect.top, NULL, 0x1400000, NULL, NULL, NULL);
    buffer_copy_3(&pic, &mi->buf, 0, 0, pic.width, -pic.neg_height, 0, 0, mi->buf.width, -mi->buf.neg_height);
    sprite_init(&mi->spr_m[0], text(w800 ? PIC_BACK_800 : PIC_BACK), 0, 0);
    sprite_init(&mi->spr_m[1], text(w800 ? PIC_BACK2_800 : PIC_BACK2), 0, 0);
    for (int i = 0; i < 2; i++) mi->spr_m[i].full_w = 0x217, mi->spr_m[i].full_h = 0x60;
    game_flic_load(mi->turn_flic, &mi->buf, text(MOVIE_TURN), t->left, t->top, 1);

    buffer_load_pcx(&pic, text(w800 ? PIC_PARTS_800 : PIC_PARTS), NULL, 10, 0xec);
    for (int c = 0; c < 2; c++)
        for (int k = 0; k < 5; k++) cut(&mi->spr_f[5 * c + k], &pic, 1 + 0xbf * c, 1 + 0x1b * k, 0xbe, 0x1a);
    if (w800) {
        cut(&mi->spr_d[0], &pic, 0xc2, 0x88, 0x83, 0x33);
        cut(&mi->spr_d[1], &pic, 0xc2, 0xbc, 0xa6, 0x30);
        cut(&mi->spr_c[0], &pic, 0xc2, 0xed, 0x83, 0x33);
        cut(&mi->spr_c[1], &pic, 0xc2, 0x121, 0xa6, 0x30);
        for (int k = 0; k < 5; k++) cut(&mi->spr_e[2 * k], &pic, 0x180, 1 + 0x34 * k, 0x83, 0x33);
        for (int k = 0; k < 5; k++) cut(&mi->spr_e[2 * k + 1], &pic, 0x204, 1 + 0x31 * k, 0xa6, 0x30);
    } else {
        cut(&mi->spr_d[0], &pic, 0xc2, 0x88, 0xa4, 0x3c);
        cut(&mi->spr_d[1], &pic, 0xc2, 0xc5, 0xa4, 0x40);
        cut(&mi->spr_c[0], &pic, 0xc2, 0x106, 0xa4, 0x3c);
        cut(&mi->spr_c[1], &pic, 0xc2, 0x143, 0xa4, 0x40);
        for (int k = 0; k < 5; k++) cut(&mi->spr_e[2 * k], &pic, 0x180, 1 + 0x3d * k, 0xa4, 0x3c);
        for (int k = 0; k < 5; k++) cut(&mi->spr_e[2 * k + 1], &pic, 0x225, 1 + 0x41 * k, 0xa4, 0x40);
    }
    for (int k = 0; k < 3; k++) cut(&mi->spr_h[k], &pic, 1, 0xd9 + 0xf * k, 0x6a, 0xe);
    static const int strip_x[2][4] = {{0x2ab, 0x2bb, 0x2c4, 0x2cd}, {0x2c9, 0x2d9, 0x2e2, 0x2eb}};
    static const int strip_w[4] = {0xf, 8, 8, 0xf};
    for (int k = 0; k < 4; k++) cut(&mi->spr_b[k], &pic, strip_x[!w800][k], 1, strip_w[k], 0x211);
    static const int corner_y[4] = {0x117, 0x132, 0x155, 0x16f}, corner_h[4] = {0x1a, 0x22, 0x19, 0x22};
    for (int k = 0; k < 4; k++) cut(&mi->spr_a[k], &pic, 1, corner_y[k], 0x20, corner_h[k]);

    buffer_load_pcx(&pic, text(PIC_EDITOR), NULL, 10, 0xec);
    for (int k = 0; k < 3; k++) {
        cut(&mi->spr_g[k], &pic, 0x214, 0x8f + 0x21 * k, 0x36, 0x20);
        cut(&mi->spr_g[3 + k], &pic, 0x24b, 0x8f + 0x21 * k, 0x36, 0x20);
    }
    cut(&mi->spr_k, &pic, 0xd4, 1, 9, 0x93);
    for (int row = 0; row < 2; row++)
        for (int k = 0; k < 3; k++) cut(&mi->spr_l[3 * row + k], &pic, 0x18d + 0xd * k, 0x99 + 0x2b * row, 0xc, 0x2a);
    for (int i = 0, x = 0x15e, y = 0xf5; i < 25; i++) {
        if (i != 0) {
            if (i % 8 == 0) x = 0x15e, y += 0x39;
            else x += 0x2c;
        }
        for (int k = 0; k < 3; k++) cut(&mi->spr_i[3 * i + k], &pic, x, y + 0x13 * k, 0x2b, 0x12);
    }
    for (int c = 0; c < 6; c++)
        for (int k = 0; k < 3; k++) cut(&mi->spr_j[3 * c + k], &pic, 0x1d1 + 0x19 * c, 0x1b6 + 0x19 * k, 0x18, 0x18);
    buffer_close(&pic);

    // The status strip's three arrows (buttons 8 to 10, their pictures' size), at the stack box's left, at the left of
    // the area it is cut from, and at its right.
    const struct ui_rect *sb = &mi->stack_box;
    int pw = mi->spr_l[0].full_w, ph = mi->spr_l[0].full_h;
    int y = sb->top + (sb->bottom - ph - sb->top) / 2;
    set_rect(&mi->button_rect[8], sb->left + 4, y, sb->left + 4 + pw, y + ph);
    set_rect(&mi->button_rect[9], mi->back[3].left, y, mi->back[3].left + pw, y + ph);
    set_rect(&mi->button_rect[10], sb->right - pw - 4, y, sb->right - 4, y + ph);
    buffer_set_font(&mi->buf, &mi->font[0], NULL, NULL, NULL);
    buffer_set_text_color(&mi->buf, 0x40, -1, 1, 1);
    for (int i = 0; i < GROUPS; i++) button_group_init(&mi->group[i], i, i >= 2);

    make_button(mi, 1, initial(0x2af), 1001, &mi->button_rect[1]);
    bubble(mi, 1, game_label(0x312));
    make_button(mi, 0, initial(0x2b0), 1000, &mi->button_rect[0]);
    bubble(mi, 0, game_label(0x311));
    make_button(mi, 2, initial(0x36f), 1002, &mi->button_rect[2]);
    for (int k = 0; k < 3; k++) mi->button[2].frame[k] = game_at(FRAME_ARROW + 0x28 * k);
    bubble(mi, 2, game_label(0x370));
    hide(&mi->button[2].base.win);
    for (int i = 0; i < 3; i++) {
        button_group_add(&mi->group[0], &mi->button[i].base);
        buffer_set_font(&mi->button[i].base.buf, &mi->font[0], NULL, NULL, NULL);
        refresh(&mi->button[i]);
        refresh(&mi->button[i]);
    }
    button_group_set(&mi->group[0], 1, 1);

    static const int name[2] = {0x270, 0x20f}, help[2] = {0x30f, 0x310};
    for (int i = 3; i < 5; i++) {
        struct game_flat_button *b = &mi->button[i];
        make_button(mi, i, game_label(name[i - 3]), 1000 + i + 0, &mi->button_rect[i]);
        pictures(b, mi->spr_h);
        buffer_set_font(&b->base.buf, &mi->font[0], NULL, NULL, NULL);
        refresh(b);
        button_set_text_color(&b->base, 0x40, -1, 1, 1);
        b->text_color[0] = 0x65, b->text_color[1] = 0x41, b->text_color[2] = 0x41;
        refresh(b);
        bubble(mi, i, game_label(help[i - 3]));
    }
    make_button(mi, 6, NULL, 1006, &mi->button_rect[6]);
    bubble(mi, 6, game_label(0x132));
    pictures(&mi->button[6], &mi->spr_g[0]);
    make_button(mi, 7, NULL, 1007, &mi->button_rect[7]);
    bubble(mi, 7, game_label(0x3c8));
    pictures(&mi->button[7], &mi->spr_g[3]);
    for (int i = 6; i < 8; i++) {
        button_group_add(&mi->group[1], &mi->button[i].base);
        refresh(&mi->button[i]);
    }
    button_group_set(&mi->group[1], 1006, 1);
    for (int i = 8; i < 11; i++) {
        make_button(mi, i, NULL, 1000 + i, &mi->button_rect[i]);
        hide(&mi->button[i].base.win);
        pictures(&mi->button[i], &mi->spr_l[i == 10 ? 3 : 0]);
    }

    // The editor's brushes: five to a column, from the middle box's left, as tall as five of their pictures.
    const struct ui_rect *m = &mi->back[2];
    int bw = mi->spr_i[0].full_w, bh = mi->spr_i[0].full_h;
    int left = m->left + 7, top = m->top + 7 + (m->bottom - 7 - 5 * bh - (m->top + 7) - 4) / 2;
    int right = left + bw, bottom = top + bh;
    for (int k = 0; k < 25; k++) {
        if (k != 0) {
            int dy;
            if (k % 5 == 0) {
                dy = 4 * (top - bottom) - 4;
                int dx = right - left + 1;
                left += dx, right += dx;
            } else {
                dy = bottom - top + 1;
            }
            top += dy, bottom += dy;
        }
        set_rect(&mi->brush_rect[k], left, top, right, bottom);
    }
    // And the six size buttons, three to a column, right of them.
    bw = mi->spr_j[0].full_w, bh = mi->spr_j[0].full_h;
    left = mi->brush_rect[24].right + 9;
    top = m->top + 7 + (m->bottom - 7 - (3 * bh + 2) - (m->top + 7)) / 2;
    right = left + bw, bottom = top + bh;
    for (int k = 0; k < 6; k++) {
        if (k != 0) {
            int dy;
            if (k % 3 == 0) {
                dy = 2 * (top - bottom) - 2;
                int dx = right - left + 1;
                left += dx, right += dx;
            } else {
                dy = bottom - top + 1;
            }
            top += dy, bottom += dy;
        }
        set_rect(&mi->brush_rect[25 + k], left, top, right, bottom);
    }
    mi->editor_frame.left = 0, mi->editor_frame.right = 0;
    int32_t used[20];
    for (int i = 0; i < 20; i++) used[i] = word(EDITOR_ENTRIES + 0x20 * i);
    static const uint32_t name_at[4] = {EDIT_NAME_A, EDIT_NAME_B, EDIT_NAME_C, EDIT_NAME_D};
    for (int k = 0; k < 25; k++) {
        struct game_flat_button *b = &mi->button[11 + k];
        const struct ui_rect *r = &mi->brush_rect[k];
        union_rect(&mi->editor_frame, &mi->editor_frame, r);
        make_button(mi, 11 + k, NULL, 0x3f3 + k, r);
        hide(&b->base.win);
        pictures(b, &mi->spr_i[3 * k]);
        if (k + 0xb >= 0x11 && k + 0xb <= 0x1f) {
            int e = maininterface_editor_brush(k + 0xb, used, 20) - 6;
            bubble(mi, 11 + k, game_strings_get(game_strings, *(char **)game_at(EDIT_ENTRY_NAMES + 0x20 * e)));
        } else {
            game_str_buffer[0] = 0;
            char *s = NULL;
            if (k <= 5) s = game_label(0x3af + k);
            else if (k >= 21) s = game_strings_get(game_strings, *(char **)game_at(name_at[k - 21]));
            if (s) strcat(game_str_buffer, s);
            bubble(mi, 11 + k, game_str_buffer);
        }
        button_group_add(&mi->group[2], &b->base);
    }
    mi->editor_frame = maininterface_shrink(&mi->editor_frame, -3);
    button_group_set(&mi->group[2], 0x3f3, 1);
    mi->editor_frame2.left = 0, mi->editor_frame2.right = 0;
    if (!w800) {
        for (int k = 0; k < 6; k++) {
            struct game_flat_button *b = &mi->button[36 + k];
            const struct ui_rect *r = &mi->brush_rect[25 + k];
            union_rect(&mi->editor_frame2, &mi->editor_frame2, r);
            make_button(mi, 36 + k, NULL, 0x40c + k, r);
            hide(&b->base.win);
            pictures(b, &mi->spr_j[3 * k]);
            bubble(mi, 36 + k, game_label(0x3d9 + k));
            button_group_add(&mi->group[3], &b->base);
        }
        mi->editor_frame2 = maininterface_shrink(&mi->editor_frame2, -3);
        button_group_set(&mi->group[3], 0x40c, 1);
    }
    mi->editor_box = mi->editor_frame2;
    mi->editor_box.left = mi->editor_frame2.right + 3;
    mi->editor_box.right = mi->button_rect[1].left - 3;
    time_init_2(&mi->clock, (void *)(uintptr_t)game_va(0x45c200), NULL, (int)(uintptr_t)mi, 4000, 5);
    time_init_2(&mi->blink, (void *)(uintptr_t)game_va(0x45c200), (void *)1, (int)(uintptr_t)mi, 100, 5);
    game_wave_init(game_at(TURN_SOUND), text(SOUND_TURN), 4);
    game_wave_set_volume(game_at(TURN_SOUND), 0x23);
    buffer_dtor(&pic);
    return 0;
missing:
    buffer_dtor(&pic);
    return 1;
}

// ---- The main screen's sub interface (the vtable at 0xa14) -----------------------------------------------------

// Slot 0: the main screen goes behind another mode (0) or comes in front again (1).
static void UI_THIS maininterface_activate(void *sub, int on) {
    struct game_maininterface *mi = iface_of_sub(sub);
    if (!on) {
        time_stop(game_at(INFO_TIMER));
        int mode = mode_on_top();
        if (mode != 10 && mode != 3 && mode != 2) {
            ((void (*)(void))game_at(FN_STOP_TIMERS))();
            set_word(TIMERS_STOPPED, 1);
        }
        game_window_opening(game_at(MENU_WIN));
        game_overlay_close(game_at(MULTI_WIN));
        game_win_hide(message_box_win());
        for (int i = 0; i < BUTTONS; i++) hide(&mi->button[i].base.win);
        if (mode_on_top() != 10) hide(mi->ticker);
        mode = mode_on_top();
        if (mode == 10) return;
        if (mode == 5 && (word(REPORT_KIND) == 4 || word(REPORT_KIND) == 5)) return;
        game_worldwin_hide_all(game_at(WORLD_WIN));
        return;
    }
    ((this_fn)game_at(FN_FLIC_RESET))(mi->turn_flic);
    for (int i = 0; i < BUTTONS; i++) {
        struct game_win *w = &mi->button[i].base.win;
        if (i == 2) {
            int f = word(GAME_FLAGS) & 0xff;
            if ((f & 0x80) && (f & 0x40)) show(w);
        } else if (i >= 8 && i <= 10) {
            hide(w);
        } else if (i >= 11 && mi->group[0].sel != PANEL_EDITOR) {
            hide(w);
        } else {
            show(w);
        }
    }
    UI_VCALL(void(UI_THIS *)(void *), &mi->win, 0x30);
    call_this(FN_STATUS_REDRAW, STATUS_WIN);
    game_worldwin_show_all(game_at(WORLD_WIN));
    if (mi->group[0].sel == PANEL_MESSAGES) game_win_show(message_box_win(), 0);
    button_group_set(&mi->group[1], 0x3ee, 1);
    show(mi->ticker);
    time_start_3(game_at(INFO_TIMER));
    if (word(TIMERS_STOPPED)) ((void (*)(void))game_at(FN_START_TIMERS))();
    set_word(TIMERS_STOPPED, 0);
    graphic_win_soft_update_2(&the_iface()->win);
}

// Slot 0x40: a group's button was chosen (in the main screen only). The first group is the panel's mode: the window
// is drawn again. The third is the editor's brushes, the fourth the editor's box's choice; the second shows or hides
// the world windows.
static void UI_THIS maininterface_group_clicked(void *sub, int user, int old_id, int new_id) {
    (void)old_id;
    if (mode_on_top() != 0 || new_id < 0) return;
    int n = new_id - 1000;
    if (user == 0) {
        UI_VCALL(void(UI_THIS *)(void *), &iface_of_sub(sub)->win, 0x30);
    } else if (user == 2) {
        int32_t used[20];
        for (int i = 0; i < 20; i++) used[i] = word(EDITOR_ENTRIES + 0x20 * i);
        ((this_int_fn)game_at(FN_CONSOLE_BRUSH))(game_at(CONSOLE), maininterface_editor_brush(n, used, 20));
    } else if (user == 3) {
        set_word(EDITOR_BRUSH, n - 0x24);
        editor_draw(the_iface());
    } else if (n == 6) {
        call_this(FN_WORLD_SHOW, WORLD_WIN);
    } else {
        call_this(FN_WORLD_HIDE, WORLD_WIN);
    }
}

static int hit(int x, int y, uint32_t rect) { return in_box_2(x, y, game_at(rect)); }


// Slot 0xc: a click in the status strip's three boxes, or in the info boxes when they are shown.
static void UI_THIS maininterface_left_click(void *sub, int x, int y) {
    struct game_maininterface *mi = iface_of_sub(sub);
    if (hit(x, y, RECT_STATUS1) || hit(x, y, RECT_STATUS2) || hit(x, y, RECT_STATUS3)) {
        call_this_xy(FN_STATUS_LEFT, STATUS_WIN, x, y);
        return;
    }
    if (hit(x, y, INFO_WIN) && mi->group[0].sel == PANEL_INFO) call_this_xy(FN_INFO_LEFT, INFO_WIN, x, y);
}

// Slot 0x10: the same for a right click; the status strip is told which box (the second is 1).
static void UI_THIS maininterface_right_click(void *sub, int x, int y) {
    struct game_maininterface *mi = iface_of_sub(sub);
    typedef void(UI_THIS * right_fn)(void *, int, int, int);
    static const uint32_t boxes[3] = {RECT_STATUS1, RECT_STATUS2, RECT_STATUS3};
    for (int i = 0; i < 3; i++)
        if (hit(x, y, boxes[i])) {
            ((right_fn)game_at(FN_STATUS_RIGHT))(game_at(STATUS_WIN), x, y, i == 1);
            return;
        }
    if (hit(x, y, INFO_WIN) && mi->group[0].sel == PANEL_INFO) call_this_xy(FN_INFO_RIGHT, INFO_WIN, x, y);
}

// Slot 0x14: the button down on the end-turn button ends the turn.
static void UI_THIS maininterface_left_down(void *sub, int x, int y) {
    int id = y;
    if (spot_check(&iface_of_sub(sub)->spots, x, y, &id, NULL) != -1 && id == SPOT_END_TURN)
        game_console_end_my_turn(game_at(CONSOLE));
}


// Slot 0x20: the mouse moved. Over the end-turn button it is lit (once); over the status strip the unit or the square
// under the mouse is shown there; elsewhere the strip's hover is let go; leaving the button puts it out.
static void UI_THIS maininterface_mouse_move(void *sub, int x, int y) {
    struct game_maininterface *mi = iface_of_sub(sub);
    int32_t id, kind;
    if (spot_check(&mi->spots, x, y, &id, &kind) != -1 && id == SPOT_END_TURN) {
        if (mi->hover) return;
        mi->hover = 1;
        maininterface_redraw_complete(mi);
        return;
    }
    typedef void(UI_THIS * active_fn)(void *, int, int, int);
    if (spot_check(game_at(STATUS_SPOTS), x, y, &id, &kind) >= 0) {
        if (kind == 0xb) {
            if (id != word(STATUS_HOVER_KIND)) {
                set_word(STATUS_HOVER_KIND, id);
                set_word(STATUS_HOVER_ID, -1);
                ((active_fn)game_at(FN_STATUS_DRAW_ACTIVE))(game_at(STATUS_WIN), -1, id, 0);
            }
        } else if (kind == 0) {
            if (id != word(STATUS_HOVER_ID)) {
                set_word(STATUS_HOVER_KIND, -1);
                set_word(STATUS_HOVER_ID, id);
                ((active_fn)game_at(FN_STATUS_DRAW_ACTIVE))(game_at(STATUS_WIN), id, -1, 0);
            }
        } else {
            call_this(FN_STATUS_RESET_ACTIVE, STATUS_WIN);
        }
    } else {
        call_this(FN_STATUS_RESET_ACTIVE, STATUS_WIN);
    }
    if (mi->hover == 1) {
        mi->hover = 0;
        maininterface_redraw_complete(mi);
    }
}

// Slot 0x24: the mouse left the window: the strip's hover is let go and the end-turn button put out.
static void UI_THIS maininterface_mouse_leave(void *sub, int x, int y) {
    (void)x, (void)y;
    struct game_maininterface *mi = iface_of_sub(sub);
    call_this(FN_STATUS_RESET_ACTIVE, STATUS_WIN);
    if (mi->hover == 1) {
        mi->hover = 0;
        maininterface_redraw_complete(mi);
    }
}

// Slot 0x28: a list's position, passed to the message window.
static void UI_THIS maininterface_list_pos(void *sub, int a, int b) {
    (void)sub;
    ((void(UI_THIS *)(void *, int, int))game_at(FN_MESSAGE_SELECTED))(game_at(MESSAGE_WIN), a, b);
}


// Slot 0x34: the panel's buttons. 1003 opens the menu bar's popup or closes it, 1004 the multiplayer window; 1008 and 1009
// move the unit shown in the status strip down its stack, 1010 to the top of it (the stack's last unit is moved up),
// and the strip is drawn again, told the stack is in order.
static void UI_THIS maininterface_button_clicked(void *sub, int id) {
    (void)sub;
    switch (id) {
    case 1003:
        if (win_is_visible(game_at(MENU_WIN))) {
            call_this(FN_MENU_CLOSE, MENU_WIN);
            game_window_opening(game_at(MENU_WIN));
        } else {
            game_window_closing(game_at(MENU_WIN));
        }
        return;
    case 1004:
        if (word(MULTI_WIN_ON)) game_overlay_close(game_at(MULTI_WIN));
        else game_overlay_open(game_at(MULTI_WIN));
        return;
    case 1008:
    case 1009: {
        int veh = game_veh_at(word(STATUS_X), word(STATUS_Y));
        if (veh < 0) return;
        ((void (*)(int))game_at(FN_VEH_DEMOTE))(veh);
        break;
    }
    case 1010: {
        int veh = game_veh_at(word(STATUS_X), word(STATUS_Y));
        if (veh < 0) return;
        while (game_vehs[veh].next_in_stack >= 0) veh = game_vehs[veh].next_in_stack;
        ((void (*)(int))game_at(FN_VEH_PROMOTE))(veh);
        break;
    }
    default:
        return;
    }
    set_word(STACK_SORTED, 1);
    call_this(FN_STATUS_REDRAW, STATUS_WIN);
    set_word(STACK_SORTED, 0);
}

// ---- Hooks ------------------------------------------------------------------------------------------------------

#define FWD_BYTES 0x55, 0x8b, 0xec, 0x83, 0x3d, 0x1c, 0xf2, 0x68, 0x00, 0x01  // push ebp; mov ebp, esp; cmp [0x68f21c], 1

static const struct hook maininterface_hooks[] = {
    UI_HOOK(0x459680, maininterface_init, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x3b, 0x57, 0x65, 0x00),
    UI_HOOK(0x45ef10, maininterface_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x19, 0x57, 0x65, 0x00),
    UI_HOOK(0x45be80, maininterface_set_date, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x74),
    UI_HOOK(0x45c0b0, maininterface_ticker, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x08),
    UI_HOOK(0x45c0f0, maininterface_ticker_short, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x4d, 0x57, 0x65, 0x00),
    UI_HOOK(0x45c200, maininterface_clock_callback, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10, 0x56),
    UI_HOOK(0x45c290, maininterface_restore_back, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x56, 0x57),
    UI_HOOK(0x45c3a0, maininterface_redraw_complete, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x10, 0x01, 0x00, 0x00),
    UI_HOOK(0x45b550, maininterface_editor_draw, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x64, 0x01, 0x00, 0x00),
    UI_HOOK(0x45bc50, maininterface_on_redraw, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10, 0xa1, 0x2c, 0x39, 0x7d, 0x00),
    UI_HOOK(0x45c700, maininterface_on_left_click, FWD_BYTES),
    UI_HOOK(0x45c740, maininterface_on_right_click, FWD_BYTES),
    UI_HOOK(0x45c780, maininterface_on_left_down, FWD_BYTES),
    UI_HOOK(0x45c7c0, maininterface_on_right_down, FWD_BYTES),
    UI_HOOK(0x45c800, maininterface_on_button_clicked, FWD_BYTES),
    UI_HOOK(0x45c940, maininterface_on_group, FWD_BYTES),
    UI_HOOK(0x45c980, maininterface_on_mouse_move, FWD_BYTES),
    UI_HOOK(0x45c9c0, maininterface_on_mouse_leave, FWD_BYTES),
    // Checked by uirec.c's sweep (no scene shows them; see the header).
    UI_HOOK(0x45c5c0, maininterface_on_unk_08, FWD_BYTES),
    UI_HOOK(0x45c600, maininterface_on_unk_04, FWD_BYTES),
    UI_HOOK(0x45c640, maininterface_on_double_click, FWD_BYTES),
    UI_HOOK(0x45c680, maininterface_on_unk_30, FWD_BYTES),
    UI_HOOK(0x45c6c0, maininterface_on_unk_18, FWD_BYTES),
    UI_HOOK(0x45c830, maininterface_on_unk_38, FWD_BYTES),
    UI_HOOK(0x45c870, maininterface_on_unk_3c, FWD_BYTES),
    UI_HOOK(0x45c8b0, maininterface_on_unk_44, FWD_BYTES),
    UI_HOOK(0x45c8f0, maininterface_on_unk_48, FWD_BYTES),
    UI_HOOK(0x45ca00, maininterface_on_list, FWD_BYTES),
    UI_HOOK(0x45c180, maininterface_clock, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),
    UI_HOOK(0x45cd80, maininterface_double_click, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x0c),
    UI_HOOK(0x45cf80, maininterface_bubble, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),
    UI_HOOK(0x45ca40, maininterface_activate, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x53, 0x56, 0x57),
    UI_HOOK(0x45ccb0, maininterface_group_clicked, 0x55, 0x8b, 0xec, 0xa1, 0x2c, 0x39, 0x7d, 0x00),
    UI_HOOK(0x45cdc0, maininterface_left_click, 0x55, 0x8b, 0xec, 0x53, 0x56, 0x8b, 0x75, 0x0c),
    UI_HOOK(0x45ce80, maininterface_right_click, 0x55, 0x8b, 0xec, 0x53, 0x56, 0x8b, 0x75, 0x0c),
    UI_HOOK(0x45cf40, maininterface_left_down, 0x55, 0x8b, 0xec, 0x8b, 0x55, 0x0c),
    UI_HOOK(0x45d000, maininterface_mouse_move, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x08),
    UI_HOOK(0x45d110, maininterface_mouse_leave, 0x56, 0x8b, 0xf1, 0xb9, 0x68, 0x55, 0x8c, 0x00),
    UI_HOOK(0x45d140, maininterface_list_pos, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),
    UI_HOOK(0x45d170, maininterface_button_clicked, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
};

struct hook_module maininterface_module = {"maininterface", maininterface_hooks, UI_HOOK_COUNT(maininterface_hooks), NULL, NULL, -1};
