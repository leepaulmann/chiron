// The network game's small front parts: the Console's chat line (0x515770) and time bonus (0x517060), and the
// synch's progress notice (0x532c30). Reimplemented from terranx.exe 2.0's disassembly; neither OpenSMACX nor
// Thinker has their bodies.
//
// All three do something only in a network game (the Console's two return at once outside one), so the game's
// calls run the original in shadow mode. The sweep (chained from nethandler's) runs each from the same made-up
// state with the network word set, the original's run and ours, all of the game's writable memory compared and
// their calls into the game recorded and replayed by netwrap's mock layer: the NetMsg notice (netgame's mock), the
// chat line's question (mocked here, its answer the sweep's), the packets (netwrap's mock of the send) and the log.
// The notice's do_all_draws is held by quiet.c while state is protected.
//
// The Console's time controls (0x515900, thiscall on the Console): outside a network game nothing; a client is told
// only the host may change them (HOSTTIME); the host is shown the time controls list (the front end's 0x589330, with
// the current setting chosen) and, for the custom line (5), the CUSTOMTIME popup with the seven numbers of the custom
// row (0x94f25c..0x94f274) filled in, read back from its edit lines (0..9999) and synched (block 0x85); the choice
// (even a cancelled one, -1) is then sent to everyone (0x4c02). The Popup lives on the frame: built at the start and
// taken apart inline, its members in the destructor's order (the short ending, the Popup's close and its scroll
// bar's and the BasePop's destructors, where it leaves early).
//
// The e-mail queue's clear (0x51e3c0, from the front end before each game): the eight factions' queues (0x93a7b0,
// 0x30 bytes each, a string list) emptied as show_queue empties one (messagewin.c): each node's item given back
// through the list's own slot 1 and its virtual base's deleting destructor, then the node's; the list's words and the
// faction's two tamper words (0x93a98c, 0x93a96c) cleared.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "netwrap.h"
#include "shadow.h"

#define STD __attribute__((stdcall))

enum {
    NET = 0x93f660,
    PLAYER = 0x939284,
    NET_FLAGS = 0x9a681c,
    NET_PLAYER = 0x9a6820,
    HUMANS = 0x9a64e8,
    NETMSG = 0x805338,
    IMP_TIME = 0x669368,
    CHAT_LINE = 0x9bb5e8,  // the line the chat question fills
};

static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static uint8_t *byte(uint32_t addr) { return (uint8_t *)game_at(addr); }
static char *text(uint32_t addr) { return (char *)game_at(addr); }

#define CALL_C(ret, addr, params) ((ret(*) params)game_at(addr))
#define CALL_T(ret, addr, params) ((ret(THISCALL *) params)game_at(addr))
static void notice(uint32_t label, int delay) {
    CALL_T(void, 0x47a890, (void *, char *, int, int, char *))(game_at(NETMSG), text(label), delay, 0, NULL);
}
static void parse_num(int slot, int v) { CALL_C(int, 0x625e30, (int, int))(slot, v); }
static void nc_message_chat(int type, int to, char *line) { CALL_C(int, 0x593190, (int, int, char *))(type, to, line); }
static void log_line(uint32_t t, char *line, int a) {
    CALL_C(void, 0x626250, (char *, char *, int, int, int))(text(t), line, a, 0, 0);
}

