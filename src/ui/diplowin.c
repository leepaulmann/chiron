// The trade window, the game's DiploWin: the window of a network or play-by-e-mail game in which two human players trade. It is one
// global object (0x73acd8) built by a static initializer and destroyed by an atexit handler. The window stands over the map, above
// the interface: a title bar with the two factions' standing, the two leaders' names and portraits side by side, under each the
// list of what that side offers (techs, energy, a treaty, a vendetta against a third faction) with the side's state (proposed,
// accepted, ...) written over the portrait's foot, and below them two groups of buttons, which add offers, accept, refuse or close.
// In the interface's panels the window draws the chat: a StringBox of the lines said so far and an EditBox to type a line in.
// Outside a network game (a scene opens it by hand) open() makes up a few offers with rand(), as the developers' test did, and
// Decline makes up new ones.
//
// The offers: the window's own copy (count[side], state[side], type[side][8], value[side][8]) has the layout of the records the game
// keeps for each pair of factions in a play-by-e-mail game (0x7388d8, 0x90 bytes to the ordered pair), which open() loads it from and
// stores it back to (mirrored for the other faction's record). Side 0 is the player's, side 1 the other faction's.
//
// Outside the class: the comm code opens the window with diplo_win_open (0x444d90) and calls add_offer, remove_offer, propose and
// chat_line directly; 0x7492cc (the talks' state: 1 while the window is open) and 0x7492d0 (the offers changed) are its globals.
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): the functions in the hook table at the end. Each
// was switched on after a planted wrong value in it changed a snap of tests/scenes/diplowin*.scene. The object keeps the original's
// layout, the toolkit is called directly, and what it draws, in what order, and what it writes are the original's.
//
// Not rebuilt (they stay with the original, and what is hooked calls them by address):
//  - the constructor, the destructors and the static initializer: they run at start-up and exit, where no scene can plant a value;
//  - key_forward (0x442560, the window's key-down slot, which passes keys other than Return and Escape on to the EditBox): the
//    EditBox, the dialog's focus, takes them first, so no key reaches it in a scene, and a plant changed nothing;
//  - the dead functions (0x441040, 0x4411f0, the bare `ret`s 0x4429f0 and 0x442a00), and the interface part's stubs that do
//    nothing (0x443d80..0x443e40): a function that does nothing can have no plant that changes a snap.
//
// Hooked since and checked by uirec.c's sweep against recorders, as are the dead 0x441040 and 0x4411f0 and key_forward
// 0x442560 (written there): iface_item_back (0x443e50, the interface part's slot 0x48, the back of the interface's children while
// the window's mode is on). The chat box and the line typed are children of the interface, but in a scene they never draw (lines
// added to the box show nothing, even with the panels' word 0x7d3930 poked), and a print in the function showed it is never
// called, so no plant can be seen.
//
// Rebuilt and hooked since tests/scenes/diplowin_pbem.scene reaches them, with the play-by-e-mail word 0x93a95c poked (a hotseat
// or e-mail game, which needs no network): open()'s play-by-e-mail branches (the records loaded and stored, the chat's last lines
// kept in the pair's chat record), and through `host dw_call` the functions the comm code calls: propose (0x442740, also reached by
// Accept with both sides accepted), propose_armed (0x4426f0), clear_selections (0x4413b0), clear_side (0x4413c0), reset
// (0x4429c0), the vtable's hide (0x443c50), chat_line (0x4412f0) and the chat replay (0x441100, from open()). The chat box shows
// nothing in a scene (see above), so `host dw_chat_state` puts its lines and the pair's chat record's in a state region.
//
// Rebuilt and hooked since tests/scenes/diplowin_records.scene calls them by hand (open entries diplo_clear_offers,
// diplo_clear_chat, diplo_line_color_3/_5 in scene.c) on a loaded game after pokes fill the words they clear, with the records
// and the chat box's Buffer colour as state: clear_all_offers (0x441250, which a new game's set-up calls; the states left:
// `offers`), clear_hotseat_chat (0x440f80, likewise; each record's +0x18 left: `chats`) and line_color (0x4412a0, the chat
// StringBox's colour callback; the next faction's colours: `chat_color`).
//
// What no scene reaches: on_key_click's Return with a line typed (the EditBox is in the interface's panel, see above; typed keys
// went past the window); on_button_clicked's ids 0 and 1 (no button has them), the network proposal, the maps of a third faction
// and the vendetta list with a faction in it; propose's vendetta and tech offers (the tech's New Tech window, the double cross's
// notices) and its refused lock.
//
// Differences from the original that can't be seen: none known.
// Differences from OpenSMACX/Thinker: they have none of these functions' bodies; the names here are our own.
#include "diplowin.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../engine/bufobj.h"
#include "../engine/buffer.h"
#include "../engine/button.h"
#include "../engine/edit.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/scroll.h"
#include "../engine/sprite.h"
#include "../engine/strlist.h"
#include "../engine/tech.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- Pure parts ------------------------------------------------------------------------------------------

static int rect_empty(const int32_t r[4]) { return r[2] <= r[0] || r[3] <= r[1]; }

void diplowin_union(int32_t out[4], const int32_t a[4], const int32_t b[4]) {
    int32_t r[4];
    if (rect_empty(a)) {
        if (rect_empty(b)) {
            memset(out, 0, 16);
            return;
        }
        memcpy(r, b, 16);
    } else if (rect_empty(b)) {
        memcpy(r, a, 16);
    } else {
        r[0] = a[0] < b[0] ? a[0] : b[0];
        r[1] = a[1] < b[1] ? a[1] : b[1];
        r[2] = a[2] > b[2] ? a[2] : b[2];
        r[3] = a[3] > b[3] ? a[3] : b[3];
    }
    memcpy(out, r, 16);
}

static void set(int32_t r[4], int l, int t, int rr, int b) { r[0] = l, r[1] = t, r[2] = rr, r[3] = b; }
static void grow(int32_t r[4], int n) { r[0] -= n, r[1] -= n, r[2] += n, r[3] += n; }

void diplowin_layout(struct diplowin_layout *l, int screen_w, int screen_h, int top, const int32_t pa[4], const int32_t pb[4],
                     const int32_t pc[4]) {
    memset(l, 0, sizeof *l);
    int h = 0x254 - top;
    l->h = h;
    l->x = (screen_w - 0x320) / 2;
    l->y = screen_h - top - h;

    set(l->main, 0x17, 0, 0x340 - 0x17 - 0x20, h);
    const int32_t *m = l->main;
    set(l->title, m[0] + 7, m[1] + 7, m[2] - 7, m[1] + 7 + 0x14);

    // The two names under the title: two halves of its width (the width plus two, halved), two apart.
    int half = (l->title[2] - l->title[0] + 2) / 2;
    set(l->name[0], l->title[0], l->title[1] + 0x17, half + l->title[0] - 2, l->title[3] + 0x17);
    int step = l->name[0][2] - l->name[0][0] + 2;
    set(l->name[1], l->name[0][0] + step, l->name[0][1], l->name[0][2] + step, l->name[0][3]);

    // The first group of buttons (ids 2, 3, 4): a row at the foot, a seventh of the width in from each side, in three.
    int w = m[2] - m[0], in = w / 7;
    int left = m[0] + in, right = m[2] - in;
    int third = (right - left + 2) / 3;
    int bottom = m[3] - 0x1a, row = bottom - 0x14;
    set(l->button[2], left, row, third + left - 2, bottom);
    for (int i = 3; i <= 4; i++) {
        const int32_t *p = l->button[i - 1];
        int s = p[2] - p[0] + 2;
        set(l->button[i], p[0] + s, row, p[2] + s, bottom);
    }

    // The second group: two rows of four (ids 5 to 8 below, 9 to 12... as the original numbers them: 7, 8, 11, 12 the lower row),
    // a fourth of the width each, the middle gap wider (8) than the others (2).
    int gl = m[0] + 7, gr = m[2] - 7;
    int lower_b = row - 0xa, lower_t = lower_b - 0x14;
    int quarter = (gr - gl - 4) / 4;
    static const int gaps[4] = {0, 2, 8, 2};
    static const int lower_ids[4] = {7, 8, 11, 12}, upper_ids[4] = {5, 6, 9, 10};
    int bl = gl, br = quarter + gl - 2;
    for (int k = 0; k < 4; k++) {
        if (k) {
            int s = br - bl + gaps[k];
            bl += s, br += s;
        }
        set(l->button[lower_ids[k]], bl, lower_t, br, lower_b);
    }
    int upper_b = lower_t - 2, upper_t = upper_b - 0x14;
    bl = gl, br = quarter + gl - 2;
    for (int k = 0; k < 4; k++) {
        if (k) {
            int s = br - bl + gaps[k];
            bl += s, br += s;
        }
        set(l->button[upper_ids[k]], bl, upper_t, br, upper_b);
    }
    int gt_b = upper_t - 2, gt_t = gt_b - 0x14;
    set(l->group_title[0], gl, gt_t, 2 * (quarter + gl - 2) + 2 - gl, gt_b);
    int s = l->group_title[0][2] - l->group_title[0][0] + 8;
    set(l->group_title[1], gl + s, gt_t, l->group_title[0][2] + s, gt_b);

    // Each group's area: its four buttons and its title, with a margin of three.
    for (int g = 0; g < 2; g++) {
        int32_t u[4] = {0, 0, 0, 0};
        const int *ids = g ? (const int[]){9, 10, 11, 12} : (const int[]){5, 6, 7, 8};
        for (int k = 0; k < 4; k++) diplowin_union(u, u, l->button[ids[k]]);
        diplowin_union(l->group[g], u, l->group_title[g]);
        grow(l->group[g], 3);
    }

    // The interface's two panels: a title bar and the area under it.
    const int32_t *panels[2] = {pa, pb};
    for (int i = 0; i < 2; i++) {
        const int32_t *p = panels[i];
        set(l->panel_title[i], p[0] + 7, p[1] + 7, p[2] - 7, p[1] + 7 + 0x14);
        set(l->panel[i], p[0] + 7, p[1] + 7 + 0x14 + 3, p[2] - 7, p[3] - 7);
    }

    // The two offer tables, under the names, down to the groups' areas.
    int tl = m[0] + 7, tr = m[2] - 7;
    int thalf = (tr - tl + 2) / 2;
    set(l->table[0], tl, l->name[0][3] + 3, thalf + tl - 2, l->group[0][1] - 7);
    int ts = l->table[0][2] - l->table[0][0] + 2;
    set(l->table[1], tl + ts, l->table[0][1], l->table[0][2] + ts, l->table[0][3]);

    // The chat, in the interface's third panel: the lines above, the line typed at its foot.
    set(l->chat, pc[0] + 4, pc[1] + 4, pc[2] - 4, pc[3] - 0x1b);
    set(l->edit, pc[0] + 4, l->chat[3] + 3, pc[2] - 4, l->chat[3] + 3 + 0x14);
}

