// The unit renderer: the model builders, the functions that put a vehicle's 3D parts (chassis, weapon, armor,
// reactor, abilities) into a Model object, which the map's unit drawing, the design workshop, the base screen's
// unit view, the production picker and the Datalink's part pages then draw; and the map's own drawing of units: the
// slope tables (0x4c1b10, and the thunk the art loader calls it through, 0x4c1d10), the camera of a unit's move
// animation (vehdraw_view, 0x4bfe00), the turn a unit makes before it moves (vehdraw_turn, 0x4bf8d0) and the three draws
// game_veh_draw makes (0x4c0f50 for a unit in mid-move, 0x4c12a0 for one standing, 0x4bfc70 for a frame of the turn).
// Reimplemented from terranx.exe 2.0's disassembly (0x4bf740..0x4c3896). The dead build-everything helper (0x4c2360) and
// the dead third draw into a Buffer of its own (0x4c1740, no callers) stay the original's.
//
// The slope tables and the camera call the game's own vector and matrix helpers (0x627f50..0x628290, 0x4bf740, as
// game_vec_* and game_mat_* pointers), so their floats are the original's by construction; what is done here in
// between (the step scale k / (steps / 2), a draw's scale and light angle, the eye) is long double arithmetic, which
// gcc keeps on the x87 stack as the original does, stored to a float where the original stores one. Their state is the
// original's globals at its addresses (the slope tables at 0x8cdd10, the camera's at 0x8cc25c..0x8cc294 and 0x8cdd00,
// the light at 0x8cc888..0x8cc89c, the clock). Both are SHADOW_WRITERs over what they write, swept each turn (the
// tables for the map's RenderScale and a made-up one; the camera around a quarter of the units at every facing). The
// draws write pixels through the Model's methods (block 61, called through game_* pointers), so they have no check:
// the same code runs in on and shadow mode, and tests/scenes/vehdraw_map.scene compares the map's frames and, for
// draws no snap can hold (a unit in mid-move), hashes its vd_ steps print.
//
// Where the original differs from what one might expect, kept here: the edge normal of a move along a side adds
// triangle 1 of the unit's square and triangle 3 of the square ahead whichever side it is; the mid-move draw advances
// the clock and sets the Model's scale twice, the standing one neither.
//
// They have no state of their own. Each reads the rules tables (weapons, armor, the faction's rule flags and free
// abilities, the prototypes and vehicles) and adds part shapes, read-only tables in the game's data by address,
// through the Model's own methods: model_add (0x617f20), model_add_at (0x617920, through a matrix), model_add_tex
// (0x618080, with a colour table: each faction's at 0x79a7ec + faction * 0x1800, or an armor overlay) and
// model_add_at_tex (0x617aa0, both). Those methods copy the shape into the Model's part slots: the slot count
// (Model + 0x13cc) and per-slot fields in the object, and three heap blocks per slot (1, 12 and 36 bytes) whose
// pointers the object holds from Model + 0x74c. The animated parts (mind worms, the copter's rotor, the alien
// faction's figures) take a frame from the global animation clock (0x8e9f50); the copter's chassis also
// advances that clock while the design workshop is shown.
//
// Shadow checks. Each builder is a SHADOW_WRITER over the Model object (0x13d0 bytes, every field a part add
// writes), the clock, and one span over all its part slots' heap blocks (the blocks are allocated in a row when the
// Model is reset; model_writes takes the lowest to the highest). Nothing here allocates. The sweep builds into the
// map's own Model (0x8cc828) over a slice of every function's inputs each turn, with the slot count and the clock
// set to a few values.
//
// Floats. construct_vehicle scales the Model by its chassis or by an alien unit's morale: the original loads the
// scale (a float) onto the x87 stack, multiplies by a float constant (fmul) or by an integer and a constant (fimul,
// fmul), and stores a float (fstp) for model_scale. Here the same arithmetic is long double, which gcc keeps on the
// x87 stack with the same instructions, so the result is rounded as the original's is whatever the FPU's precision
// control says (under the default 64-bit precision both products are exact before the store anyway: 24 bits times
// 4, then times 24). No other builder touches a float.
//
// The up-vector matrix (vehdraw_mat_from_up, 0x4bf740), which the unit draws here (draw_frame) and the original's move
// animation (0x4bfaec) call to stand a model on sloping ground, is float code from end to end. It turns the
// up vector by a fixed tilt (angles 0, 0, the float at bits 0xbf85f92d), takes a turn about the first axis from the
// turned vector's x over y and a lean about the third from its length in x and y over its z, each the C runtime's
// atan of the quotient (0 when the numerator is 0, 1.57 when the denominator is), and returns the product of the two
// angle matrices with its last row negated. The first angles are also left in the globals 0x8e9f40..0x8e9f4b. The
// original's own helpers (angles to matrix, matrix times vector, length, product, atan) are called through game_*
// pointers, and its arithmetic in between is repeated as it is: each quotient a float over a float on the x87 stack
// (long double here, so gcc emits the same fdiv, rounded by the precision control as the original's is), stored as a
// double for atan, whose result is stored as a float; the length's test for 0 is made on its unrounded value and the
// quotient on its float. A test for 0 is fcomp's C3 flag, which a NaN sets too: a NaN counts as 0.
//
// Where the original differs from what one might expect, kept here: build_abil adds a faction's free abilities
// (bonus 15, once the ability's tech is known) a second time, but only those the design has anyway; build_armor's
// owner is not clamped (build_chassis's and build_weapon's faction is, to 0..7); construct_vehicle reckons morale
// for every unit though only native life uses it, and repeats build_reactor's code inline (here a call).
#include "vehdraw.h"

#include <stdio.h>
#include <string.h>

#include "../ui/ui.h"
#include "game.h"
#include "shadow.h"
#include "tech.h"
#include "veh.h"
#include "win.h"

enum {
    ANIM_CLOCK = 0x8e9f50,     // the animation clock: one tick per drawn unit
    FACTION_TEX = 0x79a7ec,    // each faction's colour table, 0x1800 bytes apart
    FACTION_TEX_SIZE = 0x1800,
    LIFT = 0x687ae8,           // the matrix most parts are added through
    DESIGN_WIN = 0x71f2b0,     // the design workshop (DesignWin), whose being shown runs the copter's rotor
    SCALE_INFANTRY = 0x66df20, // float: scale for infantry with one of the first three weapons or a probe team
    SCALE_HEAVY = 0x66df24,    // float: scale for other infantry
    SCALE_NATIVE = 0x66df1c,   // float: scale per morale step of native life
    MAP_MODEL = 0x8cc828,      // the Model the map draws units with (swept)
    WEAPON_RESONANCE_LASER = 0x0c, WEAPON_RESONANCE_BOLT = 0x0d, WEAPON_PLANET_BUSTER = 0x10, WEAPON_COLONY = 0x11,
    WEAPON_PROBE_TEAM = 0x15,  // a speeder carrying a probe team is drawn as infantry unless armored
    WEAPON_ARTIFACT = 0x16, WEAPON_CONVENTIONAL = 0x17, WEAPON_TECTONIC = 0x18, WEAPON_FUNGAL = 0x19,  // missile payloads
    CHASSIS_INFANTRY = 0, CHASSIS_SPEEDER = 1, CHASSIS_HOVERTANK = 2, CHASSIS_MISSILE = 8,
    FREE_ABILITY = 15,         // faction bonus: an ability every design has once its tech is known
    PROTO_MIND_WORMS = 8, PROTO_ISLE = 9, PROTO_LOCUSTS = 10,
};

// ---- What the builders call ------------------------------------------------------------------------------

static void add(void *m, uint32_t part, int flag) { game_model_add(m, game_at(part), flag); }
static void add_at(void *m, uint32_t part, uint32_t matrix, int flag) {
    game_model_add_at(m, game_at(part), game_at(matrix), flag);
}
static void add_tex(void *m, uint32_t part, const void *table, int flag) {
    game_model_add_tex(m, game_at(part), table, flag);
}
static void add_at_tex(void *m, uint32_t part, const void *table, uint32_t matrix, int flag) {
    game_model_add_at_tex(m, game_at(part), table, game_at(matrix), flag);
}
// A part with the overlay table if there is one (an armor's look), else as it is.
static void add_over(void *m, uint32_t part, uint32_t over) {
    if (over) add_tex(m, part, game_at(over), 0);
    else add(m, part, 0);
}

