// The Jackal library's arena and string allocator, 0x5d4510–0x5d4cf0: the game's checked malloc (mem_get), the arena
// a Dialog's data, the string table (Strings, 0x6168d0) and the popups' text are handed out from, and the entry
// functions of three string list classes whose text goes into an arena or onto the heap.
//
// An arena is five words (struct game_arena): a flag byte (bit 0: fixed, it may not grow), the block, where the next
// take starts, the block's size and what is left. A take that does not fit grows the block by 0x400 bytes at a time
// with realloc. The original's quirk, kept: the growth moves `base` but not `cur`, so after a realloc that moves the
// block the next takes are handed out of the old (freed) block. squeeze (the block cut down to what is used) has the
// same quirk. A fixed arena that is asked for more than it has puts up a message with the sizes and ends the game
// (exit code 3); mem_get with no memory ends it with code 4.
//
// The entry functions are those of three list classes (StringStruct's ring, strings.c; the class's own vtable slots 1
// and 2 fill a new item and kill one): one whose items hold a text (0x5d4c50/0x5d4cc0, vtable 0x66941c, made by
// 0x402180's list), one whose items hold a text and a 16-byte key (0x5d47d0/0x5d4860, vtable 0x66eb20, the network
// code's) and the network daemon's address list (0x5d4890/0x5d4990, vtable 0x66eae8, NetDaemon+0x144c), whose items hold
// two texts, a 16-byte address key and four words, and which is sorted by its key (0x5d49d0, called from the Jackal net
// at 0x62e420, with its comparison 0x5d4bb0). The text comes from the list's arena (word 0x18) or, with none, from
// mem_get; a kill frees it only when it came from the heap. A kill answers what the original's register holds: the
// arena when there is one, else what free leaves (or 0 when there was nothing to free).
//
// Left out: 0x5d45b0 (the arena's close, the same code as 0x5d4580) is strings.c's arena_close; 0x5d4860 is the same code
// as 0x5d4cc0 and both are hooked.
//
// Checks. These allocate, free and realloc on the game's heap, which a check can't rewind, so the game's calls run the
// original in shadow mode and the sweep checks Chiron's code on twins: two arenas made alike, one driven through the
// original and one through Chiron's code with the same random sequence of constructions, allocations, takes, squeezes
// and closes, compared after each step word by word, with the block compared by whether it is set, `cur` and every
// pointer a take answers by their offset from where `cur` was last set (the block's start, or none), the block's used
// bytes by content (a pattern is written into every take that lies in the block), and the heap calls of each run (the
// game's malloc and free, logged by quiet.c's heap guard: how many, their sizes, and whether the block was the one freed).
// The list entries are checked the same way on twin lists and items, with the arena or the heap. The sort and the
// comparison don't allocate: they are shadow-checked (the sort on scratch lists in the sweep, as strings.c does with
// StringList's sort). The sweep never runs while state is protected. netwrap.c's mock of mem_get (shadow-only) is
// chained in front of this module's entry, so the module is listed before netwrap in hooks.c.
//
// Differences from OpenSMACX: it has none of these. Its "Dialog data" naming is kept for the arena in the header only.
#include "arena.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dialog.h"
#include "game.h"
#include "hooks.h"
#include "quiet.h"
#include "shadow.h"
#include "strlist.h"

#define ARENA (&arena_module)
extern struct hook_module arena_module;

enum {
    MSG_NO_MEMORY = 0x696a44, CAP_NO_MEMORY = 0x696a38,  // mem_get's message
    MSG_FIXED = 0x696b14, MSG_SIZE = 0x696b38, MSG_ROOM = 0x696b44, MSG_WANT = 0x696b50, CAP_FIXED = 0x696b64,
    GROW_STEP = 0x400,
};

static const char *str_at(uint32_t addr) { return (const char *)game_at(addr); }

// ---- The arena ----------------------------------------------------------------------------------------------------

void *arena_mem_get(size_t n) {
    void *p = game_malloc(n);
    if (!p) {
        game_message_box_a(NULL, str_at(MSG_NO_MEMORY), str_at(CAP_NO_MEMORY), 0x30);
        game_exit(4);
    }
    return p;
}

static void arena_clear(struct game_arena *a) {
    a->flags = 0;
    a->cur = NULL, a->base = NULL, a->room = 0, a->size = 0;
}

struct game_arena *ARENA_THIS arena_ctor(struct game_arena *a) {
    arena_clear(a);
    return a;
}

int ARENA_THIS arena_init(struct game_arena *a) {
    arena_clear(a);
    return 0;
}

