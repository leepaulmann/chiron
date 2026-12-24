// The pure parts of src/ui/listui.c: a StringList line's kind from its carets, and the Scroll's rectangle helper (0x606f00);
// the cases are worked out from the disassembly.
#include <stdio.h>
#include <string.h>

#include "../src/ui/listui.h"

static int failures;
#define CHECK(c)                                                    \
    do {                                                            \
        if (!(c)) {                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); \
            failures++;                                             \
        }                                                           \
    } while (0)

static void test_line_kind(void) {
    char plain[] = "text", one[] = "^text", alone[] = "^", two[] = "^^text", three[] = "^^^text", empty2[] = "^^";
    char *t;
    CHECK(stringlist_line_kind(plain, &t) == 0 && t == plain);
    CHECK(stringlist_line_kind(one, &t) == 1 && t == one + 1);
    CHECK(stringlist_line_kind(alone, &t) == 3 && t == alone + 1);
    CHECK(stringlist_line_kind(two, &t) == 2 && t == two + 2);
    CHECK(stringlist_line_kind(three, &t) == 2 && t == three + 3);
    CHECK(stringlist_line_kind(empty2, &t) == 2 && t == empty2 + 2);
}

static void test_inflate(void) {
    int32_t r[4] = {0, 0, 16, 16};
    scroll_rect_inflate(r, -1, -1);  // as Scroll's init shrinks the thumb inside a frame
    CHECK(r[0] == 1 && r[1] == 1 && r[2] == 15 && r[3] == 15);
    scroll_rect_inflate(r, 2, 3);
    CHECK(r[0] == -1 && r[1] == -2 && r[2] == 17 && r[3] == 18);
}

int main(void) {
    test_line_kind();
    test_inflate();
    if (failures) return 1;
    printf("ui_listui: ok\n");
    return 0;
}
