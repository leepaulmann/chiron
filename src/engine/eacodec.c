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
//   TGV's key frame header (0x5cd750), and MAD's kernels, in eavideo.c's range and shared with TGQ: the coefficient
//     reader 0x5ce85c, the IDCT 0x5cef8a with its row and column passes (0x5ced1d, 0x5cee80) and the macroblock's
//     colour packer 0x5cea09 with its row helper 0x5ceb12, hand-written assembly that keeps every register.
//   The sound decoders the pump calls for formats no movie of the game has: mono XA ADPCM (0x5cdb90) and stereo IMA
//     ADPCM (0x5ce6e3); and mono IMA ADPCM (0x5ce640), which nothing calls.
//   TGQ (the pump's type 3): the flat macroblock fills (0x5cd3b0, 0x5cd560), the coefficient reader (0x5cf150) and
//     the row writers (0x5cf5c7, 0x5cf852). TGQ's block decoders (0x5cfaed, 0x5d02cc) stay the original's: they call
//     TQI's row pass with its destination register unset, so a coded TGQ macroblock always faults there, and no
//     scene can run them. Past that fault the writers are reached only by TQI's 16-bit and 32-bit macroblock
//     decoders for frames without the field bit (0x5d1842, which eavideo.c rebuilt with its own writer, and
//     0x5d1a30, the original's), which no game movie has. Unhooked and unwritten: the mono IMA decoder 0x5ce640 and
//     the TGQ block loop 0x5cf2f0, which nothing calls.
//   Each of these was compared with the original bit for bit (memory and every register the original leaves) by a
//   harness outside the repository that maps terranx.exe.
// The two routines inside 0x5d2761's span (0x5d2834, 0x5d2901) are reached by nothing.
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

// ---- MAD's kernels (shared with TGQ) ---------------------------------------------------------------------------------
// The coefficient reader, the inverse DCT with its row and column passes, and the macroblock's packer with its row
// helper, in eavideo.c's range. The originals are hand-written assembly that keep every register (the passes and the
// row helper take theirs in registers); their entries below (REGS_ENTRY) hand the C functions the registers as pushal
// left them and put them back, so a caller sees every register kept but eax, which carries the answer.

struct regs {
    u32 edi, esi, ebp, esp, ebx, edx, ecx, eax;  // as pushal leaves them, lowest address first
};
#define ARG(r, n) (((u32 *)(uintptr_t)(r)->esp)[1 + (n)])

enum {
    IDCT_PITCH = 0x9c3000,  // the column pass's row step in bytes
    IDCT_DEST = 0x9c3004,   // where the pass being run writes
    IDCT_T0 = 0x9c3008, IDCT_T1 = 0x9c300c, IDCT_T2 = 0x9c3010, IDCT_T3 = 0x9c3014,  // its scratch words
    IDCT_SQRT2 = 0x9c3018,  // sqrt(2) / 2 as a 0.32 fraction
    IDCT_C1 = 0x9c301c, IDCT_C2 = 0x9c3020, IDCT_C3 = 0x9c3024,  // floats
    IDCT_MAGIC = 0x9c3028,  // the float 1.5 * 2^52 whose sum's low word is the rounded integer
    IDCT_TEMP = 0x9c302c,   // the rows' results, transposed: 8 rows of 9 words
    COEF = 0x9c314c,        // the coefficient block: 64 words (the DC first)
    COEF_ORDER = 0x9c334c,  // byte offsets of the coefficients in scan order, by index
    COEF_CODES = 0x9c344c,  // run/level codes by the top 9 bits; longer ones by 8 more bits from 0x9c3c4c or 0x9c404c
    COEF_LONG_A = 0x9c3c4c, COEF_LONG_B = 0x9c404c,
    CLAMP = 0x9c5f2c,       // the packer's byte clamp, indexed by the sample's third byte
};

// The bit reader's refill: below 16 bits left, the next little-endian word goes under them.
static inline void coef_refill(const u8 **p, u32 *bits, i32 *count) {
    if (*count < 16) {
        u32 w = rd16(*p);
        *p += 2;
        *bits |= w << ((16 - *count) & 31);
        *count += 16;
    }
}

