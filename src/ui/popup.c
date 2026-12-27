// The game's Popup: the window behind every scripted message (popp, popb, popt, the questions popup_ask puts, the unit
// list): a BasePop (dialog.c) with a scroll bar of its own and the look of the main screen. It is not one global object:
// the front ends (src/ui/popups.c) and many other callers build one on their stack, run it and take it apart again, and
// a factory (0x404fb0) builds one on the heap. This file is the class: its constructor and factory, the virtual
// functions it overrides in its vtable (0x6695c8), and the three functions that build one to read a message (popup_start,
// the script reader every front end calls, and pop2 and pop3, the messages a play-by-e-mail game sends to the other
// players and a single game shows in the ticker).
//
// What the class adds to a BasePop:
//  - the look: calculate_dimensions sets the margins, the colours of the text (the comm window's when it is drawn there),
//    the list's look and the style (a word in the thousands of `kind`: 0 or 5 the main screen's, sliding in above the
//    status bar; 6 the plain look of the unit list and of a popup put up while the main screen is in a mode; 2 another
//    plain one; 1000 a bare BasePop, which every override hands back to the base class) and then has the BasePop lay it
//    out; draw_frame draws the frame, the title bar and the boxes round the text and the widget, before the BasePop draws
//    the rest;
//  - showing and hiding: on the main screen it slides in and out (the main interface's slide), centred over the map,
//    with the scroll bar shown with it when the list is longer than its rows, and the sound of the slide;
//  - the route of a message (route, slot 0x17c): the low digits of `kind` send its text to the ticker or the message
//    log instead of, or as well as, showing it;
//  - a list item's back (slot 0x2c), a link in the text (slot 0x160: the Datalinks' topic is kept for the help, or the
//    home page opened), the picture's default drawing function, the scroll bar's set-up and taking down.
//
// Rebuilt as one class (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=popup gives all of it back. The object
// keeps the original's layout; the toolkit is called directly (the BasePop's own functions in dialog.c among it). The
// BasePop's run (BasePop_start, exec_3) stays the original's and calls the overrides through the vtable.
//
// Hooked, each switched on after a planted wrong value in it changed a snap of tests/scenes/popup.scene: the
// constructor, the heap factory (0x404fb0, the pointer the game keeps at 0x696ecc for the popups popup_ask and pops_18
// build), show, hide, calculate_dimensions, the window set-up (slot 0x170), the button height (0x174), the adjustment
// (0x178), the route (0x17c), draw_frame (0x180), the list item's back (0x2c), the picture's default drawing function,
// popup_start, pop2 and pop3.
//
// Hooked and checked by uirec.c's sweep against recorders, since no scene reaches them: the scroll bar's set-up and taking
// down (slots 0x20 and 0x24: no popup a scene opens has the list kind that takes the Popup's own scroll bar, not even the
// unit list over a stack of fourteen) and the link handler (slot 0x160: no scene clicks a link in a popup, and its home link
// opens a browser; the recorder stands in for ShowWindow and ShellExecuteA). Left to the original: the
// destructor (0x406c00), its scalar form (0x406bd0) and the close it starts with (0x404900): a plant that left out the
// scroll bar's destructor, or the whole destructor, changed no snap, so pop2 and pop3 here take their popups apart with
// the original's; the trivial overrides that only answer or forward (0x404b00, a jump to the BasePop's redraw; 0x404f80
// and 0x405b10, which do nothing; 0x404f90, the Win's hit test; 0x406b70 and 0x406ba0, which forward to the widget); the
// thunks on the Buffer's side (0x404420, 0x4070d0); and the functions the survey lists in this range that belong to
// other classes (0x404310 to 0x4043d0, the dialog lists' destructors 0x406670 to 0x406820, 0x406860, 0x406910 to
// 0x406af0, and the shared stubs 0x406b20 and 0x406b30).
//
// The comm-window look (a popup whose external window is the comm window, 0x733990) is reached by commlink.scene: the
// talks' popups (diplomacy_menu) start with flag 0x100000, which keeps the default external window the comm window set
// (a pf_popp/pf_popb over diplo_pop_2 starts without it, so bp_init clears it). draw_frame's comm-window rectangle a
// pixel wider changed "greeting" and "menu"; item_back returning early there changed "menu", but its comm-window colour
// pair swapped for the main one changed nothing (the text drawn on those rows takes the same colours either way).
// Not reached by any scene, and kept from the disassembly: the play-by-e-mail half of pop2 and pop3; a list item's back
// with a picture (widget kind 1); and the picture's room on a small screen in the comm window.
//
// Differences from the original that can't be seen: the exception frames are not reproduced. Differences from
// OpenSMACX/Thinker: neither has these bodies; popup_start, pop2 and pop3 are Thinker's names, the rest our own. A quirk
// kept in spirit: draw_frame's outer box, for a popup with neither text nor widget, is drawn by the original from a
// rectangle it never sets (whatever its stack held); here it is the text box's top line.
#include "popup.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/dialog.h"
#include "../engine/game.h"
#include "../engine/scroll.h"
#include "../engine/sprite.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- The object -------------------------------------------------------------------------------------------

