// The world's own turn (block 0x522000): Planet's growth and native life, which turn_phase runs once a turn before
// any faction moves.
//
// native_life_spawn (0x522180) first lets forest and kelp spread: it tries a number of random squares that shrinks as
// the game goes on (the map's area over turn / 4 + 32), and from each that has forest (kelp at sea) grows it onto the
// best neighbour of the same kind (land or sea) that is neither too low nor dry and high, rocky, a landmark, built on
// or occupied: the drier, the better, less a point for rockiness. Fungus there is cleared. Each faction that saw the
// first square's forest (or sees the whole map) sees the new one; the player is told when it grows by a base of
// theirs that is close or in their territory, and the map is redrawn there. Then native life: every few turns (by
// the native life setting) an Isle of the Deep rises on a random sea square of a large enough sea, or on fungus, with
// mind worms aboard (Locusts of Chiron now and then, in Alien Crossfire), as many as the turn, setting and difficulty
// make (one early in the game), and in Crossfire half the time a Sealurk instead; a spore launcher joins either once
// a faction knows Centauri Psi or the Pre-Sentient Algorithms. Last, a few random fungus squares on land: mind worms
// (or Locusts) attack a faction's unit standing on fungus from an unseen square nearby that no unit guards, unless a
// base of its own is close; an empty fungus square away from bases, without a pod, grows a worm.
//
// fungal_tower_spread (0x522f00) lets each fungal tower spread fungus (to a random neighbour one turn in five, and
// always under itself), clearing what was built there, and gives it its morale.
//
// turn_phase (0x5258c0) runs once a round before any faction moves. Air units out of a base or airbase (and not on a
// carrier) with moves left burn a turn of fuel, or, with none to spare, are damaged (a copter three points a reactor,
// any other to nothing) and lost if that leaves nothing. Then the turn is counted and the year and caption set; the
// sea rises or falls a step when the warming's count reaches its mark (the climate redone, the player told); Planet's
// growth and the fungal towers above; from turn 4 on (by chance on turns 4 to 6) alien factions (or Fungboy's) not yet
// in the game land, with a message and interlude; the Caretakers turn on every faction building the Ascent to
// Transcendence; alien factions are put at war with each other; random events; interlude 1 on turn 75 for a faction
// that knows the tech the game names for it; the Ascent's message once the Voice of Planet stands; territory redone
// every fourth turn.
//
// Quirks kept: in turn_phase, an air unit with fuel to spare ends the whole phase where it is found (the original
// returns from the function: the units below it in the list, the turn's count and everything after are skipped that
// round). The forest's notes go only to factions that saw the first square; the last tries' worm spawned on an
// empty square redraws the square the attack search looked at last (the original's registers left over; ours keeps
// those coordinates, starting from 0, where the original's are whatever its stack held); the native life code after
// the last loop (a third spawn that sends a NetMsg) is never reached, since the loop always runs to its end.
// The square redrawn is the last one growth or the attack search looked at, in or out of the map.
//
// Shadow mode: all three are writers of the whole game (map, units, rand()). Their popups and drawing are held or kept
// quiet in a check (quiet.c). All are called once a turn by the game; the sweep adds made-up settings (native life,
// Crossfire, difficulty, the turn) on a protected copy, and for turn_phase air units out of fuel, the sea's change,
// the Caretakers and alien factions. A late landing (setup_player) names a base from the faction's file and may open
// talks, which use the heap: turn_phase runs the original unchecked when a faction waits to land, and the sweep's
// landings stop at the last test.
//
// Differences from OpenSMACX/Thinker: neither has these bodies; the names are our own.
#include "turn.h"

#include <stdint.h>
#include <string.h>

#include "events.h"
#include "faction.h"
#include "game.h"
#include "map.h"
#include "mapgen.h"
#include "score.h"
#include "setup.h"
#include "shadow.h"
#include "spot.h"
#include "tech.h"
#include "veh.h"

extern struct hook_module turn_module;
#define TURN (&turn_module)

