// The set-up, filling and input of the game's Scroll, ListBox and StringBox classes: the parts scroll.c leaves to the
// original because they build windows and buttons, allocate list items or read the keyboard and the mouse. scroll.c has the
// classes' state, drawing and life cycle and the layouts (game.h); this file is one module, `listui`, with no shadow checks
// (the pattern of a rebuilt screen, see "Rebuilding a screen" in CLAUDE.md): the same code runs in on and shadow mode, and
// CHIRON_SKIP=listui gives all of it back.
//
// Scroll: the mouse held on a bar: on_mouse_move drags the thumb or pages a held track click, on_button_pressed repeats a
// held arrow (both on the clock, timeGetTime, so they have no place in scroll.c's checks). init lays the bar out (thickness, the thumb, the range from 0 to the length the arrows leave), makes its window
// and its two arrow buttons (BaseButton's init, another class, called at its game address) and shows it; the wrappers take a
// rectangle or the system's scroll bar width (0x9b8dd4, which a static initializer fills from GetSystemMetrics). The _nc
// ones raise a word (0x9b8e24) that makes the window a non-client one; init clears it when it gets that far.
//
// ListBox: attach makes the box's window (after the layout, calculate_dimensions in scroll.c), sets its scroll range and
// paging and its text colours and Fonts, and brings the selection into view; item adds a line, measuring how many rows
// it wraps to; update_changes lays a changed list out again (attaching it anew if its scroll bar comes or goes); the input
// handlers: the left button (with Ctrl and Shift in a multiple-choice list), the arrow keys and the first letter, a scroll
// bar being dragged, the mouse moving over the items; the two overrides that hand a scroll bar's slots (0x20, 0x24) to
// the parent of a box that uses the parent's bar (Win flag 0x40); and the entries the vtables reach through the other
// parts (this-adjusting thunks, which call the game's address of the function they stand for, so its hook applies).
//
// StringBox: init makes the box's window and its vertical bar; lines are added (with a kind, or as StringList's special
// text), removed by id or outside a range, or have their ids shifted down (clip_ids, as the Console's message log ages);
// after each change add_fixup drops the oldest lines past the most the box keeps (0xa18), sets the bar's range and paging
// and, for a box whose bar shows, scrolls to the end; the redraw writes the lines (plain, or from the bottom up with
// wrapping, a line of kind 2 centred). on_scrolling hands a bar's drag to the box's own slot 0xc0 (on_scrolled).
//
// StringList's load reads a section of a text file with the game's text reader (0x5fd880 on, called at its game
// addresses): lines after the section's label up to the next label, each line expanded by parse_string, a line of carets
// giving the line a kind (^ 1, ^^ 2, a lone ^ 3) and a blank line ending what is taken.
//
// Hooked, each after a planted wrong value in it changed a snap (the scene that caught it in brackets): Scroll's
// on_mouse_move (scroll_mouse: the thumb's place and the page) and on_button_pressed (scroll_mouse's held arrow), init
// (datalink_keys), init_rect (numdlg, basewin_panels), init_vert (listui), init_bar (prefwin_sound) and init_vert_nc
// (listui); ListBox's attach (pickwin), item (datalink_keys, messagewin), update_changes (messagewin), on_left_down
// (pickwin), on_key_down (pickwin, datalink_keys), on_scrolling, on_mouse_move (pickwin, listui), the dialog focus entry
// (listui) and the thunks for redraw (datalink_keys), mouse move, mouse leave, left and right down, key down
// (datalink_keys), left double click, scrolled, scrolling, focus and the dialog part's attach (all listui); StringBox's
// init, redraw (datalink_keys), add_fixup, clear (listui), add, clip_ids (listui's ticker), add_special (newtechwin); and
// StringList's load (datalink_keys).
//
// Hooked in smallfn.c instead and checked by its sweep: the scroll bar width's static initializer (0x6051c0),
// init_horz_nc (0x605960), the rectangle inflate (0x606f00), the thunks 0x60ced0, 0x60cf10, 0x60cf60, 0x60cfd0,
// 0x60d050, the deleting destructor's entries (0x60ce40, 0x60ce50, 0x60d010, 0x60d030) and StringBox's on_scrolling
// (0x629d40). Written here but NOT hooked, since no plant in them showed in any scene:
// - the static initializer of the scroll bar width (0x6051c0): the game sets the word again (0x5883c4, 0x588454,
//   0x5887d8) before any bar is made, so a wrong value there never shows;
// - init_horz_nc (0x605960): no scene has a window with a horizontal non-client bar (a list of several columns that
//   overflows);
// - the rectangle inflate (0x606f00): init calls it only for a bar with a border (0xa1c not -1), and no scene's bar has
//   one; init here calls our copy directly;
// - the two overrides for a box that uses its parent's bar (0x60cee0, 0x60cf20) and their thunks (0x60ced0, 0x60cf10):
//   no scene has such a box (Win flag 0x40);
// - the thunk for the wheel (0x60cf60): a wheel step in the Datalinks' list left the two modes at different rows, and
//   a trimmed prodpicker_many (Page Down, End, Home, Up, then the wheel) differs the same way with this module
//   skipped, so the difference is outside it and no scene of this module turns the wheel;
// - the thunk for a right double click (0x60cfd0): no scene step makes one;
// - the dialog part's redraw thunk (0x60d050): not reached in any scene;
// - the deleting destructor's three entries (0x60ce40, 0x60d010, 0x60d030): a list box left undeleted shows nothing;
// - StringBox's remove_id (0x6298b0) and keep_range (0x629980): nothing in the game calls them (no call, no pointer);
// - StringBox's on_scrolling (0x629d40): no scene drags a string box's bar.
// The CRT initializers at 0x60d060 and 0x60d0a0 (two sprites built and their destructors registered with atexit) are in
// statinit.c's table, checked by its sweep.
//
// Differences that can't be seen: the exception frame of StringList's load is not reproduced. Neither OpenSMACX nor Thinker
// has these bodies; the names are theirs where they have one (Scroll's init, ListBox's attach and item, StringBox's add and
// clear), the rest our own.
#include "listui.h"

#include <stdint.h>
#include <string.h>

#include "../engine/button.h"
#include "../engine/dialog.h"
#include "../engine/game.h"
#include "../engine/hooks.h"
#include "../engine/scroll.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/win.h"
#include "../engine/bufobj.h"
#include "ui.h"

// ---- Calls through a vtable and the game's words -------------------------------------------------------------------

enum {
    VT_SHOW = 0x4,        // a window: show (one argument)
    VT_HIDE = 0x8,
    VT_SOUND_PLAY = 0x1c,
    VT_SOUND_BUSY = 0x5c,
    VT_PARENT_BAR = 0x20,  // the parent's scroll bar set up / taken down for a child
    VT_PARENT_BAR_2 = 0x24,
    VT_FOCUS_NEXT = 0xb0,  // the parent: move the dialog's focus (-1)
    VT_SCROLLED = 0xc0,
    VT_LIST_ID = 0xd8,     // the parent: a list box selected an item (id)
    VT_REDRAW = 0xf8,
};
#define VSLOT(o, slot) (*(void **)((uint8_t *)*(void ***)(o) + (slot)))
static int vcall0(void *o, int slot) { return ((int(LUI_THIS *)(void *))VSLOT(o, slot))(o); }
static int vcall1(void *o, int slot, int a) { return ((int(LUI_THIS *)(void *, int))VSLOT(o, slot))(o, a); }
static int vcall2(void *o, int slot, int a, int b) { return ((int(LUI_THIS *)(void *, int, int))VSLOT(o, slot))(o, a, b); }

static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
// Written but left out of the hook table (see the header): kept for when a scene can show them.
#define UNHOOKED __attribute__((unused))
#define HWND_WORD 0x9b7b28   // the main window, 0 before it is made
#define NC_WORD 0x9b8e24     // the next Scroll is a non-client one
#define BAR_WIDTH 0x9b8dd4   // the system's scroll bar width
#define MOVED_BY_KEY 0x9b8ddc

