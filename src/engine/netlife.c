// The NetDaemon's constructor and destructors and the destructors of the lists it holds: module `netlife`.
//
// The NetDaemon (the global object at 0x93cd90, 0x20b4 bytes and more) is built once by a static initializer
// (0x52db10, statinit.c) and taken apart by its atexit handler: Alpha's constructor (0x4e2490) builds the Jackal network
// object (0x62d6a0) and Alpha's own words, then the daemon's constructor (0x5389f0) adds the lock table, the deleted-unit
// list and its counters. The two destructors at 0x538b60 and 0x538d10 are the same code (the atexit handler reaches
// 0x538d10, an exception unwind 0x538b60): Alpha's part taken apart (its close 0x4e25b0, the arena at 0x148c, the address
// list at 0x144c), then the Jackal object's (0x4e34d0 is the same code on its own, reached only by unwinds): the reset
// 0x62e010, the text list at 0x72c, the three message queues, the list at 0xb0 and the voice object at 0x58.
//
// The lists are the string list's ring (strings.c) compiled again for three more classes, each derived from one of the
// network library's classes and holding arena.c's entry functions: the address list (vtable 0x66eae8 over 0x669408, its
// virtual base 0x38 in), the text and key list (0x66eb20 over 0x6693d4, its base 0x24 in) and a list whose items are
// plain objects deleted through their vtable's slot 2 (0x66eafc, its base 0x1c in, emptied by 0x538ec0). Each has a
// destructor (given the virtual base, or for the last the list itself) that empties the ring as its own class and, for the
// first two, again as the class it derives from; a deleting destructor; and for the first two a thunk that takes the list
// and unmakes the base as well (0x4e34b0, 0x4e38e0). 0x4e3710 does that for a 0x60-byte item's list (strings.c's
// 0x402dd0). Callers: the daemon's destructors, the session dialogs' stack lists, and exception unwinds.
//
// All of these free blocks of the game's heap, which a check cannot rewind, so the game's calls run the original in shadow
// mode, and the sweep checks Chiron's code on twins (as uilife.c does): two objects built alike, the original on one and
// ours on the other, every word compared (a word that points into its own object matches the same place in the other; the
// words that hold heap blocks only by whether they are set), the game's list head 0x9b3374, the answer and the heap calls.
// Before a destructor's check the lists get rings of nodes and items (blocks of the game's heap with a stand-in vtable).
// The exception frames the originals set up are not reproduced.
//
// Left to the original: the vtables' empty slots 0x4e32c0 and 0x4e32f0 (`ret 8`) and 0x4e32d0 and 0x4e32e0 (`ret`), each
// a single instruction, too short for a hook's 5-byte jump.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "quiet.h"
#include "shadow.h"

#define NL_THIS __attribute__((thiscall))
#define NETLIFE (&netlife_module)
extern struct hook_module netlife_module;

#define U32(p, off) (*(uint32_t *)((uint8_t *)(p) + (off)))
#define I32(p, off) (*(int32_t *)((uint8_t *)(p) + (off)))
#define U8(p, off) (*(uint8_t *)((uint8_t *)(p) + (off)))
#define U16(p, off) (*(uint16_t *)((uint8_t *)(p) + (off)))
#define PTR(p, off) (*(uint8_t **)((uint8_t *)(p) + (off)))

typedef void(NL_THIS *m0_fn)(void *);
typedef void(NL_THIS *m1_fn)(void *, int);
static void m0(uint32_t addr, void *p) { ((m0_fn)game_at(addr))(p); }
static uint32_t *list_head(void) { return game_at(0x9b3374); }

enum {
    VB_VTABLE = 0x6693ac,  // the node and item deleting base's vtable
    FN_REMOVE_ALL = 0x402970, FN_F4_CLOSE = 0x401be0, FN_JACKAL_CTOR = 0x62d6a0, FN_JACKAL_RESET = 0x62e010,
    FN_ALPHA_CLOSE = 0x4e25b0, FN_ARENA_CTOR = 0x5d4560, FN_ARENA_CLOSE = 0x5d45b0, FN_QUEUE_CLOSE = 0x6339e0,
    FN_VOICE_DTOR = 0x4c8db0, FN_LOCK_ENTRY_CLEAR = 0x58ff70, FN_LOCK_CLEAR = 0x5900d0, FN_ITEM60_DTOR = 0x402dd0,
};

// A list's class part: its vtable at the start and the part's vtable where entry 1 of its virtual base table puts it.
static void set_vtables(uint8_t *l, uint32_t vtable, uint32_t part) {
    U32(l, 0) = game_va(vtable);
    const int32_t *vbt = (const int32_t *)(uintptr_t)U32(l, 4);
    U32(l + 4, vbt[1]) = game_va(part);
}