struct game_popup {
    struct game_win win;     // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;  // 0x444
    GAME_PAD(0x9cc, 0xa14);
    struct game_win *ext;    // 0xa14: the window the popup is drawn in, when not its own (the comm window's 0x733990)
    GAME_PAD(0xa18, 0xa48);
    char *title;             // 0xa48: the title bar's text, or NULL
    GAME_PAD(0xa4c, 0x2118);
    struct game_sprite picture_sprite;  // 0x2118: a picture loaded from a file
    struct game_sprite *picture;        // 0x2144: the picture shown, or NULL
    GAME_PAD(0x2148, 0x2180);
    struct game_dlist lines;            // 0x2180: the lines of text (each item's text at 4)
    GAME_PAD(0x219c, 0x21b0);
    int32_t margin_left, margin_right, margin_top, margin_bottom;  // 0x21b0: margins asked for
    int32_t margin_x, margin_y;         // 0x21c0: the gaps asked for
    int32_t indent;                     // 0x21c8
    int32_t width_asked;                // 0x21cc: -1 for none
    int32_t *widget_vbtable;            // 0x21d0: the widget (a Dialog, list, sprite box ...) and its virtual bases
    GAME_PAD(0x21d4, 0x2218);
    int32_t widget_2218, widget_221c;   // 0x2218: two of the widget's words the window set-up clears
    GAME_PAD(0x2220, 0x2350);
    int32_t widget_kind;                // 0x2350: -1 for none; 1 a list with pictures, 2 a list with a scroll bar, 8 ...
    GAME_PAD(0x2354, 0x2e64);
    uint8_t notify_arg[0x3094 - 0x2e64];  // 0x2e64: what the route's callback is given
    void(UI_CDECL *notify)(void *arg, int a);  // 0x3094: told when a message is routed away
    GAME_PAD(0x3098, 0x30a4);
    uint32_t flags_a4;                  // 0x30a4
    uint32_t flags;                     // 0x30a8: 0x200000 the plain look; 0x400000 no callback on routing
    int32_t kind;                       // 0x30ac: the style times 10000, plus the route
    GAME_PAD(0x30b0, 0x30c0);
    int32_t height;                     // 0x30c0
    GAME_PAD(0x30c4, 0x30d0);
    int32_t button_h;                   // 0x30d0
    int32_t text_h;                     // 0x30d4: the lines' height
    int32_t picture_w;                  // 0x30d8: the picture's room
    GAME_PAD(0x30dc, 0x30e0);
    int32_t margin;                     // 0x30e0: the margin used
    int32_t gap;                        // 0x30e4
    int32_t top, bottom, left;          // 0x30e8: the margins the widget is given
    GAME_PAD(0x30f4, 0x3104);
    int32_t scale_num, scale_den;       // 0x3104: the picture's scale
    GAME_PAD(0x310c, 0x3120);
    int32_t string_color[2][4];         // 0x3120: the first two rows of the text colours
    GAME_PAD(0x3140, 0x3168);
    void *picture_draw;                 // 0x3168: the function that draws the picture (cdecl)
    GAME_PAD(0x316c, 0x322c);
    void *console;                      // 0x322c: the Console's virtual base, while the popup is the main screen's
    uint8_t scroll[0x214c];             // 0x3230: the scroll bar (a Scroll, see scroll.c)
};
GAME_AT(struct game_popup, buf, 0x444);
GAME_AT(struct game_popup, ext, 0xa14);
GAME_AT(struct game_popup, title, 0xa48);
GAME_AT(struct game_popup, picture_sprite, 0x2118);
GAME_AT(struct game_popup, picture, 0x2144);
GAME_AT(struct game_popup, lines, 0x2180);
GAME_AT(struct game_popup, margin_left, 0x21b0);
GAME_AT(struct game_popup, margin_x, 0x21c0);
GAME_AT(struct game_popup, indent, 0x21c8);
GAME_AT(struct game_popup, width_asked, 0x21cc);
GAME_AT(struct game_popup, widget_vbtable, 0x21d0);
GAME_AT(struct game_popup, widget_2218, 0x2218);
GAME_AT(struct game_popup, widget_kind, 0x2350);
GAME_AT(struct game_popup, notify_arg, 0x2e64);
GAME_AT(struct game_popup, notify, 0x3094);
GAME_AT(struct game_popup, flags_a4, 0x30a4);
GAME_AT(struct game_popup, kind, 0x30ac);
GAME_AT(struct game_popup, height, 0x30c0);
GAME_AT(struct game_popup, button_h, 0x30d0);
GAME_AT(struct game_popup, margin, 0x30e0);
GAME_AT(struct game_popup, top, 0x30e8);
GAME_AT(struct game_popup, scale_num, 0x3104);
GAME_AT(struct game_popup, string_color, 0x3120);
GAME_AT(struct game_popup, picture_draw, 0x3168);
GAME_AT(struct game_popup, console, 0x322c);
GAME_AT(struct game_popup, scroll, 0x3230);
_Static_assert(sizeof(struct game_popup) == 0x537c, "layout of the game's Popup");

// The widget's Dialog (its second virtual base) and the object its first virtual base is.
static uint8_t *widget_dialog(struct game_popup *p) { return (uint8_t *)p + 0x21d0 + p->widget_vbtable[2]; }
static uint8_t *widget_base(struct game_popup *p) { return (uint8_t *)p + 0x21d0 + p->widget_vbtable[1]; }
#define DW(o, off) (*(int32_t *)((uint8_t *)(o) + (off)))