// 0x5ce85c: a block's coefficients read from MAD's bit stream (MAD_PTR, MAD_BITS, MAD_COUNT): the DC (the top byte,
// signed, times the quantizer's first word), the block's other 63 words cleared, then run/level codes until the end
// code, each level (the code's top 10 bits, signed) times the quantizer's word for its position. A code's byte 0 is
// its length; bytes 1 to 9 of it as a signed byte say a short code, 10 to 15 a long one from the first long table,
// 16 to 31 one from the second, 32 to 47 an escape (6 bits, then the level in the next bits' top 10 and run 0), and
// 48 up the end code (2 bits). The answer is one more than the last position written (1 for a lone DC).
USED u32 eacodec_coef(void) {
    const u8 *p = *(const u8 **)game_at(MAD_PTR);
    u32 bits = G32(MAD_BITS);
    i32 count = GI32(MAD_COUNT);
    G32(COEF) = (u32)(((i32)bits >> 24) * GI32(MAD_QSCALE));
    bits <<= 8;
    count -= 8;
    coef_refill(&p, &bits, &count);
    memset(game_at(COEF + 4), 0, 63 * 4);
    u32 at = 1;
    for (;;) {
        u32 code = G32(COEF_CODES + 4 * (bits >> 23));
        u8 len = (u8)code;
        if ((int8_t)len > 9) {
            if (len < 0x20) {
                if (len < 0x10) {
                    bits <<= 9, count -= 9;
                    coef_refill(&p, &bits, &count);
                    code = G32(COEF_LONG_A + 4 * (bits >> 24));
                } else {
                    bits <<= 6, count -= 6;
                    coef_refill(&p, &bits, &count);
                    code = G32(COEF_LONG_B + 4 * (bits >> 24));
                }
            } else if (len < 0x30) {
                bits <<= 6, count -= 6;
                coef_refill(&p, &bits, &count);
                code = (bits & 0xffff0000) | 0x10;
            } else {
                bits <<= 2, count -= 2;
                coef_refill(&p, &bits, &count);
                break;
            }
            len = (u8)code;
        }
        count -= len;
        at += (code >> 16) & 0x3f;
        bits <<= len & 31;
        coef_refill(&p, &bits, &count);
        u32 off = G32(COEF_ORDER + 4 * at);
        at++;
        G32(COEF + off) = (u32)(((i32)code >> 22) * GI32(MAD_QSCALE + off));
    }
    *(const u8 **)game_at(MAD_PTR) = p;
    G32(MAD_BITS) = bits;
    GI32(MAD_COUNT) = count;
    return at;
}

// The row and column passes' shared body: 8 words in, 8 words out `step` bytes apart from IDCT_DEST, the scratch
// words left as the original leaves them. The odd part's three products are x87 sums in the original's order with
// the magic number added, stored as doubles and their low words taken; the even part's is a 0.32 fixed-point product.
static u32 idct_pass(const i32 *s, u32 step) {
    u32 b = (u32)s[5], a = (u32)s[3], c = (u32)s[1], d = (u32)s[7];
    u32 sum35 = a + b;
    b = b - a;        // s5 - s3
    u32 sum17 = d + c;
    c = c - d;        // s1 - s7
    G32(IDCT_T0) = b, G32(IDCT_T1) = c;
    u32 bp = sum35 + sum17;
    u32 e = sum17 - sum35;
    long double A = (i32)b, B = (i32)c;
    long double x = B * *(float *)game_at(IDCT_C2);
    long double ab = B + A;
    long double y = A * *(float *)game_at(IDCT_C1);
    long double z = ab * *(float *)game_at(IDCT_C3);
    u32 k = (u32)(((int64_t)(i32)e * GI32(IDCT_SQRT2)) >> 32) << 1;
    long double pp = y + z;
    long double qq = x - z;
    long double magic = *(float *)game_at(IDCT_MAGIC);
    volatile double pd = (double)(pp + magic), qd = (double)(qq + magic);
    memcpy(game_at(IDCT_T2), (const void *)&qd, 8);
    memcpy(game_at(IDCT_T0), (const void *)&pd, 8);
    u32 lo_p = G32(IDCT_T0), lo_q = G32(IDCT_T2);
    u32 t1 = lo_p + k, t2 = k + lo_q, t3 = lo_q + bp;
    G32(IDCT_T1) = t1, G32(IDCT_T2) = t2, G32(IDCT_T3) = t3;
    u32 s2 = (u32)s[2], s6 = (u32)s[6], s0 = (u32)s[0], s4 = (u32)s[4];
    u32 sum26 = s6 + s2, dif26 = s2 - s6;
    u32 sum04 = s4 + s0, dif04 = s0 - s4;
    u32 k2 = (u32)(((int64_t)(i32)dif26 * GI32(IDCT_SQRT2)) >> 32) << 1;
    u8 *o = *(u8 **)game_at(IDCT_DEST);
    sum26 += k2;
    u32 ev1 = k2 + dif04, ev2 = dif04 - k2;
    u32 ev0 = sum26 + sum04, ev3 = sum04 - sum26;
    wr32(o + 2 * step, ev2 + t1);
    wr32(o + 5 * step, ev2 - t1);
    wr32(o + 3 * step, ev3 + lo_p);
    wr32(o + 4 * step, ev3 - lo_p);
    wr32(o + 0 * step, ev0 + t3);
    wr32(o + 1 * step, ev1 + t2);
    wr32(o + 6 * step, ev1 - t2);
    wr32(o + 7 * step, ev0 - t3);
    return ev1 - t2;
}