// An object of the string list's classes deleted through its virtual base (entry 1 of its first word's table gives the
// part, whose slot 0 is the deleting destructor).
static void vdelete(uint8_t *o) {
    uint8_t *part = o + ((const int32_t *)(uintptr_t)U32(o, 0))[1];
    ((m1_fn)(*(void ***)part)[0])(part, 1);
}

// The ring emptied (head 8, cursor 0xc, count 0x10, index 0x14): for each node the cursor moves on, the list's slot 1 is
// told of the item, the item is deleted (through its virtual base, or with `plain` by its own vtable's slot 2), the head's
// item cleared and the head deleted, and the head moves to the cursor; the count is read again after each. Then head,
// index and count are cleared. A list with no head is left alone.
static void ring_empty(uint8_t *l, int plain) {
    if (!U32(l, 8)) return;
    for (int i = 0; i < I32(l, 0x10); i++) {
        uint8_t *node = PTR(l, 8);
        U32(l, 0xc) = U32(node, 0xc);
        uint8_t *item = PTR(node, 8);
        ((m1_fn)(*(void ***)l)[1])(l, (int)(uintptr_t)item);
        if (item) {
            if (plain) ((m1_fn)(*(void ***)item)[2])(item, 1);
            else vdelete(item);
        }
        U32(PTR(l, 8), 8) = 0;
        if (U32(l, 8)) vdelete(PTR(l, 8));
        U32(l, 8) = U32(l, 0xc);
    }
    U32(l, 8) = 0, U32(l, 0x14) = 0, U32(l, 0x10) = 0;
}

// A class's close: its vtables, the ring emptied, the index cleared.
static void close_as(uint8_t *l, uint32_t vtable, uint32_t part, int plain) {
    set_vtables(l, vtable, part);
    ring_empty(l, plain);
    U32(l, 0x14) = 0;
}

// The virtual base unmade: its vtable, and the list head given back the word the constructor kept. Answers that word.
static uint32_t base_end(uint8_t *vb) {
    uint32_t kept = U32(vb, 4);
    U32(vb, 0) = game_va(VB_VTABLE);
    *list_head() = kept;
    return kept;
}

// What follows a deleting destructor: the object freed when asked (bit 0) and it was made on the heap (no word kept), and
// then the list head cleared.
static void *free_if(uint8_t *o, uint32_t kept, int flag) {
    if ((flag & 1) && o) {
        if (!kept) game_free(o);
        *list_head() = 0;
    }
    return o;
}

// ---- The address list (0x66eae8 over 0x669408, the base 0x38 in) ----

// 0x4e3350, given the base.
void NL_THIS addrlist_dtor(uint8_t *vb) {
    uint8_t *l = vb - 0x38;
    close_as(l, 0x66eae8, 0x66eae4, 0);
    close_as(l, 0x669408, 0x669404, 0);
}
// 0x4e3300, given the base.
void *NL_THIS addrlist_scalar_dtor(uint8_t *vb, int flag) {
    addrlist_dtor(vb);
    return free_if(vb - 0x38, base_end(vb), flag);
}
// 0x4e34b0, given the list: the list and its base unmade. Answers the word the base kept.
uint32_t NL_THIS addrlist_whole_dtor(uint8_t *l) {
    addrlist_dtor(l + 0x38);
    return base_end(l + 0x38);
}

// ---- The text and key list (0x66eb20 over 0x6693d4, the base 0x24 in) ----

// 0x4e3730, given the base.
void NL_THIS keylist_dtor(uint8_t *vb) {
    uint8_t *l = vb - 0x24;
    close_as(l, 0x66eb20, 0x66eb1c, 0);
    close_as(l, 0x6693d4, 0x6693d0, 0);
}
// 0x4e3890, given the base.
void *NL_THIS keylist_scalar_dtor(uint8_t *vb, int flag) {
    keylist_dtor(vb);
    return free_if(vb - 0x24, base_end(vb), flag);
}
// 0x4e38e0, given the list.
uint32_t NL_THIS keylist_whole_dtor(uint8_t *l) {
    keylist_dtor(l + 0x24);
    return base_end(l + 0x24);
}

// 0x4e3710, given a 0x60-byte item: its list (strings.c's 0x402dd0, given the item's base 0x58 in) and the item's base
// unmade. Answers the word the base kept.
uint32_t NL_THIS item60_whole_dtor(uint8_t *item) {
    m0(FN_ITEM60_DTOR, item + 0x58);
    return base_end(item + 0x58);
}

// ---- The list of plain items (0x66eafc, the base 0x1c in) ----

