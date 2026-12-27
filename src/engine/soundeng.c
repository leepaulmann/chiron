// The game's sound engine (0x4c4dd0-0x4c93f0): the "Jackal" wrapper over soundx.dll. The front end (sound.c) and the
// rest of the game hold sound objects of the classes here; each forwards to an object soundx.dll made, through that
// object's vtable, and keeps a little state of its own (volumes, flags, a name, a channel, links in the list of loaded
// sounds). Below that is soundx.dll itself, which Chiron's loader maps as it is, with DirectSound shimmed.
//
// Objects and words (all the game's own):
//   0x90d978  the mixer (vtable 0x66e0e8): +0x14 its soundx object, +0x24 sixteen channels of 0x18 bytes: a byte
//             "enabled", the channel's volume, and a list {head, tail, iterator, count} of nodes {prev, next, wave}
//   0x90d950  a second device (vtable 0x66e190), opened when sound_init's flags have 2; 0x90db50 the voice device
//             (vtable 0x66e1f0), opened with flags 8. Both hold their soundx object at +0x14 too.
//   0x90db20  the head and 0x90db1c the tail of the list of loaded sounds (linked through +0x44 prev, +0x48 next)
//   0x90db24  soundx.dll's eleven entry points by ordinal: open a sound object (out, name, kind), close one, two
//             global calls, make and free each device's object, and the library's version; 0x90db78 the library's
//             handle, 0x90db7c whether sound_init succeeded
// A sound (vtable 0x66e3c0, never made by itself): +4 volume (0..127), +8 priority (-64..63), +0x30 a looping word,
// +0x38 a fade time, +0x3c the soundx object, +0x40 flags (1 loaded, 2 in the list, then the kind's bits), +0x4c the
// file name (operator new), +0x50 the kind. Its classes: the Wave (0x66e44c; +0x54 its own flags, +0x58 pan, +0x5c a
// rate, +0x60 the length, +0x64 when a one-shot started, +0x68 its mixer channel, 16 for none), the stream (0x66e538,
// soundx kind 2), the ambient set's base (0x66e664, kind 5; sound.c's sets derive from it), and the network voice
// classes (0x66e790 kind 4, "Voice Rx" 0x66e82c kind 6, "Voice Tx" 0x66e8c4 kind 7).
//
// Quirks kept: the stream's load answers its name pointer when a soundx object is already there; the ambient set's
// load and the stream's loop flag treat the soundx object as if it were one of the game's (its byte +0x54 and word
// +0x3c are set, recursively); the Wave's one-shot play drops its soundx object without closing it; Voice Tx's unload
// closes its soundx object even when it has none; the channel list's destructor stops at a node with no wave. Where
// the original leaves eax as the caller had it (a forwarding method with no soundx object, some setters), ours
// answers 0; no caller reads it. The destructors' answers are what the original leaves in eax (sound_teardown), since
// the scenes' sound log compares the stream's and the Wave's.
//
// Shadow mode: the game's calls run the original, since what they do lies in soundx.dll and the sound card, outside
// what a check can put back. Once a turn the sweep checks Chiron's code on made-up objects with soundx.dll mocked one
// layer down: the objects' soundx objects are mocks whose vtables are recorder stubs (one per class and slot, with the
// slot's argument count), the entry-point table holds recorder functions, and the C runtime's operator new and delete
// (through sound.c's recorder, which diverts them here), find_file (0x6005d0), the version warning (0x4c9080),
// LoadLibraryA, GetProcAddress, FreeLibrary and timeGetTime (the import table's slots, swapped) are answered by the
// recorder. The original's run records each call with made-up answers; Chiron's must make the same calls with the
// same arguments (strings by content) and gets the same answers; the memory both write (the engine's words, the
// objects, the mocks, operator new's arena) is compared as in any check.
//
// sound.c's recorder stubs sit on 22 of the engine's entry points (shadow mode) and on the C runtime's operator new
// and delete; they are installed after this module's hooks, so hooks_apply chains them in front of ours (and quiet.c's
// holds in front of those): the front end's sweep answers those calls itself and never reaches this module, as
// before. A scene's sound log (sound_log_install) chains in front of these hooks the same way.
//
// Left with the original: the constant stubs (`xor eax, eax; ret`, `ret 4`, `mov eax, 0xb; ret`, 0x4c6b00's
// getter: under 5 bytes or nothing to plant), the static initializers and their atexit stubs (0x4c5c50-0x4c5cd0,
// now statinit.c's, checked by its sweep). Hooked in uilife2.c and checked there: the list's remove 0x4c63d0 (HOOK_JCC8:
// its first instruction is 4 bytes and the next a short jump; unlink_sound is its body, inlined where the original
// inlines it), the base sound's vtable-reset destructor 0x4c8450 (reached only by exception unwinding) and constructor
// 0x4c8410, the Wave's chain walk 0x4c7080 and soundx.dll's release 0x4c5f70. The other code nothing calls (a byte
// scan finds no reference: the library's forwards and clear 0x4c5fb0-0x4c6060, the sound class's constructors, names
// and open 0x4c6080/0x4c75b0/0x4c6b60/0x4c7cf0/0x4c6bb0, the path table 0x4c7270-0x4c75a0, the file set
// 0x4c8070-0x4c8410) and the version warning dialog 0x4c9080 (only a soundx.dll of another version reaches it) are
// rebuilt in src/ui/uilife2.c and checked against spies there; this module's sweep keeps its recorder on the warning.
#include "soundeng.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "shadow.h"
#include "sound.h"

#define STD __attribute__((stdcall))
typedef uint32_t u32;

enum {
    // Game addresses.
    A_MIXER = 0x90d978,
    A_AUX = 0x90d950,
    A_VDEV = 0x90db50,
    A_TAIL = 0x90db1c,
    A_HEAD = 0x90db20,
    A_FNS = 0x90db24,
    N_FNS = 11,
    A_DLL = 0x90db78,
    A_READY = 0x90db7c,
    A_ENGINE_END = 0x90db80,
    A_DLL_NAME = 0x687b14,
    A_VOICE_RX_NAME = 0x687b24,
    A_VOICE_TX_NAME = 0x687b30,
    A_VOLUME_SCALE = 0x66e530,  // a double
    IAT_LOADLIBRARY = 0x669120,
    IAT_GETPROC = 0x669124,
    IAT_FREELIBRARY = 0x669128,
    IAT_TIME = 0x669368,
    F_NEW = 0x64558a,
    F_DELETE = 0x64557f,
    F_VEC_CTOR = 0x6457c2,
    F_VEC_DTOR = 0x6456e4,
    F_FIND_FILE = 0x6005d0,
    F_ONE = 0x62d390,
    F_WARN = 0x4c9080,
    F_CHAN_CTOR = 0x4c5490,
    F_LIST_DTOR = 0x4c5b80,
    // Vtables.
    VT_NONE = 0x66e098,
    VT_MIXER = 0x66e0e8,
    VT_AUX = 0x66e190,
    VT_VDEV = 0x66e1f0,
    VT_SOUND = 0x66e3c0,
    VT_OBJ = 0x66e444,
    VT_WAVE = 0x66e44c,
    VT_STREAM = 0x66e538,
    VT_AMB = 0x66e664,
    VT_VSTREAM = 0x66e790,
    VT_VRX = 0x66e82c,
    VT_VTX = 0x66e8c4,
    // A device: its soundx object.
    DEV_SX = 0x14,
    // A sound.
    S_VOL = 4, S_PRIO = 8, S_LOOP = 0x30, S_34 = 0x34, S_FADE = 0x38, S_SX = 0x3c, S_FLAGS = 0x40, S_PREV = 0x44,
    S_NEXT = 0x48, S_NAME = 0x4c, S_KIND = 0x50, S_OWN = 0x54,
    // A Wave.
    W_PAN = 0x58, W_RATE = 0x5c, W_LEN = 0x60, W_START = 0x64, W_CHAN = 0x68,
    // A channel and its list.
    CH_ENABLED = 0, CH_VOL = 4, CH_LIST = 8, CH_SIZE = 0x18, MIX_CHANNELS = 0x24, N_CHANNELS = 16,
    L_HEAD = 0, L_TAIL = 4, L_ITER = 8, L_COUNT = 0xc,
    N_PREV = 0, N_NEXT = 4, N_DATA = 8,
};

// Entry points of soundx.dll, by their place in the table (ordinal - 1).
enum {
    FN_OPEN, FN_CLOSE, FN_START, FN_STOP_ALL, FN_MIXER_NEW, FN_MIXER_FREE, FN_AUX_NEW, FN_AUX_FREE, FN_VDEV_NEW,
    FN_VDEV_FREE, FN_VERSION
};

#define AT(o, off) (*(u32 *)((uint8_t *)(o) + (off)))
#define SAT(o, off) (*(int32_t *)((uint8_t *)(o) + (off)))
#define PTR(o, off) (*(void **)((uint8_t *)(o) + (off)))
#define BYTE(o, off) (*(uint8_t *)((uint8_t *)(o) + (off)))
#define G(addr) (*(u32 *)game_at(addr))
#define GP(addr) (*(void **)game_at(addr))

// A virtual call, on a soundx object or on one of the game's own (by slot offset).
#define SLOT(o, s) ((*(void ***)(o))[(s) / 4])
static u32 v0(void *o, int s) { return ((u32(THISCALL *)(void *))SLOT(o, s))(o); }
static u32 v1(void *o, int s, u32 a) { return ((u32(THISCALL *)(void *, u32))SLOT(o, s))(o, a); }
static u32 v2(void *o, int s, u32 a, u32 b) { return ((u32(THISCALL *)(void *, u32, u32))SLOT(o, s))(o, a, b); }
static u32 v3(void *o, int s, u32 a, u32 b, u32 c) {
    return ((u32(THISCALL *)(void *, u32, u32, u32))SLOT(o, s))(o, a, b, c);
}
static u32 v4(void *o, int s, u32 a, u32 b, u32 c, u32 d) {
    return ((u32(THISCALL *)(void *, u32, u32, u32, u32))SLOT(o, s))(o, a, b, c, d);
}

static void *fn(int i) { return GP(A_FNS + 4 * i); }
static u32 sx_open(void **out, const char *name, int kind) {
    return ((u32(*)(void **, const char *, int))fn(FN_OPEN))(out, name, kind);
}
static u32 sx_close(void *o) { return ((u32(*)(void *))fn(FN_CLOSE))(o); }

static int ready(void) { return G(A_READY) != 0; }
static void set_vtable(void *o, u32 vt) { *(u32 *)o = game_va(vt); }

// The C runtime's operator new and delete, by game address (so a check's recorder reaches both runs' calls).
static void *op_new(u32 n) { return ((void *(*)(u32))game_at(F_NEW))(n); }
static void op_delete(void *p) { ((void (*)(void *))game_at(F_DELETE))(p); }
// A copy of a string on the heap, as the engine keeps its names.
static char *heap_copy(const char *s) {
    char *p = op_new((u32)strlen(s) + 1);
    strcpy(p, s);
    return p;
}
// The game's find_file: a full path for a name (in a static buffer), or NULL.
static char *find_file(const char *name) { return ((char *(*)(const char *))game_at(F_FIND_FILE))(name); }
static u32 time_now(void) { return (*(u32(STD **)(void))game_at(IAT_TIME))(); }

// ---- The pure parts ----

int soundeng_clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// The flags a Wave's own word (+0x54) takes from set_flags' argument.
uint32_t soundeng_own_from_flags(uint32_t own, uint32_t f) {
    if (f & 1) own |= 1;
    if (f & 4) own |= 2;
    if (f & 0x40) own |= 8;
    if (f & 0x80) own |= 0x10;
    if (!(f & 4) && (f & 0x10)) own |= 4;
    if (!(f & 4) && (f & 0x100)) own |= 0x20;
    return own;
}

// get_flags: the argument flags back from the Wave's words (or'd onto what the soundx object answered).
uint32_t soundeng_flags_from_own(uint32_t r, uint32_t own, int looping) {
    if (looping) r |= 2;
    if (own & 1) r |= 1;
    if (own & 8) r |= 0x40;
    if (own & 2) r |= 4;
    if (own & 4) r |= 0x10;
    if (own & 0x10) r |= 0x80;
    if (own & 0x20) r |= 0x100;
    return r;
}

// The open flags a Wave's cue gives its soundx object for its own flags' bits 4-0x20 (bit 1 and the loop are or'd
// in by the caller).
uint32_t soundeng_cue_flags(uint32_t own) {
    uint32_t f = 0;
    if (own & 4) f |= 0x11;
    if (own & 8) {
        f |= 0x40;
        if (!(own & 0x20)) f |= 1;
    }
    if (own & 0x10) f |= 0x80;
    if (own & 0x20) f |= 0x100;
    return f;
}

// The flag bit each kind sets in a sound's flags (set_kind), or 0 for a kind it does not know (kind then 0).
uint32_t soundeng_kind_bit(int kind) {
    static const uint32_t bits[8] = {0, 4, 8, 0, 0x10, 0x28, 0x100, 0x80};
    return kind >= 1 && kind <= 7 ? bits[kind] : 0;
}

// A Wave's volume on its channel: v (0..127) scaled by the channel's volume, as the original's x87 code does
// (an integer times a double, times the channel's volume as a 64-bit integer, truncated).
uint32_t soundeng_channel_volume(int v, double scale, uint32_t channel_vol) {
    volatile long double t = (long double)v * (long double)scale;
    t = t * (long double)(int64_t)channel_vol;
    return (uint32_t)(int64_t)t;
}

// ---- Forwarders ----
//
// Most methods only pass their arguments on to the soundx object at `off` (+0x14 for a device, +0x3c for a sound)
// through vtable slot `slot`, answering `dflt` when there is none. TAIL methods jump to the slot (its answer is
// theirs); CALL methods call it and answer 0; B methods answer a byte (al).

extern struct hook_module soundeng_module;

#define SE_ENTRY(ret, name, params, args)                        \
    static ret(THISCALL *orig_##name) params;                    \
    static struct hook_stats stats_##name = {#name};             \
    static ret THISCALL shadow_##name params {                   \
        if (hooks_nested) return orig_##name args;               \
        if (shadow_bypass()) return name args;                   \
        stats_##name.calls++;                                    \
        hooks_shadow_tick(&soundeng_module);                     \
        return orig_##name args;                                 \
    }
#define SE_CENTRY(ret, name, params, args)                       \
    static ret (*orig_##name) params;                            \
    static struct hook_stats stats_##name = {#name};             \
    static ret shadow_##name params {                            \
        if (hooks_nested) return orig_##name args;               \
        if (shadow_bypass()) return name args;                   \
        stats_##name.calls++;                                    \
        hooks_shadow_tick(&soundeng_module);                     \
        return orig_##name args;                                 \
    }
#define T0(name) SE_ENTRY(u32, name, (void *s), (s))
#define T1(name) SE_ENTRY(u32, name, (void *s, u32 a), (s, a))
#define T2(name) SE_ENTRY(u32, name, (void *s, u32 a, u32 b), (s, a, b))
#define T3(name) SE_ENTRY(u32, name, (void *s, u32 a, u32 b, u32 c), (s, a, b, c))
#define T4(name) SE_ENTRY(u32, name, (void *s, u32 a, u32 b, u32 c, u32 d), (s, a, b, c, d))

#define TAIL(name, off, slot, dflt)                              \
    static u32 THISCALL name(void *s) {                          \
        void *o = PTR(s, off);                                   \
        return o ? v0(o, slot) : (u32)(dflt);                    \
    }                                                            \
    T0(name)
#define TAILB(name, off, slot)                                   \
    static uint8_t THISCALL name(void *s) {                      \
        void *o = PTR(s, off);                                   \
        return o ? (uint8_t)v0(o, slot) : 0;                     \
    }                                                            \
    SE_ENTRY(uint8_t, name, (void *s), (s))
#define CALL0(name, off, slot)                                   \
    static u32 THISCALL name(void *s) {                          \
        void *o = PTR(s, off);                                   \
        if (o) v0(o, slot);                                      \
        return 0;                                                \
    }                                                            \
    T0(name)
#define CALL1(name, off, slot)                                   \
    static u32 THISCALL name(void *s, u32 a) {                   \
        void *o = PTR(s, off);                                   \
        if (o) v1(o, slot, a);                                   \
        return 0;                                                \
    }                                                            \
    T1(name)
#define FWD1(name, off, slot, dflt)                              \
    static u32 THISCALL name(void *s, u32 a) {                   \
        void *o = PTR(s, off);                                   \
        return o ? v1(o, slot, a) : (u32)(dflt);                 \
    }                                                            \
    T1(name)
#define FWD1B(name, off, slot)                                   \
    static uint8_t THISCALL name(void *s, u32 a) {               \
        void *o = PTR(s, off);                                   \
        return o ? (uint8_t)v1(o, slot, a) : 0;                  \
    }                                                            \
    SE_ENTRY(uint8_t, name, (void *s, u32 a), (s, a))