static int32_t *anim_clock(void) { return (int32_t *)game_at(ANIM_CLOCK); }
static int alien(int faction) { return game_faction_defs[faction].rule_flags & RULE_FLAG_ALIEN; }
static int weapon_mode(int weapon) { return game_weapons[weapon].mode; }
// The modes a weapon shows as a gun (projectile, energy, missile) and the probe team's (information warfare, 0xb).
static int gun_mode(int weapon) {
    int mode = weapon_mode(weapon);
    return mode < 3 || mode == 0xb;
}
static int32_t *part_count(void *m) { return (int32_t *)((char *)m + MODEL_COUNT); }

static float model_scale_get(void *m) {
    float s;
    memcpy(&s, (char *)m + MODEL_SCALE, 4);
    return s;
}
static void model_scale_set(void *m, long double s) {
    float f = (float)s;
    uint32_t bits;
    memcpy(&bits, &f, 4);
    game_model_scale(m, bits);
}
static float game_float(uint32_t addr) {
    float f;
    memcpy(&f, game_at(addr), 4);
    return f;
}

// ---- The up-vector matrix -------------------------------------------------------------------------------

enum { MAT_ANGLES = 0x8e9f40 };  // float[3]: the first angles mat_from_up made
static const uint32_t TILT_BITS = 0xbf85f92d, QUARTER_BITS = 0x3fc8f5c3;  // -1.0472 and 1.57

static float bits_float(uint32_t bits) {
    float f;
    memcpy(&f, &bits, 4);
    return f;
}
// Zero as fcomp against 0.0 and C3 tell it: equal, or unordered (a NaN).
static int zero_or_nan(long double x) { return !(x < 0 || x > 0); }
// The angle whose tangent is a / b: 0 for a = 0, 1.57 for b = 0.
static float turn_angle(float a, float b) {
    if (zero_or_nan(a)) return 0.0f;
    if (zero_or_nan(b)) return bits_float(QUARTER_BITS);
    long double q = (long double)a / (long double)b;
    return (float)game_atan((double)q);
}

void vehdraw_mat_from_up(const float *up, float *out) {
    float angles[3] = {0.0f, 0.0f, bits_float(TILT_BITS)};
    float m[9], lean[9], v[3];
    game_matrix_from_angles(angles, m);
    game_mat_apply(m, up, v);
    angles[0] = turn_angle(v[0], v[1]);
    angles[1] = 0.0f, angles[2] = 0.0f;
    memcpy(game_at(MAT_ANGLES), angles, sizeof angles);
    game_matrix_from_angles(angles, m);
    float flat[3] = {v[0], v[1], 0.0f};
    long double length = game_vector_length(flat);
    float length_f = (float)length;
    angles[0] = 0.0f, angles[1] = 0.0f;
    angles[2] = zero_or_nan(length) ? 0.0f : turn_angle(length_f, v[2]);
    game_matrix_from_angles(angles, lean);
    game_matrix_multiply(m, lean, out);
    for (int i = 6; i < 9; i++) out[i] = (float)-(long double)out[i];
}

// ---- The builders ----------------------------------------------------------------------------------------

// The reactor: on infantry with a gun, its shape through the lift matrix only; on a missile, the missile's
// warhead; otherwise its shape, and the shield of ability 0x8000 if the design has it.
void model_build_reactor(int owner, int chassis, int weapon, int reactor, int abilities, void *m) {
    if (!reactor) return;
    if (chassis == 0) {
        if (gun_mode(weapon)) {
            add_at(m, 0x79961c + 12 * reactor, LIFT, 0);
            return;
        }
    } else if (chassis == CHASSIS_MISSILE) {
        add(m, 0x76e9a4 + 12 * reactor, 0);
        return;
    }
    add(m, 0x76e554 + 12 * reactor, 0);
    if (abilities & 0x8000) add(m, 0x779560, 0);
}

// The abilities' shapes for every ability bit set.
static void abil_parts(void *m, uint32_t bits, int faction) {
    if (bits & 0x1000000) add(m, 0x7ad130, 0);
    if (bits & 0x2000000) add(m, 0x799e38, 0);
    if (bits & 0x8000000) add(m, 0x75aef0, 0);
    if (bits & 0x4000000) add(m, 0x7792a0, 0);
    if (alien(faction)) {
        if (bits & 0x1) add(m, 0x78a510, 0);
        if (bits & 0x2000) add(m, 0x79a640, 0);
    } else {
        if (bits & 0x1) add(m, 0x7acca0, 0);
        if (bits & 0x2000) add(m, 0x79a6b0, 0);
    }
    if (bits & 0x20) add(m, 0x787e48, 0);
    if (bits & 0x80) add(m, 0x799228, 0);
    if (bits & 0x400) add(m, 0x77a578, 0);
    if (bits & 0x8000) add(m, 0x7765b0, 0);
    if (bits & 0x200000) add(m, 0x78a300, 0);
    if (bits & 0x10) add(m, 0x79a6a0, 0);
    if (bits & 0x200) add(m, 0x7acc90, 0);
    if (bits & 0x40000) add(m, 0x78a5e0, 0);
}

// The abilities: first each free ability of the faction whose tech it has, if the design has it too, then
// every ability of the design (so a free one is added twice).
void model_build_abil(uint32_t abilities, void *m, int faction) {
    const struct faction_def *D = &game_faction_defs[faction];
    for (int i = 0; i < D->bonus_count; i++) {
        if (D->bonus_id[i] != FREE_ABILITY) continue;
        int a = D->bonus_val1[i];
        if (!has_tech(game_abilities[a].preq_tech, faction)) continue;
        abil_parts(m, (1u << (a & 31)) & abilities, faction);
    }
    abil_parts(m, abilities, faction);
}

// The reactor's pod on a chassis with a body: the alien faction's (with the armor's overlay if any) or the
// others'.
static void chassis_reactor(void *m, int faction, int reactor, uint32_t over) {
    if (!reactor) return;
    if (alien(faction)) add_over(m, 0x78a604 + 12 * reactor, over);
    else add(m, 0x75adac + 12 * reactor, 0);
}

