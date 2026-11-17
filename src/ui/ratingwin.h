// The ratings window (RatingWin) that the game shows at the end of a game: the pure parts (the layout numbers and the
// rectangles the text of each page goes in), kept apart so a test can check them without the game. See ratingwin.c.
#pragma once

#include <stdint.h>

#include "ui.h"

enum { RATING_RECTS = 6 };

// Where the window and the picture in it go: the picture is the whole 800 by 600 window at the corner of the screen when
// the game's flag for a larger screen is off; else the window is 1024 by 768 and the picture is offset by (0x77, 0x50).
struct ratingwin_size {
    int32_t x, y;                 // the working numbers' start (0xa14, 0xa18): the picture's offset
    int32_t clip_right, clip_bottom;
    int32_t width, height;        // the window's size
};
void ratingwin_size(struct ratingwin_size *s, int big);

// The line height of the font the window's text is set in: the font's ascent when its first row is negative, else its
// height with the first row added.
int ratingwin_line_height(int first, int ascent, int height);

// The six rectangles of the window (dialog, portrait, button, title, intro, rating), in the window's coordinates, for a
// picture at (dx, dy). The order is that of the object's fields (0xa34, 0xa44, 0xa54, 0xa64, 0xa74, 0xa84).
void ratingwin_rects(int32_t rects[RATING_RECTS][4], int dx, int dy);

// The rectangle the leader's name goes in under the picture, for page 1, 2 or 8 of the details, written as left, top,
// right, bottom, measured from the picture's left and top. Answers 0, and leaves the rectangle alone, for another page.
int ratingwin_page_rect(int32_t rect[4], int page, int left, int top);

// The rectangle of the next line of the list of leaders, which is stacked upwards from the bottom: the line before it had
// `prev_top` for its top, this line is `height` high and sits 6 above that one, `width` wide from `left`.
void ratingwin_line_rect(int32_t rect[4], int left, int width, int prev_top, int height);
