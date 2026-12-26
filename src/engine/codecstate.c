// The scene host step `ea_codec SEED ROUNDS`, for eacodec.c (the EA movie library's TGV and MAD codecs, which no game movie
// uses): made-up frames from a seeded generator, decoded by the game's addresses (so the original's code under --original and
// Chiron's otherwise), and a hash of what each call writes put into a state region `eacodec` that snapcheck compares.
//
// Each round runs: the TGV palette conversion, the pixel doubler, the LZ decompressor, the bit unpacker and the block copier on
// their own; a TGV key frame (tgv_unpack) followed by four inter frames and a draw into a 16- or 32-bit target or an 8-bit one;
// then MAD's row conversion, the luma and chroma block copiers, three MAD frames (an intra frame, then intra, inter or kept
// frames with valid bit streams: macroblock modes, motion codes, DC values and run/level codes taken from the code table the
// first frame builds, each block closed by its end code) and one macroblock on its own. The game's words the codecs use as
// scratch (MAD's code and quantizer tables, the colour conversion tables, the frame buffers' allocation flag) are saved and put
// back around the step; the frames are allocated from the game's heap and freed afterwards.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"

void scene_live_state(const char *name, const void *p, size_t size);

#define FAST __attribute__((fastcall))
enum { CS_SLOTS = 1024 };
static uint32_t cs_state[CS_SLOTS];
static int cs_n;
static uint32_t cs_seed;

static uint32_t rnd(void) {
    cs_seed = cs_seed * 1664525u + 1013904223u;
    return cs_seed ^ (cs_seed >> 15);
}
static void fill(void *p, int n) {
    for (int i = 0; i < n; i++) ((uint8_t *)p)[i] = (uint8_t)rnd();
}
static uint32_t fnv(uint32_t h, const void *p, size_t n) {
    for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t *)p)[i]) * 16777619u;
    return h;
}
static uint32_t fnv32(uint32_t h, uint32_t v) { return fnv(h, &v, 4); }
static void slot(uint32_t h) {
    cs_state[cs_n < CS_SLOTS ? cs_n : CS_SLOTS - 1] ^= h;
    if (cs_n < CS_SLOTS) cs_n++;
}

static uint8_t ctx[0x700] __attribute__((aligned(16)));
static uint8_t par[0x800] __attribute__((aligned(16)));
enum { DATA_N = 0x30000, TGT_N = 0x90000, WORK_N = 0x60000 };
static uint8_t data[DATA_N + 0x100] __attribute__((aligned(16)));
static uint8_t target[TGT_N] __attribute__((aligned(16)));
static uint8_t work[WORK_N] __attribute__((aligned(16)));  // blocks and macroblock frames, with room around them
#define C32(o) (*(uint32_t *)(ctx + (o)))
#define CP(o) (*(uint8_t **)(ctx + (o)))
#define P32(o) (*(uint32_t *)(par + (o)))
#define G32(a) (*(uint32_t *)game_at(a))

static void setup_params(int w, int h, int depth, int wide) {
    memset(ctx, 0, sizeof ctx);
    fill(par, sizeof par);
    *(uint8_t **)ctx = par;
    P32(0x60) = h, P32(0x64) = w, P32(0x48) = depth;
    par[4] = (par[4] & ~0x40) | (wide ? 0x40 : 0);
    for (int i = 0; i < 3; i++) P32(0x2c + 4 * i) = rnd() % 9, P32(0x38 + 4 * i) = rnd() % 32;
}

