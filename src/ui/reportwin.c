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
// and what is drawn, in what order, and what is written are the original's. The reports' drawing functions are still the
// original's (game_reportwin_draw), called from the redraw as the original calls them.
//
// Differences from the original that can't be seen: the exception frames of the constructor and destructor are not
// reproduced. Differences from OpenSMACX/Thinker: they have none of these functions' bodies; Thinker's UNK1 is set_scroll.
#include "reportwin.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/dialog.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/scroll.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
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

static const struct hook reportwin_hooks[] = {
    // UI_HOOK(0x496960, reportwin_init, 0x56, 0x8b, 0xf1, 0x57, 0xb9, 0x10, 0x00, 0x00, 0x00),  // push esi; mov esi, ecx; push edi; mov ecx, 0x10
    // UI_HOOK(0x496bb0, reportwin_reset, 0x53, 0x56, 0x8b, 0xf1, 0x57, 0xbb, 0x07, 0x00, 0x00, 0x00),  // push ebx; push esi; mov esi, ecx; push edi; mov ebx, 7
    UI_HOOK_CALL(0x496d00, reportwin_on_redraw, 0x56, 0x57, 0x8b, 0xf1, 0xe8, 0xa7, 0xfe, 0xff, 0xff),  // push esi; push edi; mov esi, ecx; call reset
    UI_HOOK(0x4980f0, reportwin_on_mouse_move, RET8),
    UI_HOOK(0x498100, reportwin_on_mouse_leave, RET8),
    UI_HOOK(0x498110, reportwin_set_scroll, PROLOGUE, 0x8b, 0x45, 0x08),
    // UI_HOOK(0x498180, reportwin_on_scrolled, PROLOGUE, 0x8b, 0x45, 0x0c),
    // UI_HOOK(0x498200, reportwin_on_scrolling, PROLOGUE, 0x8b, 0x45, 0x0c),
    // UI_HOOK_CALL(0x4a5f00, reportwin_show, 0xe8, 0x8b, 0x1f, 0x15, 0x00),  // call win_is_visible
    // UI_HOOK_CALL(0x4a5f20, reportwin_hide, 0xe8, 0x6b, 0x1f, 0x15, 0x00),
    // UI_HOOK(0x4ad3b0, reportwin_dtor, SEH_PROLOGUE, 0x68, 0xe4, 0x92, 0x65, 0x00),
    UI_HOOK(0x4ad6b0, reportwin_ctor, SEH_PROLOGUE, 0x68, 0x0f, 0x94, 0x65, 0x00),
    // UI_HOOK_CALL(0x4ad840, reportwin_scalar_dtor, PROLOGUE, 0x56, 0x8b, 0xf1, 0xe8, 0x65, 0xfb, 0xff, 0xff),
    // UI_HOOK(0x4ad870, reportwin_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),  // sub ecx, 0x444 (then a jump to the scalar destructor)
};

// VERIFIED (a planted wrong value changed a snap or the state of reportwin_tabs.scene / reportwin_hand.scene on both of
// snapcheck's attempts): the constructor, on_redraw (reportwin_score.scene: the report not drawn), on_mouse_move,
// on_mouse_leave, set_scroll. Commented out, written but not yet verified (phase 1 ran out of time for their plant runs, or no scene
// reaches them): init (ReportIf's init calls it through its address, so the original's runs while it is unhooked), reset,
// show, on_scrolled and on_scrolling (their plants are in the scratch plant script: show's skips the sub interface, the
// scroll handlers' move the position), hide (its plant, the sub interface not released, changed no snap of
// reportwin_score.scene: the panel is drawn over anyway; it needs a scene that looks at the main interface after closing), and the destructors, run only at exit, which no scene can check.
struct hook_module reportwin_module = {"reportwin", reportwin_hooks, UI_HOOK_COUNT(reportwin_hooks), NULL, NULL, -1};
