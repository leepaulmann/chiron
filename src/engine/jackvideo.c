// The Jackal library's AVI video player (0x636300..0x6381ef), reimplemented from terranx.exe 2.0's disassembly (neither
// OpenSMACX nor Thinker has it). It is dead code: the stream class's constructor (0x636400) has no caller, call or
// pointer, and the only code that puts a stream in the list is reached from the stream itself, so the list's count stays
// 0 and the task loop's call of the player's step (0x636300) returns at once. It plays an AVI file through WINMM's mmio
// calls and a Video for Windows codec ('vidc'), decoding into a Buffer of its own and copying that to the game window;
// the sound of the file goes to a sound object. Chunks of the video stream wait in a queue (jackdd.c, 0x63e520..).
//
// The stream object (0x1038 bytes, built on the sound engine's voice class, 0x4c8620, whose vtable 0x66e790 it keeps):
//   +0x000  the sound base: +0x3c its soundx object; virtual slots used: 0x20 stop, 0x38 unload, 0x84 start (the audio
//           and video stream headers, the audio format, 0), 0x88 play (the current frame), 0x8c a sound buffer of so
//           many bytes (answers a structure with the data at +0x18 and the end at +0x20), 0x90 submit it, 0x94 the
//           frame the sound is at
//   +0x054  a Palette
//   +0x4a8  a word only ever cleared
//   +0x4ac  flags: 1 no sound (the clock is timeGetTime), 2 draw over the window's pixels, 4 double size, 8 (like 4,
//           chooses the codec's palette set-up), 0x10 paused, 0x20 (start sets 4; the codec state is told), 0x1000 a
//           frame is decoded and not yet shown, 0x8000 playing
//   +0x4b0  the mmio handle      +0x4b4 the 'movi' list's MMCKINFO      +0x4c8 the current chunk's MMCKINFO
//   +0x4dc  the codec (HIC)      +0x4e0 the MainAVIHeader (0x38: streams +0x18, width +0x20, height +0x24)
//   +0x518  the video stream header (0x40: handler +4, scale +0x14, rate +0x18, length +0x20)
//   +0x558  the audio stream header   +0x598 the video chunk id ('NNdc')   +0x59c the audio chunk id ('NNwb')
//   +0x5a0  the video format (0x428: BITMAPINFOHEADER and colours)         +0x9c8 the sound format (0x12)
//   +0x9dc  a codec state block for 'IV41' (0x54; +0x3c the game's crop rectangle)
//   +0xa30  a codec state block (0x2c)        +0xa5c the chunk queue (head, tail, count, most)
//   +0xa6c  the frame Buffer (0x588)          +0xff4 the queued frame's flags (1: skip it)
//   +0xff8  the number of frames   +0xffc when playing began   +0x1000 frames read   +0x1004 the frame shown
//   +0x1008 the index ('idx1' entries of 16 bytes)   +0x100c an entry of it    +0x1010, +0x1014 cleared
//   +0x1018 the window (a GraphicWin)   +0x101c its Buffer (+0x444)   +0x1020, +0x1024 where to draw
//   +0x1028 the rectangle last drawn (left, top, right, bottom)
// Game words: the list of streams 0x9be640 (ten slots) and its count 0x9be68c; the crop rectangle 0x9be668 (left, top,
// width, height); the union of the drawn rectangles 0x9be678; the text addresses the logger is handed.
//
// Quirks kept: starting a stream accepts a count of ten, writing the eleventh slot (the crop rectangle's left); the
// close leaves slot 9 as it was when it shifts the list; the key-frame search before frame 0 answers -1; the index
// search for the first video chunk runs to sixteen times the index's size; the avih chunk is read at its own size, into
// the video header behind it if it is longer; a queued frame whose read came short stays queued; a failed decode returns
// with the Buffer still locked; the frame is copied to the window from the window's own coordinates in the Buffer.
//
// Differences from the original that can't be seen: the constructor's and destructor's exception frames are not
// reproduced; the register kept in eax by functions without an answer is not reproduced (stop's is).
//
// Checks. None of this runs in a game, so each function is a UI_HOOK checked by `host vp_life V` (jackvideo_life.c,
// jackvideo.scene): the mmio, codec, blit and time imports and the sound base's virtual slots are recorders serving an
// AVI made in memory.
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "../ui/ui.h"

#define STD __attribute__((stdcall))

enum {
    STREAMS = 0x9be640, STREAM_COUNT = 0x9be68c, CROP = 0x9be668, DIRTY = 0x9be678, PALETTE = 0x9b8180,
    TEXT_ADVANCE_1 = 0x9be690, TEXT_ADVANCE_NOMMIO = 0x9be694, TEXT_ADVANCE_2 = 0x9be698,
    IMP_BITBLT = 0x669054, IMP_UNION_RECT = 0x669328, IMP_SEEK = 0x669364, IMP_TIME = 0x669368, IMP_READ = 0x66936c,
    IMP_SET_BUFFER = 0x669370, IMP_OPEN = 0x669374, IMP_CLOSE = 0x669378, IMP_ASCEND = 0x669388,
    IMP_DESCEND = 0x66938c,
    FN_IC_CLOSE = 0x644dc0, FN_IC_SEND = 0x644dc6, FN_IC_OPEN = 0x644dcc,
    FN_SOUND_CTOR = 0x4c8620, FN_SOUND_DTOR = 0x4c86d0, FN_PAL_CTOR = 0x5fe2a0, FN_PAL_DTOR = 0x5fe2e0,
    FN_PAL_CLOSE = 0x5fe500, FN_PAL_INIT = 0x5fe330, FN_PAL_SET_RGB = 0x5fe5c0, FN_PAL_SET = 0x5fe460,
    FN_JQ_CTOR = 0x63e520, FN_JQ_INIT = 0x63e540, FN_JQ_CLOSE = 0x63e590, FN_JQ_PUT_OUT = 0x63e6e0,
    FN_JQ_PEEK = 0x63e7f0, FN_JQ_DROP = 0x63e820,
    FN_BUF_CTOR = 0x5d7210, FN_BUF_DTOR = 0x5d7410, FN_BUF_CLOSE = 0x5d7470, FN_BUF_INIT = 0x5d7670,
    FN_BUF_PALETTE = 0x5de8f0, FN_BUF_COPY_WHOLE = 0x5d95b0, FN_BUF_COPY = 0x5dff00, FN_BUF_LOCK = 0x5e3373,
    FN_BUF_GET_DC = 0x5e3503, FN_BUF_RELEASE_DC = 0x5e3563, FN_WIN_GET_DC = 0x5ec690,
    FN_WIN_RELEASE_DC = 0x5ec6f0, FN_LOG_RESET = 0x626230, FN_LOG5 = 0x626250, FN_LOG4 = 0x6262f0,
    FN_MEM_GET = 0x5d4510, FN_FREE = 0x644ef2,
    FN_CLOSE_STREAM = 0x6365b0,
    MMIO_FINDCHUNK = 0x10, MMIO_FINDRIFF = 0x20, MMIO_FINDLIST = 0x40,
    ICM_SET_PALETTE = 0x401d, ICM_GET_PALETTE = 0x401e, ICM_END = 0x400e, ICM_BEGIN_EX = 0x403c, ICM_EX = 0x403e,
    ICM_SETSTATE = 0x5001,
};

