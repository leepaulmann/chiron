// The main map's menu bar, the game's AlphaMenu (alphamenu.c).
#pragma once

#include <stdint.h>

#include "../engine/game.h"
#include "ui.h"

// A Menu with a Buffer and four Sprites of its own (the Console's member at 0x22a2c; its tables are 0x66ed88 and 0x66ed80).
struct game_alpha_menu {
    struct game_menu menu;          // 0x0
    struct game_buffer buf;         // 0xb64: what lies under the bar on the Console, kept while the bar slides away
    struct game_sprite sprite;      // 0x10ec: the strip at the column's top
    struct game_sprite sprites[3];  // 0x1118: a title's picture: plain, under the mouse, its PullDown down
};
_Static_assert(sizeof(struct game_alpha_menu) == 0x119c, "layout of the game's AlphaMenu");

// Which lines of the bar are shown and greyed, for the game's options and the unit veh (or -1); answers 0.
int UI_THIS alphamenu_update(struct game_menu *m, int veh);
// The bar's titles and lines, from the game's text file; answers 1 if a section is missing, else 0.
int UI_THIS alphamenu_build(struct game_alpha_menu *am);
// The band a PullDown's line background is clipped to: the line's rows (its rectangle's top and bottom), from x 1 to one pixel
// short of the Buffer's right edge.
void alphamenu_line_clip(const int32_t *line, int32_t right, int32_t *clip);
