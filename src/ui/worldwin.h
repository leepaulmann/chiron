// The world map (WorldWin): the whole planet drawn small in the main screen's bottom panel. See worldwin.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// What the mapping between the world map's pixels and the map's squares depends on. When the planet fits in the
// window it is drawn once, centred (`off_x`, `off_y` not both 0), and the mapping is over the planet's own picture
// (`view_w` by `view_h`, the embedded MapWin's window); when it does not fit, it is stretched over the whole window
// (`win_w` by `win_h`) and both offsets are 0.
struct worldwin_geom {
    int32_t off_x, off_y;    // where the planet's picture starts in the window
    int32_t win_w, win_h;    // the window's size
    int32_t view_w, view_h;  // the planet picture's size
    int32_t map_w, map_h;    // the map's size in squares (the game's axis words)
    int32_t flat;            // the map does not wrap east to west
};

// The planet picture's square unit, from the game's lift scale (0x691e6c over 0x691e70): fifty times the scale, or 6
// when it is 0 or less; then one more, rounded down to a multiple of 4.
int worldwin_square_unit(int lift, int lift_div);

// The planet picture's size for a map of `map_w` by `map_h` squares at that unit: half the width times the unit,
// twice; half the height less 2 times the unit.
void worldwin_planet_size(int map_w, int map_h, int unit, int32_t *w, int32_t *h);

// Where a planet picture of `pw` by `ph` is centred in a window of `win_w` by `win_h`.
void worldwin_center(int win_w, int win_h, int pw, int ph, int32_t *off_x, int32_t *off_y);

// The map square at a pixel of the window: 0 when it is on the map, else 1. When the planet is centred, a pixel
// outside its picture answers 1 with nothing written. The square's y takes the parity of its x (the map's squares
// are on a checkerboard).
int worldwin_pixel_square(const struct worldwin_geom *g, int px, int py, int32_t *x, int32_t *y);

// The pixel of the window at a map square's corner: 0, or 1 (nothing written) when the square is off the map. An x
// one map width off either edge is wrapped back unless the map is flat; y is held to the map's rows first.
int worldwin_square_pixel(const struct worldwin_geom *g, int x, int y, int32_t *px, int32_t *py);
