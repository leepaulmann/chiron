// Unit test for the EA movie library's container (eacontainer.c): the chunk reader's dispatch on ids, the sound
// header's tags, TGQ's quantizer table, the frame pump's placement and the play loop's lag. Values are worked out by
// hand from the disassembly. No game files.
#include <stdio.h>
#include <string.h>

#include "../src/engine/eacontainer.h"

static int failures;

#define EXPECT_INT(got, want)                                                                                  \
    do {                                                                                                       \
        long g_ = (long)(got), w_ = (long)(want);                                                              \
        if (g_ != w_) printf("FAIL line %d: %s is %ld, want %ld\n", __LINE__, #got, g_, w_), failures++;       \
    } while (0)

static uint32_t id(const char *s) { return (uint32_t)(uint8_t)s[0] | (uint32_t)(uint8_t)s[1] << 8 | (uint32_t)(uint8_t)s[2] << 16 | (uint32_t)(uint8_t)s[3] << 24; }

static void test_kinds(void) {
    EXPECT_INT(eacontainer_chunk_kind(id("pIQT")), 4);
    EXPECT_INT(eacontainer_chunk_kind(id("UV2f")), 4);
    EXPECT_INT(eacontainer_chunk_kind(id("kVGT")), 1);
    EXPECT_INT(eacontainer_chunk_kind(id("TGVf")), 2);
    EXPECT_INT(eacontainer_chunk_kind(id("pQGT")), 3);
    EXPECT_INT(eacontainer_chunk_kind(id("MADk")), 5);
    EXPECT_INT(eacontainer_chunk_kind(id("mDAM")), 6);
    EXPECT_INT(eacontainer_chunk_kind(id("MADe")), 7);
    EXPECT_INT(eacontainer_chunk_kind(id("SCHl")), EAC_HEADER);
    EXPECT_INT(eacontainer_chunk_kind(id("SCDl")), EAC_SOUND);
    EXPECT_INT(eacontainer_chunk_kind(id("SNDC")), EAC_SOUND);
    EXPECT_INT(eacontainer_chunk_kind(id("SCCl")), EAC_SKIP);
    EXPECT_INT(eacontainer_chunk_kind(id("SCLl")), EAC_SKIP);
    EXPECT_INT(eacontainer_chunk_kind(id("SCEl")), EAC_END);
    EXPECT_INT(eacontainer_chunk_kind(id("SEND")), EAC_END);
    EXPECT_INT(eacontainer_chunk_kind(id("SEAD")), EAC_SEAD);
    // The one id of the compare tree's middle branch that no path reaches.
    EXPECT_INT(eacontainer_chunk_kind(0x5361436c), EAC_BAD);
    EXPECT_INT(eacontainer_chunk_kind(id("XXXX")), EAC_BAD);
}

static void test_header(void) {
    // "PT\0\0", a tag before the marker skipped, then 0x82 (channels, 1 byte: 2), 0x84 (rate, 2 bytes: 0x5622),
    // 0x81 (bits, 1 byte 0xf0: sign-extended to -16), 0x85 (unknown, skipped), 0x83 (compression, 1 byte: 7), the end.
    const uint8_t body[] = {'P', 'T', 0, 0, 0x80, 2, 0x12, 0x34, 0xfd, 0x82, 1, 2, 0x84, 2, 0x56, 0x22, 0x81, 1,
                            0xf0, 0x85, 3, 1, 2, 3, 0x83, 1, 7, 0x8a};
    int32_t fmt[4] = {9, 9, 9, 9};
    eacontainer_parse_header(body, fmt);
    EXPECT_INT(fmt[0], 2);
    EXPECT_INT(fmt[1], 0x5622);
    EXPECT_INT(fmt[2], -16);
    EXPECT_INT(fmt[3], 7);
    // No tags: the defaults.
    const uint8_t empty[] = {'P', 'T', 0, 0, 0xfd, 0x8a};
    eacontainer_parse_header(empty, fmt);
    EXPECT_INT(fmt[0], 1);
    EXPECT_INT(fmt[1], 22050);
    EXPECT_INT(fmt[2], 16);
    EXPECT_INT(fmt[3], 0);
    // A 3-byte value over 0x7fffff and a 4-byte one kept as it is.
    const uint8_t wide[] = {'P', 'T', 0, 0, 0xfd, 0x84, 3, 0x80, 0, 1, 0x83, 4, 0xff, 0xff, 0xff, 0xfe, 0x8a};
    eacontainer_parse_header(wide, fmt);
    EXPECT_INT(fmt[1], 0x800001 - 0x1000000);
    EXPECT_INT(fmt[3], -2);
}

static void test_tgq(void) {
    int32_t base[64], out[64];
    for (int i = 0; i < 64; i++) base[i] = 0x10000;
    // Quality 100: k = 0, lo = 8, step = 10 - 8 = 2. Entry (r, c): (2 (r + c)) / 14 + 8, as 16.16 times 1.0.
    eacontainer_tgq_qtable(100, base, out);
    EXPECT_INT(out[0], 8 << 16);
    EXPECT_INT(out[7], (14 / 14 + 8) << 16);
    EXPECT_INT(out[63], (28 / 14 + 8) << 16);
    // Quality 0: k = 100, lo = 30, step = 60 - 30 = 30; (7, 7): 420 / 14 = 30, so 60; a base of 0x8000 halves it.
    base[63] = 0x8000;
    eacontainer_tgq_qtable(0, base, out);
    EXPECT_INT(out[0], 30 << 16);
    EXPECT_INT(out[1], (30 / 14 + 30) << 16);
    EXPECT_INT(out[63], 30 << 16);
}

static void test_place(void) {
    int32_t off[2] = {5, 7}, forced[2] = {100, 200}, out[4];
    // Centred (4, 8) on 640x480: a 320x240 frame doubled in x (0x40) and y (0x10).
    eacontainer_place(0x4c | 0x10, 640, 480, 320, 240, off, forced, out);
    EXPECT_INT(out[0], 640);
    EXPECT_INT(out[1], 480);
    EXPECT_INT(out[2], 0);
    EXPECT_INT(out[3], 0);
    // Centred and offset (1, 2); the halving is arithmetic: (300 - 301) >> 1 is -1.
    eacontainer_place(0xf, 300, 200, 301, 100, off, forced, out);
    EXPECT_INT(out[2], -1 + 5);
    EXPECT_INT(out[3], 50 + 7);
    // Forced sizes (0x80, 0x100) after the centring.
    eacontainer_place(0x184, 640, 480, 320, 240, off, forced, out);
    EXPECT_INT(out[0], 100);
    EXPECT_INT(out[1], 200);
    EXPECT_INT(out[2], 160);
}

static void test_behind(void) {
    EXPECT_INT(eacontainer_behind(20, 10), 5);
    EXPECT_INT(eacontainer_behind(10, 10), 0);
    EXPECT_INT(eacontainer_behind(0, 3), 0);
}

int main(void) {
    test_kinds();
    test_header();
    test_tgq();
    test_place();
    test_behind();
    if (failures) return 1;
    printf("engine_eacontainer: all passed\n");
    return 0;
}