void ARENA_THIS arena_free(struct game_arena *a) {
    if (a->base) {
        game_free(a->base);
        a->base = NULL;
    }
    arena_clear(a);
}

int ARENA_THIS arena_squeeze(struct game_arena *a, int unused) {
    (void)unused;
    char *p = game_realloc(a->base, (size_t)(a->size - a->room));
    if (!p) return 0;
    int room = a->room;
    a->base = p;
    a->room = 0;
    a->size -= room;
    return room;
}

int ARENA_THIS arena_alloc(struct game_arena *a, int size) {
    if (a->base) {
        game_free(a->base);
        arena_clear(a);
    }
    a->base = arena_mem_get((size_t)size);
    if (!a->base) return 1;
    a->room = size, a->size = size, a->cur = a->base;
    return 0;
}

// A fixed arena asked for more than it has: the sizes in a message, then the game ends.
static void arena_overflow(struct game_arena *a, int n) {
    char *buf = game_str_buffer, num[16];
    buf[0] = 0;
    strcat(buf, str_at(MSG_FIXED));
    add_lf(buf);
    strcat(buf, str_at(MSG_SIZE));
    snprintf(num, sizeof num, "%d", a->size);
    strcat(buf, num);
    add_lf(buf);
    strcat(buf, str_at(MSG_ROOM));
    snprintf(num, sizeof num, "%d", a->room);
    strcat(buf, num);
    add_lf(buf);
    strcat(buf, str_at(MSG_WANT));
    snprintf(num, sizeof num, "%d", n);
    strcat(buf, num);
    game_message_box_a(NULL, buf, str_at(CAP_FIXED), 0);
    game_exit(3);
}

void *ARENA_THIS arena_take(struct game_arena *a, int n) {
    while (a->room < n) {
        if (a->flags & 1) arena_overflow(a, n);
        char *p = game_realloc(a->base, (size_t)(a->size + GROW_STEP));
        if (!p) return NULL;
        a->base = p;  // (cur is left where it was: the original's quirk)
        a->size += GROW_STEP;
        a->room += GROW_STEP;
    }
    char *p = a->cur;
    a->room -= n;
    a->cur = p + n;
    return p;
}

// ---- List entries -------------------------------------------------------------------------------------------------

#define W(o, off) (*(uint32_t *)((uint8_t *)(o) + (off)))
#define PTR(o, off) (*(char **)((uint8_t *)(o) + (off)))

// A copy of `text` from the list's arena, or from the heap when it has none; NULL if there was no room.
static char *entry_text(void *list, const char *text) {
    struct game_arena *arena = *(struct game_arena **)((uint8_t *)list + 0x18);
    size_t n = strlen(text) + 1;
    char *p = arena ? arena_take(arena, (int)n) : arena_mem_get(n);
    if (p) {
        *p = 0;
        strcat(p, text);
    }
    return p;
}

// The heap's free, with what it leaves in the register (the kills answer it).
static int free_answer(void *p) { return ((int (*)(void *))game_free)(p); }

int ARENA_THIS textitem_fill(void *list, void *item) {
    W(item, 8) = 0;
    const char *text = PTR(list, 0x1c);
    if (text) {
        char *p = entry_text(list, text);
        PTR(item, 4) = p;
        if (!p) return 4;
    }
    return 0;
}

int ARENA_THIS textitem_kill(void *list, void *item) {
    void *arena = PTR(list, 0x18);
    if (arena) return (int)(uintptr_t)arena;
    char *p = PTR(item, 4);
    if (!p) return 0;
    int r = free_answer(p);
    PTR(item, 4) = NULL;
    return r;
}

int ARENA_THIS keyitem_fill(void *list, void *item) {
    const char *text = PTR(list, 0x1c);
    if (text) {
        char *p = entry_text(list, text);
        PTR(item, 4) = p;
        if (!p) return 4;
    }
    const uint32_t *key = *(const uint32_t **)((uint8_t *)list + 0x20);
    W(item, 8) = key[0], W(item, 0xc) = key[1], W(item, 0x10) = key[2], W(item, 0x14) = key[3];
    return 0;
}

int ARENA_THIS keyitem_kill(void *list, void *item) { return textitem_kill(list, item); }

