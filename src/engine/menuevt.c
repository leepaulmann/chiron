// The Menu (menu bar) and PullDown (drop-down menu) classes' event handlers and the functions that add and
// rename lines and titles: what menu.c left because they open and close windows, run the message loop
// (do_all_tasks_2, flush_input, do_all_draws), allocate a line's text or a title's PullDown, or call
// through vtables a check cannot put back. They are hooked the way the rebuilt screens are (src/ui/ui.h):
// the same code in on and shadow mode, no check, checked by the scenes (menu_bar, menubar_popup,
// menubar_update, menuevt, basewin_rest's garrison menu, the map's right-click menu, prodpicker_many). The module is
// its own (`menuevt`), so CHIRON_SKIP=menuevt gives them all back to the original.
//
// Reimplemented from terranx.exe 2.0's disassembly; the names are the inventory's (OpenSMACX's and
// Thinker's), and neither reference lays these functions out. Quirks kept: add_item and add_menu leave the
// count raised when the text is missing, the id is -1 or the id is taken; add_item writes the new line at
// the count, not at the first free line its search found; both cut the caller's text at a '|' while they
// work, and leave it cut when the second allocation fails; a PullDown's Up key wraps from the first line to
// the last but its Down key can leave the selection past the end when it started there; Menu's Left and
// Right keys step through the Spot list's rectangles by index, while its hotkeys read the rectangle of the
// title's index; the PullDown's show reads the selected line's flags even past the 64 lines.
//
// The game's quiet holds on flush_input, do_all_draws and the message pump stay in front: every call of
// them here goes through the game's address.
//
// Left with the original, with the reason:
//   PullDown_operator_delete (0x5fa790) and the Menu's twin (the Buffer-side thunks to the scalar
//   deleters): only a delete through the Buffer base would reach them, and the game never makes one.
//   The dead code between the functions (0x5fae70, Menu's title clearing: no caller).
//   Written here but unhooked, since no scene reaches them or a plant in them changed no snap or state
//   (a trace of 18 scenes, menu_bar, menubar_popup, menubar_update and menuevt among them, saw no call of the
//   first four): Menu_init (0x5fadd0) and Menu_compute (0x5fb9c0), reached only through the Menu class's own
//   vtable, while the game's one Menu, the AlphaMenu, has its own init and layout; Menu_on_key_click
//   (0x5fbf00), which the AlphaMenu inherits (vtable 0x66edec) but keys go to the PullDown that is down, whose
//   parent is not the Menu; Menu_on_mouse_move (0x5fc680), called by the AlphaMenu's mouse move (alphamenu.c)
//   only while a PullDown is down, when the PullDown has the mouse; Menu_set_def_font (0x5faee0), called once at
//   start, whose Font only the Menu class's own vtable functions read (a plant that kept it unset changed
//   nothing). Their hook entries are kept in menuevt_unhooked.
//   hide_menus (0x5fc620) is hooked: the main screen's MENU button handler calls it while the column is up, and
//   menu_hide.scene calls that handler (iface_btn_1003) with GAME's PullDown down (its plant, the PullDown left
//   open, changed the hidden snap and its flips).
#include <ctype.h>
#include <stdint.h>
#include <string.h>

#include "../ui/ui.h"
#include "buffer.h"
#include "game.h"
#include "menu.h"
#include "text.h"
#include "win.h"

#define STD __attribute__((stdcall))

