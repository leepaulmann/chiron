// Map queries: coordinates and distances, what a square holds, what lies
// around it, and how regions, coasts and ports connect. Reimplemented from
// terranx.exe 2.0, with behaviour as documented by OpenSMACX (Brendan Casey,
// GPL-3.0-or-later), whose names we use, and checked against the original
// code where the two differ.
//
// Coordinates are signed throughout, as in the original: it halves x with
// an arithmetic shift and does no range checks of its own, so callers keep
// squares on the map.
//
// map_init (0x590ed0), which sizes the map and makes it and the abstract map on the heap, is hooked without a shadow
// check, like a screen's functions (it allocates): tests/scenes/mapinit.scene (the load calls it), the Start Game scenes
// and the soaks check it. map_shutdown (0x590e90) stays the original's.
#include "map.h"

#include <string.h>

#include "../ui/ui.h"
#include "base.h"
#include "game.h"
#include "shadow.h"

static inline int map_flat(void) { return *game_map_flat & 1; }

static inline struct map_tile *tile(int x, int y) { return &(*game_map)[(x >> 1) + y * *game_map_half_width]; }

// Wraps as x86 does; abs(INT_MIN) stays INT_MIN.
static inline int iabs(int v) { return v < 0 ? -v : v; }

static inline int sign(int v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }

// ---- Coordinates and distances ------------------------------------------------

int on_map(int x, int y) { return y >= 0 && y < *game_map_height && x >= 0 && x < *game_map_width; }

// Brings x back onto a map that wraps east to west, from up to one width
// outside it.
int xrange(int x) {
    if (!map_flat()) {
        if (x < 0) x += *game_map_width;
        else if (x >= *game_map_width) x -= *game_map_width;
    }
    return x;
}

// A region number that stands for no real land or sea area.
int bad_reg(int region) { return game_bad_region(region); }

int x_dist(int x1, int x2) {
    int d = iabs(x1 - x2);
    if (!map_flat() && d > *game_map_half_width) d = *game_map_width - d;
    return d;
}

// How many rings of squares out a square at this offset lies: roughly the
// distance, along the diagonal grid the map is drawn on.
int vector_dist_offset(int dx, int dy) {
    int a = iabs(dx), b = iabs(dy);
    int hi = a > b ? a : b, lo = a < b ? a : b;
    return hi - ((((a + b) >> 1) - lo + 1) >> 1);
}

int vector_dist(int x1, int y1, int x2, int y2) { return vector_dist_offset(x_dist(x1, x2), y1 - y2); }

// A random number from 0 to n - 1 from the C runtime's generator, or 0 for
// n of 1 or less without drawing one (0x579770; Thinker's rnd).
int rand_below(int n) {
    if ((int)((uint32_t)n - 1) <= 0) return 0;
    return game_rand() % n;
}

// The index of the offset in the radius table, among its first `range`
// entries, or -1.
int radius_move_offset(int dx, int dy, int range) {
    for (int i = 0; i < range; i++)
        if (dx == game_radius_x[i] && dy == game_radius_y[i]) return i;
    return -1;
}

// The shortest x offset from x1 to x2. Unlike x_dist this wraps on flat
// maps too, and uses half the width rather than the row length.
static int wrapped_dx(int x1, int x2) {
    int dx = x2 - x1, half = *game_map_width / 2;
    if (dx < -half) dx += *game_map_width;
    if (dx > half) dx -= *game_map_width;
    return dx;
}

int radius_move(int x1, int y1, int x2, int y2, int range) {
    return radius_move_offset(wrapped_dx(x1, x2), y2 - y1, range);
}

// The neighbour in the direction of the second square (8 for the square
// itself).
int compass_move(int x1, int y1, int x2, int y2) {
    int sx = sign(wrapped_dx(x1, x2)), sy = sign(y2 - y1);
    for (int i = 0; i < 9; i++)
        if (sx == sign(game_radius_near_x[i]) && sy == sign(game_radius_near_y[i])) return i;
    return -1;
}

// ---- One square ----------------------------------------------------------------

int alt_at(int x, int y) { return tile(x, y)->climate >> 5; }
int alt_detail_at(int x, int y) { return tile(x, y)->contour; }
int region_at(int x, int y) { return tile(x, y)->region; }
uint32_t bit_at(int x, int y) { return tile(x, y)->bits; }
int is_ocean(int x, int y) { return tile(x, y)->climate >> 5 < ALT_SHORE_LINE; }

// The detailed altitude MapWin's terrain drawing gives one corner (0 to 3)
// of a square (0x462190): the square's own (mode 0), its mean with the
// neighbour on that corner's side (odd modes), or the mean of the four
// squares round the corner (even modes, from the game's corner tables at
// 0x685ea0 and 0x685ee0), each square's kept to 79 (the original does not
// keep the square's own in mode 0); mode 2 adds 7 when the corner's second
// square is land and takes 3 when its fourth is. In other modes, when one
// of the three neighbours on the corner's side (the first in mode 1, the
// last in mode 3) is land beside an ocean square, or ocean beside a land
// one, the corner is a coast's: 57 or 67 by corner, mode and side (60 for a
// corner past 3). Off the map it is 0; the answer is kept to 0..79.
enum { CORNER_DX = 0x685ea0, CORNER_DY = 0x685ee0 };
static int keep79(int v) { return v < 0 ? 0 : v > 79 ? 79 : v; }
static int detail_wrap(int x) {
    if (*game_map_flat & 1) return x;
    int w = *game_map_width;
    return x < 0 ? x + w : x >= w ? x - w : x;
}
static int detail_on(int x, int y) { return y >= 0 && y < *game_map_height && x >= 0 && x < *game_map_width; }
static int detail_land(int x, int y) { return (tile(x, y)->climate & 0xe0) >= ALT_SHORE_LINE << 5; }
int alt_get_ocean_detail(int x, int y, int corner, int mode) {
    if (!detail_on(x, y)) return 0;
    const int32_t *dx = game_at(CORNER_DX), *dy = game_at(CORNER_DY);
    int detail;
    if (mode == 0) detail = tile(x, y)->contour;
    else if (mode & 1) {
        int n = (mode + corner * 2 + 3) & 7;
        int nx = detail_wrap(x + game_radius_near_x[n]), ny = y + game_radius_near_y[n];
        int sum = keep79(tile(x, y)->contour);
        if (detail_on(nx, ny)) sum += keep79(tile(nx, ny)->contour);
        detail = sum >> 1;
    } else {
        int sum = 0;
        for (int i = 0; i < 4; i++) {
            int nx = detail_wrap(x + dx[corner * 4 + i]), ny = y + dy[corner * 4 + i];
            if (detail_on(nx, ny)) sum += keep79(tile(nx, ny)->contour);
        }
        detail = sum >> 2;
    }
    if (mode == 2) {
        int nx = detail_wrap(x + dx[corner * 4 + 1]), ny = y + dy[corner * 4 + 1];
        if (detail_on(nx, ny) && detail_land(nx, ny)) detail += 7;
        nx = detail_wrap(x + dx[corner * 4 + 3]), ny = y + dy[corner * 4 + 3];
        if (detail_on(nx, ny) && detail_land(nx, ny)) detail -= 3;
        return keep79(detail);
    }
    int land = detail_land(x, y);
    for (int i = 0; i < 3; i++) {
        int n = (corner * 2 - 4 + i) & 7;
        int nx = detail_wrap(x + game_radius_near_x[n]), ny = y + game_radius_near_y[n];
        if (!detail_on(nx, ny) || detail_land(nx, ny) == land) continue;
        if ((mode == 1 && i == 0) || (mode == 3 && i == 2)) {
            // By the square's side (ocean, land) and mode (1, 3), for each corner.
            static const uint8_t coast[4][4] = {{57, 67, 67, 57}, {67, 67, 57, 57}, {67, 57, 57, 67}, {57, 57, 67, 67}};
            if ((unsigned)corner > 3) return 60;
            return coast[land * 2 + (mode == 3)][corner];
        }
    }
    return keep79(detail);
}

// The faction with a unit, a base or either here, or -1.
static int owner_if(int x, int y, uint32_t what) {
    const struct map_tile *t = tile(x, y);
    if (!(t->bits & what)) return -1;
    int owner = t->owner_site & 0xf;
    return owner < FACTION_COUNT ? owner : -1;
}
int veh_who(int x, int y) { return owner_if(x, y, MAP_UNIT); }
int base_who(int x, int y) { return owner_if(x, y, MAP_BASE); }
int anything_at(int x, int y) { return owner_if(x, y, MAP_BASE | MAP_UNIT); }

uint8_t abstract_at(int x, int y) { return (*game_abstract_map)[(x >> 1) + y * (*game_abstract_width >> 1)]; }

// Whether the faction has seen the square. The shift wraps at 32, as on x86.
int is_known(int x, int y, int faction) {
    if (game_factions[faction].flags & FACTION_FLAG_MAP_REVEALED) return 1;
    return (tile(x, y)->visibility & (uint8_t)(1u << (faction & 31))) != 0;
}

// How poor the square is for growing things: one for arid, one for rocky,
// one for flat and not rainy.
int crappy(int x, int y) {
    const struct map_tile *t = tile(x, y);
    int rain = t->climate & 0x18, rocky = t->rocky_lock & 0xc0;
    int poor = !rain;
    if (rocky == 0x80) poor++;
    if (!rocky && rain < 0x10) poor++;
    return poor;
}

// The altitude the square's contour gives, from 0 (trench) to 6.
int alt_natural(int x, int y) {
    int contour = tile(x, y)->contour - *game_sea_level;
    for (int alt = 6; alt >= 0; alt--)
        if (contour >= game_alt_natural[alt]) return alt;
    return 0;
}

