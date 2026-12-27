// The Datalinks, the game's Datalink window (F1 help): a GraphicWin that shows one page of help for any kind of game object
// (units and their parts, abilities, facilities, secret projects, techs, social choices, effects, factions, terraforming, and the
// concepts the help files hold), a list of the entries of a category, and a bar of category buttons. It is one global object
// (0x703ea0); outside the class it is reached through `exec` (many help callers), set_index and the forwarded button events of
// the report windows.
//
// Rebuilt from the original (see "Rebuilding a screen" in CLAUDE.md), the part of the class that is listed in the hook table at
// the end. Each hooked function was switched on after a planted wrong value in it changed a snap of tests/scenes/datalink_*.scene.
//
// The constructor (0x428fc0, a static initializer) and init (0x429300, from system_init and the interface rebuild: the layout for
// the screen's width, the fonts, the Model's camera, the window and its frames, the list, the eighteen buttons and the three
// StringBoxes) are rebuilt too; they run after hooks_apply, and tests/scenes/datalink_init.scene and datalink_800.scene check them
// (the window as it opens, and init's rectangles as state).
// Not rebuilt (they stay with the original, and what is hooked calls them by address):
//  - the destructors, which run at exit only;
//  - the empty handlers (on_left_click, on_mouse_move, on_group_clicked, the SubInterface's stubs and the bare `ret` entries):
//    a function that does nothing can have no plant that changes a snap.
// Every page is rebuilt: the concepts, the advanced concepts, the effects, the abilities, the facilities, the projects, the
// social models, the factions, the terraforming, the units, chassis, reactors, weapons and armour, and the Tech page (which
// the original's draw_entry draws inline; its own copy at 0x430b30 is called by nothing). Only the original's draw_entry calls
// the page functions, so their hooks matter only to a caller outside this file; draw_entry calls ours directly. The part and
// unit previews are drawn once when the page is drawn (the window's Model, or the game's unit renderer for a unit): nothing
// turns them afterwards, so the scenes need no mask.
//
// make_id, parse_text_id, close, hide, remember, back and the debug viewer (0x42beb0), which no scene reaches, are hooked
// and checked by uirec.c's sweep against recorders (back and hide call their callees by the game's addresses for it).
// Differences from the original that can't be seen: the exception frames are not reproduced; the concept pages do not build (and take apart again) the large scratch object the original makes and never uses; the identification numbers are
// written with snprintf, not _itoa; the project list's "The " is cut with a local copy, not by the original's two strcpy calls; the reader is closed by one call sequence in every page (the original's pages close its two string lists
// inline or by the virtual call, in slightly different orders, with the same effect); the stack list of the part and unit pages
// is emptied by strlist_remove_all where some of the original's pages inline that loop.
// Differences from OpenSMACX/Thinker: they have none of these bodies; the field names are our own.
#include "datalink.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/base.h"
#include "../engine/buffer.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/dialog.h"
#include "../engine/dlgwidget.h"
#include "../engine/flic.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/model.h"
#include "../engine/scroll.h"
#include "../engine/sprite.h"
#include "../engine/strlist.h"
#include "../engine/tech.h"
#include "../engine/text.h"
#include "../engine/texture.h"
#include "../engine/vecmath.h"
#include "../engine/veh.h"
#include "../engine/win.h"
#include "listui.h"

// ---- Pure parts ------------------------------------------------------------------------------------------

int datalink_make_id(int category, int entry) { return category * 10000 + entry; }

void datalink_split_id(int id, int *category, int *entry) {
    *category = id / 10000;
    *entry = id - *category * 10000;
}

int datalink_history_push(int32_t *history, int count, int id) {
    if (count != 0 && history[count - 1] == id) return count;
    if (count == DATALINK_HISTORY) {
        for (int i = 0; i < DATALINK_HISTORY - 1; i++) history[i] = history[i + 1];
        count--;
    }
    history[count] = id;
    return count + 1;
}

int datalink_social_shade(int entry) { return 255 - entry / 5; }

void datalink_item_text(char *out, const char *name, const char *separator, int number, int debug) {
    out[0] = 0;
    strcat(out, name);
    if (debug) {
        char digits[32];
        strcat(out, separator);
        snprintf(digits, sizeof digits, "%d", number);
        strcat(out, digits);
    }
}

void datalink_title_inner(const int32_t *rect, int32_t *out) {
    int32_t l = rect[0] + 3, t = rect[1] + 3, r = rect[2] - 3, b = rect[3] - 3;
    out[0] = l, out[1] = t, out[2] = r, out[3] = b;
}

int datalink_social_group(int entry) { return entry / 5; }

int datalink_social_item(int entry) { return entry % 5 - 1; }

int datalink_social_name_off(int group, int item) { return 0xd4 * group + (item >= 0 ? 0x14 + 4 * item : 0); }

int datalink_social_tech_off(int group, int item) { return 0xd4 * group + 4 + 4 * item; }

int datalink_social_effects_off(int group, int item) { return 0xd4 * group + 0x24 + 44 * item; }

int datalink_social_effects_y(int top, int bottom, int line_h, int count) {
    return top + (bottom - top - line_h * count) / 2;
}

int datalink_font_line_height(int32_t first, int32_t ascent, int32_t height) {
    return first >= 0 ? height + first : ascent;
}

int datalink_terraform_shift(int kind) { return kind >= 16 && kind <= 18 ? 0 : 0x67; }

// ---- The object ------------------------------------------------------------------------------------------

enum { NBUTTONS = 18, NFONTS = 11 };

// The parts of the object this file touches (the rest is padding; the object's end is not measured, since nothing here makes or
// frees one).
struct game_datalink {
    struct game_win win;     // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;  // 0x444
    GAME_PAD(0x9cc, 0xa14);
    void **sub_vtable;                  // 0xa14: the SubInterface
    int32_t sub_f18;
    int32_t saved_a, saved_b, saved_c;  // 0xa1c: three words of the game's that exec keeps while the window is up
    GAME_PAD(0xa28, 0x29dc);
    int32_t category;                   // 0x29dc: which kind of entry the list holds (the enum below)
    int32_t entry;                      // 0x29e0: the entry shown
    int32_t history[DATALINK_HISTORY];  // 0x29e4
    int32_t history_count;              // 0x2a34
    int32_t list_updating;              // 0x2a38: set while the list fills, so that its selection does not redraw the page
    struct game_flat_button button[NBUTTONS];  // 0x2a3c
    struct game_button_group group;            // 0xf594: the category buttons, one chosen
    uint8_t list[0xb54];                       // 0xf628: a ListBox (see scroll.c)
    struct font font[NFONTS];                  // 0x1017c
    GAME_PAD(0x10334, 0x10394);
    struct ui_rect stringbox_rect;  // 0x10394
    GAME_PAD(0x103a4, 0x103d4);
    struct ui_rect title_rect;      // 0x103d4: where a category's title is drawn
};
GAME_AT(struct game_datalink, buf, 0x444);
GAME_AT(struct game_datalink, sub_vtable, 0xa14);
GAME_AT(struct game_datalink, saved_a, 0xa1c);
GAME_AT(struct game_datalink, category, 0x29dc);
GAME_AT(struct game_datalink, entry, 0x29e0);
GAME_AT(struct game_datalink, history, 0x29e4);
GAME_AT(struct game_datalink, history_count, 0x2a34);
GAME_AT(struct game_datalink, list_updating, 0x2a38);
GAME_AT(struct game_datalink, button, 0x2a3c);
GAME_AT(struct game_datalink, group, 0xf594);
GAME_AT(struct game_datalink, list, 0xf628);
GAME_AT(struct game_datalink, font, 0x1017c);
GAME_AT(struct game_datalink, stringbox_rect, 0x10394);
GAME_AT(struct game_datalink, title_rect, 0x103d4);

// The categories, as set_cat's table orders them.
enum {
    CAT_CONCEPT, CAT_ADV_CONCEPT, CAT_ALL, CAT_UNIT, CAT_CHASSIS, CAT_REACTOR, CAT_WEAPON, CAT_DEFENSE, CAT_ABILITY,
    CAT_TERRAFORM, CAT_FACILITY, CAT_PROJECT, CAT_SOCIAL, CAT_EFFECT, CAT_TECH, CAT_FACTION,
};

// Places in the object the original uses by offset.
enum { DL_STRINGBOX = 0x187f4, DL_STRINGBOX_BUF = 0x18c38, DL_VIEWER_A = 0x10514, DL_VIEWER_D = 0x130b4 };
// Slots of the window's vtable (byte offsets).
enum { VT_SHOW = 0x4, VT_HIDE = 0x8, VT_ON_REDRAW = 0x30, VT_KEY_PRESS = 0x68, VT_SET_MODAL = 0xe4, VT_RELEASE_MODAL = 0xe8, VT_REDRAW = 0xf8 };
// Game objects and data it reads.
enum {
    REPORTWIN = 0x876478,
    MAIN_IFACE = 0x7ae820,
    BUF_MAIN = 0x7aec64,
    RECT_MAIN = 0x7aec94,
    FRAME_TITLE = 0x78d618,
    TILE_PLAIN = 0x78d548,
    TILE_HOVER = 0x78d980,
    TILE_SELECTED = 0x78d9a8,
    MARGIN = 0x78f540,
    SCREEN_WIDTH = 0x9b7b1c,
    STATE = 0x9a64c0,
    LINE_BUF = 0x9b86a0,
    MODAL_FUNC = 0x5398e0,
    SAVED_A = 0x885f30,
    SAVED_B = 0x885f40,
    SAVED_C = 0x8a4160,
    CURRENT_FACTION = 0x939284,

    REPORT_BUTTON_CLICKED = 0x4986d0,
    REPORT_PASSOVER = 0x49b220,
};
// The slot (a byte offset into the labels) of each category's title.
enum {
    TITLE_CONCEPT = 0xb20, TITLE_ADV = 0xb24, TITLE_ALL = 0xb28, TITLE_UNIT = 0xb2c, TITLE_CHASSIS = 0xb30, TITLE_REACTOR = 0xb34,
    TITLE_WEAPON = 0xb38, TITLE_DEFENSE = 0xb3c, TITLE_ABILITY = 0xb40, TITLE_TERRAFORM = 0xb44, TITLE_FACILITY = 0xb48,
    TITLE_PROJECT = 0xb4c, TITLE_SOCIAL = 0xb50, TITLE_EFFECT = 0xb54, TITLE_TECH = 0xb58, TITLE_FACTION = 0xb5c,
    LABEL_NO_EFFECTS = 0xfd4,  // what a social choice with no effects at all shows instead
};

static void *at(uint32_t addr) { return game_at(addr); }

static const int32_t *rect_at(const struct game_datalink *d, int off) { return (const int32_t *)((const uint8_t *)d + off); }
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
// The tile a look of the window is drawn with: a Buffer the game's global points to.
static struct game_buffer *tile_of(uint32_t addr) { return *(struct game_buffer **)game_at(addr); }
static char *line_buf(void) { return (char *)game_at(LINE_BUF); }
static const char *text(uint32_t addr) { return (const char *)game_at(addr); }
static int debug_ids(void) { return (word(STATE) & 0x1000) != 0; }
// A string of the game's table, from the pointer a rules table holds.
static const char *name_of(uint32_t addr) { return game_strings_get(game_strings, (char *)(uintptr_t)word(addr)); }

static uint8_t *list_part(struct game_datalink *d, int entry) { return d->list + ((int32_t *)*(void **)d->list)[entry]; }
// The string list the ListBox keeps its items in lies 0xbc into its Dialog part.
static struct game_strlist *item_list(struct game_datalink *d) { return (struct game_strlist *)(list_part(d, 2) + 0xbc); }

typedef void(UI_THIS *page_fn)(struct game_datalink *);
static void draw_entry(struct game_datalink *d);
static void redraw_list(struct game_datalink *d) { UI_VCALL(void(UI_THIS *)(void *), list_part(d, 1), VT_REDRAW); }
static void release_modal(struct game_datalink *d) { UI_VCALL(void(UI_THIS *)(void *), d, VT_RELEASE_MODAL); }
static void show_part(void *o) { UI_VCALL(void(UI_THIS *)(void *, int), o, VT_SHOW, 0); }
static void hide_part(void *o) { UI_VCALL(void(UI_THIS *)(void *), o, VT_HIDE); }

// The entry chosen in the list, and the page redrawn by the list's selection.
static void select_entry(struct game_datalink *d, int entry) {
    d->entry = entry;
    listbox_set_selected_id((struct game_listbox *)d->list, datalink_make_id(d->category, entry));
    redraw_list(d);
}

static void UI_THIS datalink_set_cat(struct game_datalink *d, int cat, int force);

// ---- Small functions -------------------------------------------------------------------------------------------

static int __attribute__((stdcall)) datalink_make_id_fn(int category, int entry) { return datalink_make_id(category, entry); }

static void __attribute__((stdcall)) datalink_parse_id(int id, int *category, int *entry) {
    datalink_split_id(id, category, entry);
}

static char *__attribute__((stdcall)) datalink_construct_id(char *out, int category, int entry) {
    sprintf(out, "%d", datalink_make_id(category, entry));
    return out;
}

static void __attribute__((stdcall)) datalink_parse_text_id(const char *s, int *category, int *entry) {
    datalink_split_id(game_atoi(s), category, entry);
}

static void UI_THIS datalink_close(struct game_datalink *d) {
    d->entry = 0;
    d->history_count = 0;
    d->list_updating = 0;
}

static void UI_THIS datalink_show(struct game_datalink *d, int unused) {
    (void)unused;
    if (!win_is_visible(&d->win)) game_set_iface_mode(&d->sub_vtable);
}

// (By the game's address, as the original calls it, so that uirec.c's recorder sees the call.)
static void UI_THIS datalink_hide(struct game_datalink *d) {
    if (((int(UI_THIS *)(void *))game_at(0x5f7e90))(&d->win)) game_release_iface_mode(&d->sub_vtable);
}

