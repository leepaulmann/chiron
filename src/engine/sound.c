// The game's sound front end (0x4455f0-0x4483b0): the effects bank, the voice lines, the per-faction ambient set
// and its moods, and the small wrappers the game calls to play, stop and fade sounds. Everything here sits above the
// sound engine (the Wave and source classes at 0x4c5000-0x4c9420 and soundx.dll), which stays with the original.
//
// Objects (all the game's own):
//   0x749cf8  the effects bank (game_fx): 97 Waves of 0x6c bytes, addressed by id; its +0x28ec word is the id whose
//             volume the unit-movement pitch sets (-1 for none)
//   0x74c5f0  the voice lines: 45 Waves; 0x74daa4 is the line playing, 0x945ed0 the voice-over a line never interrupts
//   0x74d8f0  "ok", 0x74d9d0 "passover", 0x749c18 "scoot", 0x749c88 and 0x74d960 the menu sounds, 0x6a7090 "amenu2"
//   0x74daa0  the faction's ambient set (a heap object voice_start makes, one of seven classes derived from the
//             engine's source class 0x66e664), or NULL
//   0x683bf0  the ambience playing (a bank id, -1 for none); 0x683bf4 the unit ambience_veh last played for
//   0x9a6490  the preferences: 0x400 effects on, 0x800 ambience on
//   0x9b7a88, 0x9b7a98, 0x9b7aa0  the toolkit's sound callbacks (fx_play_name sets them each time)
//   0x9b8cf8  the base buttons' sound callback (snd_veh_wave); 0x9b8ab8 the buttons' sound table (fx_init copies it)
//
// The ambient sets' moods are vtable slots of the engine's source class: 0x10c starts a mood, 0x110 stops one, 0x114
// fades one (mood, volume), 0x118 answers (in al) whether one is still sounding at a volume; 0x10 loads the .amb file,
// 0x1c stops the set, 0xb0 is a two-argument engine call; 0x12c..0x164 are the front end's own (start, the timer
// tick at 0x13c, and the fourteen moods ambience(0xc8..0xd5) picks).
//
// Shadow mode: the game's calls run the original, since what they do lies in the sound engine and soundx.dll, outside
// what a check can put back. Once a turn the sweep checks Chiron's code on a protected copy of the game with the
// sound engine mocked: every call into the engine's entry points the front end uses (and the C runtime's fopen,
// fclose, operator new and delete, and timeGetTime) is answered by the recorder without running, the original's run
// records each call and Chiron's must make the same calls with the same arguments (strings by content), and the
// memory both write is compared as in any check. The answers are made up from a seed, so both sides of every branch
// on "is it playing", "is the mood still sounding", the clock, a failed allocation or a missing file are taken.
// Internal calls the original makes to fx_play go through its game address, as quiet.c holds that one in a check.
// The sweep's plants (a wrong value and a store left out in every function) were all caught.
//
// Scenes: the same recorder, in a passing mode (sound_log_install patches the engine's entry points itself, outside
// shadow mode), hashes the calls a scene's `snd` host step makes into the sound engine (tests/scenes/sound.scene), so
// snapcheck compares the original's calls with Chiron's call by call. The engine's "is it playing" questions are
// answered no and the clock is held there, so the choices that hang on them are the same in both runs.
//
// Left with the original: the trivial slot methods (the `ret` stubs, the byte setters 0x447270-0x4472a0,
// 0x447ab0, 0x447be0, 0x447bf0, the counters 0x4476e0 and 0x448280, the getters 0x448310-0x448380), the
// static initializers and atexit stubs of the banks (0x445450-0x4455e0), the jump thunks (0x4482c0, 0x4483c0,
// 0x447d10), the FxWave constructor 0x4482d0, the bank's destructor 0x448290 and the unreferenced square test 0x4468f0;
// those not hooked elsewhere are hooked in uirec.c and checked by its sweep.
#include "sound.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "code.h"
#include "game.h"
#include "shadow.h"

#define STD __attribute__((stdcall))

enum {
    PREFS_FX = 0x400,
    PREFS_AMBIENCE = 0x800,
    WAVE_SIZE = 0x6c,
    FX_COUNT = 0x61,
    FX_ENGINE_ID = 0x28ec,  // the bank's word: the id fx_engine_pitch sets the volume of
    // Game addresses.
    A_FX = 0x749cf8,
    A_LINES = 0x74c5f0,
    A_LINES_END = 0x74d8ec,
    A_LINE_ID = 0x74daa4,
    A_VOICE = 0x945ed0,
    A_OK = 0x74d8f0,
    A_RAMP = 0x74daa8,
    A_PASSOVER = 0x74d9d0,
    A_AMBSET = 0x74daa0,
    A_AMB_ID = 0x683bf0,
    A_AMB_VEH = 0x683bf4,
    A_FX_ENGINE = 0x74c5e4,  // A_FX + FX_ENGINE_ID, as ambience writes it
    A_MIXER = 0x90d978,
    A_PATH = 0x9b86a0,
    A_TOOLKIT_AMB = 0x9b7a88,
    A_TOOLKIT_TICK = 0x9b7a98,
    A_TOOLKIT_PASS = 0x9b7aa0,
    A_BUTTON_SOUNDS = 0x9b8ab8,
    A_BUTTON_SOUNDS_SRC = 0x683ad8,
    BUTTON_SOUNDS = 0x46,  // dwords
    A_VEH_CALLBACK = 0x9b8cf8,
    A_TIME_IAT = 0x669368,
    // The front end's functions, by game address (stored as callbacks, or called through so quiet.c sees them).
    F_SND_AMB = 0x4457c0,
    F_SND_TICK = 0x445650,
    F_SND_PASS = 0x4456a0,
    F_SND_VEH = 0x4456b0,
    F_FX_PLAY = 0x446a00,
    F_AMBSRC_CTOR = 0x4471f0,
    F_FXWAVE_CTOR = 0x4482d0,
    F_FXWAVE_DTOR = 0x4482c0,
    // Vtables.
    VT_AMBSRC = 0x66c0f8,
    VT_GAIA = 0x66bf90,
    VT_MORGAN = 0x66be28,
    VT_UNIV = 0x66bcc0,
    VT_SPARTAN = 0x66bb58,
    VT_BELIEVER = 0x66b9f0,
    VT_DEFAULT = 0x66b888,
    // Wave and source slots.
    W_PLAY = 0x1c, W_STOP = 0x20, W_FADE = 0x28, W_STOP2 = 0x38, W_VOLUME = 0x40, W_PLAYING = 0x5c, W_CUE = 0x8c,
    W_PAN = 0x98,
    S_DELETE = 0x8, S_LOAD = 0x10, S_STOP = 0x1c, S_B0 = 0xb0, S_MOOD = 0x10c, S_MOOD_STOP = 0x110, S_MOOD_FADE = 0x114,
    S_MOOD_READY = 0x118, S_START = 0x12c, S_TICK = 0x13c, S_EFFECT = 0x148,
};

static inline int32_t *g32(uint32_t addr) { return (int32_t *)game_at(addr); }
static inline uint8_t *g8(uint32_t addr) { return (uint8_t *)game_at(addr); }
#define G(addr) (*g32(addr))
#define B(addr) (*g8(addr))
#define F32(obj, off) (*(int32_t *)((uint8_t *)(obj) + (off)))
#define F8(obj, off) (*(uint8_t *)((uint8_t *)(obj) + (off)))

typedef int(THISCALL *m0_fn)(void *);
typedef int(THISCALL *m1_fn)(void *, int);
typedef int(THISCALL *m2_fn)(void *, int, int);
#define SLOT(obj, slot) ((*(void ***)(obj))[(slot) / 4])
static int vc0(void *obj, int slot) { return ((m0_fn)SLOT(obj, slot))(obj); }
static int vc1(void *obj, int slot, int a) { return ((m1_fn)SLOT(obj, slot))(obj, a); }
static int vc2(void *obj, int slot, int a, int b) { return ((m2_fn)SLOT(obj, slot))(obj, a, b); }
// A mood still sounding: the engine answers in al.
static int ready(void *set, int volume) { return (uint8_t)vc1(set, S_MOOD_READY, volume); }

static uint8_t *wave_at(uint32_t base, int id) { return (uint8_t *)game_at(base) + id * WAVE_SIZE; }
static uint8_t *fx_wave(void *fx, int id) { return (uint8_t *)fx + id * WAVE_SIZE; }
static void *ambset(void) { return *(void **)game_at(A_AMBSET); }
// timeGetTime, through the import table as the original reads it (so a check's clock reaches both).
static uint32_t now(void) { return (*(uint32_t(STD **)(void))game_at(A_TIME_IAT))(); }
// fx_play by its game address: quiet.c holds it while a check runs, for the original's calls and these alike.
static int fx_play_game(void *fx, int id) { return ((m1_fn)game_at(F_FX_PLAY))(fx, id); }

// The engine's entry points (non-virtual calls).
static int wave_is_playing(void *w) { return game_wave_is_playing(w); }
static void wave_cue(void *w) { ((m0_fn)game_at(0x4c6ce0))(w); }
static int wave_play(void *w) { return ((m0_fn)game_at(0x4c6920))(w); }
static int wave_pan(void *w, int pan) { return ((m1_fn)game_at(0x4c6ee0))(w, pan); }
static int wave_volume(void *w, int v) { return ((m1_fn)game_at(0x4c7130))(w, v); }
static int wave_init(void *w, const char *file, int flags) {
    return ((int(THISCALL *)(void *, const char *, int))game_at(0x4c69b0))(w, file, flags);
}
static int wave_load(void *w, const char *file, int flags) {
    return ((int(THISCALL *)(void *, const char *, int))game_at(0x4c6db0))(w, file, flags);
}
static int wave_priority(void *w, int p) { return ((m1_fn)game_at(0x4c66b0))(w, p); }
static void wave_dtor(void *w) { ((m0_fn)game_at(0x4c67c0))(w); }
static void mixer_channel(int channel, void *w) {
    ((int(THISCALL *)(void *, int, void *))game_at(0x4c5240))(game_at(A_MIXER), channel, w);
}
static void source_ctor(void *s) { ((m0_fn)game_at(0x4c8460))(s); }
static void source_dtor(void *s) { ((m0_fn)game_at(0x4c7670))(s); }
static int source_ready(void *s, int v) { return ((m1_fn)game_at(0x4c7ab0))(s, v); }
static void *crt_new(size_t n) { return ((void *(*)(size_t))game_at(0x64558a))(n); }
static void crt_delete(void *p) { ((void (*)(void *))game_at(0x64557f))(p); }
static void *crt_fopen(const char *name, const char *mode) {
    return ((void *(*)(const char *, const char *))game_at(0x645646))(name, mode);
}
static int crt_fclose(void *fp) { return ((int (*)(void *))game_at(0x645598))(fp); }
static void vec_ctor(void *p, int size, int count, uint32_t ctor, uint32_t dtor) {
    ((void(STD *)(void *, int, int, void *, void *))game_at(0x6457c2))(p, size, count, game_at(ctor), game_at(dtor));
}

// ---- The voice lines and the toolkit's callbacks ----

// 0x4455f0: a voice line (a CPU announcement), unless the voice-over or the last line is still playing.
void sound_wave_it(int id) {
    if (!(*game_preferences & PREFS_FX)) return;
    if (wave_is_playing(game_at(A_VOICE))) return;
    if (wave_is_playing(wave_at(A_LINES, G(A_LINE_ID)))) return;
    G(A_LINE_ID) = id;
    uint8_t *w = wave_at(A_LINES, id);
    wave_cue(w);
    wave_play(w);
}

// The tick's pan: from the right it steps 300 left, from the left 200 right, so it swings and drifts; back to the
// middle at 1200 either way.
int sound_ramp_next(int r) {
    r = r >= 0 ? r - 0x12c : r + 0xc8;
    return r <= -0x4b0 || r >= 0x4b0 ? 0 : r;
}

// 0x445650: the toolkit's tick sound: "ok" panned by a ramp that swings from side to side.
void sound_tick(void) {
    wave_pan(game_at(A_OK), G(A_RAMP));
    wave_play(game_at(A_OK));
    G(A_RAMP) = sound_ramp_next(G(A_RAMP));
}

// 0x4456a0: the toolkit's passing-over sound.
int sound_passover(void) { return wave_play(game_at(A_PASSOVER)); }

// 0x4457c0: the toolkit's ambience tick: the ambient set's timer slot.
void sound_amb_tick(void) {
    void *set = ambset();
    if (set) vc0(set, S_TICK);
}

// 0x4456b0: a base button's sound (the object's +0x104 a voice line, +0x108 set when it has one). Line 0x19 is
// swapped for 0x25 while the base builds a secret project; 0x2b plays one time in three, by the clock. Line 0x19
// also takes the ambient set's slot 0x138, and 0x10 the effect 0x38.
void sound_veh_wave(void *obj) {
    if (!(*game_preferences & PREFS_FX) || !obj) return;
    int32_t s = F32(obj, 0x104);
    if (s < 0 || !F32(obj, 0x108) || s >= 0x2d) return;
    if (s == 0x19 && (*game_current_base)->queue[0] < -0x46) F32(obj, 0x104) = 0x25;
    if (F32(obj, 0x104) == 0x2b && now() % 3 != 1) return;
    sound_wave_it(F32(obj, 0x104));
    void *set;
    if (F32(obj, 0x104) == 0x19 && (set = ambset())) vc0(set, 0x138);
    if (F32(obj, 0x104) == 0x10) fx_play_game(game_at(A_FX), 0x38);
}

// ---- The ambient set ----

// The engine's source constructor and the fields the front end's classes add, cleared.
static void ambset_base(void *s) {
    source_ctor(s);
    F32(s, 0x58) = F32(s, 0x5c) = F32(s, 0x60) = F32(s, 0x64) = 0;
    F8(s, 0x6c) = F8(s, 0x6d) = 0;
    F32(s, 0x68) = 0;
}
static void *THISCALL ambsrc_ctor(void *s) {  // 0x4471f0
    ambset_base(s);
    *(uint32_t *)s = game_va(VT_AMBSRC);
    return s;
}
static void *THISCALL morgan_ctor(void *s) {  // 0x447310 (no caller)
    ambset_base(s);
    *(uint32_t *)s = game_va(VT_MORGAN);
    F32(s, 0x70) = 0;
    return s;
}
static void *THISCALL spartan_ctor(void *s) {  // 0x447850 (no caller)
    ambset_base(s);
    *(uint32_t *)s = game_va(VT_SPARTAN);
    F32(s, 0x70) = F32(s, 0x74) = 0;
    return s;
}
static void *THISCALL believer_ctor(void *s) {  // 0x4478d0 (no caller)
    ambset_base(s);
    *(uint32_t *)s = game_va(VT_BELIEVER);
    F32(s, 0x74) = 0, F32(s, 0x70) = 1, F32(s, 0x78) = 0x14, F32(s, 0x7c) = 0xf;
    return s;
}
static void *THISCALL gaia_ctor(void *s) {  // 0x447b90 (no caller)
    ambset_base(s);
    *(uint32_t *)s = game_va(VT_GAIA);
    F32(s, 0x70) = 0;
    return s;
}

