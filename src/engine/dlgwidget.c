// The dialog widgets' set-up and events: the RadioButton's and CheckBox's attach, item, mouse and key handlers and
// their classes' pictures, BaseButton's init and its empty key handlers and right click, the Dialog's item, the
// SpriteBox's inits, attach, sprite, layout, item drawing, redraw, click and keys, and the EditGroup's attach and
// edit with the EditBox's init. The classes' layouts are in game.h; their other functions are in button.c,
// dialog.c and edit.c.
//
// A RadioButton, CheckBox, SpriteBox and EditGroup hold a Win (with its Buffer at 0x444) and a Dialog as virtual bases:
// the object's first word points to its vbtable, whose entry at 0x4 is where the Win is and at 0x8 where the Dialog
// is. The attach functions are the Dialog part's (a popup's widget dispatcher, 0x612970, calls them on it), the
// handlers the Win part's, so `this` is the object plus a fixed offset (RadioButton 0xa30 and 0x18, CheckBox 0xa34
// and 0x1c, SpriteBox and EditGroup 0xaa4 and 0x8c). The original reaches every field by adding the vbtable's
// offset to `this` and then a displacement that makes up for it; this code finds the object first and adds the
// vbtable's offset to it, which reaches the same memory.
//
// Fields of the Dialog part (DF): 0x20 flags (1: the height is asked for, 2: the width, 4: tell the parent of a
// RadioButton click, 0x1000: the EditGroup's boxes are masked), 0x24 and 0x28 where the widget is in its parent, 0x2c
// and 0x30 the size asked for, 0x34 the picture's width, 0x40 the margin, 0x44 the gap, 0x50 the most rows; worked
// out by the layout: 0x54 columns, 0x58 rows, 0x5c and 0x60 the window's size, 0x64 and 0x68 an item's; 0x6c, 0xac,
// 0xb0 and 0xb4 the EditBoxes' text colour and frame; 0x70 to 0x78 the Fonts, 0x7c to 0xa8 the text colours; 0xbc the
// label list (a StringStruct, its pending text at 0xd8); 0xec the selection (a CheckBox's mask of checked items) and
// 0xf0 the item under the mouse. A RadioButton's own fields: the pictures at 0x4 and 0x8, its function at 0xc (told
// of a new selection) and 0x10 (a double click); a CheckBox's: the cursor at 0x4, the function told of a change at
// 0x8 and of a double click at 0xc, the pictures at 0x10 and 0x14. A SpriteBox's: the frame's colour at 0x4 (0 for
// none) and its second colour at 0x8, the Spot list at 0x10, the scale at 0x1c over 0x20, the sprite list at 0x24 (a
// StringStruct whose items hold the sprite at 0x4; its pending item at 0x40), the widest and tallest sprite at 0x54
// and 0x58, the widest label at 0x5c, the line height at 0x60, a drawing function at 0x64 and the mouse functions
// from 0x68 (the click's at 0x68).
//
// No shadow checks: the shadow entry is each function itself (as src/ui/ui.h's UI_HOOK), and on and shadow mode run
// the same code. These functions build windows, allocate (Edit boxes, label copies, list nodes), draw, or call a
// screen's function and the parent's handlers; they run from the message pump and from screens' set-up, never
// inside a check (popups are held while state is protected, and quiet.c's hold on SpriteBox_sprite is chained in
// front of the hook here). They are checked by scenes: dlgwidget (the Preferences window's CheckBoxes by mouse and
// key, the riot popup's RadioButtons by key and mouse, the small unit pick's SpriteBox by key), popups_front (the
// SpriteBox's click), console_dialogs (the landmark name popups' EditGroup) and scened_diplo (the scenario editor's
// CheckBoxes), with popups, the preferences scenes, socialwin, designwin_open and first_turn kept matching.
//
// BaseButton's empty key handlers (0x6077f0, 0x607800, 0x607810: `xor eax, eax; ret n`, vtable slots no scene's button
// gets a key through) are hooked and checked by widget_life.scene, which calls them on a stand-in button. The RadioButton's
// and CheckBox's class pictures (0x60e4d0, 0x60fc60, run at start; the scenes' radio and check boxes show other
// pictures) and the classes' close_class (0x60e5d0, 0x60fd60, run at exit) are hooked and checked by class_life.scene,
// which closes the four pictures, cuts them again and hashes them in between (`host class_life`).
//
// Left to the original, and why:
//  - the vtable thunks that step `this` back from a derived class's part (0x60fe40..0x60fef0, 0x611820..0x611930,
//    the first instructions of 0x60fd80 and 0x6117d0): their targets are hooked, so the game's calls reach Chiron's
//    code through them; a thunk itself only subtracts.
//  - stubs shorter than a 5-byte jump: SpriteBox's on_mouse_move and on_mouse_leave (0x611040, 0x611050, `ret 8`)
//    and 0x612960 (a lone `ret`).
//  - the CheckBox's and SpriteBox's deleting destructors (0x60fd90, 0x6117e0) and the sprite list's destructor and
//    remove_all (0x6116e0, 0x611730): they free heap memory, and nothing a scene can see shows a mistake there.
//  - SpriteBox_init_2 and init_3 (0x610440, 0x610480): no caller in the game.
// Since hooked in smallfn.c and checked by its sweep: the thunks, the deleting destructors and the sprite list's
// (0x60fd90, 0x6117e0, 0x6116e0, 0x611730), SpriteBox_init and its overloads (0x610420..0x610510), BaseButton's right
// click (0x607a00) and CheckBox_close (0x60e7c0); the notes below say why no scene caught them.
// Written here but not hooked, since no planted mistake in them showed in a scene (their table lines are commented
// out; hook one again only with a scene that catches a plant in it):
//  - BaseButton's right click (0x607a00): a vtable slot of four classes, reached in none of the scenes above (a right
//    click that skipped the bubble changed nothing in socialwin's right clicks).
//  - SpriteBox_init (0x610420): a popup group's set-up calls it, but the group writes over all it sets before the box
//    is drawn (skipping it, or setting a size and flags, changed nothing).
//  - SpriteBox_init_4 (0x6104b0): its group set-up (0x6136b0) never ran in a scene; init_5 and init_6 (0x6104d0,
//    0x610510): their only callers (0x613530, 0x613610) have none.
//  - EditBox_init_font (0x615180): no caller in the game.
//  - CheckBox_close (0x60e7c0): a popup group's set-up and the scenario editor's diplomacy window call it, but the
//    window sets the pictures again at once and no scene shows the cursor it resets (a wrong picture or cursor changed
//    nothing).
//
// Differences from OpenSMACX and Thinker: neither lays these classes out. Quirks kept: the RadioButton's and
// CheckBox's Left key moves a column on and Right a column back; the CheckBox's key handler draws the cursor's item
// without the focus frame before it knows the key, so a key it doesn't take still redraws it; the CheckBox's attach
// goes on when its layout fails (the RadioButton's stops); the SpriteBox's mouse functions get an id that is the x
// coordinate when the Spot list sets none.
#include "dlgwidget.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../ui/ui.h"
#include "bufimg.h"
#include "bufobj.h"
#include "buffer.h"
#include "button.h"
#include "dialog.h"
#include "edit.h"
#include "game.h"
#include "hooks.h"
#include "menu.h"
#include "sprite.h"
#include "strlist.h"
#include "text.h"
#include "win.h"

