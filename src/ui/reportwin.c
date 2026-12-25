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
// secret projects, military, base operations, energy, labs, orbital and intelligence reports are rebuilt here
// (draw_score, draw_projects, draw_security, draw_ops, draw_energy, draw_labs with labs_line, draw_sat with sat_anim,
// draw_intel, each checked by its own scene: reportwin_score_states, reportwin_projects, reportwin_security,
// reportwin_ops, reportwin_energy, reportwin_labs, reportwin_sat, reportwin_intel), called from the redraw through the
// game's addresses (game_reportwin_draw) as the original calls them. So are the event handlers: the keys
// (reportwin_keys.scene), the buttons' clicks and passing over, the button groups' clicks and the double click (the
// ops, labs and energy scenes), the left and right clicks with the base operations report's menu
// (reportwin_ops_clicks, reportwin_security_clicks and reportwin_open.scene), and the orbital report's satellite attack
// (its dialog, start_attack and the explosion's frames, exp_anim) and the scenario editor's satellite counts
// (reportwin_open.scene). A function is hooked only once a planted wrong value in it has changed a snap of a scene; see
// the hook table for what is not.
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
#include "../engine/buffer.h"
#include "../engine/bufdraw.h"
#include "../engine/button.h"
#include "../engine/dialog.h"
#include "../engine/faction.h"
#include "../engine/council.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/score.h"
#include "../engine/scroll.h"
#include "../engine/sprite.h"
#include "../engine/tech.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/veh.h"
#include "../engine/win.h"
#include "prodpicker.h"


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

int reportwin_ops_rows(int body_top, int body_bottom, int step) { return (body_bottom - body_top - 6) / step; }
int reportwin_ops_spacing(int span, int count, int full) {
    if (count <= 1) return full;
    int step = span / (count - 1);
    return step < 1 ? 1 : step > full ? full : step;
}
int reportwin_ops_turns(int total, int stored, int surplus) {
    if (total <= stored) return 0;
    int div = surplus < 1 ? 1 : surplus > 99999 ? 99999 : surplus;
    int turns = (surplus + total - stored - 1) / div;
    return turns < 0 ? 0 : turns > 999999 ? 999999 : turns;
}

const int16_t reportwin_ops_labels[8] = {0x28, 0x29, 0x39, 0x2ab, 0x2ac, 0x2ad, 0x3f, 0x2ae};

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

// ---- The labs report ----------------------------------------------------------------------------------

enum {
    LABS_MODES = 0x7ae778,         // the main interface's stack of sub interface modes, indexed by LABS_MODE_TOP
    LABS_MODE_TOP = 0x7d392c,
    LABS_MODE_DATALINKS = 8,       // the Datalinks' labs page: the same drawing, into the Datalinks window
    LABS_DL_WIN = 0x703ea0,        // the Datalinks window (its Buffer is at +0x444, = 0x7042e4)
    LABS_DL_RECT = 0x714244,       // its rectangle as four words: left, top, right, bottom
    LABS_FLAGS = 0x9a64c0,         // game flags byte
    LABS_STATE = 0x9a649c,         // game state word
    LABS_TURN = 0x9a64d4,
    LABS_RATE_NOW = 0x749ae0,      // energy_compute's output: labs a turn
    LABS_SURPLUS = 0x749ae4,       // energy_compute's second output
    LABS_NAME_ID = 0x7591a4, LABS_NAME_KIND = 0x7591a8,  // globals the chassis, weapon and armour lists write
    LABS_FONT_FIGURES = 0x8a40d4,  // a struct font * (the same variable as the original's)
    LABS_BUTTON_FONT = 0x6e84b4,   // a struct font itself (passed by address)
    LABS_DL_FONT_A = 0x7141ac, LABS_DL_FONT_B = 0x714184,  // the Datalinks' two fonts (structs themselves)
    LABS_ARROW = 0x75afd0,         // arrow sprites 44 bytes each: +0 plain, +88 highlighted
    LABS_CAT_NAME = 0x94b4a4,      // 8 bytes a category: the word at +0 is its name's string
    LABS_SCREEN_W = 0x9b7b1c, LABS_FULL_W = 0x320,
};
// Frames (box_sprite's last argument).
enum {
    LABS_FRAME_BOX = 0x78d5a0, LABS_FRAME_HILITE = 0x78d5f0, LABS_FRAME_NOTE = 0x78d550, LABS_FRAME_INNER = 0x78d528,
    LABS_FRAME_BTN_0 = 0x78d960, LABS_FRAME_BTN_1 = 0x78d988, LABS_FRAME_BTN_2 = 0x78d9b0,
};
// The bar's frames by category 0..3 (a category above 3 draws nothing): the empty look, then the filled one.
static const uint32_t labs_frame_empty[4] = {0x78db18, 0x78db90, 0x78dc08, 0x78dc80};
static const uint32_t labs_frame_full[4] = {0x78dac8, 0x78db40, 0x78dbb8, 0x78dc30};
// Texts (by address).
enum {
    LABS_T_BR_OPEN = 0x686f5c, LABS_T_BR_CLOSE = 0x686f60, LABS_T_BR_OPEN_2 = 0x686f64, LABS_T_BR_CLOSE_2 = 0x686f68,
    LABS_T_BR_OPEN_3 = 0x686f6c, LABS_T_BR_CLOSE_3 = 0x686f70, LABS_T_BR_CLOSE_4 = 0x686f74,
    LABS_T_DISCOV = 0x686f78, LABS_T_NEXTDISCOV = 0x686f80,
    LABS_T_SEL_OPEN = 0x686f8c, LABS_T_SEL_CLOSE = 0x686f90, LABS_T_CAT_OPEN = 0x686f94, LABS_T_CAT_CLOSE = 0x686f98,
    LABS_T_COMMA = 0x682e90, LABS_T_COLON = 0x682e94, LABS_T_CLOSE = 0x682e98, LABS_T_OPEN = 0x682e9c, LABS_T_SPACE = 0x682820,
    LABS_T_LINK = 0x683544, LABS_T_EQ = 0x683540, LABS_T_GT = 0x68353c,
};
// The tables the nine lists read (all in game memory).
enum {
    LABS_TERRAIN = 0x9527f8, LABS_TERRAIN_END = 0x952828,       // 4 of 12 bytes: the name's string, ..., a word at +8 = the tech
    LABS_CHASSIS = 0x94a330, LABS_CHASSIS_END = 0x94a840,       // 9 of 0x90: name string, half at +0x8e = tech, byte at +0x48
    LABS_WEAPON = 0x94ae60, LABS_WEAPON_END = 0x94b000,         // 26 of 0x10: name string, half at +0xc = tech, bytes +8, +0xa
    LABS_ARMOUR = 0x94f278, LABS_ARMOUR_END = 0x94f358,         // 14 of 0x10: name string, half at +0xc = tech, byte +8
    LABS_ABILITY = 0x9ab538, LABS_ABILITY_END = 0x9ab864,       // 29 of 0x1c: name string, half at +0x18 = tech
    LABS_DESIGN = 0x9ab868, LABS_DESIGN_END = 0x9ac568,         // 64 of 0x34: the name inline, byte +0x30 bit 0, half +0x32 = tech
    LABS_FACILITY = 0x9a4bb0, LABS_FACILITY_END = 0x9a64a0,     // 0x30 apart: the entry's pointer p: name string at p-0x18, techs at p-4 and p
    LABS_FACILITY_SPLIT = 0x9a58a0,                             // from here on the entries are projects (link kind 0xb)
    LABS_FLAGS_A = 0x94b014, LABS_FLAGS_A_END = 0x94b364,       // 4 rows of 0xd4 bytes, 4 entries of 4 each: name string at p, tech at p-0x10
    LABS_FLAGS_A_ROW = 0xd4,
    LABS_SPECIAL = 0x946020, LABS_SPECIAL_END = 0x9460e4,       // 7 of 0x1c: name string at +0, tech word at +8
};

#define LABS_N(rw) ((int32_t *)((uint8_t *)(rw) + 0x594c))           // ReportWin's ten layout numbers (the pad 0x594c..0x5974)
#define LABS_TEXT_W(rw) (*(int32_t *)((uint8_t *)(rw) + 0x59a8))    // the text column's width (the pad word at 0x59a8)
#define LABS_SELECTED(rw) (*(int32_t *)((uint8_t *)(rw) + 0xfab8))  // the selected tech: the word at 0x885f30, past the object
#define LABS_ACCUM(fac) (*(int32_t *)((uint8_t *)&game_factions[fac] + 0x3c8))  // labs gathered for the tech being researched

static int32_t labs_s16(uint32_t addr) { return *(int16_t *)game_at(addr); }
static void labs_set(uint32_t addr, int32_t v) { *(int32_t *)game_at(addr) = v; }
static int32_t labs_u8(uint32_t addr) { return *(uint8_t *)game_at(addr); }
static int32_t labs_s8(uint32_t addr) { return *(int8_t *)game_at(addr); }
static char *labs_str(uint32_t addr) { return game_strings_get(game_strings, *(char **)game_at(addr)); }  // a name the table holds as a string
static void labs_cat(const char *s) { strcat(game_str_buffer, s); }
static void labs_cat_t(uint32_t addr) { strcat(game_str_buffer, (char *)game_at(addr)); }
static void labs_cat_num(int v) {
    char num[16];
    snprintf(num, sizeof num, "%d", v);
    strcat(game_str_buffer, num);
}
static void labs_upper(void) { (*game_char_upper)(game_str_buffer); }
static struct game_sprite *labs_icon(int tech) { return (struct game_sprite *)(game_tech_sprites + (intptr_t)tech * 44); }
static int32_t *labs_preq(int tech) { return (int32_t *)((uint8_t *)game_tech + (intptr_t)tech * 44 + 0x24); }  // preq1, preq2 (tech may be -1)
static void labs_grow(struct ui_rect *r, int d) { r->left -= d, r->top -= d, r->right += d, r->bottom += d; }

// The Datalinks' link around a name: "$LINK<name=ID>", ID being the kind times 10000 plus the id (what 0x42a080 writes:
// a pure itoa of that, read from its disassembly). Outside the Datalinks the name stands alone.
static void labs_name(int dl, const char *name, int kind, int id) {
    if (!dl) {
        labs_cat(name);
        return;
    }
    char out[16];
    snprintf(out, sizeof out, "%d", kind * 10000 + id);
    labs_cat_t(LABS_T_LINK);
    labs_cat(name);
    labs_cat_t(LABS_T_EQ);
    labs_cat(out);
    labs_cat_t(LABS_T_GT);
}

// What the nine lists share: the Buffer, the pass (0 only measures, fa24[0] gathers the height; 1 draws), and where the
// text goes (pass 1: tx is the left, ty the running top).
struct labs_ctx {
    struct game_reportwin *rw;
    struct game_buffer *buf;
    int dl, pass, tx, ty;
};

// An entry opens with the label and ": " when the text is empty, else with ", ".
static void labs_lead(int label) {
    if (game_str_buffer[0] == 0) {
        labs_cat(game_label(label));
        labs_cat_t(LABS_T_COLON);
    } else {
        labs_cat_t(LABS_T_COMMA);
    }
}
// The text so far is written (pass 1: wrapped from the left + 3 down from ty) or only measured (pass 0).
static void labs_flush(struct labs_ctx *c) {
    int w = LABS_TEXT_W(c->rw) - 6;
    if (c->pass) c->ty = buffer_wrap_3(c->buf, game_str_buffer, c->tx + 3, c->ty, w);
    else c->rw->fa24[0] += buffer_wrap_height(c->buf, game_str_buffer, w);
}
// What ends each of the first seven lists: flushed when there is any text, then emptied.
static void labs_end_list(struct labs_ctx *c) {
    if (game_str_buffer[0]) labs_flush(c);
    game_str_buffer[0] = 0;
}

// A prerequisite's or dependent's button, made in slot `btn` of the window's tab buttons: the tech's name in capitals,
// drawn in the report's button frames, in the "have it" colour when the faction has the tech, and a box 3 round it in
// the window's Buffer.
static void labs_tech_button(struct game_reportwin *rw, struct game_flat_button *btn, uint8_t *win, int id, int tech, int x,
                             int y, int fac) {
    game_str_buffer[0] = 0;
    say_tech(game_str_buffer, tech, 0);
    labs_upper();
    game_base_button_init(btn, game_str_buffer, id, x, y, rw->cell_w, rw->cell_h, win, 0);
    buffer_set_font((struct game_buffer *)((uint8_t *)btn + 0x444), game_at(LABS_BUTTON_FONT), NULL, NULL, NULL);
    redraw(btn);
    if (has_tech(tech, fac)) button_set_text_color(&btn->base, 0xff, -1, 1, 1);
    btn->frame[0] = game_at(LABS_FRAME_BTN_0);
    btn->frame[1] = game_at(LABS_FRAME_BTN_1);
    btn->frame[2] = game_at(LABS_FRAME_BTN_2);
    redraw(btn);
    struct ui_rect r = {x - 3, y - 3, 0, 0};
    r.right = rw->cell_w + r.left + 6;
    r.bottom = rw->cell_h + r.top + 6;
    buffer_box_sprite((struct game_buffer *)(win + 0x444), (const int32_t *)&r, game_at(LABS_FRAME_BOX));
}

static void UI_THIS labs_line(struct game_reportwin *rw, int a1, int a2, int a3, int a4, int a5, int a6, int a7);

