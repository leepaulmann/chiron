// The Win class's plumbing (OpenSMACX's and Thinker's Win): showing and hiding a window, making it
// modal, the mouse cursor (the system cursor and the software one drawn over the back buffer), and
// the key and character handlers every window inherits. win.c has the rest of the class; these are
// the functions it left because they call Windows (InvalidateRect, SetCursor, PeekMessage) or run
// loops no shadow check can (the modal loop, the cursor), so they are hooked here the way the rebuilt
// screens are (src/ui/ui.h): the same code in on and shadow mode, no check, checked by the scenes.
// The module is its own (`winplumb`), so CHIRON_SKIP=winplumb gives them all back to the original.
//
// Reimplemented from terranx.exe 2.0's disassembly; the names are the inventory's. Neither OpenSMACX
// nor Thinker has these functions laid out.
//
// Win_init_class (0x5f01f0), the game's window class and window, made once at start, is hooked (it runs after
// hooks_apply, from the Jackal start): its plant, the class's style without CS_DBLCLKS (so the host sends two plain
// clicks), changed pickwin_double.scene's snaps. do_tracking (0x5f7580), which moves or sizes a framed window while
// the left button is held on its caption or an edge, is hooked and checked by wintrack.scene: the game shows no framed
// window, so the scene opens a spare map window (400 pixels square with a caption and a thick frame) through 0x470fa0,
// a function nothing in the executable calls, and drags its caption, edges and corners.
//
// Left with the original, with the reason:
//   Win_close_class (0x5f04e0, with its EnumThreadWindows walk 0x5f0510 and callback 0x5f0540) and Win_set_display_mode
//   (0x5f2c40): run once at exit (or start, before any scene step).
//   The default WM_SETCURSOR answer (0x5f2670) and the Win vtable's on_set_cursor (slot 0x154, 0x5f6a30, `mov eax, 1`):
//   Chiron's host sends no WM_SETCURSOR, so only GraphicWin's on_set_cursor and the child window procedure, which
//   nothing reaches, call them. The WM_SYSCOMMAND handler after it (0x5f2680) has no reference at all.
//   The Win's small helpers its rebuilt callers have in line: the rectangle offset (0x5f8670, from win_hide), let_go
//   (0x5f86a0, from the window procedure) and the rectangle set (0x5f86c0); the list clear after it (0x5f86f0) is
//   reached only from an unwind funclet (0x662c71).
//   The two coordinate recursions (0x5ed360, 0x5ed490): rebuilt in win.c (win_client_to_screen_2 and friends),
//   whose hooked callers were their only callers, so the game no longer reaches them. get_mouse_window_recurse
//   (0x5f6ab0) is win.c's hit_window, hooked and checked by win.c's mouse sweep.
//   The default WM_ACTIVATE, WM_WINDOWPOSCHANGING and WM_WINDOWPOSCHANGED handlers (0x5f5c00, 0x5f53a0,
//   0x5f5480): written below but not hooked. The window procedure answers those messages itself (win.c)
//   and Chiron's host sends no window-position messages, so a wrong value planted in each changed no snap.
//   The no-op event handlers (0x5f54b0, 0x5f54c0, 0x5f54d0, 0x5f6a40: a lone `ret n`, shorter than a
//   jump) and the scalar deleters (0x5f8610, 0x5f8640, 0x5f8770: free on the normal path, nothing
//   to see).
#include <stdint.h>
#include <string.h>

#include "../ui/ui.h"
#include "buffer.h"
#include "bufobj.h"
#include "game.h"
#include "screen.h"
#include "win.h"

#define STD __attribute__((stdcall))

// ---- What the functions read and write ----------------------------------------------------------

enum {
    // The game's globals (the Win class's, past those game.h names).
    FLIP_OWNER = 0x9b7a4c,   // the window whose bubble text the flip draws
    FLIP_BOX = 0x9b6e38,     // where that text's box is
    PRESS1 = 0x9b7acc, PRESS2 = 0x9b7ad0,
    OVERLAY_DIRTY = 0x9b6ee8,  // the part of the screen the software cursor has left to flip (a rectangle)
    OVERLAY_HOT = 0x9b7a38,    // the cursor's hot spot, x and y
    BUSY = 0x9b7ad8,           // set while a transition copies to the window
    HIT_NC = 0x9b7aa4,         // the last hit was on a window's frame
    MOVED = 0x9b7b3c,          // set when the cursor shows a frame's own shape
    ENV_FLAGS = 0x9bc4b0,      // bit 0: redraw at once on a hide
    KEY_LAST = 0x9b7b18,       // the last key down, with its shift bits
    KEY_MACROS = 0x9be608,     // the key recorder's object (two keys of its own), or NULL
    CHEAT_POS = 0x696d5c,      // where the last character went in the ring
    CHEAT_RING = 0x9b7b48,     // ten characters
    CHEAT_RING_END = 0x9b7b52,
    CHEAT_WORD = 0x696dfd,     // the last character of the word that toggles the debug window
    DEBUG_WIN = 0x9b22f0,
    // The game's functions this file calls and doesn't rebuild.
    DO_ALL_TASKS = 0x5fc700, DO_NON_INPUT = 0x5fcfe0, MACRO_PLAY = 0x62df20, MACRO_RECORD = 0x62df70, MACRO_STOP = 0x62dfc0,
    // Their imports (user32), called through the import table so the journal's wrappers see them.
    IMP_GET_CURSOR_POS = 0x669284, IMP_SET_CURSOR = 0x669288, IMP_LOAD_CURSOR = 0x66928c, IMP_DEF_WINDOW_PROC = 0x6692b0,
    IMP_IS_WINDOW = 0x6692c8, IMP_INVALIDATE_RECT = 0x669304, IMP_POST_MESSAGE = 0x669314, IMP_UNION_RECT = 0x669328,
    IMP_GET_KEY_STATE = 0x66932c, IMP_SHOW_CURSOR = 0x669354, IMP_PEEK_MESSAGE = 0x669358,
    IMP_GET_MODULE_HANDLE = 0x669138, IMP_LOAD_ICON = 0x6692a0, IMP_GET_STOCK_OBJECT = 0x6690c0, IMP_REGISTER_CLASS = 0x66929c,
    IMP_GET_SYSTEM_METRICS = 0x669334, IMP_CREATE_WINDOW = 0x669298, IMP_SET_BK_MODE = 0x669068,
    IMP_SET_SYSTEM_PALETTE_USE = 0x669050, IMP_SELECT_PALETTE = 0x6690b8,
    // The window class's set-up.
    MODALS = 0x9b6ef8, INSTANCE = 0x9b7b14, WIN_PROC = 0x5f0650, CLASS_NAME = 0x696dc8, WINDOW_CLASS_NAME = 0x696dd4,
    START_PICTURE = 0x696de0, CLASS_STYLE = 0x2b, IDI_APPLICATION = 0x7f00, BLACK_BRUSH = 4, WS_EX_APPWINDOW = 0x40000,
    WS_POPUP = (int)0x80000000, SW_SHOW = 5,
    IDC_ARROW = 0x7f00, IDC_SIZENWSE = 0x7f82, IDC_SIZENESW = 0x7f83, IDC_SIZEWE = 0x7f84, IDC_SIZENS = 0x7f85,
    // Win fields past game.h's.
    F_LET_GO_SHOW = 0x0c, F_LET_GO_HIDE = 0x10, F_LET_GO_KEY_UP = 0x40, F_MIN_W = 0x134, F_MIN_H = 0x138, F_SHOWN = 0x1a0,
    F_CUR_SPRITE = 0x188, F_CUR_HOT_X = 0x18c, F_CUR_HOT_Y = 0x190, F_CUR_HANDLE = 0x194, F_CUR_ID = 0x198,
    F_KEY_UP_CB = 0x434, F_ASPECT_W = 0xac, F_ASPECT_H = 0xb0,
    WIN_F2_READY = 0x4,  // flags2: set up, may be shown
    WIN_F_NO_PRESS_RESET = 0x2, WIN_F_TRACKED = 0x4000000, WIN_F_ASPECT = 0x800000, WIN_F_NO_ZORDER = 0x4000,
    // Vtable slots.
    VT_FOCUS = 0x4, VT_CAPTURE_LOST = 0x10, VT_SHOWN = 0x30, VT_KEY_UP = 0x6c, VT_SCROLL_KEY = 0x64, VT_NC_SHOWN = 0xf8,
    VT_DLG_SHOWN = 0xcc, VT_MODAL_END = 0xe8, VT_MODAL_LOOP = 0xec, VT_HAS_NC = 0xf4, VT_POS_CHANGED = 0x108,
    VT_HIT_CODE = 0x12c, VT_LET_GO_KEEP = 0x5c, VT_LET_GO_FREE = 0x1c,
};

