// The main screen's message list (MessageWin): the pure parts (what the id of a list line means, where a line's picture goes, what
// the pop-up menu's choice asks for), kept apart so a test can check them without the game. See messagewin.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// The id a line of the list carries says what a click on it goes to: bit 30 (0x40000000) a base (the rest is the base's number), bit 29
// (0x20000000, with bit 30 clear) nothing, and otherwise, with bit 31 (0x80000000) set, a map square (width * y + x). Bit 28
// (0x10000000) marks an ordinary message: its text is drawn in the second colour when the id holds anything besides that bit.
enum { MW_ID_ORDINARY = 0x10000000, MW_ID_NOTHING = 0x20000000, MW_ID_BASE = 0x40000000, MW_ID_TILE = (int)0x80000000 };

// The id for a base and for a square (x, y) on a map `width` squares across.
int32_t messagewin_base_id(int base);
int32_t messagewin_tile_id(int x, int y, int width);

enum { MW_TARGET_BASE, MW_TARGET_NONE, MW_TARGET_TILE };
// What an id points at. A base answers its number (the id with bit 30 cut off, so negative if bit 31 was set: no base), a square its x
// and y (`width` squares across; the division is signed, as the original's).
int messagewin_decode(int32_t id, int width, int *a, int *b);

// The y a message's picture is drawn at: the line's top, the sprite centred in the line's height (the half rounded toward zero).
int messagewin_icon_y(int top, int line_h, int sprite_h);

// What the pop-up menu's choice (1 to go to the line, 2 to delete it, 3 both; -1 when nothing was chosen, which counts as both) asks for.
int messagewin_wants_go(int choice);
int messagewin_wants_delete(int choice);

// Whether a line's text is drawn in the second colour: only an ordinary message that carries something besides the bit.
int messagewin_second_color(int32_t id);