// 0x5ced1d: a row of the coefficient block (esi) into a column of the transposed rows (IDCT_DEST, words 9 apart);
// a row with no AC coefficient writes its DC eight times.
static u32 idct_row(const i32 *s) {
    if (!(s[1] | s[5] | s[3] | s[7] | s[2] | s[6] | s[4])) {
        u8 *o = *(u8 **)game_at(IDCT_DEST);
        for (int i = 0; i < 8; i++) wr32(o + 0x24 * i, (u32)s[0]);
        return (u32)s[0];
    }
    return idct_pass(s, 0x24);
}

// 0x5cee80: a row of the transposed rows (esi) into eight words of the destination row (IDCT_DEST).
static u32 idct_col(const i32 *s) { return idct_pass(s, 4); }

// 0x5cef8a: the inverse DCT of the coefficient block into dest, rows `pitch` words apart: the rows into IDCT_TEMP,
// then its rows into dest. The answer is what the last pass left in eax, the last row's seventh word.
static u32 idct(u32 dest, i32 pitch) {
    G32(IDCT_PITCH) = (u32)pitch << 2;
    for (int i = 0; i < 8; i++) {
        G32(IDCT_DEST) = game_va(IDCT_TEMP) + 4 * i;
        idct_row(game_at(COEF + 0x20 * i));
    }
    u32 r = 0;
    G32(IDCT_DEST) = dest;
    for (int i = 0; i < 8; i++) {
        if (i) G32(IDCT_DEST) += G32(IDCT_PITCH);
        r = idct_col(game_at(IDCT_TEMP + 0x24 * i));
    }
    return r;
}

// 0x5ceb12: a row of eight packed words at ebp from 32-bit samples (luma at esi, every other sample, the chroma pair
// at edi and edi + 0x100), each sample's third byte through the clamp: luma in the high half, chroma in the low. The
// original loads the bytes into the low bytes of eax, ebx, ecx and edx and clears only eax and ebx, so ecx's and edx's
// upper bits stay in the second luma's and the second chroma's indexes and are ORed into the word (the packer clears
// both first); their low bytes are left holding the last clamped values.
static u32 pack_row(const u8 *y, const u8 *c, u8 *out, u32 *ecx, u32 *edx) {
    const u8 *t = game_at(CLAMP);
    u32 w = 0, hc = *ecx & ~0xffu, hd = *edx & ~0xffu, vc = *ecx, vd = *edx;
    for (int k = 0; k < 8; k++) {
        vc = hc | t[hc | y[8 * k + 6]];
        vd = hd | t[hd | c[4 * k + 0x102]];
        w = (((u32)t[y[8 * k + 2]] << 8 | vc) << 16) | ((u32)t[c[4 * k + 2]] << 8 | vd);
        wr32(out + 4 * k, w);
    }
    *ecx = vc, *edx = vd;
    return w;
}

// 0x5cea09: a macroblock packed: 16 rows of luma (64 bytes apart) with a row of chroma for each two, into out, rows
// `pitch` bytes apart. The answer is the last word written.
static u32 pack(const u8 *y, const u8 *c, u8 *out, i32 pitch) {
    u32 ecx = 0, edx = 0, w = 0;
    for (int r = 0; r < 16; r++) {
        w = pack_row(y + 0x40 * r, c + 0x20 * (r >> 1), out, &ecx, &edx);
        out += pitch;
    }
    return w;
}