#define FWD2(name, off, slot, dflt)                              \
    static u32 THISCALL name(void *s, u32 a, u32 b) {            \
        void *o = PTR(s, off);                                   \
        return o ? v2(o, slot, a, b) : (u32)(dflt);              \
    }                                                            \
    T2(name)
#define FWD3(name, off, slot, dflt)                              \
    static u32 THISCALL name(void *s, u32 a, u32 b, u32 c) {     \
        void *o = PTR(s, off);                                   \
        return o ? v3(o, slot, a, b, c) : (u32)(dflt);           \
    }                                                            \
    T3(name)
#define CALL3(name, off, slot)                                   \
    static u32 THISCALL name(void *s, u32 a, u32 b, u32 c) {     \
        void *o = PTR(s, off);                                   \
        if (o) v3(o, slot, a, b, c);                             \
        return 0;                                                \
    }                                                            \
    T3(name)

// The forwarders, by their game address ("eax left as it was": with no soundx object the original returns what
// the caller had in eax; ours answers 0).
TAIL(mix_x48, DEV_SX, 0x48, 0)                // 0x4c4fc0, eax left as it was
TAIL(mix_x4c, DEV_SX, 0x4c, 0)                // 0x4c4fd0, eax left as it was
TAIL(mix_x34, DEV_SX, 0x34, 0)                // 0x4c4fe0, eax left as it was
TAIL(mix_x14, DEV_SX, 0x14, 0x0)              // 0x4c4ff0
FWD1(mix_x6c, DEV_SX, 0x6c, 0x13)             // 0x4c5000
TAIL(mix_x58, DEV_SX, 0x58, 0x0)              // 0x4c5020
CALL3(mix_x1c, DEV_SX, 0x1c)                  // 0x4c50f0
FWD1(mix_x38, DEV_SX, 0x38, 0)                // 0x4c5120, eax left as it was
TAIL(mix_x3c, DEV_SX, 0x3c, 0x0)              // 0x4c5140
FWD1(mix_x20, DEV_SX, 0x20, 0)                // 0x4c5150, eax left as it was
TAIL(mix_x70, DEV_SX, 0x70, 0x0)              // 0x4c5190
CALL0(mix_x60, DEV_SX, 0x60)                  // 0x4c51c0
CALL0(mix_x64, DEV_SX, 0x64)                  // 0x4c51d0
TAIL(mix_x68, DEV_SX, 0x68, 0x1)              // 0x4c51e0
FWD1(mix_x50, DEV_SX, 0x50, 0x3)              // 0x4c5200
TAIL(mix_x54, DEV_SX, 0x54, 0x3)              // 0x4c5220
TAILB(mix_x74, DEV_SX, 0x74)                  // 0x4c54b0
FWD1(mix_x7c, DEV_SX, 0x7c, 0x14)             // 0x4c54c0
FWD1(mix_x78, DEV_SX, 0x78, 0x14)             // 0x4c54e0
FWD1(mix_x80, DEV_SX, 0x80, 0x14)             // 0x4c5500
TAILB(mix_x84, DEV_SX, 0x84)                  // 0x4c5530
FWD3(mix_x88, DEV_SX, 0x88, 0x14)             // 0x4c5550
FWD3(mix_x8c, DEV_SX, 0x8c, 0x14)             // 0x4c5580
FWD1(mix_x90, DEV_SX, 0x90, 0x14)             // 0x4c55b0
FWD1(mix_x94, DEV_SX, 0x94, 0x14)             // 0x4c55e0
FWD1(mix_x98, DEV_SX, 0x98, 0x14)             // 0x4c5610
FWD1(mix_x9c, DEV_SX, 0x9c, 0x14)             // 0x4c5640
FWD1(mix_xa0, DEV_SX, 0xa0, 0x14)             // 0x4c5670
FWD1(mix_xa4, DEV_SX, 0xa4, 0x14)             // 0x4c56a0
CALL0(aux_x54, DEV_SX, 0x54)                  // 0x4c5900
CALL0(aux_x58, DEV_SX, 0x58)                  // 0x4c5910
TAIL(aux_x5c, DEV_SX, 0x5c, 0x1)              // 0x4c5920
FWD1(vdev_x60, DEV_SX, 0x60, 0x13)            // 0x4c5a80
FWD1(vdev_x64, DEV_SX, 0x64, 0x13)            // 0x4c5aa0
CALL0(vdev_x58, DEV_SX, 0x58)                 // 0x4c5b60
CALL0(vdev_x5c, DEV_SX, 0x5c)                 // 0x4c5b70
TAIL(snd_x1c, S_SX, 0x1c, 0x14)               // 0x4c6480
FWD1(snd_x18, S_SX, 0x18, 0x14)               // 0x4c64a0
TAIL(snd_x5c, S_SX, 0x5c, 0x0)                // 0x4c64c0
TAIL(snd_x20, S_SX, 0x20, 0x14)               // 0x4c64d0
TAIL(snd_x38, S_SX, 0x38, 0x14)               // 0x4c64f0
FWD3(snd_x34, S_SX, 0x34, 0)                  // 0x4c6640, eax left as it was
TAIL(snd_x58, S_SX, 0x58, 0x0)                // 0x4c6690
TAIL(snd_x74, S_SX, 0x74, 0x0)                // 0x4c66a0
FWD1(wave_x94, S_SX, 0x94, 0x14)              // 0x4c68f0
TAIL(wave_xc8, S_SX, 0xc8, 0x0)               // 0x4c6ae0
FWD1(wave_xb4, S_SX, 0xb4, 0x0)               // 0x4c6fd0
TAIL(wave_xb8, S_SX, 0xb8, 0xffffffff)        // 0x4c6ff0
TAIL(wave_x3c, S_SX, 0x3c, 0x0)               // 0x4c7010
TAIL(wave_xbc, S_SX, 0xbc, 0x0)               // 0x4c7020
FWD3(wave_xcc, S_SX, 0xcc, 0x14)              // 0x4c7190
FWD1(wave_xd0, S_SX, 0xd0, 0x14)              // 0x4c71c0
FWD1(wave_xd4, S_SX, 0xd4, 0x14)              // 0x4c71f0
FWD1(wave_xd8, S_SX, 0xd8, 0x14)              // 0x4c7220
TAILB(wave_xdc, S_SX, 0xdc)                   // 0x4c7250
TAIL(strm_x1c, S_SX, 0x1c, 0x14)              // 0x4c7760
FWD1(strm_xfc, S_SX, 0xfc, 0)                 // 0x4c77b0, eax left as it was
FWD1(strm_x100, S_SX, 0x100, 0x13)            // 0x4c77d0
FWD2(strm_x108, S_SX, 0x108, 0x13)            // 0x4c7800
FWD1(strm_x104, S_SX, 0x104, 0x13)            // 0x4c7830
FWD3(strm_xdc, S_SX, 0xdc, 0x14)              // 0x4c7860
FWD2(strm_xd8, S_SX, 0xd8, 0x14)              // 0x4c7890
FWD1(strm_xec, S_SX, 0xec, 0)                 // 0x4c78c0, eax left as it was
FWD1(strm_xe0, S_SX, 0xe0, 0x14)              // 0x4c78e0
TAIL(strm_xc8, S_SX, 0xc8, 0x14)              // 0x4c7910
FWD2(strm_x84, S_SX, 0x84, 0x14)              // 0x4c7930
FWD1(strm_x8c, S_SX, 0x8c, 0x14)              // 0x4c7960
FWD1(strm_xac, S_SX, 0xac, 0x14)              // 0x4c7990
FWD2(strm_x94, S_SX, 0x94, 0x14)              // 0x4c79c0
FWD1(strm_x90, S_SX, 0x90, 0x14)              // 0x4c79f0
FWD1(strm_x10c, S_SX, 0x10c, 0x14)            // 0x4c7a20
FWD2(strm_x114, S_SX, 0x114, 0x14)            // 0x4c7a50
FWD1(strm_x110, S_SX, 0x110, 0x14)            // 0x4c7a80
FWD1B(strm_x118, S_SX, 0x118)                 // 0x4c7ab0
FWD1(strm_x98, S_SX, 0x98, 0x14)              // 0x4c7ad0
FWD2(strm_xa0, S_SX, 0xa0, 0x14)              // 0x4c7b00
FWD2(strm_xa4, S_SX, 0xa4, 0x14)              // 0x4c7b30
FWD1(strm_xa8, S_SX, 0xa8, 0x14)              // 0x4c7b60
FWD1(strm_x9c, S_SX, 0x9c, 0x0)               // 0x4c7b90
TAIL(strm_xc4, S_SX, 0xc4, 0x0)               // 0x4c7bb0
FWD1(strm_x120, S_SX, 0x120, 0x14)            // 0x4c7bd0
FWD1(strm_x124, S_SX, 0x124, 0x14)            // 0x4c7c00
FWD2(strm_x128, S_SX, 0x128, 0x14)            // 0x4c7c30
FWD1(strm_x88, S_SX, 0x88, 0x14)              // 0x4c7d50
FWD1(strm_xd4, S_SX, 0xd4, 0x0)               // 0x4c7e80
TAIL(strm_xf4, S_SX, 0xf4, 0x0)               // 0x4c7ea0
FWD1(strm_xf8, S_SX, 0xf8, 0x0)               // 0x4c7ec0
FWD1(strm_xe4, S_SX, 0xe4, 0x14)              // 0x4c7ee0
FWD1(strm_xe8, S_SX, 0xe8, 0x14)              // 0x4c7f10
FWD1(strm_xc0, S_SX, 0xc0, 0x14)              // 0x4c7f40
FWD2(strm_xb0, S_SX, 0xb0, 0x14)              // 0x4c7f70
FWD1B(strm_xb4, S_SX, 0xb4)                   // 0x4c7fa0
FWD2(strm_xbc, S_SX, 0xbc, 0x14)              // 0x4c7fc0
FWD2(strm_xb8, S_SX, 0xb8, 0x14)              // 0x4c7ff0
FWD1(strm_xf0, S_SX, 0xf0, 0x14)              // 0x4c8020
FWD1(strm_x11c, S_SX, 0x11c, 0)               // 0x4c8050, eax left as it was
CALL1(vstrm_x88, S_SX, 0x88)                  // 0x4c8890
CALL0(vstrm_x20, S_SX, 0x20)                  // 0x4c88b0
FWD1(vstrm_x8c, S_SX, 0x8c, 0x0)              // 0x4c88c0
FWD1(vstrm_x90, S_SX, 0x90, 0x13)             // 0x4c88e0
TAIL(vstrm_x94, S_SX, 0x94, 0xffffffff)       // 0x4c8910
TAIL(vstrm_x98, S_SX, 0x98, 0x0)              // 0x4c8930
CALL0(vrx_x88, S_SX, 0x88)                    // 0x4c8c20
CALL0(vrx_x20, S_SX, 0x20)                    // 0x4c8c40
TAIL(vrx_x14, S_SX, 0x14, 0x13)               // 0x4c8c50
FWD1(vrx_x8c, S_SX, 0x8c, 0x13)               // 0x4c8c70
TAIL(vrx_x90, S_SX, 0x90, 0x0)                // 0x4c8ca0
CALL0(vtx_x38, S_SX, 0x38)                    // 0x4c8ea0
TAIL(vtx_x94, S_SX, 0x94, 0x0)                // 0x4c9010
TAIL(vtx_x88, S_SX, 0x88, 0x0)                // 0x4c9030
FWD1(vtx_x8c, S_SX, 0x8c, 0x13)               // 0x4c9050
TAIL(vrx_x94, S_SX, 0x94, 0x0)                // 0x4c9390

// ---- The devices ----

static u32 THISCALL chan_ctor(void *c);
static u32 THISCALL list_dtor(void *c);
static u32 THISCALL list_append(void *l, u32 data);

// The mixer's constructor: its channels made by the C runtime's array constructor (with the channel's constructor
// and the list's destructor as the element's).
static u32 THISCALL mix_ctor(void *m) {
    set_vtable(m, VT_NONE);
    memset((uint8_t *)m + 4, 0, 4);
    AT(m, 8) = 0x7f;
    AT(m, 0xc) = 0;
    AT(m, 0x18) = 0;
    AT(m, 0x1c) = 0;
    AT(m, 0x10) = 0;
    AT(m, DEV_SX) = 0;
    ((void(STD *)(void *, u32, u32, u32, u32))game_at(F_VEC_CTOR))((uint8_t *)m + MIX_CHANNELS, CH_SIZE, N_CHANNELS,
                                                                   game_va(F_CHAN_CTOR), game_va(F_LIST_DTOR));
    set_vtable(m, VT_MIXER);
    memset((uint8_t *)m + 0x20, 0, 4);
    return (u32)(uintptr_t)m;
}
T0(mix_ctor)

static u32 THISCALL mix_dtor(void *m) {
    set_vtable(m, VT_MIXER);
    ((void(STD *)(void *, u32, u32, u32))game_at(F_VEC_DTOR))((uint8_t *)m + MIX_CHANNELS, CH_SIZE, N_CHANNELS,
                                                              game_va(F_LIST_DTOR));
    void *o = PTR(m, DEV_SX);
    set_vtable(m, VT_NONE);
    if (o) v0(o, 0x10);
    return 0;
}
T0(mix_dtor)

// A device's soundx object made (by the entry point `fn_new`) or freed (`fn_free`).
static u32 dev_create(void *d, int fn_new, u32 arg) {
    void **p = &PTR(d, DEV_SX);
    if (*p) return 0xc;
    void *f = fn(fn_new);
    if (!f) return 0x14;
    return ((u32(*)(void **, u32))f)(p, arg);
}
static u32 dev_destroy(void *d, int fn_free) {
    void *f;
    if (!PTR(d, DEV_SX) || !(f = fn(fn_free))) return 0x14;
    ((u32(*)(void))f)();
    PTR(d, DEV_SX) = 0;
    return 0;
}
static u32 THISCALL mix_create(void *m, u32 arg) { return dev_create(m, FN_MIXER_NEW, arg); }
T1(mix_create)
static u32 THISCALL mix_destroy(void *m) { return dev_destroy(m, FN_MIXER_FREE); }
T0(mix_destroy)
static u32 THISCALL aux_create(void *m, u32 arg) { return dev_create(m, FN_AUX_NEW, arg); }
T1(aux_create)
static u32 THISCALL aux_destroy(void *m) { return dev_destroy(m, FN_AUX_FREE); }
T0(aux_destroy)
static u32 THISCALL vdev_create(void *m, u32 arg) { return dev_create(m, FN_VDEV_NEW, arg); }
T1(vdev_create)
static u32 THISCALL vdev_destroy(void *m) { return dev_destroy(m, FN_VDEV_FREE); }
T0(vdev_destroy)

// Opening a device: its create (slot 0) with the flags, then the soundx object's own start (slot 0xc); a failed start
// destroys the object again (slot 4; the second device also forgets it).
static u32 dev_open(void *d, u32 a, u32 flags, int forget) {
    u32 r = v1(d, 0, flags);
    if (r) return r;
    r = v2(PTR(d, DEV_SX), 0xc, a, flags);
    if (!r) return 0;
    v0(d, 4);
    if (forget) PTR(d, DEV_SX) = 0;
    return r;
}
static u32 THISCALL mix_open(void *m, u32 a, u32 flags) { return dev_open(m, a, flags, 0); }
T2(mix_open)
static u32 THISCALL aux_open(void *m, u32 a, u32 flags) { return dev_open(m, a, flags, 1); }
T2(aux_open)
static u32 THISCALL vdev_open(void *m, u32 a, u32 flags) { return dev_open(m, a, flags, 0); }
T2(vdev_open)

// Closing: the soundx object's stop (slot 0x10), then freed; the voice device frees through its own slot 4.
static u32 dev_close(void *d, int fn_free) {
    void *o = PTR(d, DEV_SX);
    if (!o) return 0;
    v0(o, 0x10);
    void *f;
    if (PTR(d, DEV_SX) && (f = fn(fn_free))) {
        ((u32(*)(void))f)();
        PTR(d, DEV_SX) = 0;
    }
    PTR(d, DEV_SX) = 0;
    return 0;
}
static u32 THISCALL mix_close(void *m) { return dev_close(m, FN_MIXER_FREE); }
T0(mix_close)
static u32 THISCALL aux_close(void *m) { return dev_close(m, FN_AUX_FREE); }
T0(aux_close)
static u32 THISCALL vdev_close(void *m) {
    void *o = PTR(m, DEV_SX);
    if (o) {
        v0(o, 0x10);
        v0(m, 4);
        PTR(m, DEV_SX) = 0;
    }
    return 0;
}
T0(vdev_close)

