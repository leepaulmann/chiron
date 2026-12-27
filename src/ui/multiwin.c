// The game's MultiWin: the Commlink panel, which slides up over the map from the main screen's COMMLINK button. It lists the factions
// the player can call (one row each: the number, the leader's name in the faction's colours and the state of the treaty with it),
// the player's votes in the Planetary Council and a button that calls the Council. A click on a row calls that leader; a right
// click on one opens a menu (call, intelligence report, break the pact or withdraw from the treaty, call the Council). In a network
// game the panel also shows the players and their messages, a mute marker per row, and a second button; the Council's window and the
// tutorial put the panel away while they are open (it is hidden and shown with the slide). It is one global object (0x7fd648) built
// by a static initializer; its pictures, fonts and window are set up once when the game starts (desktop_init calls `setup`).
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=multiwin gives the hooked functions
// back. The object keeps the original's layout; the toolkit is called directly, the game's sounds and the main screen's functions
// through game_* pointers.
//
// What stays with the original, and why:
// - Everything a network game does differently: the hooked functions call the original's code (through their trampolines) when the
//   game is a network game (0x93f660 set), since no scene can play one. The network game's clock line (0x478be0), which only the
//   network game's draw calls, is rebuilt and hooked: tests/scenes/multiwin_net.scene pokes the network flag (with the send
//   replaced by a recorder and the Console's timers held) and draws the panel by hand, with and without the timer's tick. So are
//   the two small helpers only that draw calls, 0x47a6f0 (a hit rectangle from a RECT; the panel's hit list as state) and 0x47a720
//   (a centred text: the marks under the clock). The clock line's paths that scene does not walk: a clock run out with warnings
//   on (the state's 0x800 and its sound), the Council's clock run out (the player's vote sent as -3, a network message), and the
//   hold words 0x93f664/0x93f668.
// - The constructor (0x47a590) only builds the members (all overwritten by `setup` before anything is drawn), and the destructor,
//   its scalar form and the thunk from the Buffer part (0x47a430, 0x47a6c0, 0x47a760) run at exit: no snap can see a planted mistake.
// - 0x479900 (a layout helper of the same shape as `setup`'s) has no callers; it is hooked in uirec.c, whose sweep checks it.
//
// The menu's two treaty choices, demand withdrawal (0x53e4c0) and renounce the pact (0x53e5c0), are free functions the game calls
// only from the menu; they are here, in the same module, as the menu's actions (the network game's paths, again, the original's).
//
// The checks are tests/scenes/multiwin.scene and multiwin_treaty.scene (each hooked function changed a snap when planted). Paths
// inside hooked functions that they do not reach: the notice for a faction no longer in the game (only living factions have rows,
// so a click finds one only if the faction dies while the panel is up), the menu's call and Council choices, demand withdrawal's
// refusal and war notices under sunspots (the AI's answer is its own), renouncing a pact with a human faction or under sunspots,
// the lock's give-up popup (network only in practice), and the 800-pixel screen's place.
//
// 0x479970 slides the panel up and shows it (`show` here; game.c's game_overlay_open), 0x479c00, in the vtable's hide slot, slides
// it away and hides it (`hide`; game_overlay_close).
//
// Differences from OpenSMACX/Thinker: neither has these bodies; the names are our own.
#include "multiwin.h"
#include "ui.h"

#include <stdio.h>

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../engine/buffer.h"
#include "../engine/bufdraw.h"
#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/faction.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/screen.h"
#include "../engine/sprite.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- The object -------------------------------------------------------------------------------------------

enum { MULTIWIN_BASE = 0x7fd648 };
enum { ROWS = 7 };

struct game_multiwin {
    struct game_win win;     // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;  // 0x444
    GAME_PAD(0x9cc, 0xa24);
    int32_t shown;            // 0xa24: the panel is up
    GAME_PAD(0xa28, 0xa38);
    struct ui_rect frame;     // 0xa38: the window's rectangle as set up (0, 0, 0x8a wide, the rows' height)
    int32_t fa48, fa4c, fa50;  // 0xa48: cleared by setup
    struct game_buffer back;  // 0xa54: what lay under the panel while it slides away
    struct game_sprite tab[3];   // 0xfdc: the buttons' looks
    struct game_sprite mark[3];  // 0x1060: a network game's mute markers
    struct game_sprite top;      // 0x10e4: the panel's top edge
    struct game_sprite middle;   // 0x1110: a network game's player list
    struct game_sprite row;      // 0x113c: a faction's row
    int32_t hover;               // 0x1168: the faction whose row the mouse is over, or -1
    struct game_sprite row_hover;  // 0x116c: the row under the mouse
    struct game_sprite bottom;     // 0x1198: the bottom edge
    struct game_flat_button council;  // 0x11c4: calls the Council (id 1)
    struct game_flat_button second;   // 0x1d10: a network game's (id 0)
    struct font font_rows;  // 0x285c
    struct font font_big;   // 0x2884
    struct game_spot spot;  // 0x28ac: the rows (kind 1; a network game's markers are kind 0)
};
GAME_AT(struct game_multiwin, shown, 0xa24);
GAME_AT(struct game_multiwin, frame, 0xa38);
GAME_AT(struct game_multiwin, back, 0xa54);
GAME_AT(struct game_multiwin, tab, 0xfdc);
GAME_AT(struct game_multiwin, mark, 0x1060);
GAME_AT(struct game_multiwin, top, 0x10e4);
GAME_AT(struct game_multiwin, middle, 0x1110);
GAME_AT(struct game_multiwin, row, 0x113c);
GAME_AT(struct game_multiwin, hover, 0x1168);
GAME_AT(struct game_multiwin, row_hover, 0x116c);
GAME_AT(struct game_multiwin, bottom, 0x1198);
GAME_AT(struct game_multiwin, council, 0x11c4);
GAME_AT(struct game_multiwin, second, 0x1d10);
GAME_AT(struct game_multiwin, font_rows, 0x285c);
GAME_AT(struct game_multiwin, font_big, 0x2884);
GAME_AT(struct game_multiwin, spot, 0x28ac);
_Static_assert(sizeof(struct game_multiwin) == 0x28b8, "layout of the game's MultiWin");

enum { VT_HIDE = 0x8, VT_REDRAW_SELF = 0x30, VT_REDRAW = 0xf8 };
enum { ID_SECOND = 0, ID_COUNCIL = 1 };
enum { KIND_MARK = 0, KIND_ROW = 1, KIND_OTHER = 2 };

// ---- The game's data and code it uses (by address) ---------------------------------------------------------

