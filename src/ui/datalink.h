// The Datalinks (the game's Datalink window, F1 help): the pure parts, kept apart so a test can check them without the game.
// See datalink.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// An entry of the Datalinks is named by one number: the category times 10000, plus the entry's own number in it.
int datalink_make_id(int category, int entry);
// The other way: the category is the quotient (towards zero, as the original's division is) and the entry the rest.
void datalink_split_id(int id, int *category, int *entry);

// The history of visited entries: up to 20 numbers and a count. A number is added when it is not the last one; when the 20
// places are full, the oldest is dropped. Answers the new count.
enum { DATALINK_HISTORY = 20 };
int datalink_history_push(int32_t *history, int count, int id);

// The colour the Social Engineering list draws an item in: a grey that gets darker with the item's number in its group
// (the entry number divided by 5, taken from 255).
int datalink_social_shade(int entry);

// The text of a list line: the name, and in the game's debug mode (flag 0x1000 of the state word) the separator and the
// entry's number.
void datalink_item_text(char *out, const char *name, const char *separator, int number, int debug);

// The rectangle a category's title is written in: the title frame's rectangle with 3 taken from every side.
void datalink_title_inner(const int32_t *rect, int32_t *out);

// The Social Engineering models: an entry number names a group (the number divided by five) and a choice in it
// (the rest, less one; -1 is the group's own heading). The groups' records lie 0xd4 apart in the table at
// 0x94b000; the offsets below are into a group's record.
int datalink_social_group(int entry);
int datalink_social_item(int entry);
int datalink_social_name_off(int group, int item);      // the heading's name, or a choice's (0x14 in, a word each)
int datalink_social_tech_off(int group, int item);      // the choice's prerequisite tech (a heading has none)
int datalink_social_effects_off(int group, int item);   // the choice's eleven effect words (0x24 in, 44 apart)
// Where a block of effect lines starts: the middle of the box less half the block's height (the division rounds
// towards zero, as the original's does).
int datalink_social_effects_y(int top, int bottom, int line_h, int count);
// A font's line height as the pages figure it: the height plus the first glyph when a font is set, else the ascent.
int datalink_font_line_height(int32_t first, int32_t ascent, int32_t height);
// The terraforming page: how far right of the text box's corner its texts start, past the picture (the kinds 16-18, which
// have none, start at the corner).
int datalink_terraform_shift(int kind);