// ReportWin's labs report (F2), also drawn into the Datalinks window (mode 8: then no research heading, only the tree and
// the lists, in the Datalinks' fonts and colours, the names as links).
//  * The research heading (report only): box A (frame 0x78d5a0) the width of the window and 0x46 tall, holding on a small
//    box B (frame 0x78d550) the word "[RESEARCH  ]" (label 0x95), then the tech being researched in capitals with its
//    category's name and depth in the category's colour ("[EXPLORE 5"), the tech's icon at the left in the category's
//    colour; the whole box A is one hot spot (id 0x29a). Under it a bar D (the category's frame): the empty look, then the
//    labs gathered over the cost (accumulated / tech_rate) in the filled look, then the stretch the labs a turn add, drawn
//    as a ghost (the framed bar clipped to it and grown 7 each side); then the line "DISCOV" (the surplus) and
//    "NEXTDISCOV" (turns left and the year of that turn). When the game is blind (flag 0x80 clear and state 0x200 set) box
//    B shows label 0x2b1 centred instead, and there is no hot spot.
//  * The layout numbers n[0..9] in ReportWin's pad: three columns (n[0] the prerequisites', n[1] the middle's, n[2] the
//    dependents') and rows (n[3] the middle row, n[4], n[5] above and below it, n[6..9] four rows for four dependents).
//  * The tree around the selected tech (the word at 0x885f30): up to two prerequisites at the left (buttons 1 and 2, ids
//    0x379 and 0x37a), and up to four techs that need it at the right (buttons 3 to 6, ids 0x37b on), each joined by
//    labs_line's elbow lines.
//  * The selected tech's text in the middle column, in two passes (pass 0 measures into fa24[0], pass 1 draws it centred
//    down the column in a framed box): its name, its category and depth, its icon, then nine lists of what it allows.
// Quirks kept: box B's bottom and bar D's top are literal rows 0x2f and 0x31 (not relative to the window); D's right and
// bottom in the Datalinks are the width and height less 6 (the origin was not added); the dependents' fifth slot (pick[4])
// is stored over a dead rectangle in the original and never read; one prerequisite, with the other -2 (disabled), is
// drawn as a single prerequisite from the first (even when that is -2); the 8th and 9th lists write after every entry and
// keep the text, so earlier entries are written again; x and y end as the mouse position the last tab button reported
// (not the window's); [win+0x454] (the Buffer's word at +0x10) is 0xa while the Datalinks' lists are written and 0 after,
// in the report as well (it writes 0 to ReportWin's own Buffer at that place).
static void UI_THIS reportwin_draw_labs(struct game_reportwin *rw) {
    int fac = word(SCORE_FACTION);
    int dl = word(LABS_MODES + 4 * word(LABS_MODE_TOP)) == LABS_MODE_DATALINKS;
    int32_t pick[5] = {-1, -1, -1, -1, -1};
    int32_t *n = LABS_N(rw);
    int32_t *fa = rw->fa24;
    struct ui_rect ra = {0}, rb = {0}, rc = {0}, rd = {0};
    uint8_t *win;
    int tx = 0, ty = 0, accum = 0, rate = 0;

    if (dl) {
        win = game_at(LABS_DL_WIN);
        buffer_set_text_color_hyper((struct game_buffer *)(win + 0x444), 0xfe, -1, 1, 1);
        int L = word(LABS_DL_RECT), T = word(LABS_DL_RECT + 4), R = word(LABS_DL_RECT + 8), B = word(LABS_DL_RECT + 12);
        rw->cell_w = 0x96;
        rw->cell_h = 0x28;
        LABS_TEXT_W(rw) = 0xaa;
        ra = (struct ui_rect){L + 3, T + 3, R - 3, T + 0x17};
        rd = (struct ui_rect){L + 6, T + 6, (R - L) - 6, (B - T) - 6};
        fa[2] = T + 0x21;
        fa[1] = ((R - L) - 0xb0) / 2 + L + 3;
        fa[3] = fa[1] + 0xaa;
        fa[4] = fa[2] + 0xf0;
    } else {
        win = (uint8_t *)rw;
        struct game_buffer *b = &rw->buf;
        int x = rw->x, y = rw->y, w = rw->w;
        rw->cell_w = 0xbe;
        LABS_TEXT_W(rw) = 0xbe;
        rw->cell_h = 0x28;
        ra = (struct ui_rect){x, y, x + w, y + 0x46};
        rb = (struct ui_rect){x + 0x46, y + 3, x + w - 3, 0x2f};
        rd = (struct ui_rect){x + 0x46, 0x31, x + w - 3, y + 0x43};
        fa[2] = y + 0x63 + (word(SMALL_SCREEN) ? 0x62 : 0);
        fa[1] = (w - 0xbe) / 2 + x;
        fa[3] = fa[1] + 0xbe;
        fa[4] = fa[2] + 0xae;

        game_energy_compute(fac, 0);
        rate = tech_rate(fac);
        accum = LABS_ACCUM(fac);
        tx = rb.left + 3;
        ty = rb.top + 5;
        buffer_set_text_color3(b, 0xe1, -1, 1, 1);
        game_str_buffer[0] = 0;
        labs_cat_t(LABS_T_BR_OPEN);
        buffer_box_sprite(b, (const int32_t *)&ra, game_at(LABS_FRAME_BOX));
        int blind = !(labs_u8(LABS_FLAGS) & 0x80) && (word(LABS_STATE) & 0x200);
        int rid = game_factions[fac].tech_research_id;
        if (blind) {
            rb.left = ra.left + 3;
            tx = rb.left + 5;
            buffer_box_sprite(b, (const int32_t *)&rb, game_at(LABS_FRAME_NOTE));
            labs_cat(game_label(0x2b1));
            labs_cat_t(LABS_T_BR_CLOSE_4);
            buffer_write_cent_l_5(b, game_str_buffer, tx, ty, rb.right - rb.left, (int)strlen(game_str_buffer));
            rd.left = ra.left + 3;
        } else {
            if (rid >= 0) {
                struct game_sprite *icon = labs_icon(rid);
                sprite_draw_mono(icon, b, icon->key, x + 3, y + 3, game_mandate_color(tech_category(rid)), 0x40, icon->full_w);
            }
            buffer_box_sprite(b, (const int32_t *)&rb, game_at(LABS_FRAME_NOTE));
            labs_cat(game_label(0x95));
            labs_cat_t(LABS_T_SPACE);
            labs_cat_t(LABS_T_SPACE);
            labs_cat_t(LABS_T_BR_CLOSE);
            tx = buffer_write_l_3(b, game_str_buffer, tx, ty, (int)strlen(game_str_buffer));
            game_str_buffer[0] = 0;
            labs_cat_t(LABS_T_BR_OPEN_2);
            say_tech(game_str_buffer, rid, 0);
            labs_upper();
            if (rid == 0x58) {
                labs_cat_t(LABS_T_SPACE);
                labs_cat_num(game_factions[fac].transcendent_techs + 1);
            } else if (rid >= 0) {
                labs_cat_t(LABS_T_BR_CLOSE_2);
                labs_upper();
                tx = buffer_write_l_3(b, game_str_buffer, tx, ty, (int)strlen(game_str_buffer)) + 0xf;
                game_str_buffer[0] = 0;
                buffer_set_text_color3(b, game_mandate_color(tech_category(rid)), -1, 1, 1);
                labs_cat_t(LABS_T_BR_OPEN_3);
                labs_cat(game_strings_get(game_strings, *(char **)game_at(LABS_CAT_NAME + 8 * tech_category(rid))));
                labs_cat_t(LABS_T_SPACE);
                labs_cat_num(tech_recurse(rid, 0));
            }
            spot_kill_type(&rw->spot, 0);
            spot_add(&rw->spot, 0x29a, 0, ra.left, ra.top, ra.right - ra.left, ra.bottom - ra.top);
            // (the remaining text of the line is "]" and goes out from the left of box B at its top)
            labs_cat_t(LABS_T_BR_CLOSE_3);
            buffer_write_l_3(b, game_str_buffer, tx, ty, (int)strlen(game_str_buffer));
            tx = rb.left + 3;
            ty = rb.top + 5;
        }
        // (the text's row for the "DISCOV" lines is a line and 3 below the heading's: the original keeps it in [ebp-8])
        ty += rw->line_h + 3;

        // Bar D: the empty look, the part done, the part the labs a turn add.
        if ((unsigned)tech_category(rid) <= 3) buffer_box_sprite(b, (const int32_t *)&rd, game_at(labs_frame_empty[tech_category(rid)]));
        int old_left = rd.left, old_right = rd.right;
        int p = (old_right - old_left) * accum / rate + old_left;
        if (p < old_left || old_right < old_left) rd.right = old_left;
        else if (!(p > old_right)) rd.right = p;
        buffer_set_clip(b, (const int32_t *)&rd);
        int prog = rd.right;
        rd.right = old_right;
        if ((unsigned)tech_category(rid) <= 3) buffer_box_sprite(b, (const int32_t *)&rd, game_at(labs_frame_full[tech_category(rid)]));
        buffer_set_clip(b, b->full);
        rd.left = prog;
        rd.right = prog;
        int proj = ((old_right - old_left) * word(LABS_RATE_NOW) / 100) / rate + prog;
        if (!(proj < prog) && !(old_right < prog)) rd.right = proj > old_right ? old_right : proj;
        buffer_set_clip(b, (const int32_t *)&rd);
        labs_grow(&rd, 7);
        if ((unsigned)tech_category(rid) <= 3) buffer_box_sprite(b, (const int32_t *)&rd, game_at(labs_frame_full[tech_category(rid)]));
        labs_grow(&rd, -7);
        buffer_set_clip(b, b->full);
        rd.left += 1, rd.right -= 1, rd.top += 1, rd.bottom -= 1;
        buffer_set_clip(b, (const int32_t *)&rd);
        labs_grow(&rd, 7);
        if ((unsigned)tech_category(rid) <= 3) buffer_box_sprite(b, (const int32_t *)&rd, game_at(labs_frame_empty[tech_category(rid)]));
        labs_grow(&rd, -7);
        buffer_set_clip(b, b->full);

        // "DISCOV" (the surplus) and "NEXTDISCOV" (turns left and the year).
        buffer_set_text_color3(b, 0xe1, -1, 1, 1);
        game_parse_num(0, word(LABS_SURPLUS));
        game_parse_it(*game_script_file, game_at(LABS_T_DISCOV));
        tx = buffer_write_l_3(b, game_str_buffer, tx, ty, (int)strlen(game_str_buffer)) + 4;
        int turns;
        if (word(LABS_RATE_NOW) == 0) {
            turns = 9999;
        } else {
            int left = rate - accum;
            left = left < 0 ? 0 : left > 99999999 ? 99999999 : left;
            turns = (word(LABS_RATE_NOW) + left * 100 - 1) / word(LABS_RATE_NOW);
        }
        game_parse_num(0, turns);
        game_parse_num(1, game_year(turns + word(LABS_TURN)));
        game_parse_it(*game_script_file, game_at(LABS_T_NEXTDISCOV));
        buffer_write_l_3(b, game_str_buffer, tx, ty, (int)strlen(game_str_buffer));
    }

    // ---- The layout (both) ----
    struct game_buffer *buf = (struct game_buffer *)(win + 0x444);
    int sel = LABS_SELECTED(rw);
    int ynext = rw->line_h + ra.bottom + 0xf;
    int cw = rw->cell_w, ch = rw->cell_h;
    rw->h = rw->frame.bottom - ynext - 0x1e;
    rw->w = ra.right - ra.left;
    int ymid;
    if (!dl) {
        ymid = (rw->h - ch) / 2 + ynext;
    } else {
        if (word(LABS_SCREEN_W) != LABS_FULL_W) rw->h -= 0xc8;
        ymid = (rw->h - ch) / 2 + ynext;
        if (word(LABS_SCREEN_W) != LABS_FULL_W) rw->h += 0xc8;
    }
    n[3] = ymid;
    n[4] = ymid - ch - 0x10;
    n[5] = ymid + ch + 0x10;
    for (int i = 0; i < 3; i++) {
        int s = ch + 0x10;
        n[6 + i] = (i - 1) * s - s / 2 + n[3];
        n[i] = ((rw->w - cw) * i) / 2 - 5 * i + ra.left + 5;
    }
    n[1] = fa[1];
    n[9] = 2 * (ch + 0x10) - (ch + 0x10) / 2 + n[3];

    // The techs that need the selected one (up to five are found; the sixth stops the search).
    int k = 0;
    for (int j = 0; j < 0xb2; j++) {
        if (k > 4) break;
        if (labs_preq(j >> 1)[j & 1] == sel) pick[k++] = j >> 1;
    }

    // The prerequisites, at the left.
    int p1 = labs_preq(sel)[0], p2 = labs_preq(sel)[1];
    if (p1 >= 0 && p2 >= 0) {
        labs_line(rw, fa[1], n[3], n[0], n[7], cw, ch, 0);
        labs_tech_button(rw, &rw->tab[1], win, 0x379, p1, n[0], n[7], fac);
        labs_line(rw, n[1], n[3], n[0], n[8], cw, ch, 0);
        labs_tech_button(rw, &rw->tab[2], win, 0x37a, p2, n[0], n[8], fac);
    } else if (p1 + 1 != 0) {
        labs_line(rw, fa[1], n[3], n[0], n[3], cw, ch, 0);
        labs_tech_button(rw, &rw->tab[1], win, 0x379, p1, n[0], n[3], fac);
    }

    // The dependents, at the right: one on the middle row, two on rows 7 and 8, three on rows 4, 3 and 5, four on 6 to 9.
    if (k > 4) k = 4;
    for (int j = 0; j < k; j++) {
        int y;
        if (k == 1) y = n[3];
        else if (k == 2) y = n[7 + j];
        else if (k == 3) y = n[j == 0 ? 4 : j == 1 ? 3 : 5];
        else y = n[6 + j];
        labs_line(rw, n[2], y, n[1], n[3], cw, ch, 0);
        labs_tech_button(rw, &rw->tab[3 + j], win, 0x37b + j, pick[j], n[2], y, fac);
    }

    // The selected tech's text, in two passes.
    struct labs_ctx c = {rw, buf, dl, 0, 0, 0};
    fa[0] = 0;
    for (int pass = 0; pass < 2; pass++) {
        c.pass = pass;
        int tw = LABS_TEXT_W(rw);
        struct font *f = font_in(LABS_FONT_FIGURES);
        buffer_set_font(buf, f, f, f, NULL);
        buffer_set_text_color3(buf, has_tech(sel, fac) ? 0xff : 0xe1, -1, 1, 1);
        game_str_buffer[0] = 0;
        labs_cat_t(LABS_T_SEL_OPEN);
        say_tech(game_str_buffer, sel, 0);
        labs_upper();
        labs_cat_t(LABS_T_SEL_CLOSE);
        if (pass) {
            int x = fa[1];
            int half = (fa[4] + fa[2] - fa[0]) / 2;
            c.tx = x;
            rc = (struct ui_rect){x - 3, half - 9, tw + x + 3, fa[0] + half + 6};
            buffer_box_sprite(buf, (const int32_t *)&rc, game_at(LABS_FRAME_BOX));
            rc.left += 3, rc.right -= 3, rc.top += 3, rc.bottom -= 3;
            buffer_box_sprite(buf, (const int32_t *)&rc, game_at(LABS_FRAME_INNER));
            c.ty = buffer_wrap_cent_4(buf, game_str_buffer, x + 3, half, tw - 6);
        } else {
            fa[0] += buffer_wrap_height(buf, game_str_buffer, tw - 6);
        }
        f = font_in(FONT_BOLD);
        buffer_set_font(buf, f, f, f, NULL);
        buffer_set_text_color3(buf, game_mandate_color(tech_category(sel)), -1, 1, 1);
        game_str_buffer[0] = 0;
        labs_cat_t(LABS_T_CAT_OPEN);
        labs_cat(game_label(tech_category(sel) + 0x209));
        labs_cat_t(LABS_T_SPACE);
        labs_cat_num(tech_recurse(sel, 0));
        labs_cat_t(LABS_T_CAT_CLOSE);
        if (pass) c.ty = buffer_wrap_cent_4(buf, game_str_buffer, c.tx + 3, c.ty, tw - 6);  // (the original adds line_h and takes it off again)
        else fa[0] += buffer_wrap_height(buf, game_str_buffer, tw - 6) + rw->line_h;
        if (pass) {
            struct game_sprite *icon = labs_icon(sel);
            int full_w = icon->full_w;
            sprite_draw_mono(icon, buf, icon->key, (tw - 0x34) / 2 + c.tx + 3, c.ty + 3, game_mandate_color(tech_category(sel)), 0x32,
                             full_w);
            c.ty += 0x3a;
        } else {
            fa[0] += 0x3a - rw->line_h;
        }
        if (sel + 1 == 0) continue;

        if (!dl) {
            buffer_set_text_color(buf, 0xe1, -1, 1, 1);
            buffer_set_text_color2(buf, 0xe1, -1, 1, 1);
        } else {
            *(int32_t *)(win + 0x454) = 0xa;
            buffer_set_font(buf, game_at(LABS_DL_FONT_A), NULL, NULL, game_at(LABS_DL_FONT_B));
            buffer_set_text_color(buf, 0x99, -1, 1, 1);
            buffer_set_text_color_hyper(buf, 0x96, -1, 1, 1);
        }
        game_str_buffer[0] = 0;

        // 1. Terrain improvements.
        for (int i = 0; i < 4; i++) {
            uint32_t a = LABS_TERRAIN + 12 * i;
            if (labs_s16(a + 8) != sel) continue;
            labs_lead(0x8d);
            labs_name(dl, labs_str(a), 5, i + 1);
        }
        labs_end_list(&c);
        // 2. Chassis: each followed by its speed in brackets; the two globals the game's help reads are set.
        for (int i = 0; i < 9; i++) {
            uint32_t a = LABS_CHASSIS + 0x90 * i;
            if (labs_s16(a + 0x8e) != sel) continue;
            labs_lead(0x48);
            labs_name(dl, labs_str(a), 4, i);
            labs_set(LABS_NAME_KIND, 0x62);
            labs_set(LABS_NAME_ID, *(int32_t *)game_at(a));
            labs_cat_t(LABS_T_SPACE);
            labs_cat_t(LABS_T_OPEN);
            labs_cat_num(labs_u8(a + 0x48));
            labs_cat_t(LABS_T_CLOSE);
        }
        labs_end_list(&c);
        // 3. Weapons: "(attack)", or label 0xc4 for a negative one, or label 0x80 for a weapon of the third kind and up.
        for (int i = 0; i < 26; i++) {
            uint32_t a = LABS_WEAPON + 0x10 * i;
            if (labs_s16(a + 0xc) != sel) continue;
            labs_lead(0x49);
            labs_name(dl, labs_str(a), 6, i);
            labs_set(LABS_NAME_KIND, 0x63);
            labs_set(LABS_NAME_ID, *(int32_t *)game_at(a));
            labs_cat_t(LABS_T_SPACE);
            labs_cat_t(LABS_T_OPEN);
            int v = labs_s8(a + 8);
            if (v < 0) labs_cat(game_label(0xc4));
            else if (labs_u8(a + 0xa) < 3) labs_cat_num(v);
            else labs_cat(game_label(0x80));
            labs_cat_t(LABS_T_CLOSE);
        }
        labs_end_list(&c);
        // 4. Armour: "(defence)" or label 0xc4 for a negative one.
        for (int i = 0; i < 14; i++) {
            uint32_t a = LABS_ARMOUR + 0x10 * i;
            if (labs_s16(a + 0xc) != sel) continue;
            labs_lead(0x4a);
            labs_name(dl, labs_str(a), 7, i);
            labs_set(LABS_NAME_KIND, 0x64);
            labs_set(LABS_NAME_ID, *(int32_t *)game_at(a));
            labs_cat_t(LABS_T_SPACE);
            labs_cat_t(LABS_T_OPEN);
            int v = labs_s8(a + 8);
            if (v < 0) labs_cat(game_label(0xc4));
            else labs_cat_num(v);
            labs_cat_t(LABS_T_CLOSE);
        }
        labs_end_list(&c);
        // 5. Abilities.
        for (int i = 0; i < 29; i++) {
            uint32_t a = LABS_ABILITY + 0x1c * i;
            if (labs_s16(a + 0x18) != sel) continue;
            labs_lead(0x4b);
            labs_name(dl, labs_str(a), 8, i);
        }
        labs_end_list(&c);
        // 6. Unit designs (the name sits in the record).
        for (int i = 0; i < 64; i++) {
            uint32_t a = LABS_DESIGN + 0x34 * i;
            if (!(labs_u8(a + 0x30) & 1) || labs_s16(a + 0x32) != sel) continue;
            labs_lead(0xc6);
            labs_name(dl, (char *)game_at(a), 3, i);
        }
        labs_end_list(&c);
        // 7. Facilities (kind 0xa) then secret projects (0xb), numbered from 1; "(" opens when the tech is the one the
        // entry needs to be built (the word at p), and " label 0x137)" closes it.
        for (uint32_t p = LABS_FACILITY, i = 1; p < LABS_FACILITY_END; p += 0x30, i++) {
            int32_t before = *(int32_t *)game_at(p - 4), now = *(int32_t *)game_at(p);
            if (before != sel && now != sel) continue;
            labs_lead(0x44);
            if (now == sel) labs_cat_t(LABS_T_OPEN);
            labs_name(dl, labs_str(p - 0x18), p < LABS_FACILITY_SPLIT ? 0xa : 0xb, (int)i);
            if (now == sel) {
                labs_cat_t(LABS_T_SPACE);
                labs_cat(game_label(0x137));
                labs_cat_t(LABS_T_CLOSE);
            }
        }
        labs_end_list(&c);
        // 8. (no links) four rows of four: written after every entry, and the text kept.
        for (uint32_t row = LABS_FLAGS_A; row < LABS_FLAGS_A_END; row += LABS_FLAGS_A_ROW) {
            for (int e = 0; e < 4; e++) {
                uint32_t p = row + 4 * e;
                if (word(p - 0x10) != sel) continue;
                labs_lead(0x46);
                labs_cat(labs_str(p));
                if (game_str_buffer[0]) labs_flush(&c);
            }
        }
        game_str_buffer[0] = 0;
        // 9. (no links) seven entries: written after every entry, and the text kept.
        for (uint32_t p = LABS_SPECIAL; p < LABS_SPECIAL_END; p += 0x1c) {
            if (word(p + 8) != sel) continue;
            labs_lead(0x133);
            labs_cat(labs_str(p));
            if (game_str_buffer[0]) labs_flush(&c);
        }
    }

    // The buttons are told where the mouse is; x and y keep the last's.
    *(int32_t *)(win + 0x454) = 0;
    int px = 0, py = 0;
    for (int i = 1; i <= 6; i++) {
        win_get_mouse_pos((struct game_win *)&rw->tab[i], &px, &py);
        UI_VCALL(void(UI_THIS *)(void *, int, int), &rw->tab[i], 0x44, px, py);
    }
    buffer_set_clip(buf, buf->full);
    rw->x = px;
    rw->y = py;
}

// An elbow line from a column to the next, drawn as clipped pieces of the box frame, with an arrow. Arguments (the
// original's, a3 unused): a1 the column the line ends at (n[1] for the left side, n[2] for the right), a2 the row it
// leaves (n[3] or one of the others), a4 the row at the other end, a5 the cell width, a6 the cell height, a7 the
// highlight (frame 0x78d5f0 and the second arrow: always 0 in the calls read). Draws into the window's Buffer (the
// Datalinks' when its mode is up), using the window's frame_copy rectangle as scratch (it ends as the last piece's).
// Called from draw_labs (0x49974f, 0x499891, 0x4999d6, 0x499b45, 0x499d1a, 0x499ea2) and from the tab buttons' hover
// handler (the call at 0x49b430; a7 = 0 there too).
static void UI_THIS labs_line(struct game_reportwin *rw, int a1, int a2, int a3, int a4, int a5, int a6, int a7) {
    (void)a3;
    int32_t *n = LABS_N(rw);
    uint8_t *win = word(LABS_MODES + 4 * word(LABS_MODE_TOP)) == LABS_MODE_DATALINKS ? game_at(LABS_DL_WIN) : (uint8_t *)rw;
    struct game_buffer *b = (struct game_buffer *)(win + 0x444);
    struct ui_rect *fc = &rw->frame_copy;
    int half = a6 / 2;
    int mid = n[3] + half;  // a6 in the original after this point
    const void *frame = game_at(a7 ? LABS_FRAME_HILITE : LABS_FRAME_BOX);
    struct game_sprite *arrow = (struct game_sprite *)game_at(LABS_ARROW + 44 * (a7 ? 2 : 0));
    int a1p;

    if (a1 == n[1]) {
        a1p = (n[0] + n[1] + a5) / 2 - 2;
        if (a4 == n[7] || a4 == n[8]) {
            // Joining the rows of the two prerequisites: the piece between the column and the elbow, then the whole.
            *fc = (struct ui_rect){n[0] + a5 + 3, n[7] + half, a1p, n[8] + half};
            if (a4 == n[7]) fc->bottom = mid;
            else fc->top = mid + 1;
            buffer_set_clip(b, (const int32_t *)fc);
            *fc = (struct ui_rect){n[0] + a5 - 4, n[7] + half, a1p, n[8] + half};
            buffer_box_sprite(b, (const int32_t *)fc, frame);
            buffer_set_clip(b, b->full);
        } else {
            *fc = (struct ui_rect){n[0] + a5 - 4, mid, a1p + 7, mid + 0x14};
            fc->left += 7, fc->right -= 7, fc->bottom -= 7;
            buffer_set_clip(b, (const int32_t *)fc);
            fc->left -= 7, fc->right += 7, fc->bottom += 7;
            buffer_box_sprite(b, (const int32_t *)fc, frame);
            buffer_set_clip(b, b->full);
        }
        // The middle's end of the elbow, and the arrow into the middle column.
        *fc = (struct ui_rect){a1p - 7, mid, n[1] + 4, mid + 0x14};
        fc->left += 7, fc->right -= 7, fc->bottom -= 7;
        buffer_set_clip(b, (const int32_t *)fc);
        fc->left -= 7, fc->right += 7, fc->bottom += 7;
        buffer_box_sprite(b, (const int32_t *)fc, frame);
        buffer_set_clip(b, b->full);
        sprite_draw_3(arrow, b, arrow->key, n[1] - 10, mid - 6);
        return;
    }

    // The right column: the elbow between the middle and the dependents.
    a1p = (LABS_TEXT_W(rw) + n[2] + n[1]) / 2 - 2;
    int top_row = -1, bottom_row = -1;
    if (a2 == n[4] || a2 == n[5]) top_row = n[4], bottom_row = n[5];
    else if (a2 == n[6] || a2 == n[9]) top_row = n[6], bottom_row = n[9];
    else if (a2 == n[7] || a2 == n[8]) top_row = n[7], bottom_row = n[8];
    if (top_row != -1) {
        *fc = (struct ui_rect){a1p, top_row + half, n[2] - 3, bottom_row + half};
        int arrow_y;
        if (a2 == top_row) {
            fc->bottom = mid;
            arrow_y = top_row + half - 6;
        } else {
            fc->top = mid + 1;
            arrow_y = bottom_row + half - 7;
        }
        sprite_draw_3(arrow, b, arrow->key, n[2] - 10, arrow_y);
        buffer_set_clip(b, (const int32_t *)fc);
        *fc = (struct ui_rect){a1p, top_row + half, n[2] + 4, bottom_row + half};
    } else {
        sprite_draw_3(arrow, b, arrow->key, n[2] - 10, mid - 6);
        *fc = (struct ui_rect){a1p - 7, mid, n[2] + 4, mid + 0x14};
        fc->left += 7, fc->right -= 7, fc->bottom -= 7;
        buffer_set_clip(b, (const int32_t *)fc);
        fc->left -= 7, fc->right += 7, fc->bottom += 7;
    }
    buffer_box_sprite(b, (const int32_t *)fc, frame);
    buffer_set_clip(b, b->full);
    // The middle's end: the piece of frame beside the middle column.
    fc->left = n[1] + LABS_TEXT_W(rw) - 4;
    fc->top = mid;
    fc->right = a1p + 7;
    fc->bottom = mid + 0x14;
    fc->left += 7, fc->right -= 7, fc->bottom -= 7;
    buffer_set_clip(b, (const int32_t *)fc);
    fc->left -= 7, fc->right += 7, fc->bottom += 7;
    buffer_box_sprite(b, (const int32_t *)fc, frame);
    buffer_set_clip(b, b->full);
}

// ---- Pure parts (the class's first section) ----

// The table's geometry from the working numbers reset left (the frame's corner and size): the table starts 0x32 down and
// is 0x32 shorter (draw_sat writes both back to the object), a row is the eighth of what is left, less 2 and truncated;
// the first column (the faction's name) is a third of the width, a fifth in Alien Crossfire; the four kinds of satellite
// (five in Alien Crossfire: the survey pods' bases) share the rest, less 4. Everything truncates toward zero, as the
// original's multiplications by reciprocals do.
void reportwin_sat_table(struct reportwin_sat_table *t, int y, int w, int h, int expansion) {
    t->y = y + 0x32;
    t->h = h - 0x32;
    t->row_h = (t->h - t->y - 2) / 8;
    t->name_w = expansion ? w / 5 : w / 3;
    t->cols = 4 + (expansion != 0);
    t->col_w = ((w - 4) - t->name_w) / t->cols;
}
// Worked out from the disassembly for the 800 by 600 screen (frame left 0x1a, top 3, width 0x284, height 0x13d):
// y 0x35, h 0x10b, row_h 26, name_w 214 (128 with the expansion), col_w 106 (102), cols 4 (5).

// The orbit view: 0x240 by 0xd2, centred across the frame and 0x14 below the centre of its height.
void reportwin_sat_view(int *x, int *y, const struct ui_rect *frame) {
    *x = (frame->left + frame->right - 0x240) / 2;
    *y = (frame->bottom + frame->top - 0xd2) / 2 + 0x14;
}
// 800 by 600 (frame 0x1a, 3, 0x29e, 0x140): x 60, y 76, so the view is (60, 76) to (636, 286), its centre (348, 181).

int reportwin_sat_bases(int faction) {
    int n = 0;
    for (int i = 0; i < *game_base_count; i++)
        if (game_bases[i].faction == faction && game_has_facility(&game_bases[i], FAC_GEOSYNC_SURVEY_POD)) n++;
    return n;
}

// ---- The orbital report ----

enum {
    SAT_FRAME_VIEW = 0x78d5c8,     // the box frame round the orbit view
    SAT_T_HEAD = 0x6870dc, SAT_T_HEAD_END = 0x6870e0, SAT_T_SLASH = 0x6870e4,
    SAT_T_MOVIE_A = 0x6870e8, SAT_T_MOVIE_B = 0x6870f8,  // both "satellite.flc"
    SAT_L_ORBITAL = 0x2b5, SAT_L_NONE = 0x331,
    SAT_FONT_NONE = 0x8a40d0,      // ReportIf's font[6], the "no satellites" text's
    SAT_COLOR_A = 0x68fa30, SAT_COLOR_B = 0x68fa50,  // the two text colours of each faction (a word each)
    SAT_VIEW_TABLE = 0xd3c,        // the id of the first of ReportWin's two buttons: the table; the other (0xd3d) is the orbit view
    SAT_KINDS = 4,                 // nutrient, mineral and energy satellites, and defense pods
    SAT_DOTS = 16,
    SAT_MOVIE_KEY = 9,             // the colour the movie's picture is keyed on, and the picture is first filled with
    SAT_BACKGROUND = 0x41,         // the colour the view is filled with before each frame
    SAT_DOT_COLOR = 0xff,
};

