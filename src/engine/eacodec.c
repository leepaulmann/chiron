// The EA movie library's TGV and MAD video codecs: the frame pump's types 1 and 2 (TGV, an 8-bit paletted LZ codec
// with block motion) and 5 to 7 (MAD, EA's "Madcow" MPEG-like codec on 16x16 macroblocks with one motion vector).
// Reimplemented from terranx.exe 2.0's disassembly; most of these were hand-written assembly.
//
// No movie of the game uses either (every movie is TQI video, eavideo.c), but the player linked into terranx.exe
// plays them, so the pump (eacontainer.c) calls them as the original does. What is here:
//   TGV: the key frame's unpacking (0x5d3df0, with the LZ decompressor 0x5d427c), the palette's conversion to the
//     screen's pixels (0x5d3f50), the inter frame (0x5d3980, with its bit unpacker 0x5d439f and the block copier
//     0x5d4448), and the frame's drawing into the target (0x5d4020, with the pixel doubler 0x5d271d).
//   MAD: the frame (0x5d35b0: its code tables, built once, the quantizer, the macroblocks and the colour conversion),
//     the macroblock (0x5d2e70) with its two block copiers (luma 0x5d2d20, chroma 0x5d2e00), and the row conversion
//     from the packed YUV frame to 16-bit pixels (0x5d2761).
// What stays the original's: TGV's key frame header 0x5cd750 and the MAD kernels shared with TGQ (the coefficient
// reader 0x5ce85c, the IDCT 0x5cef8a and the macroblock's colour packer 0x5cea09; each saves every register), which
// lie in eavideo.c's range and are called by address. The two routines inside 0x5d2761's span (0x5d2834, 0x5d2901)
// are reached by nothing.
//
// Quirks kept: the LZ decompressor and the block copier end with popa, so they answer whatever eax held at the call
// (their entries below keep eax, ecx and edx, as the originals keep every register); the LZ copies overlap byte by
// byte and its literal run of the 111xxxxx form copies whole words; TGV's draw writes groups of eight pixels whatever
// the width; the bit unpacker takes its second and fourth values from the same word rotated, so bits past the word's
// top wrap around from its bottom; the block copier makes at least one block a row and one row; MAD converts one row
// fewer than the frame's height; MAD's code tables are built at the first frame and kept (0x9b336c). Nothing in
// terranx.exe sets up MAD's quantizer base (0x9c324c), its coefficient order (0x9c334c) or, before a TQI movie has
// played, the packer's clamp table (0x9c5f2c), so a MAD movie would decode to black; the codec reads them as they are.
//
// Like the other movie code (see eavideo.c) the module has no shadow checks: the decoders run on the player's
// thread. The hooks are UI_HOOKs, checked by eacodec.scene, whose host step `ea_codec` (codecstate.c) runs every
// function by the game's address on made-up frames and valid streams and hashes what it writes. Each function was also
// compared with the original bit for bit by a harness outside the repository that maps terranx.exe, over random
// streams.
#include <stdint.h>
#include <string.h>

#include "game.h"
#include "../ui/ui.h"

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t i32;

#define FAST __attribute__((fastcall))
#define USED __attribute__((used))

static inline u32 rd32(const void *p) {
    u32 v;
    memcpy(&v, p, 4);
    return v;
}
static inline u16 rd16(const void *p) {
    u16 v;
    memcpy(&v, p, 2);
    return v;
}
static inline void wr32(void *p, u32 v) { memcpy(p, &v, 4); }
static inline void wr16(void *p, u16 v) { memcpy(p, &v, 2); }
#define F32(base, off) (*(u32 *)((u8 *)(base) + (off)))
#define FPTR(base, off) (*(u8 **)((u8 *)(base) + (off)))
static inline u32 ror32(u32 v, unsigned n) {
    n &= 31;
    return n ? (v >> n) | (v << (32 - n)) : v;
}
// Byte copies as rep movsb makes them: forward, one at a time, so an overlap repeats what was just written.
static u8 *movsb(u8 *d, const u8 **s, u32 n) {
    const u8 *p = *s;
    while (n--) *d++ = *p++;
    *s = p;
    return d;
}

