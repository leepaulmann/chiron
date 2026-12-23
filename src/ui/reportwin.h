// The reports (the game's ReportWin and ReportIf): the two objects' layouts, the constants they share, and the pure
// helpers of reportwin.c and reportif.c. See reportwin.c for what the two classes are and how the work is split.
//
// INTERNAL TO THE CLASSES: nothing outside src/ui/report*.c includes this file. The structs overlay the original's
// objects (ReportWin, the global at 0x876478, and ReportIf, at 0x885f38), which the rest of the game reaches by absolute
// address (ReportIf's report number at 0x885f40, which the Datalinks, the main interface and the satellite attack read
// and write). Field names say what a field holds, as far as the code read so far shows; a name that ends in a question
// mark in its comment is a guess from one use, and fields only the unrebuilt functions use are left as opaque ranges.
#pragma once

#include <stdint.h>

#include "../engine/game.h"
#include "ui.h"

// ---- The objects --------------------------------------------------------------------------------------------------------

enum { RW_TAB_BUTTONS = 7, RW_SCROLL_SIZE = 0x214c, RW_LISTBOX_SIZE = 0xb54, RW_FLIC_SIZE = 0xae0 };

// The reports, by number (ReportIf's `report`): the order of the switch tables in both classes' redraws.
enum {
    REPORT_INTEL = 0,     // the faction intelligence report (the Commlink's)
    REPORT_NONE = 1,      // nothing is drawn
    REPORT_LABS = 2,      // F2
    REPORT_ENERGY = 3,    // F3
    REPORT_OPS = 4,       // F4, the base operations
    REPORT_PROJECTS = 5,  // the secret projects
    REPORT_SAT = 6,       // orbital: the satellites
    REPORT_SECURITY = 7,  // the military's (the click on a unit's spot in the interface panel opens it)
    REPORT_SCORE = 8,
};

