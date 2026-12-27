// Small and unreached functions of the game logic's range, 0x4e0000-0x5bffff, checked against recorders: module
// `logicrec` (its sweep chained from uncalled's).
//
// What is here: functions nothing in the executable calls (the Console's MAP toggles, which the game's menu_proc and
// on_key_click inline; quit_game; the end-of-turn wait human_turn inlines; a hotseat wait; two popup looks; the
// editor's Save Map and save_map, which use the Windows file dialog through its wrapper class; the network file
// transfer and the DirectPlay session dialogs, reached only from a network game's set-up), the bare `ret`/`ret n`
// slot stubs, static destructors' atexit handlers, and small functions coverage.py finds only by the padding before
// them. Some Console methods written in console.c (the toggles, prev_cursor, survey2, menu_simple, base_me, the
// timers) are hooked in console_module and checked here (lr_modules lists it).
//
// The check works as uirec.c's does (src/ui/uirec.c; the harness is copied, since the two files are worked on
// apart): every hooked function runs twice on scratch memory, the original through its trampoline and ours, with
// every function it calls replaced for the moment by a recorder (a jump over the callee's first five bytes, or a
// pointer in an import slot). A recorder writes down the callee, `this` and the stack arguments, pops what the callee
// pops and answers what the case says; a case's `on_call` may act for the callee (write its out arguments, set the
// game word a loop waits on, give a string as the answer). The two runs are compared on the answer (unless the
// original's eax is a leftover, LR_VOID), the bytes popped, the calls with their arguments, the scratch object and
// the game's words the case names (put back after each run). A word pointing into the scratch object is compared by
// its offset; one pointing into an object on the function's own frame (a Popup, the file dialog, a list) by its
// offset from that object, whose constructor's recorder is marked LR_BASEK; other stack pointers by the 16 bytes they
// point to. The stack below the call is filled alike for both runs (32 KB, since some frames hold a 21 KB Popup).
//
// The game's own calls of these functions (where there are any) run ours in shadow mode as in normal mode: what they
// do is a jump on, a constant, or calls the recorders see. CRT string functions are called by their game addresses
// and not recorded (they are pure); free, mem_get and every file or Windows call are recorded.
//
// CHIRON_LR_AUDIT=1 also compares all of the game's writable memory before and after each case and names any word a
// case changed without listing it (a missing global would leak the runs' writes into the game); CHIRON_LR_TRACE=1
// names each case and run before it starts, to find one that faults.
//
// A recorder marked LR_HASHK also writes down a hash of the packet its arguments name (the file transfer's and the
// network sends': their unset bytes are the stack fill in both runs, at the same frame offsets), and one marked LR_W0K
// the word `this` points to (the vtable a destructor's caller has put back).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "code.h"
#include "game.h"
#include "hooks.h"

#define LR_THIS __attribute__((thiscall))
#define LR_STD __attribute__((stdcall))
#define LR_CDECL __attribute__((cdecl))
#define U32(p, off) (*(uint32_t *)((uint8_t *)(p) + (off)))
#define U16(p, off) (*(uint16_t *)((uint8_t *)(p) + (off)))
#define U8(p, off) (*(uint8_t *)((uint8_t *)(p) + (off)))
#define W(a) (*(int32_t *)game_at(a))
#define WU(a) (*(uint32_t *)game_at(a))
#define B(a) (*(uint8_t *)game_at(a))
#define VA(a) game_va(a)
#define FN_C(a, R, ...) ((R(LR_CDECL *)(__VA_ARGS__))game_at(a))
#define FN_T(a, R, ...) ((R(LR_THIS *)(__VA_ARGS__))game_at(a))
#define FN_S(a, R, ...) ((R(LR_STD *)(__VA_ARGS__))game_at(a))
#define P(x) ((uint32_t)(uintptr_t)(x))

extern struct hook_module logicrec_module;

// A plant (a wrong value to prove a check) is written `+ logicrec_planting`: it is 1 only in ours' run of a check.
int logicrec_planting;

// ---- The recorders --------------------------------------------------------------------------------------------------
//
// Recorder ids: 0..0x3f the case's callees (by their place in its list), 0x40 + i slot i*4 of the stand-in virtual
// table. Each id has a 10-byte entry `push id; jmp logicrec_rec_common`.
#define LR_MOCKS 0x40
#define LR_SLOTS 0x100
#define LR_IDS (LR_MOCKS + LR_SLOTS)
#define LR_NMOCK 40

uint32_t logicrec_pop_now, logicrec_save_eax, logicrec_save_ret;
uint32_t logicrec_harness_esp, logicrec_call_esp, logicrec_popped;
static uint8_t *lr_entries;
static void *lr_vtable[LR_SLOTS];
static uint8_t lr_pops[LR_IDS], lr_nargs[LR_IDS], lr_cdecl[LR_IDS], lr_isbase[LR_IDS], lr_w0[LR_IDS], lr_hash[LR_IDS];
static uint32_t lr_answer[LR_IDS];
static uint32_t lr_who[LR_IDS];

uint32_t LR_CDECL logicrec_log(uint32_t id, uint32_t ecx, uint32_t *args);

__asm__(".text\n"
        ".globl logicrec_rec_common\n"
        "logicrec_rec_common:\n"
        "  pushl %edx\n"
        "  pushl %ecx\n"
        "  leal 16(%esp), %eax\n"
        "  pushl %eax\n"
        "  pushl %ecx\n"
        "  pushl 16(%esp)\n"
        "  call logicrec_log\n"
        "  addl $12, %esp\n"
        "  popl %ecx\n"
        "  popl %edx\n"
        "  movl %eax, logicrec_save_eax\n"
        "  movl 4(%esp), %eax\n"
        "  movl %eax, logicrec_save_ret\n"
        "  movl logicrec_pop_now, %eax\n"
        "  leal 8(%esp,%eax), %esp\n"
        "  movl logicrec_save_eax, %eax\n"
        "  jmp *logicrec_save_ret\n");
void logicrec_rec_common(void);

// Calls fn with ecx and eight stack words; the bytes it popped go to logicrec_popped, and the stack is put back
// whatever it popped. The 32 KB below the arguments are filled alike for both runs first.
uint32_t LR_CDECL logicrec_call(void *fn, uint32_t ecx, const uint32_t *args);
__asm__(".text\n"
        ".globl logicrec_call\n"
        "logicrec_call:\n"
        "  pushl %ebp\n"
        "  movl %esp, %ebp\n"
        "  pushl %ebx\n"
        "  pushl %esi\n"
        "  pushl %edi\n"
        "  movl %esp, logicrec_harness_esp\n"
        "  movl 16(%ebp), %eax\n"
        "  pushl 28(%eax)\n"
        "  pushl 24(%eax)\n"
        "  pushl 20(%eax)\n"
        "  pushl 16(%eax)\n"
        "  pushl 12(%eax)\n"
        "  pushl 8(%eax)\n"
        "  pushl 4(%eax)\n"
        "  pushl 0(%eax)\n"
        "  leal -0x8000(%esp), %edi\n"
        "  movl $0x2000, %ecx\n"
        "  movl $0x5ca1ab1e, %eax\n"
        "  cld\n"
        "  rep stosl\n"
        "  movl 12(%ebp), %ecx\n"
        "  movl 8(%ebp), %edx\n"
        "  movl %esp, logicrec_call_esp\n"
        "  call *%edx\n"
        "  movl %esp, %ecx\n"
        "  subl logicrec_call_esp, %ecx\n"
        "  movl %ecx, logicrec_popped\n"
        "  movl logicrec_harness_esp, %esp\n"
        "  popl %edi\n"
        "  popl %esi\n"
        "  popl %ebx\n"
        "  popl %ebp\n"
        "  ret\n");

static int lr_init(void) {
    if (lr_entries) return 1;
    lr_entries = code_stub_alloc(LR_IDS * 10);
    if (!lr_entries) return 0;
    for (int i = 0; i < LR_IDS; i++) {
        uint8_t *e = lr_entries + i * 10;
        e[0] = 0x68;
        memcpy(e + 1, &(uint32_t){(uint32_t)i}, 4);
        code_put_rel32(e + 5, 0xe9, (uint32_t)(uintptr_t)logicrec_rec_common);
    }
    for (int i = 0; i < LR_SLOTS; i++) lr_vtable[i] = lr_entries + (LR_MOCKS + i) * 10;
    return 1;
}

// ---- What a run writes down -------------------------------------------------------------------------------------------

struct lr_rec {
    uint32_t who, ecx, n, arg[8], w0;
};
#define LR_LOG 400
static struct lr_rec lr_log_buf[2][LR_LOG];
static int lr_log_n[2], lr_side;
static uintptr_t lr_obj, lr_objsize;
static uint32_t lr_base[2];  // the frame object (marked constructor's `this`) of each run, or 0

#define TAG_OBJ 0xf0000000u
#define TAG_STACK 0xe0000000u
#define TAG_BASE 0xd0000000u
static int lr_stack_bytes = 16;
static uint32_t lr_norm_side(uint32_t v, int side) {
    if (v - lr_obj < lr_objsize) return TAG_OBJ | (uint32_t)(v - lr_obj);
    if (lr_base[side] && v + 0x1000 - lr_base[side] < 0x7000) return TAG_BASE | (v + 0x1000 - lr_base[side]);
    if (v < logicrec_harness_esp && v + 0x10000 > logicrec_harness_esp) {
        uint32_t h = 2166136261u;
        for (int i = 0; i < lr_stack_bytes; i++) h = (h ^ ((uint8_t *)(uintptr_t)v)[i]) * 16777619u;
        return TAG_STACK | (h & 0x0fffffff);
    }
    return v;
}
static uint32_t lr_norm(uint32_t v) { return lr_norm_side(v, lr_side); }

typedef uint32_t (*lr_on_call_fn)(int n, uint32_t who, uint32_t ecx, uint32_t *args, uint32_t answer);
static lr_on_call_fn lr_on_call;
static int lr_round;  // the round being run, for on_call
static int lr_calls_now;  // calls made in this run so far (also past the log's end)
uint32_t LR_CDECL logicrec_log(uint32_t id, uint32_t ecx, uint32_t *args) {
    logicrec_pop_now = id < LR_IDS ? lr_pops[id] : 0;
    if (id >= LR_IDS) return 0;
    if (lr_isbase[id] && !lr_base[lr_side]) lr_base[lr_side] = ecx;
    uint32_t answer = lr_answer[id];
    int n = lr_calls_now++;
    if (lr_log_n[lr_side] < LR_LOG) {
        struct lr_rec *r = &lr_log_buf[lr_side][lr_log_n[lr_side]++];
        r->who = lr_who[id];
        r->ecx = lr_cdecl[id] ? 0 : lr_norm(ecx);
        r->n = lr_nargs[id] > 8 ? 8 : lr_nargs[id];
        for (uint32_t k = 0; k < 8; k++) r->arg[k] = k < r->n ? lr_norm(args[k]) : 0;
        // The word `this` points to (a vtable the caller has just put back), and a packet's bytes (argument 0, as many
        // as argument 1 says) by a hash.
        r->w0 = lr_w0[id] && ecx ? lr_norm(*(uint32_t *)(uintptr_t)ecx) : 0;
        if (lr_hash[id] && args[1] <= 0x2000) {
            uint32_t h = 2166136261u;
            for (uint32_t k = 0; k < args[1]; k++) h = (h ^ ((uint8_t *)(uintptr_t)args[0])[k]) * 16777619u;
            r->arg[7] = h;
        }
    }
    if (lr_on_call) answer = lr_on_call(n, lr_who[id], ecx, args, answer);
    return answer;
}

// ---- Cases ------------------------------------------------------------------------------------------------------------

// A callee replaced by a recorder: its address (or an import slot's, with LR_SLOTK), the bytes it pops, how many
// stack arguments to write down, and its answer (LR_RND: 0, 1, 2 and -1 in the four rounds, shifted by its place).
#define LR_RND 0x7eadbeefu
#define LR_SLOTK 1   // an import slot, not code
#define LR_CDECLK 2  // a cdecl callee: ecx not written down
#define LR_BASEK 4   // its first call's `this` is the frame object pointers are compared by
#define LR_W0K 8     // the word at `this` is written down too
#define LR_HASHK 16  // argument 0 is a packet of argument 1 bytes, written down by a hash
struct lr_mock {
    uint32_t addr;
    uint8_t pops, nargs, kind;
    uint32_t answer;
};
struct lr_vslot {
    uint16_t slot;
    uint8_t pops, nargs;
    uint32_t answer;
};
struct lr_span {
    uint32_t addr, size;
};
struct lr_ctx {
    uint8_t *obj;
    uint32_t ecx, args[8];
    int round;
};

#define LR_VOID 1     // the original's eax is a leftover: the answers are not compared
#define LR_GAMEECX 2  // ecx is the game address ecx_off (the Console, the NetDaemon), not the scratch object
#define LR_STACK4 4   // pointers into the stack are compared by 4 bytes (an out word), not 16

#define LR_NGLOB 12
struct lr_case {
    uint32_t addr;
    uint32_t flags;
    uint32_t ecx_off;
    uint32_t objsize;  // the scratch object's bytes (0: 0x1000)
    void (*setup)(struct lr_ctx *c);
    struct lr_mock mocks[LR_NMOCK];
    struct lr_vslot vs[8];
    struct lr_span globals[LR_NGLOB];
    lr_on_call_fn on_call;
};

static uint8_t *lr_a, *lr_b;
static uint32_t lr_cap;

static uint32_t mix(uint32_t x) {
    x ^= x >> 16, x *= 0x7feb352d, x ^= x >> 15, x *= 0x846ca68b, x ^= x >> 16;
    return x;
}

static void lr_fill(const struct lr_case *c, uint8_t *o, uint32_t size, struct lr_ctx *x, int round) {
    for (uint32_t k = 0; k + 4 <= size; k += 4) {
        uint32_t r = mix(k * 2654435761u + (uint32_t)round * 0x9e3779b9u + c->addr);
        U32(o, k) = (r & 3) == 0 ? (r >> 8) & 1 : (r & 3) == 1 ? (r >> 8) & 0xff : (r >> 4) & 0xffff;
    }
    U32(o, 0) = (uint32_t)(uintptr_t)lr_vtable;
    x->obj = o;
    x->round = round;
    x->ecx = (c->flags & LR_GAMEECX) ? VA(c->ecx_off) : (uint32_t)(uintptr_t)o + c->ecx_off;
    static const uint32_t small[4][8] = {{0, 1, 2, 3, 0, 1, 0, 0},
                                         {1, 0, 3, 2, 1, 0, 1, 1},
                                         {2, 5, 1, 0, 7, 3, 2, 0},
                                         {0xd, 0x1b, 0x1000, 9, 0xffffffff, 2, 4, 1}};
    memcpy(x->args, small[round & 3], sizeof x->args);
}

static int lr_room(uint32_t size) {
    if (size <= lr_cap) return 1;
    free(lr_a), free(lr_b);
    lr_a = aligned_alloc(16, (size + 15) & ~15u);
    lr_b = aligned_alloc(16, (size + 15) & ~15u);
    lr_cap = lr_a && lr_b ? size : 0;
    return lr_cap != 0;
}

struct lr_patch {
    uint8_t *at;
    uint8_t saved[5];
    uint8_t len;
};
static struct lr_patch lr_patches[LR_NMOCK];
static int lr_npatch;