enum {
    // The context (the pump's, eacontainer.c): its parameter block at 0, and the codecs' fields.
    C_KEYSKIP = 0x61c,                                                       // TGV: the key frame's header words
    C_NBLK = 0x620, C_NRAW = 0x624, C_NPAL = 0x628, C_NBITS = 0x62c,         // TGV inter frame counts
    C_VCAP = 0x630, C_RCAP = 0x634,                                          // capacities of the vector and block arrays
    C_CUR = 0x638, C_PREV = 0x63c, C_INDEX = 0x640, C_ROWS = 0x644,          // TGV frames, block indexes, row offsets
    C_RAW = 0x648, C_VEC = 0x64c, C_VOFF = 0x650,                            // blocks, vectors, vector offsets
    C_MAD_PREV = 0x654, C_MAD_CUR = 0x658, C_MAD_KEEP = 0x65c,               // MAD's frames
    // The parameter block.
    P_FLAGS = 0x4, P_BITS = 0x2c, P_SHIFT = 0x38, P_DEPTH = 0x48, P_HEIGHT = 0x60, P_WIDTH = 0x64, P_PALDATA = 0xb0,
    P_PALPIX = 0x3b0,
    F_WIDE = 0x40,  // pixels are doubled into words (16-bit 8-bit) or dwords
    // MAD's globals.
    MAD_ALLOCATED = 0x9b3368, MAD_TABLES = 0x9b336c, MAD_INTER = 0x9b3364,
    MAD_PTR = 0x9c464c, MAD_BITS = 0x9c4650, MAD_COUNT = 0x9c4654,
    MAD_DC = 0x9c314c,       // the DC fill value the coefficient reader leaves
    MAD_MOTION = 0x9c444c,   // the motion code table, by the top 6 bits: length | value << 22
    MAD_QSCALE = 0x9c454c, MAD_QMAT = 0x9c4550, MAD_QBASE = 0x9c324c, MAD_QSRC = 0x69693c, MAD_QRATE = 0x696938,
    MAD_Y0 = 0x9b2f64, MAD_Y1 = 0x9b2f84, MAD_Y2 = 0x9b3164, MAD_Y3 = 0x9b3184, MAD_CB = 0x9b2d64, MAD_CR = 0x9b2e64,
    MAD_RUN_A = 0x695b5c, MAD_RUN_B = 0x69613c,  // the run/level code records, 16 bytes each (length at -4)
    // The YUV to 16-bit tables of the row conversion.
    T_Y = 0x9c6f2c, T_U = 0x9c772c, T_V = 0x9c7f2c, T_R = 0x9c872c, T_G = 0x9c8bf4, T_B = 0x9c900c,
    // The kernels (eavideo.c's range, the original's).
    K_COEF = 0x5ce85c, K_IDCT = 0x5cef8a, K_PACK = 0x5cea09, CRT_CALLOC = 0x646ed0,
};

#define G32(a) (*(u32 *)game_at(a))
#define GI32(a) (*(i32 *)game_at(a))

// ---- TGV ------------------------------------------------------------------------------------------------------------

// The palette (768 bytes of RGB at 0xb0 of the parameter block) as the screen's pixels at 0x3b0, from the format's
// bits and shifts; a wide format repeats each pixel in both halves of the word.
FAST void eacodec_tgv_palette(u8 *c) {
    u8 *p = FPTR(c, 0);
    u32 sb = (8 - F32(p, P_BITS + 8)) & 0xff, sg = (8 - F32(p, P_BITS + 4)) & 0xff, sr = (8 - F32(p, P_BITS)) & 0xff;
    for (int i = 0; i < 256; i++) {
        p = FPTR(c, 0);
        const u8 *rgb = p + P_PALDATA + 3 * i;
        u32 v = ((u32)rgb[1] >> (sg & 31)) << (F32(p, P_SHIFT + 4) & 31);
        v |= ((u32)rgb[0] >> (sr & 31)) << (F32(p, P_SHIFT) & 31);
        v |= ((u32)rgb[2] >> (sb & 31)) << (F32(p, P_SHIFT + 8) & 31);
        if (p[P_FLAGS] & F_WIDE) v |= v << 16;
        F32(p, P_PALPIX + 4 * i) = v;
    }
}

// Each source byte twice: four bytes become two words of doubled bytes, until the count (stepped down by four) is 0.
USED void eacodec_tgv_double(const u8 *src, u8 *dst, u32 count) {
    do {
        u32 a = rd32(src);
        src += 4;
        u32 lo = a & 0xff, hi = (a >> 8) & 0xff;
        wr32(dst, hi << 24 | hi << 16 | lo << 8 | lo);
        lo = (a >> 16) & 0xff, hi = a >> 24;
        wr32(dst + 4, hi << 24 | hi << 16 | lo << 8 | lo);
        dst += 8;
        count -= 4;
    } while (count != 0);
}

