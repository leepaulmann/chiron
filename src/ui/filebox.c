// The Load / Save file box (FileBox, our name; neither reference names the class): the window save_game (0x5a9eb0),
// load_game (0x5aaab0) and the map loader (0x5ab600) open to choose a file while the main screen shows. Each makes one on
// its own stack (0x6058 bytes), sets it up (init), gives its file widget the folder and the file pattern, runs it (save_run or
// load_run, which return when the player has chosen a file or cancelled), and takes it apart again with the destructor's
// body inlined: close, then the members. When the main screen is not showing (the title screen) or the game is halted, the
// callers use another dialog (0x634be0, with the Windows list box) and never make this one.
//
// The window is a GraphicWin with: the file widget at 0xa14 (the game's class of 0x613850, 0x33c4 bytes: the list of files, a
// ListBox whose own part is at 0x3280 and whose Win and Dialog are virtual bases; the line the name is typed in, an EditBox at
// 0x270c; and two buttons at 0x1074 and 0x1bc0), a Scroll at 0x3dd8 that the list asks for through the window's vtable slot 0x20
// once it has more files than rows, and five Sprites that nothing of the class draws. While a box is set up the global 0x6a7524
// points at it: the list's item callback (on_item_draw) draws only then.
//
// Vtable 0x669ec8 (byte offsets): 0x00 scalar destructor (0x408140), 0x04 show, 0x08 hide, 0x20 make_scroll (the Scroll set
// up and handed to the list), 0x24 hide_scroll, 0x64 on_key_click (Page Up, Page Down, Up and Down go to the list, every other
// key to the name line), 0xb0 on_button_clicked and 0xe0 on_choose (both passed to the widget, 0x614b90 and 0x614c40), 0xc0
// on_scrolled and 0xc4 on_scrolling (passed to the list's Win), 0xd8 on_select (the chosen file's name copied into the name
// line). The Buffer's vtable 0x669ec0 has the deleting destructor's thunk (0x408390) in slot 0.
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=filebox gives the class back.
// The object keeps the original's layout; the toolkit is called directly, and the file widget, which Chiron doesn't
// reimplement, at the original's addresses. Checked with tests/scenes/filebox.scene; each hooked function's plant is listed in
// the hook table.
//
// What stays with the original, and why (each is written below but not hooked): the destructor (0x408170), the scalar
// destructor (0x408140) and the Buffer's thunk (0x408390): every caller inlines the destructor's body, so these are reached
// only when an exception unwinds a caller's frame (no scene can throw one) or through the vtable's slot 0 (nothing deletes a
// box on the stack). close (0x407910, a lone jmp to GraphicWin_close) and hide_scroll (0x407ed0): their plants changed no
// snap (the box is hidden before it is closed; the scene's list never gets short enough to drop its bar). on_scrolling
// (0x408110): reached only by dragging the bar's thumb, and the scene leaves the bar alone, since after a turn of the wheel or
// a click on an arrow the bar goes on stepping by fields of the Scroll its constructor leaves as the stack had them (the box
// is a stack object), which differ between any two runs whose earlier code differs, the original's own included. Page Down
// and Up do reach on_scrolled, and its plant was also seen with the wheel in a scene of its own, comparing Chiron to Chiron. Two neighbours the survey listed with the class are not its: 0x407100 (and the thunks 0x4070f0, 0x407280,
// 0x4072a0 that jump to it) is BasePop's deleting destructor reached through its virtual bases (the vtables 0x669bd4..0x669be8
// that 0x406910 sets), the popups' (lane AE); and 0x4080b0 is a ListBox member's destructor body (the list part, the Dialog, the
// GraphicWin) inlined from some 40 callers across the screens, toolkit rather than file box.
//
// Differences from the original that can't be seen: the exception frames are not reproduced; init's Buffer on the stack is made
// and unmade as the original does, unused. The words 0x93cdd8 and 0x93cddc are cleared while a run lasts and set to 0xdc and
// 0x100dc after it (as the map loader's caller also sets them); nothing in the executable reads them by address.
// Differences from OpenSMACX/Thinker: neither has these functions.
#include "filebox.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/dialog.h"
#include "../engine/edit.h"
#include "../engine/game.h"
#include "../engine/scroll.h"
#include "../engine/sprite.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- Pure parts --------------------------------------------------------------------------------------------