// The other devices' constructors and destructors.
static u32 dev_ctor(void *d, u32 vt) {
    set_vtable(d, VT_NONE);
    memset((uint8_t *)d + 4, 0, 4);
    AT(d, 0xc) = 0;
    AT(d, 0x18) = 0;
    AT(d, 0x1c) = 0;
    AT(d, 0x10) = 0;
    AT(d, DEV_SX) = 0;
    AT(d, 8) = 0x7f;
    set_vtable(d, vt);
    return (u32)(uintptr_t)d;
}
static u32 THISCALL aux_ctor(void *d) { return dev_ctor(d, VT_AUX); }
T0(aux_ctor)
static u32 THISCALL vdev_ctor(void *d) { return dev_ctor(d, VT_VDEV); }
T0(vdev_ctor)
static u32 dev_dtor(void *d) {
    set_vtable(d, VT_NONE);
    void *o = PTR(d, DEV_SX);
    return o ? v0(o, 0x10) : 0;
}
static u32 THISCALL aux_dtor(void *d) { return dev_dtor(d); }
T0(aux_dtor)
static u32 THISCALL vdev_dtor(void *d) { return dev_dtor(d); }
T0(vdev_dtor)

// Stopping every sound for a change of the mixer's format: the loaded sounds that say they are loaded and are not
// streaming (flags 1 without 4) are unloaded and set aside in a chain of their own, the soundx object's slot 0x18
// called, and then each set-aside sound loaded again from its name, last first.
static u32 THISCALL mix_stop_all(void *m, u32 arg) {
    if (!PTR(m, DEV_SX)) return 2;
    void *kept = NULL;
    for (void *s = GP(A_HEAD); s;) {
        if ((v0(s, 0x70) & 1) && !(v0(s, 0x70) & 4)) {
            void *next = (void *)(uintptr_t)v0(s, 0x64);
            v0(s, 0x14);
            if (!kept) {
                PTR(s, S_PREV) = 0;
                PTR(s, S_NEXT) = 0;
            } else {
                PTR(kept, S_NEXT) = s;
                PTR(s, S_PREV) = kept;
            }
            kept = s;
            s = next;
        } else
            s = (void *)(uintptr_t)v0(s, 0x64);
    }
    v1(PTR(m, DEV_SX), 0x18, arg);
    while (kept) {
        void *s = kept;
        kept = (void *)(uintptr_t)v0(s, 0x68);
        u32 name = AT(s, S_NAME);
        AT(s, S_NEXT) = 0;
        AT(s, S_PREV) = 0;
        v1(s, 0x10, name);
    }
    return 0;
}
T1(mix_stop_all)

// The channels.
static uint8_t *channel(void *m, u32 ch) { return (uint8_t *)m + MIX_CHANNELS + ch * CH_SIZE; }

static u32 THISCALL chan_add(void *m, u32 ch, u32 wave) {
    if (ch > 15 || !wave) return 0xa;
    list_append(channel(m, ch) + CH_LIST, wave);
    AT((void *)(uintptr_t)wave, W_CHAN) = ch;
    return 0;
}
T2(chan_add)

static u32 THISCALL chan_remove(void *m, u32 wave) {
    void *w = (void *)(uintptr_t)wave;
    if (!w || AT(w, W_CHAN) >= 16) return 0xa;
    uint8_t *l = channel(m, AT(w, W_CHAN)) + CH_LIST;
    void *n = PTR(l, L_HEAD);
    while (n && PTR(n, N_DATA) != w) n = PTR(n, N_NEXT);
    if (n) {
        void *prev = PTR(n, N_PREV), *next = PTR(n, N_NEXT);
        if (prev) PTR(prev, N_NEXT) = next;
        else PTR(l, L_HEAD) = next;
        if (next) {
            PTR(next, N_PREV) = PTR(n, N_PREV);
            PTR(l, L_ITER) = next;
        } else {
            PTR(l, L_ITER) = 0;
            PTR(l, L_TAIL) = PTR(n, N_PREV);
        }
        op_delete(n);
        AT(l, L_COUNT)--;
    }
    AT(w, W_CHAN) = 0x10;
    return 0;
}
T1(chan_remove)

// A channel's waves each given `slot` (no arguments, or their own volume for slot 0x40), through the list's iterator.
static void chan_each(uint8_t *c, int slot) {
    uint8_t *l = c + CH_LIST;
    PTR(l, L_ITER) = PTR(l, L_HEAD);
    void *n = PTR(l, L_ITER);
    while (n && PTR(n, N_DATA)) {
        void *w = PTR(n, N_DATA);
        if (slot == 0x40) v1(w, 0x40, AT(w, S_VOL));
        else v0(w, slot);
        n = PTR(l, L_ITER);
        if (!n) break;
        n = PTR(n, N_NEXT);
        PTR(l, L_ITER) = n;
    }
}

static u32 THISCALL chan_volume(void *m, u32 ch, u32 v) {
    if (ch > 15 || v > 0x7f) return 0xa;
    uint8_t *c = channel(m, ch);
    AT(c, CH_VOL) = v;
    chan_each(c, 0x40);
    return 0;
}
T2(chan_volume)

static u32 THISCALL chan_get_volume(void *m, u32 ch) { return ch > 15 ? 0 : AT(channel(m, ch), CH_VOL); }
T1(chan_get_volume)

// Enabling a channel cues each of its waves again; disabling unloads them.
static u32 THISCALL chan_enable(void *m, u32 ch) {
    if (ch > 15) return 0xa;
    uint8_t *c = channel(m, ch);
    if (!c[CH_ENABLED]) {
        chan_each(c, 0x8c);
        c[CH_ENABLED] = 1;
    }
    return 0;
}
T1(chan_enable)

static u32 THISCALL chan_disable(void *m, u32 ch) {
    if (ch > 15) return 0xa;
    uint8_t *c = channel(m, ch);
    if (c[CH_ENABLED]) {
        chan_each(c, 0x14);
        c[CH_ENABLED] = 0;
    }
    return 0;
}
T1(chan_disable)

static uint8_t THISCALL chan_disabled(void *m, u32 ch) { return ch > 15 ? 1 : !channel(m, ch)[CH_ENABLED]; }
SE_ENTRY(uint8_t, chan_disabled, (void *m, u32 ch), (m, ch))

static u32 THISCALL chan_ctor(void *c) {
    AT(c, CH_LIST + L_HEAD) = 0;
    AT(c, CH_LIST + L_TAIL) = 0;
    AT(c, CH_LIST + L_ITER) = 0;
    AT(c, CH_LIST + L_COUNT) = 0;
    AT(c, CH_VOL) = 0x7f;
    BYTE(c, CH_ENABLED) = 1;
    return (u32)(uintptr_t)c;
}
T0(chan_ctor)

// The channel list's destructor: its nodes freed from the head, stopping early at one that holds no wave.
static u32 THISCALL list_dtor(void *c) {
    uint8_t *l = (uint8_t *)c + CH_LIST;
    void *n = PTR(l, L_HEAD);
    while (n) {
        void *next = PTR(n, N_NEXT);
        if (next) {
            PTR(next, N_PREV) = 0;
            PTR(l, L_HEAD) = next;
        } else {
            PTR(l, L_TAIL) = 0;
            PTR(l, L_HEAD) = 0;
        }
        void *data = PTR(n, N_DATA);
        op_delete(n);
        AT(l, L_COUNT)--;
        if (!data) break;
        n = PTR(l, L_HEAD);
    }
    return 0;
}
T0(list_dtor)

static u32 THISCALL list_append(void *l, u32 data) {
    void **n = op_new(0xc);
    if (n) {
        n[N_PREV / 4] = 0;
        n[N_NEXT / 4] = 0;
        n[N_DATA / 4] = (void *)(uintptr_t)data;
    }
    void *tail = PTR(l, L_TAIL);
    if (tail) {
        PTR(tail, N_NEXT) = n;
        n[N_PREV / 4] = PTR(l, L_TAIL);
        PTR(l, L_TAIL) = n;
    } else {
        PTR(l, L_HEAD) = n;
        PTR(l, L_TAIL) = n;
    }
    return ++AT(l, L_COUNT);
}
T1(list_append)

// ---- The library ----

static void forget_library(void) {
    G(A_READY) = 0;
    void *h = GP(A_DLL);
    if (h) {
        (*(u32(STD **)(void *))game_at(IAT_FREELIBRARY))(h);
        GP(A_DLL) = 0;
    }
    memset(game_at(A_FNS), 0, 4 * N_FNS);
}

static void warn(u32 text) {
    ((void (*)(const char *, const char *))game_at(F_WARN))(game_at(text), game_at(0x66e2d8));
}

// load_sound_dll: soundx.dll and its eleven entry points by ordinal, then the version checks (warnings only).
static u32 load_sound_dll(void) {
    if (GP(A_DLL)) return 0;
    void *h = (*(void *(STD **)(const char *))game_at(IAT_LOADLIBRARY))(game_at(A_DLL_NAME));
    GP(A_DLL) = h;
    if (!h) return 1;
    void *(STD *getproc)(void *, u32) = *(void *(STD **)(void *, u32))game_at(IAT_GETPROC);
    for (int i = 0; i < N_FNS; i++) {
        void *p = getproc(GP(A_DLL), (u32)(i + 1) & 0xffff);
        GP(A_FNS + 4 * i) = p;
        if (!p) {
            forget_library();
            G(A_READY) = 0;
            return 1;
        }
    }
    u32 v = GP(A_DLL) ? ((u32(*)(void))fn(FN_VERSION))() : 0;
    int (*one)(void) = (int (*)(void))game_at(F_ONE);
    if ((v & 0xff00) != 0x100) warn(0x66e258);
    if (one() != 1) warn(0x66e2f0);
    if ((u32)one() != (v >> 8 & 0xff)) warn(0x66e370);
    return 0;
}
SE_CENTRY(u32, load_sound_dll, (void), ())

// sound_init: the library, soundx's start, the mixer (with the caller's window and flags) and the devices flags 2
// and 8 ask for.
static u32 sound_init(u32 a, u32 flags) {
    u32 r = load_sound_dll();
    if (r) return r;
    if (GP(A_DLL)) ((u32(*)(u32, u32))fn(FN_START))(0, 0);
    r = mix_open(game_at(A_MIXER), a, flags);
    if (r) {
        forget_library();
        return r;
    }
    if (flags & 2) aux_open(game_at(A_AUX), a, 2);
    if (flags & 8) vdev_open(game_at(A_VDEV), a, flags);
    G(A_READY) = 1;
    return 0;
}
SE_CENTRY(u32, sound_init, (u32 a, u32 flags), (a, flags))

// sound_shutdown: every loaded sound's soundx object closed and its name freed, the devices closed, the library let
// go.
static u32 sound_shutdown(void) {
    if (!ready()) return 1;
    ((u32(*)(void))fn(FN_STOP_ALL))();
    for (void *s; (s = GP(A_HEAD));) {
        void *o = PTR(s, S_SX);
        if (o) {
            if (ready()) sx_close(o);
            PTR(s, S_SX) = 0;
        }
        void *name = PTR(s, S_NAME);
        if (name) {
            op_delete(name);
            PTR(s, S_NAME) = 0;
        }
        v0(s, 0x80);
    }
    aux_close(game_at(A_AUX));
    mix_close(game_at(A_MIXER));
    vdev_close(game_at(A_VDEV));
    forget_library();
    return 0;
}
SE_CENTRY(u32, sound_shutdown, (void), ())

static u32 sound_version(void) { return GP(A_DLL) ? ((u32(*)(void))fn(FN_VERSION))() : 0; }
SE_CENTRY(u32, sound_version, (void), ())

// ---- Every sound ----

// The list of loaded sounds.
static void unlink_sound(void *s) {
    void *prev = PTR(s, S_PREV), *next = PTR(s, S_NEXT);
    if (prev) PTR(prev, S_NEXT) = next;
    else GP(A_HEAD) = next;
    if (next) PTR(next, S_PREV) = PTR(s, S_PREV);
    else GP(A_TAIL) = PTR(s, S_PREV);
    PTR(s, S_NEXT) = 0;
    AT(s, S_FLAGS) &= ~2u;
    PTR(s, S_PREV) = 0;
}

static u32 THISCALL snd_list_add(void *s) {
    if (PTR(s, S_NEXT) || PTR(s, S_PREV)) return 0;
    void *tail = GP(A_TAIL);
    if (!tail) {
        GP(A_HEAD) = s;
        GP(A_TAIL) = s;
    } else {
        PTR(s, S_PREV) = tail;
        GP(A_TAIL) = s;
        PTR(tail, S_NEXT) = s;
    }
    AT(s, S_FLAGS) |= 2;
    PTR(s, S_NEXT) = 0;
    if (!tail) PTR(s, S_PREV) = 0;
    return 0;
}
T0(snd_list_add)


// What every sound's destructor ends with (the base's, inlined in each class's): the name freed, the soundx object
// closed, out of the list.
// Its answer is what the original leaves in eax: the flags word when the sound was in the list, else the soundx
// object's close answer (the object itself when the library is not ready), else 0. Every destructor ends here, so
// theirs is the same (the scene's sound log compares it).
static u32 sound_teardown(void *s) {
    u32 r = 0;
    set_vtable(s, VT_SOUND);
    if (PTR(s, S_NAME)) {
        op_delete(PTR(s, S_NAME));
        PTR(s, S_NAME) = 0;
    }
    if (PTR(s, S_SX)) {
        r = ready() ? sx_close(PTR(s, S_SX)) : (u32)(uintptr_t)PTR(s, S_SX);
        PTR(s, S_SX) = 0;
    }
    if (AT(s, S_FLAGS) & 2) {
        unlink_sound(s);
        r = AT(s, S_FLAGS);
    }
    set_vtable(s, VT_OBJ);
    return r;
}
static u32 THISCALL snd_dtor(void *s) { return sound_teardown(s); }
T0(snd_dtor)

// What every sound's constructor starts with (the base object's and the base sound's).
static void sound_setup(void *s) {
    set_vtable(s, VT_OBJ);
    AT(s, S_VOL) = 0x7f;
    AT(s, S_PRIO) = 0;
    memset((uint8_t *)s + 0xc, 0, 0x24);
    AT(s, S_LOOP) = 0;
    set_vtable(s, VT_SOUND);
    AT(s, S_PREV) = 0;
    AT(s, S_NEXT) = 0;
    AT(s, S_SX) = 0;
    AT(s, S_NAME) = 0;
    memset((uint8_t *)s + S_FLAGS, 0, 4);
    AT(s, S_FLAGS) &= ~1u;
    AT(s, S_FADE) = 1000;
    if (PTR(s, S_SX)) v1(PTR(s, S_SX), 0, 1000);
    AT(s, S_KIND) = 0;
}

static u32 THISCALL snd_set_kind(void *s, u32 kind) {
    uint32_t bit = soundeng_kind_bit((int)kind);
    AT(s, S_KIND) = bit ? kind : 0;
    AT(s, S_FLAGS) |= bit;
    return kind;
}
T1(snd_set_kind)

// Loading: the file found, a soundx object opened for it (kind 1) unless there is one (which must then answer 0 to
// slot 0x60), the soundx object's load (slot 0x10); a sound newly loaded goes into the list and starts its loop. The
// found path is kept as the name either way.
static u32 THISCALL snd_load(void *s, u32 name) {
    char *path = find_file((const char *)(uintptr_t)name);
    if (!path) return 0xa;
    if (!ready()) return 1;
    void **p = &PTR(s, S_SX);
    if (!*p) {
        u32 r = sx_open(p, path, 1);
        if (r) return r;
    } else if (v0(*p, 0x60))
        return 0xf;
    u32 r = v1(*p, 0x10, (u32)(uintptr_t)path);
    u32 flags = AT(s, S_FLAGS);
    if (!r) {
        if (!(flags & 1)) {
            AT(s, S_FLAGS) = flags | 1;
            v0(s, 0x7c);
            if (AT(s, S_LOOP)) v1(*p, 0x48, 1);
        }
    } else
        AT(s, S_FLAGS) = flags & ~1u;
    char *copy = heap_copy(path);
    if (PTR(s, S_NAME)) op_delete(PTR(s, S_NAME));
    PTR(s, S_NAME) = copy;
    return r;
}
T1(snd_load)

static u32 THISCALL snd_unload(void *s) {
    u32 r = 0;
    if (PTR(s, S_SX)) r = v0(PTR(s, S_SX), 0x14);
    v0(s, 0x80);
    PTR(s, S_SX) = 0;
    AT(s, S_FLAGS) &= ~1u;
    return r;
}
T0(snd_unload)