// Elevation in metres, as the map shows it, from -3000 to 3500.
int elev_at(int x, int y) {
    const struct map_tile *t = tile(x, y);
    int contour = t->contour, sea = *game_sea_level;
    int elev = (contour - game_elev_detail[3] - sea) * 50;
    if (contour <= game_elev_detail[t->climate >> 5]) elev += 10;
    else elev += (113 * x + 217 * y + 301 * sea) % 50;
    return elev < -3000 ? -3000 : elev > 3500 ? 3500 : elev;
}

// The rockiness the map generator gives a square: 0 flat, 1 rolling, 2
// rocky. It depends on the altitude and a pattern from the map's seed; the
// poles are always rocky.
int minerals_at(int x, int y) {
    if (!y || y == *game_map_height - 1) return 2;
    int avg = (x + y) / 2, dx = x - avg;
    int v1 = 3 * (dx / 2) + *game_map_seed + 2 * (avg / 2);
    int v2 = (v1 - 2 * (dx & 1) - (avg & 1)) & 3;
    int alt = alt_at(x, y);
    int band = alt < ALT_SHORE_LINE ? ALT_SHORE_LINE - alt - 1 : alt - ALT_SHORE_LINE;
    switch (band) {
    case 0: return v2 == 0 ? 1 : v2 == 2 ? ((v1 & 4) != 0) + 1 : 0;
    case 1: return v2 == 0 ? 0 : v2 == 3 ? 2 : 1;
    case 2: return v2 == 0 ? 0 : v2 == 1 ? 1 : 2;
    case 3: return v2 <= 1 ? 1 : 2;
    default: return ~v2 & 1;
    }
}

// The pattern resources and pods are placed in: the square's position in a
// 4 by 4 block, along the map's two diagonals.
struct diag {
    int avg, dx, cell;
};
static struct diag diag_of(int x, int y) {
    struct diag d = {(x + y) >> 1};
    d.dx = x - d.avg;
    d.cell = (d.avg & 3) + 4 * (d.dx & 3);
    return d;
}
static int diag_pick(struct diag d) { return (-5 * (d.avg >> 2) - 3 * (d.dx >> 2) + *game_map_seed) & 0xf; }

// The square's resource: 0 none, 1 nutrient, 2 mineral, 3 energy. Unmarked
// squares get one from the seed's pattern at sea, and on land too without
// unity scattering. The third argument is unused.
int bonus_at(int x, int y, int unused) {
    const struct map_tile *t = tile(x, y);
    uint32_t bits = t->bits;
    int alt = t->climate >> 5, marked = bits & MAP_RESOURCE;
    if (!marked) {
        if (!*game_map_seed) return 0;
        if (alt >= ALT_SHORE_LINE && !(*game_rules & RULES_NO_UNITY_SCATTERING)) return 0;
    }
    struct diag d = diag_of(x, y);
    if (!marked && d.cell != diag_pick(d)) return 0;
    if (alt < ALT_SHORE_LINE - 1) return 0;
    int kind = alt < ALT_SHORE_LINE ? d.cell % 3 + 1 : (d.cell % 5) & 3;
    if (!kind || (bits & MAP_NUTRIENT_RESOURCE)) {
        if (bits & MAP_ENERGY_RESOURCE) return 3;
        return bits & MAP_MINERAL_RESOURCE ? 2 : 1;
    }
    return kind;
}

// The pod on the square: 0 none, 1 a supply pod, 2 a unity pod.
int goody_at(int x, int y) {
    const struct map_tile *t = tile(x, y);
    uint32_t bits = t->bits;
    if (bits & (MAP_POD_TAKEN | MAP_MONOLITH)) return 0;
    if (*game_rules & RULES_NO_UNITY_SCATTERING) return bits & MAP_UNITY_POD ? 2 : 0;
    if (bits & MAP_SUPPLY_POD) return 1;
    if (!*game_map_seed) return 0;
    struct diag d = diag_of(x, y);
    if (t->climate >> 5 >= ALT_SHORE_LINE && d.cell == diag_pick(d)) return 2;
    return d.cell == ((d.avg / 4 * game_goody_mult[1] + d.dx / 4 * game_goody_mult[0] + *game_map_seed + 8) & 0x1f);
}

// ---- Around a square ---------------------------------------------------------

// The index of the first ocean square among the 8 neighbours, or the 20
// squares of a base's radius, or 0. Callers treat it as true or false.
int is_coast(int x, int y, int base_radius) {
    int n = base_radius ? 21 : 9;
    for (int i = 1; i < n; i++) {
        int xi = xrange(x + game_radius_x[i]), yi = y + game_radius_y[i];
        if (on_map(xi, yi) && is_ocean(xi, yi)) return i;
    }
    return 0;
}

// The first landmark within the radius, nearest squares first, or -1.
int find_landmark(int x, int y, int radius) {
    int n = game_radius_count[radius];
    for (int i = 0; i < n; i++) {
        int xi = xrange(x + game_radius_x[i]), yi = y + game_radius_y[i];
        if (!on_map(xi, yi)) continue;
        for (int l = 0; l < *game_landmark_count; l++)
            if (game_landmarks[l].x == xi && game_landmarks[l].y == yi) return l;
    }
    return -1;
}

// Whether a landmark covers any square within 8.
int near_landmark(int x, int y) {
    for (int i = 0; i < RADIUS_SQUARES; i++) {
        int xi = xrange(x + game_radius_x[i]), yi = y + game_radius_y[i];
        if (on_map(xi, yi) && (tile(xi, yi)->bits2 & MAP2_LANDMARK_CODE)) return 1;
    }
    return 0;
}

// Zone of control: a neighbour holding a faction without a pact with
// `faction`. zoc_any counts bases and units and gives the first such
// faction plus one; zoc_veh counts units and gives the highest.
int zoc_any(int x, int y, int faction) {
    for (int i = 0; i < 8; i++) {
        int xi = xrange(x + game_radius_near_x[i]), yi = y + game_radius_near_y[i];
        if (!on_map(xi, yi)) continue;
        int owner = anything_at(xi, yi);
        if (owner >= 0 && owner != faction && !game_has_treaty(faction, owner, TREATY_PACT)) return owner + 1;
    }
    return 0;
}

int zoc_veh(int x, int y, int faction) {
    int zoc = 0;
    for (int i = 0; i < 8; i++) {
        int xi = xrange(x + game_radius_near_x[i]), yi = y + game_radius_near_y[i];
        if (!on_map(xi, yi)) continue;
        int owner = veh_who(xi, yi);
        if (owner >= 0 && owner != faction && !game_has_treaty(faction, owner, TREATY_PACT) && zoc <= owner + 1)
            zoc = owner + 1;
    }
    return zoc;
}

// ---- The pause --------------------------------------------------------------------------------------------------------

// clock_wait (0x50dd90, the function before sea_coast in the executable): a pause of `ms` milliseconds of timeGetTime
// during which the game's drawing and non-input tasks go on (do_all_draws, then do_non_input, at least once). It is no
// map function, but its neighbours' file holds it. Combat's moves, the Council and the explosions (vehanim.c) call it.
// It is written but not hooked (map_unproven, below): quiet.c's hold stays the only hook.
void clock_wait(int ms) {
    uint32_t start = game_time_get_time();
    do {
        game_do_all_draws();
        ((void (*)(void))(uintptr_t)game_va(0x5fca30))();
    } while (game_time_get_time() - start < (uint32_t)ms);
}

// ---- Regions, coasts and ports -------------------------------------------------

// Whether the shore of `region` touches land region `from`.
int sea_coast(int region, int from) {
    int bit = from & 63;
    return (game_continents[region].sea_coasts[bit / 8] & (1 << (bit & 7))) != 0;
}

// How many land regions have `region` on their shore.
int sea_coasts(int region) {
    int n = 0;
    for (int i = 1; i < 63; i++)
        if (sea_coast(i, region)) n++;
    return n;
}

// For each ocean neighbour of the base, in order; a port's neighbours.
#define FOR_OCEAN_NEIGHBOURS(base, i, xi, yi)                                                       \
    for (int i = 0, bx_ = game_bases[base].x, by_ = game_bases[base].y, xi, yi; i < 8; i++)          \
        if (xi = xrange(bx_ + game_radius_near_x[i]), yi = by_ + game_radius_near_y[i],              \
            on_map(xi, yi) && is_ocean(xi, yi))

// Whether the base is next to the sea of region `sea` (taken modulo 64).
int base_on_sea(int base, int sea) {
    sea &= 63;
    if (sea >= 63) return 0;
    FOR_OCEAN_NEIGHBOURS(base, i, xi, yi) {
        if ((region_at(xi, yi) & 63) == sea) return 1;
    }
    return 0;
}

// The sea region next to the base, or -1. Having found one, the search skips
// the next neighbour or two, so a base on two seas gets the last one it
// reaches. (The original also finds the largest sea's size, then ignores it.)
int base_coast(int base) {
    int region = -1;
    FOR_OCEAN_NEIGHBOURS(base, i, xi, yi) {
        region = region_at(xi, yi);
        i += 2 - (i & 1);
    }
    return region;
}

// Whether the base is in `region`, or next to a sea whose shore touches it.
int port_to_coast(int base, int region) {
    if (region_at(game_bases[base].x, game_bases[base].y) == region) return 1;
    FOR_OCEAN_NEIGHBOURS(base, i, xi, yi) {
        if (sea_coast(region, region_at(xi, yi))) return 1;
        i += 2 - (i & 1);
    }
    return 0;
}

// Whether the two bases are on a common sea.
int port_to_port(int base, int other) {
    int last = -1;
    FOR_OCEAN_NEIGHBOURS(base, i, xi, yi) {
        int region = region_at(xi, yi);
        if (region == last) continue;
        last = region;
        if (base_on_sea(other, region)) return 1;
    }
    return 0;
}

// Whether the base should build transports: it is at sea, or its sea touches
// more than one land region.
int transport_base(int base) {
    int region = base_coast(base);
    if (region < 0) return 0;
    if (is_ocean(game_bases[base].x, game_bases[base].y)) return 1;
    return sea_coasts(region) > 1;
}