enum {
    MAP_KELP = 0x8000,                // MAP_* on a sea square
    MAP_BUILT = 0x208051,             // what forest won't grow on (base, roads, farm, mine, forest...)
    MAP_CLEARED = 0x28805c,           // what fungus clears
    MAP2_NO_GROWTH = 0x80000002,      // with bit 1 set
    MAP2_NO_GROWTH_2 = 0x80000040,    // with bit 6 set
    STATE_DOUBLE_NATIVES = 0x100000,  // game_state
    RULES_NO_NATIVES = 0x200000,      // game_rules
    VOICE_OF_PLANET = 0x9a6590,       // the secret project's base, -1 for none
    VEH_LIMIT = 0x700,
    TECH_CENTAURI_PSI = 0x3f, TECH_PRE_SENTIENT = 0x19,
    PROTO_MIND_WORMS = 8, PROTO_ISLE = 9, PROTO_SPORE_LAUNCHER = 0xa, PROTO_SEALURK = 0xe, PROTO_LOCUSTS = 0xf,
    PROTO_FUNGAL_TOWER = 0x13,
    S_KELP_PIC = 0x68b4ac, S_KELP = 0x68b4b8, S_FOREST_PIC = 0x68b4c4, S_FOREST = 0x68b4d4,
};

static char *text(uint32_t addr) { return game_at(addr); }
static struct map_tile *tile(int x, int y) { return &(*game_map)[(x >> 1) + y * *game_map_half_width]; }
static int ocean(const struct map_tile *t) { return (t->climate & 0xe0) < 0x60; }
static int in_map(int x, int y) { return y >= 0 && y < *game_map_height && x >= 0 && x < *game_map_width; }
static int wrap(int x) {
    if (*game_map_flat & 1) return x;
    if (x < 0) return x + *game_map_width;
    if (x >= *game_map_width) return x - *game_map_width;
    return x;
}
// A faction's unit or base on the square.
static int occupied(const struct map_tile *t, uint32_t bits) {
    int owner = t->owner_site & 0xf;
    return (t->bits & bits) && owner < 8 && owner >= 0;
}

// ---- Pure parts --------------------------------------------------------------------------------------------------

int growth_score(const struct map_tile *t) {
    int alt = t->climate >> 5;
    if (alt < 2 || (alt > 4 && !(t->climate & 0x18))) return -1;
    if ((t->bits2 & MAP2_NO_GROWTH) == 2 || (t->bits2 & MAP2_NO_GROWTH_2) == 0x40) return -1;
    if ((t->rocky_lock & 0xc0) > 0x40 || (t->bits & MAP_BUILT)) return -1;
    return (3 - (t->climate >> 3 & 3)) * 4 - (t->rocky_lock >> 6);
}

int growth_tries(int turn, int area) { return area / (turn / 4 + 32); }

int natives_early(int turn, int native_life, int difficulty) { return turn < ((3 - native_life) * 10 - difficulty) * 2; }

int natives_count(int turn, int native_life, int difficulty, int doubled, int early) {
    if (early) return 1;
    return (doubled ? 2 : 1) * turn / (((8 - native_life) * 4 - difficulty) * 4) + native_life + 1;
}

// ---- Growth -------------------------------------------------------------------------------------------------------

static void grow(int *last_x, int *last_y) {
    int turn = *game_turn;
    for (int i = 0; i < growth_tries(turn, *game_map_area); i++) {
        int x = game_rnd(*game_map_width), y = game_rnd(*game_map_height);
        x += (y & 1) - (x & 1);
        if (!in_map(x, y)) continue;
        struct map_tile *src = tile(x, y);
        int sea = ocean(src);
        if (!(src->bits & (sea ? MAP_KELP : MAP_FOREST))) continue;
        int best = 0, bx = -1, by = 0;
        for (int d = 0; d < 8; d++) {
            int nx = wrap(x + game_radius_near_x[d]), ny = y + game_radius_near_y[d];
            *last_x = nx, *last_y = ny;
            if (!in_map(nx, ny)) continue;
            struct map_tile *n = tile(nx, ny);
            if (ocean(n) != sea) continue;
            int score = growth_score(n);
            if (score > best) best = score, bx = nx, by = ny;
        }
        if (bx < 0) continue;
        uint32_t grows = sea ? MAP_KELP : MAP_FOREST;
        struct map_tile *n = tile(bx, by);
        if (n->bits & grows) continue;
        n->bits = (n->bits | grows) & ~MAP_FUNGUS;
        for (int f = 1; f < FACTION_COUNT; f++) {
            if (!(game_factions[f].flags & FACTION_FLAG_MAP_REVEALED) && !(src->visibility & 1 << f)) continue;
            if (!(src->bits_seen[f - 1] & grows)) continue;
            n->bits_seen[f - 1] = (n->bits_seen[f - 1] | grows) & ~MAP_FUNGUS;
            if (f != *game_current_faction) continue;
            int b = game_base_find3(x, y, -1, -1, -1, f);
            if (b >= 0 && game_bases[b].faction == f &&
                (*game_base_find_dist <= 3 || game_whose_territory(f, x, y, 0, 0) == f)) {
                int(__attribute__((thiscall)) * focus)(void *, int, int) = (void *)game_map_win_focus;
                if (!focus(game_map_wins[0], x, y)) game_draw_tiles(x, y, 2);
                game_parse_says(0, game_bases[b].name, -1, -1);
                if (sea) game_pop2(text(S_KELP), text(S_KELP_PIC), -1);
                else game_pop2(text(S_FOREST), text(S_FOREST_PIC), -1);
            } else {
                game_draw_tiles(x, y, 2);
            }
        }
    }
}