// ReportWin: the window over the map that shows the report itself (a GraphicWin). It is opened modally (by the report
// functions, still the original's) and, while it is visible, ReportIf is the main interface's sub interface.
struct game_reportwin {
    struct game_win win;     // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;  // 0x444
    GAME_PAD(0x9cc, 0xa14);
    int32_t x, y, w, h;      // 0xa14: the working numbers: init's window place and size, then (reset) the frame's corner and size
    int32_t fa24[5];         // 0xa24: not used by the functions read so far
    struct game_flat_button tab[RW_TAB_BUTTONS];  // 0xa38: closed together by reset (slot 0x168)
    GAME_PAD(0x594c, 0x5974);
    struct ui_rect frame;    // 0x5974: the drawing area inside the frame; on_redraw clips to it
    struct ui_rect title;    // 0x5984: the frame round the whole window, drawn by reset
    struct game_spot spot;   // 0x5994: hot spots of the report (256)
    int32_t cell_w, cell_h;  // 0x59a0: the size of a box of the secret projects report (draw_projects)
    GAME_PAD(0x59a8, 0x59ac);
    int32_t hover;           // 0x59ac: put to -1 by every redraw (the spot the mouse is over?)
    int32_t hover_base;      // 0x59b0: 1 when `hover` is a base's number (the energy report: else a facility's)
    int32_t zeroed[16];      // 0x59b4: put to 0 by init; the base operations report's marked bases (512 bits)
    int32_t zeroed2[4];      // 0x59f4: put to 0 by init; the military report's marked designs (128 bits, by row)
    int32_t one_marked;      // 0x5a04: 1 when exactly one base is marked (the left click; ReportIf's mark-all button)
    int32_t ops_sort;        // 0x5a08: how the base operations report is sorted (0 none, else a reportwin_ops_labels entry
                             // less one); put to 0 by ReportIf's init (by address, 0x87be80)
    uint8_t list[RW_LISTBOX_SIZE];  // 0x5a0c: a ListBox (see scroll.c)
    struct game_flat_button button_a[2];  // 0x6560
    struct ui_rect inner;    // 0x7bf8: a framed box (reset draws a frame 3 outside it)
    struct game_button_group group_a;     // 0x7c08
    struct game_flat_button button_b[3];  // 0x7c9c
    struct game_button_group group_b;     // 0x9e80
    struct game_flat_button button_c[3];  // 0x9f14
    int32_t scroll_shown;    // 0xc0f8: 1 while the scroll bar is shown (ReportIf's report shows and hides it, 0x882570)
    int32_t scroll_pos;      // 0xc0fc: the scroll bar's position (set_scroll, and on_scrolled and on_scrolling)
    int32_t scroll_lo, scroll_hi;  // 0xc100: its range (set_scroll)
    int32_t scroll_page;     // 0xc108: what Page Up and Page Down move it by (set_scroll)
    uint8_t scroll[RW_SCROLL_SIZE];  // 0xc10c: a Scroll (struct game_scroll, whose last word lies past this object's)
    struct ui_rect frame_copy;  // 0xe258: the frame, copied by reset
    int32_t line_h;          // 0xe268: the height of a line of the font at 0x8a40bc
    int32_t scroll_wanted;   // 0xe26c: set when the report wants the scroll bar shown (0x8846e4)
    int32_t changed;         // 0xe270: set when the report changes (0x8846e8, written by ReportIf by address); put to 0 by set_scroll
    struct game_time timer_a;   // 0xe274
    int32_t sat_cur;         // 0xe29c: the orbital report's loop counter (a field: left at 16 after the orbit view, 4 or 5 after the table)
    int32_t sat_pic_x, sat_pic_y;  // 0xe2a0: where the orbit view's movie picture (pic[1]) is drawn
    int32_t sat_cx, sat_cy;  // 0xe2a8: the orbit view's centre (the orbits' origin)
    struct ui_rect sat_rect; // 0xe2b0: the orbit view, later 3 smaller on each side
    struct game_time timer_b[2];  // 0xe2c0
    struct ui_rect sat_hit;  // 0xe310: the satellite attack's box (its picture saved in pic[0])
    struct game_buffer pic[2];  // 0xe320
    float sat_step;          // 0xee30: the orbit view's step (0.02), set by draw_sat
    uint8_t flic[RW_FLIC_SIZE];  // 0xee34: a movie player (its Buffer at 4 and palette at 0x5bc)
};
_Static_assert(sizeof(struct game_reportwin) == 0xf914, "layout of the game's ReportWin");
GAME_AT(struct game_reportwin, x, 0xa14);
GAME_AT(struct game_reportwin, tab, 0xa38);
GAME_AT(struct game_reportwin, frame, 0x5974);
GAME_AT(struct game_reportwin, title, 0x5984);
GAME_AT(struct game_reportwin, spot, 0x5994);
GAME_AT(struct game_reportwin, hover, 0x59ac);
GAME_AT(struct game_reportwin, hover_base, 0x59b0);
GAME_AT(struct game_reportwin, zeroed, 0x59b4);
GAME_AT(struct game_reportwin, zeroed2, 0x59f4);
GAME_AT(struct game_reportwin, one_marked, 0x5a04);
GAME_AT(struct game_reportwin, list, 0x5a0c);
GAME_AT(struct game_reportwin, button_a, 0x6560);
GAME_AT(struct game_reportwin, inner, 0x7bf8);
GAME_AT(struct game_reportwin, group_a, 0x7c08);
GAME_AT(struct game_reportwin, button_b, 0x7c9c);
GAME_AT(struct game_reportwin, group_b, 0x9e80);
GAME_AT(struct game_reportwin, button_c, 0x9f14);
GAME_AT(struct game_reportwin, scroll_pos, 0xc0fc);
GAME_AT(struct game_reportwin, scroll_page, 0xc108);
GAME_AT(struct game_reportwin, scroll, 0xc10c);
GAME_AT(struct game_reportwin, frame_copy, 0xe258);
GAME_AT(struct game_reportwin, line_h, 0xe268);
GAME_AT(struct game_reportwin, changed, 0xe270);
GAME_AT(struct game_reportwin, timer_a, 0xe274);
GAME_AT(struct game_reportwin, timer_b, 0xe2c0);
GAME_AT(struct game_reportwin, pic, 0xe320);
GAME_AT(struct game_reportwin, flic, 0xee34);