// 0x538ec0: the ring emptied, the items deleted by their slot 2.
void NL_THIS plainlist_empty(uint8_t *l) { ring_empty(l, 1); }
// 0x4e3660, given the list: its vtables, the ring emptied, the index cleared, the base unmade. Answers 0.
int NL_THIS plainlist_dtor(uint8_t *l) {
    close_as(l, 0x66eafc, 0x66eaf8, 1);
    base_end(l + 0x1c);
    return 0;
}
// 0x4e3900, given the base.
void *NL_THIS plainlist_scalar_dtor(uint8_t *vb, int flag) {
    uint8_t *l = vb - 0x1c;
    close_as(l, 0x66eafc, 0x66eaf8, 1);
    return free_if(l, base_end(vb), flag);
}

// ---- Alpha and the NetDaemon ----

// 0x4e2490: Alpha's constructor. The Jackal object first; then, for each of the eight player records (0x19c bytes from
// 0x78c), the bytes 0x790..0x794 set to ff, 0, 0, ff, 2; the address list at 0x144c made whole (its base at 0x1484 keeps
// the list head, which is cleared), first as its base class and then as its own; the arena at 0x148c; the vtable; and the
// records' first words and the word 0x768 cleared.
void *NL_THIS alpha_ctor(uint8_t *a) {
    m0(FN_JACKAL_CTOR, a);
    for (int i = 0; i < 8; i++) {
        uint8_t *r = a + 0x790 + 0x19c * i;
        r[0] = 0xff, r[1] = 0, r[2] = 0, r[3] = 0xff, r[4] = 2;
    }
    uint8_t *l = a + 0x144c;
    U32(l, 4) = game_va(0x66eaf0);
    U32(l, 0x38) = game_va(VB_VTABLE);
    U32(l, 0x3c) = *list_head();
    *list_head() = 0;
    set_vtables(l, 0x669408, 0x669404);
    U32(l, 8) = 0, U32(l, 0xc) = 0, U32(l, 0x10) = 0, U32(l, 0x14) = 0, U32(l, 0x18) = 0;
    set_vtables(l, 0x66eae8, 0x66eae4);
    m0(FN_ARENA_CTOR, a + 0x148c);
    U32(a, 0) = game_va(0x66eacc);
    for (int i = 0; i < 8; i++) U32(a, 0x78c + 0x19c * i) = 0;
    U32(a, 0x768) = 0;
    return a;
}

// 0x5389f0: the NetDaemon's constructor. Alpha's; the lock table's eight entries (0x1c bytes from 0x14a0) emptied and the
// table cleared; the deleted-unit list's 24 entries (0x3c bytes from 0x158c) given faction byte ff and a 0 id word, and
// with them a word 0x5a0 past each entry cleared (the original's loop does that, 0x1b2c to 0x20b0); the counters and
// flags cleared, 0x1bd0 set to ff, the block 0x1b80..0x1b9f cleared; the table cleared again and Alpha's close called.
void *NL_THIS daemon_ctor(uint8_t *d) {
    alpha_ctor(d);
    for (int i = 0; i < 8; i++) m0(FN_LOCK_ENTRY_CLEAR, d + 0x14a0 + 0x1c * i);
    m0(FN_LOCK_CLEAR, d + 0x14a0);
    for (int i = 0; i < 24; i++) {
        uint8_t *e = d + 0x158c + 0x3c * i;
        U32(e, 0x5a0) = 0;
        e[0] = 0xff;
        U16(e, 8) = 0;
    }
    static const uint16_t zero[] = {0x1b30, 0x1b34, 0x1b38, 0x1b3c, 0x1b60, 0x1b5c, 0x1b6c, 0x1b68, 0x1b7c, 0x1ba8,
                                    0x1ba0, 0x1ba4, 0x1bcc, 0x1bc8, 0x1b50, 0x1b54, 0x1b58, 0x1bc4, 0x1bc0, 0x1bb0,
                                    0x1bac, 0x1bb4, 0x1b40, 0x1b44, 0x1bd8, 0x1bd4, 0x1b48, 0x1b4c, 0x1b78};
    for (unsigned i = 0; i < sizeof zero / sizeof zero[0]; i++) U32(d, zero[i]) = 0;
    U32(d, 0) = game_va(0x66ef0c);
    U32(d, 0x1bd0) = 0xff;
    memset(d + 0x1b80, 0, 0x20);
    m0(FN_LOCK_CLEAR, d + 0x14a0);
    m0(FN_ALPHA_CLOSE, d);
    return d;
}