static u32 THISCALL snd_set_volume(void *s, u32 v) {
    v &= 0x7f;
    AT(s, S_VOL) = v;
    return PTR(s, S_SX) ? v1(PTR(s, S_SX), 0x40, v) : v;
}
T1(snd_set_volume)
static u32 THISCALL snd_set_loop(void *s, u32 v) {
    AT(s, S_LOOP) = v;
    return PTR(s, S_SX) ? v1(PTR(s, S_SX), 0x48, v) : v;
}
T1(snd_set_loop)
static u32 THISCALL snd_set_34(void *s, u32 v) {
    AT(s, S_34) = v;
    return PTR(s, S_SX) ? v1(PTR(s, S_SX), 0x4c, v) : v;
}
T1(snd_set_34)
static u32 THISCALL snd_set_fade(void *s, u32 ms) {
    if (!ms) return 0xa;
    AT(s, S_FADE) = ms;
    if (PTR(s, S_SX)) v1(PTR(s, S_SX), 0, ms);
    return 0;
}
T1(snd_set_fade)
static u32 THISCALL snd_set_fade2(void *s, u32 ms) {
    if (!ms) return 0xa;
    AT(s, S_FADE) = ms;
    if (PTR(s, S_SX)) v1(PTR(s, S_SX), 0x54, ms);
    return 0;
}
T1(snd_set_fade2)
static u32 THISCALL snd_fade(void *s) {
    return AT(s, S_FADE) && PTR(s, S_SX) ? v0(PTR(s, S_SX), 0x28) : 0x13;
}
T0(snd_fade)
static u32 THISCALL snd_fade_in(void *s) {
    return AT(s, S_FADE) && PTR(s, S_SX) ? v0(PTR(s, S_SX), 0x30) : 0x13;
}
T0(snd_fade_in)
// A fade over `ms`: the time set (slot 0), then the fade (slot 0x28); the second form sets it through slot 0x54.
static u32 THISCALL snd_fade_ms(void *s, u32 ms) {
    u32 r = v1(s, 0, ms);
    return r ? r : v0(s, 0x28);
}
T1(snd_fade_ms)
static u32 THISCALL snd_fade_ms2(void *s, u32 ms) {
    u32 r = v1(s, 0x54, ms);
    return r ? r : v0(s, 0x28);
}
T1(snd_fade_ms2)
static u32 THISCALL snd_set_priority(void *s, u32 p) {
    int v = soundeng_clamp((int32_t)p, -0x40, 0x3f);
    SAT(s, S_PRIO) = v;
    return PTR(s, S_SX) ? v1(PTR(s, S_SX), 0x44, (u32)v) : (u32)v;
}
T1(snd_set_priority)

static u32 THISCALL snd_delete(void *s, u32 flags) {
    sound_teardown(s);
    if (flags & 1) op_delete(s);
    return (u32)(uintptr_t)s;
}
T1(snd_delete)

// ---- The Wave ----

static u32 THISCALL wave_ctor(void *w) {
    sound_setup(w);
    set_vtable(w, VT_WAVE);
    memset((uint8_t *)w + S_OWN, 0, 4);
    AT(w, S_FLAGS) |= 4;
    snd_set_kind(w, 1);
    AT(w, W_PAN) = 0;
    AT(w, W_RATE) = 0x3f800000;  // 1.0f
    AT(w, W_CHAN) = 0x10;
    AT(w, W_LEN) = 0;
    AT(w, W_START) = 0;
    return (u32)(uintptr_t)w;
}
T0(wave_ctor)

static u32 THISCALL wave_dtor(void *w) {
    set_vtable(w, VT_WAVE);
    if (AT(w, W_CHAN) < 16) chan_remove(game_at(A_MIXER), (u32)(uintptr_t)w);
    if (PTR(w, S_NAME)) op_delete(PTR(w, S_NAME));
    PTR(w, S_NAME) = 0;
    if (AT(w, S_FLAGS) & 2) unlink_sound(w);
    return sound_teardown(w);
}
T0(wave_dtor)

static u32 THISCALL wave_delete(void *w, u32 flags) {
    wave_dtor(w);
    if (flags & 1) op_delete(w);
    return (u32)(uintptr_t)w;
}
T1(wave_delete)

static u32 THISCALL wave_cue(void *w);

// Playing: not on a disabled channel; a one-shot (own flag 0x10) is cued first if it has no soundx object, sets its
// volume first if it is on a channel, and afterwards notes the time, leaves the list and drops its soundx object
// (soundx.dll frees it when it ends).
static u32 THISCALL wave_play(void *w) {
    u32 r = 0;
    if (AT(w, W_CHAN) < 16) {
        if (chan_disabled(game_at(A_MIXER), AT(w, W_CHAN))) return 0x14;
        if (AT(w, S_OWN) & 0x10) v1(w, 0x40, AT(w, S_VOL));
    }
    if (PTR(w, S_SX)) r = v0(PTR(w, S_SX), 0x1c);
    else if (BYTE(w, S_OWN) & 0x10) {
        wave_cue(w);
        if (PTR(w, S_SX)) r = v0(PTR(w, S_SX), 0x1c);
    } else
        r = 0x14;
    if (BYTE(w, S_OWN) & 0x10) {
        AT(w, W_START) = time_now();
        v0(w, 0x80);
        PTR(w, S_SX) = 0;
    }
    return r;
}
T0(wave_play)

// The Wave's init: its name and flags kept for later loads; a streamed Wave (flags 4) opens its soundx object now.
static u32 THISCALL wave_init(void *w, u32 name, u32 flags) {
    u32 streamed = flags & 4;
    if (streamed && (flags & 0x10)) return flags;
    if (streamed && (flags & 0x80)) return flags;
    char *path = find_file((const char *)(uintptr_t)name);
    if (!path) return 0;
    if (PTR(w, S_NAME)) op_delete(PTR(w, S_NAME));
    PTR(w, S_NAME) = heap_copy(path);
    uint32_t *own = (uint32_t *)((uint8_t *)w + S_OWN);
    memset(own, 0, 4);
    if (streamed) {
        *own |= 2;
        if (!PTR(w, S_SX) && ready() && !sx_open(&PTR(w, S_SX), path, 1)) {
            void **vt = *(void ***)PTR(w, S_SX);
            u32 f = v0(w, 0x70);
            ((u32(THISCALL *)(void *, u32))vt[0x6c / 4])(PTR(w, S_SX), f);
            v0(w, 0x7c);
        }
        if (PTR(w, S_SX)) v1(PTR(w, S_SX), 0x6c, flags);
    }
    u32 r = flags;
    if (flags & 1) *own |= 1;
    if ((flags & 0x10) && !streamed) *own |= 4;
    if (flags & 2) v1(w, 0x48, 1);
    if (flags & 0x40) *own |= 8;
    if (flags & 0x80) *own |= 0x10;
    if (flags & 0x100) r = *own |= 0x20;
    return r;
}
T2(wave_init)

static u32 THISCALL wave_playing(void *w) {
    void *o = PTR(w, S_SX);
    if (o) return v0(o, 0x5c);
    if (!(AT(w, S_OWN) & 0x10) || !AT(w, W_START)) return 0;
    return AT(w, W_LEN) > time_now() - AT(w, W_START);
}
T0(wave_playing)

// Loading a Wave from a file: its soundx object opened with the flags its words give, loaded, and given the Wave's
// length, volume, pan and priority.
static u32 THISCALL wave_load(void *w, u32 name) {
    if (!PTR(w, S_SX)) {
        if (!ready()) return 1;
        u32 r = sx_open(&PTR(w, S_SX), (const char *)(uintptr_t)name, 1);
        if (r) return r;
    }
    u32 f = BYTE(w, S_OWN) & 1 ? 1 : 0;
    if (v0(w, 0x58)) f |= 2;
    if (AT(w, S_OWN) & 8) f |= 0x40;
    if (AT(w, S_OWN) & 0x10) f |= 0x80;
    v1(PTR(w, S_SX), 0x6c, f);
    u32 r = snd_load(w, name);
    if (r) return r;
    AT(w, W_LEN) = v0(PTR(w, S_SX), 0xc4);
    v1(PTR(w, S_SX), 0x40, AT(w, S_VOL));
    v1(PTR(w, S_SX), 0x98, AT(w, W_PAN));
    v1(PTR(w, S_SX), 0x44, AT(w, S_PRIO));
    return 0;
}
T1(wave_load)

// Cueing: the Wave loaded again from its kept name, with the open flags its words give.
static u32 THISCALL wave_cue(void *w) {
    u32 name = AT(w, S_NAME);
    if (!name) return 8;
    if (!PTR(w, S_SX)) {
        if (!ready()) return 1;
        u32 r = sx_open(&PTR(w, S_SX), (const char *)(uintptr_t)name, 1);
        if (r) return r;
    }
    u32 f = BYTE(w, S_OWN) & 1 ? 1 : 0;
    if (v0(w, 0x58)) f |= 2;
    f |= soundeng_cue_flags(AT(w, S_OWN));
    v1(PTR(w, S_SX), 0x6c, f);
    u32 r = snd_load(w, name);
    if (r) return r;
    AT(w, W_LEN) = v0(PTR(w, S_SX), 0xc4);
    return 0;
}
T0(wave_cue)

static u32 THISCALL wave_load2(void *w, u32 name, u32 flags) {
    v2(w, 0x88, name, flags);
    if (flags & 4) return 0;
    return v0(w, 0x8c);
}
T2(wave_load2)

// Starting a streamed Wave: opened from its name if need be, the soundx object's start (slot 0x84); a Wave newly
// started goes into the list and starts its loop.
static u32 THISCALL wave_start(void *w) {
    u32 name = AT(w, S_NAME);
    if (!name) return 8;
    if (!PTR(w, S_SX)) {
        if (!ready()) return 1;
        u32 r = sx_open(&PTR(w, S_SX), (const char *)(uintptr_t)name, 1);
        if (r) return r;
    }
    u32 f = BYTE(w, S_OWN) & 1 ? 1 : 0;
    if (v0(w, 0x58)) f |= 2;
    v1(PTR(w, S_SX), 0x6c, f);
    u32 r = v0(PTR(w, S_SX), 0x84);
    if (!r && !(AT(w, S_FLAGS) & 1)) {
        AT(w, S_FLAGS) |= 1;
        v0(w, 0x7c);
        if (AT(w, S_LOOP)) v1(PTR(w, S_SX), 0x48, 1);
    }
    return r;
}
T0(wave_start)

static u32 THISCALL wave_unload(void *w) {
    u32 r = 0;
    if (PTR(w, S_SX)) r = v0(PTR(w, S_SX), 0x14);
    uint8_t own = BYTE(w, S_OWN);
    PTR(w, S_SX) = 0;
    if (!(own & 2)) v0(w, 0x80);
    AT(w, S_FLAGS) &= ~1u;
    return r;
}
T0(wave_unload)

static u32 THISCALL wave_pan(void *w, u32 pan) {
    int p = soundeng_clamp((int32_t)pan, -1200, 1200);
    SAT(w, W_PAN) = p;
    if (PTR(w, S_SX)) v1(PTR(w, S_SX), 0x98, (u32)p);
    return 0;
}
T1(wave_pan)

static u32 THISCALL wave_set_flags(void *w, u32 f) {
    if (f & 2) AT(w, S_LOOP) = 1;
    AT(w, S_OWN) = soundeng_own_from_flags(AT(w, S_OWN), f);
    if (PTR(w, S_SX)) v1(PTR(w, S_SX), 0x6c, f);
    return 0;
}
T1(wave_set_flags)

static u32 THISCALL wave_get_flags(void *w) {
    u32 r = PTR(w, S_SX) ? v0(PTR(w, S_SX), 0x70) : 0;
    return soundeng_flags_from_own(r, AT(w, S_OWN), AT(w, S_LOOP) != 0);
}
T0(wave_get_flags)

static u32 THISCALL wave_xc0(void *w, u32 buf, u32 n, u32 clear) {
    if (PTR(w, S_SX)) return v3(PTR(w, S_SX), 0xc0, buf, n, clear);
    if (clear) *(char *)(uintptr_t)buf = 0;
    return 1;
}
T3(wave_xc0)

static u32 THISCALL wave_set_rate(void *w, u32 v) {
    AT(w, W_RATE) = v;
    return PTR(w, S_SX) ? v1(PTR(w, S_SX), 0xe0, v) : 0x14;
}
T1(wave_set_rate)

// The volume: kept as given (0..127), and on a channel scaled by the channel's volume before soundx gets it.
static u32 THISCALL wave_volume(void *w, u32 v) {
    v &= 0x7f;
    AT(w, S_VOL) = v;
    u32 ch = AT(w, W_CHAN);
    if (ch < 16)
        v = soundeng_channel_volume((int)v, *(double *)game_at(A_VOLUME_SCALE),
                                    AT(channel(game_at(A_MIXER), ch), CH_VOL));
    return PTR(w, S_SX) ? v1(PTR(w, S_SX), 0x40, v) : v;
}
T1(wave_volume)

// ---- The stream ----

static u32 THISCALL strm_dtor(void *s) {
    set_vtable(s, VT_STREAM);
    if (PTR(s, S_NAME)) op_delete(PTR(s, S_NAME));
    void *o = PTR(s, S_SX);
    PTR(s, S_NAME) = 0;
    if (o && ready()) sx_close(o);
    PTR(s, S_SX) = 0;
    return sound_teardown(s);
}
T0(strm_dtor)

static u32 THISCALL strm_delete(void *s, u32 flags) {
    strm_dtor(s);
    if (flags & 1) op_delete(s);
    return (u32)(uintptr_t)s;
}
T1(strm_delete)

static u32 THISCALL strm_set_volume(void *s, u32 v) {
    u32 r = 0;
    if (PTR(s, S_SX)) r = v1(PTR(s, S_SX), 0x40, v);
    AT(s, S_VOL) = v & 0x7f;
    return r;
}
T1(strm_set_volume)

static u32 THISCALL strm_set_name(void *s, u32 name, u32 unused) {
    (void)unused;
    if (name) {
        if (PTR(s, S_NAME)) op_delete(PTR(s, S_NAME));
        PTR(s, S_NAME) = 0;
        PTR(s, S_NAME) = heap_copy((const char *)(uintptr_t)name);
    }
    memset((uint8_t *)s + S_OWN, 0, 1);
    return (u32)(uintptr_t)((uint8_t *)s + S_OWN);
}
T2(strm_set_name)

// The loop flag (bit 0 of the byte at +0x54), set on the soundx object too, as if it were one of the game's.
static u32 THISCALL strm_set_looping(void *s, u32 v) {
    uint8_t b = BYTE(s, S_OWN);
    BYTE(s, S_OWN) = (uint8_t)(((b ^ v) & 1) ^ b);
    void *o = PTR(s, S_SX);
    if (o) strm_set_looping(o, v);
    return 0;
}
T1(strm_set_looping)

// The stream's load: a soundx object (kind 2) opened if there is none; with one already there the answer is the name
// pointer itself (a quirk), unless the name is NULL.
static u32 THISCALL strm_load(void *s, u32 name) {
    u32 r;
    if (!PTR(s, S_SX)) {
        if (!ready()) return 1;
        r = sx_open(&PTR(s, S_SX), (const char *)(uintptr_t)name, 2);
    } else
        r = name;
    return r ? r : snd_load(s, name);
}
T1(strm_load)

static u32 THISCALL strm_reload(void *s) {
    u32 name = AT(s, S_NAME);
    if (!name) return 8;
    if (!PTR(s, S_SX)) {
        if (!ready()) return 1;
        u32 r = sx_open(&PTR(s, S_SX), (const char *)(uintptr_t)name, 2);
        if (r) return r;
    }
    return snd_load(s, name);
}
T0(strm_reload)

// Unloading: a stream that is not playing is closed; one still playing is only stopped (soundx.dll frees it).
static u32 THISCALL strm_unload(void *s) {
    u32 r = 0;
    if (PTR(s, S_SX)) {
        u32 playing = v0(s, 0x5c);
        void *o = PTR(s, S_SX);
        if (!playing) {
            v0(o, 0x14);
            if (ready()) sx_close(PTR(s, S_SX));
        } else
            r = v0(o, 0x14);
        PTR(s, S_SX) = 0;
    }
    v0(s, 0x80);
    AT(s, S_FLAGS) &= ~1u;
    return r;
}
T0(strm_unload)

// ---- The ambient set's base ----

static u32 THISCALL amb_ctor(void *s) {
    sound_setup(s);
    set_vtable(s, VT_STREAM);
    memset((uint8_t *)s + S_OWN, 0, 1);
    AT(s, S_FLAGS) |= 8;
    BYTE(s, S_OWN) |= 1;
    set_vtable(s, VT_AMB);
    snd_set_kind(s, 5);
    return (u32)(uintptr_t)s;
}
T0(amb_ctor)

