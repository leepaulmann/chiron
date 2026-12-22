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
// Quirks kept: the forest's notes go only to factions that saw the first square; the last tries' worm spawned on an
// empty square redraws the square the attack search looked at last (the original's registers left over; ours keeps
// those coordinates, starting from 0, where the original's are whatever its stack held); the native life code after
// the last loop (a third spawn that sends a NetMsg) is never reached, since the loop always runs to its end.
// The square redrawn is the last one growth or the attack search looked at, in or out of the map.
//
// Shadow mode: both are writers of the whole game (map, units, rand()). Their popups and drawing are held or kept
// quiet in a check (quiet.c). Both are called once a turn by the game; the sweep adds made-up settings (native life,
// Crossfire, difficulty, the turn) on a protected copy.
//
// Differences from OpenSMACX/Thinker: neither has these bodies; the names are our own.
#include "turn.h"

#include <stdint.h>
#include <string.h>

#include "game.h"
#include "map.h"
#include "shadow.h"
#include "spot.h"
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

// ---- Shadow mode -------------------------------------------------------------------------------------------------

SHADOW_WRITER(TURN, void, native_life_spawn, (void), (), hooks_writes_game(&w_), "%s", "")
SHADOW_WRITER(TURN, void, fungal_tower_spread, (void), (), hooks_writes_game(&w_), "%s", "")

static uint32_t mix(uint32_t h) {
    h ^= h >> 16, h *= 0x7feb352d, h ^= h >> 15, h *= 0x846ca68b, h ^= h >> 16;
    return h;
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
    hooks_writes_abandon(&outer);
    hooks_sweeping = sweeping;
}

#define PUSH_EBP_MOV_EBP_ESP 0x55, 0x8b, 0xec
static const struct hook turn_hooks[] = {
    HOOK(0x522180, native_life_spawn, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x3c),    // sub esp, 0x3c
    HOOK(0x522f00, fungal_tower_spread, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x0c),  // sub esp, 0x0c
};
struct hook_module turn_module = {"turn", turn_hooks, HOOK_COUNT(turn_hooks), turn_sweep, NULL, -1};
