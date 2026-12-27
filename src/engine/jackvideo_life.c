// The host step for src/engine/jackvideo.c, the Jackal video player, whose functions no game path reaches: `vp_life V`
// (jackvideo.scene) runs them by the game's addresses on a static scratch stream (so the original runs in one snapcheck
// mode and Chiron's in the other) and puts what they did in the state region `vp`, one slot a variant, also written to
// the log.
//
// The mmio calls, the codec thunks' imports, BitBlt and timeGetTime are import-table slots swapped for recorders that
// serve an AVI file made in memory; the logger (0x626230, 0x626250, 0x6262f0), the Palette's set (0x5fe460), the
// window's DC (0x5ec690, 0x5ec6f0), mem_get (0x5d4510) and free (0x644ef2) are replaced for the step by jumps to
// recorders, mem_get handing out blocks of a pool of the step's own filled with a known byte; the stream's virtual calls
// go to a vtable of recorders. The stream list's words and the player's rectangles are saved and put back.
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "code.h"
#include "game.h"

#define STD __attribute__((stdcall))
#define THIS __attribute__((thiscall))

void scene_live_state(const char *name, const void *p, size_t size);  // scene.c

static uint32_t h_;
// FNV, folded down after each word so that two changes of a top bit do not cancel.
static void note(uint32_t v) {
    h_ = (h_ ^ v) * 16777619u;
    h_ ^= h_ >> 15;
}
static void note_block(const void *p, size_t n) {
    for (size_t i = 0; p && i < n; i++) note(((const uint8_t *)p)[i]);
}
static void note_str(const char *s) {
    note(s != NULL);
    if (s) note_block(s, strlen(s) + 1);
}
static uint32_t *w32(uint32_t addr) { return (uint32_t *)game_at(addr); }
static void *fn(uint32_t addr) { return (void *)(uintptr_t)game_va(addr); }

struct patch {
    uint32_t addr;
    uint8_t saved[5];
};
static void patch_on(struct patch *p, uint32_t addr, void *to) {
    p->addr = addr;
    memcpy(p->saved, game_at(addr), 5);
    code_put_rel32(game_at(addr), 0xe9, (uint32_t)(uintptr_t)to);
}
static void patch_off(struct patch *p) { memcpy(game_at(p->addr), p->saved, 5); }
struct swap {
    uint32_t slot, old;
};
static void swap_on(struct swap *s, uint32_t slot, void *to) {
    s->slot = slot, s->old = *w32(slot);
    *w32(slot) = (uint32_t)(uintptr_t)to;
}
static void swap_off(struct swap *s) { *w32(s->slot) = s->old; }

// ---- The stream, the window and the pool ------------------------------------------------------------------------

enum { OBJ_SIZE = 0x1038, BUF_OFF = 0xa6c, WIN_SIZE = 0x444 + 0x588, POOL = 0x400000 };
static uint32_t obj_words[OBJ_SIZE / 4 + 4];
#define OBJ ((uint8_t *)obj_words)
static uint32_t OW(int off) { return obj_words[off / 4]; }
static void OSET(int off, uint32_t v) { obj_words[off / 4] = v; }
static uint32_t win_words[WIN_SIZE / 4];
#define WIN ((uint8_t *)win_words)
static int win_built;
static uint8_t pool[POOL] __attribute__((aligned(16)));
static uint32_t pool_used;
static int allocs, fail_alloc_at;
static pthread_t me;

static uint32_t tok(const void *p) {
    const uint8_t *q = p;
    if (!q) return 0;
    if (q >= OBJ && q < OBJ + OBJ_SIZE) return 0x100000 + (uint32_t)(q - OBJ);
    if (q >= WIN && q < WIN + WIN_SIZE) return 0x200000 + (uint32_t)(q - WIN);
    if (q >= pool && q < pool + POOL) return 0x400000 + (uint32_t)(q - pool);
    return 0x99;
}

static void *m_mem_get(uint32_t n) {
    note(0x6e7), note(n);
    if (++allocs == fail_alloc_at) return NULL;
    uint32_t size = (n + 15) & ~15u;
    if (pool_used + size > POOL - 0x100000) return NULL;
    void *p = pool + pool_used;
    pool_used += size + 16;
    return p;
}
static void m_free(void *p) {
    if ((uint8_t *)p >= pool && (uint8_t *)p < pool + POOL) note(0xf7ee), note(tok(p));
}

// ---- Time, the logger, the DC and the blit -------------------------------------------------------------------------

static uint32_t clock_now, clock_step;
static uint32_t (STD *real_time)(void);
static uint32_t STD m_time(void) {
    if (!pthread_equal(pthread_self(), me)) return real_time();
    uint32_t t = clock_now;
    clock_now += clock_step;
    note(0x71), note(t);
    return t;
}
static void note_text(const char *s) {
    note((uint32_t)(uintptr_t)s);
    note_str(s);
}
static void m_log_reset(void) { note(0x1061); }
static void m_log5(const char *a, const char *b, uint32_t c, uint32_t d, uint32_t e) {
    note(0x1065), note_text(a), note_text(b), note(c), note(d), note(e);
}
static void m_log4(const char *a, uint32_t b, uint32_t c, uint32_t d) {
    note(0x1064), note_text(a), note(b), note(c), note(d);
}
static int THIS m_pal_set(void *pal) {
    note(0x9a1), note(tok(pal));
    return 0;
}
static void *m_get_dc(void) { return note(0xdc), (void *)(uintptr_t)0x4d5700dd; }
static void m_release_dc(void) { note(0xdd); }
static int STD m_bitblt(void *dst, int x, int y, int w, int h, void *src, int sx, int sy, uint32_t rop) {
    note(0xb1), note((uint32_t)(uintptr_t)dst), note((uint32_t)x), note((uint32_t)y), note((uint32_t)w);
    note((uint32_t)h), note(src != NULL), note((uint32_t)sx), note((uint32_t)sy), note(rop);
    return 1;
}

// ---- The mmio calls over an AVI in memory ---------------------------------------------------------------------------

