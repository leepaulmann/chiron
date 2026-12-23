// Unit test for the base screen's pure parts (src/ui/basewin.c): no game files needed. The answers are those of the original's
// on_status (0x41dad0) and on_redraw (0x41e790), worked out from the disassembly.
#include <stdio.h>

#include "../src/ui/basewin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

int main(void) {
    // Every button is shown, whatever the faction and the mode, but for 16 and 21.
    for (int i = 0; i < BW_BUTTONS; i++) {
        if (i == 16 || i == 21) continue;
        EXPECT(basewin_status_shows(i, 0, 0), BW_SHOW_BUTTON);
        EXPECT(basewin_status_shows(i, 1, 1), BW_SHOW_BUTTON);
    }
    // Button 16: an alien faction's base shows its own button there instead (the mode doesn't matter).
    EXPECT(basewin_status_shows(16, 0, 0), BW_SHOW_BUTTON);
    EXPECT(basewin_status_shows(16, 0, 1), BW_SHOW_BUTTON);
    EXPECT(basewin_status_shows(16, 1, 0), BW_SHOW_ALIEN);
    EXPECT(basewin_status_shows(16, 1, 1), BW_SHOW_ALIEN);
    // Button 21: only in the scenario editor's mode (the faction doesn't matter).
    EXPECT(basewin_status_shows(21, 0, 0), BW_SHOW_NONE);
    EXPECT(basewin_status_shows(21, 1, 0), BW_SHOW_NONE);
    EXPECT(basewin_status_shows(21, 0, 1), BW_SHOW_BUTTON);
    EXPECT(basewin_status_shows(21, 1, 1), BW_SHOW_BUTTON);

    // The resource panel's tab buttons: 10 for tab 0, 11 for tab 1, 9 for tab 2; only the tab's own is set.
    for (int tab = 0; tab < 3; tab++) {
        EXPECT(basewin_tab_button_state(10, tab), tab == 0);
        EXPECT(basewin_tab_button_state(11, tab), tab == 1);
        EXPECT(basewin_tab_button_state(9, tab), tab == 2);
    }
    // A tab out of range sets none.
    EXPECT(basewin_tab_button_state(9, 3) + basewin_tab_button_state(10, 3) + basewin_tab_button_state(11, 3), 0);
    EXPECT(basewin_tab_button_state(10, -1), 0);

    // The governor's priority buttons (update_gov_buttons, 0x41e560): a human faction's base by its governor word (the priority's bit
    // and the governor on), an AI's by the faction's weight.
    EXPECT(basewin_gov_button_on(0, 0x81000000u, 1, 0), 1);
    EXPECT(basewin_gov_button_on(0, 0x01000000u, 1, 7), 0);
    EXPECT(basewin_gov_button_on(0, 0x80000000u, 1, 7), 0);
    EXPECT(basewin_gov_button_on(1, 0x82000000u, 1, 0), 1);
    EXPECT(basewin_gov_button_on(3, 0x87000000u, 1, 1), 0);
    EXPECT(basewin_gov_button_on(3, 0x88000000u, 1, 0), 1);
    EXPECT(basewin_gov_button_on(2, 0, 0, 3), 1);
    EXPECT(basewin_gov_button_on(2, 0xffffffffu, 0, 0), 0);

    // init's layout (0x41e8d0), worked out from the disassembly for made-up panels.
    static struct game_basewin bw;
    const struct ui_rect panel[BW_PANELS] = {{8, 10, 308, 130}, {310, 10, 610, 130}, {620, 10, 820, 130}, {830, 10, 1016, 130}};
#define RECT(r, l, t, ri, b)                                                                                                     \
    do {                                                                                                                         \
        EXPECT((r).left, l);                                                                                                     \
        EXPECT((r).top, t);                                                                                                      \
        EXPECT((r).right, ri);                                                                                                   \
        EXPECT((r).bottom, b);                                                                                                   \
    } while (0)
    bw.words_40b18[5] = bw.words_40b18[6] = 9;
    EXPECT(basewin_layout(&bw, 1, panel, 1000), 490);
    EXPECT(bw.words_40b18[5] + bw.words_40b18[6], 0);
    // A wider screen: the energy allocation's frame moved down by its height and 3, the left column's frames after it.
    RECT(bw.rects[BW_RECT_EXPENSES], 0xa6, 0x104, 0x2bb, 0x15d);
    RECT(bw.rects[BW_RECT_ENERGY_ALLOC], 0xa6, 0x160, 0x2bb, 0x1b9);
    RECT(bw.rects[BW_RECT_COMMERCE_LABEL], 30, 214, 160, 381);
    RECT(bw.rects[BW_RECT_GOVERNOR], 0x1b, 190, 0xa3, 384);
    RECT(bw.rects[BW_RECT_COMMERCE], 0x1e, 193, 0xa0, 213);
    RECT(bw.rects[BW_RECT_NUTRIENT_1], 0x1e, 0x39, 0xa0, 184);
    RECT(bw.rects[BW_RECT_NUTRIENT_2], 0x1e, 0x24, 0xa0, 0x38);
    RECT(bw.rects[BW_RECT_NUTRIENT_3], 0x1b, 0x21, 0xa3, 187);
    RECT(bw.rects[BW_RECT_RES_WINDOW], 0xa6, 0x21, 0x230, 0x101);
    RECT(bw.rects[BW_RECT_FACILITY_1], 0x236, 0x24, 0x2b8, 0x38);
    RECT(bw.rects[BW_RECT_FACILITY_2], 0x236, 0x39, 0x2b8, 0xfe);
    RECT(bw.rects[BW_RECT_FACILITY_3], 0x233, 0x21, 0x2bb, 0x101);
    RECT(bw.button_rect[0], 0x17d, 449, 0x26b, 469);
    RECT(bw.button_rect[1], 0x83, 449, 0x171, 469);
    RECT(bw.rect_misc, 0x1b, 387, 0xa3, 443);
    // Fitted to the panels.
    RECT(bw.rects[BW_RECT_GARRISON], 830, 14, 1012, 126);
    RECT(bw.rects[BW_RECT_PRODUCTION], 12, 14, 171, 126);
    RECT(bw.button_rect[13], 174, 103, 823, 123);
    RECT(bw.button_rect[12], 174, 81, 823, 101);
    RECT(bw.rects[BW_RECT_QUEUE_PANEL], 175, 14, 304, 74);
    RECT(bw.rects[BW_RECT_QUEUE_TITLE], 178, 17, 301, 37);
    RECT(bw.rects[BW_RECT_QUEUE_LIST], 178, 39, 301, 71);
    RECT(bw.button_rect[20], 178, 17, 301, 37);
    RECT(bw.rects[BW_RECT_POP], 624, 72, 758, 126);
    RECT(bw.rects[BW_RECT_BASE_NAME], 624, 14, 816, 69);
    RECT(bw.button_rect[16], 765, 75, 813, 123);
    RECT(bw.rects[BW_RECT_SUPPORT_TAB], 314, 14, 606, 126);
    RECT(bw.rects[BW_RECT_SUPPORT_1], 317, 17, 603, 37);
    RECT(bw.rects[BW_RECT_SUPPORT_2], 317, 39, 603, 123);
    RECT(bw.button_rect[21], 569, 231, 693, 251);

    // A screen 800 wide: the energy allocation's frame is the expenses', the buttons below are at fixed places, and the height is
    // the room above the interface, at most 0x18e.
    EXPECT(basewin_layout(&bw, 0, panel, 500), 0x18e);
    EXPECT(basewin_layout(&bw, 0, panel, 300), 300);
    RECT(bw.rects[BW_RECT_ENERGY_ALLOC], 0xa6, 0x104, 0x2bb, 0x15d);
    RECT(bw.rects[BW_RECT_GOVERNOR], 0x1b, 0x92, 0xa3, 0x128);
    RECT(bw.rects[BW_RECT_COMMERCE_LABEL], 0x1e, 0xaa, 0xa0, 0x125);
    RECT(bw.button_rect[0], 0x175, 0x162, 0x227, 0x176);
    RECT(bw.button_rect[1], 0xbf, 0x162, 0x171, 0x176);
    RECT(bw.rect_misc, 0x1b, 0x12b, 0xa3, 0x15c);

    // The nutrients panel's grid (draw_nutrients, 0x411240).
    int cols, rows;
    basewin_box_grid(20, 10, 100, 40, &cols, &rows);  // as many columns as the cost factor
    EXPECT(cols, 10);
    EXPECT(rows, 2);
    basewin_box_grid(30, 10, 100, 4, &cols, &rows);  // doubled until twice the rows fit in the height
    EXPECT(cols, 20);
    EXPECT(rows, 2);
    basewin_box_grid(10, 60, 100, 50, &cols, &rows);  // a factor too wide: the smallest square (4), two more
    EXPECT(cols, 6);
    EXPECT(rows, 2);
    basewin_box_grid(0, 60, 100, 50, &cols, &rows);
    EXPECT(cols, 2);
    EXPECT(rows, 0);
    EXPECT(basewin_growth_turns(0, 5, 0, 7), 1);
    EXPECT(basewin_growth_turns(10, 5, 0, 7), 3);
    EXPECT(basewin_growth_turns(10, -3, 7, 9), 4);
    EXPECT(basewin_growth_turns(10, 0, 0, 9), 9);

    // The citizens' panel (draw_pop, 0x414b40): 5 citizens, 1 specialist, 1 talent, 1 drone, 1 superdrone: the workers 0 to 3 are
    // a talent, two content (one of them counted among the drones' places), and from the drones' place on, drone then superdrone.
    EXPECT(basewin_citizen_mood(0, 5, 1, 1, 1, 1), 0);
    EXPECT(basewin_citizen_mood(1, 5, 1, 1, 1, 1), 1);
    EXPECT(basewin_citizen_mood(2, 5, 1, 1, 1, 1), 1);
    EXPECT(basewin_citizen_mood(3, 5, 1, 1, 2, 1), 3);
    EXPECT(basewin_citizen_mood(2, 5, 1, 1, 2, 0), 2);
    EXPECT(basewin_citizen_step(1, 200, 48), 48);
    EXPECT(basewin_citizen_step(4, 200, 48), 48);   // (200 - 48) / 3 = 50, at most the height
    EXPECT(basewin_citizen_step(9, 200, 48), 19);   // 152 / 8
    EXPECT(basewin_citizen_step(9, 40, 48), 1);     // no room: 1
    EXPECT(basewin_citizen_step(3, 100, 0), 1);

    // The units-supported panel (draw_supported, 0x40c850).
    basewin_support_grid(0, 200, 62, &cols, &rows);  // (200 - 12) / 62 = 3 columns; no unit: one row
    EXPECT(cols, 3);
    EXPECT(rows, 1);
    basewin_support_grid(7, 200, 62, &cols, &rows);
    EXPECT(rows, 3);
    basewin_support_grid(20, 200, 62, &cols, &rows);  // at most three rows
    EXPECT(rows, 3);
    basewin_support_grid(5, 100, 62, &cols, &rows);   // one column at least
    EXPECT(cols, 1);
    EXPECT(rows, 3);
    basewin_support_grid(2, 1000, 62, &cols, &rows);  // at most three columns
    EXPECT(cols, 3);
    EXPECT(rows, 1);

    // The energy allocation's split (draw_energy_alloc, 0x411980): psych, economy, labs.
    int split[3];
    basewin_energy_split(0, 5, 4, split);  // 50% economy: (20 + 4) / 10 = 2, the labs the rest
    EXPECT(split[0], 0);
    EXPECT(split[1], 2);
    EXPECT(split[2], 2);
    basewin_energy_split(3, 5, 7, split);  // psych (21 + 4) / 10 = 2; economy (14 + 4) / 10 = 1
    EXPECT(split[0], 2);
    EXPECT(split[1], 1);
    EXPECT(split[2], 4);
    basewin_energy_split(7, 7, 10, split);  // the economy's share below 0 (-4 tenths): none
    EXPECT(split[0], 7);
    EXPECT(split[1], 0);
    EXPECT(split[2], 3);
    basewin_energy_split(5, 5, 20000, split);  // held to 9999
    EXPECT(split[0], 4999);
    EXPECT(split[1], 0);
    EXPECT(split[2], 5000);
    basewin_energy_split(5, 5, -3, split);
    EXPECT(split[0] + split[1] + split[2], 0);

    // The expenses' icons (draw_expenses, 0x412aa0): 194 over the largest row, held to 1..5.
    int fit;
    EXPECT(basewin_icon_step(6, 194, 1, 5, &fit), 5);
    EXPECT(fit, 39);
    EXPECT(basewin_icon_step(50, 194, 1, 5, &fit), 3);  // 3.88
    EXPECT(fit, 65);
    EXPECT(basewin_icon_step(0, 194, 1, 5, &fit), 5);   // no row: as large as it goes
    EXPECT(basewin_icon_step(500, 194, 1, 5, &fit), 1);
    EXPECT(fit, 195);
    EXPECT(basewin_icon_step(-2, 194, 1, 5, &fit), 1);

    // The retooling penalty (production, 0x417040): the first 10 rows kept, half of the rest.
    EXPECT(basewin_retool_kept(30, 10, 50), 20);
    EXPECT(basewin_retool_kept(31, 10, 50), 20);   // 10.5 truncated
    EXPECT(basewin_retool_kept(30, 0, 100), 0);
    EXPECT(basewin_retool_kept(5, 10, 50), 8);     // below the exemption: -2.5 truncated towards 0

    // Half a square's height on the map of the base's squares (draw_farm, 0x40f0f0).
    EXPECT(basewin_farm_half(-1, -1), 24);         // (50 + 1) / 4 * 2
    EXPECT(basewin_farm_half(1, 1), 24);           // the scale 1/1: 50 too
    EXPECT(basewin_farm_half(3, 4), 18);           // 37 + 1 = 38: 9 * 2
    EXPECT(basewin_farm_half(0, 1), 24);

    // A drag (on_mouse_move, 0x41b1f0): over another kind of spot, 2; over a square or citizen, 1 on the one pressed, 2 elsewhere;
    // a square pressed outside the map's squares leaves the hover word as it was.
    EXPECT(basewin_drag_hover(0, 0, 1, 1, 1), 2);
    EXPECT(basewin_drag_hover(0, 1, 0, 1, 1), 2);
    EXPECT(basewin_drag_hover(0, 0, 0, 1, 1), 1);
    EXPECT(basewin_drag_hover(0, 0, 0, 0, 1), 2);
    EXPECT(basewin_drag_hover(0, 0, 0, 0, 0), 0);
    EXPECT(basewin_drag_hover(2, 0, 0, 1, 0), 2);
    EXPECT(basewin_drag_hover(0, 1, 1, 1, 0), 1);  // a citizen: `known` doesn't matter
    EXPECT(basewin_drag_hover(1, 1, 1, 0, 1), 2);
    // Its cursors: the window's square, an alien specialist's (type 2: 4 + 2), the panel's.
    EXPECT(basewin_drag_cursor(1, 0, 0), 0x7764d0 + 0x2c);
    EXPECT(basewin_drag_cursor(6, 1, 0), 0x75b710 + 2 * 0x2c);
    EXPECT(basewin_drag_cursor(4, 0, 1), 0x7765c0);
    EXPECT(basewin_drag_cursor(1, 1, 1), 0x7ad1b0 + 0x2c);

    // The resource map's grid (farm_get, 0x409100), for a frame 400 wide from x 100 at y 30: the grid's left edge at
    // 100 + 200 - 0xc0 = 108.
    {
        const struct ui_rect map = {100, 30, 500, 300};
        int dx, dy, px, py;
        EXPECT(basewin_farm_cell(107, 40, &map, &dx, &dy, &px, &py), 0);
        EXPECT(basewin_farm_cell(108 + 0x180, 40, &map, &dx, &dy, &px, &py), 0);
        EXPECT(basewin_farm_cell(200, 29, &map, &dx, &dy, &px, &py), 0);
        EXPECT(basewin_farm_cell(200, 30 + 0xc0, &map, &dx, &dy, &px, &py), 0);
        EXPECT(basewin_farm_cell(108, 30, &map, &dx, &dy, &px, &py), 1);
        EXPECT(dx, -3);
        EXPECT(dy, -3);
        EXPECT(px + py, 0);
        EXPECT(basewin_farm_cell(108 + 200, 30 + 100, &map, &dx, &dy, &px, &py), 1);  // cell (2, 2): 200 = 2 * 96 + 8, 100 = 2 * 48 + 4
        EXPECT(dx, 1);
        EXPECT(dy, 1);
        EXPECT(px, 8);
        EXPECT(py, 4);
        const struct ui_rect odd = {0, 0, 401, 100};  // an odd width: half of it truncated (200)
        EXPECT(basewin_farm_cell(8, 0, &odd, &dx, &dy, &px, &py), 1);
        EXPECT(px, 0);
    }

    // base_killed (0x41a620): the screen's base number after base 5 is gone.
    EXPECT(basewin_after_kill(7, 5), 6);
    EXPECT(basewin_after_kill(5, 5), -1);
    EXPECT(basewin_after_kill(3, 5), 3);
    EXPECT(basewin_after_kill(0, 0), -1);

    // check_veh (0x41a8b0): a unit on the base's square (10, 20), or one the base (number 4) supports.
    EXPECT(basewin_veh_concerns(10, 20, -1, 10, 20, 4), 1);
    EXPECT(basewin_veh_concerns(11, 20, 4, 10, 20, 4), 1);
    EXPECT(basewin_veh_concerns(10, 21, 3, 10, 20, 4), 0);
    EXPECT(basewin_veh_concerns(11, 20, -1, 10, 20, 4), 0);

    if (failures) printf("%d failures\n", failures);
    else printf("ui_basewin: all passed\n");
    return failures != 0;
}
