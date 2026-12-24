// The main screen's message list, the game's MessageWin: the list of lines (what the game says to the player as the turn goes) at the
// foot of the map. It is one global object (0x7f67f8) built by a static initializer and torn down by an atexit handler. It is a
// Sprite (not used by the list), a rectangle, a Font, a ListBox (whose Dialog keeps the lines) and a StringBox (not used either).
// The main screen's code reaches it by absolute address: the interface asks it to add a message or a line for a base or a square,
// empties it as a turn starts, and the handler for a chosen line (a click) sends the map to what the line is about.
//
// A line's id says what it is about (messagewin.h). The ListBox is given three functions for its lines: one that draws the picture, one
// that sets the text colour, and one that paints the background and frame of the box. They are stored in the ListBox (0x30, 0x34
// and 0x38 in) and so are hook targets of their own. At most 100 lines are kept: a message that makes 101 drops the oldest.
//
// A global counter (0x9393d0) counts the lines added since the list was last emptied; the line count the list keeps itself is
// another number (what the Dialog holds). Both are state.
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): all its functions are here and
// CHIRON_SKIP=messagewin gives them all back. The object keeps the original's layout, the toolkit is called directly, and what it draws,
// in what order, and what it writes are the original's. Every hooked function that a scene can reach was switched on after a
// planted wrong value in it changed a snap (messagewin.scene, messagewin_select.scene; show_queue, 0x51e530, which control_turn's
// hotseat hand-over calls: its answer planted as one more, turnflow_hotseat.scene's faction-2 and faction-1 frames; leaving out
// its emptying of the list first changed nothing there, since the list is empty at the hand-over). Written but NOT hooked: the two
// empty slots (a lone ret 0x14 and ret 4, which nothing a scene does calls) and the destructor (run as the game exits,
// after a scene's last snap): no plant in them can change a snap, so they stay with the original.
//
// Differences from the original that can't be seen: the exception frames are not reproduced; init gives the Font its face the same
// way on every screen width (the original tests for 800 and reads the same word in both cases). The three places where the original
// takes a line out of the list by inlined code are one function here.
// Differences from OpenSMACX/Thinker: they have none of these functions' bodies; the names here are our own.
#include "messagewin.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/dialog.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/scroll.h"
#include "../engine/sprite.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- Pure parts -------------------------------------------------------------------------------------------

int32_t messagewin_base_id(int base) { return (int32_t)((uint32_t)base | MW_ID_BASE); }
int32_t messagewin_tile_id(int x, int y, int width) { return (int32_t)((uint32_t)(width * y + x) | (uint32_t)MW_ID_TILE); }

int messagewin_decode(int32_t id, int width, int *a, int *b) {
    if ((uint32_t)id & MW_ID_BASE) {
        *a = (int32_t)((uint32_t)id & 0xbfffffffu);
        *b = 0;
        return MW_TARGET_BASE;
    }
    if ((uint32_t)id & MW_ID_NOTHING) {
        *a = *b = 0;
        return MW_TARGET_NONE;
    }
    int32_t t = (int32_t)((uint32_t)id & 0x7fffffffu);
    *b = t / width;
    *a = t % width;
    return MW_TARGET_TILE;
}

int messagewin_icon_y(int top, int line_h, int sprite_h) { return top + (line_h - sprite_h) / 2; }
int messagewin_wants_go(int choice) { return choice & 1; }
int messagewin_wants_delete(int choice) { return (choice & 2) != 0; }
int messagewin_second_color(int32_t id) { return ((uint32_t)id & MW_ID_ORDINARY) && ((uint32_t)id & 0xefffffffu); }

// ---- The object -------------------------------------------------------------------------------------------