// ---- Native life -------------------------------------------------------------------------------------------------

static int expansion(void) { return *game_expansion != 0; }
static int spore_tech(void) { return game_tech_achieved[TECH_CENTAURI_PSI] || game_tech_achieved[TECH_PRE_SENTIENT]; }
// A mind worm, or one time in five in Crossfire a swarm of Locusts.
static int worm_proto(void) { return game_rand() % 5 == 0 && expansion() ? PROTO_LOCUSTS : PROTO_MIND_WORMS; }

// Redrawn when the player may see it: their own visible unit, or one they see.
static void draw_new(int veh, int x, int y) {
    struct veh *v = &game_vehs[veh];
    int player = *game_current_faction;
    if ((v->faction == player && (v->flags & 0x440) != 0x440) || (v->visibility & 1 << player)) game_draw_tile(x, y, 2);
}

// An Isle of the Deep (or a Sealurk) with its crew, on a random sea square or fungus.
static void sea_natives(int early) {
    int x = 0, y = 0, tries = 0;
    for (;;) {
        int rx = game_rnd(*game_map_width);
        y = game_rnd(*game_map_height);
        x = rx + (y & 1) - (rx & 1);
        struct map_tile *t = tile(x, y);
        int region = t->region;
        if (++tries >= 1000) return;
        if ((t->bits & MAP_FUNGUS) && (t->climate & 0xe0) >= 0x40) break;
        if ((t->climate & 0xe0) >= 0x60) continue;
        if (occupied(t, MAP_BASE | MAP_UNIT)) continue;
        if ((region & 0x3f) == 0x3f || !(region & 0x3f)) continue;
        if (game_continents[region].tile_count < 0x32) continue;
        break;
    }
    int n = natives_count(*game_turn, *game_native_life, *game_difficulty, *game_state & STATE_DOUBLE_NATIVES, early);
    if (expansion() && (game_time_get_time() & 1)) {
        int v = game_veh_init(PROTO_SEALURK, 0, x, y);
        if (v < 0) return;
        veh_promote(v);
    } else {
        int isle = game_veh_init(PROTO_ISLE, 0, x, y);
        if (isle < 0) return;
        if (n >= game_veh_cargo(isle)) n = game_veh_cargo(isle);
        for (; n > 0; n--) game_veh_sleep(game_veh_init(worm_proto(), 0, x, y));
        veh_promote(isle);
    }
    if (spore_tech()) game_veh_init(PROTO_SPORE_LAUNCHER, 0, x, y);
}

// Worms on land: tries random fungus squares, a few by the setting.
static void land_natives(int ax, int ay) {  // ax, ay: the last square looked at (see the quirks above)
    for (int k = 0; k < *game_native_life * 2 + 2; k++) {
        int rx = game_rnd(*game_map_width), y = game_rnd(*game_map_height);
        int x = rx + (y & 1) - (rx & 1);
        struct map_tile *t = tile(x, y);
        if ((t->climate & 0xe0) < 0x60 || !(t->bits & MAP_FUNGUS)) continue;
        int region = t->region;
        if ((region & 0x3f) == 0x3f || !(region & 0x3f)) continue;
        if (occupied(t, MAP_BASE)) continue;
        int b = game_base_find3(x, y, -1, region, -1, -1);
        int owner = t->owner_site & 0xf;
        if ((t->bits & MAP_UNIT) && owner < 8) {
            // A faction's unit: worms come at it from a land square around it that its faction doesn't see and no unit guards.
            if (owner > 0 && (b < 0 || *game_base_find_dist > 2)) {
                for (int d = 0; d < 16; d++) {
                    ax = wrap(x + game_radius_x[9 + d]), ay = y + game_radius_y[9 + d];
                    if (!in_map(ax, ay)) continue;
                    struct map_tile *n = tile(ax, ay);
                    if (ocean(n)) continue;
                    if (game_factions[owner].flags & FACTION_FLAG_MAP_REVEALED) continue;
                    if (n->visibility & 1 << owner) continue;
                    if (occupied(n, MAP_BASE | MAP_UNIT)) continue;
                    if (zoc_any(ax, ay, 0)) continue;
                    int v = game_veh_init(worm_proto(), 0, ax, ay);
                    if (v >= 0) draw_new(v, ax, ay);
                    break;
                }
            }
            continue;
        }
        if (*game_base_find_dist <= 1 || *game_base_find_dist >= 6) continue;
        if (!(t->bits & MAP_FUNGUS) || (t->climate & 0xe0) < 0x40) continue;
        if (goody_at(x, y)) continue;
        int v = game_veh_init(worm_proto(), 0, x, y);
        if (v >= 0) draw_new(v, ax, ay);
    }
}