enum {
    NET_GAME = 0x93f660,
    NO_SOFT_UPDATE = 0x7fff70,  // set while `show` draws the panel: the draw does not put it on the screen
    PANEL_STATE = 0x7cff04,     // 2 while the panel is up, 0 once it is put away
    WIN_FLAGS = 0x939ed8,       // setup sets its 0x40
    SLIDING = 0x9b7ad8,         // set while the panel slides
    SLIDE_STEP_MS = 0x691af8,   // the least time a step of the slide takes
    PREFS = 0x9a6490,           // 0x400: sounds; 0x8000000: the panel slides
    STATE = 0x9a64c0,           // 0x80: every faction is shown (the scenario editor's view); 0x800: no answer from the menu
    CURRENT_BASE = 0x9a6524,    // a base whose owner's rows are shown without a commlink, or -1
    SCREEN = 0x9b7490,          // the Buffer the windows are drawn into, and its whole rectangle
    SCREEN_RECT = 0x9b74c0,
    SCREEN_W = 0x9b7b1c,
    SCREEN_H = 0x9b7b20,
    CONSOLE = 0x9156b0,         // the main screen (its Win is a virtual base, found through the vbtable at its start)
    INFO_WIN = 0x7ad2a0,
    STATUS_WIN = 0x8c5568,
    INTERFACE = 0x7ae820,       // the main interface, the panel's owner
    WAVE = 0x7fff00,            // the panel's sound
    KEY = 0x696d14,             // byte: the colour the pictures are cut with
    FONT_FACE = 0x691b2c,       // char *
    PICTURE = 0x6867c4,         // "multi.pcx"
    SOUND_FILE = 0x6867d0,
    S_ELIMINATED = 0x686770,    // the notice for a faction no longer in the game (the menu's copy is 0x68677c)
    S_ELIMINATED_MENU = 0x68677c,
    S_NUMBER_DOT = 0x6867e0,    // ". "
    S_SPACE = 0x682820,
    S_COLON = 0x682e94,
    TEXT_COLOR_A = 0x68fa30,    // per faction: the row's two text colours
    TEXT_COLOR_B = 0x68fa50,
    NO_CONTACT_COLOR_A = 0x68a5a4,
    NO_CONTACT_COLOR_B = 0x68a5b0,
    STR_BUFFER = 0x9b86a0,      // the game's scratch string
    HUMANS_BYTE = 0x9a64e8,     // byte: a bit to each human faction
    MENU_CALLBACK = 0x539920,
    S_WITHDRAWAL_COMPLY = 0x68d68c,  // the notices for demand withdrawal's answer under sunspots: 0, 1 and 2
    S_WITHDRAWAL_REFUSE = 0x68d680,
    S_WITHDRAWAL_WAR = 0x68d674,
    S_LOG_LOCK = 0x68d554,      // the network log's lines for the talks' lock and its end
    S_LOG_UNLOCK = 0x68d578,
    S_LOCK_GIVE_UP = 0x68d56c,  // the popup offering to stop waiting for the other players
    S_PACT_RENOUNCED = 0x68d698,
};
// Labels (labels.txt).
enum {
    LABEL_PACT = 0xd3, LABEL_TREATY = 0xd4, LABEL_TRUCE = 0xd5, LABEL_VENDETTA = 0xd6, LABEL_VENDETTA_ALT = 0x287,
    LABEL_VOTES = 0x203, LABEL_NO_CONTACT = 0x274, LABEL_COUNCIL = 0x1fa,
    LABEL_MENU_CALL = 0x27c, LABEL_MENU_INTEL = 0x27d, LABEL_MENU_COUNCIL = 0x27e, LABEL_MENU_BREAK_PACT = 0x388,
    LABEL_MENU_WITHDRAW = 0x389,
};
// The menu's ids.
enum { MENU_CALL = 1, MENU_INTEL = 2, MENU_COUNCIL = 3, MENU_BREAK_PACT = 8, MENU_WITHDRAW = 9, MENU_SEPARATOR = 0x63 };

static void *at(uint32_t addr) { return game_at(addr); }
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static void put_word(uint32_t addr, int32_t v) { *(int32_t *)game_at(addr) = v; }
static char *text(uint32_t addr) { return game_at(addr); }
static int net_game(void) { return word(NET_GAME) != 0; }
static uint8_t key(void) { return *(uint8_t *)game_at(KEY); }
static int view(void) { return *game_current_faction; }
static struct faction_def *def(int f) { return &game_faction_defs[f]; }
static uint32_t diplo(int a, int b) { return game_factions[a].diplo_status[b]; }
static int alive(int f) { return (*game_factions_alive >> f) & 1; }
static int human(int f) { return (*game_human_factions >> f) & 1; }
static char *str(void) { return text(STR_BUFFER); }
static struct game_buffer *screen(void) { return at(SCREEN); }
static int height(struct game_multiwin *m) { return -m->buf.neg_height; }

static struct game_win *console_win(void) {
    uint8_t *c = at(CONSOLE);
    return (struct game_win *)(c + (*(int32_t **)c)[1]);
}
static struct game_buffer *console_buf(void) { return (struct game_buffer *)((uint8_t *)console_win() + 0x444); }

typedef void(UI_THIS *method_fn)(void *);
static void infowin_reset(void) { ((method_fn)(uintptr_t)game_va(0x459280))(at(INFO_WIN)); }
static void communicate(int f) { ((void (*)(int))(uintptr_t)game_va(0x558c60))(f); }
static void console_chat(int f) { ((void(UI_THIS *)(void *, int))(uintptr_t)game_va(0x515770))(at(CONSOLE), f); }
static void multiwin_break_pact(int faction, int other);
static void multiwin_demand_withdrawal(int faction, int other);
static int comm_cut(int faction, int other) { return ((int (*)(int, int))(uintptr_t)game_va(0x5589e0))(faction, other); }
static void wave_set_flag(int v) { ((void(UI_THIS *)(void *, int))(uintptr_t)game_va(0x4c66b0))(at(WAVE), v); }
static void pump(void) { ((int (*)(void))(uintptr_t)game_va(0x5fd2b0))(); }
static void window_init_rect(struct game_multiwin *m, const struct ui_rect *r, int a, uint32_t flags, void *owner, int b, int c) {
    ((void(UI_THIS *)(void *, const struct ui_rect *, int, uint32_t, void *, int, int))(uintptr_t)game_va(0x5d50a0))(m, r, a, flags, owner,
                                                                                                                  b, c);
}

// The originals, kept for a network game.
static void *orig_setup, *orig_show, *orig_hide, *orig_draw, *orig_row, *orig_left_click, *orig_right_click, *orig_break_pact,
    *orig_withdrawal;