static uint8_t avi[0x60000];
static uint32_t avi_len, avi_pos;
static int mmio_calls, mmio_fail_at, open_err, read_cap, reads_until_zero;
enum { MMIO_HANDLE = 0x4d580001 };
struct ck {
    uint32_t ckid, cksize, fccType, data_offset, flags;
};
static int mmio_failing(uint32_t which) {
    note(0x33), note(which);
    return ++mmio_calls == mmio_fail_at;
}
static void *STD m_open(const char *path, uint32_t *info, uint32_t flags) {
    note_str(path), note(flags);
    for (int i = 0; i < 0x48 / 4; i++) note(info[i]);
    if (mmio_failing(1) || open_err) {
        info[3] = (uint32_t)open_err;
        return NULL;
    }
    avi_pos = 0;
    return (void *)(uintptr_t)MMIO_HANDLE;
}
static int STD m_close(void *h, uint32_t flags) {
    note(h == (void *)(uintptr_t)MMIO_HANDLE), note(flags);
    mmio_failing(2);
    return 0;
}
static uint32_t rd32(uint32_t at) {
    uint32_t v = 0;
    if (at + 4 <= avi_len) memcpy(&v, avi + at, 4);
    return v;
}
static int STD m_descend(void *h, struct ck *ck, const struct ck *parent, uint32_t flags) {
    (void)h;
    note(flags), note(tok(ck)), note(parent ? tok(parent) : 0);
    if (flags & 0x10) note(ck->ckid);
    if (flags & 0x60) note(ck->fccType);
    if (mmio_failing(3)) return 0x109;
    uint32_t limit = avi_len;
    if (parent && parent->data_offset + parent->cksize < limit) limit = parent->data_offset + parent->cksize;
    for (int guard = 0; guard < 4096; guard++) {
        if (avi_pos + 8 > limit) return 0x109;
        uint32_t id = rd32(avi_pos), size = rd32(avi_pos + 4), type = rd32(avi_pos + 8);
        int list = id == 0x46464952 || id == 0x5453494c;  // RIFF, LIST
        int hit = flags & 0x10 ? id == ck->ckid
                  : flags & 0x20 ? id == 0x46464952 && type == ck->fccType
                  : flags & 0x40 ? id == 0x5453494c && type == ck->fccType
                                 : 1;
        if (hit) {
            ck->ckid = id, ck->cksize = size, ck->data_offset = avi_pos + 8, ck->flags = 0;
            if (list) ck->fccType = type;
            avi_pos += list ? 12 : 8;
            return 0;
        }
        avi_pos += 8 + size + (size & 1);
    }
    return 0x109;
}
static int STD m_ascend(void *h, struct ck *ck, uint32_t flags) {
    (void)h;
    note(tok(ck)), note(flags), note(ck->data_offset), note(ck->cksize);
    if (mmio_failing(4)) return 0x105;
    avi_pos = ck->data_offset + ck->cksize + (ck->cksize & 1);
    return 0;
}
static int32_t STD m_read(void *h, void *to, uint32_t n) {
    (void)h;
    note(tok(to)), note(n), note(avi_pos);
    if (mmio_failing(5)) return -1;
    if (reads_until_zero > 0 && --reads_until_zero == 0) return 0;
    if (read_cap && n > (uint32_t)read_cap) n = (uint32_t)read_cap;
    if (avi_pos >= avi_len) return 0;
    if (n > avi_len - avi_pos) n = avi_len - avi_pos;
    memcpy(to, avi + avi_pos, n);
    avi_pos += n;
    return (int32_t)n;
}
static int32_t STD m_seek(void *h, uint32_t off, int origin) {
    (void)h;
    note(off), note((uint32_t)origin);
    if (mmio_failing(6)) return -1;
    avi_pos = off;
    return (int32_t)off;
}
static int STD m_set_buffer(void *h, char *buf, int32_t size, uint32_t flags) {
    (void)h;
    note(tok(buf)), note((uint32_t)size), note(flags);
    return mmio_failing(7) ? 0x108 : 0;
}

// ---- The codec -----------------------------------------------------------------------------------------------------

static int ic_opens, ic_open_fail, ic_fail_msg, ic_fail_nth, ic_fail_count;
static void *STD m_ic_open(uint32_t type, uint32_t handler, uint32_t mode) {
    note(0x1c0), note(type), note(handler), note(mode);
    return ic_open_fail ? NULL : (void *)(uintptr_t)(0x4d590000 + ++ic_opens);
}
static int STD m_ic_close(void *hic) {
    note(0x1cc), note((uint32_t)(uintptr_t)hic);
    return 0;
}
static void note_ex(const uint32_t *e, int decode) {
    note(e[0]), note(tok((void *)(uintptr_t)e[1]));
    const uint8_t *data = (const uint8_t *)(uintptr_t)e[2];
    note(tok(data));
    uint8_t *bmi = (uint8_t *)(uintptr_t)e[3];
    note(tok(bmi) == 0x99);
    note_block(bmi, 0x428);
    if (decode) note(e[4] == *(uint32_t *)(OBJ + BUF_OFF + 0x54));
    else note(e[4]);
    for (int i = 5; i < 13; i++) note(e[i]);
}
static int STD m_ic_send(void *hic, uint32_t msg, uint32_t a, uint32_t b) {
    note(0x15e), note((uint32_t)(uintptr_t)hic), note(msg);
    int fail = 0;
    if ((int)msg == ic_fail_msg && ++ic_fail_count == ic_fail_nth) fail = 1;
    switch (msg) {
    case 0x401e: {
        note(tok((void *)(uintptr_t)a));
        note_block((void *)(uintptr_t)a, 0x28);
        uint8_t *bmi = (uint8_t *)(uintptr_t)b;
        note_block(bmi, 0x428);
        if (!fail)
            for (int i = 0; i < 0x100; i++) {
                uint8_t *c = bmi + 0x28 + 4 * i;
                c[0] = (uint8_t)i, c[1] = (uint8_t)(255 - i), c[2] = (uint8_t)(i ^ 0x55), c[3] = (uint8_t)(i & 3);
            }
        break;
    }
    case 0x401d: note_block((void *)(uintptr_t)a, 0x428), note(b); break;
    case 0x5001: note(tok((void *)(uintptr_t)a)), note(b), note_block((void *)(uintptr_t)a, b < 0x100 ? b : 0); break;
    case 0x403c: note_ex((const uint32_t *)(uintptr_t)a, 0), note(b); break;
    case 0x403e: {
        const uint32_t *e = (const uint32_t *)(uintptr_t)a;
        note_ex(e, 1), note(b);
        const uint8_t *data = (const uint8_t *)(uintptr_t)e[2];
        uint32_t node = OW(0xa5c);
        uint32_t size = node ? ((uint32_t *)(uintptr_t)node)[3] : 0;
        if (data && data >= pool && data < pool + POOL && size < 0x100000) note(size), note_block(data, size);
        uint8_t *bits = (uint8_t *)(uintptr_t)e[4];
        uint32_t room = (uint32_t)(*(int32_t *)(OBJ + BUF_OFF + 0x4a8) * -*(int32_t *)(OBJ + BUF_OFF + 0x84));
        if (!fail && bits && data && data >= pool && data < pool + POOL && room > 64)
            memcpy(bits, data, size < room ? size : room);
        break;
    }
    default: note(a), note(b); break;
    }
    return fail ? -1 : 0;
}

// ---- The stream's virtual calls ----------------------------------------------------------------------------------

