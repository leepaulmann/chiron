// The network game's set-up window, "MULTIPLAYER SETUP" (the game's object at 0x80a6f8, vtable 0x66ccec), rebuilt from the
// disassembly as a screen module: its draws (the window, the custom options, the players' names, factions and difficulties, the
// game's settings), its click and button handlers, the settings' and a seat's menus, the seat's password, the idle check its modal
// loop and menus run, a record filled from the faction list, and the senders of its packets.
//
// net_start (0x58db30) opens it through its exec (0x482490) in a network game only. tests/scenes/netsetup.scene calls the exec
// directly, with the network library's send replaced by a recorder (`host net_sends 0`; without a DirectPlay session the original's
// send puts up a message box), this machine made the host and two players counted; `host net_call` reaches what only the network
// handler calls. Nothing here reads the network flag 0x93f660.
//
// The player's own names dialog 0x47bbf0 is checked by netsetup_names.scene (its Popup stands behind the window, so the record it
// sends is what shows) and the game-type menu 0x47d300 by netsetup_type.scene. The menu's file boxes open behind the window too and
// are cancelled blind, so its paths after a file is read (the faction list made from a scenario's or saved game's factions, the
// players' count check and the 0x2f0e notice) are walked by no scene; nor are the names dialog's second button and Random faction.
//
// The exec 0x482490 (the faction list made, the host's records sent, the layout, the chat parts and the two buttons, the modal loop,
// the parts taken down), the faction list's build 0x481fd0 (read from the script and the faction files, or copied from the host's
// packet) and the constructor 0x481c50 (a static initializer, after hooks_apply) are rebuilt too and checked by netsetup.scene.
// The key handler, the chat line and its colour callback are hooked too and checked through host steps (see the table at the
// end); the destructor, its member's destructor, the deleting destructor and its thunk, and the player record's constructor
// are uilife2.c's, checked on twins and spies. Left to the original: the launch 0x482d90 (it faults without a session, in the
// original's code too: a scene can only end at its question), the 3-byte stubs at 0x47f940/0x47f950 and the constant
// 0x47b750, and the dead 0x47fe80. The idle method 0x483190, which nothing calls, is uilife2.c's, checked against spies.
//
// Things a scene cannot see that may differ: the original builds a string list on the stack in the settings' draw that it never
// uses (not built here), and a Popup in the password check that it never shows (built here too); packets' bytes that the
// original leaves as stack garbage are zero here.
#include "netsetup.h"
#include "ui.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../engine/bufimg.h"
#include "../engine/buffer.h"
#include "../engine/bufobj.h"
#include "../engine/dlgwidget.h"
#include "../engine/button.h"
#include "../engine/game.h"
#include "../engine/hooks.h"
#include "../engine/menu.h"
#include "../engine/sprite.h"
#include "../engine/text.h"
#include "../engine/textfile.h"
#include "../engine/win.h"
#include "../engine/edit.h"
#include "../engine/scroll.h"
#include "listui.h"

// ---- The object -------------------------------------------------------------------------------------------

enum { NETSETUP_BASE = 0x80a6f8, SETTINGS_ROWS = 9, PLAYERS = 7, MAP_SIZE_NAMES = 32 };

struct game_netsetup {
    struct game_win win;     // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;  // 0x444 (its whole rectangle, buf.full, is the window's)
    GAME_PAD(0x9cc, 0xa14);
    struct ui_rect title;           // 0xa14: the window's title ("MULTIPLAYER SETUP")
    struct ui_rect settings;        // 0xa24: the game's settings (difficulty, time controls, the map)
    struct ui_rect settings_head;   // 0xa34: their heading (the game's name)
    struct ui_rect settings_frame;  // 0xa44: both, 3 pixels larger
    struct ui_rect players_head;    // 0xa54: "PLAYERS"
    struct ui_rect players_frame;   // 0xa64: the players' panel
    struct ui_rect name[PLAYERS];      // 0xa74: a player's name (and the faction's leader)
    struct ui_rect faction[PLAYERS];   // 0xae4: the faction chosen
    struct ui_rect level[PLAYERS];     // 0xb54: the difficulty chosen
    struct ui_rect lock[PLAYERS];      // 0xbc4: the lock (a human seated)
    GAME_PAD(0xc34, 0xc34);
    struct ui_rect launch_rect;     // 0xc34: LAUNCH GAME
    struct ui_rect cancel_rect;     // 0xc44: CANCEL
    struct ui_rect ready[PLAYERS];  // 0xc54: the ready box
    struct ui_rect chat_list;       // 0xcc4: the chat lines
    struct ui_rect chat_edit;       // 0xcd4: the chat line typed
    struct ui_rect chat_frame;      // 0xce4: both, 3 pixels larger
    struct ui_rect options_head;    // 0xcf4: "CUSTOM GAME OPTIONS"
    struct ui_rect options_frame;   // 0xd04: the options' panel
    struct ui_rect options_left;    // 0xd14: the two columns of check boxes
    struct ui_rect options_right;   // 0xd24
    struct game_spot spot;          // 0xd34: kinds 0 the settings, 1 the options, 2 a player's name and ready box,
                                    // 3 the faction, 4 the difficulty, 5 the lock
    uint8_t chat_box[0x38e0 - 0xd40];   // 0xd40: the StringBox of chat lines
    uint8_t edit[0x4454 - 0x38e0];      // 0x38e0: the EditBox the chat is typed in
    uint8_t check[0x4f7c - 0x4454];     // 0x4454: a CheckBox (built and closed, never set up)
    struct game_flat_button launch;     // 0x4f7c: LAUNCH GAME (a client's READY / NOT READY)
    struct game_flat_button cancel;     // 0x5ac8
    char size_name[MAP_SIZE_NAMES][0x80];  // 0x6614: the planet sizes' names, read from the script
    int32_t result;   // 0x7614: 1 when the game is launched, -1 when cancelled
    int32_t all_ready;  // 0x7618
    int32_t f761c, f7620;  // set to -1 when the window is taken down
    GAME_PAD(0x7624, 0x772c);
    uint8_t *list;    // 0x772c: the factions to choose from (a count, then records of 0x190 bytes from +4)
    uint8_t *list_copy;  // 0x7730
};
GAME_AT(struct game_netsetup, title, 0xa14);
GAME_AT(struct game_netsetup, players_frame, 0xa64);
GAME_AT(struct game_netsetup, lock, 0xbc4);
GAME_AT(struct game_netsetup, launch_rect, 0xc34);
GAME_AT(struct game_netsetup, ready, 0xc54);
GAME_AT(struct game_netsetup, chat_list, 0xcc4);
GAME_AT(struct game_netsetup, options_right, 0xd24);
GAME_AT(struct game_netsetup, spot, 0xd34);
GAME_AT(struct game_netsetup, chat_box, 0xd40);
GAME_AT(struct game_netsetup, edit, 0x38e0);
GAME_AT(struct game_netsetup, launch, 0x4f7c);
GAME_AT(struct game_netsetup, cancel, 0x5ac8);
GAME_AT(struct game_netsetup, size_name, 0x6614);
GAME_AT(struct game_netsetup, result, 0x7614);
GAME_AT(struct game_netsetup, list, 0x772c);
_Static_assert(sizeof(struct game_netsetup) == 0x7734, "layout of the game's network set-up window");

// A record of the faction list: 0x190 bytes from the list's +4... the offsets the original uses are from the record's own start
// (record i at list + 0x190 * i).
enum { REC = 0x190, REC_ID = 4, REC_COLOR = 8, REC_ON = 9, REC_NAME = 0xa, REC_LEADER = 0x62 };

enum { SPOT_SETTING = 0, SPOT_OPTION = 1, SPOT_PLAYER = 2, SPOT_FACTION = 3, SPOT_LEVEL = 4, SPOT_LOCK = 5 };
enum { ID_SIMULTANEOUS = 0x64 };

// ---- The game's data and code it uses (by address) ---------------------------------------------------------

enum {
    NET_HOST = 0x93e8c0,       // this machine is the host
    DAEMON = 0x93cd90,         // the network daemon
    MY_ID = 0x93d4f0,          // this machine's player id
    HOST_ID = 0x93d4f4,        // the host's
    PLAYER_COUNT = 0x93d4f8,
    PLAYER_IDS = 0x93d6b8,     // per seat, 0x19c apart: the player id seated there
    PLAYER_ADDR = 0x93d51c,    // per seat, the same stride: the player's address
    SEAT_STRIDE = 0x19c,
    RECORDS = 0x90db98,        // the setup's player records, 0x17c apart; record 0 is unused, 1..7 the seats
    RECORD_SIZE = 0x17c,
    SETUP_KIND = 0x90e778,     // 0 a new random game, 1 a new game on a map, 2 a scenario, 3 a saved game
    SETUP_NAME = 0x90e79c,     // the scenario's or map's name (empty for a random map)
    SETUP_OPTIONS = 0x90e8e0,  // 6 words sent with every change of the options
    SETUP_LEVEL = 0x90e8e2,    // the global difficulty
    SETUP_TIME = 0x90e8e3,     // the time controls
    SETUP_WIDTH = 0x90e8e4, SETUP_HEIGHT = 0x90e8e5,  // a scenario's size
    SETUP_SIZE = 0x90e8e6, SETUP_OCEAN = 0x90e8e7, SETUP_EROSION = 0x90e8e8, SETUP_NATIVES = 0x90e8e9, SETUP_CLOUDS = 0x90e8ea,
    SETUP_RULES = 0x90e8ec,    // the custom options' bits
    SETUP_RULES2 = 0x90e8f0,
    SETUP_FLAGS = 0x90e8f4,    // 0x10: simultaneous moves off
    GAME_TITLE = 0x93d494,     // char *: the session's name
    LEVEL_NAMES = 0x96c85c,    // char * per difficulty (the string table's)
    TIME_NAMES = 0x94f1b8,     // per time control, 0x20 apart: its name (char *)
    STR_BUFFER = 0x9b86a0,
    WRAP_X = 0x9b39d8,         // where buffer_wrap_3 left off
    STRLIST_HEAD = 0x9b3374,   // a word the settings' draw clears while it draws (an unused string list's)
    SCRIPT = 0x691b0c,         // char *: the script file
    S_SPACE = 0x682820, S_COLON = 0x682e94, S_OPEN = 0x682e9c, S_CLOSE = 0x682e98,
    S_OPTIONS_LABEL = 0x6868a8,  // the script label of the options' lines
    S_OPTION_TAIL = 0x6868a4,
    S_NO_PLAYER = 0x6868b0,
    ARROW = 0x788038,          // the sprite of a setting that can be changed (a Sprite; its full height at 0x1c)
    CHECK = 0x7794d8,          // three Sprites: the check box clear, (unused), set
    LOCK_OPEN = 0x7ac040, LOCK_SHUT = 0x7ac06c,
    FRAME_OUTER = 0x78d690, FRAME_PANEL = 0x78d5a0, FRAME_HEAD = 0x78d618, FRAME_FIELD = 0x78d528,
    FRAME_READY = 0x78dca8,    // two frames 0x50 apart: the ready box empty, ticked
};
// Labels (labels.txt).
enum {
    LABEL_TITLE = 0xfc, LABEL_PLAYERS = 0x105, LABEL_OPTIONS = 0x3e7, LABEL_DIFFICULTY = 0x3e9, LABEL_TIME = 0x403,
    LABEL_TYPE = 0x41e, LABEL_RANDOM_MAP = 0x41f, LABEL_TYPE_MAP = 4, LABEL_TYPE_SCENARIO = 0x406, LABEL_TYPE_SAVED = 0x405,
    LABEL_SIZE = 0x3eb, LABEL_RANDOM = 0x3f9, LABEL_OCEAN = 0x3ec, LABEL_EROSION = 0x3ed, LABEL_NATIVES = 0x3ee, LABEL_CLOUDS = 0x3ef,
    LABEL_FROM_SCENARIO = 0x400, LABEL_OCEAN_0 = 0x3d8, LABEL_EROSION_0 = 0x3db, LABEL_NATIVES_0 = 0x3e4, LABEL_CLOUDS_0 = 0x3e1,
    LABEL_MISSING = 0x44f, LABEL_SIMULTANEOUS = 0x429, LABEL_READY = 0x414, LABEL_NOT_READY = 0x415,
};