static uint32_t *w32(uint32_t addr) { return (uint32_t *)game_at(addr); }
static void *imp(uint32_t slot) { return (void *)(uintptr_t)*w32(slot); }
static void *fn(uint32_t addr) { return (void *)(uintptr_t)game_va(addr); }
#define TXT(addr) ((const char *)game_at(addr))

struct mmck {
    uint32_t ckid, cksize, fccType, data_offset, flags;
};
struct jvq {
    void *head, *tail;
    int32_t count, max;
};
struct jv {
    void **vt;
    uint8_t base[0x50];       // 0x004
    uint8_t palette[0x454];   // 0x054
    uint32_t w4a8;            // 0x4a8
    uint32_t flags;           // 0x4ac
    void *hmmio;              // 0x4b0
    struct mmck movi;         // 0x4b4
    struct mmck ck;           // 0x4c8
    void *hic;                // 0x4dc
    uint32_t avih[14];        // 0x4e0
    uint32_t vstrh[16];       // 0x518
    uint32_t astrh[16];       // 0x558
    uint32_t vid_id;          // 0x598
    uint32_t aud_id;          // 0x59c
    uint8_t vfmt[0x428];      // 0x5a0
    uint8_t afmt[0x14];       // 0x9c8
    uint32_t iv_state[0x15];  // 0x9dc
    uint32_t state[11];       // 0xa30
    struct jvq q;             // 0xa5c
    uint8_t buf[0x588];       // 0xa6c
    uint32_t skip;            // 0xff4
    int32_t total;            // 0xff8
    uint32_t start;           // 0xffc
    int32_t nread;            // 0x1000
    int32_t frame;            // 0x1004
    uint8_t *idx;             // 0x1008
    uint8_t *idx_at;          // 0x100c
    uint32_t w1010, w1014;    // 0x1010
    uint8_t *win;             // 0x1018
    uint8_t *winbuf;          // 0x101c
    int32_t x, y;             // 0x1020
    int32_t rect[4];          // 0x1028
};
_Static_assert(offsetof(struct jv, flags) == 0x4ac, "jv flags");
_Static_assert(offsetof(struct jv, vfmt) == 0x5a0, "jv vfmt");
_Static_assert(offsetof(struct jv, q) == 0xa5c, "jv queue");
_Static_assert(offsetof(struct jv, buf) == 0xa6c, "jv buffer");
_Static_assert(offsetof(struct jv, rect) == 0x1028, "jv rect");
_Static_assert(sizeof(struct jv) == 0x1038, "jv");

#define F_NOSOUND 1u
#define F_OVER 2u
#define F_DOUBLE 4u
#define F_PAUSED 0x10u
#define F_DRAWN 0x1000u
#define F_PLAYING 0x8000u

// The Buffer's words the player reads: its width and (negated) height.
static int32_t buf_field(struct jv *s, int off) { return *(int32_t *)(s->buf + off); }

static uint32_t now(void) { return ((uint32_t(STD *)(void))imp(IMP_TIME))(); }
static void log5(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) {
    ((void (*)(const char *, const char *, uint32_t, uint32_t, uint32_t))fn(FN_LOG5))(TXT(a), TXT(b), c, d, e);
}

// Virtual calls on the stream (its vtable is the sound base's).
#define VT(type, s, slot) ((type)((s)->vt[(slot) / 4]))

static int mmio_descend(void *h, struct mmck *ck, const struct mmck *parent, uint32_t flags) {
    return ((int(STD *)(void *, struct mmck *, const struct mmck *, uint32_t))imp(IMP_DESCEND))(h, ck, parent, flags);
}
static int mmio_ascend(void *h, struct mmck *ck) {
    return ((int(STD *)(void *, struct mmck *, uint32_t))imp(IMP_ASCEND))(h, ck, 0);
}
static int32_t mmio_read(void *h, void *to, uint32_t n) {
    return ((int32_t(STD *)(void *, void *, uint32_t))imp(IMP_READ))(h, to, n);
}
static int32_t mmio_seek(void *h, uint32_t off) {
    return ((int32_t(STD *)(void *, uint32_t, int))imp(IMP_SEEK))(h, off, 0);
}
static int ic_send(void *hic, uint32_t msg, const void *a, const void *b) {
    return ((int(STD *)(void *, uint32_t, const void *, const void *))fn(FN_IC_SEND))(hic, msg, a, b);
}
static void ic_send_size(void *hic, uint32_t msg, const void *a, uint32_t n) {
    ((int(STD *)(void *, uint32_t, const void *, uint32_t))fn(FN_IC_SEND))(hic, msg, a, n);
}
static void ic_end_close(struct jv *s) {
    ((int(STD *)(void *, uint32_t, uint32_t, uint32_t))fn(FN_IC_SEND))(s->hic, ICM_END, 0, 0);
    ((int(STD *)(void *))fn(FN_IC_CLOSE))(s->hic);
}

static void jq_init_q(struct jv *s) { ((void(UI_THIS *)(void *, int))fn(FN_JQ_INIT))(&s->q, 0x28); }
static void jq_close_q(struct jv *s) { ((void(UI_THIS *)(void *))fn(FN_JQ_CLOSE))(&s->q); }
static void jq_drop_q(struct jv *s) { ((void(UI_THIS *)(void *))fn(FN_JQ_DROP))(&s->q); }
static uint8_t *jq_peek_q(struct jv *s, int32_t *a, uint32_t *b) {
    return ((uint8_t * (UI_THIS *)(void *, int32_t *, uint32_t *)) fn(FN_JQ_PEEK))(&s->q, a, b);
}
static int jq_put_out_q(struct jv *s, uint8_t **out, uint32_t size, uint32_t a, uint32_t b) {
    return ((int(UI_THIS *)(void *, uint8_t **, uint32_t, uint32_t, uint32_t))fn(FN_JQ_PUT_OUT))(&s->q, out, size, a, b);
}