static void UI_THIS datalink_on_selected(struct game_datalink *d, int unused) {
    (void)unused;
    if (!d->list_updating) draw_entry(d);
}

static void UI_THIS datalink_on_redraw(struct game_datalink *d) {
    buffer_set_clip(at(BUF_MAIN), at(RECT_MAIN));
    buffer_set_clip(&d->buf, (const int32_t *)((uint8_t *)&d->buf + 0x30));
    game_main_interface_restore_back(at(MAIN_IFACE), 1);
    draw_entry(d);
}

static int UI_THIS datalink_on_key_click(struct game_datalink *d, int unused, int key) {
    (void)unused;
    if (key == 0xd || key == 0x1b) {
        release_modal(d);
        return 1;
    }
    return UI_VCALL(int(UI_THIS *)(void *, int), list_part(d, 1), VT_KEY_PRESS, key);
}

static void UI_THIS datalink_on_button_passover(struct game_datalink *d, int a, int b) {
    if (d->category == CAT_TECH) ((void(UI_THIS *)(void *, int, int))(uintptr_t)game_va(REPORT_PASSOVER))(at(REPORTWIN), a, b);
}

// The background of the window (the dialog's back draw callback): the plain tile over the window's client rectangle.
static int __attribute__((stdcall)) datalink_on_dialog_back_draw(struct game_datalink *d) {
    const int32_t *r = (const int32_t *)((uint8_t *)&d->buf + 0x30);
    buffer_tile(&d->buf, tile_of(TILE_PLAIN), d->win.inner[0], d->win.inner[1], 0, 0, r[2] - r[0], r[3] - r[1]);
    return 1;
}

// The background of a list item: the tile of the item's look (kind 2 selected, 1 hovered, else plain) over its rectangle, and in
// the Social Engineering list the text colour of the item's group.
static int UI_THIS datalink_on_item_back_draw(struct game_datalink *self, struct game_datalink *win, int id, int kind, const int32_t *r) {
    uint32_t tile = kind == 2 ? TILE_SELECTED : kind == 1 ? TILE_HOVER : TILE_PLAIN;
    struct game_buffer *b = &win->buf;
    buffer_tile(b, tile_of(tile), win->win.inner[0] + r[0], win->win.inner[1] + r[1], r[0], r[1], r[2] - r[0], r[3] - r[1]);
    if (self->category == CAT_SOCIAL) {
        int category, entry;
        datalink_split_id(id, &category, &entry);
        buffer_set_text_color(b, datalink_social_shade(entry), -1, 1, 1);
    }
    return 1;
}

// ---- Moving through the entries ----------------------------------------------------------------------------------

// Goes to a category and an entry in it: the list changes to the category's, the entry is chosen and the list redrawn.
static void UI_THIS datalink_goto(struct game_datalink *d, int cat, int entry) {
    datalink_set_cat(d, cat, 0);
    select_entry(d, entry);
}

// Chooses an entry of the category the window is at.
static void UI_THIS datalink_set_index(struct game_datalink *d, int entry) { select_entry(d, entry); }

// Remembers a visited entry (unless the list is being filled).
static void UI_THIS datalink_remember(struct game_datalink *d, int cat, int entry) {
    if (d->list_updating) return;
    d->history_count = datalink_history_push(d->history, d->history_count, datalink_make_id(cat, entry));
}

// The Back button: back to the entry before this one, if there is one.
static void go_back(struct game_datalink *d) {
    d->history_count--;
    int id = d->history[d->history_count - 1];
    int cat, entry;
    datalink_split_id(id, &cat, &entry);
    datalink_set_cat(d, cat, 0);
    select_entry(d, entry);
    draw_entry(d);
}

// go_back's steps, with the callees called by their game addresses as the original calls them, so that uirec.c's
// recorder sees each call.
static void UI_THIS datalink_back(struct game_datalink *d) {
    if (d->history_count <= 1) return;
    d->history_count--;
    int cat, entry;
    datalink_split_id(d->history[d->history_count - 1], &cat, &entry);
    ((void(UI_THIS *)(void *, int, int))game_at(0x42a2c0))(d, cat, 0);
    d->entry = entry;
    ((void(UI_THIS *)(void *, int))game_at(0x609fa0))(d->list, datalink_make_id(d->category, entry));
    redraw_list(d);
    ((void(UI_THIS *)(void *))game_at(0x42bf10))(d);
}

// A link of a page: the text is an entry number; one too big (past 1000) is ignored.
static int UI_THIS datalink_on_link_clicked(struct game_datalink *d, int unused, const char *s) {
    (void)unused;
    int cat, entry;
    datalink_split_id(game_atoi(s), &cat, &entry);
    if (entry > 1000) return 0;
    datalink_goto(d, cat, entry);
    return 0;
}

static void UI_THIS datalink_on_button_clicked(struct game_datalink *d, int id) {
    if (id == 0x10) {
        if (d->history_count <= 1) release_modal(d);
        else go_back(d);
    } else if (id == 0x11) {
        release_modal(d);
    } else if (d->category == CAT_TECH) {
        ((void(UI_THIS *)(void *, int))(uintptr_t)game_va(REPORT_BUTTON_CLICKED))(at(REPORTWIN), id);
    }
}

// The category buttons' group: the list fills with the chosen category's entries and its first is shown.
static void UI_THIS datalink_on_iface_group_clicked(uint8_t *sub, int a, int b, int id) {
    (void)a, (void)b;
    struct game_datalink *d = (struct game_datalink *)(sub - 0xa14);
    if (!item_list(d)->count) return;
    datalink_set_cat(d, id, 0);
    d->list_updating = 1;
    listbox_set_selected_pos((struct game_listbox *)d->list, 0, 1);
    d->list_updating = 0;
    redraw_list(d);
    draw_entry(d);
}

// The SubInterface's status: on, the window is drawn and shown with its buttons; off, they are hidden again.
static void UI_THIS datalink_on_status(uint8_t *sub, int on) {
    struct game_datalink *d = (struct game_datalink *)(sub - 0xa14);
    if (on) {
        UI_VCALL(void(UI_THIS *)(void *), d, VT_ON_REDRAW);
        game_slide_show(d, 2);
        draw_entry(d);
        game_win_show(d, 3);
        for (int i = 0; i < NBUTTONS; i++) show_part(&d->button[i]);
        show_part(list_part(d, 1));
    } else {
        d->history_count = 0;
        hide_part((uint8_t *)d + DL_VIEWER_D);
        hide_part((uint8_t *)d + DL_VIEWER_A);
        game_slide_hide(d, 2);
        game_win_hide(d);
        hide_part(list_part(d, 1));
        for (int i = 0; i < NBUTTONS; i++) hide_part(&d->button[i]);
    }
}

// ---- The concept pages -----------------------------------------------------------------------------------------------

// The title the pages of the help files write: the name of the list's item with the id looked for, in capitals, centred in the
// title frame. (The original builds, and takes apart again without using it, a large scratch object of its own in this function;
// that is not reproduced.)
static void write_page_title(struct game_datalink *d, const char *name) {
    char *line = line_buf();
    line[0] = 0;
    strcat(line, name);
    (*game_char_upper)(line);
    buffer_write_cent_l_7(&d->buf, line, rect_at(d, 0x10364), (int)strlen(line));
}

static void set_page_font(struct game_datalink *d) {
    buffer_set_font(&d->buf, &d->font[0], NULL, NULL, NULL);
    buffer_set_text_color(&d->buf, 0xe0, -1, 1, 1);
}

// The text of the list's item with an id (the name the list shows), or "" when the list has no items.
static const char *list_item_name(struct game_datalink *d, int id) {
    struct game_strlist *items = item_list(d);
    if (!items->head) return "";
    strlist_seek_id(items, id);
    struct game_strnode *n = items->cur;
    return *(const char **)((uint8_t *)n->item + 4);
}

// A concept's page: the title, then the text of its section in the help file, in the first text viewer.
static void concept_page(struct game_datalink *d, int id_base, uint32_t separator, uint32_t file) {
    set_page_font(d);
    line_buf()[0] = 0;
    write_page_title(d, list_item_name(d, d->entry + id_base));
    char *line = line_buf();
    line[0] = 0;
    strcat(line, text(separator));
    char num[16];
    snprintf(num, sizeof num, "%d", d->entry);
    strcat(line, num);
    void *viewer = (uint8_t *)d + DL_VIEWER_A;
    game_stringbox_clear(viewer);
    game_stringlist_load((uint8_t *)d + 0x13084, text(file), line, 1, 0);
    game_stringbox_add_fixup(viewer);
    UI_VCALL(void(UI_THIS *)(void *, int), viewer, VT_SHOW, 0);
    graphic_win_soft_update_3(&d->win, rect_at(d, 0x10384));
}

static void UI_THIS datalink_draw_concept(struct game_datalink *d) { concept_page(d, 0, 0x683340, 0x683348); }
static void UI_THIS datalink_draw_adv_concept(struct game_datalink *d) { concept_page(d, 10000, 0x683354, 0x683360); }

// ---- Pages that read their text through the game's text reader -----------------------------------------------------------

// The original builds on its stack a large scratch object (0x5400 bytes: a text reader that holds a list of strings, 0x2180 into
// it) with the constructor at 0x4048a0, and takes it apart again, member by member, in a fixed order. The pages below that use
// it read the text with its loader (0x406380) and draw the list; the destruction is repeated here call for call (the stores of
// vtable pointers included), since the members free what the reader made and put the game's list head back.
enum { READER_SIZE = 0x5400, READER_LIST = 0x2180 };

typedef void(UI_THIS *reader_fn)(void *);
static void reader_call(uint32_t addr, void *o) { ((reader_fn)(uintptr_t)game_va(addr))(o); }
static void put32(void *o, uint32_t off, uint32_t v) { *(uint32_t *)((uint8_t *)o + off) = v; }

static void reader_open(uint8_t *r) { reader_call(0x4048a0, r); }

// Loads a section of a text file (label) into the reader's list.
static void reader_load(uint8_t *r, const char *file, const char *label) {
    ((void(UI_THIS *)(void *, const char *, const char *, int, int, int, int))(uintptr_t)game_va(0x406380))(r, file, label, -1, 0, 0, 0);
}

// A member that holds a string list, taken apart by its two destructor calls.
static void reader_list_member(uint8_t *m) {
    put32(m, 0, game_va(0x669754));
    put32(m, 0x444, game_va(0x66974c));
    reader_call(0x607da0, m);
    reader_call(0x607040, m);
}

static void reader_close(uint8_t *r) {
    put32(r, 0, game_va(0x6695c8));
    put32(r, 0x444, game_va(0x6695c0));
    reader_call(0x404900, r);
    put32(r, 0x3230, game_va(0x669d58));
    put32(r, 0x3230 + 0x444, game_va(0x669d50));
    reader_call(0x605370, r + 0x3230);
    reader_list_member(r + 0x4828);
    reader_list_member(r + 0x3cdc);
    reader_call(0x5d4dd0, r + 0x3230);
    put32(r, 0, game_va(0x6698d4));
    put32(r, 0x444, game_va(0x6698cc));
    reader_call(0x600f00, r);
    reader_call(0x5fa870, r + 0x3098);
    reader_call(0x406910, r + 0x2358);
    reader_call(0x608e10, r + 0x2d70);
    reader_call(0x5d4dd0, r + 0x2358);
    uint32_t *head = game_at(0x9b3374);
    reader_call(0x4066c0, r + 0x21a8);
    put32(r, 0x21a8, game_va(0x6693ac));
    *head = *(uint32_t *)(r + 0x21a8 + 4);
    reader_call(0x4066c0, r + 0x2178);
    put32(r, 0x2178, game_va(0x6693ac));
    *head = *(uint32_t *)(r + 0x2178 + 4);
    reader_call(0x5e3820, r + 0x2118);
    reader_list_member(r + 0x15a8);
    reader_list_member(r + 0xa5c);
    reader_call(0x5d45b0, r + 0xa28);
    reader_call(0x5d4dd0, r);
}

// The text colours and fonts of a page written from the reader's list: fonts 5 and 8, grey text and links.
static void set_reader_look(struct game_datalink *d) {
    buffer_set_font(&d->buf, &d->font[5], NULL, NULL, &d->font[8]);
    buffer_set_text_color(&d->buf, 0x98, -1, 1, 1);
    buffer_set_text_color2(&d->buf, 0x96, -1, 1, 1);
    buffer_set_text_color_hyper(&d->buf, 0x96, -1, 1, 1);
}

// A Society Effect's page: the title, then the effect's text from the help file.
static void UI_THIS datalink_draw_effect(struct game_datalink *d) {
    uint8_t reader[READER_SIZE] __attribute__((aligned(16)));
    reader_open(reader);
    const int32_t *box = rect_at(d, 0x10384);
    int32_t x = box[0] + 3, y = box[1] + 3, w = box[2] - 3 - x;
    set_page_font(d);
    write_page_title(d, (const char *)at(0x946598 + 0x68 * d->entry));
    char *line = line_buf();
    line[0] = 0;
    strcat(line, text(0x6834cc));
    char num[16];
    snprintf(num, sizeof num, "%d", d->entry);
    strcat(line, num);
    reader_load(reader, *(const char **)at(0x691b00), line);
    set_reader_look(d);
        buffer_write_strings(&d->buf, (struct str_list *)(reader + READER_LIST), x, y, w, 0);
    reader_close(reader);
}

// ---- A string list kept on the stack ---------------------------------------------------------------------------------------

// Some pages read a text into a StringList the original builds in place (a list with its virtual base, which keeps the game's
// list head and clears it), write it out and take it apart again.
enum { SL_VTABLE = 0x6698c4, SL_PART_VTABLE = 0x6698c0, SL_BASE_VTABLE = 0x6693a4, SL_BASE_PART = 0x6693a0, SL_VBPTR = 0x66b0ec,
       SL_VB_VTABLE = 0x6693ac, SL_HEAD = 0x9b3374 };