static int snd_start_answer, snd_buf_null, snd_due;
static uint32_t sbuf[16];
static uint8_t sdata[0x1000];
static void THIS v_stop(void *s) { note(0x520), note(tok(s)), note(OW(0x4ac)); }
static void THIS v_unload(void *s) { note(0x538), note(tok(s)), note(OW(0x4ac)); }
static int THIS v_start(void *s, void *a, void *b, void *c, int d) {
    note(0x584), note(tok(s)), note(tok(a)), note(tok(b)), note(tok(c)), note((uint32_t)d);
    return snd_start_answer;
}
static void THIS v_play(void *s, int frame) { note(0x588), note(tok(s)), note((uint32_t)frame), note(OW(0x4ac)); }
static void *THIS v_alloc(void *s, uint32_t size) {
    note(0x58c), note(tok(s)), note(size);
    if (snd_buf_null) return NULL;
    memset(sbuf, 0, sizeof sbuf);
    sbuf[6] = (uint32_t)(uintptr_t)sdata;
    return sbuf;
}
static void THIS v_submit(void *s, uint32_t *p) {
    note(0x590), note(tok(s)), note(p == sbuf);
    uint32_t n = p[8] - p[6];
    note(n);
    if (n <= sizeof sdata) note_block(sdata, n);
}
static int THIS v_due(void *s) {
    note(0x594), note(tok(s)), note((uint32_t)snd_due);
    return snd_due;
}
static void *vt[64];

// ---- The AVI ---------------------------------------------------------------------------------------------------------

struct cfg {
    int streams;        // strl lists written
    int audio_first;    // the audio stream is stream 0
    int no_audio, no_video;
    int avih_size, vstrh_size, vfmt_size, afmt_size;
    int frames;         // video chunks
    int zero_mask;      // video chunks of no size (bit i)
    uint32_t key_mask;  // index key-frame flags (bit i)
    int size;           // bytes of a video chunk
    int big_frame;      // one video chunk of this many bytes (frame 1)
    int audio;          // audio chunks between video chunks
    int rec, junk;      // a LIST 'rec ' and a 'JUNK' chunk in the movi list
    int idx_odd;        // the index's first entry has the wrong stream number
    int idx_size_extra; // added to the idx1 chunk's size in its header
    int text_stream;    // the second stream's type is 'txts'
};
static struct cfg base_cfg(void) {
    struct cfg c = {0};
    c.streams = 2, c.avih_size = 0x38, c.vstrh_size = 0x38, c.vfmt_size = 0x28, c.afmt_size = 0x12, c.frames = 6;
    c.key_mask = 0x15, c.size = 0x40, c.audio = 1;
    return c;
}
static void put32(uint32_t v) {
    if (avi_len + 4 <= sizeof avi) memcpy(avi + avi_len, &v, 4);
    avi_len += 4;
}
static uint32_t chunk_begin(const char *id, const char *type) {
    uint32_t v;
    memcpy(&v, id, 4), put32(v);
    uint32_t at = avi_len;
    put32(0);
    if (type) memcpy(&v, type, 4), put32(v);
    return at;
}
static void chunk_end(uint32_t at) {
    uint32_t n = avi_len - at - 4;
    memcpy(avi + at, &n, 4);
    if (n & 1) avi[avi_len++] = 0;
}
static void bytes(const void *p, uint32_t n) { memcpy(avi + avi_len, p, n), avi_len += n; }
static void fill(uint32_t n, uint32_t seed) {
    for (uint32_t i = 0; i < n; i++) avi[avi_len++] = (uint8_t)(seed * 37 + i * 11 + (i >> 8));
}
static struct {
    char id[4];
    uint32_t flags, off, size;
} idx[128];
static int nidx;
static void movi_chunk(const char *id, uint32_t movi, uint32_t size, uint32_t seed, uint32_t flags) {
    if (nidx < 128) {
        memcpy(idx[nidx].id, id, 4);
        idx[nidx].flags = flags, idx[nidx].off = avi_len - movi, idx[nidx].size = size, nidx++;
    }
    uint32_t at = chunk_begin(id, NULL);
    fill(size, seed);
    chunk_end(at);
}
static void build(const struct cfg *c) {
    memset(avi, 0, sizeof avi);
    avi_len = 0, nidx = 0;
    int vs = c->audio_first ? 1 : 0, as = c->audio_first ? 0 : 1;
    char vid[4] = {'0', (char)('0' + vs), 'd', 'c'}, aud[4] = {'0', (char)('0' + as), 'w', 'b'};
    uint32_t riff = chunk_begin("RIFF", "AVI ");
    uint32_t hdrl = chunk_begin("LIST", "hdrl");
    uint32_t a = chunk_begin("avih", NULL);
    uint32_t avih[32] = {0};
    avih[0] = 100000, avih[4] = (uint32_t)c->frames, avih[6] = (uint32_t)c->streams, avih[8] = 32, avih[9] = 24;
    bytes(avih, (uint32_t)c->avih_size);
    chunk_end(a);
    for (int i = 0; i < c->streams && i < 3; i++) {
        int video = i == vs && !c->no_video, audio = i == as && !c->no_audio;
        uint32_t strl = chunk_begin("LIST", "strl");
        uint32_t sh = chunk_begin("strh", NULL);
        uint32_t strh[32] = {0};
        memcpy(&strh[0], video ? "vids" : audio ? (c->text_stream ? "txts" : "auds") : "txts", 4);
        memcpy(&strh[1], video ? "IV41" : "none", 4);
        strh[5] = 1, strh[6] = 10, strh[8] = (uint32_t)c->frames;
        for (int k = 9; k < 16; k++) strh[k] = (uint32_t)(0x100 * i + k);
        bytes(strh, (uint32_t)c->vstrh_size);
        chunk_end(sh);
        uint32_t sf = chunk_begin("strf", NULL);
        if (video) {
            uint32_t f[0x440 / 4] = {0x28, 32, 24, 0x00180001, 0, 0x900, 0, 0, 0, 0};
            memcpy(&f[4], "IV41", 4);
            f[10] = 0x123456;
            bytes(f, (uint32_t)c->vfmt_size);
        } else {
            uint16_t w[16] = {1, 1, 11025, 0, 11025, 0, 1, 8, 0};
            bytes(w, (uint32_t)c->afmt_size);
        }
        chunk_end(sf);
        chunk_end(strl);
    }
    chunk_end(hdrl);
    a = chunk_begin("JUNK", NULL);
    fill(9, 1);
    chunk_end(a);
    uint32_t movi_at = chunk_begin("LIST", "movi");
    uint32_t movi = movi_at + 4;
    for (int i = 0; i < c->frames; i++) {
        uint32_t size = c->zero_mask >> i & 1 ? 0 : (uint32_t)c->size + (uint32_t)i;
        if (c->big_frame && i == 1) size = (uint32_t)c->big_frame;
        uint32_t rec = 0;
        if (c->rec && i == 2) rec = chunk_begin("LIST", "rec ");
        if (c->junk && i == 1) movi_chunk("JUNK", movi, 6, 7, 0);
        if (c->audio && !c->no_audio) movi_chunk(aud, movi, 0x80 + (uint32_t)i * 3, 100 + (uint32_t)i, 0x10);
        movi_chunk(vid, movi, size, (uint32_t)i + 1, (c->key_mask >> i & 1) ? 0x10 : 0);
        if (rec) chunk_end(rec);
    }
    chunk_end(movi_at);
    a = chunk_begin("idx1", NULL);
    if (c->idx_odd) {
        put32(0x63647a30), put32(0x10), put32(4), put32(1);  // '0zdc'
    }
    for (int i = 0; i < nidx; i++) bytes(&idx[i], 16);
    chunk_end(a);
    if (c->idx_size_extra) {
        uint32_t n = rd32(a) + (uint32_t)c->idx_size_extra;
        memcpy(avi + a, &n, 4);
    }
    chunk_end(riff);
}

