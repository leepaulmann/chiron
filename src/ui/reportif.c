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
// module, CHIRON_SKIP=reportif gives them back. The panels of the score, secret projects, military, base operations,
// energy, labs, orbital and intelligence reports are rebuilt here, with close_ops, close_sat, the labs list's colour
// callback, the report switch (report) and the enter / leave handler (vtable slot 0, called on_status by the references);
// every report's panel is now Chiron's (draw_panel still calls them through the game's addresses, game_reportif_draw,
// which the hooks lead back here). So are the panel's events: the list selections (on_iface_selected: the base
// operations report's sorts with merge_sort, the energy and labs lists), the buttons (on_iface_button_clicked: the
// faction tabs, the governor and military buttons, the report tabs) and the button groups (on_iface_group_clicked), the
// base locator's blink (bl_anim) and the openers the console's keys and menus call (0x4ac9a0 to 0x4acbd0); checked by
// reportwin_ops_clicks, reportwin_security_clicks and reportwin_open.scene.
//
// Differences from the original that can't be seen: the exception frames of the constructor, destructor and init are not
// reproduced; init's itoa is snprintf. Differences from OpenSMACX/Thinker: they have none of these functions' bodies.
#include "reportwin.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/base.h"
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
#include "../engine/tech.h"
#include "../engine/text.h"
#include "../engine/veh.h"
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

static void UI_THIS reportif_on_redraw(struct game_reportif *ri) {
    reportif_reset(ri);
    draw_panel(ri, (unsigned)ri->report);
}

// ---- Events -----------------------------------------------------------------------------------------------

// A click in the panel of the military report on one of its spots opens that spot's page: kept as `picked`, the report
// marked changed, and either the window run modally (when the report's sub interface isn't the main interface's top one)
// or the report shown again.
static void UI_THIS reportif_on_iface_left_click(struct game_reportif *ri, int x, int y) {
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

// ---- The energy report's panel ------------------------------------------------------------------------------------

enum {
    EN_RW_HAS_BASE = 0x87be28,   // ReportWin's word at 0x59b0: 1 when the faction has a base
    EN_PER_BASE = 0x7492e0,      // energy_compute's per base figures (one word a base), what each base's economy is held to
    EN_PER_FAC = 0x749aec,       // energy_compute's per facility count (one word for each of the 70 facilities)
    EN_T_LIST_A = 0x687320, EN_T_LIST_A_END = 0x687324,
    EN_T_BASE_BAR = 0x687328, EN_T_BASE_OPEN = 0x68732c, EN_T_BASE_MID = 0x687330, EN_T_BASE_MID_2 = 0x687334,
    EN_T_BASE_CLOSE = 0x687338, EN_T_BASE_PLUS = 0x68733c,
    EN_T_LIST_B = 0x687340, EN_T_LIST_B_END = 0x687344,
    EN_T_FAC_BAR = 0x687348, EN_T_FAC_OPEN = 0x68734c, EN_T_FAC_HALF = 0x687350,
    EN_L_LIST_A = 0xbe, EN_L_LIST_A_2 = 0x2e6, EN_L_PANEL = 0x2b2, EN_L_CREDITS = 0x39, EN_L_LIST_B = 0x3c2, EN_L_UNIT = 0x17b,
    EN_FAC_COUNT = 70, EN_SECRET_PROJECT_HALVER = 25,
};
enum { EN_DLG_ROW_HEIGHT = 0x48, EN_DLG_ITEM_COUNT = 0xb4, EN_DLG_ATTACH_A = 0x24, EN_DLG_ATTACH_B = 0x28, EN_LISTBOX_DIALOG = 0xa60 };

static void en_cat(const char *t) { strcat(game_str_buffer, t); }
static void en_cat_num(int v) {
    char num[16];
    snprintf(num, sizeof num, "%d", v);
    strcat(game_str_buffer, num);
}
static int en_halved(int f) {
    int holder = game_secret_projects[EN_SECRET_PROJECT_HALVER];
    return holder >= 0 && game_bases[holder].faction == f;
}

// A list of the panel over the box `r` (the caller has already shrunk it 3 on every side): closed and made again with the
// main font (font[1]) in the one colour, its own word at 0x10 put to 0xf2.
static void en_list_open(struct game_reportif *ri, uint8_t *list, const struct ui_rect *r) {
    struct game_listbox *l = (struct game_listbox *)list;
    struct game_dialog *dlg = (struct game_dialog *)list_part(list, 2);
    listbox_close(list);
    dialog_init_3(dlg, (const int32_t *)r, 0);
    DLG_F(dlg, EN_DLG_ROW_HEIGHT) = ri->line_h + 3;
    dialog_set_font(dlg, ri->font[1], (int)(uintptr_t)ri->font[1], (int)(uintptr_t)ri->font[1]);
    dialog_set_text_color(dlg, 0x99, -1, 1, 1);
    dialog_set_text_color2(dlg, 0x99, -1, 1, 1);
    dialog_set_text_color3(dlg, 0x99, -1, 1, 1);
    l->f10 = 0xf2;
}
// The list finished: nothing counted, attached to the main interface's window (flags 0x80020).
static void en_list_attach(uint8_t *list) {
    struct game_listbox *l = (struct game_listbox *)list;
    struct game_dialog *dlg = (struct game_dialog *)list_part(list, 2);
    l->f2c = 0;
    l->f14 = -1;
    DLG_F(dlg, EN_DLG_ITEM_COUNT) = 0;
    game_listbox_attach(list + EN_LISTBOX_DIALOG, game_at(MAIN_IFACE), DLG_F(dlg, EN_DLG_ATTACH_A), DLG_F(dlg, EN_DLG_ATTACH_B), 0x80020);
}
static void en_list_show(uint8_t *list) { UI_VCALL(void(UI_THIS *)(void *, int), list_part(list, 1), 0x4, 0); }

// The energy report's panel (its two lists are the faction's bases, and the facilities by how many the faction has):
// energy_compute is run for the report's faction; in the first area a heading box (in the fourth font) with a line of
// two labels, under it the list of the faction's bases, each as "name | economy | figure (+ when the economy is at least
// the figure) difference unit" with the id of the base plus 0x400; in the fourth area, the heading (the faction's adjective in
// capitals, a label, and on a wide screen the year), then below it the faction's energy reserves; in the second area the
// heading box with the second list's heading, and the list of the facilities of which energy_compute counted any, each as
// "count facility | upkeep unit" (the upkeep halved, ".5" when odd, when the project in slot 25 belongs to the faction), the
// id the facility's number. ReportWin's hover (0x87be24, and the word at 0x87be28, which says it is a base's number) picks
// what is selected: when the faction has a base, the first list selects the hovered base (the first row when the hover is
// under 0x400, else the row of that id) and the second none; otherwise the first none and the second the row of the hover.
// Quirks kept: the heading's text colour and the list text's are whatever the panel before left; the second list's box is
// from the first area's heading's bottom (the first box's bottom, the original's box variable) +2 down to the
// area's bottom, as the military report's is; list ids and counts are read straight from energy_compute's words.
static void UI_THIS reportif_draw_energy(struct game_reportif *ri) {
    struct game_buffer *b = game_at(MAIN_BUF);
    game_energy_compute(ri->report_a, 0);
    const struct ui_rect *p0 = &ri->panel[0];
    buffer_set_clip(b, (const int32_t *)p0);
    ri->x = p0->left + 6;
    ri->y = p0->top + 6;
    ri->w = p0->right - p0->left - 0xc;
    ri->h = p0->bottom - p0->top - 0xc;
    buffer_set_font(b, ri->font[4], ri->font[5], ri->font[6], NULL);
    ri->box = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + ri->line_h + 6};
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));

    char *s = game_str_buffer;
    s[0] = 0;
    en_cat(text(EN_T_LIST_A));
    en_cat(game_label(EN_L_LIST_A));
    en_cat(text(S_SPACE));
    en_cat(game_label(EN_L_LIST_A_2));
    en_cat(text(EN_T_LIST_A_END));
    buffer_write_cent_l_5(b, s, ri->x, ri->y + 4, ri->w, (int)strlen(s));

    int top = ri->box.bottom + 2;
    ri->box = (struct ui_rect){ri->x, top, ri->x + ri->w, ri->y + ri->h};
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
    ri->box.left += 3, ri->box.top += 3, ri->box.right -= 3, ri->box.bottom -= 3;
    game_scroll_look_basewin();

    // The bases.
    en_list_open(ri, ri->list_a, &ri->box);
    const int32_t *per_base = game_at(EN_PER_BASE);
    for (int j = 0; j < *game_base_count; j++) {
        if (game_bases[j].faction != ri->report_a) continue;
        s[0] = 0;
        say_base(s, j);
        en_cat(text(EN_T_BASE_BAR));
        en_cat(text(EN_T_BASE_OPEN));
        en_cat_num(game_bases[j].economy_total);
        en_cat(text(EN_T_BASE_MID));
        en_cat(text(EN_T_BASE_MID_2));
        en_cat_num(per_base[j]);
        en_cat(text(EN_T_BASE_CLOSE));
        if (game_bases[j].economy_total >= per_base[j]) en_cat(text(EN_T_BASE_PLUS));
        en_cat_num(game_bases[j].economy_total - per_base[j]);
        en_cat(game_label(EN_L_UNIT));
        game_listbox_item(ri->list_a, s, j + 0x400);
    }
    en_list_attach(ri->list_a);
    struct game_listbox *la = (struct game_listbox *)ri->list_a;
    if (word(EN_RW_HAS_BASE) != 0) {
        int hover = word(RW_HOVER);
        if (hover < 0x400) listbox_set_selected_pos(la, 0, 1);
        else listbox_set_selected_id(la, hover);
    } else {
        listbox_set_selected_pos(la, -1, 1);
    }
    en_list_show(ri->list_a);
    game_scroll_look_default();
    buffer_set_clip(b, b->full);

    // The fourth area: the heading, and the energy reserves under it.
    const struct ui_rect *r = &ri->panel[3];
    buffer_set_clip(b, (const int32_t *)r);
    int off = ri->big ? 0x4c : 0;
    ri->y = r->top;
    ri->x = r->left + off;
    ri->w = r->right - off - r->left;
    ri->h = r->bottom - r->top;
    s[0] = 0;
    buffer_set_font(b, ri->font[4], ri->font[5], ri->font[6], NULL);
    buffer_set_text_color(b, 0xe1, -1, 1, 1);
    en_cat(game_faction_defs[ri->report_a].adjective);
    (*game_char_upper)(s);
    en_cat(text(S_SPACE));
    en_cat(game_label(EN_L_PANEL));
    if (ri->big) {
        en_cat(text(S_DASH));
        en_cat(text(S_SPACE));
        en_cat(game_label(L_YEAR));
        en_cat(text(S_SPACE));
        say_year(s);
    }
    buffer_write_cent_l_5(b, s, ri->x, ri->y + 10, ri->w, (int)strlen(s));
    buffer_set_font(b, ri->font[0], ri->font[0], ri->font[0], NULL);
    buffer_set_text_color(b, 0x99, -1, 1, 1);
    ri->y += 2 * ri->line_h;
    s[0] = 0;
    en_cat(game_label(EN_L_CREDITS));
    en_cat(text(0x682e94));  // ": "
    en_cat_num(game_factions[ri->report_a].energy_credits);
    buffer_write_cent_l_5(b, s, ri->x, ri->y, ri->w, (int)strlen(s));
    buffer_set_font(b, ri->font[4], ri->font[5], ri->font[6], NULL);
    buffer_set_clip(b, b->full);

    // The second area: its heading box and the facilities.
    r = &ri->panel[1];
    buffer_set_clip(b, (const int32_t *)r);
    ri->x = r->left + 6;
    ri->y = r->top + 6;
    ri->w = r->right - r->left - 0xc;
    ri->h = r->bottom - r->top - 0xc;
    ri->box = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + ri->line_h + 6};
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
    s[0] = 0;
    en_cat(text(EN_T_LIST_B));
    en_cat(game_label(EN_L_LIST_B));
    en_cat(text(EN_T_LIST_B_END));
    buffer_write_cent_l_5(b, s, ri->x, ri->y + 4, ri->w, (int)strlen(s));
    top = ri->box.bottom + 2;
    ri->box = (struct ui_rect){ri->x, top, ri->x + ri->w, ri->y + ri->h};
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
    ri->box.left += 3, ri->box.top += 3, ri->box.right -= 3, ri->box.bottom -= 3;
    game_scroll_look_basewin();
    en_list_open(ri, ri->list_b, &ri->box);
    const int32_t *per_fac = game_at(EN_PER_FAC);
    for (int i = 0; i < EN_FAC_COUNT; i++) {
        int cnt = per_fac[i];
        if (cnt == 0) continue;
        s[0] = 0;
        en_cat_num(cnt);
        en_cat(text(S_SPACE));
        en_cat(game_strings_get(game_strings, game_facilities[i].name));
        en_cat(text(EN_T_FAC_BAR));
        en_cat(text(EN_T_FAC_OPEN));
        if (en_halved(ri->report_a)) {
            int odd = (fac_maint(i, ri->report_a) * cnt) & 1;
            en_cat_num(fac_maint(i, ri->report_a) * cnt / 2);
            if (odd) en_cat(text(EN_T_FAC_HALF));
        } else {
            en_cat_num(fac_maint(i, ri->report_a) * cnt);
        }
        en_cat(game_label(EN_L_UNIT));
        game_listbox_item(ri->list_b, s, i);
    }
    en_list_attach(ri->list_b);
    struct game_listbox *lb = (struct game_listbox *)ri->list_b;
    if (word(EN_RW_HAS_BASE) != 0) listbox_set_selected_pos(lb, -1, 1);
    else listbox_set_selected_id(lb, word(RW_HOVER));
    en_list_show(ri->list_b);
    game_scroll_look_default();
    buffer_set_clip(b, b->full);
}


// ReportIf's draw_labs has two reads of its own, both in the pad around 0x1e1d8 (the pad GAME_PAD(0x1e1d8,0x1e1dc)): a
// flag that says the panel lists techs (non-zero) or bases (zero), and in the tech listing the selected tech is the word at
// 0x885f30 (ReportWin's, past that object).
#define LABS_IF_TECHS(ri) (*(int32_t *)((uint8_t *)(ri) + 0x1e1d8))
enum {
    LABS_IF_SELECTED = 0x885f30,
    LABS_IF_T_BAR = 0x6872cc, LABS_IF_T_OPEN = 0x6872d0, LABS_IF_T_CLOSE = 0x6872d4,  // the tech list's item: "|" "[" "]"
    LABS_IF_T_BAR_B = 0x6872d8, LABS_IF_T_PLUS = 0x6872dc, LABS_IF_T_DOT = 0x6872e0,  // the base list's item
    LABS_IF_T_POINT = 0x6872e4,                                                      // the "." before the energy's tenths
    LABS_IF_T_HEAD_OPEN = 0x6872e8, LABS_IF_T_HEAD_CLOSE = 0x6872ec,                 // around the research heading
    LABS_IF_T_BAR_0 = 0x6872f0,                                                      // the four bars' texts, 12 bytes apart: 3 each
    LABS_IF_FACTION_NAMES = 0x946d54, LABS_IF_FACTION_STEP = 0x59c,                  // a faction's name in this table
    LABS_IF_TECH_PREQ2 = 0x94f380, LABS_IF_TECH_PREQ2_END = 0x9502a0,                // the 88 techs' second prerequisite, 0x2c apart
};