void filebox_place(int over_console, int screen_w, int screen_h, int panel_h, struct filebox_place *p) {
    int extra = over_console ? 0x1a : 0x1b;
    p->x = (screen_w - 0x13c) / 2 - (over_console ? 0x17 : 0);
    p->y = screen_h - panel_h - extra - 0x177;
    p->w = over_console ? 0x18a : 0x14e;
    p->h = extra + 0x177 - (over_console ? 0 : 9);
}

void filebox_layout(int over_console, struct filebox_layout *l) {
    // b and e are the left and top margins; off the main screen everything moves 9 pixels right and down.
    int b = over_console ? 0x17 : 0, e = over_console ? 0x1a : 0x1b, m = over_console ? 0 : 9;
    l->flags = over_console ? 0 : 0x80020;
    l->list = (struct ui_rect){b + 5 + m, e + 6 + m, b + 0x136 + m, e + 0x126 + m};
    l->name = (struct ui_rect){b + 8 + m, e + 0x128 + m, b + 0x134 + m, e + 0x13c + m};
    // The two buttons share the name line's width less 2 at each end, split at the middle ((0x128 + 3) / 2 wide each with 3 between).
    l->button_a = (struct ui_rect){b + 10 + m, e + 0x142 + m, b + 0x9c + m, e + 0x158 + m};
    l->button_b = (struct ui_rect){b + 0x9f + m, e + 0x142 + m, b + 0x132 + m, e + 0x158 + m};
}

void filebox_frames(int over_console, struct ui_rect c, struct ui_rect *outer, struct ui_rect *inner) {
    if (over_console) {
        *outer = (struct ui_rect){c.left + 0x17, c.top, c.right - 0x37, c.bottom + 0xa};
        *inner = (struct ui_rect){outer->left + 3, outer->top + 3, outer->right - 3, outer->bottom - 3};
    } else {
        *outer = c;
        *inner = (struct ui_rect){c.left + 12, c.top + 12, c.right - 12, c.bottom - 12};
    }
}

struct ui_rect filebox_title_rect(int over_console, struct ui_rect c) {
    int left = over_console ? c.left + 0x17 : c.left + 9, right = over_console ? c.right - 0x37 : c.right - 9;
    int top = over_console ? c.top : c.top + 9;
    return (struct ui_rect){left + 6, top + 6, right - 6, top + 6 + 0x14};
}

int filebox_seek(int pos, int count, int *forward, int *idx) {
    *forward = pos >= 0, *idx = -1;
    if (pos > count - 1) return -1;
    if (pos >= 0) {
        *idx = pos;
        return pos;
    }
    if (abs(pos) > count) return 0;
    *idx = pos + count;
    return abs(pos);
}

// ---- The object --------------------------------------------------------------------------------------------

// The file widget's parts (offsets in the box): its ListBox's own part, the name line and the two buttons.
enum { WIDGET = 0xa14, WIDGET_SIZE = 0x33c4, LIST = 0x3280, EDIT = 0x270c, BUTTON_A = 0x1074, BUTTON_B = 0x1bc0 };

struct game_filebox {
    struct game_win win;                 // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;              // 0x444
    GAME_PAD(0x9cc, 0xa14);
    uint8_t widget[WIDGET_SIZE];         // 0xa14: the file widget (see above)
    uint8_t scroll[0x214c];              // 0x3dd8: a Scroll (see game.h; the box's next member follows at 0x214c)
    struct game_sprite pic;              // 0x5f24
    struct game_sprite pics[3];          // 0x5f50
    struct game_sprite pic_b, pic_c, pic_d;  // 0x5fd4, 0x6000, 0x602c
};
GAME_AT(struct game_filebox, widget, WIDGET);
GAME_AT(struct game_filebox, scroll, 0x3dd8);
GAME_AT(struct game_filebox, pic, 0x5f24);
GAME_AT(struct game_filebox, pics, 0x5f50);
GAME_AT(struct game_filebox, pic_b, 0x5fd4);
GAME_AT(struct game_filebox, pic_d, 0x602c);
_Static_assert(sizeof(struct game_filebox) == 0x6058, "layout of the game's file box");

