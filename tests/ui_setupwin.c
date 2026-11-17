// Unit test for the pop-up list's pure parts (src/ui/setupwin.c): no game files needed. The numbers are worked out by hand from
// the original's code (UNK1 and UNK2's scaling, do_menu_rightside's window and rectangle arithmetic, draw_item's bands and
// on_key_click's jump table).
#include <stdio.h>
#include <string.h>

#include "../src/ui/setupwin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    // Scaling: a division by 1024 and by 768 that rounds towards zero.
    EXPECT(setupwin_scale_x(1024, 100), 100);
    EXPECT(setupwin_scale_x(800, 100), 78);   // 80000 / 1024 = 78.1
    EXPECT(setupwin_scale_x(800, -100), -78);  // towards zero
    EXPECT(setupwin_scale_x(0, 55), 0);
    EXPECT(setupwin_scale_y(768, 300), 300);
    EXPECT(setupwin_scale_y(600, 100), 78);    // 60000 / 768 = 78.1
    EXPECT(setupwin_scale_y(600, -100), -78);
    EXPECT(setupwin_scale_y(0, 9), 0);

    // The window of four lines (the strip is 0x162 wide, each picture 0x4b high, kept as the negative height).
    struct setupwin_place p;
    setupwin_place(&p, 1024, 768, 0x162, -0x4b, 4, 0);
    EXPECT(p.h, 0x4b * 4);
    EXPECT(p.rows, 4);
    EXPECT(p.x, 1024 - 0x162);
    EXPECT(p.y, 768 - 0x12c);
    // With a title: 0x14 higher plus a row's height more, and a row more to count.
    setupwin_place(&p, 1024, 768, 0x162, -0x4b, 4, 1);
    EXPECT(p.h, 0x4b * 4 + 0x14 + 0x4b);
    EXPECT(p.rows, 5);
    EXPECT(p.y, 768 - p.h);

    // The lines' rectangles step down by a picture; with a title the first one starts below its bar.
    struct ui_rect r;
    setupwin_item_rect(&r, -0x4b, 0, 0);
    EXPECT(r.left, 0xf);
    EXPECT(r.right, 0x12c);
    EXPECT(r.top, 0);
    EXPECT(r.bottom, 0x4b);
    setupwin_item_rect(&r, -0x4b, 0, 2);
    EXPECT(r.top, 0x96);
    EXPECT(r.bottom, 0xe1);
    setupwin_item_rect(&r, -0x4b, 1, 1);
    EXPECT(r.top, 0x14 + 0x4b + 0x4b);
    EXPECT(r.bottom, 0x14 + 0x4b * 3);

    // The text bands.
    struct ui_rect hit = {0xf, 0x4b, 0x12c, 0x96}, t;
    setupwin_item_text_rect(&t, &hit);
    EXPECT(t.left, 0x1b);
    EXPECT(t.top, 0x4b + 0x21);
    EXPECT(t.right, 0x130);
    EXPECT(t.bottom, 0x4b + 0x37);
    setupwin_title_rect(&t);
    EXPECT(t.left, 0x13);
    EXPECT(t.top, 0x21);
    EXPECT(t.right, 0x128);
    EXPECT(t.bottom, 0x37);

    // The keys: Return 0xd, Escape 0x1b, Up 0x26 and Down 0x28 are the window's, the rest (0xe to 0x28 otherwise) are not.
    int n = -9;
    EXPECT(setupwin_key(0xd, 1, 4, &n), SETUPWIN_KEY_PICK);
    EXPECT(setupwin_key(0x1b, 1, 4, &n), SETUPWIN_KEY_CANCEL);
    EXPECT(setupwin_key(0x41, 1, 4, &n), SETUPWIN_KEY_NONE);
    EXPECT(setupwin_key(0x27, 1, 4, &n), SETUPWIN_KEY_NONE);
    EXPECT(setupwin_key(0x26, 2, 4, &n), SETUPWIN_KEY_MOVE);
    EXPECT(n, 1);
    EXPECT(setupwin_key(0x26, 0, 4, &n), SETUPWIN_KEY_MOVE);
    EXPECT(n, 3);  // up from the first goes round to the last
    EXPECT(setupwin_key(0x28, 1, 4, &n), SETUPWIN_KEY_MOVE);
    EXPECT(n, 2);
    EXPECT(setupwin_key(0x28, 3, 4, &n), SETUPWIN_KEY_MOVE);
    EXPECT(n, 0);  // down from the last goes round to the first

    // The picture a line repaints.
    EXPECT(setupwin_picture(-1), 0);
    EXPECT(setupwin_picture(1), 1);
    EXPECT(setupwin_picture(7), 2);

    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("ui_setupwin: all passed\n");
    return 0;
}