int ARENA_THIS addritem_fill(void *list, void *item) {
    for (int k = 0; k < 2; k++) {
        const char *text = PTR(list, k ? 0x30 : 0x1c);
        char *p = NULL;
        if (text) {
            p = entry_text(list, text);
            PTR(item, 4 + 4 * k) = p;
            if (!p) return 4;
        }
        PTR(item, 4 + 4 * k) = p;
    }
    const uint32_t *key = *(const uint32_t **)((uint8_t *)list + 0x20);
    W(item, 0xc) = key[0], W(item, 0x10) = key[1], W(item, 0x14) = key[2], W(item, 0x18) = key[3];
    W(item, 0x1c) = W(list, 0x24), W(item, 0x20) = W(list, 0x28), W(item, 0x24) = W(list, 0x2c), W(item, 0x28) = W(list, 0x34);
    return 0;
}

int ARENA_THIS addritem_kill(void *list, void *item) {
    void *arena = PTR(list, 0x18);
    if (arena) return (int)(uintptr_t)arena;
    if (PTR(item, 4)) {
        game_free(PTR(item, 4));
        PTR(item, 4) = NULL;
    }
    char *p = PTR(item, 8);
    if (!p) return 0;
    int r = free_answer(p);
    PTR(item, 8) = NULL;
    return r;
}

// ---- The address list's sort --------------------------------------------------------------------------------------

int ARENA_THIS addr_compare(void *unused, const void *a, const void *b) {
    (void)unused;
    const uint8_t *x = a, *y = b;
    uint32_t xw = *(const uint32_t *)x, yw = *(const uint32_t *)y;
    if (xw != yw) return xw < yw ? -1 : 1;
    for (int off = 4; off < 8; off += 2) {
        uint16_t xh = *(const uint16_t *)(x + off), yh = *(const uint16_t *)(y + off);
        if (xh != yh) return xh < yh ? -1 : 1;
    }
    for (int i = 8; i < 16; i++)
        if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
    return 0;
}

// The key of the node the cursor is at (0xc into its item); a list with no head has none, and a cursor with no
// head but a node gives 0xc, as the original's arithmetic does.
static const uint8_t *cur_key(struct game_strlist *l) {
    if (!l->cur) return NULL;
    if (!l->head) return (const uint8_t *)0xc;
    return (const uint8_t *)l->cur->item + 0xc;
}

// Selection sort by key, as StringList's sort (strings.c) is by text: for each position the first item with the
// lowest key of the rest is swapped into it (ids and items change places, not the nodes); the cursor is left where
// the work last put it.
void ARENA_THIS addrlist_sort(struct game_strlist *l) {
    int i = 0;
    if (l->count - 1 <= 0) return;
    do {
        if (i <= l->count - 1) {
            l->cur = l->head;
            for (int n = i; n > 0; n--) l->cur = l->cur->next;
            l->idx = i;
        }
        const uint8_t *min = l->head ? (const uint8_t *)l->cur->item + 0xc : NULL;
        int minpos = i, count = l->count;
        for (int j = i + 1; j < count; j++) {
            if (l->head) {
                l->cur = l->cur->next;
                if (++l->idx == count) l->idx = 0;
            }
            if (addr_compare(NULL, cur_key(l), min) < 0) {
                min = l->head ? (const uint8_t *)l->cur->item + 0xc : NULL;
                minpos = l->idx;
            }
            count = l->count;
        }
        if (minpos != i && minpos <= l->count - 1) {
            l->cur = l->head;
            for (int n = minpos; n > 0; n--) l->cur = l->cur->next;
            l->idx = minpos;
            struct game_strnode *a = l->cur;
            if (strlist_seek_pos(l, i)) {
                struct game_strnode *b = l->cur;
                a->id ^= b->id, b->id ^= a->id, a->id ^= b->id;
                void *item = a->item;
                a->item = b->item, b->item = item;
            }
        }
        i++;
    } while (i < l->count - 1);
}

// ---- Shadow mode --------------------------------------------------------------------------------------------------

SHADOW_PASS(ARENA, void *, arena_mem_get, (size_t n), (n))
SHADOW_PASS_T(ARENA, struct game_arena *, arena_ctor, (struct game_arena * a), (a))
SHADOW_PASS_T(ARENA, int, arena_init, (struct game_arena * a), (a))
SHADOW_PASS_T(ARENA, void, arena_free, (struct game_arena * a), (a))
SHADOW_PASS_T(ARENA, int, arena_squeeze, (struct game_arena * a, int unused), (a, unused))
SHADOW_PASS_T(ARENA, int, arena_alloc, (struct game_arena * a, int size), (a, size))
SHADOW_PASS_T(ARENA, void *, arena_take, (struct game_arena * a, int n), (a, n))
SHADOW_PASS_T(ARENA, int, textitem_fill, (void *list, void *item), (list, item))
SHADOW_PASS_T(ARENA, int, textitem_kill, (void *list, void *item), (list, item))
SHADOW_PASS_T(ARENA, int, keyitem_fill, (void *list, void *item), (list, item))
SHADOW_PASS_T(ARENA, int, keyitem_kill, (void *list, void *item), (list, item))
SHADOW_PASS_T(ARENA, int, addritem_fill, (void *list, void *item), (list, item))
SHADOW_PASS_T(ARENA, int, addritem_kill, (void *list, void *item), (list, item))
SHADOW_THIS_FN(ARENA, int, addr_compare, (void *unused, const void *a, const void *b), (unused, a, b), "%d, %d", (int)(uintptr_t)a,
               (int)(uintptr_t)b)

