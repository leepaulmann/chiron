// The EA video library's decoders: the movie player linked into terranx.exe (the game's intro, interlude and secret
// project movies, movies\*.wve). Reimplemented from terranx.exe 2.0's disassembly.
//
// A movie is an EA stream: chunks of video (pIQT, the TQI codec: MPEG-1-like intra frames of 16x16 macroblocks) and
// sound (SCDl, EA's stereo ADPCM), read and decoded on the player's own thread. What is here:
//
// - The colour tables the player builds when a movie starts (stream_setup, 0x5cbe30, which stays the original's):
//   the packed YUV tables of the 16-bit and 32-bit pixel formats (0x5cc150 with its packer 0x5cbc00, 0x5cc2b0),
//   the YUV to RGB sums and channel clamps (0x5cc450, x87) and the mask's bit count (0x5cc430).
// - TQI: the quantizer table of a frame (0x5cd2d0, x87), the frame loops for 16-bit, 32-bit and YUY2 surfaces
//   (0x5cd8d0, 0x5cd980, 0x5cda30) and, called only from these, the macroblock decoders (0x5d1466, 0x5d1842,
//   0x5d1654, 0x5d1278), the block decoder (0x5d0aab: the DC differences and, at 0x5d0d82, the run/level codes),
//   the row and column inverse DCTs (0x5d29e1, 0x5d2c0a, x87 with the 1.5*2^52 rounding trick) and the colour
//   writers (0x5d2037, 0x5cf852, 0x5d1b88, 0x5d2536).
// - SCDl: the stereo ADPCM decoder (0x5cdd10), called from the sound chunk's handler (0x5ca310).
//
// What stays the original's. The frame pump (0x5cc940), which calls the quantizer and the frame loops: most of it is
// DirectDraw (lost surfaces restored, the surfaces locked and unlocked, the YUY2 overlay tried first: 0x5cdad0,
// 0x5cc860) and the dispatch to the other codecs, and a scene reaches only its direct-buffer path. The other codecs,
// which no movie of the game uses (every movie is TQI video with SCDl sound): TGQ (the pump's type 3: 0x5cfaed and
// 0x5d02cc with the coefficient reader 0x5cf150, the fills 0x5cd3b0 and 0x5cd560; 0x5cfaed's row transforms are
// called without their destination register set, so a TGQ frame would fault), TGV and MAD (types 1, 2, 5 to 7:
// 0x5cd750, 0x5d3df0, 0x5d3f50, 0x5d3980, 0x5d35b0, 0x5d4020 and the kernels they share: 0x5ce6e3, 0x5ce85c,
// 0x5cea09, 0x5ceb12, 0x5ced1d, 0x5cee80, 0x5cef8a, 0x5cf5c7, 0x5cdb90), and 0x5cf2f0, which nothing calls. The
// 32-bit macroblock decoder for frames without TQI's "field" bit (0x5d1a30) decodes onto its own return address and
// converts the TGQ buffer instead; every movie of the game has the bit set, and eavideo_tqi32 calls it by address,
// as the original does. The container, the threads and the start and stop handshake (0x5c9ec0 to 0x5cbbf5,
// stream_setup 0x5cbe30, 0x5cc710, 0x5cdfa0 to 0x5ce63f) are the original's too.
//
// Quirks kept: the TQI frame loops step down a row of macroblocks by (pitch & ~1) * 16 (16-bit) or (pitch & ~3) * 16
// (32-bit); the fast 16-bit writer (0x5cf852, TGQ's, reached by TQI frames without the field bit) takes TQI's
// samples, already scaled down, as TGQ's scaled by 2^17, so such a frame comes out nearly flat; a run of zero
// coefficients is counted in a byte, so a corrupt stream wraps it instead of stopping; table lookups use the
// samples as they come, unclamped, as the original does (a wild sample reads whatever lies there).
//
// Like a screen (see CLAUDE.md), the module has no shadow checks: the decoders run on the player's thread. The hooks
// are UI_HOOKs, checked by eavideo.scene, whose host step `eav_play` (scene.c) decodes whole movies with a player of
// its own in direct-buffer mode by the game's addresses (the colour tables, the original's pump with the quantizer
// and every frame loop, the ADPCM decoder on every sound chunk) and hashes the tables, each frame and each sound
// chunk. Every function was also compared with the original bit for bit by a harness outside the repository that
// maps terranx.exe: frames and sound chunks of all 61 movies in every target format, the table builders over six
// pixel formats, and random streams, inputs and qualities, at both x87 precision controls (0x27f and 0x37f).
#include "eavideo.h"

#include <stdint.h>
#include <string.h>

#include "game.h"
#include "../ui/ui.h"

typedef long double ld;

