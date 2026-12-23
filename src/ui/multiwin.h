// The Commlink panel (MultiWin), which slides up over the map from the main screen's COMMLINK button. See multiwin.c.
#pragma once

// The panel window's height: seven rows, the bottom edge and the top edge.
int multiwin_height(int row_h, int bottom_h, int top_h);

// Where the panel's window is put on a screen of the given size.
void multiwin_place(int screen_w, int screen_h, int w, int h, int *x, int *y);

// A faction's row text: its number in the list, the separator and the leader's name.
void multiwin_row_text(char *out, int number, const char *dot, const char *name);
