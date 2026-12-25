// The Jackal network object's single-player paths: its reset (0x62e010), Alpha's close in front of it (0x4e25b0),
// the two ticks the message pump gives it (0x62d5b0, 0x62d5d0), its handler for the DirectPlay system messages
// (0x632db0, the pump's message 0x402) and the talk keys (0x62df20, 0x62df70, 0x62dfc0). Reimplemented from
// terranx.exe 2.0's disassembly; neither OpenSMACX nor Thinker has them. (tasks.c and winplumb.c call the ticks,
// the handler and the keys the "key recorder": the object at 0x9be608 is the network object, the NetDaemon at
// 0x93cd90, whose words 0x48 and 0x4c are two keys that start a talk to the players named by 0x50 and 0x54 and stop
// it when let go.)
//
// The network object begins with the Jackal class's words: handles at 8..0x18, a critical section at 0x2c (made
// once 0x28 is set), an object at 0x58 with a vtable of its own, a list at 0xb0 (the one 0x402550's kind of list,
// see strings.c), three message queues at 0xe8, 0x10c and 0x130 (0x633a50 empties one, 0x633f70 takes the next
// message), sixteen player records of 0x58 bytes at 0x154 and three heap blocks at 0x6e0, 0x704 and 0x708. The
// DirectPlay object is the global 0x9be600; Chiron never makes one, so every function here takes its
// single-player path: the reset clears the words and empties the queues, the ticks and the handler return at
// once, a talk key answers 7.
//
// - Alpha's close (0x4e25b0) clears the eight players' words at 0x78c (0x19c apart) and 0x768, then jumps to the
//   reset.
// - The reset (0x62e010) calls slot 5 of the object at 0x58, sets the timeout 0xe0 to 20000 and clears 0x760,
//   0x764, 0xdc, 0x6dc; with a DirectPlay object it closes and releases it under the critical section (the thread
//   told by the event 0x14, Sleep(0) between), then deletes the critical section if made, closes the handles,
//   frees the blocks, clears the player records, takes every entry off the list (the list's slot 1 told, the item
//   and the node deleted through their vtables), empties the queues, clears 0x6ec..0x6fb and sets 0xe4 to 1.
// - The ticks call 0x631a60 and 0x6320e0 on the object when there is one and a DirectPlay object.
// - The handler takes each message from the queue at 0x130 into 0x9bc4bc: one from a player (a sender) with flag
//   0x80 goes to 0x632350, with flag 0x10 each of its records to 0x632cc0; a system message (no sender) of kind 3
//   (a player made) asks DirectPlay for the player's data (slot 21, into 0x9be4ec) and hands it to 0x632cc0, kind 5
//   (a player gone) goes to 0x632350, 0x31 (the session lost) calls the object's slot 4 and the reset, 0x102 sets
//   the player record's byte 0x14 and 0x103 calls the object's slot 3.
// - The talk keys: without a DirectPlay object 7; otherwise, unless a talk is on (0xd8 bits 0x60000000), the mode
//   (0 or 1 into 0x54) and the players (0xd4) set, slot 36 of the object at 0x58 called and the bit 0x20000000 set.
//   The stop, with that bit set, calls slot 8 of the object at 0x58, clears the bit and sends 0x62f8a0(0, 0,
//   players, 0x200, 0).
//
// Every callee is reached at the game's address, the imports through the import table, the vtables as the
// original reads them.
//
// Checks. The reset and the handler touch critical sections, events, handles, DirectPlay and the heap, and the game
// calls these functions on the one network object, so in shadow mode the game's calls run the original (counted)
// and the sweep (chained from netwrap's) checks Chiron's on a made-up object: the original and ours each run from
// the same made-up object and globals, with the object's vtables, the DirectPlay object's and the list's nodes and
// items made of recorder stubs, the callees above (and free, for the object's blocks) mocked by shadow-only hooks,
// and the six kernel32 imports swapped in the import table while the sweep thread runs; the two runs' calls, the
// object and the globals are compared. The load scenes check the game's own reset (a state region over the daemon).
// Where ours differs, in what no one sees: the original's answers are leftover registers (the reset's is the
// memset's, a tick's without an object whatever eax held); ours return 0 or nothing there.
#include "jackalnet.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "hooks.h"

#define STD __attribute__((stdcall))