// The callback the tech list hands each item before it is drawn (0x4a8440, cdecl): the list's window's Buffer gets the
// colour of the tech's category. a is the window (the list's owner), b the item's id (the tech). Answers 0.
static int __attribute__((cdecl)) labs_item_colour(uint8_t *win, int tech) {
    buffer_set_text_color3((struct game_buffer *)(win + 0x444), game_mandate_color(tech_category(tech)), 0, 1, 1);
    return 0;
}

// The labs report's panel. The first area: its heading boxes (frames 0x78d5a0 then 0x78d528) and below them a list over
// the rest. The list is of techs when the pad word at 0x1e1d8 is set (the techs the faction has, the least costly first:
// "NAME|[Category depth]", the item's id the tech, each drawn in its category's colour by the callback, the selected tech
// the one at 0x885f30) or of the faction's bases ("name|+labs (labs-with-the-research-setting)unit", the id the base's
// number plus 0x400, none selected). The fourth area: the faction's name, label 0x2b1 and on a wide screen ", label 0x2da,
// year", centred; then the tech rate, the labs gathered, and the faction's labs a turn (energy_compute's) as a percentage
// and tenths. The second area: a heading box of the current research ("[NAME n]", or label 0x2c0 without a count), and four
// bars (frames by category) with how many of the techs of each category the faction has, as a percentage.
// Quirks kept: the heading's research name is written when the faction's transcendent count (the word at faction + 0x368)
// is NOT zero, and followed by that count, in the colour of category 1; the list's callback is the original's own code (its
// address is stored as the original stores it); the faction's name comes from a table 0x59c apart; the bars' text is placed
// by a row height a quarter of the area's remainder less 15; tech_category's answer above 3 skips a tech in the count.
static void UI_THIS reportif_draw_labs(struct game_reportif *ri) {
    struct game_buffer *b = game_at(MAIN_BUF);
    int fac = ri->report_a;
    const struct ui_rect *p0 = &ri->panel[0];
    buffer_set_clip(b, (const int32_t *)p0);
    ri->x = p0->left + 6;
    ri->y = p0->top + 6;
    ri->w = p0->right - p0->left - 0xc;
    ri->h = p0->bottom - p0->top - 0xc;
    UI_VCALL(void(UI_THIS *)(void *, int), &ri->button_b[0], 4, 0);
    UI_VCALL(void(UI_THIS *)(void *, int), &ri->button_b[1], 4, 0);
    ri->box = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + 0x1a};
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_B));
    ri->box.top = ri->box.bottom + 2;
    ri->box.bottom = p0->bottom - 6;
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
    ri->y += 0x20;
    ri->h -= 0x20;
    ri->box = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + ri->h};
    ri->box.left += 3, ri->box.right -= 3, ri->box.top += 3, ri->box.bottom -= 3;
    game_scroll_look_basewin();
    en_list_open(ri, ri->list_a, &ri->box);
    ((struct game_listbox *)ri->list_a)->f34 = (int32_t)(uintptr_t)game_va(0x4a8440);  // labs_item_colour's original

    char *s = game_str_buffer;
    if (LABS_IF_TECHS(ri)) {
        int32_t tmp[0x5a];
        for (int t = 0; t < 0x59; t++) {
            if (has_tech(t, fac)) {
                int depth = tech_recurse(t, 0);
                tmp[t] = tech_category(t) + 4 * depth;
            } else {
                tmp[t] = 0;
            }
        }
        tmp[0x59] = 999999;
        for (int pass = 0; pass < 0x59; pass++) {
            int best = 0x59;
            for (int t = 0; t < 0x59; t++)
                if (tmp[t] != 0 && tmp[t] < tmp[best]) best = t;
            if (best >= 0x59) break;
            s[0] = 0;
            say_tech(s, best, 0);
            en_cat(text(LABS_IF_T_BAR));
            en_cat(text(LABS_IF_T_OPEN));
            int v = tmp[best];
            en_cat(game_label(0x275 + (v & 3)));
            en_cat(text(S_SPACE));
            en_cat_num(v >> 2);
            en_cat(text(LABS_IF_T_CLOSE));
            game_listbox_item(ri->list_a, s, best);
            tmp[best] = 0;
        }
    } else {
        for (int i = 0; i < *game_base_count; i++) {
            if (game_bases[i].faction != fac) continue;
            s[0] = 0;
            say_base(s, i);
            en_cat(text(LABS_IF_T_BAR_B));
            en_cat(text(LABS_IF_T_PLUS));
            en_cat_num(game_bases[i].labs_total);
            en_cat(text(S_SPACE));
            en_cat(text(0x682e9c));  // "("
            int v = game_factions[fac].se_pending[SE_RESEARCH];
            v = v < -5 ? -5 : v > 5 ? 5 : v;
            int x = (v + 10) * game_bases[i].labs_total * 10;
            en_cat_num(x / 100);
            int rem = x % 100;
            if (rem != 0) {
                en_cat(text(LABS_IF_T_DOT));
                en_cat_num(rem / 10);
            }
            en_cat(text(0x682e98));  // ")"
            en_cat(game_label(0x17b));
            game_listbox_item(ri->list_a, s, i + 0x400);
        }
    }
    en_list_attach(ri->list_a);
    struct game_listbox *la = (struct game_listbox *)ri->list_a;
    if (LABS_IF_TECHS(ri)) listbox_set_selected_id(la, word(LABS_IF_SELECTED));
    else listbox_set_selected_pos(la, -1, 1);
    en_list_show(ri->list_a);
    game_scroll_look_default();
    buffer_set_clip(b, b->full);

    // The fourth area: the heading and the three figures.
    const struct ui_rect *p3 = &ri->panel[3];
    buffer_set_clip(b, (const int32_t *)p3);
    int inset = ri->big ? 0x4c : 0;
    ri->x = p3->left + inset;
    ri->y = p3->top;
    ri->w = p3->right - inset - p3->left;
    ri->h = p3->bottom - p3->top;
    s[0] = 0;
    buffer_set_font(b, ri->font[4], ri->font[5], ri->font[6], NULL);
    buffer_set_text_color(b, 0xe1, -1, 1, 1);
    en_cat((char *)game_at(LABS_IF_FACTION_NAMES + LABS_IF_FACTION_STEP * fac));
    (*game_char_upper)(s);
    en_cat(text(S_SPACE));
    en_cat(game_label(0x2b1));
    if (ri->big) {
        en_cat(text(S_DASH));
        en_cat(text(S_SPACE));
        en_cat(game_label(L_YEAR));
        en_cat(text(S_SPACE));
        say_year(s);
    }
    buffer_write_cent_l_5(b, s, ri->x, ri->y + 10, ri->w, (int)strlen(s));
    buffer_set_font(b, ri->font[0], ri->font[0], ri->font[0], NULL);
    buffer_set_text_color(b, 0x99, -1, 1, 1);
    ri->y += 2 * ri->line_h;
    s[0] = 0;
    en_cat(game_label(0x178));
    en_cat(text(0x682e94));  // ": "
    en_cat_num(tech_rate(fac));
    for (int i = 0; i < 4; i++) en_cat(text(S_SPACE));
    en_cat(game_label(0x179));
    en_cat(text(0x682e94));
    en_cat_num(*(int32_t *)((uint8_t *)&game_factions[fac] + 0x3c8));
    if (ri->big) {
        for (int i = 0; i < 4; i++) en_cat(text(S_SPACE));
    } else {
        buffer_write_cent_l_5(b, s, ri->x, ri->y, ri->w, (int)strlen(s));
        ri->y += ri->line_h;
        s[0] = 0;
    }
    en_cat(game_label(0x17a));
    en_cat(text(0x682e94));
    game_energy_compute(fac, 0);
    en_cat_num(word(0x749ae0) / 100);
    if (word(0x749ae0) % 100 != 0) {
        en_cat(text(LABS_IF_T_POINT));
        en_cat_num((word(0x749ae0) % 100) / 10);
    }
    buffer_write_cent_l_5(b, s, ri->x, ri->y, ri->w, (int)strlen(s));

    // The second area: the research heading and the four bars.
    buffer_set_clip(b, b->full);
    const struct ui_rect *p1 = &ri->panel[1];
    buffer_set_clip(b, (const int32_t *)p1);
    ri->x = p1->left + 6;
    ri->y = p1->top + 6;
    ri->w = p1->right - p1->left - 0xc;
    ri->h = p1->bottom - p1->top - 0xc;
    buffer_set_font(b, ri->font[1], ri->font[3], ri->font[6], NULL);
    ri->box = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + ri->line_h + 6};
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
    ri->box.top = ri->box.bottom + 2;
    ri->box.bottom = p1->bottom - 6;
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
    s[0] = 0;
    en_cat(text(LABS_IF_T_HEAD_OPEN));
    if (game_factions[fac].transcendent_techs != 0) {
        buffer_set_text_color3(b, game_mandate_color(1), -1, 1, 1);
        say_tech(s, game_factions[fac].tech_research_id, 0);
        (*game_char_upper)(s);
        en_cat(text(S_SPACE));
        en_cat_num(game_factions[fac].transcendent_techs);
    } else {
        buffer_set_text_color3(b, 0xe1, -1, 1, 1);
        en_cat(game_label(0x2c0));
    }
    en_cat(text(LABS_IF_T_HEAD_CLOSE));
    ri->h -= 4;
    ri->y += 4;
    buffer_write_cent_l_5(b, s, ri->x, ri->y, ri->w, (int)strlen(s));
    ri->h -= ri->line_h;
    ri->y += ri->line_h;
    buffer_set_text_color3(b, 0xe1, -1, 1, 1);
    ri->h -= 2;
    ri->x += 3;
    int step = ri->h / 4 - 15;
    ri->w -= 6;

    // How many of the techs of each category there are (those with a prerequisite of -2 are left out) and how many the faction has.
    int count[4] = {0, 0, 0, 0}, have[4] = {0, 0, 0, 0};
    for (uint32_t a = LABS_IF_TECH_PREQ2, t = 0; a < LABS_IF_TECH_PREQ2_END; a += 0x2c, t++) {
        if (word(a - 4) + 2 == 0 || word(a) + 2 == 0) continue;
        unsigned cat = (unsigned)tech_category((int)t);
        if (cat > 3) continue;
        count[cat]++;
        if (has_tech((int)t, fac)) have[cat]++;
    }
    static const uint32_t back[4] = {0x78db18, 0x78db90, 0x78dc08, 0x78dc80};
    static const uint32_t fill[4] = {0x78dac8, 0x78db40, 0x78dbb8, 0x78dc30};
    for (int c = 0; c < 4; c++) {
        ri->y += c == 0 ? 8 : step;
        s[0] = 0;
        ri->box = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + 0xf};
        buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(back[c]));
        ri->box.right = ri->w * have[c] / count[c] + ri->x;
        buffer_set_clip(b, (const int32_t *)&ri->box);
        ri->box.right = ri->w + ri->x;
        buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(fill[c]));
        buffer_set_clip(b, b->full);
        ri->y += 0xf;
        buffer_set_text_color3(b, game_mandate_color(c), -1, 1, 1);
        en_cat(text(LABS_IF_T_BAR_0 + 12 * c));
        en_cat(game_label(0x209 + c));
        en_cat(text(S_SPACE));
        en_cat(text(S_SPACE));
        en_cat(text(S_SPACE));
        en_cat_num(have[c] * 100 / count[c]);
        en_cat(text(LABS_IF_T_BAR_0 + 12 * c + 4));
        en_cat(text(LABS_IF_T_BAR_0 + 12 * c + 8));
        buffer_write_l_3(b, s, ri->x + 2, (step - ri->line_h) / 2 + ri->y, (int)strlen(s));
    }
}


enum {
    SATI_SEL = 0x88037c,             // ReportWin's group_b.sel (rw + 0x9f04): which view
    SATI_VIEW_TABLE = 0xd3c,
    SATI_BUTTON_C2 = 0x881a24, SATI_BUTTON_C0 = 0x88038c, SATI_BUTTON_C1 = 0x880ed8,  // ReportWin's button_c[2], [0], [1]
    SATI_TIMER_A = 0x884738, SATI_TIMER_B = 0x884760,  // ReportWin's timer_b[0], [1]
    SATI_T_TAG_A = 0x687398, SATI_T_JOIN_A = 0x6873a0,   // the first panel's text: "SAT0", and " " between its lines
    SATI_T_HEAD_A = 0x6873a4, SATI_T_HEAD_A_END = 0x6873a8,
    SATI_T_TAG_B = 0x6873ac, SATI_T_JOIN_B = 0x6873b4,
    SATI_T_HEAD_B = 0x6873b8, SATI_T_HEAD_B_END = 0x6873bc,
    SATI_TEXT_INIT_A1 = 0x8a6254, SATI_TEXT_INIT_A2 = 0x8a6258, SATI_TEXT_INIT_B1 = 0x8a625c, SATI_TEXT_INIT_B2 = 0x8a6260,
    SATI_BUTTON_FONT = 0x6e84b4,     // a Font object of the game's, the choice buttons' text
    SATI_L_ORBITAL = 0x2b5, SATI_L_HEAD_A = 0x3c6, SATI_L_HEAD_B = 0x3c7,
    SATI_GROUP_USER = 0xce,
    SATI_VT_SHOW = 4, SATI_VT_HIDE = 8, SATI_VT_REDRAW = 0xf8,
};

static void sati_show(void *w) { UI_VCALL(void(UI_THIS *)(void *, int), w, SATI_VT_SHOW, 0); }
static void sati_hide(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, SATI_VT_HIDE); }
static char *sati_text_get(void) { return ((char *(*)(void))game_text_get)(); }

// How many satellites (of all four kinds) and bases with a survey pod a faction has: what makes its button shown.
static int sati_total(int f) {
    const struct faction_data *fd = &game_factions[f];
    return fd->satellites[0] + fd->satellites[1] + fd->satellites[3] + fd->satellites[2] + reportwin_sat_bases(f);
}

// The area as one box (framed with the third frame), the working rectangle 4 inside it (left, top and width; the height
// is the box's).
static void sati_text_box(struct game_reportif *ri, struct game_buffer *b, const struct ui_rect *r) {
    ri->x = r->left + 6;
    ri->y = r->top + 6;
    ri->w = r->right - r->left - 0xc;
    ri->h = r->bottom - r->top - 0xc;
    ri->box = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + ri->h};
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
    ri->x += 4;
    ri->y += 4;
    ri->w -= 8;
}