// button.c's timer callback (shows the bubble text).
void __attribute__((thiscall)) button_timer_callback(struct game_button *b, int which);
// dialog.c's Dialog inits.
int DLG_THIS dialog_init_4(struct game_dialog *d, int size);
int DLG_THIS dialog_init_5(struct game_dialog *d, int x, int y, int w, int h, void *ext);
int DLG_THIS dialog_init_6(struct game_dialog *d, const int32_t *r, void *ext);
int DLG_THIS dialog_init_7(struct game_dialog *d, void *ext);

#define GAME_FN(type, addr) ((type)(uintptr_t)game_va(addr))
#define THIS_FN(ret, addr, ...) GAME_FN(ret(UI_THIS *)(__VA_ARGS__), addr)

// A field of the Dialog part, by offset.
#define DF(d, off) (*(int32_t *)((uint8_t *)(d) + (off)))
// A field of the object, by offset.
#define OF(o, off) (*(int32_t *)((uint8_t *)(o) + (off)))

enum {
    VT_DELETE = 0x0,      // the deleting destructor (flag)
    VT_SHOW = 0x4,        // a window: shown (0) — what a new window is given after its set-up
    VT_BUTTON_CLICK = 0xb0,  // the parent: a button (here a RadioButton, -1) was clicked
    VT_REDRAW = 0xf8,
    VT_FLIP = 0xfc,       // a window: its Buffer copied to the screen
    VT_CLOSE = 0x168,     // a window: closed before its init
};
static void vcall0(void *o, int slot) { UI_VCALL(void(UI_THIS *)(void *), o, slot); }
static void vcall1(void *o, int slot, int a) { UI_VCALL(void(UI_THIS *)(void *, int), o, slot, a); }

static int32_t *vbt(void *o) { return *(int32_t **)o; }
static struct game_win *obj_win(void *o) { return (struct game_win *)((uint8_t *)o + vbt(o)[1]); }
static uint8_t *obj_dlg(void *o) { return (uint8_t *)o + vbt(o)[2]; }
static struct game_buffer *win_buffer(void *w) { return (struct game_buffer *)((uint8_t *)w + 0x444); }
static struct game_strlist *dlg_labels(uint8_t *d) { return (struct game_strlist *)(d + 0xbc); }
static uint32_t bit(int pos) { return 1u << (pos & 31); }

// The item at a list's cursor (NULL with no list or no cursor); its field at 0x4 is a text or a sprite.
static void *cur_field4(struct game_strlist *l) {
    if (!l->cur) return NULL;
    return *(void **)((uint8_t *)l->cur->item + 4);
}
static int cur_lines(struct game_strlist *l) {
    if (!l->cur) return 0;
    return *(int32_t *)((uint8_t *)l->cur->item + 8);
}

// The Dialog part's text colours and Fonts given to the Buffer (button.c's dlg_text_setup, with a game_dlg).
static void text_setup(struct game_buffer *buf, uint8_t *d) { dlg_text_setup(buf, (struct game_dlg *)d); }

// ---- Pure parts --------------------------------------------------------------------------------------------------

int dw_radio_key(int key, int sel, int rows, int count, int *out) {
    switch (key) {
    case 0x25: case 0x64:  // Left: a column on
        sel += rows;
        if (sel >= count) sel -= rows;
        break;
    case 0x26: case 0x68:  // Up
        sel--;
        if (sel <= 0) sel = 0;
        break;
    case 0x27: case 0x66:  // Right: a column back
        sel -= rows;
        if (sel < 0) sel += rows;
        break;
    case 0x28: case 0x62:  // Down
        sel++;
        if (sel >= count - 1) sel = count - 1;
        break;
    default: return 0;
    }
    *out = sel;
    return 1;
}

int dw_checkbox_key(int key, int sel, int rows, int count, int *out, int *toggle) {
    *toggle = 0;
    if (key == 0x20) {
        *toggle = 1;
        *out = sel;
        return 1;
    }
    return dw_radio_key(key, sel, rows, count, out);
}

int dw_sprite_box_key(int key, int sel, int rows, int cols, int count, int *out, int *moved) {
    *moved = 0;
    *out = sel;
    switch (key) {
    case 0x25: case 0x64:  // Left: a column back
        if (cols == 1 || sel < rows) return 1;
        *out = sel - rows;
        break;
    case 0x26: case 0x68:  // Up
        if (sel == 0) return 1;
        *out = sel - 1;
        break;
    case 0x27: case 0x66:  // Right: a column on, if there is an item there
        if (cols == 1 || sel >= (cols - 1) * rows || sel + rows > count - 1) return 1;
        *out = sel + rows;
        break;
    case 0x28: case 0x62:  // Down
        if (sel == count - 1) return 1;
        *out = sel + 1;
        break;
    default: return 0;
    }
    *moved = 1;
    return 1;
}

// ---- Attach: the widget becomes a child window ---------------------------------------------------------------------

// What the attach functions share: the place in the parent, the window (a child window that is not drawn on its own
// unless the parent's flag 0x1000 says so), and the Buffer's text colours and Fonts from the Dialog part.
static int widget_window(void *o, struct game_win *parent, int x, int y, uint32_t flags) {
    uint8_t *d = obj_dlg(o);
    DF(d, 0x24) = x;
    DF(d, 0x28) = y;
    if (!(parent->flags & 0x1000)) flags |= 0x100000;
    int r = graphic_win_init(obj_win(o), x, y, DF(d, 0x5c), DF(d, 0x60), NULL, flags, parent, NULL, NULL);
    if (r) return r;
    text_setup(win_buffer(obj_win(o)), d);
    return 0;
}

