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

// ---- The slope tables and the camera ------------------------------------------------------------------------

static double root(double v) {
    double r = v > 1 ? v : 1;
    for (int i = 0; i < 60; i++) r = (r + v / r) / 2;
    return r;
}
static void vcross(const float *a, const float *b, float *o) {
    float r[3] = {a[1] * b[2] - b[1] * a[2], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - b[0] * a[1]};
    memcpy(o, r, 12);
}
static void vnorm(const float *v, float *o) {
    double l = root((double)v[0] * v[0] + (double)v[1] * v[1] + (double)v[2] * v[2]);
    for (int i = 0; i < 3; i++) o[i] = (float)(v[i] / l);
}
// Names a vector by where it lies: "T<table>[<entry>]" in the slope tables, else "v".
static void vname(const float *v, char *out) {
    uint32_t a = va(v);
    if (a >= 0x8cdd10 && a < 0x8cdd10 + 4 * 2401 * 12)
        sprintf(out, "T%u[%u]", (a - 0x8cdd10) / (2401 * 12), (a - 0x8cdd10) % (2401 * 12) / 12);
    else strcpy(out, "v");
}
static void vadd(const float *a, const float *b, float *o) {
    char na[32], nb[32];
    vname(a, na), vname(b, nb);
    logf_("+ %s %s; ", na, nb);
    for (int i = 0; i < 3; i++) o[i] = a[i] + b[i];
}
static void vsub(const float *a, const float *b, float *o) {
    for (int i = 0; i < 3; i++) o[i] = a[i] - b[i];
}
static void vscale(const float *v, float k, float *o) {
    for (int i = 0; i < 3; i++) o[i] = v[i] * k;
}

static void test_projection(void) {
    *(int32_t *)game_at(0x93341c) = 3;
    vehdraw_projection();
    // Heights 60, 30, 90, 210 (a, b, c, d: entry ((1 * 7 + 0) * 7 + 2) * 7 + 6) stand 12, 4, 19 and 49 up at the
    // west, south, east and north corners.
    int idx = ((1 * 7 + 0) * 7 + 2) * 7 + 6;
    const float w[3] = {-50, 0, 12}, s_[3] = {0, 50, 4}, e[3] = {50, 0, 19}, n[3] = {0, -50, 49};
    const float *pairs[4][2] = {{s_, w}, {e, s_}, {n, e}, {w, n}};
    for (int k = 0; k < 4; k++) {
        float want[3];
        vcross(pairs[k][0], pairs[k][1], want);
        vnorm(want, want);
        if (memcmp(vehdraw_slope(k, idx), want, 12))
            printf("FAIL: slope table %d entry %d: %g %g %g\n", k, idx, vehdraw_slope(k, idx)[0], vehdraw_slope(k, idx)[1],
                   vehdraw_slope(k, idx)[2]),
                failures++;
    }
    // At RenderScale 7 a square with every corner at 30 is flat: up in every table.
    *(int32_t *)game_at(0x93341c) = 7;
    vehdraw_projection();
    for (int k = 0; k < 4; k++)
        if (vehdraw_slope(k, 0)[0] != 0 || vehdraw_slope(k, 0)[1] != 0 || vehdraw_slope(k, 0)[2] != 1)
            printf("FAIL: flat entry of table %d\n", k), failures++;
    // The tables follow each other: table 3's last entry ends where the light's turn (0x8e9f40) begins.
    if (va(vehdraw_slope(3, 2401)) != 0x8e9f40) printf("FAIL: slope tables' end %x\n", va(vehdraw_slope(3, 2401))), failures++;
    int h[4] = {1, 1, 1, 1}, h2[4] = {2, 1, 3, 7};
    if (vehdraw_slope_index(h) != 0 || vehdraw_slope_index(h2) != idx) printf("FAIL: slope index\n"), failures++;
}

static struct map_tile tiles[8 * 8], *tiles_ptr = tiles;
static int32_t map_w = 16, map_h = 8, half_w = 8, flat, lift_x, lift_y;
// Corner heights: 1 on the map's left half, else 2 + (x + corner) % 5, so neighbours differ.
static int TC alt_stub(void *mw, int x, int y, int corner) {
    logf_("h%d,%d,%d; ", x, y, corner);
    return x < 8 ? 1 : 2 + (x + corner) % 5;
}

