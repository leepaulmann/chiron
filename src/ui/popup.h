// The game's Popup, the window behind every scripted message. See popup.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// The style a Popup's `kind` word holds (its value divided by 10000): 0 or 5 the main screen's, 6 and 2 the plain looks,
// 1000 a bare BasePop.
int popup_style(int32_t kind);

// The room a popup's widget is given beside its picture: the widget's width and the picture's (with its margin), at most
// 0x1ee on an 800-wide screen and the screen's width less 0x16e on another; 700 whatever the screen when `wide_picture`.
int popup_picture_room(int picture_w, int widget_w, int wide_picture, int screen_w);

// The title bar's three rectangles inside `outer` (the frame's rectangle with its sides already moved in): the header's
// frame, its inner frame 3 pixels further in, and the text's rectangle 3 further again. The bar is 0x18 high, 4 below
// the top, and a pixel in from each side.
void popup_title_rects(const struct ui_rect *outer, struct ui_rect out[3]);

// The scroll bar's height for a window whose rectangle runs from `top` to `bottom`: the room left by the arrows' looks
// (`a` and `b`) and the margins, cut to a whole number of `step`s, with the looks added back.
int popup_scroll_height(int top, int bottom, int a, int b, int step);
