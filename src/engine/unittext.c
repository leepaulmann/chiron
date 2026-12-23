// A unit's description strings: its morale (say_morale, 0x4b3fd0) and its orders (say_orders, 0x4b43e0), which the
// status panel, the base screen's unit under the mouse, the battle report and the Console's activation show, and the
// two front ends that put them into the shared text (game_battle_text): say_morale_2 (0x4b43c0) and say_orders_2
// (0x4b4970). Reimplemented from terranx.exe 2.0's disassembly.
//
// say_morale adds the unit's morale level's name (the native-life form for a basic design with a psi weapon or design
// 15), and for a combat design (plan below 8) a mark when its home base riots and morale is above 0 (unless the faction's
// rule flag 0x8000 is set), then a row of plus signs in brackets: the bonus count 0x8c6b54, which other code reads.
// The count is reckoned for a unit on a base square with morale below 6: a Children's Creche adds one, and a step more
// for each step the faction's morale rating (SE) costs (clamped to -4, and -2 or worse one less), as long as morale and
// the count stay below 6; a Bioenhancement Center adds one for native life (basic designs with a psi weapon, or design
// 15), and its own steps too when there is no creche. A pending morale rating (se_pending) of 2 or 3 adds one more. A
// unit at morale 0 shows "(+)" whatever its count, which is then set to 1. The riot mark is taken off the count at the
// end, and a unit with state bit 0x80 gets one more mark. The original keeps the count in the global from the start
// (it is reset before the base is looked up), so the global's final value is the same here.
//
// say_orders adds, for a unit on automatic orders (state 0x200) that is not on a waypoint route and not part-way along
// a patrol, the automatic order in brackets: a convoy to a base (type 10, label 444 with the base's name as text
// variable 0, through parse_string; nothing when no base is at the second waypoint), type 11 (label 445), a former's
// terraforming job (label 395 + type), or label 395. Then: a unit with state 0x4000 has the pointer at 0x96c9b0 (which
// is order 26's name on land in the orders table) and nothing else; one on a route (state 0x1000200) has label 407 and its waypoints, waypoint_count + 1 of them, joined by
// label 408; any other its order's name on land or at sea (by the altitude of its square), and for a convoy the
// resource and either the home base (on a base square) or the resource's yield in brackets; for a go-to (order & 0x3f
// = 0x18) the destination and, part-way along a patrol, the patrol's further points; for order 0x19 a compass
// direction; for 0x1b and 0x1c a place. The waypoint count is a byte, and the original reads as many waypoints as it
// says, past the four the unit has, as here. Only the go-to test masks the order byte; the others compare all of it.
//
// Shadow checks. Each is a SHADOW_WRITER over the text (from its start to 128, or 512 for the orders, bytes past its
// end) and, for say_morale, the count. say_orders' text variable is set through parse_says, which a check holds and
// compares (quiet.c), so in shadow mode the text that parse_string then fills in is the variable's old value in both
// runs. The game's own calls come from screens a soak seldom draws (the player's units), so the sweep runs each function
// over every unit, with morale levels, orders, automatic types, waypoint counts and state bits set by hand.
#include "unittext.h"

#include <stdio.h>
#include <string.h>

#include "base.h"
#include "dialog.h"
#include "game.h"
#include "map.h"
#include "shadow.h"
#include "veh.h"

