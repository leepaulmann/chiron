// The comm window (DiploPop), the pure parts: where its boxes lie and the small numbers it works out. See diplopop.c.
#pragma once

#include <stdint.h>

#include "ui.h"

enum { DIPLOPOP_SIZE = 0x433c };

// The nine boxes init lays out in the interface (left, top, right, bottom each), in the object's order (0x20c4 on).
struct diplopop_layout {
    struct ui_rect title;    // 0x20c4: the window's title bar, over the faction's emblem
    struct ui_rect logo;     // 0x20d4: the emblem's box
    struct ui_rect info;     // 0x20e4: the leader's portrait (the flic) and the faction's integrity and mood
    struct ui_rect pair;     // 0x20f4: the two factions side by side (the bottom is cut back above the buttons)
    struct ui_rect buttons;  // 0x2104: set and never read
    struct ui_rect list;     // 0x2114: the headquarters panel (button 2 toggles it)
    struct ui_rect b0;       // 0x2124: button 0 (Datalinks)
    struct ui_rect b1;       // 0x2134: button 1 (the intelligence report)
    struct ui_rect b2;       // 0x2144: button 2 (the map)
};

// The layout from the interface's five panel rectangles (`panel`, twenty words from 0x7af5a0), the two rectangles at 0x7af2ac
// (`a`) and 0x7af2bc (`b`), and the width of the leader's flic frame (`flic_w`, at least 0x28). The halves are rounded toward
// zero, as the original's cdq/sub/sar does.
void diplopop_layout(struct diplopop_layout *l, const int32_t panel[20], const int32_t a[4], const int32_t b[4], int flic_w);

// The number in the name of the talking flic: the diplomatic friction (0x93fa74) times 3 over 20, toward zero, kept to 0..2.
int diplopop_friction_level(int friction);

// The interface's group call's code as the window reads it: less 0x3e8 when it is above.
int diplopop_code(int code);

// A rectangle halved as the original halves the pair panel: (right - left + 3) / 2 toward zero, plus left, less 3.
int diplopop_mid(int left, int right);

// Where the leader's flic is put: one past the info box's left, and a quarter of its height (toward zero) below its top, plus one.
void diplopop_leader_at(const struct ui_rect *info, int *x, int *y);
