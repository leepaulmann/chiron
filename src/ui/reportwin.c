// The reports' window, the game's ReportWin: the window over the map that shows a report (the labs, energy, base
// operations, secret projects, orbital, military, score and faction intelligence reports, see REPORT_* in reportwin.h).
// It is one global object (0x876478, 0xf914 bytes) built by a static initializer (0x496930) and destroyed by an atexit
// handler. It works with a second class, ReportIf (0x885f38, src/ui/reportif.c): the main interface's sub interface while a
// report is up, which keeps the report's number (0x885f40) and draws the panel of the main interface (the tabs, the faction
// strip and the report's own lists and buttons). ReportWin's show and hide make ReportIf the main interface's sub interface
// and take it away; ReportWin's redraw draws the report ReportIf's number names; ReportIf's init calls ReportWin's init.
//
// SURVEY (phase 1 of the rebuild; the full notes are kept outside the repo).
//   ReportWin: vtable 0x66d754 (its Buffer's 0x66d74c; ReportIf's table, 0x66d700, ends just before it). Slots it overrides:
//   0x0 scalar_dtor, 0x4 show, 0x8 hide, 0x30 on_redraw, 0x44 on_mouse_move, 0x48 on_mouse_leave, 0x4c on_left_click, 0x58
//   on_right_click, 0x64 on_key_click, 0x70 on_left_double_click, 0xa0 on_button_passover, 0xb0 on_button_clicked, 0xb8
//   on_group_clicked, 0xc0 on_scrolled, 0xc4 on_scrolling, 0xd4 on_selected. Its Close button (on_button_clicked) lets the
//   modal loop go itself (win_release_modal); only the console's keys and the base window call ReportIf's done. Its functions, by address
//   (size): init 0x496960 (0x250), reset 0x496bb0 (0x150), on_redraw 0x496d00 (0x110), on_left_click 0x496e10 (0xc50),
//   on_left_double_click 0x497a60 (0x60), right_menu 0x497ac0 (0x440), on_right_click 0x497f00 (0x1f0), on_mouse_move
//   0x4980f0 and on_mouse_leave 0x498100 (ret 8 each), set_scroll 0x498110 (0x70, Thinker's UNK1), on_scrolled 0x498180 and
//   on_scrolling 0x498200 (0x80 each), on_key_click 0x498280 (0x450), on_button_clicked 0x4986d0 (0x320), on_group_clicked
//   0x4989f0 (0x140), draw_labs 0x498b30 (0x26f0), on_button_passover 0x49b220 (0x230), labs_line 0x49b450 (0x880),
//   draw_energy 0x49bcd0 (0x17c0), on_selected 0x49d490 (0xb0), draw_ops 0x49d540 (0x15d0), draw_projects 0x49eb10 (0x840),
//   draw_sat 0x49f350 (0xaf0), sat_anim 0x49fe40 (0x190), start_attack 0x49ffd0 (0x130), exp_anim 0x4a0100 (0x7e0),
//   draw_security 0x4a08e0 (0x860), draw_score 0x4a1140 (0x10d0), draw_intel 0x4a2210 (0x1250), show 0x4a5f00, hide
//   0x4a5f20, dtor 0x4ad3b0 (0x300), ctor 0x4ad6b0 (0x190), scalar_dtor 0x4ad840, operator_delete 0x4ad870 (the Buffer's).
//   ReportIf: see reportif.c.
//   Outside code: the base window's garrison click (0x40b140: is the window visible, then ReportIf's done; redraws), the
//   Datalinks (0x42a2c0, 0x42bf10, 0x430b30: reset, and its own report number 2 for the labs page; 0x431ec0 and 0x432010
//   hand clicks and hovers to on_button_clicked and on_button_passover), the console's turn code (0x513b90, 0x514050: is it
//   visible), the main interface (0x45be80, 0x45cb02 read the report number), the satellite attack (0x4cf480: ReportIf's
//   redraw when the sub interface is the report's), the console's keys (0x5178c0: Return and Escape call ReportIf's done)
//   and desktop_init (0x58ee60: ReportIf's init).
//   Order of work: (1) this phase: both classes' life cycles and dispatchers; (2) one complete report at a time, both
//   classes' halves together (score is the smallest: 0x10d0 + 0x2d0; then projects, security, sat, intel, energy, ops,
//   labs); (3) the events (clicks, keys, menus) and ReportIf's report and on_status (0x1d30).
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): this file's functions are one hook
// module, CHIRON_SKIP=reportwin gives them back. The object keeps the original's layout, the toolkit is called directly,
// and what is drawn, in what order, and what is written are the original's. Of the reports' drawing functions, the score,
// secret projects and military reports are rebuilt here (draw_score, draw_projects, draw_security, each checked by its own
// scene: reportwin_score_states, reportwin_projects, reportwin_security); the others are still the original's
// (game_reportwin_draw), called from the redraw as the original calls them. A function is hooked only once a planted wrong
// value in it has changed a snap of a scene; see the hook table for what is not.
//
// Differences from the original that can't be seen: the exception frames of the constructor and destructor are not
// reproduced. Differences from OpenSMACX/Thinker: they have none of these functions' bodies; Thinker's UNK1 is set_scroll.
#include "reportwin.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/base.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/dialog.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/score.h"
#include "../engine/scroll.h"
#include "../engine/sprite.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/veh.h"
#include "../engine/win.h"

// ---- Pure parts ------------------------------------------------------------------------------------------

void reportwin_layout(struct reportwin_layout *l, int big, int screen_w, int screen_h) {
    l->w = 0x28a;
    l->h = 0x161;
    if (!big) {
        l->h += 0x14;
        l->x = (0x320 - l->w) / 2;
        l->y = 0x184 - l->h;
    } else {
        l->h += 0xc8;
        l->x = (screen_w - l->w) / 2;
        l->y = screen_h - l->h - 0xd4;
    }
    l->title = (struct ui_rect){0x17, 0, l->w + 0x17, l->h};
    l->frame = (struct ui_rect){0x1a, 3, l->w - 6 + 0x1a, l->h - 0x38 + 3};
    l->win_x = l->x - 0x17;
    l->win_y = l->y;
    l->win_w = l->w + 0x4e;
    l->win_h = l->h;
}