// 0x4e34d0: the Jackal object's destructor. Its vtable; the reset; the text list at 0x72c closed as its own class (the
// ring emptied by remove_all) and as its base (0x401be0, given 0x748), and both bases (0x750, 0x758) unmade; the three
// message queues closed; the plain list at 0xb0 emptied, its index cleared and its base (0xcc) unmade; the voice object
// at 0x58 taken apart.
void NL_THIS jackal_dtor(uint8_t *j) {
    U32(j, 0) = game_va(0x66eb04);
    m0(FN_JACKAL_RESET, j);
    uint8_t *t = j + 0x72c;
    set_vtables(t, 0x66941c, 0x669418);
    m0(FN_REMOVE_ALL, t);
    U32(t, 0x14) = 0;
    m0(FN_F4_CLOSE, j + 0x748);
    base_end(j + 0x750);
    base_end(j + 0x758);
    m0(FN_QUEUE_CLOSE, j + 0x130);
    m0(FN_QUEUE_CLOSE, j + 0x10c);
    m0(FN_QUEUE_CLOSE, j + 0xe8);
    uint8_t *p = j + 0xb0;
    set_vtables(p, 0x66eafc, 0x66eaf8);
    plainlist_empty(p);
    U32(p, 0x14) = 0;
    base_end(j + 0xcc);
    m0(FN_VOICE_DTOR, j + 0x58);
}

// 0x538b60 and 0x538d10: the NetDaemon's destructor. Alpha's vtable and close; its arena closed; the address list closed
// as its own class and its base by remove_all (each time with its index cleared) and its base unmade; then the Jackal
// object's destructor, inlined.
void NL_THIS daemon_dtor(uint8_t *d) {
    U32(d, 0) = game_va(0x66eacc);
    m0(FN_ALPHA_CLOSE, d);
    m0(FN_ARENA_CLOSE, d + 0x148c);
    uint8_t *l = d + 0x144c;
    set_vtables(l, 0x66eae8, 0x66eae4);
    m0(FN_REMOVE_ALL, l);
    U32(l, 0x14) = 0;
    set_vtables(l, 0x669408, 0x669404);
    m0(FN_REMOVE_ALL, l);
    U32(l, 0x14) = 0;
    base_end(d + 0x1484);
    jackal_dtor(d);
}
void NL_THIS daemon_dtor_2(uint8_t *d) { daemon_dtor(d); }

SHADOW_PASS_T(NETLIFE, void, addrlist_dtor, (uint8_t * vb), (vb))
SHADOW_PASS_T(NETLIFE, void *, addrlist_scalar_dtor, (uint8_t * vb, int flag), (vb, flag))
SHADOW_PASS_T(NETLIFE, uint32_t, addrlist_whole_dtor, (uint8_t * l), (l))
SHADOW_PASS_T(NETLIFE, void, keylist_dtor, (uint8_t * vb), (vb))
SHADOW_PASS_T(NETLIFE, void *, keylist_scalar_dtor, (uint8_t * vb, int flag), (vb, flag))
SHADOW_PASS_T(NETLIFE, uint32_t, keylist_whole_dtor, (uint8_t * l), (l))
SHADOW_PASS_T(NETLIFE, uint32_t, item60_whole_dtor, (uint8_t * i), (i))
SHADOW_PASS_T(NETLIFE, void, plainlist_empty, (uint8_t * l), (l))
SHADOW_PASS_T(NETLIFE, int, plainlist_dtor, (uint8_t * l), (l))
SHADOW_PASS_T(NETLIFE, void *, plainlist_scalar_dtor, (uint8_t * vb, int flag), (vb, flag))
SHADOW_PASS_T(NETLIFE, void *, alpha_ctor, (uint8_t * a), (a))
SHADOW_PASS_T(NETLIFE, void *, daemon_ctor, (uint8_t * d), (d))
SHADOW_PASS_T(NETLIFE, void, jackal_dtor, (uint8_t * j), (j))
SHADOW_PASS_T(NETLIFE, void, daemon_dtor, (uint8_t * d), (d))
SHADOW_PASS_T(NETLIFE, void, daemon_dtor_2, (uint8_t * d), (d))

// ---- The sweep: twins ----

enum { DAEMON_SIZE = 0x2100 };
static uint8_t twin[2][DAEMON_SIZE] __attribute__((aligned(16)));
#define TA twin[0]
#define TB twin[1]

// A stand-in vtable for the nodes and items the sweep puts in a list: deleting one through its virtual base (entry 1 of
// its first word read as a base table, here 0, so slot 0) or by slot 2 frees the block.
static void NL_THIS fake_delete(void *o, int flag) { (void)flag; game_free(o); }
static void *fake_vtable[3] = {(void *)fake_delete, NULL, (void *)fake_delete};

