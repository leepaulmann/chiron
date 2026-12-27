// The Jackal network library's session dialog (a window class) and a few dead or start-and-exit pieces next to it,
// reimplemented from terranx.exe 2.0's disassembly (neither OpenSMACX nor Thinker has them).
//
// The session dialog (vtable 0x670ddc, its Buffer part's 0x670dd4, 0x37a8 bytes; only the dead code at 0x630d70 and
// 0x631050 builds one): a GraphicWin with its Buffer at +0x444, a Time at +0xa14 (the refresh timer), an arena at
// +0xa3c, a ListBox at +0xa50 (its Win part at +0x48 and its Dialog part at +0xa60, found through the vbase table at
// +0xa50), three push buttons at +0x15a4 (create), +0x20a4 (join) and +0x2ba4 (cancel), the network object at +0x36a4,
// the list of sessions (a ring, at +0x36a8, with its virtual base arena at +0x36e0), the rectangles of the frame
// (+0x36e8), the title (+0x36f8), the list header (+0x375c) and the list (+0x374c), the colours and line counts of the
// three, the row height (+0x376c), the window's size (+0x3798, +0x379c), the most players a new session may have
// (+0x37a0) and the dialog's result (+0x37a4).
// - The constructor (0x63bb20), the close (0x63bd10: the timer, the sessions destroyed, the ListBox, the buttons and
//   the window closed, the fields back to their defaults), the destructor (0x633010), its deleting destructor
//   (0x633160) and the Buffer part's thunk to that (0x633740).
// - Two scales of a number by the window's size over 600 and 440 (0x63beb0, 0x63bee0).
// - The init (0x63bf10): the window, the picture on it, the three buttons one above the other at its right, and the
//   list's rectangle, rounded down to whole rows of the most players; answers the first failure's code.
// - The run (0x63c340: the timer started at a second, a refresh, the window modal, then hidden; answers the network
//   object's word at +0x760), the timer's callback (0x63c4e0) and the refresh if this is the active window (0x63c390).
// - The buttons (0x63c3a0: -2 cancels, -1 joins the chosen session, 0 creates one; 0x63c500 is a slot that does
//   nothing), the create (0x63c510: popups for the names and the number of players), the join (0x63c6d0), and the
//   refresh (0x63c7c0: the list emptied and enumerated again, the ListBox filled with the sessions). Quirk kept: the
//   ListBox walks the ring backwards from the last session and gives each row the name of one session with the data
//   of the one after it.
// - The draws (0x63c9d0: two captions, the list 0x63caa0 and the frame, which 0x63cd50 draws alone) and the ListBox's
//   row picture (0x63cdc0: the logo, centred in the row's height).
//
// Also here: the library's two screen metrics (0x63b910), its sine table of a quarter turn (0x63b940) with the
// fixed-point sine and cosine lookups (0x63b9b0, 0x63bac0), the load and close of the logo sprite at 0x9beae8
// (0x63ce20, 0x63cef0; its static initializer and exit handler, 0x63bae0 and 0x63bb00, are statinit.c's shapes), two
// buttons' init slots (0x62c030, 0x625330) and the network voice receiver's deleting destructor (0x6336d0) with its
// jump to the base destructor (0x633720) and thunk (0x633730).
//
// Checks. The dialog is never built in a Chiron run, so each function is a UI_HOOK checked by a host step on scratch
// objects, `host sess_life V` (jacksess_life.c, jacksess.scene).
#include <stdint.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "../ui/ui.h"

#define STD __attribute__((stdcall))

enum {
    VT_SESS = 0x670ddc, VT_SESS_BUF = 0x670dd4, VBT_LIST = 0x66eaf0, VT_LIST_BASE = 0x669408, VT_LIST = 0x66eae8,
    VBASE_LIST_BASE = 0x669404, VBASE_LIST = 0x66eae4, VT_HEAP = 0x6693ac,
    G_HEAP_LIST = 0x9b3374, G_MODAL = 0x9b7ae0, G_GAME_HWND = 0x9b7b28, G_PARENT = 0x9b8dd0,
    G_LABEL_JOIN = 0x9b8d80, G_LABEL_CANCEL = 0x9b8d84, G_BUTTON_LOOK = 0x9bc118,
    TEXT_NAME = 0x9bb5e8, TEXT_PLAYER = 0x9bb6e8, TEXT_PASSWORD = 0x9bb7e8, POP_FACTORY = 0x696ecc,
    LOGO = 0x9beae8, LOGO_KEY = 0x9beaf0, LOGO_W = 0x9beb00, LOGO_H = 0x9beb04,
    METRIC_X = 0x9be6d4, METRIC_Y = 0x9be6d8, SINES = 0x9be6dc, IMP_METRICS = 0x669334,
    K_TURNS = 0x671030, K_ONE_UNIT = 0x671028,
};