int reportwin_projects_rows(int frame_bottom, int head_bottom) { return (frame_bottom - head_bottom - 5) / 54; }
int reportwin_projects_cell_w(int frame_left, int frame_right) { return (frame_right - frame_left - 6) / 2 - 1; }
void reportwin_projects_cell(int k, int scroll, int head_left, int head_bottom, int cell_w, int32_t *x, int32_t *y) {
    *x = head_left + (k % 2) * (cell_w + 2);
    *y = head_bottom + (k / 2 - scroll) * 56 + 2;
}

int reportwin_security_rows(int frame_bottom, int box_top) { return (frame_bottom - box_top) / 43; }
int reportwin_security_proto(int i, int faction) { return i < 64 ? i : faction * 64 + i - 64; }

// ---- The game's data -------------------------------------------------------------------------------------

// The slots of the vtables this class calls (byte offsets).
enum { VT_SET_MODAL = 0xe4, VT_REDRAW = 0xf8, VT_BUTTON_CLOSE = 0x168 };
// The vtables the constructor sets: the window's and the Buffer's.
enum { VTABLE_WIN = 0x66d754, VTABLE_BUF = 0x66d74c };

enum {
    REPORTIF = 0x885f38,      // the sub interface object (reportif.c)
    REPORT_NUMBER = 0x885f40, // its report number, read by address as the original does
    CONSOLE = 0x9156b0,       // the console window (its Win part, through its vbtable, is the report window's parent)
    SMALL_SCREEN = 0x8a4168,  // ReportIf's `big` (0x1e230 in it): non-zero when the screen is not 800 wide
    SCREEN_W = 0x9b7b1c, SCREEN_H = 0x9b7b20,
    FONT_MAIN = 0x8a40bc, FONT_BOLD = 0x8a40c8,  // ReportIf's font[1] and font[4] (struct font *)
    TITLE_SMALL = 0x8a6244, TITLE_BIG = 0x8a6248,  // the window's two names (by address, as the original passes them)
    FRAME_OUTER = 0x78d690,   // the box frame of the window
    FRAME_INNER = 0x78d5a0,   // the box frame round `inner`
};

static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static struct font *font_in(uint32_t addr) { return *(struct font **)game_at(addr); }
static void redraw(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_REDRAW); }

static int line_height(const struct font *f) { return f->first < 0 ? f->ascent : f->height + f->first; }

// The ListBox's window and dialog, which its vbtable places.
static uint8_t *list_part(struct game_reportwin *rw, int entry) { return rw->list + ((int32_t *)*(void **)rw->list)[entry]; }

// A movie player embedded in the object: the object, its Buffer (at 4) and its palette (at 0x5bc).
enum { FLIC_BUFFER = 4, FLIC_PALETTE = 0x5bc };

// ---- Construction ------------------------------------------------------------------------------------------

static void *UI_THIS reportwin_ctor(struct game_reportwin *rw) {
    graphic_win_ctor(&rw->win);
    for (int i = 0; i < RW_TAB_BUTTONS; i++) flat_button_ctor(&rw->tab[i]);
    spot_ctor(&rw->spot);
    listbox_ctor(rw->list, 1);
    for (int i = 0; i < 2; i++) flat_button_ctor(&rw->button_a[i]);
    button_group_ctor(&rw->group_a);
    for (int i = 0; i < 3; i++) flat_button_ctor(&rw->button_b[i]);
    button_group_ctor(&rw->group_b);
    for (int i = 0; i < 3; i++) flat_button_ctor(&rw->button_c[i]);
    scroll_ctor((struct game_scroll *)rw->scroll);
    time_ctor(&rw->timer_a);
    time_ctor(&rw->timer_b[0]);
    time_ctor(&rw->timer_b[1]);
    buffer_ctor(&rw->pic[0]);
    buffer_ctor(&rw->pic[1]);
    game_flic_ctor(rw->flic);
    rw->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    rw->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    return rw;
}

static void UI_THIS reportwin_dtor(struct game_reportwin *rw) {
    game_flic_dtor(rw->flic);
    game_palette_dtor(rw->flic + FLIC_PALETTE);
    buffer_dtor((struct game_buffer *)(rw->flic + FLIC_BUFFER));
    buffer_dtor(&rw->pic[1]);
    buffer_dtor(&rw->pic[0]);
    time_dtor(&rw->timer_b[1]);
    time_dtor(&rw->timer_b[0]);
    time_dtor(&rw->timer_a);
    scroll_dtor((struct game_scroll *)rw->scroll);
    for (int i = 2; i >= 0; i--) flat_button_dtor(&rw->button_c[i]);
    button_group_close(&rw->group_b);
    for (int i = 2; i >= 0; i--) flat_button_dtor(&rw->button_b[i]);
    button_group_close(&rw->group_a);
    for (int i = 1; i >= 0; i--) flat_button_dtor(&rw->button_a[i]);
    listbox_dtor(list_part(rw, 1));
    dialog_dtor((struct game_dialog *)list_part(rw, 2));
    graphic_win_dtor((struct game_win *)list_part(rw, 1));
    spot_dtor(&rw->spot);
    for (int i = RW_TAB_BUTTONS - 1; i >= 0; i--) flat_button_dtor(&rw->tab[i]);
    graphic_win_dtor(&rw->win);
}

static void *UI_THIS reportwin_scalar_dtor(struct game_reportwin *rw, int flags) {
    reportwin_dtor(rw);
    if (flags & 1) game_free(rw);
    return rw;
}

// The Buffer's deleting destructor: the Buffer is the window's second part.
static __attribute__((unused)) void *UI_THIS reportwin_operator_delete(struct game_buffer *buf, int flags) {
    return reportwin_scalar_dtor((struct game_reportwin *)((uint8_t *)buf - offsetof(struct game_reportwin, buf)), flags);
}

// ---- Set-up ------------------------------------------------------------------------------------------------

// Lays the window out (once, from ReportIf's init): the hot spots made room for, the place and size worked out, the
// window made (a child of the console's window) and the line height of the main font taken.
void UI_THIS reportwin_init(struct game_reportwin *rw) {
    memset(rw->zeroed, 0, sizeof rw->zeroed);
    memset(rw->zeroed2, 0, sizeof rw->zeroed2);
    rw->w = 0x28a;
    rw->h = 0x161;
    spot_init(&rw->spot, 0x100);
    int big = word(SMALL_SCREEN) != 0;
    struct reportwin_layout l;
    reportwin_layout(&l, big, word(SCREEN_W), word(SCREEN_H));
    rw->h = l.h;
    rw->x = l.x;
    rw->y = l.y;
    rw->title = l.title;
    rw->frame = l.frame;
    uint8_t *console = game_at(CONSOLE);
    struct game_win *parent = (struct game_win *)(console + ((int32_t *)*(void **)console)[1]);
    graphic_win_init(&rw->win, l.win_x, l.win_y, l.win_w, l.win_h, game_at(big ? TITLE_BIG : TITLE_SMALL), 0x1000000, parent,
                     NULL, NULL);
    rw->line_h = line_height(font_in(FONT_MAIN));
}