// Both twins' list at `off` get a ring of `n` nodes, each with an item (blocks of the game's heap).
static void twin_nodes(uint32_t off, int n) {
    for (int k = 0; k < 2; k++) {
        uint8_t *l = twin[k] + off;
        uint8_t *first = NULL, *prev = NULL;
        for (int i = 0; i < n; i++) {
            uint8_t *nd = game_mem_get(0x1c);
            memset(nd, 0, 0x1c);
            U32(nd, 0) = (uint32_t)(uintptr_t)fake_vtable;
            uint8_t *item = game_mem_get(16);
            memset(item, 0, 16);
            U32(item, 0) = (uint32_t)(uintptr_t)fake_vtable;
            PTR(nd, 8) = item, U32(nd, 4) = (uint32_t)(i + 1);
            if (!first) first = nd;
            if (prev) PTR(prev, 0xc) = nd, PTR(nd, 0x10) = prev;
            prev = nd;
        }
        if (first) PTR(first, 0x10) = prev, PTR(prev, 0xc) = first;
        PTR(l, 8) = first, PTR(l, 0xc) = first, U32(l, 0x10) = (uint32_t)n, U32(l, 0x14) = 0;
    }
}

// A standalone list of a class: its base table, the base (keeping the list head) and the class's vtables, as the classes'
// inlined constructors make them.
struct list_kind {
    uint32_t vbptr, vtable, part, base_vt, base_part;
    int vb_at;
};
static const struct list_kind ADDR = {0x66eaf0, 0x66eae8, 0x66eae4, 0x669408, 0x669404, 0x38};
static const struct list_kind KEY = {0x66eb28, 0x66eb20, 0x66eb1c, 0x6693d4, 0x6693d0, 0x24};
static const struct list_kind PLAIN = {0x670dcc, 0x66eafc, 0x66eaf8, 0, 0, 0x1c};
static void list_make(uint8_t *l, const struct list_kind *k, uint32_t kept) {
    memset(l, 0, (size_t)k->vb_at + 8);
    U32(l, 4) = game_va(k->vbptr);
    U32(l, k->vb_at) = game_va(VB_VTABLE);
    U32(l, k->vb_at + 4) = kept;
    set_vtables(l, k->vtable, k->part);
}

// The words a twin check compares by whether they are set (heap blocks, handles), for each object, 0-terminated.
struct twin_class {
    const char *name;
    uint32_t size;
    const uint32_t *slots;
};
// (the cursor, which an emptied ring leaves on a freed node; the 0x60-byte item's list is 0x2c in)
static const uint32_t list_slots[] = {0xc, 0x2c + 0xc, 0};
static const struct twin_class list_class = {"list", 0x60, list_slots};
// (the cursors of the three lists, which an emptied ring leaves on a freed node; the address list's head, which the Jackal
// object's destructor leaves; a block of the voice object at 0x58; the three message queues' critical sections, 0xc in,
// whose first word the host's kernel32 points at its own lock)
static const uint32_t daemon_slots[] = {0xb0 + 0xc, 0x72c + 0xc, 0x144c + 8, 0x144c + 0xc, 0xa4,
                                        0xe8 + 0xc, 0x10c + 0xc, 0x130 + 0xc, 0};
static const struct twin_class daemon_class = {"NetDaemon", DAEMON_SIZE, daemon_slots};

static int is_slot(const struct twin_class *c, uint32_t o) {
    for (int i = 0; c->slots && c->slots[i]; i++)
        if (c->slots[i] == o) return 1;
    return 0;
}
// Whether two words match: equal, or both pointing the same place in their own twin.
static int same_word(uint32_t x, uint32_t y, uint32_t size) {
    if (x == y) return 1;
    uint32_t da = x - (uint32_t)(uintptr_t)TA, db = y - (uint32_t)(uintptr_t)TB;
    return da < size && da == db;
}

typedef uint32_t (*twin_fn)(uint8_t *o);
// Run `orig` on twin A and `ours` on twin B and compare. With `after`, both are taken apart again by it (a constructor's
// check) and the list head put back.
static int twin_check(struct hook_stats *s, const struct twin_class *c, twin_fn orig, twin_fn ours, void (*after)(uint8_t *),
                      int variant) {
    static struct quiet_heap_log log_a, log_b;
    uint32_t saved = *list_head();
    quiet_heap_log(&log_a);
    uint32_t ret_a = orig(TA);
    quiet_heap_log(NULL);
    uint32_t head_a = *list_head();
    *list_head() = saved;
    quiet_heap_log(&log_b);
    uint32_t ret_b = ours(TB);
    quiet_heap_log(NULL);
    s->calls++;
    int ok = 1;
    if (!same_word(ret_a, ret_b, c->size)) {
        hooks_mismatch(s, ": %s (%d) answers 0x%x, original 0x%x", c->name, variant, (unsigned)ret_b, (unsigned)ret_a);
        ok = 0;
    } else if (!same_word(head_a, *list_head(), c->size)) {
        hooks_mismatch(s, ": %s (%d) list head 0x%x, original 0x%x", c->name, variant, (unsigned)*list_head(), (unsigned)head_a);
        ok = 0;
    } else if (log_a.mallocs != log_b.mallocs || log_a.frees != log_b.frees) {
        hooks_mismatch(s, ": %s (%d) heap calls %d/%d, original %d/%d", c->name, variant, log_b.mallocs, log_b.frees,
                       log_a.mallocs, log_a.frees);
        ok = 0;
    } else
        for (uint32_t o = 0; o + 4 <= c->size; o += 4) {
            uint32_t x = U32(TA, o), y = U32(TB, o);
            if (is_slot(c, o) ? !x != !y : !same_word(x, y, c->size)) {
                hooks_mismatch(s, ": %s (%d) word 0x%x = 0x%x, original 0x%x", c->name, variant, (unsigned)o, (unsigned)y,
                               (unsigned)x);
                ok = 0;
                break;
            }
        }
    if (after) after(TA), after(TB);
    *list_head() = saved;
    return ok;
}