static void list_set_part(uint8_t *o, uint32_t vtable) {
    const int32_t *vbtable = (const int32_t *)(uintptr_t)((struct game_strlist *)o)->vbptr;
    *(uint32_t *)(o + 4 + vbtable[1]) = vtable;
}

static void local_list_open(uint8_t *sl) {
    memset(sl, 0, 0x40);
    uint32_t *head = game_at(SL_HEAD);
    *(uint32_t *)(sl + 4) = game_va(SL_VBPTR);
    *(uint32_t *)(sl + 0x28) = game_va(SL_VB_VTABLE);
    *(uint32_t *)(sl + 0x2c) = *head;
    *head = 0;
    *(uint32_t *)(sl + 0x30) = 1;
    strlist_ctor((struct game_strlist *)sl, 0);
    *(uint32_t *)sl = game_va(SL_VTABLE);
    list_set_part(sl, game_va(SL_PART_VTABLE));
}

static void local_list_close(uint8_t *sl) {
    struct game_strlist *l = (struct game_strlist *)sl;
    *(uint32_t *)sl = game_va(SL_VTABLE);
    list_set_part(sl, game_va(SL_PART_VTABLE));
    strlist_remove_all(l);
    l->idx = 0;
    *(uint32_t *)sl = game_va(SL_BASE_VTABLE);
    list_set_part(sl, game_va(SL_BASE_PART));
    strlist_remove_all(l);
    l->idx = 0;
    *(uint32_t *)game_at(SL_HEAD) = *(uint32_t *)(sl + 0x2c);
}

// ---- The ability page ------------------------------------------------------------------------------------------------

static void cat_label(char *line, int label) { strcat(line, game_label(label)); }

// What an ability costs, as its record's word says: a number, or (below zero) a phrase made of the game's labels and the
// literals between them, one shape for each of seven codes.
static void ability_cost_text(char *line, int32_t v) {
    enum { A = 124, B = 85, C = 709 };
    if (v >= 0) {
        char num[16];
        snprintf(num, sizeof num, "%d", v);
        strcat(line, num);
        return;
    }
    switch (v) {
        case -1: cat_label(line, A), strcat(line, text(0x68344c)); cat_label(line, B); break;
        case -2: cat_label(line, A), strcat(line, text(0x683450)); break;
        case -3: cat_label(line, B), strcat(line, text(0x683454)); break;
        case -4: cat_label(line, C), strcat(line, text(0x683458)); break;
        case -5: cat_label(line, A), strcat(line, text(0x68345c)), cat_label(line, B), strcat(line, text(0x683460)); break;
        case -6: cat_label(line, A), strcat(line, text(0x683464)), cat_label(line, C), strcat(line, text(0x683468)); break;
        case -7: cat_label(line, B), strcat(line, text(0x68346c)), cat_label(line, C), strcat(line, text(0x683470)); break;
        default: break;
    }
}

// An ability's page: its name, its cost (put into the game's text slots with the tech it needs and its description) and the
// text of the help file for it.
static void UI_THIS datalink_draw_ability(struct game_datalink *d) {
    uint8_t sl[0x40] __attribute__((aligned(4)));
    local_list_open(sl);
    const int32_t *box = rect_at(d, 0x10384);
    int32_t x = box[0] + 6, y = box[1] + 6, w = box[2] - 6 - x;
    uint32_t rec = 0x9ab538 + 0x1c * d->entry;
    set_page_font(d);
    write_page_title(d, name_of(rec));
    char *line = line_buf();
    line[0] = 0;
    ability_cost_text(line, word(rec + 0xc));
    int tech = *(int16_t *)at(rec + 0x18);
        game_parse_says(1, tech_name(tech, 0), -1, -1);
    game_parse_say(2, word(rec + 4), -1, -1);
    game_parse_says(3, line, -1, -1);
    game_parse_num(0, tech + 0x222e0);
    strlist_remove_all((struct game_strlist *)sl);
    game_stringlist_load(sl, *(const char **)at(0x691b00), text(0x683474), 1, 0);
    set_reader_look(d);
        buffer_write_strings(&d->buf, (struct str_list *)sl, x, y, w, 0);
    line[0] = 0;
    strcat(line, text(0x683480));
    char num[16];
    snprintf(num, sizeof num, "%d", d->entry);
    strcat(line, num);
    void *viewer = (uint8_t *)d + 0x15c54;
    game_stringbox_clear(viewer);
    if (!game_stringlist_load((uint8_t *)d + 0x187c4, *(const char **)at(0x691b00), line, 1, 0)) {
        game_stringbox_add_fixup(viewer);
        UI_VCALL(void(UI_THIS *)(void *, int), viewer, VT_SHOW, 0);
    }
    graphic_win_soft_update_3(&d->win, box);
    local_list_close(sl);
}

// ---- The facility and project pages -------------------------------------------------------------------------------

// The look of a page whose text comes from the reader when the entry names a tech it needs: the link font is put
// in only then (an entry with no tech draws no links as links).
static void set_reader_look_tech(struct game_datalink *d, int tech) {
    buffer_set_font(&d->buf, &d->font[5], NULL, NULL, tech >= 0 ? &d->font[8] : NULL);
    buffer_set_text_color(&d->buf, 0x98, -1, 1, 1);
    buffer_set_text_color2(&d->buf, 0x96, -1, 1, 1);
    buffer_set_text_color_hyper(&d->buf, 0x96, -1, 1, 1);
}

// The shape the facility and project pages share: the title, the icon from the
// game's table of them (scaled to the icon box's width — the projects all at the scale of their table's first),
// the numbers the text asks for (the maintenance times the faction's cost factor, and the upkeep as the game
// figures it for a facility or the record's own cost word for a project; then the tech it needs), the help file's
// description (which starts beside the icon) and the quote under it, both read through the reader, and the
// identification numbers in the game's debug mode (a word nothing sets in play).
static void facility_project_page(struct game_datalink *d, uint32_t rec, int facility, int32_t icon_index,
                                  uint32_t icon_table, uint32_t icon_den, uint32_t label1, uint32_t label2,
                                  uint32_t label3, int number) {
    uint8_t reader[READER_SIZE] __attribute__((aligned(16)));
    reader_open(reader);
    const int32_t *box = rect_at(d, 0x10384);
    int32_t x = box[0] + 3, y = box[1] + 3;
    set_page_font(d);
    write_page_title(d, name_of(rec));
    const int32_t *irect = rect_at(d, 0x10354);
    int32_t iw = irect[2] - irect[0];
    struct game_sprite *icon = (struct game_sprite *)at(icon_table + 0x2c * icon_index);
    int32_t den = icon_den ? (int32_t)word(icon_den) : icon->full_w;
    sprite_draw_2(icon, &d->buf, icon->key, irect[0], irect[1], iw, den);
    x += iw + 6;  // the text begins beside the icon
    int tech = word(rec + 0x14);
    int maint = word(rec + 0xc) * cost_factor(word(CURRENT_FACTION), 1, -1);
    game_parse_num(0, maint);
    if (facility)
        game_parse_num(1, fac_maint(d->entry, word(CURRENT_FACTION)));
    else
        game_parse_num(1, word(rec + 0x10));
    game_parse_says(1, tech_name(tech, 0), -1, -1);
    game_parse_num(2, tech + 0x222e0);
    char *line = line_buf();
    line[0] = 0;
    strcat(line, text(label1));
    reader_load(reader, *(const char **)at(0x691b00), line);
    set_reader_look_tech(d, tech);
    buffer_write_strings(&d->buf, (struct str_list *)(reader + READER_LIST), x, y, box[2] - 3 - x, 0);
    line[0] = 0;
    strcat(line, text(label2));
    char num[16];
    snprintf(num, sizeof num, "%d", number);
    strcat(line, num);
    reader_load(reader, *(const char **)at(0x691b00), line);
    set_reader_look_tech(d, tech);
    const int32_t *qbox = rect_at(d, 0x10394);
    int32_t qx = qbox[0] + 3;
    buffer_write_strings(&d->buf, (struct str_list *)(reader + READER_LIST), qx, qbox[1] + 3, qbox[2] - 3 - qx, 0);
    line[0] = 0;
    strcat(line, text(label3));
    snprintf(num, sizeof num, "%d", number);
    strcat(line, num);
    if (word(0x7d3930)) {
        void *viewer = (uint8_t *)d + DL_VIEWER_D;
        game_stringbox_clear(viewer);
        game_stringlist_load((uint8_t *)d + 0x15c24, *(const char **)at(0x691b04), line, 1, 0);
        game_stringbox_add_fixup(viewer);
        UI_VCALL(void(UI_THIS *)(void *, int), viewer, VT_SHOW, 0);
    }
    reader_close(reader);
}

// A Base Facility's page. The facility records run from 0x9a4b98 and their ids from 1, so the record lies at
// 0x9a4b68 + 0x30 * entry; the icons in the game's table at 0x787200, one per id, each at its own scale.
static void UI_THIS datalink_draw_facility(struct game_datalink *d) {
    facility_project_page(d, 0x9a4b68 + 0x30 * d->entry, 1, d->entry, 0x787200, 0, 0x68348c, 0x683494, 0x68349c,
                          d->entry);
}

// A Secret Project's page: a facility's page over the project records (from 0x9a5888, ids from 70 — the same run
// of records, so the same base serves) with the icons from 0x759320 and the scale taken from that table's first
// record; its numbers in the file are one less than the entry (the ids begin at 70).
static void UI_THIS datalink_draw_project(struct game_datalink *d) {
    facility_project_page(d, 0x9a4b68 + 0x30 * d->entry, 0, d->entry - 70, 0x759320, 0x759338, 0x6834a4, 0x6834b0,
                          0x6834bc, d->entry - 70);
}

// ---- The social page ----------------------------------------------------------------------------------------------

// A Society Model's page: the title (a choice's, or its group's own for a heading), the tech a choice needs, the
// help file's text for it, and in the box under the page the choice's effects: each its number (ending where the
// text column starts) and the effect's name as a link to the effect's own page. A heading shows nothing there; a
// choice with no effects at all shows the game's line for that instead.
static void UI_THIS datalink_draw_social(struct game_datalink *d) {
    uint8_t reader[READER_SIZE] __attribute__((aligned(16)));
    reader_open(reader);
    int group = datalink_social_group(d->entry), item = datalink_social_item(d->entry);
    const int32_t *box = rect_at(d, 0x10384);
    int32_t x = box[0] + 3, y = box[1] + 3;
    set_page_font(d);
    int noff = datalink_social_name_off(group, item);
    write_page_title(d, name_of(0x94b000 + noff));
    if (item >= 0) {
        int tech = word(0x94b000 + datalink_social_tech_off(group, item));
        game_parse_says(0, tech_name(tech, 0), -1, -1);
        game_parse_num(0, tech + 0x222e0);
    }
    char *line = line_buf();
    line[0] = 0;
    strcat(line, text(0x6834c4));
    char num[16];
    snprintf(num, sizeof num, "%d", group);
    strcat(line, num);
    if (item >= 0) {
        snprintf(num, sizeof num, "%d", item);
        strcat(line, num);
    }
    reader_load(reader, *(const char **)at(0x691b00), line);
    set_reader_look(d);
    buffer_write_strings(&d->buf, (struct str_list *)(reader + READER_LIST), x, y, box[2] - 3 - x, 0);
    const int32_t *ebox = rect_at(d, 0x10394);
    int32_t l = ebox[0] + 3, t = ebox[1] + 3, r = ebox[2] - 3, b = ebox[3] - 3;
    if (item < 0) {
        reader_close(reader);
        return;
    }
    const int32_t *effects = (const int32_t *)at(0x94b000 + datalink_social_effects_off(group, item));
    int n = 0;
    for (int i = 0; i < 11; i++) n += effects[i] != 0;
    int32_t ex = l + 0x14;
    if (n == 0) {
        int32_t rect[4] = {ex, t, r, b};
        const char *s = game_label(LABEL_NO_EFFECTS / 4);
        if (s) buffer_write_l_4(&d->buf, s, rect, (int)strlen(s));
    } else {
        int h = datalink_font_line_height(d->font[5].first, d->font[5].ascent, d->font[5].height);
        int ey = datalink_social_effects_y(t, b, h, n);
        for (uint32_t rec = 0x946598; rec < 0x946a10; rec += 0x68) {
            int i = (rec - 0x946598) / 0x68;
            int32_t v = effects[i];
            if (!v) continue;
            line[0] = 0;
            snprintf(num, sizeof num, "%d", v);
            strcat(line, num);
            buffer_write_right_l_5(&d->buf, line, ex, ey, (int)strlen(line));
            line[0] = 0;
            strcat(line, text(0x682820));
            char id[16];
            snprintf(id, sizeof id, "%d", 130000 + i);
            strcat(line, text(0x683544));
            strcat(line, (const char *)at(rec));
            strcat(line, text(0x683540));
            strcat(line, id);
            strcat(line, text(0x68353c));
            buffer_write_l_3(&d->buf, line, ex, ey, (int)strlen(line));
            ey += h;
        }
    }
    reader_close(reader);
}

// ---- The faction page ---------------------------------------------------------------------------------------------