#define GAME_FN(addr, type) ((type)game_at(addr))

static int32_t *w32(uint32_t addr) { return (int32_t *)game_at(addr); }
static void *ptr_at(uint32_t addr) { return *(void **)game_at(addr); }
static int32_t *field(struct game_win *w, int off) { return (int32_t *)((uint8_t *)w + off); }
static void *import(uint32_t addr) { return *(void **)game_at(addr); }

static int vcall0(void *o, int slot) { return UI_VCALL(int(UI_THIS *)(void *), o, slot); }
static int vcall1(void *o, int slot, int a) { return UI_VCALL(int(UI_THIS *)(void *, int), o, slot, a); }
static int vcall2(void *o, int slot, int a, int b) { return UI_VCALL(int(UI_THIS *)(void *, int, int), o, slot, a, b); }

// An object the window was given to be told of an event: kept if it says so (slot 0x5c), else freed (0x1c).
static void let_go(void *o) {
    if (o && !vcall0(o, VT_LET_GO_KEEP)) vcall0(o, VT_LET_GO_FREE);
}

static void invalidate(const int32_t *rect) {
    ((int(STD *)(uint32_t, const int32_t *, int))import(IMP_INVALIDATE_RECT))(*game_win_hwnd, rect, 0);
}
static int union_rect(int32_t *to, const int32_t *a, const int32_t *b) {
    return ((int(STD *)(int32_t *, const int32_t *, const int32_t *))import(IMP_UNION_RECT))(to, a, b);
}
static void *load_cursor(int id) { return ((void *(STD *)(void *, uintptr_t))import(IMP_LOAD_CURSOR))(NULL, (uintptr_t)id); }
static void set_cursor(void *h) { ((void *(STD *)(void *))import(IMP_SET_CURSOR))(h); }
static int show_cursor(int show) { return ((int(STD *)(int))import(IMP_SHOW_CURSOR))(show); }
static intptr_t def_window_proc(unsigned msg, uintptr_t wp, intptr_t lp) {
    return ((intptr_t(STD *)(uint32_t, unsigned, uintptr_t, intptr_t))import(IMP_DEF_WINDOW_PROC))(*game_win_hwnd, msg, wp, lp);
}

// Take every character message out of the queue (the key that made them was used for something else).
static void drain_chars(void) {
    uint32_t msg[7];
    int(STD * peek)(void *, uint32_t, unsigned, unsigned, unsigned) = import(IMP_PEEK_MESSAGE);
    while (peek(msg, *game_win_hwnd, 0x102, 0x102, 1)) {
    }
}

// A bubble text the flip draws is taken away: the screen under its box is drawn again and flipped.
static void flip_text_off(void) {
    *w32(FLIP_OWNER) = 0;
    *game_flip_text = NULL;
    win_update_screen(w32(FLIP_BOX), NULL);
    win_flip(w32(FLIP_BOX));
}

// ---- Showing and hiding --------------------------------------------------------------------------

// Show a window that is set up and hidden: it is brought to the front of its list (unless flags has
// 4), the z-order list is made again, it is told its size (unless 2) and that it is shown (unless 1);
// the window whose height it adds to and the focus of its dialog list are told too. Its area on the
// screen is invalidated, and the object it was given for this is let go. A window that isn't one
// that keeps the mouse press (flags bit 2) lets go of any press.
void UI_THIS win_show(struct game_win *w, int flags) {
    if ((w->flags2 & WIN_F2_VISIBLE) || !(w->flags2 & WIN_F2_READY)) return;
    *field(w, F_SHOWN) |= 2;
    if (!(w->flags & WIN_F_NO_PRESS_RESET)) *w32(PRESS1) = *w32(PRESS2) = 0;
    w->flags2 |= WIN_F2_VISIBLE;
    if (!(flags & 4)) {
        if (w->parent) win_bring_child_to_top(w->parent, w);
        else win_bring_parent_to_top(w);
    }
    win_update_zorder();
    if (!(flags & 2)) win_resize_event(w, w->inner[2] - w->inner[0], w->inner[3] - w->inner[1]);
    if (!(flags & 1)) vcall0(w, VT_SHOWN);
    if (w->nc_owner) vcall0(w->nc_owner, VT_NC_SHOWN);
    if (w->dlg_count && w->dlg_head && w->dlg_cur->win) vcall1(w->dlg_cur->win, VT_DLG_SHOWN, 1);
    int32_t r[4];
    if (w->flags2 & WIN_F2_FRAME) {
        r[0] = 0, r[1] = 0, r[2] = w->outer[2] - w->outer[0], r[3] = w->outer[3] - w->outer[1];
        int32_t x = 0, y = 0;
        win_client_to_screen_2(w, &x, &y);
        x -= w->inner[0], y -= w->inner[1];
        r[0] += x, r[2] += x, r[1] += y, r[3] += y;
    } else {
        r[0] = 0, r[1] = 0, r[2] = w->inner[2] - w->inner[0], r[3] = w->inner[3] - w->inner[1];
        int32_t x = w->outer[0] + w->inner[0], y = w->outer[1] + w->inner[1];
        if ((w->flags & WIN_F_CHILD) && w->parent) {
            win_client_to_screen_2(w->parent, &x, &y);
            if (w->flags & WIN_F_PARENT_INNER) x -= w->parent->inner[0], y -= w->parent->inner[1];
        }
        r[0] += x, r[2] += x, r[1] += y, r[3] += y;
    }
    invalidate(r);
    let_go(*(void **)field(w, F_LET_GO_SHOW));
}