USED void eacodec_coef_regs(struct regs *r) { r->eax = eacodec_coef(); }
USED void eacodec_idct_regs(struct regs *r) { r->eax = idct(ARG(r, 0), (i32)ARG(r, 1)); }
USED void eacodec_row_regs(struct regs *r) { idct_row((const i32 *)(uintptr_t)r->esi); }
USED void eacodec_col_regs(struct regs *r) { idct_col((const i32 *)(uintptr_t)r->esi); }
USED void eacodec_pack_regs(struct regs *r) {
    r->eax = pack((const u8 *)(uintptr_t)ARG(r, 0), (const u8 *)(uintptr_t)ARG(r, 1), (u8 *)(uintptr_t)ARG(r, 2), (i32)ARG(r, 3));
}
USED void eacodec_pack_row_regs(struct regs *r) {
    r->eax = pack_row((const u8 *)(uintptr_t)r->esi, (const u8 *)(uintptr_t)r->edi, (u8 *)(uintptr_t)r->ebp, &r->ecx, &r->edx);
    r->ebx = 0;
}

// ---- TGV's key frame header and the sound decoders the pump calls --------------------------------------------------

// 0x5cd750: a TGV key frame's header: the picture's width and height into the parameter block, two words into the
// context (the second the palette's entry count), then that many entries of three bytes from offset 0xc, each scaled
// by the parameter block's brightness (+0x78, a percentage) and capped at 255, into the palette at +0xb0. The loop
// reads the count again each time round, as the original does.
USED void FAST eacodec_tgv_key(u8 *c, const u8 *d) {
    F32(FPTR(c, 0), P_WIDTH) = rd16(d);
    F32(FPTR(c, 0), P_HEIGHT) = rd16(d + 2);
    F32(c, 0x618) = rd16(d + 4);
    F32(c, C_KEYSKIP) = rd16(d + 6);
    for (i32 i = 0; i < (i32)F32(c, C_KEYSKIP); i++) {
        const u8 *s = d + 0xc + 3 * i;
        u32 k = F32(FPTR(c, 0), 0x78);
        u32 r = s[0] * k / 100, g = s[1] * k / 100, b = s[2] * k / 100;
        if (r > 0xff) r = 0xff;
        if (g > 0xff) g = 0xff;
        if (b > 0xff) b = 0xff;
        FPTR(c, 0)[0xb0 + 3 * i] = (u8)r;
        FPTR(c, 0)[0xb1 + 3 * i] = (u8)g;
        FPTR(c, 0)[0xb2 + 3 * i] = (u8)b;
    }
}

static i32 clamp16(i32 v) { return v < -0x8000 ? -0x8000 : v > 0x7fff ? 0x7fff : v; }

// 0x5cdb90: a mono XA ADPCM chunk, written as stereo (each sample twice): blocks of 15 bytes (a header byte with the
// shift in its low nibble and the filter in its high one, then 14 bytes of two samples each, high nibble first) make
// 28 samples each, (count + 27) / 28 blocks of them, from the block that *pos (in samples) points at. The filter's
// two coefficients come from 0x693794 and 0x6937a4 by its nibble (past the fourth, the tables beyond, as the
// original reads them). *pos moves on 28 a block, the two last samples go back to *newest and *older and the output
// pointer to *out; the answer is the older sample, as the original leaves it in eax.
USED i32 eacodec_xa_mono(i32 count, i32 *pos, volatile i32 *newest, volatile i32 *older, const u8 *body, u8 **out) {
    const u8 *s = body + (i32)((u32)*pos * 15) / 28;
    i32 a = *newest;
    u8 *o = *out;
    i32 b = *older;
    if (count > 0) {
        u32 blocks = ((u32)count + 0x1b) / 28;
        do {
            *pos += 0x1c;
            u8 h = *s++;
            int shift = (h & 0xf) + 8;
            u32 k1 = G32(0x693794 + 4 * (h >> 4)), k2 = G32(0x6937a4 + 4 * (h >> 4));
            for (u8 *end = o + 0x70; o < end; o += 8, s++) {
                i32 v = (i32)((u32)(*s >> 4) << 28) >> shift;
                i32 x = clamp16((i32)((u32)v + k2 * (u32)b + k1 * (u32)a + 0x80) >> 8);
                wr16(o, (u16)x), wr16(o + 2, (u16)x);
                b = x;
                v = (i32)((u32)*s << 28) >> shift;
                i32 y = clamp16((i32)((u32)v + (u32)x * k1 + k2 * (u32)a + 0x80) >> 8);
                wr16(o + 4, (u16)y), wr16(o + 6, (u16)y);
                a = y;
            }
        } while (--blocks != 0);
    }
    *newest = a;
    *older = b;
    *out = o;
    return b;
}