#define TWIN_FN(name, call_orig, call_ours)                         \
    static uint32_t twin_orig_##name(uint8_t *o) { call_orig; return 0; } \
    static uint32_t twin_ours_##name(uint8_t *o) { call_ours; return 0; }
#define TWIN_RET(name, call_orig, call_ours)                                                \
    static uint32_t twin_orig_##name(uint8_t *o) { return (uint32_t)(uintptr_t)(call_orig); } \
    static uint32_t twin_ours_##name(uint8_t *o) { return (uint32_t)(uintptr_t)(call_ours); }
static int sweep_flag;  // the deleting destructors' flag argument (bit 0 never on the twins, which are static: heap_check)
TWIN_FN(addrlist_dtor, orig_addrlist_dtor(o + 0x38), addrlist_dtor(o + 0x38))
TWIN_RET(addrlist_scalar_dtor, orig_addrlist_scalar_dtor(o + 0x38, sweep_flag), addrlist_scalar_dtor(o + 0x38, sweep_flag))
TWIN_RET(addrlist_whole_dtor, orig_addrlist_whole_dtor(o), addrlist_whole_dtor(o))
TWIN_FN(keylist_dtor, orig_keylist_dtor(o + 0x24), keylist_dtor(o + 0x24))
TWIN_RET(keylist_scalar_dtor, orig_keylist_scalar_dtor(o + 0x24, sweep_flag), keylist_scalar_dtor(o + 0x24, sweep_flag))
TWIN_RET(keylist_whole_dtor, orig_keylist_whole_dtor(o), keylist_whole_dtor(o))
TWIN_FN(plainlist_empty, orig_plainlist_empty(o), plainlist_empty(o))
TWIN_RET(plainlist_dtor, orig_plainlist_dtor(o), plainlist_dtor(o))
TWIN_RET(plainlist_scalar_dtor, orig_plainlist_scalar_dtor(o + 0x1c, sweep_flag), plainlist_scalar_dtor(o + 0x1c, sweep_flag))
TWIN_RET(item60_whole_dtor, orig_item60_whole_dtor(o), item60_whole_dtor(o))
TWIN_RET(alpha_ctor, orig_alpha_ctor(o), alpha_ctor(o))
TWIN_RET(daemon_ctor, orig_daemon_ctor(o), daemon_ctor(o))
TWIN_FN(jackal_dtor, orig_jackal_dtor(o), jackal_dtor(o))
TWIN_FN(daemon_dtor, orig_daemon_dtor(o), daemon_dtor(o))
TWIN_FN(daemon_dtor_2, orig_daemon_dtor_2(o), daemon_dtor_2(o))

// The twins as the game's constructor makes the NetDaemon (the original's, as the game runs it in shadow mode), each list
// given `n` nodes. The daemon is a static object, in memory that starts as zeros (the Jackal object's reset frees the
// blocks its words hold, which no constructor sets), so the twins start as zeros too.
static void daemon_build(int n) {
    uint32_t saved = *list_head();
    for (int k = 0; k < 2; k++) {
        memset(twin[k], 0, DAEMON_SIZE);
        *list_head() = saved;
        orig_daemon_ctor(twin[k]);
    }
    *list_head() = saved;
    twin_nodes(0xb0, n);
    twin_nodes(0x72c, (n + 1) % 4);
    twin_nodes(0x144c, (n + 2) % 4);
}
static void daemon_after(uint8_t *o) { orig_daemon_dtor(o); }
// For Alpha's constructor alone: Alpha's part taken apart as the destructor does, without the daemon's words.
static void alpha_after(uint8_t *o) { orig_daemon_dtor(o); }

// A standalone list of `k` in both twins (`kept` the word its base keeps), with `n` nodes.
static void list_build(const struct list_kind *k, uint8_t fill, uint32_t kept, int n) {
    for (int t = 0; t < 2; t++) {
        memset(twin[t], fill, 0x60);
        list_make(twin[t], k, kept);
    }
    twin_nodes(0, n);
}

