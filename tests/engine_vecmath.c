// Unit test for the vector and matrix helpers (vecmath.c) and the Model's part adders and camera setters (model.c),
// on values whose results are exact or worked out by hand. No game files.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/engine/model.h"
#include "../src/engine/vecmath.h"

static int failures;

static void expect_floats(int line, const float *got, const float *want, int n) {
    for (int i = 0; i < n; i++)
        if (memcmp(&got[i], &want[i], 4)) {
            printf("FAIL line %d: element %d is %a, want %a\n", line, i, (double)got[i], (double)want[i]);
            failures++;
        }
}
#define EXPECT_FLOATS(got, ...)                                                       \
    do {                                                                              \
        const float want_[] = {__VA_ARGS__};                                          \
        expect_floats(__LINE__, got, want_, (int)(sizeof want_ / sizeof want_[0])); \
    } while (0)
#define EXPECT_INT(got, want)                                                                    \
    do {                                                                                         \
        long g_ = (long)(got), w_ = (long)(want);                                                \
        if (g_ != w_) printf("FAIL line %d: %s is %ld, want %ld\n", __LINE__, #got, g_, w_), failures++; \
    } while (0)

static void test_vectors(void) {
    float a[3] = {1.5f, -2.0f, 4.0f}, b[3] = {0.25f, 3.0f, -1.0f}, out[3];
    vec_add(a, b, out);
    EXPECT_FLOATS(out, 1.75f, 1.0f, 3.0f);
    vec_sub(a, b, out);
    EXPECT_FLOATS(out, 1.25f, -5.0f, 5.0f);
    vec_scale(a, -0.5f, out);
    EXPECT_FLOATS(out, -0.75f, 1.0f, -2.0f);
    // a x b = (-2 * -1 - 3 * 4, 0.25 * 4 - 1.5 * -1, 1.5 * 3 - 0.25 * -2)
    vec_cross(a, b, out);
    EXPECT_FLOATS(out, -10.0f, 2.5f, 5.0f);
    float v[3] = {3.0f, 4.0f, 12.0f};
    long double len = vec_length(v);
    if (len != 13.0L) printf("FAIL line %d: length %La\n", __LINE__, len), failures++;
    // (0, 0, -2) / 2: 1 / 2 is exact, so each element is exact.
    float down[3] = {0.0f, 0.0f, -2.0f};
    vec_normalize_with(down, out, 1.0f);
    EXPECT_FLOATS(out, 0.0f, 0.0f, -1.0f);
    // In place, as the unit renderer calls it.
    vec_scale(v, 2.0f, v);
    EXPECT_FLOATS(v, 6.0f, 8.0f, 24.0f);
}

static void test_matrices(void) {
    float a[9] = {1, 2, 3, 4, 5, 6, 7, 8, 10}, b[9] = {2, 0, 1, 1, 3, 0, 0, 1, 4}, out[9];
    // Row by column: row 0 of a times b is (1*2 + 2*1 + 3*0, 1*0 + 2*3 + 3*1, 1*1 + 2*0 + 3*4).
    mat_multiply(a, b, out);
    EXPECT_FLOATS(out, 4, 9, 13, 13, 21, 28, 22, 34, 47);
    float v[3] = {1, -1, 2}, w[3];
    mat_apply(a, v, w);
    EXPECT_FLOATS(w, 5, 11, 19);
    // The output over the input: each row is stored before the next reads the vector again, so row 1 sees x = 5
    // (6*2 - 5 + 4*5 = 27) and row 2 sees x = 5 and y = 27 (10*2 + 8*27 + 7*5 = 271).
    memcpy(w, v, sizeof w);
    mat_apply(a, w, w);
    EXPECT_FLOATS(w, 5, 27, 271);
    float d[9] = {2, 0, 0, 0, 4, 0, 0, 0, 8};
    mat_inverse_with(d, out, 1.0f);
    EXPECT_FLOATS(out, 0.5f, -0.0f, 0, -0.0f, 0.25f, -0.0f, 0, -0.0f, 0.125f);
    // Angles 0 give the identity; a quarter turn of yaw (pi/2 as a float, whose cosine is not quite 0) turns x to y.
    float zero[3] = {0, 0, 0};
    mat_from_angles(zero, out);
    EXPECT_FLOATS(out, 1, 0, 0, 0, 1, 0, -0.0f, 0, 1);
    float yaw[3] = {(float)M_PI_2, 0, 0};
    mat_from_angles(yaw, out);
    EXPECT_INT(fabsf(out[0]) < 1e-7f, 1);
    EXPECT_INT(out[3] == 1.0f, 1);
    EXPECT_INT(out[1] == -1.0f, 1);
    EXPECT_INT(out[8] == 1.0f, 1);
}

static void test_off_view(void) {
    uint8_t view[0x60] = {0};
    float near_z = 1.0f, far_z = 100.0f;
    int32_t w = 200, h = 100;
    memcpy(view + 0x40, &near_z, 4);
    memcpy(view + 0x44, &far_z, 4);
    memcpy(view + 0x58, &w, 4);
    memcpy(view + 0x5c, &h, 4);
    // The margin is radius * scale * factor: 0.5 * 1 * 8 = 4 pixels.
    float in[3] = {-4.0f, 104.0f, 50.0f};
    EXPECT_INT(vec_off_view_with(in, 0.5f, view, 1.0f, 8.0f), 0);
    float left[3] = {-4.5f, 0, 50.0f};
    EXPECT_INT(vec_off_view_with(left, 0.5f, view, 1.0f, 8.0f), 1);
    float right[3] = {204.5f, 0, 50.0f};
    EXPECT_INT(vec_off_view_with(right, 0.5f, view, 1.0f, 8.0f), 1);
    float edge[3] = {204.0f, 104.0f, 100.0f};
    EXPECT_INT(vec_off_view_with(edge, 0.5f, view, 1.0f, 8.0f), 0);
    float behind[3] = {0, 0, 0.5f};
    EXPECT_INT(vec_off_view_with(behind, 0.5f, view, 1.0f, 8.0f), 1);
    float far[3] = {0, 0, 100.5f};
    EXPECT_INT(vec_off_view_with(far, 0.5f, view, 1.0f, 8.0f), 1);
    // A NaN depth is off (the "in front of the near plane" test is a less-than whose flags a NaN sets).
    float nan_z[3] = {0, 0, NAN};
    EXPECT_INT(vec_off_view_with(nan_z, 0.5f, view, 1.0f, 8.0f), 1);
    // A NaN x is off too; a NaN margin makes the left test fail first.
    float nan_x[3] = {NAN, 0, 50.0f};
    EXPECT_INT(vec_off_view_with(nan_x, 0.5f, view, 1.0f, 8.0f), 1);
}

static void test_integers(void) {
    EXPECT_INT(bit_count_signed(0), 0);
    EXPECT_INT(bit_count_signed(1), 1);
    EXPECT_INT(bit_count_signed(255), 8);
    EXPECT_INT(bit_count_signed(256), 9);
    EXPECT_INT(bit_count_signed(0x7fffffff), 31);
    EXPECT_INT(quick_root(-5), -5);
    EXPECT_INT(quick_root(0), 0);
    EXPECT_INT(quick_root(1), 1);
    // 2: guess 1, then (2 + 1) / 2 = 1, not lower: 1.
    EXPECT_INT(quick_root(2), 1);
    // 3: guess 1, then (3 + 1) / 2 = 2, higher: stops at 1.
    EXPECT_INT(quick_root(3), 1);
    EXPECT_INT(quick_root(16), 4);
    EXPECT_INT(quick_root(99), 9);
    EXPECT_INT(quick_root(100), 10);
    EXPECT_INT(quick_root(1000000), 1000);
}

// A made-up model data block: 2 frames of 3 parts.
static void test_model_parts(void) {
    static uint8_t m[0x13d0];
    model_ctor(m);
    uint32_t aspect;
    memcpy(&aspect, m, 4);
    EXPECT_INT(aspect, 0x3f2aaaab);
    EXPECT_INT(*(int32_t *)(m + 0x13cc), 0);
    // Slots as reset would allocate them.
    static uint8_t blocks[200][1 + 12 + 36];
    for (int i = 0; i < 200; i++) {
        void **s = (void **)(m + 0x74c + 12 * i);
        s[0] = blocks[i], s[1] = blocks[i] + 1, s[2] = blocks[i] + 13;
    }
    static uint8_t colours[3][2] = {{5, 6}, {7, 8}, {9, 10}};
    static float offsets[3][2][3] = {{{1, 2, 3}, {4, 5, 6}}, {{7, 8, 9}, {10, 11, 12}}, {{0, 0, 0}, {-1, -2, -3}}};
    static float mats[3][2][9];
    for (int p = 0; p < 3; p++)
        for (int f = 0; f < 2; f++)
            for (int k = 0; k < 9; k++) mats[p][f][k] = (float)(p * 100 + f * 10 + k);
    static uint32_t pairs[3][2] = {{1, 2}, {3, 4}, {5, 6}};
    static uint8_t table[0x400];
    struct {
        void *colour;
        float *offset;
        float *matrix;
    } parts[3];
    for (int p = 0; p < 3; p++) parts[p].colour = colours[p], parts[p].offset = &offsets[p][0][0], parts[p].matrix = &mats[p][0][0];
    uint8_t cm[0x34] = {0};
    void *tp = table;
    int32_t frames = 2, nparts = 3;
    void *pp = pairs, *partp = parts;
    memcpy(cm + 0x14, &tp, 4);
    memcpy(cm + 0x20, &frames, 4);
    memcpy(cm + 0x24, &nparts, 4);
    memcpy(cm + 0x2c, &pp, 4);
    memcpy(cm + 0x30, &partp, 4);
    uint8_t data[12] = {0};
    void *cmp = cm;
    memcpy(data + 8, &cmp, 4);

    // Frame 3 is frame 1 of 2.
    EXPECT_INT(model_add(m, data, 3), 0);
    EXPECT_INT(*(int32_t *)(m + 0x13cc), 3);
    EXPECT_INT(blocks[1][0], 8);
    EXPECT_FLOATS((float *)(blocks[1] + 1), 10, 11, 12);
    EXPECT_FLOATS((float *)(blocks[2] + 13), 210, 211, 212, 213, 214, 215, 216, 217, 218);
    EXPECT_INT(*(uint32_t *)(m + 0x10ac + 4) - (uint32_t)(uintptr_t)table, 0x302);
    EXPECT_INT(*(uint32_t *)(m + 0x10c + 8 * 2), 5);
    EXPECT_INT(*(uint32_t *)(m + 0x10c + 8 * 2 + 4), 6);

    // Through an offset, with a table of its own, at frame 2 (frame 0 of 2).
    float off[3] = {0.5f, -1.0f, 2.0f};
    static uint8_t mine[16];
    EXPECT_INT(model_add_at_tex(m, data, mine, off, 2), 0);
    EXPECT_INT(*(int32_t *)(m + 0x13cc), 6);
    EXPECT_INT(blocks[3][0], 5);
    EXPECT_FLOATS((float *)(blocks[3] + 1), 1.5f, 1.0f, 5.0f);
    EXPECT_INT(*(uint32_t *)(m + 0x10ac + 4 * 4) == (uint32_t)(uintptr_t)mine, 1);
    EXPECT_INT(model_add_at(m, data, NULL, 0), 0x10);
    EXPECT_INT(model_add_at_tex(m, data, NULL, off, 0), 0x10);
    EXPECT_INT(model_add(m, NULL, 0), 0x10);
    uint8_t empty[12] = {0};
    EXPECT_INT(model_add_tex(m, empty, table, 0), 7);

    // The last slots: two fit, then 1.
    *(int32_t *)(m + 0x13cc) = 198;
    EXPECT_INT(model_add_tex(m, data, mine, 0), 1);
    EXPECT_INT(*(int32_t *)(m + 0x13cc), 200);

    // The camera.
    float pos[3] = {1, 2, 3}, mat[9] = {9, 8, 7, 6, 5, 4, 3, 2, 1};
    model_view(m, pos, mat);
    float got[12];
    memcpy(got, m + 0xa5, 48);
    EXPECT_FLOATS(got, 1, 2, 3, 9, 8, 7, 6, 5, 4, 3, 2, 1);
    model_view(m, NULL, pos);
    memcpy(got, m + 0xa5, 12);
    EXPECT_FLOATS(got, 1, 2, 3);
    model_scale(m, 0x40400000);
    float s = model_get_scaling(m);
    EXPECT_FLOATS(&s, 3.0f);
    model_light(m, 0, 0, 0);
    memcpy(got, m + 0x38, 36);
    EXPECT_FLOATS(got, 1, 0, 0, 0, 1, 0, -0.0f, 0, 1);
}

// The Vector3 and Matrix3 methods (all but normalized, which calls the game's square root).
static void test_classes(void) {
    float a[3] = {1.5f, -2.0f, 4.0f}, b[3] = {0.25f, 3.0f, -1.0f}, out[3] = {9, 9, 9};
    EXPECT_INT(v3_add(a, out, b) == out, 1);
    EXPECT_FLOATS(out, 1.75f, 1.0f, 3.0f);
    v3_sub(a, out, b);
    EXPECT_FLOATS(out, 1.25f, -5.0f, 5.0f);
    v3_cross(a, out, b);
    EXPECT_FLOATS(out, -10.0f, 2.5f, 5.0f);
    // a . b = 0.375 - 6 - 4
    if (v3_dot(a, b) != -9.625L) printf("FAIL line %d: dot\n", __LINE__), failures++;
    float t[3] = {1.5f, -2.0f, 4.0f};
    EXPECT_INT(v3_add_to(t, b) == t, 1);
    EXPECT_FLOATS(t, 1.75f, 1.0f, 3.0f);
    v3_sub_from(t, b);
    EXPECT_FLOATS(t, 1.5f, -2.0f, 4.0f);
    // scale changes the vector and copies it out.
    v3_scale(t, out, -2.0f);
    EXPECT_FLOATS(t, -3.0f, 4.0f, -8.0f);
    EXPECT_FLOATS(out, -3.0f, 4.0f, -8.0f);
    EXPECT_INT(v3_zero(t) == t, 1);
    EXPECT_FLOATS(t, 0, 0, 0);
    // Equal: -0 equals 0, and a NaN equals anything (fcomp's flag).
    float z[3] = {-0.0f, 0, 0}, n[3] = {NAN, 0, 0}, one[3] = {1, 0, 0};
    EXPECT_INT(v3_equal(t, z), 1);
    EXPECT_INT(v3_equal(n, one), 1);
    EXPECT_INT(v3_equal(one, t), 0);

    float m[9], p[9] = {1, 2, 3, 4, 5, 6, 7, 8, 10}, q[9] = {2, 0, 1, 1, 3, 0, 0, 1, 4}, r[9];
    m3_identity(m);
    EXPECT_FLOATS(m, 1, 0, 0, 0, 1, 0, 0, 0, 1);
    m3_mul(p, r, q);
    EXPECT_FLOATS(r, 4, 9, 13, 13, 21, 28, 22, 34, 47);
    memcpy(m, p, sizeof m);
    m3_mul_by(m, q);
    EXPECT_FLOATS(m, 4, 9, 13, 13, 21, 28, 22, 34, 47);
    float v[3] = {1, -1, 2}, w[3];
    m3_apply(p, w, v);
    EXPECT_FLOATS(w, 5, 11, 19);
    m3_add(p, r, q);
    EXPECT_FLOATS(r, 3, 2, 4, 5, 8, 6, 7, 9, 14);
    memcpy(m, p, sizeof m);
    m3_add_to(m, q);
    m3_sub_from(m, q);
    EXPECT_INT(m3_equal(m, p), 1);
    m3_scale_by(m, 0.5f);
    EXPECT_FLOATS(m, 0.5f, 1, 1.5f, 2, 2.5f, 3, 3.5f, 4, 5);
    m3_scaled(p, r, 2.0f);
    EXPECT_FLOATS(r, 2, 4, 6, 8, 10, 12, 14, 16, 20);
    EXPECT_INT(m3_equal(r, p), 0);
}

int main(void) {
    test_vectors();
    test_classes();
    test_matrices();
    test_off_view();
    test_integers();
    test_model_parts();
    if (failures) {
        printf("%d failures\n", failures);
        return 1;
    }
    printf("engine_vecmath: ok\n");
    return 0;
}