// ---- Pure parts --------------------------------------------------------------------------------------------

// The window's height: seven rows, the bottom edge and the top edge.
int multiwin_height(int row_h, int bottom_h, int top_h) { return row_h * ROWS + bottom_h + top_h; }

// Where the panel's window is put: on a screen 800 wide at the right, its bottom at 0x166; otherwise at the right of a centred
// 1024, its bottom 0xff above the screen's.
void multiwin_place(int screen_w, int screen_h, int w, int h, int *x, int *y) {
    if (screen_w == 0x320) {
        *x = 0x320 - w;
        *y = 0x166 - h;
    } else {
        *x = (screen_w + 0x400) / 2 - w;
        *y = screen_h - 0xff - h;
    }
}

// The text of a faction's row: its number in the list, ". " and the leader's name.
void multiwin_row_text(char *out, int number, const char *dot, const char *name) {
    char n[16];
    out[0] = 0;
    snprintf(n, sizeof n, "%d", number);  // the original's _itoa, base 10
    strcat(out, n);
    strcat(out, dot);
    strcat(out, name);
}

// ---- Drawing -----------------------------------------------------------------------------------------------

static void set_gender(int gender, int plural) {
    *game_parse_gender = gender;
    *(int32_t *)((uint8_t *)game_parse_gender + 4) = plural;
}

// A faction's row: its hit rectangle (inside the row, 7 and 3 in from each side), the number and the leader's name at the left in
// the faction's colours, and at the right the state of the treaty (pact, treaty, truce or vendetta; a faction whose rules say so
// shows another word for vendetta, in capitals).
static void UI_THIS multiwin_draw_row(struct game_multiwin *m, int f, int number, const struct ui_rect *r) {
    if (net_game()) {
        ((void(UI_THIS *)(void *, int, int, const struct ui_rect *))orig_row)(m, f, number, r);
        return;
    }
    buffer_set_font(&m->buf, &m->font_rows, NULL, NULL, NULL);
    struct ui_rect t = {r->left + 7 + 3, r->top, r->right - 7 - 3, r->bottom};
    spot_add(&m->spot, f, KIND_ROW, t.left, t.top, t.right - t.left, t.bottom - t.top);
    buffer_set_text_color(&m->buf, word(TEXT_COLOR_A + 4 * f), word(TEXT_COLOR_B + 4 * f), 1, 1);
    set_gender(def(f)->leader_female, 0);
    multiwin_row_text(str(), number, text(S_NUMBER_DOT), def(f)->leader_name);
    buffer_write_l_4(&m->buf, str(), &t.left, (int)strlen(str()));
    str()[0] = 0;
    uint32_t st = diplo(view(), f);
    if (st & TREATY_PACT) strcat(str(), game_label(LABEL_PACT));
    else if (st & TREATY_TREATY) strcat(str(), game_label(LABEL_TREATY));
    else if (st & 4) strcat(str(), game_label(LABEL_TRUCE));
    else if (st & TREATY_VENDETTA) {
        if (def(f)->rule_flags & 0x100) {
            strcat(str(), game_label(LABEL_VENDETTA_ALT));
            (*game_char_upper)(str());
        } else strcat(str(), game_label(LABEL_VENDETTA));
    }
    if (strlen(str())) buffer_write_right_l_6(&m->buf, str(), &t.left, (int)strlen(str()));
}

// Whether a faction has a row: another living faction the player has a commlink with (or every one in the scenario editor's view, or
// the owner of the current base), or a human the player can be put in contact with.
static int listed(int f) {
    int v = view();
    if (f == v || !alive(f)) return 0;
    if (*game_state & 0x80) return 1;
    if (diplo(v, f) & TREATY_COMMLINK) return 1;
    int b = word(CURRENT_BASE);
    if (b >= 0 && game_bases[b].faction == v) return 1;
    if (!human(f)) return 0;
    return game_auto_contact() != 0;
}

// The panel: the old hit rectangles dropped, the window filled, the top edge, a row for each faction listed (the one under the mouse
// in its own look) and empty rows to seven, the player's Council votes in an eighth (unless the faction's rules hide them), and the
// bottom edge; with no faction listed the first row says so. Put on the screen unless `show` is drawing it.
static void UI_THIS multiwin_draw(struct game_multiwin *m, int flag) {
    if (net_game()) {
        ((void(UI_THIS *)(void *, int))orig_draw)(m, flag);
        return;
    }
    spot_kill_type(&m->spot, KIND_OTHER);
    spot_kill_type(&m->spot, KIND_MARK);
    spot_kill_type(&m->spot, KIND_ROW);
    graphic_win_fill(&m->win, 9);
    sprite_draw_3(&m->top, &m->buf, m->top.key, 0, 0);
    int y = m->top.full_h, w = m->buf.width;
    int rows_top = y, first_bottom = y + m->row.full_h;
    int count = 0, drew = 0;
    for (int f = 1; f < 8; f++) {
        if (!listed(f)) continue;
        count++;
        drew = 1;
        struct game_sprite *s = (m->hover > 0 && m->hover == f) ? &m->row_hover : &m->row;
        sprite_draw_3(s, &m->buf, s->key, 0, y);
        struct ui_rect r = {0, y, w, y + m->row.full_h};
        multiwin_draw_row(m, f, count, &r);
        y += m->row.full_h;
    }
    for (int i = count; i < ROWS; i++) {
        sprite_draw_3(&m->row, &m->buf, m->row.key, 0, y);
        y += m->row.full_h;
    }
    buffer_set_font(&m->buf, &m->font_rows, NULL, NULL, NULL);
    y += m->tab[0].full_h - m->row.full_h;
    sprite_draw_3(&m->row, &m->buf, m->row.key, 0, y);
    char *s = str();
    s[0] = 0;
    strcat(s, game_label(LABEL_VOTES));
    strcat(s, text(S_COLON));
    strcat(s, text(S_SPACE));
    char n[16];
    snprintf(n, sizeof n, "%d", game_council_votes(view()));
    strcat(s, n);
    buffer_set_text_color(&m->buf, 0xff, -1, 1, 1);
    if (!(def(view())->rule_flags & 0x80)) {
        buffer_write_cent_l_5(&m->buf, s, 0, y + 0xa, 0x8a, (int)strlen(s));
        y += m->row.full_h;
    }
    sprite_draw_3(&m->bottom, &m->buf, m->bottom.key, 0, y);
    if (!drew) {
        s[0] = 0;
        strcat(s, game_label(LABEL_NO_CONTACT));
        buffer_set_text_color(&m->buf, word(NO_CONTACT_COLOR_A), word(NO_CONTACT_COLOR_B), 1, 1);
        struct ui_rect r = {0, rows_top, w, first_bottom};
        buffer_set_font(&m->buf, game_find_font(0xc, 1), NULL, NULL, NULL);
        buffer_write_cent_l_7(&m->buf, s, &r.left, (int)strlen(s));
    }
    if (!word(NO_SOFT_UPDATE)) graphic_win_soft_update_2(&m->win);
}

