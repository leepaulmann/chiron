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
    if (failures) printf("%d failures\n", failures);
    else printf("ui_mapwin: all passed\n");
    return failures != 0;
}