static void lr_install(const struct lr_case *c, int round) {
    memset(lr_pops, 0, sizeof lr_pops);
    memset(lr_nargs, 0, sizeof lr_nargs);
    memset(lr_cdecl, 0, sizeof lr_cdecl);
    memset(lr_isbase, 0, sizeof lr_isbase);
    memset(lr_w0, 0, sizeof lr_w0);
    memset(lr_hash, 0, sizeof lr_hash);
    for (int i = 0; i < LR_IDS; i++) lr_answer[i] = 0, lr_who[i] = i < LR_MOCKS ? 0 : 0x40000000u | (uint32_t)(i - LR_MOCKS) * 4;
    static const uint32_t rnd[4] = {0, 1, 2, 0xffffffff};
    for (int i = 0; i < 8 && (c->vs[i].slot || c->vs[i].pops); i++) {
        int id = LR_MOCKS + c->vs[i].slot / 4;
        lr_pops[id] = c->vs[i].pops;
        lr_nargs[id] = c->vs[i].nargs;
        lr_answer[id] = c->vs[i].answer == LR_RND ? rnd[round & 3] : c->vs[i].answer;
    }
    lr_on_call = c->on_call;
    lr_npatch = 0;
    for (int i = 0; i < LR_NMOCK && c->mocks[i].addr; i++) {
        const struct lr_mock *m = &c->mocks[i];
        lr_pops[i] = m->pops;
        lr_nargs[i] = m->nargs;
        lr_answer[i] = m->answer == LR_RND ? rnd[(round + i) & 3] : m->answer;
        lr_who[i] = m->addr;
        lr_cdecl[i] = (m->kind & LR_CDECLK) != 0;
        lr_isbase[i] = (m->kind & LR_BASEK) != 0;
        lr_w0[i] = (m->kind & LR_W0K) != 0;
        lr_hash[i] = (m->kind & LR_HASHK) != 0;
        struct lr_patch *p = &lr_patches[lr_npatch++];
        p->at = game_at(m->addr);
        if (m->kind & LR_SLOTK) {
            p->len = 4;
            memcpy(p->saved, p->at, 4);
            U32(p->at, 0) = (uint32_t)(uintptr_t)(lr_entries + i * 10);
        } else {
            p->len = 5;
            memcpy(p->saved, p->at, 5);
            code_put_rel32(p->at, 0xe9, (uint32_t)(uintptr_t)(lr_entries + i * 10));
        }
    }
}

static void lr_uninstall(void) {
    while (lr_npatch > 0) {
        struct lr_patch *p = &lr_patches[--lr_npatch];
        memcpy(p->at, p->saved, p->len);
    }
}

static uint32_t lr_gtotal(const struct lr_case *c) {
    uint32_t t = 0;
    for (int i = 0; i < LR_NGLOB && c->globals[i].size; i++) t += c->globals[i].size;
    return t;
}
static void lr_gcopy(const struct lr_case *c, uint8_t *buf, int out) {
    uint32_t off = 0;
    for (int i = 0; i < LR_NGLOB && c->globals[i].size; i++) {
        uint8_t *g = game_at(c->globals[i].addr);
        if (out) memcpy(buf + off, g, c->globals[i].size);
        else memcpy(g, buf + off, c->globals[i].size);
        off += c->globals[i].size;
    }
}

// Words x (the original's run) and y (ours), each normalized against its own run's object and frame object: equal?
static int lr_same(uint32_t x, uint32_t y) {
    if (x == y) return 1;
    uintptr_t o = lr_obj;
    lr_obj = (uintptr_t)lr_a;
    uint32_t nx = lr_norm_side(x, 0);
    lr_obj = (uintptr_t)lr_b;
    uint32_t ny = lr_norm_side(y, 1);
    lr_obj = o;
    return nx == ny && ((nx & 0xf0000000u) == TAG_OBJ || (nx & 0xf0000000u) == TAG_BASE);
}

static int lr_audit = -1, lr_trace = -1;
enum { WR_LO = 0x682000, WR_HI = 0x9ca000 };
static uint8_t *lr_audit_buf;

static void lr_check(const struct lr_case *c, void *orig, void *ours, struct hook_stats *s) {
    uint32_t size = c->objsize ? c->objsize : 0x1000;
    if (!lr_room(size)) return;
    if (lr_audit < 0) lr_audit = getenv("CHIRON_LR_AUDIT") && *getenv("CHIRON_LR_AUDIT") == '1';
    if (lr_audit && !lr_audit_buf) lr_audit_buf = malloc(WR_HI - WR_LO);
    if (lr_audit && lr_audit_buf) memcpy(lr_audit_buf, game_at(WR_LO), WR_HI - WR_LO);
    uint32_t gtotal = lr_gtotal(c);
    uint8_t *gsave = gtotal ? malloc(gtotal) : NULL, *gafter = gtotal ? malloc(gtotal) : NULL;
    if (gtotal) lr_gcopy(c, gsave, 1);
    for (int round = 0; round < 4; round++) {
        struct lr_ctx xa, xb;
        lr_fill(c, lr_a, size, &xa, round);
        lr_fill(c, lr_b, size, &xb, round);
        lr_objsize = size;
        lr_install(c, round);
        lr_stack_bytes = c->flags & LR_STACK4 ? 4 : 16;
        lr_base[0] = lr_base[1] = 0;
        lr_round = round;
        // The original's run.
        lr_obj = (uintptr_t)lr_a;
        if (c->setup) c->setup(&xa);
        lr_side = 0, lr_log_n[0] = 0, lr_calls_now = 0;
        if (lr_trace > 0) fprintf(stderr, "chiron: logicrec 0x%x round %d original\n", c->addr, round), fflush(stderr);
        uint32_t ret_a = logicrec_call(orig, xa.ecx, xa.args), pop_a = logicrec_popped;
        ret_a = lr_norm(ret_a);
        if (gtotal) lr_gcopy(c, gafter, 1), lr_gcopy(c, gsave, 0);
        // Ours.
        lr_obj = (uintptr_t)lr_b;
        if (c->setup) c->setup(&xb);
        lr_side = 1, lr_log_n[1] = 0, lr_calls_now = 0;
        logicrec_planting = 1;
        if (lr_trace > 0) fprintf(stderr, "chiron: logicrec 0x%x round %d ours\n", c->addr, round), fflush(stderr);
        uint32_t ret_b = logicrec_call(ours, xb.ecx, xb.args), pop_b = logicrec_popped;
        logicrec_planting = 0;
        ret_b = lr_norm(ret_b);
        lr_uninstall();
        const char *what = NULL;
        char buf[240];
        if (pop_a != pop_b) snprintf(buf, sizeof buf, "popped %u, ours %u", pop_a, pop_b), what = buf;
        else if (!(c->flags & LR_VOID) && ret_a != ret_b)
            snprintf(buf, sizeof buf, "answer 0x%x, ours 0x%x", ret_a, ret_b), what = buf;
        else if (lr_log_n[0] != lr_log_n[1])
            snprintf(buf, sizeof buf, "%d calls, ours %d", lr_log_n[0], lr_log_n[1]), what = buf;
        for (int i = 0; !what && i < lr_log_n[0]; i++)
            if (memcmp(&lr_log_buf[0][i], &lr_log_buf[1][i], sizeof(struct lr_rec))) {
                const struct lr_rec *p = &lr_log_buf[0][i], *q = &lr_log_buf[1][i];
                snprintf(buf, sizeof buf,
                         "call %d: 0x%x(this 0x%x, 0x%x 0x%x 0x%x 0x%x 0x%x), ours 0x%x(this 0x%x, 0x%x 0x%x 0x%x 0x%x 0x%x)", i,
                         p->who, p->ecx, p->arg[0], p->arg[1], p->arg[2], p->arg[3], p->arg[4], q->who, q->ecx, q->arg[0],
                         q->arg[1], q->arg[2], q->arg[3], q->arg[4]);
                what = buf;
            }
        for (uint32_t k = 0; !what && k + 4 <= size; k += 4)
            if (!lr_same(U32(lr_a, k), U32(lr_b, k)))
                snprintf(buf, sizeof buf, "object +0x%x: 0x%x, ours 0x%x", k, U32(lr_a, k), U32(lr_b, k)), what = buf;
        uint32_t off = 0;
        for (int i = 0; i < LR_NGLOB && c->globals[i].size; i++) {
            uint8_t *g = game_at(c->globals[i].addr);
            uint32_t n = c->globals[i].size;
            for (uint32_t k = 0; !what && k < n; k += 4) {
                uint32_t x = 0, y = 0;
                memcpy(&x, gafter + off + k, n - k < 4 ? n - k : 4);
                memcpy(&y, g + k, n - k < 4 ? n - k : 4);
                if (!lr_same(x, y))
                    snprintf(buf, sizeof buf, "global 0x%x: 0x%x, ours 0x%x", c->globals[i].addr + k, x, y), what = buf;
            }
            off += n;
        }
        if (gtotal) lr_gcopy(c, gsave, 0);
        s->calls++;
        if (what) {
            hooks_mismatch(s, " (round %d): %s", round, what);
            break;
        }
    }
    free(gsave), free(gafter);
    if (lr_audit && lr_audit_buf) {
        const uint8_t *now = game_at(WR_LO);
        int shown = 0;
        for (uint32_t k = 0; k < WR_HI - WR_LO && shown < 8; k += 4)
            if (memcmp(now + k, lr_audit_buf + k, 4)) {
                fprintf(stderr, "chiron: logicrec audit 0x%x: word 0x%x changed (0x%x -> 0x%x)\n", c->addr, WR_LO + k,
                        *(const uint32_t *)(lr_audit_buf + k), *(const uint32_t *)(now + k));
                memcpy((uint8_t *)game_at(WR_LO) + k, lr_audit_buf + k, 4);
                shown++;
            }
    }
}

// ---- The bare stubs -----------------------------------------------------------------------------------------------------
//
// Slots that do nothing: `ret` (0x4e32d0 and 0x4e32e0, the network lists' empty slots; 0x515760; 0x51d9d0 and 0x51d9e0,
// the Console's; 0x58ee50), `ret 4` (0x50f640) and `ret 8` (0x4e32c0 and 0x4e32f0, the lists'; 0x5ad3d0..0x5ad420, the
// replay's input slots). They are hooked by their bytes with the padding after them; the check compares what they
// pop (the original's eax is whatever it was, which no caller reads).
static void LR_CDECL nothing_0(void) {}
static void LR_STD nothing_4(uint32_t a) { (void)a; }
static void LR_STD nothing_8(uint32_t a, uint32_t b) { (void)a, (void)b; }

// ---- Static destructors' atexit handlers ------------------------------------------------------------------------------

// 0x505d20 and 0x505d30: boom's flic Buffer (0x915068, the Buffer destructor 0x5d7410) and its flic (0x90ea68, 0x4327a0),
// both tail calls that leave the destructor's answer in eax.
static uint32_t LR_CDECL boom_flic_buf_atexit(void) { return FN_T(0x5d7410, uint32_t, void *)(game_at(0x915068)); }
static uint32_t LR_CDECL boom_flic_atexit(void) { return FN_T(0x4327a0, uint32_t, void *)(game_at(0x90ea68)); }
// 0x505d40 and 0x505d60: boom's two arrays of 8 Buffers of 0x588 bytes (after 0x90f7e0, before 0x912428), taken apart by
// the vector destructor iterator 0x6456e4 (stdcall: array, size, count, destructor).
typedef uint32_t(LR_STD *vec_dtor_fn)(uint32_t, uint32_t, uint32_t, uint32_t);
static uint32_t LR_CDECL boom_after_atexit(void) {
    return ((vec_dtor_fn)game_at(0x6456e4))(VA(0x90f7e0), 0x588, 8, VA(0x5d7410));
}
static uint32_t LR_CDECL boom_before_atexit(void) {
    return ((vec_dtor_fn)game_at(0x6456e4))(VA(0x912428), 0x588, 8, VA(0x5d7410));
}
// 0x52daf0: the 12 entries of 0x2c bytes at 0x93aa70 (destructor 0x406850).
static uint32_t LR_CDECL net_list_atexit(void) { return ((vec_dtor_fn)game_at(0x6456e4))(VA(0x93aa70), 0x2c, 0xc, VA(0x406850)); }
// 0x55b740 (vehdraw's label font caches' destructor, statinit's pair 0x559230/0x559260): the three fonts of 0x28 bytes
// of the cache `this` (destructor 0x618ee0).
static uint32_t LR_THIS fontcache_dtor(void *self) { return ((vec_dtor_fn)game_at(0x6456e4))(P(self), 0x28, 3, VA(0x618ee0)); }

// ---- Small functions --------------------------------------------------------------------------------------------------

// 0x4e09e0 (the scenario editor's Save Map, menu 0xa00; scened.c's menu calls it at its address): save_map, then the
// info panel's state 7 and its redraw (0x458910 on 0x7ad2a0, a tail call).
static uint32_t LR_CDECL editor_save_map(void) {
    FN_C(0x5abb90, void, void)();
    W(0x7ad330) = 7;
    return FN_T(0x458910, uint32_t, void *)(game_at(0x7ad2a0));
}

// 0x4e29e0 (no caller; the NetDaemon's): the join-or-create question (x_pop_ask 0x5bf420, "jackal" /
// NETCONNECT_JOIN_OR_CREATE): cancelled (negative) answers 1; the second line joins (0x4e2e50), any other creates
// (0x4e2a30); 1 when that failed (answered 0), else 0.
static int LR_THIS session_join_or_create(void *nd) {
    int r = FN_C(0x5bf420, int, uint32_t, uint32_t, int, int)(VA(0x68925c), VA(0x689240), 0x50, 0);
    if (r < 0) return 1;
    if (r == 1) return FN_T(0x4e2e50, int, void *)(nd) ? 0 : 1;
    return FN_T(0x4e2a30, int, void *)(nd) ? 0 : 1;
}

// 0x4e31e0 (the NetDaemon's session set-up, from net_start's network branch; netgame.c calls it by address): every
// player record's 0x78c word and the daemon's 0x768 cleared, the Jackal object reset (0x62e010), the play-by-e-mail word
// cleared. Resuming (`resume` non-zero) sets the daemon's flag 1. Otherwise the network is started (0x62d8e0 with the
// application GUID at 0x689218, 3, 9) and the service dialog run (0x4e26e0, which may set the e-mail word): its failure
// is the answer; an e-mail game resets the object again and answers 0; else the join-or-create question, as 0x4e29e0
// asks it, where a cancel or a failed join or create answers 1. Done: the daemon's packet sizes 0xdc and 0x100dc, 0.
static int LR_THIS net_session_setup(uint8_t *nd, int resume) {
    for (int i = 0; i < 8; i++) U32(nd, 0x78c + i * 0x19c) = 0;
    U32(nd, 0x768) = 0;
    FN_T(0x62e010, void, void *)(nd);
    W(0x93a95c) = 0;
    if (!resume) {
        FN_T(0x62d8e0, void, void *, uint32_t, int, int)(nd, VA(0x689218), 3, 9);
        int r = FN_T(0x4e26e0, int, void *, void *)(nd, game_at(0x93a95c));
        if (r) return r;
        if (W(0x93a95c)) {
            FN_T(0x62e010, void, void *)(nd);
            return 0;
        }
        r = FN_C(0x5bf420, int, uint32_t, uint32_t, int, int)(VA(0x68925c), VA(0x689240), 0x50, 0);
        if (r < 0) return 1;
        if (r == 1) {
            if (!FN_T(0x4e2e50, int, void *)(nd)) return 1;
        } else if (!FN_T(0x4e2a30, int, void *)(nd))
            return 1;
    } else
        U32(nd, 0xd8) |= 1;
    U32(nd, 0x48) = 0xdc;
    U32(nd, 0x4c) = 0x100dc;
    return 0;
}

// 0x4e7db0 (no caller): the word 0x90e998 cleared; answers 0.
static int LR_CDECL clear_90e998(void) {
    W(0x90e998) = 0;
    return 0;
}

// 0x50f630 (a slot taking one word): the status window drawn again (0x4b9ea0 on 0x8c5568); its answer left in eax.
static uint32_t LR_STD status_redraw_1(uint32_t a) {
    (void)a;
    return FN_T(0x4b9ea0, uint32_t, void *)(game_at(0x8c5568));
}