void native_life_spawn(void) {
    int last_x = 0, last_y = 0;
    grow(&last_x, &last_y);
    if (*game_rules & RULES_NO_NATIVES) return;
    int early = natives_early(*game_turn, *game_native_life, *game_difficulty);
    if (*(int32_t *)game_at(VOICE_OF_PLANET) != -1 || *game_veh_count >= VEH_LIMIT) return;
    if (*game_turn % ((5 - *game_native_life) * 2) == 0) sea_natives(early);
    land_natives(last_x, last_y);
}

// ---- Fungal towers -----------------------------------------------------------------------------------------------

static void spread(int x, int y) {
    bit_set(x, y, MAP_FUNGUS, 1);
    bit_set(x, y, MAP_CLEARED, 0);
    for (int f = 1; f < FACTION_COUNT; f++) synch_bit(x, y, f);
    game_draw_tile(x, y, 2);
}

void fungal_tower_spread(void) {
    for (int i = *game_veh_count - 1; i >= 0; i--) {
        struct veh *v = &game_vehs[i];
        if (v->proto != PROTO_FUNGAL_TOWER) continue;
        v->state |= 4;
        int x = v->x, y = v->y;
        if (game_rand() % 5 == 0) {
            int d = game_rand() % 8;
            int nx = wrap(x + game_radius_x[d + 1]), ny = y + game_radius_y[d + 1];
            if (in_map(nx, ny)) spread(nx, ny);
        }
        spread(x, y);
        v->morale = (uint8_t)morale_alien(i, 0);
        spot_all(i, 1);
    }
}

// ---- The turn's phase --------------------------------------------------------------------------------------------

enum {
    MAP_AIRBASE = 0x40000,
    TRIAD_AIR_UNITS = 2, CHASSIS_COPTER = 6, PLAN_ONE_HP = 12,
    CLIMATE_RATE = 0x9a67cc, CLIMATE_STEP = 0x9a67d0, CLIMATE_ACC = 0x9a67d4,  // game_climate_shown[0..2]
    INTERLUDE_TECH = 0x9a4d2c,  // the tech that, known on turn 75, shows interlude 1
    FACTION_FLAG_ASCENT_TOLD = 0x2000,
    FACTION_UNSET_105C = 0x105c,  // a faction field that must be 0 for it to arrive late
    TEXT_BUF = 0x9b86a0,
    S_FUNGBOY = 0x68b950, S_CARETAKE = 0x68b978, S_NOTRANSCEND = 0x68b984,
    S_SEARISING = 0x68b5a4, S_SEARISING_PIC = 0x68b594, S_SEAFALLING = 0x68b5c0, S_SEAFALLING_PIC = 0x68b5b0,
    S_ALIENSARRIVE = 0x68b968, S_ALIENSARRIVE_PIC = 0x68b958, S_ASCENT = 0x68b58c, S_ASCENT_PIC = 0x68b57c,
    INTERLUDE_ALIENS = 0x15, INTERLUDE_TURN_75 = 1,
    ASCENT_QUEUED = -FAC_ASCENT,
};

int air_damage(int damage, int reactor, int chassis, int range, int plan) {
    if (range == 1 && chassis == CHASSIS_COPTER) return (uint8_t)(damage + reactor * 3);
    int lost = air_hp(reactor, plan) - damage;
    if (lost < 0) lost = 0;
    else if (lost > 9999) lost = 9999;
    return (uint8_t)(damage + lost);
}

