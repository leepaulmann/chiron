// The trade window (DiploWin): the pure parts (the window's place and its rectangles, the rule by which an offer joins a side's
// list, and the labels of a side's state), kept apart so a test can check them without the game. See diplowin.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// UnionRect's rule: the smallest rectangle holding both, where an empty one (right <= left or bottom <= top) is left out, and
// two empty ones give the empty rectangle (all zero).
void diplowin_union(int32_t out[4], const int32_t a[4], const int32_t b[4]);

// Where open() puts the window and the rectangles it keeps (all in the window, but `panel_*` and `chat`/`edit`, which are in the
// interface): `screen_w`/`screen_h` the screen, `top` the interface's top (the part of the screen above it, 0x7af59c), and the
// interface's three panels it draws in (0x7af5a0, 0x7af5b0 and 0x7af5e0).
struct diplowin_layout {
    int x, y, h;                     // the window: 0x340 wide, h = 0x254 - top, centred, at the bottom of the room above the interface
    int32_t main[4];                 // 0xedc: the back frame
    int32_t panel_title[2][4];       // 0xeec, 0xf0c: the two interface panels' title bars
    int32_t panel[2][4];             // 0xefc, 0xf1c: and their areas
    int32_t edit[4];                 // 0xf2c: the line the player types in (interface)
    int32_t chat[4];                 // 0xf3c: the chat's text box (interface)
    int32_t title[4];                // 0xf4c: the title bar (the factions' standing)
    int32_t table[2][4];             // 0xf5c, 0xf6c: the two sides' offers, under the portraits
    int32_t name[2][4];              // 0xf7c, 0xf8c: the two leaders' names
    int32_t group_title[2][4];       // 0xf9c, 0xfbc: the titles over the two groups of buttons
    int32_t group[2][4];             // 0xfac, 0xfcc: and the groups' areas
    int32_t button[13][4];           // 0xfdc: the buttons by id (0 and 1 unused)
};
void diplowin_layout(struct diplowin_layout *l, int screen_w, int screen_h, int top, const int32_t panel_a[4], const int32_t panel_b[4],
                     const int32_t panel_c[4]);

// An offer's kinds: a tech (value: the tech; 89 and up a faction's maps, 9999 every map), energy (value: credits), the three
// treaties (no value), and a faction to make war on (value: the faction).
enum { DIPLO_TECH = 0, DIPLO_ENERGY = 1, DIPLO_PACT = 2, DIPLO_TREATY = 3, DIPLO_TRUCE = 4, DIPLO_VENDETTA = 5 };

// Where add_offer puts an offer of (type, value) in a side's list of `count` (types and values): the index of the offer it
// replaces (a treaty takes the place of any treaty, energy that of energy), `count` to add it at the end, or -1 when nothing is
// to change (the same tech or faction is there already, or the list is full), or -2 when energy of no more than 0 takes the
// place of energy (the old offer is removed instead; *at says which).
int diplowin_offer_slot(int count, const int32_t type[8], const int32_t value[8], int new_type, int new_value, int *at);

// The label (index into the labels file) of a side's state under its portrait (0 to 6), -1 for none; and whether it is drawn in
// faction 0's colour (1), in red (2), or in the side's own (0).
int diplowin_state_label(int state, int *look);

// The label that names an offer of a treaty (2, 3, 4), or -1.
int diplowin_treaty_label(int type);