enum { VTABLE_WIN = 0x669ec8, VTABLE_BUF = 0x669ec0 };
// The window slots the box calls (byte offsets).
enum { VT_HIDE = 0x8, VT_SCROLLED = 0xc0, VT_SCROLLING = 0xc4, VT_FOCUS = 0xcc, VT_REDRAW = 0xf8 };
// The ListBox's fields the box sets (offsets in its own part) and its Dialog's.
enum { LB_COLOR = 0x10, LB_F14 = 0x14, LB_F2C = 0x2c, LB_ITEM_DRAW = 0x30 };
enum { DLG_FLAGS = 0x20, DLG_ROW_HEIGHT = 0x48, DLG_COLUMNS = 0x4c, DLG_ITEM_COUNT = 0xb4, DLG_LIST_HEAD = 0xc4, DLG_LIST_CUR = 0xc8,
       DLG_LIST_COUNT = 0xcc, DLG_LIST_IDX = 0xd0, DLG_SEL = 0xec };
// A Win's flags: bits 2 and 3 say it has a scroll bar.
enum { WIN_F_SCROLLS = 0xc };

// ---- The game's data and code it uses (by address) ---------------------------------------------------------

enum {
    CURRENT = 0x6a7524,      // the box set up, or NULL
    CONSOLE = 0x9156b0,      // the main screen (its Win is a virtual base)
    SCREEN_W = 0x9b7b1c, SCREEN_H = 0x9b7b20,
    PANEL_H = 0x7af59c,      // the main interface's panel at the bottom of the screen
    FONT_LIST = 0x7cfeb4,    // the list's and the name line's Font
    FONT_BUTTONS = 0x7cfe8c,
    LIST_COLOR_A = 0x8c6b5c, LIST_COLOR_B = 0x8c6b60, LIST_COLOR = 0x8c6b64,
    EDIT_TEXT_A = 0x8c6b6c, EDIT_TEXT_B = 0x8c6b70, EDIT_SEL_TEXT = 0x8c6b74, EDIT_BORDER = 0x8c6b7c, EDIT_COLOR = 0x8c6b84,
    FRAME_CONSOLE = 0x78d690, FRAME_PLAIN = 0x6846b0, FRAME_INNER = 0x78d528, FRAME_TITLE = 0x78d618,
    ITEM_BACK = 0x78d548, ITEM_BACK_CHOSEN = 0x78d9d0,  // Buffer pointers: what a list row's background is tiled from
    RUN_WORD_A = 0x93cdd8, RUN_WORD_B = 0x93cddc,
    ITEM_DRAW = 0x4072d0,    // the item callback, as the list is given it (the game's address: it is the list's state)
};
enum { LABEL_SAVE = 0x2a2, LABEL_LOAD = 0x2a1 };
// The file widget's code.
enum { W_CTOR = 0x613850, W_DTOR = 0x613900, W_INIT = 0x6139b0, W_SAVE = 0x613d50, W_LOAD = 0x613f60, W_BUTTON = 0x614b90,
       W_CHOOSE = 0x614c40, W_ITEM_DRAW = 0x614c50 };

static void *at(uint32_t addr) { return game_at(addr); }
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static void put_word(uint32_t addr, int32_t v) { *(int32_t *)game_at(addr) = v; }
static void put32(void *o, uint32_t off, uint32_t v) { *(uint32_t *)((uint8_t *)o + off) = v; }
static int32_t *field(void *o, uint32_t off) { return (int32_t *)((uint8_t *)o + off); }

