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

    if (failures) printf("%d failures\n", failures);
    else printf("ok\n");
    return failures != 0;
}