static void test_view(void) {
    game_map = &tiles_ptr, game_map_width = &map_w, game_map_height = &map_h, game_map_half_width = &half_w;
    game_map_flat = (uint32_t *)&flat, game_veh_lift_x = &lift_x, game_veh_lift_y = &lift_y;
    game_mapwin_relative_alt = alt_stub;
    int32_t dx[9] = {1, 2, 1, 0, -1, -2, -1, 0, 0}, dy[9] = {-1, 0, 1, 2, 1, 0, -1, -2, 0};
    memcpy(game_at(0x66ef50), dx, sizeof dx);
    memcpy(game_at(0x66ef74), dy, sizeof dy);
    float k = 2.0f;
    memcpy(game_at(0x66aa34), &k, 4);
    for (int i = 0; i < 64; i++) tiles[i].climate = 0x80;  // land
    protos[70] = (struct unit_proto){.chassis = 1};
    vehs[0] = (struct veh){.proto = 70};
    // On the left edge the squares wrap: the unit at x 0 samples x 15 and 14 to the west.
    lift_x = 0, lift_y = 3;
    log_[0] = 0;
    vehdraw_view(0, 2, 8, 2);
    char want[1024] = "";
    for (int t = 0; t < 9; t++) {
        int x = (dx[t] + 16) % 16, y = dy[t] + 3;
        for (int c = 1; c <= 4; c++) sprintf(want + strlen(want), "h%d,%d,%d; ", x, y, c);
    }
    // The middle square (x 0: all heights 1, entry 0), the square ahead (facing 2: x 1, heights 1) and the edge, from
    // triangle 3 of the square ahead and 1 of the middle.
    strcat(want, "+ T0[0] T1[0]; + v T2[0]; + v T3[0]; + T0[0] T1[0]; + v T2[0]; + v T3[0]; + T3[0] T1[0]; ");
    EXPECT_LOG(want);
    if (*(int32_t *)game_at(0x8cc25c) != 7 || *(int32_t *)game_at(0x8cdcf8) != 8 || *(int32_t *)game_at(0x8cc820) != 0 ||
        *clock_() != 1)
        printf("FAIL: view globals\n"), failures++;
    // Flat ground everywhere: the edge's normal is up, so both steps are 0; the first half's step count is 8 >> 1.
    const float *near = (const float *)game_at(0x8cc268), *far = (const float *)game_at(0x8cc278);
    const float *edge = (const float *)game_at(0x8cc288), *middle = (const float *)game_at(0x8cdd00);
    if (edge[2] != 1 || middle[2] != 1 || near[0] != 0 || near[2] != 0 || far[2] != 0)
        printf("FAIL: flat view %g %g %g %g\n", edge[2], middle[2], near[2], far[2]), failures++;

    // On the right half with facing 1 (a corner): eight entries in the original's order, the middle's at x 9.
    lift_x = 9, lift_y = 3;
    vehdraw_view(0, 1, 5, 2);
    int hm[4], ht[3][4];
    for (int c = 0; c < 4; c++) hm[c] = 2 + (9 + c + 1) % 5;
    for (int t = 0; t < 3; t++)
        for (int c = 0; c < 4; c++) ht[t][c] = 2 + (9 + dx[t] + c + 1) % 5;
    int m = vehdraw_slope_index(hm), a = vehdraw_slope_index(ht[0]), b = vehdraw_slope_index(ht[1]), c2 = vehdraw_slope_index(ht[2]);
    char *p = strstr(log_, "+ T0");
    snprintf(want, sizeof want,
             "+ T0[%d] T1[%d]; + v T2[%d]; + v T3[%d]; + T0[%d] T1[%d]; + v T2[%d]; + v T3[%d]; "
             "+ T1[%d] T2[%d]; + v T2[%d]; + v T3[%d]; + v T3[%d]; + v T0[%d]; + v T0[%d]; + v T1[%d]; ",
             m, m, m, m, b, b, b, b, m, m, a, a, b, b, c2, c2);
    if (!p || strcmp(p, want)) printf("FAIL: corner edge\n  got  %s\n  want %s\n", p ? p : log_, want), failures++;
    log_[0] = 0;
    // The steps: (edge - middle) * 2 / 2 and (edge - ahead) * 2 / 3, rounded to floats as the original stores them.
    float mid_n[3], edge_n[3];
    memcpy(mid_n, middle, 12), memcpy(edge_n, edge, 12);
    float f1 = (float)(2.0L / 2), f2 = (float)(2.0L / 3);
    volatile float d1 = edge_n[1] - mid_n[1];
    volatile float want1 = d1 * f1;
    if (near[1] != want1 || far[0] == 0 || far[2] != far[2])
        printf("FAIL: step vectors %g %g\n", near[1], far[0]), failures++;
    (void)f2;

    // Ocean, or infantry with a gun, stands straight up.
    for (int i = 0; i < 64; i++) tiles[i].climate = 0x40;
    vehdraw_view(0, 1, 5, 2);
    log_[0] = 0;
    if (middle[0] != 0 || middle[2] != 1 || edge[2] != 1) printf("FAIL: ocean view\n"), failures++;
}