// 0x4457e0: the faction's ambient set, chosen by the faction's search key, made, and (with ambience on) loaded
// from fx\<file>.amb and started. The old set is deleted first. The hive's and the Gaians' are made with the base
// constructor 0x4471f0 and given their class after; the others inline the engine's. "peace" shares the Gaians'
// class and file; any other faction gets the default file and class.
void sound_voice_start(int faction) {
    char *path = (char *)game_at(A_PATH);
    path[0] = 0;
    strcat(path, (char *)game_at(0x683c54));  // "fx\"
    void *old = ambset();
    if (old) {
        vc1(old, S_DELETE, 1);
        *(void **)game_at(A_AMBSET) = NULL;
    }
    static const struct {
        uint32_t key, file;
        int size;
        uint32_t vtable;
        int how;  // 0: the base constructor 0x4471f0; 1: the engine's inline, +0x70 cleared; 2: no +0x70; 3: spartan;
                  // 4: believer
    } kinds[] = {
        {0x683c58, 0x683a30, 0x74, VT_GAIA, 0},      {0x683c60, 0x683a48, 0x74, VT_MORGAN, 0},
        {0x683c68, 0x683a60, 0x70, VT_UNIV, 2},      {0x683c70, 0x683a78, 0x74, VT_MORGAN, 1},
        {0x683c78, 0x683a90, 0x78, VT_SPARTAN, 3},   {0x683c84, 0x683aa8, 0x80, VT_BELIEVER, 4},
        {0x683c90, 0x683ac0, 0x74, VT_GAIA, 1},      {0, 0x683c98, 0x70, VT_DEFAULT, 2},
    };
    const char *key = game_faction_defs[faction].search_key;
    int k = 0;
    while (kinds[k].key && game_stricmp(key, (char *)game_at(kinds[k].key))) k++;
    strcat(path, (char *)game_at(kinds[k].file));
    uint8_t *s = crt_new((size_t)kinds[k].size);
    if (s) {
        if (kinds[k].how == 0) ((void *(THISCALL *)(void *))game_at(F_AMBSRC_CTOR))(s);
        else {
            source_ctor(s);
            F32(s, 0x58) = F32(s, 0x5c) = F32(s, 0x60) = F32(s, 0x64) = 0;
            F8(s, 0x6c) = F8(s, 0x6d) = 0;
            F32(s, 0x68) = 0;
        }
        *(uint32_t *)s = game_va(kinds[k].vtable);
        switch (kinds[k].how) {
        case 0:
        case 1: F32(s, 0x70) = 0; break;
        case 3: F32(s, 0x70) = F32(s, 0x74) = 0; break;
        case 4: F32(s, 0x70) = 1, F32(s, 0x74) = 0, F32(s, 0x78) = 0x14, F32(s, 0x7c) = 0xf; break;
        }
    }
    *(void **)game_at(A_AMBSET) = s;
    if ((*game_preferences & PREFS_AMBIENCE) && s) {
        vc1(s, S_LOAD, (int)(intptr_t)path);
        vc0(ambset(), S_START);
    }
}

// ---- The effects bank ----

// An effect's file name: prefix and name, with `ext` added when that has no dot (anywhere, the prefix included).
void sound_fx_file(char *out, const char *prefix, const char *name, const char *ext) {
    out[0] = 0;
    strcat(out, prefix);
    strcat(out, name);
    if (!strchr(out, '.')) strcat(out, ext);
}

// 0x445bb0: an effect loaded into `w` from fx\<name> (".wav" added when the name has no dot), or from <name> itself
// when that file can't be opened; flags with neither 0x80 nor 1 get 4, and a load without 0x84 is cued at once. Each
// call sets the toolkit's three sound callbacks.
void THISCALL sound_fx_play_name(void *w, const char *name, int flags) {
    G(A_TOOLKIT_AMB) = (int32_t)game_va(F_SND_AMB);
    G(A_TOOLKIT_TICK) = (int32_t)game_va(F_SND_TICK);
    G(A_TOOLKIT_PASS) = (int32_t)game_va(F_SND_PASS);
    if (!(flags & 0x81)) flags |= 4;
    char buf[0x100];
    sound_fx_file(buf, (char *)game_at(0x683ca4), name, (char *)game_at(0x683ca8));  // "fx\", ".wav"
    void *fp = crt_fopen(buf, (char *)game_at(0x683cb0));  // "rb"
    if (!fp) sound_fx_file(buf, "", name, (char *)game_at(0x683cb4));
    else crt_fclose(fp);
    wave_init(w, buf, flags);
    if (!(flags & 0x84)) vc0(w, W_CUE);
}

// fx_init's steps, in the original's order. A Wave is the bank's (`this` plus an offset) or one at a game address.
enum { OP_LOAD, OP_VOLUME, OP_CHANNEL, OP_NAME, OP_PAN_SLOT, OP_INIT, OP_PRIORITY, OP_PAN, OP_CLEAR, OP_LINES };
struct fx_op {
    uint8_t op, bank;  // bank: obj is an offset into the bank
    uint32_t obj;
    int32_t a, b;
};
#define BANK(off) 1, off
#define AT(addr) 0, addr
static const struct fx_op fx_ops[] = {
    {OP_LOAD, AT(0x74d8f0), 0x683cbc, 0},
    {OP_VOLUME, AT(0x74d8f0), 0x3c, 0},
    {OP_CHANNEL, AT(0x74d8f0), 1, 0},
    {OP_NAME, BANK(0x0), 0x683cc8, 0},
    {OP_CHANNEL, BANK(0x0), 1, 0},
    {OP_NAME, BANK(0x6c), 0x683cdc, 0xc0},
    {OP_CHANNEL, BANK(0x6c), 1, 0},
    {OP_NAME, BANK(0xd8), 0x683cec, 0xc0},
    {OP_CHANNEL, BANK(0xd8), 1, 0},
    {OP_NAME, BANK(0x144), 0x683cfc, 0xc0},
    {OP_CHANNEL, BANK(0x144), 1, 0},
    {OP_NAME, BANK(0x17a0), 0x683d0c, 0xc0},
    {OP_CHANNEL, BANK(0x17a0), 1, 0},
    {OP_NAME, BANK(0x18e4), 0x683d1c, 0xc0},
    {OP_CHANNEL, BANK(0x18e4), 1, 0},
    {OP_NAME, BANK(0x1950), 0x683d38, 0xc0},
    {OP_CHANNEL, BANK(0x1950), 1, 0},
    {OP_NAME, BANK(0x180c), 0x683d50, 0x80},
    {OP_CHANNEL, BANK(0x180c), 0, 0},
    {OP_NAME, BANK(0x1878), 0x683d68, 0x80},
    {OP_CHANNEL, BANK(0x1878), 0, 0},
    {OP_NAME, BANK(0x19bc), 0x683d78, 0xc0},
    {OP_CHANNEL, BANK(0x19bc), 1, 0},
    {OP_NAME, BANK(0x1a28), 0x683d84, 0xc0},
    {OP_CHANNEL, BANK(0x1a28), 1, 0},
    {OP_NAME, BANK(0x1b00), 0x683d8c, 0xc0},
    {OP_CHANNEL, BANK(0x1b00), 1, 0},
    {OP_NAME, BANK(0x1b6c), 0x683d98, 0xc0},
    {OP_CHANNEL, BANK(0x1b6c), 1, 0},
    {OP_NAME, BANK(0x1bd8), 0x683dac, 0xc0},
    {OP_CHANNEL, BANK(0x1bd8), 1, 0},
    {OP_NAME, BANK(0x1c44), 0x683dc4, 0xc0},
    {OP_CHANNEL, BANK(0x1c44), 1, 0},
    {OP_NAME, BANK(0x1cb0), 0x683dd4, 0xc0},
    {OP_CHANNEL, BANK(0x1cb0), 1, 0},
    {OP_NAME, BANK(0x1d1c), 0x683de0, 0xc0},
    {OP_CHANNEL, BANK(0x1d1c), 1, 0},
    {OP_NAME, BANK(0x1d88), 0x683df4, 0xc0},
    {OP_CHANNEL, BANK(0x1d88), 1, 0},
    {OP_NAME, BANK(0x1df4), 0x683dfc, 0xc0},
    {OP_CHANNEL, BANK(0x1df4), 1, 0},
    {OP_NAME, BANK(0x1e60), 0x683e04, 0xc0},
    {OP_CHANNEL, BANK(0x1e60), 1, 0},
    {OP_NAME, BANK(0x1fa4), 0x683e10, 0xc0},
    {OP_CHANNEL, BANK(0x1fa4), 1, 0},
    {OP_NAME, BANK(0x1b0), 0x683e1c, 0xc0},
    {OP_PAN_SLOT, BANK(0x1b0), 0x44c, 0},
    {OP_CHANNEL, BANK(0x1b0), 1, 0},
    {OP_NAME, BANK(0x1ecc), 0x683e2c, 0xc0},
    {OP_CHANNEL, BANK(0x1ecc), 1, 0},
    {OP_NAME, BANK(0x1f38), 0x683e40, 0xc0},
    {OP_CHANNEL, BANK(0x1f38), 1, 0},
    {OP_NAME, BANK(0x2010), 0x683e58, 0xc0},
    {OP_CHANNEL, BANK(0x2010), 1, 0},
    {OP_NAME, BANK(0x207c), 0x683e6c, 0xc0},
    {OP_CHANNEL, BANK(0x207c), 1, 0},
    {OP_NAME, BANK(0x20e8), 0x683e84, 0xc0},
    {OP_CHANNEL, BANK(0x20e8), 1, 0},
    {OP_NAME, BANK(0x2154), 0x683e9c, 0xc0},
    {OP_CHANNEL, BANK(0x2154), 1, 0},
    {OP_NAME, BANK(0x21c0), 0x683eb4, 0xc0},
    {OP_CHANNEL, BANK(0x21c0), 1, 0},
    {OP_NAME, BANK(0x222c), 0x683ecc, 0xc0},
    {OP_CHANNEL, BANK(0x222c), 1, 0},
    {OP_NAME, BANK(0x23dc), 0x683ee4, 0xc0},
    {OP_CHANNEL, BANK(0x23dc), 1, 0},
    {OP_NAME, BANK(0x2448), 0x683efc, 0xc0},
    {OP_CHANNEL, BANK(0x2448), 1, 0},
    {OP_NAME, BANK(0x24b4), 0x683f10, 0xc0},
    {OP_CHANNEL, BANK(0x24b4), 1, 0},
    {OP_NAME, BANK(0x25f8), 0x683f2c, 0xc0},
    {OP_CHANNEL, BANK(0x25f8), 1, 0},
    {OP_NAME, BANK(0x2520), 0x683f44, 0xc0},
    {OP_CHANNEL, BANK(0x2520), 1, 0},
    {OP_NAME, BANK(0x258c), 0x683f60, 0xc0},
    {OP_CHANNEL, BANK(0x258c), 1, 0},
    {OP_NAME, BANK(0x2298), 0x683f7c, 0xc0},
    {OP_CHANNEL, BANK(0x2298), 1, 0},
    {OP_NAME, BANK(0x2304), 0x683f9c, 0xc0},
    {OP_CHANNEL, BANK(0x2304), 1, 0},
    {OP_NAME, BANK(0x2370), 0x683fb4, 0xc0},
    {OP_CHANNEL, BANK(0x2370), 1, 0},
    {OP_NAME, BANK(0x2664), 0x683fcc, 0xc0},
    {OP_CHANNEL, BANK(0x2664), 1, 0},
    {OP_NAME, BANK(0x26d0), 0x683fe0, 0xc0},
    {OP_CHANNEL, BANK(0x26d0), 1, 0},
    {OP_NAME, BANK(0x273c), 0x683ff8, 0xc0},
    {OP_CHANNEL, BANK(0x273c), 1, 0},
    {OP_NAME, BANK(0x27a8), 0x684008, 0xc0},
    {OP_CHANNEL, BANK(0x27a8), 1, 0},
    {OP_NAME, BANK(0x2814), 0x68401c, 0xc0},
    {OP_CHANNEL, BANK(0x2814), 1, 0},
    {OP_NAME, BANK(0x2880), 0x68402c, 0xc0},
    {OP_CHANNEL, BANK(0x2880), 1, 0},
    {OP_CLEAR, AT(0x9bc080), 0x25, 0},  // 37 words, 0x9bc080..0x9bc110
    {OP_INIT, AT(0x74c5f0), 0x684044, 0x80},
    {OP_INIT, AT(0x74c65c), 0x684060, 0x80},
    {OP_INIT, AT(0x74c6c8), 0x684080, 0x80},
    {OP_INIT, AT(0x74c734), 0x68409c, 0x80},
    {OP_INIT, AT(0x74c7a0), 0x6840bc, 0x80},
    {OP_INIT, AT(0x74c80c), 0x6840dc, 0x80},
    {OP_INIT, AT(0x74c878), 0x6840f8, 0x80},
    {OP_INIT, AT(0x74c8e4), 0x684114, 0x80},
    {OP_INIT, AT(0x74c950), 0x684134, 0x80},
    {OP_INIT, AT(0x74c9bc), 0x684148, 0x80},
    {OP_INIT, AT(0x74ca28), 0x684168, 0x80},
    {OP_INIT, AT(0x74ca94), 0x684188, 0x80},
    {OP_INIT, AT(0x74cb00), 0x6841a8, 0x80},
    {OP_INIT, AT(0x74cb6c), 0x6841c0, 0x80},
    {OP_INIT, AT(0x74cbd8), 0x6841dc, 0x80},
    {OP_INIT, AT(0x74cc44), 0x6841f8, 0x80},
    {OP_INIT, AT(0x74ccb0), 0x684210, 0x80},
    {OP_INIT, AT(0x74cd1c), 0x684230, 0x80},
    {OP_INIT, AT(0x74cd88), 0x684254, 0x80},
    {OP_INIT, AT(0x74ce60), 0x684270, 0x80},
    {OP_INIT, AT(0x74cecc), 0x684290, 0x80},
    {OP_INIT, AT(0x74cf38), 0x6842b0, 0x80},
    {OP_INIT, AT(0x74cfa4), 0x6842cc, 0x80},
    {OP_INIT, AT(0x74d010), 0x6842e8, 0x80},
    {OP_INIT, AT(0x74d07c), 0x684308, 0x80},
    {OP_INIT, AT(0x74d0e8), 0x684324, 0x80},
    {OP_INIT, AT(0x74d154), 0x684340, 0x80},
    {OP_INIT, AT(0x74d1c0), 0x684358, 0x80},
    {OP_INIT, AT(0x74d22c), 0x684370, 0x80},
    {OP_INIT, AT(0x74d298), 0x68438c, 0x80},
    {OP_INIT, AT(0x74d370), 0x6843a8, 0x80},
    {OP_INIT, AT(0x74d3dc), 0x6843c8, 0x80},
    {OP_INIT, AT(0x74d448), 0x6843dc, 0x80},
    {OP_INIT, AT(0x74d4b4), 0x6843f8, 0x80},
    {OP_INIT, AT(0x74d520), 0x684414, 0x80},
    {OP_INIT, AT(0x74d58c), 0x684434, 0x80},
    {OP_INIT, AT(0x74d5f8), 0x684450, 0x80},
    {OP_INIT, AT(0x74d664), 0x684474, 0x80},
    {OP_INIT, AT(0x74d6d0), 0x68448c, 0x80},
    {OP_INIT, AT(0x74d7a8), 0x6844ac, 0x80},
    {OP_INIT, AT(0x74d73c), 0x6844cc, 0x80},
    {OP_INIT, AT(0x74d814), 0x6844e8, 0x80},
    {OP_INIT, AT(0x74d880), 0x684504, 0x80},
    {OP_LINES, AT(0x74c5f0), 0, 0},  // every voice line to channel 0
    {OP_LOAD, AT(0x6a7090), 0x684524, 0x11},
    {OP_CHANNEL, AT(0x6a7090), 1, 0},
    {OP_PRIORITY, AT(0x6a7090), -0x20, 0},
    {OP_VOLUME, AT(0x6a7090), 0x64, 0},
    {OP_LOAD, AT(0x749c18), 0x684534, 0x11},
    {OP_CHANNEL, AT(0x749c18), 1, 0},
    {OP_LOAD, AT(0x74d9d0), 0x684544, 0x11},
    {OP_VOLUME, AT(0x74d9d0), 0x3c, 0},
    {OP_CHANNEL, AT(0x74d9d0), 1, 0},
    {OP_LOAD, AT(0x749c88), 0x684554, 0x10},
    {OP_CHANNEL, AT(0x749c88), 1, 0},
    {OP_PAN, AT(0x749c88), 0xc8, 0},
    {OP_VOLUME, AT(0x749c88), 0x2d, 0},
    {OP_LOAD, AT(0x74d960), 0x684564, 0x10},
    {OP_CHANNEL, AT(0x74d960), 1, 0},
    {OP_VOLUME, AT(0x74d960), 0x64, 0},
    {OP_PAN, AT(0x74d960), 0x12c, 0},
};
#undef BANK
#undef AT

