// Unit test for the Datalinks' pure parts (src/ui/datalink.c): no game files needed. The numbers are worked out from the
// disassembly (the divisions by 10000 are the original's multiplication by 0x68db8bad, which rounds towards zero).
#include <stdio.h>
#include <string.h>

#include "../src/ui/datalink.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    // Entry numbers.
    EXPECT(datalink_make_id(14, 62), 140062);
    EXPECT(datalink_make_id(0, 0), 0);
    int cat, entry;
    datalink_split_id(140062, &cat, &entry);
    EXPECT(cat, 14);
    EXPECT(entry, 62);
    datalink_split_id(30000 + 143, &cat, &entry);
    EXPECT(cat, 3);
    EXPECT(entry, 143);
    datalink_split_id(9999, &cat, &entry);
    EXPECT(cat, 0);
    EXPECT(entry, 9999);
    datalink_split_id(-5, &cat, &entry);  // towards zero
    EXPECT(cat, 0);
    EXPECT(entry, -5);

    // The history.
    int32_t h[DATALINK_HISTORY] = {0};
    int n = datalink_history_push(h, 0, 7);
    EXPECT(n, 1);
    EXPECT(h[0], 7);
    n = datalink_history_push(h, n, 7);  // the same as the last: not added
    EXPECT(n, 1);
    n = datalink_history_push(h, n, 8);
    EXPECT(n, 2);
    EXPECT(h[1], 8);
    n = datalink_history_push(h, n, 7);  // an older one again is added
    EXPECT(n, 3);
    for (int i = 0; i < DATALINK_HISTORY; i++) h[i] = 100 + i;
    n = datalink_history_push(h, DATALINK_HISTORY, 5);  // full: the oldest goes
    EXPECT(n, DATALINK_HISTORY);
    EXPECT(h[0], 101);
    EXPECT(h[DATALINK_HISTORY - 2], 100 + DATALINK_HISTORY - 1);
    EXPECT(h[DATALINK_HISTORY - 1], 5);

    // The Social Engineering shade.
    EXPECT(datalink_social_shade(0), 255);
    EXPECT(datalink_social_shade(4), 255);
    EXPECT(datalink_social_shade(5), 254);
    EXPECT(datalink_social_shade(999), 255 - 199);

    // List lines.
    char buf[64];
    datalink_item_text(buf, "Scout", " - ", 30001, 0);
    EXPECT(strcmp(buf, "Scout"), 0);
    datalink_item_text(buf, "Scout", " - ", 30001, 1);
    EXPECT(strcmp(buf, "Scout - 30001"), 0);

    // The title's inside.
    const int32_t frame[4] = {10, 20, 110, 60};
    int32_t in[4];
    datalink_title_inner(frame, in);
    EXPECT(in[0], 13);
    EXPECT(in[1], 23);
    EXPECT(in[2], 107);
    EXPECT(in[3], 57);

    // The Social Engineering models: group and choice in it (the original's 53-words-a-record arithmetic,
    // folded into 0xd4 strides; the heading of a group is the record's start, its choices 0x14 in).
    EXPECT(datalink_social_group(0), 0);
    EXPECT(datalink_social_group(4), 0);
    EXPECT(datalink_social_group(5), 1);
    EXPECT(datalink_social_group(19), 3);
    EXPECT(datalink_social_item(0), -1);   // a heading
    EXPECT(datalink_social_item(1), 0);
    EXPECT(datalink_social_item(4), 3);
    EXPECT(datalink_social_item(5), -1);
    EXPECT(datalink_social_item(7), 1);
    EXPECT(datalink_social_name_off(0, -1), 0);
    EXPECT(datalink_social_name_off(0, 0), 0x14);
    EXPECT(datalink_social_name_off(0, 3), 0x20);
    EXPECT(datalink_social_name_off(1, -1), 0xd4);
    EXPECT(datalink_social_name_off(3, 2), 0x298);
    EXPECT(datalink_social_tech_off(0, 0), 4);
    EXPECT(datalink_social_tech_off(2, 1), 0x1b0);
    EXPECT(datalink_social_effects_off(0, 0), 0x24);
    EXPECT(datalink_social_effects_off(1, 2), 0x150);
    EXPECT(datalink_social_effects_off(3, 3), 0x324);

    // Where a block of effects starts (the division rounds towards zero, as the original's does).
    EXPECT(datalink_social_effects_y(100, 200, 20, 3), 120);
    EXPECT(datalink_social_effects_y(100, 200, 19, 5), 102);
    EXPECT(datalink_social_effects_y(100, 150, 20, 3), 95);
    EXPECT(datalink_social_effects_y(100, 151, 20, 3), 96);  // -9 / 2 is -4, not -5

    // A font's line height: height and first when a font is set, else the ascent.
    EXPECT(datalink_font_line_height(-1, 5, 7), 5);
    EXPECT(datalink_font_line_height(0, 5, 7), 7);
    EXPECT(datalink_font_line_height(2, 5, 7), 9);
    // The terraforming page's text starts 0x67 right of the picture's corner, except for the kinds 16-18 (no picture).
    EXPECT(datalink_terraform_shift(0), 0x67);
    EXPECT(datalink_terraform_shift(10), 0x67);
    EXPECT(datalink_terraform_shift(15), 0x67);
    EXPECT(datalink_terraform_shift(16), 0);
    EXPECT(datalink_terraform_shift(18), 0);
    EXPECT(datalink_terraform_shift(19), 0x67);

    if (failures) return 1;
    printf("ui_datalink: ok\n");
    return 0;
}