// A float of the object's tail, read and written as the original's fld/fstp do (one rounding at the store).
#define SAT_F(x) (*(volatile float *)&(x))

static struct sat_tail *sat_tail(struct game_reportwin *rw) { return (struct sat_tail *)((uint8_t *)rw + 0xf918); }

// Where the table's cells show: the text colour of satellite kind k (0 nutrient ... 3 pods, 4 survey pods' bases), 0xf8 when
// the faction has none.
static int sat_color(int kind, int have) {
    static const uint8_t colors[5] = {0x98, 0xdf, 0x62, 0xf9, 0xff};
    return have ? colors[kind] : 0xf8;
}

// The table of satellites: a heading row naming the kinds, then a row for each faction 1 to 7 (the faction's noun, and the
// number of its satellites of each kind: for the pods "free/total", the free ones being the pods less those deployed this
// turn; in Alien Crossfire a fifth column counts the faction's bases with a survey pod), each cell a hot spot (id the kind,
// kind the faction's number).
static void sat_table(struct game_reportwin *rw) {
    struct game_buffer *b = &rw->buf;
    struct reportwin_sat_table t;
    int expansion = *game_expansion != 0;
    reportwin_sat_table(&t, rw->y, rw->w, rw->h, expansion);
    rw->y = t.y;
    rw->h = t.h;
    for (int row = 0; row < 8; row++) {
        spot_kill_type(&rw->spot, row);
        rw->x = rw->frame.left + 2;
        struct ui_rect *r = &rw->frame_copy;
        if (row != 0) {
            const struct faction_def *d = &game_faction_defs[row];
            game_str_buffer[0] = 0;
            *game_parse_gender = d->noun_gender;
            *game_parse_plural = d->noun_plural;
            strcat(game_str_buffer, d->noun);
            buffer_set_text_color(b, word(SAT_COLOR_A + 4 * row), word(SAT_COLOR_B + 4 * row), 1, 1);
            *r = (struct ui_rect){rw->x, rw->y, rw->x + t.name_w, rw->y + t.row_h};
            buffer_write_l_4(b, game_str_buffer, (const int32_t *)r, (int)strlen(game_str_buffer));
        }
        rw->x += t.name_w;
        *r = (struct ui_rect){rw->x, rw->y, rw->x + t.col_w, rw->y + t.row_h};
        rw->sat_cur = 0;
        do {
            int cur = rw->sat_cur;
            if (row == 0) {
                buffer_set_text_color(b, 0xff, -1, 1, 1);
                game_str_buffer[0] = 0;
                int fac = expansion && cur == 4 ? FAC_GEOSYNC_SURVEY_POD : FAC_SKY_HYDRO_LAB + cur;
                strcat(game_str_buffer, game_strings_get(game_strings, game_facilities[fac].name));
                buffer_wrap_cent_6(b, game_str_buffer, (const int32_t *)r);
            } else {
                const struct faction_data *fd = &game_factions[row];
                int bases = reportwin_sat_bases(row);  // (the original counts them again in every cell)
                int have = cur == 4 ? bases != 0 : cur < 4 && fd->satellites[cur] != 0;
                buffer_set_text_color(b, sat_color(cur, have), -1, 1, 1);
                char num[16];
                game_str_buffer[0] = 0;
                if (cur == 3) {
                    snprintf(num, sizeof num, "%d", fd->satellites[3] - fd->odp_deployed);
                    strcat(game_str_buffer, num);
                    strcat(game_str_buffer, rtext(SAT_T_SLASH));
                }
                snprintf(num, sizeof num, "%d", cur == 4 ? bases : fd->satellites[cur]);
                strcat(game_str_buffer, num);
                buffer_write_cent_l_7(b, game_str_buffer, (const int32_t *)r, (int)strlen(game_str_buffer));
                spot_add(&rw->spot, cur, row, r->left, r->top, r->right - r->left, r->bottom - r->top);
            }
            r->left += t.col_w;
            r->right += t.col_w;
            rw->sat_cur = cur + 1;
        } while (rw->sat_cur < t.cols);
        rw->y += t.row_h;
    }
}

// The orbit view's set-up of its 16 dots, the one block of the original that is floating point: the x87 code at
// 0x49fbfe to 0x49fde7. Every long double below is a value the original keeps on the x87 stack (rounded to 53 bits: the
// game's threads run with the control word 0x27f, which loader/teb.c sets); every store to the tail is a float store
// through SAT_F (the original's fstp dword), every argument of a CRT function a store to a volatile double (its fstp
// qword [esp]). The constants are read from the game's memory: floats at 0x66d8bc (a full turn), 0x66d8d0 (a sixteenth),
// 0x66d8d4 (a scale), doubles at 0x66d8c0 and 0x66d8c8 (an offset of a turn's eighth, down for even dots, up for odd),
// and 0x66d8d8 (the numerator of the speed). The CRT's square root, cosine and sine are the game's own (0x646544,
// 0x646494, 0x6463e4), so their results are the game's. For dot i, with r the radius (half the view's height less 10, the same
// for all dots; the original keeps two copies):
//   k[i]  = (float)sqrt(2 r r)                          the diagonal, kept as a float
//   k[i]  = (float)(sqrt(c1 / (k k k)) * c2)            the angular speed (k read back as a float, multiplied in the
//                                                       order (k*k)*k)
//   a = i * sixteenth;  b = (float)(a * turn);  e = (float)((d + a) * turn)      (d: -1/8 even, +1/8 odd)
//   x[i]  = (float)(cos(k + b) * r)        y[i]  = (float)(sin(k + e) * r)
//   vx[i] = (float)((sin(k + b) * -r) * k) vy[i] = (float)((cos(k + e) * k) * r)
//   k[i]  = (float)((k * step) * k)         shown[i] = i < total
// where each sum inside a call is formed in long double and rounded once to double for the call.
static void sat_setup(struct game_reportwin *rw, struct sat_tail *t) {
    const float k_turn = *(const float *)game_at(0x66d8d0), k_tau = *(const float *)game_at(0x66d8bc),
                k_scale = *(const float *)game_at(0x66d8d4);
    const double d_even = *(const double *)game_at(0x66d8c0), d_odd = *(const double *)game_at(0x66d8c8),
                 k_num = *(const double *)game_at(0x66d8d8);
    for (int i = 0; i < SAT_DOTS; i++) {
        rw->sat_cur = i;
        int r = rw->cell_h / 2 - 10;
        int r2 = 2 * r * r;
        volatile double arg = (double)r2;
        SAT_F(t->k[i]) = (float)game_crt_sqrt(arg);
        long double s = SAT_F(t->k[i]);
        long double cube = s * (long double)SAT_F(t->k[i]);
        cube = cube * s;
        arg = (double)((long double)k_num / cube);
        long double speed = game_crt_sqrt(arg);
        SAT_F(t->k[i]) = (float)(speed * (long double)k_scale);

        long double a = (long double)i * (long double)k_turn;
        double d = (i & 1) ? d_odd : d_even;
        volatile float b = (float)(a * (long double)k_tau);
        volatile float e = (float)(((long double)d + a) * (long double)k_tau);

        long double om = SAT_F(t->k[i]);
        arg = (double)(om + (long double)b);
        SAT_F(t->x[i]) = (float)(game_crt_cos(arg) * (long double)r);
        om = SAT_F(t->k[i]);
        arg = (double)(om + (long double)e);
        SAT_F(t->y[i]) = (float)(game_crt_sin(arg) * (long double)r);
        om = SAT_F(t->k[i]);
        arg = (double)(om + (long double)b);
        SAT_F(t->vx[i]) = (float)((game_crt_sin(arg) * (long double)(-r)) * (long double)SAT_F(t->k[i]));
        om = SAT_F(t->k[i]);
        arg = (double)(om + (long double)e);
        SAT_F(t->vy[i]) = (float)((game_crt_cos(arg) * (long double)SAT_F(t->k[i])) * (long double)r);

        om = SAT_F(t->k[i]);
        SAT_F(t->k[i]) = (float)(((long double)om * (long double)SAT_F(rw->sat_step)) * om);
        t->shown[i] = i < t->total;
    }
}

// One step of the dots, and the view redrawn (the original's sat_anim, 0x49fe40, which the timer started by draw_sat calls
// every 4000 units, and which draw_sat calls once itself): the view filled, each dot's velocity pulled toward the centre
// (v = v - k*pos) and then moved (pos = v*step + pos), the movie's next frame drawn into its picture and the picture into
// the window (keyed on 9), a 2 by 2 square at each shown dot, and the view handed to the screen. The loop counter field
// is left at 16.
// OPTIONAL: draw_sat only needs it through the pointer game_reportwin_sat_anim (0x49fe40) if it is not rebuilt.
static void UI_THIS reportwin_sat_anim(struct game_reportwin *rw) {
    struct sat_tail *t = sat_tail(rw);
    game_graphic_win_fill_rect(rw, (const int32_t *)&rw->sat_rect, SAT_BACKGROUND);
    for (int i = 0; i < SAT_DOTS; i++) {
        rw->sat_cur = i;
        SAT_F(t->vx[i]) = (float)((long double)SAT_F(t->vx[i]) - (long double)SAT_F(t->k[i]) * (long double)SAT_F(t->x[i]));
        SAT_F(t->vy[i]) = (float)((long double)SAT_F(t->vy[i]) - (long double)SAT_F(t->k[i]) * (long double)SAT_F(t->y[i]));
        SAT_F(t->x[i]) = (float)((long double)SAT_F(t->vx[i]) * (long double)SAT_F(rw->sat_step) + (long double)SAT_F(t->x[i]));
        SAT_F(t->y[i]) = (float)((long double)SAT_F(t->vy[i]) * (long double)SAT_F(rw->sat_step) + (long double)SAT_F(t->y[i]));
    }
    rw->sat_cur = SAT_DOTS;
    game_flic_frame(rw->flic, *(int32_t *)(rw->flic + 0x5ac), *(int32_t *)(rw->flic + 0x5b0));
    buffer_draw(&rw->pic[1], &rw->buf, SAT_MOVIE_KEY, rw->sat_pic_x, rw->sat_pic_y);
    for (int i = 0; i < SAT_DOTS; i++) {
        rw->sat_cur = i;
        if (t->shown[i]) {
            int y = (int)SAT_F(t->y[i]) + rw->sat_cy;
            int x = (int)SAT_F(t->x[i]) + rw->sat_cx;
            buffer_fill(&rw->buf, x, y, 2, 2, SAT_DOT_COLOR);
        }
    }
    rw->sat_cur = SAT_DOTS;
    graphic_win_soft_update_3(&rw->win, (const int32_t *)&rw->sat_rect);
}

// The orbital report: the frame and a heading ("[" the faction's adjective in capitals, " ", a label, "]"), the two buttons
// that choose the view shown, and then either (the first button's, id 0xd3c) the table of satellites, or (the other's) the
// view of the dots circling in front of a movie. The third button (the attack's) is hidden in the table view.
// With no faction having the technology the Sky Hydroponics Lab needs, the table view is just a centred line
// saying so and the orbit view is the same as with satellites.
// Quirks kept: in the "none" case the line is placed by the working numbers as reset left them and nothing else is drawn;
// the table's rows are counted in the object's own y and h (left changed), its cells are drawn in the frame's copy, which is
// clobbered, and the base count is made in every cell; the table's spot kills by row find nothing (the spots were just
// counted away); the hot spot count is zeroed in both views; the orbit view loads the movie twice (the second time
// into a new Buffer, made again by every redraw), sets the loop counter field, draws the first step itself and
// starts the animation timer every time it runs, whether it is running or not; the view reuses the projects report's
// box size fields (0x59a0, 0x59a4).
static void UI_THIS reportwin_draw_sat(struct game_reportwin *rw) {
    struct game_buffer *b = &rw->buf;
    int f = word(SCORE_FACTION);
    const struct ui_rect *fr = &rw->frame;
    struct ui_rect head = {fr->left + 3, fr->top + 3, fr->right - 3, fr->top + rw->line_h + 9};
    buffer_box_sprite(b, (const int32_t *)fr, game_at(FRAME_SCORE));
    buffer_box_sprite(b, (const int32_t *)&head, game_at(FRAME_SCORE_BOX));
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, rtext(SAT_T_HEAD));
    strcat(game_str_buffer, game_faction_defs[f].adjective);
    (*game_char_upper)(game_str_buffer);
    strcat(game_str_buffer, rtext(T_SPACE));
    strcat(game_str_buffer, game_label(SAT_L_ORBITAL));
    strcat(game_str_buffer, rtext(SAT_T_HEAD_END));
    head.top--, head.bottom--;
    buffer_write_cent_l_7(b, game_str_buffer, (const int32_t *)&head, (int)strlen(game_str_buffer));
    UI_VCALL(void(UI_THIS *)(void *, int), &rw->button_c[0], 4, 0);
    UI_VCALL(void(UI_THIS *)(void *, int), &rw->button_c[1], 4, 0);
    rw->spot.count = 0;
    int any = 0;
    for (int fac = 1; fac < 8; fac++)
        if (has_tech(game_facilities[FAC_SKY_HYDRO_LAB].preq_tech, fac)) any = 1;

    if (rw->group_b.sel == SAT_VIEW_TABLE) {
        UI_VCALL(void(UI_THIS *)(void *), &rw->button_c[2], 8);
        if (!any) {
            buffer_set_font(b, font_in(SAT_FONT_NONE), NULL, NULL, NULL);
            buffer_set_text_color(b, 0xe1, -1, 1, 1);
            game_str_buffer[0] = 0;
            strcat(game_str_buffer, game_label(SAT_L_NONE));
            buffer_write_cent_l_6(b, game_str_buffer, rw->x, rw->y, rw->w, rw->h, (int)strlen(game_str_buffer));
            return;
        }
        sat_table(rw);
        return;
    }

    // The orbit view.
    struct sat_tail *t = sat_tail(rw);
    struct ui_rect *view = &rw->sat_rect;
    rw->cell_w = 0x240;
    rw->cell_h = 0xd2;
    int vx, vy;
    reportwin_sat_view(&vx, &vy, fr);
    rw->x = vx;
    rw->y = vy;
    *view = (struct ui_rect){vx, vy, vx + 0x240, vy + 0xd2};
    game_flic_load(rw->flic, b, rtext(SAT_T_MOVIE_A), 0, 0, 0);
    int flic_w = *(int32_t *)(rw->flic + 0x59c), flic_h = *(int32_t *)(rw->flic + 0x5a0);
    rw->sat_cx = (view->right + view->left) / 2;
    rw->sat_pic_x = rw->sat_cx - flic_w / 2;
    rw->sat_cy = (view->bottom + view->top) / 2;
    rw->sat_pic_y = rw->sat_cy - flic_h / 2;
    buffer_init(&rw->pic[1], *(int32_t *)(rw->flic + 0x59c), *(int32_t *)(rw->flic + 0x5a0), 0, NULL);
    buffer_fill_all(&rw->pic[1], SAT_MOVIE_KEY);
    game_flic_load(rw->flic, &rw->pic[1], rtext(SAT_T_MOVIE_B), 0, 0, 0);
    buffer_box_sprite(b, (const int32_t *)view, game_at(SAT_FRAME_VIEW));
    view->left += 3, view->top += 3, view->right -= 3, view->bottom -= 3;

    t->total = 0;
    for (int fac = 1; fac < 8; fac++)
        for (rw->sat_cur = 0; rw->sat_cur < SAT_KINDS; rw->sat_cur++) t->total += game_factions[fac].satellites[rw->sat_cur];
    *(volatile uint32_t *)&rw->sat_step = 0x3ca3d70a;  // 0.02f
    rw->sat_cur = 0;
    sat_setup(rw, t);
    reportwin_sat_anim(rw);
    time_init(&rw->timer_b[0], (void *)(uintptr_t)game_va(0x49ffc0), rw, 0xfa0, 5);
    time_start_3(&rw->timer_b[0]);
}

// The intelligence report. Two factions are named by the words the report's opener leaves: A = word 0x8a4160 (ReportIf's
// report_a: the faction of the console, whose adjective heads the report) and B = word 0x8a4164 (report_b: the faction
// the report is about; every F-key opener passes 0 for it, so it is the native life, faction 0, unless something else
// sets it). `seen` is true when the report may show B's private figures: the debug state (0x80 in the flags byte 0x9a64c0),
// or A is spying on B (0x55bc00), or A has a pact with B (bit 1 of A's diplo_status towards B).
//
// What it draws: the frame (FRAME_SCORE), a head box and a body box under it (as the score and military reports do), the
// head's title "[ADJECTIVE OF A INTELLIGENCE FILES]". In the body: B's portrait at the top left, and to its right, in a
// column 0x9e in from the body's left, a line each for: B's leader ("[title name of the noun]" in capitals, leaving the
// game's grammar words set for each noun), then two lines' space and the diplomatic status line (the treaty text of A's
// status towards B: vendetta, pact, treaty or truce; nothing for none), the mood line (get_mood from the game's friction
// word, said by say_special for B), the personality (aggressive, erratic or pacifist by the sign of B's ai_fight), the
// interests (the ai_growth, ai_tech, ai_wealth and ai_power priorities that are set, comma separated), the agenda (B's
// favoured social model: category and model, only when there is a favoured category and its model number is not 0),
// the headquarters (the first base of B holding facility 1, else base -1), the energy reserves (written only when
// `seen`), what B is researching (written only when `seen`; built whenever the debug state is on or the game rules lack
// 0x200), and the Planetary Council votes (when B's rule flags lack 0x80; this line does not advance y; y then moves on by
// a line and 0x14). Then, at the left (x + 0x14, a line each, from the same y), the four social engineering categories with
// B's pending model in each; and at the right (the column + 0x7d), from the same y, a line for each other faction that B
// has a commlink with and that is in the game, shown when `seen`, or it is A, or A has a pact with it: B's treaty status
// towards it, "on"/"of" and the leader and noun.
//
// Quirks kept (in the order they come):
//  - the heading strings that open with "[" and close with "]" are the text's markup, kept by address.
//  - the two diplomacy_check calls (A, B, 0) after the leader line and after the status line: the original makes them for
//    the moods; they write game words (the diplo_* moods) that the mood line reads.
//  - the status line is built from "[", the label, ": ", two spaces, "]" and then the status text appended after the "]".
//  - the mood: get_mood is called on the game's friction word 0x93fa74 as the diplomacy_check calls left it.
//  - the energy line and the research line are built in the string buffer and written only when `seen` (the research
//    line's say_tech is called either way).
//  - the council votes line is written at the current y and does not move y.
//  - the HQ's say_base is called with -1 when B has no base with the facility (the original does).
//  - the social model loop uses B's PENDING models (offset 0x228 of the faction, the original reads that), not the models
//    as they stand.
//  - the faction lines compare B's status bit 8 (commlink) towards the faction and the faction's bit in the alive mask
//    0x9a64e9; the status text chain tests 0x10, 1, 2, then (else) a faction-informal "0x10000" first: a status with bit 0x10000
//    gets the "informal" label before the truce label, whatever else is not set; the texts are joined with a space.
//  - the grammar words (0x9bbfec gender, 0x9bbff0 plural) are written as the original writes them, in the same places.
// The original differs from OpenSMACX/Thinker: neither has the body of this function.
// No x87 is used.

enum {
    I_T_TITLE = 0x687208, I_T_TITLE_END = 0x68720c,
    I_T_LEADER = 0x687210, I_T_LEADER_END = 0x687214,
    I_T_DIPLO = 0x687218, I_T_DIPLO_END = 0x68721c,
    I_T_MOOD = 0x687220, I_T_MOOD_END = 0x687224,
    I_T_PERS = 0x687228, I_T_PERS_END = 0x68722c,
    I_T_INTER = 0x687230, I_T_INTER_END = 0x687234,
    I_T_AGENDA = 0x687238, I_T_AGENDA_END = 0x68723c,
    I_T_HQ = 0x687240, I_T_HQ_END = 0x687244,
    I_T_ENERGY = 0x687248, I_T_ENERGY_END = 0x68724c,
    I_T_RESEARCH = 0x687250, I_T_RESEARCH_END = 0x687254,
    I_T_VOTES = 0x687258, I_T_VOTES_END = 0x68725c,
    I_T_MODEL = 0x687260, I_T_MODEL_END = 0x687264,
    I_T_COLON = 0x682e94,   // ": "
    INTEL_FACTION_B = 0x8a4164,  // ReportIf's report_b
    INTEL_SOCIAL_NAMES = 0x94b000,   // socialwin.c's SOCIAL_NAMES: 0xd4 a category, the name's label at +0, the models' at +0x14
    INTEL_ALIVE = 0x9a64e9,
    INTEL_FLAGS = 0x9a64c0, INTEL_RULES = 0x9a649c,
};
// The labels (a game label number is the labels.txt entry plus two).
enum {
    I_L_TITLE = 0x2b8, I_L_OF_THE = 0xb4, I_L_DIPLO = 0x3a6, I_L_VENDETTA = 0xd6, I_L_PACT = 0xd3, I_L_TREATY = 0xd4,
    I_L_TRUCE = 0xd5, I_L_MOOD = 0x3a5, I_L_PERS = 0x168, I_L_AGGRESSIVE = 0x169, I_L_ERRATIC = 0x16a, I_L_PACIFIST = 0x16b,
    I_L_INTERESTS = 0x16c, I_L_EXPLORE = 0x209, I_L_DISCOVER = 0x20a, I_L_BUILD = 0x20b, I_L_CONQUER = 0x20c,
    I_L_AGENDA = 0x170, I_L_HQ = 0x171, I_L_ENERGY = 0x39, I_L_RESEARCH = 0x95, I_L_VOTES = 0x3c0,
    I_L_ON = 0x172, I_L_OF = 0x10f, I_L_WITH = 0x173, I_L_INFORMAL = 0x174,
};