void model_build_chassis(int faction, int chassis, int weapon, int armor, int reactor, void *m) {
    if (faction < 0 || faction > 7) faction = 0;
    const void *tex = game_at(FACTION_TEX + faction * FACTION_TEX_SIZE);
    // Whether the armor plates the body (some chassis leave parts out then), and the plating's overlay table;
    // four armors add a piece of their own first.
    int plated = 0;
    uint32_t over = 0;
    switch (armor) {
    case 1: case 5: plated = 1; break;
    case 2: plated = 1, over = 0x792664; break;
    case 3: plated = 1, over = 0x793e64; break;
    case 4: case 8: plated = 2; break;
    case 6: plated = 1, over = 0x795664; break;
    case 7: plated = 1, over = 0x796e64; break;
    case 10: plated = 1, over = 0x792664, add(m, 0x7acc90, 0); break;
    case 11: plated = 1, over = 0x792664, add(m, 0x78a5e0, 0); break;
    case 12: plated = 1, over = 0x795664, add(m, 0x7acc90, 0); break;
    case 13: plated = 1, over = 0x795664, add(m, 0x78a5e0, 0); break;
    default: break;  // 0, 9 and anything else
    }
    // A speeder carrying a probe team is drawn as infantry unless its armor is better than 1.
    int ch;
    if (weapon == WEAPON_PROBE_TEAM && chassis == 1) ch = game_armor[armor].defense > 1 ? 1 : 0;
    else if ((unsigned)chassis > CHASSIS_MISSILE) return;
    else ch = chassis;
    switch (ch) {
    case 0:  // infantry: one animated figure for a gun, a probe team or a colony; a vehicle body for the other modules
        if (weapon_mode(weapon) < 3) {
            if (weapon == WEAPON_COLONY) return;
            add_at(m, alien(faction) ? 0x79a6f0 : 0x78b740, LIFT, *anim_clock() % 15);
            return;
        }
        if (weapon == WEAPON_PROBE_TEAM) {
            if (alien(faction)) add_at_tex(m, 0x79a6f0, game_at(0x796e64), LIFT, *anim_clock() % 15);
            else add_at(m, 0x7592d0, LIFT, *anim_clock() % 15);
            return;
        }
        if (weapon == WEAPON_ARTIFACT) return;
        if (alien(faction) && weapon == WEAPON_COLONY) return;
        add(m, 0x779230, 0);
        add_tex(m, 0x78e968, tex, 0);
        add(m, 0x7ad170, 0);
        add(m, 0x789b58, 0);
        add(m, 0x75b848, 0);
        return;
    case 1:
        chassis_reactor(m, faction, reactor, over);
        add(m, 0x75aed0, 0);
        add_tex(m, 0x76ebe0, tex, 0);
        add(m, 0x779230, 0);
        add_tex(m, 0x78e968, tex, 0);
        add(m, 0x7a6820, 0);
        add(m, 0x7a7280, *anim_clock());
        add(m, 0x7a7290, *anim_clock());
        add(m, 0x75b848, 0);
        return;
    case 2:
        add(m, 0x779230, 0);
        add_tex(m, 0x779608, tex, 0);
        add_tex(m, 0x78a640, tex, 0);
        add_tex(m, 0x759310, tex, 0);
        if (!plated) {
            add(m, 0x779648, 0);
            add(m, 0x78b750, 0);
        }
        add_at(m, 0x75b848, 0x789b48, 0);
        return;
    case 3:
        chassis_reactor(m, faction, reactor, over);
        add(m, 0x75aed0, 0);
        add_tex(m, 0x76ebe0, tex, 0);
        add(m, 0x779230, 0);
        add_tex(m, 0x78e968, tex, 0);
        add(m, 0x7acc50, 0);
        return;
    case 4:
        add(m, 0x779230, 0);
        add_tex(m, 0x78e968, tex, 0);
        add(m, 0x75aed0, 0);
        add_tex(m, 0x76ebe0, tex, 0);
        add(m, 0x75aee0, 0);
        add_tex(m, 0x75b440, tex, 0);
        add(m, 0x75b088, 0);
        if (!plated) add(m, 0x78cab8, 0);
        return;
    case 5:
        chassis_reactor(m, faction, reactor, over);
        add(m, 0x779230, 0);
        add_tex(m, 0x78e968, tex, 0);
        add(m, 0x75aed0, 0);
        add_tex(m, 0x76ebe0, tex, 0);
        add_tex(m, 0x7795b0, tex, 0);
        if (!plated) add(m, alien(faction) ? 0x779288 : 0x78a2b8, 0);
        return;
    case 6:  // the copter: its rotor turns with the clock, which the design workshop advances itself
        chassis_reactor(m, faction, reactor, over);
        add(m, 0x779230, 0);
        add_tex(m, 0x78e968, tex, 0);
        add(m, 0x75aed0, 0);
        add_tex(m, 0x76ebe0, tex, 0);
        add(m, 0x79a680, 0);
        add_tex(m, 0x7acfa0, tex, 0);
        add(m, 0x76e890, *anim_clock() % 15);
        if (win_is_visible(game_at(DESIGN_WIN))) ++*anim_clock();
        if (!plated) add_tex(m, 0x79a628, tex, 0);
        return;
    case 7:
        chassis_reactor(m, faction, reactor, over);
        add(m, 0x779230, 0);
        add_tex(m, 0x78e968, tex, 0);
        add(m, 0x75aed0, 0);
        add_tex(m, 0x76ebe0, tex, 0);
        add(m, 0x7a7240, 0);
        add_tex(m, 0x798bf0, tex, 0);
        return;
    case 8:  // a missile: its body by payload
        if (weapon == WEAPON_PLANET_BUSTER) add(m, 0x78a5f0, 0);
        else if (weapon == WEAPON_TECTONIC) add(m, 0x791d78, 0), add(m, 0x788028, 0);
        else if (weapon == WEAPON_FUNGAL) add(m, 0x791d78, 0), add(m, 0x7acc10, 0);
        else add(m, 0x791d78, 0);
        add(m, 0x779230, 0);
        add_tex(m, 0x78e968, tex, 0);
        return;
    }
}

// The weapon's shape for a gun, by its strength: index into the gun shapes (0x787100, 12 bytes each), or -1 for
// none. Strengths above 25 take 25's.
static const int8_t gun_shape[26] = {-1, -1, 0, 0, 1, 3, 2, 2, 4, 4, 5, 5, 6, 7, 7, 7, 8, 8, 8, 8, 9, 9, 9, 9, 10, 13};

void model_build_weapon(int faction, int chassis, int weapon, void *m) {
    if (chassis == CHASSIS_MISSILE) return;
    if (weapon == WEAPON_PLANET_BUSTER) {
        add(m, 0x78a5f0, 0);
        return;
    }
    if (weapon == WEAPON_CONVENTIONAL || weapon == WEAPON_TECTONIC || weapon == WEAPON_FUNGAL) {
        add(m, 0x791d78, 0);
        if (weapon == WEAPON_TECTONIC) add(m, 0x788028, 0);
        if (weapon == WEAPON_FUNGAL) add(m, 0x7acc10, 0);
        return;
    }
    if (faction < 0 || faction > 7) faction = 0;
    int offense = game_weapons[weapon].offense;
    int mode = game_weapons[weapon].mode;
    const void *tex = game_at(FACTION_TEX + faction * FACTION_TEX_SIZE);
    if (mode < 3) {
        int shape;
        if (offense == -1) shape = 0xb;  // psi
        else if (offense == 0x63) shape = 0xc;
        else shape = gun_shape[offense < 0 ? 0 : offense > 25 ? 25 : offense];
        if (shape != -1) {
            uint32_t part = weapon == WEAPON_RESONANCE_LASER ? 0x7accc0 : 0x787100 + 12 * shape;
            if (chassis == 0) {  // carried by infantry, with the trooper's arms
                add_at(m, part, 0x7ac1b0, 0);
                add(m, 0x77a5b8, 0);
                add_tex(m, 0x78b720, tex, 0);
            } else if (chassis == 2) {
                add_at(m, part, 0x798c30, 0);
            } else {
                add(m, part, 0);
            }
        }
    } else {
        switch (mode) {
        case 7:  // transport
            add(m, 0x78b730, 0);
            break;
        case 8:  // colony
            if (chassis != 0) add_at(m, 0x76ebd0, 0x79a618, 0);
            else if (alien(faction)) add(m, 0x78a600, *anim_clock() % 15);
            else add(m, 0x7acd60, 0), add(m, 0x76ebd0, 0);
            break;
        case 9:  // terraformer
            if (chassis == 0) add(m, alien(faction) ? 0x7880c0 : 0x75ad78, 0);
            if (alien(faction)) add(m, 0x787e60, 0), add(m, 0x7abfc0, 0);
            else add(m, 0x7796a0, 0);
            break;
        case 10:  // supply
            add(m, 0x78de20, 0);
            break;
        case 11:  // probe team
            if (chassis != 0) add(m, 0x78a500, 0);
            break;
        case 12:  // artifact
            add(m, 0x7ac1a0, 0);
            break;
        }
    }
    if (weapon == WEAPON_RESONANCE_BOLT) {
        if (chassis == 0) add_at(m, 0x7a7900, 0x7ac1b0, 0);
        else if (chassis == 2) add_at(m, 0x7a7900, 0x798c30, 0);
        else add(m, 0x7a7900, 0);
    }
}

// An armor that replaces the body's skin (4, 8, 9): infantry with a gun gets it through the lift matrix,
// animated; everything else a frame (0x75af00) and the skin.
static void armor_shell(void *m, int chassis, int weapon, uint32_t figure, uint32_t skin) {
    if (chassis == 0 && gun_mode(weapon)) {
        add_at(m, figure, LIFT, *anim_clock());
        return;
    }
    add(m, 0x75af00, 0);
    add(m, skin, 0);
}

