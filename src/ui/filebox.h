// The Load / Save file box (FileBox, our name): the window the game opens to save or load a game while the main screen shows.
// See filebox.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// Where the window is put: over the main screen (`over_console`) it is wider and stands 0x17 pixels further left; it sits
// above the main interface's panel (`panel_h` high) at the bottom of a screen of `screen_w` by `screen_h`.
struct filebox_place {
    int32_t x, y, w, h;
};
void filebox_place(int over_console, int screen_w, int screen_h, int panel_h, struct filebox_place *p);

// What the file widget's set-up is given: its flags and four rectangles (the list of files, the line the name is typed in,
// and its two buttons), in the window's client coordinates. The layout is the game's: these 17 words in this order.
struct filebox_layout {
    int32_t flags;
    struct ui_rect list, name, button_a, button_b;
};
_Static_assert(sizeof(struct filebox_layout) == 0x44, "the file widget's set-up block");
void filebox_layout(int over_console, struct filebox_layout *l);

// The window's two frames, from its client rectangle: the outer one (whose picture the caller chooses by `over_console`) and the
// inner one.
void filebox_frames(int over_console, struct ui_rect client, struct ui_rect *outer, struct ui_rect *inner);

// The box the title ("SAVE GAME", "LOAD GAME") is framed and written in, from the client rectangle.
struct ui_rect filebox_title_rect(int over_console, struct ui_rect client);

// How the box finds the list item at a position of a Dialog's ring of `count` items, to copy the chosen file's name into its
// name line. Answers -1 when the position is past the last item (the ring's place is left alone); otherwise the ring's place goes
// back to its head and is moved the answer's number of steps, forward when `*forward` is set, else back. `*idx` is what the ring's
// index is then set to, or -1 when it is left alone (a negative position further back than the ring is long).
int filebox_seek(int pos, int count, int *forward, int *idx);
