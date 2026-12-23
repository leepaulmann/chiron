// Unit test for a unit's description strings (unittext.c), on made-up tables and a small map, with stand-ins for the
// game's string lookup (which returns what it is given) and say_loc. The texts are worked out from the disassembly.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/engine/game.h"
#include "../src/engine/unittext.h"

enum { W = 8, H = 6 };

static struct map_tile tiles[W / 2 * H], *tiles_ptr = tiles;
static int32_t width = W, height = H, half_width = W / 2, base_count = 1, veh_count = 3, turn = 10;
static struct base bases[1];
static struct veh vehs[4];
static struct faction_data factions[FACTION_COUNT];
static struct faction_def defs[FACTION_COUNT];
static struct unit_proto protos[PROTO_COUNT];
static struct rules_weapon weapons[WEAPON_COUNT];
static struct rules_chassis chassis[CHASSIS_COUNT];
static char *morale_names[7][2] = {{"M0", "L0"}, {"M1", "L1"}, {"M2", "L2"}, {"M3", "L3"},
                                   {"M4", "L4"}, {"M5", "L5"}, {"M6", "L6"}};
static char battle_text[512];
static char *label_list[1100], **labels_ptr = label_list;
static char label_text[1100][8];
static int failures;

static char *__attribute__((thiscall)) strings_get_stub(void *table, char *s) { return s; }
static void say_loc_stub(char *buf, int x, int y, int a, int b, int c) {
    char t[32];
    snprintf(t, sizeof t, "<%d,%d,%d>", x, y, b);
    strcat(buf, t);
}
static int parse_says_stub(int slot, char *text, int gender, int plural) { return 0; }