// The sound a parent keeps for a list box's selection (0x90), started unless it is playing.
static void play_select(struct game_win *parent) {
    void *snd = *(void **)((uint8_t *)parent + 0x90);
    if (snd && !vcall0(snd, VT_SOUND_BUSY)) vcall0(snd, VT_SOUND_PLAY);
}

// ---- Scroll: set-up ------------------------------------------------------------------------------------------------

// The arrows' fields past their BaseButton: the three numbers of the picture (0xad4), the fill (0xa84), the bevel's
// colours (0xa88, 0xa8c) and width (0xa90), a word cleared (0xaa0) and how long a press shows (0xa44).
static void arrow_look(struct game_scroll *s, uint8_t *btn, const int32_t *spr) {
    int32_t *f = (int32_t *)btn;
    f[0xad8 / 4] = spr[1];
    f[0xad4 / 4] = spr[0];
    f[0xadc / 4] = spr[2];
    f[0xa84 / 4] = s->button_color;
    f[0xa90 / 4] = s->bevel;
    f[0xa88 / 4] = s->bevel_upper;
    f[0xa8c / 4] = s->bevel_lower;
    f[0xaa0 / 4] = 0;
    f[0xa44 / 4] = 0x32;
    vcall0(btn, VT_REDRAW);
}

// A rectangle at (x, y), w by h (0x5f86c0, inline here).
static void rect_set(int32_t *r, int x, int y, int w, int h) {
    r[0] = x, r[1] = y, r[2] = x + w, r[3] = y + h;
}

void scroll_rect_inflate(int32_t *r, int dx, int dy) {
    r[0] -= dx;
    r[2] += dx;
    r[1] -= dy;
    r[3] += dy;
}

// Every argument after `h` must be given (a missing parent or size answers 3). The bar is as thick as its shorter side,
// and its thumb a square of that size (a pixel smaller each way with a frame); the range runs from 0 to the length the two
// arrows leave. Its window can be seen through with flag 1; with flag 2 it has no arrows. The arrows sit at the ends, a
// pixel in from a frame, with the pictures for left and right or up and down. The position starts at the range's start.
int LUI_THIS scroll_init(struct game_scroll *s, int x, int y, int w, int h, struct game_win *parent, int id, uint32_t flags) {
    if (!parent || !w || !h) return 3;
    if (!*word(HWND_WORD)) return 7;
    scroll_close(s);
    s->flags |= flags;
    s->id = id;
    s->lo = 0;
    const int32_t *spr_a, *spr_b;
    if (w > h) {
        s->thickness = h;
        rect_set(s->bar, 0, 0, h, h);
        if (s->border != -1) scroll_rect_inflate(s->bar, -1, -1);
        s->hi = w - 2 * h;
        spr_a = s->spr[0], spr_b = s->spr[2];
    } else {
        s->thickness = w;
        rect_set(s->bar, 0, 0, w, w);
        if (s->border != -1) scroll_rect_inflate(s->bar, -1, -1);
        s->hi = h - 2 * w;
        spr_a = s->spr[1], spr_b = s->spr[3];
    }
    uint32_t style = (s->flags & 1) ? 0x80000 : 0;
    style |= *word(NC_WORD) ? 0x9020 : 0x1020;
    int r = graphic_win_init(&s->win, x, y, w, h, NULL, style, parent, NULL, NULL);
    if (r) return r;
    if (!(s->flags & 2)) {
        int t = s->thickness;
        if (s->border != -1) r = game_base_button_init(s->btn_a, NULL, 1, 1, 1, t - 2, t - 2, s, 0);
        else r = game_base_button_init(s->btn_a, NULL, 1, 0, 0, t, t, s, 0);
        if (r) return r;
        arrow_look(s, s->btn_a, spr_a);
        int bx, by, size;
        if (s->border == -1) {
            by = w > h ? 0 : -(s->buf.neg_height + t);
            bx = w > h ? s->buf.width - t : 0;
            size = t;
        } else {
            by = w > h ? 1 : 1 - s->buf.neg_height - t;
            bx = w > h ? s->buf.width - t + 1 : 1;
            size = t - 2;
        }
        r = game_base_button_init(s->btn_b, NULL, 2, bx, by, size, size, s, 0);
        if (r) return r;
        arrow_look(s, s->btn_b, spr_b);
    }
    s->drag = -1;
    s->pos = s->lo;
    vcall1(s, VT_SHOW, 0);
    *word(NC_WORD) = 0;
    return 0;
}

int LUI_THIS scroll_init_rect(struct game_scroll *s, const int32_t *r, struct game_win *parent, int id, uint32_t flags) {
    if (!r || !parent) return 3;
    return scroll_init(s, r[0], r[1], r[2] - r[0], r[3] - r[1], parent, id, flags);
}

// A vertical bar `h` high at (x, y), as wide as the system's bars.
int LUI_THIS scroll_init_vert(struct game_scroll *s, int x, int y, int h, struct game_win *parent, int id) {
    if (!parent || !h) return 3;
    return scroll_init(s, x, y, *word(BAR_WIDTH), h, parent, id, 0);
}
// A horizontal bar `w` wide, as high as the system's bars.
int LUI_THIS scroll_init_bar(struct game_scroll *s, int x, int y, int w, struct game_win *parent, int id) {
    if (!parent || !w) return 3;
    return scroll_init(s, x, y, w, *word(BAR_WIDTH), parent, id, 0);
}
int LUI_THIS scroll_init_vert_nc(struct game_scroll *s, int x, int y, int h, struct game_win *parent, int id) {
    *word(NC_WORD) = 1;
    return scroll_init_vert(s, x, y, h, parent, id);
}
int LUI_THIS scroll_init_horz_nc(struct game_scroll *s, int x, int y, int w, struct game_win *parent, int id) {
    *word(NC_WORD) = 1;
    return scroll_init_bar(s, x, y, w, parent, id);
}

// The static initializer that keeps the system's scroll bar width (SM_CXVSCROLL).
UNHOOKED static void scroll_metrics_init(void) { *word(BAR_WIDTH) = game_get_system_metrics(3); }

// ---- Scroll: the mouse held -----------------------------------------------------------------------------------------

#define STD_ __attribute__((stdcall))
// timeGetTime, PostMessageA and Sleep through the game's import slots, read at each call (the journal and the sweeps put
// their own functions there).
static uint32_t now(void) { return (*(uint32_t(STD_ **)(void))game_at(0x669368))(); }
static void post_mouse_move(int x, int y) {
    (*(int(STD_ **)(uint32_t, unsigned, uintptr_t, intptr_t))game_at(0x669314))(
        *(uint32_t *)word(HWND_WORD), 0x200, 0, (intptr_t)(((uint32_t)y & 0xffff) << 16 | ((uint32_t)x & 0xffff)));
}
static void sleep_ms(uint32_t ms) { (*(void(STD_ **)(uint32_t))game_at(0x66912c))(ms); }

enum { VT_SCROLLING = 0xc4, SND_BAR_DRAG = 0x84 };

// The bar's parent hears that the position moved (slot 0xc4, the drag's), then the function a screen set for a drag
// (read after the parent's handler ran), each with the id and the position (its mirror for an inverted bar, as the bar
// was before the parent's handler), and the parent's drag sound starts unless it is playing.
static void tell_drag(struct game_scroll *s) {
    int inverted = s->inverted;
    vcall2(s->win.parent, VT_SCROLLING, s->id, inverted ? s->lo - s->pos + s->hi : s->pos);
    void(__attribute__((cdecl)) * fn)(int, int) = s->on_drag;
    if (fn) fn(s->id, inverted ? s->lo - s->pos + s->hi : s->pos);
    void *snd = *(void **)((uint8_t *)s->win.parent + SND_BAR_DRAG);
    if (snd && !vcall0(snd, VT_SOUND_BUSY)) vcall0(snd, VT_SOUND_PLAY);
}

