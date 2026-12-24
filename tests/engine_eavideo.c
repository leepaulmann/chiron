// Unit test for the EA video decoders (eavideo.c): the mask's bit count, the pixel packer, the quantizer at quality
// 100, the ADPCM decoder on a made-up block and a TQI frame of DC-only blocks into YUY2, in a blank stand-in for the
// game's memory holding the few tables they read. Values are worked out by hand. No game files.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/engine/eavideo.h"

extern uint8_t *game_test_image;
static int failures;

#define EXPECT_INT(got, want)                                                                                  \
    do {                                                                                                       \
        long g_ = (long)(got), w_ = (long)(want);                                                              \
        if (g_ != w_) printf("FAIL line %d: %s is %ld, want %ld\n", __LINE__, #got, g_, w_), failures++;       \
    } while (0)

static void *at(uint32_t addr) { return game_test_image + (addr - 0x400000); }
static void set32(uint32_t addr, uint32_t v) { memcpy(at(addr), &v, 4); }

static void test_bits(void) {
    EXPECT_INT(eavideo_bit_count(0xffffffff), 31);
    EXPECT_INT(eavideo_bit_count(0x80000001), 1);
    EXPECT_INT(eavideo_bit_count(0xf800), 5);
}

static void test_pack(void) {
    // Mid grey in 5:6:5: 16, 32, 16 in both halves.
    EXPECT_INT(eavideo_pack(128, 128, 128, 0xff, 5, 6, 5, 11, 5, 0), 0x84108410);
    // Red -8: rounded -1 and truncated -1, and the borrow runs through blue, green and red of the high half.
    EXPECT_INT(eavideo_pack(-8, 0, 0, 0, 5, 6, 5, 11, 5, 0), 0xf7fff800);
    // A format that is not 16 bits wide gets the guard bits.
    EXPECT_INT(eavideo_pack(0, 0, 0, 0, 4, 4, 4, 8, 4, 0), 0x80008000);
}

static void test_qtable(void) {
    int32_t q[64];
    for (int i = 0; i < 64; i++) set32(0x691f4c + 4 * i, 0x10000 * (i + 1));
    eavideo_tqi_qtable(q, 100);
    for (int i = 0; i < 64; i++) EXPECT_INT(q[i], (i + 1) << 19);
}

static void test_xa(void) {
    // Filter 0 for both channels except the left's second block (filter 1: 0xf0 / 256 of the last sample).
    set32(0x693794, 0), set32(0x6937a4, 0), set32(0x693798, 0xf0), set32(0x6937a8, 0);
    uint8_t src[60];
    memset(src, 0x7f, sizeof src);
    src[0] = 0x00, src[1] = 0x44;   // block 0: shifts 12, so nibble 7 is 0x700 and nibble -1 is -0x100
    src[30] = 0x10, src[31] = 0x44; // block 1: the left channel decays from the last sample
    for (int i = 32; i < 60; i++) src[i] = 0x0f;
    int16_t pcm[120], *out = pcm;
    int32_t pos = 0, l1 = 5, l2 = 6, r1 = 7, r2 = 8;
    eavideo_xa_decode(56, &pos, &l1, &l2, &r1, &r2, src, &out);
    EXPECT_INT(pos, 56);
    EXPECT_INT(out - pcm, 112);
    EXPECT_INT(pcm[0], 0x700);
    EXPECT_INT(pcm[1], -0x100);
    EXPECT_INT(pcm[55], -0x100);
    EXPECT_INT(pcm[56], (0xf0 * 0x700 + 0x80) >> 8);
    EXPECT_INT(pcm[58], (0xf0 * ((0xf0 * 0x700 + 0x80) >> 8) + 0x80) >> 8);
    EXPECT_INT(pcm[57], -0x100);
    EXPECT_INT(r1, -0x100);
    EXPECT_INT(r2, -0x100);
    EXPECT_INT(l1, pcm[110]);
    EXPECT_INT(l2, pcm[108]);
}

static void test_tqi(void) {
    // Every luma DC code is 2 bits long with a size of 1, chroma's are empty; a zero stream then makes each luma DC
    // a difference of -1 and ends every block at once, so the four luma blocks are -1, -2, -3 and -4 (q[0] is
    // 2^17) and both chroma blocks 0. The YUY2 table maps -n to n and 0 to 0x80.
    memset(at(0x9c9928), 0x12, 128);
    memset(at(0x9c99a8), 0x00, 256);
    for (int n = 1; n <= 4; n++) set32(0x9c672c - 8 * n, n);
    set32(0x9c672c, 0x80);
    static uint8_t ctx[0x700], player[0x100];
    static uint32_t stream[16];
    uint32_t frame[16 * 8];
    memset(ctx, 0, sizeof ctx);
    uint8_t *pp = player;
    memcpy(ctx, &pp, 4);
    int32_t w = 16, h = 16, q0 = 1 << 17;
    memcpy(player + 0x64, &w, 4);
    memcpy(player + 0x60, &h, 4);
    memcpy(ctx + 0x3f8, &q0, 4);
    eavideo_tqi_yuy2(ctx, (uint32_t)(uintptr_t)stream, (uint8_t *)frame, 0, 32);
    EXPECT_INT(frame[0], 0x80018001);
    EXPECT_INT(frame[4], 0x80028002);
    EXPECT_INT(frame[8 * 7 + 3], 0x80018001);
    EXPECT_INT(frame[8 * 8], 0x80038003);
    EXPECT_INT(frame[8 * 15 + 7], 0x80048004);
    int32_t pos, pred;
    memcpy(&pos, ctx + 0x3f8 + 0x204, 4);
    memcpy(&pred, ctx + 0x3f8 + 0x100, 4);
    EXPECT_INT(pos, 12);
    EXPECT_INT(pred, -4);
}

int main(void) {
    game_test_image = calloc(0x5d0000, 1);
    test_bits();
    test_pack();
    test_qtable();
    test_xa();
    test_tqi();
    if (failures) return 1;
    printf("engine_eavideo: all passed\n");
    return 0;
}
