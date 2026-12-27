// The Jackal network library under the NetDaemon, the parts that can be checked without a DirectPlay session:
// the message queue class (0x6339c0..0x634270), the zlib compress/uncompress wrappers (0x634280, 0x634330), the
// thin DirectPlay wrappers (0x62ed40, 0x62edb0, 0x62edd0, 0x62ee00, the player-flag callback 0x62ee20, the
// session flag 0x631b30/0x632070, the service and session enumerations 0x62e250 and 0x62e420), the network
// object's player-record helpers (0x631a20, 0x632300, the player list send 0x62d5f0, add 0x632cc0 and drop 0x632350),
// the keep-alive ticks (0x631a60, 0x6320e0), the sends (0x62f8a0, with its waits for answers, resends and the
// timed-out question; the group sends 0x62f390 and 0x62eea0; the raw send 0x630080), the DirectPlay error text
// 0x631ba0, the receive side (the poll 0x630a00 and its uncalled siblings 0x630980..0x630b80, the packet check
// 0x632fa0), the enumeration callbacks (0x630bf0, 0x630c30, the uncalled 0x630c80), the service open 0x62e2a0
// (DirectPlayCreate, the interface and the caps) and the version check 0x62d570.
// Reimplemented from terranx.exe 2.0's disassembly; neither OpenSMACX nor Thinker has them.
//
// It also has the session join 0x62e540 (its frame's unset word, the session description's user word, reached through
// an asm entry; the sweep calls both runs through jl_stale_call) and create 0x62eaa0, the network thread 0x632740 and
// its DirectPlay receive 0x6327e0; the sweep runs them on the made-up object with _beginthread, _endthread, do_task,
// the Font calls, parse_num, the sound engine's version bits and the player add mocked, and SetEvent and
// PostThreadMessageA swapped in the import table. Elsewhere: the start 0x62d8e0 is netopen.c's, the library's close
// 0x62d500 and the thunk 0x62c850 smallfn.c's, the session window (0x63bb20-0x63cef0, 0x633010, 0x633160) jacksess.c's,
// the DirectDraw chooser and set-up 0x62c860..0x62d2c0 src/ui/ddsetup.c's, the voice list's add 0x633180 jackdd.c's,
// the session window's users 0x630d70 (a service chooser) and 0x631050 (a session lobby) jacklobby.c's.
// Left to the original: the static
// constructors and destructors (0x62d6a0), the 16-byte stubs 0x6339a0/0x6339b0 and the constant stubs (0x62ed30, the
// lone rets 0x62ee80, 0x62ee90, 0x631a10), all shorter than a jump.
// DirectPlay (0x9be600) is never set in Chiron, so the DirectPlay paths are reached only by the sweep; the sweep swaps
// WinExec and DirectPlayCreate too, so it starts no program and creates nothing.
//
// The queue (0x24 bytes): head, tail, count and a critical section at 0xc. A node (0x18 bytes, from mem_get) holds
// three words a (0), b (4) and c (8), a data block (0xc, from mem_get) and its size (0x10), and the next node (0x14).
// The network object has three of them (0xe8, 0x10c, 0x130: see jackalnet.c); b is the sender, c the answer of a
// take. Every operation runs under the critical section:
// - put (0x633ab0) appends a node with a copy of the data; a failed mem_get answers 4 (a node already linked stays,
//   uncounted, when its data block fails); a size of 0 leaves the node's data and size words as mem_get gave them.
//   0x633ba0 is the same at the front (no caller).
// - the takes copy a node's data out, free it and the node, unlink it and answer c: 0x633f70 the first node,
//   0x633d90 the first with a given b, 0x633e80 one with a given a and 0x633c90 one with both (the last two have no
//   caller). The tail is never updated, so taking the last node leaves it dangling, as in the original. 0x633d90
//   and 0x633c90 free the data even when no destination is given; the others free it only after a copy.
// - the peeks (0x634200 first, 0x6340c0 by b, 0x634160 by a, 0x634020 by both; the last two have no caller) copy the
//   data out and answer c, leaving the node.
// - empty (0x633a50) frees every node and its data; the destructor (0x6339e0) also deletes the critical section.
//
// compress (0x634280) and uncompress (0x634330) are zlib 1.0.2's, over the zlib built into the game (deflateInit_
// 0x63cf00, deflate 0x63d1a0, deflateEnd 0x63d4d0, inflateInit_ 0x63e0f0, inflate 0x63e110, inflateEnd 0x63df90),
// called at their addresses (zlib.c rebuilds that zlib).
//
// Checks. These functions run only in a network game. In shadow mode the game's calls run the original (counted);
// the sweep (chained from jackalnet's) runs the original and ours from the same made-up queue, object and globals,
// with mem_get and free mocked by a pool (so both runs get the same blocks), the critical-section and other kernel32
// imports swapped for recorders on the sweep thread, and a made-up DirectPlay object whose vtable slots are
// recorders, and compares the calls, the answers, the object, the pool and the globals. The functions with no
// caller are hooked with HOOK_LATE (ours in every mode, no shadow entry), and the sweep compares them against the
// original through their trampolines (jl_orig).
// The send's pump (0x632db0) and reset (0x62e010) are jackalnet's hooks, so their mocks are in a second module,
// jacknet_lib_late, listed after jackalnet so that they chain in front; the module itself sits between arena and
// netwrap, so that netwrap's and jackalnet's mocks chain in front of its hooks and its mem_get mock in front of
// arena's. The wait (WaitForMultipleObjects), ResetEvent and MessageBoxA are swapped in the import table on the
// sweep thread too: the sweep never shows a message box. The group sends read words of their frame they never set;
// their entries are assembly that hands the body the words under the entry stack pointer, and the sweep calls both
// runs through jl_stale_call, which puts the same words there. The mocks on functions other modules hook (the error
// popup 0x627260, the set-up search 0x628f30, the lists' adds 0x401760 and 0x401d80) are in jacknet_lib_mocks,
// listed after netturn_mocks. scene.c's `host net_sends` writes its recorder over the raw send's hook.
#include "jacknet_lib.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "hooks.h"

#define STD __attribute__((stdcall))

enum {
    DPLAY = 0x9be600,           // the DirectPlay object (never set in Chiron)
    PLAYER_RECORDS = 0x9be4bc,  // pointer to the network object's player records (0x154)
    ENUM_CONTEXT = 0x9be5f0,    // the service enumeration's argument, while it runs
    IMP_INIT_CS = 0x669168, IMP_DELETE_CS = 0x669170, IMP_LEAVE_CS = 0x669174, IMP_ENTER_CS = 0x66917c,
    IMP_DP_ENUMERATE = 0x669028,  // DPLAYX ordinal 2, DirectPlayEnumerateA
    FN_MEM_GET = 0x5d4510, FN_FREE = 0x644ef2, FN_MEMCPY = 0x645930, FN_MEMSET = 0x6465f0,
    FN_DEFLATE_INIT = 0x63cf00, FN_DEFLATE = 0x63d1a0, FN_DEFLATE_END = 0x63d4d0,
    FN_INFLATE_INIT = 0x63e0f0, FN_INFLATE = 0x63e110, FN_INFLATE_END = 0x63df90,
    ZLIB_VERSION_STR = 0x697f28,  // "1.0.2"
    SERVICE_CALLBACK = 0x630bf0,
    SESSION_CALLBACK = 0x630c30, SESSION_LIST = 0x9be4e8,
    OLD_HOST = 0x9be5fc, CHECKING = 0x9be60c, SENDING = 0x9be610, LEAVE_WORD = 0x9b2068,
    IMP_TIME_GET_TIME = 0x669368,
    FN_DO_SOUND = 0x5fd2b0, FN_SEND = 0x62f8a0, FN_SEND_2 = 0x62f390, FN_PLAYER_DROP = 0x632350,
    FN_SEND_PLAYERS = 0x62d5f0, FN_ADDR_ADD = 0x633180, FN_ADDR_SORT = 0x5d49d0, FN_STRCAT = 0x645470,
    FN_PARSE_SAYS = 0x625ec0, FN_POPUP_5 = 0x627200, FN_POPUP_2 = 0x627160,
};

static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static int32_t *f32(void *o, int off) { return (int32_t *)((uint8_t *)o + off); }
static void *import(uint32_t slot) { return *(void **)game_at(slot); }
static void **dp_vtable(void *dp) { return *(void ***)dp; }

static void *mem_get(int size) { return ((void *(*)(int))game_at(FN_MEM_GET))(size); }
static void mem_free(void *p) { ((void (*)(void *))game_at(FN_FREE))(p); }
static void mem_copy(void *d, const void *s, int n) { ((void *(*)(void *, const void *, int))game_at(FN_MEMCPY))(d, s, n); }
static void cs_call(uint32_t slot, void *cs) { ((void(STD *)(void *))import(slot))(cs); }

// ---- The queue ----

struct jq_node {
    int32_t a, b, c;
    void *data;
    int32_t size;
    struct jq_node *next;
};
_Static_assert(sizeof(struct jq_node) == 0x18, "queue node");
struct jq {
    struct jq_node *head, *tail;
    int32_t count;
    uint8_t cs[0x18];
};
_Static_assert(sizeof(struct jq) == 0x24, "queue");

// 0x6339c0
void *THISCALL jq_init(void *queue) {
    struct jq *q = queue;
    q->head = NULL, q->tail = NULL, q->count = 0;
    cs_call(IMP_INIT_CS, q->cs);
    return q;
}

// The empty's loop, shared by the destructor: each node's data freed (the word cleared), then the node.
static void jq_free_nodes(struct jq *q) {
    while (q->head) {
        struct jq_node *n = q->head, *next = n->next;
        if (n->data) {
            mem_free(n->data);
            q->head->data = NULL;
        }
        if (q->head) mem_free(q->head);
        q->head = next;
    }
    q->tail = NULL, q->count = 0;
}

// 0x6339e0
void THISCALL jq_close(void *queue) {
    struct jq *q = queue;
    cs_call(IMP_ENTER_CS, q->cs);
    jq_free_nodes(q);
    cs_call(IMP_LEAVE_CS, q->cs);
    cs_call(IMP_DELETE_CS, q->cs);
}

// 0x633a50
void THISCALL jq_empty(void *queue) {
    struct jq *q = queue;
    cs_call(IMP_ENTER_CS, q->cs);
    jq_free_nodes(q);
    cs_call(IMP_LEAVE_CS, q->cs);
}

// The rest of a put once the node is linked: its words, its data, the count.
static int jq_fill(struct jq *q, struct jq_node *n, const void *data, int size, int b, int a, int c) {
    n->b = b, n->a = a, n->c = c;
    if (size) {
        n->data = mem_get(size);
        if (!n->data) {
            cs_call(IMP_LEAVE_CS, q->cs);
            return 4;
        }
        if (data) mem_copy(n->data, data, size);
        n->size = size;
    }
    q->count++;
    cs_call(IMP_LEAVE_CS, q->cs);
    return 0;
}

// 0x633ab0
int THISCALL jq_put(void *queue, const void *data, int size, int b, int a, int c) {
    struct jq *q = queue;
    cs_call(IMP_ENTER_CS, q->cs);
    struct jq_node *n;
    if (!q->head) {
        n = mem_get(0x18);
        q->head = n;
        if (!n) {
            cs_call(IMP_LEAVE_CS, q->cs);
            return 4;
        }
    } else {
        q->tail->next = mem_get(0x18);
        n = q->tail->next;
        if (!n) {
            cs_call(IMP_LEAVE_CS, q->cs);
            return 4;
        }
    }
    q->tail = n;
    n->next = NULL;
    return jq_fill(q, n, data, size, b, a, c);
}

// 0x633ba0 (no caller): the same at the front.
int THISCALL jq_put_front(void *queue, const void *data, int size, int b, int a, int c) {
    struct jq *q = queue;
    cs_call(IMP_ENTER_CS, q->cs);
    struct jq_node *n;
    if (!q->head) {
        n = mem_get(0x18);
        q->head = n;
        if (!n) {
            cs_call(IMP_LEAVE_CS, q->cs);
            return 4;
        }
        q->tail = n;
        n->next = NULL;
    } else {
        n = mem_get(0x18);
        if (!n) {
            cs_call(IMP_LEAVE_CS, q->cs);
            return 4;
        }
        n->next = q->head;
        q->head = n;
    }
    return jq_fill(q, q->head, data, size, b, a, c);
}

// What a take matches on.
enum { MATCH_FIRST, MATCH_B, MATCH_A, MATCH_BOTH };
static struct jq_node *jq_find(struct jq *q, int match, int b, int a, struct jq_node **prev) {
    struct jq_node *p = NULL;
    for (struct jq_node *n = q->head; n; p = n, n = n->next) {
        if (match == MATCH_FIRST || (match == MATCH_B && n->b == b) || (match == MATCH_A && n->a == a) ||
            (match == MATCH_BOTH && n->b == b && n->a == a)) {
            if (prev) *prev = p;
            return n;
        }
    }
    return NULL;
}

// A take: found (or 0), the size out, the data copied out and freed (free_always: even with no destination), the
// node unlinked (the tail left as it is), the words out, the node freed.
static int jq_take(struct jq *q, int match, void *dst, int b, int a, int32_t *b_out, int32_t *a_out, int32_t *size_out,
                   int free_always) {
    cs_call(IMP_ENTER_CS, q->cs);
    struct jq_node *prev = NULL, *n = q->head ? jq_find(q, match, b, a, &prev) : NULL;
    if (!n) {
        cs_call(IMP_LEAVE_CS, q->cs);
        return 0;
    }
    if (size_out) *size_out = n->size;
    if (n->data && (free_always || dst)) {
        if (dst) mem_copy(dst, n->data, n->size);
        if (n->data) mem_free(n->data);
        n->data = NULL;
    }
    if (!prev) q->head = q->head->next;
    else prev->next = n->next;
    if (b_out) *b_out = n->b;
    if (a_out) *a_out = n->a;
    int32_t c = n->c;
    mem_free(n);
    q->count--;
    cs_call(IMP_LEAVE_CS, q->cs);
    return c;
}

// 0x633f70: the first node.
int THISCALL jq_take_first(void *queue, void *dst, int32_t *b_out, int32_t *a_out, int32_t *size_out) {
    return jq_take(queue, MATCH_FIRST, dst, 0, 0, b_out, a_out, size_out, 0);
}
// 0x633d90: the first node from b.
int THISCALL jq_take_b(void *queue, void *dst, int b, int32_t *a_out, int32_t *size_out) {
    return jq_take(queue, MATCH_B, dst, b, 0, NULL, a_out, size_out, 1);
}
// 0x633e80 (no caller): the first node with a.
int THISCALL jq_take_a(void *queue, void *dst, int32_t *b_out, int a, int32_t *size_out) {
    return jq_take(queue, MATCH_A, dst, 0, a, b_out, NULL, size_out, 0);
}
// 0x633c90 (no caller): the first node with b and a.
int THISCALL jq_take_both(void *queue, void *dst, int b, int a, int32_t *size_out) {
    return jq_take(queue, MATCH_BOTH, dst, b, a, NULL, NULL, size_out, 1);
}

// A peek: the size and data out, the words out, c.
static int jq_peek(struct jq *q, int match, void *dst, int b, int a, int32_t *b_out, int32_t *a_out, int32_t *size_out) {
    cs_call(IMP_ENTER_CS, q->cs);
    struct jq_node *n = q->head ? jq_find(q, match, b, a, NULL) : NULL;
    if (!n) {
        cs_call(IMP_LEAVE_CS, q->cs);
        return 0;
    }
    if (size_out) *size_out = n->size;
    if (n->data && dst) mem_copy(dst, n->data, n->size);
    if (b_out) *b_out = n->b;
    if (a_out) *a_out = n->a;
    int32_t c = n->c;
    cs_call(IMP_LEAVE_CS, q->cs);
    return c;
}

// 0x634200
int THISCALL jq_peek_first(void *queue, void *dst, int32_t *b_out, int32_t *a_out, int32_t *size_out) {
    return jq_peek(queue, MATCH_FIRST, dst, 0, 0, b_out, a_out, size_out);
}
// 0x6340c0
int THISCALL jq_peek_b(void *queue, void *dst, int b, int32_t *a_out, int32_t *size_out) {
    return jq_peek(queue, MATCH_B, dst, b, 0, NULL, a_out, size_out);
}
// 0x634160 (no caller)
int THISCALL jq_peek_a(void *queue, void *dst, int32_t *b_out, int a, int32_t *size_out) {
    return jq_peek(queue, MATCH_A, dst, 0, a, b_out, NULL, size_out);
}
// 0x634020 (no caller)
int THISCALL jq_peek_both(void *queue, void *dst, int b, int a, int32_t *size_out) {
    return jq_peek(queue, MATCH_BOTH, dst, b, a, NULL, NULL, size_out);
}

// ---- zlib's compress and uncompress ----

struct z_stream_102 {
    const uint8_t *next_in;
    uint32_t avail_in, total_in;
    uint8_t *next_out;
    uint32_t avail_out, total_out;
    char *msg;
    void *state;
    void *zalloc, *zfree, *opaque;
    int32_t data_type;
    uint32_t adler, reserved;
};
_Static_assert(sizeof(struct z_stream_102) == 0x38, "z_stream");

// 0x634280
int jn_compress(uint8_t *dest, uint32_t *dest_len, const uint8_t *source, uint32_t source_len) {
    struct z_stream_102 s;
    s.next_in = source, s.avail_in = source_len;
    s.next_out = dest, s.avail_out = *dest_len;
    s.zalloc = NULL, s.zfree = NULL, s.opaque = NULL;
    int err = ((int (*)(void *, int, const char *, int))game_at(FN_DEFLATE_INIT))(&s, -1, game_at(ZLIB_VERSION_STR), 0x38);
    if (err) return err;
    err = ((int (*)(void *, int))game_at(FN_DEFLATE))(&s, 4);
    if (err != 1) {
        ((int (*)(void *))game_at(FN_DEFLATE_END))(&s);
        return err ? err : -5;
    }
    *dest_len = s.total_out;
    return ((int (*)(void *))game_at(FN_DEFLATE_END))(&s);
}

// 0x634330 (the stream's opaque word is not set, as in zlib 1.0.2: inflateInit_ sets it with zalloc)
int jn_uncompress(uint8_t *dest, uint32_t *dest_len, const uint8_t *source, uint32_t source_len) {
    struct z_stream_102 s;
    s.next_in = source, s.avail_in = source_len;
    s.next_out = dest, s.avail_out = *dest_len;
    s.zalloc = NULL, s.zfree = NULL;
    int err = ((int (*)(void *, const char *, int))game_at(FN_INFLATE_INIT))(&s, game_at(ZLIB_VERSION_STR), 0x38);
    if (err) return err;
    err = ((int (*)(void *, int))game_at(FN_INFLATE))(&s, 4);
    if (err != 1) {
        ((int (*)(void *))game_at(FN_INFLATE_END))(&s);
        return err;
    }
    *dest_len = s.total_out;
    return ((int (*)(void *))game_at(FN_INFLATE_END))(&s);
}

// ---- The DirectPlay wrappers ----

// 0x62ed40: a group made (DirectPlay's slot 5, with a name block whose word 0xc is `name`): its id, or 0 on failure;
// 0 without DirectPlay.
int STD jn_dp_create_group(int name) {
    void *dp = (void *)(intptr_t)*word(DPLAY);
    if (!dp) return 0;
    int32_t block[4];
    ((void *(*)(void *, int, size_t))game_at(FN_MEMSET))(block, 0, sizeof block);
    block[3] = name;
    block[0] = 0x10;
    int32_t id;
    int hr = ((int(STD *)(void *, int32_t *, void *, void *, int, int))dp_vtable(dp)[5])(dp, &id, block, NULL, 0, 0);
    return hr ? 0 : id;
}

// 0x62edb0: a group destroyed (slot 8): DirectPlay's answer, or 0 without it.
int STD jn_dp_destroy_group(int group) {
    void *dp = (void *)(intptr_t)*word(DPLAY);
    if (!dp) return 0;
    return ((int(STD *)(void *, int))dp_vtable(dp)[8])(dp, group);
}

// 0x62edd0: a player added to a group (slot 3): 1 on failure, 0 on success, 7 without DirectPlay.
int STD jn_dp_add_to_group(int group, int player) {
    void *dp = (void *)(intptr_t)*word(DPLAY);
    if (!dp) return 7;
    return ((int(STD *)(void *, int, int))dp_vtable(dp)[3])(dp, group, player) != 0;
}

// 0x62ee00 (no caller): a player taken out of a group (slot 7): DirectPlay's answer, or 0.
int STD jn_dp_remove_from_group(int group, int player) {
    void *dp = (void *)(intptr_t)*word(DPLAY);
    if (!dp) return 0;
    return ((int(STD *)(void *, int, int))dp_vtable(dp)[7])(dp, group, player);
}

// 0x62ee20: the enumeration callback of the sends: the record of `player` (among the sixteen at *0x9be4bc) is marked
// (word 8) when its flags byte 0x14 has bit 2. Answers 1 (go on), or 0 without records.
int STD jn_player_mark(int player, int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    uint8_t *r = (uint8_t *)(intptr_t)*word(PLAYER_RECORDS);
    if (!r) return 0;
    for (int i = 0; i < 16; i++, r += 0x58)
        if (*f32(r, 0) == player) {
            if (r[0x14] & 2) *f32(r, 8) = 1;
            return 1;
        }
    return 1;
}

// 0x631b30 and 0x632070: the session's flag 0x20 set or cleared (GetSessionDesc, slot 22, twice: the size, then the
// block from mem_get; SetSessionDesc, slot 31), when there is DirectPlay and the object's flag 0x10000 is set.
static void session_flag(void *net, int on) {
    void *dp = (void *)(intptr_t)*word(DPLAY);
    if (!dp || !(*f32(net, 0xd8) & 0x10000)) return;
    int32_t size;
    ((int(STD *)(void *, void *, int32_t *))dp_vtable(dp)[22])(dp, NULL, &size);
    int32_t *desc = mem_get(size);
    dp = (void *)(intptr_t)*word(DPLAY);
    ((int(STD *)(void *, void *, int32_t *))dp_vtable(dp)[22])(dp, desc, &size);
    if (on) desc[1] |= 0x20;
    else desc[1] &= ~0x20;
    dp = (void *)(intptr_t)*word(DPLAY);
    ((int(STD *)(void *, void *, int))dp_vtable(dp)[31])(dp, desc, 0);
    if (desc) mem_free(desc);
}
void THISCALL jn_session_lock(void *net) { session_flag(net, 1); }
void THISCALL jn_session_unlock(void *net) { session_flag(net, 0); }

// 0x632300: every player record's word 0x10 cleared, and the object's flag 0x40000 set or cleared.
void THISCALL jn_players_reset(void *net, int on) {
    for (int i = 0; i < 16; i++) *f32(net, 0x164 + 0x58 * i) = 0;
    if (on) *f32(net, 0xd8) |= 0x40000;
    else *f32(net, 0xd8) &= ~0x40000;
}

// 0x631a20: the name of the player with id `player` (the record's text at 0x15), or NULL.
char *THISCALL jn_player_name(void *net, int player) {
    int i = 0;
    while (i < 16 && *f32(net, 0x154 + 0x58 * i) != player) i++;
    return i == 16 ? NULL : (char *)net + 0x169 + 0x58 * i;
}

// 0x62e250: the service providers enumerated (DirectPlayEnumerateA with the callback 0x630bf0), with `what` in
// 0x9be5f0 while it runs: 0x10 without `what`, 7 without the object's word 0x6e8, else 1 when the call failed.
int THISCALL jn_enum_services(void *net, int what) {
    if (!what) return 0x10;
    if (!*f32(net, 0x6e8)) return 7;
    *word(ENUM_CONTEXT) = what;
    int r = ((int(STD *)(void *, void *))import(IMP_DP_ENUMERATE))(game_at(SERVICE_CALLBACK), NULL);
    *word(ENUM_CONTEXT) = 0;
    return r != 0;
}

// ---- The network object's player bookkeeping and its two ticks ----
//
// The player records (sixteen of 0x58 bytes at 0x154): the id (0), the time last heard from (0x10), the flags byte
// (0x14; bit 1 the host) and the name (0x15). 0x760 is our own id, 0x764 the host's, 0x6dc the number of players,
// 0xdc the time of the last keep-alive, 0xe0 the time-out, 0xd8 the flags (0x40000: time-outs watched; 0x40000000: a
// talk being sent). The object's vtable slots 1, 2 and 5 tell the game of a player come, gone and a new host.

static void *vslot(void *o, int slot) { return (*(void ***)o)[slot]; }
static uint32_t time_now(void) { return ((uint32_t(STD *)(void))import(IMP_TIME_GET_TIME))(); }
static int send_message(void *net, const void *data, int size, int to, int flags, int wait) {
    return ((int(THISCALL *)(void *, const void *, int, int, int, int))game_at(FN_SEND))(net, data, size, to, flags, wait);
}
static int player_drop_call(void *net, int player, int quiet) {
    return ((int(THISCALL *)(void *, int, int))game_at(FN_PLAYER_DROP))(net, player, quiet);
}
static char *say_text(uint32_t addr) { return game_at(addr); }