void model_build_armor(int owner, int chassis, int weapon, int armor, int flag, void *m) {
    // A shelled armor (4, 8, 9, and 5, the probability sheath, when not asked for its plates) draws its own skin
    // here; a plated one adds plates, with its overlay table, after the switch on the chassis.
    int shelled = 0, plated = 0;
    uint32_t over = 0;
    switch (armor) {
    case 1: plated = 1; break;
    case 2: case 10: case 11: plated = 1, over = 0x792664; break;
    case 3: plated = 1, over = 0x793e64; break;
    case 4: shelled = 1, armor_shell(m, chassis, weapon, 0x79a700, 0x78a490); break;
    case 5:
        if (!flag) shelled = 1;
        else plated = 1, over = 0x788250;
        break;
    case 6: case 12: case 13: plated = 1, over = 0x795664; break;
    case 7: plated = 1, over = 0x796e64; break;
    case 8: shelled = 1, armor_shell(m, chassis, weapon, 0x7ab3f0, 0x7ad120); break;
    case 9: shelled = 1, armor_shell(m, chassis, weapon, 0x7795a0, 0x7accb0); break;
    default: break;  // 0 and anything else
    }
    // The plates most chassis end with: the alien faction's, or the others'.
    uint32_t plates_alien = 0x7ad040, plates = 0x7ad0e0;
    switch (chassis) {
    case -1:  // a picker's lone armor
    case 3:
        if (shelled || !plated) return;
        add_over(m, alien(owner) ? plates_alien : plates, over);
        return;
    case 7:
        if (!plated) return;
        add_over(m, alien(owner) ? plates_alien : plates, over);
        return;
    case 0:
        if (shelled || !plated) return;
        if (alien(owner)) {
            if (weapon != -1 && gun_mode(weapon)) {
                if (over) add_at_tex(m, 0x789a50, game_at(over), LIFT, *anim_clock() % 15);
                else add_at(m, 0x789a50, LIFT, *anim_clock() % 15);
                return;
            }
            add_over(m, plates_alien, over);
        } else {
            if (weapon != -1 && gun_mode(weapon)) {
                uint32_t figure = 0x7791c4 + 12 * plated;
                if (over) add_at_tex(m, figure, game_at(over), LIFT, *anim_clock() % 15);
                else add_at(m, figure, LIFT, *anim_clock() % 15);
                return;
            }
            add_over(m, plates, over);
        }
        return;
    case 1:
        if (shelled || !plated) return;
        if (alien(owner)) add_over(m, plates_alien, over), add_over(m, 0x75afc0, over);
        else add_over(m, plates, over), add_over(m, 0x779264 + 12 * plated, over);
        return;
    case 2:
        if (shelled) {
            add(m, 0x779648, 0);
            add(m, 0x78b750, 0);
            return;
        }
        if (!plated) return;
        add_over(m, 0x779654, over);
        add_over(m, 0x78b75c, over);
        return;
    case 4:
        if (shelled) {
            if (armor != 5) add(m, 0x78cab8, 0);
            return;
        }
        if (!plated) return;
        add_over(m, 0x78cac4, over);
        return;
    case 5:
        if (shelled) {
            if (armor != 5) add(m, alien(owner) ? 0x779288 : 0x78a2b8, 0);
            return;
        }
        if (!plated) return;
        if (alien(owner)) add_over(m, plates_alien, over), add_over(m, 0x779294, over);
        else add_over(m, plates, over), add_over(m, 0x78a2c4, over);
        return;
    case 6:
        if (shelled) {
            if (armor == 5) return;
            add(m, 0x79a628, 0);
            add(m, alien(owner) ? plates_alien : plates, 0);
            return;
        }
        if (!plated) return;
        add_over(m, 0x79a634, over);
        add_over(m, alien(owner) ? plates_alien : plates, over);
        return;
    }
}

// A unit's whole model: scaled down for infantry; native life (mind worms, the Isle of the Deep, locusts) is one
// animated shape scaled by morale; everything else is built part by part from its prototype.
void vehdraw_construct_vehicle(int veh, void *m) {
    *part_count(m) = 0;
    const struct veh *V = &game_vehs[veh];
    const struct unit_proto *P = &game_protos[V->proto];
    if (P->chassis == 0) {
        int w = P->weapon;
        model_scale_set(m, (long double)model_scale_get(m) * game_float(w < 3 || w == WEAPON_PROBE_TEAM ? SCALE_INFANTRY : SCALE_HEAVY));
    } else if (P->chassis == 1 && P->weapon == WEAPON_PROBE_TEAM) {
        model_scale_set(m, (long double)model_scale_get(m) * game_float(SCALE_INFANTRY));
    }
    int morale = V->faction ? morale_veh(veh, 0, 0) : morale_alien(veh, *game_current_faction);
    int top, steps;
    uint32_t shape;
    switch (V->proto) {
    case PROTO_MIND_WORMS: top = 6, steps = 12, shape = 0x79a690; break;
    case PROTO_ISLE: top = 6, steps = 6, shape = 0x7791c0; break;
    case PROTO_LOCUSTS: top = 7, steps = 5, shape = 0x779660; break;
    default: {
        uint32_t abilities = P->abilities;
        int chassis = P->chassis, weapon = P->weapon, armor = P->armor, reactor = P->reactor, f = V->faction;
        *part_count(m) = 0;
        if (weapon == WEAPON_PROBE_TEAM && chassis == 1 && game_armor[armor].defense <= chassis) chassis = 0;
        model_build_chassis(f, chassis, weapon, armor, reactor, m);
        model_build_weapon(f, chassis, weapon, m);
        model_build_abil(abilities, m, f);
        model_build_armor(f, chassis, weapon, armor, 0, m);
        model_build_reactor(f, chassis, weapon, reactor, abilities, m);
        return;
    }
    }
    morale = morale < 0 ? 0 : morale > top ? top : morale;
    long double s = model_scale_get(m);
    s *= morale + steps;
    s *= game_float(SCALE_NATIVE);
    model_scale_set(m, s);
    int clock = *anim_clock();
    add(m, shape, V->proto == PROTO_LOCUSTS ? clock : clock % 5 + 30);
}

// ---- The slope tables (V4) -------------------------------------------------------------------------------

// The four slope tables: for each way a square's four corners can stand (seven heights each, 2401 cases), the unit
// normal of each of the square's four triangles, three floats. They follow each other in memory.
enum {
    SLOPE_TABLES = 0x8cdd10,
    SLOPE_TABLE_SIZE = 2401 * 12,
    RENDER_SCALE = 0x93341c,  // the Console's map RenderScale (Console + 0x1dd6c)
};

float *vehdraw_slope(int table, int index) {
    return (float *)game_at(SLOPE_TABLES + table * SLOPE_TABLE_SIZE) + 3 * index;
}

// The slope tables, built when the art is loaded (through the thunk 0x4c1d10). Corner heights 30, 60, .. 210 each
// stand (h >> 2) - RenderScale above the square's middle; the square's corners lie 50 to the west, north, east and
// south (in that order a, d, c, b of the loops). Each triangle's normal is the cross product of its two corner vectors
// (the game's helper), normalized; table 0 is the south and west corners', 1 the east and south, 2 the north and east,
// 3 the west and north.
void vehdraw_projection(void) {
    int rs = *(int32_t *)game_at(RENDER_SCALE);
    int n = 0;
    for (int a = 30; a < 240; a += 30) {
        float fa = (float)((a >> 2) - rs);
        for (int b = 30; b < 240; b += 30) {
            float fb = (float)((b >> 2) - rs);
            for (int c = 30; c < 240; c += 30) {
                float fc = (float)((c >> 2) - rs);
                for (int d = 30; d < 240; d += 30, n++) {
                    float fd = (float)((d >> 2) - rs);
                    const float west[3] = {-50.0f, 0.0f, fa}, north[3] = {0.0f, -50.0f, fd};
                    const float east[3] = {50.0f, 0.0f, fc}, south[3] = {0.0f, 50.0f, fb};
                    float t[4][3];
                    game_vec_cross(south, west, t[0]);
                    game_vec_cross(east, south, t[1]);
                    game_vec_cross(north, east, t[2]);
                    game_vec_cross(west, north, t[3]);
                    for (int k = 0; k < 4; k++) game_vec_normalize(t[k], t[k]);
                    for (int k = 0; k < 4; k++) memcpy(vehdraw_slope(k, n), t[k], 12);
                }
            }
        }
    }
}