// Readies the window for a redraw: the tab buttons closed, the fonts and colours set, the working numbers put to the
// frame, the window's frame and the inner box's frame drawn.
static void UI_THIS reportwin_reset(struct game_reportwin *rw) {
    for (int i = 0; i < RW_TAB_BUTTONS; i++) UI_VCALL(void(UI_THIS *)(void *), &rw->tab[i], VT_BUTTON_CLOSE);
    struct game_buffer *b = &rw->buf;
    struct font *f = font_in(FONT_MAIN);
    buffer_set_font(b, f, f, font_in(FONT_BOLD), NULL);
    buffer_set_text_color(b, 0x99, -1, 1, 1);
    buffer_set_text_color2(b, 0xf2, -1, 1, 1);
    buffer_set_text_color3(b, 0xe1, -1, 1, 1);
    rw->x = rw->frame.left;
    rw->y = rw->frame.top;
    rw->w = rw->frame.right - rw->frame.left;
    rw->h = rw->frame.bottom - rw->frame.top;
    rw->frame_copy = rw->frame;
    buffer_box_sprite(b, (const int32_t *)&rw->title, game_at(FRAME_OUTER));
    struct ui_rect *r = &rw->inner;
    r->left -= 3, r->top -= 3, r->right += 3, r->bottom += 3;
    buffer_box_sprite(b, (const int32_t *)r, game_at(FRAME_INNER));
    r->left += 3, r->top += 3, r->right -= 3, r->bottom -= 3;
}

// ---- Drawing ----------------------------------------------------------------------------------------------

static void UI_THIS reportwin_on_redraw(struct game_reportwin *rw) {
    game_reportwin_reset(rw);  // through its address: Chiron's while it is hooked
    struct game_buffer *b = &rw->buf;
    rw->hover = -1;
    buffer_set_clip(b, (const int32_t *)&rw->frame);
    unsigned report = (unsigned)word(REPORT_NUMBER);
    if (report <= REPORT_SCORE && game_reportwin_draw[report]) game_reportwin_draw[report](rw);
    buffer_set_clip(b, b->full);
}

// ---- The score report ---------------------------------------------------------------------------------------

// The game's words and texts the score report reads, by address.
enum {
    SCORE_FACTION = 0x8a4160,  // ReportIf's report_a: whose score
    FONT_BIG = 0x8a40f0,       // ReportIf's font[14]
    FRAME_SCORE = 0x78d528, FRAME_SCORE_BOX = 0x78d550,
    T_HEAD = 0x68718c, T_HEAD_END = 0x687190, T_SECTION = 0x687194, T_PLUS = 0x68719c, T_MINUS = 0x6871a0,
    T_NATIVE_ON = 0x6871a4, T_NATIVE_OFF = 0x6871ac, T_PLUS_5 = 0x6871b4, T_MINUS_5 = 0x6871b8, T_BONUS = 0x6871bc,
    T_TOTAL_PRE = 0x6871c4, T_TOTAL_POST = 0x6871c8, T_TOTAL_NUM = 0x6871cc, T_TOTAL_NEG = 0x6871d0, T_TOTAL_END = 0x6871d4,
    T_LEADER_END = 0x6871d8, T_STATUS_END = 0x6871dc, T_RIVAL_TIED = 0x6871e0, T_RIVAL_AHEAD = 0x6871ec, T_RIVAL_BEHIND = 0x6871f8,
    T_ENDNOTE = 0x687204, T_SPACE = 0x682820, T_OPEN = 0x682e9c, T_CLOSE = 0x682e98,
};
// Labels (labels.txt entries).
enum {
    L_SCORE_TITLE = 0x2b7, L_OBJ_HELD = 0x383, L_OBJ_MORE = 0x40c, L_K7_A = 0x39c, L_K7_B = 0x3a2, L_K7_C = 0x466,
    L_LEADING = 0x384, L_TRAILING = 0x385, L_NATIVE_ON = 0x242, L_NATIVE_OFF = 0x241, L_BONUS = 0x411, L_TOTAL = 0x1b0,
    L_TIED = 0x40b, L_LEADER = 0x407, L_ENDNOTE = 0x418,
};

static char *rtext(uint32_t addr) { return game_at(addr); }

// The text written at (x, y), and a number at the right edge of the working area (`sign` and `minus` are the two signs'
// texts, the number is the value's size).
static void score_left(struct game_reportwin *rw, const char *s) { buffer_write_l_3(&rw->buf, s, rw->x, rw->y, (int)strlen(s)); }
static void score_right(struct game_reportwin *rw, const char *s) {
    buffer_write_right_l_5(&rw->buf, s, rw->x + rw->w, rw->y, (int)strlen(s));
}
static void score_number(struct game_reportwin *rw, int v, uint32_t plus, uint32_t minus) {
    char num[16];
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, rtext(v >= 0 ? plus : minus));
    snprintf(num, sizeof num, "%d", v < 0 ? -v : v);
    strcat(game_str_buffer, num);
    score_right(rw, game_str_buffer);
}

// " (Leader of Faction)": the faction's leader's name, with the grammar of the leader for the next noun.
static void score_leader(int faction) {
    const struct faction_def *d = &game_faction_defs[faction];
    strcat(game_str_buffer, rtext(T_SPACE));
    strcat(game_str_buffer, rtext(T_OPEN));
    *game_parse_plural = 0;
    *game_parse_gender = d->leader_female;
    strcat(game_str_buffer, (char *)d->leader_name);
    strcat(game_str_buffer, rtext(T_SPACE));
    strcat(game_str_buffer, game_label(L_LEADER));
    strcat(game_str_buffer, rtext(T_CLOSE));
}

