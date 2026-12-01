// The reports' sub interface, the game's ReportIf: while a report is up, the main interface's sub interface (iface mode
// 5), which draws the panel at the bottom of the screen (the tabs of the reports, a strip of the factions' icons, and each
// report's own buttons and lists), keeps the report's number (0x885f40) and answers the panel's clicks. It is one global
// object (0x885f38, 0x20304 bytes) built by a static initializer (0x496900) and destroyed by an atexit handler (0x496920);
// desktop_init calls its init once. See reportwin.c for the window it works with (ReportWin) and the survey of both.
//
// SURVEY. vtable 0x66d700 (the constructor first sets the SubInterface's, 0x66a6e4): 0x0 on_status 0x4a41d0 (0x1d30), 0x1c
// on_iface_left_click 0x4a5f40 (0xa0), 0x20 right_click 0x4a5fe0, 0x24 left_down 0x4a6010, 0x2c right_down 0x4a6020, 0x30
// mouse_move 0x4a6030, 0x34 mouse_leave 0x4a6040, 0x38 on_iface_selected 0x4a6050 (0x2d0), 0x3c left_double_click 0x4a5ff0,
// 0x40 right_double_click 0x4a6000 (all six of these `ret 8`), 0x44 on_iface_button_clicked 0x4a6330 (0xa30), 0x4c
// button_toggled 0x4a6d60 (ret 8), 0x50 on_iface_group_clicked 0x4a6d70 (0x290), 0x58 dialog_item_back_draw 0x4a6320 (answers
// 1). Its other functions: init 0x4a3460 (0x4d0), done 0x4a3930, report 0x4a3950 (0x3d0: which report to show; the only
// way a report is opened, from ReportWin's keys and clicks and this class's events), reset 0x4a3d20 (0x2a0), on_redraw
// 0x4a3fc0 (0xa0), bl_anim 0x4a4060 (0x170, a timer's callback through 0x4a4050), the reports' panels draw_labs 0x4a7000
// (0x1470), draw_energy 0x4a84a0 (0xb80), draw_ops 0x4a9050 (0xf40), draw_projects 0x4aa0b0 (0x880), draw_sat 0x4aa970
// (0xbe0), draw_security 0x4ab600 (0x830), draw_score 0x4abe70 (0x2d0), draw_intel 0x4ac140 (0x840), and the closing of a
// panel before another's (close_labs 0x4a8470, close_energy 0x4a9020, close_ops 0x4a9f90 (0x120), close_projects 0x4aa930,
// close_sat 0x4ab550 (0xb0), close_security 0x4abe30, close_intel 0x4ac980 (0x2b0)), merge_sort 0x4acc30 (0x170), dtor
// 0x4acda0 (0x3d0), ctor 0x4ad170 (0x240). Of the closings only close_ops and close_sat are called (by report); report has
// its own inline copies of the others, and nothing in the executable refers to close_labs, close_energy, close_projects,
// close_security or close_intel (dead code: rebuilding them can't be checked by a scene). Of the redraw, only the satellite
// attack (0x4cf480) calls ReportIf's on_redraw. Outside this class, three globals the game names by address are this
// object's fields: 0x8a4160 (report_a), 0x8a4168 (big, which the other screens read as "the screen is not 800 wide") and the
// fonts from 0x8a40b8 (font[], which the other screens use, 0x8a40bc above all).
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): this file's functions are one hook
// module, CHIRON_SKIP=reportif gives them back. The panels of the score, secret projects and military reports are
// rebuilt here; the other panels and the report switch are still the original's
// (game_reportif_draw, game_reportif_report).
//
// Differences from the original that can't be seen: the exception frames of the constructor, destructor and init are not
// reproduced; init's itoa is snprintf. Differences from OpenSMACX/Thinker: they have none of these functions' bodies.
#include "reportwin.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/buffer.h"
#include "../engine/bufimg.h"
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
#include "../engine/win.h"

// ---- Pure parts ------------------------------------------------------------------------------------------

void reportif_tab_starts(int32_t tabs[7], int wide) {
    int step = wide ? 0x2a : 0x25;
    for (int i = 0; i < 7; i++) tabs[i] = i * step;
}

uint32_t reportif_faction_icon(int row, int j, int own_and_wide) {
    int base = row * 0x25;
    if (own_and_wide) return 0x78f5d8 + 0x2c * (base + (j == 0));
    return 0x78f554 + 0x2c * (base + j);
}

void reportif_strip(int32_t x[7], int32_t *y, int left, int top, int bottom, int icon_w, int icon_h, int wide) {
    int at = left + 0x10 + (wide != 0);
    *y = (top + bottom - icon_h) / 2;
    int step = (wide ? 3 : 0) + 9 + icon_w;
    for (int i = 0; i < 7; i++, at += step) x[i] = at;
}

const int8_t reportif_fonts[15][2] = {{0xa, 0},  {0xc, 0},  {0xc, 2},  {0xc, 1},  {0xe, 0},  {0xe, 2},  {0xe, 1}, {0x10, 0},
                                      {0x10, 2}, {0x10, 1}, {0xb, 0},  {0x1a, 0}, {0x12, 2}, {0x16, 0}, {0x20, 0}};