static int style_of(const struct game_popup *p) { return popup_style(p->kind); }

// ---- The game's data and code by address ---------------------------------------------------------------------

enum {
    VTABLE_WIN = 0x6695c8, VTABLE_BUF = 0x6695c0,  // the Popup's vtables
    DIPLOPOP = 0x733990,       // the comm window: popups drawn in it take its colours
    MAIN_IFACE = 0x7ae820,     // the main screen's interface window
    SLIDE_SOUND = 0x749c88,    // the slide's sound
    IFACE_HEIGHT = 0x7af59c,   // the main interface's height (the status bar's top is the screen's height less this)
    SCREEN_H = 0x9b7b20,
    MODE_STACK = 0x7ae778, MODE_TOP = 0x7d392c,  // the interface's modes: the popup is plain over most of them
    POP_STYLE = 0x6a721c,      // the style the next popup takes (6 while the unit list or a notice is set up)
    COUNCIL = 0x703de0,        // the Council is in session: the plain look
    WIDE_PICTURE = 0x9469fc,   // the picture's room is 700 whatever the screen
    CONSOLE = 0x9156b0,
    MSG_BUF = 0x9b86a0,        // the message buffer the lines are joined into
    POP2_FILE = 0x9b8aa8,      // the script file pop2 and pop3 read (a name)
    PBEM_MSGS = 0x93a7b0,      // a play-by-e-mail game's message list per faction, 0x30 bytes each
    LINK_TOPIC = 0x7591c8, LINK_PENDING = 0x7592c8, HOME_LINK = 0x9b2068,
    HWND = 0x9b7b28,
    MSGWIN = 0x7f67f8, MSGWIN_ARG = 0x689370,  // the message log and the word it is given
    // Colours and frames.
    COLORS_DIPLO = 0x8c6e34, COLORS_MAIN = 0x8c6c74,  // pairs of words: the text colours
    TITLE_DIPLO = 0x8c6e2c, TITLE_MAIN = 0x8c6c6c,    // the title's colour (two words)
    ITEM_DIPLO = 0x8c6e5c, ITEM_MAIN = 0x8c6c9c,      // a list item's colour by its look, stepping down 8 bytes
    FRAME = 0x78d690, FRAME_PLAIN = 0x6846b0, FRAME_HEADER = 0x78d5a0, FRAME_INNER = 0x78d618, FRAME_TEXT = 0x78d528,
    FRAMES_ITEM = 0x78d960,    // a frame per list item look, 0x28 bytes each
    ITEM_PICS = 0x7794d8,      // a picture per list item look, 0x2c bytes each
    FONT = 0x7cfe8c,
    SCROLL_LOOK_A = 0x7cff30, SCROLL_LOOK_B = 0x7cff88, SCROLL_LOOK_STEP = 0x7cff5c,
    // Strings.
    S_HOMELINK = 0x6827b8, S_HOME_URL = 0x6827c4, S_OPEN = 0x6827dc, S_SCRIPT_TXT = 0x6827e4,
    S_RB = 0x6827f0, S_ALIEN_I = 0x6827f4, S_RB_2 = 0x682808, S_ALIEN_U = 0x68280c, S_SPACE = 0x682820,
    ALIEN_I_FILE = 0x691b20, ALIEN_U_FILE = 0x691b24,
    // Code.
    DEFAULT_DRAW = 0x404860,   // the picture's default drawing function (popup_draw_picture below, through its hook)
};

static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static char *text(uint32_t addr) { return (char *)game_at(addr); }
static struct game_win *main_iface(void) { return game_at(MAIN_IFACE); }
static struct game_box_frame *frame_at(uint32_t addr) { return game_at(addr); }

// The C runtime's and the game's functions this calls by address.
static int crt_strcmp(const char *a, const char *b) { return ((int (*)(const char *, const char *))game_at(0x645660))(a, b); }
static void crt_strcat(char *a, const char *b) { ((char *(*)(char *, const char *))game_at(0x645470))(a, b); }
static int base_pop_start(struct game_popup *p, char *file, char *label, int a, int b, int c, int d) {
    return ((int(UI_THIS *)(void *, char *, char *, int, int, int, int))game_at(0x601bf0))(p, file, label, a, b, c, d);
}
static int dialogs_count(struct game_popup *p) { return ((int(UI_THIS *)(void *))game_at(0x613740))((uint8_t *)p + 0x21d0); }
static void strlist_add_at(uint32_t list, uint32_t arg) { game_strlist_add(game_at(list), (int)arg); }
static void ticker(const char *line) {
    ((void(UI_THIS *)(void *, const char *, int, int, int, int))game_at(0x45c0f0))(main_iface(), line, 0x5f, 0, 1, 1);
}
static void message_log(const char *line) {
    ((void(UI_THIS *)(void *, int, const char *, int))game_at(0x4713b0))(game_at(MSGWIN), word(MSGWIN_ARG), line, 0);
}

// The popup is the main screen's: no window of its own, the main interface up, and a main-screen style.
static int on_main_screen(const struct game_popup *p, int style) {
    return !p->ext && win_is_visible(main_iface()) && (style == 0 || style == 5);
}