// The help text of the script (its section `tag`, read up to the first empty line, each line parsed and joined with
// `join`) wrapped into the working rectangle in the main font and the colour 0xe1. Quirks kept: a section that fails to
// open is closed anyway; a section that ends before an empty line leaves the text unwritten (no flush).
static void sati_read_text(struct game_reportif *ri, struct game_buffer *b, uint32_t init1, uint32_t init2, uint32_t tag, uint32_t join) {
    char s1[0x400], s2[0x100];
    strcpy(s1, text(init1));
    strcpy(s2, text(init2));
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, text(tag));
    if (game_x_text_open(*game_script_file, game_str_buffer)) {
        game_text_close();
        return;
    }
    buffer_set_font(b, ri->font[1], NULL, NULL, NULL);
    buffer_wrap_flying(b, s1, ri->x, ri->y, ri->w);
    buffer_set_text_color(b, 0xe1, -1, 1, 1);
    for (;;) {
        char *line = sati_text_get();
        if (!line) break;
        if (*line == 0) {
            if (strlen(s1) > 0) buffer_wrap_flying_2(b, s1);
            buffer_wrap_flying_flush(b);
            break;
        }
        s2[0] = 0;
        game_parse_string(line, s2);
        strcat(s1, s2);
        strcat(s1, text(join));
    }
    game_text_close();
}

// The two boxes of a heading area (as heading_boxes does but without setting the clip, which is already set): the heading's
// box and under it (2 apart) a box down to the FIRST area's bottom less 6 (the original's quirk), the working rectangle 3
// inside the second.
static void sati_head_boxes(struct game_reportif *ri, struct game_buffer *b, const struct ui_rect *r) {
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

// The orbital report's panel. All four areas are worked: the first and second (the second drawn last) by the view ReportWin shows
// (its first button's id, 0xd3c, the table): with the table, each is a box of the script's help text (the first the section
// SAT0, the second SAT1), the faction buttons (first area) and the satellite buttons (second) hidden; with the orbit
// view, the first holds the heading "[" label "]" and, in its second box, the faction buttons (one for each faction but the
// player's whose satellites and survey-pod bases are more than none, each of the others hidden), and the second holds
// the heading and, for the faction picked (group_c) the kinds of satellite it has as buttons one under the other (made
// again every time, the picked kind put back), its choice given to the attack. The fourth area's heading is
// the faction's adjective in capitals, the report's label and on a wide screen the year.
// Quirks kept: both text panels are not drawn at all when the script section fails to open (it is closed anyway); the
// kind buttons' loop ends at the fifth button when the expansion is not played, which skips putting the picked kind
// back; the busy word (0x1e234) is 1 while the buttons are made, left 0 on the paths that skip them; with nothing
// picked in group_d the attack's button (0x881a24) is hidden unless it is held; the first area's heading box ends at the
// first area's bottom for both areas.
static void UI_THIS reportif_draw_sat(struct game_reportif *ri) {
    struct game_buffer *b = game_at(MAIN_BUF);
    struct ui_rect *p0 = &ri->panel[0];
    buffer_set_clip(b, (const int32_t *)p0);
    int table = word(SATI_SEL) == SATI_VIEW_TABLE;

    // The first area.
    if (table) {
        sati_text_box(ri, b, p0);
        for (int f = 1; f < 8; f++)
            if (f != *game_current_faction) sati_hide(&ri->button_d[f - 1]);
        sati_read_text(ri, b, SATI_TEXT_INIT_A1, SATI_TEXT_INIT_A2, SATI_T_TAG_A, SATI_T_JOIN_A);
    } else {
        sati_head_boxes(ri, b, p0);
        heading(ri, b, 1, SATI_T_HEAD_A, SATI_L_HEAD_A, SATI_T_HEAD_A_END);
        for (int f = 1; f < 8; f++) {
            if (f == *game_current_faction) continue;
            if (sati_total(f) != 0) sati_show(&ri->button_d[f - 1]);
            else sati_hide(&ri->button_d[f - 1]);
        }
    }

    // The fourth area: the heading.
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
    strcat(game_str_buffer, game_label(SATI_L_ORBITAL));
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

    // The second area.
    const struct ui_rect *p1 = &ri->panel[1];
    buffer_set_clip(b, (const int32_t *)p1);
    if (table) {
        sati_text_box(ri, b, p1);
        for (int k = 0; k < 5; k++) sati_hide(&ri->button_e[k]);
        sati_read_text(ri, b, SATI_TEXT_INIT_B1, SATI_TEXT_INIT_B2, SATI_T_TAG_B, SATI_T_JOIN_B);
        buffer_set_clip(b, b->full);
        return;
    }
    sati_head_boxes(ri, b, p1);
    heading(ri, b, 1, SATI_T_HEAD_B, SATI_L_HEAD_B, SATI_T_HEAD_B_END);
    ri->x = p1->left + 9;
    ri->y = p1->top + 0x20;
    ri->w = p1->right - p1->left - 0x12;
    int faction = ri->group_c.sel;
    if (faction < 1 || faction >= 8) faction = -1;
    if (faction == -1) {
        buffer_set_clip(b, b->full);
        return;
    }
    ri->f1e234[0] = 1;
    int picked = ri->group_d.sel;
    if (picked < 0x41 || picked >= 0x46) picked = -1;
    button_group_init(&ri->group_d, SATI_GROUP_USER, 0);
    int bases = 0, expansion = *game_expansion != 0, restore = 1;
    for (int k = 0; k < 5; k++) {
        game_str_buffer[0] = 0;
        if (k == 4 && !expansion) {
            sati_hide(&ri->button_e[4]);
            restore = 0;
            break;
        }
        int fac = k == 4 ? FAC_GEOSYNC_SURVEY_POD : FAC_SKY_HYDRO_LAB + k;
        strcat(game_str_buffer, game_strings_get(game_strings, game_facilities[fac].name));
        ri->box = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + 0x14};
        struct game_flat_button *btn = &ri->button_e[k];
        game_base_button_init(btn, game_str_buffer, 0x41 + k, ri->box.left, ri->box.top, ri->box.right - ri->box.left,
                              ri->box.bottom - ri->box.top, game_at(MAIN_IFACE), 0);
        buffer_set_font(&btn->base.buf, game_at(SATI_BUTTON_FONT), NULL, NULL, NULL);
        UI_VCALL(void(UI_THIS *)(void *), btn, SATI_VT_REDRAW);
        sati_hide(btn);
        bases = reportwin_sat_bases(faction);
        int have = k == 4 ? bases != 0 : game_factions[faction].satellites[k] != 0;
        if (have) {
            sati_show(btn);
            button_group_add(&ri->group_d, &btn->base);
            ri->y += 0x16;
        }
    }
    if (restore) {
        int k = picked - 0x41;
        int keep = picked != -1 && (k == 4 ? bases != 0 : k < 4 && game_factions[faction].satellites[k] != 0);
        if (keep) {
            button_group_set(&ri->group_d, picked, 1);
        } else {
            struct game_flat_button *held = game_at(SATI_BUTTON_C2);
            if (!held->base.group) held->base.pressed = 0;
            game_win_hide(held);
        }
    }
    ri->f1e234[0] = 0;
    buffer_set_clip(b, b->full);
}

// The orbital panel closed (by report, before another is drawn): the faction buttons other than the player's and the
// five kind buttons hidden, and ReportWin's three buttons (the attack's, the table's and the orbit view's) hidden, each told
// it is no longer pressed unless it is in a group; ReportWin's two timers stopped (the first is the dots' animation).
static void UI_THIS reportif_close_sat(struct game_reportif *ri) {
    for (int f = 1; f < 8; f++)
        if (f != *game_current_faction) sati_hide(&ri->button_d[f - 1]);
    for (int k = 0; k < 5; k++) sati_hide(&ri->button_e[k]);
    static const uint32_t buttons[3] = {SATI_BUTTON_C2, SATI_BUTTON_C0, SATI_BUTTON_C1};
    for (int i = 0; i < 3; i++) {
        struct game_flat_button *btn = game_at(buttons[i]);
        if (!btn->base.group) btn->base.pressed = 0;
        game_win_hide(btn);
    }
    time_stop(game_at(SATI_TIMER_A));
    time_stop(game_at(SATI_TIMER_B));
}

// The panel of the intelligence report (ReportIf's draw_intel). A = ri->report_a, B = ri->report_b (see the ReportWin
// part). `seen` as there. First area: a heading box "[TECHNOLOGY]" (fourth font, written at y + 4, centred), the box under
// it down to the area's bottom less 6 (y + h), and in it (shrunk 3) a list of B's techs (ids 0 to 0x58 B has), each with
// " (*)" after it when A doesn't have the tech, ids the tech numbers; the techs are listed only when `seen`; the list is
// closed and made again whether or not it has any rows. Fourth area: the heading in capitals (A's adjective, the report's
// title label, and on a wide screen the year), centred 10 down; the second area: "[BASES]", and the list of B's bases that
// are shown (when `seen`, or B is A, or the base's visibility has A's bit): "name|size", where size is the base's size
// (when `seen`) or the size last seen by A (pop_seen[A]), as the unsigned byte; ids the base numbers.
// Quirks kept: the heading's font is set before the boxes (as energy's); the fourth area's heading does not move y or reset
// the font; the second area's heading is written in whatever font the fourth area's heading left (the fourth font); the
// tech list's first-area box is the same box as the heading's (the original's variable), as in the military and energy
// panels; the sizes are written as an unsigned byte (a negative size would print as 255 less its magnitude).
// The original's dead sibling close_intel (0x4ac980) is not rebuilt.

enum {
    I_T_TECHS = 0x6873d8, I_T_TECHS_END = 0x6873dc,   // "[" and "]"
    I_T_LACKS = 0x6873e0,                              // " (*)"
    I_T_BASES = 0x6873e8, I_T_BASES_END = 0x6873ec,   // "[" and "]"
    I_T_BAR = 0x6873f0,                                // "|"
    I_L_TECHS = 0x175, I_L_BASES = 0x176, I_L_TITLE_IF = 0x2b8,
    I_BASE_TABLE = 0x97d040,
};

static void UI_THIS reportif_draw_intel(struct game_reportif *ri) {
    int a = ri->report_a, fb = ri->report_b;
    int seen;
    if ((*(uint8_t *)game_at(0x9a64c0) & 0x80) || game_spying(fb) || (game_factions[a].diplo_status[fb] & 1)) seen = 1;
    else seen = 0;

    struct game_buffer *b = game_at(MAIN_BUF);
    char *s = game_str_buffer;
    const struct ui_rect *p0 = &ri->panel[0];
    buffer_set_clip(b, (const int32_t *)p0);
    ri->x = p0->left + 6;
    ri->y = p0->top + 6;
    ri->w = p0->right - p0->left - 0xc;
    ri->h = p0->bottom - p0->top - 0xc;
    buffer_set_font(b, ri->font[4], ri->font[5], ri->font[6], NULL);
    ri->box = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + ri->line_h + 6};
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
    s[0] = 0;
    strcat(s, text(I_T_TECHS));
    strcat(s, game_label(I_L_TECHS));
    strcat(s, text(I_T_TECHS_END));
    buffer_write_cent_l_5(b, s, ri->x, ri->y + 4, ri->w, (int)strlen(s));
    int top = ri->box.bottom + 2;
    ri->box = (struct ui_rect){ri->x, top, ri->x + ri->w, ri->y + ri->h};
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
    ri->box.left += 3, ri->box.top += 3, ri->box.right -= 3, ri->box.bottom -= 3;
    game_scroll_look_basewin();

    en_list_open(ri, ri->list_a, &ri->box);
    if (seen) {
        for (int i = 0; i < 0x59; i++) {
            if (!has_tech(i, fb)) continue;
            s[0] = 0;
            say_tech(s, i, 0);
            if (!has_tech(i, a)) strcat(s, text(I_T_LACKS));
            game_listbox_item(ri->list_a, s, i);
        }
    }
    en_list_attach(ri->list_a);
    en_list_show(ri->list_a);
    game_scroll_look_default();
    buffer_set_clip(b, b->full);

    // The fourth area: the heading.
    const struct ui_rect *r = &ri->panel[3];
    buffer_set_clip(b, (const int32_t *)r);
    int off = ri->big ? 0x4c : 0;
    ri->x = r->left + off;
    ri->y = r->top;
    ri->w = r->right - off - r->left;
    ri->h = r->bottom - r->top;
    s[0] = 0;
    buffer_set_font(b, ri->font[4], ri->font[5], ri->font[6], NULL);
    buffer_set_text_color(b, 0xe1, -1, 1, 1);
    strcat(s, game_faction_defs[a].adjective);
    (*game_char_upper)(s);
    strcat(s, text(S_SPACE));
    strcat(s, game_label(I_L_TITLE_IF));
    if (ri->big) {
        strcat(s, text(S_DASH));
        strcat(s, text(S_SPACE));
        strcat(s, game_label(L_YEAR));
        strcat(s, text(S_SPACE));
        say_year(s);
    }
    buffer_write_cent_l_5(b, s, ri->x, ri->y + 10, ri->w, (int)strlen(s));
    buffer_set_clip(b, b->full);

    // The second area: the bases.
    r = &ri->panel[1];
    buffer_set_clip(b, (const int32_t *)r);
    ri->x = r->left + 6;
    ri->y = r->top + 6;
    ri->w = r->right - r->left - 0xc;
    ri->h = r->bottom - r->top - 0xc;
    ri->box = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + ri->line_h + 6};
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
    s[0] = 0;
    strcat(s, text(I_T_BASES));
    strcat(s, game_label(I_L_BASES));
    strcat(s, text(I_T_BASES_END));
    buffer_write_cent_l_5(b, s, ri->x, ri->y + 4, ri->w, (int)strlen(s));
    top = ri->box.bottom + 2;
    ri->box = (struct ui_rect){ri->x, top, ri->x + ri->w, ri->y + ri->h};
    buffer_box_sprite(b, (const int32_t *)&ri->box, game_at(FRAME_C));
    ri->box.left += 3, ri->box.top += 3, ri->box.right -= 3, ri->box.bottom -= 3;
    game_scroll_look_basewin();

    en_list_open(ri, ri->list_b, &ri->box);
    char num[16];
    for (int i = 0; i < *game_base_count; i++) {
        const struct base *bs = &game_bases[i];
        if (bs->faction != fb) continue;
        if (!seen && fb != a && !(bs->visibility & (1 << a))) continue;
        s[0] = 0;
        say_base(s, i);
        strcat(s, text(I_T_BAR));
        unsigned size = seen ? (uint8_t)bs->pop_size : (uint8_t)bs->pop_seen[a];
        snprintf(num, sizeof num, "%u", size);
        strcat(s, num);
        game_listbox_item(ri->list_b, s, i);
    }
    en_list_attach(ri->list_b);
    en_list_show(ri->list_b);
    game_scroll_look_default();
    buffer_set_clip(b, b->full);
}

// ---- The base operations report's panel -----------------------------------------------------------------------

