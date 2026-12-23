// Unit test for the interlude player's pure parts (src/ui/interlude.c): no game files needed. The numbers are those the
// original's show (0x45f2e0) gives, worked out by hand from the disassembly.
#include <stdio.h>

#include "../src/ui/interlude.h"

static int failures;
static void expect_rect(int line, const int32_t *r, int left, int top, int right, int bottom) {
    if (r[0] != left || r[1] != top || r[2] != right || r[3] != bottom) {
        printf("FAIL line %d: {%d, %d, %d, %d}, expected {%d, %d, %d, %d}\n", line, r[0], r[1], r[2], r[3], left, top, right, bottom);
        failures++;
    }
}
#define EXPECT_RECT(r, l, t, rr, b) expect_rect(__LINE__, (r), l, t, rr, b)

int main(void) {
    // An 800 by 600 screen: a sixth off each side (133, truncated) and the top and bottom, a third of the rest off the right,
    // and the left kept at 25.
    int32_t r[4] = {0, 0, 800, 600};
    interlude_text_rect_1(r);
    EXPECT_RECT(r, 25, 100, 489, 500);
    int32_t big[4] = {0, 0, 1024, 768};
    interlude_text_rect_1(big);
    EXPECT_RECT(big, 25, 128, 626, 640);
    // A narrow area whose left stays under 25.
    int32_t small[4] = {0, 0, 120, 60};
    interlude_text_rect_1(small);
    EXPECT_RECT(small, 20, 10, 74, 50);

    // The text's height centred: moved down 50 for the lower chapters, odd and negative halves truncated.
    int32_t a[4] = {25, 100, 489, 500};
    interlude_text_rect_2(a, 1, 101);
    EXPECT_RECT(a, 25, 299, 489, 699);
    int32_t b[4] = {25, 100, 489, 500};
    interlude_text_rect_2(b, 0, 500);
    EXPECT_RECT(b, 25, 50, 489, 450);
    int32_t c[4] = {25, 100, 489, 500};
    interlude_text_rect_2(c, 0, 401);
    EXPECT_RECT(c, 25, 100, 489, 500);

    if (failures) return 1;
    printf("ui_interlude: all passed\n");
    return 0;
}