// An LZ stream as the decompressor reads it (header, copies within what is made so far, literal runs, the end code) that
// makes at most `max` bytes (with `exact`, just `max`: a key frame's whole picture, since the heap block is not cleared).
static int make_lz(uint8_t *d, int max, int exact) {
    int o = 0, made = 0;
    uint8_t fl = rnd() & 0xff;
    d[o++] = fl, d[o++] = rnd();
    if (fl & 1) d[o++] = rnd(), d[o++] = rnd(), d[o++] = rnd();
    d[o++] = rnd(), d[o++] = rnd(), d[o++] = rnd();
    int cmds = rnd() % 120;
    for (int i = 0; i < cmds; i++) {
        int kind = rnd() % 4, lits = rnd() % 4, room = max - made - 3;
        if (room < 4) break;
        if (made < 8) kind = 3;
        if (kind == 3) {
            int n = (rnd() % 28 + 1) * 4;
            if (n > room) n = room & ~3;
            d[o++] = 0xe0 | (n / 4 - 1);
            for (int k = 0; k < n; k++) d[o++] = rnd();
            made += n;
            continue;
        }
        int back, len;
        if (kind == 0) {
            len = rnd() % 8 + 3;
            if (len + lits > room) break;
            back = rnd() % (made + lits < 0x400 ? made + lits : 0x400);
            d[o++] = (back >> 8) << 5 | (len - 3) << 2 | lits;
            d[o++] = back;
        } else if (kind == 1) {
            len = rnd() % 64 + 4;
            if (len + lits > room) break;
            back = rnd() % (made + lits < 0x4000 ? made + lits : 0x4000);
            d[o++] = 0x80 | (len - 4);
            d[o++] = lits << 6 | back >> 8;
            d[o++] = back;
        } else {
            len = rnd() % 1024 + 5;
            if (len + lits > room) len = room - lits;
            if (len < 5) break;
            back = rnd() % (made + lits < 0x20000 ? made + lits : 0x20000);
            d[o++] = 0xc0 | (back >> 16 & 1) << 4 | ((len - 5) >> 8) << 2 | lits;
            d[o++] = back >> 8;
            d[o++] = back;
            d[o++] = len - 5;
        }
        for (int k = 0; k < lits; k++) d[o++] = rnd();
        made += lits + len;
    }
    while (exact && max - made >= 4) {
        int n = (max - made) & ~3;
        if (n > 112) n = 112;
        d[o++] = 0xe0 | (n / 4 - 1);
        for (int k = 0; k < n; k++) d[o++] = rnd();
        made += n;
    }
    int lits = exact ? max - made : (int)(rnd() % 4);
    d[o++] = 0xfc | lits;
    for (int k = 0; k < lits; k++) d[o++] = rnd();
    memset(d + o, 0, 8);
    return made;
}

static void put_bits(uint8_t *s, uint32_t pos, uint32_t v) {
    uint32_t cur;
    memcpy(&cur, s + (pos >> 3), 4);
    cur |= v << (pos & 7);
    memcpy(s + (pos >> 3), &cur, 4);
}

// A TGV inter frame of w x h: vectors within the frame's rows, raw and two-colour blocks, block indexes.
static void make_inter(int w, int h) {
    int nvec = rnd() % 40, nraw = rnd() % 20 + 1, npal = rnd() % 20, nbits = 0;  // a raw block for what no vector can copy
    int tot = nvec + nraw + npal;
    if (!tot) nraw = 1, tot = 1;
    while ((1 << nbits) < tot) nbits++;
    if (rnd() % 4 == 0) nbits += rnd() % 3;
    uint16_t hd[4] = {nvec, nraw, npal, nbits};
    fill(data, 0x8000);
    memcpy(data, hd, 8);
    uint8_t *s = data + 12;
    int vbytes = ((nvec * 20 + 0x1f) >> 3) & ~3;
    memset(s, 0, vbytes + 4);
    int vec[2 * 40];
    for (int i = 0; i < 2 * nvec; i++) {
        vec[i] = (i & 1) ? (int)(rnd() % h) - h / 2 : (int)(rnd() % 17) - 8;
        put_bits(s, i * 10, (uint32_t)vec[i] & 0x3ff);
    }
    s += vbytes + nraw * 16 + npal * 8;
    int nblk = w * h / 16;
    memset(s, 0, (nblk * nbits + 64) / 8);
    // a block copied by a vector stays inside the previous frame (outside it lies the heap, which differs between runs)
    for (int i = 0; i < nblk; i++) {
        int k = rnd() % tot, x = i % (w / 4) * 4, y = i / (w / 4) * 4;
        if (k < nvec && (x + vec[2 * k] < 0 || x + vec[2 * k] + 4 > w || y + vec[2 * k + 1] < 0 || y + vec[2 * k + 1] + 4 > h))
            k = nvec + rnd() % (nraw + npal ? nraw + npal : 1);
        put_bits(s, i * nbits, k);
    }
}

