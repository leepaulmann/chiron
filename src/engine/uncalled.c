// Functions of the game logic's range that the game never calls, or calls only from paths no soak or scene walks,
// checked by a sweep against recorder mocks: module `uncalled` (its sweep chained from netlife's) and `uncalled_mocks`.
//
// - The scenario editor's world builds (scened.c's editor_build_world 0x4e0fd0, editor_build_world_hidden 0x4e10c0
//   and editor_world 0x4e1290). The world they build is not repeatable between runs, so no scene compares them; here
//   world_build and everything else they call (the undo save, the map windows, the map's set-up, the world window) is a
//   recorder, and the editor pane's two slots are recorders through a stand-in vtable.
// - map_shrink (0x592b40, no caller): the map made smaller, each new square copied from the old square at the scaled
//   place. map_init, the seed's random draw, free and the world fix-up (0x5c5a30) are recorders; the new map is a
//   static block both runs get from the mocked map_init.
// - helplist_open (0x590dc0, no caller): the help-link list's chooser (the class is helpers.c's): the Datalinks set up,
//   each item with the id named (a facility past 0x46 turned into a project), the first opened. The Datalinks' calls
//   and the kind table's name functions are recorders.
//
// The game's calls run the original in shadow mode. The sweep runs each function on a protected copy of the game, the
// original (through its trampoline) and Chiron's, with the callees recorded instead of run: the call logs (function,
// `this`, arguments, and for some a word of game state at the call) are compared, as are the game's memory, the map and
// the answers. The mocks are shadow-only hooks listed last in hooks.c, so they chain in front of every other module's
// hook on the same function (and quiet.c's holds); they answer only on the sweep's thread while a run is recorded.
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "shadow.h"

#define UC_THIS __attribute__((thiscall))
#define UNCALLED (&uncalled_module)
extern struct hook_module uncalled_module;
#define U(x) ((uint32_t)(uintptr_t)(x))
#define W32(a) (*(int32_t *)game_at(a))

// A virtual call with three words, by slot.
#define UI_VCALL_(o, slot, a, b, c) \
    ((void(UC_THIS *)(void *, int, int, int))((*(void ***)(o))[(slot) / 4]))((o), (a), (b), (c))

// ---- The recorder ----

struct rcall {
    uint32_t fn, self, n, arg[6], state;
};
enum { RMAX = 64 };
static struct rcall rlog[2][RMAX];
static int rn[2], rover[2], rside = -1;
static pthread_t rthread;
static uintptr_t rstack;  // the sweep's stack pointer at the run, for telling stack arguments

static int rec_on(void) { return rside >= 0 && pthread_equal(pthread_self(), rthread); }

// A word as the log keeps it: an address on the stack only as "on the stack", since the two runs' frames differ.
static uint32_t rnorm(uint32_t v) {
    if (v < rstack + 0x1000 && v > rstack - 0x40000) return 0x57ac0000;
    return v;
}

// Each mocked function may have a word of game state recorded with its calls, and an answer.
struct rspec {
    uint32_t fn;
    uint32_t state_at;  // a game address whose word is recorded at each call, or 0
    uint32_t (*answer)(int side, int index, const uint32_t *arg);
};
static const struct rspec *rspecs;
static int rspec_n;

static uint32_t rec(uint32_t fn, const void *self, int n, const uint32_t *a) {
    int s = rside;
    const struct rspec *sp = NULL;
    for (int i = 0; i < rspec_n; i++)
        if (rspecs[i].fn == fn) sp = &rspecs[i];
    int idx = rn[s];
    if (rn[s] < RMAX) {
        struct rcall *r = &rlog[s][rn[s]++];
        memset(r, 0, sizeof *r);
        r->fn = fn, r->self = rnorm(U(self)), r->n = (uint32_t)n;
        for (int i = 0; i < n; i++) r->arg[i] = rnorm(a[i]);
        if (sp && sp->state_at) r->state = (uint32_t)W32(sp->state_at);
    } else
        rover[s]++;
    return sp && sp->answer ? sp->answer(s, idx, a) : 0;
}

static void rdump(const char *what) {
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < rn[s]; i++) {
            const struct rcall *r = &rlog[s][i];
            fprintf(stderr, "chiron: uncalled %s %s %d: %x this %x (%u) %x %x %x %x state %x\n", what, s ? "ours" : "orig", i,
                    r->fn, r->self, r->n, r->arg[0], r->arg[1], r->arg[2], r->arg[3], r->state);
        }
}