// 0x513fc0 (the Console's end-of-turn wait, which human_turn inlines; turnflow.c rebuilds that copy): the waiting word
// (0x23be4) set; out of unit mode, while it and the Console's 0x23be8 stay set, the game is not quitting, the turn is not
// to end (0x524870(0) answers 0), no unit was made or lost, and in a network game the turn flag 0x800 is clear: one pass
// of the message pump (0x51f200), and a tutorial note due (0x8cc248) shown (0x4bc6e0 on 0x8c6e68); again while still out
// of unit mode. The waiting word is cleared at the end.
static void LR_THIS end_of_turn_wait(uint8_t *c) {
    U32(c, 0x23be4) = 1;
    int32_t vehs = W(0x9a64c8);
    if (!W(0x939288)) {
        do {
            if (!U32(c, 0x23be4) || !U32(c, 0x23be8) || W(0x9b2068)) break;
            if (FN_C(0x524870, int, int)(0)) break;
            if (vehs != W(0x9a64c8)) break;
            if (W(0x93f660) && (W(0x9a64c0) & 0x800)) break;
            FN_C(0x51f200, void, void)();
            if (W(0x8cc248)) {
                W(0x8cc248) = 0;
                FN_T(0x4bc6e0, void, void *)(game_at(0x8c6e68));
            }
        } while (!W(0x939288));
    }
    U32(c, 0x23be4) = 0;
}

// The network words quit_game clears when it leaves a network game.
static void net_words_clear(void) {
    static const uint32_t words[] = {0x93e8c0, 0x93e8c4, 0x93e8c8, 0x93e8cc, 0x93e8f0, 0x93e8ec, 0x93e8fc, 0x93e8f8,
                                     0x93e90c, 0x93e938, 0x93e930, 0x93e934, 0x93e95c, 0x93e958, 0x93e8e0, 0x93e8e4,
                                     0x93e8e8, 0x93e954, 0x93e950, 0x93e940, 0x93e93c, 0x93e944, 0x93e8d0, 0x93e8d4,
                                     0x93e968, 0x93e964, 0x93e8d8, 0x93e8dc};
    for (unsigned i = 0; i < sizeof words / sizeof words[0]; i++) W(words[i]) = 0;
    W(0x93e960) = 0xff;
    W(0x93e908) = 0;
    for (int i = 0; i < 8; i++) W(0x93e910 + 4 * i) = 0;
}

// The body quit_game (0x514990) and its copy 0x514d30 share: the question (x_pop 0x5bf310; with several humans in a
// network or e-mail game the one that says so, 0x68a7d4, else 0x68a7e4); no answers 0. Yes: in an e-mail game the player's
// human bit is cleared and the game saved for the next (0x5a9eb0(0)); with the rules' 0x400 bit outside an e-mail game the
// score kept (0x5abd20); a network game is hung up (0x52e050), its words cleared, the lock table's (0x5900d0) and Alpha's
// (0x4e25b0) closes made and the network flag cleared; then the quitting word set and the message 0x68a7f0 (0x6262f0).
static uint32_t quit_game_body(void) {
    uint32_t q = VA(0x68a7e4);
    if ((W(0x93f660) || W(0x93a95c)) && FN_C(0x50ba30, int, int)(W(0x9a64e8) & 0xff) > 1) q = VA(0x68a7d4);
    uint32_t r = FN_C(0x5bf310, uint32_t, uint32_t, int)(q, 0);
    if (!r) return 0;
    if (W(0x93a95c)) {
        B(0x9a64e8) &= (uint8_t)~(1u << (W(0x939284) & 31));
        FN_C(0x5a9eb0, void, int)(0);
    }
    if ((W(0x9a649c) & 0x400) && !W(0x93a95c)) FN_C(0x5abd20, void, void)();
    if (W(0x93f660)) {
        FN_T(0x52e050, void, void *)(game_at(0x93cd90));
        net_words_clear();
        FN_T(0x5900d0, void, void *)(game_at(0x93e230));
        FN_T(0x4e25b0, void, void *)(game_at(0x93cd90));
        W(0x93f660) = 0;
    }
    W(0x9b2068) = 1;
    return FN_C(0x6262f0, uint32_t, uint32_t, int, int, int)(VA(0x68a7f0), 0, 0, 0);
}

// quit_game (0x514990, no caller: on_key_click's quit question is inlined).
static uint32_t LR_CDECL quit_game(void) { return quit_game_body(); }

// 0x514d30 (no caller): quit_game refused in a network game (answering the network word), and the "quit at once" word
// 0x93a948 set when the game is quitting at the end.
static uint32_t LR_CDECL quit_game_2(void) {
    uint32_t net = WU(0x93f660);
    if (net) return net;
    uint32_t r = quit_game_body();
    if (W(0x9b2068)) W(0x93a948) = 1;
    return r;
}

// 0x517180 (no caller): the gender and name of the two words at 0x691870/0x691874 put in the text slots 0 and 1
// (0x625ec0), and the message 0x68aa8c / 0x68aa7c shown by popp (0x48c0a0) with the script file 0x691b0c.
static uint32_t LR_CDECL show_two_words(void) {
    FN_C(0x625ec0, void, int, uint32_t, int, int)(0, WU(0x691870), -1, -1);
    FN_C(0x625ec0, void, int, uint32_t, int, int)(1, WU(0x691874), -1, -1);
    return FN_C(0x48c0a0, uint32_t, uint32_t, uint32_t, int, uint32_t, int)(WU(0x691b0c), VA(0x68aa8c), 0, VA(0x68aa7c), 0);
}

// 0x51d7c0 (a quit handler no slot or call names; the Console's on_sys_close is another function): the quitting word set.
static void LR_CDECL sys_close(void) { W(0x9b2068) = 1; }

// 0x51dfd0 (no caller): the word 0x93a9f8 and fifty records of 0x18 bytes at 0x93a060 cleared. eax is left at the end of
// the records.
static uint32_t LR_CDECL clear_93a060(void) {
    W(0x93a9f8) = 0;
    uint32_t a;
    for (a = 0x93a064; a < 0x93a514; a += 0x18) {
        W(a - 4) = 0, W(a) = 0, W(a + 4) = 0, W(a + 0xc) = 0, W(a + 8) = 0, W(a + 0x10) = 0;
    }
    return VA(a);
}

// 0x523b50 (game_interlude's tail, which nothing reaches: interlude.c's header): on turn 75 the chapter (0x5230e0(1, 0,
// 1, 0)) when the player's 0x5b9f20 test with 0x9a4d2c passes; then, once a game (the faction's flag 0x2000), when
// 0x5ac680 says so, the faction's noun and adjective put in text slots 0 and 1 with their gender words and the message
// 0x68b58c / 0x68b57c (popp).
static void LR_CDECL interlude_tail(void) {
    if (W(0x9a64d4) == 0x4b && FN_C(0x5b9f20, int, int, int)(W(0x9a4d2c), W(0x939284)))
        FN_C(0x5230e0, void, int, int, int, int)(1, 0, 1, 0);
    if (!FN_C(0x5ac680, int, int)(W(0x939284))) return;
    int f = W(0x939284);
    uint32_t *flags = game_at(0x96c9e0 + 0x20cc * (uint32_t)f);
    if (*flags & 0x2000) return;
    *flags |= 0x2000;
    W(0x9bbff0) = 0;
    W(0x9bbfec) = W(0x946a50 + 0x59c * (uint32_t)f);
    FN_C(0x625ec0, void, int, uint32_t, int, int)(0, VA(0x946a9c + 0x59c * (uint32_t)f), -1, -1);
    f = W(0x939284);
    W(0x9bbff0) = 0;
    W(0x9bbfec) = W(0x946a50 + 0x59c * (uint32_t)f);
    FN_C(0x625ec0, void, int, uint32_t, int, int)(1, VA(0x946a84 + 0x59c * (uint32_t)f), -1, -1);
    FN_C(0x48c0a0, void, uint32_t, uint32_t, int, uint32_t, int)(WU(0x691b0c), VA(0x68b58c), 0, VA(0x68b57c), 0);
}

// 0x524210 (no caller): one step of a pending sea level change (0x9a67d8, by 0x9a67cc a call out of 0x9a67d0): the level
// (0x94987c) one up or down, the map fixed up (0x5c5a30) and drawn (0x46b190(1)), and the matching message (0x68b5a4 /
// 0x68b594 rising, 0x68b5c0 / 0x68b5b0 falling). eax: 0 with no change pending, the change while the count runs, else
// popp's answer.
static uint32_t LR_CDECL sea_level_step(void) {
    int32_t n = W(0x9a67d8);
    if (!n) return 0;
    int32_t acc = W(0x9a67d4) + W(0x9a67cc);
    W(0x9a67d4) = acc;
    if (acc < W(0x9a67d0)) return (uint32_t)n;
    W(0x9a67d4) = acc - W(0x9a67d0);
    int s = n > 0 ? 1 : -1;
    W(0x9a67d8) = n - s;
    W(0x94987c) += s;
    FN_C(0x5c5a30, void, void)();
    FN_C(0x46b190, void, int)(1);
    if (s > 0) return FN_C(0x48c0a0, uint32_t, uint32_t, uint32_t, int, uint32_t, int)(WU(0x691b0c), VA(0x68b5a4), 0, VA(0x68b594), 0);
    return FN_C(0x48c0a0, uint32_t, uint32_t, uint32_t, int, uint32_t, int)(WU(0x691b0c), VA(0x68b5c0), 0, VA(0x68b5b0), 0);
}

// 0x5242c0 (the demo screen's button draw, helpers.c's class): the lit or plain Sprite (+0xa74, 0x2c bytes each, by the
// toggle at 0xa18) drawn into the window's Buffer at the rectangle's corner (0x5e4b4a, stdcall), and the rectangle
// (0xa44) copied to the screen (0x5d5930); its answer left in eax.
static uint32_t LR_THIS demo_draw_button(uint8_t *w) {
    uint8_t *buf = w ? w + 0x444 : NULL;
    int lit = U32(w, 0xa18) == 0;
    uint8_t *spr = w + lit * 0x2c + 0xa74;
    FN_S(0x5e4b4a, void, void *, uint32_t, uint32_t, uint32_t, int, int)(buf, U8(spr, 8), U32(w, 0xa44), U32(w, 0xa48), 1, 1);
    return FN_T(0x5d5930, uint32_t, void *, void *)(w, w + 0xa44);
}

// 0x524320 (the demo screen's blink): the toggle at 0xa18 switched, then the window's slot 0xf8 (a tail jump).
static uint32_t LR_THIS demo_blink(uint8_t *w) {
    U32(w, 0xa18) = U32(w, 0xa18) == 0;
    return ((uint32_t(LR_THIS *)(void *))(*(void ***)w)[0xf8 / 4])(w);
}

// 0x529e70 (a hotseat wait like net_control_turn's, no caller): the turn words cleared and set (0x939294 0, 0x939298 1),
// the Console out of unit mode (set_view(0)), the Commlink panel drawn (0x479330(0)), the player's bit put in 0x93e8ec;
// then, until the game is quitting, the leave word 0x93a950 is set or the faction moving (0x9a6820) is the player: the
// turn word set, the daemon's wait (0x530360), and as host (0x93e8c0) the next human found (0x52dbf0) unless the faction
// moving is a human (its 0x9a64e8 bit) not marked away (0x9a64e9). Both turn words cleared at the end.
static void LR_CDECL hotseat_wait(void) {
    W(0x939294) = 0;
    W(0x939298) = 1;
    FN_T(0x511480, void, void *, int)(game_at(0x9156b0), 0);
    FN_T(0x479330, void, void *, int)(game_at(0x7fd648), 0);
    W(0x93e8ec) |= (int32_t)(1u << (W(0x939284) & 31));
    if (!W(0x9b2068)) {
        do {
            if (W(0x93a950)) break;
            if (W(0x9a6820) == W(0x939284)) break;
            W(0x939294) = 1;
            FN_T(0x530360, void, void *)(game_at(0x93cd90));
            if (W(0x93e8c0)) {
                int f = W(0x9a6820);
                uint8_t bit = (uint8_t)(1u << (f & 31));
                if (f <= 0 || !(B(0x9a64e8) & bit) || !(B(0x9a64e9) & bit)) FN_C(0x52dbf0, void, void)();
            }
        } while (!W(0x9b2068));
    }
    W(0x939294) = 0;
    W(0x939298) = 0;
}

// 0x52a980 (no caller): every record of the second unit array (512 of 0x34 bytes, flags byte at 0x9ab898, the byte two
// before it) unmarked (flag 1 cleared) and emptied (0xff), and its two counts (0x9a64c8, 0x9a64cc) cleared. Answers 0.
static uint32_t LR_CDECL veh2_clear(void) {
    for (uint32_t a = 0x9ab898; a < 0x9b2098; a += 0x34) {
        B(a) &= 0xfe;
        B(a - 2) = 0xff;
    }
    W(0x9a64c8) = 0;
    W(0x9a64cc) = 0;
    return 0;
}

// 0x52db70 (no caller): in a network turn (0x9a681c bit 0x10) not forced (0x93a938), whether the faction moving is the
// player.
static int LR_CDECL net_is_my_turn(void) {
    if (!(B(0x9a681c) & 0x10)) return 0;
    if (W(0x93a938)) return 0;
    return W(0x9a6820) == W(0x939284);
}

// 0x52dca0 (no caller): a deleted-unit list of 24 entries of 0x3c bytes emptied (each first byte 0xff, its word at 8
// cleared) and its round (0x5a0) cleared. Answers `this`.
static void *LR_THIS del_list_clear(uint8_t *l) {
    U32(l, 0x5a0) = 0;
    for (int i = 0; i < 24; i++) {
        U8(l, i * 0x3c) = 0xff;
        U16(l, i * 0x3c + 8) = 0;
    }
    return l;
}

// 0x5391a0 (no caller): a line read from the open text (0x5fd570), and the text buffer 0x9b86a0 emptied and filled from
// it (0x625880 with the line 0x9b7d00).
static uint32_t LR_CDECL read_line_to_buffer(void) {
    FN_C(0x5fd570, void, void)();
    uint32_t line = WU(0x9b7d00);
    B(0x9b86a0) = 0;
    return FN_C(0x625880, uint32_t, uint32_t, uint32_t)(line, VA(0x9b86a0));
}

// 0x539970 (no caller): when the comm window (0x733990) is up, its 0x43fa90 and its rectangle 0x735a84 copied to the
// screen (0x5d5930). eax: 0 when it is not up, else the copy's answer.
static uint32_t LR_CDECL diplo_refresh(void) {
    if (!FN_T(0x5f7e90, int, void *)(game_at(0x733990))) return 0;
    FN_T(0x43fa90, void, void *)(game_at(0x733990));
    return FN_T(0x5d5930, uint32_t, void *, void *)(game_at(0x733990), game_at(0x735a84));
}

// 0x588800 (no caller; frontend.c's pop_style_small_12): the popups' small look 1 in the 12-point fonts: the string,
// dialog and button fonts (0x6048c0, 0x609d20, 0x6049c0), the two margins 3, 0x696ee0 cleared, the three string colours
// (0x604900, 0x604930, 0x604960) from 0x68a5a4, the buttons' look word 1, the button font (0x6074b0) and text colour
// (0x607420), and the button colour 0x69704c from 0x68a5b8.
static void LR_CDECL pop_style_small_12(void) {
    W(0x6a721c) = 1;
    FN_C(0x6048c0, void, uint32_t, uint32_t, uint32_t, int)(WU(0x9403dc), WU(0x9457f4), WU(0x9457f0), 0);
    FN_C(0x609d20, void, uint32_t, uint32_t, uint32_t)(WU(0x9403dc), WU(0x9457f4), WU(0x9457f0));
    FN_C(0x6049c0, void, uint32_t, uint32_t, uint32_t)(WU(0x9403dc), WU(0x9457f4), WU(0x9457f0));
    W(0x696ed0) = 3;
    W(0x696ed4) = 3;
    W(0x696ee0) = 0;
    FN_C(0x604900, void, uint32_t, int, int, int)(WU(0x68a5a4), -1, 1, 1);
    FN_C(0x604930, void, uint32_t, int, int, int)(WU(0x68a5a4), -1, 1, 1);
    FN_C(0x604960, void, uint32_t, int, int, int)(WU(0x68a5a4), -1, 1, 1);
    W(0x697058) = 1;
    FN_C(0x6074b0, void, uint32_t, int, int)(WU(0x9403dc), 0, 0);
    FN_C(0x607420, void, int, int, int, int)(0, -1, 1, 1);
    W(0x69704c) = W(0x68a5b8);
}