// ---- The camera (V2) and the draws (V3) ------------------------------------------------------------------

enum {
    VIEW_VEH = 0x8cc820,        // the unit the view was made for
    VIEW_FACING = 0x8cc25c,     // its facing turned to the light's steps: (facing - 3) & 7
    VIEW_DIRECTION = 0x8cdcf8,  // the move's step count
    VIEW_NEAR = 0x8cc268,       // float[3]: the first half's step, (edge - middle) * k / (steps / 2)
    VIEW_FAR = 0x8cc278,        // float[3]: the second half's, (ahead - edge) * k / (steps - steps / 2)
    VIEW_EDGE = 0x8cc288,       // float[3]: the ground's normal at the edge crossed
    VIEW_MIDDLE = 0x8cdd00,     // float[3]: the ground's normal at the unit's square
    VIEW_STEP_SCALE = 0x66aa34, // float: k
    TILE_DX = 0x66ef50, TILE_DY = 0x66ef74,  // int[9]: the eight neighbours' offsets, then the square itself
    CONSOLE = 0x9156b0,
    LIGHT_IN = 0x687ad8,        // float[3], copied to LIGHT_COPY at every draw
    LIGHT_COPY = 0x8cc888,
    LIGHT_LOCAL = 0x8cc894,     // float[3]: the light turned into the model's frame
    MODEL_MODE = 0x6f107c,
    EYE_DISTANCE = 0x66aa40,    // float
    ZOOM_NUM = 0x691e6c, ZOOM_DEN = 0x691e70,  // the map's zoom, when the first is above 0
    SCALE_BASE = 0x66df18, SCALE_DEFAULT = 0x66d8d0,  // floats
    LIGHT_STEP = 0x66df14,      // float: the light's angle per facing step
    LIGHT_TURN = 0x8e9f40,      // float: taken off the light's angle
    SHEATH_LATCH = 0x8cdbf4,
    SHEATH_DATA = 0x6eef7c,
    MOVING_X = 0x68e564, MOVING_Y = 0x68e568, MOVING_VEH = 0x68e56c,  // a unit drawn away from its square (x -1: none)
};

static int32_t *g32(uint32_t addr) { return (int32_t *)game_at(addr); }
static float *gfloat(uint32_t addr) { return (float *)game_at(addr); }
static uint32_t float_bits(float f) {
    uint32_t b;
    memcpy(&b, &f, 4);
    return b;
}
// The light the draws turn into the model's frame: (-1, 1, 1) / sqrt(3), as the float bits the original stores.
static const uint32_t LIGHT_DIR[3] = {0xbf13cd36, 0x3f13cd36, 0x3f13cd36};
static const float UP[3] = {0.0f, 0.0f, 1.0f};

int vehdraw_slope_index(const int corner[4]) {
    return ((corner[0] * 7 + corner[1]) * 7 + corner[2]) * 7 + corner[3] - 400;
}
static const float *slope(int table, const int corner[4]) {
    return (const float *)game_at(SLOPE_TABLES + table * SLOPE_TABLE_SIZE + 12u * (uint32_t)vehdraw_slope_index(corner));
}

// A square's ground normal from its corner heights: the four triangles' normals added (0 and 1, then 2, then 3) and
// normalized.
static void square_normal(const int corner[4], float out[3]) {
    game_vec_add(slope(0, corner), slope(1, corner), out);
    game_vec_add(out, slope(2, corner), out);
    game_vec_add(out, slope(3, corner), out);
    game_vec_normalize(out, out);
}

// Whether a unit on square (x, y) leans with the ground: on land, unless it is infantry with a gun.
static int leans(int veh, int x, int y) {
    const struct map_tile *t = &(*game_map)[*game_map_half_width * y + (x >> 1)];
    if ((t->climate & 0xe0) < 0x60) return 0;
    const struct unit_proto *P = &game_protos[game_vehs[veh].proto];
    return P->chassis != 0 || game_weapons[P->weapon].mode >= 3;
}

static int wrap_x(int x) {
    if (!(*game_map_flat & 1)) {
        if (x < 0) x += *game_map_width;
        else if (x >= *game_map_width) x -= *game_map_width;
    }
    return x;
}

// The ground's normal at the edge a unit crosses towards its facing, from the slope entries of the squares the
// edge touches. An even facing (a side) adds two: triangle 1 of the unit's square and triangle 3 of the square ahead,
// whichever side it is (the original's choice). An odd facing (a corner) adds eight, in the original's order.
static void edge_normal(int facing, const int h[9][4], float m[3]) {
    // {table, square} pairs, the first two added together and then each of the rest to the sum.
    static const int8_t odd[4][8][2] = {
        {{1, 8}, {2, 8}, {2, 0}, {3, 0}, {3, 1}, {0, 1}, {0, 2}, {1, 2}},  // facing 1
        {{2, 8}, {3, 8}, {3, 2}, {0, 2}, {0, 3}, {1, 3}, {1, 4}, {2, 4}},  // 3
        {{3, 8}, {0, 8}, {0, 4}, {1, 4}, {1, 5}, {2, 5}, {2, 6}, {3, 6}},  // 5
        {{0, 8}, {1, 8}, {1, 6}, {2, 6}, {2, 7}, {3, 7}, {3, 0}, {0, 0}},  // 7
    };
    if (!(facing & 1)) {
        game_vec_add(slope(3, h[facing]), slope(1, h[8]), m);
        return;
    }
    const int8_t(*e)[2] = odd[facing >> 1];
    game_vec_add(slope(e[0][0], h[e[0][1]]), slope(e[1][0], h[e[1][1]]), m);
    for (int i = 2; i < 8; i++) game_vec_add(m, slope(e[i][0], h[e[i][1]]), m);
}

// What the camera writes: its globals and the clock. (MapWin_get_relative_alt also fills the Console's corner cache,
// the same for both runs of a check.)
static void view_writes(struct hook_writes *w) {
    hooks_writes_add(w, game_at(VIEW_VEH), 4);
    hooks_writes_add(w, game_at(VIEW_FACING), 4);
    hooks_writes_add(w, game_at(VIEW_DIRECTION), 4);
    hooks_writes_add(w, game_at(VIEW_NEAR), VIEW_EDGE + 12 - VIEW_NEAR);
    hooks_writes_add(w, game_at(VIEW_MIDDLE), 12);
    hooks_writes_add(w, anim_clock(), 4);
}

extern struct hook_module vehdraw_module;

SHADOW_WRITER(&vehdraw_module, void, vehdraw_view, (int veh, int facing, int steps, int flags), (veh, facing, steps, flags),
              view_writes(&w_), "%d, %d, %d, %d", veh, facing, steps, flags)

