// The plan window (PlanWin): the pure parts (which bases and units the window draws, and which are marked), kept apart so a test can
// check them without the game. See planwin.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// The window keeps at most this many lines (a line joins two squares, with a colour).
enum { PLANWIN_LINES = 4 };

// Whether a base is drawn: everything is when the game is in its omniscient state; otherwise the square it stands on must be one the
// player's faction has seen (unless that faction's flag word has 0x200 set, which skips the test), and a base of another faction must
// also be one whose own visibility word has the player's bit.
int planwin_base_shown(int omniscient, uint32_t faction_flags, uint8_t tile_visibility, int base_faction, uint8_t base_visibility, int player);

// Whether the square (x, y) is an end of one of the first `count` lines, which are four words each: x1, y1, x2, y2.
int planwin_on_line(const int32_t *lines, int count, int x, int y);

// The flags a base or a unit is drawn with: 0x100 always, and 0x200 when the window is in the blink's lit half (for a base, only if it is
// an end of a line).
uint32_t planwin_marker_flags(int blink_on, int on_line);

// The column halfway between columns a and b on a map `width` wide, as PlanWin_find_view works it out: d = |b - a|; when the map wraps
// and d is more than half the width, d loses half the width (not the width: the original's own arithmetic) and the middle is taken from
// the larger column, wrapped onto the map; otherwise from the smaller, wrapped only when the map wraps. Halves are C's (towards zero).
int planwin_mid_x(int a, int b, int width, int flat);