// 0x588a30 (no caller; frontend.c's pop_fonts_interlude): look 4, the string and dialog fonts from the interlude fonts
// (0x945770, 0x9457fc, 0x9457f8), the button font from the 16-point ones, the two margins 2.
static void LR_CDECL pop_fonts_interlude(void) {
    W(0x6a721c) = 4;
    FN_C(0x6048c0, void, uint32_t, uint32_t, uint32_t, int)(WU(0x945770), WU(0x9457fc), WU(0x9457f8), 0);
    FN_C(0x609d20, void, uint32_t, uint32_t, uint32_t)(WU(0x945770), WU(0x9457fc), WU(0x9457f8));
    FN_C(0x6049c0, void, uint32_t, uint32_t, uint32_t)(WU(0x94576c), WU(0x94580c), WU(0x945808));
    W(0x696ed0) = 2;
    W(0x696ed4) = 2;
}

// 0x589550 (the blurb window's slot, a lone jump to the window close 0x5d4e40): a jump, so `this` and the stack go on as
// they are.
void logicrec_thunk_589550(void);
uint32_t logicrec_to_5d4e40 = 0x5d4e40;  // the image is at its own base (the hooks' bytes hold absolute addresses)
__asm__(".text\n"
        ".globl logicrec_thunk_589550\n"
        "logicrec_thunk_589550:\n"
        "  jmp *logicrec_to_5d4e40\n");

// 0x58fd70 (no caller; the lock table's helpers are netwrap.c's): a lock entry emptied (owner and key -1, count 0).
static void LR_THIS lock_entry_clear(uint32_t *e) {
    e[2] = 0;
    e[1] = 0xffffffff;
    e[0] = 0xffffffff;
}

// 0x59a320 (the path finder's close, no caller): its three tables freed (the CRT's free, 0x644ef2) and their pointers
// cleared. eax: free's answer for the last table, or 0 when it had none.
static uint32_t LR_THIS path_close(uint32_t *p) {
    if (p[0]) FN_C(0x644ef2, uint32_t, uint32_t)(p[0]);
    if (p[1]) FN_C(0x644ef2, uint32_t, uint32_t)(p[1]);
    uint32_t r = p[2];
    if (r) r = FN_C(0x644ef2, uint32_t, uint32_t)(r);
    p[0] = 0;
    p[2] = 0;
    p[1] = 0;
    return r;
}

// 0x59d230 (no caller): a BasePop's combined widget (0x21d0) given the item 0x6900c4 with the id -2 (0x612a70).
static uint32_t LR_THIS basepop_item_m2(uint8_t *bp) {
    return FN_T(0x612a70, uint32_t, void *, uint32_t, int)(bp + 0x21d0, VA(0x6900c4), -2);
}

// 0x5ad9a0 (the replay window's close, no caller): the window closed (0x5d4e40), its Time (0x2320) stopped (0x470f70) and
// its record block (0x2324) freed and cleared. eax: free's answer, or 0 with no block.
static uint32_t LR_THIS replay_close(uint8_t *w) {
    FN_T(0x5d4e40, void, void *)(w);
    FN_T(0x470f70, void, void *)(w + 0x2320);
    uint32_t p = U32(w, 0x2324);
    if (!p) return 0;
    uint32_t r = FN_C(0x644ef2, uint32_t, uint32_t)(p);
    U32(w, 0x2324) = 0;
    return r;
}

// save_map (0x5abb90, the editor's Save Map): the Windows file dialog's wrapper (0x634be0, on the frame) given the map
// name 0x94a2bc as its file, the maps' folder 0x691b3c, the filter "*." with the folder's extension and the title label
// 0x678 (0x634db0), and run (0x634c30, the Save dialog); the input waiting flushed (0x5fcbb0). A name chosen ("?" means
// the text buffer's) is the map's new name without its extension (0x94a2bc, 0x4b characters), the "Latest Map"
// preference, and the map written (0x5a9b20). The wrapper is taken apart (0x634c20), whose answer is left in eax.
struct save_map_frame {
    uint8_t dlg[0x51c];
    char base[0x100];    // ebp-0x30c
    char filter[0x100];  // ebp-0x20c
    char name[0x100];    // ebp-0x10c
};
static uint32_t LR_CDECL save_map(void) {
    struct save_map_frame f;
    FN_T(0x634be0, void, void *)(f.dlg);
    FN_T(0x634ed0, void, void *, uint32_t)(f.dlg, VA(0x94a2bc));
    FN_T(0x634e80, void, void *, uint32_t)(f.dlg, WU(0x691b3c));
    f.filter[0] = 0;
    FN_C(0x645470, void, char *, uint32_t)(f.filter, VA(0x690f50));
    FN_C(0x645470, void, char *, uint32_t)(f.filter, WU(0x691b3c));
    uint32_t title = FN_T(0x6169a0, uint32_t, void *, uint32_t)(game_at(0x9b90d8), U32(*(uint8_t **)game_at(0x9b90f8), 0x678));
    FN_T(0x634db0, void, void *, char *, uint32_t)(f.dlg, f.filter, title);
    const char *chosen = FN_T(0x634c30, const char *, void *)(f.dlg);
    FN_C(0x5fcbb0, void, void)();
    if (chosen) {
        FN_C(0x645460, void, char *, const char *)(f.name, chosen);
        if (!FN_C(0x645660, int, char *, uint32_t)(f.name, VA(0x690f54))) FN_C(0x645460, void, char *, uint32_t)(f.name, VA(0x9b86a0));
        FN_C(0x645460, void, char *, char *)(f.base, f.name);
        char *dot = FN_C(0x645dd0, char *, char *, int)(f.base, '.');
        if (dot) *dot = 0;
        FN_C(0x645e90, void, uint32_t, char *, int)(VA(0x94a2bc), f.base, 0x4b);
        FN_C(0x59e510, void, uint32_t, char *)(VA(0x690f58), f.base);
        FN_C(0x5a9b20, void, char *)(f.name);
    }
    return FN_T(0x634c20, uint32_t, void *)(f.dlg);
}

// ---- The network file transfer (0x52ed40) ---------------------------------------------------------------------------
//
// net_file_transfer (0x52ed40, thiscall on the NetDaemon; called from net_start's network branch when a saved game or a
// map file is to be shared): the host sends every file of the game's folder to the other players, a client takes them
// into a folder of its own. Its frame is rebuilt byte for byte (`fr`, by the original's ebp offsets), since the packets
// it sends are built there and their unset bytes go out as they are; the mfile at ebp-0x44 is the frame object the
// recorder compares pointers by.
#define FR(off) (fr + 0x5d4 + (off))
#define F32(off) (*(uint32_t *)FR(off))
typedef int(LR_THIS *poll_fn)(void *nd, uint32_t *a, uint32_t *b);
typedef void(LR_THIS *handle_fn)(void *nd, int msg, uint32_t b, uint32_t a);
typedef void(LR_THIS *send_fn)(void *nd, void *pkt, int size, int c);
typedef uint32_t(LR_STD *imp1_fn)(uint32_t);
typedef uint32_t(LR_STD *imp2_fn)(uint32_t, uint32_t);
typedef uint32_t(LR_STD *imp3_fn)(uint32_t, uint32_t, uint32_t);
#define IMP(slot, t) (*(t *)game_at(slot))
enum { NETD = 0x93cd90, NT_CANCEL = 0x93e96c, NT_RECS = 0x93e970, NT_ACKS = 0x93f7a0, NT_STAGE = 0x93f79c, NT_PLAYERS = 0x93d4f8,
       NT_FOLDER = 0x9b2078, NT_NAME = 0x93ac88 };

// The network library's poll (0x630a00) and, for a message, the handler (0x534400).
static void nt_pump_one(uint8_t *nd, uint8_t *fr) {
    int msg = ((poll_fn)game_at(0x630a00))(game_at(NETD), (uint32_t *)FR(-0x14), (uint32_t *)FR(-0x10));
    if (msg) ((handle_fn)game_at(0x534400))(nd, msg, F32(-0x10), F32(-0x14));
}
// size·1.01 (the float at 0x66ef24) as the original works it out: fild of the 64-bit size, fmul, the CRT's _ftol.
static int32_t nt_cap(uint8_t *fr) {
    int32_t r;
    __asm__ volatile("fildll (%1)\n\t"
                     "fmuls (%2)\n\t"
                     "call *%3\n"
                     : "=a"(r)
                     : "r"(FR(-0x4c)), "r"(game_at(0x66ef24)), "r"(game_at(0x6458c8))
                     : "ecx", "edx", "memory", "st");
    return r;
}
static int nt_all_at(uint8_t *nd, uint8_t level) {
    int n = W(NT_PLAYERS);
    for (int i = 0; i < n; i++)
        if (U8(nd, 0x930 + i * 0x19c) < level) return 0;
    return 1;
}
static uint32_t LR_THIS net_file_transfer(uint8_t *nd) {
    uint32_t fr_words[0x5d4 / 4];
    uint8_t *fr = (uint8_t *)fr_words;
    uint32_t sel = 0;
    F32(-0x18) = P(nd);
    F32(-0x1c) = 0;
    FN_T(0x628380, void, void *)(FR(-0x44));
    W(NT_CANCEL) = 0;
    int me = FN_T(0x4e25e0, int, void *, int)(game_at(NETD), W(0x93d4f0));
    W(NT_RECS) = (int32_t)FN_C(0x5d4510, uint32_t, uint32_t)(0x11c00);
    IMP(0x669110, imp3_fn)(0, P(FR(-0x3b4)), 0x104);
    char *slash = FN_C(0x6458a0, char *, uint8_t *, int)(FR(-0x3b4), '\\');
    if (slash) slash[1] = 0;
    if (U32(nd, 0x1b30) && W(NT_PLAYERS) > 0) {
        int i = 1;
        do {
            if (me != i) sel |= 1u << (i & 31);
            U8(nd, 0x930 + (i - 1) * 0x19c) = me == i ? 2 : 0;
            i++;
        } while (i - 1 < W(NT_PLAYERS));
    }
    if (U32(nd, 0x1b30)) {
        FR(-0x2b0)[0] = 0;
        FN_C(0x645470, void, uint8_t *, uint32_t)(FR(-0x2b0), VA(NT_FOLDER));
        uint8_t *q = FR(-0x2b0);
        if (FR(-0x2b0)[1] == ':') q = FR(-0x2b0) + FN_C(0x6453e0, int, uint8_t *)(FR(-0x3b4));
        B(NT_NAME) = 0;
        FN_C(0x645470, void, uint32_t, uint8_t *)(VA(NT_NAME), q);
        U16(FR(-0x4d0), 0) = 0xf05;
        FR(-0x4b8)[0] = 0;
        FN_C(0x645470, void, uint8_t *, uint32_t)(FR(-0x4b8), VA(NT_NAME));
        ((send_fn)game_at(0x532940))(nd, FR(-0x4d0), 0x11c, 0);
        W(NT_ACKS) = 0;
        if (sel) do nt_pump_one(nd, fr);
            while (WU(NT_ACKS) != sel);
    } else {
        if (W(NT_STAGE) != 1) do nt_pump_one(nd, fr);
            while (W(NT_STAGE) != 1);
        U16(FR(-0x6c), 0) = 0xf0f;
        F32(-0x68) = (uint32_t)me;
        FN_T(0x630080, void, void *, void *, int, uint32_t, int)(nd, FR(-0x6c), 0x20, U32(nd, 0x764), 1);
        B(NT_FOLDER) = 0;
        FN_C(0x645470, void, uint32_t, uint8_t *)(VA(NT_FOLDER), FR(-0x3b4));
        FN_C(0x645470, void, uint32_t, uint32_t)(VA(NT_FOLDER), VA(NT_NAME));
        FN_C(0x6003b0, void, uint32_t)(VA(NT_FOLDER));
    }
    IMP(0x6690e4, imp2_fn)(0x104, P(FR(-0x5d4)));
    if (!IMP(0x669114, imp1_fn)(VA(NT_FOLDER)) && !U32(nd, 0x1b30) && !FN_C(0x646829, int, uint32_t)(VA(NT_FOLDER)))
        IMP(0x669114, imp1_fn)(VA(NT_FOLDER));
    F32(-0x24) = 0;  // the files listed
    if (U32(nd, 0x1b30)) {
        uint32_t h = IMP(0x6690e0, imp2_fn)(VA(0x68c1d4), P(FR(-0x1ac)));
        F32(-0x20) = h;
        if (h) {
            uint32_t off = 0;
            do {
                if (!(FR(-0x1ac)[0] & 0x10)) {
                    uint8_t *rec = (uint8_t *)(uintptr_t)WU(NT_RECS) + off;
                    U16(rec, 0) = 0xf06;
                    U32(rec, 4) = (uint32_t)me;
                    U32(rec, 8) = 0;
                    U32(rec, 0xc) = (F32(-0x18c) + 0x800) >> 11;
                    U8(rec, 0x10) = (uint8_t)F32(-0x24);
                    U32(rec, 0x14) = F32(-0x18c);
                    uint8_t check = FN_C(0x538fe0, uint8_t, uint8_t *)(FR(-0x180));
                    rec = (uint8_t *)(uintptr_t)WU(NT_RECS) + off;
                    U8(rec, 0x11) = check;
                    U8(rec, 0x18) = 0;
                    FN_C(0x645470, void, uint8_t *, uint8_t *)(rec + 0x18, FR(-0x180));
                    ((send_fn)game_at(0x532940))(nd, (uint8_t *)(uintptr_t)WU(NT_RECS) + off, 0x11c, 0);
                    F32(-0x24)++;
                    off += 0x11c;
                }
            } while (IMP(0x669118, imp2_fn)(F32(-0x20), P(FR(-0x1ac))));
            h = F32(-0x20);
        }
        U16(FR(-0x6c), 0) = 0xf07;
        F32(-0x64) = 2;
        ((send_fn)game_at(0x532940))(nd, FR(-0x6c), 0x20, 0);
        IMP(0x66911c, imp1_fn)(h);
        do {
            FN_C(0x5fcb60, void, void)();
            nt_pump_one(nd, fr);
        } while (!nt_all_at(nd, 1));
        int left = 0;
        for (uint32_t k = 0; k < F32(-0x24); k++)
            if (U32((uint8_t *)(uintptr_t)WU(NT_RECS), k * 0x11c + 8)) left++;
        F32(-0x34) = (uint32_t)left;
        uint8_t *buf = (uint8_t *)(uintptr_t)FN_C(0x5d4510, uint32_t, uint32_t)(0x820);
        U16(buf, 0) = 0xf0b;
        F32(-0x14) = 0;
        if ((int32_t)F32(-0x24) > 0) {
            F32(-0x28) = 0;
            uint32_t i = 0;
            do {
                if (IMP(0x669330, imp1_fn)(0x1b) & 0x8000) {
                    W(NT_CANCEL) = 1;  // escape: the chunk buffer is not freed
                    goto end;
                }
                uint8_t *rec = (uint8_t *)(uintptr_t)WU(NT_RECS) + F32(-0x28);
                uint32_t mask = U32(rec, 8);
                F32(-0x10) = mask;
                if (mask) {
                    FN_C(0x625ec0, void, int, uint8_t *, int, int)(0, rec + 0x18, -1, -1);
                    int n = (int)F32(-0x34);
                    F32(-0x34) = (uint32_t)(n - 1);
                    FN_C(0x625e30, void, int, int)(0, n);
                    W(0x6a721c) = 6;
                    FN_C(0x6272f0, void, void)();
                    FN_C(0x5bf420, void, uint32_t, uint32_t, int, int)(WU(0x691b0c), VA(0x68c1d8), 0x214200, 0);
                    W(0x6a721c) = 0;
                    U32(buf, 8) = i;
                    if (F32(-0x1c)) FN_T(0x62edb0, void, void *, uint32_t)(nd, F32(-0x1c));
                    F32(-0x1c) = FN_T(0x62ed40, uint32_t, void *, uint32_t)(nd, VA(0x68c1e4));
                    for (int j = 1; j < 8; j++)
                        if (mask & (1u << j)) FN_T(0x62edd0, void, void *, uint32_t, uint32_t)(nd, F32(-0x1c), U32(nd, 0x928 + (j - 1) * 0x19c));
                    if (FN_T(0x628430, int, void *, uint8_t *, int)(FR(-0x44), (uint8_t *)(uintptr_t)WU(NT_RECS) + F32(-0x28) + 0x18, 1)) {
                        F32(-0x4c) = IMP(0x669130, imp2_fn)(F32(-0x40), 0);
                        F32(-0x48) = 0;
                        int32_t cap = nt_cap(fr);
                        F32(-0x2c) = (uint32_t)cap;
                        uint8_t *out = (uint8_t *)(uintptr_t)FN_C(0x5d4510, uint32_t, uint32_t)((uint32_t)cap);
                        F32(-0x20) = P(out);
                        uint32_t size = IMP(0x669130, imp2_fn)(F32(-0x40), 0);
                        FN_C(0x634280, void, uint8_t *, uint32_t *, uint32_t, uint32_t)(out, (uint32_t *)FR(-0x2c), F32(-0x44), size);
                        U32(buf, 4) = F32(-0x2c);
                        uint8_t *end = out + F32(-0x2c), *pp = out;
                        F32(-0x10) = P(end);
                        uint32_t chunk = 0;
                        if ((int32_t)(end - pp) >= 0x800) {
                            int32_t rem = (int32_t)(end - pp);
                            do {
                                FN_C(0x5fcb60, void, void)();
                                FN_C(0x645930, void, uint8_t *, uint8_t *, int)(buf + 0x20, pp, 0x800);
                                rem -= 0x800;
                                pp += 0x800;
                                U32(buf, 0xc) = chunk++;
                                FN_T(0x62eea0, void, void *, uint8_t *, int, uint32_t, int)(nd, buf, 0x820, F32(-0x1c), 1);
                            } while (rem >= 0x800);
                        }
                        U32(buf, 0xc) = chunk;
                        if (end > pp) {
                            int n2 = (int)(end - pp);
                            FN_C(0x645930, void, uint8_t *, uint8_t *, int)(buf + 0x20, pp, n2);
                            FN_T(0x62eea0, void, void *, uint8_t *, int, uint32_t, int)(nd, buf, n2 + 0x20, F32(-0x1c), 1);
                        }
                        FN_T(0x6287c0, void, void *)(FR(-0x44));
                        if (F32(-0x20)) FN_C(0x644ef2, void, uint32_t)(F32(-0x20));
                    }
                }
                i = ++F32(-0x14);
                F32(-0x28) += 0x11c;
            } while ((int32_t)i < (int32_t)F32(-0x24));
        }
        if (buf) FN_C(0x644ef2, void, uint8_t *)(buf);
        do {
            if (IMP(0x669330, imp1_fn)(0x1b) & 0x8000) break;
            nt_pump_one(nd, fr);
            FN_C(0x5fcb60, void, void)();
        } while (!nt_all_at(nd, 2));
        U16(FR(-0x6c), 0) = 0xf07;
        F32(-0x64) = 3;
        ((send_fn)game_at(0x532940))(nd, FR(-0x6c), 0x20, 0);
    } else if (W(NT_STAGE) != 3) {
        do {
            if (W(NT_CANCEL)) break;
            if (IMP(0x669330, imp1_fn)(0x1b) & 0x8000) {
                W(NT_CANCEL) = 1;
                FN_C(0x6272f0, void, void)();
                break;
            }
            FN_C(0x5fcb60, void, void)();
            nt_pump_one(nd, fr);
        } while (W(NT_STAGE) != 3);
    }
end:
    FN_C(0x6272f0, void, void)();
    FN_C(0x5fcbb0, void, void)();
    IMP(0x669114, imp1_fn)(P(FR(-0x5d4)));
    if (WU(NT_RECS)) FN_C(0x644ef2, void, uint32_t)(WU(NT_RECS));
    W(NT_RECS) = 0;
    W(NT_STAGE) = 0;
    uint32_t r = WU(NT_CANCEL);
    FN_T(0x6283e0, void, void *)(FR(-0x44));
    return r;
}