// 0x631a60: the pump's tick. With a talk being sent (0x40000000), the flag is cleared once the talk object's backlog
// (slot 37) is under 50; otherwise a backlog over 100 sets the flag and stops the talk (slot 8), and else the next
// recorded block (slot 34) is sent to the talk's players (0xd4; 0x62f390 when 0x54 is set, else 0x62f8a0, flag
// 0x100) and handed back (slot 35).
void THISCALL jn_tick(void *net) {
    uint8_t *o = net;
    ((int (*)(void))game_at(FN_DO_SOUND))();
    void *sub = o + 0x58;
    if (*f32(o, 0xd8) & 0x40000000) {
        if (((uint32_t(THISCALL *)(void *))vslot(sub, 37))(sub) < 0x32) *f32(o, 0xd8) &= ~0x40000000;
        return;
    }
    if (((uint32_t(THISCALL *)(void *))vslot(sub, 37))(sub) > 0x64) {
        *f32(o, 0xd8) |= 0x40000000;
        ((void(THISCALL *)(void *))vslot(sub, 8))(sub);
        return;
    }
    int32_t *block = ((int32_t * (THISCALL *)(void *)) vslot(sub, 34))(sub);
    if (!block) return;
    uint32_t fn = *f32(o, 0x54) ? FN_SEND_2 : FN_SEND;
    ((int(THISCALL *)(void *, int, int, int, int, int))game_at(fn))(o, block[6], block[8] - block[6], *f32(o, 0xd4), 0x100, 0);
    ((void(THISCALL *)(void *, void *))vslot(sub, 35))(sub, block);
}

// 0x6320e0: the pump's second tick: with DirectPlay, every two seconds a keep-alive (flag 0x20) is sent, unless one
// is being sent (0x9be610); then, unless a pass is running (0x9be60c) and with time-outs watched, players not heard
// from within the time-out are dropped (0x632350, which answers 0 when it keeps the player): the host checks every
// other player, a player whose id is record 1's checks record 0, and any other checks records 0 and 1 and, when both
// are late, asks for the host to be dropped (-1). The last case leaves 0x9be60c set when a record is not late.
void THISCALL jn_tick_2(void *net) {
    uint8_t *o = net;
    if (!*word(DPLAY)) return;
    if (time_now() - 2000 <= (uint32_t)*f32(o, 0xdc)) return;
    if (*word(SENDING)) return;
    *word(SENDING) = 1;
    send_message(o, NULL, 0, 0, 0x20, 0);
    *f32(o, 0xdc) = (int32_t)time_now();
    *word(SENDING) = 0;
    if (*word(CHECKING)) return;
    *word(CHECKING) = 1;
    if (*f32(o, 0xd8) & 0x40000) {
        int32_t me = *f32(o, 0x760);
        if (me == *f32(o, 0x764)) {
            for (int i = 0; i < 16; i++) {
                uint8_t *r = o + 0x154 + 0x58 * i;
                int32_t id = *f32(r, 0), heard = *f32(r, 0x10);
                if (!id || id == *f32(o, 0x760) || !heard) continue;
                if (time_now() - (uint32_t)heard <= (uint32_t)*f32(o, 0xe0)) continue;
                if (!player_drop_call(o, *f32(r, 0), 0)) *f32(r, 0x10) = (int32_t)time_now();
            }
        } else if (me == *f32(o, 0x1ac)) {
            int32_t heard = *f32(o, 0x164);
            if (heard && time_now() - (uint32_t)heard > (uint32_t)*f32(o, 0xe0) && !player_drop_call(o, *f32(o, 0x154), 0))
                *f32(o, 0x164) = (int32_t)time_now();
        } else {
            for (int k = 0; k < 2; k++) {
                int32_t heard = *f32(o, 0x164 + 0x58 * k);
                if (!heard || time_now() - (uint32_t)heard < (uint32_t)*f32(o, 0xe0)) return;  // (0x9be60c stays set)
            }
            if (!player_drop_call(o, -1, 0)) {
                int32_t t = (int32_t)time_now();
                *f32(o, 0x1bc) = t;
                *f32(o, 0x164) = t;
            }
        }
    }
    *word(CHECKING) = 0;
}

// 0x632290 (no caller): our player's DirectPlay data byte (GetPlayerData, slot 20) with bit 2 set or cleared, written
// back (SetPlayerData, slot 29).
void THISCALL jn_player_host_bit(void *net, int on) {
    void *dp = (void *)(intptr_t)*word(DPLAY);
    if (!dp) return;
    uint8_t byte;
    int32_t size = 1;
    if (((int(STD *)(void *, int, void *, int32_t *, int))dp_vtable(dp)[20])(dp, *f32(net, 0x760), &byte, &size, 0)) return;
    if (on) byte |= 2;
    else byte &= ~2;
    dp = (void *)(intptr_t)*word(DPLAY);
    ((int(STD *)(void *, int, void *, int, int))dp_vtable(dp)[29])(dp, *f32(net, 0x760), &byte, 1, 2);
}

// 0x62d5f0: the host sends the player list (flag 0x10, waited for): a count byte, then per player (0x28 bytes from
// offset 4) the id, the name and the flags byte, in a block of 44 bytes a player plus 4 from mem_get. Each record's
// name is cut to 31 characters first, in the record itself.
void THISCALL jn_send_players(void *net) {
    uint8_t *o = net;
    if (*f32(o, 0x760) != *f32(o, 0x764)) return;
    int n = *f32(o, 0x6dc);
    if (!n) return;
    int size = n * 44 + 4;
    uint8_t *p = mem_get(size);
    p[0] = (uint8_t)n;
    for (int i = 0; i < n; i++) {
        uint8_t *r = o + 0x154 + 0x58 * i, *e = p + 4 + 0x28 * i;
        *f32(e, 0) = *f32(r, 0);
        e[4] = 0;
        r[0x34] = 0;
        ((char *(*)(char *, const char *))game_at(FN_STRCAT))((char *)e + 4, (char *)r + 0x15);
        *f32(e, 0x24) = r[0x14];
    }
    send_message(o, p, size, 0, 0x10, 1);
    if (p) mem_free(p);
}

// 0x632cc0: a player come (name, id, flags byte): unless the id is known, it takes the first free record (none when
// all sixteen are taken), with flag 1 making it the host; the count goes up, the host sends the list (0x62d5f0), the
// game is told (slot 1), the address list at 0xb0 gets the id (0x633180) and its current item is told (slot 33).
// With all records taken the record past the sixteenth is read, as in the original.
void THISCALL jn_player_add(void *net, const char *name, int id, int flags) {
    uint8_t *o = net;
    int i = 0;
    for (; i < 16; i++) {
        int32_t have = *f32(o, 0x154 + 0x58 * i);
        if (!have) break;
        if (have == id) return;
    }
    if (i < 16) {
        uint8_t *r = o + 0x154 + 0x58 * i;
        *f32(r, 0) = id;
        r[0x14] = (uint8_t)flags;
        r[0x15] = 0;
        ((char *(*)(char *, const char *))game_at(FN_STRCAT))((char *)r + 0x15, name);
        if (flags & 1) *f32(o, 0x764) = id;
    }
    (*f32(o, 0x6dc))++;
    if (*f32(o, 0x760) == *f32(o, 0x764)) ((void(THISCALL *)(void *))game_at(FN_SEND_PLAYERS))(o);
    uint8_t *r = o + 0x154 + 0x58 * i;
    ((void(THISCALL *)(void *, char *, int))vslot(o, 1))(o, (char *)r + 0x15, *f32(r, 0));
    uint8_t *list = o + 0xb0;
    ((void(THISCALL *)(void *, int))game_at(FN_ADDR_ADD))(list, *f32(r, 0));
    void *item = *f32(list, 8) ? (void *)(intptr_t)*f32((void *)(intptr_t)*f32(list, 0xc), 8) : NULL;
    ((void(THISCALL *)(void *, int, int, int))vslot(item, 33))(item, 0x1000, 0, 0);
}

// The record index of a player, or 16.
static int record_of(uint8_t *o, int id) {
    int i = 0;
    while (i < 16 && *f32(o, 0x154 + 0x58 * i) != id) i++;
    return i;
}
static char *name_of(uint8_t *o, int id) {
    int i = record_of(o, id);
    return i == 16 ? NULL : (char *)o + 0x169 + 0x58 * i;
}
static void says(int slot, const char *text) {
    ((int (*)(int, const char *, int, int))game_at(FN_PARSE_SAYS))(slot, text, -1, -1);
}
static int pop5(uint32_t label, uint32_t file) {
    return ((int (*)(const char *, const char *, int, int, int))game_at(FN_POPUP_5))(say_text(label), say_text(file), 1, 0, 0);
}
// The time-out picker (0x627160): 5, 10, 20 or 30 seconds. Answers 0.
static int pick_timeout(uint8_t *o, uint32_t label, uint32_t file) {
    static const int32_t timeouts[4] = {5000, 10000, 20000, 30000};
    uint32_t pick = ((uint32_t(*)(const char *, const char *, int))game_at(FN_POPUP_2))(say_text(label), say_text(file), 0);
    if (pick <= 3) *f32(o, 0xe0) = timeouts[pick];
    return 0;
}

// 0x632350: a player dropped. Unknown ids answer 0. When asked by the time-out watch (`quiet` 0), a player asks
// whether to drop the host (NET_OKTODROPHOSTS: 0 leaves the game, setting 0x9b2068; 2 picks a new time-out) and the
// host or the player of record 1 asks about the player (NET_OKTODROPCLIENT/HOST: 1 keeps it, 2 picks a time-out).
// Dropping: the record's name kept, the later records moved down (the last stays), a new host (record 0) when it was
// the host (0x9be5fc the old one, slot 5 told), the count down, the game told (slot 2), the address list's node for
// the id taken off (the list told, its item and the node deleted through their vtables), and, when not quiet, the
// others told (flag 0x80, the id, waited for). Answers 1.
int THISCALL jn_player_drop(void *net, int id, int quiet) {
    uint8_t *o = net;
    if (record_of(o, id) == 16) return 0;
    if (!quiet) {
        int32_t me = *f32(o, 0x760);
        if (me != *f32(o, 0x764) && me != *f32(o, 0x1ac)) {
            says(0, name_of(o, *f32(o, 0x154)));
            says(1, name_of(o, *f32(o, 0x1ac)));
            int r = pop5(0x697e8c, 0x697e78);
            if (r == 0) {
                *word(LEAVE_WORD) = 1;
                return 1;
            }
            if (r == 2) return pick_timeout(o, 0x697ea8, 0x697e94);
            return 0;
        }
        says(0, name_of(o, id));
        int r = pop5(0x697ed8, *f32(o, 0x760) == *f32(o, 0x764) ? 0x697eb0 : 0x697ec4);
        if (r == 1) return 0;
        if (r == 2) return pick_timeout(o, 0x697ef4, 0x697ee0);
    }
    char name[0x100];
    name[0] = 0;
    int i = record_of(o, id);
    if (i < 16) {
        ((char *(*)(char *, const char *))game_at(FN_STRCAT))(name, (char *)o + 0x169 + 0x58 * i);
        for (int k = i; k < 15; k++) memmove(o + 0x154 + 0x58 * k, o + 0x154 + 0x58 * (k + 1), 0x58);
    }
    if (id == *f32(o, 0x764)) {
        *word(OLD_HOST) = *f32(o, 0x764);
        *f32(o, 0x764) = *f32(o, 0x154);
        ((void(THISCALL *)(void *))vslot(o, 5))(o);
    }
    (*f32(o, 0x6dc))--;
    ((void(THISCALL *)(void *, char *, int))vslot(o, 2))(o, name, id);
    uint8_t *l = o + 0xb0;
    if (*f32(l, 8)) {
        int n = *f32(l, 0x10);
        for (int k = 0; k < n; k++) {
            uint8_t *cur = (uint8_t *)(intptr_t)*f32(l, 0xc);
            if (*f32(cur, 4) != id) {
                *f32(l, 0xc) = *f32(cur, 0xc);
                continue;
            }
            uint8_t *next = (uint8_t *)(intptr_t)*f32(cur, 0xc), *prev = (uint8_t *)(intptr_t)*f32(cur, 0x10);
            *f32(next, 0x10) = (int32_t)(intptr_t)prev;
            cur = (uint8_t *)(intptr_t)*f32(l, 0xc);
            *f32((void *)(intptr_t)*f32(cur, 0x10), 0xc) = *f32(cur, 0xc);
            uint8_t *node = (uint8_t *)(intptr_t)*f32(l, 0xc);
            if (node == (uint8_t *)(intptr_t)*f32(l, 8)) *f32(l, 8) = *f32(node, 0xc);
            *f32(l, 0xc) = *f32(node, 0xc);
            void *item = (void *)(intptr_t)*f32(node, 8);
            ((void(THISCALL *)(void *, void *))vslot(l, 1))(l, item);
            if (item) ((void(THISCALL *)(void *, int))vslot(item, 2))(item, 1);
            *f32(node, 8) = 0;
            if (node) {
                uint8_t *base = node + ((const int32_t *)*(void **)node)[1];
                ((void(THISCALL *)(void *, int))vslot(base, 0))(base, 1);
            }
            (*f32(l, 0x10))--;
            break;
        }
        if (!*f32(l, 0x10)) *f32(l, 8) = 0;
        *f32(l, 0x14) = *f32(l, 0x10) - 1;
    }
    if (!quiet) send_message(o, &id, 4, 0, 0x80, 1);
    return 1;
}

// 0x62e420: the sessions enumerated into an address list (EnumSessions, slot 13, with the callback 0x630c30 and the
// list in 0x9be4e8 meanwhile; the session's GUID from the block at 0x6e8, the password when given), the list sorted
// (0x5d49d0) and its current node set to the second. Answers 7 without DirectPlay, 0x10 without a list, 1 when the
// enumeration failed, else 0.
int THISCALL jn_enum_sessions(void *net, void *list, const char *password) {
    void *dp = (void *)(intptr_t)*word(DPLAY);
    if (!dp) return 7;
    if (!list) return 0x10;
    int32_t desc[0x14];
    ((void *(*)(void *, int, size_t))game_at(FN_MEMSET))(desc, 0, sizeof desc);
    desc[0] = 0x50;
    const int32_t *guid = (const int32_t *)(intptr_t)*f32(net, 0x6e8);
    desc[6] = guid[0], desc[7] = guid[1], desc[8] = guid[2], desc[9] = guid[3];
    desc[0xd] = password && *password ? (int32_t)(intptr_t)password : 0;
    *word(SESSION_LIST) = (int32_t)(intptr_t)list;
    int r = ((int(STD *)(void *, void *, int, void *, void *, int))dp_vtable(dp)[13])(dp, desc, 0, game_at(SESSION_CALLBACK), NULL, 1);
    *word(SESSION_LIST) = 0;
    ((void(THISCALL *)(void *))game_at(FN_ADDR_SORT))(list);
    if (r) return 1;
    int32_t n = *f32(list, 0x10);
    if (n - 1 >= -1) {
        *f32(list, 0xc) = *f32(list, 8);
        if (1 <= n) {
            *f32(list, 0xc) = *f32((void *)(intptr_t)*f32(list, 0xc), 0x10);
            *f32(list, 0x14) = *f32(list, 0x10) - 1;
        }
    }
    return 0;
}

// ---- The send (0x62f8a0) ----
//
// A message to one player (`to`) or all (0): with DirectPlay and a size up to 0x6e4, after the keep-alive tick. A
// local message (flags under 0x10 with wait bit 4) to ourselves goes on the queue at 0x10c only; one to all goes there
// too and is sent only when there are other players. The packet (from mem_get) is a flags word, a sequence number
// (0x4, from 0xe4 when wait bit 1) and the data. Without wait bit 1, or with the object's flag 0x10000000, it is sent
// once (DirectPlay's guaranteed flag with wait bit 1). Otherwise it is sent with flags | 4 and waited for: each
// player it went to (bit 2 of the record's flags, or flag 0x10) has its waiting word (record 8) set, and the pump
// (0x632db0, when the wait answers 1) clears it on the player's answer; the round-trip estimate (record 0xc) is
// averaged in, and a player not answering within its interval (grown by half each time) is sent the packet again.
// After 20 seconds the player is asked about (NET_SENDTIMEDOUT: 0 tries again, 1 resets the object, 2 leaves the
// game); a failed DirectPlay send shows a message box. Answers the sequence number, or 0 when nothing was sent or the
// send failed.

enum { IMP_WAIT_MULTIPLE = 0x669184, IMP_RESET_EVENT = 0x669188, IMP_MESSAGE_BOX = 0x669318, FN_TICK_2_ADDR = 0x6320e0,
       FN_PUMP = 0x632db0, FN_RESET = 0x62e010, FN_QUEUE_PUT = 0x633ab0, STRBUF = 0x9b86a0 };

static int dp_send(void *dp, int from, int to, int flags, void *p, int size) {
    return ((int(STD *)(void *, int, int, int, void *, int))dp_vtable(dp)[26])(dp, from, to, flags, p, size);
}
static void message_box(uint32_t text, uint32_t caption) {
    ((int(STD *)(void *, const char *, const char *, unsigned))import(IMP_MESSAGE_BOX))(NULL, say_text(text), say_text(caption), 0);
}
// The wait for an answer: both events reset, then waited on up to `ms`; the pump runs when the second fires.
static void wait_answer(uint8_t *o, int32_t *handles, uint32_t ms) {
    ((int(STD *)(void *))import(IMP_RESET_EVENT))((void *)(intptr_t)*f32(o, 0xc));
    ((int(STD *)(void *))import(IMP_RESET_EVENT))((void *)(intptr_t)*f32(o, 8));
    if (((int(STD *)(int, void *, int, uint32_t))import(IMP_WAIT_MULTIPLE))(2, handles, 0, ms) == 1)
        ((int(THISCALL *)(void *))game_at(FN_PUMP))(o);
}
static void strbuf_cat(const char *s) { ((char *(*)(char *, const char *))game_at(FN_STRCAT))(game_at(STRBUF), s); }
static int ask_timed_out(uint32_t file, uint32_t label) {
    ((int (*)(int, const char *, int, int))game_at(FN_PARSE_SAYS))(0, game_at(STRBUF), -1, -1);
    return ((int (*)(const char *, const char *, int))game_at(FN_POPUP_2))(say_text(file), say_text(label), 0);
}
static void net_reset(uint8_t *o) { ((void(THISCALL *)(void *))game_at(FN_RESET))(o); }

int THISCALL jn_send(void *net, const void *data, int size, int to, int flags, int wait) {
    uint8_t *o = net;
    int32_t handles[2] = {*f32(o, 8), *f32(o, 0xc)};
    uint32_t sent_at[16], interval[16];
    int32_t waiting[16];
    if (!*word(DPLAY)) return 0;
    if (size < 0 || size > *f32(o, 0x6e4)) return 0;
    ((void(THISCALL *)(void *))game_at(FN_TICK_2_ADDR))(o);
    if (!(flags & 0xfff0) && (wait & 4)) {
        int32_t me = *f32(o, 0x760);
        if (to == me) {
            ((int(THISCALL *)(void *, const void *, int, int, int, int))game_at(FN_QUEUE_PUT))(o + 0x10c, data, size, me, 0, -1);
            return *f32(o, 0xe4);
        }
        if (!to) {
            ((int(THISCALL *)(void *, const void *, int, int, int, int))game_at(FN_QUEUE_PUT))(o + 0x10c, data, size, me, 0, -1);
            if (*f32(o, 0x6dc) < 2) return *f32(o, 0xe4);
        }
    }
    int bsize = size + 0xc;
    uint8_t *p = mem_get(bsize);
    if (!p) return 0;
    if (wait & 1) *f32(p, 4) = ++*f32(o, 0xe4);
    else *f32(p, 4) = 0;
    if (data) mem_copy(p + 8, data, size);
    if (!(wait & 1) || (*f32(o, 0xd8) & 0x10000000)) {
        *(uint16_t *)p = (uint16_t)flags;
        void *dp = (void *)(intptr_t)*word(DPLAY);
        if (!dp || dp_send(dp, *f32(o, 0x760), to, (wait & 1) != 0, p, bsize)) {
            mem_free(p);
            return 0;
        }
        mem_free(p);
        return *f32(o, 0xe4);
    }
    *(uint16_t *)p = (uint16_t)(flags | 4);
    if (to) {
        // To one player: the last record with its id that is to answer.
        uint32_t least = 0xffffffff;
        int found = 0, at = 0;
        for (int i = 0; i < 16; i++) {
            uint8_t *r = o + 0x154 + 0x58 * i;
            if (*f32(r, 0) == to && ((r[0x14] & 2) || (flags & 0x10))) {
                interval[i] = (uint32_t)*f32(r, 0xc);
                *f32(r, 8) = 1;
                found = 1, at = i;
                if ((uint32_t)*f32(r, 0xc) < least) least = (uint32_t)*f32(r, 0xc);
            } else *f32(r, 8) = 0;
        }
        if (!found) goto done;
        uint8_t *r = o + 0x154 + 0x58 * at;
        sent_at[at] = time_now();
        if (dp_send((void *)(intptr_t)*word(DPLAY), *f32(o, 0x760), to, 0, p, bsize)) goto failed_1;
        for (;;) {
            uint32_t start = time_now();
            while (time_now() - start < 20000) {
                wait_answer(o, handles, least);
                if (!*f32(r, 8) || !*f32(r, 0)) {
                    uint32_t t = time_now();
                    *f32(r, 0xc) = (int32_t)((t + ((uint32_t)*f32(r, 0xc) - sent_at[at]) + 0x14) >> 1);
                    goto done;
                }
                uint32_t iv = interval[at];
                if (time_now() - sent_at[at] > iv) {
                    interval[at] = iv * 3 >> 1;
                    if (!*word(DPLAY)) goto dropped;
                    sent_at[at] = time_now();
                    if (dp_send((void *)(intptr_t)*word(DPLAY), *f32(o, 0x760), *f32(r, 0), 0, p, bsize)) {
                        message_box(0x697738, 0x697718);
                        goto dropped;
                    }
                }
            }
            *(char *)game_at(STRBUF) = 0;
            strbuf_cat(name_of(o, *f32(o, 0x154 + 0x58 * at)));
            strbuf_cat(say_text(0x697750));
            int answer = ask_timed_out(0x697768, 0x697754);
            if (answer == 0) {
                sent_at[at] = time_now();
                if (dp_send((void *)(intptr_t)*word(DPLAY), *f32(o, 0x760), to, 0, p, bsize)) goto failed_1;
                continue;
            }
            if (answer == 1) net_reset(o);
            else if (answer == 2) *word(LEAVE_WORD) = 1;
            goto dropped;
        }
    failed_1:
        message_box(0x697700, 0x6976e0);
        goto dropped;
    }
    // To all: every other player that is to answer.
    uint32_t least = 0xffffffff;
    int any = 0;
    for (int i = 0; i < 16; i++) {
        uint8_t *r = o + 0x154 + 0x58 * i;
        if (*f32(r, 0) && *f32(r, 0) != *f32(o, 0x760) && ((r[0x14] & 2) || (flags & 0x10))) {
            *f32(r, 8) = 1;
            waiting[i] = 1;
            interval[i] = (uint32_t)*f32(r, 0xc);
            any = 1;
            if ((uint32_t)*f32(r, 0xc) < least) least = (uint32_t)*f32(r, 0xc);
        } else *f32(r, 8) = 0, waiting[i] = 0;
    }
    if (!any) goto done;
    if (!*word(DPLAY)) goto dropped;
    for (;;) {
        uint32_t t0 = time_now();
        for (int i = 0; i < 16; i++) sent_at[i] = t0;
        if (dp_send((void *)(intptr_t)*word(DPLAY), *f32(o, 0x760), 0, 0, p, bsize)) {
            message_box(0x697790, 0x697770);
            goto dropped;
        }
        uint32_t start = time_now();
        while (time_now() - start < 20000) {
            wait_answer(o, handles, least);
            uint32_t now = time_now();
            int pending = 0;
            for (int i = 0; i < 16; i++) {
                uint8_t *r = o + 0x154 + 0x58 * i;
                if (!waiting[i]) continue;
                if (!*f32(r, 0)) {
                    waiting[i] = 0;
                    continue;
                }
                if (!*f32(r, 8)) {
                    uint32_t t = time_now();
                    waiting[i] = 0;
                    *f32(r, 0xc) = (int32_t)((t + ((uint32_t)*f32(r, 0xc) - sent_at[i]) + 0x14) >> 1);
                    continue;
                }
                if (now - sent_at[i] > interval[i]) {
                    interval[i] = interval[i] * 3 >> 1;
                    if (!*word(DPLAY)) goto dropped;
                    sent_at[i] = time_now();
                    if (dp_send((void *)(intptr_t)*word(DPLAY), *f32(o, 0x760), *f32(r, 0), 0, p, bsize)) {
                        message_box(0x6977c8, 0x6977a8);
                        goto dropped;
                    }
                }
                pending = 1;
            }
            if (!pending) goto done;
        }
        // Timed out: the players still waited for, named.
        *(char *)game_at(STRBUF) = 0;
        int first = 1;
        for (int i = 0; i < 16; i++) {
            uint8_t *r = o + 0x154 + 0x58 * i;
            if (!*f32(r, 8)) continue;
            strbuf_cat(name_of(o, *f32(r, 0)));
            if (!first) {
                strbuf_cat(say_text(0x682e90));
                strbuf_cat(say_text(0x682820));
            }
            first = 0;
        }
        strbuf_cat(say_text(0x6977e0));
        int answer = ask_timed_out(0x6977f8, 0x6977e4);
        if (answer == 0) {
            if (!*word(DPLAY)) goto dropped;
            continue;
        }
        if (answer == 1) net_reset(o);
        else if (answer == 2) *word(LEAVE_WORD) = 1;
        message_box(0x697820, 0x697800);
        goto dropped;
    }
dropped:
    mem_free(p);
    return 0;
done:
    mem_free(p);
    return *f32(o, 0xe4);
}

