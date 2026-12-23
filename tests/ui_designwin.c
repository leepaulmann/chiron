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
    // design_workshop's row unit: with a zoom, factor * num / den; without, (font height + 16) * factor / 16 toward zero.
    EXPECT(designwin_ws_unit(3, 4, 12, 132), 99);
    EXPECT(designwin_ws_unit(0, 4, 12, 132), 231);   // 28 * 132 / 16 = 231
    EXPECT(designwin_ws_unit(-1, 4, 13, 75), 135);   // 29 * 75 / 16 = 135.9
    EXPECT(designwin_ws_unit(0, 1, -20, 75), -18);  // -4 * 75 / 16 = -18.75, toward zero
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

    // ---- group A (the drawing functions) -------------------------------------------------------------------------------------------
    // The number a slot has among the faction's sixty-four: the prototype number modulo 64 (C's sign) plus one.
    EXPECT(designwin_slot_number(0), 1);
    EXPECT(designwin_slot_number(63), 64);
    EXPECT(designwin_slot_number(64), 1);
    EXPECT(designwin_slot_number(65), 2);
    EXPECT(designwin_slot_number(0x7f), 64);
    EXPECT(designwin_slot_number(-1), 0);  // the original's and/dec/or/inc on 0x8000003f gives -1, then one is added
    // The weapon model's scale (float bits) by mode.
    EXPECT(designwin_weapon_scale(0), 0x3e19999a);
    EXPECT(designwin_weapon_scale(2), 0x3e19999a);
    EXPECT(designwin_weapon_scale(3), 0x3da3d70a);
    EXPECT(designwin_weapon_scale(8), 0x3da3d70a);
    EXPECT(designwin_weapon_scale(9), 0x3d75c28f);
    EXPECT(designwin_weapon_scale(10), 0x3da3d70a);
    // The stack's tiles: ten across the room between the arrows (each with three pixels of margin), a gap of two, less two for the frame.
    EXPECT(designwin_stack_tile_width(60, 840), 75);    // (840 - 3 - 63 + 2) / 10 - 2 = 776 / 10 - 2
    EXPECT(designwin_stack_tile_width(0, 28), 0);       // (28 - 3 - 3 + 2) / 10 - 2 = 24 / 10 - 2
    EXPECT(designwin_stack_tile_width(100, 50), -7);    // (50 - 3 - 103 + 2) / 10 - 2 = -54 / 10 (toward zero) - 2
    // A tile's name is cut at its second space.
    {
        char a[] = "ab cd ef", b[] = "ab cd", c[] = "abcd", d[] = "a  b", e[] = "";
        designwin_cut_second_space(a);
        designwin_cut_second_space(b);
        designwin_cut_second_space(c);
        designwin_cut_second_space(d);
        designwin_cut_second_space(e);
        EXPECT(strcmp(a, "ab cd"), 0);
        EXPECT(strcmp(b, "ab cd"), 0);
        EXPECT(strcmp(c, "abcd"), 0);
        EXPECT(strcmp(d, "a "), 0);
        EXPECT(strcmp(e, ""), 0);
    }
    // The "obsolete" note blinks: the frame count in twelves, shown on two of every three of those.
    EXPECT(designwin_blink(0), 0);
    EXPECT(designwin_blink(11), 0);
    EXPECT(designwin_blink(12), 1);
    EXPECT(designwin_blink(35), 1);
    EXPECT(designwin_blink(36), 0);
    EXPECT(designwin_blink(48), 1);
    // The picture's size from the zoom fraction, or the fixed size when it has no numerator.
    {
        int w, h;
        designwin_picture_size(2, 4, &w, &h);
        EXPECT(w, 50);
        EXPECT(h, 37);
        designwin_picture_size(0, 0, &w, &h);
        EXPECT(w, 187);
        EXPECT(h, 140);
        designwin_picture_size(-3, 7, &w, &h);
        EXPECT(w, 187);
        EXPECT(h, 140);
    }

    // ---- group B helpers ----
    // The ability boxes: each of the first 29 bits takes the first free slot; a third is dropped, and bits 29 to 31 are not abilities.
    int32_t slot[2];
    designwin_refill_slots(slot, 0x15);
    EXPECT(slot[0], 0);
    EXPECT(slot[1], 2);
    designwin_refill_slots(slot, 1u << 5);
    EXPECT(slot[0], 5);
    EXPECT(slot[1], -1);
    designwin_refill_slots(slot, 0xe0000000u);
    EXPECT(slot[0], -1);
    EXPECT(slot[1], -1);
    designwin_refill_slots(slot, 0);
    EXPECT(slot[0], -1);

    // The keys: Return, Escape, the arrows, Page Up and Down, End and Home, and the keypad's digits that do the same.
    EXPECT(designwin_key_action(13), DWK_DONE);
    EXPECT(designwin_key_action(27), DWK_CLOSE);
    EXPECT(designwin_key_action(33), DWK_PAGE_BACK);
    EXPECT(designwin_key_action(105), DWK_PAGE_BACK);
    EXPECT(designwin_key_action(34), DWK_PAGE_FORWARD);
    EXPECT(designwin_key_action(99), DWK_PAGE_FORWARD);
    EXPECT(designwin_key_action(35), DWK_END);
    EXPECT(designwin_key_action(97), DWK_END);
    EXPECT(designwin_key_action(36), DWK_HOME);
    EXPECT(designwin_key_action(103), DWK_HOME);
    EXPECT(designwin_key_action(37), DWK_ARROW_PREV);
    EXPECT(designwin_key_action(100), DWK_ARROW_PREV);
    EXPECT(designwin_key_action(39), DWK_ARROW_NEXT);
    EXPECT(designwin_key_action(102), DWK_ARROW_NEXT);
    EXPECT(designwin_key_action(38), DWK_NONE);
    EXPECT(designwin_key_action(65), DWK_NONE);
    EXPECT(designwin_key_char_button('M'), 6);
    EXPECT(designwin_key_char_button('o'), 6);
    EXPECT(designwin_key_char_button('U'), 7);
    EXPECT(designwin_key_char_button('u'), 7);
    EXPECT(designwin_key_char_button('x'), 0);

    // The stack's pages: nine back or forward round the count (a negative remainder is made 0), End shows the last ten.
    EXPECT(designwin_stack_page(DWK_PAGE_BACK, 5, 20), 16);
    EXPECT(designwin_stack_page(DWK_PAGE_BACK, 15, 20), 6);
    EXPECT(designwin_stack_page(DWK_PAGE_BACK, 0, 5), 0);
    EXPECT(designwin_stack_page(DWK_PAGE_FORWARD, 15, 20), 4);
    EXPECT(designwin_stack_page(DWK_END, 3, 20), 10);
    EXPECT(designwin_stack_page(DWK_END, 3, 7), 0);
    EXPECT(designwin_stack_center(7, 20), 2);
    EXPECT(designwin_stack_center(1, 20), 16);
    EXPECT(designwin_stack_center(2, 3), 0);
    EXPECT(designwin_stack_center(0, 3), -2);  // (the remainder keeps its sign, as the original's)
    EXPECT(designwin_stack_step(0, 10, -1), 10);
    EXPECT(designwin_stack_step(5, 10, -1), 4);
    EXPECT(designwin_stack_step(9, 10, 1), 0);
    EXPECT(designwin_stack_step(4, 10, 1), 5);

    // The presets' roles, ids 9 to 22; any other id has none.
    static const int roles[14] = {2, 3, 1, 4, 0xa, 6, 7, 8, 9, 0x11, 0xd, 0xe, 0xb, 0xc};
    for (int i = 0; i < 14; i++) EXPECT(designwin_role(9 + i), roles[i]);
    EXPECT(designwin_role(8), -1);
    EXPECT(designwin_role(23), -1);
    EXPECT(designwin_role(-2), -1);

    // Which designs an upgrade offers.
    struct rules_weapon weapons[4];
    struct rules_armor armors[3];
    memset(weapons, 0, sizeof weapons), memset(armors, 0, sizeof armors);
    weapons[0].offense = 1, weapons[1].offense = 5, weapons[2].offense = 0, weapons[3].offense = 6;
    armors[0].defense = 1, armors[1].defense = 2, armors[2].defense = 3;
    struct unit_proto cur, cand;
    memset(&cur, 0, sizeof cur), memset(&cand, 0, sizeof cand);
    cur.chassis = 1, cur.weapon = 1, cur.armor = 1, cur.plan = 1;
    cand = cur;
    cand.armor = 2;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 1);
    cand = cur, cand.weapon = 0;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 0);  // a weaker weapon
    cand = cur, cand.weapon = 3;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 1);
    cand = cur, cand.chassis = 2;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 0);
    cand = cur, cand.abilities = 0x8000;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 0);
    cand = cur, cand.abilities = 0x4000;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 1);
    cur.plan = 5, cand = cur, cand.plan = 1;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 0);  // a non-combat plan differs
    cur.plan = 2, cand = cur, cand.plan = 3;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 1);
    cand.plan = 4;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 0);
    cur.plan = 1, cur.weapon = 2;  // a weapon with no offense: the same weapon only
    cand = cur;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 1);
    cand.weapon = 3;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 0);
    cur.weapon = 1, cur.armor = 2;  // worse armor needs a stronger weapon, and no armor of defense 1
    cand = cur, cand.armor = 1;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 0);
    cand.weapon = 3;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 1);
    cand.armor = 0;
    EXPECT(designwin_upgrade_fits(&cur, &cand, weapons, armors), 0);

    // The number an ability's cost shows.
    EXPECT(designwin_ability_cost(-1, 0, 4, 2), 2);
    EXPECT(designwin_ability_cost(-1, 0, 1, 2), 0);
    EXPECT(designwin_ability_cost(-1, 0, 9, 2), 2);
    EXPECT(designwin_ability_cost(-1, 0, 9, 0), 0);
    EXPECT(designwin_ability_cost(-2, 0, 5, 3), 4);
    EXPECT(designwin_ability_cost(-3, 0, 5, 3), 2);
    EXPECT(designwin_ability_cost(-4, 4, 5, 3), 3);
    EXPECT(designwin_ability_cost(-5, 2, 5, 3), 6);
    EXPECT(designwin_ability_cost(-6, 2, 5, 3), 5);
    EXPECT(designwin_ability_cost(-7, 2, 5, 3), 3);

    // What a chassis does to the weapon and armor.
    int armor = 7;
    EXPECT(designwin_chassis_weapon(1, 5, 0, 5, &armor), 0x17);
    EXPECT(armor, 0);
    armor = 7;
    EXPECT(designwin_chassis_weapon(1, 0x18, 0, 5, &armor), 0x18);
    EXPECT(designwin_chassis_weapon(1, 0x10, 1, 5, &armor), 0x10);
    EXPECT(designwin_chassis_weapon(1, 0x10, 2, 5, &armor), 0x17);  // mode 2 or more drops the weapon, then a missile is asked for
    armor = 7;
    EXPECT(designwin_chassis_weapon(0, 3, 0, 5, &armor), 3);
    EXPECT(armor, 7);
    EXPECT(designwin_chassis_weapon(0, 3, 0, 99, &armor), 0);
    EXPECT(designwin_chassis_weapon(0, 0x17, 0, 5, &armor), 0);
    EXPECT(designwin_chassis_weapon(0, 0x18, 0, 5, &armor), 0);
    EXPECT(designwin_chassis_weapon(0, 0x19, 0, 5, &armor), 0);

    // The panels' layout, from four made-up panels.
    const int32_t stack[4] = {10, 20, 30, 40}, flash[4] = {100, 110, 120, 130}, info[4] = {200, 210, 220, 230}, panel[4] = {300, 310, 320, 330};
    struct designwin_panels pl;
    designwin_layout_panels(&pl, stack, flash, info, panel);
    EXPECT(pl.view.left, 0x8c);
    EXPECT(pl.view.bottom, 0x140);
    EXPECT(pl.part[3].left, 0x1ce);
    EXPECT(pl.part[3].right, 0x231);
    EXPECT(pl.part[5].bottom, 0x118);
    EXPECT(pl.stack.left, 104);  // the help line's left, plus 4
    EXPECT(pl.stack.top, 20);
    EXPECT(pl.stack.bottom, 40);
    EXPECT(pl.flash.left, 103);
    EXPECT(pl.flash.top, 113);
    EXPECT(pl.flash.right, 117);
    EXPECT(pl.flash.bottom, 17);  // the stack's top less 3
    EXPECT(pl.info.left, 204);
    EXPECT(pl.info.bottom, 226);
    EXPECT(pl.panel.left, 304);
    EXPECT(pl.panel.right, 316);
    EXPECT(pl.title.left, 307);
    EXPECT(pl.title.top, 317);
    EXPECT(pl.title.bottom, 338);
    EXPECT(pl.buttons.top, 341);
    EXPECT(pl.buttons.bottom, 323);

    // The nine buttons from a client rectangle of 500 by 300.
    struct ui_rect client = {0, 0, 500, 300}, nine[9];
    designwin_layout_buttons(nine, &client);
    EXPECT(nine[4].left, 27);
    EXPECT(nine[4].top, 260);
    EXPECT(nine[4].right, 107);
    EXPECT(nine[4].bottom, 280);
    EXPECT(nine[5].left, 110);
    EXPECT(nine[7].left, 276);
    EXPECT(nine[8].left, 359);
    EXPECT(nine[8].right, 439);
    EXPECT(nine[1].left, 27);
    EXPECT(nine[1].top, 234);
    EXPECT(nine[1].bottom, 254);
    EXPECT(nine[2].left, 110);
    EXPECT(nine[2].right, 190);
    EXPECT(nine[0].left, 359);
    EXPECT(nine[0].top, 234);
    EXPECT(nine[3].left, 276);
    EXPECT(nine[3].right, 356);
    EXPECT(nine[3].bottom, 254);

    // The stack's arrows, the preset buttons' width and the window's place.
    struct ui_rect prev, next;
    const int32_t prev_src[4] = {50, 60, 70, 80}, next_src[4] = {1, 2, 3, 4};
    designwin_layout_arrows(&prev, &next, prev_src, next_src, 100);
    EXPECT(prev.left, 108);
    EXPECT(prev.top, 60);
    EXPECT(prev.right, 128);
    EXPECT(prev.bottom, 80);
    EXPECT(next.left, 1);
    EXPECT(next.bottom, 4);
    struct ui_rect b1 = {10, 0, 100, 0}, b2 = {100, 0, 10, 0};
    EXPECT(designwin_preset_width(&b1), 43);
    EXPECT(designwin_preset_width(&b2), -46);
    int wx, wy;
    designwin_window_pos(&wx, &wy, 1024, 768, 300, 400, 200);
    EXPECT(wx, 378);
    EXPECT(wy, 968);

    if (failures) return 1;
    printf("ui_designwin: ok\n");
    return 0;
}
