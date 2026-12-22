// Unit test for the monuments' records, on made-up tables: no game files needed. The numbers are the disassembly's.
#include <stdio.h>
#include <string.h>

#include "../src/engine/game.h"
#include "../src/engine/monuments.h"

static int failures;
#define EXPECT(expr, want)                                                    \
    do {                                                                      \
        int got_ = (expr);                                                    \
        if (got_ != (want)) {                                                 \
            printf("FAIL %s = %d, expected %d\n", #expr, got_, (int)(want)); \
            failures++;                                                       \
        }                                                                     \
    } while (0)

static struct mon_table t[FACTION_COUNT];
static struct faction_def defs[FACTION_COUNT];
static int32_t turn = 10, start_year = 2100, player = 1;
static int windows, last_zoom;
static void monument_stub(int zoom) { windows++, last_zoom = zoom; }

int main(void) {
    game_monuments = (uint8_t *)t, game_faction_defs = defs, game_turn = &turn, game_start_year = &start_year;
    game_current_faction = &player, game_monument = monument_stub;

    // The arithmetic of who was first.
    int first = -9;
    EXPECT(mon_first(t, 2, MON_AIR, 2, &first), 2);
    EXPECT(first, 1);
    t[3].m[MON_AIR].used = 1;  // held, not first
    EXPECT(mon_first(t, 2, MON_AIR, 7, &first), 7);
    EXPECT(first, 0);
    t[4].m[MON_AIR].used = 1, t[4].m[MON_AIR].first = 1;
    t[6].m[MON_AIR].used = 1, t[6].m[MON_AIR].first = 1;
    EXPECT(mon_first(t, 2, MON_AIR, 7, &first), 6);  // the last of those first
    t[2].m[MON_AIR].used = 1, t[2].m[MON_AIR].first = 1;  // its own record is not counted
    EXPECT(mon_first(t, 6, MON_AIR, 6, &first), 4);
    memset(t, 0, sizeof t);

    // A simple record: first, the year, the kind shown, the window for the player only.
    mon_air_unit_built(1);
    EXPECT(t[1].m[MON_AIR].used, 1);
    EXPECT(t[1].m[MON_AIR].first, 1);
    EXPECT(t[1].m[MON_AIR].other, 1);
    EXPECT(t[1].m[MON_AIR].when, 2110);
    EXPECT(t[1].shown, MON_AIR);
    EXPECT(windows, 1);
    EXPECT(last_zoom, 1);
    turn = 20;
    mon_air_unit_built(1);  // once only
    EXPECT(t[1].m[MON_AIR].when, 2110);
    EXPECT(windows, 1);
    mon_air_unit_built(3);  // second: the first's faction noted
    EXPECT(t[3].m[MON_AIR].first, 0);
    EXPECT(t[3].m[MON_AIR].other, 1);
    EXPECT(t[3].shown, MON_AIR);
    EXPECT(windows, 1);

    // Aliens keep none.
    defs[5].rule_flags = RULE_FLAG_ALIEN;
    mon_prototype_built(5);
    EXPECT(t[5].m[MON_PROTOTYPE].used, 0);
    mon_secrets_of_tech(5);
    EXPECT(t[5].m[MON_SECRETS].used, 0);

    // What a record is of; the names of bases (24 bytes, not ended when full).
    mon_tech_discovered(2, 33);
    EXPECT(t[2].m[MON_TECH].what, 33);
    EXPECT(t[2].shown, MON_TECH);
    mon_secret_project(2, 7);
    EXPECT(t[2].m[MON_PROJECT].what, 7);
    char name[] = "Abcdefghijklmnopqrstuvwxyz";
    mon_colony_founded(2, "Here");
    mon_facility_built(2, name);
    mon_conquer_base(2, "There");
    EXPECT(strcmp(t[2].names[0], "Here"), 0);
    EXPECT(memcmp(t[2].names[1], name, 24), 0);
    EXPECT(strcmp(t[2].names[2], "There"), 0);
    EXPECT(t[2].shown, MON_CONQUER);

    // Enemies: not the natives; the default before is the one destroyed.
    mon_enemy_destroyed(3, 0);
    EXPECT(t[3].m[MON_ENEMY].used, 0);
    t[4].m[MON_ENEMY].used = 1;
    mon_enemy_destroyed(3, 6);
    EXPECT(t[3].m[MON_ENEMY].other, 6);
    EXPECT(t[3].m[MON_ENEMY].what, 6);
    EXPECT(t[3].m[MON_ENEMY].first, 0);

    // Secrets: the record, then the second and third years.
    mon_secrets_of_tech(3);
    EXPECT(t[3].m[MON_SECRETS].what, -1);
    EXPECT(t[3].m[MON_SECRETS].extra, -1);
    turn = 30;
    mon_secrets_of_tech(3);
    EXPECT(t[3].m[MON_SECRETS].what, 2130);
    EXPECT(t[3].m[MON_SECRETS].extra, -1);
    turn = 40;
    mon_secrets_of_tech(3);
    mon_secrets_of_tech(3);
    EXPECT(t[3].m[MON_SECRETS].extra, 2140);
    EXPECT(t[3].m[MON_SECRETS].when, 2120);

    // The wins: always first, the other side noted.
    mon_winning_unify(4, -1);
    EXPECT(t[4].m[MON_UNIFY].first, 1);
    EXPECT(t[4].m[MON_UNIFY].what, -1);
    EXPECT(t[4].shown, MON_UNIFY);
    mon_winning_trans(4, 2);
    EXPECT(t[4].m[MON_TRANS].what, 2);
    EXPECT(t[4].m[MON_TRANS].other, 4);

    // Factions beaten: the first free slot; aliens too, without the window; none past six.
    t[1].m[MON_KILLED].used = 1;
    int before = windows;
    mon_killed_faction(1, 6);
    EXPECT(t[1].m[MON_KILLED + 1].used, 1);
    EXPECT(t[1].m[MON_KILLED + 1].what, 6);
    EXPECT(t[1].shown, MON_KILLED + 1);
    EXPECT(windows, before + 1);
    player = 5;
    mon_killed_faction(5, 2);
    EXPECT(t[5].m[MON_KILLED].used, 1);
    EXPECT(windows, before + 1);
    for (int i = 0; i < 6; i++) t[6].m[MON_KILLED + i].used = 1;
    t[6].shown = 3;
    mon_killed_faction(6, 1);
    EXPECT(t[6].shown, 3);

    // A new game: every record unused, nothing shown, the rest kept.
    mon_clear();
    EXPECT(t[3].m[MON_SECRETS].used, 0);
    EXPECT(t[3].m[MON_SECRETS].extra, 2140);
    EXPECT(t[7].shown, -1);

    if (failures) printf("%d failures\n", failures);
    else printf("ok\n");
    return failures != 0;
}
