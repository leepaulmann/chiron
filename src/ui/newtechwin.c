// The "new technology discovered" window, the game's NewTechWin. The window is one global object (0x811e40) built by a static
// initializer and destroyed by an atexit handler. Outside the class it is reached from tech_advance (which calls exec, held in
// shadow mode by quiet.c because the window allocates), and help_tech_info is handed `info` as the callback that adds a line
// of a tech's help to one of the four text panes.
//
// What the window shows: the name of the tech the faction has just learned, over a picture of its category's icon drawn in the
// colour of the category; four captions, and under each a pane (a StringBox with links) the tech's help is put in. A link in a
// pane closes the window and is remembered (0x686960) so that exec opens the Datalinks on it. The two buttons choose which of
// two lists the lowest pane shows (the tech's short help, or its long one, read from the help files by the label "TECH" and
// the tech's number).
//
// Rebuilt from the original (see "Rebuilding a screen" in CLAUDE.md): the whole class is here, as one hook module, with `exec`
// (the layout, the panes and buttons, the voice that reads the tech out and the modal loop, which sends a clicked link to the
// Datalinks and comes back). The destructor and the two deleting destructors are hooked too, but the game reaches them only when
// it exits (an atexit handler), which the scenes never do (they end by a kill): they are checked by reading, not by a scene.
// CHIRON_SKIP=newtechwin gives all of them back. The object keeps the original's layout, the toolkit is called directly, and what
// it draws, in what order, and what it writes are the original's.
//
// Differences from the original that can't be seen: the exception frames are not reproduced; the original's "is it a window"
// test of the Buffer's address in the redraw (a constant that is never null) is left out. Differences from OpenSMACX/Thinker:
// they have none of these functions' bodies.
#include "newtechwin.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/buffer.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/game.h"
#include "../engine/scroll.h"
#include "../engine/sprite.h"
#include "../engine/tech.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- Pure parts ------------------------------------------------------------------------------------------

void newtechwin_name_rect(struct ui_rect *out, const struct ui_rect *tech, int line_h) {
    *out = (struct ui_rect){tech->left + 3, tech->top + 3, tech->right - 3, tech->top + 3 + line_h};
}

void newtechwin_picture_box(struct ui_rect *out, const struct ui_rect *tech, int line_h) {
    *out = (struct ui_rect){tech->left, tech->top + line_h + 3, tech->right, tech->bottom - 3};
}

void newtechwin_picture_origin(const struct ui_rect *box, int *x, int *y) {
    *x = box->left + ((box->right - box->left) - 0xa0) / 2;
    *y = box->top + ((box->bottom - box->top) - 0xa0) / 2;
}

void newtechwin_grow(struct ui_rect *out, const struct ui_rect *in, int by) {
    *out = (struct ui_rect){in->left - by, in->top - by, in->right + by, in->bottom + by};
}