// Whether another faction's base is on a sea this base is on.
int naval_base(int base) {
    if (base_coast(base) < 0 || *game_base_count <= 0) return 0;
    for (int i = 0; i < *game_base_count; i++)
        if (game_bases[i].faction != game_bases[base].faction && port_to_port(base, i)) return 1;
    return 0;
}

// ---- Territory, units and sensors ----------------------------------------------

// The faction whose territory the square is, or -1: for none, for the
// natives, and for a faction `faction` hasn't a commlink and
// TREATY_UNK_8000000 with (unless ignore_comm, or the omniscient view). For
// another faction's territory, *base gets the nearest base in the square's
// region.
int whose_territory(int faction, int x, int y, int *base, int ignore_comm) {
    const struct map_tile *t = tile(x, y);
    int owner = t->territory;
    if (owner <= 0) return -1;
    if (owner == faction) return owner;
    const uint32_t known = TREATY_COMMLINK | TREATY_UNK_8000000;
    if (!ignore_comm && !(*game_state & GAME_STATE_OMNISCIENT) && game_has_treaty(faction, owner, known) != known)
        return -1;
    if (base) *base = base_find_3(x, y, -1, t->region, -1, -1);
    return owner;
}

// The nearest base of a faction whose territory the square is, when one of
// the two is human and they aren't at war, or -1.
int base_territory(int faction, int x, int y) {
    int base;
    int owner = whose_territory(faction, x, y, &base, 0);
    if (owner < 0 || owner == faction) return -1;
    if (!game_is_human(faction) && !game_is_human(owner)) return -1;
    if (game_has_treaty(faction, owner, TREATY_VENDETTA)) return -1;
    return base;
}

// Whether the unit can run a supply convoy between its home base and `base`.
int convoy(int veh, int base) {
    int home = game_vehs[veh].home_base;
    if (home < 0 || home == base) return 0;
    int triad = game_veh_triad(veh);
    if (triad == TRIAD_AIR) return 1;
    int region = region_at(game_bases[base].x, game_bases[base].y);
    if (region == region_at(game_bases[home].x, game_bases[home].y) &&
        (region >= LAND_REGION_COUNT) == (triad == TRIAD_SEA))
        return 1;
    if (triad == TRIAD_LAND) return 0;
    return port_to_port(base, home);
}

// Whether the unit could get to the square at all: by land within its
// region, by sea along shores and through ports.
int get_there(int veh, int x, int y) {
    int triad = game_veh_triad(veh);
    if (triad == TRIAD_AIR) return 1;
    int vx = game_vehs[veh].x, vy = game_vehs[veh].y;
    int from = region_at(vx, vy), to = region_at(x, y);
    if (triad == TRIAD_LAND) return from == to;
    int base_from = base_at(vx, vy), base_to = base_at(x, y);
    if (base_to >= 0) return base_from >= 0 ? port_to_port(base_from, base_to) : base_on_sea(base_to, from);
    if (is_ocean(x, y)) return base_from >= 0 ? base_on_sea(base_from, to) : from == to;
    return base_from >= 0 ? port_to_coast(base_from, to) : sea_coast(to, from);
}

// For a square in the faction's territory, the index of the first neighbour
// that is sea or outside it, or of the first neighbour at all when the
// second square's region differs from the first's; otherwise 0. Callers
// treat it as true or false, and pass the same square twice.
int coast_or_border(int x, int y, int x2, int y2, int faction) {
    if (whose_territory(faction, x, y, NULL, 0) != faction) return 0;
    int region2 = region_at(x2, y2);
    for (int i = 1; i < 9; i++) {
        int xi = xrange(x + game_radius_x[i]), yi = y + game_radius_y[i];
        if (!on_map(xi, yi)) continue;
        if (is_ocean(xi, yi) || whose_territory(faction, xi, yi, NULL, 0) != faction || region_at(x, y) != region2)
            return i;
    }
    return 0;
}

// Whether the faction may name a landmark on the square: its own territory,
// or no one's with no other faction's base nearest.
int valid_landmark(int x, int y, int faction) {
    int owner = *game_net_multiplayer ? tile(x, y)->territory : whose_territory(faction, x, y, NULL, 0);
    if (owner == faction) return 1;
    if (owner > 0) return 0;
    int base = base_find(x, y);
    return base < 0 || game_bases[base].faction == faction;
}

// The sensor covering the square: 1 a sensor array on it, 2 the nearest
// base's Geosynchronous Survey Pod (on a square two or none away along each
// axis, as the original checks), or 0.
int is_sensor(int x, int y) {
    if (tile(x, y)->bits & MAP_SENSOR) return 1;
    int base = base_find(x, y);
    if (base == -1) return 0;
    const struct base *b = &game_bases[base];
    int dx = x_dist(x, b->x), dy = iabs(y - b->y);
    if ((dx && dx != 2) || (dy && dy != 2)) return 0;
    return game_has_facility(b, FAC_GEOSYNC_SURVEY_POD) ? 2 : 0;
}

// Whether the faction holds and has seen the first square of the Manifold
// Nexus.
int has_temple(int faction) {
    for (int y = 0; y < *game_map_height; y++)
        for (int x = y & 1; x < *game_map_width; x += 2) {
            const struct map_tile *t = tile(x, y);
            if ((t->bits2 & (MAP2_UNK_80000000 | MAP2_NEXUS)) == MAP2_NEXUS && !(t->bits2 & MAP2_LANDMARK_CODE) &&
                whose_territory(faction, x, y, NULL, 0) == faction &&
                (t->visibility & (uint8_t)(1u << (faction & 31))))
                return 1;
        }
    return 0;
}

// Zone of control for a move: a neighbour, on land if the square is land
// and at sea if it is sea, holding a unit of a faction without a pact that
// the faction can see (or, outside network games, that isn't cloaked).
// Gives that faction plus one, or 0.
int zoc_sea(int x, int y, int faction) {
    int sea = is_ocean(x, y);
    for (int i = 0; i < 8; i++) {
        int xi = xrange(x + game_radius_near_x[i]), yi = y + game_radius_near_y[i];
        if (!on_map(xi, yi)) continue;
        int owner = veh_who(xi, yi);
        if (owner < 0 || owner == faction || is_ocean(xi, yi) != sea || game_has_treaty(faction, owner, TREATY_PACT))
            continue;
        for (int v = game_veh_at(xi, yi); v >= 0; v = game_vehs[v].next_in_stack) {
            const struct veh *u = &game_vehs[v];
            if (u->faction == faction) continue;
            if (u->visibility & (uint8_t)(1u << (faction & 31))) return owner + 1;
            if (!*game_net_multiplayer && !(u->flags & VEH_FLAG_INVISIBLE)) return owner + 1;
        }
    }
    return 0;
}

// zoc_sea, except that a base square has none.
int zoc_move(int x, int y, int faction) {
    if (base_who(x, y) >= 0) return 0;
    return zoc_sea(x, y, faction);
}

// Of the neighbours that would give zone of control (as zoc_sea, without
// looking at the units), the one furthest from the destination; ties go to
// the last. Leaves *zx and *zy alone if there is none.
void quick_zoc(int x, int y, int faction, int dest_x, int dest_y, int *zx, int *zy) {
    int sea = is_ocean(x, y), furthest = -1;
    for (int i = 0; i < 8; i++) {
        int xi = xrange(x + game_radius_near_x[i]), yi = y + game_radius_near_y[i];
        if (!on_map(xi, yi)) continue;
        int owner = veh_who(xi, yi);
        if (owner < 0 || owner == faction || is_ocean(xi, yi) != sea || game_has_treaty(faction, owner, TREATY_PACT))
            continue;
        int d = vector_dist(xi, yi, dest_x, dest_y);
        if (d >= furthest) {
            furthest = d;
            *zx = xi;
            *zy = yi;
        }
    }
}

// ---- Changing squares ------------------------------------------------------------

void temp_set(int x, int y, int temperature) {
    struct map_tile *t = tile(x, y);
    t->climate = (uint8_t)((t->climate & ~7) | (temperature & 7));
}

void climate_set(int x, int y, int rainfall) {
    struct map_tile *t = tile(x, y);
    t->climate = (uint8_t)((t->climate & 0xe7) | (rainfall & 3) << 3);
    t->bits2 |= MAP2_CHANGED;
    *game_draw_state |= DRAW_TERRAIN;
}

void alt_put_detail(int x, int y, int contour) { tile(x, y)->contour = (uint8_t)contour; }

void owner_set(int x, int y, int faction) {
    struct map_tile *t = tile(x, y);
    t->owner_site = (uint8_t)((t->owner_site & 0xf0) | (faction & 0xf));
}

void site_set(int x, int y, int site) {
    struct map_tile *t = tile(x, y);
    t->owner_site = (uint8_t)((t->owner_site & 0xf) | site << 4);
}

void region_set(int x, int y, int region) { tile(x, y)->region = (uint8_t)region; }

void using_set(int x, int y, int faction) {
    struct map_tile *t = tile(x, y);
    t->rocky_lock = (uint8_t)((t->rocky_lock & 0xf8) | (faction & 7));
}

void lock_set(int x, int y, int faction) {
    struct map_tile *t = tile(x, y);
    t->rocky_lock = (uint8_t)((t->rocky_lock & 0xc7) | (faction & 7) << 3);
}

// Locks the square for the faction; returns 1 if another faction holds it.
int lock_map(int x, int y, int faction) {
    int lock = tile(x, y)->rocky_lock >> 3 & 7;
    if (lock != faction) {
        if (lock) return 1;
        lock_set(x, y, faction);
    }
    return 0;
}

void unlock_map(int x, int y, int faction) {
    struct map_tile *t = tile(x, y);
    if ((t->rocky_lock >> 3 & 7) == faction) t->rocky_lock &= 0xc7;
}

void rocky_set(int x, int y, int rocky) {
    struct map_tile *t = tile(x, y);
    t->rocky_lock = (uint8_t)((t->rocky_lock & 0x3f) | rocky << 6);
    t->bits2 |= MAP2_CHANGED;
    *game_draw_state |= DRAW_TERRAIN;
}