// Hide a shown window: its bubble text goes, a mouse press in it (or in a window of its own) is let
// go, it loses the capture (told through slot 0x10) and the hover, and a modal window is told it ended
// (slot 0xe8; it stays on the modal stack). When the game redraws at once (ENV_FLAGS bit 0) the
// z-order list is made again, the whole window invalidated and the object it was given let go.
void UI_THIS win_hide(struct game_win *w) {
    if (!(w->flags2 & WIN_F2_VISIBLE)) return;
    if (*(struct game_win **)game_at(FLIP_OWNER) == w && *game_flip_text) flip_text_off();
    struct game_win *p1 = *(struct game_win **)game_at(PRESS1), *p2 = *(struct game_win **)game_at(PRESS2);
    int clear = 0;
    if ((p1 ? p1 : p2) == w) clear = 1;
    else {
        struct game_win *press = p1 ? p1 : p2;
        if (press)
            for (int i = 0; i < w->n_children; i++)
                if (w->children[i] == press || win_is_descendant(w->children[i], press)) {
                    clear = 1;
                    break;
                }
    }
    if (clear) *w32(PRESS1) = *w32(PRESS2) = 0;
    if (*game_win_capture == w) {
        *game_win_capture = NULL;
        vcall0(w, VT_CAPTURE_LOST);
    }
    if (*game_win_hover == w) *game_win_hover = NULL;
    w->flags2 &= ~(uint32_t)WIN_F2_VISIBLE;
    if (*game_win_modal == w) vcall0(w, VT_MODAL_END);
    if (*w32(ENV_FLAGS) & 1) {
        win_update_zorder();
        invalidate(NULL);
        let_go(*(void **)field(w, F_LET_GO_HIDE));
    }
}

// Make a window modal (up to four deep) and run the game until it isn't: the capture, the focus
// and any press are let go, `over` (the window it is modal over, if any) is kept with it and told
// to take the focus as the window is, the input is flushed and the cursor made the arrow. While it
// stays modal and its slot 0xec says go on, `keep_on` (if given) is asked and the game's tasks run;
// a `keep_on` that says stop ends the modal window (slot 0xe8) and answers 1. Otherwise 0.
int UI_THIS win_set_modal(struct game_win *w, int unused, int(UI_CDECL *keep_on)(void), struct game_win *over) {
    (void)unused;
    int n = *game_win_modal_n;
    if (n >= 4) return 0;
    struct game_win *cap = *game_win_capture;
    game_win_modals[n] = w;
    game_win_modal_aux[n] = (int32_t)(uintptr_t)over;
    *game_win_modal_n = n + 1;
    *game_win_modal = w;
    *w32(PRESS1) = *w32(PRESS2) = 0;
    if (cap && cap != w) {
        vcall0(cap, VT_CAPTURE_LOST);
        *game_win_capture = NULL;
    }
    *game_win_focus = NULL;
    if (over) {
        *game_win_modal_prev = (int32_t)(uintptr_t)over;
        vcall1(over, VT_FOCUS, 0);
    }
    vcall1(w, VT_FOCUS, 0);
    game_flush_input();
    set_cursor(load_cursor(IDC_ARROW));
    if (*game_win_modal != w) return 0;
    while (vcall0(w, VT_MODAL_LOOP)) {
        if (keep_on && !keep_on()) {
            if (*game_win_modal) vcall0(*game_win_modal, VT_MODAL_END);
            return 1;
        }
        ((void (*)(void))game_at(DO_ALL_TASKS))();
        if (*game_win_modal != w) return 0;
    }
    return 0;
}

// Take the bubble text away, if one is shown.
void win_clear_bubble(void) {
    if (*game_flip_text) flip_text_off();
}

// The wheel turned: both scroll bars are told (down or up), each with whether to tell the parent.
void UI_THIS win_wheel_down(struct game_win *w, int tell) {
    if (w->scroll_v) ((void(UI_THIS *)(void *, int))game_at(0x606320))(w->scroll_v, tell);
    if (w->scroll_h) ((void(UI_THIS *)(void *, int))game_at(0x606320))(w->scroll_h, tell);
}
void UI_THIS win_wheel_up(struct game_win *w, int tell) {
    if (w->scroll_v) ((void(UI_THIS *)(void *, int))game_at(0x606440))(w->scroll_v, tell);
    if (w->scroll_h) ((void(UI_THIS *)(void *, int))game_at(0x606440))(w->scroll_h, tell);
}

// ---- The cursor --------------------------------------------------------------------------------

// The software cursor: a sprite drawn into the back buffer over what it keeps in the overlay Buffer.
// `overlay_on` (0x9b7a2c) is the sprite shown, or NULL.
static void **overlay_sprite(void) { return (void **)game_win_overlay_on; }
static int32_t *dirty(void) { return w32(OVERLAY_DIRTY); }

// Put what the cursor covers back into the back buffer and add its place to the rectangle to flip.
static void overlay_put_back(void) {
    int32_t *pos = game_win_overlay_pos, *size = game_win_overlay_size;
    buffer_copy_full(game_win_overlay, game_win_back, 0, 0, pos[0], pos[1], size[0], size[1]);
    int32_t r[4] = {pos[0], pos[1], pos[0] + size[0], pos[1] + size[1]};
    union_rect(dirty(), dirty(), r);
}