// ---- The group sends (0x62f390 with a flags word, 0x62eea0 without) ----
//
// The send's shape over a DirectPlay group: the local paths, the packet and the single send are the send's (the
// single send's flags word is `flags`, or 1 for 0x62eea0; a waited packet's is flags | 4, or 4). A waited packet goes
// to the group's members: the waiting words are cleared, *0x9be4bc set to the records, and EnumGroupPlayers (slot 10)
// with the mark callback 0x62ee20 marks the members that are to answer. Only the first marked record is then entered
// in the frame's waiting and interval arrays (a quirk of the original, whose loop stops at the first): the other
// fifteen entries keep whatever the stack held under the call, and the answer loop reads them all. A stale waiting
// entry for a record that is not marked rewrites its round trip on the first pass; one for a marked record waits on
// a stale interval. The entries (jn_send_group, jn_send_group4 below) are assembly that hands the C body the 0x80
// bytes under the entry stack pointer, where the original's arrays lie (waiting at -0x80, interval at -0x40). The
// packet goes to the group, the wait and resends follow the send's to-all path (a failed first send shows no message
// box), and after 20 seconds the players still waited for are asked about (0 sends to the group again, 1 resets the
// object, 2 leaves the game; none of them shows a message box).
struct group_texts {
    uint32_t fail_text, fail_caption, tail, ask_file, ask_label;
};
static const struct group_texts group_texts_flags = {0x6976a8, 0x697688, 0x6976c0, 0x6976d8, 0x6976c4};
static const struct group_texts group_texts_plain = {0x697650, 0x697630, 0x697668, 0x697680, 0x69766c};
enum { FN_MARK = 0x62ee20 };

static void *dplay(void) { return (void *)(intptr_t)*word(DPLAY); }
static void queue_put_call(uint8_t *o, const void *data, int size, int b) {
    ((int(THISCALL *)(void *, const void *, int, int, int, int))game_at(FN_QUEUE_PUT))(o + 0x10c, data, size, b, 0, -1);
}
// The timed-out players' names, each after the first preceded by the two separators, then the tail.
static void name_waiting(uint8_t *o, uint32_t tail) {
    *(char *)game_at(STRBUF) = 0;
    int first = 1;
    for (int i = 0; i < 16; i++) {
        uint8_t *r = o + 0x154 + 0x58 * i;
        if (!*f32(r, 8)) continue;
        strbuf_cat(name_of(o, *f32(r, 0)));
        if (!first) {
            strbuf_cat(say_text(0x682e90));
            strbuf_cat(say_text(0x682820));
        }
        first = 0;
    }
    strbuf_cat(say_text(tail));
}

static int send_group(uint8_t *o, const void *data, int size, int group, int gate, int once_flag, int wait_flag, int wait,
                      const uint32_t *stale, const struct group_texts *t) {
    int32_t handles[2] = {*f32(o, 8), *f32(o, 0xc)};
    uint32_t sent_at[16], interval[16];
    int32_t waiting[16];
    for (int i = 0; i < 16; i++) waiting[i] = (int32_t)stale[i], interval[i] = stale[16 + i];
    if (!dplay()) return 0;
    if (size < 0 || size > *f32(o, 0x6e4)) return 0;
    ((void(THISCALL *)(void *))game_at(FN_TICK_2_ADDR))(o);
    if (gate && ((o[0xd8] & 1) || (wait & 4))) {
        int32_t me = *f32(o, 0x760);
        if (group == me) {
            queue_put_call(o, data, size, me);
            return *f32(o, 0xe4);
        }
        if (!group) {
            queue_put_call(o, data, size, me);
            if (*f32(o, 0x6dc) < 2) return *f32(o, 0xe4);
        }
    }
    int bsize = size + 0xc;
    uint8_t *p = mem_get(bsize);
    if (!p) return 0;
    if (wait & 1) *f32(p, 4) = ++*f32(o, 0xe4);
    else *f32(p, 4) = 0;
    if (data) mem_copy(p + 8, data, size);
    if (!(wait & 1) || (*f32(o, 0xd8) & 0x10000000)) {
        *(uint16_t *)p = (uint16_t)once_flag;
        void *dp = dplay();
        if (!dp || dp_send(dp, *f32(o, 0x760), group, (wait & 1) != 0, p, bsize)) goto dropped;
        goto done;
    }
    *(uint16_t *)p = (uint16_t)wait_flag;
    for (int i = 0; i < 16; i++) *f32(o, 0x15c + 0x58 * i) = 0;
    *word(PLAYER_RECORDS) = (int32_t)(intptr_t)(o + 0x154);
    void *dp = dplay();
    if (!dp) goto dropped;
    ((int(STD *)(void *, int, void *, void *, void *, int))dp_vtable(dp)[10])(dp, group, NULL, game_at(FN_MARK), NULL, 0);
    uint32_t least = 0xffffffff;
    int first = 0;
    while (first < 16 && !*f32(o, 0x15c + 0x58 * first)) first++;
    if (first == 16) goto done;
    waiting[first] = 1;
    interval[first] = (uint32_t)*f32(o, 0x160 + 0x58 * first);
    if (interval[first] < 0xffffffff) least = interval[first];
    if (!dplay()) goto dropped;
    for (;;) {
        uint32_t t0 = time_now();
        for (int i = 0; i < 16; i++) sent_at[i] = t0;
        if (dp_send(dplay(), *f32(o, 0x760), group, 0, p, bsize)) goto dropped;
        uint32_t start = time_now();
        while (time_now() - start < 20000) {
            wait_answer(o, handles, least);
            uint32_t now = time_now();
            int pending = 0;
            for (int i = 0; i < 16; i++) {
                uint8_t *r = o + 0x154 + 0x58 * i;
                if (!waiting[i]) continue;
                if (!*f32(r, 0)) {
                    waiting[i] = 0;
                    continue;
                }
                if (!*f32(r, 8)) {
                    uint32_t tm = time_now();
                    waiting[i] = 0;
                    *f32(r, 0xc) = (int32_t)((tm + ((uint32_t)*f32(r, 0xc) - sent_at[i]) + 0x14) >> 1);
                    continue;
                }
                if (now - sent_at[i] > interval[i]) {
                    interval[i] = interval[i] * 3 >> 1;
                    if (!dplay()) goto dropped;
                    sent_at[i] = time_now();
                    if (dp_send(dplay(), *f32(o, 0x760), *f32(r, 0), 0, p, bsize)) {
                        message_box(t->fail_text, t->fail_caption);
                        goto dropped;
                    }
                }
                pending = 1;
            }
            if (!pending) goto done;
        }
        name_waiting(o, t->tail);
        int answer = ask_timed_out(t->ask_file, t->ask_label);
        if (answer == 0) {
            if (!dplay()) goto dropped;
            continue;
        }
        if (answer == 1) net_reset(o);
        else if (answer == 2) *word(LEAVE_WORD) = 1;
        goto dropped;
    }
dropped:
    mem_free(p);
    return 0;
done:
    mem_free(p);
    return *f32(o, 0xe4);
}

// The C bodies, called by the assembly entries with the stale words last.
int jn_send_group_body(void *net, const void *data, int size, int group, int flags, int wait, const uint32_t *stale);
int jn_send_group_body(void *net, const void *data, int size, int group, int flags, int wait, const uint32_t *stale) {
    return send_group(net, data, size, group, !(flags & 0xfff0), flags, flags | 4, wait, stale, &group_texts_flags);
}
int jn_send_group4_body(void *net, const void *data, int size, int group, int wait, const uint32_t *stale);
int jn_send_group4_body(void *net, const void *data, int size, int group, int wait, const uint32_t *stale) {
    return send_group(net, data, size, group, 1, 1, 4, wait, stale, &group_texts_plain);
}
// The entries: 0x80 bytes reserved at once, so the words under the entry stack pointer stay as the caller left them,
// the arguments pushed again (each `pushl 0x98(%esp)` takes the next one down), the body called, `ret` popping the
// original's argument bytes.
__asm__(".text\n"
        ".globl jn_send_group\n"
        "jn_send_group:\n"
        "    subl $0x80, %esp\n"
        "    movl %esp, %eax\n"
        "    pushl %eax\n"
        "    pushl 0x98(%esp)\n"
        "    pushl 0x98(%esp)\n"
        "    pushl 0x98(%esp)\n"
        "    pushl 0x98(%esp)\n"
        "    pushl 0x98(%esp)\n"
        "    pushl %ecx\n"
        "    call jn_send_group_body\n"
        "    addl $0x9c, %esp\n"
        "    ret $0x14\n"
        ".globl jn_send_group4\n"
        "jn_send_group4:\n"
        "    subl $0x80, %esp\n"
        "    movl %esp, %eax\n"
        "    pushl %eax\n"
        "    pushl 0x94(%esp)\n"
        "    pushl 0x94(%esp)\n"
        "    pushl 0x94(%esp)\n"
        "    pushl 0x94(%esp)\n"
        "    pushl %ecx\n"
        "    call jn_send_group4_body\n"
        "    addl $0x98, %esp\n"
        "    ret $0x10\n");

// ---- The raw send (0x630080) ----
//
// The send for packets the caller has built: data must be given and the size above 0 (else a message box, and
// without DirectPlay too, which is why every call outside a network game shows one: netsetup's scene replaces it).
// The local paths are the send's without the flags test (the object's flag 1 or wait bit 4); the single send's flags
// word is 1, a waited packet's 4. To one player: the last record with that id and the answer bit (no flag 0x10
// override), waited for alone, its interval grown by half on each resend, the round trip averaged in on its answer;
// the wait's bound is the record's round trip, read again after each timed-out question. To all: as the send. A
// failed DirectPlay send shows a message box on every path, and the timed-out question's answers show none.
int THISCALL jn_send_raw(void *net, const void *data, int size, int to, int wait) {
    uint8_t *o = net;
    int32_t handles[2] = {*f32(o, 8), *f32(o, 0xc)};
    uint32_t sent_at[16], interval[16];
    int32_t waiting[16];
    if (!data || !dplay()) {
        message_box(0x697854, 0x697848);
        return 0;
    }
    if (size <= 0 || size > *f32(o, 0x6e4)) {
        message_box(0x697878, 0x69786c);
        return 0;
    }
    ((void(THISCALL *)(void *))game_at(FN_TICK_2_ADDR))(o);
    if ((o[0xd8] & 1) || (wait & 4)) {
        int32_t me = *f32(o, 0x760);
        if (to == me) {
            queue_put_call(o, data, size, me);
            return *f32(o, 0xe4);
        }
        if (!to) {
            queue_put_call(o, data, size, me);
            if (*f32(o, 0x6dc) < 2) return *f32(o, 0xe4);
        }
    }
    int bsize = size + 0xc;
    uint8_t *p = mem_get(bsize);
    if (!p) return 0;
    if (wait & 1) *f32(p, 4) = ++*f32(o, 0xe4);
    else *f32(p, 4) = 0;
    mem_copy(p + 8, data, size);
    if (!(wait & 1) || (*f32(o, 0xd8) & 0x10000000)) {
        *(uint16_t *)p = 1;
        void *dp = dplay();
        if (!dp) goto dropped;
        if (dp_send(dp, *f32(o, 0x760), to, (wait & 1) != 0, p, bsize)) {
            message_box(0x6978b4, 0x697894);
            goto dropped;
        }
        goto done;
    }
    *(uint16_t *)p = 4;
    if (to) {
        int found = 0, at = 0;
        for (int i = 0; i < 16; i++) {
            uint8_t *r = o + 0x154 + 0x58 * i;
            if (*f32(r, 0) == to && (r[0x14] & 2)) {
                interval[i] = (uint32_t)*f32(r, 0xc);
                at = i;
                *f32(r, 8) = 1;
                found = 1;
            } else *f32(r, 8) = 0;
        }
        if (!found) goto done;
        uint8_t *r = o + 0x154 + 0x58 * at;
        sent_at[at] = time_now();
        if (dp_send(dplay(), *f32(o, 0x760), to, 0, p, bsize)) goto failed_one;
        for (;;) {
            uint32_t least = (uint32_t)*f32(r, 0xc);
            uint32_t start = time_now();
            while (time_now() - start < 20000) {
                wait_answer(o, handles, least);
                if (!*f32(r, 8) || !*f32(r, 0)) {
                    uint32_t tm = time_now();
                    *f32(r, 0xc) = (int32_t)((tm + ((uint32_t)*f32(r, 0xc) - sent_at[at]) + 0x14) >> 1);
                    goto done;
                }
                uint32_t iv = interval[at];
                if (time_now() - sent_at[at] > iv) {
                    interval[at] = iv * 3 >> 1;
                    if (!dplay()) goto dropped;
                    sent_at[at] = time_now();
                    if (dp_send(dplay(), *f32(o, 0x760), *f32(r, 0), 0, p, bsize)) {
                        message_box(0x697924, 0x697904);
                        goto dropped;
                    }
                }
            }
            *(char *)game_at(STRBUF) = 0;
            strbuf_cat(name_of(o, *f32(r, 0)));
            strbuf_cat(say_text(0x69793c));
            int answer = ask_timed_out(0x697954, 0x697940);
            if (answer == 0) {
                sent_at[at] = time_now();
                if (dp_send(dplay(), *f32(o, 0x760), to, 0, p, bsize)) goto failed_one;
                continue;
            }
            if (answer == 1) net_reset(o);
            else if (answer == 2) *word(LEAVE_WORD) = 1;
            goto dropped;
        }
    failed_one:
        message_box(0x6978ec, 0x6978cc);
        goto dropped;
    }
    uint32_t least = 0xffffffff;
    int any = 0;
    for (int i = 0; i < 16; i++) {
        uint8_t *r = o + 0x154 + 0x58 * i;
        if (*f32(r, 0) && *f32(r, 0) != *f32(o, 0x760) && (r[0x14] & 2)) {
            *f32(r, 8) = 1;
            waiting[i] = 1;
            interval[i] = (uint32_t)*f32(r, 0xc);
            any = 1;
            if ((uint32_t)*f32(r, 0xc) < least) least = (uint32_t)*f32(r, 0xc);
        } else *f32(r, 8) = 0, waiting[i] = 0;
    }
    if (!any) goto done;
    if (!dplay()) goto dropped;
    for (;;) {
        uint32_t t0 = time_now();
        for (int i = 0; i < 16; i++) sent_at[i] = t0;
        if (dp_send(dplay(), *f32(o, 0x760), 0, 0, p, bsize)) {
            message_box(0x69797c, 0x69795c);
            goto dropped;
        }
        uint32_t start = time_now();
        while (time_now() - start < 20000) {
            wait_answer(o, handles, least);
            uint32_t now = time_now();
            int pending = 0;
            for (int i = 0; i < 16; i++) {
                uint8_t *r = o + 0x154 + 0x58 * i;
                if (!waiting[i]) continue;
                if (!*f32(r, 0)) {
                    waiting[i] = 0;
                    continue;
                }
                if (!*f32(r, 8)) {
                    uint32_t tm = time_now();
                    waiting[i] = 0;
                    *f32(r, 0xc) = (int32_t)((tm + ((uint32_t)*f32(r, 0xc) - sent_at[i]) + 0x14) >> 1);
                    continue;
                }
                if (now - sent_at[i] > interval[i]) {
                    interval[i] = interval[i] * 3 >> 1;
                    if (!dplay()) goto dropped;
                    sent_at[i] = time_now();
                    if (dp_send(dplay(), *f32(o, 0x760), *f32(r, 0), 0, p, bsize)) {
                        message_box(0x6979b4, 0x697994);
                        goto dropped;
                    }
                }
                pending = 1;
            }
            if (!pending) goto done;
        }
        name_waiting(o, 0x6979cc);
        int answer = ask_timed_out(0x6979e4, 0x6979d0);
        if (answer == 0) {
            if (!dplay()) goto dropped;
            continue;
        }
        if (answer == 1) net_reset(o);
        else if (answer == 2) *word(LEAVE_WORD) = 1;
        goto dropped;
    }
dropped:
    mem_free(p);
    return 0;
done:
    mem_free(p);
    return *f32(o, 0xe4);
}

// ---- DirectPlay's error codes (0x631ba0) ----
//
// The message text of a DPERR (or COM) code goes to say slot 0 (unknown codes leave it as it is), then the NETERROR
// popup (0x627260, flags 0x10040); an answer of -1 answers 0, any other runs 0x628f30 (the CD-ROM search for the
// DirectX set-up) and answers what it does. The code→text pairs are the original's switch.
static const struct {
    int32_t hr;
    uint32_t text;
} dp_error_texts[] = {
    {(int32_t)0x80004001, 0x697d34}, {(int32_t)0x80004002, 0x697d68}, {(int32_t)0x80004005, 0x697c18},
    {(int32_t)0x8007000e, 0x697c9c}, {(int32_t)0x80070057, 0x697c50}, {(int32_t)0x88770005, 0x697b34},
    {(int32_t)0x8877000a, 0x697b50}, {(int32_t)0x88770014, 0x697b64}, {(int32_t)0x8877001e, 0x697b78},
    {(int32_t)0x88770028, 0x697b90}, {(int32_t)0x88770032, 0x697ba4}, {(int32_t)0x8877003c, 0x697bbc},
    {(int32_t)0x88770046, 0x697bd4}, {(int32_t)0x88770050, 0x697bec}, {(int32_t)0x8877005a, 0x697c08},
    {(int32_t)0x88770078, 0x697c28}, {(int32_t)0x88770082, 0x697c3c}, {(int32_t)0x88770096, 0x697c64},
    {(int32_t)0x887700a0, 0x697c78}, {(int32_t)0x887700aa, 0x697c88}, {(int32_t)0x887700be, 0x697cac},
    {(int32_t)0x887700c8, 0x697cc0}, {(int32_t)0x887700d2, 0x697cd8}, {(int32_t)0x887700dc, 0x697ce8},
    {(int32_t)0x887700e6, 0x697cfc}, {(int32_t)0x887700f0, 0x697d10}, {(int32_t)0x887700fa, 0x697d20},
    {(int32_t)0x8877010e, 0x697d48}, {(int32_t)0x88770118, 0x697d54}, {(int32_t)0x88770122, 0x697d7c},
    {(int32_t)0x8877012c, 0x697d98}, {(int32_t)0x88770136, 0x697dac}, {(int32_t)0x887703e8, 0x697dc0},
    {(int32_t)0x887703f2, 0x697dd8}, {(int32_t)0x887703fc, 0x697df0}, {(int32_t)0x88770406, 0x697e04},
    {(int32_t)0x88770410, 0x697e1c}, {(int32_t)0x8877041a, 0x697e34}, {(int32_t)0x8877042e, 0x697e50},
};
enum { FN_POPUP_7 = 0x627260, FN_DX_SETUP = 0x628f30 };
uint32_t jn_dp_error_text(int32_t hr) {
    for (size_t k = 0; k < sizeof dp_error_texts / sizeof dp_error_texts[0]; k++)
        if (dp_error_texts[k].hr == hr) return dp_error_texts[k].text;
    return 0;
}
int THISCALL jn_dp_error(void *net, int32_t hr) {
    (void)net;
    uint32_t text = jn_dp_error_text(hr);
    if (text) says(0, say_text(text));
    int r = ((int (*)(const char *, const char *, int, int))game_at(FN_POPUP_7))(say_text(0x697e70), say_text(0x697e64),
                                                                                  0x10040, 0);
    if (r == -1) return 0;
    return ((int (*)(void))game_at(FN_DX_SETUP))();
}

// ---- The receive side: the poll and its siblings (0x630980..0x630b80), over the queue at 0x10c ----
//
// A message is copied to the buffer at 0x9bc4bc, which the poll answers (0 when there was none, without DirectPlay,
// or without the first argument). 0x630a00 (the poll, the only one with callers) takes the first message, its sender
// to *from and its size to *size; 0x630980 peeks at it; 0x6309c0 peeks and 0x630a40 takes the first from a given
// sender; 0x630a80 and 0x630b00 take the first (from anyone, from the sender) as soon as there is one, within the
// object's time-out 0x6fc; 0x630b80 hands DirectPlay's own receive (slot 25: all messages to us, or those from a
// player, into the buffer) every message there is until it fails. None but the poll is called.
enum { RECV_BUF = 0x9bc4bc, FN_QUEUE_TAKE = 0x633f70, FN_QUEUE_TAKE_B = 0x633d90, FN_QUEUE_PEEK = 0x634200,
       FN_QUEUE_PEEK_B = 0x6340c0 };
typedef int(THISCALL *queue_get_fn)(void *q, void *dst, int32_t b, int32_t *a_out, int32_t *size_out);
static void *queue_get(uint8_t *o, uint32_t fn, int32_t b, int32_t *size) {
    int c = ((queue_get_fn)game_at(fn))(o + 0x10c, game_at(RECV_BUF), b, NULL, size);
    return c ? game_at(RECV_BUF) : NULL;
}
// 0x630a00
void *THISCALL jn_poll(void *net, int32_t *from, int32_t *size) {
    if (!dplay() || !from) return NULL;
    return queue_get(net, FN_QUEUE_TAKE, (int32_t)(intptr_t)from, size);
}
// 0x630980 (no caller)
void *THISCALL jn_poll_peek(void *net, int32_t *from, int32_t *size) {
    if (!dplay() || !from) return NULL;
    return queue_get(net, FN_QUEUE_PEEK, (int32_t)(intptr_t)from, size);
}
// 0x6309c0 (no caller)
void *THISCALL jn_poll_peek_from(void *net, int from, int32_t *size) {
    if (!dplay() || !from) return NULL;
    return queue_get(net, FN_QUEUE_PEEK_B, from, size);
}
// 0x630a40 (no caller)
void *THISCALL jn_poll_from(void *net, int from, int32_t *size) {
    if (!dplay() || !from) return NULL;
    return queue_get(net, FN_QUEUE_TAKE_B, from, size);
}
static void *poll_wait(uint8_t *o, uint32_t fn, int32_t b, int32_t *size) {
    if (!dplay() || !b) return NULL;
    uint32_t start = time_now();
    while (time_now() - start < (uint32_t)*f32(o, 0x6fc)) {
        void *m = queue_get(o, fn, b, size);
        if (m) return m;
    }
    return NULL;
}
// 0x630a80 (no caller)
void *THISCALL jn_poll_wait(void *net, int32_t *from, int32_t *size) {
    return poll_wait(net, FN_QUEUE_TAKE, (int32_t)(intptr_t)from, size);
}
// 0x630b00 (no caller)
void *THISCALL jn_poll_wait_from(void *net, int from, int32_t *size) { return poll_wait(net, FN_QUEUE_TAKE_B, from, size); }
// 0x630b80 (no caller): each pass from `from` (or anyone) to our id, at most 0x6e4 bytes.
void THISCALL jn_drain(void *net, int from) {
    uint8_t *o = net;
    void *dp = dplay();
    if (!dp) return;
    for (;;) {
        int32_t to = *f32(o, 0x760), size = *f32(o, 0x6e4), sender = from;
        if (((int(STD *)(void *, int32_t *, int32_t *, int, void *, int32_t *))dp_vtable(dp)[25])(
                dp, &sender, &to, from ? 6 : 3, game_at(RECV_BUF), &size))
            return;
        dp = dplay();
    }
}

// 0x632fa0 (no caller): whether a packet from `player` with sequence `seq` was seen: 1 when the record's last number
// (word 4) is not below it, else the number kept and 0; 0 for an unknown player. (The message box for an object at
// -0x154 is the original's, unreachable.)
int THISCALL jn_seen(void *net, int player, uint32_t seq) {
    uint8_t *r = (uint8_t *)net + 0x154;
    if (!(uintptr_t)r) {
        message_box(0x697f10, 0x697efc);
        return 1;
    }
    int i = 0;
    while (i < 16 && *f32(r + 0x58 * i, 0) != player) i++;
    if (i == 16) return 0;
    uint32_t *last = (uint32_t *)(r + 0x58 * i + 4);
    if (*last >= seq) return 1;
    *last = seq;
    return 0;
}

// ---- The enumeration callbacks ----