struct rect4 {
    int32_t l, t, r, b;
};
// A node of a ring: the item, the next and the previous node.
struct sess_node {
    void *vbptr;
    int32_t key;
    uint8_t *item;
    struct sess_node *next, *prev;
};
// The session list: the head, the current node and its index, the count.
struct sess_list {
    void **vtable;
    int32_t *vbptr;
    struct sess_node *head, *cur;
    int32_t count, index;
};
struct sess {
    void **vtable;                          // 0
    uint8_t p4[0x444 - 4];
    void *buf_vtable;                       // 0x444
    uint8_t p448[0x970 - 0x448];
    void *font;                             // 0x970
    uint8_t p974[0xa14 - 0x974];
    uint8_t timer[0x28];                    // 0xa14
    uint8_t arena[0x14];                    // 0xa3c
    uint8_t listbox[0x15a4 - 0xa50];        // 0xa50
    uint8_t btn_create[0xb00];              // 0x15a4
    uint8_t btn_join[0xb00];                // 0x20a4
    uint8_t btn_cancel[0xb00];              // 0x2ba4
    uint8_t *net;                           // 0x36a4
    struct sess_list list;                  // 0x36a8
    uint8_t p36c0[0x36e0 - 0x36c0];
    void *heap_vtable;                      // 0x36e0
    uint32_t heap_saved;                    // 0x36e4
    struct rect4 frame;                     // 0x36e8
    struct rect4 title;                     // 0x36f8
    int32_t w3708, w370c, w3710;            // 0x3708
    int32_t color_text, color_text2;        // 0x3714
    struct rect4 window;                    // 0x371c
    int32_t fill;                           // 0x372c
    int32_t line_hi, line_lo, lines;        // 0x3730
    int32_t w373c, w3740, w3744, w3748;     // 0x373c
    struct rect4 rows;                      // 0x374c
    struct rect4 header;                    // 0x375c
    int32_t row_height;                     // 0x376c
    int32_t rows_fill;                      // 0x3770
    int32_t row_hi, row_lo, row_lines;      // 0x3774
    int32_t w3780, selected_color;          // 0x3780
    int32_t ink[4];                         // 0x3788
    int32_t width, height;                  // 0x3798
    int32_t max_players;                    // 0x37a0
    int32_t result;                         // 0x37a4
};
_Static_assert(sizeof(struct sess) == 0x37a8, "layout of the session dialog");
_Static_assert(__builtin_offsetof(struct sess, listbox) == 0xa50, "listbox");
_Static_assert(__builtin_offsetof(struct sess, list) == 0x36a8, "list");
_Static_assert(__builtin_offsetof(struct sess, frame) == 0x36e8, "frame");
_Static_assert(__builtin_offsetof(struct sess, window) == 0x371c, "window");
_Static_assert(__builtin_offsetof(struct sess, rows) == 0x374c, "rows");
_Static_assert(__builtin_offsetof(struct sess, width) == 0x3798, "width");

static int32_t *i32(uint32_t addr) { return (int32_t *)game_at(addr); }
static char *text(uint32_t addr) { return (char *)game_at(addr); }
static void *va(uint32_t addr) { return (void *)(uintptr_t)game_va(addr); }
static uint8_t *buf_of(void *win) { return (uint8_t *)win + 0x444; }

// Calls of the game's methods by address.
#define M0(R, addr, self) ((R(UI_THIS *)(void *))game_at(addr))(self)
#define M1(R, addr, self, A, a) ((R(UI_THIS *)(void *, A))game_at(addr))(self, a)
#define M2(R, addr, self, A, a, B, b) ((R(UI_THIS *)(void *, A, B))game_at(addr))(self, a, b)
#define M3(R, addr, self, A, a, B, b, C, c) ((R(UI_THIS *)(void *, A, B, C))game_at(addr))(self, a, b, c)
#define M4(R, addr, self, A, a, B, b, C, c, D, d) ((R(UI_THIS *)(void *, A, B, C, D))game_at(addr))(self, a, b, c, d)

// The ListBox's Win part (+vbtable[1]) and Dialog part (+vbtable[2]).
static uint8_t *lb_part(struct sess *s, int k) { return s->listbox + (*(int32_t **)s->listbox)[k]; }

// Deletes an object through the vtable of its virtual base.
static void delete_virtual(void *obj) {
    void *base = (uint8_t *)obj + (*(int32_t **)obj)[1];
    ((void(UI_THIS *)(void *, int))(*(void ***)base)[0])(base, 1);
}

// Takes every session out of the list and deletes it and its node; the list's slot 1 hears of each.
static void list_clear(struct sess_list *l) {
    if (!l->head) return;
    for (int i = 0; i < l->count; i++) {
        struct sess_node *n = l->head;
        l->cur = n->next;
        uint8_t *item = n->item;
        ((void(UI_THIS *)(void *, void *))l->vtable[1])(l, item);
        if (item) delete_virtual(item);
        l->head->item = NULL;
        n = l->head;
        if (n) delete_virtual(n);
        l->head = l->cur;
    }
    l->head = NULL;
    l->index = 0;
    l->count = 0;
}

// ---- Construction and destruction ----------------------------------------------------------------------------------