// ---- The DirectPlay session dialogs ------------------------------------------------------------------------------------
//
// The key list (class 0x66eb20, a StringStruct ring with a virtual base 0x20 bytes on) and the network lists are walked
// with the inlined cursor seek every list of StringStruct's family uses: to place i, from the head, back |i| links
// (+0x10) for a negative i (when |i| is not past the count; the index is then count + i), on i links (+0xc) otherwise
// (when i is not past the last); the cursor (+0xc of the list) and index (+0x14) are set. A node's data is at +8, its
// text at the data's +4.
static void list_seek(uint8_t *l, int i) {
    int count = (int)U32(l, 0x10);
    if (i > count - 1) return;
    U32(l, 0xc) = U32(l, 8);
    if (i < 0) {
        int t = i < 0 ? -i : i;
        if (t > count) return;
        for (; t > 0; t--) U32(l, 0xc) = U32((uint8_t *)(uintptr_t)U32(l, 0xc), 0x10);
        U32(l, 0x14) = (uint32_t)(count + i);
    } else {
        for (int k = i; k > 0; k--) U32(l, 0xc) = U32((uint8_t *)(uintptr_t)U32(l, 0xc), 0xc);
        U32(l, 0x14) = (uint32_t)i;
    }
}
// The cursor's text (the original reads through a null head as through 0: never reached with a cursor set).
static uint32_t list_text(uint8_t *l) {
    uint8_t *cur = (uint8_t *)(uintptr_t)U32(l, 0xc);
    if (!cur) return 0;
    uint8_t *data = U32(l, 8) ? (uint8_t *)(uintptr_t)U32(cur, 8) : NULL;
    return U32(data, 4);
}
static uint32_t list_data(uint8_t *l) { return U32(l, 8) ? U32((uint8_t *)(uintptr_t)U32(l, 0xc), 8) : 0; }

// 0x4e26e0 (thiscall on the Jackal object, one word: where to say "e-mail game"): the service dialog. The key list is
// built on the frame (its base constructor 0x401660, the list head 0x9b3374 kept and cleared meanwhile); with no
// DirectPlay (0x6e0) it answers 7, with no BasePop from the factory (0x696ecc) 4. The services are enumerated into the
// list (0x62e250; its failure is the answer), the popup started (0x601bf0, NETCONNECT's label), the services added as
// items (0x612a70) after the cursor is put on the last, and with `email` set the play-by-e-mail line (label 0x1128, id
// 9999). The popup's answer: cancel (-1) answers 1, the e-mail line sets the word and answers 0, a service is opened
// (0x62e2a0) and its answer is the answer. The BasePop is deleted (slot 0 with 1) and the list taken apart.
static uint32_t LR_THIS net_service_dialog(uint8_t *jk, uint32_t *email) {
    uint32_t fw[0x40 / 4];
    uint8_t *fr = (uint8_t *)fw + 0x40;  // fr[-0x40] .. fr[-1], the original's ebp-0x40 .. ebp-1
    uint8_t *list = fr - 0x40;
    U32(fr, -0x10) = 0;
    U32(fr, -0x14) = P(jk);
    U32(fr, -0x3c) = VA(0x66eb28);
    U32(fr, -0x1c) = VA(0x6693ac);
    U32(fr, -0x18) = WU(0x9b3374);
    W(0x9b3374) = 0;
    U32(fr, -0x10) = 1;
    FN_T(0x401660, void, void *, int)(list, 0);
    uint32_t vb = U32(list, 4);
    U32(list, 0) = VA(0x66eb20);
    U32(fr, (int32_t)U32((uint8_t *)(uintptr_t)vb, 4) - 0x3c) = VA(0x66eb1c);
    if (email) *email = 0;
    if (!U32(jk, 0x6e0)) {
        FN_T(0x4e3730, void, void *)(fr - 0x1c);
        W(0x9b3374) = (int32_t)U32(fr, -0x18);
        return 7;
    }
    uint8_t *bp = (*(uint8_t * (LR_CDECL **)(void))game_at(0x696ecc))();
    if (!bp) {
        FN_T(0x4e3730, void, void *)(fr - 0x1c);
        W(0x9b3374) = (int32_t)U32(fr, -0x18);
        return 4;
    }
    uint32_t r = FN_T(0x62e250, uint32_t, void *, void *)(jk, list);
    if (!r) r = FN_T(0x601bf0, uint32_t, void *, uint32_t, uint32_t, int, int, int, int)(bp, VA(0x689238), VA(0x689228), -1, 0, 0x42, 0);
    if (!r) {
        list_seek(list, -1);
        for (int i = 0; i < (int)U32(list, 0x10); i++) {
            FN_T(0x402500, void, void *)(list);
            FN_T(0x612a70, void, void *, uint32_t, int)(bp + 0x21d0, list_text(list), i);
        }
        if (email) {
            uint32_t label = FN_T(0x6169a0, uint32_t, void *, uint32_t)(game_at(0x9b90d8), U32(*(uint8_t **)game_at(0x9b90f8), 0x1128));
            FN_T(0x612a70, void, void *, uint32_t, int)(bp + 0x21d0, label, 9999);
        }
        int pick = FN_T(0x602600, int, void *, int, int)(bp, 0, 0);
        if (pick == -1) r = 1;
        else if (pick == 9999) {
            r = 0;
            if (email) *email = 1;
        } else {
            list_seek(list, pick);
            r = FN_T(0x62e2a0, uint32_t, void *, uint32_t)((void *)(uintptr_t)U32(fr, -0x14), list_data(list));
        }
    }
    ((void(LR_THIS *)(void *, int))(*(void ***)bp)[0])(bp, 1);
    vb = U32(list, 4);
    U32(list, 0) = VA(0x66eb20);
    U32(fr, (int32_t)U32((uint8_t *)(uintptr_t)vb, 4) - 0x3c) = VA(0x66eb1c);
    FN_T(0x402970, void, void *)(list);
    U32(list, 0x14) = 0;
    FN_T(0x4016c0, void, void *)(fr - 0x24);
    W(0x9b3374) = (int32_t)U32(fr, -0x18);
    return r;
}

// The Popup on a session dialog's frame (0x5390 bytes): built by 0x4048a0 and taken apart inline, member by member, as
// the original's destructor does. `members` 0 takes its two button groups apart through their destructor (0x406880),
// 1 inlines that destructor (the ListBox part's vtables put back, 0x607da0 and 0x607040), as the create dialog's success
// path does.
static void session_popup_dtor(uint8_t *p, int inline_groups) {
    U32(p, 0) = VA(0x6695c8);
    U32(p, 0x444) = VA(0x6695c0);
    FN_T(0x404900, void, void *)(p);
    U32(p, 0x3230) = VA(0x669d58);
    U32(p, 0x3674) = VA(0x669d50);
    FN_T(0x605370, void, void *)(p + 0x3230);
    if (!inline_groups) {
        FN_T(0x406880, void, void *)(p + 0x4828);
        FN_T(0x406880, void, void *)(p + 0x3cdc);
    } else {
        U32(p, 0x4828) = VA(0x669754);
        U32(p, 0x4c6c) = VA(0x66974c);
        FN_T(0x607da0, void, void *)(p + 0x4828);
        FN_T(0x607040, void, void *)(p + 0x4828);
        U32(p, 0x3cdc) = VA(0x669754);
        U32(p, 0x4120) = VA(0x66974c);
        FN_T(0x607da0, void, void *)(p + 0x3cdc);
        FN_T(0x607040, void, void *)(p + 0x3cdc);
    }
    FN_T(0x5d4dd0, void, void *)(p + 0x3230);
    FN_T(0x4064d0, void, void *)(p);
}
typedef int(LR_CDECL *ask_fn)(uint32_t, uint32_t, int, int, int);

// 0x4e2a30 (thiscall, no caller but 0x4e29e0 and 0x4e31e0): create a session. The session and player names read from
// the preferences (0x59d980) into 0x9bb5e8 and 0x9bb6e8, then asked for (0x5bf3c0) until both are given (a missing one
// says so, 0x5bf330) or the question is cancelled (answers 0). Both kept in the preferences (0x59e510), the session made
// (0x62eaa0 with 7 players) and joined (0x62e540); a failure answers 0, success the player's id (0x93d4f0).
static uint32_t LR_THIS net_session_create(void *jk) {
    (void)jk;
    uint8_t p[0x5380] __attribute__((aligned(4)));
    FN_T(0x4048a0, void, void *)(p);
    FN_C(0x59d980, void, uint32_t, uint32_t, int)(VA(0x689268), VA(0x689264), 0);
    FN_C(0x645460, void, uint32_t, uint32_t)(VA(0x9bb5e8), WU(0x9b7d00));
    FN_C(0x59d980, void, uint32_t, uint32_t, int)(VA(0x689278), VA(0x689274), 0);
    FN_C(0x645460, void, uint32_t, uint32_t)(VA(0x9bb6e8), WU(0x9b7d00));
    int r = ((ask_fn)game_at(0x5bf3c0))(VA(0x689298), VA(0x689284), 0x1f, 0x44, 0);
    for (;;) {
        if (r == -1) {
            session_popup_dtor(p, 0);
            return 0;
        }
        if (!B(0x9bb5e8)) FN_C(0x5bf330, void, uint32_t, uint32_t, int)(VA(0x6892b8), VA(0x6892a0), 0);
        else if (!B(0x9bb6e8)) FN_C(0x5bf330, void, uint32_t, uint32_t, int)(VA(0x6892d8), VA(0x6892c0), 0);
        else break;
        r = ((ask_fn)game_at(0x5bf3c0))(VA(0x689298), VA(0x689284), 0x1f, 0x44, 0);
    }
    FN_C(0x59e510, void, uint32_t, uint32_t)(VA(0x6892e0), VA(0x9bb5e8));
    FN_C(0x59e510, void, uint32_t, uint32_t)(VA(0x6892ec), VA(0x9bb6e8));
    uint32_t s = FN_T(0x62eaa0, uint32_t, void *, uint32_t, int, int)(game_at(NETD), VA(0x9bb5e8), 7, 0);
    if (!s || !FN_T(0x62e540, uint32_t, void *, uint32_t, uint32_t, int)(game_at(NETD), s, VA(0x9bb6e8), 0)) {
        session_popup_dtor(p, 0);
        return 0;
    }
    uint32_t id = WU(0x93d4f0);
    session_popup_dtor(p, 1);
    return id;
}

