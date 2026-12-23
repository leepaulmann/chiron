// The monuments the game keeps of what each faction did first (block 0x476b30-0x477b0f): the record of a colony founded,
// a tech discovered, a secret of the planet learned, a unit type, facility or secret project built, an enemy destroyed,
// a base conquered, a win, a faction beaten. Each faction has a table of 21 records (monuwin.c draws them): kinds 0 to 14
// one each, and six slots for the factions it has beaten. Each function writes its record once (the first time; a
// faction of aliens keeps none), notes whether the faction was the first of all to have it (else which faction had it
// before: the last, in faction order, of those that were first), stamps the year, sets the kind the window shows, and,
// for the player's faction, opens the Monuments window (monument(1), monuwin.c).
//
// Quirks kept: the record's "first" word counts the factions that had it before it is set to 0 or 1; a secret learned
// again stamps its second and third years into the record's `what` and `extra` words; a faction beaten is written for a
// faction of aliens too (only the window is skipped), and an enemy destroyed is not recorded against the natives.
//
// Shadow mode: writers of the faction's table. The window they open allocates from the game's heap, so a check holds
// monument() (quiet.c) and compares the two runs' calls to it; the game's own calls, made inside other functions'
// checks, are held whole by quiet.c as before and checked when they are made after them. The sweep makes up tables of
// what the factions hold, aliens and the player, on a protected copy, and checks each function with each faction.
//
// Differences from OpenSMACX/Thinker: neither has these functions' bodies; mon_tech_discovered (0x476c90) is our name.
#include "monuments.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "game.h"
#include "score.h"
#include "shadow.h"

extern struct hook_module monuments_module;
#define MONUMENTS (&monuments_module)

static struct mon_table *table(int faction) { return (struct mon_table *)game_monuments + faction; }
static int alien(int faction) { return (game_faction_defs[faction].rule_flags & RULE_FLAG_ALIEN) != 0; }

int mon_first(const struct mon_table *tables, int faction, int kind, int other_default, int *first) {
    int count = 0;
    for (int i = 0; i < FACTION_COUNT; i++)
        if (i != faction && tables[i].m[kind].used) count++;
    *first = count;
    if (!count) {
        *first = 1;
        return faction;
    }
    *first = 0;
    int other = other_default;
    for (int i = 0; i < FACTION_COUNT; i++)
        if (i != faction && tables[i].m[kind].used && tables[i].m[kind].first) other = i;
    return other;
}

// The record written: first or not, by whom before, the year.
static struct mon_record *record(int faction, int kind, int other_default, int year) {
    struct mon_record *e = &table(faction)->m[kind];
    int first;
    e->other = mon_first(table(0), faction, kind, other_default, &first);
    e->first = first;
    e->used = 1;
    e->when = year;
    return e;
}

static void shown(int faction, int kind) {
    table(faction)->shown = kind;
    if (faction == *game_current_faction) game_monument(1);
}

// A record of one kind, once, with what it is of (when `what` is set).
static void simple(int faction, int kind, int has_what, int what) {
    int year = game_year(*game_turn);
    if (alien(faction) || table(faction)->m[kind].used) return;
    struct mon_record *e = record(faction, kind, faction, year);
    if (has_what) e->what = what;
    shown(faction, kind);
}

// A record that names a base.
static void named(int faction, int kind, int slot, const char *name) {
    int year = game_year(*game_turn);
    if (alien(faction) || table(faction)->m[kind].used) return;
    record(faction, kind, faction, year);
    strncpy(table(faction)->names[slot], name, sizeof table(faction)->names[slot]);
    shown(faction, kind);
}

void mon_clear(void) {
    for (int f = 0; f < FACTION_COUNT; f++) {
        for (int k = 0; k < MON_KINDS_ALL; k++) table(f)->m[k].used = 0;
        table(f)->shown = -1;
    }
}

void mon_colony_founded(int faction, char *name) { named(faction, MON_COLONY, 0, name); }
void mon_tech_discovered(int faction, int tech) { simple(faction, MON_TECH, 1, tech); }
void mon_prototype_built(int faction) { simple(faction, MON_PROTOTYPE, 0, 0); }
void mon_facility_built(int faction, char *name) { named(faction, MON_FACILITY, 1, name); }
void mon_secret_project(int faction, int project) { simple(faction, MON_PROJECT, 1, project); }
void mon_conquer_base(int faction, char *name) { named(faction, MON_CONQUER, 2, name); }
void mon_naval_unit_built(int faction) { simple(faction, MON_NAVAL, 0, 0); }
void mon_air_unit_built(int faction) { simple(faction, MON_AIR, 0, 0); }
void mon_native_life_bred(int faction) { simple(faction, MON_NATIVE, 0, 0); }
void mon_first_in_space(int faction) { simple(faction, MON_SPACE, 0, 0); }
void mon_built_preserve(int faction) { simple(faction, MON_PRESERVE, 0, 0); }

