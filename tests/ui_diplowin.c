// Unit test for the trade window's pure parts (src/ui/diplowin.c): no game files needed. The numbers are those the original's code
// gives (DiploWin_open's rectangles, add_offer's choice of a slot, draw_left's state labels), worked out by hand from the disassembly.
#include <stdio.h>
#include <string.h>

#include "../src/ui/diplowin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

static void expect_rect(int line, const char *what, const int32_t *r, int left, int top, int right, int bottom) {
    if (r[0] != left || r[1] != top || r[2] != right || r[3] != bottom) {
        printf("FAIL line %d: %s = {%d, %d, %d, %d}, expected {%d, %d, %d, %d}\n", line, what, r[0], r[1], r[2], r[3], left, top, right,
               bottom);
        failures++;
    }
}
#define EXPECT_RECT(r, l, t, rr, b) expect_rect(__LINE__, #r, (r), l, t, rr, b)

int main(void) {
    // UnionRect: an empty rectangle is left out; two empty ones give zeros.
    int32_t u[4];
    const int32_t a[4] = {1, 2, 5, 6}, b[4] = {3, 0, 9, 4}, e[4] = {7, 7, 7, 9}, z[4] = {0, 0, 0, 0};
    diplowin_union(u, a, b);
    EXPECT_RECT(u, 1, 0, 9, 6);
    diplowin_union(u, z, b);
    EXPECT_RECT(u, 3, 0, 9, 4);
    diplowin_union(u, a, e);
    EXPECT_RECT(u, 1, 2, 5, 6);
    diplowin_union(u, e, z);
    EXPECT_RECT(u, 0, 0, 0, 0);

    // The layout on a 1024 x 768 screen with the interface's top at 0x54: the window is 0x200 high, centred (112) at the bottom of
    // the room (768 - 0x54 - 0x200).
    const int32_t pa[4] = {10, 20, 210, 120}, pb[4] = {220, 20, 290, 120}, pc[4] = {300, 400, 600, 500};
    struct diplowin_layout l;
    diplowin_layout(&l, 1024, 768, 0x54, pa, pb, pc);
    EXPECT(l.h, 0x200);
    EXPECT(l.x, 112);
    EXPECT(l.y, 172);
    EXPECT_RECT(l.main, 0x17, 0, 0x309, 0x200);
    EXPECT_RECT(l.title, 0x1e, 7, 0x302, 0x1b);
    EXPECT_RECT(l.name[0], 0x1e, 0x1e, 0x18f, 0x32);
    EXPECT_RECT(l.name[1], 0x191, 0x1e, 0x302, 0x32);
    // The first group: the width (0x2f2) less a seventh (0x6b) on each side, in three (0xb4 each, two apart).
    EXPECT_RECT(l.button[2], 0x82, 0x1d2, 0x134, 0x1e6);
    EXPECT_RECT(l.button[3], 0x136, 0x1d2, 0x1e8, 0x1e6);
    EXPECT_RECT(l.button[4], 0x1ea, 0x1d2, 0x29c, 0x1e6);
    // The second group: quarters of 0xb8, the middle gap eight.
    EXPECT_RECT(l.button[5], 0x1e, 0x19e, 0xd4, 0x1b2);
    EXPECT_RECT(l.button[6], 0xd6, 0x19e, 0x18c, 0x1b2);
    EXPECT_RECT(l.button[9], 0x194, 0x19e, 0x24a, 0x1b2);
    EXPECT_RECT(l.button[10], 0x24c, 0x19e, 0x302, 0x1b2);
    EXPECT_RECT(l.button[7], 0x1e, 0x1b4, 0xd4, 0x1c8);
    EXPECT_RECT(l.button[8], 0xd6, 0x1b4, 0x18c, 0x1c8);
    EXPECT_RECT(l.button[11], 0x194, 0x1b4, 0x24a, 0x1c8);
    EXPECT_RECT(l.button[12], 0x24c, 0x1b4, 0x302, 0x1c8);
    EXPECT_RECT(l.button[0], 0, 0, 0, 0);
    EXPECT_RECT(l.group_title[0], 0x1e, 0x188, 0x18c, 0x19c);
    EXPECT_RECT(l.group_title[1], 0x194, 0x188, 0x302, 0x19c);
    EXPECT_RECT(l.group[0], 0x1b, 0x185, 0x18f, 0x1cb);
    EXPECT_RECT(l.group[1], 0x191, 0x185, 0x305, 0x1cb);
    EXPECT_RECT(l.table[0], 0x1e, 0x35, 0x18f, 0x17e);
    EXPECT_RECT(l.table[1], 0x191, 0x35, 0x302, 0x17e);
    EXPECT_RECT(l.panel_title[0], 17, 27, 203, 47);
    EXPECT_RECT(l.panel[0], 17, 50, 203, 113);
    EXPECT_RECT(l.panel_title[1], 227, 27, 283, 47);
    EXPECT_RECT(l.panel[1], 227, 50, 283, 113);
    EXPECT_RECT(l.chat, 304, 404, 596, 473);
    EXPECT_RECT(l.edit, 304, 476, 596, 496);
    // An odd screen width rounds toward zero.
    diplowin_layout(&l, 801, 600, 0x100, pa, pb, pc);
    EXPECT(l.x, 0);
    EXPECT(l.h, 0x154);
    EXPECT(l.y, 600 - 0x100 - 0x154);

    // Where an offer goes.
    int32_t type[8] = {DIPLO_TECH, DIPLO_TRUCE, DIPLO_ENERGY, DIPLO_VENDETTA}, value[8] = {12, 0, 100, 3};
    int at = -9;
    EXPECT(diplowin_offer_slot(4, type, value, DIPLO_PACT, 0, &at), 1);          // a treaty takes the place of a treaty
    EXPECT(diplowin_offer_slot(4, type, value, DIPLO_ENERGY, 50, &at), 2);       // energy that of energy
    EXPECT(diplowin_offer_slot(4, type, value, DIPLO_ENERGY, 0, &at), -2);       // and no energy removes it
    EXPECT(at, 2);
    EXPECT(diplowin_offer_slot(4, type, value, DIPLO_TECH, 12, &at), -1);        // the same tech is there
    EXPECT(diplowin_offer_slot(4, type, value, DIPLO_TECH, 13, &at), 4);         // another goes at the end
    EXPECT(diplowin_offer_slot(4, type, value, DIPLO_VENDETTA, 3, &at), -1);
    EXPECT(diplowin_offer_slot(4, type, value, DIPLO_VENDETTA, 4, &at), 4);
    EXPECT(diplowin_offer_slot(0, type, value, DIPLO_TREATY, 0, &at), 0);
    EXPECT(diplowin_offer_slot(8, type, value, DIPLO_TECH, 40, &at), -1);        // full
    EXPECT(diplowin_offer_slot(8, type, value, DIPLO_TREATY, 0, &at), 1);        // but a treaty still replaces one
    int32_t t2[8] = {DIPLO_TECH}, v2[8] = {5};
    EXPECT(diplowin_offer_slot(1, t2, v2, DIPLO_ENERGY, 0, &at), 1);             // energy of 0 with none to replace is added

    // The state labels and their looks.
    int look = -1;
    EXPECT(diplowin_state_label(0, &look), 0x1cf);
    EXPECT(look, 0);
    EXPECT(diplowin_state_label(2, &look), 0x1d1);
    EXPECT(look, 1);
    EXPECT(diplowin_state_label(3, &look), 0x1e0);
    EXPECT(look, 0);
    EXPECT(diplowin_state_label(5, &look), 0x257);
    EXPECT(look, 1);
    EXPECT(diplowin_state_label(6, &look), 0x258);
    EXPECT(look, 2);
    EXPECT(diplowin_state_label(7, &look), -1);
    EXPECT(diplowin_treaty_label(DIPLO_PACT), 0xd3);
    EXPECT(diplowin_treaty_label(DIPLO_TRUCE), 0xd5);
    EXPECT(diplowin_treaty_label(DIPLO_ENERGY), -1);

    if (failures) return 1;
    printf("ui_diplowin: ok\n");
    return 0;
}
