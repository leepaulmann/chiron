// Unit test for the number dialog's layout and shade arithmetic (src/ui/numdlg.c): no game files needed. The numbers are worked out
// by hand from the original's integer arithmetic (run 0x5c8e60, on_redraw 0x5c9420) and its clamping (0x5c9520).
#include <stdio.h>

#include "../src/ui/numdlg.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))
#define EXPECT_RECT(r, l, t, rr, b) (EXPECT((r).left, l), EXPECT((r).top, t), EXPECT((r).right, rr), EXPECT((r).bottom, b))

static double same(double x, double y) { (void)y; return x; }
static double square(double x, double y) { (void)y; return x * x; }
static double two(double x, double y) { (void)x, (void)y; return 2.0; }
static double minus(double x, double y) { (void)x, (void)y; return -0.5; }
static double not_a_number(double x, double y) { (void)x, (void)y; return __builtin_nan(""); }

int main(void) {
    struct numdlg_layout l;
    // 1024 by 768: the bar (0xec by 0x20) centred; each part below the one above it, 3 apart.
    numdlg_layout(&l, 1024, 768);
    EXPECT_RECT(l.bar, 394, 368, 630, 400);
    EXPECT_RECT(l.spare, 394, 403, 630, 435);
    EXPECT_RECT(l.slider, 394, 407, 630, 431);  // narrowed by 4 above and below
    EXPECT_RECT(l.ok, 394, 434, 510, 454);       // 0x14 high, (236 + 3) / 2 - 3 = 116 wide
    EXPECT_RECT(l.cancel, 513, 434, 629, 454);
    struct ui_rect box = numdlg_value_box(&l.bar);
    EXPECT_RECT(box, 394, 333, 630, 365);

    // Odd room: the halves rounded towards zero, also when the screen is smaller than the bar.
    numdlg_layout(&l, 1025, 769);
    EXPECT_RECT(l.bar, 394, 368, 630, 400);
    numdlg_layout(&l, 200, 21);
    EXPECT_RECT(l.bar, -18, -5, 218, 27);
    numdlg_layout(&l, 201, 20);
    EXPECT_RECT(l.bar, -17, -6, 219, 26);

    // Shades: the power times 235.99, truncated; clamped to 0 and to 1 (a value that is not a number counts as above 1). The
    // power is a stand-in..
    EXPECT(numdlg_shade(0.5, 1.0, same, 0.0, 1.0, 235.99), 117);  // 117.995
    EXPECT(numdlg_shade(1.0, 1.0, same, 0.0, 1.0, 235.99), 235);
    EXPECT(numdlg_shade(0.0, 2.0, square, 0.0, 1.0, 235.99), 0);
    EXPECT(numdlg_shade(0.5, 2.0, square, 0.0, 1.0, 235.99), 58);  // 58.9975
    EXPECT(numdlg_shade(0.3, 1.0, two, 0.0, 1.0, 235.99), 235);
    EXPECT(numdlg_shade(0.3, 1.0, minus, 0.0, 1.0, 235.99), 0);
    EXPECT(numdlg_shade(0.3, 1.0, not_a_number, 0.0, 1.0, 235.99), 235);

    if (failures) return 1;
    printf("ui_numdlg: ok\n");
    return 0;
}