enum {
    DPLAY = 0x9be600,     // the DirectPlay object, or NULL (always in Chiron)
    NET_OBJECT = 0x9be608,
    MSG = 0x9bc4bc,       // the message taken from the queue
    MSG_KIND = 0x9bc4bc, MSG_FLAG = 0x9bc4c0, MSG_PLAYER = 0x9bc4c4, MSG_DATA = 0x9bc4c8, MSG_DATA2 = 0x9bc4cc,
    MSG_NAME = 0x9bc4d4,
    PLAYER_DATA = 0x9be4ec, PLAYER_DATA_ID = 0x9be4f8,
    IMP_SLEEP = 0x66912c, IMP_CLOSE_HANDLE = 0x66914c, IMP_DELETE_CS = 0x669170, IMP_LEAVE_CS = 0x669174,
    IMP_SET_EVENT = 0x669178, IMP_ENTER_CS = 0x66917c,
    FN_RESET = 0x62e010, FN_TICK = 0x631a60, FN_TICK_2 = 0x6320e0, FN_TALK_SEND = 0x62f8a0, FN_QUEUE_GET = 0x633f70,
    FN_QUEUE_EMPTY = 0x633a50, FN_PLAYER_GONE = 0x632350, FN_PLAYER_DATA = 0x632cc0, FN_FREE = 0x644ef2,
    FN_MEMSET = 0x6465f0,
};

static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static int32_t *f32(void *o, int off) { return (int32_t *)((uint8_t *)o + off); }
static void **vtable(void *o) { return *(void ***)o; }
static void *import(uint32_t slot) { return *(void **)game_at(slot); }
static void cs_enter(void *cs) { ((void(STD *)(void *))import(IMP_ENTER_CS))(cs); }
static void cs_leave(void *cs) { ((void(STD *)(void *))import(IMP_LEAVE_CS))(cs); }
static void queue_empty(void *q) { ((void(THISCALL *)(void *))game_at(FN_QUEUE_EMPTY))(q); }
static void game_free_block(void *p) { ((void (*)(void *))game_at(FN_FREE))(p); }

// 0x4e25b0: Alpha's close of the network object (the NetDaemon), then its reset.
void THISCALL alpha_net_close(void *d) {
    for (int i = 0; i < 8; i++) *f32(d, 0x78c + 0x19c * i) = 0;
    *f32(d, 0x768) = 0;
    ((void(THISCALL *)(void *))game_at(FN_RESET))(d);
}

// 0x62e010: the network object reset (see the header).
void THISCALL jackal_reset(void *o) {
    uint8_t *b = o;
    void *sub = b + 0x58;
    ((void(THISCALL *)(void *))vtable(sub)[5])(sub);
    *f32(o, 0xe0) = 0x4e20;
    *f32(o, 0x760) = 0, *f32(o, 0x764) = 0, *f32(o, 0xdc) = 0, *f32(o, 0x6dc) = 0;
    if (*word(DPLAY)) {
        void *cs = b + 0x2c;
        cs_enter(cs);
        ((int(STD *)(void *))import(IMP_SET_EVENT))((void *)(intptr_t)*f32(o, 0x14));
        void *dp = (void *)(intptr_t)*word(DPLAY);
        ((int(STD *)(void *))vtable(dp)[4])(dp);
        dp = (void *)(intptr_t)*word(DPLAY);
        ((int(STD *)(void *))vtable(dp)[2])(dp);
        *word(DPLAY) = 0;
        *f32(o, 0x1c) = 0;
        cs_leave(cs);
        ((void(STD *)(int))import(IMP_SLEEP))(0);
        cs_enter(cs);
        cs_leave(cs);
        *f32(o, 0x20) = 0, *f32(o, 0x24) = 0, *f32(o, 4) = 0;
    }
    if (*f32(o, 0x28)) {
        *f32(o, 0x28) = 0;
        ((void(STD *)(void *))import(IMP_DELETE_CS))(b + 0x2c);
    }
    for (int off = 8; off <= 0x18; off += 4) {
        if (!*f32(o, off)) continue;
        ((int(STD *)(void *))import(IMP_CLOSE_HANDLE))((void *)(intptr_t)*f32(o, off));
        *f32(o, off) = 0;
    }
    static const int blocks[3] = {0x704, 0x708, 0x6e0};
    for (int i = 0; i < 3; i++) {
        if (!*f32(o, blocks[i])) continue;
        game_free_block((void *)(intptr_t)*f32(o, blocks[i]));
        *f32(o, blocks[i]) = 0;
    }
    *f32(o, 0x6e4) = 0;
    *f32(o, 0x6fc) = 0xc8;
    *f32(o, 0xd8) = 0;
    for (int i = 0; i < 16; i++) {
        uint8_t *p = b + 0x158 + 0x58 * i;
        *f32(p, -4) = 0, *f32(p, 0) = 0, *f32(p, 4) = 0;
        p[0x10] = 0;
    }
    // The list: every node taken off (the list told, its item deleted), the count read again each time.
    uint8_t *l = b + 0xb0;
    if (*f32(l, 8)) {
        for (int n = 0; n < *f32(l, 0x10); n++) {
            uint8_t *node = (uint8_t *)(intptr_t)*f32(l, 8);
            *f32(l, 0xc) = *f32(node, 0xc);
            void *item = (void *)(intptr_t)*f32(node, 8);
            ((void(THISCALL *)(void *, void *))vtable(l)[1])(l, item);
            if (item) ((void(THISCALL *)(void *, int))vtable(item)[2])(item, 1);
            node = (uint8_t *)(intptr_t)*f32(l, 8);
            *f32(node, 8) = 0;
            node = (uint8_t *)(intptr_t)*f32(l, 8);
            if (node) {
                uint8_t *base = node + ((const int32_t *)vtable(node))[1];
                ((void(THISCALL *)(void *, int))vtable(base)[0])(base, 1);
            }
            *f32(l, 8) = *f32(l, 0xc);
        }
        *f32(l, 8) = 0, *f32(l, 0x14) = 0, *f32(l, 0x10) = 0;
    }
    *f32(o, 0xd4) = 0, *f32(o, 0xd8) = 0;
    queue_empty(b + 0xe8);
    queue_empty(b + 0x10c);
    queue_empty(b + 0x130);
    ((void *(*)(void *, int, size_t))game_at(FN_MEMSET))(b + 0x6ec, 0, 0x10);
    *f32(o, 0xe4) = 1;
    *f32(o, 0x48) = 0, *f32(o, 0x4c) = 0, *f32(o, 0x50) = 0, *f32(o, 0x54) = 0;
}

