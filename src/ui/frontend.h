// The front end and top menu (survey section H): the game's start-up, the title screen's menu, the multiplayer start, the
// popups' default looks and fonts, and the small dialogs next to them. See frontend.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// Which of `count` font sizes (in the order the game lists them) is nearest to `size`: the first of the nearest, and 0 when
// none is nearer than 9999 (find_font's search; the font is then 4 * index + style in the game's font array).
int frontend_font_index(const int32_t *sizes, int count, int size);

// A line of the time controls list (TIMECONTROLS): "name|(a A B b C + c D)" for every line but the first, the three numbers
// of the line's entry with the labels l_a to l_d between them, and "name|(N)" with the label l_none for the first.
// Writes into out, which must hold the whole line.
void frontend_time_line(char *out, int line, const char *name, int a, int b, int c, const char *l_a, const char *l_b,
                        const char *l_c, const char *l_d, const char *l_none);

// Which of the title screen's four pictures to show: 0 for the Alien Crossfire one at 800 by 600, 1 for it at 1024 by 768,
// 2 and 3 for the original game's at each size.
int frontend_splash_pick(int expansion, int screen_width);

// The human factions' bits from the network players' faction numbers (one signed byte each): the original shifts a byte
// by the number taken mod 32, so a number of 8 or more (or a negative one) adds no bit.
uint8_t frontend_human_bits(const int8_t *factions, int count);
