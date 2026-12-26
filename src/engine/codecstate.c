// The scene host step `ea_codec SEED ROUNDS`, for eacodec.c (the EA movie library's TGV and MAD codecs, which no game movie
// uses): made-up frames from a seeded generator, decoded by the game's addresses (so the original's code under --original and
// Chiron's otherwise), and a hash of what each call writes put into a state region `eacodec` that snapcheck compares.
//
// Each round runs: the TGV palette conversion, the pixel doubler, the LZ decompressor, the bit unpacker and the block copier on
// their own; a TGV key frame (tgv_unpack) followed by four inter frames and a draw into a 16- or 32-bit target or an 8-bit one;
// then MAD's row conversion, the luma and chroma block copiers, three MAD frames (an intra frame, then intra, inter or kept
// frames with valid bit streams: macroblock modes, motion codes, DC values and run/level codes taken from the code table the
// first frame builds, each block closed by its end code) and one macroblock on its own; then TGV's key frame header, the XA
// and IMA sound decoders and TGQ's fills, coefficient reader (on valid streams) and row writers (called with their registers
// set, by cs_regcall). The game's words the codecs use as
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

// The game's words from 0x9c314c to 0x9c980c as the step found them (round_mad fills part of them with made-up tables).
static uint8_t cs_keep_b[0x9c980c - 0x9c314c];

// Calls a game routine that takes and leaves its values in registers: cs_rin and cs_rout hold eax, ecx, edx, ebx,
// esi, edi and ebp, in that order.
uint32_t cs_rin[7], cs_rout[7], cs_rfn, cs_rsave[4];
void cs_regcall(void);
__asm__(".text\n.globl cs_regcall\ncs_regcall:\n"
        "    movl %ebx, cs_rsave\n    movl %esi, cs_rsave+4\n    movl %edi, cs_rsave+8\n    movl %ebp, cs_rsave+12\n"
        "    movl cs_rin, %eax\n    movl cs_rin+4, %ecx\n    movl cs_rin+8, %edx\n    movl cs_rin+12, %ebx\n"
        "    movl cs_rin+16, %esi\n    movl cs_rin+20, %edi\n    movl cs_rin+24, %ebp\n"
        "    call *cs_rfn\n"
        "    movl %eax, cs_rout\n    movl %ecx, cs_rout+4\n    movl %edx, cs_rout+8\n    movl %ebx, cs_rout+12\n"
        "    movl %esi, cs_rout+16\n    movl %edi, cs_rout+20\n    movl %ebp, cs_rout+24\n"
        "    movl cs_rsave, %ebx\n    movl cs_rsave+4, %esi\n    movl cs_rsave+8, %edi\n    movl cs_rsave+12, %ebp\n    ret\n");
static uint32_t regs_hash(uint32_t h, int mask) {
    for (int k = 0; k < 7; k++) h = fnv32(h, mask >> k & 1 ? cs_rout[k] : 0);
    return h;
}

// A TGQ block's stream as its coefficient reader takes it: bits from the bottom of each byte, the DC byte, then codes
// that end exactly at the block's last position (a run never passes it, since the original would write outside the
// block): 0, 2 and 6 (3 bits) one position, 4 two, 1 and 5 (8 bits) twice the top five bits' zeros (and one more),
// 3 and 7 a 6-bit value or, all ones, an escape byte after.
static uint8_t *lw_p;
static uint32_t lw_acc, lw_n;
static void lw_put(uint32_t v, int n) {
    for (int i = 0; i < n; i++) {
        lw_acc |= (v >> i & 1) << lw_n;
        if (++lw_n == 8) *lw_p++ = lw_acc, lw_acc = 0, lw_n = 0;
    }
}
static void gen_tgq(void) {
    lw_put(rnd() & 0xff, 8);
    for (int n = 63; n > 0;) {
        int k = rnd() % 8, zmax = (k == 5 ? n - 1 : n) / 2;
        if (k == 0 || k == 2 || k == 6) lw_put(k, 3), n -= 1;
        else if (k == 4 && n >= 2) lw_put(4, 3), n -= 2;
        else if ((k == 1 || k == 5) && zmax >= 1) {
            int z = rnd() % (zmax < 31 ? zmax : 31) + 1;
            lw_put(z << 3 | k, 8);
            n -= 2 * z + (k == 5);
        } else if (k == 3 || k == 7) {
            int top = rnd() % 8 == 0 ? 0x3f : rnd() & 0x3f;
            lw_put(top << 2 | 3, 8);
            if (top == 0x3f) lw_put(rnd() & 0xff, 8);
            n -= 1;
        }
    }
}