// 0x4e2e50 (thiscall on the NetDaemon): join a session. The player name read from the preferences and asked for (a
// cancel answers 0) and kept; then, until a session is chosen: the daemon's session list (0x144c) emptied and filled
// (0x62e420); with none, the "no sessions" question (0x5bf330), whose second answer (0x9bc070 1) looks again and any
// other cancels (answers 0); else the popup started (0x406380) with a line per session (the cursor first put on the
// last); its refresh button (0x3100 of the Popup) looks again, a cancel answers 0, a pick joins that session
// (0x62e540) and its answer is the answer. The list is emptied at the end.
static uint32_t LR_THIS net_session_join(uint8_t *nd) {
    uint8_t p[0x5380] __attribute__((aligned(4)));
    FN_T(0x4048a0, void, void *)(p);
    FN_C(0x59d980, void, uint32_t, uint32_t, int)(VA(0x6892fc), VA(0x6892f8), 0);
    FN_C(0x645460, void, uint32_t, uint32_t)(VA(0x9bb5e8), WU(0x9b7d00));
    if (((ask_fn)game_at(0x5bf3c0))(VA(0x689318), VA(0x689308), 0x1f, 0x44, 0) == -1) {
        U32(p, 0) = VA(0x6695c8);
        U32(p, 0x444) = VA(0x6695c0);
        FN_T(0x404900, void, void *)(p);
        goto cancelled;
    }
    FN_C(0x59e510, void, uint32_t, uint32_t)(VA(0x689320), VA(0x9bb5e8));
    uint8_t *l = nd + 0x144c;
    int pick;
    for (;;) {
        FN_T(0x402970, void, void *)(l);
        U32(l, 0x14) = 0;
        U32(l, 0x18) = 0;
        FN_T(0x62e420, void, void *, void *, int)(game_at(NETD), l, 0);
        if (!U32(nd, 0x145c)) {
            FN_C(0x5bf330, void, uint32_t, uint32_t, int)(VA(0x68934c), VA(0x68932c), 0);
            if (W(0x9bc070) != 1) {
                U32(p, 0) = VA(0x6695c8);
                U32(p, 0x444) = VA(0x6695c0);
                FN_T(0x404900, void, void *)(p);
                goto cancelled;
            }
            continue;
        }
        FN_T(0x406380, void, void *, uint32_t, uint32_t, int, int, int, int)(p, VA(0x689368), VA(0x689354), -1, 0, 0x42, 0);
        list_seek(l, -1);
        for (int i = 0; i < (int)U32(nd, 0x145c); i++) {
            FN_T(0x402500, void, void *)(l);
            FN_T(0x612a70, void, void *, uint32_t, int)(p + 0x21d0, list_text(l), i);
        }
        pick = FN_T(0x602600, int, void *, int, int)(p, 0, 0);
        if (pick < 0) break;
        if (U32(p, 0x3100) == 1) continue;
        break;
    }
    uint32_t r = 0;
    if (pick >= 0) {
        list_seek(l, pick);
        r = FN_T(0x62e540, uint32_t, void *, uint32_t, uint32_t, int)(game_at(NETD), list_data(l), VA(0x9bb5e8), 0);
    }
    FN_T(0x402970, void, void *)(l);
    U32(l, 0x14) = 0;
    session_popup_dtor(p, 0);
    return r;
cancelled:
    FN_T(0x406e60, void, void *)(p + 0x3230);
    FN_T(0x4064d0, void, void *)(p);
    return 0;
}

// ---- The scratch states the cases set up ------------------------------------------------------------------------------

// The eight map windows' pointers (0x7d3c3c) aimed at the scratch object (window i at +0x40·i), with their flags
// (0x1dd70) and "on" words (0x1dd74) set by the round; a round leaves window 5 empty.
static void setup_maps(struct lr_ctx *x) {
    static const uint32_t flags[4] = {0x400000, 0x40000, 0xc40000, 0x1800};
    for (uint32_t i = 0; i < 8; i++) {
        uint8_t *mw = x->obj + 0x40 * i;
        W(0x7d3c3c + 4 * i) = (int32_t)P(mw);
        U32(mw, 0x1dd70) = flags[(x->round + i) & 3] | (i << 4);
        U32(mw, 0x1dd74) = (x->round + i) & 1;
    }
    if (x->round == 2) W(0x7d3c3c + 4 * 5) = 0;
}

static void setup_prefs(struct lr_ctx *x) {
    static const uint32_t p[4] = {0x1000, 0x2000, 0x13000, 0x200000};
    static const uint32_t q[4] = {0x100, 0x300, 0, 0x200};
    W(0x9a6494) = (int32_t)p[x->round];
    W(0x9a6490) = (int32_t)q[x->round];
    setup_maps(x);
}

// The Console's words (0x939278..0x939400: unit mode, view words, survey, the cursor ring and its index) by round.
static void setup_console(struct lr_ctx *x) {
    setup_maps(x);
    W(0x939288) = x->round & 1;      // unit mode
    W(0x9392b0) = x->round >= 2;     // survey
    W(0x9392b8) = (int32_t)(x->round * 9) & 31;  // ring index (0 in round 0, so the ring wraps)
    for (int i = 0; i < 32; i++) W(0x9392c0 + 4 * i) = i * 3 + x->round, W(0x939340 + 4 * i) = i * 2 + 1;
    W(0x9392bc) = 7;
}

// The timers' gates: only round 0 has every gate open (the visibility tests' recorder answers 0 there).
static void setup_timers(struct lr_ctx *x) {
    setup_console(x);
    W(0x915620) = x->round == 3;
    W(0x9b2068) = 0;
    W(0x68f21c) = 0;
    W(0x93f660) = x->round != 2;
    W(0x703de0) = x->round & 1;
}

static void setup_quit(struct lr_ctx *x) {
    W(0x93f660) = x->round == 1 || x->round == 3;
    W(0x93a95c) = x->round >= 2;
    W(0x9a649c) = x->round & 1 ? 0x400 : 0x404;
    W(0x9a64e8) = 0x0f0f;
    W(0x939284) = 1 + x->round;
    W(0x9b2068) = 0;
}

static void setup_eot(struct lr_ctx *x) {
    U32(x->obj, 0x23be8) = x->round != 3;
    W(0x939288) = 0;
    W(0x9b2068) = 0;
    W(0x8cc248) = x->round & 1;
    W(0x93f660) = x->round == 2;
    W(0x9a64c0) = x->round == 2 ? 0 : 0x800;
}
static uint32_t on_eot(int n, uint32_t who, uint32_t ecx, uint32_t *args, uint32_t answer) {
    (void)ecx, (void)args;
    if (who == 0x51f200 && n >= 7) W(0x9b2068) = 1;
    if (who == 0x524870) return n >= 10;
    return answer;
}

static void setup_interlude(struct lr_ctx *x) {
    W(0x9a64d4) = x->round & 1 ? 0x4b : 0x4a;
    W(0x939284) = 1 + (x->round >> 1);
    W(0x96c9e0 + 0x20cc) &= ~0x2000;
    if (x->round == 3) W(0x96c9e0 + 0x20cc * 2) |= 0x2000;
    else W(0x96c9e0 + 0x20cc * 2) &= ~0x2000;
}

static void setup_sea(struct lr_ctx *x) {
    static const int32_t n[4] = {0, 3, -2, 5}, cc[4] = {1, 4, 7, 2}, d0[4] = {6, 5, 7, 9};
    W(0x9a67d8) = n[x->round];
    W(0x9a67cc) = cc[x->round];
    W(0x9a67d0) = d0[x->round];
    W(0x9a67d4) = x->round == 3 ? 1 : 3;
}

static void setup_hotseat(struct lr_ctx *x) {
    W(0x9b2068) = x->round == 3;
    W(0x93a950) = 0;
    W(0x939284) = 1;
    W(0x9a6820) = 2 + x->round;
    W(0x93e8c0) = x->round != 1;
    W(0x9a64e8) = x->round == 2 ? 0x0c0c : 0x0c;
}
static uint32_t on_hotseat(int n, uint32_t who, uint32_t ecx, uint32_t *args, uint32_t answer) {
    (void)ecx, (void)args;
    if (who == 0x530360 && n >= 5) W(0x9b2068) = 1;
    if (who == 0x52dbf0) W(0x9a6820) = (W(0x9a6820) + 1) & 7;
    return answer;
}

static void setup_net_turn(struct lr_ctx *x) {
    W(0x9a681c) = x->round & 1 ? 0x10 : 0x30;
    W(0x93a938) = x->round == 2;
    W(0x9a6820) = x->round == 3 ? 1 : 2;
    W(0x939284) = 1;
}

static void setup_session(struct lr_ctx *x) { W(0x93a95c) = 0; (void)x; }
static uint32_t on_session(int n, uint32_t who, uint32_t ecx, uint32_t *args, uint32_t answer) {
    (void)n, (void)ecx;
    // The service dialog's answer by round is its recorder's; in some rounds it makes an e-mail game.
    if (who == 0x4e26e0 && answer == 2) *(uint32_t *)(uintptr_t)args[0] = 1;
    return answer;
}

static void setup_flagword(struct lr_ctx *x) { W(0x90e998) = 5 + x->round; }

static const char *const map_names[4] = {NULL, "temp.MP", "?", "x.y.MP"};
static uint32_t on_save_map(int n, uint32_t who, uint32_t ecx, uint32_t *args, uint32_t answer) {
    (void)ecx, (void)args;
    if (who == 0x634c30) return P(map_names[(n + W(0x9a64d4)) & 3]);
    if (who == 0x6169a0) return VA(0x690f58);
    return answer;
}
static void setup_save_map(struct lr_ctx *x) {
    strcpy((char *)game_at(0x9b86a0), x->round & 1 ? "fromtext.MP" : "plain");
    W(0x9a64d4) = x->round;
    W(0x9b90f8) = (int32_t)P(x->obj);  // the label table (empty while no game script is loaded): read by offset only
}


// The network file transfer: the NetDaemon is the scratch object (0x1b30 says host, in all rounds but 2), three players,
// the player 1 + (round & 1). mem_get's blocks are in the scratch object (the records at 0x2000, the chunk buffer at
// 0x14000, the compressed file at 0x15000, the file's bytes at 0x1c000); the folder holds four entries (one a folder);
// the poll gives a message every third call and the handler moves every wait on; in round 3 Escape is held after the
// 40th call.
static int ft_next, ft_sel, ft_quiet;
static void setup_file_transfer(struct lr_ctx *x) {
    U32(x->obj, 0x1b30) = x->round != 2;
    U32(x->obj, 0x764) = 0x33;
    W(NT_PLAYERS) = 3;
    W(0x93d4f0) = 1;
    W(NT_STAGE) = 0, W(NT_ACKS) = 0, W(NT_CANCEL) = 0;
    strcpy((char *)game_at(NT_FOLDER), x->round & 1 ? "C:\\saves\\net" : "netgame");
    strcpy((char *)game_at(NT_NAME), "shared");
    ft_next = 0, ft_quiet = 0;
    for (int i = 0; i < 3; i++) U8(x->obj, 0x930 + i * 0x19c) = 0;
    int me = 1 + (x->round & 1);
    ft_sel = 0;
    for (int i = 1; i <= 3; i++)
        if (i != me) ft_sel |= 1 << i;
}
static const struct {
    const char *name;
    uint32_t attr, size;
} ft_files[4] = {{"a.sav", 0x20, 0x1900}, {"dir", 0x10, 0}, {"b.txt", 0x20, 0x300}, {"c", 0, 0}};
static void ft_fill(uint8_t *fd, int k) {
    memset(fd, 0, 0x140);
    U32(fd, 0) = ft_files[k].attr;
    U32(fd, 0x20) = ft_files[k].size;
    strcpy((char *)fd + 0x2c, ft_files[k].name);
}
static uint32_t on_file_transfer(int n, uint32_t who, uint32_t ecx, uint32_t *args, uint32_t answer) {
    uint8_t *o = (uint8_t *)lr_obj;
    switch (who) {
    case 0x4e25e0: return 1 + (lr_round & 1);
    case 0x5d4510: return P(o + (args[0] == 0x11c00 ? 0x2000 : args[0] == 0x820 ? 0x14000 : 0x15000));
    case 0x669110: strcpy((char *)(uintptr_t)args[1], "C:\\Chiron\\terranx.exe"); return 21;
    case 0x6690e4: strcpy((char *)(uintptr_t)args[1], "C:\\Chiron"); return 9;
    case 0x669114: return lr_round == 2 && n < 12 ? 0 : 1;
    case 0x646829: return 0;
    case 0x6690e0: ft_fill((uint8_t *)(uintptr_t)args[1], 0); ft_next = 1; return lr_round == 1 ? 0 : 0x77;
    case 0x669118:
        if (ft_next >= 4) return 0;
        ft_fill((uint8_t *)(uintptr_t)args[1], ft_next++);
        return 1;
    case 0x630a00:
        // A message on every third call; a loop that makes three calls a pass (the client's wait for stage 3) would never
        // see one and run until the call counter wrapped (a minute and a half a turn), so seven quiet polls in a row
        // also bring one.
        *(uint32_t *)(uintptr_t)args[0] = 0x11, *(uint32_t *)(uintptr_t)args[1] = 0x22;
        if (n % 3 == 2 || ++ft_quiet > 6) {
            ft_quiet = 0;
            return 0x40;
        }
        return 0;
    case 0x534400: {
        W(NT_ACKS) = ft_sel;
        uint8_t *recs = (uint8_t *)(uintptr_t)WU(NT_RECS);
        if (recs == o + 0x2000) U32(recs, 8) = (uint32_t)ft_sel, U32(recs, 0x11c * 2 + 8) = 0x8;
        W(NT_STAGE) = W(NT_STAGE) == 0 ? 1 : 3;
        for (int i = 0; i < 3; i++) {
            uint8_t *b = (uint8_t *)(uintptr_t)ecx + 0x930 + i * 0x19c;
            if (*b < 2) (*b)++;
        }
        return 0;
    }
    case 0x669330: return lr_round == 3 && n > 40 ? 0x8000 : 0;
    case 0x628430:
        U32((uint8_t *)(uintptr_t)ecx, 0) = P(o + 0x1c000);
        U32((uint8_t *)(uintptr_t)ecx, 4) = 0x99;
        return (n & 3) != 3;
    case 0x669130: return 0x1980;
    case 0x634280: *(uint32_t *)(uintptr_t)args[1] = 0x1234 + 0x300 * (uint32_t)lr_round; return 0;
    case 0x62ed40: return 0x55;
    }
    return answer;
}