// The RadioButton's: 3 without a parent, 7 before the game has a window; the layout's error stops it.
int DW_THIS radio_attach(uint8_t *dlg, struct game_win *parent, int x, int y, uint32_t flags) {
    if (!parent) return 3;
    if (!*game_win_hwnd) return 7;
    uint8_t *rb = dlg - 0xa30;
    int r = radio_calculate_dimensions(rb);
    if (r) return r;
    return widget_window(rb, parent, x, y, flags);
}

// The CheckBox's: the same, but the layout's answer is not looked at.
int DW_THIS checkbox_attach(uint8_t *dlg, struct game_win *parent, int x, int y, uint32_t flags) {
    if (!parent) return 3;
    if (!*game_win_hwnd) return 7;
    uint8_t *ck = dlg - 0xa34;
    checkbox_calculate_dimensions(ck);
    return widget_window(ck, parent, x, y, flags);
}

// The SpriteBox's: the layout (its answer not looked at), the window, then a Spot for every sprite in the grid the
// layout made (a column of rows, each cell the item's width and height, the sprite part centred in a line), and the
// Buffer's text colours and Fonts.
int DW_THIS sprite_box_attach(uint8_t *dlg, struct game_win *parent, int x, int y, uint32_t flags) {
    if (!parent) return 3;
    if (!*game_win_hwnd) return 7;
    uint8_t *sb = dlg - 0xaa4;
    sprite_box_calculate_dimensions(sb);
    uint8_t *d = obj_dlg(sb);
    DF(d, 0x24) = x;
    DF(d, 0x28) = y;
    if (!(parent->flags & 0x1000)) flags |= 0x100000;
    int r = graphic_win_init(obj_win(sb), x, y, DF(d, 0x5c), DF(d, 0x60), NULL, flags, parent, NULL, NULL);
    if (r) return r;
    struct game_spot *spot = (struct game_spot *)(sb + 0x10);
    struct game_strlist *l = (struct game_strlist *)(sb + 0x24);
    spot_init(spot, l->count);
    // The first column's cells are the item's height below a top that centres the tallest sprite; the later columns
    // start from the same top but end at the tallest sprite's height (the original resets them so).
    int top = abs(DF(d, 0x68) - OF(sb, 0x58)) >> 1, bottom = DF(d, 0x68) + top;
    int left = 0, right = OF(sb, 0x54);
    strlist_seek_pos(l, -1);
    for (int col = 0; col < DF(d, 0x54); col++) {
        for (int row = 0; row < DF(d, 0x58); row++) {
            int id = 0;
            if (l->head) {
                strlist_next_entry(l);
                id = l->cur->id;
            }
            spot_add(spot, id, 0, left, top, right - left, bottom - top);
            top += DF(d, 0x68);
            bottom += DF(d, 0x68);
            if (l->idx == l->count - 1) break;
        }
        if (l->idx == l->count - 1) break;
        top = abs(DF(d, 0x68) - OF(sb, 0x58)) >> 1;
        bottom = OF(sb, 0x58);
        int step = DF(d, 0x44) + DF(d, 0x64);
        left += step;
        right += step;
    }
    text_setup(win_buffer(obj_win(sb)), d);
    return 0;
}

// ---- RadioButton: the mouse and keys ------------------------------------------------------------------------------

// The row under y: the labels are walked from the first, each taking the taller of its lines and the item's cell, until
// y is used up or the last is reached. The list's cursor is left at the row.
static int radio_row(uint8_t *rb, int y) {
    uint8_t *d = obj_dlg(rb);
    struct game_strlist *l = dlg_labels(d);
    struct game_buffer *buf = win_buffer(obj_win(rb));
    strlist_seek_pos(l, -1);
    for (int first = 1; y > 0; first = 0) {
        if (!first && l->idx == l->count - 1) return -1;
        strlist_next_entry(l);
        int tall = buffer_text_line_height(buf) * cur_lines(l);
        int cell = DF(d, 0x68) + DF(d, 0x44);
        y -= cell > tall ? cell : tall;
    }
    return l->idx;
}

// A click: the item under the mouse becomes the selection (its function told, the old and new items drawn, the window
// marked changed); with flag 4 the parent hears of a click (id -1), also when the item was already selected. A click
// below the last row does nothing.
void DW_THIS radio_on_left_down(uint8_t *w, int x, int y) {
    uint8_t *rb = w - 0x18, *d = obj_dlg(rb);
    struct game_win *win = obj_win(rb);
    *game_win_cur = win->parent;
    int row = radio_row(rb, y);
    if (row < 0) return;
    int pos = x / (DF(d, 0x44) + DF(d, 0x64)) * DF(d, 0x58) + row;
    if (DF(d, 0xec) != pos) {
        radio_draw_item(rb, DF(d, 0xec), 0);
        DF(d, 0xec) = pos;
        void (*fn)(int) = *(void (**)(int))(rb + 0xc);
        if (fn) fn(DF(d, 0xec));
        radio_draw_item(rb, pos, 1);
        DF(d, 0xf0) = -1;
        graphic_win_soft_update_2(win);
    }
    if ((DF(d, 0x20) & 4) && win->parent) vcall1(win->parent, VT_BUTTON_CLICK, -1);
}

// The mouse moved: the item under it is the hover, unless it is the selection (then none); redrawn when it changed.
void DW_THIS radio_on_mouse_move(uint8_t *w, int x, int y) {
    uint8_t *rb = w - 0x18, *d = obj_dlg(rb);
    int row = radio_row(rb, y);
    if (row < 0) return;
    int pos = x / (DF(d, 0x64) + DF(d, 0x44)) * DF(d, 0x58) + row;
    if (pos == DF(d, 0xec)) {
        if (DF(d, 0xf0) == -1) return;
        pos = -1;
    }
    DF(d, 0xf0) = pos;
    vcall0(obj_win(rb), VT_REDRAW);
}

