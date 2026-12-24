// Unit test for the turn drivers' pure parts (src/ui/turnflow.c): no game files needed. The answers are those of the
// original's branches, worked out from the disassembly (veh_turn 0x513e08, human_turn 0x51454b, control_turn 0x52784d
// and 0x527aa9).
#include <stdio.h>

#include "../src/ui/turnflow.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    // A go-to gets 100 passes, any other order 20.
    EXPECT(turnflow_skip_limit(0x18), 100);
    EXPECT(turnflow_skip_limit(1), 20);
    EXPECT(turnflow_skip_limit(0x19), 20);
    EXPECT(turnflow_skip_limit(0), 20);

    // The end of the turn: ended at once only with no pause, no network or e-mail game, a wait for the player and no
    // screen up; the notice unless paused in a single game.
    EXPECT(turnflow_end_choice(0, 0, 0, 1, 0), 0);
    EXPECT(turnflow_end_choice(0, 0, 0, 0, 0), 1);  // the turn never waited: the notice
    EXPECT(turnflow_end_choice(0, 0, 0, 1, 1), 1);  // the base screen was up
    EXPECT(turnflow_end_choice(0, 0, 1, 1, 0), 1);  // an e-mail game
    EXPECT(turnflow_end_choice(0, 1, 0, 1, 0), 1);
    EXPECT(turnflow_end_choice(1, 0, 0, 1, 0), 2);  // paused: no notice, the wait
    EXPECT(turnflow_end_choice(1, 0, 1, 0, 1), 2);
    EXPECT(turnflow_end_choice(1, 1, 0, 1, 0), 1);  // paused in a network game: the notice

    int32_t r[4] = {10, 20, 110, 220};
    turnflow_inset(r);
    EXPECT(r[0], 13), EXPECT(r[1], 23), EXPECT(r[2], 107), EXPECT(r[3], 217);

    EXPECT(turnflow_switch_label(0), 0x68ba70);
    EXPECT(turnflow_switch_label(12345), 0x68ba64);
    EXPECT(turnflow_switch_label(-1), 0x68ba64);

    if (failures) return 1;
    printf("ui_turnflow: all passed\n");
    return 0;
}