// Take the cursor off the screen: put back, flipped (with the cursor counted off for the flip), and
// marked gone.
static void overlay_off(void) {
    if (!*overlay_sprite()) return;
    overlay_put_back();
    *overlay_sprite() = NULL;
    win_flip(dirty());
    dirty()[0] = 0, dirty()[2] = 0;
}

// The same, but the sprite stays marked as shown (0x5f1750); `flip` 0 only puts back.
void win_overlay_hide(int flip) {
    if (!*overlay_sprite()) return;
    overlay_put_back();
    if (!flip) return;
    void *keep = *overlay_sprite();
    *overlay_sprite() = NULL;
    win_flip(dirty());
    *overlay_sprite() = keep;
    dirty()[0] = 0, dirty()[2] = 0;
}

// The system cursor shown (ShowCursor counts: up until it shows) or hidden (down until it doesn't).
static void cursor_shown(void) {
    if (show_cursor(1) <= 0)
        while (show_cursor(1) <= 0) {
        }
}
static void cursor_hidden(void) {
    if (show_cursor(0) >= 0)
        while (show_cursor(0) >= 0) {
        }
}

// Make the cursor what the window under the mouse (or `w`) wants. On its client area: the window's
// sprite, drawn by the game over the back buffer at the mouse less its hot spot (and flipped when
// `flip`), with the system cursor hidden; or the system cursor it names by handle or id (the arrow
// if none). On its frame (or a window that is tracked) the hit test's code picks the arrow or a
// sizing cursor, and the software cursor goes. Over no window: the arrow.
void UI_CDECL win_update_cursor(struct game_win *w, int flip) {
    int32_t pt[2];
    ((int(STD *)(int32_t *))import(IMP_GET_CURSOR_POS))(pt);
    int32_t x = pt[0], y = pt[1], lx = x, ly = y;
    if (!w) {
        w = win_get_mouse_window(&lx, &ly);
        if (!w) {
            overlay_off();
            *overlay_sprite() = NULL;
            set_cursor(load_cursor(IDC_ARROW));
            return;
        }
    }
    if (!*w32(HIT_NC) && !(w->flags & WIN_F_TRACKED)) {
        void *sprite = *(void **)field(w, F_CUR_SPRITE);
        if (sprite) {
            if (!*overlay_sprite()) cursor_hidden();
            else win_overlay_hide(0);
            sprite = *(void **)field(w, F_CUR_SPRITE);
            int32_t *size = game_win_overlay_size, *hot = w32(OVERLAY_HOT);
            if (sprite != *overlay_sprite()) {
                size[0] = *(int32_t *)((uint8_t *)sprite + 0x18);
                size[1] = *(int32_t *)((uint8_t *)sprite + 0x1c);
                hot[0] = *field(w, F_CUR_HOT_X);
                hot[1] = *field(w, F_CUR_HOT_Y);
                if (game_win_overlay->width != size[0] || -*(int32_t *)((uint8_t *)game_win_overlay + 0x84) != size[1])
                    buffer_init(game_win_overlay, size[0], size[1], 0, NULL);
            }
            int32_t *pos = game_win_overlay_pos;
            pos[0] = x - hot[0], pos[1] = y - hot[1];
            *overlay_sprite() = *(void **)field(w, F_CUR_SPRITE);
            buffer_copy_full(game_win_back, game_win_overlay, pos[0], pos[1], 0, 0, size[0], size[1]);
            int32_t r[4] = {pos[0], pos[1], pos[0] + size[0], pos[1] + size[1]};
            union_rect(dirty(), r, dirty());
            if (!flip) return;
            int32_t keep = *w32(BUSY);
            *w32(BUSY) = 1;
            win_flip(dirty());
            *w32(BUSY) = keep;
            dirty()[0] = dirty()[2];  // the original's: the left edge is set to the right, not cleared
            return;
        }
        if (*overlay_sprite()) {
            win_overlay_hide(1);
            cursor_shown();
        }
        *overlay_sprite() = NULL;
        void **handle = *(void ***)field(w, F_CUR_HANDLE);
        if (handle && *handle) {
            set_cursor(*handle);
            return;
        }
        int id = *field(w, F_CUR_ID);
        set_cursor(load_cursor(id ? id : IDC_ARROW));
        return;
    }
    // The frame: the hit test's code (-2 to 17) picks the cursor.
    int code = vcall2(w, VT_HIT_CODE, lx, ly);
    int cursor, moved = 1;
    switch (code) {
    case -2:
    case -1:
    case 1: goto tail;
    case 0:
    case 2: cursor = IDC_ARROW; break;
    case 10:
    case 11: cursor = IDC_SIZEWE; break;
    case 12:
    case 15: cursor = IDC_SIZENS; break;
    case 13:
    case 17: cursor = IDC_SIZENWSE; break;
    case 14:
    case 16: cursor = IDC_SIZENESW; break;
    default: cursor = IDC_ARROW, moved = 0; break;
    }
    overlay_off();
    *overlay_sprite() = NULL;
    if (moved) *game_win_moved = 1;
    set_cursor(load_cursor(cursor));
tail:
    if (*w32(HIT_NC) || *field(w, F_CUR_SPRITE)) return;
    win_overlay_hide(1);
    cursor_shown();
}

// Set the window's cursor: a sprite with its hot spot (NULL keeps the one it has), or one of the
// system's cursors by id (IDC_ARROW to 0x7f8a; another answers 3); then the cursor is made again.
int UI_THIS win_set_cursor(struct game_win *w, void *sprite, int hot_x, int hot_y) {
    if (sprite) {
        *(void **)field(w, F_CUR_SPRITE) = sprite;
        *field(w, F_CUR_HOT_Y) = hot_y;
        *field(w, F_CUR_HOT_X) = hot_x;
    }
    win_update_cursor(NULL, 1);
    return 0;
}
int UI_THIS win_set_cursor_3(struct game_win *w, int id) {
    if (id < IDC_ARROW || id > 0x7f8a) return 3;
    *(void **)field(w, F_CUR_SPRITE) = NULL;
    *field(w, F_CUR_ID) = id;
    *field(w, F_CUR_HANDLE) = 0;
    win_update_cursor(NULL, 1);
    return 0;
}

// ---- Activation, placement and keys (the vtable's default handlers) -----------------------------