// The session dialogs. A list's sessions or services are a ring of nodes in the scratch object (node i at 0x3000 +
// 0x20·i, its data at 0x3400 + 0x10·i, the data's text a game string).
static void fill_list(uint8_t *l, int n) {
    uint8_t *o = (uint8_t *)lr_obj;
    for (int i = 0; i < n; i++) {
        uint8_t *node = o + 0x3000 + 0x20 * i, *data = o + 0x3400 + 0x10 * i;
        U32(node, 8) = P(data);
        U32(node, 0xc) = P(o + 0x3000 + 0x20 * ((i + 1) % n));
        U32(node, 0x10) = P(o + 0x3000 + 0x20 * ((i + n - 1) % n));
        U32(data, 4) = VA(0x68925c) + (uint32_t)i;
    }
    U32(l, 8) = n ? P(o + 0x3000) : 0;
    U32(l, 0xc) = 0;
    U32(l, 0x10) = (uint32_t)n;
}
static uint32_t list_next(uint32_t ecx) {
    uint8_t *l = (uint8_t *)(uintptr_t)ecx;
    U32(l, 0xc) = U32(l, 0xc) ? U32((uint8_t *)(uintptr_t)U32(l, 0xc), 0xc) : U32(l, 8);
    return 0;
}
static void setup_service(struct lr_ctx *x) {
    U32(x->obj, 0x6e0) = !(x->round == 3 && (W(0x9a64d4) & 1));
    U32(x->obj + 0x4000, 0) = P(lr_vtable);
    x->args[0] = x->round == 1 ? 0 : P(x->obj + 0x7000);
    U32(x->obj, 0x7000) = 5;
    W(0x9b90f8) = (int32_t)P(x->obj);
}
static uint32_t on_service(int n, uint32_t who, uint32_t ecx, uint32_t *args, uint32_t answer) {
    (void)n;
    switch (who) {
    case 0x696ecc: return lr_round == 3 ? 0 : P(lr_obj + 0x4000);
    case 0x62e250: fill_list((uint8_t *)(uintptr_t)args[0], 3); return lr_round == 1 && (W(0x9a64d4) & 2) ? 5 : 0;
    case 0x402500: return list_next(ecx);
    case 0x602600: return lr_round == 0 ? 1 : lr_round == 1 ? (uint32_t)-1 : (W(0x9a64d4) & 1) ? 9999 : (uint32_t)-2;
    }
    return answer;
}
static void setup_create(struct lr_ctx *x) {
    B(0x9bb5e8) = 0, B(0x9bb6e8) = 0;
    strcpy((char *)x->obj + 0x100, x->round == 3 ? "Pref" : "");
    W(0x9b7d00) = (int32_t)P(x->obj + 0x100);
}
static uint32_t on_create(int n, uint32_t who, uint32_t ecx, uint32_t *args, uint32_t answer) {
    (void)n, (void)ecx, (void)args;
    static int asks;
    if (who == 0x4048a0) asks = 0;
    if (who == 0x5bf3c0) {
        int k = asks++;
        if (lr_round == 2) return (uint32_t)-1;
        if (lr_round == 3 && k == 1) return (uint32_t)-1;
        if (lr_round == 3) B(0x9bb6e8) = 0;
        else if (lr_round == 0 || k == 1) strcpy((char *)game_at(0x9bb5e8), "Sess"), strcpy((char *)game_at(0x9bb6e8), "Me");
        return 0;
    }
    return answer;
}
static void setup_join(struct lr_ctx *x) {
    W(0x9bc070) = 1;
    strcpy((char *)x->obj + 0x100, "Pref");
    W(0x9b7d00) = (int32_t)P(x->obj + 0x100);
}
static uint32_t on_join(int n, uint32_t who, uint32_t ecx, uint32_t *args, uint32_t answer) {
    (void)n;
    static int fills, picks;
    switch (who) {
    case 0x4048a0: fills = 0, picks = 0; return 0;
    case 0x5bf3c0: return lr_round == 3 ? (uint32_t)-1 : 0;
    case 0x62e420: fill_list((uint8_t *)(uintptr_t)args[0], fills++ == 0 && lr_round != 0 ? 0 : 2 + lr_round); return 0;
    case 0x5bf330: if (lr_round == 2) W(0x9bc070) = 0; return 0;
    case 0x402500: return list_next(ecx);
    case 0x602600:
        U32((uint8_t *)(uintptr_t)ecx, 0x3100) = picks == 0 && lr_round == 1;
        picks++;
        return lr_round == 0 && (W(0x9a64d4) & 1) ? (uint32_t)-1 : 1;
    }
    return answer;
}

// ---- The cases --------------------------------------------------------------------------------------------------------

#define NOARG_T(a) {a, 0, 0, 0, LR_RND}
#define CD(a, n) {a, 0, n, LR_CDECLK, LR_RND}
#define CON (LR_GAMEECX | LR_VOID)
#define CONSOLE 0x9156b0
#define MAPS {0x7d3c3c, 0x20}
#define CONWORDS {0x939278, 0x188}
#define MAPOBJ 0x1e000
#define TIMERWORDS {0x915620, 4}, {0x9b2068, 4}, {0x68f21c, 4}, {0x93f660, 4}, {0x703de0, 4}

static const struct lr_case lr_cases[] = {
    {0x4e09e0, 0, 0, 0, NULL, {CD(0x5abb90, 0), NOARG_T(0x458910)}, {{0}}, {{0x7ad330, 4}}, NULL},
    {0x4e29e0, 0, 0, 0, NULL, {CD(0x5bf420, 4), NOARG_T(0x4e2e50), NOARG_T(0x4e2a30)}, {{0}}, {{0}}, NULL},
    {0x4e31e0, 0, 0, 0x8000, setup_session,
     {NOARG_T(0x62e010), {0x62d8e0, 12, 3, 0, 0}, {0x4e26e0, 4, 1, 0, LR_RND}, CD(0x5bf420, 4), NOARG_T(0x4e2e50),
      NOARG_T(0x4e2a30)},
     {{0}}, {{0x93a95c, 4}}, on_session},
    {0x4e7db0, 0, 0, 0, setup_flagword, {{0}}, {{0}}, {{0x90e998, 4}}, NULL},
    {0x505d20, 0, 0, 0, NULL, {NOARG_T(0x5d7410)}, {{0}}, {{0}}, NULL},
    {0x505d30, 0, 0, 0, NULL, {NOARG_T(0x4327a0)}, {{0}}, {{0}}, NULL},
    {0x505d40, 0, 0, 0, NULL, {{0x6456e4, 16, 4, LR_CDECLK, LR_RND}}, {{0}}, {{0}}, NULL},
    {0x505d60, 0, 0, 0, NULL, {{0x6456e4, 16, 4, LR_CDECLK, LR_RND}}, {{0}}, {{0}}, NULL},
    {0x52daf0, 0, 0, 0, NULL, {{0x6456e4, 16, 4, LR_CDECLK, LR_RND}}, {{0}}, {{0}}, NULL},
    {0x55b740, 0, 0, 0, NULL, {{0x6456e4, 16, 4, LR_CDECLK, LR_RND}}, {{0}}, {{0}}, NULL},
    {0x50f630, 0, 0, 0, NULL, {NOARG_T(0x4b9ea0)}, {{0}}, {{0}}, NULL},
    {0x513fc0, LR_VOID, 0, 0x24000, setup_eot,
     {CD(0x524870, 1), CD(0x51f200, 0), NOARG_T(0x4bc6e0)}, {{0}},
     {{0x939288, 4}, {0x9b2068, 4}, {0x8cc248, 4}, {0x93f660, 4}, {0x9a64c0, 4}}, on_eot},
    {0x514990, 0, 0, 0, setup_quit,
     {CD(0x50ba30, 1), {0x5bf310, 0, 2, LR_CDECLK, 1}, CD(0x5a9eb0, 1), CD(0x5abd20, 0), NOARG_T(0x52e050),
      NOARG_T(0x5900d0), NOARG_T(0x4e25b0), CD(0x6262f0, 4)},
     {{0}},
     {{0x93f660, 4}, {0x93a95c, 4}, {0x9a649c, 4}, {0x9a64e8, 4}, {0x939284, 4}, {0x9b2068, 4}, {0x93e8c0, 0xb0}}, NULL},
    {0x514d30, 0, 0, 0, setup_quit,
     {CD(0x50ba30, 1), CD(0x5bf310, 2), CD(0x5a9eb0, 1), CD(0x5abd20, 0), NOARG_T(0x52e050), NOARG_T(0x5900d0),
      NOARG_T(0x4e25b0), CD(0x6262f0, 4)},
     {{0}},
     {{0x93f660, 4}, {0x93a95c, 4}, {0x9a649c, 4}, {0x9a64e8, 4}, {0x939284, 4}, {0x9b2068, 4}, {0x93e8c0, 0xb0},
      {0x93a948, 4}},
     NULL},
    {0x517180, 0, 0, 0, NULL, {CD(0x625ec0, 4), CD(0x48c0a0, 5)}, {{0}}, {{0}}, NULL},
    {0x51dfd0, 0, 0, 0, NULL, {{0}}, {{0}}, {{0x93a9f8, 4}, {0x93a060, 0x4b0}}, NULL},
    {0x523b50, LR_VOID, 0, 0, setup_interlude,
     {CD(0x5b9f20, 2), CD(0x5230e0, 4), {0x5ac680, 0, 1, LR_CDECLK, 1}, CD(0x625ec0, 4), CD(0x48c0a0, 5)}, {{0}},
     {{0x9a64d4, 4}, {0x939284, 4}, {0x96c9e0 + 0x20cc, 4}, {0x96c9e0 + 0x20cc * 2, 4}, {0x9bbfec, 8}}, NULL},
    {0x524210, 0, 0, 0, setup_sea, {CD(0x5c5a30, 0), CD(0x46b190, 1), CD(0x48c0a0, 5)}, {{0}},
     {{0x9a67cc, 0x10}, {0x94987c, 4}}, NULL},
    {0x5242c0, 0, 0, 0, NULL, {{0x5e4b4a, 24, 6, LR_CDECLK, LR_RND}, {0x5d5930, 4, 1, 0, LR_RND}}, {{0}}, {{0}}, NULL},
    {0x524320, 0, 0, 0, NULL, {{0}}, {{0xf8, 0, 0, LR_RND}}, {{0}}, NULL},
    {0x529e70, LR_VOID, 0, 0, setup_hotseat,
     {{0x511480, 4, 1, 0, LR_RND}, {0x479330, 4, 1, 0, LR_RND}, NOARG_T(0x530360), CD(0x52dbf0, 0)}, {{0}},
     {{0x939294, 8}, {0x93e8ec, 4}, {0x9b2068, 4}, {0x93a950, 4}, {0x9a6820, 4}, {0x939284, 4}, {0x93e8c0, 4},
      {0x9a64e8, 4}},
     on_hotseat},
    {0x52a980, 0, 0, 0, NULL, {{0}}, {{0}}, {{0x9ab894, 0x6808}, {0x9a64c8, 8}}, NULL},
    {0x52db70, 0, 0, 0, setup_net_turn, {{0}}, {{0}}, {{0x9a681c, 4}, {0x93a938, 4}, {0x9a6820, 4}, {0x939284, 4}}, NULL},
    {0x52dca0, 0, 0, 0, NULL, {{0}}, {{0}}, {{0}}, NULL},
    {0x5391a0, 0, 0, 0, NULL, {CD(0x5fd570, 0), CD(0x625880, 2)}, {{0}}, {{0x9b86a0, 4}}, NULL},
    {0x539970, 0, 0, 0, NULL, {{0x5f7e90, 0, 0, 0, LR_RND}, NOARG_T(0x43fa90), {0x5d5930, 4, 1, 0, LR_RND}}, {{0}}, {{0}}, NULL},
    {0x588800, LR_VOID, 0, 0, NULL,
     {CD(0x6048c0, 4), CD(0x609d20, 3), CD(0x6049c0, 3), CD(0x604900, 4), CD(0x604930, 4), CD(0x604960, 4),
      CD(0x6074b0, 3), CD(0x607420, 4)},
     {{0}}, {{0x6a721c, 4}, {0x696ed0, 8}, {0x696ee0, 4}, {0x697058, 4}, {0x69704c, 4}}, NULL},
    {0x588a30, LR_VOID, 0, 0, NULL, {CD(0x6048c0, 4), CD(0x609d20, 3), CD(0x6049c0, 3)}, {{0}},
     {{0x6a721c, 4}, {0x696ed0, 8}}, NULL},
    {0x589550, 0, 0, 0, NULL, {NOARG_T(0x5d4e40)}, {{0}}, {{0}}, NULL},
    {0x58fd70, LR_VOID, 0, 0, NULL, {{0}}, {{0}}, {{0}}, NULL},
    {0x59a320, 0, 0, 0, NULL, {CD(0x644ef2, 1)}, {{0}}, {{0}}, NULL},
    {0x59d230, 0, 0, 0x3000, NULL, {{0x612a70, 8, 2, 0, LR_RND}}, {{0}}, {{0}}, NULL},
    {0x5ad9a0, 0, 0, 0x2400, NULL, {NOARG_T(0x5d4e40), NOARG_T(0x470f70), CD(0x644ef2, 1)}, {{0}}, {{0}}, NULL},
    {0x5abb90, 0, 0, 0, setup_save_map,
     {{0x634be0, 0, 0, LR_BASEK, 0}, {0x634ed0, 4, 1, 0, 0}, {0x634e80, 4, 1, 0, 0}, {0x6169a0, 4, 1, 0, 0},
      {0x634db0, 8, 2, 0, 0}, {0x634c30, 0, 0, 0, 0}, CD(0x5fcbb0, 0), CD(0x59e510, 2), CD(0x5a9b20, 1),
      {0x634c20, 0, 0, 0, LR_RND}},
     {{0}}, {{0x94a2bc, 0x4c}, {0x9b86a0, 0x20}, {0x9a64d4, 4}, {0x9b90f8, 4}}, on_save_map},
    {0x52ed40, 0, 0, 0x20000, setup_file_transfer,
     {{0x628380, 0, 0, LR_BASEK, 0}, {0x4e25e0, 4, 1, 0, 0}, CD(0x5d4510, 1), {0x669110, 12, 3, LR_SLOTK | LR_CDECLK, 0},
      {0x532940, 12, 3, LR_HASHK, 0}, {0x630a00, 8, 2, 0, 0}, {0x534400, 12, 3, 0, 0}, {0x630080, 16, 4, LR_HASHK, 0},
      CD(0x6003b0, 1), {0x6690e4, 8, 2, LR_SLOTK | LR_CDECLK, 0}, {0x669114, 4, 1, LR_SLOTK | LR_CDECLK, 0}, CD(0x646829, 1),
      {0x6690e0, 8, 2, LR_SLOTK | LR_CDECLK, 0}, CD(0x538fe0, 1), {0x669118, 8, 2, LR_SLOTK | LR_CDECLK, 0},
      {0x66911c, 4, 1, LR_SLOTK | LR_CDECLK, 0}, CD(0x5fcb60, 0), {0x669330, 4, 1, LR_SLOTK | LR_CDECLK, 0}, CD(0x625ec0, 4),
      CD(0x625e30, 2), CD(0x6272f0, 0), CD(0x5bf420, 4), {0x62edb0, 4, 1, 0, 0}, {0x62ed40, 4, 1, 0, 0},
      {0x62edd0, 8, 2, 0, 0}, {0x628430, 8, 2, 0, 0}, {0x669130, 8, 2, LR_SLOTK | LR_CDECLK, 0}, CD(0x634280, 4),
      {0x62eea0, 16, 4, LR_HASHK, 0}, NOARG_T(0x6287c0), CD(0x644ef2, 1), CD(0x5fcbb0, 0), NOARG_T(0x6283e0)},
     {{0}},
     {{NT_CANCEL, 8}, {NT_STAGE, 8}, {NT_NAME, 0x104}, {NT_FOLDER, 0x104}, {0x6a721c, 4}, {NT_PLAYERS, 4}, {0x93d4f0, 4}},
     on_file_transfer},
    {0x4e26e0, 0, 0, 0x8000, setup_service,
     {{0x401660, 4, 1, LR_BASEK, 0}, {0x4e3730, 0, 0, LR_W0K, 0}, {0x696ecc, 0, 0, LR_SLOTK | LR_CDECLK, 0},
      {0x62e250, 4, 1, 0, 0}, {0x601bf0, 24, 6, 0, 0}, {0x402500, 0, 0, 0, 0}, {0x612a70, 8, 2, 0, 0},
      {0x6169a0, 4, 1, 0, LR_RND}, {0x602600, 8, 2, 0, 0}, {0x62e2a0, 4, 1, 0, LR_RND}, {0x402970, 0, 0, LR_W0K, 0},
      {0x4016c0, 0, 0, LR_W0K, 0}},
     {{0, 4, 1, 0}}, {{0x9b3374, 4}, {0x9b90f8, 4}}, on_service},
    {0x4e2a30, 0, 0, 0, setup_create,
     {{0x4048a0, 0, 0, LR_BASEK, 0}, CD(0x59d980, 3), CD(0x5bf3c0, 5), CD(0x5bf330, 3), CD(0x59e510, 2),
      {0x62eaa0, 12, 3, 0, LR_RND}, {0x62e540, 12, 3, 0, LR_RND}, {0x404900, 0, 0, LR_W0K, 0}, {0x605370, 0, 0, LR_W0K, 0},
      NOARG_T(0x406880), {0x607da0, 0, 0, LR_W0K, 0}, {0x607040, 0, 0, LR_W0K, 0}, NOARG_T(0x5d4dd0), NOARG_T(0x4064d0)},
     {{0}}, {{0x9bb5e8, 0x200}, {0x93d4f0, 4}, {0x9b7d00, 4}}, on_create},
    {0x4e2e50, 0, 0, 0x8000, setup_join,
     {{0x4048a0, 0, 0, LR_BASEK, 0}, CD(0x59d980, 3), CD(0x5bf3c0, 5), CD(0x59e510, 2), {0x402970, 0, 0, 0, 0},
      {0x62e420, 8, 2, 0, 0}, CD(0x5bf330, 3), {0x406380, 24, 6, 0, 0}, {0x402500, 0, 0, 0, 0}, {0x612a70, 8, 2, 0, 0},
      {0x602600, 8, 2, 0, 0}, {0x62e540, 12, 3, 0, LR_RND}, {0x404900, 0, 0, LR_W0K, 0}, NOARG_T(0x406e60), NOARG_T(0x4064d0),
      {0x605370, 0, 0, LR_W0K, 0}, NOARG_T(0x406880), NOARG_T(0x5d4dd0)},
     {{0}}, {{0x9bb5e8, 0x100}, {0x9bc070, 4}, {0x9b7d00, 4}}, on_join},
    // The Console's methods (console.c's code, hooked in console_module).
    {0x515600, LR_VOID, 0, MAPOBJ, setup_prefs, {CD(0x59e5d0, 1), CD(0x46b190, 1)}, {{0}},
     {{0x9a6490, 8}, {0x94b464, 8}, MAPS}, NULL},
    {0x515640, CON, CONSOLE, MAPOBJ, setup_prefs,
     {{0x5fb760, 8, 2, 0, 0}, {0x5fb7c0, 8, 2, 0, 0}, CD(0x59e5d0, 1), CD(0x46b190, 1)}, {{0}},
     {{0x9a6490, 8}, {0x94b464, 8}, MAPS}, NULL},
    {0x5156a0, CON, CONSOLE, MAPOBJ, setup_prefs,
     {{0x5fb760, 8, 2, 0, 0}, {0x5fb7c0, 8, 2, 0, 0}, CD(0x59e5d0, 1), CD(0x46b190, 1)}, {{0}},
     {{0x9a6490, 8}, {0x94b464, 8}, MAPS}, NULL},
    {0x5156f0, CON, CONSOLE, MAPOBJ, setup_prefs,
     {{0x5fb760, 8, 2, 0, 0}, {0x5fb7c0, 8, 2, 0, 0}, CD(0x59e5d0, 1), CD(0x46b190, 1)}, {{0}},
     {{0x9a6490, 8}, {0x94b464, 8}, MAPS}, NULL},
    {0x515740, LR_VOID, 0, MAPOBJ, setup_maps, {CD(0x46b190, 1)}, {{0}}, {MAPS}, NULL},
    {0x515ef0, LR_VOID, 0, MAPOBJ, setup_maps, {{0x467970, 4, 1, 0, 0}, {0x46a550, 4, 1, 0, 0}}, {{0}}, {MAPS}, NULL},
    {0x510a60, CON, CONSOLE, MAPOBJ, setup_console,
     {{0x46a550, 4, 1, 0, 0}, NOARG_T(0x46ad60), CD(0x446b40, 1), CD(0x46ae00, 0), {0x458900, 4, 1, 0, 0},
      NOARG_T(0x4b9ea0), NOARG_T(0x46fb10), {0x460dd0, 4, 1, 0, 0}, {0x4b9f90, 8, 2, 0, 0}, {0x46b310, 8, 2, 0, LR_RND}},
     {{0}}, {CONWORDS, MAPS}, NULL},
    {0x515530, CON, CONSOLE, MAPOBJ, setup_console,
     {{0x46a550, 4, 1, 0, 0}, CD(0x4ba5f0, 1), {0x4be650, 32, 8, 0, 0}}, {{0}}, {CONWORDS, MAPS}, NULL},
    {0x516970, CON, CONSOLE, MAPOBJ, setup_console, {{0x460dd0, 4, 1, 0, 0}, CD(0x5bf310, 2)}, {{0}},
     {CONWORDS, MAPS, {0x9a6494, 4}}, NULL},
    {0x5169b0, CON, CONSOLE, MAPOBJ, setup_console, {CD(0x4e3c60, 3), {0x41a920, 8, 2, 0, 0}}, {{0}}, {CONWORDS, MAPS}, NULL},
    {0x51d740, CON, CONSOLE, MAPOBJ, setup_console, {{0x460dd0, 4, 1, 0, 0}}, {{0}}, {CONWORDS, MAPS}, NULL},
    {0x51d760, CON, CONSOLE, MAPOBJ, setup_console, {{0}}, {{0}}, {CONWORDS, MAPS, {0x939e58, 0xa0}}, NULL},
    {0x515430, LR_VOID, 0, 0, NULL, {CD(0x58ee60, 1)}, {{0}}, {{0x939ed8, 4}}, NULL},
    {0x51d7c0, LR_VOID, 0, 0, NULL, {{0}}, {{0}}, {{0x9b2068, 4}}, NULL},
    {0x50ee30, CON, CONSOLE, MAPOBJ, setup_timers, {{0x5f7e90, 0, 0, 0, LR_RND}, NOARG_T(0x45c3a0)}, {{0}},
     {CONWORDS, MAPS, TIMERWORDS}, NULL},
    {0x50ee80, CON, CONSOLE, MAPOBJ, setup_timers,
     {{0x5f7e90, 0, 0, 0, LR_RND}, NOARG_T(0x48af30), {0x467970, 4, 1, 0, 0}}, {{0}}, {CONWORDS, MAPS, TIMERWORDS, {0x939fd4, 4}},
     NULL},
    {0x50ef10, CON, CONSOLE, MAPOBJ, setup_timers, {NOARG_T(0x5d5a70), {0x479330, 4, 1, 0, 0}}, {{0}},
     {CONWORDS, MAPS, TIMERWORDS}, NULL},
};