// The widget's list is longer than its rows (a list with a scroll bar).
static int list_overflows(struct game_popup *p) {
    return p->widget_kind == 2 && DW(widget_dialog(p), 0xcc) > DW(p, 0x21ec);
}

// ---- Pure parts --------------------------------------------------------------------------------------------

int popup_style(int32_t kind) { return kind / 10000; }

int popup_picture_room(int picture_w, int widget_w, int wide_picture, int screen_w) {
    int v = widget_w + picture_w;
    if (wide_picture) return 700;
    if (screen_w == 800) return v < 0x1ee ? v : 0x1ee;
    return v < screen_w - 0x16e ? v : screen_w - 0x16e;
}

void popup_title_rects(const struct ui_rect *outer, struct ui_rect out[3]) {
    struct ui_rect q = {outer->left + 1, outer->top + 4, outer->right - 1, outer->top + 0x1c};
    out[0] = q;
    q.left += 3, q.top += 3, q.right -= 3, q.bottom -= 3;
    out[1] = q;
    q.left += 3, q.top += 3, q.right -= 3, q.bottom -= 3;
    out[2] = q;
}

int popup_scroll_height(int top, int bottom, int a, int b, int step) {
    return (bottom - b - a - (top + 0xd) - 0x2c) / step * step + b + a - 10;
}

// ---- Life cycle --------------------------------------------------------------------------------------------

static void set_vtables(struct game_popup *p) {
    p->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    *(uint32_t *)&p->buf = game_va(VTABLE_BUF);
}

static struct game_popup *UI_THIS popup_ctor(struct game_popup *p) {
    pop_ctor((struct game_base_pop *)p);
    scroll_ctor((struct game_scroll *)p->scroll);
    set_vtables(p);
    return p;
}

// The factory the game keeps a pointer to: a Popup on the heap.
static struct game_popup *popup_new(void) {
    struct game_popup *p = game_operator_new(sizeof(struct game_popup));
    return p ? popup_ctor(p) : NULL;
}

// The destructor stays the original's (no plant in it, or in the scalar destructor or the close it starts with, changed a
// snap): the popups this file builds are taken apart through it.
static void popup_destroy(struct game_popup *p) { ((void(UI_THIS *)(void *))game_at(0x406c00))(p); }

// ---- Showing and hiding (slots 0x4 and 0x8) ------------------------------------------------------------------

static void UI_THIS popup_show(struct game_popup *p, int how) {
    if (win_is_visible(&p->win)) return;
    int style = style_of(p);
    if (style == 1000) {
        game_win_show(p, how);
        return;
    }
    if (on_main_screen(p, style)) {
        // Centred over the map, its bottom on the status bar, sliding in with its sound.
        win_move(&p->win, (*game_win_screen_w + 0x20 - p->buf.width) / 2, p->buf.neg_height - word(IFACE_HEIGHT) + word(SCREEN_H));
        game_wave_play(game_at(SLIDE_SOUND));
        game_slide_show(p, 0);
        if (list_overflows(p)) game_scroll_show(p, p->scroll);
        game_win_show(p, 3);
        game_sound_fade(game_at(SLIDE_SOUND), 0xfa);
        return;
    }
    if (p->ext && list_overflows(p)) game_scroll_show(p, p->scroll);
    game_win_show(p, how);
}

static void UI_THIS popup_hide(struct game_popup *p) {
    if (!win_is_visible(&p->win)) return;
    int style = style_of(p);
    if (style != 1000 && on_main_screen(p, style)) {
        if (win_is_visible((struct game_win *)p->scroll)) game_scroll_hide(p, p->scroll);
        game_slide_hide(p, 0);
    }
    game_win_hide(p);
}

// ---- Layout (slots 0x168, 0x170, 0x174, 0x178) ----------------------------------------------------------------

static void copy_colors(struct game_popup *p, uint32_t from) {
    for (int i = 0; i < 3; i++) {
        p->string_color[0][i] = word(from + 8 * i);
        p->string_color[1][i] = word(from + 4 + 8 * i);
    }
}