// The mocks, by calling convention and argument count.
#define TR(name) static void *tr_##name
#define MOCK_C0(name, addr) \
    TR(name);               \
    static uint32_t mk_##name(void) { return rec_on() ? rec(addr, NULL, 0, NULL) : ((uint32_t(*)(void))tr_##name)(); }
#define MOCK_C1(name, addr)                                                                                        \
    TR(name);                                                                                                      \
    static uint32_t mk_##name(uint32_t a) {                                                                        \
        return rec_on() ? rec(addr, NULL, 1, (uint32_t[]){a}) : ((uint32_t(*)(uint32_t))tr_##name)(a);             \
    }
#define MOCK_T0(name, addr)                                                                                        \
    TR(name);                                                                                                      \
    static uint32_t UC_THIS mk_##name(void *t) {                                                                   \
        return rec_on() ? rec(addr, t, 0, NULL) : ((uint32_t(UC_THIS *)(void *))tr_##name)(t);                     \
    }
#define MOCK_T1(name, addr)                                                                                        \
    TR(name);                                                                                                      \
    static uint32_t UC_THIS mk_##name(void *t, uint32_t a) {                                                       \
        return rec_on() ? rec(addr, t, 1, (uint32_t[]){a}) : ((uint32_t(UC_THIS *)(void *, uint32_t))tr_##name)(t, a); \
    }

MOCK_C0(undo_save, 0x5abf20)
MOCK_C0(world_build, 0x5c86e0)
MOCK_C1(map_redraw_all, 0x46b190)
MOCK_T1(mapwin_redraw_from, 0x46a550)
MOCK_C0(map_words_init, 0x591040)
MOCK_C1(map_size_set, 0x58ced0)
MOCK_C0(map_shutdown, 0x590e90)
MOCK_C0(map_init, 0x590ed0)
MOCK_T0(path_init, 0x59a220)
MOCK_T0(worldwin_redraw, 0x5d5a70)

MOCK_C0(world_fixup, 0x5c5a30)
TR(random_fn);
static uint32_t mk_random_fn(uint32_t a, uint32_t b) {
    return rec_on() ? rec(0x625810, NULL, 2, (uint32_t[]){a, b}) : ((uint32_t(*)(uint32_t, uint32_t))tr_random_fn)(a, b);
}
MOCK_C1(game_free_fn, 0x644ef2)
MOCK_T0(datalink_init_fn, 0x429300)
MOCK_T1(datalink_show_fn, 0x42bd40)
MOCK_C1(help_menu_index_fn, 0x44cb40)

// The editor pane's slots, through a stand-in vtable put on the pane (0x7b0cb8) for a run.
enum { PANE = 0x7b0cb8 };
static uint32_t UC_THIS pane_show_slot(void *t, uint32_t a) { return rec_on() ? rec(0x7b0004, t, 1, &a) : 0; }
static uint32_t UC_THIS pane_hide_slot(void *t) { return rec_on() ? rec(0x7b0008, t, 0, NULL) : 0; }
static void *pane_vtable[0x80];

// ---- The functions (scened.c) ----

void UC_THIS editor_build_world(void *console);
void UC_THIS editor_build_world_hidden(void *console);
void UC_THIS editor_world(void *console);
SHADOW_PASS_T(UNCALLED, void, editor_build_world, (void *c), (c))
SHADOW_PASS_T(UNCALLED, void, editor_build_world_hidden, (void *c), (c))
SHADOW_PASS_T(UNCALLED, void, editor_world, (void *c), (c))

