// The unit renderer: the model builders, the functions that put a vehicle's 3D parts (chassis, weapon, armor,
// reactor, abilities) into a Model object, which the map's unit drawing, the design workshop, the base screen's
// unit view, the production picker and the Datalink's part pages then draw; and the map's own drawing of units: the
// slope tables (0x4c1b10, and the thunk the art loader calls it through, 0x4c1d10), the camera of a unit's move
// animation (vehdraw_view, 0x4bfe00), the turn a unit makes before it moves (vehdraw_turn, 0x4bf8d0) and the three draws
// game_veh_draw makes (0x4c0f50 for a unit in mid-move, 0x4c12a0 for one standing, 0x4bfc70 for a frame of the turn).
// Reimplemented from terranx.exe 2.0's disassembly (0x4bf740..0x4c3896). The build-everything helper (0x4c2360), which
// nothing calls, is rebuilt and swept like the builders it calls. The dead third standing draw (0x4c1740, no callers) is
// a UI_HOOK checked by vehdraw_map.scene's `vd_own` steps.
//
// Also here, the map's drawing of a unit and a base (0x5592d0..0x55b738): veh_draw (0x5594f0), the picture of a unit (a 3D
// model through the draws above, or a flat sprite for native life and the like), its flag, health bar and order letter, or
// a small box zoomed far out; veh_draw_pick (0x5593e0), the unit of a stack the map shows; base_draw (0x55af20), a base's
// picture and population label; and the method of the two label font caches (0x93fb88 for units, 0x93fae8 for bases) that
// both call, fontcache_get (0x5592d0), which keeps three fonts by size and sets up the least recently used slot anew
// (font_init) on a miss. The caches' constructor (0x559290) is helpers.c's; their destructor (0x55b740) stays the original's. veh_draw_pick
// reads only and has a shadow check, swept over every unit; the rest draw (and font_init makes GDI fonts), so they have no
// check and are compared by tests/scenes/mapdraw.scene, whose md_ steps hash many draws each into a state region.
// Where the original differs from what one might expect, kept here: a unit's picture is drawn at (x, y) but its flag and
// label are moved by the picture row's offset; the order letter is copied into a 4-byte stack buffer whose second and third
// bytes are then cleared, so only the first letter of the label shows (doubled for a bracket); a base's marker answers
// what the fill answers, the full draw 1.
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
#include "base.h"
#include "bufimg.h"
#include "bufobj.h"
#include "buffer.h"
#include "font.h"
#include "game.h"
#include "shadow.h"
#include "sprite.h"
#include "strlist.h"
#include "tech.h"
#include "text.h"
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