void newtechwin_layout(struct ui_rect r[NT_RECT_COUNT]) {
    r[NT_RECT_WINDOW] = (struct ui_rect){0, 0, 0x226, 0x258};
    int a = r[0].left + 12, t = r[0].top + 12, right = r[0].right - 12, bottom = r[0].bottom - 12;
    int x1 = right - 3, y1 = bottom - 3;
    r[NT_RECT_BUTTONS] = (struct ui_rect){a + 3, y1 - 20, x1, y1};
    r[NT_RECT_FRAME] = (struct ui_rect){a, t, right, r[NT_RECT_BUTTONS].top - 7};
    int below = r[NT_RECT_FRAME].bottom - 3;
    r[NT_RECT_TITLE] = (struct ui_rect){a + 3, t + 3, x1, t + 3 + 0x17};
    int top = r[NT_RECT_TITLE].bottom + 3;
    r[NT_RECT_TECH] = (struct ui_rect){a + 3, top, x1, top + 0xd9};
    top = r[NT_RECT_TECH].bottom + 3;
    r[NT_RECT_HEAD_1] = (struct ui_rect){a + 3, top, x1, top + 0x14};
    top = r[NT_RECT_HEAD_1].bottom + 3;
    r[NT_RECT_LABEL_A] = (struct ui_rect){a + 3, top, x1, top + 0x4c};
    top = r[NT_RECT_LABEL_A].bottom + 3;
    r[NT_RECT_HEAD_3] = (struct ui_rect){a + 3, top, x1, top + 0x14};
    top = r[NT_RECT_HEAD_3].bottom + 3;
    r[NT_RECT_LABEL_C] = (struct ui_rect){a + 3, top, x1, top + 0x4c};
    top = r[NT_RECT_LABEL_C].bottom + 3;
    r[NT_RECT_PICTURE] = (struct ui_rect){a + 3, top, x1, below};
    // The left and right halves: each pair is cut at the middle of the first caption.
    int width = r[NT_RECT_HEAD_1].right - r[NT_RECT_HEAD_1].left + 3;
    int mid = width / 2 + r[NT_RECT_HEAD_1].left - 3;
    r[NT_RECT_HEAD_2] = r[NT_RECT_HEAD_1];
    r[NT_RECT_HEAD_1].right = mid;
    r[NT_RECT_HEAD_2].left = mid + 3;
    r[NT_RECT_LABEL_B] = r[NT_RECT_LABEL_A];
    r[NT_RECT_LABEL_A].right = mid;
    r[NT_RECT_LABEL_B].left = mid + 3;
    r[NT_RECT_HEAD_4] = r[NT_RECT_HEAD_3];
    r[NT_RECT_HEAD_3].right = mid;
    r[NT_RECT_HEAD_4].left = mid + 3;
    r[NT_RECT_LABEL_D] = r[NT_RECT_LABEL_C];
    r[NT_RECT_LABEL_C].right = mid;
    r[NT_RECT_LABEL_D].left = mid + 3;
    // The two buttons that choose the list, in the frame's lower right corner (0x1c wide, 0x1f apart).
    int u = r[NT_RECT_FRAME].bottom - 6, v = r[NT_RECT_FRAME].right - 6;
    int button_top = u - 0x22;
    r[16] = (struct ui_rect){v - 0x1c, button_top, v, u};
    r[15] = (struct ui_rect){v - 0x1c - 0x1f, button_top, v - 0x1f, u};
    r[NT_RECT_MAIN] = r[NT_RECT_PICTURE];
    r[NT_RECT_MAIN].right = r[15].left - 4;
}

void newtechwin_pane_box(struct ui_rect *out, const struct ui_rect *in) {
    *out = (struct ui_rect){in->left + 4, in->top + 4, in->right - 4, in->bottom - 4};
}

void newtechwin_help_box(struct ui_rect *out, const struct ui_rect *in) {
    *out = (struct ui_rect){in->left + 3, in->top + 3, in->right - 3, in->bottom - 3};
}

void newtechwin_link_split(int link, int *kind, int *id) {
    *kind = link / 10000;
    *id = link - *kind * 10000;
}

// ---- The object -------------------------------------------------------------------------------------------

enum { NEWTECHWIN_BASE = 0x811e40, PANES = 4, BUTTONS = 3, PANE_SIZE = 0x2ba0, PANE_LIST = 0x2b70 };

struct game_newtechwin {
    struct game_win win;     // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;  // 0x444
    GAME_PAD(0x9cc, 0xa14);
    struct ui_rect r[NT_RECT_COUNT];  // 0xa14: the window's rectangles (see newtechwin.h)
    int32_t tech;                     // 0xb24: the tech shown
    int32_t flag;                     // 0xb28: positive when the faction found the tech itself (selects the heading)
    struct game_flat_button button[BUTTONS];  // 0xb2c: the buttons (exec makes the first two)
    struct game_button_group group;           // 0x2d10: the two buttons that choose the lowest pane's list
    uint8_t pane[PANES][PANE_SIZE];           // 0x2da4: the four text panes (StringBoxes)
    uint8_t help[PANE_SIZE];                  // 0xdc24: a fifth StringBox, the one the long help is read into
};
GAME_AT(struct game_newtechwin, r, 0xa14);
GAME_AT(struct game_newtechwin, tech, 0xb24);
GAME_AT(struct game_newtechwin, flag, 0xb28);
GAME_AT(struct game_newtechwin, button, 0xb2c);
GAME_AT(struct game_newtechwin, group, 0x2d10);
GAME_AT(struct game_newtechwin, pane, 0x2da4);
GAME_AT(struct game_newtechwin, help, 0xdc24);
_Static_assert(sizeof(struct game_newtechwin) == 0x107c4, "layout of the game's NewTechWin");