// 0x630bf0: a service provider (GUID, name, ...) other than the GUID at 0x697558 is added to the list in 0x9be5f0
// (words 0x1c and 0x20 set, then its add 0x401760). Answers 1 (go on).
int STD jn_service_found(const void *guid, const char *name, int a, int b, int c) {
    (void)a, (void)b, (void)c;
    if (((int (*)(const void *, const void *, size_t))game_at(0x645c70))(guid, game_at(0x697558), 0x10)) {
        uint8_t *list = (uint8_t *)(intptr_t)*word(ENUM_CONTEXT);
        *f32(list, 0x1c) = (int32_t)(intptr_t)name;
        *f32(list, 0x20) = (int32_t)(intptr_t)guid;
        ((int(THISCALL *)(void *, int))game_at(0x401760))(list, 0);
    }
    return 1;
}
// 0x630c30: a session found (its description; NULL on a time-out answers 0): the list in 0x9be4e8 gets the name
// (0x30), the instance GUID's address (desc + 8), the flags (4) and the words 0x28, 0x2c and 0x34, then its add
// 0x401d80. Answers 1.
int STD jn_session_found(const int32_t *desc, void *timeout, int flags, void *ctx) {
    (void)timeout, (void)flags, (void)ctx;
    if (!desc) return 0;
    uint8_t *list = (uint8_t *)(intptr_t)*word(SESSION_LIST);
    *f32(list, 0x1c) = desc[0xc];
    *f32(list, 0x20) = (int32_t)(intptr_t)(desc + 2);
    *f32(list, 0x24) = desc[1];
    *f32(list, 0x28) = desc[0xa];
    *f32(list, 0x2c) = desc[0xb];
    *f32(list, 0x30) = desc[0xd];
    ((int(THISCALL *)(void *, int))game_at(0x401d80))(list, 0);
    return 1;
}
// 0x630c80 (no caller): a player enumerated into the record at the counter 0x9bc4b8: the id, the flags byte from
// the player's DirectPlay data (GetPlayerData, slot 20, one byte read into the id's own argument slot, so the id's low
// byte when it writes nothing), bit 2 added when the NetDaemon (0x9be608) has flag 2, the name (the name block's
// word 0xc); a data byte with bit 1 makes the player the NetDaemon's host. The counter goes up; answers 1.
int STD jn_player_found(int id, int type, const int32_t *name, int flags, void *ctx) {
    (void)type, (void)flags, (void)ctx;
    uint8_t *records = (uint8_t *)(intptr_t)*word(PLAYER_RECORDS);
    int32_t k = *word(0x9bc4b8);
    *f32(records + 0x58 * k, 0) = id;
    int32_t data = id, size = 1;
    void *dp = dplay();
    ((int(STD *)(void *, int, void *, int32_t *, int))dp_vtable(dp)[20])(dp, id, &data, &size, 0);
    uint8_t *r = records + 0x58 * *word(0x9bc4b8);
    r[0x14] = (uint8_t)data;
    uint8_t *daemon = (uint8_t *)(intptr_t)*word(0x9be608);
    if (daemon && (daemon[0xd8] & 2)) r[0x14] |= 2;
    r[0x15] = 0;
    ((char *(*)(char *, const char *))game_at(FN_STRCAT))((char *)r + 0x15, (const char *)(intptr_t)name[3]);
    if ((data & 1) && *word(0x9be608)) *f32((void *)(intptr_t)*word(0x9be608), 0x764) = id;
    (*word(0x9bc4b8))++;
    return 1;
}


// 0x62e2a0: a service provider opened (its block's GUID at 8, kept at 0x6ec): the one at 0x697558 runs mplaynow.exe
// (WinExec; 0x16 when it started, else 1); any other is created (DirectPlayCreate), asked for the IDirectPlay3
// interface into 0x9be600 (also kept at the object's word 0x1c) and released, then the caps read into 0x9be4c0 (size
// 0x28, flag 1): their latency (or 100 when none) becomes every record's round trip and the word 0x6d4, and the flag
// 0x10000000 is cleared. A failed create or interface shows the error text (0x631ba0) and answers 1, as does a failed
// caps read; 0x10 without a block, else 0.
enum { IMP_WIN_EXEC = 0x669180, IMP_DP_CREATE = 0x66902c, DP_CAPS = 0x9be4c0, FN_DP_ERROR = 0x631ba0 };
int THISCALL jn_service_open(void *net, const uint8_t *service) {
    uint8_t *o = net;
    if (!service) return 0x10;
    const uint8_t *guid = service + 8;
    for (int k = 0; k < 4; k++) *f32(o, 0x6ec + 4 * k) = *(const int32_t *)(guid + 4 * k);
    if (!((int (*)(const void *, const void *, size_t))game_at(0x645c70))(guid, game_at(0x697558), 0x10)) {
        uint32_t r = ((uint32_t(STD *)(const char *, int))import(IMP_WIN_EXEC))(say_text(0x697578), 5);
        return r < 0x15 ? 1 : 0x16;
    }
    void *dp1;
    int hr = ((int(STD *)(const void *, void **, void *))import(IMP_DP_CREATE))(guid, &dp1, NULL);
    if (hr) {
        ((int(THISCALL *)(void *, int))game_at(FN_DP_ERROR))(o, hr);
        return 1;
    }
    hr = ((int(STD *)(void *, const void *, void *))dp_vtable(dp1)[0])(dp1, game_at(0x6717c0), game_at(DPLAY));
    *f32(o, 0x1c) = *word(DPLAY);
    ((int(STD *)(void *))dp_vtable(dp1)[2])(dp1);
    if (hr) {
        ((int(THISCALL *)(void *, int))game_at(FN_DP_ERROR))(o, hr);
        return 1;
    }
    ((void *(*)(void *, int, size_t))game_at(FN_MEMSET))(game_at(DP_CAPS), 0, 0x28);
    *word(DP_CAPS) = 0x28;
    void *dp = dplay();
    if (((int(STD *)(void *, void *, int))dp_vtable(dp)[14])(dp, game_at(DP_CAPS), 1)) return 1;
    *f32(o, 0xd8) &= ~0x10000000;
    int32_t latency = *word(DP_CAPS + 0x18) ? *word(DP_CAPS + 0x18) : 100;
    for (int i = 0; i < 16; i++) *f32(o, 0x160 + 0x58 * i) = latency;
    *f32(o, 0x6d4) = latency;
    return 0;
}

// 0x62d570: the library's version check at start (WinMain): a version string other than the library's (0x697478,
// compared by the C library's strcmp 0x645660) shows a message box and answers 1, else 0.
int jn_version_check(const char *version) {
    if (((int (*)(const char *, const char *))game_at(0x645660))(version, game_at(0x697478))) {
        message_box(0x6974b0, 0x697480);
        return 1;
    }
    return 0;
}

// ---- The session: join, create, and the network thread ----

enum { FN_FONT_CTOR = 0x618ea0, FN_FONT_DTOR = 0x618ee0, FN_FONT_INIT = 0x618f40, FN_PARSE_NUM = 0x625e30,
       FN_STRLEN = 0x6453e0, FN_MEMCMP = 0x645c70, FN_BEGIN_THREAD = 0x646f5d, FN_END_THREAD = 0x647067,
       FN_DO_TASK = 0x5fc7f0, FN_SOUND_VERSION = 0x4c5fe0, FN_PLAYER_ADD = 0x632cc0, IMP_SET_EVENT = 0x669178,
       IMP_POST_THREAD_MESSAGE = 0x6692f8, NET_THREAD = 0x632740 };
static int dp_call(void *dp, int slot) { return ((int(STD *)(void *))dp_vtable(dp)[slot])(dp); }
static int dp_desc(void *dp, void *desc, int32_t *size) {
    return ((int(STD *)(void *, void *, int32_t *))dp_vtable(dp)[22])(dp, desc, size);
}
static int dp_caps(void *dp) {
    ((void *(*)(void *, int, size_t))game_at(FN_MEMSET))(game_at(DP_CAPS), 0, 0x28);
    *word(DP_CAPS) = 0x28;
    return ((int(STD *)(void *, void *, int))dp_vtable(dp)[14])(dp, game_at(DP_CAPS), 1);
}
static int text_len(const char *s) { return ((int (*)(const char *))game_at(FN_STRLEN))(s); }
// A copy of a text in a block of mem_get (the result not checked, as the original doesn't).
static char *text_copy(const char *s) {
    char *p = mem_get(text_len(s) + 1);
    *p = 0;
    ((char *(*)(char *, const char *))game_at(FN_STRCAT))(p, s);
    return p;
}
static void font_call(uint32_t fn, void *font) { ((void(THISCALL *)(void *))game_at(fn))(font); }
static void parse_num(int slot, int value) { ((void (*)(int, int))game_at(FN_PARSE_NUM))(slot, value); }

// 0x62e540: joins the session `session` (a session record as the enumeration keeps it, the session's instance GUID
// at 0xc) as the player `name`, with `password`; with no session, the one already open is joined. Two Fonts live on
// the frame for the whole call (made, and taken apart on the way out, as the original's are). DirectPlay's Open (slot
// 24, flag 1: join) failing with anything but 0x88770005 (DPERR_ALREADYINITIALIZED), or the caps after a good Open,
// ends it. The session's description is read (slot 22, its size first, then into a block of mem_get, which a failed
// read leaks); a session of another version (its dwUser1 against the object's word 0x44) shows the version popup
// (two Fonts set to the library's faces, the two numbers through parse_num, popup_2) and closes DirectPlay. Then the
// network thread is started on the object's thread block (0x4), the player made (slot 6: id into 0x760, the name as
// its long name, the event at 0x10, a one-byte block of the player's flags 0x10000 and 2 bits of word 0xd8), on the
// host (flag 0x10000) the host's id kept at 0x764 and the session marked (flag 0x20, slot 31) on a copy read again
// (mem_get's answer not checked), the host's own record added, and the session's name, password, instance GUID, flags
// and player count kept (0x704, 0x708, 0x70c, 0x71c, 0x720; a session with no name leaks a 1-byte block). Last, the
// thread's go-ahead (0x6dc) is waited for up to 10 seconds with do_task, and without it the object is reset. Answers
// the player's id, or 0.
//
// Quirk kept: the version popup's second number is the dwUser1 word of the frame's own description, which only a call
// with a session clears (to 0): without one it is whatever the stack held there. An asm entry (jn_session_join below)
// reads that word, 0x1c under the entry stack pointer, and hands it to the body.
int STD jn_session_join_body(void *net, int32_t stale, const int32_t *session, const char *name, const char *password);
int STD jn_session_join_body(void *net, int32_t stale, const int32_t *session, const char *name, const char *password) {
    uint8_t *o = net;
    uint8_t font_a[0x28], font_b[0x28];
    int32_t desc[0x14];  // the frame's session description (0x50 bytes)
    int32_t pname[4];    // DPNAME
    int32_t size, size2;
    uint8_t flags;
    int result = 0;
    font_call(FN_FONT_CTOR, font_a);
    font_call(FN_FONT_CTOR, font_b);
    void *dp = dplay();
    if (!dp || !name) goto out;
    if (session) {
        if (*f32(o, 0x704) && (const int32_t *)(o + 0x700) != session) {
            if (*f32(o, 0x704)) mem_free((void *)(intptr_t)*f32(o, 0x704));
            *f32(o, 0x704) = 0;
        }
        if (*f32(o, 0x708)) {
            mem_free((void *)(intptr_t)*f32(o, 0x708));
            *f32(o, 0x708) = 0;
        }
        ((void *(*)(void *, int, size_t))game_at(FN_MEMSET))(desc, 0, 0x50);
        desc[0] = 0x50;
        for (int k = 0; k < 4; k++) desc[2 + k] = session[3 + k];
        const int32_t *app = (const int32_t *)(intptr_t)*f32(o, 0x6e8);
        for (int k = 0; k < 4; k++) desc[6 + k] = app[k];
        desc[13] = password && *password ? (int32_t)(intptr_t)password : 0;
        stale = desc[16];
        int hr = ((int(STD *)(void *, void *, int))dp_vtable(dp)[24])(dp, desc, 1);
        if (hr) {
            if (hr != (int)0x88770005) goto out;
        } else if (dp_caps(dp))
            goto out;
        dp = dplay();
    }
    dp_desc(dp, NULL, &size);
    int32_t *p = mem_get(size);
    if (!p) goto out;
    if (dp_desc(dplay(), p, &size)) goto out;
    if (p[0x10] != *f32(o, 0x44)) {
        int newer = p[0x10] > *f32(o, 0x44);
        parse_num(0, *f32(o, 0x44));
        parse_num(1, stale);
        ((int(THISCALL *)(void *, uint32_t, int, int))game_at(FN_FONT_INIT))(font_a, game_va(newer ? 0x697588 : 0x6975c8), 0xe, 0);
        ((int(THISCALL *)(void *, uint32_t, int, int))game_at(FN_FONT_INIT))(font_b, game_va(newer ? 0x697598 : 0x6975d8), 0xe, 2);
        ((int (*)(const char *, const char *, int))game_at(FN_POPUP_2))(say_text(newer ? 0x6975bc : 0x6975fc),
                                                                        say_text(newer ? 0x6975a8 : 0x6975e8), 0);
        dp_call(dplay(), 4);
        goto out;
    }
    mem_free(p);
    ((void *(*)(void *, int, size_t))game_at(FN_MEMSET))(pname, 0, 0x10);
    pname[0] = 0x10;
    pname[3] = (int32_t)(intptr_t)name;
    flags = (uint8_t)((*f32(o, 0xd8) >> 16) & 1);
    if (*f32(o, 0xd8) & 2) flags |= 2;
    ((uintptr_t(*)(uint32_t, unsigned, void *))game_at(FN_BEGIN_THREAD))(game_va(NET_THREAD), 0, o + 4);
    int32_t *id = f32(o, 0x760);
    dp = dplay();
    if (((int(STD *)(void *, int32_t *, int32_t *, int32_t, void *, int, int))dp_vtable(dp)[6])(dp, id, pname, *f32(o, 0x10),
                                                                                                &flags, 1, 0))
        goto out;
    int host = *f32(o, 0xd8) & 0x10000;
    if (host) *f32(o, 0x764) = *id;
    if (dplay() && host) {
        dp = dplay();
        dp_desc(dp, NULL, &size2);
        int32_t *q = mem_get(size2);
        dp_desc(dplay(), q, &size2);
        q[1] |= 0x20;
        dp = dplay();
        ((int(STD *)(void *, void *, int))dp_vtable(dp)[31])(dp, q, 0);
        if (q) mem_free(q);
    }
    if (*id == *f32(o, 0x764)) ((void(THISCALL *)(void *, const char *, int, int))game_at(FN_PLAYER_ADD))(o, name, *id, flags);
    dp_desc(dplay(), NULL, &size);
    p = mem_get(size);
    if (!p) goto out;
    if (dp_desc(dplay(), p, &size)) {
        mem_free(p);
        goto out;
    }
    if (p[0xc]) {
        *f32(o, 0x704) = (int32_t)(intptr_t)text_copy((const char *)(intptr_t)p[0xc]);
    } else {
        mem_get(1);
        *f32(o, 0x704) = 0;
    }
    if (password && *password) *f32(o, 0x708) = (int32_t)(intptr_t)text_copy(password);
    for (int k = 0; k < 4; k++) *f32(o, 0x70c + 4 * k) = p[2 + k];
    *f32(o, 0x71c) = p[1];
    *f32(o, 0x720) = p[0xa];
    mem_free(p);
    uint32_t t0 = time_now();
    if (!*f32(o, 0x6dc)) {
        do {
            if (time_now() - t0 >= 10000) break;
            ((int (*)(void))game_at(FN_DO_TASK))();
        } while (!*f32(o, 0x6dc));
        if (!*f32(o, 0x6dc)) {
            net_reset(o);
            goto out;
        }
    }
    result = *id;
out:
    font_call(FN_FONT_DTOR, font_b);
    font_call(FN_FONT_DTOR, font_a);
    return result;
}
// (thiscall, 3 arguments: the stale word read before anything is pushed, then `this` and it put before the arguments)
int THISCALL jn_session_join(void *net, const int32_t *session, const char *name, const char *password);
__asm__(".text\n"
        ".globl jn_session_join\n"
        "jn_session_join:\n"
        "    movl -0x1c(%esp), %eax\n"
        "    popl %edx\n"
        "    pushl %eax\n"
        "    pushl %ecx\n"
        "    pushl %edx\n"
        "    jmp jn_session_join_body\n");

// 0x62eaa0: creates a session named `name` for up to `players` players (fewer than 2, no name or no DirectPlay: 0),
// with `password`. A session already open (its name at 0x704) is let go and DirectPlay closed (slot 4) first; for the
// two services whose GUIDs are 0x671800 and 0x6717f0 the players are 2 whatever was asked. DirectPlay's Open (slot
// 24, flag 2: create) gets a description with the application's GUID (from 0x6e8), the players, flag 4, the password
// if not empty, the version (0x44) as dwUser1 and the name; then the description's size, the caps, and the
// description itself into a block of mem_get (a failed read leaks it). The name, the password, the instance GUID, the
// flags and the players are kept (0x704..0x724, 0x724 cleared), the object marked host (0xd8 bit 0x10000), and
// 0x700 answered.
void *THISCALL jn_session_create(void *net, const char *name, int players, const char *password) {
    uint8_t *o = net;
    int32_t desc[0x14], size;
    if (!dplay() || !name || players < 2) return NULL;
    if (*f32(o, 0x704)) {
        mem_free((void *)(intptr_t)*f32(o, 0x704));
        *f32(o, 0x704) = 0;
        dp_call(dplay(), 4);
    }
    if (*f32(o, 0x708)) {
        mem_free((void *)(intptr_t)*f32(o, 0x708));
        *f32(o, 0x708) = 0;
    }
    int (*cmp)(const void *, const void *, size_t) = (int (*)(const void *, const void *, size_t))game_at(FN_MEMCMP);
    if (!cmp(o + 0x6ec, game_at(0x671800), 0x10) || !cmp(o + 0x6ec, game_at(0x6717f0), 0x10)) players = 2;
    ((void *(*)(void *, int, size_t))game_at(FN_MEMSET))(desc, 0, 0x50);
    desc[0] = 0x50;
    const int32_t *app = (const int32_t *)(intptr_t)*f32(o, 0x6e8);
    for (int k = 0; k < 4; k++) desc[6 + k] = app[k];
    desc[10] = players;
    desc[1] = 4;
    desc[13] = password && *password ? (int32_t)(intptr_t)password : 0;
    desc[16] = *f32(o, 0x44);
    desc[12] = (int32_t)(intptr_t)name;
    void *dp = dplay();
    if (((int(STD *)(void *, void *, int))dp_vtable(dp)[24])(dp, desc, 2)) return NULL;
    dp_desc(dplay(), NULL, &size);
    if (dp_caps(dplay())) return NULL;
    int32_t *p = mem_get(size);
    if (!p) return NULL;
    if (dp_desc(dplay(), p, &size)) return NULL;
    *f32(o, 0x704) = (int32_t)(intptr_t)text_copy(name);
    if (password && *password) *f32(o, 0x708) = (int32_t)(intptr_t)text_copy(password);
    for (int k = 0; k < 4; k++) *f32(o, 0x70c + 4 * k) = p[2 + k];
    *f32(o, 0x71c) = p[1];
    *f32(o, 0x720) = players;
    *f32(o, 0x724) = 0;
    mem_free(p);
    *f32(o, 0xd8) |= 0x10000;
    return o + 0x700;
}

// The network thread's block (the network object's 0x4): 0x0 the main thread's id, 0x4 the event set when every
// acknowledgement is in, 0x8 the event set for a system message, 0xc and 0x10 the two events the thread waits on (the
// first: a message is waiting; the second: stop), 0x14 the event set for a game message, 0x18 the DirectPlay object,
// 0x1c the network object, 0x20 the receive buffer, 0x28 the critical section.
static void set_event(int32_t h) { ((int(STD *)(int32_t))import(IMP_SET_EVENT))(h); }
static void post_main(const int32_t *t) { ((int(STD *)(int32_t, unsigned, int, int))import(IMP_POST_THREAD_MESSAGE))(t[0], 0x402, 0, 0); }
// A player's record (16 of 0x58 bytes from 0x154: the id, then 0x158 the last sequence number, 0x15c an
// acknowledgement awaited, 0x164 the time of the last keep-alive).
static int record_index(uint8_t *o, int32_t id) {
    int i = 0;
    while (i < 16 && *f32(o, 0x154 + 0x58 * i) != id) i++;
    return i;
}
// The voice list (0xb8: a list with its cursor 0xbc, cursor index 0xc4 and count 0xc0, nodes holding the sender at 4,
// the voice object at 8 and the next node at 0xc): the voice of player `id`, the cursor left on its node, or NULL.
static uint8_t *voice_of(uint8_t *o, int32_t id) {
    int n = *f32(o, 0xc0);
    *f32(o, 0xc4) = 0;
    *f32(o, 0xbc) = *f32(o, 0xb8);
    for (int i = 0; i < n; i++) {
        uint8_t *node = (uint8_t *)(intptr_t)*f32(o, 0xbc);
        if (*f32(node, 4) == id) return (uint8_t *)(intptr_t)*f32(node, 8);
        (*f32(o, 0xc4))++;
        *f32(o, 0xbc) = *f32(node, 0xc);
    }
    return NULL;
}
static int vcall(uint8_t *v, int slot) { return ((int(THISCALL *)(void *))(*(void ***)v)[slot / 4])(v); }

// 0x6327e0: one message from DirectPlay (slot 25, flags 3, into the thread's buffer, at most the object's 0x6e4
// bytes), answering whether one came (no DirectPlay: 0). A system message (from 0) or one with bit 0x80 goes whole to
// the system queue (0x130) for the main thread (a thread message 0x402 and the system event). A game message's word 0
// (bit 4 masked) says what it is: 0x10 the same as a system message; 1 its body (from 8) to the game queue (0x10c,
// unless that holds 200 already) and the game event; 0x20 a keep-alive, its time noted in the sender's record; 0x200
// a sequence word (4) newer than the sender's last, kept, the "waiting" bit 0x40000000 of 0xd8 cleared and the
// sender's voice stopped (its slot 0x88); 0x100 a voice block for the sender's voice (slot 0x94 its queue length;
// under 200 times the object's 0x6dc less 1, the block given to slot 0x8c; past 4 queued, or 15 without the sound
// engine's bit 1, a voice not playing (slot 0x5c) is stopped). Then by bits 1 and 2 of word 0: 4 asks for an
// acknowledgement (a plain message, bits 4..15 clear, newer than the sender's last sequence, goes to the game queue
// with the time as its tag and the game event; the message's word 0 is turned into an acknowledgement and its first
// 12 bytes sent back, slot 26), 2 is an acknowledgement (of the object's sequence 0xe4: the sender's awaited flag
// cleared, and when none is awaited the acknowledgement event set).
int jn_receive(uint8_t *t) {
    if (!dplay()) return 0;
    uint8_t *o = (uint8_t *)(intptr_t)*f32(t, 0x1c);
    uint8_t *buf = (uint8_t *)(intptr_t)*f32(t, 0x20);
    int32_t from = 0, size = *f32(o, 0x6e4), to = *f32(o, 0x760);
    void *dp = (void *)(intptr_t)*f32(t, 0x18);
    int hr = ((int(STD *)(void *, int32_t *, int32_t *, int, void *, int32_t *))dp_vtable(dp)[25])(dp, &from, &to, 3, buf, &size);
    if (hr) return 0;
    if (!from || (buf[0] & 0x80)) {
        ((int(THISCALL *)(void *, const void *, int, int, int, int))game_at(FN_QUEUE_PUT))(o + 0x130, buf, size, from, 0, -1);
        post_main((int32_t *)t);
        set_event(*f32(t, 8));
        return 1;
    }
    size -= 0xc;
    int kind = *(uint16_t *)buf & 0xfffb;
    if (kind == 0x10) {
        ((int(THISCALL *)(void *, const void *, int, int, int, int))game_at(FN_QUEUE_PUT))(o + 0x130, buf, size + 0xc, from, 0, -1);
        post_main((int32_t *)t);
        set_event(*f32(t, 8));
    } else if (kind == 1) {
        if (*f32(o, 0x114) < 200) {
            ((int(THISCALL *)(void *, const void *, int, int, int, int))game_at(FN_QUEUE_PUT))(o + 0x10c, buf + 8, size, from, 0, -1);
            set_event(*f32(t, 0x14));
        }
    } else if (kind == 0x20) {
        int i = record_index(o, from);
        if (i != 16) *f32(o, 0x164 + 0x58 * i) = (int32_t)time_now();
    } else if (kind == 0x200) {
        uint32_t seq = *(uint32_t *)(buf + 4);
        int i = record_index(o, from);
        int fresh = 1;
        if (i != 16) {
            uint32_t *last = (uint32_t *)f32(o, 0x158 + 0x58 * i);
            if (*last >= seq) fresh = 0;
            else *last = seq;
        }
        if (fresh) {
            *f32(o, 0xd8) &= ~0x40000000;
            if (*f32(o, 0xb8)) {
                uint8_t *v = voice_of(o, from);
                if (v) vcall(v, 0x88);
            }
        }
    } else if (kind == 0x100) {
        int32_t block[0x12];
        ((void *(*)(void *, int, size_t))game_at(FN_MEMSET))(block, 0, 0x48);
        block[6] = block[7] = (int32_t)(intptr_t)(buf + 8);
        block[5] = size;
        block[8] = (int32_t)(intptr_t)(buf + 8 + size);
        if (*f32(o, 0xb8)) {
            uint8_t *v = voice_of(o, from);
            if (v) {
                int queued = vcall(v, 0x94);
                if ((*f32(o, 0x6dc) - 1) * queued < 200)
                    ((int(THISCALL *)(void *, void *))(*(void ***)v)[0x8c / 4])(v, block);
                int limit = ((int (*)(void))game_at(FN_SOUND_VERSION))() & 1 ? 4 : 15;
                if (queued > limit && !vcall(v, 0x5c)) vcall(v, 0x88);
            }
        }
    }
    uint16_t w = *(uint16_t *)buf;
    if ((w & 6) == 4) {
        if (!(w & 0xfff0)) {
            uint32_t seq = *(uint32_t *)(buf + 4);
            int i = record_index(o, from);
            int fresh = 1;
            if (i != 16) {
                uint32_t *last = (uint32_t *)f32(o, 0x158 + 0x58 * i);
                if (*last >= seq) fresh = 0;
                else *last = seq;
            }
            if (fresh) {
                ((int(THISCALL *)(void *, const void *, int, int, int, int))game_at(FN_QUEUE_PUT))(o + 0x10c, buf + 8, size, from, 0,
                                                                                                    (int)time_now());
                set_event(*f32(t, 0x14));
            }
        }
        *(uint16_t *)buf = (uint16_t)((*(uint16_t *)buf & 0xfffb) | 2);
        ((int(STD *)(void *, int, int, int, void *, int))dp_vtable(dp)[26])(dp, *f32(o, 0x760), from, 0, buf, 0xc);
    } else if ((w & 6) == 2) {
        if (*(int32_t *)(buf + 4) == *f32(o, 0xe4)) {
            int i = record_index(o, from);
            if (i < 16) *f32(o, 0x15c + 0x58 * i) = 0;
            for (i = 0; i < 16; i++)
                if (*f32(o, 0x154 + 0x58 * i) && *f32(o, 0x15c + 0x58 * i)) return 1;
            set_event(*f32(t, 4));
        }
    }
    return 1;
}

