// Unit test for the world map's geometry (src/ui/worldwin.c): no game files needed. The numbers are worked out by hand
// from the original's integer arithmetic (on_redraw 0x4c3ec0, pixel_to_square 0x4c43f0, map_to_world 0x4c44e0).
#include <stdio.h>

#include "../src/ui/worldwin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    // The square unit: 50 times the lift scale (6 when it is not positive), plus one, down to a multiple of 4.
    EXPECT(worldwin_square_unit(0, 10), 4);
    EXPECT(worldwin_square_unit(-1, 10), 4);
    EXPECT(worldwin_square_unit(3, 10), 16);  // 15 + 1
    EXPECT(worldwin_square_unit(1, 4), 12);   // 12 + 1 = 13, down to 12

    // The planet's size: half the width times the unit, twice; half the height less two, times the unit.
    int32_t w, h;
    worldwin_planet_size(80, 40, 4, &w, &h);
    EXPECT(w, 320);
    EXPECT(h, 72);
    worldwin_planet_size(81, 41, 4, &w, &h);  // halves rounded down
    EXPECT(w, 320);
    EXPECT(h, 72);

    // Centred in the window.
    int32_t ox, oy;
    worldwin_center(400, 100, 320, 72, &ox, &oy);
    EXPECT(ox, 40);
    EXPECT(oy, 14);
    worldwin_center(401, 101, 320, 72, &ox, &oy);  // odd room: the half rounded towards zero
    EXPECT(ox, 40);
    EXPECT(oy, 14);

    // Stretched over a 200 by 50 window, an 80 by 40 map.
    struct worldwin_geom s = {0, 0, 200, 50, 320, 72, 80, 40, 0};
    int32_t x, y;
    EXPECT(worldwin_pixel_square(&s, 100, 25, &x, &y), 0);
    EXPECT(x, 40);
    EXPECT(y, 20);
    EXPECT(worldwin_pixel_square(&s, 103, 25, &x, &y), 0);  // x 41 is odd: y takes its parity
    EXPECT(x, 41);
    EXPECT(y, 21);
    EXPECT(worldwin_pixel_square(&s, 199, 49, &x, &y), 0);
    EXPECT(x, 79);
    EXPECT(y, 39);
    EXPECT(worldwin_pixel_square(&s, 199, 50, &x, &y), 1);  // off the bottom: written all the same
    EXPECT(x, 79);
    EXPECT(y, 41);
    EXPECT(worldwin_pixel_square(&s, -3, 10, &x, &y), 1);  // -240 / 200 rounds to -1
    EXPECT(x, -1);

    // Centred at (40, 14), a 320 by 72 picture.
    struct worldwin_geom c = {40, 14, 400, 100, 320, 72, 80, 40, 0};
    x = y = -99;
    EXPECT(worldwin_pixel_square(&c, 39, 20, &x, &y), 1);  // left of the picture: nothing written
    EXPECT(x, -99);
    EXPECT(y, -99);
    EXPECT(worldwin_pixel_square(&c, 50, 13, &x, &y), 1);
    EXPECT(worldwin_pixel_square(&c, 360, 20, &x, &y), 1);
    EXPECT(worldwin_pixel_square(&c, 50, 86, &x, &y), 1);
    EXPECT(x, -99);
    EXPECT(worldwin_pixel_square(&c, 40, 14, &x, &y), 0);
    EXPECT(x, 0);
    EXPECT(y, 0);
    EXPECT(worldwin_pixel_square(&c, 359, 85, &x, &y), 0);
    EXPECT(x, 79);
    EXPECT(y, 39);

    // Squares to pixels, stretched.
    int32_t px, py;
    EXPECT(worldwin_square_pixel(&s, 40, 20, &px, &py), 0);
    EXPECT(px, 100);
    EXPECT(py, 25);
    EXPECT(worldwin_square_pixel(&s, -1, 10, &px, &py), 0);  // wrapped to 79
    EXPECT(px, 197);
    EXPECT(py, 12);
    EXPECT(worldwin_square_pixel(&s, 80, 10, &px, &py), 0);  // wrapped to 0
    EXPECT(px, 0);
    EXPECT(worldwin_square_pixel(&s, 160, 10, &px, &py), 1);  // wrapped once only
    EXPECT(worldwin_square_pixel(&s, 10, -5, &px, &py), 0);  // y held to the first row
    EXPECT(px, 25);
    EXPECT(py, 0);
    EXPECT(worldwin_square_pixel(&s, 10, 45, &px, &py), 0);  // and to the last
    EXPECT(py, 48);
    struct worldwin_geom flat = s;
    flat.flat = 1;
    px = py = -99;
    EXPECT(worldwin_square_pixel(&flat, -1, 10, &px, &py), 1);  // a flat map does not wrap
    EXPECT(px, -99);

    // Centred.
    EXPECT(worldwin_square_pixel(&c, 0, 0, &px, &py), 0);
    EXPECT(px, 40);
    EXPECT(py, 14);
    EXPECT(worldwin_square_pixel(&c, 79, 39, &px, &py), 0);
    EXPECT(px, 356);
    EXPECT(py, 84);

    if (failures) return 1;
    printf("ui_worldwin: all passed\n");
    return 0;
}
