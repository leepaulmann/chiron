// The map window class (MapWin): its pure parts, for the unit test. See mapwin.c.
#pragma once

#include <stdint.h>

// The square in the middle of a map `width` by `height` squares (MapWin_clear, 0x462870): half of each, the column moved by one
// where needed to share the row's parity (the map's squares lie on alternate columns of each row).
void mapwin_middle(int width, int height, int *x, int *y);

// The squares a map window shows: the top-left square and how many columns and rows it spans.
struct mapwin_view {
    int left, top, cols, rows;
};
// The column of square (x, y) counted from the view's left (tile_to_pixel, 0x462f00): for a square in the view, across the map's
// east-west edge when it wraps (`flat` clear); for any other, the nearer way round a map `width` squares wide.
int mapwin_tile_column(int x, int y, const struct mapwin_view *v, int width, int flat);

// What pixel_to_tile (0x463040) reads: the window's size (height as a positive number), the view's top-left square and pixel,
// a square's width and height and their halves, the map's size and flatness, and the screen offset of a square's corner.
struct mapwin_grid {
    int win_w, win_h, left, top, pixel_left, pixel_top, tile_w, tile_h, half_w, half_h, width, height, flat;
    int (*corner)(void *ctx, int x, int y, int corner);
    void *ctx;
};
// The square under pixel (px, py): writes it and returns 0, or returns 1 when it is off the map (the square written all the
// same) or the pixel is off the window or above or left of the map's first pixel (nothing written).
int mapwin_pixel_column(int px, int py, const struct mapwin_grid *g, int *x, int *y);

// The game's integer square root (0x6290e0): Newton's steps from n / 2 until they stop going down (n itself for 1 or less).
int mapwin_quick_root(int n);
// The lighting table (compute_lighting_table, 0x470420): for each side of a square, the light of a slope (i, k) in -3..3,
// -300 (a + b) / |(a, b)| with (a, b) the slope turned to face that side.
void mapwin_lighting_table(int8_t table[4][7][7]);

// Where focus (0x46b310) moves a map window other than the Console's to show square (x, y), from the view's top-left square,
// its column and row counts (cols_a, cols_b, rows_b), the pixel offsets of a view smaller than the window, the map's size and
// flatness, and the margin (2, or 4 for a window drawn without its buttons). Answers whether the view moves, with the new
// centre in (*cx, *cy): the column taken round the map's edge, a square within the margin of the view's edge (or past it)
// brings the view round, the centre kept off the map's edges by the margin and on the row's parity.
struct mapwin_focus_view {
    int left, top, cols_a, cols_b, rows_b, pixel_left, pixel_top, width, height, flat, margin;
};
int mapwin_focus_target(const struct mapwin_focus_view *v, int x, int y, int *cx, int *cy);

// The column set_center (0x46b1f0) centres the view on for square (x, y): moved by one onto the row's parity (down for an odd
// column, then up for an odd row) and wrapped round a map `width` wide once either way unless it is flat. *px gets the column
// before the wrap (the one the world map follows).
int mapwin_center_column(int x, int y, int width, int flat, int *px);