// The up-vector matrix, with stand-ins for its helpers: the angles-to-matrix one puts the angles in its matrix's first
// three entries (and 1, 2, 3 in the last row), the product keeps the first's angles and the second's lean, and the turned
// vector is made up.
static float turned[3];
static int angle_calls;
static void angles_stub(const float *a, float *m) {
    angle_calls++;
    for (int i = 0; i < 9; i++) m[i] = i < 3 ? a[i] : (float)(i - 5);
}
static void apply_stub(const float *m, const float *v, float *out) {
    uint32_t bits;
    memcpy(&bits, &m[2], 4);
    if (bits != 0xbf85f92d) printf("FAIL: tilt %#x\n", (unsigned)bits), failures++;
    memcpy(out, turned, sizeof turned);
}
#include <math.h>  // NAN
static long double length_stub(const float *v) { return (long double)v[0] * v[0] + (long double)v[1] * v[1]; }  // squared: a stand-in
static void multiply_stub(const float *a, const float *b, float *out) {
    out[0] = a[0], out[1] = a[1], out[2] = a[2], out[3] = b[0], out[4] = b[1], out[5] = b[2];
    out[6] = a[6], out[7] = a[7], out[8] = a[8];
}
static long double atan_stub(double x) { return (long double)x * 2; }  // a stand-in: only what it is given matters

// What the stand-in atan makes of a quotient: rounded to a double, doubled, rounded to a float.
static float fake_atan(long double q) { return (float)((long double)(double)q * 2); }

static void mat_case(int line, float x, float y, float z, float turn, float lean) {
    turned[0] = x, turned[1] = y, turned[2] = z;
    float up[3] = {0, 0, 1}, out[9];
    angle_calls = 0;
    vehdraw_mat_from_up(up, out);
    float *g = (float *)game_at(0x8e9f40);
    if (angle_calls != 3 || out[0] != turn || out[1] != 0 || out[2] != 0 || out[3] != 0 || out[4] != 0 || out[5] != lean ||
        out[6] != -1 || out[7] != -2 || out[8] != -3 || g[0] != turn || g[1] != 0 || g[2] != 0)
        printf("FAIL line %d: turn %a lean %a (want %a %a), last row %g %g %g\n", line, (double)out[0], (double)out[5],
               (double)turn, (double)lean, out[6], out[7], out[8]), failures++;
}

static void test_mat(void) {
    game_matrix_from_angles = angles_stub, game_mat_apply = apply_stub, game_vector_length = length_stub;
    game_matrix_multiply = multiply_stub, game_atan = atan_stub;
    float quarter = 1.57f;
    mat_case(__LINE__, 0, 5, 2, 0, fake_atan(25.0L / 2));  // x 0: no turn (the stand-in length is squared)
    mat_case(__LINE__, 3, 0, 0, quarter, quarter);                      // y 0, z 0: a quarter each
    mat_case(__LINE__, 0, 0, 7, 0, 0);                                  // straight up: length 0
    mat_case(__LINE__, NAN, 1, 1, 0, 0);                                // a NaN counts as 0 (and so does its length)
    float len = 5.0f;
    mat_case(__LINE__, 1, 2, 4, fake_atan(1.0L / 2), fake_atan((long double)len / 4));
    mat_case(__LINE__, -1, 3, -2, fake_atan(-1.0L / 3),
             fake_atan((long double)10.0f / -2));
}

// The turn before a move: the shorter way round between two light angles (here a whole turn is 6 and k 2), the frames speed
// times the way times k, truncated, and the step the way over the frames, negative when the way computed from the larger
// angle first is the shorter. No turn gives 0 frames and a NaN step (0 over 0), as the original's does.
static void turn_case(int line, float from, float to, int speed, int want_frames, float want_step) {
    float step = 99;
    int frames = vehdraw_turn_frames(from, to, speed, 6.0f, 2.0f, &step);
    int ok = frames == want_frames && (isnan(want_step) ? isnan(step) : step == want_step);
    if (!ok) printf("FAIL line %d: frames %d step %g (want %d %g)\n", line, frames, step, want_frames, want_step), failures++;
}