// The vtables the constructor sets: the window's and the Buffer's.
enum { VTABLE_WIN = 0x66ce5c, VTABLE_BUF = 0x66ce54 };
enum { VT_RELEASE_MODAL = 0xe8 };

// The game's data it reads, by address.
enum {
    MULTIPLAYER = 0x93f660,  // non-zero in a network game
    LINK_TARGET = 0x686960,  // the id of a link clicked (-1 when none)
    PANE_NOW = 0x686964,     // the pane help_tech_info is filling
    HELP_FILE = 0x691b04,    // the file the short help is read from (a pointer)
    S_TECH_A = 0x686968, S_TECH_B = 0x686970, S_LONG_FILE = 0x686978,  // "TECH", "TECH", "techlongs"
    S_FIRST = 0x682820,      // the text put before the number a faction's record gives for the tech 0x58 line
    FRAME_PLAIN = 0x6846b0, FRAME_A = 0x78d5a0, FRAME_B = 0x78d528, FRAME_C = 0x78d618,
    FACTION_COUNT_AT = 0x368,  // the word of a faction's record that line reads
    TECH_SPECIAL = 0x58,
    COLOR_TEXT = 0xe1,
};
// The labels (labels.txt entries): the heading by `flag`, and the four captions.
enum { L_HEAD_NO = 0x21d, L_HEAD_YES = 0x21e, L_CAPTION_1 = 0x44, L_CAPTION_2 = 0x4c, L_CAPTION_3 = 0x3bc, L_CAPTION_4 = 0x3bd };

static char *text(uint32_t addr) { return game_at(addr); }
static struct game_box_frame *frame(uint32_t addr) { return game_at(addr); }
static void cat(const char *s) { strcat(game_str_buffer, s); }
static void release_modal(struct game_newtechwin *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_RELEASE_MODAL); }

// ---- Construction ------------------------------------------------------------------------------------------

static void *UI_THIS newtechwin_ctor(struct game_newtechwin *w) {
    graphic_win_ctor(&w->win);
    for (int i = 0; i < BUTTONS; i++) flat_button_ctor(&w->button[i]);
    button_group_ctor(&w->group);
    for (int i = 0; i < PANES; i++) stringbox_ctor(w->pane[i]);
    stringbox_ctor(w->help);
    w->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    w->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    return w;
}

static void UI_THIS newtechwin_dtor(struct game_newtechwin *w) {
    stringbox_dtor(w->help);
    for (int i = PANES - 1; i >= 0; i--) stringbox_dtor(w->pane[i]);
    button_group_close(&w->group);
    for (int i = BUTTONS - 1; i >= 0; i--) flat_button_dtor(&w->button[i]);
    graphic_win_dtor(&w->win);
}

static void *UI_THIS newtechwin_scalar_dtor(struct game_newtechwin *w, int flags) {
    newtechwin_dtor(w);
    if (flags & 1) game_free(w);
    return w;
}

// The Buffer's deleting destructor: the Buffer is the window's second part.
static void *UI_THIS newtechwin_operator_delete(struct game_buffer *buf, int flags) {
    return newtechwin_scalar_dtor((struct game_newtechwin *)((uint8_t *)buf - offsetof(struct game_newtechwin, buf)), flags);
}

// ---- Callbacks ---------------------------------------------------------------------------------------------

// A link in a pane was clicked: outside a network game, with a link's text, the number in it is kept and the window made to
// close (exec reads it on its way out). Answers 0 when it took the click, else 1.
static int UI_THIS newtechwin_on_link_clicked(struct game_newtechwin *w, int unused, const char *link) {
    (void)unused;
    if (!*(int32_t *)game_at(MULTIPLAYER) && link) {
        *(int32_t *)game_at(LINK_TARGET) = game_atoi(link);
        release_modal(w);
        return 0;
    }
    return 1;
}

