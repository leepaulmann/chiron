// Unit test for the Caviar engine (caviar.c): the fixed-point matrix and block rectangle, the neighbour steps, the
// 16-bit fill, the level-of-detail pick, the box bounds, the context set-up and the model loader on a made-up file,
// in a blank stand-in for the game's memory with the few constants they read. Values are worked out by hand. No game
// files.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/engine/caviar.h"

extern uint8_t *game_test_image;
static int failures;

#define EXPECT_INT(got, want)                                                                                  \
    do {                                                                                                       \
        long g_ = (long)(got), w_ = (long)(want);                                                              \
        if (g_ != w_) printf("FAIL line %d: %s is %ld, want %ld\n", __LINE__, #got, g_, w_), failures++;       \
    } while (0)
#define EXPECT_FLOAT(got, want)                                                                                \
    do {                                                                                                       \
        float g_ = (got), w_ = (want);                                                                         \
        if (memcmp(&g_, &w_, 4)) printf("FAIL line %d: %s is %a, want %a\n", __LINE__, #got, (double)g_, (double)w_), failures++; \
    } while (0)

static void *at(uint32_t addr) { return game_test_image + (addr - 0x400000); }
static void setf(uint32_t addr, float f) { memcpy(at(addr), &f, 4); }
static int32_t get32(uint32_t addr) {
    int32_t v;
    memcpy(&v, at(addr), 4);
    return v;
}

// The game's float constants the tested functions read.
static void constants(void) {
    setf(0x670fe8, 1.4142f);
    setf(0x670fec, 7.0f);
    setf(0x671038, 256.0f);
    setf(0x67103c, 0.0f);
    setf(0x671040, -0.5f);
    setf(0x671044, 0.5f);
    setf(0x671048, 1.0f);
}

static void test_fixed(void) {
    // A matrix with x scaled by 2, y by 0.5 and z by -1, in 8.8: 512, 128, -256; the 0.25 off the diagonal rounds
    // up to 64 and the -0.001953125 (half of 1/256) away from zero, to -1.
    const float m[9] = {2.0f, 0.25f, 0, 0, 0.5f, -0.001953125f, 0, 0, -1.0f};
    caviar_fixed_matrix(m);
    const int16_t *s = at(0x9c0a40);
    EXPECT_INT(s[0], 512);
    EXPECT_INT(s[1], 64);
    EXPECT_INT(s[2], 0);
    EXPECT_INT(s[4], 128);
    EXPECT_INT(s[5], -1);
    EXPECT_INT(get32(0x9c0a54), -256);
    EXPECT_FLOAT(*(float *)at(0x9c0a7c), 512.0f);

    // The block at (1, 2, 3) with sides (4, 6, 8), rounding n / 256 by adding 128 (or -128 for a negative n): its
    // corner x = (512 * 1 + 0 * 3 + 64 * 2 + 128) >> 8 = 3, y = (0 * 1 + -1 * 3 + 128 * 2 + 128) >> 8 = 1. The edges:
    // a = (2048 + 128 >> 8, 0) = (8, 0), b = (384 + 128 >> 8, 768 + 128 >> 8) = (2, 3), c = (0, -8 - 128 >> 8) = (0, -1).
    int16_t o[3] = {1, 2, 3}, d[3] = {4, 6, 8};
    int32_t r[6];
    caviar_block_rect(o, d, r);
    // Corners from (3, 1): +a (11, 1), +b (13, 4), -a (5, 4), -b (3, 1), +c (3, 0), +a (11, 0), +b (13, 3), -a (5, 3).
    // Extremes x 3..13, y 0..4, widened by 2.
    EXPECT_INT(r[0], 1);
    EXPECT_INT(r[1], -2);
    EXPECT_INT(r[2], 15);
    EXPECT_INT(r[3], 6);
    EXPECT_INT(r[4], 15);
    EXPECT_INT(r[5], 9);
}

static void test_steps(void) {
    // The identity in 8.8 and a depth pitch of 0x200: the step (-1, -1, -1) is x = -256, y = -256, z = -256 << 8.
    const float id[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    caviar_fixed_matrix(id);
    *(int32_t *)at(0x9be6b4) = 0x200;
    caviar_steps();
    const int32_t *st = at(0x9c0840);
    EXPECT_INT(st[0], -256);
    EXPECT_INT(st[1], -256);
    EXPECT_INT(st[2], -65536);
    // In order, with (0, 0, 0) left out, step 13 is (0, 0, 1).
    EXPECT_INT(st[4 * 13], 0);
    EXPECT_INT(st[4 * 13 + 1], 0);
    EXPECT_INT(st[4 * 13 + 2], 65536);
    // Packed: (y >> 8) * pitch + (x >> 8) = -0x200 - 1; x << 24 + (y & 0xff) = 0; z halves swapped and masked:
    // 0xffff0000 -> 0x0000ffff -> & 0xff00ffff = 0x0000ffff.
    const int32_t *pk = at(0x9c0ba0);
    EXPECT_INT(pk[1], -0x201);
    EXPECT_INT(pk[0], 0);
    EXPECT_INT((uint32_t)pk[2], 0xffff);
    EXPECT_FLOAT(*(float *)at(0x9c09f4), 256.0f);
}

static void test_fill(void) {
    uint8_t buf[32];
    memset(buf, 0, sizeof buf);
    caviar_fill16(buf + 2, 0x1234, 5);  // even address: a word, then two dwords
    for (int i = 0; i < 5; i++) EXPECT_INT(buf[2 + 2 * i] | buf[3 + 2 * i] << 8, 0x1234);
    EXPECT_INT(buf[12], 0);
    memset(buf, 0, sizeof buf);
    // Odd address: the low byte, then the pattern 0x12341234 rotated right by one bit, 0x091a091a, for the
    // remaining 2 * 3 - 1 = 5 bytes (a dword and a byte).
    caviar_fill16(buf + 1, 0x1234, 3);
    const uint8_t want[7] = {0, 0x34, 0x1a, 0x09, 0x1a, 0x09, 0x1a};
    for (int i = 0; i < 7; i++) EXPECT_INT(buf[i], want[i]);
    EXPECT_INT(buf[7], 0);
}

static void test_lod(void) {
    // Three levels of 0.5, 1 and 2 units a voxel, each 0x40 bytes from the last.
    uint8_t obj[0xc0];
    memset(obj, 0, sizeof obj);
    float sz[3] = {0.5f, 1.0f, 2.0f};
    for (int i = 0; i < 3; i++) {
        obj[0x40 * i] = i < 2;
        memcpy(obj + 0x40 * i + 8, &sz[i], 4);
        int32_t next = 0x40;
        memcpy(obj + 0x40 * i + 0xc, &next, 4);
    }
    EXPECT_INT((const uint8_t *)caviar_lod(obj, 4.0f) - obj, 0);     // 2 pixels a voxel already
    EXPECT_INT((const uint8_t *)caviar_lod(obj, 1.0f) - obj, 0x40);  // 0.5, then 1, whose next (2) is over 1.4142
    EXPECT_INT((const uint8_t *)caviar_lod(obj, 0.5f) - obj, 0x80);  // 0.25, 0.5, then 1, the last level
    EXPECT_INT((const uint8_t *)caviar_lod(obj, 2.0f) - obj, 0);     // 1, but the next (2) is over 1.4142
}

static void test_box(void) {
    const float o[3] = {1, 2, 3}, a[3] = {2, 0, 0}, b[3] = {0, -3, 0}, c[3] = {0, 0, 4};
    float lo[3], hi[3];
    caviar_box(o, a, b, c, lo, hi);
    EXPECT_FLOAT(lo[0], 1.0f);
    EXPECT_FLOAT(lo[1], -1.0f);
    EXPECT_FLOAT(lo[2], 3.0f);
    EXPECT_FLOAT(hi[0], 3.0f);
    EXPECT_FLOAT(hi[1], 2.0f);
    EXPECT_FLOAT(hi[2], 7.0f);
}

// ---- Callbacks for the context and loader ----
static const uint8_t *file;
static int file_len, file_pos, allocs;
static void *cb_alloc(int n) { return allocs++, malloc(n); }
static void cb_free(void *p) { allocs--, free(p); }
static int cb_read(int h, void *buf, int n) {
    if (n > file_len - file_pos) n = file_len - file_pos;
    memcpy(buf, file + file_pos, n);
    file_pos += n;
    return n;
}
static int cb_seek(int h, int n, int whence) { return file_pos += n; }
static int cb_none(void) { return 0; }

static void callbacks(void) {
    uint32_t *cb = at(0x9c0b80);
    cb[0] = (uint32_t)(uintptr_t)cb_alloc, cb[1] = (uint32_t)(uintptr_t)cb_free, cb[2] = (uint32_t)(uintptr_t)cb_read;
    cb[3] = (uint32_t)(uintptr_t)cb_none, cb[4] = (uint32_t)(uintptr_t)cb_seek, cb[5] = (uint32_t)(uintptr_t)cb_none;
    *(uint8_t *)at(0x9c0830) = 3;
}

static void test_context(void) {
    callbacks();
    uint8_t colours[0x1800], target[0x24];
    memset(colours, 7, sizeof colours);
    memset(target, 0, sizeof target);
    int32_t t[7] = {0x1000, 0x2000, 0, 300, 4, 0x400, 0x100};
    memcpy(target, t, sizeof t);
    target[0x20] = 1;
    char *ctx = caviar_context(1, colours, NULL, target, 1);
    if (!ctx) {
        printf("FAIL line %d: no context\n", __LINE__), failures++;
        return;
    }
    int32_t *c = (int32_t *)ctx;
    EXPECT_INT(c[0], 1);
    EXPECT_INT(c[2], 0x7fff);
    EXPECT_INT(c[4], -0x7fff);
    EXPECT_INT(c[0x40 / 4], 299);
    EXPECT_INT(c[0x44 / 4], 3);
    EXPECT_INT(c[0x48 / 4], 300);
    EXPECT_INT(c[0x4c / 4], 4);
    EXPECT_INT(c[0x6c / 4], 0x665640);  // 1 byte a pixel, flag 1
    EXPECT_INT(c[0x7c / 4], 0x63af40);
    EXPECT_INT(c[0x74 / 4], 0x666fd0);
    // Depth rows two bytes of the depth pitch apart, pixel rows a pitch apart.
    const int32_t *rows = (const int32_t *)(uintptr_t)(uint32_t)c[0x60 / 4], *offs = (const int32_t *)(uintptr_t)(uint32_t)c[0x64 / 4];
    EXPECT_INT(rows[3], 0x2000 + 3 * 0x200);
    EXPECT_INT(offs[2], 0x800);
    EXPECT_INT(get32(0x9be69c), 1);
    caviar_context_free(ctx);
    EXPECT_INT(get32(0x9be69c), 0);
    EXPECT_INT(allocs, 0);
}

// A chunk: id, size (header included), body.
static int chunk(uint8_t *at_, int32_t id, const void *body, int n) {
    int32_t size = n + 8;
    memcpy(at_, &id, 4);
    memcpy(at_ + 4, &size, 4);
    if (body) memcpy(at_ + 8, body, n);
    return n + 8;
}

static void test_load(void) {
    callbacks();
    // CVR { version 8.0, name "ab", model { count 1, frames 1, part { name "p", colours "\1" } } }.
    uint8_t part[64], model[128], f[256];
    int pn = 0, mn = 0, n = 8;
    pn += chunk(part + pn, 0x4040100, "p", 1);
    uint8_t frames[0x20];
    int fn = chunk(frames, 0x4040301, "\x01", 1);
    pn += chunk(part + pn, 0x4040300, frames, fn);
    int32_t one = 1;
    mn += chunk(model + mn, 0x4020000, &one, 4);
    mn += chunk(model + mn, 0x4030000, &one, 4);
    mn += chunk(model + mn, 0x4040000, part, pn);
    float version = 8.0f;
    n += chunk(f + n, 0x1000000, &version, 4);
    n += chunk(f + n, 0x2000000, "ab", 2);
    n += chunk(f + n, 0x7000000, "xyz", 3);  // skipped
    n += chunk(f + n, 0x4000000, model, mn);
    chunk(f, 0x525643, NULL, n - 8);
    file = f, file_len = n, file_pos = 0;
    char *m = caviar_load(0);
    if (!m) {
        printf("FAIL line %d: load failed: %s\n", __LINE__, (char *)at(0x9c0d60)), failures++;
        return;
    }
    EXPECT_INT(file_pos, n);
    EXPECT_INT(*(int32_t *)(m + 4), 3);
    EXPECT_FLOAT(*(float *)(m + 8), 8.0f);
    EXPECT_INT(strcmp(*(char **)(m + 0xc), "ab"), 0);
    EXPECT_INT(*(int32_t *)(m + 0x24), 1);
    EXPECT_INT(*(int32_t *)(m + 0x20), 1);
    EXPECT_INT(strcmp(**(char ***)(m + 0x28), "p"), 0);
    EXPECT_INT(***(uint8_t ***)(m + 0x30), 1);
    caviar_free(m);
    EXPECT_INT(allocs, 0);

    // Not a model file.
    f[0] = 'X';
    file_pos = 0;
    strcpy(at(0x6989f0), "bad");
    *(uint32_t *)at(0x6989d0) = (uint32_t)(uintptr_t)at(0x6989f0);
    EXPECT_INT((uintptr_t)caviar_load(0), 0);
    EXPECT_INT(strcmp(at(0x9c0d60), "bad"), 0);
}

int main(void) {
    game_test_image = calloc(0x5d0000, 1);
    constants();
    test_fixed();
    test_steps();
    test_fill();
    test_lod();
    test_box();
    test_context();
    test_load();
    if (failures) {
        printf("%d failures\n", failures);
        return 1;
    }
    printf("ok\n");
    return 0;
}
