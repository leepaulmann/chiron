// Unit test for the map window's pure parts (src/ui/mapwin.c): no game files needed. The answers are those of the original's
// clear (0x462870), worked out from the disassembly.
#include <stdio.h>

#include "../src/ui/mapwin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    int x, y;
    mapwin_middle(80, 40, &x, &y);  // 40, 20: the same parity
    EXPECT(x, 40);
    EXPECT(y, 20);
    mapwin_middle(80, 42, &x, &y);  // row 21 is odd: column 41
    EXPECT(x, 41);
    EXPECT(y, 21);
    mapwin_middle(82, 40, &x, &y);  // column 41, row 20: column 40
    EXPECT(x, 40);
    EXPECT(y, 20);
    mapwin_middle(7, 5, &x, &y);    // 3, 2: column 2
    EXPECT(x, 2);
    EXPECT(y, 2);
    if (failures) printf("%d failures\n", failures);
    else printf("ui_mapwin: all passed\n");
    return failures != 0;
}