static void UI_THIS multiwin_on_redraw(struct game_multiwin *m) {
    multiwin_draw(m, 0);
}

// ---- The slide ---------------------------------------------------------------------------------------------

static void wait_step(uint32_t t0) {
    pump();
    while (game_time_get_time() - t0 < (uint32_t)word(SLIDE_STEP_MS)) pump();
}

static int council_hidden(void) { return *game_expansion && (def(view())->rule_flags & 0x80); }

// The panel brought up: nothing if it is up already. The mouse's row forgotten, the Council button made visible (unless the faction's
// rules hide it), the sound played, the panel drawn (not put on the screen) and copied, then slid up from behind the interface in six
// steps (when the preferences let it slide), and the window shown.
static void UI_THIS multiwin_show(struct game_multiwin *m) {
    if (net_game()) {
        ((method_fn)orig_show)(m);
        return;
    }
    struct game_buffer pic;
    buffer_ctor(&pic);
    if (!m->shown) {
        m->hover = -1;
        if (!council_hidden()) m->council.base.win.flags2 |= 1;
        if (word(PREFS) & 0x400) game_wave_play(at(WAVE));
        put_word(PANEL_STATE, 2);
        m->shown = 1;
        put_word(NO_SOFT_UPDATE, 1);
        UI_VCALL(void(UI_THIS *)(void *), m, VT_REDRAW_SELF);
        put_word(NO_SOFT_UPDATE, 0);
        buffer_resize(&pic, m->buf.width, height(m));
        buffer_fill_all(&pic, key());
        win_update_window_to_buffer(&m->win, &pic);
        struct ui_rect r;
        memcpy(&r, m->buf.full, sizeof r);
        win_client_to_screen(&m->win, &r.left);
        int y = r.bottom - m->top.full_h;
        int step = (y - r.top) / 5;
        buffer_set_clip(screen(), &r.left);
        if (word(PREFS) & 0x8000000) {
            put_word(SLIDING, 1);
            for (int i = 6; i > 0; i--) {
                uint32_t t0 = game_time_get_time();
                buffer_draw_2(&pic, screen(), 9, r.left, y, 1, 1);
                win_flip(&r.left);
                y -= step;
                wait_step(t0);
            }
            buffer_set_clip(screen(), at(SCREEN_RECT));
            put_word(SLIDING, 0);
        }
        if (word(PREFS) & 0x400) game_sound_fade(at(WAVE), 0x32);
        game_win_show(&m->win, 3);
    }
    buffer_dtor(&pic);
}

// The panel put away: nothing if it is not up. The sound played, the mouse's row forgotten, the panel drawn and copied, what lies
// under it on the main screen saved, then slid down behind the interface in six steps (when the preferences let it slide; the
// saved picture is put back under each step, and the last step lands on the bottom), and the window hidden.
static void UI_THIS multiwin_hide(struct game_multiwin *m) {
    if (net_game()) {
        ((method_fn)orig_hide)(m);
        return;
    }
    struct game_buffer pic;
    buffer_ctor(&pic);
    if (m->shown) {
        if (word(PREFS) & 0x400) game_wave_play(at(WAVE));
        m->hover = -1;
        put_word(PANEL_STATE, 0);
        int w = m->buf.width, h = height(m);
        buffer_resize(&pic, w, h);
        buffer_fill_all(&pic, key());
        win_update_window_to_buffer(&m->win, &pic);
        UI_VCALL(void(UI_THIS *)(void *), m, VT_REDRAW_SELF);
        struct ui_rect r;
        memcpy(&r, m->buf.full, sizeof r);
        win_client_to_screen(&m->win, &r.left);
        struct ui_rect c = r;
        win_screen_to_client(console_win(), &c.left);
        buffer_init(&m->back, w, h, 0, NULL);
        buffer_copy_full(console_buf(), &m->back, c.left, c.top, 0, 0, w, h);
        int step = (r.bottom - m->top.full_h - r.top) / 5;
        buffer_set_clip(screen(), &r.left);
        int last = r.bottom - m->top.full_h;
        if (word(PREFS) & 0x8000000) {
            put_word(SLIDING, 1);
            int y = r.top;
            for (int i = 6; i > 0; i--) {
                uint32_t t0 = game_time_get_time();
                buffer_copy_full(&m->back, screen(), 0, 0, r.left, r.top, w, height(m));
                buffer_draw_2(&pic, screen(), 9, r.left, y, 1, 1);
                win_flip(&r.left);
                y += step;
                if (y >= last) y = last;
                wait_step(t0);
            }
            if (y < last) {
                buffer_copy_full(&m->back, screen(), 0, 0, r.left, r.top, w, height(m));
                buffer_draw_2(&m->buf, screen(), 9, r.left, last, 1, 1);
                win_flip(&r.left);
            }
            buffer_set_clip(screen(), at(SCREEN_RECT));
            put_word(SLIDING, 0);
        }
        if (word(PREFS) & 0x400) game_sound_fade(at(WAVE), 0x32);
        m->shown = 0;
        game_win_hide(&m->win);
        buffer_close(&m->back);
    }
    buffer_dtor(&pic);
}

// ---- Set-up ------------------------------------------------------------------------------------------------

// A button of the panel's: its label and id at (0xa, y) with the tab's size, hidden, the tab's three looks and its text colours.
static void setup_button(struct game_multiwin *m, struct game_flat_button *b, const char *label, int id, int y) {
    game_base_button_init(b, label, id, 0xa, y, m->tab[0].full_w, m->tab[0].full_h, m, 0);
    UI_VCALL(void(UI_THIS *)(void *), b, VT_HIDE);
    b->pic[0] = &m->tab[0], b->pic[1] = &m->tab[1], b->pic[2] = &m->tab[2];
    b->text_color[0] = 0x65, b->text_color[1] = 0x41, b->text_color[2] = 0x41;
    UI_VCALL(void(UI_THIS *)(void *), b, VT_REDRAW);
}