// 0x62d5b0 and 0x62d5d0: the pump's two ticks of the network object.
static int tick(uint32_t fn) {
    void *o = (void *)(intptr_t)*word(NET_OBJECT);
    if (!o || !*word(DPLAY)) return 0;
    return ((int(THISCALL *)(void *))game_at(fn))(o);
}
int jackal_tick(void) { return tick(FN_TICK); }
int jackal_tick_2(void) { return tick(FN_TICK_2); }

// The next message from the queue at 0x130 into 0x9bc4bc; *from is its sender (0 for DirectPlay's own).
static int next_message(uint8_t *o, int32_t *from) {
    return ((int(THISCALL *)(void *, void *, int32_t *, void *, void *))game_at(FN_QUEUE_GET))(o + 0x130, game_at(MSG), from,
                                                                                              NULL, NULL);
}
static void player_gone(void *o, int player) { ((void(THISCALL *)(void *, int, int))game_at(FN_PLAYER_GONE))(o, player, 1); }
static void player_data(void *o, void *data, int player, int extra) {
    ((void(THISCALL *)(void *, void *, int, int))game_at(FN_PLAYER_DATA))(o, data, player, extra);
}

// 0x632db0: the system messages and the players' own (see the header). Answers 0.
int THISCALL jackal_system_messages(void *net) {
    uint8_t *o = net;
    if (!*word(DPLAY)) return 0;
    int32_t from;
    if (!next_message(o, &from)) return 0;
    do {
        if (from) {
            uint8_t flags = *(uint8_t *)game_at(MSG_KIND);
            if (flags & 0x80) player_gone(o, *word(MSG_PLAYER));
            else if (flags & 0x10) {
                for (int i = 0; i < *(uint8_t *)game_at(MSG_PLAYER); i++) {
                    int32_t *r = word(MSG_DATA + 0x28 * i);
                    player_data(o, r + 1, r[0], r[9]);
                }
            }
        } else {
            int32_t kind = *word(MSG_KIND);
            if (kind == 3) {
                if (*f32(o, 0x760) == *f32(o, 0x764) && *word(MSG_FLAG) == 1) {
                    void *dp = (void *)(intptr_t)*word(DPLAY);
                    int32_t size = 0x100;
                    ((int(STD *)(void *, int, void *, int32_t *))vtable(dp)[21])(dp, *word(MSG_PLAYER), game_at(PLAYER_DATA), &size);
                    const uint8_t *p = (const uint8_t *)(intptr_t)*word(MSG_DATA2);
                    player_data(o, (void *)(intptr_t)*word(PLAYER_DATA_ID), *word(MSG_PLAYER), p ? *p : 0);
                }
            } else if (kind == 5) {
                if (*word(MSG_FLAG) == 1) player_gone(o, *word(MSG_PLAYER));
            } else if (kind == 0x31) {
                ((void(THISCALL *)(void *))vtable(o)[4])(o);
                ((void(THISCALL *)(void *))game_at(FN_RESET))(o);
            } else if (kind == 0x102) {
                int i = 0;
                while (i < 16 && *f32(o, 0x154 + 0x58 * i) != *word(MSG_PLAYER)) i++;
                const uint8_t *p = (const uint8_t *)(intptr_t)*word(MSG_DATA);
                if (i < 16 && p) o[0x168 + 0x58 * i] = *p;
            } else if (kind == 0x103)
                ((void(THISCALL *)(void *, int, int))vtable(o)[3])(o, *word(MSG_NAME), *word(MSG_PLAYER));
        }
    } while (next_message(o, &from));
    return 0;
}

