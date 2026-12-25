// The movie front end and players: the pure parts, kept apart so a test can check them without the game. See movie.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// The EA player's flag word for a movie started with the caller's `flags`: the bits the front end always sets (0xba11600,
// then 0x600000) over the word as it stands, and of the caller's flags only bits 0 to 6 and 15 (the original tests each).
uint32_t movie_player_flags(uint32_t word, uint32_t flags);

// The row the movie's closing text starts at: the text `height` rows high centred in the rows top..bottom (the original's
// halving truncates towards zero).
int movie_text_top(int top, int bottom, int height);

// The section of the movie list a movie's text is in: the file part of `path` (after the last '\'), cut at its last '.'.
// The original then upper-cases it through CharUpperA. `out` holds 0x104 bytes.
void movie_section(char *out, const char *path);

// The MCI player's geometry (unreached under Chiron, see movie.c): the source rectangle the device reports (l, t, r, b)
// gives the rectangle put as the destination (l, t, 2r - l, 2b - t) and the window's size (2(r - l), 2(b - t)).
void movie_mci_geometry(const int32_t src[4], int32_t dest[4], int32_t *width, int32_t *height);