int air_hp(int reactor, int plan) {
    if (plan == PLAN_ONE_HP) return 1;
    if (reactor < 1) reactor = 1;
    else if (reactor > 100) reactor = 100;
    return reactor * 10;
}

int climate_step(int change) { return change > 0 ? 1 : change >= 0 ? 0 : -1; }

int aliens_odds(int turn) {
    switch (turn) {
    case 4: return 4;
    case 5: return 3;
    case 6: return 2;
    default: return turn >= 7;
    }
}

// Air units out of a base or airbase (and not carried) at the turn's start with moves left: a unit with fuel to spare
// burns a turn of it, any other is damaged (a copter by three points a reactor, the rest to nothing) and lost if that
// leaves it nothing. Returns 0 where the original returns from turn_phase at once: when a unit still had fuel, the
// rest of the units and of the phase are skipped (the turn isn't counted).
static int air_fuel(void) {
    for (int i = *game_veh_count - 1; i >= 0; i--) {
        struct veh *v = &game_vehs[i];
        struct unit_proto *p = &game_protos[v->proto];
        struct rules_chassis *c = &game_chassis[p->chassis];
        if (c->triad != TRIAD_AIR_UNITS || !c->range) continue;
        if (veh_speed(i, 0) - v->moves_spent <= 0) continue;
        struct map_tile *t = tile(v->x, v->y);
        if (occupied(t, MAP_BASE)) continue;
        if (t->bits & MAP_AIRBASE) continue;
        if (stack_check(i, 6, 0x80, -1, -1)) continue;
        if (v->movement_turns < c->range - 1) {
            v->movement_turns++;
            return 0;
        }
        v->state |= 4;
        v->damage = (uint8_t)air_damage(v->damage, p->reactor, p->chassis, c->range, p->plan);
        if (air_hp(p->reactor, p->plan) - v->damage <= 0) kill(i);
    }
    return 1;
}

// A faction's file name, upper case, in the game's text buffer.
static char *faction_file(int f) {
    char *buf = text(TEXT_BUF);
    buf[0] = 0;
    strcat(buf, game_faction_defs[f].filename);
    (*game_char_upper)(buf);
    return buf;
}

// Alien factions (and Fungboy's) not yet in the game land, on turns 4 to 7.
static void aliens_arrive(void) {
    int told = 0;
    for (int f = 1; f < FACTION_COUNT; f++) {
        int alien = game_faction_defs[f].rule_flags & RULE_FLAG_ALIEN;
        // The name is read for every faction (the buffer keeps the last); compared only for those not aliens.
        char *name = faction_file(f);
        if (!alien && strcmp(name, text(S_FUNGBOY))) continue;
        struct faction_data *d = &game_factions[f];
        if (*(int32_t *)((char *)d + FACTION_UNSET_105C)) continue;
        if ((d->flags | FACTION_FLAG_MAP_REVEALED) != 0xffffffffu || d->diff_level != -1) continue;
        if (*game_human_factions & 1 << f || *game_factions_alive & 1 << f) continue;
        if (alien) told = 1;
        *game_factions_alive |= (uint8_t)(1 << f);
        setup_player(f, SETUP_LATE_ARRIVAL, 0);
    }
    if (told) {
        game_popp(*game_script_file, text(S_ALIENSARRIVE), 0, text(S_ALIENSARRIVE_PIC), 0);
        game_interlude(INTERLUDE_ALIENS, 0, 1, 0);
    }
}

// The Caretakers (the last faction of theirs in the list) turn on every faction building the Ascent to
// Transcendence that isn't already at war with them.
static void caretakers(void) {
    int care = 0;
    for (int f = 1; f < FACTION_COUNT; f++)
        if (!strcmp(faction_file(f), text(S_CARETAKE))) care = f;
    if (!care) return;
    for (int i = 0; i < *game_base_count; i++) {
        struct base *b = &game_bases[i];
        if (b->queue[0] != ASCENT_QUEUED) continue;
        int f = b->faction;
        if (game_factions[care].diplo_status[f] & TREATY_VENDETTA) continue;
        if (game_factions[f].diplo_status[care] & TREATY_PACT) pact_ends(f, care);
        treaty_on(care, f, TREATY_VENDETTA | 0x8);
        set_treaty(care, f, TREATY_UNK_40, 1);
        game_factions[f].diplo_spoke[care] = *game_turn;
        if (f == *game_current_faction)
            game_x_pops_11(text(S_NOTRANSCEND), 0x100000, game_faction_portraits[care], game_pop_wait);
    }
}