static void *at(uint32_t addr) { return game_at(addr); }
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static void put_word(uint32_t addr, int32_t v) { *(int32_t *)game_at(addr) = v; }
static uint8_t byte(uint32_t addr) { return *(uint8_t *)game_at(addr); }
static int8_t sbyte(uint32_t addr) { return *(int8_t *)game_at(addr); }
static char *text(uint32_t addr) { return game_at(addr); }
static char *str(void) { return text(STR_BUFFER); }
static int host(void) { return word(NET_HOST) != 0; }
static int kind(void) { return word(SETUP_KIND); }
static uint8_t *record(int seat) { return (uint8_t *)at(RECORDS + RECORD_SIZE * (uint32_t)seat); }
static int32_t seat_id(int i) { return word(PLAYER_IDS + SEAT_STRIDE * (uint32_t)i); }
static char *string_at(uint32_t addr) { return game_strings_get(game_strings, *(char **)at(addr)); }
static struct game_sprite *sprite(uint32_t addr) { return at(addr); }
static const struct game_box_frame *frame(uint32_t addr) { return at(addr); }
static struct game_netsetup *self(void) { return at(NETSETUP_BASE); }

typedef int(UI_THIS *daemon_fn)(void *, int);
// The daemon's seat (1..7) of a player id, or 0 (0x4e25e0).
static int seat_of(int32_t id) { return ((daemon_fn)(uintptr_t)game_va(0x4e25e0))(at(DAEMON), id); }
// A player's name, as the network library has it (0x631a20): NULL for an id it does not know.
static char *player_name(int32_t id) { return ((char *(UI_THIS *)(void *, int))(uintptr_t)game_va(0x631a20))(at(DAEMON), id); }
// The network library's send (0x630080).
static int send_raw(void *packet, int size, int32_t to, int flag) {
    return ((int(UI_THIS *)(void *, void *, int, int, int))(uintptr_t)game_va(0x630080))(at(DAEMON), packet, size, to, flag);
}
static int my_seat(void) { return seat_of(word(MY_ID)); }
static int i_am_host(void) { return word(MY_ID) == word(HOST_ID); }

static void itoa10(int v, char *out) { snprintf(out, 16, "%d", v); }

static void set_font(struct game_buffer *b, int size) { buffer_set_font(b, game_find_font(size, 1), NULL, NULL, NULL); }
static void box(struct game_netsetup *w, const struct ui_rect *r, uint32_t f) { buffer_box_sprite(&w->buf, &r->left, frame(f)); }
static void clip(struct game_netsetup *w, const struct ui_rect *r) { buffer_set_clip(&w->buf, &r->left); }
static void unclip(struct game_netsetup *w) { buffer_set_clip(&w->buf, w->buf.full); }
static void draw_sprite(struct game_netsetup *w, uint32_t s, int x, int y) { sprite_draw_3(sprite(s), &w->buf, sprite(s)->key, x, y); }
static void write_rect(struct game_netsetup *w, const char *s, const struct ui_rect *r) {
    buffer_write_l_4(&w->buf, s, &r->left, (int)strlen(s));
}
static void add_spot(struct game_netsetup *w, int id, int k, const struct ui_rect *r) {
    spot_add(&w->spot, id, k, r->left, r->top, r->right - r->left, r->bottom - r->top);
}
// A heading: the label in capitals, centred in the rectangle.
static void heading(struct game_netsetup *w, int label, const struct ui_rect *r) {
    str()[0] = 0;
    strcat(str(), game_label(label));
    (*game_char_upper)(str());
    set_font(&w->buf, 0xe);
    buffer_set_text_color(&w->buf, 0xe1, -1, 1, 1);
    buffer_write_cent_l_7(&w->buf, str(), &r->left, (int)strlen(str()));
}
// The arrow of a field the player can change, at its right, centred in its height.
static void field_arrow(struct game_netsetup *w, const struct ui_rect *r) {
    struct game_sprite *a = sprite(ARROW);
    draw_sprite(w, ARROW, r->right - 10, r->top + (r->bottom - a->full_h - r->top) / 2);
}

// ---- Pure parts --------------------------------------------------------------------------------------------

// The bit an option's check box stands for, by its spot id (0..17 the script's lines, 0x64 the simultaneous moves), and the word
// it is in (NETSETUP_RULES, NETSETUP_RULES2 or NETSETUP_FLAGS); 0 for the 16th line, which has no box, and any other id.
uint32_t netsetup_option_bit(int id, int *which) {
    static const uint32_t bits[] = {0x800, 2, 8, 4, 0x1000, 1, 0x10, 0x20, 0x4000, 0x200, 0x40, 0x100, 0x2000, 0x8000, 0x80, 0,
                                    0x800000, 0x1000000};
    *which = NETSETUP_RULES;
    if (id == 0x64) return *which = NETSETUP_FLAGS, 0x10;
    if (id < 0 || id > 17) return 0;
    if (id >= 16) *which = NETSETUP_RULES2;
    return bits[id];
}

// The player count the players' menu writes: the line picked counted from the menu's first number, kept to 2..7.
int netsetup_players_pick(int pick, int base) {
    int v = pick + base;
    return v < 2 ? 2 : v > 7 ? 7 : v;
}

// ---- Drawing -----------------------------------------------------------------------------------------------

// 0x47b380: the colour of the seat's text: its faction's colour (the list's byte 8); 0xff with no faction chosen. A faction that
// an earlier seat also chose takes the colour of the first faction no seat has chosen.
int UI_THIS netsetup_seat_color(struct game_netsetup *w, int seat) {
    uint8_t *list = w->list;
    if (!list) return 0;
    int f = *(int8_t *)(record(seat) + 3);
    if (f == -1) return 0xff;
    int j = 1;
    while (j < seat && *(int8_t *)(record(j) + 3) != f) j++;
    if (j != seat) {
        int n = list[1];
        f = 0;
        while (f < n) {
            int last = word(PLAYER_COUNT) + 1, k = 1;
            while (k < last && *(int8_t *)(record(k) + 3) != f) k++;
            if (k == last) break;
            f++;
        }
    }
    return list[REC * f + REC_COLOR];
}

// 0x4832d0: the chat list's colour callback: the text colour of the line's seat.
void UI_CDECL netsetup_line_color(int seat) {
    struct game_netsetup *w = self();
    buffer_set_text_color((struct game_buffer *)(w->chat_box + 0x444), netsetup_seat_color(w, seat), 0, 1, 1);
}

// 0x47f960: the custom game options: two columns of check boxes, the first the simultaneous moves (the setup flags' 0x10, set
// when off), then the lines of the script's options section, each a bit of the rules words (the 16th line has no box and is
// skipped). Only the host can click them.
static uint32_t option_word(int which) { return which == NETSETUP_RULES ? SETUP_RULES : which == NETSETUP_RULES2 ? SETUP_RULES2 : SETUP_FLAGS; }
static int option_on(int i) {
    int which;
    uint32_t b = netsetup_option_bit(i, &which);
    if (i == 11) return !(word(SETUP_RULES) & 0x100);  // shown the other way round
    return (word(option_word(which)) & b) != 0;
}
static void check_box(struct game_netsetup *w, int on, int x, int y) {
    struct game_sprite *s = sprite(CHECK) + (on ? 2 : 0);
    sprite_draw_3(s, &w->buf, s->key, x, y);
}
void UI_THIS netsetup_draw_options(struct game_netsetup *w) {
    spot_kill_type(&w->spot, SPOT_OPTION);
    box(w, &w->options_frame, FRAME_PANEL);
    box(w, &w->options_head, FRAME_FIELD);
    heading(w, LABEL_OPTIONS, &w->options_head);
    box(w, &w->options_left, FRAME_FIELD);
    box(w, &w->options_right, FRAME_FIELD);
    struct ui_rect r = {w->options_left.left - 0x14, w->options_left.top, 0, w->options_left.top + 0x12};
    r.right = (w->options_left.right - w->options_left.left) + r.left - 6;
    set_font(&w->buf, 0xc);
    int on = !(word(SETUP_FLAGS) & 0x10);
    check_box(w, on, r.left, r.top);
    if (host()) add_spot(w, ID_SIMULTANEOUS, SPOT_OPTION, &r);
    r.left += 0x19;
    buffer_set_text_color(&w->buf, on ? 0xde : 0xe4, -1, 1, 1);
    char line[0x100];
    line[0] = 0;
    strcat(line, game_label(LABEL_SIMULTANEOUS));
    strcat(line, text(S_OPTION_TAIL));
    buffer_write_l_4(&w->buf, line, &r.left, (int)strlen(line));
    r.top += 0x14, r.bottom += 0x14, r.left -= 0x19;
    if (game_x_text_open(*(char **)at(SCRIPT), text(S_OPTIONS_LABEL))) return;
    char *t = text_get();
    while (*t == '#') t = text_get();
    for (int i = 0; i < 0x12; i++) {
        if (i == 15) {
            t = text_get();
            continue;
        }
        on = option_on(i);
        check_box(w, on, r.left, r.top);
        if (host()) add_spot(w, i, SPOT_OPTION, &r);
        r.left += 0x19;
        if (t) {
            buffer_set_text_color(&w->buf, on ? 0xde : 0xe4, -1, 1, 1);
            buffer_write_l_4(&w->buf, t, &r.left, (int)strlen(t));
        }
        r.left -= 0x19;
        if (i == 7) {
            r.left += 0x18a, r.right += 0x18a;
            r.top -= 0xa0, r.bottom -= 0xa0;
        } else {
            r.top += 0x14, r.bottom += 0x14;
        }
        t = text_get();
    }
    text_close();
}

// Whether this machine may change a seat's faction and difficulty: its own seat, or (the host) an empty one.
static int may_change(int seat) {
    if (seat == my_seat()) return 1;
    return i_am_host() && record(seat)[0] == 0xff;
}

// 0x47fed0: the factions column: each seat's faction (the list's leader, then ": " and the seat's leader name when it differs;
// "Random" with none chosen), in the seat's colour, with the arrow where this machine may change it. In a saved game only the
// list's seats are shown, and an empty one is left blank.
void UI_THIS netsetup_draw_factions(struct game_netsetup *w) {
    spot_kill_type(&w->spot, SPOT_FACTION);
    for (int i = 0; i < PLAYERS; i++) {
        uint8_t *r = record(i + 1);
        char *leader = (char *)r + 0x45;
        if (kind() == 3 && i >= w->list[0]) return;
        struct ui_rect *f = &w->faction[i];
        box(w, f, FRAME_FIELD);
        if (kind() == 3 && r[0] == 0xff) continue;
        int choice = (int8_t)r[3];
        if (may_change(i + 1)) field_arrow(w, f);
        set_font(&w->buf, 0xe);
        buffer_set_text_color(&w->buf, netsetup_seat_color(w, i + 1), 0, 1, 1);
        struct ui_rect c = {f->left + 4, f->top, f->right - 0xb, f->bottom};
        clip(w, &c);
        str()[0] = 0;
        const char *name = choice != -1 ? (char *)w->list + REC * choice + REC_LEADER : game_label(LABEL_RANDOM);
        strcat(str(), name);
        if (strcmp(name, leader)) {
            strcat(str(), text(S_COLON));
            strcat(str(), text(S_SPACE));
            strcat(str(), leader);
        }
        write_rect(w, str(), &c);
        unclip(w);
        add_spot(w, i, SPOT_FACTION, f);
    }
}

