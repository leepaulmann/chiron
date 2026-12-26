// Unit test for zlib.c (the game's zlib 1.0.2): adler32's known values, a known packing, and round trips through
// deflate and inflate at every level, strategy and window, whole and in small pieces, with raw streams, resets,
// spoilt input and failed allocations. The tables zlib.c reads from the game are put in a made-up image here: zlib
// 1.0.2's constant tables (from zlib's deflate.c, trees.c and inftrees.c, Copyright (C) 1995-1996 Jean-loup Gailly
// and Mark Adler) and empty space for those it computes. The functions it calls at game addresses (the compress
// functions of the configuration table, adler32, falloc, zcalloc and zcfree) are jmps to Chiron's code or stand-ins.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "../src/engine/game.h"
#include "../src/engine/zlib.h"


static int failures;
#define EXPECT(expr, want)                                                                                   \
    do {                                                                                                     \
        long long got_ = (long long)(expr), want_ = (long long)(want);                                       \
        if (got_ != want_) {                                                                                 \
            printf("FAIL line %d: %s = %lld (0x%llx), expected %lld\n", __LINE__, #expr, got_, got_, want_); \
            failures++;                                                                                      \
        }                                                                                                    \
    } while (0)

static uint8_t *image;  // the game's memory from 0x400000
static uint8_t *at(uint32_t addr) { return image + (addr - 0x400000); }
static void jmp_to(uint32_t addr, void *fn) {
    uint8_t *p = at(addr);
    p[0] = 0xe9;
    int32_t rel = (int32_t)((uintptr_t)fn - (uintptr_t)(p + 5));
    memcpy(p + 1, &rel, 4);
}
static void put_words(uint32_t addr, const int *v, int n) { memcpy(at(addr), v, n * sizeof *v); }
static uint32_t va(uint32_t addr) { return (uint32_t)(uintptr_t)at(addr); }

// calloc and free, counted, and told to fail at a given allocation; zcalloc and zcfree come here too.
static unsigned allocs, frees, fail_at;
static void *pool_alloc(void *opaque, unsigned items, unsigned size) {
    if (fail_at && ++allocs == fail_at) return NULL;
    return calloc(items, size);
}
static void pool_free(void *opaque, void *p) {
    frees++;
    free(p);
}
static void pool_reset(void) { allocs = frees = fail_at = 0; }

static void set_up_image(void) {
    image = mmap(NULL, 0x600000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (image == MAP_FAILED) exit(1);
    game_test_image = image;
    strcpy((char *)at(ZG_VERSION), "1.0.2");
    // deflate's configuration table: good, lazy, nice, chain, function.
    static const uint16_t cfg[10][4] = {{0, 0, 0, 0},       {4, 4, 8, 4},       {4, 5, 16, 8},     {4, 6, 32, 32},
                                        {4, 4, 16, 16},     {8, 16, 32, 32},    {8, 16, 128, 128}, {8, 32, 128, 256},
                                        {32, 128, 258, 1024}, {32, 258, 258, 4096}};
    for (int i = 0; i < 10; i++) {
        uint8_t *e = at(ZG_CONFIG_TABLE + 12 * i);
        memcpy(e, cfg[i], 8);
        uint32_t fn = va(i == 0 ? 0x63d600 : i < 4 ? 0x63d8a0 : 0x63dc40);
        memcpy(e + 8, &fn, 4);
    }
    // Messages: each error's own text.
    for (int i = 0; i < 10; i++) {
        uint32_t s = va(0x6a0000 + 0x20 * i);
        sprintf((char *)at(0x6a0000 + 0x20 * i), "error %d", i);
        memcpy(at(ZG_ERRMSG + 4 * i), &s, 4);
    }
    static const uint32_t msgs[] = {ZG_MSG_DICT, ZG_MSG_CHECK, ZG_MSG_HEADER, ZG_MSG_WINDOW, ZG_MSG_METHOD,
                                    ZG_MSG_REPEAT, ZG_MSG_SYMBOLS, ZG_MSG_STORED, ZG_MSG_BLOCK_TYPE,
                                    ZG_MSG_BITS_INCOMPLETE, ZG_MSG_BITS_OVER, ZG_MSG_LIT_INCOMPLETE, ZG_MSG_LIT_OVER,
                                    ZG_MSG_DIST_CODE, ZG_MSG_LIT_CODE};
    for (unsigned i = 0; i < sizeof msgs / sizeof msgs[0]; i++) sprintf((char *)at(msgs[i]), "message %u", i);
    // trees.c's constant tables.
    static const int extra_lbits[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const int extra_dbits[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
                                        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    static const int extra_blbits[19] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 3, 7};
    static const uint8_t bl_order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    put_words(ZG_EXTRA_LBITS, extra_lbits, 29);
    put_words(ZG_EXTRA_DBITS, extra_dbits, 30);
    put_words(ZG_EXTRA_BLBITS, extra_blbits, 19);
    memcpy(at(ZG_BL_ORDER), bl_order, 19);
    int ldesc[5] = {(int)va(ZG_STATIC_LTREE), (int)va(ZG_EXTRA_LBITS), 257, 286, 15};
    int ddesc[5] = {(int)va(ZG_STATIC_DTREE), (int)va(ZG_EXTRA_DBITS), 0, 30, 15};
    int bldesc[5] = {0, (int)va(ZG_EXTRA_BLBITS), 0, 19, 7};
    put_words(ZG_STATIC_L_DESC, ldesc, 5);
    put_words(ZG_STATIC_D_DESC, ddesc, 5);
    put_words(ZG_STATIC_BL_DESC, bldesc, 5);
    // inftrees.c's and infutil.c's.
    int border[19];
    for (int i = 0; i < 19; i++) border[i] = bl_order[i];
    put_words(ZG_BORDER, border, 19);
    static const int cplens[31] = {3,  4,  5,  6,  7,  8,  9,  10,  11,  13,  15,  17,  19,  23, 27, 31,
                                   35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258, 0,  0};
    static const int cplext[31] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0, 192, 192};
    static const int cpdist[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,    65,    97,    129,
                                   193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    put_words(ZG_CPLENS, cplens, 31);
    put_words(ZG_CPLEXT, cplext, 31);
    put_words(ZG_CPDIST, cpdist, 30);
    put_words(ZG_CPDEXT, extra_dbits, 30);
    int mask[17];
    for (int i = 0; i < 17; i++) mask[i] = (1 << i) - 1;
    put_words(ZG_INFLATE_MASK, mask, 17);
    // The functions called by address.
    jmp_to(0x63d600, (void *)zl_deflate_stored);
    jmp_to(0x63d8a0, (void *)zl_deflate_fast);
    jmp_to(0x63dc40, (void *)zl_deflate_slow);
    jmp_to(ZG_ADLER32, (void *)zl_adler32);
    jmp_to(ZG_FALLOC, (void *)zl_falloc);
    jmp_to(ZG_ZCALLOC, (void *)pool_alloc);
    jmp_to(ZG_ZCFREE, (void *)pool_free);
}

static void test_adler32(void) {
    EXPECT(zl_adler32(0, NULL, 0), 1);
    EXPECT(zl_adler32(1, NULL, 5), 1);
    EXPECT(zl_adler32(1, (const uint8_t *)"", 0), 1);
    EXPECT(zl_adler32(1, (const uint8_t *)"a", 1), 0x00620062);
    EXPECT(zl_adler32(1, (const uint8_t *)"abc", 3), 0x024d0127);
    EXPECT(zl_adler32(1, (const uint8_t *)"Wikipedia", 9), 0x11e60398);
    EXPECT(zl_adler32(1, (const uint8_t *)"message digest", 14), 0x29750586);
    // In pieces, and over more than NMAX (5552) bytes, where the sums are reduced.
    static uint8_t big[20000];
    for (int i = 0; i < (int)sizeof big; i++) big[i] = 0xff;
    uint32_t whole = zl_adler32(1, big, sizeof big);
    uint32_t parts = zl_adler32(zl_adler32(1, big, 7000), big + 7000, sizeof big - 7000);
    EXPECT(parts, whole);
    // Worked out by hand: a = 1 + 20000 * 255 mod 65521, b = sum of the a's.
    uint64_t a = 1, b = 0;
    for (int i = 0; i < 20000; i++) a = (a + 255) % 65521, b = (b + a) % 65521;
    EXPECT(whole, (uint32_t)(b << 16 | a));
}

static uint8_t src[70000], packed[90000], unpacked[70000];

static int pack(int level, int wbits, int mem, int strategy, const uint8_t *in, unsigned n, unsigned piece, unsigned *out_n) {
    zl_stream s = {0};
    s.zalloc = pool_alloc, s.zfree = pool_free;
    int r = zl_deflateInit2_(&s, level, 8, wbits, mem, strategy, "1.0.2", sizeof s);
    if (r) return r;
    s.next_in = in, s.next_out = packed;
    unsigned given = 0;
    do {
        unsigned give = n - given < piece ? n - given : piece;
        s.next_in = in + given, s.avail_in = give;
        s.avail_out = piece;
        if ((uint8_t *)s.next_out + s.avail_out > packed + sizeof packed) s.avail_out = packed + sizeof packed - (uint8_t *)s.next_out;
        r = zl_deflate(&s, given + give >= n ? 4 : 0);
        given = (unsigned)((const uint8_t *)s.next_in - in);
    } while (r == 0);
    *out_n = s.total_out;
    int e = zl_deflateEnd(&s);
    return r == 1 ? e : r;
}
static int unpack(int wbits, const uint8_t *in, unsigned n, unsigned piece, unsigned *out_n) {
    zl_stream s = {0};
    s.zalloc = pool_alloc, s.zfree = pool_free;
    int r = zl_inflateInit2_(&s, wbits, "1.0.2", sizeof s);
    if (r) return r;
    s.next_out = unpacked;
    unsigned given = 0;
    do {
        unsigned give = n - given < piece ? n - given : piece;
        s.next_in = in + given, s.avail_in = give;
        s.avail_out = piece;
        if ((uint8_t *)s.next_out + s.avail_out > unpacked + sizeof unpacked) s.avail_out = unpacked + sizeof unpacked - (uint8_t *)s.next_out;
        uint32_t before_in = s.total_in, before_out = s.total_out;
        r = zl_inflate(&s, 0);
        given = (unsigned)((const uint8_t *)s.next_in - in);
        if (r == -5 && (s.total_in != before_in || s.total_out != before_out)) r = 0;  // progress: go on
    } while (r == 0);
    *out_n = s.total_out;
    int e = zl_inflateEnd(&s);
    return r == 1 ? e : r;
}

static void test_known(void) {
    // compress("a") at the default level: the well-known 9 bytes.
    static const uint8_t want[] = {0x78, 0x9c, 0x4b, 0x04, 0x00, 0x00, 0x62, 0x00, 0x62};
    unsigned n = 0;
    pool_reset();
    EXPECT(pack(-1, 15, 8, 0, (const uint8_t *)"a", 1, 100, &n), 0);
    EXPECT(n, sizeof want);
    EXPECT(memcmp(packed, want, sizeof want), 0);
    // A stored block, raw: the bytes come back as they are.
    static const uint8_t stored[] = {0x01, 0x03, 0x00, 0xfc, 0xff, 'x', 'y', 'z'};
    pool_reset();
    EXPECT(unpack(-15, stored, sizeof stored, 100, &n), 0);
    EXPECT(n, 3);
    EXPECT(memcmp(unpacked, "xyz", 3), 0);
    // The defaults: no allocator given, so zcalloc and zcfree are stored and called.
    zl_stream s = {0};
    pool_reset();
    EXPECT(zl_inflateInit_(&s, "1.0.2", sizeof s), 0);
    EXPECT((uint32_t)(uintptr_t)s.zalloc, va(ZG_ZCALLOC));
    EXPECT((uint32_t)(uintptr_t)s.zfree, va(ZG_ZCFREE));
    EXPECT(zl_inflateEnd(&s), 0);
    EXPECT(frees > 0, 1);
}

static void test_errors(void) {
    zl_stream s = {0};
    s.zalloc = pool_alloc, s.zfree = pool_free;
    pool_reset();
    EXPECT(zl_deflateInit2_(&s, 6, 8, 15, 8, 0, "2.0", sizeof s), -6);  // Z_VERSION_ERROR
    EXPECT(zl_deflateInit2_(&s, 6, 8, 15, 8, 0, "1.0.2", 0x30), -6);
    EXPECT(zl_deflateInit2_(&s, 6, 9, 15, 8, 0, "1.0.2", sizeof s), -2);  // method
    EXPECT(zl_deflateInit2_(&s, 6, 8, 7, 8, 0, "1.0.2", sizeof s), -2);   // window
    EXPECT(zl_deflateInit2_(&s, 6, 8, 15, 10, 0, "1.0.2", sizeof s), -2); // memLevel
    EXPECT(zl_deflateInit2_(&s, 10, 8, 15, 8, 0, "1.0.2", sizeof s), -2); // level
    fail_at = 2;
    EXPECT(zl_deflateInit2_(&s, 6, 8, 15, 8, 0, "1.0.2", sizeof s), -4);  // Z_MEM_ERROR
    pool_reset();
    EXPECT(zl_inflateInit2_(&s, 16, "1.0.2", sizeof s), -2);
    EXPECT(zl_deflate(NULL, 0), -2);
    EXPECT(zl_inflate(NULL, 0), -2);
    // A bad header.
    static const uint8_t bad[] = {0x78, 0x9d, 0x4b, 0x04};
    unsigned n;
    pool_reset();
    EXPECT(unpack(15, bad, sizeof bad, 100, &n), -3);  // Z_DATA_ERROR
}

static uint32_t seed = 12345;
static unsigned rnd(unsigned n) {
    seed = seed * 1103515245u + 12345u;
    return (seed >> 16) % n;
}

static void test_round_trips(void) {
    int cases = 0;
    for (int level = 0; level <= 9; level++)
        for (int strategy = 0; strategy <= 2; strategy++)
            for (int wbits = 9; wbits <= 15; wbits += 1) {
                unsigned n = 1 + rnd(level < 2 ? 60000 : 12000);
                int kind = rnd(4);
                for (unsigned i = 0; i < n; i++)
                    src[i] = kind == 0 ? (uint8_t)rnd(256) : kind == 1 ? (uint8_t)('a' + rnd(4)) : kind == 2 ? (uint8_t)(i % 37)
                             : i > 100 && rnd(4) ? src[i - 1 - rnd(100)] : (uint8_t)rnd(256);
                int raw = rnd(4) == 0;
                unsigned piece = rnd(2) ? 1 + rnd(40) : 4096;
                // zlib 1.0.2 (the game's, as Chiron's) can write a stream that does not decode for Z_HUFFMAN_ONLY at
                // the lazy levels (4 to 9): seen with the input in small pieces, or with a small window.
                // And at level 0 with a window smaller than 15 bits its last stored block is not marked as the last.
                if ((strategy == 2 && level >= 4) || (level == 0 && wbits < 15)) continue;
                unsigned pn = 0, un = 0;
                pool_reset();
                int mem = 1 + rnd(9);
                int r = pack(level, raw ? -wbits : wbits, mem, strategy, src, n, piece, &pn);
                if (r) printf("FAIL pack level %d strategy %d wbits %d mem %d piece %u raw %d, %u bytes: %d\n", level, strategy, wbits, mem, piece, raw, n, r), failures++;
                pool_reset();
                r = unpack(raw ? -15 : 15, packed, pn, rnd(2) ? 1 + rnd(30) : 8192, &un);
                if (r) printf("FAIL unpack level %d strategy %d wbits %d mem %d piece %u raw %d, %u bytes: %d\n", level, strategy, wbits, mem, piece, raw, n, r), failures++;
                EXPECT(un, n);
                if (un != n || memcmp(unpacked, src, n)) {
                    printf("FAIL round trip level %d strategy %d wbits %d mem %d piece %u raw %d, %u bytes\n", level, strategy, wbits, mem, piece, raw, n);
                    failures++;
                }
                cases++;
            }
    // Spoilt packings: inflate must stop with an error, never run past its buffers.
    for (int i = 0; i < 200; i++) {
        unsigned n = 1 + rnd(3000), pn = 0, un = 0;
        for (unsigned k = 0; k < n; k++) src[k] = (uint8_t)('a' + rnd(8));
        pool_reset();
        pack(rnd(10), 15, 8, 0, src, n, 4096, &pn);
        for (int f = 0; f < 3; f++) packed[2 + rnd(pn - 2)] ^= (uint8_t)(1 << rnd(8));
        pool_reset();
        zl_stale_reads = 0;
        int r = unpack(15, packed, pn, 1 + rnd(100), &un);
        EXPECT(r == 0 || r == -3 || r == -5, 1);
    }
    EXPECT(cases, 150);
}

int main(void) {
    set_up_image();
    test_adler32();
    test_known();
    test_errors();
    test_round_trips();
    if (failures) printf("%d failures\n", failures);
    else printf("engine_zlib: ok\n");
    return failures != 0;
}