// Loading an ambient set: the old one unloaded first; the soundx object (kind 5) is given the set's loop flag as a
// stream is (through its byte +0x54).
static u32 THISCALL amb_load(void *s, u32 name) {
    char buf[0x104];
    strcpy(buf, (const char *)(uintptr_t)name);
    char *path = find_file(buf);
    if (!path) return 0xa;
    void **p = &PTR(s, S_SX);
    if (!*p || (v0(s, 0x14), !*p)) {
        if (!ready()) return 1;
        u32 r = sx_open(p, path, 5);
        if (r) return r;
    }
    uint8_t *o = *p;
    uint8_t x = BYTE(s, S_OWN) & 1, b = o[S_OWN];
    o[S_OWN] = (uint8_t)(((b ^ x) & 1) ^ b);
    if (PTR(o, S_SX)) strm_set_looping(PTR(o, S_SX), x);
    return snd_load(s, (u32)(uintptr_t)path);
}
T1(amb_load)

static u32 THISCALL amb_unload(void *s) {
    if (PTR(s, S_SX)) v0(PTR(s, S_SX), 0x14);
    v0(s, 0x80);
    PTR(s, S_SX) = 0;
    AT(s, S_FLAGS) &= ~1u;
    return 0;
}
T0(amb_unload)

// ---- The voice classes ----

static u32 THISCALL vstrm_ctor(void *s) {
    sound_setup(s);
    set_vtable(s, VT_VSTREAM);
    snd_set_kind(s, 4);
    return (u32)(uintptr_t)s;
}
T0(vstrm_ctor)

static u32 THISCALL vstrm_dtor(void *s) {
    set_vtable(s, VT_VSTREAM);
    if (PTR(s, S_SX)) {
        v1(PTR(s, S_SX), 8, 1);
        PTR(s, S_SX) = 0;
    }
    return sound_teardown(s);
}
T0(vstrm_dtor)

static u32 THISCALL vstrm_delete(void *s, u32 flags) {
    vstrm_dtor(s);
    if (flags & 1) op_delete(s);
    return (u32)(uintptr_t)s;
}
T1(vstrm_delete)

// A voice class's start (slot 0x84): a soundx object of its kind opened (with no name) if need be, started with the
// arguments, closed again if the start failed (Voice Tx lets the answer 0x10 pass); then into the list.
static u32 voice_start(void *s, int kind, int n, u32 a, u32 b, u32 c, u32 d) {
    void **p = &PTR(s, S_SX);
    u32 r = 0;
    if (kind == 7) v0(s, 0x14);
    if (!*p) {
        if (!ready()) return 1;
        r = sx_open(p, NULL, kind);
        if (r) return r;
    }
    if (!*p) return r;
    r = n == 4 ? v4(*p, 0x84, a, b, c, d) : v3(*p, 0x84, a, b, c);
    if (r && !(kind == 7 && r == 0x10)) {
        if (ready()) sx_close(*p);
        *p = 0;
    }
    if (kind != 7 || *p) v0(s, 0x7c);
    return r;
}
static u32 THISCALL vstrm_start(void *s, u32 a, u32 b, u32 c, u32 d) { return voice_start(s, 4, 4, a, b, c, d); }
T4(vstrm_start)

// A voice class's unload: a soundx object still playing is stopped (slot 0x38), one that is not is closed.
static u32 voice_unload(void *s) {
    void *o = PTR(s, S_SX);
    if (o) {
        if (!v0(o, 0x5c)) {
            if (ready()) sx_close(PTR(s, S_SX));
        } else
            v0(PTR(s, S_SX), 0x38);
        PTR(s, S_SX) = 0;
    }
    v0(s, 0x80);
    return 0;
}

static u32 THISCALL vstrm_unload(void *s) { return voice_unload(s); }
T0(vstrm_unload)
static u32 THISCALL vrx_unload(void *s) { return voice_unload(s); }
T0(vrx_unload)

static u32 THISCALL vrx_ctor(void *s) {
    sound_setup(s);
    set_vtable(s, VT_VRX);
    char name[9];
    memcpy(name, game_at(A_VOICE_RX_NAME), 9);
    snd_set_kind(s, 6);
    PTR(s, S_NAME) = op_new(10);
    strcpy(PTR(s, S_NAME), name);
    return (u32)(uintptr_t)s;
}
T0(vrx_ctor)

static u32 THISCALL vrx_dtor(void *s) {
    set_vtable(s, VT_VRX);
    if (PTR(s, S_SX)) {
        v1(PTR(s, S_SX), 8, 1);
        PTR(s, S_SX) = 0;
    }
    if (PTR(s, S_NAME)) {
        op_delete(PTR(s, S_NAME));
        PTR(s, S_NAME) = 0;
    }
    return sound_teardown(s);
}
T0(vrx_dtor)

static u32 THISCALL vrx_delete(void *s, u32 flags) {
    vrx_dtor(s);
    if (flags & 1) op_delete(s);
    return (u32)(uintptr_t)s;
}
T1(vrx_delete)

static u32 THISCALL vrx_start(void *s, u32 a, u32 b, u32 c) { return voice_start(s, 6, 3, a, b, c, 0); }
T3(vrx_start)

static u32 THISCALL vtx_ctor(void *s) {
    sound_setup(s);
    set_vtable(s, VT_VTX);
    memset((uint8_t *)s + S_OWN, 0, 4);
    char name[9];
    memcpy(name, game_at(A_VOICE_TX_NAME), 9);
    PTR(s, S_NAME) = op_new(10);
    strcpy(PTR(s, S_NAME), name);
    snd_set_kind(s, 7);
    return (u32)(uintptr_t)s;
}
T0(vtx_ctor)

static u32 THISCALL vtx_dtor(void *s) {
    set_vtable(s, VT_VTX);
    if (PTR(s, S_SX) && ready()) sx_close(PTR(s, S_SX));
    void *name = PTR(s, S_NAME);
    PTR(s, S_SX) = 0;
    if (name) {
        op_delete(name);
        PTR(s, S_NAME) = 0;
    }
    return sound_teardown(s);
}
T0(vtx_dtor)

static u32 THISCALL vtx_delete(void *s, u32 flags) {
    vtx_dtor(s);
    if (flags & 1) op_delete(s);
    return (u32)(uintptr_t)s;
}
T1(vtx_delete)

// Voice Tx's talk (slot 0x90) and stop (slot 0x20): flag 1 of its byte +0x54, the devices told first.
static u32 THISCALL vtx_talk(void *s) {
    if (BYTE(s, S_OWN) & 1) return 0;
    u32 r = mix_x64(game_at(A_MIXER));
    if (r) return r;
    r = vdev_x58(game_at(A_VDEV));
    if (r) return r;
    if (PTR(s, S_SX) && (r = v0(PTR(s, S_SX), 0x90))) return r;
    AT(s, S_OWN) |= 1;
    return 0;
}
T0(vtx_talk)

static u32 THISCALL vtx_stop(void *s) {
    if (!(BYTE(s, S_OWN) & 1)) return 0;
    u32 r = vdev_x5c(game_at(A_VDEV));
    if (r) return r;
    AT(s, S_OWN) &= ~1u;
    mix_x60(game_at(A_MIXER));
    return PTR(s, S_SX) ? v0(PTR(s, S_SX), 0x20) : 0;
}
T0(vtx_stop)

static u32 THISCALL vtx_unload(void *s) {
    v0(s, 0x20);
    v0(s, 0x38);
    if (ready()) sx_close(PTR(s, S_SX));
    PTR(s, S_SX) = 0;
    return 0;
}
T0(vtx_unload)

static u32 THISCALL vtx_start(void *s, u32 a, u32 b, u32 c) { return voice_start(s, 7, 3, a, b, c, 0); }
T3(vtx_start)

// ---- The sweep: soundx.dll mocked one layer down ----

// The soundx classes the mocks stand for, and the arguments each vtable slot takes (the bytes it pops / 4).
enum { CLS_W, CLS_S, CLS_K4, CLS_K6, CLS_K7, CLS_MA, CLS_MB, CLS_MC, N_CLS };
enum { N_SLOTS = 0x130 / 4, N_STUBS = N_CLS * N_SLOTS };
static const char *const cls_name[N_CLS] = {"wave", "stream", "voice", "voice rx", "voice tx", "mixer", "device 2",
                                            "voice device"};
static uint8_t sx_nargs[N_CLS][N_SLOTS];
struct slot_args {
    uint16_t slot;
    uint8_t n;
};
static const struct slot_args args_sound[] = {
    {0x00, 1}, {0x10, 1}, {0x14, 0}, {0x18, 1}, {0x1c, 0}, {0x20, 0}, {0x28, 0}, {0x30, 0}, {0x34, 3}, {0x38, 0},
    {0x3c, 0}, {0x40, 1}, {0x44, 1}, {0x48, 1}, {0x4c, 1}, {0x54, 1}, {0x58, 0}, {0x5c, 0}, {0x60, 0}, {0x6c, 1},
    {0x70, 0}, {0x74, 0}, {0}};
static const struct slot_args args_w[] = {
    {0x84, 0}, {0x94, 1}, {0x98, 1}, {0xb4, 1}, {0xb8, 0}, {0xbc, 0}, {0xc0, 3}, {0xc4, 0}, {0xc8, 0}, {0xcc, 3},
    {0xd0, 1}, {0xd4, 1}, {0xd8, 1}, {0xdc, 0}, {0xe0, 1}, {0}};
static const struct slot_args args_s[] = {
    {0x84, 2},  {0x88, 1},  {0x8c, 1},  {0x90, 1},  {0x94, 2},  {0x98, 1},  {0x9c, 1},  {0xa0, 2},  {0xa4, 2},
    {0xa8, 1},  {0xac, 1},  {0xb0, 2},  {0xb4, 1},  {0xb8, 2},  {0xbc, 2},  {0xc0, 1},  {0xc4, 0},  {0xc8, 0},
    {0xd4, 1},  {0xd8, 2},  {0xdc, 3},  {0xe0, 1},  {0xe4, 1},  {0xe8, 1},  {0xec, 1},  {0xf0, 1},  {0xf4, 0},
    {0xf8, 1},  {0xfc, 1},  {0x100, 1}, {0x104, 1}, {0x108, 2}, {0x10c, 1}, {0x110, 1}, {0x114, 2}, {0x118, 1},
    {0x11c, 1}, {0x120, 1}, {0x124, 1}, {0x128, 2}, {0}};
static const struct slot_args args_k4[] = {{0x08, 1}, {0x84, 4}, {0x88, 1}, {0x8c, 1}, {0x90, 1}, {0x94, 0}, {0x98, 0}, {0}};
static const struct slot_args args_k6[] = {{0x08, 1}, {0x84, 3}, {0x88, 0}, {0x8c, 1}, {0x90, 0}, {0x94, 0}, {0}};
static const struct slot_args args_k7[] = {{0x84, 3}, {0x88, 0}, {0x8c, 1}, {0x90, 0}, {0x94, 0}, {0}};
static const struct slot_args args_ma[] = {
    {0x0c, 2}, {0x10, 0}, {0x14, 0}, {0x18, 1}, {0x1c, 3}, {0x20, 1}, {0x34, 0}, {0x38, 1}, {0x3c, 0}, {0x48, 0},
    {0x4c, 0}, {0x50, 1}, {0x54, 0}, {0x58, 0}, {0x60, 0}, {0x64, 0}, {0x68, 0}, {0x6c, 1}, {0x70, 0}, {0x74, 0},
    {0x78, 1}, {0x7c, 1}, {0x80, 1}, {0x84, 0}, {0x88, 3}, {0x8c, 3}, {0x90, 1}, {0x94, 1}, {0x98, 1}, {0x9c, 1},
    {0xa0, 1}, {0xa4, 1}, {0}};
static const struct slot_args args_mb[] = {{0x0c, 2}, {0x10, 0}, {0x54, 0}, {0x58, 0}, {0x5c, 0}, {0}};
static const struct slot_args args_mc[] = {{0x0c, 2}, {0x10, 0}, {0x58, 0}, {0x5c, 0}, {0x60, 1}, {0x64, 1}, {0}};

static void slots_fill(int cls, const struct slot_args *t) {
    for (; t->slot || t->n; t++) sx_nargs[cls][t->slot / 4] = t->n;
}
static void slots_init(void) {
    static int done;
    if (done) return;
    done = 1;
    for (int c = CLS_W; c <= CLS_K7; c++) slots_fill(c, args_sound);
    slots_fill(CLS_W, args_w);
    slots_fill(CLS_S, args_s);
    slots_fill(CLS_K4, args_k4);
    slots_fill(CLS_K6, args_k6);
    slots_fill(CLS_K7, args_k7);
    slots_fill(CLS_MA, args_ma);
    slots_fill(CLS_MB, args_mb);
    slots_fill(CLS_MC, args_mc);
}

// One stub per class and slot: `push id; jmp se_sx_common`, ten bytes each; se_sx_common asks se_sx_enter for the
// answer and the bytes to pop.
__asm__(".text\n"
        ".globl se_sx_stubs\n"
        "se_sx_stubs:\n"
        ".set se_i, 0\n"
        ".rept 608\n"
        "    .byte 0x68\n"
        "    .long se_i\n"
        "    .byte 0xe9\n"
        "    .long se_sx_common - . - 4\n"
        "    .set se_i, se_i + 1\n"
        ".endr\n"
        "se_sx_common:\n"
        // [esp] id, [esp+4] the caller's return address, [esp+8] the arguments
        "    pushl %edx\n"
        "    pushl %ecx\n"
        "    subl $4, %esp\n"        // the answer
        "    movl %esp, %eax\n"
        "    leal 20(%esp), %edx\n"  // the arguments
        "    pushl %eax\n"
        "    pushl %edx\n"
        "    pushl 12(%esp)\n"       // ecx
        "    pushl 24(%esp)\n"       // id
        "    call se_sx_enter\n"
        "    addl $16, %esp\n"
        "    movl %eax, %ecx\n"
        "    movl (%esp), %eax\n"
        "    movl 16(%esp), %edx\n"
        "    leal 20(%esp,%ecx), %esp\n"
        "    jmp *%edx\n");
_Static_assert(N_STUBS == 608, "the stub count in the assembly");
extern char se_sx_stubs[];
static void *mock_vt[N_CLS][N_SLOTS];

// What the recorder saw, in order.
enum { E_SX, E_FN, E_NEW, E_DELETE, E_FIND, E_WARN, E_LOADLIB, E_GETPROC, E_FREELIB, E_TIME };
static const char *const entry_name[] = {"slot", "soundx entry", "operator new", "operator delete", "find_file",
                                         "warning", "LoadLibraryA", "GetProcAddress", "FreeLibrary", "timeGetTime"};
struct se_entry {
    uint16_t type, id;
    uint8_t n;
    u32 ecx, arg[4], ret;
    char str[2][64];
};
enum { SE_MAX = 512 };
static struct se_entry se_log[SE_MAX];
static int se_n, se_cursor, se_overflow;
static char se_diff[480];
static enum { SE_OFF, SE_RECORD, SE_REPLAY } se_mode;
static pthread_t se_thread;
static uint32_t se_seed;

static int se_on(void) { return se_mode != SE_OFF && pthread_equal(pthread_self(), se_thread); }
static uint32_t se_rand(void) {
    se_seed = se_seed * 1103515245u + 12345u;
    return se_seed ^ se_seed >> 15;
}
static u32 se_pick(const u32 *v, int n) { return v[se_rand() % (unsigned)n]; }
#define SE_PICK(...) se_pick((const u32[]){__VA_ARGS__}, sizeof((const u32[]){__VA_ARGS__}) / sizeof(u32))

static void se_describe(char *out, size_t size, const struct se_entry *e) {
    int k;
    if (e->type == E_SX) k = snprintf(out, size, "%s slot %#x(this %#x", cls_name[e->id / N_SLOTS], e->id % N_SLOTS * 4, e->ecx);
    else k = snprintf(out, size, "%s %d(", entry_name[e->type], e->id);
    for (int i = 0; i < e->n && k < (int)size; i++) k += snprintf(out + k, size - k, ", %#x", e->arg[i]);
    for (int i = 0; i < 2 && k < (int)size; i++)
        if (e->str[i][0]) k += snprintf(out + k, size - k, ", \"%s\"", e->str[i]);
    if (k < (int)size) snprintf(out + k, size - k, ")");
}