// Once, when the game starts: the fonts, the hit list, the pictures cut from multi.pcx, the window made (hidden) at its place over
// the interface, the Council button (unless the faction's rules hide it) and the panel's sound.
static void UI_THIS multiwin_setup(struct game_multiwin *m) {
    if (net_game()) {
        ((method_fn)orig_setup)(m);
        return;
    }
    struct game_buffer pic;
    buffer_ctor(&pic);
    m->fa4c = 0, m->fa50 = 0, m->fa48 = 0;
    char *face = *(char **)at(FONT_FACE);
    game_font_init(&m->font_rows, face, 0xa, 0);
    game_font_init(&m->font_big, face, 0xe, 1);
    spot_init(&m->spot, 0x10);
    buffer_load_pcx(&pic, text(PICTURE), NULL, 0xa, 0xec);
    sprite_extract_2(&m->top, &pic, key(), 1, 1, 0x8a, 6, NULL);
    sprite_extract_2(&m->middle, &pic, key(), 1, 8, 0x8a, 0x1c, NULL);
    sprite_extract_2(&m->row, &pic, key(), 1, 0x25, 0x8a, 0x12, NULL);
    sprite_extract_2(&m->bottom, &pic, key(), 1, 0x38, 0x8a, 0x18, NULL);
    sprite_extract_2(&m->row_hover, &pic, key(), 1, 0x51, 0x8a, 0x12, NULL);
    for (int i = 0, y = 1; i < 3; i++, y += 0xf) sprite_extract_2(&m->mark[i], &pic, key(), 0x106, y + (i == 1 ? 0x1e : 0), 0xe, 0xe, NULL);
    for (int i = 0, y = 1; i < 3; i++, y += 0x13) sprite_extract_2(&m->tab[i], &pic, key(), 0x8c, y, 0x79, 0x12, NULL);
    m->frame = (struct ui_rect){0, 0, 0x8a, multiwin_height(m->row.full_h, m->bottom.full_h, m->top.full_h)};
    *(uint32_t *)at(WIN_FLAGS) |= 0x40;
    window_init_rect(m, &m->frame, 0, 0x1000000, at(INTERFACE), 0, 0);
    graphic_win_fill(&m->win, 9);
    int y = m->frame.bottom - (m->bottom.full_h + m->tab[0].full_h) / 2;
    y -= m->row.full_h;
    if (!council_hidden()) setup_button(m, &m->council, game_label(LABEL_COUNCIL), ID_COUNCIL, y);
    int x, wy;
    multiwin_place(word(SCREEN_W), word(SCREEN_H), m->buf.width, height(m), &x, &wy);
    win_move(&m->win, x, wy);
    m->shown = 0;
    game_wave_init(at(WAVE), text(SOUND_FILE), 4);
    wave_set_flag(0x20);
    game_wave_set_volume(at(WAVE), 0x28);
    buffer_dtor(&pic);
}

// ---- Input -------------------------------------------------------------------------------------------------

// The notice for a faction that is no longer in the game: the leader's title, name and the faction's noun given to the parser.
static void eliminated(int f, uint32_t label) {
    set_gender(def(f)->leader_female, 0);
    game_parse_says(0, def(f)->leader_title, -1, -1);
    set_gender(def(f)->leader_female, 0);
    game_parse_says(1, def(f)->leader_name, -1, -1);
    set_gender(def(f)->noun_gender, def(f)->noun_plural);
    game_parse_says(2, def(f)->noun, -1, -1);
    game_netmsg_pop(game_netmsg, text(label), 5000, 0, NULL);
}

// The mouse over a row draws it in the row-under-the-mouse look; off every row, the look goes back.
static void UI_THIS multiwin_on_mouse_move(struct game_multiwin *m, int x, int y) {
    int id = x, kind = y;
    if (spot_check(&m->spot, x, y, &id, &kind) != -1) {
        if (kind == KIND_ROW && m->hover != id) {
            m->hover = id;
            multiwin_draw(m, 0);
        }
    } else if (m->hover != -1) {
        m->hover = -1;
        multiwin_draw(m, 0);
    }
}

// The mouse left the window: the row's look goes back.
static void UI_THIS multiwin_on_mouse_leave(struct game_multiwin *m, int a, int b) {
    (void)a, (void)b;
    if (m->hover < 0) return;
    m->hover = -1;
    multiwin_draw(m, 0);
}

// A click on a row calls the faction's leader (the info and status panels are reset first); a faction no longer in the game gets
// the notice instead.
static void UI_THIS multiwin_on_left_click(struct game_multiwin *m, int x, int y) {
    if (net_game()) {
        ((void(UI_THIS *)(void *, int, int))orig_left_click)(m, x, y);
        return;
    }
    infowin_reset();
    game_status_win_reset(at(STATUS_WIN));
    int id, kind;
    if (spot_check(&m->spot, x, y, &id, &kind) < 0) return;
    if (!alive(id)) {
        eliminated(id, S_ELIMINATED);
        return;
    }
    if (kind == KIND_ROW) communicate(id);
}

// The buttons: the Council button calls the Council for the player; the network game's button opens the chat.
static void UI_THIS multiwin_on_button_clicked(struct game_multiwin *m, int id) {
    (void)m;
    if (id == ID_SECOND) console_chat(0);
    else if (id == ID_COUNCIL) game_call_council(view());
}

// A right click on a row: a menu to call the leader, see the intelligence report, break the pact or withdraw from the treaty (with a
// pact or a treaty), or call the Council; the choice is carried out (a faction no longer in the game gets the notice).
static void UI_THIS multiwin_on_right_click(struct game_multiwin *m, int x, int y) {
    if (net_game()) {
        ((void(UI_THIS *)(void *, int, int))orig_right_click)(m, x, y);
        return;
    }
    struct game_pulldown menu;
    pulldown_ctor(&menu);
    int id, kind;
    if (spot_check(&m->spot, x, y, &id, &kind) >= 0 && id >= 0 && kind == KIND_ROW) {
        int f = id, v = view();
        win_client_to_screen_2(&m->win, &x, &y);
        pulldown_init(&menu.win, 0);
        char *s = str();
        s[0] = 0;
        strcat(s, game_label(LABEL_MENU_CALL));
        strcat(s, text(S_SPACE));
        set_gender(def(f)->leader_female, 0);
        strcat(s, def(f)->leader_title);
        strcat(s, text(S_SPACE));
        set_gender(def(f)->leader_female, 0);
        strcat(s, def(f)->leader_name);
        game_pulldown_add_item(&menu, MENU_CALL, s);
        game_pulldown_add_item(&menu, MENU_INTEL, game_label(LABEL_MENU_INTEL));
        if (diplo(v, f) & 7) {
            pulldown_add_separator(&menu, MENU_SEPARATOR);
            if (diplo(view(), f) & TREATY_PACT) game_pulldown_add_item(&menu, MENU_BREAK_PACT, game_label(LABEL_MENU_BREAK_PACT));
            else game_pulldown_add_item(&menu, MENU_WITHDRAW, game_label(LABEL_MENU_WITHDRAW));
        }
        pulldown_add_separator(&menu, MENU_SEPARATOR);
        game_pulldown_add_item(&menu, MENU_COUNCIL, game_label(LABEL_MENU_COUNCIL));
        game_pulldown_show(&menu, x, y, (void *)(uintptr_t)game_va(MENU_CALLBACK));
        if (!(*game_state & 0x800)) {
            int sel = pulldown_get_selected(&menu);
            int chosen = sel < 0x40 ? menu.items[sel].id : -1;
            if (sel < 0x40 && chosen >= 0) {
                if (!alive(f)) eliminated(f, S_ELIMINATED_MENU);
                else switch (chosen) {
                    case MENU_CALL: communicate(f); break;
                    case MENU_INTEL: game_report_intel(f); break;
                    case MENU_COUNCIL: game_call_council(view()); break;
                    case MENU_BREAK_PACT: multiwin_break_pact(view(), f); break;
                    case MENU_WITHDRAW: multiwin_demand_withdrawal(view(), f); break;
                    default: break;
                    }
            }
        }
    }
    pulldown_dtor(&menu);
}

