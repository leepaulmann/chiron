// The game's art and resource loader (see artload.c): the pure parts, tested on their own.
#pragma once

#include <stdint.h>

// How many unit pictures a row of the unit sheet holds, by the row's top: seven for most of the vehicles' rows, three for
// one, one for the rest.
int artload_unit_row_count(int y);

// The sprite a picture of a pair-swapped run goes to: pictures 0, 1, 2, 3, ... of the run fill slots 1, 0, 3, 2, ...
int artload_pair_swap(int i);

// The name of picture `i` of the base facility list (facs\...): the folder, the expansion's mark for the expansion's
// facilities (34 to 64), the stem, a leading zero below 10, then the number (the secret projects past 64 count from 34).
// The pieces are the game's strings, given; out must hold 64 bytes.
void artload_fac_name(char *out, int i, const char *folder, const char *mark, const char *stem, const char *zero);

// A name made of a stem, a leading zero below 10 and the number (the tech and project pictures).
void artload_num_name(char *out, int i, const char *stem, const char *zero);

// The faction-art pointer table (0x76e590): for each of the eight factions, the addresses of its first 24 sheet sprites,
// the sheet being 37 sprites of 0x2c bytes from `sheet` per faction.
void artload_ptr_table(uint32_t out[8 * 24], uint32_t sheet);

// A cursor's hot spot, read off the sheet's marker pixels (colour 5): the last column of the 32 above the cursor at
// x, and the last row of the 32 left of it, that are marked; 0 where none is. px(ctx, x, y) reads a pixel.
void artload_hotspot(int (*px)(void *ctx, int x, int y), void *ctx, int x, int32_t *hx, int32_t *hy);