enum {
    MESSAGEWIN_BASE = 0x7f67f8,
    PICTURE = 0x7f67c8,      // the Sprite drawn at the left of a line
    COUNT = 0x9393d0,        // how many lines were added since the list was emptied
    NET_ADDED = 0x93e964,    // counted up for each base's line in a network game
    GROUP = 0x7cd098,        // the ButtonGroup of the main screen's panels; ids 0x3e8 and 0x3e9 are the message list's tabs
    CITY_WINDOW = 0x6a7628,
    CONSOLE = 0x9156b0,
    BUSY = 0x7f9f54,         // non-zero while a chosen line's menu is being handled
    BASES = 0x97d040,        // the bases' array, 0x134 bytes each
    PBEM_QUEUE = 0x93a7b0,   // per faction, 0x30 bytes: a list the lines for a play-by-email player wait in
    TEXT_COLORS = 0x68a5a4,  // the text colours of the list's lines (words 0 and 3 are used)
    FRAME = 0x78d7f8,        // the frame the box is drawn with
    FACE = 0x691b2c,         // the face name of the list's Font (a pointer)
    RECT_SRC = 0x7af53c,     // the list's rectangle (four words)
    GLOBAL_LIST = 0x7f685c,  // the global object's ListBox
};
enum { TAB_LIST = 0x3e8, TAB_EMPTY = 0x3e9, MAX_LINES = 100, LABEL_GO = 1100, BASE_SIZE = 0x134 };
enum { VT_DIALOG_ATTACH = 0x4 };

struct game_messagewin {
    struct game_sprite sprite;  // 0x0
    struct ui_rect rect;        // 0x2c: the area of the list, from four words of the main screen's layout
    struct font font;           // 0x3c
    struct game_listbox lb;     // 0x64: the ListBox's own part; its lines are in its Dialog
    uint8_t lb_rest[0xb54 - sizeof(struct game_listbox)];
    uint8_t sbox[0x2ba0];       // 0xbb8: a StringBox
};
GAME_AT(struct game_messagewin, rect, 0x2c);
GAME_AT(struct game_messagewin, font, 0x3c);
GAME_AT(struct game_messagewin, lb, 0x64);
GAME_AT(struct game_messagewin, sbox, 0xbb8);
_Static_assert(sizeof(struct game_messagewin) == 0x3758, "layout of the game's MessageWin");

static int32_t *word(uint32_t addr) { return game_at(addr); }
static const struct base *base_at(int i) { return game_at(BASES + BASE_SIZE * i); }

// The ListBox's Dialog (a virtual base, found through its table) and the list of lines it keeps.
static struct game_dlg *lb_dlg(struct game_listbox *lb) { return (struct game_dlg *)((uint8_t *)lb + lb->vbptr[2]); }
static struct game_strlist *lb_list(struct game_listbox *lb) { return (struct game_strlist *)((uint8_t *)lb_dlg(lb) + 0xbc); }
static struct game_list_item *cur_item(struct game_strlist *l) { return l->cur->item; }
static int cur_rows(struct game_strlist *l) { return l->head ? cur_item(l)->rows : 0; }

// The scalar deleting destructor of the virtual base of an object that has them: the original deletes a list item and a node by it.
static void delete_item(void *o) {
    if (!o) return;
    int32_t *vb = *(int32_t **)o;
    void *base = (uint8_t *)o + vb[1];
    ((void(UI_THIS *)(void *, int))(*(void ***)base)[0])(base, 1);
}

// Takes the node the list's cursor is at out of the ring, and gives the item (through the list's own slot 1, then its deleting
// destructor) and the node back. The cursor moves on to the next node; the list's count and position follow.
static void list_erase_current(struct game_strlist *l) {
    struct game_strnode *n = l->cur;
    n->next->prev = n->prev;
    n->prev->next = n->next;
    if (n == l->head) l->head = n->next;
    l->cur = n->next;
    void *item = n->item;
    ((void(UI_THIS *)(void *, void *))l->vtable[1])(l, item);
    delete_item(item);
    n->item = NULL;
    delete_item(n);
    if (--l->count == 0) l->head = NULL;
    if (l->idx > l->count - 1) l->idx = l->count - 1;
}

// A line was added: the box selects nothing, redraws what changed, and the list's tab is the one chosen.
static void list_changed(struct game_listbox *lb) {
    listbox_set_selected_pos(lb, -1, 1);
    game_listbox_update_changes(lb);
    button_group_set(game_at(GROUP), TAB_LIST, 1);
}

// ---- Adding lines ------------------------------------------------------------------------------------------