int diplowin_offer_slot(int count, const int32_t type[8], const int32_t value[8], int t, int v, int *at) {
    int treaty = t == DIPLO_TRUCE || t == DIPLO_PACT || t == DIPLO_TREATY;
    for (int j = 0; j < count; j++) {
        if (treaty && (type[j] == DIPLO_TRUCE || type[j] == DIPLO_PACT || type[j] == DIPLO_TREATY)) return j;
        if (t == DIPLO_ENERGY) {
            if (type[j] == DIPLO_ENERGY) {
                if (v > 0) return j;
                *at = j;
                return -2;
            }
        } else if (t == DIPLO_TECH || t == DIPLO_VENDETTA) {
            if (type[j] == t && value[j] == v) return -1;
        }
    }
    return count >= 8 ? -1 : count;
}

int diplowin_state_label(int state, int *look) {
    static const int labels[7] = {0x1cf, 0x1d0, 0x1d1, 0x1e0, 0x25a, 0x257, 0x258};
    static const int looks[7] = {0, 0, 1, 0, 1, 1, 2};
    if (state < 0 || state > 6) {
        *look = 0;
        return -1;
    }
    *look = looks[state];
    return labels[state];
}

int diplowin_treaty_label(int type) {
    switch (type) {
    case DIPLO_PACT: return 0xd3;
    case DIPLO_TREATY: return 0xd4;
    case DIPLO_TRUCE: return 0xd5;
    default: return -1;
    }
}

// ---- The object -------------------------------------------------------------------------------------------

enum { BUTTONS = 13 };

struct game_diplowin {
    struct game_win win;     // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;  // 0x444
    GAME_PAD(0x9cc, 0xa14);
    void **iface_vtable;     // 0xa14: the part the interface calls while its mode is 0xb
    int32_t iface_mode;      // 0xa18
    int32_t count[2];        // 0xa1c: how many offers each side has (side 0 the player's)
    int32_t state[2];        // 0xa24: each side's state: 0 none, 1 accepted, 2 refused, 3 after a proposal, ...
    int32_t type[2][8];      // 0xa2c: the offers' kinds
    int32_t value[2][8];     // 0xa6c: and their values
    GAME_PAD(0xaac, 0xab4);
    int32_t us;              // 0xab4: the player's faction
    int32_t them;            // 0xab8: the faction traded with
    GAME_PAD(0xabc, 0xed0);
    struct game_spot spot;   // 0xed0: the offers' places, the side as their kind
    int32_t rect_main[4];    // 0xedc
    int32_t rect_panels[4][4];       // 0xeec: the interface's two panels, each a title bar and the area under it (set, never read)
    int32_t rect_edit[4];    // 0xf2c
    int32_t rect_chat[4];    // 0xf3c
    int32_t rect_title[4];   // 0xf4c
    int32_t rect_table[2][4];        // 0xf5c
    int32_t rect_name[2][4];         // 0xf7c
    int32_t rect_group_title_a[4];   // 0xf9c
    int32_t rect_group_a[4];         // 0xfac
    int32_t rect_group_title_b[4];   // 0xfbc
    int32_t rect_group_b[4];         // 0xfcc
    int32_t rect_button[BUTTONS][4]; // 0xfdc: by the buttons' ids (0 and 1 unused)
    struct game_flat_button button[BUTTONS];  // 0x10ac: by id; 0 and 1 are never set up
    uint8_t stringbox[0xcf28 - 0xa388];       // 0xa388: the chat's lines (a StringBox)
    uint8_t other[0xda7c - 0xcf28];           // 0xcf28: a GraphicWin-based member the class makes and unmakes and never uses
    struct game_editbox edit;                 // 0xda7c: the line typed
};
GAME_AT(struct game_diplowin, iface_vtable, 0xa14);
GAME_AT(struct game_diplowin, count, 0xa1c);
GAME_AT(struct game_diplowin, state, 0xa24);
GAME_AT(struct game_diplowin, type, 0xa2c);
GAME_AT(struct game_diplowin, value, 0xa6c);
GAME_AT(struct game_diplowin, us, 0xab4);
GAME_AT(struct game_diplowin, them, 0xab8);
GAME_AT(struct game_diplowin, spot, 0xed0);
GAME_AT(struct game_diplowin, rect_main, 0xedc);
GAME_AT(struct game_diplowin, rect_panels, 0xeec);
GAME_AT(struct game_diplowin, rect_edit, 0xf2c);
GAME_AT(struct game_diplowin, rect_chat, 0xf3c);
GAME_AT(struct game_diplowin, rect_title, 0xf4c);
GAME_AT(struct game_diplowin, rect_table, 0xf5c);
GAME_AT(struct game_diplowin, rect_name, 0xf7c);
GAME_AT(struct game_diplowin, rect_group_title_a, 0xf9c);
GAME_AT(struct game_diplowin, rect_group_b, 0xfcc);
GAME_AT(struct game_diplowin, rect_button, 0xfdc);
GAME_AT(struct game_diplowin, button, 0x10ac);
GAME_AT(struct game_diplowin, stringbox, 0xa388);
GAME_AT(struct game_diplowin, edit, 0xda7c);
_Static_assert(sizeof(struct game_diplowin) == 0xe5f0, "layout of the game's DiploWin");

static int32_t *panel_title(struct game_diplowin *dw, int i) { return dw->rect_panels[2 * i]; }
static int32_t *panel_area(struct game_diplowin *dw, int i) { return dw->rect_panels[2 * i + 1]; }

enum { IFACE_PART = 0xa14, IFACE_MODE = 0xb };
// The slots of the window's vtable the class uses (byte offsets), and the EditBox's.
enum { VT_SHOW = 0x4, VT_HIDE = 0x8, VT_REDRAW_FN = 0x30, VT_SET_MODAL = 0xe4, VT_RELEASE_MODAL = 0xe8, VT_REDRAW = 0xf8,
       VT_EDIT_KEY_CLICK = 0x64 };