// 0x592b40: the map made `x` by `y`, when both are smaller than now. The old sizes kept (0x945ad4, 0x945ad8) and the old
// map (0x945ad0); map_init makes the new one, the counters cleared and a new seed drawn; every new square made empty
// (bytes 0x20 0x14 0x0f, then 0 but for bytes 6 and 7, which keep what the block held); then each square of every row (x from the row's parity, by twos) takes the old map's
// square at (old width * x / x, old height * y / y): its byte 1, its words 8 and 0xc and byte 5's top two bits. The old map
// freed and the world fixed up (0x5c5a30).
void map_shrink(int x, int y) {
    W32(0x945ad4) = W32(0x949870), W32(0x945ad8) = W32(0x949874);
    if (x >= W32(0x949870) || y >= W32(0x949874)) return;
    W32(0x945ad0) = W32(0x94a30c);
    W32(0x94a30c) = 0;
    W32(0x949870) = x, W32(0x949874) = y;
    ((void (*)(void))game_at(0x590ed0))();
    W32(0x949880) = 0, W32(0x949890) = 0, W32(0x94987c) = 0;
    W32(0x949878) = ((int (*)(int, int))game_at(0x625810))(0, 0x7fff) + 1;
    uint8_t *m = (uint8_t *)(uintptr_t)W32(0x94a30c);
    for (int i = 0; i < W32(0x949884); i++, m += 0x2c) {
        m[0] = 0x20, m[1] = 0x14, m[2] = 0xf, m[3] = 0, m[4] = 0, m[5] = 0;  // (bytes 6 and 7 left as they were)
        memset(m + 8, 0, 0x24);
    }
    for (int row = 0; row < W32(0x949874); row++)
        for (int col = row & 1; col < W32(0x949870); col += 2) {
            int sx = W32(0x945ad4) * col / W32(0x949870), sy = W32(0x945ad8) * row / W32(0x949874);
            const uint8_t *src = (const uint8_t *)(uintptr_t)W32(0x945ad0) + 0x2c * ((W32(0x945ad4) >> 1) * sy + (sx >> 1));
            uint8_t *dst = (uint8_t *)(uintptr_t)W32(0x94a30c) + 0x2c * (W32(0x68faf0) * row + (col >> 1));
            dst[1] = src[1];
            memcpy(dst + 8, src + 8, 8);
            dst[5] = src[5] & 0xc0;
        }
    if (W32(0x945ad0)) ((void (*)(void *))game_at(0x644ef2))((void *)(uintptr_t)W32(0x945ad0));
    ((void (*)(void))game_at(0x5c5a30))();
}
SHADOW_PASS(UNCALLED, void, map_shrink, (int x, int y), (x, y))

// 0x590dc0, the help-link list's chooser (items of 4 bytes: id, kind, index; count at 0x200): the Datalinks set up
// (0x429300); each item whose id is `id` counted, the first one's place kept, the text buffer emptied, a facility item
// (kind 5) of index 0x46 or more made a project item (kind 10, index - 0x46), and the kind's name function (kind table
// 0x945a60, 8 bytes an entry, the name at 4) given the buffer, the index and 1. With any found, the first one's help
// opened (0x44cb40), the Datalinks shown (0x42bd40) and their slot 0xe4 called with (0, 0x5398e0, 0).
void UC_THIS helplist_open(uint8_t *list, int id) {
    void *dl = game_at(0x703ea0);
    ((void(UC_THIS *)(void *))game_at(0x429300))(dl);
    int found = 0, first = 0;
    for (int i = 0; i < *(int32_t *)(list + 0x200); i++) {
        uint8_t *it = list + 4 * i;
        if (*(int16_t *)it != id) continue;
        if (!found++) first = i;
        *(char *)game_at(0x9b86a0) = 0;
        if (it[2] == 5 && it[3] >= 0x46) it[2] = 10, it[3] = (uint8_t)(it[3] - 0x46);
        void (*name)(char *, int, int) = *(void (**)(char *, int, int))game_at(0x945a60 + 8 * it[2] + 4);
        if (name) name(game_at(0x9b86a0), it[3], 1);
    }
    if (!found) return;
    ((void (*)(int))game_at(0x44cb40))(first);
    ((void(UC_THIS *)(void *, int))game_at(0x42bd40))(dl, 0);
    UI_VCALL_(dl, 0xe4, 0, 0x5398e0, 0);
}
SHADOW_PASS_T(UNCALLED, void, helplist_open, (uint8_t * l, int id), (l, id))

// ---- The checks ----

static uint8_t pool[2][0x100];  // the "this" the sweep passes (the Console's own is not read)