enum {
    // Globals.
    PD_GAP = 0x696e1c,         // the gap above a PullDown's first line
    PD_LEFT = 0x696e04,        // the left space of a line's text
    PD_FONT = 0x9b7b68,        // the PullDown's Font
    MENU_FONT = 0x9b7b94,      // the Menu's Font
    FONT_DEFAULT = 0x9bb484,   // the game's default Font
    MENU_HOT = 0x696e3c,       // the title under the mouse in the AlphaMenu (-1 none)
    MENU_LAST_X = 0x9b7b84, MENU_LAST_Y = 0x9b7b80,  // where the mouse last was over a Menu
    PD_BY_KEY = 0x9b7b6c,      // the PullDown's selection was moved by a key
    PD_SHOWN = 0x9b7b78,       // the PullDown being shown
    PD_POS_A = 0x9b7b70, PD_POS_B = 0x9b7b74,
    PRESS1 = 0x9b7abc, PRESS2 = 0x9b7ac0,  // the windows that have the mouse's presses
    SCREEN_W = 0x9b7b1c, SCREEN_H = 0x9b7b20,
    HWND_WORD = 0x9b7b28,
    TITLE_PAD = 0x696e40,      // two spaces after a title
    SPACE_A = 0x696e48, SPACE_B = 0x696e4c, SPACE_C = 0x696e50, SPACE_D = 0x696e54, SPACE_E = 0x696e58,
    // The game's functions called here: the allocator, operator new, tolower and toupper, and the message
    // loop's entries (at their game addresses, so the quiet holds see them).
    MEM_GET = 0x5d4510, OP_NEW = 0x64558a, TO_LOWER = 0x6466ef, TO_UPPER = 0x64628f,
    DO_ALL_TASKS_2 = 0x5fc9f0, DO_ALL_DRAWS = 0x5fcbb0, FLUSH_INPUT = 0x5fd120,
    PD_UPDATE = 0x5f9f60, GW_RESIZE = 0x5d5540,
    // Imports.
    IMP_PT_IN_RECT = 0x6692cc, IMP_CLIENT_TO_SCREEN = 0x6692d0, IMP_SCREEN_TO_CLIENT = 0x6692d4,
    // Vtable slots.
    VT_DELETE = 0x0, VT_FOCUS = 0x4, VT_CLOSE = 0x8, VT_CAPTURE_LOST = 0x10, VT_LET_GO_FREE = 0x1c,
    VT_LEFT_DOWN = 0x50, VT_LET_GO_KEEP = 0x5c, VT_KEY = 0x64, VT_MODAL = 0xe4, VT_MODAL_END = 0xe8,
    VT_REDRAW = 0xf8, VT_LAYOUT = 0x170, VT_INIT_DONE = 0x174, VT_PD_POS = 0x178,
    // Fields past the layouts game.h names.
    F_PRESS_OBJ = 0x88,  // a Win's object to let go of after a pick
    F_BUF_964 = 0x964,
    // Line and title flags.
    LINE_SHOWN = 1, LINE_GREY = 2, LINE_SEP = 4, TITLE_SHOWN = 1, TITLE_RIGHT = 4,
    MENU_KEEP_OPEN = 1, MENU_KEEP_BAR = 4,
    KEY_SHIFTED = 0x40000,
};

static int32_t *w32(uint32_t addr) { return (int32_t *)game_at(addr); }
static void *import(uint32_t addr) { return *(void **)game_at(addr); }
static int32_t *field(void *o, int off) { return (int32_t *)((uint8_t *)o + off); }

static int vcall0(void *o, int slot) { return UI_VCALL(int(UI_THIS *)(void *), o, slot); }
static int vcall1(void *o, int slot, int a) { return UI_VCALL(int(UI_THIS *)(void *, int), o, slot, a); }
static int vcall2(void *o, int slot, int a, int b) { return UI_VCALL(int(UI_THIS *)(void *, int, int), o, slot, a, b); }
static int vcall3(void *o, int slot, int a, int b, int c) {
    return UI_VCALL(int(UI_THIS *)(void *, int, int, int), o, slot, a, b, c);
}
static int vcall_pp(void *o, int slot, int32_t *a, int32_t *b) {
    return UI_VCALL(int(UI_THIS *)(void *, int32_t *, int32_t *), o, slot, a, b);
}

static char *mem_get(size_t n) { return ((char *(*)(size_t))game_at(MEM_GET))(n); }
static int to_lower(int c) { return ((int (*)(int))game_at(TO_LOWER))(c); }
static int to_upper(int c) { return ((int (*)(int))game_at(TO_UPPER))(c); }
static void do_all_tasks_2(void *w) { ((void (*)(void *))game_at(DO_ALL_TASKS_2))(w); }
static void do_all_draws(void) { ((void (*)(void))game_at(DO_ALL_DRAWS))(); }
static void flush_input(void) { ((void (*)(void))game_at(FLUSH_INPUT))(); }
static void pd_update(struct game_pulldown *pd, int old, int sel) {
    ((void(UI_THIS *)(void *, int, int))game_at(PD_UPDATE))(pd, old, sel);
}
static int pt_in_rect(const int32_t *r, int x, int y) {
    return ((int(STD *)(const int32_t *, int, int))import(IMP_PT_IN_RECT))(r, x, y);
}
static void client_to_screen(int32_t *pt) {
    ((int(STD *)(uint32_t, int32_t *))import(IMP_CLIENT_TO_SCREEN))((uint32_t)*w32(HWND_WORD), pt);
}
static void screen_to_client(int32_t *pt) {
    ((int(STD *)(uint32_t, int32_t *))import(IMP_SCREEN_TO_CLIENT))((uint32_t)*w32(HWND_WORD), pt);
}
static int line_height(const struct font *f) { return f->first < 0 ? f->ascent : f->height + f->first; }