// 0x515770: the Console's chat line (thiscall, the faction to talk to, or 0). Outside a network game nothing.
// While the turn is being handed over (0x93a938) a player who has not yet ended it cannot talk. The line is asked
// for (x_pop_ask's 0x5bfab0, into 0x9bb5e8); a line starting with '!' goes to everyone without its mark. With two or
// more players (0x93e8d0) of whom some humans are not yet in the game's chat (0x93e960), the line goes to each
// human: the one asked for, or the one the trade window talks to, or, with the chat window closed (0x703de0),
// those in the chat; otherwise to everyone.
void THISCALL console_chat(void *console, int to) {
    (void)console;
    if (!*word(NET)) return;
    if (*word(0x93a938) && !(*word(0x93e8fc) & (1 << (*word(PLAYER) & 31))) && !*word(0x93e8e0)) {
        notice(0x68a8f0, 0x3e8);
        return;
    }
    if (CALL_C(int, 0x5bfab0, (char *, int, void *, uint32_t, int))(text(0x68a900), 0xff, game_at(0x939fe8),
                                                                      game_va(0x5398e0), 0))
        return;
    char *line = text(CHAT_LINE);
    if (line[0] == '!') {
        nc_message_chat(0x4e00, 0, line + 1);
        log_line(0x68a908, line, 0);
        return;
    }
    if (*word(0x93e8d0) >= 2) {
        uint32_t humans = *byte(HUMANS);
        if ((humans & (uint32_t)*word(0x93e960)) != humans) {
            for (int i = 1; i < 8; i++) {
                uint32_t bit = 1u << i;
                if (!(*byte(HUMANS) & (uint8_t)bit)) continue;
                if (to > 0) {
                    if (i != to) continue;
                } else if (*word(0x7492cc)) {
                    if (i != *word(0x73b790)) continue;
                } else if (!*word(0x703de0) && !((uint32_t)*word(0x93e960) & bit)) {
                    continue;
                }
                nc_message_chat(0x1e00, i, line);
                log_line(0x68a930, line, i);
            }
            return;
        }
    }
    nc_message_chat(0x4e00, 0, line);
    log_line(0x68a91c, line, 0);
}

// 0x517060: the Console's time bonus (thiscall): with time controls (0x9a64e0) in a network game that is not
// handing the turn over, asked of the others (0x2306), unless it is another player's turn in a hotseat or e-mail
// game, none are left (the notice gives the bonus's seconds), the round is over (0x9a64c0 bit 0x800), or this
// Console's faction has already ended the turn (bit 2 and the turn-end mask 0x93e8ec).
void THISCALL console_time_bonus(void *console) {
    if (*word(0x93a938) || !*word(0x9a64e0) || !*word(NET)) return;
    int player = *word(PLAYER);
    if ((*byte(NET_FLAGS) & 0x10) && *word(NET_PLAYER) != player) {
        notice(0x68aa48, 0x1388);
        return;
    }
    if (*word(0x96ea34 + 0x20cc * player) <= 0) {
        parse_num(0, *word(0x94f1d0 + 0x20 * *word(0x9a64e0)));
        notice(0x68aa50, 0x1388);
        return;
    }
    if (*word(0x9a64c0) & 0x800) {
        notice(0x68aa60, 0x1388);
        return;
    }
    if ((*word(0x9a64c0) & 2) && ((1u << (*(int32_t *)((uint8_t *)console + 0x23bd4) & 31)) & (uint32_t)*word(0x93e8ec))) {
        notice(0x68aa70, 0x1388);
        return;
    }
    CALL_C(int, 0x592ee0, (int, int, int, int, int, int))(0x2306, 0, 0, 0, 0, 0);
}

// 0x532c30: the synch's progress notice: by the code (through the original's table of cases at 0x532dc0, read from
// the game), two or three numbers and a NetMsg, then a pass of the draws, whose answer it returns; codes past 0x30
// and those the table sends to the end do nothing.
int synch_notice(int code, int a, int b, int c) {
    static const uint32_t labels[6] = {0x68c584, 0x68c5a8, 0x68c594, 0x68c5c8, 0x68c5dc, 0x68c5b8};
    static const int three[6] = {0, 0, 1, 0, 0, 1};
    if ((unsigned)code > 0x30) return code;
    int k = *byte(0x532dc0 + code);
    if (k >= 6) return code;
    parse_num(0, a);
    parse_num(1, b);
    if (three[k]) parse_num(2, c);
    CALL_T(void, 0x47a890, (void *, char *, int, int, char *))(game_at(NETMSG), text(labels[k]), 0, 1, NULL);
    return CALL_C(int, 0x5fcbb0, (void))();
}

// ---- The time controls (0x515900) ---------------------------------------------------------------------------------