enum {
    QBASE = 0x691f4c,       // the TQI quantizer's base matrix (64 ints, the IDCT's scale folded in)
    QWEIGHT = 0x69204c,     // its weights (64 ints)
    ZIGZAG = 0x9c95ac,      // the scan order, indexed by the count of coefficients left (64 ints and beyond)
    DC_LUMA = 0x9c9928,     // DC size codes: 128 bytes (length | size << 4) by the next 7 bits
    DC_CHROMA = 0x9c99a8,   // the same for chroma, 256 bytes by the next 8 bits
    IDCT_SQRT2 = 0x9c9594,  // sqrt(2)/2 as a 0.32 fraction
    IDCT_A = 0x9c9598,      // floats: 0.5412, 1.3066, 0.3827
    IDCT_B = 0x9c959c,
    IDCT_C = 0x9c95a0,
    IDCT_ROUND = 0x9c95a4,  // 1.5 * 2^52: a sum's low word is the rounded integer
    YUV_Y = 0x9c592c,       // packed tables, 128 entries each (stream_setup's 0x5cc150 or 0x5cc2b0)
    YUV_V = 0x9c5b2c,
    YUV_U = 0x9c5d2c,
    CLIP = 0x9c5f2c,        // the 0..255 clamp of -0x200..0x1ff, wrapped by 0x3ff (stream_setup)
    YUY2_T = 0x9c672c,      // the YUY2 writer's table: CLIP read at a stride of 8
    SUM_Y = 0x9c6f2c,       // the YUV sums (0x5cc450), 512 entries each, read from their middle
    SUM_U = 0x9c772c,
    SUM_V = 0x9c7f2c,
    CLAMP_R = 0x9c872c,     // the channel clamps (0x5cc450)
    CLAMP_G = 0x9c8bf4,
    CLAMP_B = 0x9c900c,
    TGQ_Y = 0x9c5000,       // TGQ's sample buffer, which the field-less 32-bit decoder converts
    // Floats and doubles of the x87 code.
    K_QSCALE = 0x66d8d0,    // float
    K_QWEIGHT = 0x66fc1c,   // float
    K_Q100 = 0x66fc20,      // double
    K_YBIAS = 0x66fc18,     // float
    K_ONE = 0x66fc08,       // doubles: the sums' bias and four coefficients
    K_C10 = 0x66fc10,
    K_C00 = 0x66fc00,
    K_CF8 = 0x66fbf8,
    K_CF0 = 0x66fbf0,
};

// The image's displacement from its preferred base, so that addresses of game memory are plain sums (a table read
// with a wild index wraps at 32 bits, as in the original).
static uintptr_t base;
static void bind(void) {
    if (!base) base = (uintptr_t)game_at(0x400000) - 0x400000;
}
static uint32_t rd(uint32_t addr) {
    uint32_t v;
    memcpy(&v, (void *)(uintptr_t)(uint32_t)(base + addr), 4);
    return v;
}
static void wr(uint32_t addr, uint32_t v) { memcpy((void *)(uintptr_t)(uint32_t)(base + addr), &v, 4); }
static uint8_t rdb(uint32_t addr) { return *(uint8_t *)(uintptr_t)(uint32_t)(base + addr); }
static float rdf(uint32_t addr) {
    float f;
    memcpy(&f, (void *)(uintptr_t)(uint32_t)(base + addr), 4);
    return f;
}
static double rdd(uint32_t addr) {
    double d;
    memcpy(&d, (void *)(uintptr_t)(uint32_t)(base + addr), 8);
    return d;
}
// A word of plain memory (a pointer the caller gave).
static uint32_t pk(uint32_t p) { return *(uint32_t *)(uintptr_t)p; }

// The library's 16.16 multiply: the 64-bit product shifted down 16, rounded by the last bit shifted out.
static int32_t fixmul(int32_t a, int32_t b) {
    int64_t p = (int64_t)a * b;
    return (int32_t)(uint32_t)((uint64_t)(p >> 16) + (uint64_t)((p >> 15) & 1));
}
// x86 shifts take their count mod 32.
static uint32_t shl(uint32_t x, int n) { return x << (n & 31); }
static int32_t sar(int32_t x, int n) { return x >> (n & 31); }

// _ftol: truncation toward zero through a 64-bit integer, the low half kept.
static int32_t ftol(ld x) {
    uint16_t cw, chop;
    int64_t r;
    __asm__ volatile("fnstcw %0" : "=m"(cw));
    chop = cw | 0xc00;
    __asm__ volatile("fldcw %1\n\tfistpll %0\n\tfldcw %2" : "=m"(r) : "m"(chop), "m"(cw), "t"(x) : "st");
    return (int32_t)r;
}
// A float stored and reloaded.
static ld rf(ld x) {
    volatile float f = (float)x;
    return f;
}
// A double stored, its low word read back.
static int32_t low_word(ld x) {
    volatile double d = (double)x;
    uint64_t u;
    memcpy(&u, (const void *)&d, 8);
    return (int32_t)(uint32_t)u;
}

// ---- Colour tables ----

// 0x5cc430: the set bits among bits 0..30 of a mask.
int __attribute__((fastcall)) eavideo_bit_count(uint32_t mask) {
    int n = 0;
    for (int i = 0; i < 31; i++)
        if (mask & (1u << i)) n++;
    return n;
}

// One channel of the packer: v scaled down to `bits` bits, rounded away from zero and clamped (the signed range
// of the bits), and truncated. The half added for rounding is 1 << (7 - bits) with the count taken mod 32, so an
// 8-bit channel adds 2^31 (the 32-bit formats use their own tables, 0x5cc2b0).
static void pack_channel(int32_t v, int bits, int32_t *rounded, int32_t *truncated) {
    int32_t div = (int32_t)shl(1, 8 - bits);
    *truncated = v / div;
    int32_t lim = (int32_t)shl(1, bits);
    if (v < 0) {
        int32_t r = (v - (int32_t)shl(1, 7 - bits)) / div;
        *rounded = r < 1 - lim ? 1 - lim : r;
    } else {
        int32_t r = ((int32_t)shl(1, 7 - bits) + v) / div;
        *rounded = r > lim - 1 ? lim - 1 : r;
    }
}