// winplumb.c's.
void UI_THIS win_hide(struct game_win *w);

// The object a window was given to be told of a pick: kept if it says so (slot 0x5c), else freed (0x1c).
static void let_go_press_obj(struct game_win *parent) {
    if (!parent) return;
    void *o = *(void **)field(parent, F_PRESS_OBJ);
    if (o && !vcall0(o, VT_LET_GO_KEEP)) vcall0(o, VT_LET_GO_FREE);
}

// A line's or a title's text from `text`: the part before a '|' (cut there while this runs), with the letter
// after an '&' (not "& ") as the key that picks it, the '&' left out ("&&" keeps the second '&' and has no
// key). Fills `out` (already allocated, emptied) and `*hotkey`.
void menuevt_copy_label(char *out, char **hotkey, char *text) {
    char *amp = strchr(text, '&');
    if (amp && amp[1] != ' ') {
        out[0] = 0;
        *amp = 0;
        strcat(out, text);
        *amp = '&';
        if (amp[1] != '&') *hotkey = out + strlen(out);
        strcat(out, amp + 1);
    } else {
        strcat(out, text);
    }
}

// ---- PullDown ----------------------------------------------------------------------------------------------

// Add a line: 0 done, 1 too many or the id taken, 3 no text or id -1, 4 out of memory, 0xc the slot at the
// count already has text.
int UI_THIS pulldown_add_item(struct game_pulldown *pd, int id, char *text) {
    int count = ++pd->count;
    if (count > 64) {
        pd->count = count - 1;
        return 1;
    }
    if (!text || id == -1) return 3;
    for (int i = 0; i < 64; i++) {
        if (pd->items[i].id == -1) break;
        if (pd->items[i].id == id) return 1;
    }
    struct game_pd_item *it = &pd->items[count - 1];
    it->id = id;
    if (it->text) return 0xc;
    char *bar = strchr(text, '|');
    if (bar) *bar = 0;
    it->text = mem_get(strlen(text) + 1);
    if (!it->text) goto fail;
    it->text[0] = 0;
    it->hotkey = NULL;
    menuevt_copy_label(it->text, &it->hotkey, text);
    if (bar) {
        it->tail = mem_get(strlen(bar + 1) + 1);
        if (!it->tail) goto fail;
        it->tail[0] = 0;
        strcat(it->tail, bar + 1);
        *bar = '|';
    }
    it->flags = LINE_SHOWN;
    pd->dirty = 1;
    pulldown_compute_length(pd, text);
    pd->shown++;
    return 0;
fail:
    it->id = -1;
    pd->count--;
    return 4;
}

// Give the line with this id new text (and key text after a '|'): 0 done, 3 no text, 4 out of memory, 0xb no
// such line.
int UI_THIS pulldown_rename_item(struct game_pulldown *pd, int id, char *text) {
    if (!text) return 3;
    int i;
    for (i = 0; i < 64; i++) {
        if (pd->items[i].id == -1) return 0xb;
        if (pd->items[i].id == id) break;
    }
    if (i == 64) return 0xb;
    char *bar = strchr(text, '|');
    if (bar) *bar = 0;
    struct game_pd_item *it = &pd->items[i];
    if (it->text) {
        game_free(it->text);
        it->text = NULL;
    }
    if (it->tail) {
        game_free(it->tail);
        it->tail = NULL;
    }
    it->text = mem_get(strlen(text) + 1);
    if (!it->text) return 4;
    it->text[0] = 0;
    it->hotkey = NULL;
    menuevt_copy_label(it->text, &it->hotkey, text);
    if (bar) {
        it->tail = mem_get(strlen(bar + 1) + 1);
        if (!it->tail) return 4;
        it->tail[0] = 0;
        strcat(it->tail, bar + 1);
        *bar = '|';
    }
    pulldown_compute_length(pd, text);
    pd->dirty = 1;
    return 0;
}

// Empty every line (the inventory's UNK4).
void UI_THIS pulldown_clear(struct game_pulldown *pd) {
    for (int i = 0; i < 64; i++) {
        struct game_pd_item *it = &pd->items[i];
        if (it->text) {
            game_free(it->text);
            it->text = NULL;
        }
        if (it->tail) {
            game_free(it->tail);
            it->tail = NULL;
        }
        it->id = -1;
        it->flags = 0;
    }
    pd->ff18 = 0;
    pd->count = 0;
    pd->shown = 0;
    pd->dirty = 1;
}