static void intel_cat(uint32_t addr) { strcat(game_str_buffer, rtext(addr)); }
static void intel_label(int label) { strcat(game_str_buffer, game_label(label)); }
// A string of the table by its id (the social categories' and models' names are kept as ids, not label numbers).
static void intel_sid(int32_t id) { strcat(game_str_buffer, game_strings_get(game_strings, (char *)(uintptr_t)id)); }
static void intel_put(struct game_reportwin *rw, int x, int y) {
    buffer_write_l_3(&rw->buf, game_str_buffer, x, y, (int)strlen(game_str_buffer));
}
// "[" label ": " "  " "]": the opening of every line but the research one.
static void intel_open(uint32_t open, int label) {
    game_str_buffer[0] = 0;
    intel_cat(open);
    intel_label(label);
}
static void intel_close(uint32_t close) {
    intel_cat(I_T_COLON);
    intel_cat(T_SPACE);
    intel_cat(T_SPACE);
    intel_cat(close);
}
// The leader's grammar and name at the end of a line: "title name of the noun" is built inline by the callers.
static void intel_grammar(int gender, int plural) {
    *game_parse_gender = gender;
    *game_parse_plural = plural;
}

static void UI_THIS reportwin_draw_intel(struct game_reportwin *rw) {
    struct game_buffer *b = &rw->buf;
    int a = word(SCORE_FACTION);  // 0x8a4160
    const struct ui_rect *fr = &rw->frame;
    struct ui_rect head = {fr->left + 3, fr->top + 3, fr->right - 3, fr->top + rw->line_h + 9};
    struct ui_rect body = {fr->left + 3, fr->top + rw->line_h + 11, fr->right - 3, fr->bottom - 3};
    buffer_box_sprite(b, (const int32_t *)fr, game_at(FRAME_SCORE));
    buffer_box_sprite(b, (const int32_t *)&head, game_at(FRAME_SCORE_BOX));
    buffer_box_sprite(b, (const int32_t *)&body, game_at(FRAME_SCORE_BOX));

    char *s = game_str_buffer;
    s[0] = 0;
    intel_cat(I_T_TITLE);
    strcat(s, game_faction_defs[a].adjective);
    (*game_char_upper)(s);
    intel_cat(T_SPACE);
    intel_label(I_L_TITLE);
    intel_cat(I_T_TITLE_END);
    head.top--, head.bottom--;
    buffer_write_cent_l_7(b, s, (const int32_t *)&head, (int)strlen(s));
    head.top++, head.bottom++;
    rw->y = body.top + 4;
    rw->x = body.left + 4;
    rw->w = rw->h = body.right - body.left - 8;

    int fb = word(INTEL_FACTION_B);
    int seen;
    if ((*(uint8_t *)game_at(INTEL_FLAGS) & 0x80) || game_spying(fb) || (game_factions[a].diplo_status[fb] & 1)) seen = 1;
    else seen = 0;

    struct game_sprite *portrait = (struct game_sprite *)game_faction_portraits[fb];
    sprite_draw_3(portrait, b, portrait->key, rw->x, rw->y);
    int xcol = rw->x + 0x9e;

    const struct faction_def *db = &game_faction_defs[fb];
    const struct faction_data *fdb = &game_factions[fb];

    // The leader.
    s[0] = 0;
    intel_cat(I_T_LEADER);
    intel_grammar(db->leader_female, 0);
    strcat(s, db->leader_title);
    intel_cat(T_SPACE);
    intel_grammar(db->leader_female, 0);
    strcat(s, db->leader_name);
    intel_cat(T_SPACE);
    intel_label(I_L_OF_THE);
    intel_cat(T_SPACE);
    intel_grammar(db->noun_gender, db->noun_plural);
    strcat(s, db->noun);
    intel_cat(I_T_LEADER_END);
    (*game_char_upper)(s);
    intel_put(rw, xcol, rw->y);
    rw->y += 2 * rw->line_h;
    diplomacy_check(a, fb, 0);

    // The diplomatic status.
    intel_open(I_T_DIPLO, I_L_DIPLO);
    intel_close(I_T_DIPLO_END);
    uint32_t st = game_factions[a].diplo_status[fb];
    if (st & 0x17) {
        int label = -1;
        if (st & 0x10) label = I_L_VENDETTA;
        else if (st & 1) label = I_L_PACT;
        else if (st & 2) label = I_L_TREATY;
        else if (st & 4) label = I_L_TRUCE;
        if (label >= 0) intel_label(label);
    }
    intel_put(rw, xcol, rw->y);
    rw->y += rw->line_h;
    diplomacy_check(a, fb, 0);

    // The mood.
    intel_open(I_T_MOOD, I_L_MOOD);
    intel_close(I_T_MOOD_END);
    int mood = get_mood(*game_diplo_friction);
    game_say_special(s, game_strings_get(game_strings, ((char **)game_at(0x94c9e4))[mood]), fb);  // the moods' names (rules.c's MOODS)
    (*game_char_upper)(s);
    intel_put(rw, xcol, rw->y);
    rw->y += rw->line_h;

    // The personality: the sign of ai_fight.
    intel_open(I_T_PERS, I_L_PERS);
    intel_close(I_T_PERS_END);
    intel_label(fdb->ai_fight > 0 ? I_L_AGGRESSIVE : fdb->ai_fight == 0 ? I_L_ERRATIC : I_L_PACIFIST);
    (*game_char_upper)(s);
    intel_put(rw, xcol, rw->y);
    rw->y += rw->line_h;

    // The interests (the opening label is made capitals before the colon; the list is not).
    intel_open(I_T_INTER, I_L_INTERESTS);
    (*game_char_upper)(s);
    intel_close(I_T_INTER_END);
    int n = 0;
    if (fdb->ai_growth) { intel_label(I_L_EXPLORE); n = 1; }
    if (fdb->ai_tech) {
        if (n) intel_cat(T_COMMA);
        intel_label(I_L_DISCOVER);
        n++;
    }
    if (fdb->ai_wealth) {
        if (n) intel_cat(T_COMMA);
        intel_label(I_L_BUILD);
        n++;
    }
    if (fdb->ai_power) {
        if (n) intel_cat(T_COMMA);
        intel_label(I_L_CONQUER);
    }
    intel_put(rw, xcol, rw->y);
    rw->y += rw->line_h;

    // The agenda: the leader's favoured model (only when its category is set and its model is not 0).
    intel_open(I_T_AGENDA, I_L_AGENDA);
    intel_close(I_T_AGENDA_END);
    int cat = db->ideology_category, model = db->ideology_model, shown = 0;
    if (cat >= 0 && model != 0) {
        const int32_t *names = (const int32_t *)game_at(INTEL_SOCIAL_NAMES);
        intel_sid(names[53 * cat]);
        intel_cat(I_T_COLON);
        intel_sid(names[53 * cat + 5 + model]);  // 0x94b014 + 4 * (53 * cat + model): the models' labels start 0x14 in
        shown = 1;
    }
    if (shown) {
        (*game_char_upper)(s);
        intel_put(rw, xcol, rw->y);
        rw->y += rw->line_h;
    }

    // The headquarters: the first base of B with facility 1 (-1 for none; say_base is called anyway).
    int hq = -1;
    for (int i = 0; i < *game_base_count; i++) {
        if (game_bases[i].faction != fb) continue;
        int off;
        uint32_t mask;
        bitmask(1, &off, &mask);
        if (game_bases[i].facilities_built[off] & (uint8_t)mask) {
            hq = i;
            break;
        }
    }
    intel_open(I_T_HQ, I_L_HQ);
    intel_close(I_T_HQ_END);
    say_base(s, hq);
    (*game_char_upper)(s);
    intel_put(rw, xcol, rw->y);
    rw->y += rw->line_h;

    // The energy reserves (written only when seen).
    intel_open(I_T_ENERGY, I_L_ENERGY);
    intel_close(I_T_ENERGY_END);
    char num[16];
    snprintf(num, sizeof num, "%d", fdb->energy_credits);
    strcat(s, num);
    if (seen) {
        intel_put(rw, xcol, rw->y);
        rw->y += rw->line_h;
    }

    // What B is researching: built unless the game's rules say 0x200 and the debug state is off; written when seen.
    if ((*(uint8_t *)game_at(INTEL_FLAGS) & 0x80) || !(*(uint32_t *)game_at(INTEL_RULES) & 0x200)) {
        game_str_buffer[0] = 0;
        intel_cat(I_T_RESEARCH);
        intel_label(I_L_RESEARCH);
        intel_cat(I_T_COLON);
        intel_cat(I_T_RESEARCH_END);
        say_tech(s, fdb->tech_research_id, 0);
        if (seen) {
            intel_put(rw, xcol, rw->y);
            rw->y += rw->line_h;
        }
    }

    // The Planetary Council votes (not for a faction whose rules say 0x80); the line is written without moving y.
    if (!(db->rule_flags & 0x80)) {
        intel_open(I_T_VOTES, I_L_VOTES);
        (*game_char_upper)(s);
        intel_close(I_T_VOTES_END);
        snprintf(num, sizeof num, "%d", council_votes(fb));
        strcat(s, num);
        intel_put(rw, xcol, rw->y);
    }
    rw->y += rw->line_h + 0x14;

    // The social models, B's pending ones, one a line at the left, from the same y.
    {
        const int32_t *names = (const int32_t *)game_at(INTEL_SOCIAL_NAMES);
        for (int k = 0; k < 4; k++) {
            game_str_buffer[0] = 0;
            intel_cat(I_T_MODEL);
            intel_sid(names[53 * k]);
            intel_close(I_T_MODEL_END);
            intel_sid(names[53 * k + 5 + fdb->se_models_pending[k]]);
            (*game_char_upper)(s);
            intel_put(rw, rw->x + 0x14, rw->y + k * rw->line_h);
        }
    }

    // The other factions B has a commlink with.
    for (int j = 1; j < 8; j++) {
        if (j == fb) continue;
        if (!(fdb->diplo_status[j] & 8)) continue;
        if (!(*(uint8_t *)game_at(INTEL_ALIVE) & (1 << j))) continue;
        if (!seen && j != a && !(game_factions[a].diplo_status[j] & 1)) continue;
        uint32_t t = fdb->diplo_status[j];
        s[0] = 0;
        int last;
        if (t & 0x10) {
            intel_label(I_L_VENDETTA);
            intel_cat(T_SPACE);
            last = I_L_ON;
        } else if (t & 1) {
            strcat(s, game_get_pact(fb));
            intel_cat(T_SPACE);
            last = I_L_OF;
        } else if (t & 2) {
            intel_label(I_L_TREATY);
            intel_cat(T_SPACE);
            last = I_L_WITH;
        } else {
            if (t & 0x10000) {
                intel_label(I_L_INFORMAL);
                intel_cat(T_SPACE);
            }
            intel_label(I_L_TRUCE);
            intel_cat(T_SPACE);
            last = I_L_WITH;
        }
        intel_label(last);
        intel_cat(T_SPACE);
        const struct faction_def *dj = &game_faction_defs[j];
        intel_grammar(dj->leader_female, 0);
        strcat(s, dj->leader_title);
        intel_cat(T_SPACE);
        intel_grammar(dj->leader_female, 0);
        strcat(s, dj->leader_name);
        intel_cat(T_SPACE);
        intel_label(I_L_OF_THE);
        intel_cat(T_SPACE);
        intel_grammar(dj->noun_gender, dj->noun_plural);
        strcat(s, dj->noun);
        intel_put(rw, xcol + 0x7d, rw->y);
        rw->y += rw->line_h;
    }
}

// ---- The energy report ----------------------------------------------------------------------------------------

// The game's words, texts and labels the energy report reads, by address. (The names of the globals the original's
// energy_compute fills in are guesses from where infowin.c shows them.)
enum {
    EN_INCOME = 0x749c0c,    // energy_compute's answer for the faction's income (infowin's "(+N energy)")
    EN_EXPENSE = 0x749ae8,   // another of its answers: the maintenance (infowin's second line)
    EN_FIGURE_A = 0x7492dc,  // two more of its answers, written in the left column's third and fourth lines
    EN_FIGURE_B = 0x749c04,
    EN_LIST_NONE = 0x5f5e0fe, EN_LIST_END = 0x5f5e0ff,  // the ids of the list's heading and total lines

    EN_T_HEAD = 0x686f9c, EN_T_HEAD_END = 0x686fa0, EN_T_SUB = 0x686fa4, EN_T_SUB_END = 0x686fa8,
    EN_T_CREDITS = 0x686fac, EN_T_CREDITS_END = 0x686fb0, EN_T_CREDITS_NUM = 0x686fb4, EN_T_CREDITS_NUM_END = 0x686fb8,
    EN_T_LINE_B = 0x686fbc, EN_T_LINE_B_END = 0x686fc0, EN_T_NUM_B = 0x686fc4, EN_T_NUM_B_END = 0x686fc8,
    EN_T_LINE_C = 0x686fcc, EN_T_LINE_C_END = 0x686fd0, EN_T_NUM_C = 0x686fd4, EN_T_NUM_C_MINUS = 0x686fd8,
    EN_T_NUM_C_END = 0x686fdc, EN_T_LINE_D = 0x686fe0, EN_T_LINE_D_END = 0x686fe4, EN_T_NUM_D = 0x686fe8,
    EN_T_NUM_D_PLUS = 0x686fec, EN_T_NUM_D_END = 0x686ff0, EN_T_SANCTION = 0x686ff4, EN_T_SANCTION_END = 0x686ff8,
    EN_T_SANCTION_NUM = 0x686ffc, EN_T_SANCTION_NUM_END = 0x687000,
    EN_T_INTEREST = 0x687004, EN_T_INTEREST_BON = 0x687010, EN_T_INTEREST_BON2 = 0x687014, EN_T_INTEREST_PEN = 0x687018,
    EN_T_MARK_A = 0x68701c, EN_T_MARK_B = 0x687020,   // what goes before a faction's loan line's label (both "*")
    EN_T_LOAN_PAYMENT = 0x687024, EN_T_LOAN_INCOME = 0x687030,
    EN_T_INCOME_LINE = 0x68703c, EN_T_INCOME_LINE_END = 0x687040, EN_T_INCOME_NUM = 0x687044, EN_T_INCOME_PLUS = 0x687048,
    EN_T_INCOME_NUM_END = 0x68704c,
    EN_T_BASE_HEAD = 0x687050, EN_T_BASE_HEAD_END = 0x687054, EN_T_ROW_BAR = 0x687058, EN_T_ROW_OPEN = 0x68705c,
    EN_T_HALF = 0x687060, EN_T_ROW_CLOSE = 0x687064, EN_T_LIST_HEAD = 0x687068, EN_T_TOTAL_OPEN = 0x68706c,
    EN_T_TOTAL_BAR = 0x687070, EN_T_TOTAL_HALF = 0x687074, EN_T_TOTAL_CLOSE = 0x687078,
    EN_T_FAC_HEAD = 0x68707c, EN_T_FAC_HEAD_END = 0x687080, EN_T_BASE_BAR = 0x687084, EN_T_BASE_OPEN = 0x687088,
    EN_T_BASE_HALF = 0x68708c, EN_T_BASE_CLOSE = 0x687090, EN_T_LIST_HEAD_2 = 0x687094, EN_T_TOTAL2_OPEN = 0x687098,
    EN_T_TOTAL2_BAR = 0x68709c, EN_T_TOTAL2_HALF = 0x6870a0, EN_T_TOTAL2_CLOSE = 0x6870a4,
    EN_T_COLON = 0x682e94,   // ": "
};
enum {
    EN_L_TITLE = 0x2a6, EN_L_SUB = 0x2e7, EN_L_CREDITS = 0x39, EN_L_B = 0x17d, EN_L_C = 0x17e, EN_L_D = 0x17f,
    EN_L_SANCTION_A = 0x465, EN_L_SANCTION_B = 0x1c2, EN_L_SANCTION_NUM = 0x1c7, EN_L_INCOME = 0x3bf, EN_L_UNIT = 0x17b,
    EN_L_LOAN_A = 0x181, EN_L_LOAN_B = 0x1c2, EN_L_BASES_HEAD = 0x2a6, EN_L_BASES_TOTAL = 0x2a7, EN_L_FAC_TITLE = 0x58,
};
// Fields of the faction records and the list's Dialog the report reads by offset.
enum { EN_RULE_NO_INTEREST_BIT = 0x4000, EN_RULE_SANCTION_BIT = 0x80, EN_TREATY_BIT = 0x10 };
enum { EN_DLG_ROW_HEIGHT = 0x48, EN_DLG_ITEM_COUNT = 0xb4, EN_DLG_ATTACH_A = 0x24, EN_DLG_ATTACH_B = 0x28, EN_LISTBOX_DIALOG = 0xa60 };
enum { EN_MAINT_HALVER_PROJECT = 25 };  // game_secret_projects[25] (0x9a6578): a project that halves facilities' upkeep

static void en_cat(const char *t) { strcat(game_str_buffer, t); }
static void en_cat_num(int v) {
    char num[16];
    snprintf(num, sizeof num, "%d", v);  // the original's itoa(v, num, 10)
    strcat(game_str_buffer, num);
}
// The text written at the working place (left, or ending at its right edge), as the report's lines are.
static void en_write_left(struct game_reportwin *rw) {
    buffer_write_l_3(&rw->buf, game_str_buffer, rw->x, rw->y, (int)strlen(game_str_buffer));
}
static void en_write_right(struct game_reportwin *rw) {
    buffer_write_right_l_4(&rw->buf, game_str_buffer, rw->x, rw->y, rw->w, (int)strlen(game_str_buffer));
}
static void en_list_show(struct game_reportwin *rw) {
    UI_VCALL(void(UI_THIS *)(void *, int), list_part(rw, 1), 0x4, 0);  // the ListBox's Win part: show (slot 4)
}

// Does the project that halves facilities' upkeep belong to a base of faction f? (Read at every use, as the original does.)
static int en_halved(int f) {
    int holder = game_secret_projects[EN_MAINT_HALVER_PROJECT];
    return holder >= 0 && game_bases[holder].faction == f;
}

// The report's list (the right half's ListBox, over `r` shrunk 3 on every side): closed and made again with the main font
// in the one colour, and the list's own word at 0x10 put to 0xf2.
static void en_list_open(struct game_reportwin *rw, const struct ui_rect *r) {
    struct game_listbox *l = (struct game_listbox *)rw->list;
    struct game_dialog *dlg = (struct game_dialog *)list_part(rw, 2);
    struct ui_rect in = {r->left + 3, r->top + 3, r->right - 3, r->bottom - 3};
    listbox_close(rw->list);
    dialog_init_3(dlg, (const int32_t *)&in, 0);
    DLG_F(dlg, EN_DLG_ROW_HEIGHT) = rw->line_h + 3;
    struct font *f = font_in(FONT_MAIN);
    dialog_set_font(dlg, f, (int)(uintptr_t)f, (int)(uintptr_t)f);
    dialog_set_text_color(dlg, 0x99, -1, 1, 1);
    dialog_set_text_color2(dlg, 0x99, -1, 1, 1);
    dialog_set_text_color3(dlg, 0x99, -1, 1, 1);
    l->f10 = 0xf2;
}

// The list finished and shown: nothing selected, no items counted, the list attached to the window with the flags
// 0x81020 (the picker's and rating screen's lists have 0x80020), the "end" line selected by its id.
static void en_list_close(struct game_reportwin *rw) {
    struct game_listbox *l = (struct game_listbox *)rw->list;
    struct game_dialog *dlg = (struct game_dialog *)list_part(rw, 2);
    l->f2c = 0;
    l->f14 = -1;
    DLG_F(dlg, EN_DLG_ITEM_COUNT) = 0;
    game_listbox_attach(rw->list + EN_LISTBOX_DIALOG, rw, DLG_F(dlg, EN_DLG_ATTACH_A), DLG_F(dlg, EN_DLG_ATTACH_B), 0x81020);
    listbox_set_selected_id(l, EN_LIST_END);
    en_list_show(rw);
}