// 0x480180: the difficulty column: each seat's difficulty, in the seat's colour, with the arrow where this machine may change it.
void UI_THIS netsetup_draw_levels(struct game_netsetup *w) {
    spot_kill_type(&w->spot, SPOT_LEVEL);
    for (int i = 0; i < PLAYERS; i++) {
        uint8_t *r = record(i + 1);
        if (kind() == 3 && i >= w->list[0]) return;
        struct ui_rect *f = &w->level[i];
        box(w, f, FRAME_FIELD);
        if (kind() == 3 && r[0] == 0xff) continue;
        if (may_change(i + 1)) field_arrow(w, f);
        set_font(&w->buf, 0xe);
        buffer_set_text_color(&w->buf, netsetup_seat_color(w, i + 1), 0, 1, 1);
        struct ui_rect c = {f->left + 4, f->top, f->right - 4, f->bottom};
        clip(w, &c);
        char *s = string_at(LEVEL_NAMES + 4 * (uint32_t)(int8_t)r[2]);
        if (s) write_rect(w, s, &c);
        unclip(w);
        add_spot(w, i, SPOT_LEVEL, f);
    }
}

// 0x480370: the players: per seat the ready box, the lock (shut where a human is seated: in a scenario or saved game, the seat's
// faction belongs to another player), and the name (the player's, or "Computer") with the faction's leader. A client's button
// says READY or NOT READY.
void UI_THIS netsetup_draw_players(struct game_netsetup *w) {
    spot_kill_type(&w->spot, SPOT_PLAYER);
    spot_kill_type(&w->spot, SPOT_LOCK);
    int mine = my_seat();
    box(w, &w->players_frame, FRAME_PANEL);
    box(w, &w->players_head, FRAME_HEAD);
    heading(w, LABEL_PLAYERS, &w->players_head);
    for (int i = 0; i < PLAYERS; i++) {
        uint8_t *r = record(i + 1);
        int32_t id = *(int32_t *)(r + 0x178);
        if (kind() == 3 && i >= w->list[0]) break;
        box(w, &w->name[i], FRAME_FIELD);
        box(w, &w->lock[i], FRAME_FIELD);
        box(w, &w->ready[i], FRAME_READY + (r[1] ? 0x50 : 0));
        if (kind() == 3 && r[0] == 0xff) continue;
        int choice = (int8_t)r[3];
        int shut;
        if (kind() == 2 || kind() == 3) {
            int32_t owner = choice != -1 ? *(int32_t *)(w->list + REC * choice + REC_ID) : 0;
            shut = owner && owner != id;
        } else {
            shut = id != 0;
        }
        uint32_t s = shut ? LOCK_SHUT : LOCK_OPEN;
        sprite_draw_2(sprite(s), &w->buf, sprite(s)->key, w->lock[i].left + 1, w->lock[i].top, 1, 1);
        if ((kind() == 0 || kind() == 1) && i + 1 == mine) field_arrow(w, &w->name[i]);
        set_font(&w->buf, 0xe);
        buffer_set_text_color(&w->buf, netsetup_seat_color(w, i + 1), 0, 1, 1);
        struct ui_rect *n = &w->name[i];
        struct ui_rect c = {n->left + 4, n->top, n->right - 4, n->bottom};
        clip(w, &c);
        const char *name = r[0] == 0xff ? text(S_NO_PLAYER) : player_name(seat_id(i));
        int dup = 0;
        char *leader = NULL;
        if (r[3] != 0xff) {
            leader = (char *)r + 5;
            for (int j = 0; j < i; j++)
                if (!strcmp((char *)record(j + 1) + 5, leader)) dup++;
        }
        str()[0] = 0;
        strcat(str(), name);
        if (leader) {
            strcat(str(), text(S_COLON));
            strcat(str(), text(S_SPACE));
            strcat(str(), leader);
            if (dup) {
                char d[16];
                itoa10(dup, d);
                strcat(str(), d);
            }
        }
        write_rect(w, str(), &c);
        unclip(w);
        struct ui_rect u;
        game_union_rect(&u.left, &w->ready[i].left, &n->left);
        add_spot(w, i, SPOT_PLAYER, &w->ready[i]);
        if (kind() == 0 || kind() == 1) add_spot(w, i, SPOT_PLAYER, n);
        add_spot(w, i, SPOT_LOCK, &w->lock[i]);
        graphic_win_soft_update_3(&w->win, &u.left);
    }
    if (!host()) {
        base_button_set_name((struct game_button *)&w->launch, game_label(record(mine)[1] ? LABEL_NOT_READY : LABEL_READY));
        UI_VCALL(void(UI_THIS *)(void *), &w->launch, 0xf8);
    }
}

// One line of the settings: "label: value", the arrow and the spot when the host may change it.
struct settings_pen {
    struct game_netsetup *w;
    int x, y;  // the line's start
    int right; // the text rectangle's right
};
static void setting_head(uint32_t s1, int label, uint32_t s2) {
    str()[0] = 0;
    strcat(str(), text(s1));
    strcat(str(), game_label(label));
    strcat(str(), text(S_COLON));
    strcat(str(), text(s2));
    strcat(str(), text(S_SPACE));
}
// A line that may be too long for the panel (wrapped), its arrow and spot only when the host may change it and the setting is not
// the scenario's. Answers the next line's y.
static int setting_line(struct settings_pen *p, int id, int fixed) {
    struct game_netsetup *w = p->w;
    int maxw = p->right - p->x - 10, end, next;
    if (buffer_text_width(&w->buf, str()) > maxw) {
        end = p->right - 10;
        next = buffer_wrap_3(&w->buf, str(), p->x, p->y, maxw);
    } else {
        end = buffer_write_l_3(&w->buf, str(), p->x, p->y, (int)strlen(str()));
        next = buffer_text_line_height(&w->buf) + p->y;
    }
    if (host() && !fixed) draw_sprite(w, ARROW, end + 3, p->y);
    if (host() && !fixed) spot_add(&w->spot, id, SPOT_SETTING, p->x, p->y, end - p->x + 0x1e, next - p->y);
    return next;
}
static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static const char *map_setting(uint32_t addr, int first) {
    if (byte(SETUP_NAME)) return game_label(LABEL_FROM_SCENARIO);
    if (byte(addr) == 0xff) return game_label(LABEL_RANDOM);
    return game_label(first + sbyte(addr));
}

// 0x480900: the game's settings: the session's name as the heading, then the global difficulty, the time controls, the kind of
// game (with the scenario's name), the planet size and the map's ocean, erosion, natives and clouds; in a scenario or saved game,
// how many of its players are missing. The original also builds a string list on the stack that it never uses, and clears the
// word 0x9b3374 while it draws (put back after).
void UI_THIS netsetup_draw_settings(struct game_netsetup *w) {
    int32_t saved = word(STRLIST_HEAD);
    put_word(STRLIST_HEAD, 0);
    spot_kill_type(&w->spot, SPOT_SETTING);
    box(w, &w->settings_frame, FRAME_PANEL);
    box(w, &w->settings_head, FRAME_HEAD);
    str()[0] = 0;
    if (*(char **)at(GAME_TITLE)) strcat(str(), *(char **)at(GAME_TITLE));
    (*game_char_upper)(str());
    set_font(&w->buf, 0xe);
    buffer_set_text_color(&w->buf, 0xe1, -1, 1, 1);
    clip(w, &w->settings_head);
    buffer_write_cent_l_7(&w->buf, str(), &w->settings_head.left, (int)strlen(str()));
    unclip(w);
    box(w, &w->settings, FRAME_FIELD);
    struct ui_rect r = {w->settings.left + 4, w->settings.top + 4, w->settings.right - 4, w->settings.bottom - 4};
    clip(w, &r);
    buffer_set_text_color(&w->buf, 0xdf, -1, 1, 1);
    buffer_set_text_color2(&w->buf, 0xe2, -1, 1, 1);
    *(int32_t *)((uint8_t *)&w->buf + 0x10) = 0x14;
    int x = r.left, y = r.top, end;
    int lh;

    setting_head(0x6868bc, LABEL_DIFFICULTY, 0x6868c0);
    strcat(str(), string_at(LEVEL_NAMES + 4 * (uint32_t)clamp(sbyte(SETUP_LEVEL), 0, 6)));
    end = buffer_write_l_3(&w->buf, str(), x, y, (int)strlen(str()));
    if (host()) draw_sprite(w, ARROW, end + 3, y);
    spot_add(&w->spot, 2, SPOT_SETTING, x, y, end - x + 0x1e, buffer_text_line_height(&w->buf));
    y += buffer_text_line_height(&w->buf);

    setting_head(0x6868c4, LABEL_TIME, 0x6868c8);
    strcat(str(), game_strings_get(game_strings, *(char **)at(TIME_NAMES + 0x20 * (uint32_t)byte(SETUP_TIME))));
    end = buffer_write_l_3(&w->buf, str(), x, y, (int)strlen(str()));
    if (host()) draw_sprite(w, ARROW, end + 3, y);
    spot_add(&w->spot, 3, SPOT_SETTING, x, y, end - x + 0x1e, buffer_text_line_height(&w->buf));
    y += 2 * buffer_text_line_height(&w->buf);

    setting_head(0x6868cc, LABEL_TYPE, 0x6868d0);
    strcat(str(), byte(SETUP_NAME) ? text(SETUP_NAME) : game_label(LABEL_RANDOM_MAP));
    int type_label = kind() == 1 ? LABEL_TYPE_MAP : kind() == 2 ? LABEL_TYPE_SCENARIO : kind() == 3 ? LABEL_TYPE_SAVED : -1;
    if (type_label >= 0) {
        strcat(str(), text(S_SPACE));
        strcat(str(), text(S_OPEN));
        strcat(str(), game_label(type_label));
        strcat(str(), text(S_CLOSE));
    }
    int next = buffer_wrap_3(&w->buf, str(), x, y, w->settings.right - w->settings.left - 0x1e);
    if (host()) draw_sprite(w, ARROW, word(WRAP_X) + 3, next - buffer_text_line_height(&w->buf));
    spot_add(&w->spot, 0, SPOT_SETTING, x, y, w->settings.right - w->settings.left, next - y);
    y = next;

    struct settings_pen p = {w, x, y, r.right};
    setting_head(0x6868d4, LABEL_SIZE, 0x6868d8);
    if (byte(SETUP_NAME)) {
        char n[16];
        itoa10(byte(SETUP_WIDTH), n);
        strcat(str(), n);
        strcat(str(), text(S_SPACE));
        strcat(str(), text(0x6868dc));
        strcat(str(), text(S_SPACE));
        itoa10(byte(SETUP_HEIGHT), n);
        strcat(str(), n);
    } else if (byte(SETUP_SIZE) == 0xff) {
        strcat(str(), game_label(LABEL_RANDOM));
    } else {
        strcat(str(), w->size_name[clamp(sbyte(SETUP_SIZE), 0, 31)]);
    }
    p.y = setting_line(&p, 4, byte(SETUP_NAME));
    static const struct {
        uint32_t s1, s2;
        int label, first;
        uint32_t addr;
    } maps[] = {{0x6868e0, 0x6868e4, LABEL_OCEAN, LABEL_OCEAN_0, SETUP_OCEAN},
                {0x6868e8, 0x6868ec, LABEL_EROSION, LABEL_EROSION_0, SETUP_EROSION},
                {0x6868f0, 0x6868f4, LABEL_NATIVES, LABEL_NATIVES_0, SETUP_NATIVES},
                {0x6868f8, 0x6868fc, LABEL_CLOUDS, LABEL_CLOUDS_0, SETUP_CLOUDS}};
    for (int i = 0; i < 4; i++) {
        setting_head(maps[i].s1, maps[i].label, maps[i].s2);
        strcat(str(), map_setting(maps[i].addr, maps[i].first));
        p.y = setting_line(&p, 5 + i, byte(SETUP_NAME));
    }
    lh = buffer_text_line_height(&w->buf);
    p.y += lh;

    if (kind() == 3 || kind() == 2) {
        int missing = 0;
        for (int i = 0; i < 8; i++) {
            int32_t id = *(int32_t *)(w->list + REC * i + REC_ID);
            if (!id) continue;
            int n = word(PLAYER_COUNT), k = 0;
            while (k < n && *(int32_t *)(record(k + 1) + 0x178) != id) k++;
            if (k == n) missing++;
        }
        buffer_set_text_color(&w->buf, missing ? 0xf9 : 0xf1, -1, 1, 1);
        setting_head(0x686900, LABEL_MISSING, 0x686904);
        char n[16];
        itoa10(missing, n);
        strcat(str(), n);
        int maxw = r.right - x - 10;
        if (buffer_text_width(&w->buf, str()) > maxw) buffer_wrap_3(&w->buf, str(), x, p.y, maxw);
        else {
            buffer_write_l_3(&w->buf, str(), x, p.y, (int)strlen(str()));
            buffer_text_line_height(&w->buf);
        }
    }
    unclip(w);
    graphic_win_soft_update_3(&w->win, &w->settings_frame.left);
    put_word(STRLIST_HEAD, saved);
}