enum {
    BEST_BASES = 0xd0b,         // group_b's id for the panel's list of best bases (the other button shows the governor's)
    T_BEST_1 = 0x687354,        // the texts between each of the eight lines' label and its base (4 bytes apart)
    T_GOV_HEAD = 0x687374, T_GOV_HEAD_END = 0x687378, T_COLON_2 = 0x682e94,
    L_OPS = 0x2b3, L_RESERVES = 0x39, L_GOVERNOR = 0x3c3,
    LIST_DIALOG = 0xa60,        // the list's dialog part as listbox_attach takes it
    DLG_ROW_H = 0x48, DLG_ATTACH_A = 0x24, DLG_ATTACH_B = 0x28, DLG_ITEMS = 0xb4,
    RW_OPS_SORT = 0x87be80,     // ReportWin's ops_sort: the line selected in the list
    RW_BUTTON_B = 0x87e114,     // ReportWin's three buttons over the base operations report (0xb4c apart)
};

// What a base scores on line k of the best bases (the current base, worked out): the surplus of minerals, of
// nutrients, the economy, the labs, the psych, the population, the units on its square, and its facilities (5 for
// each secret project).
static int best_value(int k, int base) {
    const struct base *cb = *game_current_base;
    switch (k) {
    case 0: return cb->surplus[1];
    case 1: return cb->surplus[0];
    case 2: return cb->economy_total;
    case 3: return cb->labs_total;
    case 4: return cb->psych_total;
    case 5: return cb->pop_size;
    case 6: {
        int veh = game_veh_at(cb->x, cb->y), n = 0;
        if (veh >= 0) {
            while (game_vehs[veh].prev_in_stack >= 0) veh = game_vehs[veh].prev_in_stack;
            for (; veh >= 0; veh = game_vehs[veh].next_in_stack) n++;
        }
        return n;
    }
    default: {
        int n = 0;
        for (int j = 0; j < 0x46; j++)
            if (cb->facilities_built[j / 8] & (1 << (j % 8))) n++;
        for (int j = 0; j < 64; j++)
            if (game_secret_projects[j] == base) n += 5;
        return n;
    }
    }
}

// The base operations report's panel. Unless the report before it was the base operations or the secret projects
// report, the world windows are shown and the two windows over the map told (slot 4). The first area: two boxes, and the
// two buttons that choose what it shows. With the best bases chosen, a list (made again over the area) of the faction's
// best base by each of eight measures (the first base to score highest; each base is made the current base and worked
// out), with the report's sort selected and in the base screen's scroll bar look; with the governor's chosen, its seven
// buttons. The fourth area's heading and the faction's energy reserves; the second area framed, with the governor's
// heading. The main interface's date line emptied.
// Quirks kept: only the first two lines' labels are put in capitals; a base scoring 0 or less is still taken when no
// base is yet (the first of the faction's bases when all do).
static void UI_THIS reportif_draw_ops(struct game_reportif *ri) {
    if (ri->history[1] != REPORT_OPS && ri->history[1] != REPORT_PROJECTS) {
        game_worldwin_show_all(game_world_win);
        for (uint32_t w = WIN_C; w <= WIN_D; w += 0xb4c) UI_VCALL(void(UI_THIS *)(void *, int), game_at(w), 4, 0);
    }
    struct game_buffer *b = game_at(MAIN_BUF);
    const struct ui_rect *p = &ri->panel[0];
    buffer_set_clip(b, (const int32_t *)p);
    ri->x = p->left + 9;
    ri->y = p->top + 0x28;
    ri->w = p->right - p->left - 0x12;
    ri->h = p->bottom - p->top - 0x2e;
    struct ui_rect *bx = &ri->box;
    *bx = (struct ui_rect){p->left + 6, p->top + 6, p->left + 6 + (p->right - p->left - 0xc), p->top + 6 + 0x1a};
    buffer_box_sprite(b, (const int32_t *)bx, game_at(FRAME_B));
    bx->top = bx->bottom;
    bx->bottom = ri->panel[0].bottom - 6;
    buffer_box_sprite(b, (const int32_t *)bx, game_at(FRAME_B));
    UI_VCALL(void(UI_THIS *)(void *, int), &ri->button_c[0], 4, 0);
    UI_VCALL(void(UI_THIS *)(void *, int), &ri->button_c[1], 4, 0);

    if (ri->group_b.sel == BEST_BASES) {
        game_scroll_look_basewin();
        *bx = (struct ui_rect){ri->x, ri->y, ri->x + ri->w, ri->y + ri->h};
        uint8_t *list = ri->list_a;
        listbox_close(list);
        struct game_dialog *dlg = (struct game_dialog *)list_part(list, 2);
        dialog_init_3(dlg, (const int32_t *)bx, 0);
        DLG_F(dlg, DLG_ROW_H) = ri->line_h + 3;
        dialog_set_font((struct game_dialog *)list_part(list, 2), ri->font[1], (int)(intptr_t)ri->font[1], (int)(intptr_t)ri->font[1]);
        dialog_set_text_color((struct game_dialog *)list_part(list, 2), 0x99, -1, 1, 1);
        dialog_set_text_color2((struct game_dialog *)list_part(list, 2), 0x99, -1, 1, 1);
        dialog_set_text_color3((struct game_dialog *)list_part(list, 2), 0x99, -1, 1, 1);
        ((struct game_listbox *)list)->f10 = 0xf2;
        for (int k = 0; k < 8; k++) {
            game_str_buffer[0] = 0;
            strcat(game_str_buffer, game_label(reportwin_ops_labels[k]));
            if (k < 2) (*game_char_upper)(game_str_buffer);
            strcat(game_str_buffer, text(T_COLON_2));
            int best = -1, most = 0;
            for (int i = 0; i < *game_base_count; i++) {
                if (game_bases[i].faction != ri->report_a) continue;
                set_base(i);
                base_compute(0);
                int v = best_value(k, i);
                if (v > most || best == -1) most = v, best = i;
            }
            strcat(game_str_buffer, text(T_BEST_1 + 4 * k));
            say_base(game_str_buffer, best);
            game_listbox_item(list, game_str_buffer, k + 1);
        }
        struct game_listbox *l = (struct game_listbox *)list;
        l->f2c = 0;
        l->f14 = -1;
        DLG_F(list_part(list, 2), DLG_ITEMS) = 0;
        uint8_t *d = list_part(list, 2);
        game_listbox_attach(list + LIST_DIALOG, game_at(MAIN_IFACE), DLG_F(d, DLG_ATTACH_A), DLG_F(d, DLG_ATTACH_B), 0x80020);
        listbox_set_selected_id(l, word(RW_OPS_SORT));
        UI_VCALL(void(UI_THIS *)(void *, int), list_part(list, 1), 4, 0);
        game_scroll_look_default();
        buffer_set_clip(b, b->full);
    } else {
        listbox_close(ri->list_a);
        for (int i = 2; i < 9; i++) UI_VCALL(void(UI_THIS *)(void *, int), &ri->button_c[i], 4, 0);
    }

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
    strcat(game_str_buffer, game_label(L_OPS));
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
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, game_label(L_RESERVES));
    strcat(game_str_buffer, text(T_COLON_2));
    char num[16];
    snprintf(num, sizeof num, "%d", game_factions[ri->report_a].energy_credits);
    strcat(game_str_buffer, num);
    buffer_write_cent_l_5(b, game_str_buffer, ri->x, ri->y, ri->w, (int)strlen(game_str_buffer));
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
    bx->left += 3, bx->top += 3, bx->right -= 3, bx->bottom -= 3;
    buffer_box_sprite(b, (const int32_t *)bx, game_at(FRAME_C));
    heading(ri, b, 4, T_GOV_HEAD, L_GOVERNOR, T_GOV_HEAD_END);
    buffer_set_clip(b, b->full);
    game_str_buffer[0] = 0;
    game_main_interface_set_date(game_at(MAIN_IFACE), (int)(intptr_t)game_str_buffer);
}

// The base operations panel closed (by report, before another panel is drawn): the list closed, the nine buttons hidden
// (slot 8), ReportWin's three buttons over the report hidden (each told it is no longer pressed unless it holds), and
// unless the report now shown is the base operations or the secret projects report, the world windows hidden and the two
// windows over the map told (slot 8).
static void UI_THIS reportif_close_ops(struct game_reportif *ri) {
    listbox_close(ri->list_a);
    for (int i = 0; i < 9; i++) UI_VCALL(void(UI_THIS *)(void *), &ri->button_c[i], 8);
    for (int i = 0; i < 3; i++) {
        uint8_t *btn = (uint8_t *)game_at(RW_BUTTON_B) + 0xb4c * i;
        if (!*(int32_t *)(btn + 0xaa8)) *(int32_t *)(btn + 0xa9c) = 0;
        game_win_hide(btn);
    }
    if (ri->report != REPORT_OPS && ri->report != REPORT_PROJECTS) {
        game_worldwin_hide_all(game_world_win);
        for (uint32_t w = WIN_C; w <= WIN_D; w += 0xb4c) UI_VCALL(void(UI_THIS *)(void *), game_at(w), 8);
    }
}

// ---- report ------------------------------------------------------------------------------------------------

enum {
    RIF_HOVER = 0x87be24,          // ReportWin's hover (-1 when no box is under the mouse); report tests it for "not -1" and puts -1 back
    RIF_TECH_SEL = 0x885f30,       // the labs report's selected tech (LABS_IF_SELECTED)
    RIF_RW_LIST = 0x87be84,        // a ListBox of ReportWin's (the energy report's), closed with the energy panel
    RIF_GAME_FLAGS = 0x9a64c0,     // byte: bit 0x80 (the player has met everyone?, see reportwin.c LABS_FLAGS)
    RIF_GAME_STATE = 0x9a649c,     // word: bit 0x200 ("blind": the labs report's hidden-research note)
    RIF_SCROLL = 0x882584,         // the scroll bar report shows and hides
    RIF_SCROLL_SHOWN = 0x882570,   // 1 while it is shown (ReportWin::scroll_shown)
    RIF_SCROLL_WANTED = 0x8846e4,  // set by a panel's draw when it wants the scroll bar (ReportWin::scroll_wanted)
    RIF_TAB_BASE = 0x3cec,         // report h's tab: ri + RIF_TAB_BASE + 0xb4c * h (that is button_a[h - 2]; report 1 lands on tab[6], 0 is never used)
    RIF_BTN_SIZE = 0xb4c,
    VT_REDRAW_RIF = 0xf8,
    VT_HIDE_RIF = 0x8,
    RIF_HISTORY = 19,
};

static struct game_flat_button *rif_tab(struct game_reportif *ri, int report) {
    return (struct game_flat_button *)((uint8_t *)ri + RIF_TAB_BASE + RIF_BTN_SIZE * report);
}

// The closing of the panel shown last (the old history[0], 0 to 8 else nothing), as the original has it inline:
//  0 intel: the two lists closed; 2 labs: list_a closed, button_b[0] and [1] told slot 8; 3 energy: ReportWin's list
//  0x87be84, list_a and list_b closed; 4 and 6: close_ops, close_sat; 5 projects: unless the report still in `report` (the
//  one being left) is the base operations or projects, the world windows hidden and the two windows over the map told slot 8;
//  7 military: button_f[0], [2] and [1] told slot 8 (in that order); 1 and 8 nothing.
static void rif_close_old(struct game_reportif *ri, uint32_t old) {
    switch (old) {
    case REPORT_LABS:
        listbox_close(ri->list_a);
        UI_VCALL(void(UI_THIS *)(void *), &ri->button_b[0], VT_HIDE_RIF);
        UI_VCALL(void(UI_THIS *)(void *), &ri->button_b[1], VT_HIDE_RIF);
        break;
    case REPORT_ENERGY:
        listbox_close(game_at(RIF_RW_LIST));
        /* fall through */
    case REPORT_INTEL:
        listbox_close(ri->list_a);
        listbox_close(ri->list_b);
        break;
    case REPORT_OPS: reportif_close_ops(ri); break;
    case REPORT_PROJECTS:
        if (ri->report != REPORT_OPS && ri->report != REPORT_PROJECTS) {
            game_worldwin_hide_all(game_world_win);
            for (uint32_t w = WIN_C; w <= WIN_D; w += 0xb4c) UI_VCALL(void(UI_THIS *)(void *), game_at(w), VT_HIDE_RIF);
        }
        break;
    case REPORT_SAT: reportif_close_sat(ri); break;
    case REPORT_SECURITY:
        UI_VCALL(void(UI_THIS *)(void *), &ri->button_f[0], VT_HIDE_RIF);
        UI_VCALL(void(UI_THIS *)(void *), &ri->button_f[2], VT_HIDE_RIF);
        UI_VCALL(void(UI_THIS *)(void *), &ri->button_f[1], VT_HIDE_RIF);
        break;
    default: break;  // REPORT_NONE, REPORT_SCORE, and anything above 8 (the original's switch is unsigned)
    }
}

static void rif_set_tab(struct game_reportif *ri, int report, int look) {
    struct game_flat_button *t = rif_tab(ri, report);
    *(int32_t *)((uint8_t *)t + 0xab8) = look;  // the button's look (its picture word: -1 plain, 2 the chosen tab)
    UI_VCALL(void(UI_THIS *)(void *), t, VT_REDRAW_RIF);
}