// TGV's key frame header, the XA and IMA sound decoders, and TGQ's fills, coefficient reader and row writers. TGQ's
// block decoders, which always fault (see eacodec.c), are left out; the writers are reached only from here.
static void round_more(void) {
    // the key frame header: sizes, two words and a palette scaled by the brightness
    setup_params(64, 32, 16, 0);
    P32(0x78) = rnd() % 4 ? rnd() % 300 : rnd();
    fill(data, 0x1000);
    data[6] = rnd(), data[7] = 0;
    if (rnd() % 2) data[7] = 1, data[6] = rnd() % 0x60;
    ((void(FAST *)(void *, const void *))game_at(0x5cd750))(ctx, data);
    slot(fnv(fnv(12, ctx, sizeof ctx), par, sizeof par));
    // XA ADPCM, mono into stereo
    int32_t w[4];
    fill(data, 0x4000);
    fill(target, 0x8000);
    w[0] = rnd() % 4 ? (int32_t)(rnd() % 200) : (int32_t)(rnd() % 400) - 200;
    w[1] = (int16_t)rnd(), w[2] = (int16_t)rnd();
    uint8_t *out = target + 0x40;
    int count = rnd() % 8 == 0 ? -(int)(rnd() % 3) : (int)(rnd() % 1500) + 1;
    int a = ((int (*)(int, int32_t *, int32_t *, int32_t *, const void *, uint8_t **))game_at(0x5cdb90))(
        count, &w[0], &w[1], &w[2], data + 0x800, &out);
    uint32_t h = fnv(fnv32(13, (uint32_t)a), w, 12);
    slot(fnv(fnv32(h, (uint32_t)(out - target)), target, 0x8000));
    // IMA ADPCM, stereo; its working words are put back
    uint8_t keep[16];
    memcpy(keep, game_at(0x694e14), 16);
    fill(data, 0x2000);
    fill(target, 0x4000);
    w[0] = (int32_t)rnd();
    w[1] = (int32_t)((rnd() % 89) * 64 << 16 | (rnd() % 89) * 64);
    count = rnd() % 8 == 0 ? -(int)(rnd() % 3) : (int)(rnd() % 2000) + 1;
    ((void (*)(const void *, void *, int, int32_t *, int32_t *))game_at(0x5ce6e3))(data, target, count, &w[0], &w[1]);
    h = fnv(fnv(14, w, 8), game_at(0x694e14), 16);
    slot(fnv(h, target, 0x4000));
    memcpy(game_at(0x694e14), keep, 16);
    // IMA ADPCM, mono (0x5ce640, uncalled by the game), from an even or odd nibble
    fill(data, 0x2000);
    fill(target, 0x4000);
    w[0] = (int32_t)rnd();
    w[1] = (int32_t)((rnd() % 89) * 64);
    count = rnd() % 8 == 0 ? -(int)(rnd() % 3) : (int)(rnd() % 3000) + 1;
    int first = (int)(rnd() % 4);
    ((void (*)(int, const void *, void *, int, int32_t *, int32_t *))game_at(0x5ce640))(first, data, target, count, &w[0],
                                                                                        &w[1]);
    slot(fnv(fnv(17, w, 8), target, 0x4000));
    // TGQ: a quantizer and pixel tables (put back with the other scratch words), the two fills
    for (int i = 0; i < 64; i++) G32(0x9c5820 + 4 * i) = rnd() % 3 ? rnd() % 0x40000 : rnd();
    fill(game_at(0x9c592c), 0x600);
    int pitch = (int)(rnd() % 64 + 16) * 4 + (int)(rnd() % 4), y[6];
    for (int i = 0; i < 6; i++) y[i] = rnd() % 2 ? (int)(rnd() & 0xff) : (int)rnd();
    typedef void (*fn_fill)(int, int, int, int, int, int, void *, int);
    fill(target, 0x20000);
    ((fn_fill)game_at(0x5cd3b0))(y[0], y[1], y[2], y[3], y[4], y[5], target + 0x100, pitch);
    slot(fnv(15, target, 0x20000));
    ((fn_fill)game_at(0x5cd560))(y[0], y[1], y[2], y[3], y[4], y[5], target + 0x100, pitch);
    slot(fnv(16, target, 0x20000));
    // the coefficient reader over a few blocks of a valid stream, with its scan order (0x9c95a8, which round_mad's
    // made-up tables cover) as the game has it
    memcpy(game_at(0x9c95a8), cs_keep_b + (0x9c95a8 - 0x9c314c), 0x100);
    lw_p = data, lw_acc = 0, lw_n = 0;
    int blocks = rnd() % 4 + 1, head = rnd() % 3 + 1;
    for (int b = 0; b < blocks; b++) gen_tgq();
    for (int i = 0; i < 64; i++) lw_put(rnd() & 0xff, 8);
    uint32_t bits = 0;
    for (int i = 0; i < head; i++) bits |= (uint32_t)data[i] << (8 * i);
    G32(0x9c5928) = bits, G32(0x9c5924) = 8 * head, G32(0x9c5920) = (uint32_t)(uintptr_t)(data + head);
    fill(game_at(0x9c5600), 0x100);
    for (int b = 0; b < blocks; b++) {
        for (int k = 0; k < 7; k++) cs_rin[k] = rnd();
        cs_rfn = (uint32_t)(uintptr_t)game_at(0x5cf150);
        cs_regcall();
        cs_rout[4] -= (uint32_t)(uintptr_t)data;
        h = fnv(regs_hash(17, 0x7f), game_at(0x9c5600), 0x100);
        slot(fnv(fnv32(h, G32(0x9c5920) - (uint32_t)(uintptr_t)data), game_at(0x9c5924), 8));
    }
    // MAD's IDCT passes and the packer's row helper, which only the IDCT and the packer call (Chiron's call their own
    // C), with their registers set: a coefficient block with some rows lacking AC, a row pass into a column of the
    // transposed rows, a column pass into a row; then the helper over made-up samples with ecx's and edx's upper bits
    for (int i = 0; i < 64; i++) G32(0x9c314c + 4 * i) = i % 8 && rnd() % 3 == 0 ? 0 : (uint32_t)(rnd() % 0x40000) - 0x20000;
    for (int r = 0; r < 8; r++)
        if (rnd() % 3 == 0) memset(game_at(0x9c314c + 0x20 * r + 4), 0, 28);
    for (int pass = 0; pass < 2; pass++) {
        fill(target, 0x1000);
        G32(0x9c3004) = (uint32_t)(uintptr_t)(target + 0x100 + 4 * (rnd() % 16));
        for (int k = 0; k < 7; k++) cs_rin[k] = rnd();
        cs_rin[4] = 0x9c314c + 0x20 * (rnd() % 8);
        cs_rfn = (uint32_t)(uintptr_t)game_at(pass ? 0x5cee80 : 0x5ced1d);
        cs_regcall();
        h = fnv(fnv(20 + pass, target, 0x1000), game_at(0x9c3008), 0x9c302c - 0x9c3008);
        slot(fnv32(h, G32(0x9c3004) - (uint32_t)(uintptr_t)target));
    }
    fill(game_at(0x9c5f2c), 0x400);
    fill(work, 0x2000);
    for (int k = 0; k < 7; k++) cs_rin[k] = rnd();
    cs_rin[4] = (uint32_t)(uintptr_t)(work + 0x40 * (rnd() % 16));
    cs_rin[5] = (uint32_t)(uintptr_t)(work + 0x800 + 0x20 * (rnd() % 8));
    cs_rin[6] = (uint32_t)(uintptr_t)(work + 0x1000 + 0x40 * (rnd() % 32));
    cs_rin[1] = rnd() % 2 ? 0 : (rnd() % 4) << 8;
    cs_rin[2] = rnd() % 2 ? 0 : (rnd() % 4) << 8;
    cs_rfn = (uint32_t)(uintptr_t)game_at(0x5ceb12);
    cs_regcall();
    slot(fnv(regs_hash(22, 0x0f), work, 0x2000));
    // the row writers, 32-bit and 16-bit
    for (int wide = 1; wide >= 0; wide--) {
        fill(work, 0x2000);
        for (int k = 0; k < 7; k++) cs_rin[k] = rnd();
        cs_rin[4] = (uint32_t)(uintptr_t)(work + 4 * (rnd() % 256));
        cs_rin[3] = (uint32_t)(uintptr_t)(work + 4 * (rnd() % 256));
        cs_rin[5] = (uint32_t)(uintptr_t)(work + 0x1000 + 4 * (rnd() % 256));
        cs_rfn = (uint32_t)(uintptr_t)game_at(wide ? 0x5cf5c7 : 0x5cf852);
        cs_regcall();
        for (int k = 3; k <= 5; k++) cs_rout[k] -= (uint32_t)(uintptr_t)work;
        slot(fnv(regs_hash(18 + wide, 0x7f), work, 0x2000));
    }
}