// ---- The menu's treaty choices --------------------------------------------------------------------------------

// The menu's "demand withdrawal" (0x53e4c0): unless the commlink to the other faction is cut (0x5589e0, which says why), the
// player's demand that its units leave the player's territory (demand_withdrawal()); while sunspots cut the talk short, the answer
// comes as a notice instead (the faction's noun given to the parser): war, a refusal or compliance. In a network game, the
// original's code (a human faction is not asked there).
static void multiwin_demand_withdrawal(int faction, int other) {
    if (net_game()) {
        ((void (*)(int, int))orig_withdrawal)(faction, other);
        return;
    }
    *game_diplo_second = other;
    if (comm_cut(faction, other)) return;
    int answer = game_demand_withdrawal(faction, other);
    if (*game_sunspot_duration <= 0) return;
    set_gender(def(other)->noun_gender, def(other)->noun_plural);
    game_parse_says(0, def(other)->noun, -1, -1);
    if (answer == 0) game_netmsg_pop(game_netmsg, text(S_WITHDRAWAL_COMPLY), 5000, 0, NULL);
    else if (answer == 1) game_netmsg_pop(game_netmsg, text(S_WITHDRAWAL_REFUSE), 5000, 0, NULL);
    else if (answer == 2) game_netmsg_pop(game_netmsg, text(S_WITHDRAWAL_WAR), 5000, 0, NULL);
}

// The menu's "renounce the pact" (0x53e5c0): unless the commlink is cut, the talks are locked (in a network game, until the other
// players are in step; after ten seconds or 10,000 tries the player may give up), the player's count of broken pacts goes up, the
// pact is ended on the other faction's side (treaty_off), and an AI's leader answers with its portrait (the moods weighed first;
// the player's pact name, title and name given to the parser) unless sunspots are cutting the talk short; then the pact ends
// (pact_ends()) and the lock is let go. In a network game, the original's code (the steps are sent to the other players).
static void multiwin_break_pact(int faction, int other) {
    if (net_game()) {
        ((void (*)(int, int))orig_break_pact)(faction, other);
        return;
    }
    *game_diplo_second = other;
    if (comm_cut(faction, other)) return;
    int tries = 0;
    game_log_say(text(S_LOG_LOCK), 0, 0, 0);
    uint32_t start = game_time_get_time();
    while (!*game_control_turn_a && game_net_daemon_add_global(game_net_daemon)) {
        game_net_pump();
        if (game_time_get_time() - start >= 10000 || ++tries >= 10000) {
            if (game_x_pop(text(S_LOCK_GIVE_UP), 0)) return;
            tries = 0;
            start = game_time_get_time();
        }
    }
    game_factions[faction].integrity_blemishes++;
    treaty_off(other, faction, TREATY_PACT);
    if (*game_sunspot_duration <= 0 && !human(other)) {
        diplomacy_check(faction, other, 0);
        game_diplomacy_caption(faction, other);
        game_parse_says(0, game_get_pact(faction), -1, -1);
        set_gender(def(faction)->leader_female, 0);
        game_parse_says(1, def(faction)->leader_title, -1, -1);
        set_gender(def(faction)->leader_female, 0);
        game_parse_says(2, def(faction)->leader_name, -1, -1);
        game_x_pops_11(text(S_PACT_RENOUNCED), 0x100000, game_faction_portraits[other], game_pop_wait);
    }
    pact_ends(faction, other);
    game_log_say(text(S_LOG_UNLOCK), 0, 0, 0);
    game_net_daemon_unlock(game_net_daemon);
}

// ---- A network game's clock line ----------------------------------------------------------------------------

enum {
    CLOCK_MS = 0x93a960,          // the turn clock: milliseconds left
    COUNCIL_ON = 0x703de0,        // the Council is in session: its own clock is shown
    COUNCIL_MS = 0x6ff6bc,        // the Council's clock
    COUNCIL_VOTING = 0x703de4,    // the Council's vote is being taken
    COUNCIL_DONE = 0x6ff6a4,
    COUNCIL_VOTES = 0x6ff6d4,     // a word to each faction: its vote, 0 not yet cast
    TICKS = 0x7fff7c,             // the clock's ticks, counted; the flash shows on odd ones
    LAST_SECONDS = 0x7fff78,      // the seconds part last shown
    HOLD_A = 0x93f664,            // either set (or PAUSED), the clock stands and the line flashes
    HOLD_COUNT = 0x93f668,        // counted down by each tick while it is above 0
    PAUSED = 0x93e8e0,
    UPKEEP = 0x93a938,            // the upkeep is running: its line and count instead
    UPKEEP_COUNT = 0x93a93c,
    TURN_FLAGS = 0x9a681c,        // byte: 0x10, a faction's turn is shown (by its player's name)
    TURN_FACTION = 0x9a6820,
    TURN_OTHER = 0x93a954,
    WARNINGS = 0x93e8d4,          // the clock's warnings are on
    DONE_FACTIONS = 0x93e8ec,     // a bit to each faction that has ended its turn
    TIME_CONTROLS = 0x9a64e0,     // the game has a turn clock
    NET_DAEMON = 0x93cd90,
    NETMSG = 0x805338,
    SOUNDS = 0x749cf8,
    S_CLOCK_SEP = 0x6867a4, S_CLOCK_ZERO = 0x6867a8, S_TIME_WARNING = 0x6867ac, S_CLOCK_SEP_2 = 0x6867b8, S_CLOCK_ZERO_2 = 0x6867bc,
};
enum { LABEL_TURN_CLOCK = 0x103, LABEL_UPKEEP = 0x104, LABEL_PAUSED = 0x111, LABEL_CLOCK = 0x262, LABEL_NO_TIME_CONTROL = 0x281 };
enum { CLOCK_COLOR = 0xe4 };

