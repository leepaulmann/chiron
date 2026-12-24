// Unit test for the Console's pure parts (src/ui/console.c): no game files needed. The numbers are worked out by hand from the
// original's code (ready_search's measure, the cursor ring, set_ai's packing) for a map 80 squares wide, half width 40.
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "../src/engine/game.h"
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

// ---- give_hints' chain (console_hints) on a made-up world -------------------------------------------------------------
// A map 20 columns wide (half width 10) and 12 rows, all land at altitude 3, with the unit at (6, 4). Every game call is a
// stand-in that answers what the case sets and records what was asked; tut_map records each note.

enum { HW = 20, HH = 12 };
static struct map_tile h_tiles[HW / 2 * HH], *h_tiles_ptr = h_tiles;
static int32_t h_width = HW, h_height = HH, h_half = HW / 2;
static uint32_t h_flat;
static struct veh h_vehs[8];
static struct unit_proto h_protos[20];
static struct rules_chassis h_chassis[3];
static struct rules_weapon h_weapons[4];
static struct rules_armor h_armor[4];
static struct base h_bases[4];
static int32_t h_base_count;
static struct faction_data h_factions[8];
static struct faction_def h_defs[8];
static int32_t h_veh, h_player, h_turn, h_net, h_note_shown, h_tour, h_dist, h_current, h_gender, h_plural;
static uint32_t h_seen, h_answered, h_state;
static struct base *h_current_base;
static char h_buf[64];
static int32_t h_view[14];
static const int32_t h_near_dx[9] = {1, 2, 1, 0, -1, -2, -1, 0, 0}, h_near_dy[9] = {-1, 0, 1, 2, 1, 0, -1, -2, 0};
static int32_t h_rad_dx[289], h_rad_dy[289];

// What the stand-ins answer.
static int h_visible, h_due, h_due2, h_arty, h_enemy, h_goal29, h_goal79, h_goal9, h_sensor, h_terraform, h_find;
static int h_veh_on[HW][HH], h_base_on[HW][HH], h_goody[HW][HH], h_bonus[HW][HH], h_owner[HW][HH], h_site[HW][HH];
// What they saw.
struct h_note { uint32_t label; int x, y, veh; uint32_t picture; int mode, x2, y2; };
static struct h_note h_notes[4];
static int h_note_count, h_checks[16], h_check_count, h_focus_calls, h_site_sets;
static const char *h_says[4];
static int h_enemy_arg;

static int hs_win_visible(uint32_t w) { return w == 0x6a7628 ? h_visible : 0; }
static int hs_tut_check(int bit) { h_checks[h_check_count++ & 15] = bit; return (h_due & bit) != 0; }
static int hs_tut_check2(int bit) { h_checks[h_check_count++ & 15] = -bit; return (h_due2 & bit) != 0; }
static void hs_tut_map(uint32_t label, int x, int y, int veh, uint32_t picture, int mode, int x2, int y2) {
    h_notes[h_note_count++ & 3] = (struct h_note){label, x, y, veh, picture, mode, x2, y2};
}
static void hs_focus(int x, int y, int faction) { (void)x, (void)y, (void)faction, h_focus_calls++; }
static int hs_whose_territory(int faction, int x, int y) { (void)faction; return h_owner[x][y]; }
static int hs_world_site(int x, int y) { return h_site[x][y]; }
static void hs_site_set(int x, int y, int site) { (void)x, (void)y, (void)site, h_site_sets++; }
static int hs_veh_at(int x, int y) { return h_veh_on[x][y]; }
static int hs_can_arty(int proto) { (void)proto; return h_arty; }
static int hs_enemy_move(int veh) { h_enemy_arg = veh; return h_enemy; }
static int hs_base_at(int x, int y) { return h_base_on[x][y]; }
static int hs_goody_at(int x, int y) { return h_goody[x][y]; }
static int hs_bonus_at(int x, int y) { return h_bonus[x][y]; }
static int hs_base_find2(int x, int y, int faction) { (void)x, (void)y, (void)faction; return h_find; }
static int hs_at_goal(int faction, int goal, int x, int y) {
    (void)faction, (void)x, (void)y;
    return goal == 0x29 ? h_goal29 : goal == 0x79 ? h_goal79 : goal == 9 ? h_goal9 : 0;
}
static int hs_can_terraform(int faction, int x, int y, int base) { (void)faction, (void)x, (void)y, (void)base; return h_terraform; }
static int hs_good_sensor(int faction, int x, int y) { (void)faction, (void)x, (void)y; return h_sensor; }
static void hs_say_base(char *buf, int base) { strcpy(buf, base >= 0 ? game_bases[base].name : ""); }
static void hs_say_stats(char *buf, int proto) { (void)proto, strcpy(buf, "stats"); }
static void hs_parse_says(int slot, const char *text) { h_says[slot & 3] = text; }

