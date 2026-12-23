// Unit test for BattleWin's layout arithmetic (src/ui/battlewin.c), worked out by hand from 0x4219e0.
#include <stdio.h>

#include "../src/ui/battlewin.h"

static int failures;
#define EXPECT(expr, want)                                                                                   \
    do {                                                                                                     \
        long g = (long)(expr), w = (long)(want);                                                             \
        if (g != w) {                                                                                        \
            printf("FAIL line %d: %s = %ld, expected %ld\n", __LINE__, #expr, g, w);                         \
            failures++;                                                                                      \
        }                                                                                                    \
    } while (0)

int main(void) {
    EXPECT(battlewin_half(10), 6);  // (10 + 3) / 2
    EXPECT(battlewin_half(9), 6);
    EXPECT(battlewin_half(-4), 0);  // -1 / 2 rounds toward zero
    EXPECT(battlewin_half(-5), -1);
    // b = 0,0,100,50: l=4 t=4 r=96 bt=46; half(92)=47; mid=47+4-3=48; d=48-4+3=47.
    // a = 100,0,300,40: l=104 t=4 r=296 bt=36; half(192)=97; mid=97+104-3=198.
    struct ui_rect a = {100, 0, 300, 40}, b = {0, 0, 100, 50};
    struct battlewin_boxes o;
    battlewin_boxes_make(&a, &b, &o);
    EXPECT(o.first_half_b.left, 4);
    EXPECT(o.first_half_b.top, 4);
    EXPECT(o.first_half_b.right, 48);
    EXPECT(o.first_half_b.bottom, 46);
    EXPECT(o.second_half_b.left, 51);
    EXPECT(o.second_half_b.right, 95);
    EXPECT(o.first_half_a.left, 104);
    EXPECT(o.first_half_a.right, 198);
    EXPECT(o.first_half_a.bottom, 36);
    EXPECT(o.second_half_a.left, 201);
    EXPECT(o.second_half_a.right, 296);
    // The report's numbers (0x421b50).
    EXPECT(battlewin_hp(0, 1, 0), 10);
    EXPECT(battlewin_hp(0, 1, 10), 0);
    EXPECT(battlewin_hp(0, 1, 20), 0);     // kept to 0
    EXPECT(battlewin_hp(1, 5, 0), 1);      // an artifact
    EXPECT(battlewin_hp(0, 0, 3), 7);      // the reactor kept to 1..100
    EXPECT(battlewin_hp(0, 200, 0), 1000);
    EXPECT(battlewin_morale_pct(2), 0);
    EXPECT(battlewin_morale_pct(0), -25);
    EXPECT(battlewin_morale_pct(1), -12);  // -12.5 toward zero
    EXPECT(battlewin_morale_pct(5), 37);
    EXPECT(battlewin_odds_whole(384), 1);
    EXPECT(battlewin_odds_whole(-1), -1);  // shifted: rounds down
    EXPECT(battlewin_odds_hundredths(128), 50);
    EXPECT(battlewin_odds_hundredths(261), 1);
    EXPECT(battlewin_odds_hundredths(-1), 99);
    EXPECT(battlewin_native_sprite(9), 0x76dc30);
    EXPECT(battlewin_native_sprite(10), 0x78a4a0);
    EXPECT(battlewin_native_sprite(14), 0x779570);
    EXPECT(battlewin_native_sprite(15), 0x7ac000);
    EXPECT(battlewin_native_sprite(19), 0x787e70);
    EXPECT(battlewin_native_sprite(8), 0x779200);
    EXPECT(battlewin_native_sprite(0), 0x779200);
    return failures ? 1 : 0;
}