// Which report to show: `report` is the report's number (REPORT_*), `a` the faction whose it is (it goes to report_a;
// the original's name for the argument at 0xc) and `b` the third argument (report_b). The only way a report is opened.
//
// First the panel shown last (history[0]) is closed (rif_close_old). Then the tab of the old report (history[0] > 0) is
// given the look -1 and redrawn (slot 0xf8), and the new one's (report > 0) the look 2 and redrawn: the tab of report h is
// the button at 0x3cec + 0xb4c * h, so report 1 reaches the one before the first tab, which is the last of `tab` (a quirk;
// report 1 is not asked for in practice). Then report, report_a and report_b are stored.
//
// Then, unless the old report was the labs report (2) or ReportWin's hover is -1: when the game is in the "blind" state
// (flag byte bit 0x80 clear and state word bit 0x200 set) and the selected tech 0x885f30 is 0 to 0x59 the faction (report_a)
// has it, it stays; otherwise the first tech 0 to 0x58 the faction has is selected; and in the not blind state it takes the
// faction's tech_research_id (read without a range check on report_a). A selection outside 0 to 0x59 is put to 0. The hover
// is then put to -1.
//
// With report_a <= 0 nothing more happens (not even the draw). Otherwise history is shifted one place along (19 entries,
// the last one dropped) and history[0] = report. For the base operations, projects and military reports (4, 5, 7)
// ReportWin's `changed` (0x8846e8) is set when the report differs from the one before (history[1]) and whenever the
// word at 0x1e23c was set (which is then cleared); for the others the scroll bar is hidden if it was shown (scroll_shown) and
// `changed`, scroll_wanted and scroll_shown are put to 0. Then reset (the panel's frame), the report's own panel draw
// (draw_panel: none for report 1 or > 8), the main interface's soft update, ReportWin's redraw, and when a draw wanted the
// scroll bar (scroll_wanted) and f1e238 is 0 the scroll bar is shown, scroll_wanted cleared and scroll_shown set to 1.
//
// Callers: ReportWin's keys and clicks, the panel's buttons, reportif_on_iface_left_click, ReportIf::on_status (0x4a41d0).
static void UI_THIS reportif_report(struct game_reportif *ri, int report, int a, int b) {
    rif_close_old(ri, (uint32_t)ri->history[0]);
    if (ri->history[0] > 0) rif_set_tab(ri, ri->history[0], -1);
    if (report > 0) rif_set_tab(ri, report, 2);
    ri->report_b = b;
    ri->report_a = a;
    uint32_t old = (uint32_t)ri->history[0];
    ri->report = report;
    if (old != REPORT_LABS && word(RIF_HOVER) != -1) {
        int sel;
        int plain = (*(uint8_t *)game_at(RIF_GAME_FLAGS) & 0x80) || !(word(RIF_GAME_STATE) & 0x200);
        if (plain) {
            sel = game_factions[a].tech_research_id;
            *(int32_t *)game_at(RIF_TECH_SEL) = sel;
        } else {
            sel = word(RIF_TECH_SEL);
            if (sel < 0 || sel > 0x59 || !has_tech(sel, a)) {
                for (int t = 0; t < 0x59; t++)
                    if (has_tech(t, a)) {
                        *(int32_t *)game_at(RIF_TECH_SEL) = t;
                        break;
                    }
            }
        }
        sel = word(RIF_TECH_SEL);
        if (sel < 0 || sel > 0x59) *(int32_t *)game_at(RIF_TECH_SEL) = 0;
        *(int32_t *)game_at(RIF_HOVER) = -1;
    }
    if (a <= 0) return;
    for (int i = RIF_HISTORY - 1; i > 0; i--) ri->history[i] = ri->history[i - 1];
    ri->history[0] = ri->report;
    if (ri->report == REPORT_OPS || ri->report == REPORT_PROJECTS || ri->report == REPORT_SECURITY) {
        if (ri->report != ri->history[1]) *(int32_t *)game_at(REPORT_CHANGED) = 1;
        if (ri->f1e23c) {
            *(int32_t *)game_at(REPORT_CHANGED) = 1;
            ri->f1e23c = 0;
        }
    } else if (word(RIF_SCROLL_SHOWN)) {
        game_scroll_hide(game_at(REPORTWIN), game_at(RIF_SCROLL));
        *(int32_t *)game_at(REPORT_CHANGED) = 0;
        *(int32_t *)game_at(RIF_SCROLL_WANTED) = 0;
        *(int32_t *)game_at(RIF_SCROLL_SHOWN) = 0;
    }
    reportif_reset(ri);
    draw_panel(ri, (unsigned)ri->report);
    graphic_win_soft_update_2(game_at(MAIN_IFACE));
    game_graphic_win_redraw(game_at(REPORTWIN));
    if (word(RIF_SCROLL_WANTED) && !ri->f1e238) {
        game_scroll_show(game_at(REPORTWIN), game_at(RIF_SCROLL));
        *(int32_t *)game_at(RIF_SCROLL_WANTED) = 0;
        *(int32_t *)game_at(RIF_SCROLL_SHOWN) = 1;
    }
}

// ---- on_status (0x4a41d0): NOT a status function -------------------------------------------------------------
//
// The old name for vtable slot 0 is wrong: this is the sub interface's enter / leave handler, called with 1 when ReportIf
// takes the screen and with 0 when it lets go. Rebuilt here as reportif_enter. One argument (`open`), thiscall, `ret 4`.
//
// open != 0: if the re-entry flag at 0x8a6240 is set, it is cleared and nothing else happens (the call that comes back
// from the modal loop). Otherwise the whole panel is built:
//  * f1e238 = f1e234 = 1, scroll_shown = 0, ReportWin filled with colour 9, f1e23c = 1, report_a = the player's faction
//    (0x939284), history[0..18] = -1, the word before history (0x1e1d8) = 1, ReportWin's hover = -1.
//  * the selected tech 0x885f30: the player's tech_research_id (put to 0 when outside 0 to 0x59) unless "blind" (flag
//    byte 0x9a64c0 bit 0x80 clear and state word 0x9a649c bit 0x200 set), then 0.
//  * the seven report tabs (button_a[i], id i+2, no name: its text goes to the bubble, label 0x2b1+i; at strip_x[i],
//    strip_y, the size of icon[0]; pictures icon[3i..3i+2]), each drawn twice and left showing.
//  * ReportWin's two top buttons (0x87d524 id 1, label 0x21b, and 0x87c9d8 id 9, label 0x299: the two halves of the strip
//    under ReportWin's frame), each drawn through the window's redraw.
//  * the labs panel: group_a with button_b[0] (id 0x92, label 0x175) and [1] (0x93, 0x176) in halves of the area 9 inside
//    panel[0], 0x14 tall, hidden; group_b with button_c[0] (0xd0a, 0x1ee) and [1] (0xd0b, 0x2aa) the same; ReportWin's
//    group 0x87e080 of three thirds (0x87e114 id 0x8b3 label 0x2e8, 0x87ec60 id 0x8b4 label 0x2e9, 0x87f7ac id 0x8b5 label
//    0x3f; the one named by f1e240, else 0x8b3, is set); the group 0x8802f8 of two (0x88038c id 0xd3c label 0x32c, 0x880ed8 id
//    0xd3d label 0x32d, 0xd3c set) and the button 0x881a24 (id 0xd3e label 0x32e, with its three frames set); then
//    button_c[2..8] (ids 0xcef to 0xcf5) down panel[0] and button_f[0], [2], [1] (ids 0xcf6, 0xcf8, 0xcf7: labels 0x2ea,
//    0x3bb, 0x2db in capitals) down panel[1], all hidden.
//  * group_c (user 0x6a) with a button_d[f-1] (id f, named by the faction's noun, with its gender and plural words in
//    0x9bbfec / 0x9bbff0) for each faction f other than the player's that has the tech at 0x9a57ac, or a satellite or a
//    base with facility 0x29, or the tech at 0x9a532c; hidden and added to the group, 0x16 apart.
//  * ReportWin's word 0x87be28 = 1; for each faction f a "known" flag (a commlink to the player, game_spying(f), f the player,
//    or flag byte bit 0x80); the faction tabs tab[f-1] (id f + 0x270f, no name; bubble "leader title, name, label 0xb4, noun"
//    with the gender words set) for those known, drawn twice.
//  * tab[player-1]'s look = 2 and redrawn; the scroll bar (0x882584, rectangle 0,0,0x20,0x12c at 0x8846d0) made over
//    ReportWin and hidden; f1e234 = 0; report called with the report number (0x885f40), report_a and report_b (0x8a4160
//    and 0x8a4164); ReportWin slid in and shown (3); f1e238 = 0; the scroll bar shown if a draw wanted it. Then, unless
//    ReportWin is already the screen's active window (0x9b7ae0), the flag 0x8a6240 = 1 and ReportWin's slot 0xe4 (set
//    modal, 0, 0x5398e0, main interface) is run.
// open == 0: flag 0x8a6240 = 0; ReportWin's timer (0x8846ec) stopped; the scroll bar hidden if shown; ReportWin slid out
//    and hidden, its two top buttons closed, slot 0x168 on button_a[0..6] and tab[0..6]; the panel of the current report
//    closed by `report` (as rif_close_old, but nothing is skipped for the projects); then the world windows hidden and the
//    two windows over the map told slot 8, always.
// Callers: the main interface (the sub interface stack's enter and leave).
//
// Quirks: a faction below the player's takes tab_x[k], one above it tab_x[k-1]; the player's own tab is 0x46 square at
// panel[3] + 15 on a wide screen. button_d[f-1] is used with the loop's index, so a skipped faction leaves its button
// unmade.

enum {
    RIF_PLAYER = 0x939284,
    RIF_MAIN = 0x7ae820,
    RIF_FONT_BUTTON = 0x6e84b4,
    RIF_STR_FLAG = 0x8a6240,
    RIF_ACTIVE_WIN = 0x9b7ae0,
    RIF_RW_TIMER = 0x8846ec,
    RIF_RW_FRAME = 0x87bdec,  // ReportWin's frame: left, top (+4), right (+8), bottom (+12)
    RIF_RW_BOX = 0x87e070,    // four words (left, top, right, bottom) the first buttons' box is put together in
    RIF_RW_GROUP = 0x87e080, RIF_RW_B0 = 0x87e114, RIF_RW_B1 = 0x87ec60, RIF_RW_B2 = 0x87f7ac,
    RIF_RW_GROUP2 = 0x8802f8, RIF_RW_C0 = 0x88038c, RIF_RW_C1 = 0x880ed8, RIF_RW_C2 = 0x881a24,
    RIF_RW_TOP_A = 0x87d524, RIF_RW_TOP_B = 0x87c9d8,
    RIF_SCROLL_RECT = 0x8846d0,
    RIF_TECH_A = 0x9a57ac, RIF_TECH_B = 0x9a532c,
    RIF_SPACE = 0x682820,
    RIF_GENDER = 0x9bbfec, RIF_PLURAL = 0x9bbff0,
    RIF_REPORT_B = 0x8a4164,
    RIF_FRAMES = 0x78dc80,  // three box frames: 0x78dc80, 0x78dc58 (0x28 below), 0x78dc30 (0x50 below)
};

static void rif_text_label(int label) {
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, game_label(label));
}
static void rif_cat_label(int label) { strcat(game_str_buffer, game_label(label)); }
static void rif_box_set(struct game_reportif *ri, int l, int t, int r, int b) { ri->box = (struct ui_rect){l, t, r, b}; }

// A flat button made over the box in ri->box, its text font set and drawn once (slot 0xf8).
static void rif_make(struct game_reportif *ri, void *btn, const char *name, int id, void *parent) {
    game_base_button_init(btn, name, id, ri->box.left, ri->box.top, ri->box.right - ri->box.left, ri->box.bottom - ri->box.top, parent, 0);
    buffer_set_font(&((struct game_flat_button *)btn)->base.buf, game_at(RIF_FONT_BUTTON), NULL, NULL, NULL);
    UI_VCALL(void(UI_THIS *)(void *), btn, VT_REDRAW_RIF);
}
static void rif_hide(void *btn) { UI_VCALL(void(UI_THIS *)(void *), btn, VT_HIDE_RIF); }
// Not pressed unless it is in a group.
static void rif_unpress(void *btn) {
    struct game_flat_button *b = btn;
    if (!b->base.group) b->base.pressed = 0;
}
// A column of buttons goes down an area of the panel: x and y from the area (9 in, dy down), w its width less 0x12.
static void rif_column_origin(struct game_reportif *ri, const struct ui_rect *p, int dy) {
    ri->x = p->left + 9;
    ri->y = p->top + dy;
    ri->w = p->right - p->left - 0x12;
}
static void rif_row_box(struct game_reportif *ri) { rif_box_set(ri, ri->x, ri->y, ri->x + ri->w, ri->y + 0x14); }