// WM_ACTIVATE: a window made active (not minimized) realizes the game's palette in the window's DC,
// unless under DirectDraw; then DefWindowProc.
intptr_t UI_THIS win_on_activate(struct game_win *w, int state, intptr_t other, int minimized) {
    (void)w;
    if (state && !minimized && !*game_ddraw) {
        void *dc = win_get_dc();
        if (dc) {
            game_select_palette(*game_dc, (void *)(uintptr_t)*game_palette_handle, 0);
            game_realize_palette(*game_dc);
            win_release_dc();
        }
    }
    return def_window_proc(6, ((uint32_t)minimized << 16) | ((uint32_t)state & 0xffff), other);
}

// WM_WINDOWPOSCHANGING: a size is kept at least the window's smallest (for one with a frame) and, for a
// window that keeps its shape, its height made from its width; a window that keeps its place in the
// z-order is not reordered; with no window to go behind, a WM_MOVE is posted. Then DefWindowProc.
intptr_t UI_THIS win_on_window_pos_changing(struct game_win *w, int32_t *wp) {
    if (!(wp[6] & 1)) {
        if (vcall0(w, VT_HAS_NC)) {
            if (wp[4] <= *field(w, F_MIN_W)) wp[4] = *field(w, F_MIN_W);
            if (wp[5] <= *field(w, F_MIN_H)) wp[5] = *field(w, F_MIN_H);
        }
        if (w->flags & WIN_F_ASPECT) {
            int32_t a = wp[4], b = wp[5];
            win_nonclient_to_client(w, &a, &b);
            b = *field(w, F_ASPECT_H) * a / *field(w, F_ASPECT_W);
            win_client_to_nonclient(w, &a, &b);
            wp[5] = b;
        }
    }
    if (w->flags & WIN_F_NO_ZORDER) wp[6] |= 4;
    if (!wp[1]) ((int(STD *)(uint32_t, unsigned, uintptr_t, intptr_t))import(IMP_POST_MESSAGE))(*game_win_hwnd, 3, 0, 0);
    return def_window_proc(0x46, 0, (intptr_t)wp);
}

// WM_WINDOWPOSCHANGED: the window is told (slot 0x108), then DefWindowProc.
intptr_t UI_THIS win_on_window_pos_changed(struct game_win *w, intptr_t wp) {
    vcall0(w, VT_POS_CHANGED);
    return def_window_proc(0x47, 0, wp);
}

// A key down or up (slot 0x138), with the shift keys' bits added (0x10000 Shift, 0x20000 Ctrl,
// 0x40000 Alt). The key recorder's two keys play or record (down) or stop (up) it. A key up goes to
// the dialog list's focus (which may use it), else the window's callback and slot 0x6c, and the
// object it was given is let go; not in a disabled or busy window. A key down is kept, given to the
// window (if the game's window is still there), and the queue's characters dropped for the keypad's
// keys; for any other key the game's input runs.
void UI_THIS win_on_key(struct game_win *w, int vk, int down, int rep, int scan) {
    (void)rep, (void)scan;
    int16_t(STD * key_state)(int) = import(IMP_GET_KEY_STATE);
    int key = vk;
    if (key_state(0x10) & 0x8000) key |= 0x10000;
    if (key_state(0x11) & 0x8000) key |= 0x20000;
    if (key_state(0x12) & 0x8000) key |= 0x40000;
    int32_t *macros = ptr_at(KEY_MACROS);
    if (macros) {
        if (key == macros[0x48 / 4] || key == macros[0x4c / 4]) {
            int play = key == macros[0x48 / 4];
            if (down) ((int(UI_THIS *)(void *, int))game_at(play ? MACRO_PLAY : MACRO_RECORD))(macros, macros[(play ? 0x50 : 0x54) / 4]);
            else ((int(UI_THIS *)(void *))game_at(MACRO_STOP))(macros);
            drain_chars();
            return;
        }
    }
    if (!down) {
        if ((w->flags & WIN_F_DISABLED) || (w->flags2 & WIN_F2_BUSY)) return;
        if (w->dlg_count && win_key_up_event(w->dlg_head ? w->dlg_cur->win : NULL, key)) return;
        *game_win_cur = w;
        void(UI_CDECL * cb)(int) = *(void **)field(w, F_KEY_UP_CB);
        if (cb) cb(key);
        vcall1(w, VT_KEY_UP, key);
        let_go(*(void **)field(w, F_LET_GO_KEY_UP));
        return;
    }
    *w32(KEY_LAST) = key;
    if (((int(STD *)(uint32_t))import(IMP_IS_WINDOW))(*game_win_hwnd)) win_key_down_event(w, key);
    if (key >= 0x60 && key <= 0x6f) {
        drain_chars();
        return;
    }
    ((void (*)(void))game_at(DO_NON_INPUT))();
}

// A character (slot 0x13c). It goes into a ring of the last ten, and when those end in the six
// letters of the game's word the debug window is toggled (shown if hidden or under a hidden parent).
// Then the window's scroll bars are offered it (slot 0x64; one that uses it ends it), else it is a
// key click, with the last key down.
void UI_THIS win_on_char(struct game_win *w, int ch, int rep) {
    (void)rep;
    uint8_t **pos = (uint8_t **)game_at(CHEAT_POS);
    uint8_t *ring = game_at(CHEAT_RING), *ring_last = ring + (CHEAT_RING_END - CHEAT_RING - 1);
    **pos = (uint8_t)ch;
    const uint8_t *p = *pos, *s = game_at(CHEAT_WORD);
    int match = 1;
    for (int i = 6; i > 0; i--) {
        if (*p != *s) {
            match = 0;
            break;
        }
        p--, s--;
        if (p < ring) p = ring_last;
    }
    if (match) {
        struct game_win *dbg = game_at(DEBUG_WIN);
        if ((dbg->flags2 & WIN_F2_VISIBLE) && (!dbg->parent || win_is_visible(dbg->parent))) win_hide(dbg);
        else win_show(dbg, 0);
    }
    if (++*pos >= (uint8_t *)game_at(CHEAT_RING_END)) *pos = ring;
    int c = (int8_t)ch, last = *w32(KEY_LAST);
    if (w->scroll_v && vcall2(w->scroll_v, VT_SCROLL_KEY, c, last)) return;
    if (w->scroll_h && vcall2(w->scroll_h, VT_SCROLL_KEY, c, last)) return;
    win_key_click_event(w, c, last);
}

// ---- The window class and the game's window --------------------------------------------------------

// What Windows takes to register a window class (WNDCLASSA).
struct wndclass {
    uint32_t style;
    void *proc;
    int32_t cls_extra, wnd_extra;
    void *instance, *icon, *cursor, *background;
    const char *menu, *name;
};

