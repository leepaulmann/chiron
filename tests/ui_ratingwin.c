// Unit test for the ratings window's pure parts (src/ui/ratingwin.c): no game files needed. The numbers are those the
// original's code gives (RatingWin_init's rectangle table and sizes, RatingWin_on_redraw's page rectangles and list lines),
// worked out by hand from the disassembly.
#include <stdio.h>

#include "../src/ui/ratingwin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

static void expect_rect(int line, const char *what, const int32_t *r, int left, int top, int right, int bottom) {
    if (r[0] != left || r[1] != top || r[2] != right || r[3] != bottom) {
        printf("FAIL line %d: %s = {%d, %d, %d, %d}, expected {%d, %d, %d, %d}\n", line, what, r[0], r[1], r[2], r[3], left, top, right,
               bottom);
        failures++;
    }
}
#define EXPECT_RECT(r, l, t, rr, b) expect_rect(__LINE__, #r, (r), l, t, rr, b)

int main(void) {
    struct ratingwin_size s;
    ratingwin_size(&s, 0);
    EXPECT(s.x, 0);
    EXPECT(s.clip_right, 0x320);
    EXPECT(s.clip_bottom, 0x258);
    EXPECT(s.width, 0x320);
    ratingwin_size(&s, 1);
    EXPECT(s.x, 0x77);
    EXPECT(s.y, 0x50);
    EXPECT(s.clip_right, 0x397);
    EXPECT(s.clip_bottom, 0x2a8);
    EXPECT(s.width, 0x400);
    EXPECT(s.height, 0x300);

    EXPECT(ratingwin_line_height(-1, 14, 20), 14);
    EXPECT(ratingwin_line_height(2, 14, 20), 22);
    EXPECT(ratingwin_line_height(0, 14, 20), 20);

    int32_t r[RATING_RECTS][4];
    ratingwin_rects(r, 0, 0);
    EXPECT_RECT(r[0], 0x13a, 0x19, 0x301, 0x235);
    EXPECT_RECT(r[2], 0x289, 0x239, 0x301, 0x24d);
    EXPECT_RECT(r[5], 0x16c, 0x239, 0x27a, 0x24d);
    ratingwin_rects(r, 0x77, 0x50);
    EXPECT_RECT(r[1], 0x14c + 0x77, 0x26 + 0x50, 0x2f0 + 0x77, 0x22e + 0x50);
    EXPECT_RECT(r[4], 0x1e + 0x77, 0x13e + 0x50, 0x11e + 0x77, 0x1b0 + 0x50);

    int32_t p[4] = {0, 0, 0, 0};
    EXPECT(ratingwin_page_rect(p, 3, 0, 0), 0);
    EXPECT_RECT(p, 0, 0, 0, 0);
    EXPECT(ratingwin_page_rect(p, 1, 10, 20), 1);
    EXPECT_RECT(p, 10 + 0x15b, 20 + 0x1f6, 10 + 0x15b + 0x187, 20 + 0x1f6 + 0x26);
    EXPECT(ratingwin_page_rect(p, 2, 0, 0), 1);
    EXPECT_RECT(p, 0x136, 0x1a5, 0x136 + 0x1cb, 0x1a5 + 0x32);
    EXPECT(ratingwin_page_rect(p, 8, 0, 0), 1);
    EXPECT_RECT(p, 0x13c, 0x1df, 0x13c + 0x1c1, 0x1df + 0x54);

    // The list's lines stack upwards: a 14-high line over a previous top of 100 spans 80 to 94.
    ratingwin_line_rect(p, 5, 300, 100, 14);
    EXPECT_RECT(p, 5, 80, 305, 94);

    if (failures) return 1;
    printf("ui_ratingwin: ok\n");
    return 0;
}