// The game's data it reads, by address.
enum {
    DIPLOWIN = 0x73acd8,
    IFACE_WIN = 0x7ae820, IFACE_BUF = 0x7aec64,
    IFACE_SLOT = 0x7ae81c,     // the interface's pointer to the part of mode 0xb
    IFACE_TOP = 0x7af59c,
    PANEL_A = 0x7af5a0, PANEL_B = 0x7af5b0, PANEL_C = 0x7af5e0,
    IFACE_SHOWN = 0x7d3930,    // the interface's panels are up
    CONSOLE = 0x9156b0,
    TALK_STATE = 0x7492cc,     // the talks' state: 1 while the window is open, 2 while a proposal is being sent
    CHANGED = 0x7492d0,        // the offers changed
    GIVE_TEXT = 0x7492d4, TAKE_TEXT = 0x7492d8,  // the groups' titles in a language other than English
    RECORDS = 0x7388d8,        // the play-by-e-mail game's offers: 0x90 bytes to each ordered pair of factions
    PAIR_FLAGS = 0x93f698,     // a word to each ordered pair: bit 0, the pair has offers waiting
    CHAT_RECORDS = 0x737cd8,   // 0x30 bytes to each pair (the lower faction first): its chat lines
    MSG_HEAD = 0x747bd8, MSG_CURSOR = 0x747bdc, MSG_COUNT = 0x747be0, MSG_INDEX = 0x747be4,  // the message list
    HUMAN_COUNT_WORD = 0x9a64e4,  // doubled when two humans play
    TALKS_SEEN = 0x93a968,
    COLORS = 0x68fa30, SHADOWS = 0x68fa50,  // the factions' text colours and their shadows (by faction)
    KNOWN_COLOR = 0x68a5c4,     // the colour of a tech the player has already
    PORTRAITS = 0x78eecc,       // the factions' portrait sprites (0x65c bytes a faction)
    MODAL_POLL = 0x539920,      // the callback the modal loop runs
    LINE_COLOR = 0x4412a0,      // the StringBox's colour callback (line_color)
    CHAT_BOX_BUF = 0x7454a4,    // the chat StringBox's Buffer (0x745060 + 0x444)
    DARKEN = 0x6f107c,          // the colour table the state's box is darkened with
};
// The frames (a sprite for each corner and edge) the boxes are drawn with.
enum { FRAME_TEXT = 0x78d528, FRAME_AREA = 0x78d5a0, FRAME_TITLE = 0x78d618, FRAME_BACK = 0x78d690,
       FRAME_BUTTON_A = 0x78d960, FRAME_BUTTON_B = 0x78d988, FRAME_BUTTON_C = 0x78d9b0 };
// The strings it builds text from (the game's addresses).
enum { S_SPACE = 0x682820, S_SEP = 0x682e94, S_OPEN = 0x682e9c, S_CLOSE = 0x682e98, S_GIVE = 0x6839fc, S_TAKE = 0x683a04,
       S_TITLE_MID = 0x683a10, S_TITLE_END = 0x683a14, S_KNOWN_OPEN = 0x6839f4, S_KNOWN_CLOSE = 0x6839f8 };
// The labels (labels.txt entries).
enum { L_NO_OFFERS = 0x1cd, L_OFFERS = 0x1ce, L_TITLE = 0x1d2, L_STANDING = 0x1e2, L_NONE = 0x1e1, L_PACT = 0xd3, L_TREATY = 0xd4,
       L_TRUCE = 0xd5, L_VENDETTA = 0xd6, L_ENERGY = 0x24, L_WAR_ON = 0x260, L_BUTTON_0 = 0x371 };
// The colours of the title's standing.
enum { COLOR_FRIEND = 0xfa, COLOR_ENEMY = 0xf9, COLOR_NEUTRAL = 0xfb, COLOR_GROUP = 0x99, COLOR_TEXT = 0xff, COLOR_BUTTON = 0x41 };

static char *text(uint32_t addr) { return game_at(addr); }
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static void put_word(uint32_t addr, int32_t v) { *(int32_t *)game_at(addr) = v; }
static int32_t *words(uint32_t addr) { return game_at(addr); }
static struct faction_def *def(int f) { return &game_faction_defs[f]; }
static const struct game_box_frame *frame_at(uint32_t addr) { return game_at(addr); }
static struct game_win *iface_win(void) { return game_at(IFACE_WIN); }
static struct game_buffer *iface_buf(void) { return game_at(IFACE_BUF); }
static struct game_sprite *portrait(int f) { return game_at(PORTRAITS + 0x65c * (uint32_t)f); }
static int color_of(int f) { return word(COLORS + 4 * f); }
static int shadow_of(int f) { return word(SHADOWS + 4 * f); }
static struct font *font(int style) { return game_find_font(14, style); }
static void *stringbox(struct game_diplowin *dw) { return dw->stringbox; }
static struct game_win *console_win_part(void) {
    uint8_t *console = game_at(CONSOLE);
    return (struct game_win *)(console + ((int32_t *)*(void **)console)[1]);
}
// The play-by-e-mail game's record of the ordered pair (a, b): count[2], state[2], type[2][8], value[2][8], as the window's.
static int32_t *record(int a, int b) { return words(RECORDS + 0x90 * (uint32_t)(b + 8 * a)); }

static void show(void *w, int arg) { UI_VCALL(void(UI_THIS *)(void *, int), w, VT_SHOW, arg); }
static void hide(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_HIDE); }
static void redraw(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_REDRAW); }
static void release_modal(struct game_diplowin *dw) { UI_VCALL(void(UI_THIS *)(void *), dw, VT_RELEASE_MODAL); }

static void cat(const char *s) { strcat(game_str_buffer, s); }
static void clear(void) { game_str_buffer[0] = 0; }
static void upper(char *s) { (*game_char_upper)(s); }
static void write_cent(struct game_buffer *b, const int32_t *r) { buffer_write_cent_l_7(b, game_str_buffer, r, (int)strlen(game_str_buffer)); }
static void write_left(struct game_buffer *b, int x, int y, int w) { buffer_write_cent_l_5(b, game_str_buffer, x, y, w, (int)strlen(game_str_buffer)); }
static void inset(int32_t r[4], int n) { r[0] += n, r[1] += n, r[2] -= n, r[3] -= n; }
static void box(struct game_buffer *b, const int32_t *r, uint32_t frame) { buffer_box_sprite(b, r, frame_at(frame)); }
// A leader's name as the original puts it in: the parse's gender and plural set before each part.
static void leader_gender(int f) {
    *game_parse_plural = 0;
    *game_parse_gender = def(f)->leader_female;
}
static void cat_title_name(int f, const char *between) {
    leader_gender(f);
    cat(def(f)->leader_title);
    cat(between);
    leader_gender(f);
    cat(def(f)->leader_name);
}

// ---- The offers ---------------------------------------------------------------------------------------------

static void UI_THIS diplowin_remove_offer(struct game_diplowin *dw, int side, int i) {
    if (side == 0) game_message_data(0x1507, dw->them, i, 0, 0, 0);
    if (i >= dw->count[side]) return;
    for (int j = i; j < dw->count[side] - 1; j++) {
        dw->type[side][j] = dw->type[side][j + 1];
        dw->value[side][j] = dw->value[side][j + 1];
    }
    dw->count[side]--;
    put_word(CHANGED, 1);
    dw->state[0] = dw->state[1] = 0;
    redraw(dw);
}

static void UI_THIS diplowin_add_offer(struct game_diplowin *dw, int side, int type, int value) {
    put_word(CHANGED, 1);
    int at = 0;
    int slot = diplowin_offer_slot(dw->count[side], dw->type[side], dw->value[side], type, value, &at);
    if (slot == -2) {
        diplowin_remove_offer(dw, side, at);
        return;
    }
    if (slot < 0) return;
    if (slot == dw->count[side]) dw->count[side]++;
    dw->type[side][slot] = type;
    dw->value[side][slot] = value;
    dw->state[0] = dw->state[1] = 0;
    if (side == 0) game_message_data(0x1506, dw->them, type, value, 0, 0);
    redraw(dw);
}

// ---- Drawing ----------------------------------------------------------------------------------------------