// ---- The game's data -------------------------------------------------------------------------------------

enum { VT_SET_MODAL = 0xe4 };
enum { VTABLE_IFACE = 0x66d700, VTABLE_SUBIFACE = 0x66a6e4 };

enum {
    REPORTWIN = 0x876478,
    REPORTIF_ADDR = 0x885f38,   // this object, which the click passes to report by address
    MODE_ARG = 0x8a4160,        // this object's report_a (0x1e228), read by address
    REPORT_NUMBER = 0x885f40,   // this object's `report`, which the click writes by address
    MAIN_IFACE = 0x7ae820,      // the main interface (a window), which the panel is drawn into
    MAIN_BUF = 0x7aec64,        // its Buffer
    IFACE_OWNER = 0x7ae804,     // the main interface's pointer to this sub interface
    IFACE_LIST = 0x7ae778,      // the main interface's stack of sub interface modes, indexed by IFACE_TOP
    IFACE_TOP = 0x7d392c,
    REPORT_CHANGED = 0x8846e8,  // ReportWin's `changed`: set when the report changes
    F87BE80 = 0x87be80,         // ReportWin's f5a08, put to 0 by init
    TRANSPARENT = 0x696d14,     // the byte the pictures are cut with
    PANEL_RECTS = 0x7af5a0,     // the main interface's panel areas: 0x7af5a0, 0x7af5b0, 0x7af5c0, 0x7af5d0
    SCREEN_W = 0x9b7b1c,
    CURRENT_FACTION = 0x939284,
    POP_WAIT = 0x5398e0,        // the callback the window's modal loop waits with
    FRAME_A = 0x78da50, FRAME_B = 0x78d5a0, FRAME_C = 0x78d528,  // the box frames of the panel
};
// The names of the pictures.
enum { S_MARK_A = 0x687268, S_MARK_B = 0x68726c, S_ICONS = 0x687274, S_SPACE = 0x682820, S_DASH = 0x682e90 };
// The labels (labels.txt entries).
enum { L_SCORE = 0x2b7, L_YEAR = 0x2da };

static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static char *text(uint32_t addr) { return game_at(addr); }
static int line_height(const struct font *f) { return f->first < 0 ? f->ascent : f->height + f->first; }

static uint8_t *list_part(uint8_t *list, int entry) { return list + ((int32_t *)*(void **)list)[entry]; }
static void list_dtor(uint8_t *list) {
    listbox_dtor(list_part(list, 1));
    dialog_dtor((struct game_dialog *)list_part(list, 2));
    graphic_win_dtor((struct game_win *)list_part(list, 1));
}

// ---- Construction ------------------------------------------------------------------------------------------

static void *UI_THIS reportif_ctor(struct game_reportif *ri) {
    ri->vtable = (void **)(uintptr_t)game_va(VTABLE_SUBIFACE);
    for (int i = 0; i < 7; i++) flat_button_ctor(&ri->tab[i]);
    for (int i = 0; i < 21; i++) sprite_ctor(&ri->icon[i]);
    for (int i = 0; i < 7; i++) flat_button_ctor(&ri->button_a[i]);
    listbox_ctor(ri->list_a, 1);
    listbox_ctor(ri->list_b, 1);
    button_group_ctor(&ri->group_a);
    for (int i = 0; i < 2; i++) flat_button_ctor(&ri->button_b[i]);
    button_group_ctor(&ri->group_b);
    for (int i = 0; i < 9; i++) flat_button_ctor(&ri->button_c[i]);
    button_group_ctor(&ri->group_c);
    for (int i = 0; i < 7; i++) flat_button_ctor(&ri->button_d[i]);
    button_group_ctor(&ri->group_d);
    for (int i = 0; i < 5; i++) flat_button_ctor(&ri->button_e[i]);
    for (int i = 0; i < 3; i++) flat_button_ctor(&ri->button_f[i]);
    spot_ctor(&ri->spot);
    for (int i = 0; i < 4; i++) sprite_ctor(&ri->mark[i]);
    ri->vtable = (void **)(uintptr_t)game_va(VTABLE_IFACE);
    return ri;
}

static __attribute__((unused)) void UI_THIS reportif_dtor(struct game_reportif *ri) {
    for (int i = 3; i >= 0; i--) sprite_close(&ri->mark[i]);
    spot_dtor(&ri->spot);
    for (int i = 2; i >= 0; i--) flat_button_dtor(&ri->button_f[i]);
    for (int i = 4; i >= 0; i--) flat_button_dtor(&ri->button_e[i]);
    button_group_close(&ri->group_d);
    for (int i = 6; i >= 0; i--) flat_button_dtor(&ri->button_d[i]);
    button_group_close(&ri->group_c);
    for (int i = 8; i >= 0; i--) flat_button_dtor(&ri->button_c[i]);
    button_group_close(&ri->group_b);
    for (int i = 1; i >= 0; i--) flat_button_dtor(&ri->button_b[i]);
    button_group_close(&ri->group_a);
    list_dtor(ri->list_b);
    list_dtor(ri->list_a);
    for (int i = 6; i >= 0; i--) flat_button_dtor(&ri->button_a[i]);
    for (int i = 20; i >= 0; i--) sprite_close(&ri->icon[i]);
    for (int i = 6; i >= 0; i--) flat_button_dtor(&ri->tab[i]);
}

