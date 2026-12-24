// Unit test for the diplomacy helpers of relations.c (the end of the game
// near, lands joined, truces, the caption, the popups' callbacks), on
// made-up data: no game files needed.
#include <stdio.h>
#include <string.h>

#include "../src/engine/game.h"
#include "../src/engine/path.h"
#include "../src/engine/relations.h"

static int failures;
#define EXPECT(expr, want)                                                    \
    do {                                                                      \
        int got_ = (expr);                                                    \
        if (got_ != (want)) {                                                 \
            printf("FAIL %s = %d, expected %d\n", #expr, got_, (int)(want)); \
            failures++;                                                       \
        }                                                                     \
    } while (0)
#define EXPECT_STR(expr, want)                                                   \
    do {                                                                         \
        const char *got_ = (expr);                                               \
        if (strcmp(got_, (want))) {                                              \
            printf("FAIL %s = \"%s\", expected \"%s\"\n", #expr, got_, (want)); \
            failures++;                                                          \
        }                                                                        \
    } while (0)

static struct faction_data factions[FACTION_COUNT];
static struct faction_def defs[FACTION_COUNT];
static struct rules_facility facilities[FACILITY_COUNT];
static int32_t turn = 50, projects[SP_COUNT], net, pbem, current = 1, ambience, friction, fear, second, quit;
static int32_t gender, plural, multi_visible;
static uint32_t game_rules_, state;
static uint8_t humans, alive = 0xfe;
static void *portraits[FACTION_COUNT];

// ---- The end of the game -------------------------------------------------------------------------------------------

static void test_climactic(void) {
    for (int i = 0; i < SP_COUNT; i++) projects[i] = -1;
    facilities[33].preq_tech = facilities[101].preq_tech = 9999;  // never had
    EXPECT(climactic_battle(), 0);
    factions[3].corner_market_turn = turn + 1;
    EXPECT(climactic_battle(), 0);  // an AI's cornering doesn't count
    humans = 1 << 3;
    EXPECT(climactic_battle(), 1);
    factions[3].corner_market_turn = turn;
    EXPECT(climactic_battle(), 0);  // the turn it falls due: over
    // The Voice of Planet built: a human with the Psi Gate's or the Voice's tech.
    projects[SP_VOICE_OF_PLANET] = 4;
    EXPECT(climactic_battle(), 0);
    facilities[33].preq_tech = TECH_NONE;
    EXPECT(climactic_battle(), 1);
    humans = 0;
    EXPECT(climactic_battle(), 0);
    humans = 1 << 3, facilities[33].preq_tech = 9999, facilities[101].preq_tech = TECH_NONE;
    EXPECT(climactic_battle(), 1);
    projects[SP_VOICE_OF_PLANET] = -1;
    EXPECT(climactic_battle(), 0);
    humans = 0, facilities[101].preq_tech = 9999;
}

// ---- Lands that join up --------------------------------------------------------------------------------------------

enum { W = 12, H = 8, AREA = W / 2 * H };
static struct map_tile tiles[AREA], *tiles_ptr = tiles;
static int32_t width = W, height = H, half_width = W / 2, area = AREA;
static uint32_t flat = 1;
static int16_t queue_x[AREA], queue_y[AREA];
static int32_t path_map[AREA];
static struct game_path path = {path_map, queue_x, queue_y};
static int32_t near_x[8] = {1, 2, 1, 0, -1, -2, -1, 0}, near_y[8] = {-1, 0, 1, 2, 1, 0, -1, -2};
static int32_t radius_x[RADIUS_SQUARES], radius_y[RADIUS_SQUARES];
static struct unit_proto protos[1];
static struct rules_chassis chassis[1];
static struct rules_weapon weapons[2];
static struct rules_basic rules;
static struct base bases[4];
static int32_t base_count, veh_count, sunspot, map_seed, goody_mult[2];
static uint8_t map_win[0x1dd80];
static void *map_wins[1] = {map_win};
static void pump(void) {}
static struct map_tile *at(int x, int y) { return &tiles[x / 2 + y * (W / 2)]; }

static void put_base(int i, int x, int y, int faction) {
    bases[i] = (struct base){.x = (int16_t)x, .y = (int16_t)y, .faction = (uint8_t)faction};
    at(x, y)->bits |= MAP_BASE, at(x, y)->owner_site = (uint8_t)faction;
    if (base_count <= i) base_count = i + 1;
}

static void test_contiguous(void) {
    game_map = &tiles_ptr, game_map_width = &width, game_map_height = &height, game_map_half_width = &half_width;
    game_map_area = &area, game_map_flat = &flat, game_path = &path, game_bases = bases, game_base_count = &base_count;
    game_radius_near_x = near_x, game_radius_near_y = near_y, game_radius_x = radius_x, game_radius_y = radius_y;
    game_do_all_non_input = pump, game_protos = protos, game_chassis = chassis, game_weapons = weapons;
    game_rules_basic = &rules, game_veh_count = &veh_count, game_sunspot_duration = &sunspot;
    game_map_seed = &map_seed, game_goody_mult = goody_mult, game_map_wins = map_wins;
    game_path_find = (void *)path_find;
    for (int i = 1; i < RADIUS_SQUARES; i++) radius_x[i] = i < 9 ? near_x[i - 1] : 1000, radius_y[i] = i < 9 ? near_y[i - 1] : 0;
    rules.move_rate_roads = 3;
    chassis[0] = (struct rules_chassis){.speed = 1, .triad = TRIAD_LAND};
    weapons[1].offense = 1;
    protos[0] = (struct unit_proto){.chassis = 0, .weapon = 1, .plan = 1};

    // Land, faction 1's territory in the west (x < 6), faction 2's in the east.
    for (int i = 0; i < AREA; i++) tiles[i] = (struct map_tile){.climate = 3 << 5, .region = 1, .owner_site = 0xf};
    for (int y = 0; y < H; y++)
        for (int x = y & 1; x < W; x += 2) at(x, y)->territory = (int8_t)(x < 6 ? 1 : 2);
    put_base(0, 2, 4, 1);
    put_base(1, 9, 3, 2);
    factions[1].region_total_bases[1] = factions[2].region_total_bases[1] = 1;
    at(0, 0)->territory = -1, at(0, 0)->unk_6 = 1;  // cleared first
    EXPECT(contiguous(1, 2, 0, 0), 1);
    EXPECT(at(0, 0)->unk_6, 0);
    EXPECT(at(4, 4)->unk_6, 1);  // faction 1's land, marked
    EXPECT(contiguous(1, 2, 1, 0), 1);
    EXPECT(contiguous(2, 1, 1, 1), 1);
    // In a region where one has no base: no.
    EXPECT(contiguous(1, 2, 2, 0), 0);
    factions[2].region_total_bases[1] = 0;
    EXPECT(contiguous(1, 2, 1, 0), 0);
    EXPECT(contiguous(1, 2, 0, 0), 1);  // any region: the counts aren't asked
    factions[2].region_total_bases[1] = 1;
    // A strip of no one's land between them: a way through by land, but not with the flags of the sea's search (no one's
    // land barred, others' allowed).
    for (int y = 0; y < H; y++)
        for (int x = y & 1; x < W; x += 2)
            if (x == 6 || x == 7) at(x, y)->territory = -1;
    EXPECT(contiguous(1, 2, 0, 0), 1);
    EXPECT(contiguous(1, 2, 0, 1), 0);
    // A third faction's strip: the other way round.
    for (int y = 0; y < H; y++)
        for (int x = y & 1; x < W; x += 2)
            if (x == 6 || x == 7) at(x, y)->territory = 3;
    EXPECT(contiguous(1, 2, 0, 0), 0);
    EXPECT(contiguous(1, 2, 0, 1), 1);
    // The other's base on another region: never looked for.
    at(9, 3)->region = 2;
    EXPECT(contiguous(1, 2, 0, 0), 0);
    EXPECT(at(9, 3)->unk_6, 0);
}

// ---- Contact, truces and the caption -------------------------------------------------------------------------------

static void test_auto_contact(void) {
    int32_t *np = (int32_t *)game_at(0x949838), *pp = (int32_t *)game_at(0x94983c);
    for (int k = 0; k < 16; k++) {
        net = k & 1, pbem = k >> 1 & 1, *np = k >> 2 & 1, *pp = k >> 3 & 1;
        EXPECT(auto_contact(), (net && *np) || (pbem && *pp));
    }
    net = pbem = *np = *pp = 0;
}

static char says[8][64];
static int said, checks, pops, captions_drawn, logged, messages;
static int says_stub(int slot, char *text, int g, int p) {
    snprintf(says[slot & 7], sizeof says[0], "%s/%d/%d", text, gender, plural);
    return said++, 0;
}
static char *__attribute__((thiscall)) strings_stub(void *table, char *s) { return s; }
static void phrase_stub(char *buf, char *phrase, int faction) {
    strcat(buf, "<");
    strcat(buf, phrase);
    strcat(buf, ">");
}
static void check_stub(int f, int o, int unk) { checks++; }
static char pop_label[32];
static int x_pops_11_stub(char *label, int flags, void *sprite, void *fn) {
    snprintf(pop_label, sizeof pop_label, "%s", label);
    return pops++, 0;
}
static void log_stub(char *text, int a, int b, int c) { logged++; }
static void message_stub(int type, int unk, int a, int b, int c, int d) { messages = type; }
// (The window open, the caption is drawn through the toolkit, which needs a real window: the scenes see it.)
static void __attribute__((thiscall)) caption_draw_stub(void *win) { captions_drawn++; }
static char *mood_words[9] = {"calm", "w1", "w2", "w3", "w4", "w5", "w6", "w7", "w8"};
static char *label_list[0x200];
static char **labels = label_list;
static uint8_t diplo_win[0x3000];

static void test_caption(void) {
    game_factions = factions, game_faction_defs = defs, game_diplo_friction = &friction, game_diplo_fear = &fear;
    game_parse_says = says_stub, game_parse_gender = &gender, game_parse_plural = &plural;
    game_strings_get = strings_stub, game_phrase_noun = phrase_stub, game_labels = &labels;
    game_diplo_pop = diplo_win, game_diplo_win_caption = caption_draw_stub;
    label_list[0x1e8] = "beaten";
    memcpy(game_at(0x94c9e4), mood_words, sizeof mood_words);
    strcpy((char *)game_at(0x68d594), " ");
    strcpy(defs[2].noun, "Gaians"), defs[2].noun_gender = 1, defs[2].noun_plural = 1;

    // The friction's bands.
    static const int bands[][2] = {{-3, 0}, {0, 0}, {1, 1}, {2, 1}, {3, 2}, {4, 2}, {5, 3}, {8, 3}, {9, 4},
                                   {12, 4}, {13, 5}, {15, 5}, {16, 6}, {17, 6}, {18, 7}, {19, 7}, {20, 8}};
    for (unsigned i = 0; i < sizeof bands / sizeof bands[0]; i++) {
        friction = bands[i][0];
        EXPECT(caption_mood(0), bands[i][1]);
        EXPECT(friction, bands[i][0]);
    }
    friction = 3;
    EXPECT(caption_mood(1), 5);
    EXPECT(friction, 15);  // raised
    friction = 18;
    EXPECT(caption_mood(1), 7);  // already above

    friction = 9;
    diplomacy_caption(1, 2);
    EXPECT_STR(says[7], "Gaians <w4>/1/1");
    EXPECT(captions_drawn, 0);  // the window is closed
    // Calm and feared, out of a pact; in one, or unafraid, calm.
    friction = 0, fear = 1;
    diplomacy_caption(1, 2);
    EXPECT_STR(says[7], "Gaians beaten/1/1");
    factions[1].diplo_status[2] = TREATY_PACT;
    diplomacy_caption(1, 2);
    EXPECT_STR(says[7], "Gaians <calm>/1/1");
    fear = 0, factions[1].diplo_status[2] = 0;
    diplomacy_caption(1, 2);
    EXPECT_STR(says[7], "Gaians <calm>/1/1");
    // Surrendered to us in a pact.
    friction = 5, factions[2].diplo_status[1] = TREATY_PACT | 0x2000000;
    diplomacy_caption(1, 2);
    EXPECT_STR(says[7], "Gaians beaten/1/1");
    factions[2].diplo_status[1] = 0x2000000;
    diplomacy_caption(1, 2);
    EXPECT_STR(says[7], "Gaians <w3>/1/1");
    // A vendetta: at least "w5", and the friction kept raised.
    factions[1].diplo_status[2] = TREATY_VENDETTA, friction = 2;
    diplomacy_caption(1, 2);
    EXPECT_STR(says[7], "Gaians <w5>/1/1");
    EXPECT(friction, 15);
    factions[1].diplo_status[2] = factions[2].diplo_status[1] = 0;
}

static void test_pledge(void) {
    game_diplomacy_check = check_stub, game_x_pops_11 = x_pops_11_stub, game_log_say = log_stub;
    game_message_data = message_stub, game_diplo_second = &second, game_current_faction = &current;
    game_ambience_flags = &ambience, game_multi_win_visible = &multi_visible;
    game_faction_portraits = portraits;
    strcpy((char *)game_at(0x68d618), "PLEDGE");
    strcpy(defs[1].leader_title, "Lady"), strcpy(defs[1].leader_name, "Deirdre"), strcpy(defs[1].noun, "Gaians");
    strcpy(defs[3].leader_title, "Chairman"), strcpy(defs[3].leader_name, "Yang"), strcpy(defs[3].noun, "Hive");
    defs[1].leader_female = 1, defs[1].noun_plural = 1, defs[3].noun_gender = 2;
    factions[1].diplo_status[3] = factions[3].diplo_status[1] = TREATY_VENDETTA;
    factions[1].diplo_reputation = 2;
    said = pops = 0;
    pledge_truce(1, 3, 0);
    EXPECT(second, 3);
    EXPECT(factions[1].diplo_status[3] & (TREATY_VENDETTA | 0x204), 0x204);
    EXPECT(factions[3].diplo_status[1] & (TREATY_VENDETTA | 0x204), 0x204);
    EXPECT(factions[1].diplo_spoke[3], turn);
    EXPECT(factions[3].diplo_spoke[1], 0);
    EXPECT(factions[1].diplo_reputation, 3);
    EXPECT(factions[3].diplo_reputation, 1);
    EXPECT(checks, 1);
    EXPECT(said + pops, 0);
    // With the message: the caption, the leaders and the message.
    pledge_truce(1, 3, 1);
    EXPECT(pops, 1);
    EXPECT_STR(pop_label, "PLEDGE");
    EXPECT_STR(says[0], "Lady/1/0");
    EXPECT_STR(says[1], "Deirdre/1/0");
    EXPECT_STR(says[2], "Gaians/0/1");
    EXPECT_STR(says[3], "Chairman/0/0");
    EXPECT_STR(says[5], "Hive/2/0");
    EXPECT(said, 7);  // with the caption's
    // In a network game the truce is sent, not made.
    factions[1].diplo_status[3] = factions[3].diplo_status[1] = 0;
    net = 1;
    pledge_truce(1, 3, 0);
    EXPECT(factions[1].diplo_status[3], 0);
    EXPECT(messages, 0x2441);
    EXPECT(logged, 1);
    net = 0;
}

static char log5[64];
static int popp_calls;
static int num_stub(int slot, int value) {
    snprintf(says[slot + 3], sizeof says[0], "%d", value);
    return 0;
}
static void log5_stub(char *a, char *b, int n1, int n2, int n3) { snprintf(log5, sizeof log5, "%s %s %d %d %d", a, b, n1, n2, n3); }
static char *script = "script";
static int popp_stub(char *file, char *label, int flags, char *picture, int unk) {
    EXPECT_STR(file, "script");
    EXPECT_STR(label, "DANGER");
    EXPECT_STR(picture, "danger.pcx");
    return popp_calls++, 0;
}

static void test_danger(void) {
    game_parse_num = num_stub, game_log_say5 = log5_stub, game_popp = popp_stub, game_script_file = &script;
    strcpy((char *)game_at(0x68d428), "DANGER"), strcpy((char *)game_at(0x68d418), "danger.pcx");
    gender = plural = 0;
    danger("site", "here", 4, 5, 6);
    EXPECT_STR(says[0], "site/0/0");
    EXPECT_STR(says[1], "here/0/0");
    EXPECT_STR(says[3], "4");
    EXPECT_STR(says[5], "6");
    EXPECT_STR(log5, "site here 4 5 6");
    EXPECT(popp_calls, 1);
}

// ---- The popups' callbacks and the checksum ------------------------------------------------------------------------

static int waits, flag_in_wait;
static void wait_stub(void) {
    waits++;
    flag_in_wait = *(int32_t *)game_at(0x93fac4);
}

static void test_pop_wait(void) {
    game_wait_loop = wait_stub, game_control_turn_a = &quit, game_state = &state;
    EXPECT(pop_wait(), 1);
    EXPECT(pop_wait_state(), 1);
    EXPECT(waits, 0);
    net = 1;
    EXPECT(pop_wait(), 1);
    EXPECT(waits, 1);
    EXPECT(flag_in_wait, 1);
    EXPECT(*(int32_t *)game_at(0x93fac4), 0);
    state = 0x800;
    EXPECT(pop_wait_state(), 0);  // the menu's bit: no wait
    EXPECT(pop_wait(), 1);
    EXPECT(waits, 2);
    state = 0;
    EXPECT(pop_wait_state(), 1);
    EXPECT(waits, 3);
    quit = 1;
    EXPECT(pop_wait(), 0);
    EXPECT(pop_wait_state(), 0);
    EXPECT(waits, 3);
    quit = net = 0;
}

static void test_checksum(void) {
    const uint8_t bytes[] = {0x12, 0x34, 0x56};
    EXPECT(checksum(bytes, 0, 0x1a7), 0xa7);
    EXPECT(checksum(bytes, 1, 0x01), 0x1313);
    EXPECT(checksum(bytes, 3, 0), 0x7070);  // 0x12 ^ 0x34 ^ 0x56
}

// Agendas, spying, a pact ended without a word, and the nearest base to attack from.
static void test_agendas(void) {
    int32_t governor = -1;
    game_governor_faction = &governor, game_current_faction = &current, game_state = &state;
    current = 1, state = 0;
    set_agenda(2, 3, 0x30, 1);
    EXPECT(has_agenda(2, 3, 0x10), 0x10);
    set_agenda(2, 3, 0x10, 0);
    EXPECT(has_agenda(2, 3, 0x30), 0x20);
    EXPECT(has_agenda(3, 2, 0x30), 0);
    factions[2].diplo_agenda[3] = 0;
    // Spying: an infiltrator, the Empath Guild, or the governor on a faction that is not alien.
    for (int i = 0; i < SP_COUNT; i++) projects[i] = -1;
    EXPECT(spying(4), 0);
    factions[1].diplo_status[4] = 0x1000;
    EXPECT(spying(4), 1);
    factions[1].diplo_status[4] = 0;
    bases[2].faction = 1, projects[SP_EMPATH_GUILD] = 2;
    EXPECT(spying(4), 1);
    projects[SP_EMPATH_GUILD] = -1, governor = 1;
    EXPECT(spying(4), 1);
    defs[4].rule_flags = RULE_FLAG_ALIEN;
    EXPECT(spying(4), 0);
    defs[4].rule_flags = 0, governor = -1;
    // A pact ended between two factions nobody here is allied with or sees into: the pact, the talks of it and its
    // break-up flags cleared both ways; nothing else.
    factions[2].diplo_status[3] = TREATY_PACT | TREATY_TREATY | 0x100000 | 0x1000000;
    factions[3].diplo_status[2] = TREATY_PACT | 0x100000;
    enemies_unpact(2, 3);
    EXPECT(factions[2].diplo_status[3], TREATY_TREATY);
    EXPECT(factions[3].diplo_status[2], 0);
    factions[3].diplo_status[2] = 0x100000;
    enemies_unpact(3, 2);  // no pact: nothing
    EXPECT(factions[3].diplo_status[2], 0x100000);
    factions[2].diplo_status[3] = factions[3].diplo_status[2] = 0;
    // attack_from on a flat map: the nearest of the faction's bases, its target square as near as can be, another
    // region a thousand further; the last of equals; 0 for none.
    memset(bases, 0, sizeof bases);
    for (int i = 0; i < AREA; i++) tiles[i].region = 1, tiles[i].bits = 0;
    base_count = 4;
    bases[0] = (struct base){.x = 0, .y = 0, .faction = 1};
    bases[1] = (struct base){.x = 4, .y = 0, .faction = 2};
    bases[2] = (struct base){.x = 8, .y = 0, .faction = 2};
    bases[3] = (struct base){.x = 2, .y = 2, .faction = 3};
    factions[2].target_x = factions[2].target_y = -1;
    EXPECT(attack_from(0, 2), 1);
    factions[2].target_x = 8, factions[2].target_y = 0;
    EXPECT(attack_from(0, 2), 2);
    factions[2].target_x = -1;
    at(4, 0)->region = 2;
    EXPECT(attack_from(0, 2), 2);
    EXPECT(attack_from(0, 4), 0);
    at(4, 0)->region = 1;
    memset(bases, 0, sizeof bases);
    base_count = 0;
}

static uint8_t image[0x5ca000];

int main(void) {
    game_test_image = image;
    game_factions = factions, game_faction_defs = defs, game_facilities = facilities, game_turn = &turn;
    game_secret_projects = projects, game_human_factions = &humans, game_factions_alive = &alive;
    game_rules = &game_rules_, game_net_multiplayer = &net, game_pbem = &pbem;
    test_climactic();
    test_contiguous();
    test_auto_contact();
    test_caption();
    test_pledge();
    test_danger();
    test_pop_wait();
    test_checksum();
    test_agendas();
    if (failures) return printf("%d failures\n", failures), 1;
    printf("ok\n");
    return 0;
}