// The frame into the target: an 8-bit screen gets it as it is (doubled with the wide flag), a 16- or 32-bit one through
// the palette's pixels, eight at a time. The second target is not used.
FAST void eacodec_tgv_draw(u8 *c, u8 *target, u8 *target2, i32 pitch) {
    const u8 *buf = FPTR(c, C_CUR);
    u8 *p = FPTR(c, 0);
    if (F32(p, P_DEPTH) == 8) {
        if (p[P_FLAGS] & F_WIDE) {
            eacodec_tgv_double(buf, target, F32(p, P_WIDTH) * F32(p, P_HEIGHT));
            return;
        }
        u8 *d = target;
        for (u32 y = 0; y < F32(p, P_HEIGHT); y++) {
            pitch = (pitch >> 2) << 2;
            u32 w = F32(p, P_WIDTH);
            memcpy(d, buf, w);
            p = FPTR(c, 0);
            d += pitch;
            buf += F32(p, P_WIDTH);
        }
        return;
    }
    const u8 *pix = p + P_PALPIX;
    u8 *d = target;
    if (p[P_FLAGS] & F_WIDE) {
        for (u32 y = 0; y < F32(p, P_HEIGHT); y++) {
            for (u32 x = 0; x < F32(p, P_WIDTH); x += 8) {
                for (int k = 0; k < 8; k++) wr32(d + 4 * k, rd32(pix + 4 * buf[k]));
                buf += 8;
                d += 32;
                p = FPTR(c, 0);
            }
            p = FPTR(c, 0);
            d += (u32)(pitch - (i32)(F32(p, P_WIDTH) << 2)) & ~3u;
        }
    } else {
        for (u32 y = 0; y < F32(p, P_HEIGHT); y++) {
            for (u32 x = 0; x < F32(p, P_WIDTH); x += 8) {
                for (int k = 0; k < 8; k++) wr16(d + 2 * k, rd16(pix + 4 * buf[k]));
                buf += 8;
                d += 16;
                p = FPTR(c, 0);
            }
            p = FPTR(c, 0);
            d += (u32)(pitch - (i32)(F32(p, P_WIDTH) << 1)) & ~1u;
        }
    }
}

// EA's LZ (the "RefPack" of their tools): a header (a flags word, three more bytes if its bit 0 is set, the size in
// three big-endian bytes), then commands: 0xxxxxxx (two bytes: up to 3 literals, then a copy of 3..10 bytes from up to
// 1024 back), 10xxxxxx (three bytes: up to 3 literals, a copy of 4..67 from up to 16384 back), 110xxxxx (four bytes:
// up to 3 literals, a copy of 5..1028 from up to 131072 back), 111xxxxx below 0xfc (4..128 literals, whole words),
// and 0xfc..0xff (up to 3 literals, the end). With `go` 0 only the header is read.
USED void eacodec_tgv_lz(const u8 *src, u8 *dst, u32 go) {
    if (!src) return;
    u8 flags = src[0];
    src += 2;
    if (flags & 1) src += 3;
    src += 3;  // the size, which the original keeps in a local and drops
    if (go == 0) return;
    for (;;) {
        u32 x = rd32(src);
        u8 b0 = (u8)x, b1 = (u8)(x >> 8), b2 = (u8)(x >> 16), b3 = (u8)(x >> 24);
        const u8 *s;
        if (!(b0 & 0x80)) {
            s = src + 2;
            dst = movsb(dst, &s, b0 & 3);
            src = s;
            u32 back = ((u32)(b0 >> 5) << 8) | b1;
            const u8 *from = dst - back - 1;
            dst = movsb(dst, &from, ((b0 & 0x1c) >> 2) + 3);
        } else if (!(b0 & 0x40)) {
            s = src + 3;
            dst = movsb(dst, &s, (b1 >> 6) & 3);
            src = s;
            u32 back = b2 | (u32)(b1 & 0x3f) << 8;
            const u8 *from = dst - back - 1;
            dst = movsb(dst, &from, (b0 & 0x3f) + 4);
        } else if (!(b0 & 0x20)) {
            s = src + 4;
            dst = movsb(dst, &s, b0 & 3);
            src = s;
            u32 back = (u32)(b0 & 0x10) << 12 | (u32)b1 << 8 | b2;
            const u8 *from = dst - back - 1;
            dst = movsb(dst, &from, ((u32)((b0 >> 2) & 3) << 8 | b3) + 5);
        } else if (b0 < 0xfc) {
            s = src + 1;
            dst = movsb(dst, &s, ((b0 & 0x1f) + 1) * 4);
            src = s;
        } else {
            s = src + 1;
            movsb(dst, &s, b0 & 3);
            return;
        }
    }
}

// A key frame: new buffers for the frames, the row offsets (2 * height of them, from -width*height a row at a time)
// and the block indexes, then the picture unpacked past the key frame's header into the current frame.
FAST int eacodec_tgv_unpack(u8 *c, const u8 *data) {
    u32 skip = F32(c, C_KEYSKIP);
    u8 *p = FPTR(c, 0);
    i32 size = (i32)((F32(p, P_WIDTH) * F32(p, P_HEIGHT) + 15) & ~15u);
    static const int bufs[4] = {C_CUR, C_PREV, C_ROWS, C_INDEX};
    for (int i = 0; i < 4; i++)
        if (FPTR(c, bufs[i])) {
            game_free(FPTR(c, bufs[i]));
            FPTR(c, bufs[i]) = NULL;
        }
    FPTR(c, C_CUR) = game_malloc((size_t)size);
    FPTR(c, C_PREV) = game_malloc((size_t)size);
    p = FPTR(c, 0);
    FPTR(c, C_ROWS) = game_malloc(F32(p, P_HEIGHT) << 3);
    FPTR(c, C_INDEX) = game_malloc((size_t)((size / 16) << 2));
    if (!FPTR(c, C_CUR) || !FPTR(c, C_PREV) || !FPTR(c, C_ROWS) || !FPTR(c, C_INDEX)) return 0;
    p = FPTR(c, 0);
    u32 h = F32(p, P_HEIGHT);
    u32 off = (u32) - (i32)(F32(p, P_WIDTH) * h);
    for (u32 i = 0; i < 2 * h; i++) {
        ((u32 *)FPTR(c, C_ROWS))[i] = off;
        p = FPTR(c, 0);
        off += F32(p, P_WIDTH);
        h = F32(p, P_HEIGHT);
    }
    eacodec_tgv_lz(data + 3 * (skip + 4), FPTR(c, C_CUR), 1);
    return 1;
}