// A 0x60-byte item (strings.c's class, vtable 0x669430, its base 0x58 in) with its text list at 0x2c made whole by the
// list's constructor (0x402d10), and `n` nodes in the list.
static void item60_build(uint8_t fill, int n) {
    uint32_t saved = *list_head();
    for (int t = 0; t < 2; t++) {
        memset(twin[t], fill, 0x60);
        U32(twin[t], 0) = game_va(0x669430);
        U32(twin[t], 0x58) = game_va(VB_VTABLE);
        U32(twin[t], 0x5c) = 0;
        *list_head() = saved;
        ((m1_fn)game_at(0x402d10))(twin[t] + 0x2c, 1);
    }
    *list_head() = saved;
    twin_nodes(0x2c, n);
}

// A deleting destructor with bit 0 of its flag, on lists made on the game's heap (whose base keeps no word, so the block is
// freed): the answers (each its own block), the list head and the heap calls compared, since the blocks are gone after.
typedef void *(NL_THIS *scalar_fn)(uint8_t *vb, int flag);
static void heap_check(struct hook_stats *s, const struct list_kind *k, scalar_fn orig, scalar_fn ours, int n, int round) {
    static struct quiet_heap_log log_a, log_b;
    uint32_t saved = *list_head();
    uint8_t *h[2];
    for (int t = 0; t < 2; t++) {
        h[t] = game_mem_get(0x60);
        memset(h[t], 0, 0x60);
        list_make(h[t], k, 0);
    }
    // The rings: made in the twins' lists by twin_nodes, which fills both, and the lists moved to the heap blocks (the
    // base table and vtables are absolute, and no node points back at its list).
    {
        uint8_t keep[2][0x60];
        for (int t = 0; t < 2; t++) memcpy(keep[t], twin[t], 0x60), memcpy(twin[t], h[t], 0x60);
        twin_nodes(0, n);
        for (int t = 0; t < 2; t++) memcpy(h[t], twin[t], 0x60), memcpy(twin[t], keep[t], 0x60);
    }
    *list_head() = 0x5a5a;
    quiet_heap_log(&log_a);
    void *ret_a = orig(h[0] + k->vb_at, 1);
    quiet_heap_log(NULL);
    uint32_t head_a = *list_head();
    *list_head() = 0x5a5a;
    quiet_heap_log(&log_b);
    void *ret_b = ours(h[1] + k->vb_at, 1);
    quiet_heap_log(NULL);
    s->calls++;
    if ((uint8_t *)ret_a - h[0] != (uint8_t *)ret_b - h[1])
        hooks_mismatch(s, ": heap list (%d) answers %+d, original %+d", round, (int)((uint8_t *)ret_b - h[1]),
                       (int)((uint8_t *)ret_a - h[0]));
    else if (head_a != *list_head())
        hooks_mismatch(s, ": heap list (%d) list head 0x%x, original 0x%x", round, (unsigned)*list_head(), (unsigned)head_a);
    else if (log_a.mallocs != log_b.mallocs || log_a.frees != log_b.frees)
        hooks_mismatch(s, ": heap list (%d) heap calls %d/%d, original %d/%d", round, log_b.mallocs, log_b.frees,
                       log_a.mallocs, log_a.frees);
    *list_head() = saved;
}