static void *UI_THIS sess_ctor(struct sess *s) {
    M0(void, 0x5d4cf0, s);
    M0(void, 0x6161d0, s->timer);
    M0(void, 0x5d4560, s->arena);
    M1(void, 0x609db0, s->listbox, int, 1);
    M0(void, 0x62bf20, s->btn_create);
    M0(void, 0x62bf20, s->btn_join);
    M0(void, 0x62bf20, s->btn_cancel);
    s->list.vbptr = va(VBT_LIST);
    s->heap_vtable = va(VT_HEAP);
    s->heap_saved = (uint32_t)*i32(G_HEAP_LIST);
    *i32(G_HEAP_LIST) = 0;
    s->list.vtable = va(VT_LIST_BASE);
    *(void **)((uint8_t *)&s->list.vbptr + s->list.vbptr[1]) = va(VBASE_LIST_BASE);
    s->list.head = NULL;
    s->list.cur = NULL;
    s->list.count = 0;
    s->list.index = 0;
    *(int32_t *)((uint8_t *)s + 0x36c0) = 0;
    s->list.vtable = va(VT_LIST);
    *(void **)((uint8_t *)&s->list.vbptr + s->list.vbptr[1]) = va(VBASE_LIST);
    s->w3710 = 2;
    s->lines = 2;
    s->vtable = va(VT_SESS);
    s->buf_vtable = va(VT_SESS_BUF);
    s->net = NULL;
    s->result = 0;
    s->w3708 = 0;
    s->w370c = 0;
    s->color_text = 0;
    s->color_text2 = 7;
    s->fill = 0xff;
    s->line_hi = 0;
    s->line_lo = 0;
    s->w373c = 0;
    s->w3740 = -1;
    s->w3744 = 1;
    s->w3748 = 1;
    s->rows_fill = 7;
    s->row_hi = 0xf7;
    s->row_lo = 0;
    s->row_lines = 3;
    s->w3780 = 0;
    s->selected_color = 0xf8;
    s->ink[0] = 0;
    s->ink[1] = -1;
    s->ink[2] = 1;
    s->ink[3] = 1;
    return s;
}

static void UI_THIS sess_close(struct sess *s) {
    M0(void, 0x616780, s->timer);
    list_clear(&s->list);
    s->list.index = 0;
    M0(void, 0x609f20, s->listbox);
    UI_VCALL(void(UI_THIS *)(void *), s->btn_create, 0x168);
    UI_VCALL(void(UI_THIS *)(void *), s->btn_join, 0x168);
    UI_VCALL(void(UI_THIS *)(void *), s->btn_cancel, 0x168);
    M0(void, 0x5d4e40, s);
    s->color_text2 = 7;
    s->rows_fill = 7;
    s->net = NULL;
    s->result = 0;
    s->width = 0;
    s->height = 0;
    s->w3708 = 0;
    s->w370c = 0;
    s->w3710 = 2;
    s->color_text = 0;
    s->fill = 0xff;
    s->line_hi = 0;
    s->line_lo = 0;
    s->lines = 2;
    s->w373c = 0;
    s->w3740 = -1;
    s->w3744 = 1;
    s->w3748 = 1;
    s->row_hi = 0;
    s->row_lo = 0;
    s->row_lines = 2;
    s->w3780 = 0;
    s->selected_color = 0xf8;
    s->ink[0] = 0;
    s->ink[1] = -1;
    s->ink[2] = 1;
    s->ink[3] = 1;
}

static void UI_THIS sess_dtor(struct sess *s) {
    s->vtable = va(VT_SESS);
    s->buf_vtable = va(VT_SESS_BUF);
    M0(void, 0x63bd10, s);
    s->list.vtable = va(VT_LIST);
    *(void **)((uint8_t *)&s->list.vbptr + s->list.vbptr[1]) = va(VBASE_LIST);
    M0(void, 0x402970, &s->list);
    s->list.index = 0;
    s->list.vtable = va(VT_LIST_BASE);
    *(void **)((uint8_t *)&s->list.vbptr + s->list.vbptr[1]) = va(VBASE_LIST_BASE);
    M0(void, 0x402970, &s->list);
    s->list.index = 0;
    s->heap_vtable = va(VT_HEAP);
    *i32(G_HEAP_LIST) = (int32_t)s->heap_saved;
    M0(void, 0x62c010, s->btn_cancel);
    M0(void, 0x62c010, s->btn_join);
    M0(void, 0x62c010, s->btn_create);
    M0(void, 0x609ec0, s->listbox + 0x48);
    M0(void, 0x608e10, s->listbox + 0xa60);
    M0(void, 0x5d4dd0, s->listbox + 0x48);
    M0(void, 0x5d45b0, s->arena);
    M0(void, 0x616200, s->timer);
    M0(void, 0x5d4dd0, s);
}

static void *UI_THIS sess_delete(struct sess *s, int flags) {
    M0(void, 0x633010, s);
    if (flags & 1) ((void (*)(void *))game_at(0x64557f))(s);
    return s;
}

static void *UI_THIS sess_buf_delete(uint8_t *part, int flags) {
    return M1(void *, 0x633160, part - 0x444, int, flags);
}

// ---- The scales ----------------------------------------------------------------------------------------------------

static int32_t UI_THIS sess_scale_x(struct sess *s, int32_t v) {
    return (int32_t)((uint32_t)s->width * (uint32_t)v) / 600;
}

static int32_t UI_THIS sess_scale_y(struct sess *s, int32_t v) {
    return (int32_t)((uint32_t)s->height * (uint32_t)v) / 440;
}