enum { STACK_POPUP = 0x5400 };
static uint32_t *w32(uint8_t *o, int off) { return (uint32_t *)(o + off); }
static void method0(uint32_t addr, void *o) { CALL_T(void, addr, (void *))(o); }
static void vtables(uint8_t *o, uint32_t win, uint32_t buf) {
    *w32(o, 0) = game_va(win);
    *w32(o, 0x444) = game_va(buf);
}
static void button_end(uint8_t *m) {
    vtables(m, 0x669754, 0x66974c);
    method0(0x607da0, m);
    method0(0x607040, m);
}
// The early ending: the Popup's close, its scroll bar's destructor, the BasePop's destructor.
static void pop_end_short(uint8_t *pop) {
    vtables(pop, 0x6695c8, 0x6695c0);
    method0(0x404900, pop);
    method0(0x406e60, pop + 0x3230);
    method0(0x4064d0, pop);
}
// The full ending, the BasePop's destructor inlined: the list at 0x21a8 inline (its close and the string list head
// put back), the one at 0x2150 and the buttons at 0x15a8 and 0xa5c by their destructors.
static void pop_end(uint8_t *pop) {
    vtables(pop, 0x6695c8, 0x6695c0);
    method0(0x404900, pop);
    vtables(pop + 0x3230, 0x669d58, 0x669d50);
    method0(0x605370, pop + 0x3230);
    button_end(pop + 0x4828);
    button_end(pop + 0x3cdc);
    method0(0x5d4dd0, pop + 0x3230);
    vtables(pop, 0x6698d4, 0x6698cc);
    method0(0x600f00, pop);
    method0(0x5fa870, pop + 0x3098);
    method0(0x406910, pop + 0x2358);
    method0(0x608e10, pop + 0x2d70);
    method0(0x5d4dd0, pop + 0x2358);
    method0(0x4066c0, pop + 0x21a8);
    *w32(pop, 0x21a8) = game_va(0x6693ac);
    *word(0x9b3374) = (int32_t)*w32(pop, 0x21ac);
    method0(0x406820, pop + 0x2150);
    method0(0x5e3820, pop + 0x2118);
    method0(0x406880, pop + 0x15a8);
    method0(0x406880, pop + 0xa5c);
    method0(0x5d45b0, pop + 0xa28);
    method0(0x5d4dd0, pop);
}
static int pop_exec(uint8_t *pop) { return CALL_T(int, 0x602600, (void *, int, int))(pop, 0, 0); }
// A number, read back from an edit line, kept to 0..9999.
static int32_t edit_number(uint32_t line) {
    int v = CALL_C(int, 0x645da7, (const char *))(text(line));
    if (v < 0) return 0;
    return v > 9999 ? 9999 : v;
}

void THISCALL console_time_controls(void *console) {
    (void)console;
    static const uint32_t custom[7] = {0x94f260, 0x94f264, 0x94f268, 0x94f25c, 0x94f26c, 0x94f270, 0x94f274};
    uint8_t pop[STACK_POPUP] __attribute__((aligned(16)));
    CALL_T(void *, 0x4048a0, (void *))(pop);
    if (!*word(NET)) {
        pop_end_short(pop);
        return;
    }
    if (!*word(0x93e8c0)) {
        notice(0x68a93c, 5000);
        pop_end_short(pop);
        return;
    }
    CALL_C(int, 0x589330, (void *))(pop);
    *w32(pop, 0xa44) = (uint32_t)*word(0x9a64e0);
    int r = pop_exec(pop);
    if (r < 0) {
        pop_end_short(pop);
        return;
    }
    if (r == 5) {
        for (int i = 0; i < 7; i++) {
            char num[16];
            snprintf(num, sizeof num, "%d", *word(custom[i]));
            game_str_buffer[0] = 0;
            strcat(game_str_buffer, num);
            CALL_C(int, 0x625ec0, (int, char *, int, int))(i, game_str_buffer, -1, -1);
        }
        CALL_T(int, 0x406380, (void *, void *, char *, int, int, int, int))(pop, game_at(0x9b8aa8), text(0x68a948), -1,
                                                                             0, 0x44, 0);
        if (pop_exec(pop) >= 0) {
            for (int i = 0; i < 7; i++) *word(custom[i]) = edit_number(0x9bb5e8 + 0x100 * i);
            CALL_T(int, 0x532e00, (void *, int, int, int, int, void *, int, int))(game_at(0x93cd90), 0x85, 0, 0, 0, NULL,
                                                                                    1, 0x2101);
        }
    }
    CALL_C(int, 0x592ee0, (int, int, int, int, int, int))(0x4c02, 0, r, 0, 0, 0);
    pop_end(pop);
}

// ---- The e-mail queue's clear (0x51e3c0) ---------------------------------------------------------------------------