typedef int(UI_THIS *method0_fn)(void *);
typedef int(UI_THIS *method1_fn)(void *, int);
static int call0(uint32_t addr, void *o) { return ((method0_fn)(uintptr_t)game_va(addr))(o); }
static int call1(uint32_t addr, void *o, int a) { return ((method1_fn)(uintptr_t)game_va(addr))(o, a); }

static struct game_win *console_win(void) {
    uint8_t *c = at(CONSOLE);
    return (struct game_win *)(c + (*(int32_t **)c)[1]);
}

static uint8_t *list(struct game_filebox *fb) { return (uint8_t *)fb + LIST; }
static struct game_win *list_win(struct game_filebox *fb) { return (struct game_win *)(list(fb) + (*(int32_t **)list(fb))[1]); }
static uint8_t *list_dlg(struct game_filebox *fb) { return list(fb) + (*(int32_t **)list(fb))[2]; }
static struct game_editbox *edit(struct game_filebox *fb) { return (struct game_editbox *)((uint8_t *)fb + EDIT); }
static struct game_win *edit_win(struct game_filebox *fb) { return &edit(fb)->win; }
static void *scroll(struct game_filebox *fb) { return fb->scroll; }

static void redraw(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_REDRAW); }

// ---- Construction ------------------------------------------------------------------------------------------

static struct game_filebox *UI_THIS filebox_ctor(struct game_filebox *fb) {
    graphic_win_ctor(&fb->win);
    call0(W_CTOR, fb->widget);
    scroll_ctor((struct game_scroll *)fb->scroll);
    sprite_ctor(&fb->pic);
    for (int i = 0; i < 3; i++) sprite_ctor(&fb->pics[i]);
    sprite_ctor(&fb->pic_b);
    sprite_ctor(&fb->pic_c);
    sprite_ctor(&fb->pic_d);
    put32(fb, 0, game_va(VTABLE_WIN));
    put32(fb, 0x444, game_va(VTABLE_BUF));
    return fb;
}

// A button member taken apart: its vtables, then its two destructors.
static void button_member_end(uint8_t *m) {
    put32(m, 0, game_va(0x669754));
    put32(m, 0x444, game_va(0x66974c));
    flat_button_close((struct game_flat_button *)m);
    base_button_dtor((struct game_button *)m);
}

// The destructor (not hooked: see the header): the window closed, the sprites, the Scroll and its two arrows, then the file
// widget's own part and its members, as the original inlines them.
static void UI_THIS filebox_dtor(struct game_filebox *fb) {
    uint8_t *o = (uint8_t *)fb;
    put32(fb, 0, game_va(VTABLE_WIN));
    put32(fb, 0x444, game_va(VTABLE_BUF));
    graphic_win_close(&fb->win);
    sprite_close(&fb->pic_d);
    sprite_close(&fb->pic_c);
    sprite_close(&fb->pic_b);
    for (int i = 2; i >= 0; i--) sprite_close(&fb->pics[i]);
    sprite_close(&fb->pic);
    put32(fb->scroll, 0, game_va(0x669d58));
    put32(fb->scroll, 0x444, game_va(0x669d50));
    scroll_close((struct game_scroll *)fb->scroll);
    button_member_end(fb->scroll + 0x15f8);
    button_member_end(fb->scroll + 0xaac);
    graphic_win_dtor((struct game_win *)fb->scroll);
    call0(W_DTOR, fb->widget);
    listbox_dtor(o + WIDGET + 0x28b4);
    dialog_dtor((struct game_dialog *)(o + WIDGET + 0x32cc));
    graphic_win_dtor((struct game_win *)(o + WIDGET + 0x28b4));
    put32(o, EDIT, game_va(0x66a038));
    put32(o, EDIT + 0x444, game_va(0x66a030));
    edit_close(edit(fb));
    time_dtor(&edit(fb)->timer);
    graphic_win_dtor(edit_win(fb));
    button_member_end(o + BUTTON_B);
    button_member_end(o + BUTTON_A);
    graphic_win_dtor(&fb->win);
}

