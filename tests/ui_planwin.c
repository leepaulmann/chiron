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

    // The middle column (worked out from PlanWin_find_view's three copies of it).
    EXPECT(planwin_mid_x(10, 20, 80, 0), 15);
    EXPECT(planwin_mid_x(20, 10, 80, 0), 15);
    EXPECT(planwin_mid_x(11, 20, 80, 0), 15);   // 9 / 2 = 4
    EXPECT(planwin_mid_x(2, 78, 80, 0), 96 - 80);  // d 76 > 40: 36 / 2 + 78 = 96, wrapped
    EXPECT(planwin_mid_x(2, 78, 80, 1), 40);    // a flat map: 76 / 2 + 2
    EXPECT(planwin_mid_x(0, 41, 80, 0), 41);    // d 41 > 40: 1 / 2 + 41
    EXPECT(planwin_mid_x(0, 40, 80, 0), 20);    // d 40 is not more than half
    EXPECT(planwin_mid_x(-6, -2, 80, 0), 76);   // the smaller side's middle, wrapped
    EXPECT(planwin_mid_x(-6, -2, 80, 1), -4);   // not wrapped on a flat map
    EXPECT(planwin_mid_x(81, 85, 80, 0), 3);
    EXPECT(planwin_mid_x(1, 79, 81, 0), 17);    // d 78 > 40: 38 / 2 + 79 = 98, wrapped

    if (failures) {
        printf("%d failures\n", failures);
        return 1;
    }
    printf("ui_planwin: ok\n");
    return 0;
}