// The scalar deleting destructor of an object's virtual base.
static void delete_item(void *o) {
    if (!o) return;
    int32_t *vb = *(int32_t **)o;
    void *base = (uint8_t *)o + vb[1];
    ((void(THISCALL *)(void *, int))(*(void ***)base)[0])(base, 1);
}

void pbem_queue_clear(void) {
    for (int f = 0; f < 8; f++) {
        uint8_t *q = byte(0x93a7b0 + 0x30 * f);
        word(0x93a98c)[f] = 0;
        word(0x93a96c)[f] = 0;
        void **head = (void **)(q + 8), **cur = (void **)(q + 0xc);
        int32_t *count = (int32_t *)(q + 0x10);
        if (*head) {
            for (int i = 0; i < *count; i++) {
                uint8_t *node = *head;
                *cur = *(void **)(node + 0xc);
                void *item = *(void **)(node + 8);
                ((void(THISCALL *)(void *, void *))(*(void ***)q)[1])(q, item);
                delete_item(item);
                *(void **)((uint8_t *)*head + 8) = NULL;
                delete_item(*head);
                *head = *cur;
            }
            *head = NULL;
            *(int32_t *)(q + 0x14) = 0;
            *count = 0;
        }
        *(int32_t *)(q + 0x14) = 0;
        *(int32_t *)(q + 0x18) = 0;
    }
}

// ---- The checks ---------------------------------------------------------------------------------------------------

#define P(x) ((int32_t)(intptr_t)(x))
SHADOW_PASS_T(NULL, void, console_chat, (void *console, int to), (console, to))
SHADOW_PASS_T(NULL, void, console_time_bonus, (void *console), (console))
SHADOW_PASS(NULL, int, synch_notice, (int code, int a, int b, int c), (code, a, b, c))
SHADOW_PASS_T(NULL, void, console_time_controls, (void *console), (console))
SHADOW_PASS(NULL, void, pbem_queue_clear, (void), ())

// The chat line's question: its answer the sweep's (0 the line was typed).
static int knob_ask;
static int (*orig_mock_ask)(char *label, int n, void *buf, uint32_t cb, int a);
static struct hook_stats stats_mock_ask = {"(netconsole mock ask)"};
static int shadow_mock_ask(char *label, int n, void *buf, uint32_t cb, int a) {
    int32_t r, args[5] = {P(label), n, P(buf), (int32_t)cb, a};
    if (netwrap_mock_enter(0x5bfab0, args, 5, 0, &r)) return knob_ask;
    return orig_mock_ask(label, n, buf, cb, a);
}

// The time controls' Popup: its constructor, the members' destructors and closes, the list and the start mocked, each
// call recorded by its object's offset in the Popup (the Popup is on the frame, whose place differs between the runs).
static uintptr_t pop_this;
static int tc_mocking;  // (only in the time controls' runs: other sweeps build real Popups)
#define POP_MOCK(id, addr)                                                                     \
    static int(THISCALL *orig_mock_##id)(void *o);                                             \
    static struct hook_stats stats_mock_##id = {"(netconsole mock " #id ")"};                      \
    static int THISCALL shadow_mock_##id(void *o) {                                            \
        int32_t r, a;                                                                          \
        if (tc_mocking && addr == 0x4048a0) /* (the list's saved word, which the ending puts back) */          \
            pop_this = (uintptr_t)o, *(uint32_t *)((uint8_t *)o + 0x21ac) = 0x5eed;                          \
        a = (int32_t)((uintptr_t)o - pop_this);                                                \
        if (tc_mocking && netwrap_mock_enter(addr, &a, 1, 0, &r)) return r;                                  \
        return orig_mock_##id(o);                                                              \
    }
POP_MOCK(pop_ctor, 0x4048a0)
POP_MOCK(pop_close, 0x404900)
POP_MOCK(scroll_dtor, 0x406e60)
POP_MOCK(basepop_dtor, 0x4064d0)
POP_MOCK(scroll_close, 0x605370)
POP_MOCK(button_close, 0x607da0)
POP_MOCK(button_dtor, 0x607040)
POP_MOCK(gwin_dtor, 0x5d4dd0)
POP_MOCK(dialog_close, 0x600f00)
POP_MOCK(spot_dtor, 0x5fa870)
POP_MOCK(m_406910, 0x406910)
POP_MOCK(dialog_dtor, 0x608e10)
POP_MOCK(list_close, 0x4066c0)
POP_MOCK(m_406820, 0x406820)
POP_MOCK(sprite_close, 0x5e3820)
POP_MOCK(flat_dtor, 0x406880)
POP_MOCK(arena_close, 0x5d45b0)
static int (*orig_mock_tc_list)(void *pop);
static struct hook_stats stats_mock_tc_list = {"(netconsole mock time list)"};
static int shadow_mock_tc_list(void *pop) {
    int32_t r, a = (int32_t)((uintptr_t)pop - pop_this);
    if (tc_mocking && netwrap_mock_enter(0x589330, &a, 1, 0, &r)) return r;
    return orig_mock_tc_list(pop);
}
void netturn_exec_knobs(int on, int first, int second);
static int sweep_rand(int n);

