// Unit test for the map window's pure parts (src/ui/mapwin.c): no game files needed. The answers are those of the original's
// clear (0x462870) tile_to_pixel (0x462f00) and pixel_to_tile (0x463040), worked out from the disassembly.
#include <stdio.h>

#include "../src/ui/mapwin.h"

static int failures;
static int flat_ground(void *ctx, int x, int y, int corner) { (void)ctx; (void)x; (void)y; (void)corner; return 0; }
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    int x, y;
    // The main map's window ends where the panel starts, or goes on behind it on a wide screen.
    EXPECT(mapwin_behind_panel(768 - 233, 768, 233), 0);
    EXPECT(mapwin_behind_panel(1080, 1080, 233), 233);
    EXPECT(mapwin_behind_panel(400, 768, 233), 0);  // (a window shorter than that)
    mapwin_middle(80, 40, &x, &y);  // 40, 20: the same parity
    EXPECT(x, 40);
    EXPECT(y, 20);
    mapwin_middle(80, 42, &x, &y);  // row 21 is odd: column 41
    EXPECT(x, 41);
    EXPECT(y, 21);
    mapwin_middle(82, 40, &x, &y);  // column 41, row 20: column 40
    EXPECT(x, 40);
    EXPECT(y, 20);
    mapwin_middle(7, 5, &x, &y);    // 3, 2: column 2
    EXPECT(x, 2);
    EXPECT(y, 2);
    // tile_to_pixel's column (0x462f00): a view of 20 columns and 10 rows from (70, 30) on a map 80 wide.
    struct mapwin_view v = {70, 30, 20, 10};
    EXPECT(mapwin_tile_column(75, 32, &v, 80, 0), 5);   // in the view
    EXPECT(mapwin_tile_column(4, 32, &v, 80, 0), 14);   // across the edge: 84 - 70
    EXPECT(mapwin_tile_column(4, 32, &v, 80, 1), 14);   // a flat map: outside the view, -66 is below -40: + 80
    EXPECT(mapwin_tile_column(4, 50, &v, 80, 0), 14);   // row outside: the nearer way round, -66 + 80
    EXPECT(mapwin_tile_column(20, 32, &v, 80, 0), 30);  // 20 + 80 = 100 is past the view: -50 + 80
    EXPECT(mapwin_tile_column(10, 32, &v, 81, 0), 21);  // -60 below -40: + 81
    EXPECT(mapwin_tile_column(30, 32, &v, 80, 0), -40); // -40 is not below -40: kept
    struct mapwin_view w = {0, 30, 20, 10};
    EXPECT(mapwin_tile_column(60, 32, &w, 80, 0), -20); // 60 is above 40: - 80
    EXPECT(mapwin_tile_column(40, 32, &w, 80, 0), 40);  // 40 is not above 40: kept
    // pixel_to_tile (0x463040), level ground: squares 56 x 28 from square (10, 20) at pixel (0, 0) on an 80 x 50 map. Pixel
    // (100, 50): guesses 13 and 13 (equal: column 14, row 22; px less 3 half squares, 16), then four steps down the edges, the
    // last with (bottom - top) * px = 224 over (py - top) * span = -168: square (14, 24).
    struct mapwin_grid g = {1000, 800, 10, 20, 0, 0, 56, 28, 28, 14, 80, 50, 0, flat_ground, 0};
    EXPECT(mapwin_pixel_column(100, 50, &g, &x, &y), 0);
    EXPECT(x, 14);
    EXPECT(y, 24);
    EXPECT(mapwin_pixel_column(120, 50, &g, &x, &y), 0);   // guesses 15 and 13: column 14, px 8; the fourth step ends it
    EXPECT(x, 14);
    EXPECT(y, 24);
    EXPECT(mapwin_pixel_column(1000, 50, &g, &x, &y), 1);  // off the window
    EXPECT(mapwin_pixel_column(10, 800, &g, &x, &y), 1);
    g.pixel_left = 20;
    EXPECT(mapwin_pixel_column(10, 50, &g, &x, &y), 1);    // left of the map's first pixel
    // quick_root (0x6290e0): 0 and 1 as they are; 100 from 50: 26, 14, 10, 10 stops at 10; 99: 49, 25, 14, 10, 9, 9 gives 9;
    // 2: 1 then (2 + 1) / 2 = 1 stops at 1.
    EXPECT(mapwin_quick_root(0), 0);
    EXPECT(mapwin_quick_root(1), 1);
    EXPECT(mapwin_quick_root(100), 10);
    EXPECT(mapwin_quick_root(99), 9);
    EXPECT(mapwin_quick_root(2), 1);
    EXPECT(mapwin_quick_root(20000), 141);
    // compute_lighting_table (0x470420): side 0, slope (1, 1): a = b = 100, root of 20000 is 141, -600 / 141 = -4; slope
    // (-3, 0): 900 / 300 = 3; side 1 turns (i, k) to (-k, i): (1, 1) gives (-100, 100), 0; side 2 at (1, 1) gives 4; flat: 0.
    static int8_t lt[4][7][7];
    mapwin_lighting_table(lt);
    EXPECT(lt[0][4][4], -4);
    EXPECT(lt[0][0][3], 3);
    EXPECT(lt[1][4][4], 0);
    EXPECT(lt[2][4][4], 4);
    EXPECT(lt[3][3][3], 0);
    EXPECT(lt[3][4][6], -1);  // (k, -i) = (3, -1): a + b = 200, root of 100000 is 316, -600 / 316 = -1
    // set_center's column (0x46b1f0): (10, 5) differ in parity, 10 even and 5 odd: 11; (79, 4): 78; (-1, 1) share it and
    // wrap to 79 (the column before the wrap kept); on a flat map 80 stays 80.
    int px;
    EXPECT(mapwin_center_column(10, 5, 80, 0, &px), 11);
    EXPECT(mapwin_center_column(79, 4, 80, 0, &px), 78);
    EXPECT(mapwin_center_column(-1, 1, 80, 0, &px), 79);
    EXPECT(px, -1);
    EXPECT(mapwin_center_column(80, 0, 80, 1, &px), 80);
    // focus (0x46b310) for a window other than the Console's: a view from (10, 4), 8 + 9 columns and 6 rows below, on an 80 x
    // 40 round map, margin 2: its right column 26, bottom row 14. (20, 8) is inside: no move.
    struct mapwin_focus_view f = {10, 4, 8, 9, 6, 0, 0, 80, 40, 0, 2};
    EXPECT(mapwin_focus_target(&f, 20, 8, &x, &y), 0);
    // (25, 9): column 25 is within 2 of the right (24): moved, to column 25 kept on row 9's parity (25 -> 24 -> 25).
    EXPECT(mapwin_focus_target(&f, 25, 9, &x, &y), 1);
    EXPECT(x, 25);
    EXPECT(y, 9);
    // (14, 13): row 13 is within 2 of the bottom (12): column 14 moved onto the odd row's parity, 15.
    EXPECT(mapwin_focus_target(&f, 14, 13, &x, &y), 1);
    EXPECT(x, 15);
    EXPECT(y, 13);
    // A view from (70, 15), past the map's 64th column: column 3 is taken as 83, beyond the right (86 wraps to 6, less the
    // margin 4): moved, to 82 (the original keeps the column past the map's width).
    struct mapwin_focus_view fw = {70, 15, 8, 9, 6, 0, 0, 80, 40, 0, 2};
    EXPECT(mapwin_focus_target(&fw, 3, 20, &x, &y), 1);
    EXPECT(x, 82);
    EXPECT(y, 20);
    // A flat map, margin 4 (a window without buttons): (1, 1) clamped to column 4 then 5 for the odd row, the row to 4 and the
    // column back to 4; row 4 is at the top's margin: moved.
    struct mapwin_focus_view ff = {0, 0, 8, 9, 6, 0, 0, 80, 40, 1, 4};
    EXPECT(mapwin_focus_target(&ff, 1, 1, &x, &y), 1);
    EXPECT(x, 4);
    EXPECT(y, 4);
    // With the view smaller than the window both ways (pixel offsets set) nothing moves it.
    ff.pixel_left = ff.pixel_top = 5;
    EXPECT(mapwin_focus_target(&ff, 1, 1, &x, &y), 0);
    // gen_terrain_poly's square unit (0x463401): (50 * zoom + 800) / 16 or scale * 50 / div, plus one, over 4, toward zero.
    EXPECT(mapwin_terrain_unit(0, 0, 16), 12);
    EXPECT(mapwin_terrain_unit(-8, 0, 16), 6);
    EXPECT(mapwin_terrain_unit(-16, 0, 16), 0);
    EXPECT(mapwin_terrain_unit(-17, 0, 16), 0);   // -50 / 16 = -3, -2 / 4 = 0
    EXPECT(mapwin_terrain_unit(-20, 0, 16), -2);  // -200 / 16 = -12, -11 / 4 = -2
    EXPECT(mapwin_terrain_unit(5, 24, 16), 19);   // the zoomed scale wins: 75 + 1 over 4
    // Points from offset tables (0x463e99).
    int32_t tx[3] = {0, 1, -1}, ty[3] = {0, 2, 1}, pts[3][2];
    mapwin_terrain_points(tx, ty, 3, 8, 4, 100, 50, pts);
    EXPECT(pts[1][0], 108);
    EXPECT(pts[1][1], 58);
    EXPECT(pts[2][0], 92);
    EXPECT(pts[2][1], 54);
    // The coast's quads (0x46447d): quad (t + 1) & 3 from triangle t and the next one's second and third points.
    int32_t tri[12][2], quads[4][4][2];
    for (int k = 0; k < 12; k++) tri[k][0] = k, tri[k][1] = 100 + k;
    tri[1][0] = -3, tri[2][0] = -2;
    mapwin_terrain_quads(tri, quads);
    EXPECT(quads[1][0][0], 0);
    EXPECT(quads[1][0][1], 100);
    EXPECT(quads[1][1][0], -3);   // (-3 + -2) >> 1, rounded down
    EXPECT(quads[1][1][1], 101);  // (101 + 102) >> 1
    EXPECT(quads[1][2][0], -2);
    EXPECT(quads[1][3][0], 4);    // (4 + 5) >> 1
    EXPECT(quads[1][3][1], 104);
    EXPECT(quads[0][0][0], 9);    // triangle 3's first point
    EXPECT(quads[0][3][0], -3);   // triangle 0's second and third
    EXPECT(quads[0][3][1], 101);
    // The sides that meet the sea (0x463be0).
    int32_t coast[4] = {0, 0, 0, 0};
    mapwin_terrain_coast(0x1, coast);  // neighbour 0: side 1 gets 4, side 2 gets 1
    EXPECT(coast[1], 4);
    EXPECT(coast[2], 1);
    mapwin_terrain_coast(0x2, coast);  // neighbour 1: side 2 gets 2
    EXPECT(coast[2], 3);
    mapwin_terrain_coast(0xc0, coast);  // 6: side 0 gets 4, side 1 gets 1; 7: side 1 gets 2
    EXPECT(coast[0], 4);
    EXPECT(coast[1], 7);
    EXPECT(coast[3], 0);
    // The influence lines' distance (0x465755).
    EXPECT(mapwin_terrain_distance(3, 1), 2);
    EXPECT(mapwin_terrain_distance(0, 0), 0);
    EXPECT(mapwin_terrain_distance(2, 2), 2);
    EXPECT(mapwin_terrain_distance(5, 0), 4);
    EXPECT(mapwin_terrain_distance(1, 3), 2);
    // The border marks (0x4651c7).
    uint8_t marks[10];
    mapwin_terrain_borders(0x1, 2, marks);
    EXPECT(marks[8], 3);
    EXPECT(marks[2], 3);
    EXPECT(marks[1], 3);
    EXPECT(marks[0], 0);
    mapwin_terrain_borders(0x48, 0, marks);  // 3: byte 4; 6: bytes 6, 8, 7
    EXPECT(marks[4], 1);
    EXPECT(marks[6], 1);
    EXPECT(marks[7], 1);
    EXPECT(marks[8], 1);
    EXPECT(marks[5], 0);
    EXPECT(marks[9], 0);
    // The base names' places (0x468076): 7 * 5 / 2 = 17 below, the step to the right; a second line one line lower.
    int nx, ny;
    mapwin_name_place(5, 12, 0, 100, 40, &nx, &ny);
    EXPECT(nx, 112);
    EXPECT(ny, 57);
    mapwin_name_place(4, 10, 9, 0, 0, &nx, &ny);
    EXPECT(nx, 10);
    EXPECT(ny, 23);
    // dest_line's straight-line distance (0x467430): on a map 80 wide (half 40) that wraps, 75 and 4 are 9 columns apart.
    EXPECT(mapwin_square_span(75, 10, 4, 12, 80, 40, 0), 11);
    EXPECT(mapwin_square_span(75, 10, 4, 12, 80, 40, 1), 73);   // flat: the long way
    EXPECT(mapwin_square_span(40, 10, 0, 10, 80, 40, 0), 40);   // exactly half: not turned round
    EXPECT(mapwin_square_span(3, 5, 3, 5, 80, 40, 0), 0);
    // direct_dest_line's colours and shadows (0x4672c0).
    int sx, sy;
    EXPECT(mapwin_line_color(0, 7, 0, &sx, &sy), 0xfa);
    EXPECT(sx, 0);
    EXPECT(sy, 0);
    EXPECT(mapwin_line_color(1, 7, 0, &sx, &sy), 0xfe);
    EXPECT(sx, 1);
    EXPECT(sy, 1);
    EXPECT(mapwin_line_color(1, 7, 1, &sx, &sy), 0xfe);  // on the box: no shadow
    EXPECT(sx, 0);
    EXPECT(mapwin_line_color(2, 7, 0, &sx, &sy), 0xf9);
    EXPECT(sy, -1);
    EXPECT(sx, 0);
    EXPECT(mapwin_line_color(3, 7, 0, &sx, &sy), 7);     // another kind: the first square's row
    // on_nc_left_down's buttons (0x46f700): the strip from 933 (a window 1024 wide).
    EXPECT(mapwin_frame_button(933, 14, 933), 3);
    EXPECT(mapwin_frame_button(949, 30, 933), 3);
    EXPECT(mapwin_frame_button(950, 20, 933), -1);  // the gap between buttons
    EXPECT(mapwin_frame_button(954, 20, 933), 2);
    EXPECT(mapwin_frame_button(980, 20, 933), 1);
    EXPECT(mapwin_frame_button(1012, 20, 933), 0);
    EXPECT(mapwin_frame_button(1013, 20, 933), -1);
    EXPECT(mapwin_frame_button(980, 31, 933), -1);   // below the strip
    EXPECT(mapwin_frame_button(980, 13, 933), -1);

    // mapwin_init_2's flags (0x470d40..0x470d6c) and a far spare window's rectangle (0x470bde).
    EXPECT(mapwin_window_flags(0, 0, 0), 0x20000430);   // the Console
    EXPECT(mapwin_window_flags(0, 2, 0), 0x20010430);   // a spare window
    EXPECT(mapwin_window_flags(2, 0, 0), 0x20000430);   // the base screen's
    EXPECT(mapwin_window_flags(3, 0, 0), 0x400020);     // the plan window's
    EXPECT(mapwin_window_flags(1, 0, 1), 0x60400421);   // the world map's: bit 0x10 off, 0x40400001 on
    EXPECT(mapwin_window_flags(3, 0, 1), 0x40400021);
    int32_t r[4];
    mapwin_spare_rect(3, r);
    EXPECT(r[0], 120);
    EXPECT(r[1], 120);
    EXPECT(r[2], 520);
    EXPECT(r[3], 520);
    if (failures) printf("%d failures\n", failures);
    else printf("ui_mapwin: all passed\n");
    return failures != 0;
}