// ---- The init ------------------------------------------------------------------------------------------------------

static int UI_THIS sess_init(struct sess *s, uint8_t *net, void *title, uint8_t *picture, int32_t w, int32_t h,
                             int32_t players) {
    if (!players) return 3;
    if (!net || !picture) return 0x10;
    if (!*(int32_t *)(picture + 8)) return 7;
    s->max_players = players;
    s->net = net;
    int32_t gap_x = (int32_t)((uint32_t)w * 10) / 600;
    int32_t gap_y = (int32_t)((uint32_t)h * 10) / 440;
    s->width = w;
    s->height = h;
    int r = ((int(UI_THIS *)(void *, int, int, int, int, void *, int, int32_t, int, int))game_at(0x5d4ef0))(
        s, 0, 0, w, h, title, 0x800, *i32(G_PARENT), 0, 0);
    if (r) return r;
    M0(void, 0x5ed5c0, s);
    M4(void, 0x5dac70, buf_of(s), void *, picture, int, 0, int, 0, int, 0);
    // The buttons' column: width, height, left and the top of the first.
    int32_t cw = s->width;
    int32_t bw = (int32_t)((uint32_t)cw * 200) / 600;
    int32_t bh = (int32_t)((uint32_t)*(int32_t *)(picture + 0x10) * 7) / 4;
    int32_t x = cw - (int32_t)((uint32_t)cw * 10) / 600 - bw;
    int32_t y = s->height - 3 * (bh + gap_y);
    typedef int(UI_THIS * button_fn)(void *, char *, int, int32_t, int32_t, int32_t, int32_t, void *, int);
    button_fn button = (button_fn)game_at(0x607210);
    r = button(s->btn_join, (char *)(uintptr_t)*i32(G_LABEL_JOIN), -1, x, y, bw, bh, s, 0);
    if (r) return r;
    M4(void, 0x5dac70, buf_of(s->btn_join), void *, picture, int, 0, int, 0, int, 0);
    UI_VCALL(void(UI_THIS *)(void *), s->btn_join, 0xf8);
    y += bh + gap_y;
    r = button(s->btn_create, text(0x698b84), 0, x, y, bw, bh, s, 0);
    if (r) return r;
    M4(void, 0x5dac70, buf_of(s->btn_create), void *, picture, int, 0, int, 0, int, 0);
    UI_VCALL(void(UI_THIS *)(void *), s->btn_create, 0xf8);
    y += bh + gap_y;
    r = button(s->btn_cancel, (char *)(uintptr_t)*i32(G_LABEL_CANCEL), -2, x, y, bw, bh, s, 0);
    if (r) return r;
    M4(void, 0x5dac70, buf_of(s->btn_cancel), void *, picture, int, 0, int, 0, int, 0);
    UI_VCALL(void(UI_THIS *)(void *), s->btn_cancel, 0xf8);
    s->title.t = gap_y;
    s->title.l = gap_x;
    s->title.r = w - 2 * gap_x - *(int32_t *)((uint8_t *)s + 0x3068);
    s->title.b = gap_y - *(int32_t *)((uint8_t *)s + 0x306c);
    s->frame.l = gap_x;
    s->header.r = w - gap_x;
    int32_t left = s->title.r + gap_x;
    s->frame.b = h - gap_y;
    s->header.l = left;
    s->header.t = gap_y;
    s->header.b = s->title.b;
    s->frame.t = s->title.b;
    s->frame.r = s->title.r;
    s->rows.l = left;
    s->rows.r = w - gap_x;
    s->rows.t = s->title.b;
    int32_t bottom = *(int32_t *)((uint8_t *)s + 0x21f4) - 2 * gap_y;
    s->rows.b = bottom;
    s->row_height = (bottom - 2 * s->row_lines - s->title.b) / players;
    s->rows.b = s->row_height * players + s->title.b;
    M0(void, 0x609f20, s->listbox);
    r = M2(int, 0x609470, lb_part(s, 2), struct rect4 *, &s->frame, int, 0);
    if (r) return r;
    *(int32_t *)(lb_part(s, 2) + 0xac) = 0;
    *(int32_t *)(lb_part(s, 2) + 0xb0) = 0;
    *(int32_t *)(lb_part(s, 2) + 0xb4) = 2;
    *(int32_t *)(lb_part(s, 2) + 0x6c) = 2;
    M4(void, 0x609c90, lb_part(s, 2), int32_t, s->color_text, int, -1, int, 1, int, 1);
    M4(void, 0x609cc0, lb_part(s, 2), int32_t, s->color_text2, int, -1, int, 1, int, 1);
    M3(void, 0x609c60, lb_part(s, 2), void *, s->font, int, 0, int, 0);
    *(int32_t *)(lb_part(s, 2) + 0x34) = *i32(LOGO_W);
    return 0;
}

// ---- The run, the timer and the buttons ----------------------------------------------------------------------------

static int32_t UI_THIS sess_run(struct sess *s) {
    if (M4(int, 0x616350, s->timer, void *, va(0x63c4e0), void *, s, int, 1000, int, 5)) return 0;
    M0(void, 0x63c7c0, s);
    UI_VCALL(void(UI_THIS *)(void *, int, int, int), s, 0xe4, 0, 0, 0);
    UI_VCALL(void(UI_THIS *)(void *), s, 8);
    return *(int32_t *)(s->net + 0x760);
}

