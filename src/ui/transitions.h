// The window transitions and the interface's mode stack. See transitions.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// ---- The mode stack ----
// The interface keeps a stack of modes (0x7ae778, its depth at 0x7d392c, entry 0 the bottom one). A window that takes the
// interface over pushes its mode while it is up and takes it off again when it goes.

// Push `mode` onto the stack, unless it is already on top, or it is mode 10 and the top is any mode but 0. Answers 1 and the
// mode that was on top in *old when it pushed, else 0.
int transitions_mode_push(int32_t *depth, int32_t *stack, int32_t mode, int32_t *old);
// Take `mode` off the stack. On top, it is popped: answers 1, the stack's depth having gone down by one. Below the top, every entry
// from 1 up that holds it is taken out (the ones above move down) and the answer is 0; so it is with an empty stack.
int transitions_mode_release(int32_t *depth, int32_t *stack, int32_t mode);

// ---- The slides ----
// A window slides up into place from its bottom edge in a few steps, and back down when it goes.

// The highest a frame piece is drawn on a screen this wide: 0x5e on an 800-wide screen, else 0xee.
int transitions_min_top(int screen_w);
// The number of frames of a slide in: 3 in a network game, else 5.
int transitions_show_frames(int net);
// How far each frame of a slide in moves: the window's height over the frames, rounded up.
int transitions_show_step(int top, int bottom, int frames);
// The number of frames of a slide out: 5, or 3 in a network game or when either of the two words at 0x93a934 and 0x93a938 is set.
int transitions_hide_frames(int net, int word_a, int word_b);
// How long a frame of a slide out stays: the frame delay, halved (rounded towards zero, as a signed number) when either word is set.
uint32_t transitions_hide_delay(uint32_t delay, int word_a, int word_b);

// ---- The scroll bar's slides ----
// The scroll bar of a list window comes out from under the window's right edge (and goes back in).

// The number of steps the bar comes down in: 3 in a network game, else 6.
int transitions_scroll_frames(int net);
// How far it slides sideways each frame: 8 in a network game, else 4; and that many frames: 4, else 8.
int transitions_scroll_side_step(int net);
int transitions_scroll_side_frames(int net);