// Two slots of the class that do nothing (ret 0x14 with five arguments, and ret 4 with one).
static __attribute__((unused)) void UI_THIS messagewin_unk1(struct game_messagewin *mw, int a, int b, int c, int d, int e) {
    (void)mw, (void)a, (void)b, (void)c, (void)d, (void)e;
}
static __attribute__((unused)) void UI_THIS messagewin_unk4(struct game_messagewin *mw, int a) { (void)mw, (void)a; }

// A line for a base: its id is the base's number with bit 30. In a game of players taking turns by mail, a line for another
// faction's base is put in that faction's own queue instead. (`unused`: the original takes three arguments and uses two.)
static void UI_THIS messagewin_add_base(struct game_messagewin *mw, int base, const char *text, int unused) {
    (void)unused;
    if (*game_pbem) {
        const struct base *b = base_at(base);
        if (b->faction != *game_current_faction) {
            uint8_t *queue = game_at(PBEM_QUEUE + 0x30 * b->faction);
            *(const char **)(queue + 0x1c) = text;
            *(int32_t *)(queue + 0x20) = 0;
            *(int32_t *)(queue + 0x24) = 0;
            strlist_add((struct game_strlist *)queue, messagewin_base_id(base));
            return;
        }
    }
    if (*game_net_multiplayer) ++*word(NET_ADDED);
    ++*word(COUNT);
    game_listbox_item(&mw->lb, text, messagewin_base_id(base));
    list_changed(&mw->lb);
}

// A line for the base being looked at (the id has bit 29: a line that leads nowhere).
static void UI_THIS messagewin_add_current_base(struct game_messagewin *mw, int a, const char *text, int unused) {
    (void)a, (void)unused;
    ++*word(COUNT);
    game_listbox_item(&mw->lb, text, (int32_t)((uint32_t)*game_current_base_id | MW_ID_NOTHING));
    list_changed(&mw->lb);
}

// A line for a map square.
static void UI_THIS messagewin_add_tile(struct game_messagewin *mw, int x, int y, const char *text, int unused) {
    (void)unused;
    ++*word(COUNT);
    game_listbox_item(&mw->lb, text, messagewin_tile_id(x, y, *game_map_width));
    list_changed(&mw->lb);
}

// A message. The last line is looked at: a message with no id of its own (flags 0) that says what the last line said is dropped.
// Otherwise it becomes a line (with bit 28), and when there are more than 100 the oldest are taken out (the rows each took are
// given back from the list's total).
static void UI_THIS messagewin_add_message(struct game_messagewin *mw, const char *text, int flags) {
    struct game_listbox *lb = &mw->lb;
    struct game_strlist *l = lb_list(lb);
    int n = *word(COUNT);
    if (n != 0) {
        strlist_seek_pos(l, n - 1);
        if (l->head && l->cur->item && cur_item(l)->text && flags == 0 && !strcmp(text, cur_item(l)->text)) return;
    }
    ++*word(COUNT);
    game_listbox_item(lb, text, (int32_t)((uint32_t)flags | MW_ID_ORDINARY));
    listbox_set_selected_pos(lb, -1, 1);
    while (*word(COUNT) > MAX_LINES) {
        --*word(COUNT);
        int id = dialog_pos_to_id(lb_dlg(lb), 0);
        strlist_seek_id(l, id);
        lb->f20 -= cur_rows(l);
        if (l->head) list_erase_current(l);
    }
    game_listbox_update_changes(lb);
}

// Empties the list: every line goes, and the box has nothing selected.
static void UI_THIS messagewin_clear(struct game_messagewin *mw) {
    *word(COUNT) = 0;
    struct game_strlist *l = lb_list(&mw->lb);
    if (l->head) {
        int i = 0;
        if (l->count > 0) {
            do {
                struct game_strnode *node = l->head;
                l->cur = node->next;
                void *item = node->item;
                ((void(UI_THIS *)(void *, void *))l->vtable[1])(l, item);
                delete_item(item);
                l->head->item = NULL;
                delete_item(l->head);
                l->head = l->cur;
                i++;
            } while (i < l->count);
        }
        l->head = NULL;
        l->idx = 0;
        l->count = 0;
    }
    lb_dlg(&mw->lb)->sel = 0;
    mw->lb.top = 0;
    mw->lb.f20 = 0;
    button_group_set(game_at(GROUP), TAB_EMPTY, 1);
}

