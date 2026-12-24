// The popup core's pure parts (src/ui/basepop.c); the numbers are worked out from the disassembly.
#include <stdio.h>
#include <stdlib.h>

#include "../src/ui/basepop.h"

static int failures;
#define CHECK(c)                                                    \
    do {                                                            \
        if (!(c)) {                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); \
            failures++;                                             \
        }                                                           \
    } while (0)

static void test_line_kind(void) {
    int k;
    char a[] = "plain", b[] = "^centred", c[] = "^^two", d[] = "^^^three", e[] = "^";
    CHECK(basepop_line_kind(a, &k) == a && k == 0);
    CHECK(basepop_line_kind(b, &k) == b + 1 && k == 1);
    CHECK(basepop_line_kind(c, &k) == c + 2 && k == 2);
    CHECK(basepop_line_kind(d, &k) == d + 3 && k == 2);
    CHECK(basepop_line_kind(e, &k) == e + 1 && k == 3);
}

static void test_scaled(void) {
    CHECK(basepop_scaled(300, 0, 0, 1024) == 450);
    CHECK(basepop_scaled(301, 0, 0, 1280) == 451);  // (3 * 301) / 2, truncated
    CHECK(basepop_scaled(-3, 0, 0, 1024) == -4);    // a signed division: -9 / 2
    CHECK(basepop_scaled(300, 0, 0, 800) == 300);
    CHECK(basepop_scaled(300, 1, 0, 1024) == 300);
    CHECK(basepop_scaled(300, 0, 0x400, 1024) == 300);
}

static void test_place(void) {
    CHECK(basepop_place(0x1000, -400, 1024) == 312);  // centred: (1024 - 400) / 2
    CHECK(basepop_place(-10, -400, 1024) == 614);     // from the right: 1024 - 400 - 10
    CHECK(basepop_place(50, -400, 1024) == 50);
    CHECK(basepop_place(0x1000, -301, 0) == -151);    // an arithmetic shift, as the original's sar
    CHECK(basepop_place(-5, 200, 0) == 195);
}

static void test_part(void) {
    CHECK(basepop_part(1) == 0 && basepop_part(2) == 1 && basepop_part(4) == 2 && basepop_part(8) == 3 && basepop_part(16) == 4);
    CHECK(basepop_part(0) == -1 && basepop_part(3) == -1 && basepop_part(32) == -1 && basepop_part(-1) == -1);
}

static void test_button_xs(void) {
    int x[3];
    basepop_button_xs(20, 110, 2, 3, 1, x);
    CHECK(x[0] == 240 && x[1] == 20 && x[2] == 240);
    basepop_button_xs(-20, 110, 2, 3, 1, x);
    CHECK(x[0] == -130 && x[1] == -240 && x[2] == -20);
    basepop_button_xs(20, 110, 2, 3, 0, x);
    CHECK(x[0] == 20);
}

int main(void) {
    test_line_kind();
    test_scaled();
    test_place();
    test_part();
    test_button_xs();
    if (failures) fprintf(stderr, "%d failures\n", failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