// The energy report (F3): in the frame, a heading box over two columns, each with a heading box over a body.
// Left body (text, from its top left corner 6 in): the faction's energy reserves; the two lines energy_compute's income
// and expense come to (the first labelled by its own words, the figure at the right edge); a third and fourth line of its
// answers (the fourth with a plus when above 0); a line of sanctions when the faction is under them; the interest rule's
// note (a bonus or a penalty, the script's paragraph, wrapped) when the faction has the rule; and for every other living
// faction that lends it or borrows from it, a paragraph of the script (a payment or an income, with the leader and the
// faction) after a line giving the net income and the faction's figures. Right body: a ListBox of what the mouse is over
// in the report (ReportWin's hover). When hover is -1 it is first looked up as the faction's first base. For a base (the
// faction has one): the facilities of that base with their upkeep, a heading line and a total; otherwise the hover is a
// facility, and the list is the faction's bases that have it, each with the upkeep it costs there, and the total.
// The list is rebuilt and shown at every redraw. When no faction has a base and hover is -1 the report ends after the left
// column (the right body's box is drawn, nothing is put in it).
//
// Quirks kept: the strcat of the closing text of the credits, expense, third and fourth lines (0x686fb0, 0x686fc0, 0x686fd0,
// 0x686fe4, 0x687040) is made after the line is written and before the buffer is cleared, so it has no effect; the
// interest rule's script is read with the text of the label itself in the buffer; the faction's own record is read for the
// project-halved upkeep through the base number the project's slot holds, whose faction must be the report's (the slot is
// read again at every use); upkeep halved is `n / 2` toward zero with ".5" appended when n is odd; the heading of a hovered
// facility reads its name from the facility table whatever the hover is (the list then has no row when it is 0x41 or
// more); the loop over bases and facilities
// does not stop early when the base's faction is not the report's (it checks at every step); the total of a base's
// facilities (and of the bases, when the hover is a facility) is kept in a local that starts at 0; the box of the right
// column's heading is moved a pixel up and back as the left one's is.
static void UI_THIS reportwin_draw_energy(struct game_reportwin *rw) {
    struct game_buffer *b = &rw->buf;
    int f = word(SCORE_FACTION);
    const struct ui_rect *fr = &rw->frame;
    int lh = rw->line_h;
    int total = 0;
    char *s = game_str_buffer;

    struct ui_rect head = {fr->left + 3, fr->top + 3, fr->right - 3, lh + fr->top + 9};
    int mid = (fr->left + fr->right) / 2 - 1;
    struct ui_rect sub_l = {fr->left + 3, head.bottom + 2, mid, lh + head.bottom + 9};
    struct ui_rect col_l = {fr->left + 3, sub_l.bottom + 2, mid, fr->bottom - 3};
    struct ui_rect col_r = {mid + 3, sub_l.bottom + 2, fr->right - 3, fr->bottom - 3};
    struct ui_rect sub_r = {mid + 3, head.bottom + 2, fr->right - 3, sub_l.bottom};
    buffer_box_sprite(b, (const int32_t *)fr, game_at(FRAME_INNER));
    buffer_box_sprite(b, (const int32_t *)&head, game_at(FRAME_SCORE_BOX));
    buffer_box_sprite(b, (const int32_t *)&sub_l, game_at(FRAME_SCORE_BOX));
    buffer_box_sprite(b, (const int32_t *)&sub_r, game_at(FRAME_SCORE_BOX));
    buffer_box_sprite(b, (const int32_t *)&col_l, game_at(FRAME_SCORE));
    buffer_box_sprite(b, (const int32_t *)&col_r, game_at(FRAME_SCORE));
    buffer_set_text_color(b, 0x99, -1, 1, 1);
    buffer_set_text_color2(b, 0xf2, -1, 1, 1);
    buffer_set_text_color3(b, 0xe1, -1, 1, 1);
    game_energy_compute(f, 0);

    // The heading: "[" the faction's formal name in capitals, " ", a label, "]", centred in the heading box a pixel up.
    const struct faction_def *d = &game_faction_defs[f];
    s[0] = 0;
    en_cat(rtext(EN_T_HEAD));
    *game_parse_gender = d->noun_gender;
    *game_parse_plural = d->noun_plural;
    en_cat(d->formal_name);
    (*game_char_upper)(s);
    en_cat(rtext(T_SPACE));
    en_cat(game_label(EN_L_TITLE));
    en_cat(rtext(EN_T_HEAD_END));
    head.top--, head.bottom--;
    buffer_write_cent_l_7(b, s, (const int32_t *)&head, (int)strlen(s));
    head.top++, head.bottom++;

    s[0] = 0;
    en_cat(rtext(EN_T_SUB));
    en_cat(game_label(EN_L_SUB));
    en_cat(rtext(EN_T_SUB_END));
    sub_l.top--, sub_l.bottom--;
    buffer_write_cent_l_7(b, s, (const int32_t *)&sub_l, (int)strlen(s));
    sub_l.top++, sub_l.bottom++;

    // The left body.
    rw->x = col_l.left + 6;
    rw->y = col_l.top + 6;
    rw->w = col_l.right - col_l.left - 0xc;

    s[0] = 0;
    en_cat(rtext(EN_T_CREDITS));
    en_cat(game_label(EN_L_CREDITS));
    en_cat(rtext(EN_T_COLON));
    en_write_left(rw);
    en_cat(rtext(EN_T_CREDITS_END));  // (no effect: the buffer is cleared next)
    s[0] = 0;
    en_cat(rtext(EN_T_CREDITS_NUM));
    en_cat_num(game_factions[f].energy_credits);
    en_cat(rtext(EN_T_CREDITS_NUM_END));
    en_write_right(rw);

    rw->y += 2 * lh;
    s[0] = 0;
    en_cat(rtext(EN_T_LINE_B));
    en_cat(game_label(EN_L_B));
    en_cat(rtext(EN_T_COLON));
    en_write_left(rw);
    en_cat(rtext(EN_T_LINE_B_END));  // (no effect)
    s[0] = 0;
    en_cat(rtext(EN_T_NUM_B));
    en_cat_num(word(EN_EXPENSE));
    en_cat(rtext(EN_T_NUM_B_END));
    en_write_right(rw);

    rw->y += lh;
    s[0] = 0;
    en_cat(rtext(EN_T_LINE_C));
    en_cat(game_label(EN_L_C));
    en_cat(rtext(EN_T_COLON));
    en_write_left(rw);
    en_cat(rtext(EN_T_LINE_C_END));  // (no effect)
    s[0] = 0;
    en_cat(rtext(EN_T_NUM_C));
    en_cat(rtext(EN_T_NUM_C_MINUS));
    en_cat_num(word(EN_FIGURE_A));
    en_cat(rtext(EN_T_NUM_C_END));
    en_write_right(rw);

    rw->y += lh;
    s[0] = 0;
    en_cat(rtext(EN_T_LINE_D));
    en_cat(game_label(EN_L_D));
    en_cat(rtext(EN_T_COLON));
    en_write_left(rw);
    en_cat(rtext(EN_T_LINE_D_END));  // (no effect)
    s[0] = 0;
    en_cat(rtext(EN_T_NUM_D));
    if (word(EN_FIGURE_B) > 0) en_cat(rtext(EN_T_NUM_D_PLUS));
    en_cat_num(word(EN_FIGURE_B));
    en_cat(rtext(EN_T_NUM_D_END));
    en_write_right(rw);

    const struct faction_data *me = &game_factions[f];
    if (me->sanction_turns != 0) {
        rw->y += 2 * lh;
        s[0] = 0;
        en_cat(rtext(EN_T_SANCTION));
        en_cat(game_label((d->rule_flags & EN_RULE_SANCTION_BIT) ? EN_L_SANCTION_A : EN_L_SANCTION_B));
        en_cat(rtext(EN_T_COLON));
        en_cat(rtext(EN_T_SANCTION_END));
        (*game_char_upper)(s);
        en_write_left(rw);
        s[0] = 0;
        en_cat(rtext(EN_T_SANCTION_NUM));
        en_cat_num(me->sanction_turns);
        en_cat(rtext(T_SPACE));
        en_cat(game_label(EN_L_SANCTION_NUM));
        en_cat(rtext(EN_T_SANCTION_NUM_END));
        en_write_right(rw);
    }

    // The interest rule's note, if the faction has the rule: the script's paragraph, wrapped, and two lines below it.
    int shown = 0;
    if (d->rule_flags & EN_RULE_NO_INTEREST_BIT) {
        rw->y += lh;
        shown = 1;
        int bonus = d->rule_interest;
        game_parse_num(0, bonus);
        s[0] = 0;
        en_cat(rtext(EN_T_INTEREST));
        if (bonus >= 0) {
            en_cat(rtext(EN_T_INTEREST_BON));
            if (bonus == 0) en_cat(rtext(EN_T_INTEREST_BON2));
        } else {
            en_cat(rtext(EN_T_INTEREST_PEN));
        }
        game_parse_it(*game_script_file, s);
        buffer_wrap_flying(b, s, rw->x, rw->y, rw->w);
        buffer_wrap_flying_flush(b);
        rw->y += 2 * lh;
    }

    // A paragraph for every other living faction with a loan to or from the faction.
    for (int i = 1; i < 8; i++) {
        uint32_t alive = *game_factions_alive;
        if (i == f || !(alive & (1u << i)) || !(alive & (1u << f))) continue;
        const struct faction_data *other = &game_factions[i];
        if (me->loan_balance[i] == 0 && other->loan_balance[f] == 0) continue;
        const struct faction_def *od = &game_faction_defs[i];
        if (!shown) {
            rw->y += 10;
            shown = 1;
        }
        rw->y += 2 * lh;
        s[0] = 0;
        if (me->diplo_status[i] & EN_TREATY_BIT) {
            en_cat(rtext(EN_T_MARK_A));
            en_cat(game_label(EN_L_LOAN_A));
            en_cat(rtext(T_SPACE));
        } else if ((me->loan_balance[i] != 0 && other->sanction_turns != 0) ||
                   (other->loan_balance[f] != 0 && me->sanction_turns != 0)) {
            en_cat(rtext(EN_T_MARK_B));
            en_cat(game_label(EN_L_LOAN_B));
            en_cat(rtext(T_SPACE));
        }
        game_parse_says(3, s, -1, -1);
        *game_parse_gender = od->leader_female;
        *game_parse_plural = 0;
        game_parse_says(0, (char *)od->leader_title, -1, -1);
        *game_parse_gender = od->leader_female;
        *game_parse_plural = 0;
        game_parse_says(1, (char *)od->leader_name, -1, -1);
        *game_parse_gender = od->noun_gender;
        *game_parse_plural = od->noun_plural;
        game_parse_says(2, (char *)od->noun, -1, -1);
        game_parse_num(1, me->loan_balance[i] != 0 ? me->loan_balance[i] : other->loan_balance[f]);
        game_parse_num(0, me->loan_balance[i] != 0 ? me->loan_payment[i] : other->loan_payment[f]);
        game_parse_it(*game_script_file, rtext(me->loan_balance[i] != 0 ? EN_T_LOAN_PAYMENT : EN_T_LOAN_INCOME));
        buffer_wrap_flying(b, s, rw->x, rw->y, rw->w);
        buffer_wrap_flying_flush(b);
    }

    // The income line, last in the left column.
    rw->y += 2 * lh;
    s[0] = 0;
    en_cat(rtext(EN_T_INCOME_LINE));
    en_cat(game_label(EN_L_INCOME));
    en_cat(rtext(EN_T_COLON));
    en_write_left(rw);
    en_cat(rtext(EN_T_INCOME_LINE_END));  // (no effect)
    s[0] = 0;
    en_cat(rtext(EN_T_INCOME_NUM));
    if (word(EN_INCOME) > 0) en_cat(rtext(EN_T_INCOME_PLUS));
    en_cat_num(word(EN_INCOME));
    en_cat(game_label(EN_L_UNIT));
    en_cat(rtext(EN_T_INCOME_NUM_END));
    en_write_right(rw);

    // What the right body shows is chosen by the hover. With none (-1), look for the faction's first base.
    if (rw->hover == -1) {
        rw->hover_base = 0;
        for (int k = 0; k < *game_base_count; k++) {
            if (game_bases[k].faction == word(SCORE_FACTION)) {
                rw->hover_base = 1;
                rw->hover = k;
                break;
            }
        }
    }
    if (rw->hover == -1) return;

    int has_base = rw->hover_base;
    rw->x = col_r.left + 6;
    rw->y = col_r.top + 6;
    rw->w = col_r.right - col_r.left - 0xc;
    en_list_open(rw, &col_r);

    if (has_base) {
        // The hover is a base: its name over the list, then each facility it has with its upkeep.
        int base = rw->hover;
        s[0] = 0;
        en_cat(rtext(EN_T_BASE_HEAD));
        say_base(s, base);
        (*game_char_upper)(s);
        en_cat(rtext(T_SPACE));
        en_cat(game_label(EN_L_BASES_HEAD));
        en_cat(rtext(EN_T_BASE_HEAD_END));
        sub_r.top--, sub_r.bottom--;
        buffer_write_cent_l_7(b, s, (const int32_t *)&sub_r, (int)strlen(s));
        sub_r.top++, sub_r.bottom++;
        for (int j = 0; j < 0x41; j++) {
            if (game_bases[base].faction != word(SCORE_FACTION)) continue;
            int off;
            uint32_t mask;
            bitmask(j, &off, &mask);
            if (!(game_bases[base].facilities_built[off] & (uint8_t)mask)) continue;
            s[0] = 0;
            game_say_fac(s, j, 0);
            en_cat(rtext(EN_T_ROW_BAR));
            en_cat(rtext(EN_T_ROW_OPEN));
            int cost = fac_maint(j, word(SCORE_FACTION));
            if (en_halved(word(SCORE_FACTION))) {
                total += cost;
                en_cat_num(cost / 2);
                if (cost & 1) en_cat(rtext(EN_T_HALF));
            } else {
                en_cat_num(cost);
                total += cost;
            }
            en_cat(rtext(EN_T_ROW_CLOSE));
            game_listbox_item(rw->list, s, j);
        }
        game_listbox_item(rw->list, rtext(EN_T_LIST_HEAD), EN_LIST_NONE);
        s[0] = 0;
        en_cat(rtext(EN_T_TOTAL_OPEN));
        en_cat(game_label(EN_L_BASES_TOTAL));
        en_cat(rtext(EN_T_COLON));
        en_cat(rtext(EN_T_TOTAL_BAR));
        if (en_halved(word(SCORE_FACTION))) {
            en_cat_num(total / 2);
            if (total & 1) en_cat(rtext(EN_T_TOTAL_HALF));
        } else {
            en_cat_num(total);
        }
        en_cat(rtext(EN_T_TOTAL_CLOSE));
        game_listbox_item(rw->list, s, EN_LIST_END);
    } else {
        // The hover is a facility: its name over the list, then each base of the faction that has it, with the upkeep.
        int fac = rw->hover;
        s[0] = 0;
        en_cat(rtext(EN_T_FAC_HEAD));
        game_say_fac(s, fac, 0);
        (*game_char_upper)(s);
        en_cat(rtext(T_SPACE));
        en_cat(game_label(EN_L_FAC_TITLE));
        en_cat(rtext(EN_T_FAC_HEAD_END));
        (*game_char_upper)(s);
        sub_r.top--, sub_r.bottom--;
        buffer_write_cent_l_7(b, s, (const int32_t *)&sub_r, (int)strlen(s));
        sub_r.top++, sub_r.bottom++;
        for (int k = 0; k < *game_base_count; k++) {
            if (game_bases[k].faction != word(SCORE_FACTION) || fac >= 0x41) continue;
            int off;
            uint32_t mask;
            bitmask(fac, &off, &mask);
            if (!(game_bases[k].facilities_built[off] & (uint8_t)mask)) continue;
            s[0] = 0;
            say_base(s, k);
            en_cat(rtext(EN_T_BASE_BAR));
            en_cat(rtext(EN_T_BASE_OPEN));
            int cost = fac_maint(fac, word(SCORE_FACTION));
            if (en_halved(word(SCORE_FACTION))) {
                total += cost;
                en_cat_num(cost / 2);
                if (cost & 1) en_cat(rtext(EN_T_BASE_HALF));
            } else {
                en_cat_num(cost);
                total += cost;
            }
            en_cat(rtext(EN_T_BASE_CLOSE));
            game_listbox_item(rw->list, s, k + 0x400);
        }
        game_listbox_item(rw->list, rtext(EN_T_LIST_HEAD_2), EN_LIST_NONE);
        s[0] = 0;
        en_cat(rtext(EN_T_TOTAL2_OPEN));
        en_cat(game_label(EN_L_BASES_TOTAL));
        en_cat(rtext(EN_T_COLON));
        en_cat(rtext(EN_T_TOTAL2_BAR));
        if (en_halved(word(SCORE_FACTION))) {
            en_cat_num(total / 2);
            if (total & 1) en_cat(rtext(EN_T_TOTAL2_HALF));
        } else {
            en_cat_num(total);
        }
        en_cat(rtext(EN_T_TOTAL2_CLOSE));
        game_listbox_item(rw->list, s, EN_LIST_END);
    }
    en_list_close(rw);
}

// ---- The base operations report -------------------------------------------------------------------------------

enum {
    OPS_ORDER = 0x8a418c,       // ReportIf's pairs: the first word of each four is a base, in the order the report lists them
    RIOT_BASE = 0x9a658c,       // a base the game keeps: a riot is not marked while it is one of the faction's
    ICON_SCALE = 0x691e6c, ICON_SCALE_DIV = 0x691e70,  // the icons' scale, a numerator and a denominator (none when not above 0)
    FAC_PICS = 0x787200, FAC_PIC_H = 0x78721c,  // the facilities' pictures (0x2c each) and the first one's height
    FRAME_GOVERNOR = 0x78dac8,  // a box frame for each of the governor's four modes, 0x78 bytes apart
    FACES_ALIEN = 0x75b180,     // the progenitors' faces: talent, worker, drone, superdrone (0x2c apart)
    FACES_ALIEN_SPECIALIST = 0x75b710,
    FACES_TALENT = 0x776420,    // the faces' looks, 0xb0 apart (four faces each: talent, worker, drone, superdrone)
    FACES_SPECIALIST = 0x779b78,
    OBJECTIVE_COLORS = 0x68f9f0,  // a text colour for each faction
    T_OPS_HEAD = 0x6870a8, T_OPS_SORT = 0x6870ac, T_OPS_HEAD_END = 0x6870b0, T_GOLDEN = 0x6870b4, T_OF = 0x6870b8,
    T_COLON = 0x682e94,
    L_OPS = 0x2b3, L_OBJECTIVE = 0x382, L_GOVERNOR = 0x209, L_GOVERNOR_OFF = 0x2ff, L_TURNS = 0x31, L_NOTHING = 0x43,
    STOCKPILE = 0x45,           // the facility whose minerals so far are shown as none
    OPS_PRODUCTION = 0x8b3, OPS_CITIZENS = 0x8b4, OPS_UNITS = 0x8b5,  // the three buttons over the report (group_a's ids)
};

// The game's little random number generator (0x625730 .. 0x625770): a word of state, a linear congruence, and a number from
// lo to hi (swapped if need be) taken from the low 16 bits of the state (never hi itself).
static int rand_range(uint32_t *state, int lo, int hi) {
    if (lo > hi) {
        int t = lo;
        lo = hi, hi = t;
    }
    *state = *state * 0x19660d + 0x3c6ef35f;
    return (int)(((uint32_t)(hi - lo) * (*state & 0xffff)) >> 16) + lo;
}

static struct game_sprite *sprite_at(uint32_t table, int i) { return (struct game_sprite *)game_at(table) + i; }
static void face(struct game_buffer *b, struct game_sprite *s, int x, int y) { sprite_draw_3(s, b, s->key, x, y); }

// The governor's mode a base's governor word has on (bits 24 to 27, the first one set), or -1 when the governor is off or
// has none.
static int governor_mode(uint32_t gov) {
    if (!(gov & 0x80000000u)) return -1;
    for (int c = 0; c < 4; c++)
        if (gov & (0x1000000u << c)) return c;
    return -1;
}

// The k-th specialist of the current base, from the last: the type its word holds, or for the 17th on the best one.
static int specialist_type(const struct base *cb, int k) {
    if (k >= 16) return game_best_specialist();
    return (int)(cb->specialist_types[k >> 3] >> ((k & 7) * 4)) & 0xf;
}

// A row of the base's citizens, right to left from the window's working place: the specialists, the drones (the
// superdrones first), the workers and the talents, each `step` further left and each a hot spot of the list's index
// `index` (a box `step` wide and `h` high). The progenitors' faces are one set; the others are one of three looks at
// random for each face but the specialists.
static void ops_citizens(struct game_reportwin *rw, int index, int step, int h, int alien, uint32_t *random) {
    struct game_buffer *b = &rw->buf;
    for (int j = 0; j < (*game_current_base)->specialist_total; j++) {
        rw->x -= step;
        spot_add(&rw->spot, index, 0, rw->x, rw->y, step, h);
        int t = specialist_type(*game_current_base, (*game_current_base)->specialist_total - j - 1);
        face(b, sprite_at(alien ? FACES_ALIEN_SPECIALIST : FACES_SPECIALIST, t), rw->x, rw->y);
    }
    for (int j = 0; j < (*game_current_base)->drone_total; j++) {
        rw->x -= step;
        spot_add(&rw->spot, index, 0, rw->x, rw->y, step, h);
        int look = alien ? 0 : rand_range(random, 0, 2) * 4;
        face(b, sprite_at(alien ? FACES_ALIEN : FACES_TALENT, look + 2 + (j < (*game_current_base)->superdrone_total)), rw->x, rw->y);
    }
    for (int j = 0;; j++) {
        const struct base *cb = *game_current_base;
        int drones = cb->drone_total < 0 ? 0 : cb->drone_total;
        if (j >= cb->pop_size - cb->talent_total - cb->specialist_total - drones) break;
        rw->x -= step;
        spot_add(&rw->spot, index, 0, rw->x, rw->y, step, h);
        int look = alien ? 0 : rand_range(random, 0, 2) * 4;
        face(b, sprite_at(alien ? FACES_ALIEN : FACES_TALENT, look + 1), rw->x, rw->y);
    }
    for (int j = 0; j < (*game_current_base)->talent_total; j++) {
        rw->x -= step;
        spot_add(&rw->spot, index, 0, rw->x, rw->y, step, h);
        int look = alien ? 0 : rand_range(random, 0, 2) * 4;
        face(b, sprite_at(alien ? FACES_ALIEN : FACES_TALENT, look), rw->x, rw->y);
    }
}

