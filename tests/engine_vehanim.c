// Unit test for the arithmetic of the move animation and the explosions (vehanim.c), with numbers worked out from the
// disassembly of veh_scoot (0x55a5a7..0x55a640, 0x55aa0b) and boom (0x504f04..0x505040, 0x5050e4..0x5051d4,
// 0x505ab1..0x505b07, 0x5059e7..0x505a20). No game files.
#include <stdio.h>

#include "../src/engine/vehanim.h"

static int failures;
#define CHECK(cond)                                                \
    do {                                                           \
        if (!(cond)) {                                             \
            printf("FAIL line %d: %s\n", __LINE__, #cond);         \
            failures++;                                            \
        }                                                          \
    } while (0)

static void pace(int net, int own, int triad, int fast, int want_delay, int want_steps, int line) {
    int d = -1, s = -1;
    vehanim_scoot_pace(net, own, triad, fast, &d, &s);
    if (d != want_delay || s != want_steps) {
        printf("FAIL line %d: pace %d %d %d %d: %d %d, want %d %d\n", line, net, own, triad, fast, d, s, want_delay, want_steps);
        failures++;
    }
}

static void rect(const int32_t r[4], int a, int b, int c, int d, int line) {
    if (r[0] != a || r[1] != b || r[2] != c || r[3] != d) {
        printf("FAIL line %d: %d %d %d %d, want %d %d %d %d\n", line, r[0], r[1], r[2], r[3], a, b, c, d);
        failures++;
    }
}

int main(void) {
    // Land 16 ms, sea 16 * 2 / 3 = 10, air 16 / 3 = 5; a network game 10, 6, 3, and 0 for the player's own unit.
    pace(0, 0, 0, 0, 16, 6, __LINE__);
    pace(0, 1, 1, -1, 10, 9, __LINE__);
    pace(0, 0, 2, 5, 5, 3, __LINE__);
    pace(1, 0, 0, 0, 10, 4, __LINE__);
    pace(1, 0, 1, 0, 6, 4, __LINE__);
    pace(1, 0, 2, -1, 3, 4, __LINE__);
    pace(1, 1, 1, 3, 0, 4, __LINE__);
    CHECK(vehanim_turn_speed(-1) == 0x19);
    CHECK(vehanim_turn_speed(0) == 0x10);
    CHECK(vehanim_turn_speed(2) == 8);

    int32_t r[4];
    // The planet buster's reach 3 / 2 at zoom 0: 450 by 372 pixels, 90 of it below the point.
    boom_flic_rect(500, 400, 3, 2, 0, 0, 1, r);
    rect(r, 275, 118, 725, 490, __LINE__);
    // Zoomed out (zoom -8: half), and by the fraction 7 / 5 (truncated each time).
    boom_flic_rect(500, 400, 5, 2, -8, 0, 1, r);
    rect(r, 313, 165, 688, 475, __LINE__);
    boom_flic_rect(100, 100, 2, 2, 0, 7, 5, r);
    rect(r, -110, -163, 310, 184, __LINE__);
    // A negative zoom's scale rounds toward zero: (-3 + 16) * 75 / 16 = 60.
    boom_flic_rect(0, 0, 1, 4, -3, 0, 1, r);
    rect(r, -30, -38, 30, 12, __LINE__);
    // A sprite 57 by 49: the half width (28) scaled, not half the scaled width.
    boom_sprite_rect(200, 300, 57, 49, 0, 0, 1, r);
    rect(r, 172, 251, 229, 300, __LINE__);
    boom_sprite_rect(200, 300, 57, 49, -4, 0, 1, r);
    rect(r, 179, 264, 221, 300, __LINE__);
    boom_sprite_rect(10, 10, 57, 49, 0, 3, 2, r);
    rect(r, -32, -63, 53, 10, __LINE__);

    CHECK(boom_frame_wait(1, 0, 0, 0) == 25);
    CHECK(boom_frame_wait(0x12, 0, 0, 0) == 50);
    CHECK(boom_frame_wait(2, 0, 8, 0) == 50);   // the preference counts only without 0x12
    CHECK(boom_frame_wait(1, 0, 8, 0) == 0);
    CHECK(boom_frame_wait(0x12, 1, 0, 0) == 0);
    CHECK(boom_frame_wait(0x10, 0, 0, 1) == 0);

    CHECK(boom_kind(0x100, 0) == 3);
    CHECK(boom_kind(0x180, 3) == 3);
    CHECK(boom_kind(0x80, 3) == 2);
    CHECK(boom_kind(0, 1) == 0);
    CHECK(boom_kind(2, 2) == 1);
    CHECK(boom_kind(8, 4) == 1);

    if (failures) return 1;
    printf("engine_vehanim: ok\n");
    return 0;
}