// 0x5ce6e3: stereo IMA ADPCM, one byte a sample pair (left in the high nibble), at least one byte whatever the count.
// The two predictors and step indexes come packed as 16-bit halves in *pred and *index and are kept in the globals
// 0x694e14/0x694e18 and 0x694e1c/0x694e20 while it runs; an index is a byte offset into the step table (0x6937b4,
// 16 entries a step, so 0 to 0x1600), moved by the table at 0x694df4.
enum { IMA_PRED_L = 0x694e14, IMA_PRED_R = 0x694e18, IMA_INDEX_L = 0x694e1c, IMA_INDEX_R = 0x694e20,
       IMA_STEPS = 0x6937b4, IMA_MOVES = 0x694df4 };
static void ima_nibble(u32 nib, u32 pred_at, u32 index_at, u8 *o) {
    i32 ix = GI32(index_at);
    i32 p = clamp16(GI32(pred_at) + GI32(IMA_STEPS + ix + 4 * nib));
    wr16(o, (u16)p);
    G32(pred_at) = (u32)p;
    ix += GI32(IMA_MOVES + 4 * (nib & 7));
    G32(index_at) = (u32)(ix > 0x1600 ? 0x1600 : ix < 0 ? 0 : ix);
}
USED void eacodec_ima(const u8 *src, u8 *dst, i32 count, volatile i32 *pred, volatile i32 *index) {
    u32 ix = (u32)*index;
    G32(IMA_INDEX_L) = (u32)(i32)(int16_t)ix, G32(IMA_INDEX_R) = (u32)(i32)(int16_t)(ix >> 16);
    u32 pr = (u32)*pred;
    G32(IMA_PRED_L) = (u32)(i32)(int16_t)pr, G32(IMA_PRED_R) = (u32)(i32)(int16_t)(pr >> 16);
    i32 i = 0;
    do {
        ima_nibble(*src >> 4, IMA_PRED_L, IMA_INDEX_L, dst + 4 * i);
        ima_nibble(*src & 0xf, IMA_PRED_R, IMA_INDEX_R, dst + 4 * i + 2);
        i++, src++;
    } while (i < count);
    *pred = (i32)(G32(IMA_PRED_R) << 16 | (u16)G32(IMA_PRED_L));
    *index = (i32)(G32(IMA_INDEX_R) << 16 | (u16)G32(IMA_INDEX_L));
}

// 0x5ce640: mono IMA ADPCM, which no code of the game calls: nibbles `start` to `start + count` (at least one), the
// high nibble of a byte first (so an odd start begins on a low nibble), samples written from dst on. The predictor
// (its low 16 bits, sign-extended) and the step index (a byte offset, as above) are read from *pred and *index and
// written back whole.
USED void eacodec_ima_mono(i32 start, const u8 *src, u8 *dst, i32 count, volatile i32 *pred, volatile i32 *index) {
    i32 i = start, end = start + count;
    i32 ix = *index, p = (int16_t)*pred;
    do {
        u32 nib;
        if (i & 1) nib = *src++ & 0xf;
        else nib = *src >> 4;
        p = clamp16(p + GI32(IMA_STEPS + ix + 4 * nib));
        wr16(dst, (u16)p);
        dst += 2, i++;
        ix += GI32(IMA_MOVES + 4 * (nib & 7));
        ix = ix > 0x1600 ? 0x1600 : ix < 0 ? 0 : ix;
    } while (i < end);
    *pred = p;
    *index = ix;
}

// ---- TGQ --------------------------------------------------------------------------------------------------------------
// The pump's type 3 (eacontainer.c's tgq_frame): each 16x16 macroblock is either four flat 8x8 squares of luma with
// one chroma (the fills) or six coded blocks (the block decoders 0x5cfaed and 0x5d02cc: each block's coefficients by
// the reader, the row and column passes, then sixteen rows through a writer). The block decoders call TQI's row pass
// (0x5d29e1), which takes its destination in edi, with edi as the coefficient reader leaves it (0 or a little below),
// so a coded TGQ macroblock always faults there, in the original and with Chiron; they stay the original's, and the
// writers (0x5cf5c7, 0x5cf852) that would come after are otherwise reached only by TQI frames without the field bit.

enum {
    TGQ_QTABLE = 0x9c5820,  // the frame's quantizer (64 words, eacontainer_tgq_qtable)
    TGQ_COEF = 0x9c5600,    // a block's coefficients, by position
    TGQ_PTR = 0x9c5920, TGQ_COUNT = 0x9c5924, TGQ_BITS = 0x9c5928,  // the coefficient reader's stream
    TGQ_ZIGZAG = 0x9c95a8,  // the positions in scan order, by the count of coefficients left
    YUV_Y = 0x9c592c, YUV_V = 0x9c5b2c, YUV_U = 0x9c5d2c,  // the packed pixel tables (eavideo.c's)
};