// A box for each of the faction's bases, in the order of ReportIf's sorted list, a page at a time with the scroll bar when
// they are more than the window holds; the three buttons over it (production, citizens, garrison) are shown. A base's
// box has its picture in a small box at the left (framed in the governor's mode colour when the governor is on), its
// name (in red in a drone riot, unless the base the game keeps at 0x9a658c is one of the faction's; marked with the
// golden age's text and colour when it has no drones, more than 2 citizens and at least half of them talents), under it
// whether it is an objective or else the governor's mode (or that it is off), and then by the button chosen: what it
// builds (the picture, the name, the minerals so far of the cost, and the turns left), its citizens, or the units on its
// square. The two boxes are hot spots (the base's number plus 0x400 and plus 0xc00; the faces are spots of the list's
// index, a unit one of the base's number plus 0x800 with the unit as its kind), and both are drawn highlighted when the
// base's bit in the window's set of marked bases is set. Each base is made the current base (and worked out) as it is
// drawn.
// Quirks kept: the faction compared for each base is read from the game again (not the one the heading names); the
// objective's colour is that of the faction of the base whose number is the list's index, not the listed base; the
// minerals so far of a row that builds a unit show as none when the last row before it that builds a facility builds the
// energy stockpile (the original keeps the facility in a slot a unit's row never sets: here it starts at 0, where the
// original's holds whatever the stack had); the scroll bar is wanted when the bases fill the window exactly; the faces are seeded from the clock.
static void UI_THIS reportwin_draw_ops(struct game_reportwin *rw) {
    struct game_buffer *b = &rw->buf;
    int f = word(SCORE_FACTION);
    uint32_t random = 0;
    random = game_time_get_time();
    rw->cell_w = rw->cell_h = 0x28;
    const struct ui_rect *fr = &rw->frame;
    int lh = rw->line_h;
    struct ui_rect top = {fr->left, fr->top, fr->right, fr->top + lh + 0x22};
    struct ui_rect head = {fr->left + 3, fr->top + 3, fr->right - 3, fr->top + lh + 9};
    struct ui_rect body = {fr->left, fr->top + lh + 0x24, fr->right, fr->bottom};
    struct ui_rect pic = {fr->left + 3, body.top + 3, fr->left + 0x2b, body.top + 3 + 0x28};
    struct ui_rect row = {fr->left + 0x2d, body.top + 3, fr->right - 3, body.top + 3 + 0x28};
    buffer_box_sprite(b, (const int32_t *)&top, game_at(FRAME_SCORE));
    buffer_box_sprite(b, (const int32_t *)&head, game_at(FRAME_SCORE_BOX));
    buffer_box_sprite(b, (const int32_t *)&body, game_at(FRAME_SCORE));
    int step = rw->cell_h + 2;
    int rows = reportwin_ops_rows(body.top, body.bottom, step);
    for (int i = 0; i < 3; i++) UI_VCALL(void(UI_THIS *)(void *, int), &rw->button_b[i], 4, 0);

    int count = game_factions[f].base_count;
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
        rw->scroll_hi = count - 1;
        scroll_set_range(sc, 0, count - 1);
        sc->paging = rw->scroll_page;
        scroll_set_pos(sc, rw->scroll_pos);
        rw->changed = 0;
    }
    spot_kill_type(&rw->spot, 0);
    rw->spot.count = 0;

    char *s = game_str_buffer;
    s[0] = 0;
    strcat(s, rtext(T_OPS_HEAD));
    strcat(s, game_faction_defs[f].adjective);
    strcat(s, rtext(T_SPACE));
    strcat(s, game_label(L_OPS));
    if (rw->ops_sort) {
        strcat(s, rtext(T_SPACE));
        strcat(s, rtext(T_OPS_SORT));
        strcat(s, rtext(T_SPACE));
        if ((unsigned)(rw->ops_sort - 1) < 8) strcat(s, game_label(reportwin_ops_labels[rw->ops_sort - 1]));
    }
    (*game_char_upper)(s);
    strcat(s, rtext(T_OPS_HEAD_END));
    head.top--, head.bottom--;
    buffer_write_cent_l_7(b, s, (const int32_t *)&head, (int)strlen(s));
    head.top++, head.bottom++;

    const struct game_reportif *ri = game_at(REPORTIF);
    char num[16];
    int shown = -1, last_id = 0;
    for (int i = 0; i < *game_base_count; i++) {
        int base = ri->pairs[i][0];
        if (game_bases[base].faction != word(SCORE_FACTION)) continue;
        shown++;
        if (shown < rw->scroll_pos || shown >= rw->scroll_pos + rows) continue;
        if (shown > rw->scroll_pos) {
            row.top += step, row.bottom += step;
            pic.top += step, pic.bottom += step;
        }
        struct ui_rect *fc = &rw->frame_copy;
        *fc = (struct ui_rect){pic.left, row.top, row.right - row.left + pic.right + 3, row.bottom};
        spot_add(&rw->spot, base + 0x400, 0, fc->left, fc->top, fc->right - fc->left, fc->bottom - fc->top);
        spot_add(&rw->spot, base + 0xc00, 0, pic.left, pic.top, pic.right - pic.left, pic.bottom - pic.top);
        if (rw->zeroed[base / 32] & (1u << (base % 32))) {
            buffer_box_sprite(b, (const int32_t *)&row, game_at(FRAME_HILITE));
            buffer_box_sprite(b, (const int32_t *)&row, game_at(FRAME_HILITE_2));
            buffer_box_sprite(b, (const int32_t *)&pic, game_at(FRAME_HILITE));
            buffer_box_sprite(b, (const int32_t *)&pic, game_at(FRAME_HILITE_2));
        } else {
            buffer_box_sprite(b, (const int32_t *)&row, game_at(FRAME_SCORE_BOX));
            buffer_box_sprite(b, (const int32_t *)&pic, game_at(FRAME_SCORE_BOX));
        }
        int mode = governor_mode(game_bases[base].governor);
        if (mode >= 0) {
            pic.left++, pic.right--, pic.top++, pic.bottom--;
            buffer_box_sprite(b, (const int32_t *)&pic, (void *)((uint8_t *)game_at(FRAME_GOVERNOR) + 0x78 * mode));
            pic.left--, pic.right++, pic.top--, pic.bottom++;
        }
        int half = step / 2;
        int text_y = half - rw->line_h / 2 + row.top;

        int pw = word(ICON_SCALE) > 0 ? word(ICON_SCALE) * 100 / word(ICON_SCALE_DIV) : 0x3e;
        rw->x = (rw->cell_w - pw) / 2 + pic.left + 1;
        int ph = word(ICON_SCALE) > 0 ? word(ICON_SCALE) * 75 / word(ICON_SCALE_DIV) : 0x2e;
        rw->y = (rw->cell_h - ph) / 2 + pic.top + 1;
        game_base_draw(b, base, rw->x, rw->y, -6, 0x40);
        buffer_set_text_color(b, 0xe1, -1, 1, 1);
        buffer_set_font(b, font_in(FONT_UNITS), font_in(FONT_MAIN), font_in(FONT_UNITS), NULL);
        set_base(base);
        base_compute(0);
        s[0] = 0;
        say_base(s, base);
        const struct base *cb = *game_current_base;
        int talents = cb->talent_total;
        if (cb->drone_total > talents) {
            int kept = word(RIOT_BASE);
            if (!(kept >= 0 && game_bases[kept].faction == f)) {
                buffer_set_text_color(b, 0xf9, -1, 1, 1);
                goto named;
            }
        }
        if (cb->drone_total == 0 && cb->pop_size > 2 && talents >= (cb->pop_size + 1) / 2) {
            strcat(s, rtext(T_GOLDEN));
            buffer_set_text_color(b, 0xff, -1, 1, 1);
        }
    named:
        rw->x = row.left + 5;
        (*game_char_upper)(s);
        buffer_write_l_3(b, s, rw->x, row.top + 5, (int)strlen(s));

        s[0] = 0;
        if (is_objective(base) && !(*game_rules & 0x20000000)) {
            buffer_set_text_color(b, word(OBJECTIVE_COLORS + 4 * game_bases[i].faction), -1, 1, 1);
            strcat(s, game_label(L_OBJECTIVE));
            (*game_char_upper)(s);
        } else if (game_bases[base].governor & 0x80000000u) {
            int c = governor_mode(game_bases[base].governor);
            if (c >= 0) {
                buffer_set_text_color(b, game_mandate_color(c), -1, 1, 1);
                strcat(s, game_label(L_GOVERNOR + c));
            }
        } else {
            buffer_set_text_color(b, 0xe1, -1, 1, 1);
            strcat(s, game_label(L_GOVERNOR_OFF));
        }
        buffer_write_l_3(b, s, rw->x + 0x14, row.bottom - rw->line_h - 1, (int)strlen(s));
        rw->x += 0xc0;

        int show = rw->group_a.sel;
        if (show == OPS_PRODUCTION) {
            int q = (*game_current_base)->queue[0];
            if (q >= 0) {
                int veh = veh_fake(q, (*game_current_base)->faction);
                game_veh_draw(b, veh, rw->x, rw->y + 4, -8, 0x4c, 0);
            } else {
                last_id = -q;
                struct game_sprite *p;
                int den, colour;
                if (last_id < 0x46) {
                    den = word(FAC_PIC_H);
                    p = sprite_at(FAC_PICS, last_id);
                    colour = game_mandate_color(prodpicker_facility_kind(last_id));
                } else {
                    den = word(PIC_H);
                    p = sprite_at(SECRET_PICS, last_id - 70);
                    colour = game_mandate_color(1);
                }
                sprite_draw_mono(p, b, p->key, rw->x + 8, rw->y + 4, colour, row.bottom - row.top - 2, den);
            }
            struct font *fu = font_in(FONT_UNITS);
            buffer_set_font(b, fu, fu, fu, NULL);
            s[0] = 0;
            int cost, id;
            if (q >= 0) {
                strcat(s, game_protos[q].name);
                int unused;
                cost = game_veh_cost(q, *game_current_base_id, &unused);
                const struct unit_proto *u = &game_protos[q];
                buffer_set_text_color(b, game_mandate_color(prodpicker_unit_kind(q, u->flags, u->plan)), -1, 1, 1);
                id = last_id;
            } else {
                last_id = -q;
                cost = game_facilities[last_id].cost;
                strcat(s, game_strings_get(game_strings, game_facilities[last_id].name));
                buffer_set_text_color(b, game_mandate_color(prodpicker_facility_kind(last_id)), -1, 1, 1);
                id = last_id;
            }
            rw->x += 0x3c;
            buffer_write_l_3(b, s, rw->x, text_y, (int)strlen(s));
            buffer_set_text_color(b, 0xf2, -1, 1, 1);
            s[0] = 0;
            strcat(s, rtext(T_OPEN));
            snprintf(num, sizeof num, "%d", id == STOCKPILE ? 0 : (*game_current_base)->minerals);
            strcat(s, num);
            strcat(s, rtext(T_OF));
            int total = cost_factor((*game_current_base)->faction, 1, -1) * cost;
            snprintf(num, sizeof num, "%d", total);
            strcat(s, num);
            strcat(s, rtext(T_CLOSE));
            for (int k = 0; k < 4; k++) strcat(s, rtext(T_SPACE));
            cb = *game_current_base;
            if (cb->surplus[1] <= 0) {
                strcat(s, game_label(L_NOTHING));
            } else {
                strcat(s, game_label(L_TURNS));
                strcat(s, rtext(T_COLON));
                strcat(s, rtext(T_SPACE));
                snprintf(num, sizeof num, "%d", reportwin_ops_turns(total, cb->minerals, cb->surplus[1]));
                strcat(s, num);
            }
            buffer_write_right_l_5(b, s, row.right - 4, text_y, (int)strlen(s));
        } else if (show == OPS_CITIZENS) {
            int across = reportwin_ops_spacing(row.right - row.left - 0xe2, (*game_current_base)->pop_size, 0x22);
            rw->x = across + row.right - 0x20;
            rw->y = row.bottom - half - 0x12;
            int alien = *game_expansion && (game_faction_defs[f].rule_flags & RULE_FLAG_ALIEN);
            ops_citizens(rw, i, across, step, alien, &random);
        } else if (show == OPS_UNITS) {
            const struct base *cb = *game_current_base;
            int veh = game_veh_at(cb->x, cb->y);
            int across = reportwin_ops_spacing(row.right - row.left - 0xe8, game_stack_check(veh, 1, -1, -1, -1), 0x28);
            rw->x = across + row.right - 0x2d;
            rw->y = row.top;
            if (veh < 0) continue;
            while (game_vehs[veh].prev_in_stack >= 0) veh = game_vehs[veh].prev_in_stack;
            if (veh < 0) continue;
            do {
                rw->x -= across;
                game_veh_draw(b, veh, rw->x, rw->y, -8, 8, 0);
                spot_add(&rw->spot, base + 0x800, veh, rw->x, rw->y, across, step);
                veh = game_vehs[veh].next_in_stack;
            } while (veh >= 0);
        }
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

// The energy report's lists picked (the panel's two lists, whose ids say what they hold, notify the window): a facility
// (an id under 0x400) becomes the hover with the bases' list cleared and the facilities' list showing it; a base (0x400
// up) becomes the hover as its number with the facilities' list cleared; the ids from 0x5f5e0fe up only pick the last
// row (0x5f5e0ff) of the window's own list, nothing else. Then the energy report drawn again (reset first) and the
// window updated. No scene's click was found to reach it, so reportwin_energy.scene
// calls it by hand (open entries report_select_fac, _base and _last); the hover one further showed in "select-fac".
static void UI_THIS reportwin_on_selected(struct game_reportwin *rw, int id, int unused) {
    (void)unused;
    struct game_listbox *list_a = game_at(0x890208), *list_b = game_at(0x890d5c);
    if (id < 0x400) {
        rw->hover = id;
        rw->hover_base = 0;
        listbox_set_selected_pos(list_a, -1, 1);
        listbox_set_selected_id(list_b, id);
    } else if (id >= 0x5f5e0fe) {
        listbox_set_selected_id((struct game_listbox *)rw->list, 0x5f5e0ff);
        return;
    } else {
        rw->hover = id - 0x400;
        rw->hover_base = 1;
        listbox_set_selected_id(list_a, id);
        listbox_set_selected_pos(list_b, -1, 1);
    }
    reportwin_reset(rw);
    reportwin_draw_energy(rw);
    graphic_win_soft_update_2(&rw->win);
}

// A double click: on a hot spot of the base operations report whose id is a base's (0x400 up, under 0x800), the base
// window opens on that base. The spot check writes its answers over the two coordinates (the original's arguments).
static void UI_THIS reportwin_on_left_double_click(struct game_reportwin *rw, int x, int y) {
    if (spot_check(&rw->spot, x, y, &y, &x) < 0) return;
    if (*(int32_t *)game_at(0x885f40) != REPORT_OPS || y < 0x400 || y - 0x400 >= 0x400) return;
    game_base_win_zoom(game_at(0x6a7628), y - 0x400, 0);
}

// A group of the window's buttons clicked: the second timer stopped (the orbit view's dots), then for group 4 (the base
// operations report's modes) the mode kept (0x8a4178, the third argument), and the window drawn again; for group 6 (the
// orbital report's views) the panel is also drawn again, ReportIf's reset and its panel of the shown report, through
// their addresses (which the hooks take to reportif.c), and the main interface's window updated, as for any report
// number up to the score's (none for the "nothing" report, but the update).
static void UI_THIS reportwin_on_group_clicked(struct game_reportwin *rw, int group, int unused, int id) {
    (void)unused;
    time_stop(&rw->timer_b[0]);
    if (group == 4) *(int32_t *)game_at(0x8a4178) = id;
    redraw(rw);
    if (group != 6) return;
    void *ri = game_at(0x885f38);
    ((void(UI_THIS *)(void *))game_at(0x4a3d20))(ri);
    unsigned report = *(uint32_t *)game_at(0x885f40);
    if (report <= REPORT_SCORE && report != REPORT_NONE) game_reportif_draw[report](ri);
    graphic_win_soft_update_2(game_at(0x7ae820));
}

// The mouse over one of the labs report's tech buttons, or leaving it (on): only in the labs report, for the buttons from
// id 0x378 (the selected tech's and the trees': button k is tab[k]). The button's place (its window's rectangle, at 0x3c
// of the button) is copied to frame_copy and made 3 larger on each side; the box around the selected tech's text (the
// tree's numbers at 0xa24: its height, and the rectangle at 0xa28) and then frame_copy are framed with the lit frame
// (0x78d5f0) when the mouse is over, the plain one (0x78d5a0) when it left, and the line between them drawn again by
// labs_line, lit or not: from the button to the tech's box for the trees before it (k under 3), from the tech's box to
// the button after. The window is the Datalinks' (0x703ea0) when the main interface is in its mode 8, else this one; its
// update follows. Quirks kept: labs_line is given the button's top for the before-trees' arrow height and the other
// layout numbers as the original passes them, the box's insides (3 smaller) are worked out and never used.
static void UI_THIS reportwin_on_button_passover(struct game_reportwin *rw, int id, int on) {
    void *w = rw;
    if (((int32_t *)game_at(0x7ae778))[*(int32_t *)game_at(0x7d392c)] == 8) w = game_at(0x703ea0);
    if (*(int32_t *)game_at(0x885f40) != REPORT_LABS || id < 0x378) return;
    int k = id - 0x378;
    struct ui_rect *fc = &rw->frame_copy;
    *fc = *(const struct ui_rect *)((const uint8_t *)&rw->tab[k] + 0x13c);  // the button's rectangle (its Win's, at 0x13c)
    const int32_t *n = LABS_N(rw);
    int a1, a2, a3, a4;
    if (k < 3) {
        a1 = n[1], a2 = n[3], a3 = fc->left, a4 = fc->top;
    } else {
        a1 = fc->left, a2 = fc->top, a3 = n[1], a4 = n[3];
    }
    fc->left -= 3, fc->top -= 3, fc->right += 3, fc->bottom += 3;
    int t = (rw->fa24[4] + rw->fa24[2] - rw->fa24[0]) / 2 - 3;
    struct ui_rect box = {rw->fa24[1] - 3, t - 6, LABS_TEXT_W(rw) + rw->fa24[1] + 3, rw->fa24[0] + t + 9};
    struct game_buffer *buf = (struct game_buffer *)((uint8_t *)w + 0x444);
    void *frame = game_at(on ? 0x78d5f0 : 0x78d5a0);
    buffer_box_sprite(buf, (const int32_t *)&box, frame);
    buffer_box_sprite(buf, (const int32_t *)fc, frame);
    labs_line(rw, a1, a2, a3, a4, rw->cell_w, rw->cell_h, on ? 1 : 0);
    graphic_win_soft_update_2(w);
}

static void sat_attack_dialog(int faction, int target, int kind);

// The window's buttons clicked. Below id 0x378 (the window's own buttons), and only when the main interface is not in the
// Datalinks' mode (8): Close (9) lets the modal loop go (ReportWin's, by its global address) and gives the main interface
// its mode back; Datalinks (1) opens the Datalinks on the page of what the report shows: the intelligence report the
// faction's (page 0xf, the word at 0x8a4164), labs the selected tech (page 0xe; the tech 0x3e when none), energy page 0 at
// 0x2b, base operations page 0xa at 0x1d, the secret projects the hovered one (page 0xb: a facility's or project's number
// plus 0x46, 0x47 when nothing is hovered; for a base's id, 0x400 up, minus its production's queue word), orbital the
// Sky Hydroponics Lab's technology (page 0xe), military page 3 at 7, the score page 1 at 4. From 0x378 up, in the labs
// report the tech buttons: the first two pick the selected tech's prerequisites, the next four the first to fourth tech
// that has the selected one as a prerequisite (counting both prerequisites of each tech in order), the panel's list
// shows the selected tech, and the window is drawn again, or in the Datalinks' mode the Datalinks' tech page opened on it
// (0x42bcc0). In the orbital report the attack button (0xd3e): with a faction picked in the panel (1 to 7) and a kind
// (0x41 to 0x45) the attack is made (sat_attack_dialog: the player's faction, the target, the kind), else the button hidden.
static void UI_THIS reportwin_on_button_clicked(struct game_reportwin *rw, int id) {
    int datalinks = ((int32_t *)game_at(0x7ae778))[*(int32_t *)game_at(0x7d392c)] == 8;
    void *dl = game_at(0x703ea0);
    int report = *(int32_t *)game_at(0x885f40);
    if (id < 0x378) {
        if (datalinks) return;
        if (id == 9) {
            win_release_modal(game_at(0x876478));
            game_release_iface_mode(game_at(0x885f38));
            return;
        }
        if (id != 1 || (unsigned)report > REPORT_SCORE) return;
        switch (report) {
        case REPORT_INTEL: game_datalink_exec(dl, 0xf, *(int32_t *)game_at(0x8a4164)); break;
        case REPORT_LABS: {
            int t = LABS_SELECTED(rw);
            game_datalink_exec(dl, 0xe, t + 1 == 0 ? 0x3e : t);
            break;
        }
        case REPORT_ENERGY: game_datalink_exec(dl, 0, 0x2b); break;
        case REPORT_OPS: game_datalink_exec(dl, 0xa, 0x1d); break;
        case REPORT_PROJECTS: {
            int h = rw->hover;
            int page_id;
            if (h >= 0x400) page_id = -*(int32_t *)game_at(0x97d090 + 0x134 * (h - 0x400));
            else page_id = h + 0x46 >= 0x46 ? h + 0x46 : 0x47;
            game_datalink_exec(dl, 0xb, page_id);
            break;
        }
        case REPORT_SAT: game_datalink_exec(dl, 0xe, *(int32_t *)game_at(0x9a57ac)); break;
        case REPORT_SECURITY: game_datalink_exec(dl, 3, 7); break;
        case REPORT_SCORE: game_datalink_exec(dl, 1, 4); break;
        default: break;
        }
        return;
    }
    if (report == REPORT_LABS) {
        const int32_t *preq = game_at(0x94f37c);  // the techs' two prerequisites, 0x2c bytes (11 words) apart
        int k = id - 0x378;
        int sel = LABS_SELECTED(rw);
        if (k == 1) {
            LABS_SELECTED(rw) = preq[sel * 11];
        } else if (k == 2) {
            LABS_SELECTED(rw) = preq[sel * 11 + 1];
        } else if (k >= 3 && k <= 6) {
            int count = 0;
            for (int i = 0; i < 0xb2; i++) {
                if (preq[(i >> 1) * 11 + (i & 1)] != sel) continue;
                if (++count == k - 2) LABS_SELECTED(rw) = i >> 1;
            }
        }
        listbox_set_selected_id(game_at(0x890208), LABS_SELECTED(rw));
        if (!datalinks) redraw(rw);
        else ((void(UI_THIS *)(void *, int, int))game_at(0x42bcc0))(dl, LABS_SELECTED(rw), 0);
        return;
    }
    if (report != REPORT_SAT || id != 0xd3e) return;
    int target = *(int32_t *)game_at(0x8996a0), kind = *(int32_t *)game_at(0x89e648) - 0x41;
    if (target > 0 && target < 8 && kind >= 0 && kind < 5) {
        sat_attack_dialog(*(int32_t *)game_at(0x939284), target, kind);
        return;
    }
    UI_VCALL(void(UI_THIS *)(void *), (uint8_t *)rw + 0xb5ac, 0x8);
}

// A report chosen by key: set as ReportIf's report number (0x885f40), then, when the main interface is in the reports'
// mode (5), ReportIf's report switch makes it show (with the faction at 0x8a4160); otherwise the window is made modal
// over the main interface (slot 0xe4, with the callback 0x5398e0).
static void key_report(struct game_reportwin *rw, int report) {
    *(int32_t *)game_at(0x885f40) = report;
    if (((int32_t *)game_at(0x7ae778))[*(int32_t *)game_at(0x7d392c)] == 5)
        game_reportif_report(game_at(0x885f38), report, *(int32_t *)game_at(0x8a4160), 0);
    else
        UI_VCALL(void(UI_THIS *)(void *, int, int, int), game_at(0x876478), VT_SET_MODAL, 0, (int)game_va(0x5398e0),
                 (int)game_va(0x7ae820));
    (void)rw;
}

// The window closed by key: its modal loop let go and the main interface's mode given back.
static void key_close(void) {
    win_release_modal(game_at(0x876478));
    game_release_iface_mode(game_at(0x885f38));
}

// The keys (the second argument; answers 1 always): Return, Escape and every digit or letter (0x30 to 0x5a) close the
// window; F1 is the Datalinks button (slot 0xb0 with id 1); F2 to F8 open the labs, energy, base operations, secret
// projects, orbital, military and score reports, or close the window when that report is already up; Left and Right go
// to the report before and after (the seven of F2 to F8, in a ring); Page Up and Page Down, Home and End, Up and Down move
// the scroll bar's position (when it is shown) by a page, to its ends, or by one, kept in its range (the low end when
// the range is empty), then the scroll bar is set and the window drawn again (even when the position did not change).
static int UI_THIS reportwin_on_key_click(struct game_reportwin *rw, int unused, int key) {
    (void)unused;
    int report = *(int32_t *)game_at(0x885f40);
    if (key == 0xd) {
        key_close();
        return 1;
    }
    if (key == 0x70) {
        UI_VCALL(void(UI_THIS *)(void *, int), rw, 0xb0, 1);
        return 1;
    }
    if (key >= 0x71 && key <= 0x77) {
        if (report == key - 0x6f) key_close();
        else key_report(rw, key - 0x6f);
        return 1;
    }
    if (key < 0x21 || key > 0x28) {
        if ((key > 0x2f && key < 0x5b) || key == 0x1b) key_close();
        return 1;
    }
    int pos;
    switch (key) {
    case 0x25:  // Left
        key_report(rw, (report + 4) % 7 + 2);
        return 1;
    case 0x27:  // Right
        key_report(rw, (report + 6) % 7 + 2);
        return 1;
    case 0x23:  // End
        if (!rw->scroll_shown) return 1;
        pos = rw->scroll_hi;
        break;
    case 0x24:  // Home
        if (!rw->scroll_shown) return 1;
        pos = rw->scroll_lo;
        break;
    default:
        if (!rw->scroll_shown) return 1;
        pos = key == 0x21 ? rw->scroll_pos - rw->scroll_page
            : key == 0x22 ? rw->scroll_page + rw->scroll_pos
            : key == 0x26 ? rw->scroll_pos - 1
                          : rw->scroll_pos + 1;
        if (pos < rw->scroll_lo || rw->scroll_hi < rw->scroll_lo) pos = rw->scroll_lo;
        else if (pos > rw->scroll_hi) pos = rw->scroll_hi;
        break;
    }
    rw->scroll_pos = pos;
    if (rw->scroll_shown) {
        scroll_set_pos((struct game_scroll *)rw->scroll, rw->scroll_pos);
        redraw(rw);
    }
    return 1;
}

// The mouse's moves and leaving do nothing.
static void UI_THIS reportwin_on_mouse_move(struct game_reportwin *rw, int x, int y) { (void)rw, (void)x, (void)y; }
static void UI_THIS reportwin_on_mouse_leave(struct game_reportwin *rw, int x, int y) { (void)rw, (void)x, (void)y; }

// ---- The left click -------------------------------------------------------------------------------------------

enum {
    LC_CONTROL_TURN = 0x93a938,   // set while the game, not the player, has the turn
    LC_NET_PEERS = 0x93e8ec, LC_NET_FLAG_A = 0x93e944, LC_NET_FLAG_B = 0x93e8c8,  // a network game's state
    LC_PLAYER = 0x939284,
    LC_REPORT_A = 0x8a4160,       // ReportIf's report_a: whose report it is
    LC_PICKED = 0x8a417c,         // ReportIf's picked: the military report's filter
    LC_TECH_SEL = 0x885f30,       // the labs report's selected tech (just past this object's end, 0xfab8)
    LC_RESEARCH = 0x96cdac,       // a faction's tech being researched (the faction table, 0x20cc apart)
    LC_GAME_FLAGS = 0x9a64c0, LC_GAME_STATE = 0x9a649c,  // the "blind research" flags (see draw_labs)
    LC_CONSOLE = 0x9156b0,
    LC_BASEWIN = 0x6a7628,
    LC_NET = 0x93cd90,
    LC_CUR_BASE = 0x90ea30, LC_CUR_BASE_ID = 0x689370,
    LC_PROJECTS = 0x9a6514,
    LC_REPORTIF = 0x885f38,
    LC_MAIN = 0x7ae820,
    LC_PAIRS = 0x8a418c,          // ReportIf's pairs (the base operations report's sorted list)
    LC_BLINK_STEP = 0x8a4180, LC_BLINK_X = 0x8a4184, LC_BLINK_Y = 0x8a4188,  // ReportIf's bl_anim step and place
    LC_SAY_GOV = 0x686ed0, LC_SAY_GARRISON = 0x686ee8, LC_SAY_WORKER = 0x686f04,
};

typedef short(__attribute__((stdcall)) * key_state_fn)(int key);
// Whether a key is held (GetAsyncKeyState through the game's import table, the journal's wrapper in shadow mode): any bit
// of the answer's high byte, as the original tests it.
static int held(int key) { return ((*(key_state_fn *)game_at(0x669330))(key) >> 8 & 0xff) != 0; }

static struct base *lc_base(int i) { return &game_bases[i]; }
static struct base *lc_cur(void) { return *(struct base **)game_at(LC_CUR_BASE); }
static void ri_call(uint32_t addr) { ((void(UI_THIS *)(void *))game_at(addr))(game_at(LC_REPORTIF)); }

// One of the window's bit sets (zeroed[], 512 bits: the marked bases; zeroed2[], 128: the marked designs).
static int lc_bit(const int32_t *set, int i) { return (set[i / 32] >> (i % 32)) & 1; }
static void lc_set(int32_t *set, int i) { set[i / 32] |= 1 << (i % 32); }
static void lc_clear(int32_t *set, int i) { set[i / 32] &= ~(1 << (i % 32)); }
static void lc_flip(int32_t *set, int i) { set[i / 32] ^= 1 << (i % 32); }

// The labs report drawn again, both halves.
static void lc_labs(struct game_reportwin *rw) {
    reportwin_reset(rw);
    reportwin_draw_labs(rw);
    graphic_win_soft_update_2(&rw->win);
    ri_call(0x4a3d20);
    ri_call(0x4a7000);
    graphic_win_soft_update_2(game_at(LC_MAIN));
}

// A base's square blinks on the world map (ReportIf's bl_anim, every 150 ms from ReportWin's first timer) when it is
// the player's or the player sees it.
static void lc_blink(struct game_reportwin *rw, int base) {
    struct base *b = lc_base(base);
    int me = word(LC_PLAYER);
    if (b->faction != me && !(b->visibility & (1 << me))) return;
    ((void(UI_THIS *)(void *, int, int, int32_t *, int32_t *))game_at(0x4c44e0))(game_world_win, b->x, b->y, game_at(LC_BLINK_X),
                                                                                game_at(LC_BLINK_Y));
    *(int32_t *)game_at(LC_BLINK_X) -= 7;
    *(int32_t *)game_at(LC_BLINK_Y) -= 5;
    *(int32_t *)game_at(LC_BLINK_STEP) = -1;
    ri_call(0x4a4060);
    time_init(&rw->timer_a, (void *)(uintptr_t)game_va(0x4a4050), game_at(LC_REPORTIF), 0x96, 5);
    time_start_3(&rw->timer_a);
}

// The base operations report's clicks (the hot spot's id: a row's worker under 0x400, as the base's number with the
// citizen's place; 0x400 on a base's row; 0x800 on its garrison; 0xc00 on its governor).
static void lc_ops(struct game_reportwin *rw, int id, int kind, int x, int y) {
    int me = word(LC_PLAYER);
    void *basewin = game_at(LC_BASEWIN), *net = game_at(LC_NET);
    if (id < 0x400) {
        // A worker: with Shift, the base window's citizen click on the specialist counted from the end (-1 for a worker);
        // without, one more specialist (the highest of the base's specialist kinds 1 to 20 cleared), under the base's lock.
        if (held(0x10)) {
            if (id < 0) goto marks;
            game_base_win_soft_zoom(basewin, id);
            int n = *(int32_t *)((uint8_t *)lc_cur() + 0x7c);
            ((void(UI_THIS *)(void *, int, int, int, int))game_at(0x40a880))(basewin, id < n ? n - id - 1 : -1, 0, 0, 0);
            base_compute(1);
            goto marks;
        }
        game_base_win_soft_zoom(basewin, id);
        game_log_say(rtext(LC_SAY_WORKER), 0, 0, 0);
        if (game_net_lock_base(net, word(LC_CUR_BASE_ID), 0, -1, -1)) return;
        uint8_t *cb = (uint8_t *)lc_cur();
        int32_t *kinds = (int32_t *)(cb + 0x78);
        int c = 0x14;
        while (!(*kinds & (1 << c))) {
            if (--c <= 0) break;
        }
        if (c > 0) *kinds &= ~(1 << c);
        cb = (uint8_t *)lc_cur();
        (*(int32_t *)(cb + 0x7c))++;
        base_compute(1);
        game_net_unlock_base(net, word(LC_CUR_BASE_ID));
        goto marks;
    }
    int base = id - 0x400;
    if (base < 0x400) {
        // A base's row: marked alone; with Ctrl flipped; with Shift the rows from the last one clicked to this one
        // (the player's bases among them) marked, the others first unmarked unless Ctrl is held too.
        if (lc_base(base)->faction != me) return;
        if (held(0x10)) {
            if (!held(0x11)) memset(rw->zeroed, 0, sizeof rw->zeroed);
            if (rw->hover) {
                int lo = rw->hover - 0x400, hi = base;
                rw->hover = lo;
                if (lo > hi) rw->hover = hi, hi = lo;
                for (int b = rw->hover; b <= hi; b++)
                    if (lc_base(b)->faction == word(LC_PLAYER)) lc_set(rw->zeroed, b);
                goto marks;
            }
        } else if (held(0x11)) {
            lc_flip(rw->zeroed, base);
            goto marks;
        }
        memset(rw->zeroed, 0, sizeof rw->zeroed);
        lc_set(rw->zeroed, base);
        goto marks;
    }
    base -= 0x400;
    if (base < 0x400) {
        // The garrison: the base window's garrison click on the unit (the spot's kind), and nothing more.
        if (lc_base(base)->faction != me) return;
        game_log_say(rtext(LC_SAY_GARRISON), base, kind, 0);
        game_base_win_soft_zoom(basewin, base);
        ((void(UI_THIS *)(void *, int, int, int, int))game_at(0x40b140))(basewin, kind, x, y, 0);
        return;
    }
    // The governor: turned off when it is on in its last kind (0x8000000), else on in the next kind, and applied; the
    // base's radius drawn again.
    base -= 0x400;
    if (lc_base(base)->faction != me) return;
    game_log_say(rtext(LC_SAY_GOV), 0, 0, 0);
    if (game_net_lock_base(net, base, 0, -1, -1)) goto marks;
    game_base_win_soft_zoom(basewin, base);
    uint32_t g = lc_cur()->governor;
    if ((g & 0x80000000) && (g & 0x8000000)) {
        lc_cur()->governor = g & 0x7fffffff;
    } else {
        int k = (g & 0x1000000) ? 0 : (g & 0x2000000) ? 1 : (((~g) & 0x4000000) | 0x8000000) >> 26;
        lc_cur()->governor = g | 0x80000000;
        lc_cur()->governor &= 0xf0ffffff;
        static const uint32_t next[4] = {0x2000000, 0x4000000, 0x8000000, 0x1000000};
        lc_cur()->governor |= next[k];
        ((void(UI_THIS *)(void *))game_at(0x415f00))(basewin);
    }
    game_draw_radius(lc_base(base)->x, lc_base(base)->y, 2, 2);
    game_net_unlock_base(net, base);
marks:;
    int n = 0;
    for (int i = 0; i < 0x200; i++) n += lc_bit(rw->zeroed, i);
    rw->one_marked = n == 1 ? 1 : 0;
    rw->hover = id;
    reportwin_reset(rw);
    reportwin_draw_ops(rw);
    graphic_win_soft_update_2(&rw->win);
    ri_call(0x4a3d20);
    ri_call(0x4a9050);
    graphic_win_soft_update_2(game_at(LC_MAIN));
    if (rw->one_marked) lc_blink(rw, id % 0x400);
}

// Whether the military report's row for design `proto` is one the filter lists, judged against the design `like`
// (the filter's triad is taken from that design's chassis, not from the filter itself).
static int lc_like(int filter, int proto, int like) {
    const uint8_t *protos = game_at(0x9ab868);
    int triad = *(uint8_t *)game_at(0x94a379 + 0x90 * protos[0x34 * proto + 0x24]);
    int like_triad = *(uint8_t *)game_at(0x94a379 + 0x90 * protos[0x34 * like + 0x24]);
    int armed = *(uint8_t *)game_at(0x94ae68 + 0x10 * protos[0x34 * proto + 0x25]) != 0;
    if (filter < 3) return triad == like_triad && armed;
    if (filter == 3) return !armed;
    return filter == 4;
}
static int lc_row_proto(int row) { return row < 64 ? row : word(LC_REPORT_A) * 64 + row - 64; }
static int lc_proto_row(int proto) { return proto % 64 + (proto >= 64 ? 64 : 0); }

// The military report's rows (the spot's id is the row's design): marked alone, Ctrl flips it, Shift marks the rows from
// the last one clicked (the ones the filter lists like the clicked design), first unmarking those like it unless Ctrl.
static void lc_security(struct game_reportwin *rw, int id) {
    if (word(LC_REPORT_A) != word(LC_PLAYER)) return;
    int like = id;
    if (held(0x10)) {
        if (!held(0x11))
            for (int r = 0; r < 0x80; r++)
                if (lc_like(word(LC_PICKED), lc_row_proto(r), like)) lc_clear(rw->zeroed2, r);
        if (rw->hover > like) {
            int t = rw->hover;
            rw->hover = like, like = t;
        }
        int lo = lc_proto_row(rw->hover), hi = lc_proto_row(like);
        for (int r = lo; r <= hi; r++)
            if (word(LC_REPORT_A) == word(LC_PLAYER) && lc_like(word(LC_PICKED), lc_row_proto(r), like)) lc_set(rw->zeroed2, r);
    } else if (held(0x11)) {
        lc_flip(rw->zeroed2, lc_proto_row(id));
    } else {
        for (int r = 0; r < 0x80; r++)
            if (lc_like(word(LC_PICKED), lc_row_proto(r), like)) lc_clear(rw->zeroed2, r);
        lc_set(rw->zeroed2, lc_proto_row(id));
    }
    rw->hover = id;
    reportwin_reset(rw);
    reportwin_draw_security(rw);
    graphic_win_soft_update_2(&rw->win);
    ri_call(0x4a3d20);
    ri_call(0x4ab600);
    graphic_win_soft_update_2(game_at(LC_MAIN));
}

// A left click in the window (nothing while the game has the turn or in a network game's busy states). On a hot spot:
// the labs report's research box (0x29a) makes the faction's current research the selected tech (when there is one and
// research is not blind) and then opens the research choice (the console's set_ai in the blind state, else 0x515010);
// the base operations report's spots (lc_ops); the secret projects report's boxes select the box and blink the base
// that built it (a box under 0x400 is a project, whose base is read from the projects' table; else a base); the military
// report's rows (lc_security). Off every spot, the base operations report loses its sort (ops_sort 0, ReportIf's pairs
// back to (i, 0, i, 0)) and is drawn again.
static void UI_THIS reportwin_on_left_click(struct game_reportwin *rw, int x, int y) {
    if (word(LC_CONTROL_TURN)) return;
    if (word(LC_NET_PEERS) & (1 << word(LC_PLAYER))) return;
    if (word(LC_NET_FLAG_A) || word(LC_NET_FLAG_B)) return;
    int id, kind;
    if (spot_check(&rw->spot, x, y, &id, &kind) == -1) {
        if (word(0x885f40) != REPORT_OPS) return;
        rw->ops_sort = 0;
        int32_t *pairs = game_at(LC_PAIRS);
        for (int i = 0; i < 0x200; i++) pairs[4 * i] = i, pairs[4 * i + 1] = 0, pairs[4 * i + 2] = i, pairs[4 * i + 3] = 0;
        redraw(rw);
        ri_call(0x4a9050);
        graphic_win_soft_update_2(game_at(LC_MAIN));
        return;
    }
    switch (word(0x885f40)) {
    case REPORT_LABS: {
        if (id != 0x29a) return;
        int r = word(LC_RESEARCH + 0x20cc * word(LC_REPORT_A));
        if (r >= 0 && ((*(uint8_t *)game_at(LC_GAME_FLAGS) & 0x80) || !(word(LC_GAME_STATE) & 0x200))) {
            *(int32_t *)game_at(LC_TECH_SEL) = r;
            rw->hover = r;
            lc_labs(rw);
        }
        void *console = game_at(LC_CONSOLE);
        if (word(LC_GAME_STATE) & 0x200) ((void(UI_THIS *)(void *, int))game_at(0x514f50))(console, word(LC_PLAYER));
        else ((void(UI_THIS *)(void *, int))game_at(0x515010))(console, word(LC_PLAYER));
        lc_labs(rw);
        return;
    }
    case REPORT_OPS: lc_ops(rw, id, kind, x, y); return;
    case REPORT_PROJECTS: {
        rw->hover = id;
        reportwin_reset(rw);
        reportwin_draw_projects(rw);
        graphic_win_soft_update_2(&rw->win);
        ri_call(0x4a3d20);
        ri_call(0x4aa0b0);
        graphic_win_soft_update_2(game_at(LC_MAIN));
        lc_blink(rw, id >= 0x400 ? id - 0x400 : word(LC_PROJECTS + 4 * id));
        return;
    }
    case REPORT_SECURITY: lc_security(rw, id); return;
    default: return;
    }
}
// ---- The right click --------------------------------------------------------------------------------------------

enum { RC_SAY_POP = 0x686f3c, RC_SAY_GARRISON = 0x686f1c, RC_SATS = 0x96d1e8, RC_SAT_MAX = 0x96cd44, RC_MENU_CALLBACK = 0x539920 };
enum { RC_SEPARATOR = 0x63 };

// The base operations report's menu on a base's row (base): zoom, production, hurry, the four governors, the governor
// off, its options, and centring the map on the base; nothing outside the player's own bases or while the game has the
// turn or a network game is busy, and no choice is carried out when the game's flag bit 0x800 is set. The menu is shown
// at the click's place on the screen (its callback the game's modal wait); the choice made with the base made current
// (the base window's soft zoom). Production and the map's centring close the report first (its modal loop let go of and
// ReportIf's mode given back); all but production then draw the window again.
static void UI_THIS reportwin_right_menu(struct game_reportwin *rw, int base, int x, int y) {
    struct game_pulldown menu;
    pulldown_ctor(&menu);
    int me = word(LC_PLAYER);
    if (lc_base(base)->faction != me || word(LC_CONTROL_TURN) || (word(LC_NET_PEERS) & (1 << me)) || word(LC_NET_FLAG_A) ||
        word(LC_NET_FLAG_B)) {
        pulldown_dtor(&menu);
        return;
    }
    win_client_to_screen_2(&rw->win, &x, &y);
    pulldown_init(&menu.win, 0);
    static const int16_t items[12][2] = {{1, 0x894}, {0x64, 0x910}, {RC_SEPARATOR, 0}, {2, 0x898}, {3, 0x89c}, {RC_SEPARATOR, 0},
                                         {4, 0x8a0}, {5, 0x8a4},    {6, 0x8a8},          {7, 0x8ac}, {8, 0xbfc}, {9, 0xa54}};
    for (int i = 0; i < 12; i++) {
        if (items[i][0] == RC_SEPARATOR) pulldown_add_separator(&menu, RC_SEPARATOR);
        else game_pulldown_add_item(&menu, items[i][0], game_label(items[i][1] / 4));
    }
    game_pulldown_show(&menu, x, y, (void *)(uintptr_t)game_va(RC_MENU_CALLBACK));
    if (*(uint32_t *)game_at(LC_GAME_FLAGS) & 0x800) {
        pulldown_dtor(&menu);
        return;
    }
    int sel = pulldown_get_selected(&menu);
    int choice = sel < 0x40 ? menu.items[sel].id : -1;
    void *basewin = game_at(LC_BASEWIN);
    game_base_win_soft_zoom(basewin, base);
    switch (choice) {
    case 1: game_base_win_zoom(basewin, base, 0); break;
    case 2:
        win_release_modal(&rw->win);
        game_release_iface_mode(game_at(LC_REPORTIF));
        game_base_win_production(basewin, 0, 0);
        pulldown_dtor(&menu);
        return;
    case 3: game_base_win_hurry(basewin); break;
    case 4: game_base_win_gov_on(basewin, 0x1000000); break;
    case 5: game_base_win_gov_on(basewin, 0x2000000); break;
    case 6: game_base_win_gov_on(basewin, 0x4000000); break;
    case 7: game_base_win_gov_on(basewin, 0x8000000); break;
    case 8: lc_cur()->governor &= 0x7fffffff; break;
    case 9: ((int(UI_THIS *)(void *, int))game_at(0x419a90))(basewin, 0); break;
    case 0x64: {
        struct base *b = lc_cur();
        game_map_win_set_center(game_map_wins[0], b->x, b->y, 1);
        win_release_modal(&rw->win);
        game_release_iface_mode(game_at(LC_REPORTIF));
        break;
    }
    default: break;
    }
    redraw(rw);
    pulldown_dtor(&menu);
}

// The orbital report's right click in the scenario editor's mode: on a faction's count of satellites of a kind (the
// spot's id 0 to 3, its kind the faction), one more, or with Shift one less (not below 0; for the fourth kind the
// faction's highest count follows it down); then the game's recount (0x5a96d0) and the window drawn again.
static void sat_count_click(int faction_shown, int faction, int kind) {
    if (kind >= 4 || faction_shown == 0) return;
    int32_t *count = game_at(RC_SATS + 0x20cc * faction + 4 * kind);
    if (held(0x10)) {
        if (*count) (*count)--;
        if (kind == 3) {
            int32_t v = *(int32_t *)game_at(RC_SATS + 0x20cc * faction + 0xc), *max = game_at(RC_SAT_MAX + 0x20cc * faction);
            if ((int32_t)((uint32_t)v - (uint32_t)*max) < 0) *max = v;
        }
    } else {
        (*count)++;
    }
    ((void (*)(void))game_at(0x5a96d0))();
    game_graphic_win_redraw(game_at(0x876478));
}

// A right click (nothing while the game has the turn or a network game is busy) on a hot spot. The base operations
// report: on a worker (under 0x400, the base) one specialist fewer, under the base's lock, then the window drawn again;
// on a base's row the menu (right_menu); further on, the base window's garrison click on the unit (the spot's kind) with
// its right-click flag. The orbital report, in the scenario editor's mode (the game's flags 0x40 and 0x80): the counts of
// satellites (sat_count_click). Any other report: the window drawn again.
static void UI_THIS reportwin_on_right_click(struct game_reportwin *rw, int x, int y) {
    int me = word(LC_PLAYER);
    if (word(LC_CONTROL_TURN) || (word(LC_NET_PEERS) & (1 << me)) || word(LC_NET_FLAG_A) || word(LC_NET_FLAG_B)) return;
    int id, kind;
    if (spot_check(&rw->spot, x, y, &id, &kind) < 0) return;
    switch (word(0x885f40)) {
    case REPORT_OPS: {
        if (id < 0x400) {
            game_log_say(rtext(RC_SAY_POP), 0, 0, 0);
            game_base_win_soft_zoom(game_at(LC_BASEWIN), id);
            if (game_net_lock_base(game_at(LC_NET), word(LC_CUR_BASE_ID), 0, -1, -1)) return;
            int32_t *spec = (int32_t *)((uint8_t *)lc_cur() + 0x7c);
            if (*spec) (*spec)--;
            base_compute(1);
            game_net_unlock_base(game_at(LC_NET), word(LC_CUR_BASE_ID));
            redraw(rw);
            return;
        }
        int base = id - 0x400;
        if (base < 0x400) {
            if (lc_base(base)->faction != word(LC_PLAYER)) return;
            reportwin_right_menu(rw, base, x, y);
            return;
        }
        base -= 0x400;
        if (lc_base(base)->faction != word(LC_PLAYER)) return;
        game_log_say(rtext(RC_SAY_GARRISON), kind, base, 0);
        game_base_win_soft_zoom(game_at(LC_BASEWIN), base);
        ((void(UI_THIS *)(void *, int, int, int, int))game_at(0x40b140))(game_at(LC_BASEWIN), kind, x, y, 1);
        return;
    }
    case REPORT_SAT: {
        uint8_t flags = *(uint8_t *)game_at(LC_GAME_FLAGS);
        if ((flags & 0x40) && (flags & 0x80)) sat_count_click(word(LC_REPORT_A), kind, id);
        redraw(rw);
        return;
    }
    default: redraw(rw); return;
    }
}
// ---- The satellite attack's animation ----------------------------------------------------------------------------

enum { SA_FRAMES = 0x7aa370, SA_SHADE = 0x6f2b7c, SA_TIMER_CB = 0x4a0250, SA_KEY = 9 };

// The attack begins (from the attack's dialog, sat_attack_dialog): the attack's four arguments kept for exp_anim
// (attacker, target, kind, base), its flags and frame cleared; then, unless no dot is left, the last dot of the orbit view
// is taken away (the total one less, and the dot not shown when it was one of the 16), the orbit view drawn (sat_anim),
// and where that dot was (its place truncated, from the view's centre, 0x15 left and 0x17 up) a box of 0x2b by 0x2f is
// kept: the picture under it saved into pic[0], and the second of the orbit view's timers started on exp_anim (through
// 0x4a0250) every 50 ms.
static void UI_THIS reportwin_start_attack(struct game_reportwin *rw, int faction, int target, int kind, int base) {
    struct sat_tail *t = sat_tail(rw);
    t->att_faction = faction;
    t->att_target = target;
    t->att_base = base;
    t->att_kind = kind;
    t->attacked = 0;
    t->done = 0;
    t->frame = 0;
    if (!t->total) return;
    t->total--;
    int i = t->total % 16;
    if (t->total < 16) t->shown[i] = 0;
    reportwin_sat_anim(rw);
    int top = (int)t->y[i] + rw->sat_cy - 0x17;
    int left = (int)t->x[i] + rw->sat_cx - 0x15;
    rw->sat_hit.top = top;
    rw->sat_hit.left = left;
    rw->sat_hit.right = left + 0x2b;
    rw->sat_hit.bottom = top + 0x2f;
    buffer_init(&rw->pic[0], 0x2b, 0x2f, 0, NULL);
    buffer_copy_full(&rw->buf, &rw->pic[0], rw->sat_hit.left, rw->sat_hit.top, 0, 0, 0x2b, 0x2f);
    time_init(&rw->timer_b[1], (void *)(uintptr_t)game_va(SA_TIMER_CB), rw, 0x32, 5);
    time_start_3(&rw->timer_b[1]);
}

// One frame of the attack, clipped to the orbit view: the saved picture put back over the box and the explosion's next
// frame (16 of them, from the game's sprites at 0x7aa370, through the shade table 0x6f2b7c) drawn on it, the box updated
// on the screen; after the last frame the timer is stopped and, once, the picture put back, the box updated and the
// attack carried out (action_sat_attack with the kept arguments).
static void UI_THIS reportwin_exp_anim(struct game_reportwin *rw) {
    struct sat_tail *t = sat_tail(rw);
    struct game_buffer *buf = &rw->buf;
    buffer_set_clip(buf, (const int32_t *)&rw->sat_rect);
    if (t->done) {
        time_stop(&rw->timer_b[1]);
        if (!t->attacked) {
            t->attacked = 1;
            buffer_draw(&rw->pic[0], buf, SA_KEY, rw->sat_hit.left, rw->sat_hit.top);
            graphic_win_update_2(&rw->win, (const int32_t *)&rw->sat_hit, 0);
            game_action_sat_attack(t->att_faction, t->att_target, t->att_kind, t->att_base);
        }
    } else {
        buffer_draw(&rw->pic[0], buf, SA_KEY, rw->sat_hit.left, rw->sat_hit.top);
        struct game_sprite *s = game_at(SA_FRAMES + 0x2c * (uint32_t)t->frame);
        sprite_draw_multi_table_dest_2(s, buf, s->key, rw->sat_hit.left, rw->sat_hit.top, game_at(SA_SHADE));
        if (++t->frame >= 16) t->done = 1;
        graphic_win_update_2(&rw->win, (const int32_t *)&rw->sat_hit, 0);
    }
    buffer_set_clip(buf, buf->full);
}

// ---- The satellite attack's dialog ---------------------------------------------------------------------------------

// The original builds on its stack the game's large dialog object (the BasePop with its text reader, as datalink.c's
// pages do: the constructor at 0x4048a0) and takes it apart again in one of three fixed orders, depending on how far it
// got; the orders are repeated here call for call, with the stores of vtable pointers.
enum { SD_SIZE = 0x5400, SD_SCROLL = 0x3230, SD_LIST_A = 0x4828, SD_LIST_B = 0x3cdc, SD_SPRITE = 0x2118, SD_PICTURE = 0x2144,
       SD_ITEMS = 0x21d0 };
enum {
    SD_SATS = 0x96d1e8,          // a faction's satellites of the four kinds (the faction table, 0x20cc apart)
    SD_USED = 0x96cd44,          // a faction's killer satellites already used (compared with the fourth kind's count)
    SD_SCRIPT = 0x691b0c,        // the popups' script file (a pointer)
    SD_NO_KILLERS = 0x687118, SD_NO_KILLERS_PIC = 0x687108, SD_DEPLOYED = 0x687134, SD_DEPLOYED_PIC = 0x687124,
    SD_FILE = 0x9b8aa8, SD_LABEL = 0x687144, SD_PCX = 0x687150, SD_PCX_NAME = 0x687160,
    SD_MULTIPLAYER = 0x93f660, SD_NET = 0x93cd90,
    SD_FAC = 0x29,               // the facility the base attack aims at (the orbital defence pods)
};

typedef void(UI_THIS *sd_fn)(void *);
static void sd_call(uint32_t addr, uint8_t *o) { ((sd_fn)(uintptr_t)game_va(addr))(o); }
static void sd_put(uint8_t *o, uint32_t off, uint32_t v) { *(uint32_t *)(o + off) = game_va(v); }
static void sd_head(uint8_t *p) {
    sd_put(p, 0, 0x6695c8);
    sd_put(p, 0x444, 0x6695c0);
    sd_call(0x404900, p);
}
// Taken apart before anything was asked (the scroll member through its own destructor).
static void sd_close_early(uint8_t *p) {
    sd_head(p);
    sd_call(0x406e60, p + SD_SCROLL);
    sd_call(0x4064d0, p);
}
// After the "already deployed" popup or a refused lock: the members one by one.
static void sd_close_mid(uint8_t *p) {
    sd_head(p);
    sd_put(p, SD_SCROLL, 0x669d58);
    sd_put(p, SD_SCROLL + 0x444, 0x669d50);
    sd_call(0x605370, p + SD_SCROLL);
    sd_call(0x406880, p + SD_LIST_A);
    sd_call(0x406880, p + SD_LIST_B);
    sd_call(0x5d4dd0, p + SD_SCROLL);
    sd_call(0x4064d0, p);
}
// At the end: the first list member taken apart as a string list.
static void sd_close_late(uint8_t *p) {
    sd_head(p);
    sd_put(p, SD_SCROLL, 0x669d58);
    sd_put(p, SD_SCROLL + 0x444, 0x669d50);
    sd_call(0x605370, p + SD_SCROLL);
    sd_put(p, SD_LIST_A, 0x669754);
    sd_put(p, SD_LIST_A + 0x444, 0x66974c);
    sd_call(0x607da0, p + SD_LIST_A);
    sd_call(0x607040, p + SD_LIST_A);
    sd_call(0x406880, p + SD_LIST_B);
    sd_call(0x5d4dd0, p + SD_SCROLL);
    sd_call(0x4064d0, p);
}

static int has_pods(int base) {
    int off;
    uint32_t mask;
    bitmask(SD_FAC, &off, &mask);
    return (((const uint8_t *)&game_bases[base])[0x8c + off] & (uint8_t)mask) != 0;
}

// The attack button of the orbital report: `faction` (the player's) attacks `target` with its killer satellites, at the
// satellites of kind `kind` (0 to 3) or at a base with orbital defence pods (kind 4). Nothing for the faction itself or no
// target. Without killer satellites, or with all of them used (the used count at least the count), the player is told
// (popups NOKILLERS and the deployed one, by the script's labels) and nothing more. Nothing either when the target has
// no such satellites or no base with the pods, or when the treaty is not broken (break_treaty with 7: the player
// refused) or the diplomacy lock is refused. Otherwise, while a killer is left: for a base, the player picks it from a
// list of the target's bases with pods (the dialog SD_LABEL with its picture; cancelled, nothing happens); for
// satellites, the "base" argument is the faction itself. Then in a network game the attack is sent (message 0x2412)
// and awaited; else the window's animation starts it (start_attack). The lock is let go.
static void sat_attack_dialog(int faction, int target, int kind) {
    uint8_t pop[SD_SIZE] __attribute__((aligned(16)));
    sd_call(0x4048a0, pop);
    if (faction == target || target <= 0) {
        sd_close_early(pop);
        return;
    }
    uint32_t fo = 0x20cc * (uint32_t)faction;
    int killers = word(SD_SATS + fo + 0xc);
    char *script = *(char **)game_at(SD_SCRIPT);
    if (!killers) {
        if (faction == word(LC_PLAYER)) game_popp(script, rtext(SD_NO_KILLERS), 0, rtext(SD_NO_KILLERS_PIC), 0);
        sd_close_early(pop);
        return;
    }
    if (word(SD_USED + fo) >= killers) {
        if (faction == word(LC_PLAYER)) game_popp(script, rtext(SD_DEPLOYED), 0, rtext(SD_DEPLOYED_PIC), 0);
        sd_close_mid(pop);
        return;
    }
    int pods = 0;
    for (int i = 0; i < *game_base_count; i++)
        if (game_bases[i].faction == target && has_pods(i)) pods++;
    uint32_t to = 0x20cc * (uint32_t)target;
    if (kind == 4 ? !pods : kind > 4 || !word(SD_SATS + to + 4 * (uint32_t)kind)) {
        sd_close_early(pop);
        return;
    }
    if (game_break_treaty(faction, target, 7)) {
        sd_close_early(pop);
        return;
    }
    if (game_diplo_lock(100)) {
        sd_close_mid(pop);
        return;
    }
    killers = word(SD_SATS + fo + 0xc);
    if (killers && word(SD_USED + fo) < killers) {
        int base = -1, go = 0;
        if (kind == 4) {
            if (pods) {
                ((void(UI_THIS *)(void *, const char *, const char *, int, int, int, int))(uintptr_t)game_va(0x406380))(
                    pop, game_at(SD_FILE), rtext(SD_LABEL), -1, 0, 0x40, 0);
                int w, h;
                if (!game_pcx_dimensions(rtext(SD_PCX), &w, &h) &&
                    !game_sprite_init((struct game_sprite *)(pop + SD_SPRITE), rtext(SD_PCX_NAME), w, h))
                    *(uint8_t **)(pop + SD_PICTURE) = pop + SD_SPRITE;
                for (int i = 0; i < *game_base_count; i++)
                    if (game_bases[i].faction == target && has_pods(i)) game_dialogs_item(pop + SD_ITEMS, game_bases[i].name, i);
                base = game_base_pop_exec_3(pop, 0, 0);
                go = base >= 0;
            }
        } else if (word(SD_SATS + to + 4 * (uint32_t)kind)) {
            base = faction;
            go = 1;
        }
        if (go) {
            if (word(SD_MULTIPLAYER)) {
                game_message_data(0x2412, 0, faction, target, kind, base);
                game_net_await_exec(game_at(SD_NET), 0);
            } else {
                reportwin_start_attack(game_at(0x876478), faction, target, kind, base);
            }
        }
    }
    game_diplo_unlock();
    sd_close_late(pop);
}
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
    UI_HOOK(0x497a60, reportwin_on_left_double_click, PROLOGUE, 0x8d, 0x45, 0x08),  // lea eax, [ebp+8]
    UI_HOOK(0x498280, reportwin_on_key_click, PROLOGUE, 0x8b, 0x45, 0x0c),  // mov eax, [ebp+0xc]
    UI_HOOK(0x4986d0, reportwin_on_button_clicked, PROLOGUE, 0x83, 0xec, 0x08),  // sub esp, 8
    UI_HOOK(0x4989f0, reportwin_on_group_clicked, PROLOGUE, 0x56, 0x8b, 0xf1, 0x57),  // push esi; mov esi, ecx; push edi
    UI_HOOK(0x496e10, reportwin_on_left_click, PROLOGUE, 0x83, 0xec, 0x08),  // sub esp, 8
    UI_HOOK(0x497ac0, reportwin_right_menu, SEH_PROLOGUE, 0x68, 0x2b, 0x94, 0x65, 0x00),
    UI_HOOK(0x497f00, reportwin_on_right_click, PROLOGUE, 0x83, 0xec, 0x08),  // sub esp, 8
    UI_HOOK(0x4a0810, sat_count_click, PROLOGUE, 0x57, 0x8b, 0x7d, 0x10),  // push edi; mov edi, [ebp+0x10]
    UI_HOOK(0x49ffd0, reportwin_start_attack, PROLOGUE, 0x8b, 0x45, 0x08),  // mov eax, [ebp+8]
    UI_HOOK(0x4a0260, sat_attack_dialog, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xff, 0x68, 0x76, 0x95, 0x65, 0x00),
    UI_HOOK(0x4a0100, reportwin_exp_anim, 0x53, 0x56, 0x8b, 0xf1, 0x57),  // push ebx; push esi; mov esi, ecx; push edi
    UI_HOOK(0x4980f0, reportwin_on_mouse_move, RET8),
    UI_HOOK(0x498100, reportwin_on_mouse_leave, RET8),
    UI_HOOK(0x498110, reportwin_set_scroll, PROLOGUE, 0x8b, 0x45, 0x08),
    UI_HOOK(0x498180, reportwin_on_scrolled, PROLOGUE, 0x8b, 0x45, 0x0c),
    UI_HOOK(0x498200, reportwin_on_scrolling, PROLOGUE, 0x8b, 0x45, 0x0c),
    UI_HOOK_CALL(0x4a5f00, reportwin_show, 0xe8, 0x8b, 0x1f, 0x15, 0x00),  // call win_is_visible
    // NOT HOOKED (see above): UI_HOOK_CALL(0x4a5f20, reportwin_hide, 0xe8, 0x6b, 0x1f, 0x15, 0x00),
    // UI_HOOK(0x4ad3b0, reportwin_dtor, SEH_PROLOGUE, 0x68, 0xe4, 0x92, 0x65, 0x00),
    UI_HOOK(0x498b30, reportwin_draw_labs, PROLOGUE, 0x81, 0xec, 0x18, 0x02, 0x00, 0x00),  // sub esp, 0x218
    UI_HOOK(0x49b450, labs_line, PROLOGUE, 0x83, 0xec, 0x08),  // sub esp, 8
    UI_HOOK(0x49bcd0, reportwin_draw_energy, PROLOGUE, 0x81, 0xec, 0x10, 0x01, 0x00, 0x00),  // sub esp, 0x110
    UI_HOOK(0x49b220, reportwin_on_button_passover, PROLOGUE, 0x83, 0xec, 0x20),  // sub esp, 0x20
    UI_HOOK(0x49d490, reportwin_on_selected, PROLOGUE, 0x56, 0x57, 0x8b, 0x7d, 0x08),  // push esi; push edi; mov edi, [ebp+8]
    UI_HOOK(0x49d540, reportwin_draw_ops, SEH_PROLOGUE, 0x68, 0x3d, 0x94, 0x65, 0x00),
    UI_HOOK(0x49eb10, reportwin_draw_projects, PROLOGUE, 0x83, 0xec, 0x40),  // sub esp, 0x40
    UI_HOOK(0x49f350, reportwin_draw_sat, PROLOGUE, 0x81, 0xec, 0x64, 0x01, 0x00, 0x00),  // sub esp, 0x164
    UI_HOOK(0x49fe40, reportwin_sat_anim, 0x56, 0x8b, 0xf1, 0x57, 0x6a, 0x41),  // push esi; mov esi, ecx; push edi; push 0x41
    UI_HOOK(0x4a08e0, reportwin_draw_security, PROLOGUE, 0x81, 0xec, 0x38, 0x01, 0x00, 0x00),  // sub esp, 0x138
    UI_HOOK(0x4a1140, reportwin_draw_score, PROLOGUE, 0x81, 0xec, 0x80, 0x01, 0x00, 0x00),  // sub esp, 0x180
    UI_HOOK(0x4a2210, reportwin_draw_intel, PROLOGUE, 0x81, 0xec, 0x9c, 0x00, 0x00, 0x00),  // sub esp, 0x9c
    UI_HOOK(0x4ad6b0, reportwin_ctor, SEH_PROLOGUE, 0x68, 0x0f, 0x94, 0x65, 0x00),
    // UI_HOOK_CALL(0x4ad840, reportwin_scalar_dtor, PROLOGUE, 0x56, 0x8b, 0xf1, 0xe8, 0x65, 0xfb, 0xff, 0xff),
    // UI_HOOK(0x4ad870, reportwin_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),  // sub ecx, 0x444 (then a jump to the scalar destructor)
};