// ReportIf: the main interface's sub interface while a report is up (iface mode 5). It draws its panel into the main
// interface's Buffer, holds the report's number and the buttons and lists of the panel, and calls ReportWin.
struct game_reportif {
    void **vtable;           // 0x0
    int32_t iface_mode;      // 0x4: 5 (set by init)
    int32_t report;          // 0x8: which report, REPORT_* (0x885f40)
    int32_t x, y, w, h;      // 0xc: the working numbers: where text goes next, and the width and height left
    int32_t line_h;          // 0x1c: the height of a line of font[1]
    struct ui_rect panel[4]; // 0x20: the four framed areas of the main interface's panel (copied from 0x7af5a0, 0x7af5b0, 0x7af5d0, 0x7af5c0)
    int32_t tab_x[7];        // 0x60: the left of each tab along the panel's top
    int32_t tab_bottom;      // 0x7c
    struct game_flat_button tab[7];  // 0x80
    struct game_sprite icon[21];     // 0x4f94: 7 by 3 pictures cut from a sheet
    const struct game_sprite *faction_icon[7][3];  // 0x5330: for each faction 1 to 7, three of the game's sprites (0x78f554 on)
    struct game_flat_button button_a[7];  // 0x5384
    int32_t strip_x[7];      // 0xa298: where the seven icons of the strip go across
    GAME_PAD(0xa2b4, 0xa2cc);
    int32_t strip_y;         // 0xa2cc: and their top
    uint8_t list_a[RW_LISTBOX_SIZE];  // 0xa2d0: a ListBox
    uint8_t list_b[RW_LISTBOX_SIZE];  // 0xae24: a ListBox
    struct game_button_group group_a;  // 0xb978
    struct game_flat_button button_b[2];  // 0xba0c
    struct game_button_group group_b;  // 0xd0a4
    struct game_flat_button button_c[9];  // 0xd138
    struct game_button_group group_c;  // 0x136e4
    struct game_flat_button button_d[7];  // 0x13778
    struct game_button_group group_d;  // 0x1868c
    struct game_flat_button button_e[5];  // 0x18720
    struct game_flat_button button_f[3];  // 0x1bf9c
    struct font *font[15];   // 0x1e180: the fonts the reports are written in (find_font: see reportif_fonts)
    struct game_spot spot;   // 0x1e1bc: hot spots of the panel (256)
    struct ui_rect box;      // 0x1e1c8: the last box drawn 6 inside an area of the panel
    GAME_PAD(0x1e1d8, 0x1e1dc);
    int32_t history[19];     // 0x1e1dc: the reports shown, most recent first (report shifts them along)
    int32_t report_a, report_b;  // 0x1e228: report's second and third arguments
    int32_t big;             // 0x1e230: 1 unless the screen is 800 wide
    int32_t f1e234[1];       // 0x1e234: not used by the functions read so far
    int32_t f1e238;          // 0x1e238: when set, report leaves the scroll bar hidden
    int32_t f1e23c;          // 0x1e23c: report reads it and puts it to 0 (marks the report changed)
    int32_t f1e240;          // 0x1e240: put to 0 by init
    int32_t picked;          // 0x1e244: the id of the spot last clicked (4 after init)
    int32_t anim_step;       // 0x1e248: bl_anim's step (-1 when ReportWin's left click starts it)
    int32_t blink_x, blink_y;  // 0x1e24c: where bl_anim draws its marks in the world map's Buffer
    int32_t pairs[0x200][4]; // 0x1e254: init sets each to {i, 0, i, 0}
    struct game_sprite mark[4];  // 0x20254: four small pictures (12 by 12), one from each of four files
};
_Static_assert(sizeof(struct game_reportif) == 0x20304, "layout of the game's ReportIf");
GAME_AT(struct game_reportif, report, 0x8);
GAME_AT(struct game_reportif, x, 0xc);
GAME_AT(struct game_reportif, line_h, 0x1c);
GAME_AT(struct game_reportif, box, 0x1e1c8);
GAME_AT(struct game_reportif, panel, 0x20);
GAME_AT(struct game_reportif, tab_x, 0x60);
GAME_AT(struct game_reportif, tab_bottom, 0x7c);
GAME_AT(struct game_reportif, tab, 0x80);
GAME_AT(struct game_reportif, icon, 0x4f94);
GAME_AT(struct game_reportif, faction_icon, 0x5330);
GAME_AT(struct game_reportif, button_a, 0x5384);
GAME_AT(struct game_reportif, strip_x, 0xa298);
GAME_AT(struct game_reportif, strip_y, 0xa2cc);
GAME_AT(struct game_reportif, list_a, 0xa2d0);
GAME_AT(struct game_reportif, list_b, 0xae24);
GAME_AT(struct game_reportif, group_a, 0xb978);
GAME_AT(struct game_reportif, button_b, 0xba0c);
GAME_AT(struct game_reportif, group_b, 0xd0a4);
GAME_AT(struct game_reportif, button_c, 0xd138);
GAME_AT(struct game_reportif, group_c, 0x136e4);
GAME_AT(struct game_reportif, button_d, 0x13778);
GAME_AT(struct game_reportif, group_d, 0x1868c);
GAME_AT(struct game_reportif, button_e, 0x18720);
GAME_AT(struct game_reportif, button_f, 0x1bf9c);
GAME_AT(struct game_reportif, font, 0x1e180);
GAME_AT(struct game_reportif, spot, 0x1e1bc);
GAME_AT(struct game_reportif, history, 0x1e1dc);
GAME_AT(struct game_reportif, report_a, 0x1e228);
GAME_AT(struct game_reportif, big, 0x1e230);
GAME_AT(struct game_reportif, f1e240, 0x1e240);
GAME_AT(struct game_reportif, picked, 0x1e244);
GAME_AT(struct game_reportif, anim_step, 0x1e248);
GAME_AT(struct game_reportif, blink_x, 0x1e24c);
GAME_AT(struct game_reportif, pairs, 0x1e254);
GAME_AT(struct game_reportif, mark, 0x20254);

