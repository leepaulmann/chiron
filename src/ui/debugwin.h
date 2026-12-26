// The network debug window (0x9b22f0), which typing the game's word "mdebug" shows and hides. See debugwin.c.
#pragma once

#include <stdint.h>

// One line of the window: the label (the game's string) followed by the number in decimal, as the original builds it with strcat and
// the C runtime's _itoa (radix 10, so a negative number gets its minus sign). `out` must hold 0x100 bytes.
void debugwin_line(char *out, const char *label, int32_t value);

// A player's heading: the player's slot number followed by the game's ". " and " " (given as `dot` and `space`).
void debugwin_heading(char *out, int slot, const char *dot, const char *space);

// Where the first player's heading goes: under the Local ID line (at 3 + the line height) by one and a half line heights, the half
// rounded towards zero.
int debugwin_first_row(int line_height);