__attribute__((unused)) static void *UI_THIS filebox_scalar_dtor(struct game_filebox *fb, int flags) {
    filebox_dtor(fb);
    if (flags & 1) game_free(fb);
    return fb;
}

__attribute__((unused)) static void *UI_THIS filebox_operator_delete(struct game_buffer *buf, int flags) {
    return filebox_scalar_dtor((struct game_filebox *)((uint8_t *)buf - offsetof(struct game_filebox, buf)), flags);
}

// ---- Setting up and running --------------------------------------------------------------------------------

// The window placed and drawn (its frames), the file widget set up over the layout, and the looks of the list, the name line
// and the buttons.
static void UI_THIS filebox_init(struct game_filebox *fb) {
    struct game_buffer scratch;
    buffer_ctor(&scratch);
    int vis = win_is_visible(console_win());
    struct filebox_place p;
    filebox_place(vis, word(SCREEN_W), word(SCREEN_H), word(PANEL_H), &p);
    graphic_win_init(&fb->win, p.x, p.y, p.w, p.h, NULL, 0x1001000, vis ? console_win() : NULL, NULL, NULL);
    graphic_win_fill(&fb->win, 9);

    struct ui_rect client = {fb->buf.full[0], fb->buf.full[1], fb->buf.full[2], fb->buf.full[3]}, outer, inner;
    filebox_frames(vis, client, &outer, &inner);
    buffer_box_sprite(&fb->buf, &outer.left, at(vis ? FRAME_CONSOLE : FRAME_PLAIN));
    buffer_box_sprite(&fb->buf, &inner.left, at(FRAME_INNER));

    struct filebox_layout lay;
    filebox_layout(vis, &lay);
    ((int(UI_THIS *)(void *, int, void *, void *))(uintptr_t)game_va(W_INIT))(fb->widget, 0, fb, &lay);

    // The list.
    uint8_t *dlg = list_dlg(fb);
    dialog_set_font((struct game_dialog *)dlg, at(FONT_LIST), 0, 0);
    dialog_set_text_color((struct game_dialog *)dlg, word(LIST_COLOR_A), word(LIST_COLOR_B), 1, 1);
    *field(list(fb), LB_COLOR) = word(LIST_COLOR);
    *field(dlg, DLG_ROW_HEIGHT) = 0x16;
    *field(dlg, DLG_COLUMNS) = 1;
    *field(dlg, DLG_ITEM_COUNT) = 0;
    *field(list(fb), LB_ITEM_DRAW) = (int32_t)game_va(ITEM_DRAW);
    *field(list(fb), LB_F2C) = 0;
    *field(list(fb), LB_F14) = -1;
    *field(dlg, DLG_FLAGS) &= ~4;
    redraw(list_win(fb));

    // The name line, which takes the keys.
    struct game_editbox *e = edit(fb);
    buffer_set_font(&e->buf, at(FONT_LIST), NULL, NULL, NULL);
    e->color = word(EDIT_COLOR);
    buffer_set_text_color(&e->buf, word(EDIT_TEXT_A), word(EDIT_TEXT_B), 1, 1);
    e->border_a = word(EDIT_BORDER);
    e->border_b = word(EDIT_BORDER);
    e->sel_text = word(EDIT_SEL_TEXT);
    e->sel_back = word(EDIT_BORDER);
    UI_VCALL(void(UI_THIS *)(void *, int), e, VT_FOCUS, 1);
    redraw(e);

    // The two buttons, each drawn twice.
    static const uint32_t buttons[] = {BUTTON_A, BUTTON_B};
    for (int i = 0; i < 2; i++) {
        struct game_win *b = (struct game_win *)((uint8_t *)fb + buttons[i]);
        buffer_set_font((struct game_buffer *)((uint8_t *)b + 0x444), at(FONT_BUTTONS), NULL, NULL, NULL);
        redraw(b);
        redraw(b);
    }
    buffer_dtor(&scratch);
}