// Drop the PullDown down at (x, y) and run it as a modal window until a line is picked or it is closed:
// sized to its lines first if they changed, kept on the screen, given the mouse's press if it is a top-level
// window and no window has one. A pick of a line that isn't greyed is told to the Menu that owns it. Answers
// the selected line (-1 none).
int UI_THIS pulldown_show(struct game_pulldown *pd, int x, int y, int cb) {
    pd->ff1c = cb;
    if (pd->dirty) {
        int gap = *w32(PD_GAP);
        int w = pd->width + 2 * (gap + *w32(PD_LEFT));
        int h = pd->shown * line_height(*(struct font **)game_at(PD_FONT)) + 2 * gap;
        if (w != pd->buf.width || h != -pd->buf.neg_height) {
            ((int(UI_THIS *)(void *, int, int, int))game_at(GW_RESIZE))(pd, w, h, 0);
            pd->sel = -1;
        }
    }
    pd->sel = -1;
    int sw = *w32(SCREEN_W), sh = *w32(SCREEN_H);
    if (pd->win.parent) {
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        if (pd->buf.width + x > sw) x = sw - pd->buf.width;
        if (y - pd->buf.neg_height > sh) y = pd->buf.neg_height + sh;
    } else {
        x++, y++;
        if (pd->buf.width + x > sw) x -= pd->buf.width;
        if (y - pd->buf.neg_height > sh) y += pd->buf.neg_height;
        if (x < 0) x = 0;
        if (y < 0) y = 0;
    }
    *w32(PD_POS_A) = 0;
    *w32(PD_POS_B) = 0;
    win_move(&pd->win, x, y);
    if (!pd->win.parent && !*w32(PRESS1)) {
        *(void **)game_at(PRESS1) = pd;
        *w32(PRESS2) = 0;
    }
    *(void **)game_at(PD_SHOWN) = pd;
    vcall3(pd, VT_MODAL, 1, cb, 0);
    *w32(PD_SHOWN) = 0;
    if (!pd->win.parent) {
        if (*(void **)game_at(PRESS1) == pd) {
            *w32(PRESS1) = 0;
            vcall0(pd, VT_CAPTURE_LOST);
        }
        if (*(void **)game_at(PRESS2) == pd) *w32(PRESS2) = 0;
    }
    win_hide(&pd->win);
    do_all_draws();
    int sel = pd->sel;
    if (sel != -1 && pd->menu && !(pd->items[sel].flags & LINE_GREY)) {
        if (sel < 64) menu_event(pd->menu, pd->items[sel].id);
        else menu_event(pd->menu, -1);
    }
    return pd->sel;
}

// Take the PullDown down: its modal loop ends, it is hidden and the screen redrawn.
void UI_THIS pulldown_hide(struct game_pulldown *pd) {
    vcall0(pd, VT_MODAL_END);
    win_hide(&pd->win);
    do_all_draws();
}

// A press outside the lines closes the PullDown and is passed on to the Menu that owns it (in its own
// coordinates).
void UI_THIS pulldown_on_left_down(struct game_pulldown *pd, int x, int y) {
    int32_t r[4];
    memcpy(r, pd->buf.full, sizeof r);
    if (pt_in_rect(r, x, y)) return;
    vcall0(pd, VT_CLOSE);
    flush_input();
    do_all_tasks_2(pd);
    pd->sel = -1;
    struct game_menu *m = pd->menu;
    if (m) vcall2(m, VT_LEFT_DOWN, pd->win.inner[0] - m->win.inner[0] + x, pd->win.inner[1] - m->win.inner[1] + y);
}

// The mouse over the lines: the shown line under it (not a separator) becomes the selection.
void UI_THIS pulldown_mouse_move(struct game_pulldown *pd, int x, int y) {
    (void)x;
    int old = pd->sel;
    int row = (y - *w32(PD_GAP)) / line_height(*(struct font **)game_at(PD_FONT));
    pd->sel = row;
    int i, count = pd->count;
    if (row < 0) {
        i = count;
    } else {
        int n = -1;
        for (i = 0; i < count; i++) {
            if (pd->items[i].flags & LINE_SHOWN) n++;
            if (n == pd->sel) break;
        }
    }
    if (i == count) {
        pd->sel = -1;
    } else {
        pd->sel = i;
        if (pd->items[i].flags & LINE_SEP) pd->sel = -1;
    }
    pd_update(pd, old, pd->sel);
}