// One side's head: the leader's name in a bar, the frame of its offers, the portrait at the frame's outer top corner and, over the
// portrait's foot, the side's state.
static void draw_side(struct game_diplowin *dw, int side) {
    int f = side ? dw->them : dw->us;
    if (f <= 0) return;
    struct game_buffer *b = &dw->buf;
    buffer_set_font(b, font(1), NULL, NULL, NULL);
    clear();
    cat_title_name(f, text(S_SPACE));
    buffer_set_text_color(b, color_of(f), shadow_of(f), 1, 1);
    int32_t r[4];
    memcpy(r, dw->rect_name[side], 16);
    box(b, r, FRAME_TITLE);
    inset(r, 3);
    upper(game_str_buffer);
    write_cent(b, r);

    memcpy(r, dw->rect_table[side], 16);
    box(b, r, FRAME_TEXT);
    struct game_sprite *s = portrait(f);
    int y = r[1] + 1;
    int x = side ? r[2] - s->full_w - 1 : r[0] + 1;
    sprite_draw_2(s, b, s->key, x, y, 1, 1);
    int32_t st[4] = {x + 4, y + s->full_h - 4 - 0x14, x + s->full_w - 4, y + s->full_h - 4};
    buffer_set_font(b, font(1), NULL, NULL, NULL);
    clear();
    int look;
    int label = diplowin_state_label(dw->state[side], &look);
    if (look == 1) buffer_set_text_color(b, color_of(0), shadow_of(0), 1, 1);
    else if (look == 2) buffer_set_text_color(b, COLOR_NEUTRAL, 0, 1, 1);
    if (label >= 0) cat(game_label(label));
    upper(game_str_buffer);
    buffer_map_colors_2(b, st, game_at(DARKEN));
    inset(st, 3);
    write_cent(b, st);
}

static void UI_THIS diplowin_draw_left(struct game_diplowin *dw) { draw_side(dw, 0); }
static void UI_THIS diplowin_draw_right(struct game_diplowin *dw) { draw_side(dw, 1); }

// The two lists of offers, under the portraits' sides: a heading (no offers, or offers), then a line to each offer, each line a spot
// (the side its kind) that a click can find.
static void UI_THIS diplowin_draw_table(struct game_diplowin *dw) {
    struct font *f0 = font(0);
    int lh = f0->first < 0 ? f0->ascent : f0->height + f0->first;
    struct game_buffer *b = &dw->buf;
    for (int side = 0; side < 2; side++) {
        spot_kill_type(&dw->spot, side);
        buffer_set_font(b, font(0), font(1), font(2), NULL);
        int fac = side ? dw->them : dw->us;
        const int32_t *r = dw->rect_table[side];
        int x = side ? r[0] : r[0] + portrait(dw->us)->full_w + 1;
        int right = side ? r[2] - 1 - portrait(dw->them)->full_w : r[2];
        int y = r[1] + 3;
        x += 3;
        int width = right - 3 - x;
        buffer_set_text_color(b, color_of(fac), shadow_of(fac), 1, 1);
        // The original puts the leader's name together here and throws it away (only the parse's gender is left set).
        clear();
        cat_title_name(fac, text(S_SPACE));
        cat(text(S_SPACE));
        clear();
        cat(game_label(dw->count[side] == 0 ? L_NO_OFFERS : L_OFFERS));
        write_left(b, x, y, width);
        y += lh;
        for (int i = 0; i < dw->count[side]; i++) {
            clear();
            buffer_set_text_color(b, color_of(fac), shadow_of(fac), 1, 1);
            int v = dw->value[side][i];
            switch (dw->type[side][i]) {
            case DIPLO_TECH:
                if (side == 1 && v < 0x59 && has_tech(v, dw->us)) {
                    buffer_set_text_color(b, word(KNOWN_COLOR), 0, 1, 1);
                    cat(text(S_KNOWN_OPEN));
                    game_say_tech(game_str_buffer, v, 1);
                    cat(text(S_KNOWN_CLOSE));
                } else {
                    game_say_tech(game_str_buffer, v, 1);
                }
                break;
            case DIPLO_ENERGY: {
                char tmp[0x60];
                snprintf(tmp, sizeof tmp, "%d", v);  // the original's _itoa(v, tmp, 10)
                cat(tmp);
                cat(text(S_SPACE));
                cat(game_label(L_ENERGY));
                break;
            }
            case DIPLO_PACT:
            case DIPLO_TREATY:
            case DIPLO_TRUCE: cat(game_label(diplowin_treaty_label(dw->type[side][i]))); break;
            case DIPLO_VENDETTA:
                cat(game_label(L_WAR_ON));
                cat(text(S_SPACE));
                *game_parse_gender = def(v)->noun_gender;
                *game_parse_plural = def(v)->noun_plural;
                cat(def(v)->noun);
                break;
            default: break;
            }
            write_left(b, x, y, width);
            spot_add(&dw->spot, i, side, x, y, width, lh);
            y += lh;
        }
    }
}

// The whole window: the interface's two panels cleared, the window's frames, the groups' titles, the title bar with the two factions'
// standing, the chat's boxes in the interface (when its panels are up), the two sides and their offers.
static void UI_THIS diplowin_on_redraw(struct game_diplowin *dw) {
    struct game_buffer *ib = iface_buf(), *b = &dw->buf;
    game_main_interface_restore_back(iface_win(), 1);
    const uint32_t panels[2] = {PANEL_B, PANEL_A};
    for (int i = 0; i < 2; i++) {
        int32_t r[4] = {word(panels[i]) + 4, word(panels[i] + 4) + 4, word(panels[i] + 8) - 4, word(panels[i] + 12) - 4};
        box(ib, r, FRAME_AREA);
    }
    int32_t r[4];
    game_union_rect(r, dw->rect_table[0], dw->rect_table[1]);
    game_union_rect(r, r, dw->rect_title);
    grow(r, 3);
    box(b, r, FRAME_AREA);
    game_union_rect(r, dw->rect_button[2], dw->rect_button[3]);
    game_union_rect(r, r, dw->rect_button[4]);
    grow(r, 3);
    box(b, r, FRAME_AREA);

    int lang = *game_language;
    memcpy(r, dw->rect_group_title_a, 16);
    box(b, r, FRAME_TITLE);
    inset(r, 3);
    buffer_set_font(b, font(1), NULL, NULL, NULL);
    buffer_set_text_color(b, COLOR_GROUP, -1, 1, 1);
    const char *give = lang ? text(GIVE_TEXT) : text(S_GIVE);
    buffer_write_cent_l_7(b, give, r, (int)strlen(give));
    box(b, (const int32_t *)((uint8_t *)dw + 0xfac), FRAME_AREA);
    memcpy(r, dw->rect_group_title_b, 16);
    box(b, r, FRAME_TITLE);
    inset(r, 3);
    const char *take = lang ? text(TAKE_TEXT) : text(S_TAKE);
    buffer_write_cent_l_7(b, take, r, (int)strlen(take));
    box(b, dw->rect_group_b, FRAME_AREA);

    memcpy(r, dw->rect_title, 16);
    box(b, r, FRAME_TITLE);
    inset(r, 3);
    clear();
    cat(game_label(L_TITLE));
    cat(text(S_SPACE));
    cat(text(S_SPACE));
    cat(text(S_OPEN));
    cat(game_label(L_STANDING));
    cat(text(S_SEP));
    cat(text(S_TITLE_MID));
    uint32_t st = game_factions[dw->us].diplo_status[dw->them];
    int color;
    if (st & 1) cat(game_label(L_PACT)), color = COLOR_FRIEND;
    else if (st & 2) cat(game_label(L_TREATY)), color = COLOR_FRIEND;
    else if (st & 4) cat(game_label(L_TRUCE)), color = COLOR_FRIEND;
    else if (st & 0x10) cat(game_label(L_VENDETTA)), color = COLOR_ENEMY;
    else cat(game_label(L_NONE)), color = COLOR_NEUTRAL;
    buffer_set_text_color2(b, color, -1, 1, 1);
    cat(text(S_TITLE_END));
    cat(text(S_CLOSE));
    write_cent(b, r);

    if (word(IFACE_SHOWN)) {
        box(ib, dw->rect_chat, FRAME_TEXT);
        box(ib, dw->rect_edit, FRAME_TEXT);
    }
    diplowin_draw_left(dw);
    diplowin_draw_right(dw);
    diplowin_draw_table(dw);
}

// ---- Input ------------------------------------------------------------------------------------------------

// A click on one of the player's own offers takes it back.
static void UI_THIS diplowin_on_left_click(struct game_diplowin *dw, int x, int y) {
    int id = x, kind = y;
    if (spot_check(&dw->spot, x, y, &id, &kind) >= 0 && kind == 0) {
        diplowin_remove_offer(dw, 0, id);
        redraw(dw);
    }
}