// The look, then the BasePop's layout; a main-screen popup is at least 300 high (the room added below the widget).
static int UI_THIS popup_calculate_dimensions(struct game_popup *p) {
    if (p->picture) {
        if (p->ext == game_at(DIPLOPOP) && *game_win_screen_w == 800) {
            // No room for the picture in the comm window of a small screen beside a list of more than five.
            if (p->widget_kind != 8 && dialogs_count(p) > 5) p->picture = NULL;
        } else {
            uint8_t *d = widget_dialog(p);
            int pic = p->picture->full_w * p->scale_num / p->scale_den + p->margin;
            int widget_w = DW(d, 0x5c) ? DW(d, 0x5c) : DW(d, 0x2c);
            DW(d, 0x2c) = popup_picture_room(pic, widget_w, word(WIDE_PICTURE), *game_win_screen_w);
        }
    }
    if (!p->picture_draw) p->picture_draw = (void *)(uintptr_t)game_va(DEFAULT_DRAW);
    int style = word(POP_STYLE);
    int mode = DW(game_at(MODE_STACK), 4 * word(MODE_TOP));
    if (mode != 0 && mode != 10 && !(mode == 4 && p->ext) && (style == 0 || style == 5)) style = 6;
    p->kind += style * 10000;
    if (word(COUNCIL) || style == 6) p->flags |= 0x200000;
    copy_colors(p, p->ext == game_at(DIPLOPOP) ? COLORS_DIPLO : COLORS_MAIN);
    if (style == 1000) return pop_calculate_dimensions((struct game_base_pop *)p);

    uint8_t *d = widget_dialog(p);
    DW(d, 0xb4) = 0;
    DW(d, 0x40) = 0;
    if (style != 5) DW(d, 0x48) = 0x13;
    DW(d, 0x44) = 3;
    p->button_h = 0x14;
    if (style != 5) DW(d, 0x34) = p->widget_kind == 1 ? 0x1b : 3;
    p->margin_top = p->title ? 0x26 : 0x12;
    if (win_is_visible(main_iface()) && (style == 0 || style == 5)) {
        p->margin_left = 0x21;
        p->margin_right = 0x43;
        p->margin_bottom = (*game_win_screen_w != 800 ? 0x14 : 0) + 0x1e;
        p->console = (uint8_t *)game_at(CONSOLE) + DW(*(int32_t **)game_at(CONSOLE), 4);
    } else {
        p->margin_left = 10;
        p->margin_right = 12;
        p->margin_bottom = 0x12;
        p->console = NULL;
        if (style == 6 || style == 2) {
            p->margin_left = 0x13;
            p->margin_right = 0x15;
            p->margin_top += 9;
        }
    }
    p->margin_y = 9;
    p->flags_a4 = 0x10000c0;
    DW(widget_base(p), 0x98) = 0x40;
    if (style == 6) {
        p->flags_a4 &= ~0x40u;
        DW(widget_base(p), 0x98) &= ~0x40;
    }
    p->margin_x = 0;
    p->margin_y = 4;
    int r = pop_calculate_dimensions((struct game_base_pop *)p);
    if (r) return r;
    if (on_main_screen(p, style) && p->height < 300) {
        p->bottom += 300 - p->height;
        p->height = 300;
    }
    return 0;
}

// The window's frame, set when the BasePop opens its window: none, a caption area for the title.
static void UI_THIS popup_window_setup(struct game_popup *p) {
    if (p->ext || style_of(p) == 1000) return;
    p->widget_2218 = 0;
    p->widget_221c = 0;
    win_set_border_thickness(&p->win, 0);
    win_set_caption_height(&p->win, 0);
    if (p->title) {
        p->win.title_h = 0x1a;
        p->win.flags |= 0x4000000;
    }
    win_set_bottom_border_thickness(&p->win, 0);
}

static void UI_THIS popup_button_height(struct game_popup *p) {
    if (style_of(p) != 1000) p->button_h = 0x14;
}

static void UI_THIS popup_adjust(struct game_popup *p, int a, int32_t *value, int c) {
    (void)a, (void)c;
    if (style_of(p) == 1000) return;
    if (p->ext) *value = -30;
    else *value += 3;
}

// ---- Routing a message (slot 0x17c) ----------------------------------------------------------------------------

// The lines joined into the message buffer with spaces, from the first. The original sets the list's place to its
// last line first (a step back from the head), which reading on from it undoes.
static void join_lines(struct game_dlist *l) {
    int n = l->count;
    text(MSG_BUF)[0] = 0;
    if (l->count - 1 >= -1) {
        l->cur = l->head;
        if (1 <= l->count) {
            l->cur = l->cur->prev;
            l->idx = l->count - 1;
        }
    }
    for (int i = 0; i < n; i++) {
        if (i) crt_strcat(text(MSG_BUF), text(S_SPACE));
        if (l->head) {
            l->cur = l->cur->next;
            if (++l->idx == l->count) l->idx = 0;
        }
        // (a current line with no head cannot happen: the original would read through a null item there)
        const char *s = l->cur && l->head ? *(const char **)((uint8_t *)l->cur->item + 4) : NULL;
        crt_strcat(text(MSG_BUF), s);
    }
}

// Answers whether the popup is to be shown. The route (the low digits of `kind`): 1 the ticker only, 2 the message log
// only, 0x3ea the log and shown; anything else (3, 4, none) shown.
static int UI_THIS popup_route(struct game_popup *p) {
    if (style_of(p) == 1000) return 1;
    int route = p->kind % 10000;
    if (!route) return 1;
    join_lines(&p->lines);
    switch (route) {
    case 1:
        ticker(text(MSG_BUF));
        if (!(p->flags & 0x400000) && p->notify) p->notify(p->notify_arg, 1);
        return 0;
    case 2:
    case 0x3ea:
        message_log(text(MSG_BUF));
        if (!(p->flags & 0x400000) && p->notify) p->notify(p->notify_arg, 1);
        return route == 0x3ea;
    default:
        return 1;
    }
}

// ---- Drawing (slots 0x180, 0x2c, the picture's function) --------------------------------------------------------

static void draw_title(struct game_popup *p, struct game_buffer *b, struct ui_rect outer, uint32_t color) {
    (*game_char_upper)(p->title);
    struct ui_rect r[3];
    popup_title_rects(&outer, r);
    buffer_box_sprite(b, &r[0].left, frame_at(FRAME_HEADER));
    buffer_box_sprite(b, &r[1].left, frame_at(FRAME_INNER));
    buffer_set_font(b, game_at(FONT), NULL, NULL, NULL);
    buffer_set_text_color(b, word(color), word(color + 4), 1, 1);
    char *t = p->title;
    if (t) buffer_write_cent_l_7(b, t, &r[2].left, (int)strlen(t));
}