// ---- Set-up ------------------------------------------------------------------------------------------------

// Once, from desktop_init: the sub interface's mode, the main interface's pointer to it, the hot spots, the pairs table,
// the four marks and the 21 icons cut from their pictures, the panel's areas taken from the main interface's, the tabs and
// the factions' icons laid out for the screen's width, the strip, the fonts, the line height, and ReportWin's init.
static void UI_THIS reportif_init(struct game_reportif *ri) {
    struct game_buffer pic;
    buffer_ctor(&pic);
    ri->f1e240 = 0;
    ri->picked = 4;
    ri->iface_mode = 5;
    *(struct game_reportif **)game_at(IFACE_OWNER) = ri;
    spot_init(&ri->spot, 0x100);
    for (int i = 0; i < 0x200; i++) {
        ri->pairs[i][0] = i;
        ri->pairs[i][1] = 0;
        ri->pairs[i][2] = i;
        ri->pairs[i][3] = 0;
    }
    *(int32_t *)game_at(F87BE80) = 0;
    uint8_t key = *(uint8_t *)game_at(TRANSPARENT);
    for (int i = 0; i < 4; i++) {
        char number[16];
        game_str_buffer[0] = 0;
        strcat(game_str_buffer, text(S_MARK_A));
        snprintf(number, sizeof number, "%d", i);
        strcat(game_str_buffer, number);
        strcat(game_str_buffer, text(S_MARK_B));
        buffer_load_pcx(&pic, game_str_buffer, NULL, 10, 0xec);
        sprite_extract_2(&ri->mark[i], &pic, key, 0, 0, 0xc, 0xc, NULL);
    }
    buffer_load_pcx(&pic, text(S_ICONS), NULL, 10, 0xec);
    for (int col = 0; col < 7; col++)
        for (int row = 0; row < 3; row++)
            sprite_extract_2(&ri->icon[col * 3 + row], &pic, key, col * 0x1d, row * 0x23, 0x1e, 0x24, NULL);
    const struct ui_rect *panel = game_at(PANEL_RECTS);
    ri->panel[0] = panel[0];
    ri->panel[1] = panel[1];
    ri->panel[2] = panel[3];
    ri->panel[3] = panel[2];
    int wide = word(SCREEN_W) != 0x320;
    reportif_tab_starts(ri->tab_x, wide);
    ri->big = wide;
    for (int row = 0; row < 7; row++)
        for (int j = 0; j < 3; j++)
            ri->faction_icon[row][j] =
                game_at(reportif_faction_icon(row, j, row + 1 == word(CURRENT_FACTION) && ri->big));
    reportif_strip(ri->strip_x, &ri->strip_y, ri->panel[2].left, ri->panel[2].top, ri->panel[2].bottom, ri->icon[0].full_w,
                   ri->icon[0].full_h, ri->big);
    // Eight words from the first tab on are moved right by the panel's left: the eighth is the tab row's bottom, set next.
    int32_t *tabs = ri->tab_x;
    for (int i = 0; i < 8; i++) tabs[i] += (ri->big ? 0x2b : 0) + 0x2e + ri->panel[3].left;
    ri->tab_bottom = ri->panel[3].bottom - 0x28;
    for (int i = 0; i < 15; i++) ri->font[i] = game_find_font(reportif_fonts[i][0], reportif_fonts[i][1]);
    ri->line_h = line_height(ri->font[1]);
    game_reportwin_init(game_at(REPORTWIN));  // through its address: Chiron's while it is hooked
    buffer_dtor(&pic);
}

// ---- Closing -----------------------------------------------------------------------------------------------

// The report is closed: the window's modal loop let go of and this sub interface taken off the main interface.
static __attribute__((unused)) void UI_THIS reportif_done(struct game_reportif *ri) {
    win_release_modal(game_at(REPORTWIN));
    game_release_iface_mode(ri);
}

// ---- Drawing ----------------------------------------------------------------------------------------------

static void box(struct game_buffer *b, struct ui_rect *r, uint32_t frame) { buffer_box_sprite(b, (const int32_t *)r, game_at(frame)); }
static void grow(struct ui_rect *r, int d) { r->left -= d, r->top -= d, r->right += d, r->bottom += d; }