void bit_put(int x, int y, uint32_t bits) { tile(x, y)->bits = bits; }

void bit_set(int x, int y, uint32_t bits, int set) {
    struct map_tile *t = tile(x, y);
    if (set) t->bits |= bits;
    else t->bits &= ~bits;
}

void bit2_set(int x, int y, uint32_t bits, int set) {
    struct map_tile *t = tile(x, y);
    if (set) t->bits2 |= bits;
    else t->bits2 &= ~bits;
}

void code_set(int x, int y, int code) {
    struct map_tile *t = tile(x, y);
    t->bits2 = (t->bits2 & ~MAP2_LANDMARK_CODE) | (uint32_t)code << 24;
    *game_draw_state |= DRAW_LANDMARKS;
}

// Records what the faction now sees of the square. As in the original,
// faction n writes the n-th word after bits2, whatever n is.
void synch_bit(int x, int y, int faction) {
    if (!faction) return;
    struct map_tile *t = tile(x, y);
    uint32_t *seen = (uint32_t *)((uint8_t *)t + offsetof(struct map_tile, bits2)) + faction;
    *seen = t->bits;
}

void abstract_set(int x, int y, int region) {
    (*game_abstract_map)[(x >> 1) + y * (*game_abstract_width >> 1)] = (uint8_t)region;
}

// Clears the site of the squares in a base's radius. The third argument is
// unused.
void site_radius(int x, int y, int unused) {
    (void)unused;
    for (int i = 0; i < 21; i++) {
        int xi = xrange(x + game_radius_x[i]), yi = y + game_radius_y[i];
        if (on_map(xi, yi)) tile(xi, yi)->owner_site &= 0xf;
    }
}

// Adds a landmark; returns its index, or -1 if there are already 64. The
// name is copied unbounded, as in the original.
int new_landmark(int x, int y, const char *name) {
    int n = *game_landmark_count;
    if (n >= LANDMARK_COUNT) return -1;
    *game_landmark_count = n + 1;
    game_landmarks[n].x = x;
    game_landmarks[n].y = y;
    strcpy(game_landmarks[n].name, name);
    return n;
}


// Rainfall raised a step (moist after dry, rainy after moist), but no higher
// than rainy (2): climate_set() with one more than the square's, at most 2.
// Nothing in the game calls it (no reference to it is found), so this is
// the original's own and unused, kept in step with it.
void rain_up(int x, int y) {
    int rain = ((tile(x, y)->climate >> 3) & 3) + 1;
    climate_set(x, y, rain > 2 ? 2 : rain);
}

// The marks a landmark left on its square are taken off when the square's
// altitude changes (changed terrain): its flag that it is lit (0x80) is
// cleared, and what its code names (the five tile codes the landmark's
// sequence number picks, a row of 5 in the game's table) are blanked in
// the tables the volcano (0x1, craters), 0x2, mesa-ish and canyon-ish ones
// (0x100, 0x200, 0x800) keep; the sequence is stored inverted, which marks
// the landmark deleted. The map windows then redraw the square.
void delete_landmark(int x, int y) {
    struct map_tile *t = tile(x, y);
    uint32_t old = t->bits2;
    if (!old) return;
    t->bits2 = old & ~0x80u;
    int lm = (int32_t)t->bits2 >> 24;
    if (lm < 0) return;
    const uint8_t *row = (const uint8_t *)game_at(0x685684) + lm * 5;
    static const struct { uint32_t bit; uint32_t table; } tables[] = {
        {0x1, 0x7f65d0}, {0x2, 0x7d3b74}, {0x200, 0x7f655c}, {0x100, 0x7d3a78}, {0x800, 0x7d3a78},
    };
    for (unsigned i = 0; i < sizeof tables / sizeof tables[0]; i++)
        if (old & tables[i].bit)
            for (int k = 0; k < 5; k++) *(uint8_t *)game_at(tables[i].table + row[k]) = 0;
    t->bits2 = (t->bits2 & 0xffffff) | ((uint32_t)(-1 - lm) << 24);
    *(uint32_t *)game_at(0x90d91c) |= 4;
    for (uint32_t at = 0x7d3c3c; at < 0x7d3c5c; at += 4) {
        void *win = *(void **)game_at(at);
        if (*(int32_t *)((uint8_t *)win + 0x1dd74) == 0) continue;
        *(int32_t *)((uint8_t *)win + 8) = 0x98967f;
        game_map_win_clear_alt(win, x, y, 1);
    }
}

// The landmarks' code tables, each 0x71 bytes, and the pristine copies
// fixup_landmarks() makes them over from.
static const struct { uint32_t table, pristine; } landmark_tables[] = {
    {0x7f64e8, 0x6859b0}, {0x7d3a78, 0x685864}, {0x7f655c, 0x68593c}, {0x7d3b74, 0x68577c}, {0x7f65d0, 0x6857f0},
};
enum { LANDMARK_TABLE_SIZE = 0x71 };

// Makes the landmarks' code tables over from their pristine copies, then
// clears again the codes of every deleted landmark (its sequence stored
// inverted) of the two kinds 0x1 and 0x2; unlike delete_landmark(), the
// kinds 0x100, 0x200 and 0x800 get their codes back (0x592940).
void fixup_landmarks(void) {
    for (unsigned i = 0; i < sizeof landmark_tables / sizeof landmark_tables[0]; i++)
        memcpy(game_at(landmark_tables[i].table), game_at(landmark_tables[i].pristine), LANDMARK_TABLE_SIZE);
    for (int y = 0; y < *game_map_height; y++)
        for (int x = y & 1; x < *game_map_width; x += 2) {
            uint32_t b2 = tile(x, y)->bits2;
            if (!b2 || (int32_t)b2 >> 24 >= 0) continue;
            const uint8_t *row = (const uint8_t *)game_at(0x685684) + (-1 - ((int32_t)b2 >> 24)) * 5;
            if (b2 & 0x2)
                for (int k = 0; k < 5; k++) *(uint8_t *)game_at(0x7d3b74 + row[k]) = 0;
            if (b2 & 0x1)
                for (int k = 0; k < 5; k++) *(uint8_t *)game_at(0x7f65d0 + row[k]) = 0;
        }
}

// Marks every square for redrawing (bits2 0x400000); set_dirty also the
// redraw flag 4 (0x592a80, 0x592af0). The originals step one square at a
// time from the map's start, a row's worth of steps a row (half the width,
// rounded up from the row's first x), as here.
static void mark_dirty(void) {
    struct map_tile *t = *game_map;
    for (int y = 0; y < *game_map_height; y++)
        for (int x = y & 1; x < *game_map_width; x += 2) t++->bits2 |= 0x400000;
}
void set_dirty(void) {
    mark_dirty();
    *game_draw_state |= 4;
}
void set_dirty_quiet(void) { mark_dirty(); }

// The site value of the square (world_site), read from the square once
// worked out and stored there; 0 on a base square (0x5797d0).
int site_at(int x, int y, int sea) {
    struct map_tile *t = tile(x, y);
    if (t->bits & 0x1000) return 0;
    int s = t->owner_site >> 4;
    if (s) return s;
    s = world_site(x, y, sea);
    site_set(x, y, s);
    return s;
}

// Removes the first landmark on or next to the square.
void kill_landmark(int x, int y) {
    int l = find_landmark(x, y, 1);
    if (l < 0) return;
    for (int i = l; i < *game_landmark_count - 1; i++) game_landmarks[i] = game_landmarks[i + 1];
    (*game_landmark_count)--;
}

// ---- The whole map ---------------------------------------------------------------

// Marks the squares with units or bases, and their owners, from the unit and
// base lists. Both walk the squares in storage order.
void rebuild_vehicle_bits(void) {
    struct map_tile *t = *game_map;
    for (int y = 0; y < *game_map_height; y++)
        for (int x = y & 1; x < *game_map_width; x += 2, t++) {
            t->bits &= ~MAP_UNIT;
            for (int v = 0; v < *game_veh_count; v++)
                if (game_vehs[v].x == x && game_vehs[v].y == y) {
                    t->bits |= MAP_UNIT;
                    if (!(t->bits & MAP_BASE)) t->owner_site = (uint8_t)((t->owner_site & 0xf0) | (game_vehs[v].faction & 0xf));
                    break;
                }
        }
}

void rebuild_base_bits(void) {
    struct map_tile *t = *game_map;
    for (int y = 0; y < *game_map_height; y++)
        for (int x = y & 1; x < *game_map_width; x += 2, t++) {
            t->bits &= ~MAP_BASE;
            for (int b = 0; b < *game_base_count; b++)
                if (game_bases[b].x == x && game_bases[b].y == y) {
                    t->bits |= MAP_BASE;
                    t->owner_site = (uint8_t)((t->owner_site & 0xf0) | (game_bases[b].faction & 0xf));
                    break;
                }
        }
}

// Works out who owns each square, and recounts each faction's and region's
// territory and the AI's sites from scratch. A square belongs to the
// faction of the nearest base in its region within the territory distance
// (half that at sea); a square of sea next to a base belongs to that base's
// faction whatever the distance. Squares that change hands are marked for
// redrawing. Squares outside every base's radius without a site value get
// one. Pods in someone's territory become sites for its owner's AI; pods
// in no one's become sites for any faction with bases in the region whose
// nearest base is between one and two territory distances away. Either way
// only where the faction has seen the square, unless it is an AI and the
// difficulty is above the fourth level.
static int site_known(int faction, const struct map_tile *t) {
    return (t->visibility & (1 << faction)) || (!(*game_human_factions & (1 << faction)) && *game_difficulty > 3);
}