void turn_phase(void) {
    if (!air_fuel()) return;
    *game_terraform_sound_played = 0;
    rankings(1);
    *game_mission_year = game_year(++*game_turn);
    void(__attribute__((thiscall)) * main_caption)(void *) = (void *)game_at(0x46fb10);
    main_caption(game_map_wins[0]);

    // The sea rises or falls a step when the warming's count reaches its mark.
    if (*game_climate_change) {
        int32_t *acc = (int32_t *)game_at(CLIMATE_ACC), step = *(int32_t *)game_at(CLIMATE_STEP);
        *acc += *(int32_t *)game_at(CLIMATE_RATE);
        if (*acc >= step) {
            *acc -= step;
            int dir = climate_step(*game_climate_change);
            *game_climate_change -= dir;
            *game_sea_level += dir;
            world_climate();
            game_draw_map(1);
            if (dir > 0) game_popp(*game_script_file, text(S_SEARISING), 0, text(S_SEARISING_PIC), 0);
            else game_popp(*game_script_file, text(S_SEAFALLING), 0, text(S_SEAFALLING_PIC), 0);
        }
    }

    native_life_spawn();
    fungal_tower_spread();

    int odds = aliens_odds(*game_turn);
    if (odds == 1 || (odds > 1 && game_rand() % odds == 0)) aliens_arrive();
    caretakers();

    // Alien factions keep to their own war with each other.
    for (int i = 1; i < FACTION_COUNT; i++)
        for (int j = 1; j < FACTION_COUNT; j++) {
            if (i == j || !(game_faction_defs[i].rule_flags & RULE_FLAG_ALIEN) ||
                !(game_faction_defs[j].rule_flags & RULE_FLAG_ALIEN))
                continue;
            set_treaty(j, i, 0xc80c0c38, 1);
            game_set_agenda(j, i, 0x2c2d, 1);
            game_factions[i].diplo_spoke[j] = *game_turn;
            game_factions[j].diplo_spoke[i] = *game_turn;
        }

    random_events(0);
    if (*game_turn == 75 && has_tech(*(int32_t *)game_at(INTERLUDE_TECH), *game_current_faction))
        game_interlude(INTERLUDE_TURN_75, 0, 1, 0);

    int cur = *game_current_faction;
    if (ascending(cur) && !(game_factions[cur].flags & FACTION_FLAG_ASCENT_TOLD)) {
        game_factions[cur].flags |= FACTION_FLAG_ASCENT_TOLD;
        struct faction_def *def = &game_faction_defs[cur];
        *game_parse_plural = 0;
        *game_parse_gender = def->leader_female;
        game_parse_says(0, def->leader_title, -1, -1);
        cur = *game_current_faction;
        def = &game_faction_defs[cur];
        *game_parse_plural = 0;
        *game_parse_gender = def->leader_female;
        game_parse_says(1, def->leader_name, -1, -1);
        game_popp(*game_script_file, text(S_ASCENT), 0, text(S_ASCENT_PIC), 0);
    }
    if ((*game_turn & 3) == 1) reset_territory();
    game_do_all_non_input();
}

// ---- Shadow mode -------------------------------------------------------------------------------------------------

SHADOW_WRITER(TURN, void, native_life_spawn, (void), (), hooks_writes_game(&w_), "%s", "")
SHADOW_WRITER(TURN, void, fungal_tower_spread, (void), (), hooks_writes_game(&w_), "%s", "")
SHADOW_WRITER_CHECK(void, turn_phase, (void), (), orig_turn_phase(), hooks_writes_game(&w_), "%s", "")

// Whether a faction waits to land late (aliens_arrive's tests before the landing). Its landing names a base from the
// faction's file and can open first-contact talks, which allocate: a check can't hold it, so a phase that may land
// one, from turn 4 on, runs the original unchecked.
static int landing_waits(void) {
    for (int f = 1; f < FACTION_COUNT; f++) {
        char name[sizeof game_faction_defs[0].filename + 1];
        memcpy(name, game_faction_defs[f].filename, sizeof game_faction_defs[0].filename);
        name[sizeof name - 1] = 0;
        (*game_char_upper)(name);
        if (!(game_faction_defs[f].rule_flags & RULE_FLAG_ALIEN) && strcmp(name, text(S_FUNGBOY))) continue;
        struct faction_data *d = &game_factions[f];
        if (*(int32_t *)((char *)d + FACTION_UNSET_105C)) continue;
        if ((d->flags | FACTION_FLAG_MAP_REVEALED) != 0xffffffffu || d->diff_level != -1) continue;
        if (*game_human_factions & 1 << f || *game_factions_alive & 1 << f) continue;
        return 1;
    }
    return 0;
}

