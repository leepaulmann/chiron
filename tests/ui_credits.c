// Unit test for the credits screen's pure parts (src/ui/credits.c): no game files needed. The numbers are those the original's
// step (0x428c00) gives, worked out by hand from the disassembly.
#include <stdio.h>

#include "../src/ui/credits.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    int first, y;
    // A window 400 rows high, lines 16 apart: the text starts below the window and moves up a row a step.
    credits_scroll(0, 400, 16, &first, &y);
    EXPECT(first, 0), EXPECT(y, 400);
    credits_scroll(400, 400, 16, &first, &y);
    EXPECT(first, 0), EXPECT(y, 0);
    credits_scroll(415, 400, 16, &first, &y);  // the first line not yet wholly gone
    EXPECT(first, 0), EXPECT(y, -15);
    credits_scroll(416, 400, 16, &first, &y);
    EXPECT(first, 1), EXPECT(y, 0);
    credits_scroll(430, 400, 16, &first, &y);  // (the remainder keeps the dividend's sign)
    EXPECT(first, 1), EXPECT(y, -14);
    credits_scroll(1000, 400, 16, &first, &y);
    EXPECT(first, 37), EXPECT(y, -8);

    // The fade's bands: two rows from the top and from the bottom edge, colour 0 turned to 7 at the edges down to 0.
    int top, bottom, to;
    credits_fade(0, 400, &top, &bottom, &to);
    EXPECT(top, 0), EXPECT(bottom, 399), EXPECT(to, 7);
    credits_fade(7, 400, &top, &bottom, &to);
    EXPECT(top, 14), EXPECT(bottom, 385), EXPECT(to, 0);

    if (failures) return 1;
    printf("ui_credits: all passed\n");
    return 0;
}