// The panel's frame: the four areas boxed three times over in the main interface's Buffer (each time a little further
// in), the fourth area's box drawn 7 wider on the left and clipped to the area itself, then the fonts and colours set.
// The rectangles are moved in and back out as the original does it, and end where they began.
static __attribute__((unused)) void UI_THIS reportif_reset(struct game_reportif *ri) {
    struct game_buffer *b = game_at(MAIN_BUF);
    struct ui_rect *a = &ri->panel[0], *c = &ri->panel[1], *d = &ri->panel[3], *e = &ri->panel[2];
    box(b, a, FRAME_A);
    box(b, c, FRAME_A);
    box(b, d, FRAME_A);
    buffer_set_clip(b, (const int32_t *)e);
    e->left -= 7;
    box(b, e, FRAME_A);
    e->left += 7;
    buffer_set_clip(b, b->full);
    grow(a, -3);
    grow(c, -3);
    grow(d, -4);
    grow(e, -4);
    e->left -= 3;
    box(b, a, FRAME_B);
    box(b, c, FRAME_B);
    box(b, d, FRAME_B);
    box(b, e, FRAME_B);
    grow(d, -3);
    grow(e, -3);
    box(b, d, FRAME_C);
    box(b, e, FRAME_C);
    e->left += 3;
    grow(a, 3);
    grow(c, 3);
    grow(d, 7);
    grow(e, 7);
    buffer_set_font(b, ri->font[0], ri->font[1], ri->font[1], NULL);
    buffer_set_text_color(b, 0x99, -1, 1, 1);
    buffer_set_text_color2(b, 0x99, -1, 1, 1);
    buffer_set_text_color3(b, 0xe1, -1, 1, 1);
    buffer_clear_links(b);
}

// An area of the panel boxed 6 inside its edges (the box kept in `box`), with the clip left on the area.
static void inner_box(struct game_reportif *ri, struct game_buffer *b, const struct ui_rect *r) {
    buffer_set_clip(b, (const int32_t *)r);
    ri->x = r->left + 6;
    ri->y = r->top + 6;
    ri->w = r->right - r->left - 0xc;
    ri->h = r->bottom - r->top - 0xc;
    ri->box = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + ri->h};
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
}

// The score report's panel: the first area boxed; in the fourth, the heading (the faction's adjective in capitals and
// the label 0x2b7, and on a wide screen the label 0x2da and the year) written centred 10 below the area's top; the second
// area boxed.
static __attribute__((unused)) void UI_THIS reportif_draw_score(struct game_reportif *ri) {
    struct game_buffer *b = game_at(MAIN_BUF);
    inner_box(ri, b, &ri->panel[0]);
    buffer_set_clip(b, b->full);
    const struct ui_rect *r = &ri->panel[3];
    buffer_set_clip(b, (const int32_t *)r);
    int off = ri->big ? 0x4c : 0;
    ri->y = r->top;
    ri->x = r->left + off;
    ri->w = r->right - off - r->left;
    ri->h = r->bottom - r->top;
    game_str_buffer[0] = 0;
    buffer_set_font(b, ri->font[4], ri->font[5], ri->font[6], NULL);
    buffer_set_text_color(b, 0xe1, -1, 1, 1);
    strcat(game_str_buffer, game_faction_defs[ri->report_a].adjective);
    (*game_char_upper)(game_str_buffer);
    strcat(game_str_buffer, text(S_SPACE));
    strcat(game_str_buffer, game_label(L_SCORE));
    if (ri->big) {
        strcat(game_str_buffer, text(S_DASH));
        strcat(game_str_buffer, text(S_SPACE));
        strcat(game_str_buffer, game_label(L_YEAR));
        strcat(game_str_buffer, text(S_SPACE));
        say_year(game_str_buffer);
    }
    buffer_write_cent_l_5(b, game_str_buffer, ri->x, ri->y + 10, ri->w, (int)strlen(game_str_buffer));
    buffer_set_font(b, ri->font[0], ri->font[0], ri->font[0], NULL);
    buffer_set_text_color(b, 0x99, -1, 1, 1);
    ri->y += 2 * ri->line_h;
    buffer_set_clip(b, b->full);
    inner_box(ri, b, &ri->panel[1]);
    buffer_set_clip(b, b->full);
}

// A report's panel, through the drawing function's address (Chiron's where it is rebuilt and hooked).
static void draw_panel(struct game_reportif *ri, unsigned report) {
    if (report <= REPORT_SCORE && game_reportif_draw[report]) game_reportif_draw[report](ri);
}

static __attribute__((unused)) void UI_THIS reportif_on_redraw(struct game_reportif *ri) {
    reportif_reset(ri);
    draw_panel(ri, (unsigned)ri->report);
}

// ---- Events -----------------------------------------------------------------------------------------------

// A click in the panel of the military report on one of its spots opens that spot's page: kept as `picked`, the report
// marked changed, and either the window run modally (when the report's sub interface isn't the main interface's top one)
// or the report shown again.
static __attribute__((unused)) void UI_THIS reportif_on_iface_left_click(struct game_reportif *ri, int x, int y) {
    if (ri->report != REPORT_SECURITY) return;
    int id = y, kind = x;
    if (spot_check(&ri->spot, x, y, &id, &kind) == -1) return;
    ri->picked = id;
    *(int32_t *)game_at(REPORT_CHANGED) = 1;
    *(int32_t *)game_at(REPORT_NUMBER) = REPORT_SECURITY;
    if (word(IFACE_LIST + 4 * word(IFACE_TOP)) != 5) {
        UI_VCALL(void(UI_THIS *)(void *, int, void *, void *), game_at(REPORTWIN), VT_SET_MODAL, 0,
                 (void *)(uintptr_t)game_va(POP_WAIT), game_at(MAIN_IFACE));
        return;
    }
    game_reportif_report(game_at(REPORTIF_ADDR), REPORT_SECURITY, word(MODE_ARG), 0);
}