// ---- The ListBox's three functions -------------------------------------------------------------------------

// The picture at the left of a line: the sprite, centred in the line's height, in its own key colour.
static int UI_CDECL messagewin_listbox_draw(struct game_win *win, int id, int pos, int x, int y, int h) {
    (void)id, (void)pos;
    struct game_buffer *buf = win ? (struct game_buffer *)((uint8_t *)win + 0x444) : NULL;
    struct game_sprite *pic = game_at(PICTURE);
    return sprite_draw_2(pic, buf, pic->key, x + 4, messagewin_icon_y(y, h, pic->full_h), 1, 1);
}

// The box's background: fill and frame.
static int UI_CDECL messagewin_listbox_fill(struct game_win *win) {
    struct game_buffer *buf = (struct game_buffer *)((uint8_t *)win + 0x444);
    int32_t r[4] = {buf->full[0], buf->full[1], buf->full[2], buf->full[3]};
    graphic_win_fill(win, 9);
    buffer_box_sprite(buf, r, game_at(FRAME));
    return 1;
}

// The text colours of a line: the list's, then, for an ordinary message that holds something more, the second.
static int UI_CDECL messagewin_listbox_write(struct game_win *win, int id) {
    struct game_buffer *buf = (struct game_buffer *)((uint8_t *)win + 0x444);
    buffer_set_text_color(buf, word(TEXT_COLORS)[0], word(TEXT_COLORS)[3], 1, 1);
    if (messagewin_second_color(id)) buffer_set_text_color(buf, word(TEXT_COLORS)[0], -1, 1, 1);
    return 0;
}

// ---- A line chosen -----------------------------------------------------------------------------------------

// Sends the map to the line's subject and, unless the console is moving a unit, puts the cursor there.
static void look_at(int x, int y) {
    game_map_win_set_center(game_at(CONSOLE), x, y, 1);
    if (*game_console_veh_mode == 0) game_console_set_cursor(game_at(CONSOLE), x, y);
}

// A line was chosen (clicked): a menu asks what to do with it (go to what it is about, delete it, or both) at the mouse's place.
static void UI_THIS messagewin_on_selected(struct game_messagewin *mw, int id, int unused) {
    (void)unused;
    uint8_t storage[sizeof(struct game_pulldown)] __attribute__((aligned(4)));
    struct game_pulldown *pd = (struct game_pulldown *)storage;
    pulldown_ctor(pd);
    if (*word(BUSY)) {
        pulldown_dtor(pd);
        return;
    }
    int32_t *console = game_at(CONSOLE);
    struct game_win *win = (struct game_win *)((uint8_t *)console + (*(int32_t **)console)[1]);
    int32_t x, y;
    win_get_mouse_pos(win, &x, &y);
    win_client_to_screen_2(win, &x, &y);
    pulldown_init((struct game_win *)pd, 0);
    game_pulldown_add_item(pd, 1, game_label(LABEL_GO));
    game_pulldown_add_item(pd, 2, game_label(LABEL_GO + 1));
    game_pulldown_add_item(pd, 3, game_label(LABEL_GO + 2));
    game_pulldown_show(pd, x, y, NULL);
    int sel = pulldown_get_selected(pd);
    int choice = sel < 0x40 ? (&pd->items[0])[sel].id : -1;

    if (messagewin_wants_go(choice)) {
        *word(BUSY) = 1;
        int a, b;
        switch (messagewin_decode(id, *game_map_width, &a, &b)) {
        case MW_TARGET_BASE:
            if (a >= 0 && base_at(a)->faction == *game_current_faction) {
                look_at(base_at(a)->x, base_at(a)->y);
                game_base_win_zoom(game_at(CITY_WINDOW), a, 0);
            }
            break;
        case MW_TARGET_NONE:
            break;
        default:
            if (b >= 0 && b < *game_map_height && a >= 0 && a < *game_map_width) {
                int f = *game_current_faction;
                const struct map_tile *t = &(*game_map)[*game_map_half_width * b + (a >> 1)];
                if ((game_factions[f].flags & 0x200) || (t->visibility & (1 << f))) look_at(a, b);
            }
            break;
        }
    }
    if (messagewin_wants_delete(choice)) {
        --*word(COUNT);
        struct game_listbox *lb = &mw->lb;
        struct game_strlist *l = lb_list(lb);
        strlist_seek_pos(l, lb_dlg(lb)->sel);
        lb->f20 -= cur_rows(l);
        if (l->head) list_erase_current(l);
        struct game_listbox *global = game_at(GLOBAL_LIST);
        listbox_set_selected_pos(global, -1, 1);
        game_listbox_update_changes(global);
        if (lb_dlg(global)->count == 0) button_group_set(game_at(GROUP), TAB_EMPTY, 1);
    }
    listbox_set_selected_pos(&mw->lb, -1, 1);
    *word(BUSY) = 0;
    pulldown_dtor(pd);
}