static void netlife_sweep(void) {
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    for (int round = 0; round < 4; round++) {
        uint8_t fill = (uint8_t)(round * 0x55 + 0x21);
        int n = round;
        uint32_t kept = round & 1 ? 0x1234 : 0;
        sweep_flag = round & 2 ? 2 : 0;
        static const struct {
            struct hook_stats *s;
            const struct list_kind *k;
            twin_fn o, n;
        } lists[] = {
            {&stats_addrlist_dtor, &ADDR, twin_orig_addrlist_dtor, twin_ours_addrlist_dtor},
            {&stats_addrlist_scalar_dtor, &ADDR, twin_orig_addrlist_scalar_dtor, twin_ours_addrlist_scalar_dtor},
            {&stats_addrlist_whole_dtor, &ADDR, twin_orig_addrlist_whole_dtor, twin_ours_addrlist_whole_dtor},
            {&stats_keylist_dtor, &KEY, twin_orig_keylist_dtor, twin_ours_keylist_dtor},
            {&stats_keylist_scalar_dtor, &KEY, twin_orig_keylist_scalar_dtor, twin_ours_keylist_scalar_dtor},
            {&stats_keylist_whole_dtor, &KEY, twin_orig_keylist_whole_dtor, twin_ours_keylist_whole_dtor},
            {&stats_plainlist_empty, &PLAIN, twin_orig_plainlist_empty, twin_ours_plainlist_empty},
            {&stats_plainlist_dtor, &PLAIN, twin_orig_plainlist_dtor, twin_ours_plainlist_dtor},
            {&stats_plainlist_scalar_dtor, &PLAIN, twin_orig_plainlist_scalar_dtor, twin_ours_plainlist_scalar_dtor},
        };
        for (unsigned i = 0; i < sizeof lists / sizeof lists[0]; i++) {
            list_build(lists[i].k, fill, kept, n);
            twin_check(lists[i].s, &list_class, lists[i].o, lists[i].n, NULL, round);
        }
        heap_check(&stats_addrlist_scalar_dtor, &ADDR, orig_addrlist_scalar_dtor, addrlist_scalar_dtor, n, round);
        heap_check(&stats_keylist_scalar_dtor, &KEY, orig_keylist_scalar_dtor, keylist_scalar_dtor, n, round);
        heap_check(&stats_plainlist_scalar_dtor, &PLAIN, orig_plainlist_scalar_dtor, plainlist_scalar_dtor, n, round);
        item60_build(fill, n);
        twin_check(&stats_item60_whole_dtor, &list_class, twin_orig_item60_whole_dtor, twin_ours_item60_whole_dtor, NULL, round);
        static const struct {
            struct hook_stats *s;
            twin_fn o, n;
        } dtors[] = {
            {&stats_jackal_dtor, twin_orig_jackal_dtor, twin_ours_jackal_dtor},
            {&stats_daemon_dtor, twin_orig_daemon_dtor, twin_ours_daemon_dtor},
            {&stats_daemon_dtor_2, twin_orig_daemon_dtor_2, twin_ours_daemon_dtor_2},
        };
        for (unsigned i = 0; i < sizeof dtors / sizeof dtors[0]; i++) {
            daemon_build(n);
            twin_check(dtors[i].s, &daemon_class, dtors[i].o, dtors[i].n, NULL, round);
        }
        // The constructors on zeroed blocks, both taken apart again by the original's destructor.
        for (int k = 0; k < 2; k++) memset(twin[k], 0, DAEMON_SIZE);
        twin_check(&stats_daemon_ctor, &daemon_class, twin_orig_daemon_ctor, twin_ours_daemon_ctor, daemon_after, round);
        for (int k = 0; k < 2; k++) memset(twin[k], 0, DAEMON_SIZE);
        twin_check(&stats_alpha_ctor, &daemon_class, twin_orig_alpha_ctor, twin_ours_alpha_ctor, alpha_after, round);
    }
    hooks_sweeping = sweeping;
}

#define SEH_ENTRY(lo, hi) 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, lo, hi, 0x65, 0x00  // push ebp; mov ebp, esp; push -1; push handler
static const struct hook netlife_hooks[] = {
    HOOK(0x4e3300, addrlist_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x57, 0x8d, 0x79, 0xc8),  // ...; lea edi, [ecx-0x38]
    HOOK(0x4e3350, addrlist_dtor, SEH_ENTRY(0xfb, 0xc7)),
    HOOK(0x4e34b0, addrlist_whole_dtor, 0x56, 0x8d, 0x71, 0x38, 0x8b, 0xce),  // push esi; lea esi, [ecx+0x38]; mov ecx, esi
    HOOK(0x4e34d0, jackal_dtor, SEH_ENTRY(0x6c, 0xc8)),
    HOOK(0x4e3660, plainlist_dtor, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x8b, 0xd9),
    HOOK(0x4e3710, item60_whole_dtor, 0x56, 0x8d, 0x71, 0x58, 0x8b, 0xce),
    HOOK(0x4e3730, keylist_dtor, SEH_ENTRY(0x8b, 0xc8)),
    HOOK(0x4e3890, keylist_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x57, 0x8d, 0x79, 0xdc),  // ...; lea edi, [ecx-0x24]
    HOOK(0x4e38e0, keylist_whole_dtor, 0x56, 0x8d, 0x71, 0x24, 0x8b, 0xce),
    HOOK(0x4e3900, plainlist_scalar_dtor, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x8d, 0x59, 0xe4),  // ...; lea ebx, [ecx-0x1c]
    HOOK(0x538ec0, plainlist_empty, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),  // push ebx; push esi; mov esi, ecx; xor ebx, ebx
    HOOK(0x4e2490, alpha_ctor, SEH_ENTRY(0x26, 0xc6)),
    HOOK(0x5389f0, daemon_ctor, SEH_ENTRY(0x58, 0xdf)),
    HOOK(0x538b60, daemon_dtor, SEH_ENTRY(0xfb, 0xdf)),
    HOOK(0x538d10, daemon_dtor_2, SEH_ENTRY(0x9b, 0xe0)),
};
extern struct hook_module uncalled_module;
struct hook_module netlife_module = {"netlife", netlife_hooks, HOOK_COUNT(netlife_hooks), netlife_sweep, &uncalled_module, -1};