// One run of each side on a protected copy of the game, with the recorders on. Answers whether they agreed.
typedef uint32_t (*run_fn)(int side);
static int check_pair(struct hook_stats *s, const char *what, run_fn run, void (*extra)(struct hook_writes *)) {
    struct hook_writes w = {0};
    hooks_writes_game(&w);
    if (extra) extra(&w);
    uint32_t r[2];
    rthread = pthread_self();
    rn[0] = rn[1] = rover[0] = rover[1] = 0;
    int marker;
    rstack = U(&marker);
    hooks_writes_begin(&w);
    hooks_nested++;
    rside = 0;
    r[0] = run(0);
    rside = -1;
    hooks_nested--;
    hooks_writes_middle(&w);
    rside = 1;
    r[1] = run(1);
    rside = -1;
    s->calls++;
    const char *diff = hooks_writes_end(&w, (int)r[1], (int)r[0]);
    int ok = 0;
    if (diff) hooks_mismatch(s, " (%s) %s", what, diff);
    else if (rn[0] != rn[1] || rover[0] != rover[1] || memcmp(rlog[0], rlog[1], sizeof(struct rcall) * (size_t)rn[0]))
        hooks_mismatch(s, " (%s) the calls differ (%d, original %d)", what, rn[1], rn[0]), rdump(what);
    else
        ok = 1;
    hooks_ui_release();
    return ok;
}

// The world builds: the view's bits 0x40 and 0x80 in each combination, a few squares' ownership bits set.
static const struct rspec world_specs[] = {
    {0x5c86e0, 0x9a64c0, NULL},  // world_build, with the view as it is called
    {0x46b190, 0x9a64c0, NULL},  // map_redraw_all
    {0x46a550, 0x9a64c0, NULL},
    {0x591040, 0x9a64c0, NULL},
    {0x58ced0, 0x9a64c0, NULL},
    {0x590e90, 0x9a64c0, NULL},
    {0x590ed0, 0x9a64c0, NULL},
    {0x59a220, 0x9a64c0, NULL},
    {0x5d5a70, 0x9a64c0, NULL},
    {0x7b0004, 0x9a64c0, NULL},
    {0x7b0008, 0x9a64c0, NULL},
    {0x5abf20, 0x939288, NULL},  // the undo save, with the Console's unit mode as it is called
};
static int world_which;
static uint32_t run_world(int side) {
    void *c = pool[side];
    switch (world_which) {
    case 0: side ? editor_build_world(c) : orig_editor_build_world(c); break;
    case 1: side ? editor_build_world_hidden(c) : orig_editor_build_world_hidden(c); break;
    default: side ? editor_world(c) : orig_editor_world(c); break;
    }
    return 0;
}
static void sweep_world(void) {
    struct hook_stats *stats[3] = {&stats_editor_build_world, &stats_editor_build_world_hidden, &stats_editor_world};
    void **pane = game_at(PANE);
    void *real = *pane;
    memcpy(pane_vtable, real, sizeof pane_vtable);
    pane_vtable[1] = (void *)pane_show_slot, pane_vtable[2] = (void *)pane_hide_slot;
    rspecs = world_specs, rspec_n = (int)(sizeof world_specs / sizeof world_specs[0]);
    int32_t view = W32(0x9a64c0);
    struct map_tile *map = *game_map;
    int area = *game_map_half_width * *game_map_height;
    for (int v = 0; v < 4; v++) {
        // The game's state set on a protected copy: the view's bits, units and bases, and some squares owned.
        struct hook_writes p = {.protect_only = 1};
        hooks_writes_game(&p);
        hooks_writes_add(&p, pane, 4);
        hooks_writes_begin(&p);
        *pane = pane_vtable;
        W32(0x9a64c0) = (view & ~0xc4) | (v & 1 ? 0x40 : 0) | (v & 2 ? 0x80 : 0);
        W32(0x939288) = 1, W32(0x93928c) = 3, W32(0x9392a8) = 7;
        for (int i = v; map && i < area; i += 7) ((int32_t *)&map[i])[2] |= 3;
        for (world_which = 0; world_which < 3; world_which++) {
            char what[32];
            snprintf(what, sizeof what, "view %d", v);
            check_pair(stats[world_which], what, run_world, NULL);
        }
        hooks_writes_abandon(&p);
    }
    *pane = real;
    W32(0x9a64c0) = view;
    rspecs = NULL, rspec_n = 0;
}

