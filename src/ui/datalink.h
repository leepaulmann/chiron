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