// The game's window made, once at start (the Jackal start, 0x62d3a0, calls it with the window's title): the class
// (style 0x2b: CS_OWNDC, CS_DBLCLKS and both redraws; the window procedure 0x5f0650; the application's icon, no
// cursor, the black brush) is registered and a popup window the size of the screen made with it (with the screen
// size in 0x9b7b1c/0x9b7b20 and the window in 0x9b7b28). Its device context, taken and given back as the game counts
// it, gets a transparent background, the static system colours and the game's palette. The main Buffer (0x9b7490) is
// made the screen's size and cleared, the start picture (0x696de0) is loaded into a Buffer on the stack and copied
// into it centred, the window is shown (unless the environment's flag 4) and the screen flipped. Answers 1 when the
// class or the window can't be made, else 0. The four words of 0x9b6ef8 (the modal windows) are cleared first.
int win_init_class(const char *title) {
    struct game_buffer pic;
    GAME_FN(0x5d7210, void(UI_THIS *)(void *))(&pic);  // Buffer's constructor
    memset(game_at(MODALS), 0, 16);
    void *instance = ((void *(STD *)(const char *))import(IMP_GET_MODULE_HANDLE))(NULL);
    *w32(INSTANCE) = (int32_t)(intptr_t)instance;
    struct wndclass wc = {CLASS_STYLE, game_at(WIN_PROC), 0, 0, instance, NULL, NULL, NULL, NULL, game_at(CLASS_NAME)};
    wc.icon = ((void *(STD *)(void *, uintptr_t))import(IMP_LOAD_ICON))(NULL, IDI_APPLICATION);
    wc.background = ((void *(STD *)(int))import(IMP_GET_STOCK_OBJECT))(BLACK_BRUSH);
    int result = 1;
    if (!((uint16_t(STD *)(const struct wndclass *))import(IMP_REGISTER_CLASS))(&wc)) goto out;
    int(STD * metrics)(int) = import(IMP_GET_SYSTEM_METRICS);
    *game_win_screen_w = metrics(0);
    *game_win_screen_h = metrics(1);
    uint32_t hwnd = ((uint32_t(STD *)(uint32_t, const char *, const char *, uint32_t, int, int, int, int, void *, void *, void *,
                                       void *))import(IMP_CREATE_WINDOW))(WS_EX_APPWINDOW, game_at(WINDOW_CLASS_NAME), title, WS_POPUP,
                                                                          0, 0, *game_win_screen_w, *game_win_screen_h, NULL, NULL,
                                                                          (void *)(intptr_t)*w32(INSTANCE), NULL);
    *game_win_hwnd = hwnd;
    if (!hwnd) goto out;
    win_get_dc();
    ((int(STD *)(void *, int))import(IMP_SET_BK_MODE))(*game_dc, 1);
    ((unsigned(STD *)(void *, unsigned))import(IMP_SET_SYSTEM_PALETTE_USE))(*game_dc, 1);
    ((void *(STD *)(void *, uintptr_t, int))import(IMP_SELECT_PALETTE))(*game_dc, *game_palette_handle, 0);
    win_release_dc();
    GAME_FN(0x5d7670, int(UI_THIS *)(void *, int, int, int, int))(game_win_back, *game_win_screen_w, *game_win_screen_h, 0, 0);
    GAME_FN(0x5dfb50, int(UI_THIS *)(void *, int))(game_win_back, 0);  // filled with colour 0
    if (!GAME_FN(0x5d7de0, int(UI_THIS *)(void *, const char *, void *, int, int))(&pic, game_at(START_PICTURE),
                                                                                    *game_palette_copy, 10, 0xec)) {
        // Heights as the Buffers keep them (minus the rows); the original's copy, with the picture's Buffer as `this`.
        int w = pic.width, h = pic.neg_height, mw = game_win_back->width, mh = game_win_back->neg_height;
        GAME_FN(0x5dff00, int(UI_THIS *)(void *, void *, int, int, int, int, int, int))(&pic, game_win_back, 0, 0, (mw - w) / 2,
                                                                                         (h - mh) / 2, w, -h);
    }
    if (!(*(uint8_t *)game_at(ENV_FLAGS) & 4)) game_show_window(*game_win_hwnd, SW_SHOW);
    win_flip(NULL);
    result = 0;
out:
    GAME_FN(0x5d7410, void(UI_THIS *)(void *))(&pic);  // Buffer's destructor
    return result;
}

// ---- Moving and sizing a window by hand ----------------------------------------------------------

// A rectangle's own size at the origin, moved by (dx, dy).
static void rect_at(int32_t *r, const int32_t *from, int dx, int dy) {
    r[0] = dx, r[1] = dy, r[2] = from[2] - from[0] + dx, r[3] = from[3] - from[1] + dy;
}

// The window is told its new outer size (slot 0xc of the object at +0xa8).
static void track_resize(struct game_win *w) {
    UI_VCALL(void(UI_THIS *)(void *, int, int, int), w->root, WIN_VT_RESIZE, w->outer[2] - w->outer[0],
             w->outer[3] - w->outer[1], 0);
}

// The right edge (or the bottom one, with the other index) kept at least `min` from the left: the edge and the
// grab point move back by what was too little.
static void track_keep_min(struct game_win *w, int lo, int hi, int32_t *grab, int min) {
    if (w->outer[hi] - w->outer[lo] < min) {
        int d = w->outer[lo] - w->outer[hi] + min;
        w->outer[hi] += d;
        *grab += d;
    }
}
// The left (or top) edge kept at least `min` from the right.
static void track_keep_min_lo(struct game_win *w, int lo, int hi, int min) {
    if (w->outer[hi] - w->outer[lo] < min) w->outer[lo] = w->outer[hi] - min;
}

