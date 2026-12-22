// Unit test for the help front end's pure part (src/ui/help.c): which of help_tech_info's walks each mode makes.
// The numbers are the original's mode gates (0x44b9ef, 0x44c268, 0x44c428, 0x44c645 and 0x44c792).
#include <stdio.h>

#include "../src/ui/help.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    EXPECT(help_tech_info_walks(-1), HELP_WALK_PARTS | HELP_WALK_FACILITIES | HELP_WALK_SOCIAL | HELP_WALK_TECHS | HELP_WALK_TECHHECK);
    EXPECT(help_tech_info_walks(-2), HELP_WALK_PARTS | HELP_WALK_FACILITIES | HELP_WALK_SOCIAL | HELP_WALK_TECHS | HELP_WALK_TECHHECK);
    EXPECT(help_tech_info_walks(0), HELP_WALK_FACILITIES);                              // pane 0: the buildings
    EXPECT(help_tech_info_walks(1), HELP_WALK_TECHS);                                   // pane 1: the technologies
    EXPECT(help_tech_info_walks(2), HELP_WALK_PARTS);                                   // pane 2: the parts
    EXPECT(help_tech_info_walks(3), HELP_WALK_SOCIAL | HELP_WALK_TECHHECK);             // pane 3
    EXPECT(help_tech_info_walks(4), 0);                                                 // no pane makes them all walk
    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    return 0;
}
