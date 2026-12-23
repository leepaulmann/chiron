// Unit test for the reports' pure parts (src/ui/reportwin.c and reportif.c): no game files needed. The numbers are those
// the original's code gives (ReportWin_init's place and size, ReportIf_init's tabs, faction icons, icon strip and fonts),
// worked out by hand from the disassembly.
#include <stdio.h>

#include "../src/ui/reportwin.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

static void expect_rect(int line, const char *what, const struct ui_rect *r, int left, int top, int right, int bottom) {
    if (r->left != left || r->top != top || r->right != right || r->bottom != bottom) {
        printf("FAIL line %d: %s = {%d, %d, %d, %d}, expected {%d, %d, %d, %d}\n", line, what, r->left, r->top, r->right, r->bottom,
               left, top, right, bottom);
        failures++;
    }
}
#define EXPECT_RECT(r, l, t, rr, b) expect_rect(__LINE__, #r, &(r), l, t, rr, b)

int main(void) {
    // ReportWin's place: 800 by 600 (the screen's size isn't read).
    struct reportwin_layout l;
    reportwin_layout(&l, 0, 1234, 999);
    EXPECT(l.w, 0x28a);
    EXPECT(l.h, 0x175);
    EXPECT(l.x, 0x4b);
    EXPECT(l.y, 0xf);
    EXPECT_RECT(l.title, 0x17, 0, 0x2a1, 0x175);
    EXPECT_RECT(l.frame, 0x1a, 3, 0x29e, 0x140);
    EXPECT(l.win_x, 0x34);
    EXPECT(l.win_y, 0xf);
    EXPECT(l.win_w, 0x2d8);
    EXPECT(l.win_h, 0x175);
    // A larger screen: centred across, 0xd4 above the bottom, 0xc8 taller.
    reportwin_layout(&l, 1, 0x400, 0x300);
    EXPECT(l.h, 0x229);
    EXPECT(l.x, 0xbb);
    EXPECT(l.y, 3);
    EXPECT_RECT(l.frame, 0x1a, 3, 0x29e, 0x1f4);
    EXPECT(l.win_x, 0xa4);
    // The halving rounds toward 0 (cdq, sub, sar), also below 0.
    reportwin_layout(&l, 1, 0x401, 0x300);
    EXPECT(l.x, 0xbb);
    reportwin_layout(&l, 1, 0x200, 0x300);
    EXPECT(l.x, -0x45);

    // ReportIf's sort: largest key first, equal keys in their order; the range clamped to the count and put in order.
    {
        int32_t pairs[8][4];
        static const int keys[8] = {3, 7, 3, 9, 1, 7, 0, 5};
        for (int i = 0; i < 8; i++) pairs[i][0] = i, pairs[i][1] = keys[i], pairs[i][2] = pairs[i][3] = -1;
        reportif_merge_pairs(pairs, 6, 99, -4);  // 0 to 5
        static const int order[6] = {3, 1, 5, 0, 2, 4};
        for (int i = 0; i < 6; i++) EXPECT(pairs[i][0], order[i]);
        EXPECT(pairs[1][1], 7);
        EXPECT(pairs[6][0], 6);  // past the count: untouched
        EXPECT(pairs[6][2], -1);
        EXPECT(pairs[5][2], 4);  // the scratch half holds the merged run
        for (int i = 0; i < 8; i++) pairs[i][0] = i, pairs[i][1] = keys[i];
        reportif_merge_pairs(pairs, 8, 7, 4);  // 4 to 7 only
        EXPECT(pairs[3][0], 3);
        EXPECT(pairs[4][0], 5);
        EXPECT(pairs[5][0], 7);
        EXPECT(pairs[6][0], 4);
        EXPECT(pairs[7][0], 6);
        reportif_merge_pairs(pairs, 0, 0, 5);  // no bases: nothing
        EXPECT(pairs[0][0], 0);
    }

    // ReportIf's tabs.
    int32_t tabs[7];
    reportif_tab_starts(tabs, 0);
    EXPECT(tabs[1], 0x25);
    EXPECT(tabs[6], 0xde);
    reportif_tab_starts(tabs, 1);
    EXPECT(tabs[0], 0);
    EXPECT(tabs[3], 0x7e);
    EXPECT(tabs[6], 0xfc);

    // The factions' icons: the game's sprites 0x25 apart by faction, the player's own on a wide screen from 0x78f5d8.
    EXPECT(reportif_faction_icon(0, 0, 0), 0x78f554);
    EXPECT(reportif_faction_icon(1, 2, 0), 0x78fc08);
    EXPECT(reportif_faction_icon(2, 0, 1), 0x7902bc);
    EXPECT(reportif_faction_icon(2, 1, 1), 0x790290);
    EXPECT(reportif_faction_icon(2, 2, 1), 0x790290);

    // The strip of icons.
    int32_t x[7], y;
    reportif_strip(x, &y, 10, 20, 50, 30, 36, 0);
    EXPECT(x[0], 26);
    EXPECT(x[6], 260);
    EXPECT(y, 17);
    reportif_strip(x, &y, 10, 20, 51, 30, 36, 1);
    EXPECT(x[0], 27);
    EXPECT(x[6], 279);
    EXPECT(y, 17);
    reportif_strip(x, &y, 0, 0, 0, 30, 3, 0);
    EXPECT(y, -1);

    // The fonts.
    EXPECT(reportif_fonts[0][0], 0xa);
    EXPECT(reportif_fonts[2][1], 2);
    EXPECT(reportif_fonts[3][1], 1);
    EXPECT(reportif_fonts[12][0], 0x12);
    EXPECT(reportif_fonts[12][1], 2);
    EXPECT(reportif_fonts[14][0], 0x20);

    // The secret projects report on an 800 by 600 screen: the frame {0x1a, 3, 0x29e, 0x140}, a line 13 high (heading's
    // bottom 3 + 13 + 9 = 25).
    EXPECT(reportwin_projects_rows(0x140, 25), 5);  // 320 - 25 - 5 = 290, / 54
    EXPECT(reportwin_projects_rows(25 + 5 + 53, 25), 0);
    EXPECT(reportwin_projects_cell_w(0x1a, 0x29e), 318);  // (644 - 6) / 2 - 1
    EXPECT(reportwin_projects_cell_w(0, 9), 0);           // (9 - 6) / 2 - 1
    int32_t cx, cy;
    reportwin_projects_cell(0, 0, 0x1d, 25, 318, &cx, &cy);
    EXPECT(cx, 0x1d);
    EXPECT(cy, 27);
    reportwin_projects_cell(3, 0, 0x1d, 25, 318, &cx, &cy);
    EXPECT(cx, 0x1d + 320);
    EXPECT(cy, 27 + 56);
    reportwin_projects_cell(4, 1, 0x1d, 25, 318, &cx, &cy);  // row 2, the list scrolled by a row
    EXPECT(cx, 0x1d);
    EXPECT(cy, 27 + 56);
    // The military report: rows of 43 from the first box's top (27).
    EXPECT(reportwin_security_rows(0x140, 27), 6);  // 293 / 43
    EXPECT(reportwin_security_rows(27 + 42, 27), 0);
    EXPECT(reportwin_security_proto(0, 3), 0);
    EXPECT(reportwin_security_proto(63, 3), 63);
    EXPECT(reportwin_security_proto(64, 3), 192);
    EXPECT(reportwin_security_proto(127, 1), 127);

    // The base operations report on a 1024 by 768 screen: the frame's top 3 and bottom 0x1f4, a line 13 high (the body's
    // top 3 + 13 + 0x24 = 52), boxes 0x28 high and 2 apart.
    EXPECT(reportwin_ops_rows(52, 0x1f4, 0x2a), 10);  // (500 - 52 - 6) / 42
    EXPECT(reportwin_ops_rows(52, 52 + 6 + 41, 0x2a), 0);
    // The citizens across a row 0x30b wide less 0xe2 (553): 9 citizens 69 apart at most 0x22; one or none 0x22.
    EXPECT(reportwin_ops_spacing(553, 9, 0x22), 0x22);
    EXPECT(reportwin_ops_spacing(553, 1, 0x22), 0x22);
    EXPECT(reportwin_ops_spacing(553, 0, 0x22), 0x22);
    EXPECT(reportwin_ops_spacing(553, 30, 0x22), 19);  // 553 / 29
    EXPECT(reportwin_ops_spacing(10, 30, 0x28), 1);    // 10 / 29 = 0, at least 1
    EXPECT(reportwin_ops_spacing(-20, 3, 0x28), 1);
    // Turns left: 30 to build with 17 stored and 2 a turn: (2 + 13 - 1) / 2 = 7.
    EXPECT(reportwin_ops_turns(30, 17, 2), 7);
    EXPECT(reportwin_ops_turns(30, 30, 2), 0);   // built already
    EXPECT(reportwin_ops_turns(30, 17, 0), 12);  // a surplus of 0 divides by 1: (0 + 13 - 1)
    EXPECT(reportwin_ops_turns(30, 17, -5), 7);  // (-5 + 12) / 1
    EXPECT(reportwin_ops_turns(30, 17, -20), 0); // below 0: none
    EXPECT(reportwin_ops_turns(3000000, 0, 1), 999999);
    EXPECT(reportwin_ops_labels[0], 0x28);
    EXPECT(reportwin_ops_labels[7], 0x2ae);

    // The orbital report on an 800 by 600 screen (the frame's corner 0x1a, 3 and size 0x284 by 0x13d).
    struct reportwin_sat_table st;
    reportwin_sat_table(&st, 3, 0x284, 0x13d, 0);
    EXPECT(st.y, 0x35);
    EXPECT(st.h, 0x10b);
    EXPECT(st.row_h, 26);    // (0x10b - 0x35 - 2) / 8
    EXPECT(st.name_w, 214);  // a third
    EXPECT(st.cols, 4);
    EXPECT(st.col_w, 106);   // (0x280 - 214) / 4
    reportwin_sat_table(&st, 3, 0x284, 0x13d, 1);
    EXPECT(st.name_w, 128);  // a fifth
    EXPECT(st.cols, 5);
    EXPECT(st.col_w, 102);
    struct ui_rect frame = {0x1a, 3, 0x29e, 0x140};
    int vx, vy;
    reportwin_sat_view(&vx, &vy, &frame);
    EXPECT(vx, 60);
    EXPECT(vy, 76);

    if (failures) return 1;
    printf("ui_reportwin: all passed\n");
    return 0;
}