static int buf_init(struct jv *s, int w, int h) {
    return ((int(UI_THIS *)(void *, int, int, int, int))fn(FN_BUF_INIT))(s->buf, w, h, 0, 0);
}
static void buf_palette(void *buf, void *pal) { ((int(UI_THIS *)(void *, void *))fn(FN_BUF_PALETTE))(buf, pal); }
static void buf_close(struct jv *s) { ((void(UI_THIS *)(void *))fn(FN_BUF_CLOSE))(s->buf); }

int UI_THIS jv_open(struct jv *s, const char *path, int unused);
static int UI_THIS jv_advance(struct jv *s);
static int UI_THIS jv_setup(struct jv *s);
static int UI_THIS jv_decode(struct jv *s, int skip);
static int UI_THIS jv_read(struct jv *s);
static int UI_THIS jv_show(struct jv *s);
static int UI_THIS jv_key_before(struct jv *s, int frame);
static int UI_THIS jv_key_after(struct jv *s, int frame);

// 0x6363f0
static uint32_t UI_THIS jv_playing(struct jv *s) { return s->flags & F_PLAYING; }

// 0x636400: the voice class, a Palette, the queue and the Buffer built, the logfile reset, and the words cleared (the
// headers and formats are left as they were).
static struct jv *UI_THIS jv_ctor(struct jv *s) {
    ((void *(UI_THIS *)(void *))fn(FN_SOUND_CTOR))(s);
    ((void *(UI_THIS *)(void *))fn(FN_PAL_CTOR))(s->palette);
    ((void *(UI_THIS *)(void *))fn(FN_JQ_CTOR))(&s->q);
    ((void *(UI_THIS *)(void *))fn(FN_BUF_CTOR))(s->buf);
    ((void (*)(void))fn(FN_LOG_RESET))();
    s->win = NULL, s->winbuf = NULL, s->x = 0, s->y = 0;
    s->w4a8 = 0, s->w1010 = 0, s->w1014 = 0, s->flags = 0, s->total = 0, s->nread = 0, s->frame = 0, s->hmmio = NULL;
    s->vid_id = 0, s->aud_id = 0, s->hic = NULL;
    memset(&s->ck, 0, sizeof s->ck);
    memset(&s->movi, 0, sizeof s->movi);
    memset(s->iv_state, 0, sizeof s->iv_state);
    memset(s->state, 0, sizeof s->state);
    s->idx = NULL, s->idx_at = NULL, s->skip = 0, s->start = 0;
    memset(s->rect, 0, sizeof s->rect);
    return s;
}

// 0x636530: answers what the sound base's destructor leaves.
static uint32_t UI_THIS jv_dtor(struct jv *s) {
    ((void(UI_THIS *)(void *))fn(FN_CLOSE_STREAM))(s);
    ((void(UI_THIS *)(void *))fn(FN_BUF_DTOR))(s->buf);
    ((void(UI_THIS *)(void *))fn(FN_JQ_CLOSE))(&s->q);
    ((void(UI_THIS *)(void *))fn(FN_PAL_DTOR))(s->palette);
    return ((uint32_t(UI_THIS *)(void *))fn(FN_SOUND_DTOR))(s);
}

// The part of closing shared with the reset: the sound unloaded if there is one, then the Palette, index, codec and
// file.
static void jv_release(struct jv *s, int clear_flags) {
    uint32_t f = s->flags & ~F_PLAYING;
    s->flags = f;
    if (!(f & F_NOSOUND)) VT(void(UI_THIS *)(void *), s, 0x38)(s);
    if (clear_flags) s->flags = 0;
    ((void(UI_THIS *)(void *))fn(FN_PAL_CLOSE))(s->palette);
    if (s->idx) {
        ((void (*)(void *))fn(FN_FREE))(s->idx);
        s->idx = NULL, s->idx_at = NULL;
    }
    if (s->hic) {
        ic_end_close(s);
        s->hic = NULL;
    }
    if (s->hmmio) {
        ((int(STD *)(void *, uint32_t))imp(IMP_CLOSE))(s->hmmio, 0x10);
        s->hmmio = NULL;
    }
    s->nread = 0, s->frame = 0, s->total = 0, s->vid_id = 0, s->aud_id = 0;
    memset(&s->ck, 0, sizeof s->ck);
    memset(&s->movi, 0, sizeof s->movi);
    s->skip = 0, s->start = 0;
}

// 0x6365b0: out of the list, and everything let go.
static void UI_THIS jv_close(struct jv *s) {
    int i;
    for (i = 0; i < 10; i++)
        if (*w32(STREAMS + 4 * i) == (uint32_t)(uintptr_t)s) break;
    if (i < 10) {
        for (int k = i; k < 9; k++) *w32(STREAMS + 4 * k) = *w32(STREAMS + 4 * k + 4);
        int32_t n = (int32_t)*w32(STREAM_COUNT) - 1;
        *w32(STREAM_COUNT) = (uint32_t)n;
        if (n < 0) *w32(STREAM_COUNT) = 0;
    }
    s->w4a8 = 0, s->w1010 = 0, s->w1014 = 0;
    jq_close_q(s);
    jv_release(s, 1);
    s->win = NULL, s->winbuf = NULL, s->x = 0, s->y = 0;
    memset(s->rect, 0, sizeof s->rect);
    buf_close(s);
}

// 0x636740: what open does first: the file and codec let go, the stream kept in the list with its flags and window.
static void UI_THIS jv_reset(struct jv *s) {
    s->w4a8 = 0;
    jq_close_q(s);
    jv_release(s, 0);
    memset(s->rect, 0, sizeof s->rect);
    buf_close(s);
}

// 0x636850 and 0x6368d0: at (x, y) on the window with the flags; the second also keeps the window's Buffer. Answers
// 0x10 without a window, 1 with more than ten streams listed.
static int jv_list(struct jv *s, int x, int y, uint8_t *win, uint32_t flags, int with_buffer) {
    if (!win) return 0x10;
    jv_close(s);
    s->x = x;
    flags &= ~F_PLAYING;
    s->win = win;
    if (with_buffer) s->winbuf = win + 0x444;
    s->y = y;
    s->flags = flags;
    if (flags & 0x20) s->flags = flags | F_DOUBLE;
    int32_t n = (int32_t)*w32(STREAM_COUNT);
    if (n > 10) return 1;
    *w32(STREAMS + 4 * (uint32_t)n) = (uint32_t)(uintptr_t)s;
    *w32(STREAM_COUNT) = (uint32_t)(n + 1);
    return 0;
}
static int UI_THIS jv_start(struct jv *s, int x, int y, uint8_t *win, uint32_t flags) {
    return jv_list(s, x, y, win, flags, 0);
}
static int UI_THIS jv_start_over(struct jv *s, int x, int y, uint8_t *win, uint32_t flags) {
    return jv_list(s, x, y, win, flags, 1);
}