// MAD bit streams: 16-bit little-endian words, each read from its top bit.
static uint8_t *bw_p;
static uint32_t bw_acc, bw_n;
static void bw_start(uint8_t *p) { bw_p = p, bw_acc = 0, bw_n = 0; }
static void bw_put(uint32_t v, int n) {
    for (int i = n - 1; i >= 0; i--) {
        bw_acc = bw_acc << 1 | (v >> i & 1);
        if (++bw_n == 16) {
            bw_p[0] = bw_acc, bw_p[1] = bw_acc >> 8;
            bw_p += 2, bw_acc = 0, bw_n = 0;
        }
    }
}
static void bw_end(void) {
    while (bw_n) bw_put(rnd() & 1, 1);
    for (int i = 0; i < 64; i++) bw_put(rnd() & 1, 1);
}
static void gen_motion(void) {
    switch (rnd() % 3) {
    case 0: bw_put(0, 1); break;
    case 1: bw_put(32 + rnd() % 16, 6); break;
    default: bw_put(48, 6); break;
    }
}
// A motion vector component v (0, 1..16 or -16) as its code.
static void put_motion(int v) {
    if (v == 0) bw_put(0, 1);
    else if (v > 0) bw_put(32 + v - 1, 6);
    else bw_put(48, 6);
}
// A component that keeps the macroblock at `at` (of `size`) inside the reference frame, `extra` more for a half pixel.
static int pick_motion(int at, int size, int horizontal) {
    for (int tries = 0; tries < 20; tries++) {
        int r = rnd() % 18, v = r == 0 ? 0 : r == 17 ? -16 : r;
        int span = 16 + (horizontal && (v & 1));
        if (at + v >= 0 && at + v + span <= size) return v;
    }
    return 0;
}
static void gen_intra(void) {
    bw_put(rnd() & 0xff, 8);
    int pos = 1;
    if (G32(0x9b336c) && rnd() % 3) {
        const uint32_t *t = game_at(0x9c344c);
        int k = rnd() % 12;
        for (int tries = 0; k && tries < 2000; tries++) {
            int i = rnd() % 512;
            uint32_t e = t[i];
            int dl = e & 0xff, run = (e >> 16) & 0x3f;
            if (dl < 1 || dl > 9 || pos + run + 1 > 63) continue;
            bw_put((uint32_t)i >> (9 - dl), dl);
            pos += run + 1;
            k--;
        }
    }
    bw_put(2, 2);  // the end of the block
}
// A macroblock at (x, y) of a w x h frame; w 0 lets the vector be anything (the reference has room around it).
static void gen_mb(int inter, int x, int y, int w, int h) {
    uint32_t flags = 0;
    if (inter) {
        int m = rnd() % 3;
        if (m == 0) bw_put(0, 2);
        else {
            if (m == 1) bw_put(1, 1), flags = 0x3ff;
            else {
                flags = 0x40 | (rnd() & 0x3f);
                bw_put(flags, 8);
            }
            if (w) {
                put_motion(pick_motion(x, w, 1));
                put_motion(pick_motion(y, h, 0));
            } else {
                gen_motion();
                gen_motion();
            }
        }
    }
    for (int b = 0; b < 6; b++)
        if (flags >> b & 1) gen_motion();
        else gen_intra();
}

// A hash of a heap block the codec owns, by its size, or 0 when there is none.
static uint32_t block_hash(uint32_t h, const uint8_t *p, size_t n) { return p ? fnv(h, p, n) : fnv32(h, 0); }
// After a key frame the previous frame and the block indexes are uninitialised heap memory and are left out.
static uint32_t tgv_hash(int answer, int key) {
    uint32_t h = fnv32(2166136261u, (uint32_t)answer);
    uint8_t copy[0x660];
    memcpy(copy, ctx, sizeof copy);
    for (int o = 0x638; o <= 0x650; o += 4) memset(copy + o, 0, 4);
    memset(copy, 0, 4);
    h = fnv(h, copy, sizeof copy);
    h = fnv(h, par, sizeof par);
    uint32_t size = (P32(0x64) * P32(0x60) + 15) & ~15u;
    h = block_hash(h, CP(0x638), size);
    if (!key) {
        h = block_hash(h, CP(0x63c), size);
        h = block_hash(h, CP(0x640), (size / 16) * 4);
    }
    h = block_hash(h, CP(0x644), P32(0x60) * 8);
    h = block_hash(h, CP(0x648), C32(0x634) * 16);
    h = block_hash(h, CP(0x64c), C32(0x630) * 8);
    h = block_hash(h, CP(0x650), C32(0x630) * 4);
    return h;
}
static void free_ctx(void) {
    for (int o = 0x638; o <= 0x65c; o += 4)
        if (CP(o)) game_free(CP(o)), CP(o) = NULL;
}
// MAD's globals without the reader's pointer, which is told by its offset into the data.
static uint32_t mad_globals(uint32_t h) {
    h = fnv(h, game_at(0x9b2d64), 0x9b3370 - 0x9b2d64);
    h = fnv(h, game_at(0x9c314c), 0x9c464c - 0x9c314c);
    h = fnv32(h, G32(0x9c464c) - (uint32_t)(uintptr_t)data);
    return fnv(h, game_at(0x9c4650), 8);
}