// The arrows (and the number pad's): the selection moves, its function is told, the old and new items are drawn.
// Answers whether the key was taken.
int DW_THIS radio_on_key_down(uint8_t *w, int key) {
    uint8_t *rb = w - 0x18, *d = obj_dlg(rb);
    struct game_win *win = obj_win(rb);
    *game_win_cur = win->parent;
    int old = DF(d, 0xec), sel;
    if (!dw_radio_key(key, old, DF(d, 0x58), DF(d, 0xcc), &sel)) return 0;
    DF(d, 0xec) = sel;
    DF(d, 0xf0) = -1;
    radio_draw_item(rb, old, 0);
    void (*fn)(int) = *(void (**)(int))(rb + 0xc);
    if (fn) fn(DF(d, 0xec));
    radio_draw_item(rb, DF(d, 0xec), 1);
    graphic_win_soft_update_2(win);
    return 1;
}

// ---- CheckBox: items, the mouse and keys --------------------------------------------------------------------------

// The fields a new CheckBox takes, then the Dialog and the Win closed.
void DW_THIS checkbox_close(uint8_t *o) {
    OF(o, 4) = 0, OF(o, 8) = 0, OF(o, 0xc) = 0;
    OF(o, 0x14) = *(int32_t *)game_at(0x697108);
    OF(o, 0x10) = *(int32_t *)game_at(0x697104);
    dialog_close((struct game_dialog *)obj_dlg(o));
    graphic_win_close(obj_win(o));
}

// An item: its bit (the item's position, the count so far) set or cleared, and the label added with the id. 3 without
// a label, 4 if the list couldn't take it.
int DW_THIS checkbox_item(uint8_t *o, char *text, int id, int checked) {
    if (!text) return 3;
    uint8_t *d = obj_dlg(o);
    if (checked) DF(d, 0xec) |= bit(DF(d, 0xcc));
    else DF(d, 0xec) &= ~bit(DF(d, 0xcc));
    DF(d, 0xd8) = (int32_t)(intptr_t)text;
    DF(d, 0xdc) = 0;
    DF(d, 0xe0) = 0;
    return strlist_add(dlg_labels(d), id) ? 4 : 0;
}

// A click: the item in the grid cell under the mouse is flipped; the cursor moves to it (the old cursor's item drawn
// without the frame), the function is told of the mask, and the item is drawn with the frame.
void DW_THIS checkbox_on_left_down(uint8_t *w, int x, int y) {
    uint8_t *ck = w - 0x1c, *d = obj_dlg(ck);
    struct game_win *win = obj_win(ck);
    struct game_dlg *dl = (struct game_dlg *)d;
    struct game_strlist *l = dlg_labels(d);
    *game_win_cur = win->parent;
    int gap = DF(d, 0x44);
    int pos = x / (DF(d, 0x64) + gap) * DF(d, 0x58) + y / (DF(d, 0x68) + gap);
    int id = dialog_pos_to_id(dl, pos);
    strlist_seek_id(l, id);
    if (DF(d, 0xec) & bit(l->idx)) {
        strlist_seek_id(l, id);
        DF(d, 0xec) &= ~bit(l->idx);
    } else {
        checkbox_set_state_id(ck, id, 1);
    }
    if (dialog_pos_to_id(dl, OF(ck, 4)) != id) {
        int cur = OF(ck, 4);
        checkbox_draw_item(ck, cur, DF(d, 0xec) & bit(cur), 0);
        OF(ck, 4) = dialog_id_to_pos(dl, id);
    }
    void (*fn)(int) = *(void (**)(int))(ck + 8);
    if (fn) fn(DF(d, 0xec));
    strlist_seek_id(l, id);
    int on = DF(d, 0xec) & bit(l->idx);
    checkbox_draw_item(ck, dialog_id_to_pos(dl, id), on, 1);
    graphic_win_soft_update_2(win);
}

// Space flips the cursor's item; the arrows move the cursor. The cursor's item is drawn without the frame first,
// whatever the key; with a key the box takes, the function is told of the mask and the item is drawn with the frame.
int DW_THIS checkbox_on_key_down(uint8_t *w, int key) {
    uint8_t *ck = w - 0x1c, *d = obj_dlg(ck);
    struct game_win *win = obj_win(ck);
    *game_win_cur = win->parent;
    int cur = OF(ck, 4);
    checkbox_draw_item(ck, cur, DF(d, 0xec) & bit(cur), 0);
    int sel, toggle;
    if (!dw_checkbox_key(key, cur, DF(d, 0x58), DF(d, 0xcc), &sel, &toggle)) return 0;
    if (toggle) DF(d, 0xec) ^= bit(cur);
    OF(ck, 4) = sel;
    void (*fn)(int) = *(void (**)(int))(ck + 8);
    if (fn) fn(DF(d, 0xec));
    cur = OF(ck, 4);
    checkbox_draw_item(ck, cur, DF(d, 0xec) & bit(cur), 1);
    graphic_win_soft_update_2(win);
    return 1;
}

// ---- The classes' pictures ----------------------------------------------------------------------------------------

// Both classes cut their two 32x32 pictures (unchecked and checked) from a picture file at start: the file is read
// into a Buffer on the stack (colours 10 to 245 of its palette), the sprites cut with key 0x109 at x 1 and 0x22.
static int class_pictures(uint32_t file, int y, uint32_t off, uint32_t on) {
    struct game_buffer buf;
    buffer_ctor(&buf);
    buffer_init(&buf, 0x20, 0x20, 0, NULL);
    int r = buffer_load_pcx(&buf, (const char *)game_at(file), NULL, 10, 0xec);
    if (!r) {
        sprite_extract_2((struct game_sprite *)game_at(off), &buf, 0x109, 1, y, 0x20, 0x20, NULL);
        sprite_extract_2((struct game_sprite *)game_at(on), &buf, 0x109, 0x22, y, 0x20, 0x20, NULL);
    }
    buffer_dtor(&buf);
    return r;
}
int radio_init_class(void) { return class_pictures(0x6970f8, 0x23, 0x9b8ef8, 0x9b8f28); }
// The classes' close_class (0x60e5d0, 0x60fd60): both pictures closed (the second first), by the Sprite's game address.
static void close_pictures(uint32_t a, uint32_t b) {
    ((void(DW_THIS *)(void *))game_at(0x5e3820))(game_at(a));
    ((void(DW_THIS *)(void *))game_at(0x5e3820))(game_at(b));
}
static void __attribute__((cdecl)) radio_close_class(void) { close_pictures(0x9b8f28, 0x9b8ef8); }
static void __attribute__((cdecl)) checkbox_close_class(void) { close_pictures(0x9b8f60, 0x9b8f90); }
int checkbox_init_class(void) { return class_pictures(0x69710c, 0x44, 0x9b8f60, 0x9b8f90); }