// The chunk id of stream i with the two letters after the number.
static uint32_t chunk_id(int i, uint32_t letters) {
    int n = i & 0xf;
    uint8_t lo = (uint8_t)(n > 9 ? n + 0x37 : n + 0x30);
    uint8_t hi = (uint8_t)((i & 0xf0) > 0x90 ? ((i >> 4) & 0xf) + 0x37 : ((i >> 4) & 0xf) + 0x30);
    return (uint32_t)(lo << 8 | hi) | letters;
}

// 0x636960: opens the AVI file, reads its headers and index, opens the codec and reads up to the first frame. Answers
// 0, 0x10 (no name), 6 or 3 or 1 (the file), 4 (no memory) or the error of a later step.
int UI_THIS jv_open(struct jv *s, const char *path, int unused) {
    if (!path) return 0x10;
    int result = 1;
    jv_reset(s);
    uint32_t info[0x48 / 4];
    memset(info, 0, sizeof info);
    s->hmmio = ((void *(STD *)(const char *, void *, uint32_t))imp(IMP_OPEN))(path, info, 0);
    if (!s->hmmio) {
        switch (info[3] - 0x10b) {
        case 0: return 6;
        case 5: return 3;
        default: return 1;
        }
    }
    struct mmck ck;
    ck.fccType = 0x20495641;  // 'AVI '
    if (mmio_descend(s->hmmio, &ck, NULL, MMIO_FINDRIFF)) goto fail;
    ck.fccType = 0x6c726468;  // 'hdrl'
    if (mmio_descend(s->hmmio, &ck, NULL, MMIO_FINDLIST)) goto fail;
    ck.ckid = 0x68697661;  // 'avih'
    if (mmio_descend(s->hmmio, &ck, NULL, MMIO_FINDCHUNK)) goto fail;
    if (ck.cksize < 0x38) goto fail;
    memset(s->avih, 0, sizeof s->avih);
    if ((uint32_t)mmio_read(s->hmmio, s->avih, ck.cksize) != ck.cksize) goto fail;
    if (mmio_ascend(s->hmmio, &ck)) goto fail;
    if (s->avih[6] > 2) goto fail;
    for (int i = 0; i < (int32_t)s->avih[6]; i++) {
        uint32_t strh[16];
        ck.fccType = 0x6c727473;  // 'strl'
        if (mmio_descend(s->hmmio, &ck, NULL, MMIO_FINDLIST)) goto fail;
        ck.ckid = 0x68727473;  // 'strh'
        if (mmio_descend(s->hmmio, &ck, NULL, MMIO_FINDCHUNK)) goto fail;
        if (ck.cksize > 0x40) goto fail;
        memset(strh, 0, sizeof strh);
        if ((uint32_t)mmio_read(s->hmmio, strh, ck.cksize) != ck.cksize) goto fail;
        if (mmio_ascend(s->hmmio, &ck)) goto fail;
        uint32_t type = strh[0];
        if (type == 0x73646976) {  // 'vids'
            memcpy(s->vstrh, strh, sizeof strh);
            s->vid_id = chunk_id(i, 0x63640000);
        } else if (type == 0x73647561) {  // 'auds'
            memcpy(s->astrh, strh, sizeof strh);
            s->aud_id = chunk_id(i, 0x62770000);
        }
        ck.ckid = 0x66727473;  // 'strf'
        if (mmio_descend(s->hmmio, &ck, NULL, MMIO_FINDCHUNK)) goto fail;
        if (strh[0] == 0x73646976) {
            if (ck.cksize > 0x428) goto fail;
            memset(s->vfmt, 0, sizeof s->vfmt);
            if ((uint32_t)mmio_read(s->hmmio, s->vfmt, ck.cksize) != ck.cksize) goto fail;
        } else if (strh[0] == 0x73647561) {
            if (ck.cksize > 0x12) goto fail;
            memset(s->afmt, 0, 0x12);
            if ((uint32_t)mmio_read(s->hmmio, s->afmt, ck.cksize) != ck.cksize) goto fail;
        }
        if (mmio_ascend(s->hmmio, &ck)) goto fail;
    }
    if (!(s->flags & F_NOSOUND)) {
        if (s->aud_id) {
            int r = VT(int(UI_THIS *)(void *, void *, void *, void *, int), s, 0x84)(s, s->astrh, s->vstrh, s->afmt, 0);
            if (!r)
                s->flags &= ~F_NOSOUND;
            else
                s->flags |= F_NOSOUND;
        } else
            s->flags |= F_NOSOUND;
    }
    if (((int(STD *)(void *, char *, int32_t, uint32_t))imp(IMP_SET_BUFFER))(s->hmmio, NULL, 0x7d000, 0)) goto fail;
    s->movi.fccType = 0x69766f6d;  // 'movi'
    if (mmio_descend(s->hmmio, &s->movi, NULL, MMIO_FINDLIST)) goto fail;
    ck.ckid = 0x31786469;  // 'idx1'
    if (mmio_descend(s->hmmio, &ck, NULL, MMIO_FINDCHUNK)) goto fail;
    s->idx = ((void *(*)(uint32_t))fn(FN_MEM_GET))(ck.cksize);
    if (!s->idx) {
        result = 4;
        jv_close(s);
        return result;
    }
    if ((uint32_t)mmio_read(s->hmmio, s->idx, ck.cksize) != ck.cksize) goto fail;
    {
        uint8_t *p = s->idx, *end = p + ck.cksize * 16;
        s->idx_at = p;
        if (p < end) {
            do {
                if (*(uint16_t *)s->idx_at == (uint16_t)s->vid_id) break;
                s->idx_at += 16;
            } while (s->idx_at < end);
        }
        s->vid_id = *(uint32_t *)s->idx_at;
    }
    if (mmio_seek(s->hmmio, s->movi.data_offset + 4) == -1) goto fail;
    jq_init_q(s);
    result = jv_advance(s);
    if (result) goto fail;
    {
        uint8_t *win = s->win;
        int w = (int32_t)s->avih[8], h = (int32_t)s->avih[9];
        s->nread = 0, s->frame = 0;
        if (win) {
            const int32_t *r = (const int32_t *)(win + 0x13c);
            w = r[2] - r[0], h = r[3] - r[1];
        }
        int e = buf_init(s, w, h);
        if (e) {
            jv_close(s);
            return e;
        }
        if (s->win) buf_palette(s->buf, (void *)(uintptr_t)*w32(PALETTE));
        if (s->winbuf)
            ((int(UI_THIS *)(void *, void *, int, int, int, int))fn(FN_BUF_COPY_WHOLE))(s->winbuf, s->buf, 0, 0, w, h);
    }
    result = jv_setup(s);
    if (result) goto fail;
    s->total = (int32_t)s->vstrh[8];
    return 0;
fail:
    jv_close(s);
    return result;
}