// A call: recorded with the made-up answer, or compared with the recorded one and given its answer.
static u32 se_call(int type, int id, u32 ecx, int n, const u32 *a, const char *s0, const char *s1, u32 made_up) {
    struct se_entry e = {(uint16_t)type, (uint16_t)id, (uint8_t)n, ecx, {0}, made_up, {{0}}};
    for (int i = 0; i < n && i < 4; i++) e.arg[i] = a[i];
    const char *s[2] = {s0, s1};
    for (int i = 0; i < 2; i++)
        if (s[i]) snprintf(e.str[i], sizeof e.str[i], "%s", s[i] == (const char *)1 ? "(null)" : s[i]);
    if (se_mode == SE_RECORD) {
        if (se_n < SE_MAX) se_log[se_n] = e;
        else se_overflow = 1;
        se_n++;
        return made_up;
    }
    int at = se_cursor++;
    if (se_overflow || *se_diff) return made_up;
    char d[200];
    se_describe(d, sizeof d, &e);
    if (at >= se_n) {
        snprintf(se_diff, sizeof se_diff, "call %d into soundx: %s, original made only %d", at + 1, d, se_n);
        return made_up;
    }
    const struct se_entry *o = &se_log[at];
    if (o->type != e.type || o->id != e.id || o->n != e.n || o->ecx != e.ecx || memcmp(o->arg, e.arg, sizeof e.arg) ||
        memcmp(o->str, e.str, sizeof e.str)) {
        char od[200];
        se_describe(od, sizeof od, o);
        snprintf(se_diff, sizeof se_diff, "call %d into soundx: %s, original %s", at + 1, d, od);
        return made_up;
    }
    return o->ret;
}
static const char *str_arg(u32 p) { return p ? (const char *)(uintptr_t)p : (const char *)1; }

// The made-up world: game objects of each class, soundx mocks, operator new's arena, find_file's path.
enum { N_OBJ = 8, OBJ_SIZE = 0x80, N_MOCK = 40, MOCK_SIZE = 0x100, ARENA = 0x1800 };
enum { O_WAVE, O_STRM, O_AMB, O_VSTRM, O_VRX, O_VTX };
static const uint8_t obj_class[N_OBJ] = {O_WAVE, O_WAVE, O_STRM, O_AMB, O_VSTRM, O_VRX, O_VTX, O_WAVE};
static const u32 class_vt[] = {VT_WAVE, VT_STREAM, VT_AMB, VT_VSTREAM, VT_VRX, VT_VTX};
static const uint8_t class_sx[] = {CLS_W, CLS_S, CLS_S, CLS_K4, CLS_K6, CLS_K7};
static const uint8_t class_kind[] = {1, 2, 5, 4, 6, 7};
static struct {
    uint8_t obj[N_OBJ][OBJ_SIZE];
    uint8_t mock[N_MOCK][MOCK_SIZE];
    u32 mocks_used, arena_used;
    uint8_t arena[ARENA];
    char path[0x120];
    char names[4][40];
    uint8_t buf[0x40];
} sw __attribute__((aligned(16)));

static void *mock_new(int cls) {
    int i = sw.mocks_used < N_MOCK ? (int)sw.mocks_used++ : N_MOCK - 1;
    uint8_t *m = sw.mock[i];
    memset(m, 0, MOCK_SIZE);
    *(void ***)m = mock_vt[cls];
    return m;
}
static void *arena_alloc(u32 n) {
    n = (n + 7) & ~7u;
    if (n > ARENA || sw.arena_used > ARENA - n) sw.arena_used = 0;  // wraps (both runs alike)
    void *p = sw.arena + sw.arena_used;
    sw.arena_used += n;
    return p;
}
static int open_class(u32 kind) {
    switch (kind) {
    case 2: case 5: return CLS_S;
    case 4: return CLS_K4;
    case 6: return CLS_K6;
    case 7: return CLS_K7;
    default: return CLS_W;
    }
}

int se_sx_enter(int id, u32 ecx, const u32 *a, u32 *answer) __attribute__((used));
int se_sx_enter(int id, u32 ecx, const u32 *a, u32 *answer) {
    int n = sx_nargs[id / N_SLOTS][id % N_SLOTS];
    *answer = 0;
    if (!se_on()) return n * 4;
    // The mock's address is kept as its place in the pool, so a pointer the original's run stored is compared as
    // the same mock.
    *answer = se_call(E_SX, id, ecx, n, a, NULL, NULL, SE_PICK(0, 0, 0, 1, 0x13, 0x14, 0xc, se_rand() & 0xff, se_rand()));
    return n * 4;
}

// soundx.dll's entry points, as the table at 0x90db24 holds them in a check.
static u32 mfn_open(void **out, const char *name, u32 kind) {
    u32 a[3] = {(u32)(uintptr_t)out, 0, kind};
    u32 r = se_call(E_FN, FN_OPEN, 0, 3, a, str_arg((u32)(uintptr_t)name), NULL, SE_PICK(0, 0, 0, 0, 7));
    if (!r) *out = mock_new(open_class(kind));
    return r;
}
static u32 mfn_close(void *o) {
    u32 a[1] = {(u32)(uintptr_t)o};
    return se_call(E_FN, FN_CLOSE, 0, 1, a, NULL, NULL, se_rand());
}
static u32 mfn_start(u32 x, u32 y) {
    u32 a[2] = {x, y};
    return se_call(E_FN, FN_START, 0, 2, a, NULL, NULL, se_rand());
}
static u32 mfn_stop_all(void) { return se_call(E_FN, FN_STOP_ALL, 0, 0, NULL, NULL, NULL, se_rand()); }
static u32 mfn_new(int fn, int cls, void **out, u32 arg) {
    u32 a[2] = {(u32)(uintptr_t)out, arg};
    u32 r = se_call(E_FN, fn, 0, 2, a, NULL, NULL, SE_PICK(0, 0, 0, 5));
    if (!r) *out = mock_new(cls);
    return r;
}
static u32 mfn_mixer_new(void **out, u32 arg) { return mfn_new(FN_MIXER_NEW, CLS_MA, out, arg); }
static u32 mfn_aux_new(void **out, u32 arg) { return mfn_new(FN_AUX_NEW, CLS_MB, out, arg); }
static u32 mfn_vdev_new(void **out, u32 arg) { return mfn_new(FN_VDEV_NEW, CLS_MC, out, arg); }
static u32 mfn_mixer_free(void) { return se_call(E_FN, FN_MIXER_FREE, 0, 0, NULL, NULL, NULL, se_rand()); }
static u32 mfn_aux_free(void) { return se_call(E_FN, FN_AUX_FREE, 0, 0, NULL, NULL, NULL, se_rand()); }
static u32 mfn_vdev_free(void) { return se_call(E_FN, FN_VDEV_FREE, 0, 0, NULL, NULL, NULL, se_rand()); }
static u32 mfn_version(void) {
    return se_call(E_FN, FN_VERSION, 0, 0, NULL, NULL, NULL, SE_PICK(0x100, 0x100, 0x101, 0x1100, 0x200, 0));
}
static void *const mock_fns[N_FNS] = {mfn_open,      mfn_close,    mfn_start,     mfn_stop_all,
                                      mfn_mixer_new, mfn_mixer_free, mfn_aux_new, mfn_aux_free,
                                      mfn_vdev_new,  mfn_vdev_free,  mfn_version};

// operator new and delete, diverted here by sound.c's recorder.
static int se_divert(int is_new, const uint32_t *a, uint32_t *answer) {
    if (!se_on()) return -1;
    if (is_new) {
        void *p = arena_alloc(a[0]);
        *answer = se_call(E_NEW, 0, 0, 1, a, NULL, NULL, (u32)(uintptr_t)p);
        *answer = (u32)(uintptr_t)p;
    } else {
        *answer = se_call(E_DELETE, 0, 0, 1, a, NULL, NULL, 0);
    }
    return 0;
}

// find_file and the version warning (shadow-only hooks), and the imports the engine calls (their slots swapped for
// the sweep).
static char *(*orig_se_find_file)(const char *name);
static struct hook_stats stats_se_find_file = {"(soundeng find_file)"};
static char *shadow_se_find_file(const char *name) {
    if (!se_on()) return orig_se_find_file(name);
    u32 r = se_call(E_FIND, 0, 0, 0, NULL, str_arg((u32)(uintptr_t)name), NULL, se_rand() % 5 ? 1 : 0);
    if (!r) return NULL;
    snprintf(sw.path, sizeof sw.path, "C:\\snd\\%s", name ? name : "");
    return sw.path;
}
static void (*orig_se_warn)(const char *text, const char *caption);
static struct hook_stats stats_se_warn = {"(soundeng warning)"};
static void shadow_se_warn(const char *text, const char *caption) {
    if (!se_on()) {
        orig_se_warn(text, caption);
        return;
    }
    se_call(E_WARN, 0, 0, 0, NULL, str_arg((u32)(uintptr_t)text), str_arg((u32)(uintptr_t)caption), 0);
}
enum { FAKE_DLL = 0x7e0000 };
static void *(STD *real_loadlib)(const char *);
static void *(STD *real_getproc)(void *, u32);
static u32(STD *real_freelib)(void *);
static u32(STD *real_time)(void);
static void *STD se_loadlib(const char *name) {
    if (!se_on()) return real_loadlib(name);
    return (void *)(uintptr_t)se_call(E_LOADLIB, 0, 0, 0, NULL, str_arg((u32)(uintptr_t)name), NULL,
                                      se_rand() % 6 ? FAKE_DLL : 0);
}
static void *STD se_getproc(void *h, u32 ord) {
    if (!se_on()) return real_getproc(h, ord);
    u32 a[2] = {(u32)(uintptr_t)h, ord};
    u32 ok = se_call(E_GETPROC, 0, 0, 2, a, NULL, NULL, se_rand() % 40 ? 1 : 0);
    return ok && ord >= 1 && ord <= N_FNS ? mock_fns[ord - 1] : NULL;
}
static u32 STD se_freelib(void *h) {
    if (!se_on()) return real_freelib(h);
    u32 a[1] = {(u32)(uintptr_t)h};
    return se_call(E_FREELIB, 0, 0, 1, a, NULL, NULL, 1);
}
static u32 STD se_time(void) {
    if (!se_on()) return real_time();
    return se_call(E_TIME, 0, 0, 0, NULL, NULL, NULL, se_rand());
}
static void imports_swap(int on) {
    void **ll = game_at(IAT_LOADLIBRARY), **gp = game_at(IAT_GETPROC), **fl = game_at(IAT_FREELIBRARY),
         **tm = game_at(IAT_TIME);
    if (on) {
        real_loadlib = *ll, real_getproc = *gp, real_freelib = *fl, real_time = *tm;
        *ll = (void *)se_loadlib, *gp = (void *)se_getproc, *fl = (void *)se_freelib, *tm = (void *)se_time;
    } else {
        *ll = (void *)real_loadlib, *gp = (void *)real_getproc, *fl = (void *)real_freelib, *tm = (void *)real_time;
    }
}

static void se_begin(uint32_t seed) {
    se_n = se_cursor = se_overflow = 0;
    *se_diff = 0;
    se_seed = seed;
    se_thread = pthread_self();
    se_mode = SE_RECORD;
}
static void se_middle(uint32_t seed) {
    se_cursor = 0;
    se_seed = seed;
    se_mode = SE_REPLAY;
}
static const char *se_end(void) {
    se_mode = SE_OFF;
    if (se_overflow) return NULL;
    if (*se_diff) return se_diff;
    if (se_cursor != se_n) {
        char o[200];
        se_describe(o, sizeof o, &se_log[se_cursor]);
        snprintf(se_diff, sizeof se_diff, "made %d calls into soundx, original %d (first missing: %s)", se_cursor, se_n, o);
        return se_diff;
    }
    return NULL;
}

// The sweep's own choices.
static uint32_t check_seed;
static uint32_t rnd(void) {
    check_seed = check_seed * 1664525u + 1013904223u;
    return check_seed >> 8;
}
static int pick(const int *v, int n) { return v[rnd() % (unsigned)n]; }
#define PICK(...) pick((const int[]){__VA_ARGS__}, sizeof((const int[]){__VA_ARGS__}) / sizeof(int))

static char *arena_str(const char *s) {
    char *p = arena_alloc((u32)strlen(s) + 1);
    strcpy(p, s);
    return p;
}

static void make_device(u32 addr, u32 vt, int cls) {
    uint8_t *d = game_at(addr);
    memset(d, 0, 0x24);
    set_vtable(d, vt);
    AT(d, 8) = 0x7f;
    AT(d, 0xc) = rnd() & 1;
    PTR(d, DEV_SX) = rnd() % 4 ? mock_new(cls) : NULL;
}

static void make_obj(int i) {
    uint8_t *o = sw.obj[i];
    int c = obj_class[i];
    for (int k = 4; k < OBJ_SIZE; k += 4) AT(o, k) = rnd();
    set_vtable(o, class_vt[c]);
    AT(o, S_VOL) = rnd() & 0x7f;
    SAT(o, S_PRIO) = PICK(-64, 0, 20, 63);
    AT(o, S_LOOP) = rnd() & 1;
    AT(o, S_34) = rnd() & 3;
    AT(o, S_FADE) = (u32)PICK(0, 1000, 250);
    PTR(o, S_SX) = rnd() % 3 ? mock_new(class_sx[c]) : NULL;
    AT(o, S_FLAGS) = (rnd() & 1) | soundeng_kind_bit(class_kind[c]);
    PTR(o, S_PREV) = PTR(o, S_NEXT) = NULL;
    // An ambient set is reloaded by name when the mixer changes format, and its load copies the name.
    PTR(o, S_NAME) = c == O_AMB || rnd() % 4 ? arena_str(PICK(0, 1) ? "amb\\set1.amb" : "fx\\click.wav") : NULL;
    AT(o, S_KIND) = class_kind[c];
    AT(o, S_OWN) = rnd() & 0x3f;
    if (c == O_WAVE) {
        SAT(o, W_PAN) = PICK(-1200, 0, 300, 1200);
        AT(o, W_RATE) = 0x3f800000;
        AT(o, W_LEN) = (u32)PICK(0, 100, 5000);
        AT(o, W_START) = (u32)PICK(0, 1000, 0x7fffffff);
        AT(o, W_CHAN) = (u32)PICK(16, 16, 0, 1, 5, 15);
    }
}

// The whole engine made up anew: the library's words, the devices and their channels, the objects, the list.
static void setup(void) {
    memset(&sw, 0, sizeof sw);
    strcpy(sw.names[0], "fx\\beep.wav");
    strcpy(sw.names[1], "voice\\v1.wav");
    strcpy(sw.names[2], "amb\\set2.amb");
    G(A_READY) = rnd() % 8 ? 1 : 0;
    GP(A_DLL) = rnd() % 4 ? (void *)FAKE_DLL : NULL;
    // The table is whole while the library is loaded (the original calls some entries without a test); now and then
    // one of the devices' entries is missing, which their own code tests.
    for (int i = 0; i < N_FNS; i++) GP(A_FNS + 4 * i) = mock_fns[i];
    if (rnd() % 8 == 0) GP(A_FNS + 4 * PICK(FN_MIXER_NEW, FN_MIXER_FREE, FN_AUX_NEW, FN_AUX_FREE, FN_VDEV_NEW, FN_VDEV_FREE)) = NULL;
    make_device(A_AUX, VT_AUX, CLS_MB);
    make_device(A_VDEV, VT_VDEV, CLS_MC);
    make_device(A_MIXER, VT_MIXER, CLS_MA);
    uint8_t *m = game_at(A_MIXER);
    AT(m, 0x20) = 0;
    for (int ch = 0; ch < N_CHANNELS; ch++) {
        uint8_t *c = channel(m, ch);
        memset(c, 0, CH_SIZE);
        c[CH_ENABLED] = rnd() % 4 ? 1 : 0;
        AT(c, CH_VOL) = (u32)PICK(0, 0x40, 0x7f);
    }
    for (int i = 0; i < N_OBJ; i++) make_obj(i);
    // The loaded list: some of the objects, in a made-up order.
    GP(A_HEAD) = GP(A_TAIL) = NULL;
    int order[N_OBJ];
    for (int i = 0; i < N_OBJ; i++) order[i] = i;
    for (int i = N_OBJ - 1; i > 0; i--) {
        int j = (int)(rnd() % (unsigned)(i + 1)), t = order[i];
        order[i] = order[j], order[j] = t;
    }
    for (int k = 0; k < N_OBJ; k++) {
        if (rnd() % 3 == 0) continue;
        uint8_t *o = sw.obj[order[k]];
        void *tail = GP(A_TAIL);
        PTR(o, S_PREV) = tail;
        if (tail) PTR(tail, S_NEXT) = o;
        else GP(A_HEAD) = o;
        GP(A_TAIL) = o;
        AT(o, S_FLAGS) |= 2;
    }
    // The channels' lists: the Waves that say they are on a channel, most of them in its list.
    for (int i = 0; i < N_OBJ; i++) {
        uint8_t *o = sw.obj[i];
        if (obj_class[i] != O_WAVE || AT(o, W_CHAN) >= 16 || rnd() % 4 == 0) continue;
        uint8_t *l = channel(m, AT(o, W_CHAN)) + CH_LIST;
        void **n = arena_alloc(12);
        n[0] = PTR(l, L_TAIL), n[1] = NULL, n[2] = o;
        if (PTR(l, L_TAIL)) PTR(PTR(l, L_TAIL), N_NEXT) = n;
        else PTR(l, L_HEAD) = n;
        PTR(l, L_TAIL) = n;
        AT(l, L_COUNT)++;
        if (rnd() & 1) PTR(l, L_ITER) = PTR(l, L_HEAD);
    }
}