// ---- BaseButton and the Dialog ------------------------------------------------------------------------------------

// A button's set-up: the window closed (slot 0x168), the name copied onto the game's heap, a child window (flags
// 0x1000320, and 0x8000 if it is see-through), the id, the Buffer's text colours and Fonts from the defaults the
// set_def functions keep, and the window's slot 4 with 0. 3 without a parent, 4 if the name couldn't be copied.
int DW_THIS base_button_init(struct game_button *b, const char *name, int id, int x, int y, int w, int h, struct game_win *parent,
                            int see_through) {
    vcall0(b, VT_CLOSE);
    if (!parent) return 3;
    if (name) {
        char *copy = game_mem_get(strlen(name) + 1);
        b->name = copy;
        if (!copy) return 4;
        copy[0] = 0;
        strcpy(copy, name);
    }
    uint32_t flags = (see_through ? 0x8000 : 0) | 0x1000320;
    int r = graphic_win_init(&b->win, x, y, w, h, NULL, flags, parent, NULL, NULL);
    if (r) return r;
    b->id = id;
    struct game_button_defaults *df = game_button_defaults;
    buffer_set_text_color(&b->buf, df->text[0][0], df->text[1][0], df->text[2][0], df->text[3][0]);
    buffer_set_text_color2(&b->buf, df->text[0][1], df->text[1][1], df->text[2][1], df->text[3][1]);
    buffer_set_text_color3(&b->buf, df->text[0][2], df->text[1][2], df->text[2][2], df->text[3][2]);
    buffer_set_font(&b->buf, game_button_fonts->def, game_button_fonts->def_a, game_button_fonts->def_b, NULL);
    vcall1(b, VT_SHOW, 0);
    return 0;
}

// A button takes no keys.
int DW_THIS base_button_on_key_click(struct game_button *b, int key, int a) { return (void)b, (void)key, (void)a, 0; }
int DW_THIS base_button_on_key_down(struct game_button *b, int key) { return (void)b, (void)key, 0; }
int DW_THIS base_button_on_key_up(struct game_button *b, int key) { return (void)b, (void)key, 0; }

// A right click shows the bubble text at once, if the button has one.
void DW_THIS base_button_on_right_click(struct game_button *b, int x, int y) {
    (void)x, (void)y;
    if (b->bubble) button_timer_callback(b, 0);
}

// An item of a Dialog's list: the text with a line count of 1, added with the id. 3 without a text; otherwise the
// list's answer.
int DW_THIS dialog_item(struct game_dialog *d, char *text, int id) {
    if (!text) return 3;
    uint8_t *l = (uint8_t *)d + 0xbc;
    *(char **)(l + 0x1c) = text;
    *(int32_t *)(l + 0x20) = 0;
    *(int32_t *)(l + 0x24) = 1;
    return strlist_add((struct game_strlist *)l, id);
}

// ---- SpriteBox ------------------------------------------------------------------------------------------------------

// The inits: the box closed, then the Dialog part's init (with a data size, or a block of the caller's).
int DW_THIS sprite_box_init(uint8_t *sb, int size) {
    sprite_box_close(sb);
    return dialog_init_4((struct game_dialog *)obj_dlg(sb), size);
}
int DW_THIS sprite_box_init_4(uint8_t *sb, void *ext) {
    sprite_box_close(sb);
    return dialog_init_7((struct game_dialog *)obj_dlg(sb), ext);
}
int DW_THIS sprite_box_init_5(uint8_t *sb, int x, int y, int w, int h, void *ext) {
    sprite_box_close(sb);
    return dialog_init_5((struct game_dialog *)obj_dlg(sb), x, y, w, h, ext);
}
int DW_THIS sprite_box_init_6(uint8_t *sb, const int32_t *r, void *ext) {
    sprite_box_close(sb);
    return dialog_init_6((struct game_dialog *)obj_dlg(sb), r, ext);
}

// A sprite with its label and id: into the sprite list, and the label (if any) into the Dialog's list. 3 without a
// sprite, 4 if a list couldn't take it.
int DW_THIS sprite_box_sprite(uint8_t *sb, struct game_sprite *sprite, char *text, int id) {
    if (!sprite) return 3;
    uint8_t *l = sb + 0x24;
    *(struct game_sprite **)(l + 0x1c) = sprite;
    *(int32_t *)(l + 0x20) = 0;
    *(int32_t *)(l + 0x24) = 0;
    if (THIS_FN(int, 0x402550, void *, int)(l, id)) return 4;
    if (text) {
        uint8_t *d = obj_dlg(sb);
        DF(d, 0xd8) = (int32_t)(intptr_t)text;
        DF(d, 0xdc) = 0;
        DF(d, 0xe0) = 0;
        if (strlist_add(dlg_labels(d), id)) return 4;
    }
    return 0;
}

