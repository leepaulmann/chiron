// The map window class (MapWin): its pure parts, for the unit test. See mapwin.c.
#pragma once

#include <stdint.h>

// The GraphicWin flags mapwin_init_2 (0x470a90) gives a window by its mode, number and whether it is the world map's, and the
// rectangle of a spare window past those whose rectangles are kept.
uint32_t mapwin_window_flags(int mode, int number, int world_map);
void mapwin_spare_rect(int number, int32_t rect[4]);

// The square in the middle of a map `width` by `height` squares (MapWin_clear, 0x462870): half of each, the column moved by one
// where needed to share the row's parity (the map's squares lie on alternate columns of each row).
void mapwin_middle(int width, int height, int *x, int *y);

// How many pixels of the main map's window (win_h high) lie behind the main screen's panel (panel_h high, at the screen's foot).
int mapwin_behind_panel(int win_h, int screen_h, int panel_h);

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

// ---- gen_terrain_poly (0x4632d0): the vertex arithmetic ----

// The square unit of a terrain drawing: a quarter of 50 scaled by (zoom + 16) / 16, or by scale / div when the game's zoomed
// scale (0x691e6c) is set, plus one, divided by 4 (both divisions toward zero).
int mapwin_terrain_unit(int zoom, int scale, int div);
// Points `n` of a shape from the game's tables of offsets: (tx[i] * unit2 + px, ty[i] * unit + py).
void mapwin_terrain_points(const int32_t *tx, const int32_t *ty, int n, int unit2, int unit, int px, int py, int32_t (*out)[2]);
// The four quads of a square's coast from its four triangles (three points each, p[3t .. 3t + 2]): quad (t + 1) & 3 is
// triangle t's first point, the middle of its second and third, its third, and the middle of the next triangle's second and
// third (halves rounded down).
void mapwin_terrain_quads(const int32_t p[12][2], int32_t r[4][4][2]);
// Which sides of a land square meet the sea, from the eight neighbours that are sea (bit k for neighbour k): an odd neighbour
// marks side ((k >> 1) - 2) & 3 with 2, an even one side ((k >> 1) + 1) & 3 with 4 and side ((k >> 1) - 2) & 3 with 1.
void mapwin_terrain_coast(int sea, int32_t coast[4]);
// The distance the influence lines measure (dx, dy already taken the short way round): the longer less half of (the mean less
// the shorter, plus one), halves rounded down.
int mapwin_terrain_distance(int dx, int dy);
// The border marks (ten bytes) for the neighbours (bit k of `differ`) whose territory is not `owner`'s: an odd neighbour k marks
// byte k + 1, neighbour 0 bytes 8, 2 and 1, another even one bytes k, k + 2 and k + 1, each with owner + 1.
void mapwin_terrain_borders(int differ, int owner, uint8_t marks[10]);

// ---- draw_base_names (0x467de0) ----

// Where a name line is written, centred, below a square whose pixel is (px, py): right by the column step, down by 3.5 square
// units (7 * unit / 2, toward zero) plus `line` (0, or the first font's line height for the second line).
void mapwin_name_place(int unit, int step, int line, int px, int py, int *tx, int *ty);

// Destination lines and the frame's buttons (dest_line, direct_dest_line, on_nc_left_down): see mapwin.c.
int mapwin_square_span(int x1, int y1, int x2, int y2, int width, int half_width, int flat);
int mapwin_line_color(int kind, int y1, int boxed, int *dx, int *dy);
int mapwin_frame_button(int x, int y, int left);