// 0x5cbc00: three signed channel values (red, green, blue; blue is the first stack argument) packed twice into a
// 16-bit pixel pair's halves: rounded into the low half, truncated into the high one, each borrowing from the next
// higher channel when negative, so that sums of entries carry between the fields. A format that is not 16 bits
// wide gets the guard bits 0x80008000.
uint32_t __attribute__((fastcall)) eavideo_pack(int32_t red, int32_t green, int32_t blue, int unused, int rbits,
                                                 int gbits, int bbits, int rshift, int gshift, int bshift) {
    int32_t rq, rt, gq, gt, bq, bt;
    pack_channel(red, rbits, &rq, &rt);
    pack_channel(green, gbits, &gq, &gt);
    pack_channel(blue, bbits, &bq, &bt);
    if (bq < 0) gq--;
    if (gq < 0) rq--;
    if (rq < 0) bt--;
    if (bt < 0) gt--;
    if (gt < 0) rt--;
    uint32_t bmask = shl(1, bbits) - 1, gmask = shl(1, gbits) - 1, rmask = shl(1, rbits) - 1;
    uint32_t v = shl(bmask & bt, bshift + 16) | shl(gmask & gt, gshift + 16) | shl(rmask & rt, rshift + 16) |
                 shl(bmask & bq, bshift) | shl(gmask & gq, gshift) | shl(rmask & rq, rshift);
    if (rbits + gbits + bbits != 16) v |= 0x80008000;
    return v;
}

// The odd numbers -127..127 as the tables index them: entry i is (signed char)(2i + 1).
static int32_t odd(int i) { return (int8_t)(uint8_t)(i * 2 + 1); }

// 0x5cc150: the 16-bit format's tables. Luma: 128 + the odd value in all three channels; blue and red difference:
// their green and blue (or red and green) contributions. The first argument (0xff) is unused; rbits arrives in
// edx.
void __attribute__((fastcall)) eavideo_tables16(int unused, int rbits, int gbits, int bbits, int rshift, int gshift,
                                                int bshift) {
    bind();
    for (int i = 0; i < 128; i++) {
        int32_t y = odd(i) + 0x80;
        wr(YUV_Y + 4 * i, eavideo_pack(y, y, y, 0xff, rbits, gbits, bbits, rshift, gshift, bshift));
    }
    for (int i = 0; i < 128; i++) {
        int32_t v = odd(i);
        wr(YUV_U + 4 * i, eavideo_pack(0, fixmul(v, (int32_t)0xffffa7ea), fixmul(v, 0x1c5a1), 0, rbits, gbits, bbits,
                                       rshift, gshift, bshift));
    }
    for (int i = 0; i < 128; i++) {
        int32_t v = odd(i);
        wr(YUV_V + 4 * i, eavideo_pack(fixmul(v, 0x166e9), fixmul(v, (int32_t)0xffff4931), 0, 0, rbits, gbits, bbits,
                                       rshift, gshift, bshift));
    }
}

// 0x5cc2b0: the 32-bit format's tables, a byte per channel with a borrow byte above (alpha is the luma's
// argument, 0xff, less a borrow).
void __attribute__((fastcall)) eavideo_tables32(int alpha) {
    bind();
    for (int i = 0; i < 128; i++) {
        int32_t edx = odd(i) + 0x80, esi = edx, eax = edx, edi = alpha;
        if (edx < 0) {
            esi = edx - 1;
            if (esi < 0) eax = esi;
            if (eax < 0) edi = alpha - 1;
        }
        wr(YUV_Y + 4 * i, (((uint32_t)edi << 8 | (eax & 0xff)) << 8 | (esi & 0xff)) << 8 | (edx & 0xff));
    }
    for (int i = 0; i < 128; i++) {
        int32_t v = odd(i), g = fixmul(v, (int32_t)0xffffa7ea), b = fixmul(v, 0x1c5a1), esi = 0, ecx = 0, edx = g;
        if (b < 0) edx = g - 1;
        if (edx < 0) ecx = -1, esi = -1;
        wr(YUV_U + 4 * i, (((uint32_t)esi << 8 | (ecx & 0xff)) << 8 | (edx & 0xff)) << 8 | (b & 0xff));
    }
    for (int i = 0; i < 128; i++) {
        int32_t v = odd(i), r = fixmul(v, 0x166e9), g = fixmul(v, (int32_t)0xffff4931), edx = 0;
        if (g < 0) r--;
        if (r < 0) edx = -1;
        wr(YUV_V + 4 * i, (((uint32_t)edx << 8 | (r & 0xff)) << 8 | (g & 0xff)) << 8);
    }
}

// One channel clamp table: 0..255 scaled to the channel's bits (rounded, capped), at its shift, and, in a format
// of 16 bits or less, the truncated value again in the high half.
static void clamp_table(uint32_t at, int from, int to, int bits, int shift, uint32_t total) {
    for (int v = from; v < to; v += 2, at += 4) {
        int c = v < 0 ? 0 : v > 255 ? 255 : v;
        int32_t trunc = sar(c, 8 - bits);
        int32_t r = sar((int32_t)shl(1, 7 - bits) + c, 8 - bits);
        int32_t cap = (int32_t)shl(1, bits) - 1;
        if (r > cap) r = cap;
        uint32_t out = shl(r, shift);
        wr(at, out);
        if (total <= 16) wr(at, shl(trunc, shift + 16) + out);
    }
}

