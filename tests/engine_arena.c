// Unit test for arena.c: the Jackal arena (construction, allocation, takes that grow, squeeze, close), the list entries
// that put a text in an arena or on the heap, and the address list's comparison and sort. The heap is the C library's,
// with a realloc that always moves the block, to show the original's quirk (a growing take leaves `cur` in the old
// block). No game files needed; the numbers are worked out from the disassembly (0x5d4510–0x5d4cf0).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/engine/arena.h"
#include "../src/engine/game.h"
#include "../src/engine/strlist.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want), failures++;
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

static int mallocs, frees, reallocs;
static void *last_freed;
// Always a new block: the old one's bytes copied, then freed.
static size_t block_size(void *p) { return p ? ((size_t *)p)[-1] : 0; }
static void *t_realloc(void *p, size_t n) {
    reallocs++;
    size_t *q = malloc(n + sizeof(size_t));
    *q = n;
    if (p) memcpy(q + 1, p, block_size(p) < n ? block_size(p) : n), free((size_t *)p - 1);
    return q + 1;
}
// Blocks the arena gets from mem_get carry their size too, so that t_realloc can take them.
static void *sized_malloc(size_t n) {
    mallocs++;
    size_t *q = malloc(n + sizeof(size_t));
    *q = n;
    return q + 1;
}
static void sized_free(void *p) {
    if (p) frees++, last_freed = p, free((size_t *)p - 1);
}