// ---- Driving -------------------------------------------------------------------------------------------------------

typedef void *(THIS *ctor_fn)(void *);
typedef uint32_t(THIS *dtor_fn)(void *);
typedef void(THIS *void_fn)(void *);
typedef int(THIS *int_fn)(void *);
typedef int(THIS *arg_fn)(void *, int);
typedef int(THIS *two_fn)(void *, int, int);
typedef int(THIS *open_fn)(void *, const char *, int);
typedef int(THIS *start_fn)(void *, int, int, void *, uint32_t);
typedef void(THIS *buf_fn)(void *);

static void note_list(void) {
    for (int i = 0; i < 11; i++) {
        uint32_t v = *w32(0x9be640 + 4 * i);
        note(v == (uint32_t)(uintptr_t)OBJ ? 0x100000 : v);
    }
    note(*w32(0x9be68c));
    for (int i = 0; i < 4; i++) note(*w32(0x9be678 + 4 * i));
}
static void note_queue(void) {
    note(OW(0xa64)), note(OW(0xa68)), note(tok((void *)(uintptr_t)OW(0xa5c))), note(tok((void *)(uintptr_t)OW(0xa60)));
    const uint32_t *n = (const uint32_t *)(uintptr_t)OW(0xa5c);
    for (int k = 0; n && k < 48 && (const uint8_t *)n >= pool && (const uint8_t *)n < pool + POOL; k++) {
        note(n[0]), note(n[1]), note(n[3]);
        const uint8_t *d = (const uint8_t *)(uintptr_t)n[2];
        if (d >= pool && d < pool + POOL && n[3] < 0x100000) note(tok(d)), note_block(d, n[3]);
        n = (const uint32_t *)(uintptr_t)n[4];
    }
}
static void note_obj(void) {
    note(OW(0x4a8)), note(OW(0x4ac)), note(OW(0x4b0)), note_block(OBJ + 0x4b4, 0x28), note(OW(0x4dc));
    note_block(OBJ + 0x4e0, 0x9c8 - 0x4e0), note_block(OBJ + 0x9c8, 0x14);
    note_block(OBJ + 0x9dc, 0x54), note_block(OBJ + 0xa30, 0x2c);
    for (int off = 0xff4; off < 0x1008; off += 4) note(OW(off));
    uint32_t idx_p = OW(0x1008), at = OW(0x100c);
    note(tok((void *)(uintptr_t)idx_p)), note(at ? at - idx_p : 0xffffffff);
    note(OW(0x1010)), note(OW(0x1014)), note(tok((void *)(uintptr_t)OW(0x1018))), note(tok((void *)(uintptr_t)OW(0x101c)));
    for (int off = 0x1020; off < 0x1038; off += 4) note(OW(off));
    note_queue();
    const uint8_t *b = OBJ + BUF_OFF;
    int32_t w = *(const int32_t *)(b + 0x80), h = -*(const int32_t *)(b + 0x84), pitch = *(const int32_t *)(b + 0x4a8);
    note((uint32_t)w), note((uint32_t)h), note(*(const uint32_t *)(b + 0x68));
    note_block(b + 0xa4, 0x400);
    const uint8_t *bits = *(const uint8_t *const *)(b + 0x54);
    note(bits != NULL);
    if (bits && w > 0 && h > 0 && w < 2048 && h < 2048 && pitch > 0 && pitch < 4096) note_block(bits, (size_t)pitch * h);
}

static void window_make(int w, int h) {
    memset(win_words, 0, sizeof win_words);
    int32_t *r = (int32_t *)(WIN + 0x13c);
    r[0] = 10, r[1] = 20, r[2] = 10 + w, r[3] = 20 + h;
    ((ctor_fn)fn(0x5d7210))(WIN + 0x444);
    ((int(THIS *)(void *, int, int, int, int))fn(0x5d7670))(WIN + 0x444, 64, 48, 0, 0);
    uint8_t *bits = *(uint8_t **)(WIN + 0x444 + 0x54);
    int pitch = *(int32_t *)(WIN + 0x444 + 0x4a8);
    for (int y = 0; bits && y < 48; y++)
        for (int x = 0; x < 64; x++) bits[y * pitch + x] = (uint8_t)(x * 3 + y * 7);
    win_built = 1;
}
static void window_free(void) {
    if (win_built) ((buf_fn)fn(0x5d7410))(WIN + 0x444);
    win_built = 0;
}

static void stream_make(void) {
    memset(obj_words, 0xab, sizeof obj_words);
    ((ctor_fn)fn(0x636400))(OBJ);
    OSET(0, (uint32_t)(uintptr_t)vt);
}
static void stream_free(void) { note(((dtor_fn)fn(0x636530))(OBJ) == 0); }

static int op_open(void) { return ((open_fn)fn(0x636960))(OBJ, "vp.avi", 0); }
static int op_start(uint32_t addr, int x, int y, int with_win, uint32_t flags) {
    return ((start_fn)fn(addr))(OBJ, x, y, with_win ? WIN : NULL, flags);
}
static int op_i(uint32_t addr) { return ((int_fn)fn(addr))(OBJ); }
static void op_v(uint32_t addr) { ((void_fn)fn(addr))(OBJ); }
static int op_a(uint32_t addr, int a) { return ((arg_fn)fn(addr))(OBJ, a); }
static int op_aa(uint32_t addr, int a, int b) { return ((two_fn)fn(addr))(OBJ, a, b); }
static void step_all(void) { ((void (*)(void))fn(0x636300))(); }
static void done(int r) { note((uint32_t)r), note_obj(), note_list(); }

// The clock set so that the frame due is n (at ten frames a second).
static void due_at(int n) { OSET(0xffc, clock_now - (uint32_t)(100 * n + 50)); }

// Start at (5, 6) on the window with the flags and open the file.
static int begin(const struct cfg *c, uint32_t flags, int with_win) {
    build(c);
    note((uint32_t)op_start(0x6368d0, 5, 6, with_win, flags));
    if (!with_win) OSET(0x4ac, flags);
    int r = op_open();
    done(r);
    return r;
}

// ---- The variants --------------------------------------------------------------------------------------------------

static void THIS r_sound_ctor(void *s) { note(0x4c862), note(tok(s)); }
static uint32_t THIS r_sound_dtor(void *s) { return note(0x4c86d), note(tok(s)), 0x12345; }
static void THIS r_pal_ctor(void *s) { note(0x5fe2a), note(tok(s)); }
static void THIS r_pal_dtor(void *s) { note(0x5fe2e), note(tok(s)); }
static void THIS r_jq_ctor(void *s) { note(0x63e52), note(tok(s)); }
static void THIS r_jq_close(void *s) { note(0x63e59), note(tok(s)); }
static void THIS r_buf_ctor(void *s) { note(0x5d721), note(tok(s)); }
static void THIS r_buf_dtor(void *s) { note(0x5d741), note(tok(s)); }
static void THIS r_close(void *s) { note(0x6365b), note(tok(s)); }