// 0x445cd0 (thiscall on the bank; the game calls it once, at start-up with effects on): the bank's waves loaded and
// given to the mixer's channels, the voice lines and the menu sounds likewise, and the base buttons' sound table
// and callback set.
void THISCALL sound_fx_init(void *fx) {
    F32(fx, FX_ENGINE_ID) = -1;
    G(A_VEH_CALLBACK) = (int32_t)game_va(F_SND_VEH);
    memcpy(game_at(A_BUTTON_SOUNDS), game_at(A_BUTTON_SOUNDS_SRC), BUTTON_SOUNDS * 4);
    for (size_t i = 0; i < sizeof fx_ops / sizeof fx_ops[0]; i++) {
        const struct fx_op *o = &fx_ops[i];
        uint8_t *w = o->bank ? (uint8_t *)fx + o->obj : (uint8_t *)game_at(o->obj);
        switch (o->op) {
        case OP_LOAD: wave_load(w, (char *)game_at((uint32_t)o->a), o->b); break;
        case OP_VOLUME: wave_volume(w, o->a); break;
        case OP_CHANNEL: mixer_channel(o->a, w); break;
        case OP_NAME: sound_fx_play_name(w, (char *)game_at((uint32_t)o->a), o->b); break;
        case OP_PAN_SLOT: vc1(w, W_PAN, o->a); break;
        case OP_INIT: wave_init(w, (char *)game_at((uint32_t)o->a), o->b); break;
        case OP_PRIORITY: wave_priority(w, o->a); break;
        case OP_PAN: wave_pan(w, o->a); break;
        case OP_CLEAR: memset(w, 0, (size_t)o->a * 4); break;
        case OP_LINES:
            for (uint8_t *l = w; l < (uint8_t *)game_at(A_LINES_END); l += WAVE_SIZE) mixer_channel(0, l);
            break;
        }
    }
}

// 0x446a00 and 0x446960 (thiscall on the bank): effect `id` played. Effects 0 to 2 first take the ambient set's
// slot 0x148; effect 0's volume follows whether it is already playing (its +0x58 plus 100, or 0). A wave whose
// +0x54 has bit 4 is cued first. The answer is the play's, or the preferences word with effects off.
// fx_play_loc also sets effects 0 to 2 to volume 60; its square is unused.
static int fx_start(void *fx, int id, int loc) {
    if (!(*game_preferences & PREFS_FX)) return *game_preferences;
    if (id == 1 || id == 0 || id == 2) {
        void *set = ambset();
        if (set) vc0(set, S_EFFECT);
        if (loc) vc1(fx_wave(fx, id), W_VOLUME, 0x3c);
        if (!id) vc1(fx, W_PAN, vc0(fx, W_PLAYING) ? F32(fx, 0x58) + 0x64 : 0);
    }
    uint8_t *w = fx_wave(fx, id);
    if (F32(w, 0x54) >> 4 & 1) vc0(w, W_CUE);
    return vc0(w, W_PLAY);
}
int THISCALL sound_fx_play(void *fx, int id) { return fx_start(fx, id, 0); }
int THISCALL sound_fx_play_loc(void *fx, int id, int x, int y) {
    (void)x, (void)y;
    return fx_start(fx, id, 1);
}
// 0x446a90, 0x446ab0, 0x446ad0, 0x446af0: an effect stopped (slot 0x20), stopped another way (0x38), faded (0x28),
// or given a volume (0x98).
int THISCALL sound_fx_stop(void *fx, int id) { return vc0(fx_wave(fx, id), W_STOP); }
int THISCALL sound_fx_stop2(void *fx, int id) { return vc0(fx_wave(fx, id), W_STOP2); }
int THISCALL sound_fx_fade(void *fx, int id) { return vc0(fx_wave(fx, id), W_FADE); }
int THISCALL sound_fx_set_volume(void *fx, int id, int v) { return vc1(fx_wave(fx, id), W_PAN, v); }
// 0x446b10: a moving unit's engine sound, given a volume, if one is playing (answers its id otherwise).
int THISCALL sound_fx_engine_pitch(void *fx, int pitch) {
    int32_t id = F32(fx, FX_ENGINE_ID);
    if (id < 0) return id;
    return vc1(fx_wave(fx, id), W_PAN, pitch);
}

// The ambient set's slot for a mood id (0xc8 to 0xd5), or 0 for a bank effect.
int sound_mood_slot(int id) {
    static const int16_t mood_slots[14] = {0x13c, 0x130, 0x140, 0x144, 0x148, 0x14c, 0x150,
                                           0x134, 0x13c, 0x154, 0x158, 0x15c, 0x160, 0x164};
    return id >= 0xc8 && id < 0xd6 ? mood_slots[id - 0xc8] : 0;
}

// 0x446b40: the ambience changed to `id`, with ambience on. Ids 0xc8 to 0xd5 are moods of the ambient set (a slot
// each, 0xc8 and 0xd0 sharing the timer's); any other is a bank effect that replaces the last (faded out; the new
// one stopped if it is still playing, then played). The answer is the ambience now playing, or `id`.
int sound_ambience(int id) {
    if (!(*game_preferences & PREFS_AMBIENCE)) return id;
    int32_t cur = G(A_AMB_ID);
    if (cur == id) return cur;
    int slot = sound_mood_slot(id);
    if (slot) {
        void *set = ambset();
        if (set) vc0(set, slot);
        return id;
    }
    G(A_FX_ENGINE) = -1;
    if (cur >= 0) vc0(wave_at(A_FX, cur), W_FADE);
    G(A_AMB_ID) = id;
    if (id >= 0) {
        if (vc0(wave_at(A_FX, id), W_PLAYING)) vc0(wave_at(A_FX, G(A_AMB_ID)), W_STOP);
        fx_play_game(game_at(A_FX), G(A_AMB_ID));
    }
    return G(A_AMB_ID);
}

// The engine sound for a unit's design (by its plan, chassis, design id, its weapon's offense, its chassis's speed
// and triad, and whether its faction is native life): the bank id, with *always set for the one played even while it
// still plays (a non-native unit of plan 8). Chassis 3 to 8 have a sound each; the triad, plan 0xc and speed tests
// after them are only reached by chassis past the rules' nine.
int sound_veh_effect(int plan, int chassis, int proto, int native, int offense, int speed, int triad, int *always) {
    static const int8_t by_chassis[9] = {0, 0x48, 0x31, 0x45, 0x46, 0x47, 0x44, 0x43, 0x4b};
    *always = 0;
    if (plan == 8) {
        *always = !native;
        return native ? 0x5c : 0x42;
    }
    if (!chassis) {
        if (!offense) return 0x42;
        if (!native) return 0x40;
        if (proto == 0x10 || proto == 0x11 || proto == 0x12) return 0x5d;
        if (proto == 8) return 0x38;
        if (proto == 0xf) return 0x5e;
        return 0x5b;
    }
    if (chassis == 1 || chassis == 2) return by_chassis[chassis];
    if (proto == 0xe) return 0x5f;
    if (proto == 9) return 0x60;
    if (chassis <= 8) return by_chassis[chassis];
    if (proto == 8) return 0x38;
    if (triad == 1) return 0xc;
    if (triad == 2) return 0x12;
    if (plan == 0xc) return 0x14;
    if (!offense) return 0x2e;
    return speed >= offense ? 0x1a : 7;
}

// 0x446d10: the selected unit's engine sound, by its design (sound_veh_effect), unless it is playing already: the last
// unit's faded first. Units with orders play nothing.
void sound_ambience_veh(int veh) {
    if (veh < 0) return;
    int32_t old = G(A_AMB_VEH);
    if (old >= 0 && old != veh && old < FX_COUNT) vc0(wave_at(A_FX, old), W_FADE);
    G(A_AMB_VEH) = veh;
    if (!(*game_preferences & PREFS_AMBIENCE)) return;
    struct veh *v = &game_vehs[veh];
    if (v->order) return;
    struct unit_proto *p = &game_protos[v->proto];
    int always, id = sound_veh_effect(p->plan, p->chassis, v->proto, (uint8_t)game_faction_defs[v->faction].rule_flags & 0x80,
                                      game_weapons[p->weapon].offense, game_chassis[p->chassis].speed,
                                      game_chassis[p->chassis].triad, &always);
    if (always || !vc0(wave_at(A_FX, id), W_PLAYING)) fx_play_game(game_at(A_FX), id);
}

// ---- The ambient sets' moods (vtable methods, by address) ----