// Scroll's on_mouse_move (0x605d90, slot 0x44): only while the bar holds the mouse (the press, else the hover, is the
// bar), the button is down and the mouse is inside the bar. With no track click held (`dir` 0) the thumb follows the
// mouse: the position is the mouse's place along the bar, less the thumb's length and half of it (and a line for a
// frame), scaled by the range over the room (the bar less three thumbs, and two lines for a frame) and kept in the
// range; `drag` keeps the place. A held track click pages towards the mouse: until twice the repeat delay has passed
// since the click began, the bar only posts itself another mouse move (the mouse's place in the window) while the
// button is down; after that (or at the click's first move, which starts the clock) the position moves a page while
// the mouse is beyond the thumb on the click's side, and the move is posted again. Either way, the parent and the drag
// function hear of a changed position and the bar is redrawn.
static void LUI_THIS scroll_on_mouse_move(struct game_scroll *s, int x, int y) {
    if (!s->win.parent) return;
    struct game_win *held = *game_win_press1 ? *game_win_press1 : *game_win_press2;
    if (held != &s->win || !*game_win_press_inside) return;
    int w = s->buf.full[2] - s->buf.full[0], h = s->buf.full[3] - s->buf.full[1];
    if (x < 0 || x >= w || y < 0 || y >= h) return;
    *word(MOVED_BY_KEY) = 0;
    int old = s->pos;
    int horz = s->buf.width > -s->buf.neg_height;
    if (s->dir == 0) {
        int len = s->bar[2] - s->bar[0];
        int room = -3 * len;
        if (s->border != -1) room -= 2;
        int at;
        if (horz) {
            room += s->buf.width;
            at = x - len;
        } else {
            room -= s->buf.neg_height;
            at = y - len;
        }
        if (s->border != -1) at--;
        s->pos = (at - (len >> 1)) * (s->hi - s->lo) / room + s->lo;
        s->drag = at;
        int lo = s->lo, hi = s->hi, pos = s->pos;
        if (lo > (hi < pos ? hi : pos)) s->pos = lo;
        else s->pos = pos > hi ? hi : pos;
    } else {
        uint32_t began = s->press_time;
        uint32_t t = now();
        if (began && (int)(t - began) < s->delay * 2) {
            if (!win_get_lbutton_state()) return;
            win_get_mouse_pos(&s->win, &x, &y);
            post_mouse_move(x, y);
            return;
        }
        if (!began) s->press_time = now();
        int v = horz ? x : y;
        int far = horz ? s->bar[2] : s->bar[3], near = horz ? s->bar[0] : s->bar[1];
        if (v > far && s->dir > 0) {
            s->pos += s->paging;
            if (s->pos > s->hi) s->pos = s->hi;
        } else if (v < near && s->dir < 0) {
            s->pos -= s->paging;
            if (s->pos < s->lo) s->pos = s->lo;
        }
        win_get_mouse_pos(&s->win, &x, &y);
        if (win_get_lbutton_state()) post_mouse_move(x, y);
    }
    *game_win_cur = s->win.parent;
    if (old != s->pos) tell_drag(s);
    vcall0(s, VT_REDRAW);
}

// Scroll's on_button_pressed (0x6069a0, slot 0xa4): an arrow held down (1 lowers the position, 2 raises it). A step is
// taken at once and then each time the repeat delay has passed since the press began; a changed position is told as a
// drag. The thumb's hold is let go and the bar redrawn, and the call then sleeps out the rest of a repeat (1000 / rate
// ms from its start). Answers 1.
static int LUI_THIS scroll_on_button_pressed(struct game_scroll *s, int which) {
    if (!s->win.parent) return 1;
    uint32_t start = now();
    uint32_t began = s->press_time;
    if (began && (int)(now() - began) < s->delay) return 1;
    if (!began) s->press_time = now();
    *word(MOVED_BY_KEY) = 0;
    int old = s->pos;
    if (which == 1) {
        if (s->pos > s->lo) s->pos--;
    } else if (which == 2) {
        if (s->pos < s->hi) s->pos++;
    }
    *game_win_cur = s->win.parent;
    if (old != s->pos) tell_drag(s);
    s->drag = -1;
    vcall0(s, VT_REDRAW);
    uint32_t spent = now() - start, step = 1000u / (uint32_t)s->rate;
    if (spent < step) sleep_ms(step - spent);
    return 1;
}

// ---- ListBox --------------------------------------------------------------------------------------------------------

static struct game_win *lb_win(struct game_listbox *l) { return (struct game_win *)((uint8_t *)l + l->vbptr[1]); }
static struct game_dlg *lb_dlg(struct game_listbox *l) { return (struct game_dlg *)((uint8_t *)l + l->vbptr[2]); }
static struct game_strlist *lb_list(struct game_dlg *d) { return (struct game_strlist *)((uint8_t *)d + 0xbc); }
static struct game_buffer *lb_buf(struct game_listbox *l) { return (struct game_buffer *)((uint8_t *)lb_win(l) + 0x444); }
// The handlers the Win's vtable holds get the Win, 0x48 into the box.
static struct game_listbox *lb_of(void *w) { return (struct game_listbox *)((uint8_t *)w - 0x48); }
// The item the list's cursor is at (none with an empty list), and its rows.
static struct game_list_item *cur_item(struct game_strlist *s) { return s->head ? (struct game_list_item *)s->cur->item : NULL; }
static int cur_rows(struct game_strlist *s) { return s->cur ? cur_item(s)->rows : 0; }
// The cursor one on round the ring, as the original's inline walk does (the list's next_entry without the answer).
static void step_next(struct game_strlist *s) {
    if (!s->head) return;
    s->cur = s->cur->next;
    if (++s->idx == s->count) s->idx = 0;
}

// The Dialog's numbers (see scroll.c): 0x24 and 0x28 where the box is in its parent, 0x2c and 0x30 the size asked
// for, 0x38 the margin above, 0x40 at the sides, 0x44 the gap, 0x54 columns, 0x58 rows, 0x5c and 0x60 the box's size,
// 0x64 and 0x68 an item's, 0x70 to 0x78 the Fonts and 0x7c to 0xa8 the text colours.

// Attach: the box's window in `parent` at (x, y), with the Win flags given (bits 2 and 3, which say which way the box
// scrolls, are worked out here; bit 5 is always set). A list with no items gets the size asked for and one row and column.
// 3 without a parent, 7 without the main window.
int LUI_THIS listbox_attach(uint8_t *dlg_part, struct game_win *parent, int x, int y, uint32_t flags) {
    struct game_listbox *l = (struct game_listbox *)(dlg_part - 0xa60);
    if (!parent) return 3;
    if (!*word(HWND_WORD)) return 7;
    struct game_win *win = lb_win(l);
    struct game_dlg *d = lb_dlg(l);
    flags = (flags & ~0xcu) | 0x20;
    win->flags = flags;
    int r = listbox_calculate_dimensions(l);
    if (r) {
        if (r != 7) return r;
        DLG_F(d, 0x5c) = DLG_F(d, 0x2c);
        DLG_F(d, 0x60) = DLG_F(d, 0x30);
        DLG_F(d, 0x54) = 1;
        DLG_F(d, 0x58) = 1;
    }
    DLG_F(d, 0x24) = x;
    DLG_F(d, 0x28) = y;
    if (l->f20 > l->visible) flags |= DLG_F(d, 0x54) > 1 ? 4 : 8;
    if (!(parent->flags & 0x1000)) flags |= 0x100000;
    if (flags & 0x40) flags |= 0x800;
    r = graphic_win_init(lb_win(l), x, y, DLG_F(d, 0x5c), DLG_F(d, 0x60), NULL, flags, parent, NULL, NULL);
    if (r) return r;
    if (flags & 8) {
        win_set_vert_range(lb_win(l), 0, d->count - 1);
        win_set_vert_paging(lb_win(l), DLG_F(d, 0x58) - 1);
    } else if (flags & 4) {
        win_set_horz_range(lb_win(l), 0, d->count / DLG_F(d, 0x58) - 1);
        win_set_horz_paging(lb_win(l), DLG_F(d, 0x54));
    }
    if (d->count == 0) {
        l->top = 0;
    } else {
        while (d->sel >= l->top + l->visible) l->top += DLG_F(d, 0x54) > 1 ? DLG_F(d, 0x58) : 1;
    }
    if (l->f20 > l->visible) {
        if (DLG_F(d, 0x54) > 1) win_set_horz_pos(lb_win(l), l->top);
        else win_set_vert_pos(lb_win(l), l->top);
    }
    struct game_buffer *buf = lb_buf(l);
    buffer_set_text_color(buf, DLG_F(d, 0x7c), DLG_F(d, 0x88), DLG_F(d, 0x94), DLG_F(d, 0xa0));
    buffer_set_text_color2(buf, DLG_F(d, 0x80), DLG_F(d, 0x8c), DLG_F(d, 0x98), DLG_F(d, 0xa4));
    buffer_set_text_color3(buf, DLG_F(d, 0x84), DLG_F(d, 0x90), DLG_F(d, 0x9c), DLG_F(d, 0xa8));
    buffer_set_font(buf, (struct font *)(intptr_t)DLG_F(d, 0x70), (struct font *)(intptr_t)DLG_F(d, 0x74),
                    (struct font *)(intptr_t)DLG_F(d, 0x78), NULL);
    win_set_vert_pos(lb_win(l), l->top);
    win_set_horz_pos(lb_win(l), l->top / DLG_F(d, 0x54));
    return 0;
}