// Every part of a design (0x4c2360, cdecl; nothing in the game calls it): construct_vehicle's default case with the parts
// given, the probe team's speeder with weak armor drawn as infantry.
void model_build_all(int faction, int chassis, int weapon, int armor, int reactor, uint32_t abilities, void *m) {
    *part_count(m) = 0;
    if (weapon == WEAPON_PROBE_TEAM && chassis == 1 && game_armor[armor].defense <= 1) chassis = 0;
    model_build_chassis(faction, chassis, weapon, armor, reactor, m);
    model_build_weapon(faction, chassis, weapon, m);
    model_build_abil(abilities, m, faction);
    model_build_armor(faction, chassis, weapon, armor, 0, m);
    model_build_reactor(faction, chassis, weapon, reactor, abilities, m);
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
    OWN_BUFFER = 0x8cc298,      // the dead draw's Buffer (bits at 0x50, 0x8cc2e8)
    OWN_PALETTE = 0x94c590,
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
    if (flags & 1) veh = veh_draw_pick(veh);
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
    if (flags & 1) veh = veh_draw_pick(veh);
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

// 0x4c1740 (nothing calls it): a third standing draw, in its own terms: the unit at (x, y) of `buf` with no offset,
// scaled num / den, leaning with its square's ground when `tilt` is set and the square is land (whatever the unit),
// at its own square (no move in progress is looked at). The light is turned into the model's frame from the light
// words themselves (0x687ad8), not the fixed direction the other draws use. The Buffer at 0x8cc298 is set up (200 x 200,
// synced to the palette) the first time, though nothing draws into it. Flag 1 takes the stack's drawn unit; flag 0x2000
// gives draw mode 3 (else 1) and the sheath's mode 2.
void vehdraw_draw_own(void *buf, int veh, int x, int y, int flags, int num, int den, int tilt) {
    if (!buf) return;
    uint32_t light_in[3];
    memcpy(light_in, game_at(LIGHT_IN), 12);
    if (flags & 1) veh = veh_draw_pick(veh);
    int sx = game_vehs[veh].x, sy = game_vehs[veh].y;
    int facing = (int8_t)((const uint8_t *)&game_vehs[veh])[0x29];
    if (facing == -1) facing = 0;
    float up[3], rot[9], inv[9], light_local[3], eye[3];
    if (tilt && ((*game_map)[*game_map_half_width * sy + (sx >> 1)].climate & 0xe0) >= 0x60) {
        int h[4];
        for (int c = 0; c < 4; c++) h[c] = game_mapwin_relative_alt(game_at(CONSOLE), sx, sy, c + 1);
        square_normal(h, up);
    } else {
        memcpy(up, UP, 12);
    }
    vehdraw_mat_from_up(up, rot);
    memcpy(game_at(LIGHT_COPY), light_in, 12);
    game_mat_inverse(rot, inv);
    game_mat_apply(inv, (const float *)light_in, light_local);
    memcpy(game_at(LIGHT_LOCAL), light_local, 12);
    void *m = game_at(MAP_MODEL);
    game_model_set_mode(m, game_at(MODEL_MODE));
    for (int i = 0; i < 3; i++) eye[i] = (float)((long double)rot[6 + i] * *gfloat(EYE_DISTANCE));
    game_model_scale(m, float_bits((float)((long double)num * *gfloat(SCALE_BASE) / den)));
    game_model_view(m, eye, rot);
    game_vehdraw_construct_vehicle(veh, m);
    light((facing - 3) & 7);
    struct game_buffer *own = game_at(OWN_BUFFER);
    if (!own->bits) {
        buffer_init(own, 200, 200, 0, NULL);
        buffer_sync_to_palette(own, (struct palette *)game_at(OWN_PALETTE));
    }
    game_model_draw(m, buf, x, y, ((flags & 0x2000) | 0x1000) >> 12);
    draw_sheath(veh, buf, x, y, (flags >> 12) & 2);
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
    if (flags & 1) veh = veh_draw_pick(veh);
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

// ---- The map's unit and base drawing -----------------------------------------------------------------------

enum {
    HIDDEN_VEH = 0x689f30,      // the unit the move animation draws itself (not drawn on the map), or -1
    SELECTED_VEH = 0x93928c,    // the Console's active unit
    BLINK_A = 0x939288, BLINK_B = 0x939294,  // both set while the active unit is drawn on top of its stack
    PICK_SCORE = 0x94a379,      // per sprite row (0x90 bytes): the stack's drawn unit is the one scoring most
    SPRITE_DX = 0x94a37e, SPRITE_DY = 0x94a386,  // per sprite row and frame: the picture's offset at zoom 0 (16 / 16)
    SPRITE_ROW = 0x90,
    UNIT_SPRITES = 0x7777a0,    // the flat pictures (rows from 9 up), 8 frames a row
    FLAG_SPRITES = 0x78b778,    // a unit's flag: per faction 7 morale levels, each bright and dimmed
    BASE_SPRITES = 0x76e590,    // pointers to the base pictures
    RIOT_SPRITE = 0x75ad88, RIOT_SPRITE_ALIEN = 0x791f98,
    SPRITE_TABLE = 0x6f107c,    // the colour table the pictures are drawn through
    FACTION_FILL = 0x68f9f0, FACTION_FLAG = 0x68fa10, FACTION_TEXT = 0x68fa30,  // colour per faction
    ORDER_LABELS = 0x96c880,    // per order (12 bytes): its label's entry in the string table
    FONT_FACE = 0x691b2c,       // char *: the face of the map's label fonts
    VEH_FONTS = 0x93fb88, BASE_FONTS = 0x93fae8,  // the two font caches
    VEH_FONT = 0x93fae0, BASE_FONT = 0x93fc24,    // the font each draw took last
    POP_RULE_1 = 0x94976c, POP_RULE_2 = 0x949770,  // the base sizes past which the picture grows
    NEIGHBOUR_DX = 0x66ef50, NEIGHBOUR_DY = 0x66ef74,
    STR_FAC_A = 0x68e570, STR_FAC_B = 0x68e57c, STR_FAC_C = 0x68e598, STR_FAC_D = 0x68e5ac, STR_FAC_E = 0x68e5b8,
    STR_LABEL_A = 0x68e588, STR_LABEL_B = 0x68e58c, STR_LABEL_C = 0x68e590, STR_LABEL_D = 0x68e594,
    STR_POP_ONE = 0x68e5a4, STR_POP_TWO = 0x68e5a8,
    PLAN_PROBE = 0xb, PLAN_ALIEN_HP = 0xc,
};

static int32_t gword(uint32_t addr) { return *(int32_t *)game_at(addr); }
static const char *gtext(uint32_t addr) { return game_at(addr); }
static struct game_sprite *sprite_at(uint32_t addr) { return game_at(addr); }
static uint8_t gbyte(uint32_t addr) { return *(uint8_t *)game_at(addr); }

int vehdraw_zoom_scale(int k, int zoom, int num, int den) { return num > 0 ? num * k / den : (zoom + 16) * k / 16; }
static int zscale(int k, int zoom) { return vehdraw_zoom_scale(k, zoom, gword(ZOOM_NUM), gword(ZOOM_DEN)); }

// The sprite scale (0x696d18) the zoom asks for: the pair if set, else zoom + 16 sixteenths.
static void zoom_sprite_scale(int zoom) {
    int num = gword(ZOOM_NUM);
    if (num > 0) game_sprite_scale[0] = num, game_sprite_scale[1] = gword(ZOOM_DEN);
    else game_sprite_scale[1] = 16, game_sprite_scale[0] = zoom + 16;
}
static void unit_sprite_scale(void) { game_sprite_scale[0] = game_sprite_scale[1] = 1; }

// Whether the faction's search key is the one at `addr` (the box and text colours of one faction's labels).
static int faction_is(int faction, uint32_t addr) { return !strcmp(game_faction_defs[faction].search_key, gtext(addr)); }

void vehdraw_marker_rect(int x, int y, int zoom, int num, int den, int flags, int32_t r[4]) {
    int right = x + vehdraw_zoom_scale(100, zoom, num, den), bottom = y + vehdraw_zoom_scale(50, zoom, num, den);
    int left, top;
    if (!(flags & 0x200)) {
        int d = vehdraw_zoom_scale(8, zoom, num, den);
        left = x + d, right -= d, top = y + d, bottom -= d;
    } else {
        left = x - 2, right += 2, top = y - 2, bottom += 2;
    }
    int q = (bottom - top) / 4;
    top += q, bottom += q;
    int h = (right - left - bottom + top) / 2;
    r[0] = left + h, r[1] = top, r[2] = right - h, r[3] = bottom;
}

void basedraw_marker_rect(int x, int y, int zoom, int num, int den, int flags, int32_t r[4]) {
    int bottom = y + vehdraw_zoom_scale(50, zoom, num, den), right = x + vehdraw_zoom_scale(100, zoom, num, den);
    int left, top, e;
    if (!(flags & 0x200)) {
        int d = vehdraw_zoom_scale(4, zoom, num, den);
        left = x + d, right -= d, bottom -= d, top = y + d;
        e = d;
    } else {
        left = x - 2, right += 2, top = y - 2, bottom += 2;
        e = 2;
    }
    int h = (right - bottom - left + top) / 2;
    left += h, right -= h;
    int g = vehdraw_zoom_scale(6, zoom, num, den) - e;
    r[0] = left, r[1] = top + g, r[2] = right, r[3] = bottom + g;
}

int vehdraw_health_colour(int max, int damage) {
    int c = 0xf9;
    if (damage < max * 2 / 3) c = 0xfb;
    if (damage < max / 3 || !damage) c = 0xfa;
    return c;
}

int basedraw_size(int pop, int rule1, int rule2) {
    if (pop < 4) return 0;
    if (pop < (rule1 + 1 > 7 ? rule1 + 1 : 7)) return 1;
    if (pop < (rule2 + 1 > 10 ? rule2 + 1 : 10)) return 2;
    return 3;
}

// The box of a unit or base drawn as a small marker (zoomed far out): a frame, in colour 0x2c for one faction's file
// name and 0 for the rest, around the faction's colour.
static int marker(struct game_buffer *buf, int32_t r[4], int faction, int frame) {
    buffer_box_rect(buf, r, frame, frame);
    r[0]++, r[2]--, r[1]++, r[3]--;
    return buffer_fill_rect(buf, r, ((int32_t *)game_at(FACTION_FILL))[faction]);
}

struct fontcache {
    struct font fonts[3];
    int32_t size[3], flags[3];
    int32_t order[3];  // the slots from least to most recently used
};
_Static_assert(sizeof(struct fontcache) == 0x9c, "layout of the map's font cache");

// The cache's font of the size a zoom gives (num / den of the zoom's, 11 for 10) and `flags`: a slot holding it is
// made the most recently used; else the least recently used one is set up anew (font_init) for it.
struct font *UI_THIS fontcache_get(struct fontcache *fc, int zoom, int num, int den, int flags) {
    int size = zscale(50, zoom) * num / den;
    if (size == 10) size = 11;
    int i;
    for (i = 0; i < 3; i++)
        if (fc->size[i] == size && fc->flags[i] == flags) break;
    if (i == 3) {
        int slot = fc->order[0];
        fc->order[0] = fc->order[1], fc->order[1] = fc->order[2];
        fc->order[2] = slot;
        fc->size[slot] = size, fc->flags[slot] = flags;
        font_init(&fc->fonts[slot], *(const char **)game_at(FONT_FACE), size, flags);
        return &fc->fonts[slot];
    }
    int j;
    for (j = 0; j < 3; j++)
        if (fc->order[j] == i) break;
    for (; j < 2; j++) fc->order[j] = fc->order[j + 1];
    fc->order[2] = i;
    return &fc->fonts[i];
}

// The unit of `veh`'s stack the map shows: the active unit if it is the player's, not on hold or sentry (state 0x4200)
// and the blink is on; else the one scoring most (its picture row's score, 4 more for the player's), the first of
// equals from the top, leaving out the unit the move animation draws.
int veh_draw_pick(int veh) {
    if (veh < 0) return veh;
    int v = veh, best = -99;
    while (game_vehs[v].prev_in_stack >= 0) v = game_vehs[v].prev_in_stack;
    int player = *game_current_faction;
    for (; v >= 0; v = game_vehs[v].next_in_stack) {
        int hidden = gword(HIDDEN_VEH);
        if (hidden != -1 && v == hidden) continue;
        const struct veh *p = &game_vehs[v];
        if (v == gword(SELECTED_VEH) && p->faction == player && !(p->state & 0x4200) && gword(BLINK_A) && gword(BLINK_B))
            return v;
        int score = gbyte(PICK_SCORE + game_protos[p->proto].chassis * SPRITE_ROW) + (p->faction == player ? 4 : 0);
        if (score > best) best = score, veh = v;
    }
    return veh;
}

// A unit drawn on the map (and in the screens that show one) at (x, y), the top left of its square, at `zoom`. Flags:
// 1 the stack's drawn unit instead (none if it is the animated one), 2 the stack's flag behind when more than one unit
// is there, 8 or 0x800 the picture even zoomed far out (below -8, or 0x100), 0x10 a frame of the turn and 0x20 the
// mid-move draw (at `c`) instead of the standing one, 0x40 no flag or label, 0x80 no 3D model, 0x200 the larger marker,
// 0x400 nothing but the picture, 0x800 nothing but the flag and label, 0x1000 no picture offset. Another faction's
// probe team is drawn only with the whole map shown. The answer is 1 when a 3D model was drawn.
int veh_draw(void *b, int veh, int x, int y, int zoom, int flags, int c) {
    struct game_buffer *buf = b;
    if (flags & 1) {
        veh = veh_draw_pick(veh);
        int hidden = gword(HIDDEN_VEH);
        if (hidden != -1 && hidden == veh) return 0;
    }
    const struct veh *vp = &game_vehs[veh];
    int faction = vp->faction, player = *game_current_faction;
    int hidden_probe = faction != player && game_protos[vp->proto].plan == PLAN_PROBE && !(*game_state & 0x80);
    if ((zoom < -8 || flags & 0x100) && !(flags & 8) && !(flags & 0x800)) {
        if (hidden_probe || flags & 0x400) return 0;
        int32_t r[4];
        vehdraw_marker_rect(x, y, zoom, gword(ZOOM_NUM), gword(ZOOM_DEN), flags, r);
        marker(buf, r, faction, faction_is(faction, STR_FAC_A) ? 0x2c : 0);
        return 0;
    }
    zoom_sprite_scale(zoom);
    const struct unit_proto *pr = &game_protos[vp->proto];
    int row = pr->chassis;
    int8_t icon = game_weapons[pr->weapon].icon;
    if (icon >= 0 && !row) row = icon + 9;
    if ((int8_t)pr->icon >= 0) row = (int8_t)pr->icon + 9;
    int morale = faction ? morale_veh(veh, 0, 0) : morale_alien(veh, *game_current_faction);
    int frame = 0;
    if (row == 12 || row == 10 || row == 13 || row == 14) frame = morale;
    else if (row == 15) {
        if (vp->proto == 0x11) frame = 1;
        if (vp->proto == 0x12) frame = 2;
    }
    // The picture is drawn at (x, y); the flag, health bar and label are moved by the picture row's offset.
    int px = x, py = y;
    if (!(flags & 0x1000)) {
        x += zscale(gbyte(SPRITE_DX + row * SPRITE_ROW + frame), zoom);
        y += zscale(gbyte(SPRITE_DY + row * SPRITE_ROW + frame), zoom);
    }
    int labels_only = flags & 0x800;
    if (!labels_only) {
        if (row >= 9) {
            struct game_sprite *s = sprite_at(UNIT_SPRITES + (uint32_t)(row * 8 + frame) * sizeof(struct game_sprite));
            sprite_draw_dest(s, buf, s->key, px, py, game_at(SPRITE_TABLE));
        }
        unit_sprite_scale();
        if (!(flags & 0x80) && row < 9) {
            if (flags & 0x10) vehdraw_draw_turn(buf, px, py, c, zoom);
            else if (flags & 0x20) vehdraw_draw(buf, px, py, c, zoom);
            else vehdraw_draw_tilt(buf, veh, px, py, flags, zoom, c);
        }
    }
    zoom_sprite_scale(zoom);
    if (((flags & 0x40) || (flags & 0x400)) && !labels_only) goto done;
    if (faction != player && game_protos[vp->proto].plan == PLAN_PROBE && !(*game_state & 0x80)) goto done;

    // The flag, dimmed for a unit of the player's (or, in a network game, anyone's) with no moves left.
    int dim = 0;
    if (*game_net_multiplayer || faction == player) dim = veh_speed(veh, 0) - vp->moves_spent <= 0;
    if (flags & 2 && stack_check(veh, 1, -1, -1, -1) > 1) {
        if (gbyte(SPRITE_DX + row * SPRITE_ROW + frame) > 0x32) x -= zscale(6, zoom);
        struct game_sprite *s = sprite_at(FLAG_SPRITES + (uint32_t)((faction * 7 + morale) * 2 + dim) * sizeof(struct game_sprite));
        sprite_draw_mono_2(s, buf, s->key, x, y, ((int32_t *)game_at(FACTION_FLAG))[faction]);
        x += zscale(6, zoom);
    }
    struct game_sprite *flag = sprite_at(FLAG_SPRITES + (uint32_t)((faction * 7 + morale) * 2 + dim) * sizeof(struct game_sprite));
    sprite_draw_3(flag, buf, flag->key, x, y);

    // The health bar.
    int32_t r[4];
    r[1] = y + zscale(6, zoom), r[0] = x + zscale(6, zoom);
    r[2] = r[0] + zscale(2, zoom), r[3] = r[1] + zscale(21, zoom);
    buffer_fill_rect(buf, r, 0);
    int max = pr->plan == PLAN_ALIEN_HP ? 1 : (pr->reactor < 1 ? 1 : pr->reactor > 100 ? 100 : pr->reactor) * 10;
    int damage = vp->damage;
    if (max - damage > 0) {
        int hp = max - damage > 9999 ? 9999 : max - damage;
        r[3] = r[1] + (r[3] - r[1]) * hp / max;
        buffer_fill_rect(buf, r, vehdraw_health_colour(max, damage));
    }

    // The label: the order's letter, or what the unit's state says.
    struct font *font = fontcache_get(game_at(VEH_FONTS), zoom, 1, 4, 1);
    *(struct font **)game_at(VEH_FONT) = font;
    buffer_set_font(buf, font, 0, 0, 0);
    buffer_set_text_color(buf, faction_is(faction, STR_FAC_B) ? 0x2c : 0, -1, 1, 1);
    int order = (int8_t)vp->order;
    order = order < 0 ? 0 : order > 29 ? 29 : order;
    r[1] = y + zscale(5, zoom), r[0] = x + zscale(10, zoom);
    r[2] = r[0] + zscale(11, zoom), r[3] = r[1] + zscale(14, zoom);
    // The original copies each string into a 4-byte buffer and keeps its first letter.
    const char *s = (const char *)(uintptr_t)strings_get((struct game_strings *)game_strings, *(uint32_t *)game_at(ORDER_LABELS + (uint32_t)order * 12));
    if (vp->state & 0x4000) s = gtext(STR_LABEL_A);
    if ((vp->state & 0x1000200) == 0x1000200) s = gtext(STR_LABEL_B);
    if (vp->state & 0x200) {
        if (vp->order_auto_type == 0xb) s = gtext(STR_LABEL_C);
        if (vp->state & 0x200 && vp->order_auto_type == 0xa) s = gtext(STR_LABEL_D);
    }
    char label[4] = {s[0], 0, 0, 0};
    uint8_t human = *game_human_factions;
    if (faction == player && human & 1 << faction) goto brackets;
    uint32_t st = *game_state;
    if (!(st & 0x80) && human & 1 << player) {
        label[0] = '-';
        goto own;
    }
    if (st & 0x40 && st & 0x1000) label[0] = (char)vp->status_icon;
    if (label[0] != '-' && vp->state & 0x40000)
        buffer_set_text_color(buf, vp->state & 0x20000 ? 0xf8 : 0xfb, -1, 1, 1);
brackets:
    if (label[0] == '[' || label[0] == ']') label[1] = label[0];
own:
    if (faction == player) {
        if (vp->state & 0x200) {
            buffer_set_text_color(buf, ((int32_t *)game_at(FACTION_FLAG))[faction], -1, 1, 1);
            if (label[0] == '-') label[0] = 'a';
            st = *game_state;
            if (st & 0x40 && st & 0x1000) label[0] = (char)vp->status_icon;
        }
        if (vp->state & 0x8000000) buffer_set_text_color(buf, player != 3 ? 0xff : 0xfa, -1, 1, 1);
    }
    buffer_write_cent_l_7(buf, label, r, (int)strlen(label));
done:
    unit_sprite_scale();
    if (labels_only) return 0;
    return row < 9;
}

// Whether a unit of some faction stands on (x, y), and whose: the faction in the square's owner nibble when its unit
// bit is set.
static int unit_owner(int x, int y) {
    const struct map_tile *t = &(*game_map)[*game_map_half_width * y + (x >> 1)];
    if (!(t->bits & MAP_UNIT)) return -1;
    int f = t->owner_site & 0xf;
    return f < 8 ? f : -1;
}

// Whether a base's label is drawn plain (a black frame, no fill, the faction's text colour): unless a unit stands in
// it, for a base of the player's, or of a faction the player has a pact with or spies on, or with the whole map shown
// or revealed to the player, or with a unit of the player's next to it.
static int base_label_plain(const struct base *bp) {
    int faction = bp->faction, player = *game_current_faction;
    if (unit_owner(bp->x, bp->y) >= 0) return 0;
    if (game_factions[faction].diplo_status[player] & 1) return 1;
    if (game_spying(faction)) return 1;
    if (*game_state & 0x80) return 1;
    if (game_factions[player].flags & FACTION_FLAG_MAP_REVEALED) return 1;
    if (faction == player) return 1;
    int bx = bp->x, by = bp->y, w = *game_map_width, flat = *game_map_flat & 1;
    for (int i = 0; i < 8; i++) {
        int nx = ((int32_t *)game_at(NEIGHBOUR_DX))[i] + bx;
        if (!flat) {
            if (nx < 0) nx += w;
            else if (nx >= w) nx -= w;
        }
        int ny = ((int32_t *)game_at(NEIGHBOUR_DY))[i] + by;
        if (ny < 0 || ny >= *game_map_height || nx < 0 || nx >= w) continue;
        if (unit_owner(nx, ny) == *game_current_faction) return 1;
    }
    return 0;
}

// A base drawn on the map (and in the screens that show one) at (x, y), the top left of its square, at `zoom`. Flags:
// 8 or 0x800 the picture even zoomed far out (below -8, or 0x100), 0x200 the larger marker, 0x800 no picture, 0x40 no
// label. The picture is chosen by size (the population against two rules, one larger with the headquarters), the
// walls (perimeter defense, or the Citizens' Defense Force; the tachyon field), water and the founding faction; the
// label is the population in a box as wide as one or two digits of the font, and a riot adds its picture.
int base_draw(void *b, int base, int x, int y, int zoom, int flags) {
    struct game_buffer *buf = b;
    const struct base *bp = &game_bases[base];
    int faction = bp->faction;
    if ((zoom < -8 || flags & 0x100) && !(flags & 8) && !(flags & 0x800)) {
        int32_t r[4];
        basedraw_marker_rect(x, y, zoom, gword(ZOOM_NUM), gword(ZOOM_DEN), flags, r);
        return marker(buf, r, faction, faction_is(faction, STR_FAC_C) ? 0x2c : 0);
    }
    zoom_sprite_scale(zoom);
    int size = basedraw_size(bp->pop_size, gword(POP_RULE_1), gword(POP_RULE_2));
    int off;
    uint32_t mask;
    bitmask(1, &off, &mask);  // headquarters
    if (bp->facilities_built[off] & (uint8_t)mask) size = size + 1 > 3 ? 3 : size + 1;
    int walls = 0;
    bitmask(4, &off, &mask);  // perimeter defense
    if (bp->facilities_built[off] & (uint8_t)mask) walls = 1;
    else if (game_secret_projects[5] >= 0 && game_bases[game_secret_projects[5]].faction == faction) walls = 1;
    bitmask(5, &off, &mask);  // tachyon field
    if (bp->facilities_built[off] & (uint8_t)mask) walls = 2;
    if (!(flags & 0x800)) {
        const struct map_tile *t = &(*game_map)[*game_map_half_width * bp->y + (bp->x >> 1)];
        int water = (t->climate & 0xe0) < 0x60;
        int k = size + (water + bp->faction_former * 2) * 4;
        struct game_sprite *s = ((struct game_sprite **)game_at(BASE_SPRITES))[k * 3 + walls];
        sprite_draw_dest(s, buf, s->key, x, y, game_at(SPRITE_TABLE));
    }
    struct font *font = fontcache_get(game_at(BASE_FONTS), zoom, 1, 3, 1);
    *(struct font **)game_at(BASE_FONT) = font;
    if (flags & 0x40) goto done;
    char digits[16], width[80] = "";
    snprintf(digits, sizeof digits, "%d", bp->pop_size);  // the original's _itoa
    strcat(width, gtext(STR_POP_ONE));
    if (bp->pop_size >= 10) strcat(width, gtext(STR_POP_TWO));
    int32_t r[4] = {x, y, x + font_width(font, width) + 5, y + font->height + 4};
    if (!base_label_plain(bp)) {
        int frame = faction_is(faction, STR_FAC_D) ? ((int32_t *)game_at(FACTION_FLAG))[faction] : 0;
        marker(buf, r, faction, frame);
        buffer_set_font(buf, font, 0, 0, 0);
        buffer_set_text_color(buf, faction_is(faction, STR_FAC_E) ? 0x2c : 0, -1, 1, 1);
    } else {
        buffer_box_rect(buf, r, 0, 0);
        r[0]++, r[2]--, r[1]++, r[3]--;
        buffer_set_font(buf, font, 0, 0, 0);
        buffer_set_text_color(buf, ((int32_t *)game_at(FACTION_TEXT))[faction], -1, 1, 1);
    }
    buffer_write_l_3(buf, digits, r[0] + 2, r[1] + 1, (int)strlen(digits));
    r[0]--, r[2]++, r[1]--, r[3]++;
    if (bp->state & 2) {  // drone riots
        int rx = x + (r[2] - r[0]) + 2;
        if (game_faction_defs[bp->faction].rule_flags & RULE_FLAG_ALIEN) {
            struct game_sprite *s = sprite_at(RIOT_SPRITE_ALIEN);
            sprite_draw_3(s, buf, s->key, rx + 2, y - 6);
        } else {
            struct game_sprite *s = sprite_at(RIOT_SPRITE);
            sprite_draw_3(s, buf, s->key, rx, y);
        }
    }
done:
    unit_sprite_scale();
    return 1;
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
SHADOW_WRITER(&vehdraw_module, void, model_build_all, (int a, int b, int c, int d, int e, uint32_t f, void *g),
              (a, b, c, d, e, f, g), model_writes(&w_, g), "%d, %d, %d, %d, %d, %#x", a, b, c, d, e, (unsigned)f)
SHADOW_WRITER(&vehdraw_module, void, vehdraw_mat_from_up, (const float *a, float *b), (a, b),
              (WRITES(b, 9 * sizeof(float)), WRITES(game_at(MAT_ANGLES), 3 * sizeof(float))), "%a, %a, %a", (double)a[0],
              (double)a[1], (double)a[2])

SHADOW1(&vehdraw_module, int, veh_draw_pick, int)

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
    // The build-everything helper over a slice of designs (the probe team's speeder with every armor among them).
    for (int chassis = 0; chassis <= 9; chassis++)
        for (int armor = 0; armor <= 14; armor++) {
            int weapon = chassis == 1 && (s & 1) ? WEAPON_PROBE_TEAM : (int)((s + (unsigned)armor) % 27);
            check_model_build_all((int)(s % 8), chassis, weapon, armor, (int)((s + (unsigned)chassis) % 5),
                                  (uint32_t)(s * 2654435761u) ^ ((uint32_t)armor << 15), m);
        }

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

    // The camera around a quarter of the units (another quarter each turn), at every facing and a few step counts,
    // with and without the stack's drawn unit; its globals are put back after. The original reads the map square
    // ahead without a bounds check, and facings 3 and 7 step two rows (the direction table's y is -1, 0, 1, 2, 1, 0,
    // -1, -2), so units on the two top and two bottom rows are left out: from row 1 the original reads row -1, before
    // the map's block, and from the second last row one row past its end, which faults when the block lies at the edge
    // of a mapped region (it did at 0x4c00e2 in about one shadow soak in five). The game asks only for a move onto
    // the map, so it never reads off it.
    uint8_t view_save[VIEW_EDGE + 12 - VIEW_NEAR], middle_save[12];
    int32_t veh_save = *g32(VIEW_VEH), facing_save = *g32(VIEW_FACING), dir_save = *g32(VIEW_DIRECTION);
    memcpy(view_save, game_at(VIEW_NEAR), sizeof view_save);
    memcpy(middle_save, game_at(VIEW_MIDDLE), 12);
    int32_t lx = *game_veh_lift_x, ly = *game_veh_lift_y;
    static const int steps[] = {2, 8, 16, 1, 0, 5, -3, 9};
    for (int veh = (int)(s % 4); veh < *game_veh_count; veh += 4) {
        if (game_vehs[veh].y < 2 || game_vehs[veh].y >= *game_map_height - 2) continue;
        *game_veh_lift_x = game_vehs[veh].x, *game_veh_lift_y = game_vehs[veh].y;
        for (int facing = 0; facing < 8; facing++)
            check_vehdraw_view(veh, facing, steps[(s + (unsigned)facing) % 8], (facing & 3) == 3 ? 3 : 2);
    }
    *game_veh_lift_x = lx, *game_veh_lift_y = ly;
    *g32(VIEW_VEH) = veh_save, *g32(VIEW_FACING) = facing_save, *g32(VIEW_DIRECTION) = dir_save;
    memcpy(game_at(VIEW_NEAR), view_save, sizeof view_save);
    memcpy(game_at(VIEW_MIDDLE), middle_save, 12);

    // The stack's drawn unit for every unit (and none), with the hidden unit set to one of them or to none.
    int32_t *hidden = g32(HIDDEN_VEH), hidden_save = *hidden;
    *hidden = (s & 1) && *game_veh_count ? (int32_t)(s % (unsigned)*game_veh_count) : -1;
    check_veh_draw_pick(-1);
    for (int veh = 0; veh < *game_veh_count; veh++) check_veh_draw_pick(veh);
    *hidden = hidden_save;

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
    HOOK(0x4c2360, model_build_all, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x10),            // ...; mov eax, [ebp+16]
    HOOK(0x4c3800, model_build_reactor, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x14),        // ...; mov eax, [ebp+20]
    HOOK(0x4bfe00, vehdraw_view, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x14, 0x01, 0x00, 0x00),  // ...; sub esp, 0x114
    // The draws write pixels through the Model's methods: no shadow check, the same code in on and shadow mode, checked by
    // tests/scenes/vehdraw_map.scene (as a rebuilt screen is).
    UI_HOOK(0x4c0f50, vehdraw_draw, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x78),                         // ...; sub esp, 0x78
    UI_HOOK(0x4c1740, vehdraw_draw_own, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x9c, 0x00, 0x00, 0x00),    // ...; sub esp, 0x9c
    UI_HOOK(0x4c12a0, vehdraw_draw_tilt, 0x55, 0x8b, 0xec, 0x81, 0xec, 0xa8, 0x00, 0x00, 0x00),  // ...; sub esp, 0xa8
    // The turn before a move: reached only from veh_scoot (held in a check), and its frame's draw, checked the same way.
    UI_HOOK(0x4bf8d0, vehdraw_turn, 0x55, 0x8b, 0xec, 0x81, 0xec, 0xa0, 0x00, 0x00, 0x00),       // ...; sub esp, 0xa0
    UI_HOOK(0x4bfc70, vehdraw_draw_turn, 0x55, 0x8b, 0xec, 0xa1, 0x6c, 0x1e, 0x69, 0x00),        // ...; mov eax, [0x691e6c]
    HOOK(0x4c1b10, vehdraw_projection, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x7c),         // ...; sub esp, 0x7c
    // The art loader calls the tables' builder through a thunk, a lone jmp: hooked by its bytes to the same entry.
    {0x4c1d10, (const uint8_t[]){0xe9, 0xfb, 0xfd, 0xff, 0xff}, 5, (void *)vehdraw_projection,
     (void *)shadow_vehdraw_projection, &(void *){0}, &(struct hook_stats){"vehdraw_projection_thunk"}, 0, 1},
    HOOK(0x4bf740, vehdraw_mat_from_up, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x6c),        // ...; sub esp, 0x6c
    HOOK(0x5593e0, veh_draw_pick, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),              // ...; mov eax, [ebp+8]
    // The map's unit and base drawing: pixels and text, checked by tests/scenes/mapdraw.scene's hashes.
    UI_HOOK(0x5594f0, veh_draw, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x2c),                                // ...; sub esp, 0x2c
    UI_HOOK(0x55af20, base_draw, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x18, 0x01, 0x00, 0x00),             // ...; sub esp, 0x118
    UI_HOOK(0x5592d0, fontcache_get, 0x55, 0x8b, 0xec, 0xa1, 0x6c, 0x1e, 0x69, 0x00),               // ...; mov eax, [0x691e6c]
};
// The unit text module is swept along with this one: the game calls its functions only to draw the player's units.
extern struct hook_module unittext_module;
struct hook_module vehdraw_module = {"vehdraw", vehdraw_hooks, HOOK_COUNT(vehdraw_hooks), vehdraw_sweep, &unittext_module, -1};