static void UI_THIS sess_refresh_if_active(struct sess *s) {
    if ((uint32_t)*i32(G_MODAL) == (uint32_t)(uintptr_t)s) M0(void, 0x63c7c0, s);
}

static void UI_CDECL sess_timer(struct sess *s) {
    if (s && (uint32_t)*i32(G_MODAL) == (uint32_t)(uintptr_t)s) M0(void, 0x63c7c0, s);
}

static void UI_THIS sess_slot_nothing(struct sess *s, int arg) {
    (void)s, (void)arg;
}

// Joins the session of the ListBox's chosen row: walks the list to it, and answers what the join does.
static int join_chosen(struct sess *s) {
    int32_t sel = *(int32_t *)(lb_part(s, 2) + 0xec);
    struct sess_list *l = &s->list;
    if (sel <= l->count - 1) {
        l->cur = l->head;
        if (sel < 0) {
            int32_t k = (int32_t)(0u - (uint32_t)sel);
            if (k <= l->count) {
                for (; k > 0; k--) l->cur = l->cur->prev;
                sel += l->count;
                l->index = sel;
            }
        } else {
            for (int32_t k = sel; k > 0; k--) l->cur = l->cur->next;
            l->index = sel;
        }
    }
    void *item = l->head ? l->cur->item : NULL;
    return M3(int, 0x62e540, s->net, void *, item, char *, text(TEXT_NAME), int, 0);
}

static int join_popup(void) {
    return ((int (*)(char *, char *, int, int, int))game_at(0x627200))(text(0x698c60), text(0x698c50), 0x3c, 0x44, 0);
}

static void UI_THIS sess_on_button(struct sess *s, int id) {
    if (id == -2) {
        s->result = 0;
        UI_VCALL(void(UI_THIS *)(void *), s, 0xe8);
    } else if (id == -1) {
        if (join_popup() == -1) return;
        s->result = join_chosen(s);
        if (s->result) UI_VCALL(void(UI_THIS *)(void *), s, 0xe8);
    } else if (id == 0) {
        if (!M0(int, 0x63c510, s)) UI_VCALL(void(UI_THIS *)(void *), s, 0xe8);
    }
}

static void warn(uint32_t label, uint32_t file) {
    ((void (*)(char *, char *, int))game_at(0x627160))(text(label), text(file), 0);
}

static int UI_THIS sess_create(struct sess *s) {
    typedef void (*says_fn)(int, char *, int, int);
    says_fn says = (says_fn)game_at(0x625ec0);
    says(0, text(0x698ba0), -1, -1);
    says(1, text(0x698bac), -1, -1);
    says(2, text(0x9beb18), -1, -1);
    typedef int (*popup_fn)(char *, char *, int, int, int);
    popup_fn popup = (popup_fn)game_at(0x627200);
    if (popup(text(0x698bc8), text(0x698bb4), 0x3c, 0x44, 0) == -1) return 1;
    for (;;) {
        if (!*text(TEXT_NAME)) {
            warn(0x698be8, 0x698bd0);
        } else if (!*text(TEXT_PLAYER)) {
            warn(0x698c08, 0x698bf0);
        } else {
            if (*text(TEXT_PASSWORD)) warn(0x698c28, 0x698c10);
            uint8_t *pop = ((uint8_t * (*)(void))(uintptr_t)*i32(POP_FACTORY))();
            if (!pop) return 4;
            ((int(UI_THIS *)(void *, char *, char *, int, int, int, int))game_at(0x601bf0))(
                pop, text(0x698c48), text(0x698c30), -1, 0, 0x50, 0);
            char digit = '2';
            for (int n = 2; n < s->max_players + 1; n++, digit++) {
                char item[2] = {digit, 0};
                M2(void, 0x612a70, pop + 0x21d0, char *, item, int, n);
            }
            int players = M2(int, 0x602600, pop, int, 0, int, 0);
            UI_VCALL(void(UI_THIS *)(void *, int), pop, 0, 1);
            if (players != -1) {
                void *session = M3(void *, 0x62eaa0, s->net, char *, text(TEXT_NAME), int, players, char *,
                                   text(TEXT_PASSWORD));
                if (!session) return 1;
                return M3(int, 0x62e540, s->net, void *, session, char *, text(TEXT_PLAYER), int, 0) == 0;
            }
        }
        if (popup(text(0x698bc8), text(0x698bb4), 0x3c, 0x44, 0) == -1) return 1;
    }
}

static int UI_THIS sess_join(struct sess *s) {
    if (join_popup() == -1) return 1;
    s->result = join_chosen(s);
    return s->result == 0;
}

// ---- The refresh ---------------------------------------------------------------------------------------------------