// ReportWin's init, which ReportIf's init calls (reportwin.c).
void UI_THIS reportwin_init(struct game_reportwin *rw);

// ---- Pure parts -----------------------------------------------------------------------------------------------------------

// Where ReportWin's window goes (init): its working numbers (x, y, w, h), the frame and the title rectangles, and the
// rectangle given to the window's init. On an 800 by 600 screen (big 0) the report is 0x28a by 0x175 and centred in 800
// across, its bottom at 0x184; on a larger one it is 0xc8 taller, centred across the screen, 0xd4 above its bottom.
struct reportwin_layout {
    int32_t x, y, w, h;
    struct ui_rect frame, title;
    int32_t win_x, win_y, win_w, win_h;
};
void reportwin_layout(struct reportwin_layout *l, int big, int screen_w, int screen_h);

// The secret projects report's boxes: how many rows of them the frame holds below the heading (54 pixels a row, after 5),
// a box's width (two columns in the frame, 6 in from its sides, less 1), and where box k (counted across, two to a row)
// of the rows from `scroll` down goes: 2 apart across, 56 down, from the heading's bottom left.
int reportwin_projects_rows(int frame_bottom, int head_bottom);
int reportwin_projects_cell_w(int frame_left, int frame_right);
void reportwin_projects_cell(int k, int scroll, int head_left, int head_bottom, int cell_w, int32_t *x, int32_t *y);

// The military report: the rows of boxes the frame holds (43 pixels a row from the first box's top), and the design row i
// of its list is about (the 64 basic designs, then the faction's own 64).
int reportwin_security_rows(int frame_bottom, int box_top);
int reportwin_security_proto(int i, int faction);