static void cat(const char *s) { strcat(str(), s); }
static void cat_number(int n) {
    char num[16];
    snprintf(num, sizeof num, "%d", n);  // the original's _itoa, base 10
    cat(num);
}
static void write_line(struct game_multiwin *m, const struct ui_rect *r) {
    buffer_write_cent_l_7(&m->buf, str(), &r->left, (int)strlen(str()));
}

// The two words of the caller's stack that the original reads without setting them (whether the clock was above 0 before the
// tick, and whether the line flashes): set only by a tick, and in part only on some of a tick's paths. The entry keeps what lies
// where the original's frame would have them (0x10 and 0x14 below the return address), so a line drawn without a tick reads
// the same bytes as the original would.
int32_t multiwin_clock_stale_warn, multiwin_clock_stale_flash;
void UI_THIS multiwin_clock_line_c(struct game_multiwin *m, const struct ui_rect *r, int tick);
__asm__(".text\n"
        ".globl multiwin_clock_line\n"
        "multiwin_clock_line:\n"
        "    movl -0x10(%esp), %eax\n"
        "    movl %eax, multiwin_clock_stale_warn\n"
        "    movl -0x14(%esp), %eax\n"
        "    movl %eax, multiwin_clock_stale_flash\n"
        "    jmp multiwin_clock_line_c\n");
void UI_THIS multiwin_clock_line(struct game_multiwin *m, const struct ui_rect *r, int tick);

// The clock line (0x478be0), drawn by the panel's draw in a network game under the player list: a hit rectangle over it, then
// the Council's clock while the Council sits ("COUNCIL: m:ss"), else the upkeep's line and count, else the name of the player
// whose turn it is (in a game showing one), else "Turn Clock: " and the time left, or "Clock: PAUSED" or "No Time Control" (the
// "Turn Clock: " put in first and then dropped, as the original does). A
// tick (every half second, from the Console's network timer) counts the ticks and takes 500 ms off the clock shown, unless the
// clock stands (paused, or either hold word), when the line flashes instead (black on odd ticks). With warnings on, a clock run
// out marks the state's 0x800 (with a sound if it ran out at this tick), and each of its last 15 seconds plays a sound, the
// first of them with the TIMEWARNING notice. The Council's clock run out with no vote yet cast sends the player's vote as -3.
// The seconds shown are kept for the next tick's comparison.
void UI_THIS multiwin_clock_line_c(struct game_multiwin *m, const struct ui_rect *r, int tick) {
    int warn = multiwin_clock_stale_warn, flash = multiwin_clock_stale_flash;
    spot_add(&m->spot, 0, KIND_OTHER, r->left, r->top, r->right - r->left, r->bottom - r->top);
    buffer_set_font(&m->buf, &m->font_big, NULL, NULL, NULL);
    int council = word(COUNCIL_ON);
    if (tick) {
        put_word(TICKS, word(TICKS) + 1);
        int count = word(HOLD_COUNT);
        if (!word(HOLD_A) && !word(PAUSED) && !count) {
            flash = 0;
            uint32_t clock = council ? COUNCIL_MS : CLOCK_MS;
            int t = word(clock);
            warn = t > 0;
            t -= 500;
            put_word(clock, t < 0 ? 0 : t);
        } else {
            flash = 1;
            if (count > 0) put_word(HOLD_COUNT, count - 1);
        }
    }
    int t = word(CLOCK_MS);
    if (t < 0) t = 0;
    if (council) {
        t = word(COUNCIL_MS);
        if (t < 0) t = 0;
    }
    int secs = (t + 999) / 1000, min = secs / 60, sec = secs - min * 60;
    if (council) {
        str()[0] = 0;
        cat(game_label(LABEL_COUNCIL));
        (*game_char_upper)(str());
        cat(text(S_COLON));
        cat_number(min);
        cat(text(S_CLOCK_SEP));
        if (sec <= 9) cat(text(S_CLOCK_ZERO));
        cat_number(sec);
        buffer_set_text_color(&m->buf, CLOCK_COLOR, -1, 1, 1);
        write_line(m, r);
        int me = view();
        if (warn && t == 0 && !word(COUNCIL_DONE) && word(COUNCIL_VOTING) && !word(COUNCIL_VOTES + 4 * (uint32_t)me))
            ((int (*)(int, int, int, int, int, int))game_at(0x592ee0))(0x2601, 0, me, -3, 0, 0);
        put_word(LAST_SECONDS, sec);
        return;
    }
    if (word(UPKEEP)) {
        str()[0] = 0;
        cat(game_label(LABEL_UPKEEP));
        (*game_char_upper)(str());
        cat(text(S_SPACE));
        cat_number(word(UPKEEP_COUNT));
        write_line(m, r);
        put_word(LAST_SECONDS, sec);
        return;
    }
    int me = view();
    if (*(uint8_t *)at(TURN_FLAGS) & 0x10) {
        int who = word(TURN_FACTION);
        if (who != me || word(TURN_OTHER)) {
            if (*(uint8_t *)at(HUMANS_BYTE) & (uint8_t)(1u << (who & 31))) {
                str()[0] = 0;
                int id = ((int(UI_THIS *)(void *, int))game_at(0x4e2660))(at(NET_DAEMON), who);
                cat(((char *(UI_THIS *)(void *, int))game_at(0x631a20))(at(NET_DAEMON), id));
                buffer_set_text_color(&m->buf, CLOCK_COLOR, -1, 1, 1);
                write_line(m, r);
            }
            put_word(LAST_SECONDS, sec);
            return;
        }
    }
    if (tick && word(WARNINGS) && !word(PAUSED) && word(TIME_CONTROLS)) {
        uint32_t mine = 1u << (me & 31);
        if (t == 0 && !((uint32_t)word(DONE_FACTIONS) & mine) && sec != word(LAST_SECONDS)) {
            put_word(STATE, word(STATE) | 0x800);
            if (warn) ((void (*)(int))game_at(0x4455f0))(0x21);
        }
        if (min == 0 && sec != 0 && sec <= 15 && sec != word(LAST_SECONDS) && !word(UPKEEP) && !(word(STATE) & 0x800) &&
            !((uint32_t)word(DONE_FACTIONS) & mine)) {
            if (sec == 15)
                ((int(UI_THIS *)(void *, const char *, int, int, int))game_at(0x47a890))(at(NETMSG), text(S_TIME_WARNING), -5000, 0, 0);
            ((void(UI_THIS *)(void *, int))game_at(0x446a00))(at(SOUNDS), 0x23);
        }
    }
    str()[0] = 0;
    cat(game_label(LABEL_TURN_CLOCK));
    cat(text(S_COLON));
    if (word(PAUSED)) {
        str()[0] = 0;
        cat(game_label(LABEL_CLOCK));
        cat(text(S_COLON));
        cat(game_label(LABEL_PAUSED));
    } else if (word(UPKEEP)) {
        str()[0] = 0;
        cat(game_label(LABEL_CLOCK));
        cat(text(S_COLON));
        cat(game_label(LABEL_UPKEEP));
    } else if (!word(TIME_CONTROLS)) {
        str()[0] = 0;
        cat(game_label(LABEL_NO_TIME_CONTROL));
    } else {
        cat_number(min);
        cat(text(S_CLOCK_SEP_2));
        if (sec <= 9) cat(text(S_CLOCK_ZERO_2));
        cat_number(sec);
    }
    buffer_set_text_color(&m->buf, flash && (word(TICKS) & 1) ? 0 : CLOCK_COLOR, -1, 1, 1);
    write_line(m, r);
    put_word(LAST_SECONDS, sec);
}