// The score report: its title over the frame, a line for each part of the faction's score that is not zero (its
// name from the script's section, the sign and size at the right; the objectives part with the counts, the part for
// the native life with its own line), the bonus line, the total, and when the game is one of objectives (or over) who
// leads and the other factions that hold enough objectives; a note at the foot in the debug state (0x20).
// Quirks kept: the total's sign is taken from score_total but its size from score; the leader's line built when the
// game's state has 0x80000 and the faction holds the part 7 is never written; when the objectives needed are set and the
// faction has too few but holds the part 8, the rivals' text is chosen by the faction's byte offset in the table (as
// the original's uninitialized slot holds it), which is the "tied" text for every faction but 0; and the section is
// left open (no text_close) when it is missing.
static void UI_THIS reportwin_draw_score(struct game_reportwin *rw) {
    struct game_buffer *b = &rw->buf;
    int f = word(SCORE_FACTION);
    const struct ui_rect *fr = &rw->frame;
    int lh = rw->line_h;
    struct ui_rect head = {fr->left + 3, fr->top + 3, fr->right - 3, fr->top + lh + 9};
    struct ui_rect body = {fr->left + 3, fr->top + lh + 11, fr->right - 3, fr->bottom - 3};
    buffer_box_sprite(b, (const int32_t *)fr, game_at(FRAME_SCORE));
    buffer_box_sprite(b, (const int32_t *)&head, game_at(FRAME_SCORE_BOX));
    buffer_box_sprite(b, (const int32_t *)&body, game_at(FRAME_SCORE_BOX));

    char *s = game_str_buffer;
    s[0] = 0;
    strcat(s, rtext(T_HEAD));
    strcat(s, game_faction_defs[f].adjective);
    (*game_char_upper)(s);
    strcat(s, rtext(T_SPACE));
    strcat(s, game_label(L_SCORE_TITLE));
    strcat(s, rtext(T_HEAD_END));
    head.top--, head.bottom--;
    buffer_write_cent_l_7(b, s, (const int32_t *)&head, (int)strlen(s));

    compute_score(f, NULL, NULL, 0);
    if (game_x_text_open(*game_script_file, rtext(T_SECTION))) return;
    rw->x = body.left + 4;
    rw->y = body.top + 4;
    rw->w = rw->h = body.right - body.left - 8;

    struct faction_data *fd = &game_factions[f];
    char num[16];
    for (int k = 0; k < 9; k++) {
        game_text_get();
        int part = fd->score_parts[k];
        if (part == 0 || k == 5) continue;
        const char *name = *game_text_line;
        s[0] = 0;
        if (k == 6) {
            int held = num_objectives(f, 0), with_pact = num_objectives(f, *game_rules & 0x1000);
            if (with_pact > held) {
                snprintf(num, sizeof num, "%d", held);
                strcat(s, num);
                strcat(s, rtext(T_SPACE));
                strcat(s, game_label(L_OBJ_HELD));
                score_left(rw, s);
                rw->y += rw->line_h;
                snprintf(num, sizeof num, "%d", with_pact - held);
                s[0] = 0;
                strcat(s, num);
                strcat(s, rtext(T_SPACE));
                strcat(s, game_label(L_OBJ_MORE));
                score_left(rw, s);
                rw->y += rw->line_h * 3 / 2;
                s[0] = 0;
            } else {
                snprintf(num, sizeof num, "%d", held);
                strcat(s, num);
                strcat(s, rtext(T_SPACE));
            }
        } else if (k == 7) {
            uint32_t st = *game_state;
            if (st & 0x200000) name = game_label(L_K7_A);
            else if (st & 0x400000) name = game_label(L_K7_B);
            else if (fd->flags & 0x100000) name = game_label(L_K7_C);
            else if (!(st & 0x2000)) name = game_label(L_LEADING);
        }
        strcat(s, name);
        score_left(rw, s);
        score_number(rw, fd->score_parts[k], T_PLUS, T_MINUS);
        rw->y += rw->line_h;
    }

    if (fd->score_parts[5]) {
        s[0] = 0;
        if (*game_native_life) {
            strcat(s, game_label(L_NATIVE_ON));
            strcat(s, rtext(T_SPACE));
            strcat(s, rtext(T_NATIVE_ON));
        } else {
            strcat(s, game_label(L_NATIVE_OFF));
            strcat(s, rtext(T_SPACE));
            strcat(s, rtext(T_NATIVE_OFF));
        }
        score_left(rw, s);
        score_number(rw, fd->score_parts[5], T_PLUS_5, T_MINUS_5);
        rw->y += rw->line_h;
    }

    if ((*game_rules & 0x400) && !(*game_state & 0x20) && fd->score_total > 0) {
        rw->y += rw->line_h;
        s[0] = 0;
        strcat(s, game_label(L_BONUS));
        (*game_char_upper)(s);
        score_left(rw, s);
        s[0] = 0;
        strcat(s, rtext(T_BONUS));
        score_right(rw, s);
        rw->y += rw->line_h;
    }

    rw->y += rw->line_h;
    s[0] = 0;
    strcat(s, rtext(T_TOTAL_PRE));
    strcat(s, game_label(L_TOTAL));
    strcat(s, rtext(T_TOTAL_POST));
    score_left(rw, s);
    s[0] = 0;
    strcat(s, rtext(T_TOTAL_NUM));
    if (fd->score_total < 0) strcat(s, rtext(T_TOTAL_NEG));
    snprintf(num, sizeof num, "%d", fd->score < 0 ? -fd->score : fd->score);
    strcat(s, num);
    strcat(s, rtext(T_TOTAL_END));
    score_right(rw, s);
    rw->y += 2 * rw->line_h;

    uint32_t st = *game_state;
    if (!(st & 1)) goto foot;
    if (st & 0x80000) {
        s[0] = 0;
        if (fd->score_parts[7]) {
            strcat(s, game_label(L_LEADING));
            goto foot;
        }
        strcat(s, game_label(L_TRAILING));
        for (int j = 1; j < 8; j++) {
            if (j == f) continue;
            compute_score(j, NULL, NULL, 0);
            if (game_factions[j].score_parts[7]) {
                score_leader(j);
                break;
            }
        }
        (*game_char_upper)(s);
        strcat(s, rtext(T_LEADER_END));
        score_left(rw, s);
        rw->y += 2 * rw->line_h;
        goto foot;
    }
    if ((st & 0x602000) || *game_objectives_required > 9000) goto foot;

    s[0] = 0;
    int mode, best = 0;
    if (*game_objectives_required == 0) {
        int held = num_objectives(f, *game_rules & 0x1000);
        int leader, tied;
        best = most_objectives(&leader, &tied);
        if (held >= (best < 0 ? 0 : best)) {
            strcat(s, game_label(tied ? L_TIED : L_LEADING));
            mode = tied ? 2 : 1;
        } else {
            strcat(s, game_label(L_TRAILING));
            if (leader > 0) score_leader(leader);
            mode = 0;
        }
    } else if (num_objectives(f, *game_rules & 0x1000) >= *game_objectives_required) {
        strcat(s, game_label(L_LEADING));
        mode = 1;
    } else if (fd->score_parts[8]) {
        mode = f * (int)sizeof(struct faction_data);
    } else {
        strcat(s, game_label(L_TRAILING));
        mode = 0;
    }
    (*game_char_upper)(s);
    strcat(s, rtext(T_STATUS_END));
    score_left(rw, s);
    rw->y += 2 * rw->line_h;

    for (int j = 1; j < 8; j++) {
        uint8_t bit = (uint8_t)(1u << j);
        if (!(*game_factions_alive & bit) || j == f) continue;
        int need = *game_objectives_required ? *game_objectives_required : best;
        if (num_objectives(j, *game_rules & 0x1000) < need) continue;
        if (!(*game_human_factions & bit) && (*game_rules & 0x80000)) continue;
        uint32_t label = mode > 1 ? T_RIVAL_TIED : mode ? T_RIVAL_AHEAD : T_RIVAL_BEHIND;
        if (game_x_text_open(*game_script_file, rtext(label))) goto foot;
        game_text_get();
        struct faction_def *d = &game_faction_defs[j];
        *game_parse_gender = d->leader_female;
        *game_parse_plural = 0;
        game_parse_says(0, d->leader_title, -1, -1);
        *game_parse_gender = d->leader_female;
        *game_parse_plural = 0;
        game_parse_says(1, d->leader_name, -1, -1);
        *game_parse_gender = d->noun_gender;
        *game_parse_plural = d->noun_plural;
        game_parse_says(2, d->noun, -1, -1);
        s[0] = 0;
        snprintf(num, sizeof num, "%d", num_objectives(j, 0));
        strcat(s, num);
        if (num_objectives(j, *game_rules & 0x1000) > num_objectives(j, 0)) {
            strcat(s, rtext(T_OPEN));
            snprintf(num, sizeof num, "%d", num_objectives(j, *game_rules & 0x1000));
            strcat(s, num);
            strcat(s, rtext(T_CLOSE));
        }
        game_parse_says(3, s, -1, -1);
        s[0] = 0;
        game_parse_string(*game_text_line, s);
        score_left(rw, s);
        rw->y += rw->line_h;
    }

foot:
    if (*game_state & 0x20) {
        buffer_set_text_color(b, 0xf9, -1, 1, 1);
        buffer_set_font(b, font_in(FONT_BIG), NULL, NULL, NULL);
        s[0] = 0;
        strcat(s, game_label(L_ENDNOTE));
        strcat(s, rtext(T_ENDNOTE));
        buffer_write_cent_l_6(b, s, rw->x, fr->bottom - 0x32, rw->w, 0x32, (int)strlen(s));
    }
    game_text_close();
}