// The base operations report: the rows of boxes the body holds (a box and 2 a row, 6 left over), the spacing of the
// pictures of a row (the citizens' faces or the units, `count` of them over `span`: `full` apart when one or none, else
// shared out, between 1 and `full`), the turns left to build what costs `total` with `stored` minerals and the surplus
// (the surplus taken as between 1 and 99999 for the division, the answer between 0 and 999999), and the labels the
// report's sorting is named by (the sort's number less one; ReportIf's list of best bases uses them too).
int reportwin_ops_rows(int body_top, int body_bottom, int step);
int reportwin_ops_spacing(int span, int count, int full);
int reportwin_ops_turns(int total, int stored, int surplus);

// The orbital report: the object goes on past the struct (ReportIf is 0xfac0 after it); the orbit view's dots are at
// rw + 0xf918.
struct sat_tail {             // at rw + 0xf918
    int32_t total;            // 0xf918: the satellites of factions 1 to 7 (all four kinds) added up; the first `total` of the
                              //         16 dots are drawn
    int32_t done;             // 0xf91c: the satellite attack's explosion is over (exp_anim)
    int32_t attacked;         // 0xf920: the attack has been carried out
    int32_t att_faction, att_target, att_kind, att_base;  // 0xf924: start_attack's arguments, for action_sat_attack
    int32_t frame;            // 0xf934: the explosion's frame (0 to 16)
    float x[16];              // 0xf938: the dots' positions (relative to the centre) ...
    float y[16];              // 0xf978
    float vx[16];             // 0xf9b8: ... and their velocities
    float vy[16];             // 0xf9f8
    float k[16];              // 0xfa38: first the orbit radius, then the angular speed, finally speed squared times the step
    int32_t shown[16];        // 0xfa78: 1 for dot i when i < total
};
_Static_assert(offsetof(struct sat_tail, x) == 0x20, "sat_tail x");      // 0xf938
_Static_assert(offsetof(struct sat_tail, y) == 0x60, "sat_tail y");      // 0xf978
_Static_assert(offsetof(struct sat_tail, vx) == 0xa0, "sat_tail vx");    // 0xf9b8
_Static_assert(offsetof(struct sat_tail, vy) == 0xe0, "sat_tail vy");    // 0xf9f8
_Static_assert(offsetof(struct sat_tail, k) == 0x120, "sat_tail k");     // 0xfa38
_Static_assert(offsetof(struct sat_tail, shown) == 0x160, "sat_tail shown");  // 0xfa78
_Static_assert(sizeof(struct sat_tail) == 0x1a0, "sat_tail");            // ends at 0xfab8
struct reportwin_sat_table { int y, h, row_h, name_w, col_w, cols; };
void reportwin_sat_table(struct reportwin_sat_table *t, int y, int w, int h, int expansion);
void reportwin_sat_view(int *x, int *y, const struct ui_rect *frame);
int reportwin_sat_bases(int faction);
extern const int16_t reportwin_ops_labels[8];

// The left ends of the seven tabs along ReportIf's panel before init moves them right (by panel[3].left, plus 0x2b
// more on a wide screen, plus 0x2e): 0x25 apart on an 800-wide screen (wide 0), else 0x2a.
void reportif_tab_starts(int32_t tabs[7], int wide);
// The base operations report's sort (ReportIf's merge_sort, 0x4acc30): the pairs (base, key, scratch base, scratch key)
// from lo to hi in order of key, largest first, equal keys kept in order; lo and hi kept within 0 and count - 1.
void reportif_merge_pairs(int32_t (*pairs)[4], int count, int lo, int hi);

// The sprite of the game's table (an index from 0x78f554, 0x2c bytes each) ReportIf keeps for faction row `row` (0 for
// faction 1) and picture `j` (0 to 2). For the player's own row on a wide screen the original reads from 0x78f5d8
// instead (three entries later), and picture 0 there is the next sprite: answers the address.
uint32_t reportif_faction_icon(int row, int j, int own_and_wide);

// The strip of seven icons in ReportIf's panel: the left of the first, and the step, from the panel area's left and
// the icon's width; the top from the area's top and bottom and the icon's height (halved toward 0).
void reportif_strip(int32_t x[7], int32_t *y, int left, int top, int bottom, int icon_w, int icon_h, int wide);

// The fonts ReportIf finds (size, style), in the order of its font[] field.
extern const int8_t reportif_fonts[15][2];