// 0x481ad0 (the vtable's redraw): the whole window when it is shown: its frame, the title, the options, the chat's frames, the
// players, the difficulties, the factions and the settings, then put on the screen.
void UI_THIS netsetup_redraw(struct game_netsetup *w) {
    if (!win_is_visible(&w->win)) return;
    box(w, (const struct ui_rect *)w->buf.full, FRAME_OUTER);
    struct ui_rect t = w->title;
    box(w, &t, FRAME_PANEL);
    t.left += 3, t.top += 3, t.right -= 3, t.bottom -= 3;
    box(w, &t, FRAME_HEAD);
    heading(w, LABEL_TITLE, &t);
    netsetup_draw_options(w);
    box(w, &w->chat_frame, FRAME_PANEL);
    box(w, &w->chat_edit, FRAME_FIELD);
    box(w, &w->chat_list, FRAME_FIELD);
    netsetup_draw_players(w);
    netsetup_draw_levels(w);
    netsetup_draw_factions(w);
    netsetup_draw_settings(w);
    graphic_win_soft_update_2(&w->win);
}

// ---- Packets ----------------------------------------------------------------------------------------------

// The options packet (0x2f02): the six words of the options, to the host (sent after every change the host makes).
static void send_options(void) {
    seat_of(word(MY_ID));  // the original asks, and drops the answer
    uint8_t packet[0x28];
    *(uint16_t *)packet = 0x2f02;
    memcpy(packet + 0x10, at(SETUP_OPTIONS), 0x18);
    send_raw(packet, 0x28, word(HOST_ID), 1);
}

// A seat's record (0x2f04: the seat, 0, the record), to the host.
static void send_record(int seat, const uint8_t *rec) {
    uint8_t packet[0x18c];
    *(uint16_t *)packet = 0x2f04;
    *(int32_t *)(packet + 4) = seat;
    *(int32_t *)(packet + 8) = 0;
    memcpy(packet + 0x10, rec, RECORD_SIZE);
    send_raw(packet, sizeof packet, word(HOST_ID), 1);
}

static int32_t player_addr(int seat) { return word(PLAYER_ADDR + SEAT_STRIDE * (uint32_t)seat); }

// 0x47b020: the faction list (built first if there is none, 0x811e24) sent by the host, to everyone (a negative `to`) or one
// player; the packet's block is allocated and never freed, as in the original.
int UI_CDECL netsetup_send_list(int to) {
    if (word(MY_ID) != word(HOST_ID)) return word(MY_ID);
    if (!word(0x811e24)) ((void(UI_THIS *)(void *, int))(uintptr_t)game_va(0x481fd0))(self(), 0);
    uint8_t *list = *(uint8_t **)at(0x811e24);
    int n = list[1];
    int size = 399 * n + 0x1a4;
    uint8_t *packet = ((uint8_t * (*)(int))(uintptr_t)game_va(0x5d4510))(size);
    *(uint16_t *)packet = 0xf0d;
    *(int32_t *)(packet + 4) = -1;
    *(int32_t *)(packet + 8) = 0;
    memcpy(packet + 0x10, list, (size_t)(399 * n + 0x194));
    return send_raw(packet, size, to < 0 ? 0 : player_addr(to), 1);
}

// 0x47b0f0: the seats' records (a 0xf04 packet), to everyone (from the host only) or one player.
int UI_CDECL netsetup_send_records(int to) {
    if (to == -1 && !host()) return 0;
    uint8_t packet[0xa74];
    *(uint16_t *)packet = to < 0 ? 0x4f04 : 0x1f04;
    *(int32_t *)(packet + 4) = -1;
    *(int32_t *)(packet + 8) = 0;
    memcpy(packet + 0x10, record(1), 0xa64);
    return send_raw(packet, sizeof packet, to < 0 ? 0 : player_addr(to), 1);
}

// 0x47b1d0: a seat's record (from `rec`) sent to the host.
int UI_CDECL netsetup_send_seat(int seat, const uint8_t *rec) {
    if (seat < 1 || !rec) return 0;
    send_record(seat, rec);
    return 0;
}

// 0x47b260 and 0x47b2e0: the options (6 words) and the whole setup (0x168 bytes) sent to everyone (a negative `to`), the host (0)
// or one player.
static int send_block(int kind_lo, uint32_t from, int bytes, int to) {
    uint8_t packet[0x178];
    memcpy(packet + 0x10, at(from), (size_t)bytes);
    *(uint16_t *)packet = (uint16_t)((to < 0 ? 0x4f00 : to ? 0x1f00 : 0x2f00) | kind_lo);
    return send_raw(packet, bytes + 0x10, to < 0 ? 0 : to ? player_addr(to) : word(HOST_ID), 1);
}
int UI_CDECL netsetup_send_options(int unused, int to) { return (void)unused, send_block(2, SETUP_OPTIONS, 0x18, to); }
int UI_CDECL netsetup_send_setup(int unused, int to) { return (void)unused, send_block(3, SETUP_KIND, 0x168, to); }

// ---- Popup menus -------------------------------------------------------------------------------------------

enum { POPMENU_SIZE = 0x62d4, POPMENU_PULLDOWN = 0x537c, POPMENU_DIALOGS = 0x21d0, POPMENU_IDS = 0x5d9c };
enum { VTABLE_POPMENU = 0x66a8a8, VTABLE_POPMENU_BUF = 0x66a8a0, VTABLE_PULLDOWN = 0x66a738, VTABLE_PULLDOWN_BUF = 0x66a730 };
enum { IDLE = 0x483240 };

static void popmenu_open(uint8_t *menu) {
    game_popup_ctor(menu);
    pulldown_ctor((struct game_pulldown *)(menu + POPMENU_PULLDOWN));
    *(uint32_t *)menu = game_va(VTABLE_POPMENU);
    *(uint32_t *)(menu + 0x444) = game_va(VTABLE_POPMENU_BUF);
    *(uint32_t *)(menu + POPMENU_PULLDOWN) = game_va(VTABLE_PULLDOWN);
    *(uint32_t *)(menu + POPMENU_PULLDOWN + 0x444) = game_va(VTABLE_PULLDOWN_BUF);
    game_popmenu_init(menu);
}
static void popmenu_item(uint8_t *menu, char *s, int id) { game_dialogs_item(menu + POPMENU_DIALOGS, s, id); }
// Runs the menu at the mouse, with the window's idle check: the line picked, or a negative number.
static int popmenu_run(struct game_netsetup *w, uint8_t *menu) {
    int32_t x, y;
    win_get_mouse_pos(&w->win, &x, &y);
    win_client_to_screen_2(&w->win, &x, &y);
    return game_popmenu_exec(menu, x, y, (int)game_va(IDLE));
}
static void popmenu_close(uint8_t *menu) {
    pulldown_dtor((struct game_pulldown *)(menu + POPMENU_PULLDOWN));
    game_popup_dtor(menu);
}

// The settings' menus (0x47e010 ... 0x47f5f0): the host picks a value at the mouse, which is written and sent to the other players
// (the window is drawn again only when a packet comes back).
enum { SET_PLAYERS, SET_LEVEL, SET_TIME, SET_SIZE, SET_OCEAN, SET_EROSION, SET_NATIVES, SET_CLOUDS };
static void setting_menu(struct game_netsetup *w, int which) {
    static const int first_label[] = {[SET_OCEAN] = LABEL_OCEAN_0, [SET_EROSION] = LABEL_EROSION_0, [SET_NATIVES] = LABEL_NATIVES_0,
                                      [SET_CLOUDS] = LABEL_CLOUDS_0};
    static const uint32_t target[] = {0x90e8e1, SETUP_LEVEL, SETUP_TIME, SETUP_SIZE, SETUP_OCEAN, SETUP_EROSION, SETUP_NATIVES,
                                      SETUP_CLOUDS};
    uint8_t menu[POPMENU_SIZE] __attribute__((aligned(4)));
    popmenu_open(menu);
    int base = 0;
    switch (which) {
    case SET_PLAYERS:
        base = word(PLAYER_COUNT) > 2 ? word(PLAYER_COUNT) : 2;
        for (int i = base; i < 8; i++) {
            char n[16];
            str()[0] = 0;
            itoa10(i, n);
            strcat(str(), n);
            popmenu_item(menu, str(), i);
        }
        break;
    case SET_LEVEL:
        for (int i = 0; i < 6; i++) popmenu_item(menu, string_at(LEVEL_NAMES + 4 * (uint32_t)i), i);
        break;
    case SET_TIME:
        ((void (*)(void *))(uintptr_t)game_va(0x589330))(menu);
        break;
    case SET_SIZE:
        popmenu_item(menu, game_label(LABEL_RANDOM), 0);
        for (int i = 0; i < word(0x80a6f0); i++) popmenu_item(menu, w->size_name[i], i + 1);
        break;
    default:
        popmenu_item(menu, game_label(LABEL_RANDOM), 0);
        for (int i = 0; i < 3; i++) popmenu_item(menu, game_label(first_label[which] + i), i + 1);
        break;
    }
    int pick = popmenu_run(w, menu);
    if (pick >= 0) {
        int v = pick;
        if (which == SET_PLAYERS) v = netsetup_players_pick(pick, base);
        else if (which >= SET_SIZE) v = pick - 1;
        *(uint8_t *)at(target[which]) = (uint8_t)v;
    }
    send_options();
    popmenu_close(menu);
}
void UI_THIS netsetup_menu_players(struct game_netsetup *w) { setting_menu(w, SET_PLAYERS); }
void UI_THIS netsetup_menu_level(struct game_netsetup *w) { setting_menu(w, SET_LEVEL); }
void UI_THIS netsetup_menu_time(struct game_netsetup *w) { setting_menu(w, SET_TIME); }
void UI_THIS netsetup_menu_size(struct game_netsetup *w) { setting_menu(w, SET_SIZE); }
void UI_THIS netsetup_menu_ocean(struct game_netsetup *w) { setting_menu(w, SET_OCEAN); }
void UI_THIS netsetup_menu_erosion(struct game_netsetup *w) { setting_menu(w, SET_EROSION); }
void UI_THIS netsetup_menu_natives(struct game_netsetup *w) { setting_menu(w, SET_NATIVES); }
void UI_THIS netsetup_menu_clouds(struct game_netsetup *w) { setting_menu(w, SET_CLOUDS); }