static void v_lifetime(void) {
    struct patch p[6];
    memset(obj_words, 0xab, sizeof obj_words);
    patch_on(&p[0], 0x4c8620, (void *)r_sound_ctor);
    patch_on(&p[1], 0x5fe2a0, (void *)r_pal_ctor);
    patch_on(&p[2], 0x63e520, (void *)r_jq_ctor);
    patch_on(&p[3], 0x5d7210, (void *)r_buf_ctor);
    void *r = ((ctor_fn)fn(0x636400))(OBJ);
    for (int i = 3; i >= 0; i--) patch_off(&p[i]);
    note(tok(r)), note_block(OBJ, OBJ_SIZE);
    patch_on(&p[0], 0x6365b0, (void *)r_close);
    patch_on(&p[1], 0x5d7410, (void *)r_buf_dtor);
    patch_on(&p[2], 0x63e590, (void *)r_jq_close);
    patch_on(&p[3], 0x5fe2e0, (void *)r_pal_dtor);
    patch_on(&p[4], 0x4c86d0, (void *)r_sound_dtor);
    note(((dtor_fn)fn(0x636530))(OBJ));
    for (int i = 4; i >= 0; i--) patch_off(&p[i]);
    // The queue's constructor and the close thunk, the stub and the playing test.
    static uint32_t q[5];
    memset(q, 0xab, sizeof q);
    note(((ctor_fn)fn(0x63e520))(q) == q), note_block(q, sizeof q);
    patch_on(&p[0], 0x63e590, (void *)r_jq_close);
    ((void_fn)fn(0x6381e0))(OBJ + 0xa5c);
    patch_off(&p[0]);
    note((uint32_t)op_aa(0x637190, 3, 4)), note_block(OBJ, 0x80);
    static const uint32_t flags[] = {0, 0x8000, 0x7fff, 0xffffffff, 0x18000, 0x1234};
    for (unsigned i = 0; i < sizeof flags / sizeof *flags; i++) {
        OSET(0x4ac, flags[i]);
        note((uint32_t)op_i(0x6363f0));
    }
    stream_make();
    note_block(OBJ + 0x4a8, 0x38), note_block(OBJ + 0x4e0, 0xa5c - 0x4e0), note_block(OBJ + 0xff4, 0x44);
    note_queue();
    stream_free();
    note_obj();
}

static void v_list(void) {
    stream_make();
    struct {
        int at, count;
    } cases[] = {{0, 3}, {9, 10}, {8, 9}, {3, 5}, {-1, 4}, {0, 0}, {10, 11}};
    for (unsigned k = 0; k < sizeof cases / sizeof *cases; k++) {
        for (int i = 0; i < 11; i++) *w32(0x9be640 + 4 * i) = 0x1000 + (uint32_t)i;
        if (cases[k].at >= 0) *w32(0x9be640 + 4 * cases[k].at) = (uint32_t)(uintptr_t)OBJ;
        *w32(0x9be68c) = (uint32_t)cases[k].count;
        OSET(0x4ac, k & 1 ? 0x8001 : 0x8000);
        OSET(0x4a8, 7), OSET(0x1010, 8), OSET(0x1014, 9), OSET(0x1018, 0x11), OSET(0x101c, 0x12);
        op_v(0x6365b0);
        done(0);
    }
    stream_free();
}

static void v_starting(void) {
    window_make(64, 48);
    for (int w = 0; w < 2; w++) {
        uint32_t addr = w ? 0x6368d0 : 0x636850;
        stream_make();
        for (int i = 0; i < 11; i++) *w32(0x9be640 + 4 * i) = 0x2000 + (uint32_t)i;
        *w32(0x9be68c) = 2;
        done(op_start(addr, 11, 12, 0, 0x8003));
        done(op_start(addr, 11, 12, 1, 0x8003));
        done(op_start(addr, 13, 14, 1, 0x20));
        done(op_start(addr, -3, -4, 1, 0x8020));
        for (int count = 9; count <= 12; count++) {
            for (int i = 0; i < 11; i++) *w32(0x9be640 + 4 * i) = 0x2000 + (uint32_t)i;
            *w32(0x9be68c) = (uint32_t)count;
            done(op_start(addr, 15, 16, 1, 0x41));
        }
        stream_free();
    }
}

static void v_open_errors(void) {
    static const int errs[] = {0x10b, 0x110, 0x101, 0x200, 0x10c, 0x10f, 0x10a};
    struct cfg c = base_cfg();
    stream_make();
    done(((open_fn)fn(0x636960))(OBJ, NULL, 0));
    build(&c);
    for (unsigned k = 0; k < sizeof errs / sizeof *errs; k++) {
        open_err = errs[k];
        done(op_open());
    }
    open_err = 0;
    stream_free();
}

// The k-th mmio call of an open fails, for every k.
static void v_open_calls(void) {
    struct cfg c = base_cfg();
    window_make(64, 48);
    for (int k = 2; k < 36; k++) {
        pool_used = 0;
        stream_make();
        build(&c);
        note((uint32_t)op_start(0x6368d0, 5, 6, 1, 0));
        mmio_calls = 0, mmio_fail_at = k;
        done(op_open());
        mmio_fail_at = 0;
        stream_free();
    }
}

static void v_open_structure(void) {
    window_make(64, 48);
    for (int k = 0; k < 23; k++) {
        struct cfg c = base_cfg();
        uint32_t flags = 0;
        int winw = 64, winh = 48;
        pool_used = 0;
        ic_open_fail = 0, ic_fail_msg = 0, ic_fail_nth = 1, ic_fail_count = 0;
        int no_memory = 0;
        switch (k) {
        case 0: c.avih_size = 0x30; break;
        case 1: c.avih_size = 0x40; break;
        case 2: c.streams = 3; break;
        case 3: c.vstrh_size = 0x48; break;
        case 4: c.vfmt_size = 0x430; break;
        case 5: c.afmt_size = 0x20; break;
        case 6: c.idx_odd = 1; break;
        case 7: c.no_video = 1; break;
        case 8: ic_open_fail = 1; break;
        case 9: ic_fail_msg = 0x401e; break;
        case 10: ic_fail_msg = 0x5001, flags = 2; break;
        case 11: ic_fail_msg = 0x5001; break;
        case 12: ic_fail_msg = 0x403c; break;
        case 13: winw = -5, winh = 48; break;
        case 14: no_memory = 1; break;
        case 15: c.streams = 0; break;
        case 16: c.text_stream = 1; break;
        case 17: c.vstrh_size = 2; break;
        case 18: c.idx_size_extra = 0x20; break;
        case 19: ic_fail_msg = 0x5001, flags = 0x20; break;  // the last state call's answer is not looked at
        case 20: ic_fail_msg = 0x5001, ic_fail_nth = 3, flags = 0x22; break;
        case 21: c.avih_size = 0x38, c.streams = 1; break;
        case 22: c.afmt_size = 0x10, c.vfmt_size = 0x428; break;
        }
        stream_make();
        window_free(), window_make(winw, winh);
        // (The refusal is set once the stream and window are made, and counts from there.)
        allocs = 0, fail_alloc_at = no_memory;
        begin(&c, flags, 1);
        fail_alloc_at = 0;
        stream_free();
    }
    ic_open_fail = 0, ic_fail_msg = 0;
}

