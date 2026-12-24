// Unit test for the file utilities' pure parts (src/engine/fileutil.c): the alternate folder's path and the Windows file
// dialog wrapper's setters. No game files needed. Worked out from the original's 0x6003b0 and 0x634be0 to 0x634ed0.
#include <stdio.h>
#include <string.h>

#include "../src/engine/fileutil.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))
#define EXPECT_STR(got, want) check_(__LINE__, #got " is \"" want "\"", !strcmp((got), (want)), 1)

int main(void) {
    char alt[0x100];
    fileutil_alternate(alt, "SCEN\\", "C:\\G\\");
    EXPECT_STR(alt, "C:\\G\\SCEN\\");
    fileutil_alternate(alt, "D:\\X", "C:\\G\\");
    EXPECT_STR(alt, "D:\\X");
    fileutil_alternate(alt, "\\X", "C:\\G\\");
    EXPECT_STR(alt, "\\X");
    fileutil_alternate(alt, "", "C:\\G\\");
    EXPECT_STR(alt, "C:\\G\\");
    fileutil_alternate(alt, NULL, "C:\\G\\");
    EXPECT_STR(alt, "");

    static struct game_windlg d;
    memset(&d, 0x55, sizeof d);
    EXPECT(windlg_ctor(&d) == &d, 1);
    EXPECT(d.path[0] | d.name[0] | d.title[0] | d.filter[0] | d.filter[1] | d.ext[0] | d.dir[0], 0);
    EXPECT(d.filter_end == d.filter, 1);
    EXPECT((unsigned char)d.filter[2], 0x55);  // the rest is left as it was

    EXPECT(windlg_set_name(&d, "game.SAV"), 0);
    EXPECT_STR(d.name, "game.SAV");
    EXPECT(windlg_set_name(&d, NULL), 0);
    EXPECT(d.name[0], 0);
    EXPECT(windlg_set_ext(&d, "SAV"), 0);
    EXPECT_STR(d.ext, "SAV");
    EXPECT(windlg_set_ext(&d, "SAVE"), 3);
    EXPECT_STR(d.ext, "SAV");

    // Label, then pattern, then the list's end; each pair fits while the room left by its own lengths is at least what
    // is used (244 for these lengths, 18 bytes a pair: the fifteenth doesn't fit).
    EXPECT(windlg_set_filter(&d, NULL, "x"), 3);
    EXPECT(windlg_set_filter(&d, "*.SAV", "Saved Games"), 0);
    EXPECT(memcmp(d.filter, "Saved Games\0*.SAV\0", 19), 0);
    EXPECT(d.filter_end - d.filter, 18);
    for (int i = 1; i < 14; i++) EXPECT(windlg_set_filter(&d, "*.SAV", "Saved Games"), 0);
    EXPECT(d.filter_end - d.filter, 252);
    EXPECT(windlg_set_filter(&d, "*.SAV", "Saved Games"), 4);

    if (failures) return 1;
    printf("engine_fileutil: all passed\n");
    return 0;
}
