// Unit test for the message list's pure helpers (src/ui/messagewin.c): no game files needed. The numbers are worked out by hand from
// the original's add_base, the click handler, the picture's draw and the text writer.
#include <stdio.h>

#include "../src/ui/messagewin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    // Base 7 is 0x40000007; the square (5, 3) on a map 0x50 wide is 0x50 * 3 + 5 = 0xf5 with bit 31.
    EXPECT(messagewin_base_id(7), 0x40000007);
    EXPECT(messagewin_tile_id(5, 3, 0x50), (int32_t)0x800000f5);

    int a = -1, b = -1;
    EXPECT(messagewin_decode(0x40000007, 0x50, &a, &b), MW_TARGET_BASE);
    EXPECT(a, 7);
    EXPECT(messagewin_decode(0x20000000 | 0x10000000, 0x50, &a, &b), MW_TARGET_NONE);
    EXPECT(messagewin_decode((int32_t)0x800000f5, 0x50, &a, &b), MW_TARGET_TILE);
    EXPECT(a, 5);
    EXPECT(b, 3);
    // Bit 30 outranks bit 29, and only bit 30 is cut off the base's number; an id with neither and no bit 31 is a square too.
    EXPECT(messagewin_decode(0x60000009, 0x50, &a, &b), MW_TARGET_BASE);
    EXPECT(a, 0x20000009);
    EXPECT(messagewin_decode(0x00000051, 0x50, &a, &b), MW_TARGET_TILE);
    EXPECT(a, 1);
    EXPECT(b, 1);
    // A base id with bit 31 too stays negative once bit 30 is cut off: no base.
    EXPECT(messagewin_decode((int32_t)0xc0000003, 0x50, &a, &b), MW_TARGET_BASE);
    EXPECT(a, (int32_t)0x80000003);

    // The picture: top 10, line 20 high, sprite 8 high: 10 + (20 - 8) / 2 = 16. An odd gap rounds toward zero: 10 + (19 - 8) / 2 = 15,
    // and a negative one the same way: 10 + (5 - 8) / 2 = 9.
    EXPECT(messagewin_icon_y(10, 20, 8), 16);
    EXPECT(messagewin_icon_y(10, 19, 8), 15);
    EXPECT(messagewin_icon_y(10, 5, 8), 9);

    EXPECT(messagewin_wants_go(1), 1);
    EXPECT(messagewin_wants_go(2), 0);
    EXPECT(messagewin_wants_go(3), 1);
    EXPECT(messagewin_wants_go(-1), 1);
    EXPECT(messagewin_wants_delete(1), 0);
    EXPECT(messagewin_wants_delete(2), 1);
    EXPECT(messagewin_wants_delete(3), 1);
    EXPECT(messagewin_wants_delete(-1), 1);

    EXPECT(messagewin_second_color(0x10000000), 0);
    EXPECT(messagewin_second_color(0x10000001), 1);
    EXPECT(messagewin_second_color(0x40000001), 0);
    EXPECT(messagewin_second_color(0x30000000), 1);
    EXPECT(messagewin_second_color(0), 0);

    if (failures) return 1;
    printf("ui_messagewin: all passed\n");
    return 0;
}