// help_tech_info's callback: a line of help goes into the pane being filled.
static void UI_CDECL newtechwin_info(const char *line) {
    int32_t pane = *(int32_t *)game_at(PANE_NOW);
    game_stringbox_add_special((uint8_t *)game_at(NEWTECHWIN_BASE + offsetof(struct game_newtechwin, pane)) + (size_t)PANE_SIZE * pane, line);
}

// ---- Drawing -----------------------------------------------------------------------------------------------

// A caption: its box and its label in capitals.
static void caption(struct game_newtechwin *w, int rect, int label) {
    struct game_buffer *b = &w->buf;
    buffer_box_sprite(b, (const int32_t *)&w->r[rect], frame(FRAME_C));
    game_str_buffer[0] = 0;
    cat(game_label(label));
    (*game_char_upper)(game_str_buffer);
    buffer_write_cent_l_7(b, game_str_buffer, (const int32_t *)&w->r[rect], (int)strlen(game_str_buffer));
}

// The window is drawn: the frames, the heading, the four captions, the tech's name in the colour of its category, and the
// category's picture. The panes and buttons are windows of their own and draw themselves.
static void UI_THIS newtechwin_on_redraw(struct game_newtechwin *w) {
    int faction = *game_current_faction;
    struct game_buffer *b = &w->buf;
    buffer_clear_links(b);
    struct ui_rect r = {b->full[0], b->full[1], b->full[2], b->full[3]};
    buffer_box_sprite(b, (const int32_t *)&r, frame(FRAME_PLAIN));
    buffer_box_sprite(b, (const int32_t *)&w->r[NT_RECT_FRAME], frame(FRAME_A));
    newtechwin_grow(&r, &w->r[NT_RECT_BUTTONS], 3);
    buffer_box_sprite(b, (const int32_t *)&r, frame(FRAME_A));
    buffer_set_font(b, game_find_font(0x10, 1), NULL, NULL, NULL);
    buffer_set_text_color(b, COLOR_TEXT, -1, 1, 1);
    buffer_box_sprite(b, (const int32_t *)&w->r[NT_RECT_TITLE], frame(FRAME_B));
    game_str_buffer[0] = 0;
    cat(game_label(w->flag > 0 ? L_HEAD_YES : L_HEAD_NO));
    (*game_char_upper)(game_str_buffer);
    buffer_write_cent_l_7(b, game_str_buffer, (const int32_t *)&w->r[NT_RECT_TITLE], (int)strlen(game_str_buffer));
    caption(w, NT_RECT_HEAD_1, L_CAPTION_1);
    caption(w, NT_RECT_HEAD_2, L_CAPTION_2);
    caption(w, NT_RECT_HEAD_3, L_CAPTION_3);
    caption(w, NT_RECT_HEAD_4, L_CAPTION_4);
    for (int i = NT_RECT_LABEL_A; i <= NT_RECT_LABEL_D; i++) buffer_box_sprite(b, (const int32_t *)&w->r[i], frame(FRAME_B));
    buffer_box_sprite(b, (const int32_t *)&w->r[NT_RECT_TECH], frame(FRAME_B));
    buffer_set_font(b, game_find_font(0x28, 0), NULL, NULL, NULL);
    buffer_set_text_color(b, game_mandate_color(tech_category(w->tech)), -1, 1, 1);
    struct ui_rect *tb = &w->r[NT_RECT_TECH];
    int lh = buffer_text_line_height(b);
    newtechwin_name_rect(&r, tb, lh);
    game_str_buffer[0] = 0;
    game_say_tech(game_str_buffer, w->tech, 0);
    if (w->tech == TECH_SPECIAL) {
        char number[20];
        cat(text(S_FIRST));
        snprintf(number, sizeof number, "%d", *(int32_t *)((uint8_t *)&game_factions[faction] + FACTION_COUNT_AT));
        cat(number);
    }
    buffer_write_cent_l_7(b, game_str_buffer, (const int32_t *)&r, (int)strlen(game_str_buffer));
    lh = buffer_text_line_height(b);
    struct ui_rect box;
    newtechwin_picture_box(&box, tb, lh);
    int x, y;
    newtechwin_picture_origin(&box, &x, &y);
    struct game_sprite *icon = (struct game_sprite *)(game_tech_sprites + (size_t)w->tech * sizeof(struct game_sprite));
    sprite_draw_mono(icon, b, icon->key, x, y, game_mandate_color(tech_category(w->tech)), 0xa0, 0xd7);
    buffer_box_sprite(b, (const int32_t *)&w->r[NT_RECT_PICTURE], frame(FRAME_B));
}