// 0x447340 (morgan's start): mood 1, then the set stopped.
static void THISCALL m_447340(void *s) {
    vc1(s, S_MOOD, 1);
    vc0(s, S_STOP);
}
// 0x447360 (morgan's and the hive's timer): from the first tick on, every 5 s and fifth tick while mood 100 is
// quiet, the mood at 0x683bf8 faded and started (cycling 5 to 7), with two volumes that swing (0x74dab0 and +0x70).
static void THISCALL m_447360(void *s) {
    if (!(B(0x74c5e8) & 1)) {
        B(0x74c5e8) |= 1;
        G(0x74d8ec) = (int32_t)now();
    }
    if (ready(s, 0x64)) return;
    uint32_t t = now();
    int32_t ticks = G(0x74daac) + 1;
    G(0x74daac) = ticks;
    if (t - (uint32_t)G(0x74d8ec) < 0x1388 || ticks < 5) return;
    G(0x74daac) = 0;
    vc2(s, S_MOOD_FADE, G(0x683bf8), G(0x74dab0));
    int32_t m = G(0x683bf8);
    G(0x683bf8) = m + 1;
    vc1(s, S_MOOD, m);
    if (G(0x683bf8) > 7) G(0x683bf8) = 5;
    G(0x74dab0) += 0x96;
    if (G(0x74dab0) > 0x258) G(0x74dab0) = -0x258;
    G(0x74d8ec) = (int32_t)t;
    F32(s, 0x70) += 0x64;
    if (F32(s, 0x70) > 0x1f4) F32(s, 0x70) = -0x2bc;
    vc2(s, S_MOOD_FADE, G(0x683bfc), F32(s, 0x70));
}
// 0x447470, 0x447490: a mood started unless mood 100 is still sounding.
static void THISCALL m_447470(void *s) {
    if (!ready(s, 0x64)) vc1(s, S_MOOD, 0x69);
}
static void THISCALL m_447490(void *s) {
    if (!ready(s, 0x64)) vc1(s, S_MOOD, 4);
}
// 0x4474b0: mood 4 faded to +0x70 and started, unless mood 100 is still sounding.
static void THISCALL m_4474b0(void *s) {
    if (ready(s, 0x64)) return;
    vc2(s, S_MOOD_FADE, 4, F32(s, 0x70));
    vc1(s, S_MOOD, 4);
}
// 0x4474e0: moods 4 and 0x69 stopped, 100 started.
static void THISCALL m_4474e0(void *s) {
    vc1(s, S_MOOD_STOP, 4);
    vc1(s, S_MOOD_STOP, 0x69);
    vc1(s, S_MOOD, 0x64);
}
// 0x447510 (univ's start): the set stopped, mood 0 started.
static void THISCALL m_447510(void *s) {
    vc0(s, S_STOP);
    vc1(s, S_MOOD, 0);
}
// 0x447530, 0x447550: mood 6 started once (flag +0x6c), and stopped.
static void THISCALL m_447530(void *s) {
    if (F8(s, 0x6c)) return;
    vc1(s, S_MOOD, 6);
    F8(s, 0x6c) = 1;
}
static void THISCALL m_447550(void *s) {
    vc1(s, S_MOOD_STOP, 6);
    F8(s, 0x6c) = 0;
}
// 0x447570 (univ's timer): four tick counters, each starting a mood when it comes round. The fourth compares its
// mood word (0x683c00), not the volume it raised, with 600: a quirk of the original.
static void THISCALL m_447570(void *s) {
    if (F8(s, 0x6c)) return;
    int32_t c4 = G(0x74dac4) + 1;
    G(0x74dab4) += 1;
    G(0x74dac4) = c4;
    G(0x74dab8) += 1;
    G(0x74dac0) += 1;
    if (c4 == 0xf) {
        int32_t m = (G(0x683c0c) == 4) + 4;
        G(0x683c0c) = m;
        vc1(s, S_MOOD, m);
        G(0x74dac4) = 0;
    }
    if (G(0x74dab4) == 9) {
        vc1(s, S_MOOD, 0);
        G(0x74dab4) = 0;
    }
    if (G(0x74dab8) == 6) {
        int32_t m = (G(0x683c00) != 2) + 1;
        int32_t v = G(0x74dabc);
        G(0x683c00) = m;
        vc2(s, S_MOOD_FADE, m, v);
        G(0x74dabc) += 0x64;
        int32_t mood = G(0x683c00);
        if (mood > 0x258) G(0x683c00) = mood = -0x258;
        vc1(s, S_MOOD, mood);
        G(0x74dab8) = 0;
    }
    if (G(0x74dac0) == G(0x683c08)) {
        vc1(s, S_MOOD, G(0x683c04));
        G(0x74dac0) = 0;
    }
}
// 0x4476c0 (spartans' start): the set stopped, mood 0x11 started.
static void THISCALL m_4476c0(void *s) {
    vc0(s, S_STOP);
    vc1(s, S_MOOD, 0x11);
}
// 0x4476f0 (spartans' timer): the mood at 0x683c14 (0x11 or 0x12) every third tick, mood 0x10 every ninth, faded to a
// swinging volume (0x74dac8).
static void THISCALL m_4476f0(void *s) {
    int32_t m = G(0x683c14);
    if (m > 0x12) G(0x683c14) = m = 0x11;
    int32_t c = G(0x74dacc);
    G(0x74dacc) = c + 1;
    if (c > 1) {
        vc2(s, S_MOOD_FADE, m, G(0x74dac8));
        vc1(s, S_MOOD, G(0x683c14));
        G(0x74dacc) = 0;
    }
    c = G(0x74dad0);
    G(0x74dad0) = c + 1;
    if (c > 7) {
        vc2(s, S_MOOD_FADE, 0x10, G(0x74dac8));
        vc1(s, S_MOOD, 0x10);
        G(0x74dad0) = 0;
    }
    G(0x74dac8) += 0x64;
    if (G(0x74dac8) > 0x190) G(0x74dac8) = -0x12c;
    G(0x683c14) += 1;
}
// 0x4477b0 (spartans' slot 0x148): unless mood 100 or the mood at +0x70 (100 to 0x67, then 0x65 on) still sounds,
// the next one faded to +0x74 and started.
static void THISCALL m_4477b0(void *s) {
    if (ready(s, 0x64)) return;
    if (!F32(s, 0x70)) F32(s, 0x70) = 0x64;
    if (ready(s, F32(s, 0x70))) return;
    F32(s, 0x70) += 1;
    if (F32(s, 0x70) > 0x67) F32(s, 0x70) = 0x65;
    vc2(s, S_MOOD_FADE, F32(s, 0x70), F32(s, 0x74));
    vc1(s, S_MOOD, F32(s, 0x70));
    F32(s, 0x74) += 0x64;
    if (F32(s, 0x74) > 0x12c) F32(s, 0x74) = -0x12c;
}
// 0x447840 (spartans' slot 0x138): mood 0xf.
static int THISCALL m_447840(void *s) { return vc1(s, S_MOOD, 0xf); }
// 0x447880 (spartans' slot 0x164): moods 0x65 to 0x67 stopped, 100 started unless it still sounds.
static void THISCALL m_447880(void *s) {
    vc1(s, S_MOOD_STOP, 0x65);
    vc1(s, S_MOOD_STOP, 0x66);
    vc1(s, S_MOOD_STOP, 0x67);
    if (!ready(s, 0x64)) vc1(s, S_MOOD, 0x64);
}
// 0x447920 (believers' start): mood 0x1a, then the set stopped.
static void THISCALL m_447920(void *s) {
    vc1(s, S_MOOD, 0x1a);
    vc0(s, S_STOP);
}
// 0x447940 (believers' timer): a volume swinging by 500 (+0x74); while the flag 0x74dad4 is set (0x447af0), nothing
// until mood 4 stops sounding; with +0x6d set, moods 0x14 to 0x16 in turn (+0x78) and every third tick the one at
// +0x7c; every third tick mood 0x18 or 0x19 by turns (and 0xb while +0x70 is over 1), every fifth mood 0xd.
static void THISCALL m_447940(void *s) {
    F32(s, 0x74) += 0x1f4;
    if (F32(s, 0x74) > 0x1f4) F32(s, 0x74) = -0x3e8;
    G(0x683c18) += 1;
    G(0x74dad8) += 1;
    G(0x74dadc) += 1;
    if (B(0x74dad4)) {
        if ((uint8_t)source_ready(s, 4)) return;
        B(0x74dad4) = 0;
    }
    if (F8(s, 0x6d)) {
        int32_t m = F32(s, 0x78);
        F32(s, 0x78) = m + 1;
        vc1(s, S_MOOD, m);
        if (F32(s, 0x78) > 0x16) F32(s, 0x78) = 0x14;
        if (G(0x683c18) >= 3) {
            vc1(s, S_MOOD, F32(s, 0x7c));
            G(0x683c18) = 0;
        }
        F32(s, 0x7c) += 2;
        if (F32(s, 0x7c) == 0x15) F32(s, 0x7c) = 0x10;
        if (F32(s, 0x7c) == 0x16) F32(s, 0x7c) = 0x10;
    }
    if (G(0x683c18) >= 3) {
        int m = B(0x683c1c) ? 0x18 : 0x19;
        vc2(s, S_MOOD_FADE, m, F32(s, 0x74));
        if (F32(s, 0x70) > 1) {
            vc2(s, S_MOOD_FADE, 0xb, F32(s, 0x74));
            vc1(s, S_MOOD, 0xb);
        }
        vc1(s, S_MOOD, m);
        B(0x683c1c) = !B(0x683c1c);
    }
    if (G(0x74dad8) >= 5) {
        vc2(s, S_MOOD_FADE, 0xd, F32(s, 0x74));
        vc1(s, S_MOOD, 0xd);
        G(0x74dad8) = 0;
    }
}
// 0x447ac0 (believers' slot 0x160): the flag +0x6d cleared, moods 0x14 to 0x16 stopped.
static void THISCALL m_447ac0(void *s) {
    F8(s, 0x6d) = 0;
    vc1(s, S_MOOD_STOP, 0x14);
    vc1(s, S_MOOD_STOP, 0x15);
    vc1(s, S_MOOD_STOP, 0x16);
}
// 0x447af0 (believers' slot 0x148): once until the timer clears 0x74dad4, mood 0xf faded and started, and 0x1b.
static void THISCALL m_447af0(void *s) {
    if (B(0x74dad4)) return;
    B(0x74dad4) = 1;
    vc2(s, S_MOOD_FADE, 0xf, F32(s, 0x74));
    vc1(s, S_MOOD, 0xf);
    vc1(s, S_MOOD, 0x1b);
}
// 0x447b30 (believers' slot 0x154): +0x70 counted, mood 0xd faded and started.
static void THISCALL m_447b30(void *s) {
    int32_t v = F32(s, 0x74);
    F32(s, 0x70) += 1;
    vc2(s, S_MOOD_FADE, 0xd, v);
    vc1(s, S_MOOD, 0xd);
}
// 0x447b60 (believers' slot 0x164): mood 0x1b stopped, 100 started unless it still sounds.
static void THISCALL m_447b60(void *s) {
    vc1(s, S_MOOD_STOP, 0x1b);
    if (!ready(s, 0x64)) vc1(s, S_MOOD, 0x64);
}
// 0x447bc0 (Gaians' start): the set stopped, mood 0x18 started and kept at +0x68.
static void THISCALL m_447bc0(void *s) {
    vc0(s, S_STOP);
    F32(s, 0x68) = 0x18;
    vc1(s, S_MOOD, 0x18);
}
// 0x447c00 (Gaians' timer): the mood at +0x68 faded to +0x70, which then swings by 300 (while 0x683c20 is 0x18) or
// by 700.
static void THISCALL m_447c00(void *s) {
    vc2(s, S_MOOD_FADE, F32(s, 0x68), F32(s, 0x70));
    int32_t v = F32(s, 0x70);
    if (G(0x683c20) == 0x18) {
        F32(s, 0x70) = v + 0x12c;
        if (v + 0x12c > 0x258) F32(s, 0x70) = -0x258;
    } else {
        F32(s, 0x70) = v + 0x2bc;
        if (v + 0x2bc > 0x4b0) F32(s, 0x70) = -0x2bc;
    }
}
// 0x447c70 (Gaians' slot 0x134): the mood at 0x683c24, which then cycles 7 to 9.
static void THISCALL m_447c70(void *s) {
    vc1(s, S_MOOD, G(0x683c24));
    G(0x683c24) += 1;
    if (G(0x683c24) > 9) G(0x683c24) = 7;
}
// 0x447cd0 (Gaians' slot 0x154): 0x683c28 set, the mood at +0x68 stopped, mood 0x19 started in its place.
static void THISCALL m_447cd0(void *s) {
    G(0x683c28) = 1;
    vc1(s, S_MOOD_STOP, F32(s, 0x68));
    F32(s, 0x68) = 0x19;
    F32(s, 0x70) = 0;
    vc1(s, S_MOOD, 0x19);
}
// 0x447d20 (in no vtable): moods 1 and 2 escalated: while neither sounds, mood 1 faded to a volume that climbs by
// 300 from -1200 (0x683c2c) and started; else, while 2 is quiet, mood 2 faded to it and started.
static void THISCALL m_447d20(void *s) {
    if (!ready(s, 1) && !ready(s, 2)) {
        int32_t v = G(0x683c2c);
        if (!v) v = -0x4b0;
        v += 0x12c;
        G(0x683c2c) = v;
        vc2(s, S_MOOD_FADE, 1, v);
        vc1(s, S_MOOD, 1);
        return;
    }
    if (!ready(s, 2)) {
        vc2(s, S_MOOD_FADE, 2, G(0x683c2c));
        vc1(s, S_MOOD, 2);
    }
}
// 0x447db0 (the default set's start): the set stopped, mood 3 started.
static void THISCALL m_447db0(void *s) {
    vc0(s, S_STOP);
    vc1(s, S_MOOD, 3);
}
// 0x447dd0 (the default set's timer): three phases (0x683c38: 1, 2, 3) of forty ticks each (0x683c30), each with
// its moods and volumes swinging by 0x683c40; the phase's moods are stopped when it ends.
static void THISCALL m_447dd0(void *s) {
    int32_t phase = G(0x683c38);
    int32_t ticks = G(0x683c30) + 1;
    G(0x683c30) = ticks;
    if (phase == 1) {
        if (ticks % 7) goto end;
        vc2(s, S_MOOD_FADE, 0xe, G(0x683c3c));
        vc2(s, S_MOOD_FADE, 0xf, G(0x683c3c));
        vc2(s, S_MOOD_FADE, 0x10, G(0x683c3c));
        vc2(s, S_MOOD_FADE, 0xd, G(0x683c3c));
        G(0x683c3c) += G(0x683c40);
        vc1(s, S_MOOD, 0xe);
        vc1(s, S_MOOD, 2);
        vc1(s, S_MOOD, 1);
        if (G(0x683c3c) >= 0x12c || G(0x683c3c) < -0x384) G(0x683c40) = -G(0x683c40);
        if (G(0x683c30) > 10) vc1(s, S_MOOD, 0xf);
        if (G(0x683c30) > 0x14) vc1(s, S_MOOD, 0x10);
        if (G(0x683c30) > 0x19) vc1(s, S_MOOD, 0xd);
    }
    if (G(0x683c38) == 2) {
        vc1(s, S_MOOD, 0x1b);
        int32_t step = G(0x683c40), v = G(0x683c3c) + step;
        G(0x683c3c) = v;
        if (v >= 0x64 || v < -0x258) G(0x683c40) = -step;
        G(0x683c44) += 10;
        G(0x74daf0) ^= 1;
        if (G(0x74daf0)) vc1(s, S_MOOD, G(0x683c4c));
        else vc1(s, S_MOOD, G(0x683c48));
        int32_t m = G(0x683c50);
        if (m != 0x19) {
            vc1(s, S_MOOD, m);
            m = G(0x683c50);
        }
        if (++G(0x683c48) > 0x14) G(0x683c48) = 0x12;
        if (++G(0x683c4c) > 0x17) G(0x683c4c) = 0x15;
        G(0x683c50) = m + 1;
        if (m + 1 > 0x1a) G(0x683c50) = 0x18;
    }
    if (G(0x683c38) == 3) {
        int32_t step = G(0x683c40), v = G(0x74dae8) + step;
        G(0x74dae8) = v;
        if (v >= 0x64 || v < -0x258) G(0x683c40) = -step;
        vc2(s, S_MOOD_FADE, 8, v);
        static const int8_t moods[6] = {3, 8, 6, 5, 2, 4};
        for (int i = 0; i < 6; i++) vc2(s, S_MOOD_FADE, moods[i], G(0x74dae8));
        if (G(0x683c30) == 5 || G(0x683c30) == 0xf) vc1(s, S_MOOD, 5);
        if (G(0x683c34) > 5) G(0x683c34) = 1;
        else G(0x683c34) += 1;
        int r = (int)(now() % (uint32_t)G(0x683c34));
        if (r == 3 || (r == 8 && G(0x74dae8) >= 0)) r++;
        if (!ready(s, r)) vc1(s, S_MOOD, r);
    }
end:
    if (G(0x683c30) < 0x28) return;
    phase = G(0x683c38);
    if (phase == 1) {
        vc1(s, S_MOOD_STOP, 0xd);
        vc1(s, S_MOOD_STOP, 0xf);
        vc1(s, S_MOOD_STOP, 0x10);
        G(0x683c38) = 2;
        vc2(s, S_B0, 0xe, 0);
        G(0x683c30) = 0;
        return;
    }
    if (phase == 2) {
        for (int m = 0x12; m <= 0x1b; m++) vc1(s, S_MOOD_STOP, m);
        vc2(s, S_B0, 0xe, 1);
        vc1(s, S_MOOD, 3);
        G(0x683c38) = 3;
        G(0x683c30) = 0;
        return;
    }
    if (phase == 3) {
        for (int m = 1; m <= 8; m++) vc1(s, S_MOOD_STOP, m);
        G(0x683c38) = 1;
    }
    G(0x683c30) = 0;
}

// ---- FxWave and source odds and ends ----

// 0x4482a0: the bank's 97 waves built (the C runtime's vector constructor with FxWave's constructor and destructor).
void *THISCALL sound_fx_bank_ctor(void *fx) {
    vec_ctor(fx, WAVE_SIZE, FX_COUNT, F_FXWAVE_CTOR, F_FXWAVE_DTOR);
    return fx;
}
// 0x4482f0 (FxWave's slot 4): +0x38 set to a nonzero value (answering 0), or 10 answered.
static int THISCALL fxwave_set_38(void *w, int v) {
    if (!v) return 0xa;
    F32(w, 0x38) = v;
    return 0;
}
// 0x448350 and 0x448390: the scalar deleting destructors of FxWave and of the ambient sets.
static void *THISCALL fxwave_delete(void *w, int flags) {
    wave_dtor(w);
    if (flags & 1) crt_delete(w);
    return w;
}
static void *THISCALL source_delete(void *s, int flags) {
    source_dtor(s);
    if (flags & 1) crt_delete(s);
    return s;
}