static void spans(struct hook_writes *w) {
    hooks_writes_add(w, game_at(A_AUX), A_ENGINE_END - A_AUX);
    hooks_writes_add(w, &sw, sizeof sw);
}

// The checked functions: their stats, the original's trampoline, ours, what `this` is, the arguments and the answer.
enum { TH_NONE, TH_MIX, TH_AUX, TH_VDEV, TH_CHAN, TH_LIST, TH_ANY, TH_WAVE, TH_STRM, TH_AMB, TH_VSTRM, TH_VRX, TH_VTX };
enum { AR_INT, AR_CH, AR_WAVE, AR_NAME, AR_NAMEZ, AR_FLAGS, AR_VOL, AR_PAN, AR_PRIO, AR_KIND, AR_DEL, AR_BUF, AR_MS, AR_BOOL };
enum { RET_NONE, RET_U32, RET_U8, RET_SX };
struct se_case {
    struct hook_stats *stats;
    void **orig;
    void *ours;
    uint8_t this_, n, ret, arg[4];
};
#define SE_CASE(name, th, ret, ...)                              \
    {&stats_##name, (void **)&orig_##name, (void *)name, th,     \
     sizeof((const uint8_t[]){0, ##__VA_ARGS__}) - 1, ret, {__VA_ARGS__}}

static u32 call_fn(void *fn, int self, void *th, int n, const u32 *a) {
    if (self) switch (n) {
        case 0: return ((u32(THISCALL *)(void *))fn)(th);
        case 1: return ((u32(THISCALL *)(void *, u32))fn)(th, a[0]);
        case 2: return ((u32(THISCALL *)(void *, u32, u32))fn)(th, a[0], a[1]);
        case 3: return ((u32(THISCALL *)(void *, u32, u32, u32))fn)(th, a[0], a[1], a[2]);
        default: return ((u32(THISCALL *)(void *, u32, u32, u32, u32))fn)(th, a[0], a[1], a[2], a[3]);
        }
    switch (n) {
    case 0: return ((u32(*)(void))fn)();
    default: return ((u32(*)(u32, u32))fn)(a[0], a[1]);
    }
}

static void *pick_this(int th) {
    int want = -1;
    switch (th) {
    case TH_NONE: return NULL;
    case TH_MIX: return game_at(A_MIXER);
    case TH_AUX: return game_at(A_AUX);
    case TH_VDEV: return game_at(A_VDEV);
    case TH_CHAN: return channel(game_at(A_MIXER), rnd() % N_CHANNELS);
    case TH_LIST: return channel(game_at(A_MIXER), rnd() % N_CHANNELS) + CH_LIST;
    case TH_ANY: return sw.obj[rnd() % N_OBJ];
    case TH_WAVE: return sw.obj[PICK(0, 1, 7)];
    case TH_STRM: want = O_STRM; break;
    case TH_AMB: want = O_AMB; break;
    case TH_VSTRM: want = O_VSTRM; break;
    case TH_VRX: want = O_VRX; break;
    case TH_VTX: want = O_VTX; break;
    }
    for (int i = 0; i < N_OBJ; i++)
        if (obj_class[i] == want) return sw.obj[i];
    return NULL;
}

static u32 pick_arg(int kind) {
    switch (kind) {
    case AR_CH: return (u32)PICK(0, 1, 5, 15, 16, 17);
    case AR_WAVE: return PICK(0, 1, 1, 1) ? (u32)(uintptr_t)sw.obj[PICK(0, 1, 7)] : 0;
    case AR_NAME: return (u32)(uintptr_t)sw.names[rnd() % 3];
    case AR_NAMEZ: return rnd() % 4 ? (u32)(uintptr_t)sw.names[rnd() % 3] : 0;
    case AR_FLAGS: return rnd() & 0x1ff;
    case AR_VOL: return (u32)PICK(0, 0x40, 0x7f, 0x80, 0xff);
    case AR_PAN: return (u32)PICK(-2000, -1200, -1, 0, 500, 1200, 1201);
    case AR_PRIO: return (u32)PICK(-100, -64, -1, 0, 63, 64);
    case AR_KIND: return rnd() % 9;
    case AR_DEL: return rnd() & 1;
    case AR_BUF: return (u32)(uintptr_t)sw.buf;
    case AR_MS: return (u32)PICK(0, 1, 500, 1000);
    case AR_BOOL: return rnd() & 1;
    default: return (u32)PICK(0, 1, 2, 3, 0x13, 0x40, 0x7f, -1, 0x1234);
    }
}

static const struct se_case cases[] = {
    SE_CASE(mix_x48, TH_MIX, RET_SX),
    SE_CASE(mix_x4c, TH_MIX, RET_SX),
    SE_CASE(mix_x34, TH_MIX, RET_SX),
    SE_CASE(mix_x14, TH_MIX, RET_U32),
    SE_CASE(mix_x6c, TH_MIX, RET_U32, AR_INT),
    SE_CASE(mix_x58, TH_MIX, RET_U32),
    SE_CASE(mix_x1c, TH_MIX, RET_U32, AR_INT, AR_INT, AR_INT),
    SE_CASE(mix_x38, TH_MIX, RET_SX, AR_INT),
    SE_CASE(mix_x3c, TH_MIX, RET_U32),
    SE_CASE(mix_x20, TH_MIX, RET_SX, AR_INT),
    SE_CASE(mix_x70, TH_MIX, RET_U32),
    SE_CASE(mix_x60, TH_MIX, RET_U32),
    SE_CASE(mix_x64, TH_MIX, RET_U32),
    SE_CASE(mix_x68, TH_MIX, RET_U32),
    SE_CASE(mix_x50, TH_MIX, RET_U32, AR_INT),
    SE_CASE(mix_x54, TH_MIX, RET_U32),
    SE_CASE(mix_x74, TH_MIX, RET_U8),
    SE_CASE(mix_x7c, TH_MIX, RET_U32, AR_INT),
    SE_CASE(mix_x78, TH_MIX, RET_U32, AR_INT),
    SE_CASE(mix_x80, TH_MIX, RET_U32, AR_INT),
    SE_CASE(mix_x84, TH_MIX, RET_U8),
    SE_CASE(mix_x88, TH_MIX, RET_U32, AR_INT, AR_INT, AR_INT),
    SE_CASE(mix_x8c, TH_MIX, RET_U32, AR_INT, AR_INT, AR_INT),
    SE_CASE(mix_x90, TH_MIX, RET_U32, AR_INT),
    SE_CASE(mix_x94, TH_MIX, RET_U32, AR_INT),
    SE_CASE(mix_x98, TH_MIX, RET_U32, AR_INT),
    SE_CASE(mix_x9c, TH_MIX, RET_U32, AR_INT),
    SE_CASE(mix_xa0, TH_MIX, RET_U32, AR_INT),
    SE_CASE(mix_xa4, TH_MIX, RET_U32, AR_INT),
    SE_CASE(aux_x54, TH_AUX, RET_U32),
    SE_CASE(aux_x58, TH_AUX, RET_U32),
    SE_CASE(aux_x5c, TH_AUX, RET_U32),
    SE_CASE(vdev_x60, TH_VDEV, RET_U32, AR_INT),
    SE_CASE(vdev_x64, TH_VDEV, RET_U32, AR_INT),
    SE_CASE(vdev_x58, TH_VDEV, RET_U32),
    SE_CASE(vdev_x5c, TH_VDEV, RET_U32),
    SE_CASE(snd_x1c, TH_ANY, RET_U32),
    SE_CASE(snd_x18, TH_ANY, RET_U32, AR_INT),
    SE_CASE(snd_x5c, TH_ANY, RET_U32),
    SE_CASE(snd_x20, TH_ANY, RET_U32),
    SE_CASE(snd_x38, TH_ANY, RET_U32),
    SE_CASE(snd_x34, TH_ANY, RET_SX, AR_INT, AR_INT, AR_INT),
    SE_CASE(snd_x58, TH_ANY, RET_U32),
    SE_CASE(snd_x74, TH_ANY, RET_U32),
    SE_CASE(wave_x94, TH_WAVE, RET_U32, AR_INT),
    SE_CASE(wave_xc8, TH_WAVE, RET_U32),
    SE_CASE(wave_xb4, TH_WAVE, RET_U32, AR_INT),
    SE_CASE(wave_xb8, TH_WAVE, RET_U32),
    SE_CASE(wave_x3c, TH_WAVE, RET_U32),
    SE_CASE(wave_xbc, TH_WAVE, RET_U32),
    SE_CASE(wave_xcc, TH_WAVE, RET_U32, AR_INT, AR_INT, AR_INT),
    SE_CASE(wave_xd0, TH_WAVE, RET_U32, AR_INT),
    SE_CASE(wave_xd4, TH_WAVE, RET_U32, AR_INT),
    SE_CASE(wave_xd8, TH_WAVE, RET_U32, AR_INT),
    SE_CASE(wave_xdc, TH_WAVE, RET_U8),
    SE_CASE(strm_x1c, TH_STRM, RET_U32),
    SE_CASE(strm_xfc, TH_STRM, RET_SX, AR_INT),
    SE_CASE(strm_x100, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_x108, TH_STRM, RET_U32, AR_INT, AR_INT),
    SE_CASE(strm_x104, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_xdc, TH_STRM, RET_U32, AR_INT, AR_INT, AR_INT),
    SE_CASE(strm_xd8, TH_STRM, RET_U32, AR_INT, AR_INT),
    SE_CASE(strm_xec, TH_STRM, RET_SX, AR_INT),
    SE_CASE(strm_xe0, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_xc8, TH_STRM, RET_U32),
    SE_CASE(strm_x84, TH_STRM, RET_U32, AR_INT, AR_INT),
    SE_CASE(strm_x8c, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_xac, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_x94, TH_STRM, RET_U32, AR_INT, AR_INT),
    SE_CASE(strm_x90, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_x10c, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_x114, TH_STRM, RET_U32, AR_INT, AR_INT),
    SE_CASE(strm_x110, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_x118, TH_STRM, RET_U8, AR_INT),
    SE_CASE(strm_x98, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_xa0, TH_STRM, RET_U32, AR_INT, AR_INT),
    SE_CASE(strm_xa4, TH_STRM, RET_U32, AR_INT, AR_INT),
    SE_CASE(strm_xa8, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_x9c, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_xc4, TH_STRM, RET_U32),
    SE_CASE(strm_x120, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_x124, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_x128, TH_STRM, RET_U32, AR_INT, AR_INT),
    SE_CASE(strm_x88, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_xd4, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_xf4, TH_STRM, RET_U32),
    SE_CASE(strm_xf8, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_xe4, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_xe8, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_xc0, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_xb0, TH_STRM, RET_U32, AR_INT, AR_INT),
    SE_CASE(strm_xb4, TH_STRM, RET_U8, AR_INT),
    SE_CASE(strm_xbc, TH_STRM, RET_U32, AR_INT, AR_INT),
    SE_CASE(strm_xb8, TH_STRM, RET_U32, AR_INT, AR_INT),
    SE_CASE(strm_xf0, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_x11c, TH_STRM, RET_SX, AR_INT),
    SE_CASE(vstrm_x88, TH_VSTRM, RET_U32, AR_INT),
    SE_CASE(vstrm_x20, TH_VSTRM, RET_U32),
    SE_CASE(vstrm_x8c, TH_VSTRM, RET_U32, AR_INT),
    SE_CASE(vstrm_x90, TH_VSTRM, RET_U32, AR_INT),
    SE_CASE(vstrm_x94, TH_VSTRM, RET_U32),
    SE_CASE(vstrm_x98, TH_VSTRM, RET_U32),
    SE_CASE(vrx_x88, TH_VRX, RET_U32),
    SE_CASE(vrx_x20, TH_VRX, RET_U32),
    SE_CASE(vrx_x14, TH_VRX, RET_U32),
    SE_CASE(vrx_x8c, TH_VRX, RET_U32, AR_INT),
    SE_CASE(vrx_x90, TH_VRX, RET_U32),
    SE_CASE(vtx_x38, TH_VTX, RET_U32),
    SE_CASE(vtx_x94, TH_VTX, RET_U32),
    SE_CASE(vtx_x88, TH_VTX, RET_U32),
    SE_CASE(vtx_x8c, TH_VTX, RET_U32, AR_INT),
    SE_CASE(vrx_x94, TH_VRX, RET_U32),
    SE_CASE(mix_ctor, TH_MIX, RET_U32),
    SE_CASE(mix_dtor, TH_MIX, RET_NONE),
    SE_CASE(mix_create, TH_MIX, RET_U32, AR_INT),
    SE_CASE(mix_destroy, TH_MIX, RET_U32),
    SE_CASE(mix_open, TH_MIX, RET_U32, AR_INT, AR_FLAGS),
    SE_CASE(mix_close, TH_MIX, RET_U32),
    SE_CASE(mix_stop_all, TH_MIX, RET_U32, AR_INT),
    SE_CASE(chan_add, TH_MIX, RET_U32, AR_CH, AR_WAVE),
    SE_CASE(chan_remove, TH_MIX, RET_U32, AR_WAVE),
    SE_CASE(chan_volume, TH_MIX, RET_U32, AR_CH, AR_VOL),
    SE_CASE(chan_get_volume, TH_MIX, RET_U32, AR_CH),
    SE_CASE(chan_enable, TH_MIX, RET_U32, AR_CH),
    SE_CASE(chan_disable, TH_MIX, RET_U32, AR_CH),
    SE_CASE(chan_disabled, TH_MIX, RET_U8, AR_CH),
    SE_CASE(chan_ctor, TH_CHAN, RET_U32),
    SE_CASE(list_dtor, TH_CHAN, RET_NONE),
    SE_CASE(list_append, TH_LIST, RET_U32, AR_WAVE),
    SE_CASE(aux_create, TH_AUX, RET_U32, AR_INT),
    SE_CASE(aux_destroy, TH_AUX, RET_U32),
    SE_CASE(aux_ctor, TH_AUX, RET_U32),
    SE_CASE(aux_dtor, TH_AUX, RET_SX),
    SE_CASE(aux_open, TH_AUX, RET_U32, AR_INT, AR_FLAGS),
    SE_CASE(aux_close, TH_AUX, RET_U32),
    SE_CASE(vdev_ctor, TH_VDEV, RET_U32),
    SE_CASE(vdev_dtor, TH_VDEV, RET_SX),
    SE_CASE(vdev_create, TH_VDEV, RET_U32, AR_INT),
    SE_CASE(vdev_destroy, TH_VDEV, RET_U32),
    SE_CASE(vdev_open, TH_VDEV, RET_U32, AR_INT, AR_FLAGS),
    SE_CASE(vdev_close, TH_VDEV, RET_U32),
    SE_CASE(sound_init, TH_NONE, RET_U32, AR_INT, AR_FLAGS),
    SE_CASE(sound_shutdown, TH_NONE, RET_U32),
    SE_CASE(load_sound_dll, TH_NONE, RET_U32),
    SE_CASE(sound_version, TH_NONE, RET_U32),
    SE_CASE(snd_dtor, TH_ANY, RET_U32),
    SE_CASE(snd_set_kind, TH_ANY, RET_U32, AR_KIND),
    SE_CASE(snd_load, TH_ANY, RET_U32, AR_NAME),
    SE_CASE(snd_list_add, TH_ANY, RET_U32),
    SE_CASE(snd_unload, TH_ANY, RET_U32),
    SE_CASE(snd_set_volume, TH_ANY, RET_U32, AR_VOL),
    SE_CASE(snd_set_loop, TH_ANY, RET_U32, AR_BOOL),
    SE_CASE(snd_set_34, TH_ANY, RET_U32, AR_INT),
    SE_CASE(snd_set_fade, TH_ANY, RET_U32, AR_MS),
    SE_CASE(snd_set_fade2, TH_ANY, RET_U32, AR_MS),
    SE_CASE(snd_fade, TH_ANY, RET_U32),
    SE_CASE(snd_fade_ms, TH_ANY, RET_U32, AR_MS),
    SE_CASE(snd_fade_in, TH_ANY, RET_U32),
    SE_CASE(snd_fade_ms2, TH_ANY, RET_U32, AR_MS),
    SE_CASE(snd_set_priority, TH_ANY, RET_U32, AR_PRIO),
    SE_CASE(snd_delete, TH_ANY, RET_U32, AR_DEL),
    SE_CASE(wave_ctor, TH_WAVE, RET_U32),
    SE_CASE(wave_dtor, TH_WAVE, RET_U32),
    SE_CASE(wave_play, TH_WAVE, RET_U32),
    SE_CASE(wave_init, TH_WAVE, RET_U32, AR_NAME, AR_FLAGS),
    SE_CASE(wave_playing, TH_WAVE, RET_U32),
    SE_CASE(wave_load, TH_WAVE, RET_U32, AR_NAME),
    SE_CASE(wave_cue, TH_WAVE, RET_U32),
    SE_CASE(wave_load2, TH_WAVE, RET_U32, AR_NAME, AR_FLAGS),
    SE_CASE(wave_start, TH_WAVE, RET_U32),
    SE_CASE(wave_unload, TH_WAVE, RET_U32),
    SE_CASE(wave_pan, TH_WAVE, RET_U32, AR_PAN),
    SE_CASE(wave_set_flags, TH_WAVE, RET_U32, AR_FLAGS),
    SE_CASE(wave_get_flags, TH_WAVE, RET_U32),
    SE_CASE(wave_xc0, TH_WAVE, RET_U32, AR_BUF, AR_INT, AR_BOOL),
    SE_CASE(wave_set_rate, TH_WAVE, RET_U32, AR_INT),
    SE_CASE(wave_volume, TH_WAVE, RET_U32, AR_VOL),
    SE_CASE(wave_delete, TH_WAVE, RET_U32, AR_DEL),
    SE_CASE(strm_dtor, TH_STRM, RET_U32),
    SE_CASE(strm_set_volume, TH_STRM, RET_SX, AR_VOL),
    SE_CASE(strm_set_name, TH_STRM, RET_U32, AR_NAMEZ, AR_INT),
    SE_CASE(strm_set_looping, TH_STRM, RET_U32, AR_INT),
    SE_CASE(strm_load, TH_STRM, RET_U32, AR_NAME),
    SE_CASE(strm_reload, TH_STRM, RET_U32),
    SE_CASE(strm_unload, TH_STRM, RET_U32),
    SE_CASE(strm_delete, TH_STRM, RET_U32, AR_DEL),
    SE_CASE(amb_ctor, TH_AMB, RET_U32),
    SE_CASE(amb_load, TH_AMB, RET_U32, AR_NAME),
    SE_CASE(amb_unload, TH_AMB, RET_U32),
    SE_CASE(vstrm_ctor, TH_VSTRM, RET_U32),
    SE_CASE(vstrm_dtor, TH_VSTRM, RET_U32),
    SE_CASE(vstrm_start, TH_VSTRM, RET_U32, AR_INT, AR_INT, AR_INT, AR_INT),
    SE_CASE(vstrm_unload, TH_VSTRM, RET_U32),
    SE_CASE(vstrm_delete, TH_VSTRM, RET_U32, AR_DEL),
    SE_CASE(vrx_ctor, TH_VRX, RET_U32),
    SE_CASE(vrx_dtor, TH_VRX, RET_U32),
    SE_CASE(vrx_start, TH_VRX, RET_U32, AR_INT, AR_INT, AR_INT),
    SE_CASE(vrx_unload, TH_VRX, RET_U32),
    SE_CASE(vrx_delete, TH_VRX, RET_U32, AR_DEL),
    SE_CASE(vtx_ctor, TH_VTX, RET_U32),
    SE_CASE(vtx_dtor, TH_VTX, RET_U32),
    SE_CASE(vtx_talk, TH_VTX, RET_U32),
    SE_CASE(vtx_stop, TH_VTX, RET_U32),
    SE_CASE(vtx_unload, TH_VTX, RET_U32),
    SE_CASE(vtx_start, TH_VTX, RET_U32, AR_INT, AR_INT, AR_INT),
    SE_CASE(vtx_delete, TH_VTX, RET_U32, AR_DEL),
};

static void check_case(const struct se_case *c) {
    setup();
    void *th = pick_this(c->this_);
    u32 a[4] = {0};
    for (int i = 0; i < c->n; i++) a[i] = pick_arg(c->arg[i]);
    int sx_before = 0;
    if (th && c->ret == RET_SX)
        sx_before = PTR(th, c->this_ == TH_MIX || c->this_ == TH_AUX || c->this_ == TH_VDEV ? DEV_SX : S_SX) != NULL;
    uint32_t seed = check_seed;
    struct hook_writes w = {0};
    spans(&w);
    hooks_writes_begin(&w);
    se_begin(seed);
    hooks_nested++;
    u32 want = call_fn(*c->orig, c->this_ != TH_NONE, th, c->n, a);
    hooks_nested--;
    hooks_writes_middle(&w);
    se_middle(seed);
    u32 got = call_fn(c->ours, c->this_ != TH_NONE, th, c->n, a);
    int cmp = c->ret == RET_U32 || c->ret == RET_U8 || (c->ret == RET_SX && sx_before);
    if (c->ret == RET_U8) want &= 0xff, got &= 0xff;
    const char *d = hooks_writes_end(&w, cmp ? (int)got : 0, cmp ? (int)want : 0);
    const char *r = se_end();
    if (d || r) {
        int obj = -1;
        for (int i = 0; i < N_OBJ; i++)
            if (th == sw.obj[i]) obj = i;
        hooks_mismatch(c->stats, "(object %d, %#x, %#x, %#x, %#x) %s", obj, a[0], a[1], a[2], a[3], d ? d : r);
    }
    check_seed = check_seed * 69069u + 1;
}

static void soundeng_sweep(void) {
    if (!*game_map) return;
    slots_init();
    for (int c = 0; c < N_CLS; c++)
        for (int s = 0; s < N_SLOTS; s++) mock_vt[c][s] = se_sx_stubs + (c * N_SLOTS + s) * 10;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    check_seed = (uint32_t)*game_turn * 2654435761u + 0x5e9;
    struct hook_writes outer = {.protect_only = 1};
    hooks_writes_game(&outer);
    hooks_writes_begin(&outer);
    imports_swap(1);
    sound_rec_divert = se_divert;
    for (int k = 0; k < 6; k++)
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) check_case(&cases[i]);
    sound_rec_divert = NULL;
    imports_swap(0);
    hooks_writes_abandon(&outer);
    hooks_sweeping = sweeping;
}

static struct hook soundeng_hooks[] = {
    HOOK(0x4c4dd0, mix_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    HOOK(0x4c4e60, mix_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    HOOK(0x4c4ed0, mix_create, 0x55, 0x8b, 0xec, 0x8d, 0x41, 0x14),
    HOOK(0x4c4f10, mix_destroy, 0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x14),
    HOOK(0x4c4f40, mix_open, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x4c4f80, mix_close, 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x14),
    HOOK(0x4c4fc0, mix_x48, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c4fd0, mix_x4c, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c4fe0, mix_x34, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c4ff0, mix_x14, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c5000, mix_x6c, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c5020, mix_x58, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c5030, mix_stop_all, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x41, 0x14),
    HOOK(0x4c50f0, mix_x1c, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c5120, mix_x38, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c5140, mix_x3c, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c5150, mix_x20, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c5190, mix_x70, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c51c0, mix_x60, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c51d0, mix_x64, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c51e0, mix_x68, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c5200, mix_x50, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c5220, mix_x54, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c5240, chan_add, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x08),
    HOOK(0x4c5280, chan_remove, 0x55, 0x8b, 0xec, 0x57, 0x8b, 0x7d, 0x08),
    HOOK(0x4c5320, chan_volume, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c5380, chan_get_volume, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c53a0, chan_enable, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c5400, chan_disable, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c5460, chan_disabled, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c5490, chan_ctor, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x48, 0x08),
    HOOK(0x4c54b0, mix_x74, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c54c0, mix_x7c, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c54e0, mix_x78, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c5500, mix_x80, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c5530, mix_x84, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c5550, mix_x88, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c5580, mix_x8c, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c55b0, mix_x90, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c55e0, mix_x94, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c5610, mix_x98, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c5640, mix_x9c, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c5670, mix_xa0, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c56a0, mix_xa4, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c56d0, aux_create, 0x55, 0x8b, 0xec, 0x8d, 0x41, 0x14),
    HOOK(0x4c5710, aux_destroy, 0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x14),
    HOOK(0x4c5740, aux_ctor, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    HOOK(0x4c5780, aux_dtor, 0xc7, 0x01, 0x98, 0xe0, 0x66, 0x00),
    HOOK(0x4c57a0, aux_open, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x4c57f0, aux_close, 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x14),
    HOOK(0x4c5900, aux_x54, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c5910, aux_x58, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c5920, aux_x5c, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c5940, vdev_ctor, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    HOOK(0x4c5980, vdev_dtor, 0xc7, 0x01, 0x98, 0xe0, 0x66, 0x00),
    HOOK(0x4c59a0, vdev_create, 0x55, 0x8b, 0xec, 0x8d, 0x41, 0x14),
    HOOK(0x4c59e0, vdev_destroy, 0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x14),
    HOOK(0x4c5a10, vdev_open, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x4c5a50, vdev_close, 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x14),
    HOOK(0x4c5a80, vdev_x60, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c5aa0, vdev_x64, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x14),
    HOOK(0x4c5b60, vdev_x58, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c5b70, vdev_x5c, 0x8b, 0x49, 0x14, 0x85, 0xc9),
    HOOK(0x4c5b80, list_dtor, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),
    HOOK(0x4c5bf0, list_append, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x4c5ce0, sound_init, 0x55, 0x8b, 0xec, 0x53, 0x56),
    HOOK(0x4c5d90, sound_shutdown, 0xa1, 0x7c, 0xdb, 0x90, 0x00),
    HOOK(0x4c5e50, load_sound_dll, 0xa1, 0x78, 0xdb, 0x90, 0x00),
    HOOK(0x4c5fe0, sound_version, 0xa1, 0x78, 0xdb, 0x90, 0x00),
    HOOK(0x4c6120, snd_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    HOOK(0x4c61e0, snd_set_kind, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c6280, snd_load, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c6370, snd_list_add, 0x8b, 0x41, 0x48, 0x33, 0xd2),
    HOOK(0x4c6440, snd_unload, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    HOOK(0x4c6480, snd_x1c, 0x8b, 0x49, 0x3c, 0xb8, 0x14, 0x00, 0x00, 0x00),
    HOOK(0x4c64a0, snd_x18, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c64c0, snd_x5c, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c64d0, snd_x20, 0x8b, 0x49, 0x3c, 0xb8, 0x14, 0x00, 0x00, 0x00),
    HOOK(0x4c64f0, snd_x38, 0x8b, 0x49, 0x3c, 0xb8, 0x14, 0x00, 0x00, 0x00),
    HOOK(0x4c6510, snd_set_volume, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c6540, snd_set_loop, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c6560, snd_set_34, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c6580, snd_set_fade, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c65b0, snd_set_fade2, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c65e0, snd_fade, 0x8b, 0x41, 0x38, 0x85, 0xc0),
    HOOK(0x4c6600, snd_fade_ms, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x4c6620, snd_fade_in, 0x8b, 0x41, 0x38, 0x85, 0xc0),
    HOOK(0x4c6640, snd_x34, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c6660, snd_fade_ms2, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x4c6690, snd_x58, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c66a0, snd_x74, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c66b0, snd_set_priority, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c66e0, wave_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    HOOK(0x4c67c0, wave_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    HOOK(0x4c68f0, wave_x94, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c6920, wave_play, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    HOOK(0x4c69b0, wave_init, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x0c),
    HOOK(0x4c6ae0, wave_xc8, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c6b10, wave_playing, 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x3c),
    HOOK(0x4c6c20, wave_load, 0x55, 0x8b, 0xec, 0x53, 0x56),
    HOOK(0x4c6ce0, wave_cue, 0x55, 0x8b, 0xec, 0x51, 0x53),
    HOOK(0x4c6db0, wave_load2, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x0c),
    HOOK(0x4c6df0, wave_start, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),
    HOOK(0x4c6ea0, wave_unload, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    HOOK(0x4c6ee0, wave_pan, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c6f20, wave_set_flags, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c6f80, wave_get_flags, 0x56, 0x8b, 0xf1, 0x33, 0xc0),
    HOOK(0x4c6fd0, wave_xb4, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c6ff0, wave_xb8, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c7010, wave_x3c, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c7020, wave_xbc, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c7040, wave_xc0, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c70a0, wave_set_rate, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c7130, wave_volume, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),
    HOOK(0x4c7190, wave_xcc, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c71c0, wave_xd0, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c71f0, wave_xd4, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7220, wave_xd8, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7250, wave_xdc, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c7670, strm_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    HOOK(0x4c7760, strm_x1c, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c7780, strm_set_volume, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x08),
    HOOK(0x4c77b0, strm_xfc, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c77d0, strm_x100, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7800, strm_x108, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7830, strm_x104, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7860, strm_xdc, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7890, strm_xd8, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c78c0, strm_xec, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c78e0, strm_xe0, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7910, strm_xc8, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c7930, strm_x84, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7960, strm_x8c, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7990, strm_xac, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c79c0, strm_x94, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c79f0, strm_x90, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7a20, strm_x10c, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7a50, strm_x114, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7a80, strm_x110, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7ab0, strm_x118, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7ad0, strm_x98, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7b00, strm_xa0, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7b30, strm_xa4, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7b60, strm_xa8, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7b90, strm_x9c, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7bb0, strm_xc4, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c7bd0, strm_x120, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7c00, strm_x124, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7c30, strm_x128, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7c60, strm_set_name, 0x55, 0x8b, 0xec, 0x56, 0x57),
    HOOK(0x4c7cc0, strm_set_looping, 0x55, 0x8b, 0xec, 0x8a, 0x41, 0x54),
    HOOK(0x4c7d50, strm_x88, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7d80, strm_load, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x4c7dd0, strm_reload, 0x56, 0x57, 0x8b, 0xf9, 0x8b, 0x77, 0x4c),
    HOOK(0x4c7e20, strm_unload, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    HOOK(0x4c7e80, strm_xd4, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7ea0, strm_xf4, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c7ec0, strm_xf8, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7ee0, strm_xe4, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7f10, strm_xe8, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7f40, strm_xc0, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7f70, strm_xb0, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7fa0, strm_xb4, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7fc0, strm_xbc, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c7ff0, strm_xb8, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c8020, strm_xf0, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c8050, strm_x11c, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c8460, amb_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    HOOK(0x4c8530, amb_load, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x04, 0x01, 0x00, 0x00),
    HOOK(0x4c85f0, amb_unload, 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x3c),
    HOOK(0x4c8620, vstrm_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    HOOK(0x4c86d0, vstrm_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    HOOK(0x4c87b0, vstrm_start, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0xd9),
    HOOK(0x4c8840, vstrm_unload, 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x3c),
    HOOK(0x4c8890, vstrm_x88, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c88b0, vstrm_x20, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c88c0, vstrm_x8c, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c88e0, vstrm_x90, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c8910, vstrm_x94, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c8930, vstrm_x98, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c8960, vrx_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    HOOK(0x4c8a50, vrx_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    HOOK(0x4c8b40, vrx_start, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0xd9),
    HOOK(0x4c8bd0, vrx_unload, 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x3c),
    HOOK(0x4c8c20, vrx_x88, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c8c40, vrx_x20, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c8c50, vrx_x14, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c8c70, vrx_x8c, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c8ca0, vrx_x90, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c8cc0, vtx_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    HOOK(0x4c8db0, vtx_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    HOOK(0x4c8ea0, vtx_x38, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c8eb0, vtx_talk, 0x56, 0x8b, 0xf1, 0xf6, 0x46, 0x54, 0x01),
    HOOK(0x4c8f00, vtx_stop, 0x56, 0x8b, 0xf1, 0xf6, 0x46, 0x54, 0x01),
    HOOK(0x4c8f40, vtx_unload, 0x56, 0x8b, 0xf1, 0x8b, 0x06),
    HOOK(0x4c8f70, vtx_start, 0x55, 0x8b, 0xec, 0x53, 0x56),
    HOOK(0x4c9010, vtx_x94, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c9030, vtx_x88, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c9050, vtx_x8c, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),
    HOOK(0x4c92d0, snd_delete, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x4c9300, wave_delete, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x4c9330, strm_delete, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x4c9360, vstrm_delete, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x4c9390, vrx_x94, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
    HOOK(0x4c93b0, vrx_delete, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x4c93f0, vtx_delete, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    // find_file and the version warning, answered by the sweep's recorder (shadow mode only).
    {F_FIND_FILE, (const uint8_t[]){0x81, 0xec, 0x40, 0x01, 0x00, 0x00}, 6, NULL, (void *)shadow_se_find_file,
     (void **)&orig_se_find_file, &stats_se_find_file, 1},
    {F_WARN, (const uint8_t[]){0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00}, 9, NULL, (void *)shadow_se_warn,
     (void **)&orig_se_warn, &stats_se_warn, 1},
};

struct hook_module soundeng_module = {"soundeng", soundeng_hooks, HOOK_COUNT(soundeng_hooks), soundeng_sweep};
