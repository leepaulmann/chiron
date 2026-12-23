// The Popup's pure layout parts (src/ui/popup.c); the numbers are worked out from the disassembly.
#include <stdio.h>
#include <stdlib.h>

#include "../src/ui/popup.h"

static int failures;
#define CHECK(c)                                                    \
    do {                                                            \
        if (!(c)) {                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); \
            failures++;                                             \
        }                                                           \
    } while (0)

static void test_style(void) {
    CHECK(popup_style(0) == 0);
    CHECK(popup_style(9999) == 0);
    CHECK(popup_style(50000) == 5);
    CHECK(popup_style(60001) == 6);
    CHECK(popup_style(1000 * 10000 + 0x3ea) == 1000);
    CHECK(popup_style(-1) == 0);  // a signed division, as the original's multiply by 0x68db8bad
}

static void test_picture_room(void) {
    CHECK(popup_picture_room(100, 200, 0, 1024) == 300);
    CHECK(popup_picture_room(400, 400, 0, 1024) == 1024 - 0x16e);
    CHECK(popup_picture_room(400, 400, 0, 800) == 0x1ee);
    CHECK(popup_picture_room(100, 100, 0, 800) == 200);
    CHECK(popup_picture_room(10, 10, 1, 800) == 700);
    CHECK(popup_picture_room(1000, 10, 1, 1280) == 700);
}

static void test_title_rects(void) {
    struct ui_rect outer = {0x1a, 0, 600 - 0x3a, 300}, r[3];
    popup_title_rects(&outer, r);
    CHECK(r[0].left == 0x1b && r[0].top == 4 && r[0].right == 600 - 0x3b && r[0].bottom == 0x1c);
    CHECK(r[1].left == 0x1e && r[1].top == 7 && r[1].right == 600 - 0x3e && r[1].bottom == 0x19);
    CHECK(r[2].left == 0x21 && r[2].top == 10 && r[2].right == 600 - 0x41 && r[2].bottom == 0x16);
    struct ui_rect plain = {9 + 3, 9, 500 - 9 - 3, 200}, p[3];
    popup_title_rects(&plain, p);
    CHECK(p[0].left == 13 && p[0].top == 13 && p[0].right == 487 && p[0].bottom == 9 + 0x1c);
}

static void test_scroll_height(void) {
    // (bottom - b - a - (top + 13) - 44) / step * step + b + a - 10
    CHECK(popup_scroll_height(0, 400, 16, 16, 10) == (400 - 16 - 16 - 13 - 44) / 10 * 10 + 16 + 16 - 10);
    CHECK(popup_scroll_height(0, 400, 16, 16, 10) == 332);
    CHECK(popup_scroll_height(5, 300, 20, 18, 7) == (300 - 18 - 20 - 18 - 44) / 7 * 7 + 38 - 10);
}

int main(void) {
    test_style();
    test_picture_room();
    test_title_rects();
    test_scroll_height();
    if (failures) {
        fprintf(stderr, "%d failures\n", failures);
        return 1;
    }
    printf("ui_popup: ok\n");
    return 0;
}