// Draws the frame, the title bar and the boxes round the text and the widget. Answers 1 when the popup's own window
// was filled (the BasePop then draws no background of its own).
static int UI_THIS popup_draw_frame(struct game_popup *p) {
    int style = style_of(p);
    if (style == 1000) return 0;
    if (p->ext == game_at(DIPLOPOP)) {
        // In the comm window: its rectangle, less the portrait's side, filled and framed there.
        struct game_win *w = p->ext;
        struct game_buffer *wb = (struct game_buffer *)((uint8_t *)w + 0x444);
        buffer_set_clip(&p->buf, p->buf.full);
        const int32_t *full = wb->full;
        int32_t r[4] = {full[0] + 0x17, full[1], full[2] - 0x37, full[3] + 5};
        game_graphic_win_fill_rect(w, r, 9);
        int32_t right = r[2];
        buffer_box_sprite(wb, r, frame_at(FRAME));
        if (p->title) {
            struct ui_rect o = {full[0] + 0x1a, full[1], full[2] - 0x3a, full[3]};
            draw_title(p, wb, o, TITLE_DIPLO);
        }
        int32_t x0 = p->left + p->picture_w + p->indent + p->margin - 3;
        int32_t y = p->top + p->margin;
        int32_t t[4] = {x0, y - 3, right - 7, p->text_h + y};
        if (p->text_h) buffer_box_sprite(wb, t, frame_at(FRAME_TEXT));
        int32_t o[4] = {t[0] - 3, t[1] - 3, t[2] + 3, t[3] + 3};
        buffer_box_sprite(wb, o, frame_at(FRAME_HEADER));
        return 0;
    }
    struct game_buffer *b = &p->buf;
    buffer_set_clip(b, b->full);
    graphic_win_fill(&p->win, 9);
    int32_t r[4] = {b->full[0], b->full[1], b->full[2], b->full[3]};
    int main_look = win_is_visible(main_iface()) && (style == 0 || style == 5);
    if (main_look) r[0] += 0x17, r[2] -= 0x37, r[3] += 5;
    int plain = style == 6 || style == 2;
    int32_t q[4] = {r[0], r[1], r[2], r[3]};
    buffer_box_sprite(b, q, frame_at(plain ? FRAME_PLAIN : FRAME));
    if (p->title) {
        struct ui_rect o = {b->full[0], b->full[1], b->full[2], b->full[3]};
        if (plain) o.left += 9, o.top += 9, o.right -= 9, o.bottom -= 9;
        if (win_is_visible(main_iface()) && (style == 0 || style == 5)) o.left += 0x1a, o.right -= 0x3a;
        else o.left += 3, o.right -= 3;
        draw_title(p, b, o, TITLE_MAIN);
    }
    // The box round the text, then the box round the text and the widget together.
    int32_t x = p->left + p->picture_w + p->indent + p->margin;
    int32_t y = p->top + p->margin;
    int32_t right = r[2] - 10 - (plain ? 9 : 0) + 3;
    int32_t t[4] = {x - 3, y - 3, right, p->text_h + y};
    if (p->text_h) {
        buffer_box_sprite(b, t, frame_at(FRAME_TEXT));
        y += p->gap + p->text_h;
    }
    if (p->width_asked >= 0) x = p->width_asked;
    int32_t wr[4] = {0, 0, 0, 0};
    if (p->widget_kind != -1) {
        uint8_t *d = widget_dialog(p);
        wr[0] = x, wr[1] = y, wr[2] = DW(d, 0x5c) + x, wr[3] = DW(d, 0x60) + y;
        if (p->text_h) wr[0] = t[0], wr[2] = t[2];
    } else {
        wr[0] = t[0], wr[1] = t[1], wr[2] = t[2], wr[3] = t[1];
    }
    int32_t u[4];
    if (p->text_h) {
        if (p->widget_kind != -1 && !p->picture) game_union_rect(u, wr, t);
        else u[0] = t[0], u[1] = t[1], u[2] = t[2], u[3] = t[3];
    } else {
        memcpy(u, wr, sizeof u);
    }
    int32_t o[4] = {u[0] - 3, u[1] - 3, u[2] + 3, u[3] + 3};
    buffer_box_sprite(b, o, frame_at(FRAME_HEADER));
    return p->ext == NULL;
}

// A list item's back: its frame by its look (0 to 3) and its text colour; a list with pictures (kind 1) draws the
// look's picture first, centred on the row.
static int UI_THIS popup_item_back(struct game_popup *p, struct game_win *w, int unused, int look, const int32_t *rect) {
    (void)unused;
    if (!w || !rect || style_of(p) == 1000) return 0;
    struct game_buffer *b = (struct game_buffer *)((uint8_t *)w + 0x444);
    buffer_set_clip(b, b->full);
    int32_t q[4] = {rect[0], rect[1], rect[2], rect[3]};
    if (p->widget_kind == 1) {
        struct game_sprite *s = (struct game_sprite *)game_at(ITEM_PICS + 0x2c * look);
        q[0] += 3;
        sprite_draw_2(s, b, s->key, q[0], (q[3] - s->full_h - q[1]) / 2 + q[1], 1, 1);
        q[0] += 0x15;
    }
    buffer_box_sprite(b, q, frame_at(FRAMES_ITEM + 0x28 * look));
    uint32_t c = (p->ext == game_at(DIPLOPOP) ? ITEM_DIPLO : ITEM_MAIN) - 8 * look;
    buffer_set_text_color(b, word(c), word(c + 4), 1, 1);
    return 1;
}