static void expect_(int line, const char *got, const char *want) {
    if (strcmp(got, want)) {
        printf("FAIL line %d:\n  got  \"%s\"\n  want \"%s\"\n", line, got, want);
        failures++;
    }
}
#define EXPECT_TEXT(got, want) expect_(__LINE__, got, want)
#define EXPECT(expr, want)                                                    \
    do {                                                                      \
        int got_ = (expr);                                                    \
        if (got_ != (want)) {                                                 \
            printf("FAIL %s = %d, expected %d\n", #expr, got_, (int)(want)); \
            failures++;                                                       \
        }                                                                     \
    } while (0)

static void put(uint32_t addr, const char *s) { strcpy((char *)game_at(addr), s); }
static int32_t *count(void) { return (int32_t *)game_at(0x8c6b54); }
static char buf[1024];

static void test_morale(void) {
    // Faction 1's unit of design 64 (a gun), morale 2, off any base: the name only, no count shown.
    vehs[0] = (struct veh){.x = 1, .y = 1, .faction = 1, .proto = 64, .morale = 2, .home_base = -1};
    strcpy(buf, "");
    say_morale(buf, 0, 0);
    EXPECT_TEXT(buf, "M2");
    EXPECT(*count(), 0);
    // At morale 0 the count is shown as one plus and set to 1.
    vehs[0].morale = 0;
    strcpy(buf, "");
    say_morale(buf, 0, 0);
    EXPECT_TEXT(buf, "M0 (+)");
    EXPECT(*count(), 1);
    // A pending morale rating of 2 adds one; the riot at home (morale above 0) shows its mark and is taken off the count;
    // state bit 0x80 adds the last mark.
    vehs[0].morale = 3, vehs[0].home_base = 0, vehs[0].state = 0x80;
    bases[0].state = BASE_STATE_DRONE_RIOT;
    factions[1].se_pending[SE_MORALE] = 2;
    strcpy(buf, "x");
    say_morale(buf, 0, 0);
    EXPECT_TEXT(buf, "xM3 (-) (+)(d)");
    EXPECT(*count(), 0);
    // With rule flag 0x8000 there is no riot mark.
    defs[1].rule_flags = 0x8000;
    strcpy(buf, "");
    say_morale(buf, 0, 0);
    EXPECT_TEXT(buf, "M3 (+)(d)");
    EXPECT(*count(), 1);
    defs[1].rule_flags = 0, bases[0].state = 0, factions[1].se_pending[SE_MORALE] = 0, vehs[0].state = 0;
    // On the base square (3, 1) with a Children's Creche and a morale rating of -3 (two steps): one plus for the creche
    // and two for the steps. morale_veh: -3 + 1 = -2, halved by the creche at home to -1, so morale 3 - 1 = 2.
    vehs[0].x = 3, vehs[0].home_base = 0;
    bases[0].facilities_built[0] = 1 << FAC_CHILDREN_CRECHE;
    factions[1].se[SE_MORALE] = -3;
    strcpy(buf, "");
    say_morale(buf, 0, 0);
    EXPECT_TEXT(buf, "M2 (+++)");
    EXPECT(*count(), 3);
    // The steps stop when morale and the count reach 6: morale 6 is not counted at all, morale 4 gets one step less.
    vehs[0].morale = 5;  // 5 - 1 = 4: creche 1, one step (4 + 2 = 6 stops it)
    strcpy(buf, "");
    say_morale(buf, 0, 0);
    EXPECT_TEXT(buf, "M4 (++)");
    // A Bioenhancement Center adds one only for native life: a basic design with a psi weapon. Faction 1's design 5
    // (weapon 3, psi) is native: its morale is its own (3), with the creche and two steps, plus the center.
    vehs[0].proto = 5, vehs[0].morale = 3;
    bases[0].facilities_built[4] = 1 << (0x23 - 32);
    strcpy(buf, "");
    say_morale(buf, 0, 0);
    EXPECT_TEXT(buf, "L3 (++++)");
    EXPECT(*count(), 4);
    // Without the creche, the center counts one and the steps after it.
    bases[0].facilities_built[0] = 0;
    strcpy(buf, "");
    say_morale(buf, 0, 0);
    EXPECT_TEXT(buf, "L3 (+++)");
    factions[1].se[SE_MORALE] = 0;
    // Design 15 counts as native life too; a non-combat design (plan 8 and up) has the name only, and the count is left.
    vehs[0].proto = 15;
    *count() = 77;
    strcpy(buf, "");
    say_morale(buf, 0, 0);
    EXPECT_TEXT(buf, "L3");
    EXPECT(*count(), 77);
    say_morale_2(0, 0);
    EXPECT_TEXT(battle_text, "L3");
    bases[0].facilities_built[4] = 0;
}

static void test_orders(void) {
    // Order 2 on land at (1, 1); order 2 at sea (the square's altitude below 3).
    vehs[1] = (struct veh){.x = 1, .y = 1, .faction = 1, .proto = 64, .order = 2, .home_base = 0};
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "O2land");
    tiles[1 * half_width + 0].climate = 2 << 5;
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "O2sea");
    tiles[1 * half_width + 0].climate = 3 << 5;
    // Automatic: the order in brackets first (label 395); a former (plan 9) with type 3 has label 398, type 11 label 445.
    vehs[1].state = 0x200;
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "(L395) O2land");
    protos[64].plan = 9, vehs[1].order_auto_type = 3;
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "(L398) O2land");
    vehs[1].order_auto_type = 11;
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "(L445) O2land");
    // A convoy to a base with no base at the second waypoint: empty brackets.
    vehs[1].order_auto_type = 10;
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "() O2land");
    protos[64].plan = 0, vehs[1].order_auto_type = 0;
    // State 0x4000: order 26's name on land (0x96c9b0) only.
    vehs[1].state = 0x4200;
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "(L395) Gone");
    // A route: label 407 and every waypoint, count + 1 of them, joined by label 408; no automatic prefix.
    vehs[1].state = 0x1000200, vehs[1].waypoint_count = 2;
    vehs[1].waypoint_x[0] = 4, vehs[1].waypoint_x[1] = 5, vehs[1].waypoint_x[2] = 6;
    vehs[1].waypoint_y[0] = 0, vehs[1].waypoint_y[1] = 1, vehs[1].waypoint_y[2] = 2;
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "L407:<4,0,2> L408 <5,1,2> L408 <6,2,2>");
    // A go-to (0x18, or 0x58 masked): the destination as kind 1; part-way along a patrol, kind 2 and the further points.
    vehs[1].state = 0, vehs[1].order = 0x58;
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "O24land <4,0,1>");
    vehs[1].state = 0x2000200, vehs[1].patrol_point = 1;
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "O24land <4,0,2> L409 <5,1,2> L409 <6,2,2>");
    // Patrol done (patrol point at the count): the automatic prefix and kind 1.
    vehs[1].patrol_point = 2;
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "(L395) O24land <4,0,1>");
    // Order 0x19: a compass point by the first waypoint's x; 0x1b and 0x1c a place.
    vehs[1].state = 0, vehs[1].order = 0x19, vehs[1].waypoint_x[0] = 2;
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "O25land C2");
    vehs[1].order = 0x1c;
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "O28land <2,0,2>");
    // A convoy (order 3) of resource 1 on the base square: the resource, label 434 and the home base's name.
    vehs[1].order = 3, vehs[1].order_auto_type = 1, vehs[1].x = 3;
    strcpy(buf, "");
    say_orders(buf, 1);
    EXPECT_TEXT(buf, "O3land R1 L434 Home");
    battle_text[0] = 0;
    say_orders_2(1);
    EXPECT_TEXT(battle_text, "O3land R1 L434 Home");
}