static void shadow_turn_phase(void) {
    if (hooks_nested) return orig_turn_phase();
    if (shadow_bypass()) return turn_phase();
    stats_turn_phase.calls++;
    shadow_tick(TURN);
    if (*game_turn + 1 >= 4 && landing_waits()) return orig_turn_phase();
    check_turn_phase();
}

static uint32_t mix(uint32_t h) {
    h ^= h >> 16, h *= 0x7feb352d, h ^= h >> 15, h *= 0x846ca68b, h ^= h >> 16;
    return h;
}

// One check of turn_phase on the protected copy, the game put where its rarer paths run: the turns around the aliens'
// landing and interlude 1, the sea about to change, air units out of fuel (a few units' designs given air chassis, one
// time in four with fuel left, which ends the phase at once), a faction slot left for a late landing (an alien's, or
// Fungboy's by name), the Caretakers against bases building the Ascent, alien factions at war, the Voice of Planet.
static void phase_case(uint32_t h) {
    static const int32_t turns[] = {3, 4, 5, 6, 74, 99, 100, 8};
    *game_turn = turns[h & 7];
    if (h >> 3 & 1) {
        static const int32_t changes[] = {-2, -1, 1, 2};
        *game_climate_change = changes[h >> 4 & 3];
        *(int32_t *)game_at(CLIMATE_RATE) = 1 + (int32_t)(h >> 6 & 3);
        *(int32_t *)game_at(CLIMATE_STEP) = 4;
        *(int32_t *)game_at(CLIMATE_ACC) = 2 + (int32_t)(h >> 8 & 1);
    }
    if (h >> 9 & 1) {
        int air[CHASSIS_COUNT], n = 0;
        for (int c = 0; c < CHASSIS_COUNT; c++)
            if (game_chassis[c].triad == TRIAD_AIR_UNITS && game_chassis[c].range) air[n++] = c;
        for (int k = 0; k < 8 && n && *game_veh_count; k++) {
            uint32_t r = mix(h + 0x300 + (uint32_t)k);
            int i = (int)(r % (uint32_t)*game_veh_count);
            struct veh *v = &game_vehs[i];
            game_protos[v->proto].chassis = (uint8_t)air[(r >> 12) % (uint32_t)n];
            if (r >> 16 & 1) game_protos[v->proto].plan = PLAN_ONE_HP;
            v->moves_spent = 0;
            v->movement_turns = (uint8_t)((r >> 18 & 3) == 0 ? 0 : 1 + (r >> 20 & 3));
            v->damage = (uint8_t)(r >> 22 & 15);
        }
    }
    if (h >> 10 & 1) {
        int f = 1 + (int)(h >> 11) % 7;
        struct faction_data *d = &game_factions[f];
        // Kept in the game (or human), so every test runs but the landing, which a check can't hold.
        if (h >> 12 & 1) *game_factions_alive |= (uint8_t)(1 << f);
        else *game_human_factions |= (uint8_t)(1 << f), *game_factions_alive &= (uint8_t)~(1 << f);
        d->flags = h >> 14 & 1 ? 0xffffffffu : ~(uint32_t)FACTION_FLAG_MAP_REVEALED;
        d->diff_level = -1;
        *(int32_t *)((char *)d + FACTION_UNSET_105C) = 0;
        if (h >> 15 & 1) game_faction_defs[f].rule_flags |= RULE_FLAG_ALIEN;
        else strcpy(game_faction_defs[f].filename, text(S_FUNGBOY));
    }
    if (h >> 16 & 1) {
        int f = 1 + (int)(h >> 17) % 7;
        strcpy(game_faction_defs[f].filename, text(S_CARETAKE));
        for (int i = 0; i < *game_base_count; i++) {
            uint32_t r = mix(h + 0x500 + (uint32_t)i);
            if (r % 3) continue;
            game_bases[i].queue[0] = ASCENT_QUEUED;
            int g = game_bases[i].faction;
            game_factions[f].diplo_status[g] ^= r >> 4 & 1 ? TREATY_VENDETTA : 0;
            game_factions[g].diplo_status[f] |= r >> 5 & 1 ? TREATY_PACT : 0;
        }
    }
    if (h >> 20 & 1)
        for (int f = 1; f < FACTION_COUNT; f++)
            if (mix(h + 0x700 + (uint32_t)f) & 1) game_faction_defs[f].rule_flags |= RULE_FLAG_ALIEN;
    if (h >> 21 & 1) {
        game_secret_projects[SP_VOICE_OF_PLANET] = 0;
        game_factions[*game_current_faction].flags &= ~(uint32_t)FACTION_FLAG_ASCENT_TOLD;
    }
    if (h >> 22 & 1) *(int32_t *)game_at(INTERLUDE_TECH) = (int32_t)(h >> 23 & 0x3f);
    *game_rand_state() = mix(h + 3);
    if (*game_turn + 1 < 4 || !landing_waits()) check_turn_phase();
}