typedef void(FAST *fn_c)(void *);
typedef void(FAST *fn_draw)(void *, void *, void *, int);
typedef int(FAST *fn_frame)(void *, const void *);
typedef int(FAST *fn_mad)(void *, const void *, void *, int, int);
typedef void(FAST *fn_mb)(void *, void *, int);
typedef void(FAST *fn_lc)(const void *, int, int, void *, int);

static void round_tgv(void) {
    // the palette
    setup_params(64, 32, 16, rnd() & 1);
    ((fn_c)game_at(0x5d3f50))(ctx);
    slot(fnv(1, par, sizeof par));
    // the doubler
    fill(data, 0x4000);
    memset(target, 0, 0x10000);
    ((void (*)(const void *, void *, uint32_t))game_at(0x5d271d))(data, target, (rnd() % 1000 + 1) * 4);
    slot(fnv(2, target, 0x10000));
    // the LZ decompressor
    make_lz(data, 0x30000, 0);
    fill(target, 0x40000);
    ((void (*)(const void *, void *, uint32_t))game_at(0x5d427c))(data, target + 0x100, rnd() % 3);
    slot(fnv(3, target, 0x40000));
    // the bit unpacker
    fill(data, 0x4000);
    fill(target, 0x10000);
    ((void (*)(void *, const void *, int, uint32_t))game_at(0x5d439f))(target, data, rnd() % 600 + 1, rnd() % 25 + 1);
    slot(fnv(4, target, 0x10000));
    // the block copier: indexes, previous frame, current frame, vectors, offsets, raw blocks, width, blocks across and down
    {
        uint8_t *prev = work + 0x8000, *cur = work + 0x14000, *raw = work + 0x18000;
        int32_t *idx = (int32_t *)(work + 0x1c000), *voff = (int32_t *)(work + 0x1e000);
        int bw = rnd() % 10 + 1, bh = rnd() % 6 + 1, ww = bw * 4 + (rnd() % 3) * 4, nv = rnd() % 10;
        fill(prev - 0x4000, 0x8000);
        fill(raw, 0x4000);
        for (int i = 0; i < bw * bh; i++) idx[i] = rnd() % (nv + 30);
        for (int i = 0; i < nv; i++) voff[i] = (int)(rnd() % 400) - 200;
        memset(cur, 0, 0x2000);
        ((void (*)(const void *, void *, void *, int, const void *, const void *, int, int, int))game_at(0x5d4448))(
            idx, prev, cur, nv, voff, raw, ww, bw, bh);
        slot(fnv(5, cur, 0x2000));
    }
    // a key frame, inter frames and the draw
    int w = (rnd() % 8 + 1) * 8, h = (rnd() % 8 + 1) * 4;
    int depth = (int[]){8, 16, 32}[rnd() % 3], wide = rnd() & 1;
    setup_params(w, h, depth, wide);
    C32(0x61c) = rnd() % 4;
    make_lz(data + 3 * (C32(0x61c) + 4), w * h, 1);
    slot(tgv_hash(((fn_frame)game_at(0x5d3df0))(ctx, data), 1));
    for (int f = 0; f < 4; f++) {
        make_inter(w, h);
        slot(tgv_hash(((fn_frame)game_at(0x5d3980))(ctx, data), 0));
    }
    if (depth != 8) ((fn_c)game_at(0x5d3f50))(ctx);
    int pitch = (depth == 8 ? w : depth == 16 ? 2 * w : 4 * w) * (wide ? 2 : 1) + (rnd() % 3) * 4;
    fill(target, 0x20000);
    ((fn_draw)game_at(0x5d4020))(ctx, target, NULL, pitch);
    slot(fnv(6, target, 0x20000));
    free_ctx();
}