// The e-mail queues' clear: the queues' lists made of recorder objects outside game memory, built afresh before each
// run, and every call they get logged.
enum { FAKE_NODES = 24 };
struct fake_obj {
    void *vbtable;  // the virtual base table: the base at +4
    void **vtable;  // the base's vtable
    void *item;     // (a node's item, at +8)
    void *next;     // (a node's next, at +0xc)
    int id;
};
static struct fake_obj fake_nodes[FAKE_NODES], fake_items[FAKE_NODES];
static int32_t fake_vb[2] = {0, 4};
static uint32_t fake_log[256];
static int fake_n;
static void fake_note(uint32_t v) {
    if (fake_n < 256) fake_log[fake_n] = v;
    fake_n++;
}
static void THISCALL fake_delete(void *base, int flag) {
    struct fake_obj *o = (struct fake_obj *)((uint8_t *)base - 4);
    fake_note(0xde000000u | (uint32_t)(o->id << 8) | (uint32_t)flag);
}
static void THISCALL fake_remove(void *q, void *item) {
    int id = item ? ((struct fake_obj *)item)->id : 0xff;
    fake_note(0x5e000000u | (uint32_t)((((uint8_t *)q - byte(0x93a7b0)) / 0x30) << 16) | (uint32_t)id);
}
static void *fake_obj_vtable[1] = {(void *)fake_delete};
static void *fake_queue_vtable[2] = {(void *)fake_delete, (void *)fake_remove};
static uint8_t queue_shape[8][4];  // (count, nodes, whether the head is set, items)
static void queue_shapes(void) {
    for (int f = 0; f < 8; f++) {
        queue_shape[f][2] = (uint8_t)(sweep_rand(4) != 0);
        queue_shape[f][1] = (uint8_t)sweep_rand(4);
        queue_shape[f][0] = (uint8_t)(sweep_rand(4) ? queue_shape[f][1] : sweep_rand(3));
        queue_shape[f][3] = (uint8_t)sweep_rand(16);
    }
}
// The queues as their shapes say (a count no greater than the nodes that follow, so the walk stays on them).
static void queue_build(void) {
    int k = 0;
    fake_n = 0;
    for (int f = 0; f < 8; f++) {
        uint8_t *q = byte(0x93a7b0 + 0x30 * f);
        *(void ***)q = fake_queue_vtable;
        void *head = NULL;
        int n = queue_shape[f][2] ? queue_shape[f][1] : 0;
        for (int i = n - 1; i >= 0 && k < FAKE_NODES; i--, k++) {
            struct fake_obj *node = &fake_nodes[k], *item = &fake_items[k];
            *item = (struct fake_obj){fake_vb, fake_obj_vtable, NULL, NULL, 0x40 + k};
            *node = (struct fake_obj){fake_vb, fake_obj_vtable, (queue_shape[f][3] >> (i & 3)) & 1 ? NULL : item, head, k};
            head = node;
        }
        *(void **)(q + 8) = head;
        *(int32_t *)(q + 0xc) = sweep_rand(1000);
        *(int32_t *)(q + 0x10) = head ? (queue_shape[f][0] < n ? queue_shape[f][0] : n) : queue_shape[f][0];
        *(int32_t *)(q + 0x14) = sweep_rand(9), *(int32_t *)(q + 0x18) = sweep_rand(9);
        word(0x93a98c)[f] = sweep_rand(100), word(0x93a96c)[f] = sweep_rand(100);
    }
}

static uint32_t sweep_seed;
static int sweep_rand(int n) {
    sweep_seed = sweep_seed * 1103515245u + 12345u;
    return n > 0 ? (int)((sweep_seed >> 16) % (unsigned)n) : 0;
}