// The sort moves the items of every node, which a check names as the whole scratch list; the game's calls (network
// games only) run the original.
#define SORT_NODES 9
static struct sort_list {
    struct game_strlist list;
    struct game_strnode nodes[SORT_NODES];
    uint8_t items[SORT_NODES][0x2c];
} L;
static void writes_sort_list(struct hook_writes *w) { hooks_writes_add(w, &L, sizeof L); }
SHADOW_DECLARE_T(void, addrlist_sort, (struct game_strlist * l))
SHADOW_WRITER_BODY(void, addrlist_sort, (struct game_strlist * l), (l), writes_sort_list(&w_), "%d", (int)(uintptr_t)l)
static void THISCALL shadow_addrlist_sort(struct game_strlist *l) {
    if (!hooks_nested && !shadow_bypass()) {
        stats_addrlist_sort.calls++;
        shadow_tick(ARENA);
    }
    orig_addrlist_sort(l);
}

// ---- Sweep: twins -------------------------------------------------------------------------------------------------

static uint32_t rng_state;
static uint32_t rnd(void) {
    rng_state ^= rng_state << 13, rng_state ^= rng_state >> 17, rng_state ^= rng_state << 5;
    return rng_state;
}
static int rnd_to(int n) { return (int)(rnd() % (uint32_t)n); }

// One side of a twin check: its arena, where `cur` was last set from, and the heap calls of its last step.
struct side {
    struct game_arena *a;
    char *origin;
    char *base_before;
    struct quiet_heap_log log;
};
static struct game_arena twin_a, twin_b;
static struct side side_a = {&twin_a}, side_b = {&twin_b};

static int was_freed(const struct quiet_heap_log *log, const void *p) {
    for (int i = 0; p && i < log->frees && i < 32; i++)
        if (log->freed[i] == (uint32_t)(uintptr_t)p) return 1;
    return 0;
}

static int cmp_u32(const void *x, const void *y) {
    uint32_t a = *(const uint32_t *)x, b = *(const uint32_t *)y;
    return a < b ? -1 : a > b;
}

// The heap calls of the two runs: how many, the sizes asked for, and whether the arena's block was freed.
static const char *heap_diff(struct side *x, struct side *y) {
    static char d[160];
    if (x->log.mallocs != y->log.mallocs) return snprintf(d, sizeof d, "%d allocations, original %d", y->log.mallocs, x->log.mallocs), d;
    if (x->log.frees != y->log.frees) return snprintf(d, sizeof d, "%d frees, original %d", y->log.frees, x->log.frees), d;
    int n = x->log.mallocs < 32 ? x->log.mallocs : 32;
    qsort(x->log.malloc_size, (size_t)n, 4, cmp_u32), qsort(y->log.malloc_size, (size_t)n, 4, cmp_u32);
    if (memcmp(x->log.malloc_size, y->log.malloc_size, (size_t)n * 4)) return "allocations of other sizes";
    if (was_freed(&x->log, x->base_before) != was_freed(&y->log, y->base_before)) return "the block freed or not, unlike the original";
    return NULL;
}

// The arenas, as described in the header.
static const char *arena_diff(struct side *x, struct side *y) {
    static char d[160];
    const struct game_arena *a = x->a, *b = y->a;
    if (memcmp(a, b, 4)) return snprintf(d, sizeof d, "flag bytes %02x %02x %02x %02x, original %02x %02x %02x %02x", ((uint8_t *)b)[0],
                                         ((uint8_t *)b)[1], ((uint8_t *)b)[2], ((uint8_t *)b)[3], ((uint8_t *)a)[0], ((uint8_t *)a)[1],
                                         ((uint8_t *)a)[2], ((uint8_t *)a)[3]), d;
    if (a->size != b->size) return snprintf(d, sizeof d, "size %d, original %d", b->size, a->size), d;
    if (a->room != b->room) return snprintf(d, sizeof d, "room %d, original %d", b->room, a->room), d;
    if (!a->base != !b->base) return snprintf(d, sizeof d, "block %s, original %s", b->base ? "set" : "none", a->base ? "set" : "none"), d;
    if (a->cur - x->origin != b->cur - y->origin)
        return snprintf(d, sizeof d, "cur at %d, original %d", (int)(b->cur - y->origin), (int)(a->cur - x->origin)), d;
    // The used bytes, where both cursors still point into their own block.
    if (a->base && a->base == x->origin && b->base == y->origin && a->cur >= a->base && a->cur <= a->base + a->size &&
        memcmp(a->base, b->base, (size_t)(a->cur - a->base)))
        return "the block's used bytes differ";
    return heap_diff(x, y);
}

