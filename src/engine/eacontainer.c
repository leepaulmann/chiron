// The EA movie library's container, threads and frame pump: how the movie player linked into terranx.exe opens a
// movie (movies\*.wve), reads its chunks ahead on a thread of its own, keeps the sound flowing into a DirectSound buffer
// from a second thread, paces the frames to the sound and puts each frame on the screen. Reimplemented from
// terranx.exe 2.0's disassembly. The codecs it calls are eavideo.c's.
//
// The player is the "context" (0x660 bytes, calloc'd by the open) and the caller's parameter block (0x7b4 bytes; the
// movie front end's, src/ui/movie.c), which point at each other through their first words. The open (0x5cae80) opens
// the file with mmio (0x5cb050: a 16 KB buffer, the first chunk's id says whether there is sound, a 1.2 MB ring for
// video chunks and a 300 KB ring for decoded sound, and 20 or 21 chunks read ahead), sets up the sound (0x5ce340: the
// caller's DirectSound object, or one made) and the screen (stream_setup 0x5cbe30: the overlay caps, the surface's size
// and pixel format, an 8-bit palette, the colour tables), and then either plays the whole movie at once (0x5cb220,
// flag 0x10000 clear) or starts the play thread (0x5caab0) and waits for it to start. The movie front end always sets
// 0x10000, steps the movie (0x5cb610: still playing?) every 30 ms and may stop it (0x5cb660).
//
// The chunk reader (0x5c9ec0) reads an 8-byte header (id, size) and dispatches on the id: video chunks are copied into
// the video ring and queued (0x5ca230: 24 slots of pointer, sequence number and codec type), sound chunks are decoded
// into the sound ring and queued (0x5ca310: PCM, EA's XA ADPCM (eavideo.c) or IMA ADPCM; 24 slots of pointer, bytes,
// video sequence number and chunk number), the sound header sets the format (0x5ca6c0), and the end chunk answers -1.
// The play loop (0x5caab0 on the thread; 0x5cb220 inline) runs a state word in the parameter block (0x98: 1 started,
// 2 playing, 3 paused, 4 stop asked, 5 done, 6 freed) through InterlockedExchange: each pass swaps in 2 and acts on
// what was there. It reads ahead (0x5ca970, up to 22 chunks of each kind; with flag 0x8000 it loops the movie from
// the first sound chunk's position), starts the sound buffer at the first pass (0x5ce4b0: a looping 16-bit stereo
// buffer, or a made-up clock when there is no DirectSound), decodes the next video chunk (the frame pump, 0x5cc940)
// and shows it (0x5cb6c0), and then waits until the sound has caught up with the frames: the sound thread (0x5cdfa0)
// copies each queued sound chunk into the buffer as the play cursor leaves room, and sets the frame clock to the
// chunk's video sequence number. A frame more than 2 behind is decoded only if it is a key frame of TGV or MAD (types
// 1, 2, 5, 6), so TQI frames are dropped then. At the end the thread stops the sound thread, lets the buffer go,
// closes the file, frees the rings, the sound objects it made and the frame buffers (0x5ce450, 0x5cc710), marks the
// state 6 and frees the context.
//
// The frame pump (0x5cc940) reads the frame's size from its header, places it (centred, offset, doubled by the flags),
// makes the surfaces it needs the first time (an overlay or offscreen YUY2 surface with flag 0x400 and an overlay
// mode, or two offscreen surfaces without it), restores lost surfaces, locks the surface it draws into (with flag 0x800,
// the "direct buffer" mode, the caller's own buffers instead), calls the codec (eavideo.c's TQI frame loops; the
// other codecs by address) and unlocks. The show (0x5cb6c0) blits or copies the frame to the screen by the mode
// (YUY2 blit, overlay copy, plain blit or row-doubled blits) and flips the primary surface, setting the palette in
// 8-bit modes.
//
// Under Chiron: the front end's flags are 0xbe11600 | its own; Chiron's DirectDraw answers no overlay caps, so the mode
// is 1, and since the flags hold 0x400 the pump draws straight into the back buffer (flag 0x8000000) and the show only
// flips. The overlay paths (0x5cc860, 0x5cdad0, 0x5cbae0, the pump's surface creation, the YUY2 and overlay shows), the
// show's blits (mode 1 without 0x400: whole, every other row, rows doubled), the 8-bit palette and the lost-surface
// restores run on no scene: they are written from the disassembly alone. eav_play (scene.c) runs the reader, set-up and pump in the
// direct-buffer mode on the game thread without the play loop's timing; eaplayer.scene plays whole movies through the
// front end and hashes every frame the player flips.
//
// Hooked (UI_HOOK, no shadow checks: the functions run on the player's threads, open files and allocate): every
// function above but those listed next. Each hooked one was planted and caught: the reader, its handlers, the read-ahead,
// the open's file part, stream_setup, the pump, the swap, the close and the teardown by eavideo.scene's `eav` state
// (eav_play's last slot hashes the context and parameter block as the clean-up leaves them); the thread, the open, the
// step, the stop, the show (its flip), the sound thread, its start, the sound set-up and the sound start by
// eaplayer.scene's `eaframes` (or by the run stalling or failing). The sound thread's stop (0x5ce2f0), the sound
// objects' release (0x5ce450), the sound buffer's release (0x5ce620) and the DirectDraw error text (0x5cf120), whose
// plants no movie shows (the front end gives its own DirectSound objects, and no flip fails), are checked by scene.c's
// `host life_cw` on a scratch context with made-up DirectSound objects (the stop only with no thread, since with one it
// waits for the thread's answer). The overlay surfaces' creation (0x5cc860, 0x5cdad0) and update (0x5cbae0), which
// no game path runs (Chiron's DirectDraw has no overlays, so stream_setup never picks mode 2 or 4), are checked the
// same way on a made-up DirectDraw whose slots hash their arguments. The whole-movie play (0x5cb220), which the game
// never runs (the front end always sets flag 0x10000), is checked by eavideo.scene's `eav_play 22 16`, which plays the
// logo with it and hashes only the words that do not hang on the timing.
// Called by address: the TGV, TGQ and MAD decoders and the XA mono and IMA ADPCM decoders (eacodec.c; no movie of the
// game uses them).
//
// Quirks kept: the reader's skip and SEAD paths and the header and sound handlers read a chunk's body into a stack
// buffer of 0xc000 bytes, which a longer body overruns in the original (here a longer body is read in full into a
// buffer of its size, so the file position is the same); a sound chunk of an unknown compression queues a byte count
// the original takes from an unset stack word (0 here); the open's first-id read lands in a stack slot holding the
// path's address, so a file shorter than 4 bytes is classed by that; the pump's pitch for an unknown mode is an unset
// stack word (0 here) and its surface description for the two offscreen surfaces is not cleared (zeroed here: Chiron's
// DirectDraw reads only the fields set); the overlay copy copies each row in blocks of 8 words, past the row's end by
// up to 7; the pump's unlock counters count failed unlocks; a lost overlay surface restored makes the mode 2; the
// first offscreen surface interface the pump queries is never released; the palette's entry buffer is never freed;
// the sound thread start's failure test checks for 0, not _beginthread's -1; stream_setup's shift loops never end for
// an empty mask (an 8-bit format skips them).
//
// Differences from OpenSMACX/Thinker: neither has any of this; the names are our own.
#include "eacontainer.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "eavideo.h"
#include "game.h"
#include "../ui/ui.h"

typedef uint8_t u8;
#define STD __attribute__((stdcall))
#define FAST __attribute__((fastcall))

// Words of the context and the parameter block, read and written as the other threads may see them.
#define I32(p, off) (*(volatile int32_t *)((u8 *)(p) + (off)))
#define U32(p, off) (*(volatile uint32_t *)((u8 *)(p) + (off)))
#define PTR(p, off) (*(u8 *volatile *)((u8 *)(p) + (off)))
#define VP(p, off) ((volatile int32_t *)((u8 *)(p) + (off)))
#define PARAMS(c) PTR(c, 0)

enum {
    // The parameter block.
    P_CTX = 0x0, P_FLAGS = 0x4, P_CAPS = 0x8, P_DD = 0xc, P_DD2 = 0x10, P_PRIMARY = 0x14, P_BACK = 0x18,
    P_SURF = 0x1c,          // the surface frames are drawn into (offscreen or overlay)
    P_SURF2 = 0x20,         // its twin, swapped with it after each frame
    P_PALETTE = 0x24, P_ENTRIES = 0x28,
    P_FMT = 0x2c,           // the pixel format: bits of red, green, blue, their shifts, the mask, the depth (0x48)
    P_DEPTH = 0x48,
    P_TARGET = 0x4c, P_TARGET2 = 0x50,  // the caller's buffers (flag 0x800)
    P_DSOUND = 0x54, P_DSPRIMARY = 0x58, P_DSBUF = 0x5c,
    P_HEIGHT = 0x60, P_WIDTH = 0x64, P_OFFSETS = 0x68, P_FORCED = 0x70, P_QUALITY = 0x78,
    P_HAS_SOUND = 0x7c, P_NO_VIDEO_SEQ = 0x80, P_VOLUME = 0x84, P_DURATION = 0x8c, P_FRAMES = 0x90,
    P_BEHIND = 0x94, P_STATE = 0x98, P_HWND = 0x9c, P_MMIO = 0xa0, P_PRIORITY = 0xa4, P_THREAD = 0xa8,
    P_CALLBACK = 0xac, P_PALDATA = 0xb0,
    // The context.
    C_SCREEN_W = 0x4, C_SCREEN_H = 0x8, C_W = 0xc, C_H = 0x10, C_X = 0x14, C_Y = 0x18,
    C_VRING = 0x1c, C_SRING = 0x20, C_VWRITE = 0x24, C_SWRITE = 0x28,
    C_FAILS_PRIMARY = 0x2c, C_FAILS_BACK = 0x30, C_FAILS_SURF = 0x38,
    C_READY = 0x3c, C_FIELD = 0x40, C_FIELD2 = 0x44, C_QUALITY = 0x48, C_MODE = 0x4c, C_OVERLAY_DIRTY = 0x50,
    C_CHANNELS = 0x54, C_RATE = 0x58, C_BITS = 0x5c, C_COMPRESSION = 0x60,
    C_SQUEUE = 0x64,        // 24 slots: pointer, bytes, video sequence, chunk number
    C_VQUEUE = 0x1e4,       // 24 slots: pointer, (cleared), sequence, codec type
    C_SOUND_ON = 0x364, C_BUFSIZE = 0x368, C_BUFPOS = 0x36c, C_SREAD = 0x370, C_SWRITTEN = 0x374,
    C_VREAD = 0x378, C_VWRITTEN = 0x37c, C_VPENDING = 0x380, C_SPENDING = 0x384, C_VSEQ = 0x388,
    C_SCHUNKS = 0x38c, C_CLOCK = 0x390, C_EOF = 0x398, C_TYPE = 0x39c, C_FILL = 0x3a0, C_LAST_READ = 0x3a4,
    C_LOOP_POS = 0x3a8, C_STICKS = 0x3ac, C_SRUN = 0x3b0, C_STHREAD = 0x3b4, C_FAKE_POS = 0x3b8,
    C_FAKE = 0x3bc, C_PRIMARY16 = 0x3c0, C_BUFBYTES = 0x3c4, C_OWN_PRIMARY = 0x3c8, C_OWN_DSOUND = 0x3cc,
    C_THREADED = 0x3d0, C_OWN_DD2 = 0x3d4, C_XA = 0x3d8, C_IMA = 0x3e8, C_QTABLE = 0x3f8,
    C_START = 0x608, C_END = 0x60c, C_YUY2 = 0x638,
    CTX_SIZE = 0x660, VRING_SIZE = 0x124f80, SRING_SIZE = 0x493e0, SLOTS = 24,
    // State words.
    ST_STARTED = 1, ST_PLAYING = 2, ST_PAUSED = 3, ST_STOP = 4, ST_DONE = 5, ST_FREED = 6,
    // Flags.
    F_PIXEL_DOUBLE = 0x40, F_DIRECT = 0x800, F_OVERLAY_TRY = 0x200, F_OVERLAY = 0x400, F_VBLANK = 0x1000,
    F_VOLUME = 0x2000, F_LOOP = 0x8000, F_THREAD = 0x10000, F_CALLBACK = 0x40000, F_OWN_FILE = 0x80000,
    F_FIXED_QUALITY = 0x100000, F_DSPRIMARY = 0x400000, F_SOUND = 0x800000, F_RESTORE_PRIMARY = 0x2000000,
    F_OWN_PALETTE = 0x4000000, F_BACK = 0x8000000,
    DDERR_SURFACELOST = (int32_t)0x887601c2, E_INVALIDARG_ = (int32_t)0x80070057,
};