#define NC_RUN(stats, what, call_orig, call_ours)                 \
    do {                                                          \
        struct hook_writes w_ = {0};                              \
        netwrap_run_begin(&w_, 0, 0);                             \
        int want_ = (call_orig);                                  \
        netwrap_run_middle(&w_);                                  \
        int got_ = (call_ours);                                   \
        netwrap_run_end(&w_, &stats, what, got_, want_);          \
    } while (0)

static void state(void) {
    *word(0x93a938) = sweep_rand(4) == 0;
    *word(0x93e8fc) = sweep_rand(256), *word(0x93e8e0) = sweep_rand(3) == 0;
    *word(0x93e8d0) = sweep_rand(4);
    *byte(HUMANS) = (uint8_t)sweep_rand(256);
    *word(0x93e960) = sweep_rand(2) ? sweep_rand(256) : *byte(HUMANS);
    *word(0x7492cc) = sweep_rand(3) == 0, *word(0x73b790) = 1 + sweep_rand(7), *word(0x703de0) = sweep_rand(2);
    char *line = text(CHAT_LINE);
    int n = sweep_rand(20);
    for (int i = 0; i < n; i++) line[i] = (char)('a' + sweep_rand(26));
    line[n] = 0;
    if (n && sweep_rand(4) == 0) line[0] = '!';
    *word(0x9a64e0) = sweep_rand(4) ? sweep_rand(6) : 0;
    *byte(NET_FLAGS) = (uint8_t)((*byte(NET_FLAGS) & ~0x10) | (sweep_rand(3) ? 0 : 0x10));
    *word(NET_PLAYER) = sweep_rand(2) ? *word(PLAYER) : sweep_rand(8);
    *word(0x96ea34 + 0x20cc * *word(PLAYER)) = sweep_rand(3) - 1;
    *word(0x9a64c0) = (*word(0x9a64c0) & ~0x802) | (sweep_rand(4) ? 0 : 0x800) | (sweep_rand(2) ? 2 : 0);
    *word(0x93e8ec) = sweep_rand(256);
    knob_ask = sweep_rand(4) == 0;
}

static void netconsole_sweep(void) {
    if (!*game_map || *game_veh_count <= 0 || *word(NET)) return;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    sweep_seed = (uint32_t)*game_turn * 2654435761u + 77u;
    void *console = game_at(0x9156b0);
    struct hook_writes outer = {.protect_only = 1};
    hooks_writes_game(&outer);
    hooks_writes_begin(&outer);
    for (int round = 0; round < 12; round++) {
        *word(NET) = sweep_rand(8) != 0;
        state();
        int to = sweep_rand(3) ? 0 : sweep_rand(9);
        NC_RUN(stats_console_chat, "chat", (orig_console_chat(console, to), 0), (console_chat(console, to), 0));
        state();
        NC_RUN(stats_console_time_bonus, "time bonus", (orig_console_time_bonus(console), 0),
               (console_time_bonus(console), 0));
        int code = sweep_rand(0x34), a = sweep_rand(100), b = sweep_rand(100), c = sweep_rand(100);
        NC_RUN(stats_synch_notice, "notice", orig_synch_notice(code, a, b, c), synch_notice(code, a, b, c));
    }
    // The time controls: outside a network game, on a client, cancelled, a line, the custom line with its popup
    // answered or cancelled and its numbers (some out of range) read back.
    tc_mocking = 1;
    for (int round = 0; round < 10; round++) {
        *word(NET) = sweep_rand(6) != 0;
        state();
        *word(0x93e8c0) = sweep_rand(4) != 0;
        int first = sweep_rand(3) == 0 ? -1 : sweep_rand(2) ? 5 : sweep_rand(6), second = sweep_rand(3) - 1;
        for (int i = 0; i < 7; i++) {
            char *line = text(0x9bb5e8 + 0x100 * i);
            snprintf(line, 16, "%d", sweep_rand(4) ? sweep_rand(10000) : sweep_rand(40000) - 10000);
            *word(0x94f25c + 4 * i) = sweep_rand(10000);
        }
        struct hook_writes w_ = {0};
        netwrap_run_begin(&w_, 0, 0);
        netturn_exec_knobs(1, first, second);
        orig_console_time_controls(console);
        netwrap_run_middle(&w_);
        netturn_exec_knobs(1, first, second);
        console_time_controls(console);
        netturn_exec_knobs(0, 0, 0);
        netwrap_run_end(&w_, &stats_console_time_controls, "time controls", 0, 0);
    }
    tc_mocking = 0;
    // The e-mail queues' clear, the calls their objects get compared too.
    for (int round = 0; round < 8; round++) {
        queue_shapes();
        uint32_t seed = sweep_seed, want[256];
        struct hook_writes w_ = {0};
        netwrap_run_begin(&w_, 0, 0);
        queue_build();
        orig_pbem_queue_clear();
        int want_n = fake_n;
        memcpy(want, fake_log, sizeof want);
        netwrap_run_middle(&w_);
        sweep_seed = seed;
        queue_build();
        pbem_queue_clear();
        int same = fake_n == want_n && !memcmp(want, fake_log, sizeof(uint32_t) * (size_t)(fake_n < 256 ? fake_n : 256));
        netwrap_run_end(&w_, &stats_pbem_queue_clear, "queue clear", same ? 0 : fake_n, same ? 0 : want_n);
    }
    *word(NET) = 0;
    hooks_writes_abandon(&outer);
    hooks_sweeping = sweeping;
}