// 0x636fc0: the step of one stream (what the step of every stream does for each).
static void jv_step_one(struct jv *s) {
    if (!(s->flags & F_PLAYING)) return;
    if (!(s->flags & F_PAUSED)) {
        if (jv_show(s)) return;
        log5(0x69887c, 0x698870, now(), 0, 0);
        if (!(s->flags & F_PAUSED)) {
            jv_show(s);
            if (jv_decode(s, 0)) return;
        }
    }
    log5(0x6988a0, 0x698894, now(), 0, 0);
    if (!(s->flags & F_PAUSED) && jv_show(s))
        while (jv_decode(s, 0) && jv_show(s)) {
        }
    jv_read(s);
}
static void UI_THIS jv_step(struct jv *s) { jv_step_one(s); }

// 0x636300: the step of every listed stream; the task loop calls it on every pass.
static void UI_CDECL jv_do_video(void) {
    for (int i = 0; i < (int32_t)*w32(STREAM_COUNT); i++)
        jv_step_one((struct jv *)(uintptr_t)*w32(STREAMS + 4 * i));
}

// 0x637070: moved to (x, y), then decodes (reading until the file ends if the queue is empty) and shows. Answers the
// frame shown.
static int UI_THIS jv_show_at(struct jv *s, int x, int y) {
    s->x = x, s->y = y;
    if (!(s->flags & F_DRAWN)) {
        do {
            if (jv_decode(s, 0)) break;
            if (s->nread >= s->total) break;
            jv_read(s);
        } while (!(s->flags & F_DRAWN));
    }
    jv_show(s);
    return s->frame;
}

// 0x6370e0: fills the queue (one frame when paused) and starts the sound or the clock. Answers 7 without a file.
static int UI_THIS jv_play(struct jv *s) {
    if (!s->hmmio) return 7;
    if (s->flags & F_PAUSED) {
        jv_read(s);
    } else {
        if (jv_read(s))
            while (jv_read(s)) {
            }
        jv_decode(s, 0);
    }
    log5(0x698808, 0x6987fc, now(), 0, 0);
    if (!(s->flags & F_NOSOUND))
        VT(void(UI_THIS *)(void *, int), s, 0x88)(s, s->frame);
    else
        s->start = now();
    s->flags |= F_PLAYING;
    return 0;
}

// 0x637190
static int UI_THIS jv_stub(struct jv *s, int a, int b) { return 0; }

// 0x6371a0: answers the flags left.
static uint32_t UI_THIS jv_stop(struct jv *s) {
    if (!(s->flags & F_NOSOUND)) VT(void(UI_THIS *)(void *), s, 0x20)(s);
    s->flags &= ~F_PLAYING;
    return s->flags;
}

// 0x6371d0: to `frame`, from the key frame before it (only without sound). Answers 7 without a file, 1 for no key frame
// or a failed seek.
static int UI_THIS jv_seek(struct jv *s, int frame) {
    if (!s->hmmio) return 7;
    if (!(s->flags & F_NOSOUND)) return 0;
    int key = jv_key_before(s, frame);
    if (key < 0) return 1;
    if (mmio_seek(s->hmmio, *(uint32_t *)(s->idx_at + 8) + s->movi.data_offset) == -1) return 1;
    if (mmio_descend(s->hmmio, &s->ck, &s->movi, MMIO_FINDCHUNK)) return 1;
    jq_init_q(s);
    s->nread = key;
    int to = frame - 1;
    s->frame = 0;
    if (to > 0) {
        do {
            s->flags &= ~F_DRAWN;
            if (!jv_decode(s, 1)) jv_read(s);
        } while (s->frame < to);
    }
    s->flags &= ~F_DRAWN;
    if (!jv_decode(s, 0)) {
        jv_read(s);
        jv_decode(s, 0);
    }
    return 0;
}

// 0x637300: back to the start.
static int UI_THIS jv_rewind(struct jv *s) { return jv_seek(s, 0); }

// 0x637310: the Buffer at a new size (the window's, if there is one) with the window's pixels. Answers the set-up's
// error.
static int UI_THIS jv_resize(struct jv *s, int w, int h) {
    uint8_t *win = s->win;
    if (win) {
        const int32_t *r = (const int32_t *)(win + 0x13c);
        w = r[2] - r[0], h = r[3] - r[1];
    }
    int e = buf_init(s, w, h);
    if (e) return e;
    if (s->win) buf_palette(s->buf, (void *)(uintptr_t)*w32(PALETTE));
    if (s->winbuf)
        ((int(UI_THIS *)(void *, void *, int, int, int, int))fn(FN_BUF_COPY_WHOLE))(s->winbuf, s->buf, 0, 0, w, h);
    return 0;
}

// 0x6373a0: reads chunks of the 'movi' list up to the next video chunk, handing sound chunks to the sound. Answers 0
// there, 7 without a file, 1 at the end or for a failed read.
static int UI_THIS jv_advance(struct jv *s) {
    if (!s->hmmio) return 7;
    log5(0x698810, TEXT_ADVANCE_1, now(), 0, 0);
    if (s->ck.ckid && mmio_ascend(s->hmmio, &s->ck)) return 1;
    s->ck.ckid = 0;
    for (;;) {
        if (mmio_descend(s->hmmio, &s->ck, &s->movi, 0)) return 1;
        uint32_t id = s->ck.ckid;
        if (id == s->vid_id) break;
        if (id == s->aud_id) {
            uint32_t t = now();
            log5(0x69883c, 0x698828, t, s->ck.cksize, 0);
            uint8_t *p = VT(uint8_t * (UI_THIS *)(void *, uint32_t), s, 0x8c)(s, s->ck.cksize);
            if (p) {
                uint32_t n = s->ck.cksize;
                if ((uint32_t)mmio_read(s->hmmio, *(void **)(p + 0x18), n) != n) return 1;
                *(uint32_t *)(p + 0x20) = *(uint32_t *)(p + 0x18) + n;
                VT(void(UI_THIS *)(void *, void *), s, 0x90)(s, p);
            } else {
                log5(0x69884c, TEXT_ADVANCE_NOMMIO, 0, 0, 0);
            }
        }
        // A 'LIST' ('rec ') is gone into; any other chunk is left.
        if (s->ck.ckid != 0x5453494c && mmio_ascend(s->hmmio, &s->ck)) return 1;
    }
    s->nread++;
    log5(0x698858, TEXT_ADVANCE_2, now(), 0, 0);
    return 0;
}

