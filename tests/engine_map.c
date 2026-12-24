// Unit test for the reimplemented map queries, on a small made-up map: no
// game files needed.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/engine/game.h"
#include "../src/engine/map.h"

enum { W = 8, H = 6 };

static struct map_tile tiles[W / 2 * H], *tiles_ptr = tiles;
static uint8_t abstract[4], *abstract_ptr = abstract;
static int32_t width = W, height = H, half_width = W / 2, seed, sea_level, abstract_width = 4, abstract_height = 2;
static uint32_t flat;
static int32_t elev_detail[11], alt_natural_table[11], goody_mult[2] = {5, 3};
static int32_t landmark_count;
static struct landmark landmarks[LANDMARK_COUNT];
static struct base bases[4];
static int32_t base_count;
static struct continent continents[REGION_COUNT];
static struct faction_data factions[FACTION_COUNT];
static uint32_t rules;
static int32_t turn;
static struct veh vehs[4];
static int32_t veh_count;
static struct unit_proto protos[3];  // a land, a sea and an air unit
static struct rules_chassis chassis[3];
static uint32_t state, draw_state;
static int32_t net, find_dist;
static uint8_t humans;
// The 8 neighbours clockwise from north-east, then the square itself; the
// radius table starts with the square and then the same 8, and the rest
// lies far off the map.
static int32_t near_x[9] = {1, 2, 1, 0, -1, -2, -1, 0, 0}, near_y[9] = {-1, 0, 1, 2, 1, 0, -1, -2, 0};
static int32_t radius_x[RADIUS_SQUARES], radius_y[RADIUS_SQUARES];
static int32_t radius_count[9] = {1, 9, 25, 49, 81, 121, 169, 225, 289};
static int failures;