// A fill's sample: the quantizer's first word times the signed byte, halved, as an index into a 128-entry table.
static u32 tgq_index(int v) { return (u32)((i32)fixmul((int8_t)v, GI32(TGQ_QTABLE)) >> 1) & 0x7f; }

// 0x5cd3b0 and 0x5cd560: a macroblock of four flat 8x8 squares (y0 top left, y1 top right, y2 and y3 below) with one
// chroma, into a 32-bit or a 16-bit target. Rows step by the pitch rounded down to whole pixels; the lower squares
// start eight pitches (as given) down.
USED void eacodec_tgq_fill32(int y0, int y1, int y2, int y3, int u, int v, u8 *t, i32 pitch) {
    u32 c = G32(YUV_V + 4 * tgq_index(v)) + G32(YUV_U + 4 * tgq_index(u));
    u32 step = ((u32)pitch >> 2) * 4;
    u8 *at[4] = {t, t + 0x20, t + pitch * 8, t + pitch * 8 + 0x20};
    int ys[4] = {y0, y1, y2, y3};
    for (int q = 0; q < 4; q++) {
        u32 px = G32(YUV_Y + 4 * tgq_index(ys[q])) + c;
        u8 *p = at[q];
        for (int r = 0; r < 8; r++, p += step)
            for (int k = 0; k < 8; k++) wr32(p + 4 * k, px);
    }
}
USED void eacodec_tgq_fill16(int y0, int y1, int y2, int y3, int u, int v, u8 *t, i32 pitch) {
    u32 c = G32(YUV_V + 4 * tgq_index(v)) + G32(YUV_U + 4 * tgq_index(u));
    u32 step = ((u32)pitch >> 1) * 2;
    u8 *at[4] = {t, t + 0x10, t + pitch * 8, t + pitch * 8 + 0x10};
    int ys[4] = {y0, y1, y2, y3};
    for (int q = 0; q < 4; q++) {
        u32 w = (u16)(G32(YUV_Y + 4 * tgq_index(ys[q])) + c);
        u8 *p = at[q];
        for (int r = 0; r < 8; r++, p += step)
            for (int k = 0; k < 4; k++) wr32(p + 4 * k, w << 16 | w);
    }
}

// The quantizer's product as the reader makes it, leaving the registers it leaves: edx the high word shifted up.
static u32 tgq_mul(i32 a, u32 at, u32 *edx) {
    int64_t m = (int64_t)a * GI32(TGQ_QTABLE + 4 * at);
    u32 lo = (u32)m;
    *edx = (u32)(m >> 32) << 16;
    return (lo >> 16) + *edx + ((lo >> 15) & 1);
}
#define TGQ_AT(i) (*(u32 *)game_at(TGQ_COEF + 4 * (i)))
#define TGQ_ZZ(n) G32(TGQ_ZIGZAG + 4 * (u32)(n))