// 0x5cc450: the YUV sums the precise writers add up (three fields of 9 bits: red at 23, green at 11, blue at 0,
// biased by 0x100; luma also carries a constant borrow pattern) and the channel clamps the sums index. fmt is the
// player's channel description at +0x2c: bits of red, green and blue, their shifts, the mask and the total.
void __attribute__((fastcall)) eavideo_tables_rgb(const int32_t *fmt, void *ctx) {
    bind();
    for (int i = -256; i < 256; i++) {
        int32_t c = i < -64 ? -64 : i > 63 ? 63 : i;
        uint32_t slot = (uint32_t)((i - 0xc0) & 0x1ff) * 4;
        ld x = (ld)c + (ld)rdf(K_YBIAS);
        wr(SUM_Y + slot, (uint32_t)c * 4097u * 2048u + (uint32_t)c + 0x4883d8a9u);
        int32_t a = ftol(rdd(K_ONE) - x * rdd(K_C10));
        int32_t b = ftol(x * rdd(K_C00) + rdd(K_ONE));
        wr(SUM_U + slot, ((uint32_t)(a & 0x1ff) << 11) + (uint32_t)(b & 0x1ff));
        int32_t d = ftol(rdd(K_ONE) - x * rdd(K_CF8));
        int32_t e = ftol(x * rdd(K_CF0) + rdd(K_ONE));
        wr(SUM_V + slot, ((uint32_t)(d & 0x1ff) + ((uint32_t)(e & 0x1ff) << 12)) << 11);
    }
    clamp_table(CLAMP_R, -0xb1, 0x1b3, fmt[0], fmt[3], (uint32_t)fmt[7]);
    clamp_table(CLAMP_G, -0x85, 0x187, fmt[1], fmt[4], (uint32_t)fmt[7]);
    clamp_table(CLAMP_B, -0xe1, 0x1e3, fmt[2], fmt[5], (uint32_t)fmt[7]);
}

// ---- TQI ----

// 0x5cd2d0: the quantizer of a frame: the base matrix scaled by the weights at the frame's quality (quality 100:
// by 8 throughout), and the DC entry by 8 whatever the quality.
void eavideo_tqi_qtable(int32_t *q, int quality) {
    bind();
    if (quality == 100) {
        for (int i = 0; i < 64; i++) q[i] = fixmul((int32_t)rd(QBASE + 4 * i), 0x80000);
    } else {
        ld f = rf(((ld)rdd(K_Q100) - (ld)quality) * (ld)rdf(K_QSCALE));
        for (int i = 0; i < 64; i++) {
            int32_t m = ftol((ld)(int32_t)rd(QWEIGHT + 4 * i) * f * (ld)rdf(K_QWEIGHT));
            q[i] = fixmul((int32_t)rd(QBASE + 4 * i), m);
        }
    }
    q[0] = fixmul((int32_t)rd(QBASE), 0x80000);
}

// The bit reader: 32 bits from bit `pos` of a stream of little-endian words, most significant first.
static uint32_t peek(uint32_t stream, uint32_t pos) {
    uint32_t a = pk(stream + (pos >> 5) * 4), b = pk(stream + (pos >> 5) * 4 + 4), n = pos & 31;
    return n ? a << n | b >> (32 - n) : a;
}

// 0x5d29e1 (TQI's use: the destination in edi): a row of the inverse DCT (an AAN butterfly, three products in
// x87 and two by sqrt(2)/2 in fixed point), written as a column of the 9-wide work matrix; a row with no AC
// coefficients is its DC throughout.
static void idct_row(const int32_t *s, int32_t *out) {
    if (!(s[2] | s[5] | s[1] | s[6] | s[3] | s[7] | s[4])) {
        for (int i = 0; i < 8; i++) out[9 * i] = s[0];
        return;
    }
    uint32_t odd_sum = (uint32_t)s[3] + (uint32_t)s[5], d53 = (uint32_t)s[5] - (uint32_t)s[3];
    uint32_t sum17 = (uint32_t)s[7] + (uint32_t)s[1], d17 = (uint32_t)s[1] - (uint32_t)s[7];
    uint32_t all = odd_sum + sum17, mid = sum17 - odd_sum;
    ld b = (ld)(int32_t)d53, c = (ld)(int32_t)d17;
    ld p = c * (ld)rdf(IDCT_B), q = c + b, r = b * (ld)rdf(IDCT_A), t = q * (ld)rdf(IDCT_C);
    ld sb = r + t, sa = p - t;
    int32_t z = (int32_t)(((int64_t)(int32_t)mid * (int32_t)rd(IDCT_SQRT2)) >> 32) * 2;
    int32_t A = low_word(sa + (ld)rdf(IDCT_ROUND)), B = low_word(sb + (ld)rdf(IDCT_ROUND));
    uint32_t bz = (uint32_t)B + z, za = (uint32_t)z + A, aall = (uint32_t)A + all;
    uint32_t s26 = (uint32_t)s[6] + (uint32_t)s[2], d26 = (uint32_t)s[2] - (uint32_t)s[6];
    uint32_t s04 = (uint32_t)s[4] + (uint32_t)s[0], d04 = (uint32_t)s[0] - (uint32_t)s[4];
    uint32_t w = (uint32_t)(int32_t)(((int64_t)(int32_t)d26 * (int32_t)rd(IDCT_SQRT2)) >> 32) * 2;
    uint32_t e0 = s26 + w, e1 = w + d04, e2 = d04 - w, f0 = e0 + s04, f1 = s04 - e0;
    out[9 * 2] = (int32_t)(e2 + bz);
    out[9 * 5] = (int32_t)(e2 - bz);
    out[9 * 3] = (int32_t)(f1 + B);
    out[9 * 4] = (int32_t)(f1 - B);
    out[9 * 0] = (int32_t)(f0 + aall);
    out[9 * 1] = (int32_t)(za + e1);
    out[9 * 6] = (int32_t)(e1 - za);
    out[9 * 7] = (int32_t)(f0 - aall);
}