// The interface's calls that do nothing.
static __attribute__((unused)) void UI_THIS reportif_stub_8(struct game_reportif *ri, int a, int b) { (void)ri, (void)a, (void)b; }
static __attribute__((unused)) void UI_THIS reportif_on_iface_right_click(struct game_reportif *ri, int x, int y) { (void)ri, (void)x, (void)y; }
static __attribute__((unused)) void UI_THIS reportif_on_iface_left_down(struct game_reportif *ri, int x, int y) { (void)ri, (void)x, (void)y; }
static __attribute__((unused)) void UI_THIS reportif_on_iface_mouse_move(struct game_reportif *ri, int x, int y) { (void)ri, (void)x, (void)y; }
static __attribute__((unused)) int UI_THIS reportif_dialog_item_back_draw(struct game_reportif *ri, int a, int b, int c, int d) {
    (void)ri, (void)a, (void)b, (void)c, (void)d;
    return 1;
}

// ---- The military report's panel -----------------------------------------------------------------------------

enum {
    T_TYPES = 0x6873c0, T_TYPES_END = 0x6873c4, T_SEP_1 = 0x6873c8, T_SEP_2 = 0x6873cc, T_AUTO = 0x6873d0, T_AUTO_END = 0x6873d4,
    L_UNIT_TYPES = 0x38a, L_KIND = 0x38b, L_MILITARY = 0x2b6, L_AUTOMATE = 0x3bb,
};

// Two boxes in an area of the panel: the heading's box (a line and 6 high) at the area's top, and under it (2 apart) a box
// down to the bottom of the first area less 6 (the first area's, whichever area it is: the original's quirk); the working
// rectangle is left 3 inside the second.
static void heading_boxes(struct game_reportif *ri, struct game_buffer *b, const struct ui_rect *r) {
    buffer_set_clip(b, (const int32_t *)r);
    ri->x = r->left + 6;
    ri->y = r->top + 6;
    ri->w = r->right - r->left - 0xc;
    ri->h = r->bottom - r->top - 0xc;
    ri->box = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + ri->line_h + 6};
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
    ri->box.top = ri->box.bottom + 2;
    ri->box.bottom = ri->panel[0].bottom - 6;
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
    ri->box.left += 3, ri->box.top += 3, ri->box.right -= 3, ri->box.bottom -= 3;
}

static void heading(struct game_reportif *ri, struct game_buffer *b, int font, uint32_t pre, int label, uint32_t post) {
    buffer_set_font(b, ri->font[font], ri->font[5], ri->font[6], NULL);
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, text(pre));
    strcat(game_str_buffer, game_label(label));
    strcat(game_str_buffer, text(post));
    buffer_write_cent_l_5(b, game_str_buffer, ri->x, ri->y + 4, ri->w, (int)strlen(game_str_buffer));
}

