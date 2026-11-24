// Unit test for the base screen's pure parts (src/ui/basewin.c): no game files needed. The answers are those of the original's
// on_status (0x41dad0) and on_redraw (0x41e790), worked out from the disassembly.
#include <stdio.h>

#include "../src/ui/basewin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    // Every button is shown, whatever the faction and the mode, but for 16 and 21.
    for (int i = 0; i < BW_BUTTONS; i++) {
        if (i == 16 || i == 21) continue;
        EXPECT(basewin_status_shows(i, 0, 0), BW_SHOW_BUTTON);
        EXPECT(basewin_status_shows(i, 1, 1), BW_SHOW_BUTTON);
    }
    // Button 16: an alien faction's base shows its own button there instead (the mode doesn't matter).
    EXPECT(basewin_status_shows(16, 0, 0), BW_SHOW_BUTTON);
    EXPECT(basewin_status_shows(16, 0, 1), BW_SHOW_BUTTON);
    EXPECT(basewin_status_shows(16, 1, 0), BW_SHOW_ALIEN);
    EXPECT(basewin_status_shows(16, 1, 1), BW_SHOW_ALIEN);
    // Button 21: only in the scenario editor's mode (the faction doesn't matter).
    EXPECT(basewin_status_shows(21, 0, 0), BW_SHOW_NONE);
    EXPECT(basewin_status_shows(21, 1, 0), BW_SHOW_NONE);
    EXPECT(basewin_status_shows(21, 0, 1), BW_SHOW_BUTTON);
    EXPECT(basewin_status_shows(21, 1, 1), BW_SHOW_BUTTON);

    // The resource panel's tab buttons: 10 for tab 0, 11 for tab 1, 9 for tab 2; only the tab's own is set.
    for (int tab = 0; tab < 3; tab++) {
        EXPECT(basewin_tab_button_state(10, tab), tab == 0);
        EXPECT(basewin_tab_button_state(11, tab), tab == 1);
        EXPECT(basewin_tab_button_state(9, tab), tab == 2);
    }
    // A tab out of range sets none.
    EXPECT(basewin_tab_button_state(9, 3) + basewin_tab_button_state(10, 3) + basewin_tab_button_state(11, 3), 0);
    EXPECT(basewin_tab_button_state(10, -1), 0);

    if (failures) printf("%d failures\n", failures);
    else printf("ui_basewin: all passed\n");
    return failures != 0;
}