// An item: its text and id; how many rows it takes is what the text wraps to in the width asked for less a scroll
// bar's (one row if that leaves nothing; with less than nothing, the Buffer's last count, unmeasured, as the original
// has it). The rows are added to the count the box is meant to show.
int LUI_THIS listbox_item(struct game_listbox *l, char *text, int id) {
    if (!text) return 3;
    struct game_dlg *d = lb_dlg(l);
    int w = DLG_F(d, 0x2c) - *word(BAR_WIDTH);
    if (w > 0) buffer_wrap_height(lb_buf(l), text, w);
    int rows = w == 0 ? 1 : *(int32_t *)((uint8_t *)lb_buf(l) + 0x18);
    l->f20 += rows;
    DLG_F(d, 0xd8) = (int32_t)(intptr_t)text;
    DLG_F(d, 0xdc) = 0;
    DLG_F(d, 0xe0) = rows;
    return strlist_add(lb_list(d), id);
}

// After the items changed: the layout again; if which way the box scrolls changed, the window is attached anew (the
// selection put at the start, or none), the mouse let go and the box shown again if it was; else the selection is set
// again. Then the scroll range and paging, the function a screen set and the parent are told of the selection, the
// parent's sound plays and a box that is shown is redrawn.
int LUI_THIS listbox_update_changes(struct game_listbox *l) {
    if (!*word(HWND_WORD)) return 7;
    int shown = win_is_visible(lb_win(l));
    dialog_get_selected_id(lb_dlg(l));
    int was = l->flags, sel = lb_dlg(l)->sel;
    listbox_calculate_dimensions(l);
    if (was != l->flags) {
        struct game_win *win = lb_win(l);
        struct game_dlg *d = lb_dlg(l);
        int r = listbox_attach((uint8_t *)l + 0xa60, win->parent, DLG_F(d, 0x24), DLG_F(d, 0x28), win->flags);
        if (r) return r;
        listbox_set_selected_pos(l, sel == -1 ? -1 : 0, 1);
        game_release_capture();
        if (shown) game_win_show(lb_win(l), 0);
    } else {
        listbox_set_selected_pos(l, sel, 1);
    }
    struct game_win *win = lb_win(l);
    struct game_dlg *d = lb_dlg(l);
    if (win->flags & 8) {
        win_set_vert_range(win, 0, d->count - 1);
        win_set_vert_paging(lb_win(l), DLG_F(d, 0x58) - 1);
    } else if (win->flags & 4) {
        win_set_horz_range(win, 0, d->count / DLG_F(d, 0x58) - 1);
        win_set_horz_paging(lb_win(l), DLG_F(d, 0x54));
    }
    if (l->on_select) l->on_select(dialog_get_selected_id(lb_dlg(l)));
    struct game_win *parent = lb_win(l)->parent;
    if (parent) vcall1(parent, VT_LIST_ID, dialog_get_selected_id(lb_dlg(l)));
    parent = lb_win(l)->parent;
    if (parent) play_select(parent);
    if (shown) vcall0(lb_win(l), VT_REDRAW);
    return 0;
}

// The item under a point (x, y in the box's window), counted from the first shown, in *k; 0 for none. With more than one
// column the column and row are worked out (which may come out negative, and are taken as they are); with one, the items
// are walked from the first shown, each as high as its rows, until the point is passed (none if the point is above the
// first, or the walk takes no step).
static int lb_hit(struct game_listbox *l, int x, int y, int *k) {
    struct game_dlg *d = lb_dlg(l);
    int dy = y - DLG_F(d, 0x38);
    if (dy < 0) return 0;
    if (DLG_F(d, 0x54) != 1) {
        *k = (x - DLG_F(d, 0x40)) / (DLG_F(d, 0x64) + DLG_F(d, 0x44)) * DLG_F(d, 0x58) + dy / (DLG_F(d, 0x68) + DLG_F(d, 0x44));
        return 1;
    }
    struct game_strlist *s = lb_list(d);
    strlist_seek_pos(s, l->top - 1);
    int steps = 0;
    for (int n = d->count; n > 0 && dy >= 0; n--) {
        step_next(s);
        steps++;
        dy -= (DLG_F(d, 0x68) + DLG_F(d, 0x44)) * cur_rows(s);
    }
    *k = steps - 1;
    return steps != 0;
}

// The left button: the item under it is selected (told to the parent). In a list whose items keep their own selected
// flag (0x4 of the box), a click on another item than the selected one first clears every flag unless Ctrl is down, then
// with Shift sets the flags from the selected item to this one, else turns this item's flag over. A box with Dialog
// flag 4 then has the parent move the dialog's focus.
void LUI_THIS listbox_on_left_down(void *w, int x, int y) {
    struct game_listbox *l = lb_of(w);
    *game_win_cur = lb_win(l)->parent;
    struct game_dlg *d = lb_dlg(l);
    if (!d->count) return;
    int k;
    if (!lb_hit(l, x, y, &k) || k >= l->visible) return;
    int pos = l->top + k;
    if (pos >= d->count) return;
    struct game_strlist *s = lb_list(d);
    if (l->f4 && pos != d->sel) {
        if (!(game_get_async_key_state(0x11) & 0x8000)) {
            strlist_seek_pos(s, -1);
            for (int n = d->count; n > 0; n--) {
                step_next(s);
                cur_item(s)->lines = 0;
            }
        }
        if (game_get_async_key_state(0x10) & 0x8000) {
            if (pos > d->sel) {
                strlist_seek_pos(s, d->sel - 1);
                if (d->sel <= pos)
                    for (int n = pos - d->sel + 1; n > 0; n--) {
                        step_next(s);
                        cur_item(s)->lines = 1;
                    }
            } else {
                strlist_seek_pos(s, pos - 1);
                for (int i = pos; i <= d->sel; i++) {
                    step_next(s);
                    cur_item(s)->lines = 1;
                }
            }
        } else {
            strlist_seek_pos(s, pos);
            if (cur_item(s)->lines) cur_item(s)->lines = 0;
            else cur_item(s)->lines = 1;
        }
    }
    listbox_set_selected_pos(l, pos, 1);
    if ((DLG_F(d, 0x20) & 4) && lb_win(l)->parent) vcall1(lb_win(l)->parent, VT_FOCUS_NEXT, -1);
}