// 0x5d2c0a: a column of the inverse DCT over a row of the work matrix, scaled down by 2^17 into 8 samples.
static void idct_col(const int32_t *s, int32_t *out) {
    uint32_t odd_sum = (uint32_t)s[3] + (uint32_t)s[5], d53 = (uint32_t)s[5] - (uint32_t)s[3];
    uint32_t sum17 = (uint32_t)s[7] + (uint32_t)s[1], d17 = (uint32_t)s[1] - (uint32_t)s[7];
    uint32_t all = odd_sum + sum17, mid = sum17 - odd_sum;
    ld b = (ld)(int32_t)d53, c = (ld)(int32_t)d17;
    ld p = c * (ld)rdf(IDCT_B), q = c + b, r = b * (ld)rdf(IDCT_A), t = q * (ld)rdf(IDCT_C);
    ld sb = r + t, sa = p - t;
    int32_t z = (int32_t)(((int64_t)(int32_t)mid * (int32_t)rd(IDCT_SQRT2)) >> 32) * 2;
    int32_t A = low_word(sa + (ld)rdf(IDCT_ROUND)), B = low_word(sb + (ld)rdf(IDCT_ROUND));
    uint32_t bz = (uint32_t)B + z, za = (uint32_t)z + A, aall = (uint32_t)A + all;
    uint32_t s26 = (uint32_t)s[6] + (uint32_t)s[2], d26 = (uint32_t)s[2] - (uint32_t)s[6];
    uint32_t s04 = (uint32_t)s[4] + (uint32_t)s[0], d04 = (uint32_t)s[0] - (uint32_t)s[4];
    uint32_t w = (uint32_t)(int32_t)(((int64_t)(int32_t)d26 * (int32_t)rd(IDCT_SQRT2)) >> 32) * 2;
    uint32_t e0 = s26 + w, e1 = w + d04, e2 = d04 - w, f0 = e0 + s04, f1 = s04 - e0;
    out[2] = (int32_t)(e2 + bz) >> 17;
    out[5] = (int32_t)(e2 - bz) >> 17;
    out[3] = (int32_t)(f1 + B) >> 17;
    out[4] = (int32_t)(f1 - B) >> 17;
    out[0] = (int32_t)(f0 + aall) >> 17;
    out[1] = (int32_t)(za + e1) >> 17;
    out[6] = (int32_t)(e1 - za) >> 17;
    out[7] = (int32_t)(f0 - aall) >> 17;
}

// The bit stream's state of a decode: the stream and the position (the quantizer block's +0x200 and +0x204).
struct bits {
    uint32_t stream, pos;
};

// The run/level table of a 17-bit window: the entry is length << 16 | run << 8 | level; run 0x41 ends the block,
// a run above it is the escape.
static uint32_t ac_entry(uint32_t v, int *end) {
    *end = 0;
    if (v >= 0x8000) return rd(0x9c9698 + (v >> 13) * 4);
    if (v >= 0x800) return rd(0x9c96c8 + (v >> 9) * 4);
    if (v >= 0x400) return rd(0x9c97a8 + (v >> 7) * 4);
    if (v >= 0x200) return rd(0x9c97a8 + (v >> 5) * 4);
    if (v >= 0x100) return rd(0x9c97e8 + (v >> 4) * 4);
    if (v >= 0x80) return rd(0x9c9828 + (v >> 3) * 4);
    if (v >= 0x40) return rd(0x9c9868 + (v >> 2) * 4);
    if (v >= 0x20) return rd(0x9c98a8 + (v >> 1) * 4);
    *end = 1;
    return 0;
}