// The game's C runtime and imports, called as the original calls them.
#define crt_calloc ((void *(*)(size_t, size_t))game_at(0x646ed0))
#define crt_free ((void (*)(void *))game_at(0x644ef2))
#define crt_malloc ((void *(*)(size_t))game_at(0x6470a6))
#define crt_beginthread ((uintptr_t(*)(uint32_t, unsigned, void *))game_at(0x646f5d))
#define crt_endthread ((void (*)(void))game_at(0x647067))
#define IMP(type, addr) (*(__typeof__(type) *)game_at(addr))
#define InterlockedExchange_ IMP(long(STD *)(volatile int32_t *, int32_t), 0x669100)
#define InterlockedIncrement_ IMP(long(STD *)(volatile int32_t *), 0x6690fc)
#define InterlockedDecrement_ IMP(long(STD *)(volatile int32_t *), 0x6690f8)
#define Sleep_ IMP(void(STD *)(uint32_t), 0x66912c)
#define GetTickCount_ IMP(uint32_t(STD *)(void), 0x6690f4)
#define GetCurrentThread_ IMP(void *(STD *)(void), 0x6690ec)
#define SetThreadPriority_ IMP(int(STD *)(void *, int), 0x6690f0)
#define OutputDebugStringA_ IMP(void(STD *)(const char *), 0x6690e8)
#define mmioOpenA_ IMP(void *(STD *)(const char *, void *, uint32_t), 0x669374)
#define mmioClose_ IMP(int(STD *)(void *, uint32_t), 0x669378)
#define mmioRead_ IMP(long(STD *)(void *, void *, long), 0x66936c)
#define mmioSeek_ IMP(long(STD *)(void *, long, int), 0x669364)
#define mmioSetBuffer_ IMP(int(STD *)(void *, void *, long, uint32_t), 0x669370)
#define DirectSoundCreate_ ((long(STD *)(void *, void *, void *))game_at(0x6501f0))  // the thunk through the import
#define dderr_text ((const char *(FAST *)(int32_t))game_at(0x5cf120))
#define IID_SURFACE2 game_at(0x66fc28)   // IID_IDirectDrawSurface2
#define IID_DDRAW2 game_at(0x66fc38)     // IID_IDirectDraw2

// The codecs this library leaves with the original (eavideo.c's header): TGV, MAD, TGQ's block decoders and fills,
// and the IMA ADPCM decoder.
#define tgv_key ((void(FAST *)(u8 *, const u8 *))game_at(0x5cd750))
#define tgv_unpack ((void(FAST *)(u8 *, const u8 *))game_at(0x5d3df0))
#define tgv_palette ((void(FAST *)(u8 *))game_at(0x5d3f50))
#define tgv_inter ((void(FAST *)(u8 *, const u8 *))game_at(0x5d3980))
#define tgv_draw ((void(FAST *)(u8 *, u8 *, u8 *, int32_t))game_at(0x5d4020))
#define mad_frame ((void(FAST *)(u8 *, const u8 *, u8 *, int32_t, int32_t))game_at(0x5d35b0))
#define tgq_block32 ((void (*)(const u8 *, u8 *, int32_t))game_at(0x5cfaed))
#define tgq_block16 ((void (*)(const u8 *, u8 *, int32_t))game_at(0x5d02cc))
#define tgq_fill32 ((void (*)(int, int, int, int, int, int, u8 *, int32_t))game_at(0x5cd3b0))
#define tgq_fill16 ((void (*)(int, int, int, int, int, int, u8 *, int32_t))game_at(0x5cd560))
#define xa_mono ((void (*)(int, int32_t *, volatile int32_t *, volatile int32_t *, const u8 *, u8 **))game_at(0x5cdb90))
#define ima_decode ((void (*)(const u8 *, u8 *, int, volatile int32_t *, volatile int32_t *))game_at(0x5ce6e3))

// COM calls by vtable slot (a byte offset), all stdcall with the object first.
static void *vt(void *o, int slot) { return (*(void ***)o)[slot / 4]; }
typedef uintptr_t W;
#define COM0(o, s) ((long(STD *)(void *))vt(o, s))(o)
#define COM1(o, s, a) ((long(STD *)(void *, W))vt(o, s))(o, (W)(a))
#define COM2(o, s, a, b) ((long(STD *)(void *, W, W))vt(o, s))(o, (W)(a), (W)(b))
#define COM3(o, s, a, b, c) ((long(STD *)(void *, W, W, W))vt(o, s))(o, (W)(a), (W)(b), (W)(c))
#define COM4(o, s, a, b, c, d) ((long(STD *)(void *, W, W, W, W))vt(o, s))(o, (W)(a), (W)(b), (W)(c), (W)(d))
#define COM5(o, s, a, b, c, d, e) ((long(STD *)(void *, W, W, W, W, W))vt(o, s))(o, (W)(a), (W)(b), (W)(c), (W)(d), (W)(e))
#define COM7(o, s, a, b, c, d, e, f, g)                                                                            \
    ((long(STD *)(void *, W, W, W, W, W, W, W))vt(o, s))(o, (W)(a), (W)(b), (W)(c), (W)(d), (W)(e), (W)(f), (W)(g))
// The slots used. DirectDraw (IDirectDraw2): CreatePalette 0x14, CreateSurface 0x18, GetCaps 0x2c, GetFourCCCodes 0x34,
// WaitForVerticalBlank 0x58. Surfaces: QueryInterface 0, Release 8, Blt 0x14, Flip 0x2c, GetPixelFormat 0x54,
// GetSurfaceDesc 0x58, IsLost 0x60, Lock 0x64, Restore 0x6c, SetColorKey 0x74, SetPalette 0x7c, Unlock 0x80,
// UpdateOverlay 0x84. Palette: SetEntries 0x18. DirectSound: GetCaps 0x10, CreateSoundBuffer 0xc, SetCooperativeLevel
// 0x18. Sound buffers: GetCaps 0xc, GetCurrentPosition 0x10, GetStatus 0x24, Lock 0x2c, Play 0x30, SetVolume 0x3c,
// SetFrequency 0x44, Unlock 0x4c, Restore 0x50.

// The game's address of a function of this library, passed where the original passes its own (thread starts), so
// that the hook (or CHIRON_SKIP) decides which runs.
#define THREAD_BODY 0x5caab0
#define SOUND_THREAD 0x5cdfa0

// ---- Pure parts ---------------------------------------------------------------------------------------------

int eacontainer_chunk_kind(uint32_t id) {
    switch (id) {
    case 0x6b564754: case 0x5447566b: return 1;   // TGVk, kVGT
    case 0x66564754: case 0x54475666: return 2;   // TGVf
    case 0x6656554d: case 0x54475170: return 3;   // MUVf, pQGT
    case 0x66325655: case 0x54514970: return 4;   // UV2f, pIQT
    case 0x6b44414d: case 0x4d41446b: return 5;   // MADk
    case 0x6d44414d: case 0x4d41446d: return 6;   // MADm
    case 0x6544414d: case 0x4d414465: return 7;   // MADe
    case 0x6c484353: case 0x684e5331: case 0x5343486c: return EAC_HEADER;   // SCHl, 1SNh
    case 0x6c444353: case 0x644e5331: case 0x5343446c: case 0x534e4443: case 0x43444e53: return EAC_SOUND;
    case 0x6c434353: case 0x6c4c4353: case 0x53434c6c: return EAC_SKIP;     // SCCl, SCLl
    case 0x6c454353: case 0x654e5331: case 0x444e4553: return EAC_END;      // SCEl, 1SNe, SEND
    case 0x44414553: return EAC_SEAD;
    default: return EAC_BAD;
    }
}

// A tag's value: a length byte, then that many bytes big-endian (the word wraps past 4), sign-extended from 1 to 3.
static int32_t tag_value(const uint8_t **pp) {
    const uint8_t *p = *pp;
    uint32_t n = *p++, v = 0;
    for (uint32_t i = 0; i < n; i++) v = (v << 8) + *p++;
    *pp = p;
    if (n == 1 && (int32_t)v > 0x7f) return (int32_t)(v - 0x100);
    if (n == 2 && (int32_t)v > 0x7fff) return (int32_t)(v - 0x10000);
    if (n == 3 && (int32_t)v > 0x7fffff) return (int32_t)(v - 0x1000000);
    return (int32_t)v;
}

void eacontainer_parse_header(const uint8_t *body, int32_t fmt[4]) {
    fmt[2] = 16, fmt[0] = 1, fmt[1] = 22050, fmt[3] = 0;
    const uint8_t *p = body + 4;
    while (*p != 0xfd) {
        p++;
        (void)tag_value(&p);
    }
    p++;
    for (uint32_t tag = *p; tag != 0x8a; tag = *p) {
        p++;
        int32_t v = tag_value(&p);
        switch (tag) {
        case 0x81: fmt[2] = v; break;
        case 0x82: fmt[0] = v; break;
        case 0x83: fmt[3] = v; break;
        case 0x84: fmt[1] = v; break;
        default: break;
        }
    }
}

// The library's 16.16 multiply: the 64-bit product shifted down 16, rounded by the last bit shifted out.
static int32_t fixmul(int32_t a, int32_t b) {
    int64_t p = (int64_t)a * b;
    return (int32_t)(uint32_t)((uint64_t)(p >> 16) + (uint64_t)((p >> 15) & 1));
}

void eacontainer_tgq_qtable(int quality, const int32_t *base, int32_t *out) {
    int32_t k = 100 - quality;
    int32_t lo = k * 22 / 100 + 8, step = k * 50 / 100 + 10 - lo;
    for (int r = 0, acc = 0; r < 8; r++, acc += step)
        for (int c = 0, e = acc; c < 8; c++, e += step)
            out[r * 8 + c] = fixmul(base[r * 8 + c], (int32_t)((uint32_t)(e / 14 + lo) << 16));
}

