// Unit test for the main screen window's pure arithmetic (src/ui/maininterface.c): no game files needed. The numbers are
// worked out by hand from the original's code (restore_back 0x45c290, on_redraw 0x45bc50, the group handler 0x45ccb0).
#include <stdio.h>
#include <string.h>

#include "../src/ui/maininterface.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    // restore_back tiles inside the frame: {4, 0x38, 0xf5, 0x60} is tiled at (5, 0x39), 0xf5 - 1 - 5 = 0xef wide and
    // 0x60 - 1 - 0x39 = 0x26 high.
    int32_t t[4];
    struct ui_rect r = {4, 0x38, 0xf5, 0x60};
    maininterface_tile_rect(&r, 0, t);
    EXPECT(t[0], 5);
    EXPECT(t[1], 0x39);
    EXPECT(t[2], 0xef);
    EXPECT(t[3], 0x26);
    // The second area keeps its left edge: (4, 0x39), 0xf5 - 1 - 4 = 0xf0 wide, the same height.
    maininterface_tile_rect(&r, 1, t);
    EXPECT(t[0], 4);
    EXPECT(t[1], 0x39);
    EXPECT(t[2], 0xf0);
    EXPECT(t[3], 0x26);

    // The panel's box is the area taken in by 4; the date's frame is the union let out by 3.
    struct ui_rect s = maininterface_shrink(&(struct ui_rect){0x105, 0x42, 0x21c, 0xac}, 4);
    EXPECT(s.left, 0x109);
    EXPECT(s.top, 0x46);
    EXPECT(s.right, 0x218);
    EXPECT(s.bottom, 0xa8);
    s = maininterface_shrink(&(struct ui_rect){10, 20, 30, 40}, -3);
    EXPECT(s.left, 7);
    EXPECT(s.bottom, 43);

    // The editor's brushes: below 0x11, the id less 0xb.
    int32_t used[20];
    for (int i = 0; i < 20; i++) used[i] = 1;
    EXPECT(maininterface_editor_brush(0xb, used, 20), 0);
    EXPECT(maininterface_editor_brush(0x10, used, 20), 5);
    // From 0x11 with every entry in use: the count (n - 0x11) and six on.
    EXPECT(maininterface_editor_brush(0x11, used, 20), 6);
    EXPECT(maininterface_editor_brush(0x14, used, 20), 9);
    // Entries 1 and 4 empty: k = 0 is entry 0; k = 1 passes the empty 1 (k becomes 2); k = 3 passes 1 (4) and then 4
    // (5): each empty entry at or below the running count moves it on.
    used[1] = used[4] = 0;
    EXPECT(maininterface_editor_brush(0x11, used, 20), 6);
    EXPECT(maininterface_editor_brush(0x12, used, 20), 8);
    EXPECT(maininterface_editor_brush(0x14, used, 20), 11);
    // An empty entry past the count does not move it: entry 4 empty only, k = 2 stays 2.
    used[1] = 1;
    EXPECT(maininterface_editor_brush(0x13, used, 20), 8);

    if (failures) return 1;
    printf("ui_maininterface: all passed\n");
    return 0;
}
