// The set-up, filling and input of the game's Scroll, ListBox and StringBox (see listui.c).
#pragma once

#include <stdint.h>

#include "../engine/game.h"

#define LUI_THIS __attribute__((thiscall))

// Scroll: a bar of `w` by `h` pixels at (x, y) in `parent` (horizontal when it is wider than high), telling its parent `id`;
// `flags` are or'ed into the bar's own. 0, or 3 for a missing parent or size, 7 with no main window, or what a window's
// set-up answered. The others take a rectangle, or make a bar as wide (or as high) as the system's scroll bars.
int LUI_THIS scroll_init(struct game_scroll *s, int x, int y, int w, int h, struct game_win *parent, int id, uint32_t flags);
int LUI_THIS scroll_init_rect(struct game_scroll *s, const int32_t *r, struct game_win *parent, int id, uint32_t flags);
int LUI_THIS scroll_init_vert(struct game_scroll *s, int x, int y, int h, struct game_win *parent, int id);
int LUI_THIS scroll_init_bar(struct game_scroll *s, int x, int y, int w, struct game_win *parent, int id);
int LUI_THIS scroll_init_vert_nc(struct game_scroll *s, int x, int y, int h, struct game_win *parent, int id);
int LUI_THIS scroll_init_horz_nc(struct game_scroll *s, int x, int y, int w, struct game_win *parent, int id);
// A rectangle (left, top, right, bottom) grown by dx at the sides and dy above and below.
void scroll_rect_inflate(int32_t *r, int dx, int dy);

// ListBox: `l` is the ListBox. attach is given its Dialog part (0xa60 in, as the game calls it); the handlers its Win's
// vtable holds take the Win (0x48 in).
int LUI_THIS listbox_attach(uint8_t *dlg_part, struct game_win *parent, int x, int y, uint32_t flags);
int LUI_THIS listbox_item(struct game_listbox *l, char *text, int id);
int LUI_THIS listbox_update_changes(struct game_listbox *l);
void LUI_THIS listbox_on_left_down(void *w, int x, int y);
int LUI_THIS listbox_on_key_down(void *w, int key);
void LUI_THIS listbox_on_scrolling(void *w, int how, int pos);
void LUI_THIS listbox_on_mouse_move(void *w, int x, int y);
void LUI_THIS listbox_on_dialog_focus(void *w, int a);
int LUI_THIS listbox_forward_20(void *w);
int LUI_THIS listbox_forward_24(void *w, int a);

// StringBox (`b` the box, a GraphicWin with its scroll bar at 0xa20 and its list of lines at 0x2b70, or the list at 0x2b6c
// when one was given).
int LUI_THIS stringbox_init(uint8_t *b, int x, int y, int w, int h, struct game_win *parent, void *list, uint32_t flags);
void LUI_THIS stringbox_add_fixup(uint8_t *b);
int LUI_THIS stringbox_add(uint8_t *b, char *text, int id, int kind);
int LUI_THIS stringbox_add_special(uint8_t *b, char *text);
void LUI_THIS stringbox_clear(uint8_t *b);
void LUI_THIS stringbox_remove_id(uint8_t *b, int id);
void LUI_THIS stringbox_keep_range(uint8_t *b, uint32_t lo, uint32_t hi);
void LUI_THIS stringbox_clip_ids(uint8_t *b, uint32_t n);
void LUI_THIS stringbox_on_redraw(uint8_t *b);
void LUI_THIS stringbox_on_scrolling(uint8_t *b, int a, int pos);

// StringList: the lines of a section of a text file, each line's leading carets taken as its kind.
int LUI_THIS stringlist_load(struct game_strlist *l, const char *file, const char *label, int clear, int unused);

// The kind of a line of a StringList file and where its text starts (see listui.c), for the unit test.
int stringlist_line_kind(char *line, char **text);