enum {
    BONUS_COUNT = 0x8c6b54,     // int: the plus signs say_morale showed
    STATE_4000_TEXT = 0x96c9b0, // char *: what a unit with state 0x4000 shows instead of orders (order 26's land name)
    ORDERS = 0x96c878,          // 0xc each: an order's name on land, at sea, and its key
    RESOURCES = 0x94615c,       // 8 each: a resource's name first
    COMPASS = 0x945d48,         // char *[8]
    S_SPACE = 0x682820, S_OPEN = 0x682e9c, S_CLOSE = 0x682e98, S_COLON = 0x682e94,
    S_RIOT = 0x6874c8, S_PLUS = 0x6874d0, S_MARK = 0x6874d4,
    STATE_MARK = 0x80, STATE_AUTO = 0x200, STATE_LABELLED = 0x4000, STATE_ROUTE = 0x1000000, STATE_PATROL = 0x2000000,
    RULE_FLAG_STEADY = 0x8000,  // faction rule flag: no riot mark
    FAC_BIOENHANCEMENT = 0x23,
    PLAN_NONCOMBAT = 8, PLAN_TERRAFORM = 9,
    AUTO_CONVOY_BASE = 10, AUTO_11 = 11,
    ORDER_GO_TO = 0x18, ORDER_COMPASS = 0x19, ORDER_PLACE_A = 0x1b, ORDER_PLACE_B = 0x1c,
};

static char *text(uint32_t addr) { return (char *)game_at(addr); }
static char *str(char *s) { return game_strings_get(game_strings, s); }
static int32_t *bonus_count(void) { return (int32_t *)game_at(BONUS_COUNT); }

// Native life for the morale names and the Bioenhancement Center: a basic design with a psi weapon, or design 15.
static int lifecycle(int proto) { return proto < 64 && (game_weapons[game_protos[proto].weapon].offense < 0 || proto == 15); }

// The steps a faction's morale rating takes off, as say_morale counts them: clamped to -4, and -2 or worse one less
// (so -4 is -3, -2 is -1); 0 or more above 4 counts as none, as do ratings of 0 and up.
static int rating_steps(int se, int *none) {
    *none = se > 4;
    if (se < -4) se = -4;
    if (se <= -2) se++;
    return se;
}

// The count raised by one for each step the rating takes off, while morale plus the count stays below 6.
static int add_steps(int count, int morale, int faction) {
    int none, steps = rating_steps(game_factions[faction].se[SE_MORALE], &none);
    if (none) return count;
    for (; steps < 0 && morale + count < 6; steps++) count++;
    return count;
}

void say_morale(char *buf, int veh, int faction_vs) {
    int morale = morale_veh(veh, 0, faction_vs);
    const struct veh *V = &game_vehs[veh];
    int faction = V->faction;
    strcat(buf, str(game_morale_names[morale][lifecycle(V->proto)]));
    if (game_protos[V->proto].plan >= PLAN_NONCOMBAT) return;
    int riot = 0;
    int home = V->home_base;
    if (home >= 0 && (game_bases[home].state & BASE_STATE_DRONE_RIOT) && morale > 0 &&
        !(game_faction_defs[faction].rule_flags & RULE_FLAG_STEADY)) {
        strcat(buf, text(S_RIOT));
        riot = 1;
    }
    int32_t *count = bonus_count();
    *count = 0;
    int base = base_at(V->x, V->y);
    if (base >= 0 && morale < 6) {
        const struct base *B = &game_bases[base];
        if (game_has_facility(B, FAC_CHILDREN_CRECHE)) {
            *count = add_steps(*count + 1, morale, faction);
            if (game_has_facility(B, FAC_BIOENHANCEMENT) && lifecycle(V->proto)) ++*count;
        } else if (game_has_facility(B, FAC_BIOENHANCEMENT) && lifecycle(V->proto)) {
            *count = add_steps(*count + 1, morale, faction);
        }
    }
    int pending = game_factions[faction].se_pending[SE_MORALE];
    if (pending == 2 || pending == 3) ++*count;
    if (*count || !morale) {
        if (!*count) *count = 1;
        strcat(buf, text(S_SPACE));
        strcat(buf, text(S_OPEN));
        for (int i = 0; i < *count; i++) strcat(buf, text(S_PLUS));
        strcat(buf, text(S_CLOSE));
    }
    *count -= riot;
    if (V->state & STATE_MARK) strcat(buf, text(S_MARK));
}

void say_morale_2(int veh, int faction_vs) { say_morale(game_battle_text, veh, faction_vs); }