// 0x62df20 and 0x62df70: a talk key pressed (mode 0 or 1, to the players `to`): 7 without DirectPlay, else 0.
static int talk_start(uint8_t *o, int to, int mode) {
    if (!*word(DPLAY)) return 7;
    if (!(*f32(o, 0xd8) & 0x60000000)) {
        *f32(o, 0x54) = mode;
        *f32(o, 0xd4) = to;
        void *sub = o + 0x58;
        ((void(THISCALL *)(void *))vtable(sub)[36])(sub);
        *f32(o, 0xd8) |= 0x20000000;
    }
    return 0;
}
int THISCALL jackal_talk_start(void *net, int to) { return talk_start(net, to, 0); }
int THISCALL jackal_talk_start_2(void *net, int to) { return talk_start(net, to, 1); }

// 0x62dfc0: the talk key let go.
void THISCALL jackal_talk_stop(void *net) {
    uint8_t *o = net;
    if (!(*f32(o, 0xd8) & 0x20000000)) return;
    void *sub = o + 0x58;
    ((void(THISCALL *)(void *))vtable(sub)[8])(sub);
    int32_t to = *f32(o, 0xd4);
    *f32(o, 0xd8) &= ~0x20000000;
    ((void(THISCALL *)(void *, int, int, int, int, int))game_at(FN_TALK_SEND))(o, 0, 0, to, 0x200, 0);
}

// ---- Shadow mode: the game's calls run the original; the sweep checks ours on a made-up object ----

extern struct hook_module jackalnet_module;
#define JN (&jackalnet_module)
SHADOW_PASS_T(JN, void, alpha_net_close, (void *d), (d))
SHADOW_PASS_T(JN, void, jackal_reset, (void *o), (o))
SHADOW_PASS(JN, int, jackal_tick, (void), ())
SHADOW_PASS(JN, int, jackal_tick_2, (void), ())
SHADOW_PASS_T(JN, int, jackal_system_messages, (void *o), (o))
SHADOW_PASS_T(JN, int, jackal_talk_start, (void *o, int to), (o, to))
SHADOW_PASS_T(JN, int, jackal_talk_start_2, (void *o, int to), (o, to))
SHADOW_PASS_T(JN, void, jackal_talk_stop, (void *o), (o))

// The made-up object (large enough for Alpha's words at 0x78c..0x12d3), and what each run starts from.
enum { OBJ_SIZE = 0x1400 };
static uint8_t obj[OBJ_SIZE], obj_start[OBJ_SIZE], obj_after[OBJ_SIZE];
// The globals the functions read and write: DirectPlay's and the object's words, the message, the player's data.
static const struct {
    uint32_t addr, size;
} globals[] = {{DPLAY, 0xc}, {MSG, 0x100}, {PLAYER_DATA, 0x20}};
static uint8_t globals_keep[3][0x100], globals_start[3][0x100], globals_after[3][0x100];

// The recorder: every stub's and mock's call, with pointers into the object as offsets.
struct rec {
    uint32_t id;
    int32_t a[5];
};
enum { REC_MAX = 256 };
static struct rec rec_log[2][REC_MAX];
static int rec_n[2], rec_side, recording;
static pthread_t rec_thread;
static int32_t norm(const void *p) {
    uintptr_t u = (uintptr_t)p;
    if (u >= (uintptr_t)obj && u < (uintptr_t)obj + OBJ_SIZE) return (int32_t)(0x40000000 + (u - (uintptr_t)obj));
    return (int32_t)u;
}
static int on_sweep(void) { return recording && pthread_equal(pthread_self(), rec_thread); }
static int32_t rec(uint32_t id, int32_t a0, int32_t a1, int32_t a2, int32_t a3, int32_t a4) {
    int n = rec_n[rec_side];
    if (n < REC_MAX) rec_log[rec_side][n] = (struct rec){id, {a0, a1, a2, a3, a4}};
    rec_n[rec_side] = n + 1;
    return (int32_t)((id * 31u + (uint32_t)n) & 0x7fff);
}