static const struct console_hints_io h_io = {
    .veh = &h_veh, .player = &h_player, .turn = &h_turn, .net_game = &h_net, .note_shown = &h_note_shown, .tour = &h_tour,
    .base_find_dist = &h_dist, .current_faction = &h_current, .gender = &h_gender, .plural = &h_plural, .seen = &h_seen,
    .answered = &h_answered, .state = &h_state, .current_base = &h_current_base, .buf = h_buf, .view = h_view,
    .near_dx = h_near_dx, .near_dy = h_near_dy, .base_dx = h_rad_dx, .base_dy = h_rad_dy,
    .win_visible = hs_win_visible, .tut_check = hs_tut_check, .tut_check2 = hs_tut_check2, .tut_map = hs_tut_map,
    .focus = hs_focus, .whose_territory = hs_whose_territory, .world_site = hs_world_site, .site_set = hs_site_set,
    .veh_at = hs_veh_at, .can_arty = hs_can_arty, .enemy_move = hs_enemy_move, .base_at = hs_base_at, .goody_at = hs_goody_at,
    .bonus_at = hs_bonus_at, .base_find2 = hs_base_find2, .at_goal = hs_at_goal, .can_terraform = hs_can_terraform,
    .good_sensor = hs_good_sensor, .say_base = hs_say_base, .say_stats = hs_say_stats, .parse_says = hs_parse_says,
};

static struct map_tile *h_sq(int x, int y) { return &h_tiles[(x >> 1) + y * HW / 2]; }

// A fresh world: unit 0, the player's (faction 1) Scout-like design 2 (land chassis 0 of speed 1, weapon 1 of offense 1, armor
// 1), on land; nothing round it; every note due; the map window showing the whole map with room.
static void h_reset(void) {
    game_map = &h_tiles_ptr, game_map_width = &h_width, game_map_height = &h_height, game_map_half_width = &h_half;
    game_map_flat = &h_flat, game_vehs = h_vehs, game_protos = h_protos, game_chassis = h_chassis, game_weapons = h_weapons;
    game_armor = h_armor, game_bases = h_bases, game_base_count = &h_base_count, game_factions = h_factions;
    game_faction_defs = h_defs;
    memset(h_tiles, 0, sizeof h_tiles);
    for (int i = 0; i < HW / 2 * HH; i++) h_tiles[i].climate = 0x60, h_tiles[i].owner_site = 0xf;
    h_flat = 0;
    memset(h_vehs, 0, sizeof h_vehs), memset(h_protos, 0, sizeof h_protos), memset(h_chassis, 0, sizeof h_chassis);
    memset(h_weapons, 0, sizeof h_weapons), memset(h_armor, 0, sizeof h_armor), memset(h_bases, 0, sizeof h_bases);
    memset(h_factions, 0, sizeof h_factions), memset(h_defs, 0, sizeof h_defs);
    h_vehs[0] = (struct veh){.x = 6, .y = 4, .proto = 2, .faction = 1, .home_base = -1};
    strcpy(h_protos[2].name, "Scout"), h_protos[2].weapon = 1, h_protos[2].armor = 1, h_protos[2].plan = 3;
    h_chassis[0].speed = 1, h_chassis[1].triad = TRIAD_SEA, h_chassis[2].triad = TRIAD_AIR, h_chassis[2].speed = 10;
    h_weapons[1].offense = 1, h_weapons[2].offense = 4, h_armor[1].defense = 1, h_armor[2].defense = 2;
    h_base_count = 0;
    h_veh = 0, h_player = 1, h_turn = 5, h_net = h_note_shown = h_tour = 0, h_dist = 9, h_current = 1, h_gender = h_plural = 7;
    h_seen = h_answered = h_state = 0, h_current_base = NULL, h_buf[0] = 0;
    memset(h_view, 0, sizeof h_view);
    h_view[0] = -3, h_view[1] = -3, h_view[10] = 14, h_view[12] = 14, h_view[11] = 10, h_view[13] = 10;  // columns -1 to 22, rows -1 to 14
    for (int i = 0; i < 289; i++) h_rad_dx[i] = 0, h_rad_dy[i] = -100;  // off the map unless a case sets it
    for (int i = 0; i < 9; i++) h_rad_dx[i] = i ? h_near_dx[i - 1] : 0, h_rad_dy[i] = i ? h_near_dy[i - 1] : 0;
    h_visible = 0, h_due = h_due2 = -1, h_arty = h_enemy = h_goal29 = h_goal79 = h_goal9 = h_sensor = h_terraform = 0, h_find = -1;
    for (int x = 0; x < HW; x++)
        for (int y = 0; y < HH; y++)
            h_veh_on[x][y] = h_base_on[x][y] = h_owner[x][y] = -1, h_goody[x][y] = h_bonus[x][y] = h_site[x][y] = 0;
    h_veh_on[6][4] = 0;
    memset(h_notes, 0, sizeof h_notes), memset(h_says, 0, sizeof h_says);
    h_note_count = h_check_count = h_focus_calls = h_site_sets = 0, h_enemy_arg = 0;
}

