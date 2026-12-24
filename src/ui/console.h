// The main screen's Console (see console.c): its pure parts, for the unit test.
#pragma once

#include <stdint.h>

// The next slot of the Console's ring of 32 cursor places (cursor_next, 0x5109b0): one on from `slot`, the compiler's signed
// remainder by 32 (so -1 gives 0, as the original's `and 0x8000001f` sequence does).
int console_ring_next(int slot);

// The slot before `slot` in the ring (prev_cursor, 0x510a60): one back, 31 after 0.
int console_ring_prev(int slot);

// The map's size as the Console's measures read it: width and height in squares, the game's half width (0x68faf0, the limit past
// which a column difference is taken the other way round) and whether the map is flat (bit 0 of 0x94988c).
struct console_map {
    int width, height, half, flat;
};

// The square the Console's cursor goes to for a step `dx, dy` from (x, y) (move_cursor, 0x5148b0): the column wrapped round the
// map unless it is flat. Answers 0 when the square is off the map (then nothing is written), else 1.
int console_step(int x, int y, int dx, int dy, const struct console_map *m, int *nx, int *ny);

// The distance between two squares as selecting (0x5105c0) measures it, from the column difference dx (taken the short way round
// a map that wraps) and the row difference dy: (|dx| + |dy|) / 2.
int console_distance(int dx, int dy, const struct console_map *m);

// The measure ready_search (0x510ce0) and zoom_to_upkeep_base (0x5165b0) rank squares by, from the same differences: the larger
// of the two less (((|dx| + |dy|) / 2 - the smaller + 1) / 2).
int console_base_rank(int dx, int dy, const struct console_map *m);

// The four network switches of a faction (set_ai, 0x514f50) packed as its dialog's check boxes: bit 0 for the first word set, bit
// 1 the second, bit 2 the third, bit 3 the fourth, nothing else.
uint32_t console_ai_bits(const int32_t words[4]);

// Whether destroy's popup (0x4d52a0) lists terrain improvement `item` (its terraform rule's bit `item_bit`) on a square whose map
// bits are `square_bits`: the bit set on the square, but never item 10 or 11, nor item 5 when the square has bit 8 or item 0 when it
// has bit 0x80000.
int console_destroy_lists(int item, uint32_t square_bits, uint32_t item_bit);

// Whether assemble's check boxes (`mask`, bits 0 to 10) leave a unit out of the group: 1 farther than 4 from the map
// cursor (`dist`, the game's measure with its low bit dropped), 2 on sentry or hold (orders 1 and 2), 4 automated with
// a goal (state 0x1000200 both) or exploring or on its own orders (0x4200), 8, 0x10, 0x20 a land, sea or air unit, 0x40
// a combat unit (plans 0, 1, 5, 6), 0x80 a defensive one (2, 4), 0x100 a former (9), 0x200 plan 0xb, 0x400 the
// non-combat plans 7, 8, 0xa and 0xc.
int console_assemble_excludes(int mask, int dist, int order, uint32_t state, int triad, int plan);

// How many squares a tectonic payload's use_ability (0x4d7f60) or terraform's raising of land (0x4d3470) reaches, from the
// square's climate byte: its altitude plus one, and above 3 the count from the game's table (0x66f8b8, indexed by that number,
// which stops at 6); else one.
int console_tectonic_count(uint8_t climate, const int32_t *table);

// The two bubble sorts kept beside go_to (0x4d5f70 and 0x4d5ff0), which nothing in the game calls (its list callback has its
// own copies inlined). The first orders `keys` from the largest down, carrying `items` along (n of each; pairs of equal keys stay);
// the second orders `ids` by the name each has (`name(id)`, compared without regard to case: the CRT's _stricmp), the first `count`
// of them, from A to Z. Both pass over the list until a pass swaps nothing.
void console_sort_by_key(int32_t *items, int32_t *keys, int n);
void console_sort_by_name(int32_t *ids, int count, const char *(*name)(int id));

// A design as upgrade (0x4d06c0) compares two: whether it is active (flag 1), built (flag 4) and obsolete for the faction, its
// group, chassis, plan, weapon and that weapon's offense (signed: negative for psi), its armor's defense, and whether it has the
// ability that sets designs apart for upgrades (0x8000).
struct console_design {
    int active, built, obsolete, group, chassis, plan, weapon, offense, defense, sets;
};

// Whether upgrade offers design `n` for a unit of design `o` (the two not the same design): active, built unless the faction is
// human, not obsolete, of the same group unless human, of the same chassis and the same 0x8000 ability; of the same plan, unless
// human and both plans are 3 or below; for an armed old design an offense no weaker, else the same weapon; and an armor no weaker,
// unless human, the new armor's defense is not 1, and the old design is unarmed or the new weapon strictly stronger.
int console_upgrade_fits(const struct console_design *o, const struct console_design *n, int human);