void reset_territory(void) {
    for (int f = 0; f < FACTION_COUNT; f++)
        for (int r = 0; r < REGION_COUNT; r++) {
            struct faction_data *F = &game_factions[f];
            F->region_territory_tiles[r] = F->region_visible_tiles[r] = 0;
            F->region_good_tiles[r] = F->region_good_base_tiles[r] = 0;
            F->region_best_site[r] = F->region_territory_pods[r] = 0;
        }
    for (int r = 0; r < REGION_COUNT; r++) game_continents[r].best_site = game_continents[r].pods = 0;
    struct map_tile *t = *game_map;
    for (int y = 0; y < *game_map_height; y++)
        for (int x = y & 1; x < *game_map_width; x += 2, t++) {
            int region = t->region;
            for (int f = 1; f < FACTION_COUNT; f++) {
                uint32_t flags = game_factions[f].flags;
                int seen = flags & FACTION_FLAG_UNK_20000000 ? (t->bits & MAP_POD_TAKEN) != 0
                                                             : (flags & FACTION_FLAG_MAP_REVEALED) || (t->visibility & (1 << f));
                if (seen) game_factions[f].region_visible_tiles[region]++;
            }
            int base = base_find_3(x, y, -1, region, -1, -1), owner = -1;
            int ocean = t->climate >> 5 < ALT_SHORE_LINE;
            if (base >= 0) {
                int limit = game_rules_basic->territory_max_dist;
                if (ocean) limit >>= 1;
                if (*game_base_find_dist < limit) owner = game_bases[base].faction;
            }
            if (ocean)
                for (int i = 0; i < 9; i++) {
                    int x2 = x + game_radius_x[i], y2 = y + game_radius_y[i];
                    if (!(*game_map_flat & 1)) {
                        if (x2 < 0) x2 += *game_map_width;
                        else if (x2 >= *game_map_width) x2 -= *game_map_width;
                    }
                    if (y2 < 0 || y2 >= *game_map_height || x2 < 0 || x2 >= *game_map_width) continue;
                    int b = base_at(x2, y2);
                    if (b >= 0) {
                        owner = game_bases[b].faction;
                        break;
                    }
                }
            if (owner != t->territory) {
                t->bits2 |= MAP2_CHANGED;
                *game_draw_state |= DRAW_TERRAIN;
            }
            t->territory = (int8_t)owner;
            if (owner < 0) owner = 0;
            struct faction_data *F = &game_factions[owner];
            F->region_territory_tiles[region]++;
            if ((t->climate & 0x18) && (t->rocky_lock & 0xc0) < 0x80 && !(t->bits & MAP_FUNGUS)) {
                F->region_good_tiles[region]++;
                if (t->bits & MAP_BASE_RADIUS) F->region_good_base_tiles[region]++;
            }
            int site = 0;
            if (!(t->bits & MAP_BASE_RADIUS) && !(site = t->owner_site >> 4)) {
                site = game_world_site(x, y, 0);
                site_set(x, y, site);
            }
            struct continent *c = &game_continents[region];
            if (site > c->best_site) c->best_site = site;
            if (owner && site > F->region_best_site[region]) F->region_best_site[region] = (uint8_t)site;
            if (!goody_at(x, y)) continue;
            c->pods++;
            F->region_territory_pods[region]++;
            if (owner) {
                if (site_known(owner, t)) game_add_site(owner, 3, 1, x, y);
                continue;
            }
            for (int f = 1; f < FACTION_COUNT; f++) {
                if (!game_factions[f].region_total_bases[region] || !site_known(f, t) || game_at_site(f, 3, x, y)) continue;
                if (base_find_3(x, y, f, region, -1, -1) < 0) continue;
                int d = *game_base_find_dist, limit = game_rules_basic->territory_max_dist;
                if (d >= limit && d <= 2 * limit) game_add_site(f, 3, 1, x, y);
            }
        }
}

// How good a square is for a new base, from 1 to 15, or 0 where none may
// go; `sea` asks for a sea base. Bases already near count against it
// (twice over when the square is the wrong kind for the base), and so does
// rocky ground. Resources, landmarks, pods, farmland, sea within reach of
// a large body of water and rivers count for it, the square itself less
// or against. Late in the game (after turn 150) fungus in the radius
// counts against it as well.
//
// The original keeps a pointer to the last square of the radius it looked
// at (the outermost on the map), and adds 4 if that square, not the base's
// own, has bits 0x4000 or 0x40000000 set; this is kept.
int world_site(int x, int y, int sea) {
    int near = 0;  // bases in the outer ring, the nearest four doubly so
    for (int i = 21; i < 49; i++) {
        int x2 = xrange(x + game_radius_x[i]), y2 = y + game_radius_y[i];
        if (!on_map(x2, y2)) continue;
        const struct map_tile *t = tile(x2, y2);
        if (!(t->bits & MAP_BASE)) continue;
        near++;
        if (i - 21 >= 4) continue;
        near++;
        if ((tile(x, y)->climate & 0xe0) < 0x60 && (t->climate & 0xe0) < 0x60) near += 2;
    }
    int score = 0, farms = 0, forest = 0, fungus = 0, rocky = 0, big_sea = 0, rivers = 0, deep = 0, ocean = 0;
    const struct map_tile *last = NULL;
    for (int i = 0; i < 21; i++) {
        int x2 = xrange(x + game_radius_x[i]), y2 = y + game_radius_y[i];
        if (!on_map(x2, y2)) continue;
        const struct map_tile *t = last = tile(x2, y2);
        int alt = t->climate & 0xe0;
        if (alt < 0x60) {
            ocean++;
            if (alt < 0x40) deep++;
            if (i < 9 && game_continents[t->region].tile_count >= 50) big_sea = 1;
            if (!i) continue;
            if (bonus_at(x2, y2, 1) && !((t->bits & MAP_FUNGUS) && alt >= 0x40)) score++;
            continue;
        }
        int rock = t->rocky_lock >> 6;
        if (rock && i && rock > 1) rocky++;
        if (!(t->bits & MAP_FUNGUS)) {
            if (bonus_at(x2, y2, 1)) score += i ? 2 : -1;
            int32_t lm = (int32_t)t->bits2, code = (int32_t)(t->bits2 & MAP2_LANDMARK_CODE);
            if ((lm & 0x80000002) == 2 && code < 0x9000000) score += i ? 1 : -1;  // volcano
            if ((lm & 0x80000001) == 1 && code < 0x9000000) score += i ? 2 : -1;  // crater
            if ((lm & 0x80000008) == 8) score += i ? 1 : -3;                      // uranium flats
            if ((lm & 0x80000004) == 4 && alt >= 0x60) score += 2;               // jungle
            if (i && goody_at(x2, y2)) score++;
        }
        int wet = t->climate >> 3 & 3;  // the original also totals this, and never uses it
        int elev = (t->climate >> 5) - 2;
        if (elev < 0) elev = 0;
        if (rock == 2 || (t->bits2 & 0x80000002) == 2) wet = 0;
        uint32_t bits = t->bits;
        int fung = bits & MAP_FUNGUS;
        if (fung) fungus++;
        if (bits & MAP_BASE_RADIUS) continue;
        if (bits & (MAP_FOREST | MAP_MONOLITH)) {
            forest += i ? 1 : -1;
            if ((bits & MAP_MONOLITH) && !(bits & MAP_FOREST) && (wet > 1 || elev > 1)) forest += i ? 1 : -2;
        } else if (wet && rock == 1) {
            if (elev && !fung) {
                forest += i ? 1 : -1;
            } else {
                farms += i ? 1 : -1;
                if (wet > 1 && !fung) farms += i ? 1 : -1;
            }
        }
        if (bits & MAP_RIVER) rivers++;
    }
    int v = score + rivers / 4;
    if (big_sea) v += sea ? -2 : 4;
    if (last->bits & (MAP_UNK_4000 | MAP_UNK_40000000)) v += 4;
    if (sea) v += deep / 2 + (ocean - big_sea) / 2;
    else v -= deep / 2 + (ocean - big_sea) / 2;
    v += (forest * 3 + 6) / 4 + (farms + 1) / 3;
    if (*game_turn > 150) v -= fungus / 3;
    const struct map_tile *t = tile(x, y);
    int alt = t->climate & 0xe0, wrong = (alt < 0x60) != sea;
    v -= rocky / 4 + (wrong + 1) * near;
    if (((t->bits & MAP_FUNGUS) && alt >= 0x40) || (t->bits & MAP_MONOLITH)) return 0;
    if ((t->rocky_lock & 0xc0) > 0x40 && alt >= 0x60) return 0;
    if (wrong && near >= 4) return 0;
    return v < 1 ? 1 : v > 15 ? 15 : v;
}

// ---- Hooks and shadow checks ------------------------------------------------

// Functions that read squares or bases start the sweep; the others can be
// called while a map is being loaded or made, so they don't.
extern struct hook_module map_module, mapgen_module;
#define MAP (&map_module)
#define PURE NULL