// The vtables' stubs.
static int THISCALL st_obj3(void *t, int a, int b) { return rec(0x103, norm(t), a, b, 0, 0); }
static int THISCALL st_obj4(void *t) { return rec(0x104, norm(t), 0, 0, 0, 0); }
static int THISCALL st_sub5(void *t) { return rec(0x205, norm(t), 0, 0, 0, 0); }
static int THISCALL st_sub8(void *t) { return rec(0x208, norm(t), 0, 0, 0, 0); }
static int THISCALL st_sub36(void *t) { return rec(0x224, norm(t), 0, 0, 0, 0); }
static int STD st_dp2(void *t) { return rec(0x302, norm(t), 0, 0, 0, 0); }
static int STD st_dp4(void *t) { return rec(0x304, norm(t), 0, 0, 0, 0); }
static int STD st_dp21(void *t, int player, void *data, int32_t *size) {
    for (int i = 0; i < 0x20; i++) ((uint8_t *)data)[i] = (uint8_t)(player * 7 + i);
    return rec(0x315, norm(t), player, norm(data), *size, 0);
}
static int THISCALL st_list1(void *t, void *item) { return rec(0x401, norm(t), norm(item), 0, 0, 0); }
static int THISCALL st_item2(void *t, int flag) { return rec(0x402, norm(t), flag, 0, 0, 0); }
static int THISCALL st_node0(void *t, int flag) { return rec(0x403, norm(t), flag, 0, 0, 0); }
static void *vt_obj[8] = {0, 0, 0, (void *)st_obj3, (void *)st_obj4};
static void *vt_sub[40];
static void *vt_dp[24];
static void *vt_list[4] = {0, (void *)st_list1};
static void *vt_item[4] = {0, 0, (void *)st_item2};
static void *vt_node_base[2] = {(void *)st_node0};
static const int32_t node_vbt[2] = {0, 0x14};
static void *dp_object[1] = {vt_dp};
// Nodes of the object's list (made inside the object, so that their words are compared) and their items.
static uint8_t items[4][8];

// The mocks at the game's addresses (shadow-only hooks).
#define MOCK_T0(name, id)                                                       \
    static int(THISCALL *orig_m_##name)(void *t);                               \
    static struct hook_stats stats_m_##name = {"(jackalnet mock " #name ")"};    \
    static int THISCALL shadow_m_##name(void *t) {                              \
        if (!on_sweep()) return orig_m_##name(t);                               \
        return rec(id, norm(t), 0, 0, 0, 0);                                    \
    }
MOCK_T0(tick, FN_TICK)
MOCK_T0(tick_2, FN_TICK_2)
MOCK_T0(queue_empty, FN_QUEUE_EMPTY)
// The reset, as the handler and Alpha's close call it (the reset's own check calls it directly).
static int reset_mocked;
static void(THISCALL *orig_m_reset)(void *t);
static struct hook_stats stats_m_reset = {"(jackalnet mock reset)"};
static void THISCALL shadow_m_reset(void *t) {
    if (!on_sweep() || !reset_mocked) {
        orig_m_reset(t);
        return;
    }
    rec(FN_RESET, norm(t), 0, 0, 0, 0);
}
static int(THISCALL *orig_m_talk_send)(void *t, int a, int b, int c, int d, int e);
static struct hook_stats stats_m_talk_send = {"(jackalnet mock talk_send)"};
static int THISCALL shadow_m_talk_send(void *t, int a, int b, int c, int d, int e) {
    if (!on_sweep()) return orig_m_talk_send(t, a, b, c, d, e);
    return rec(FN_TALK_SEND, norm(t), a, b, c, d * 16 + e);
}
static int(THISCALL *orig_m_gone)(void *t, int a, int b);
static struct hook_stats stats_m_gone = {"(jackalnet mock player_gone)"};
static int THISCALL shadow_m_gone(void *t, int a, int b) {
    if (!on_sweep()) return orig_m_gone(t, a, b);
    return rec(FN_PLAYER_GONE, norm(t), a, b, 0, 0);
}
static int(THISCALL *orig_m_data)(void *t, void *p, int a, int b);
static struct hook_stats stats_m_data = {"(jackalnet mock player_data)"};
static int THISCALL shadow_m_data(void *t, void *p, int a, int b) {
    if (!on_sweep()) return orig_m_data(t, p, a, b);
    return rec(FN_PLAYER_DATA, norm(t), norm(p), a, b, 0);
}
// The queue: the sweep's script of messages, each copied into the message buffer with its sender.
struct script_msg {
    int32_t from;
    int32_t words[8];
};
static struct script_msg script[6];
static int script_n, script_at;
static int(THISCALL *orig_m_get)(void *q, void *buf, int32_t *from, void *a, void *b);
static struct hook_stats stats_m_get = {"(jackalnet mock queue_get)"};
static int THISCALL shadow_m_get(void *q, void *buf, int32_t *from, void *a, void *b) {
    if (!on_sweep()) return orig_m_get(q, buf, from, a, b);
    rec(FN_QUEUE_GET, norm(q), norm(buf), from != NULL, a != NULL, b != NULL);
    if (script_at >= script_n) return 0;
    memcpy(buf, script[script_at].words, sizeof script[script_at].words);
    if (from) *from = script[script_at].from;
    script_at++;
    return 1;
}
// free, for the object's made-up blocks (the heap guard is not counting: the sweep protects no state).
static uint8_t fake_blocks[3][16];
static void (*orig_m_free)(void *p);
static struct hook_stats stats_m_free = {"(jackalnet mock free)"};
static void shadow_m_free(void *p) {
    if (on_sweep() && (uint8_t *)p >= (uint8_t *)fake_blocks && (uint8_t *)p < (uint8_t *)fake_blocks + sizeof fake_blocks) {
        rec(FN_FREE, norm(p), 0, 0, 0, 0);
        return;
    }
    orig_m_free(p);
}