// Once a turn, on a protected copy: the settings changed (native life, Crossfire, difficulty, doubled natives, the
// turn, early and late, the Voice of Planet), forest and kelp laid on a third of the map and a few fungal towers made,
// and rand() seeded anew for each check.
static unsigned slice;
static void turn_sweep(void) {
    if (!*game_map) return;
    slice++;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    struct hook_writes outer = {.protect_only = 1};
    hooks_writes_game(&outer);
    hooks_writes_begin(&outer);
    for (int k = 0; k < 4; k++) {
        uint32_t h = mix(slice * 4 + (unsigned)k);
        *game_native_life = (int32_t)(h % 3);
        *game_expansion = (int32_t)(h >> 2 & 1);
        *game_difficulty = (int32_t)(h >> 3 & 7) % 6;
        if (h >> 6 & 1) *game_state ^= STATE_DOUBLE_NATIVES;
        if ((h >> 7 & 7) == 0) *game_rules ^= RULES_NO_NATIVES;
        if ((h >> 10 & 7) == 0) *(int32_t *)game_at(VOICE_OF_PLANET) ^= -1;
        static const int32_t turns[] = {0, 3, 7, 10, 24, 60, 150, 400};
        *game_turn = turns[h >> 13 & 7] + (int32_t)(h >> 16 & 3);
        // Forest and kelp on a third of the squares, for growth to spread; fungal towers on land.
        int squares = *game_map_half_width * *game_map_height;
        for (int i = 0; i < squares; i++) {
            struct map_tile *t = &(*game_map)[i];
            if (mix(h ^ (uint32_t)i) % 3) continue;
            uint32_t grows = !ocean(t) ? MAP_FOREST : (t->climate & 0xe0) >= 0x40 ? MAP_KELP : 0;
            t->bits |= grows;
            // Seen there by some factions.
            uint32_t seen = mix(h + (uint32_t)i * 7);
            t->visibility |= (uint8_t)(seen & 0xfe);
            for (int f = 1; f < FACTION_COUNT; f++)
                if (seen >> (8 + f) & 1) t->bits_seen[f - 1] |= grows;
        }
        for (int i = 0, made = 0; i < 200 && made < 6; i++) {
            uint32_t r = mix(h + 100 + (uint32_t)i);
            int y = (int)(r % (uint32_t)*game_map_height), x = (int)((r >> 12) % (uint32_t)*game_map_half_width) * 2 + (y & 1);
            if (ocean(tile(x, y)) || (tile(x, y)->bits & (MAP_BASE | MAP_UNIT))) continue;
            if (game_veh_init(PROTO_FUNGAL_TOWER, 0, x, y) >= 0) made++;
        }
        *game_rand_state() = mix(h + 1);
        check_native_life_spawn();
        *game_rand_state() = mix(h + 2);
        check_fungal_tower_spread();
    }
    for (int k = 0; k < 2; k++) phase_case(mix(slice * 2 + (unsigned)k + 0x51ed));
    hooks_writes_abandon(&outer);
    hooks_sweeping = sweeping;
}

#define PUSH_EBP_MOV_EBP_ESP 0x55, 0x8b, 0xec
static const struct hook turn_hooks[] = {
    HOOK(0x522180, native_life_spawn, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x3c),    // sub esp, 0x3c
    HOOK(0x522f00, fungal_tower_spread, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x0c),  // sub esp, 0x0c
    HOOK(0x5258c0, turn_phase, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x10),           // sub esp, 0x10
};
extern struct hook_module newgame_module;  // setup.c: a new game's head start, seldom called
struct hook_module turn_module = {"turn", turn_hooks, HOOK_COUNT(turn_hooks), turn_sweep, &newgame_module, -1};