// The mouse moved to (x, y) (the screen's pixels) while a window is tracked (0x9b7aac): the left button went down
// on its caption or an edge (win_OnLButtonDown keeps the hit code in 0x9b7aa8 and the point, in the window's own
// pixels, in 0x9b7ab0). The point is put in the window's pixels: a window whose frame has its own hit test (flag
// 0x4000000) counts from its outer and inner corners, and with flag 0x20 from its parent's client area (plus the
// parent's inner corner with flag 0x8000); any other from its client area plus its inner corner. If it moved, the
// least size (+0x134, +0x138) is made a frame's, and the window's rectangle on the screen is taken. The caption
// (code 2) moves the inner rectangle (frame hit test) or the outer one by the move; an edge or corner (10 left,
// 11 right, 12 top, 15 bottom, 13, 14, 16, 17 the corners) moves those sides of the outer rectangle, never below
// the least size; the right and bottom sides carry the grab point with them, and a side that would make the
// window too small is put back with it. The window is told its new size (the corners even when the mouse moved
// along one axis only), and the old and new rectangles together are drawn again and flipped. Codes 3 to 9 and any
// other code do nothing.
void UI_THIS win_do_tracking(struct game_win *w, int x, int y) {
    int32_t *grab = game_win_track_pos;
    if (w->flags & WIN_F_TRACKED) {
        x -= w->outer[0] + w->inner[0];
        y -= w->outer[1] + w->inner[1];
        if ((w->flags & WIN_F_CHILD) && w->parent) {
            win_screen_to_client_2(w->parent, &x, &y);
            if (w->flags & WIN_F_PARENT_INNER) x += w->parent->inner[0], y += w->parent->inner[1];
        }
    } else {
        win_screen_to_client_2(w, &x, &y);
        x += w->inner[0];
        y += w->inner[1];
    }
    int dx = x - grab[0], dy = y - grab[1];
    if (!dx && !dy) return;
    int32_t min_w = *field(w, F_MIN_W), min_h = *field(w, F_MIN_H);
    win_client_to_nonclient(w, &min_w, &min_h);
    int32_t old[4], ox = 0, oy = 0;
    if (w->flags & WIN_F_TRACKED) {
        rect_at(old, w->inner, 0, 0);
        win_client_to_screen_2(w, &ox, &oy);
    } else {
        rect_at(old, w->outer, 0, 0);
        win_nonclient_to_screen_2(w, &ox, &oy);
    }
    old[0] += ox, old[2] += ox, old[1] += oy, old[3] += oy;
    int32_t *o = w->outer;
    switch (*game_win_track_code) {
    case 2:
        if (!dx && !dy) break;
        {
            int32_t *r = (w->flags & WIN_F_TRACKED) ? w->inner : w->outer;
            r[0] += dx, r[2] += dx, r[1] += dy, r[3] += dy;
        }
        break;
    case 10:
        if (!dx) break;
        o[0] += dx;
        track_keep_min_lo(w, 0, 2, min_w);
        track_resize(w);
        break;
    case 11:
        if (!dx) break;
        o[2] += dx;
        grab[0] += dx;
        track_keep_min(w, 0, 2, &grab[0], min_w);
        track_resize(w);
        break;
    case 12:
        if (!dy) break;
        o[1] += dy;
        track_keep_min_lo(w, 1, 3, min_h);
        track_resize(w);
        break;
    case 15:
        if (!dy) break;
        o[3] += dy;
        grab[1] += dy;
        track_keep_min(w, 1, 3, &grab[1], min_h);
        track_resize(w);
        break;
    case 13:
        o[0] += dx, o[1] += dy;
        track_keep_min_lo(w, 1, 3, min_h);
        track_keep_min_lo(w, 0, 2, min_w);
        track_resize(w);
        break;
    case 14:
        o[2] += dx, o[1] += dy;
        grab[0] += dx;
        track_keep_min_lo(w, 1, 3, min_h);
        track_keep_min(w, 0, 2, &grab[0], min_w);
        track_resize(w);
        break;
    case 16:
        o[0] += dx, o[3] += dy;
        grab[1] += dy;
        track_keep_min(w, 1, 3, &grab[1], min_h);
        track_keep_min_lo(w, 0, 2, min_w);
        track_resize(w);
        break;
    case 17:
        o[2] += dx, o[3] += dy;
        grab[0] += dx, grab[1] += dy;
        track_keep_min(w, 1, 3, &grab[1], min_h);
        track_keep_min(w, 0, 2, &grab[0], min_w);
        track_resize(w);
        break;
    default:
        return;
    }
    // The new rectangle on the screen: the window's own corner plus its outer one, through the parent's client area.
    uint32_t flags = w->flags;
    int32_t now[4], nx = w->outer[0] + w->inner[0], ny = w->outer[1] + w->inner[1];
    rect_at(now, (flags & WIN_F_TRACKED) ? w->inner : w->outer, 0, 0);
    if ((flags & WIN_F_CHILD) && w->parent) {
        win_client_to_screen_2(w->parent, &nx, &ny);
        if (w->flags & WIN_F_PARENT_INNER) nx -= w->parent->inner[0], ny -= w->parent->inner[1];
    }
    if (!(flags & WIN_F_TRACKED)) nx -= w->inner[0], ny -= w->inner[1];
    now[0] += nx, now[2] += nx, now[1] += ny, now[3] += ny;
    union_rect(old, old, now);
    win_update_screen(old, NULL);
    win_flip(old);
}

// ---- Hooks -------------------------------------------------------------------------------------

// 0x5efd00: the screen's width and height from GetSystemMetrics into 0x9b7b1c and 0x9b7b20. Its only callers are in the
// Jackal DirectDraw wrapper (0x635410), which nothing opens; scene.c's `host life_cw` calls it and records the words.
static void win_screen_metrics(void) {
    int(STD * metrics)(int) = *(int(STD **)(int))game_at(0x669334);
    *(int32_t *)game_at(0x9b7b1c) = metrics(0);
    *(int32_t *)game_at(0x9b7b20) = metrics(1);
}