// ---- The secret projects report ------------------------------------------------------------------------------

enum {
    SECRET_PICS = 0x759320,    // the projects' pictures (Sprites, 0x2c bytes each); the first one's width and height scale them
    PIC_W = 0x759338, PIC_H = 0x75933c,
    FACTION_COLORS = 0x68fa30, // a text colour for each faction
    FRAME_HILITE = 0x78d578, FRAME_HILITE_2 = 0x78d5f0,
    T_PROJ_HEAD = 0x6870bc, T_PROJ_HEAD_END = 0x6870c0, T_DONE_PRE = 0x6870c4, T_DONE_POST = 0x6870c8,
    T_BASE_PRE = 0x6870cc, T_BASE_POST = 0x6870d0, T_WHO_PRE = 0x6870d4, T_WHO_POST = 0x6870d8,
    L_PROJECTS = 0x2b4, L_UNDER_WAY = 0x1af,
    SP_EVERYONE_SEES = -0x66,  // the project whose builder is named whoever builds it
};

// Two columns of boxes, a box for each project: first those the faction's bases are building (a box for each base), then
// those other factions' bases are building, then the projects built. A box holds the project's picture, its name, the base
// (or, for another faction's base the faction does not spy on, the faction's name) and, for a project under way, a line
// that says so, or for one built, the faction that holds it. The boxes are hot spots (a base's number plus 0x400 for one
// under way, the project's number for one built), and the one the mouse is over is drawn highlighted. When the boxes are
// more than the window holds, the scroll bar is wanted; when the report has changed, the scroll bar is set back to the top
// and the report is drawn twice (the original calls itself, then goes on). Quirks kept: a box scrolled out of sight ends
// the list of bases for its project (the bases after it are not counted); the count of boxes for the scroll bar starts
// from -1; the search for a base reads the first base's record even when there are none.
static void UI_THIS reportwin_draw_projects(struct game_reportwin *rw) {
    struct game_buffer *b = &rw->buf;
    int f = word(SCORE_FACTION);
    const struct ui_rect *fr = &rw->frame;
    struct ui_rect head = {fr->left + 3, fr->top + 3, fr->right - 3, fr->top + rw->line_h + 9};
    rw->cell_h = 0x36;
    int rows = reportwin_projects_rows(fr->bottom, head.bottom);
    rw->cell_w = reportwin_projects_cell_w(fr->left, fr->right);
    spot_kill_type(&rw->spot, 0);
    rw->spot.count = 0;
    buffer_box_sprite(b, (const int32_t *)fr, game_at(FRAME_SCORE));
    buffer_box_sprite(b, (const int32_t *)&head, game_at(FRAME_SCORE_BOX));

    char *s = game_str_buffer;
    s[0] = 0;
    strcat(s, rtext(T_PROJ_HEAD));
    strcat(s, game_faction_defs[f].adjective);
    (*game_char_upper)(s);
    strcat(s, rtext(T_SPACE));
    strcat(s, game_label(L_PROJECTS));
    strcat(s, rtext(T_PROJ_HEAD_END));
    head.top--, head.bottom--;
    buffer_write_cent_l_7(b, s, (const int32_t *)&head, (int)strlen(s));
    head.top++, head.bottom++;

    int total = -1, n = *game_base_count;
    for (int j = 0; j < 64; j++)
        if (game_secret_projects[j] != -1) total++;
    for (int i = 0; i < n; i++)
        if (game_bases[i].queue[0] <= -70) total++;
    int half = total / 2;
    struct game_scroll *sc = (struct game_scroll *)rw->scroll;
    if (!rw->scroll_shown) {
        if (total >= 2 * rows) rw->scroll_wanted = 1;
    } else if (total < 2 * rows) {
        game_scroll_hide(rw, sc);
        rw->scroll_shown = 0;
    }
    if (rw->changed) {
        rw->scroll_pos = 0;
        rw->scroll_lo = 0;
        rw->scroll_hi = half;
        rw->scroll_page = rows - 1;
        scroll_set_range(sc, 0, half);
        sc->paging = rw->scroll_page;
        scroll_set_pos(sc, rw->scroll_pos);
        rw->changed = 0;
        reportwin_draw_projects(rw);
    }

    int k = -1, base = 0;
    for (int pass = 0; pass < 3; pass++) {
        for (int j = 0; j < 64; j++) {
            int id = -(70 + j);
            if (pass < 2) {
                if (game_secret_projects[j] != -1) continue;
                base = 0;
            } else if (game_secret_projects[j] == -1) {
                continue;
            }
            for (;;) {
                if (pass < 2) {
                    for (;;) {
                        int fac = game_bases[base].faction;
                        if ((pass == 0 ? fac == f : fac != f) && game_bases[base].queue[0] == id) break;
                        if (++base >= n) goto next;
                    }
                    if (base >= n) goto next;
                }
                k++;
                int row = k / 2;
                if (row < rw->scroll_pos || row >= rows + rw->scroll_pos) goto next;
                reportwin_projects_cell(k, rw->scroll_pos, head.left, head.bottom, rw->cell_w, &rw->x, &rw->y);
                struct ui_rect *box = &rw->frame_copy;
                *box = (struct ui_rect){rw->x, rw->y, rw->x + rw->cell_w, rw->y + rw->cell_h};
                spot_add(&rw->spot, pass < 2 ? base + 0x400 : j, 0, box->left, box->top, box->right - box->left, box->bottom - box->top);
                if (pass < 2 ? base == rw->hover - 0x400 : j == rw->hover) {
                    buffer_box_sprite(b, (const int32_t *)box, game_at(FRAME_HILITE));
                    buffer_box_sprite(b, (const int32_t *)box, game_at(FRAME_HILITE_2));
                } else {
                    buffer_box_sprite(b, (const int32_t *)box, game_at(FRAME_SCORE_BOX));
                }
                struct game_sprite *pic = (struct game_sprite *)game_at(SECRET_PICS) + j;
                int den = word(PIC_H), num = rw->cell_h - 2;
                sprite_draw_mono(pic, b, pic->key, rw->x + 2, rw->y + 1, game_mandate_color(1), num, den);
                rw->y += 5;
                rw->x += (rw->cell_h - 2) * word(PIC_W) / word(PIC_H) + 7;

                if (pass == 2) base = game_secret_projects[j];
                int fac = game_bases[base].faction;
                int colour = word(FACTION_COLORS + 4 * fac);
                buffer_set_text_color(b, colour, -1, 1, 1);
                buffer_set_text_color3(b, colour, -1, 1, 1);
                s[0] = 0;
                if (pass == 2) strcat(s, rtext(T_DONE_PRE));
                strcat(s, game_strings_get(game_strings, game_facilities[70 + j].name));
                if (pass == 2) strcat(s, rtext(T_DONE_POST));
                score_left(rw, s);
                rw->y += rw->line_h;

                s[0] = 0;
                if (pass == 2) strcat(s, rtext(T_BASE_PRE));
                const struct faction_def *d = &game_faction_defs[fac];
                if (fac != f && !game_spying(fac) && id != SP_EVERYONE_SEES && pass != 2) {
                    *game_parse_gender = d->noun_gender;
                    *game_parse_plural = d->noun_plural;
                    strcat(s, (char *)d->noun);
                } else {
                    say_base(s, base);
                }
                if (pass == 2) strcat(s, rtext(T_BASE_POST));
                score_left(rw, s);

                s[0] = 0;
                if (pass) strcat(s, rtext(T_WHO_PRE));
                if (pass < 2) {
                    buffer_set_text_color(b, 0xf9, -1, 1, 1);
                    buffer_set_text_color3(b, 0xf9, -1, 1, 1);
                    strcat(s, game_label(L_UNDER_WAY));
                } else {
                    *game_parse_gender = d->noun_gender;
                    *game_parse_plural = d->noun_plural;
                    strcat(s, (char *)d->noun);
                }
                if (pass) strcat(s, rtext(T_WHO_POST));
                rw->y += rw->line_h;
                score_left(rw, s);
                if (pass >= 2 || ++base >= n) break;
            }
        next:;
        }
    }
}

