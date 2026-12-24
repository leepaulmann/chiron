// The game's 3-D vector and matrix helpers (0x627d00..0x6282e0), which the unit renderer (vehdraw.c), the Model
// (model.c), the art loader and the Caviar voxel engine call, and two small integer helpers: the number of times a
// number can be halved before it is 0 (0x628ab0, the graphic window's redraw) and an integer square root
// (quick_root, 0x6290e0, the map's set-up and lighting). Reimplemented from terranx.exe 2.0's disassembly.
//
// Floats. The originals are x87 code: each loads floats, keeps its sums and products on the FPU stack (rounded only
// to the precision control's width, 53 bits as Windows starts a thread) and stores floats. Here the same arithmetic
// is long double, which gcc keeps on the x87 stack and so rounds alike, in the original's order of operations
// (x + y is the same either way round, but (x + y) + z is not x + (y + z)), and every float the original stores and
// loads again goes through rf(), a store to a volatile float, so that gcc rounds there and only there whatever
// -fexcess-precision says. Some of the originals use a value both ways: matrix_from_angles keeps a sine or cosine
// unrounded on the stack after storing its float, and multiplies by one or the other; vec_normalize divides by
// the unrounded length. The sine and cosine are the FPU's own fsin and fcos, not the C library's.
//
// The stores come in the original's order, each after the reads it needs, so a call whose output overlaps an input
// (vec_scale(v, k, v) from the unit renderer, say) gives what the original's gives: mat_apply and mat_multiply read
// the input again after storing each element.
//
// Where the original differs from what one might expect, kept here: bit_count_signed shifts arithmetically, so it
// never ends for a negative number; quick_root returns its argument for 1 or less (negatives too), and its first
// guess is half the number; vec_off_view's tests for "behind the near plane" and "off the left or top" count a
// NaN as off, and its tests for "past the far plane" and "off the right or bottom" do not.
//
// Shadow checks. Each is a SHADOW_WRITER over its output (vec_length and vec_off_view, which only answer, compare
// their answers, the length bit for bit as the original leaves it on the x87 stack). The sweep runs each over a set
// of vectors and matrices each turn: small integers, fractions, signed zeros, a NaN, infinities, a denormal and
// arbitrary values, and outputs that overlap their inputs.
#include "vecmath.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "shadow.h"

enum {
    ONE = 0x670c08,          // float 1.0
    VIEW_SCALE = 0x9c0b00,   // float: the Caviar engine's current scale, which vec_off_view's radius is multiplied by
    VIEW_FACTOR = 0x670c18,  // float 128.0
};

typedef long double ld;

// A float stored and loaded again (fstp, fld).
static float rf(ld x) {
    volatile float f = (float)x;
    return f;
}
static ld x87_sin(ld x) {
    __asm__("fsin" : "+t"(x));
    return x;
}
static ld x87_cos(ld x) {
    __asm__("fcos" : "+t"(x));
    return x;
}
static ld x87_sqrt(ld x) {
    __asm__("fsqrt" : "+t"(x));
    return x;
}
static float gfloat(uint32_t addr) {
    float f;
    memcpy(&f, game_at(addr), 4);
    return f;
}

// The rotation for three angles (yaw a0, pitch a1, roll a2): each sine and cosine is stored as a float, and some
// products use the float, others the value still on the stack.
void mat_from_angles(const float *angles, float *m) {
    ld c0 = x87_cos(angles[0]), s0 = x87_sin(angles[0]);
    ld c1 = x87_cos(angles[1]), s1 = x87_sin(angles[1]);
    ld c2 = x87_cos(angles[2]), s2 = x87_sin(angles[2]);
    float fc0 = rf(c0), fs0 = rf(s0), fc1 = rf(c1), fs1 = rf(s1), fc2 = rf(c2), fs2 = rf(s2);
    m[0] = rf(c1 * fc0);
    float t = rf(s2 * fs1);
    m[1] = rf(c0 * t - (ld)fc2 * fs0);
    ld u = c2 * fs1;
    m[2] = rf(fc0 * u + (ld)fs2 * fs0);
    m[3] = rf((ld)fc1 * fs0);
    m[4] = rf(s0 * t + (ld)fc2 * fc0);
    m[5] = rf(fs0 * u - (ld)fs2 * fc0);
    m[6] = rf(-s1);
    m[7] = rf((ld)fs2 * fc1);
    m[8] = rf((ld)fc2 * fc1);
}