// The six imports, swapped in the import table while the sweep runs (other threads go on to the real ones).
static void *real_imports[6];
static const uint32_t import_slots[6] = {IMP_ENTER_CS, IMP_LEAVE_CS, IMP_DELETE_CS, IMP_SET_EVENT, IMP_SLEEP, IMP_CLOSE_HANDLE};
#define IMPORT_STUB(i, name)                                              \
    static int STD imp_##name(void *a) {                                  \
        if (!on_sweep()) return ((int(STD *)(void *))real_imports[i])(a); \
        return rec(0x500 + i, norm(a), 0, 0, 0, 0) & 1;                   \
    }
IMPORT_STUB(0, enter)
IMPORT_STUB(1, leave)
IMPORT_STUB(2, delete)
IMPORT_STUB(3, set_event)
IMPORT_STUB(4, sleep)
IMPORT_STUB(5, close)
static void imports_swap(int on) {
    void *stubs[6] = {(void *)imp_enter, (void *)imp_leave, (void *)imp_delete, (void *)imp_set_event, (void *)imp_sleep,
                      (void *)imp_close};
    for (int i = 0; i < 6; i++) {
        void **slot = game_at(import_slots[i]);
        if (on) real_imports[i] = *slot, *slot = stubs[i];
        else *slot = real_imports[i];
    }
}

static uint32_t sweep_seed;
static int sweep_rand(int n) {
    sweep_seed = sweep_seed * 1103515245u + 12345u;
    return n > 0 ? (int)((sweep_seed >> 16) % (unsigned)n) : 0;
}

// The made-up object: random words, its vtables, the sub-object's, and a list of `nodes` nodes made inside it.
static void make_object(int nodes) {
    for (int i = 0; i < OBJ_SIZE; i += 4) *f32(obj, i) = sweep_rand(3) ? 0 : sweep_rand(0x10000) - 0x100;
    *(void **)obj = vt_obj;
    *(void **)(obj + 0x58) = vt_sub;
    *(void **)(obj + 0xb0) = vt_list;
    // The player records' ids, some of them the message's player.
    for (int i = 0; i < 16; i++) *f32(obj, 0x154 + 0x58 * i) = sweep_rand(6);
    // The handles and blocks: set or not.
    for (int off = 8; off <= 0x18; off += 4) *f32(obj, off) = sweep_rand(2) ? 0 : 0x100 + off;
    static const int blocks[3] = {0x704, 0x708, 0x6e0};
    for (int i = 0; i < 3; i++) *f32(obj, blocks[i]) = sweep_rand(2) ? 0 : (int32_t)(intptr_t)fake_blocks[i];
    *f32(obj, 0x28) = sweep_rand(2);
    *f32(obj, 0xd8) = (int32_t)((uint32_t)sweep_rand(8) << 28);
    // The list: nodes at 0x800 + 0x20 * k inside the object, a ring through 0xc, each with an item (or none).
    *f32(obj, 0xb8) = 0;
    *f32(obj, 0xc0) = nodes + sweep_rand(2);  // a count one past the ring now and then
    for (int k = 0; k < nodes; k++) {
        uint8_t *n = obj + 0x800 + 0x20 * k;
        *(const int32_t **)n = node_vbt;
        *(void **)(n + 0x14) = vt_node_base;
        *(void **)(n + 8) = sweep_rand(4) ? (void *)items[k] : NULL;
        *(void **)items[k] = vt_item;
        *f32(n, 0xc) = (int32_t)(intptr_t)(obj + 0x800 + 0x20 * ((k + 1) % nodes));
        if (k == 0) *f32(obj, 0xb8) = (int32_t)(intptr_t)n;
    }
    if (!nodes && sweep_rand(2)) *f32(obj, 0xb8) = 0;
}

