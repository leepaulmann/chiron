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
// - The faction blurb window's build (0x589760) and redraw (0x589560), and the desktop window's open (0x589b60), the
//   front end's (no callers: the start-up's own copies are frontend.c's). The window toolkit's calls, the Popup's and
//   the Buffer's are recorders, the windows scratch objects with stand-in vtables.
// - popmenu_run (0x59d3b0, no caller): a menu Popup (a Popup with a window member) on the stack, started, run by
//   popmenu_exec and taken apart by its inlined destructor. Every member's constructor and destructor is a recorder,
//   with addresses inside the Popup logged by their offset.
// - demo_run (0x524460, no caller: the demo build's closing screen): the screen made over the display, its picture and
//   its two Sprites (plain and lit) for the three buttons' rectangles, the blink timer (handlers helpers.c's), the modal
//   loop, and the chosen button's web page opened (the window hidden, ShellExecuteA). The import slots of ShowWindow and
//   ShellExecuteA are recorders during the check.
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
    uint32_t fn, self, n, arg[10], state, text;
};
enum { RMAX = 64 };
static struct rcall rlog[2][RMAX];
static int rn[2], rover[2], rside = -1;
static pthread_t rthread;
static uintptr_t rstack;  // the sweep's stack pointer at the run, for telling stack arguments
static uint8_t *rpool[2];  // each side's scratch block, whose addresses the log keeps by offset
static size_t rpool_size;

static int rec_on(void) { return rside >= 0 && pthread_equal(pthread_self(), rthread); }

// A word as the log keeps it: an address on the stack only as "on the stack", since the two runs' frames differ, and
// an address in the side's scratch block by its offset.
static uintptr_t rbase[2];  // an object on the stack whose members the log keeps by offset (a Popup), or 0
static uint32_t rnorm(uint32_t v) {
    if (rbase[rside] && v >= rbase[rside] && v < rbase[rside] + 0x8000) return 0x5ac00000 + (v - (uint32_t)rbase[rside]);
    if (v < rstack + 0x1000 && v > rstack - 0x40000) return 0x57ac0000;
    if (rpool[rside] && v >= U(rpool[rside]) && v < U(rpool[rside]) + rpool_size) return 0xb10c0000 + (v - U(rpool[rside]));
    return v;
}

static uint32_t text_hash(const char *t, int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n && t[i]; i++) h = (h ^ (uint8_t)t[i]) * 16777619u;
    return h;
}

// Each mocked function may have a word of game state recorded with its calls, and an answer (which may also act, on
// `this` or the game).
struct rspec {
    uint32_t fn;
    uint32_t state_at;  // a game address whose word is recorded at each call, or 0
    uint32_t (*answer)(int side, int index, void *self, const uint32_t *arg);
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
        r->text = text_hash(game_at(0x9b86a0), 0x100);  // the game's text buffer, which callees often read
    } else
        rover[s]++;
    return sp && sp->answer ? sp->answer(s, idx, (void *)self, a) : 0;
}

static void rdump(const char *what) {
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < rn[s]; i++) {
            const struct rcall *r = &rlog[s][i];
            fprintf(stderr, "chiron: uncalled %s %s %d: %x this %x (%u) %x %x %x %x %x %x state %x text %x\n", what,
                    s ? "ours" : "orig", i, r->fn, r->self, r->n, r->arg[0], r->arg[1], r->arg[2], r->arg[3], r->arg[4],
                    r->arg[5], r->state, r->text);
        }
}