// The picture's default drawing function (cdecl, set by calculate_dimensions when none is): the picture a little up
// and to the left of its place.
static void UI_CDECL popup_draw_picture(struct game_sprite *s, struct game_win *host, int id, int x, int y) {
    (void)id;
    sprite_draw_2(s, host ? (struct game_buffer *)((uint8_t *)host + 0x444) : NULL, s->key, x - 5, y - 6, 1, 1);
}

// ---- The scroll bar (slots 0x20 and 0x24) and links (slot 0x160) ---------------------------------------------------
// No scene reaches these (see the header); they call the visibility test and the window's ShowWindow import by their game
// addresses, so that uirec.c's recorder, which checks them, sees every call.

static int visible_by_address(void *w) { return ((int(UI_THIS *)(void *))game_at(0x5f7e90))(w); }

static void *UI_THIS popup_scroll_make(struct game_popup *p) {
    if (style_of(p) == 1000) return NULL;
    game_scroll_look_default();
    int h = popup_scroll_height(p->buf.full[1], p->buf.full[3], word(SCROLL_LOOK_A), word(SCROLL_LOOK_B), word(SCROLL_LOOK_STEP));
    game_scroll_init(p->scroll, p->buf.width - 0x2b, 0x15, 0x18, h, p, (void *)-1, 1);
    UI_VCALL(void(UI_THIS *)(void *), p->scroll, 0x8);
    if (visible_by_address(&p->win)) game_scroll_show(p, p->scroll);
    return p->scroll;
}

static void *UI_THIS popup_scroll_drop(struct game_popup *p, void *scroll) {
    if (style_of(p) == 1000) return scroll;
    if (visible_by_address(&p->win)) game_scroll_hide(p, scroll);
    return NULL;
}

// A link in the text clicked: the home link opens the publisher's page (the game minimised); any other is a Datalinks
// topic, kept for the help to open once the popup has gone. Answers 1 for none or the home link.
static int UI_THIS popup_link(struct game_popup *p, int unused, const char *link) {
    (void)p, (void)unused;
    if (!link) return 1;
    if (!game_stricmp(link, text(S_HOMELINK))) {
        *(int32_t *)game_at(HOME_LINK) = 1;
        ((void(UI_CDECL *)(void))game_at(0x604a90))();
        ((int(__attribute__((stdcall)) *)(uint32_t, int)) * (void **)game_at(0x669320))((uint32_t)word(HWND), 0);
        ((int(__attribute__((stdcall)) *)(void *, const char *, const char *, const char *, const char *, int)) *
         (void **)game_at(0x669268))(NULL, text(S_OPEN), text(S_HOME_URL), NULL, NULL, 1);
        return 1;
    }
    text(LINK_TOPIC)[0] = 0;
    crt_strcat(text(LINK_TOPIC), link);
    *(int32_t *)game_at(LINK_PENDING) = 1;
    ((void(UI_CDECL *)(void))game_at(0x604a90))();
    return 0;
}

// ---- Reading a message: popup_start, pop2, pop3 ------------------------------------------------------------------

static int file_exists(uint32_t name, uint32_t mode) {
    void *f = game_crt_fopen(text(name), text(mode));
    if (!f) return 0;
    game_fclose(f);
    return 1;
}

// popup_start (0x406380): the BasePop's start on a file and label. A message from the game's script (its file or
// SCRIPT.txt) in Alien Crossfire is read first from an alien player's own script, or in the talks the alien rival's,
// when that file exists, and from the given file when the label is not there.
static int UI_THIS popup_start(struct game_popup *p, char *file, char *label, int a, int b, int c, int d) {
    if (crt_strcmp(file, *game_script_file) && crt_strcmp(file, text(S_SCRIPT_TXT)))
        return base_pop_start(p, file, label, a, b, c, d);
    uint32_t alien_file = 0;
    if (game_faction_defs[*game_current_faction].rule_flags & RULE_FLAG_ALIEN) {
        if (*game_expansion && file_exists(S_ALIEN_I, S_RB)) alien_file = ALIEN_I_FILE;
    } else if (*game_expansion) {
        int rival = *game_diplo_second;
        if (rival > 0 && rival < 8 && (game_faction_defs[rival].rule_flags & RULE_FLAG_ALIEN) && file_exists(S_ALIEN_U, S_RB_2))
            alien_file = ALIEN_U_FILE;
    }
    if (alien_file && !base_pop_start(p, *(char **)game_at(alien_file), label, a, b, c, d)) return 0;
    return base_pop_start(p, file, label, a, b, c, d);
}