static void UI_THIS reportif_enter(struct game_reportif *ri, int open) {
    void *main_iface = game_at(RIF_MAIN);
    void *rw = game_at(REPORTWIN);
    if (!open) {
        *(int32_t *)game_at(RIF_STR_FLAG) = 0;
        time_stop(game_at(RIF_RW_TIMER));
        if (word(RIF_SCROLL_SHOWN)) {
            game_scroll_hide(rw, game_at(RIF_SCROLL));
            *(int32_t *)game_at(RIF_SCROLL_SHOWN) = 0;
        }
        game_slide_hide(rw, 0);
        game_win_hide(rw);
        flat_button_close(game_at(RIF_RW_TOP_A));
        flat_button_close(game_at(RIF_RW_TOP_B));
        for (int i = 0; i < 7; i++) UI_VCALL(void(UI_THIS *)(void *), &ri->button_a[i], 0x168);
        for (int i = 0; i < 7; i++) UI_VCALL(void(UI_THIS *)(void *), &ri->tab[i], 0x168);
        switch ((uint32_t)ri->report) {
        case REPORT_INTEL:
            listbox_close(ri->list_a);
            listbox_close(ri->list_b);
            break;
        case REPORT_LABS:
            listbox_close(ri->list_a);
            rif_hide(&ri->button_b[0]);
            rif_hide(&ri->button_b[1]);
            break;
        case REPORT_ENERGY:
            listbox_close(game_at(RIF_RW_LIST));
            listbox_close(ri->list_a);
            listbox_close(ri->list_b);
            break;
        case REPORT_OPS: reportif_close_ops(ri); break;
        case REPORT_SAT: reportif_close_sat(ri); break;
        case REPORT_SECURITY:
            rif_hide(&ri->button_f[0]);
            rif_hide(&ri->button_f[2]);
            rif_hide(&ri->button_f[1]);
            break;
        default: break;
        }
        game_worldwin_hide_all(game_world_win);
        for (uint32_t w = WIN_C; w <= WIN_D; w += 0xb4c) rif_hide(game_at(w));
        return;
    }
    if (word(RIF_STR_FLAG)) {
        *(int32_t *)game_at(RIF_STR_FLAG) = 0;
        return;
    }
    ri->f1e238 = 1;
    ri->f1e234[0] = 1;
    *(int32_t *)game_at(RIF_SCROLL_SHOWN) = 0;
    graphic_win_fill(rw, 9);
    ri->f1e23c = 1;
    ri->report_a = word(RIF_PLAYER);
    for (int i = 0; i < 19; i++) ri->history[i] = -1;
    *(int32_t *)game_at(RIF_HOVER) = -1;
    *(int32_t *)((uint8_t *)ri + 0x1e1d8) = 1;
    if ((*(uint8_t *)game_at(RIF_GAME_FLAGS) & 0x80) || !(word(RIF_GAME_STATE) & 0x200)) {
        int sel = game_factions[ri->report_a].tech_research_id;
        *(int32_t *)game_at(RIF_TECH_SEL) = sel;
        if (sel < 0 || sel > 0x59) *(int32_t *)game_at(RIF_TECH_SEL) = 0;
    } else {
        *(int32_t *)game_at(RIF_TECH_SEL) = 0;
    }

    // The seven tabs of the reports along the strip.
    for (int i = 0; i < 7; i++) {
        struct game_flat_button *t = &ri->button_a[i];
        rif_text_label(0x2b1 + i);
        game_base_button_init(t, NULL, i + 2, ri->strip_x[i], ri->strip_y, ri->icon[0].full_w, ri->icon[0].full_h, main_iface, 0);
        t->pic[0] = &ri->icon[3 * i];
        t->pic[1] = &ri->icon[3 * i + 1];
        t->pic[2] = &ri->icon[3 * i + 2];
        game_button_set_bubble_text(t, game_str_buffer);
        buffer_set_font(&t->base.buf, game_at(RIF_FONT_BUTTON), NULL, NULL, NULL);
        UI_VCALL(void(UI_THIS *)(void *), t, VT_REDRAW_RIF);
        UI_VCALL(void(UI_THIS *)(void *), t, VT_REDRAW_RIF);
    }

    // ReportWin's two buttons under its frame: halves of a strip from frame.left + 0x4b to frame.right - 0x4b.
    int32_t fl = word(RIF_RW_FRAME), ft = word(RIF_RW_FRAME + 4), fr = word(RIF_RW_FRAME + 8), fb = word(RIF_RW_FRAME + 12);
    int32_t *bx = game_at(RIF_RW_BOX);
    bx[1] = fb + 7;
    bx[3] = bx[1] + 0x14;
    bx[0] = fl + 0x4b;
    bx[2] = fr - 0x4b;
    int32_t mid = (fr + fl) / 2;  // cdq / sub / sar: halved toward zero
    rif_text_label(0x21b);
    rif_box_set(ri, bx[0], bx[1], mid - 1, bx[1] + 0x14);
    rif_make(ri, game_at(RIF_RW_TOP_A), game_str_buffer, 1, rw);
    game_graphic_win_redraw(game_at(RIF_RW_TOP_A));
    rif_text_label(0x299);
    rif_box_set(ri, mid + 1, bx[1], 2 * mid - bx[0], bx[1] + 0x14);
    rif_make(ri, game_at(RIF_RW_TOP_B), game_str_buffer, 9, rw);
    game_graphic_win_redraw(game_at(RIF_RW_TOP_B));

    // The labs panel's two buttons, in halves of the first area; then the second pair (group_b).
    for (int pair = 0; pair < 2; pair++) {
        struct game_button_group *g = pair ? &ri->group_b : &ri->group_a;
        struct game_flat_button *b0 = pair ? &ri->button_c[0] : &ri->button_b[0];
        struct game_flat_button *b1 = pair ? &ri->button_c[1] : &ri->button_b[1];
        rif_column_origin(ri, &ri->panel[0], 9);
        button_group_init(g, pair ? 4 : 2, 0);
        rif_text_label(pair ? 0x1ee : 0x175);
        int half = ri->w / 2;
        rif_box_set(ri, ri->x, ri->y, ri->x + (half - 1), ri->y + 0x14);
        rif_make(ri, b0, game_str_buffer, pair ? 0xd0a : 0x92, main_iface);
        rif_hide(b0);
        rif_text_label(pair ? 0x2aa : 0x176);
        rif_box_set(ri, ri->x + half + 1, ri->y, ri->x + half + 1 + half, ri->y + 0x14);
        rif_make(ri, b1, game_str_buffer, pair ? 0xd0b : 0x93, main_iface);
        rif_hide(b1);
        button_group_add(g, &b0->base);
        button_group_add(g, &b1->base);
        button_group_set(g, pair ? 0xd0a : 0x92, 1);
    }

    // ReportWin's group of three (thirds of a row under the frame's top).
    struct game_button_group *g1 = game_at(RIF_RW_GROUP), *g2 = game_at(RIF_RW_GROUP2);
    ri->x = fl + 3;
    ri->y = ri->line_h + ft + 0xb;
    ri->w = fr - fl - 6;
    button_group_init(g1, 4, 0);
    int third = ri->w / 3;
    rif_text_label(0x2e8);
    rif_box_set(ri, ri->x, ri->y, ri->x + third - 2, ri->y + 0x14);
    rif_make(ri, game_at(RIF_RW_B0), game_str_buffer, 0x8b3, rw);
    rif_unpress(game_at(RIF_RW_B0));
    game_win_hide(game_at(RIF_RW_B0));
    rif_text_label(0x2e9);
    rif_box_set(ri, ri->x + third, ri->y, ri->x + 2 * third, ri->y + 0x14);
    rif_make(ri, game_at(RIF_RW_B1), game_str_buffer, 0x8b4, rw);
    rif_unpress(game_at(RIF_RW_B1));
    game_win_hide(game_at(RIF_RW_B1));
    rif_text_label(0x3f);
    rif_box_set(ri, ri->x + 2 * third + 2, ri->y, ri->x + ri->w, ri->y + 0x14);
    rif_make(ri, game_at(RIF_RW_B2), game_str_buffer, 0x8b5, rw);
    rif_unpress(game_at(RIF_RW_B2));
    game_win_hide(game_at(RIF_RW_B2));
    button_group_add(g1, game_at(RIF_RW_B0));
    button_group_add(g1, game_at(RIF_RW_B1));
    button_group_add(g1, game_at(RIF_RW_B2));
    button_group_set(g1, ri->f1e240 ? ri->f1e240 : 0x8b3, 1);

    // The group of two (halves of the same row) and the single button at the frame's foot.
    ri->x = fl + 3;
    ri->y = ri->line_h + ft + 0xb;
    ri->w = fr - fl - 6;
    button_group_init(g2, 6, 0);
    int half = ri->w / 2;
    rif_text_label(0x32c);
    rif_box_set(ri, ri->x, ri->y, ri->x + half - 1, ri->y + 0x14);
    rif_make(ri, game_at(RIF_RW_C0), game_str_buffer, 0xd3c, rw);
    rif_unpress(game_at(RIF_RW_C0));
    game_win_hide(game_at(RIF_RW_C0));
    rif_text_label(0x32d);
    rif_box_set(ri, ri->x + half + 1, ri->y, ri->x + ri->w, ri->y + 0x14);
    rif_make(ri, game_at(RIF_RW_C1), game_str_buffer, 0xd3d, rw);
    rif_unpress(game_at(RIF_RW_C1));
    game_win_hide(game_at(RIF_RW_C1));
    button_group_add(g2, game_at(RIF_RW_C0));
    button_group_add(g2, game_at(RIF_RW_C1));
    button_group_set(g2, 0xd3c, 1);
    rif_text_label(0x32e);
    rif_box_set(ri, bx[0], fb - 0x1a, bx[2], fb - 6);
    rif_make(ri, game_at(RIF_RW_C2), game_str_buffer, 0xd3e, rw);
    {
        struct game_flat_button *c2 = game_at(RIF_RW_C2);
        c2->frame[0] = game_at(RIF_FRAMES);
        c2->frame[1] = game_at(RIF_FRAMES - 0x28);
        c2->frame[2] = game_at(RIF_FRAMES - 0x50);
        rif_unpress(c2);
        game_win_hide(c2);
    }

    // button_c[2..8] down the first area, 0x16 apart (c[3..6] are "label 0x2eb, space, label").
    static const struct { uint8_t two; int16_t id, label, label2; } crow[7] = {
        {0, 0xcef, 0x2ea, 0}, {1, 0xcf0, 0x2eb, 0x209}, {1, 0xcf1, 0x2eb, 0x20a}, {1, 0xcf2, 0x2eb, 0x20b},
        {1, 0xcf3, 0x2eb, 0x20c}, {0, 0xcf4, 0x2ec, 0}, {0, 0xcf5, 0x2ed, 0},
    };
    rif_column_origin(ri, &ri->panel[0], 0x23);
    for (int i = 0; i < 7; i++) {
        if (i > 0) ri->y += 0x16;
        rif_text_label(crow[i].label);
        if (crow[i].two) {
            strcat(game_str_buffer, text(RIF_SPACE));
            rif_cat_label(crow[i].label2);
        }
        rif_row_box(ri);
        rif_make(ri, &ri->button_c[2 + i], game_str_buffer, crow[i].id, main_iface);
        rif_hide(&ri->button_c[2 + i]);
    }
    // button_f[0], [2], [1] down the second area.
    rif_column_origin(ri, &ri->panel[1], 0x20);
    rif_text_label(0x2ea);
    rif_row_box(ri);
    rif_make(ri, &ri->button_f[0], game_str_buffer, 0xcf6, main_iface);
    rif_hide(&ri->button_f[0]);
    ri->y += 0x16;
    rif_text_label(0x3bb);
    rif_row_box(ri);
    rif_make(ri, &ri->button_f[2], game_str_buffer, 0xcf8, main_iface);
    rif_hide(&ri->button_f[2]);
    ri->y += 0x16;
    rif_text_label(0x2db);
    (*game_char_upper)(game_str_buffer);
    rif_row_box(ri);
    rif_make(ri, &ri->button_f[1], game_str_buffer, 0xcf7, main_iface);
    rif_hide(&ri->button_f[1]);

    // The factions' buttons of the orbital report (group_c).
    rif_column_origin(ri, &ri->panel[0], 0x20);
    button_group_init(&ri->group_c, 0x6a, 0);
    for (int f = 1; f <= 7; f++) {
        struct game_flat_button *d = &ri->button_d[f - 1];
        if (f == word(RIF_PLAYER)) continue;
        int count = 0;
        for (int i = 0; i < *game_base_count; i++) {
            if (*(uint8_t *)game_at(0x97d044 + 0x134 * i) != (unsigned)f) continue;
            int off;
            uint32_t mask;
            bitmask(0x29, &off, &mask);
            if (*(uint8_t *)game_at(0x97d0cc + 0x134 * i + off) & (uint8_t)mask) count++;
        }
        const int32_t *sat = game_factions[f].satellites;
        if (!has_tech(word(RIF_TECH_A), f) && (sat[0] + sat[1] + sat[3] + count + sat[2]) == 0 && !has_tech(word(RIF_TECH_B), f))
            continue;
        game_str_buffer[0] = 0;
        *(int32_t *)game_at(RIF_GENDER) = game_faction_defs[f].noun_gender;
        *(int32_t *)game_at(RIF_PLURAL) = game_faction_defs[f].noun_plural;
        strcat(game_str_buffer, game_faction_defs[f].noun);
        rif_row_box(ri);
        rif_make(ri, d, game_str_buffer, f, main_iface);
        rif_hide(d);
        button_group_add(&ri->group_c, &d->base);
        ri->y += 0x16;
    }

    // Which factions the player knows, and the faction tabs of the strip for them.
    int known[7];
    *(int32_t *)game_at(0x87be28) = 1;
    for (int f = 1; f <= 7; f++) {
        int me = word(RIF_PLAYER);
        known[f - 1] = (game_factions[f].diplo_status[me] & 1) || game_spying(f) || f == me ||
                       (*(uint8_t *)game_at(RIF_GAME_FLAGS) & 0x80);
    }
    for (int f = 1; f <= 7; f++) {
        int k = f - 1;
        struct game_flat_button *t = &ri->tab[k];
        if (!known[k]) continue;
        const struct faction_def *def = &game_faction_defs[f];
        game_str_buffer[0] = 0;
        *(int32_t *)game_at(RIF_GENDER) = def->leader_female;
        *(int32_t *)game_at(RIF_PLURAL) = 0;
        strcat(game_str_buffer, def->leader_title);
        strcat(game_str_buffer, text(RIF_SPACE));
        *(int32_t *)game_at(RIF_PLURAL) = 0;
        *(int32_t *)game_at(RIF_GENDER) = def->leader_female;
        strcat(game_str_buffer, def->leader_name);
        strcat(game_str_buffer, text(RIF_SPACE));
        rif_cat_label(0xb4);
        strcat(game_str_buffer, text(RIF_SPACE));
        *(int32_t *)game_at(RIF_GENDER) = def->noun_gender;
        *(int32_t *)game_at(RIF_PLURAL) = def->noun_plural;
        strcat(game_str_buffer, def->noun);
        int me = word(RIF_PLAYER);
        int step = 0x25 + (ri->big ? 5 : 0);
        if (f < me) {
            rif_box_set(ri, ri->tab_x[k], ri->tab_bottom, ri->tab_x[k] + step, ri->tab_bottom + 0x1d);
        } else if (f > me) {
            rif_box_set(ri, ri->tab_x[k - 1], ri->tab_bottom, ri->tab_x[k - 1] + step, ri->tab_bottom + 0x1d);
        } else if (ri->big) {
            int l = ri->panel[3].left + 0xf, tp = ri->panel[3].top + 0xf;
            rif_box_set(ri, l, tp, l + 0x46, tp + 0x46);
        } else {
            int l = ri->panel[3].left + 9;
            rif_box_set(ri, l, ri->tab_bottom, l + 0x25, ri->tab_bottom + 0x1d);
        }
        game_base_button_init(t, NULL, f + 0x270f, ri->box.left, ri->box.top, ri->box.right - ri->box.left,
                              ri->box.bottom - ri->box.top, main_iface, 0);
        t->pic[0] = (struct game_sprite *)ri->faction_icon[k][0];
        t->pic[1] = (struct game_sprite *)ri->faction_icon[k][1];
        t->pic[2] = (struct game_sprite *)ri->faction_icon[k][2];
        game_button_set_bubble_text(t, game_str_buffer);
        buffer_set_font(&t->base.buf, game_at(RIF_FONT_BUTTON), NULL, NULL, NULL);
        UI_VCALL(void(UI_THIS *)(void *), t, VT_REDRAW_RIF);
        UI_VCALL(void(UI_THIS *)(void *), t, VT_REDRAW_RIF);
    }
    {
        struct game_flat_button *own = &ri->tab[word(RIF_PLAYER) - 1];
        *(int32_t *)((uint8_t *)own + 0xab8) = 2;  // the chosen look
        UI_VCALL(void(UI_THIS *)(void *), own, VT_REDRAW_RIF);
    }

    // The scroll bar, then the report itself.
    int32_t *sr = game_at(RIF_SCROLL_RECT);
    sr[0] = 0, sr[1] = 0, sr[2] = 0x20, sr[3] = 0x12c;
    game_scroll_init_rect(game_at(RIF_SCROLL), sr, rw, 0, 0);
    game_win_hide(game_at(RIF_SCROLL));
    ri->f1e234[0] = 0;
    reportif_report(ri, word(REPORT_NUMBER), word(MODE_ARG), word(RIF_REPORT_B));
    game_slide_show(rw, 0);
    game_win_show(rw, 3);
    ri->f1e238 = 0;
    if (word(RIF_SCROLL_WANTED)) {
        game_scroll_show(rw, game_at(RIF_SCROLL));
        *(int32_t *)game_at(RIF_SCROLL_WANTED) = 0;
        *(int32_t *)game_at(RIF_SCROLL_SHOWN) = 1;
    }
    if (word(RIF_ACTIVE_WIN) == (int32_t)(uintptr_t)game_at(REPORTWIN)) return;
    *(int32_t *)game_at(RIF_STR_FLAG) = 1;
    UI_VCALL(void(UI_THIS *)(void *, int, void *, void *), rw, VT_SET_MODAL, 0, (void *)(uintptr_t)game_va(POP_WAIT), main_iface);
}

// ---- Events: the panel's lists, buttons and groups, and the openers -----------------------------------------------

enum {
    EV_BASES = 0x9a64cc,          // the game's base count
    EV_VEHS = 0x9a64c8,           // its unit count
    EV_CUR_BASE = 0x90ea30,       // the current base (set_base)
    EV_PROJECTS = 0x9a6514,       // the secret projects' bases (64 words, -1 when not built)
    EV_BASE_MARKS = 0x87be2c,     // ReportWin's 512 bits: the bases marked in the base operations report
    EV_ONE_MARKED = 0x87be7c,     // ReportWin's word: 1 when exactly one base is marked
    EV_DESIGN_MARKS = 0x87be6c,   // ReportWin's 128 bits: the designs marked in the military report
    EV_OPS_SORT = 0x87be80,       // ReportWin's ops_sort
    EV_ENERGY_SEL = 0x87be24,     // ReportWin's hover and hover_base: the energy report's selected line
    EV_ENERGY_BASE = 0x87be28,
    EV_TECH_SEL = 0x885f30,       // the labs report's selected tech
    EV_BASEWIN = 0x6a7628,        // the base window
    EV_NET = 0x93cd90,            // the net daemon (its base locks)
    EV_GOV_DEFAULT = 0x96cbb0,    // a faction's default governor flags (faction table, 0x20cc apart)
    EV_SAY_MARK = 0x687280, EV_SAY_GOV = 0x687298, EV_SAY_GOV_OFF = 0x6872b8,  // the log's lines
    EV_SAT_BUTTON = 0x881a24,     // ReportWin's button_c[2] (the orbital report's attack button)
    EV_SAT_BUTTON_FLAG = 0x8824cc, EV_SAT_BUTTON_WORD = 0x8824c0,  // two of its words
    EV_WORLD_OPEN = 0x4c3990, EV_WORLD_CLOSE = 0x4c3950,
};

