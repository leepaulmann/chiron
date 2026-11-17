// The pop-up list of choices the setup screens use (SetupWin): the pure parts, kept apart so a test can check them without the game.
// See setupwin.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// Scales a number given for a 1024 by 768 screen to the screen's width or height (what the window was built for): a division by
// 1024 and by 768 that rounds towards zero, worked out as the original does it.
int setupwin_scale_x(int screen_w, int v);
int setupwin_scale_y(int screen_h, int v);

// The strip picture each row is cut from is `strip_w` wide and `-strip_neg_h` high, and the rows are `rows` of them (a title row
// first when there is one, which makes the window 0x14 higher and one row longer in the count it carries from then on). The
// window's place and size on a screen of the given size: it sits in the bottom right corner.
struct setupwin_place {
    int x, y, h;  // the window's corner and its height (its width is the strip's)
    int rows;     // the row count the window carries from then on (the title counts as one)
};
void setupwin_place(struct setupwin_place *p, int screen_w, int screen_h, int strip_w, int strip_neg_h, int rows, int has_title);

// A choice's hit rectangle in the window: the left and right are fixed, the top steps down by a row's height. `has_title` moves
// the first one below the title bar.
void setupwin_item_rect(struct ui_rect *r, int strip_neg_h, int has_title, int index);

// Where a row's text goes, given its hit rectangle: inside a band lowered by the strip's frame. The title's rectangle is fixed.
void setupwin_item_text_rect(struct ui_rect *r, const struct ui_rect *hit);
void setupwin_title_rect(struct ui_rect *r);

// What a key does: Return picks the choice the window is on, Escape leaves with none, Up and Down move the choice (round the ends
// of the list), and any other key is not the window's.
enum { SETUPWIN_KEY_NONE, SETUPWIN_KEY_PICK, SETUPWIN_KEY_CANCEL, SETUPWIN_KEY_MOVE };
int setupwin_key(int key, int sel, int count, int *new_sel);

// Which of the three pictures on the main screen a highlighted choice repaints: the choice's number, held to 0 to 2.
int setupwin_picture(int index);