// The first secret learned makes the record (its other years unset); the next two learned add their years.
void mon_secrets_of_tech(int faction) {
    int year = game_year(*game_turn);
    if (alien(faction)) return;
    struct mon_record *e = &table(faction)->m[MON_SECRETS];
    if (e->used) {
        if (e->what == -1) e->what = year;
        else if (e->extra == -1) e->extra = year;
    } else {
        record(faction, MON_SECRETS, faction, year);
        e->what = -1;
        e->extra = -1;
    }
    shown(faction, MON_SECRETS);
}

// Not against the natives; the faction that had it before defaults to the one destroyed.
void mon_enemy_destroyed(int faction, int other) {
    int year = game_year(*game_turn);
    if (alien(faction) || table(faction)->m[MON_ENEMY].used || !other) return;
    struct mon_record *e = record(faction, MON_ENEMY, other, year);
    e->what = other;
    shown(faction, MON_ENEMY);
}

// The wins: always the first.
static void win(int faction, int kind, int other) {
    int year = game_year(*game_turn);
    struct mon_record *e = &table(faction)->m[kind];
    if (alien(faction) || e->used) return;
    e->when = year;
    e->other = faction;
    e->first = 1;
    e->used = 1;
    e->what = other;
    shown(faction, kind);
}
void mon_winning_unify(int faction, int other) { win(faction, MON_UNIFY, other); }
void mon_winning_trans(int faction, int other) { win(faction, MON_TRANS, other); }

// A faction beaten takes the first free one of the six slots (none when all are taken).
void mon_killed_faction(int faction, int other) {
    int year = game_year(*game_turn);
    int slot = -1;
    for (int i = 0; i < MON_KINDS_ALL - MON_KILLED; i++)
        if (!table(faction)->m[MON_KILLED + i].used && slot == -1) slot = MON_KILLED + i;
    if (slot == -1) return;
    struct mon_record *e = &table(faction)->m[slot];
    e->when = year;
    e->what = other;
    e->first = 1;
    e->used = 1;
    e->other = faction;
    table(faction)->shown = slot;
    if (!alien(faction) && faction == *game_current_faction) game_monument(1);
}

// ---- Shadow mode ----------------------------------------------------------------------------------------------------

#define WRITES_TABLE(f) WRITES(table(f), sizeof(struct mon_table))
SHADOW_WRITER(MONUMENTS, void, mon_clear, (void), (), WRITES(table(0), FACTION_COUNT * sizeof(struct mon_table)), "%s", "")
SHADOW_WRITER(MONUMENTS, void, mon_colony_founded, (int a, char *b), (a, b), WRITES_TABLE(a), "%d, \"%.24s\"", a, b)
SHADOW_WRITER(MONUMENTS, void, mon_tech_discovered, (int a, int b), (a, b), WRITES_TABLE(a), "%d, %d", a, b)
SHADOW_WRITER(MONUMENTS, void, mon_secrets_of_tech, (int a), (a), WRITES_TABLE(a), "%d", a)
SHADOW_WRITER(MONUMENTS, void, mon_prototype_built, (int a), (a), WRITES_TABLE(a), "%d", a)
SHADOW_WRITER(MONUMENTS, void, mon_facility_built, (int a, char *b), (a, b), WRITES_TABLE(a), "%d, \"%.24s\"", a, b)
SHADOW_WRITER(MONUMENTS, void, mon_secret_project, (int a, int b), (a, b), WRITES_TABLE(a), "%d, %d", a, b)
SHADOW_WRITER(MONUMENTS, void, mon_enemy_destroyed, (int a, int b), (a, b), WRITES_TABLE(a), "%d, %d", a, b)
SHADOW_WRITER(MONUMENTS, void, mon_conquer_base, (int a, char *b), (a, b), WRITES_TABLE(a), "%d, \"%.24s\"", a, b)
SHADOW_WRITER(MONUMENTS, void, mon_naval_unit_built, (int a), (a), WRITES_TABLE(a), "%d", a)
SHADOW_WRITER(MONUMENTS, void, mon_air_unit_built, (int a), (a), WRITES_TABLE(a), "%d", a)
SHADOW_WRITER(MONUMENTS, void, mon_native_life_bred, (int a), (a), WRITES_TABLE(a), "%d", a)
SHADOW_WRITER(MONUMENTS, void, mon_first_in_space, (int a), (a), WRITES_TABLE(a), "%d", a)
SHADOW_WRITER(MONUMENTS, void, mon_built_preserve, (int a), (a), WRITES_TABLE(a), "%d", a)
SHADOW_WRITER(MONUMENTS, void, mon_winning_unify, (int a, int b), (a, b), WRITES_TABLE(a), "%d, %d", a, b)
SHADOW_WRITER(MONUMENTS, void, mon_winning_trans, (int a, int b), (a, b), WRITES_TABLE(a), "%d, %d", a, b)
SHADOW_WRITER(MONUMENTS, void, mon_killed_faction, (int a, int b), (a, b), WRITES_TABLE(a), "%d, %d", a, b)

static uint32_t mix(uint32_t h) {
    h ^= h >> 16, h *= 0x7feb352d, h ^= h >> 15, h *= 0x846ca68b, h ^= h >> 16;
    return h;
}