// The keys: Escape closes the window, and so does Return with nothing typed; Return with a line typed sends it to the other player
// and adds it to the chat as "NAME: line"; any other key goes to the EditBox.
static int UI_THIS diplowin_on_key_click(struct game_diplowin *dw, int a, int key) {
    if (key == 0x1b) {
        release_modal(dw);
        return 1;
    }
    if (key != 0xd) {
        UI_VCALL(int(UI_THIS *)(void *, int, int), &dw->edit, VT_EDIT_KEY_CLICK, a, key);
        return 1;
    }
    char *typed = dw->edit.text;
    if (!strlen(typed)) {
        release_modal(dw);
        return 1;
    }
    game_message_chat(0x1e00, dw->them, typed);
    int cur = *game_current_faction;
    char line[0x100];
    line[0] = 0;
    *game_parse_plural = 0;
    *game_parse_gender = def(cur)->leader_female;
    strcat(line, def(cur)->leader_name);
    upper(line);
    strcat(line, text(S_SEP));
    strcat(line, text(S_SPACE));
    strcat(line, typed);
    game_stringbox_add(stringbox(dw), line, cur, 1);
    put_word(CHANGED, 1);
    edit_set_text(&dw->edit, NULL);
    return 1;
}

// The offers a scene's (or a developer's) window opens with outside a network game: a tech or two, or energy, for the other side,
// a treaty or more, and now and then the other side's state accepted or the player's first offer turned into a pact.
static void made_up_offers(struct game_diplowin *dw) {
    if (game_rand() % 2 == 0) {
        diplowin_add_offer(dw, 1, DIPLO_TECH, game_rand() % 0x59);
        if (game_rand() % 3 != 0) diplowin_add_offer(dw, 1, DIPLO_TECH, game_rand() % 0x59);
    } else {
        diplowin_add_offer(dw, 1, DIPLO_ENERGY, (game_rand() % 50 + 1) * 25);
    }
    switch (game_rand() % 4) {
    case 0: diplowin_add_offer(dw, 1, DIPLO_TRUCE, 0);  // fall through
    case 1: diplowin_add_offer(dw, 1, DIPLO_TREATY, 0);  // fall through
    case 2: diplowin_add_offer(dw, 1, DIPLO_PACT, 0); break;
    default: break;
    }
    switch (game_rand() % 3) {
    case 0: dw->state[1] = 1; break;
    case 1: dw->type[0][0] = DIPLO_PACT; break;
    default: break;
    }
}

// ---- The buttons --------------------------------------------------------------------------------------------

// The popup the original keeps on its stack, taken down as its early returns inline it (its last return inlines the whole of the
// popup's destructor; the effect is the same).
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
enum { POP_DIALOGS = 0x21d0 };
enum { S_ASK_ENERGY = 0x683978, S_ASK_TECH = 0x683984, S_THEY_HAVE_OPEN = 0x683990, S_THEY_HAVE_CLOSE = 0x683994, S_NO_PACT = 0x6839a4,
       S_END_PACT = 0x6839b4, S_ASK_ENEMY = 0x6839c4, S_ENEMY_LINE = 0x6839d4, S_NO_ENEMY = 0x6839e4, L_ALL_MAPS = 0x132,
       ALL_MAPS = 9999, MAPS = 0x59 };

static void UI_THIS diplowin_propose(struct game_diplowin *dw);
static void propose(struct game_diplowin *dw) { diplowin_propose(dw); }
static uint32_t standing(int f, int g) { return game_factions[f].diplo_status[g]; }
static int offered(struct game_diplowin *dw, int type, int value) {
    for (int i = 0; i < dw->count[0]; i++)
        if (dw->type[0][i] == type && dw->value[0][i] == value) return 1;
    return 0;
}
// A third faction whose maps the player can offer: one the player has a commlink with (the second byte of the human word holds
// the factions met) and the other side has not.
static int maps_to_offer(struct game_diplowin *dw, int f) {
    if (f == dw->us || f == dw->them) return 0;
    if (!((((uint8_t *)game_human_factions)[1] >> f) & 1)) return 0;
    return (standing(dw->us, f) & 8) && !(standing(dw->them, f) & 8);
}
// The names of a faction's leader and its noun in the parse's slots 0, 1 and 2.
static void say_faction(int f) {
    leader_gender(f);
    game_parse_says(0, def(f)->leader_title, -1, -1);
    leader_gender(f);
    game_parse_says(1, def(f)->leader_name, -1, -1);
    *game_parse_gender = def(f)->noun_gender;
    *game_parse_plural = def(f)->noun_plural;
    game_parse_says(2, def(f)->noun, -1, -1);
}

// The buttons, by id: 2 accept (the player's state 1; when both sides have accepted, the proposal is sent), 3 decline (the state 2;
// outside a network game the other side makes new offers up), 4 and -2 close the window, 5 offers one of the player's techs (or a
// faction's maps, or all of them) from a list, 6 energy (a number asked for, at most the faction's credits), 7 every tech the other
// side lacks and every map, 8 a vendetta against a faction from a list (a notice when there is none), 9, 10 and 11 a truce, a
// treaty and a pact, 12 ends the pact (after a question; a notice when there is none). 0 and 1 (no button has them) take the
// player's offers back and open the console's talks.
static void UI_THIS diplowin_on_button_clicked(struct game_diplowin *dw, int id) {
    uint8_t pop[BASE_POP_SIZE] __attribute__((aligned(4)));
    game_popup_ctor(pop);
    int us = dw->us, them = dw->them;
    switch (id) {
    case 2:
        put_word(CHANGED, 1);
        dw->state[0] = 1;
        redraw(dw);
        game_message_data(0x1509, them, 1, 0, 0, 0);
        if (dw->state[0] == 1 && dw->state[1] == 1) {
            game_message_data(0x150a, dw->them, 0, 0, 0, 0);
            if (*game_pbem) propose(dw);
        }
        break;
    case 3:
        put_word(CHANGED, 1);
        dw->state[0] = 2;
        redraw(dw);
        game_message_data(0x1509, them, 2, 0, 0, 0);
        if (*game_net_multiplayer || *game_pbem) break;
        dw->count[1] = 0;
        made_up_offers(dw);
        redraw(dw);
        break;
    case -2:
    case 4: release_modal(dw); break;
    case 9: diplowin_add_offer(dw, 0, DIPLO_TRUCE, 0); break;
    case 10: diplowin_add_offer(dw, 0, DIPLO_TREATY, 0); break;
    case 11: diplowin_add_offer(dw, 0, DIPLO_PACT, 0); break;
    case 6: {
        int energy = 0;
        for (int i = 0; i < dw->count[0]; i++)
            if (dw->type[0][i] == DIPLO_ENERGY) energy = dw->value[0][i];
        if (game_x_pop_ask_number(text(S_ASK_ENERGY), energy, (int)(intptr_t)game_pop_wait)) {
            popup_end(pop);
            return;
        }
        int v = game_parse_nums[0], credits = game_factions[us].energy_credits;
        if (v > credits) game_parse_nums[0] = v = credits;
        diplowin_add_offer(dw, 0, DIPLO_ENERGY, v);
        break;
    }
    case 5: {
        game_popup_start(pop, game_pop_file, text(S_ASK_TECH), -1, 0, 0x40, 0);
        int n = 0;
        for (int t = 0; t < MAPS; t++) {
            if (!has_tech(t, dw->us) || offered(dw, DIPLO_TECH, t)) continue;
            int lacks = !has_tech(t, dw->them);
            clear();
            if (!lacks) cat(text(S_THEY_HAVE_OPEN));
            game_say_tech(game_str_buffer, t, 1);
            if (!*game_language && !lacks) cat(text(S_THEY_HAVE_CLOSE));
            game_dialogs_item(pop + POP_DIALOGS, game_str_buffer, t);
            n++;
        }
        for (int f = 1; f < 8; f++) {
            if (!maps_to_offer(dw, f) || offered(dw, DIPLO_TECH, f + MAPS)) continue;
            clear();
            game_say_tech(game_str_buffer, f + MAPS, 1);
            game_dialogs_item(pop + POP_DIALOGS, game_str_buffer, f + MAPS);
            n++;
        }
        if (!offered(dw, DIPLO_TECH, ALL_MAPS)) {
            clear();
            cat(game_label(L_ALL_MAPS));
            game_dialogs_item(pop + POP_DIALOGS, game_str_buffer, ALL_MAPS);
            n++;
        }
        if (n == 0) {
            popup_end(pop);
            return;
        }
        int choice = game_base_pop_exec_3(pop, 0, (int)(intptr_t)game_pop_wait);
        if (choice < 0) {
            popup_end(pop);
            return;
        }
        diplowin_add_offer(dw, 0, DIPLO_TECH, choice);
        break;
    }
    case 7:
        for (int t = 0; t < MAPS; t++)
            if (has_tech(t, dw->us) && !offered(dw, DIPLO_TECH, t) && !has_tech(t, dw->them)) diplowin_add_offer(dw, 0, DIPLO_TECH, t);
        for (int f = 1; f < 8; f++)
            if (maps_to_offer(dw, f) && !offered(dw, DIPLO_TECH, f + MAPS)) diplowin_add_offer(dw, 0, DIPLO_TECH, f + MAPS);
        diplowin_add_offer(dw, 0, DIPLO_TECH, ALL_MAPS);
        break;
    case 8: {
        game_popup_start(pop, game_pop_file, text(S_ASK_ENEMY), -1, 0, 0x40, 0);
        int n = 0;
        for (int f = 1; f < 8; f++) {
            if (f == dw->us || f == dw->them) continue;
            if (!(standing(dw->us, f) & 8) && !(standing(dw->them, f) & 8) && !((*game_human_factions >> f) & 1)) continue;
            n++;
            *game_parse_gender = def(f)->leader_female;
            clear();
            *game_parse_plural = 0;
            game_parse_says(0, def(f)->leader_title, -1, -1);
            leader_gender(f);
            game_parse_says(1, def(f)->leader_name, -1, -1);
            *game_parse_gender = def(f)->noun_gender;
            *game_parse_plural = def(f)->noun_plural;
            game_parse_says(2, def(f)->noun, -1, -1);
            game_parse_it(*game_script_file, text(S_ENEMY_LINE));
            game_dialogs_item(pop + POP_DIALOGS, game_str_buffer, f);
        }
        if (n > 0) {
            int choice = game_base_pop_exec_3(pop, 0, (int)(intptr_t)game_pop_wait);
            if (choice >= 0) diplowin_add_offer(dw, 0, DIPLO_VENDETTA, choice);
        } else {
            game_netmsg_pop(game_netmsg, text(S_NO_ENEMY), 0x1388, 0, NULL);
        }
        break;
    }
    case 12:
        say_faction(them);
        if (!(standing(dw->us, dw->them) & 1)) {
            game_x_pop(text(S_NO_PACT), 0);
            break;
        }
        if (game_x_pop(text(S_END_PACT), (int)(intptr_t)game_pop_wait)) {
            if (game_diplo_lock(0x32) == 0) {
                game_pact_end(dw->us, dw->them, 1);
                game_diplo_unlock();
            }
            put_word(CHANGED, 1);
        }
        break;
    case 0:
        dw->count[0] = 0;
        game_message_data(0x1508, dw->them, 0, 0, 0, 0);
        redraw(dw);
        break;
    case 1: game_console_talks_net(game_at(CONSOLE), 0); break;
    default: break;
    }
    popup_end(pop);
}