// `count` values of `bits` bits each, from a little-endian bit stream, four at a time and then one at a time.
USED void eacodec_tgv_bits(u32 *dst, const u8 *src, i32 count, u32 bits) {
    u32 pos = 0, mask = (1u << (bits & 31)) - 1;
    i32 n = count - 4;
    while (n >= 0) {
        u32 a = ror32(rd32(src + (pos >> 3)), pos & 7);
        dst[0] = a & mask;
        a = ror32(a, bits);
        dst[1] = a & mask;
        u32 q = pos + bits * 2;
        a = ror32(rd32(src + (q >> 3)), q & 7);
        dst[2] = a & mask;
        a = ror32(a, bits);
        dst[3] = a & mask;
        dst += 4;
        n -= 4;
        pos += bits * 4;
    }
    n += 3;
    while (n >= 0) {
        *dst++ = ror32(rd32(src + (pos >> 3)), pos & 7) & mask;
        pos += bits;
        n -= 1;
    }
}

// The inter frame's 4x4 blocks: an index below `nvec` copies the block from the previous frame at that vector's
// offset, any other takes the next of the raw blocks (16 bytes each, numbered from `nvec`).
USED void eacodec_tgv_blocks(const i32 *index, u8 *prev, u8 *cur, i32 nvec, const i32 *voff, const u8 *raw, i32 w,
                             i32 bw, i32 bh) {
    const u8 *raw0 = raw - nvec * 16;
    i32 delta = (i32)(prev - cur);
    u8 *d = cur;
    do {
        i32 n = bw;
        do {
            i32 k = *index++;
            const u8 *s;
            if (k >= nvec) {
                s = raw0 + k * 16;
                wr32(d, rd32(s));
                wr32(d + w, rd32(s + 4));
                wr32(d + 2 * w, rd32(s + 8));
                wr32(d + 3 * w, rd32(s + 12));
            } else {
                s = d + voff[k] + delta;
                wr32(d, rd32(s));
                wr32(d + w, rd32(s + w));
                wr32(d + 2 * w, rd32(s + 2 * w));
                wr32(d + 3 * w, rd32(s + 3 * w));
            }
            d += 4;
        } while (--n > 0);
        d += 3 * w;
    } while (--bh > 0);
}