// Made-up tables: which factions hold each record and were first, the secrets' years, the player, an alien faction.
static void make_tables(uint32_t seed) {
    for (int f = 0; f < FACTION_COUNT; f++)
        for (int k = 0; k < MON_KINDS_ALL; k++) {
            uint32_t h = mix(seed * 977 + (uint32_t)f * 31 + (uint32_t)k);
            struct mon_record *e = &table(f)->m[k];
            e->used = (h & 3) == 0;
            e->first = h >> 2 & 1;
            e->what = h >> 3 & 1 ? -1 : (int32_t)(h >> 8 & 0xff);
            e->extra = h >> 4 & 1 ? -1 : (int32_t)(h >> 16 & 0xff);
        }
    *game_current_faction = (int32_t)(seed % FACTION_COUNT);
    for (int f = 0; f < FACTION_COUNT; f++) {
        if (mix(seed + (uint32_t)f) % 5 == 0) game_faction_defs[f].rule_flags ^= RULE_FLAG_ALIEN;
        // A faction with every slot for the beaten taken, now and then.
        if (mix(seed * 3 + (uint32_t)f) % 4 == 0)
            for (int k = MON_KILLED; k < MON_KINDS_ALL; k++) table(f)->m[k].used = 1;
    }
}

static unsigned slice;
static void monuments_sweep(void) {
    if (!*game_map) return;
    slice++;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    struct hook_writes outer = {.protect_only = 1};
    hooks_writes_game(&outer);
    hooks_writes_begin(&outer);
    char name[] = "A base name long enough to fill";
    for (int round = 0; round < 3; round++) {
        make_tables(slice * 3 + (unsigned)round);
        for (int f = 0; f < FACTION_COUNT; f++) {
            int o = (int)(slice + (unsigned)f + (unsigned)round) % FACTION_COUNT;
            check_mon_colony_founded(f, name + round);
            check_mon_tech_discovered(f, (int)(slice % 89));
            check_mon_secrets_of_tech(f);
            check_mon_prototype_built(f);
            check_mon_facility_built(f, name + 2 * round);
            check_mon_secret_project(f, (int)(slice % 64));
            check_mon_enemy_destroyed(f, o);
            check_mon_conquer_base(f, name);
            check_mon_naval_unit_built(f);
            check_mon_air_unit_built(f);
            check_mon_native_life_bred(f);
            check_mon_first_in_space(f);
            check_mon_built_preserve(f);
            check_mon_winning_unify(f, round ? o : -1);
            check_mon_winning_trans(f, round ? o : -1);
            check_mon_killed_faction(f, o);
        }
        // Again on the tables as the calls left them: the records already made, the secrets' later years.
        for (int f = 0; f < FACTION_COUNT; f++) {
            table(f)->m[MON_SECRETS].used = 1;
            check_mon_secrets_of_tech(f);
            check_mon_killed_faction(f, f);
        }
    }
    check_mon_clear();
    hooks_writes_abandon(&outer);
    hooks_sweeping = sweeping;
}

#define PUSH_EBP_MOV_EBP_ESP 0x55, 0x8b, 0xec
// Most start with: push ebp; mov ebp, esp; push ecx; mov eax, [turn]
#define MON_PROLOGUE PUSH_EBP_MOV_EBP_ESP, 0x51, 0xa1, 0xd4, 0x64, 0x9a, 0x00
#define WIN_PROLOGUE PUSH_EBP_MOV_EBP_ESP, 0xa1, 0xd4, 0x64, 0x9a, 0x00
static const struct hook monuments_hooks[] = {
    HOOK(0x476b30, mon_clear, 0xba, 0xa0, 0xce, 0x94, 0x00),  // mov edx, 0x94cea0
    HOOK(0x476b70, mon_colony_founded, MON_PROLOGUE),
    HOOK(0x476c90, mon_tech_discovered, MON_PROLOGUE),
    HOOK(0x476da0, mon_secrets_of_tech, MON_PROLOGUE),
    HOOK(0x476ee0, mon_prototype_built, MON_PROLOGUE),
    HOOK(0x476fe0, mon_facility_built, MON_PROLOGUE),
    HOOK(0x477100, mon_secret_project, MON_PROLOGUE),
    HOOK(0x477210, mon_enemy_destroyed, MON_PROLOGUE),
    HOOK(0x477320, mon_conquer_base, MON_PROLOGUE),
    HOOK(0x477440, mon_naval_unit_built, MON_PROLOGUE),
    HOOK(0x477540, mon_air_unit_built, MON_PROLOGUE),
    HOOK(0x477640, mon_native_life_bred, MON_PROLOGUE),
    HOOK(0x477740, mon_first_in_space, MON_PROLOGUE),
    HOOK(0x477840, mon_built_preserve, MON_PROLOGUE),
    HOOK(0x477940, mon_winning_unify, WIN_PROLOGUE),
    HOOK(0x4779d0, mon_winning_trans, WIN_PROLOGUE),
    HOOK(0x477a60, mon_killed_faction, MON_PROLOGUE),
};
struct hook_module monuments_module = {"monuments", monuments_hooks, HOOK_COUNT(monuments_hooks), monuments_sweep, NULL, -1};