enum { OP_CTOR, OP_INIT, OP_FREE, OP_SQUEEZE, OP_ALLOC, OP_TAKE, OP_COUNT };
static struct hook_stats *const op_stats[] = {&stats_arena_ctor, &stats_arena_init, &stats_arena_free,
                                               &stats_arena_squeeze, &stats_arena_alloc, &stats_arena_take};
static const char *const op_names[] = {"ctor", "init", "free", "squeeze", "alloc", "take"};

static intptr_t run_op(int ours, int op, struct game_arena *a, int arg) {
    switch (op) {
    case OP_CTOR: return (intptr_t)(ours ? arena_ctor(a) : orig_arena_ctor(a)) - (intptr_t)a;
    case OP_INIT: return ours ? arena_init(a) : orig_arena_init(a);
    case OP_FREE: ours ? arena_free(a) : orig_arena_free(a); return 0;
    case OP_SQUEEZE: return ours ? arena_squeeze(a, arg) : orig_arena_squeeze(a, arg);
    case OP_ALLOC: return ours ? arena_alloc(a, arg) : orig_arena_alloc(a, arg);
    default: return (intptr_t)(ours ? arena_take(a, arg) : orig_arena_take(a, arg));
    }
}

// One step on both twins; a pattern goes into what a take hands out when it lies in the block.
static void twin_step(int op, int arg, uint8_t pattern) {
    intptr_t r[2];
    struct side *s[2] = {&side_a, &side_b};
    for (int k = 0; k < 2; k++) {
        s[k]->base_before = s[k]->a->base;
        quiet_heap_log(&s[k]->log);
        r[k] = run_op(k, op, s[k]->a, arg);
        quiet_heap_log(NULL);
        if (op == OP_CTOR || op == OP_INIT || op == OP_FREE || op == OP_ALLOC) s[k]->origin = s[k]->a->cur;
        if (op == OP_TAKE) {
            char *p = (char *)r[k];
            r[k] = p - s[k]->origin;
            const struct game_arena *a = s[k]->a;
            if (a->base && p >= a->base && arg >= 0 && p + arg <= a->base + a->size)
                for (int i = 0; i < arg; i++) p[i] = (char)(pattern + i * 7);
        }
    }
    const char *d = arena_diff(&side_a, &side_b);
    if (!d && r[0] != r[1]) {
        static char buf[80];
        snprintf(buf, sizeof buf, "answered %d, original %d", (int)r[1], (int)r[0]);
        d = buf;
    }
    if (d) {
        hooks_mismatch(op_stats[op], " (twins, %s %d): %s", op_names[op], arg, d);
        // Made alike again, so that each check reports its own difference.
        orig_arena_free(&twin_a), orig_arena_free(&twin_b);
        side_a.origin = side_b.origin = NULL;
    }
}

// A random step that keeps both twins valid: no take past a fixed arena's room (it would end the game), no squeeze
// to nothing of a block (realloc would free it under the arena).
static void twin_random_step(int k) {
    struct game_arena *a = &twin_a;
    int op = rnd_to(OP_COUNT + 4);
    if (op >= OP_COUNT) op = OP_TAKE;  // (most steps are takes)
    int arg = 0;
    switch (op) {
    case OP_CTOR:
    case OP_INIT:
        // On garbage: the block given back first.
        orig_arena_free(&twin_a), orig_arena_free(&twin_b);
        memset(&twin_a, 0x5a ^ k, sizeof twin_a), memset(&twin_b, 0x5a ^ k, sizeof twin_b);
        break;
    case OP_SQUEEZE:
        if (a->base && a->size == a->room) return;
        arg = (int)rnd();
        break;
    case OP_ALLOC: arg = rnd_to(5) ? 1 + rnd_to(900) : 0; break;
    case OP_TAKE:
        if (a->flags & 1) arg = rnd_to(a->room + 1);
        else arg = rnd_to(4) ? rnd_to(a->room + 2) : a->room + 1 + rnd_to(2500);
        if (rnd_to(12) == 0) arg = 0;
        break;
    }
    twin_step(op, arg, (uint8_t)rnd());
    // Now and then fixed, or not (the flag byte's other bits as well).
    if (rnd_to(9) == 0) {
        uint8_t f = (uint8_t)(rnd_to(2) ? twin_a.flags | 1 : twin_a.flags & ~1);
        if (rnd_to(4) == 0) f ^= (uint8_t)(rnd() & 0xfe);
        twin_a.flags = twin_b.flags = f;
    }
}