static int bit_test(uint32_t addr, int i) { return (word(addr + 4 * (i / 32)) >> (i % 32)) & 1; }
static void bit_set(uint32_t addr, int i) { *(int32_t *)game_at(addr + 4 * (i / 32)) |= 1 << (i % 32); }
static struct base *ev_base(int i) { return &game_bases[i]; }
static struct base *cur_base(void) { return *(struct base **)game_at(EV_CUR_BASE); }

// The sort of the base list: the pairs (base, key) from lo to hi ordered by key, largest first, keeping the order of
// equal keys (a merge sort that merges into the pairs' second half and copies back). lo and hi are first kept within 0
// and `count` less one (the base count; 0 when either is negative) and put in order. The merge reads the key of the run that is
// used up one past its end, which never changes which side is taken.
void reportif_merge_pairs(int32_t (*pairs)[4], int count, int lo, int hi) {
    int last = count - 1;
    lo = (lo < 0 || last < 0) ? 0 : lo > last ? last : lo;
    hi = (hi < 0 || last < 0) ? 0 : hi > last ? last : hi;
    if (lo == hi) return;
    if (lo > hi) {
        int t = lo;
        lo = hi, hi = t;
    }
    int mid = (lo + hi) / 2;
    reportif_merge_pairs(pairs, count, lo, mid);
    reportif_merge_pairs(pairs, count, mid + 1, hi);
    int i = lo, j = mid + 1;
    for (int k = lo; k <= hi; k++) {
        int take_j = pairs[j][1] > pairs[i][1] ? j <= hi : i > mid;
        int from = take_j ? j++ : i++;
        pairs[k][2] = pairs[from][0];
        pairs[k][3] = pairs[from][1];
    }
    for (int k = lo; k <= hi; k++) {
        pairs[k][0] = pairs[k][2];
        pairs[k][1] = pairs[k][3];
    }
}

// ReportIf's method (0x4acc30): its pairs sorted, the base count read from the game.
static void UI_THIS reportif_merge_sort(struct game_reportif *ri, int lo, int hi) {
    reportif_merge_pairs(ri->pairs, word(EV_BASES), lo, hi);
}

// The key of the base operations report's sort `sort` (1 to 8) for the current base: four of its numbers (0xd4, 0xd0,
// 0x100, 0x108, 0x104 of the base), its size, the units in the stack on its square, or its facilities and five for each
// secret project it holds.
static int sort_key(int sort, int base) {
    struct base *b = cur_base();
    const uint8_t *raw = (const uint8_t *)b;
    int key = 0;
    switch (sort) {
    case 1: key = *(const int32_t *)(raw + 0xd4); break;
    case 2: key = *(const int32_t *)(raw + 0xd0); break;
    case 3: key = *(const int32_t *)(raw + 0x100); break;
    case 4: key = *(const int32_t *)(raw + 0x108); break;
    case 5: key = *(const int32_t *)(raw + 0x104); break;
    case 6: key = b->pop_size; break;
    case 7: {
        int veh = game_veh_at(b->x, b->y);
        if (veh < 0) break;
        while (game_vehs[veh].prev_in_stack >= 0) veh = game_vehs[veh].prev_in_stack;
        for (int v = veh; v >= 0; v = game_vehs[v].next_in_stack) key++;
        break;
    }
    case 8:
        for (int f = 0; f < 0x46; f++)
            if (raw[0x8c + f / 8] & (1 << (f % 8))) key++;
        for (int p = 0; p < 64; p++)
            if (word(EV_PROJECTS + 4 * p) == base) key += 5;
        break;
    }
    return key;
}

// A line of one of the panel's lists picked. The base operations report (its list of sorts, ids 1 to 8): every pair
// put back to (i, 0, i, 0), each base made current and computed (base_compute) and its key for the sort written to both
// halves of its pair, the pairs sorted (merge_sort over the whole list), the sort kept (ops_sort) and ReportWin drawn
// again. The energy report: ReportWin's selected line set from the id (under 0x400 a facility's, from the first list;
// else a base's, 0x400 on, from the second), the list it came from unselected (listbox_set_selected_pos -1, notifying),
// then ReportWin's reset, its energy report drawn and the window updated. The labs report: an id under 0x400 is the tech
// to select (ReportWin drawn again); from 0x400 the base window opens on base id - 0x400.
static void UI_THIS reportif_on_iface_selected(struct game_reportif *ri, int id, int unused) {
    (void)unused;
    switch (ri->report) {
    case REPORT_OPS: {
        if (id < 1 || id > 8) return;
        for (int i = 0; i < 0x200; i++) {
            ri->pairs[i][0] = i;
            ri->pairs[i][1] = 0;
            ri->pairs[i][2] = i;
            ri->pairs[i][3] = 0;
        }
        for (int b = 0; b < word(EV_BASES); b++) {
            set_base(b);
            base_compute(0);
            ri->pairs[b][1] = sort_key(id, b);
            ri->pairs[b][3] = ri->pairs[b][1];
        }
        reportif_merge_sort(ri, 0, word(EV_BASES) - 1);
        *(int32_t *)game_at(EV_OPS_SORT) = id;
        game_graphic_win_redraw(game_at(REPORTWIN));
        return;
    }
    case REPORT_ENERGY:
        if (id < 0x400) {
            *(int32_t *)game_at(EV_ENERGY_SEL) = id;
            *(int32_t *)game_at(EV_ENERGY_BASE) = 0;
            listbox_set_selected_pos((struct game_listbox *)ri->list_a, -1, 1);
        } else {
            *(int32_t *)game_at(EV_ENERGY_SEL) = id - 0x400;
            *(int32_t *)game_at(EV_ENERGY_BASE) = 1;
            listbox_set_selected_pos((struct game_listbox *)ri->list_b, -1, 1);
        }
        ((void(UI_THIS *)(void *))game_at(0x496bb0))(game_at(REPORTWIN));
        ((void(UI_THIS *)(void *))game_at(0x49bcd0))(game_at(REPORTWIN));
        graphic_win_soft_update_2(game_at(REPORTWIN));
        return;
    case REPORT_LABS:
        if (id < 0x400) {
            *(int32_t *)game_at(EV_TECH_SEL) = id;
            game_graphic_win_redraw(game_at(REPORTWIN));
        } else {
            game_base_win_zoom(game_at(EV_BASEWIN), id - 0x400, 0);
        }
        return;
    default: return;
    }
}

// A group of the panel's buttons clicked (the group's number, then the button's id). Group 2 (the labs report's pair):
// 0x92 and 0x93 set the word before history (LABS_IF_TECHS) to 1 and 0. Group 4 (the base operations report's pair):
// 0xd0b hides button_c[2] to [8] (slot 8), the other shows them (slot 4). Group 0x6a (the orbital report's factions):
// ReportWin's attack button hidden, after its word 0x8824c0 is put to 0 when its flag 0x8824cc is clear. Group 0xce: that
// button shown. Then, except after 0x92 and 0x93, the ids 0x3ee and 0x3ef open and close the world windows. Last, unless
// f1e234 is set, the panel is drawn again: reset, the report's panel, and the main interface updated.
static void UI_THIS reportif_on_iface_group_clicked(struct game_reportif *ri, int group, int unused, int id) {
    (void)unused;
    int world = 1;
    if (group == 2) {
        if (id == 0x92) LABS_IF_TECHS(ri) = 1, world = 0;
        else if (id == 0x93) LABS_IF_TECHS(ri) = 0, world = 0;
    } else if (group == 4) {
        if (id == 0xd0b) {
            for (int k = 2; k <= 8; k++) UI_VCALL(void(UI_THIS *)(void *), &ri->button_c[k], VT_HIDE_RIF);
            world = 0;
        } else {
            for (int k = 2; k <= 8; k++) UI_VCALL(void(UI_THIS *)(void *, int), &ri->button_c[k], 0x4, 0);
        }
    } else if (group == 0x6a) {
        if (!word(EV_SAT_BUTTON_FLAG)) *(int32_t *)game_at(EV_SAT_BUTTON_WORD) = 0;
        game_win_hide(game_at(EV_SAT_BUTTON));
    } else if (group == 0xce) {
        game_win_show(game_at(EV_SAT_BUTTON), 0);
    }
    if (world) {
        if (id == 0x3ee) ((void(UI_THIS *)(void *))game_at(EV_WORLD_OPEN))(game_world_win);
        else if (id == 0x3ef) ((void(UI_THIS *)(void *))game_at(EV_WORLD_CLOSE))(game_world_win);
    }
    if (ri->f1e234[0]) return;
    reportif_reset(ri);
    draw_panel(ri, (unsigned)ri->report);
    graphic_win_soft_update_2(game_at(MAIN_IFACE));
}

// A report opened from the keys, the menu or a panel button: the report number set, then the report window run modally
// when the main interface's top sub interface is not this one (mode 5), else the report shown in place with the faction
// report_a and 0.
static void open_report(int report) {
    *(int32_t *)game_at(REPORT_NUMBER) = report;
    if (word(IFACE_LIST + 4 * word(IFACE_TOP)) != 5) {
        UI_VCALL(void(UI_THIS *)(void *, int, void *, void *), game_at(REPORTWIN), VT_SET_MODAL, 0,
                 (void *)(uintptr_t)game_va(POP_WAIT), game_at(MAIN_IFACE));
        return;
    }
    reportif_report(game_at(REPORTIF_ADDR), report, word(MODE_ARG), 0);
}

// The design a row of the military report is about (the 64 basic designs, then the faction's own), and whether it is one
// the panel's filter (`picked`) lists: 0 to 2 the armed designs of that triad, 3 the unarmed ones, 4 every design.
static int listed_design(int filter, int proto) {
    int triad = *(uint8_t *)game_at(0x94a379 + 0x90 * *(uint8_t *)game_at(0x9ab88c + 0x34 * proto));
    int armed = *(uint8_t *)game_at(0x94ae68 + 0x10 * *(uint8_t *)game_at(0x9ab88d + 0x34 * proto)) != 0;
    if (filter < 3) return triad == filter && armed;
    if (filter == 3) return !armed;
    return filter == 4;
}

// The marked designs' units of faction report_a given new orders: under the diplomacy lock (when it is taken; else
// nothing more of the click happens but ReportWin's redraw), each unit of the design that is not in jail has its order and
// waypoints cleared and its state's bits 0x3004000 cleared (and without `automate` 0x200 as well); with `automate` the
// byte at 0x26 is cleared and the state's bit 0x200 set. The unit is sent to the other players (synch_veh).
static int design_orders(struct game_reportif *ri, int automate) {
    for (int i = 0; i < 0x80; i++) {
        int proto = i < 64 ? i : ri->report_a * 64 + i - 64;
        if (!listed_design(ri->picked, proto) || !bit_test(EV_DESIGN_MARKS, i)) continue;
        if (game_diplo_lock(100)) return 0;
        for (int v = 0; v < word(EV_VEHS); v++) {
            struct veh *u = &game_vehs[v];
            if (u->faction != ri->report_a || u->proto != proto || veh_jail(v)) continue;
            u->order = 0;
            if (automate) {
                u->state &= 0xfcffbfff;
                u->order_auto_type = 0;
                u->state |= 0x200;
            } else {
                u->state &= 0xfcffbdff;
            }
            u->waypoint_count = 0;
            game_synch_veh(v);
        }
        game_diplo_unlock();
    }
    return 1;
}

// A button of the panel clicked. A faction's tab (ids from 0x2710): the report marked changed (f1e23c), the old faction's
// tab given the plain look and the new one's the chosen look (each redrawn), and the report shown again for that faction.
// Otherwise, in the player's own base operations report: 0xcef marks every base of the player's (all 512 slots, not just
// the base count), and ReportWin's word 0x87be7c says whether exactly one base is marked; 0xcf0 to 0xcf3 put each marked
// base that can be locked under the governor of that kind (bit 31 set, the four kind bits 0x1000000 << (id - 0xcf0) the
// only one set) and apply it (gov_activate, after the base window is made to show it); 0xcf4 asks the governor's options
// for the first marked base (basewin_governor: when it is cancelled nothing more happens) and gives each marked base the
// faction's default governor flags, applied, with its radius drawn again; 0xcf5 turns the governor off on each marked base
// (radius drawn again). The log says a line first for each of the last three. ReportWin is then drawn again. In the
// player's own military report: 0xcf6 marks every design the filter lists; 0xcf7 clears the orders of the marked designs'
// units (CANCEL ORDERS), 0xcf8 automates them (AUTOMATE UNITS; design_orders); ReportWin drawn again. Then the ids 2 to
// 8 (the report tabs) open that report.
static void UI_THIS reportif_on_iface_button_clicked(struct game_reportif *ri, int id) {
    if (id > 0x270f) {
        ri->f1e23c = 1;
        int f = id - 0x270f;
        struct game_flat_button *old = &ri->tab[word(MODE_ARG) - 1];
        *(int32_t *)((uint8_t *)old + 0xab8) = -1;
        UI_VCALL(void(UI_THIS *)(void *), old, VT_REDRAW_RIF);
        struct game_flat_button *t = &ri->tab[f - 1];
        *(int32_t *)((uint8_t *)t + 0xab8) = 2;
        UI_VCALL(void(UI_THIS *)(void *), t, VT_REDRAW_RIF);
        reportif_report(ri, word(REPORT_NUMBER), f, ri->report_b);
        return;
    }
    int me = word(RIF_PLAYER);
    void *basewin = game_at(EV_BASEWIN), *net = game_at(EV_NET);
    if (ri->report == REPORT_OPS && ri->report_a == me && id >= 0xcef && id <= 0xcf5) {
        if (id == 0xcef) {
            for (int i = 0; i < 0x200; i++)
                if (ev_base(i)->faction == me && ev_base(i)->faction == word(MODE_ARG)) bit_set(EV_BASE_MARKS, i);
            int n = 0;
            for (int i = 0; i < 0x200; i++) n += bit_test(EV_BASE_MARKS, i);
            *(int32_t *)game_at(EV_ONE_MARKED) = n == 1;
        } else if (id <= 0xcf3) {
            game_log_say(text(EV_SAY_MARK), 0, 0, 0);
            for (int i = 0; i < word(EV_BASES); i++) {
                if (ev_base(i)->faction != word(RIF_PLAYER) || !bit_test(EV_BASE_MARKS, i)) continue;
                if (game_net_lock_base(net, i, 0, -1, -1)) continue;
                game_base_win_soft_zoom(basewin, i);
                cur_base()->governor |= 0x80000000;
                cur_base()->governor &= 0xf0ffffff;
                cur_base()->governor |= 0x1000000u << (id - 0xcf0);
                ((void(UI_THIS *)(void *))game_at(0x415f00))(basewin);
                game_net_unlock_base(net, i);
            }
        } else if (id == 0xcf4) {
            game_log_say(text(EV_SAY_GOV), 0, 0, 0);
            int asked = 0;
            for (int i = 0; i < word(EV_BASES); i++) {
                if (ev_base(i)->faction != word(RIF_PLAYER) || !bit_test(EV_BASE_MARKS, i)) continue;
                if (!asked) {
                    game_base_win_soft_zoom(basewin, i);
                    if (((int(UI_THIS *)(void *, int))game_at(0x419a90))(basewin, 1)) break;
                    asked = 1;
                }
                if (game_net_lock_base(net, i, 0, -1, -1)) continue;
                game_base_win_soft_zoom(basewin, i);
                cur_base()->governor = word(EV_GOV_DEFAULT + 0x20cc * ri->report_a) ^ (0);
                ((void(UI_THIS *)(void *))game_at(0x415f00))(basewin);
                game_draw_radius(cur_base()->x, cur_base()->y, 2, 2);
                game_net_unlock_base(net, i);
            }
        } else {
            game_log_say(text(EV_SAY_GOV_OFF), 0, 0, 0);
            for (int i = 0; i < word(EV_BASES); i++) {
                struct base *b = ev_base(i);
                if (b->faction != word(RIF_PLAYER) || !bit_test(EV_BASE_MARKS, i)) continue;
                if (game_net_lock_base(net, i, 0, -1, -1)) continue;
                b->governor &= 0x7fffffff;
                game_draw_radius(b->x, b->y, 2, 2);
                game_net_unlock_base(net, i);
            }
        }
        game_graphic_win_redraw(game_at(REPORTWIN));
        me = word(RIF_PLAYER);
    } else if (ri->report == REPORT_OPS && ri->report_a == me) {
        game_graphic_win_redraw(game_at(REPORTWIN));
        me = word(RIF_PLAYER);
    }
    if (ri->report == REPORT_SECURITY && ri->report_a == me) {
        if (id == 0xcf6) {
            for (int i = 0; i < 0x80; i++) {
                int proto = i < 64 ? i : ri->report_a * 64 + i - 64;
                if (listed_design(ri->picked, proto)) bit_set(EV_DESIGN_MARKS, i);
            }
        } else if (id == 0xcf7 || id == 0xcf8) {
            design_orders(ri, id == 0xcf8);
        }
        game_graphic_win_redraw(game_at(REPORTWIN));
    }
    if (id >= 2 && id <= 8) open_report(id);
}