// says, say_facility (whose bracketed label goes to the shared text) and say_loc on the base square and off it.
static void test_places(void) {
    static struct rules_facility facilities[FACILITY_COUNT];
    static char hq[] = "HQ";
    uint32_t state = 0;
    game_facilities = facilities, game_state = &state;
    facilities[1].name = hq;
    battle_text[0] = 0;
    says("ab"), says("c");
    EXPECT_TEXT(battle_text, "abc");
    strcpy(buf, "x ");
    say_facility(buf, 1, 0);
    EXPECT_TEXT(buf, "x HQ");
    say_facility(buf, 1, 1);
    EXPECT_TEXT(buf, "x HQHQ ()");
    EXPECT_TEXT(battle_text, "abcL155");
    put(0x682e90, "-");
    strcpy(buf, "");
    say_loc(buf, 3, 1, 0, 0, 1);
    EXPECT_TEXT(buf, "L8 Home");
    strcpy(buf, "");
    say_loc(buf, 3, 1, 1, 1, 1);  // a base there: no search, and `of` kept
    EXPECT_TEXT(buf, "L8 Home (3-1)");
    strcpy(buf, "");
    say_loc(buf, 5, 1, 0, 2, 1);
    EXPECT_TEXT(buf, "(5-1)");
    strcpy(buf, "");
    say_loc(buf, 3, 1, 0, 2, 0);
    EXPECT_TEXT(buf, "Home ");
    battle_text[0] = 0, state = 0x1040, tiles[0 * half_width + 2].region = 9;
    strcpy(buf, "");
    say_loc(buf, 5, 0, 0, 1, 0);
    EXPECT_TEXT(buf, "(5-0)");
    EXPECT_TEXT(battle_text, " 9");
    tiles[0 * half_width + 2].region = 0;
}

int main(void) {
    game_test_image = calloc(0x5ca000, 1);
    game_map = &tiles_ptr, game_map_width = &width, game_map_height = &height, game_map_half_width = &half_width;
    game_base_count = &base_count, game_bases = bases, game_veh_count = &veh_count, game_vehs = vehs, game_turn = &turn;
    game_factions = factions, game_faction_defs = defs, game_protos = protos, game_weapons = weapons;
    game_chassis = chassis;
    game_morale_names = morale_names, game_battle_text = battle_text, game_labels = &labels_ptr;
    game_strings_get = strings_get_stub, game_say_loc = say_loc_stub, game_parse_says = parse_says_stub;
    for (int i = 0; i < 1100; i++) snprintf(label_text[i], sizeof label_text[i], "L%d", i), label_list[i] = label_text[i];
    put(0x682820, " "), put(0x682e9c, "("), put(0x682e98, ")"), put(0x682e94, ":");
    put(0x6874c8, " (-)"), put(0x6874d0, "+"), put(0x6874d4, "(d)");
    static char gone[] = "Gone", land[30][12], sea[30][12], res[4][4], comp[8][4];
    for (int i = 0; i < 30; i++) {
        snprintf(land[i], sizeof land[i], "O%dland", i), snprintf(sea[i], sizeof sea[i], "O%dsea", i);
        *(char **)game_at(0x96c878 + 0xc * i) = land[i], *(char **)game_at(0x96c878 + 0xc * i + 4) = sea[i];
    }
    *(char **)game_at(0x96c9b0) = gone;  // order 26's name on land
    for (int i = 0; i < 4; i++) snprintf(res[i], sizeof res[i], "R%d", i), *(char **)game_at(0x94615c + 8 * i) = res[i];
    for (int i = 0; i < 8; i++) snprintf(comp[i], sizeof comp[i], "C%d", i), *(char **)game_at(0x945d48 + 4 * i) = comp[i];
    for (int i = 0; i < W / 2 * H; i++) tiles[i].climate = 3 << 5;
    bases[0] = (struct base){.x = 3, .y = 1, .faction = 1};
    strcpy(bases[0].name, "Home");
    tiles[1 * half_width + 1].bits |= MAP_BASE;  // (3, 1)
    weapons[1].offense = 4, weapons[3].offense = -1;
    protos[64] = (struct unit_proto){.weapon = 1};
    protos[5] = (struct unit_proto){.weapon = 3};
    protos[15] = (struct unit_proto){.weapon = 1, .plan = 8};
    test_morale();
    test_orders();
    test_places();
    if (failures) return 1;
    printf("engine_unittext: ok\n");
    return 0;
}