// map_shrink: to half and other sizes, and sizes that leave it alone. The new map is a static block.
static uint8_t new_map[0x100000];
static void map_init_effect(void) {
    W32(0x68faf0) = W32(0x949870) / 2;
    W32(0x949884) = W32(0x68faf0) * W32(0x949874);
    W32(0x94a30c) = (int32_t)(uintptr_t)new_map;
}
static uint32_t ans_map_init(int side, int idx, const uint32_t *a) {
    (void)side, (void)idx, (void)a;
    map_init_effect();
    return 0;
}
static uint32_t ans_random(int side, int idx, const uint32_t *a) { (void)side, (void)a; return (uint32_t)(0x1234 + 77 * idx); }
static const struct rspec shrink_specs[] = {
    {0x590ed0, 0x949870, ans_map_init},
    {0x625810, 0x949874, ans_random},
    {0x644ef2, 0x945ad0, NULL},
    {0x5c5a30, 0x949884, NULL},
};
static int shrink_x, shrink_y;
static uint32_t run_shrink(int side) {
    side ? map_shrink(shrink_x, shrink_y) : orig_map_shrink(shrink_x, shrink_y);
    return 0;
}
static void extra_new_map(struct hook_writes *w) { hooks_writes_add(w, new_map, sizeof new_map); }
static void sweep_shrink(void) {
    int ox = W32(0x949870), oy = W32(0x949874);
    if ((size_t)(ox / 2) * oy * 0x2c > sizeof new_map) return;
    rspecs = shrink_specs, rspec_n = (int)(sizeof shrink_specs / sizeof shrink_specs[0]);
    for (size_t i = 0; i < sizeof new_map; i++) new_map[i] = (uint8_t)(i * 37 + *game_turn);
    static const int scale[][2] = {{1, 2}, {2, 3}, {3, 4}, {1, 1}, {5, 4}};
    for (unsigned k = 0; k < sizeof scale / sizeof scale[0]; k++) {
        shrink_x = ox * scale[k][0] / scale[k][1] & ~1, shrink_y = oy * scale[k][0] / scale[k][1];
        if (k == 4) shrink_x = ox - 2;  // narrower but as high: left alone
        char what[32];
        snprintf(what, sizeof what, "%dx%d", shrink_x, shrink_y);
        check_pair(&stats_map_shrink, what, run_shrink, extra_new_map);
    }
    rspecs = NULL, rspec_n = 0;
}

// helplist_open: a scratch list of items with repeated ids (facilities past 0x46 among them), the kind table's name
// functions recorders, the Datalinks' vtable a stand-in whose slot 0xe4 records.
#define FAKE_NAME(k)                                                                                    \
    static void fake_name_##k(char *buf, int index, int c) {                                            \
        if (rec_on()) rec(0xf10 + k, buf, 2, (uint32_t[]){(uint32_t)index, (uint32_t)c});               \
    }
FAKE_NAME(0) FAKE_NAME(1) FAKE_NAME(2) FAKE_NAME(3)
static void (*const fake_names[4])(char *, int, int) = {fake_name_0, fake_name_1, fake_name_2, fake_name_3};
static uint32_t UC_THIS dl_slot_e4(void *t, int a, int b, int c) {
    return rec_on() ? rec(0x7039e4, t, 3, (uint32_t[]){(uint32_t)a, (uint32_t)b, (uint32_t)c}) : 0;
}
static void *dl_vtable[0x60];
static uint8_t help_list[0x204];
static int help_id;
static uint32_t run_help(int side) {
    side ? helplist_open(help_list, help_id) : orig_helplist_open(help_list, help_id);
    return 0;
}
static void extra_help(struct hook_writes *w) { hooks_writes_add(w, help_list, sizeof help_list); }
static void sweep_help(void) {
    static const struct rspec specs[] = {{0, 0, NULL}};
    rspecs = specs, rspec_n = 0;
    void **dl = game_at(0x703ea0);
    void *real = *dl;
    memcpy(dl_vtable, real, sizeof dl_vtable);
    dl_vtable[0xe4 / 4] = (void *)dl_slot_e4;
    struct hook_writes p = {.protect_only = 1};
    hooks_writes_game(&p);
    hooks_writes_begin(&p);
    *dl = dl_vtable;
    // The kind table: kinds 0..11, every third one without a name function.
    for (int k = 0; k < 12; k++) *(void **)game_at(0x945a60 + 8 * k + 4) = k % 3 == 2 ? NULL : (void *)fake_names[k % 4];
    for (int v = 0; v < 6; v++) {
        memset(help_list, 0, sizeof help_list);
        int n = v == 5 ? 0 : 20 + v * 7;
        for (int i = 0; i < n; i++) {
            uint8_t *it = help_list + 4 * i;
            *(int16_t *)it = (int16_t)((i * 5 + v) % 4);
            it[2] = (uint8_t)((i * 7 + v) % 12);
            it[3] = (uint8_t)(i * 13 + v * 31);
            if (i % 4 == 1) it[2] = 5, it[3] = (const uint8_t[]){0x45, 0x46, 0x47, 0, 0xff}[(i / 4 + v) % 5];
        }
        *(int32_t *)(help_list + 0x200) = n;
        for (help_id = -1; help_id < 4; help_id++) {
            char what[32];
            snprintf(what, sizeof what, "list %d, id %d", v, help_id);
            check_pair(&stats_helplist_open, what, run_help, extra_help);
        }
    }
    hooks_writes_abandon(&p);
    *dl = real;
    rspecs = NULL, rspec_n = 0;
}