typedef int (*x_pop2_fn)(char *file, char *label, int a);
typedef int (*x_pop_fn)(char *label, int a);
typedef int (*x_pop_ask_fn)(char *label, int len, char *buffer, int a, int flags);
static int x_pop2(uint32_t label) { return ((x_pop2_fn)(uintptr_t)game_va(0x5bf330))(*(char **)at(SCRIPT), text(label), 0); }
static int x_pop(uint32_t label) { return ((x_pop_fn)(uintptr_t)game_va(0x5bf310))(text(label), 0); }
static int x_pop_ask(uint32_t label, uint32_t buffer, int flags) {
    return ((x_pop_ask_fn)(uintptr_t)game_va(0x5bfab0))(text(label), 0x50, text(buffer), 0, flags);
}
enum { ANSWER = 0x9bb5e8 };
static int password_sum(void) { return ((int (*)(char *))(uintptr_t)game_va(0x5390c0))(text(ANSWER)); }

// 0x47c970: this machine's seat's password. Outside a scenario or saved game, with `asked` set it answers 1 at once (the faction
// menu's check); otherwise with no faction chosen the seat's password is cleared, and with one the player types a password twice
// (until both agree, or the box is cancelled: 0), which is kept in the record and sent to the host. In a scenario or saved game the
// password must be the one the faction was saved with (a faction saved without one needs none; typing is skipped if the record
// already has the faction's).
int UI_THIS netsetup_password(struct game_netsetup *w, int asked) {
    uint8_t popup[0x56a0 - 0x324] __attribute__((aligned(4)));  // the original builds a Popup it never shows
    game_popup_ctor(popup);
    int seat = my_seat();
    int saved_game = kind() == 2 || kind() == 3;
    uint8_t *rec = record(seat);
    int32_t *rec_id = (int32_t *)(rec + 0x178);
    int result = 1;
    if (!saved_game && asked) goto done;
    int f = (int8_t)rec[3];
    if (f == -1) {
        *rec_id = 0;
        goto done;
    }
    if (saved_game) {
        int32_t id = *(int32_t *)(w->list + REC * f + REC_ID);
        if (!id || id == *rec_id) {
            if (!asked) x_pop2(0x686814);
            goto done;
        }
    }
    int32_t sum;
    for (;;) {
        sum = 0;
        uint32_t label = 0x686838;
        if (saved_game) {
            game_parse_says(0, (char *)w->list + REC * f + REC_LEADER, -1, -1);
            label = 0x686820;
        }
        if (x_pop_ask(label, 0x811e30, 0x800040) == -1) {
            game_popup_dtor(popup);
            return 0;
        }
        if (!byte(ANSWER)) {
            if (!saved_game) break;
        } else {
            sum = password_sum();
            if (!saved_game) {
                x_pop_ask(0x68684c, 0x811e34, 0x800000);
                int again = byte(ANSWER) ? password_sum() : 0;
                if (sum == again) break;
                x_pop(0x68685c);
                continue;
            }
        }
        // a scenario or saved game: the faction's password
        if (*(int32_t *)(w->list + REC * f + REC_ID) != sum) {
            x_pop(0x686870);
            game_popup_dtor(popup);
            return 0;
        }
        *rec_id = sum;
        goto done;
    }
    *rec_id = sum;
    {
        uint8_t copy[RECORD_SIZE];
        memcpy(copy, rec, RECORD_SIZE);
        if (seat >= 1) send_record(seat, copy);
    }
done:
    game_popup_dtor(popup);
    return result;
}

// 0x47bbf0: this machine's seat's own names (a new game only; in a scenario or saved game nothing). A Popup of seven boxes: the
// record's leader name, title, faction's full name and noun, two more of its texts (0xdd, 0xf5), and the leader's sex as a word
// (its first letter matched without case against the female word). OK takes the six answers (0x9bb5e8, 0x100 apart) and the sex
// into a copy of the record; the Popup's second button takes instead the chosen faction's own texts and its sex (with Random
// chosen, the word Random six times and 10); the copy goes to the host. The boxes are given the record's own fields, so they
// change as they are typed.
enum { POPUP_SIZE = 0x537c, POP_EDITS = 0x22c8, POP_BUTTON2 = 0x3100 };  // the Popup: its edit group, its second button's answer
static void pop_edit(uint8_t *p, char *caption, char *value, int len) {
    ((void(UI_THIS *)(void *, char *, char *, int))(uintptr_t)game_va(0x611f80))(p + POP_EDITS, caption, value, len);
}
enum { OWN_ANSWERS = 0x9bb5e8, FACTION_META = 0x946a50, FACTION_META_SIZE = 0x59c, LABEL_MALE = 0x2e2, LABEL_FEMALE = 0x2e3 };
void UI_THIS netsetup_own_names(struct game_netsetup *w) {
    (void)w;
    uint8_t popup[POPUP_SIZE] __attribute__((aligned(4)));
    game_popup_ctor(popup);
    if (kind() == 3 || kind() == 2) {
        game_popup_dtor(popup);
        return;
    }
    int seat = seat_of(word(MY_ID));
    uint8_t *rec = record(seat);
    char sex[0x100];
    strcpy(sex, game_label(rec[0x175] ? LABEL_FEMALE : LABEL_MALE));
    game_popup_start(popup, game_pop_file, text(0x686808), -1, 0, 0x200044, 0);
    static const struct {
        int label, off, len;
    } boxes[6] = {{0xae, 5, 0x17}, {0xaf, 0x1d, 0x27}, {0xb0, 0x45, 0x17}, {0xb1, 0x5d, 0x17}, {0x1e3, 0xdd, 0x17}, {0x1e4, 0xf5, 0x17}};
    for (int i = 0; i < 6; i++) pop_edit(popup, game_label(boxes[i].label), (char *)rec + boxes[i].off, boxes[i].len);
    pop_edit(popup, game_label(0x1e5), sex, 0x17);
    ((int(UI_THIS *)(void *, int, int))(uintptr_t)game_va(0x601b80))(popup, 0x1000, 0x1000);  // the Popup's place: the default
    if (game_base_pop_exec_3(popup, 0, (int)game_va(IDLE)) < 0) {
        game_popup_dtor(popup);
        return;
    }
    uint8_t copy[RECORD_SIZE];
    memcpy(copy, rec, RECORD_SIZE);
    if (*(int32_t *)(popup + POP_BUTTON2) == 1) {
        int f = (int8_t)copy[3];
        if (f != -1) {
            uint8_t *meta = at(FACTION_META + FACTION_META_SIZE * (uint32_t)f);
            static const int from[6] = {0x34, 0x384, 0x2e4, 0x304, 0x4c, 0x64};
            for (int i = 0; i < 6; i++) strcpy((char *)copy + boxes[i].off, (char *)meta + from[i]);
            copy[0x175] = meta[0];
        } else {
            for (int i = 0; i < 6; i++) strcpy((char *)copy + boxes[i].off, game_label(LABEL_RANDOM));
            copy[0x175] = 10;
        }
    } else {
        for (int i = 0; i < 6; i++) strcpy((char *)copy + boxes[i].off, text(OWN_ANSWERS + 0x100 * (uint32_t)i));
        copy[0x175] = ((int (*)(const char *, const char *, int))(uintptr_t)game_va(0x64fdf0))(sex, game_label(LABEL_FEMALE), 1) == 0;
    }
    if (seat >= 1) send_record(seat, copy);
    game_popup_dtor(popup);
}