#define NOTE(i, lbl, nx, ny, u, pic, md) \
    do { \
        EXPECT(h_notes[i].label, lbl); EXPECT(h_notes[i].x, nx); EXPECT(h_notes[i].y, ny); EXPECT(h_notes[i].veh, u); \
        EXPECT(h_notes[i].picture, pic); EXPECT(h_notes[i].mode, md); \
    } while (0)

static void test_hints(void) {
    // Nothing for a unit with state 0x200 or 0x4000, in a network game, or with the base screen up; nothing at all when no
    // note is due and nothing is near (the chain's last test is the territory one).
    h_reset(), h_vehs[0].state = 0x200, console_hints(&h_io);
    EXPECT(h_check_count + h_note_count, 0);
    h_reset(), h_net = 1, console_hints(&h_io);
    EXPECT(h_check_count + h_note_count, 0);
    h_reset(), h_visible = 1, console_hints(&h_io);
    EXPECT(h_check_count + h_note_count, 0);
    h_reset(), h_due = h_due2 = 0, console_hints(&h_io);
    EXPECT(h_note_count, 0);
    EXPECT(h_check_count, 1);  // tut_check2(0x20000), the ships' note, asked whatever the unit
    EXPECT(h_checks[0], -0x20000);

    // Just built (0x2000), a combat design with a home base, before turn 25: its base's and design's names.
    h_reset(), h_vehs[0].state = 0x2000, h_vehs[0].home_base = 0, strcpy(h_bases[0].name, "Home"), console_hints(&h_io);
    EXPECT(h_note_count, 1);
    NOTE(0, 0x68a610, 6, 4, 0, 0, 0);
    EXPECT(strcmp(h_says[0], "Home"), 0);
    EXPECT(h_says[1] == h_protos[2].name, 1);
    // At turn 30 the first note's tut_check still marks it; the second wants turn 40.
    h_reset(), h_vehs[0].state = 0x2000, h_vehs[0].home_base = 0, h_turn = 30, h_due2 = 0, console_hints(&h_io);
    EXPECT(h_note_count, 0);
    EXPECT(h_checks[0], 8);
    EXPECT(h_checks[1], 0x10);
    h_reset(), h_vehs[0].state = 0x2000, h_turn = 40, console_hints(&h_io);
    NOTE(0, 0x68a618, 6, 4, 0, 0, 0);
    EXPECT(h_checks[0], 0x10);  // no home base: tut_check(8) not asked
    // A former, the player's only one of its design: the tour 2, mode 0x100, the state's bit 0x400. Not at sea.
    h_reset(), h_vehs[0].state = 0x2000, h_protos[2].plan = 9, h_factions[1].units_active[2] = 1, console_hints(&h_io);
    NOTE(0, 0x68a624, 6, 4, 0, 0, 0x100);
    EXPECT(h_tour, 2);
    EXPECT(h_state, 0x400);
    h_reset(), h_vehs[0].state = 0x2000, h_protos[2].plan = 9, h_factions[1].units_active[2] = 2, console_hints(&h_io);
    EXPECT(h_tour, 0);
    EXPECT(h_note_count, 0);

    // A colony pod just built: the best site among the radius table's entries from 49 on that show in the window, on the
    // pod's continent, the player's, seen (or the map revealed), not fungus on land, not rocky; the last of equal ones wins.
    h_reset(), h_vehs[0].state = 0x2000, h_protos[2].plan = 8;
    int px[6] = {8, 10, 4, 12, 2, 6}, py[6] = {4, 4, 4, 6, 6, 8};
    for (int i = 0; i < 6; i++) {
        h_rad_dx[49 + i] = px[i] - 6, h_rad_dy[49 + i] = py[i] - 4;
        h_owner[px[i]][py[i]] = 1, h_sq(px[i], py[i])->visibility = 2, h_site[px[i]][py[i]] = 5;
    }
    h_rad_dx[48] = 2, h_rad_dy[48] = 6, h_owner[8][10] = 1, h_sq(8, 10)->visibility = 2, h_site[8][10] = 15;  // entry 48: not searched
    h_sq(8, 4)->owner_site = 0x7f;                                     // a kept site of 7
    h_sq(10, 4)->region = 3;                                           // another continent
    h_sq(4, 4)->bits = MAP_FUNGUS, h_site[4][4] = 9;                   // fungus on land
    h_sq(12, 6)->rocky_lock = 0x80, h_site[12][6] = 9;                  // rocky
    h_sq(2, 6)->visibility = 0, h_site[2][6] = 9;                      // not seen
    h_site[6][8] = 7;                                                  // as good as (8, 4), later: wins
    strcpy(h_bases[0].name, "Home");
    console_hints(&h_io);
    EXPECT(h_focus_calls, 1);
    EXPECT(h_note_count, 1);
    NOTE(0, 0x68a634, 6, 4, 0, 0, 0x1000000);
    EXPECT(h_notes[0].x2, 6);
    EXPECT(h_notes[0].y2, 8);
    EXPECT(h_site_sets, 1);  // only (6, 8) had no site kept
    h_factions[1].flags = 0x200, h_note_count = 0, console_hints(&h_io);  // the map revealed: (2, 6), worth 9, counts
    EXPECT(h_notes[0].x2, 2);
    EXPECT(h_notes[0].y2, 6);
    h_view[1] = 5, h_note_count = 0, console_hints(&h_io);  // the window's top at row 5: rows from 7 on show, (6, 8) only
    EXPECT(h_notes[0].x2, 6);
    EXPECT(h_notes[0].y2, 8);
    h_sq(6, 8)->climate = 0xa0, h_note_count = 0, console_hints(&h_io);  // raised to altitude 5: 8 - 5 + 3 < 7
    EXPECT(h_notes[0].x2, -1);
    EXPECT(h_notes[0].y2, -1);
    h_defs[1].rule_flags = 0x100, h_note_count = 0, console_hints(&h_io);  // aquatic: no note
    EXPECT(h_note_count, 0);
    h_defs[1].rule_flags = 0, h_answered = 0x1000000, h_focus_calls = 0, console_hints(&h_io);  // answered: on down the chain
    EXPECT(h_focus_calls, 0);

    // Down the chain, units of any age. A note is up: nothing more.
    h_reset(), h_vehs[0].damage = 1, h_note_shown = 1, console_hints(&h_io);
    EXPECT(h_note_count, 0);
    h_reset(), h_vehs[0].damage = 1, console_hints(&h_io);
    NOTE(0, 0x68a640, 6, 4, 0, 0, 0);
    // Mind worms (design 8 of the natives) next to a land unit on land: the note points at them.
    h_reset(), h_vehs[3] = (struct veh){.x = 5, .y = 5, .proto = 8}, h_veh_on[5][5] = 3, console_hints(&h_io);
    NOTE(0, 0x68a648, 5, 5, 3, 0, 0);
    h_reset(), h_vehs[3] = (struct veh){.x = 5, .y = 5, .proto = 8, .faction = 2}, h_veh_on[5][5] = 3, h_due = 0x8000000;
    console_hints(&h_io);
    EXPECT(h_note_count, 0);
    // A fast armed land design (speed 2); a slow one stronger than 1 that is no artillery; artillery.
    h_reset(), h_chassis[0].speed = 2, console_hints(&h_io);
    NOTE(0, 0x68a654, 6, 4, 0, 0, 0);
    EXPECT(strcmp(h_says[1], "stats"), 0);
    EXPECT(h_says[0] == h_protos[2].name, 1);
    h_reset(), h_protos[2].weapon = 2, console_hints(&h_io);
    NOTE(0, 0x68a660, 6, 4, 0, 0, 0);
    h_reset(), h_arty = 1, console_hints(&h_io);
    NOTE(0, 0x68a668, 6, 4, 0, 0, 0);

    // In a base of the player's with three citizens, when the AI would move the unit (enemy_move of -1 - the unit).
    h_reset(), h_base_on[6][4] = 1, h_bases[1] = (struct base){.x = 6, .y = 4, .faction = 1, .pop_size = 3};
    h_sq(6, 4)->bits = MAP_BASE, h_sq(6, 4)->owner_site = 0xf1, h_enemy = 1, console_hints(&h_io);
    NOTE(0, 0x68a690, 6, 4, 0, 0, 0x800000);
    EXPECT(h_enemy_arg, -1);
    EXPECT(h_says[0] == h_bases[1].name, 1);
    EXPECT(strcmp(h_says[2], "stats"), 0);
    h_note_count = 0, h_protos[2].plan = 2, h_protos[2].armor = 2, console_hints(&h_io);  // defensive, armor over offense 1
    NOTE(0, 0x68a684, 6, 4, 0, 0, 0x800000);
    h_note_count = 0, h_bases[1].pop_size = 2, h_factions[1].total_combat_units = 3, h_factions[1].units_active[2] = 1;
    h_enemy_arg = 0, console_hints(&h_io);  // a small base: enemy_move not asked; in a base, the chain ends
    EXPECT(h_enemy_arg, 0);
    EXPECT(h_note_count, 0);
    h_factions[1].units_active[2] = 2, console_hints(&h_io);
    EXPECT(h_enemy_arg, -1);
    h_note_count = 0, h_enemy = 0, h_answered = 0, console_hints(&h_io);
    EXPECT(h_note_count, 0);

    // From turn 20, for an armed unit: a base of the player's left empty with more than one citizen, shown in the window, once
    // or every 20 turns. The chain goes on: fungus under the unit adds its note.
    h_reset(), h_turn = 40, h_base_count = 3, h_due2 = 0;
    h_bases[0] = (struct base){.x = 10, .y = 6, .faction = 2, .pop_size = 3};   // not the player's
    h_bases[1] = (struct base){.x = 12, .y = 6, .faction = 1, .pop_size = 1};   // one citizen
    h_bases[2] = (struct base){.x = 14, .y = 8, .faction = 1, .pop_size = 2};
    strcpy(h_bases[2].name, "Empty");
    h_sq(6, 4)->bits = MAP_FUNGUS;
    console_hints(&h_io);
    EXPECT(h_note_count, 2);
    NOTE(0, 0x68a69c, 14, 8, -1, 0, 0x4000000);
    NOTE(1, 0x68a700, 6, 4, -1, 0, 0);
    EXPECT(h_says[0] == h_bases[2].name, 1);
    h_note_count = 0, h_turn = 41, console_hints(&h_io);  // not a 20th turn, tut_check2(0x100) not due
    EXPECT(h_notes[0].label, 0x68a700);
    h_note_count = 0, h_due2 = 0x100, console_hints(&h_io);
    EXPECT(h_notes[0].label, 0x68a69c);
    h_note_count = 0, h_veh_on[14][8] = 5, console_hints(&h_io);  // a unit in it
    EXPECT(h_notes[0].label, 0x68a700);
    // The window's columns from 13, ten of them: column 14 is under 15, taken round the map to 34, past 21, back to 14: not shown.
    h_veh_on[14][8] = -1, h_view[0] = 13, h_view[10] = h_view[12] = 5, h_note_count = 0, console_hints(&h_io);
    EXPECT(h_notes[0].label, 0x68a700);
    h_view[0] = 12, h_note_count = 0, console_hints(&h_io);
    EXPECT(h_notes[0].label, 0x68a69c);
    h_view[0] = 13, h_view[10] = h_view[12] = 14, h_note_count = 0, console_hints(&h_io);  // 34 is under 13 + 28 - 2: shown
    EXPECT(h_notes[0].label, 0x68a69c);

    // A supply crawler (plan 12); the first ships (designs 16 to 18), here at sea.
    h_reset(), h_protos[2].plan = 12, console_hints(&h_io);
    NOTE(0, 0x68a6a8, 6, 4, 0, 0, 0);
    h_reset(), h_vehs[0].proto = 17, h_protos[17].chassis = 1, h_sq(6, 4)->climate = 0x20, console_hints(&h_io);
    NOTE(0, 0x68a6b4, 6, 4, 0, 0, 0);
    // Isles of the Deep (15) and Sealurks (14) next to it.
    h_reset(), h_vehs[3] = (struct veh){.x = 8, .y = 4, .proto = 15}, h_veh_on[8][4] = 3, console_hints(&h_io);
    NOTE(0, 0x68a6bc, 8, 4, 3, 0, 0);
    h_reset(), h_vehs[3] = (struct veh){.x = 8, .y = 4, .proto = 14}, h_veh_on[8][4] = 3, console_hints(&h_io);
    NOTE(0, 0x68a6cc, 8, 4, 3, 0, 0);
    // A resource next to it: its kind's note and picture (0x75b230 + 88 * (air + 2 * kind - 2)); none on an improved square.
    h_reset(), h_bonus[7][5] = 2, console_hints(&h_io);
    NOTE(0, 0x68a6e4, 7, 5, -1, 0x75b230 + 88 * 2, 0);
    h_reset(), h_bonus[7][5] = 3, h_sq(7, 5)->bits = MAP_MINE, h_bonus[6][6] = 1, console_hints(&h_io);
    NOTE(0, 0x68a6d4, 6, 6, -1, 0x75b230, 0);
    h_reset(), h_bonus[7][5] = 3, h_vehs[0].proto = 3, h_protos[3].chassis = 2, console_hints(&h_io);  // an air unit
    NOTE(0, 0x68a6f4, 7, 5, -1, 0x75b230 + 88 * 5, 0);
    // Fungus in shallow water (altitude 2) under a unit at sea.
    h_reset(), h_vehs[0].proto = 17, h_protos[17].chassis = 1, h_sq(6, 4)->climate = 0x40, h_sq(6, 4)->bits = MAP_FUNGUS;
    h_due2 = 0, console_hints(&h_io);
    NOTE(0, 0x68a710, 6, 4, -1, 0, 0);
    // The state's bit 0x400: nothing past the fungus.
    h_reset(), h_state = 0x400, h_protos[2].plan = 8, h_site[6][4] = 9, console_hints(&h_io);
    EXPECT(h_note_count, 0);

    // A colony pod on a good site (4 or more, or as good as the continent's best known): none of its 21 squares better, but
    // for squares of other factions.
    h_reset(), h_protos[2].plan = 8, h_site[6][4] = 4, console_hints(&h_io);
    NOTE(0, 0x68a71c, 6, 4, 0, 0, 0x10000);
    h_reset(), h_protos[2].plan = 8, h_site[6][4] = 4, h_sq(8, 4)->owner_site = 0x5f, console_hints(&h_io);
    EXPECT(h_note_count, 0);
    h_reset(), h_protos[2].plan = 8, h_site[6][4] = 4, h_sq(8, 4)->owner_site = 0x5f, h_owner[8][4] = 2, console_hints(&h_io);
    EXPECT(h_notes[0].label, 0x68a71c);
    h_reset(), h_protos[2].plan = 8, h_site[6][4] = 3, h_factions[1].region_best_site[0] = 4, console_hints(&h_io);
    EXPECT(h_note_count, 0);
    h_factions[1].region_best_site[0] = 3, console_hints(&h_io);
    EXPECT(h_notes[0].label, 0x68a71c);
    h_reset(), h_protos[2].plan = 8, h_site[6][4] = 9, h_sq(6, 4)->bits = MAP_BASE_RADIUS, h_factions[1].region_best_site[0] = 1;
    console_hints(&h_io);  // in a base's radius: worth 0
    EXPECT(h_note_count, 0);

    // Formers within two squares of a base of the player's.
    h_reset(), h_protos[2].plan = 9, h_find = 1, h_dist = 2, h_goal29 = 1, h_bases[1].faction = 1, h_current_base = &h_bases[1];
    console_hints(&h_io);  // the goal 0x29 without a solar collector: no note, but the bit
    EXPECT(h_note_count, 0);
    EXPECT(h_state, 0x400);
    EXPECT(h_says[0] == h_bases[1].name, 1);
    h_state = 0, h_sq(6, 4)->bits = MAP_SOLAR, console_hints(&h_io);
    NOTE(0, 0x68a728, 6, 4, -1, 0, 0x200000);
    EXPECT(h_state, 0x400);
    h_reset(), h_protos[2].plan = 9, h_find = 1, h_dist = 2, h_terraform = 4, console_hints(&h_io);
    NOTE(0, 0x68a734, 6, 4, -1, 0x79204c, 0x100000);
    EXPECT(h_says[0] == h_bases[1].name, 1);
    EXPECT(h_state, 0x400);
    h_reset(), h_protos[2].plan = 9, h_find = 1, h_dist = 2, h_terraform = 4, h_sq(6, 4)->bits = MAP_FARM, h_sensor = 1;
    console_hints(&h_io);  // a farm already: on to the sensor
    NOTE(0, 0x68a764, 6, 4, -1, 0, 0x2000000);
    h_reset(), h_protos[2].plan = 9, h_find = 1, h_dist = 2, h_terraform = 6, console_hints(&h_io);
    NOTE(0, 0x68a740, 6, 4, -1, 0x776a50, 0x40000);
    h_reset(), h_protos[2].plan = 9, h_find = 1, h_dist = 2, h_terraform = 7, console_hints(&h_io);
    NOTE(0, 0x68a74c, 6, 4, -1, 0x7991f8, 0x20000);
    h_reset(), h_protos[2].plan = 9, h_find = 1, h_dist = 2, h_terraform = 8, console_hints(&h_io);
    NOTE(0, 0x68a758, 6, 4, -1, 0, 0x400000);
    h_reset(), h_protos[2].plan = 9, h_find = 1, h_dist = 2, h_terraform = 8, h_answered = 0x400000, h_goal9 = 1;
    console_hints(&h_io);  // answered: the road for the goal 9
    NOTE(0, 0x68a770, 6, 4, -1, 0, 0x80000);
    h_reset(), h_protos[2].plan = 9, h_find = 1, h_dist = 2, h_sq(6, 4)->bits = MAP_MINE | MAP_ROAD, console_hints(&h_io);
    EXPECT(h_note_count, 0);
    EXPECT(h_state, 0);
    h_reset(), h_protos[2].plan = 9, h_find = 1, h_dist = 3, h_terraform = 4, console_hints(&h_io);  // too far
    EXPECT(h_note_count, 0);
    h_reset(), h_protos[2].plan = 9, h_find = -1, h_goody[7][5] = 1, console_hints(&h_io);  // no base at all: the chain ends
    EXPECT(h_note_count, 0);

    // A pod next to it: on land for a land unit, its picture by the square (7 x + 5 y) % 3.
    h_reset(), h_goody[7][5] = 1, console_hints(&h_io);
    NOTE(0, 0x68a77c, 7, 5, -1, 0x77aff8 + 44 * 2 * ((7 * 7 + 5 * 5) % 3), 0);
    h_reset(), h_goody[7][5] = 1, h_seen = 0x2000, console_hints(&h_io);
    EXPECT(h_note_count, 0);
    h_reset(), h_goody[7][5] = 1, h_due = 0, console_hints(&h_io);  // not due: the chain ends there
    EXPECT(h_check_count, 2);
    h_reset(), h_goody[7][5] = 1, h_vehs[0].proto = 3, h_protos[3].chassis = 2, console_hints(&h_io);  // air: only at sea
    EXPECT(h_note_count, 0);
    // Another faction's base next to it, its leader and name; then a unit of another faction (not the natives).
    h_reset(), h_base_on[8][4] = 2, h_bases[2].faction = 3, h_defs[3].leader_female = 1, h_defs[3].noun_gender = 2;
    h_defs[3].noun_plural = 1, console_hints(&h_io);
    NOTE(0, 0x68a788, 8, 4, -1, 0, 0);
    EXPECT(h_says[0] == h_bases[2].name, 1);
    EXPECT(h_says[1] == h_defs[3].leader_title, 1);
    EXPECT(h_says[2] == h_defs[3].leader_name, 1);
    EXPECT(h_says[3] == h_defs[3].noun, 1);
    EXPECT(h_gender, 2);
    EXPECT(h_plural, 1);
    h_reset(), h_vehs[4] = (struct veh){.x = 4, .y = 4, .faction = 3}, h_veh_on[4][4] = 4, console_hints(&h_io);
    NOTE(0, 0x68a794, 4, 4, 4, 0, 0);
    h_reset(), h_vehs[4] = (struct veh){.x = 4, .y = 4, .faction = 3}, h_veh_on[4][4] = 4, h_sq(4, 4)->bits = MAP_BASE;
    h_sq(4, 4)->owner_site = 0x3, console_hints(&h_io);  // in a base: not counted
    EXPECT(h_note_count, 0);
    // Another faction's territory next to it, the unit's own square not in it.
    h_reset(), h_owner[6][6] = 4, console_hints(&h_io);
    NOTE(0, 0x68a7a0, 6, 6, -1, 0, 0);
    h_reset(), h_owner[6][6] = 4, h_owner[6][4] = 4, console_hints(&h_io);
    EXPECT(h_note_count, 0);
    // The map wraps: a unit at column 0 sees column 19 (on a flat map it does not).
    h_reset(), h_vehs[0].x = 0, h_vehs[0].y = 4, h_veh_on[0][4] = 0, h_owner[18][4] = 4, console_hints(&h_io);
    NOTE(0, 0x68a7a0, 18, 4, -1, 0, 0);
    h_reset(), h_flat = 1, h_vehs[0].x = 0, h_vehs[0].y = 4, h_veh_on[0][4] = 0, h_owner[18][4] = 4, console_hints(&h_io);
    EXPECT(h_note_count, 0);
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
    test_hints();

    // on_key_click's directions (from its two jump tables): PageUp/keypad 9 is 0 (north-east), then clockwise; the keypad's
    // 5 (0x65) and the letters are none.
    static const int dir_keys[8][2] = {{0x21, 0x69}, {0x27, 0x66}, {0x22, 0x63}, {0x28, 0x62},
                                       {0x23, 0x61}, {0x25, 0x64}, {0x24, 0x67}, {0x26, 0x68}};
    for (int d = 0; d < 8; d++) {
        EXPECT(console_key_dir(dir_keys[d][0]), d);
        EXPECT(console_key_dir(dir_keys[d][1]), d);
    }
    EXPECT(console_key_dir(0x65), -1);
    EXPECT(console_key_dir(0x60), -1);
    EXPECT(console_key_dir(0x29), -1);
    EXPECT(console_key_dir(0x20), -1);
    EXPECT(console_key_dir(0x10026), -1);  // Shift keeps its bit: that is the scroll
    // Shift's scrolling: Up/8 up, Right/6 right, Down/2 down, Left/4 left; without Shift, none.
    EXPECT(console_key_scroll(0x10026), 0);
    EXPECT(console_key_scroll(0x10068), 0);
    EXPECT(console_key_scroll(0x10027), 1);
    EXPECT(console_key_scroll(0x10066), 1);
    EXPECT(console_key_scroll(0x10028), 2);
    EXPECT(console_key_scroll(0x10062), 2);
    EXPECT(console_key_scroll(0x10025), 3);
    EXPECT(console_key_scroll(0x10064), 3);
    EXPECT(console_key_scroll(0x10065), -1);
    EXPECT(console_key_scroll(0x10021), -1);
    EXPECT(console_key_scroll(0x26), -1);
    // The edge-scroll timer's step on a map 80 x 50 for a window 12 columns by 10 rows (a step of (12 + 2) / 3 = 4 either way),
    // top row 5 and 8 of the other rows, on a screen 1024 x 768.
    struct console_edge e = {0, 300, 1024, 768, 10, 20, 12, 10, 5, 8, 80, 50, 0};
    EXPECT(console_edge_scroll(&e, &x, &y), 1);  // the left edge: 4 columns left
    EXPECT(x, 6);
    EXPECT(y, 20);
    e.cx = 2;
    console_edge_scroll(&e, &x, &y);             // round the map
    EXPECT(x, 78);
    e.flat = 1;
    console_edge_scroll(&e, &x, &y);             // a flat map: off its side (the timer leaves it)
    EXPECT(x, -2);
    e.flat = 0, e.px = 1020, e.cx = 77, e.cy = 21;
    console_edge_scroll(&e, &x, &y);             // within 10 of the right edge: 81 is 1, then given y's odd parity
    EXPECT(x, 1);
    EXPECT(y, 21);
    e.px = 1034;
    EXPECT(console_edge_scroll(&e, &x, &y), 0);  // 10 past the right edge: nothing
    e.px = 500, e.py = 0, e.cx = 10, e.cy = 20;
    console_edge_scroll(&e, &x, &y);             // the top edge: 4 rows up, no more than top + 2 = 7
    EXPECT(x, 10);
    EXPECT(y, 16);
    e.top = 1;
    console_edge_scroll(&e, &x, &y);             // top + 2 = 3 rows up: y odd, so x one more
    EXPECT(x, 11);
    EXPECT(y, 17);
    e.top = -2;
    EXPECT(console_edge_scroll(&e, &x, &y), 0);  // the top row at -2: nothing
    e.top = 5, e.py = 760;
    console_edge_scroll(&e, &x, &y);             // the bottom edge: 5 + 16 - 2 < 52; limit 2 * (2 - 8) - 5 + 50 = 33
    EXPECT(y, 24);
    e.top = 36;
    console_edge_scroll(&e, &x, &y);             // limit -12 - 36 + 50 = 2
    EXPECT(y, 22);
    e.top = 38;
    EXPECT(console_edge_scroll(&e, &x, &y), 0);  // 38 + 14 = 52: not below 52
    e.py = 300, e.cx = 11;
    EXPECT(console_edge_scroll(&e, &x, &y), 1);  // no edge, but an odd x beside an even y is made even
    EXPECT(x, 10);

    if (failures) return 1;
    printf("ui_console: all passed\n");
    return 0;
}