// The camera for a unit moving across a square edge in `steps` steps (the move animation, 0x55abe5): the ground's
// normal at the unit's square, at the edge towards its facing and at the square ahead (each straight up off land or
// for infantry with a gun), and the per-step change from the first to the second over the first half of the steps and
// from the second to the third over the rest, scaled by k. Bit 0 of flags first takes the stack's drawn unit. The
// clock is set to 1. A facing outside 0..7 reads past the original's tables and its own stack, so the original is run.
void vehdraw_view(int veh, int facing, int steps, int flags) {
    if ((unsigned)facing > 7) {
        orig_vehdraw_view(veh, facing, steps, flags);
        return;
    }
    if (flags & 1) veh = game_veh_draw_pick(veh);
    *g32(VIEW_DIRECTION) = steps;
    *g32(VIEW_VEH) = veh;
    *g32(VIEW_FACING) = (facing - 3) & 7;
    int h[9][4], x = 0, y = 0;
    for (int t = 0; t < 9; t++) {
        x = wrap_x(g32(TILE_DX)[t] + *game_veh_lift_x);
        y = g32(TILE_DY)[t] + *game_veh_lift_y;
        for (int c = 0; c < 4; c++) h[t][c] = game_mapwin_relative_alt(game_at(CONSOLE), x, y, c + 1);
    }
    float middle[3], ahead[3], edge[3];
    if (leans(veh, x, y)) square_normal(h[8], middle);
    else memcpy(middle, UP, 12);
    int fx = wrap_x(g32(TILE_DX)[facing] + *game_veh_lift_x), fy = g32(TILE_DY)[facing] + *game_veh_lift_y;
    *anim_clock() = 1;
    if (leans(veh, fx, fy)) square_normal(h[facing], ahead);
    else memcpy(ahead, UP, 12);
    if (leans(veh, fx, fy)) edge_normal(facing, h, edge);
    else memcpy(edge, UP, 12);
    game_vec_normalize(edge, edge);
    float *near = gfloat(VIEW_NEAR), *far = gfloat(VIEW_FAR);
    game_vec_sub(edge, middle, near);
    game_vec_sub(ahead, edge, far);
    int half = steps >> 1;
    game_vec_scale(near, (float)((long double)*gfloat(VIEW_STEP_SCALE) / half), near);
    game_vec_scale(far, (float)((long double)*gfloat(VIEW_STEP_SCALE) / (steps - half)), far);
    memcpy(gfloat(VIEW_MIDDLE), middle, 12);
    memcpy(gfloat(VIEW_EDGE), edge, 12);
}

// The Model's scale for a draw: the map's zoom ratio, or the zoom argument's default.
static float draw_scale(int zoom) {
    if (*g32(ZOOM_NUM) > 0) return (float)((long double)*g32(ZOOM_NUM) * *gfloat(SCALE_BASE) / *g32(ZOOM_DEN));
    return (float)((long double)(zoom + 16) * *gfloat(SCALE_BASE) * *gfloat(SCALE_DEFAULT));
}
// How far the model's centre lies right of and below the square's corner.
static int draw_offset(int zoom) {
    if (*g32(ZOOM_NUM) > 0) return *g32(ZOOM_NUM) * 50 / *g32(ZOOM_DEN);
    return (zoom * 5 + 80) * 5 * 2 / 16;
}

// What both draws begin with, for the ground normal `up`: the model turned to stand on it, the light (its constant
// copied, the light turned into the model's frame), the Model's mode, and the eye along the turned up axis.
static void draw_frame(const float up[3], const uint32_t light_in[3], float rot[9], float eye[3]) {
    float inv[9], light[3];
    vehdraw_mat_from_up(up, rot);
    memcpy(game_at(LIGHT_COPY), light_in, 12);
    game_mat_inverse(rot, inv);
    game_mat_apply(inv, (const float *)LIGHT_DIR, light);
    memcpy(game_at(LIGHT_LOCAL), light, 12);
    game_model_set_mode(game_at(MAP_MODEL), game_at(MODEL_MODE));
    for (int i = 0; i < 3; i++) eye[i] = (float)((long double)rot[6 + i] * *gfloat(EYE_DISTANCE));
}

static void light(int facing) {
    float angle = (float)((long double)facing * *gfloat(LIGHT_STEP) - *gfloat(LIGHT_TURN));
    game_model_light(game_at(MAP_MODEL), float_bits(angle), 0, 0);
}

// What both draws end with: the probability sheath's shimmer drawn over the unit, or the Model flushed.
static void draw_sheath(int veh, void *buf, int x, int y, int mode) {
    void *m = game_at(MAP_MODEL);
    const struct veh *V = &game_vehs[veh];
    const struct unit_proto *P = &game_protos[V->proto];
    if (P->armor != 5) {
        game_model_flush(m, 0);
        return;
    }
    *g32(SHEATH_LATCH) = 0;
    game_model_build_armor(V->faction, P->chassis, P->weapon, 5, 1, m);
    game_model_draw_special(m, buf, x, y, 0x18, game_at(SHEATH_DATA), mode);
}

// A unit in the middle of a move (game_veh_draw's flag 0x20): the ground normal at step `step` of the view
// vehdraw_view made, the unit of that view, the clock advanced after the model is built.
void vehdraw_draw(void *buf, int x, int y, int step, int zoom) {
    uint32_t light_in[3];
    memcpy(light_in, game_at(LIGHT_IN), 12);
    int half = *g32(VIEW_DIRECTION) >> 1;
    float base[3], delta[3], up[3], rot[9], eye[3];
    if (step > half) {
        step -= half;
        memcpy(base, gfloat(VIEW_EDGE), 12);
        memcpy(delta, gfloat(VIEW_FAR), 12);
    } else {
        memcpy(base, gfloat(VIEW_MIDDLE), 12);
        memcpy(delta, gfloat(VIEW_NEAR), 12);
    }
    game_vec_scale(delta, (float)step, delta);
    game_vec_add(delta, base, up);
    game_vec_normalize(up, up);
    draw_frame(up, light_in, rot, eye);
    void *m = game_at(MAP_MODEL);
    game_model_scale(m, float_bits(draw_scale(zoom)));
    game_model_view(m, eye, rot);
    game_model_scale(m, float_bits(draw_scale(zoom)));
    light(*g32(VIEW_FACING));
    int veh = *g32(VIEW_VEH);
    game_vehdraw_construct_vehicle(veh, m);
    ++*anim_clock();
    int ox = draw_offset(zoom) + x, oy = draw_offset(zoom) + y;
    game_model_draw(m, buf, ox, oy, 1);
    draw_sheath(veh, buf, ox, oy, 0);
}

// A unit standing on its square (game_veh_draw's default): leaning with the ground if `tilt` is set, at its own
// facing; flag 0x2000 gives the Model's draw mode 3 (else 1) and the sheath's mode 2.
void vehdraw_draw_tilt(void *buf, int veh, int x, int y, int flags, int zoom, int tilt) {
    if (!buf) return;
    uint32_t light_in[3];
    memcpy(light_in, game_at(LIGHT_IN), 12);
    if (flags & 1) veh = game_veh_draw_pick(veh);
    int sx, sy;
    if (*g32(MOVING_X) != -1 && *g32(MOVING_VEH) == veh) sx = *g32(MOVING_X), sy = *g32(MOVING_Y);
    else sx = game_vehs[veh].x, sy = game_vehs[veh].y;
    int facing = (int8_t)((const uint8_t *)&game_vehs[veh])[0x29];
    if (facing == -1) facing = 0;
    float up[3], rot[9], eye[3];
    if (tilt && leans(veh, sx, sy)) {
        int h[4];
        for (int c = 0; c < 4; c++) h[c] = game_mapwin_relative_alt(game_at(CONSOLE), sx, sy, c + 1);
        square_normal(h, up);
    } else {
        memcpy(up, UP, 12);
    }
    draw_frame(up, light_in, rot, eye);
    void *m = game_at(MAP_MODEL);
    game_model_scale(m, float_bits(draw_scale(zoom)));
    game_model_view(m, eye, rot);
    game_vehdraw_construct_vehicle(veh, m);
    light((facing - 3) & 7);
    int ox = draw_offset(zoom) + x, oy = draw_offset(zoom) + y;
    game_model_draw(m, buf, ox, oy, ((flags & 0x2000) | 0x1000) >> 12);
    draw_sheath(veh, buf, ox, oy, (flags >> 12) & 2);
}

// ---- The turn before a move (0x4bf8d0, 0x4bfc70) ----------------------------------------------------------

enum {
    TURN_STEP = 0x8cc258,     // float: the light's angle per frame of the turn (negative turning back)
    TURN_FROM = 0x8cc260,     // float: the angle the turn starts from
    TURN_FULL = 0x66df10,     // float: a full turn (eight light steps)
    TURN_FRAMES = 0x66df0c,   // float: frames per speed and radian
};