// A run: the title written in its frame, the box made the current one, and the widget's run of that kind.
static int run(struct game_filebox *fb, int label, uint32_t widget_run) {
    struct ui_rect client = {fb->buf.full[0], fb->buf.full[1], fb->buf.full[2], fb->buf.full[3]};
    struct ui_rect r = filebox_title_rect(win_is_visible(console_win()), client);
    buffer_box_sprite(&fb->buf, &r.left, at(FRAME_TITLE));
    buffer_set_text_color(&fb->buf, 0xa0, -1, 1, 1);
    buffer_set_font(&fb->buf, (struct font *)game_find_font(0xe, 1), NULL, NULL, NULL);
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, game_label(label));
    (*game_char_upper)(game_str_buffer);
    buffer_write_cent_l_7(&fb->buf, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
    put_word(CURRENT, (int32_t)(uintptr_t)fb);
    put_word(RUN_WORD_A, 0);
    put_word(RUN_WORD_B, 0);
    int result = call0(widget_run, fb->widget);
    put_word(RUN_WORD_A, 0xdc);
    put_word(RUN_WORD_B, 0x100dc);
    return result;
}

static int UI_THIS filebox_save_run(struct game_filebox *fb) { return run(fb, LABEL_SAVE, W_SAVE); }
static int UI_THIS filebox_load_run(struct game_filebox *fb) { return run(fb, LABEL_LOAD, W_LOAD); }

__attribute__((unused)) static void UI_THIS filebox_close(struct game_filebox *fb) { graphic_win_close(&fb->win); }

// ---- Showing and hiding ------------------------------------------------------------------------------------

// Over the main screen the box slides in, with its scroll bar when the list has one; elsewhere it is shown at once.
static void UI_THIS filebox_show(struct game_filebox *fb, int unused) {
    (void)unused;
    if (win_is_visible(&fb->win)) return;
    if (win_is_visible(console_win())) {
        game_slide_show(fb, 0);
        if (list_win(fb)->flags & WIN_F_SCROLLS) game_scroll_show(fb, scroll(fb));
        game_win_show(fb, 3);
    } else {
        game_win_show(fb, 2);
    }
    put_word(CURRENT, (int32_t)(uintptr_t)fb);
}

static void UI_THIS filebox_hide(struct game_filebox *fb) {
    if (!win_is_visible(&fb->win)) return;
    if (win_is_visible(console_win())) {
        if (list_win(fb)->flags & WIN_F_SCROLLS) game_scroll_hide(fb, scroll(fb));
        game_slide_hide(fb, 0);
    }
    put_word(CURRENT, 0);
    game_win_hide(fb);
}

// The list's scroll bar: set up beside the list (hidden), and shown at once when the box is showing.
static void *UI_THIS filebox_make_scroll(struct game_filebox *fb) {
    game_scroll_look_default();
    game_scroll_init(scroll(fb), 0x147, 0x15, 0x18, 0xd8, fb, (void *)-1, 1);
    UI_VCALL(void(UI_THIS *)(void *), scroll(fb), VT_HIDE);
    if (win_is_visible(&fb->win)) game_scroll_show(fb, scroll(fb));
    return scroll(fb);
}

__attribute__((unused)) static int UI_THIS filebox_hide_scroll(struct game_filebox *fb, void *bar) {
    if (win_is_visible(&fb->win)) game_scroll_hide(fb, bar);
    return 0;
}

// ---- Input -------------------------------------------------------------------------------------------------

// Page Up, Page Down, Up and Down move the list; every other key goes to the name line, as a key down and a key click.
static int UI_THIS filebox_on_key_click(struct game_filebox *fb, int a, int key) {
    switch (key) {
    case 0x21: case 0x22: case 0x26: case 0x28: return win_key_down_event(list_win(fb), key);
    default:
        win_key_down_event(edit_win(fb), key);
        return win_key_click_event(edit_win(fb), a, key);
    }
}