void eacontainer_place(uint32_t flags, int32_t screen_w, int32_t screen_h, int32_t frame_w, int32_t frame_h,
                       const int32_t offsets[2], const int32_t forced[2], int32_t out[4]) {
    int32_t w = frame_w, h = frame_h, x = 0, y = 0;
    if (flags & 0x40) w = (int32_t)((uint32_t)w << 1);
    if (flags & 0x30) h = (int32_t)((uint32_t)h << 1);
    if (flags & 4) x = (screen_w - w) >> 1;
    if (flags & 8) y = (screen_h - h) >> 1;
    if (flags & 1) x += offsets[0];
    if (flags & 2) y += offsets[1];
    if (flags & 0x80) w = forced[0];
    if (flags & 0x100) h = forced[1];
    out[0] = w, out[1] = h, out[2] = x, out[3] = y;
}

int32_t eacontainer_behind(int32_t clock, int32_t frames) {
    int32_t b = clock - 5 - frames;
    return b < 0 ? 0 : b;
}

// ---- Reading ------------------------------------------------------------------------------------------------

// A chunk body read into a stack buffer of 0xc000 bytes, as the original reads it (a longer body overruns the
// original's stack; it is read in full here, see the header).
struct body {
    u8 *p;
    u8 local[0xc000];
};
static long read_body(u8 *c, struct body *b, int32_t size) {
    b->p = (uint32_t)size > sizeof b->local ? malloc((size_t)(uint32_t)size) : b->local;
    return mmioRead_(PTR(PARAMS(c), P_MMIO), b->p ? b->p : b->local, size);
}
static void drop_body(struct body *b) {
    if (b->p && b->p != b->local) free(b->p);
}

// 0x5ca230: a video chunk of `size` bytes copied into the video ring (from its start again if it would reach the
// end) and queued with its codec type and the next sequence number. 1, or -1 at the end of the file (marked), -2 on
// an error.
static int FAST ea_read_video(u8 *c, int32_t size, int32_t type) {
    u8 *ring = PTR(c, C_VRING);
    if ((uint32_t)(uintptr_t)PTR(c, C_VWRITE) + (uint32_t)size >= (uint32_t)(uintptr_t)(ring + VRING_SIZE))
        PTR(c, C_VWRITE) = ring;
    long n = mmioRead_(PTR(PARAMS(c), P_MMIO), PTR(c, C_VWRITE), size);
    if (n == 0) {
        I32(c, C_EOF) = 1;
        return -1;
    }
    if (n == -1) return -2;
    I32(c, C_VQUEUE + I32(c, C_VWRITTEN) % SLOTS * 16) = (int32_t)(uintptr_t)PTR(c, C_VWRITE);
    I32(c, C_VQUEUE + 0xc + I32(c, C_VWRITTEN) % SLOTS * 16) = type;
    int32_t seq = I32(c, C_VSEQ);
    I32(c, C_VQUEUE + 8 + I32(c, C_VWRITTEN) % SLOTS * 16) = seq;
    PTR(c, C_VWRITE) += size;
    InterlockedIncrement_(VP(c, C_VWRITTEN));
    InterlockedIncrement_(VP(c, C_VPENDING));
    InterlockedIncrement_(VP(c, C_VSEQ));
    return 1;
}

// Room in the sound ring for `bytes` more: from its start again if they would reach the end.
static void sound_room(u8 *c, uint32_t bytes) {
    u8 *ring = PTR(c, C_SRING);
    if ((uint32_t)(uintptr_t)PTR(c, C_SWRITE) + bytes >= (uint32_t)(uintptr_t)(ring + SRING_SIZE)) PTR(c, C_SWRITE) = ring;
}
// A count of bytes as the original halves it twice (a signed division by 4).
static int32_t quarter(int32_t v) { return v / 4; }

// 0x5ca310: a sound chunk decoded into the sound ring as 16-bit stereo and queued (with the video sequence number it
// goes with). The body starts with the sample count; PCM is copied (mono doubled into both channels), EA's XA ADPCM
// (compression 7) is decoded from the four predictors after the count, IMA ADPCM (10) by the original's decoder. 2, or
// -1 at the end of the file (marked), -2 on an error.
static int FAST ea_read_sound(u8 *c, int32_t size) {
    u8 *p = PARAMS(c);
    struct body b;
    int32_t bytes = 0;
    if (!I32(c, C_SCHUNKS) && U32(p, P_FLAGS) & F_LOOP) I32(c, C_LOOP_POS) = mmioSeek_(PTR(p, P_MMIO), 0, 1) - 8;
    long n = read_body(c, &b, size);
    if (n == 0) {
        drop_body(&b);
        I32(c, C_EOF) = 1;
        return -1;
    }
    if (n == -1) {
        drop_body(&b);
        return -2;
    }
    const u8 *body = b.p;
    int32_t comp = I32(c, C_COMPRESSION);
    if (comp == 0) {
        uint32_t count;
        memcpy(&count, body, 4);
        bytes = (int32_t)(count << 2);
        sound_room(c, (uint32_t)bytes);
        int32_t k = quarter(bytes);
        u8 *o = PTR(c, C_SWRITE);
        if (I32(c, C_CHANNELS) == 2) {
            for (int32_t i = 0; i < k; i++) memcpy(o + 4 * i, body + 4 + 4 * i, 4);
        } else {
            for (int32_t i = 0; i < k; i++) {
                memcpy(o + 4 * i + 2, body + 4 + 2 * i, 2);
                memcpy(o + 4 * i, body + 4 + 2 * i, 2);
            }
        }
    } else if (comp == 7) {
        int32_t pos = 0;
        I32(c, C_XA + 8) = *(const int16_t *)(body + 6);
        I32(c, C_XA) = *(const int16_t *)(body + 4);
        I32(c, C_XA + 0xc) = *(const int16_t *)(body + 0xa);
        I32(c, C_XA + 4) = *(const int16_t *)(body + 8);
        uint32_t data = (uint32_t)size - 12;
        if (I32(c, C_CHANNELS) == 2) {
            bytes = (int32_t)(data / 30 * 112);
            sound_room(c, (uint32_t)bytes);
            int16_t *out = (int16_t *)PTR(c, C_SWRITE);
            eavideo_xa_decode(quarter(bytes), &pos, (int32_t *)VP(c, C_XA), (int32_t *)VP(c, C_XA + 8),
                              (int32_t *)VP(c, C_XA + 4), (int32_t *)VP(c, C_XA + 0xc), body + 0xc, &out);
        } else {
            bytes = (int32_t)(data / 15 * 112);
            sound_room(c, (uint32_t)bytes);
            u8 *out = PTR(c, C_SWRITE);
            xa_mono(quarter(bytes), &pos, VP(c, C_XA), VP(c, C_XA + 8), body + 0xc, &out);
        }
    } else if (comp == 10) {
        bytes = (int32_t)((uint32_t)size << 2);
        sound_room(c, (uint32_t)bytes);
        ima_decode(body, PTR(c, C_SWRITE), size, VP(c, C_IMA), VP(c, C_IMA + 8));
    }
    drop_body(&b);
    if (I32(c, C_FILL) == 2) I32(p, P_NO_VIDEO_SEQ) = 1;
    if (I32(p, P_NO_VIDEO_SEQ)) InterlockedIncrement_(VP(c, C_VSEQ));
    int32_t slot = I32(c, C_SWRITTEN) % SLOTS * 16;
    I32(c, C_SQUEUE + slot) = (int32_t)(uintptr_t)PTR(c, C_SWRITE);
    I32(c, C_SQUEUE + slot + 4) = bytes;
    I32(c, C_SQUEUE + slot + 8) = I32(c, C_VSEQ);
    I32(c, C_SQUEUE + slot + 0xc) = I32(c, C_SCHUNKS);
    PTR(c, C_SWRITE) += bytes;
    InterlockedIncrement_(VP(c, C_SWRITTEN));
    InterlockedIncrement_(VP(c, C_SPENDING));
    InterlockedIncrement_(VP(c, C_SCHUNKS));
    return 2;
}

// 0x5ca6c0: the sound header: the format from its tags. 0, -1 at the end of the file, -2 on an error.
static int FAST ea_read_header(u8 *c, int32_t size) {
    struct body b;
    long n = read_body(c, &b, size);
    if (n == 0 || n == -1) {
        drop_body(&b);
        return n == 0 ? -1 : -2;
    }
    eacontainer_parse_header(b.p, (int32_t *)VP(c, C_CHANNELS));
    drop_body(&b);
    return 0;
}

// 0x5c9ec0: the next chunk read and handled by its id (eacontainer_chunk_kind). Its answer: the handler's (1 a video
// chunk, 2 a sound chunk, 0 a header), 4 a chunk skipped, -1 at the end (of the file: marked; or an end chunk), -2 on
// an error or an unknown chunk.
static int FAST ea_read_chunk(u8 *c) {
    u8 *p = PARAMS(c);
    u8 head[8];
    long n = mmioRead_(PTR(p, P_MMIO), head, 8);
    if (n == 0) {
        I32(c, C_EOF) = 1;
        return -1;
    }
    if (n == -1 || n != 8) return -2;
    uint32_t id, len;
    memcpy(&id, head, 4);
    memcpy(&len, head + 4, 4);
    int32_t size = (int32_t)(len - 8);
    int kind = eacontainer_chunk_kind(id);
    if (kind >= 1 && kind <= 7) return ea_read_video(c, size, kind);
    switch (kind) {
    case EAC_HEADER: return ea_read_header(c, size);
    case EAC_SOUND: return I32(p, P_HAS_SOUND) ? ea_read_sound(c, size) : -2;
    case EAC_END: return -1;
    case EAC_SKIP: {
        struct body b;
        read_body(c, &b, size);
        drop_body(&b);
        return 4;
    }
    case EAC_SEAD: {
        struct body b;
        n = read_body(c, &b, size);
        drop_body(&b);
        if (n == 0) {
            I32(c, C_EOF) = 1;
            return -1;
        }
        if (n == -1) return -2;
        I32(c, C_BITS) = 16, I32(c, C_CHANNELS) = 2, I32(c, C_RATE) = 22050, I32(c, C_COMPRESSION) = 10;
        return 0;
    }
    default: return -2;
    }
}

// Back to the first sound chunk (flag 0x8000, a looping movie) or the reading stopped.
static void loop_or_stop(u8 *c) {
    u8 *p = PARAMS(c);
    if (U32(p, P_FLAGS) & F_LOOP) {
        Sleep_(0);
        mmioSeek_(PTR(p, P_MMIO), I32(c, C_LOOP_POS), 0);
        I32(c, C_FILL) = ea_read_chunk(c);
    } else {
        I32(c, C_FILL) = -1;
    }
}

// 0x5ca970: one step of reading ahead: while fewer than 22 chunks of each kind wait, a chunk, and after a video chunk
// the sound chunk with it (a second video chunk there means the movie has no sound left: the stream's sound is turned
// off), after a sound chunk another one (unless the sound alone counts the sequence and its queue is full). At the
// end of the file the reading stops, or starts again from the first sound chunk.
static void FAST ea_fill(u8 *c) {
    u8 *p = PARAMS(c);
    if (I32(c, C_FILL) == -1) loop_or_stop(c);
    if (I32(c, C_FILL) == -1) return;
    if (I32(c, C_SPENDING) >= 22 || I32(c, C_VPENDING) >= 22) return;
    int r = ea_read_chunk(c);
    I32(c, C_LAST_READ) = r;
    if (r == -1) {
        loop_or_stop(c);
    } else if (r == 1) {
        if (!I32(p, P_HAS_SOUND)) return;
        r = ea_read_chunk(c);
        I32(c, C_FILL) = r;
        if (r == 1) I32(p, P_HAS_SOUND) = 0;
    } else if (r == 2) {
        if (I32(p, P_NO_VIDEO_SEQ) && I32(c, C_SPENDING) >= 22) return;
        I32(c, C_FILL) = ea_read_chunk(c);
    }
}