// Proved by plants: the constructor, on_redraw, on_mouse_move, on_mouse_leave, set_scroll (the round before); init (the
// frame 6 lower: reportwin_score.scene from "labs"), reset (the outer frame left out: from "labs"), show (the sub
// interface not set: from "labs"), on_scrolled and on_scrolling (the position one more: rw_scroll in reportwin_hand.scene
// at "scrolled" and "scrolling"), draw_score (the total one more: reportwin_score_states.scene from "score"),
// draw_projects (boxes 4 wider: reportwin_projects.scene from "projects") and draw_security (the rows' text 2 px lower:
// reportwin_security.scene from "military"), draw_ops (the base's name 2 px lower: reportwin_ops.scene from "ops"; the
// citizens 2 px right: from "citizens"; the garrison 2 px lower: "garrison"; the facility's picture 2 px right:
// "facility") and draw_energy (the sanctions' turns one more: reportwin_energy.scene from "energy"; the facility's name
// with an X added: from "facility"), draw_labs (the tech's icon 2 px right: reportwin_labs.scene from "labs", and in the
// Datalinks' page, "datalinks"), labs_line (the arrow 2 px lower: from "dep"), draw_sat (a kind's colour one more:
// reportwin_sat.scene at "table"; the orbits' radius 2 less, which goes through the x87 set-up of the dots: the dots'
// state and pixels from "orbit") and sat_anim (its loop counter left one more: the state from "orbit"), draw_intel (the
// portrait 2 px right: reportwin_intel.scene from "intel"), on_left_double_click (the base's window not opened:
// reportwin_ops.scene at "zoom"), on_group_clicked (the redraw left out: from "citizens"), on_button_clicked (a
// dependent tech counted one more: reportwin_labs.scene from "dep"), on_button_passover (the frame's look flipped: from
// "dep") and on_key_click (Right one report further: reportwin_keys.scene at "energy" and "ops"; a plant in Down changed
// nothing, as the base operations report of the scene's 14 bases shows no scroll bar).
// The events, each with a plant run against the original's frames: on_left_click (a row's mark one base further:
// reportwin_ops_clicks.scene at "mark"; the Ctrl flip and the Shift range one base further: "ctrl", "shift"; the
// governor's line one kind further: "gov"; a click off every spot leaving the first pair's key set: "unsorted"; a worker
// made two specialists: base 0 at "worker"; the blink's place 2 px further left: its state at "mark"; a military row's
// mark one row further: reportwin_security_clicks.scene at "row"; the labs research box selecting the next tech:
// reportwin_open.scene at "research-choice"; a plant in the Shift-click's citizen number changed nothing, as the base window's
// citizen click it makes has no effect while the base window is closed), right_menu (DISCOVER setting BUILD:
// reportwin_ops_clicks.scene at "menu-discover"), on_right_click (the specialist not taken away: "worker-r"),
// sat_count_click (two more: reportwin_open.scene at "sat-more"), sat_attack_dialog (the window's animation not started:
// "attack"), start_attack (the box 2 px lower: its state at "attack") and exp_anim (one frame fewer: the attack's state
// at "attack").
struct hook_module reportwin_module = {"reportwin", reportwin_hooks, UI_HOOK_COUNT(reportwin_hooks), NULL, NULL, -1};