SHADOW2(PURE, int, on_map, int, int)
SHADOW1(PURE, int, xrange, int)
SHADOW1(PURE, int, bad_reg, int)
SHADOW2(PURE, int, x_dist, int, int)
SHADOW2(PURE, int, vector_dist_offset, int, int)
SHADOW4(PURE, int, vector_dist, int, int, int, int)
SHADOW3(PURE, int, radius_move_offset, int, int, int)
SHADOW5(PURE, int, radius_move, int, int, int, int, int)
SHADOW4(PURE, int, compass_move, int, int, int, int)
SHADOW2(MAP, int, alt_at, int, int)
SHADOW2(MAP, int, alt_detail_at, int, int)
SHADOW4(MAP, int, alt_get_ocean_detail, int, int, int, int)
SHADOW2(MAP, int, region_at, int, int)
SHADOW2(MAP, uint32_t, bit_at, int, int)
SHADOW2(MAP, int, is_ocean, int, int)
SHADOW2(MAP, int, veh_who, int, int)
SHADOW2(MAP, int, base_who, int, int)
SHADOW2(MAP, int, anything_at, int, int)
SHADOW2(MAP, uint8_t, abstract_at, int, int)
SHADOW3(MAP, int, is_known, int, int, int)
SHADOW2(MAP, int, crappy, int, int)
SHADOW2(MAP, int, alt_natural, int, int)
SHADOW2(MAP, int, elev_at, int, int)
SHADOW2(MAP, int, minerals_at, int, int)
SHADOW3(MAP, int, bonus_at, int, int, int)
SHADOW2(MAP, int, goody_at, int, int)
SHADOW3(MAP, int, world_site, int, int, int)
SHADOW3(MAP, int, is_coast, int, int, int)
SHADOW3(MAP, int, find_landmark, int, int, int)
SHADOW2(MAP, int, near_landmark, int, int)
SHADOW3(MAP, int, zoc_any, int, int, int)
SHADOW3(MAP, int, zoc_veh, int, int, int)
SHADOW2(PURE, int, sea_coast, int, int)
SHADOW1(PURE, int, sea_coasts, int)
SHADOW2(MAP, int, base_on_sea, int, int)
SHADOW1(MAP, int, base_coast, int)
SHADOW2(MAP, int, port_to_coast, int, int)
SHADOW2(MAP, int, port_to_port, int, int)
SHADOW1(MAP, int, transport_base, int)
SHADOW1(MAP, int, naval_base, int)
SHADOW_WRITER(MAP, int, whose_territory, (int a, int b, int c, int *d, int e), (a, b, c, d, e), if (d) WRITES(d, sizeof(*d)),
              "%d, %d, %d, %p, %d", a, b, c, (void *)d, e)
SHADOW3(MAP, int, base_territory, int, int, int)
SHADOW2(MAP, int, convoy, int, int)
SHADOW3(MAP, int, get_there, int, int, int)
SHADOW5(MAP, int, coast_or_border, int, int, int, int, int)
SHADOW3(MAP, int, valid_landmark, int, int, int)
SHADOW2(MAP, int, is_sensor, int, int)
SHADOW1(MAP, int, has_temple, int)
SHADOW3(MAP, int, zoc_sea, int, int, int)
SHADOW3(MAP, int, zoc_move, int, int, int)
SHADOW_WRITER(MAP, void, quick_zoc, (int a, int b, int c, int d, int e, int *f, int *g), (a, b, c, d, e, f, g),
              WRITES(f, sizeof(*f)); WRITES(g, sizeof(*g)), "%d, %d, %d, %d, %d", a, b, c, d, e)

// Setters write their square, and some the redraw flags.
#define WRITES_SQUARE(x, y) WRITES(tile(x, y), sizeof(struct map_tile))
#define WRITES_SQUARE_DRAW(x, y) WRITES_SQUARE(x, y); WRITES(game_draw_state, sizeof(*game_draw_state))
#define SET3(ret, name, t3, writes) SHADOW_WRITER(MAP, ret, name, (int a, int b, t3 c), (a, b, c), writes, "%d, %d, %d", a, b, (int)c)
#define SET4(name, t3) \
    SHADOW_WRITER(MAP, void, name, (int a, int b, t3 c, int d), (a, b, c, d), WRITES_SQUARE(a, b), "%d, %d, 0x%x, %d", a, b, (unsigned)c, d)
SET3(void, temp_set, int, WRITES_SQUARE(a, b))
SET3(void, climate_set, int, WRITES_SQUARE_DRAW(a, b))
SHADOW_WRITER(MAP, void, rain_up, (int a, int b), (a, b), WRITES_SQUARE_DRAW(a, b), "%d, %d", a, b)
// The tables of the landmarks' codes and the windows' flags are the game's.
SHADOW_WRITER(MAP, void, delete_landmark, (int a, int b), (a, b), hooks_writes_game(&w_); WRITES_SQUARE_DRAW(a, b), "%d, %d", a, b)
SET3(void, alt_put_detail, int, WRITES_SQUARE(a, b))
// fixup_landmarks writes the five code tables; set_dirty the map and the
// redraw flags; site_at its square; rand_below the generator's state.
static void writes_landmark_tables(struct hook_writes *w) {
    for (unsigned i = 0; i < sizeof landmark_tables / sizeof landmark_tables[0]; i++)
        hooks_writes_add(w, game_at(landmark_tables[i].table), LANDMARK_TABLE_SIZE);
}
#define WRITES_ALL_SQUARES WRITES(*game_map, (size_t)*game_map_half_width * *game_map_height * sizeof(struct map_tile))
// The game calls these three while it sets a game up, before the path finder's tables are made: their calls don't
// start the module's sweep (whose mapgen part runs the path finder), as other calls do.
#define ENTRY_NO_SWEEP(name)                       \
    static void shadow_##name(void) {              \
        if (hooks_nested) SHADOW_TAIL_void(orig_##name()); \
        if (shadow_bypass()) SHADOW_TAIL_void(name());     \
        stats_##name.calls++;                      \
        check_##name();                            \
    }
SHADOW_WRITER_CHECK(void, fixup_landmarks, (void), (), orig_fixup_landmarks(), writes_landmark_tables(&w_), "%s", "")
SHADOW_WRITER_CHECK(void, set_dirty, (void), (), orig_set_dirty(), (WRITES_ALL_SQUARES, WRITES(game_draw_state, 4)),
                    "%s", "")
SHADOW_WRITER_CHECK(void, set_dirty_quiet, (void), (), orig_set_dirty_quiet(), WRITES_ALL_SQUARES, "%s", "")
ENTRY_NO_SWEEP(fixup_landmarks)
ENTRY_NO_SWEEP(set_dirty)
ENTRY_NO_SWEEP(set_dirty_quiet)
SET3(int, site_at, int, WRITES_SQUARE(a, b))
SHADOW_WRITER(MAP, int, rand_below, (int a), (a), WRITES(game_rand_state(), 4), "%d", a)
SET3(void, owner_set, int, WRITES_SQUARE(a, b))
SET3(void, site_set, int, WRITES_SQUARE(a, b))
SET3(void, region_set, int, WRITES_SQUARE(a, b))
SET3(void, using_set, int, WRITES_SQUARE(a, b))
SET3(void, lock_set, int, WRITES_SQUARE(a, b))
SET3(int, lock_map, int, WRITES_SQUARE(a, b))
SET3(void, unlock_map, int, WRITES_SQUARE(a, b))
SET3(void, rocky_set, int, WRITES_SQUARE_DRAW(a, b))
SET3(void, bit_put, uint32_t, WRITES_SQUARE(a, b))
SET4(bit_set, uint32_t)
SET4(bit2_set, uint32_t)
SET3(void, code_set, int, WRITES_SQUARE_DRAW(a, b))
SET3(void, synch_bit, int, if (c) WRITES((uint32_t *)((uint8_t *)tile(a, b) + offsetof(struct map_tile, bits2)) + c, 4))
SET3(void, abstract_set, int, WRITES(&(*game_abstract_map)[(a >> 1) + b * (*game_abstract_width >> 1)], 1))

// Functions that may write anywhere on the map, or the landmarks.
static size_t map_bytes(void) { return (size_t)*game_map_half_width * *game_map_height * sizeof(struct map_tile); }
#define WRITES_MAP WRITES(*game_map, map_bytes())
#define WRITES_LANDMARKS \
    WRITES(game_landmark_count, sizeof(*game_landmark_count)); WRITES(game_landmarks, LANDMARK_COUNT * sizeof(struct landmark))
SET3(void, site_radius, int, WRITES_MAP)
SHADOW_WRITER(MAP, int, new_landmark, (int a, int b, const char *c), (a, b, c), WRITES_LANDMARKS, "%d, %d, \"%s\"", a, b, c)
SHADOW_WRITER(MAP, void, kill_landmark, (int a, int b), (a, b), WRITES_LANDMARKS, "%d, %d", a, b)
SHADOW_WRITER(MAP, void, rebuild_vehicle_bits, (void), (), WRITES_MAP, "%s", "")
SHADOW_WRITER(MAP, void, reset_territory, (void), (), (hooks_writes_game(&w_), WRITES_MAP), "%s", "")
SHADOW_WRITER(MAP, void, rebuild_base_bits, (void), (), WRITES_MAP, "%s", "")

// Input sweeps, run once a turn in shadow mode. Squares are the map's own
// (x + y even), as the originals don't check; functions that look around a square reach
// past the edges by themselves. The slowest sweeps take a different share
// of the squares or bases each turn.
static int slice;  // changes every sweep

static void sweep_pure(void) {
    int w = *game_map_width, h = *game_map_height;
    for (int y = -2; y < h + 2; y++)
        for (int x = -2; x < w + 2; x++) check_on_map(x, y);
    for (int x = -w - 2; x <= 2 * w + 2; x++) check_xrange(x);
    for (int r = -300; r <= 300; r++) check_bad_reg(r);
    for (int a = -2; a < w + 2; a++)
        for (int b = -2; b < w + 2; b++) check_x_dist(a, b);
    for (int dx = -40; dx <= 40; dx++)
        for (int dy = -40; dy <= 40; dy++) check_vector_dist_offset(dx, dy);
    for (int x1 = 0; x1 < w; x1 += 3)
        for (int x2 = 0; x2 < w; x2++)
            for (int dy = -9; dy <= 9; dy += 3) check_vector_dist(x1, 20, x2, 20 + dy);
    static const int ranges[] = {0, 1, 9, 21, 25, 49, RADIUS_SQUARES};
    for (int dx = -17; dx <= 17; dx++)
        for (int dy = -17; dy <= 17; dy++)
            for (size_t r = 0; r < sizeof(ranges) / sizeof(ranges[0]); r++) check_radius_move_offset(dx, dy, ranges[r]);
    const int xs[] = {0, 1, 2, w / 2, w - 2, w - 1};
    for (size_t i = 0; i < sizeof(xs) / sizeof(xs[0]); i++)
        for (int x2 = -1; x2 <= w; x2++)
            for (int dy = -4; dy <= 4; dy++) {
                check_radius_move(xs[i], 10, x2, 10 + dy, 49);
                check_compass_move(xs[i], 10, x2, 10 + dy);
            }
    for (int r = 0; r < REGION_COUNT; r++)
        for (int from = 0; from < 256; from++) check_sea_coast(r, from);
    for (int r = 0; r < 256; r++) check_sea_coasts(r);
}