// A Faction Profile: the faction's name, its badge (the game's table at 0x78eecc, drawn as it is), then the text
// of the faction's own help file (each faction's record names one) beside the badge, the second block under
// where the first ended (a line lower), the quote section from the same file, and the identification numbers in
// the game's debug mode. The first wrapped line of these pages comes in 0x14 (a word of the Buffer), and at 800
// pixels wide the second block goes through the window's own string box instead of the reader.
static void UI_THIS datalink_draw_faction(struct game_datalink *d) {
    uint8_t reader[READER_SIZE] __attribute__((aligned(16)));
    reader_open(reader);
    const int32_t *box = rect_at(d, 0x10334);
    int32_t x = box[0] + 5, y = box[1] + 5;
    set_page_font(d);
    uint32_t rec = 0x59c * d->entry;  // the faction's record (the ids begin at 1)
    write_page_title(d, (const char *)at(0x946dd4 + rec));
    struct game_sprite *badge = (struct game_sprite *)at(0x78eecc + 0x65c * d->entry);
    sprite_draw_2(badge, &d->buf, badge->key, x, y, 1, 1);
    const char *file = (const char *)at(0x946a54 + rec);
    int32_t tx = x + badge->full_w + 5;  // the text begins beside the badge
    reader_load(reader, file, text(0x6834e0));
    put32(&d->buf, 0x10, 0x14);  // the first wrapped line of these pages comes in 0x14 (the Buffer's indent word)
    buffer_set_font(&d->buf, &d->font[5], NULL, NULL, NULL);
    buffer_set_text_color(&d->buf, 0x98, -1, 1, 1);
    buffer_set_text_color2(&d->buf, 0x96, -1, 1, 1);
    buffer_set_text_color_hyper(&d->buf, 0xfe, -1, 1, 1);
    int32_t w = box[2] - 5 - tx;
    int32_t y2 = buffer_write_strings(&d->buf, (struct str_list *)(reader + READER_LIST), tx, y, w, 0)
               + datalink_font_line_height(d->font[5].first, d->font[5].ascent, d->font[5].height);
    if (word(SCREEN_WIDTH) == 0x320) {
        put32(&d->buf, 0x10, 0);
        void *viewer = (uint8_t *)d + DL_STRINGBOX;
        game_stringbox_clear(viewer);
        if (!game_stringlist_load((uint8_t *)d + 0x1b364, file, text(0x6834ec), 1, 0)) {
            game_stringbox_add_fixup(viewer);
            UI_VCALL(void(UI_THIS *)(void *, int), viewer, VT_SHOW, 0);
        }
    } else {
        reader_load(reader, file, text(0x6834f8));
        buffer_set_font(&d->buf, &d->font[6], NULL, NULL, NULL);
        buffer_write_strings(&d->buf, (struct str_list *)(reader + READER_LIST), tx, y2, w, 0);
        put32(&d->buf, 0x10, 0);
    }
    char *line = line_buf();
    line[0] = 0;
    strcat(line, text(0x683504));
    reader_load(reader, file, line);
    if (word(0x7d3930)) {
        void *viewer = (uint8_t *)d + DL_VIEWER_D;
        game_stringbox_clear(viewer);
        game_stringlist_load((uint8_t *)d + 0x15c24, file, text(0x68350c), 1, 0);
        game_stringbox_add_fixup(viewer);
        UI_VCALL(void(UI_THIS *)(void *, int), viewer, VT_SHOW, 0);
    }
    reader_close(reader);
}

// ---- The terraforming page ----------------------------------------------------------------------------------------

// The pictures of the terraforming page, one for each of the twenty kinds and each of land and sea (the entries 0-19 are the
// land's, 20-39 the sea's): a texture drawn on a diamond, the same with transparency, or a sprite at its size.
enum { PIC_NONE, PIC_TEXTURE, PIC_TEXTURE_TRANS, PIC_SPRITE };
struct terraform_pic {
    uint8_t kind;
    uint32_t addr;
};
static const struct terraform_pic terraform_pics[20][2] = {
    {{PIC_TEXTURE, 0x799238}, {PIC_SPRITE, 0x7a6860}},
    {{PIC_SPRITE, 0x79a710}, {PIC_SPRITE, 0x79a710}},
    {{PIC_SPRITE, 0x776a50}, {PIC_SPRITE, 0x789b68}},
    {{PIC_SPRITE, 0x7991f8}, {PIC_SPRITE, 0x78a5b0}},
    {{PIC_TEXTURE_TRANS, 0x78a758}, {PIC_TEXTURE_TRANS, 0x78a758}},
    {{PIC_TEXTURE_TRANS, 0x792218}, {PIC_TEXTURE_TRANS, 0x792218}},
    {{PIC_TEXTURE_TRANS, 0x798e08}, {PIC_TEXTURE_TRANS, 0x798e08}},
    {{PIC_SPRITE, 0x7ad010}, {PIC_SPRITE, 0x7ad010}},
    {{PIC_SPRITE, 0x7acc60}, {PIC_SPRITE, 0x7acc60}},
    {{PIC_SPRITE, 0x7a6830}, {PIC_SPRITE, 0x7a6830}},
    {{PIC_NONE, 0}, {PIC_NONE, 0}},
    {{PIC_TEXTURE_TRANS, 0x776a80}, {PIC_TEXTURE_TRANS, 0x777110}},
    {{PIC_SPRITE, 0x779390}, {PIC_SPRITE, 0x779390}},
    {{PIC_SPRITE, 0x7abf60}, {PIC_SPRITE, 0x7abf60}},
    {{PIC_SPRITE, 0x78dd20}, {PIC_SPRITE, 0x78dd20}},
    {{PIC_TEXTURE_TRANS, 0x7a7aa0}, {PIC_TEXTURE_TRANS, 0x7a7aa0}},
    {{PIC_NONE, 0}, {PIC_NONE, 0}},
    {{PIC_NONE, 0}, {PIC_NONE, 0}},
    {{PIC_NONE, 0}, {PIC_NONE, 0}},
    {{PIC_SPRITE, 0x75b098}, {PIC_SPRITE, 0x75b098}},
};

// A terraforming entry's page. Unless the kind is one of 16-18 (which have no picture), the ground (a land or a sea texture)
// is drawn on a diamond 100 by 50 at the text box's corner, the kind's picture over it (a texture on the same diamond, or a
// sprite at the diamond's left edge, 25 down), and the text starts 0x67 to the right of it. Then the title (the kind's land or
// sea name), the numbers the text asks for (the tech it needs, as a name and as a link, and the turns it takes; and the name of
// the improvement it makes, from the strings table for the kinds 3, 5 and 6, else the game's text variable at 0x71f238), the
// help file's description in the text box and the second text (its land or sea section) in the lower box, both read through
// the reader.
static void UI_THIS datalink_draw_terraform(struct game_datalink *d) {
    uint8_t reader[READER_SIZE] __attribute__((aligned(16)));
    reader_open(reader);
    int entry = d->entry;
    int land = entry < 20, kind = entry % 20;
    int sea = !land;
    const int32_t *box = rect_at(d, 0x10384);
    int32_t x = box[0] + 5, y = box[1] + 5, right = box[2] - 5;
    int32_t diamond[8] = {x, y + 50, x + 50, y + 25, x + 100, y + 50, x + 50, y + 75};
    int32_t uv[8] = {0, 0, 0x37, 0, 0x37, 0x37, 0, 0x37};
    int32_t z[4] = {0, 0, 0, 0};
    int pictured = datalink_terraform_shift(kind) != 0;
    if (pictured)
        texture_draw_2((struct game_texture *)at(land ? 0x799eb8 : 0x7a7890), &d->buf, diamond, z, 4, uv);
    const struct terraform_pic *p = &terraform_pics[kind][sea];
    if (p->kind == PIC_TEXTURE) {
        texture_draw_2((struct game_texture *)at(p->addr), &d->buf, diamond, z, 4, uv);
    } else if (p->kind == PIC_TEXTURE_TRANS) {
        texture_draw_trans_4((struct game_texture *)at(p->addr), &d->buf, diamond, z, 4, uv);
    } else if (p->kind == PIC_SPRITE) {
        struct game_sprite *s = (struct game_sprite *)at(p->addr);
        sprite_draw_2(s, &d->buf, s->key, x, y + 25, 1, 1);
    }
    int32_t tx = x + datalink_terraform_shift(kind);
    set_page_font(d);
    write_page_title(d, game_strings_get(game_strings, (char *)(uintptr_t)word(0x96c8a8 + 4 * (kind * 3 + sea))));
    int tech = word(0x691880 + 4 * (sea + kind * 8));
    game_parse_says(1, tech_name(tech, 0), -1, -1);
    game_parse_num(0, tech + 0x222e0);
    game_parse_num(1, word(0x691890 + kind * 32));
    if (kind == 5 || kind == 6 || kind == 3)
        game_parse_says(2, game_label(0x444), -1, -1);
    else
        game_parse_says(2, (char *)at(0x71f238), -1, -1);
    char *line = line_buf();
    line[0] = 0;
    strcat(line, text(0x683514));
    reader_load(reader, *(const char **)at(0x691b00), line);
    set_reader_look(d);
    buffer_write_strings(&d->buf, (struct str_list *)(reader + READER_LIST), tx, y, right - tx, 0);
    line[0] = 0;
    strcat(line, text(0x683524));
    strcat(line, text(land ? 0x683530 : 0x683538));
    char num[16];
    snprintf(num, sizeof num, "%d", kind);
    strcat(line, num);
    reader_load(reader, *(const char **)at(0x691b00), line);
    set_reader_look(d);
    const int32_t *qbox = rect_at(d, 0x10394);
    int32_t qx = qbox[0] + 5 + datalink_terraform_shift(kind);
    buffer_write_strings(&d->buf, (struct str_list *)(reader + READER_LIST), qx, qbox[1] + 5, qbox[2] - 5 - qx, 0);
    reader_close(reader);
}

// ---- The pages of the parts: reactors, weapons, armour ----------------------------------------------------------------

// Scales of the previews, as the bits of the floats the original pushes.
enum { SCALE_0_1 = 0x3dcccccd, SCALE_0_15 = 0x3e19999a, SCALE_0_2 = 0x3e4ccccd, SCALE_0_3 = 0x3e99999a };
// The window's Model, the three-dimensional preview of a part or a unit, and a word draw_unit uses that the part pages clear.
enum { DL_MODEL = 0x150c, DL_MODEL_TURN = 0x28d8 };

static void *dl_model(struct game_datalink *d) { return (uint8_t *)d + DL_MODEL; }
static void set_model_turn(struct game_datalink *d, int32_t v) { *(int32_t *)((uint8_t *)d + DL_MODEL_TURN) = v; }
// The middle of the icon box (each halving rounds towards zero, as the original's does).
static int32_t icon_mid_x(struct game_datalink *d) { const int32_t *r = rect_at(d, 0x10354); return (r[0] + r[2]) / 2; }
static int32_t icon_mid_y(struct game_datalink *d) { const int32_t *r = rect_at(d, 0x10354); return (r[1] + r[3]) / 2; }
static int32_t icon_width(struct game_datalink *d) { const int32_t *r = rect_at(d, 0x10354); return r[2] - r[0]; }

// The help file's second text of a part's page (its label, and for some parts the number) in the third text viewer, which is
// shown only when the section is there; then the window is told a rectangle (the text box, or for the units the page frame)
// changed.
static void part_footnote(struct game_datalink *d, const char *line, int rect) {
    void *viewer = (uint8_t *)d + 0x15c54;
    game_stringbox_clear(viewer);
    if (!game_stringlist_load((uint8_t *)d + 0x187c4, *(const char **)at(0x691b00), line, 1, 0)) {
        game_stringbox_add_fixup(viewer);
        UI_VCALL(void(UI_THIS *)(void *, int), viewer, VT_SHOW, 0);
    }
    graphic_win_soft_update_3(&d->win, rect_at(d, rect));
}

// A part's description: the stack list is emptied, the help file's section read into it and written beside the preview.
static void part_text(struct game_datalink *d, uint8_t *sl, const char *label, int tech, int32_t x, int32_t y, int32_t right) {
    strlist_remove_all((struct game_strlist *)sl);
    game_stringlist_load(sl, *(const char **)at(0x691b00), label, 1, 0);
    set_reader_look_tech(d, tech);
    buffer_write_strings(&d->buf, (struct str_list *)sl, x, y, right - x, 0);
}

// A reactor's page: the preview (the reactor's model for the current faction at a fifth of its size, drawn unclipped in the
// middle of the icon box), the title, the numbers the text asks for (the reactor's number, the tech it needs as a name and a
// link), its description beside the preview and the help file's footnote.
static void UI_THIS datalink_draw_reactor(struct game_datalink *d) {
    uint8_t sl[0x40] __attribute__((aligned(4)));
    local_list_open(sl);
    const int32_t *box = rect_at(d, 0x10384);
    int32_t x = box[0] + 6, y = box[1] + 6, right = box[2] - 6;
    int entry = d->entry;
    set_model_turn(d, 0);
    game_model_build_reactor(word(CURRENT_FACTION), -1, -1, entry, 0, dl_model(d));
    game_model_scale(dl_model(d), SCALE_0_2);
    game_model_draw(dl_model(d), &d->buf, icon_mid_x(d), icon_mid_y(d), 6);
    uint32_t rec = 0x9527ec + 0xc * entry;  // the reactors' ids start at 1
    set_page_font(d);
    write_page_title(d, name_of(rec));
    x += icon_width(d) + 3;
    game_parse_num(0, entry);
    int tech = *(int16_t *)at(rec + 8);
    game_parse_says(1, tech_name(tech, 0), -1, -1);
    game_parse_num(1, tech + 0x222e0);
    part_text(d, sl, text(0x6833f4), tech, x, y, right);
    char *line = line_buf();
    line[0] = 0;
    strcat(line, text(0x683400));
    part_footnote(d, line, 0x10384);
    local_list_close(sl);
}

