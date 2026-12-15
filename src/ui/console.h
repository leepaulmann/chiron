// The main screen's Console (see console.c): its pure parts, for the unit test.
#pragma once

#include <stdint.h>

// The next slot of the Console's ring of 32 cursor places (cursor_next, 0x5109b0): one on from `slot`, the compiler's signed
// remainder by 32 (so -1 gives 0, as the original's `and 0x8000001f` sequence does).
int console_ring_next(int slot);

// The slot before `slot` in the ring (prev_cursor, 0x510a60): one back, 31 after 0.
int console_ring_prev(int slot);

// The map's size as the Console's measures read it: width and height in squares, the game's half width (0x68faf0, the limit past
// which a column difference is taken the other way round) and whether the map is flat (bit 0 of 0x94988c).
struct console_map {
    int width, height, half, flat;
};

// The square the Console's cursor goes to for a step `dx, dy` from (x, y) (move_cursor, 0x5148b0): the column wrapped round the
// map unless it is flat. Answers 0 when the square is off the map (then nothing is written), else 1.
int console_step(int x, int y, int dx, int dy, const struct console_map *m, int *nx, int *ny);

// The distance between two squares as selecting (0x5105c0) measures it, from the column difference dx (taken the short way round
// a map that wraps) and the row difference dy: (|dx| + |dy|) / 2.
int console_distance(int dx, int dy, const struct console_map *m);

// The measure ready_search (0x510ce0) and zoom_to_upkeep_base (0x5165b0) rank squares by, from the same differences: the larger
// of the two less (((|dx| + |dy|) / 2 - the smaller + 1) / 2).
int console_base_rank(int dx, int dy, const struct console_map *m);

// The four network switches of a faction (set_ai, 0x514f50) packed as its dialog's check boxes: bit 0 for the first word set, bit
// 1 the second, bit 2 the third, bit 3 the fourth, nothing else.
uint32_t console_ai_bits(const int32_t words[4]);