static void sweep_squares(void) {
    int w = *game_map_width, h = *game_map_height;
    for (int y = 0; y < h; y++)
        for (int x = y & 1; x < w; x += 2) {
            check_alt_at(x, y);
            check_alt_detail_at(x, y);
            check_region_at(x, y);
            check_bit_at(x, y);
            check_is_ocean(x, y);
            check_veh_who(x, y);
            check_base_who(x, y);
            check_anything_at(x, y);
            check_crappy(x, y);
            check_alt_natural(x, y);
            check_elev_at(x, y);
            check_minerals_at(x, y);
            check_bonus_at(x, y, 0);
            check_goody_at(x, y);
            check_world_site(x, y, 0);
            check_world_site(x, y, 1);
            if ((x + y + slice) % 16 == 0) {  // the other side of turn 150
                int turn = *game_turn;
                *game_turn = turn > 150 ? 0 : 151;
                check_world_site(x, y, 0);
                *game_turn = turn;
            }
            check_is_coast(x, y, 0);
            check_is_coast(x, y, 1);
            for (int f = 0; f < FACTION_COUNT; f++) {
                check_is_known(x, y, f);
                check_zoc_any(x, y, f);
                check_zoc_veh(x, y, f);
            }
            int n = x + y * w;
            if ((n + slice) % 4 == 0)
                for (int corner = 0; corner <= 4; corner++)
                    for (int mode = 0; mode <= 4; mode++) check_alt_get_ocean_detail(x, y, corner, mode);
            if ((n + slice) % 8 == 0) {
                check_near_landmark(x, y);
                for (int r = 0; r <= 2; r++) check_find_landmark(x, y, r);
            }
            if ((n + slice) % 64 == 0) check_find_landmark(x, y, 8);
        }
    for (int mode = 0; mode <= 3; mode++) check_alt_get_ocean_detail(-1, 0, 0, mode), check_alt_get_ocean_detail(w, h - 1, 1, mode);
    if (*game_abstract_map)
        for (int y = 0; y < *game_abstract_height; y++)
            for (int x = 0; x < *game_abstract_width; x++) check_abstract_at(x, y);
}

static void sweep_bases(void) {
    int n = *game_base_count;
    for (int b = 0; b < n; b++) {
        check_base_coast(b);
        check_transport_base(b);
        if ((b + slice) % 4 == 0) check_naval_base(b);
        for (int r = 0; r < REGION_COUNT; r++) {
            check_base_on_sea(b, r);
            check_port_to_coast(b, r);
        }
        for (int o = 0; o < n; o++)
            if ((b + o + slice) % 4 == 0) check_port_to_port(b, o);
    }
}

// Units, territory and sensors, on every square for every faction; the
// costlier checks on a share of the squares each turn.
static void sweep_territory(void) {
    int w = *game_map_width, h = *game_map_height;
    for (int y = 0; y < h; y++)
        for (int x = y & 1; x < w; x += 2) {
            int n = x + y * w, base, zx = -1, zy = -1;
            check_is_sensor(x, y);
            for (int f = 0; f < FACTION_COUNT; f++) {
                check_zoc_sea(x, y, f);
                check_zoc_move(x, y, f);
                check_quick_zoc(x, y, f, w / 2, h / 2, &zx, &zy);
                check_whose_territory(f, x, y, NULL, 0);
                check_whose_territory(f, x, y, NULL, 1);
                check_coast_or_border(x, y, x, y, f);
                if ((n + f + slice) % 8 == 0) {
                    check_whose_territory(f, x, y, &base, 0);
                    check_base_territory(f, x, y);
                    check_valid_landmark(x, y, f);
                }
            }
        }
    for (int f = 0; f < FACTION_COUNT; f++) check_has_temple(f);
}

// Every unit: where it could get to, and convoys to a share of the bases.
static void sweep_units(void) {
    int w = *game_map_width, h = *game_map_height;
    for (int v = 0; v < *game_veh_count; v++) {
        for (int b = 0; b < *game_base_count; b++)
            if ((v + b + slice) % 16 == 0) {
                check_convoy(v, b);
                check_get_there(v, game_bases[b].x, game_bases[b].y);
            }
        for (int y = (v + slice) % 7; y < h; y += 7) {
            int x = ((v * 13 + y * 5) % w & ~1) | (y & 1);
            if (x < w) check_get_there(v, x, y);
        }
    }
}

// The setters, each on every square with values that change from turn to
// turn; the map is put back after each.
static void sweep_setters(void) {
    int w = *game_map_width, h = *game_map_height;
    for (int y = 0; y < h; y++)
        for (int x = y & 1; x < w; x += 2) {
            int v = x * 7 + y * 3 + slice, f = v & 7;
            check_temp_set(x, y, v);
            check_climate_set(x, y, v >> 1);
            check_rain_up(x, y);
            if ((v + slice) % 5 == 0) {
                // A landmark's squares, as the terraforming meets them.
                uint32_t saved = tile(x, y)->bits2;
                tile(x, y)->bits2 = (saved & 0xffffff) | (uint32_t)((v & 15) << 24) | (uint32_t)(v & 0xb83 ? v & 0xb83 : 0x80);
                check_delete_landmark(x, y);
                tile(x, y)->bits2 = saved;
            }
            check_alt_put_detail(x, y, v * 11);
            check_owner_set(x, y, v);
            check_site_set(x, y, v >> 2);
            check_region_set(x, y, v * 5);
            check_using_set(x, y, f);
            check_lock_set(x, y, f);
            check_lock_map(x, y, f);
            check_unlock_map(x, y, f);
            check_unlock_map(x, y, tile(x, y)->rocky_lock >> 3 & 7);
            check_rocky_set(x, y, v >> 3);
            check_bit_put(x, y, (uint32_t)v * 0x9e3779b9u);
            check_bit_set(x, y, 1u << (v & 31), v & 1);
            check_bit2_set(x, y, 1u << (v & 31), ~v & 1);
            check_code_set(x, y, v);
            check_synch_bit(x, y, f);
        }
    if (*game_abstract_map)
        for (int y = 0; y < *game_abstract_height; y++)
            for (int x = 0; x < *game_abstract_width; x++) check_abstract_set(x, y, x + y + slice);
    // These save the whole map: a few squares a turn.
    for (int i = 0; i < 4; i++) {
        int y = (slice * 5 + i * 17) % h, x = ((slice * 11 + i * 29) % w & ~1) | (y & 1);
        if (x < w) check_site_radius(x, y, 0);
    }
    check_rebuild_vehicle_bits();
    check_reset_territory();
    // The landmarks' tables made over, as they are and with some squares'
    // landmarks deleted; the tables and the squares put back after.
    {
        static uint8_t tables[5][LANDMARK_TABLE_SIZE];
        for (int i = 0; i < 5; i++) memcpy(tables[i], game_at(landmark_tables[i].table), LANDMARK_TABLE_SIZE);
        check_fixup_landmarks();
        struct hook_writes pw = {.protect_only = 1};
        hooks_writes_add(&pw, *game_map, map_bytes());
        hooks_writes_add(&pw, game_draw_state, 4);
        hooks_writes_begin(&pw);
        for (int i = 0; i < (int)(map_bytes() / sizeof(struct map_tile)); i += 7 + slice % 5) {
            struct map_tile *t = &(*game_map)[i];
            t->bits2 = (t->bits2 & 0xffffff) | (uint32_t)(-1 - (i + slice) % 12) << 24 | (uint32_t)(i & 3);
        }
        check_fixup_landmarks();
        // The squares' redraw marks cleared first, so that setting them changes them.
        struct map_tile *all = *game_map;
        for (size_t i = 0; i < map_bytes() / sizeof(struct map_tile); i++) all[i].bits2 &= ~0x400000u;
        check_set_dirty_quiet();
        for (size_t i = 0; i < map_bytes() / sizeof(struct map_tile); i++) all[i].bits2 &= ~0x400000u;
        *game_draw_state &= ~4u;
        check_set_dirty();
        hooks_writes_abandon(&pw);
        for (int i = 0; i < 5; i++) memcpy(game_at(landmark_tables[i].table), tables[i], LANDMARK_TABLE_SIZE);
    }
    // site_at on a few squares a turn, as they are and with the site
    // cleared (worked out and stored again).
    for (int i = 0; i < 16; i++) {
        int y = (slice * 3 + i * 13) % h, x = ((slice * 7 + i * 31) % w & ~1) | (y & 1);
        if (x >= w) continue;
        uint8_t keep = tile(x, y)->owner_site;
        check_site_at(x, y, i & 1);
        tile(x, y)->owner_site &= 0xf;
        check_site_at(x, y, i & 1);
        tile(x, y)->owner_site = keep;
    }
    {
        uint32_t state = *game_rand_state();
        static const int ns[] = {-5, 0, 1, 2, 3, 7, 100, 0x7fff, 0x10000};
        for (unsigned i = 0; i < sizeof ns / sizeof ns[0]; i++) check_rand_below(ns[i]);
        *game_rand_state() = state;
    }
    check_rebuild_base_bits();
    // On the landmark itself, or diagonally off it, which it still reaches.
    for (int l = 0; l < *game_landmark_count; l++)
        check_kill_landmark(xrange(game_landmarks[l].x + ((l + slice) & 1)), game_landmarks[l].y + ((l + slice) & 1));
    check_new_landmark(slice % w, 0, "Chiron");
}

static void map_sweep(void) {
    slice++;
    if (!*game_map || *game_map_width <= 0 || *game_map_height <= 0) return;
    // The game's base_find() leaves its distance behind, and callers read
    // it; the sweep's calls mustn't change it.
    int find_dist = *game_base_find_dist, sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    sweep_pure();
    sweep_squares();
    sweep_bases();
    sweep_territory();
    sweep_units();
    sweep_setters();
    hooks_sweeping = sweeping;
    *game_base_find_dist = find_dist;
}

