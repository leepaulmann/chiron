// Unit test for the movie front end's pure parts (src/ui/movie.c): no game files needed. The numbers are worked out by hand
// from the disassembly (the EA player's play 0x4bea50, its text 0x4bef00, the MCI device's open 0x5fff90).
#include <stdio.h>
#include <string.h>

#include "../src/ui/movie.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))
static void check_str(int line, const char *got, const char *want) {
    if (strcmp(got, want)) {
        printf("FAIL line %d: \"%s\", expected \"%s\"\n", line, got, want);
        failures++;
    }
}

int main(void) {
    // amovie_project_2 asks for flags 0xc; the bits outside 0..6 and 15 are dropped.
    EXPECT(movie_player_flags(0, 0xc), 0xbe1160c);
    EXPECT(movie_player_flags(0, 0xffff), 0xbe1967f);
    EXPECT(movie_player_flags(0, 0x7f80), 0xbe11600);
    EXPECT(movie_player_flags(0x80000000u, 0x10000), 0x8be11600u);

    // The Supercollider's rectangle (150 to 330) and a text 60 rows high; odd differences truncate towards zero.
    EXPECT(movie_text_top(150, 330, 60), 210);
    EXPECT(movie_text_top(150, 331, 60), 210);
    EXPECT(movie_text_top(150, 330, 200), 140);
    EXPECT(movie_text_top(150, 330, 201), 140);
    EXPECT(movie_text_top(150, 330, 183), 149);

    char out[0x104];
    movie_section(out, "C:\\movies\\supercollider.wve");
    check_str(__LINE__, out, "supercollider");
    movie_section(out, "logo.wve");
    check_str(__LINE__, out, "logo");
    movie_section(out, "a.b\\c.d.e");
    check_str(__LINE__, out, "c.d");
    movie_section(out, "dir\\noext");
    check_str(__LINE__, out, "noext");

    int32_t src[4] = {0, 0, 320, 240}, dest[4], w, h;
    movie_mci_geometry(src, dest, &w, &h);
    EXPECT(dest[0], 0), EXPECT(dest[1], 0), EXPECT(dest[2], 640), EXPECT(dest[3], 480), EXPECT(w, 640), EXPECT(h, 480);
    int32_t src2[4] = {10, 20, 170, 140};
    movie_mci_geometry(src2, dest, &w, &h);
    EXPECT(dest[0], 10), EXPECT(dest[1], 20), EXPECT(dest[2], 330), EXPECT(dest[3], 260), EXPECT(w, 320), EXPECT(h, 240);

    if (failures) return 1;
    printf("ui_movie: all passed\n");
    return 0;
}