static int line_usable(const struct game_pd_item *it) { return (it->flags & LINE_SHOWN) && !(it->flags & LINE_SEP); }

// Keys (`ch` the character, `key` the virtual key with its shift bits): Return picks the selection, Escape
// closes with none, Up and Down (and the keypad's 8 and 2) move it over the usable lines, and a line's letter
// picks it. Other keys go to the parent window.
int UI_THIS pulldown_on_key_click(struct game_pulldown *pd, int ch, int key) {
    int k = key & ~KEY_SHIFTED;
    int old = pd->sel;
    switch (k) {
    case 13:
        vcall0(pd, VT_MODAL_END);
        return 1;
    case 27:
        pd->sel = -1;
        vcall0(pd, VT_MODAL_END);
        return 1;
    case 38:
    case 104: {
        pd->sel = old <= 0 ? pd->count - 1 : old - 1;
        int i = pd->sel;
        while (i >= 0 && !line_usable(&pd->items[i])) i--;
        pd->sel = i < 0 ? -1 : i;
        *w32(PD_BY_KEY) = 1;
        pd_update(pd, old, pd->sel);
        return 1;
    }
    case 40:
    case 98: {
        int count = pd->count;
        pd->sel = old == count - 1 ? 0 : old + 1;
        int i = pd->sel;
        while (i < count && !line_usable(&pd->items[i])) i++;
        pd->sel = i == count ? -1 : i;
        *w32(PD_BY_KEY) = 1;
        pd_update(pd, old, pd->sel);
        return 1;
    }
    }
    for (int i = 0; i < pd->count; i++) {
        struct game_pd_item *it = &pd->items[i];
        if (!(it->flags & LINE_SHOWN) || (it->flags & LINE_GREY) || !it->hotkey) continue;
        if (to_lower(ch) == *it->hotkey || to_upper(ch) == *it->hotkey) {
            pd->sel = i;
            vcall0(pd, VT_REDRAW);
            vcall0(pd, VT_MODAL_END);
            return 1;
        }
    }
    if (pd->win.parent) vcall2(pd->win.parent, VT_KEY, ch, k);
    return 0;
}

// The mouse over the PullDown: over the lines it moves the selection; elsewhere the selection is dropped and
// the Menu that owns it is told where the mouse is (on the screen), so that moving onto another title opens
// that title's PullDown.
void UI_THIS pulldown_on_mouse_move(struct game_pulldown *pd, int x, int y) {
    if (in_box_2(x, y, pd->buf.full)) {
        pulldown_mouse_move(pd, x, y);
        return;
    }
    if (pd->sel != -1) {
        pd->sel = -1;
        vcall0(pd, VT_REDRAW);
    }
    if (pd->menu) {
        int32_t sx = x, sy = y;
        win_client_to_screen_2(&pd->win, &sx, &sy);
        menu_mouse_move(pd->menu, sx, sy);
    }
}

// ---- Menu ----------------------------------------------------------------------------------------------------

// Close the open title's PullDown: the bar is redrawn and the input and the message loop flushed.
static void close_open(struct game_menu *m) {
    struct game_pulldown **pd = &m->entries[m->open].pd;
    vcall0(*pd, VT_CLOSE);
    m->open = -1;
    *w32(MENU_HOT) = -1;
    vcall0(m, VT_REDRAW);
    flush_input();
    do_all_tasks_2(*pd);
    do_all_tasks_2(m);
}

// After a pick: the bar is taken down unless it is kept, and the pick told to the Menu's function, after which
// the parent's press object is let go.
static void tell_pick(struct game_menu *m, int id) {
    if (!(m->flags & MENU_KEEP_BAR)) vcall0(m, VT_CLOSE);
    if (m->proc) {
        m->proc(id);
        let_go_press_obj(m->win.parent);
    }
}

// Set the bar up over the top of its parent's client area, twice the Font's height tall: 0 done, 3 no
// parent, 7 no Font, else GraphicWin_init's answer.
int UI_THIS menu_init(struct game_menu *m, struct game_win *parent) {
    if (!parent) return 3;
    m->flags = 0;
    struct font *f = *(struct font **)game_at(MENU_FONT);
    if (!f) {
        f = *(struct font **)game_at(FONT_DEFAULT);
        *(struct font **)game_at(MENU_FONT) = f;
        if (!f) return 7;
    }
    int h = f->height * 2;
    int r = graphic_win_init(&m->win, parent->inner[0], parent->inner[1] - h, parent->inner[2] - parent->inner[0], h, NULL, 0x8020,
                             parent, NULL, NULL);
    if (r) return r;
    *field(m, F_BUF_964) = 0;
    vcall0(m, VT_INIT_DONE);
    vcall1(m, VT_FOCUS, 0);
    return 0;
}