// 0x632740: the network thread (started by _beginthread with the thread block): waits on the block's two events;
// while the first comes, takes every message waiting (jn_receive until none) inside the block's critical section, and
// stops when DirectPlay is gone (0x18 clear) or the second event comes. Ends with _endthread.
void jn_net_thread(uint8_t *t) {
    int32_t events[2] = {*f32(t, 0xc), *f32(t, 0x10)};
    int(STD * wait)(int, int32_t *, int, uint32_t) = (int(STD *)(int, int32_t *, int, uint32_t))import(IMP_WAIT_MULTIPLE);
    if (!wait(2, events, 0, 0xffffffff)) {
        do {
            cs_call(IMP_ENTER_CS, t + 0x28);
            if (!*f32(t, 0x18)) {
                cs_call(IMP_LEAVE_CS, t + 0x28);
                break;
            }
            if (jn_receive(t))
                while (jn_receive(t)) {
                }
            cs_call(IMP_LEAVE_CS, t + 0x28);
        } while (!((int(STD *)(int, int32_t *, int, uint32_t))import(IMP_WAIT_MULTIPLE))(2, events, 0, 0xffffffff));
    }
    ((void (*)(void))game_at(FN_END_THREAD))();
}

// ---- Shadow mode: the game's calls run the original; the sweep checks ours ----

// The passes start no sweep (module NULL): the static initializer calls jq_init before the game is set up, and the
// sweep runs from jackalnet's (`also`) once a turn.
extern struct hook_module jacknet_lib_module;
#define SHADOW_PASS_STD(module, ret, name, params, args) \
    static ret(STD *orig_##name) params;                 \
    static struct hook_stats stats_##name = {#name};     \
    static ret STD shadow_##name params {                \
        if (!hooks_nested && !shadow_bypass()) {         \
            stats_##name.calls++;                        \
            shadow_tick(module);                         \
        }                                                \
        return orig_##name args;                         \
    }
SHADOW_PASS_T(NULL, void *, jq_init, (void *q), (q))
SHADOW_PASS_T(NULL, void, jq_close, (void *q), (q))
SHADOW_PASS_T(NULL, void, jq_empty, (void *q), (q))
SHADOW_PASS_T(NULL, int, jq_put, (void *q, const void *d, int s, int b, int a, int c), (q, d, s, b, a, c))
SHADOW_PASS_T(NULL, int, jq_take_first, (void *q, void *d, int32_t *bo, int32_t *ao, int32_t *so), (q, d, bo, ao, so))
SHADOW_PASS_T(NULL, int, jq_take_b, (void *q, void *d, int b, int32_t *ao, int32_t *so), (q, d, b, ao, so))
SHADOW_PASS_T(NULL, int, jq_peek_first, (void *q, void *d, int32_t *bo, int32_t *ao, int32_t *so), (q, d, bo, ao, so))
SHADOW_PASS_T(NULL, int, jq_peek_b, (void *q, void *d, int b, int32_t *ao, int32_t *so), (q, d, b, ao, so))
SHADOW_PASS(NULL, int, jn_compress, (uint8_t *d, uint32_t *dl, const uint8_t *s, uint32_t sl), (d, dl, s, sl))
SHADOW_PASS(NULL, int, jn_uncompress, (uint8_t *d, uint32_t *dl, const uint8_t *s, uint32_t sl), (d, dl, s, sl))
SHADOW_PASS_STD(NULL, int, jn_dp_create_group, (int n), (n))
SHADOW_PASS_STD(NULL, int, jn_dp_destroy_group, (int g), (g))
SHADOW_PASS_STD(NULL, int, jn_dp_add_to_group, (int g, int p), (g, p))
SHADOW_PASS_STD(NULL, int, jn_player_mark, (int p, int a, int b, int c, int d), (p, a, b, c, d))
SHADOW_PASS_T(NULL, void, jn_session_lock, (void *o), (o))
SHADOW_PASS_T(NULL, void, jn_session_unlock, (void *o), (o))
SHADOW_PASS_T(NULL, void, jn_players_reset, (void *o, int on), (o, on))
SHADOW_PASS_T(NULL, char *, jn_player_name, (void *o, int p), (o, p))
SHADOW_PASS_T(NULL, int, jn_enum_services, (void *o, int w), (o, w))
SHADOW_PASS_T(NULL, void, jn_tick, (void *o), (o))
SHADOW_PASS_T(NULL, void, jn_tick_2, (void *o), (o))
SHADOW_PASS_T(NULL, void, jn_send_players, (void *o), (o))
SHADOW_PASS_T(NULL, void, jn_player_add, (void *o, const char *n, int id, int f), (o, n, id, f))
SHADOW_PASS_T(NULL, int, jn_player_drop, (void *o, int id, int q), (o, id, q))
SHADOW_PASS_T(NULL, int, jn_enum_sessions, (void *o, void *l, const char *p), (o, l, p))
SHADOW_PASS_T(NULL, int, jn_send, (void *o, const void *d, int n, int to, int f, int w), (o, d, n, to, f, w))
SHADOW_PASS_T(NULL, int, jn_send_group, (void *o, const void *d, int n, int g, int f, int w), (o, d, n, g, f, w))
SHADOW_PASS_T(NULL, int, jn_send_group4, (void *o, const void *d, int n, int g, int w), (o, d, n, g, w))
SHADOW_PASS_T(NULL, int, jn_send_raw, (void *o, const void *d, int n, int to, int w), (o, d, n, to, w))
SHADOW_PASS_T(NULL, int, jn_dp_error, (void *o, int32_t hr), (o, hr))
SHADOW_PASS_T(NULL, void *, jn_poll, (void *o, int32_t *from, int32_t *size), (o, from, size))
SHADOW_PASS_STD(NULL, int, jn_service_found, (const void *g, const char *n, int a, int b, int c), (g, n, a, b, c))
SHADOW_PASS_STD(NULL, int, jn_session_found, (const int32_t *d, void *t, int f, void *c), (d, t, f, c))
SHADOW_PASS(NULL, int, jn_version_check, (const char *v), (v))
SHADOW_PASS_T(NULL, int, jn_session_join, (void *o, const int32_t *se, const char *n, const char *pw), (o, se, n, pw))
SHADOW_PASS_T(NULL, void *, jn_session_create, (void *o, const char *n, int p, const char *pw), (o, n, p, pw))
SHADOW_PASS(NULL, void, jn_net_thread, (uint8_t *t), (t))
SHADOW_PASS(NULL, int, jn_receive, (uint8_t *t), (t))
SHADOW_PASS_T(NULL, int, jn_service_open, (void *o, const uint8_t *b), (o, b))

// The game's own code of the functions with no caller, compared by the sweep.
// The functions nothing in the game calls (the receive side's siblings, the packet check, the player callback, the
// queue's uncalled takes and peeks, the host bit and the group removal) are hooked with no shadow entry of their own:
// the game never reaches them, so the sweep is their check, and it reaches the original through the trampoline.
static void *jl_late_orig[15];
static const struct {
    uint32_t addr;
    void **orig;
} jl_late[] = {
    {0x630980, &jl_late_orig[0]},
    {0x6309c0, &jl_late_orig[1]},
    {0x630a40, &jl_late_orig[2]},
    {0x630a80, &jl_late_orig[3]},
    {0x630b00, &jl_late_orig[4]},
    {0x630b80, &jl_late_orig[5]},
    {0x632fa0, &jl_late_orig[6]},
    {0x630c80, &jl_late_orig[7]},
    {0x633ba0, &jl_late_orig[8]},
    {0x633c90, &jl_late_orig[9]},
    {0x633e80, &jl_late_orig[10]},
    {0x634020, &jl_late_orig[11]},
    {0x634160, &jl_late_orig[12]},
    {0x632290, &jl_late_orig[13]},
    {0x62ee00, &jl_late_orig[14]},
};
static void *jl_orig(uint32_t addr) {
    for (unsigned i = 0; i < sizeof jl_late / sizeof *jl_late; i++)
        if (jl_late[i].addr == addr && *jl_late[i].orig) return *jl_late[i].orig;
    return game_at(addr);
}
#define GAME_T(addr, ret, ...) ((ret(THISCALL *)(__VA_ARGS__))jl_orig(addr))
#define GAME_S(addr, ret, ...) ((ret(STD *)(__VA_ARGS__))jl_orig(addr))

// The made-up world: an object (queues, the network object's words, out-parameters), a pool for mem_get, and the
// globals.
enum { OBJ_SIZE = 0x1000, POOL_SIZE = 0x3000, Q_OFF = 0x100, Q2_OFF = 0x140, DST_OFF = 0x800, OUT_OFF = 0x880,
       SRC_OFF = 0x900, NET_OFF = 0 };
static uint8_t obj[OBJ_SIZE], pool[POOL_SIZE];
static int pool_used, mem_fail_at, mem_calls;
static struct {
    uint8_t obj[OBJ_SIZE], pool[POOL_SIZE];
    int pool_used;
} start, after;
static const struct {
    uint32_t addr, size;
} globals[] = {{PLAYER_RECORDS, 4}, {ENUM_CONTEXT, 0x24}, {SESSION_LIST, 4}, {LEAVE_WORD, 4}, {0x9bc4bc, 0x24},
               {0x9bc4b8, 4}, {0x9be608, 4}, {DPLAY, 4}, {0x9be4c0, 0x28}};
enum { N_GLOBALS = sizeof globals / sizeof globals[0] };
static uint8_t g_keep[N_GLOBALS][0x40], g_start[N_GLOBALS][0x40], g_after[N_GLOBALS][0x40];

static int pop2_calls, pop2_first = -1;  // the popup_2 mock's answers (see the send's checks)

// The recorder.
static uint32_t hash_bytes(const void *p, int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) h = (h ^ ((const uint8_t *)p)[i]) * 16777619u;
    return h;
}
static uint32_t hash_text(const char *t) { return t ? hash_bytes(t, (int)strlen(t)) : 0; }
struct rec {
    uint32_t id;
    int32_t a[5];
};
enum { REC_MAX = 2048 };
static struct rec rec_log[2][REC_MAX];
static int rec_n[2], rec_side, recording;
static pthread_t rec_thread;
static int on_sweep(void) { return recording && pthread_equal(pthread_self(), rec_thread); }
static int32_t norm(const void *p) {
    uintptr_t u = (uintptr_t)p;
    if (u >= (uintptr_t)obj && u < (uintptr_t)obj + OBJ_SIZE) return (int32_t)(0x40000000 + (u - (uintptr_t)obj));
    if (u >= (uintptr_t)pool && u < (uintptr_t)pool + POOL_SIZE) return (int32_t)(0x50000000 + (u - (uintptr_t)pool));
    uintptr_t sp = (uintptr_t)__builtin_frame_address(0);
    if (u > sp - 0x10000 && u < sp + 0x100000) return 0x7ffff000;  // a stack slot (frames differ between the runs)
    return (int32_t)u;
}
static int32_t rec(uint32_t id, int32_t a0, int32_t a1, int32_t a2, int32_t a3, int32_t a4) {
    int n = rec_n[rec_side];
    if (n < REC_MAX) rec_log[rec_side][n] = (struct rec){id, {a0, a1, a2, a3, a4}};
    rec_n[rec_side] = n + 1;
    return (int32_t)((id * 31u + (uint32_t)n) & 0x7fff);
}

// mem_get and free, mocked by the pool while the sweep records.
static void *(*orig_m_mem_get)(int n);
static struct hook_stats stats_m_mem_get = {"(jacknet_lib mock mem_get)"};
static void *shadow_m_mem_get(int n) {
    if (!on_sweep()) return orig_m_mem_get(n);
    mem_calls++;
    rec(FN_MEM_GET, n, mem_calls, 0, 0, 0);
    if (mem_calls == mem_fail_at || n < 0 || pool_used + n > POOL_SIZE) return NULL;
    void *p = pool + pool_used;
    pool_used = (pool_used + n + 7) & ~7;
    return p;
}
static void (*orig_m_free)(void *p);
static struct hook_stats stats_m_free = {"(jacknet_lib mock free)"};
static void shadow_m_free(void *p) {
    if (on_sweep() && (uint8_t *)p >= pool && (uint8_t *)p < pool + POOL_SIZE) {
        rec(FN_FREE, norm(p), 0, 0, 0, 0);
        return;
    }
    orig_m_free(p);
}

// The imports swapped while the sweep runs (other threads go on to the real ones).
static int32_t enum_answer;
#define IMPORT_STUB1(i, name)                                                     \
    static int STD imp_##name(void *a) {                                          \
        if (!on_sweep()) return ((int(STD *)(void *))real_imports[i])(a);         \
        return rec(0x500 + i, norm(a), 0, 0, 0, 0) & 1;                           \
    }
enum { N_IMPORTS = 13 };
static void *real_imports[N_IMPORTS];
static const uint32_t import_slots[N_IMPORTS] = {IMP_INIT_CS, IMP_DELETE_CS, IMP_ENTER_CS, IMP_LEAVE_CS, IMP_DP_ENUMERATE,
                                                 IMP_TIME_GET_TIME, 0x669188, 0x669184, 0x669318, 0x669180, 0x66902c,
                                                 0x669178, 0x6692f8};
IMPORT_STUB1(0, init_cs)
IMPORT_STUB1(1, delete_cs)
IMPORT_STUB1(2, enter_cs)
IMPORT_STUB1(3, leave_cs)
IMPORT_STUB1(11, set_event)
static int STD imp_post_thread(int32_t thread, unsigned msg, int w, int l) {
    if (!on_sweep()) return ((int(STD *)(int32_t, unsigned, int, int))real_imports[12])(thread, msg, w, l);
    return rec(0x50c, thread, (int32_t)msg, w, l, 0) & 1;
}
static int STD imp_dp_enumerate(void *cb, void *ctx) {
    if (!on_sweep()) return ((int(STD *)(void *, void *))real_imports[4])(cb, ctx);
    rec(0x504, norm(cb), norm(ctx), *word(ENUM_CONTEXT), 0, 0);
    return enum_answer;
}
// The clock: each call a step further, from where the sweep put it.
static uint32_t clock_now, clock_step, clock_start;
static uint32_t STD imp_time_get_time(void) {
    if (!on_sweep()) return ((uint32_t(STD *)(void))real_imports[5])();
    rec(0x505, 0, 0, 0, 0, 0);
    return clock_now += clock_step;
}
static uint32_t side_seed;
static int side_rand(int n);
static int STD imp_reset_event(void *h) {
    if (!on_sweep()) return ((int(STD *)(void *))real_imports[6])(h);
    rec(0x506, norm(h), 0, 0, 0, 0);
    return 1;
}
static int STD imp_wait_multiple(int n, int32_t *handles, int all, uint32_t ms) {
    if (!on_sweep()) return ((int(STD *)(int, int32_t *, int, uint32_t))real_imports[7])(n, handles, all, ms);
    rec(0x507, n, handles[0], handles[1], all, (int32_t)ms);
    static const int answers[4] = {0, 1, 1, 0x102};
    return answers[side_rand(4)];
}
// (Never the real one: no message box reaches the screen from the sweep.)
static int STD imp_message_box(void *w, const char *text, const char *caption, unsigned flags) {
    if (!on_sweep()) return ((int(STD *)(void *, const char *, const char *, unsigned))real_imports[8])(w, text, caption, flags);
    rec(0x508, norm(w), norm(text), norm(caption), (int32_t)flags, 0);
    return 1;
}
// (Never the real ones: the sweep starts no program and creates no DirectPlay.)
static int32_t exec_answer, create_answer;
static void *dp1_object[1];
static uint32_t STD imp_win_exec(const char *cmd, int show) {
    if (!on_sweep()) return ((uint32_t(STD *)(const char *, int))real_imports[9])(cmd, show);
    rec(0x509, norm(cmd), (int32_t)hash_text(cmd), show, 0, 0);
    return (uint32_t)exec_answer;
}
static int STD imp_dp_create(const void *guid, void **out, void *outer) {
    if (!on_sweep()) return ((int(STD *)(const void *, void **, void *))real_imports[10])(guid, out, outer);
    rec(0x50a, norm(guid), (int32_t)hash_bytes(guid, 16), norm(out), norm(outer), 0);
    *out = create_answer ? (void *)(intptr_t)side_rand(100) : dp1_object;
    return create_answer;
}
static void imports_swap(int on) {
    void *stubs[N_IMPORTS] = {(void *)imp_init_cs, (void *)imp_delete_cs, (void *)imp_enter_cs, (void *)imp_leave_cs,
                              (void *)imp_dp_enumerate, (void *)imp_time_get_time, (void *)imp_reset_event,
                              (void *)imp_wait_multiple, (void *)imp_message_box, (void *)imp_win_exec, (void *)imp_dp_create,
                              (void *)imp_set_event, (void *)imp_post_thread};
    for (int i = 0; i < N_IMPORTS; i++) {
        void **slot = game_at(import_slots[i]);
        if (on) real_imports[i] = *slot, *slot = stubs[i];
        else *slot = real_imports[i];
    }
}

// The made-up DirectPlay object's vtable.
static int32_t dp_answer, dp_id, dp_desc_size;
static int STD dp3(void *t, int a, int b) {
    rec(0x603, norm(t), a, b, 0, 0);
    return dp_answer;
}
static int STD dp5(void *t, int32_t *id, int32_t *block, void *data, int size, int flags) {
    rec(0x605, norm(t), block[0], block[1], block[2], block[3]);
    rec(0x615, norm(data), size, flags, 0, 0);
    *id = dp_id;
    return dp_answer;
}
static int STD dp7(void *t, int a, int b) {
    rec(0x607, norm(t), a, b, 0, 0);
    return dp_answer;
}
static int STD dp8(void *t, int a) {
    rec(0x608, norm(t), a, 0, 0, 0);
    return dp_answer;
}
static int32_t desc_join, desc_version, desc_name, desc_answer;  // (the session checks' description: see session_sweep)
static int STD dp22(void *t, void *desc, int32_t *size) {
    rec(0x616, norm(t), norm(desc), desc ? *size : 0, norm(size), 0);  // (the first call's size is unset)
    if (!desc) {
        *size = dp_desc_size;
        return 0x8877001e;  // DPERR_BUFFERTOOSMALL
    }
    if (desc_join) {
        int32_t *d = desc;
        for (int i = 0; i < 0x14; i++) d[i] = side_rand(0x10000);
        d[0] = 0x50, d[0xc] = desc_name ? (int32_t)(intptr_t)(obj + 0xb40) : 0, d[0x10] = desc_version;
        return side_rand(5) ? 0 : desc_answer;
    }
    for (int i = 0; i < dp_desc_size; i++) ((uint8_t *)desc)[i] = (uint8_t)(i * 13 + dp_desc_size);
    return 0;
}
static int STD dp31(void *t, int32_t *desc, int flags) {
    rec(0x61f, norm(t), norm(desc), desc ? desc[0] : 0, desc ? desc[1] : 0, flags);
    return 0;
}
static int STD dp13(void *t, int32_t *desc, int timeout, void *cb, void *ctx, int flags) {
    rec(0x60d, norm(t), (int32_t)hash_bytes(desc, 0x50), timeout, norm(cb), flags);
    rec(0x61d, norm(ctx), *word(SESSION_LIST), 0, 0, 0);
    return dp_answer;
}
static int STD dp20(void *t, int id, uint8_t *data, int32_t *size, int flags) {
    rec(0x614, norm(t), id, *size, flags, 0);
    if (!dp_answer) *data = (uint8_t)(id * 37 + 5);
    return dp_answer;
}
static int STD dp29(void *t, int id, uint8_t *data, int size, int flags) { return rec(0x61e, norm(t), id, *data, size, flags); }
static void *dp_object_ref(void);
// The DirectPlay 1 object DirectPlayCreate gives: QueryInterface puts the made-up IDirectPlay3 in place, Release.
static int32_t qi_answer, caps_answer, caps_latency;
static int STD dp1_qi(void *t, const void *iid, void **out) {
    rec(0x680, norm(t), (int32_t)hash_bytes(iid, 16), norm(out), 0, 0);
    *out = qi_answer ? NULL : (void *)dp_object_ref();
    return qi_answer;
}
static int STD dp1_release(void *t) { return rec(0x682, norm(t), 0, 0, 0, 0); }
static void *vt_dp1[3] = {(void *)dp1_qi, NULL, (void *)dp1_release};
static int STD dp14(void *t, int32_t *caps, int flags) {
    rec(0x60e, norm(t), norm(caps), caps[0], flags, (int32_t)hash_bytes(caps, 0x28));
    if (!caps_answer) caps[6] = caps_latency, caps[2] = 77;
    return caps_answer;
}
static int32_t open_answer, create_answer_dp;
static int STD dp4(void *t) { return rec(0x604, norm(t), 0, 0, 0, 0); }
static int STD dp24(void *t, int32_t *desc, int flags) {
    rec(0x618, norm(t), (int32_t)hash_bytes(desc, 0x30), desc[10], desc[12] ? (int32_t)hash_text((char *)(intptr_t)desc[12]) : 0, flags);
    rec(0x628, desc[1], desc[13] ? (int32_t)hash_text((char *)(intptr_t)desc[13]) : 0, desc[16], 0, 0);
    return open_answer;
}
static int STD dp6(void *t, int32_t *id, int32_t *name, int32_t event, uint8_t *data, int size, int flags) {
    rec(0x606, norm(t), norm(id), name[0], name[3] ? (int32_t)hash_text((char *)(intptr_t)name[3]) : 0, event);
    rec(0x626, name[1], name[2], *data, size, flags);
    *id = dp_id;
    return create_answer_dp;
}
static void *vt_dp[40];
static void *dp_object[1] = {vt_dp};
static void *dp_object_ref(void) { return dp_object; }

static uint32_t sweep_seed;
static int sweep_rand(int n) {
    sweep_seed = sweep_seed * 1103515245u + 12345u;
    return n > 0 ? (int)((sweep_seed >> 16) % (unsigned)n) : 0;
}

// One check: the original and ours from the same world, compared.
typedef int (*run_fn)(int ours);
static int go_ahead_at, task_calls, sound_bits;  // (the session checks' do_task mock and sound bits)
static void compare(struct hook_stats *s, const char *what, run_fn run, int compare_answer) {
    memcpy(start.obj, obj, OBJ_SIZE), memcpy(start.pool, pool, POOL_SIZE), start.pool_used = pool_used;
    for (int g = 0; g < N_GLOBALS; g++) memcpy(g_start[g], game_at(globals[g].addr), globals[g].size);
    int answers[2];
    uint8_t g_ours[N_GLOBALS][0x40];
    for (int side = 0; side < 2; side++) {
        memcpy(obj, start.obj, OBJ_SIZE), memcpy(pool, start.pool, POOL_SIZE), pool_used = start.pool_used;
        for (int g = 0; g < N_GLOBALS; g++) memcpy(game_at(globals[g].addr), g_start[g], globals[g].size);
        rec_side = side, rec_n[side] = 0, mem_calls = 0, clock_now = clock_start, side_seed = sweep_seed, pop2_calls = 0, task_calls = 0;
        recording = 1;
        imports_swap(1);
        answers[side] = run(side);
        imports_swap(0);
        recording = 0;
        if (!side) {
            memcpy(after.obj, obj, OBJ_SIZE), memcpy(after.pool, pool, POOL_SIZE), after.pool_used = pool_used;
            for (int g = 0; g < N_GLOBALS; g++) memcpy(g_after[g], game_at(globals[g].addr), globals[g].size);
        }
    }
    // Read every region before putting any back, since regions overlap (the enumeration context covers 0x9be600).
    for (int g = 0; g < N_GLOBALS; g++) memcpy(g_ours[g], game_at(globals[g].addr), globals[g].size);
    for (int g = 0; g < N_GLOBALS; g++) memcpy(game_at(globals[g].addr), g_start[g], globals[g].size);
    char diff[200] = "";
    if (compare_answer && answers[0] != answers[1])
        snprintf(diff, sizeof diff, "answer %#x, original %#x", answers[1], answers[0]);
    else if (rec_n[0] != rec_n[1])
        snprintf(diff, sizeof diff, "%d calls, original %d", rec_n[1], rec_n[0]);
    else {
        for (int i = 0; i < rec_n[0] && i < REC_MAX && !diff[0]; i++)
            if (memcmp(&rec_log[0][i], &rec_log[1][i], sizeof(struct rec)))
                snprintf(diff, sizeof diff, "call %d: %#x (%#x, %#x, %#x), original %#x (%#x, %#x, %#x)", i,
                         rec_log[1][i].id, rec_log[1][i].a[0], rec_log[1][i].a[1], rec_log[1][i].a[2], rec_log[0][i].id,
                         rec_log[0][i].a[0], rec_log[0][i].a[1], rec_log[0][i].a[2]);
        for (int i = 0; i < OBJ_SIZE && !diff[0]; i++)
            if (obj[i] != after.obj[i]) snprintf(diff, sizeof diff, "object byte %#x: %#x, original %#x", i, obj[i], after.obj[i]);
        if (!diff[0] && pool_used != after.pool_used) snprintf(diff, sizeof diff, "pool used %#x, original %#x", pool_used, after.pool_used);
        for (int i = 0; i < POOL_SIZE && !diff[0]; i++)
            if (pool[i] != after.pool[i]) snprintf(diff, sizeof diff, "pool byte %#x: %#x, original %#x", i, pool[i], after.pool[i]);
        for (int g = 0; g < N_GLOBALS && !diff[0]; g++)
            for (uint32_t i = 0; i < globals[g].size; i++)
                if (g_ours[g][i] != g_after[g][i]) {
                    snprintf(diff, sizeof diff, "global %#x: %#x, original %#x", globals[g].addr + i, g_ours[g][i], g_after[g][i]);
                    break;
                }
    }
    if (diff[0]) hooks_mismatch(s, "(sweep: %s) %s", what, diff);
    memcpy(obj, start.obj, OBJ_SIZE), memcpy(pool, start.pool, POOL_SIZE), pool_used = start.pool_used;
}

