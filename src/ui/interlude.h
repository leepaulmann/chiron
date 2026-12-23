// The interlude player: the pure part (where the text stands on the screen), kept apart so a test can check it without
// the game. See interlude.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// The rectangle the interlude's text is written in, from the window's whole area (`r`, left, top, right, bottom; changed
// in place), whether the interlude is one of the two whose text stands lower (`lower`) and the height the text takes in
// the width the first part leaves (`text_h`, which the caller measures between the two parts): part 1 takes a sixth off
// each side and the top and bottom, then a third of what is left off the right, and keeps the left at most 25; part 2
// moves the rectangle down 50 for the lower ones and centres the text's height in it. The divisions truncate towards zero.
void interlude_text_rect_1(int32_t r[4]);
void interlude_text_rect_2(int32_t r[4], int lower, int text_h);