// 0x47d300: the game type's menu (the host's first setting): a new game on a random map, on a map file, a saved game or a
// scenario. A random map puts the faction list back from its copy, the difficulty and options from the defaults (0x94b350,
// 0x94b470), and sends the options; the others open the file box (0x5ab600 for a map, load_game 0x5aaab0 for the two kinds of
// game: with the box cancelled the menu ends there, leaving the loading word 0x945d78 at 1) and, once a file is read, take the
// faction ids, the size and the file's name, the difficulty and options from what was read and send the options. A saved game
// with fewer humans in it (0x50ba30 over its human bits) than players in the session is refused with a popup (its number in
// slot 0). A saved game or scenario then makes the list its eight factions (those in play, with their texts, their leaders'
// sex and their colour, the pixel at (4, 0x2f3) of `<file>.pcx`, or of the default picture) and gives each seat's record its
// faction's names; a random map or map file after one of those puts the list back from its copy, and then every seat is made
// Random. The list (when it was changed) and, from the host, every record go to everyone, and the set-up and, after a file was
// loaded, a 0x2f0e notice to the host. The packet of records is the original's local whose seats' first bytes it sets and then
// overwrites wholly with the records (those writes change nothing).
enum {
    LOADING = 0x945d78,            // set while a file is being chosen
    DEFAULT_LEVEL = 0x94b350, DEFAULT_RULES = 0x94b470,
    GAME_LEVEL = 0x9a64c4, GAME_HUMANS = 0x9a64e9, GAME_RULES = 0x9a649c, GAME_FLAGS2 = 0x9a681c,
    MAP_WIDTH = 0x949870, MAP_HEIGHT = 0x949874,
    FACTION_IDS = 0x96ea68, FACTION_STRIDE = 0x20cc,  // per faction (0..7), the word at the start of its table
    S_PCX = 0x686890, S_PCX_DEFAULT = 0x686898, S_TOO_FEW = 0x68687c,
    LABEL_MENU_MAP = 0x3f6,  // then 0x3f7 (a saved game), 0x3f8 (a scenario)
    REC_FACTION = 0x192,
};
static int32_t *win_kind(struct game_netsetup *w) { return (int32_t *)((uint8_t *)w + 0x7728); }
static char *win_file(struct game_netsetup *w) { return (char *)w + 0x7624; }
static int list_bytes(const uint8_t *list) { return 399 * list[1] + 0x194; }
static int humans(void) { return ((int (*)(int))(uintptr_t)game_va(0x50ba30))(byte(GAME_HUMANS) & 0xfffe); }
static int pcx_load(struct game_buffer *b, char *name) {
    return ((int(UI_THIS *)(void *, char *, int, int, int))(uintptr_t)game_va(0x5d7de0))(b, name, 0, 10, 0xec);
}
void UI_THIS netsetup_menu_type(struct game_netsetup *w) {
    uint8_t menu[POPMENU_SIZE] __attribute__((aligned(4)));
    popmenu_open(menu);
    struct game_buffer pcx;
    ((void *(UI_THIS *)(void *))(uintptr_t)game_va(0x5d7210))(&pcx);
    int old_kind = *win_kind(w), loaded = 0;
    popmenu_item(menu, game_label(LABEL_RANDOM_MAP), 0);
    for (int i = 0; i < 3; i++) popmenu_item(menu, game_label(LABEL_MENU_MAP + i), i + 1);
    int pick = popmenu_run(w, menu);
    if (pick < 0) goto tail;
    if (pick == 0) {
        memcpy(w->list, w->list_copy, (size_t)list_bytes(w->list_copy));
        *win_kind(w) = 0;
        *(uint8_t *)at(SETUP_LEVEL) = byte(DEFAULT_LEVEL);
        *text(SETUP_NAME) = 0;
        *(uint8_t *)at(SETUP_OPTIONS) = 0xff;
        put_word(SETUP_RULES, word(DEFAULT_RULES));
    } else {
        put_word(LOADING, 1);
        if (pick == 1) {
            if (((int (*)(void))(uintptr_t)game_va(0x5ab600))()) goto close;
        } else {
            if (((int (*)(int, int))(uintptr_t)game_va(0x5aaab0))(pick == 2, 0)) goto close;
            if (pick == 2) {
                int n = humans();
                if (n < word(PLAYER_COUNT)) {
                    ((void (*)(int, int))(uintptr_t)game_va(0x625e30))(0, n);
                    x_pop(S_TOO_FEW);
                    goto close;
                }
            }
            loaded = 1;
        }
        put_word(LOADING, 0);
        if (*win_kind(w)) {
            for (int f = 0; f < 8; f++) *(int32_t *)(w->list + REC * f + REC_ID) = word(FACTION_IDS + FACTION_STRIDE * (uint32_t)f);
            *(uint8_t *)at(SETUP_WIDTH) = (uint8_t)(word(MAP_WIDTH) / 2);
            *(uint8_t *)at(SETUP_HEIGHT) = byte(MAP_HEIGHT);
            *text(SETUP_NAME) = 0;
            char *slash = strrchr(win_file(w), '\\');
            strcat(text(SETUP_NAME), slash ? slash + 1 : win_file(w));
        }
        if (byte(GAME_FLAGS2) & 0x10) put_word(SETUP_FLAGS, word(SETUP_FLAGS) | 0x10);
        else put_word(SETUP_FLAGS, word(SETUP_FLAGS) & ~0x10);
        *(uint8_t *)at(SETUP_LEVEL) = byte(GAME_LEVEL);
        *(uint8_t *)at(SETUP_OPTIONS) = byte(GAME_HUMANS);
        put_word(SETUP_RULES, word(GAME_RULES));
    }
    send_options();
    if (*win_kind(w) != 0 && *win_kind(w) != 1) {
        // a saved game or scenario: the list is its factions
        w->list[1] = 8;
        w->list[0] = (uint8_t)humans();
        w->list[REC_ON] = 0;
        uint8_t *rp = record(1) + 3;
        for (int i = 1; i < 8; i++) {
            uint8_t *e = w->list + REC * i;
            if (!(byte(SETUP_OPTIONS) & (1 << i))) {
                e[REC_ON] = 0;
                continue;
            }
            uint8_t *meta = at(FACTION_META + FACTION_META_SIZE * (uint32_t)i);
            e[REC_ON] = 1;
            *(int32_t *)(e + REC_ID) = word(FACTION_IDS + FACTION_STRIDE * (uint32_t)i);
            strcpy((char *)e + REC_NAME, (char *)meta + 4);
            strcpy((char *)e + 0x22, (char *)meta + 0x34);
            strcpy((char *)e + 0x22, (char *)meta + 0x34);
            strcpy((char *)e + 0x3a, (char *)meta + 0x384);
            strcpy((char *)e + REC_LEADER, (char *)meta + 0x2e4);
            strcpy((char *)e + 0x7a, (char *)meta + 0x304);
            strcpy((char *)e + 0xfa, (char *)meta + 0x4c);
            strcpy((char *)e + 0x112, (char *)meta + 0x64);
            e[REC_FACTION] = meta[0];
            *str() = 0;
            strcat(str(), (char *)e + REC_NAME);
            strcat(str(), text(S_PCX));
            if (pcx_load(&pcx, str())) pcx_load(&pcx, text(S_PCX_DEFAULT));
            e[REC_COLOR] = (uint8_t)((int(UI_THIS *)(void *, int, int))(uintptr_t)game_va(0x5e2210))(&pcx, 4, 0x2f3);
            *(int32_t *)(rp + 0x175) = 0;
            rp[0] = 0xff;
            strcpy((char *)rp + 2, (char *)meta + 0x34);
            strcpy((char *)rp + 0x1a, (char *)meta + 0x384);
            strcpy((char *)rp + 0x42, game_label(LABEL_RANDOM));
            strcpy((char *)rp + 0x5a, (char *)meta + 0x304);
            strcpy((char *)rp + 0xda, (char *)meta + 0x4c);
            strcpy((char *)rp + 0xf2, (char *)meta + 0x64);
            rp[0x172] = meta[0];
            rp += RECORD_SIZE;
        }
        netsetup_send_list(-1);
    } else {
        if (old_kind != 0 && old_kind != 1) {
            memcpy(w->list, w->list_copy, (size_t)list_bytes(w->list_copy));
            netsetup_send_list(-1);
        }
        for (int s = 1; s <= PLAYERS; s++) {
            uint8_t *r = record(s);
            r[3] = 0xff;
            strcpy((char *)r + 5, game_label(LABEL_RANDOM));
            strcpy((char *)r + 0x45, game_label(LABEL_RANDOM));
        }
    }
    netsetup_send_records(-1);
tail:
    put_word(SETUP_KIND, *win_kind(w));
    seat_of(word(MY_ID));
    send_block(3, SETUP_KIND, 0x168, 0);
    if (loaded) {
        uint8_t notice[0x20] = {0};
        *(uint16_t *)notice = 0x2f0e;
        send_raw(notice, sizeof notice, word(HOST_ID), 1);
    }
close:
    ((void(UI_THIS *)(void *))(uintptr_t)game_va(0x5d7410))(&pcx);
    popmenu_close(menu);
}

// 0x47c530: a seat's faction menu: Random and every faction of the list that can be played (in a scenario or saved game, only
// those no seat has taken). The pick passes this machine's password check (0x47c970) with the seat's faction set to it for the
// call, and is then sent to the host in the seat's record; the record itself changes only when the host's answer comes.
void UI_THIS netsetup_menu_faction(struct game_netsetup *w, int seat) {
    uint8_t menu[POPMENU_SIZE] __attribute__((aligned(4)));
    popmenu_open(menu);
    popmenu_item(menu, game_label(LABEL_RANDOM), 0);
    int n = w->list[1];
    for (int i = 0; i < n; i++) {
        uint8_t *e = w->list + REC * i;
        if (!e[REC_ON]) continue;
        if (kind() == 3 || kind() == 2) {
            int count = word(PLAYER_COUNT), j = 0;
            while (j < count && *(int8_t *)(record(j + 1) + 3) != i) j++;
            if (j != count) continue;
        }
        popmenu_item(menu, (char *)e + REC_LEADER, i + 1);
    }
    int pick = popmenu_run(w, menu);
    if (pick >= 0) {
        int choice = (pick < 0x40 ? *(int32_t *)(menu + POPMENU_IDS + 20 * pick) : -1) - 1;
        uint8_t *rec = record(seat);
        int8_t old = (int8_t)rec[3];
        rec[3] = (uint8_t)choice;
        int ok = netsetup_password(w, 1);
        rec[3] = (uint8_t)old;
        if (ok) {
            uint8_t copy[RECORD_SIZE];
            memcpy(copy, rec, RECORD_SIZE);
            copy[3] = (uint8_t)choice;
            if (seat >= 1) send_record(seat, copy);
        }
    }
    popmenu_close(menu);
}

// 0x47cf40: a seat's difficulty menu; the pick is sent to the host in the seat's record.
void UI_THIS netsetup_menu_level_seat(struct game_netsetup *w, int seat) {
    uint8_t menu[POPMENU_SIZE] __attribute__((aligned(4)));
    popmenu_open(menu);
    for (int i = 0; i < 6; i++) popmenu_item(menu, string_at(LEVEL_NAMES + 4 * (uint32_t)i), i);
    int pick = popmenu_run(w, menu);
    uint8_t copy[RECORD_SIZE];
    memcpy(copy, record(seat), RECORD_SIZE);
    if (pick >= 0) copy[2] = (uint8_t)pick;
    if (seat >= 1) send_record(seat, copy);
    popmenu_close(menu);
}

// ---- Events ------------------------------------------------------------------------------------------------

typedef void(UI_THIS *menu_fn)(struct game_netsetup *);

// 0x47b760 (the vtable's left click): the host's settings (a menu each; the game type's is 0x47d300) and options (a bit flipped and
// the options sent, with no redraw), a player's own name (0x47bbf0) and lock (the password), and the faction and difficulty menus of
// this machine's seat or, for the host, of an empty one.
int UI_THIS netsetup_on_click(struct game_netsetup *w, int x, int y) {
    int k = x, id = y;
    spot_check(&w->spot, x, y, &id, &k);
    static const uint32_t settings[] = {0x47d300, 0x47e010, 0x47e340, 0x47e640, 0x47e930, 0x47ec60, 0x47ef90, 0x47f2c0, 0x47f5f0};
    switch (k) {
    case SPOT_SETTING:
        if ((unsigned)id <= 8 && host()) ((menu_fn)(uintptr_t)game_va(settings[id]))(w);
        break;
    case SPOT_OPTION: {
        if (!host()) break;
        int which;
        uint32_t b = netsetup_option_bit(id, &which);
        *(uint32_t *)at(option_word(which)) ^= b;
        send_options();
        break;
    }
    case SPOT_PLAYER:
        if (seat_id(id) == word(MY_ID)) netsetup_own_names(w);
        break;
    case SPOT_FACTION:
    case SPOT_LEVEL:
        if (seat_id(id) == word(MY_ID) || (record(id + 1)[0] == 0xff && word(MY_ID) == word(HOST_ID))) {
            if (k == SPOT_FACTION) ((void(UI_THIS *)(void *, int))(uintptr_t)game_va(0x47c530))(w, id + 1);
            else ((void(UI_THIS *)(void *, int))(uintptr_t)game_va(0x47cf40))(w, id + 1);
        }
        break;
    case SPOT_LOCK:
        if ((kind() == 0 || kind() == 1) && seat_id(id) == word(MY_ID))
            ((int(UI_THIS *)(void *, int))(uintptr_t)game_va(0x47c970))(w, 0);
        break;
    }
    return k;  // the original leaves the spot's kind in eax
}

// 0x47b450 (the vtable's button handler): CANCEL (-2) ends the window with -1. LAUNCH GAME (10, the host): with a player not ready
// the host is asked whether to go on; in a scenario or saved game every faction saved with a player must have that player seated
// (or the host is told so, and a 0x2f0e packet goes out); then every seat is made ready and the records are sent to everyone. A
// client's READY / NOT READY sends its record with the ready flag flipped (the record itself changes when the host answers).
int UI_THIS netsetup_on_button(struct game_netsetup *w, int id) {
    if (id == -2) {
        w->result = -1;
        return -2;
    }
    if (id != 10) return id;
    int seat = my_seat();
    int count = word(PLAYER_COUNT);
    if (host()) {
        uint8_t *rec = record(seat);
        rec[1] = 1;
        int j = 1;
        while (j < count + 1 && record(j)[1]) j++;
        rec[1] = 0;
        if (j != count + 1 && x_pop2(0x6867e4)) return 0;
        if (kind() == 2 || kind() == 3) {
            for (int i = 1; i < 8; i++) {
                int32_t owner = *(int32_t *)(w->list + REC * i + REC_ID);
                if (!owner) continue;
                int s = 1;
                while (s < count + 1 && *(int8_t *)(record(s) + 3) != i) s++;
                if (s == count + 1 || owner != *(int32_t *)(record(s) + 0x178)) {
                    x_pop2(0x6867f0);
                    uint8_t packet[0x20];
                    *(uint16_t *)packet = 0x2f0e;
                    return send_raw(packet, 0x20, word(HOST_ID), 1);
                }
            }
        }
        for (int s = 1; s < count + 1; s++) record(s)[1] = 1;
        if (!host()) return 0;
        uint8_t packet[0xa74];
        *(uint16_t *)packet = 0x4f04;
        *(int32_t *)(packet + 4) = -1;
        *(int32_t *)(packet + 8) = 0;
        memcpy(packet + 0x10, record(1), 0xa64);
        return send_raw(packet, 0xa74, 0, 1);
    }
    uint8_t copy[RECORD_SIZE];
    memcpy(copy, record(seat), RECORD_SIZE);
    copy[1] = copy[1] == 0;
    if (seat >= 1) return send_record(seat, copy), 0;
    return 0;
}