// ---- The play-by-email queue ---------------------------------------------------------------------------------

// show_queue (0x51e530; control_turn's hand-over calls it): the lines that waited for faction `f` in its play-by-email queue
// (0x93a7b0, a string list each) shown in the list, which is emptied first: each line's text and id (with bit 0x40000000) added
// to the box, nothing selected after each, and the box redrawn once if there were any. The queue is then emptied (its items and
// nodes deleted as the list's own clear does), the word after the list and the faction's two words (0x93a98c, 0x93a96c, the
// tamper check's) cleared. Answers how many lines there were. In a hotseat game the queue is always empty.
static int UI_CDECL messagewin_show_queue(int f) {
    messagewin_clear(game_at(MESSAGEWIN_BASE));
    struct game_strlist *q = (struct game_strlist *)((uint8_t *)game_at(PBEM_QUEUE) + 0x30 * f);
    struct game_listbox *global = game_at(GLOBAL_LIST);
    for (int i = 0; i < q->count; i++) {
        strlist_seek_pos(q, i);
        ++*word(COUNT);
        int32_t id = q->head ? q->cur->id : 0;
        const char *text = q->head ? cur_item(q)->text : NULL;
        game_listbox_item(global, text, (int32_t)((uint32_t)id | 0x40000000u));
        listbox_set_selected_pos(global, -1, 1);
    }
    int n = q->count;
    if (n) game_listbox_update_changes(global);
    if (q->head) {
        for (int i = 0; i < q->count; i++) {
            struct game_strnode *node = q->head;
            q->cur = node->next;
            void *item = node->item;
            ((void(UI_THIS *)(void *, void *))q->vtable[1])(q, item);
            delete_item(item);
            q->head->item = NULL;
            delete_item(q->head);
            q->head = q->cur;
        }
        q->head = NULL;
        q->idx = 0;
        q->count = 0;
    }
    q->idx = 0;
    *(int32_t *)((uint8_t *)q + 0x18) = 0;
    word(0x93a98c)[f] = 0;
    word(0x93a96c)[f] = 0;
    return n;
}

// ---- Life cycle --------------------------------------------------------------------------------------------

// Set up: the Font, the area, and the ListBox and its Dialog (the colours, the sizes of a line, the three functions), then the
// Dialog is put on the main screen. Answers 0.
static int UI_THIS messagewin_init(struct game_messagewin *mw) {
    struct game_buffer sheet;
    buffer_ctor(&sheet);
    font_init(&mw->font, *(const char **)game_at(FACE), 0xc, 0);
    buffer_close(&sheet);
    memcpy(&mw->rect, game_at(RECT_SRC), sizeof mw->rect);

    struct game_listbox *lb = &mw->lb;
    listbox_close((uint8_t *)lb);
    dialog_init_6((struct game_dialog *)lb_dlg(lb), (const int32_t *)&mw->rect, NULL);
    struct game_dialog *d = (struct game_dialog *)lb_dlg(lb);
    d->v38 = 3;
    d->v3c = 3;
    d->v6c = 0;
    dialog_set_font(d, &mw->font, (int)(intptr_t)&mw->font, (int)(intptr_t)&mw->font);
    lb->f2c = 0;
    lb->f10 = 0;
    lb->f14 = -1;
    dialog_set_text_color(d, 0, -1, 1, 1);
    dialog_set_text_color2(d, 0xff, -1, 1, 1);
    dialog_set_text_color3(d, 0xff, -1, 1, 1);
    d = (struct game_dialog *)lb_dlg(lb);
    d->v4c = 1;
    int h = mw->rect.bottom - mw->rect.top;
    d->v48 = h / 5;
    d->v34 = h / 4;
    lb->f30 = (int32_t)game_va(0x471870);
    lb->f38 = (void *)(uintptr_t)game_va(0x471f70);
    lb->f34 = (int32_t)game_va(0x471fd0);
    d = (struct game_dialog *)lb_dlg(lb);
    d->vb4 = 0;
    UI_VCALL(void(UI_THIS *)(void *, void *, int, int, int), d, VT_DIALOG_ATTACH, game_main_interface, mw->rect.left, mw->rect.top,
             0x1000000);
    *word(COUNT) = 0;
    buffer_dtor(&sheet);
    return 0;
}

