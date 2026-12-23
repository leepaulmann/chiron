// Unit test for the Console's pure parts (src/ui/console.c): no game files needed. The numbers are worked out by hand from the
// original's code (ready_search's measure, the cursor ring, set_ai's packing) for a map 80 squares wide, half width 40.
#include <stdio.h>

#include "../src/ui/console.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

static const char *test_name(int id) {
    static const char *names[] = {"fox", "Zeta", "alpha", "GAMMA"};
    return names[id];
}

int main(void) {
    // The ring of 32 cursor places: one on, wrapping after 31 (and -1, the compiler's remainder, to 0); one back, 31 after 0.
    EXPECT(console_ring_next(0), 1);
    EXPECT(console_ring_next(31), 0);
    EXPECT(console_ring_next(-1), 0);
    EXPECT(console_ring_prev(0), 31);
    EXPECT(console_ring_prev(5), 4);

    struct console_map round = {80, 50, 40, 0}, flat = {80, 50, 40, 1};

    // A column difference of 50 is 30 the other way round a map that wraps (more than the half width), 50 on a flat one.
    EXPECT(console_distance(50, -3, &round), 16);  // (30 + 3) / 2
    EXPECT(console_distance(50, -3, &flat), 26);   // (50 + 3) / 2
    EXPECT(console_distance(40, 0, &round), 20);   // exactly the half width: not turned round

    // ready_search's measure: the larger difference less ((sum / 2 - the smaller + 1) / 2).
    EXPECT(console_base_rank(50, -3, &round), 23);  // 30 - ((16 - 3 + 1) / 2)
    EXPECT(console_base_rank(50, -3, &flat), 38);   // 50 - ((26 - 3 + 1) / 2)
    EXPECT(console_base_rank(0, 0, &round), 0);
    EXPECT(console_base_rank(2, -2, &round), 2);    // 2 - ((2 - 2 + 1) / 2)
    EXPECT(console_base_rank(-6, 2, &round), 5);    // 6 - ((4 - 2 + 1) / 2)

    // A cursor step: round the map's sides unless it is flat, never off its top or bottom.
    int x = -1, y = -1;
    EXPECT(console_step(79, 10, 1, 1, &round, &x, &y), 1);
    EXPECT(x, 0);
    EXPECT(y, 11);
    EXPECT(console_step(0, 10, -1, 0, &round, &x, &y), 1);
    EXPECT(x, 79);
    x = y = -1;
    EXPECT(console_step(79, 10, 1, 0, &flat, &x, &y), 0);
    EXPECT(x, -1);
    EXPECT(console_step(5, 0, 0, -1, &round, &x, &y), 0);
    EXPECT(console_step(5, 49, 0, 1, &round, &x, &y), 0);

    // set_ai's check boxes: a bit for each of the four switches that is set.
    const int32_t a[4] = {1, 0, 5, 0}, b[4] = {0, 0, 0, -1};
    EXPECT(console_ai_bits(a), 5);
    EXPECT(console_ai_bits(b), 8);

    // destroy's list: the item's bit on the square, but never items 10 and 11, item 5 under bit 8, item 0 under bit 0x80000.
    EXPECT(console_destroy_lists(1, 0x8004, 0x4), 1);
    EXPECT(console_destroy_lists(1, 0x8000, 0x4), 0);
    EXPECT(console_destroy_lists(1, 0x8004, 0), 0);
    EXPECT(console_destroy_lists(10, 0xffffffff, 0x4), 0);
    EXPECT(console_destroy_lists(11, 0xffffffff, 0x4), 0);
    EXPECT(console_destroy_lists(5, 0x10, 0x10), 1);
    EXPECT(console_destroy_lists(5, 0x18, 0x10), 0);
    EXPECT(console_destroy_lists(0, 0x8000, 0x8000), 1);
    EXPECT(console_destroy_lists(0, 0x88000, 0x8000), 0);

    // A tectonic payload's reach: one up to altitude 2 (number 3), the table's entry for 4 to 6, entry 6 above.
    const int32_t reach[8] = {100, 101, 102, 103, 104, 105, 106, 107};
    EXPECT(console_tectonic_count(0x40, reach), 1);   // altitude 2: number 3
    EXPECT(console_tectonic_count(0x60, reach), 104); // altitude 3: number 4
    EXPECT(console_tectonic_count(0xbf, reach), 106); // altitude 5: number 6
    EXPECT(console_tectonic_count(0xe0, reach), 106); // altitude 7: number 8, held at 6

    // The sorts: keys from the largest down carrying their items; names from A to Z without regard to case.
    int32_t items[5] = {10, 11, 12, 13, 14}, keys[5] = {3, 9, 3, 1, 7};
    console_sort_by_key(items, keys, 5);
    EXPECT(keys[0], 9);
    EXPECT(items[0], 11);
    EXPECT(items[1], 14);
    EXPECT(items[2], 10);  // the two 3s keep their order
    EXPECT(items[3], 12);
    EXPECT(items[4], 13);
    int32_t ids[4] = {0, 1, 2, 3};
    console_sort_by_name(ids, 4, test_name);
    EXPECT(ids[0], 2);
    EXPECT(ids[1], 0);
    EXPECT(ids[2], 3);
    EXPECT(ids[3], 1);
    int32_t few[3] = {1, 0, 2};
    console_sort_by_name(few, 2, test_name);  // only the first two are sorted
    EXPECT(few[0], 0);
    EXPECT(few[1], 1);
    EXPECT(few[2], 2);

    // upgrade's fit: an armed design with no weaker weapon and armor; the AI only built ones of the same group.
    struct console_design o = {1, 1, 0, 3, 0, 1, 2, 1, 1, 0};
    struct console_design n = {1, 1, 0, 3, 0, 1, 4, 2, 1, 0};
    EXPECT(console_upgrade_fits(&o, &n, 0), 1);
    n.built = 0;
    EXPECT(console_upgrade_fits(&o, &n, 0), 0);  // a prototype: the player's only
    EXPECT(console_upgrade_fits(&o, &n, 1), 1);
    n.built = 1, n.group = 4;
    EXPECT(console_upgrade_fits(&o, &n, 0), 0);
    EXPECT(console_upgrade_fits(&o, &n, 1), 1);
    n.group = 3, n.offense = 0;
    EXPECT(console_upgrade_fits(&o, &n, 1), 0);  // a weaker weapon
    n.offense = 1, n.plan = 3;
    EXPECT(console_upgrade_fits(&o, &n, 0), 0);  // another plan
    EXPECT(console_upgrade_fits(&o, &n, 1), 1);  // both combat plans: the player's
    n.plan = 1, n.sets = 1;
    EXPECT(console_upgrade_fits(&o, &n, 1), 0);
    n.sets = 0, n.chassis = 1;
    EXPECT(console_upgrade_fits(&o, &n, 1), 0);
    // Weaker armor: the player's only, not to defense 1, and with a strictly stronger weapon for an armed design.
    n.chassis = 0, o.defense = 3, n.defense = 2, n.offense = 2;
    EXPECT(console_upgrade_fits(&o, &n, 0), 0);
    EXPECT(console_upgrade_fits(&o, &n, 1), 1);
    n.offense = 1;
    EXPECT(console_upgrade_fits(&o, &n, 1), 0);
    n.offense = 2, n.defense = 1;
    EXPECT(console_upgrade_fits(&o, &n, 1), 0);
    // An unarmed design: the same weapon, and weaker armor (not 1) is the player's.
    o.offense = 0, o.weapon = 9, n.offense = 0, n.weapon = 9, n.defense = 2;
    EXPECT(console_upgrade_fits(&o, &n, 1), 1);
    n.weapon = 10;
    EXPECT(console_upgrade_fits(&o, &n, 1), 0);
    n.weapon = 9, n.active = 0;
    EXPECT(console_upgrade_fits(&o, &n, 1), 0);
    n.active = 1, n.obsolete = 1;
    EXPECT(console_upgrade_fits(&o, &n, 1), 0);

    // The AI's price: 300 at difficulty 3, top ranking 7: a discount of 300 * 3 / 10 / 1 = 90.
    EXPECT(console_upgrade_ai_price(300, 3, 7, 5000, 6000, 0, 1, 0, 4), 210);   // 210 < 5000 / 7
    EXPECT(console_upgrade_ai_price(300, 3, 7, 1400, 6000, 0, 1, 0, 4), -1);    // 1400 / 7 = 200: not below
    EXPECT(console_upgrade_ai_price(300, 3, 7, 1500, 1000, 0, 0, 0, 2), 255);   // richer than the rival past 1000: 45 off
    EXPECT(console_upgrade_ai_price(300, 3, 7, 1500, 1000, 0, 0, 0, 4), -1);    // 1500 / 6 = 250
    EXPECT(console_upgrade_ai_price(300, 3, 7, 2500, 1000, 0, 0, 0, 4), 300);   // past 2000: no discount
    EXPECT(console_upgrade_ai_price(300, 3, 7, 1500, 1000, 1, 0, 0, 4), 255);   // defensive: 1500 / 5 = 300
    EXPECT(console_upgrade_ai_price(300, 3, 7, 1000, 900, 1, 0, 1, 4), -1);     // power: 1000 / 4 = 250
    EXPECT(console_upgrade_ai_price(300, 3, 5, 5000, 6000, 0, 0, 0, 4), 270);   // top ranking 5: 90 / 3 = 30 off

    // assemble's check boxes: each leaves out its kind of unit, and only when its bit is set.
    EXPECT(console_assemble_excludes(0, 99, 2, 0x4200, 0, 9), 0);           // no boxes: everyone joins
    EXPECT(console_assemble_excludes(1, 4, 0, 0, 0, 0), 0);                 // 4 from the cursor is near enough
    EXPECT(console_assemble_excludes(1, 6, 0, 0, 0, 0), 1);
    EXPECT(console_assemble_excludes(2, 0, 1, 0, 0, 0), 1);                 // sentry
    EXPECT(console_assemble_excludes(2, 0, 2, 0, 0, 0), 1);                 // hold
    EXPECT(console_assemble_excludes(2, 0, 3, 0, 0, 0), 0);
    EXPECT(console_assemble_excludes(4, 0, 0, 0x1000200, 0, 0), 1);         // automated with a goal
    EXPECT(console_assemble_excludes(4, 0, 0, 0x0000200, 0, 0), 1);         // automated (0x200 is in 0x4200 too)
    EXPECT(console_assemble_excludes(4, 0, 0, 0x1000000, 0, 0), 0);         // the goal bit alone
    EXPECT(console_assemble_excludes(4, 0, 0, 0x4000, 0, 0), 1);            // exploring
    EXPECT(console_assemble_excludes(8, 0, 0, 0, 0, 0), 1);                 // land
    EXPECT(console_assemble_excludes(8, 0, 0, 0, 1, 0), 0);
    EXPECT(console_assemble_excludes(0x10, 0, 0, 0, 1, 0), 1);              // sea
    EXPECT(console_assemble_excludes(0x20, 0, 0, 0, 2, 0), 1);              // air
    EXPECT(console_assemble_excludes(0x40, 0, 0, 0, 0, 6), 1);              // combat plans 0, 1, 5, 6
    EXPECT(console_assemble_excludes(0x40, 0, 0, 0, 0, 2), 0);
    EXPECT(console_assemble_excludes(0x80, 0, 0, 0, 0, 4), 1);              // defensive plans 2, 4
    EXPECT(console_assemble_excludes(0x80, 0, 0, 0, 0, 3), 0);              // plan 3 is in no box
    EXPECT(console_assemble_excludes(0x100, 0, 0, 0, 0, 9), 1);             // formers
    EXPECT(console_assemble_excludes(0x200, 0, 0, 0, 0, 0xb), 1);
    EXPECT(console_assemble_excludes(0x400, 0, 0, 0, 0, 0xc), 1);           // 7, 8, 0xa, 0xc
    EXPECT(console_assemble_excludes(0x400, 0, 0, 0, 0, 9), 0);
    EXPECT(console_assemble_excludes(0x7ef, 0, 0, 0, 1, 3), 0);             // every box but the sea one: a sea unit of plan 3, near, idle
    if (failures) return 1;
    printf("ui_console: all passed\n");
    return 0;
}