// 0x5d0d82: a block's AC codes after its DC (dc, already the predictor), dequantized into scan order, transformed
// and written as 8 rows of 8 samples, `stride` bytes apart. A block with no AC coefficient is its DC / 2^17
// throughout.
static void decode_ac(struct bits *bs, const int32_t *q, int32_t dc, uint8_t *dst, uint32_t stride) {
    int32_t blk[64], work[72];
    memset(blk, 0, sizeof blk);
    blk[0] = (int32_t)((uint32_t)dc * (uint32_t)q[0]);
    uint8_t left = 0x3f;
    for (;;) {
        uint32_t v = peek(bs->stream, bs->pos) >> 15;
        int end;
        uint32_t e = ac_entry(v, &end);
        if (end) break;
        uint32_t len = e >> 16, run = (e >> 8) & 0xff;
        bs->pos += len;
        if (run == 0x41) break;
        int32_t level;
        if (run > 0x41) {
            uint32_t w = peek(bs->stream, bs->pos) >> 18;
            bs->pos += 14;
            left -= (uint8_t)(w >> 8);
            left--;
            level = w & 0xff;
            if (level == 0) {
                level = peek(bs->stream, bs->pos) >> 24;
                bs->pos += 8;
            } else if (level == 0x80) {
                level = (int32_t)(peek(bs->stream, bs->pos) >> 24) - 0x100;
                bs->pos += 8;
            } else if (level > 0x80) {
                level -= 0x100;
            }
        } else {
            left -= (uint8_t)run;
            level = e & 0xff;
            bs->pos++;
            if (v >> ((16 - len) & 31) & 1) level = -level;
        }
        // The scan position: below 64 for any stream the encoder made. The original stores a position from 64 to
        // 191 in its own frame where nothing reads it (the transform's work matrix, written before it is read, and
        // unused space), so it is dropped here; a larger one (a count that wrapped reads the scan order's
        // neighbours) overwrites the original's return address.
        uint32_t z = rd(ZIGZAG + left * 4u);
        int32_t val = (int32_t)((uint32_t)level * pk((uint32_t)(uintptr_t)q + z * 4));
        if (z < 64) blk[z] = val;
    }
    if (left == 0x3f) {
        int32_t s = blk[0] >> 17;
        for (int r = 0; r < 8; r++)
            for (int i = 0; i < 8; i++) memcpy(dst + r * stride + 4 * i, &s, 4);
        return;
    }
    for (int i = 0; i < 8; i++) idct_row(blk + 8 * i, work + i);
    for (int i = 0; i < 8; i++) {
        int32_t o[8];
        idct_col(work + 9 * i, o);
        memcpy(dst + i * stride, o, sizeof o);
    }
}

// A DC difference: its size from the table, then that many bits (a leading 0 makes it negative).
static int32_t decode_dc(struct bits *bs, int chroma) {
    uint32_t w = peek(bs->stream, bs->pos);
    uint32_t e = chroma ? rdb(DC_CHROMA + (w >> 24)) : rdb(DC_LUMA + (w >> 25));
    uint32_t size = e >> 4;
    bs->pos += e & 15;
    if (!size) return 0;
    w = peek(bs->stream, bs->pos);
    bs->pos += size;
    uint32_t d = w >> (32 - size);
    if (!(d >> (size - 1) & 1)) d -= (1u << size) - 1;
    return (int32_t)d;
}

// 0x5d0aab: a macroblock's six blocks, four of luma into a 16x16 buffer and the two chroma blocks after it (at
// 0x400 and 0x500, 8 wide), each DC a difference from the last of its plane (q+0x100, +0x104, +0x108).
static void decode_mb(struct bits *bs, int32_t *q, uint8_t *buf) {
    static const uint16_t at[6] = {0, 0x20, 0x200, 0x220, 0x400, 0x500};
    for (int b = 0; b < 6; b++) {
        int plane = b < 4 ? 0 : b - 3;
        int32_t d = decode_dc(bs, plane != 0);
        q[0x40 + plane] += d;
        decode_ac(bs, q, q[0x40 + plane], buf + at[b], plane ? 0x20 : 0x40);
    }
}

// A precise writer's sum of a pixel (the luma's sum plus the chroma pair's) split into its three channels.
static uint32_t channels(uint32_t s) {
    return rd(CLAMP_G + ((s & 0xff800) >> 11) * 4) | rd(CLAMP_R + (s >> 23) * 4) | rd(CLAMP_B + (s & 0x1ff) * 4);
}

// 0x5d2037: a row of 16 pixels in the 16-bit format through the YUV sums (each pair of pixels shares a chroma
// sample).
static void write16(uint8_t *dst, const int32_t *y, const int32_t *c) {
    for (int k = 0; k < 8; k++) {
        uint32_t a = rd(SUM_Y + 0x400 + (uint32_t)y[2 * k] * 4), u = rd(SUM_U + 0x400 + (uint32_t)c[k] * 4),
                 v = rd(SUM_V + 0x400 + (uint32_t)c[k + 64] * 4);
        uint32_t uv = v + u, p0 = channels(u + (a + v)) & 0xffff;
        uint32_t p1 = channels(rd(SUM_Y + 0x400 + (uint32_t)y[2 * k + 1] * 4) + uv) & 0xffff0000;
        uint32_t out = p1 | p0;
        memcpy(dst + 4 * k, &out, 4);
    }
}

// 0x5d1b88: the same in the 32-bit format.
static void write32(uint8_t *dst, const int32_t *y, const int32_t *c) {
    for (int k = 0; k < 8; k++) {
        uint32_t a = rd(SUM_Y + 0x400 + (uint32_t)y[2 * k] * 4), u = rd(SUM_U + 0x400 + (uint32_t)c[k] * 4),
                 v = rd(SUM_V + 0x400 + (uint32_t)c[k + 64] * 4);
        uint32_t uv = v + u, p0 = channels(u + (a + v));
        uint32_t p1 = channels(rd(SUM_Y + 0x400 + (uint32_t)y[2 * k + 1] * 4) + uv);
        memcpy(dst + 8 * k, &p0, 4);
        memcpy(dst + 8 * k + 4, &p1, 4);
    }
}