// The list entries on twin lists and items: the list's arena (each side its own twin) or the heap, with and without
// texts.
static uint8_t list_a[0x38], list_b[0x38], item_a[0x30], item_b[0x30];
static const char *const entry_texts[] = {"", "a", "an entry", "a longer text of an entry, 40 bytes long"};
typedef int(ARENA_THIS *entry_fn)(void *list, void *item);

static const char *item_diff(int kind, int stage, int t1, int t2) {
    static char d[120];
    // The text slots: 0x4, and 0x8 for the address list's.
    int slots = kind == 2 ? 2 : 1;
    for (int off = 0; off < 0x30; off += 4) {
        // (A slot whose text the list doesn't have is compared as a word: a fill writes 0 there or leaves it.)
        int slot = off >= 4 && off < 4 + 4 * slots && (off == 4 ? t1 : t2) >= 0;
        uint32_t x = W(item_a, off), y = W(item_b, off);
        if (!slot) {
            if (x != y) return snprintf(d, sizeof d, "item word 0x%x is 0x%x, original 0x%x", off, y, x), d;
            continue;
        }
        if (!x != !y) return snprintf(d, sizeof d, "item text 0x%x %s, original %s", off, y ? "set" : "none", x ? "set" : "none"), d;
        if (!x || stage) continue;  // (after a kill a text left in an arena is the arena's)
        const char *tx = (const char *)(uintptr_t)x, *ty = (const char *)(uintptr_t)y;
        if (strcmp(tx, ty)) return snprintf(d, sizeof d, "item text 0x%x is \"%.20s\", original \"%.20s\"", off, ty, tx), d;
        if (PTR(list_a, 0x18)) {
            if (tx - side_a.origin != ty - side_b.origin)
                return snprintf(d, sizeof d, "item text 0x%x at %d in the arena, original %d", off, (int)(ty - side_b.origin), (int)(tx - side_a.origin)), d;
        }
    }
    return NULL;
}

static void entry_check(int kind, int use_arena, int t1, int t2, uint32_t seed) {
    entry_fn fills[2][3] = {{orig_textitem_fill, orig_keyitem_fill, orig_addritem_fill}, {textitem_fill, keyitem_fill, addritem_fill}};
    entry_fn kills[2][3] = {{orig_textitem_kill, orig_keyitem_kill, orig_addritem_kill}, {textitem_kill, keyitem_kill, addritem_kill}};
    struct hook_stats *fs[3] = {&stats_textitem_fill, &stats_keyitem_fill, &stats_addritem_fill};
    struct hook_stats *ks[3] = {&stats_textitem_kill, &stats_keyitem_kill, &stats_addritem_kill};
    static uint32_t key[4];
    for (int i = 0; i < 4; i++) key[i] = seed * (2654435761u + (uint32_t)i) + (uint32_t)i;
    uint8_t *lists[2] = {list_a, list_b}, *items[2] = {item_a, item_b};
    struct side *s[2] = {&side_a, &side_b};
    for (int k = 0; k < 2; k++) {
        memset(lists[k], (int)(seed & 0xff), sizeof list_a), memset(items[k], (int)(seed >> 8 & 0xff), sizeof item_a);
        PTR(lists[k], 0x18) = use_arena ? (char *)s[k]->a : NULL;
        PTR(lists[k], 0x1c) = t1 < 0 ? NULL : (char *)entry_texts[t1];
        PTR(lists[k], 0x30) = t2 < 0 ? NULL : (char *)entry_texts[t2];
        *(uint32_t **)(lists[k] + 0x20) = key;
        for (int off = 0x24; off < 0x38; off += 4)
            if (off != 0x30) W(lists[k], off) = seed ^ (uint32_t)off * 0x9e3779b9u;
    }
    for (int stage = 0; stage < 2; stage++) {
        int r[2];
        for (int k = 0; k < 2; k++) {
            s[k]->base_before = stage && !use_arena ? PTR(items[k], 4) : s[k]->a->base;
            quiet_heap_log(&s[k]->log);
            r[k] = (stage ? kills : fills)[k][kind](lists[k], items[k]);
            quiet_heap_log(NULL);
        }
        const char *d = item_diff(kind, stage, t1, t2);
        if (!d) d = arena_diff(&side_a, &side_b);
        // (A kill answers the arena, or what free leaves, or 0 when it frees nothing last: no text, or no second text in
        // the address list's.)
        static char buf[80];
        int exact = !stage || (!use_arena && (kind == 2 ? t2 < 0 : t1 < 0));
        if (!d && (exact ? r[0] != r[1] : use_arena && !r[0] != !r[1]))
            snprintf(buf, sizeof buf, "answered %d, original %d", r[1], r[0]), d = buf;
        if (d) hooks_mismatch(stage ? ks[kind] : fs[kind], " (twins, %s, texts %d %d): %s", use_arena ? "arena" : "heap", t1, t2, d);
        // Slots a fill left as they were (no text) are cleared before the kill, so that it has nothing of the fill's
        // garbage to free.
        if (!stage)
            for (int k = 0; k < 2; k++) {
                if (t1 < 0) PTR(items[k], 4) = NULL;
                if (kind == 2 && t2 < 0) PTR(items[k], 8) = NULL;
                if (kind != 2) PTR(items[k], 8) = NULL;
            }
    }
    // What a kill that differed left of the heap's.
    if (!use_arena)
        for (int k = 0; k < 2; k++)
            for (int off = 4; off <= 8; off += 4)
                if (PTR(items[k], off) && (off == 4 || kind == 2)) game_free(PTR(items[k], off)), PTR(items[k], off) = NULL;
}