#define EXPECT(expr, want)                                                       \
    do {                                                                         \
        int got_ = (expr);                                                       \
        if (got_ != (want)) {                                                    \
            printf("FAIL %s = %d, expected %d\n", #expr, got_, (int)(want));    \
            failures++;                                                          \
        }                                                                        \
    } while (0)

static struct map_tile *at(int x, int y) { return &tiles[x / 2 + y * (W / 2)]; }

// Stand-ins for the game functions the map code calls.
static int fake_veh_at(int x, int y) {
    for (int i = 0; i < veh_count; i++)
        if (vehs[i].x == x && vehs[i].y == y) return i;
    return -1;
}
// The nearest base; ties go to the last, as in the game.
static int world_site_stub(int x, int y, int unk) { return 7; }
static int sites_added, site_faction, site_x, site_y;
static void add_site_stub(int faction, int type, int priority, int x, int y) {
    if (!sites_added++) site_faction = faction, site_x = x, site_y = y;  // the first
}
static int at_site_stub(int faction, int type, int x, int y) { return 0; }

static void put(int x, int y, int alt, int region) {
    struct map_tile *t = at(x, y);
    t->climate = (uint8_t)(alt << 5 | (t->climate & 0x1f));
    t->region = (uint8_t)region;
}

static int rand_calls;
static int rand_stub(void) { rand_calls++; return 17; }
static int clear_alts;
static void __attribute__((thiscall)) clear_alt_stub(void *win, int x, int y, int unk) { clear_alts++; }
int main(void) {
    game_map = &tiles_ptr;
    game_map_width = &width, game_map_height = &height, game_map_half_width = &half_width;
    game_map_flat = &flat, game_map_seed = &seed, game_sea_level = &sea_level;
    game_elev_detail = elev_detail, game_alt_natural = alt_natural_table, game_goody_mult = goody_mult;
    game_abstract_map = &abstract_ptr, game_abstract_width = &abstract_width, game_abstract_height = &abstract_height;
    game_landmark_count = &landmark_count, game_landmarks = landmarks;
    game_bases = bases, game_base_count = &base_count;
    game_continents = continents, game_factions = factions, game_rules = &rules, game_turn = &turn;
    game_radius_near_x = near_x, game_radius_near_y = near_y;
    game_radius_x = radius_x, game_radius_y = radius_y, game_radius_count = radius_count;
    game_vehs = vehs, game_veh_count = &veh_count, game_protos = protos, game_chassis = chassis;
    game_state = &state, game_draw_state = &draw_state, game_net_multiplayer = &net;
    game_base_find_dist = &find_dist, game_human_factions = &humans;
    game_veh_at = fake_veh_at;
    for (int i = 0; i < 3; i++) protos[i].chassis = (uint8_t)i, chassis[i].triad = (uint8_t)i;
    radius_x[0] = radius_y[0] = 0;
    for (int i = 1; i < RADIUS_SQUARES; i++) {
        radius_x[i] = i < 9 ? near_x[i - 1] : 100;
        radius_y[i] = i < 9 ? near_y[i - 1] : 100;
    }
    for (int i = 0; i < 11; i++) elev_detail[i] = 10 * i, alt_natural_table[i] = 10 * i;

    // Coordinates and distances.
    EXPECT(on_map(0, 0), 1);
    EXPECT(on_map(7, 5), 1);
    EXPECT(on_map(8, 0), 0);
    EXPECT(on_map(-1, 0), 0);
    EXPECT(on_map(0, 6), 0);
    EXPECT(xrange(-1), 7);
    EXPECT(xrange(8), 0);
    EXPECT(xrange(3), 3);
    EXPECT(bad_reg(0), 1);
    EXPECT(bad_reg(63), 1);
    EXPECT(bad_reg(64), 1);
    EXPECT(bad_reg(65), 0);
    EXPECT(bad_reg(127), 1);
    EXPECT(x_dist(1, 7), 2);  // around the back
    EXPECT(vector_dist_offset(2, 0), 1);
    EXPECT(vector_dist_offset(2, 2), 2);
    EXPECT(vector_dist_offset(3, -1), 2);
    EXPECT(vector_dist_offset(4, 0), 3);
    EXPECT(vector_dist(1, 0, 7, 2), 2);
    EXPECT(radius_move_offset(2, 0, 9), 2);
    EXPECT(radius_move_offset(2, 0, 2), -1);
    EXPECT(radius_move_offset(0, 0, 1), 0);
    EXPECT(radius_move(7, 2, 1, 2, 9), 2);  // east, around the back
    EXPECT(compass_move(1, 2, 3, 2), 1);
    EXPECT(compass_move(3, 2, 1, 2), 5);
    EXPECT(compass_move(2, 2, 2, 2), 8);
    EXPECT(compass_move(2, 2, 5, 0), 0);  // north-east
    flat = 1;
    EXPECT(xrange(-1), -1);
    EXPECT(x_dist(1, 7), 6);
    EXPECT(radius_move(7, 2, 1, 2, 9), 2);  // radius_move wraps even so
    flat = 0;

    // The scene: land at altitude 3 in region 5, with a base at (2, 2) and
    // the sea to its north-east and east.
    for (int y = 0; y < H; y++)
        for (int x = y & 1; x < W; x += 2) put(x, y, 3, 5), at(x, y)->owner_site = 0xf;
    put(2, 2, 4, 5);
    at(2, 2)->bits = MAP_BASE, at(2, 2)->owner_site = 1, at(2, 2)->contour = 100;
    at(2, 2)->visibility = 1 << 2;
    at(2, 2)->climate |= 0x8;  // moist
    put(3, 1, 2, 70);
    at(3, 1)->bits = MAP_UNIT, at(3, 1)->owner_site = 2;
    put(4, 2, 1, 71);

    EXPECT(alt_at(2, 2), 4);
    EXPECT(alt_detail_at(2, 2), 100);
    EXPECT(region_at(3, 1), 70);
    EXPECT(bit_at(2, 2), MAP_BASE);
    EXPECT(is_ocean(4, 2), 1);
    EXPECT(is_ocean(2, 2), 0);
    EXPECT(base_who(2, 2), 1);
    EXPECT(veh_who(2, 2), -1);
    EXPECT(veh_who(3, 1), 2);
    EXPECT(anything_at(3, 1), 2);
    at(5, 5)->bits = MAP_UNIT;  // no owner recorded
    EXPECT(anything_at(5, 5), -1);
    abstract[1 + 1 * 2] = 9;
    EXPECT(abstract_at(2, 1), 9);
    EXPECT(is_known(2, 2, 2), 1);
    EXPECT(is_known(2, 2, 1), 0);
    factions[1].flags = FACTION_FLAG_MAP_REVEALED;
    EXPECT(is_known(2, 2, 1), 1);
    factions[1].flags = 0;

    EXPECT(crappy(2, 2), 1);  // moist, but flat
    at(0, 0)->rocky_lock = 0x80;
    EXPECT(crappy(0, 0), 2);  // arid and rocky
    at(1, 1)->climate |= 0x10;
    at(1, 1)->rocky_lock = 0x40;
    EXPECT(crappy(1, 1), 0);  // rainy and rolling

    EXPECT(alt_natural(2, 2), 6);
    at(1, 3)->contour = 25;
    EXPECT(alt_natural(1, 3), 2);
    sea_level = 10;
    EXPECT(alt_natural(1, 3), 1);
    sea_level = 0;
    at(2, 2)->contour = 40;
    EXPECT(elev_at(2, 2), (40 - 30) * 50 + 10);  // at its altitude's floor
    put(0, 2, 4, 5);
    at(0, 2)->contour = 41;
    EXPECT(elev_at(0, 2), (41 - 30) * 50 + (217 * 2) % 50);
    at(0, 2)->contour = 200;
    EXPECT(elev_at(0, 2), 3500);
    at(2, 2)->contour = 100;

    EXPECT(minerals_at(3, 0), 2);  // poles
    EXPECT(minerals_at(2, 5), 2);
    EXPECT(minerals_at(2, 2), 1);  // altitude 4, pattern 2

    put(0, 4, 4, 5);
    at(0, 4)->bits = MAP_RESOURCE | MAP_NUTRIENT_RESOURCE | MAP_MINERAL_RESOURCE;
    EXPECT(bonus_at(0, 4, 0), 2);
    at(0, 4)->bits = MAP_RESOURCE | MAP_ENERGY_RESOURCE | MAP_NUTRIENT_RESOURCE;
    EXPECT(bonus_at(0, 4, 0), 3);
    EXPECT(bonus_at(2, 4, 0), 0);  // no seed, no mark

    at(5, 1)->bits = MAP_SUPPLY_POD;
    EXPECT(goody_at(5, 1), 1);
    at(5, 1)->bits |= MAP_POD_TAKEN;
    EXPECT(goody_at(5, 1), 0);
    at(5, 1)->bits = 0x4000000;
    rules = RULES_NO_UNITY_SCATTERING;
    EXPECT(goody_at(5, 1), 2);
    rules = 0;
    EXPECT(goody_at(5, 1), 0);

    // Around a square.
    EXPECT(is_coast(2, 2, 0), 1);
    EXPECT(is_coast(6, 2, 0), 6);  // the sea is west, 6th in the radius table
    EXPECT(is_coast(0, 4, 0), 0);
    landmarks[0] = (struct landmark){3, 1, "Sea"};
    landmark_count = 1;
    EXPECT(find_landmark(2, 2, 1), 0);
    EXPECT(find_landmark(2, 2, 0), -1);
    at(4, 4)->bits2 = 0x01000000;
    EXPECT(near_landmark(3, 3), 1);
    EXPECT(near_landmark(0, 0), 0);
    EXPECT(zoc_any(2, 2, 1), 3);
    EXPECT(zoc_veh(2, 2, 1), 3);
    EXPECT(zoc_any(2, 2, 2), 0);  // its own unit
    factions[1].diplo_status[2] = TREATY_PACT;
    EXPECT(zoc_any(2, 2, 1), 0);
    EXPECT(zoc_veh(2, 2, 1), 0);
    factions[1].diplo_status[2] = 0;

    // Regions and coasts. Region 70's shore touches land regions 5 and 6.
    continents[70].sea_coasts[0] = 1 << 5 | 1 << 6;
    EXPECT(sea_coast(70, 5), 1);
    EXPECT(sea_coast(70, 69), 1);  // 69 is taken modulo 64
    EXPECT(sea_coast(70, 7), 0);
    continents[10].sea_coasts[0] = 1 << 5;
    continents[11].sea_coasts[0] = 1 << 5;
    EXPECT(sea_coasts(5), 2);

    bases[0] = (struct base){.x = 2, .y = 2, .faction = 1};
    bases[1] = (struct base){.x = 6, .y = 2, .faction = 2};
    base_count = 2;
    EXPECT(base_on_sea(0, 70), 1);
    EXPECT(base_on_sea(0, 6), 1);  // also taken modulo 64
    EXPECT(base_on_sea(0, 63), 0);
    EXPECT(base_on_sea(1, 70), 0);
    EXPECT(base_on_sea(1, 71), 1);
    EXPECT(base_coast(0), 70);  // found north-east, then skipped the sea to the east
    EXPECT(base_coast(1), 71);
    EXPECT(port_to_port(0, 1), 1);
    EXPECT(port_to_coast(0, 5), 1);  // the base's own region
    continents[12].sea_coasts[0] = 1 << 6;  // touches region 70 (6 modulo 64)
    EXPECT(port_to_coast(0, 12), 1);
    EXPECT(port_to_coast(0, 13), 0);
    EXPECT(transport_base(0), 0);  // its sea touches only region 12
    continents[13].sea_coasts[0] = 1 << 6;
    EXPECT(transport_base(0), 1);
    EXPECT(naval_base(0), 1);
    bases[1].faction = 1;
    EXPECT(naval_base(0), 0);  // the other port is its own

    // Territory: faction 1 holds everything but (1, 5), which faction 3
    // holds, and (2, 4), which faction 2 holds.
    for (int i = 0; i < W / 2 * H; i++) tiles[i].territory = 1;
    at(1, 5)->territory = 3;
    at(2, 4)->territory = 2;
    int base = -5;
    EXPECT(whose_territory(1, 2, 4, &base, 0), -1);  // no commlink
    EXPECT(whose_territory(1, 2, 4, &base, 1), 2);
    EXPECT(base, 0);  // the nearest base in its region
    EXPECT(whose_territory(2, 2, 4, NULL, 0), 2);
    at(2, 4)->territory = 0;  // the natives count as no one
    EXPECT(whose_territory(1, 2, 4, NULL, 1), -1);
    at(2, 4)->territory = 2;
    state = GAME_STATE_OMNISCIENT;
    EXPECT(whose_territory(1, 2, 4, NULL, 0), 2);
    state = 0;
    factions[1].diplo_status[2] = TREATY_COMMLINK | TREATY_UNK_8000000;
    EXPECT(whose_territory(1, 2, 4, NULL, 0), 2);
    EXPECT(base_territory(1, 2, 4), -1);  // neither is human
    humans = 1 << 1;
    EXPECT(base_territory(1, 2, 4), 0);
    factions[1].diplo_status[2] |= TREATY_VENDETTA;
    EXPECT(base_territory(1, 2, 4), -1);
    factions[1].diplo_status[2] = 0;
    EXPECT(base_territory(1, 0, 4), -1);  // its own
    humans = 0;

    EXPECT(coast_or_border(2, 2, 2, 2, 1), 1);  // the sea north-east
    EXPECT(coast_or_border(0, 4, 0, 4, 1), 2);  // faction 2's square east
    at(2, 4)->territory = 1;
    EXPECT(coast_or_border(0, 4, 0, 4, 1), 3);  // faction 3's south-east
    at(1, 5)->territory = 1;
    EXPECT(coast_or_border(0, 4, 0, 4, 1), 0);
    at(2, 4)->territory = 2;
    EXPECT(coast_or_border(0, 4, 3, 1, 1), 1);  // another region given
    EXPECT(coast_or_border(2, 4, 2, 4, 1), 0);  // not its territory

    EXPECT(valid_landmark(0, 4, 1), 1);
    EXPECT(valid_landmark(2, 4, 1), 1);  // faction 2's unknown to it, so base 0, its own, decides
    factions[1].diplo_status[2] = TREATY_COMMLINK | TREATY_UNK_8000000;
    EXPECT(valid_landmark(2, 4, 1), 0);  // faction 2's
    factions[1].diplo_status[2] = 0;
    at(0, 4)->territory = -1;
    EXPECT(valid_landmark(0, 4, 1), 1);  // no one's, and base 0 nearest is its own
    EXPECT(valid_landmark(0, 4, 2), 0);
    at(0, 4)->territory = 1;

    EXPECT(is_sensor(2, 4), 0);
    bases[0].facilities_built[FAC_GEOSYNC_SURVEY_POD / 8] = 1 << (FAC_GEOSYNC_SURVEY_POD % 8);
    EXPECT(is_sensor(2, 4), 2);  // two south of base 0
    EXPECT(is_sensor(3, 3), 0);  // one off diagonally
    at(3, 3)->bits |= MAP_SENSOR;
    EXPECT(is_sensor(3, 3), 1);

    at(4, 4)->bits2 = MAP2_NEXUS;
    at(4, 4)->visibility = 1 << 1;
    EXPECT(has_temple(1), 1);
    EXPECT(has_temple(2), 0);
    at(4, 4)->bits2 = MAP2_NEXUS | 1u << 24;  // not its first square
    EXPECT(has_temple(1), 0);

    // Units: a land unit of faction 1 at base 0, homed at base 1, and a sea
    // unit of faction 2 at (3, 1).
    vehs[0] = (struct veh){.x = 2, .y = 2, .proto = 0, .faction = 1, .home_base = 1, .next_in_stack = -1};
    vehs[1] = (struct veh){.x = 3, .y = 1, .proto = 1, .faction = 2, .home_base = -1, .next_in_stack = -1};
    veh_count = 2;
    EXPECT(convoy(0, 0), 1);  // both bases in region 5
    EXPECT(convoy(0, 1), 0);  // its home
    EXPECT(convoy(1, 0), 0);  // no home
    vehs[0].proto = 1;
    EXPECT(convoy(0, 0), 1);  // a ship: the two ports share a sea
    vehs[0].proto = 2;
    EXPECT(convoy(0, 0), 1);
    vehs[0].proto = 0;

    EXPECT(get_there(0, 6, 2), 1);
    EXPECT(get_there(0, 3, 1), 0);
    EXPECT(get_there(1, 2, 2), 1);  // into base 0's port
    EXPECT(get_there(1, 4, 2), 0);  // another sea
    EXPECT(get_there(1, 3, 1), 1);
    EXPECT(get_there(1, 0, 4), 0);
    continents[5].sea_coasts[0] = 1 << 6;  // region 5's shore touches sea 70
    EXPECT(get_there(1, 0, 4), 1);

    EXPECT(zoc_sea(2, 2, 1), 0);  // the unit is at sea, the square land
    EXPECT(zoc_sea(4, 2, 1), 3);
    EXPECT(zoc_move(4, 2, 1), 3);
    EXPECT(zoc_sea(4, 2, 2), 0);  // its own
    vehs[1].flags = VEH_FLAG_INVISIBLE;
    EXPECT(zoc_sea(4, 2, 1), 0);
    vehs[1].visibility = 1 << 1;
    EXPECT(zoc_sea(4, 2, 1), 3);
    at(4, 2)->bits |= MAP_BASE, at(4, 2)->owner_site = 1;
    EXPECT(zoc_move(4, 2, 1), 0);
    at(4, 2)->bits = 0, at(4, 2)->owner_site = 0xf;
    int zx = -1, zy = -1;
    quick_zoc(4, 2, 1, 0, 0, &zx, &zy);
    EXPECT(zx, 3);
    EXPECT(zy, 1);
    zx = zy = -1;
    quick_zoc(4, 2, 2, 0, 0, &zx, &zy);
    EXPECT(zx, -1);

    // Setters.
    temp_set(0, 0, 13);
    EXPECT(at(0, 0)->climate & 7, 5);
    climate_set(0, 0, 6);
    EXPECT(at(0, 0)->climate >> 3 & 3, 2);
    EXPECT(at(0, 0)->bits2 & MAP2_CHANGED, MAP2_CHANGED);
    EXPECT(draw_state, DRAW_TERRAIN);
    // Rainfall raised a step, to rainy at most (world_UNK1, never called).
    for (int r = 0; r < 4; r++) {
        at(2, 0)->climate = (uint8_t)(r << 3 | 0x60);
        rain_up(2, 0);
        EXPECT(at(2, 0)->climate >> 3 & 3, r + 1 > 2 ? 2 : r + 1);
        EXPECT(at(2, 0)->climate & 0xe7, 0x60);
    }
    // A landmark's square is cleared of its marks as the altitude changes.
    {
        static uint8_t image[0x600000];
        static char win_on[0x1dd80], win_off[0x1dd80];
        game_test_image = image;
        *(char **)game_at(0x7d3c3c) = win_on, *(char **)game_at(0x7d3c40) = win_off;
        for (uint32_t a = 0x7d3c44; a < 0x7d3c5c; a += 4) *(char **)game_at(a) = win_off;
        *(int32_t *)(win_on + 0x1dd74) = 1;
        game_map_win_clear_alt = (void *)clear_alt_stub;
        for (int k = 0; k < 5; k++) {
            *(uint8_t *)game_at(0x685684 + 25 + k) = (uint8_t)(10 + k);
            *(uint8_t *)game_at(0x7f65d0 + 10 + k) = 0xff;
            *(uint8_t *)game_at(0x7d3a78 + 10 + k) = 0xff;
            *(uint8_t *)game_at(0x7d3b74 + 10 + k) = 0xff;
        }
        at(4, 0)->bits2 = 0x05000000u | 0x80 | 0x1 | 0x100;
        delete_landmark(4, 0);
        EXPECT(at(4, 0)->bits2, (0xfau << 24) | 0x1 | 0x100);
        EXPECT(*(uint8_t *)game_at(0x7f65d0 + 12), 0);
        EXPECT(*(uint8_t *)game_at(0x7d3a78 + 14), 0);
        EXPECT(*(uint8_t *)game_at(0x7d3b74 + 12), 0xff);  // flag 2 was not set
        EXPECT(clear_alts, 1);
        EXPECT(*(int32_t *)(win_on + 8), 0x98967f);
        EXPECT(*(uint32_t *)game_at(0x90d91c) & 4, 4);
        // Already deleted (the sequence negative), or none: nothing more.
        delete_landmark(4, 0);
        EXPECT(clear_alts, 1);
        at(6, 0)->bits2 = 0;
        delete_landmark(6, 0);
        EXPECT(at(6, 0)->bits2, 0);
    }
    alt_put_detail(0, 0, 0x1ff);
    EXPECT(alt_detail_at(0, 0), 0xff);
    owner_set(0, 0, 0x13);
    site_set(0, 0, 0x2a);
    EXPECT(at(0, 0)->owner_site, 0xa3);
    region_set(0, 0, 9);
    EXPECT(region_at(0, 0), 9);
    at(0, 0)->rocky_lock = 0;
    using_set(0, 0, 0xd);
    EXPECT(at(0, 0)->rocky_lock, 5);
    EXPECT(lock_map(0, 0, 3), 0);
    EXPECT(at(0, 0)->rocky_lock, 3 << 3 | 5);
    EXPECT(lock_map(0, 0, 4), 1);
    EXPECT(lock_map(0, 0, 3), 0);
    unlock_map(0, 0, 4);
    EXPECT(at(0, 0)->rocky_lock, 3 << 3 | 5);
    unlock_map(0, 0, 3);
    EXPECT(at(0, 0)->rocky_lock, 5);
    lock_set(0, 0, 9);
    EXPECT(at(0, 0)->rocky_lock, 1 << 3 | 5);
    rocky_set(0, 0, 2);
    EXPECT(at(0, 0)->rocky_lock, 0x80 | 1 << 3 | 5);
    bit_put(0, 0, 0x30);
    bit_set(0, 0, 0x5, 1);
    bit_set(0, 0, 0x10, 0);
    EXPECT(bit_at(0, 0), 0x25);
    bit2_set(0, 0, MAP2_CHANGED, 0);
    bit2_set(0, 0, 0x8, 1);
    draw_state = 0;
    code_set(0, 0, 7);
    EXPECT(at(0, 0)->bits2, 7u << 24 | 0x8);
    EXPECT(draw_state, DRAW_LANDMARKS);
    synch_bit(0, 0, 2);
    EXPECT(at(0, 0)->bits_seen[1], 0x25);
    synch_bit(0, 0, 0);
    EXPECT(at(0, 0)->bits_seen[0], 0);
    abstract_set(2, 1, 4);
    EXPECT(abstract[1 + 1 * 2], 4);
    site_set(3, 1, 5);
    site_radius(2, 2, 0);
    EXPECT(at(3, 1)->owner_site, 2);  // site cleared, owner kept

    EXPECT(new_landmark(1, 1, "Hill"), 1);
    kill_landmark(2, 2);  // "Sea" at (3, 1) is next to it
    EXPECT(landmark_count, 1);
    EXPECT(strcmp(landmarks[0].name, "Hill"), 0);
    kill_landmark(7, 5);
    EXPECT(landmark_count, 1);
    landmark_count = LANDMARK_COUNT;
    EXPECT(new_landmark(1, 1, "Full"), -1);
    landmark_count = 1;

    // The whole map: units at (2, 2) and (3, 1), bases at (2, 2) and (6, 2).
    at(5, 5)->bits = MAP_UNIT;
    rebuild_vehicle_bits();
    EXPECT(bit_at(5, 5), 0);
    EXPECT(bit_at(3, 1), MAP_UNIT);
    EXPECT(bit_at(2, 2), MAP_BASE | MAP_UNIT);
    EXPECT(at(2, 2)->owner_site & 0xf, 1);
    bit_set(6, 2, MAP_BASE, 0);
    bit_set(2, 2, MAP_BASE, 0);
    at(2, 2)->owner_site = 0xf;
    rebuild_base_bits();
    EXPECT(bit_at(6, 2), MAP_BASE);
    EXPECT(bit_at(2, 2), MAP_BASE | MAP_UNIT);
    EXPECT(at(2, 2)->owner_site & 0xf, 1);
    EXPECT(at(6, 2)->owner_site & 0xf, 1);

    // Territory, on a fresh map: land (region 1) west of x = 6, sea
    // (region 2) east of it; bases at (0, 2) for faction 1 and (4, 4) for
    // faction 2, reaching 1 square (so only their own on land, none by
    // distance at sea).
    static struct rules_basic rules_basic = {.territory_max_dist = 1};
    static int32_t difficulty = 4;
    game_rules_basic = &rules_basic, game_difficulty = &difficulty;
    game_world_site = world_site_stub, game_add_site = add_site_stub, game_at_site = at_site_stub;
    memset(tiles, 0, sizeof tiles), memset(factions, 0, sizeof factions), memset(continents, 0, sizeof continents);
    for (int y = 0; y < H; y++)
        for (int x = y & 1; x < W; x += 2) put(x, y, x < 6 ? 3 : 1, x < 6 ? 1 : 2), at(x, y)->territory = -1;
    flat = 0, seed = 0, rules = 0, humans = 1 << 1, draw_state = 0;
    base_count = 3;
    bases[0].x = 0, bases[0].y = 2, bases[0].faction = 1;
    bases[1].x = 4, bases[1].y = 4, bases[1].faction = 2;
    bases[2].x = 4, bases[2].y = 2, bases[2].faction = 2;  // 2 squares from the pod at (2, 0)
    at(4, 2)->bits = MAP_BASE;
    at(0, 2)->territory = 1;
    at(0, 2)->climate |= 1 << 3, at(0, 2)->bits = MAP_BASE_RADIUS | MAP_BASE;  // farmable, in a base's radius
    at(4, 4)->bits = MAP_BASE;
    at(2, 0)->owner_site = 0x9f;  // site 9 already
    at(7, 1)->bits = at(2, 0)->bits = MAP_SUPPLY_POD;
    at(7, 1)->visibility = 1 << 1;
    factions[1].flags = FACTION_FLAG_MAP_REVEALED;
    at(5, 5)->visibility = 1 << 2;
    factions[3].flags = FACTION_FLAG_UNK_20000000, at(1, 1)->bits = MAP_POD_TAKEN;
    factions[1].region_total_bases[1] = factions[2].region_total_bases[1] = 1;
    factions[4].region_visible_tiles[5] = 9;
    reset_territory();
    EXPECT(factions[4].region_visible_tiles[5], 0);
    EXPECT(at(0, 2)->territory, 1);
    EXPECT(at(4, 4)->territory, 2);
    EXPECT(at(2, 2)->territory, -1);
    EXPECT(at(6, 4)->territory, 2);  // next to (4, 4)
    EXPECT(at(7, 1)->territory, 1);  // next to (0, 2) around the edge
    EXPECT(at(7, 3)->territory, 1);
    EXPECT(at(6, 2)->territory, 1);
    EXPECT(at(6, 0)->territory, -1);
    EXPECT(at(0, 2)->bits2 & MAP2_CHANGED, 0);
    EXPECT(at(2, 2)->bits2 & MAP2_CHANGED, 0);
    EXPECT(at(4, 4)->bits2 & MAP2_CHANGED, MAP2_CHANGED);
    EXPECT(draw_state, DRAW_TERRAIN);
    EXPECT(factions[1].region_territory_tiles[1], 1);
    EXPECT(factions[1].region_territory_tiles[2], 3);  // (6, 2) too
    EXPECT(factions[2].region_territory_tiles[1], 2);  // and (4, 2)
    EXPECT(factions[2].region_territory_tiles[2], 1);
    EXPECT(factions[0].region_territory_tiles[1], 15);
    EXPECT(factions[1].region_visible_tiles[1], 18);
    EXPECT(factions[1].region_visible_tiles[2], 6);
    EXPECT(factions[2].region_visible_tiles[1], 1);
    EXPECT(factions[3].region_visible_tiles[1], 1);
    EXPECT(factions[1].region_good_tiles[1], 1);
    EXPECT(factions[1].region_good_base_tiles[1], 1);
    EXPECT(at(0, 2)->owner_site >> 4, 0);  // in a base's radius: no site
    EXPECT(at(2, 2)->owner_site >> 4, 7);
    EXPECT(at(2, 0)->owner_site >> 4, 9);
    EXPECT(continents[1].best_site, 9);
    EXPECT(continents[2].best_site, 7);
    EXPECT(factions[1].region_best_site[1], 0);
    EXPECT(factions[2].region_best_site[1], 7);
    EXPECT(factions[1].region_best_site[2], 7);
    EXPECT(factions[0].region_best_site[1], 0);  // nobody's isn't kept
    // Pods: (7, 1) is faction 1's and seen by it; (2, 0) is no one's, and
    // faction 2 (an AI, at a high difficulty) has a base 2 squares off.
    // Faction 1 (human) hasn't seen it.
    EXPECT(continents[1].pods, 1);
    EXPECT(continents[2].pods, 1);
    EXPECT(factions[1].region_territory_pods[2], 1);
    EXPECT(factions[0].region_territory_pods[1], 1);
    EXPECT(sites_added, 2);
    EXPECT(site_faction, 2);
    EXPECT(site_x, 2);
    EXPECT(site_y, 0);
    // A flat map doesn't wrap.
    flat = 1;
    reset_territory();
    EXPECT(at(7, 1)->territory, -1);
    EXPECT(at(7, 1)->bits2 & MAP2_CHANGED, MAP2_CHANGED);

    // world_site, on plain land (rainfall 1, rockiness 1) with no resources
    // or pods: the 8 neighbours count as forest-like ground, the square
    // itself against, (7 * 3 + 6) / 4 = 6.
    {
        static struct map_tile saved[W / 2 * H];
        memcpy(saved, tiles, sizeof tiles);
        int seed = *game_map_seed, saved_turn = turn;
        *game_map_seed = 0, turn = 0;
        for (int i = 0; i < W / 2 * H; i++)
            tiles[i] = (struct map_tile){.climate = 3 << 5 | 1 << 3, .rocky_lock = 1 << 6, .region = 1, .territory = -1};
        EXPECT(world_site(4, 2, 0), 6);
        EXPECT(world_site(4, 2, 1), 6);  // the wrong kind, but no bases near
        for (int i = 0; i < W / 2 * H; i++) tiles[i].bits = MAP_RIVER;
        EXPECT(world_site(4, 2, 0), 8);  // 9 rivers, / 4
        for (int i = 0; i < W / 2 * H; i++) tiles[i].bits = MAP_BASE_RADIUS;
        EXPECT(world_site(4, 2, 0), 1);
        for (int i = 0; i < W / 2 * H; i++) tiles[i].bits = MAP_FUNGUS;
        EXPECT(world_site(4, 2, 0), 0);  // fungus on the square itself
        at(4, 2)->bits = 0;
        EXPECT(world_site(4, 2, 0), 3);  // 8 fungus squares farmed: (8 + 1) / 3
        turn = 151;
        EXPECT(world_site(4, 2, 0), 1);  // late in the game fungus counts against
        at(4, 2)->bits = MAP_MONOLITH;
        EXPECT(world_site(4, 2, 0), 0);
        at(4, 2)->bits = 0, at(4, 2)->rocky_lock = 2 << 6;
        EXPECT(world_site(4, 2, 0), 0);
        memcpy(tiles, saved, sizeof tiles);
        *game_map_seed = seed, turn = saved_turn;
    }

    // A corner's detailed altitude for the terrain drawing (alt_get_ocean_detail):
    // ocean everywhere at 10 but (2, 2) at 50 and (1, 3) at 30.
    {
        static uint8_t image[0x290000];  // up to the corner tables at 0x685ea0 and 0x685ee0
        uint8_t *saved_image = game_test_image;
        game_test_image = image;
        struct map_tile saved[W / 2 * H];
        memcpy(saved, tiles, sizeof tiles);
        uint32_t saved_flat = flat;
        flat = 0;
        for (int i = 0; i < W / 2 * H; i++) tiles[i].climate = 1 << 5, tiles[i].contour = 10;
        at(2, 2)->contour = 50, at(1, 3)->contour = 30;
        EXPECT(alt_get_ocean_detail(-1, 0, 0, 0), 0);
        EXPECT(alt_get_ocean_detail(8, 0, 0, 1), 0);
        EXPECT(alt_get_ocean_detail(0, 6, 0, 2), 0);
        EXPECT(alt_get_ocean_detail(2, 2, 0, 0), 50);
        EXPECT(alt_get_ocean_detail(2, 2, 0, 1), 40);  // with (1, 3), the neighbour 4: (50 + 30) / 2
        // Land on that side: a coast's corner, by corner and mode.
        at(1, 3)->climate = 3 << 5;
        EXPECT(alt_get_ocean_detail(2, 2, 0, 1), 57);
        EXPECT(alt_get_ocean_detail(2, 2, 0, 3), 30);  // mode 3 looks at its last neighbour, (1, 1): (50 + 10) / 2
        at(1, 3)->climate = 1 << 5, at(1, 1)->climate = 3 << 5;
        EXPECT(alt_get_ocean_detail(2, 2, 0, 1), 40);  // land only on the last of the three
        EXPECT(alt_get_ocean_detail(2, 2, 0, 3), 67);
        at(1, 1)->climate = 1 << 5;
        // A land square beside ocean, and a corner past 3.
        at(2, 2)->climate = 3 << 5;
        EXPECT(alt_get_ocean_detail(2, 2, 0, 1), 67);
        EXPECT(alt_get_ocean_detail(2, 2, 2, 1), 57);   // corner 2: the neighbour 0, (3, 1)
        EXPECT(alt_get_ocean_detail(2, 2, 5, 1), 60);
        at(2, 2)->climate = 1 << 5;
        // The mean of the four round corner 1 (the game's table), with land on the second (+7) and the fourth (-3).
        static const int32_t dx[4] = {0, 1, 2, 1}, dy[4] = {0, 1, 0, -1};
        for (int i = 0; i < 4; i++) {
            ((int32_t *)game_at(0x685ea0))[4 + i] = dx[i];
            ((int32_t *)game_at(0x685ee0))[4 + i] = dy[i];
        }
        at(3, 3)->contour = 30, at(4, 2)->contour = 20, at(3, 1)->contour = 40;
        EXPECT(alt_get_ocean_detail(2, 2, 1, 2), 35);  // (50 + 30 + 20 + 40) / 4
        at(3, 3)->climate = 3 << 5;
        EXPECT(alt_get_ocean_detail(2, 2, 1, 2), 42);
        at(3, 1)->climate = 3 << 5;
        EXPECT(alt_get_ocean_detail(2, 2, 1, 2), 39);
        EXPECT(alt_get_ocean_detail(2, 2, 1, 4), 35);  // even modes past 2: the mean alone
        // Kept to 79: each square's in the means, and the answer.
        at(2, 2)->contour = 200;
        EXPECT(alt_get_ocean_detail(2, 2, 0, 0), 79);
        EXPECT(alt_get_ocean_detail(2, 2, 0, 1), 54);  // (79 + 30) / 2
        // Wrapping east to west, or not on a flat map.
        at(0, 2)->contour = 20, at(7, 3)->contour = 70;
        EXPECT(alt_get_ocean_detail(0, 2, 0, 1), 45);
        flat = 1;
        EXPECT(alt_get_ocean_detail(0, 2, 0, 1), 10);
        flat = saved_flat;
        memcpy(tiles, saved, sizeof tiles);
        game_test_image = saved_image;
    }

    // rand_below: rand() % n, without drawing for n of 1 or less.
    {
        int (*saved_rand)(void) = game_rand;
        game_rand = rand_stub;
        rand_calls = 0;
        EXPECT(rand_below(10), 7);
        EXPECT(rand_below(1), 0);
        EXPECT(rand_below(0), 0);
        EXPECT(rand_below(-5), 0);
        EXPECT(rand_calls, 1);
        game_rand = saved_rand;
    }
    // site_at: none on a base, the stored site, else worked out and stored.
    {
        struct map_tile saved[W / 2 * H];
        memcpy(saved, tiles, sizeof tiles);
        at(2, 2)->owner_site = 0x51;
        EXPECT(site_at(2, 2, 0), 5);
        at(2, 2)->bits |= 0x1000;
        EXPECT(site_at(2, 2, 0), 0);
        at(2, 2)->bits &= ~0x1000u;
        at(2, 2)->owner_site = 0x01;
        int s = site_at(2, 2, 0);
        EXPECT(s, world_site(2, 2, 0));
        EXPECT(at(2, 2)->owner_site, (s << 4 | 1) & 0xff);
        memcpy(tiles, saved, sizeof tiles);
    }
    // set_dirty marks every square (and the redraw flag 4); set_dirty_quiet only the squares.
    {
        struct map_tile saved[W / 2 * H];
        memcpy(saved, tiles, sizeof tiles);
        draw_state = 0;
        set_dirty_quiet();
        int marked = 0;
        for (int i = 0; i < W / 2 * H; i++) marked += (tiles[i].bits2 & 0x400000) != 0;
        EXPECT(marked, W / 2 * H);
        EXPECT(draw_state, 0);
        set_dirty();
        EXPECT(draw_state, 4);
        memcpy(tiles, saved, sizeof tiles);
    }
    // fixup_landmarks: the five code tables copied over from their pristine ones, then a deleted landmark's codes
    // cleared again in the tables of its kinds 0x1 and 0x2.
    {
        uint8_t *image = calloc(0x400000 + 0x1000, 1), *saved_image = game_test_image;
        game_test_image = image;
#define IMG(a) (image + (a) - 0x400000)
        static const uint32_t tables[5][2] = {
            {0x7f64e8, 0x6859b0}, {0x7d3a78, 0x685864}, {0x7f655c, 0x68593c}, {0x7d3b74, 0x68577c}, {0x7f65d0, 0x6857f0},
        };
        for (int k = 0; k < 5; k++) memset(IMG(tables[k][1]), 0x10 + k, 0x71), memset(IMG(tables[k][0]), 0xee, 0x80);
        uint8_t *rows = IMG(0x685684);
        for (int i = 0; i < 5; i++) rows[2 * 5 + i] = (uint8_t)(3 + i);  // landmark 2's codes 3 to 7
        struct map_tile saved[W / 2 * H];
        memcpy(saved, tiles, sizeof tiles);
        at(3, 1)->bits2 = (uint32_t)(-1 - 2) << 24 | 0x3;  // landmark 2, deleted, of both kinds
        fixup_landmarks();
        EXPECT(IMG(0x7f64e8)[0] * 0x100 + IMG(0x7f64e8)[0x70], 0x1010);
        EXPECT(IMG(0x7f64e8)[0x71], 0xee);  // 0x71 bytes, no more
        EXPECT(IMG(0x7d3b74)[2] * 0x100 + IMG(0x7d3b74)[3], 0x1300);
        EXPECT(IMG(0x7d3b74)[7] * 0x100 + IMG(0x7d3b74)[8], 0x0013);
        EXPECT(IMG(0x7f65d0)[5], 0);
        EXPECT(IMG(0x7f655c)[5], 0x12);  // the other kinds keep theirs
        at(3, 1)->bits2 = (uint32_t)(-1 - 2) << 24 | 0x1;
        fixup_landmarks();
        EXPECT(IMG(0x7d3b74)[5] * 0x100 + IMG(0x7f65d0)[5], 0x1300);
        at(3, 1)->bits2 = 2u << 24 | 0x3;  // not deleted: nothing cleared
        fixup_landmarks();
        EXPECT(IMG(0x7d3b74)[5] * 0x100 + IMG(0x7f65d0)[5], 0x1314);
#undef IMG
        memcpy(tiles, saved, sizeof tiles);
        game_test_image = saved_image;
        free(image);
    }

    if (failures) return 1;
    puts("PASS");
    return 0;
}
