// The number dialog (NumDlg) behind the Preferences window's Gamma Correction button. See numdlg.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// Where the dialog's parts lie, in screen coordinates (the window is the whole screen), in the order the object keeps them.
struct numdlg_layout {
    struct ui_rect bar;     // the grey ramp
    struct ui_rect spare;   // laid out under the bar and not used
    struct ui_rect slider;
    struct ui_rect ok, cancel;
};

// The layout on a screen of the given size.
void numdlg_layout(struct numdlg_layout *l, int screen_w, int screen_h);

// The box above the bar that the number is written in.
struct ui_rect numdlg_value_box(const struct ui_rect *bar);

// A shade of grey (0 to 235) through a gamma: power(x, inverse) clamped to zero and one, times scale, truncated. The constants are
// the game's (0.0, 1.0 and 235.99), and power its C runtime's pow.
int numdlg_shade(double x, double inverse, double (*power)(double, double), double zero, double one, double scale);