// ---- Sound --------------------------------------------------------------------------------------------------

// 0x5ce340: the sound objects (flag 0x800000): the caller's DirectSound object, or one made for the window; its caps'
// 16-bit primary bit; the size of the buffer to make: the caller's primary buffer's (flag 0x400000) or 32 KB.
static int FAST ea_sound_setup(u8 *c) {
    u8 *p = PARAMS(c);
    if (!(U32(p, P_FLAGS) & F_SOUND)) return 0;
    if (!PTR(p, P_DSOUND)) {
        I32(c, C_OWN_DSOUND) = 1;
        void *hwnd = PTR(p, P_HWND);
        if (DirectSoundCreate_(NULL, (void *)VP(p, P_DSOUND), NULL) == 0) {
            if (COM2(PTR(p, P_DSOUND), 0x18, hwnd, 2) != 0) {
                COM0(PTR(p, P_DSOUND), 8);
                PTR(p, P_DSOUND) = NULL;
            }
        } else {
            PTR(p, P_DSOUND) = NULL;
        }
    }
    if (!PTR(p, P_DSOUND)) {
        PTR(p, P_DSPRIMARY) = NULL;
        return 0;
    }
    uint32_t caps[0x18] = {0x60};
    COM1(PTR(p, P_DSOUND), 0x10, caps);
    I32(c, C_PRIMARY16) = (int32_t)(caps[1] >> 5 & 1);
    if (U32(p, P_FLAGS) & F_DSPRIMARY && PTR(p, P_DSPRIMARY)) {
        uint32_t bc[5] = {0x14, 0, 0, 0, 0};
        COM1(PTR(p, P_DSPRIMARY), 0xc, bc);
        I32(c, C_BUFBYTES) = (int32_t)bc[2];
        return 0;
    }
    I32(c, C_BUFBYTES) = 0x8000;
    return 0;
}

// 0x5ce450: the sound objects the player made let go.
static int FAST ea_sound_release(u8 *c) {
    u8 *p = PARAMS(c);
    if (!(U32(p, P_FLAGS) & F_SOUND)) return 0;
    if (I32(c, C_OWN_PRIMARY) && PTR(p, P_DSPRIMARY)) {
        COM0(PTR(p, P_DSPRIMARY), 8);
        PTR(p, P_DSPRIMARY) = NULL;
    }
    if (I32(c, C_OWN_DSOUND) && PTR(p, P_DSOUND)) {
        COM0(PTR(p, P_DSOUND), 8);
        PTR(p, P_DSOUND) = NULL;
    }
    return 0;
}

// 0x5ce4b0: the sound started: a looping buffer of 16-bit stereo at the stream's rate (its volume set with flag
// 0x2000), or, without DirectSound or when the buffer fails, a made-up clock over a 32 KB buffer that the sound thread
// advances by 10 ms of sound each pass.
static int FAST ea_sound_start(u8 *c) {
    u8 *p = PARAMS(c);
    if (PTR(p, P_DSOUND)) {
        uint8_t wfx[0x14] = {0};
        uint32_t rate = (uint32_t)I32(c, C_RATE), avg = rate << 2;
        uint16_t tag = 1, ch = 2, align = 4, bits = 16;
        memcpy(wfx, &tag, 2), memcpy(wfx + 2, &ch, 2), memcpy(wfx + 4, &rate, 4), memcpy(wfx + 8, &avg, 4);
        memcpy(wfx + 0xc, &align, 2), memcpy(wfx + 0xe, &bits, 2);
        uint32_t desc[5] = {0x14, 0x100e0, (uint32_t)I32(c, C_BUFBYTES), 0, (uint32_t)(uintptr_t)wfx};
        if (COM3(PTR(p, P_DSOUND), 0xc, desc, VP(p, P_DSBUF), 0) == 0) {
            COM1(PTR(p, P_DSBUF), 0x44, (uint32_t)I32(c, C_RATE));
            uint32_t bc[5] = {0x14, 0, 0, 0, 0};
            if (U32(p, P_FLAGS) & F_VOLUME) COM1(PTR(p, P_DSBUF), 0x3c, I32(p, P_VOLUME));
            if (COM1(PTR(p, P_DSBUF), 0xc, bc) == 0) {
                I32(c, C_FAKE) = 0;
                I32(c, C_BUFSIZE) = (int32_t)bc[2];
                I32(c, C_BUFPOS) = 0;
                if (COM3(PTR(p, P_DSBUF), 0x30, 0, 0, 1) == 0) {
                    I32(c, C_SOUND_ON) = 1;
                    return 0;
                }
            }
            COM0(PTR(p, P_DSBUF), 8);
        }
    }
    PTR(p, P_DSBUF) = NULL;
    I32(c, C_FAKE) = 1;
    I32(c, C_FAKE_POS) = 0;
    I32(c, C_BUFSIZE) = 0x8000;
    I32(c, C_BUFPOS) = 0;
    I32(c, C_SOUND_ON) = 1;
    return 0;
}

// 0x5ce620: the sound buffer let go.
static int FAST ea_sound_buffer_release(u8 *c) {
    u8 *p = PARAMS(c);
    if (PTR(p, P_DSBUF)) {
        COM0(PTR(p, P_DSBUF), 8);
        PTR(p, P_DSBUF) = NULL;
    }
    return 0;
}

// Lock, copy or clear, unlock: a stretch of the looping buffer at the write position.
static long sound_lock(u8 *p, int32_t pos, int32_t bytes, u8 **p1, uint32_t *n1, u8 **p2, uint32_t *n2) {
    return COM7(PTR(p, P_DSBUF), 0x2c, pos, bytes, p1, n1, p2, n2, 0);
}

// 0x5cdfa0: the sound thread. Every 10 ms while the run word stays set (the stop clears it, and the thread's own
// exchange then sets it again to answer): once the sound is on, the play cursor (or the made-up clock) is compared
// with the write position, and when there is room for the next queued sound chunk it is copied into the buffer (the
// lock retried after a restore until it succeeds) and the frame clock set to its video sequence number; with nothing
// queued the room is cleared to silence and the clock counted on.
static void ea_sound_thread(u8 *c) {
    Sleep_(10);
    if (InterlockedExchange_(VP(c, C_SRUN), 1) != 0) {
        do {
            if (I32(c, C_SOUND_ON)) {
                u8 *p = PARAMS(c);
                int32_t play;
                if (I32(c, C_FAKE)) {
                    I32(c, C_FAKE_POS) = I32(c, C_FAKE_POS) + 0x372;
                    if (I32(c, C_FAKE_POS) >= I32(c, C_BUFSIZE)) I32(c, C_FAKE_POS) = I32(c, C_FAKE_POS) - I32(c, C_BUFSIZE);
                    play = I32(c, C_FAKE_POS);
                } else {
                    int32_t write;
                    COM2(PTR(p, P_DSBUF), 0x10, &play, &write);
                }
                int32_t room = I32(c, C_BUFPOS) < play ? play - I32(c, C_BUFPOS) : play - I32(c, C_BUFPOS) + I32(c, C_BUFSIZE);
                int32_t slot = C_SQUEUE + I32(c, C_SREAD) % SLOTS * 16;
                if (room >= I32(c, slot + 4)) {
                    u8 *p1, *p2;
                    uint32_t n1, n2;
                    if (I32(c, C_SPENDING)) {
                        if (!I32(c, C_FAKE)) {
                            while (sound_lock(p, I32(c, C_BUFPOS), I32(c, slot + 4), &p1, &n1, &p2, &n2) != 0)
                                COM0(PTR(p, P_DSBUF), 0x50);
                            u8 *src = PTR(c, slot);
                            memcpy(p1, src, n1);
                            if (n2) memcpy(p2, src + n1, n2);
                            COM4(PTR(p, P_DSBUF), 0x4c, p1, n1, p2, n2);
                        }
                        I32(c, C_BUFPOS) = (I32(c, C_BUFPOS) + I32(c, slot + 4)) % I32(c, C_BUFSIZE);
                        InterlockedIncrement_(VP(c, C_SREAD));
                        InterlockedExchange_(VP(c, C_CLOCK), I32(c, slot + 8));
                        InterlockedDecrement_(VP(c, C_SPENDING));
                        I32(c, slot) = 0;
                        I32(c, slot + 4) = 0;
                    } else {
                        if (!I32(c, C_FAKE) && sound_lock(p, I32(c, C_BUFPOS), room, &p1, &n1, &p2, &n2) == 0) {
                            memset(p1, 0, n1);
                            if (n2) memset(p2, 0, n2);
                            COM4(PTR(p, P_DSBUF), 0x4c, p1, n1, p2, n2);
                        }
                        I32(c, C_BUFPOS) = (I32(c, C_BUFPOS) + room) % I32(c, C_BUFSIZE);
                        InterlockedIncrement_(VP(c, C_CLOCK));
                    }
                }
            }
            InterlockedIncrement_(VP(c, C_STICKS));
            Sleep_(10);
        } while (InterlockedExchange_(VP(c, C_SRUN), 1) != 0);
    }
    crt_endthread();
}
static void UI_CDECL ea_sound_thread_entry(u8 *c) { ea_sound_thread(c); }

// 0x5ce2b0: the sound thread started (raised priority). 1 when _beginthread answered 0 (it answers -1 on failure).
static int FAST ea_sound_thread_start(u8 *c) {
    InterlockedExchange_(VP(c, C_SRUN), 1);
    uintptr_t h = crt_beginthread(game_va(SOUND_THREAD), 0, c);
    I32(c, C_STHREAD) = (int32_t)h;
    SetThreadPriority_((void *)h, 2);
    return I32(c, C_STHREAD) == 0;
}

// 0x5ce2f0: the sound thread stopped: its run word cleared, then waited on until the thread's last exchange sets it
// again. 1 when there was no thread.
static int FAST ea_sound_thread_stop(u8 *c) {
    if (!I32(c, C_STHREAD)) return 1;
    InterlockedExchange_(VP(c, C_SRUN), 0);
    if (InterlockedExchange_(VP(c, C_SRUN), 0) == 0)
        do Sleep_(10);
        while (InterlockedExchange_(VP(c, C_SRUN), 0) == 0);
    return 0;
}

// ---- Screen -------------------------------------------------------------------------------------------------

// A DirectDraw surface's "lost" test, and its restore when lost: nonzero when the surface is lost and could not be
// restored.
static int lost(void *s) { return COM0(s, 0x60) == DDERR_SURFACELOST && COM0(s, 0x6c) != 0; }