// Two small helpers only the network game's draw calls: a hit rectangle added from a RECT (0x47a6f0, a method of the spot list),
// and a text written centred in a rectangle (0x47a720, a method of the Buffer; 0 for no text, else what the write answers).
static int UI_THIS multiwin_spot_rect(struct game_spot *spot, int id, int kind, const struct ui_rect *r) {
    return spot_add(spot, id, kind, r->left, r->top, r->right - r->left, r->bottom - r->top);
}
static int UI_THIS multiwin_write_centred(struct game_buffer *b, const char *s, const struct ui_rect *r) {
    if (!s) return 0;
    return buffer_write_cent_l_7(b, s, &r->left, (int)strlen(s));
}

// ---- Hooks -------------------------------------------------------------------------------------------------

#define SEH_START 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68  // push ebp; mov ebp, esp; push -1; push (the handler)
static const struct hook multiwin_hooks[] = {
    {0x479f90, (const uint8_t[]){SEH_START, 0x2a, 0x64, 0x65, 0x00}, 10, (void *)multiwin_setup, (void *)multiwin_setup, &orig_setup,
     &(struct hook_stats){"multiwin_setup"}},
    {0x479970, (const uint8_t[]){SEH_START, 0x00, 0x64, 0x65, 0x00}, 10, (void *)multiwin_show, (void *)multiwin_show, &orig_show,
     &(struct hook_stats){"multiwin_show"}},
    {0x479c00, (const uint8_t[]){SEH_START, 0x15, 0x64, 0x65, 0x00}, 10, (void *)multiwin_hide, (void *)multiwin_hide, &orig_hide,
     &(struct hook_stats){"multiwin_hide"}},
    // push ebp; mov ebp, esp; sub esp, 0x7c; push ebx; push esi
    {0x479330, (const uint8_t[]){0x55, 0x8b, 0xec, 0x83, 0xec, 0x7c, 0x53, 0x56}, 8, (void *)multiwin_draw, (void *)multiwin_draw,
     &orig_draw, &(struct hook_stats){"multiwin_draw"}},
    // push ebp; mov ebp, esp; sub esp, 0x74; push ebx; push esi
    {0x478630, (const uint8_t[]){0x55, 0x8b, 0xec, 0x83, 0xec, 0x74, 0x53, 0x56}, 8, (void *)multiwin_draw_row, (void *)multiwin_draw_row,
     &orig_row, &(struct hook_stats){"multiwin_draw_row"}},
    // push ebp; mov ebp, esp; sub esp, 8; push esi; mov esi, ecx
    {0x477f30, (const uint8_t[]){0x55, 0x8b, 0xec, 0x83, 0xec, 0x08, 0x56, 0x8b, 0xf1}, 9, (void *)multiwin_on_left_click,
     (void *)multiwin_on_left_click, &orig_left_click, &(struct hook_stats){"multiwin_on_left_click"}},
    {0x478150, (const uint8_t[]){SEH_START, 0xeb, 0x63, 0x65, 0x00}, 10, (void *)multiwin_on_right_click, (void *)multiwin_on_right_click,
     &orig_right_click, &(struct hook_stats){"multiwin_on_right_click"}},
    UI_HOOK_CALL(0x4798f0, multiwin_on_redraw, 0x6a, 0x00, 0xe8, 0x39, 0xfa, 0xff, 0xff),         // push 0; call draw
    UI_HOOK(0x477e70, multiwin_on_mouse_move, 0x55, 0x8b, 0xec, 0x8b, 0x55, 0x0c, 0x56, 0x8b, 0xf1),  // ...; mov edx, [ebp+12]; push esi; mov esi, ecx
    UI_HOOK(0x477ee0, multiwin_on_mouse_leave, 0x8b, 0x81, 0x68, 0x11, 0x00, 0x00),               // mov eax, [ecx+0x1168]
    // push ebp; mov ebp, esp; push esi; mov esi, [ebp+12]; push edi
    {0x53e4c0, (const uint8_t[]){0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x0c, 0x57}, 8, (void *)multiwin_demand_withdrawal,
     (void *)multiwin_demand_withdrawal, &orig_withdrawal, &(struct hook_stats){"multiwin_demand_withdrawal"}},
    // push ebp; mov ebp, esp; push ebx; mov ebx, [ebp+12]; push esi
    {0x53e5c0, (const uint8_t[]){0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x0c, 0x56}, 8, (void *)multiwin_break_pact,
     (void *)multiwin_break_pact, &orig_break_pact, &(struct hook_stats){"multiwin_break_pact"}},
    UI_HOOK(0x478be0, multiwin_clock_line, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),
    UI_HOOK(0x47a6f0, multiwin_spot_rect, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x10),
    UI_HOOK(0x47a720, multiwin_write_centred, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x08),
    UI_HOOK(0x477f00, multiwin_on_button_clicked, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x83, 0xe8, 0x00),  // ...; mov eax, [ebp+8]; sub eax, 0
};

struct hook_module multiwin_module = {"multiwin", multiwin_hooks, UI_HOOK_COUNT(multiwin_hooks), NULL, NULL, -1};