// ---- The map's allocation ----------------------------------------------------

// map_init (0x590ed0): the map's file name for the size set (the folder 0x68fb84, label 676, 0x68fb8c and the extension
// at 0x691b3c, built in the string buffer and kept at 0x94a2bc), the half width, area and its root, and the map (44
// bytes a square) and the abstract map (5 by 5 squares to a block, half as many bytes as blocks across, rounded up)
// made on the heap; then the map windows' terrain caches made again (0x471240). It frees no map that is there
// (map_shutdown does). When the map cannot be made the abstract map there before is freed; when the abstract map cannot,
// the new map is. Answers 0, or 1 with both pointers 0. It allocates, so it has no shadow check (as a screen's
// functions): the game's calls run it in shadow mode too.
static int map_init(void) {
    char *buf = game_at(0x9b86a0);
    buf[0] = 0;
    strcat(buf, game_at(0x68fb84));
    strcat(buf, game_label(676));
    strcat(buf, game_at(0x68fb8c));
    strcpy(game_at(0x94a2bc), buf);
    strcat(game_at(0x94a2bc), *(char **)game_at(0x691b3c));
    *game_map_half_width = *game_map_width / 2;
    *game_map_area = *game_map_half_width * *game_map_height;
    *game_map_area_sqrt = ((int (*)(int))(uintptr_t)game_va(0x6290e0))(*game_map_area);
    *game_map = NULL;
    *game_map = game_mem_get((size_t)*game_map_area * 44);
    if (*game_map) {
        *game_abstract_width = (*game_map_width + 4) / 5;
        *game_abstract_height = (*game_map_height + 4) / 5;
        *game_abstract_area = (*game_abstract_width + 1) / 2 * *game_abstract_height;
        *game_abstract_map = game_mem_get((size_t)*game_abstract_area);
        if (*game_abstract_map) {
            ((void (*)(void))(uintptr_t)game_va(0x471240))();
            return 0;
        }
        game_free(*game_map);
    }
    if (*game_abstract_map) game_free(*game_abstract_map);
    *game_map = NULL;
    *game_abstract_map = NULL;
    return 1;
}

// The first bytes of each original: whole instructions, no relative jumps.
// Some read a global; the trampoline copies those as they are, which holds
// as terranx.exe always loads at its preferred base.
#define PUSH_EBP_MOV_EBP_ESP 0x55, 0x8b, 0xec
#define LOAD_HALF_WIDTH 0xa1, 0xf0, 0xfa, 0x68, 0x00  // mov eax, [0x68faf0]
static const struct hook map_hooks[] = {
    // map_init: the abstract map's width one more, after its area (mapinit.scene: state abstract)
    UI_HOOK(0x590ed0, map_init, 0x53, 0x57, 0x33, 0xdb, 0x68, 0x84, 0xfb, 0x68, 0x00),  // push ebx; push edi; xor ebx, ebx; push 0x68fb84
    HOOK(0x4712a0, on_map, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x0c),                          // mov eax, [ebp+12]
    HOOK(0x48bee0, xrange, PUSH_EBP_MOV_EBP_ESP, 0xf6, 0x05, 0x8c, 0x98, 0x94, 0x00, 0x01),  // test byte [0x94988c], 1
    HOOK(0x5591c0, bad_reg, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),                         // mov eax, [ebp+8]
    HOOK(0x579790, x_dist, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x4f8090, vector_dist_offset, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x5a5910, vector_dist, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x5a65a0, radius_move_offset, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x4d, 0x10),  // mov ecx, [ebp+16]
    HOOK(0x5a65d0, radius_move, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x5a6630, compass_move, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x4d, 0x10),
    HOOK(0x500150, alt_at, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x500180, alt_detail_at, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x462190, alt_get_ocean_detail, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x0c, 0x8b, 0x4d, 0x0c),  // sub esp, 12; mov ecx, [ebp+12]
    HOOK(0x500220, region_at, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x5001b0, bit_at, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x5001e0, is_ocean, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x500250, veh_who, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x5798a0, base_who, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x5798e0, anything_at, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591210, abstract_at, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0x94, 0xa2, 0x94, 0x00),  // mov eax, [0x94a294]
    HOOK(0x579840, is_known, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x4d, 0x10),
    HOOK(0x4ecb90, crappy, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x0d, 0xf0, 0xfa, 0x68, 0x00),       // mov ecx, [0x68faf0]
    HOOK(0x5918a0, alt_natural, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x0d, 0xf0, 0xfa, 0x68, 0x00),
    HOOK(0x5919c0, elev_at, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591f00, minerals_at, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x0c),
    HOOK(0x592030, bonus_at, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x592140, goody_at, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x5c4fd0, world_site, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x3c),  // sub esp, 60
    HOOK(0x4e49d0, is_coast, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x8b, 0x45, 0x10),  // push ecx; mov eax, [ebp+16]
    HOOK(0x592550, find_landmark, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x8b, 0x45, 0x10),
    HOOK(0x5c5bd0, near_landmark, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x8b, 0x1d, 0x8c, 0x98, 0x94, 0x00),  // push ebx; mov ebx, [0x94988c]
    HOOK(0x5c89f0, zoc_any, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x8b, 0x0d, 0x8c, 0x98, 0x94, 0x00),        // push ecx; mov ecx, [0x94988c]
    HOOK(0x5c8ac0, zoc_veh, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),                                // sub esp, 8
    HOOK(0x50ddc0, sea_coast, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x8b, 0x55, 0x0c),  // push ecx; mov edx, [ebp+12]
    HOOK(0x50de00, sea_coasts, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x53),             // push ecx; push ebx
    HOOK(0x50de50, base_on_sea, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x8b, 0x45, 0x0c),
    HOOK(0x50df30, base_coast, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),
    HOOK(0x50e030, port_to_coast, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),
    HOOK(0x50e160, port_to_port, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x18),
    HOOK(0x50e310, transport_base, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x56),  // push ecx; push esi
    HOOK(0x50e3c0, naval_base, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x28),
    HOOK(0x4e3ef0, whose_territory, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x4e3fa0, base_territory, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x4d, 0x10),  // mov ecx, [ebp+16]
    HOOK(0x50e5c0, convoy, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x18),
    HOOK(0x56b320, get_there, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x8b, 0x45, 0x08),     // push ecx; mov eax, [ebp+8]
    HOOK(0x56b480, coast_or_border, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x592650, valid_landmark, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0x60, 0xf6, 0x93, 0x00),  // mov eax, [0x93f660]
    HOOK(0x5bf010, is_sensor, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x5bf130, has_temple, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0x74, 0x98, 0x94, 0x00),  // mov eax, [0x949874]
    HOOK(0x5c8ba0, zoc_sea, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),
    HOOK(0x5c8d40, zoc_move, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x593830, quick_zoc, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x10),
    HOOK(0x591ad0, temp_set, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591a80, climate_set, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x5c4410, rain_up, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x592940, fixup_landmarks, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),  // sub esp, 8
    HOOK(0x592a80, set_dirty, 0xa1, 0x74, 0x98, 0x94, 0x00),               // mov eax, [0x949874]
    HOOK(0x592af0, set_dirty_quiet, 0xa1, 0x74, 0x98, 0x94, 0x00),
    HOOK(0x5797d0, site_at, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x579770, rand_below, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x8b, 0x75, 0x08),  // push esi; mov esi, [ebp+8]
    HOOK(0x5927d0, delete_landmark, PUSH_EBP_MOV_EBP_ESP, 0x51, 0xa1, 0xf0, 0xfa, 0x68, 0x00),  // push ecx; mov eax, [half_width]
    HOOK(0x591260, alt_put_detail, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591b10, owner_set, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591b50, site_set, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591b90, region_set, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591c10, using_set, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591c50, lock_set, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591c90, lock_map, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591cf0, unlock_map, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591bc0, rocky_set, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591d30, bit_put, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591d60, bit_set, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591db0, bit2_set, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591e00, code_set, PUSH_EBP_MOV_EBP_ESP, LOAD_HALF_WIDTH),
    HOOK(0x591e50, synch_bit, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x4d, 0x10),
    HOOK(0x591230, abstract_set, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0x94, 0xa2, 0x94, 0x00),  // mov eax, [0x94a294]
    HOOK(0x592400, site_radius, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0x70, 0x98, 0x94, 0x00),   // mov eax, [0x949870]
    HOOK(0x592600, new_landmark, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0x90, 0x98, 0x94, 0x00),  // mov eax, [0x949890]
    HOOK(0x5926f0, kill_landmark, PUSH_EBP_MOV_EBP_ESP, 0x51, 0xa1, 0xc8, 0xf8, 0x66, 0x00),  // push ecx; mov eax, [0x66f8c8]
    HOOK(0x532a90, rebuild_vehicle_bits, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x0c),
    HOOK(0x523dd0, reset_territory, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x14),
    HOOK(0x532b70, rebuild_base_bits, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x8b, 0x0d, 0x74, 0x98, 0x94, 0x00),  // push ecx; mov ecx, [0x949874]
};
// Written but not hooked: clock_wait (see above). A plant that waited without pumping the drawing and non-input tasks
// changed nothing in vehanim.scene (whose explosions pause through it each frame, with `flips_when` hashing every frame
// copied), and no scene can see how long a pause lasts.
static const struct hook map_unproven[] __attribute__((unused)) = {
    {0x50dd90, (const uint8_t[]){PUSH_EBP_MOV_EBP_ESP, 0x53, 0x56}, 5, (void *)clock_wait, (void *)clock_wait, &(void *){0},
     &(struct hook_stats){"clock_wait"}},
};

struct hook_module map_module = {"map", map_hooks, HOOK_COUNT(map_hooks), map_sweep, &mapgen_module, -1};
