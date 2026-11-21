// Unit test for the new-technology window's pure parts (src/ui/newtechwin.c): no game files needed. The numbers are those the
// original's redraw (0x483950) gives, worked out by hand from the disassembly.
#include <stdio.h>

#include "../src/ui/newtechwin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    struct ui_rect tech = {10, 100, 330, 400}, r;
    // The name's box: in by three at the left, top and right, a line (24 here) high.
    newtechwin_name_rect(&r, &tech, 24);
    EXPECT(r.left, 13);
    EXPECT(r.top, 103);
    EXPECT(r.right, 327);
    EXPECT(r.bottom, 127);
    // The picture's box: from three under the name's line down to three above the bottom.
    newtechwin_picture_box(&r, &tech, 24);
    EXPECT(r.left, 10);
    EXPECT(r.top, 127);
    EXPECT(r.right, 330);
    EXPECT(r.bottom, 397);
    // Centred: (320 - 160) / 2 = 80 across, (270 - 160) / 2 = 55 down.
    int x, y;
    newtechwin_picture_origin(&r, &x, &y);
    EXPECT(x, 90);
    EXPECT(y, 182);
    // A box smaller than the picture: the half is taken toward zero ((100 - 160) / 2 = -30, (51 - 160) / 2 = -54, not -55).
    struct ui_rect small = {5, 7, 105, 58};
    newtechwin_picture_origin(&small, &x, &y);
    EXPECT(x, 5 - 30);
    EXPECT(y, 7 - 54);
    // Grown by three, and taken in by one.
    newtechwin_grow(&r, &tech, 3);
    EXPECT(r.left, 7);
    EXPECT(r.top, 97);
    EXPECT(r.right, 333);
    EXPECT(r.bottom, 403);
    newtechwin_grow(&r, &tech, -1);
    EXPECT(r.left, 11);
    EXPECT(r.bottom, 399);
    // The layout of the whole window (0x483f90): worked out from the disassembly's arithmetic for the 0x226 by 0x258 window.
    struct ui_rect all[NT_RECT_COUNT];
    newtechwin_layout(all);
#define RECT(i, l, t, rr, b) \
    EXPECT(all[i].left, l), EXPECT(all[i].top, t), EXPECT(all[i].right, rr), EXPECT(all[i].bottom, b)
    RECT(0, 0, 0, 550, 600);
    RECT(NT_RECT_FRAME, 12, 12, 538, 558);
    RECT(NT_RECT_TITLE, 15, 15, 535, 38);
    RECT(NT_RECT_TECH, 15, 41, 535, 258);
    RECT(NT_RECT_HEAD_1, 15, 261, 273, 281);
    RECT(NT_RECT_HEAD_2, 276, 261, 535, 281);
    RECT(NT_RECT_LABEL_A, 15, 284, 273, 360);
    RECT(NT_RECT_LABEL_B, 276, 284, 535, 360);
    RECT(NT_RECT_HEAD_3, 15, 363, 273, 383);
    RECT(NT_RECT_HEAD_4, 276, 363, 535, 383);
    RECT(NT_RECT_LABEL_C, 15, 386, 273, 462);
    RECT(NT_RECT_LABEL_D, 276, 386, 535, 462);
    RECT(NT_RECT_PICTURE, 15, 465, 535, 555);
    RECT(NT_RECT_MAIN, 15, 465, 469, 555);
    RECT(NT_RECT_BUTTONS, 15, 565, 535, 585);
    RECT(15, 473, 518, 501, 552);
    RECT(16, 504, 518, 532, 552);
    // The pane's StringBox is made four in, the long help's three in.
    newtechwin_pane_box(&r, &all[NT_RECT_LABEL_A]);
    EXPECT(r.left, 19);
    EXPECT(r.top, 288);
    EXPECT(r.right, 269);
    EXPECT(r.bottom, 356);
    newtechwin_help_box(&r, &all[NT_RECT_MAIN]);
    EXPECT(r.left, 18);
    EXPECT(r.top, 468);
    EXPECT(r.right, 466);
    EXPECT(r.bottom, 552);
    // A link's id: the number of tens of thousands and what is left.
    int kind, id;
    newtechwin_link_split(120345, &kind, &id);
    EXPECT(kind, 12);
    EXPECT(id, 345);
    newtechwin_link_split(9999, &kind, &id);
    EXPECT(kind, 0);
    EXPECT(id, 9999);
    if (failures) return 1;
    puts("ok");
    return 0;
}