// The keys: Up and Down (and the keypad's 8 and 2) move the selection one item, Left and Right (4 and 6) a column in a
// list with more than one (none in a list of one column: 0), keeping it in view; any other key that makes a character
// selects the next item, from the selected one round the list, whose text starts with it or its lower case (0 if none).
// Without a selection the first item counts as selected. After a move the scroll bars follow, the function a screen set
// and the parent are told, the parent's sound plays and the box is redrawn (all of it if the first shown item changed,
// else the two items whose selection changed). 1 when the key was taken.
int LUI_THIS listbox_on_key_down(void *w, int key) {
    struct game_listbox *l = lb_of(w);
    struct game_win *win = lb_win(l);
    struct game_dlg *d = lb_dlg(l);
    *game_win_cur = win->parent;
    int count = d->count, rows = DLG_F(d, 0x58);
    int cols = count / rows;
    if (rows * cols < count) cols++;
    int last_shown = l->visible + l->top - 1;
    if (d->sel == -1) d->sel = 0;
    int top0 = l->top, sel0 = d->sel;
    switch (key) {
    case 0x26:
    case 0x68:  // up
        if (sel0 == 0) return 1;
        d->sel = sel0 - 1;
        if (l->visible < count && d->sel < l->top) {
            if (DLG_F(d, 0x54) == 1) l->top = d->sel;
            else l->top -= rows;
        }
        break;
    case 0x28:
    case 0x62:  // down
        if (l->visible < count) {
            if (DLG_F(d, 0x54) == 1) {
                if ((sel0 + 1 > rows + top0 - 1 || sel0 == count - 1) && top0 < count - 1) l->top = top0 + 1;
            } else {
                if (sel0 + 1 > last_shown && top0 + rows <= count - 1) l->top = top0 + rows;
                if (d->sel == count - 1 && l->top < (cols - 1) * rows) l->top += rows;
            }
        }
        if (d->sel < count - 1) d->sel++;
        break;
    case 0x25:
    case 0x64:  // left
        if (DLG_F(d, 0x54) == 1) return 0;
        if (sel0 >= rows) d->sel = sel0 - rows;
        if (l->visible < count && d->sel < l->top) l->top -= rows;
        break;
    case 0x27:
    case 0x66:  // right
        if (DLG_F(d, 0x54) == 1) return 0;
        if (l->visible < count) {
            if (sel0 >= (DLG_F(d, 0x54) - 1) * rows + top0) {
                if (top0 + rows <= count - 1) l->top = top0 + rows;
            } else {
                int t = (cols - 1) * rows;
                if (sel0 >= t + top0 && top0 < t) l->top = top0 + rows;
            }
        }
        if (d->sel < (cols - 1) * DLG_F(d, 0x58)) d->sel += DLG_F(d, 0x58);
        if (d->sel > count - 1) d->sel = count - 1;
        break;
    default: {
        char ch = (char)game_map_virtual_key(key & 0xfff8ffff, 2);
        if (!ch) return 0;
        struct game_strlist *s = lb_list(d);
        strlist_seek_pos(s, d->sel);
        for (int i = 0; i < d->count; i++) {
            step_next(s);
            char first = *(s->cur ? cur_item(s)->text : (char *)NULL);
            if (first == ch || first == ((int(UI_CDECL *)(int))game_at(0x6466ef))(ch)) {
                listbox_set_selected_pos(l, s->idx, 1);
                return 1;
            }
        }
        return 0;
    }
    }
    if (d->sel < l->top || d->sel >= l->top + l->visible) l->top = d->sel;
    win_set_vert_pos(win, l->top);
    win_set_horz_pos(lb_win(l), l->top / DLG_F(lb_dlg(l), 0x54));
    if (l->on_select) l->on_select(dialog_get_selected_id(lb_dlg(l)));
    struct game_win *parent = lb_win(l)->parent;
    if (parent) vcall1(parent, VT_LIST_ID, dialog_get_selected_id(lb_dlg(l)));
    parent = lb_win(l)->parent;
    if (parent) play_select(parent);
    if (l->top != top0) {
        vcall0(lb_win(l), VT_REDRAW);
        return 1;
    }
    if (sel0 != lb_dlg(l)->sel) {
        *game_listbox_row = sel0 - l->top;
        listbox_draw_item(l, sel0);
        *game_listbox_row = lb_dlg(l)->sel - l->top;
        listbox_draw_item(l, lb_dlg(l)->sel);
    }
    graphic_win_soft_update_2(lb_win(l));
    return 1;
}

// A scroll bar is dragged: the first shown item follows (-1: the position itself; -2: a column of rows per step), and with
// the bars' "moved by a key" word set the selection goes to it. Redrawn as the key handler does.
void LUI_THIS listbox_on_scrolling(void *w, int how, int pos) {
    struct game_listbox *l = lb_of(w);
    *game_win_cur = lb_win(l)->parent;
    int top0 = l->top, sel0 = lb_dlg(l)->sel;
    if (how == -2) l->top = DLG_F(lb_dlg(l), 0x58) * pos;
    else if (how == -1) l->top = pos;
    if (*word(MOVED_BY_KEY)) listbox_set_selected_pos(l, l->top, 1);
    if (l->top != top0) {
        vcall0(lb_win(l), VT_REDRAW);
        return;
    }
    if (sel0 != lb_dlg(l)->sel) {
        listbox_draw_item(l, sel0);
        listbox_draw_item(l, lb_dlg(l)->sel);
    }
    graphic_win_soft_update_2(lb_win(l));
}

// The mouse moves over the items: the one under it is lit (the Dialog's hover), unless it is the selected one, which
// puts the light out; each item whose look changed is drawn again. (Unlike a click, an item past the shown ones counts.)
void LUI_THIS listbox_on_mouse_move(void *w, int x, int y) {
    struct game_listbox *l = lb_of(w);
    struct game_dlg *d = lb_dlg(l);
    if (!d->count) return;
    int hover0 = d->hover;
    int k;
    if (!lb_hit(l, x, y, &k)) return;
    int pos = l->top + k;
    if (pos >= d->count) return;
    if (pos == d->sel) {
        if (d->hover == -1) return;
        d->hover = -1;
        *game_listbox_row = hover0 - l->top;
        listbox_draw_item(l, hover0);
    } else {
        d->hover = pos;
        if (hover0 == pos) return;
        if (hover0 != -1) {
            *game_listbox_row = hover0 - l->top;
            listbox_draw_item(l, hover0);
        }
        *game_listbox_row = lb_dlg(l)->hover - l->top;
        listbox_draw_item(l, lb_dlg(l)->hover);
    }
    graphic_win_soft_update_2(lb_win(l));
}

// The dialog's focus came: nothing.
void LUI_THIS listbox_on_dialog_focus(void *w, int a) { (void)w, (void)a; }

// The Win's slots 0x20 and 0x24 (a scroll bar set up and taken down): a box that uses its parent's bar (Win flag 0x40)
// hands them to the parent; otherwise 0, or the argument.
int LUI_THIS listbox_forward_20(void *w) {
    struct game_win *win = lb_win(lb_of(w));
    if ((win->flags & 0x40) && win->parent) return vcall0(win->parent, VT_PARENT_BAR);
    return 0;
}
int LUI_THIS listbox_forward_24(void *w, int a) {
    struct game_win *win = lb_win(lb_of(w));
    if ((win->flags & 0x40) && win->parent) return vcall1(win->parent, VT_PARENT_BAR_2, a);
    return a;
}

// ---- ListBox: the entries through the other parts --------------------------------------------------------------------
//
// A vtable of the Win part reaches the box's functions through thunks that take the Win part's pointer back by the word
// before it (the virtual base's displacement); those of the Buffer and the Dialog parts by their own offsets as well. Each
// calls the function's game address, so whatever hook is there applies.