// ---- The mouse and the keys --------------------------------------------------------------------------------

// Any button closes the window.
static void UI_THIS newtechwin_on_button_clicked(struct game_newtechwin *w, int id) {
    (void)id;
    release_modal(w);
}

// The window ignores a click on itself, and a key (which it leaves to the game's own handling by answering 1).
static void UI_THIS newtechwin_on_left_click(struct game_newtechwin *w, int x, int y) { (void)w, (void)x, (void)y; }
static int UI_THIS newtechwin_on_key_click(struct game_newtechwin *w, int key, int mods) {
    (void)w, (void)key, (void)mods;
    return 1;
}

// The group of buttons chose a list: button 1 shows the tech's short help (read from the game's help file by the label
// "TECH" and the tech's number), button 2 its long one (from the file of long help). The pane is cleared and filled again.
static void UI_THIS newtechwin_on_group_clicked(struct game_newtechwin *w, int unused, int id) {
    (void)unused;
    if (id != 1 && id != 2) return;
    char number[20];
    game_str_buffer[0] = 0;
    cat(text(id == 1 ? S_TECH_A : S_TECH_B));
    snprintf(number, sizeof number, "%d", w->tech);
    cat(number);
    game_stringbox_clear(w->help);
    const char *file = id == 1 ? *(const char **)game_at(HELP_FILE) : text(S_LONG_FILE);
    game_stringlist_load(w->help + PANE_LIST, file, game_str_buffer, 1, 0);
    game_stringbox_add_fixup(w->help);
}


// ---- Running the window ------------------------------------------------------------------------------------

enum {
    VT_SHOW = 0x4, VT_HIDE = 0x8, VT_SET_MODAL = 0xe4, VT_REDRAW = 0xf8,
    WAVE_TECH_A = 0x686984, WAVE_DIR = 0x68698c, WAVE_EXT = 0x686998,  // "TECH", "voices\\tech", ".mp3"
    OPTIONS = 0x9a6494,      // the game's option bits: 0x4000 voices on, 0x20000 the voice is faded out at the end
    VOICE_FACTIONS = 0x9a64e8,  // a bit per faction the voice is for
    SOUND = 0x90d978, DATALINKS = 0x703ea0, FONT_BUTTON = 0x7cfe8c,
    L_OK = 0x65,
};

static void show(void *w) { UI_VCALL(void(UI_THIS *)(void *, int), w, VT_SHOW, 0); }
static void hide(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_HIDE); }
static void redraw(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_REDRAW); }
static struct game_buffer *buf_of(void *box) { return (struct game_buffer *)((uint8_t *)box + 0x444); }

// A StringBox with its fonts (the size, then the four looks, the last a given one: the original's nesting of four calls) and its
// colour, made in a box inside the window.
static void make_box(struct game_newtechwin *w, uint8_t *box, const struct ui_rect *r, int size, int last_look, int color) {
    game_stringbox_init(box, r->left, r->top, r->right - r->left, r->bottom - r->top, w, 0, -1);
    struct game_buffer *b = buf_of(box);
    void *f3 = last_look >= 0 ? game_find_font(size, last_look) : NULL;
    void *f2 = game_find_font(size, 2);
    void *f1 = game_find_font(size, 1);
    void *f0 = game_find_font(size, 0);
    buffer_set_font(b, f0, f1, f2, f3);
    buffer_set_text_color(b, color, -1, 1, 1);
}