// 0x637530: opens the codec, gives it the palette and state, and asks it to start decoding. Answers 1 if any step
// fails, 7 without a file.
static int UI_THIS jv_setup(struct jv *s) {
    if (!s->hmmio) return 7;
    if (s->hic) ic_end_close(s);
    s->hic = ((void *(STD *)(uint32_t, uint32_t, uint32_t))fn(FN_IC_OPEN))(0x63646976, s->vstrh[1], 2);  // 'vidc'
    if (!s->hic) return 1;
    uint8_t bmi[0x428];
    memcpy(bmi, s->buf + 0x7c, sizeof bmi);
    if (ic_send(s->hic, ICM_GET_PALETTE, s->vfmt, bmi)) return 1;
    if (!(s->flags & 0xc)) {
        // The Buffer's colours put into the codec's copy, with the Buffer's header.
        for (int i = 0; i < 0x100; i++) {
            const uint8_t *c = s->buf + 0xa4 + 4 * i;
            uint8_t *to = bmi + 0x28 + 4 * i;
            to[2] = c[2], to[1] = c[1], to[0] = c[0];
        }
        memcpy(bmi, s->buf + 0x7c, 0x28);
        ic_send(s->hic, ICM_SET_PALETTE, bmi, NULL);
    } else if (s->win) {
        // The codec's colours made into the stream's Palette, set for the Buffer and the window's.
        ((int(UI_THIS *)(void *))fn(FN_PAL_INIT))(s->palette);
        ((int(UI_THIS *)(void *, const uint8_t *, int, int))fn(FN_PAL_SET_RGB))(s->palette, bmi + 0x28, 0, 0x100);
        ((int(UI_THIS *)(void *))fn(FN_PAL_SET))(s->palette);
        buf_palette(s->buf, s->palette);
        if (s->winbuf) buf_palette(s->winbuf, s->palette);
    }
    if (s->flags & F_OVER) {
        s->state[0] = 0x2c;
        s->state[1] = s->vstrh[1];
        s->state[2] = 0x10001;
        s->state[4] = 2;
        s->state[3] = 4;
        s->state[5] = 0x80000004;
        s->state[9] = 0;
        if (((int(STD *)(void *, uint32_t, const void *, uint32_t))fn(FN_IC_SEND))(s->hic, ICM_SETSTATE, s->state, 0x2c))
            return 1;
    }
    s->iv_state[0] = 0x54;
    s->iv_state[1] = 0x31345649;  // 'IV41'
    s->iv_state[2] = 0x10001;
    s->iv_state[4] = 2;
    s->iv_state[3] = 2;
    s->iv_state[5] = 0x80000008;
    s->iv_state[15] = game_va(CROP);
    if (((int(STD *)(void *, uint32_t, const void *, uint32_t))fn(FN_IC_SEND))(s->hic, ICM_SETSTATE, s->iv_state, 0x54))
        return 1;
    if (s->flags & 0x20) {
        s->state[0] = 0x2c;
        s->state[1] = s->vstrh[1];
        s->state[2] = 0x10001;
        s->state[4] = 2;
        s->state[3] = 4;
        s->state[5] = 0x80000008;
        s->state[10] = 1;
        ic_send_size(s->hic, ICM_SETSTATE, s->state, 0x2c);
    }
    int32_t w = *(int32_t *)(s->vfmt + 4), h = *(int32_t *)(s->vfmt + 8);
    int32_t dw = w, dh = h;
    if (s->flags & F_DOUBLE) dw = (int32_t)((uint32_t)w * 2), dh = (int32_t)((uint32_t)h * 2);
    // ICDECOMPRESSEX: the flags, the source format and data, the target format and bits, where to and how big, where from.
    uint32_t ex[13] = {0, (uint32_t)(uintptr_t)s->vfmt, 0, (uint32_t)(uintptr_t)bmi, 0, *w32(DIRTY), *w32(DIRTY + 4),
                       (uint32_t)dw, (uint32_t)dh, 0, 0, (uint32_t)w, (uint32_t)h};
    return ((int(STD *)(void *, uint32_t, const void *, uint32_t))fn(FN_IC_SEND))(s->hic, ICM_BEGIN_EX, ex, 0x34) != 0;
}

// 0x637870: shows and decodes one frame (not while paused); answers the decode.
static int UI_THIS jv_decode_step(struct jv *s) {
    log5(0x69887c, 0x698870, now(), 0, 0);
    if (s->flags & F_PAUSED) return 0;
    jv_show(s);
    return jv_decode(s, 0);
}

// 0x6378b0: shows, decodes while there is more, then reads; answers the read.
static int UI_THIS jv_read_step(struct jv *s) {
    log5(0x6988a0, 0x698894, now(), 0, 0);
    if (!(s->flags & F_PAUSED) && jv_show(s))
        while (jv_decode(s, 0) && jv_show(s)) {
        }
    return jv_read(s);
}