// ---- The interface's part and showing the window ----------------------------------------------------------------

static void UI_THIS diplowin_on_status(void *iface, int status) {
    struct game_diplowin *dw = (struct game_diplowin *)((uint8_t *)iface - IFACE_PART);
    if (status) {
        UI_VCALL(void(UI_THIS *)(void *), dw, VT_REDRAW_FN);
        for (int i = 0; i < BUTTONS; i++) show(&dw->button[i], 0);
        game_slide_show(dw, 2);
        game_win_show(dw, 3);
        show(stringbox(dw), 0);
        show(&dw->edit, 0);
        time_start_3(&dw->edit.timer);
        redraw(dw);
        graphic_win_soft_update_2(iface_win());
    } else {
        hide(stringbox(dw));
        time_stop(&dw->edit.timer);
        hide(&dw->edit);
        game_slide_hide(dw, 2);
        game_win_hide(dw);
        for (int i = 0; i < BUTTONS; i++) hide(&dw->button[i]);
    }
}

static void UI_THIS diplowin_show(struct game_diplowin *dw, int arg) {
    (void)arg;
    if (!win_is_visible(&dw->win)) game_set_iface_mode((uint8_t *)dw + IFACE_PART);
}

// ---- Opening ----------------------------------------------------------------------------------------------

static void make_buttons(struct game_diplowin *dw) {
    for (int id = 2; id < BUTTONS; id++) {
        struct game_flat_button *btn = &dw->button[id];
        const int32_t *r = dw->rect_button[id];
        game_base_button_init(btn, game_label(L_BUTTON_0 + id), id, r[0], r[1], r[2] - r[0], r[3] - r[1], dw, 0);
        buffer_set_font(&btn->base.buf, font(1), NULL, NULL, NULL);
        redraw(btn);
        button_set_text_color((struct game_button *)btn, COLOR_BUTTON, -1, 1, 1);
        hide(btn);
        uint8_t *raw = (uint8_t *)btn;
        *(uint32_t *)(raw + 0xac8) = game_va(FRAME_BUTTON_A);
        *(uint32_t *)(raw + 0xacc) = game_va(FRAME_BUTTON_B);
        *(uint32_t *)(raw + 0xad0) = game_va(FRAME_BUTTON_C);
    }
}

// The play-by-e-mail game's last three lines of the message list are put in the pair's chat record (the lower faction first).
static void replay_messages(struct game_diplowin *dw) {
    int32_t lo = dw->us, hi = dw->them;
    if (lo > hi) game_swap_ints(&lo, &hi);
    int n = word(MSG_COUNT);
    for (int k = n - 3; k < n; k++) {
        if (k < 0) continue;
        uint8_t *cur;
        uint32_t head = (uint32_t)word(MSG_HEAD);
        if (k <= word(MSG_COUNT) - 1) {
            cur = (uint8_t *)(uintptr_t)head;
            put_word(MSG_CURSOR, (int32_t)head);
            for (int j = k; j > 0; j--) {
                cur = (uint8_t *)(uintptr_t) * (uint32_t *)(cur + 0xc);
                put_word(MSG_CURSOR, (int32_t)(uintptr_t)cur);
            }
            put_word(MSG_INDEX, k);
        } else {
            cur = (uint8_t *)(uintptr_t)(uint32_t)word(MSG_CURSOR);
        }
        int32_t id = 0, owner = 0;
        if (head) {
            id = *(int32_t *)(cur + 4);
            owner = *(int32_t *)((uint8_t *)(uintptr_t) * (uint32_t *)(cur + 8) + 4);
        }
        uint8_t *rec = game_at(CHAT_RECORDS + 0x30 * (uint32_t)(hi + lo * 8));
        *(int32_t *)(rec + 0x1c) = owner;
        *(int32_t *)(rec + 0x20) = 0;
        *(int32_t *)(rec + 0x24) = 0;
        game_string_list_add(rec, id);
    }
}

