// The dialog widgets' set-up and events: RadioButton, CheckBox, BaseButton's init and stubs, SpriteBox and EditGroup
// (see dlgwidget.c).
#pragma once

#include <stdint.h>

#include "game.h"

#define DW_THIS __attribute__((thiscall))

// ---- Pure parts ----

// Where an arrow key (or the number pad's 2, 4, 6, 8) moves a box's cursor. `sel` is the position, `rows` the rows a
// column holds (columns run down), `count` the items. Answers whether the key is one the box takes; *out is the new
// position. The RadioButton's and CheckBox's Left goes a column on and Right a column back (the original's tables have
// them so); the CheckBox's Space toggles and leaves the position (*toggle is set).
int dw_radio_key(int key, int sel, int rows, int count, int *out);
int dw_checkbox_key(int key, int sel, int rows, int count, int *out, int *toggle);
// The SpriteBox's: `cols` columns of `rows`. Answers 0 for a key it doesn't take, 1 for one it takes; *moved is
// whether the cursor moved (a key at an edge is taken and moves nothing).
int dw_sprite_box_key(int key, int sel, int rows, int cols, int count, int *out, int *moved);

// ---- RadioButton ----
int DW_THIS radio_attach(uint8_t *dlg, struct game_win *parent, int x, int y, uint32_t flags);
void DW_THIS radio_on_left_down(uint8_t *w, int x, int y);
int DW_THIS radio_on_key_down(uint8_t *w, int key);
void DW_THIS radio_on_mouse_move(uint8_t *w, int x, int y);
int radio_init_class(void);

// ---- CheckBox ----
void DW_THIS checkbox_close(uint8_t *o);
int DW_THIS checkbox_attach(uint8_t *dlg, struct game_win *parent, int x, int y, uint32_t flags);
int DW_THIS checkbox_item(uint8_t *o, char *text, int id, int checked);
void DW_THIS checkbox_on_left_down(uint8_t *w, int x, int y);
int DW_THIS checkbox_on_key_down(uint8_t *w, int key);
int checkbox_init_class(void);

// ---- BaseButton, Dialog ----
int DW_THIS base_button_init(struct game_button *b, const char *name, int id, int x, int y, int w, int h, struct game_win *parent,
                            int see_through);
int DW_THIS base_button_on_key_click(struct game_button *b, int key, int a);
int DW_THIS base_button_on_key_down(struct game_button *b, int key);
int DW_THIS base_button_on_key_up(struct game_button *b, int key);
void DW_THIS base_button_on_right_click(struct game_button *b, int x, int y);
int DW_THIS dialog_item(struct game_dialog *d, char *text, int id);

// ---- SpriteBox ----
int DW_THIS sprite_box_init(uint8_t *sb, int size);
int DW_THIS sprite_box_init_4(uint8_t *sb, void *ext);
int DW_THIS sprite_box_init_5(uint8_t *sb, int x, int y, int w, int h, void *ext);
int DW_THIS sprite_box_init_6(uint8_t *sb, const int32_t *r, void *ext);
int DW_THIS sprite_box_attach(uint8_t *dlg, struct game_win *parent, int x, int y, uint32_t flags);
int DW_THIS sprite_box_sprite(uint8_t *sb, struct game_sprite *sprite, char *text, int id);
int DW_THIS sprite_box_calculate_dimensions(uint8_t *sb);
void DW_THIS sprite_box_draw_item(uint8_t *sb, int pos);
void DW_THIS sprite_box_on_left_click(uint8_t *w, int x, int y);
void DW_THIS sprite_box_on_redraw(uint8_t *w);
int DW_THIS sprite_box_on_key_down(uint8_t *w, int key);

// ---- EditGroup, EditBox ----
int DW_THIS editgroup_attach(uint8_t *dlg, struct game_win *parent, int x, int y, uint32_t flags);
int DW_THIS editgroup_edit(struct game_editgroup *g, char *label, char *text, int limit);
int DW_THIS edit_init(struct game_editbox *e, int x, int y, int w, int h, struct game_win *parent, int flag);
int DW_THIS edit_init_font(struct game_editbox *e, void *font, int x, int y, int w, struct game_win *parent, int unused);