static void round_mad(void) {
    // the row conversion, on made-up tables
    fill(game_at(0x9c6f2c), 0x9c980c - 0x9c6f2c);
    fill(data, 0x4000);
    memset(target, 0, 0x4000);
    ((void (*)(const void *, void *, uint32_t))game_at(0x5d2761))(data, target, rnd() % 500 + 1);
    slot(fnv(7, target, 0x4000));
    // the block copiers
    uint8_t *ref = work + 0x8000, *out = work + 0x30000;
    fill(work, 0x2c000);
    memset(out, 0, 0x1000);
    int half = rnd() & 1, stride = rnd() % 64 + 8, delta = (int)(rnd() % 256) - 128;
    ((fn_lc)game_at(0x5d2d20))(ref, half, stride, out, delta);
    slot(fnv(8, out, 0x1000));
    ((fn_lc)game_at(0x5d2e00))(ref, half, stride, out, delta);
    slot(fnv(9, out, 0x1000));
    // frames
    int mw = (rnd() % 4 + 1) * 16, mh = (rnd() % 3 + 1) * 16;
    setup_params(mw, mh, 16, 0);
    G32(0x9b3368) = 0;
    // the quantizer's base, the coefficients' order and the packer's clamp table, which nothing in the game sets up
    for (int i = 0; i < 64; i++) G32(0x9c324c + 4 * i) = rnd() % 0x20000, G32(0x9c334c + 4 * i) = (rnd() % 64) * 4;
    fill(game_at(0x9c5f2c), 0x100);
    fill(target, 0x40000);
    for (int f = 0; f < 3; f++) {
        fill(data, 0x10000);
        int type = f ? 5 + rnd() % 3 : 5;
        data[0xd] = rnd();
        bw_start(data + 0x10);
        for (int m = 0; m < (mw / 16) * (mh / 16); m++) gen_mb(type != 5, m % (mw / 16) * 16, m / (mw / 16) * 16, mw, mh);
        bw_end();
        int pitch = mw * 2 + (rnd() % 3) * 4;
        uint32_t h = fnv32(10, ((fn_mad)game_at(0x5d35b0))(ctx, data, target, pitch, type));
        h = fnv(h, target, 0x40000);
        for (int o = 0x654; o <= 0x65c; o += 4) h = block_hash(h, CP(o), mw * mh * 4);
        slot(mad_globals(h));
    }
    // a macroblock on its own, the reader set on a valid stream
    fill(data, 0x10000);
    G32(0x9b3364) = rnd() & 1;
    bw_start(data);
    gen_mb(G32(0x9b3364), 0, 0, 0, 0);
    bw_end();
    G32(0x9c464c) = (uint32_t)(uintptr_t)(data + 4);
    G32(0x9c4650) = (uint32_t)(data[0] | data[1] << 8) << 16 | (data[2] | data[3] << 8);
    G32(0x9c4654) = 32;
    fill(work, 0x2c000);
    memset(out, 0, 0x8000);
    ((fn_mb)game_at(0x5d2e70))(ref + 0x8000, out, mw);
    slot(mad_globals(fnv(11, out, 0x8000)));
    free_ctx();
}

int scene_ea_codec(int seed, int rounds, int c, int d) {
    // the game's words used as scratch, put back afterwards
    static uint8_t keep_a[0x9b3370 - 0x9b2d64], keep_b[0x9c980c - 0x9c314c];
    memcpy(keep_a, game_at(0x9b2d64), sizeof keep_a);
    memcpy(keep_b, game_at(0x9c314c), sizeof keep_b);
    cs_seed = (uint32_t)seed;
    int start = cs_n;
    for (int r = 0; r < (rounds > 0 ? rounds : 1); r++) {
        round_tgv();
        round_mad();
    }
    memcpy(game_at(0x9b2d64), keep_a, sizeof keep_a);
    memcpy(game_at(0x9c314c), keep_b, sizeof keep_b);
    const char *dir = getenv("CHIRON_USER_DIR");
    char out[512];
    FILE *f = dir && snprintf(out, sizeof out, "%s/eacodec.txt", dir) < (int)sizeof out ? fopen(out, "a") : NULL;
    if (f) {
        for (int i = start; i < cs_n && i < CS_SLOTS; i++) fprintf(f, "%d %d %08x\n", seed, i, cs_state[i]);
        fclose(f);
    }
    fprintf(stderr, "chiron: script: ea_codec %d: %d slots\n", seed, cs_n - start);
    scene_live_state("eacodec", cs_state, sizeof cs_state);
    return 0;
}
