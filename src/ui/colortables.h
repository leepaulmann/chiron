// The start-up colour tables (see colortables.c): the pure parts, tested on their own.
#pragma once

// A channel of a gradient pixel tinted by a channel of a colour, both 0 to 255: the original's x87
// trunc(a * b * (float)(1/255)), which is a * b / 255 for every pair of bytes (tests/ui_colortables.c checks all of them
// at the FPU's three precisions).
int colortables_shade(int a, int b);

// A faction's share of its own colour in its territory table, in percent, from the palette index read off its sheet
// (the index 10 counts as 0): ((v - 10) & 0xff) * 100 / 255.
int colortables_share(int v);

// The armor overlay's weight for row `i` of 24: a straight line from `from` (row 0) towards `to` (row 24), truncated.
int colortables_trans_weight(int i, int from, int to);