// The military report's panel: in the first area, the unit types (land, sea, air, non-combat, all; the one the report is
// filtered by in the second colour) with how many of the faction's units of that kind are active, being built and lost
// (counts of 250 and over left out), each line a hot spot, and a rule under the fourth; in the fourth area the heading;
// in the second, the automation heading and its three buttons shown.
static void UI_THIS reportif_draw_security(struct game_reportif *ri) {
    struct game_buffer *b = game_at(MAIN_BUF);
    heading_boxes(ri, b, &ri->panel[0]);
    heading(ri, b, 1, T_TYPES, L_UNIT_TYPES, T_TYPES_END);
    buffer_set_font(b, ri->font[3], NULL, NULL, NULL);
    buffer_set_text_color(b, 0x99, -1, 1, 1);
    ri->y = ri->box.top + 3;
    ri->x += 4;
    ri->w -= 8;
    int f = ri->report_a;
    const struct faction_data *fd = &game_factions[f];
    char num[16];
    for (int k = 0; k < 5; k++) {
        int active = 0, queued = 0, lost = 0;
        buffer_set_text_color(b, k == ri->picked ? 0xf2 : 0x99, -1, 1, 1);
        for (int i = 0; i < 128; i++) {
            int p = i < 64 ? i : f * 64 + i - 64;
            const struct unit_proto *u = &game_protos[p];
            if (!(u->flags & PROTO_FLAG_ACTIVE)) continue;
            if (k < 3) {
                if (game_chassis[u->chassis].triad != k || game_weapons[u->weapon].offense == 0) continue;
            } else if (k == 3 && game_weapons[u->weapon].offense != 0) {
                continue;
            }
            if (fd->units_active[p] < 250) active += fd->units_active[p];
            if (fd->units_queue[p] < 250) queued += fd->units_queue[p];
            lost += fd->units_lost[p];
        }
        game_str_buffer[0] = 0;
        strcat(game_str_buffer, game_label(L_KIND + k));
        buffer_write_l_3(b, game_str_buffer, ri->x, ri->y, (int)strlen(game_str_buffer));
        game_str_buffer[0] = 0;
        snprintf(num, sizeof num, "%d", active);
        strcat(game_str_buffer, num);
        strcat(game_str_buffer, text(T_SEP_1));
        snprintf(num, sizeof num, "%d", queued);
        strcat(game_str_buffer, num);
        strcat(game_str_buffer, text(T_SEP_2));
        snprintf(num, sizeof num, "%d", lost);
        strcat(game_str_buffer, num);
        buffer_write_right_l_5(b, game_str_buffer, ri->x + ri->w, ri->y, (int)strlen(game_str_buffer));
        ri->box = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + ri->line_h};
        spot_add(&ri->spot, k, 0, ri->box.left, ri->box.top, ri->box.right - ri->box.left, ri->box.bottom - ri->box.top);
        if (k == 3) {
            ri->y += ri->line_h - 1;
            buffer_line(b, ri->x - 1, ri->y, ri->x + ri->w, ri->y, 0x99);
            ri->y += 5;
        } else {
            ri->y += ri->line_h;
        }
    }
    buffer_set_clip(b, b->full);

    const struct ui_rect *r = &ri->panel[3];
    buffer_set_clip(b, (const int32_t *)r);
    int off = ri->big ? 0x4c : 0;
    ri->x = r->left + off;
    ri->y = r->top;
    ri->w = r->right - off - r->left;
    ri->h = r->bottom - r->top;
    game_str_buffer[0] = 0;
    buffer_set_font(b, ri->font[4], ri->font[5], ri->font[6], NULL);
    buffer_set_text_color(b, 0xe1, -1, 1, 1);
    strcat(game_str_buffer, game_faction_defs[f].adjective);
    (*game_char_upper)(game_str_buffer);
    strcat(game_str_buffer, text(S_SPACE));
    strcat(game_str_buffer, game_label(L_MILITARY));
    if (ri->big) {
        strcat(game_str_buffer, text(S_DASH));
        strcat(game_str_buffer, text(S_SPACE));
        strcat(game_str_buffer, game_label(L_YEAR));
        strcat(game_str_buffer, text(S_SPACE));
        say_year(game_str_buffer);
    }
    buffer_write_cent_l_5(b, game_str_buffer, ri->x, ri->y + 10, ri->w, (int)strlen(game_str_buffer));
    buffer_set_font(b, ri->font[0], ri->font[0], ri->font[0], NULL);
    buffer_set_text_color(b, 0x99, -1, 1, 1);
    ri->y += 2 * ri->line_h;
    buffer_set_clip(b, b->full);

    heading_boxes(ri, b, &ri->panel[1]);
    heading(ri, b, 1, T_AUTO, L_AUTOMATE, T_AUTO_END);
    UI_VCALL(void(UI_THIS *)(void *, int), &ri->button_f[0], 4, 0);
    UI_VCALL(void(UI_THIS *)(void *, int), &ri->button_f[2], 4, 0);
    UI_VCALL(void(UI_THIS *)(void *, int), &ri->button_f[1], 4, 0);
    buffer_set_clip(b, b->full);
}

// ---- The secret projects report's panel ----------------------------------------------------------------------

// A StringList on the stack, as the original builds it in place (its constructor and destructor inlined).
enum { SL_VTABLE = 0x6698c4, SL_PART_VTABLE = 0x6698c0, SL_BASE_VTABLE = 0x6693a4, SL_BASE_PART = 0x6693a0, SL_VBPTR = 0x66b0ec,
       SL_VB_VTABLE = 0x6693ac, SL_HEAD = 0x9b3374 };
static void list_set_part(uint8_t *o, uint32_t vtable) {
    const int32_t *vbtable = (const int32_t *)(uintptr_t)((struct game_strlist *)o)->vbptr;
    *(uint32_t *)(o + 4 + vbtable[1]) = vtable;
}
static void list_open(uint8_t *sl) {
    memset(sl, 0, 0x40);
    uint32_t *head = game_at(SL_HEAD);
    *(uint32_t *)(sl + 4) = game_va(SL_VBPTR);
    *(uint32_t *)(sl + 0x28) = game_va(SL_VB_VTABLE);
    *(uint32_t *)(sl + 0x2c) = *head;
    *head = 0;
    strlist_ctor((struct game_strlist *)sl, 0);
    *(uint32_t *)sl = game_va(SL_VTABLE);
    list_set_part(sl, game_va(SL_PART_VTABLE));
}
static void list_close(uint8_t *sl) {
    struct game_strlist *l = (struct game_strlist *)sl;
    *(uint32_t *)sl = game_va(SL_VTABLE);
    list_set_part(sl, game_va(SL_PART_VTABLE));
    strlist_remove_all(l);
    l->idx = 0;
    *(uint32_t *)sl = game_va(SL_BASE_VTABLE);
    list_set_part(sl, game_va(SL_BASE_PART));
    strlist_remove_all(l);
    l->idx = 0;
    *(uint32_t *)game_at(SL_HEAD) = *(uint32_t *)(sl + 0x2c);
}