static void UI_THIS sess_refresh(struct sess *s) {
    struct sess_list *l = &s->list;
    list_clear(l);
    if (M2(int, 0x62e420, s->net, void *, l, int, 0)) return;
    // The ListBox's Dialog part keeps its items' ring at +0xbc.
    uint8_t *ring = lb_part(s, 2) + 0xbc;
    M0(void, 0x402970, ring);
    *(int32_t *)(ring + 0x14) = 0;
    ring = lb_part(s, 2) + 0xbc;
    M0(void, 0x402970, ring);
    *(int32_t *)(ring + 0x14) = 0;
    *(int32_t *)(ring + 0x18) = 0;
    if (l->count == 0) {
        M2(void, 0x60c920, s->listbox, char *, text(0x698c68), void *, NULL);
    } else {
        if (l->count - 1 >= -1) {
            l->cur = l->head;
            if (1 <= l->count) {
                l->cur = l->cur->prev;
                l->index = l->count - 1;
            }
        }
        for (int i = 0; i < l->count; i++) {
            void *data = l->head ? l->cur->item : NULL;
            if (l->head) {
                l->cur = l->cur->prev;
                if (--l->index == -1) l->index = l->count - 1;
            }
            char *name = NULL;
            if (l->cur) {
                uint8_t *item = l->head ? l->cur->item : NULL;
                name = *(char **)(item + 4);
            }
            M2(void, 0x60c920, s->listbox, char *, name, void *, data);
        }
    }
    // With no game window the box is attached to the dialog (a first show); with one, only its changes are drawn.
    if (!*i32(G_GAME_HWND)) {
        uint8_t *d = lb_part(s, 2);
        s->result = M4(int, 0x60a670, s->listbox + 0xa60, void *, s, int32_t, *(int32_t *)(d + 0x24), int32_t,
                       *(int32_t *)(d + 0x28), int, 0x80000);
    } else {
        s->result = M0(int, 0x60c9b0, s->listbox);
    }
    if (!s->result) {
        void *win = lb_part(s, 1);
        UI_VCALL(void(UI_THIS *)(void *, int), win, 4, 0);
    }
}

// ---- The draws -----------------------------------------------------------------------------------------------------

static void fill_rect(struct sess *s, struct rect4 *r, int32_t color) {
    M2(void, 0x5d5350, s, struct rect4 *, r, int32_t, color);
}

static void box_rect(struct sess *s, struct rect4 *r, int32_t hi, int32_t lo) {
    M3(void, 0x5e3203, buf_of(s), struct rect4 *, r, int32_t, hi, int32_t, lo);
}

static void write_in(struct sess *s, const char *str, struct rect4 *r) {
    M3(void, 0x5dcf40, buf_of(s), const char *, str, struct rect4 *, r, int, (int)strlen(str));
}

// The window's background and its frame's lines, each a pixel inside the last (which moves the rectangle itself).
static inline void draw_frame(struct sess *s) {
    fill_rect(s, &s->window, s->fill);
    for (int i = 0; i < s->lines; i++) {
        box_rect(s, &s->window, s->line_hi, s->line_lo);
        s->window.l++;
        s->window.t++;
        s->window.r--;
        s->window.b--;
    }
}

static void UI_THIS sess_draw(struct sess *s) {
    write_in(s, text(0x698c88), &s->title);
    write_in(s, text(0x698c9c), &s->header);
    M0(void, 0x63caa0, s);
    draw_frame(s);
}

static void UI_THIS sess_draw_frame(struct sess *s) {
    draw_frame(s);
}

static void UI_THIS sess_draw_list(struct sess *s) {
    struct rect4 r = s->rows;
    fill_rect(s, &r, s->rows_fill);
    r.b = s->row_height + r.t;
    for (int i = 0; i < s->max_players; i++) {
        if (s->row_lines > 0) {
            int j = 0;
            do {
                box_rect(s, &r, s->row_hi, s->row_lo);
                r.l++;
                r.r--;
                r.t++;
                r.b--;
                j++;
            } while (j < s->row_lines);
        }
        int32_t n = s->row_lines;
        r.l -= n;
        r.r += n;
        r.t = r.t - n + s->row_height;
        r.b = r.b + n + s->row_height;
    }
    // The ListBox's chosen row (+0x20) and its ring of items (head +0x34, current +0x38, count +0x3c, index +0x40).
    uint8_t *d = M0(uint8_t *, 0x609a50, lb_part(s, 2));
    if (!d) return;
    struct sess_node **head = (struct sess_node **)(d + 0x34), **cur = (struct sess_node **)(d + 0x38);
    int32_t *count = (int32_t *)(d + 0x3c), *index = (int32_t *)(d + 0x40);
    r = s->rows;
    r.t += (int32_t)((uint32_t)*(int32_t *)(d + 0x20) * (uint32_t)s->row_height);
    M3(void, 0x5de730, buf_of(s), struct rect4 *, &r, int32_t, s->rows_fill, int32_t, s->selected_color);
    int32_t n = s->row_lines;
    r.l = s->rows.l + n;
    r.t = s->rows.t + n;
    r.r = s->rows.r - n;
    r.b = s->row_height + s->rows.t - n;
    if (*count - 1 >= -1) {
        *cur = *head;
        if (1 <= *count) {
            *cur = (*cur)->prev;
            *index = *count - 1;
        }
    }
    M4(void, 0x5dacb0, buf_of(s), int32_t, s->ink[0], int32_t, s->ink[1], int32_t, s->ink[2], int32_t, s->ink[3]);
    for (int i = 0; i < *count; i++) {
        if (*head) {
            int32_t next = *index + 1;
            *cur = (*cur)->next;
            *index = next;
            if (next == *count) *index = 0;
        }
        if (*cur) {
            uint8_t *item = *head ? (*cur)->item : NULL;
            char *name = *(char **)(item + 4);
            if (name) write_in(s, name, &r);
        }
        r.t += s->row_height;
        r.b += s->row_height;
    }
}