// The turn's frames from light angle `from` to `to` the shorter way round (`full` a whole turn, `k` frames per speed and
// radian), and the step per frame put in *step. Of the two ways, the one computed from the larger angle first is rounded to
// a float and the other is left unrounded on the x87 stack (long double here), as the original does; the frame count is
// speed times the chosen way times k, truncated, and the step is the chosen way over it, negated when it is the rounded one.
int vehdraw_turn_frames(float from, float to, int speed, float full, float k, float *step) {
    volatile float stored;  // rounded through memory, as the original's fstp (gcc's excess precision would keep it wide)
    long double other;
    if (from > to) {
        stored = (float)((long double)from - to);
        other = (long double)to + full - from;
    } else {
        other = (long double)to - from;
        stored = (float)((long double)from + full - to);
    }
    int frames;
    if (stored < other) {
        frames = (int)((long double)speed * stored * k);
        *step = (float)-(stored / (long double)frames);
    } else {
        frames = (int)((long double)speed * other * k);
        *step = (float)(other / frames);
    }
    return frames;
}

// The turn of a unit standing on the lift square (game_veh_lift_x, _y) from its facing to `facing`, which the move
// animation (veh_scoot, 0x55aa2a) shows before the unit moves: the unit's facing set (its old one, -1 read as 0, kept
// for the angle), the Model turned to stand on the square's ground (straight up off land or for infantry with a gun),
// the light and the eye as the draws set them, and the view. The turn goes the shorter way round: the angle from the old
// facing's light angle to the new one's, `speed` times it times a constant in frames (truncated), and the step per
// frame (vehdraw_turn_frames). Answers the frame count. Bit 0 of flags first takes the stack's drawn unit. The two light
// angles are stored as floats, the first in TURN_FROM.
int vehdraw_turn(int veh, int facing, int speed, int flags) {
    uint32_t light_in[3];
    memcpy(light_in, game_at(LIGHT_IN), 12);
    if (flags & 1) veh = game_veh_draw_pick(veh);
    *g32(VIEW_VEH) = veh;
    int x = *game_veh_lift_x, y = *game_veh_lift_y;
    int8_t *facing_byte = (int8_t *)&game_vehs[veh] + 0x29;
    int old = *facing_byte;
    if (old == -1) old = 0;
    *facing_byte = (int8_t)facing;
    float up[3], rot[9], eye[3];
    if (leans(veh, x, y)) {
        int h[4];
        for (int c = 0; c < 4; c++) h[c] = game_mapwin_relative_alt(game_at(CONSOLE), x, y, c + 1);
        square_normal(h, up);
    } else {
        memcpy(up, UP, 12);
    }
    draw_frame(up, light_in, rot, eye);
    game_model_view(game_at(MAP_MODEL), eye, rot);
    volatile float from = (float)((long double)((old - 3) & 7) * *gfloat(LIGHT_STEP));
    *gfloat(TURN_FROM) = from;
    volatile float to = (float)((long double)((facing - 3) & 7) * *gfloat(LIGHT_STEP));
    return vehdraw_turn_frames(from, to, speed, *gfloat(TURN_FULL), *gfloat(TURN_FRAMES), gfloat(TURN_STEP));
}

// A frame of that turn (game_veh_draw's flag 0x10): the turned unit (the view's) drawn at frame `step`, its light at the
// start angle plus `step` steps, with the scale and place the other draws use and the sheath's shimmer (mode 0) after.
void vehdraw_draw_turn(void *buf, int x, int y, int step, int zoom) {
    int veh = *g32(VIEW_VEH);
    void *m = game_at(MAP_MODEL);
    game_model_scale(m, float_bits(draw_scale(zoom)));
    float angle = (float)((long double)step * *gfloat(TURN_STEP) + *gfloat(TURN_FROM) - *gfloat(LIGHT_TURN));
    game_model_light(m, float_bits(angle), 0, 0);
    int ox = draw_offset(zoom) + x, oy = draw_offset(zoom) + y;
    *g32(SHEATH_LATCH) = 0;
    game_vehdraw_construct_vehicle(veh, m);
    game_model_draw(m, buf, ox, oy, 1);
    draw_sheath(veh, buf, ox, oy, 0);
}

// ---- Shadow mode -----------------------------------------------------------------------------------------

// The memory a builder may write: the Model object, the clock, and its part slots' heap blocks as one span from
// the lowest block to the end of the highest (they are allocated in a row; a span over 1 MB means they are not,
// and is left out with a note).
static void model_writes(struct hook_writes *w, void *m) {
    hooks_writes_add(w, m, MODEL_SIZE);
    hooks_writes_add(w, anim_clock(), 4);
    static const size_t sizes[3] = {1, 12, 36};
    uintptr_t lo = UINTPTR_MAX, hi = 0;
    void *const *slots = (void *const *)((char *)m + MODEL_PART_PTRS);
    for (int i = 0; i < MODEL_PARTS * 3; i++) {
        uintptr_t p = (uintptr_t)slots[i];
        if (!p) continue;
        if (p < lo) lo = p;
        if (p + sizes[i % 3] > hi) hi = p + sizes[i % 3];
    }
    if (hi <= lo) return;
    if (hi - lo > 0x100000) {
        static int noted;
        if (!noted++) fprintf(stderr, "vehdraw: a Model's part blocks span %#lx bytes; left out of checks\n",
                              (unsigned long)(hi - lo));
        return;
    }
    hooks_writes_add(w, (void *)lo, hi - lo);
}

extern struct hook_module vehdraw_module;

SHADOW_WRITER(&vehdraw_module, void, vehdraw_construct_vehicle, (int a, void *b), (a, b), model_writes(&w_, b),
              "%d", a)
SHADOW_WRITER(&vehdraw_module, void, model_build_abil, (uint32_t a, void *b, int c), (a, b, c), model_writes(&w_, b),
              "%#x, %d", (unsigned)a, c)
SHADOW_WRITER(&vehdraw_module, void, model_build_chassis, (int a, int b, int c, int d, int e, void *f),
              (a, b, c, d, e, f), model_writes(&w_, f), "%d, %d, %d, %d, %d", a, b, c, d, e)
SHADOW_WRITER(&vehdraw_module, void, model_build_weapon, (int a, int b, int c, void *d), (a, b, c, d),
              model_writes(&w_, d), "%d, %d, %d", a, b, c)
SHADOW_WRITER(&vehdraw_module, void, model_build_armor, (int a, int b, int c, int d, int e, void *f),
              (a, b, c, d, e, f), model_writes(&w_, f), "%d, %d, %d, %d, %d", a, b, c, d, e)
SHADOW_WRITER(&vehdraw_module, void, model_build_reactor, (int a, int b, int c, int d, int e, void *f),
              (a, b, c, d, e, f), model_writes(&w_, f), "%d, %d, %d, %d, %#x", a, b, c, d, e)
SHADOW_WRITER(&vehdraw_module, void, vehdraw_mat_from_up, (const float *a, float *b), (a, b),
              (WRITES(b, 9 * sizeof(float)), WRITES(game_at(MAT_ANGLES), 3 * sizeof(float))), "%a, %a, %a", (double)a[0],
              (double)a[1], (double)a[2])

// Up vectors for the sweep: level ground and every tilt the map's slopes give (components from a small set, with
// zeros, which the original tests for, signed zeros, a NaN, an infinity and a denormal).
static void mat_sweep(unsigned s) {
    static const uint32_t parts[] = {0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0x3e800000,
                                     0xbe99999a, 0x40400000, 0x3c23d70a, 0x7fc00000, 0x7f800000, 0x00000001,
                                     0x3f3504f3, 0xc1200000, 0x3a83126f, 0x3f7fffff};
    enum { N = sizeof parts / sizeof parts[0] };
    float out[9];
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) {
            float up[3] = {bits_float(parts[i]), bits_float(parts[j]), bits_float(parts[(s + (unsigned)(i * N + j)) % N])};
            check_vehdraw_mat_from_up(up, out);
        }
    for (int k = 0; k < 64; k++) {  // and a slice of arbitrary ones
        uint32_t r = (s * 64 + (unsigned)k) * 2654435761u;
        float up[3] = {(float)(int)(r % 2001) / 1000.0f - 1.0f, (float)(int)((r >> 11) % 2001) / 1000.0f - 1.0f,
                       (float)(int)((r >> 21) % 1001) / 1000.0f};
        check_vehdraw_mat_from_up(up, out);
    }
}