// The Menus' Font; every Menu is laid out again (Win_adjust_menus).
void menu_set_def_font(void *font) {
    *(void **)game_at(MENU_FONT) = font;
    ((void (*)(void))game_at(0x5f0520))();
}

// Add a title with an empty PullDown (at the right end if `right`): 0 done, 1 too many or the id taken, 3 no
// text or id -1, 4 out of memory.
int UI_THIS menu_add_menu(struct game_menu *m, int id, char *text, int right) {
    int count = ++m->count;
    if (count > 15) {
        m->count = count - 1;
        return 1;
    }
    if (!text || id == -1) return 3;
    for (int i = 0; i < 15; i++) {
        if (m->entries[i].id == -1) break;
        if (m->entries[i].id == id) return 1;
    }
    struct game_menu_entry *e = &m->entries[count - 1];
    e->id = id;
    if (e->text) game_free(e->text);
    e->text = mem_get(strlen(text) + 3);
    if (!e->text) goto fail;
    e->text[0] = 0;
    e->hotkey = NULL;
    menuevt_copy_label(e->text, &e->hotkey, text);
    strcat(e->text, (const char *)game_at(TITLE_PAD));
    if (e->pd) vcall1(e->pd, VT_DELETE, 1);
    struct game_pulldown *pd = ((void *(*)(size_t))game_at(OP_NEW))(sizeof(struct game_pulldown));
    if (pd) pd = pulldown_ctor(pd);
    e->pd = pd;
    if (!pd) goto fail;
    pulldown_init(&pd->win, (int)(intptr_t)m);
    e->flags = right ? TITLE_SHOWN | TITLE_RIGHT : TITLE_SHOWN;
    vcall0(m, VT_LAYOUT);
    return 0;
fail:
    m->count--;
    return 4;
}

// Add a line to the PullDown of the title with this id (0xb if there is none).
int UI_THIS menu_add_menu_item(struct game_menu *m, int menu_id, int id, char *text) {
    int i;
    for (i = 0; i < 15; i++) {
        if (m->entries[i].id == -1) return 0xb;
        if (m->entries[i].id == menu_id) break;
    }
    if (i == 15) return 0xb;
    return pulldown_add_item(m->entries[i].pd, id, text);
}

// A line was picked (its id, -1 none): the open PullDown is closed and the pick told.
void UI_THIS menu_event(struct game_menu *m, int id) {
    if (m->open != -1) close_open(m);
    tell_pick(m, id);
}

// Lay the titles out (slot 0x170): left to right after a space, those marked for the right end from the right
// edge leftwards; each shown title gets a rectangle in the Spot list (its id the title's index).
void UI_THIS menu_compute(struct game_menu *m) {
    struct font *f = *(struct font **)game_at(MENU_FONT);
    if (!f) {
        f = *(struct font **)game_at(FONT_DEFAULT);
        *(struct font **)game_at(MENU_FONT) = f;
        if (!f) return;
    }
    spot_init(&m->spots, m->count);
    int right = m->buf.width - font_width(*(struct font **)game_at(MENU_FONT), (const char *)game_at(SPACE_A));
    int h = (*(struct font **)game_at(MENU_FONT))->height * 2;
    int x = font_width(*(struct font **)game_at(MENU_FONT), (const char *)game_at(SPACE_B));
    for (int i = 0; i < m->count; i++) {
        struct game_menu_entry *e = &m->entries[i];
        if (!(e->flags & TITLE_SHOWN)) continue;
        int tw = font_width(*(struct font **)game_at(MENU_FONT), e->text);
        if (e->flags & TITLE_RIGHT) {
            right -= tw;
            spot_add(&m->spots, i, 0, right, 0, tw, h);
        } else {
            spot_add(&m->spots, i, 0, x, 0, tw, h);
            x += tw;
        }
    }
}

// The left button let go over the bar but not on a title, with a PullDown down: the PullDown is closed and
// its selection, if any, picked.
void UI_THIS menu_on_left_up(struct game_menu *m, int x, int y) {
    if (m->open == -1) return;
    int hit;
    if (spot_check(&m->spots, x, y, &hit, NULL) != -1) return;
    int open = m->open;
    if (open != -1) close_open(m);
    do_all_draws();
    struct game_pulldown **pd = &m->entries[open].pd;
    int sel = pulldown_get_selected(*pd);
    if (sel == -1) return;
    int id = sel < 64 ? (*pd)->items[sel].id : -1;
    if (m->open != -1) close_open(m);
    tell_pick(m, id);
}