// 0x5cc860: an overlay surface of `w` by `h` in the FOURCC format made, its second interface queried and given the
// destination colour key 1. 0 and the interface in *out, or 1.
static int FAST ea_create_overlay(void *dd, void **out, int32_t w, int32_t h, uint32_t fourcc) {
    uint32_t d[0x1b] = {0};
    void *surf, *s2;
    d[3] = (uint32_t)w, d[2] = (uint32_t)h, d[0x50 / 4] = fourcc;
    d[0] = 0x6c, d[1] = 0x1007, d[0x68 / 4] = 0x80, d[0x48 / 4] = 0x20, d[0x4c / 4] = 4;
    if (COM3(dd, 0x18, d, &surf, 0) != 0) return 1;
    if (COM2(surf, 0, IID_SURFACE2, &s2) == 0) {
        uint32_t key[2] = {1, 1};
        if (COM2(s2, 0x74, 4, key) == 0) {
            *out = s2;
            return 0;
        }
    }
    COM0(surf, 8);
    return 1;
}

// 0x5cdad0: the same as an offscreen surface in video memory, with no colour key.
static int FAST ea_create_offscreen(void *dd, void **out, int32_t w, int32_t h, uint32_t fourcc) {
    uint32_t d[0x1b] = {0};
    void *surf, *s2;
    d[3] = (uint32_t)w, d[2] = (uint32_t)h, d[0x50 / 4] = fourcc;
    d[0] = 0x6c, d[1] = 0x1007, d[0x68 / 4] = 0x4040, d[0x48 / 4] = 0x20, d[0x4c / 4] = 4;
    if (COM3(dd, 0x18, d, &surf, 0) != 0) return 1;
    if (COM2(surf, 0, IID_SURFACE2, &s2) == 0) {
        *out = s2;
        return 0;
    }
    COM0(surf, 8);
    return 1;
}

// 0x5cbae0: the overlay shown at the frame's place on the primary surface (stretched in y), or hidden. 0, or 1 when
// the update failed (an invalid argument falls back to mode 1; a lost surface is restored).
static int FAST ea_overlay_update(u8 *c, int show) {
    u8 *p = PARAMS(c);
    uint32_t fx[0xe] = {0x38};
    uint32_t flags = 0x200;
    if (show) flags = 0x84000, fx[0xc] = 1;
    int32_t dst[4] = {I32(c, C_X), I32(c, C_Y), I32(c, C_W) + I32(c, C_X), I32(c, C_H) + I32(c, C_Y)};
    int32_t src[4] = {0, 0, I32(p, P_WIDTH) - 1, I32(p, P_HEIGHT) - 1};
    long r = COM5(PTR(p, P_SURF), 0x84, src, PTR(p, P_PRIMARY), dst, flags, fx);
    if (r == 0) return 0;
    if (r == E_INVALIDARG_) {
        I32(c, C_MODE) = 1;
        return 1;
    }
    if (r == DDERR_SURFACELOST) COM0(PTR(p, P_SURF), 0x6c);
    return 1;
}

// 0x5cbbc0: after a frame, the drawing surface and its twin swapped (mode 1), and in direct-buffer mode the caller's
// two buffers.
static void FAST ea_swap(u8 *c) {
    u8 *p = PARAMS(c);
    if (PTR(p, P_SURF2) && I32(c, C_MODE) == 1) {
        u8 *t = PTR(p, P_SURF);
        PTR(p, P_SURF) = PTR(p, P_SURF2);
        PTR(p, P_SURF2) = t;
    }
    if (U32(p, P_FLAGS) & F_DIRECT) {
        u8 *t = PTR(p, P_TARGET2);
        PTR(p, P_TARGET2) = PTR(p, P_TARGET);
        PTR(p, P_TARGET) = t;
    }
}

// 0x5cbe30: the screen set up for the stream: the second DirectDraw interface (queried from the first if the caller
// gave none), the mode (2 overlay or 4 YUY2 offscreen when flag 0x200 is set and the caps and the caller's wish allow,
// else 1), the primary surface's size and pixel format (unless in direct-buffer mode, where the caller gives the
// format), an 8-bit palette, the default quality, the colour tables and the clamp.
static void FAST ea_stream_setup(u8 *c) {
    u8 *p = PARAMS(c);
    if (I32(p, P_NO_VIDEO_SEQ)) return;
    if (!PTR(p, P_DD2) && PTR(p, P_DD)) {
        I32(c, C_OWN_DD2) = 1;
        COM2(PTR(p, P_DD), 0, IID_DDRAW2, VP(p, P_DD2));
    }
    int32_t mode = 1;
    if (U32(p, P_FLAGS) & F_OVERLAY_TRY) {
        uint32_t hw[0x5b] = {0x16c}, hel[0x5b] = {0x16c};
        if (COM2(PTR(p, P_DD2), 0x2c, hw, hel) == 0) {
            uint32_t caps = hw[1], want = U32(p, P_CAPS);
            if (want & 2 && caps & 0x2000 && caps & 0x4000)
                mode = 2;
            else if (want & 4 && caps & 0x100 && caps & 0x200)
                mode = 4;
        }
    }
    I32(c, C_MODE) = mode;
    PTR(p, P_SURF) = NULL;
    PTR(p, P_SURF2) = NULL;
    if (!(U32(p, P_FLAGS) & F_DIRECT)) {
        uint32_t d[0x1b] = {0x6c};
        if (COM1(PTR(p, P_PRIMARY), 0x58, d) == 0) {
            I32(c, C_SCREEN_W) = (int32_t)d[3];
            I32(c, C_SCREEN_H) = (int32_t)d[2];
        }
        if (PTR(p, P_PRIMARY)) {
            uint32_t pf[8] = {0x20};
            COM1(PTR(p, P_PRIMARY), 0x54, pf);
            if (pf[3] == 8) {
                I32(p, P_DEPTH) = 8;
            } else {
                uint32_t r = pf[4], g = pf[5], b = pf[6];
                int n = 0;
                for (int i = 0; i < 31; i++) n += (r >> i) & 1;
                I32(p, P_FMT) = n;
                n = 0;
                for (int i = 0; i < 31; i++) n += (g >> i) & 1;
                I32(p, P_FMT + 4) = n;
                I32(p, P_FMT + 8) = eavideo_bit_count(b);
                int s = 0;
                for (int32_t m = (int32_t)r; !(m & 1); m >>= 1) s++;
                I32(p, P_FMT + 0xc) = s;
                s = 0;
                for (int32_t m = (int32_t)g; !(m & 1); m >>= 1) s++;
                I32(p, P_FMT + 0x10) = s;
                s = 0;
                for (int32_t m = (int32_t)b; !(m & 1); m >>= 1) s++;
                I32(p, P_FMT + 0x14) = s;
                I32(p, P_DEPTH) = I32(p, P_FMT) + I32(p, P_FMT + 8) + I32(p, P_FMT + 4);
                I32(p, P_FMT + 0x18) = (int32_t)(b | g | r);
            }
        }
        if (I32(p, P_DEPTH) == 8 && !(U32(p, P_FLAGS) & F_OWN_PALETTE)) {
            PTR(p, P_ENTRIES) = crt_malloc(0x400);
            COM4(PTR(p, P_DD2), 0x14, 0x44, PTR(p, P_ENTRIES), VP(p, P_PALETTE), 0);
            memset(PTR(p, P_ENTRIES), 0, 0x400);
            COM1(PTR(p, P_PRIMARY), 0x7c, PTR(p, P_PALETTE));
        }
    }
    if (!(U32(p, P_FLAGS) & F_FIXED_QUALITY)) I32(p, P_QUALITY) = 100;
    int32_t depth = I32(p, P_DEPTH);
    if (depth == 16 || depth == 15)
        eavideo_tables16(0xff, I32(p, P_FMT), I32(p, P_FMT + 4), I32(p, P_FMT + 8), I32(p, P_FMT + 0xc),
                         I32(p, P_FMT + 0x10), I32(p, P_FMT + 0x14));
    else
        eavideo_tables32(0xff);
    eavideo_tables_rgb((const int32_t *)(p + P_FMT), c);
    int32_t *clip = game_at(0x9c5f2c);
    for (int32_t v = -0x200; v < 0x200; v++) clip[(v - 0x180) & 0x3ff] = (v < -0x80 ? -0x80 : v > 0x7f ? 0x7f : v) + 0x80;
    I32(c, C_READY) = 1;
}

// 0x5cc710: what the set-up and the frames made, let go: the frame buffers, the overlay hidden (mode 2), the palette
// (unless the caller's), the drawing surfaces (unless in direct-buffer mode) and the second DirectDraw interface if
// the set-up queried it.
static void FAST ea_teardown(u8 *c) {
    if (!I32(c, C_READY)) return;
    static const int bufs[] = {0x648, 0x64c, 0x650, 0x638, 0x63c, 0x644, 0x640};
    for (int i = 0; i < 7; i++)
        if (PTR(c, bufs[i])) {
            crt_free(PTR(c, bufs[i]));
            PTR(c, bufs[i]) = NULL;
        }
    if (I32(c, C_MODE) == 2) ea_overlay_update(c, 0);
    u8 *p = PARAMS(c);
    if (PTR(p, P_PALETTE) && !(U32(p, P_FLAGS) & F_OWN_PALETTE)) {
        COM0(PTR(p, P_PALETTE), 8);
        PTR(p, P_PALETTE) = NULL;
    }
    if (PTR(p, P_SURF2) && !(U32(p, P_FLAGS) & F_DIRECT)) {
        COM0(PTR(p, P_SURF2), 8);
        PTR(p, P_SURF2) = NULL;
    }
    if (PTR(p, P_SURF) && !(U32(p, P_FLAGS) & F_DIRECT)) {
        COM0(PTR(p, P_SURF), 8);
        PTR(p, P_SURF) = NULL;
    }
    if (I32(c, C_OWN_DD2)) {
        COM0(PTR(p, P_DD2), 8);
        PTR(p, P_DD2) = NULL;
        I32(c, C_OWN_DD2) = 0;
    }
    I32(c, C_READY) = 0;
}

// The surfaces the pump draws into, made the first time it needs them: with flag 0x400 and an overlay mode, the YUY2
// overlay (mode 2: with its frame buffer, and the frame's place on the primary filled with the colour key) or offscreen
// surface (mode 4), falling back to mode 1 when they can't be made; without the flag, two offscreen surfaces.
static void make_surfaces(u8 *c) {
    u8 *p = PARAMS(c);
    if (U32(p, P_FLAGS) & F_OVERLAY) {
        if (I32(c, C_MODE) == 1 || PTR(p, P_SURF)) return;
        uint32_t codes[0x40], count = 0x40;
        if (COM2(PTR(p, P_DD2), 0x34, &count, codes) != 0) {
            I32(c, C_MODE) = 1;
        } else if (I32(c, C_MODE) == 4) {
            if (ea_create_offscreen(PTR(p, P_DD2), (void **)VP(p, P_SURF), I32(p, P_WIDTH), I32(p, P_HEIGHT), 0x32595559))
                I32(c, C_MODE) = 1;
        } else if (ea_create_overlay(PTR(p, P_DD2), (void **)VP(p, P_SURF), I32(p, P_WIDTH), I32(p, P_HEIGHT),
                                     0x32595559)) {
            I32(c, C_MODE) = 1;
        } else {
            PTR(c, C_YUY2) = crt_malloc((size_t)(I32(p, P_WIDTH) * I32(p, P_HEIGHT) * 2));
            uint32_t fx[0x19] = {0x64};
            fx[0x50 / 4] = 1;
            int32_t r[4] = {I32(c, C_X), I32(c, C_Y), I32(c, C_W) + I32(c, C_X), I32(c, C_H) + I32(c, C_Y)};
            COM5(PTR(p, P_PRIMARY), 0x14, r, 0, 0, 0x1000400, fx);
            I32(c, C_OVERLAY_DIRTY) = 1;
        }
        return;
    }
    if (PTR(p, P_SURF)) return;
    uint32_t d[0x1b] = {0};
    void *surf;
    d[1] = 7;
    d[0x68 / 4] = U32(p, P_FLAGS) & 0x180 ? 0x840 : 0x40;
    d[3] = (uint32_t)I32(p, P_WIDTH);
    d[2] = (uint32_t)I32(p, P_HEIGHT);
    if (U32(p, P_FLAGS) & F_PIXEL_DOUBLE) d[3] = (uint32_t)I32(p, P_WIDTH) * 2;
    if (COM3(PTR(p, P_DD2), 0x18, d, &surf, 0) != 0) return;
    COM2(surf, 0, IID_SURFACE2, VP(p, P_SURF));
    if (COM3(PTR(p, P_DD2), 0x18, d, &surf, 0) != 0) return;
    COM2(surf, 0, IID_SURFACE2, VP(p, P_SURF2));
}