// TQI's row writers (0x5d2037 16-bit, 0x5d1b88 32-bit, 0x5d2536 YUY2), its inverse DCT passes (0x5d29e1 rows,
// 0x5d2c0a columns) and TGQ's row pass (0x5d2b20, reached in the game only from TGQ's block decoders, which fault
// first), all eavideo.c's: the movies reach them only through the macroblock decoders, which throw their registers
// away, so the registers they leave are compared here. The sums, clamps and IDCT constants are made up (in the
// scratch words put back after the step); samples stay inside the sums' tables.
void eav_call(uint32_t fn, uint32_t *regs, uint32_t *frame, int n);
static void round_tqi(void) {
    fill(game_at(0x9c5f2c), 0x9c9594 - 0x9c5f2c);
    float k[4] = {0.5411961f, 1.306563f, 0.3826834f, 6755399441055744.0f};
    G32(0x9c9594) = 0xb504f334;
    memcpy(game_at(0x9c9598), k, sizeof k);
    static const uint32_t writers[3] = {0x5d2037, 0x5d1b88, 0x5d2536};
    for (int w = 0; w < 3; w++) {
        int32_t *y = (int32_t *)work, *c = (int32_t *)(work + 0x100);
        for (int i = 0; i < 16; i++) y[i] = (int32_t)(rnd() % 512) - 256;
        for (int i = 0; i < 8; i++) c[i] = (int32_t)(rnd() % 512) - 256, c[64 + i] = (int32_t)(rnd() % 512) - 256;
        fill(target, 0x200);
        for (int i = 0; i < 7; i++) cs_rin[i] = rnd();
        cs_rin[4] = (uint32_t)(uintptr_t)y, cs_rin[5] = (uint32_t)(uintptr_t)c;
        cs_rin[6] = (uint32_t)(uintptr_t)(target + 4 * (rnd() % 32));
        cs_rfn = (uint32_t)(uintptr_t)game_at(writers[w]);
        cs_regcall();
        slot(fnv(regs_hash(30 + w, 0x7f), target, 0x200));
    }
    for (int pass = 0; pass < 3; pass++) {
        int32_t *src = (int32_t *)work;
        for (int i = 0; i < 8; i++) src[i] = (int32_t)(rnd() % 0x200000) - 0x100000;
        if (pass == 0 && rnd() % 3 == 0) memset(src + 1, 0, 28);
        fill(target, 0x200);
        for (int i = 0; i < 7; i++) cs_rin[i] = rnd();
        cs_rin[4] = (uint32_t)(uintptr_t)src;
        cs_rin[5] = (uint32_t)(uintptr_t)(target + 4 * (rnd() % 16));
        uint32_t frame[5];
        for (int i = 0; i < 5; i++) frame[i] = rnd();
        frame[0] = cs_rin[5];
        if (pass < 2) {
            cs_rfn = (uint32_t)(uintptr_t)game_at(pass ? 0x5d2c0a : 0x5d29e1);
            cs_regcall();
        } else {
            memcpy(cs_rout, cs_rin, sizeof cs_rout);
            eav_call((uint32_t)(uintptr_t)game_at(0x5d2b20), cs_rout, frame, 5);
        }
        slot(fnv(fnv(regs_hash(33 + pass, 0x7f), frame, sizeof frame), target, 0x200));
    }
}

int scene_ea_codec(int seed, int rounds, int c, int d) {
    // the game's words used as scratch, put back afterwards
    static uint8_t keep_a[0x9b3370 - 0x9b2d64];
    memcpy(keep_a, game_at(0x9b2d64), sizeof keep_a);
    memcpy(cs_keep_b, game_at(0x9c314c), sizeof cs_keep_b);
    cs_seed = (uint32_t)seed;
    int start = cs_n;
    for (int r = 0; r < (rounds > 0 ? rounds : 1); r++) {
        round_tgv();
        round_mad();
        round_more();
        round_tqi();
    }
    memcpy(game_at(0x9b2d64), keep_a, sizeof keep_a);
    memcpy(game_at(0x9c314c), cs_keep_b, sizeof cs_keep_b);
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