static void UI_THIS diplowin_open(struct game_diplowin *dw, int us, int them) {
    game_spot_init(&dw->spot, 0x64);
    uint8_t *iface = (uint8_t *)dw + IFACE_PART;
    *(int32_t *)(iface + 4) = IFACE_MODE;
    put_word(IFACE_SLOT, (int32_t)(uintptr_t)iface);
    dw->us = us;
    dw->them = them;

    struct diplowin_layout l;
    diplowin_layout(&l, *game_win_screen_w, *game_win_screen_h, word(IFACE_TOP), words(PANEL_A), words(PANEL_B), words(PANEL_C));
    memcpy(dw->rect_main, l.main, 16);
    for (int i = 0; i < 2; i++) {
        memcpy(panel_title(dw, i), l.panel_title[i], 16);
        memcpy(panel_area(dw, i), l.panel[i], 16);
        memcpy(dw->rect_table[i], l.table[i], 16);
        memcpy(dw->rect_name[i], l.name[i], 16);
    }
    memcpy(dw->rect_edit, l.edit, 16);
    memcpy(dw->rect_chat, l.chat, 16);
    memcpy(dw->rect_title, l.title, 16);
    memcpy(dw->rect_group_title_a, l.group_title[0], 16);
    memcpy((uint8_t *)dw + 0xfac, l.group[0], 16);
    memcpy(dw->rect_group_title_b, l.group_title[1], 16);
    memcpy(dw->rect_group_b, l.group[1], 16);
    for (int id = 2; id < BUTTONS; id++) memcpy(dw->rect_button[id], l.button[id], 16);

    graphic_win_init(&dw->win, l.x, l.y, 0x340, l.h, NULL, 0x5000000, console_win_part(), NULL, NULL);
    *(int32_t *)((uint8_t *)dw + 0x16c) = 0x1a;
    graphic_win_fill(&dw->win, 9);
    box(&dw->buf, dw->rect_main, FRAME_BACK);

    const int32_t *c = dw->rect_chat;
    game_stringbox_init(stringbox(dw), c[0] + 3, c[1] + 3, c[2] - c[0] - 6, c[3] - c[1] - 6, iface_win(), 0, -1);
    *(uint32_t *)(dw->stringbox + 0x450) = game_va(LINE_COLOR);
    buffer_set_text_color((struct game_buffer *)(dw->stringbox + 0x444), COLOR_TEXT, -1, 1, 1);
    *(int32_t *)(dw->stringbox + 0xa18) = 0x64;
    const int32_t *e = dw->rect_edit;
    game_edit_init(&dw->edit, e[0], e[1], e[2] - e[0], e[3] - e[1], iface_win(), 0);
    dw->edit.win.flags |= 0x1000000;
    dw->edit.color = 9;
    dw->edit.border_w = 0;
    buffer_set_text_color(&dw->edit.buf, color_of(us), shadow_of(us), 1, 1);
    dw->edit.sel_text = COLOR_BUTTON;
    dw->edit.sel_back = color_of(dw->us);
    dw->edit.max_len = 0x80;
    make_buttons(dw);
    game_stringbox_clear(stringbox(dw));
    edit_set_text(&dw->edit, NULL);

    if (*game_pbem) {
        game_diplo_clear_line(dw->us, dw->them);
        memcpy(dw->count, record(dw->us, dw->them), 0x90);
    } else {
        dw->count[0] = dw->count[1] = 0;
        dw->state[0] = dw->state[1] = 0;
    }
    put_word(TALK_STATE, 1);
    put_word(CHANGED, 0);
    if (game_bit_count((uint32_t)(*game_human_factions & 0xff)) == 2) put_word(HUMAN_COUNT_WORD, word(HUMAN_COUNT_WORD) * 2);
    if (word(TALKS_SEEN) == 0) put_word(TALKS_SEEN, 1);
    if (!*game_net_multiplayer && !*game_pbem) made_up_offers(dw);

    UI_VCALL(void(UI_THIS *)(void *, int, int, int), dw, VT_SET_MODAL, 0, (int)game_va(MODAL_POLL), (int)(intptr_t)iface_win());

    if (*game_pbem) {
        replay_messages(dw);
        // The offers stored back: the pair's record as the window has it, and the other faction's mirrored.
        int32_t *mine = record(dw->us, dw->them), *theirs = record(dw->them, dw->us);
        for (int s = 0; s < 2; s++) {
            mine[s] = dw->count[s];
            mine[2 + s] = dw->state[s];
            theirs[s] = dw->count[1 - s];
            theirs[2 + s] = dw->state[1 - s];
            for (int i = 0; i < 8; i++) {
                mine[4 + 8 * s + i] = dw->type[s][i];
                mine[0x14 + 8 * s + i] = dw->value[s][i];
                theirs[4 + 8 * s + i] = dw->type[1 - s][i];
                theirs[0x14 + 8 * s + i] = dw->value[1 - s][i];
            }
        }
        if (word(CHANGED) && (dw->state[0] != 0 || dw->count[0] > 0)) words(PAIR_FLAGS)[dw->us + 8 * dw->them] |= 1;
    }
    if (word(TALK_STATE) != 0) {
        put_word(TALK_STATE, 0);
        game_message_data(0x1505, dw->them, 0, 0, 0, 0);
    }
    game_release_iface_mode(iface);
    game_iface_clear_slot(iface);
    graphic_win_close(&dw->win);
}

static void UI_CDECL diplowin_open_cdecl(int us, int them) { diplowin_open(game_at(DIPLOWIN), us, them); }

// ---- The records' helpers a new game calls (setup_game, 0x5b3920) and the chat box's colour callback ----------------------

// The offers of every ordered pair emptied (0x441250): the counts and states (the first 16 bytes of each record) of the pair and
// of its mirror cleared.
static void UI_CDECL diplowin_clear_all_offers(void) {
    for (int a = 0; a < 8; a++)
        for (int b = 0; b < 8; b++) {
            int32_t *r = record(a, b), *m = record(b, a);
            r[0] = r[1] = 0;
            m[0] = m[1] = 0;
            r[2] = r[3] = 0;
            m[2] = m[3] = 0;
        }
}

// An object deleted through its virtual base's scalar deleting destructor (slot 0, with 1), as the original's lists do.
static void delete_virtual(uint8_t *obj) {
    uint8_t *base = obj + ((int32_t *)*(void **)obj)[1];
    ((void(UI_THIS *)(void *, int))(*(void ***)base)[0])(base, 1);
}

// Every pair's chat record emptied (0x440f80). A record is a list: its virtual table, the first node (+8), a cursor (+0xc), the
// count (+0x10) and two words (+0x14, +0x18). For each node, while the index is below the count read again each time: the
// cursor moved to the next node, the node's line handed to the list's slot 1 and deleted, the node's line cleared and the
// node deleted, the next made the first. The words are cleared after (the first node, the count and +0x14 only when there was
// a first node).
static void UI_CDECL diplowin_clear_hotseat_chat(void) {
    for (int k = 0; k < 64; k++) {
        uint8_t *rec = game_at(CHAT_RECORDS + 0x30 * (uint32_t)k);
        uint32_t *w = (uint32_t *)rec;
        if (w[2]) {
            for (int i = 0; i < (int32_t)w[4]; i++) {
                uint8_t *node = (uint8_t *)(uintptr_t)w[2];
                w[3] = *(uint32_t *)(node + 0xc);
                uint8_t *line = (uint8_t *)(uintptr_t) * (uint32_t *)(node + 8);
                ((void(UI_THIS *)(void *, void *))(*(void ***)rec)[1])(rec, line);
                if (line) delete_virtual(line);
                *(uint32_t *)((uint8_t *)(uintptr_t)w[2] + 8) = 0;
                if (w[2]) delete_virtual((uint8_t *)(uintptr_t)w[2]);
                w[2] = w[3];
            }
            w[2] = 0;
            w[5] = 0;
            w[4] = 0;
        }
        w[5] = 0;
        w[6] = 0;
    }
}

// The chat box's colour callback (0x4412a0): the box's Buffer given the speaking faction's text colour and shadow.
static void UI_CDECL diplowin_line_color(int faction) {
    buffer_set_text_color((struct game_buffer *)game_at(CHAT_BOX_BUF), color_of(faction), shadow_of(faction), 1, 1);
}

// ---- What the comm code calls: the proposal carried out, the chat, the offers cleared -------------------------------

// propose (0x442740): both sides have accepted, so every offer is carried out, through the network wrappers (which, outside a
// network game, make the single-player call at once): from the player's side to the other faction and back, a truce, treaty or
// pact (status 4, 2, 1) set from the giver's towards the taker, a tech (or maps) given unless the taker has the tech already, the
// energy offered (no more than the giver's credits, none when either is negative) moved, and a vendetta against a third faction
// (that faction told first, if human and not already at war with the giver: message 0x150f) with the double cross after it. A
// type the original's jump table does not have (above 5, or negative) does nothing. The talks' state is 2 while it runs (an
// earlier proposal still running, a state above 1, or the lock refused leaves at once: the state then stays 2), the lock held
// throughout; after it the states are 3, the offers emptied, message 0x150d sent and the window drawn again. Only the lower
// faction's window proposes, outside a play-by-e-mail game.
static void UI_THIS diplowin_propose(struct game_diplowin *dw) {
    if (dw->us > dw->them && !*game_pbem) return;
    if (word(TALK_STATE) > 1) return;
    put_word(TALK_STATE, 2);
    if (game_diplo_lock(0xc8)) return;
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < dw->count[side]; i++) {
            int giver = side ? dw->them : dw->us, taker = side ? dw->us : dw->them;
            int v = dw->value[side][i];
            switch ((uint32_t)dw->type[side][i]) {
            case DIPLO_TECH:
                if (v < MAPS && has_tech(v, taker)) break;
                game_net_tech(taker, v, giver, 1);
                break;
            case DIPLO_ENERGY: {
                int credits = game_factions[giver].energy_credits;
                if (v < 0 || credits < 0) v = 0;
                else if (v > credits) v = credits;
                game_net_energy(giver, -v, taker, v, 1);
                break;
            }
            case DIPLO_PACT: game_net_treaty_on(giver, taker, 1, 1); break;
            case DIPLO_TREATY: game_net_treaty_on(giver, taker, 2, 1); break;
            case DIPLO_TRUCE: game_net_treaty_on(giver, taker, 4, 1); break;
            case DIPLO_VENDETTA:
                if ((*(uint8_t *)game_human_factions & (uint8_t)(1u << v)) && !(standing(giver, v) & 0x10))
                    game_message_data(0x150f, v, giver, taker, 0, 0);
                game_net_treaty_on(giver, v, 8, 0);
                ((void (*)(int, int, int, int))game_at(0x5397b0))(giver, v, taker, 1);
                break;
            default: break;
            }
        }
    }
    game_diplo_unlock();
    put_word(TALK_STATE, 1);
    dw->state[1] = dw->state[0] = 3;
    dw->count[1] = dw->count[0] = 0;
    game_message_data(0x150d, dw->them, 0, 0, 0, 0);
    redraw(dw);
}

