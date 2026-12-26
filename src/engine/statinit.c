// Static initializers and their atexit handlers: the small functions the C runtime's start-up table (_initterm) runs
// before WinMain, each building one of the game's global objects (or an array of them) and registering a handler that
// takes it apart at exit. The ones here are the run of them in 0x440f00..0x450040 (the sound banks, the Hall of
// Fame's and the trade window's objects, and the wall of CaviarData, Sprite and Texture globals that the Datalinks'
// and the art's model blocks use) and the two at 0x5d7170 and 0x5d71d0 (ten Sprite-like objects at 0x9b37e0 and a
// Sprite at 0x9b3a50, whose handlers keep a guard byte). Reimplemented from terranx.exe 2.0's disassembly.
//
// Each comes in one of four shapes, written below as one line of the table per initializer:
//   SI_ONE(init, handler, object, ctor, dtor)
//     init:    ctor(object) as a thiscall, then atexit(handler); answers atexit's answer.
//     handler: dtor(object) as a thiscall, tail-called; answers the destructor's answer.
//   SI_VEC(init, handler, iterator, array, size, count, ctor, dtor)
//     init:    iterator(array, size, count, ctor, dtor) (the runtime's vector constructor iterator, 0x6457c2, or its
//              variant without the unwind record, 0x645f8e), then atexit(handler).
//     handler: the vector destructor iterator 0x6456e4(array, size, count, dtor).
//   SI_ONE_GUARD and SI_VEC_GUARD: the same, but the handler first tests a bit of a guard byte; if it is set the
//     handler does nothing, else it sets it and goes on. Their early exit answers whatever was in eax at the call with
//     its low byte replaced by the bit, which no caller reads (the runtime's exit walk ignores it) and C cannot
//     reproduce; the sweep compares their answers only on the path that calls the destructor.
// The constructors and destructors themselves belong to other modules (sprite.c, texture.c, model.c, bufobj.c,
// soundeng.c, sound.c, famewin.c) or stay the original's (the trade window's); these functions only call them, by
// the game's addresses, so whichever entry is installed there runs.
//
// Static initializers run inside the game's entry point, after hooks_apply, so these replace the originals for the
// whole run; the handlers run as the game exits. No scene can see either (a constructor writes zeros over zeroed
// memory, a handler runs after the last snap), so they are checked by a sweep against shadow-only mocks: the
// statinit_mocks module puts a recorder in front of every function an initializer or handler calls (the
// constructors and destructors, the three iterators, atexit). While the sweep records, on the sweep's own thread,
// a mock writes down its address, its this pointer and its stack arguments and returns a token instead of running;
// otherwise it passes the call on. Once a game turn the sweep runs every initializer and handler of the table twice,
// the original (through its trampoline) and ours, and compares the two records and answers; a guarded handler is run
// with its bit clear and set, the guard byte compared after each run and put back. The mocks are listed after
// sound_module, since sound.c's real hook on 0x4482a0 must be installed before a shadow-only hook can chain in
// front of it.
#include <pthread.h>
#include <stdint.h>
#include <string.h>

#include "../ui/ui.h"
#include "game.h"

#define STD __attribute__((stdcall))
#define B4(x) (uint8_t)(x), (uint8_t)((x) >> 8), (uint8_t)((x) >> 16), (uint8_t)((x) >> 24)

enum si_kind { K_ONE, K_VEC, K_ONE_GUARD, K_VEC_GUARD };

struct si_entry {
    enum si_kind kind;
    uint32_t init, handler, obj, size, count, ctor, dtor, iter, guard;
    uint8_t bit;
    void *orig_init, *orig_handler;  // the trampolines, for the sweep
    struct hook_stats stats_init, stats_handler;
};

enum {
    VEC_DTOR = 0x6456e4,  // the runtime's vector destructor iterator (array, size, count, dtor), stdcall
};

// ---- Ours ----------------------------------------------------------------------------------------------------------

static int si_init(const struct si_entry *e) {
    if (e->kind == K_ONE || e->kind == K_ONE_GUARD)
        ((void *(UI_THIS *)(void *))game_at(e->ctor))(game_at(e->obj));
    else
        ((uint32_t(STD *)(void *, uint32_t, uint32_t, uint32_t, uint32_t))game_at(e->iter))(
            game_at(e->obj), e->size, e->count, game_va(e->ctor), game_va(e->dtor));
    return game_crt_atexit((void (*)(void))game_at(e->handler));
}

static uint32_t si_handler(const struct si_entry *e) {
    if (e->kind == K_ONE_GUARD || e->kind == K_VEC_GUARD) {
        uint8_t *g = game_at(e->guard);
        if (*g & e->bit) return e->bit;
        *g |= e->bit;
    }
    if (e->kind == K_ONE || e->kind == K_ONE_GUARD) return ((uint32_t(UI_THIS *)(void *))game_at(e->dtor))(game_at(e->obj));
    return ((uint32_t(STD *)(void *, uint32_t, uint32_t, uint32_t))game_at(VEC_DTOR))(game_at(e->obj), e->size, e->count,
                                                                                       game_va(e->dtor));
}

