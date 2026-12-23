// The main screen's window, MainInterface: the window that covers the whole screen and holds the bottom panel (the
// buttons, the end-turn button, the info boxes) and hands the mouse to whichever sub interface (the main screen's
// own, the base screen's, a report's...) the game's mode stack says is in front. See maininterface.c. The pure
// arithmetic is here, so a test can check it without the game.
#pragma once

#include <stdint.h>

#include "ui.h"

// What restore_back tiles a panel area with: x, y, width and height from the area's rectangle. Each area is tiled
// inside its frame, one pixel in on every side; the second area (`keep_left`) keeps its left edge, as the original's
// arithmetic does (it adds one to the left and takes it away again before the width is worked out).
void maininterface_tile_rect(const struct ui_rect *r, int keep_left, int32_t out[4]);

// A rectangle taken in by `by` on every side.
struct ui_rect maininterface_shrink(const struct ui_rect *r, int by);

// The scenario editor's brush that a click in the third group picks (the button's id less 1000): ids below 0x11 are
// brushes 0x11 apart from the button (id - 0xb); from 0x11 on they count the editor's twenty entries (`used`, one
// word each) that are in use, skipping the empty ones before the count, and are then six on.
int maininterface_editor_brush(int n, const int32_t *used, int count);