static uint8_t *from_win(void *p) { return (uint8_t *)p - *(int32_t *)((uint8_t *)p - 4); }
#define GAME_FN(addr, type) ((type)game_at(addr))
typedef int(LUI_THIS *fn0)(void *);
typedef int(LUI_THIS *fn1)(void *, int);
typedef int(LUI_THIS *fn2)(void *, int, int);
typedef int(LUI_THIS *fn4)(void *, int, int, int, int);
static int LUI_THIS th_redraw(void *p) { return GAME_FN(0x60c350, fn0)(from_win(p)); }
UNHOOKED static int LUI_THIS th_wheel(void *p, int a) { return GAME_FN(0x60cb70, fn1)(from_win(p), a); }
static int LUI_THIS th_mouse_move(void *p, int a, int b) { return GAME_FN(0x60cbc0, fn2)(from_win(p), a, b); }
static int LUI_THIS th_mouse_leave(void *p, int a, int b) { return GAME_FN(0x60ce10, fn2)(from_win(p), a, b); }
static int LUI_THIS th_left_down(void *p, int a, int b) { return GAME_FN(0x60aa60, fn2)(from_win(p), a, b); }
static int LUI_THIS th_right_down(void *p, int a, int b) { return GAME_FN(0x60aa20, fn2)(from_win(p), a, b); }
static int LUI_THIS th_key_down(void *p, int a) { return GAME_FN(0x60af90, fn1)(from_win(p), a); }
static int LUI_THIS th_left_double(void *p, int a, int b) { return GAME_FN(0x60c710, fn2)(from_win(p), a, b); }
UNHOOKED static int LUI_THIS th_right_double(void *p, int a, int b) { return GAME_FN(0x60c6d0, fn2)(from_win(p), a, b); }
static int LUI_THIS th_scrolled(void *p, int a, int b) { return GAME_FN(0x60c6a0, fn2)(from_win(p), a, b); }
static int LUI_THIS th_scrolling(void *p, int a, int b) { return GAME_FN(0x60c5d0, fn2)(from_win(p), a, b); }
static int LUI_THIS th_focus(void *p, int a) { return GAME_FN(0x60c7c0, fn1)(from_win(p), a); }
UNHOOKED static int LUI_THIS th_forward_20(void *p) { return GAME_FN(0x60ced0 + 0x10, fn0)(from_win(p)); }
UNHOOKED static int LUI_THIS th_forward_24(void *p, int a) { return GAME_FN(0x60cf10 + 0x10, fn1)(from_win(p), a); }
// The Dialog part's: its attach (given the Dialog part as the box's own pointer arithmetic has it) and its redraw.
static int LUI_THIS th_dlg_attach(void *p, int a, int b, int c, int d) { return GAME_FN(0x60a670, fn4)(from_win(p), a, b, c, d); }
UNHOOKED static int LUI_THIS th_dlg_redraw(void *p) { return GAME_FN(0x60c350, fn0)(from_win(p) - 0xa18); }

// ---- ListBox: the deleting destructor ----

// Given the Win (0x48 in): the vtables of every part set back to ListBox's, the box closed, the Dialog and the GraphicWin
// unmade, and the memory freed with bit 0 of the flag. Answers the box.
static void *LUI_THIS lb_delete(uint8_t *w, int flag) {
    uint8_t *o = w - 0x48;
    int32_t *vb = *(int32_t **)o;
    *(uint32_t *)(o + vb[1]) = game_va(0x67041c);
    *(uint32_t *)(o + vb[1] + 0x444) = game_va(0x670414);
    *(uint32_t *)(o + vb[2]) = game_va(0x670408);
    *(int32_t *)(o + vb[1] - 4) = vb[1] - 0x48;
    *(int32_t *)(o + vb[2] - 4) = vb[2] - 0xa60;
    listbox_close(o);
    dialog_dtor((struct game_dialog *)(o + 0xa60));
    graphic_win_dtor((struct game_win *)w);
    if (flag & 1) ((void(UI_CDECL *)(void *))game_at(0x64557f))(o);
    return o;
}
UNHOOKED static void *LUI_THIS th_delete(void *p, int flag) { return lb_delete(from_win(p), flag); }
UNHOOKED static void *LUI_THIS th_buf_delete(void *p, int flag) {
    return lb_delete((uint8_t *)p - *(int32_t *)((uint8_t *)p - 0x448) - 0x444, flag);
}
UNHOOKED static void *LUI_THIS th_dlg_delete(void *p, int flag) { return lb_delete(from_win(p) - 0xa18, flag); }

// ---- StringBox ------------------------------------------------------------------------------------------------------
//
// The box's fields: 0xa14 how it draws (0 its lines as a list of strings, else wrapped from the bottom up), 0xa18 the most
// lines it keeps (-1 or 0 for no limit), 0xa1c the first line shown, 0xa20 its Scroll (whose Win flags2 bit 0, at 0xabc,
// says it shows; its thickness is at 0x1480, its range at 0x1440, its paging at 0x1460 and its position at 0x144c), 0x2b6c
// a list given at init (else its own at 0x2b70).

enum { SB_MODE = 0xa14, SB_MAX = 0xa18, SB_FIRST = 0xa1c, SB_SCROLL = 0xa20, SB_EXT = 0x2b6c, SB_LIST = 0x2b70 };
#define SB_F(b, off) (*(int32_t *)((uint8_t *)(b) + (off)))
static struct game_scroll *sb_scroll(uint8_t *b) { return (struct game_scroll *)(b + SB_SCROLL); }
static struct game_buffer *sb_buf(uint8_t *b) { return (struct game_buffer *)(b + 0x444); }
static struct game_strlist *sb_own(uint8_t *b) { return (struct game_strlist *)(b + SB_LIST); }
static struct game_strlist *sb_list(uint8_t *b) {
    struct game_strlist *e = *(struct game_strlist **)(b + SB_EXT);
    return e ? e : sb_own(b);
}
static int sb_bar_shown(uint8_t *b) { return sb_scroll(b)->win.flags2 & 1; }

// An object of the string list's classes deleted through its virtual base's deleting destructor.
static void vdelete(void *o) {
    void **vt = *(void ***)o;
    uint8_t *part = (uint8_t *)o + (intptr_t)vt[1];
    ((void(LUI_THIS *)(void *, int))(*(void ***)part)[0])(part, 1);
}
// The node at the cursor taken out of the ring: the cursor goes on to the next, the list's kill_entry (slot 1) is given
// the item, and the item and the node are deleted. The count is the caller's.
static void unlink_cur(struct game_strlist *s) {
    struct game_strnode *n = s->cur;
    n->next->prev = n->prev;
    s->cur->prev->next = s->cur->next;
    n = s->cur;
    if (n == s->head) s->head = n->next;
    s->cur = s->cur->next;
    void *item = n->item;
    ((void(LUI_THIS *)(void *, void *))s->vtable[1])(s, item);
    if (item) vdelete(item);
    n->item = NULL;
    if (n) vdelete(n);
}
// After removals: an empty list has no head, and the index is put at the last.
static void after_removals(struct game_strlist *s) {
    if (s->count == 0) s->head = NULL;
    s->idx = s->count - 1;
}

// Init: the box's window (flags -1 for the default 0x1000120) with its fields started, its own list emptied and its bar
// closed first; a list given is kept (else the own list is emptied again), and a vertical bar the box's height is made at
// its right edge (by the width given) and hidden, with a range of nothing.
int LUI_THIS stringbox_init(uint8_t *b, int x, int y, int w, int h, struct game_win *parent, void *list, uint32_t flags) {
    SB_F(b, SB_MAX) = -1;
    SB_F(b, SB_FIRST) = 0;
    SB_F(b, SB_EXT) = 0;
    SB_F(b, SB_MODE) = 0;
    graphic_win_close((struct game_win *)b);
    strlist_remove_all(sb_own(b));
    sb_own(b)->idx = 0;
    scroll_close(sb_scroll(b));
    if (flags == 0xffffffffu) flags = 0x1000120;
    int r = graphic_win_init((struct game_win *)b, x, y, w, h, NULL, flags, parent, NULL, NULL);
    if (r) return r;
    if (list) {
        SB_F(b, SB_EXT) = (int32_t)(intptr_t)list;
    } else {
        strlist_remove_all(sb_own(b));
        sb_own(b)->idx = 0;
        SB_F(b, SB_LIST + 0x18) = 0;
    }
    struct game_scroll *s = sb_scroll(b);
    scroll_init_vert(s, w - *word(BAR_WIDTH), 0, -sb_buf(b)->neg_height, (struct game_win *)b, 0);
    vcall0(s, VT_HIDE);
    s->lo = 0;
    s->hi = 0;
    return 0;
}