// ---- The queue's checks ----

static struct jq *sq(void) { return (struct jq *)(obj + Q_OFF); }
// A queue of `n` nodes in the pool (data blocks or none), the pool's unused bytes random.
static void make_queue(int n) {
    for (int i = 0; i < POOL_SIZE; i++) pool[i] = (uint8_t)sweep_rand(256);
    for (int i = 0; i < OBJ_SIZE; i++) obj[i] = (uint8_t)(sweep_rand(4) ? 0 : sweep_rand(256));
    pool_used = 0;
    struct jq *q = sq();
    q->head = NULL, q->tail = NULL;
    struct jq_node *prev = NULL;
    for (int i = 0; i < n; i++) {
        struct jq_node *node = (struct jq_node *)(pool + pool_used);
        pool_used += 0x18;
        node->a = sweep_rand(4), node->b = sweep_rand(4), node->c = sweep_rand(1000);
        node->size = sweep_rand(0x21);
        if (sweep_rand(4)) {
            node->data = pool + pool_used;
            pool_used = (pool_used + node->size + 7) & ~7;
        } else node->data = NULL;
        node->next = NULL;
        if (prev) prev->next = node;
        else q->head = node;
        prev = node;
    }
    q->tail = prev;
    q->count = n + (sweep_rand(5) ? 0 : 1);
    if (!n && sweep_rand(3) == 0) q->tail = (struct jq_node *)(pool + 0x100);  // a dangling tail with no head
    // The source bytes.
    for (int i = 0; i < 0x100; i++) obj[SRC_OFF + i] = (uint8_t)sweep_rand(256);
}

static int qa_b, qa_a, qa_c, qa_size, qa_src, qa_dst, qa_bo, qa_ao, qa_so;
static void *qdst(void) { return qa_dst ? obj + DST_OFF : NULL; }
static int32_t *qout(int on, int k) { return on ? (int32_t *)(obj + OUT_OFF + 4 * k) : NULL; }
static int run_init(int ours) {
    void *q = obj + Q2_OFF;
    return norm(ours ? jq_init(q) : orig_jq_init(q));
}
static int run_close(int ours) {
    if (ours) jq_close(sq());
    else orig_jq_close(sq());
    return 0;
}
static int run_empty(int ours) {
    if (ours) jq_empty(sq());
    else orig_jq_empty(sq());
    return 0;
}
static int run_put(int ours) {
    const void *src = qa_src ? obj + SRC_OFF : NULL;
    return ours ? jq_put(sq(), src, qa_size, qa_b, qa_a, qa_c) : orig_jq_put(sq(), src, qa_size, qa_b, qa_a, qa_c);
}
static int run_put_front(int ours) {
    const void *src = qa_src ? obj + SRC_OFF : NULL;
    return ours ? jq_put_front(sq(), src, qa_size, qa_b, qa_a, qa_c)
                : GAME_T(0x633ba0, int, void *, const void *, int, int, int, int)(sq(), src, qa_size, qa_b, qa_a, qa_c);
}
static int run_take_first(int ours) {
    return ours ? jq_take_first(sq(), qdst(), qout(qa_bo, 0), qout(qa_ao, 1), qout(qa_so, 2))
                : orig_jq_take_first(sq(), qdst(), qout(qa_bo, 0), qout(qa_ao, 1), qout(qa_so, 2));
}
static int run_take_b(int ours) {
    return ours ? jq_take_b(sq(), qdst(), qa_b, qout(qa_ao, 1), qout(qa_so, 2))
                : orig_jq_take_b(sq(), qdst(), qa_b, qout(qa_ao, 1), qout(qa_so, 2));
}
static int run_take_a(int ours) {
    return ours ? jq_take_a(sq(), qdst(), qout(qa_bo, 0), qa_a, qout(qa_so, 2))
                : GAME_T(0x633e80, int, void *, void *, int32_t *, int, int32_t *)(sq(), qdst(), qout(qa_bo, 0), qa_a,
                                                                                    qout(qa_so, 2));
}
static int run_take_both(int ours) {
    return ours ? jq_take_both(sq(), qdst(), qa_b, qa_a, qout(qa_so, 2))
                : GAME_T(0x633c90, int, void *, void *, int, int, int32_t *)(sq(), qdst(), qa_b, qa_a, qout(qa_so, 2));
}
static int run_peek_first(int ours) {
    return ours ? jq_peek_first(sq(), qdst(), qout(qa_bo, 0), qout(qa_ao, 1), qout(qa_so, 2))
                : orig_jq_peek_first(sq(), qdst(), qout(qa_bo, 0), qout(qa_ao, 1), qout(qa_so, 2));
}
static int run_peek_b(int ours) {
    return ours ? jq_peek_b(sq(), qdst(), qa_b, qout(qa_ao, 1), qout(qa_so, 2))
                : orig_jq_peek_b(sq(), qdst(), qa_b, qout(qa_ao, 1), qout(qa_so, 2));
}
static int run_peek_a(int ours) {
    return ours ? jq_peek_a(sq(), qdst(), qout(qa_bo, 0), qa_a, qout(qa_so, 2))
                : GAME_T(0x634160, int, void *, void *, int32_t *, int, int32_t *)(sq(), qdst(), qout(qa_bo, 0), qa_a,
                                                                                    qout(qa_so, 2));
}
static int run_peek_both(int ours) {
    return ours ? jq_peek_both(sq(), qdst(), qa_b, qa_a, qout(qa_so, 2))
                : GAME_T(0x634020, int, void *, void *, int, int, int32_t *)(sq(), qdst(), qa_b, qa_a, qout(qa_so, 2));
}

static struct hook_stats stats_jq_put_front = {"jq_put_front"}, stats_jq_take_a = {"jq_take_a"},
                         stats_jq_take_both = {"jq_take_both"}, stats_jq_peek_a = {"jq_peek_a"},
                         stats_jq_peek_both = {"jq_peek_both"}, stats_jn_dp_remove_from_group = {"jn_dp_remove_from_group"};

static void queue_args(void) {
    qa_b = sweep_rand(5), qa_a = sweep_rand(5), qa_c = sweep_rand(1000);
    qa_size = sweep_rand(3) ? sweep_rand(0x21) : 0;
    qa_src = sweep_rand(4) != 0, qa_dst = sweep_rand(4) != 0;
    qa_bo = sweep_rand(3) != 0, qa_ao = sweep_rand(3) != 0, qa_so = sweep_rand(3) != 0;
    mem_fail_at = sweep_rand(4) ? 0 : 1 + sweep_rand(2);
}

static void queue_sweep(void) {
    for (int round = 0; round < 24; round++) {
        int n = sweep_rand(5);
        make_queue(n);
        queue_args();
        compare(&stats_jq_init, "queue init", run_init, 1);
        compare(&stats_jq_close, "queue close", run_close, 0);
        compare(&stats_jq_empty, "queue empty", run_empty, 0);
        compare(&stats_jq_put, "queue put", run_put, 1);
        compare(&stats_jq_put_front, "queue put front", run_put_front, 1);
        compare(&stats_jq_take_first, "queue take", run_take_first, 1);
        compare(&stats_jq_take_b, "queue take b", run_take_b, 1);
        compare(&stats_jq_take_a, "queue take a", run_take_a, 1);
        compare(&stats_jq_take_both, "queue take both", run_take_both, 1);
        compare(&stats_jq_peek_first, "queue peek", run_peek_first, 1);
        compare(&stats_jq_peek_b, "queue peek b", run_peek_b, 1);
        compare(&stats_jq_peek_a, "queue peek a", run_peek_a, 1);
        compare(&stats_jq_peek_both, "queue peek both", run_peek_both, 1);
    }
}

// ---- compress and uncompress's checks: the destination, its length and the answer compared (zlib's own allocations
// are real; the original's run keeps the original's zlib, which zlib.c hooks, and ours runs Chiron's) ----

static uint8_t z_src[0x400], z_packed[0x500], z_out[2][0x500];
static uint32_t z_src_len, z_packed_len, z_room;
static void zlib_sweep(void) {
    for (int round = 0; round < 4; round++) {
        z_src_len = (uint32_t)sweep_rand(0x400);
        int alphabet = 1 + sweep_rand(40);
        for (uint32_t i = 0; i < z_src_len; i++) z_src[i] = (uint8_t)('a' + sweep_rand(alphabet));
        // compress, with room for all of it or too little
        z_room = sweep_rand(3) ? sizeof z_out[0] : (uint32_t)sweep_rand(16);
        uint32_t len[2];
        int r[2];
        for (int side = 0; side < 2; side++) {
            memset(z_out[side], 0xcc, sizeof z_out[side]);
            len[side] = z_room;
            if (side) r[side] = jn_compress(z_out[side], &len[side], z_src, z_src_len);
            else hooks_nested++, r[side] = orig_jn_compress(z_out[side], &len[side], z_src, z_src_len), hooks_nested--;
        }
        if (r[0] != r[1] || len[0] != len[1] || memcmp(z_out[0], z_out[1], sizeof z_out[0]))
            hooks_mismatch(&stats_jn_compress, "(sweep: compress %u bytes into %u) answer %d, length %u; original %d, %u",
                           z_src_len, z_room, r[1], len[1], r[0], len[0]);
        // uncompress the original's packing, now and then spoilt or cut short
        z_packed_len = len[0];
        memcpy(z_packed, z_out[0], sizeof z_packed < sizeof z_out[0] ? sizeof z_packed : sizeof z_out[0]);
        if (r[0] == 0 && z_packed_len > 4 && sweep_rand(3) == 0) z_packed[2 + sweep_rand((int)z_packed_len - 2)] ^= 0x5a;
        z_room = sweep_rand(3) ? sizeof z_out[0] : (uint32_t)sweep_rand(0x40);
        for (int side = 0; side < 2; side++) {
            memset(z_out[side], 0xcc, sizeof z_out[side]);
            len[side] = z_room;
            if (side) r[side] = jn_uncompress(z_out[side], &len[side], z_packed, z_packed_len);
            else hooks_nested++, r[side] = orig_jn_uncompress(z_out[side], &len[side], z_packed, z_packed_len), hooks_nested--;
        }
        if (r[0] != r[1] || len[0] != len[1] || memcmp(z_out[0], z_out[1], sizeof z_out[0]))
            hooks_mismatch(&stats_jn_uncompress, "(sweep: uncompress %u bytes into %u) answer %d, length %u; original %d, %u",
                           z_packed_len, z_room, r[1], len[1], r[0], len[0]);
    }
}

// ---- The DirectPlay wrappers' and the player helpers' checks ----

static int da_a, da_b, da_c, da_d, da_e;
static int run_create_group(int ours) { return ours ? jn_dp_create_group(da_a) : orig_jn_dp_create_group(da_a); }
static int run_destroy_group(int ours) { return ours ? jn_dp_destroy_group(da_a) : orig_jn_dp_destroy_group(da_a); }
static int run_add_to_group(int ours) { return ours ? jn_dp_add_to_group(da_a, da_b) : orig_jn_dp_add_to_group(da_a, da_b); }
static int run_remove_from_group(int ours) {
    return ours ? jn_dp_remove_from_group(da_a, da_b) : GAME_S(0x62ee00, int, int, int)(da_a, da_b);
}
static int run_player_mark(int ours) {
    return ours ? jn_player_mark(da_a, da_b, da_c, da_d, da_e) : orig_jn_player_mark(da_a, da_b, da_c, da_d, da_e);
}
static int run_session_lock(int ours) {
    if (ours) jn_session_lock(obj + NET_OFF);
    else orig_jn_session_lock(obj + NET_OFF);
    return 0;
}
static int run_session_unlock(int ours) {
    if (ours) jn_session_unlock(obj + NET_OFF);
    else orig_jn_session_unlock(obj + NET_OFF);
    return 0;
}
static int run_players_reset(int ours) {
    if (ours) jn_players_reset(obj + NET_OFF, da_a);
    else orig_jn_players_reset(obj + NET_OFF, da_a);
    return 0;
}
static int run_player_name(int ours) {
    return norm(ours ? jn_player_name(obj + NET_OFF, da_a) : orig_jn_player_name(obj + NET_OFF, da_a));
}
static int run_enum_services(int ours) {
    return ours ? jn_enum_services(obj + NET_OFF, da_a) : orig_jn_enum_services(obj + NET_OFF, da_a);
}

// The network object (at the start of obj): random words, player ids 0..5 (some 0), flags.
static void make_net(void) {
    for (int i = 0; i < POOL_SIZE; i++) pool[i] = (uint8_t)sweep_rand(256);
    for (int i = 0; i < OBJ_SIZE; i += 4) *f32(obj, i) = sweep_rand(3) ? 0 : sweep_rand(0x10000) - 0x100;
    pool_used = 0;
    for (int i = 0; i < 16; i++) {
        *f32(obj, 0x154 + 0x58 * i) = sweep_rand(6);
        obj[0x168 + 0x58 * i] = (uint8_t)sweep_rand(8);
    }
    *f32(obj, 0xd8) = (int32_t)((uint32_t)sweep_rand(16) << 16);
    *f32(obj, 0x6e8) = sweep_rand(2);
    *word(PLAYER_RECORDS) = sweep_rand(4) ? (int32_t)(intptr_t)(obj + 0x154) : 0;
    *word(ENUM_CONTEXT) = sweep_rand(3);
}

static void dp_sweep(void) {
    for (int round = 0; round < 12; round++) {
        make_net();
        *word(DPLAY) = sweep_rand(4) ? (int32_t)(intptr_t)dp_object : 0;
        dp_answer = sweep_rand(3) ? 0 : 0x88770000 + sweep_rand(0x100);
        dp_id = sweep_rand(0x10000), dp_desc_size = 8 + 4 * sweep_rand(20);
        enum_answer = sweep_rand(2) ? 0 : 0x88770000 + sweep_rand(0x100);
        da_a = sweep_rand(7), da_b = sweep_rand(7), da_c = sweep_rand(9), da_d = sweep_rand(9), da_e = sweep_rand(9);
        mem_fail_at = 0;
        compare(&stats_jn_dp_create_group, "create group", run_create_group, 1);
        compare(&stats_jn_dp_destroy_group, "destroy group", run_destroy_group, 1);
        compare(&stats_jn_dp_add_to_group, "add to group", run_add_to_group, 1);
        compare(&stats_jn_dp_remove_from_group, "remove from group", run_remove_from_group, 1);
        compare(&stats_jn_player_mark, "player mark", run_player_mark, 1);
        compare(&stats_jn_session_lock, "session lock", run_session_lock, 0);
        compare(&stats_jn_session_unlock, "session unlock", run_session_unlock, 0);
        compare(&stats_jn_players_reset, "players reset", run_players_reset, 0);
        compare(&stats_jn_player_name, "player name", run_player_name, 1);
        compare(&stats_jn_enum_services, "enum services", run_enum_services, 1);
    }
    *word(DPLAY) = 0;
}

// ---- The player bookkeeping's checks: the callees mocked, the object's vtables made of recorders ----


// The sends (0x62f8a0, 0x62f390): the packet by its bytes.
#define MOCK_SEND(name, id)                                                                                    \
    static int(THISCALL *orig_m_##name)(void *t, const void *d, int n, int to, int flags, int wait);           \
    static struct hook_stats stats_m_##name = {"(jacknet_lib mock " #name ")"};                                \
    static int THISCALL shadow_m_##name(void *t, const void *d, int n, int to, int flags, int wait) {          \
        if (!on_sweep()) return orig_m_##name(t, d, n, to, flags, wait);                                       \
        rec(id, norm(t), norm(d), n, to, flags * 16 + wait);                                                   \
        rec(id + 1, d && n > 0 && n <= 0x1000 ? (int32_t)hash_bytes(d, n) : 0, 0, 0, 0, 0);                    \
        return send_answer;                                                                                    \
    }
static int32_t send_answer, drop_answer, pop5_answer, pop2_answer;
MOCK_SEND(send, FN_SEND)
MOCK_SEND(send_2, FN_SEND_2)
static int(THISCALL *orig_m_dp_error)(void *t, int hr);
static struct hook_stats stats_m_dp_error = {"(jacknet_lib mock dp_error)"};
static int THISCALL shadow_m_dp_error(void *t, int hr) {
    if (!on_sweep()) return orig_m_dp_error(t, hr);
    return rec(FN_DP_ERROR, norm(t), hr, 0, 0, 0);
}
static int(THISCALL *orig_m_drop)(void *t, int id, int quiet);
static struct hook_stats stats_m_drop = {"(jacknet_lib mock player_drop)"};
static int THISCALL shadow_m_drop(void *t, int id, int quiet) {
    if (!on_sweep()) return orig_m_drop(t, id, quiet);
    rec(FN_PLAYER_DROP, norm(t), id, quiet, 0, 0);
    return drop_answer;
}
static void(THISCALL *orig_m_send_players)(void *t);
static struct hook_stats stats_m_send_players = {"(jacknet_lib mock send_players)"};
static void THISCALL shadow_m_send_players(void *t) {
    if (!on_sweep()) {
        orig_m_send_players(t);
        return;
    }
    rec(FN_SEND_PLAYERS, norm(t), 0, 0, 0, 0);
}
static int(THISCALL *orig_m_addr_add)(void *t, int id);
static struct hook_stats stats_m_addr_add = {"(jacknet_lib mock addr_add)"};
static int THISCALL shadow_m_addr_add(void *t, int id) {
    if (!on_sweep()) return orig_m_addr_add(t, id);
    return rec(FN_ADDR_ADD, norm(t), id, 0, 0, 0);
}
static int(THISCALL *orig_m_addr_sort)(void *t);
static struct hook_stats stats_m_addr_sort = {"(jacknet_lib mock addr_sort)"};
static int THISCALL shadow_m_addr_sort(void *t) {
    if (!on_sweep()) return orig_m_addr_sort(t);
    return rec(FN_ADDR_SORT, norm(t), 0, 0, 0, 0);
}
static int (*orig_m_says)(int slot, const char *text, int a, int b);
static struct hook_stats stats_m_says = {"(jacknet_lib mock parse_says)"};
static int shadow_m_says(int slot, const char *text, int a, int b) {
    if (!on_sweep()) return orig_m_says(slot, text, a, b);
    return rec(FN_PARSE_SAYS, slot, norm(text), (int32_t)hash_text(text), a, b);
}
static int (*orig_m_pop5)(const char *label, const char *file, int a, int b, int c);
static struct hook_stats stats_m_pop5 = {"(jacknet_lib mock popup_5)"};
static int shadow_m_pop5(const char *label, const char *file, int a, int b, int c) {
    if (!on_sweep()) return orig_m_pop5(label, file, a, b, c);
    rec(FN_POPUP_5, norm(label), norm(file), a, b, c);
    return pop5_answer;
}
static int (*orig_m_pop2)(const char *label, const char *file, int a);
static struct hook_stats stats_m_pop2 = {"(jacknet_lib mock popup_2)"};
static int shadow_m_pop2(const char *label, const char *file, int a) {
    if (!on_sweep()) return orig_m_pop2(label, file, a);
    rec(FN_POPUP_2, norm(label), norm(file), a, 0, 0);
    // (The send asks again after a 0: the first answer is the sweep's, the later ones end it.)
    if (pop2_first >= 0) return pop2_calls++ ? 3 : pop2_first;
    return pop2_answer;
}

// The network object's vtable, the talk object's (at 0x58) and the address list's (at 0xb0) with its nodes and items.
static int32_t backlog, block_given;
static int THISCALL vn1(void *t, char *name, int id) { return rec(0x701, norm(t), norm(name), (int32_t)hash_text(name), id, 0); }
static int THISCALL vn2(void *t, char *name, int id) { return rec(0x702, norm(t), (int32_t)hash_text(name), id, 0, 0); }
static int THISCALL vn5(void *t) { return rec(0x705, norm(t), 0, 0, 0, 0); }
static int THISCALL vs8(void *t) { return rec(0x708, norm(t), 0, 0, 0, 0); }
static void *THISCALL vs34(void *t) {
    rec(0x722, norm(t), 0, 0, 0, 0);
    return block_given ? obj + 0xa00 : NULL;
}
static int THISCALL vs35(void *t, void *b) { return rec(0x723, norm(t), norm(b), 0, 0, 0); }
static int THISCALL vs37(void *t) {
    rec(0x725, norm(t), 0, 0, 0, 0);
    return backlog;
}
static int THISCALL vl1(void *t, void *item) { return rec(0x731, norm(t), norm(item), 0, 0, 0); }
static int THISCALL vi2(void *t, int flag) { return rec(0x742, norm(t), flag, 0, 0, 0); }
static int THISCALL vi33(void *t, int a, int b, int c) { return rec(0x761, norm(t), a, b, c, 0); }
static int THISCALL vb0(void *t, int flag) { return rec(0x750, norm(t), flag, 0, 0, 0); }
// (a voice's slots, the receive's: playing, stop, a block given, its queue length)
static int THISCALL vi23(void *t) { return rec(0x770, norm(t), 0, 0, 0, 0) & 1; }
static int THISCALL vi34(void *t) { return rec(0x771, norm(t), 0, 0, 0, 0); }
static int THISCALL vi35(void *t, int32_t *b) { return rec(0x772, norm(t), b[5], norm((void *)(intptr_t)b[6]), norm((void *)(intptr_t)b[8]), (int32_t)hash_bytes(b, 0x14)); }
static int THISCALL vi37(void *t) {
    rec(0x773, norm(t), 0, 0, 0, 0);
    return backlog;
}
static void *vt_net[8], *vt_sub[40], *vt_list[4], *vt_item[40], *vt_node_base[2];
static const int32_t node_vbt[2] = {0, 0x14};

// The network object for these checks: make_net's, with its vtables, an address list of `nodes` nodes (inside obj
// at 0xc00 + 0x20 k, a ring through 0xc forwards and 0x10 back, keyed by player ids), the time words near the clock
// and the talk's block at 0xa00.
static void make_net_full(int nodes) {
    make_net();
    *(void **)obj = vt_net;
    *(void **)(obj + 0x58) = vt_sub;
    *(void **)(obj + 0xb0) = vt_list;
    uint8_t *l = obj + 0xb0;
    *f32(l, 8) = 0, *f32(l, 0xc) = 0;
    *f32(l, 0x10) = nodes + (sweep_rand(5) ? 0 : 1);
    static uint8_t *items[8];
    for (int k = 0; k < nodes; k++) {
        uint8_t *n = obj + 0xc00 + 0x20 * k;
        *(const int32_t **)n = node_vbt;
        *f32(n, 4) = sweep_rand(6);
        items[k] = obj + 0xe00 + 0x10 * k;
        *(void **)items[k] = vt_item;
        *(void **)(n + 8) = sweep_rand(4) ? items[k] : NULL;
        *f32(n, 0xc) = (int32_t)(intptr_t)(obj + 0xc00 + 0x20 * ((k + 1) % nodes));
        *f32(n, 0x10) = (int32_t)(intptr_t)(obj + 0xc00 + 0x20 * ((k + nodes - 1) % nodes));
        *(void **)(n + 0x14) = vt_node_base;
    }
    if (nodes) {
        *f32(l, 8) = (int32_t)(intptr_t)(obj + 0xc00);
        *f32(l, 0xc) = (int32_t)(intptr_t)(obj + 0xc00 + 0x20 * sweep_rand(nodes));
    }
    // Our id, the host's, the count, the time words.
    *f32(obj, 0x760) = sweep_rand(6);
    *f32(obj, 0x764) = sweep_rand(3) ? sweep_rand(6) : *f32(obj, 0x760);
    *f32(obj, 0x6dc) = sweep_rand(17);
    if (sweep_rand(3) == 0) *f32(obj, 0xd8) |= 0x40000000;  // a talk being sent
    clock_now = 100000 + (uint32_t)sweep_rand(10000), clock_step = (uint32_t)sweep_rand(1500);
    *f32(obj, 0xdc) = (int32_t)(clock_now - 3000 + (uint32_t)sweep_rand(2000));
    *f32(obj, 0xe0) = 500 + sweep_rand(4000);
    for (int i = 0; i < 17; i++) {
        uint8_t *r = obj + 0x154 + 0x58 * i;
        *f32(r, 0x10) = sweep_rand(4) ? (int32_t)(clock_now - (uint32_t)sweep_rand(6000)) : 0;
        int len = sweep_rand(40);
        for (int c = 0; c < len; c++) r[0x15 + c] = (uint8_t)('a' + sweep_rand(26));
        r[0x15 + len] = 0;
    }
    // The talk's block: start and end words.
    *f32(obj, 0xa18) = (int32_t)(intptr_t)(obj + 0xa40), *f32(obj, 0xa20) = (int32_t)(intptr_t)(obj + 0xa40 + sweep_rand(64));
    // The GUID block, a password.
    *f32(obj, 0x6e8) = (int32_t)(intptr_t)(obj + 0xb80);
    strcpy((char *)obj + 0xba0, sweep_rand(2) ? "secret" : "");
    *word(SENDING) = sweep_rand(5) ? 0 : 1;
    *word(CHECKING) = sweep_rand(5) ? 0 : 1;
    backlog = sweep_rand(150), block_given = sweep_rand(4) != 0;
    send_answer = sweep_rand(3), drop_answer = sweep_rand(2), pop5_answer = sweep_rand(4), pop2_answer = sweep_rand(6);
}

