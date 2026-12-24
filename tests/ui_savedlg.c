// Unit test for the save dialogs' pure parts (src/ui/savedlg.c): no game files needed. The cases are worked out by hand from the
// original's year updater (0x5a9db0), save_game's name comparison (0x5a9eb0) and the load failures' labels (0x5aaab0, 0x5ab600).
#include <stdio.h>
#include <string.h>

#include "../src/ui/savedlg.h"

static int failures;
static void check_str(int line, const char *what, const char *got, const char *want) {
    if (strcmp(got, want)) {
        printf("FAIL line %d: %s = \"%s\", expected \"%s\"\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT_STR(expr, want) check_str(__LINE__, #expr, (expr), (want))

static const char *year(const char *name, int y) {
    static char buf[256];
    strcpy(buf, name);
    savedlg_name_year(buf, y);
    return buf;
}

int main(void) {
    // A run of exactly four digits, wherever it stands, takes the year; longer or shorter runs are left alone.
    EXPECT_STR(year("saves\\Gaians, 2101", 2150), "saves\\Gaians, 2150");
    EXPECT_STR(year("2101 start", 2333), "2333 start");
    EXPECT_STR(year("a2101b2102", 2200), "a2200b2200");
    EXPECT_STR(year("x21012", 2200), "x21012");
    EXPECT_STR(year("x12345678", 2200), "x12345678");
    EXPECT_STR(year("x210", 2200), "x210");
    EXPECT_STR(year("", 2200), "");
    EXPECT_STR(year("cb", 2200), "cb");
    // A five-digit year gives its first four digits; a three-digit one ends the name inside the run.
    EXPECT_STR(year("y2101z", 12345), "y1234z");
    EXPECT_STR(year("y2101z", 999), "y999");

    // The file name part: after the last backslash, else the last colon, else all.
    EXPECT_STR(savedlg_file_part("saves\\auto\\x"), "x");
    EXPECT_STR(savedlg_file_part("c:x"), "x");
    EXPECT_STR(savedlg_file_part("c:\\a:b"), "a:b");
    EXPECT_STR(savedlg_file_part("plain"), "plain");
    EXPECT_STR(savedlg_file_part("dir\\"), "");

    // The failed loads' labels.
    char label[32];
    savedlg_load_label(label, 1, 0), EXPECT_STR(label, "LOADNONE");
    savedlg_load_label(label, 5, 0), EXPECT_STR(label, "LOADSECURITY");
    savedlg_load_label(label, 6, 0), EXPECT_STR(label, "LOAD");
    savedlg_load_label(label, -1, 0), EXPECT_STR(label, "LOAD");
    savedlg_load_label(label, 3, 1), EXPECT_STR(label, "LOADOLD");
    savedlg_load_label(label, 4, 1), EXPECT_STR(label, "LOADERROR");
    savedlg_load_label(label, 0, 1), EXPECT_STR(label, "LOADERROR");

    if (failures) return 1;
    printf("ui_savedlg: all passed\n");
    return 0;
}