// After lines were added or removed: while the lines take more rows (of the Font's line height, 12 if it has none) than
// the box keeps, the first line is dropped; the bar's range is the number of lines and its paging the rows the box shows,
// less one. A bar not shown yet is shown if the lines take more than the box's height, else hidden. In a box that is
// shown: if its bar shows, the first line shown is the earliest from which the last lines fill the box, and the box is
// redrawn.
void LUI_THIS stringbox_add_fixup(uint8_t *b) {
    struct game_buffer *buf = sb_buf(b);
    int lh = buffer_text_line_height(buf);
    if (!lh) lh = 12;
    struct game_strlist *s = sb_list(b);
    if (SB_F(b, SB_MAX) > 0) {
        int width = buf->width;
        if (sb_bar_shown(b)) width -= sb_scroll(b)->thickness;
        if (buffer_write_strings_height(buf, (struct str_list *)s, width, 0) / lh > SB_F(b, SB_MAX)) {
            do {
                if (s->count - 1 >= 0) s->cur = s->head, s->idx = 0;
                if (s->head) {
                    unlink_cur(s);
                    if (--s->count == 0) s->head = NULL;
                    if (s->idx > s->count - 1) s->idx = s->count - 1;
                }
            } while (buffer_write_strings_height(buf, (struct str_list *)s, width, 0) / lh > SB_F(b, SB_MAX));
        }
    }
    struct game_scroll *bar = sb_scroll(b);
    bar->hi = s->count;
    bar->paging = -1 - buf->neg_height / lh;
    if (!sb_bar_shown(b)) {
        if (buffer_write_strings_height(buf, (struct str_list *)s, buf->width, 0) > -buf->neg_height) vcall1(bar, VT_SHOW, 0);
        else vcall0(bar, VT_HIDE);
    }
    if (!win_is_visible((struct game_win *)b)) return;
    if (sb_bar_shown(b)) {
        if (s->count - 1 >= 0) s->cur = s->head, s->idx = 0;
        int rows = 0;
        if (-(buffer_text_line_height(buf) + buf->neg_height) >= 0) {
            do {
                int width = buf->width;
                if (s->head) {
                    s->cur = s->cur->prev;
                    if (--s->idx == -1) s->idx = s->count - 1;
                }
                const char *text = s->cur ? ((struct game_list_item *)strlist_current_entry(s))->text : NULL;
                rows += buffer_wrap_height(buf, text, width);
            } while (rows <= -(buffer_text_line_height(buf) + buf->neg_height));
        }
        strlist_next_entry(s);
        scroll_set_pos(bar, s->idx);
        SB_F(b, SB_FIRST) = bar->pos;
    }
    vcall0(b, VT_REDRAW);
}

// A line of the given kind and id, added to the box's own list.
int LUI_THIS stringbox_add(uint8_t *b, char *text, int id, int kind) {
    struct game_strlist *s = sb_own(b);
    SB_F(s, 0x1c) = (int32_t)(intptr_t)text;
    SB_F(s, 0x20) = kind;
    SB_F(s, 0x24) = 0;
    int r = strlist_add(s, id);
    if (r) return r;
    stringbox_add_fixup(b);
    return 0;
}
int LUI_THIS stringbox_add_special(uint8_t *b, char *text) {
    int r = stringlist_add_special(sb_own(b), text);
    if (r) return r;
    stringbox_add_fixup(b);
    return 0;
}

// Every line gone (from the list given, or the own one), the bar hidden and the box redrawn if it is shown.
void LUI_THIS stringbox_clear(uint8_t *b) {
    strlist_remove_all(sb_list(b));
    vcall0(sb_scroll(b), VT_HIDE);
    SB_F(b, SB_FIRST) = 0;
    if (win_is_visible((struct game_win *)b)) vcall0(b, VT_REDRAW);
}

// The first line with this id, looking on from the cursor, is removed from the own list (the index is not kept up while
// looking, as in the original).
void LUI_THIS stringbox_remove_id(uint8_t *b, int id) {
    struct game_strlist *s = sb_own(b);
    if (s->head) {
        for (int i = 0; i < s->count; i++) {
            if (s->cur->id == id) {
                unlink_cur(s);
                s->count--;
                break;
            }
            s->cur = s->cur->next;
        }
        after_removals(s);
    }
    stringbox_add_fixup(b);
}

// Lines of the own list are kept only if their id is below `lo` and above `hi` (unsigned); the others are removed, the
// count going down as the walk goes on.
void LUI_THIS stringbox_keep_range(uint8_t *b, uint32_t lo, uint32_t hi) {
    struct game_strlist *s = sb_own(b);
    if (s->head) {
        for (int i = 0; i < s->count; i++) {
            uint32_t id = (uint32_t)s->cur->id;
            if (id < lo && id > hi) {
                s->cur = s->cur->next;
            } else {
                unlink_cur(s);
                s->count--;
            }
        }
        after_removals(s);
    }
    stringbox_add_fixup(b);
}

// The ids of the own list's lines go down by `n`; a line whose id is not above it is removed. Fixed up if any was.
void LUI_THIS stringbox_clip_ids(uint8_t *b, uint32_t n) {
    struct game_strlist *s = sb_own(b);
    if (!s->head) return;
    int removed = 0;
    for (int i = 0; i < s->count; i++) {
        struct game_strnode *node = s->cur;
        if ((uint32_t)node->id > n) {
            node->id -= (int32_t)n;
            s->cur = s->cur->next;
        } else {
            removed = 1;
            unlink_cur(s);
            s->count--;
        }
    }
    after_removals(s);
    if (removed) stringbox_add_fixup(b);
}

// The redraw: links cleared, the box filled with colour 9, and the lines from the first shown: as a list of strings, or
// from the bottom of the box up, each wrapped to the width (less the bar's when it shows), a line whose item flags have bit
// 1 centred, until a line no longer fits.
void LUI_THIS stringbox_on_redraw(uint8_t *b) {
    struct game_buffer *buf = sb_buf(b);
    buffer_clear_links(buf);
    struct game_strlist *s = sb_list(b);
    graphic_win_fill((struct game_win *)b, 9);
    int width = buf->width;
    if (sb_bar_shown(b)) width -= sb_scroll(b)->thickness;
    strlist_seek_pos(s, SB_F(b, SB_FIRST));
    if (!SB_F(b, SB_MODE)) {
        buffer_write_strings(buf, (struct str_list *)s, 0, 0, width, 2);
        return;
    }
    int rem = -buf->neg_height;
    if (rem <= 0) return;
    int i = 0;
    do {
        if (i++ >= s->count) return;
        const char *text = s->head ? ((struct game_list_item *)s->cur->item)->text : NULL;
        rem -= buffer_wrap_height(buf, text, width);
        if (rem < 0) return;
        int kind = s->head ? ((struct game_list_item *)s->cur->item)->lines : 0;
        if (kind & 2) buffer_wrap_cent_4(buf, text, 0, rem, width);
        else buffer_wrap_3(buf, text, 0, rem, width);
        step_next(s);
    } while (rem > 0);
}

void LUI_THIS stringbox_on_scrolling(uint8_t *b, int a, int pos) { vcall2(b, VT_SCROLLED, a, pos); }

// ---- StringList: load ------------------------------------------------------------------------------------------------

