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
// module, CHIRON_SKIP=reportif gives them back. The panels of the reports and the report switch are still the original's
// (game_reportif_draw, game_reportif_report).
//
// Differences from the original that can't be seen: the exception frames of the constructor, destructor and init are not
// reproduced; init's itoa is snprintf. Differences from OpenSMACX/Thinker: they have none of these functions' bodies.
#include "reportwin.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/dialog.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/score.h"
#include "../engine/scroll.h"
#include "../engine/sprite.h"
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

// ---- Hooks -------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec  // push ebp; mov ebp, esp
#define SEH_PROLOGUE PROLOGUE, 0x6a, 0xff  // push -1 (the exception frame's)
#define RET8 0xc2, 0x08, 0x00, 0x90, 0x90

static const struct hook reportif_hooks[] = {
    UI_HOOK(0x4a3460, reportif_init, SEH_PROLOGUE, 0x68, 0x8b, 0x95, 0x65, 0x00),
    // UI_HOOK(0x4a3930, reportif_done, 0x56, 0x8b, 0xf1, 0xb9, 0x78, 0x64, 0x87, 0x00),  // push esi; mov esi, ecx; mov ecx, ReportWin
    // UI_HOOK(0x4a3d20, reportif_reset, PROLOGUE, 0x51, 0x53, 0x56),
    // UI_HOOK_CALL(0x4a3fc0, reportif_on_redraw, 0x56, 0x8b, 0xf1, 0xe8, 0x58, 0xfd, 0xff, 0xff),  // push esi; mov esi, ecx; call reset
    // UI_HOOK(0x4a5f40, reportif_on_iface_left_click, PROLOGUE, 0x56, 0x8b, 0xf1),
    // UI_HOOK(0x4a5fe0, reportif_on_iface_right_click, RET8),
    // UI_HOOK(0x4a5ff0, reportif_stub_8, RET8),
    // UI_HOOK(0x4a6000, reportif_stub_8, RET8),
    // UI_HOOK(0x4a6010, reportif_on_iface_left_down, RET8),
    // UI_HOOK(0x4a6020, reportif_stub_8, RET8),
    // UI_HOOK(0x4a6030, reportif_on_iface_mouse_move, RET8),
    // UI_HOOK(0x4a6040, reportif_stub_8, RET8),
    // UI_HOOK(0x4a6320, reportif_dialog_item_back_draw, 0xb8, 0x01, 0x00, 0x00, 0x00),  // mov eax, 1 (then ret 0x10)
    // UI_HOOK(0x4a6d60, reportif_stub_8, RET8),
    UI_HOOK(0x4abe70, reportif_draw_score, PROLOGUE, 0x83, 0xec, 0x08),  // sub esp, 8
    // UI_HOOK(0x4acda0, reportif_dtor, SEH_PROLOGUE, 0x68, 0x6a, 0x8f, 0x65, 0x00),
    UI_HOOK(0x4ad170, reportif_ctor, SEH_PROLOGUE, 0x68, 0x2a, 0x91, 0x65, 0x00),
};

// VERIFIED (a planted wrong value changed the state of reportwin_tabs.scene, or a snap of reportwin_score.scene, on both
// of snapcheck's attempts): the constructor, init, and draw_score (the heading in another colour). Commented out, written but not verified: done
// (its plant, the modal loop not let go of, changed no snap of reportwin_hand.scene: the window closes anyway), reset and
// the interface's mouse move, right click and left button down (their plants not yet run), on_redraw (only the satellite
// attack calls it), the military report's panel click (no scene reaches a spot of it yet), the interface calls no scene
// makes (left and right double clicks, right button down, mouse leave, button toggled, dialog_item_back_draw), and the
// destructor (run at exit).
struct hook_module reportif_module = {"reportif", reportif_hooks, UI_HOOK_COUNT(reportif_hooks), NULL, NULL, -1};