// ---- Hooks ------------------------------------------------------------------------------------------------------------

#define UR_HOOK(addr, name, ...)                                                                                     \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)name, (void *)name, \
     &(void *){0}, &(struct hook_stats){"logicrec " #addr}}
#define UR_HOOK_CALL(addr, name, ...)                                                                                \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)name, (void *)name, \
     &(void *){0}, &(struct hook_stats){"logicrec " #addr}, 0, 1}
#define LONE_RET 0xc3, 0x90, 0x90, 0x90, 0x90
#define RET4 0xc2, 0x04, 0x00, 0x90, 0x90
#define RET8 0xc2, 0x08, 0x00, 0x90, 0x90

static const struct hook logicrec_hooks[] = {
    UR_HOOK(0x4e32c0, nothing_8, RET8),
    UR_HOOK(0x4e32d0, nothing_0, LONE_RET),
    UR_HOOK(0x4e32e0, nothing_0, LONE_RET),
    UR_HOOK(0x4e32f0, nothing_8, RET8),
    UR_HOOK(0x50f640, nothing_4, RET4),
    UR_HOOK(0x515760, nothing_0, LONE_RET),
    UR_HOOK(0x51d9d0, nothing_0, LONE_RET),
    UR_HOOK(0x51d9e0, nothing_0, LONE_RET),
    UR_HOOK(0x58ee50, nothing_0, LONE_RET),
    UR_HOOK(0x5ad3d0, nothing_8, RET8),
    UR_HOOK(0x5ad3e0, nothing_8, RET8),
    UR_HOOK(0x5ad3f0, nothing_8, RET8),
    UR_HOOK(0x5ad400, nothing_8, RET8),
    UR_HOOK(0x5ad410, nothing_8, RET8),
    UR_HOOK(0x5ad420, nothing_8, RET8),
    UR_HOOK(0x505d20, boom_flic_buf_atexit, 0xb9, 0x68, 0x50, 0x91, 0x00),  // mov ecx, 0x915068
    UR_HOOK(0x505d30, boom_flic_atexit, 0xb9, 0x68, 0xea, 0x90, 0x00),      // mov ecx, 0x90ea68
    UR_HOOK(0x505d40, boom_after_atexit, 0x68, 0x10, 0x74, 0x5d, 0x00),     // push 0x5d7410
    UR_HOOK(0x505d60, boom_before_atexit, 0x68, 0x10, 0x74, 0x5d, 0x00),    // push 0x5d7410
    UR_HOOK(0x52daf0, net_list_atexit, 0x68, 0x50, 0x68, 0x40, 0x00),       // push 0x406850
    UR_HOOK(0x55b740, fontcache_dtor, 0x68, 0xe0, 0x8e, 0x61, 0x00),        // push 0x618ee0
    UR_HOOK_CALL(0x4e09e0, editor_save_map, 0xe8, 0xab, 0xb1, 0x0c, 0x00),  // call save_map
    UR_HOOK(0x4e29e0, session_join_or_create, 0x56, 0x6a, 0x00, 0x6a, 0x50),  // push esi; push 0; push 0x50
    UR_HOOK(0x4e31e0, net_session_setup, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),  // push ebp; mov ebp, esp; push esi; mov esi, ecx
    UR_HOOK(0x4e7db0, clear_90e998, 0xc7, 0x05, 0x98, 0xe9, 0x90, 0x00, 0x00, 0x00, 0x00, 0x00),
    UR_HOOK(0x50f630, status_redraw_1, 0xb9, 0x68, 0x55, 0x8c, 0x00),  // mov ecx, 0x8c5568
    UR_HOOK(0x513fc0, end_of_turn_wait, 0x53, 0x56, 0x8b, 0xf1, 0x57),  // push ebx; push esi; mov esi, ecx; push edi
    UR_HOOK(0x514990, quit_game, 0xa1, 0x60, 0xf6, 0x93, 0x00),         // mov eax, [0x93f660]
    UR_HOOK(0x514d30, quit_game_2, 0xa1, 0x60, 0xf6, 0x93, 0x00),       // mov eax, [0x93f660]
    UR_HOOK(0x51d7c0, sys_close, 0xc7, 0x05, 0x68, 0x20, 0x9b, 0x00, 0x01, 0x00, 0x00, 0x00),  // mov [0x9b2068], 1
    UR_HOOK(0x517180, show_two_words, 0xa1, 0x70, 0x18, 0x69, 0x00),    // mov eax, [0x691870]
    UR_HOOK(0x51dfd0, clear_93a060, 0x33, 0xc9, 0xb8, 0x64, 0xa0, 0x93, 0x00),  // xor ecx, ecx; mov eax, 0x93a064
    UR_HOOK(0x523b50, interlude_tail, 0x83, 0x3d, 0xd4, 0x64, 0x9a, 0x00, 0x4b),  // cmp dword [0x9a64d4], 75
    UR_HOOK(0x524210, sea_level_step, 0xa1, 0xd8, 0x67, 0x9a, 0x00),    // mov eax, [0x9a67d8]
    UR_HOOK(0x5242c0, demo_draw_button, 0x56, 0x8b, 0xf1, 0x85, 0xf6),  // push esi; mov esi, ecx; test esi, esi
    UR_HOOK(0x524320, demo_blink, 0x8b, 0x91, 0x18, 0x0a, 0x00, 0x00),  // mov edx, [ecx+0xa18]
    UR_HOOK(0x529e70, hotseat_wait, 0x56, 0x33, 0xf6, 0x56, 0xb9, 0xb0, 0x56, 0x91, 0x00),  // push esi; xor esi, esi; push esi; mov ecx, ...
    UR_HOOK(0x52a980, veh2_clear, 0xb8, 0x98, 0xb8, 0x9a, 0x00),        // mov eax, 0x9ab898
    UR_HOOK(0x52db70, net_is_my_turn, 0xf6, 0x05, 0x1c, 0x68, 0x9a, 0x00, 0x10),  // test byte [0x9a681c], 0x10
    UR_HOOK(0x52dca0, del_list_clear, 0x8b, 0xc1, 0x56, 0x33, 0xc9),    // mov eax, ecx; push esi; xor ecx, ecx
    UR_HOOK_CALL(0x5391a0, read_line_to_buffer, 0xe8, 0xcb, 0x43, 0x0c, 0x00),  // call 0x5fd570
    UR_HOOK(0x539970, diplo_refresh, 0xb9, 0x90, 0x39, 0x73, 0x00),     // mov ecx, 0x733990
    UR_HOOK(0x588800, pop_style_small_12, 0xa1, 0xf0, 0x57, 0x94, 0x00),  // mov eax, [0x9457f0]
    UR_HOOK(0x588a30, pop_fonts_interlude, 0xa1, 0xf8, 0x57, 0x94, 0x00),  // mov eax, [0x9457f8]
    UR_HOOK_CALL(0x589550, logicrec_thunk_589550, 0xe9, 0xeb, 0xb8, 0x04, 0x00),  // jmp 0x5d4e40
    UR_HOOK(0x58fd70, lock_entry_clear, 0xc7, 0x41, 0x08, 0x00, 0x00, 0x00, 0x00),  // mov dword [ecx+8], 0
    UR_HOOK(0x59a320, path_close, 0x56, 0x8b, 0xf1, 0x8b, 0x06),        // push esi; mov esi, ecx; mov eax, [esi]
    UR_HOOK(0x59d230, basepop_item_m2, 0x6a, 0xfe, 0x68, 0xc4, 0x00, 0x69, 0x00),  // push -2; push 0x6900c4
    UR_HOOK_CALL(0x5ad9a0, replay_close, 0x56, 0x8b, 0xf1, 0xe8, 0x98, 0x74, 0x02, 0x00),  // push esi; mov esi, ecx; call 0x5d4e40
    UR_HOOK(0x5abb90, save_map, 0x55, 0x8b, 0xec, 0x6a, 0xff),          // push ebp; mov ebp, esp; push -1
    UR_HOOK(0x52ed40, net_file_transfer, 0x55, 0x8b, 0xec, 0x6a, 0xff),  // push ebp; mov ebp, esp; push -1
    UR_HOOK(0x4e26e0, net_service_dialog, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    UR_HOOK(0x4e2a30, net_session_create, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // ...; mov eax, fs:[0]
    UR_HOOK(0x4e2e50, net_session_join, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
};
#define LR_HOOK_COUNT ((int)(sizeof logicrec_hooks / sizeof logicrec_hooks[0]))

// ---- The sweep --------------------------------------------------------------------------------------------------------

// The modules whose hooks have cases here (their hooks stay in their own modules).
extern struct hook_module console_module;
static struct hook_module *const lr_modules[] = {&logicrec_module, &console_module};

static void logicrec_sweep(void) {
    if (!lr_init()) return;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    for (unsigned m = 0; m < sizeof lr_modules / sizeof lr_modules[0]; m++)
        for (int i = 0; i < lr_modules[m]->count; i++) {
            const struct hook *h = &lr_modules[m]->hooks[i];
            const struct lr_case *c = NULL;
            for (int k = 0; k < (int)(sizeof lr_cases / sizeof lr_cases[0]); k++)
                if (lr_cases[k].addr == h->addr) c = &lr_cases[k];
            struct lr_case dflt = {0};
            if (!c && m) continue;
            if (!c) {
                dflt.addr = h->addr, dflt.flags = LR_VOID;  // the bare stubs
                c = &dflt;
            }
            if (!h->original || !*h->original) continue;
            if (lr_trace < 0) lr_trace = getenv("CHIRON_LR_TRACE") != NULL;
            if (lr_trace) fprintf(stderr, "chiron: logicrec case 0x%x\n", h->addr), fflush(stderr);
            lr_check(c, *h->original, h->ours, h->stats);
        }
    hooks_sweeping = sweeping;
}

struct hook_module logicrec_module = {"logicrec", logicrec_hooks, LR_HOOK_COUNT, logicrec_sweep, NULL, -1};