// A waypoint's coordinates, read as the original does: x from the unit's offset 0x14 and y from 0x1c, by index, past
// the unit's four if the count says so.
static int way_x(const struct veh *V, int i) { return ((const int16_t *)((const char *)V + 0x14))[i]; }
static int way_y(const struct veh *V, int i) { return ((const int16_t *)((const char *)V + 0x1c))[i]; }

static int on_patrol_leg(const struct veh *V) {
    return (V->state & (STATE_PATROL | STATE_AUTO)) == (STATE_PATROL | STATE_AUTO) && V->patrol_point < V->waypoint_count;
}

// The automatic order, in brackets with a space after.
static void say_auto(char *buf, const struct veh *V) {
    strcat(buf, text(S_OPEN));
    int type = V->order_auto_type;
    if (type == AUTO_CONVOY_BASE) {
        char label[256] = "", said[256];
        strcat(label, game_label(444));
        int base = base_at(way_x(V, 1), way_y(V, 1));
        if (base >= 0) {
            game_parse_says(0, game_bases[base].name, -1, -1);
            parse_string(label, said);
            strcat(buf, said);
        }
    } else {
        int label = type == AUTO_11                                           ? 445
                    : game_protos[V->proto].plan == PLAN_TERRAFORM && type ? 395 + type
                                                                            : 395;
        strcat(buf, game_label(label));
    }
    strcat(buf, text(S_CLOSE));
    strcat(buf, text(S_SPACE));
}

void say_orders(char *buf, int veh) {
    const struct veh *V = &game_vehs[veh];
    if ((V->state & STATE_AUTO) && (V->state & (STATE_ROUTE | STATE_AUTO)) != (STATE_ROUTE | STATE_AUTO) &&
        !on_patrol_leg(V))
        say_auto(buf, V);
    if (V->state & STATE_LABELLED) {
        strcat(buf, str(*(char **)game_at(STATE_4000_TEXT)));
        return;
    }
    if ((V->state & (STATE_ROUTE | STATE_AUTO)) == (STATE_ROUTE | STATE_AUTO)) {
        strcat(buf, game_label(407));
        strcat(buf, text(S_COLON));
        for (int i = 0; i < V->waypoint_count + 1; i++) {
            game_say_loc(buf, way_x(V, i), way_y(V, i), 0, 2, 0);
            if (i < V->waypoint_count) {
                strcat(buf, text(S_SPACE));
                strcat(buf, game_label(408));
                strcat(buf, text(S_SPACE));
            }
        }
        return;
    }
    const struct map_tile *sq = &(*game_map)[V->y * *game_map_half_width + (V->x >> 1)];
    int sea = (sq->climate & 0xe0) < 0x60;
    strcat(buf, str(*(char **)game_at(ORDERS + 0xc * (uint32_t)(V->order & 0x3f) + 4 * (uint32_t)sea)));
    if (V->order == ORDER_CONVOY) {
        strcat(buf, text(S_SPACE));
        strcat(buf, str(*(char **)game_at(RESOURCES + 8 * (uint32_t)V->order_auto_type)));
        if (base_at(V->x, V->y) >= 0) {
            strcat(buf, text(S_SPACE));
            strcat(buf, game_label(434));
            strcat(buf, text(S_SPACE));
            say_base(buf, V->home_base);
        } else {
            char n[80];
            strcat(buf, text(S_OPEN));
            snprintf(n, sizeof n, "%d", resource_yield(V->order_auto_type, V->faction, V->home_base, V->x, V->y));
            strcat(buf, n);
            strcat(buf, game_label(379));
            strcat(buf, text(S_CLOSE));
            strcat(buf, text(S_SPACE));
        }
    }
    if ((V->order & 0x3f) == ORDER_GO_TO) {
        strcat(buf, text(S_SPACE));
        game_say_loc(buf, way_x(V, 0), way_y(V, 0), 0, on_patrol_leg(V) ? 2 : 1, 0);
        if (on_patrol_leg(V))
            for (int i = 0; i < V->waypoint_count; i++) {
                strcat(buf, text(S_SPACE));
                strcat(buf, game_label(409));
                strcat(buf, text(S_SPACE));
                game_say_loc(buf, way_x(V, 1 + i), way_y(V, 1 + i), 0, 2, 0);
            }
    }
    if (V->order == ORDER_COMPASS) {
        strcat(buf, text(S_SPACE));
        strcat(buf, str(((char **)game_at(COMPASS))[way_x(V, 0)]));
    }
    if (V->order == ORDER_PLACE_A || V->order == ORDER_PLACE_B) {
        strcat(buf, text(S_SPACE));
        game_say_loc(buf, way_x(V, 0), way_y(V, 0), 0, 2, 0);
    }
}