// The layout: the widest and tallest sprite (scaled) and the widest label give an item's width (the sprite, the label
// and two margins) and height (the taller of the sprite and a line, and the gap); the rows are the most rows asked for
// (or the count), the columns as many as the items need, each unless the height or width is asked for. 7 with no
// sprites.
int DW_THIS sprite_box_calculate_dimensions(uint8_t *sb) {
    struct game_strlist *sl = (struct game_strlist *)(sb + 0x24);
    if (!sl->count) return 7;
    uint8_t *d = obj_dlg(sb);
    struct game_strlist *tl = dlg_labels(d);
    struct game_buffer *buf = win_buffer(obj_win(sb));
    text_setup(buf, d);
    OF(sb, 0x5c) = 0, OF(sb, 0x54) = 0, OF(sb, 0x58) = 0;
    for (int n = sl->count; n > 0; n--) {
        strlist_next_entry(sl);
        struct game_sprite *s = cur_field4(sl);
        strlist_next_entry(tl);
        const char *text = cur_field4(tl);
        int w = s->full_w * OF(sb, 0x1c) / OF(sb, 0x20);
        if (OF(sb, 0x54) > w) w = OF(sb, 0x54);
        OF(sb, 0x54) = w;
        int h = s->full_h * OF(sb, 0x1c) / OF(sb, 0x20);
        if (OF(sb, 0x58) > h) h = OF(sb, 0x58);
        OF(sb, 0x58) = h;
        int tw = buffer_text_width(buf, text);
        if (OF(sb, 0x5c) > tw) tw = OF(sb, 0x5c);
        OF(sb, 0x5c) = tw;
    }
    int lh = buffer_text_line_height(buf);
    OF(sb, 0x60) = lh;
    DF(d, 0x68) = DF(d, 0x44) + (lh > OF(sb, 0x58) ? lh : OF(sb, 0x58));
    DF(d, 0x64) = OF(sb, 0x5c) + 2 * DF(d, 0x40) + OF(sb, 0x54);
    DF(d, 0x58) = sl->count < DF(d, 0x50) ? sl->count : DF(d, 0x50);
    if ((DF(d, 0x20) & 1) && DF(d, 0x30)) {
        DF(d, 0x58) = DF(d, 0x30) / DF(d, 0x68);
        DF(d, 0x60) = DF(d, 0x30);
    } else {
        DF(d, 0x60) = DF(d, 0x68) * DF(d, 0x58) + DF(d, 0x44);
    }
    if ((DF(d, 0x20) & 2) && DF(d, 0x2c)) {
        DF(d, 0x54) = DF(d, 0x2c) / DF(d, 0x64);
        DF(d, 0x5c) = DF(d, 0x2c);
    } else {
        DF(d, 0x54) = (DF(d, 0x58) + sl->count - 1) / DF(d, 0x58);
        int w = (DF(d, 0x64) + DF(d, 0x44)) * DF(d, 0x54) - DF(d, 0x44);
        DF(d, 0x5c) = DF(d, 0x2c) > w ? DF(d, 0x2c) : w;
    }
    return 0;
}

// Item `pos`: its cell taken from the parent's Buffer, the sprite centred in the sprite part (scaled; or drawn by the
// box's function, with the scale in the globals 0x696d18 and 0x696d1c, after which the Buffer's text colours and Fonts
// are set again), a frame round the sprite if it is the selection and the box has a frame colour, and the label to its
// right. Nothing without a parent, or for a position past either list.
void DW_THIS sprite_box_draw_item(uint8_t *sb, int pos) {
    struct game_win *win = obj_win(sb);
    struct game_win *parent = win->parent;
    if (!parent) return;
    uint8_t *d = obj_dlg(sb);
    int rows = DF(d, 0x58), col = pos / rows;
    int x = (DF(d, 0x64) + DF(d, 0x44)) * col;
    int y = (pos - rows * col) * DF(d, 0x68) + (DF(d, 0x44) >> 1);
    struct game_strlist *sl = (struct game_strlist *)(sb + 0x24), *tl = dlg_labels(d);
    if (!strlist_seek_pos(sl, pos)) return;
    if (!strlist_seek_pos(tl, pos)) return;
    int32_t r[4] = {OF(sb, 0x54) + x + 4, y, DF(d, 0x64) + x, DF(d, 0x68) + y};
    struct game_buffer *buf = win_buffer(win);
    buffer_copy_full(win_buffer(parent), buf, DF(d, 0x24) + x, DF(d, 0x28) + y, x, y, DF(d, 0x64), DF(d, 0x68));
    int num = OF(sb, 0x1c), den = OF(sb, 0x20);
    struct game_sprite *s = sl->head ? cur_field4(sl) : NULL;
    y += (DF(d, 0x68) - s->full_h * num / den) / 2;
    s = sl->head ? cur_field4(sl) : NULL;
    x += (OF(sb, 0x54) - s->full_w * num / den) / 2;
    void (*draw)(struct game_sprite *, struct game_win *, int, int, int) = *(void **)(sb + 0x64);
    if (!draw) {
        s = sl->head ? cur_field4(sl) : NULL;
        sprite_draw_2(s, buf, s->key, x, y, num, den);
    } else {
        *(int32_t *)game_at(0x696d18) = num;
        *(int32_t *)game_at(0x696d1c) = den;
        int id = sl->head ? sl->cur->id : 0;
        draw(sl->head ? cur_field4(sl) : NULL, win, id, x, y);
        text_setup(buf, d);
    }
    if (DF(d, 0xec) == pos && OF(sb, 4)) {
        s = sl->head ? cur_field4(sl) : NULL;
        int y1 = y + 1;
        buffer_box(buf, x, y1, s->full_w * OF(sb, 0x1c) / OF(sb, 0x20) + x - 1, DF(d, 0x68) + y1 - 3, OF(sb, 8), OF(sb, 8));
    }
    const char *text = tl->head ? cur_field4(tl) : NULL;
    if (text) buffer_write_l_4(buf, text, r, (int)strlen(text));
}

// The redraw (the Win's slot): the box's place copied from the parent's Buffer, then every item.
void DW_THIS sprite_box_on_redraw(uint8_t *w) {
    uint8_t *sb = w - 0x8c, *d = obj_dlg(sb);
    struct game_win *win = obj_win(sb);
    if (!win->parent) return;
    struct game_buffer *buf = win_buffer(win);
    buffer_copy_full(win_buffer(win->parent), buf, DF(d, 0x24), DF(d, 0x28), 0, 0, buf->width, -buf->neg_height);
    for (int i = 0; i < OF(sb, 0x34); i++) sprite_box_draw_item(sb, i);
}

// A click on a sprite: its function (0x68) is told the id, the sprite becomes the selection (the old and new drawn,
// the window copied to the screen), and if the function answered non-zero Enter is posted to the game's window.
void DW_THIS sprite_box_on_left_click(uint8_t *w, int x, int y) {
    uint8_t *sb = w - 0x8c, *d = obj_dlg(sb);
    int answer = 0, id = x;
    if (spot_check((struct game_spot *)(sb + 0x10), x, y, &id, NULL) == -1) return;
    int (*fn)(int) = *(int (**)(int))(sb + 0x68);
    if (fn) answer = fn(id);
    int old = DF(d, 0xec);
    strlist_seek_id((struct game_strlist *)(sb + 0x24), id);
    DF(d, 0xec) = ((struct game_strlist *)(sb + 0x24))->idx;
    sprite_box_draw_item(sb, old);
    sprite_box_draw_item(sb, DF(d, 0xec));
    vcall0(obj_win(sb), VT_FLIP);
    if (answer) game_post_message((void *)(uintptr_t)*game_win_hwnd, 0x100, 0xd, 0);
}