// ---- The military report -------------------------------------------------------------------------------------

enum {
    FILTER = 0x8a417c,      // ReportIf's picked: which designs the report lists (0 to 2 a triad's, 3 the non-combat ones, 4 all)
    FONT_UNITS = 0x8a40c4,  // ReportIf's font[3]
    T_SEC_HEAD = 0x687170, T_SEC_HEAD_END = 0x687174, T_OBSOLETE = 0x687178, T_COUNTS = 0x68717c, T_COUNTS_2 = 0x687180,
    T_COUNTS_3 = 0x687184, T_COUNTS_END = 0x687188, T_COMMA = 0x682e90,
    L_MILITARY = 0x2b6, L_ACTIVE = 0x185, L_QUEUED = 0x186, L_LOST = 0x187,
};

// Whether the report lists a design: it is in use, of the kind the filter picks (a triad with a weapon that attacks, or
// one whose weapon has no attack), and the faction has units of it, has some
// being built or has lost some.
static int security_listed(int p, int f) {
    const struct unit_proto *u = &game_protos[p];
    if (!(u->flags & PROTO_FLAG_ACTIVE)) return 0;
    int filter = word(FILTER);
    if (filter < 3) {
        if (game_chassis[u->chassis].triad != filter || game_weapons[u->weapon].offense == 0) return 0;
    } else if (filter == 3 && game_weapons[u->weapon].offense != 0) {
        return 0;
    }
    const struct faction_data *fd = &game_factions[f];
    return (fd->units_queue[p] != 0) + (fd->units_active[p] != 0) + fd->units_lost[p] != 0;
}