// An inter frame: the frames swap, then come the counts (vectors, raw blocks, two-colour blocks, index bits), the
// vectors (10-bit signed pairs, read from the end), the raw blocks, the two-colour blocks expanded to raw ones, the
// block indexes, and the blocks put together.
FAST int eacodec_tgv_inter(u8 *c, const u8 *data) {
    int ok = 1;
    u8 *t = FPTR(c, C_PREV);
    FPTR(c, C_PREV) = FPTR(c, C_CUR);
    FPTR(c, C_CUR) = t;
    i32 nvec = rd16(data), nraw = rd16(data + 2), npal = rd16(data + 4), nbits = rd16(data + 6);
    F32(c, C_NBLK) = (u32)nvec;
    F32(c, C_NRAW) = (u32)nraw;
    F32(c, C_NPAL) = (u32)npal;
    F32(c, C_NBITS) = (u32)nbits;
    if (nvec) {
        if (nvec > (i32)F32(c, C_VCAP)) {
            if (FPTR(c, C_VEC)) {
                game_free(FPTR(c, C_VEC));
                FPTR(c, C_VEC) = NULL;
                F32(c, C_VCAP) = 0;
            }
            if (FPTR(c, C_VOFF)) {
                game_free(FPTR(c, C_VOFF));
                FPTR(c, C_VOFF) = NULL;
            }
        }
        if (!FPTR(c, C_VEC)) {
            FPTR(c, C_VEC) = game_malloc((size_t)nvec * 8);
            F32(c, C_VCAP) = (u32)nvec;
        }
        if (!FPTR(c, C_VOFF)) {
            FPTR(c, C_VOFF) = game_malloc((size_t)nvec * 4);
            F32(c, C_VCAP) = (u32)nvec;
        }
        if (!FPTR(c, C_VEC)) ok = 0;
        if (!FPTR(c, C_VOFF)) ok = 0;
    }
    i32 nblocks = npal + nraw;
    if (nblocks) {
        if (nblocks > (i32)F32(c, C_RCAP) && FPTR(c, C_RAW)) {
            game_free(FPTR(c, C_RAW));
            FPTR(c, C_RAW) = NULL;
        }
        if (!FPTR(c, C_RAW)) {
            FPTR(c, C_RAW) = game_malloc((size_t)nblocks << 4);
            F32(c, C_RCAP) = (u32)nblocks;
        }
        if (!FPTR(c, C_RAW)) return 0;
    }
    if (!ok) return 0;
    i32 vbytes = ((nvec * 20 + 0x1f) >> 3) & ~3;
    const u8 *s = data + 12;
    {
        u32 n = (u32)(2 * nvec), pos = n * 10 - 10;
        i32 *out = (i32 *)FPTR(c, C_VEC) + n;
        for (; n; n--) {
            u32 v = (rd32(s + (pos >> 3)) >> (pos & 7)) & 0x3ff;
            pos -= 10;
            if (v & 0x200) v |= 0xfffffc00;
            *--out = (i32)v;
        }
    }
    u8 *p = FPTR(c, 0);
    const i32 *rows = (const i32 *)FPTR(c, C_ROWS) + F32(p, P_HEIGHT);
    for (i32 i = 0; i < nvec; i++) {
        const i32 *v = (const i32 *)FPTR(c, C_VEC) + 2 * i;
        ((i32 *)FPTR(c, C_VOFF))[i] = rows[v[1]] + v[0];
    }
    s += vbytes;
    u32 rawlen = (u32)nraw << 4;
    if (rawlen) memcpy(FPTR(c, C_RAW), s, rawlen);
    s += rawlen;
    u32 palbytes = (u32)npal * 8;
    if (palbytes && npal > 0) {
        u8 *o = FPTR(c, C_RAW) + rawlen;
        const u8 *q = s;
        for (i32 k = 0; k < npal; k++) {
            u32 a = rd32(q + 4);
            for (int j = 15; j >= 1; j--) {
                o[j] = q[a & 3];
                a >>= 2;
            }
            o[0] = q[a & 3];
            q += 8;
            o += 16;
        }
    }
    p = FPTR(c, 0);
    u32 nblk = (F32(p, P_WIDTH) * F32(p, P_HEIGHT)) >> 4;
    if (((u32)nbits * nblk + 0x1f) & ~0x1fu)
        eacodec_tgv_bits((u32 *)FPTR(c, C_INDEX), s + palbytes, (i32)nblk, (u32)nbits);
    p = FPTR(c, 0);
    eacodec_tgv_blocks((const i32 *)FPTR(c, C_INDEX), FPTR(c, C_PREV), FPTR(c, C_CUR), (i32)F32(c, C_NBLK),
                       (const i32 *)FPTR(c, C_VOFF), FPTR(c, C_RAW), (i32)F32(p, P_WIDTH), (i32)(F32(p, P_WIDTH) >> 2),
                       (i32)(F32(p, P_HEIGHT) >> 2));
    return ok;
}

// ---- MAD ------------------------------------------------------------------------------------------------------------

// The bit reader: a 32-bit window at MAD_BITS with MAD_COUNT bits in it, refilled 16 bits at a time from MAD_PTR when
// fewer than 16 are left.
static void mad_refill(void) {
    if (G32(MAD_COUNT) < 16) {
        u8 *ptr = (u8 *)(uintptr_t)G32(MAD_PTR);
        u32 n = G32(MAD_COUNT);
        G32(MAD_BITS) |= (u32)rd16(ptr) << ((16 - n) & 31);
        G32(MAD_COUNT) = n + 16;
        G32(MAD_PTR) = (u32)(uintptr_t)(ptr + 2);
    }
}
static void mad_skip(u32 n) {
    G32(MAD_BITS) <<= n & 31;
    G32(MAD_COUNT) -= n;
    mad_refill();
}
// A motion code: its table entry by the window's top 6 bits (length in the low byte, value above bit 22).
static i32 mad_motion(void) {
    i32 e = GI32(MAD_MOTION + 4 * (G32(MAD_BITS) >> 26));
    mad_skip((u32)e & 0xff);
    return e >> 22;
}

// A luma block of the reference, 8x8 bytes of the packed frame (two pixels a word, at bytes 2 and 3; with `half` set
// one pixel on), plus the delta, into the macroblock's buffer (a pixel every 4 bytes, rows of 0x40).
USED FAST void eacodec_mad_luma(const u8 *src, i32 half, i32 stride, u8 *dst, i32 delta) {
    static const int whole[8] = {3, 2, 7, 6, 11, 10, 15, 14}, halfpel[8] = {2, 7, 6, 11, 10, 15, 14, 19};
    const int *at = half ? halfpel : whole;
    u8 add = (u8)delta;
    for (int y = 0; y < 8; y++) {
        for (int k = 0; k < 8; k++) dst[2 + 4 * k] = (u8)(src[at[k]] + add);
        src += stride * 4;
        dst += 0x40;
    }
}