void say_orders_2(int veh) { say_orders(game_battle_text, veh); }

// ---- Shadow checks and the sweep ----------------------------------------------------------------------------

extern struct hook_module unittext_module;
#define UT (&unittext_module)

SHADOW_WRITER(UT, void, say_morale, (char *a, int b, int c), (a, b, c),
              (WRITES(a, strlen(a) + 128), WRITES(bonus_count(), 4)), "%d, %d", b, c)
SHADOW_WRITER(UT, void, say_morale_2, (int a, int b), (a, b),
              (WRITES(game_battle_text, strlen(game_battle_text) + 128), WRITES(bonus_count(), 4)), "%d, %d", a, b)
SHADOW_WRITER(UT, void, say_orders, (char *a, int b), (a, b), WRITES(a, strlen(a) + 512), "%d", b)
SHADOW_WRITER(UT, void, say_orders_2, (int a), (a), WRITES(game_battle_text, strlen(game_battle_text) + 512), "%d", a)

static char sweep_text[4096];

// Every unit a turn: say_morale at its own morale and at a few made up (with a riot at home, the mark bit, and the
// faction's pending morale rating set to each value the original tests), and say_orders with the orders, automatic
// types, waypoint counts and state bits of a slice of the cases. say_orders only for a unit on the map: units set
// aside off it (at -3, -3 or -4, -4, veh_lift and veh_clear) have no square, and the original reads the map at the
// unit's square for its order's name, out of bounds there. The fault went to the game's exception handlers, which
// unwound frames above the sweep (destroying a popup on a game function's stack, freeing to the heap mid-check) and
// left the C runtime's heap corrupted. The game says a unit's orders only for units on the map.
static void unittext_sweep(void) {
    static unsigned slice;
    unsigned s = slice++;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    static char battle_keep[0x400];
    memcpy(battle_keep, game_battle_text, sizeof battle_keep);
    for (int veh = 0; veh < *game_veh_count; veh++) {
        struct veh *V = &game_vehs[veh];
        if (V->proto < 0 || V->faction >= FACTION_COUNT) continue;
        struct veh keep = *V;
        int f = V->faction;
        int32_t pending = game_factions[f].se_pending[SE_MORALE], se = game_factions[f].se[SE_MORALE];
        uint32_t home_state = V->home_base >= 0 ? game_bases[V->home_base].state : 0;
        int placed = on_map(V->x, V->y);

        strcpy(sweep_text, "x");
        check_say_morale(sweep_text, veh, (int)(s % 8));
        if (placed) check_say_orders(sweep_text, veh);
        // The front ends append to the game's shared battle text, which nothing here would otherwise empty: kept
        // growing over the units, it ran past its end into the string table and the objects after it.
        game_battle_text[0] = 0;
        check_say_morale_2(veh, 0);
        game_battle_text[0] = 0;
        if (placed) check_say_orders_2(veh);

        for (int k = 0; k < 4; k++) {
            unsigned r = s * 4 + (unsigned)k + (unsigned)veh;
            V->morale = (uint8_t)(r % 8);
            V->state = keep.state ^ (r & 1 ? STATE_MARK : 0);
            game_factions[f].se_pending[SE_MORALE] = (int32_t)(r % 5);
            game_factions[f].se[SE_MORALE] = (int32_t)(r % 11) - 5;
            if (V->home_base >= 0) game_bases[V->home_base].state = home_state ^ (r & 2 ? BASE_STATE_DRONE_RIOT : 0);
            sweep_text[0] = 0;
            check_say_morale(sweep_text, veh, 0);
        }
        game_factions[f].se_pending[SE_MORALE] = pending;
        game_factions[f].se[SE_MORALE] = se;
        if (V->home_base >= 0) game_bases[V->home_base].state = home_state;

        static const uint32_t states[] = {0,
                                          STATE_AUTO,
                                          STATE_AUTO | STATE_ROUTE,
                                          STATE_AUTO | STATE_PATROL,
                                          STATE_PATROL,
                                          STATE_LABELLED,
                                          STATE_AUTO | STATE_LABELLED};
        static const uint8_t orders[] = {0, 1, 2, ORDER_CONVOY, 4, 5, 6, 0x10, 0x13, ORDER_GO_TO, ORDER_GO_TO | 0x40,
                                         ORDER_COMPASS, 0x1a, ORDER_PLACE_A, ORDER_PLACE_B};
        int n_orders = (int)(sizeof orders / sizeof orders[0]);
        for (int k = 0; k < 3 && placed; k++) {
            unsigned r = s * 3 + (unsigned)k + (unsigned)veh * 7;
            *V = keep;
            V->state = (keep.state & ~(uint32_t)(STATE_AUTO | STATE_ROUTE | STATE_PATROL | STATE_LABELLED)) |
                       states[r % (sizeof states / sizeof states[0])];
            V->order = orders[(r / 7) % (unsigned)n_orders];
            V->order_auto_type = (uint8_t)((r / 3) % 13);
            if (V->order == ORDER_CONVOY) V->order_auto_type %= 4;
            V->waypoint_count = (uint8_t)(r % 4);
            V->patrol_point = (uint8_t)((r / 4) % 4);
            for (int i = 1; i < 4; i++) {
                V->waypoint_x[i] = (int16_t)((V->x + 2 * i) % *game_map_width);
                V->waypoint_y[i] = (int16_t)(V->y % *game_map_height);
            }
            if (V->order == ORDER_COMPASS) V->waypoint_x[0] = (int16_t)(r % 8);
            else if (V->order != keep.order) V->waypoint_x[0] = keep.x, V->waypoint_y0 = keep.y;
            if (r % 5 == 0 && *game_base_count > 0) {  // the second waypoint on a base, for a convoy to it
                const struct base *B = &game_bases[r % (unsigned)*game_base_count];
                V->waypoint_x[1] = B->x, V->waypoint_y[1] = B->y;
            }
            sweep_text[0] = 0;
            check_say_orders(sweep_text, veh);
        }
        *V = keep;
    }
    memcpy(game_battle_text, battle_keep, sizeof battle_keep);
    hooks_sweeping = sweeping;
}

static const struct hook unittext_hooks[] = {
    HOOK(0x4b3fd0, say_morale, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x0c),                    // push ebp; mov ebp, esp; sub esp, 12
    HOOK(0x4b43c0, say_morale_2, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),                  // ...; mov eax, [ebp+12]
    HOOK(0x4b43e0, say_orders, 0x55, 0x8b, 0xec, 0x81, 0xec, 0xf0, 0x00, 0x00, 0x00),  // ...; sub esp, 0xf0
    HOOK(0x4b4970, say_orders_2, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),                  // ...; mov eax, [ebp+8]
};
// The start-up tables (startup.c) are swept with this module: the game calls setup_defaults only at the main menu.
extern struct hook_module startup_module;
struct hook_module unittext_module = {"unittext", unittext_hooks, HOOK_COUNT(unittext_hooks), unittext_sweep, &startup_module, -1};