SHADOW_WRITER(&vehdraw_module, void, vehdraw_projection, (void), (), hooks_writes_add(&w_, game_at(SLOPE_TABLES), 4 * SLOPE_TABLE_SIZE), "%s", "")

// Whether a Model has all its part slots (it has been reset since it was built).
static int model_ready(void *m) {
    void *const *slots = (void *const *)((char *)m + MODEL_PART_PTRS);
    for (int i = 0; i < MODEL_PARTS * 3; i++)
        if (!slots[i]) return 0;
    return 1;
}

// One slice of every builder's inputs a turn, into the map's Model with a few slot counts (0, partly full, and
// near the end, where adds stop) and clock values; ids run one past each end of their tables.
static void vehdraw_sweep(void) {
    static unsigned slice;
    unsigned s = slice++;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    mat_sweep(s);
    void *m = game_at(MAP_MODEL);
    if (!model_ready(m)) {
        hooks_sweeping = sweeping;
        return;
    }
    int32_t count = *part_count(m), clock = *anim_clock();
    static const int32_t starts[3] = {0, 37, 196};
    *part_count(m) = starts[s % 3];
    *anim_clock() = (int32_t)(s * 7919u) & 0x7fffffff;

    int faction = (int)(s % 10) - 1;  // -1..8
    int reactor = (int)(s % 5);
    for (int chassis = -1; chassis <= 9; chassis++)
        for (int weapon = -1; weapon <= 26; weapon++) {
            check_model_build_weapon(faction, chassis, weapon, m);
            for (int armor = -1; armor <= 14; armor++) check_model_build_chassis(faction, chassis, weapon, armor, reactor, m);
        }
    int owner = (int)(s % 8);
    for (int chassis = -1; chassis <= 9; chassis++)
        for (int k = 0; k < 4; k++) {
            int weapon = (int)((s * 4 + (unsigned)k) % 28) - 1;
            for (int armor = -1; armor <= 14; armor++)
                for (int flag = 0; flag <= 1; flag++) check_model_build_armor(owner, chassis, weapon, armor, flag, m);
            for (int r = 0; r <= 4; r++) {
                check_model_build_reactor(owner, chassis, weapon, r, 0, m);
                check_model_build_reactor(owner, chassis, weapon, r, 0x8000, m);
            }
        }
    for (int f = 0; f < 8; f++) {
        check_model_build_abil(0, m, f);
        check_model_build_abil(0xffffffffu, m, f);
        for (int bit = 0; bit < 32; bit++) check_model_build_abil(1u << bit, m, f);
        check_model_build_abil((uint32_t)(s * 2654435761u), m, f);
    }
    for (int veh = 0; veh < *game_veh_count; veh++) check_vehdraw_construct_vehicle(veh, m);

    // The slope tables for the map's RenderScale and two others, then put back as they were.
    static uint8_t tables[4 * SLOPE_TABLE_SIZE];
    int32_t *rs = (int32_t *)game_at(RENDER_SCALE), rs0 = *rs;
    memcpy(tables, game_at(SLOPE_TABLES), sizeof tables);
    static const int32_t scales[] = {0, 1, -7, 13, 52, 100000000};
    for (int k = 0; k < 2; k++) {
        *rs = k ? scales[s % 6] : rs0;
        check_vehdraw_projection();
    }
    *rs = rs0;
    memcpy(game_at(SLOPE_TABLES), tables, sizeof tables);

    // The camera around a quarter of the units (another quarter each turn), off the map's top and bottom rows, at
    // every facing and a few step counts, with and without the stack's drawn unit; its globals are put back after.
    uint8_t view_save[VIEW_EDGE + 12 - VIEW_NEAR], middle_save[12];
    int32_t veh_save = *g32(VIEW_VEH), facing_save = *g32(VIEW_FACING), dir_save = *g32(VIEW_DIRECTION);
    memcpy(view_save, game_at(VIEW_NEAR), sizeof view_save);
    memcpy(middle_save, game_at(VIEW_MIDDLE), 12);
    int32_t lx = *game_veh_lift_x, ly = *game_veh_lift_y;
    static const int steps[] = {2, 8, 16, 1, 0, 5, -3, 9};
    for (int veh = (int)(s % 4); veh < *game_veh_count; veh += 4) {
        if (game_vehs[veh].y < 1 || game_vehs[veh].y >= *game_map_height - 1) continue;
        *game_veh_lift_x = game_vehs[veh].x, *game_veh_lift_y = game_vehs[veh].y;
        for (int facing = 0; facing < 8; facing++)
            check_vehdraw_view(veh, facing, steps[(s + (unsigned)facing) % 8], (facing & 3) == 3 ? 3 : 2);
    }
    *game_veh_lift_x = lx, *game_veh_lift_y = ly;
    *g32(VIEW_VEH) = veh_save, *g32(VIEW_FACING) = facing_save, *g32(VIEW_DIRECTION) = dir_save;
    memcpy(game_at(VIEW_NEAR), view_save, sizeof view_save);
    memcpy(game_at(VIEW_MIDDLE), middle_save, 12);

    *part_count(m) = count;
    *anim_clock() = clock;
    hooks_sweeping = sweeping;
}

static const struct hook vehdraw_hooks[] = {
    HOOK(0x4c1d20, vehdraw_construct_vehicle, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),  // push ebp; mov ebp, esp; sub esp, 8
    HOOK(0x4c2030, model_build_abil, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x4d, 0x10),     // ...; push ecx; mov ecx, [ebp+16]
    HOOK(0x4c2470, model_build_chassis, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x4d, 0x08),  // ...; push ecx; mov ecx, [ebp+8]
    HOOK(0x4c2cf0, model_build_weapon, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x68),         // ...; sub esp, 0x68
    HOOK(0x4c3090, model_build_armor, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x14),          // ...; mov ecx, [ebp+20]
    HOOK(0x4c3800, model_build_reactor, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x14),        // ...; mov eax, [ebp+20]
    HOOK(0x4bfe00, vehdraw_view, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x14, 0x01, 0x00, 0x00),  // ...; sub esp, 0x114
    // The draws write pixels through the Model's methods: no shadow check, the same code in on and shadow mode, checked by
    // tests/scenes/vehdraw_map.scene (as a rebuilt screen is).
    UI_HOOK(0x4c0f50, vehdraw_draw, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x78),                         // ...; sub esp, 0x78
    UI_HOOK(0x4c12a0, vehdraw_draw_tilt, 0x55, 0x8b, 0xec, 0x81, 0xec, 0xa8, 0x00, 0x00, 0x00),  // ...; sub esp, 0xa8
    // The turn before a move: reached only from veh_scoot (held in a check), and its frame's draw, checked the same way.
    UI_HOOK(0x4bf8d0, vehdraw_turn, 0x55, 0x8b, 0xec, 0x81, 0xec, 0xa0, 0x00, 0x00, 0x00),       // ...; sub esp, 0xa0
    UI_HOOK(0x4bfc70, vehdraw_draw_turn, 0x55, 0x8b, 0xec, 0xa1, 0x6c, 0x1e, 0x69, 0x00),        // ...; mov eax, [0x691e6c]
    HOOK(0x4c1b10, vehdraw_projection, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x7c),         // ...; sub esp, 0x7c
    // The art loader calls the tables' builder through a thunk, a lone jmp: hooked by its bytes to the same entry.
    {0x4c1d10, (const uint8_t[]){0xe9, 0xfb, 0xfd, 0xff, 0xff}, 5, (void *)vehdraw_projection,
     (void *)shadow_vehdraw_projection, &(void *){0}, &(struct hook_stats){"vehdraw_projection_thunk"}, 0, 1},
    HOOK(0x4bf740, vehdraw_mat_from_up, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x6c),        // ...; sub esp, 0x6c
};
// The unit text module is swept along with this one: the game calls its functions only to draw the player's units.
extern struct hook_module unittext_module;
struct hook_module vehdraw_module = {"vehdraw", vehdraw_hooks, HOOK_COUNT(vehdraw_hooks), vehdraw_sweep, &unittext_module, -1};
