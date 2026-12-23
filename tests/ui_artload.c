// Unit test for the art loader's pure parts (src/ui/artload.c): no game files needed. The numbers are worked out from
// the original's code (0x454270's row counts, 0x451c50's swapped run, 0x454d10's names, the drivers' pointer table,
// 0x454fc0's hot spots); the name pieces are made-up stand-ins for the game's strings.
#include <stdio.h>
#include <string.h>

#include "../src/ui/artload.h"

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
#define EXPECT_STR(got, want) check_str(__LINE__, got, want)

// A made-up sheet for the hot spots: the marker colour 5 on the top row above the cursor and in the column left of it.
static int sheet(void *ctx, int x, int y) {
    (void)ctx;
    if (y == 0 && (x == 34 + 3 || x == 34 + 9)) return 5;  // columns 3 and 9 of the cursor at x 34 marked: the last wins
    if (x == 33 && y == 1 + 17) return 5;                    // row 17
    if (y == 0 && x == 34 + 32) return 5;                    // past the 32 columns: not seen
    return 0;
}

int main(void) {
    // The unit sheet's rows start at 2 and are 0x4d apart: rows 1, 3, 4 and 5 hold seven pictures, row 6 three, the
    // others one.
    int counts[10];
    for (int r = 0; r < 10; r++) counts[r] = artload_unit_row_count(2 + 0x4d * r);
    EXPECT(counts[0], 1);
    EXPECT(counts[1], 7);
    EXPECT(counts[2], 1);
    EXPECT(counts[3], 7);
    EXPECT(counts[4], 7);
    EXPECT(counts[5], 7);
    EXPECT(counts[6], 3);
    EXPECT(counts[7], 1);
    EXPECT(counts[9], 1);

    // TER1.PCX's run of six: pictures 0..5 go to slots 1, 0, 3, 2, 5, 4.
    EXPECT(artload_pair_swap(0), 1);
    EXPECT(artload_pair_swap(1), 0);
    EXPECT(artload_pair_swap(2), 3);
    EXPECT(artload_pair_swap(3), 2);
    EXPECT(artload_pair_swap(4), 5);
    EXPECT(artload_pair_swap(5), 4);

    // Names: a zero below ten; the facilities' mark for 34 to 64; past 64 the number less 31.
    char name[64];
    artload_num_name(name, 7, "T", "0");
    EXPECT_STR(name, "T07");
    artload_num_name(name, 10, "T", "0");
    EXPECT_STR(name, "T10");
    artload_num_name(name, 88, "T", "0");
    EXPECT_STR(name, "T88");
    artload_fac_name(name, 3, "F/", "x", "f", "0");
    EXPECT_STR(name, "F/f03");
    artload_fac_name(name, 33, "F/", "x", "f", "0");
    EXPECT_STR(name, "F/f33");
    artload_fac_name(name, 34, "F/", "x", "f", "0");
    EXPECT_STR(name, "F/xf34");
    artload_fac_name(name, 64, "F/", "x", "f", "0");
    EXPECT_STR(name, "F/xf64");
    artload_fac_name(name, 65, "F/", "x", "f", "0");
    EXPECT_STR(name, "F/f34");
    artload_fac_name(name, 69, "F/", "x", "f", "0");
    EXPECT_STR(name, "F/f38");

    // The pointer table: faction f's first 24 sprites, the sheet 37 sprites of 0x2c per faction.
    uint32_t ptrs[8 * 24];
    artload_ptr_table(ptrs, 0x78e978);
    EXPECT(ptrs[0], 0x78e978);
    EXPECT(ptrs[1], 0x78e9a4);
    EXPECT(ptrs[23], 0x78e978 + 23 * 0x2c);
    EXPECT(ptrs[24], 0x78e978 + 0x65c);
    EXPECT(ptrs[8 * 24 - 1], 0x78e978 + 7 * 0x65c + 23 * 0x2c);

    // A cursor's hot spot: the last marked column of the 32 above it, the last marked row of the 32 left of it.
    int32_t hx = -1, hy = -1;
    artload_hotspot(sheet, NULL, 34, &hx, &hy);
    EXPECT(hx, 9);
    EXPECT(hy, 17);
    artload_hotspot(sheet, NULL, 100, &hx, &hy);
    EXPECT(hx, 0);
    EXPECT(hy, 0);

    if (failures) return 1;
    printf("ui_artload: ok\n");
    return 0;
}