// TGQ's frame (type 3; no movie of the game has one): its quantizer, then each 16x16 macroblock by its code byte: a
// coded block (over 12) or a fill of 3, 6 or 12 bytes, into a 32-bit or 16-bit target.
static void tgq_frame(u8 *c, const u8 *data, u8 *target, int32_t pitch) {
    u8 *p = PARAMS(c);
    eacontainer_tgq_qtable(I32(c, C_QUALITY), game_at(0x691f4c), game_at(0x9c5820));
    int wide = U32(p, P_FLAGS) & F_PIXEL_DOUBLE;
    u8 *row = target + I32(c, C_Y) * pitch + I32(c, C_X) * (wide ? 4 : 2);
    if (U32(p, P_FLAGS) & 0x30) pitch += pitch;
    const u8 *s = data + 8;
    for (uint32_t y = 0; y < (uint32_t)I32(p, P_HEIGHT); y += 16) {
        u8 *cur = row;
        for (uint32_t x = 0; x < (uint32_t)I32(p, P_WIDTH); x += 16, cur += wide ? 0x40 : 0x20) {
            uint32_t code = *s++;
            if (code > 12) {
                (wide ? tgq_block32 : tgq_block16)(s, cur, pitch);
            } else if (code == 3 || code == 6 || code == 12) {
                int a[6];
                if (code == 3) a[0] = a[1] = a[2] = a[3] = s[0], a[4] = s[1], a[5] = s[2];
                else if (code == 6) for (int i = 0; i < 6; i++) a[i] = s[i];
                else for (int i = 0; i < 6; i++) a[i] = s[2 * i];
                (wide ? tgq_fill32 : tgq_fill16)(a[0], a[1], a[2], a[3], a[4], a[5], cur, pitch);
            }
            s += code;
        }
        row += wide ? ((uint32_t)pitch >> 2) << 6 : ((uint32_t)pitch >> 1) << 5;
    }
}

// 0x5cc940: the frame pump: the queued video chunk `rec` decoded into the target. The frame's size from its header
// (TGQ, TQI and MAD; TGV's key frame reads its own), its place (eacontainer_place), the target: the caller's buffers
// (direct-buffer mode), or a surface made if needed, restored if lost and locked (the YUY2 frame buffer in overlay
// mode); then the codec by type, and the surface unlocked.
static void FAST ea_frame(u8 *c, const int32_t *rec) {
    u8 *p = PARAMS(c);
    const u8 *data = (const u8 *)(uintptr_t)rec[0];
    int32_t type = rec[3];
    uint32_t d[0x1b] = {0x6c};
    u8 *target = NULL, *target2 = NULL;
    int32_t pitch = 0;
    I32(c, C_TYPE) = type;
    switch (type) {
    case 1: tgv_key(c, data); break;
    case 3:
    case 4:
        I32(p, P_WIDTH) = *(const int16_t *)data;
        I32(p, P_HEIGHT) = *(const int16_t *)(data + 2);
        I32(c, C_QUALITY) = data[4];
        if (type == 4) I32(c, C_FIELD) = data[7] & 2, I32(c, C_FIELD2) = data[7] & 1;
        break;
    case 5:
    case 6:
    case 7:
        I32(p, P_WIDTH) = *(const int16_t *)(data + 8);
        I32(p, P_HEIGHT) = *(const int16_t *)(data + 0xa);
        break;
    default: break;
    }
    int32_t place[4];
    eacontainer_place(U32(p, P_FLAGS), I32(c, C_SCREEN_W), I32(c, C_SCREEN_H), I32(p, P_WIDTH), I32(p, P_HEIGHT),
                      (const int32_t *)VP(p, P_OFFSETS), (const int32_t *)VP(p, P_FORCED), place);
    I32(c, C_W) = place[0], I32(c, C_H) = place[1], I32(c, C_X) = place[2], I32(c, C_Y) = place[3];
    uint32_t flags = U32(p, P_FLAGS);
    if (flags & F_DIRECT) {
        target = PTR(p, P_TARGET);
        pitch = I32(p, P_WIDTH) * 2;
        target2 = PTR(p, P_TARGET2);
        if (flags & F_PIXEL_DOUBLE) pitch += pitch;
    } else {
        make_surfaces(c);
        if (PTR(p, P_PRIMARY) && U32(p, P_FLAGS) & F_RESTORE_PRIMARY && lost(PTR(p, P_PRIMARY))) return;
        if (PTR(p, P_BACK) && U32(p, P_FLAGS) & F_BACK && lost(PTR(p, P_BACK))) return;
        if (PTR(p, P_SURF) && COM0(PTR(p, P_SURF), 0x60) == DDERR_SURFACELOST) {
            if (COM0(PTR(p, P_SURF), 0x6c) != 0) return;
            I32(c, C_MODE) = 2;
            I32(c, C_OVERLAY_DIRTY) = 1;
        }
        if (PTR(p, P_SURF2) && lost(PTR(p, P_SURF2))) return;
        void *s = NULL;
        switch (I32(c, C_MODE)) {
        case 4: s = PTR(p, P_SURF); break;
        case 2:
            target = target2 = PTR(c, C_YUY2);
            pitch = I32(p, P_WIDTH) * 2;
            break;
        case 1:
            s = !(U32(p, P_FLAGS) & F_OVERLAY)    ? PTR(p, P_SURF)
                : U32(p, P_FLAGS) & F_BACK ? PTR(p, P_BACK)
                                          : PTR(p, P_PRIMARY);
            break;
        default: break;
        }
        if (s) {
            if (COM4(s, 0x64, 0, d, 1, 0) != 0) return;
            target = target2 = (u8 *)(uintptr_t)d[0x24 / 4];
            pitch = (int32_t)d[0x10 / 4];
        }
    }
    switch (I32(c, C_TYPE)) {
    case 1:
        tgv_unpack(c, data);
        if (I32(p, P_DEPTH) != 8) tgv_palette(c);
        tgv_draw(c, target, target2, pitch);
        break;
    case 2:
        tgv_inter(c, data);
        tgv_draw(c, target, target2, pitch);
        break;
    case 3: tgq_frame(c, data, target, pitch); break;
    case 4:
        eavideo_tqi_qtable((int32_t *)(c + C_QTABLE), I32(c, C_QUALITY));
        if (I32(c, C_MODE) != 1) {
            eavideo_tqi_yuy2(c, (uint32_t)(uintptr_t)(data + 8), target, (int)(uintptr_t)target2, pitch);
        } else if (!(U32(p, P_FLAGS) & F_PIXEL_DOUBLE) && (uint32_t)I32(p, P_DEPTH) <= 16) {
            u8 *dst = target + I32(c, C_Y) * pitch + I32(c, C_X) * 2;
            if (U32(p, P_FLAGS) & 0x30) pitch += pitch;
            eavideo_tqi16(c, (uint32_t)(uintptr_t)(data + 8), dst, (int)(uintptr_t)target2, pitch);
        } else {
            u8 *dst = target + I32(c, C_Y) * pitch + I32(c, C_X) * 4;
            if (U32(p, P_FLAGS) & 0x30) pitch += pitch;
            eavideo_tqi32(c, (uint32_t)(uintptr_t)(data + 8), dst, (int)(uintptr_t)target2, pitch);
        }
        break;
    case 5:
    case 6:
    case 7: mad_frame(c, data, target, pitch, I32(c, C_TYPE)); break;
    default: break;
    }
    flags = U32(p, P_FLAGS);
    if (flags & F_DIRECT) return;
    if (I32(c, C_MODE) == 1) {
        if (!(flags & F_OVERLAY)) {
            if (COM1(PTR(p, P_SURF), 0x80, 0)) I32(c, C_FAILS_SURF)++;
        } else if (flags & F_BACK) {
            if (COM1(PTR(p, P_BACK), 0x80, 0)) I32(c, C_FAILS_BACK)++;
        } else {
            if (COM1(PTR(p, P_PRIMARY), 0x80, 0)) I32(c, C_FAILS_PRIMARY)++;
        }
    } else if (I32(c, C_MODE) == 4) {
        if (COM1(PTR(p, P_SURF), 0x80, 0)) I32(c, C_FAILS_SURF)++;
    }
}

// The blit of the frame's rectangle from the drawing surface to `dst` (DDBLT_WAIT).
static void blit(u8 *p, void *dst, const int32_t *dr, const int32_t *sr) {
    COM5(dst, 0x14, dr, PTR(p, P_SURF), sr, 0x1000000, 0);
}