enum {
    RW_HOVER = 0x87be24,        // ReportWin's hover: the box the mouse is over (a project, or a base's number plus 0x400)
    PROJECT_FILE = 0x691b00,    // the file of the projects' descriptions
    WIN_C = 0x7b39e8, WIN_D = 0x7b4534,  // the two windows over the map the report hides (as BattleWin does)
    T_PROJ_LIST = 0x68737c, T_PROJ_LIST_END = 0x687380, T_PROJ_ITEM = 0x687384, T_PROJ_B = 0x687390, T_PROJ_B_END = 0x687394,
    L_PROJ_HEAD = 0x32a, L_PROJ_NONE = 0x32b, L_PROJECTS = 0x2b4, L_PROJ_B = 0x3c3,
};

// The secret projects report's panel. Unless the report before it was the base operations or the secret projects
// report, the world windows are shown and the two windows over the map told (slot 4). In the first area: the heading,
// and the description of the project in the box the mouse is over in the report (a project built, or the one a base is
// building), read from the projects' file, in smaller fonts when it doesn't fit; with no box under the mouse, a line that
// says so. The fourth area's heading; the second area framed, with its heading. The main interface's date line emptied.
// (The original also copies two of the game's strings to its stack and never uses the copies.)
static void UI_THIS reportif_draw_projects(struct game_reportif *ri) {
    uint8_t sl[0x40] __attribute__((aligned(4)));
    list_open(sl);
    if (ri->history[1] != REPORT_OPS && ri->history[1] != REPORT_PROJECTS) {
        game_worldwin_show_all(game_world_win);
        for (uint32_t w = WIN_C; w <= WIN_D; w += 0xb4c) UI_VCALL(void(UI_THIS *)(void *, int), game_at(w), 4, 0);
    }
    struct game_buffer *b = game_at(MAIN_BUF);
    heading_boxes(ri, b, &ri->panel[0]);
    heading(ri, b, 1, T_PROJ_LIST, L_PROJ_HEAD, T_PROJ_LIST_END);
    int hover = word(RW_HOVER);
    int id = hover < 0x400 ? hover : -70 - game_bases[hover - 0x400].queue[0];
    struct ui_rect *bx = &ri->box;
    if (id != -1) {
        char num[16];
        game_str_buffer[0] = 0;
        strcat(game_str_buffer, text(T_PROJ_ITEM));
        snprintf(num, sizeof num, "%d", id);
        strcat(game_str_buffer, num);
        if (!game_stringlist_load(sl, *(char **)game_at(PROJECT_FILE), game_str_buffer, 1, 0)) {
            int h = buffer_write_strings_height(b, (struct str_list *)sl, bx->right - bx->left, 0);
            if (bx->bottom - bx->top < h) {
                void *f3 = game_find_font(10, 1), *f2 = game_find_font(10, 2), *f1 = game_find_font(10, 0);
                buffer_set_font(b, f1, f2, f3, NULL);
            }
            buffer_set_text_color(b, 0xe1, -1, 1, 1);
            buffer_write_strings(b, (struct str_list *)sl, bx->left, bx->top, bx->right - bx->left, 0);
        }
    } else if (hover == -1) {
        game_str_buffer[0] = 0;
        strcat(game_str_buffer, game_label(L_PROJ_NONE));
        buffer_set_text_color(b, 0xe1, -1, 1, 1);
        buffer_wrap_3(b, game_str_buffer, bx->left, bx->top, bx->right - bx->left);
    }
    buffer_set_clip(b, b->full);

    const struct ui_rect *r = &ri->panel[3];
    buffer_set_clip(b, (const int32_t *)r);
    int off = ri->big ? 0x4c : 0;
    ri->y = r->top;
    ri->x = r->left + off;
    ri->w = r->right - r->left - off;
    ri->h = r->bottom - r->top;
    game_str_buffer[0] = 0;
    buffer_set_font(b, ri->font[4], ri->font[5], ri->font[6], NULL);
    buffer_set_text_color(b, 0xe1, -1, 1, 1);
    strcat(game_str_buffer, game_faction_defs[ri->report_a].adjective);
    (*game_char_upper)(game_str_buffer);
    strcat(game_str_buffer, text(S_SPACE));
    strcat(game_str_buffer, game_label(L_PROJECTS));
    if (ri->big) {
        strcat(game_str_buffer, text(S_DASH));
        strcat(game_str_buffer, text(S_SPACE));
        strcat(game_str_buffer, game_label(L_YEAR));
        strcat(game_str_buffer, text(S_SPACE));
        say_year(game_str_buffer);
    }
    buffer_write_cent_l_5(b, game_str_buffer, ri->x, ri->y + 10, ri->w, (int)strlen(game_str_buffer));
    buffer_set_font(b, ri->font[0], ri->font[0], ri->font[0], NULL);
    buffer_set_text_color(b, 0x99, -1, 1, 1);
    ri->y += 2 * ri->line_h;
    buffer_set_clip(b, b->full);

    r = &ri->panel[1];
    buffer_set_clip(b, (const int32_t *)r);
    ri->x = r->left + 6;
    ri->y = r->top + 6;
    ri->w = r->right - r->left - 0xc;
    ri->h = r->bottom - r->top - 0xc;
    buffer_box_sprite(b, (const int32_t *)r, game_at(FRAME_A));
    *bx = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + ri->line_h + 6};
    bx->right += 3, bx->left -= 3, bx->bottom += 3, bx->top -= 3;
    buffer_box_sprite(b, (const int32_t *)bx, game_at(FRAME_B));
    bx->left += 3, bx->right -= 3, bx->top += 3, bx->bottom -= 3;
    buffer_box_sprite(b, (const int32_t *)bx, game_at(FRAME_C));
    heading(ri, b, 4, T_PROJ_B, L_PROJ_B, T_PROJ_B_END);
    buffer_set_clip(b, b->full);
    game_str_buffer[0] = 0;
    game_main_interface_set_date(game_at(MAIN_IFACE), (int)(intptr_t)game_str_buffer);
    list_close(sl);
}