// A box for each design the faction has units of (or being built, or lost), a page of them at a time with the scroll bar
// when they are more than the window holds: the unit's picture at the left, the design's name (marked when obsolete), its
// statistics, and how many are active, being built and lost. A box is a hot spot (the design's number), drawn highlighted
// when its bit in the window's set of marked rows (0x59f4) is set.
static void UI_THIS reportwin_draw_security(struct game_reportwin *rw) {
    struct game_buffer *b = &rw->buf;
    int f = word(SCORE_FACTION);
    const struct ui_rect *fr = &rw->frame;
    struct ui_rect head = {fr->left + 3, fr->top + 3, fr->right - 3, fr->top + rw->line_h + 9};
    struct ui_rect box = {fr->left + 3, head.bottom + 2, fr->right - 3, head.bottom + 0x2b};
    buffer_box_sprite(b, (const int32_t *)fr, game_at(FRAME_SCORE));
    buffer_box_sprite(b, (const int32_t *)&head, game_at(FRAME_SCORE_BOX));
    int rows = reportwin_security_rows(fr->bottom, box.top);

    char *s = game_str_buffer;
    s[0] = 0;
    strcat(s, rtext(T_SEC_HEAD));
    strcat(s, game_faction_defs[f].adjective);
    (*game_char_upper)(s);
    strcat(s, rtext(T_SPACE));
    strcat(s, game_label(L_MILITARY));
    strcat(s, rtext(T_SEC_HEAD_END));
    head.top--, head.bottom--;
    buffer_write_cent_l_7(b, s, (const int32_t *)&head, (int)strlen(s));
    head.top++, head.bottom++;
    spot_kill_type(&rw->spot, 0);

    int count = -1;
    for (int i = 0; i < 128; i++)
        if (security_listed(reportwin_security_proto(i, f), f)) count++;
    struct game_scroll *sc = (struct game_scroll *)rw->scroll;
    if (!rw->scroll_shown) {
        if (count >= rows) rw->scroll_wanted = 1;
    } else if (count < rows) {
        game_scroll_hide(rw, sc);
        rw->scroll_shown = 0;
    }
    if (rw->changed) {
        rw->scroll_page = rows - 1;
        rw->scroll_pos = 0;
        rw->scroll_lo = 0;
        rw->scroll_hi = count;
        scroll_set_range(sc, 0, count);
        sc->paging = rw->scroll_page;
        scroll_set_pos(sc, rw->scroll_pos);
        rw->changed = 0;
    }
    if (count == -1) return;

    const struct faction_data *fd = &game_factions[f];
    char num[16];
    int row = -1;
    for (int i = 0; i < 128; i++) {
        int p = reportwin_security_proto(i, f);
        if (!security_listed(p, f)) continue;
        row++;
        if (row < rw->scroll_pos || row >= rows + rw->scroll_pos) continue;
        if (row != rw->scroll_pos) box.top += 0x2b, box.bottom += 0x2b;
        if (rw->zeroed2[i / 32] & (1u << (i % 32))) {
            buffer_box_sprite(b, (const int32_t *)&box, game_at(FRAME_HILITE));
            buffer_box_sprite(b, (const int32_t *)&box, game_at(FRAME_HILITE_2));
        } else {
            buffer_box_sprite(b, (const int32_t *)&box, game_at(FRAME_SCORE_BOX));
        }
        spot_add(&rw->spot, p, 0, box.left, box.top, box.right - box.left, box.bottom - box.top);
        rw->y = box.top;
        int ty = box.top - rw->line_h / 2 + 0x15;
        int veh = veh_fake(p, f);
        game_veh_draw(b, veh, fr->left, box.top + 2, -6, 8, 0);
        buffer_set_text_color(b, 0x99, -1, 1, 1);
        buffer_set_text_color2(b, 0xf2, -1, 1, 1);
        buffer_set_text_color3(b, 0xf9, -1, 1, 1);
        struct font *fu = font_in(FONT_UNITS);
        buffer_set_font(b, fu, fu, fu, NULL);

        rw->x = 0x66;
        s[0] = 0;
        if (game_protos[p].obsolete_factions & (1u << f)) strcat(s, rtext(T_OBSOLETE));
        strcat(s, game_protos[p].name);
        buffer_write_l_3(b, s, rw->x, ty, (int)strlen(s));

        rw->x = (rw->w >> 1) + 0x28;
        s[0] = 0;
        game_say_stats(s, p, 0);
        buffer_write_l_3(b, s, rw->x, ty, (int)strlen(s));

        s[0] = 0;
        strcat(s, rtext(T_COUNTS));
        snprintf(num, sizeof num, "%d", fd->units_active[p] > 250 ? 0 : fd->units_active[p]);
        strcat(s, num);
        strcat(s, rtext(T_SPACE));
        strcat(s, game_label(L_ACTIVE));
        strcat(s, rtext(T_COMMA));
        strcat(s, rtext(T_COUNTS_2));
        snprintf(num, sizeof num, "%d", fd->units_queue[p] > 250 ? 0 : fd->units_queue[p]);
        strcat(s, num);
        strcat(s, rtext(T_SPACE));
        strcat(s, game_label(L_QUEUED));
        strcat(s, rtext(T_COMMA));
        strcat(s, rtext(T_COUNTS_3));
        snprintf(num, sizeof num, "%d", fd->units_lost[p]);
        strcat(s, num);
        strcat(s, rtext(T_SPACE));
        strcat(s, game_label(L_LOST));
        strcat(s, rtext(T_COUNTS_END));
        buffer_write_right_l_5(b, s, rw->w - 2, ty, (int)strlen(s));
        rw->y += 0x2b;
    }
}

// ---- Showing ------------------------------------------------------------------------------------------------

// Shown, the window makes ReportIf the main interface's sub interface (nothing else: the original's show is no more).
static __attribute__((unused)) void UI_THIS reportwin_show(struct game_reportwin *rw, int arg) {
    (void)arg;
    if (!win_is_visible(&rw->win)) game_set_iface_mode(game_at(REPORTIF));
}

static __attribute__((unused)) void UI_THIS reportwin_hide(struct game_reportwin *rw) {
    if (win_is_visible(&rw->win)) game_release_iface_mode(game_at(REPORTIF));
}

// ---- Scrolling ----------------------------------------------------------------------------------------------