// The arrows move the selection through the columns; the old and new are drawn and the window copied to the screen.
// Answers whether the key was taken (an arrow at an edge is taken and moves nothing).
int DW_THIS sprite_box_on_key_down(uint8_t *w, int key) {
    uint8_t *sb = w - 0x8c, *d = obj_dlg(sb);
    int old = DF(d, 0xec), sel, moved;
    if (!dw_sprite_box_key(key, old, DF(d, 0x58), DF(d, 0x54), OF(sb, 0x34), &sel, &moved)) return 0;
    if (!moved) return 1;
    DF(d, 0xec) = sel;
    sprite_box_draw_item(sb, old);
    sprite_box_draw_item(sb, DF(d, 0xec));
    vcall0(obj_win(sb), VT_FLIP);
    return 1;
}

// ---- EditGroup and EditBox ----------------------------------------------------------------------------------------

// A labelled box: the label into the Dialog's list with the box's number, the default text copied onto the game's
// heap (the old copy freed), and the box's most characters. 1 when the group has its ten, 4 if a copy or the list
// failed.
int DW_THIS editgroup_edit(struct game_editgroup *g, char *label, char *text, int limit) {
    uint8_t *d = obj_dlg(g);
    int n = DF(d, 0xcc);
    if (n == 10) return 1;
    if (text) {
        if (g->text[n]) game_free(g->text[n]);
        char *copy = game_mem_get(strlen(text) + 1);
        g->text[n] = copy;
        if (!copy) return 4;
        copy[0] = 0;
        strcpy(copy, text);
    }
    DF(d, 0xd8) = (int32_t)(intptr_t)label;
    DF(d, 0xdc) = 0;
    DF(d, 0xe0) = 0;
    if (strlist_add(dlg_labels(d), n)) return 4;
    g->limit[n] = limit;
    return 0;
}

// The group's attach: the layout (its answer not looked at), the window, the Buffer's text colours and Fonts, and an
// EditBox for each cell of the grid (any old one deleted), placed right of the labels, with the Dialog part's colours,
// Fonts, frame and margin, the box's limit and default text, and the caret at the text's end. 3 without a parent, 4
// if a box couldn't be made; a box's init error stops it.
int DW_THIS editgroup_attach(uint8_t *dlg, struct game_win *parent, int x, int y, uint32_t flags) {
    if (!parent) return 3;
    struct game_editgroup *g = (struct game_editgroup *)(dlg - 0xaa4);
    group_calculate_dimensions(g);
    int r = widget_window(g, parent, x, y, flags);
    if (r) return r;
    uint8_t *d = obj_dlg(g);
    int k = 0, gap = DF(d, 0x44), label_w = g->label_w;
    int left0 = DF(d, 0x34) + 2 * gap + label_w;
    int right0 = DF(d, 0x64) - 2 * gap - label_w + left0;
    int bottom0 = DF(d, 0x68) - gap + (gap >> 1);
    for (int col = 0; col < DF(d, 0x54); col++) {
        int shift = DF(d, 0x64) * col;
        int left = left0 + shift, right = right0 + shift, top = gap >> 1, bottom = bottom0;
        for (int row = 0; row < DF(d, 0x58); row++, k++) {
            struct game_editbox **slot = &g->edit[k];
            if (*slot) vcall1(*slot, VT_DELETE, 1);
            struct game_editbox *e = game_operator_new(sizeof(struct game_editbox));
            *slot = e ? edit_ctor(e) : NULL;
            if (!*slot) return 4;
            r = edit_init(e, left, top, right - left, bottom - top, obj_win(g), 1);
            if (r) return r;
            if (DF(d, 0x20) & 0x1000) e->flags |= 2;
            buffer_set_text_color(&e->buf, DF(d, 0x7c), DF(d, 0x88), DF(d, 0x94), DF(d, 0xa0));
            buffer_set_font(&e->buf, (struct font *)(intptr_t)DF(d, 0x70), (struct font *)(intptr_t)DF(d, 0x74),
                            (struct font *)(intptr_t)DF(d, 0x78), NULL);
            e->max_len = (uint32_t)g->limit[k];
            edit_set_text(e, g->text[k]);
            e->color = DF(d, 0x6c);
            e->border_a = DF(d, 0xac);
            e->border_b = DF(d, 0xb0);
            e->border_w = DF(d, 0xb4);
            e->pad = DF(d, 0x40);
            e->anchor = 0;
            e->caret = (int32_t)strlen(e->text);
            vcall0(e, VT_REDRAW);
            vcall1(e, VT_SHOW, 0);
            top += DF(d, 0x68);
            bottom += DF(d, 0x68);
        }
    }
    return 0;
}

// An EditBox's set-up: the defaults (ten characters, the game's frame and colours), the blink's timer and the window
// closed, a child window (0x2020, and 0x100000 if the parent's flag 0x1000 is clear), the text colours, the I-beam
// cursor, the caret at the end, the blink's timer (500 ms) started, and flag 1 set as asked. 3 without a parent.
int DW_THIS edit_init(struct game_editbox *e, int x, int y, int w, int h, struct game_win *parent, int flag) {
    e->max_len = 10;
    e->text[0] = 0;
    e->border_a = *(int32_t *)game_at(0x9b90b8);
    e->border_b = *(int32_t *)game_at(0x9b90bc);
    e->border_w = *(int32_t *)game_at(0x6971e0);
    e->pad = *(int32_t *)game_at(0x6971e4);
    e->color = *(int32_t *)game_at(0x6971dc);
    e->sel_text = *(int32_t *)game_at(0x6971f8);
    e->sel_back = *(int32_t *)game_at(0x6971f4);
    e->mods = 0, e->anchor = 0, e->caret = 0, e->blink = 0, e->first = 0, e->flags = 0;
    time_close(&e->timer);
    graphic_win_close(&e->win);
    if (!parent) return 3;
    uint32_t flags = parent->flags & 0x1000 ? 0x2020 : 0x102020;
    int r = graphic_win_init(&e->win, x, y, w, h, NULL, flags, parent, NULL, NULL);
    if (r) return r;
    OF(e, 0x964) = 0;
    buffer_set_text_color(&e->buf, *(int32_t *)game_at(0x9b90c0), *(int32_t *)game_at(0x6971e8), *(int32_t *)game_at(0x6971ec),
                          *(int32_t *)game_at(0x6971f0));
    THIS_FN(void, 0x5ec7c0, void *, int)(e, 0x7f01);
    e->anchor = 0;
    e->caret = (int32_t)strlen(e->text);
    vcall0(e, VT_REDRAW);
    time_init(&e->timer, (void *)(uintptr_t)game_va(0x615e40), e, 500, 5);
    vcall0(e, VT_REDRAW);
    if (flag) e->flags |= 1;
    else e->flags &= ~1;
    return 0;
}