// 0x483310 (the vtable's key handler): Return sends the typed line as chat and empties the line; Escape ends the window and takes
// its parts down; any other key goes to the line.
int UI_THIS netsetup_on_key(struct game_netsetup *w, int key) {
    if (key == 0xd) {
        my_seat();
        ((void (*)(int, int, const char *))(uintptr_t)game_va(0x593190))(0x1e00, 0, (char *)w + 0x42f4);
        edit_set_text((struct game_editbox *)w->edit, NULL);
        return 1;
    }
    if (key != 0x1b) return UI_VCALL(int(UI_THIS *)(void *, int), w->edit, 0x68, key);
    UI_VCALL(void(UI_THIS *)(void *), w, 0xe8);
    if (w->list) {
        game_free(w->list);
        w->list = NULL;
    }
    if (w->list_copy) {
        game_free(w->list_copy);
        w->list_copy = NULL;
    }
    w->f761c = w->f7620 = -1;
    spot_shutdown(&w->spot);
    stringbox_close(w->chat_box);
    edit_close((struct game_editbox *)w->edit);
    game_checkbox_close(w->check);
    UI_VCALL(void(UI_THIS *)(void *), &w->launch, 0x168);
    return 1;
}

// 0x483240: the idle check the window's modal loop and its menus run: it takes the network's packets (drawing the window again
// after any), and once every player is ready (with at least one) marks the window done; it answers 0 to end the loop (done, or the
// leave word 0x9b2068 set).
int UI_CDECL netsetup_idle(void) {
    struct game_netsetup *w = self();
    typedef int(UI_THIS * recv_fn)(void *);
    recv_fn recv = (recv_fn)(uintptr_t)game_va(0x530320);
    if (recv(at(DAEMON))) {
        while (recv(at(DAEMON))) {
        }
        UI_VCALL(void(UI_THIS *)(void *), w, 0x30);
    }
    if (w->result) return 0;
    int count = word(PLAYER_COUNT);
    w->all_ready = 1;
    if (count >= 1) {
        for (int s = 1; s <= count; s++)
            if (!record(s)[1]) w->all_ready = 0;
        if (!w->all_ready) return word(0x9b2068) ? 0 : 1;
    }
    w->result = 1;
    return 0;
}

// 0x483420: a chat line from a player: "NAME: text" (the name in capitals) added to the chat list in the seat's colour.
void UI_THIS netsetup_chat_line(struct game_netsetup *w, const char *line, int seat) {
    char s[0x100];
    s[0] = 0;
    strcat(s, player_name(word(PLAYER_ADDR + SEAT_STRIDE * (uint32_t)seat)));
    (*game_char_upper)(s);
    strcat(s, text(S_COLON));
    strcat(s, text(S_SPACE));
    strcat(s, line);
    stringbox_add(w->chat_box, s, seat, 1);
}

// 0x481da0: a seat's record filled from the faction list's entry (its names and its byte 0x192), or with -1 only its label made
// "Random".
void UI_THIS netsetup_fill_record(struct game_netsetup *w, uint8_t *rec, int f) {
    if (f == -1) {
        rec[0x45] = 0;
        strcat((char *)rec + 0x45, game_label(LABEL_RANDOM));
        return;
    }
    uint8_t *e = w->list + REC * f;
    strcpy((char *)rec + 0x05, (char *)e + 0x22);
    strcpy((char *)rec + 0x1d, (char *)e + 0x3a);
    strcpy((char *)rec + 0x45, (char *)e + 0x62);
    strcpy((char *)rec + 0x5d, (char *)e + 0x7a);
    strcpy((char *)rec + 0xdd, (char *)e + 0xfa);
    strcpy((char *)rec + 0xf5, (char *)e + 0x112);
    rec[0x175] = e[0x192];
}


// ---- Construction, the faction list and the exec ------------------------------------------------------------

enum {
    LEAVE = 0x9b2068,          // the game is being left
    SCRIPT_FILE = 0x691afc,    // char *: the script file the lists are read from
    S_FACTIONS_COUNT = 0x686908, S_FACTIONS_A = 0x686918, S_FACTIONS_B = 0x686924, S_FACTIONS_C = 0x686930,
    S_FAC_PCX = 0x686940, S_PCX_FALLBACK = 0x686948, S_SIZES = 0x686954,
    SIZE_COUNT = 0x80a6f0, LOBBY_FLAG = 0x80a6f4, NET_STAGE = 0x93e8d0,
    WIN_TITLE = 0x811e38, LANGUAGE_WORD = 0x9bc054,
    SETUP_LEVEL_COPY = 0x90dd16, PREF_RULES = 0x94b470, PREF_RULES2 = 0x94b474, PREF_LEVEL = 0x94b350,
    VT_NETSETUP_WIN = 0x66ccec, VT_NETSETUP_BUF = 0x66cce4,
    LABEL_LAUNCH = 0x416, LABEL_CANCEL = 0x66,
};
// A faction's rules as read_faction (0x586090) fills them on the stack: only these offsets are copied.
enum { FAC_BYTES = 0x59c, FAC_FILE = 4, FAC_KEY = 0x1c };

// The constructor (a static initializer): the GraphicWin, the spots, the chat StringBox, the EditBox, the CheckBox and the two
// buttons built, the vtables put in and the lists cleared.
static void *UI_THIS netsetup_ctor(struct game_netsetup *w) {
    graphic_win_ctor(&w->win);
    spot_ctor(&w->spot);
    stringbox_ctor(w->chat_box);
    edit_ctor((struct game_editbox *)w->edit);
    checkbox_ctor(w->check, 1);
    flat_button_ctor(&w->launch);
    flat_button_ctor(&w->cancel);
    w->win.vtable = (void **)(uintptr_t)game_va(VT_NETSETUP_WIN);
    w->buf.vtable = (void **)(uintptr_t)game_va(VT_NETSETUP_BUF);
    w->list = NULL;
    w->list_copy = NULL;
    return w;
}

// The bytes the original allocates for a list of n records (at least 8): 399 n + 0x194.
static size_t list_size(int n) { return (size_t)(399 * (n < 8 ? 8 : n) + 0x194); }

// 0x481fd0: the faction list. With a packet (the host's list, as a client gets it) the list is a copy of the packet's from +0x10,
// unless this machine is the host. Without one it is read: the seven factions of each of the script's two lists, then as many
// custom ones as the count section names (at most 10), each faction's file read for its names and its colour taken from its
// picture, and the list copied. The second list's names go to records 7..13 but its "on" bytes to records 0..6 again, and the
// customs' bytes to 0.., as the original does. A section or a faction file that is missing leaves the rest unread (and no copy).
static void UI_THIS netsetup_faction_list(struct game_netsetup *w, const uint8_t *packet) {
    struct game_buffer pic;
    buffer_ctor(&pic);
    char *script = *(char **)at(SCRIPT_FILE);
    if (packet && word(MY_ID) == word(HOST_ID)) goto done;
    if (w->list) {
        game_free(w->list);
        w->list = NULL;
    }
    if (packet) {
        size_t size = list_size(packet[0x11]);
        w->list = game_mem_get(size);
        memcpy(w->list, packet + 0x10, size);
        goto done;
    }
    int customs = 0;
    if (!game_text_open(script, text(S_FACTIONS_COUNT))) {
        game_text_get();
        if (*game_text_item()) {
            do {
                customs++;
                game_text_get();
            } while (*game_text_item());
            if (customs < 0) customs = 0;
            else if (customs > 10) customs = 10;
        }
    }
    int total = customs + 14;
    size_t size = list_size(total);
    w->list = game_mem_get(size);
    w->list_copy = game_mem_get(size);
    w->list[1] = (uint8_t)total;
    w->list[0] = 7;
    if (game_text_open(script, text(S_FACTIONS_A))) goto done;
    for (int i = 0; i < 7; i++) {
        w->list[REC * i + REC_ON] = 1;
        game_text_get();
        strcpy((char *)w->list + REC * i + REC_NAME, game_text_item());
    }
    if (game_text_open(script, text(S_FACTIONS_B))) goto done;
    for (int i = 0; i < 7; i++) {
        w->list[REC * i + REC_ON] = 1;
        game_text_get();
        strcpy((char *)w->list + REC * (i + 7) + REC_NAME, game_text_item());
    }
    if (game_text_open(script, text(S_FACTIONS_C))) goto done;
    for (int i = 0; i < customs; i++) {
        w->list[REC * i + REC_ON] = 1;
        game_text_get();
        strcpy((char *)w->list + REC * (i + 14) + REC_NAME, game_text_item());
    }
    for (int i = 0; i < total; i++) {
        uint8_t *e = w->list + REC * i;
        char *name = (char *)e + REC_NAME;
        int r = game_text_open(name, name);
        if (r) goto done;
        e[REC_ON] = 1;
        *(int32_t *)(e + REC_ID) = r;
        game_text_get();
        game_text_item();
        game_text_item();
        strncpy((char *)e + 0x22, game_text_item(), 0x18);
        e[0x39] = 0;
        str()[0] = 0;
        strcat(str(), name);
        strcat(str(), text(S_FAC_PCX));
        if (buffer_load_pcx(&pic, str(), NULL, 10, 0xec)) buffer_load_pcx(&pic, text(S_PCX_FALLBACK), NULL, 10, 0xec);
        e[REC_COLOR] = (uint8_t)buffer_get_pixel(&pic, 4, 0x2f3);
        uint8_t fac[FAC_BYTES];
        memset(fac, 0, sizeof fac);
        strcpy((char *)fac + FAC_FILE, name);
        strcpy((char *)fac + FAC_KEY, name);
        ((void (*)(void *, int))(uintptr_t)game_va(0x586090))(fac, 0);
        strcpy((char *)e + 0x22, (char *)fac + 0x34);
        strcpy((char *)e + 0x3a, (char *)fac + 0x384);
        strcpy((char *)e + 0x62, (char *)fac + 0x2e4);
        strcpy((char *)e + 0x7a, (char *)fac + 0x304);
        strcpy((char *)e + 0xfa, (char *)fac + 0x4c);
        strcpy((char *)e + 0x112, (char *)fac + 0x64);
        e[0x192] = fac[0];
    }
    game_text_close();
    memcpy(w->list_copy, w->list, size);
done:
    buffer_dtor(&pic);
}

static void set_rect(struct ui_rect *r, int l, int t, int rt, int b) { r->left = l, r->top = t, r->right = rt, r->bottom = b; }
static void grow(struct ui_rect *r) { r->left -= 3, r->top -= 3, r->right += 3, r->bottom += 3; }

