// Unit test for the model builders (vehdraw.c): the parts each adds to a Model for made-up rules tables, as
// worked out from the disassembly, with stand-ins for the Model's methods that log their calls. No game files.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/engine/game.h"
#include "../src/engine/vehdraw.h"

static int failures;

// The test image stands in for game memory from 0x400000: part shapes are only addresses here.
static uint8_t *image;
static uint32_t va(const void *p) { return (uint32_t)((const uint8_t *)p - image) + 0x400000; }

static char log_[4096];
static void logf_(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#include <stdarg.h>
static void logf_(const char *fmt, ...) {
    size_t n = strlen(log_);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(log_ + n, sizeof log_ - n, fmt, ap);
    va_end(ap);
}
#define TC __attribute__((thiscall))
static uint8_t model[MODEL_SIZE];
static void TC add_stub(void *m, const void *data, int flag) {
    logf_("add %x %d; ", va(data), flag);
    (*(int32_t *)((char *)m + MODEL_COUNT))++;
}
static void TC add_at_stub(void *m, const void *data, const void *matrix, int flag) {
    logf_("at %x %x %d; ", va(data), va(matrix), flag);
}
static void TC add_tex_stub(void *m, const void *data, const void *table, int flag) {
    logf_("tex %x %x %d; ", va(data), va(table), flag);
}
static void TC add_at_tex_stub(void *m, const void *data, const void *table, const void *matrix, int flag) {
    logf_("attex %x %x %x %d; ", va(data), va(table), va(matrix), flag);
}
static void TC scale_stub(void *m, uint32_t bits) { memcpy((char *)m + MODEL_SCALE, &bits, 4); }

static void expect_(int line, const char *want) {
    if (strcmp(log_, want)) {
        printf("FAIL line %d:\n  got  %s\n  want %s\n", line, log_, want);
        failures++;
    }
    log_[0] = 0;
}
#define EXPECT_LOG(want) expect_(__LINE__, want)

static struct faction_def defs[8];
static struct rules_weapon weapons[27];
static struct rules_armor armor[14];
static struct unit_proto protos[80];
static struct veh vehs[4];
static struct rules_ability abilities[32];
static struct faction_data factions[8];
static int32_t current, veh_count, turn, tectonic[8];

static void set_scale(float f) { memcpy(model + MODEL_SCALE, &f, 4); }
static float get_scale(void) {
    float f;
    memcpy(&f, model + MODEL_SCALE, 4);
    return f;
}
static int32_t *clock_(void) { return (int32_t *)game_at(0x8e9f50); }

static void test_reactor(void) {
    model_build_reactor(1, 0, 0, 2, 0, model);  // infantry with a gun (mode 0): through the lift matrix
    EXPECT_LOG("at 799634 687ae8 0; ");
    model_build_reactor(1, 0, 4, 2, 0, model);  // infantry with a mode 7 weapon: the plain shape
    EXPECT_LOG("add 76e56c 0; ");
    model_build_reactor(1, 8, 0, 3, 0x8000, model);  // a missile's warhead only
    EXPECT_LOG("add 76e9c8 0; ");
    model_build_reactor(1, 3, 0, 1, 0x8000, model);  // with the shield ability
    EXPECT_LOG("add 76e560 0; add 779560 0; ");
    model_build_reactor(1, 3, 0, 0, 0x8000, model);
    EXPECT_LOG("");
}

static void test_abil(void) {
    model_build_abil(0x2001, model, 1);
    EXPECT_LOG("add 7acca0 0; add 79a6b0 0; ");
    model_build_abil(0x2001, model, 3);  // the alien faction's shapes
    EXPECT_LOG("add 78a510 0; add 79a640 0; ");
    model_build_abil(0x1000000 | 0x40000 | 0x10, model, 1);  // in the original's order
    EXPECT_LOG("add 7ad130 0; add 79a6a0 0; add 78a5e0 0; ");
    // Faction 2's free ability 0 (tech none: known) is added twice when the design has it, never otherwise.
    model_build_abil(0x1, model, 2);
    EXPECT_LOG("add 7acca0 0; add 7acca0 0; ");
    model_build_abil(0x20, model, 2);
    EXPECT_LOG("add 787e48 0; ");
    model_build_abil(0x1, model, 0);  // faction 0 has no techs: has_tech says no
    EXPECT_LOG("add 7acca0 0; ");
}

static void test_chassis(void) {
    *clock_() = 33;
    // Faction 9 is taken as 0 (its colour table at 0x79a7ec); hovertank, no armor: the bare deck too.
    model_build_chassis(9, 2, 0, 0, 0, model);
    EXPECT_LOG("add 779230 0; tex 779608 79a7ec 0; tex 78a640 79a7ec 0; tex 759310 79a7ec 0; add 779648 0; add 78b750 0; "
               "at 75b848 789b48 0; ");
    model_build_chassis(1, 2, 0, 10, 0, model);  // armor 10: its own piece first, plated
    EXPECT_LOG("add 7acc90 0; add 779230 0; tex 779608 79bfec 0; tex 78a640 79bfec 0; tex 759310 79bfec 0; "
               "at 75b848 789b48 0; ");
    // A speeder carrying a probe team, with armor 1 (defense 1) is drawn as infantry: weapon 21 has mode 9.
    model_build_chassis(1, 1, 0x15, 1, 0, model);
    EXPECT_LOG("at 7592d0 687ae8 3; ");
    model_build_chassis(3, 1, 0x15, 1, 0, model);  // the alien faction's, with the overlay
    EXPECT_LOG("attex 79a6f0 796e64 687ae8 3; ");
    // With armor 2 (defense 3) it stays a speeder: reactor pod, body, animated wheels.
    model_build_chassis(1, 1, 0x15, 2, 2, model);
    EXPECT_LOG("add 75adc4 0; add 75aed0 0; tex 76ebe0 79bfec 0; add 779230 0; tex 78e968 79bfec 0; add 7a6820 0; "
               "add 7a7280 33; add 7a7290 33; add 75b848 0; ");
    model_build_chassis(3, 1, 0, 2, 1, model);  // alien reactor pod with armor 2's overlay
    EXPECT_LOG("tex 78a610 792664 0; add 75aed0 0; tex 76ebe0 79efec 0; add 779230 0; tex 78e968 79efec 0; "
               "add 7a6820 0; add 7a7280 33; add 7a7290 33; add 75b848 0; ");
    model_build_chassis(1, 0, 1, 0, 0, model);  // infantry with a gun: the trooper, animated
    EXPECT_LOG("at 78b740 687ae8 3; ");
    model_build_chassis(1, 0, 0x11, 0, 0, model);  // the colony module in mode 0: nothing
    EXPECT_LOG("");
    model_build_chassis(1, 9, 0, 0, 0, model);
    EXPECT_LOG("");
    // The copter: its rotor advances the clock while the design workshop is shown.
    struct game_win *dw = game_at(0x71f2b0);
    dw->flags2 = WIN_F2_VISIBLE;
    model_build_chassis(1, 6, 0, 6, 1, model);
    EXPECT_LOG("add 75adb8 0; add 779230 0; tex 78e968 79bfec 0; add 75aed0 0; tex 76ebe0 79bfec 0; add 79a680 0; "
               "tex 7acfa0 79bfec 0; add 76e890 3; ");
    if (*clock_() != 34) printf("FAIL: the copter left the clock at %d\n", *clock_()), failures++;
    dw->flags2 = 0;
    model_build_chassis(1, 6, 0, 0, 0, model);
    EXPECT_LOG("add 779230 0; tex 78e968 79bfec 0; add 75aed0 0; tex 76ebe0 79bfec 0; add 79a680 0; "
               "tex 7acfa0 79bfec 0; add 76e890 4; tex 79a628 79bfec 0; ");
    if (*clock_() != 34) printf("FAIL: the clock moved to %d\n", *clock_()), failures++;
    model_build_chassis(1, 8, 0x19, 0, 0, model);
    EXPECT_LOG("add 791d78 0; add 7acc10 0; add 779230 0; tex 78e968 79bfec 0; ");
}

static void test_weapon(void) {
    *clock_() = 20;
    // A gun of strength 6 (shape 2) carried by infantry, with the arms in faction 1's colours.
    model_build_weapon(1, 0, 1, model);
    EXPECT_LOG("at 787118 7ac1b0 0; add 77a5b8 0; tex 78b720 79bfec 0; ");
    model_build_weapon(1, 2, 1, model);
    EXPECT_LOG("at 787118 798c30 0; ");
    model_build_weapon(1, 3, 2, model);  // strength 40: shape 13 (25's)
    EXPECT_LOG("add 78719c 0; ");
    model_build_weapon(1, 3, 3, model);  // psi
    EXPECT_LOG("add 787184 0; ");
    model_build_weapon(1, 3, 0xc, model);  // the resonance laser's shape of its own
    EXPECT_LOG("add 7accc0 0; ");
    model_build_weapon(1, 3, 0xd, model);  // strength 1 (no gun shape), then the resonance bolt's piece
    EXPECT_LOG("add 7a7900 0; ");
    model_build_weapon(1, 0, 0xd, model);
    EXPECT_LOG("at 7a7900 7ac1b0 0; ");
    model_build_weapon(1, 8, 1, model);
    EXPECT_LOG("");
    model_build_weapon(1, 3, 0x18, model);
    EXPECT_LOG("add 791d78 0; add 788028 0; ");
    model_build_weapon(3, 0, 5, model);  // mode 8 on alien infantry: animated
    EXPECT_LOG("add 78a600 5; ");
    model_build_weapon(1, 0, 5, model);
    EXPECT_LOG("add 7acd60 0; add 76ebd0 0; ");
    model_build_weapon(1, 0, 0x15, model);  // mode 9
    EXPECT_LOG("add 75ad78 0; add 7796a0 0; ");
    model_build_weapon(3, 2, 0x15, model);
    EXPECT_LOG("add 787e60 0; add 7abfc0 0; ");
}

static void test_armor(void) {
    *clock_() = 17;
    model_build_armor(1, 2, 0, 4, 0, model);  // a shell on a hovertank: frame and skin, then the deck
    EXPECT_LOG("add 75af00 0; add 78a490 0; add 779648 0; add 78b750 0; ");
    model_build_armor(1, 0, 0, 8, 0, model);  // a shell on infantry with a gun: animated, nothing after
    EXPECT_LOG("at 7ab3f0 687ae8 17; ");
    model_build_armor(1, 1, 0, 5, 1, model);  // the probability sheath's plates, asked for
    EXPECT_LOG("tex 7ad0e0 788250 0; tex 779270 788250 0; ");
    model_build_armor(1, 4, 0, 5, 0, model);  // not asked for: nothing on a cruiser
    EXPECT_LOG("");
    model_build_armor(1, 4, 0, 9, 0, model);
    EXPECT_LOG("add 75af00 0; add 7accb0 0; add 78cab8 0; ");
    model_build_armor(3, 0, 1, 2, 0, model);  // alien infantry with a gun
    EXPECT_LOG("attex 789a50 792664 687ae8 2; ");
    model_build_armor(1, 0, 1, 1, 0, model);
    EXPECT_LOG("at 7791d0 687ae8 2; ");
    model_build_armor(1, 0, -1, 1, 0, model);  // no weapon: the plates
    EXPECT_LOG("add 7ad0e0 0; ");
    model_build_armor(3, -1, 0, 7, 0, model);
    EXPECT_LOG("tex 7ad040 796e64 0; ");
    model_build_armor(1, 6, 0, 9, 0, model);
    EXPECT_LOG("add 75af00 0; add 7accb0 0; add 79a628 0; add 7ad0e0 0; ");
    model_build_armor(3, 5, 0, 3, 0, model);
    EXPECT_LOG("tex 7ad040 793e64 0; tex 779294 793e64 0; ");
    model_build_armor(1, 7, 0, 3, 0, model);
    EXPECT_LOG("tex 7ad0e0 793e64 0; ");
    model_build_armor(1, 8, 0, 3, 0, model);
    EXPECT_LOG("");
}

static void test_construct(void) {
    *clock_() = 23;
    // Infantry with a light gun: scaled by 0.5, then its parts.
    protos[64] = (struct unit_proto){.chassis = 0, .weapon = 1, .armor = 1, .reactor = 1, .abilities = 0x10};
    vehs[0] = (struct veh){.faction = 1, .proto = 64, .home_base = -1};
    set_scale(2.0f);
    *(int32_t *)(model + MODEL_COUNT) = 9;
    vehdraw_construct_vehicle(0, model);
    EXPECT_LOG("at 78b740 687ae8 8; at 787118 7ac1b0 0; add 77a5b8 0; tex 78b720 79bfec 0; add 79a6a0 0; "
               "at 7791d0 687ae8 8; at 799628 687ae8 0; ");
    if (get_scale() != 1.0f) printf("FAIL: infantry scale %g\n", get_scale()), failures++;
    if (*(int32_t *)(model + MODEL_COUNT) != 2) printf("FAIL: count not reset\n"), failures++;
    // A speeder with a probe team and armor of defense 1 is infantry, scaled by 0.5 too.
    protos[65] = (struct unit_proto){.chassis = 1, .weapon = 0x15, .armor = 1};
    vehs[1] = (struct veh){.faction = 1, .proto = 65, .home_base = -1};
    set_scale(3.0f);
    vehdraw_construct_vehicle(1, model);
    EXPECT_LOG("at 7592d0 687ae8 8; add 75ad78 0; add 7796a0 0; add 7ad0e0 0; ");
    if (get_scale() != 1.5f) printf("FAIL: speeder scale %g\n", get_scale()), failures++;
    // Mind worms at morale 2 (turn 0, two lifecycle steps): scale 1 * (2 + 12) * 0.125; a frame 30-34.
    protos[8] = (struct unit_proto){.chassis = 3};
    vehs[2] = (struct veh){.faction = 0, .proto = 8, .flags = 2 << 3, .home_base = -1};
    set_scale(1.0f);
    vehdraw_construct_vehicle(2, model);
    EXPECT_LOG("add 79a690 33; ");
    if (get_scale() != 1.75f) printf("FAIL: worm scale %g\n", get_scale()), failures++;
    // Locusts (one more morale step of their own): (3 + 5) * 0.125 of 0.3, rounded once to a float.
    protos[10] = (struct unit_proto){.chassis = 7};
    vehs[3] = (struct veh){.faction = 0, .proto = 10, .flags = 2 << 3, .home_base = -1};
    set_scale(0.3f);
    vehdraw_construct_vehicle(3, model);
    EXPECT_LOG("add 779660 23; ");
    float want = (float)((double)0.3f * 8 * 0.125);
    if (get_scale() != want) printf("FAIL: locust scale %.9g, want %.9g\n", get_scale(), want), failures++;
}

int main(void) {
    image = calloc(0x5ca000, 1);
    game_test_image = image;
    game_model_add = add_stub, game_model_add_at = add_at_stub, game_model_add_tex = add_tex_stub;
    game_model_add_at_tex = add_at_tex_stub, game_model_scale = scale_stub;
    game_faction_defs = defs, game_weapons = weapons, game_armor = armor, game_protos = protos, game_vehs = vehs;
    game_abilities = abilities, game_factions = factions, game_current_faction = &current, game_veh_count = &veh_count;
    game_turn = &turn, game_tectonic_detonations = tectonic;
    float c[3] = {0.125f, 0.5f, 0.75f};  // 0x66df1c, 0x66df20, 0x66df24
    memcpy(game_at(0x66df1c), c, sizeof c);
    defs[3].rule_flags = 0x80;  // the alien faction
    defs[2].bonus_count = 2, defs[2].bonus_id[0] = 15, defs[2].bonus_val1[0] = 0, defs[2].bonus_id[1] = 3;
    defs[0].bonus_count = 1, defs[0].bonus_id[0] = 15, defs[0].bonus_val1[0] = 0;
    abilities[0].preq_tech = -1;
    // Weapons: 0 a gun (mode 0) of strength 0, 1 strength 6, 2 strength 40, 3 psi, 4 mode 7, 5 mode 8, 12 the
    // resonance laser (strength 6), 13 the resonance bolt (strength 1), 17 the colony module (made mode 0 here, so
    // that infantry's gun path meets it), 21 the probe team (made mode 9).
    weapons[1].offense = 6, weapons[2].offense = 40, weapons[3].offense = -1, weapons[4].mode = 7;
    weapons[5].mode = 8, weapons[0xc].offense = 6, weapons[0xd].offense = 1, weapons[0x15].mode = 9;
    armor[1].defense = 1, armor[2].defense = 3;
    test_reactor();
    test_abil();
    test_chassis();
    test_weapon();
    test_armor();
    test_construct();
    if (failures) return 1;
    printf("engine_vehdraw: ok\n");
    return 0;
}
