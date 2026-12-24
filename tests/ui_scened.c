// Unit test for the scenario editor's pure parts (src/ui/scened.c): the check boxes packed from and unpacked into the
// game's words, and the diplomacy editor's layout. No game files needed; the bit pairs are read from the originals
// (personality 0x4dbd20, strategy 0x4dbfb0, rules 0x4dc230, scenario rules 0x4dc520, victory 0x4dc860, the unit editor
// 0x4dda50, the diplomacy editor's run 0x4db080).
#include <stdio.h>

#include "../src/ui/scened.h"

static int failures;
static void check_(int line, const char *what, long long got, long long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %#llx, expected %#llx\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long long)(expr), (long long)(want))
#define EXPECT_RECT(r, l, t, rr, b) (EXPECT((r).left, l), EXPECT((r).top, t), EXPECT((r).right, rr), EXPECT((r).bottom, b))

int main(void) {
    // Personality: the emphases by being nonzero, the fight's sign in two bits, flags and flags_ext bits; the bits above
    // 10 kept.
    struct scened_personality p = {{0, 3, 0, -1}, -2, 0x800000 | 0x1000000 | 0x10, 0x20};
    EXPECT(scened_personality_pack(0xf0000000, &p), 0xf0000000 | 0x2 | 0x8 | 0x20 | 0x40 | 0x100 | 0x400);
    p.fight = 5;
    EXPECT(scened_personality_pack(0x7ff, &p) & 0x30, 0x10);
    // Unpacked: both fight bits or none is 0; the flags' four bits cleared first, other bits kept.
    p = (struct scened_personality){{9, 9, 9, 9}, 9, 0xffffffff, 0xffffffff};
    scened_personality_unpack(0x30 | 0x1 | 0x80 | 0x200, &p);
    EXPECT(p.emphasis[0], 1);
    EXPECT(p.emphasis[1], 0);
    EXPECT(p.fight, 0);
    EXPECT(p.flags, 0xfc3fffff | 0x400000 | 0x2000000);
    EXPECT(p.flags_ext, 0xffffffdf);
    scened_personality_unpack(0x20, &p);
    EXPECT(p.fight, -1);
    scened_personality_unpack(0x10, &p);
    EXPECT(p.fight, 1);

    // Strategy: bits 0..6 from the flags, 7..12 from flags_ext (whose bit 0x20 is skipped).
    EXPECT(scened_strategy_pack(0, 0x4000000 | 0x200000, 0x40 | 0x1), 0x1 | 0x40 | 0x80 | 0x1000);
    EXPECT(scened_strategy_pack(0xffffe000, 0, 0x20), 0xffffe000);
    uint32_t flags = 0xffffffff, ext = 0xffffffff;
    scened_strategy_unpack(0x8 | 0x100, &flags, &ext);
    EXPECT(flags, 0x3dfffff | 0x80000000);
    EXPECT(ext, 0xffffffa0 | 0x2);

    // Rules: a fresh word; bit 11 is set when the rules' 0x100 is clear.
    EXPECT(scened_rules_pack(0, 0), 0x800);
    EXPECT(scened_rules_pack(0x100 | 0x800 | 0x400, 0x800000), 0x1 | 0x8000 | 0x10000);
    uint32_t rules = 0, view = 0;
    scened_rules_unpack(0x1 | 0x800 | 0x20000, &rules, &view);
    EXPECT(rules, 0x800);
    EXPECT(view, 0x1000000);
    rules = 0;
    scened_rules_unpack(0, &rules, &view);
    EXPECT(rules, 0x100);

    // Scenario rules: rules bits and the scenario word's four.
    EXPECT(scened_scen_rules_pack(0xffff8000, 0x200000 | 0x1000000, 0x4), 0xffff8000 | 0x1 | 0x800 | 0x2000);
    rules = 0xffffffff;
    uint32_t scen = 0xff;
    scened_scen_rules_unpack(0x2 | 0x200 | 0x4000, &rules, &scen);
    EXPECT(rules, 0x7808ffff | 0x400000);
    EXPECT(scen, 0xf0 | 0x1 | 0x8);

    // Victory: rules and view bits.
    EXPECT(scened_victory_pack(0, 0x80000, 0x80000 | 0x8000), 0x80 | 0x800 | 0x1000);
    rules = 0xffffffff;
    view = 0xffffffff;
    scened_victory_unpack(0x4 | 0x10, &rules, &view);
    EXPECT(rules, 0x87f7ffff | 0x20000000);
    EXPECT(view, 0x19f37fff | 0x40000);

    // A unit: six flags bits and the state's 0x100.
    EXPECT(scened_veh_pack(0xff00, 0x400 | 0x20, 0x100), 0xff00 | 0x1 | 0x20 | 0x40);
    uint16_t vf = 0xffff;
    uint32_t st = 0xffffffff;
    scened_veh_unpack(0x2 | 0x10, &vf, &st);
    EXPECT(vf, 0xf81f | 0x80 | 0x40);
    EXPECT(st, 0xfffffeff);

    // The diplomacy editor, 0x2f6 wide in a Buffer frame of 0..0x2f6, 0..0x18e: the title strip 0x14 high at 4; the list on
    // the left third, the boxes on the right half; four buttons a quarter of (0x2ee + 2) apart, 0x14 high, 4 up.
    struct scened_diplo_layout l;
    scened_diplo_layout(&l, 0x2f6, (struct ui_rect){0, 0, 0x2f6, 0x18e});
    EXPECT_RECT(l.title, 4, 4, 0x2f2, 0x18);
    EXPECT_RECT(l.list_box, 4, 0x1f, 0xfc - 4, 0x172);  // 0x2f6 / 3 = 0xfc
    EXPECT_RECT(l.check_box, 0x17b + 4, 0x1f, 0x2f6 - 4, 0x172);
    EXPECT_RECT(l.button[0], 4, 0x176, 0xbe, 0x18a);  // (0x2ee + 2) / 4 = 0xbc; 4 + 0xbc - 2 = 0xbe
    EXPECT_RECT(l.button[1], 0xc0, 0x176, 0x17a, 0x18a);
    EXPECT_RECT(l.button[3], 0x238, 0x176, 0x2f2, 0x18a);
    // A negative span rounds towards zero.
    scened_diplo_layout(&l, 9, (struct ui_rect){0, 0, 3, 30});
    EXPECT_RECT(l.button[0], 4, 6, 2, 26);  // span -3: (-3 + 0) / 4 = 0

    // The paint button's picture: modes below 6 and from 0x1a on by the mode; an item mode by its place, less the items
    // without a bit at or before it (counted from the last down, so a place lowered can pass another empty item).
    {
        int32_t bits[20];
        for (int i = 0; i < 20; i++) bits[i] = 1 << i;
        EXPECT(scened_paint_pic(5, bits), 0x3f8);
        EXPECT(scened_paint_pic(0x1a, bits), 0x40d);
        EXPECT(scened_paint_pic(6 + 5, bits), 0x3f9 + 5);
        bits[2] = bits[7] = 0;
        EXPECT(scened_paint_pic(6 + 5, bits), 0x3f9 + 4);
        EXPECT(scened_paint_pic(6 + 7, bits), 0x3f9 + 5);
        bits[3] = 0;
        EXPECT(scened_paint_pic(6 + 3, bits), 0x3f9 + 1);
        EXPECT(scened_paint_pic(6 + 1, bits), 0x3f9 + 1);
    }

    if (failures) return 1;
    printf("ui_scened: all passed\n");
    return 0;
}