// out = a * b. Each element's three products are summed in the order the original's code does, which is not the
// same for every element.
void mat_multiply(const float *a, const float *b, float *out) {
    out[0] = rf(((ld)a[1] * b[3] + (ld)a[2] * b[6]) + (ld)b[0] * a[0]);
    out[1] = rf(((ld)a[0] * b[1] + (ld)b[4] * a[1]) + (ld)b[7] * a[2]);
    out[2] = rf(((ld)a[0] * b[2] + (ld)a[2] * b[8]) + (ld)a[1] * b[5]);
    out[3] = rf(((ld)b[0] * a[3] + (ld)b[6] * a[5]) + (ld)b[3] * a[4]);
    out[4] = rf(((ld)b[1] * a[3] + (ld)b[7] * a[5]) + (ld)b[4] * a[4]);
    out[5] = rf(((ld)a[5] * b[8] + (ld)a[4] * b[5]) + (ld)a[3] * b[2]);
    out[6] = rf(((ld)b[0] * a[6] + (ld)a[7] * b[3]) + (ld)a[8] * b[6]);
    out[7] = rf(((ld)a[8] * b[7] + (ld)a[7] * b[4]) + (ld)a[6] * b[1]);
    out[8] = rf(((ld)a[6] * b[2] + (ld)a[7] * b[5]) + (ld)a[8] * b[8]);
}

// The inverse by cofactors over the determinant (1 / det stored as a float); two of the cofactors are used unrounded,
// the others as floats. Everything is read before the first store.
void mat_inverse_with(const float *m, float *out, float one) {
    float c0 = rf((ld)m[4] * m[8] - (ld)m[5] * m[7]);
    ld a = (ld)m[3] * m[8] - (ld)m[6] * m[5];
    ld b = (ld)m[3] * m[7] - (ld)m[6] * m[4];
    float c1 = rf((ld)m[1] * m[8] - (ld)m[2] * m[7]);
    float c4 = rf((ld)m[0] * m[8] - (ld)m[2] * m[6]);
    float c7 = rf((ld)m[0] * m[7] - (ld)m[1] * m[6]);
    float c2 = rf((ld)m[1] * m[5] - (ld)m[2] * m[4]);
    float inv = rf(one / (((ld)m[0] * c0 - a * m[1]) + b * m[2]));
    float c5 = rf((ld)m[0] * m[5] - (ld)m[2] * m[3]);
    float c8 = rf((ld)m[0] * m[4] - (ld)m[1] * m[3]);
    out[0] = rf((ld)inv * c0);
    out[1] = rf(-((ld)inv * c1));
    out[2] = rf((ld)inv * c2);
    out[3] = rf(-(inv * a));
    out[5] = rf(-((ld)inv * c5));
    out[4] = rf((ld)inv * c4);
    out[6] = rf(inv * b);
    out[7] = rf(-((ld)inv * c7));
    out[8] = rf((ld)inv * c8);
}
void mat_inverse(const float *m, float *out) { mat_inverse_with(m, out, gfloat(ONE)); }

// out = m v, row by row.
void mat_apply(const float *m, const float *v, float *out) {
    out[0] = rf(((ld)m[1] * v[1] + (ld)m[2] * v[2]) + (ld)v[0] * m[0]);
    out[1] = rf(((ld)m[4] * v[1] + (ld)m[5] * v[2]) + (ld)m[3] * v[0]);
    out[2] = rf(((ld)m[8] * v[2] + (ld)m[7] * v[1]) + (ld)m[6] * v[0]);
}

void vec_add(const float *a, const float *b, float *out) {
    out[0] = rf((ld)b[0] + a[0]);
    out[1] = rf((ld)a[1] + b[1]);
    out[2] = rf((ld)a[2] + b[2]);
}

void vec_sub(const float *a, const float *b, float *out) {
    out[0] = rf((ld)a[0] - b[0]);
    out[1] = rf((ld)a[1] - b[1]);
    out[2] = rf((ld)a[2] - b[2]);
}

void vec_scale(const float *v, float k, float *out) {
    out[0] = rf((ld)v[0] * k);
    out[1] = rf((ld)v[1] * k);
    out[2] = rf((ld)v[2] * k);
}

ld vec_length(const float *v) { return x87_sqrt(((ld)v[1] * v[1] + (ld)v[2] * v[2]) + (ld)v[0] * v[0]); }