static void *UI_THIS messagewin_ctor(struct game_messagewin *mw) {
    sprite_ctor(&mw->sprite);
    font_ctor(&mw->font);
    listbox_ctor((uint8_t *)&mw->lb, 1);
    stringbox_ctor(mw->sbox);
    return mw;
}

static __attribute__((unused)) void UI_THIS messagewin_dtor(struct game_messagewin *mw) {
    stringbox_dtor(mw->sbox);
    uint8_t *lb = (uint8_t *)&mw->lb;
    listbox_dtor(lb + 0x48);
    dialog_dtor((struct game_dialog *)(lb + 0xa60));
    graphic_win_dtor((struct game_win *)(lb + 0x48));
    font_dtor(&mw->font);
    sprite_close(&mw->sprite);
}

// ---- The hooks ---------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec          // push ebp; mov ebp, esp
#define SEH_PROLOGUE PROLOGUE, 0x6a, 0xff  // push -1 (the exception frame's)

static const struct hook messagewin_hooks[] = {
    // The two empty slots are a lone `ret`, hooked by their bytes (nothing the scenes reach calls them).
    // NOT HOOKED (see the header): UI_HOOK(0x4713a0, messagewin_unk1, 0xc2, 0x14, 0x00, 0x90, 0x90),
    UI_HOOK(0x4713b0, messagewin_add_base, PROLOGUE, 0xa1, 0x5c, 0xa9, 0x93, 0x00),  // ...; mov eax, [0x93a95c]
    UI_HOOK(0x471470, messagewin_add_current_base, PROLOGUE, 0xa1, 0x70, 0x93, 0x68, 0x00),  // ...; mov eax, [0x689370]
    UI_HOOK(0x4714d0, messagewin_add_tile, PROLOGUE, 0xa1, 0x70, 0x98, 0x94, 0x00),  // ...; mov eax, [0x949870]
    UI_HOOK(0x471530, messagewin_add_message, PROLOGUE, 0x51, 0x53),
    UI_HOOK(0x4717a0, messagewin_clear, PROLOGUE, 0x51, 0x53),
    UI_HOOK(0x51e530, messagewin_show_queue, PROLOGUE, 0x51, 0x53, 0x56, 0x57),
    UI_HOOK(0x471870, messagewin_listbox_draw, PROLOGUE, 0x8b, 0x45, 0x08),
    UI_HOOK(0x4718c0, messagewin_on_selected, SEH_PROLOGUE),
    // NOT HOOKED (see the header): UI_HOOK(0x471d40, messagewin_unk4, 0xc2, 0x04, 0x00, 0x90, 0x90),
    UI_HOOK(0x471d50, messagewin_init, SEH_PROLOGUE),
    UI_HOOK(0x471f70, messagewin_listbox_fill, PROLOGUE, 0x83, 0xec, 0x10),
    UI_HOOK(0x471fd0, messagewin_listbox_write, PROLOGUE, 0x8b, 0x45, 0x08),
    // NOT HOOKED (see the header): UI_HOOK(0x472020, messagewin_dtor, SEH_PROLOGUE),
    UI_HOOK(0x472190, messagewin_ctor, SEH_PROLOGUE),
};

struct hook_module messagewin_module = {"messagewin", messagewin_hooks, UI_HOOK_COUNT(messagewin_hooks), NULL, NULL, -1};
