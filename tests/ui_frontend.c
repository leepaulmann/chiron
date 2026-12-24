// Unit test for the front end's pure parts (src/ui/frontend.c): no game files needed. The numbers are worked out by hand from
// the original's code (find_font's search, the time controls line, the title picture's choice, the network players' bits).
#include <stdio.h>
#include <string.h>

#include "../src/ui/frontend.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    // find_font's sizes, largest first (made up here in the game's shape: twelve sizes).
    const int32_t sizes[12] = {40, 36, 32, 24, 22, 20, 18, 16, 14, 12, 10, 8};
    EXPECT(frontend_font_index(sizes, 12, 16), 7);
    EXPECT(frontend_font_index(sizes, 12, 12), 9);
    EXPECT(frontend_font_index(sizes, 12, 100), 0);  // nearest is the largest
    EXPECT(frontend_font_index(sizes, 12, 1), 11);
    // 15 is as near to 16 as to 14: the first of the two in the list wins.
    EXPECT(frontend_font_index(sizes, 12, 15), 7);
    // 28 is 4 from both 32 and 24: 32 comes first.
    EXPECT(frontend_font_index(sizes, 12, 28), 2);
    // Nothing nearer than 9999: index 0.
    const int32_t far[2] = {20000, 30000};
    EXPECT(frontend_font_index(far, 2, 0), 0);

    // The time controls lines.
    char line[256];
    frontend_time_line(line, 0, "None", 1, 2, 3, "A", "B", "C", "D", "unlimited");
    EXPECT(strcmp(line, "None|(unlimited)"), 0);
    frontend_time_line(line, 3, "Fast", 60, 2, -5, "sec", "per turn", "sec", "per base", "-");
    EXPECT(strcmp(line, "Fast|(60 sec per turn 2 sec + -5 per base)"), 0);

    // The title picture: 0 Alien Crossfire at 800 wide, 1 at any other width, 2 and 3 the original game's.
    EXPECT(frontend_splash_pick(1, 800), 0);
    EXPECT(frontend_splash_pick(1, 1024), 1);
    EXPECT(frontend_splash_pick(0, 800), 2);
    EXPECT(frontend_splash_pick(0, 1280), 3);

    // The human factions' bits: 1 << f for f 0 to 7; 8 and up, and negative numbers (shifted by 31), give none.
    const int8_t players[5] = {1, 3, 7, 8, -1};
    EXPECT(frontend_human_bits(players, 3), 0x8a);
    EXPECT(frontend_human_bits(players, 5), 0x8a);
    const int8_t big[2] = {33, 0};  // 33 & 31 = 1
    EXPECT(frontend_human_bits(big, 2), 0x03);
    EXPECT(frontend_human_bits(players, 0), 0);

    if (failures) return 1;
    printf("ui_frontend: all passed\n");
    return 0;
}