// v / |v|: 1 over the unrounded length, stored as a float, times each element.
void vec_normalize_with(const float *v, float *out, float one) {
    float x = v[0];
    float inv = rf(one / vec_length(v));
    out[0] = rf((ld)x * inv);
    out[1] = rf((ld)inv * v[1]);
    out[2] = rf((ld)inv * v[2]);
}
void vec_normalize(const float *v, float *out) { vec_normalize_with(v, out, gfloat(ONE)); }

void vec_cross(const float *a, const float *b, float *out) {
    out[0] = rf((ld)a[1] * b[2] - (ld)b[1] * a[2]);
    out[1] = rf((ld)b[0] * a[2] - (ld)a[0] * b[2]);
    out[2] = rf((ld)a[0] * b[1] - (ld)b[0] * a[1]);
}

// Whether a point in the Caviar engine's view space lies outside the view, with a margin: in front of the near
// plane (view + 0x40) or past the far plane (+ 0x44), or more than the margin (radius times the engine's scale times
// 128, as a float) left of 0, above 0, right of the width (+ 0x58) or below the height (+ 0x5c). The comparisons
// are fcomp's flags: "less" also holds for a NaN, "greater" does not.
uint8_t vec_off_view_with(const float *p, float radius, const void *view, float scale, float factor) {
    const char *v = view;
    float near_z, far_z;
    int32_t width, height;
    memcpy(&near_z, v + 0x40, 4);
    memcpy(&far_z, v + 0x44, 4);
    memcpy(&width, v + 0x58, 4);
    memcpy(&height, v + 0x5c, 4);
    if (!(p[2] >= near_z)) return 1;
    if (p[2] > far_z) return 1;
    ld margin = (ld)radius * scale * factor;
    float r = rf(margin), nr = rf(-margin);
    if (!(p[0] >= nr)) return 1;
    if ((ld)p[0] > (ld)width + r) return 1;
    if (!(p[1] >= nr)) return 1;
    if ((ld)p[1] > (ld)height + r) return 1;
    return 0;
}
uint8_t vec_off_view(const float *p, float radius, const void *view) {
    return vec_off_view_with(p, radius, view, gfloat(VIEW_SCALE), gfloat(VIEW_FACTOR));
}

int bit_count_signed(int x) {
    int n = 0;
    while (x) {
        x >>= 1;
        n++;
    }
    return n;
}

// Newton's method from half the number, until a step no longer goes down.
int quick_root(int x) {
    int r = x >> 1;
    if (x <= 1) return x;
    int last;
    do {
        last = r;
        r = (x / r + r) >> 1;
    } while (r < last);
    return last;
}

// ---- Shadow checks ----------------------------------------------------------------------------------------

extern struct hook_module vecmath_module;

#define V3(p) (double)(p)[0], (double)(p)[1], (double)(p)[2]
SHADOW_WRITER(&vecmath_module, void, mat_from_angles, (const float *a, float *b), (a, b), WRITES(b, 36), "%a, %a, %a", V3(a))
SHADOW_WRITER(&vecmath_module, void, mat_multiply, (const float *a, const float *b, float *c), (a, b, c), WRITES(c, 36),
              "%a, %a, %a, ...", V3(a))
SHADOW_WRITER(&vecmath_module, void, mat_inverse, (const float *a, float *b), (a, b), WRITES(b, 36), "%a, %a, %a, ...", V3(a))
SHADOW_WRITER(&vecmath_module, void, mat_apply, (const float *a, const float *b, float *c), (a, b, c), WRITES(c, 12),
              "..., %a, %a, %a", V3(b))
SHADOW_WRITER(&vecmath_module, void, vec_add, (const float *a, const float *b, float *c), (a, b, c), WRITES(c, 12),
              "%a, %a, %a, %a, %a, %a", V3(a), V3(b))
SHADOW_WRITER(&vecmath_module, void, vec_sub, (const float *a, const float *b, float *c), (a, b, c), WRITES(c, 12),
              "%a, %a, %a, %a, %a, %a", V3(a), V3(b))
SHADOW_WRITER(&vecmath_module, void, vec_scale, (const float *a, float b, float *c), (a, b, c), WRITES(c, 12),
              "%a, %a, %a, %a", V3(a), (double)b)