// Scratch lists for the sort: keys made of few values, so that every level of the comparison is reached.
static void build_sort_list(int n) {
    memset(&L, 0, sizeof L);
    L.list.count = n, L.list.idx = rnd_to(n + 1);
    L.list.head = n ? &L.nodes[0] : NULL;
    L.list.cur = n ? &L.nodes[rnd_to(n)] : NULL;
    for (int i = 0; i < n; i++) {
        struct game_strnode *nd = &L.nodes[i];
        nd->id = 100 + i;
        nd->item = L.items[i];
        nd->next = &L.nodes[(i + 1) % n], nd->prev = &L.nodes[(i + n - 1) % n];
        // Each part: one of two values with a high bit, or (now and then) any value; the bytes all zero but one, now
        // and then, so that keys tie often and differ at every level.
        uint8_t *key = L.items[i] + 0xc;
        *(uint32_t *)key = rnd_to(5) ? (uint32_t)rnd_to(2) * 0x80000001u : rnd();
        *(uint16_t *)(key + 4) = (uint16_t)(rnd_to(5) ? (uint32_t)rnd_to(2) * 0x8001u : rnd());
        *(uint16_t *)(key + 6) = (uint16_t)(rnd_to(5) ? (uint32_t)rnd_to(2) * 0x8001u : rnd());
        memset(key + 8, 0, 8);
        if (rnd_to(2)) key[8 + rnd_to(8)] = rnd_to(2) ? 0x80 : 1;
    }
}