// ---- The recorder: the sound engine's entry points, mocked in the sweep and logged in scenes ----
//
// Each entry point gets a stub (sndrec_stub_N) that pushes its index and goes to sndrec_common, which asks
// sndrec_enter what to do: -1 means go on to the engine through the trampoline; anything else is the number of
// argument bytes to pop on the way back to the caller, with the answer in eax. In shadow mode the stubs are
// installed by hooks_apply as shadow-only hooks (quiet.c's, installed later, chain in front of them); a scene's
// log installs them itself.
enum { K_V, K_S };  // an argument compared by value, or a string by content
struct rec_fn {
    uint32_t addr;
    const char *name;
    uint8_t nargs, pops, this_;  // stack arguments, the bytes the callee pops, whether ecx is `this`
    uint8_t kind[5];
};
enum {
    R_PLAY, R_STOP, R_FADE, R_STOP2, R_VOLUME, R_PLAYING, R_CUE, R_PAN, R_INIT, R_LOAD, R_CHANNEL, R_SRC_CTOR,
    R_SRC_LOAD, R_SRC_STOP, R_SRC_B0, R_MOOD, R_MOOD_STOP, R_MOOD_FADE, R_MOOD_READY, R_SRC_DTOR, R_PRIORITY,
    R_WAVE_DTOR, R_VEC_CTOR, R_FOPEN, R_FCLOSE, R_NEW, R_DELETE, N_REC, R_TIME = N_REC
};
static const struct rec_fn rec_fns[N_REC + 1] = {
    [R_PLAY] = {0x4c6920, "wave play", 0, 0, 1, {0}},
    [R_STOP] = {0x4c64d0, "wave stop", 0, 0, 1, {0}},
    [R_FADE] = {0x4c65e0, "wave fade", 0, 0, 1, {0}},
    [R_STOP2] = {0x4c64f0, "wave slot 0x38", 0, 0, 1, {0}},
    [R_VOLUME] = {0x4c7130, "wave volume", 1, 4, 1, {K_V}},
    [R_PLAYING] = {0x4c6b10, "wave playing", 0, 0, 1, {0}},
    [R_CUE] = {0x4c6ce0, "wave cue", 0, 0, 1, {0}},
    [R_PAN] = {0x4c6ee0, "wave pan", 1, 4, 1, {K_V}},
    [R_INIT] = {0x4c69b0, "wave init", 2, 8, 1, {K_S, K_V}},
    [R_LOAD] = {0x4c6db0, "wave load", 2, 8, 1, {K_S, K_V}},
    [R_CHANNEL] = {0x4c5240, "mixer channel", 2, 8, 1, {K_V, K_V}},
    [R_SRC_CTOR] = {0x4c8460, "source ctor", 0, 0, 1, {0}},
    [R_SRC_LOAD] = {0x4c8530, "source load", 1, 4, 1, {K_S}},
    [R_SRC_STOP] = {0x4c7760, "source stop", 0, 0, 1, {0}},
    [R_SRC_B0] = {0x4c7f70, "source slot 0xb0", 2, 8, 1, {K_V, K_V}},
    [R_MOOD] = {0x4c7a20, "mood start", 1, 4, 1, {K_V}},
    [R_MOOD_STOP] = {0x4c7a80, "mood stop", 1, 4, 1, {K_V}},
    [R_MOOD_FADE] = {0x4c7a50, "mood fade", 2, 8, 1, {K_V, K_V}},
    [R_MOOD_READY] = {0x4c7ab0, "mood ready", 1, 4, 1, {K_V}},
    [R_SRC_DTOR] = {0x4c7670, "source dtor", 0, 0, 1, {0}},
    [R_PRIORITY] = {0x4c66b0, "wave priority", 1, 4, 1, {K_V}},
    [R_WAVE_DTOR] = {0x4c67c0, "wave dtor", 0, 0, 1, {0}},
    [R_VEC_CTOR] = {0x6457c2, "vector ctor", 5, 20, 0, {K_V, K_V, K_V, K_V, K_V}},
    [R_FOPEN] = {0x645646, "fopen", 2, 0, 0, {K_S, K_S}},
    [R_FCLOSE] = {0x645598, "fclose", 1, 0, 0, {K_V}},
    [R_NEW] = {0x64558a, "operator new", 1, 0, 0, {K_V}},
    [R_DELETE] = {0x64557f, "operator delete", 1, 0, 0, {K_V}},
    [R_TIME] = {A_TIME_IAT, "timeGetTime", 0, 0, 0, {0}},
};
static void *rec_tramp[N_REC];
static struct hook_stats rec_stats[N_REC] = {
    {"(sound engine) play"}, {"(sound engine) stop"}, {"(sound engine) fade"}, {"(sound engine) slot 38"},
    {"(sound engine) volume"}, {"(sound engine) playing"}, {"(sound engine) cue"}, {"(sound engine) pan"},
    {"(sound engine) init"}, {"(sound engine) load"}, {"(sound engine) channel"}, {"(sound engine) src ctor"},
    {"(sound engine) src load"}, {"(sound engine) src stop"}, {"(sound engine) src b0"}, {"(sound engine) mood"},
    {"(sound engine) mood stop"}, {"(sound engine) mood fade"}, {"(sound engine) mood ready"},
    {"(sound engine) src dtor"}, {"(sound engine) priority"}, {"(sound engine) wave dtor"},
    {"(sound engine) vec ctor"}, {"(sound engine) fopen"}, {"(sound engine) fclose"}, {"(sound engine) new"},
    {"(sound engine) delete"}};

#define REC_STUB(i) ".globl sndrec_stub_" #i "\nsndrec_stub_" #i ":\n    pushl $" #i "\n    jmp sndrec_common\n"
__asm__(".text\n" REC_STUB(0) REC_STUB(1) REC_STUB(2) REC_STUB(3) REC_STUB(4) REC_STUB(5) REC_STUB(6) REC_STUB(7)
            REC_STUB(8) REC_STUB(9) REC_STUB(10) REC_STUB(11) REC_STUB(12) REC_STUB(13) REC_STUB(14) REC_STUB(15)
                REC_STUB(16) REC_STUB(17) REC_STUB(18) REC_STUB(19) REC_STUB(20) REC_STUB(21) REC_STUB(22)
                    REC_STUB(23) REC_STUB(24) REC_STUB(25) REC_STUB(26)
        "sndrec_common:\n"
        // [esp] index, [esp+4] the caller's return address, [esp+8] the arguments
        "    pushl %edx\n"
        "    pushl %ecx\n"
        "    subl $4, %esp\n"         // the answer
        "    movl %esp, %eax\n"
        "    leal 20(%esp), %edx\n"   // the arguments
        "    pushl %eax\n"            // &answer
        "    pushl %edx\n"            // args
        "    pushl 12(%esp)\n"        // ecx
        "    pushl 24(%esp)\n"        // index
        "    call sndrec_enter\n"
        "    addl $16, %esp\n"
        // [esp] answer, [esp+4] ecx, [esp+8] edx, [esp+12] index, [esp+16] return address
        "    cmpl $-1, %eax\n"
        "    je 1f\n"
        "    movl %eax, %ecx\n"
        "    movl (%esp), %eax\n"
        "    movl 16(%esp), %edx\n"
        "    leal 20(%esp,%ecx), %esp\n"
        "    jmp *%edx\n"
        "1:  addl $4, %esp\n"
        "    popl %ecx\n"
        "    popl %edx\n"
        "    popl %eax\n"
        "    jmp *rec_tramp(,%eax,4)\n");
#define REC_DECL(i) extern char sndrec_stub_##i[];
REC_DECL(0) REC_DECL(1) REC_DECL(2) REC_DECL(3) REC_DECL(4) REC_DECL(5) REC_DECL(6) REC_DECL(7) REC_DECL(8)
REC_DECL(9) REC_DECL(10) REC_DECL(11) REC_DECL(12) REC_DECL(13) REC_DECL(14) REC_DECL(15) REC_DECL(16)
REC_DECL(17) REC_DECL(18) REC_DECL(19) REC_DECL(20) REC_DECL(21) REC_DECL(22) REC_DECL(23) REC_DECL(24)
REC_DECL(25) REC_DECL(26)
static char *const rec_stubs[N_REC] = {
    sndrec_stub_0,  sndrec_stub_1,  sndrec_stub_2,  sndrec_stub_3,  sndrec_stub_4,  sndrec_stub_5,  sndrec_stub_6,
    sndrec_stub_7,  sndrec_stub_8,  sndrec_stub_9,  sndrec_stub_10, sndrec_stub_11, sndrec_stub_12, sndrec_stub_13,
    sndrec_stub_14, sndrec_stub_15, sndrec_stub_16, sndrec_stub_17, sndrec_stub_18, sndrec_stub_19, sndrec_stub_20,
    sndrec_stub_21, sndrec_stub_22, sndrec_stub_23, sndrec_stub_24, sndrec_stub_25, sndrec_stub_26};

// What the recorder does with a call on the recording thread.
static enum { REC_OFF, REC_RECORD, REC_REPLAY, REC_LOG } rec_mode;
static pthread_t rec_thread;
struct rec_entry {
    int fn;
    uint32_t ecx, arg[5], ret;
    char str[2][96];
};
enum { REC_MAX = 1024 };
static struct rec_entry rec_log[REC_MAX];
static int rec_n, rec_cursor, rec_overflow;
static char rec_diff[400];
// The sweep's made-up answers: a generator, the clock, and what operator new hands out.
static uint32_t rec_seed, rec_time;
static void *rec_new;
static struct sound_log *rec_scene_log;
// A scene's call (sound_log_call): the engine's "is it playing" and "is the mood sounding" answered no, and the clock
// held at log_time.
static int log_fixed;
static uint32_t log_time;
static uint32_t log_stable(uint32_t v) {
    return v < 0x10000 || v >= 0xffff0000u || (v >= game_va(0x400000) && v < game_va(0xa00000)) ? v : 0x4ea9;  // off the image: the heap
}

static uint32_t rec_rand(void) {
    rec_seed = rec_seed * 1103515245u + 12345u;
    return rec_seed ^ rec_seed >> 15;
}
static uint32_t rec_answer(int fn) {
    uint32_t r = rec_rand();
    switch (fn) {
    case R_TIME: return rec_time;
    case R_NEW: return (uint32_t)(uintptr_t)rec_new;
    case R_FOPEN: return r & 0x100 ? 0x7e7e00 : 0;
    case R_PLAYING: return r & 0x100 ? r & 0xffff00 : 0;  // nonzero with al clear
    case R_MOOD_READY: return (r & 0xffffff00) | (r >> 9 & 1);  // al 0 or 1 under other bits
    default: return r;
    }
}

static void rec_strcpy(char *to, uint32_t from) {
    if (!from) {
        strcpy(to, "(null)");
        return;
    }
    snprintf(to, 96, "%s", (const char *)(uintptr_t)from);
}
static void rec_describe(char *out, size_t size, int fn, uint32_t ecx, const uint32_t *a, const char (*str)[96]) {
    const struct rec_fn *f = &rec_fns[fn];
    int k = snprintf(out, size, "%s(", f->name);
    if (f->this_ && k < (int)size) k += snprintf(out + k, size - k, "this %#x", ecx);
    for (int i = 0, s = 0; i < f->nargs && k < (int)size; i++) {
        const char *sep = i || f->this_ ? ", " : "";
        if (f->kind[i] == K_S) k += snprintf(out + k, size - k, "%s\"%s\"", sep, str[s++]);
        else k += snprintf(out + k, size - k, "%s%#x", sep, a[i]);
    }
    if (k < (int)size) snprintf(out + k, size - k, ")");
}
static uint32_t fnv(uint32_t h, const void *p, size_t n) {
    for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t *)p)[i]) * 16777619u;
    return h;
}

// The real call, for the log.
static uint32_t rec_call_real(int fn, uint32_t ecx, const uint32_t *a) {
    void *t = rec_tramp[fn];
    const struct rec_fn *f = &rec_fns[fn];
    if (f->this_) {
        switch (f->nargs) {
        case 0: return ((uint32_t(THISCALL *)(uint32_t))t)(ecx);
        case 1: return ((uint32_t(THISCALL *)(uint32_t, uint32_t))t)(ecx, a[0]);
        default: return ((uint32_t(THISCALL *)(uint32_t, uint32_t, uint32_t))t)(ecx, a[0], a[1]);
        }
    }
    if (f->pops) return ((uint32_t(STD *)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))t)(a[0], a[1], a[2], a[3], a[4]);
    if (f->nargs == 1) return ((uint32_t (*)(uint32_t))t)(a[0]);
    return ((uint32_t (*)(uint32_t, uint32_t))t)(a[0], a[1]);
}

int sndrec_enter(int fn, uint32_t ecx, const uint32_t *a, uint32_t *answer);
int (*sound_rec_divert)(int is_new, const uint32_t *args, uint32_t *answer);
int sndrec_enter(int fn, uint32_t ecx, const uint32_t *a, uint32_t *answer) {
    if (rec_mode == REC_OFF && sound_rec_divert && (fn == R_NEW || fn == R_DELETE) &&
        sound_rec_divert(fn == R_NEW, a, answer) == 0)
        return rec_fns[fn].pops;
    if (rec_mode == REC_OFF || !pthread_equal(pthread_self(), rec_thread)) return -1;
    const struct rec_fn *f = &rec_fns[fn];
    if (!f->this_) ecx = 0;
    char str[2][96] = {{0}};
    for (int i = 0, s = 0; i < f->nargs; i++)
        if (f->kind[i] == K_S) rec_strcpy(str[s++], a[i]);
    if (rec_mode == REC_LOG) {
        // The C runtime's allocations are passed by (other code allocates differently between the modes).
        if (fn == R_NEW || fn == R_DELETE) {
            rec_mode = REC_OFF;
            *answer = rec_call_real(fn, ecx, a);
            rec_mode = REC_LOG;
            return f->pops;
        }
        // The real call (but for the questions a scene's call answers itself: nothing playing, no mood sounding),
        // then its arguments and answer hashed. Objects off the game's image (on the heap) count only as there.
        uint32_t r = 0;
        if (!log_fixed || (fn != R_PLAYING && fn != R_MOOD_READY)) {
            rec_mode = REC_OFF;  // the engine's own calls into the others are not logged
            r = rec_call_real(fn, ecx, a);
            rec_mode = REC_LOG;
        }
        struct sound_log *l = rec_scene_log;
        uint32_t h = fnv(l->hash, &fn, 4), obj = log_stable(ecx);
        h = fnv(h, &obj, 4);
        for (int i = 0, s = 0; i < f->nargs; i++) {
            if (f->kind[i] == K_S) h = fnv(h, str[s], strlen(str[s])), s++;
            else {
                uint32_t v = fn == R_FCLOSE ? log_stable(a[i]) : a[i];
                h = fnv(h, &v, 4);
            }
        }
        // Answers that come from the sound card's progress, or are pointers the run made (a file), are left out.
        // A constructor's answer (`this`, on the heap) counts only as there, as objects do.
        if (fn != R_PLAYING && fn != R_MOOD_READY && fn != R_FOPEN) {
            uint32_t v = log_stable(r);
            h = fnv(h, &v, 4);
        }
        l->hash = h;
        l->calls++;
        if (getenv("CHIRON_SOUND_LOG_TRACE")) {
            char d[150];
            rec_describe(d, sizeof d, fn, ecx, a, (const char(*)[96])str);
            fprintf(stderr, "chiron: sound log %u: %s = %#x\n", l->calls, d, r);
        }
        *answer = r;
        return f->pops;
    }
    if (rec_mode == REC_RECORD) {
        uint32_t r = rec_answer(fn);
        if (rec_n < REC_MAX) {
            struct rec_entry *e = &rec_log[rec_n];
            e->fn = fn, e->ecx = ecx, e->ret = r;
            memcpy(e->arg, a, f->nargs * 4u);
            memcpy(e->str, str, sizeof str);
        } else rec_overflow = 1;
        rec_n++;
        *answer = r;
        return f->pops;
    }
    // Replay: this must be the next recorded call.
    int at = rec_cursor++;
    *answer = 0;
    if (rec_overflow || *rec_diff) return f->pops;
    char d[150];
    rec_describe(d, sizeof d, fn, ecx, a, (const char(*)[96])str);
    if (at >= rec_n) {
        snprintf(rec_diff, sizeof rec_diff, "call %d to the sound engine: %s, original made only %d", at + 1, d, rec_n);
        return f->pops;
    }
    const struct rec_entry *e = &rec_log[at];
    int same = e->fn == fn && e->ecx == ecx;
    for (int i = 0; same && i < f->nargs; i++)
        if (f->kind[i] == K_V) same = e->arg[i] == a[i];
    same = same && !memcmp(e->str, str, sizeof str);
    if (!same) {
        char o[150];
        rec_describe(o, sizeof o, e->fn, e->ecx, e->arg, e->str);
        snprintf(rec_diff, sizeof rec_diff, "call %d to the sound engine: %s, original %s", at + 1, d, o);
        return f->pops;
    }
    *answer = e->ret;
    return f->pops;
}

// The clock, while the recorder is on: the import table's slot points here.
static uint32_t(STD *rec_real_time)(void);
static uint32_t STD rec_time_stub(void) {
    uint32_t r;
    if (rec_mode == REC_LOG && pthread_equal(pthread_self(), rec_thread)) return log_time;
    if (sndrec_enter(R_TIME, 0, NULL, &r) < 0) return rec_real_time();
    return r;
}
static void rec_time_swap(int on) {
    uint32_t(STD **slot)(void) = game_at(A_TIME_IAT);
    if (on) {
        rec_real_time = *slot;
        *slot = rec_time_stub;
    } else *slot = rec_real_time;
}