// ---- The Jackal start (0x62d3a0) ----------------------------------------------------------------------------------
//
// WinMain's toolkit start-up: the flags word kept (0x9bc4b0), the class palette made (0x5febb0, with bit 2: the 256-colour
// mode), the game's Palette (`pal`) made current and set, the window class and window made (Win_init_class, with `cls`),
// the Palette set again; with bit 4 the display mode switched, the window shown and the screen's metrics read again; then
// the classes' set-ups in turn (Buffers, CheckBox pictures, the network queue's stub, RadioButton pictures, the Fonts with
// `font`, BasePop, the file widget, zlib's stub, the default Font copied, the Caviar engine's pair, the art cache's arena of
// 0x8000 and its count), stopping at the first that answers non-zero; finally bit 0 set. Answers 3 without a Palette or
// a Font, 1 when the arena refuses, else the first failure's answer or 0. Every call is by its game address.
// Checked by class_life.scene (the flags word it leaves; a plant that set bit 1 too changed the state).
#define WP_CDECL(ret, addr, ...) ((ret(*)(__VA_ARGS__))game_at(addr))
#define WP_THIS(ret, addr, ...) ((ret(__attribute__((thiscall)) *)(__VA_ARGS__))game_at(addr))
static int jackal_start(void *pal, void *font, void *cls, uint32_t flags, int w, int h, int bpp) {
    if (!font || !pal) return 3;
    *(uint32_t *)game_at(0x9bc4b0) = flags;
    WP_CDECL(int, 0x5febb0, int)((int)(flags & 2));
    *(void **)game_at(0x9b8174) = pal;
    WP_THIS(int, 0x5fe330, void *)(pal);
    WP_THIS(int, 0x5fe460, void *)(pal);
    int r = WP_CDECL(int, 0x5f01f0, void *)(cls);
    if (r) return r;
    WP_THIS(int, 0x5fe460, void *)(pal);
    if (flags & 4) {
        WP_CDECL(int, 0x5f2c40, int, int, int, int)(w, h, bpp, 1);
        ((int(STD *)(void *, int))(uintptr_t)*(uint32_t *)game_at(0x669320))(*(void **)game_at(0x9b7b28), 5);
        WP_CDECL(int, 0x5efd20, int)(0);
    }
    if ((r = WP_CDECL(int, 0x5df570, void)())) return r;
    if ((r = WP_CDECL(int, 0x60fc60, void)())) return r;
    if ((r = WP_CDECL(int, 0x6339a0, void)())) return r;
    if ((r = WP_CDECL(int, 0x60e4d0, void)())) return r;
    WP_CDECL(int, 0x6074b0, void *, int, int)(font, 0, 0);
    if ((r = WP_CDECL(int, 0x6195b0, void *)(font))) return r;
    if ((r = WP_CDECL(int, 0x604590, void)())) return r;
    if ((r = WP_CDECL(int, 0x614d90, void)())) return r;
    if ((r = WP_CDECL(int, 0x63ce20, void)())) return r;
    *(uint32_t *)game_at(0x9b7af4) = *(uint32_t *)game_at(0x9bb484);
    WP_CDECL(int, 0x63b940, void)();
    if ((r = WP_CDECL(int, 0x63b910, void)())) return r;
    if (WP_THIS(int, 0x6168f0, void *, int)(game_at(0x9b90d8), 0x8000)) return 1;
    if ((r = WP_CDECL(int, 0x616880, void)())) return r;
    *(uint32_t *)game_at(0x9bc4b0) |= 1;
    return 0;
}

static const struct hook winplumb_hooks[] = {
    UI_HOOK(0x5efd00, win_screen_metrics, 0x56, 0x8b, 0x35, 0x34, 0x93, 0x66, 0x00),  // push esi; mov esi, [0x669334]
    UI_HOOK(0x62d3a0, jackal_start, 0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14),  // push ebx, esi, edi; mov edi, [esp+0x14]
    UI_HOOK(0x5ed9d0, win_show, 0x83, 0xec, 0x14, 0x56, 0x8b, 0xf1),  // sub esp, 20; push esi; mov esi, ecx
    UI_HOOK(0x5edcd0, win_hide, 0x53, 0x8b, 0xd9, 0x56, 0x57),        // push ebx; mov ebx, ecx; push esi; push edi
    // mov eax, [0x9b7ae4]; push ebx; xor ebx, ebx
    UI_HOOK(0x5ee190, win_set_modal, 0xa1, 0xe4, 0x7a, 0x9b, 0x00, 0x53, 0x33, 0xdb),
    // mov ecx, [0x9b7a50]; xor eax, eax
    UI_HOOK(0x5f8500, win_clear_bubble, 0x8b, 0x0d, 0x50, 0x7a, 0x9b, 0x00, 0x33, 0xc0),
    // sub esp, 0x30; push ebx; push ebp; push esi
    UI_HOOK(0x5f1820, win_update_cursor, 0x83, 0xec, 0x30, 0x53, 0x55, 0x56),
    // mov eax, [0x9b7a2c]; sub esp, 0x10
    UI_HOOK(0x5f1750, win_overlay_hide, 0xa1, 0x2c, 0x7a, 0x9b, 0x00, 0x83, 0xec, 0x10),
    // mov eax, [esp+4]; test eax, eax
    UI_HOOK(0x5ec740, win_set_cursor, 0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0),
    // mov eax, [esp+4]; cmp eax, 0x7f00
    UI_HOOK(0x5ec7c0, win_set_cursor_3, 0x8b, 0x44, 0x24, 0x04, 0x3d, 0x00, 0x7f, 0x00, 0x00),
    // sub esp, 0x1c; push ebx; mov ebx, [GetKeyState]
    UI_HOOK(0x5f5d10, win_on_key, 0x83, 0xec, 0x1c, 0x53, 0x8b, 0x1d, 0x2c, 0x93, 0x66, 0x00),
    // push ecx; mov eax, [0x696d5c]
    UI_HOOK(0x5f5fb0, win_on_char, 0x51, 0xa1, 0x5c, 0x6d, 0x69, 0x00),
    // The wheel, which the ListBox's wheel handler passes on once a notch (wheel.scene: the Datalinks' list).
    UI_HOOK(0x5f85b0, win_wheel_down, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x7c, 0x24, 0x0c),  // push esi; mov esi, ecx; push edi; mov edi, [esp+12]
    UI_HOOK(0x5f85e0, win_wheel_up, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x7c, 0x24, 0x0c),
    // sub esp, 0x30; push ebx; push ebp; push esi; mov esi, ecx
    UI_HOOK(0x5f7580, win_do_tracking, 0x83, 0xec, 0x30, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    // push -1; push 0x662cd7 (the start's window class and window)
    UI_HOOK(0x5f01f0, win_init_class, 0x6a, 0xff, 0x68, 0xd7, 0x2c, 0x66, 0x00),
};

// Written but not hooked (see the header): the activate and window-position handlers.
#if 0
    // push esi; mov esi, [esp+16]; push edi; mov edi, [esp+12]
    UI_HOOK(0x5f5c00, win_on_activate, 0x56, 0x8b, 0x74, 0x24, 0x10, 0x57, 0x8b, 0x7c, 0x24, 0x0c),
    // push ecx; push esi; mov esi, [esp+12]; push edi; mov edi, ecx
    UI_HOOK(0x5f53a0, win_on_window_pos_changing, 0x51, 0x56, 0x8b, 0x74, 0x24, 0x0c, 0x57, 0x8b, 0xf9),
    // mov eax, [ecx]; call [eax+0x108]
    UI_HOOK(0x5f5480, win_on_window_pos_changed, 0x8b, 0x01, 0xff, 0x90, 0x08, 0x01, 0x00, 0x00),
#endif

struct hook_module winplumb_module = {"winplumb", winplumb_hooks, UI_HOOK_COUNT(winplumb_hooks), NULL, NULL, -1};