static void v_open_flags(void) {
    static const uint32_t flags[] = {0, 2, 4, 8, 0xc, 0x20, 0x22, 1, 0x10, 0x8006};
    window_make(64, 48);
    for (unsigned k = 0; k < sizeof flags / sizeof *flags; k++)
        for (int w = 0; w < 2; w++) {
            struct cfg c = base_cfg();
            pool_used = 0;
            c.audio_first = (k & 1);
            snd_start_answer = k % 3 == 2;
            stream_make();
            begin(&c, flags[k], w);
            done(op_open());  // again over the open one
            stream_free();
        }
    snd_start_answer = 0;
    // No audio stream: the sound flag set; an audio stream but the flag already set.
    struct cfg c = base_cfg();
    c.no_audio = 1, c.streams = 1;
    stream_make(), begin(&c, 2, 1), stream_free();
    // The window alone, with no Buffer kept.
    stream_make();
    build(&c);
    note((uint32_t)op_start(0x636850, 5, 6, 1, 2));
    done(op_open());
    stream_free();
}

static void v_clock_play(void) {
    struct cfg c = base_cfg();
    c.no_audio = 1, c.streams = 1, c.frames = 20, c.key_mask = 0x24925, c.zero_mask = 1 << 3 | 1 << 9;
    window_make(32, 24);
    stream_make();
    if (begin(&c, 0, 1)) goto out;
    clock_now = 1000, clock_step = 3;
    done(op_i(0x6370e0));  // play
    // Frames due: nothing, the next, a jump of two, a long jump, past the end.
    // (A frame due past the last would be caught up with for ever.)
    static const int at[] = {5, 110, 150, 215, 220, 430, 520, 990, 1400, 1500, 1850, 1905, 1990, 2300};
    for (unsigned k = 0; k < sizeof at / sizeof *at; k++) {
        clock_now = OW(0xffc) + (uint32_t)at[k], clock_step = 1;
        step_all();
        done(0);
    }
    stream_free();
    // The single-stream steps, stop, pause and the rewind.
    pool_used = 0;
    stream_make();
    if (begin(&c, 2, 1)) goto out;
    due_at(0);
    done(op_i(0x637870));
    due_at(1);
    done(op_i(0x6378b0));
    clock_now = 5000, clock_step = 1;
    done(op_i(0x6370e0));
    clock_now = OW(0xffc) + 100, op_v(0x636fc0), done(0);
    clock_now = OW(0xffc) + 250, done(op_i(0x637870));
    clock_now = OW(0xffc) + 300, done(op_i(0x6378b0));
    done((int)((uint32_t(THIS *)(void *))fn(0x6371a0))(OBJ));
    op_v(0x636fc0), done(0);
    step_all(), done(0);
    // A frame due and none drawn: the one-frame step shows nothing and decodes.
    due_at((int)OW(0x1004)), OSET(0x4ac, OW(0x4ac) & ~0x1000u);
    done(op_i(0x637870));
    OSET(0x4ac, OW(0x4ac) | 0x8000 | 0x10);
    clock_now = OW(0xffc) + 600, op_v(0x636fc0), done(0);
    done(op_i(0x637870));
    done(op_i(0x6378b0));
    step_all(), done(0);
    done(op_i(0x6370e0));  // play while paused
    OSET(0x4ac, OW(0x4ac) & ~0x10u);
    done(op_i(0x637300));  // back to the start
    stream_free();
    // Doubled, at a place off the window, run to the end.
    pool_used = 0;
    stream_make();
    build(&c);
    note((uint32_t)op_start(0x6368d0, 3, -9, 1, 4));
    done(op_open());
    clock_now = 100, clock_step = 1;
    done(op_i(0x6370e0));
    for (int k = 0; k < 19; k++) {
        clock_now = OW(0xffc) + 100 * (uint32_t)(k + 1);
        if (k == 6) OSET(0x1024, 4000);
        step_all();
        done((int)OW(0x1004));
    }
    stream_free();
    // Steps at times just before the next frame falls due, some with one of the codec's decodes refused, so that each
    // of a step's ways on is taken: the second show, the loop of decodes and shows, and the read after them.
    for (int k = 0; k < 48; k++) {
        static const uint8_t late[] = {55, 62, 68, 72, 78, 84, 90, 96};
        pool_used = 0;
        stream_make();
        if (begin(&c, 0, 1)) goto out;
        clock_step = 9;
        due_at(0), done(op_i(0x637870));
        OSET(0x4ac, (OW(0x4ac) & ~0x1000u) | 0x8000);
        OSET(0xffc, clock_now - 100 * OW(0x1004) - (uint32_t)late[k / 2 % 8]);
        ic_fail_msg = 0x403e, ic_fail_count = 0, ic_fail_nth = k / 16;
        if (k & 1) step_all();
        else op_v(0x636fc0);
        ic_fail_msg = 0;
        done(0);
        stream_free();
    }
out:;
}

static void v_sound_play(void) {
    struct cfg c = base_cfg();
    c.frames = 30, c.key_mask = 1u << 0 | 1u << 4 | 1u << 8 | 1u << 14 | 1u << 25, c.zero_mask = 1 << 6;
    window_make(32, 24);
    snd_start_answer = 0;
    for (int pass = 0; pass < 2; pass++) {
        pool_used = 0;
        stream_make();
        snd_buf_null = pass;
        if (begin(&c, 0, 1)) goto out;
        done(op_i(0x6370e0));
        static const int due[] = {0, 1, 1, 2, 4, 5, 7, 12, 13, 15, 24, 27, 29, 29};
        for (unsigned k = 0; k < sizeof due / sizeof *due; k++) {
            snd_due = due[k];
            done(op_i(0x637d70));
            done(op_a(0x637910, 0));
            done(op_i(0x637d70));
        }
        stream_free();
        // An empty queue with one frame due, and a key far past the frames read.
        pool_used = 0;
        stream_make();
        if (begin(&c, 0, 1)) goto out;
        ((void_fn)fn(0x63e590))(OBJ + 0xa5c);
        ((arg_fn)fn(0x63e540))(OBJ + 0xa5c, 0x28);
        snd_due = 1, OSET(0x1004, 0), done(op_i(0x637d70));
        snd_due = 20, done(op_i(0x637d70));
        snd_due = 22, done(op_i(0x637d70));
        stream_free();
    }
    snd_buf_null = 0;
    // A key frame nearer than the frame due, and none at all after it.
    static const uint32_t masks[] = {1u << 0, 1u << 0 | 1u << 6 | 1u << 7, 1u << 0 | 1u << 28};
    static const int targets[] = {3, 6, 9, 26};
    for (unsigned m = 0; m < 3; m++)
        for (unsigned t = 0; t < 4; t++) {
            c.key_mask = masks[m];
            pool_used = 0;
            stream_make();
            if (begin(&c, 0, 1)) goto out;
            done(op_i(0x6370e0));
            snd_due = targets[t];
            done(op_i(0x637d70));
            stream_free();
        }
out:
    snd_buf_null = 0;
}