#define PUSH_EBP_MOV_EBP_ESP 0x55, 0x8b, 0xec
static const struct hook netconsole_hooks[] = {
    HOOK(0x515770, console_chat, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0x60, 0xf6, 0x93, 0x00),
    HOOK(0x517060, console_time_bonus, 0xa1, 0x38, 0xa9, 0x93, 0x00),
    HOOK(0x532c30, synch_notice, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    {0x5bfab0, (const uint8_t[]){0x55, 0x8b, 0xec, 0x8b, 0x45, 0x18}, 6, (void *)shadow_mock_ask, (void *)shadow_mock_ask,
     (void **)&orig_mock_ask, &stats_mock_ask, 1},
    HOOK(0x515900, console_time_controls, PUSH_EBP_MOV_EBP_ESP, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    HOOK(0x51e3c0, pbem_queue_clear, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),
#define MOCK(addr, id, ...)                                                                                  \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)shadow_mock_##id, \
     (void *)shadow_mock_##id, (void **)&orig_mock_##id, &stats_mock_##id, 1}
    MOCK(0x4048a0, pop_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    MOCK(0x404900, pop_close, 0x56, 0x8b, 0xf1, 0x8d, 0x8e, 0x30, 0x32, 0x00, 0x00),
    MOCK(0x406e60, scroll_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    MOCK(0x4064d0, basepop_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    MOCK(0x605370, scroll_close, 0xa1, 0xe0, 0x8d, 0x9b, 0x00),
    MOCK(0x607da0, button_close, 0x56, 0x8b, 0xf1, 0x57, 0x8d, 0x8e, 0x1c, 0x0a, 0x00, 0x00),
    MOCK(0x607040, button_dtor, 0x6a, 0xff, 0x68, 0x94, 0x2e, 0x66, 0x00),
    MOCK(0x5d4dd0, gwin_dtor, 0x6a, 0xff, 0x68, 0x2a, 0x2b, 0x66, 0x00),
    MOCK(0x600f00, dialog_close, 0x51, 0xa1, 0xcc, 0x8d, 0x9b, 0x00),
    MOCK(0x5fa870, spot_dtor, 0x56, 0x8b, 0xf1, 0x8b, 0x06),
    MOCK(0x406910, m_406910, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    MOCK(0x608e10, dialog_dtor, 0x6a, 0xff, 0x68, 0xe4, 0x2e, 0x66, 0x00),
    MOCK(0x4066c0, list_close, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    MOCK(0x406820, m_406820, 0x56, 0x8d, 0x71, 0x28, 0x8b, 0xce),
    MOCK(0x5e3820, sprite_close, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    MOCK(0x406880, flat_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    MOCK(0x5d45b0, arena_close, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),
    MOCK(0x589330, tc_list, 0x55, 0x8b, 0xec, 0x81, 0xec, 0xf0, 0x00, 0x00, 0x00),
};
extern struct hook_module netturn_module;
struct hook_module netconsole_module = {"netconsole", netconsole_hooks, HOOK_COUNT(netconsole_hooks), netconsole_sweep, &netturn_module, -1};