// The openers the console's keys and menu call (F2 to F8: labs, energy, base operations, secret projects, orbital,
// military, score), and the faction intelligence report for `faction` (kept as report_b, by address, first).
static void reportif_open_labs(void) { open_report(REPORT_LABS); }
static void reportif_open_energy(void) { open_report(REPORT_ENERGY); }
static void reportif_open_ops(void) { open_report(REPORT_OPS); }
static void reportif_open_projects(void) { open_report(REPORT_PROJECTS); }
static void reportif_open_sat(void) { open_report(REPORT_SAT); }
static void reportif_open_security(void) { open_report(REPORT_SECURITY); }
static void reportif_open_score(void) { open_report(REPORT_SCORE); }
static void reportif_open_intel(int faction) {
    *(int32_t *)game_at(REPORT_NUMBER) = REPORT_INTEL;
    *(int32_t *)game_at(MODE_ARG + 4) = faction;
    if (word(IFACE_LIST + 4 * word(IFACE_TOP)) != 5) {
        UI_VCALL(void(UI_THIS *)(void *, int, void *, void *), game_at(REPORTWIN), VT_SET_MODAL, 0,
                 (void *)(uintptr_t)game_va(POP_WAIT), game_at(MAIN_IFACE));
        return;
    }
    reportif_report(game_at(REPORTIF_ADDR), REPORT_INTEL, word(MODE_ARG), faction);
}
// The blink of a base on the world map (a timer's callback through 0x4a4050, every 150 ms, started by ReportWin's left
// click with the step at -1): the world map drawn again, then for steps 0 to 10 one of the four marks drawn over it at
// (blink_x, blink_y), growing and shrinking (0 0 1 2 3 2 3 2 1 0 0); at step 11 ReportWin's timer is stopped. The step
// goes on counting.
static void UI_THIS reportif_bl_anim(struct game_reportif *ri) {
    static const uint8_t mark_of[11] = {0, 0, 1, 2, 3, 2, 3, 2, 1, 0, 0};
    game_graphic_win_redraw(game_world_win);
    unsigned step = (unsigned)(ri->anim_step + 1);
    if (step <= 10) {
        struct game_sprite *m = &ri->mark[mark_of[step]];
        struct game_buffer *b = game_world_win ? (struct game_buffer *)((uint8_t *)game_world_win + 0x444) : NULL;
        sprite_draw_3(m, b, m->key, ri->blink_x, ri->blink_y);
    } else if (step == 11) {
        time_stop(game_at(0x8846ec));
    }
    ri->anim_step++;
}

// ---- Hooks -------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec  // push ebp; mov ebp, esp
#define SEH_PROLOGUE PROLOGUE, 0x6a, 0xff  // push -1 (the exception frame's)
#define RET8 0xc2, 0x08, 0x00, 0x90, 0x90
#define MOV_EAX_TOP 0xa1, 0x2c, 0x39, 0x7d, 0x00  // mov eax, [0x7d392c] (the main interface's top mode)

// Each hooked entry was switched on after a planted wrong value in it changed a snap. NOT hooked: done (the window's
// modal loop not let go of changed no snap of reportwin_hand.scene), on_iface_left_down (no scene's click reaches the
// panel's own handlers: the tabs are buttons), dialog_item_back_draw (answering 0 changed no snap of
// reportwin_score.scene) and the destructor (run as the game exits). on_redraw (only the satellite attack calls it) is
// hooked since reportwin_hand.scene calls it by hand and then puts the main interface's Buffer on the screen (open entry
// win_flip_iface): the panel left out showed in "redraw". on_iface_left_click is hooked since reportwin_security.scene
// calls it by hand (host step `ri_spot K`, at the middle of the panel's K-th spot): the filter picked one further
// showed in "spot".
static const struct hook reportif_hooks[] = {
    UI_HOOK(0x4a3460, reportif_init, SEH_PROLOGUE, 0x68, 0x8b, 0x95, 0x65, 0x00),
    // NOT HOOKED (see above): UI_HOOK(0x4a3930, reportif_done, 0x56, 0x8b, 0xf1, 0xb9, 0x78, 0x64, 0x87, 0x00),  // push esi; mov esi, ecx; mov ecx, ReportWin
    UI_HOOK(0x4a3950, reportif_report, PROLOGUE, 0x56, 0x8b, 0xf1),  // push esi; mov esi, ecx
    UI_HOOK(0x4a41d0, reportif_enter, PROLOGUE, 0x83, 0xec, 0x3c),  // sub esp, 0x3c
    UI_HOOK(0x4a3d20, reportif_reset, PROLOGUE, 0x51, 0x53, 0x56),
    UI_HOOK_CALL(0x4a3fc0, reportif_on_redraw, 0x56, 0x8b, 0xf1, 0xe8, 0x58, 0xfd, 0xff, 0xff),  // push esi; mov esi, ecx; call reset
    UI_HOOK(0x4a5f40, reportif_on_iface_left_click, PROLOGUE, 0x56, 0x8b, 0xf1),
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
    UI_HOOK(0x4a7000, reportif_draw_labs, PROLOGUE, 0x81, 0xec, 0x80, 0x02, 0x00, 0x00),  // sub esp, 0x280
    UI_HOOK(0x4a8440, labs_item_colour, PROLOGUE, 0x8b, 0x45, 0x0c),  // mov eax, [ebp+0xc]
    UI_HOOK(0x4a84a0, reportif_draw_energy, PROLOGUE, 0x81, 0xec, 0xfc, 0x00, 0x00, 0x00),  // sub esp, 0xfc
    UI_HOOK(0x4a9050, reportif_draw_ops, PROLOGUE, 0x83, 0xec, 0x6c),  // sub esp, 0x6c
    UI_HOOK(0x4a9f90, reportif_close_ops, 0x56, 0x8b, 0xf1, 0x8d, 0x8e, 0xd0, 0xa2, 0x00, 0x00),  // push esi; mov esi, ecx; lea ecx, [esi+0xa2d0]
    UI_HOOK(0x4aa0b0, reportif_draw_projects, SEH_PROLOGUE, 0x68, 0xbf, 0x95, 0x65, 0x00),  // push -1; push handler
    UI_HOOK(0x4aa970, reportif_draw_sat, PROLOGUE, 0x81, 0xec, 0x24, 0x05, 0x00, 0x00),  // sub esp, 0x524
    UI_HOOK(0x4ab550, reportif_close_sat, 0x53, 0x8b, 0xd9, 0x56, 0x57, 0xbe),  // push ebx; mov ebx, ecx; push esi; push edi; mov esi, 1
    UI_HOOK(0x4ab600, reportif_draw_security, PROLOGUE, 0x81, 0xec, 0x08, 0x01, 0x00, 0x00),  // sub esp, 0x108
    UI_HOOK(0x4abe70, reportif_draw_score, PROLOGUE, 0x83, 0xec, 0x08),  // sub esp, 8
    UI_HOOK(0x4ac140, reportif_draw_intel, PROLOGUE, 0x83, 0xec, 0x60),  // sub esp, 0x60
    // UI_HOOK(0x4acda0, reportif_dtor, SEH_PROLOGUE, 0x68, 0x6a, 0x8f, 0x65, 0x00),
    UI_HOOK(0x4ad170, reportif_ctor, SEH_PROLOGUE, 0x68, 0x2a, 0x91, 0x65, 0x00),
    UI_HOOK(0x4a6050, reportif_on_iface_selected, PROLOGUE, 0x83, 0xec, 0x08),  // sub esp, 8
    UI_HOOK(0x4a6330, reportif_on_iface_button_clicked, PROLOGUE, 0x83, 0xec, 0x0c),  // sub esp, 0xc
    UI_HOOK(0x4a6d70, reportif_on_iface_group_clicked, PROLOGUE, 0x8b, 0x45, 0x08),  // mov eax, [ebp+8]
    UI_HOOK(0x4a4060, reportif_bl_anim, 0x56, 0x8b, 0xf1, 0xb9, 0x60, 0x9f, 0x8e, 0x00),  // push esi; mov esi, ecx; mov ecx, WorldWin
    UI_HOOK(0x4acc30, reportif_merge_sort, PROLOGUE, 0x83, 0xec, 0x18),  // sub esp, 0x18
    UI_HOOK(0x4ac9a0, reportif_open_labs, MOV_EAX_TOP),
    UI_HOOK(0x4ac9f0, reportif_open_energy, MOV_EAX_TOP),
    UI_HOOK(0x4aca40, reportif_open_ops, MOV_EAX_TOP),
    UI_HOOK(0x4aca90, reportif_open_projects, 0x8b, 0x0d, 0x2c, 0x39, 0x7d, 0x00),  // mov ecx, [0x7d392c]
    UI_HOOK(0x4acae0, reportif_open_sat, MOV_EAX_TOP),
    UI_HOOK(0x4acb30, reportif_open_security, MOV_EAX_TOP),
    UI_HOOK(0x4acb80, reportif_open_score, MOV_EAX_TOP),
    UI_HOOK(0x4acbd0, reportif_open_intel, PROLOGUE, 0x8b, 0x0d, 0x2c, 0x39, 0x7d, 0x00),  // mov ecx, [0x7d392c]
};

// Proved by plants: the constructor, init, draw_score (the round before), reset (the first area's box left out:
// reportwin_score.scene from "labs"), the interface's mouse move and right click (a word of the object written:
// reportwin_tabs.scene at "move-panel" and "rclick-panel"), the interface's empty slots (one function: a word counted up,
// from "labs"), draw_security (the rule 2 px lower: reportwin_security.scene from "military"), draw_projects (see
// its entry in the table), draw_ops (the reserves line 2 px lower: reportwin_ops.scene from "ops"; a plant putting the
// third of the best bases' lines in capitals changed nothing, as the game's labels there are capitals already), close_ops
// (ReportWin's three mode buttons left shown: from "energy") and draw_energy (the heading 2 px lower:
// reportwin_energy.scene from "energy"; a base's difference one more: from "energy"), draw_labs (the categories' lines 2
// px lower: reportwin_labs.scene from "labs") and its list's colour callback (each tech in the next category's colour:
// the list's category column, from "labs"), draw_sat (the kind buttons 2 px lower: reportwin_sat.scene from "kinds")
// and close_sat (the kind buttons left shown: the button's state from "away"), draw_intel (each tech marked as one the
// player lacks: reportwin_intel.scene from "pact"), report (the new report's tab given the plain look: from "labs")
// and the enter / leave handler (ReportWin's two top buttons 2 px lower: reportwin_tabs.scene from "labs").
// The events, each with a plant run against the original's frames: on_iface_selected (the base operations report's sort
// one more: reportwin_ops_clicks.scene from "sort1", pixels and ReportWin's sort; the energy lists' line one more:
// reportwin_energy.scene from "facility"; the labs list's tech one more: reportwin_labs.scene from "picked"), merge_sort
// (smallest key first: the pairs' state from "sort1"), on_iface_group_clicked (the map and world buttons swapped:
// reportwin_ops_clicks.scene at "map-button"; the panel not drawn again after the governor / best bases group: "best";
// the labs group's techs flag left 0: reportwin_labs.scene from "labs"; the attack button not shown after a satellite
// kind: reportwin_open.scene at "kind"), on_iface_button_clicked (SELECT ALL marking base 5 as well: the marks from
// "all"; a governor kind one further: "explore"; the advanced settings' governor with the explore bit flipped:
// "advanced-ok"; the governor off leaving bit 31: "off"; the base operations tab opening the secret projects report:
// "ops"; a faction's tab passing the next faction: report_b in reportwin_open.scene at "faction"; the military SELECT ALL
// leaving design 0 out: reportwin_security_clicks.scene at "b1"; AUTOMATE UNITS and CANCEL ORDERS swapped: the units'
// state from "b2"), bl_anim (its timer not stopped: the step's state from "mark"), and the openers (each opening the next
// report: labs, from "labs" in reportwin_ops_clicks.scene and reportwin_open.scene; energy, base operations, secret
// projects, orbital, military and score at their snaps in reportwin_open.scene; the intelligence report on the next
// faction: "intel").
struct hook_module reportif_module = {"reportif", reportif_hooks, UI_HOOK_COUNT(reportif_hooks), NULL, NULL, -1};