// One function: the original and ours from the same object and globals, compared.
typedef int (*run_fn)(int ours);
static void compare(struct hook_stats *s, const char *what, run_fn run, int compare_answer) {
    memcpy(obj_start, obj, OBJ_SIZE);
    for (int g = 0; g < 3; g++) memcpy(globals_start[g], game_at(globals[g].addr), globals[g].size);
    int answers[2];
    for (int side = 0; side < 2; side++) {
        memcpy(obj, obj_start, OBJ_SIZE);
        for (int g = 0; g < 3; g++) memcpy(game_at(globals[g].addr), globals_start[g], globals[g].size);
        rec_side = side, rec_n[side] = 0, script_at = 0;
        recording = 1;
        imports_swap(1);
        answers[side] = run(side);
        imports_swap(0);
        recording = 0;
        if (!side) {
            memcpy(obj_after, obj, OBJ_SIZE);
            for (int g = 0; g < 3; g++) memcpy(globals_after[g], game_at(globals[g].addr), globals[g].size);
        }
    }
    // (Ours' globals compared below, then the starting ones put back: the next check starts from what the sweep set.)
    uint8_t globals_ours[3][0x100];
    for (int g = 0; g < 3; g++) {
        memcpy(globals_ours[g], game_at(globals[g].addr), globals[g].size);
        memcpy(game_at(globals[g].addr), globals_start[g], globals[g].size);
    }
    char diff[160] = "";
    if (compare_answer && answers[0] != answers[1])
        snprintf(diff, sizeof diff, "answer %d, original %d", answers[1], answers[0]);
    else if (rec_n[0] != rec_n[1])
        snprintf(diff, sizeof diff, "%d calls, original %d", rec_n[1], rec_n[0]);
    else {
        for (int i = 0; i < rec_n[0] && i < REC_MAX && !diff[0]; i++)
            if (memcmp(&rec_log[0][i], &rec_log[1][i], sizeof(struct rec)))
                snprintf(diff, sizeof diff, "call %d: %#x (%#x, %d, %d), original %#x (%#x, %d, %d)", i, rec_log[1][i].id,
                         rec_log[1][i].a[0], rec_log[1][i].a[1], rec_log[1][i].a[2], rec_log[0][i].id, rec_log[0][i].a[0],
                         rec_log[0][i].a[1], rec_log[0][i].a[2]);
        for (int i = 0; i < OBJ_SIZE && !diff[0]; i++)
            if (obj[i] != obj_after[i]) snprintf(diff, sizeof diff, "object byte %#x: %#x, original %#x", i, obj[i], obj_after[i]);
        for (int g = 0; g < 3 && !diff[0]; g++)
            for (uint32_t i = 0; i < globals[g].size; i++)
                if (globals_ours[g][i] != globals_after[g][i]) {
                    snprintf(diff, sizeof diff, "global %#x differs", globals[g].addr + i);
                    break;
                }
    }
    if (diff[0]) hooks_mismatch(s, "(sweep: %s) %s", what, diff);
    memcpy(obj, obj_start, OBJ_SIZE);  // (and the next check starts from the same object)
}

static int talk_to;
static int run_reset(int ours) {
    if (ours) jackal_reset(obj);
    else orig_jackal_reset(obj);
    return 0;
}
static int run_close(int ours) {
    reset_mocked = 1;
    if (ours) alpha_net_close(obj);
    else orig_alpha_net_close(obj);
    reset_mocked = 0;
    return 0;
}
static int run_tick(int ours) { return ours ? jackal_tick() : orig_jackal_tick(); }
static int run_tick_2(int ours) { return ours ? jackal_tick_2() : orig_jackal_tick_2(); }
static int run_talk(int ours) { return ours ? jackal_talk_start(obj, talk_to) : orig_jackal_talk_start(obj, talk_to); }
static int run_talk_2(int ours) { return ours ? jackal_talk_start_2(obj, talk_to) : orig_jackal_talk_start_2(obj, talk_to); }
static int run_stop(int ours) {
    if (ours) jackal_talk_stop(obj);
    else orig_jackal_talk_stop(obj);
    return 0;
}
static int run_messages(int ours) {
    reset_mocked = 1;
    int r = ours ? jackal_system_messages(obj) : orig_jackal_system_messages(obj);
    reset_mocked = 0;
    return r;
}

static uint8_t msg_bytes[4] = {0x11, 0x22, 0x33, 0x44};
static void make_script(void) {
    static const int32_t kinds[] = {3, 5, 0x31, 0x102, 0x103, 7, 0x80, 0x10};
    script_n = sweep_rand(6);
    for (int i = 0; i < script_n; i++) {
        struct script_msg *m = &script[i];
        m->from = sweep_rand(3) ? 0 : 1 + sweep_rand(5);
        int32_t kind = kinds[sweep_rand(8)];
        if (m->from) kind = (int32_t)((uint32_t)sweep_rand(4) << 4 | (uint32_t)sweep_rand(2) << 7);
        m->words[0] = kind;
        m->words[1] = sweep_rand(3);                  // 0x9bc4c0
        m->words[2] = m->from ? sweep_rand(3) : sweep_rand(6);  // the player (a record count for flag 0x10)
        m->words[3] = sweep_rand(2) ? (int32_t)(intptr_t)&msg_bytes[sweep_rand(4)] : 0;
        m->words[4] = sweep_rand(2) ? (int32_t)(intptr_t)&msg_bytes[sweep_rand(4)] : 0;
        m->words[5] = sweep_rand(100), m->words[6] = sweep_rand(100), m->words[7] = sweep_rand(100);
    }
}