// A chroma block: every fourth byte from `which` (0 or 1), two frame rows a block row, into rows of 0x20.
USED FAST void eacodec_mad_chroma(const u8 *src, i32 which, i32 stride, u8 *dst, i32 delta) {
    const u8 *s = src + which;
    u8 add = (u8)delta;
    for (int y = 0; y < 8; y++) {
        for (int k = 0; k < 8; k++) dst[2 + 4 * k] = (u8)(s[4 * k] + add);
        s += stride * 8;
        dst += 0x20;
    }
}

// An intra block: the coefficients read; a lone DC fills the block, else the IDCT writes it.
static void mad_intra(u32 buf, int row, int pitch) {
    int r = ((int (*)(void))game_at(K_COEF))();
    if (r == 1) {
        u32 dc = G32(MAD_DC);
        u32 *p = game_at(buf);
        for (int y = 0; y < 8; y++, p += row / 4)
            for (int k = 0; k < 8; k++) p[k] = dc;
    } else {
        ((void (*)(u32, int))game_at(K_IDCT))(game_va(buf), pitch);
    }
}

// A macroblock: on an inter frame a mode (00 all intra; 1 all copied with a vector; 01 then six flag bits and a
// vector), then the six blocks (four luma, two chroma), each copied from the previous frame with a delta or intra
// coded, and the macroblock packed into the frame.
USED FAST void eacodec_mad_mb(u8 *ref, u8 *out, i32 width) {
    i32 stride = width >> 1;
    u32 flags = 0;
    i32 half = stride;
    if (G32(MAD_INTER)) {
        u32 b = G32(MAD_BITS);
        if (!(b & 0xc0000000)) {
            mad_skip(2);
        } else {
            if (b & 0x80000000) {
                flags = 0x3ff;
                mad_skip(1);
            } else {
                flags = b >> 24;
                mad_skip(8);
            }
            i32 mx = mad_motion();
            i32 my = mad_motion();
            ref += (my * stride + (mx >> 1)) * 4;
            half = mx & 1;
        }
    }
    if (flags & 1) eacodec_mad_luma(ref, half, stride, game_at(MAD_Y0), mad_motion() - 64);
    else mad_intra(MAD_Y0, 0x40, 0x10);
    if (flags & 2) eacodec_mad_luma(ref + 0x10, half, stride, game_at(MAD_Y1), mad_motion() - 64);
    else mad_intra(MAD_Y1, 0x40, 0x10);
    if (flags & 4) eacodec_mad_luma(ref + (stride << 5), half, stride, game_at(MAD_Y2), mad_motion() - 64);
    else mad_intra(MAD_Y2, 0x40, 0x10);
    if (flags & 8) eacodec_mad_luma(ref + (stride << 5) + 0x10, half, stride, game_at(MAD_Y3), mad_motion() - 64);
    else mad_intra(MAD_Y3, 0x40, 0x10);
    if (flags & 0x10) eacodec_mad_chroma(ref, 1, stride, game_at(MAD_CB), mad_motion() - 64);
    else mad_intra(MAD_CB, 0x20, 8);
    if (flags & 0x20) eacodec_mad_chroma(ref, 0, stride, game_at(MAD_CR), mad_motion() - 64);
    else mad_intra(MAD_CR, 0x20, 8);
    ((void (*)(u32, u32, u8 *, i32))game_at(K_PACK))(game_va(MAD_Y0), game_va(MAD_CB), out, stride * 4);
}

// A row of the packed frame (a word per two pixels: chroma in bytes 0 and 1, luma in 2 and 3) into 16-bit pixels.
USED void eacodec_mad_row(const u8 *src, u32 *dst, u32 count) {
    const u32 *ty = game_at(T_Y), *tu = game_at(T_U), *tv = game_at(T_V);
    const u32 *tr = game_at(T_R), *tg = game_at(T_G), *tb = game_at(T_B);
    do {
        u32 a = rd32(src);
        src += 4;
        u32 v = tv[a & 0xff], y = ty[a >> 24], u = tu[(a & 0xff00) >> 8];
        y += v;
        v += u;
        u += y;
        u32 p0 = tr[u >> 23] + tg[(u & 0xff800) >> 11] + tb[u & 0x1ff];
        u32 q = ty[src[-2]] + v;
        u32 p1 = tr[q >> 23] + tb[q & 0x1ff] + tg[(q & 0xff800) >> 11];
        *dst++ = (p1 & 0xffff0000) | (p0 & 0xffff);
    } while (--count != 0);
}

// The fixed-point product of the quantizer: the 64-bit product's middle 32 bits, rounded by the bit below.
static u32 fixmul(i32 a, i32 b) {
    int64_t m = (int64_t)a * b;
    u32 lo = (u32)m, hi = (u32)(m >> 32);
    return (hi << 16) + (lo >> 16) + ((lo >> 15) & 1);
}