// 0x5d2536: a row of 16 pixels as YUY2, each sample through the clamp.
static void write_yuy2(uint8_t *dst, const int32_t *y, const int32_t *c) {
    for (int k = 0; k < 8; k++) {
        uint32_t cr = rd(YUY2_T + (uint32_t)c[k + 64] * 8), cb = rd(YUY2_T + (uint32_t)c[k] * 8),
                 y0 = rd(YUY2_T + (uint32_t)y[2 * k] * 8), y1 = rd(YUY2_T + (uint32_t)y[2 * k + 1] * 8);
        uint32_t out = (cr << 8 | y1) << 16 | (cb << 8 | y0);
        memcpy(dst + 4 * k, &out, 4);
    }
}

// 0x5cf852: TGQ's fast 16-bit writer, which takes its samples scaled by 2^17 and looks up the packed tables.
static void write16_fast(uint8_t *dst, const int32_t *y, const int32_t *c) {
    for (int k = 0; k < 8; k++) {
        uint32_t u = rd(YUV_U + ((uint32_t)c[k] >> 17 & 0x7f) * 4), v = rd(YUV_V + ((uint32_t)c[k + 64] >> 17 & 0x7f) * 4);
        uint32_t p0 = rd(YUV_Y + ((uint32_t)y[2 * k] >> 17 & 0x7f) * 4) + u + v;
        uint32_t p1 = rd(YUV_Y + ((uint32_t)y[2 * k + 1] >> 17 & 0x7f) * 4) + u + v;
        uint16_t w0 = (uint16_t)p0, w1 = (uint16_t)p1;
        memcpy(dst + 4 * k, &w0, 2);
        memcpy(dst + 4 * k + 2, &w1, 2);
    }
}

typedef void (*row_writer)(uint8_t *dst, const int32_t *y, const int32_t *c);

// The macroblock decoders (0x5d1466 16-bit, 0x5d1842 16-bit fast, 0x5d1654 32-bit, 0x5d1278 YUY2): a macroblock
// from the quantizer block's bit stream, written as 16 rows `pitch` bytes apart.
static void tqi_mb(uint8_t *dst, int32_t pitch, int32_t *q, row_writer write) {
    uint32_t buf[0x200];
    struct bits bs = {(uint32_t)q[0x80], (uint32_t)q[0x81]};
    decode_mb(&bs, q, (uint8_t *)buf);
    q[0x81] = (int32_t)bs.pos;
    const int32_t *b = (const int32_t *)buf;
    for (int r = 0; r < 16; r++) write(dst + r * pitch, b + 16 * r, b + 0x100 + 8 * (r >> 1));
}

// The player's stream (the reader context) and the player, as the frame loops see them.
static uint32_t player_of(uint8_t *ctx) { return pk((uint32_t)(uintptr_t)ctx); }
static uint32_t width_of(uint8_t *ctx) { return pk(player_of(ctx) + 0x64); }
static uint32_t height_of(uint8_t *ctx) { return pk(player_of(ctx) + 0x60); }
enum { CTX_FIELD = 0x40, CTX_QTABLE = 0x3f8 };

// Starts a frame's bit stream: the DC predictors cleared and the stream at the frame's data.
static void frame_start(uint8_t *ctx, uint32_t data) {
    int32_t *q = (int32_t *)(ctx + CTX_QTABLE);
    q[0x42] = q[0x41] = q[0x40] = 0;
    q[0x80] = (int32_t)data;
    q[0x81] = 0;
}

// 0x5cd8d0: a TQI frame into a 16-bit surface, macroblock by macroblock (the field bit chooses the precise writer).
void __attribute__((fastcall)) eavideo_tqi16(uint8_t *ctx, uint32_t data, uint8_t *dst, int unused, int32_t pitch) {
    bind();
    frame_start(ctx, data);
    for (uint32_t y = 0; y < height_of(ctx); y += 16) {
        uint8_t *p = dst;
        for (uint32_t x = 0; x < width_of(ctx); x += 16, p += 0x20)
            tqi_mb(p, pitch, (int32_t *)(ctx + CTX_QTABLE), pk((uint32_t)(uintptr_t)(ctx + CTX_FIELD)) ? write16 : write16_fast);
        dst += (uint32_t)((uint32_t)pitch >> 1) << 5;
    }
}

// 0x5cd980: the same into a 32-bit surface; without the field bit the original's decoder (0x5d1a30) is called.
void __attribute__((fastcall)) eavideo_tqi32(uint8_t *ctx, uint32_t data, uint8_t *dst, int unused, int32_t pitch) {
    bind();
    frame_start(ctx, data);
    for (uint32_t y = 0; y < height_of(ctx); y += 16) {
        uint8_t *p = dst;
        for (uint32_t x = 0; x < width_of(ctx); x += 16, p += 0x40) {
            if (pk((uint32_t)(uintptr_t)(ctx + CTX_FIELD)))
                tqi_mb(p, pitch, (int32_t *)(ctx + CTX_QTABLE), write32);
            else
                ((void (*)(uint8_t *, int32_t, void *))game_at(0x5d1a30))(p, pitch, ctx + CTX_QTABLE);
        }
        dst += (uint32_t)((uint32_t)pitch >> 2) << 6;
    }
}

// 0x5cda30: the same into a YUY2 overlay.
void __attribute__((fastcall)) eavideo_tqi_yuy2(uint8_t *ctx, uint32_t data, uint8_t *dst, int unused, int32_t pitch) {
    bind();
    frame_start(ctx, data);
    for (uint32_t y = 0; y < height_of(ctx); y += 16) {
        uint8_t *p = dst;
        for (uint32_t x = 0; x < width_of(ctx); x += 16, p += 0x20)
            tqi_mb(p, pitch, (int32_t *)(ctx + CTX_QTABLE), write_yuy2);
        dst += (uint32_t)((uint32_t)pitch >> 1) << 5;
    }
}

