// Unit test for the file widget's pure parts (src/ui/filewidget.c): no game files needed. The cases are worked out by hand
// from the original's set_name (0x6141c0), its accept handler (0x6146a0), its item callback (0x614c50) and its set-up
// (0x6139b0).
#include <stdio.h>
#include <string.h>

#include "../src/ui/filewidget.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))
static void check_str(int line, const char *what, const char *got, const char *want) {
    if ((got == NULL) != (want == NULL) || (got && strcmp(got, want))) {
        printf("FAIL line %d: %s = \"%s\", expected \"%s\"\n", line, what, got ? got : "(null)", want ? want : "(null)");
        failures++;
    }
}
#define EXPECT_STR(expr, want) check_str(__LINE__, #expr, (expr), (want))

static void split(const char *path, const char *dir, const char *name) {
    char buf[0x120], *n;
    strcpy(buf, path);
    char *d = filewidget_split(buf, &n);
    EXPECT_STR(d, dir);
    EXPECT_STR(n, name);
}

static void full(const char *typed, const char *cwd, const char *want_full, const char *want_file) {
    char f[0x120], p[0x120];
    filewidget_full_path(typed, cwd, f, p);
    EXPECT_STR(f, want_full);
    EXPECT_STR(p, want_file);
}

int main(void) {
    // A folder and a name.
    split("saves\\a.sav", "saves", "a.sav");
    split("C:\\SAVES\\game.SAV", "C:\\SAVES", "game.SAV");
    split("C:\\a.sav", "C:", "a.sav");
    // No folder: a bare name, and a backslash at the start, which the search never reaches.
    split("a.sav", NULL, "a.sav");
    split("\\a.sav", NULL, "\\a.sav");
    split("", NULL, "");

    EXPECT(filewidget_needs_cwd("a.sav"), 1);
    EXPECT(filewidget_needs_cwd("x\\a.sav"), 1);
    EXPECT(filewidget_needs_cwd("C:\\x\\a.sav"), 0);
    EXPECT(filewidget_needs_cwd("C:a.sav"), 1);

    // A bare name joins the current folder with a backslash unless the folder ends in one.
    full("a.sav", "C:\\GAME", "C:\\GAME\\a.sav", "a.sav");
    full("a.sav", "C:\\", "C:\\a.sav", "a.sav");
    // A name with a folder: under the current folder, or from the root of its drive, or whole with a drive letter.
    full("saves\\a.sav", "C:\\G", "C:\\G\\saves\\a.sav", "a.sav");
    full("\\saves\\a.sav", "C:", "C:\\saves\\a.sav", "a.sav");
    full("D:\\x\\a.sav", "", "D:\\x\\a.sav", "a.sav");

    // The icon a quarter of its width in and centred in the row, both halved toward zero.
    int x, y;
    filewidget_icon_at(10, 20, 22, 16, 16, &x, &y);
    EXPECT(x, 14), EXPECT(y, 23);
    filewidget_icon_at(10, 20, 5, 18, 16, &x, &y);
    EXPECT(x, 14), EXPECT(y, 15);
    filewidget_icon_at(0, 0, 0, -3, 1, &x, &y);
    EXPECT(x, 0), EXPECT(y, 0);

    EXPECT(filewidget_indent(16), 24);
    EXPECT(filewidget_indent(17), 25);
    EXPECT(filewidget_indent(-3), -4);

    if (failures) return 1;
    printf("ui_filewidget: all passed\n");
    return 0;
}