// ---- Hooks -------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec  // push ebp; mov ebp, esp
#define SEH_PROLOGUE PROLOGUE, 0x6a, 0xff  // push -1 (the exception frame's)
#define RET8 0xc2, 0x08, 0x00, 0x90, 0x90

// Each hooked entry was switched on after a planted wrong value in it changed a snap. NOT hooked: done (the window's
// modal loop not let go of changed no snap of reportwin_hand.scene), on_iface_left_click and on_iface_left_down (no
// scene's click reaches the panel's own handlers: the tabs are buttons), dialog_item_back_draw (answering 0 changed no
// snap of reportwin_score.scene), on_redraw (only the satellite attack calls it; called by hand, the panel it draws
// into the main interface's Buffer is not shown until something else updates the screen, so leaving the panel out
// changed no snap), and the destructor (run as the game exits).
static const struct hook reportif_hooks[] = {
    UI_HOOK(0x4a3460, reportif_init, SEH_PROLOGUE, 0x68, 0x8b, 0x95, 0x65, 0x00),
    // NOT HOOKED (see above): UI_HOOK(0x4a3930, reportif_done, 0x56, 0x8b, 0xf1, 0xb9, 0x78, 0x64, 0x87, 0x00),  // push esi; mov esi, ecx; mov ecx, ReportWin
    UI_HOOK(0x4a3d20, reportif_reset, PROLOGUE, 0x51, 0x53, 0x56),
    // NOT HOOKED (see above): UI_HOOK_CALL(0x4a3fc0, reportif_on_redraw, 0x56, 0x8b, 0xf1, 0xe8, 0x58, 0xfd, 0xff, 0xff),  // push esi; mov esi, ecx; call reset
    // NOT HOOKED (see above): UI_HOOK(0x4a5f40, reportif_on_iface_left_click, PROLOGUE, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x4a5fe0, reportif_on_iface_right_click, RET8),
    UI_HOOK(0x4a5ff0, reportif_stub_8, RET8),
    UI_HOOK(0x4a6000, reportif_stub_8, RET8),
    // NOT HOOKED (see above): UI_HOOK(0x4a6010, reportif_on_iface_left_down, RET8),
    UI_HOOK(0x4a6020, reportif_stub_8, RET8),
    UI_HOOK(0x4a6030, reportif_on_iface_mouse_move, RET8),
    UI_HOOK(0x4a6040, reportif_stub_8, RET8),
    // NOT HOOKED (see above): UI_HOOK(0x4a6320, reportif_dialog_item_back_draw, 0xb8, 0x01, 0x00, 0x00, 0x00),  // mov eax, 1 (then ret 0x10)
    UI_HOOK(0x4a6d60, reportif_stub_8, RET8),
    // draw_projects: proved by the second area's frame left out with the no-box line in another colour (the panel from
    // "projects" in reportwin_projects.scene)
    UI_HOOK(0x4aa0b0, reportif_draw_projects, SEH_PROLOGUE, 0x68, 0xbf, 0x95, 0x65, 0x00),  // push -1; push handler
    UI_HOOK(0x4ab600, reportif_draw_security, PROLOGUE, 0x81, 0xec, 0x08, 0x01, 0x00, 0x00),  // sub esp, 0x108
    UI_HOOK(0x4abe70, reportif_draw_score, PROLOGUE, 0x83, 0xec, 0x08),  // sub esp, 8
    // UI_HOOK(0x4acda0, reportif_dtor, SEH_PROLOGUE, 0x68, 0x6a, 0x8f, 0x65, 0x00),
    UI_HOOK(0x4ad170, reportif_ctor, SEH_PROLOGUE, 0x68, 0x2a, 0x91, 0x65, 0x00),
};

// Proved by plants: the constructor, init, draw_score (the round before), reset (the first area's box left out:
// reportwin_score.scene from "labs"), the interface's mouse move and right click (a word of the object written:
// reportwin_tabs.scene at "move-panel" and "rclick-panel"), the interface's empty slots (one function: a word counted up,
// from "labs"), draw_security (the rule 2 px lower: reportwin_security.scene from "military") and draw_projects (see
// its entry in the table).
struct hook_module reportif_module = {"reportif", reportif_hooks, UI_HOOK_COUNT(reportif_hooks), NULL, NULL, -1};