static void rec_begin(uint32_t seed) {
    rec_n = rec_cursor = rec_overflow = 0;
    *rec_diff = 0;
    rec_seed = seed;
    rec_thread = pthread_self();
    rec_time_swap(1);
    rec_mode = REC_RECORD;
}
static void rec_middle(void) {
    rec_cursor = 0;
    rec_mode = REC_REPLAY;
}
static const char *rec_end(void) {
    rec_mode = REC_OFF;
    rec_time_swap(0);
    if (rec_overflow) return NULL;
    if (*rec_diff) return rec_diff;
    if (rec_cursor != rec_n) {
        char o[150];
        const struct rec_entry *e = &rec_log[rec_cursor];
        rec_describe(o, sizeof o, e->fn, e->ecx, e->arg, e->str);
        snprintf(rec_diff, sizeof rec_diff, "made %d calls to the sound engine, original %d (first missing: %s)", rec_cursor,
                 rec_n, o);
        return rec_diff;
    }
    return NULL;
}

// The scene log: the stubs put in place outside shadow mode (hooks_apply has in shadow mode).
static const uint8_t rec_prologue[N_REC][10] = {
    [R_PLAY] = {6, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff},
    [R_STOP] = {8, 0x8b, 0x49, 0x3c, 0xb8, 0x14, 0x00, 0x00, 0x00},
    [R_FADE] = {5, 0x8b, 0x41, 0x38, 0x85, 0xc0},
    [R_STOP2] = {8, 0x8b, 0x49, 0x3c, 0xb8, 0x14, 0x00, 0x00, 0x00},
    [R_VOLUME] = {6, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08},
    [R_PLAYING] = {6, 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x3c},
    [R_CUE] = {5, 0x55, 0x8b, 0xec, 0x51, 0x53},
    [R_PAN] = {6, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08},
    [R_INIT] = {7, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x0c},
    [R_LOAD] = {7, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x0c},
    [R_CHANNEL] = {7, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x08},
    [R_SRC_CTOR] = {5, 0x55, 0x8b, 0xec, 0x6a, 0xff},
    [R_SRC_LOAD] = {9, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x04, 0x01, 0x00, 0x00},
    [R_SRC_STOP] = {5, 0x8b, 0x49, 0x3c, 0x85, 0xc9},
    [R_SRC_B0] = {6, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c},
    [R_MOOD] = {6, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c},
    [R_MOOD_STOP] = {6, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c},
    [R_MOOD_FADE] = {6, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c},
    [R_MOOD_READY] = {6, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c},
    [R_SRC_DTOR] = {5, 0x55, 0x8b, 0xec, 0x6a, 0xff},
    [R_PRIORITY] = {6, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08},
    [R_WAVE_DTOR] = {5, 0x55, 0x8b, 0xec, 0x6a, 0xff},
    [R_VEC_CTOR] = {5, 0x55, 0x8b, 0xec, 0x6a, 0xff},
    [R_FOPEN] = {6, 0x6a, 0x40, 0xff, 0x74, 0x24, 0x0c},
    [R_FCLOSE] = {5, 0x56, 0x8b, 0x74, 0x24, 0x08},
    [R_NEW] = {6, 0x6a, 0x01, 0xff, 0x74, 0x24, 0x08},
    [R_DELETE] = {9, 0xff, 0x74, 0x24, 0x04, 0xe8, 0x6a, 0xf9, 0xff, 0xff},  // ends in a call
};

void sound_log_install(void) {
    for (int i = 0; i < N_REC; i++) {
        if (rec_tramp[i]) continue;
        const uint8_t *p = rec_prologue[i] + 1;
        int n = rec_prologue[i][0];
        uint8_t *at = game_at(rec_fns[i].addr);
        if (at[0] == 0xe9) {
            // Already replaced (the sound engine's hooks, soundeng.c): the log goes in front of the replacement.
            int32_t rel;
            memcpy(&rel, at + 1, 4);
            rec_tramp[i] = at + 5 + rel;
            code_put_rel32(at, 0xe9, (uint32_t)(uintptr_t)rec_stubs[i]);
            continue;
        }
        if (memcmp(at, p, (size_t)n)) {
            fprintf(stderr, "chiron: sound log: %s (0x%x) has unexpected code; not logged\n", rec_fns[i].name, rec_fns[i].addr);
            continue;
        }
        uint8_t *t = code_stub_alloc((size_t)n + 5);
        if (!t) return;
        memcpy(t, p, (size_t)n);
        if (i == R_DELETE) {  // re-aim the call
            int32_t rel;
            memcpy(&rel, p + n - 4, 4);
            code_put_rel32(t + n - 5, 0xe8, game_va(rec_fns[i].addr + (uint32_t)n + (uint32_t)rel));
        }
        code_put_rel32(t + n, 0xe9, game_va(rec_fns[i].addr + (uint32_t)n));
        rec_tramp[i] = t;
        code_put_rel32(at, 0xe9, (uint32_t)(uintptr_t)rec_stubs[i]);
    }
}
void sound_log_start(struct sound_log *log) {
    rec_scene_log = log;
    rec_thread = pthread_self();
    rec_mode = REC_LOG;
}
void sound_log_stop(void) {
    if (rec_mode == REC_LOG) rec_mode = REC_OFF;
}

// A scene's call into the front end by its game address (so the original's code or Chiron's runs, as the mode has
// it), logged with the engine's questions answered no and the clock at `time`. What each call takes:
//   0 wave_it(a)  1 fx_play(a)  2 fx_play_loc(a, b, c)  3 fx_stop(a)  4 fx_fade(a)  5 ambience(a)
//   6 ambience_veh(a)  7 voice_start(a)  8 the tick  9 passover  10 the ambient set's timer  11 fx_engine_pitch(a)
//   12 fx_set_volume(a, b)  13 fx_stop2(a)  14 a base button's sound (line a, b set if it has one)
//   15 the ambient set's slot a (0x12c..0x164)  16 fx_play_name on bank wave a (the bank's first name, flags b)
//   17 the preferences' bits a cleared and b set (effects 0x400, ambience 0x800)
int sound_log_call(struct sound_log *log, int which, int a, int b, int c, uint32_t time) {
    typedef int (*c1)(int);
    typedef int(THISCALL * t1)(void *, int);
    void *fx = game_at(A_FX);
    static uint8_t button[0x10c];
    int r = 0;
    rec_scene_log = log;
    rec_thread = pthread_self();
    log_fixed = 1;
    log_time = time;
    rec_time_swap(1);
    rec_mode = REC_LOG;
    switch (which) {
    case 0: ((c1)game_at(0x4455f0))(a); break;
    case 1: r = ((t1)game_at(0x446a00))(fx, a); break;
    case 2: r = ((int(THISCALL *)(void *, int, int, int))game_at(0x446960))(fx, a, b, c); break;
    case 3: r = ((t1)game_at(0x446a90))(fx, a); break;
    case 4: r = ((t1)game_at(0x446ad0))(fx, a); break;
    case 5: r = ((c1)game_at(0x446b40))(a); break;
    case 6: ((c1)game_at(0x446d10))(a); break;
    case 7: ((c1)game_at(0x4457e0))(a); break;
    case 8: ((void (*)(void))game_at(0x445650))(); break;
    case 9: r = ((int (*)(void))game_at(0x4456a0))(); break;
    case 10: ((void (*)(void))game_at(0x4457c0))(); break;
    case 11: r = ((t1)game_at(0x446b10))(fx, a); break;
    case 12: r = ((int(THISCALL *)(void *, int, int))game_at(0x446af0))(fx, a, b); break;
    case 13: r = ((t1)game_at(0x446ab0))(fx, a); break;
    case 14:
        F32(button, 0x104) = a, F32(button, 0x108) = b;
        ((void (*)(void *))game_at(0x4456b0))(button);
        r = F32(button, 0x104);
        break;
    case 15:
        if (ambset() && a >= 0x12c && a <= 0x164 && !(a & 3)) vc0(ambset(), a);
        break;
    case 16:
        ((void(THISCALL *)(void *, const char *, int))game_at(0x445bb0))(fx_wave(fx, a), game_at(0x683cc8), b);
        break;
    case 17: *game_preferences = (*game_preferences & ~(uint32_t)a) | (uint32_t)b; break;
    }
    rec_mode = REC_OFF;
    rec_time_swap(0);
    log_fixed = 0;
    // What the call left in the front end's words is part of the state too.
    uint32_t h = fnv(2166136261u, game_at(0x683bf0), 0x683c58 - 0x683bf0);
    h = fnv(h, game_at(0x74daa4), 0x74daf4 - 0x74daa4);
    h = fnv(h, game_at(A_FX_ENGINE), 8);
    h = fnv(h, game_at(A_TOOLKIT_AMB), A_TOOLKIT_PASS + 4 - A_TOOLKIT_AMB);
    h = fnv(h, game_at(A_PATH), 0x40);
    log->state = h;
    return r;
}

// ---- Hooks ----

extern struct hook_module sound_module;
typedef void *vptr;
#define SND_TAIL_int(call) return call
#define SND_TAIL_vptr(call) return call
#define SND_TAIL_void(call) \
    do {                    \
        call;               \
        return;             \
    } while (0)
// The game's calls run the original (shadow mode); inside a check or a sweep (Chiron's run) ours, as the checked
// code calls through game addresses and vtables.
#define SND_ENTRY(cc, ret, name, params, args)                  \
    static ret(cc *orig_##name) params;                          \
    static struct hook_stats stats_##name = {#name};             \
    static ret cc shadow_##name params {                         \
        if (hooks_nested) SND_TAIL_##ret(orig_##name args);      \
        if (shadow_bypass()) SND_TAIL_##ret(name args);          \
        stats_##name.calls++;                                    \
        hooks_shadow_tick(&sound_module);                        \
        SND_TAIL_##ret(orig_##name args);                        \
    }
#define CDECL_
#define C_(ret, name, params, args) SND_ENTRY(CDECL_, ret, name, params, args)
#define T_(ret, name, params, args) SND_ENTRY(THISCALL, ret, name, params, args)
#define M_(name) T_(void, name, (void *s), (s))
C_(void, sound_wave_it, (int id), (id))
C_(void, sound_tick, (void), ())
C_(int, sound_passover, (void), ())
C_(void, sound_amb_tick, (void), ())
C_(void, sound_veh_wave, (void *obj), (obj))
C_(void, sound_voice_start, (int faction), (faction))
T_(void, sound_fx_play_name, (void *w, const char *name, int flags), (w, name, flags))
T_(void, sound_fx_init, (void *fx), (fx))
T_(int, sound_fx_play_loc, (void *fx, int id, int x, int y), (fx, id, x, y))
T_(int, sound_fx_play, (void *fx, int id), (fx, id))
T_(int, sound_fx_stop, (void *fx, int id), (fx, id))
T_(int, sound_fx_stop2, (void *fx, int id), (fx, id))
T_(int, sound_fx_fade, (void *fx, int id), (fx, id))
T_(int, sound_fx_set_volume, (void *fx, int id, int v), (fx, id, v))
T_(int, sound_fx_engine_pitch, (void *fx, int pitch), (fx, pitch))
C_(int, sound_ambience, (int id), (id))
C_(void, sound_ambience_veh, (int veh), (veh))
T_(vptr, ambsrc_ctor, (void *s), (s))
T_(vptr, morgan_ctor, (void *s), (s))
T_(vptr, spartan_ctor, (void *s), (s))
T_(vptr, believer_ctor, (void *s), (s))
T_(vptr, gaia_ctor, (void *s), (s))
M_(m_447340) M_(m_447360) M_(m_447470) M_(m_447490) M_(m_4474b0) M_(m_4474e0) M_(m_447510) M_(m_447530)
M_(m_447550) M_(m_447570) M_(m_4476c0) M_(m_4476f0) M_(m_4477b0) M_(m_447880) M_(m_447920) M_(m_447940)
M_(m_447ac0) M_(m_447af0) M_(m_447b30) M_(m_447b60) M_(m_447bc0) M_(m_447c00) M_(m_447c70) M_(m_447cd0)
M_(m_447d20) M_(m_447db0) M_(m_447dd0)
T_(int, m_447840, (void *s), (s))
T_(vptr, sound_fx_bank_ctor, (void *fx), (fx))
T_(int, fxwave_set_38, (void *w, int v), (w, v))
T_(vptr, fxwave_delete, (void *w, int flags), (w, flags))
T_(vptr, source_delete, (void *s, int flags), (s, flags))