// 0x5cf150: a TGQ block's coefficients, from a stream whose bits are taken from the bottom of TGQ_BITS, a byte added
// above them whenever a whole byte is used (or, after a 3-bit code, when fewer than eight are left). The DC is the
// first byte (signed, times 2^16) times the quantizer's first word; then a code's low three bits fill the other 63
// positions in scan order, counting down from 63: 0 a zero, 4 two zeros, 2 and 6 plus and minus the position's
// quantizer word (3-bit codes); 1 a run of twice the code's top five bits of zeros, 5 one zero more; 3 and 7 a value
// times the quantizer word: the byte's top six bits (signed, times 2^14), or, when they are all set, the next byte
// (signed, times 2^16). The original dispatches through a table at 0x9c9aa8. A run of count 0 or one past the block
// writes far outside it, as the original does. It answers in registers: edi the count left (0 or below), esi, ebp
// and ecx the stream, ebx the last position looked up, eax and edx what the last step left there.
static void tgq_coef(struct regs *r) {
    const u8 *p = *(const u8 **)game_at(TGQ_PTR);
    u32 bits = G32(TGQ_BITS), d, a;
    i32 count = GI32(TGQ_COUNT), n = 0x3f;
    TGQ_AT(0) = tgq_mul((i32)(bits << 24) >> 8, 0, &d);
    bits >>= 8;
    a = (u32)*p++ << ((count - 8) & 31);
    bits |= a;
    u32 at = 0;
    do {
        at = TGQ_ZZ(n);
        a = bits & 7;
        switch (a) {
        case 2: a = G32(TGQ_QTABLE + 4 * at), TGQ_AT(at) = a; goto short_code;
        case 6: a = -G32(TGQ_QTABLE + 4 * at), TGQ_AT(at) = a; goto short_code;
        case 4:
            TGQ_AT(at) = 0;
            at = TGQ_ZZ(n - 1), n--;
            // fall through
        case 0:
            TGQ_AT(at) = 0;
        short_code:
            bits >>= 3, count -= 3;
            if (count < 8) {
                a = (u32)*p++ << (count & 31);
                count += 8;
                bits |= a;
            }
            continue;
        case 5:
            TGQ_AT(at) = 0;
            at = TGQ_ZZ(n - 1), n--;
            // fall through
        case 1:
            a = (bits & 0xff) >> 3, d = 0;
            do {
                TGQ_AT(at) = 0;
                at = TGQ_ZZ(n - 1);
                TGQ_AT(at) = 0;
                at = TGQ_ZZ(n - 2), n -= 2;
            } while (--a != 0);
            n++;
            break;
        default:  // 3 and 7
            a = bits & 0xfc;
            if (a != 0xfc) {
                a = tgq_mul((i32)(a << 24) >> 10, at, &d);
            } else {
                bits >>= 8;
                bits |= (u32)*p++ << ((count - 8) & 31);
                a = tgq_mul((i32)(bits << 24) >> 8, at, &d);
            }
            TGQ_AT(at) = a;
            break;
        }
        bits >>= 8;
        a = (u32)*p++ << ((count - 8) & 31);
        bits |= a;
    } while (--n > 0);
    *(const u8 **)game_at(TGQ_PTR) = p;
    G32(TGQ_BITS) = bits;
    G32(TGQ_COUNT) = (u32)count;
    r->eax = a, r->edx = d, r->ebx = at, r->ecx = (u32)count, r->esi = (u32)(uintptr_t)p, r->edi = (u32)n, r->ebp = bits;
}

// 0x5cf5c7 and 0x5cf852: a row of 16 pixels from the block decoders' samples (esi: 16 luma words, ebx: 8 words of
// U and, 0x100 bytes on, 8 of V, each scaled by 2^17) through the packed tables into edi, 32-bit or 16-bit. They
// leave eax and edx the last two pixels' sums, ecx and ebp the last U and V entries; the 16-bit one is eavideo.c's
// write16_fast with those registers.
static void tgq_write(struct regs *r, int wide) {
    const u32 *y = (const u32 *)(uintptr_t)r->esi, *c = (const u32 *)(uintptr_t)r->ebx;
    u8 *dst = (u8 *)(uintptr_t)r->edi;
    u32 p0 = 0, p1 = 0, u = 0, v = 0;
    for (int k = 0; k < 8; k++) {
        u = G32(YUV_U + (c[k] >> 17 & 0x7f) * 4), v = G32(YUV_V + (c[k + 64] >> 17 & 0x7f) * 4);
        p0 = G32(YUV_Y + (y[2 * k] >> 17 & 0x7f) * 4) + u + v;
        p1 = G32(YUV_Y + (y[2 * k + 1] >> 17 & 0x7f) * 4) + u + v;
        if (wide) wr32(dst + 8 * k, p0), wr32(dst + 8 * k + 4, p1);
        else wr16(dst + 4 * k, (u16)p0), wr16(dst + 4 * k + 2, (u16)p1);
    }
    r->eax = p0, r->edx = p1, r->ecx = u, r->ebp = v;
}
USED void eacodec_tgq_coef_regs(struct regs *r) { tgq_coef(r); }
USED void eacodec_tgq_write32_regs(struct regs *r) { tgq_write(r, 1); }
USED void eacodec_tgq_write16_regs(struct regs *r) { tgq_write(r, 0); }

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

