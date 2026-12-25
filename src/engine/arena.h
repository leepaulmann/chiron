// The Jackal library's arena and its list entries (see arena.c): the block a Dialog's data, the string table and the
// popups' text come from, the game's checked malloc, and the entry functions of three string list classes whose text
// is put in an arena or on the heap.
#pragma once

#include <stddef.h>
#include <stdint.h>

#define ARENA_THIS __attribute__((thiscall))

// An arena: one block of the game's heap handed out front to back. `fixed` (bit 0 of the first byte) forbids growing:
// a take that does not fit then stops the game with a message.
struct game_arena {
    uint8_t flags;
    uint8_t pad[3];
    char *base;    // 0x4: the block
    char *cur;     // 0x8: where the next take starts
    int32_t size;  // 0xc: the block's size
    int32_t room;  // 0x10: what is left
};
_Static_assert(sizeof(struct game_arena) == 0x14, "the arena's five words");

// malloc, or a message and the game's end (exit code 4) when there is no memory.
void *arena_mem_get(size_t n);
// The constructor (answers the arena) and the same as an init (answers 0).
struct game_arena *ARENA_THIS arena_ctor(struct game_arena *a);
int ARENA_THIS arena_init(struct game_arena *a);
// The block freed, the words cleared.
void ARENA_THIS arena_free(struct game_arena *a);
// The block cut down to what is used; answers what was left (0 also if the realloc failed). The argument is unused.
int ARENA_THIS arena_squeeze(struct game_arena *a, int unused);
// A new block of `size` bytes in place of the old; 0, or 1 if none could be had.
int ARENA_THIS arena_alloc(struct game_arena *a, int size);
// `n` bytes from the arena, which grows by 0x400 bytes at a time when they do not fit (see arena.c for the original's
// quirk); NULL if it cannot grow.
void *ARENA_THIS arena_take(struct game_arena *a, int n);

// The entry functions of three list classes (the list part's word 0x18 is the arena the text goes in, or none for the
// heap; 0x1c the text to put in the entry): they answer 0, or 4 when no memory could be had.
int ARENA_THIS textitem_fill(void *list, void *item);  // 0x5d4c50: the text at 0x4, 0 at 0x8
int ARENA_THIS textitem_kill(void *list, void *item);  // 0x5d4cc0 (and 0x5d4860, the same code)
int ARENA_THIS keyitem_fill(void *list, void *item);   // 0x5d47d0: the text at 0x4, then the 16 bytes word 0x20 points to
int ARENA_THIS keyitem_kill(void *list, void *item);   // 0x5d4860
int ARENA_THIS addritem_fill(void *list, void *item);  // 0x5d4890: two texts (0x1c, 0x30), a 16-byte key and four words
int ARENA_THIS addritem_kill(void *list, void *item);  // 0x5d4990
// The address list's sort (0x5d49d0) by the 16-byte key at 0xc of each item, and the key's comparison (0x5d4bb0: -1, 0
// or 1; a word, two half-words and eight bytes, all unsigned).
struct game_strlist;
void ARENA_THIS addrlist_sort(struct game_strlist *l);
int ARENA_THIS addr_compare(void *unused, const void *a, const void *b);
