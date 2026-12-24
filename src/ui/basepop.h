// The popup core (BasePop_start, exec_3 and their kin, and the combined widget's dispatch). See basepop.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// The '^' marks at the start of a popup's line of text: '^' a line by itself (kind 1), "^^" (kind 2, a third '^' taken
// too), a lone '^' (kind 3); 0 for none. Answers the text after the marks.
char *basepop_line_kind(char *s, int *kind);

// A width or height given for the main screen: half as much again on a screen 1024 wide or more, unless the popup is
// drawn in another window or its flags have 0x400.
int basepop_scaled(int v, int has_ext, uint32_t flags, int screen_w);

// A place asked for (0x1000 centred, below 0 from the far side, else as given) on one axis. For a popup that runs itself
// `room` is the screen's size and `d` what its frame adds (the frame's size less the client's, or minus the window's size);
// for one inside another window, `d` is the room left (the window's size less the popup's) and `room` 0.
int basepop_place(int asked, int d, int room);

// The kind of part of the combined widget (1 check boxes, 2 list, 4 edit boxes, 8 sprite box, 16 radio buttons) as an
// index 0 to 4 of its tables, or -1.
int basepop_part(int kind);

// The buttons' x from the x the adjustment left (`x0`), the step from one button to the next, the extra buttons' count,
// the rows and whether the popup has a Cancel button: out[0] the OK button's, out[1] the first extra button's, out[2]
// the Cancel button's.
void basepop_button_xs(int x0, int step, int extras, int rows, int cancel, int out[3]);