// 0x482490: the window's exec (net_start's, in a network game). Unless the game is being left: the faction list made (a client
// waits for the host's), the host sending the seats' records, the planet sizes' names read, the window made with its layout, the
// chat StringBox and EditBox, LAUNCH GAME (a client's READY) and CANCEL; the host taking the options from the preferences and
// sending them; then the window run modally with the idle check, hidden, and on a launch drawn and the game prepared (0x482d90).
// Its parts are taken down afterwards. Answers the result (1 launched, -1 cancelled), or 0 if the game is being left.
static int UI_THIS netsetup_exec(struct game_netsetup *w) {
    if (word(LEAVE)) return 0;
    netsetup_faction_list(w, NULL);
    ((void(UI_THIS *)(void *))(uintptr_t)game_va(0x632070))(at(DAEMON));
    // The seats' records: built (as the record's constructor makes them) and, by the host, overwritten with the setup's and sent.
    uint8_t packet[0x10 + RECORD_SIZE * 7];
    for (int i = 0; i < 7; i++) {
        uint8_t *r = packet + 0x10 + RECORD_SIZE * i;
        *(int32_t *)(r + 0x178) = 0;
        r[0] = 0xff, r[1] = 0, r[2] = 0, r[3] = 0xff, r[4] = 2;
    }
    if (host()) {
        memset(packet, 0, 0x10);
        *(uint16_t *)packet = 0x4f04;
        *(int32_t *)(packet + 4) = -1;
        *(int32_t *)(packet + 8) = 0;
        memcpy(packet + 0x10, at(RECORDS + RECORD_SIZE), RECORD_SIZE * 7);
        send_raw(packet, sizeof packet, 0, 1);
    }
    while (!w->list) game_do_task();
    put_word(NET_STAGE, 1);
    put_word(LOBBY_FLAG, 0);
    spot_init(&w->spot, 0x55);
    w->result = 0;
    if (!game_text_open(*(char **)at(SCRIPT_FILE), text(S_SIZES))) {
        game_text_get();
        int n = game_text_item_number();
        put_word(SIZE_COUNT, n);
        if (n > MAP_SIZE_NAMES) put_word(SIZE_COUNT, n = MAP_SIZE_NAMES);
        for (int i = 0; i < n; i++) {
            game_text_get();
            w->size_name[i][0] = 0;
            strcat(w->size_name[i], game_text_item());
            char *bar = strchr(w->size_name[i], '|');
            if (bar) *bar = ' ';
        }
        game_text_close();
    }
    graphic_win_init(&w->win, 0, 0, 0x320, 0x258, text(WIN_TITLE), 0x5000000, NULL, NULL, NULL);
    win_center(&w->win);
    *(int32_t *)((uint8_t *)w + 0x16c) = 0x1a;

    // The layout.
    const struct ui_rect *client = (const struct ui_rect *)((uint8_t *)w + 0x474);
    set_rect(&w->title, client->left + 3, client->top + 3, client->right - 3, client->top + 3 + 0x1a);
    set_rect(&w->settings, 7, 0x3a, 0x134, 0x180);
    set_rect(&w->settings_head, 7, 0x24, 0x134, 0x38);
    game_union_rect(&w->settings_frame.left, &w->settings.left, &w->settings_head.left);
    grow(&w->settings_frame);
    set_rect(&w->players_head, 0x13d, 0x24, 0x319, 0x38);
    set_rect(&w->players_frame, 0x13a, 0x21, 0x31c, 0xeb);
    for (int i = 0; i < PLAYERS; i++) {
        int y = 0x3a + 0x16 * i, y2 = 0x4e + 0x16 * i;
        set_rect(&w->ready[i], 0x13d, y, 0x14d, y2);
        set_rect(&w->lock[i], 0x14f, y, 0x15f, y2);
    }
    for (int i = 0; i < PLAYERS; i++) set_rect(&w->name[i], 0x161, 0x3a + 0x16 * i, 0x213, 0x4e + 0x16 * i);
    for (int i = 0; i < PLAYERS; i++) set_rect(&w->faction[i], 0x215, 0x3a + 0x16 * i, 0x2a1, 0x4e + 0x16 * i);
    for (int i = 0; i < PLAYERS; i++) set_rect(&w->level[i], 0x2a3, 0x3a + 0x16 * i, 0x319, 0x4e + 0x16 * i);
    set_rect(&w->launch_rect, 0x13d, 0xd4, 0x229, 0xe8);
    set_rect(&w->cancel_rect, 0x22c, 0xd4, 0x318, 0xe8);
    struct ui_rect t;
    set_rect(&t, 0x22c, 0xd4, 0x318, 0xe8);
    set_rect(&w->chat_list, 0x13d, 0xf1, 0x319, 0x162);
    set_rect(&w->chat_edit, 0x13d, 0x164, 0x319, 0x180);
    game_union_rect(&w->chat_frame.left, &w->chat_list.left, &w->chat_edit.left);
    grow(&w->chat_frame);
    set_rect(&w->options_head, 7, 0x189, 0x319, 0x19d);
    set_rect(&w->options_left, 0x1b, 0x19f, 0x18f, 0x251);
    set_rect(&w->options_right, 0x1a5, 0x19f, 0x319, 0x251);
    game_union_rect(&t.left, &w->options_head.left, &w->options_left.left);
    game_union_rect(&w->options_frame.left, &t.left, &w->options_right.left);
    grow(&w->options_frame);

    // The chat lines and the line typed.
    const struct ui_rect *c = &w->chat_list;
    stringbox_init(w->chat_box, c->left + 3, c->top + 3, c->right - c->left - 6, c->bottom - c->top - 6, &w->win, NULL, (uint32_t)-1);
    *(uint32_t *)(w->chat_box + 0x450) = game_va(0x4832d0);
    buffer_set_text_color((struct game_buffer *)(w->chat_box + 0x444), 0xff, -1, 1, 1);
    *(int32_t *)(w->chat_box + 0xa18) = 0x64;
    UI_VCALL(void(UI_THIS *)(void *, int), w->chat_box, 4, 0);
    const struct ui_rect *e = &w->chat_edit;
    edit_init((struct game_editbox *)w->edit, e->left, e->top, e->right - e->left, e->bottom - e->top, &w->win, 0);
    *(uint32_t *)(w->edit + 0x98) |= 0x1000100;
    *(int32_t *)(w->edit + 0xb1c) = 9;
    *(int32_t *)(w->edit + 0xb30) = 0;
    buffer_set_text_color((struct game_buffer *)(w->edit + 0x444), 0xe1, -1, 1, 1);
    *(int32_t *)(w->edit + 0xb20) = 0x41;
    *(int32_t *)(w->edit + 0xb24) = 0xe1;
    *(int32_t *)(w->edit + 0xb14) = 0x80;
    UI_VCALL(void(UI_THIS *)(void *, int), w->edit, 4, 0);

    // LAUNCH GAME (READY for a client) and CANCEL.
    const struct ui_rect *l = &w->launch_rect;
    base_button_init(&w->launch.base, game_label(host() ? LABEL_LAUNCH : LABEL_READY), 0xa, l->left, l->top, l->right - l->left,
                     l->bottom - l->top, &w->win, 0);
    set_font(&w->launch.base.buf, 0xe);
    UI_VCALL(void(UI_THIS *)(void *), &w->launch, 0xf8);
    button_set_text_color(&w->launch.base, 0x41, -1, 1, 1);
    str()[0] = 0;
    strcat(str(), game_label(LABEL_CANCEL));
    if (word(LANGUAGE_WORD) != 2) (*game_char_upper)(str());
    l = &w->cancel_rect;
    base_button_init(&w->cancel.base, str(), -2, l->left, l->top, l->right - l->left, l->bottom - l->top, &w->win, 0);
    set_font(&w->cancel.base.buf, 0xe);
    UI_VCALL(void(UI_THIS *)(void *), &w->cancel, 0xf8);
    button_set_text_color(&w->cancel.base, 0x41, -1, 1, 1);

    // The host's options, from the preferences, sent to the host's own id.
    if (host()) {
        put_word(SETUP_RULES, word(PREF_RULES));
        *(uint8_t *)at(SETUP_LEVEL) = byte(PREF_LEVEL);
        *(uint8_t *)at(SETUP_LEVEL_COPY) = byte(PREF_LEVEL);
        put_word(SETUP_FLAGS, word(SETUP_FLAGS) | 0x10);
        put_word(SETUP_RULES2, word(PREF_RULES2));
        seat_of(word(MY_ID));
        uint8_t opt[0x28];
        memset(opt, 0, 0x10);
        memcpy(opt + 0x10, at(SETUP_OPTIONS), 0x18);
        *(uint16_t *)opt = 0x2f02;
        send_raw(opt, sizeof opt, word(HOST_ID), 1);
    }
    ((void(UI_THIS *)(void *, int))(uintptr_t)game_va(0x632300))(at(DAEMON), 1);
    UI_VCALL(void(UI_THIS *)(void *, int, void *, int), w, 0xe4, 0, (void *)(uintptr_t)game_va(0x483240), 0);
    UI_VCALL(void(UI_THIS *)(void *), w, 0x8);
    ((void(UI_THIS *)(void *))(uintptr_t)game_va(0x631b30))(at(DAEMON));
    if (w->result > 0) {
        UI_VCALL(void(UI_THIS *)(void *), w, 0x30);
        UI_VCALL(void(UI_THIS *)(void *), w, 0xfc);
        ((void(UI_THIS *)(void *))(uintptr_t)game_va(0x482d90))(w);
    }
    put_word(NET_STAGE, 2);
    if (w->list) {
        game_free(w->list);
        w->list = NULL;
    }
    if (w->list_copy) {
        game_free(w->list_copy);
        w->list_copy = NULL;
    }
    w->f761c = w->f7620 = -1;
    spot_shutdown(&w->spot);
    stringbox_close(w->chat_box);
    edit_close((struct game_editbox *)w->edit);
    game_checkbox_close(w->check);
    UI_VCALL(void(UI_THIS *)(void *), &w->launch, 0x168);
    if (word(LEAVE)) return 0;
    return w->result;
}

// ---- Hooks -------------------------------------------------------------------------------------------------

static const struct hook netsetup_hooks[] = {
    UI_HOOK(0x481ad0, netsetup_redraw, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),
    UI_HOOK(0x47f960, netsetup_draw_options, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x1c, 0x01, 0x00, 0x00),
    UI_HOOK(0x47fed0, netsetup_draw_factions, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x1c),
    UI_HOOK(0x480180, netsetup_draw_levels, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x20),
    UI_HOOK(0x480370, netsetup_draw_players, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x7c),
    UI_HOOK(0x480900, netsetup_draw_settings, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x87, 0x74, 0x65, 0x00),
    UI_HOOK(0x47b380, netsetup_seat_color, 0x55, 0x8b, 0xec, 0x51, 0x53),
    UI_HOOK(0x47e010, netsetup_menu_players, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x47e340, netsetup_menu_level, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x47e640, netsetup_menu_time, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x47e930, netsetup_menu_size, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x47ec60, netsetup_menu_ocean, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x47ef90, netsetup_menu_erosion, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x47f2c0, netsetup_menu_natives, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x47f5f0, netsetup_menu_clouds, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x47d300, netsetup_menu_type, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x47bbf0, netsetup_own_names, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x47c970, netsetup_password, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x47c530, netsetup_menu_faction, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x47cf40, netsetup_menu_level_seat, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x47b760, netsetup_on_click, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x28),
    UI_HOOK(0x47b450, netsetup_on_button, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x9c, 0x0d, 0x00, 0x00),
    UI_HOOK(0x483240, netsetup_idle, 0xb9, 0x90, 0xcd, 0x93, 0x00),
    UI_HOOK(0x481da0, netsetup_fill_record, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c, 0x56),
    UI_HOOK(0x481c50, netsetup_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xdf, 0x74, 0x65, 0x00),  // push; mov; push -1; push handler
    UI_HOOK(0x481fd0, netsetup_faction_list, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xf4, 0x74, 0x65, 0x00),
    UI_HOOK(0x482490, netsetup_exec, 0x55, 0x8b, 0xec, 0x81, 0xec, 0xc0, 0x0a, 0x00, 0x00),  // push; mov; sub
    UI_HOOK(0x47b020, netsetup_send_list, 0x55, 0x8b, 0xec, 0xa1, 0xf0, 0xd4, 0x93, 0x00),
    UI_HOOK(0x47b0f0, netsetup_send_records, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x74, 0x0a, 0x00, 0x00),
    UI_HOOK(0x47b1d0, netsetup_send_seat, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x8c, 0x01, 0x00, 0x00),
    UI_HOOK(0x47b260, netsetup_send_options, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x28),
    UI_HOOK(0x47b2e0, netsetup_send_setup, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x78, 0x01, 0x00, 0x00),
    // The chat list never shows and Escape ends the window through the modal loop, so netsetup.scene reaches these three
    // through `host net_call 1/10/11` and keeps the chat list (`host net_chat_state`), the chat Buffer's text colours and the
    // chat line's text as state.
    UI_HOOK(0x4832d0, netsetup_line_color, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    UI_HOOK(0x483420, netsetup_chat_line, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),
    UI_HOOK(0x483310, netsetup_on_key, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x56),
};
struct hook_module netsetup_module = {"netsetup", netsetup_hooks, UI_HOOK_COUNT(netsetup_hooks), NULL, NULL, -1};