// The mocks, by calling convention (C cdecl, T thiscall, S stdcall) and argument count.
#define TR(name) static void *tr_##name
#define P0 void
#define P1 uint32_t a1
#define P2 P1, uint32_t a2
#define P3 P2, uint32_t a3
#define P4 P3, uint32_t a4
#define P5 P4, uint32_t a5
#define P6 P5, uint32_t a6
#define P7 P6, uint32_t a7
#define P8 P7, uint32_t a8
#define P9 P8, uint32_t a9
#define P10 P9, uint32_t a10
#define A0
#define A1 a1
#define A2 A1, a2
#define A3 A2, a3
#define A4 A3, a4
#define A5 A4, a5
#define A6 A5, a6
#define A7 A6, a7
#define A8 A7, a8
#define A9 A8, a9
#define A10 A9, a10
// (the same with a leading comma, after `this`)
#define PC0
#define PC1 , P1
#define PC2 , P2
#define PC3 , P3
#define PC4 , P4
#define PC5 , P5
#define PC6 , P6
#define PC7 , P7
#define PC8 , P8
#define PC9 , P9
#define PC10 , P10
#define AC0
#define AC1 , A1
#define AC2 , A2
#define AC3 , A3
#define AC4 , A4
#define AC5 , A5
#define AC6 , A6
#define AC7 , A7
#define AC8 , A8
#define AC9 , A9
#define AC10 , A10
#define MOCK_C(name, addr, n)                                                                                \
    TR(name);                                                                                                \
    static uint32_t mk_##name(P##n) {                                                                        \
        uint32_t a_[] = {0 AC##n};                                                                       \
        return rec_on() ? rec(addr, NULL, n, a_ + 1) : ((uint32_t(*)(P##n))tr_##name)(A##n);                 \
    }
#define MOCK_S(name, addr, n)                                                                                \
    TR(name);                                                                                                \
    static uint32_t __attribute__((stdcall)) mk_##name(P##n) {                                               \
        uint32_t a_[] = {0 AC##n};                                                                       \
        return rec_on() ? rec(addr, NULL, n, a_ + 1)                                                         \
                        : ((uint32_t(__attribute__((stdcall)) *)(P##n))tr_##name)(A##n);                     \
    }
#define MOCK_T(name, addr, n)                                                                                \
    TR(name);                                                                                                \
    static uint32_t UC_THIS mk_##name(void *t PC##n) {                                                   \
        uint32_t a_[] = {0 AC##n};                                                                       \
        return rec_on() ? rec(addr, t, n, a_ + 1) : ((uint32_t(UC_THIS *)(void * PC##n))tr_##name)(t AC##n); \
    }
#define MOCK_C0(name, addr) MOCK_C(name, addr, 0)
#define MOCK_C1(name, addr) MOCK_C(name, addr, 1)
#define MOCK_T0(name, addr) MOCK_T(name, addr, 0)
#define MOCK_T1(name, addr) MOCK_T(name, addr, 1)

// A stand-in vtable's slots, which record their calls as 0xf000 + the slot's offset.
#define VSLOT(off, n)                                                                                        \
    static uint32_t UC_THIS vslot_##off(void *t PC##n) {                                                 \
        uint32_t a_[] = {0 AC##n};                                                                       \
        return rec_on() ? rec(0xf000 + off, t, n, a_ + 1) : 0;                                               \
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
MOCK_C(random_fn, 0x625810, 2)
MOCK_C1(game_free_fn, 0x644ef2)
MOCK_T0(datalink_init_fn, 0x429300)
MOCK_T1(datalink_show_fn, 0x42bd40)
MOCK_C1(help_menu_index_fn, 0x44cb40)

MOCK_C(op_new, 0x64558a, 1)
MOCK_T(desk_ctor, 0x5d4cf0, 0)
MOCK_T(win_init, 0x5d4ef0, 9)
MOCK_T(win_init_2, 0x5d50a0, 6)
MOCK_T(win_set_flags, 0x5d5250, 1)
MOCK_T(buf_ctor, 0x5d7210, 0)
MOCK_T(buf_dtor, 0x5d7410, 0)
MOCK_T(buf_load_pcx, 0x5d7de0, 4)
MOCK_T(buf_copy, 0x5d9610, 9)
MOCK_T(pal_set, 0x5fe460, 0)
MOCK_C(flush_all, 0x5fcbb0, 0)
MOCK_T(buf_fill, 0x5e2dd3, 2)
MOCK_T(win_caption, 0x5edf50, 1)
MOCK_T(sprite_draw, 0x5e4b9a, 4)
MOCK_T(pop_start, 0x406380, 6)
MOCK_T(sbox_sprite, 0x6108e0, 3)
MOCK_T(pop_fonts, 0x6046f0, 4)
MOCK_T(pop_pos, 0x601b80, 2)
MOCK_T(pop_width, 0x601b20, 1)
MOCK_T(pop_exec3, 0x602600, 2)
MOCK_T(popup_ctor, 0x4048a0, 0)
MOCK_T(win_member_ctor, 0x5f8800, 0)
MOCK_T(popmenu_exec, 0x59d250, 3)
MOCK_T(win_member_close, 0x5f88a0, 0)
MOCK_T(popup_close, 0x404900, 0)
MOCK_T(scroll_close, 0x605370, 0)
MOCK_T(button_close, 0x607da0, 0)
MOCK_T(button_end, 0x607040, 0)
MOCK_T(win_dtor, 0x5d4dd0, 0)
MOCK_T(basepop_close, 0x600f00, 0)
MOCK_T(m3098_close, 0x5fa870, 0)
MOCK_T(m2358_close, 0x406910, 0)
MOCK_T(m2d70_close, 0x608e10, 0)
MOCK_T(list_close, 0x4066c0, 0)
MOCK_T(sprite_close, 0x5e3820, 0)
MOCK_T(arena_close, 0x5d45b0, 0)

MOCK_T(win_pcx, 0x5d5500, 4)
MOCK_T(sprite_init, 0x5e39a0, 7)
MOCK_T(buf_close, 0x5d7470, 0)
MOCK_T(time_start, 0x616350, 4)
// (the import slots' recorders pass any other thread's call on to what the slot held)
static void *imp_saved[2];
static uint32_t __attribute__((stdcall)) imp_show_window(uint32_t h, uint32_t c) {
    if (!rec_on()) return ((uint32_t(__attribute__((stdcall)) *)(uint32_t, uint32_t))imp_saved[0])(h, c);
    return rec(0x669320, NULL, 2, (uint32_t[]){h, c});
}
static uint32_t __attribute__((stdcall)) imp_shell_execute(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f) {
    if (!rec_on())
        return ((uint32_t(__attribute__((stdcall)) *)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))imp_saved[1])(
            a, b, c, d, e, f);
    return rec(0x669268, NULL, 6, (uint32_t[]){a, b, c, d, e, f});
}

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

typedef uint32_t(UC_THIS *t0_fn)(void *);
static uint32_t t0(uint32_t addr, void *o) { return ((t0_fn)game_at(addr))(o); }
#define VCALL0(o, slot) ((void(UC_THIS *)(void *))((*(void ***)(o))[(slot) / 4]))(o)
#define VCALL1(o, slot, a) ((void(UC_THIS *)(void *, int))((*(void ***)(o))[(slot) / 4]))((o), (a))
#define P32(p, off) (*(int32_t *)((uint8_t *)(p) + (off)))

// 0x589560: the faction blurb window's redraw (the faction at 0xa34, the kind at 0xa38): its Buffer filled over the
// client rectangle (0x474) with the colour 0x78d690, the faction's name as the caption, the text buffer given the blurb's
// label (0x68f594 for kind 1, else 0x68f5a0), the faction's portrait drawn into the Buffer, the Popup (0xa3c) started from
// the faction's file with that label (flags 0x400, the window as its parent) and, for kind 1, again with 0x68f5a8 (flags
// 0x80); the portrait set in the Popup's sprite box (and its icon, when the box is not empty); the caption again; the
// Popup's fonts, its place (0xa2, 2), its width (the window's width 0xa1c less 0xa9, read before the starts) and its run;
// the window's slot 0xfc.
void UC_THIS blurb_redraw(uint8_t *w) {
    int32_t rect[4];
    memcpy(rect, w + 0x474, sizeof rect);
    ((void(UC_THIS *)(void *, void *, int))game_at(0x5e2dd3))(w + 0x444, rect, 0x78d690);
    int f = P32(w, 0xa34);
    ((void(UC_THIS *)(void *, void *))game_at(0x5edf50))(w, game_at(0x946dd4 + 0x59c * f));
    char *sb = game_at(0x9b86a0);
    sb[0] = 0;
    strcat(sb, game_at(P32(w, 0xa38) ? 0x68f594 : 0x68f5a0));
    uint8_t *sprite = *(uint8_t **)game_at(0x6846d8 + 4 * P32(w, 0xa34));
    ((void(UC_THIS *)(void *, void *, int, int, int))game_at(0x5e4b9a))(sprite, w ? w + 0x444 : NULL, sprite[8], 0, 2);
    int width = P32(w, 0xa1c) - 0xa9;
    uint8_t *pop = w + 0xa3c;
    typedef void(UC_THIS * start_fn)(void *, void *, char *, int, int, int, void *);
    ((start_fn)game_at(0x406380))(pop, game_at(0x946a54 + 0x59c * P32(w, 0xa34)), sb, -1, 0, 0x400, w);
    if (P32(w, 0xa38)) {
        sb[0] = 0;
        strcat(sb, game_at(0x68f5a8));
        ((start_fn)game_at(0x406380))(pop, game_at(0x946a54 + 0x59c * P32(w, 0xa34)), sb, -1, 0, 0x80, w);
    }
    int32_t portrait = *(int32_t *)game_at(0x6846d8 + 4 * P32(w, 0xa34));
    P32(pop, 0x2144) = P32(pop, 0x2274) ? 0 : portrait;
    ((void(UC_THIS *)(void *, int, int, int))game_at(0x6108e0))(pop + 0x2240, portrait, 0, 0);
    ((void(UC_THIS *)(void *, void *))game_at(0x5edf50))(w, game_at(0x946dd4 + 0x59c * P32(w, 0xa34)));
    ((void(UC_THIS *)(void *, int, int, int, int))game_at(0x6046f0))(pop, W32(0x9457ec), W32(0x945764), W32(0x945768), 0);
    ((void(UC_THIS *)(void *, int, int))game_at(0x601b80))(pop, 0xa2, 2);
    ((void(UC_THIS *)(void *, int))game_at(0x601b20))(pop, width);
    ((void(UC_THIS *)(void *, int, int))game_at(0x602600))(pop, 0, 0);
    VCALL0(w, 0xfc);
}
SHADOW_PASS_T(UNCALLED, void, blurb_redraw, (uint8_t * w), (w))

// 0x589760: the blurb window built for faction `f` and kind `kind`: a Buffer on the stack made and unmade around it
// (unused); the faction, the kind and the window's place and size (5, 0x2d, 0x226 by 0x12c, or 0x2c0 by 0x180 when the
// screen is 1000 or more wide, 0x939e5c), its rectangle at 0xa24, the window made (0x5d50a0, caption 0x68f5b4, style
// 0x1400000, the desktop as its parent), its flags 9 and its slot 4 with 0.
void UC_THIS blurb_build(uint8_t *w, int f, int kind) {
    uint8_t buf[0x588];
    t0(0x5d7210, buf);
    P32(w, 0xa34) = f, P32(w, 0xa38) = kind;
    P32(w, 0xa14) = 5, P32(w, 0xa18) = 0x2d, P32(w, 0xa1c) = 0x226, P32(w, 0xa20) = 0x12c;
    if (W32(0x939e5c) >= 1000) P32(w, 0xa1c) = 0x2c0, P32(w, 0xa20) = 0x180;
    int32_t *r = (int32_t *)(w + 0xa24);
    r[0] = 5, r[1] = 0x2d, r[2] = P32(w, 0xa1c) + 5, r[3] = P32(w, 0xa20) + 0x2d;
    ((void(UC_THIS *)(void *, void *, void *, int, int, int, int))game_at(0x5d50a0))(w, r, game_at(0x68f5b4), 0x1400000,
                                                                                     W32(0x945824), 0, 0);
    ((void(UC_THIS *)(void *, int))game_at(0x5d5250))(w, 9);
    VCALL1(w, 4, 0);
    t0(0x5d7410, buf);
}
SHADOW_PASS_T(UNCALLED, void, blurb_build, (uint8_t * w, int f, int kind), (w, f, kind))

// 0x589b60: the desktop window (0x945824) opened with the picture `pcx`. Without one, it is made (new 0xa14 bytes, its
// constructor) and set up over the screen (0x9b7b1c by 0x9b7b20, style 0x400000); with no memory the answer is 4, and
// when the set-up fails the focus word 0x9b8dd0 takes 0x9156b0's virtual base, the window is deleted (its slot 0 with 1)
// and the set-up's answer returned. Then: its flags 0; a Buffer on the stack loads the picture (0, 10, 0xec) and is
// copied into the window's Buffer (the picture's size, the window's), and the window's slot 0xfc; the Buffer unmade, the
// palette set (0x94c590), the window's slot 4 with 0, the pending draws flushed, and the focus word given the desktop.
// Answers 0.
int desktop_open(const char *pcx) {
    if (!W32(0x945824)) {
        void *o = ((void *(*)(int))game_at(0x64558a))(0xa14);
        void *d = o ? (void *)(uintptr_t)t0(0x5d4cf0, o) : NULL;
        W32(0x945824) = (int32_t)(uintptr_t)d;
        if (!d) return 4;
        typedef int(UC_THIS * init_fn)(void *, int, int, int, int, int, int, int, int, int);
        int r = ((init_fn)game_at(0x5d4ef0))(d, 0, 0, W32(0x9b7b1c), W32(0x9b7b20), 0, 0x400000, 0, 0, 0);
        if (r) {
            W32(0x9b8dd0) = 0x9156b0 + *(int32_t *)(uintptr_t)(W32(0x9156b0) + 4);
            void *cur = (void *)(uintptr_t)W32(0x945824);
            if (cur) {
                VCALL1(cur, 0, 1);
                W32(0x945824) = 0;
            }
            return r;
        }
    }
    ((void(UC_THIS *)(void *, int))game_at(0x5d5250))((void *)(uintptr_t)W32(0x945824), 0);
    uint8_t buf[0x58c];
    t0(0x5d7210, buf);
    if (W32(0x945824)) {
        ((void(UC_THIS *)(void *, const char *, int, int, int))game_at(0x5d7de0))(buf, pcx, 0, 0xa, 0xec);
        uint8_t *d = (uint8_t *)(uintptr_t)W32(0x945824);
        typedef void(UC_THIS * copy_fn)(void *, void *, int, int, int, int, int, int, int, int);
        ((copy_fn)game_at(0x5d9610))(buf, d ? d + 0x444 : NULL, 0, 0, P32(buf, 0x80), -P32(buf, 0x84), 0, 0, P32(d, 0x4c4),
                                     -P32(d, 0x4c8));
        VCALL0((void *)(uintptr_t)W32(0x945824), 0xfc);
    }
    t0(0x5d7410, buf);
    t0(0x5fe460, game_at(0x94c590));
    VCALL1((void *)(uintptr_t)W32(0x945824), 4, 0);
    ((void (*)(void))game_at(0x5fcbb0))();
    W32(0x9b8dd0) = W32(0x945824);
    return 0;
}
SHADOW_PASS(UNCALLED, int, desktop_open, (const char *pcx), (pcx))

// The Popup's destructor as popmenu_run inlines it (commlink.c's pop_end): the vtables stored before each member's close,
// the members in the destructor's order.
static void pop_vtables(uint8_t *o, uint32_t win, uint32_t buf) { P32(o, 0) = (int32_t)game_va(win), P32(o, 0x444) = (int32_t)game_va(buf); }
static void pop_button_end(uint8_t *m) {
    pop_vtables(m, 0x669754, 0x66974c);
    t0(0x607da0, m);
    t0(0x607040, m);
}
static void pop_list_end(uint8_t *m) {
    t0(0x4066c0, m);
    P32(m, 0) = (int32_t)game_va(0x6693ac);
    W32(0x9b3374) = P32(m, 4);
}
static void pop_end(uint8_t *pop) {
    pop_vtables(pop, 0x6695c8, 0x6695c0);
    t0(0x404900, pop);
    pop_vtables(pop + 0x3230, 0x669d58, 0x669d50);
    t0(0x605370, pop + 0x3230);
    pop_button_end(pop + 0x4828);
    pop_button_end(pop + 0x3cdc);
    t0(0x5d4dd0, pop + 0x3230);
    pop_vtables(pop, 0x6698d4, 0x6698cc);
    t0(0x600f00, pop);
    t0(0x5fa870, pop + 0x3098);
    t0(0x406910, pop + 0x2358);
    t0(0x608e10, pop + 0x2d70);
    t0(0x5d4dd0, pop + 0x2358);
    pop_list_end(pop + 0x21a8);
    pop_list_end(pop + 0x2178);
    t0(0x5e3820, pop + 0x2118);
    pop_button_end(pop + 0x15a8);
    pop_button_end(pop + 0xa5c);
    t0(0x5d45b0, pop + 0xa28);
    t0(0x5d4dd0, pop);
}

// 0x59d3b0: a menu Popup (the Popup with a window member at 0x537c, vtables 0x66a8a8/0x66a8a0 and 0x66a738/0x66a730) made
// on the stack, started from `file` and `label` (-1, 0, 0, 0), run by popmenu_exec with (a, b, c), its window member
// closed and the Popup taken apart. Answers popmenu_exec's answer.
int popmenu_run(const char *file, const char *label, int a, int b, int c) {
    uint8_t pop[0x62c8] __attribute__((aligned(16)));
    t0(0x4048a0, pop);
    t0(0x5f8800, pop + 0x537c);
    pop_vtables(pop, 0x66a8a8, 0x66a8a0);
    pop_vtables(pop + 0x537c, 0x66a738, 0x66a730);
    ((void(UC_THIS *)(void *, const char *, const char *, int, int, int, int))game_at(0x406380))(pop, file, label, -1, 0, 0, 0);
    int r = ((int(UC_THIS *)(void *, int, int, int))game_at(0x59d250))(pop, a, b, c);
    t0(0x5f88a0, pop + 0x537c);
    pop_end(pop);
    return r;
}
SHADOW_PASS(UNCALLED, int, popmenu_run, (const char *f, const char *l, int a, int b, int c), (f, l, a, b, c))

// 0x524460: the demo build's closing screen. A Buffer on the stack made; the window set up over the display (0x9b7b1c by
// 0x9b7b20) and given its picture (0x68b5cc when the display is not 800 wide, else 0x68b5e0); the three buttons'
// rectangles (0xa44, 0xa54, 0xa64) and the fourth spot's (0x939ff8) for that layout, and the lit picture (0x68b5f4 or
// 0x68b60c) loaded into the Buffer; the plain Sprite (0xa74) cut from the window's Buffer and the lit one (0xaa0) from the
// stack Buffer, both over the first button's rectangle with the transparent colour 0x696d14; the Buffer closed; the blink
// timer (0xa1c: 0x524340 with the window, 600 ms, 5) started; the choice (0xa14) and the blink (0xa18) cleared and the
// modal loop run (slot 0xe4). Choice 1, 2 or 3 hides the main window and opens its web page. Answers whether a button was
// chosen, the Buffer unmade.
int UC_THIS demo_run(uint8_t *w) {
    uint8_t buf[0x588];
    t0(0x5d7210, buf);
    int wide = W32(0x9b7b1c) != 800;
    typedef int(UC_THIS * init_fn)(void *, int, int, int, int, int, int, int, int, int);
    ((init_fn)game_at(0x5d4ef0))(w, 0, 0, W32(0x9b7b1c), W32(0x9b7b20), 0, 0, 0, 0, 0);
    typedef void(UC_THIS * pcx_fn)(void *, void *, int, int, int);
    ((pcx_fn)game_at(0x5d5500))(w, game_at(wide ? 0x68b5cc : 0x68b5e0), 0, 0xa, 0xec);
    static const int32_t rects[2][12] = {
        {0x21, 0x1e1, 0x135, 0x210, 0x23a, 0x1ff, 0x2ae, 0x228, 0x14a, 0x182, 0x1d6, 0x22a},
        {0x2b, 0x268, 0x18b, 0x2a3, 0x2da, 0x28e, 0x36e, 0x2c2, 0x1a7, 0x1ef, 0x259, 0x2c5},
    };
    static const int32_t spot[2][4] = {{0x1c5, 0x23a, 0x262, 0x24e}, {0x243, 0x2da, 0x30c, 0x2f1}};
    memcpy(w + 0xa44, rects[wide], sizeof rects[wide]);
    memcpy(game_at(0x939ff8), spot[wide], sizeof spot[wide]);
    ((pcx_fn)game_at(0x5d7de0))(buf, game_at(wide ? 0x68b5f4 : 0x68b60c), 0, 0xa, 0xec);
    typedef void(UC_THIS * sprite_fn)(void *, void *, int, int, int, int, int, int);
    int key = *(uint8_t *)game_at(0x696d14);
    ((sprite_fn)game_at(0x5e39a0))(w + 0xa74, w ? w + 0x444 : NULL, key, P32(w, 0xa44), P32(w, 0xa48),
                                   P32(w, 0xa4c) - P32(w, 0xa44), P32(w, 0xa50) - P32(w, 0xa48), 0);
    key = *(uint8_t *)game_at(0x696d14);
    ((sprite_fn)game_at(0x5e39a0))(w + 0xaa0, buf, key, P32(w, 0xa44), P32(w, 0xa48), P32(w, 0xa4c) - P32(w, 0xa44),
                                   P32(w, 0xa50) - P32(w, 0xa48), 0);
    t0(0x5d7470, buf);
    ((void(UC_THIS *)(void *, void *, void *, int, int))game_at(0x616350))(w + 0xa1c, game_at(0x524340), w, 600, 5);
    P32(w, 0xa14) = 0, P32(w, 0xa18) = 0;
    ((void(UC_THIS *)(void *, int, int, int))((*(void ***)w)[0xe4 / 4]))(w, 0, 0, 0);
    static const uint32_t pages[3][2] = {{0x68b66c, 0x68b620}, {0x68b6b4, 0x68b674}, {0x68b6dc, 0x68b6bc}};
    int choice = P32(w, 0xa14);
    if (choice >= 1 && choice <= 3) {
        (*(int(__attribute__((stdcall)) **)(int, int))game_at(0x669320))(W32(0x9b7b28), 0);
        (*(int(__attribute__((stdcall)) **)(int, void *, void *, int, int, int))game_at(0x669268))(
            0, game_at(pages[choice - 1][0]), game_at(pages[choice - 1][1]), 0, 0, 1);
    }
    int r = P32(w, 0xa14) != 0;
    t0(0x5d7410, buf);
    return r;
}
SHADOW_PASS_T(UNCALLED, int, demo_run, (uint8_t * w), (w))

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
    rbase[0] = rbase[1] = 0;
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
static uint32_t ans_map_init(int side, int idx, void *self, const uint32_t *a) {
    (void)side, (void)idx, (void)self, (void)a;
    map_init_effect();
    return 0;
}
static uint32_t ans_random(int side, int idx, void *self, const uint32_t *a) { (void)side, (void)self, (void)a; return (uint32_t)(0x1234 + 77 * idx); }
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

// The window checks' scratch objects, shared by both runs (and so put back between them), with a stand-in vtable whose
// slots 0, 4 and 0xfc record.
VSLOT(0x0, 1)
VSLOT(0x4, 1)
VSLOT(0xfc, 0)
static void *win_vtable[0x60];
static uint8_t win_obj[0x3000] __attribute__((aligned(16)));
static void win_obj_make(uint32_t seed) {
    for (size_t i = 0; i < sizeof win_obj; i++) win_obj[i] = (uint8_t)(i * 13 + seed);
    for (int i = 0; i < 0x60; i++) win_vtable[i] = NULL;
    win_vtable[0] = (void *)vslot_0x0, win_vtable[1] = (void *)vslot_0x4, win_vtable[0xfc / 4] = (void *)vslot_0xfc;
    *(void ***)win_obj = win_vtable;
}
static void extra_win_obj(struct hook_writes *w) { hooks_writes_add(w, win_obj, sizeof win_obj); }
// A Buffer or Popup made on the stack by a recorded constructor gets a pattern, so that what is read of it is the same
// in both runs; a Popup's place is where the log's offsets count from.
static uint32_t ans_fill_buffer(int side, int idx, void *self, const uint32_t *a) {
    (void)side, (void)idx, (void)a;
    for (int i = 0; i < 0x588; i++) ((uint8_t *)self)[i] = (uint8_t)(i * 7 + 3);
    return U(self);
}
static uint32_t ans_fill_popup(int side, int idx, void *self, const uint32_t *a) {
    (void)idx, (void)a;
    rbase[side] = U(self);
    for (int i = 0; i < 0x62c8; i++) ((uint8_t *)self)[i] = (uint8_t)(i * 11 + 5);
    return U(self);
}
static uint32_t ans_index(int side, int idx, void *self, const uint32_t *a) { (void)side, (void)self, (void)a; return (uint32_t)(3 + idx); }

static int blurb_which, blurb_f, blurb_kind;
static uint32_t run_blurb(int side) {
    uint8_t *w = win_obj;
    if (blurb_which) side ? blurb_build(w, blurb_f, blurb_kind) : orig_blurb_build(w, blurb_f, blurb_kind);
    else side ? blurb_redraw(w) : orig_blurb_redraw(w);
    return 0;
}
static void sweep_blurb(void) {
    static const struct rspec specs[] = {
        {0x5d7210, 0, ans_fill_buffer}, {0x5edf50, 0x9b86a0, NULL}, {0x406380, 0x9b86a0, NULL}, {0x602600, 0, ans_index},
    };
    rspecs = specs, rspec_n = (int)(sizeof specs / sizeof specs[0]);
    int32_t width = W32(0x939e5c);
    for (int f = 1; f < 8; f++) {
        if (!*(void **)game_at(0x6846d8 + 4 * f)) continue;  // no portrait: the original reads through it
        for (int v = 0; v < 4; v++) {
            win_obj_make((uint32_t)(f * 4 + v));
            P32(win_obj, 0xa34) = f, P32(win_obj, 0xa38) = v & 1;
            P32(win_obj + 0xa3c, 0x2274) = v & 2 ? 0 : 0x5555;
            blurb_which = 0;
            char what[32];
            snprintf(what, sizeof what, "redraw %d/%d", f, v);
            check_pair(&stats_blurb_redraw, what, run_blurb, extra_win_obj);
            blurb_which = 1, blurb_f = f, blurb_kind = v & 1;
            W32(0x939e5c) = v & 2 ? 1024 : 800;
            snprintf(what, sizeof what, "build %d/%d", f, v);
            check_pair(&stats_blurb_build, what, run_blurb, extra_win_obj);
            W32(0x939e5c) = width;
        }
    }
    rspecs = NULL, rspec_n = 0;
}

// desktop_open: with a desktop, and without one: no memory, a constructor that fails, a set-up that fails or works.
static int desk_variant;
static uint32_t ans_new(int side, int idx, void *self, const uint32_t *a) {
    (void)side, (void)idx, (void)self, (void)a;
    return desk_variant == 1 ? 0 : U(win_obj);
}
static uint32_t ans_desk_ctor(int side, int idx, void *self, const uint32_t *a) {
    (void)side, (void)idx, (void)a;
    return desk_variant == 2 ? 0 : U(self);
}
static uint32_t ans_win_init(int side, int idx, void *self, const uint32_t *a) {
    (void)side, (void)idx, (void)self, (void)a;
    return desk_variant == 3 ? 7 : 0;
}
static uint32_t run_desk(int side) {
    const char *pcx = game_at(0x68f5b4);
    return (uint32_t)(side ? desktop_open(pcx) : orig_desktop_open(pcx));
}
static void sweep_desktop(void) {
    static const struct rspec specs[] = {
        {0x64558a, 0x945824, ans_new}, {0x5d4cf0, 0x945824, ans_desk_ctor}, {0x5d4ef0, 0x945824, ans_win_init},
        {0x5d7210, 0x945824, ans_fill_buffer}, {0xf000, 0x945824, NULL}, {0xf004, 0x9b8dd0, NULL},
    };
    rspecs = specs, rspec_n = (int)(sizeof specs / sizeof specs[0]);
    int32_t desk = W32(0x945824);
    for (desk_variant = 0; desk_variant < 5; desk_variant++) {
        win_obj_make((uint32_t)desk_variant);
        P32(win_obj, 0x4c4) = 640 + desk_variant, P32(win_obj, 0x4c8) = 480 - desk_variant;
        W32(0x945824) = desk_variant == 0 ? (int32_t)U(win_obj) : 0;
        char what[32];
        snprintf(what, sizeof what, "variant %d", desk_variant);
        check_pair(&stats_desktop_open, what, run_desk, extra_win_obj);
    }
    W32(0x945824) = desk;
    rspecs = NULL, rspec_n = 0;
}

// popmenu_run: a few label and argument choices.
static int pm_v;
static uint32_t run_popmenu(int side) {
    const char *file = game_at(0x9b8aa8), *label = game_at(0x68f5a0 + 0 * pm_v);
    return (uint32_t)(side ? popmenu_run(file, label, pm_v, pm_v * 3 - 1, -pm_v)
                           : orig_popmenu_run(file, label, pm_v, pm_v * 3 - 1, -pm_v));
}
static void sweep_popmenu(void) {
    static const struct rspec specs[] = {{0x4048a0, 0x9b3374, ans_fill_popup}, {0x59d250, 0x9b3374, ans_index},
                                         {0x4066c0, 0x9b3374, NULL}};
    rspecs = specs, rspec_n = (int)(sizeof specs / sizeof specs[0]);
    for (pm_v = 0; pm_v < 3; pm_v++) {
        char what[32];
        snprintf(what, sizeof what, "variant %d", pm_v);
        check_pair(&stats_popmenu_run, what, run_popmenu, NULL);
    }
    rspecs = NULL, rspec_n = 0;
}

// demo_run: each choice (none, the three buttons, another value), at both display widths; the modal loop's slot sets
// the choice.
static int demo_choice;
static uint32_t UC_THIS demo_modal(void *t, int a, int b, int c) {
    if (!rec_on()) return 0;
    P32(t, 0xa14) = demo_choice;
    return rec(0xf0e4, t, 3, (uint32_t[]){(uint32_t)a, (uint32_t)b, (uint32_t)c});
}
static uint32_t run_demo(int side) { return (uint32_t)(side ? demo_run(win_obj) : orig_demo_run(win_obj)); }
static void sweep_demo(void) {
    static const struct rspec specs[] = {{0x5d7210, 0, ans_fill_buffer}};
    rspecs = specs, rspec_n = (int)(sizeof specs / sizeof specs[0]);
    void **slots[2] = {game_at(0x669320), game_at(0x669268)};
    imp_saved[0] = *slots[0], imp_saved[1] = *slots[1];
    *slots[0] = (void *)imp_show_window, *slots[1] = (void *)imp_shell_execute;
    int32_t width = W32(0x9b7b1c);
    for (int v = 0; v < 10; v++) {
        win_obj_make((uint32_t)v);
        win_vtable[0xe4 / 4] = (void *)demo_modal;
        demo_choice = v % 5;
        W32(0x9b7b1c) = v < 5 ? 1024 : 800;
        char what[32];
        snprintf(what, sizeof what, "choice %d, width %d", demo_choice, W32(0x9b7b1c));
        check_pair(&stats_demo_run, what, run_demo, extra_win_obj);
    }
    W32(0x9b7b1c) = width;
    *slots[0] = imp_saved[0], *slots[1] = imp_saved[1];
    rspecs = NULL, rspec_n = 0;
}

static void uncalled_sweep(void) {
    if (hooks_checking() || !*game_map) return;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    sweep_world();
    sweep_shrink();
    sweep_help();
    sweep_blurb();
    sweep_desktop();
    sweep_popmenu();
    sweep_demo();
    hooks_sweeping = sweeping;
}

static const struct hook uncalled_hooks[] = {
    HOOK_CALL(0x4e0fd0, editor_build_world, 0x56, 0x57, 0xe8, 0x49, 0xaf, 0x0c, 0x00),  // push esi; push edi; call 0x5abf20
    HOOK_CALL(0x4e10c0, editor_build_world_hidden, 0x56, 0xe8, 0x5a, 0xae, 0x0c, 0x00),  // push esi; call 0x5abf20
    HOOK_CALL(0x4e1290, editor_world, 0xe8, 0x8b, 0xac, 0x0c, 0x00),                     // call 0x5abf20
    HOOK(0x592b40, map_shrink, 0x55, 0x8b, 0xec, 0xa1, 0x70, 0x98, 0x94, 0x00),          // push ebp; mov ebp, esp; mov eax, [0x949870]
    HOOK(0x590dc0, helplist_open, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),                   // push ebp; mov ebp, esp; sub esp, 8
    HOOK(0x589560, blurb_redraw, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),                    // push ebp; mov ebp, esp; sub esp, 0x10
    HOOK(0x589760, blurb_build, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x4b, 0x02, 0x66, 0x00),  // ...; push -1; push handler
    HOOK(0x589b60, desktop_open, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x80, 0x02, 0x66, 0x00),
    HOOK(0x524460, demo_run, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xd3, 0xd6, 0x65, 0x00),
    HOOK(0x59d3b0, popmenu_run, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),        // ...; mov eax, fs:[0]
};
extern struct hook_module logicrec_module;
struct hook_module uncalled_module = {"uncalled", uncalled_hooks, HOOK_COUNT(uncalled_hooks), uncalled_sweep, &logicrec_module, -1};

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
    MOCK(0x64558a, op_new),
    MOCK(0x5d4cf0, desk_ctor),
    MOCK(0x5d4ef0, win_init),
    MOCK(0x5d50a0, win_init_2),
    MOCK(0x5d5250, win_set_flags),
    MOCK(0x5d7210, buf_ctor),
    MOCK(0x5d7410, buf_dtor),
    MOCK(0x5d7de0, buf_load_pcx),
    MOCK(0x5d9610, buf_copy),
    MOCK(0x5fe460, pal_set),
    MOCK(0x5fcbb0, flush_all),
    MOCK(0x5e2dd3, buf_fill),
    MOCK(0x5edf50, win_caption),
    MOCK(0x5e4b9a, sprite_draw),
    MOCK(0x406380, pop_start),
    MOCK(0x6108e0, sbox_sprite),
    MOCK(0x6046f0, pop_fonts),
    MOCK(0x601b80, pop_pos),
    MOCK(0x601b20, pop_width),
    MOCK(0x602600, pop_exec3),
    MOCK(0x4048a0, popup_ctor),
    MOCK(0x5f8800, win_member_ctor),
    MOCK(0x59d250, popmenu_exec),
    MOCK(0x5f88a0, win_member_close),
    MOCK(0x404900, popup_close),
    MOCK(0x605370, scroll_close),
    MOCK(0x607da0, button_close),
    MOCK(0x607040, button_end),
    MOCK(0x5d4dd0, win_dtor),
    MOCK(0x600f00, basepop_close),
    MOCK(0x5fa870, m3098_close),
    MOCK(0x406910, m2358_close),
    MOCK(0x608e10, m2d70_close),
    MOCK(0x4066c0, list_close),
    MOCK(0x5e3820, sprite_close),
    MOCK(0x5d45b0, arena_close),
    MOCK_B(0x5d5500, win_pcx, 0xf7, 0x81, 0x98, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x00),  // test dword [ecx+0x98], 0x800000
    MOCK(0x5e39a0, sprite_init),
    MOCK(0x5d7470, buf_close),
    MOCK(0x616350, time_start),
    MOCK_B(0x44cb40, help_menu_index_fn, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // push ebp; mov ebp, esp; mov eax, [ebp+8]
};
struct hook_module uncalled_mocks_module = {"uncalled_mocks", uncalled_mock_hooks, HOOK_COUNT(uncalled_mock_hooks), NULL,
                                            NULL, -1};
