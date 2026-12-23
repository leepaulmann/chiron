// Unit test for the comm window's pure parts (src/ui/diplopop.c): no game files needed. The numbers are those the original's code
// gives (init's nine boxes, start's flic name and place, the group call's code), worked out by hand from the disassembly.
#include <stdio.h>

#include "../src/ui/diplopop.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

static void expect_rect(int line, const char *what, struct ui_rect r, int left, int top, int right, int bottom) {
    if (r.left != left || r.top != top || r.right != right || r.bottom != bottom) {
        printf("FAIL line %d: %s = {%d, %d, %d, %d}, expected {%d, %d, %d, %d}\n", line, what, r.left, r.top, r.right, r.bottom, left,
               top, right, bottom);
        failures++;
    }
}
#define EXPECT_RECT(r, l, t, rr, b) expect_rect(__LINE__, #r, (r), l, t, rr, b)

int main(void) {
    // The five panels (A to E, as at 0x7af5a0), and the two rectangles at 0x7af2ac and 0x7af2bc.
    const int32_t panel[20] = {0, 600, 300, 768, 300, 600, 500, 700, 0, 0, 0, 0, 500, 600, 700, 700, 700, 600, 1024, 768};
    const int32_t a[4] = {10, 20, 30, 40}, b[4] = {50, 60, 70, 80};
    struct diplopop_layout l;
    diplopop_layout(&l, panel, a, b, 0x30);
    // Button 2: B's right less b's right plus B's left; a's top and bottom; a's left less 3.
    EXPECT_RECT(l.b2, 730, 20, 7, 40);
    // The headquarters panel: B inset by 4, its bottom 6 above button 2's top.
    EXPECT_RECT(l.list, 304, 604, 496, 14);
    EXPECT_RECT(l.buttons, 504, 604, 696, 696);
    // E inset by 7 (707, 607, 1017, 761): halved at (1017 - 707 + 3) / 2 + 707 - 3 = 860; the buttons 0x14 high at its foot, the
    // second moved by 860 - 707 + 3; the pair panel's bottom 0x17 above E's inset foot.
    EXPECT_RECT(l.b0, 707, 741, 860, 761);
    EXPECT_RECT(l.b1, 863, 741, 1016, 761);
    EXPECT_RECT(l.pair, 707, 607, 1017, 738);
    // The info box: as wide as the flic plus 2, at A's right less 4.
    EXPECT_RECT(l.info, 246, 604, 296, 764);
    EXPECT_RECT(l.title, 4, 604, 243, 624);
    EXPECT_RECT(l.logo, 4, 626, 243, 764);

    // Halving rounds toward zero: (4 - 10 + 3) / 2 is -1, not -2.
    EXPECT(diplopop_mid(707, 1017), 860);
    EXPECT(diplopop_mid(10, 4), 6);

    // The friction's level: times 3 over 20 toward zero, kept to 0..2.
    EXPECT(diplopop_friction_level(0), 0);
    EXPECT(diplopop_friction_level(6), 0);
    EXPECT(diplopop_friction_level(7), 1);
    EXPECT(diplopop_friction_level(14), 2);
    EXPECT(diplopop_friction_level(100), 2);
    EXPECT(diplopop_friction_level(-7), 0);

    EXPECT(diplopop_code(0x3ee), 6);
    EXPECT(diplopop_code(0x3ef), 7);
    EXPECT(diplopop_code(0x3e8), 0x3e8);
    EXPECT(diplopop_code(5), 5);

    int x, y;
    diplopop_leader_at(&l.info, &x, &y);
    EXPECT(x, 247);
    EXPECT(y, 645);
    struct ui_rect odd = {0, 10, 0, 3};
    diplopop_leader_at(&odd, &x, &y);
    EXPECT(y, 10);  // (3 - 10) / 4 is -1 toward zero

    if (failures) return 1;
    printf("ui_diplopop: all passed\n");
    return 0;
}