static void v_decode(void) {
    struct cfg c = base_cfg();
    c.no_audio = 1, c.streams = 1, c.frames = 8, c.zero_mask = 1 << 2;
    static const uint32_t flags[] = {0, 2, 4, 6};
    window_make(40, 30);
    for (int k = 0; k < 4; k++) {
        pool_used = 0;
        stream_make();
        build(&c);
        note((uint32_t)op_start(0x6368d0, 7, k & 1 ? -2 : 200, 1, flags[k]));
        done(op_open());
        done(op_a(0x637910, 0));  // the queue is empty
        done(op_i(0x6370e0));
        done(op_a(0x637910, 0));  // a frame is drawn already
        for (int i = 0; i < 10; i++) {
            OSET(0x4ac, OW(0x4ac) & ~0x1000u);
            done(op_a(0x637910, i & 1));
        }
        stream_free();
    }
    // The codec refusing, no codec, no data, the skip flag and the last frame.
    pool_used = 0;
    stream_make();
    begin(&c, 2, 1);
    done(op_i(0x6370e0));
    OSET(0x4ac, OW(0x4ac) & ~0x1000u);
    ic_fail_msg = 0x403e, ic_fail_count = 0, ic_fail_nth = 1;
    done(op_a(0x637910, 0));
    ic_fail_msg = 0;
    uint32_t hic = OW(0x4dc);
    OSET(0x4dc, 0), done(op_a(0x637910, 0)), OSET(0x4dc, hic);
    uint32_t *head = (uint32_t *)(uintptr_t)OW(0xa5c);
    if (head) {
        uint32_t data = head[2], flag = head[1];
        head[2] = 0, head[1] = 0;
        done(op_a(0x637910, 0));
        head[1] = 1;
        done(op_a(0x637910, 0));
        head = (uint32_t *)(uintptr_t)OW(0xa5c);
        (void)data, (void)flag;
    }
    OSET(0x4ac, OW(0x4ac) & ~0x1000u);
    head = (uint32_t *)(uintptr_t)OW(0xa5c);
    if (head) OSET(0xff8, head[0] + 1);
    OSET(0x4ac, OW(0x4ac) | 0x8000);
    done(op_a(0x637910, 0));
    done(op_i(0x637d70));
    stream_free();
    // Showing with the skip flag, and the last frame shown.
    pool_used = 0;
    stream_make();
    begin(&c, 4, 1);
    OSET(0x4ac, OW(0x4ac) | 0x8010);
    OSET(0xff4, 1), done(op_i(0x637d70));
    OSET(0xff4, 0), OSET(0x1004, OW(0xff8) - 1), done(op_i(0x637d70));
    stream_free();
}

static void v_read(void) {
    struct cfg c = base_cfg();
    c.frames = 6, c.rec = 1, c.junk = 1, c.zero_mask = 1 << 3, c.big_frame = 0x18000;
    window_make(32, 24);
    for (int k = 0; k < 9; k++) {
        pool_used = 0;
        allocs = 0;
        stream_make();
        snd_buf_null = k == 8;
        if (begin(&c, 0, 1)) { stream_free(); continue; }
        switch (k) {
        case 0: read_cap = 0x3000; break;
        case 1: break;
        case 2: reads_until_zero = 3; break;
        case 3: ((arg_fn)fn(0x63e540))(OBJ + 0xa5c, 2); break;
        case 4: fail_alloc_at = allocs + 1; break;
        case 5: read_cap = 0x10; break;
        case 6: mmio_calls = 0, mmio_fail_at = 1; break;
        case 7: mmio_calls = 0, mmio_fail_at = 3; break;
        }
        for (int i = 0; i < 9; i++) done(op_i(0x637c30));
        read_cap = 0, reads_until_zero = 0, fail_alloc_at = 0, mmio_fail_at = 0;
        stream_free();
    }
    // A queue full at forty, the advance without a file, and an audio chunk read short.
    c = base_cfg();
    c.frames = 50;
    pool_used = 0;
    stream_make();
    if (!begin(&c, 0, 1)) {
        done(op_i(0x6370e0));
        done(op_i(0x637c30));
        uint32_t h = OW(0x4b0);
        OSET(0x4b0, 0);
        done(op_i(0x6373a0)), done(op_i(0x637530)), done(op_i(0x6370e0));
        OSET(0x4b0, h);
    }
    stream_free();
    pool_used = 0;
    stream_make();
    if (!begin(&c, 0, 1)) {
        read_cap = 0x20;
        done(op_i(0x6373a0));
        read_cap = 0;
        done(op_i(0x6373a0));
        done(op_i(0x637530));  // the codec set up again
    }
    stream_free();
}

static void v_seek(void) {
    struct cfg c = base_cfg();
    c.no_audio = 1, c.streams = 1, c.frames = 12, c.key_mask = 1u << 0 | 1u << 3 | 1u << 7 | 1u << 11;
    window_make(32, 24);
    pool_used = 0;
    stream_make();
    if (!begin(&c, 0, 1)) {
        static const int to[] = {-1, 0, 1, 3, 5, 3, 9, 11, 12, 4, 8};
        for (unsigned k = 0; k < sizeof to / sizeof *to; k++) done(op_a(0x6371d0, to[k]));
        for (int k = 1; k <= 4; k++) {
            mmio_calls = 0, mmio_fail_at = k;
            done(op_a(0x6371d0, 8));
            mmio_fail_at = 0;
        }
        uint32_t h = OW(0x4b0);
        OSET(0x4b0, 0), done(op_a(0x6371d0, 5)), done(op_i(0x637300)), OSET(0x4b0, h);
        done(op_i(0x637300));
        OSET(0x4ac, OW(0x4ac) & ~1u);
        done(op_a(0x6371d0, 5));
        OSET(0x4ac, OW(0x4ac) | 1);
    }
    stream_free();
}

