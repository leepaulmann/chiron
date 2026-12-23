// Unit test for the world's turn: the arithmetic of growth and native life. No game files needed.
#include <stdio.h>
#include <string.h>

#include "../src/engine/game.h"
#include "../src/engine/turn.h"

static int failures;
#define EXPECT(expr, want)                                                    \
    do {                                                                      \
        int got_ = (expr);                                                    \
        if (got_ != (want)) {                                                 \
            printf("FAIL %s = %d, expected %d\n", #expr, got_, (int)(want)); \
            failures++;                                                       \
        }                                                                     \
    } while (0)

static int score(int climate, int rocky, uint32_t bits, uint32_t bits2) {
    struct map_tile t;
    memset(&t, 0, sizeof t);
    t.climate = (uint8_t)climate, t.rocky_lock = (uint8_t)rocky, t.bits = bits, t.bits2 = bits2;
    return growth_score(&t);
}

int main(void) {
    // Altitude 3, rainfall 1, rolling: (3 - 1) * 4 - 1.
    EXPECT(score(0x68, 0x40, 0, 0), 7);
    EXPECT(score(0x60, 0x00, 0, 0), 12);  // the driest scores best
    EXPECT(score(0x78, 0x00, 0, 0), 0);   // the wettest scores nothing (and so is never chosen)
    EXPECT(score(0x20, 0x00, 0, 0), -1);  // too low
    EXPECT(score(0xa0, 0x00, 0, 0), -1);  // high and arid
    EXPECT(score(0xa8, 0x00, 0, 0), 8);   // high but with rain
    EXPECT(score(0x40, 0x00, 0, 0), 12);  // the shelf, for kelp
    EXPECT(score(0x68, 0x80, 0, 0), -1);  // rocky
    EXPECT(score(0x68, 0x07, 0, 0), 8);   // the lock bits don't count
    EXPECT(score(0x68, 0x00, MAP_BASE, 0), -1);
    EXPECT(score(0x68, 0x00, MAP_FOREST, 0), -1);
    EXPECT(score(0x68, 0x00, MAP_FUNGUS, 0), 8);  // fungus is replaced
    EXPECT(score(0x68, 0x00, 0, 2), -1);
    EXPECT(score(0x68, 0x00, 0, 0x80000002), 8);
    EXPECT(score(0x68, 0x00, 0, 0x40), -1);

    EXPECT(growth_tries(0, 1600), 50);
    EXPECT(growth_tries(40, 1600), 38);
    EXPECT(growth_tries(3, 1600), 50);

    EXPECT(natives_early(10, 1, 3), 1);
    EXPECT(natives_early(34, 1, 3), 0);
    EXPECT(natives_early(53, 0, 3), 1);
    EXPECT(natives_early(54, 0, 3), 0);
    EXPECT(natives_count(100, 1, 3, 0, 0), 3);
    EXPECT(natives_count(100, 1, 3, 1, 0), 4);
    EXPECT(natives_count(100, 1, 3, 1, 1), 1);
    EXPECT(natives_count(0, 2, 0, 0, 0), 3);

    // Air units out of fuel: a copter (chassis 6, range 1) loses three points a reactor, the rest all their hit points.
    EXPECT(air_damage(0, 1, 6, 1, 0), 3);
    EXPECT(air_damage(5, 2, 6, 1, 0), 11);
    EXPECT(air_damage(3, 1, 5, 2, 0), 10);    // a needlejet: down to nothing
    EXPECT(air_damage(3, 1, 8, 1, 0), 10);    // a missile (range 1, not a copter) too
    EXPECT(air_damage(6, 1, 6, 2, 0), 10);    // a copter chassis with range 2 is treated as a jet
    EXPECT(air_damage(0, 1, 5, 2, 12), 1);    // plan 12 has 1 hit point
    EXPECT(air_damage(5, 1, 5, 2, 12), 5);    // already past it: no more damage
    EXPECT(air_damage(0, 0, 5, 2, 0), 10);    // the reactor counts at least 1
    EXPECT(air_damage(0, 30, 5, 2, 0), 44);   // 300 kept in a byte
    EXPECT(air_damage(200, 30, 6, 1, 0), 34); // 200 + 90 kept in a byte
    EXPECT(air_hp(4, 0), 40);
    EXPECT(air_hp(4, 12), 1);
    EXPECT(air_hp(101, 0), 1000);

    EXPECT(climate_step(3), 1);
    EXPECT(climate_step(-2), -1);
    EXPECT(climate_step(0), 0);

    EXPECT(aliens_odds(3), 0);
    EXPECT(aliens_odds(4), 4);
    EXPECT(aliens_odds(5), 3);
    EXPECT(aliens_odds(6), 2);
    EXPECT(aliens_odds(7), 1);
    EXPECT(aliens_odds(100), 1);

    if (failures) printf("%d failures\n", failures);
    else printf("ok\n");
    return failures != 0;
}