// A weapon's page: the preview clipped to the icon box (the weapon's model, or for the first entry, which has none, the
// model data at 0x7871c0 added as it is; a tenth of the size for the entries 16 and 23, else three tenths for the weapons whose
// mode is below 3 and a fifth for the rest), the title, the numbers (the kind of weapon — the label "none" for the negative
// strengths, the mode's name, or the label for the modes past 2 — the strength, the cost, the tech it needs), its
// description (the section's label with a 2 after it when the strength equals the cost) and the footnote with the entry's
// number.
static void UI_THIS datalink_draw_weapon(struct game_datalink *d) {
    uint8_t sl[0x40] __attribute__((aligned(4)));
    local_list_open(sl);
    const int32_t *box = rect_at(d, 0x10384);
    int32_t x = box[0] + 6, y = box[1] + 6, right = box[2] - 6;
    int entry = d->entry;
    uint32_t rec = 0x94ae60 + 0x10 * entry;
    buffer_set_clip(&d->buf, rect_at(d, 0x10354));
    set_model_turn(d, 0);
    int small = 0;
    if (entry == 0) {
        game_model_add(dl_model(d), at(0x7871c0), 0);
    } else {
        game_model_build_weapon(word(CURRENT_FACTION), -1, entry, dl_model(d));
        small = entry == 16 || entry == 23;
    }
    game_model_scale(dl_model(d), small ? SCALE_0_1 : *(uint8_t *)at(rec + 0xa) < 3 ? SCALE_0_3 : SCALE_0_2);
    game_model_draw(dl_model(d), &d->buf, icon_mid_x(d), icon_mid_y(d), 6);
    buffer_set_clip(&d->buf, (const int32_t *)((uint8_t *)&d->buf + 0x30));
    set_page_font(d);
    write_page_title(d, name_of(rec));
    x += icon_width(d) + 6;
    char *line = line_buf();
    line[0] = 0;
    int8_t strength = *(int8_t *)at(rec + 8);
    uint8_t mode = *(uint8_t *)at(rec + 0xa), cost = *(uint8_t *)at(rec + 0xb);
    const char *kind = strength < 0 ? game_label(0xc4)
                     : mode < 3     ? game_strings_get(game_strings, (char *)(uintptr_t)word(0x946178 + 0x10 * mode))
                                    : game_label(0x80);
    strcat(line, kind);
    game_parse_says(1, line, -1, -1);
    int tech = *(int16_t *)at(rec + 0xc);
    game_parse_num(0, strength);
    game_parse_num(1, cost);
    game_parse_says(2, tech_name(tech, 0), -1, -1);
    game_parse_num(2, tech + 0x222e0);
    line[0] = 0;
    strcat(line, text(0x68340c));
    if (strength == cost) strcat(line, "2");
    part_text(d, sl, line, tech, x, y, right);
    line[0] = 0;
    strcat(line, text(0x683418));
    char num[16];
    snprintf(num, sizeof num, "%d", entry);
    strcat(line, num);
    part_footnote(d, line, 0x10384);
    local_list_close(sl);
}

// An armour's page: for every entry but the first (no armour, no preview) the armour's model clipped to the icon box, at
// 0.15 of its size for the entry 8 and a fifth for the others, the entry 5 drawn with the special colours at 0x6eef7c; the
// title, the numbers (the kind — "none" for a negative strength, else the name of its mode —, the strength, the tech), the
// description (one section for the negative strengths, another for the rest) and the footnote, with the number for the
// entries from 9.
static void UI_THIS datalink_draw_defense(struct game_datalink *d) {
    uint8_t sl[0x40] __attribute__((aligned(4)));
    local_list_open(sl);
    const int32_t *box = rect_at(d, 0x10384);
    int32_t x = box[0] + 6, y = box[1] + 6, right = box[2] - 6;
    int entry = d->entry;
    uint32_t rec = 0x94f278 + 0x10 * entry;
    if (entry) {
        buffer_set_clip(&d->buf, rect_at(d, 0x10354));
        set_model_turn(d, 0);
        game_model_build_armor(word(CURRENT_FACTION), -1, -1, entry, 1, dl_model(d));
        game_model_scale(dl_model(d), entry == 8 ? SCALE_0_15 : SCALE_0_2);
        int32_t cx = icon_mid_x(d), cy = icon_mid_y(d);
        if (entry == 5)
            game_model_draw_special(dl_model(d), &d->buf, cx, cy, 0x18, at(0x6eef7c), 6);
        else
            game_model_draw(dl_model(d), &d->buf, cx, cy, 6);
        buffer_set_clip(&d->buf, (const int32_t *)((uint8_t *)&d->buf + 0x30));
    }
    set_page_font(d);
    write_page_title(d, name_of(rec));
    x += icon_width(d) + 3;
    char *line = line_buf();
    line[0] = 0;
    int8_t strength = *(int8_t *)at(rec + 8);
    const char *kind = strength < 0 ? game_label(0xc4)
                                    : game_strings_get(game_strings, (char *)(uintptr_t)word(0x946a00 + 0x10 * *(uint8_t *)at(rec + 9)));
    strcat(line, kind);
    game_parse_says(1, line, -1, -1);
    game_parse_num(0, strength);
    int tech = *(int16_t *)at(rec + 0xc);
    game_parse_says(2, tech_name(tech, 0), -1, -1);
    game_parse_num(2, tech + 0x222e0);
    part_text(d, sl, text(strength < 0 ? 0x683424 : 0x683434), tech, x, y, right);
    line[0] = 0;
    strcat(line, text(0x683440));
    if (entry >= 9) {
        char num[16];
        snprintf(num, sizeof num, "%d", entry);
        strcat(line, num);
    }
    part_footnote(d, line, 0x10384);
    local_list_close(sl);
}

// ---- The chassis and unit pages ------------------------------------------------------------------------------------

// These pages write their facts as lines into the stack list: each line is built in the line buffer and added (the list's
// pending item, 0x1c in, is the text, the kind 4 and no number).
static void sl_add_line(uint8_t *sl, char *line) {
    *(char **)(sl + 0x1c) = line;
    *(int32_t *)(sl + 0x20) = 4;
    *(int32_t *)(sl + 0x24) = 0;
    strlist_add((struct game_strlist *)sl, 0);
}

static void cat_num(char *line, int v) {
    char num[16];
    snprintf(num, sizeof num, "%d", v);
    strcat(line, num);
}

static void cat_text(char *line, uint32_t addr) { strcat(line, text(addr)); }
static void cat_string(char *line, uint32_t addr) {
    strcat(line, game_strings_get(game_strings, (char *)(uintptr_t)word(addr)));
}

// A fact's line starts with its label, then the two separators the original writes after every label, then the text of
// its own (the markup that sets the column).
static void fact_start(char *line, int label, uint32_t after) {
    line[0] = 0;
    cat_label(line, label);
    cat_text(line, 0x682e94);
    cat_text(line, 0x682820);
    cat_text(line, after);
}

// The tech a part or a unit needs: its name, as a link to its page when there is one.
static void cat_tech_link(char *line, int tech) {
    char name[256];
    name[0] = 0;
    say_tech(name, tech, 0);
    if (tech >= 0) {
        char id[16];
        snprintf(id, sizeof id, "%d", tech + 0x222e0);
        cat_text(line, 0x683544);
        strcat(line, name);
        cat_text(line, 0x683540);
        strcat(line, id);
        cat_text(line, 0x68353c);
    } else {
        strcat(line, name);
    }
}

// The chassis's speed line (the triad's name and the speed), which the chassis page and the unit page both write.
static void chassis_speed_line(uint8_t *sl, uint32_t chassis_rec, uint32_t after, uint32_t end) {
    char *line = line_buf();
    fact_start(line, 7, after);
    cat_string(line, 0x94f1a8 + 4 * *(uint8_t *)at(chassis_rec + 0x49));
    cat_text(line, 0x682820);
    cat_num(line, *(uint8_t *)at(chassis_rec + 0x48));
    cat_text(line, end);
    sl_add_line(sl, line);
}

// The missile line, for a chassis of the air triad whose range word is set: the range and "turn"/"turns".
static void chassis_missile_line(uint8_t *sl, uint32_t chassis_rec, uint32_t after, uint32_t end) {
    char *line = line_buf();
    uint8_t range = *(uint8_t *)at(chassis_rec + 0x4a);
    fact_start(line, 0xc3, after);
    cat_num(line, range);
    cat_text(line, 0x682820);
    cat_label(line, range == 1 ? 0x30 : 0x31);
    cat_text(line, end);
    sl_add_line(sl, line);
}

// A chassis's page: the chassis's model at a tenth of its size, unclipped, in the middle of the icon box; the title; the
// facts (speed; cargo when it carries any, with a further label for a chassis of the sea triad; for the air triad the range,
// or a label when its word is 0; the cost and the tech it needs) as lines beside the preview; the footnote with the number.
static void UI_THIS datalink_draw_chassis(struct game_datalink *d) {
    uint8_t sl[0x40] __attribute__((aligned(4)));
    local_list_open(sl);
    const int32_t *box = rect_at(d, 0x10384);
    int32_t x = box[0] + 6, y = box[1] + 6, right = box[2] - 6;
    int entry = d->entry;
    set_model_turn(d, 0);
    game_model_build_chassis(word(CURRENT_FACTION), entry, 0, 0, 1, dl_model(d));
    game_model_scale(dl_model(d), SCALE_0_1);
    game_model_draw(dl_model(d), &d->buf, icon_mid_x(d), icon_mid_y(d), 6);
    uint32_t rec = 0x94a330 + 0x90 * entry;
    set_page_font(d);
    write_page_title(d, name_of(rec));
    x += icon_width(d) + 3;
    strlist_remove_all((struct game_strlist *)sl);
    chassis_speed_line(sl, rec, 0x6833c0, 0x6833c4);
    char *line = line_buf();
    uint8_t cargo = *(uint8_t *)at(rec + 0x4b);
    if (cargo) {
        fact_start(line, 0xd8, 0x6833c8);
        cat_num(line, cargo);
        if (*(uint8_t *)at(rec + 0x49) == 1) {
            cat_text(line, 0x682820);
            cat_label(line, 0x3cd);
        }
        cat_text(line, 0x6833cc);
        sl_add_line(sl, line);
    }
    if (*(uint8_t *)at(rec + 0x49) == 2) {
        if (*(uint8_t *)at(rec + 0x4a)) {
            chassis_missile_line(sl, rec, 0x6833d0, 0x6833d4);
        } else {
            fact_start(line, 0xc3, 0x6833d0);
            cat_label(line, 0x3cc);
            cat_text(line, 0x6833d4);
            sl_add_line(sl, line);
        }
    }
    fact_start(line, 0x58, 0x6833d8);
    cat_num(line, *(uint8_t *)at(rec + 0x4c));
    cat_text(line, 0x6833dc);
    sl_add_line(sl, line);
    fact_start(line, 0x3c9, 0x6833e0);
    cat_tech_link(line, *(int16_t *)at(rec + 0x8e));
    cat_text(line, 0x6833e4);
    sl_add_line(sl, line);
    set_reader_look(d);
    buffer_write_strings(&d->buf, (struct str_list *)sl, x, y, right - x, 0);
    line[0] = 0;
    cat_text(line, 0x6833e8);
    cat_num(line, entry);
    part_footnote(d, line, 0x10384);
    local_list_close(sl);
}

// A unit's page: the unit itself, a made-up unit of the design for the current faction (its byte 0x24 set to 4), drawn by the
// game's unit renderer at the icon box's corner, clipped to it; the title (the design's name); the facts (the weapon — its
// strength, or for the weapons of the modes 7-12 the weapon's name, or for the other modes past 2 the label then the
// strength as a weapon's —, the armour, the chassis's speed, the cargo, the missile's range, the cost times the faction's
// cost factor and the tech it needs) as lines beside it; and the footnote, after which the window is told the page frame
// changed.
static void UI_THIS datalink_draw_unit(struct game_datalink *d) {
    uint8_t sl[0x40] __attribute__((aligned(4)));
    local_list_open(sl);
    const int32_t *box = rect_at(d, 0x10384);
    int32_t x = box[0] + 6, y = box[1] + 6, right = box[2] - 6;
    int entry = d->entry;
    int veh = veh_fake(entry, word(CURRENT_FACTION));
    *((uint8_t *)&game_vehs[veh] + 0x24) = 4;
    const int32_t *icon = rect_at(d, 0x10354);
    buffer_set_clip(&d->buf, icon);
    game_veh_draw(&d->buf, veh, icon[0], icon[1], 4, 0x40, 0);
    buffer_set_clip(&d->buf, (const int32_t *)((uint8_t *)&d->buf + 0x30));
    uint32_t proto = 0x9ab868 + 0x34 * entry;
    set_page_font(d);
    write_page_title(d, (const char *)at(proto));
    x += icon_width(d) + 3;
    strlist_remove_all((struct game_strlist *)sl);
    char *line = line_buf();
    line[0] = 0;
    uint32_t weapon = 0x94ae60 + 0x10 * *(uint8_t *)at(proto + 0x25);
    uint8_t mode = *(uint8_t *)at(weapon + 0xa);
    int8_t strength = *(int8_t *)at(weapon + 8);
    if (mode < 3) {
        fact_start(line, 0x81, 0x68336c);
        if (strength < 0) cat_label(line, 0xc4);
        else cat_num(line, strength);
        cat_text(line, 0x683370);
    } else {
        cat_label(line, 0x80);
        cat_text(line, 0x682e94);
        cat_text(line, 0x682820);
        if (mode >= 7 && mode <= 12) {
            cat_text(line, 0x683374);
            cat_string(line, weapon);
            cat_text(line, 0x683378);
        } else {
            // The label and separators of a weapon follow the ones already written (the line is not started again).
            cat_label(line, 0x81);
            cat_text(line, 0x682e94);
            cat_text(line, 0x682820);
            cat_text(line, 0x68337c);
            if (strength < 0) cat_label(line, 0xc4);
            else cat_num(line, strength);
            cat_text(line, 0x683380);
        }
    }
    sl_add_line(sl, line);
    int8_t armor = *(int8_t *)at(0x94f278 + 0x10 * *(uint8_t *)at(proto + 0x26) + 8);
    fact_start(line, 0x55, 0x683384);
    if (armor < 0) cat_label(line, 0xc4);
    else cat_num(line, armor);
    cat_text(line, 0x683388);
    sl_add_line(sl, line);
    uint32_t chassis = 0x94a330 + 0x90 * *(uint8_t *)at(proto + 0x24);
    chassis_speed_line(sl, chassis, 0x68338c, 0x683390);
    uint8_t cargo = *(uint8_t *)at(proto + 0x28);
    if (cargo) {
        fact_start(line, 0xd8, 0x683394);
        cat_num(line, cargo);
        cat_text(line, 0x683398);
        sl_add_line(sl, line);
    }
    if (*(uint8_t *)at(chassis + 0x49) == 2 && *(uint8_t *)at(chassis + 0x4a))
        chassis_missile_line(sl, chassis, 0x68339c, 0x6833a0);
    fact_start(line, 0x58, 0x6833a4);
    cat_num(line, cost_factor(word(CURRENT_FACTION), 1, -1) * *(uint8_t *)at(proto + 0x29));
    cat_text(line, 0x6833a8);
    sl_add_line(sl, line);
    fact_start(line, 0x3c9, 0x6833ac);
    cat_tech_link(line, *(int16_t *)at(proto + 0x32));
    cat_text(line, 0x6833b0);
    sl_add_line(sl, line);
    set_reader_look(d);
    buffer_write_strings(&d->buf, (struct str_list *)sl, x, y, right - x, 0);
    line[0] = 0;
    cat_text(line, 0x6833b4);
    cat_num(line, entry);
    part_footnote(d, line, 0x103b4);
    local_list_close(sl);
}