// propose_armed (0x4426f0): when both sides have accepted, the other player is told (message 0x150a) and, in a play-by-e-mail
// game, the proposal is carried out.
static void UI_THIS diplowin_propose_armed(struct game_diplowin *dw) {
    if (dw->state[0] != 1 || dw->state[1] != 1) return;
    game_message_data(0x150a, dw->them, 0, 0, 0, 0);
    if (*game_pbem) diplowin_propose(dw);
}

// clear_selections (0x4413b0): both sides' states back to none.
static void UI_THIS diplowin_clear_selections(struct game_diplowin *dw) { dw->state[0] = dw->state[1] = 0; }

// clear_side (0x4413c0): one side's offers dropped, both states back to none.
static void UI_THIS diplowin_clear_side(struct game_diplowin *dw, int side) {
    dw->count[side] = 0;
    dw->state[0] = dw->state[1] = 0;
}

// reset (0x4429c0): after the other side's proposal went through: both states 3, the offers emptied, the window drawn again.
static void UI_THIS diplowin_reset(struct game_diplowin *dw) {
    dw->state[1] = dw->state[0] = 3;
    dw->count[1] = dw->count[0] = 0;
    redraw(dw);
}

// hide (0x443c50, the vtable's hide): a window that is up lets its modal loop go.
static void UI_THIS diplowin_hide(struct game_diplowin *dw) {
    if (win_is_visible(&dw->win)) release_modal(dw);
}

// chat_line (0x4412f0): a line the other player said, put in the chat as "NAME: line" (the leader's name in capitals, the
// parse's gender and plural set for it as the original does), in the speaker's colour; the offers count as changed.
static void UI_THIS diplowin_chat_line(struct game_diplowin *dw, const char *said, int faction) {
    char line[0x100];
    line[0] = 0;
    *game_parse_plural = 0;
    *game_parse_gender = def(faction)->leader_female;
    strcat(line, def(faction)->leader_name);
    upper(line);
    strcat(line, text(S_SEP));
    strcat(line, text(S_SPACE));
    strcat(line, said);
    game_stringbox_add(stringbox(dw), line, faction, 1);
    put_word(CHANGED, 1);
}

// The chat replay (0x441100, cdecl, from open()'s play-by-e-mail branch): the chat box and the line typed emptied, then the last
// three lines of the pair's chat record (the lower faction first) put in the box, each in its speaker's colour. The record is a
// list (first node +8, cursor +0xc, count +0x10, the cursor's index +0x14); the cursor is walked from the first node to each line
// (while the line is inside the count, read again each time), and with no first node a line is empty, in colour 0.
static void UI_CDECL diplowin_chat_replay(int a, int b) {
    int32_t lo = a, hi = b;
    if (lo > hi) game_swap_ints(&lo, &hi);
    struct game_diplowin *dw = game_at(DIPLOWIN);
    game_stringbox_clear(stringbox(dw));
    edit_set_text(&dw->edit, NULL);
    uint32_t *rec = game_at(CHAT_RECORDS + 0x30 * (uint32_t)(hi + 8 * lo));
    int count = (int32_t)rec[4];
    for (int k = count - 3; k < count; k++) {
        if (k < 0) continue;
        if (k <= (int32_t)rec[4] - 1) {
            rec[3] = rec[2];
            for (int j = k; j > 0; j--) rec[3] = *(uint32_t *)((uint8_t *)(uintptr_t)rec[3] + 0xc);
            rec[5] = (uint32_t)k;
        }
        int color = rec[2] ? *(int32_t *)((uint8_t *)(uintptr_t)rec[3] + 4) : 0;
        const char *line = NULL;
        if (rec[2]) {
            uint8_t *node = (uint8_t *)(uintptr_t)rec[3];
            line = *(const char **)((uint8_t *)(uintptr_t) * (uint32_t *)(node + 8) + 4);
        }
        game_stringbox_add(stringbox(dw), line, color, 1);
    }
}

// iface_item_back (0x443e50, the interface part's slot 0x48): the back of a child of the interface (the chat box, the line typed)
// while the window's mode is on: the child's Buffer unclipped and given look k's colours (the tables at 0x8c6c9c, 8 bytes a look,
// counted downwards), then with look 0 the rectangle filled with colour 0, else framed with look k's frame. 0 with no window or
// rectangle, else 1. No scene reaches it (see the header); uirec.c's sweep checks it against recorders, so its callees
// go by the game's addresses.
static int UI_THIS diplowin_iface_item_back(void *iface, struct game_win *win, int unused, int look, const int32_t *r) {
    (void)iface, (void)unused;
    if (!win || !r) return 0;
    uint8_t *b = (uint8_t *)win + 0x444;
    ((void(UI_THIS *)(void *, const void *))game_at(0x5d8000))(b, b + 0x30);
    int32_t rect[4] = {r[0], r[1], r[2], r[3]};
    ((void(UI_THIS *)(void *, int, int, int, int))game_at(0x5dacb0))(b, word(0x8c6c9c - 8 * (uint32_t)look),
                                                                    word(0x8c6ca0 - 8 * (uint32_t)look), 1, 1);
    if (look == 0) {
        ((void(UI_THIS *)(void *, const int32_t *, int))game_at(0x5d5350))(win, r, 0);
        return 1;
    }
    ((void(UI_THIS *)(void *, int32_t *, void *))game_at(0x5e2dd3))(b, rect, game_at(0x78d960 + 40 * (uint32_t)look));
    return 1;
}

// ---- Hooks -------------------------------------------------------------------------------------------------

static const struct hook diplowin_hooks[] = {
    UI_HOOK(0x443e50, diplowin_iface_item_back, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),  // uirec.c checks it
    UI_HOOK(0x4415c0, diplowin_on_button_clicked, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x4413f0, diplowin_remove_offer, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x0c),
    UI_HOOK(0x441490, diplowin_add_offer, 0x55, 0x8b, 0xec, 0x53, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x442510, diplowin_on_left_click, 0x55, 0x8b, 0xec, 0x8b, 0x55, 0x0c),
    UI_HOOK(0x442590, diplowin_on_key_click, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),
    UI_HOOK(0x442a10, diplowin_draw_left, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),
    UI_HOOK(0x442dc0, diplowin_draw_right, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),
    UI_HOOK(0x443170, diplowin_draw_table, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x78),
    UI_HOOK(0x4436c0, diplowin_on_redraw, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),
    UI_HOOK_CALL(0x443c30, diplowin_show, 0x56, 0x8b, 0xf1, 0xe8, 0x58, 0x42, 0x1b, 0x00),  // push esi; mov esi, ecx; call win_is_visible
    UI_HOOK(0x443c70, diplowin_on_status, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    UI_HOOK(0x443f10, diplowin_open, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x30),
    UI_HOOK(0x444d90, diplowin_open_cdecl, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),
    UI_HOOK(0x441250, diplowin_clear_all_offers, 0x56, 0x57, 0xbf, 0xdc, 0x88, 0x73, 0x00),  // push esi; push edi; mov edi, 0x7388dc
    UI_HOOK(0x440f80, diplowin_clear_hotseat_chat, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),
    UI_HOOK(0x4412a0, diplowin_line_color, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    UI_HOOK(0x442740, diplowin_propose, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),
    UI_HOOK(0x4426f0, diplowin_propose_armed, 0x56, 0x8b, 0xf1, 0xb8, 0x01, 0x00, 0x00, 0x00),  // push esi; mov esi, ecx; mov eax, 1
    UI_HOOK(0x4413b0, diplowin_clear_selections, 0x8d, 0x81, 0x24, 0x0a, 0x00, 0x00),           // lea eax, [ecx+0xa24]
    UI_HOOK(0x4413c0, diplowin_clear_side, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    UI_HOOK(0x4429c0, diplowin_reset, 0xb8, 0x03, 0x00, 0x00, 0x00),                            // mov eax, 3
    UI_HOOK_CALL(0x443c50, diplowin_hide, 0x56, 0x8b, 0xf1, 0xe8, 0x38, 0x42, 0x1b, 0x00),       // push esi; mov esi, ecx; call win_is_visible
    UI_HOOK(0x4412f0, diplowin_chat_line, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),
    UI_HOOK(0x441100, diplowin_chat_replay, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
};

struct hook_module diplowin_module = {"diplowin", diplowin_hooks, UI_HOOK_COUNT(diplowin_hooks), NULL, NULL, -1};