// ---- SCDl ----

// One ADPCM sample: the nibble (in the byte's top four bits) shifted down, plus the two filter terms of the last
// two samples, rounded, clamped to 16 bits.
static int32_t xa_sample(uint32_t nibble, int shift, int32_t k1, int32_t s1, int32_t k2, int32_t s2) {
    int32_t v = (int32_t)((uint32_t)sar((int32_t)(nibble << 24), shift) + (uint32_t)k2 * (uint32_t)s2 +
                          (uint32_t)k1 * (uint32_t)s1 + 0x80) >> 8;
    return v < -0x8000 ? -0x8000 : v > 0x7fff ? 0x7fff : v;
}

// 0x5cdd10 (called from the sound chunk's handler, 0x5ca310): `count` stereo samples (rounded up to whole blocks
// of 28) of EA's ADPCM from the chunk's data at the block of sample *pos, as 16-bit pairs at *out. A 30-byte
// block starts with the filters of each channel (left in the first byte's top nibble, right in its bottom) and
// their shifts (the second byte), then 28 bytes of a left and a right nibble each. The last two samples of each
// channel carry over in *l1, *l2, *r1 and *r2 (the newest first); *pos and *out advance.
void eavideo_xa_decode(int count, int32_t *pos, int32_t *l1, int32_t *l2, int32_t *r1, int32_t *r2, const uint8_t *src,
                       int16_t **out) {
    bind();
    const uint8_t *p = src + (int32_t)((uint32_t)*pos * 30u) / 28;
    int16_t *o = *out;
    int32_t a1 = *l1, a2 = *l2, b1 = *r1, b2 = *r2;
    if (count > 0) {
        for (uint32_t blocks = ((uint32_t)count + 27) / 28; blocks; blocks--) {
            *pos += 28;
            p += 2;
            int32_t lk1 = (int32_t)rd(0x693794 + (p[-2] >> 4) * 4), lk2 = (int32_t)rd(0x6937a4 + (p[-2] >> 4) * 4);
            int32_t rk1 = (int32_t)rd(0x693794 + (p[-2] & 15) * 4), rk2 = (int32_t)rd(0x6937a4 + (p[-2] & 15) * 4);
            int lshift = (p[-1] >> 4) + 8, rshift = (p[-1] & 15) + 8;
            for (int16_t *end = o + 0x38; o < end; o += 4, p += 2) {
                int32_t l = xa_sample(p[0] & 0xf0, lshift, lk1, a1, lk2, a2);
                int32_t r = xa_sample((uint32_t)p[0] << 4 & 0xf0, rshift, rk1, b1, rk2, b2);
                o[0] = (int16_t)l;
                o[1] = (int16_t)r;
                int32_t l2n = xa_sample(p[1] & 0xf0, lshift, lk1, l, lk2, a1);
                int32_t r2n = xa_sample((uint32_t)p[1] << 4 & 0xf0, rshift, rk1, r, rk2, b1);
                a2 = l, a1 = l2n, b2 = r, b1 = r2n;
                o[2] = (int16_t)l2n;
                o[3] = (int16_t)r2n;
            }
        }
    }
    *l1 = a1;
    *l2 = a2;
    *r1 = b1;
    *r2 = b2;
    *out = o;
}

static const struct hook eavideo_hooks[] = {
    UI_HOOK(0x5cc430, eavideo_bit_count, 0x8b, 0xd1, 0x33, 0xc0, 0x56),                 // mov edx, ecx; xor eax, eax; push esi
    UI_HOOK(0x5cbc00, eavideo_pack, 0x83, 0xec, 0x14, 0x53, 0x55),                     // sub esp, 0x14; push ebx; push ebp
    UI_HOOK(0x5cc150, eavideo_tables16, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),           // push ebp; mov ebp, esp; sub esp, 8
    UI_HOOK(0x5cc2b0, eavideo_tables32, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),
    UI_HOOK(0x5cc450, eavideo_tables_rgb, 0x83, 0xec, 0x08, 0x53, 0x55),               // sub esp, 8; push ebx; push ebp
    UI_HOOK(0x5cd2d0, eavideo_tqi_qtable, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x0c),   // push ebp; mov ebp, esp; push ecx; mov eax, [ebp+12]
    UI_HOOK(0x5cd8d0, eavideo_tqi16, 0x51, 0x56, 0x8b, 0xf1, 0x33, 0xc9),              // push ecx; push esi; mov esi, ecx; xor ecx, ecx
    UI_HOOK(0x5cd980, eavideo_tqi32, 0x51, 0x56, 0x8b, 0xf1, 0x33, 0xc9),
    UI_HOOK(0x5cda30, eavideo_tqi_yuy2, 0x51, 0x53, 0x56, 0x8b, 0xf1),                 // push ecx; push ebx; push esi; mov esi, ecx
    UI_HOOK(0x5cdd10, eavideo_xa_decode, 0x83, 0xec, 0x2c, 0x55, 0x56),              // sub esp, 0x2c; push ebp; push esi
};

struct hook_module eavideo_module = {"eavideo", eavideo_hooks, UI_HOOK_COUNT(eavideo_hooks), NULL, NULL, -1};
