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
// The Console's time controls (0x515900) are not rebuilt: they keep a Popup on the stack and build the time
// controls list through the front end's 0x589330.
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

// ---- The checks ---------------------------------------------------------------------------------------------------

#define P(x) ((int32_t)(intptr_t)(x))
SHADOW_PASS_T(NULL, void, console_chat, (void *console, int to), (console, to))
SHADOW_PASS_T(NULL, void, console_time_bonus, (void *console), (console))
SHADOW_PASS(NULL, int, synch_notice, (int code, int a, int b, int c), (code, a, b, c))

// The chat line's question: its answer the sweep's (0 the line was typed).
static int knob_ask;
static int (*orig_mock_ask)(char *label, int n, void *buf, uint32_t cb, int a);
static struct hook_stats stats_mock_ask = {"(netconsole mock ask)"};
static int shadow_mock_ask(char *label, int n, void *buf, uint32_t cb, int a) {
    int32_t r, args[5] = {P(label), n, P(buf), (int32_t)cb, a};
    if (netwrap_mock_enter(0x5bfab0, args, 5, 0, &r)) return knob_ask;
    return orig_mock_ask(label, n, buf, cb, a);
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
};
struct hook_module netconsole_module = {"netconsole", netconsole_hooks, HOOK_COUNT(netconsole_hooks), netconsole_sweep, NULL, -1};
