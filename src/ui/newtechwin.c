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
// Rebuilt from the original as far as it goes (see "Rebuilding a screen" in CLAUDE.md): the constructor, destructor, the
// deleting destructors, the handlers and the redraw are here. `exec`, which lays the window out and runs it (about 2 KB of
// rectangle arithmetic, the panes and the buttons, and the voice that reads the tech out), is still the original's, and is the
// one function of the class that stays out of this module. CHIRON_SKIP=newtechwin gives all of them back.
// The object keeps the original's layout, the toolkit is called directly, and what it draws, in what order, and what it
// writes are the original's.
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

__attribute__((unused)) static void UI_THIS newtechwin_dtor(struct game_newtechwin *w) {
    stringbox_dtor(w->help);
    for (int i = PANES - 1; i >= 0; i--) stringbox_dtor(w->pane[i]);
    button_group_close(&w->group);
    for (int i = BUTTONS - 1; i >= 0; i--) flat_button_dtor(&w->button[i]);
    graphic_win_dtor(&w->win);
}

__attribute__((unused)) static void *UI_THIS newtechwin_scalar_dtor(struct game_newtechwin *w, int flags) {
    newtechwin_dtor(w);
    if (flags & 1) game_free(w);
    return w;
}

// The Buffer's deleting destructor: the Buffer is the window's second part.
__attribute__((unused)) static void *UI_THIS newtechwin_operator_delete(struct game_buffer *buf, int flags) {
    return newtechwin_scalar_dtor((struct game_newtechwin *)((uint8_t *)buf - offsetof(struct game_newtechwin, buf)), flags);
}

// ---- Callbacks ---------------------------------------------------------------------------------------------

// A link in a pane was clicked: outside a network game, with a link's text, the number in it is kept and the window made to
// close (exec reads it on its way out). Answers 0 when it took the click, else 1.
__attribute__((unused)) static int UI_THIS newtechwin_on_link_clicked(struct game_newtechwin *w, int unused, const char *link) {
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
__attribute__((unused)) static void UI_THIS newtechwin_on_button_clicked(struct game_newtechwin *w, int id) {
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
__attribute__((unused)) static void UI_THIS newtechwin_on_group_clicked(struct game_newtechwin *w, int unused, int id) {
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

// ---- Hooks -------------------------------------------------------------------------------------------------

static const struct hook newtechwin_hooks[] = {
    // Not hooked yet: no scene has reached it (link and button need a click on the panes or the button, whose places are not mapped; the
    // group's scenes newtechwin_group.scene and newtechwin_special.scene are written but were not run in time).
    // UI_HOOK(0x4838e0, newtechwin_on_link_clicked, 0x55, 0x8b, 0xec, 0xa1, 0x60, 0xf6, 0x93, 0x00),  // push ebp; mov ebp, esp; mov eax, [MultiplayerActive]
    UI_HOOK(0x483920, newtechwin_info, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // push ebp; mov ebp, esp; mov eax, [ebp+8]
    UI_HOOK(0x483950, newtechwin_on_redraw, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x68),  // push ebp; mov ebp, esp; sub esp, 0x68
    // Not hooked yet: no scene has reached it (link and button need a click on the panes or the button, whose places are not mapped; the
    // group's scenes newtechwin_group.scene and newtechwin_special.scene are written but were not run in time).
    // UI_HOOK(0x483e80, newtechwin_on_button_clicked, 0x8b, 0x01, 0xff, 0x90, 0xe8, 0x00, 0x00, 0x00),  // mov eax, [ecx]; call [eax+0xe8]
    UI_HOOK(0x483e90, newtechwin_on_left_click, 0xc2, 0x08, 0x00, 0x90, 0x90),  // ret 8
    UI_HOOK(0x483ea0, newtechwin_on_key_click, 0xb8, 0x01, 0x00, 0x00, 0x00, 0xc2, 0x08, 0x00),  // mov eax, 1; ret 8
    // Not hooked yet: no scene has reached it (link and button need a click on the panes or the button, whose places are not mapped; the
    // group's scenes newtechwin_group.scene and newtechwin_special.scene are written but were not run in time).
    // UI_HOOK(0x483eb0, newtechwin_on_group_clicked, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x50),  // push ebp; mov ebp, esp; sub esp, 0x50
    // Not hooked until a run that exits through the atexit handler has been checked (the scenes end by a kill, which never reaches it):
    // UI_HOOK(0x484810, newtechwin_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xbf, 0x75, 0x65, 0x00),
    UI_HOOK(0x4849d0, newtechwin_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x1c, 0x76, 0x65, 0x00),
    // push ebp; mov ebp, esp; push esi; mov esi, ecx; call the destructor
    // UI_HOOK_CALL(0x484a80, newtechwin_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1, 0xe8, 0x85, 0xfd, 0xff, 0xff),
    // UI_HOOK(0x484ab0, newtechwin_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),  // sub ecx, 0x444 (then a jump to the scalar destructor)
};

struct hook_module newtechwin_module = {"newtechwin", newtechwin_hooks, UI_HOOK_COUNT(newtechwin_hooks), NULL, NULL, -1};