// 0x637910: decodes the queued frame at the queue's head into the Buffer (`skip`: hurry up) and drops it from the
// queue. Answers 1 if a frame was taken (or the last frame ends the play), 0 if there is nothing to do.
static int UI_THIS jv_decode(struct jv *s, int skip) {
    if (!s->hic) return 0;
    if (s->flags & F_DRAWN) return 0;
    if (!s->q.count) return 0;
    if (s->y < 0) {
        s->y = 0;
    } else {
        int32_t h = (int32_t)s->avih[9];
        int32_t hk = (s->flags & F_DOUBLE) ? (int32_t)((uint32_t)h * 2) : h;
        int32_t top = (int32_t)(0u - ((uint32_t)hk + (uint32_t)buf_field(s, 0x84)));
        if (s->y > top) s->y = top;
    }
    uint8_t *data = jq_peek_q(s, &s->frame, &s->skip);
    if (s->frame == s->total - 1) {
        s->flags &= ~F_PLAYING;
        return 1;
    }
    ((void (*)(const char *, uint32_t, int, int))fn(FN_LOG4))(TXT(0x6988b4), now(), s->frame, 0);
    if (!(s->skip & 1)) {
        if (!data) {
            log5(0x6988d0, 0x6988c4, 0, 0, 0);
            return 0;
        }
        if ((s->flags & F_OVER) && s->winbuf)
            ((int(UI_THIS *)(void *, void *, int, int, int, int, int, int))fn(FN_BUF_COPY))(
                s->winbuf, s->buf, s->rect[0], s->rect[1], s->rect[0], s->rect[1], s->rect[2] - s->rect[0],
                s->rect[3] - s->rect[1]);
        uint32_t hurry = skip ? 0x80000000u : 0;
        int32_t old[4];
        memcpy(old, s->rect, sizeof old);
        int32_t w = *(int32_t *)(s->vfmt + 4), h = *(int32_t *)(s->vfmt + 8);
        uint32_t f = s->flags & F_DOUBLE;
        int32_t dw = w, dh = h, hk = (int32_t)s->avih[9];
        if (f) dw = (int32_t)((uint32_t)w * 2), dh = (int32_t)((uint32_t)h * 2), hk = (int32_t)((uint32_t)hk * 2);
        int32_t yd = (int32_t)(0u - ((uint32_t)buf_field(s, 0x84) + (uint32_t)s->y + (uint32_t)hk));
        int32_t xd = s->x;
        uint32_t bits = ((uint32_t(UI_THIS *)(void *))fn(FN_BUF_LOCK))(s->buf);
        uint32_t ex[13] = {hurry,
                           (uint32_t)(uintptr_t)s->vfmt,
                           (uint32_t)(uintptr_t)data,
                           (uint32_t)(uintptr_t)(s->buf + 0x7c),
                           bits,
                           (uint32_t)xd,
                           (uint32_t)yd,
                           (uint32_t)dw,
                           (uint32_t)dh,
                           0,
                           0,
                           *(uint32_t *)(s->vfmt + 4),
                           *(uint32_t *)(s->vfmt + 8)};
        if (((int(STD *)(void *, uint32_t, const void *, uint32_t))fn(FN_IC_SEND))(s->hic, ICM_EX, ex, 0x34)) {
            log5(0x6988f0, 0x6988e0, now(), 0, 0);
            return 0;
        }
        uint32_t cw = *w32(CROP + 8), ch = *w32(CROP + 12);
        if (s->flags & F_DOUBLE) cw *= 2, ch *= 2;
        uint32_t top = (uint32_t)s->y + *w32(CROP + 4);
        uint32_t left = (uint32_t)s->x + *w32(CROP);
        s->rect[0] = (int32_t)left;
        s->rect[1] = (int32_t)top;
        s->rect[2] = (int32_t)(left + cw);
        s->rect[3] = (int32_t)(top + ch);
        ((int(STD *)(void *, const void *, const void *))imp(IMP_UNION_RECT))(game_at(DIRTY), old, s->rect);
    }
    jq_drop_q(s);
    s->flags |= F_DRAWN;
    return 1;
}

// 0x637c30: takes the current video chunk into the queue (an empty one is a repeated frame) and reads on to the next.
// Answers 1 for a queued chunk, 0 if the queue is full or the read fails.
static int UI_THIS jv_read(struct jv *s) {
    uint8_t *p;
    if (!s->ck.cksize) {
        if (jq_put_out_q(s, &p, 0, (uint32_t)s->nread, 1)) return 0;
        log5(0x698918, 0x698900, (uint32_t)s->nread, (uint32_t)s->q.count, 0);
    } else {
        if (jq_put_out_q(s, &p, s->ck.cksize, (uint32_t)s->nread, 0) == 0x14) return 0;
        if (!p) {
            log5(0x698940, 0x698928, now(), 0, 0);
            return 0;
        }
        uint32_t n = s->ck.cksize;
        while (n) {
            uint32_t got = (uint32_t)mmio_read(s->hmmio, p, n > 0x10000 ? 0x10000 : n);
            if (!got) {
                s->flags &= ~F_PLAYING;
                return 0;
            }
            n -= got;
            p += got;
        }
        log5(0x698968, 0x698950, (uint32_t)s->nread, (uint32_t)s->q.count, 0);
    }
    jv_advance(s);
    return 1;
}

// 0x637d70: if a new frame is due, catches up with the sound or the clock (skipping to a key frame when far behind),
// then copies the decoded frame to the window. Answers 1 if it did, 0 if none is due.
static int UI_THIS jv_show(struct jv *s) {
    if (!(s->flags & F_PAUSED)) {
        int32_t due;
        if (!(s->flags & F_NOSOUND)) {
            due = VT(int32_t(UI_THIS *)(void *), s, 0x94)(s);
        } else {
            uint32_t d = now() - s->start;
            uint32_t q = s->vstrh[6] * d / s->vstrh[5];
            due = (int32_t)(q / 1000);
        }
        if (due < s->frame) return 0;
        if (due == s->frame && !(s->flags & F_DRAWN)) return 0;
        uint32_t t = now();
        log5(0x698984, 0x698978, t, (uint32_t)(due - s->frame), 0);
        if (due > s->frame) {
            if (due == s->frame + 1) {
                if (s->q.count) {
                    s->flags &= ~F_DRAWN;
                    jv_decode(s, 0);
                } else {
                    jv_read(s);
                    s->flags &= ~F_DRAWN;
                }
            } else {
                int key = jv_key_after(s, due);
                if (key == -1 && s->frame < due) {
                    do {
                        s->flags &= ~F_DRAWN;
                        if (!jv_decode(s, 0)) {
                            jv_read(s);
                            jv_decode(s, 0);
                        }
                    } while (s->frame < due);
                }
                log5(0x6989a4, 0x698994, (uint32_t)due, (uint32_t)s->frame, (uint32_t)key);
                if (due - s->frame < key - due) {
                    int to = due - 1;
                    if (s->frame < to) {
                        do {
                            s->flags &= ~F_DRAWN;
                            if (!jv_decode(s, 1)) jv_read(s);
                        } while (s->frame < to);
                    }
                    s->flags &= ~F_DRAWN;
                    if (!jv_decode(s, 0)) {
                        jv_read(s);
                        jv_decode(s, 0);
                    }
                } else if (key <= s->nread - 1) {
                    int32_t a = 0;
                    jq_peek_q(s, &a, NULL);
                    if (a < key) {
                        do {
                            jq_drop_q(s);
                            jq_peek_q(s, &a, NULL);
                        } while (a < key);
                    }
                    s->flags &= ~F_DRAWN;
                    jv_decode(s, 0);
                } else {
                    jq_init_q(s);
                    if (s->nread < key) {
                        do jv_advance(s);
                        while (s->nread < key);
                    }
                    jv_read(s);
                    s->flags &= ~F_DRAWN;
                    jv_decode(s, 0);
                }
            }
        }
    }
    if (!(s->skip & 1)) {
        int32_t h = (int32_t)s->avih[9], w = (int32_t)s->avih[8];
        if (s->flags & F_DOUBLE) h = (int32_t)((uint32_t)h * 2), w = (int32_t)((uint32_t)w * 2);
        int32_t y = s->y, x = s->x;
        void *src = ((void *(UI_THIS *)(void *))fn(FN_BUF_GET_DC))(s->buf);
        void *dst = ((void *(*)(void))fn(FN_WIN_GET_DC))();
        ((int(STD *)(void *, int, int, int, int, void *, int, int, uint32_t))imp(IMP_BITBLT))(dst, s->x, s->y, w, h, src,
                                                                                             x, y, 0xcc0020);
        ((void (*)(void))fn(FN_WIN_RELEASE_DC))();
        ((void(UI_THIS *)(void *, int))fn(FN_BUF_RELEASE_DC))(s->buf, 1);
    }
    if (s->frame == s->total - 1) s->flags &= ~F_PLAYING;
    s->flags &= ~F_DRAWN;
    log5(0x6989bc, 0x6989b4, now(), 0, 0);
    return 1;
}