// ---- The table -----------------------------------------------------------------------------------------------------

#define SI_ENTRY(kind_, init_, handler_, obj_, size_, count_, ctor_, dtor_, iter_, guard_, bit_)                          \
    static struct si_entry si_##init_ = {kind_, init_, handler_, obj_, size_, count_, ctor_, dtor_, iter_, guard_, bit_, \
                                         NULL, NULL, {"si_init_" #init_}, {"si_exit_" #init_}};                           \
    static int UI_CDECL si_i_##init_(void) { return si_init(&si_##init_); }                                              \
    static uint32_t UI_CDECL si_h_##init_(void) { return si_handler(&si_##init_); }
#define SI_ONE(init, handler, obj, ctor, dtor) SI_ENTRY(K_ONE, init, handler, obj, 0, 0, ctor, dtor, 0, 0, 0)
#define SI_VEC(init, handler, iter, arr, size, count, ctor, dtor) \
    SI_ENTRY(K_VEC, init, handler, arr, size, count, ctor, dtor, iter, 0, 0)
#define SI_ONE_GUARD(init, handler, obj, ctor, dtor, guard, bit) \
    SI_ENTRY(K_ONE_GUARD, init, handler, obj, 0, 0, ctor, dtor, 0, guard, bit)
#define SI_VEC_GUARD(init, handler, iter, arr, size, count, ctor, dtor, guard, bit) \
    SI_ENTRY(K_VEC_GUARD, init, handler, arr, size, count, ctor, dtor, iter, guard, bit)
#include "statinit_list.h"
#undef SI_ONE
#undef SI_VEC
#undef SI_ONE_GUARD
#undef SI_VEC_GUARD

// The entries, for the sweep.
#define SI_ONE(init, ...) &si_##init,
#define SI_VEC(init, ...) &si_##init,
#define SI_ONE_GUARD(init, ...) &si_##init,
#define SI_VEC_GUARD(init, ...) &si_##init,
static struct si_entry *const si_all[] = {
#include "statinit_list.h"
};
#undef SI_ONE
#undef SI_VEC
#undef SI_ONE_GUARD
#undef SI_VEC_GUARD
#define N_SI ((int)(sizeof(si_all) / sizeof(si_all[0])))

// The hooks: each initializer starts with `mov ecx, object` (one object) or `push dtor` (an array); each handler with
// the same, or a guarded one with `mov cl, [guard]`.
#define SI_HOOK(addr, fn, field, stats, ...) \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)fn, (void *)fn, &field, &stats}
#define SI_ONE(init, handler, obj, ...)                                                                   \
    SI_HOOK(init, si_i_##init, si_##init.orig_init, si_##init.stats_init, 0xb9, B4(obj)),                 \
        SI_HOOK(handler, si_h_##init, si_##init.orig_handler, si_##init.stats_handler, 0xb9, B4(obj)),
#define SI_VEC(init, handler, iter, arr, size, count, ctor, dtor)                                         \
    SI_HOOK(init, si_i_##init, si_##init.orig_init, si_##init.stats_init, 0x68, B4(dtor)),                \
        SI_HOOK(handler, si_h_##init, si_##init.orig_handler, si_##init.stats_handler, 0x68, B4(dtor)),
#define SI_ONE_GUARD(init, handler, obj, ctor, dtor, guard, bit)                                          \
    SI_HOOK(init, si_i_##init, si_##init.orig_init, si_##init.stats_init, 0xb9, B4(obj)),                 \
        SI_HOOK(handler, si_h_##init, si_##init.orig_handler, si_##init.stats_handler, 0x8a, 0x0d, B4(guard)),
#define SI_VEC_GUARD(init, handler, iter, arr, size, count, ctor, dtor, guard, bit)                       \
    SI_HOOK(init, si_i_##init, si_##init.orig_init, si_##init.stats_init, 0x68, B4(dtor)),                \
        SI_HOOK(handler, si_h_##init, si_##init.orig_handler, si_##init.stats_handler, 0x8a, 0x0d, B4(guard)),
static const struct hook statinit_hooks[] = {
#include "statinit_list.h"
};
#undef SI_ONE
#undef SI_VEC
#undef SI_ONE_GUARD
#undef SI_VEC_GUARD

// ---- The mocks -----------------------------------------------------------------------------------------------------

struct rec {
    uint32_t fn, self, arg[5];
};
static struct rec rec_log[16];
static int rec_n, rec_overflow;
static int rec_on;
static pthread_t rec_thread;

static int recording(void) { return rec_on && pthread_equal(pthread_self(), rec_thread); }

static uint32_t rec_add(uint32_t fn, const void *self, int nargs, const uint32_t *args) {
    if (rec_n >= (int)(sizeof(rec_log) / sizeof(rec_log[0]))) {
        rec_overflow = 1;
        return 0;
    }
    struct rec *r = &rec_log[rec_n++];
    memset(r, 0, sizeof(*r));
    r->fn = fn;
    r->self = (uint32_t)(uintptr_t)self;
    for (int i = 0; i < nargs; i++) r->arg[i] = args[i];
    return 0x5a000000u + (uint32_t)rec_n;  // a token for the answer, the same in both runs
}

// A thiscall function without stack arguments (the constructors and destructors).
#define MOCK_THIS(addr)                                                                    \
    static void *mock_tramp_##addr;                                                        \
    static uint32_t UI_THIS mock_##addr(void *self) {                                      \
        if (recording()) return rec_add(addr, self, 0, NULL);                              \
        return ((uint32_t(UI_THIS *)(void *))mock_tramp_##addr)(self);                     \
    }
// The vector constructor iterators (stdcall, five words) and the destructor iterator (four).
#define MOCK_STD5(addr)                                                                                      \
    static void *mock_tramp_##addr;                                                                          \
    static uint32_t STD mock_##addr(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) {            \
        if (recording()) return rec_add(addr, NULL, 5, (const uint32_t[]){a, b, c, d, e});                   \
        return ((uint32_t(STD *)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))mock_tramp_##addr)(a, b, c, d, e); \
    }
#define MOCK_STD4(addr)                                                                                  \
    static void *mock_tramp_##addr;                                                                      \
    static uint32_t STD mock_##addr(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {                    \
        if (recording()) return rec_add(addr, NULL, 4, (const uint32_t[]){a, b, c, d});                  \
        return ((uint32_t(STD *)(uint32_t, uint32_t, uint32_t, uint32_t))mock_tramp_##addr)(a, b, c, d); \
    }
// atexit (cdecl, one word).
#define MOCK_CDECL1(addr)                                                          \
    static void *mock_tramp_##addr;                                                \
    static uint32_t UI_CDECL mock_##addr(uint32_t a) {                             \
        if (recording()) return rec_add(addr, NULL, 1, (const uint32_t[]){a});     \
        return ((uint32_t(UI_CDECL *)(uint32_t))mock_tramp_##addr)(a);             \
    }

#define MOCK_LIST(THIS, STD5, STD4, CDECL1)                                                                     \
    THIS(0x616bc0) THIS(0x616c60) THIS(0x5e37e0) THIS(0x5e3820) THIS(0x4c66e0) THIS(0x4c67c0) THIS(0x619650)   \
    THIS(0x619660) THIS(0x5d7210) THIS(0x5d7410) THIS(0x444fc0) THIS(0x444db0) THIS(0x4482a0) THIS(0x448290)   \
    THIS(0x4c8460) THIS(0x4c7670) THIS(0x44b200) THIS(0x44b100) STD5(0x6457c2) STD5(0x645f8e) STD4(0x6456e4)    \
    CDECL1(0x645398)
MOCK_LIST(MOCK_THIS, MOCK_STD5, MOCK_STD4, MOCK_CDECL1)

// Shadow-only entries; the bytes are the original's, for when the function's own module is skipped.
#define MOCK_HOOK(addr, call, ...)                                                                              \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)mock_##addr,     \
     (void *)mock_##addr, &mock_tramp_##addr, &(struct hook_stats){"statinit_mock_" #addr}, 1, call}
#define PUSH_EBP_SEH 0x55, 0x8b, 0xec, 0x6a, 0xff
static const struct hook statinit_mock_hooks[] = {
    MOCK_HOOK(0x616bc0, 0, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x08),        // CaviarData's constructor
    MOCK_HOOK(0x616c60, 0, 0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x08),        // its close
    MOCK_HOOK(0x5e37e0, 0, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x08),        // Sprite's constructor
    MOCK_HOOK(0x5e3820, 0, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),        // its close
    MOCK_HOOK(0x4c66e0, 0, PUSH_EBP_SEH),                              // the Wave's constructor
    MOCK_HOOK(0x4c67c0, 0, PUSH_EBP_SEH),                              // its destructor
    MOCK_HOOK(0x619650, 0, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x08),        // Texture's constructor
    MOCK_HOOK(0x619660, 0, 0x56, 0x8b, 0xf1, 0x8b, 0x06, 0x85, 0xc0),  // its destructor
    MOCK_HOOK(0x5d7210, 0, 0x6a, 0xff, 0x68, 0x5e, 0x2b, 0x66, 0x00),  // Buffer's constructor
    MOCK_HOOK(0x5d7410, 0, 0x6a, 0xff, 0x68, 0x76, 0x2b, 0x66, 0x00),  // its destructor
    MOCK_HOOK(0x444fc0, 0, PUSH_EBP_SEH),                              // the trade window's constructor
    MOCK_HOOK(0x444db0, 0, PUSH_EBP_SEH),                              // its destructor
    MOCK_HOOK(0x4482a0, 0, 0x56, 0x68, 0xc0, 0x82, 0x44, 0x00),        // the effects bank's constructor
    MOCK_HOOK(0x448290, 0, 0x68, 0xc0, 0x82, 0x44, 0x00),              // its destructor
    MOCK_HOOK(0x4c8460, 0, PUSH_EBP_SEH),                              // the sound source's constructor
    MOCK_HOOK(0x4c7670, 0, PUSH_EBP_SEH),                              // its destructor (through the thunk 0x4483c0)
    MOCK_HOOK(0x44b200, 0, PUSH_EBP_SEH),                              // the Hall of Fame's constructor
    MOCK_HOOK(0x44b100, 0, PUSH_EBP_SEH),                              // its destructor
    MOCK_HOOK(0x6457c2, 0, PUSH_EBP_SEH),                              // the vector constructor iterator
    MOCK_HOOK(0x645f8e, 0, PUSH_EBP_SEH),                              // the same without the unwind record
    MOCK_HOOK(0x6456e4, 0, PUSH_EBP_SEH),                              // the vector destructor iterator
    MOCK_HOOK(0x645398, 1, 0xff, 0x74, 0x24, 0x04, 0xe8, 0x79, 0xff, 0xff, 0xff),  // atexit, ends in a call
};

// ---- The sweep -----------------------------------------------------------------------------------------------------

struct run {
    struct rec log[16];
    int n, overflow;
    uint32_t answer;
    uint8_t guard;
};

// Runs an initializer or handler, the original's (through `orig`) or ours (orig NULL), with the mocks recording.
static void run_one(const struct si_entry *e, int handler, void *orig, int guard_set, struct run *out) {
    uint8_t *g = e->guard ? game_at(e->guard) : NULL;
    uint8_t keep = g ? *g : 0;
    if (g) *g = guard_set ? (uint8_t)(keep | e->bit) : (uint8_t)(keep & ~e->bit);
    rec_n = rec_overflow = 0;
    rec_thread = pthread_self();
    rec_on = 1;
    if (orig)
        out->answer = handler ? ((uint32_t(UI_CDECL *)(void))orig)() : (uint32_t)((int(UI_CDECL *)(void))orig)();
    else
        out->answer = handler ? si_handler(e) : (uint32_t)si_init(e);
    rec_on = 0;
    out->n = rec_n;
    out->overflow = rec_overflow;
    memcpy(out->log, rec_log, sizeof(out->log));
    out->guard = g ? *g : 0;
    if (g) *g = keep;
}

static void check_one(struct si_entry *e, int handler, int guard_set) {
    struct run a, b;
    run_one(e, handler, handler ? e->orig_handler : e->orig_init, guard_set, &a);
    run_one(e, handler, NULL, guard_set, &b);
    struct hook_stats *s = handler ? &e->stats_handler : &e->stats_init;
    // A guarded handler that finds its bit set answers the caller's eax with the bit in its low byte (see the header).
    int early = guard_set && e->guard && handler;
    int same = a.n == b.n && !a.overflow && !b.overflow && a.guard == b.guard &&
               !memcmp(a.log, b.log, sizeof(a.log[0]) * (size_t)a.n) && (early || a.answer == b.answer);
    if (!same)
        hooks_mismatch(s, " (sweep%s): calls %d/%d, answers 0x%x/0x%x, guard 0x%x/0x%x, first call 0x%x/0x%x this 0x%x/0x%x",
                       guard_set ? ", guard set" : "", a.n, b.n, a.answer, b.answer, a.guard, b.guard,
                       a.n ? a.log[0].fn : 0, b.n ? b.log[0].fn : 0, a.n ? a.log[0].self : 0, b.n ? b.log[0].self : 0);
}

static void statinit_sweep(void) {
    for (int i = 0; i < N_SI; i++) {
        struct si_entry *e = si_all[i];
        if (!e->orig_init || !e->orig_handler) continue;  // skipped (CHIRON_SKIP) or not installed
        check_one(e, 0, 0);
        check_one(e, 1, 0);
        if (e->guard) check_one(e, 1, 1);
    }
}

struct hook_module statinit_module = {"statinit", statinit_hooks, UI_HOOK_COUNT(statinit_hooks), statinit_sweep, NULL, -1};
struct hook_module statinit_mocks_module = {"statinit_mocks", statinit_mock_hooks, UI_HOOK_COUNT(statinit_mock_hooks), NULL,
                                            NULL, -1};