static void jackalnet_sweep(void) {
    if (!orig_jackal_reset || hooks_mode != HOOKS_SHADOW) return;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    rec_thread = pthread_self();
    sweep_seed = (uint32_t)*game_turn * 2246822519u + 5u;
    for (int g = 0; g < 3; g++) memcpy(globals_keep[g], game_at(globals[g].addr), globals[g].size);
    for (int round = 0; round < 6; round++) {
        int dp = sweep_rand(2);
        *word(DPLAY) = dp ? (int32_t)(intptr_t)dp_object : 0;
        *word(NET_OBJECT) = sweep_rand(3) ? (int32_t)(intptr_t)obj : 0;
        make_object(sweep_rand(4));
        compare(&stats_jackal_reset, "reset", run_reset, 0);
        make_object(0);
        compare(&stats_alpha_net_close, "close", run_close, 0);
        make_object(0);
        compare(&stats_jackal_tick, "tick", run_tick, *word(NET_OBJECT) != 0);
        compare(&stats_jackal_tick_2, "tick 2", run_tick_2, *word(NET_OBJECT) != 0);
        talk_to = sweep_rand(256);
        compare(&stats_jackal_talk_start, "talk", run_talk, 1);
        compare(&stats_jackal_talk_start_2, "talk 2", run_talk_2, 1);
        compare(&stats_jackal_talk_stop, "talk stop", run_stop, 0);
        make_object(0);
        *f32(obj, 0x764) = sweep_rand(2) ? *f32(obj, 0x760) : *f32(obj, 0x760) + 1;
        make_script();
        compare(&stats_jackal_system_messages, "messages", run_messages, 1);
    }
    for (int g = 0; g < 3; g++) memcpy(game_at(globals[g].addr), globals_keep[g], globals[g].size);
    hooks_sweeping = sweeping;
}

static void vt_init(void) __attribute__((constructor));
static void vt_init(void) {
    vt_sub[5] = (void *)st_sub5, vt_sub[8] = (void *)st_sub8, vt_sub[36] = (void *)st_sub36;
    vt_dp[2] = (void *)st_dp2, vt_dp[4] = (void *)st_dp4, vt_dp[21] = (void *)st_dp21;
}

#define MOCK(addr, id, ...)                                                                                  \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)shadow_m_##id, \
     (void *)shadow_m_##id, (void **)&orig_m_##id, &stats_m_##id, 1}
static const struct hook jackalnet_hooks[] = {
    HOOK(0x4e25b0, alpha_net_close, 0x8d, 0x81, 0x8c, 0x07, 0x00, 0x00),        // lea eax, [ecx+0x78c]
    HOOK(0x62e010, jackal_reset, 0x51, 0x53, 0x55, 0x56, 0x8b, 0xf1),          // push ecx/ebx/ebp/esi; mov esi, ecx
    HOOK(0x62d5b0, jackal_tick, 0x8b, 0x0d, 0x08, 0xe6, 0x9b, 0x00),           // mov ecx, [0x9be608]
    HOOK(0x62d5d0, jackal_tick_2, 0x8b, 0x0d, 0x08, 0xe6, 0x9b, 0x00),
    HOOK(0x632db0, jackal_system_messages, 0xa1, 0x00, 0xe6, 0x9b, 0x00),       // mov eax, [0x9be600]
    HOOK(0x62df20, jackal_talk_start, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK(0x62df70, jackal_talk_start_2, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    HOOK(0x62dfc0, jackal_talk_stop, 0x56, 0x8b, 0xf1, 0xf7, 0x86, 0xd8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20),
    // The sweep's mocks (shadow mode only; the reset's goes in front of its hook above).
    MOCK(0x62e010, reset, 0x51, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    MOCK(0x631a60, tick, 0x53, 0x56, 0x57, 0x8b, 0xf1),
    MOCK(0x6320e0, tick_2, 0x51, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    MOCK(0x633a50, queue_empty, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    MOCK(0x62f8a0, talk_send, 0x81, 0xec, 0xe0, 0x00, 0x00, 0x00),
    MOCK(0x632350, gone, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),
    MOCK(0x632cc0, data, 0x55, 0x8b, 0x6c, 0x24, 0x0c),
    MOCK(0x633f70, get, 0x55, 0x56, 0x57, 0x8b, 0xf9),
    MOCK(0x644ef2, free, 0x56, 0x8b, 0x74, 0x24, 0x08),
};

extern struct hook_module jacknet_lib_module;
struct hook_module jackalnet_module = {"jackalnet", jackalnet_hooks, HOOK_COUNT(jackalnet_hooks), jackalnet_sweep,
                                       &jacknet_lib_module, -1};