static void arena_sweep(void) {
    if (hooks_protecting() || !game_malloc) return;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    rng_state = 0x2d5a9e13u ^ (uint32_t)*game_turn * 2654435761u;
    if (!rng_state) rng_state = 1;

    // mem_get: what it asks of malloc.
    for (int k = 0; k < 4; k++) {
        size_t n = k ? (size_t)rnd_to(5000) : 0;
        side_a.base_before = side_b.base_before = NULL;
        quiet_heap_log(&side_a.log);
        void *x = orig_arena_mem_get(n);
        quiet_heap_log(&side_b.log);
        void *y = arena_mem_get(n);
        quiet_heap_log(NULL);
        const char *d = !x != !y ? "a block or none, unlike the original" : heap_diff(&side_a, &side_b);
        if (d) hooks_mismatch(&stats_arena_mem_get, " (twins, %d): %s", (int)n, d);
        game_free(x), game_free(y);
    }

    // The arena: random steps from the constructor on.
    for (int round = 0; round < 8; round++) {
        memset(&twin_a, 0xc3, sizeof twin_a), memset(&twin_b, 0xc3, sizeof twin_b);
        twin_step(round & 1 ? OP_INIT : OP_CTOR, 0, 0);
        for (int k = 0; k < 40; k++) twin_random_step(k);
        // A take that grows a fixed arena by several steps at once is the only one left out; a plain one that does.
        twin_a.flags = twin_b.flags = 0;
        twin_step(OP_TAKE, twin_a.room + 0x900, 0x11);
        twin_step(OP_FREE, 0, 0);
        // And a squeeze of an arena with some used (never none: realloc to nothing would free the block under it).
        twin_step(OP_ALLOC, 64 + round, 0);
        twin_step(OP_TAKE, 1 + round * 7, 0x33);
        twin_step(OP_SQUEEZE, round, 0);
        twin_step(OP_FREE, 0, 0);
    }

    // The list entries, with an arena that has room (a growing take would hand out the freed block: the quirk).
    for (int round = 0; round < 3; round++)
        for (int kind = 0; kind < 3; kind++)
            for (int use_arena = 0; use_arena < 2; use_arena++)
                for (int t = 0; t < 4; t++) {
                    twin_step(OP_ALLOC, 512, 0);
                    if (!twin_a.base || !twin_b.base) continue;  // (after a difference the twins were cleared)
                    int t1 = (t + round) % 5 - 1, t2 = (t * 3 + round) % 5 - 1;
                    entry_check(kind, use_arena, t1, t2, rnd());
                }
    twin_step(OP_FREE, 0, 0);
    orig_arena_free(&twin_a), orig_arena_free(&twin_b);

    // The address list's sort, and its comparison.
    for (int k = 0; k < 12; k++) {
        build_sort_list(rnd_to(SORT_NODES + 1));
        check_addrlist_sort(&L.list);
    }
    build_sort_list(0), L.list.cur = NULL, check_addrlist_sort(&L.list);
    for (int k = 0; k < 200; k++) {
        // Two keys alike but for one byte (any of the sixteen), or alike.
        build_sort_list(2);
        memcpy(L.items[1] + 0xc, L.items[0] + 0xc, 16);
        if (rnd_to(4)) L.items[1][0xc + rnd_to(16)] ^= (uint8_t)(1u << rnd_to(8));
        check_addr_compare(NULL, L.items[0] + 0xc, L.items[1] + 0xc);
    }
    hooks_sweeping = sweeping;
}

// ---- Hooks --------------------------------------------------------------------------------------------------------

#define LIST_KILL_PRO 0x8b, 0x41, 0x18, 0x56, 0x85, 0xc0  // mov eax, [ecx+0x18]; push esi; test eax, eax
static const struct hook arena_hooks[] = {
    HOOK(0x5d4510, arena_mem_get, 0x8b, 0x44, 0x24, 0x04, 0x50),        // mov eax, [esp+4]; push eax
    HOOK(0x5d4540, arena_init, 0x33, 0xc0, 0x88, 0x01, 0x89, 0x41, 0x08),  // xor eax, eax; mov [ecx], al; mov [ecx+8], eax
    HOOK(0x5d4560, arena_ctor, 0x8b, 0xc1, 0x33, 0xc9, 0x88, 0x08),      // mov eax, ecx; xor ecx, ecx; mov [eax], cl
    HOOK(0x5d4580, arena_free, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb, 0x8b, 0x46, 0x04),  // push ebx; push esi; mov esi, ecx; xor ebx, ebx
    HOOK(0x5d45e0, arena_squeeze, 0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x0c),  // push esi; mov esi, ecx; mov eax, [esi+0xc]
    HOOK(0x5d4620, arena_alloc, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb, 0x57),
    HOOK(0x5d4680, arena_take, 0x83, 0xec, 0x50, 0x53, 0x56),  // sub esp, 0x50; push ebx; push esi
    HOOK(0x5d47d0, keyitem_fill, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x7c, 0x24, 0x0c),
    HOOK(0x5d4860, keyitem_kill, LIST_KILL_PRO),
    HOOK(0x5d4890, addritem_fill, 0x56, 0x57, 0x8b, 0xf9, 0x8b, 0x47, 0x1c),
    HOOK(0x5d4990, addritem_kill, LIST_KILL_PRO),
    HOOK(0x5d49d0, addrlist_sort, 0x83, 0xec, 0x0c, 0x53, 0x56),
    HOOK(0x5d4bb0, addr_compare, 0x8b, 0x54, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x08),
    HOOK(0x5d4c50, textitem_fill, 0x56, 0x8b, 0x74, 0x24, 0x08, 0x57),
    HOOK(0x5d4cc0, textitem_kill, LIST_KILL_PRO),
};

struct hook_module arena_module = {"arena", arena_hooks, HOOK_COUNT(arena_hooks), arena_sweep, NULL, -1};