// 0x5cb6c0: the frame shown (nothing in direct-buffer mode): mode 4 blits the YUY2 surface to the frame's place
// (waiting for the vertical blank with flag 0x1000; a failed blit falls back to mode 1), mode 2 copies the YUY2 frame
// buffer into the overlay (showing it first if it moved), mode 1 without flag 0x400 blits the drawing surface to the
// back buffer or primary, whole or row by row (flag 0x20: every other row; 0x10: each row twice). Then with flag
// 0x8000000 in mode 1 the primary is flipped, and in 8-bit modes the palette set from the stream's.
static void FAST ea_present(u8 *c) {
    u8 *p = PARAMS(c);
    uint32_t flags = U32(p, P_FLAGS);
    u8 *entries = PTR(p, P_ENTRIES);
    if (flags & F_DIRECT) return;
    int32_t src[4] = {0, 0, I32(p, P_WIDTH) - 1, I32(p, P_HEIGHT) - 1};
    int32_t dst[4] = {I32(c, C_X), I32(c, C_Y), I32(c, C_W) + I32(c, C_X), I32(c, C_H) + I32(c, C_Y)};
    switch (I32(c, C_MODE)) {
    case 4:
        if (flags & F_VBLANK) COM2(PTR(p, P_DD2), 0x58, 1, 0);
        if (lost(PTR(p, P_SURF))) return;
        if (COM5(PTR(p, P_PRIMARY), 0x14, dst, PTR(p, P_SURF), src, 0x1000000, 0) != 0) I32(c, C_MODE) = 1;
        break;
    case 2: {
        if (!PTR(p, P_SURF)) break;
        if (I32(c, C_OVERLAY_DIRTY)) I32(c, C_OVERLAY_DIRTY) = ea_overlay_update(c, 1);
        uint32_t d[0x1b] = {0x6c};
        if (COM4(PTR(p, P_SURF), 0x64, 0, d, 1, 0) != 0) break;
        const uint32_t *s = (const uint32_t *)PTR(c, C_YUY2);
        uint32_t *o = (uint32_t *)(uintptr_t)d[0x24 / 4];
        int32_t pitch_words = (int32_t)d[0x10 / 4] / 4;
        uint32_t words = (uint32_t)I32(p, P_WIDTH) * 2 >> 2;
        for (uint32_t row = 0; row < (uint32_t)I32(p, P_HEIGHT); row++) {
            if (words)
                for (uint32_t k = 0; k < (words + 7) >> 3; k++)
                    for (int j = 0; j < 8; j++) o[k * 8 + j] = s[k * 8 + j];
            s += words;
            o += pitch_words;
        }
        COM1(PTR(p, P_SURF), 0x80, 0);
        break;
    }
    case 1: {
        if (flags & F_OVERLAY) break;
        void *surf = flags & F_BACK ? PTR(p, P_BACK) : PTR(p, P_PRIMARY);
        if (I32(p, P_DEPTH) == 8)
            for (int i = 0; i < 256; i++) {
                entries[4 * i] = p[P_PALDATA + 3 * i];
                entries[4 * i + 1] = p[P_PALDATA + 3 * i + 1];
                entries[4 * i + 2] = p[P_PALDATA + 3 * i + 2];
                entries[4 * i + 3] = 0;
            }
        if (lost(surf)) return;
        flags = U32(p, P_FLAGS);
        if (flags & 0x20) {
            for (uint32_t row = 0; row < (uint32_t)I32(p, P_HEIGHT); row += 2) {
                dst[1] = I32(c, C_Y) + (int32_t)row, dst[3] = dst[1] + 1;
                src[1] = (int32_t)(row >> 1), src[3] = src[1] + 1;
                blit(p, surf, dst, src);
            }
        } else if (flags & 0x10) {
            for (uint32_t row = 0; row < (uint32_t)I32(p, P_HEIGHT); row += 2) {
                dst[1] = I32(c, C_Y) + (int32_t)row, dst[3] = dst[1] + 1;
                src[1] = (int32_t)(row >> 1), src[3] = src[1] + 1;
                blit(p, surf, dst, src);
                dst[1] = I32(c, C_Y) + (int32_t)row + 1, dst[3] = I32(c, C_Y) + (int32_t)row + 2;
                blit(p, surf, dst, src);
            }
        } else {
            blit(p, surf, dst, src);
        }
        break;
    }
    default: break;
    }
    if (U32(p, P_FLAGS) & F_BACK && I32(c, C_MODE) == 1) {
        void *prim = PTR(p, P_PRIMARY);
        if (I32(p, P_DEPTH) == 8) {
            COM2(prim, 0x2c, 0, 1);
            COM4(PTR(p, P_PALETTE), 0x18, 0, 0, 0x100, entries);
            return;
        }
        long r = COM2(prim, 0x2c, 0, 1);
        if (r) OutputDebugStringA_(dderr_text((int32_t)r));
    }
}

// ---- Playing ------------------------------------------------------------------------------------------------

// One video chunk taken from the queue, if one is there: decoded and shown, or only decoded (a key frame) or dropped
// when the video is more than 2 frames behind; the frame callback asked (flag 0x40000; nonzero stops the movie); the
// slot freed and the drawing surfaces swapped. 1 when the callback stopped the movie.
static int next_frame(u8 *c, int32_t *rec) {
    u8 *p = PARAMS(c);
    if (!rec[0]) return 0;
    if (I32(p, P_BEHIND) <= 2) {
        ea_frame(c, rec);
        ea_present(c);
    } else if (rec[3] == 2 || rec[3] == 1 || rec[3] == 6 || rec[3] == 5) {
        ea_frame(c, rec);
    }
    if (U32(p, P_FLAGS) & F_CALLBACK && PTR(p, P_CALLBACK) && ((int (*)(void))(uintptr_t)PTR(p, P_CALLBACK))())
        return 1;
    rec[0] = 0;
    rec[1] = 0;
    InterlockedIncrement_(VP(c, C_VREAD));
    InterlockedDecrement_(VP(c, C_VPENDING));
    ea_swap(c);
    return 0;
}

// After a frame: the frames counted; 1 when the movie is over (no video left and no sound, or the sound buffer stopped
// or never looped); else, with sound, the wait until the sound's frame clock has caught up (3 ms at a time, at most
// about 150 times) and how far behind the video is.
static int after_frame(u8 *c) {
    u8 *p = PARAMS(c);
    InterlockedIncrement_(VP(p, P_FRAMES));
    if (I32(c, C_VPENDING) == 0) {
        if (!I32(p, P_HAS_SOUND) || !(U32(p, P_FLAGS) & F_SOUND)) return 1;
        if (I32(c, C_SPENDING) == 0) {
            void *b = PTR(p, P_DSBUF);
            if (!b) return 1;
            uint32_t status = 0;  // an unset stack word in the original, should GetStatus fail
            COM1(b, 0x24, &status);
            if (status & 4) COM3(PTR(p, P_DSBUF), 0x30, 0, 0, 0);
            if (!(status & 1)) return 1;
        }
    }
    if (!I32(p, P_HAS_SOUND)) return 0;
    int32_t target = I32(c, C_CLOCK) - 5, frames = I32(p, P_FRAMES);
    for (int i = 0; frames - target >= 1;) {
        Sleep_(0);
        Sleep_(3);
        target = I32(c, C_CLOCK) - 5;
        if (i++ > 150) break;
    }
    I32(p, P_BEHIND) = target - frames;
    if (I32(p, P_BEHIND) < 0) I32(p, P_BEHIND) = 0;
    return 0;
}

// The play loop shared by the thread and the whole-movie play, from the sound thread's start to the end: the state
// handshake (a pause waits in 20 ms steps), the reading ahead, the sound's start, a frame and the pacing.
static void play_loop(u8 *c) {
    u8 *p = PARAMS(c);
    I32(p, P_BEHIND) = 0;
    InterlockedExchange_(VP(p, P_STATE), ST_STARTED);
    I32(c, C_START) = (int32_t)GetTickCount_();
    for (;;) {
        int32_t old = InterlockedExchange_(VP(p, P_STATE), ST_PLAYING);
        int32_t *rec = (int32_t *)(c + C_VQUEUE + I32(c, C_VREAD) % SLOTS * 16);
        if (old == ST_PAUSED) {
            InterlockedExchange_(VP(p, P_STATE), old);
            do {
                Sleep_(20);
                old = InterlockedExchange_(VP(p, P_STATE), ST_PAUSED);
            } while (old == ST_PAUSED);
            InterlockedExchange_(VP(p, P_STATE), old);
        }
        if (old == ST_STOP) break;
        if (old != ST_PLAYING) continue;
        Sleep_(0);
        ea_fill(c);
        if (!I32(c, C_SOUND_ON) && I32(p, P_HAS_SOUND)) {
            ea_sound_start(c);
            I32(c, C_CLOCK) = 0;
        }
        if (next_frame(c, rec)) break;
        if (after_frame(c)) break;
    }
    I32(c, C_END) = (int32_t)GetTickCount_();
    ea_sound_thread_stop(c);
}

// The end of a play: the time it took, the file closed, the rings and sound objects and frame buffers let go, the
// state 6 and the context freed (its pointer in the parameter block cleared).
static void finish(u8 *c) {
    u8 *p = PARAMS(c);
    I32(p, P_DURATION) = I32(c, C_END) - I32(c, C_START);
    if (!(U32(p, P_FLAGS) & F_OWN_FILE) && PTR(p, P_MMIO)) mmioClose_(PTR(p, P_MMIO), 0);
    if (PTR(c, C_VRING)) crt_free(PTR(c, C_VRING));
    if (PTR(c, C_SRING)) crt_free(PTR(c, C_SRING));
    for (int i = 0; i < SLOTS; i++) I32(c, C_VQUEUE + 16 * i) = 0;
    if (I32(p, P_HAS_SOUND))
        for (int i = 0; i < SLOTS; i++) I32(c, C_SQUEUE + 16 * i) = 0;
    ea_sound_release(c);
    ea_teardown(c);
    InterlockedExchange_(VP(p, P_STATE), ST_FREED);
    InterlockedExchange_(VP(p, P_CTX), 0);
    crt_free(c);
}

// 0x5cae00: the file closed and the rings freed (their pointers kept), the queues emptied. 0.
static int FAST ea_close_file(u8 *c) {
    u8 *p = PARAMS(c);
    if (!(U32(p, P_FLAGS) & F_OWN_FILE) && PTR(p, P_MMIO)) mmioClose_(PTR(p, P_MMIO), 0);
    if (PTR(c, C_VRING)) crt_free(PTR(c, C_VRING));
    if (PTR(c, C_SRING)) crt_free(PTR(c, C_SRING));
    for (int i = 0; i < SLOTS; i++) I32(c, C_VQUEUE + 16 * i) = 0;
    if (I32(PARAMS(c), P_HAS_SOUND))
        for (int i = 0; i < SLOTS; i++) I32(c, C_SQUEUE + 16 * i) = 0;
    return 0;
}

// 0x5caab0: the play thread (its argument the parameter block): its priority (flags 0x30000), the sound thread, the
// play loop, the sound buffer let go, the state 5, and the clean-up; _endthread when started as a thread.
static void ea_thread(u8 *p) {
    u8 *c = PTR(p, P_CTX);
    uint32_t threaded = U32(PARAMS(c), P_FLAGS) & F_THREAD;
    if ((U32(PARAMS(c), P_FLAGS) & 0x30000) == 0x30000)
        SetThreadPriority_(GetCurrentThread_(), I32(PARAMS(c), P_PRIORITY));
    if (ea_sound_thread_start(c) == 0) play_loop(c);
    ea_sound_buffer_release(c);
    InterlockedExchange_(VP(PARAMS(c), P_STATE), ST_DONE);
    if (I32(c, C_THREADED)) {
        c = PTR(p, P_CTX);
        I32(PARAMS(c), P_DURATION) = I32(c, C_END) - I32(c, C_START);
        ea_close_file(c);
        ea_sound_release(c);
        ea_teardown(c);
        InterlockedExchange_(VP(PARAMS(c), P_STATE), ST_FREED);
        InterlockedExchange_(VP(PARAMS(c), P_CTX), 0);
        crt_free(c);
    }
    if (threaded) crt_endthread();
}
static void UI_CDECL ea_thread_entry(u8 *p) { ea_thread(p); }

// 0x5cb220: the whole movie played on the caller's thread (flag 0x10000 clear; its argument the parameter block): as
// the thread, without the clean-up.
static void FAST ea_play(u8 *p) {
    u8 *c = PTR(p, P_CTX);
    if ((U32(PARAMS(c), P_FLAGS) & 0x30000) == 0x30000)
        SetThreadPriority_(GetCurrentThread_(), I32(PARAMS(c), P_PRIORITY));
    if (ea_sound_thread_start(c) == 0) play_loop(c);
    ea_sound_buffer_release(c);
    InterlockedExchange_(VP(PARAMS(c), P_STATE), ST_DONE);
}

