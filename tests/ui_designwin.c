// Unit test for the design workshop window's pure parts (src/ui/designwin.c): no game files needed. The numbers are worked out by hand
// from the original's UNK2 (the design equals a prototype's parts) and UNK3 (the design written into the scratch prototype), and the
// layout's size and offsets are asserted at compile time in designwin.h.
#include <stdio.h>
#include <string.h>

#include "../src/ui/designwin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    struct unit_proto proto;
    memset(&proto, 0, sizeof proto);
    proto.chassis = 3, proto.weapon = 7, proto.armor = 2, proto.reactor = 1, proto.abilities = 0x80000010u;
    struct designwin_parts same = {3, 7, 2, 1, (int32_t)0x80000010u};
    EXPECT(designwin_parts_match(&same, &proto), 1);
    // Each of the five numbers alone makes the answer 0.
    struct designwin_parts d = same;
    d.chassis = 4;
    EXPECT(designwin_parts_match(&d, &proto), 0);
    d = same, d.weapon = 8;
    EXPECT(designwin_parts_match(&d, &proto), 0);
    d = same, d.armor = 0;
    EXPECT(designwin_parts_match(&d, &proto), 0);
    d = same, d.reactor = 2;
    EXPECT(designwin_parts_match(&d, &proto), 0);
    d = same, d.abilities = 0x10;
    EXPECT(designwin_parts_match(&d, &proto), 0);
    // A part number over 255 never equals a byte of a prototype (the compare is of the whole numbers).
    d = same, d.chassis = 3 + 256;
    EXPECT(designwin_parts_match(&d, &proto), 0);

    // Storing: four bytes of parts, the abilities and an icon of 0xff; the rest of the record stays.
    struct unit_proto out;
    memset(&out, 0x5a, sizeof out);
    struct designwin_parts p = {9, 8, 7, 4, 0x1234};
    designwin_parts_store(&p, &out);
    EXPECT(out.chassis, 9);
    EXPECT(out.weapon, 8);
    EXPECT(out.armor, 7);
    EXPECT(out.reactor, 4);
    EXPECT(out.abilities, 0x1234);
    EXPECT(out.icon, 0xff);
    EXPECT(out.cost, 0x5a);
    EXPECT(out.flags, 0x5a5a);
    // The stored record matches the parts.
    EXPECT(designwin_parts_match(&p, &out), 1);

    // The layout: the object's last field ends at its size; the 25 buttons run up to the stack's hot spots.
    EXPECT(sizeof(struct game_designwin), 0x145b8);
    EXPECT(offsetof(struct game_designwin, button) + DW_BUTTONS * sizeof(struct game_flat_button), offsetof(struct game_designwin, spot_stack));
    EXPECT(offsetof(struct game_designwin, text) + sizeof(((struct game_designwin *)0)->text), offsetof(struct game_designwin, font_small));

    if (failures) return 1;
    printf("ui_designwin: ok\n");
    return 0;
}
