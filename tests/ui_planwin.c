// Unit test for the plan window's pure parts (src/ui/planwin.c): no game files needed. The rules are those of PlanWin_on_redraw's
// tests, worked out from the disassembly.
#include <stdio.h>

#include "../src/ui/planwin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    // Everything is drawn when the game is omniscient.
    EXPECT(planwin_base_shown(1, 0, 0, 5, 0, 2), 1);
    // A seen square, and the player's own base.
    EXPECT(planwin_base_shown(0, 0, 1u << 2, 2, 0, 2), 1);
    // An unseen square hides a base, unless the faction's flag 0x200 is set.
    EXPECT(planwin_base_shown(0, 0, 1u << 1, 2, 0, 2), 0);
    EXPECT(planwin_base_shown(0, 0x200, 0, 2, 0, 2), 1);
    // Another faction's base needs the player's bit in its own visibility word.
    EXPECT(planwin_base_shown(0, 0, 1u << 2, 3, 0, 2), 0);
    EXPECT(planwin_base_shown(0, 0, 1u << 2, 3, 1u << 2, 2), 1);
    EXPECT(planwin_base_shown(0, 0x200, 0, 3, 1u << 3, 2), 0);

    // The ends of lines.
    const int32_t lines[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    EXPECT(planwin_on_line(lines, 2, 1, 2), 1);
    EXPECT(planwin_on_line(lines, 2, 3, 4), 1);
    EXPECT(planwin_on_line(lines, 2, 5, 6), 1);
    EXPECT(planwin_on_line(lines, 1, 5, 6), 0);
    EXPECT(planwin_on_line(lines, 0, 1, 2), 0);
    EXPECT(planwin_on_line(lines, 2, 1, 4), 0);

    // The flags.
    EXPECT(planwin_marker_flags(0, 0), 0x100);
    EXPECT(planwin_marker_flags(0, 1), 0x100);
    EXPECT(planwin_marker_flags(1, 0), 0x100);
    EXPECT(planwin_marker_flags(1, 1), 0x300);

    if (failures) {
        printf("%d failures\n", failures);
        return 1;
    }
    printf("ui_planwin: ok\n");
    return 0;
}