// ---- The page ------------------------------------------------------------------------------------------------------


// The original's draw_entry (0x42bf10): the entry the list has chosen is shown. The page of a category is drawn by a function of
// its own (the table below); before it the clip and the frames are put right and the four text viewers are hidden, after it the
// window's updated rectangles are handed to the screen. The Tech Advances page is drawn here: its title, then the report window's
// lab page for the tech, and in debug mode the entry number in a viewer.
static void draw_tech_page(struct game_datalink *d) {
    struct game_buffer *b = &d->buf;
    buffer_set_font(b, &d->font[0], NULL, NULL, NULL);
    buffer_set_text_color(b, 0xe0, -1, 1, 1);
    char *line = line_buf();
    line[0] = 0;
    strcat(line, name_of(0x94f35c + 0x2c * d->entry));
    (*game_char_upper)(line);
    buffer_write_cent_l_7(b, line, rect_at(d, 0x10364), (int)strlen(line));
    game_reportwin_reset(at(REPORTWIN));
    *(int32_t *)at(0x885f40) = 2;
    *(int32_t *)at(0x885f30) = d->entry;
    ((void(UI_THIS *)(void *))(uintptr_t)game_va(0x498b30))(at(REPORTWIN));
    line[0] = 0;
    strcat(line, text(0x6834d8));
    char num[16];
    snprintf(num, sizeof num, "%d", d->entry);
    strcat(line, num);
    if (word(0x7d3930)) {
        void *viewer = (uint8_t *)d + DL_VIEWER_D;
        game_stringbox_clear(viewer);
        game_stringlist_load((uint8_t *)d + 0x15c24, *(const char **)at(0x691b04), line, 1, 0);
        game_stringbox_add_fixup(viewer);
        UI_VCALL(void(UI_THIS *)(void *, int), viewer, VT_SHOW, 0);
    }
}

// The debug viewer (0x42beb0): in the game's debug mode (a word nothing sets in play) a section of a help file in the second text
// viewer. Nothing calls it.
static void UI_THIS datalink_debug_text(struct game_datalink *d, const char *file, const char *label) {
    if (!word(0x7d3930)) return;
    void *viewer = (uint8_t *)d + DL_VIEWER_D;
    game_stringbox_clear(viewer);
    game_stringlist_load((uint8_t *)d + 0x15c24, file, label, 1, 0);
    game_stringbox_add_fixup(viewer);
    UI_VCALL(void(UI_THIS *)(void *, int), viewer, VT_SHOW, 0);
}

// The original's own copy of the Tech page (0x430b30): the same instructions as the case draw_entry inlines, which nothing
// calls.
static void UI_THIS datalink_draw_tech(struct game_datalink *d) { draw_tech_page(d); }

// The page of each category (the list of all entries has none of its own).
static page_fn const page_ours[16] = {
    [CAT_CONCEPT] = datalink_draw_concept,
    [CAT_ADV_CONCEPT] = datalink_draw_adv_concept,
    [CAT_EFFECT] = datalink_draw_effect,
    [CAT_ABILITY] = datalink_draw_ability,
    [CAT_FACILITY] = datalink_draw_facility,
    [CAT_PROJECT] = datalink_draw_project,
    [CAT_SOCIAL] = datalink_draw_social,
    [CAT_FACTION] = datalink_draw_faction,
    [CAT_TERRAFORM] = datalink_draw_terraform,
    [CAT_UNIT] = datalink_draw_unit,
    [CAT_CHASSIS] = datalink_draw_chassis,
    [CAT_REACTOR] = datalink_draw_reactor,
    [CAT_WEAPON] = datalink_draw_weapon,
    [CAT_DEFENSE] = datalink_draw_defense,
    [CAT_TECH] = datalink_draw_tech,
};

static void draw_entry(struct game_datalink *d) {
    struct game_buffer *b = &d->buf;
    const int32_t *full = (const int32_t *)((uint8_t *)b + 0x30);
    buffer_set_clip(b, full);
    if (d->category == CAT_ALL) game_reportwin_reset(at(REPORTWIN));
    buffer_clear_links(b);
    int id = dialog_get_selected_id((struct game_dlg *)list_part(d, 2));
    int cat, entry;
    datalink_split_id(id, &cat, &entry);
    d->entry = entry;
    if (!d->list_updating) d->history_count = datalink_history_push(d->history, d->history_count, datalink_make_id(cat, entry));
    buffer_set_clip(b, rect_at(d, 0x103a4));
    const int32_t *t = rect_at(d, 0x103c4);
    int32_t r[4] = {t[0] - 0x17, t[1], t[2] - 9, t[3]};
    buffer_box_sprite(b, r, at(0x78d690));
    buffer_set_clip(b, full);
    buffer_box_sprite(b, rect_at(d, 0x10334), at(0x78d528));
    buffer_box_sprite(b, rect_at(d, 0x10364), at(FRAME_TITLE));
    hide_part((uint8_t *)d + DL_VIEWER_D);
    hide_part((uint8_t *)d + DL_VIEWER_A);
    hide_part((uint8_t *)d + 0x15c54);
    hide_part((uint8_t *)d + DL_STRINGBOX);
    if ((unsigned)cat < 16 && page_ours[cat]) page_ours[cat](d);
    graphic_win_soft_update_3(&d->win, rect_at(d, 0x103b4));
    graphic_win_soft_update_3((struct game_win *)at(MAIN_IFACE), rect_at(d, 0x10374));
}

static void UI_THIS draw_entry_hook(struct game_datalink *d) { draw_entry(d); }

// ---- Filling the list --------------------------------------------------------------------------------------------

static void add_item(struct game_datalink *d, const char *name, uint32_t separator, int id) {
    char *b = line_buf();
    datalink_item_text(b, name, text(separator), id, debug_ids());
    game_listbox_item(d->list, b, id);
}

// The title of the category, in the frame under the list: the frame, then the label in the middle of its inside; the window is
// told its rectangle has changed.
static void draw_title(struct game_datalink *d, int slot) {
    int32_t r[4];
    memcpy(r, &d->title_rect, sizeof r);
    buffer_box_sprite(&d->buf, r, at(FRAME_TITLE));
    datalink_title_inner(r, r);
    buffer_set_text_color(&d->buf, 0xe0, -1, 1, 1);
    buffer_set_font(&d->buf, &d->font[2], NULL, NULL, NULL);
    const char *t = game_label(slot / 4);
    if (t) buffer_write_cent_l_7(&d->buf, t, r, (int)strlen(t));
    graphic_win_soft_update_3(&d->win, (const int32_t *)&d->title_rect);
}

// A category whose entries are the records of a table (the original's loop counts from the first id's number minus one for the
// reactors and facilities, whose ids start at 1, so they show one record fewer than the count it compares with): an entry shows unless its "preq" word (16 or 32 bits wide) is below -1.
struct table_cat {
    int id_base;
    uint32_t table;
    uint32_t stride;
    int count;
    uint32_t check;  // where the word lies in a record
    int wide;        // 32 bits (else 16)
    uint32_t separator;
    int title;
    int strip_the;  // in English, a leading "The " is left out of the name (the secret projects)
};
static const struct table_cat chassis = {40000, 0x94a330, 0x90, 9, 0x8e, 0, 0x6832d0, TITLE_CHASSIS, 0};
static const struct table_cat reactor = {50001, 0x9527f8, 0xc, 4, 8, 0, 0x6832d4, TITLE_REACTOR, 0};
static const struct table_cat weapon = {60000, 0x94ae60, 0x10, 26, 0xc, 0, 0x6832d8, TITLE_WEAPON, 0};
static const struct table_cat defense = {70000, 0x94f278, 0x10, 14, 0xc, 0, 0x6832dc, TITLE_DEFENSE, 0};
static const struct table_cat ability = {80000, 0x9ab538, 0x1c, 29, 0x18, 0, 0x6832e0, TITLE_ABILITY, 0};
static const struct table_cat facility = {100001, 0x9a4b98, 0x30, 69, 0x14, 1, 0x6832e4, TITLE_FACILITY, 0};
static const struct table_cat project = {110070, 0x9a5888, 0x30, 64, 0x14, 1, 0x6832f0, TITLE_PROJECT, 1};

static void fill_table(struct game_datalink *d, const struct table_cat *c) {
    for (int i = 0; i < c->count; i++) {
        uint32_t rec = c->table + c->stride * i;
        int32_t v = c->wide ? word(rec + c->check) : *(int16_t *)at(rec + c->check);
        if (v < -1) continue;
        const char *name = name_of(rec);
        char stripped[128];
        if (c->strip_the && word(0x9bc054) == 0 && strncmp(name, text(0x6832e8), 4) == 0) {
            snprintf(stripped, sizeof stripped, "%s", name + 4);
            name = stripped;
        }
        add_item(d, name, c->separator, c->id_base + i);
    }
    draw_title(d, c->title);
}

static void UI_THIS datalink_fill_chassis(struct game_datalink *d) { fill_table(d, &chassis); }
static void UI_THIS datalink_fill_reactor(struct game_datalink *d) { fill_table(d, &reactor); }
static void UI_THIS datalink_fill_weapon(struct game_datalink *d) { fill_table(d, &weapon); }
static void UI_THIS datalink_fill_defense(struct game_datalink *d) { fill_table(d, &defense); }
static void UI_THIS datalink_fill_ability(struct game_datalink *d) { fill_table(d, &ability); }
static void UI_THIS datalink_fill_facility(struct game_datalink *d) { fill_table(d, &facility); }
static void UI_THIS datalink_fill_project(struct game_datalink *d) { fill_table(d, &project); }

// The units: the prototypes in use (their names lie in the records), without the fifth.
static void UI_THIS datalink_fill_unit(struct game_datalink *d) {
    uint32_t rec = 0x9ab868;
    for (int i = 0; rec < 0x9ac568; i++, rec += 0x34) {
        if (!(*(uint8_t *)at(rec + 0x30) & 1) || rec == 0x9ab938) continue;
        add_item(d, (const char *)at(rec), 0x6832cc, 30000 + i);
    }
    draw_title(d, TITLE_UNIT);
}

static void UI_THIS datalink_fill_tech(struct game_datalink *d) {
    for (int i = 0; i < 89; i++) {
        uint32_t s = 0x94f380 + 0x2c * i;
        if (word(s - 4) < -1 || word(s) < -1) continue;
        add_item(d, name_of(s - 0x24), 0x6832f4, 140000 + i);
    }
    draw_title(d, TITLE_TECH);
}

// The concepts: the lines of a help file's section, up to the first empty one, numbered from `base`.
static void fill_lines(struct game_datalink *d, uint32_t file, uint32_t label, uint32_t separator, int base, int title) {
    if (game_text_open((char *)text(file), (char *)text(label))) return;
    int i = 0;
    game_text_get();
    while (*game_text_line && strlen(*game_text_line)) {
        add_item(d, *game_text_line, separator, base + i);
        i++;
        game_text_get();
    }
    game_text_close();
    draw_title(d, title);
}

static void UI_THIS datalink_fill_concept(struct game_datalink *d) { fill_lines(d, 0x683300, 0x6832f8, 0x68330c, 0, TITLE_CONCEPT); }
static void UI_THIS datalink_fill_adv_concept(struct game_datalink *d) { fill_lines(d, 0x68331c, 0x683310, 0x683328, 10000, TITLE_ADV); }

// The social choices: four groups of a heading (not numbered in debug mode) and four choices.
static void UI_THIS datalink_fill_social(struct game_datalink *d) {
    uint32_t p = 0x94b014;
    for (int id = 0x1d4c1; id < 0x1d4d5; id += 5, p += 0xd4) {
        game_listbox_item(d->list, name_of(p - 0x14), id - 1);
        for (int k = 0; k < 4; k++) add_item(d, name_of(p + 4 * k), 0x68332c, id + k);
    }
    draw_title(d, TITLE_SOCIAL);
}

// The effects: the records' names (the fourth is left out).
static void UI_THIS datalink_fill_effect(struct game_datalink *d) {
    uint32_t rec = 0x946598;
    for (int i = 0; rec < 0x946a10; i++, rec += 0x68) {
        if (rec == 0x9466d0) continue;
        add_item(d, (const char *)at(rec), 0x683330, 130000 + i);
    }
    draw_title(d, TITLE_EFFECT);
}

// The factions: each one's two words are also put in a pair of the game's globals, and its name lies in the record.
static void UI_THIS datalink_fill_faction(struct game_datalink *d) {
    for (int i = 0; i < 7; i++) {  // (the original's loop counts from the id 150001, so 7)
        uint32_t rec = 0x9472ec + 0x59c * i;
        *(int32_t *)at(0x9bbfec) = word(rec - 4);
        *(int32_t *)at(0x9bbff0) = word(rec);
        add_item(d, (const char *)at(rec + 0x84), 0x683334, 150001 + i);
    }
    draw_title(d, TITLE_FACTION);
}