// The game's text reader (an object on the stack, 0x160 bytes): made with the size of its line, opened on a file and the
// label of a section (0 if found), read line by line (NULL at the end), closed and unmade.
typedef void(LUI_THIS *reader_ctor_fn)(void *r, int size);
typedef int(LUI_THIS *reader_open_fn)(void *r, const char *file, const char *label);
typedef char *(LUI_THIS *reader_line_fn)(void *r);
typedef void(LUI_THIS *reader_fn)(void *r);

// A line's kind from its leading carets: "^" alone 3, "^^" 2 (a third caret is skipped too), "^" before text 1, else 0.
int stringlist_line_kind(char *line, char **text) {
    if (line[0] != '^') {
        *text = line;
        return 0;
    }
    if (line[1] == 0) {
        *text = line + 1;
        return 3;
    }
    if (line[1] != '^') {
        *text = line + 1;
        return 1;
    }
    *text = line[2] == '^' ? line + 3 : line + 2;
    return 2;
}

// Load: the list emptied first with `clear`; then the lines of the labelled section of the file, up to the next label
// (a line starting with '#' after the first line that does not): a blank line stops the taking of lines (they are still
// read), each line is expanded by parse_string, and one that then starts with '#' is skipped. 3 without a label, 1 if the
// file or section could not be opened or the list could not take a line or the file ended, 0 at the next label.
int LUI_THIS stringlist_load(struct game_strlist *l, const char *file, const char *label, int clear, int unused) {
    (void)unused;
    uint8_t reader[0x160];
    char buf[0x100];
    int taking = 1, started = 0, result = 1;
    GAME_FN(0x5fd880, reader_ctor_fn)(reader, 0x200);
    if (clear) strlist_remove_all(l);
    if (!label) {
        GAME_FN(0x5fd970, reader_fn)(reader);
        return 3;
    }
    if (GAME_FN(0x5fda00, reader_open_fn)(reader, file, label) == 0) {
        for (;;) {
            char *line = GAME_FN(0x5fdc10, reader_line_fn)(reader);
            if (!line) break;
            if (line[0] != '#') started = 1;
            else if (started) {
                result = 0;
                break;
            }
            if (line[0] == 0) {
                taking = 0;
                continue;
            }
            buf[0] = 0;
            game_parse_string(line, buf);
            if (buf[0] == '#' || !taking) continue;
            char *text;
            int kind = stringlist_line_kind(buf, &text);
            SB_F(l, 0x1c) = (int32_t)(intptr_t)text;
            SB_F(l, 0x20) = kind;
            SB_F(l, 0x24) = 0;
            if (strlist_add(l, 0)) break;
        }
        GAME_FN(0x5fd9d0, reader_fn)(reader);
    }
    GAME_FN(0x5fd970, reader_fn)(reader);
    return result;
}

// ---- Hooks ------------------------------------------------------------------------------------------------------------

#define TH_BYTES(off) 0x2b, 0x49, 0xfc, 0xe9, off  // sub ecx, [ecx-4]; jmp (the rel32's first byte)
static const struct hook listui_hooks[] = {
    UI_HOOK(0x6054d0, scroll_init, 0x8b, 0x44, 0x24, 0x14, 0x53, 0x55, 0x56),
    UI_HOOK(0x605840, scroll_init_rect, 0x8b, 0x44, 0x24, 0x04, 0x57, 0x85, 0xc0),
    UI_HOOK(0x605890, scroll_init_vert, 0x8b, 0x54, 0x24, 0x10, 0x85, 0xd2),
    UI_HOOK(0x6058d0, scroll_init_bar, 0x8b, 0x54, 0x24, 0x10, 0x85, 0xd2),
    UI_HOOK(0x605910, scroll_init_vert_nc, 0x8b, 0x54, 0x24, 0x10, 0xc7, 0x05, 0x24, 0x8e, 0x9b, 0x00, 0x01, 0x00, 0x00, 0x00),
    UI_HOOK(0x605d90, scroll_on_mouse_move, 0x83, 0xec, 0x14, 0x53, 0x55, 0x56),  // sub esp, 0x14; push ebx; push ebp; push esi
    UI_HOOK(0x6069a0, scroll_on_button_pressed, 0x53, 0x55, 0x56, 0x8b, 0xf1, 0x57),
    UI_HOOK(0x60a670, listbox_attach, 0x8b, 0x44, 0x24, 0x04, 0x53, 0x55, 0x56),
    UI_HOOK(0x60aa60, listbox_on_left_down, 0x53, 0x55, 0x8b, 0xe9, 0x56, 0x57),
    UI_HOOK(0x60af90, listbox_on_key_down, 0x83, 0xec, 0x14, 0x53, 0x55, 0x56),
    UI_HOOK(0x60c5d0, listbox_on_scrolling, 0x53, 0x55, 0x56, 0x8b, 0xf1, 0x57),
    UI_HOOK(0x60c7c0, listbox_on_dialog_focus, 0xc2, 0x04, 0x00, 0x90, 0x90),  // ret 4 (and two bytes of padding)
    UI_HOOK(0x60c920, listbox_item, 0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56),
    UI_HOOK(0x60c9b0, listbox_update_changes, 0xa1, 0x28, 0x7b, 0x9b, 0x00, 0x53),
    UI_HOOK(0x60cbc0, listbox_on_mouse_move, 0x51, 0x53, 0x55, 0x56, 0x57),
    UI_HOOK(0x60cf50, th_redraw, TH_BYTES(0xf8), 0xf3, 0xff, 0xff),
    UI_HOOK(0x60cf70, th_mouse_move, TH_BYTES(0x48), 0xfc, 0xff, 0xff),
    UI_HOOK(0x60cf80, th_mouse_leave, TH_BYTES(0x88), 0xfe, 0xff, 0xff),
    UI_HOOK(0x60cf90, th_left_down, TH_BYTES(0xc8), 0xda, 0xff, 0xff),
    UI_HOOK(0x60cfa0, th_right_down, TH_BYTES(0x78), 0xda, 0xff, 0xff),
    UI_HOOK(0x60cfb0, th_key_down, TH_BYTES(0xd8), 0xdf, 0xff, 0xff),
    UI_HOOK(0x60cfc0, th_left_double, TH_BYTES(0x48), 0xf7, 0xff, 0xff),
    UI_HOOK(0x60cfe0, th_scrolled, TH_BYTES(0xb8), 0xf6, 0xff, 0xff),
    UI_HOOK(0x60cff0, th_scrolling, TH_BYTES(0xd8), 0xf5, 0xff, 0xff),
    UI_HOOK(0x60d000, th_focus, TH_BYTES(0xb8), 0xf7, 0xff, 0xff),
    UI_HOOK(0x60d040, th_dlg_attach, TH_BYTES(0x28), 0xd6, 0xff, 0xff),
    UI_HOOK(0x6292d0, stringbox_init, 0x51, 0x53, 0x55, 0x8b, 0xd9, 0x56),
    UI_HOOK(0x629490, stringbox_add_fixup, 0x83, 0xec, 0x08, 0x53, 0x55),
    UI_HOOK(0x629710, stringbox_add, 0x8b, 0x44, 0x24, 0x04, 0x56),
    UI_HOOK(0x629750, stringbox_add_special, 0x8b, 0x44, 0x24, 0x04, 0x56),
    UI_HOOK(0x629780, stringbox_clear, 0x51, 0x53, 0x55, 0x56, 0x57),
    UI_HOOK(0x629a70, stringbox_clip_ids, 0x83, 0xec, 0x0c, 0x8b, 0x81, 0x78, 0x2b, 0x00, 0x00),
    UI_HOOK(0x629b70, stringbox_on_redraw, 0x83, 0xec, 0x08, 0x53, 0x8b, 0xd9),
    UI_HOOK(0x608980, stringlist_load, 0x6a, 0xff, 0x68, 0xab, 0x2e, 0x66, 0x00),  // push -1; push handler
};
struct hook_module listui_module = {"listui", listui_hooks, UI_HOOK_COUNT(listui_hooks), NULL, NULL, -1};