// One record set of the run/level code: each record (length at -4, code at 0, value at 8) fills the entries its
// prefix covers in one of two tables.
static void mad_codes(u32 from, u32 to, int second) {
    for (u32 r = from; r < to; r += 16) {
        u32 len = G32(r - 4), code = G32(r), val = G32(r + 8);
        u32 packed = ((code & 0xfc00) | code << 16) << 6;
        u32 at, n;
        int short_code = second ? !(val & 0x8000) : (val & 0xfc00) != 0;
        if (!second) {
            if (short_code) {
                at = 0x9c344c + 4 * (u32)((i32)val >> 7);
                n = 1u << ((9 - len) & 31);
                packed |= len;
            } else {
                at = 0x9c404c + 4 * (u32)((i32)val >> 2);
                n = 1u << ((14 - len) & 31);
                packed |= len - 6;
            }
        } else {
            len += 8;
            if (short_code) {
                at = 0x9c3c4c + 4 * (u32)((i32)val >> 7);
                n = 1u << ((0x11 - len) & 31);
                packed |= len - 9;
            } else {
                at = 0x9c404c + 4 * (u32)((i32)val >> 10);
                n = 1u << ((14 - len) & 31);
                packed |= len - 6;
            }
        }
        if ((i32)n > 0)
            for (u32 *t = game_at(at); n--; t++) *t = packed;
    }
}

// A frame: the three frame buffers made at the first frame, the code tables built once, the bit reader started on the
// frame's data, the quantizer scaled, the macroblocks decoded, the rows converted into the target, and (but for type
// 7) the frames swapped.
FAST int eacodec_mad_frame(u8 *c, const u8 *data, u8 *target, i32 pitch, i32 type) {
    u8 *p = FPTR(c, 0);
    if (!G32(MAD_ALLOCATED)) {
        G32(MAD_ALLOCATED) = 1;
        void *(*calloc_)(size_t, size_t) = game_at(CRT_CALLOC);
        p = FPTR(c, 0);
        FPTR(c, C_MAD_PREV) = calloc_(1, F32(p, P_WIDTH) * F32(p, P_HEIGHT) * 4);
        p = FPTR(c, 0);
        FPTR(c, C_MAD_CUR) = calloc_(1, F32(p, P_WIDTH) * F32(p, P_HEIGHT) * 4);
        p = FPTR(c, 0);
        FPTR(c, C_MAD_KEEP) = calloc_(1, F32(p, P_WIDTH) * F32(p, P_HEIGHT) * 4);
    }
    i32 quant = (int8_t)data[0xd];
    u32 inter = type != 5;
    if (!G32(MAD_TABLES)) {
        G32(0x9c344c) = 0xf;
        for (int i = 0; i < 7; i++) G32(0x9c3450 + 4 * i) = 0x1f;
        for (int i = 0; i < 8; i++) G32(0x9c346c + 4 * i) = 0x2f;
        for (int i = 0; i < 0x80; i++) G32(0x9c384c + 4 * i) = 0x3f;
        mad_codes(MAD_RUN_A, MAD_RUN_B, 0);
        mad_codes(MAD_RUN_B, MAD_QSRC, 1);
        for (int i = 0; i < 0x20; i++) G32(MAD_MOTION + 4 * i) = 1;
        u32 *t = game_at(MAD_MOTION + 0x80);
        for (u32 v = 0x400000; v < 0x4400000; v += 0x400000) *t++ = v | 6;
        G32(MAD_TABLES) = 1;
        G32(0x9c450c) = 0xfc000006;
    }
    G32(MAD_COUNT) = 0x20;
    G32(MAD_BITS) = (u32)rd16(data + 0x10) << 16 | rd16(data + 0x12);
    G32(MAD_PTR) = (u32)(uintptr_t)(data + 0x14);
    G32(MAD_INTER) = inter;
    i32 rate = GI32(MAD_QRATE) << 15;
    G32(MAD_QSCALE) = fixmul(GI32(MAD_QBASE), rate);
    for (int i = 0; i < 0xfc; i += 4)
        G32(MAD_QMAT + i) = fixmul(GI32(0x9c3250 + i), (i32)((u32)(GI32(MAD_QSRC + i) * quant) << 12));
    u8 *frame = type == 7 ? FPTR(c, C_MAD_KEEP) : FPTR(c, C_MAD_CUR);
    for (u32 y = 0; y < F32(FPTR(c, 0), P_HEIGHT); y += 16)
        for (u32 x = 0; x < F32(FPTR(c, 0), P_WIDTH); x += 16) {
            u32 w = F32(FPTR(c, 0), P_WIDTH);
            u32 off = ((w * y + x) >> 1) << 2;
            eacodec_mad_mb(FPTR(c, C_MAD_PREV) + off, frame + off, (i32)w);
        }
    p = FPTR(c, 0);
    if (F32(p, P_HEIGHT) - 1 != 0) {
        u8 *row = frame, *t = target;
        for (u32 y = 0; y < F32(FPTR(c, 0), P_HEIGHT) - 1; y++) {
            eacodec_mad_row(row, (u32 *)t, F32(FPTR(c, 0), P_WIDTH) >> 1);
            t += pitch;
            row += (F32(FPTR(c, 0), P_WIDTH) >> 1) * 4;
        }
    }
    if (type != 7) {
        u8 *a = FPTR(c, C_MAD_PREV);
        FPTR(c, C_MAD_PREV) = FPTR(c, C_MAD_CUR);
        FPTR(c, C_MAD_CUR) = a;
    }
    return 0;
}