// The ListBox's row picture: the logo at (x, y), centred in a row h high, on a window's Buffer.
static void UI_CDECL sess_draw_logo(uint8_t *win, uint8_t *row, int a3, int32_t x, int32_t y, int32_t h) {
    (void)a3;
    if (!row || !*(int32_t *)(row + 8)) return;
    uint8_t *buf = win ? win + 0x444 : NULL;
    int32_t top = (h - *i32(LOGO_H)) / 2 + y;
    M4(void, 0x5e4b9a, game_at(LOGO), void *, buf, int, *i32(LOGO_KEY) & 0xff, int32_t, x, int32_t, top);
}

// ---- The library's start -------------------------------------------------------------------------------------------

static int sess_metrics(void) {
    int(STD * metrics)(int) = (int(STD *)(int))(uintptr_t)*i32(IMP_METRICS);
    *i32(METRIC_X) = metrics(13);
    *i32(METRIC_Y) = metrics(14);
    return 0;
}

// The fixed-point sine (angle in turns of 2^32, sign from bit 31, quadrant from bit 30) times a magnitude, whose size
// picks how many bits of it are shifted out first.
static int32_t UI_CDECL sine_times(uint32_t angle, int32_t mag) {
    const int32_t *tab = i32(SINES);
    if (angle & 0x80000000u) mag = (int32_t)(0u - (uint32_t)mag);
    uint32_t falling = angle & 0x40000000u;
    uint32_t f = angle & 0x3fffffffu;
    uint32_t i = f >> 22;
    int shift = 16;
    if (mag >= 0xffffff) {
        mag >>= 16;
        shift = 0;
    } else if (mag >= 0xffff) {
        mag >>= 8;
        shift = 8;
    }
    int32_t lo = tab[i], hi = tab[i + 1];
    int32_t v = (int32_t)((uint32_t)(hi - lo) * (f & 0x3fffffu)) >> 22;
    v = falling ? v - lo + 0xffff : v + lo;
    return (int32_t)((uint32_t)v * (uint32_t)mag) >> shift;
}

static int32_t UI_CDECL cosine_times(uint32_t angle, int32_t mag) {
    return ((int32_t(UI_CDECL *)(uint32_t, int32_t))game_at(0x63b9b0))(angle + 0x3fffffffu, mag);
}

// 256 sines of a quarter turn in 1/65535, through the game's own sine.
static int32_t sines_build(void) {
    int32_t *tab = i32(SINES);
    for (int32_t i = 0; i < 256; i++) {
        volatile double a = (double)((long double)i * *(const double *)game_at(K_TURNS));
        long double v = ((long double (*)(double))game_at(0x6463e4))(a);
        tab[i] = (int32_t)(long long)(v * *(const double *)game_at(K_ONE_UNIT));
    }
    typedef int32_t(UI_CDECL * sine_fn)(uint32_t, int32_t);
    ((sine_fn)game_at(0x63b9b0))(0x40000000u, 100);
    return ((sine_fn)game_at(0x63b9b0))(0xe02d82d7u, 100);
}

// Loads the logo sprite from its picture, or makes a blank one; answers the sprite's answer.
static int logo_load(void) {
    uint8_t pcx[0x588];
    M0(void, 0x5d7210, pcx);
    int r;
    if (M4(int, 0x5d7de0, pcx, char *, text(0x698cac), int, 0, int, 10, int, 0xec))
        r = M3(int, 0x5eaf3f, game_at(LOGO), int, 0x10, int, 0x10, int, 9);
    else
        r = ((int(UI_THIS *)(void *, void *, int, int, int, int, int, int))game_at(0x5e39a0))(game_at(LOGO), pcx, 9, 1,
                                                                                          0x12, 0x10, 0x10, 0);
    M0(void, 0x5d7410, pcx);
    return r;
}

static int logo_close(void) {
    return M0(int, 0x5e3820, game_at(LOGO));
}

// ---- Two buttons' init slots ---------------------------------------------------------------------------------------

// A button's init that also takes the default pictures (18 words from 0x9bc118 to +0xab8).
static int32_t UI_THIS button_init_look(uint8_t *b) {
    M0(void, 0x6070c0, b);
    for (int k = 0; k < 18; k++) *(int32_t *)(b + 0xab8 + 4 * k) = i32(G_BUTTON_LOOK)[k];
    return i32(G_BUTTON_LOOK)[15];
}

static int32_t UI_THIS button_init_clear(uint8_t *b) {
    *(int32_t *)(b + 0xab8) = 0;
    return M0(int32_t, 0x6070c0, b);
}

// ---- The network voice receiver ------------------------------------------------------------------------------------

static void *UI_THIS voice_base_dtor(void *v) {
    return M0(void *, 0x4c8a50, v);
}