// Terraforming: for each of 20 records, the action's name (when its first word allows) and then the second's (the 16th and 17th have none).
static void UI_THIS datalink_fill_terraform(struct game_datalink *d) {
    for (int i = 0; i < 20; i++) {
        uint32_t rec = 0x691884 + 0x20 * i, names = 0x96c8ac + 12 * i;
        if (word(rec - 4) >= -1) add_item(d, name_of(names - 4), 0x683338, 90000 + i);
        if (i == 16 || i == 17) continue;
        if (word(rec) >= -1) add_item(d, name_of(names), 0x68333c, 90020 + i);
    }
    draw_title(d, TITLE_TERRAFORM);
}

// All of them in one list, then the title of the whole.
static void UI_THIS datalink_fill_all(struct game_datalink *d) {
    datalink_fill_unit(d);
    datalink_fill_chassis(d);
    datalink_fill_reactor(d);
    datalink_fill_weapon(d);
    datalink_fill_defense(d);
    datalink_fill_ability(d);
    datalink_fill_terraform(d);
    datalink_fill_concept(d);
    datalink_fill_facility(d);
    datalink_fill_project(d);
    datalink_fill_social(d);
    datalink_fill_effect(d);
    datalink_fill_tech(d);
    datalink_fill_faction(d);
    draw_title(d, TITLE_ALL);
}

// Changes the category the list shows (unless it is the one it shows already and has items, and `force` is not set).
static void UI_THIS datalink_set_cat(struct game_datalink *d, int cat, int force) {
    struct game_strlist *items = item_list(d);
    if (!force && d->category == cat && items->count != 0) return;
    if (d->category == CAT_TECH) game_reportwin_reset(at(REPORTWIN));
    d->category = cat;
    game_reportwin_reset(at(REPORTWIN));
    strlist_remove_all(items);
    *(int32_t *)((uint8_t *)items + 0x30) = 0;
    ((int32_t *)d->list)[6] = 0;  // 0x18: the first item shown
    ((int32_t *)d->list)[8] = 0;  // 0x20
    button_group_set(&d->group, cat, 0);
    int sort = 1;
    switch (cat) {
        case CAT_ALL: datalink_fill_all(d); break;
        case CAT_UNIT: datalink_fill_unit(d); break;
        case CAT_CHASSIS: datalink_fill_chassis(d); break;
        case CAT_REACTOR: datalink_fill_reactor(d); break;
        case CAT_WEAPON: datalink_fill_weapon(d); break;
        case CAT_DEFENSE: datalink_fill_defense(d); break;
        case CAT_ABILITY: datalink_fill_ability(d); break;
        case CAT_TERRAFORM: datalink_fill_terraform(d); break;
        case CAT_CONCEPT: datalink_fill_concept(d); break;
        case CAT_ADV_CONCEPT: datalink_fill_adv_concept(d); break;
        case CAT_FACILITY: datalink_fill_facility(d); break;
        case CAT_PROJECT: datalink_fill_project(d); break;
        case CAT_SOCIAL: datalink_fill_social(d); sort = 0; break;
        case CAT_EFFECT: datalink_fill_effect(d); break;
        case CAT_TECH: datalink_fill_tech(d); break;
        case CAT_FACTION: datalink_fill_faction(d); break;
        default: if (cat == CAT_SOCIAL) sort = 0; break;
    }
    if (sort) strlist_sort(items, 0);
    d->list_updating = 1;
    game_listbox_update_changes(d->list);
    d->list_updating = 0;
}

// ---- Opening ---------------------------------------------------------------------------------------------------

// Opens the Datalinks at an entry (a modal window: it answers when the window is closed).
static void UI_THIS datalink_exec(struct game_datalink *d, int kind, int id) {
    if (word(SCREEN_WIDTH) == 0x320) {
        const struct ui_rect *r = &d->stringbox_rect;
        int x = r->left + 3 + word(MARGIN) + 5, y = r->top + 3;
        game_stringbox_init((uint8_t *)d + DL_STRINGBOX, x, y, r->right - 3 - x, r->bottom - 6 - y, d, 0, -1);
        struct game_buffer *sb = (struct game_buffer *)((uint8_t *)d + DL_STRINGBOX_BUF);
        buffer_set_font(sb, &d->font[6], NULL, NULL, &d->font[8]);
        buffer_set_text_color(sb, 0x98, -1, 1, 1);
        buffer_set_text_color2(sb, 0x96, -1, 1, 1);
        buffer_set_text_color_hyper(sb, 0x96, -1, 1, 1);
    }
    d->saved_a = word(SAVED_A);
    d->saved_b = word(SAVED_B);
    d->saved_c = word(SAVED_C);
    *(int32_t *)at(SAVED_C) = word(CURRENT_FACTION);
    datalink_set_cat(d, kind, 1);
    d->entry = id;
    listbox_set_selected_id((struct game_listbox *)d->list, datalink_make_id(d->category, id));
    redraw_list(d);
    UI_VCALL(void(UI_THIS *)(void *, int, void *, void *), d, VT_SET_MODAL, 1, (void *)(uintptr_t)game_va(MODAL_FUNC), at(MAIN_IFACE));
    *(int32_t *)at(SAVED_A) = d->saved_a;
    *(int32_t *)at(SAVED_B) = d->saved_b;
    *(int32_t *)at(SAVED_C) = d->saved_c;
    game_release_iface_mode(&d->sub_vtable);
}


// ---- Construction and set-up ---------------------------------------------------------------------------------------

// Places in the object only the set-up uses: rectangles (the button rectangles are 16 bytes apart from DL_BUTTON_RECTS)
// and the embedded parts the constructor builds.
enum {
    DL_FLIC = 0xa28, DL_MODEL_BYTE = 0x15b0, DL_MODEL_LIGHT_A = 0x156c, DL_MODEL_LIGHT_B = 0x1578,
    DL_STRINGBOX_C = 0x15c54, DL_VIEWER_A_BUF = 0x10958, DL_VIEWER_D_BUF = 0x134f8, DL_STRINGBOX_C_BUF = 0x16098,
    DL_R_TEXT = 0x10334, DL_R_PICTURE = 0x10354, DL_R_HEAD = 0x10364, DL_R_VIEWER_D = 0x10374, DL_R_UPPER = 0x10384,
    DL_R_UNION = 0x103a4, DL_R_FRAME = 0x103b4, DL_R_WINDOW = 0x103c4, DL_R_LIST = 0x103e4, DL_BUTTON_RECTS = 0x103f4,
    DL_FONT_FACE = 0x691b2c, DL_CURRENT_IFACE = 0x7ae810, DL_CONSOLE = 0x9156b0, DL_CAMERA_SCALE = 0x66aa40,
    DL_PANEL_TOP = 0x7af59c, DL_PANEL_VIEWER = 0x7af5e0, DL_PANEL_LEFT = 0x7af5a0, DL_PANEL_RIGHT = 0x7af5b0,
    DL_SCREEN_HEIGHT = 0x9b7b20,
    DL_FRAME_WINDOW = 0x78d690, DL_FRAME_BOX = 0x78d5a0, DL_FRAME_BUTTON = 0x78d960,
    DL_VT_WIN = 0x66af84, DL_VT_BUF = 0x66af7c, DL_VT_IFACE = 0x66af30, DL_VT_IFACE_BASE = 0x66a6e4,
};

static struct ui_rect *rect_of(struct game_datalink *d, int off) { return (struct ui_rect *)((uint8_t *)d + off); }
static void inflate(struct ui_rect *r, int k) { r->left -= k, r->top -= k, r->right += k, r->bottom += k; }

// The constructor (a static initializer): the GraphicWin, the FLIC player, the Model, the 18 buttons, the button group,
// the list, the 11 fonts and the four StringBoxes built, the page and history cleared, the class's vtables put in and the
// category set to All (2).
static void *UI_THIS datalink_ctor(struct game_datalink *d) {
    graphic_win_ctor(&d->win);
    d->sub_vtable = (void **)(uintptr_t)game_va(DL_VT_IFACE_BASE);
    flic_ctor((struct game_flic *)((uint8_t *)d + DL_FLIC));
    model_ctor((uint8_t *)d + DL_MODEL);
    for (int i = 0; i < NBUTTONS; i++) flat_button_ctor(&d->button[i]);
    button_group_ctor(&d->group);
    listbox_ctor(d->list, 1);
    for (int i = 0; i < NFONTS; i++) font_ctor(&d->font[i]);
    stringbox_ctor((uint8_t *)d + DL_VIEWER_A);
    stringbox_ctor((uint8_t *)d + DL_VIEWER_D);
    stringbox_ctor((uint8_t *)d + DL_STRINGBOX_C);
    stringbox_ctor((uint8_t *)d + DL_STRINGBOX);
    d->entry = 0;
    d->history_count = 0;
    d->list_updating = 0;
    d->win.vtable = (void **)(uintptr_t)game_va(DL_VT_WIN);
    d->buf.vtable = (void **)(uintptr_t)game_va(DL_VT_BUF);
    d->sub_vtable = (void **)(uintptr_t)game_va(DL_VT_IFACE);
    d->category = CAT_ALL;
    return d;
}

// A button rectangle column: eight (or nine) rows 0x18 apart over a panel of the main screen, inset by 4, each 0x16
// high, from the bottom row up. `first` is the button the bottom row is for, `step` +1 or -1 the way the ids run upwards.
static void button_column(struct game_datalink *d, const int32_t *panel, int first, int step, int rows) {
    int left = panel[0] + 4, right = panel[2] - 4, bottom = panel[3] - 4;
    int top = bottom - 0x15;
    bottom += 1;
    for (int k = 0, i = first; k < rows; k++, i += step) {
        struct ui_rect *r = rect_of(d, DL_BUTTON_RECTS + 16 * i);
        r->left = left, r->top = top, r->right = right, r->bottom = bottom;
        top -= 0x18;
        bottom -= 0x18;
    }
}

// The look of a StringBox of the page: its fonts and its three text colours.
static void viewer_look(struct game_datalink *d, int buf_off, struct font *f0, struct font *f3) {
    struct game_buffer *b = (struct game_buffer *)((uint8_t *)d + buf_off);
    buffer_set_font(b, f0, NULL, NULL, f3);
    buffer_set_text_color(b, 0x98, -1, 1, 1);
    buffer_set_text_color2(b, 0x96, -1, 1, 1);
    buffer_set_text_color_hyper(b, 0x96, -1, 1, 1);
}

static void viewer_make(struct game_datalink *d, int off, const struct ui_rect *r, int inset, void *parent) {
    int x = r->left + inset, y = r->top + inset;
    stringbox_init((uint8_t *)d + off, x, y, r->right - inset - x, r->bottom - inset - y, parent, NULL, (uint32_t)-1);
}

static void button_look(struct game_datalink *d, struct game_flat_button *b) {
    buffer_set_font(&b->base.buf, &d->font[3], NULL, NULL, NULL);
    UI_VCALL(void(UI_THIS *)(void *), b, VT_REDRAW);
    UI_VCALL(void(UI_THIS *)(void *), b, VT_HIDE);
}