static int UI_THIS filebox_on_button_clicked(struct game_filebox *fb, int id) { return call1(W_BUTTON, fb->widget, id); }
static int UI_THIS filebox_on_choose(struct game_filebox *fb, int a) { return call1(W_CHOOSE, fb->widget, a); }

static int UI_THIS filebox_on_scrolled(struct game_filebox *fb, int a, int b) {
    return UI_VCALL(int(UI_THIS *)(void *, int, int), list_win(fb), VT_SCROLLED, a, b);
}
__attribute__((unused)) static int UI_THIS filebox_on_scrolling(struct game_filebox *fb, int a, int b) {
    return UI_VCALL(int(UI_THIS *)(void *, int, int), list_win(fb), VT_SCROLLING, a, b);
}

// A file chosen in the list: its name (the item at the list's chosen place) put in the name line, the whole of it selected
// from the start, and the line drawn (twice, as the original does).
static void UI_THIS filebox_on_select(struct game_filebox *fb, int unused) {
    (void)unused;
    uint8_t *dlg = list_dlg(fb);
    int forward, idx;
    int steps = filebox_seek(*field(dlg, DLG_SEL), *field(dlg, DLG_LIST_COUNT), &forward, &idx);
    if (steps >= 0) {
        struct game_dlist_node *n = *(struct game_dlist_node **)field(dlg, DLG_LIST_HEAD);
        for (int i = 0; i < steps; i++) n = forward ? n->next : n->prev;
        *(struct game_dlist_node **)field(dlg, DLG_LIST_CUR) = n;
        if (idx >= 0) *field(dlg, DLG_LIST_IDX) = idx;
    }
    char *name = NULL;
    if (*field(dlg, DLG_LIST_HEAD)) name = *(char **)((uint8_t *)(*(struct game_dlist_node **)field(dlg, DLG_LIST_CUR))->item + 4);
    struct game_editbox *e = edit(fb);
    edit_set_text(e, name);
    e->anchor = 0;
    e->caret = (int32_t)strlen(e->text);
    redraw(e);
    redraw(e);
}

// The list's item callback (the box's only function pointer the game is handed): while a box is set up, each row's background
// is tiled from one picture or, for the chosen row, another, before the widget's own drawing of the item.
static void UI_CDECL filebox_on_item_draw(struct game_win *win, int what, int pos, int x, int y, int h) {
    int32_t lb = *game_listbox_cur;
    if (!lb || !word(CURRENT)) return;
    uint8_t *l = (uint8_t *)(uintptr_t)lb;
    int sel = *field(l + (*(int32_t **)l)[2], DLG_SEL);
    struct game_buffer *back = *(struct game_buffer **)at(sel == pos ? ITEM_BACK_CHOSEN : ITEM_BACK);
    struct game_buffer *b = (struct game_buffer *)((uint8_t *)win + 0x444);
    buffer_tile(b, back, x, y, x, y, b->width, h);
    ((void(UI_CDECL *)(void *, int, int, int, int, int))(uintptr_t)game_va(W_ITEM_DRAW))(win, what, pos, x, y, h);
}

// ---- Hooks -------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec

// Each hooked function with the plant (a wrong value) that changed snaps of tests/scenes/filebox.scene.
static const struct hook filebox_hooks[] = {
    // The chosen row's background tiled from the other picture: every list.
    UI_HOOK(0x4072d0, filebox_on_item_draw, PROLOGUE, 0xa1, 0xe4, 0x8e, 0x9b, 0x00),  // ...; mov eax, [0x9b8ee4]
    // The window's vtable not set: the whole screen from the first snap.
    UI_HOOK(0x407350, filebox_ctor, PROLOGUE, 0x6a, 0xff, 0x68, 0x56, 0x0c, 0x65, 0x00),  // ...; push -1; push handler
    // The box 20 pixels to the right: every box.
    UI_HOOK(0x407410, filebox_init, PROLOGUE, 0x6a, 0xff, 0x68, 0x6b, 0x0c, 0x65, 0x00),
    // Not hooked: the plant (the window not closed) changed no snap; the box is already hidden when its callers close it.
    // UI_HOOK(0x407910, filebox_close, 0xe9, 0x2b, 0xd5, 0x1c, 0x00),  // jmp GraphicWin_close
    // The other run's title (LOAD in the save box, SAVE in the load box): the title.
    UI_HOOK(0x407920, filebox_save_run, PROLOGUE, 0x83, 0xec, 0x10),  // ...; sub esp, 0x10
    UI_HOOK(0x407a80, filebox_load_run, PROLOGUE, 0x83, 0xec, 0x10),
    // The scroll bar not shown with the box: the bar.
    UI_HOOK_CALL(0x407be0, filebox_show, 0x56, 0x8b, 0xf1, 0xe8, 0xa8, 0x02, 0x1f, 0x00),  // push esi; mov esi, ecx; call Win_is_visible
    // The window left shown: the box behind the load summary.
    UI_HOOK_CALL(0x407c60, filebox_hide, 0x56, 0x8b, 0xf1, 0xe8, 0x28, 0x02, 0x1f, 0x00),
    // OK and CANCEL swapped: CANCEL saves (the next save box's list and name).
    UI_HOOK(0x407cd0, filebox_on_button_clicked, PROLOGUE, 0x8b, 0x45, 0x08),
    // The widget's choose not called: every snap.
    UI_HOOK(0x407cf0, filebox_on_choose, PROLOGUE, 0x8b, 0x45, 0x08),
    // Every key sent to the name line: Down and Page Down no longer move the list.
    UI_HOOK(0x407d10, filebox_on_key_click, PROLOGUE, 0x56, 0x8b, 0x75, 0x0c),  // ...; push esi; mov esi, [ebp+12]
    // The name line's selection from its third character: the name line.
    UI_HOOK(0x407d90, filebox_on_select, 0x53, 0x8b, 0xd9, 0x56, 0x57),  // push ebx; mov ebx, ecx; push esi; push edi
    // NULL handed back (the bar at another place changed nothing: the list's layout places it): the list makes a bar of its own.
    UI_HOOK_CALL(0x407e80, filebox_make_scroll, 0x56, 0x57, 0x8b, 0xf9, 0xe8, 0xb7, 0x04, 0x18, 0x00),  // ...; call the scroll look
    // Not hooked: the plant (the bar not hidden) changed no snap; the list never gets short enough to drop its bar.
    // UI_HOOK_CALL(0x407ed0, filebox_hide_scroll, PROLOGUE, 0x56, 0x8b, 0xf1, 0xe8, 0xb5, 0xff, 0x1e, 0x00),
    // Nothing passed to the list: Page Down and Up no longer move it (and the wheel, in a scene of its own).
    UI_HOOK(0x4080e0, filebox_on_scrolled, PROLOGUE, 0x8b, 0x81, 0x80, 0x32, 0x00, 0x00),  // ...; mov eax, [ecx+0x3280]
    // Not hooked: reached only by dragging the scroll bar's thumb, which the scene leaves alone (see the header).
    // UI_HOOK(0x408110, filebox_on_scrolling, PROLOGUE, 0x8b, 0x81, 0x80, 0x32, 0x00, 0x00),
    // Not hooked (see the header): reached only by an exception's unwinding or a delete through slot 0.
    // UI_HOOK_CALL(0x408140, filebox_scalar_dtor, PROLOGUE, 0x56, 0x8b, 0xf1, 0xe8, 0x25, 0x00, 0x00, 0x00),
    // UI_HOOK(0x408170, filebox_dtor, PROLOGUE, 0x6a, 0xff, 0x68, 0x16, 0x0e, 0x65, 0x00),
    // UI_HOOK(0x408390, filebox_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),
};

struct hook_module filebox_module = {"filebox", filebox_hooks, UI_HOOK_COUNT(filebox_hooks), NULL, NULL, -1};