// The index's entry of the video stream's `frame`th chunk (from its first).
static uint8_t *video_entry(struct jv *s, int frame) {
    uint8_t *e = s->idx;
    uint32_t id = s->vid_id;
    if (*(uint32_t *)e != id) do
            e += 16;
        while (*(uint32_t *)e != id);
    for (int i = frame; i > 0; i--) do
            e += 16;
        while (*(uint32_t *)e != id);
    return e;
}

// 0x638090: the key frame at or before `frame`, leaving the index entry there. Answers -1 for a frame out of range, and
// for frame 0.
static int UI_THIS jv_key_before(struct jv *s, int frame) {
    if (!s->hmmio || !s->idx || frame >= s->total || frame < 0) return -1;
    uint32_t id = s->vid_id;
    uint8_t *e = video_entry(s, frame);
    if (frame > 0) {
        while (!(e[4] & 0x10)) {
            do e -= 16;
            while (*(uint32_t *)e != id);
            if (--frame <= 0) break;
        }
    }
    if (!frame) return -1;
    s->idx_at = e;
    return frame;
}

// 0x638130: the key frame at or after `frame`, leaving the index entry there; -1 when there is none.
static int UI_THIS jv_key_after(struct jv *s, int frame) {
    if (!s->hmmio || !s->idx || frame >= s->total || frame < 0) return -1;
    uint32_t id = s->vid_id;
    uint8_t *e = video_entry(s, frame);
    int last = s->total - 1;
    if (frame < last) {
        do {
            if (e[4] & 0x10) break;
            do e += 16;
            while (*(uint32_t *)e != id);
            frame++;
        } while (frame < last);
    }
    if (frame == last) {
        if (!(e[4] & 0x10)) return -1;
    } else if (frame == s->total) {
        return -1;
    }
    s->idx_at = e;
    return frame;
}

// 0x6381e0: the queue's close, reached only from the constructor's and destructor's exception handlers.
static void UI_THIS jv_queue_close_thunk(void *q) { ((void(UI_THIS *)(void *))fn(FN_JQ_CLOSE))(q); }

// 0x63e520: the queue's constructor (jackdd.c has the rest of the queue): no nodes, and no limit until init.
static struct jvq *UI_THIS jv_queue_ctor(struct jvq *q) {
    q->head = NULL, q->tail = NULL, q->count = 0, q->max = -1;
    return q;
}

static const struct hook jackvideo_hooks[] = {
    UI_HOOK(0x636300, jv_do_video, 0x51, 0xa1, 0x8c, 0xe6, 0x9b, 0x00),                  // push ecx; mov eax, [count]
    UI_HOOK(0x6363f0, jv_playing, 0x8b, 0x81, 0xac, 0x04, 0x00, 0x00),                   // mov eax, [ecx+0x4ac]
    UI_HOOK(0x636400, jv_ctor, 0x6a, 0xff, 0x68, 0xbf, 0x38, 0x66, 0x00),                // push -1; push handler
    UI_HOOK(0x636530, jv_dtor, 0x6a, 0xff, 0x68, 0xf8, 0x38, 0x66, 0x00),
    UI_HOOK(0x6365b0, jv_close, 0x56, 0x57, 0x8b, 0xf1, 0x33, 0xff),                     // push esi; push edi; ...
    UI_HOOK(0x636740, jv_reset, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    UI_HOOK(0x636850, jv_start, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14),                     // mov edi, [esp+0x14]
    UI_HOOK(0x6368d0, jv_start_over, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14),
    UI_HOOK(0x636960, jv_open, 0x81, 0xec, 0xa0, 0x00, 0x00, 0x00),                      // sub esp, 0xa0
    UI_HOOK(0x636fc0, jv_step, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x86, 0xac, 0x04, 0x00, 0x00),
    UI_HOOK(0x637070, jv_show_at, 0x8b, 0x44, 0x24, 0x04, 0x56),
    UI_HOOK(0x6370e0, jv_play, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0xb0, 0x04, 0x00, 0x00),
    UI_HOOK(0x637190, jv_stub, 0x33, 0xc0, 0xc2, 0x08, 0x00),                            // xor eax, eax; ret 8
    UI_HOOK(0x6371a0, jv_stop, 0x56, 0x8b, 0xf1, 0xf6, 0x86, 0xac, 0x04, 0x00, 0x00, 0x01),
    UI_HOOK(0x6371d0, jv_seek, 0x53, 0x56, 0x8b, 0xf1, 0x57),
    UI_HOOK_CALL(0x637300, jv_rewind, 0x6a, 0x00, 0xe8, 0xc9, 0xfe, 0xff, 0xff),         // push 0; call seek
    UI_HOOK(0x637310, jv_resize, 0x53, 0x55, 0x8b, 0xe9, 0x56),
    UI_HOOK(0x6373a0, jv_advance, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x637530, jv_setup, 0x81, 0xec, 0x60, 0x04, 0x00, 0x00),                     // sub esp, 0x460
    UI_HOOK(0x637870, jv_decode_step, 0x56, 0x6a, 0x00, 0x8b, 0xf1),
    UI_HOOK(0x6378b0, jv_read_step, 0x56, 0x6a, 0x00, 0x8b, 0xf1),
    UI_HOOK(0x637910, jv_decode, 0x83, 0xec, 0x50, 0x53, 0x55),                          // sub esp, 0x50
    UI_HOOK(0x637c30, jv_read, 0x51, 0x53, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x637d70, jv_show, 0x51, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x638090, jv_key_before, 0x8b, 0x81, 0xb0, 0x04, 0x00, 0x00),                // mov eax, [ecx+0x4b0]
    UI_HOOK(0x638130, jv_key_after, 0x8b, 0x81, 0xb0, 0x04, 0x00, 0x00),
    UI_HOOK_CALL(0x6381e0, jv_queue_close_thunk, 0xe9, 0xab, 0x63, 0x00, 0x00),          // jmp 0x63e590
    UI_HOOK(0x63e520, jv_queue_ctor, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x08),                // mov eax, ecx; xor ecx, ecx
};

struct hook_module jackvideo_module = {"jackvideo", jackvideo_hooks, UI_HOOK_COUNT(jackvideo_hooks)};
