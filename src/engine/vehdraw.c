// The unit renderer's model builders: the functions that put a vehicle's 3D parts (chassis, weapon, armor,
// reactor, abilities) into a Model object, which the map's unit drawing, the design workshop, the base screen's
// unit view, the production picker and the Datalink's part pages then draw. Reimplemented from terranx.exe 2.0's
// disassembly (0x4c1d20..0x4c3896). The dead build-everything helper between them (0x4c2360) stays the original's.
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
// Shadow checks. Each function is a SHADOW_WRITER over the Model object (0x13d0 bytes, every field a part add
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
// 4, then times 24). No other function touches a float.
//
// Where the original differs from what one might expect, kept here: build_abil adds a faction's free abilities
// (bonus 15, once the ability's tech is known) a second time, but only those the design has anyway; build_armor's
// owner is not clamped (build_chassis's and build_weapon's faction is, to 0..7); construct_vehicle reckons morale
// for every unit though only native life uses it, and repeats build_reactor's code inline (here a call).
#include "vehdraw.h"

#include <stdio.h>
#include <string.h>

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
    void *m = game_at(MAP_MODEL);
    if (!model_ready(m)) return;
    static unsigned slice;
    unsigned s = slice++;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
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
};
struct hook_module vehdraw_module = {"vehdraw", vehdraw_hooks, HOOK_COUNT(vehdraw_hooks), vehdraw_sweep, NULL, -1};