SHADOW_WRITER(&vecmath_module, void, vec_normalize, (const float *a, float *b), (a, b), WRITES(b, 12), "%a, %a, %a", V3(a))
SHADOW_WRITER(&vecmath_module, void, vec_cross, (const float *a, const float *b, float *c), (a, b, c), WRITES(c, 12),
              "%a, %a, %a, %a, %a, %a", V3(a), V3(b))
SHADOW1(&vecmath_module, int, bit_count_signed, int)
SHADOW1(NULL, int, quick_root, int)

SHADOW_DECLARE(ld, vec_length, (const float *v))
static ld check_vec_length(const float *v) {
    hooks_nested++;
    ld want = orig_vec_length(v);
    hooks_nested--;
    ld got = vec_length(v);
    if (memcmp(&got, &want, 10)) hooks_mismatch(&stats_vec_length, "(%a, %a, %a) = %La, original %La", V3(v), got, want);
    return want;
}
SHADOW_ENTRY(&vecmath_module, ld, vec_length, (const float *v), (v))

SHADOW_DECLARE(uint8_t, vec_off_view, (const float *p, float r, const void *view))
static uint8_t check_vec_off_view(const float *p, float r, const void *view) {
    hooks_nested++;
    uint8_t want = orig_vec_off_view(p, r, view);
    hooks_nested--;
    uint8_t got = vec_off_view(p, r, view);
    if (got != want) hooks_mismatch(&stats_vec_off_view, "(%a, %a, %a, %a) = %d, original %d", V3(p), (double)r, got, want);
    return want;
}
SHADOW_ENTRY(&vecmath_module, uint8_t, vec_off_view, (const float *p, float r, const void *view), (p, r, view))

// ---- The sweep ------------------------------------------------------------------------------------------

static float bits_float(uint32_t bits) {
    float f;
    memcpy(&f, &bits, 4);
    return f;
}
static const uint32_t SPECIAL[] = {0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0x3e800000, 0xbe99999a,
                                   0x40400000, 0x3c23d70a, 0x7fc00000, 0x7f800000, 0xff800000, 0x00000001, 0x3f3504f3,
                                   0xc1200000, 0x3a83126f, 0x3f7fffff, 0x4b000001, 0x7f7fffff, 0x3fc90fdb};
enum { NSPECIAL = sizeof SPECIAL / sizeof SPECIAL[0] };

// A float from a counter: mostly arbitrary values over a few ranges, now and then a special one.
static float sweep_float(uint32_t *seed) {
    uint32_t r = *seed = *seed * 1664525u + 1013904223u;
    switch (r >> 29) {
    case 0: return bits_float(SPECIAL[(r >> 8) % NSPECIAL]);
    case 1: return (float)(int)((r >> 8) % 2001) / 1000.0f - 1.0f;
    case 2: return (float)(int)((r >> 8) % 200001) / 100.0f - 1000.0f;
    case 3: return (float)(int)((r >> 8) % 64) - 32.0f;
    default: return bits_float((r & 0x807fffffu) | (((r >> 23) % 40 + 107) << 23));  // exponents 2^-20 .. 2^19
    }
}

