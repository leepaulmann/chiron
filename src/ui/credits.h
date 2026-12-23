// The credits screen: the pure part (where the scrolling text stands), kept apart so a test can check it without the
// game. See credits.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// Where the credits' text stands after `pos` steps of the scroll, in a text window `height` rows high whose lines are
// `line_h` rows apart: the first line to draw (`*first`) and the row its top is drawn at (`*y`, 0 or less once the text
// has scrolled past the top, and the window's height at the start). The original's division truncates towards zero.
void credits_scroll(int pos, int height, int line_h, int *first, int *y);

// The two bands of the fade at the text window's top and bottom edges, for k = 0 to 7: the row each of the two starts at
// (two rows each) and the palette entry that colour 0 is turned into there.
void credits_fade(int k, int height, int *top, int *bottom, int *to);
