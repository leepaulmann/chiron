// The battle report and odds window (BattleWin), the pure part: where its four boxes lie. See battlewin.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// The four boxes the window keeps, worked out from the main screen's two panel rectangles (each left, top, right,
// bottom). `a` is the rectangle at 0x7af5a0 and `b` the one at 0x7af5e0. The halves are divided toward zero, as the
// original's cdq/sub/sar does.
struct battlewin_boxes {
    struct ui_rect first_half_b;   // 0x30: the left half of b, inset by 4
    struct ui_rect second_half_b;  // 0x40: the right half of b
    struct ui_rect first_half_a;   // 0x50: the left half of a
    struct ui_rect second_half_a;  // 0x60: the right half of a
};
void battlewin_boxes_make(const struct ui_rect *a, const struct ui_rect *b, struct battlewin_boxes *out);

// A halving as the original does it: (x + 3) / 2, rounded toward zero, where x is a width less the insets.
int battlewin_half(int width_less_insets);