// 0x5cb050: the file opened (with mmio unless the caller opened it, flag 0x80000) with a 16 KB buffer; the first
// chunk's id peeked at (a sound header: the stream has sound); the queues emptied; the rings allocated and cleared; the
// counters cleared and the first chunks read ahead (21 sound chunks' worth with sound, else 20 video chunks). 0, 1 when
// the file can't be opened or buffered, 2 when a ring can't be allocated.
static int FAST ea_open_file(const char *path, u8 *c) {
    u8 *p = PARAMS(c);
    I32(c, C_EOF) = 0;
    if (!(U32(p, P_FLAGS) & F_OWN_FILE)) PTR(p, P_MMIO) = mmioOpenA_(path, NULL, 0);
    if (!PTR(p, P_MMIO)) return 1;
    if (mmioSetBuffer_(PTR(p, P_MMIO), NULL, 0x4000, 0)) return 1;
    uint32_t id = (uint32_t)(uintptr_t)path;
    mmioRead_(PTR(p, P_MMIO), &id, 4);
    mmioSeek_(PTR(p, P_MMIO), -4, 1);
    I32(p, P_HAS_SOUND) = id == 0x44414553 || id == 0x6c484353 || id == 0x684e5331;
    for (int i = 0; i < SLOTS; i++) I32(c, C_SQUEUE + 16 * i) = 0;
    for (int i = 0; i < SLOTS; i++) I32(c, C_VQUEUE + 16 * i) = 0;
    u8 *ring = crt_calloc(1, VRING_SIZE);
    PTR(c, C_VRING) = ring;
    PTR(c, C_VWRITE) = ring;
    if (!ring) return 2;
    ring = crt_calloc(1, SRING_SIZE);
    PTR(c, C_SRING) = ring;
    PTR(c, C_SWRITE) = ring;
    if (!ring) return 2;
    memset(PTR(c, C_VRING), 0, VRING_SIZE);
    memset(PTR(c, C_SRING), 0, SRING_SIZE);
    I32(c, C_VSEQ) = 0, I32(c, C_SCHUNKS) = 0, I32(c, C_VREAD) = 0, I32(c, C_VWRITTEN) = 0, I32(c, C_VPENDING) = 0,
    I32(c, C_SPENDING) = 0;
    I32(c, C_FILL) = 4;
    if (I32(p, P_HAS_SOUND)) {
        while (I32(c, C_SPENDING) < 21 && ea_read_chunk(c) != -1 && ea_read_chunk(c) != -1) {
        }
    } else {
        while (I32(c, C_VPENDING) < 20 && ea_read_chunk(c) != -1) {
        }
    }
    I32(p, P_NO_VIDEO_SEQ) = I32(c, C_VSEQ) == 0;
    return 0;
}

// 0x5cae80: a movie opened for the parameter block `p` (the window in its 0x9c): the context made and the file
// opened, the sound and the screen set up, and the movie either started on its thread (flag 0x10000: the parameter
// block once the thread has started, or 0) or played through and cleaned up (0).
static u8 *ea_open(const char *path, void *hwnd, u8 *p) {
    u8 *c = crt_calloc(1, CTX_SIZE);
    if (!c) return NULL;
    memset(c, 0, CTX_SIZE);
    PTR(c, 0) = p;
    PTR(p, P_HWND) = hwnd;
    if (ea_open_file(path, c)) {
        crt_free(c);
        return NULL;
    }
    PTR(p, P_CTX) = c;
    ea_sound_setup(c);
    ea_stream_setup(c);
    InterlockedExchange_(VP(p, P_STATE), 0);
    I32(PTR(p, P_CTX), C_THREADED) = 1;
    if (U32(p, P_FLAGS) & F_THREAD) {
        uintptr_t h = crt_beginthread(game_va(THREAD_BODY), 0, p);
        I32(p, P_THREAD) = (int32_t)h;
        if (h == (uintptr_t)-1) return NULL;
        while (InterlockedExchange_(VP(p, P_STATE), ST_STARTED) != ST_PLAYING) Sleep_(20);
        InterlockedExchange_(VP(p, P_STATE), ST_PLAYING);
        return p;
    }
    u8 *cc = PTR(p, P_CTX);
    uint32_t threaded = U32(PARAMS(cc), P_FLAGS) & F_THREAD;
    ea_play(p);
    if (I32(cc, C_THREADED)) finish(PTR(p, P_CTX));
    if (threaded) crt_endthread();
    return NULL;
}

// 0x5cb610: whether the movie of the parameter block `p` still plays: until its context is freed (state 6), or for a
// movie opened without the flag the open sets, while playing or paused.
static int ea_step(u8 *p) {
    u8 *c = PTR(p, P_CTX);
    if (!c) return 0;
    if (I32(c, C_THREADED)) return I32(p, P_STATE) != ST_FREED;
    return I32(p, P_STATE) == ST_PLAYING || I32(p, P_STATE) == ST_PAUSED;
}

// 0x5cb660: the movie of `p` stopped: the state 4, then a wait in 10 ms steps until the thread has freed it (state 6;
// state 5 without the flag the open sets). 0.
static int ea_stop(u8 *p) {
    u8 *c = PTR(p, P_CTX);
    int32_t threaded = c ? I32(c, C_THREADED) : 0;
    InterlockedExchange_(VP(p, P_STATE), ST_STOP);
    int32_t until = threaded ? ST_FREED : ST_DONE;
    while (I32(p, P_STATE) != until) Sleep_(10);
    return 0;
}

// 0x5cf120: the text for a DirectDraw error code (in ecx), from the library's table of code and text pairs (0x694e28 to
// 0x695108), or its "unknown" text. Called by the show when a flip fails, which no scene makes happen; scene.c's `host
// life_cw` asks it for codes from the table and one outside it.
static const char *FAST ea_dderr_text(int32_t code) {
    const uint32_t *pair = game_at(0x694e28), *end = game_at(0x695108);
    for (; pair < end; pair += 2)
        if ((int32_t)pair[0] == code) return (const char *)(uintptr_t)pair[1];
    return game_at(0x695b34);
}

static const struct hook eacontainer_hooks[] = {
    UI_HOOK(0x5c9ec0, ea_read_chunk, 0xb8, 0x0c, 0xc0, 0x00, 0x00),          // mov eax, 0xc00c
    UI_HOOK(0x5ca230, ea_read_video, 0x51, 0x55, 0x56, 0x8b, 0xf1),          // push ecx; push ebp; push esi; mov esi, ecx
    UI_HOOK(0x5ca310, ea_read_sound, 0xb8, 0x08, 0xc0, 0x00, 0x00),          // mov eax, 0xc008
    UI_HOOK(0x5ca6c0, ea_read_header, 0xb8, 0x00, 0xc0, 0x00, 0x00),         // mov eax, 0xc000
    UI_HOOK(0x5ca970, ea_fill, 0x53, 0x55, 0x8b, 0x1d, 0x64, 0x93, 0x66, 0x00),  // push ebx; push ebp; mov ebx, [mmioSeek]
    UI_HOOK(0x5caab0, ea_thread_entry, 0x83, 0xec, 0x10, 0x8b, 0x44, 0x24, 0x14),  // sub esp, 0x10; mov eax, [esp+0x14]
    UI_HOOK(0x5cae00, ea_close_file, 0x56, 0x8b, 0xf1, 0x8b, 0x06),           // push esi; mov esi, ecx; mov eax, [esi]
    UI_HOOK(0x5cae80, ea_open, 0x53, 0x55, 0x56, 0x57, 0x68, 0x60, 0x06, 0x00, 0x00),  // push ebx..edi; push 0x660
    UI_HOOK(0x5cb050, ea_open_file, 0x51, 0x53, 0x56, 0x8b, 0xf2),           // push ecx; push ebx; push esi; mov esi, edx
    UI_HOOK(0x5cb610, ea_step, 0x8b, 0x4c, 0x24, 0x04, 0x8b, 0x01),          // mov ecx, [esp+4]; mov eax, [ecx]
    UI_HOOK(0x5cb660, ea_stop, 0x8b, 0x4c, 0x24, 0x04, 0x56),                // mov ecx, [esp+4]; push esi
    UI_HOOK(0x5cb6c0, ea_present, 0x81, 0xec, 0xa0, 0x00, 0x00, 0x00),       // sub esp, 0xa0
    UI_HOOK(0x5cbbc0, ea_swap, 0x8b, 0x01, 0x56, 0x8b, 0x50, 0x20),          // mov eax, [ecx]; push esi; mov edx, [eax+0x20]
    UI_HOOK(0x5cbe30, ea_stream_setup, 0x81, 0xec, 0x64, 0x03, 0x00, 0x00),  // sub esp, 0x364
    UI_HOOK(0x5cc710, ea_teardown, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),      // push esi; mov esi, ecx; push edi; xor edi, edi
    UI_HOOK(0x5cc940, ea_frame, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x6c, 0x02, 0x00, 0x00),  // push ebp; mov ebp, esp; sub esp, 0x26c
    UI_HOOK(0x5cdfa0, ea_sound_thread_entry, 0x83, 0xec, 0x14, 0x53, 0x6a, 0x0a),  // sub esp, 0x14; push ebx; push 10
    UI_HOOK(0x5ce2b0, ea_sound_thread_start, 0x56, 0x8b, 0xf1, 0x6a, 0x01),  // push esi; mov esi, ecx; push 1
    UI_HOOK(0x5ce340, ea_sound_setup, 0x83, 0xec, 0x74, 0x53, 0x8b, 0xd9),   // sub esp, 0x74; push ebx; mov ebx, ecx
    UI_HOOK(0x5ce4b0, ea_sound_start, 0x83, 0xec, 0x3c, 0x53, 0x55),         // sub esp, 0x3c; push ebx; push ebp
    UI_HOOK(0x5cb220, ea_play, 0x83, 0xec, 0x0c, 0x56, 0x8b, 0x31),          // sub esp, 12; push esi; mov esi, [ecx]
    UI_HOOK(0x5cc860, ea_create_overlay, 0x83, 0xec, 0x7c, 0x56, 0x8b, 0xf2),    // sub esp, 0x7c; push esi; mov esi, edx
    UI_HOOK(0x5cdad0, ea_create_offscreen, 0x83, 0xec, 0x6c, 0x56, 0x8b, 0xf2),  // sub esp, 0x6c; push esi; mov esi, edx
    UI_HOOK(0x5cbae0, ea_overlay_update, 0x83, 0xec, 0x58, 0x56, 0x8b, 0xf1),    // sub esp, 0x58; push esi; mov esi, ecx
    UI_HOOK(0x5ce2f0, ea_sound_thread_stop, 0x8b, 0x81, 0xb4, 0x03, 0x00, 0x00),  // mov eax, [ecx+0x3b4]
    UI_HOOK(0x5ce450, ea_sound_release, 0x56, 0x8b, 0xf1, 0x8b, 0x06),        // push esi; mov esi, ecx; mov eax, [esi]
    UI_HOOK(0x5ce620, ea_sound_buffer_release, 0x56, 0x8b, 0xf1, 0x8b, 0x06),
    UI_HOOK(0x5cf120, ea_dderr_text, 0x33, 0xd2, 0xb8, 0x28, 0x4e, 0x69, 0x00),  // xor edx, edx; mov eax, 0x694e28
};


struct hook_module eacontainer_module = {"eacontainer", eacontainer_hooks, UI_HOOK_COUNT(eacontainer_hooks), NULL, NULL,
                                         -1};
