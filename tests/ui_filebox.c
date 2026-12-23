// Unit test for the file box's layout helpers (src/ui/filebox.c): no game files needed. The numbers are worked out by hand from
// the original's init (0x407410), its two runs (0x407920, 0x407a80) and its list-selection handler (0x407d90).
#include <stdio.h>

#include "../src/ui/filebox.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

static void expect_rect(int line, const char *what, struct ui_rect r, int left, int top, int right, int bottom) {
    check_(line, what, r.left == left && r.top == top && r.right == right && r.bottom == bottom, 1);
    if (r.left != left || r.top != top || r.right != right || r.bottom != bottom)
        printf("  %s = {%d, %d, %d, %d}, expected {%d, %d, %d, %d}\n", what, r.left, r.top, r.right, r.bottom, left, top, right, bottom);
}
#define EXPECT_RECT(r, l, t, rr, b) expect_rect(__LINE__, #r, (r), l, t, rr, b)

int main(void) {
    // The window on a 1024 by 768 screen above a 256-pixel panel: over the main screen 394 by 401, 23 pixels left of centre,
    // 26 + 375 above the panel; elsewhere 334 by 393, centred, 27 + 375 above it.
    struct filebox_place p;
    filebox_place(1, 1024, 768, 256, &p);
    EXPECT(p.x, 331), EXPECT(p.y, 111), EXPECT(p.w, 394), EXPECT(p.h, 401);
    filebox_place(0, 1024, 768, 256, &p);
    EXPECT(p.x, 354), EXPECT(p.y, 110), EXPECT(p.w, 334), EXPECT(p.h, 393);
    // The centring halves toward zero, as the original's cdq/sub/sar does.
    filebox_place(0, 301, 768, 256, &p);
    EXPECT(p.x, -7);
    filebox_place(0, 1023, 768, 256, &p);
    EXPECT(p.x, 353);

    // The widget's set-up block over the main screen (margins 0x17 and 0x1a) and elsewhere (0 and 0x1b, everything 9 further).
    struct filebox_layout l;
    filebox_layout(1, &l);
    EXPECT(l.flags, 0);
    EXPECT_RECT(l.list, 28, 32, 333, 320);
    EXPECT_RECT(l.name, 31, 322, 331, 342);
    EXPECT_RECT(l.button_a, 33, 348, 179, 370);
    EXPECT_RECT(l.button_b, 182, 348, 329, 370);
    filebox_layout(0, &l);
    EXPECT(l.flags, 0x80020);
    EXPECT_RECT(l.list, 14, 42, 319, 330);
    EXPECT_RECT(l.name, 17, 332, 317, 352);
    EXPECT_RECT(l.button_a, 19, 358, 165, 380);
    EXPECT_RECT(l.button_b, 168, 358, 315, 380);

    // The frames: over the main screen the outer one is cut 0x17 from the left and 0x37 from the right and runs 10 below the
    // client area, the inner one 3 inside it; elsewhere the outer one is the client area and the inner one 12 inside.
    struct ui_rect outer, inner;
    filebox_frames(1, (struct ui_rect){0, 0, 394, 401}, &outer, &inner);
    EXPECT_RECT(outer, 23, 0, 339, 411);
    EXPECT_RECT(inner, 26, 3, 336, 408);
    filebox_frames(0, (struct ui_rect){0, 0, 334, 393}, &outer, &inner);
    EXPECT_RECT(outer, 0, 0, 334, 393);
    EXPECT_RECT(inner, 12, 12, 322, 381);

    // The title's box: 6 inside the frame's sides and top, 0x14 high.
    EXPECT_RECT(filebox_title_rect(1, (struct ui_rect){0, 0, 394, 401}), 29, 6, 333, 26);
    EXPECT_RECT(filebox_title_rect(0, (struct ui_rect){0, 0, 334, 393}), 15, 15, 319, 35);

    // Finding the chosen item in a ring of five.
    int forward, idx;
    EXPECT(filebox_seek(3, 5, &forward, &idx), 3), EXPECT(forward, 1), EXPECT(idx, 3);
    EXPECT(filebox_seek(0, 5, &forward, &idx), 0), EXPECT(forward, 1), EXPECT(idx, 0);
    EXPECT(filebox_seek(4, 5, &forward, &idx), 4);
    EXPECT(filebox_seek(5, 5, &forward, &idx), -1);  // past the end: left alone
    EXPECT(filebox_seek(0, 0, &forward, &idx), -1);  // an empty list
    EXPECT(filebox_seek(-2, 5, &forward, &idx), 2), EXPECT(forward, 0), EXPECT(idx, 3);  // back from the head
    EXPECT(filebox_seek(-5, 5, &forward, &idx), 5), EXPECT(idx, 0);
    EXPECT(filebox_seek(-6, 5, &forward, &idx), 0), EXPECT(idx, -1);  // further back than the ring: the head, index left alone

    if (failures) return 1;
    puts("ui_filebox: all passed");
    return 0;
}