static void *UI_THIS voice_delete(uint8_t *v, int flags) {
    M0(void, 0x633720, v);
    uint32_t saved = *(uint32_t *)(v + 0x5c);
    *(void **)(v + 0x58) = va(VT_HEAP);
    *i32(G_HEAP_LIST) = (int32_t)saved;
    if ((flags & 1) && v) {
        if (!saved) ((void (*)(void *))game_at(0x644ef2))(v);
        *i32(G_HEAP_LIST) = 0;
    }
    return v;
}

static void *UI_THIS voice_base_delete(uint8_t *part, int flags) {
    return M1(void *, 0x6336d0, part - 0x58, int, flags);
}

// ---- Hooks ---------------------------------------------------------------------------------------------------------

static const struct hook jacksess_hooks[] = {
    UI_HOOK(0x625330, button_init_clear, 0xc7, 0x81, 0xb8, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK_CALL(0x62c030, button_init_look, 0x56, 0x8b, 0xf1, 0xe8, 0x88, 0xb0, 0xfd, 0xff),
    UI_HOOK(0x633010, sess_dtor, 0x6a, 0xff, 0x68, 0xa5, 0x37, 0x66, 0x00),
    UI_HOOK_CALL(0x633160, sess_delete, 0x56, 0x8b, 0xf1, 0xe8, 0xa8, 0xfe, 0xff, 0xff),
    UI_HOOK_CALL(0x6336d0, voice_delete, 0x56, 0x8b, 0xf1, 0xe8, 0x48, 0x00, 0x00, 0x00),
    UI_HOOK_CALL(0x633720, voice_base_dtor, 0xe9, 0x2b, 0x53, 0xe9, 0xff),
    UI_HOOK_CALL(0x633730, voice_base_delete, 0x83, 0xe9, 0x58, 0xe9, 0x98, 0xff, 0xff, 0xff),
    UI_HOOK(0x633740, sess_buf_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),
    UI_HOOK(0x63b910, sess_metrics, 0x56, 0x8b, 0x35, 0x34, 0x93, 0x66, 0x00),
    UI_HOOK(0x63b940, sines_build, 0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8),
    UI_HOOK(0x63b9b0, sine_times, 0x8b, 0x4c, 0x24, 0x04, 0x8b, 0x54, 0x24, 0x08),
    UI_HOOK(0x63bac0, cosine_times, 0x8b, 0x4c, 0x24, 0x04, 0x8b, 0x44, 0x24, 0x08),
    UI_HOOK(0x63bb20, sess_ctor, 0x6a, 0xff, 0x68, 0x8e, 0x39, 0x66, 0x00),
    UI_HOOK(0x63bd10, sess_close, 0x51, 0x53, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x63beb0, sess_scale_x, 0x8b, 0x89, 0x98, 0x37, 0x00, 0x00),
    UI_HOOK(0x63bee0, sess_scale_y, 0x8b, 0x89, 0x9c, 0x37, 0x00, 0x00),
    UI_HOOK(0x63bf10, sess_init, 0x83, 0xec, 0x14, 0x53, 0x55),
    UI_HOOK(0x63c340, sess_run, 0x56, 0x8b, 0xf1, 0x6a, 0x05),
    UI_HOOK(0x63c390, sess_refresh_if_active, 0x39, 0x0d, 0xe0, 0x7a, 0x9b, 0x00),
    UI_HOOK(0x63c3a0, sess_on_button, 0x8b, 0x44, 0x24, 0x04, 0x56),
    UI_HOOK(0x63c4e0, sess_timer, 0x8b, 0x4c, 0x24, 0x04, 0x85, 0xc9),
    UI_HOOK(0x63c500, sess_slot_nothing, 0xc2, 0x04, 0x00, 0x90, 0x90),  // ret 4 (and two bytes of padding)
    UI_HOOK(0x63c510, sess_create, 0x83, 0xec, 0x0c, 0x53, 0x55),
    UI_HOOK(0x63c6d0, sess_join, 0x56, 0x6a, 0x00, 0x6a, 0x44),
    UI_HOOK(0x63c7c0, sess_refresh, 0x53, 0x55, 0x8b, 0xe9, 0x56),
    UI_HOOK(0x63c9d0, sess_draw, 0x53, 0xb8, 0x88, 0x8c, 0x69, 0x00),
    UI_HOOK(0x63caa0, sess_draw_list, 0x83, 0xec, 0x14, 0x53, 0x55),
    UI_HOOK(0x63cd50, sess_draw_frame, 0x53, 0x56, 0x57, 0x8b, 0xf9),
    UI_HOOK(0x63cdc0, sess_draw_logo, 0x8b, 0x44, 0x24, 0x08, 0x85, 0xc0),
    UI_HOOK(0x63ce20, logo_load, 0x6a, 0xff, 0x68, 0xa3, 0x39, 0x66, 0x00),
    UI_HOOK(0x63cef0, logo_close, 0xb9, 0xe8, 0xea, 0x9b, 0x00),
};

struct hook_module jacksess_module = {"jacksess", jacksess_hooks, UI_HOOK_COUNT(jacksess_hooks), NULL, NULL, -1};