#define PUSH_EBP_MOV_EBP_ESP 0x55, 0x8b, 0xec
#define PUSH_ESI_MOV_ESI_ECX 0x56, 0x8b, 0xf1
#define PREFS_LOAD 0xa1, 0x90, 0x64, 0x9a, 0x00  // mov eax, [0x9a6490]
static const struct hook sound_hooks[] = {
    HOOK(0x4455f0, sound_wave_it, PUSH_EBP_MOV_EBP_ESP, PREFS_LOAD),
    HOOK(0x445650, sound_tick, 0xa1, 0xa8, 0xda, 0x74, 0x00),  // mov eax, [0x74daa8]
    HOOK(0x4456a0, sound_passover, 0xb9, 0xd0, 0xd9, 0x74, 0x00),  // mov ecx, 0x74d9d0
    HOOK(0x4456b0, sound_veh_wave, PUSH_EBP_MOV_EBP_ESP, PREFS_LOAD),
    HOOK(0x4457c0, sound_amb_tick, 0x8b, 0x0d, 0xa0, 0xda, 0x74, 0x00),  // mov ecx, [0x74daa0]
    HOOK(0x4457e0, sound_voice_start, PUSH_EBP_MOV_EBP_ESP, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    HOOK(0x445bb0, sound_fx_play_name, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),
    HOOK(0x445cd0, sound_fx_init, 0x53, 0x8b, 0xd9, 0xb8, 0xd8, 0x3a, 0x68, 0x00),  // push ebx; mov ebx, ecx; mov eax, 0x683ad8
    HOOK(0x446960, sound_fx_play_loc, PUSH_EBP_MOV_EBP_ESP, PREFS_LOAD),
    HOOK(0x446a00, sound_fx_play, PUSH_EBP_MOV_EBP_ESP, PREFS_LOAD),
    HOOK(0x446a90, sound_fx_stop, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x446ab0, sound_fx_stop2, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x446ad0, sound_fx_fade, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x446af0, sound_fx_set_volume, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x446b10, sound_fx_engine_pitch, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x81, 0xec, 0x28, 0x00, 0x00),
    HOOK(0x446b40, sound_ambience, PUSH_EBP_MOV_EBP_ESP, PREFS_LOAD),
    HOOK(0x446d10, sound_ambience_veh, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x8b, 0x75, 0x08),
    HOOK_CALL(0x4471f0, ambsrc_ctor, PUSH_ESI_MOV_ESI_ECX, 0xe8, 0x68, 0x12, 0x08, 0x00),
    HOOK_CALL(0x447310, morgan_ctor, PUSH_ESI_MOV_ESI_ECX, 0xe8, 0x48, 0x11, 0x08, 0x00),
    HOOK(0x447340, m_447340, PUSH_ESI_MOV_ESI_ECX, 0x6a, 0x01),
    HOOK(0x447360, m_447360, PUSH_ESI_MOV_ESI_ECX, 0x8a, 0x0d, 0xe8, 0xc5, 0x74, 0x00),
    HOOK(0x447470, m_447470, PUSH_ESI_MOV_ESI_ECX, 0x6a, 0x64),
    HOOK(0x447490, m_447490, PUSH_ESI_MOV_ESI_ECX, 0x6a, 0x64),
    HOOK(0x4474b0, m_4474b0, PUSH_ESI_MOV_ESI_ECX, 0x6a, 0x64),
    HOOK(0x4474e0, m_4474e0, PUSH_ESI_MOV_ESI_ECX, 0x6a, 0x04),
    HOOK(0x447510, m_447510, PUSH_ESI_MOV_ESI_ECX, 0x8b, 0x06),
    HOOK(0x447530, m_447530, PUSH_ESI_MOV_ESI_ECX, 0x8a, 0x46, 0x6c),
    HOOK(0x447550, m_447550, PUSH_ESI_MOV_ESI_ECX, 0x6a, 0x06),
    HOOK(0x447570, m_447570, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),
    HOOK(0x4476c0, m_4476c0, PUSH_ESI_MOV_ESI_ECX, 0x8b, 0x06),
    HOOK(0x4476f0, m_4476f0, PUSH_ESI_MOV_ESI_ECX, 0x8b, 0x0d, 0x14, 0x3c, 0x68, 0x00),
    HOOK(0x4477b0, m_4477b0, PUSH_ESI_MOV_ESI_ECX, 0x6a, 0x64),
    HOOK(0x447840, m_447840, 0x8b, 0x01, 0x6a, 0x0f, 0xff, 0x90, 0x0c, 0x01, 0x00, 0x00),
    HOOK_CALL(0x447850, spartan_ctor, PUSH_ESI_MOV_ESI_ECX, 0xe8, 0x08, 0x0c, 0x08, 0x00),
    HOOK(0x447880, m_447880, PUSH_ESI_MOV_ESI_ECX, 0x6a, 0x65),
    HOOK_CALL(0x4478d0, believer_ctor, PUSH_ESI_MOV_ESI_ECX, 0xe8, 0x88, 0x0b, 0x08, 0x00),
    HOOK(0x447920, m_447920, PUSH_ESI_MOV_ESI_ECX, 0x6a, 0x1a),
    HOOK(0x447940, m_447940, PUSH_ESI_MOV_ESI_ECX, 0x57, 0x8b, 0x4e, 0x74),
    HOOK(0x447ac0, m_447ac0, PUSH_ESI_MOV_ESI_ECX, 0x6a, 0x14),
    HOOK(0x447af0, m_447af0, 0xa0, 0xd4, 0xda, 0x74, 0x00),  // mov al, [0x74dad4]
    HOOK(0x447b30, m_447b30, PUSH_ESI_MOV_ESI_ECX, 0x8b, 0x46, 0x70),
    HOOK(0x447b60, m_447b60, PUSH_ESI_MOV_ESI_ECX, 0x6a, 0x1b),
    HOOK_CALL(0x447b90, gaia_ctor, PUSH_ESI_MOV_ESI_ECX, 0xe8, 0xc8, 0x08, 0x08, 0x00),
    HOOK(0x447bc0, m_447bc0, PUSH_ESI_MOV_ESI_ECX, 0x8b, 0x06),
    HOOK(0x447c00, m_447c00, PUSH_ESI_MOV_ESI_ECX, 0x8b, 0x4e, 0x70),
    HOOK(0x447c70, m_447c70, 0x8b, 0x15, 0x24, 0x3c, 0x68, 0x00),  // mov edx, [0x683c24]
    HOOK(0x447cd0, m_447cd0, PUSH_ESI_MOV_ESI_ECX, 0xc7, 0x05, 0x28, 0x3c, 0x68, 0x00, 0x01, 0x00, 0x00, 0x00),
    HOOK(0x447d20, m_447d20, PUSH_ESI_MOV_ESI_ECX, 0x6a, 0x01),
    HOOK(0x447db0, m_447db0, PUSH_ESI_MOV_ESI_ECX, 0x8b, 0x06),
    HOOK(0x447dd0, m_447dd0, 0xa1, 0x38, 0x3c, 0x68, 0x00),  // mov eax, [0x683c38]
    HOOK(0x4482a0, sound_fx_bank_ctor, 0x56, 0x68, 0xc0, 0x82, 0x44, 0x00),  // push esi; push 0x4482c0
    HOOK(0x4482f0, fxwave_set_38, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x448350, fxwave_delete, PUSH_EBP_MOV_EBP_ESP, PUSH_ESI_MOV_ESI_ECX),
    HOOK(0x448390, source_delete, PUSH_EBP_MOV_EBP_ESP, PUSH_ESI_MOV_ESI_ECX),
    // The recorder's entries on the sound engine (shadow mode only; see above).
#define REC_HOOK(i, addr, ...)                                                                                 \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), sndrec_stub_##i, sndrec_stub_##i, \
     &rec_tramp[i], &rec_stats[i], 1}
    REC_HOOK(0, 0x4c6920, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),  // R_PLAY
    REC_HOOK(1, 0x4c64d0, 0x8b, 0x49, 0x3c, 0xb8, 0x14, 0x00, 0x00, 0x00),  // R_STOP
    REC_HOOK(2, 0x4c65e0, 0x8b, 0x41, 0x38, 0x85, 0xc0),  // R_FADE
    REC_HOOK(3, 0x4c64f0, 0x8b, 0x49, 0x3c, 0xb8, 0x14, 0x00, 0x00, 0x00),  // R_STOP2
    REC_HOOK(4, 0x4c7130, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),  // R_VOLUME
    REC_HOOK(5, 0x4c6b10, 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x3c),  // R_PLAYING
    REC_HOOK(6, 0x4c6ce0, 0x55, 0x8b, 0xec, 0x51, 0x53),  // R_CUE
    REC_HOOK(7, 0x4c6ee0, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // R_PAN
    REC_HOOK(8, 0x4c69b0, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x0c),  // R_INIT
    REC_HOOK(9, 0x4c6db0, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x0c),  // R_LOAD
    REC_HOOK(10, 0x4c5240, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x08),  // R_CHANNEL
    REC_HOOK(11, 0x4c8460, 0x55, 0x8b, 0xec, 0x6a, 0xff),  // R_SRC_CTOR
    REC_HOOK(12, 0x4c8530, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x04, 0x01, 0x00, 0x00),  // R_SRC_LOAD
    REC_HOOK(13, 0x4c7760, 0x8b, 0x49, 0x3c, 0x85, 0xc9),  // R_SRC_STOP
    REC_HOOK(14, 0x4c7f70, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),  // R_SRC_B0
    REC_HOOK(15, 0x4c7a20, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),  // R_MOOD
    REC_HOOK(16, 0x4c7a80, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),  // R_MOOD_STOP
    REC_HOOK(17, 0x4c7a50, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),  // R_MOOD_FADE
    REC_HOOK(18, 0x4c7ab0, 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x3c),  // R_MOOD_READY
    REC_HOOK(19, 0x4c7670, 0x55, 0x8b, 0xec, 0x6a, 0xff),  // R_SRC_DTOR
    REC_HOOK(20, 0x4c66b0, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // R_PRIORITY
    REC_HOOK(21, 0x4c67c0, 0x55, 0x8b, 0xec, 0x6a, 0xff),  // R_WAVE_DTOR
    REC_HOOK(22, 0x6457c2, 0x55, 0x8b, 0xec, 0x6a, 0xff),  // R_VEC_CTOR
    REC_HOOK(23, 0x645646, 0x6a, 0x40, 0xff, 0x74, 0x24, 0x0c),  // R_FOPEN
    REC_HOOK(24, 0x645598, 0x56, 0x8b, 0x74, 0x24, 0x08),  // R_FCLOSE
    REC_HOOK(25, 0x64558a, 0x6a, 0x01, 0xff, 0x74, 0x24, 0x08),  // R_NEW
    {0x64557f, (const uint8_t[]){0xff, 0x74, 0x24, 0x04, 0xe8, 0x6a, 0xf9, 0xff, 0xff}, 9, sndrec_stub_26, sndrec_stub_26, &rec_tramp[26], &rec_stats[26], 1, 1},  // R_DELETE, ends in a call
#undef REC_HOOK
};

// ---- The sweep ----

// Objects the sweep makes up: ambient sets, a base button, a base, and a copy of the bank's first four waves.
enum { SCRATCH_ROW = 0x120 };
static uint8_t scratch[4][SCRATCH_ROW] __attribute__((aligned(16)));
static uint8_t scratch_bank[4 * WAVE_SIZE + 4] __attribute__((aligned(16)));
static uint32_t check_seed;

// What the front end writes (and the sweep sets up).
static void sound_spans(struct hook_writes *w) {
    hooks_writes_add(w, game_at(0x683bf0), 0x683c58 - 0x683bf0);  // the moods' words, ambience ids
    hooks_writes_add(w, game_at(0x749c18), 0x74daf4 - 0x749c18);  // the waves and the front end's own words
    hooks_writes_add(w, game_at(A_TOOLKIT_AMB), A_TOOLKIT_PASS + 4 - A_TOOLKIT_AMB);
    hooks_writes_add(w, game_at(A_PATH), A_BUTTON_SOUNDS + BUTTON_SOUNDS * 4 - A_PATH);
    hooks_writes_add(w, game_at(A_VEH_CALLBACK), 4);
    hooks_writes_add(w, game_at(0x9bc080), 0x94);
    hooks_writes_add(w, game_at(A_VOICE), WAVE_SIZE);
    hooks_writes_add(w, game_at(0x6a7090), WAVE_SIZE);
    hooks_writes_add(w, game_preferences, 4);
    hooks_writes_add(w, scratch, sizeof scratch);
    hooks_writes_add(w, scratch_bank, sizeof scratch_bank);
}

// One check: the original's run recorded, ours replayed against it, memory and (when `ret`) the answers compared.
#define CHECK(stats, ret, want_expr, got_expr, fmt, ...)                                                 \
    do {                                                                                                 \
        struct hook_writes w_ = {0};                                                                     \
        sound_spans(&w_);                                                                                \
        hooks_writes_begin(&w_);                                                                         \
        rec_begin(check_seed);                                                                           \
        hooks_nested++;                                                                                  \
        int want_ = (int)(intptr_t)(want_expr);                                                          \
        hooks_nested--;                                                                                  \
        hooks_writes_middle(&w_);                                                                        \
        rec_middle();                                                                                    \
        int got_ = (int)(intptr_t)(got_expr);                                                            \
        const char *d_ = hooks_writes_end(&w_, (ret) ? got_ : 0, (ret) ? want_ : 0);                     \
        const char *r_ = rec_end();                                                                      \
        if (d_ || r_) hooks_mismatch(&(stats), "(" fmt ") %s", __VA_ARGS__, d_ ? d_ : r_);               \
        check_seed = check_seed * 69069u + 1;                                                            \
    } while (0)

static uint32_t sweep_rand(void) {
    check_seed = check_seed * 1664525u + 1013904223u;
    return check_seed >> 8;
}
static int pick(const int *v, int n) { return v[sweep_rand() % (unsigned)n]; }
#define PICK(...) pick((const int[]){__VA_ARGS__}, sizeof((const int[]){__VA_ARGS__}) / sizeof(int))

static const uint32_t set_vtables[7] = {VT_AMBSRC, VT_GAIA, VT_MORGAN, VT_UNIV, VT_SPARTAN, VT_BELIEVER, VT_DEFAULT};

// An ambient set in scratch row `row`, of the class with vtable `vt`, its fields made up around the values the moods
// test.
static void *make_set(int row, uint32_t vt) {
    uint8_t *s = scratch[row];
    for (int i = 0; i < 0x80; i += 4) F32(s, i) = (int32_t)sweep_rand();
    *(uint32_t *)s = game_va(vt);
    F32(s, 0x58) = PICK(0, 1, 5);
    F32(s, 0x68) = PICK(0x18, 0x19, 3, 0);
    F8(s, 0x6c) = sweep_rand() & 1;
    F8(s, 0x6d) = sweep_rand() & 1;
    F32(s, 0x70) = PICK(-1, 0, 1, 2, 0x64, 0x66, 0x67, 0x68, 0x1f4, 0x1f5, -0x2bc, 0x258, 0x259, 0x4b0, 0x4b1);
    F32(s, 0x74) = PICK(-0x3e8, -0x12c, 0, 0x12c, 0x12d, 0x1f4, 0x1f5, 7);
    F32(s, 0x78) = PICK(0x13, 0x14, 0x16, 0x17);
    F32(s, 0x7c) = PICK(0xf, 0x10, 0x13, 0x14, 0x15, 0x16);
    return s;
}

// The moods' words, made up around their thresholds, and the clock against the last change.
static void make_moods(void) {
    static const uint32_t counters[] = {0x74daac, 0x74dab4, 0x74dab8, 0x74dac0, 0x74dac4, 0x683c08, 0x74dacc,
                                        0x74dad0, 0x683c18, 0x74dad8, 0x74dadc, 0x683c30, 0x683c44};
    for (size_t i = 0; i < sizeof counters / sizeof counters[0]; i++)
        G(counters[i]) = PICK(-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 14, 15, 20, 21, 25, 26, 27, 34, 38, 39, 40, 41);
    static const uint32_t volumes[] = {0x74dab0, 0x74dabc, 0x74dac8, 0x683c3c, 0x74dae8, 0x683c2c, 0x683bfc};
    for (size_t i = 0; i < sizeof volumes / sizeof volumes[0]; i++)
        G(volumes[i]) = PICK(-0x4b0, -0x385, -0x384, -0x259, -0x258, -0x12c, -0x10, 0, 0x63, 0x64, 0x12b, 0x12c, 0x190,
                             0x191, 0x258, 0x259);
    G(0x683bf8) = PICK(4, 5, 6, 7, 8);
    G(0x683c00) = PICK(1, 2, 3, 0x258, 0x259);
    G(0x683c04) = PICK(0, 7, 0x40);
    G(0x683c0c) = PICK(3, 4, 5);
    G(0x683c14) = PICK(0xf, 0x11, 0x12, 0x13, 0x14);
    G(0x683c20) = PICK(0x18, 0x19);
    G(0x683c24) = PICK(5, 7, 9, 10);
    G(0x683c28) = PICK(0, 1);
    G(0x683c34) = PICK(0, 1, 3, 5, 6, 7);
    G(0x683c38) = PICK(0, 1, 2, 3, 4);
    G(0x683c40) = PICK(-0x64, -10, 10, 0x64);
    G(0x683c48) = PICK(0x11, 0x12, 0x14, 0x15);
    G(0x683c4c) = PICK(0x14, 0x15, 0x17, 0x18);
    G(0x683c50) = PICK(0x17, 0x18, 0x19, 0x1a, 0x1b);
    G(0x74daf0) = PICK(0, 1);
    B(0x683c1c) = sweep_rand() & 1;
    B(0x74dad4) = sweep_rand() & 1;
    B(0x74c5e8) = (uint8_t)sweep_rand();
    rec_time = sweep_rand();
    G(0x74d8ec) = (int32_t)(rec_time - (uint32_t)PICK(0, 1, 0x1387, 0x1388, 0x5000));
}

// The methods of the ambient sets, by game address, with ours.
static const struct {
    void(THISCALL **orig)(void *);
    void(THISCALL *ours)(void *);
    struct hook_stats *stats;
} moods[] = {
#define MOOD(n) {&orig_##n, n, &stats_##n}
    MOOD(m_447340), MOOD(m_447360), MOOD(m_447470), MOOD(m_447490), MOOD(m_4474b0), MOOD(m_4474e0), MOOD(m_447510),
    MOOD(m_447530), MOOD(m_447550), MOOD(m_447570), MOOD(m_4476c0), MOOD(m_4476f0), MOOD(m_4477b0), MOOD(m_447880),
    MOOD(m_447920), MOOD(m_447940), MOOD(m_447ac0), MOOD(m_447af0), MOOD(m_447b30), MOOD(m_447b60), MOOD(m_447bc0),
    MOOD(m_447c00), MOOD(m_447c70), MOOD(m_447cd0), MOOD(m_447d20), MOOD(m_447db0), MOOD(m_447dd0),
#undef MOOD
};

static void sweep_moods(void) {
    for (size_t m = 0; m < sizeof moods / sizeof moods[0]; m++)
        for (int k = 0; k < 24; k++) {
            void *s = make_set(0, set_vtables[sweep_rand() % 7]);
            make_moods();
            CHECK(*moods[m].stats, 0, ((*moods[m].orig)(s), 0), (moods[m].ours(s), 0), "set %d", k);
        }
    for (int k = 0; k < 8; k++) {
        void *s = make_set(0, VT_SPARTAN);
        CHECK(stats_m_447840, 1, orig_m_447840(s), m_447840(s), "set %d", k);
    }
    static const struct {
        vptr(THISCALL **orig)(void *);
        vptr(THISCALL *ours)(void *);
        struct hook_stats *stats;
    } ctors[] = {{&orig_ambsrc_ctor, ambsrc_ctor, &stats_ambsrc_ctor},
                 {&orig_morgan_ctor, morgan_ctor, &stats_morgan_ctor},
                 {&orig_spartan_ctor, spartan_ctor, &stats_spartan_ctor},
                 {&orig_believer_ctor, believer_ctor, &stats_believer_ctor},
                 {&orig_gaia_ctor, gaia_ctor, &stats_gaia_ctor}};
    for (size_t c = 0; c < sizeof ctors / sizeof ctors[0]; c++) {
        void *s = make_set(1, VT_DEFAULT);
        CHECK(*ctors[c].stats, 1, (*ctors[c].orig)(s), ctors[c].ours(s), "%d", (int)c);
    }
    // The toolkit's ambience tick, on each class's set or none.
    for (int k = 0; k < 16; k++) {
        *(void **)game_at(A_AMBSET) = k < 2 ? NULL : make_set(0, set_vtables[k % 7]);
        make_moods();
        CHECK(stats_sound_amb_tick, 0, (orig_sound_amb_tick(), 0), (sound_amb_tick(), 0), "%d", k);
    }
}

// The bank's wrappers, on a copy of its first four waves (so the real ones' fields are left alone) and on the bank.
static void sweep_wrappers(void) {
    void *fx = game_at(A_FX);
    for (int k = 0; k < 96; k++) {
        memcpy(scratch_bank, fx, 4 * WAVE_SIZE);
        for (int i = 0; i < 4; i++) {
            F32(scratch_bank + i * WAVE_SIZE, 0x54) = (int32_t)sweep_rand();
            F32(scratch_bank + i * WAVE_SIZE, 0x58) = PICK(0, 0x10, -0x40, 0x7f);
        }
        *game_preferences = (*game_preferences & ~0xc00) | PICK(0, 0x400, 0x800, 0xc00);
        *(void **)game_at(A_AMBSET) = sweep_rand() & 1 ? NULL : make_set(0, set_vtables[sweep_rand() % 7]);
        make_moods();
        int id = PICK(0, 1, 2, 3), x = (int)(sweep_rand() % 80), y = (int)(sweep_rand() % 50);
        int fx_on = *game_preferences & PREFS_FX;
        // With effects on, the answer is the play's, which quiet.c holds in a check (and answers nothing).
        CHECK(stats_sound_fx_play, !fx_on, orig_sound_fx_play(scratch_bank, id), sound_fx_play(scratch_bank, id),
              "%d, prefs %#x", id, *game_preferences);
        CHECK(stats_sound_fx_play_loc, !fx_on, orig_sound_fx_play_loc(scratch_bank, id, x, y),
              sound_fx_play_loc(scratch_bank, id, x, y), "%d, %d, %d", id, x, y);
        CHECK(stats_sound_fx_stop, 1, orig_sound_fx_stop(scratch_bank, id), sound_fx_stop(scratch_bank, id), "%d", id);
        CHECK(stats_sound_fx_stop2, 1, orig_sound_fx_stop2(scratch_bank, id), sound_fx_stop2(scratch_bank, id), "%d", id);
        CHECK(stats_sound_fx_fade, 1, orig_sound_fx_fade(scratch_bank, id), sound_fx_fade(scratch_bank, id), "%d", id);
        int v = PICK(-0x4b0, 0, 0x44c, 7);
        CHECK(stats_sound_fx_set_volume, 1, orig_sound_fx_set_volume(scratch_bank, id, v),
              sound_fx_set_volume(scratch_bank, id, v), "%d, %d", id, v);
        // Bank ids beyond the copy, played as the game plays them.
        int big = PICK(0x10, 0x38, 0x5c, 0x60);
        CHECK(stats_sound_fx_play, !fx_on, orig_sound_fx_play(fx, big), sound_fx_play(fx, big), "%d", big);
        F32(fx, FX_ENGINE_ID) = PICK(-1, 0, 0x1e, 0x60);
        CHECK(stats_sound_fx_engine_pitch, 1, orig_sound_fx_engine_pitch(fx, v), sound_fx_engine_pitch(fx, v), "%d, id %d",
              v, F32(fx, FX_ENGINE_ID));
    }
}

static void sweep_lines(void) {
    for (int k = 0; k < 48; k++) {
        *game_preferences = (*game_preferences & ~0xc00) | PICK(0, 0x400, 0xc00);
        G(A_LINE_ID) = (int32_t)(sweep_rand() % 45);
        int id = PICK(0, 5, 0x19, 0x2c);
        CHECK(stats_sound_wave_it, 0, (orig_sound_wave_it(id), 0), (sound_wave_it(id), 0), "%d", id);
        G(A_RAMP) = PICK(0, 1, 299, 300, 301, -1, -1100, -1001, -1000, 999, 1000, 1001, 1499, -1500, 1200, -1200);
        CHECK(stats_sound_tick, 0, (orig_sound_tick(), 0), (sound_tick(), 0), "ramp %d", G(A_RAMP));
        CHECK(stats_sound_passover, 1, orig_sound_passover(), sound_passover(), "%d", k);
        // A base button: its line, whether it has one, the base's first build item, the ambient set.
        uint8_t *b = scratch[2];
        F32(b, 0x104) = PICK(-1, 0, 5, 0x10, 0x19, 0x25, 0x2b, 0x2c, 0x2d);
        F32(b, 0x108) = PICK(0, 1, 1);
        F32(scratch[3], 0x50) = PICK(-0x47, -0x46, 5);
        *game_current_base = (struct base *)scratch[3];
        *(void **)game_at(A_AMBSET) = sweep_rand() & 1 ? NULL : make_set(0, PICK(VT_GAIA, VT_SPARTAN));
        rec_time = sweep_rand();
        CHECK(stats_sound_veh_wave, 0, (orig_sound_veh_wave(b), 0), (sound_veh_wave(b), 0), "line %d, has %d, time %u",
              F32(b, 0x104), F32(b, 0x108), rec_time);
    }
    CHECK(stats_sound_veh_wave, 0, (orig_sound_veh_wave(NULL), 0), (sound_veh_wave(NULL), 0), "%s", "NULL");
}

static void sweep_ambience(void) {
    for (int k = 0; k < 160; k++) {
        *game_preferences = (*game_preferences & ~0xc00) | PICK(0, 0x800, 0xc00, 0xc00);
        *(void **)game_at(A_AMBSET) = k % 9 == 0 ? NULL : make_set(0, set_vtables[sweep_rand() % 7]);
        make_moods();
        int id = k < 28 ? 0xc8 + k / 2 : PICK(-1, 0, 3, 0x10, 0x1e, 0x60);
        G(A_AMB_ID) = PICK(-1, 3, 0x10, id);
        F32(game_at(A_FX), FX_ENGINE_ID) = PICK(-1, 4);
        CHECK(stats_sound_ambience, 1, orig_sound_ambience(id), sound_ambience(id), "%d, playing %d", id, G(A_AMB_ID));
    }
}

// The selected unit's sound: the first unit given every design that matters (the designs the choice names, each
// chassis and a few past the rules' nine, armed or not, plans 0, 8 and 0xc, native or not), and a chassis speed at,
// under and over the weapon's offense with each triad; orders, the last unit and the preferences made up.
static void sweep_veh(void) {
    if (*game_veh_count < 1) return;
    struct veh *v = &game_vehs[0];
    static const int protos[] = {8, 9, 0xe, 0xf, 0x10, 0x11, 0x12, 0x30};
    int w_zero = -1, w_some = -1;
    for (int i = 0; i < 26 && (w_zero < 0 || w_some < 0); i++) {
        if (!game_weapons[i].offense && w_zero < 0) w_zero = i;
        if (game_weapons[i].offense > 0 && w_some < 0) w_some = i;
    }
    if (w_zero < 0 || w_some < 0) return;
    int faction = v->faction;
    for (int pi = 0; pi < 8; pi++)
        for (int chassis = 0; chassis <= 10; chassis++)
            for (int armed = 0; armed < 2; armed++)
                for (int plan = 0; plan < 3; plan++)
                    for (int native = 0; native < 2; native++)
                        for (int speed = 0; speed < (chassis > 8 ? 3 : 1); speed++) {
                            int proto = protos[pi];
                            struct unit_proto *p = &game_protos[proto];
                            *game_preferences = (*game_preferences & ~0xc00) | PICK(0x800, 0x800, 0x800, 0xc00, 0);
                            v->proto = (int16_t)proto;
                            v->order = (uint8_t)PICK(0, 0, 0, 0, 0, 0, 0, 1);
                            p->plan = (uint8_t)(plan == 0 ? 0 : plan == 1 ? 8 : 0xc);
                            p->chassis = (uint8_t)chassis;
                            p->weapon = (uint8_t)(armed ? w_some : w_zero);
                            game_faction_defs[faction].rule_flags =
                                (game_faction_defs[faction].rule_flags & ~0x80) | (native ? 0x80 : 0);
                            if (chassis > 8) {
                                game_chassis[chassis].speed = (uint8_t)(game_weapons[p->weapon].offense - 1 + speed);
                                game_chassis[chassis].triad = (uint8_t)(sweep_rand() % 4);
                            }
                            G(A_AMB_VEH) = PICK(-1, 0, 5, 0x60, 0x61);
                            CHECK(stats_sound_ambience_veh, 0, (orig_sound_ambience_veh(0), 0), (sound_ambience_veh(0), 0),
                                  "proto %d plan %d chassis %d weapon %d native %d order %d last %d", proto, p->plan,
                                  p->chassis, p->weapon, native, v->order, G(A_AMB_VEH));
                        }
    CHECK(stats_sound_ambience_veh, 0, (orig_sound_ambience_veh(-1), 0), (sound_ambience_veh(-1), 0), "%d", -1);
}

// The faction's ambient set, for each search key (faction 1's, made up), with an old set or none, and with operator
// new failing or not.
static void sweep_voice(void) {
    static const char *const keys[] = {"gaians", "HIVE", "univ", "Morgan", "spartans", "believers", "peace", "pirates"};
    for (int k = 0; k < 48; k++) {
        snprintf(game_faction_defs[1].search_key, sizeof game_faction_defs[1].search_key, "%s", keys[k % 8]);
        *game_preferences = (*game_preferences & ~0xc00) | PICK(0, 0x800, 0xc00);
        *(void **)game_at(A_AMBSET) = sweep_rand() & 1 ? NULL : make_set(1, VT_AMBSRC);
        rec_new = k % 6 == 5 ? NULL : memset(scratch[0], 0xcd, SCRATCH_ROW);
        CHECK(stats_sound_voice_start, 0, (orig_sound_voice_start(1), 0), (sound_voice_start(1), 0), "%s, new %p",
              keys[k % 8], rec_new);
    }
    rec_new = NULL;
}

// The words fx_play_name and fx_init set, made up first so that a store left out shows.
static void scramble_callbacks(void) {
    for (uint32_t a = A_TOOLKIT_AMB; a <= A_TOOLKIT_PASS; a += 4) G(a) = (int32_t)sweep_rand();
    for (int i = 0; i < BUTTON_SOUNDS; i++) G(A_BUTTON_SOUNDS + 4 * i) = (int32_t)sweep_rand();
    for (int i = 0; i < 0x25; i++) G(0x9bc080 + 4 * i) = (int32_t)sweep_rand();
    G(A_VEH_CALLBACK) = (int32_t)sweep_rand();
    F32(game_at(A_FX), FX_ENGINE_ID) = (int32_t)sweep_rand();
}

// Loading effects by name, and the whole bank's start-up.
static void sweep_names(void) {
    static const uint32_t names[] = {0x683cc8, 0x683d0c, 0x683e1c, 0x683cec, 0x683d50};
    for (int k = 0; k < 40; k++) {
        uint32_t name = names[k % 5];
        int flags = PICK(0, 1, 4, 0x80, 0x81, 0x84, 0xc0, 0x85);
        void *w = wave_at(A_FX, PICK(0, 5, 0x40));
        scramble_callbacks();
        CHECK(stats_sound_fx_play_name, 0, (orig_sound_fx_play_name(w, game_at(name), flags), 0),
              (sound_fx_play_name(w, game_at(name), flags), 0), "\"%s\", %#x", (char *)game_at(name), flags);
    }
    for (int k = 0; k < 2; k++) {
        scramble_callbacks();
        CHECK(stats_sound_fx_init, 0, (orig_sound_fx_init(game_at(A_FX)), 0), (sound_fx_init(game_at(A_FX)), 0), "%d", k);
    }
}

static void sweep_waves(void) {
    for (int k = 0; k < 4; k++) {
        void *w = make_set(1, VT_DEFAULT);
        int v = PICK(0, 5, -1);
        CHECK(stats_fxwave_set_38, 1, orig_fxwave_set_38(w, v), fxwave_set_38(w, v), "%d", v);
        int f = PICK(0, 1, 3);
        CHECK(stats_fxwave_delete, 1, orig_fxwave_delete(w, f), fxwave_delete(w, f), "%d", f);
        CHECK(stats_source_delete, 1, orig_source_delete(w, f), source_delete(w, f), "%d", f);
    }
    CHECK(stats_sound_fx_bank_ctor, 1, orig_sound_fx_bank_ctor(scratch[1]), sound_fx_bank_ctor(scratch[1]), "%d", 0);
}

static void sound_sweep(void) {
    if (!*game_map || *game_veh_count < 1 || !*game_preferences) return;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    check_seed = (uint32_t)*game_turn * 2654435761u + 0x50d;
    struct hook_writes outer = {.protect_only = 1};
    hooks_writes_game(&outer);
    hooks_writes_begin(&outer);
    sweep_wrappers();
    sweep_lines();
    sweep_ambience();
    sweep_veh();
    sweep_voice();
    sweep_names();
    sweep_moods();
    sweep_waves();
    hooks_writes_abandon(&outer);
    hooks_sweeping = sweeping;
}

struct hook_module sound_module = {"sound", sound_hooks, HOOK_COUNT(sound_hooks), sound_sweep};