// init (system_init and the interface rebuild): the layout worked out for the screen's width (800 wide puts the window
// at the top, wider screens centre it 0x8a rows lower), the fonts made, the Model's camera, the window made over the
// Console and its frames drawn, the list attached, the 16 category buttons (on the main screen, in the group) and the two
// buttons of the window made, and the three StringBoxes of the page set up.
static void UI_THIS datalink_init(struct game_datalink *d) {
    struct game_buffer tmp;
    buffer_ctor(&tmp);
    d->entry = 0;
    d->history_count = 0;
    d->list_updating = 0;
    d->sub_f18 = 8;
    *(void **)at(DL_CURRENT_IFACE) = &d->sub_vtable;
    int width = word(SCREEN_WIDTH);
    int wide = width != 0x320;
    int dy = wide ? 0x8a : 0;
    int height = (wide ? 0x2e2 : 0x258) - word(DL_PANEL_TOP);
    int x0 = (width - 0x320) / 2;
    int y0 = word(DL_SCREEN_HEIGHT) - word(DL_PANEL_TOP) - height;

    *rect_of(d, DL_R_VIEWER_D) = *(const struct ui_rect *)at(DL_PANEL_VIEWER);
    d->title_rect = (struct ui_rect){0x1e, 7, 0xe6, 0x1b};
    *rect_of(d, DL_R_LIST) = (struct ui_rect){0x1e, 0x1d, 0xe6, dy + 0x143};
    *rect_of(d, DL_R_PICTURE) = (struct ui_rect){0xf8, 0x2c, 0x177, 0xab};
    *rect_of(d, DL_R_HEAD) = (struct ui_rect){0xdb, 7, 0x302, 0x22};
    int half = dy / 2;
    struct ui_rect *upper = rect_of(d, DL_R_UPPER), *lower = &d->stringbox_rect;
    *upper = (struct ui_rect){0xdb, 0x24, 0x302, half + 0xb4};
    *lower = (struct ui_rect){0xdb, half + 0xb6, 0x302, half + 0xb6 + half + 0x8d};
    int left = rect_of(d, DL_R_LIST)->right + 9;
    rect_of(d, DL_R_HEAD)->left = left;
    upper->left = left;
    lower->left = left;
    game_union_rect(&rect_of(d, DL_R_TEXT)->left, &upper->left, &lower->left);
    struct ui_rect *u = rect_of(d, DL_R_UNION);
    game_union_rect(&u->left, &upper->left, &lower->left);
    game_union_rect(&u->left, &u->left, &rect_of(d, DL_R_HEAD)->left);
    *rect_of(d, DL_R_FRAME) = *u;
    inflate(rect_of(d, DL_R_FRAME), 3);
    *u = *rect_of(d, DL_R_TEXT);
    *rect_of(d, DL_R_WINDOW) = (struct ui_rect){x0, y0, x0 + 0x340, y0 + height};
    button_column(d, at(DL_PANEL_LEFT), 7, -1, 8);
    button_column(d, at(DL_PANEL_RIGHT), 8, 1, 9);
    *rect_of(d, DL_BUTTON_RECTS + 16 * 16) = (struct ui_rect){0x98, dy + 0x14e, 0x18e, dy + 0x162};
    *rect_of(d, DL_BUTTON_RECTS + 16 * 17) = (struct ui_rect){0x192, dy + 0x14e, 0x288, dy + 0x162};

    // The fonts: the 800-wide screen has smaller ones for the page's heading, the list and the small text.
    const char *face = *(const char **)at(DL_FONT_FACE);
    struct font *f = d->font;
    font_init(&f[9], face, wide ? 14 : 12, 4);
    font_init(&f[10], face, wide ? 14 : 12, 0);
    font_init(&f[0], face, 18, 1);
    font_init(&f[2], face, 14, 1);
    font_init(&f[3], face, 14, 1);
    font_init(&f[4], face, 14, 1);
    font_init(&f[5], face, 14, 1);
    font_init(&f[6], face, 14, 0);
    font_init(&f[8], face, 14, 5);
    font_init(&f[7], face, wide ? 12 : 10, 0);
    if (!wide) f[7].first = 4;
    font_init(&f[1], face, wide ? 14 : 12, 0);

    // The Model's camera: turned by a fixed angle about one axis, the eye backed off along the view, the light straight on.
    uint8_t *model = (uint8_t *)d + DL_MODEL;
    model_reset(model);
    model[DL_MODEL_BYTE - DL_MODEL] = 0;
    float angles[3] = {0, 0, 0}, m[9], eye[3], light[3] = {0, 0, 1}, unused[3];
    uint32_t bits = 0x3f48f5c3;
    memcpy(&angles[2], &bits, 4);
    mat_from_angles(angles, m);
    m[6] = -m[6], m[7] = -m[7], m[8] = -m[8];
    float scale;
    memcpy(&scale, at(DL_CAMERA_SCALE), 4);
    eye[0] = m[6] * scale, eye[1] = m[7] * scale, eye[2] = m[8] * scale;
    model_view(model, eye, m);
    bits = 0x3f05f92d;
    float angle;
    memcpy(&angle, &bits, 4);
    model_light(model, angle, 0, 0);
    mat_apply(m, light, unused);
    memcpy(model + DL_MODEL_LIGHT_B - DL_MODEL, light, 12);
    memcpy(model + DL_MODEL_LIGHT_A - DL_MODEL, light, 12);

    // The window over the Console, and its frames.
    void *console = at(DL_CONSOLE);
    struct game_win *console_win = (struct game_win *)((uint8_t *)console + ((int32_t *)*(void **)console)[1]);
    const struct ui_rect *w = rect_of(d, DL_R_WINDOW);
    graphic_win_init(&d->win, w->left, w->top, w->right - w->left, w->bottom - w->top, NULL, 0x1000000, console_win, NULL, NULL);
    graphic_win_fill(&d->win, 9);
    struct ui_rect r = {0x17, 0, 0x309, height};
    buffer_box_sprite(&d->buf, &r.left, at(DL_FRAME_WINDOW));
    buffer_box_sprite(&d->buf, &rect_of(d, DL_R_FRAME)->left, at(DL_FRAME_BOX));
    game_union_rect(&r.left, &rect_of(d, DL_BUTTON_RECTS + 16 * 17)->left, &rect_of(d, DL_BUTTON_RECTS + 16 * 16)->left);
    inflate(&r, 3);
    buffer_box_sprite(&d->buf, &r.left, at(DL_FRAME_BOX));
    buffer_box_sprite(&d->buf, &d->title_rect.left, at(FRAME_TITLE));
    game_union_rect(&r.left, &d->title_rect.left, &rect_of(d, DL_R_LIST)->left);
    inflate(&r, 3);
    buffer_box_sprite(&d->buf, &r.left, at(DL_FRAME_BOX));
    r = *rect_of(d, DL_R_LIST);
    buffer_box_sprite(&d->buf, &r.left, at(FRAME_TITLE));
    inflate(&r, -3);

    // The list, over the list frame's inside.
    listbox_close(d->list);
    uint8_t *dlg = list_part(d, 2);
    dialog_init_6((struct game_dialog *)dlg, &r.left, NULL);
    *(int32_t *)(d->list + 8) = 1;
    *(int32_t *)(d->list + 0x2c) = 0;
    *(int32_t *)(list_part(d, 2) + 0x44) = 0;
    *(int32_t *)(list_part(d, 2) + 0xb4) = 0;
    dialog_set_font((struct game_dialog *)list_part(d, 2), &d->font[1], 0, 0);
    UI_VCALL(void(UI_THIS *)(void *, void *, int, int, int), list_part(d, 2), 4, d, r.left, r.top, 0x1000020);
    button_group_init(&d->group, 0, 0);

    // The 16 category buttons, on the main screen, each named by its category's title.
    for (int i = 0; i < 16; i++) {
        struct game_flat_button *b = &d->button[i];
        const struct ui_rect *br = rect_of(d, DL_BUTTON_RECTS + 16 * i);
        const char *name = game_label((TITLE_CONCEPT + 4 * i) / 4);
        base_button_init(&b->base, name, i, br->left, br->top, br->right - br->left, br->bottom - br->top, at(MAIN_IFACE), 0);
        for (int k = 0; k < 3; k++) b->frame[k] = at(DL_FRAME_BUTTON + 0x28 * k);
        button_look(d, b);
        button_group_add(&d->group, &b->base);
    }
    // The window's two buttons (ids 17 and 16), named by labels in capitals.
    static const struct { int button, label; } extra[2] = {{17, 0x27}, {16, 0x298}};
    for (int k = 0; k < 2; k++) {
        struct game_flat_button *b = &d->button[extra[k].button];
        const struct ui_rect *br = rect_of(d, DL_BUTTON_RECTS + 16 * extra[k].button);
        line_buf()[0] = 0;
        strcat(line_buf(), game_label(extra[k].label));
        (*game_char_upper)(line_buf());
        base_button_init(&b->base, line_buf(), extra[k].button, br->left, br->top, br->right - br->left, br->bottom - br->top, &d->win, 0);
        button_look(d, b);
    }

    // The StringBoxes: the one under the main screen's viewer panel, the page's text and its lower part.
    viewer_make(d, DL_VIEWER_D, rect_of(d, DL_R_VIEWER_D), 3, at(MAIN_IFACE));
    viewer_look(d, DL_VIEWER_D_BUF, &f[7], NULL);
    viewer_make(d, DL_VIEWER_A, rect_of(d, DL_R_TEXT), 3, d);
    viewer_look(d, DL_VIEWER_A_BUF, &f[5], &f[8]);
    viewer_make(d, DL_STRINGBOX_C, lower, 6, d);
    viewer_look(d, DL_STRINGBOX_C_BUF, &f[5], &f[8]);
    buffer_dtor(&tmp);
}

// ---- Hooks -------------------------------------------------------------------------------------------------------

static const struct hook datalink_hooks[] = {
    UI_HOOK(0x42a100, datalink_on_dialog_back_draw, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // push; mov; mov
    UI_HOOK(0x42a150, datalink_on_item_back_draw, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x55, 0x14),  // push; mov; push; mov
    UI_HOOK(0x42a260, datalink_goto, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // push; mov; mov
    UI_HOOK(0x42a2c0, datalink_set_cat, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),  // push; mov; mov
    UI_HOOK(0x42a4f0, datalink_fill_all, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),  // push; mov; sub
    UI_HOOK(0x42a630, datalink_fill_unit, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),  // push; mov; sub
    UI_HOOK(0x42a790, datalink_fill_chassis, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),  // push; mov; sub
    UI_HOOK(0x42a900, datalink_fill_reactor, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),  // push; mov; sub
    UI_HOOK(0x42aa60, datalink_fill_weapon, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),  // push; mov; sub
    UI_HOOK(0x42abc0, datalink_fill_defense, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),  // push; mov; sub
    UI_HOOK(0x42ad20, datalink_fill_ability, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),  // push; mov; sub
    UI_HOOK(0x42ae80, datalink_fill_facility, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),  // push; mov; sub
    UI_HOOK(0x42afe0, datalink_fill_project, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x64, 0x01, 0x00, 0x00),  // push; mov; sub
    UI_HOOK(0x42b190, datalink_fill_tech, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x64),  // push; mov; sub
    UI_HOOK(0x42b300, datalink_fill_concept, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),  // push; mov; sub
    UI_HOOK(0x42b490, datalink_fill_adv_concept, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),  // push; mov; sub
    UI_HOOK(0x42b630, datalink_fill_social, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x6c),  // push; mov; sub
    UI_HOOK(0x42b7e0, datalink_fill_effect, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),  // push; mov; sub
    UI_HOOK(0x42b940, datalink_fill_faction, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),  // push; mov; sub
    UI_HOOK(0x42bab0, datalink_fill_terraform, 0x55, 0x8b, 0xec, 0x81, 0xec, 0xb8, 0x00, 0x00, 0x00),  // push; mov; sub
    UI_HOOK(0x42bcc0, datalink_set_index, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),  // push; mov; push; mov
    UI_HOOK_CALL(0x42bd40, datalink_show, 0x56, 0x8b, 0xf1, 0xe8, 0x48, 0xc1, 0x1c, 0x00),  // push; mov; call
    UI_HOOK(0x42a040, datalink_parse_id, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x08),  // push; mov; mov
    UI_HOOK(0x42a080, datalink_construct_id, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // push; mov; mov
    UI_HOOK(0x431dc0, datalink_on_link_clicked, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),  // push; mov; mov
    UI_HOOK(0x431e70, datalink_on_redraw, 0x56, 0x8b, 0xf1, 0x68, 0x94, 0xec, 0x7a, 0x00),  // push; mov; push
    UI_HOOK(0x431ec0, datalink_on_button_clicked, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),  // push; mov; push; mov
    UI_HOOK(0x432010, datalink_on_button_passover, 0x55, 0x8b, 0xec, 0x83, 0xb9, 0xdc, 0x29, 0x00, 0x00, 0x0e),  // push; mov; cmp
    UI_HOOK(0x432040, datalink_on_selected, 0x8b, 0x81, 0x38, 0x2a, 0x00, 0x00),  // mov
    UI_HOOK(0x432060, datalink_on_status, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // push; mov; mov
    UI_HOOK(0x432210, datalink_on_iface_group_clicked, 0x55, 0x8b, 0xec, 0x53, 0x56),  // push; mov; push; push
    UI_HOOK(0x42bf10, draw_entry_hook, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x64),  // push; mov; sub
    UI_HOOK(0x429180, datalink_exec, 0x55, 0x8b, 0xec, 0xa1, 0x1c, 0x7b, 0x9b, 0x00),  // push; mov; mov
    UI_HOOK(0x428fc0, datalink_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x6f, 0x35, 0x65, 0x00),  // push; mov; push -1; push handler
    UI_HOOK(0x429300, datalink_init, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x84, 0x35, 0x65, 0x00),
    UI_HOOK(0x431fc0, datalink_on_key_click, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),  // push; mov; mov
    // The pages: only the original's draw_entry calls them (and nothing the Tech page's own copy), so these run only if
    // something else reaches them.
    UI_HOOK(0x42c2e0, datalink_draw_concept, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // push; mov; mov fs
    UI_HOOK(0x42c650, datalink_draw_adv_concept, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x42ee30, datalink_draw_ability, 0x55, 0x8b, 0xec, 0x6a, 0xff),  // push; mov; push -1
    UI_HOOK(0x42f490, datalink_draw_facility, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x42fad0, datalink_draw_project, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x430090, datalink_draw_social, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x430770, datalink_draw_effect, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x430b30, datalink_draw_tech, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x50),  // push; mov; sub
    UI_HOOK(0x430c80, datalink_draw_faction, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x431180, datalink_draw_terraform, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x42c9c0, datalink_draw_unit, 0x55, 0x8b, 0xec, 0x6a, 0xff),  // push; mov; push -1
    UI_HOOK(0x42d610, datalink_draw_chassis, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    UI_HOOK(0x42def0, datalink_draw_reactor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    UI_HOOK(0x42e2e0, datalink_draw_weapon, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    UI_HOOK(0x42e8e0, datalink_draw_defense, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    // Nothing in the original's image calls make_id, parse_text_id, close, remember, back or the debug viewer (no
    // call site, no data word holds their address: the callers' bodies inline the same logic), and hide sits in the
    // vtable but every path that hides the window calls the base Win::hide directly; no scene can reach them.
    // uirec.c's sweep checks each against recorders of the calls it makes.
    UI_HOOK(0x42a020, datalink_make_id_fn, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // push; mov; mov
    UI_HOOK(0x42a0b0, datalink_parse_text_id, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // push; mov; mov
    UI_HOOK(0x42bd20, datalink_close, 0x33, 0xc0, 0x89, 0x81, 0xe0, 0x29, 0x00, 0x00),  // xor; mov
    UI_HOOK_CALL(0x42bd60, datalink_hide, 0x56, 0x8b, 0xf1, 0xe8, 0x28, 0xc1, 0x1c, 0x00),  // push; mov; call
    UI_HOOK(0x42bd80, datalink_remember, 0x55, 0x8b, 0xec, 0x8b, 0x81, 0x38, 0x2a, 0x00, 0x00),  // push; mov; mov
    UI_HOOK(0x42be00, datalink_back, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x34, 0x2a, 0x00, 0x00),  // push; mov; mov
    UI_HOOK(0x42beb0, datalink_debug_text, 0x55, 0x8b, 0xec, 0xa1, 0x30, 0x39, 0x7d, 0x00),  // push; mov; mov eax, [debug]
};


struct hook_module datalink_module = {"datalink", datalink_hooks, UI_HOOK_COUNT(datalink_hooks), NULL, NULL, -1};