// What the AI pays to upgrade a unit in upgrade (0x4d06c0), or -1 when it does not: the cost less a discount (the difficulty times
// the cost, a tenth of that, over 8 less the top faction's ranking), the discount halved at 1000 credits and gone at 2000 when the
// faction has more than the second-ranked faction; refused when the price is not below the credits over 1 + (the design not
// defensive) + wealth - power + bases (its AI weights and base count).
int console_upgrade_ai_price(int cost, int difficulty, int top_ranking, int credits, int rival_credits, int defensive, int wealth,
                             int power, int bases);

// give_hints (0x511bb0), the tutorial's notes about the unit whose turn it is: its chain of conditions, over the game's tables
// (game_vehs, game_protos, the rules, the bases, the factions and the map through the game_* pointers) and what it reads and calls
// besides, which the game's entry gathers here (the unit test supplies its own). Labels and pictures are game addresses.
struct base;
struct console_hints_io {
    int32_t *veh, *player;   // the Console's selected unit (0x23bdc) and player (0x23bd4)
    int32_t *turn, *net_game, *note_shown, *tour, *base_find_dist, *current_faction, *gender, *plural;
    uint32_t *seen, *answered, *state;  // 0x9a64ac (the notes shown), 0x9a64bc (the notes answered), 0x9a64c0 (the game's state)
    struct base **current_base;
    char *buf;                      // the game's text buffer at 0x9b86a0
    const int32_t *view;            // the main map window's words from 0x1dda4 (left and top square, then 0x1ddcc..0x1ddd8 at 10..13)
    const int32_t *near_dx, *near_dy;  // the eight squares round one
    const int32_t *base_dx, *base_dy;  // the radius table: a base's 21 squares first, and from entry 49 the colony-site search's 240
    int (*win_visible)(uint32_t win);
    int (*tut_check)(int bit);
    int (*tut_check2)(int bit);
    void (*tut_map)(uint32_t label, int x, int y, int veh, uint32_t picture, int mode, int x2, int y2);
    void (*focus)(int x, int y, int faction);
    int (*whose_territory)(int faction, int x, int y);
    int (*world_site)(int x, int y);
    void (*site_set)(int x, int y, int site);
    int (*veh_at)(int x, int y);
    int (*can_arty)(int proto);
    int (*enemy_move)(int veh);
    int (*base_at)(int x, int y);
    int (*goody_at)(int x, int y);
    int (*bonus_at)(int x, int y);
    int (*base_find2)(int x, int y, int faction);
    int (*at_goal)(int faction, int goal, int x, int y);
    int (*can_terraform)(int faction, int x, int y, int base);
    int (*good_sensor)(int faction, int x, int y);
    void (*say_base)(char *buf, int base);
    void (*say_stats)(char *buf, int proto);
    void (*parse_says)(int slot, const char *text);
};
void console_hints(const struct console_hints_io *io);

// The direction of a key on the map as on_key_click (0x5178c0) reads it, from the key code with Ctrl's and Shift's bits taken off
// when Ctrl is down: 0 (north-east) for PageUp and the keypad's 9, then clockwise Right/6, PageDown/3, Down/2, End/1, Left/4,
// Home/7 and Up/8 (7, north); -1 for any other key.
int console_key_dir(int key);

// Shift and a scrolling key (an arrow, or the keypad's 8, 6, 2, 4): 0 up, 1 right, 2 down, 3 left; -1 for any other key.
int console_key_scroll(int key);

// The edge-scroll timer's step (0x50ea40) for one map window. The mouse at (px, py) in screen coordinates on a screen of
// screen_w x screen_h; the window's centre (cx, cy), the squares it shows across and down (cols, rows: its words 0x1ddcc and
// 0x1ddd0), its top tile row (top, 0x1dda8) and its other row count (rows_b, 0x1ddd8); the map's size and whether it is flat.
struct console_edge {
    int px, py, screen_w, screen_h, cx, cy, cols, rows, top, rows_b, width, height, flat;
};

// The new centre in (nx, ny): a third of the columns (rounded up from cols + 2) to the left at the screen's left edge (x 0) and
// to the right within 10 pixels of its right edge, the column wrapped round the map unless it is flat (both can apply); a third
// of the rows up at the top edge (y 0, when top > -2), no more than top + 2; and down within 10 pixels of the bottom edge while
// top + 2 * rows_b - 2 is below height + 2, no more than height + 4 - 2 * rows_b - top (a negative step or limit moves
// nothing). Then x is made to share y's parity the original's way: an odd x one less, and one more for an odd y. Answers
// whether the centre changed.
int console_edge_scroll(const struct console_edge *e, int *nx, int *ny);
