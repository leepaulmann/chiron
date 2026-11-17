// Unit test for the new-technology window's pure parts (src/ui/newtechwin.c): no game files needed. The numbers are those the
// original's redraw (0x483950) gives, worked out by hand from the disassembly.
#include <stdio.h>

#include "../src/ui/newtechwin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    struct ui_rect tech = {10, 100, 330, 400}, r;
    // The name's box: in by three at the left, top and right, a line (24 here) high.
    newtechwin_name_rect(&r, &tech, 24);
    EXPECT(r.left, 13);
    EXPECT(r.top, 103);
    EXPECT(r.right, 327);
    EXPECT(r.bottom, 127);
    // The picture's box: from three under the name's line down to three above the bottom.
    newtechwin_picture_box(&r, &tech, 24);
    EXPECT(r.left, 10);
    EXPECT(r.top, 127);
    EXPECT(r.right, 330);
    EXPECT(r.bottom, 397);
    // Centred: (320 - 160) / 2 = 80 across, (270 - 160) / 2 = 55 down.
    int x, y;
    newtechwin_picture_origin(&r, &x, &y);
    EXPECT(x, 90);
    EXPECT(y, 182);
    // A box smaller than the picture: the half is taken toward zero ((100 - 160) / 2 = -30, (51 - 160) / 2 = -54, not -55).
    struct ui_rect small = {5, 7, 105, 58};
    newtechwin_picture_origin(&small, &x, &y);
    EXPECT(x, 5 - 30);
    EXPECT(y, 7 - 54);
    // Grown by three, and taken in by one.
    newtechwin_grow(&r, &tech, 3);
    EXPECT(r.left, 7);
    EXPECT(r.top, 97);
    EXPECT(r.right, 333);
    EXPECT(r.bottom, 403);
    newtechwin_grow(&r, &tech, -1);
    EXPECT(r.left, 11);
    EXPECT(r.bottom, 399);
    if (failures) return 1;
    puts("ok");
    return 0;
}