// Where a title's PullDown drops (the bar's client coordinates): under the title, a space to its left.
static void drop_point(struct game_menu *m, int title, uint32_t space, int32_t *pt) {
    int tw = buffer_text_width(&m->buf, (const char *)game_at(space));
    pt[0] = m->spots.rects[title].rect[0] - tw;
    pt[1] = -m->buf.neg_height;
}

// A press on the bar: on the open title (or off the titles) it closes the PullDown (and the bar unless it is
// kept); on another title it opens that title's PullDown under it.
void UI_THIS menu_on_left_down(struct game_menu *m, int x, int y) {
    int hit;
    *w32(MENU_HOT) = -1;
    int r = spot_check(&m->spots, x, y, &hit, NULL);
    int open = m->open;
    if (r == -1 ? open != -1 : open == hit) {
        if (open != -1) close_open(m);
        if (!(m->flags & MENU_KEEP_BAR)) vcall0(m, VT_CLOSE);
        return;
    }
    if (r == -1) return;
    if (open != -1) close_open(m);
    m->open = hit;
    int32_t pt[2];
    drop_point(m, hit, SPACE_C, pt);
    win_client_to_screen_2(&m->win, &pt[0], &pt[1]);
    vcall0(m, VT_REDRAW);
    *w32(PD_BY_KEY) = 0;
    vcall_pp(m, VT_PD_POS, &pt[0], &pt[1]);
    pulldown_show(m->entries[m->open].pd, pt[0], pt[1], 0);
}

// The mouse (on the screen) moved while a PullDown is down: over another title, unless the bar keeps the open
// one, that title's PullDown replaces it.
void UI_THIS menu_mouse_move(struct game_menu *m, int x, int y) {
    if (m->open == -1) return;
    if (*w32(MENU_LAST_X) == x && *w32(MENU_LAST_Y) == y) return;
    *w32(MENU_LAST_X) = x;
    *w32(MENU_LAST_Y) = y;
    int32_t pt[2] = {x, y};
    screen_to_client(pt);
    int hit;
    if (spot_check(&m->spots, pt[0], pt[1], &hit, NULL) == -1) return;
    if (m->open == hit || (m->flags & MENU_KEEP_OPEN)) return;
    vcall0(m->entries[m->open].pd, VT_CLOSE);
    m->open = hit;
    drop_point(m, hit, SPACE_D, pt);
    client_to_screen(pt);
    vcall0(m, VT_REDRAW);
    int32_t px = pt[0], py = pt[1];
    vcall_pp(m, VT_PD_POS, &px, &py);
    pulldown_show(m->entries[m->open].pd, px, py, 0);
}

// Keys with a PullDown down: Alt or Escape closes it, Return picks its selection, Left and Right (and the
// keypad's 4 and 6) move to the next title. A title's letter opens its PullDown. Answers 1 if the key was used.
int UI_THIS menu_on_key_click(struct game_menu *m, int ch, int key) {
    int open = m->open;
    if (open != -1 && (key & ~KEY_SHIFTED) == 0x12) {
        close_open(m);
        return 1;
    }
    if (open != -1) {
        int i;
        switch (key) {
        case 13: {
            struct game_pulldown **pd = &m->entries[open].pd;
            close_open(m);
            do_all_draws();
            int sel = pulldown_get_selected(*pd);
            if (sel == -1) return 1;
            int id = sel < 64 ? (*pd)->items[sel].id : -1;
            menu_hide_menus(m);
            tell_pick(m, id);
            return 1;
        }
        case 27:
            close_open(m);
            return 1;
        case 37:
        case 100:
            i = open;
            if (i == 0) i = m->count;
            i--;
            goto step;
        case 39:
        case 102:
            i = open == m->count - 1 ? 0 : open + 1;
        step: {
            int32_t pt[2] = {m->spots.rects[i].rect[0], m->spots.rects[i].rect[1]};
            client_to_screen(pt);
            *w32(PD_BY_KEY) = 1;
            menu_mouse_move(m, pt[0], pt[1]);
            return 1;
        }
        }
    }
    int i;
    for (i = 0; i < m->count; i++) {
        const char *hk = m->entries[i].hotkey;
        if (hk && (to_lower(ch) == *hk || to_upper(ch) == *hk)) break;
    }
    if (i >= m->count) return 0;
    if (m->open != -1) close_open(m);
    m->open = i;
    int32_t pt[2];
    drop_point(m, m->open, SPACE_E, pt);
    client_to_screen(pt);
    flush_input();
    vcall0(m, VT_REDRAW);
    *w32(PD_BY_KEY) = 1;
    pulldown_show(m->entries[m->open].pd, pt[0], pt[1], 0);
    return 1;
}