static void make_button(struct game_flat_button *b, const char *name, int id, const struct ui_rect *r, struct game_newtechwin *w) {
    game_base_button_init(b, name, id, r->left, r->top, r->right - r->left, r->bottom - r->top, w, 0);
}

// Opens the window for a tech (and whether the faction found it itself), runs it, and closes it. A link that was clicked in a pane
// makes the window close and the Datalinks open on it, after which the window comes back until it is closed by a button.
static void UI_THIS newtechwin_exec(struct game_newtechwin *w, int tech, int flag) {
    w->flag = flag;
    w->tech = tech;
    newtechwin_layout(w->r);
    graphic_win_init(&w->win, w->r[0].left, w->r[0].top, w->r[0].right - w->r[0].left, w->r[0].bottom - w->r[0].top, NULL, 0x5000000, NULL, NULL,
                     NULL);
    graphic_win_fill(&w->win, 9);
    w->win.title_h = 0x1a;
    win_center(&w->win);

    // The four panes, each a StringBox that help_tech_info fills.
    struct ui_rect pane_r[PANES] = {w->r[NT_RECT_LABEL_A], w->r[NT_RECT_LABEL_B], w->r[NT_RECT_LABEL_C], w->r[NT_RECT_LABEL_D]};
    for (int i = 0; i < PANES; i++) {
        struct ui_rect box;
        newtechwin_pane_box(&box, &pane_r[i]);
        int look = *(int32_t *)game_at(MULTIPLAYER) ? 2 : 3;
        make_box(w, w->pane[i], &box, 0xe, look, 0xe1);
        *(int32_t *)game_at(PANE_NOW) = i;
        game_help_tech_info(newtechwin_info, w->tech, *game_current_faction, i);
        show(w->pane[i]);
    }

    // The long help's box, its fonts one smaller and its colour another; the short help is read into it.
    struct ui_rect help_r;
    newtechwin_help_box(&help_r, &w->r[NT_RECT_MAIN]);
    game_stringbox_init(w->help, help_r.left, help_r.top, help_r.right - help_r.left, help_r.bottom - help_r.top, w, 0, -1);
    {
        struct game_buffer *b = buf_of(w->help);
        void *f2 = game_find_font(0xc, 2);
        void *f1 = game_find_font(0xc, 1);
        void *f0 = game_find_font(0xc, 0);
        buffer_set_font(b, f0, f1, f2, NULL);
        buffer_set_text_color(b, 0x98, -1, 1, 1);
    }
    game_str_buffer[0] = 0;
    cat(text(WAVE_TECH_A));
    {
        char number[20];
        snprintf(number, sizeof number, "%d", w->tech);
        cat(number);
    }
    game_stringlist_load(w->help + PANE_LIST, *(const char **)game_at(HELP_FILE), game_str_buffer, 1, 0);
    game_stringbox_add_fixup(w->help);
    show(w->help);

    // The button that closes the window (named OK), and the two that choose the list.
    const char *ok = game_label(L_OK);
    struct game_flat_button *b0 = &w->button[0];
    make_button(b0, ok, -1, &w->r[NT_RECT_BUTTONS], w);
    b0->frame[0] = game_at(0x78d960);
    b0->frame[1] = game_at(0x78d988);
    b0->frame[2] = game_at(0x78d9b0);
    buffer_set_font(&b0->base.buf, game_at(FONT_BUTTON), NULL, NULL, NULL);
    redraw(b0);
    redraw(b0);
    button_group_init(&w->group, 0, 0);

    struct game_flat_button *b1 = &w->button[1], *b2 = &w->button[2];
    make_button(b1, NULL, 1, &w->r[15], w);
    b1->pic[0] = game_at(0x822610);
    b1->pic[1] = game_at(0x82263c);
    b1->pic[2] = game_at(0x822668);
    redraw(b1);
    make_button(b2, NULL, 2, &w->r[16], w);
    b2->pic[0] = game_at(0x822694);
    b2->pic[1] = game_at(0x8226c0);
    b2->pic[2] = game_at(0x8226ec);
    redraw(b2);
    button_group_add(&w->group, &b1->base);
    button_group_add(&w->group, &b2->base);
    button_group_set(&w->group, 1, 1);
    show(w);
    game_do_all_draws();

    // The voice that reads the tech out, if the options have it on for this faction.
    game_str_buffer[0] = 0;
    cat(text(WAVE_DIR));
    {
        char number[20];
        snprintf(number, sizeof number, "%d", w->tech);
        cat(number);
    }
    cat(text(WAVE_EXT));
    int options = *(int32_t *)game_at(OPTIONS);
    if ((options & 0x4000) && (((1u << (*game_current_faction & 31)) & *(uint8_t *)game_at(VOICE_FACTIONS)) != 0)) {
        game_wave_unload(game_wave);
        game_wave_load(game_wave, game_str_buffer);
        game_wave_set_volume(game_wave, game_sound_channel_get(game_at(SOUND), 0));
        game_wave_play(game_wave);
    }

    // The modal loop: the window is run until it is released; a link clicked sends it to the Datalinks and back.
    for (;;) {
        UI_VCALL(void(UI_THIS *)(void *, int, int, int), w, VT_SET_MODAL, 1, 0, 0);
        hide(w);
        game_do_all_draws();
        int link = *(int32_t *)game_at(LINK_TARGET);
        if (link == -1) break;
        int kind, id;
        newtechwin_link_split(link, &kind, &id);
        game_datalink_exec(game_at(DATALINKS), kind, id);
        *(int32_t *)game_at(LINK_TARGET) = -1;
    }
    options = *(int32_t *)game_at(OPTIONS);
    if ((options & 0x4000) && (options & 0x20000)) game_sound_fade(game_wave, 0x7d0);
    graphic_win_close(&w->win);
    game_do_all_draws();
}