// The kernels' entries: every register handed to the C function as pushal leaves them (stack arguments above the
// saved esp) and put back by popal, with whatever the function changed in the frame (eax, the answer; ecx and edx
// for the row helper).
#define REGS_ENTRY(name, impl) \
    __asm__(".text\n.globl " #name "\n" #name ":\n    pushal\n    pushl %esp\n    call " #impl "\n    addl $4, %esp\n    popal\n    ret\n");
REGS_ENTRY(eacodec_coef_entry, eacodec_coef_regs)
REGS_ENTRY(eacodec_idct_entry, eacodec_idct_regs)
REGS_ENTRY(eacodec_idct_row_entry, eacodec_row_regs)
REGS_ENTRY(eacodec_idct_col_entry, eacodec_col_regs)
REGS_ENTRY(eacodec_pack_entry, eacodec_pack_regs)
REGS_ENTRY(eacodec_pack_row_entry, eacodec_pack_row_regs)
REGS_ENTRY(eacodec_tgq_coef_entry, eacodec_tgq_coef_regs)
REGS_ENTRY(eacodec_tgq_write32_entry, eacodec_tgq_write32_regs)
REGS_ENTRY(eacodec_tgq_write16_entry, eacodec_tgq_write16_regs)
extern char eacodec_coef_entry[], eacodec_idct_entry[], eacodec_idct_row_entry[], eacodec_idct_col_entry[], eacodec_pack_entry[],
    eacodec_pack_row_entry[], eacodec_tgq_coef_entry[], eacodec_tgq_write32_entry[], eacodec_tgq_write16_entry[];
// The IMA decoder's original keeps every register (pusha), eax too.
KEEP_ENTRY(eacodec_ima_entry, eacodec_ima, 5, "    pushl %eax\n", "    popl %eax\n", 32)
KEEP_ENTRY(eacodec_ima_mono_entry, eacodec_ima_mono, 6, "    pushl %eax\n", "    popl %eax\n", 36)
extern char eacodec_ima_entry[], eacodec_ima_mono_entry[];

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
    UI_HOOK(0x5ce85c, eacodec_coef_entry, 0x53, 0x51, 0x52, 0x56, 0x57, 0x55),            // push ebx, ecx, edx, esi, edi, ebp
    UI_HOOK(0x5cef8a, eacodec_idct_entry, 0x53, 0x51, 0x52, 0x56, 0x57, 0x55),            // push ebx, ecx, edx, esi, edi, ebp
    UI_HOOK(0x5ced1d, eacodec_idct_row_entry, 0x8b, 0x5e, 0x14, 0x8b, 0x46, 0x0c),        // mov ebx, [esi+0x14]; mov eax, [esi+12]
    UI_HOOK(0x5cee80, eacodec_idct_col_entry, 0x8b, 0x5e, 0x14, 0x8b, 0x46, 0x0c),        // mov ebx, [esi+0x14]; mov eax, [esi+12]
    UI_HOOK(0x5cea09, eacodec_pack_entry, 0x53, 0x51, 0x52, 0x56, 0x57, 0x55),            // push ebx, ecx, edx, esi, edi, ebp
    UI_HOOK(0x5ceb12, eacodec_pack_row_entry, 0x33, 0xdb, 0x33, 0xc0, 0x8a, 0x46, 0x02),  // xor ebx, ebx; xor eax, eax; mov al, [esi+2]
    UI_HOOK(0x5cd750, eacodec_tgv_key, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),               // push ebp; mov ebp, esp; sub esp, 16
    UI_HOOK(0x5cdb90, eacodec_xa_mono, 0x83, 0xec, 0x10, 0x8b, 0x4c, 0x24, 0x18),         // sub esp, 16; mov ecx, [esp+0x18]
    UI_HOOK(0x5ce640, eacodec_ima_mono_entry, 0x55, 0x8b, 0xec, 0x60, 0x33, 0xc9),        // push ebp; mov ebp, esp; pusha; xor ecx, ecx
    UI_HOOK(0x5ce6e3, eacodec_ima_entry, 0x55, 0x8b, 0xec, 0x60, 0x33, 0xc9),             // push ebp; mov ebp, esp; pusha; xor ecx, ecx
    UI_HOOK(0x5cd3b0, eacodec_tgq_fill32, 0x55, 0x8b, 0xec, 0x0f, 0xbe, 0x45, 0x18),      // push ebp; mov ebp, esp; movsx eax, [ebp+0x18]
    UI_HOOK(0x5cd560, eacodec_tgq_fill16, 0x55, 0x8b, 0xec, 0x0f, 0xbe, 0x45, 0x18),
    UI_HOOK(0x5cf150, eacodec_tgq_coef_entry, 0xa1, 0x28, 0x59, 0x9c, 0x00),              // mov eax, [0x9c5928]
    UI_HOOK(0x5cf5c7, eacodec_tgq_write32_entry, 0x8b, 0x0f, 0x8b, 0x06, 0x8b, 0x56, 0x04),  // mov ecx, [edi]; mov eax, [esi]; mov edx, [esi+4]
    UI_HOOK(0x5cf852, eacodec_tgq_write16_entry, 0x8b, 0x0f, 0x8b, 0x06, 0x8b, 0x56, 0x04),
};

struct hook_module eacodec_module = {"eacodec", eacodec_hooks, UI_HOOK_COUNT(eacodec_hooks), NULL, NULL, -1};
