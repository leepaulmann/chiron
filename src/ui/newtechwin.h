// The "new technology discovered" window (NewTechWin): the pure parts, kept apart so a test can check them without the game.
// See newtechwin.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// The window's own rectangles (sixteen bytes each, from 0xa14 in the object), in the order the original keeps them.
enum {
    NT_RECT_WINDOW = 0,   // 0xa14: the whole window, 0x226 by 0x258
    NT_RECT_FRAME = 1,    // 0xa24: the inner frame
    NT_RECT_TITLE = 2,    // 0xa34: the heading's box
    NT_RECT_TECH = 3,     // 0xa44: the box of the tech's name and picture
    NT_RECT_LABEL_A = 4,  // 0xa54, 0xa64, 0xa74, 0xa84: the four boxes the text panes stand in
    NT_RECT_LABEL_B = 5,
    NT_RECT_LABEL_C = 6,
    NT_RECT_LABEL_D = 7,
    NT_RECT_HEAD_1 = 8,  // 0xa94, 0xaa4, 0xab4, 0xac4: the four captions over the panes
    NT_RECT_HEAD_2 = 9,
    NT_RECT_HEAD_3 = 10,
    NT_RECT_HEAD_4 = 11,
    NT_RECT_PICTURE = 12,  // 0xad4: the frame drawn last, round the picture
    NT_RECT_MAIN = 13,     // 0xae4
    NT_RECT_BUTTONS = 14,  // 0xaf4: where the buttons stand
    NT_RECT_COUNT = 17,
};

// The box of the tech's name: the tech box taken in by three on the left, top and right, and a line high.
void newtechwin_name_rect(struct ui_rect *out, const struct ui_rect *tech, int line_h);

// The box the tech's picture is centred in: from under the name to three above the bottom (the box's left and right as they are).
void newtechwin_picture_box(struct ui_rect *out, const struct ui_rect *tech, int line_h);

// Where the 0xa0 by 0xa0 picture is drawn in that box: centred, the half taken toward zero as the original's arithmetic does.
void newtechwin_picture_origin(const struct ui_rect *box, int *x, int *y);

// A rectangle grown by `by` on every side (a negative number takes it in).
void newtechwin_grow(struct ui_rect *out, const struct ui_rect *in, int by);