// ---- Hooks -------------------------------------------------------------------------------------------------

static const struct hook newtechwin_hooks[] = {
    UI_HOOK(0x4838e0, newtechwin_on_link_clicked, 0x55, 0x8b, 0xec, 0xa1, 0x60, 0xf6, 0x93, 0x00),  // push ebp; mov ebp, esp; mov eax, [MultiplayerActive]
    UI_HOOK(0x483920, newtechwin_info, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // push ebp; mov ebp, esp; mov eax, [ebp+8]
    UI_HOOK(0x483950, newtechwin_on_redraw, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x68),  // push ebp; mov ebp, esp; sub esp, 0x68
    UI_HOOK(0x483e80, newtechwin_on_button_clicked, 0x8b, 0x01, 0xff, 0x90, 0xe8, 0x00, 0x00, 0x00),  // mov eax, [ecx]; call [eax+0xe8]
    UI_HOOK(0x483e90, newtechwin_on_left_click, 0xc2, 0x08, 0x00, 0x90, 0x90),  // ret 8
    UI_HOOK(0x483ea0, newtechwin_on_key_click, 0xb8, 0x01, 0x00, 0x00, 0x00, 0xc2, 0x08, 0x00),  // mov eax, 1; ret 8
    UI_HOOK(0x483eb0, newtechwin_on_group_clicked, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x50),  // push ebp; mov ebp, esp; sub esp, 0x50
    UI_HOOK(0x483f90, newtechwin_exec, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x74),  // push ebp; mov ebp, esp; sub esp, 0x74
    UI_HOOK(0x484810, newtechwin_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xbf, 0x75, 0x65, 0x00),
    UI_HOOK(0x4849d0, newtechwin_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x1c, 0x76, 0x65, 0x00),
    UI_HOOK_CALL(0x484a80, newtechwin_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1, 0xe8, 0x85, 0xfd, 0xff, 0xff),  // ... call the destructor
    UI_HOOK(0x484ab0, newtechwin_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),  // sub ecx, 0x444 (then a jump to the scalar destructor)
};

struct hook_module newtechwin_module = {"newtechwin", newtechwin_hooks, UI_HOOK_COUNT(newtechwin_hooks), NULL, NULL, -1};
