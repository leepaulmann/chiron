// Unit test for the FLIC player's chunk decoders (src/engine/flic.c) on made-up chunks read from memory: no game files needed.
// The expected pixels are worked out from the FLC format and the original's disassembly (its quirks included: the transparent
// word run whose low byte alone is the key, the plain DELTA_FLC's last-byte opcode widening the changed rectangle).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/engine/flic.h"
#include "../src/engine/game.h"

static int failures;
static void check_(const char *what, int got, int want, int line) {
    if (got != want) {
        printf("FAIL line %d: %s = %d (0x%x), expected %d (0x%x)\n", line, what, got, got, want, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(#expr, (int)(expr), (int)(want), __LINE__)

static size_t t_fread(void *p, size_t size, size_t n, void *fp) { return fread(p, size, n, fp); }
static int t_fseek(void *fp, long off, int origin) { return fseek(fp, off, origin); }
static long t_ftell(void *fp) { return ftell(fp); }
static int t_fclose(void *fp) { return fclose(fp); }
static void *t_mem_get(size_t n) { return malloc(n); }
static void t_free(void *p) { free(p); }

enum { TW = 32, TH = 12, X = 2, Y = 1, W = 8, H = 4 };
static uint8_t tpx[TW * TH], bpx[W * H], data[512];
static struct game_buffer target;
static struct game_flic f;
static int n;

static void reset(int flags, int key, int offset) {
    memset(tpx, 0xee, sizeof tpx);
    for (int i = 0; i < W * H; i++) bpx[i] = (uint8_t)(0xc0 + i);
    memset(&target, 0, sizeof target);
    target.bits = tpx, target.width = TW, target.neg_height = -TH, target.pitch = TW;
    target.clip[2] = target.full[2] = TW, target.clip[3] = target.full[3] = TH;
    if (f.file) fclose(f.file);
    memset(&f, 0, sizeof f);
    f.back.bits = bpx, f.back.width = W, f.back.neg_height = -H, f.back.pitch = W;
    f.back.clip[2] = f.back.full[2] = W, f.back.clip[3] = f.back.full[3] = H;
    f.target = &target, f.x = X, f.y = Y, f.width = W, f.height = H, f.flags = 1 | (uint32_t)flags;
    f.key = (uint8_t)key, f.offset = offset;
    n = 0;
}
static void put(int v) { data[n++] = (uint8_t)v; }
static void put16(int v) { put(v & 0xff), put((v >> 8) & 0xff); }
// The chunk's data is in data[0..n): open it and decode the chunk of that type.
static void run(int type) {
    f.file = fmemopen(data, (size_t)n, "rb");
    uint8_t head[6];
    int32_t size = n + 6;
    memcpy(head, &size, 4);
    head[4] = (uint8_t)type, head[5] = (uint8_t)(type >> 8);
    flic_chunk(&f, head);
    EXPECT(ftell(f.file), n);  // left at the chunk's end
}
static int px(int x, int y) { return tpx[(Y + y) * TW + X + x]; }

static void test_brun(int offset) {
    reset(0, 0, offset);
    put(1), put(8), put(0x11);                                                // a run of 8
    put(1), put(-8 & 0xff);
    for (int i = 0; i < 8; i++) put(i + 1);                                   // 8 literal bytes
    put(2), put(3), put(0x22), put(-5 & 0xff), put(0xa), put(0xb), put(0xc), put(0xd), put(0xe);
    put(1), put(8), put(0x33);
    run(15);
    EXPECT(px(0, 0), 0x11 + offset);
    EXPECT(px(7, 0), 0x11 + offset);
    EXPECT(px(0, 1), 1 + offset);
    EXPECT(px(7, 1), 8 + offset);
    EXPECT(px(2, 2), 0x22 + offset);
    EXPECT(px(3, 2), 0xa + offset);
    EXPECT(px(7, 2), 0xe + offset);
    EXPECT(px(7, 3), 0x33 + offset);
    EXPECT(px(8, 0), 0xee);  // outside the movie
    EXPECT(f.rect[0], X), EXPECT(f.rect[1], Y), EXPECT(f.rect[2], X + W), EXPECT(f.rect[3], Y + H);
}

static void test_delta(void) {
    reset(0, 0, 0);
    put16(2);                                  // two lines
    put16(0xffff);                             // skip a line
    put16(0x8005);                             // the line's last byte: 5
    put16(1);                                  // one packet: skip 2, one word
    put(2), put(1), put(0x0b), put(0x0a);
    put16(2);                                  // the next line: two packets
    put(0), put(-2 & 0xff), put(0x01), put(0x02);  // a word twice
    put(1), put(1), put(0xaa), put(0xbb);
    run(7);
    EXPECT(px(7, 1), 5);
    EXPECT(px(2, 1), 0x0b), EXPECT(px(3, 1), 0x0a);
    EXPECT(px(0, 2), 1), EXPECT(px(1, 2), 2), EXPECT(px(2, 2), 1), EXPECT(px(3, 2), 2);
    EXPECT(px(4, 2), 0xee), EXPECT(px(5, 2), 0xaa), EXPECT(px(6, 2), 0xbb);
    EXPECT(px(0, 0), 0xee);  // the skipped line
    // left: the second line's first packet starts at 0; right: the last-byte opcode sets it to the width; rows 1 and 2.
    EXPECT(f.rect[0], X), EXPECT(f.rect[1], Y + 1), EXPECT(f.rect[2], X + W + 1), EXPECT(f.rect[3], Y + 3);
}

static void test_delta_keyed(void) {
    reset(2, 9, 0);
    put16(1);
    put16(4);                                        // four packets
    put(0), put(-1 & 0xff), put(9), put(0x44);       // low byte the key: high byte low, the background's high byte high
    put(0), put(-1 & 0xff), put(0x55), put(9);       // high byte the key: the background's low byte low, low byte high
    put(0), put(-1 & 0xff), put(9), put(9);          // both: the background
    put(0), put(1), put(0x66), put(9);               // literal: the key byte shows the background
    run(7);
    EXPECT(px(0, 0), 0x44), EXPECT(px(1, 0), 0xc1);
    EXPECT(px(2, 0), 0xc2), EXPECT(px(3, 0), 0x55);
    EXPECT(px(4, 0), 0xc4), EXPECT(px(5, 0), 0xc5);
    EXPECT(px(6, 0), 0x66), EXPECT(px(7, 0), 0xc7);
    EXPECT(f.rect[0], X), EXPECT(f.rect[1], Y), EXPECT(f.rect[2], X + W + 1), EXPECT(f.rect[3], Y + 1);
}

static void test_keyed_brun_copy(void) {
    reset(2, 9, 1);
    for (int y = 0; y < H; y++) put(1), put(-8 & 0xff), put(8), put(1), put(8), put(2), put(8), put(3), put(8), put(4);
    run(15);  // with the offset, 8 becomes the key 9
    EXPECT(px(0, 0), bpx[0]), EXPECT(px(1, 0), 2), EXPECT(px(2, 0), bpx[2]), EXPECT(px(7, 3), 5);
    reset(2, 9, 0);
    for (int i = 0; i < W * H; i++) put(i % 3 ? i : 9);
    run(16);
    EXPECT(px(0, 0), bpx[0]), EXPECT(px(1, 0), 1), EXPECT(px(3, 0), bpx[3]), EXPECT(px(7, 3), 31);
}

static void test_copy_black(void) {
    reset(0, 0, 2);
    for (int i = 0; i < W * H; i++) put(i);
    run(16);
    EXPECT(px(0, 0), 2), EXPECT(px(7, 3), 33);
    reset(0, 0, 0);
    run(13);
    EXPECT(px(0, 0), 0), EXPECT(px(7, 3), 0), EXPECT(px(8, 3), 0xee);
    reset(2, 9, 0);
    run(13);
    EXPECT(px(0, 0), bpx[0]), EXPECT(px(7, 3), bpx[31]);
    reset(2, 0, 0);
    run(13);  // no key: nothing drawn
    EXPECT(px(0, 0), 0xee);
}

// An unknown chunk is skipped; a chunk that a decoder overran or left short is left at its end.
static void test_skip_and_frame(void) {
    reset(0, 0, 0);
    for (int i = 0; i < 10; i++) put(i);
    run(4);
    reset(0, 0, 0);
    // A frame: a 16-byte header of type 0xf1fa and two chunks, a COLOR_256 (skipped) and a BLACK.
    int frame_size = 16 + 8 + 6;
    put16(frame_size), put16(0), put16(0xf1fa), put16(2), put16(0), put16(0), put16(0), put16(0);
    put16(8), put16(0), put16(4), put(1), put(2);
    put16(6), put16(0), put16(13);
    f.file = fmemopen(data, (size_t)n, "rb");
    EXPECT(flic_frame(&f, X, Y + 1), 0);
    EXPECT(f.frame, 1);
    EXPECT(px(0, 1), 0), EXPECT(px(0, 0), 0xee), EXPECT(f.rect[1], Y + 1);
    // the last frame: back to the second frame's place (0 here), which is drawn as the first.
    f.header[6] = 1, f.frame = 1;
    EXPECT(flic_frame(&f, X, Y), 0);
    EXPECT(f.frame, 1), EXPECT(px(0, 0), 0);
    EXPECT(flic_rewind(&f), 0), EXPECT(f.frame, 0);
    f.flags = 0;
    EXPECT(flic_frame(&f, X, Y), 7), EXPECT(flic_rewind(&f), 7);
    f.flags = 1, target.bits = NULL;
    EXPECT(flic_frame(&f, X, Y), 0x10);
}

int main(void) {
    static int32_t fill_gap;
    static int32_t copy_rem;
    game_fill_gap = &fill_gap, game_copy_rem = &copy_rem;
    game_fread = t_fread, game_fseek = t_fseek, game_ftell = t_ftell, game_fclose = t_fclose;
    game_mem_get = t_mem_get, game_free = t_free;
    test_brun(0);
    test_brun(3);
    test_delta();
    test_delta_keyed();
    test_keyed_brun_copy();
    test_copy_black();
    test_skip_and_frame();
    if (failures) return 1;
    printf("engine_flic: ok\n");
    return 0;
}