static int sweep_list;
static int pa_id, pa_flags, pa_quiet, pa_bit;
static int run_tick(int ours) {
    if (ours) jn_tick(obj);
    else orig_jn_tick(obj);
    return 0;
}
static int run_tick_2(int ours) {
    if (ours) jn_tick_2(obj);
    else orig_jn_tick_2(obj);
    return 0;
}
static int run_host_bit(int ours) {
    if (ours) jn_player_host_bit(obj, pa_bit);
    else GAME_T(0x632290, void, void *, int)(obj, pa_bit);
    return 0;
}
static int run_send_players(int ours) {
    if (ours) jn_send_players(obj);
    else orig_jn_send_players(obj);
    return 0;
}
static int run_player_add(int ours) {
    const char *name = (const char *)obj + 0xb00;
    if (ours) jn_player_add(obj, name, pa_id, pa_flags);
    else orig_jn_player_add(obj, name, pa_id, pa_flags);
    return 0;
}
static int run_player_drop(int ours) { return ours ? jn_player_drop(obj, pa_id, pa_quiet) : orig_jn_player_drop(obj, pa_id, pa_quiet); }
static int run_enum_sessions(int ours) {
    void *list = sweep_list ? obj + 0xb0 : NULL;
    const char *pw = pa_quiet ? (const char *)obj + 0xba0 : NULL;
    return ours ? jn_enum_sessions(obj, list, pw) : orig_jn_enum_sessions(obj, list, pw);
}
static struct hook_stats stats_jn_player_host_bit = {"jn_player_host_bit"};

static void players_sweep(void) {
    for (int round = 0; round < 16; round++) {
        make_net_full(sweep_rand(5));
        *word(DPLAY) = sweep_rand(5) ? (int32_t)(intptr_t)dp_object : 0;
        dp_answer = sweep_rand(3) ? 0 : 0x88770000 + sweep_rand(0x100);
        pa_id = sweep_rand(7), pa_flags = sweep_rand(4), pa_quiet = sweep_rand(2), pa_bit = sweep_rand(2);
        sweep_list = sweep_rand(5) != 0;
        int len = sweep_rand(12);
        for (int c = 0; c < len; c++) obj[0xb00 + c] = (uint8_t)('A' + sweep_rand(26));
        obj[0xb00 + len] = 0;
        mem_fail_at = 0;
        clock_start = clock_now;
        compare(&stats_jn_tick, "tick", run_tick, 0);
        compare(&stats_jn_tick_2, "tick 2", run_tick_2, 0);
        compare(&stats_jn_player_host_bit, "host bit", run_host_bit, 0);
        compare(&stats_jn_send_players, "send players", run_send_players, 0);
        // A player come: the list's current node must carry an item (the original calls it unchecked).
        if (*f32(obj + 0xb0, 8)) {
            uint8_t *cur = (uint8_t *)(intptr_t)*f32(obj + 0xb0, 0xc);
            *(void **)(cur + 8) = obj + 0xe00;
            compare(&stats_jn_player_add, "player add", run_player_add, 0);
        }
        compare(&stats_jn_player_drop, "player drop", run_player_drop, 1);
        // The sessions: a list with a count has nodes (the original steps to the second unchecked).
        if (*f32(obj + 0xb0, 0x10) >= 1 && !*f32(obj + 0xb0, 8)) *f32(obj + 0xb0, 0x10) = 0;
        compare(&stats_jn_enum_sessions, "enum sessions", run_enum_sessions, 1);
    }
    *word(DPLAY) = 0;
}

// ---- The send's checks ----

// The tick it starts with (0x6320e0, hooked above) and the pump and reset it may call (0x632db0 and 0x62e010, which
// jackalnet hooks: those two mocks are in jacknet_lib_late, listed after jackalnet). The pump answers some of the
// players waited for, by a sequence both runs share.
static int side_rand(int n) {
    side_seed = side_seed * 1103515245u + 12345u;
    return n > 0 ? (int)((side_seed >> 16) % (unsigned)n) : 0;
}
static void(THISCALL *orig_m_tick_2)(void *t);
static struct hook_stats stats_m_tick_2 = {"(jacknet_lib mock tick_2)"};
static void THISCALL shadow_m_tick_2(void *t) {
    if (!on_sweep()) {
        orig_m_tick_2(t);
        return;
    }
    rec(FN_TICK_2_ADDR, norm(t), 0, 0, 0, 0);
}
static void(THISCALL *orig_m_pump)(void *t);
static struct hook_stats stats_m_pump = {"(jacknet_lib mock pump)"};
static void THISCALL shadow_m_pump(void *t) {
    if (!on_sweep()) {
        orig_m_pump(t);
        return;
    }
    rec(FN_PUMP, norm(t), 0, 0, 0, 0);
    for (int i = 0; i < 16; i++)
        if (*f32(obj, 0x15c + 0x58 * i) && side_rand(3) == 0) *f32(obj, 0x15c + 0x58 * i) = 0;
}
static void(THISCALL *orig_m_reset)(void *t);
static struct hook_stats stats_m_reset = {"(jacknet_lib mock reset)"};
static void THISCALL shadow_m_reset(void *t) {
    if (!on_sweep()) {
        orig_m_reset(t);
        return;
    }
    rec(FN_RESET, norm(t), 0, 0, 0, 0);
}
static int STD dp26(void *t, int from, int to, int flags, void *p, int size) {
    rec(0x61a, norm(t), from, to, flags, size);
    rec(0x62a, norm(p), p && size > 0 && size <= 0x1000 ? (int32_t)hash_bytes(p, size) : 0, 0, 0, 0);
    return side_rand(12) ? 0 : (int)0x88770000 + side_rand(0x100);
}

static int sa_size, sa_to, sa_flags, sa_wait, sa_data;
static int run_send(int ours) {
    const void *data = sa_data ? obj + SRC_OFF : NULL;
    return ours ? jn_send(obj, data, sa_size, sa_to, sa_flags, sa_wait) : orig_jn_send(obj, data, sa_size, sa_to, sa_flags, sa_wait);
}

static void send_sweep(void) {
    for (int round = 0; round < 24; round++) {
        make_net_full(sweep_rand(3));
        for (int i = 0; i < 0x100; i++) obj[SRC_OFF + i] = (uint8_t)sweep_rand(256);
        *word(DPLAY) = sweep_rand(8) ? (int32_t)(intptr_t)dp_object : 0;
        // The queue at 0x10c empty, with a critical section the stubs see.
        memset(obj + 0x10c, 0, 0x24);
        *f32(obj, 0x6e4) = 0x40 + sweep_rand(0x80);
        *f32(obj, 0xe4) = sweep_rand(1000);
        *f32(obj, 0xd8) = sweep_rand(6) ? 0 : 0x10000000;
        for (int i = 0; i < 16; i++) {
            uint8_t *r = obj + 0x154 + 0x58 * i;
            r[0x14] = (uint8_t)sweep_rand(4);
            *f32(r, 0xc) = 200 + sweep_rand(3000);
        }
        sa_size = sweep_rand(0x90) - 4, sa_flags = sweep_rand(3) ? sweep_rand(0x20) : sweep_rand(0x10000);
        sa_wait = sweep_rand(8), sa_data = sweep_rand(5) != 0;
        int pick = sweep_rand(4);
        sa_to = pick == 0 ? 0 : pick == 1 ? *f32(obj, 0x760) : sweep_rand(6);
        clock_step = 150 + (uint32_t)sweep_rand(2500);
        clock_start = clock_now;
        pop2_first = sweep_rand(5);
        mem_fail_at = sweep_rand(10) ? 0 : 1;
        compare(&stats_jn_send, "send", run_send, 1);
    }
    pop2_first = -1;
    *word(DPLAY) = 0;
}

// ---- The checks of the group sends, the raw send, the error text, the receive side and the callbacks ----

// Calls fn (thiscall, `nargs` stack words) with `fill` (0x40 words) under its entry stack pointer, so that both runs
// of a function reading its frame's unset words read the same ones.
int jl_stale_call(void *fn, void *self, const int32_t *args, int nargs, const uint32_t *fill);
__asm__(".text\n"
        "jl_stale_call:\n"
        "    pushl %ebp\n"
        "    movl %esp, %ebp\n"
        "    pushl %esi\n"
        "    pushl %edi\n"
        "    pushl %ebx\n"
        "    movl 20(%ebp), %ebx\n"     // nargs
        "    leal 0(,%ebx,4), %eax\n"
        "    movl %esp, %edi\n"
        "    subl %eax, %edi\n"
        "    subl $0x104, %edi\n"       // under the callee's entry stack pointer (the return address's slot)
        "    movl 24(%ebp), %esi\n"
        "    movl $0x40, %ecx\n"
        "    cld\n"
        "    rep movsl\n"
        "    movl 16(%ebp), %esi\n"
        "1:  testl %ebx, %ebx\n"
        "    jz 2f\n"
        "    pushl -4(%esi,%ebx,4)\n"
        "    decl %ebx\n"
        "    jmp 1b\n"
        "2:  movl 12(%ebp), %ecx\n"
        "    call *8(%ebp)\n"
        "    leal -12(%ebp), %esp\n"
        "    popl %ebx\n"
        "    popl %edi\n"
        "    popl %esi\n"
        "    popl %ebp\n"
        "    ret\n");

static uint32_t stale_fill[0x40];
// The words under the entry: the group sends' waiting entries (0x20..0x2f) now and then set, their intervals
// (0x30..0x3f) small numbers.
static void make_stale(void) {
    for (int i = 0; i < 0x20; i++) stale_fill[i] = (uint32_t)sweep_rand(0x10000);
    for (int i = 0x20; i < 0x30; i++) stale_fill[i] = sweep_rand(3) ? 0 : (uint32_t)(1 + sweep_rand(0x1000));
    for (int i = 0x30; i < 0x40; i++) stale_fill[i] = (uint32_t)sweep_rand(4000);
}

// EnumGroupPlayers (slot 10): the mark callback called for some of the records' ids and now and then an unknown one.
static int STD dp10(void *t, int group, void *guid, void *cb, void *ctx, int flags) {
    rec(0x60a, norm(t), group, norm(guid), norm(cb), flags);
    rec(0x61b, norm(ctx), 0, 0, 0, 0);
    for (int i = 0; i < 16; i++)
        if (side_rand(2)) ((int(STD *)(int, int, int, int, int))cb)(*f32(obj, 0x154 + 0x58 * i), 1, 0, 0, 0);
    if (!side_rand(4)) ((int(STD *)(int, int, int, int, int))cb)(1000 + side_rand(9), 1, 0, 0, 0);
    return dp_answer;
}
// DirectPlay's receive (slot 25): a few messages into the buffer, then none.
static int recv_made;  // (the receive's checks: messages of each kind, see thread_sweep)
static int STD dp25(void *t, int32_t *from, int32_t *to, int flags, uint8_t *buf, int32_t *size) {
    rec(0x619, norm(t), *from, *to, flags, *size);
    rec(0x629, norm(from), norm(to), norm(buf), norm(size), 0);
    if (recv_made) {
        if (!side_rand(5)) return (int)0x887700be;
        static const uint16_t kinds[] = {0x1, 0x5, 0x10, 0x14, 0x20, 0x24, 0x100, 0x104, 0x200, 0x204,
                                         0x2, 0x6, 0x4, 0x44, 0x80, 0x81, 0x1004, 0x0, 0x8, 0x12};
        int n = 0xc + side_rand(0x30);
        for (int i = 0; i < n; i++) buf[i] = (uint8_t)side_rand(256);
        *(uint16_t *)buf = kinds[side_rand(sizeof kinds / sizeof kinds[0])];
        int r = side_rand(17);
        *from = side_rand(6) ? *f32(obj, 0x154 + 0x58 * (r & 15)) : side_rand(3) ? 0 : 77;
        uint32_t last = (uint32_t)*f32(obj, 0x158 + 0x58 * (r & 15));
        *(uint32_t *)(buf + 4) = side_rand(4) ? last + (uint32_t)(side_rand(3) - 1) : (uint32_t)*f32(obj, 0xe4);
        *size = n;
        return 0;
    }
    if (!side_rand(3)) return (int)0x887700be;
    int n = side_rand(0x21);
    for (int i = 0; i < n; i++) buf[i] = (uint8_t)side_rand(256);
    *from = side_rand(6);
    *size = n;
    return 0;
}

static int ga_size, ga_group, ga_flags, ga_wait, ga_data;
static int run_send_group(int ours) {
    int32_t args[5] = {ga_data ? (int32_t)(intptr_t)(obj + SRC_OFF) : 0, ga_size, ga_group, ga_flags, ga_wait};
    return jl_stale_call(ours ? (void *)jn_send_group : (void *)orig_jn_send_group, obj, args, 5, stale_fill);
}
static int run_send_group4(int ours) {
    int32_t args[4] = {ga_data ? (int32_t)(intptr_t)(obj + SRC_OFF) : 0, ga_size, ga_group, ga_wait};
    return jl_stale_call(ours ? (void *)jn_send_group4 : (void *)orig_jn_send_group4, obj, args, 4, stale_fill);
}
static int run_send_raw(int ours) {
    const void *data = ga_data ? obj + SRC_OFF : NULL;
    return ours ? jn_send_raw(obj, data, ga_size, ga_group, ga_wait) : orig_jn_send_raw(obj, data, ga_size, ga_group, ga_wait);
}

static void group_sweep(void) {
    for (int round = 0; round < 32; round++) {
        make_net_full(sweep_rand(3));
        for (int i = 0; i < 0x100; i++) obj[SRC_OFF + i] = (uint8_t)sweep_rand(256);
        *word(DPLAY) = sweep_rand(8) ? (int32_t)(intptr_t)dp_object : 0;
        memset(obj + 0x10c, 0, 0x24);
        *f32(obj, 0x6e4) = 0x40 + sweep_rand(0x80);
        *f32(obj, 0xe4) = sweep_rand(1000);
        *f32(obj, 0xd8) = sweep_rand(6) ? sweep_rand(2) : 0x10000000;
        for (int i = 0; i < 16; i++) {
            uint8_t *r = obj + 0x154 + 0x58 * i;
            r[0x14] = (uint8_t)sweep_rand(4);
            *f32(r, 0xc) = 200 + sweep_rand(3000);
        }
        ga_size = sweep_rand(0x90) - 4, ga_flags = sweep_rand(3) ? sweep_rand(0x20) : sweep_rand(0x10000);
        ga_wait = sweep_rand(8), ga_data = sweep_rand(6) != 0;
        int pick = sweep_rand(4);
        ga_group = pick == 0 ? 0 : pick == 1 ? *f32(obj, 0x760) : sweep_rand(6);
        dp_answer = sweep_rand(3) ? 0 : 0x88770000 + sweep_rand(0x100);
        clock_step = 150 + (uint32_t)sweep_rand(2500);
        clock_start = clock_now;
        pop2_first = sweep_rand(5);
        mem_fail_at = sweep_rand(10) ? 0 : 1;
        make_stale();
        compare(&stats_jn_send_group, "group send", run_send_group, 1);
        compare(&stats_jn_send_group4, "group send (no flags)", run_send_group4, 1);
        compare(&stats_jn_send_raw, "raw send", run_send_raw, 1);
    }
    pop2_first = -1;
    *word(DPLAY) = 0;
}

// The error text: the popup and the set-up search mocked (jacknet_lib_mocks).
static int32_t de_hr, pop7_answer;
static int run_dp_error(int ours) { return ours ? jn_dp_error(obj, de_hr) : orig_jn_dp_error(obj, de_hr); }
static void dp_error_sweep(void) {
    int n = (int)(sizeof dp_error_texts / sizeof dp_error_texts[0]);
    for (int round = 0; round < n + 8; round++) {
        de_hr = round < n ? dp_error_texts[round].hr : (int32_t)(0x88770000 + sweep_rand(0x500));
        if (round == n) de_hr = 0;
        static const int answers[4] = {-1, 0, 1, 2};
        pop7_answer = answers[sweep_rand(4)];
        compare(&stats_jn_dp_error, "dp error", run_dp_error, 1);
    }
}

// The receive side: a queue at 0x10c of the made-up object.
static void build_queue(struct jq *q, int n) {
    q->head = NULL, q->tail = NULL;
    struct jq_node *prev = NULL;
    for (int i = 0; i < n; i++) {
        struct jq_node *node = (struct jq_node *)(pool + pool_used);
        pool_used += 0x18;
        node->a = sweep_rand(4), node->b = sweep_rand(4), node->c = sweep_rand(1000);
        node->size = sweep_rand(0x21);
        if (sweep_rand(4)) {
            node->data = pool + pool_used;
            pool_used = (pool_used + node->size + 7) & ~7;
        } else node->data = NULL;
        node->next = NULL;
        if (prev) prev->next = node;
        else q->head = node;
        prev = node;
    }
    q->tail = prev;
    q->count = n;
}
static int pr_from_ptr, pr_size_ptr, pr_from;
static int32_t *pr_out(int on, int k) { return on ? (int32_t *)(obj + OUT_OFF + 4 * k) : NULL; }
typedef void *(THISCALL *poll_p_fn)(void *, int32_t *, int32_t *);
typedef void *(THISCALL *poll_b_fn)(void *, int, int32_t *);
static int run_poll(int ours) {
    return norm(ours ? jn_poll(obj, pr_out(pr_from_ptr, 0), pr_out(pr_size_ptr, 2))
                     : orig_jn_poll(obj, pr_out(pr_from_ptr, 0), pr_out(pr_size_ptr, 2)));
}
static int run_poll_peek(int ours) {
    return norm((ours ? (poll_p_fn)jn_poll_peek : (poll_p_fn)jl_orig(0x630980))(obj, pr_out(pr_from_ptr, 0), pr_out(pr_size_ptr, 2)));
}
static int run_poll_wait(int ours) {
    return norm((ours ? (poll_p_fn)jn_poll_wait : (poll_p_fn)jl_orig(0x630a80))(obj, pr_out(pr_from_ptr, 0), pr_out(pr_size_ptr, 2)));
}
static int run_poll_peek_from(int ours) {
    return norm((ours ? (poll_b_fn)jn_poll_peek_from : (poll_b_fn)jl_orig(0x6309c0))(obj, pr_from, pr_out(pr_size_ptr, 2)));
}
static int run_poll_from(int ours) {
    return norm((ours ? (poll_b_fn)jn_poll_from : (poll_b_fn)jl_orig(0x630a40))(obj, pr_from, pr_out(pr_size_ptr, 2)));
}
static int run_poll_wait_from(int ours) {
    return norm((ours ? (poll_b_fn)jn_poll_wait_from : (poll_b_fn)jl_orig(0x630b00))(obj, pr_from, pr_out(pr_size_ptr, 2)));
}
static int run_drain(int ours) {
    if (ours) jn_drain(obj, pr_from);
    else GAME_T(0x630b80, void, void *, int)(obj, pr_from);
    return 0;
}
static uint32_t pr_seq;
static int run_seen(int ours) {
    return ours ? jn_seen(obj, pr_from, pr_seq) : GAME_T(0x632fa0, int, void *, int, uint32_t)(obj, pr_from, pr_seq);
}
static int run_player_found(int ours) {
    const int32_t *name = (const int32_t *)(obj + 0xde0);
    return ours ? jn_player_found(pr_from, 1, name, 0, NULL) : GAME_S(0x630c80, int, int, int, const int32_t *, int, void *)(pr_from, 1, name, 0, NULL);
}
static struct hook_stats stats_jn_poll_peek = {"jn_poll_peek"}, stats_jn_poll_peek_from = {"jn_poll_peek_from"},
                         stats_jn_poll_from = {"jn_poll_from"}, stats_jn_poll_wait = {"jn_poll_wait"},
                         stats_jn_poll_wait_from = {"jn_poll_wait_from"}, stats_jn_drain = {"jn_drain"},
                         stats_jn_seen = {"jn_seen"}, stats_jn_player_found = {"jn_player_found"};

static void receive_sweep(void) {
    for (int round = 0; round < 24; round++) {
        make_net();
        build_queue((struct jq *)(obj + 0x10c), sweep_rand(5));
        *word(DPLAY) = sweep_rand(6) ? (int32_t)(intptr_t)dp_object : 0;
        pr_from_ptr = sweep_rand(5) != 0, pr_size_ptr = sweep_rand(4) != 0, pr_from = sweep_rand(5);
        *f32(obj, 0x6fc) = sweep_rand(3) ? sweep_rand(3000) : 0;
        *f32(obj, 0x6e4) = sweep_rand(0x40);
        *f32(obj, 0x760) = sweep_rand(6);
        clock_now = 50000 + (uint32_t)sweep_rand(1000), clock_step = 1 + (uint32_t)sweep_rand(1500), clock_start = clock_now;
        mem_fail_at = 0;
        compare(&stats_jn_poll, "poll", run_poll, 1);
        compare(&stats_jn_poll_peek, "poll peek", run_poll_peek, 1);
        compare(&stats_jn_poll_peek_from, "poll peek from", run_poll_peek_from, 1);
        compare(&stats_jn_poll_from, "poll from", run_poll_from, 1);
        compare(&stats_jn_poll_wait, "poll wait", run_poll_wait, 1);
        compare(&stats_jn_poll_wait_from, "poll wait from", run_poll_wait_from, 1);
        if (*word(DPLAY)) compare(&stats_jn_drain, "drain", run_drain, 0);
        // The packet check: a sequence at, under or over the record's last one.
        int i = sweep_rand(16);
        uint32_t last = (uint32_t)*f32(obj, 0x158 + 0x58 * i);
        pr_seq = last + (uint32_t)(sweep_rand(3) - 1);
        if (sweep_rand(3)) pr_from = *f32(obj, 0x154 + 0x58 * i);
        compare(&stats_jn_seen, "packet seen", run_seen, 1);
        // A player enumerated (DirectPlay set; the name block's word 3 a string).
        *word(DPLAY) = (int32_t)(intptr_t)dp_object;
        dp_answer = sweep_rand(2) ? 0 : 0x88770000 + sweep_rand(0x100);
        *word(PLAYER_RECORDS) = (int32_t)(intptr_t)(obj + 0x154);
        *word(0x9bc4b8) = sweep_rand(16);
        *word(0x9be608) = sweep_rand(3) ? (int32_t)(intptr_t)obj : 0;
        int len = sweep_rand(20);
        for (int c = 0; c < len; c++) obj[0xb00 + c] = (uint8_t)('a' + sweep_rand(26));
        obj[0xb00 + len] = 0;
        *f32(obj, 0xdec) = (int32_t)(intptr_t)(obj + 0xb00);
        compare(&stats_jn_player_found, "player found", run_player_found, 1);
    }
    *word(DPLAY) = 0;
}

// The enumeration callbacks and the version check.
static int cb_guid_null;
static int run_service_found(int ours) {
    const void *guid = obj + 0xdc0;
    const char *name = (const char *)obj + 0xb00;
    return ours ? jn_service_found(guid, name, 1, 2, 3) : orig_jn_service_found(guid, name, 1, 2, 3);
}
static int run_session_found(int ours) {
    const int32_t *desc = cb_guid_null ? NULL : (const int32_t *)(obj + 0xd80);
    return ours ? jn_session_found(desc, obj + 0xf80, 4, NULL) : orig_jn_session_found(desc, obj + 0xf80, 4, NULL);
}
static int run_version_check(int ours) {
    const char *v = (const char *)obj + 0xf00;
    return ours ? jn_version_check(v) : orig_jn_version_check(v);
}
static int so_null;
static int run_service_open(int ours) {
    const uint8_t *b = so_null ? NULL : obj + 0xdb8;
    return ours ? jn_service_open(obj, b) : orig_jn_service_open(obj, b);
}
static void callback_sweep(void) {
    for (int round = 0; round < 12; round++) {
        make_net();
        memcpy(obj + 0xdc0, game_at(0x697558), 0x10);
        if (sweep_rand(2)) obj[0xdc0 + sweep_rand(0x10)] ^= (uint8_t)(1 + sweep_rand(255));
        *word(ENUM_CONTEXT) = (int32_t)(intptr_t)(obj + 0xd00);
        *word(SESSION_LIST) = (int32_t)(intptr_t)(obj + 0xd40);
        cb_guid_null = !sweep_rand(5);
        strcpy((char *)obj + 0xf00, (const char *)game_at(0x697478));
        if (sweep_rand(2)) obj[0xf00 + sweep_rand((int)strlen((char *)obj + 0xf00) + 1)] = (uint8_t)('0' + sweep_rand(10));
        compare(&stats_jn_service_found, "service found", run_service_found, 1);
        compare(&stats_jn_session_found, "session found", run_session_found, 1);
        compare(&stats_jn_version_check, "version check", run_version_check, 1);
        // A service opened: started, created, asked for its interface, its caps read (each may fail).
        so_null = !sweep_rand(8);
        exec_answer = sweep_rand(2) ? 0x20 : sweep_rand(0x15);
        create_answer = sweep_rand(4) ? 0 : 0x88770000 + sweep_rand(0x100);
        qi_answer = sweep_rand(4) ? 0 : (int32_t)0x80004002;
        caps_answer = sweep_rand(4) ? 0 : 0x88770000 + sweep_rand(0x100);
        caps_latency = sweep_rand(2) ? 0 : 1 + sweep_rand(500);
        *word(DPLAY) = sweep_rand(2) ? (int32_t)(intptr_t)dp_object : 0;
        compare(&stats_jn_service_open, "service open", run_service_open, 1);
        *word(DPLAY) = 0;
    }
}