static void test_turn(void) {
    turn_case(__LINE__, 0.0f, 1.5f, 4, 12, 0.125f);    // forward 1.5 (the other way 4.5)
    turn_case(__LINE__, 5.0f, 1.0f, 4, 16, 0.125f);    // forward through a whole turn: 2 (back 4)
    turn_case(__LINE__, 2.0f, 1.0f, 4, 8, -0.125f);    // back 1 (forward 5)
    turn_case(__LINE__, 0.0f, 0.75f, 3, 4, 0.1875f);   // 3 * 0.75 * 2 = 4.5 frames, truncated
    turn_case(__LINE__, 3.0f, 3.0f, 4, 0, NAN);         // no turn
}

// The map drawing's arithmetic (veh_draw, base_draw), worked out from the disassembly.
static void rect_case(int line, const int32_t *got, int l, int t, int r, int b) {
    if (got[0] != l || got[1] != t || got[2] != r || got[3] != b) {
        printf("FAIL line %d: rect %d %d %d %d, want %d %d %d %d\n", line, got[0], got[1], got[2], got[3], l, t, r, b);
        failures++;
    }
}
static void int_case(int line, int got, int want) {
    if (got != want) {
        printf("FAIL line %d: %d, want %d\n", line, got, want);
        failures++;
    }
}
static void test_mapdraw(void) {
    int_case(__LINE__, vehdraw_zoom_scale(100, 0, 0, 1), 100);
    int_case(__LINE__, vehdraw_zoom_scale(100, -8, 0, 1), 50);
    int_case(__LINE__, vehdraw_zoom_scale(50, -9, 0, 1), 21);    // 350 / 16, truncated
    int_case(__LINE__, vehdraw_zoom_scale(50, -20, 0, 1), -12);  // -200 / 16, towards zero
    int_case(__LINE__, vehdraw_zoom_scale(100, 0, 3, 4), 75);    // the zoom pair
    int_case(__LINE__, vehdraw_zoom_scale(8, 99, 3, 4), 6);
    int32_t r[4];
    vehdraw_marker_rect(0, 0, -12, 0, 1, 0, r);
    rect_case(__LINE__, r, 8, 4, 17, 12);
    vehdraw_marker_rect(0, 0, -12, 0, 1, 0x200, r);
    rect_case(__LINE__, r, 4, 2, 21, 18);
    vehdraw_marker_rect(100, 50, -12, 0, 1, 0, r);
    rect_case(__LINE__, r, 108, 54, 117, 62);
    basedraw_marker_rect(0, 0, -12, 0, 1, 0, r);
    rect_case(__LINE__, r, 7, 1, 18, 11);
    basedraw_marker_rect(0, 0, -12, 0, 1, 0x200, r);
    rect_case(__LINE__, r, 4, -3, 21, 13);
    int_case(__LINE__, vehdraw_health_colour(10, 0), 0xfa);
    int_case(__LINE__, vehdraw_health_colour(10, 2), 0xfa);
    int_case(__LINE__, vehdraw_health_colour(10, 3), 0xfb);
    int_case(__LINE__, vehdraw_health_colour(10, 6), 0xf9);
    int_case(__LINE__, vehdraw_health_colour(10, 9), 0xf9);
    int_case(__LINE__, vehdraw_health_colour(1, 0), 0xfa);
    int_case(__LINE__, vehdraw_health_colour(30, 9), 0xfa);
    int_case(__LINE__, vehdraw_health_colour(30, 10), 0xfb);
    int_case(__LINE__, basedraw_size(3, 0, 0), 0);
    int_case(__LINE__, basedraw_size(4, 0, 0), 1);
    int_case(__LINE__, basedraw_size(7, 0, 0), 2);
    int_case(__LINE__, basedraw_size(10, 0, 0), 3);
    int_case(__LINE__, basedraw_size(8, 8, 0), 1);
    int_case(__LINE__, basedraw_size(12, 8, 12), 2);
    int_case(__LINE__, basedraw_size(13, 8, 12), 3);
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
    game_vec_add = vadd, game_vec_sub = vsub, game_vec_scale = vscale, game_vec_normalize = vnorm;
    game_vec_cross = vcross;
    test_projection();
    test_view();
    test_mat();
    test_turn();
    test_mapdraw();
    if (failures) return 1;
    printf("engine_vehdraw: ok\n");
    return 0;
}
