// Unit test for the Console's pure parts (src/ui/console.c): no game files needed. The numbers are worked out by hand from the
// original's code (ready_search's measure, the cursor ring, set_ai's packing) for a map 80 squares wide, half width 40.
#include <stdio.h>

#include "../src/ui/console.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    // The ring of 32 cursor places: one on, wrapping after 31 (and -1, the compiler's remainder, to 0); one back, 31 after 0.
    EXPECT(console_ring_next(0), 1);
    EXPECT(console_ring_next(31), 0);
    EXPECT(console_ring_next(-1), 0);
    EXPECT(console_ring_prev(0), 31);
    EXPECT(console_ring_prev(5), 4);

    struct console_map round = {80, 50, 40, 0}, flat = {80, 50, 40, 1};

    // A column difference of 50 is 30 the other way round a map that wraps (more than the half width), 50 on a flat one.
    EXPECT(console_distance(50, -3, &round), 16);  // (30 + 3) / 2
    EXPECT(console_distance(50, -3, &flat), 26);   // (50 + 3) / 2
    EXPECT(console_distance(40, 0, &round), 20);   // exactly the half width: not turned round

    // ready_search's measure: the larger difference less ((sum / 2 - the smaller + 1) / 2).
    EXPECT(console_base_rank(50, -3, &round), 23);  // 30 - ((16 - 3 + 1) / 2)
    EXPECT(console_base_rank(50, -3, &flat), 38);   // 50 - ((26 - 3 + 1) / 2)
    EXPECT(console_base_rank(0, 0, &round), 0);
    EXPECT(console_base_rank(2, -2, &round), 2);    // 2 - ((2 - 2 + 1) / 2)
    EXPECT(console_base_rank(-6, 2, &round), 5);    // 6 - ((4 - 2 + 1) / 2)

    // A cursor step: round the map's sides unless it is flat, never off its top or bottom.
    int x = -1, y = -1;
    EXPECT(console_step(79, 10, 1, 1, &round, &x, &y), 1);
    EXPECT(x, 0);
    EXPECT(y, 11);
    EXPECT(console_step(0, 10, -1, 0, &round, &x, &y), 1);
    EXPECT(x, 79);
    x = y = -1;
    EXPECT(console_step(79, 10, 1, 0, &flat, &x, &y), 0);
    EXPECT(x, -1);
    EXPECT(console_step(5, 0, 0, -1, &round, &x, &y), 0);
    EXPECT(console_step(5, 49, 0, 1, &round, &x, &y), 0);

    // set_ai's check boxes: a bit for each of the four switches that is set.
    const int32_t a[4] = {1, 0, 5, 0}, b[4] = {0, 0, 0, -1};
    EXPECT(console_ai_bits(a), 5);
    EXPECT(console_ai_bits(b), 8);

    if (failures) return 1;
    printf("ui_console: all passed\n");
    return 0;
}