// ---- Entries --------------------------------------------------------------------------------------------------------

// The originals of the helpers keep every register (the LZ decompressor and the block copier even eax, through popa),
// so their entries keep ecx and edx (and eax) around the C function: `nargs` cdecl words copied.
#define KEEP_ENTRY(name, impl, nargs, pusheax, popeax, off)                                                           \
    __asm__(".text\n.globl " #name "\n" #name ":\n" pusheax "    pushl %ecx\n    pushl %edx\n"                                          \
            ".rept " #nargs "\n    pushl " #off "(%esp)\n.endr\n    call " #impl "\n    addl $(4*" #nargs "), %esp\n" \
            "    popl %edx\n    popl %ecx\n" popeax "    ret\n");
KEEP_ENTRY(eacodec_double_entry, eacodec_tgv_double, 3, "", "", 20)
KEEP_ENTRY(eacodec_bits_entry, eacodec_tgv_bits, 4, "", "", 24)
KEEP_ENTRY(eacodec_row_entry, eacodec_mad_row, 3, "", "", 20)
KEEP_ENTRY(eacodec_lz_entry, eacodec_tgv_lz, 3, "    pushl %eax\n", "    popl %eax\n", 24)
KEEP_ENTRY(eacodec_blocks_entry, eacodec_tgv_blocks, 9, "    pushl %eax\n", "    popl %eax\n", 48)
extern char eacodec_double_entry[], eacodec_bits_entry[], eacodec_row_entry[], eacodec_lz_entry[], eacodec_blocks_entry[];

static const struct hook eacodec_hooks[] = {
    UI_HOOK(0x5d3f50, eacodec_tgv_palette, 0x83, 0xec, 0x0c, 0x53, 0x55),                 // sub esp, 12; push ebx; push ebp
    UI_HOOK(0x5d4020, eacodec_tgv_draw, 0x51, 0x53, 0x55, 0x8b, 0xe9),                    // push ecx, ebx, ebp; mov ebp, ecx
    UI_HOOK(0x5d271d, eacodec_double_entry, 0x53, 0x51, 0x52, 0x56, 0x57),                // push ebx, ecx, edx, esi, edi
    UI_HOOK(0x5d3df0, eacodec_tgv_unpack, 0x83, 0xec, 0x08, 0x53, 0x56),                  // sub esp, 8; push ebx; push esi
    UI_HOOK(0x5d427c, eacodec_lz_entry, 0x55, 0x8b, 0xec, 0x83, 0xc4, 0xfc),              // push ebp; mov ebp, esp; add esp, -4
    UI_HOOK(0x5d3980, eacodec_tgv_inter, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x1c),             // push ebp; mov ebp, esp; sub esp, 0x1c
    UI_HOOK(0x5d439f, eacodec_bits_entry, 0x56, 0x57, 0x55, 0x53, 0x51),                  // push esi, edi, ebp, ebx, ecx
    UI_HOOK(0x5d4448, eacodec_blocks_entry, 0x55, 0x8b, 0xec, 0x83, 0xc4, 0xf4),          // push ebp; mov ebp, esp; add esp, -12
    UI_HOOK(0x5d35b0, eacodec_mad_frame, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),             // push ebp; mov ebp, esp; sub esp, 0x14
    UI_HOOK(0x5d2e70, eacodec_mad_mb, 0x83, 0xec, 0x0c, 0xa1, 0x64, 0x33, 0x9b, 0x00),    // sub esp, 12; mov eax, [0x9b3364]
    UI_HOOK(0x5d2761, eacodec_row_entry, 0x53, 0x51, 0x52, 0x56, 0x57),                   // push ebx, ecx, edx, esi, edi
    UI_HOOK(0x5d2d20, eacodec_mad_luma, 0x8b, 0x44, 0x24, 0x04, 0x55),                    // mov eax, [esp+4]; push ebp
    UI_HOOK(0x5d2e00, eacodec_mad_chroma, 0x8d, 0x04, 0x11, 0x8b, 0x4c, 0x24, 0x04),      // lea eax, [ecx+edx]; mov ecx, [esp+4]
};

struct hook_module eacodec_module = {"eacodec", eacodec_hooks, UI_HOOK_COUNT(eacodec_hooks), NULL, NULL, -1};