// Close the open title's PullDown, if any.
void UI_THIS menu_hide_menus(struct game_menu *m) {
    if (m->open != -1) close_open(m);
}

// The mouse over the bar (client coordinates passed on as they come: the PullDowns' moves are on the screen).
void UI_THIS menu_on_mouse_move(struct game_menu *m, int x, int y) { menu_mouse_move(m, x, y); }

// ---- The hooks -----------------------------------------------------------------------------------------------

static const struct hook menuevt_hooks[] = {
    UI_HOOK(0x5f89d0, pulldown_add_item, 0x51, 0x53, 0x8b, 0xd9, 0x55, 0x56),  // push ecx; push ebx; mov ebx, ecx; push ebp; push esi
    UI_HOOK(0x5f8e50, pulldown_rename_item, 0x51, 0x53, 0x55, 0x56, 0x8b, 0x74, 0x24, 0x18),
    UI_HOOK(0x5f9100, pulldown_clear, 0x53, 0x55, 0x8b, 0xe9, 0x56, 0x57),
    UI_HOOK(0x5f9170, pulldown_show, 0x8b, 0x44, 0x24, 0x0c, 0x53, 0x56),
    UI_HOOK(0x5f93a0, pulldown_hide, 0x56, 0x8b, 0xf1, 0x8b, 0x06, 0xff, 0x90, 0xe8, 0x00, 0x00, 0x00),
    UI_HOOK(0x5f93c0, pulldown_on_left_down, 0x83, 0xec, 0x10, 0x53, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x5f9590, pulldown_mouse_move, 0x8b, 0x44, 0x24, 0x08, 0x8b, 0x15, 0x1c, 0x6e, 0x69, 0x00),
    UI_HOOK(0x5f9640, pulldown_on_key_click, 0x8b, 0x44, 0x24, 0x08, 0x53, 0x25, 0xff, 0xff, 0xfb, 0xff),
    UI_HOOK(0x5fa6b0, pulldown_on_mouse_move, 0x8b, 0x54, 0x24, 0x04, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x5faef0, menu_add_menu, 0x6a, 0xff, 0x68, 0x2d, 0x2d, 0x66, 0x00),
    UI_HOOK(0x5fb100, menu_add_menu_item, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c),
    UI_HOOK(0x5fb830, menu_event, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x24, 0x0a, 0x00, 0x00),
    UI_HOOK(0x5fbac0, menu_on_left_up, 0x53, 0x55, 0x56, 0x8b, 0xf1, 0x83, 0xcd, 0xff),
    UI_HOOK(0x5fbc20, menu_on_left_down, 0x51, 0x8b, 0x54, 0x24, 0x08, 0x53),
    UI_HOOK(0x5fbdb0, menu_mouse_move, 0x83, 0xec, 0x0c, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x5fc620, menu_hide_menus, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x24, 0x0a, 0x00, 0x00),
};

// Written but unhooked (see the header): no scene shows a plant in them. Their hook entries are kept here.
static const struct hook menuevt_unhooked[] __attribute__((unused)) = {
    UI_HOOK(0x5fadd0, menu_init, 0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c),
    UI_HOOK(0x5faee0, menu_set_def_font, 0x8b, 0x44, 0x24, 0x04, 0xa3, 0x94, 0x7b, 0x9b, 0x00),
    UI_HOOK(0x5fb9c0, menu_compute, 0x83, 0xec, 0x10, 0xa1, 0x94, 0x7b, 0x9b, 0x00),
    UI_HOOK(0x5fbf00, menu_on_key_click, 0x83, 0xec, 0x08, 0x53, 0x55, 0x56),
    UI_HOOK(0x5fc680, menu_on_mouse_move, 0x8b, 0x44, 0x24, 0x08, 0x8b, 0x54, 0x24, 0x04),
};

struct hook_module menuevt_module = {"menuevt", menuevt_hooks, UI_HOOK_COUNT(menuevt_hooks), NULL, NULL, -1};