static void vecmath_sweep(void) {
    static uint32_t slice;
    uint32_t seed = ++slice * 2654435761u;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    float a[9], b[9], out[9], k;
    // The special values in every position of a vector, then arbitrary ones.
    for (int i = 0; i < NSPECIAL * 3; i++) {
        for (int j = 0; j < 9; j++) a[j] = b[j] = sweep_float(&seed);
        a[i % 3] = bits_float(SPECIAL[i / 3]);
        b[(i + 1) % 3] = bits_float(SPECIAL[(i / 3 + slice) % NSPECIAL]);
        check_vec_add(a, b, out);
        check_vec_sub(a, b, out);
        check_vec_scale(a, b[0], out);
        check_vec_cross(a, b, out);
        check_vec_normalize(a, out);
        check_vec_length(a);
        check_mat_from_angles(a, out);
    }
    for (int n = 0; n < 400; n++) {
        for (int j = 0; j < 9; j++) a[j] = sweep_float(&seed), b[j] = sweep_float(&seed);
        k = sweep_float(&seed);
        check_vec_add(a, b, out);
        check_vec_sub(a, b, out);
        check_vec_scale(a, k, out);
        check_vec_cross(a, b, out);
        check_vec_normalize(a, out);
        check_vec_length(a);
        check_mat_apply(a, b, out);
        check_mat_multiply(a, b, out);
        check_mat_inverse(a, out);
        // Angles in the range the game uses, and arbitrary ones.
        float ang[3] = {(float)(int)(seed % 6284) / 1000.0f, a[1], (float)(int)((seed >> 12) % 6284) / 1000.0f - 3.142f};
        check_mat_from_angles(ang, out);
        check_mat_from_angles(a, out);
        // Outputs over inputs.
        memcpy(out, a, sizeof out);
        check_vec_scale(out, k, out);
        memcpy(out, a, sizeof out);
        check_vec_normalize(out, out);
        memcpy(out, a, sizeof out);
        check_mat_apply(b, out, out);
        memcpy(out, a, sizeof out);
        check_mat_multiply(out, b, out);
        memcpy(out, b, sizeof out);
        check_mat_multiply(a, out, out);
        memcpy(out, a, sizeof out);
        check_vec_cross(out, b, out);
        memcpy(out, a, sizeof out);
        check_mat_inverse(out, out);
        // A view of the Caviar engine's layout: near and far planes and the width and height.
        uint8_t view[0x60] = {0};
        float near_z = sweep_float(&seed), far_z = near_z + (float)(seed % 1000);
        int32_t w = (int32_t)(seed % 400) - 8, h = (int32_t)((seed >> 9) % 400) - 8;
        memcpy(view + 0x40, &near_z, 4);
        memcpy(view + 0x44, &far_z, 4);
        memcpy(view + 0x58, &w, 4);
        memcpy(view + 0x5c, &h, 4);
        float p[3] = {(float)(int)(seed % 500) - 50.0f + a[0], (float)(int)((seed >> 7) % 500) - 50.0f + a[1], a[2]};
        check_vec_off_view(p, k, view);
        check_vec_off_view(a, b[0], view);
    }
    for (int x = -2; x < 70000; x += x < 64 ? 1 : x >> 6) check_quick_root(x);
    check_quick_root(0x7fffffff);
    for (int x = 0; x < 64; x++) check_bit_count_signed((x * x * x * 977) & 0x7fffffff);
    check_bit_count_signed(0x7fffffff);
    hooks_sweeping = sweeping;
}

static const struct hook vecmath_hooks[] = {
    HOOK(0x627d00, mat_from_angles, 0x83, 0xec, 0x14, 0x8b, 0x4c, 0x24, 0x18),         // sub esp, 0x14; mov ecx, [esp+0x18]
    HOOK(0x627e20, mat_multiply, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x08),      // mov eax, [esp+4]; mov ecx, [esp+8]
    HOOK(0x627f50, mat_inverse, 0x83, 0xec, 0x24, 0x8b, 0x44, 0x24, 0x28),             // sub esp, 0x24; mov eax, [esp+0x28]
    HOOK(0x6280e0, mat_apply, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x08),         // mov eax, [esp+4]; mov ecx, [esp+8]
    HOOK(0x628150, vec_add, 0x8b, 0x44, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04),           // mov eax, [esp+8]; mov ecx, [esp+4]
    HOOK(0x628180, vec_sub, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x08),           // mov eax, [esp+4]; mov ecx, [esp+8]
    HOOK(0x6281b0, vec_scale, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x0c),         // mov eax, [esp+4]; mov ecx, [esp+12]
    HOOK(0x6281e0, vec_length, 0x51, 0x8b, 0x44, 0x24, 0x08),                          // push ecx; mov eax, [esp+8]
    HOOK(0x628220, vec_normalize, 0x51, 0x8b, 0x44, 0x24, 0x08),                       // push ecx; mov eax, [esp+8]
    HOOK(0x628290, vec_cross, 0x8b, 0x4c, 0x24, 0x08, 0x8b, 0x44, 0x24, 0x04),         // mov ecx, [esp+8]; mov eax, [esp+4]
    HOOK(0x6282e0, vec_off_view, 0x8b, 0x4c, 0x24, 0x04, 0x8b, 0x54, 0x24, 0x0c),      // mov ecx, [esp+4]; mov edx, [esp+12]
    HOOK(0x628ab0, bit_count_signed, 0x8b, 0x4c, 0x24, 0x04, 0x33, 0xc0),              // mov ecx, [esp+4]; xor eax, eax
    HOOK(0x6290e0, quick_root, 0x57, 0x8b, 0x7c, 0x24, 0x08),                          // push edi; mov edi, [esp+8]
};

struct hook_module vecmath_module = {"vecmath", vecmath_hooks, HOOK_COUNT(vecmath_hooks), vecmath_sweep, NULL, -1};