// Sets the scroll bar: its position, range and page; the bar is moved to the position.
static void UI_THIS reportwin_set_scroll(struct game_reportwin *rw, int pos, int lo, int hi, int page) {
    rw->scroll_pos = pos;
    rw->scroll_lo = lo;
    rw->scroll_hi = hi;
    rw->scroll_page = page;
    struct game_scroll *s = (struct game_scroll *)rw->scroll;
    scroll_set_range(s, lo, hi);
    s->paging = rw->scroll_page;
    scroll_set_pos(s, rw->scroll_pos);
    rw->changed = 0;
}

// The scroll bar moved (or is moving): the position kept, and the report drawn again; the secret projects' report is
// redrawn in place (reset, its drawing and an update of the window), the others through the window's redraw, and the
// empty report not at all.
static void scrolled(struct game_reportwin *rw, int pos) {
    rw->scroll_pos = pos;
    int report = word(REPORT_NUMBER);
    if ((unsigned)report > REPORT_SCORE || report == REPORT_NONE) return;
    if (report == REPORT_PROJECTS) {
        reportwin_reset(rw);
        game_reportwin_draw[REPORT_PROJECTS](rw);
        graphic_win_soft_update_2(&rw->win);
        return;
    }
    redraw(rw);
}

static __attribute__((unused)) void UI_THIS reportwin_on_scrolled(struct game_reportwin *rw, int id, int pos) {
    (void)id;
    scrolled(rw, pos);
}

static __attribute__((unused)) void UI_THIS reportwin_on_scrolling(struct game_reportwin *rw, int id, int pos) {
    (void)id;
    scrolled(rw, pos);
}

// The mouse's moves and leaving do nothing.
static void UI_THIS reportwin_on_mouse_move(struct game_reportwin *rw, int x, int y) { (void)rw, (void)x, (void)y; }
static void UI_THIS reportwin_on_mouse_leave(struct game_reportwin *rw, int x, int y) { (void)rw, (void)x, (void)y; }

// ---- Hooks -------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec  // push ebp; mov ebp, esp
#define SEH_PROLOGUE PROLOGUE, 0x6a, 0xff  // push -1 (the exception frame's)
#define RET8 0xc2, 0x08, 0x00, 0x90, 0x90

// Each hooked entry was switched on after a planted wrong value in it changed a snap (init, reset, on_redraw, the mouse's
// two, set_scroll, on_scrolled, on_scrolling, show, the constructor, and the three reports' drawing). NOT hooked: hide
// (leaving ReportIf's sub interface in place changed no snap of reportwin_score.scene, as in the round before), and the
// destructor, the scalar deleting destructor and the delete operator (run as the game exits, after a scene's last snap).
static const struct hook reportwin_hooks[] = {
    UI_HOOK(0x496960, reportwin_init, 0x56, 0x8b, 0xf1, 0x57, 0xb9, 0x10, 0x00, 0x00, 0x00),  // push esi; mov esi, ecx; push edi; mov ecx, 0x10
    UI_HOOK(0x496bb0, reportwin_reset, 0x53, 0x56, 0x8b, 0xf1, 0x57, 0xbb, 0x07, 0x00, 0x00, 0x00),  // push ebx; push esi; mov esi, ecx; push edi; mov ebx, 7
    UI_HOOK_CALL(0x496d00, reportwin_on_redraw, 0x56, 0x57, 0x8b, 0xf1, 0xe8, 0xa7, 0xfe, 0xff, 0xff),  // push esi; push edi; mov esi, ecx; call reset
    UI_HOOK(0x4980f0, reportwin_on_mouse_move, RET8),
    UI_HOOK(0x498100, reportwin_on_mouse_leave, RET8),
    UI_HOOK(0x498110, reportwin_set_scroll, PROLOGUE, 0x8b, 0x45, 0x08),
    UI_HOOK(0x498180, reportwin_on_scrolled, PROLOGUE, 0x8b, 0x45, 0x0c),
    UI_HOOK(0x498200, reportwin_on_scrolling, PROLOGUE, 0x8b, 0x45, 0x0c),
    UI_HOOK_CALL(0x4a5f00, reportwin_show, 0xe8, 0x8b, 0x1f, 0x15, 0x00),  // call win_is_visible
    // NOT HOOKED (see above): UI_HOOK_CALL(0x4a5f20, reportwin_hide, 0xe8, 0x6b, 0x1f, 0x15, 0x00),
    // UI_HOOK(0x4ad3b0, reportwin_dtor, SEH_PROLOGUE, 0x68, 0xe4, 0x92, 0x65, 0x00),
    UI_HOOK(0x49eb10, reportwin_draw_projects, PROLOGUE, 0x83, 0xec, 0x40),  // sub esp, 0x40
    UI_HOOK(0x4a08e0, reportwin_draw_security, PROLOGUE, 0x81, 0xec, 0x38, 0x01, 0x00, 0x00),  // sub esp, 0x138
    UI_HOOK(0x4a1140, reportwin_draw_score, PROLOGUE, 0x81, 0xec, 0x80, 0x01, 0x00, 0x00),  // sub esp, 0x180
    UI_HOOK(0x4ad6b0, reportwin_ctor, SEH_PROLOGUE, 0x68, 0x0f, 0x94, 0x65, 0x00),
    // UI_HOOK_CALL(0x4ad840, reportwin_scalar_dtor, PROLOGUE, 0x56, 0x8b, 0xf1, 0xe8, 0x65, 0xfb, 0xff, 0xff),
    // UI_HOOK(0x4ad870, reportwin_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),  // sub ecx, 0x444 (then a jump to the scalar destructor)
};

// Proved by plants: the constructor, on_redraw, on_mouse_move, on_mouse_leave, set_scroll (the round before); init (the
// frame 6 lower: reportwin_score.scene from "labs"), reset (the outer frame left out: from "labs"), show (the sub
// interface not set: from "labs"), on_scrolled and on_scrolling (the position one more: rw_scroll in reportwin_hand.scene
// at "scrolled" and "scrolling"), draw_score (the total one more: reportwin_score_states.scene from "score"),
// draw_projects (boxes 4 wider: reportwin_projects.scene from "projects") and draw_security (the rows' text 2 px lower:
// reportwin_security.scene from "military").
struct hook_module reportwin_module = {"reportwin", reportwin_hooks, UI_HOOK_COUNT(reportwin_hooks), NULL, NULL, -1};
