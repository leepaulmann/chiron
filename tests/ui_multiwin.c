// Unit test for the Commlink panel's layout and row text (src/ui/multiwin.c): no game files needed. The numbers are worked out from the
// original's set-up (0x479f90: the height and the window's place) and row drawing (0x478630: the number, ". " and the name).
#include <stdio.h>
#include <string.h>

#include "../src/ui/multiwin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    // multi.pcx's pieces: rows 0x12 high, the bottom edge 0x18, the top edge 6.
    EXPECT(multiwin_height(0x12, 0x18, 6), 0x12 * 7 + 0x18 + 6);
    EXPECT(multiwin_height(0, 0, 0), 0);

    int x, y;
    // 1024 by 768: at the right edge, the bottom 0xff above the screen's.
    multiwin_place(1024, 768, 0x8a, 156, &x, &y);
    EXPECT(x, 1024 - 0x8a);
    EXPECT(y, 768 - 0xff - 156);
    // A wider screen: the right edge of a centred 1024.
    multiwin_place(1280, 1024, 0x8a, 156, &x, &y);
    EXPECT(x, (1280 + 1024) / 2 - 0x8a);
    EXPECT(y, 1024 - 0xff - 156);
    // 800 wide: at its right edge, the bottom at 0x166 whatever the height of the screen.
    multiwin_place(800, 600, 0x8a, 156, &x, &y);
    EXPECT(x, 800 - 0x8a);
    EXPECT(y, 0x166 - 156);
    // An odd sum is halved towards zero.
    multiwin_place(1025, 768, 0x8a, 156, &x, &y);
    EXPECT(x, 1024 - 0x8a);

    char s[64];
    multiwin_row_text(s, 3, ". ", "A Leader");
    EXPECT(strcmp(s, "3. A Leader"), 0);
    multiwin_row_text(s, 12, "-", "");
    EXPECT(strcmp(s, "12-"), 0);

    if (failures) return 1;
    printf("ui_multiwin: ok\n");
    return 0;
}