// ---- The session's checks: join, create, the network thread and its receive ----

// The C runtime's thread calls and the session's other callees, recorded while the sweep runs.
static uintptr_t (*orig_m_begin_thread)(void *fn, unsigned stack, void *arg);
static struct hook_stats stats_m_begin_thread = {"(jacknet_lib mock _beginthread)"};
static uintptr_t shadow_m_begin_thread(void *fn, unsigned stack, void *arg) {
    if (!on_sweep()) return orig_m_begin_thread(fn, stack, arg);
    return (uintptr_t)rec(FN_BEGIN_THREAD, norm(fn), (int32_t)stack, norm(arg), 0, 0);
}
static void (*orig_m_end_thread)(void);
static struct hook_stats stats_m_end_thread = {"(jacknet_lib mock _endthread)"};
static void shadow_m_end_thread(void) {
    if (!on_sweep()) {
        orig_m_end_thread();
        return;
    }
    rec(FN_END_THREAD, 0, 0, 0, 0, 0);
}
static int (*orig_m_do_task)(void);
static struct hook_stats stats_m_do_task = {"(jacknet_lib mock do_task)"};
static int shadow_m_do_task(void) {
    if (!on_sweep()) return orig_m_do_task();
    if (++task_calls == go_ahead_at) *f32(obj, 0x6dc) = 1;  // (the thread's go-ahead comes in the wait)
    return rec(FN_DO_TASK, task_calls, 0, 0, 0, 0) & 1;
}
static void *(THISCALL *orig_m_font_ctor)(void *f);
static struct hook_stats stats_m_font_ctor = {"(jacknet_lib mock Font ctor)"};
static void *THISCALL shadow_m_font_ctor(void *f) {
    if (!on_sweep()) return orig_m_font_ctor(f);
    rec(FN_FONT_CTOR, norm(f), 0, 0, 0, 0);
    return f;
}
static void(THISCALL *orig_m_font_dtor)(void *f);
static struct hook_stats stats_m_font_dtor = {"(jacknet_lib mock Font dtor)"};
static void THISCALL shadow_m_font_dtor(void *f) {
    if (!on_sweep()) {
        orig_m_font_dtor(f);
        return;
    }
    rec(FN_FONT_DTOR, norm(f), 0, 0, 0, 0);
}
static int(THISCALL *orig_m_font_init)(void *f, const char *face, int size, int flags);
static struct hook_stats stats_m_font_init = {"(jacknet_lib mock Font init)"};
static int THISCALL shadow_m_font_init(void *f, const char *face, int size, int flags) {
    if (!on_sweep()) return orig_m_font_init(f, face, size, flags);
    return rec(FN_FONT_INIT, norm(f), (int32_t)hash_text(face), size, flags, 0);
}
static void (*orig_m_parse_num)(int slot, int value);
static struct hook_stats stats_m_parse_num = {"(jacknet_lib mock parse_num)"};
static void shadow_m_parse_num(int slot, int value) {
    if (!on_sweep()) {
        orig_m_parse_num(slot, value);
        return;
    }
    rec(FN_PARSE_NUM, slot, value, 0, 0, 0);
}
// The player add (0x632cc0, checked on its own), recorded while the session checks run.
static int session_on;
static int(THISCALL *orig_m_player_add)(void *t, const char *name, int id, int flags);
static struct hook_stats stats_m_player_add = {"(jacknet_lib mock player add)"};
static int THISCALL shadow_m_player_add(void *t, const char *name, int id, int flags) {
    if (!on_sweep() || !session_on) return orig_m_player_add(t, name, id, flags);
    return rec(FN_PLAYER_ADD, norm(t), name ? (int32_t)hash_text(name) : 0, id, flags, 0);
}
static int (*orig_m_sound_version)(void);
static struct hook_stats stats_m_sound_version = {"(jacknet_lib mock sound_version)"};
static int shadow_m_sound_version(void) {
    if (!on_sweep()) return orig_m_sound_version();
    rec(FN_SOUND_VERSION, 0, 0, 0, 0, 0);
    return sound_bits;
}

static struct hook_stats stats_jn_session_join_s = {"jn_session_join"};
static int sj_session, sj_name, sj_password;
static int run_join(int ours) {
    int32_t args[3] = {sj_session ? (int32_t)(intptr_t)(obj + (sj_session == 2 ? 0x700 : 0xa60)) : 0, sj_name ? (int32_t)(intptr_t)(obj + 0xb00) : 0,
                       sj_password ? (int32_t)(intptr_t)(obj + 0xba0) : 0};
    return norm((void *)(intptr_t)jl_stale_call(ours ? (void *)jn_session_join : (void *)orig_jn_session_join, obj, args, 3, stale_fill));
}
static int run_create(int ours) {
    const char *name = sj_name ? (char *)obj + 0xb00 : NULL, *pw = sj_password ? (char *)obj + 0xba0 : NULL;
    int players = sj_session;
    return norm(ours ? jn_session_create(obj, name, players, pw) : orig_jn_session_create(obj, name, players, pw));
}
// A session's name block or a password from the pool (the session's names are freed), or none.
static int32_t pool_text(const char *t) {
    if (sweep_rand(3)) return 0;
    char *p = (char *)pool + pool_used;
    strcpy(p, t);
    pool_used = (pool_used + (int)strlen(t) + 8) & ~7;
    return (int32_t)(intptr_t)p;
}
static void session_sweep(void) {
    session_on = 1;
    for (int round = 0; round < 32; round++) {
        make_net_full(sweep_rand(3));
        for (int i = 0; i < 0x40; i++) obj[0xb80 + i] = (uint8_t)sweep_rand(256);  // the application's GUID
        if (!sweep_rand(4)) memcpy(obj + 0x6ec, game_at(sweep_rand(2) ? 0x671800 : 0x6717f0), 0x10);
        int len = sweep_rand(12);
        for (int c = 0; c < len; c++) obj[0xb00 + c] = (uint8_t)('a' + sweep_rand(26));
        obj[0xb00 + len] = 0;
        strcpy((char *)obj + 0xb40, sweep_rand(2) ? "Planet" : "a session");
        for (int i = 0; i < 0x20; i++) obj[0xa60 + i] = (uint8_t)sweep_rand(256);
        *f32(obj, 0x704) = pool_text("old name");
        *f32(obj, 0x708) = pool_text("old password");
        *f32(obj, 0x44) = 100 + sweep_rand(3);
        *f32(obj, 0xd8) ^= sweep_rand(4) << 1 | (sweep_rand(2) << 16);
        *f32(obj, 0x6dc) = sweep_rand(3) ? 0 : 1;
        *f32(obj, 0x10) = sweep_rand(1000);
        build_queue((struct jq *)(obj + 0x10c), 0);
        sj_session = sweep_rand(4) ? 1 + sweep_rand(2) : 0, sj_name = sweep_rand(8) != 0, sj_password = sweep_rand(3) != 0;
        *word(DPLAY) = sweep_rand(8) ? (int32_t)(intptr_t)dp_object : 0;
        desc_join = 1, desc_name = sweep_rand(3) != 0, desc_answer = 0x88770000 + sweep_rand(0x100);
        int v = sweep_rand(4);
        desc_version = *f32(obj, 0x44) + (v == 1 ? 1 : v == 2 ? -1 : 0);
        dp_desc_size = 0x50, dp_id = sweep_rand(8);
        static const int32_t opens[] = {0, 0, 0, (int32_t)0x88770005, (int32_t)0x88770014};
        open_answer = opens[sweep_rand(5)];
        create_answer_dp = sweep_rand(5) ? 0 : (int32_t)0x88770000 + sweep_rand(0x100);
        caps_answer = sweep_rand(6) ? 0 : 0x88770000 + sweep_rand(0x100);
        go_ahead_at = sweep_rand(3) ? 1 + sweep_rand(6) : 0, task_calls = 0;
        clock_now = 200000 + (uint32_t)sweep_rand(1000), clock_step = 1 + (uint32_t)sweep_rand(2500), clock_start = clock_now;
        mem_fail_at = sweep_rand(6) ? 0 : 1;  // (only the first: the later blocks are used unchecked, as the original does)
        make_stale();
        compare(&stats_jn_session_join_s, "session join", run_join, 1);
        // Create: the players (from sj_session's word) under 2, 2, or more.
        sj_session = sweep_rand(5);
        mem_fail_at = sweep_rand(8) ? 0 : 1;
        compare(&stats_jn_session_join_s, "session create", run_create, 1);
        desc_join = 0;
    }
    *word(DPLAY) = 0;
    session_on = 0;
}

static struct hook_stats stats_jn_receive_s = {"jn_receive"};
static int run_receive(int ours) { return ours ? jn_receive(obj + 4) : orig_jn_receive(obj + 4); }
static int run_thread(int ours) {
    if (ours) jn_net_thread(obj + 4);
    else orig_jn_net_thread(obj + 4);
    return 0;
}
static void thread_sweep(void) {
    for (int round = 0; round < 32; round++) {
        make_net_full(sweep_rand(4));
        for (int k = 0; k < 4; k++) *(void **)(obj + 0xc00 + 0x20 * k + 8) = obj + 0xe00 + 0x10 * k;  // (every node a voice)
        if (!sweep_rand(4)) *f32(obj, 0xb8) = 0;
        build_queue((struct jq *)(obj + 0x10c), sweep_rand(3));
        build_queue((struct jq *)(obj + 0x130), sweep_rand(3));
        *f32(obj, 0x114) = sweep_rand(4) ? sweep_rand(10) : 200;
        *f32(obj, 0x6e4) = 0x40;
        *f32(obj, 0x6dc) = 1 + sweep_rand(4);
        *f32(obj, 0xe4) = sweep_rand(0x100);
        for (int i = 0; i < 16; i++) *f32(obj, 0x158 + 0x58 * i) = sweep_rand(0x100), *f32(obj, 0x15c + 0x58 * i) = sweep_rand(3) ? 0 : 1;
        // The thread block: the main thread, the events, DirectPlay, the network object, the buffer.
        for (int k = 0; k < 6; k++) *f32(obj, 4 + 4 * k) = 0x100 + k;
        *f32(obj, 4 + 0x18) = (int32_t)(intptr_t)dp_object;  // (read whenever DirectPlay is set)
        *f32(obj, 4 + 0x1c) = (int32_t)(intptr_t)obj;
        *f32(obj, 4 + 0x20) = (int32_t)(intptr_t)(obj + 0xf00);
        *word(DPLAY) = sweep_rand(8) ? (int32_t)(intptr_t)dp_object : 0;
        backlog = sweep_rand(4) ? sweep_rand(20) : 0, sound_bits = sweep_rand(4);
        recv_made = 1;
        compare(&stats_jn_receive_s, "receive", run_receive, 1);
        if (!sweep_rand(6)) *f32(obj, 4 + 0x18) = 0;  // (DirectPlay gone: the thread stops before a receive)
        compare(&stats_jn_receive_s, "network thread", run_thread, 0);
        recv_made = 0;
    }
    *word(DPLAY) = 0;
}

static void jacknet_lib_sweep(void) {
    if (!orig_jq_put || hooks_mode != HOOKS_SHADOW) return;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    rec_thread = pthread_self();
    sweep_seed = (uint32_t)*game_turn * 2654435761u + 11u;
    int32_t dplay = *word(DPLAY);
    for (int g = 0; g < N_GLOBALS; g++) memcpy(g_keep[g], game_at(globals[g].addr), globals[g].size);
    queue_sweep();
    zlib_sweep();
    dp_sweep();
    players_sweep();
    send_sweep();
    group_sweep();
    dp_error_sweep();
    receive_sweep();
    callback_sweep();
    session_sweep();
    thread_sweep();
    for (int g = 0; g < N_GLOBALS; g++) memcpy(game_at(globals[g].addr), g_keep[g], globals[g].size);
    *word(DPLAY) = dplay;
    hooks_sweeping = sweeping;
}

static void vt_init(void) __attribute__((constructor));
static void vt_init(void) {
    vt_dp[3] = (void *)dp3, vt_dp[5] = (void *)dp5, vt_dp[7] = (void *)dp7, vt_dp[8] = (void *)dp8;
    vt_dp[22] = (void *)dp22, vt_dp[31] = (void *)dp31;
    vt_dp[26] = (void *)dp26;
    vt_dp[13] = (void *)dp13, vt_dp[20] = (void *)dp20, vt_dp[29] = (void *)dp29;
    vt_dp[10] = (void *)dp10, vt_dp[25] = (void *)dp25, vt_dp[14] = (void *)dp14;
    vt_dp[4] = (void *)dp4, vt_dp[6] = (void *)dp6, vt_dp[24] = (void *)dp24;
    vt_item[23] = (void *)vi23, vt_item[34] = (void *)vi34, vt_item[35] = (void *)vi35, vt_item[37] = (void *)vi37;
    dp1_object[0] = vt_dp1;
    vt_net[1] = (void *)vn1, vt_net[2] = (void *)vn2, vt_net[5] = (void *)vn5;
    vt_sub[8] = (void *)vs8, vt_sub[34] = (void *)vs34, vt_sub[35] = (void *)vs35, vt_sub[37] = (void *)vs37;
    vt_list[1] = (void *)vl1, vt_item[2] = (void *)vi2, vt_item[33] = (void *)vi33, vt_node_base[0] = (void *)vb0;
}

#define MOCK(addr, id, ...)                                                                                  \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)shadow_m_##id, \
     (void *)shadow_m_##id, (void **)&orig_m_##id, &stats_m_##id, 1}
// An uncalled function's hook: ours in every mode, the trampoline kept for the sweep. It has stats of its own, since
// hooks.c names every hook by them (the shadow summary at exit, CHIRON_SKIP, "not replaced").
#define HOOK_LATE(addr, name, k, ...) \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)name, (void *)name, &jl_late_orig[k], \
     &(struct hook_stats){#name}}
static const struct hook jacknet_lib_hooks[] = {
    HOOK(0x6339c0, jq_init, 0x56, 0x8b, 0xf1, 0x33, 0xc0),
    HOOK(0x6339e0, jq_close, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    HOOK(0x633a50, jq_empty, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    HOOK(0x633ab0, jq_put, 0x53, 0x56, 0x8b, 0xf1, 0x57),
    HOOK(0x633d90, jq_take_b, 0x53, 0x8b, 0xd9, 0x55, 0x56),
    HOOK(0x633f70, jq_take_first, 0x55, 0x56, 0x57, 0x8b, 0xf9),
    HOOK(0x6340c0, jq_peek_b, 0x56, 0x8b, 0xf1, 0x57, 0x8d, 0x7e, 0x0c),
    HOOK(0x634200, jq_peek_first, 0x56, 0x8b, 0xf1, 0x57, 0x8d, 0x7e, 0x0c),
    HOOK(0x634280, jn_compress, 0x83, 0xec, 0x38, 0x8b, 0x4c, 0x24, 0x48),
    HOOK(0x634330, jn_uncompress, 0x83, 0xec, 0x38, 0x8b, 0x4c, 0x24, 0x48),
    HOOK(0x62ed40, jn_dp_create_group, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK(0x62edb0, jn_dp_destroy_group, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK(0x62edd0, jn_dp_add_to_group, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK(0x62ee20, jn_player_mark, 0x56, 0x8b, 0x35, 0xbc, 0xe4, 0x9b, 0x00),
    HOOK(0x631b30, jn_session_lock, 0x51, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK(0x632070, jn_session_unlock, 0x51, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK(0x632300, jn_players_reset, 0x8d, 0x81, 0x64, 0x01, 0x00, 0x00),
    HOOK(0x631a20, jn_player_name, 0x56, 0x8b, 0x74, 0x24, 0x08),
    HOOK(0x62e250, jn_enum_services, 0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0),
    HOOK(0x631a60, jn_tick, 0x53, 0x56, 0x57, 0x8b, 0xf1),
    HOOK(0x6320e0, jn_tick_2, 0x51, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK(0x62d5f0, jn_send_players, 0x83, 0xec, 0x08, 0x53, 0x55),
    HOOK(0x632cc0, jn_player_add, 0x55, 0x8b, 0x6c, 0x24, 0x0c),
    HOOK(0x632350, jn_player_drop, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),
    HOOK(0x62e420, jn_enum_sessions, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK(0x62f8a0, jn_send, 0x81, 0xec, 0xe0, 0x00, 0x00, 0x00),
    HOOK(0x62f390, jn_send_group, 0x81, 0xec, 0xe4, 0x00, 0x00, 0x00),
    HOOK(0x62eea0, jn_send_group4, 0x81, 0xec, 0xe0, 0x00, 0x00, 0x00),
    HOOK(0x630080, jn_send_raw, 0x81, 0xec, 0xe4, 0x00, 0x00, 0x00),
    HOOK(0x631ba0, jn_dp_error, 0x8b, 0x44, 0x24, 0x04, 0x3d, 0xaa, 0x00, 0x77, 0x88),
    HOOK(0x630a00, jn_poll, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK_LATE(0x630980, jn_poll_peek, 0, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK_LATE(0x6309c0, jn_poll_peek_from, 1, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK_LATE(0x630a40, jn_poll_from, 2, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK_LATE(0x630a80, jn_poll_wait, 3, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK_LATE(0x630b00, jn_poll_wait_from, 4, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK_LATE(0x630b80, jn_drain, 5, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK_LATE(0x632fa0, jn_seen, 6, 0x8d, 0x91, 0x54, 0x01, 0x00, 0x00),
    HOOK_LATE(0x630c80, jn_player_found, 7, 0x51, 0xa1, 0xb8, 0xc4, 0x9b, 0x00),
    HOOK_LATE(0x633ba0, jq_put_front, 8, 0x53, 0x56, 0x8b, 0xf1, 0x57),
    HOOK_LATE(0x633c90, jq_take_both, 9, 0x51, 0x53, 0x55, 0x8b, 0xe9),
    HOOK_LATE(0x633e80, jq_take_a, 10, 0x53, 0x8b, 0xd9, 0x55, 0x56),
    HOOK_LATE(0x634020, jq_peek_both, 11, 0x56, 0x8b, 0xf1, 0x57, 0x8d, 0x7e, 0x0c),
    HOOK_LATE(0x634160, jq_peek_a, 12, 0x56, 0x8b, 0xf1, 0x57, 0x8d, 0x7e, 0x0c),
    HOOK_LATE(0x632290, jn_player_host_bit, 13, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK_LATE(0x62ee00, jn_dp_remove_from_group, 14, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK(0x630bf0, jn_service_found, 0x56, 0x8b, 0x74, 0x24, 0x08),
    HOOK(0x630c30, jn_session_found, 0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0),
    HOOK(0x62d570, jn_version_check, 0x8b, 0x44, 0x24, 0x04, 0x68, 0x78, 0x74, 0x69, 0x00),
    HOOK(0x62e2a0, jn_service_open, 0x8b, 0x44, 0x24, 0x04, 0x56, 0x85, 0xc0),
    HOOK(0x62e540, jn_session_join, 0x6a, 0xff, 0x68, 0xf5, 0x34, 0x66, 0x00),  // push -1; push 0x6634f5
    HOOK(0x62eaa0, jn_session_create, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK(0x632740, jn_net_thread, 0x83, 0xec, 0x08, 0x53, 0x8b, 0x1d, 0x84, 0x91, 0x66, 0x00),
    HOOK(0x6327e0, jn_receive, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    // The sweep's mocks (shadow mode only; those on functions hooked above go in front of them).
    MOCK(0x62f8a0, send, 0x81, 0xec, 0xe0, 0x00, 0x00, 0x00),
    MOCK(0x631ba0, dp_error, 0x8b, 0x44, 0x24, 0x04, 0x3d, 0xaa, 0x00, 0x77, 0x88),
    MOCK(0x6320e0, tick_2, 0x51, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    MOCK(0x62f390, send_2, 0x81, 0xec, 0xe4, 0x00, 0x00, 0x00),
    MOCK(0x632350, drop, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),
    MOCK(0x62d5f0, send_players, 0x83, 0xec, 0x08, 0x53, 0x55),
    MOCK(0x5d49d0, addr_sort, 0x83, 0xec, 0x0c, 0x53, 0x56),
    MOCK(0x625ec0, says, 0x8b, 0x54, 0x24, 0x08, 0x85, 0xd2),
    MOCK(0x627200, pop5, 0x8b, 0x44, 0x24, 0x14, 0x8b, 0x4c, 0x24, 0x10),
    MOCK(0x627160, pop2, 0x8b, 0x44, 0x24, 0x0c, 0x8b, 0x4c, 0x24, 0x08),
    MOCK(0x5d4510, mem_get, 0x8b, 0x44, 0x24, 0x04, 0x50),
    MOCK(0x644ef2, free, 0x56, 0x8b, 0x74, 0x24, 0x08),
    MOCK(0x646f5d, begin_thread, 0x56, 0x57, 0x6a, 0x74, 0x6a, 0x01),
    MOCK(0x647067, end_thread, 0xa1, 0xa0, 0x5d, 0x6a, 0x00),
};

// Chained from jackalnet's sweep, and chaining zlib's in turn, which chains nethandler's (jackalnet's own `also`
// before this module).
extern struct hook_module zlib_module;
extern struct hook_module smallfn_module;
struct hook_module jacknet_lib_module = {"jacknet_lib", jacknet_lib_hooks, HOOK_COUNT(jacknet_lib_hooks), jacknet_lib_sweep,
                                         &smallfn_module, -1};

// The mocks on functions jackalnet hooks, which must chain in front of its entries (listed after jackalnet).
static const struct hook jacknet_lib_late_hooks[] = {
    MOCK(0x632db0, pump, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    MOCK(0x62e010, reset, 0x51, 0x53, 0x55, 0x56, 0x8b, 0xf1),
};
struct hook_module jacknet_lib_late_module = {"jacknet_lib_late", jacknet_lib_late_hooks, HOOK_COUNT(jacknet_lib_late_hooks), NULL,
                                              NULL, -1};

// The mocks on functions that other modules hook or may hook (the popups, the 0x400000 lists, the voice list's add):
// listed late, after netturn_mocks, so that they chain in front of every real hook at their addresses.
static int (*orig_m_pop7)(const char *a, const char *b, int c, int d);
static struct hook_stats stats_m_pop7 = {"(jacknet_lib mock popup_7)"};
static int shadow_m_pop7(const char *a, const char *b, int c, int d) {
    if (!on_sweep()) return orig_m_pop7(a, b, c, d);
    rec(FN_POPUP_7, norm(a), norm(b), c, d, 0);
    return pop7_answer;
}
static int (*orig_m_dx_setup)(void);
static struct hook_stats stats_m_dx_setup = {"(jacknet_lib mock dx_setup)"};
static int shadow_m_dx_setup(void) {
    if (!on_sweep()) return orig_m_dx_setup();
    return rec(FN_DX_SETUP, 0, 0, 0, 0, 0);
}
static int(THISCALL *orig_m_list_add)(void *t, int a);
static struct hook_stats stats_m_list_add = {"(jacknet_lib mock list add)"};
static int THISCALL shadow_m_list_add(void *t, int a) {
    if (!on_sweep()) return orig_m_list_add(t, a);
    return rec(0x401760, norm(t), a, norm((void *)(intptr_t)*f32(t, 0x1c)), norm((void *)(intptr_t)*f32(t, 0x20)), 0);
}
static int(THISCALL *orig_m_session_add)(void *t, int a);
static struct hook_stats stats_m_session_add = {"(jacknet_lib mock session add)"};
static int THISCALL shadow_m_session_add(void *t, int a) {
    if (!on_sweep()) return orig_m_session_add(t, a);
    return rec(0x401d80, norm(t), a, *f32(t, 0x1c), norm((void *)(intptr_t)*f32(t, 0x20)), (int32_t)hash_bytes((uint8_t *)t + 0x24, 0x10));
}
static const struct hook jacknet_lib_mocks_hooks[] = {
    MOCK(0x627260, pop7, 0x8b, 0x44, 0x24, 0x10, 0x8b, 0x4c, 0x24, 0x0c),
    MOCK(0x628f30, dx_setup, 0x81, 0xec, 0x48, 0x03, 0x00, 0x00),
    MOCK(0x401760, list_add, 0x55, 0x8b, 0xec, 0x51, 0x53),
    MOCK(0x401d80, session_add, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    MOCK(0x633180, addr_add, 0x6a, 0xff, 0x68, 0x64, 0x38, 0x66, 0x00),  // the voice list's add, jackdd.c's
    MOCK(0x632cc0, player_add, 0x55, 0x8b, 0x6c, 0x24, 0x0c),
    MOCK(0x5fc7f0, do_task, 0x83, 0xec, 0x38, 0xc7, 0x05, 0x9c, 0x7b, 0x9b, 0x00, 0x00, 0x00, 0x00, 0x00),
    MOCK(0x618ea0, font_ctor, 0x8b, 0xc1, 0x33, 0xc9, 0xc7, 0x00, 0xff, 0xff, 0xff, 0xff),
    MOCK(0x618ee0, font_dtor, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    MOCK(0x618f40, font_init, 0x83, 0xec, 0x74, 0x53, 0x56, 0x57),
    MOCK(0x625e30, parse_num, 0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x09),
    MOCK(0x4c5fe0, sound_version, 0xa1, 0x78, 0xdb, 0x90, 0x00),
};
struct hook_module jacknet_lib_mocks_module = {"jacknet_lib_mocks", jacknet_lib_mocks_hooks, HOOK_COUNT(jacknet_lib_mocks_hooks),
                                               NULL, NULL, -1};