// The same with a Font, the height a line of it and 2. The sixth argument is not used.
int DW_THIS edit_init_font(struct game_editbox *e, void *font, int x, int y, int w, struct game_win *parent, int unused) {
    (void)unused;
    if (!font) return 3;
    buffer_set_font(&e->buf, font, NULL, NULL, NULL);
    int h = buffer_text_line_height(&e->buf) + 2;
    return edit_init(e, x, y, w, h, parent, 0);
}

// ---- Hooks ------------------------------------------------------------------------------------------------------------

// The classes' picture cutters as the game calls them.
static int __attribute__((cdecl)) radio_init_class_entry(void) { return radio_init_class(); }
static int __attribute__((cdecl)) checkbox_init_class_entry(void) { return checkbox_init_class(); }

#define PUSH_SEH(h0, h1) 0x6a, 0xff, 0x68, h0, h1, 0x66, 0x00  // push -1; push handler
static const struct hook dlgwidget_hooks[] = {
    // push ebx; push esi; mov esi, ecx; push edi; mov eax, [esi]
    UI_HOOK(0x607210, base_button_init, 0x53, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x06),
    UI_HOOK(0x6077f0, base_button_on_key_click, 0x33, 0xc0, 0xc2, 0x08, 0x00),  // xor eax, eax; ret 8
    UI_HOOK(0x607800, base_button_on_key_down, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    UI_HOOK(0x607810, base_button_on_key_up, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    // UI_HOOK(0x607a00, base_button_on_right_click, 0x8b, 0x81, 0x80, 0x0a, 0x00, 0x00),  // mov eax, [ecx+0xa80]
    UI_HOOK(0x609990, dialog_item, 0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0),
    UI_HOOK(0x60d1f0, radio_attach, 0x53, 0x8b, 0x5c, 0x24, 0x08),  // push ebx; mov ebx, [esp+8]
    UI_HOOK(0x60de10, radio_on_left_down, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x60e020, radio_on_key_down, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x60e320, radio_on_mouse_move, 0x53, 0x56, 0x8b, 0xf1, 0x57),
    UI_HOOK(0x60e4d0, radio_init_class_entry, PUSH_SEH(0x4f, 0x2f)),
    UI_HOOK(0x60e5d0, radio_close_class, 0xb9, 0x28, 0x8f, 0x9b, 0x00),  // mov ecx, 0x9b8f28
    // UI_HOOK(0x60e7c0, checkbox_close, 0x56, 0x8b, 0xf1, 0x33, 0xc0, 0x8b, 0x16),
    UI_HOOK(0x60e800, checkbox_attach, 0x53, 0x8b, 0x5c, 0x24, 0x08),
    UI_HOOK(0x60e980, checkbox_item, 0x56, 0x8b, 0x74, 0x24, 0x08),
    UI_HOOK(0x60f700, checkbox_on_left_down, 0x53, 0x55, 0x56, 0x57, 0x8b, 0xf9),
    UI_HOOK(0x60f8b0, checkbox_on_key_down, 0x56, 0x8b, 0xf1, 0x57, 0x6a, 0x00),
    UI_HOOK(0x60fc60, checkbox_init_class_entry, PUSH_SEH(0x8f, 0x2f)),
    UI_HOOK(0x60fd60, checkbox_close_class, 0xb9, 0x60, 0x8f, 0x9b, 0x00),  // mov ecx, 0x9b8f60
    // push esi; mov esi, ecx; call sprite_box_close
    // UI_HOOK_CALL(0x610420, sprite_box_init, 0x56, 0x8b, 0xf1, 0xe8, 0x58, 0xfe, 0xff, 0xff),
    // UI_HOOK_CALL(0x6104b0, sprite_box_init_4, 0x56, 0x8b, 0xf1, 0xe8, 0xc8, 0xfd, 0xff, 0xff),
    // UI_HOOK_CALL(0x6104d0, sprite_box_init_5, 0x56, 0x8b, 0xf1, 0xe8, 0xa8, 0xfd, 0xff, 0xff),
    // UI_HOOK_CALL(0x610510, sprite_box_init_6, 0x56, 0x8b, 0xf1, 0xe8, 0x68, 0xfd, 0xff, 0xff),
    UI_HOOK(0x610540, sprite_box_attach, 0x83, 0xec, 0x10, 0x53, 0x55),  // sub esp, 0x10; push ebx; push ebp
    UI_HOOK(0x6108e0, sprite_box_sprite, 0x8b, 0x44, 0x24, 0x04, 0x53),
    UI_HOOK(0x610970, sprite_box_calculate_dimensions, 0x51, 0x55, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x610c50, sprite_box_draw_item, 0x83, 0xec, 0x14, 0x53, 0x55),
    UI_HOOK(0x611060, sprite_box_on_left_click, 0x51, 0x8b, 0x54, 0x24, 0x08),
    UI_HOOK(0x611380, sprite_box_on_redraw, 0x53, 0x56, 0x8b, 0xf1, 0x57),
    UI_HOOK(0x611400, sprite_box_on_key_down, 0x8b, 0x44, 0x24, 0x04, 0x53),
    UI_HOOK(0x611af0, editgroup_attach, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // mov eax, fs:0
    UI_HOOK(0x611f80, editgroup_edit, 0x55, 0x56, 0x8b, 0xf1, 0x57),
    UI_HOOK(0x614fe0, edit_init, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    // UI_HOOK(0x615180, edit_init_font, 0x8b, 0x44, 0x24, 0x04, 0x57, 0x85, 0xc0),
};

struct hook_module dlgwidget_module = {"dlgwidget", dlgwidget_hooks, UI_HOOK_COUNT(dlgwidget_hooks), NULL, NULL, -1};