static void v_keys(void) {
    static const uint32_t masks[] = {0, 1, 0x249, 0x800, 0x7ff, 0xfff};
    window_make(32, 24);
    for (unsigned m = 0; m < sizeof masks / sizeof *masks; m++) {
        struct cfg c = base_cfg();
        c.frames = 12, c.key_mask = masks[m];
        c.audio = m & 1;
        pool_used = 0;
        stream_make();
        if (!begin(&c, 0, 1)) {
            for (int f = -2; f <= 14; f++) {
                OSET(0x100c, 0);
                int r = op_a(0x638090, f);
                note((uint32_t)r), note(OW(0x100c) ? OW(0x100c) - OW(0x1008) : 0xffffffff);
                OSET(0x100c, 0);
                r = op_a(0x638130, f);
                note((uint32_t)r), note(OW(0x100c) ? OW(0x100c) - OW(0x1008) : 0xffffffff);
            }
            uint32_t h = OW(0x4b0), p = OW(0x1008);
            OSET(0x4b0, 0), done(op_a(0x638090, 3)), done(op_a(0x638130, 3)), OSET(0x4b0, h);
            OSET(0x1008, 0), done(op_a(0x638090, 3)), done(op_a(0x638130, 3)), OSET(0x1008, p);
        }
        stream_free();
    }
}

static void v_show_resize(void) {
    struct cfg c = base_cfg();
    c.no_audio = 1, c.streams = 1, c.frames = 6, c.zero_mask = 1 << 2;
    window_make(32, 24);
    pool_used = 0;
    stream_make();
    if (!begin(&c, 0, 1)) {
        due_at(0);
        done(op_aa(0x637070, 3, 4));
        ((void_fn)fn(0x63e590))(OBJ + 0xa5c);
        ((arg_fn)fn(0x63e540))(OBJ + 0xa5c, 0x28);
        OSET(0x4ac, OW(0x4ac) & ~0x1000u);
        due_at(1);
        done(op_aa(0x637070, 8, 9));
        due_at(2);
        OSET(0x4ac, OW(0x4ac) | 0x1000);
        done(op_aa(0x637070, 10, 11));
        OSET(0x4ac, OW(0x4ac) | 0x10);
        for (int i = 0; i < 8; i++) {
            OSET(0x4ac, OW(0x4ac) & ~0x1000u);
            done(op_aa(0x637070, i, i));
        }
        // Empty queue with everything read: the loop stops.
        ((void_fn)fn(0x63e590))(OBJ + 0xa5c);
        ((arg_fn)fn(0x63e540))(OBJ + 0xa5c, 0x28);
        OSET(0x4ac, OW(0x4ac) & ~0x1000u);
        OSET(0x1000, OW(0xff8));
        done(op_aa(0x637070, 1, 2));
        done(op_aa(0x637310, 7, 9));
        window_free(), window_make(50, 20);
        done(op_aa(0x637310, 7, 9));
        uint32_t wb = OW(0x101c);
        OSET(0x101c, 0), done(op_aa(0x637310, 7, 9)), OSET(0x101c, wb);
        uint32_t w = OW(0x1018);
        OSET(0x1018, 0);
        done(op_aa(0x637310, 17, 19));
        done(op_aa(0x637310, -1, 19));
        OSET(0x1018, w);
    }
    stream_free();
}

static uint32_t vp_state[16];

int scene_vp_life(int v, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    if (v < 0 || v >= 13) return -1;
    static uint32_t saved_list[0x50 / 4];
    me = pthread_self();
    real_time = (uint32_t(STD *)(void))(uintptr_t)*w32(0x669368);
    h_ = 2166136261u;
    memcpy(saved_list, game_at(0x9be640), sizeof saved_list);
    memset(game_at(0x9be640), 0, sizeof saved_list);
    *w32(0x9be668) = 2, *w32(0x9be66c) = 3, *w32(0x9be670) = 20, *w32(0x9be674) = 16;
    pool_used = 0, allocs = 0, fail_alloc_at = 0, mmio_calls = 0, mmio_fail_at = 0, open_err = 0, read_cap = 0;
    reads_until_zero = 0, ic_opens = 0, ic_open_fail = 0, ic_fail_msg = 0, ic_fail_nth = 1, ic_fail_count = 0;
    snd_start_answer = 0, snd_buf_null = 0, snd_due = 0, clock_now = 1000, clock_step = 5, win_built = 0;
    memset(pool, 0xc5, sizeof pool);
    vt[0x20 / 4] = (void *)v_stop, vt[0x38 / 4] = (void *)v_unload, vt[0x84 / 4] = (void *)v_start;
    vt[0x88 / 4] = (void *)v_play, vt[0x8c / 4] = (void *)v_alloc, vt[0x90 / 4] = (void *)v_submit;
    vt[0x94 / 4] = (void *)v_due;

    struct swap sw[16];
    int ns = 0;
    swap_on(&sw[ns++], 0x669374, (void *)m_open);
    swap_on(&sw[ns++], 0x669378, (void *)m_close);
    swap_on(&sw[ns++], 0x66938c, (void *)m_descend);
    swap_on(&sw[ns++], 0x669388, (void *)m_ascend);
    swap_on(&sw[ns++], 0x66936c, (void *)m_read);
    swap_on(&sw[ns++], 0x669364, (void *)m_seek);
    swap_on(&sw[ns++], 0x669370, (void *)m_set_buffer);
    swap_on(&sw[ns++], 0x669258, (void *)m_ic_open);
    swap_on(&sw[ns++], 0x66925c, (void *)m_ic_send);
    swap_on(&sw[ns++], 0x669260, (void *)m_ic_close);
    swap_on(&sw[ns++], 0x669054, (void *)m_bitblt);
    swap_on(&sw[ns++], 0x669368, (void *)m_time);
    struct patch pt[8];
    int np = 0;
    patch_on(&pt[np++], 0x626230, (void *)m_log_reset);
    patch_on(&pt[np++], 0x626250, (void *)m_log5);
    patch_on(&pt[np++], 0x6262f0, (void *)m_log4);
    patch_on(&pt[np++], 0x5fe460, (void *)m_pal_set);
    patch_on(&pt[np++], 0x5ec690, (void *)m_get_dc);
    patch_on(&pt[np++], 0x5ec6f0, (void *)m_release_dc);
    patch_on(&pt[np++], 0x5d4510, (void *)m_mem_get);
    patch_on(&pt[np++], 0x644ef2, (void *)m_free);

    switch (v) {
    case 0: v_lifetime(); break;
    case 1: v_list(); break;
    case 2: v_starting(); break;
    case 3: v_open_errors(); break;
    case 4: v_open_calls(); break;
    case 5: v_open_structure(); break;
    case 6: v_open_flags(); break;
    case 7: v_clock_play(); break;
    case 8: v_sound_play(); break;
    case 9: v_decode(); break;
    case 10: v_read(); break;
    case 11: v_seek(); v_keys(); break;
    case 12: v_show_resize(); break;
    }
    window_free();

    while (np) patch_off(&pt[--np]);
    while (ns) swap_off(&sw[--ns]);
    memcpy(game_at(0x9be640), saved_list, sizeof saved_list);
    vp_state[v] = h_;
    for (int i = 0; i < 16; i++) fprintf(stderr, "chiron: vp slot %d %08x\n", i, vp_state[i]);
    scene_live_state("vp", vp_state, sizeof vp_state);
    return 0;
}