// A play-by-e-mail game's message to a faction: the message buffer as the text, with the argument given.
static void pbem_message(int faction, uint32_t arg) {
    uint32_t e = PBEM_MSGS + 0x30 * faction;
    *(uint32_t *)game_at(e + 0x1c) = game_va(MSG_BUF);
    *(int32_t *)game_at(e + 0x20) = 0;
    *(int32_t *)game_at(e + 0x24) = 0;
    strlist_add_at(e, arg);
}
static int human_byte(int bit) { return ((const uint8_t *)game_human_factions)[0] & (uint8_t)(1u << bit); }
static int human_byte2(int bit) { return ((const uint8_t *)game_human_factions)[1] & (uint8_t)(1u << bit); }

// pop2 (0x405140): a label of the game's script as one line: in a play-by-e-mail game sent to the players (all of them
// for target -1, a base's owner for a base, faction -2 - target below that); else put in the ticker and, with the
// warnings word's bit 0x20000, shown with the picture. Answers the button chosen, or 0.
static int popup_pop2(char *label, char *picture, int target) {
    struct game_popup pop;
    popup_ctor(&pop);
    popup_start(&pop, text(POP2_FILE), label, -1, 0, 0, 0);
    join_lines(&pop.lines);
    int r = 0;
    if (*game_pbem) {
        if (target == -1) {
            for (int i = 1; i < 8; i++)
                if (human_byte(i) && human_byte2(i)) pbem_message(i, 0x10000000);
        } else if (target >= 0) {
            int f = game_bases[target].faction;
            if (human_byte(f)) pbem_message(f, (uint32_t)target | 0x40000000);
        } else if (target < -1) {
            int f = -1 - target;
            if (human_byte(f) && human_byte2(f)) pbem_message(f, 0x10000000);
        }
    } else {
        ticker(text(MSG_BUF));
        if (*game_warnings & 0x20000) {
            int w, h;
            if (picture && !game_pcx_dimensions(picture, &w, &h) && !game_sprite_init(&pop.picture_sprite, picture, w, h))
                pop.picture = &pop.picture_sprite;
            r = game_base_pop_exec_3(&pop, 0, 0);
        }
    }
    popup_destroy(&pop);
    return r;
}

// pop3 (0x4055a0): the same about a map square: in a play-by-e-mail game sent to the faction given (above 0) or to
// every player, with the square when it is on the map; else put in the ticker.
static int popup_pop3(char *label, int unused, int faction, int x, int y) {
    (void)unused;
    struct game_popup pop;
    popup_ctor(&pop);
    popup_start(&pop, text(POP2_FILE), label, -1, 0, 0, 0);
    join_lines(&pop.lines);
    if (*game_pbem) {
        int on_map = y >= 0 && y < *game_map_height && x >= 0 && x < *game_map_width;
        if (faction > 0) {
            if (on_map) pbem_message(faction, (uint32_t)(*game_map_width * y + x) | 0x80000000u);
        } else {
            for (int i = 1; i < 8; i++)
                if (human_byte2(i) && human_byte(i) && on_map) pbem_message(i, (uint32_t)(*game_map_width * y + x) | 0x80000000u);
        }
    } else {
        ticker(text(MSG_BUF));
    }
    popup_destroy(&pop);
    return 0;
}

// ---- Hooks -------------------------------------------------------------------------------------------------

static const struct hook popup_hooks[] = {
    UI_HOOK(0x406260, popup_scroll_make, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),
    UI_HOOK(0x406330, popup_scroll_drop, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x4050a0, popup_link, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x0c),
    UI_HOOK(0x404860, popup_draw_picture, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x14),  // push ebp; mov ebp, esp; mov ecx, [ebp+0x14]
    UI_HOOK(0x4048a0, popup_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x68, 0x07, 0x65, 0x00),  // push -1; push handler
    UI_HOOK(0x404920, popup_show, 0x55, 0x8b, 0xec, 0x56, 0x57, 0x8b, 0xf1),
    UI_HOOK_CALL(0x404a80, popup_hide, 0x56, 0x57, 0x8b, 0xf1, 0xe8, 0x07, 0x34, 0x1f, 0x00),  // push esi; push edi; mov esi, ecx; call win_is_visible
    UI_HOOK(0x404b10, popup_calculate_dimensions, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),
    UI_HOOK(0x404ef0, popup_window_setup, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x14, 0x0a, 0x00, 0x00),
    UI_HOOK(0x404fb0, popup_new, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x85, 0x07, 0x65, 0x00),
    UI_HOOK(0x405020, popup_button_height, 0x8b, 0x91, 0xac, 0x30, 0x00, 0x00),
    UI_HOOK(0x405050, popup_adjust, 0x55, 0x8b, 0xec, 0x8b, 0x91, 0xac, 0x30, 0x00, 0x00),
    UI_HOOK(0x405140, popup_pop2, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x4055a0, popup_pop3, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x405910, popup_route, 0x55, 0x8b, 0xec, 0x51, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x405b20, popup_item_back, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),
    UI_HOOK(0x405c80, popup_draw_frame, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x44),
    UI_HOOK(0x406380, popup_start, 0x55, 0x8b, 0xec, 0x51, 0xa1, 0x0c, 0x1b, 0x69, 0x00),
};

struct hook_module popup_module = {"popup", popup_hooks, UI_HOOK_COUNT(popup_hooks), NULL, NULL, -1};