int main(void) {
    game_malloc = sized_malloc, game_free = sized_free, game_realloc = t_realloc;

    // The constructor clears the five words but not the flag byte's neighbours.
    struct game_arena a;
    memset(&a, 0x77, sizeof a);
    EXPECT(arena_ctor(&a) == &a, 1);
    EXPECT(a.flags, 0), EXPECT(a.pad[0], 0x77), EXPECT(a.base == NULL, 1), EXPECT(a.cur == NULL, 1), EXPECT(a.size, 0), EXPECT(a.room, 0);
    memset(&a, 0x77, sizeof a);
    EXPECT(arena_init(&a), 0), EXPECT(a.base == NULL, 1), EXPECT(a.room, 0);

    // A block: then takes from the front.
    a.flags = 1;
    EXPECT(arena_alloc(&a, 100), 0);
    EXPECT(a.flags, 1);  // (no block before: the flag byte is left)
    EXPECT(a.size, 100), EXPECT(a.room, 100), EXPECT(a.cur == a.base, 1), EXPECT(mallocs, 1);
    char *b0 = a.base;
    EXPECT(arena_take(&a, 30) == b0, 1), EXPECT(a.cur == b0 + 30, 1), EXPECT(a.room, 70);
    EXPECT(arena_take(&a, 70) == b0 + 30, 1), EXPECT(a.room, 0);
    EXPECT(arena_take(&a, 0) == b0 + 100, 1), EXPECT(a.room, 0), EXPECT(reallocs, 0);

    // A new block in place of the old: the old freed and the flag byte cleared.
    EXPECT(arena_alloc(&a, 40), 0);
    EXPECT(frees, 1), EXPECT(last_freed == b0, 1), EXPECT(a.flags, 0), EXPECT(a.size, 40), EXPECT(a.room, 40);
    b0 = a.base;
    arena_take(&a, 10);
    // Growing: 0x400 at a time until it fits; `cur` stays in the old block (the quirk), the answer is the old cursor.
    char *p = arena_take(&a, 0x500);
    EXPECT(reallocs, 2), EXPECT(a.size, 40 + 0x800), EXPECT(a.room, 30 + 0x800 - 0x500);
    EXPECT(p == b0 + 10, 1), EXPECT(a.cur == b0 + 10 + 0x500, 1), EXPECT(a.base != b0, 1);

    // Squeeze: down to what is used; answers what was left.
    int room = a.room, size = a.size;
    EXPECT(arena_squeeze(&a, 99), room), EXPECT(a.room, 0), EXPECT(a.size, size - room), EXPECT(block_size(a.base), (size_t)(size - room));

    // Close: the block freed, the words cleared.
    char *last = a.base;
    frees = 0;
    arena_free(&a);
    EXPECT(frees, 1), EXPECT(last_freed == last, 1), EXPECT(a.base == NULL, 1), EXPECT(a.size, 0), EXPECT(a.cur == NULL, 1);
    arena_free(&a);
    EXPECT(frees, 1);

    // mem_get.
    mallocs = 0;
    void *m = arena_mem_get(12);
    EXPECT(m != NULL, 1), EXPECT(mallocs, 1);
    sized_free(m);

    // The text entry: from the arena, or the heap.
    uint8_t list[0x38], item[0x30];
    memset(list, 0, sizeof list), memset(item, 0xee, sizeof item);
    arena_alloc(&a, 64);
    *(struct game_arena **)(list + 0x18) = &a;
    *(const char **)(list + 0x1c) = "hello";
    EXPECT(textitem_fill(list, item), 0);
    EXPECT(*(char **)(item + 4) == a.base, 1), EXPECT(strcmp(*(char **)(item + 4), "hello"), 0), EXPECT(a.room, 58);
    EXPECT(*(uint32_t *)(item + 8), 0), EXPECT(*(uint32_t *)(item + 0xc), 0xeeeeeeee);
    frees = 0;
    EXPECT(textitem_kill(list, item) == (int)(uintptr_t)&a, 1), EXPECT(frees, 0), EXPECT(*(char **)(item + 4) == a.base, 1);
    *(struct game_arena **)(list + 0x18) = NULL;
    mallocs = 0;
    EXPECT(textitem_fill(list, item), 0), EXPECT(mallocs, 1), EXPECT(strcmp(*(char **)(item + 4), "hello"), 0);
    textitem_kill(list, item);
    EXPECT(frees, 1), EXPECT(*(char **)(item + 4) == NULL, 1);
    EXPECT(textitem_kill(list, item), 0);
    // No text: the slot is left.
    *(const char **)(list + 0x1c) = NULL;
    memset(item, 0xee, sizeof item);
    EXPECT(textitem_fill(list, item), 0), EXPECT(*(uint32_t *)(item + 4), 0xeeeeeeee), EXPECT(*(uint32_t *)(item + 8), 0);

    // The keyed entry: the key after the text.
    static const uint32_t key[4] = {1, 2, 3, 4};
    *(const uint32_t **)(list + 0x20) = key;
    memset(item, 0xee, sizeof item);
    EXPECT(keyitem_fill(list, item), 0), EXPECT(*(uint32_t *)(item + 4), 0xeeeeeeee);
    EXPECT(*(uint32_t *)(item + 8), 1), EXPECT(*(uint32_t *)(item + 0x14), 4), EXPECT(*(uint32_t *)(item + 0x18), 0xeeeeeeee);

    // The address entry: two texts (none is 0), the key at 0xc and four words.
    *(const char **)(list + 0x1c) = NULL, *(const char **)(list + 0x30) = "addr";
    *(uint32_t *)(list + 0x24) = 5, *(uint32_t *)(list + 0x28) = 6, *(uint32_t *)(list + 0x2c) = 7, *(uint32_t *)(list + 0x34) = 8;
    memset(item, 0xee, sizeof item);
    mallocs = frees = 0;
    EXPECT(addritem_fill(list, item), 0), EXPECT(mallocs, 1);
    EXPECT(*(uint32_t *)(item + 4), 0), EXPECT(strcmp(*(char **)(item + 8), "addr"), 0);
    EXPECT(*(uint32_t *)(item + 0xc), 1), EXPECT(*(uint32_t *)(item + 0x18), 4);
    EXPECT(*(uint32_t *)(item + 0x1c), 5), EXPECT(*(uint32_t *)(item + 0x20), 6), EXPECT(*(uint32_t *)(item + 0x24), 7), EXPECT(*(uint32_t *)(item + 0x28), 8);
    EXPECT(*(uint32_t *)(item + 0x2c), 0xeeeeeeee);
    addritem_kill(list, item);
    EXPECT(frees, 1), EXPECT(*(uint32_t *)(item + 8), 0);
    EXPECT(addritem_kill(list, item), 0);
    arena_free(&a);

    // The comparison: a word, two half-words, eight bytes, all unsigned.
    uint8_t k1[16] = {0}, k2[16] = {0};
    EXPECT(addr_compare(NULL, k1, k2), 0);
    k1[15] = 1;
    EXPECT(addr_compare(NULL, k1, k2), 1), EXPECT(addr_compare(NULL, k2, k1), -1);
    k2[8] = 0x80;
    EXPECT(addr_compare(NULL, k1, k2), -1);
    k1[6] = 1;  // the second half-word decides before the bytes
    EXPECT(addr_compare(NULL, k1, k2), 1);
    k2[4] = 1;
    EXPECT(addr_compare(NULL, k1, k2), -1);
    k1[3] = 0x80;  // the word, unsigned
    EXPECT(addr_compare(NULL, k1, k2), 1);

    // The sort: ids and items change places, the nodes stay.
    enum { N = 5 };
    static const uint32_t words[N] = {30, 10, 40, 10, 20};
    struct game_strlist l = {0};
    struct game_strnode nodes[N];
    uint8_t items[N][0x2c];
    memset(items, 0, sizeof items);
    for (int i = 0; i < N; i++) {
        nodes[i].id = i, nodes[i].item = items[i], nodes[i].next = &nodes[(i + 1) % N], nodes[i].prev = &nodes[(i + N - 1) % N];
        *(uint32_t *)(items[i] + 0xc) = words[i];
    }
    items[3][0x1b] = 1;  // the second 10 sorts after the first
    l.head = &nodes[0], l.cur = &nodes[2], l.count = N, l.idx = 2;
    addrlist_sort(&l);
    static const int order[N] = {1, 3, 4, 0, 2};
    for (int i = 0; i < N; i++) EXPECT(nodes[i].id, order[i]), EXPECT(nodes[i].item == items[order[i]], 1);
    // (The last pass looked at positions 3 and 4 and swapped nothing: the cursor was left at 4.)
    EXPECT(l.cur == &nodes[4], 1), EXPECT(l.idx, 4);

    if (failures) return 1;
    printf("engine_arena: all passed\n");
    return 0;
}
