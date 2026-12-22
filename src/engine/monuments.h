// The monuments the game keeps of what each faction did first (see monuments.c).
#pragma once

#include <stdint.h>

// The kinds of record; the factions beaten take the six from MON_KILLED.
enum {
    MON_COLONY, MON_TECH, MON_SECRETS, MON_PROTOTYPE, MON_FACILITY, MON_PROJECT, MON_ENEMY, MON_CONQUER, MON_NAVAL, MON_AIR,
    MON_NATIVE, MON_SPACE, MON_PRESERVE, MON_UNIFY, MON_TRANS, MON_KILLED, MON_KINDS_ALL = 21,
};

// One record (the layout monuwin.c's monu_entry gives too).
struct mon_record {
    int32_t when;   // the year
    int32_t extra;  // a secret's third year (-1 for none)
    int32_t what;   // what it is of: a tech, a project, a faction; a secret's second year
    int32_t other;  // the faction that had it before (the faction itself when first)
    int32_t used;
    int32_t first;
    uint8_t pad_18[0x38 - 0x18];
};
_Static_assert(sizeof(struct mon_record) == 0x38, "monument record");

// A faction's table (0x94ca08, one for each of the eight factions).
struct mon_table {
    struct mon_record m[MON_KINDS_ALL];
    int32_t shown;  // 0x498: the kind the window shows (-1 after a new game)
    uint8_t pad_49c[0x4ac - 0x49c];
    char names[3][24];  // 0x4ac: the bases of the colony, facility and conquest records
};
_Static_assert(sizeof(struct mon_table) == 0x4f4, "monument table");

// Whether a faction making record `kind` is the first of all (the factions holding it, other than itself, counted
// into *first and then 0 or 1 written there), and if not, which faction had it before: the last, in faction order,
// of the others holding it as first, else other_default.
int mon_first(const struct mon_table *tables, int faction, int kind, int other_default, int *first);

void mon_clear(void);
void mon_colony_founded(int faction, char *name);
void mon_tech_discovered(int faction, int tech);
void mon_secrets_of_tech(int faction);
void mon_prototype_built(int faction);
void mon_facility_built(int faction, char *name);
void mon_secret_project(int faction, int project);
void mon_enemy_destroyed(int faction, int other);
void mon_conquer_base(int faction, char *name);
void mon_naval_unit_built(int faction);
void mon_air_unit_built(int faction);
void mon_native_life_bred(int faction);
void mon_first_in_space(int faction);
void mon_built_preserve(int faction);
void mon_winning_unify(int faction, int other);
void mon_winning_trans(int faction, int other);
void mon_killed_faction(int faction, int other);
