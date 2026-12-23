// Unit test for the setup dialogs' pure parts (src/ui/setupdlg.c): no game files needed. The numbers are worked out by hand from
// the original's code (map_menu's rolls, size_of_planet's clamp, custom_planet's picture names, config_game's rules dialog).
#include <stdio.h>
#include <string.h>

#include "../src/ui/setupdlg.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    // The ocean: r % 7 of 0 gives (0 + 1) / 2 = 0, so 2; 1 and 2 give 1; 3 and 4 give 2, so 0; 5 and 6 give 3, clamped to 2.
    EXPECT(setupdlg_random_ocean(0), 2);
    EXPECT(setupdlg_random_ocean(1), 1);
    EXPECT(setupdlg_random_ocean(2), 1);
    EXPECT(setupdlg_random_ocean(3), 0);
    EXPECT(setupdlg_random_ocean(6), 0);
    EXPECT(setupdlg_random_ocean(7), 2);    // 7 % 7 = 0
    EXPECT(setupdlg_random_ocean(32767), 2);  // 32767 = 7 * 4681
    // The erosion: (r % 6 + 5) / 5 is 1 for 0 to 4 and 2 for 5.
    EXPECT(setupdlg_random_erosion(0), 1);
    EXPECT(setupdlg_random_erosion(4), 1);
    EXPECT(setupdlg_random_erosion(5), 2);
    EXPECT(setupdlg_random_erosion(11), 2);
    EXPECT(setupdlg_random_erosion(12), 1);

    // A custom map's side.
    EXPECT(setupdlg_clamp_side(0), 16);
    EXPECT(setupdlg_clamp_side(-5), 16);
    EXPECT(setupdlg_clamp_side(16), 16);
    EXPECT(setupdlg_clamp_side(100), 100);
    EXPECT(setupdlg_clamp_side(256), 256);
    EXPECT(setupdlg_clamp_side(300), 256);

    // The planet's pictures: the setting's own letter counts the picture, the others show the settings plus one, 1 to 3.
    char name[16];
    strcpy(name, "S1L1C1.PCX");
    setupdlg_planet_pcx(name, 1, 2, 0, 1, 2);  // ocean, third picture; clouds 1 -> 2, life 2 -> 3
    EXPECT(strcmp(name, "S3L3C2.PCX"), 0);
    setupdlg_planet_pcx(name, 5, 0, -1, 0, 7);  // clouds, first picture; ocean -1 -> 1 (clamped), life 7 -> 3
    EXPECT(strcmp(name, "S1L3C1.PCX"), 0);
    setupdlg_planet_pcx(name, 6, 1, 1, 2, 0);  // life, second picture; ocean 1 -> 2, clouds 2 -> 3
    EXPECT(strcmp(name, "S2L2C3.PCX"), 0);

    // The rules dialog: bit 0x800 is the first box, 0x2 the second; box 11 is checked when 0x100 is clear; the game state's two
    // bits are boxes 16 and 17.
    EXPECT(setupdlg_rules_to_boxes(0, 0), 1u << 11);
    EXPECT(setupdlg_rules_to_boxes(0x100, 0), 0);
    EXPECT(setupdlg_rules_to_boxes(0x800 | 0x100, 0), 1);
    EXPECT(setupdlg_rules_to_boxes(0x2 | 0x100, 0), 2);
    EXPECT(setupdlg_rules_to_boxes(0x8000 | 0x100, 0), 1u << 13);
    EXPECT(setupdlg_rules_to_boxes(0x100, 0x800000), 1u << 16);
    EXPECT(setupdlg_rules_to_boxes(0x100, 0x1000000), 1u << 17);
    EXPECT(setupdlg_rules_to_boxes(0x10000 | 0x100, 0), 0);  // the high half has no box
    uint32_t st;
    EXPECT(setupdlg_boxes_to_rules(0, &st), 0x100);
    EXPECT(st, 0);
    EXPECT(setupdlg_boxes_to_rules(1u << 11, &st), 0);
    EXPECT(setupdlg_boxes_to_rules((1u << 11) | (1u << 4) | (1u << 17), &st), 0x1000);
    EXPECT(st, 0x1000000);
    // Every low-half word comes back through the boxes.
    for (uint32_t r = 0; r < 0x10000; r += 7) {
        uint32_t b = setupdlg_rules_to_boxes(r, 0x1800000);
        EXPECT(setupdlg_boxes_to_rules(b, &st), r);
        EXPECT(st, 0x1800000);
    }

    if (failures) return 1;
    printf("ok\n");
    return 0;
}