static void uncalled_sweep(void) {
    if (hooks_checking() || !*game_map) return;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    sweep_world();
    sweep_shrink();
    sweep_help();
    hooks_sweeping = sweeping;
}

static const struct hook uncalled_hooks[] = {
    HOOK_CALL(0x4e0fd0, editor_build_world, 0x56, 0x57, 0xe8, 0x49, 0xaf, 0x0c, 0x00),  // push esi; push edi; call 0x5abf20
    HOOK_CALL(0x4e10c0, editor_build_world_hidden, 0x56, 0xe8, 0x5a, 0xae, 0x0c, 0x00),  // push esi; call 0x5abf20
    HOOK_CALL(0x4e1290, editor_world, 0xe8, 0x8b, 0xac, 0x0c, 0x00),                     // call 0x5abf20
    HOOK(0x592b40, map_shrink, 0x55, 0x8b, 0xec, 0xa1, 0x70, 0x98, 0x94, 0x00),          // push ebp; mov ebp, esp; mov eax, [0x949870]
    HOOK(0x590dc0, helplist_open, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),                   // push ebp; mov ebp, esp; sub esp, 8
};
struct hook_module uncalled_module = {"uncalled", uncalled_hooks, HOOK_COUNT(uncalled_hooks), uncalled_sweep, NULL, -1};

#define MOCK_B(addr, name, ...)                                                                                   \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)mk_##name, (void *)mk_##name, \
     &tr_##name, &(struct hook_stats){"uncalled_mock_" #name}, 1, 0}
// (a function another module hooks: the mock chains in front of that hook, so no bytes are needed)
#define MOCK(addr, name)                                                                                      \
    {addr, NULL, 0, (void *)mk_##name, (void *)mk_##name, &tr_##name, &(struct hook_stats){"uncalled_mock_" #name}, \
     1, 0}
static const struct hook uncalled_mock_hooks[] = {
    MOCK(0x5abf20, undo_save),
    MOCK(0x5c86e0, world_build),
    MOCK(0x46b190, map_redraw_all),
    MOCK(0x46a550, mapwin_redraw_from),
    MOCK(0x591040, map_words_init),
    MOCK(0x58ced0, map_size_set),
    MOCK_B(0x590e90, map_shutdown, 0xa1, 0x0c, 0xa3, 0x94, 0x00),  // mov eax, [0x94a30c]
    MOCK(0x590ed0, map_init),
    MOCK(0x59a220, path_init),
    MOCK(0x5d5a70, worldwin_redraw),
    MOCK(0x5c5a30, world_fixup),
    MOCK(0x625810, random_fn),
    MOCK(0x644ef2, game_free_fn),
    MOCK(0x429300, datalink_init_fn),
    MOCK(0x42bd40, datalink_show_fn),
    MOCK_B(0x44cb40, help_menu_index_fn, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // push ebp; mov ebp, esp; mov eax, [ebp+8]
};
struct hook_module uncalled_mocks_module = {"uncalled_mocks", uncalled_mock_hooks, HOOK_COUNT(uncalled_mock_hooks), NULL,
                                            NULL, -1};
