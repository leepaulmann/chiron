// The network wrappers: the NetDaemon's locks, waits and orders (0x530320-0x532a50), the diplomacy senders
// (0x5391c0-0x5398e0), the packet builders message_* and the synch_* notices (0x592d70-0x593510), and the lock
// table's helpers (0x58fd90-0x5904a0). Reimplemented from terranx.exe 2.0's disassembly; OpenSMACX names a few
// (net_daemon_lock, net_unlock_base, synch_veh ...) without bodies.
//
// Every one of them asks first whether this is a network game (0x93f660). Outside one, which is all Chiron plays,
// most return at once; the rest make the single-player call they stand in front of (the senders call treaty_on,
// trade_maps, tech_achieved and the like, the orders order_veh, action_airdrop and action), or write a few words:
// net_unlock_veh clears the daemon's unit and action words, net_maybe_lock its retry count, net_energy and net_loan
// the factions' credits and loans, lock_clear the lock table and the map's lock bits. net_lock_base and
// net_unlock_base write to the debug log (log_say) even then, and net_diplo_lock and net_diplo_unlock always do.
//
// The network branches are written from the disassembly as well, as turnflow.c's were, and no scene walks them (no
// network game can be played). They follow one pattern: a packet built on the stack and handed to the daemon's send
// (net_send, 0x532940), then a wait: the network game's attack-mode word (0x93e904) kept, the "automated" counter
// (0x93f664) raised, and until the daemon's word for the answer changes, the pump (do_all_tasks), a message taken
// from the network library and handled (0x630a00, 0x534400), the lock table's tick and the network's pump, with a
// NetMsg shown once the wait has lasted long enough and taken down at the end, the wait given up when the game is
// to end (0x9b2068). The shadow sweep walks them with those callees mocked (see the end of the file).
//
// Where ours differs, in what no one sees: the packets' padding (the two bytes after the type word, and the bytes
// after a string the original copies with strcpy) is zeroed where the original leaves stack leftovers;
// message_words copies at most the packet's 32 words where the original copies `count` over its own frame; and
// where the original returns a register left over from a call it makes for a function whose answer no caller
// reads (net_await_synch after its wait, the network paths of the void senders) ours returns the word it tested or
// nothing.
//
// The functions nothing calls (0x592d70 net_pace_set, 0x592d90 net_pace_scale, 0x592db0 net_in_rect, 0x592de0
// net_send_packet, 0x592f50 message_wide, 0x539310 net_agenda_on, 0x5396d0 net_withdrawal, 0x593370 the synch with
// code 1, 0x593480 the synch with code 0x17, 0x5328c0 net_note, 0x590000 lock_entry_take, 0x5900a0
// lock_entry_take_second, 0x590140 lock_map_clear, 0x51dcc0 the check-box bit, 0x51e000/0x51e090 the tamper table's
// load and save, 0x532a50 net_split) are hooked too: no game call reaches them, so the sweep's checks, which run the
// original through its trampoline and then ours, are their proof. 0x590500 is a static initializer
// (a jump to the lock table's constructor).
//
// Also here: the Console's turn tests not_my_turn (0x52dc70, asked before every order) and net_is_host (0x52dba0),
// the hotseat password's number (0x5390c0, checksum_password) and the e-mail game's tamper check (0x51e110, on every
// load: a record of the game's id and turn kept in values under the game's HKEY_LOCAL_MACHINE key, and the
// other humans warned when a turn is loaded twice). The tamper check's registry calls go through the import table;
// the sweep swaps those slots for recorders whose answers it sets (a missing key, a record found or not). The
// NetDaemon's synch (0x532e00) is netsynch.c's; its check is here: outside a network game the plain one, and the
// network sweep sends a random block and takes the packet it sent back as received, with mem_get and free mocked
// (a static block, which quiet.c's heap guard lets through: quiet_heap_exempt). The network object's own functions
// (reset, ticks, talk keys) are jackalnet.c's, whose sweep is chained from this module's.
//
// quiet.c's SCRUBBED entries for net_loan (0x539510) and net_maps (0x539580) stay where they were: quiet's hooks are
// installed last, and a shadow-only hook on a function another module has taken is chained in front of that
// module's entry, so in shadow mode the game's calls still run on a cleared stack, now into these checks.
#include "netwrap.h"
#include "netsynch.h"

#include <stdio.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "quiet.h"
#include "shadow.h"

enum {
    NET = 0x93f660,        // non-zero in a network game
    NET_FAIL = 0x93f65c,   // set by the message handler when a lock is refused
    AUTOMATED = 0x93f664,  // raised while a wait or a packet is in progress
    ATTACK = 0x93e904,     // kept across a wait
    LEAVE = 0x9b2068,      // the game is to end
    PLAYER = 0x939284,
    NETMSG = 0x805338,     // the main NetMsg
    DAEMON = 0x93cd90,
    PACKET_ID = 0x93e8bc,
    NET_MODE = 0x93e8d0,   // 1 for the host
    NET_FLAGS = 0x9a681c,
    NET_WAIT = 0x93a938,
    NET_PLAYER = 0x9a6820,
    WAITED = 0x93a960,     // the waits' count
    BASE_SYNCH = 0x93e93c,
    QUITTING = 0x93a934,
    TURN_DONE = 0x93e8ec,
    LOG_WORD = 0x689370,
    HUMANS = 0x9a64e8,
    PACE = 0x945aec,
    CONSOLE = 0x9156b0,
    MAP_FLAGS = 0x94988c,  // bit 0: the map does not wrap
    MAP_HALF_WIDTH = 0x68faf0,
    RADIUS_X = 0x66efbc, RADIUS_Y = 0x66f440,  // offsets of the squares around one
    NEAR_X = 0x66ef50, NEAR_Y = 0x66ef74,      // the eight neighbours and the square itself
    NET_HOST = 0x93e8c0,
    POP_CHECKS = 0x9bc06c,
    EMAIL = 0x93a95c,      // an e-mail game
    GAME_ID = 0x93a9ac,    // the e-mail game's two id words, then its save's (0x93a9b4)
    TAMPER_TABLE = 0x93a060, TAMPER_NEXT = 0x93a9f8, TAMPER_WHO = 0x93a9bc, TAMPER_COUNT = 0x93a9dc,
    TAMPER_CLASS_R = 0x93a9fc, TAMPER_CLASS_W = 0x93aa00,
    T_TAMPER_KEY_R = 0x68ad88, T_TAMPER_NEXT_R = 0x68add0, T_TAMPER_TABLE_R = 0x68add4,
    T_TAMPER_KEY_W = 0x68add8, T_TAMPER_NEXT_W = 0x68ae20, T_TAMPER_TABLE_W = 0x68ae24, T_TAMPERED = 0x68ae28,
    HKLM = 0x80000002,
    IMP_REG_QUERY = 0x669000, IMP_REG_CREATE = 0x669004, IMP_REG_SET = 0x669008, IMP_REG_CLOSE = 0x669010,
    IMP_CHAR_UPPER = 0x66931c,
};
#define STD __attribute__((stdcall))

// The daemon's words.
enum {
    D_TARGET = 0x764,      // whom a packet goes to off the host
    D_LOCKS = 0x14a0,
    D_ACK2 = 0x1588,       // the second answer to a lock request
    D_NOTE_A = 0x1b2c, D_NOTE_B = 0x1b30,
    D_BASE_LOCKED = 0x1b38,
    D_ACK = 0x1b70,        // the answer to a lock request: 1 granted, 2 refused
    D_VEH = 0x1b78,        // the unit word of the lock in progress
    D_TALK = 0x1ba0, D_TALK_ACK = 0x1ba4,
    D_DIPLO = 0x1ba8,
    D_LOCKED = 0x1bac,
    D_EXEC = 0x1bb0,       // 1 while an order waits for its execution
    D_AUTO = 0x1bb4,
    D_SYNCH = 0x1bb8,      // 1 while a synch waits for its acknowledgement
    D_1BC0 = 0x1bc0,
    D_ACTION = 0x1bc4,     // an action is in progress
    D_RETRY = 0x1bc8,
    D_MAYBE = 0x1bcc,
};

// The log's and the NetMsg's texts.
enum {
    T_TALK = 0x68c1ec, T_AWAIT_CHANNEL = 0x68c20c, T_MOVE_PENDING = 0x68c21c, T_LOCK = 0x68c228,
    T_AWAIT_LOCK = 0x68c240, T_AWAIT_LOCK2 = 0x68c24c, T_REFUSED = 0x68c25c, T_FAILED = 0x68c264,
    T_ADD_LOCK = 0x68c274, T_AWAIT_ADD = 0x68c290, T_NO_ADD = 0x68c29c, T_AWAIT_GLOBAL = 0x68c2a4,
    T_AWAIT_GLOBAL2 = 0x68c2b4, T_GLOBAL_REFUSED = 0x68c2c4, T_GLOBAL_FAILED = 0x68c2cc, T_RELEASE = 0x68c2dc,
    T_LOCK_BASE = 0x68c2f4, T_LOCK_BASE_NEEDS = 0x68c300, T_UNLOCK_BASE = 0x68c314, T_UNLOCK_SYNCH = 0x68c320,
    T_ALREADY_DONE = 0x68c340, T_AUTO_LOCK = 0x68c34c, T_AWAIT_ORDERS = 0x68c360, T_AUTO_RETRY = 0x68c36c,
    T_AUTO_DONE = 0x68c380, T_AWAIT_EXEC = 0x68c390, T_AWAIT_EXEC_MSG = 0x68c3b4, T_EXEC_DONE = 0x68c3c0,
    T_AWAIT_SYNCH = 0x68c3e0, T_AWAIT_SYNCH_MSG = 0x68c404, T_SYNCH_LOST = 0x68c410, T_AWAIT_DIPLO = 0x68c430,
    T_AWAIT_DIPLO_MSG = 0x68c448, T_DIPLO_LOST = 0x68c454, T_PENDING = 0x68c474, T_PROBE = 0x68c480,
    T_ORDER = 0x68c490, T_ACTION_ORDER = 0x68c4ac, T_ACTION = 0x68c4c8, T_ACTION_SENT = 0x68c4f4,
    T_ACTION_DONE = 0x68c510, T_GO_TO = 0x68c530, T_ROAD_TO = 0x68c544, T_ACTION_END = 0x68c554,
    T_NOTE = 0x68c570,
    T_TREATY_ON = 0x68d444, T_TREATY_OFF = 0x68d458, T_SET_TREATY = 0x68d46c, T_AGENDA_ON = 0x68d480,
    T_AGENDA_OFF = 0x68d494, T_SET_AGENDA = 0x68d4a8, T_ENERGY = 0x68d4bc, T_LOAN = 0x68d4cc, T_MAPS = 0x68d4dc,
    T_TECH = 0x68d4f0, T_PACT_ENDS = 0x68d500, T_WITHDRAWAL = 0x68d514, T_CEDE = 0x68d528, T_DOUBLE_CROSS = 0x68d53c,
    T_DIPLO_LOCK = 0x68d554, T_KEEP_TRYING = 0x68d56c, T_DIPLO_UNLOCK = 0x68d578,
};

static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static char *text(uint32_t addr) { return (char *)game_at(addr); }
static int32_t *field(void *d, int off) { return (int32_t *)((uint8_t *)d + off); }
static void *daemon(void) { return game_at(DAEMON); }
static struct net_locks *locks_of(void *d) { return (struct net_locks *)((uint8_t *)d + D_LOCKS); }
// (Read from the import table at each call, as the original does, so that a sweep's swapped clock reaches both.)
static uint32_t now(void) { return (*(uint32_t(STD **)(void))game_at(0x669368))(); }
static void log_say(uint32_t t, int a, int b, int c) { game_log_say(text(t), a, b, c); }
static void netmsg_pop(uint32_t t, int delay, int unk, int sound) {
    game_netmsg_pop(game_at(NETMSG), text(t), delay, unk, (char *)(intptr_t)sound);
}
static void netmsg_close(void) { game_netmsg_close(game_at(NETMSG)); }

// Whether faction `f` has a pact (treaty bit 1) with `other`.
static int has_pact(int f, int other) { return game_factions[f].diplo_status[other] & 1; }
static struct map_tile *square(int x, int y) { return *game_map + (*word(MAP_HALF_WIDTH) * y + (x >> 1)); }
static uint8_t *tile_bytes(int x, int y) { return (uint8_t *)square(x, y); }
// x + dx wrapped round the map unless the map does not wrap.
static int wrap_x(int x) {
    if (*(uint8_t *)game_at(MAP_FLAGS) & 1) return x;
    if (x < 0) return x + *game_map_width;
    if (x >= *game_map_width) return x - *game_map_width;
    return x;
}

// ---- The waits ---------------------------------------------------------------------------------------------------

// One pass of a wait: the pump, a message from the network library handled, the lock table's tick, the
// network's pump.
static void wait_pass(void *d) {
    game_do_all_tasks();
    int a, b;
    void *p = game_net_poll(daemon(), &a, &b);
    if (p) game_net_process(d, p, b, a);
    lock_tick(locks_of(d));
    game_net_pump();
}

// Waits while the daemon's `word` holds `value`: the attack-mode word kept, the automated counter raised, the
// NetMsg `t` shown once `ms` have passed, given up when the game is to end.
static void wait_while(void *d, int32_t *w, int value, unsigned ms, uint32_t t) {
    int32_t attack = *word(ATTACK);
    ++*word(AUTOMATED);
    uint32_t start = now();
    int shown = 0;
    while (*w == value) {
        if (*word(LEAVE)) break;
        if (!shown && now() - start > ms) {
            netmsg_pop(t, 0, 2, 0);
            shown = 1;
        }
        wait_pass(d);
    }
    if (shown) netmsg_close();
    --*word(AUTOMATED);
    *word(ATTACK) = attack;
}

// 0x5303b0: the same with the text and the word given (net_order_veh's synch); answers 0, which the callers add to
// the waits' count.
int THISCALL net_wait(void *d, const char *t, int32_t *w, int value, unsigned ms) {
    int32_t attack = *word(ATTACK);
    ++*word(AUTOMATED);
    uint32_t start = now();
    int shown = 0;
    if (*w == value) {
        while (!*word(LEAVE)) {
            if (!shown && now() - start > ms) {
                game_netmsg_pop(game_at(NETMSG), (char *)t, 0, 2, NULL);
                shown = 1;
            }
            wait_pass(d);
            if (*w != value) break;
        }
        if (shown) netmsg_close();
    }
    --*word(AUTOMATED);
    *word(ATTACK) = attack;
    return 0;
}

// ---- The daemon's methods ----------------------------------------------------------------------------------------

// 0x530320: a message from the network library handled; 1 if there was one.
int THISCALL net_receive(void *d) {
    int a, b;
    void *p = game_net_poll(daemon(), &a, &b);
    if (!p) return 0;
    game_net_process(d, p, b, a);
    return 1;
}

// 0x530360: the daemon's pump, which a network game's waits use in place of do_all_tasks.
void THISCALL net_daemon_pump(void *d) {
    game_do_all_tasks();
    int a, b;
    void *p = game_net_poll(daemon(), &a, &b);
    if (p) game_net_process(d, p, b, a);
    lock_tick(locks_of(d));
    game_net_pump();
}

// 0x530d00: the lock released (the other players told).
int THISCALL net_unlock(void *d) {
    if (!*word(NET)) return 0;
    log_say(T_RELEASE, *word(PLAYER), 0, 0);
    int r = message_data(0x2212, 0, 0, 0, 0, 0);
    *field(d, D_EXEC) = 0;
    *field(d, D_LOCKED) = 0;
    *field(d, D_MAYBE) = 0;
    *field(d, D_RETRY) = 0;
    return r;
}

// 0x5304a0: asks for a channel to talk to faction `b` as `a`; 1 once granted, 0 outside a network game or when it
// was not.
int THISCALL net_talk(void *d, int a, int b) {
    if (!*word(NET)) return 0;
    if (*field(d, D_TALK)) return 1;
    log_say(T_TALK, *word(PLAYER), 0, 0);
    *field(d, D_TALK) = 1;
    *field(d, D_TALK_ACK) = 0;
    message_data(0x8240, 0, a, b, 0, 0);
    wait_while(d, field(d, D_TALK_ACK), 0, 0x640, T_AWAIT_CHANNEL);
    if (*field(d, D_TALK_ACK) < 2) return 0;
    *field(d, D_TALK) = 0;
    return 1;
}

// 0x530600: the channel given back.
int THISCALL net_talk_end(void *d) {
    if (!*word(NET)) return 0;
    int r = message_data(0x8241, 0, 0, 0, 0, 0);
    *field(d, D_TALK) = 0;
    return r;
}

// The common end of net_lock and net_add_global when the lock was not had: a NetMsg after the first failure
// (unless an action is in progress), and the lock word cleared. Answers 1.
static int lock_failed(void *d, uint32_t refused, uint32_t failed) {
    if (!*field(d, D_ACTION)) {
        int n = ++*field(d, D_RETRY);
        if (n > 0 || *field(d, D_ACK) > 2) {
            netmsg_pop(*field(d, D_ACK) == 2 ? refused : failed, 0x1388, 2, 0);
            *field(d, D_RETRY) = 0;
        }
    }
    *field(d, D_LOCKED) = 0;
    return 1;
}

// 0x530630: asks the host for the lock of the square (x, y) and the request's words; 0 once granted, 1 when not
// (or another is held), 0 outside a network game.
int THISCALL net_lock(void *d, int flags, int x, int y, int a, int b, int c) {
    if (!*word(NET)) return 0;
    *word(NET_FAIL) = 0;
    if (*field(d, D_LOCKED)) {
        if (!*field(d, D_ACTION)) netmsg_pop(T_MOVE_PENDING, 0, 2, 0);
        return 1;
    }
    *field(d, D_LOCKED) = 1;
    *field(d, D_ACK) = 0;
    *field(d, D_ACK2) = 0;
    log_say(T_LOCK, *word(PLAYER), x, y);
    message_lock(0x2210, flags, x, y, a, b, c, 0);
    wait_while(d, field(d, D_ACK), 0, 0x640, T_AWAIT_LOCK);
    if (*field(d, D_ACK) == 1) {
        *field(d, D_RETRY) = 0;
        if (flags & 2) wait_while(d, field(d, D_ACK2), 0, 0x320, T_AWAIT_LOCK2);
        if (!*word(NET_FAIL)) return 0;
        *field(d, D_ACK) = 2;
    }
    return lock_failed(d, T_REFUSED, T_FAILED);
}

// 0x530920: another square added to the lock held; 0 once granted, 1 when not (with a NetMsg), 1 with no lock
// held, 0 outside a network game.
int THISCALL net_add_lock(void *d, int a, int b, int c) {
    if (!*word(NET)) return 0;
    if (!*field(d, D_LOCKED)) return 1;
    log_say(T_ADD_LOCK, *word(PLAYER), 0, 0);
    *field(d, D_ACK) = 0;
    message_lock(0x2215, a, b, c, 0, -1, -1, 0);
    wait_while(d, field(d, D_ACK), 0, 0x640, T_AWAIT_ADD);
    if (*field(d, D_ACK) != 1) netmsg_pop(T_NO_ADD, 0x1388, 2, 0);
    return *field(d, D_ACK) != 1;
}

// 0x530aa0: asks for the global lock; 0 once granted, 1 when not, 0 outside a network game.
int THISCALL net_add_global(void *d) {
    if (!*word(NET)) return 0;
    *word(NET_FAIL) = 0;
    *field(d, D_ACK) = 0;
    *field(d, D_ACK2) = 0;
    message_data(0x2211, 0, 0, 0, 0, 0);
    wait_while(d, field(d, D_ACK), 0, 0x640, T_AWAIT_GLOBAL);
    if (*field(d, D_ACK) == 1) {
        wait_while(d, field(d, D_ACK2), 0, 0x320, T_AWAIT_GLOBAL2);
        if (!*word(NET_FAIL)) {
            *field(d, D_RETRY) = 0;
            return 0;
        }
        *field(d, D_ACK) = 2;
    }
    return lock_failed(d, T_GLOBAL_REFUSED, T_GLOBAL_FAILED);
}

// 0x530d50: the lock of a base's square, logged always: 0 outside a network game or once granted (or, while
// quitting, the base marked for a later synch), 1 while the network waits or a base is locked.
int THISCALL net_lock_base(void *d, int base, int a, int b, int c) {
    log_say(T_LOCK_BASE, *word(QUITTING), *word(NET_WAIT), *word(LOG_WORD));
    if (!*word(NET)) return 0;
    if (*word(QUITTING)) {
        game_bases[base].state |= 0x10000000;
        message_data(0x4304, 0, 0, 0, 0, 0);
        return 0;
    }
    if (*word(NET_WAIT)) return 1;
    if (*field(d, D_BASE_LOCKED)) return 1;
    struct base *B = &game_bases[base];
    log_say(T_LOCK_BASE_NEEDS, base, B->x, B->y);
    return net_lock(d, a | 4, B->x, B->y, 0, b, c);
}

// The synch of net_unlock_base, net_await_synch and the orders: until the other players acknowledge it.
static void await_synch_word(void *d) {
    *field(d, D_SYNCH) = 1;
    log_say(T_AWAIT_SYNCH, *word(PLAYER), 0, 0);
    wait_while(d, field(d, D_SYNCH), 1, 0x7d0, T_AWAIT_SYNCH_MSG);
    if (!*field(d, D_SYNCH)) log_say(T_SYNCH_LOST, *word(PLAYER), 0, 0);
}

// 0x530e50: a base's synch and the lock released, logged always.
void THISCALL net_unlock_base(void *d, int base) {
    log_say(T_UNLOCK_BASE, *word(BASE_SYNCH), base, 0);
    if (!*word(NET) || !*word(BASE_SYNCH)) return;
    log_say(T_UNLOCK_SYNCH, 0, 0, 0);
    synch_base(base);
    if (!*word(NET)) return;
    await_synch_word(d);
    *field(d, D_SYNCH) = 0;
    net_unlock(d);
}

// 0x531020: the lock of a unit's square; 0 once granted (the order then awaits its execution), 1 when not or when
// the player's turn is done, 0 outside a network game. The unit word may change while it waits.
int THISCALL net_lock_veh(void *d, int32_t *veh, int type, int a, int b, int c) {
    if (!*word(NET)) return 0;
    if ((*word(TURN_DONE) & (1 << *word(PLAYER))) && !(*(uint8_t *)game_at(NET_FLAGS) & 0x10)) {
        netmsg_pop(T_ALREADY_DONE, 0, 2, 0);
        return 1;
    }
    *field(d, D_VEH) = (int32_t)(intptr_t)veh;
    struct veh *V = &game_vehs[*veh];
    if (!net_lock(d, type, V->x, V->y, c, a, b) && *veh >= 0) {
        *field(d, D_EXEC) = 1;
        *field(d, D_1BC0) = 0;
        return 0;
    }
    *field(d, D_VEH) = 0;
    return 1;
}

// 0x5310f0: the lock released and the action ended.
int THISCALL net_unlock_veh(void *d) {
    int r = net_unlock(d);
    *field(d, D_VEH) = 0;
    *field(d, D_ACTION) = 0;
    return r;
}

// 0x531150: a unit's lock for an automated order, asked for again every quarter second until granted or the game
// is to end; answers the leave word.
int THISCALL net_auto_lock(void *d, int32_t *veh, int type) {
    if (!*word(NET)) return 0;
    log_say(T_AUTO_LOCK, *veh, (int8_t)game_vehs[*veh].order, 0);
    ++*word(AUTOMATED);
    uint32_t start = now(), last = start;
    *field(d, D_AUTO) = 1;
    int shown = 0;
    if (!*word(LEAVE)) {
        do {
            if (!net_lock_veh(d, veh, type, -1, -1, 0)) break;
            if (!shown && now() - start > 0x1f4) {
                netmsg_pop(T_AWAIT_ORDERS, 0, 2, 0);
                shown = 1;
            } else {
                log_say(T_AUTO_RETRY, *veh, 0, 0);
                while (now() - last < 0xfa && !*word(LEAVE)) wait_pass(d);
                last = now();
            }
            game_net_pump();
        } while (!*word(LEAVE));
        if (shown) netmsg_close();
    }
    log_say(T_AUTO_DONE, *veh, (int8_t)game_vehs[*veh].order, 0);
    *field(d, D_AUTO) = 0;
    --*word(AUTOMATED);
    return *word(LEAVE);
}

// The wait for an order's execution (net_await_exec, the orders).
static void await_exec_word(void *d) {
    log_say(T_AWAIT_EXEC, *word(PLAYER), 0, 0);
    wait_while(d, field(d, D_EXEC), 1, 0x7d0, T_AWAIT_EXEC_MSG);
    log_say(T_EXEC_DONE, *word(PLAYER), 0, 0);
}

// 0x531300: waits for an order's execution and, with `release`, releases the lock.
int THISCALL net_await_exec(void *d, int release) {
    if (!*word(NET)) return 0;
    await_exec_word(d);
    int r = release;
    if (release) {
        if (*word(NET)) r = net_unlock(d);
        *field(d, D_VEH) = 0;
        *field(d, D_ACTION) = 0;
    }
    *field(d, D_EXEC) = 0;
    return r;
}

// 0x531480: a synch's acknowledgement awaited.
int THISCALL net_await_synch(void *d) {
    if (!*word(NET)) return 0;
    await_synch_word(d);
    int r = *field(d, D_SYNCH);
    *field(d, D_SYNCH) = 0;
    return r;
}

// 0x5315c0: the answer to a diplomacy message (`code`) awaited.
void THISCALL net_await_diplo(void *d, int code) {
    if (!*word(NET)) return;
    *field(d, D_DIPLO) = code;
    log_say(T_AWAIT_DIPLO, *word(PLAYER), 0, 0);
    wait_while(d, field(d, D_DIPLO), code, 0x7d0, T_AWAIT_DIPLO_MSG);
    if (!*field(d, D_DIPLO)) log_say(T_DIPLO_LOST, *word(PLAYER), 0, 0);
    *field(d, D_DIPLO) = 0;
}

// 0x531700: a unit's lock unless `a` says it is not wanted (0) or one is held (1, a NetMsg from the second time on).
// Outside a network game the retry count is cleared and the answer is 0.
int THISCALL net_maybe_lock(void *d, int32_t *veh, int a, int b, int x, int y, int type) {
    if (a) return 0;
    if (*field(d, D_LOCKED)) {
        if (!*field(d, D_ACTION) && ++*field(d, D_MAYBE) > 1) netmsg_pop(T_PENDING, 0, 2, 0);
        return 1;
    }
    *field(d, D_MAYBE) = 0;
    return net_lock_veh(d, veh, b | 4, x, y, type);
}

// An order refused before it is sent (a probe team, a base about to change hands): the unit's orders cleared and
// synched, the synch awaited, the lock released.
static void cancel_order(void *d, int veh) {
    if (*field(d, D_ACTION)) {
        struct veh *V = &game_vehs[veh];
        V->order = 0;
        V->state &= 0xfcffbdff;
        synch_veh(veh);
        if (!*word(NET)) goto done;
        int32_t *w = field(d, D_SYNCH);
        *w = 1;
        log_say(T_AWAIT_SYNCH, *word(PLAYER), 0, 0);
        *word(WAITED) += net_wait(d, text(T_AWAIT_SYNCH_MSG), w, 1, 0x7d0);
        if (!*w) log_say(T_SYNCH_LOST, *word(PLAYER), 0, 0);
        *w = 0;
    }
    if (*word(NET)) net_unlock(d);
done:
    *field(d, D_VEH) = 0;
    *field(d, D_ACTION) = 0;
}

// Whether a unit's step onto (x, y) in a network game needs the global lock: a base or a unit of a faction without
// a pact there.
static int step_contested(int veh, int x, int y, int base, int fac) {
    int contested = 0;
    if (base >= 0) {
        int bfac = game_bases[base].faction;
        if (bfac != fac && !has_pact(fac, bfac)) {
            uint8_t *t = tile_bytes(x, y);
            int owner = t[2] & 0xf;
            if (!(t[8] & 2) || owner >= 8 || game_bases[base].pop_size <= 1) contested = 1;
        }
    }
    if (game_planet_buster(veh)) {
        int top = game_stack_fix(game_veh_at(x, y));
        if (top >= 0) {
            int vfac = game_vehs[top].faction;
            if (vfac != fac && !has_pact(fac, vfac)) return 1;
        }
    }
    return contested;
}

// Whether the unit has moves left after its step (veh_speed less those spent: more than 0, or past 999).
static int moves_left(int veh) {
    int m = game_veh_speed(veh, 0) - game_vehs[veh].moves_spent;
    if (m < 0) return 0;
    return m > 999 || m != 0;
}

// 0x531780: a unit's step in direction `dir`: order_veh outside a network game, else locked, sent, awaited and
// followed by a quarter second's pump when a human neighbour with a pact of a certain kind may answer.
int THISCALL net_order_veh(void *d, int veh, int dir, int unk) {
    if (!*word(NET)) return game_order_veh(veh, dir, 3);
    int32_t v = veh;
    if (!unk) {
        if (*field(d, D_LOCKED)) {
            if (!*field(d, D_ACTION) && ++*field(d, D_MAYBE) > 1) netmsg_pop(T_PENDING, 0, 2, 0);
            return 0;
        }
        *field(d, D_MAYBE) = 0;
        if (net_lock_veh(d, &v, 4, -1, -1, 0)) return 0;
    }
    int x = wrap_x(game_vehs[v].x + word(NEAR_X)[dir]);
    int y = game_vehs[v].y + word(NEAR_Y)[dir];
    int fac = game_vehs[v].faction;
    int base = game_base_at(x, y);
    game_vehs[v].unk_2c[0] = 0;
    int contested = step_contested(v, x, y, base, fac);
    if (contested && net_add_global(d)) {
        cancel_order(d, v);
        return 0;
    }
    if (!game_order_veh(v, dir, 1) || !moves_left(v)) {
        if (*word(NET)) net_unlock(d);
        *field(d, D_VEH) = 0;
        *field(d, D_ACTION) = 0;
        return 0;
    }
    if (game_protos[game_vehs[v].proto].plan == 11 && base >= 0 && fac != game_bases[base].faction) {
        if (!game_stack_check(game_veh_at(x, y), 2, 11, -1, -1) && !contested) {
            if (net_add_global(d)) {
                cancel_order(d, v);
                netmsg_pop(T_PROBE, 0x1388, 0, 0);
                return 0;
            }
            goto send;
        }
    }
    if (base >= 0 && game_bases[base].pop_size <= 1 && (game_vehs[v].state & 0x80000) && !contested) {
        if (net_add_global(d)) {
            cancel_order(d, v);
            return 0;
        }
    }
send:
    log_say(T_ORDER, v, dir, 0);
    message_veh(0x2401, v, dir, 0);
    if (!unk && *word(NET)) {
        log_say(T_AWAIT_EXEC, *word(PLAYER), 0, 0);
        int32_t *w = field(d, D_EXEC);
        *word(WAITED) += net_wait(d, text(T_AWAIT_EXEC_MSG), w, 1, 0x7d0);
        log_say(T_EXEC_DONE, *word(PLAYER), 0, 0);
        if (*word(NET)) net_unlock(d);
        *field(d, D_VEH) = 0;
        *field(d, D_ACTION) = 0;
        *w = 0;
    }
    // A human faction next to the step, in a vendetta's state 0x10 towards the player, with a unit that can still
    // move: its answer is given a quarter second.
    int answer = 0;
    for (int i = 0; i < 21; i++) {
        int x2 = wrap_x(x + word(RADIUS_X)[i]);
        int y2 = word(RADIUS_Y)[i] + y;
        if (y2 < 0 || y2 >= *game_map_height || x2 < 0 || x2 >= *game_map_width) continue;
        uint8_t *t = tile_bytes(x2, y2);
        if (!(t[8] & 3)) continue;
        int owner = t[2] & 0xf;
        if (owner >= 8 || owner == *word(PLAYER)) continue;
        if (!(game_factions[owner].diplo_status[*word(PLAYER)] & 0x10)) continue;
        if (!(*game_human_factions & (1 << owner))) continue;
        for (int u = game_veh_at(x2, y2); u >= 0; u = game_vehs[u].next_in_stack)
            if (game_vehs[u].faction == owner && moves_left(u)) answer = 1;
    }
    if (answer) {
        uint32_t start = now();
        struct net_locks *l = locks_of(d);
        do {
            game_do_all_non_input();
            int a, b;
            void *p = game_net_poll(daemon(), &a, &b);
            if (p) game_net_process(d, p, b, a);
            lock_tick(l);
        } while (!*word(LEAVE) && now() - start < 0x1f4);
    }
    return 1;
}

// 0x532140: an airdrop onto (x, y): action_airdrop outside a network game, else locked, sent and awaited.
int THISCALL net_airdrop(void *d, int veh, int x, int y) {
    if (!*word(NET)) return game_action_airdrop(veh, x, y, 3);
    if (*field(d, D_LOCKED)) {
        if (!*field(d, D_ACTION) && ++*field(d, D_MAYBE) > 1) netmsg_pop(T_PENDING, 0, 2, 0);
        return 0;
    }
    *field(d, D_MAYBE) = 0;
    int32_t v = veh;
    if (net_lock_veh(d, &v, 4, x, y, 4)) return 0;
    int base = game_base_at(x, y);
    if (base >= 0) {
        int bfac = game_bases[base].faction, fac = game_vehs[v].faction;
        if (bfac != fac && !has_pact(fac, bfac)) {
            uint8_t *t = tile_bytes(x, y);
            if (!(t[8] & 2) || (t[2] & 0xf) >= 8) {
                if (net_add_global(d)) {
                    cancel_order(d, v);
                    return 0;
                }
            }
        }
    }
    if (!game_action_airdrop(v, x, y, 1) || !moves_left(v)) {
        if (*word(NET)) net_unlock(d);
        *field(d, D_VEH) = 0;
        *field(d, D_ACTION) = 0;
        return 0;
    }
    message_data(0x2403, 0, v, x, y, 0);
    if (!*word(NET)) return 1;
    log_say(T_AWAIT_EXEC, *word(PLAYER), 0, 0);
    wait_while(d, field(d, D_EXEC), 1, 0x7d0, T_AWAIT_EXEC_MSG);
    log_say(T_EXEC_DONE, *word(PLAYER), 0, 0);
    if (*word(NET)) net_unlock(d);
    *field(d, D_VEH) = 0;
    *field(d, D_ACTION) = 0;
    *field(d, D_EXEC) = 0;
    return 1;
}

// 0x532570: a unit's standing order carried out: action outside a network game, else by the order (orders 4 to
// 0x17 sent and awaited, go-to 0x18 and 0x58 and road-to 0x1b, 0x1c run here) after an automated lock unless
// `unk`. Other orders are logged and end the action; answers 1 once carried out.
int THISCALL net_action(void *d, int veh, int unk) {
    if (!*word(NET)) return game_action(veh);
    int8_t order = (int8_t)game_vehs[veh].order;
    int kind, type;
    if (order >= 4 && order < 0x18) kind = 0, type = order == 0x14 || order == 0x15 ? 0xc : 0;
    else if (order == 0x18 || order == 0x58) kind = 1, type = 4;
    else if (order == 0x1b || order == 0x1c) kind = 2, type = 4;
    else {
        if (order) log_say(T_ACTION_ORDER, veh, order, 0);
        if (unk) {
            if (*word(NET)) net_unlock(d);
            *field(d, D_VEH) = 0;
            *field(d, D_ACTION) = 0;
        }
        return 0;
    }
    *field(d, D_ACTION) = 1;
    int32_t v = veh;
    if (!unk && net_auto_lock(d, &v, type)) return 0;
    if (kind == 0) {
        log_say(T_ACTION, v, (int8_t)game_vehs[v].order, 0);
        message_veh(0x2404, v, 0, 0);
        log_say(T_ACTION_SENT, 0, 0, 0);
        if (*word(NET)) {
            await_exec_word(d);
            if (*word(NET)) net_unlock(d);
            *field(d, D_VEH) = 0;
            *field(d, D_ACTION) = 0;
            *field(d, D_EXEC) = 0;
        }
        log_say(T_ACTION_DONE, 0, 0, 0);
    } else if (kind == 1) {
        log_say(T_GO_TO, v, 0, 0);
        game_action_go_to(v);
    } else {
        log_say(T_ROAD_TO, 0, 0, 0);
        game_action_road_to(v);
    }
    log_say(T_ACTION_END, 0, 0, 0);
    return 1;
}

// 0x5328c0 (nothing calls it): a faction's note of an order executed.
void THISCALL net_note(void *d, int faction, int value) {
    if (!*field(d, D_NOTE_B)) *field(d, D_NOTE_A) = value;
    if (faction != *word(PLAYER)) return;
    if (*field(d, D_1BC0)) {
        log_say(T_NOTE, 0, 0, 0);
        *field(d, D_1BC0) = 0;
        message_data(0x2214, 0, 0, 0, 0, 0);
        return;
    }
    *field(d, D_EXEC) = 0;
}

// 0x532940: a packet handed to the network library: stamped and broadcast (type bit 0x4000), to `to` or the
// daemon's target (0x8000, and 0x2000 off a host that relays), or to the player's address. 0 outside a network game.
int THISCALL net_send(void *d, void *packet, int size, int to) {
    if (!*word(NET)) return 0;
    uint16_t type = *(uint16_t *)packet;
    int target;
    if (type & 0x4000) {
        *(uint32_t *)((uint8_t *)packet + 8) = now();
        return game_net_send_raw(d, packet, size, 0, 1);
    }
    if (type & 0x8000) {
        target = *word(NET_MODE) == 1 ? to : *field(d, D_TARGET);
    } else if (type & 0x2000) {
        if ((*(uint8_t *)game_at(NET_FLAGS) & 0x10) && !*word(NET_WAIT) && *word(NET_PLAYER) > 0 && *word(NET_MODE) > 1)
            target = game_net_player_target(d, *word(NET_PLAYER));
        else target = *word(NET_MODE) == 1 ? to : *field(d, D_TARGET);
    } else {
        target = *word(NET_MODE) == 1 ? to : game_net_player_target(d, to);
    }
    return game_net_send_raw(d, packet, size, target, 1);
}

// ---- The diplomacy senders ---------------------------------------------------------------------------------------

// A diplomacy message: logged, sent, and with `wait` its answer awaited.
static void diplo_message(uint32_t t, int la, int lb, int lc, int type, int a, int b, int c, int dd, int wait) {
    log_say(t, la, lb, lc);
    message_data(type, 0, a, b, c, dd);
    if (wait) net_await_diplo(daemon(), type & 0xfff);
}

// 0x5391c0, 0x539230, 0x5392a0, 0x539310, 0x539380, 0x5393f0: the treaties and agendas.
void net_treaty_on(int faction, int other, uint32_t status, int wait) {
    if (!*word(NET)) {
        game_treaty_on(faction, other, status);
        return;
    }
    diplo_message(T_TREATY_ON, faction, other, (int)status, 0x2441, faction, other, (int)status, 0, wait);
}
void net_treaty_off(int faction, int other, uint32_t status, int wait) {
    if (!*word(NET)) {
        game_treaty_off(faction, other, status);
        return;
    }
    diplo_message(T_TREATY_OFF, faction, other, (int)status, 0x2442, faction, other, (int)status, 0, wait);
}
void net_set_treaty(int faction, int other, uint32_t status, int on, int wait) {
    if (!*word(NET)) {
        game_set_treaty(faction, other, status, on);
        return;
    }
    diplo_message(T_SET_TREATY, faction, other, (int)status, 0x2443, faction, other, (int)status, on, wait);
}
void net_agenda_on(int faction, int other, uint32_t agenda, int wait) {
    if (!*word(NET)) {
        game_agenda_on(faction, other, agenda);
        return;
    }
    diplo_message(T_AGENDA_ON, faction, other, (int)agenda, 0x2444, faction, other, (int)agenda, 0, wait);
}
void net_agenda_off(int faction, int other, uint32_t agenda, int wait) {
    if (!*word(NET)) {
        game_agenda_off(faction, other, agenda);
        return;
    }
    diplo_message(T_AGENDA_OFF, faction, other, (int)agenda, 0x2445, faction, other, (int)agenda, 0, wait);
}
void net_set_agenda(int faction, int other, uint32_t agenda, int on, int wait) {
    if (!*word(NET)) {
        game_set_agenda(faction, other, agenda, on);
        return;
    }
    diplo_message(T_SET_AGENDA, faction, other, (int)agenda, 0x2446, faction, other, (int)agenda, on, wait);
}

// 0x539460: energy given: each side's credits changed (a faction of 0 is skipped) and the info panel told.
void net_energy(int faction, int amount, int other, int other_amount, int wait) {
    if (!*word(NET)) {
        if (faction) game_factions[faction].energy_credits += amount;
        if (other) game_factions[other].energy_credits += other_amount;
        game_console_update_data(game_at(CONSOLE), 1);
        return;
    }
    diplo_message(T_ENERGY, faction, other, amount, 0x2447, faction, amount, other, other_amount, wait);
}

// 0x539510: a loan's balance and payment towards `other` set; never awaited.
void net_loan(int faction, int other, int balance, int payment) {
    if (!*word(NET)) {
        game_factions[faction].loan_balance[other] = balance;
        game_factions[faction].loan_payment[other] = payment;
        return;
    }
    log_say(T_LOAN, faction, other, balance);
    message_data(0x244e, 0, faction, other, balance, payment);
}

// 0x539580: maps traded.
void net_maps(int faction, int other, int wait) {
    if (!*word(NET)) {
        game_trade_maps(faction, other);
        return;
    }
    diplo_message(T_MAPS, faction, other, 0, 0x2448, faction, other, 0, 0, wait);
}

// 0x5395f0: a tech given (tech_achieved with no theft).
void net_tech(int faction, int tech, int from, int wait) {
    if (!*word(NET)) {
        game_tech_achieve(faction, tech, from, 0);
        return;
    }
    diplo_message(T_TECH, faction, tech, from, 0x244b, faction, tech, from, 0, wait);
}

// 0x539660: a pact ended.
void net_pact_end(int faction, int other, int wait) {
    if (!*word(NET)) {
        game_pact_ends(faction, other);
        return;
    }
    diplo_message(T_PACT_ENDS, 0, 0, 0, 0x244d, faction, other, 0, 0, wait);
}

// 0x5396d0 (nothing calls it): units withdrawn; 1 in a network game.
int net_withdrawal(int faction, int other, int wait) {
    if (!*word(NET)) return game_do_withdrawal(faction, other);
    diplo_message(T_WITHDRAWAL, faction, other, 0, 0x244a, faction, other, 0, 0, wait);
    return 1;
}

// 0x539740: a base ceded.
void net_cede_base(int base, int faction, int wait) {
    if (!*word(NET)) {
        game_give_a_base(base, faction);
        return;
    }
    diplo_message(T_CEDE, base, faction, 0, 0x2449, base, faction, 0, 0, wait);
}

// 0x5397b0: a double cross.
void net_double_cross(int faction, int other, int third, int wait) {
    if (!*word(NET)) {
        game_double_cross(faction, other, third);
        return;
    }
    diplo_message(T_DOUBLE_CROSS, faction, other, third, 0x2440, faction, other, third, 0, wait);
}

// 0x539820: the global lock for the talks, asked for until granted or the game is to end; with `patience`, the
// player asked after ten seconds (or 10000 tries) whether to give up (1 when they do). Logged always; 0 outside a
// network game.
int net_diplo_lock(int patience) {
    log_say(T_DIPLO_LOCK, 0, 0, 0);
    if (patience && patience < 100) patience = 100;
    uint32_t start = now();
    int tries = 0;
    while (!*word(LEAVE)) {
        if (!net_add_global(daemon())) return 0;
        game_net_pump();
        uint32_t t = now();
        if (!patience) continue;
        if (t - start < 10000 && ++tries < 10000) continue;
        if (game_x_pop(text(T_KEEP_TRYING), 0)) return 1;
        tries = 0;
        start = now();
    }
    return 0;
}

// 0x5398c0: the talks' lock released, logged always.
int net_diplo_unlock(void) {
    log_say(T_DIPLO_UNLOCK, 0, 0, 0);
    return net_unlock(daemon());
}

// 0x532a50 (nothing calls it; stdcall): `a` divided by `b` into whole parts and a remainder, *rem = a % b and *parts
// the quotient, raised by one when the remainder is not 0 (truncating division, so a negative quotient is raised
// towards zero as well).
void STD net_split(int a, int *parts, int *rem, int b) {
    int q = a / b;
    *rem = a - q * b;
    *parts = *rem ? q + 1 : q;
}

// ---- The packets -------------------------------------------------------------------------------------------------

// 0x592d70 (nothing calls it): the pace word set, at least 0; answers it.
int net_pace_set(int pace) {
    *word(PACE) = pace;
    if (pace <= 0) *word(PACE) = pace = 0;
    return pace;
}
// 0x592d90 (nothing calls it): a value scaled by the pace, (pace + 16) * value / 16 rounded towards zero.
int net_pace_scale(int value) { return (*word(PACE) + 16) * value / 16; }
// 0x592db0 (nothing calls it): whether (x, y) lies in the rectangle (x0, y0)-(x1, y1), ends included.
int net_in_rect(int x, int y, int x0, int y0, int x1, int y1) { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }

// The head every packet starts with: its type, the player, the time and the packet id.
struct packet_head {
    uint16_t type, pad;
    int32_t player;
    uint32_t time;
    int32_t id;
};
static void head(struct packet_head *h, int type) {
    memset(h, 0, sizeof *h);
    h->type = (uint16_t)type;
    h->player = *word(PLAYER);
    h->time = now();
    h->id = *word(PACKET_ID);
}
// A packet sent with the automated counter raised.
static int send(void *packet, int size, int to) {
    ++*word(AUTOMATED);
    int r = net_send(daemon(), packet, size, to);
    --*word(AUTOMATED);
    return r;
}

// 0x592de0 (nothing calls it): a packet built by the caller.
int net_send_packet(void *packet, int size, int to) { return send(packet, size, to); }

// 0x592e10: a unit's packet.
int message_veh(int type, int a, int b, int to) {
    struct {
        struct packet_head h;
        int32_t a, b;
    } p;
    head(&p.h, type);
    p.a = a, p.b = b;
    return send(&p, 0x18, to);
}

// 0x592e70: a packet with a text (a base's name), copied without a bound as the original does.
int message_base(int type, int a, const char *t, int to) {
    struct {
        struct packet_head h;
        int32_t a;
        char text[0x18 + 0x100];
    } p;
    head(&p.h, type);
    memset(p.text, 0, sizeof p.text);
    p.a = a;
    strcpy(p.text, t);
    return send(&p, 0x2c, to);
}

// 0x592ee0: the commonest packet, four words.
int message_data(int type, int to, int a, int b, int c, int d) {
    struct {
        struct packet_head h;
        int32_t w[4];
    } p;
    head(&p.h, type);
    p.w[0] = a, p.w[1] = b, p.w[2] = c, p.w[3] = d;
    return send(&p, 0x20, to);
}

// 0x592f50 (nothing calls it): eight words in a packet of 0x90 bytes, the rest left as it was.
int message_wide(int type, int to, int a, int b, int c, int d, int e, int f, int g, int h) {
    struct {
        struct packet_head head;
        int32_t w[0x20];
    } p;
    memset(&p, 0, sizeof p);
    head(&p.head, type);
    int32_t v[8] = {a, b, c, d, e, f, g, h};
    memcpy(p.w, v, sizeof v);
    return send(&p, 0x90, to);
}

// 0x592ff0: up to 32 words, the rest zero. Answers the automated counter as it is left, a register the original
// happens to return.
int message_words(int type, int to, const int32_t *words, int count) {
    struct {
        struct packet_head h;
        int32_t w[0x20];
    } p;
    head(&p.h, type);
    memset(p.w, 0, sizeof p.w);
    if (count > 0) memcpy(p.w, words, (size_t)(count < 0x20 ? count : 0x20) * 4);
    ++*word(AUTOMATED);
    net_send(daemon(), &p, 0x90, to);
    return --*word(AUTOMATED);
}

// 0x593090: a lock request's packet, its words in the original's order.
int message_lock(int type, int a1, int a2, int a3, int a4, int a5, int a6, int to) {
    struct {
        struct packet_head h;
        int32_t w[6];
    } p;
    head(&p.h, type);
    p.w[0] = a2, p.w[1] = a3, p.w[2] = a1, p.w[3] = a5, p.w[4] = a6, p.w[5] = a4;
    return send(&p, 0x28, to);
}

// 0x593110: four words and an optional text.
int message_text(int type, int to, const char *t, int a, int b, int c, int d) {
    struct {
        struct packet_head h;
        int32_t w[4];
        char text[0x20 + 0x100];
    } p;
    head(&p.h, type);
    memset(p.text, 0, sizeof p.text);
    p.w[0] = a, p.w[1] = b, p.w[2] = c, p.w[3] = d;
    if (t) strcpy(p.text, t);
    return send(&p, 0x40, to);
}

// 0x593190: a chat line, at most 255 characters.
int message_chat(int type, int to, const char *t) {
    struct {
        struct packet_head h;
        char text[0x100];
    } p;
    head(&p.h, type);
    strncpy(p.text, t, 0x100);
    p.text[0xff] = 0;
    return send(&p, 0x110, to);
}

// 0x593220-0x5934e0: the synch notices, each a code for the daemon's synch (0x532e00) with one or two words.
int net_synch2(int code, int a, int b) {
    typedef int(THISCALL * synch_fn)(void *, int, int, int, int, int, int, int);
    return ((synch_fn)game_net_daemon_synch)(daemon(), code, a, b, 0, 0, 1, 0x2101);
}
int net_synch(int code, int arg) { return net_synch2(code, arg, 0); }
int synch_veh(int veh) { return net_synch(0x11, veh); }               // 0x593220
int synch_base(int base) { return net_synch(0x13, base); }            // 0x593250
int synch_energy(int faction) { return net_synch(0xb, faction); }     // 0x593280
int synch_research(int faction) { return net_synch(0xa, faction); }   // 0x5932b0
int synch_leader(int faction) { return net_synch(6, faction); }       // 0x5932e0
int synch_8(int a) { return net_synch(8, a); }                        // 0x593310
int synch_9(int a) { return net_synch(9, a); }                        // 0x593340
int synch_all(void) { return net_synch(1, 0); }                       // 0x593370 (uncalled)
int synch_alloc(int faction) { return net_synch(0xc, faction); }      // 0x593390
int synch_soc(int faction) { return net_synch(0xd, faction); }        // 0x5933c0
int synch_proto(int proto) { return net_synch(0xe, proto); }          // 0x5933f0
int synch_obs(int proto) { return net_synch(0x10, proto); }           // 0x593420
int synch_pair(int a, int b) { return net_synch2(0x16, a, b); }       // 0x593450
int synch_17(int a) { return net_synch(0x17, a); }                    // 0x593480 (uncalled)
int synch_18(int a) { return net_synch(0x18, a); }                    // 0x5934b0
int synch_23(int a) { return net_synch(0x23, a); }                    // 0x5934e0

// ---- The small questions (0x52dc70, 0x52dba0, 0x5390c0, 0x51dcc0) and the tamper check (0x51e110) ----

// 0x52dc70: whether the player must wait (the Console refuses an order): only in a network game with simultaneous
// turns (the flags' bit 0x10), while another player's turn is being run.
int not_my_turn(void) {
    if (!*word(NET)) return 0;
    if (!(*(uint8_t *)game_at(NET_FLAGS) & 0x10)) return 0;
    return *word(NET_PLAYER) != *word(PLAYER);
}

// 0x52dba0: whether this player runs the turn. With simultaneous turns and no network wait, the player whose
// turn it is (1) or not (0); otherwise the word 0x93e8c0 (set for the host).
int net_is_host(void) {
    int simultaneous = *word(NET_FLAGS) & 0x10, waiting = *word(NET_WAIT);
    if (simultaneous && !waiting) return *word(NET_PLAYER) == *word(PLAYER);
    return *word(NET_HOST);
}

// 0x5390c0: a hotseat password's check number: 0 for an empty password, else one more than the XOR of its bytes
// in upper case (CharUpperA, through the import table). The original copies the password into a 0x108-byte frame
// buffer first (a longer one overruns it); ours copies at most 0x3ff bytes.
int checksum_password(const char *password) {
    if (!strlen(password)) return 0;
    char buf[0x400];
    snprintf(buf, sizeof buf, "%s", password);
    (*(char *(STD **)(char *))game_at(IMP_CHAR_UPPER))(buf);
    uint8_t x = 0;
    for (const char *p = buf; *p; p++) x ^= (uint8_t)*p;
    return x + 1;
}

// 0x51dcc0: a bit of the questions' check-box word (0x9bc06c) set or cleared. The original on_key_click called it
// for the go-to-base popup's boxes; console.c's on_key_click writes the word itself, so nothing reaches it.
void console_check_bit(int bit, int on) {
    if (on) *word(POP_CHECKS) |= 1 << bit;
    else *word(POP_CHECKS) &= ~(1 << bit);
}

// The tamper check's registry calls, through the import table (the sweep swaps the slots for its mocks).
typedef int32_t(STD *reg_create_fn)(uint32_t, const char *, uint32_t, const char *, uint32_t, uint32_t, void *,
                                    uint32_t *, uint32_t *);
typedef int32_t(STD *reg_query_fn)(uint32_t, const char *, uint32_t *, uint32_t *, void *, uint32_t *);
typedef int32_t(STD *reg_set_fn)(uint32_t, const char *, uint32_t, uint32_t, const void *, uint32_t);
typedef int32_t(STD *reg_close_fn)(uint32_t);
static reg_create_fn reg_create(void) { return *(reg_create_fn *)game_at(IMP_REG_CREATE); }
static reg_query_fn reg_query(void) { return *(reg_query_fn *)game_at(IMP_REG_QUERY); }
static reg_set_fn reg_set(void) { return *(reg_set_fn *)game_at(IMP_REG_SET); }
static reg_close_fn reg_close(void) { return *(reg_close_fn *)game_at(IMP_REG_CLOSE); }

// 0x51e090: the tamper table written back to the registry: its next slot and the 50 records. (Nothing calls the
// function: check_tamper has its own copy.)
void tamper_save(void) {
    uint32_t key;
    if (reg_create()(HKLM, text(T_TAMPER_KEY_W), 0, text(TAMPER_CLASS_W), 0, 0xf003f, NULL, &key, NULL)) return;
    reg_set()(key, text(T_TAMPER_NEXT_W), 0, 3, word(TAMPER_NEXT), 4);
    reg_set()(key, text(T_TAMPER_TABLE_W), 0, 3, word(TAMPER_TABLE), 0x4b0);
    reg_close()(key);
}

// 0x51e000: the tamper table read from the registry. (Uncalled likewise.)
void tamper_load(void) {
    uint32_t key, type, size;
    if (reg_create()(HKLM, text(T_TAMPER_KEY_R), 0, text(TAMPER_CLASS_R), 0, 0xf003f, NULL, &key, NULL)) return;
    size = 4;
    reg_query()(key, text(T_TAMPER_NEXT_R), NULL, &type, word(TAMPER_NEXT), &size);
    size = 0x4b0;
    reg_query()(key, text(T_TAMPER_TABLE_R), NULL, &type, word(TAMPER_TABLE), &size);
    reg_close()(key);
}

// 0x51e110: in an e-mail game (0x93a95c, with the game's id 0x93a9ac set) on every load: the record of the loads
// (50 records of 0x18 bytes at 0x93a060, the next slot at 0x93a9f8) is read from the registry, and if this game,
// turn, player and save (0x93a9b4) have been loaded before, the record's count is raised, the other human
// factions' words (0x93a9bc, 0x93a9dc) note the player and the count, the table goes back to the registry and the
// tamper warning is shown; otherwise the load is recorded in the next slot and the table goes back. Outside an
// e-mail game it returns at once.
void check_tamper(void) {
    if (!*word(EMAIL) || !*word(GAME_ID)) return;
    tamper_load();
    int32_t id = *word(GAME_ID), id2 = *word(GAME_ID + 4), turn = *game_turn;
    for (int i = 0; i < 50; i++) {
        int32_t *r = word(TAMPER_TABLE + 0x18 * i);
        if (r[0] != id || r[1] != id2 || r[2] != turn || r[3] != *word(PLAYER) || r[5] != *word(GAME_ID + 8)) continue;
        int32_t count = ++r[4];
        int player = *word(PLAYER);
        uint8_t *humans = (uint8_t *)game_at(HUMANS);
        for (int f = 1; f < 8; f++) {
            if (f == player || !(humans[0] & (1 << f)) || !(humans[1] & (1 << f))) continue;
            word(TAMPER_WHO)[f - 1] = player;
            word(TAMPER_COUNT)[f - 1] = count;
        }
        tamper_save();
        ((int (*)(const char *, int))game_at(0x5bf310))(text(T_TAMPERED), 0);
        return;
    }
    int next = *word(TAMPER_NEXT);
    int32_t *r = word(TAMPER_TABLE + 0x18 * next);
    r[0] = id, r[1] = id2, r[2] = turn, r[3] = *word(PLAYER), r[4] = 0, r[5] = *word(GAME_ID + 8);
    *word(TAMPER_NEXT) = (next + 1) % 50;
    tamper_save();
}

// ---- The lock table ----------------------------------------------------------------------------------------------

// The squares a lock square covers: a radius of 25 squares (81 with flag 8) when flag 4 is set without 0x10, else
// the square alone.
static int lock_reach(uint32_t flags) {
    if ((flags & 4) && !(flags & 0x10)) return flags & 8 ? 0x51 : 0x19;
    return 1;
}

// 0x58fd90: a held lock square's map squares released and the square cleared.
void THISCALL lock_square_release(struct net_lock_square *s, int faction) {
    uint32_t flags = s->flags;
    if (!(flags & 1)) return;
    if (s->y >= 0 && s->y < *game_map_height && s->x >= 0 && s->x < *game_map_width) {
        int n = lock_reach(flags);
        for (int i = 0; i < n; i++) {
            int x = wrap_x(word(RADIUS_X)[i] + s->x);
            int y = word(RADIUS_Y)[i] + s->y;
            if (y < 0 || y >= *game_map_height || x < 0 || x >= *game_map_width) continue;
            game_map_unlock_square(x, y, faction);
        }
    }
    s->flags = 0;
    s->y = -1;
    s->x = -1;
}

// 0x58fe80: a lock square taken at (x, y); 1 when one of its map squares is held by another faction (the squares
// already taken stay taken).
int THISCALL lock_square_take(struct net_lock_square *s, int faction, int flags, int x, int y) {
    s->flags = (uint32_t)flags | 1;
    s->x = x;
    s->y = y;
    if (y < 0 || y >= *game_map_height || x < 0 || x >= *game_map_width) return 0;
    int n = lock_reach((uint32_t)flags);
    for (int i = 0; i < n; i++) {
        int x2 = wrap_x(word(RADIUS_X)[i] + s->x);
        int y2 = word(RADIUS_Y)[i] + s->y;
        if (y2 < 0 || y2 >= *game_map_height || x2 < 0 || x2 >= *game_map_width) continue;
        if (game_map_lock_square(x2, y2, faction)) return 1;
    }
    return 0;
}

// 0x58ff70: an entry's squares emptied.
void THISCALL lock_entry_clear(struct net_lock_entry *e) {
    for (int i = 0; i < 2; i++) {
        e->square[i].flags = 0;
        e->square[i].y = -1;
        e->square[i].x = -1;
    }
    e->busy = 0;
}

// 0x58ffa0: whether either of an entry's squares is held.
int THISCALL lock_entry_busy(struct net_lock_entry *e) {
    for (int i = 0; i < 2; i++)
        if (e->square[i].flags & 1) return 1;
    return 0;
}

// 0x58ffc0: an entry's squares released.
void THISCALL lock_entry_release(struct net_lock_entry *e, int faction) {
    for (int i = 0; i < 2; i++) lock_square_release(&e->square[i], faction);
    e->busy = 0;
}

// 0x590000 (uncalled): both squares taken, or released again when either is refused (1).
int THISCALL lock_entry_take(struct net_lock_entry *e, int faction, int f1, int x1, int y1, int f2, int x2, int y2) {
    lock_entry_clear(e);
    if (!lock_square_take(&e->square[0], faction, f1, x1, y1) && !lock_square_take(&e->square[1], faction, f2, x2, y2))
        return 0;
    lock_entry_release(e, faction);
    return 1;
}

// 0x5900a0 (uncalled): the second square taken alone.
int THISCALL lock_entry_take_second(struct net_lock_entry *e, int faction, int flags, int x, int y) {
    return lock_square_take(&e->square[1], faction, flags | 0x10, x, y);
}

// 0x590140 (lock_clear's second half): the lock bits (0x38 of byte 5) of every map square cleared.
void lock_map_clear(void) {
    for (int i = 0; i < *game_map_area; i++) ((uint8_t *)&(*game_map)[i])[5] &= 0xc7;
}

// 0x5900d0: the table emptied and the map's lock bits cleared.
void THISCALL lock_clear(struct net_locks *l) {
    l->holder = 0;
    l->pending = 0;
    l->unk_e8 = 0;
    for (int f = 0; f < 8; f++) lock_entry_clear(&l->entry[f]);
    lock_map_clear();
}

// 0x590170: a faction's locks released, and the global lock if it holds it.
void THISCALL lock_release_faction(struct net_locks *l, int faction) {
    if (l->holder == faction) l->holder = 0, l->pending = 0;
    lock_entry_release(&l->entry[faction], faction);
}

// Whether a faction other than the holder still has a square held (factions 1 to 7).
static int others_busy(struct net_locks *l) {
    for (int f = 1; f < 8; f++)
        if (f != l->holder && lock_entry_busy(&l->entry[f])) return 1;
    return 0;
}

// 0x5901d0: on the machine that keeps the locks, the global lock's grant sent once no one else holds a square.
void THISCALL lock_tick(struct net_locks *l) {
    if (!game_net_is_host() || !l->pending) return;
    if (others_busy(l)) return;
    int holder = l->holder;
    l->pending = 0;
    message_data(0x1205, holder, 0, 0, 0, 0);
}

// 0x590240: the same test for `faction`, without the message; 1 when the grant is due.
int THISCALL lock_check(struct net_locks *l, int faction) {
    if (!game_net_is_host()) return 0;
    if (!l->pending) return 0;
    if (faction != l->holder) return 0;
    if (others_busy(l)) return 0;
    l->pending = 0;
    return 1;
}

// 0x5902c0: the global lock taken for `faction` unless another holds it (1).
int THISCALL lock_global(struct net_locks *l, int faction) {
    if (l->holder && l->holder != faction) return 1;
    l->holder = faction;
    l->pending = 1;
    return 0;
}

// 0x590300: a faction's two lock squares taken (flag 2 of `flags`: with the global lock); 1 when refused, everything
// it took then given back.
int THISCALL lock_take(struct net_locks *l, int faction, int flags, int x1, int y1, int f2, int x2, int y2) {
    if (l->holder && l->holder != faction) return 1;
    int global = flags & 2;
    if (global) {
        l->holder = faction;
        l->pending = 1;
    }
    struct net_lock_entry *e = &l->entry[faction];
    lock_entry_clear(e);
    if (lock_square_take(&e->square[0], faction, flags, x1, y1) || lock_square_take(&e->square[1], faction, f2, x2, y2)) {
        lock_entry_release(e, faction);
        if (l->holder == faction) l->pending = 0, l->holder = 0;
        return 1;
    }
    if (global && game_net_is_host() && l->pending && !others_busy(l)) {
        int holder = l->holder;
        l->pending = 0;
        message_data(0x1205, holder, 0, 0, 0, 0);
    }
    return 0;
}

// 0x590470: a faction's second lock square taken alone.
int THISCALL lock_take_second(struct net_locks *l, int faction, int flags, int x, int y) {
    return lock_square_take(&l->entry[faction].square[1], faction, flags | 0x10, x, y);
}

// 0x5904a0: whether a lock is held: the global lock, or a square of a faction whose bit is set in both of the
// first two bytes of the human factions' word.
int THISCALL lock_any_human(struct net_locks *l) {
    if (l->holder) return 1;
    uint8_t humans = *game_human_factions, second = game_human_factions[1];
    for (int f = 1; f < 8; f++)
        if ((humans & (1 << f)) && (second & (1 << f)) && lock_entry_busy(&l->entry[f])) return 1;
    return 0;
}

// ---- Shadow mode -------------------------------------------------------------------------------------------------
//
// The wrappers' single-player paths are checked on every call: a SHADOW_WRITER over the daemon's words, the network
// globals and the lock table (and the factions for net_energy and net_loan, the map for the lock table's helpers).
// Their log_say lines and NetMsgs are held and compared by quiet.c. In a network game (which Chiron never plays) the
// original runs unchecked.
//
// The wrappers whose single-player path is a call (the senders, the orders) are checked against a mock of that call:
// shadow-only hooks in front of the callee (treaty_on, order_veh and the rest) record each call's arguments and
// make up an answer while the original runs, then compare ours call by call and give it the same answers; the
// original is then run for real, so the callee's own check sees the call as before.
//
// The sweep checks the single-player paths over made-up arguments and states, compares the debug log the logging
// ones write with the original's (both written into scratch files), checks the uncalled functions through their
// hooks like the rest, and walks the network branches: on a protected copy with the network word set, the network
// library (poll, send, the message handler, a player's address), the pump, the network's pump and the daemon's synch
// are mocked too, each packet sent is recorded by its defined bytes, and the network's pump ends each wait after a
// few passes by setting the leave word. Two things the sweep must not do: run net_receive outside a network game (the
// library it polls is not set up, and the original jumps through an empty pointer), or give message_words more than
// 32 words (the original copies `count` words over its own frame). The game calls these functions seldom, so the
// sweep is chained from checksum's (its `also`), which relations' runs every turn.

extern struct hook_module netwrap_module;
#define NW (&netwrap_module)

static void net_writes(struct hook_writes *w) {
    void *d = daemon();
    hooks_writes_add(w, field(d, D_ACK2), 4);
    hooks_writes_add(w, field(d, D_NOTE_A), D_MAYBE + 4 - D_NOTE_A);
    hooks_writes_add(w, word(NET_FAIL), 0xc);
    hooks_writes_add(w, word(ATTACK), 4);
    hooks_writes_add(w, word(WAITED), 4);
    hooks_writes_add(w, locks_of(d), sizeof(struct net_locks));
}
static void map_writes(struct hook_writes *w) {
    net_writes(w);
    hooks_writes_add(w, *game_map, (size_t)*game_map_area * sizeof(struct map_tile));
}
static void faction_writes(struct hook_writes *w) {
    net_writes(w);
    hooks_writes_add(w, game_factions, sizeof(struct faction_data) * 8);
}

// The entry of a checked wrapper: the original unchecked in a network game.
#define NW_ENTRY(ret, cc, name, params, args)                    \
    static ret cc shadow_##name params {                         \
        if (hooks_nested) SHADOW_TAIL_##ret(orig_##name args);   \
        if (shadow_bypass()) SHADOW_TAIL_##ret(name args);       \
        stats_##name.calls++;                                    \
        shadow_tick(NW);                                         \
        if (*word(NET)) SHADOW_TAIL_##ret(orig_##name args);     \
        SHADOW_TAIL_##ret(check_##name args);                    \
    }
#define CDECL_
#define NW_WRITER(ret, name, params, args, writes, fmt, ...)                                         \
    SHADOW_WRITER_CHECK(ret, name, params, args, orig_##name args, writes, fmt, __VA_ARGS__)         \
    NW_ENTRY(ret, CDECL_, name, params, args)
#define NW_WRITER_T(ret, name, params, args, writes, fmt, ...)       \
    SHADOW_DECLARE_T(ret, name, params)                              \
    SHADOW_WRITER_BODY(ret, name, params, args, writes, fmt, __VA_ARGS__) \
    NW_ENTRY(ret, THISCALL, name, params, args)

// A function nothing calls: hooked like the others (its sweep check is the only thing that reaches it).
#define NW_DECL_PLAIN(ret, name, params, args, writes, fmt, ...) \
    SHADOW_WRITER_CHECK(ret, name, params, args, orig_##name args, writes, fmt, __VA_ARGS__) \
    NW_ENTRY(ret, CDECL_, name, params, args)

// ---- The mocks ----

enum { MOCK_OFF, MOCK_RECORD, MOCK_REPLAY };
static int mock_mode;
struct mock_call {
    uint32_t addr;
    int n;
    int32_t a[8];
    uint32_t hash;
    int32_t answer;
};
enum { MOCK_MAX = 512 };
static struct mock_call mock_log[MOCK_MAX];
static int mock_n, mock_cursor, mock_overflow;
static char mock_diff[200];
// The made-up answers: the tail callees', and the network sweep's knobs, which each run starts from.
static int32_t mock_answer_base;
static int mock_polls, mock_pumps, mock_poll_after, mock_pump_limit, mock_effect;
static int mock_wide;  // a 0x90-byte packet with only its first 0x30 bytes set (message_wide)
static uint8_t mock_last_packet[0x900];  // the last packet sent while mocking
static int mock_last_size;

static uint32_t mix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

static int mock_heap_used;  // (the mocked mem_get's arena, below: each run starts it afresh)
static void mock_start(void) {
    mock_heap_used = 0;
    mock_mode = MOCK_RECORD;
    mock_n = mock_cursor = mock_overflow = 0;
    mock_diff[0] = 0;
    mock_polls = mock_pumps = 0;
}
static void mock_replay(void) {
    mock_heap_used = 0;
    mock_mode = MOCK_REPLAY;
    mock_cursor = 0;
    mock_polls = mock_pumps = 0;
}
// After ours: what differed in the calls, or NULL.
static const char *mock_end(void) {
    mock_mode = MOCK_OFF;
    if (!mock_diff[0] && mock_cursor != mock_n)
        snprintf(mock_diff, sizeof mock_diff, "made %d of the original's %d mocked calls", mock_cursor, mock_n);
    if (mock_overflow) snprintf(mock_diff, sizeof mock_diff, "too many mocked calls");
    return mock_diff[0] ? mock_diff : NULL;
}

// A mocked callee reached: 0 when not mocking (the call goes on), else 1 with the answer in *answer.
static int mock_enter(uint32_t addr, const int32_t *a, int n, uint32_t hash, int32_t *answer) {
    if (mock_mode == MOCK_OFF) return 0;
    if (mock_mode == MOCK_RECORD) {
        if (mock_n == MOCK_MAX) {
            mock_overflow = 1;
            *answer = 0;
            return 1;
        }
        struct mock_call *c = &mock_log[mock_n];
        memset(c, 0, sizeof *c);
        c->addr = addr, c->n = n, c->hash = hash;
        memcpy(c->a, a, (size_t)n * 4);
        c->answer = mock_answer_base + mock_n++;
        *answer = c->answer;
        return 1;
    }
    struct mock_call *c = mock_cursor < mock_n ? &mock_log[mock_cursor] : NULL;
    if (!c || c->addr != addr || c->n != n || c->hash != hash || memcmp(c->a, a, (size_t)n * 4)) {
        if (!mock_diff[0]) {
            if (!c) snprintf(mock_diff, sizeof mock_diff, "extra call %#x (%d, %d, %d)", addr, n > 0 ? a[0] : 0,
                             n > 1 ? a[1] : 0, n > 2 ? a[2] : 0);
            else
                snprintf(mock_diff, sizeof mock_diff, "call %d: %#x (%d, %d, %d #%08x), original %#x (%d, %d, %d #%08x)",
                         mock_cursor, addr, n > 0 ? a[0] : 0, n > 1 ? a[1] : 0, n > 2 ? a[2] : 0, hash, c->addr,
                         c->a[0], c->a[1], c->a[2], c->hash);
        }
        *answer = c ? c->answer : 0;
        mock_cursor++;
        return 1;
    }
    *answer = c->answer;
    mock_cursor++;
    return 1;
}

// The single-player callees: cdecl, int arguments.
#define MOCK_C(id, addr, params, args, ...)                                   \
    static int (*orig_mock_##id) params;                                     \
    static struct hook_stats stats_mock_##id = {"(netwrap mock " #id ")"};    \
    static int shadow_mock_##id params {                                      \
        int32_t a_[] = {__VA_ARGS__};                                         \
        int32_t r_;                                                           \
        if (mock_enter(addr, a_, (int)(sizeof a_ / 4), 0, &r_)) return r_;    \
        return orig_mock_##id args;                                           \
    }
MOCK_C(treaty_on, 0x55b870, (int a, int b, int c), (a, b, c), a, b, c)
MOCK_C(treaty_off, 0x55b760, (int a, int b, int c), (a, b, c), a, b, c)
MOCK_C(set_treaty, 0x55bb30, (int a, int b, int c, int d), (a, b, c, d), a, b, c, d)
MOCK_C(agenda_on, 0x55ba80, (int a, int b, int c), (a, b, c), a, b, c)
MOCK_C(agenda_off, 0x55b820, (int a, int b, int c), (a, b, c), a, b, c)
MOCK_C(set_agenda, 0x55bba0, (int a, int b, int c, int d), (a, b, c, d), a, b, c, d)
MOCK_C(trade_maps, 0x543a20, (int a, int b), (a, b), a, b)
MOCK_C(tech_achieved, 0x5bb000, (int a, int b, int c, int d), (a, b, c, d), a, b, c, d)
MOCK_C(pact_ends, 0x53c650, (int a, int b), (a, b), a, b)
MOCK_C(do_withdrawal, 0x548f80, (int a, int b), (a, b), a, b)
MOCK_C(give_a_base, 0x54cf40, (int a, int b), (a, b), a, b)
MOCK_C(double_cross, 0x50bcc0, (int a, int b, int c), (a, b, c), a, b, c)
MOCK_C(order_veh, 0x5947c0, (int a, int b, int c), (a, b, c), a, b, c)
MOCK_C(action_airdrop, 0x4cc360, (int a, int b, int c, int d), (a, b, c, d), a, b, c, d)
MOCK_C(action, 0x4cf740, (int a), (a), a)
MOCK_C(action_go_to, 0x4cb310, (int a), (a), a)
MOCK_C(action_road_to, 0x4cb580, (int a), (a), a)

// The network sweep's mocks. wait_task (0x5fc700; tasks.c, listed before netwrap in hooks.c so that this mock chains in front of its hook) and the network's pump: the latter ends each wait after a few passes.
static void (*orig_mock_do_all_tasks)(void);
static struct hook_stats stats_mock_do_all_tasks = {"(netwrap mock do_all_tasks)"};
static void shadow_mock_do_all_tasks(void) {
    int32_t r;
    if (!mock_enter(0x5fc700, NULL, 0, 0, &r)) orig_mock_do_all_tasks();
}
static void (*orig_mock_net_pump)(void);
static struct hook_stats stats_mock_net_pump = {"(netwrap mock net_pump)"};
static void shadow_mock_net_pump(void) {
    int32_t r;
    if (!mock_enter(0x51f1b0, NULL, 0, 0, &r)) {
        orig_mock_net_pump();
        return;
    }
    if (++mock_pumps >= mock_pump_limit) *word(LEAVE) = 1;
}
// The network library's poll: a made-up message from the given pass on, and the leave word set after many passes
// (order_veh's last wait has no network pump).
static uint8_t mock_message[0x20];
static void *(THISCALL *orig_mock_poll)(void *d, int *a, int *b);
static struct hook_stats stats_mock_poll = {"(netwrap mock poll)"};
static void *THISCALL shadow_mock_poll(void *d, int *a, int *b) {
    int32_t r;
    if (!mock_enter(0x630a00, NULL, 0, 0, &r)) return orig_mock_poll(d, a, b);
    if (++mock_polls > 40) *word(LEAVE) = 1;
    if (!mock_poll_after || mock_polls < mock_poll_after) return NULL;
    *a = 0x11, *b = 0x22;
    return mock_message;
}
// The message handler: the answers the waits wait for, by the sweep's choice (1 granted, 2 refused).
static void (THISCALL *orig_mock_process)(void *d, void *p, int b, int a);
static struct hook_stats stats_mock_process = {"(netwrap mock process)"};
static void THISCALL shadow_mock_process(void *d, void *p, int b, int a) {
    int32_t r, args[2] = {b, a};
    if (!mock_enter(0x534400, args, 2, p == mock_message, &r)) {
        orig_mock_process(d, p, b, a);
        return;
    }
    if (mock_effect == 1) {
        *field(d, D_ACK) = 1, *field(d, D_ACK2) = 1, *field(d, D_TALK_ACK) = 2;
        *field(d, D_EXEC) = 0, *field(d, D_SYNCH) = 0, *field(d, D_DIPLO) = 0;
    } else if (mock_effect == 2) {
        *field(d, D_ACK) = 2, *field(d, D_TALK_ACK) = 1, *word(NET_FAIL) = 1;
        *field(d, D_EXEC) = 2, *field(d, D_SYNCH) = 0, *field(d, D_DIPLO) = 0;
    }
}
// A packet by its defined bytes: all but the type's padding, a string up to its end, a wide packet's first 0x30.
static uint32_t packet_hash(const uint8_t *p, int size) {
    uint32_t h = 2166136261u;
    int end = size, text = -1;
    if (size == 0x2c) text = 0x14;
    if (size == 0x40) text = 0x20;
    if (size == 0x90 && mock_wide) end = 0x30;
    for (int i = 0; i < end; i++) {
        if (i == 2 || i == 3) continue;
        if (text >= 0 && i >= text) {
            if (!p[i]) {
                h = mix(h, 0);
                break;
            }
        }
        h = mix(h, p[i]);
    }
    return h;
}
static int (THISCALL *orig_mock_send_raw)(void *d, void *p, int size, int to, int flag);
static struct hook_stats stats_mock_send_raw = {"(netwrap mock send)"};
static int THISCALL shadow_mock_send_raw(void *d, void *p, int size, int to, int flag) {
    int32_t r, args[3] = {size, to, flag};
    if (mock_enter(0x630080, args, 3, packet_hash(p, size), &r)) {
        // (Kept, so that the synch's sweep can receive the packet it has just sent.)
        mock_last_size = size < (int)sizeof mock_last_packet ? size : (int)sizeof mock_last_packet;
        memcpy(mock_last_packet, p, (size_t)mock_last_size);
        return r;
    }
    return orig_mock_send_raw(d, p, size, to, flag);
}
// The synch's packets (and the message handler's file transfer) come from mem_get and go back to free: while
// mocking, blocks of a static arena, used up from the start in each run. quiet.c's heap guard, chained in front of
// the free, lets the arena through (quiet_heap_exempt).
enum { MOCK_HEAP_SIZE = 0x30000 };
static uint8_t mock_heap[MOCK_HEAP_SIZE] __attribute__((aligned(16)));
static void *(*orig_mock_mem_get)(int n);
static struct hook_stats stats_mock_mem_get = {"(netwrap mock mem_get)"};
// A block of the arena (NULL when it is used up), filled alike for each run: the packet's header has words the
// synch never sets.
void *netwrap_mock_block(int n) {
    int size = (n + 15) & ~15;
    if (n < 0 || size > MOCK_HEAP_SIZE - mock_heap_used) return NULL;
    uint8_t *p = mock_heap + mock_heap_used;
    mock_heap_used += size;
    memset(p, 0xa5, (size_t)size);
    return p;
}
static void *shadow_mock_mem_get(int n) {
    int32_t r, args[1] = {n};
    if (!mock_enter(0x5d4510, args, 1, 0, &r)) return orig_mock_mem_get(n);
    return netwrap_mock_block(n);
}
static void (*orig_mock_free)(void *p);
static struct hook_stats stats_mock_free = {"(netwrap mock free)"};
static void shadow_mock_free(void *p) {
    int32_t r;
    if ((uint8_t *)p >= mock_heap && (uint8_t *)p < mock_heap + MOCK_HEAP_SIZE && mock_enter(0x644ef2, NULL, 0, 0, &r))
        return;
    orig_mock_free(p);
}

// The tamper check's registry: the import table's slots swapped for these while the sweep checks it. Each call is
// recorded; the answers and the data read come from the sweep's knobs, the same for both runs.
static int32_t reg_fail, reg_next, reg_hit, reg_seed;
static uint32_t str_hash(const char *t) {
    uint32_t h = 2166136261u;
    if (t)
        while (*t) h = mix(h, (uint8_t)*t++);
    return h;
}
static int32_t STD mock_reg_create(uint32_t root, const char *sub, uint32_t res, const char *cls, uint32_t opt,
                                   uint32_t sam, void *sa, uint32_t *key, uint32_t *disp) {
    int32_t r, args[6] = {(int32_t)root, (int32_t)res, (int32_t)opt, (int32_t)sam, sa != NULL, disp != NULL};
    mock_enter(IMP_REG_CREATE, args, 6, str_hash(sub) * 3 + str_hash(cls), &r);
    *key = 0x4b1d;
    return reg_fail;
}
static int32_t STD mock_reg_query(uint32_t key, const char *name, uint32_t *res, uint32_t *type, void *data,
                                  uint32_t *size) {
    int32_t r, args[5] = {(int32_t)key, res != NULL, type != NULL, (int32_t)*size, (int32_t)(intptr_t)data};
    mock_enter(IMP_REG_QUERY, args, 5, str_hash(name), &r);
    if (*size == 4) *(int32_t *)data = reg_next;
    else {
        int32_t *t = data;
        uint32_t v = (uint32_t)reg_seed;
        for (unsigned i = 0; i < *size / 4; i++) v = v * 1103515245u + 12345u, t[i] = (int32_t)(v >> 20);
        if (reg_hit >= 0) {
            int32_t *rec = t + 6 * reg_hit;
            rec[0] = *word(GAME_ID), rec[1] = *word(GAME_ID + 4), rec[2] = *game_turn, rec[3] = *word(PLAYER);
            rec[5] = *word(GAME_ID + 8);
        }
    }
    *type = 3;
    return 0;
}
static int32_t STD mock_reg_set(uint32_t key, const char *name, uint32_t res, uint32_t type, const void *data,
                                uint32_t size) {
    uint32_t h = str_hash(name);
    for (uint32_t i = 0; i < size; i++) h = mix(h, ((const uint8_t *)data)[i]);
    int32_t r, args[4] = {(int32_t)key, (int32_t)res, (int32_t)type, (int32_t)size};
    mock_enter(IMP_REG_SET, args, 4, h, &r);
    return 0;
}
static int32_t STD mock_reg_close(uint32_t key) {
    int32_t r, args[1] = {(int32_t)key};
    mock_enter(IMP_REG_CLOSE, args, 1, 0, &r);
    return 0;
}
static void reg_swap(int on) {
    static void *keep[4];
    static const uint32_t slots[4] = {IMP_REG_CREATE, IMP_REG_QUERY, IMP_REG_SET, IMP_REG_CLOSE};
    void *mocks[4] = {(void *)mock_reg_create, (void *)mock_reg_query, (void *)mock_reg_set, (void *)mock_reg_close};
    for (int i = 0; i < 4; i++) {
        void **slot = game_at(slots[i]);
        if (on) keep[i] = *slot, *slot = mocks[i];
        else *slot = keep[i];
    }
}
static int (THISCALL *orig_mock_target)(void *d, int player);
static struct hook_stats stats_mock_target = {"(netwrap mock target)"};
static int THISCALL shadow_mock_target(void *d, int player) {
    int32_t r, args[1] = {player};
    if (mock_enter(0x4e2660, args, 1, 0, &r)) return r;
    return orig_mock_target(d, player);
}
static int (THISCALL *orig_mock_synch)(void *d, int a, int b, int c, int dd, int e, int f, int g);
static struct hook_stats stats_mock_synch = {"(netwrap mock synch)"};
static int THISCALL shadow_mock_synch(void *d, int a, int b, int c, int dd, int e, int f, int g) {
    int32_t r, args[7] = {a, b, c, dd, e, f, g};
    if (mock_enter(0x532e00, args, 7, 0, &r)) return r;
    return orig_mock_synch(d, a, b, c, dd, e, f, g);
}

// ---- The checks ----

// The entry of a wrapper checked against a mock of its call: the check, then the original run for real, so that
// the callee's own check sees the call.
#define NW_TAIL_ENTRY(ret, cc, name, params, args)               \
    static ret cc shadow_##name params {                         \
        if (hooks_nested) SHADOW_TAIL_##ret(orig_##name args);   \
        if (shadow_bypass()) SHADOW_TAIL_##ret(name args);       \
        stats_##name.calls++;                                    \
        shadow_tick(NW);                                         \
        if (!*word(NET)) check_##name args;                      \
        SHADOW_TAIL_##ret(orig_##name args);                     \
    }

// A wrapper whose single-player path is a call: checked with the callee mocked, then the original run for real.
#define NW_TAIL(ret, name, params, args, writes, fmt, ...)                                                \
    SHADOW_DECLARE(ret, name, params)                                                                     \
    static ret check_##name params {                                                                      \
        struct hook_writes w_ = {0};                                                                      \
        writes;                                                                                           \
        mock_answer_base = 0x5a5a00 + *game_turn % 7;                                                     \
        mock_start();                                                                                     \
        hooks_writes_begin(&w_);                                                                          \
        hooks_nested++;                                                                                   \
        SHADOW_RESULT_##ret(want) orig_##name args;                                                       \
        hooks_nested--;                                                                                   \
        hooks_writes_middle(&w_);                                                                         \
        mock_replay();                                                                                    \
        SHADOW_RESULT_##ret(got) name args;                                                               \
        const char *diff_ = hooks_writes_end(&w_, SHADOW_INT_##ret(got), SHADOW_INT_##ret(want));         \
        const char *calls_ = mock_end();                                                                  \
        if (diff_) hooks_mismatch(&stats_##name, "(" fmt ") %s", __VA_ARGS__, diff_);                     \
        if (calls_) hooks_mismatch(&stats_##name, "(" fmt ") %s", __VA_ARGS__, calls_);                   \
        hooks_ui_release();                                                                               \
        SHADOW_RETURN_##ret(want);                                                                        \
    }                                                                                                     \
    NW_TAIL_ENTRY(ret, CDECL_, name, params, args)
#define NW_TAIL_T(ret, name, params, args, fmt, ...)                                                      \
    SHADOW_DECLARE_T(ret, name, params)                                                                   \
    static ret check_##name params {                                                                      \
        struct hook_writes w_ = {0};                                                                      \
        net_writes(&w_);                                                                                  \
        hooks_writes_add(&w_, game_vehs, sizeof(struct veh) * 2048);                                      \
        mock_answer_base = 0x5a5a00 + *game_turn % 7;                                                     \
        mock_start();                                                                                     \
        hooks_writes_begin(&w_);                                                                          \
        hooks_nested++;                                                                                   \
        SHADOW_RESULT_##ret(want) orig_##name args;                                                       \
        hooks_nested--;                                                                                   \
        hooks_writes_middle(&w_);                                                                         \
        mock_replay();                                                                                    \
        SHADOW_RESULT_##ret(got) name args;                                                               \
        const char *diff_ = hooks_writes_end(&w_, SHADOW_INT_##ret(got), SHADOW_INT_##ret(want));         \
        const char *calls_ = mock_end();                                                                  \
        if (diff_) hooks_mismatch(&stats_##name, "(" fmt ") %s", __VA_ARGS__, diff_);                     \
        if (calls_) hooks_mismatch(&stats_##name, "(" fmt ") %s", __VA_ARGS__, calls_);                   \
        hooks_ui_release();                                                                               \
        SHADOW_RETURN_##ret(want);                                                                        \
    }                                                                                                     \
    NW_TAIL_ENTRY(ret, THISCALL, name, params, args)

#define NETW net_writes(&w_)
#define P(x) ((int)(intptr_t)(x))

// The daemon's methods.
NW_WRITER_T(int, net_receive, (void *d), (d), NETW, "%d", P(d))
NW_WRITER_T(int, net_wait, (void *d, const char *t, int32_t *w, int value, unsigned ms), (d, t, w, value, ms), NETW,
            "%d, %d", value, (int)ms)
NW_WRITER_T(int, net_talk, (void *d, int a, int b), (d, a, b), NETW, "%d, %d", a, b)
NW_WRITER_T(int, net_talk_end, (void *d), (d), NETW, "%d", P(d))
NW_WRITER_T(int, net_lock, (void *d, int f, int x, int y, int a, int b, int c), (d, f, x, y, a, b, c), NETW,
            "%#x, %d, %d, %d, %d, %d", f, x, y, a, b, c)
NW_WRITER_T(int, net_add_lock, (void *d, int a, int b, int c), (d, a, b, c), NETW, "%d, %d, %d", a, b, c)
NW_WRITER_T(int, net_add_global, (void *d), (d), NETW, "%d", P(d))
NW_WRITER_T(int, net_unlock, (void *d), (d), NETW, "%d", P(d))
NW_WRITER_T(int, net_lock_base, (void *d, int base, int a, int b, int c), (d, base, a, b, c), NETW, "%d, %d, %d, %d",
            base, a, b, c)
NW_WRITER_T(void, net_unlock_base, (void *d, int base), (d, base), NETW, "%d", base)
NW_WRITER_T(int, net_lock_veh, (void *d, int32_t *v, int t, int a, int b, int c), (d, v, t, a, b, c), NETW,
            "%d, %d, %d, %d, %d", *v, t, a, b, c)
NW_WRITER_T(int, net_unlock_veh, (void *d), (d), NETW, "%d", P(d))
NW_WRITER_T(int, net_auto_lock, (void *d, int32_t *v, int t), (d, v, t), NETW, "%d, %d", *v, t)
NW_WRITER_T(int, net_await_exec, (void *d, int r), (d, r), NETW, "%d", r)
NW_WRITER_T(int, net_await_synch, (void *d), (d), NETW, "%d", P(d))
NW_WRITER_T(void, net_await_diplo, (void *d, int code), (d, code), NETW, "%#x", code)
NW_WRITER_T(int, net_maybe_lock, (void *d, int32_t *v, int a, int b, int x, int y, int t), (d, v, a, b, x, y, t), NETW,
            "%d, %d, %d, %d, %d, %d", *v, a, b, x, y, t)
NW_TAIL_T(int, net_order_veh, (void *d, int v, int dir, int u), (d, v, dir, u), "%d, %d, %d", v, dir, u)
NW_TAIL_T(int, net_airdrop, (void *d, int v, int x, int y), (d, v, x, y), "%d, %d, %d", v, x, y)
NW_TAIL_T(int, net_action, (void *d, int v, int u), (d, v, u), "%d, %d", v, u)
NW_WRITER_T(int, net_send, (void *d, void *p, int size, int to), (d, p, size, to), NETW, "%#x, %d, %d",
            *(uint16_t *)p, size, to)

// The daemon's pump runs do_all_tasks: no check of a game call (the sweep walks it with the pump mocked).
SHADOW_DECLARE_T(void, net_daemon_pump, (void *d))
static void THISCALL shadow_net_daemon_pump(void *d) {
    if (hooks_nested) {
        orig_net_daemon_pump(d);
        return;
    }
    if (!shadow_bypass()) stats_net_daemon_pump.calls++;
    net_daemon_pump(d);
}

// The senders.
NW_TAIL(void, net_treaty_on, (int a, int b, uint32_t c, int w), (a, b, c, w), NETW, "%d, %d, %#x, %d", a, b, c, w)
NW_TAIL(void, net_treaty_off, (int a, int b, uint32_t c, int w), (a, b, c, w), NETW, "%d, %d, %#x, %d", a, b, c, w)
NW_TAIL(void, net_set_treaty, (int a, int b, uint32_t c, int on, int w), (a, b, c, on, w), NETW, "%d, %d, %#x, %d, %d",
        a, b, c, on, w)
NW_TAIL(void, net_agenda_off, (int a, int b, uint32_t c, int w), (a, b, c, w), NETW, "%d, %d, %#x, %d", a, b, c, w)
NW_TAIL(void, net_set_agenda, (int a, int b, uint32_t c, int on, int w), (a, b, c, on, w), NETW, "%d, %d, %#x, %d, %d",
        a, b, c, on, w)
NW_TAIL(void, net_maps, (int a, int b, int w), (a, b, w), NETW, "%d, %d, %d", a, b, w)
NW_TAIL(void, net_tech, (int a, int b, int c, int w), (a, b, c, w), NETW, "%d, %d, %d, %d", a, b, c, w)
NW_TAIL(void, net_pact_end, (int a, int b, int w), (a, b, w), NETW, "%d, %d, %d", a, b, w)
NW_TAIL(void, net_cede_base, (int a, int b, int w), (a, b, w), NETW, "%d, %d, %d", a, b, w)
NW_TAIL(void, net_double_cross, (int a, int b, int c, int w), (a, b, c, w), NETW, "%d, %d, %d, %d", a, b, c, w)
// net_energy writes the credits and tells the info panel (held by quiet.c); net_loan writes the loans.
NW_WRITER(void, net_energy, (int a, int b, int c, int d, int w), (a, b, c, d, w), faction_writes(&w_),
          "%d, %d, %d, %d, %d", a, b, c, d, w)
NW_WRITER(void, net_loan, (int a, int b, int c, int d), (a, b, c, d), faction_writes(&w_), "%d, %d, %d, %d", a, b, c, d)
NW_WRITER(int, net_diplo_lock, (int p), (p), NETW, "%d", p)
NW_WRITER(int, net_diplo_unlock, (void), (), NETW, "%s", "")

// The small questions: pure functions of a few words (and the password).
SHADOW_FN(NW, int, not_my_turn, (void), (), "%d", 0)
SHADOW_FN(NW, int, net_is_host, (void), (), "%d", 0)
SHADOW_FN(NW, int, checksum_password, (const char *s), (s), "%s", s)

// The tamper check: in an e-mail game the registry would be read and written by both runs, so the game's calls then
// run the original unchecked; the sweep walks that path with the registry mocked.
static void tamper_writes(struct hook_writes *w) { hooks_writes_add(w, word(TAMPER_TABLE), 0x93aa04 - TAMPER_TABLE); }
SHADOW_WRITER_CHECK(void, check_tamper, (void), (), orig_check_tamper(), tamper_writes(&w_), "%s", "")
static void shadow_check_tamper(void) {
    if (hooks_nested) {
        orig_check_tamper();
        return;
    }
    if (shadow_bypass()) {
        check_tamper();
        return;
    }
    stats_check_tamper.calls++;
    shadow_tick(NW);
    if (*word(EMAIL) && *word(GAME_ID)) orig_check_tamper();
    else check_check_tamper();
}

// The synch: outside a network game it returns at once; the network sweep walks its sends and receives.
NW_WRITER_T(int, net_daemon_synch, (void *d, int code, int a, int b, int c, void *p, int s, int t), (d, code, a, b, c, p, s, t),
            NETW, "%#x, %d, %d, %d", code, a, b, s)

// The packets and the notices.
NW_WRITER(int, message_veh, (int t, int a, int b, int to), (t, a, b, to), NETW, "%#x, %d, %d, %d", t, a, b, to)
NW_WRITER(int, message_base, (int t, int a, const char *s, int to), (t, a, s, to), NETW, "%#x, %d, %d", t, a, to)
NW_WRITER(int, message_data, (int t, int to, int a, int b, int c, int d), (t, to, a, b, c, d), NETW,
          "%#x, %d, %d, %d, %d, %d", t, to, a, b, c, d)
NW_WRITER(int, message_words, (int t, int to, const int32_t *w, int n), (t, to, w, n), NETW, "%#x, %d, %d", t, to, n)
NW_WRITER(int, message_lock, (int t, int a1, int a2, int a3, int a4, int a5, int a6, int to),
          (t, a1, a2, a3, a4, a5, a6, to), NETW, "%#x, %d, %d, %d", t, a1, a2, a3)
NW_WRITER(int, message_text, (int t, int to, const char *s, int a, int b, int c, int d), (t, to, s, a, b, c, d), NETW,
          "%#x, %d, %d", t, to, a)
NW_WRITER(int, message_chat, (int t, int to, const char *s), (t, to, s), NETW, "%#x, %d", t, to)
#define SYNCH1(name) NW_WRITER(int, name, (int a), (a), NETW, "%d", a)
SYNCH1(synch_veh)
SYNCH1(synch_base)
SYNCH1(synch_energy)
SYNCH1(synch_research)
SYNCH1(synch_leader)
SYNCH1(synch_8)
SYNCH1(synch_9)
SYNCH1(synch_alloc)
SYNCH1(synch_soc)
SYNCH1(synch_proto)
SYNCH1(synch_obs)
SYNCH1(synch_18)
SYNCH1(synch_23)
NW_WRITER(int, synch_pair, (int a, int b), (a, b), NETW, "%d, %d", a, b)

// The lock table.
#define MAPW map_writes(&w_)
NW_WRITER_T(void, lock_square_release, (struct net_lock_square * s, int f), (s, f), MAPW, "%d, %d, %d", s->x, s->y, f)
NW_WRITER_T(int, lock_square_take, (struct net_lock_square * s, int f, int fl, int x, int y), (s, f, fl, x, y), MAPW,
            "%d, %#x, %d, %d", f, fl, x, y)
NW_WRITER_T(void, lock_entry_clear, (struct net_lock_entry * e), (e), NETW, "%d", P(e))
NW_WRITER_T(int, lock_entry_busy, (struct net_lock_entry * e), (e), NETW, "%d", P(e))
NW_WRITER_T(void, lock_entry_release, (struct net_lock_entry * e, int f), (e, f), MAPW, "%d", f)
NW_WRITER_T(void, lock_clear, (struct net_locks * l), (l), MAPW, "%d", P(l))
NW_WRITER_T(void, lock_release_faction, (struct net_locks * l, int f), (l, f), MAPW, "%d", f)
NW_WRITER_T(void, lock_tick, (struct net_locks * l), (l), NETW, "%d", P(l))
NW_WRITER_T(int, lock_check, (struct net_locks * l, int f), (l, f), NETW, "%d", f)
NW_WRITER_T(int, lock_global, (struct net_locks * l, int f), (l, f), NETW, "%d", f)
NW_WRITER_T(int, lock_take, (struct net_locks * l, int f, int fl, int x1, int y1, int f2, int x2, int y2),
            (l, f, fl, x1, y1, f2, x2, y2), MAPW, "%d, %#x, %d, %d, %#x, %d, %d", f, fl, x1, y1, f2, x2, y2)
NW_WRITER_T(int, lock_take_second, (struct net_locks * l, int f, int fl, int x, int y), (l, f, fl, x, y), MAPW,
            "%d, %#x, %d, %d", f, fl, x, y)
NW_WRITER_T(int, lock_any_human, (struct net_locks * l), (l), NETW, "%d", P(l))

// NetMsg's close (never reached while the clock is held, but kept out of a check all the same).
static void(THISCALL *orig_mock_netmsg_close)(void *m);
static struct hook_stats stats_mock_netmsg_close = {"(netwrap mock netmsg_close)"};
static void THISCALL shadow_mock_netmsg_close(void *m) {
    int32_t r;
    if (!mock_enter(0x47a7d0, NULL, 0, 0, &r)) orig_mock_netmsg_close(m);
}

// ---- The functions nothing calls: checked against the code at their addresses ----

NW_DECL_PLAIN(int, net_pace_set, (int p), (p), NETW, "%d", p)
NW_DECL_PLAIN(int, net_pace_scale, (int v), (v), NETW, "%d", v)
NW_DECL_PLAIN(int, net_in_rect, (int x, int y, int x0, int y0, int x1, int y1), (x, y, x0, y0, x1, y1), NETW,
              "%d, %d, %d, %d, %d, %d", x, y, x0, y0, x1, y1)
NW_DECL_PLAIN(int, net_send_packet, (void *p, int size, int to), (p, size, to), NETW, "%d, %d", size, to)
NW_DECL_PLAIN(int, message_wide, (int t, int to, int a, int b, int c, int d, int e, int f, int g, int h),
              (t, to, a, b, c, d, e, f, g, h), NETW, "%#x, %d, %d", t, to, a)
NW_DECL_PLAIN(int, synch_all, (void), (), NETW, "%s", "")
NW_DECL_PLAIN(int, synch_17, (int a), (a), NETW, "%d", a)
static int32_t split_out[2];
static void(STD *orig_net_split)(int a, int *parts, int *rem, int b);
static struct hook_stats stats_net_split = {"net_split"};
SHADOW_WRITER_BODY(void, net_split, (int a, int *parts, int *rem, int b), (a, parts, rem, b),
                   hooks_writes_add(&w_, split_out, sizeof split_out), "%d, %d", a, b)
NW_ENTRY(void, STD, net_split, (int a, int *parts, int *rem, int b), (a, parts, rem, b))
NW_DECL_PLAIN(void, lock_map_clear, (void), (), MAPW, "%s", "")
NW_DECL_PLAIN(void, console_check_bit, (int b, int on), (b, on), hooks_writes_add(&w_, word(POP_CHECKS), 4), "%d, %d", b, on)
SHADOW_DECLARE_T(void, net_note, (void *d, int f, int v))
SHADOW_WRITER_BODY(void, net_note, (void *d, int f, int v), (d, f, v), NETW, "%d, %d", f, v)
NW_ENTRY(void, THISCALL, net_note, (void *d, int f, int v), (d, f, v))
SHADOW_DECLARE_T(int, lock_entry_take, (struct net_lock_entry * e, int f, int f1, int x1, int y1, int f2, int x2, int y2))
SHADOW_WRITER_BODY(int, lock_entry_take, (struct net_lock_entry * e, int f, int f1, int x1, int y1, int f2, int x2, int y2),
                   (e, f, f1, x1, y1, f2, x2, y2), MAPW, "%d, %#x, %d, %d, %#x, %d, %d", f, f1, x1, y1, f2, x2, y2)
NW_ENTRY(int, THISCALL, lock_entry_take, (struct net_lock_entry * e, int f, int f1, int x1, int y1, int f2, int x2, int y2),
         (e, f, f1, x1, y1, f2, x2, y2))
SHADOW_DECLARE_T(int, lock_entry_take_second, (struct net_lock_entry * e, int f, int fl, int x, int y))
SHADOW_WRITER_BODY(int, lock_entry_take_second, (struct net_lock_entry * e, int f, int fl, int x, int y), (e, f, fl, x, y),
                   MAPW, "%d, %#x, %d, %d", f, fl, x, y)
NW_ENTRY(int, THISCALL, lock_entry_take_second, (struct net_lock_entry * e, int f, int fl, int x, int y), (e, f, fl, x, y))
// The two senders nothing calls, checked with their calls mocked.
NW_TAIL(void, net_agenda_on, (int a, int b, uint32_t c, int w), (a, b, c, w), NETW, "%d, %d, %#x, %d", a, b, c, w)
NW_TAIL(int, net_withdrawal, (int a, int b, int w), (a, b, w), NETW, "%d, %d, %d", a, b, w)

// ---- The sweep ----

static uint32_t sweep_seed;
static int sweep_rand(int n) {
    sweep_seed = sweep_seed * 1103515245u + 12345u;
    return n > 0 ? (int)((sweep_seed >> 16) % (unsigned)n) : 0;
}
static int a_faction(void) { return 1 + sweep_rand(7); }
static int a_veh(void) {
    for (int tries = 0; tries < 50; tries++) {
        int v = sweep_rand(*game_veh_count);
        if (game_vehs[v].x >= 0 && game_vehs[v].y >= 0) return v;
    }
    return -1;
}

// The daemon's single-player words made up, so that the paths that read them are walked.
static void scramble_daemon(void *d) {
    *field(d, D_LOCKED) = sweep_rand(2);
    *field(d, D_ACTION) = sweep_rand(2);
    *field(d, D_MAYBE) = sweep_rand(3);
    *field(d, D_RETRY) = sweep_rand(3) - 1;
    *field(d, D_VEH) = sweep_rand(2) ? 0x1234 : 0;
    *field(d, D_EXEC) = sweep_rand(2);
    *field(d, D_SYNCH) = sweep_rand(2);
    *field(d, D_TALK) = sweep_rand(2);
    *field(d, D_NOTE_B) = sweep_rand(2);
    *field(d, D_1BC0) = sweep_rand(2);
}

static void sweep_daemon(void *d) {
    static int32_t veh_word;
    int32_t still = 0;
    char packet[0x20] = {0x01, 0x22};
    for (int i = 0; i < 6; i++) {
        scramble_daemon(d);
        int v = a_veh();
        if (v < 0) return;
        veh_word = v;
        int b = *game_base_count > 0 ? sweep_rand(*game_base_count) : -1;
        // (net_receive is left to the network sweep: outside a network game the library it polls is not set up.)
        check_net_wait(d, text(T_AWAIT_EXEC_MSG), &still, 1, 0x7d0);
        check_net_talk(d, a_faction(), a_faction());
        check_net_talk_end(d);
        check_net_lock(d, sweep_rand(8), sweep_rand(40), sweep_rand(40), 1, 2, 3);
        check_net_add_lock(d, 1, 2, 3);
        check_net_add_global(d);
        check_net_unlock(d);
        *word(QUITTING) = sweep_rand(2), *word(NET_WAIT) = sweep_rand(2);
        if (b >= 0) check_net_lock_base(d, b, sweep_rand(4), 1, 2);
        *word(BASE_SYNCH) = sweep_rand(2);
        if (b >= 0) check_net_unlock_base(d, b);
        check_net_lock_veh(d, &veh_word, 4, -1, -1, 0);
        check_net_unlock_veh(d);
        check_net_auto_lock(d, &veh_word, 0);
        check_net_await_exec(d, sweep_rand(2));
        check_net_await_synch(d);
        check_net_await_diplo(d, 0x205);
        check_net_maybe_lock(d, &veh_word, sweep_rand(2), 0, 5, 5, 4);
        check_net_send(d, packet, sizeof packet, a_faction());
        check_net_note(d, sweep_rand(2) ? *word(PLAYER) : a_faction(), i);
        check_net_order_veh(d, v, sweep_rand(8), sweep_rand(2));
        check_net_airdrop(d, v, sweep_rand(*game_map_width), sweep_rand(*game_map_height));
        check_net_action(d, v, sweep_rand(2));
    }
}

static void sweep_senders(void) {
    for (int i = 0; i < 6; i++) {
        int f = a_faction(), o = a_faction(), w = sweep_rand(2);
        uint32_t bits = 1u << sweep_rand(32);
        check_net_treaty_on(f, o, bits, w);
        check_net_treaty_off(f, o, bits, w);
        check_net_set_treaty(f, o, bits, sweep_rand(2), w);
        check_net_agenda_on(f, o, bits, w);
        check_net_agenda_off(f, o, bits, w);
        check_net_set_agenda(f, o, bits, sweep_rand(2), w);
        check_net_energy(sweep_rand(8), sweep_rand(200) - 50, sweep_rand(8), sweep_rand(200) - 50, w);
        check_net_loan(f, o, sweep_rand(500), sweep_rand(50));
        check_net_maps(f, o, w);
        check_net_tech(f, sweep_rand(89), o, w);
        check_net_pact_end(f, o, w);
        check_net_withdrawal(f, o, w);
        if (*game_base_count > 0) check_net_cede_base(sweep_rand(*game_base_count), f, w);
        check_net_double_cross(f, o, a_faction(), w);
        check_net_diplo_lock(sweep_rand(2) ? 0 : sweep_rand(300));
        check_net_diplo_unlock();
    }
}

static void sweep_packets(void) {
    int32_t words[40];
    for (int i = 0; i < 40; i++) words[i] = sweep_rand(1000);
    const char *name = *game_base_count > 0 ? game_bases[0].name : "x";
    for (int i = 0; i < 4; i++) {
        int t = sweep_rand(0x10000), to = sweep_rand(8);
        check_message_veh(t, sweep_rand(100), sweep_rand(8), to);
        check_message_base(t, sweep_rand(100), name, to);
        check_message_data(t, to, 1, 2, 3, sweep_rand(9));
        check_message_words(t, to, words, sweep_rand(33));  // the original copies `count` words over its frame
        check_message_lock(t, 1, 2, 3, 4, 5, 6, to);
        check_message_text(t, to, sweep_rand(2) ? name : NULL, 1, 2, 3, 4);
        check_message_chat(t, to, name);
        check_message_wide(t, to, 1, 2, 3, 4, 5, 6, 7, 8);
        check_net_send_packet(words, 0x20, to);
        check_net_pace_set(sweep_rand(20) - 5);
        check_net_pace_scale(sweep_rand(200) - 100);
        check_net_in_rect(sweep_rand(20), sweep_rand(20), sweep_rand(10), sweep_rand(10), 5 + sweep_rand(10),
                          5 + sweep_rand(10));
        int a = sweep_rand(100);
        check_synch_veh(a), check_synch_base(a), check_synch_energy(a), check_synch_research(a);
        check_synch_leader(a), check_synch_8(a), check_synch_9(a), check_synch_alloc(a), check_synch_soc(a);
        check_synch_proto(a), check_synch_obs(a), check_synch_18(a), check_synch_23(a), check_synch_pair(a, a + 1);
        check_synch_all(), check_synch_17(a);
    }
}


// The small questions over made-up words, the password's check number over made-up passwords, the check-box bit,
// and the tamper check: outside an e-mail game, and in one with the registry mocked.
static void (*orig_tamper_load)(void), (*orig_tamper_save)(void);
static struct hook_stats stats_tamper_load = {"tamper_load"}, stats_tamper_save = {"tamper_save"};
// Their entries: nothing in the game calls them, so in shadow mode as in normal mode they are ours (the sweep's
// tamper_io_run is their check).
static void shadow_tamper_load(void) {
    if (hooks_nested) orig_tamper_load();
    else tamper_load();
}
static void shadow_tamper_save(void) {
    if (hooks_nested) orig_tamper_save();
    else tamper_save();
}
// The registry's load and save, which nothing calls, against the game's code with the registry mocked.
static void tamper_io_run(int save) {
    struct hook_writes w_ = {0};
    struct hook_stats *s = save ? &stats_tamper_save : &stats_tamper_load;
    tamper_writes(&w_);
    mock_answer_base = 0;
    mock_start();
    reg_swap(1);
    hooks_writes_begin(&w_);
    hooks_nested++;
    (save ? orig_tamper_save : orig_tamper_load)();
    hooks_nested--;
    hooks_writes_middle(&w_);
    mock_replay();
    s->calls++;
    if (save) tamper_save();
    else tamper_load();
    const char *diff = hooks_writes_end(&w_, 0, 0);
    reg_swap(0);
    const char *calls = mock_end();
    if (diff) hooks_mismatch(s, "(fail %d, next %d) %s", reg_fail, reg_next, diff);
    if (calls) hooks_mismatch(s, "(fail %d, next %d) %s", reg_fail, reg_next, calls);
}
static void tamper_run(void) {
    tamper_io_run(0);
    tamper_io_run(1);
    struct hook_writes w_ = {0};
    tamper_writes(&w_);
    mock_answer_base = 0;
    mock_start();
    reg_swap(1);
    hooks_writes_begin(&w_);
    hooks_nested++;
    orig_check_tamper();
    hooks_nested--;
    hooks_writes_middle(&w_);
    mock_replay();
    check_tamper();
    const char *diff = hooks_writes_end(&w_, 0, 0);
    reg_swap(0);
    const char *calls = mock_end();
    if (diff) hooks_mismatch(&stats_check_tamper, "(e-mail sweep: fail %d, next %d, hit %d) %s", reg_fail, reg_next, reg_hit, diff);
    if (calls) hooks_mismatch(&stats_check_tamper, "(e-mail sweep: fail %d, next %d, hit %d) %s", reg_fail, reg_next, reg_hit, calls);
    hooks_ui_release();
}
static void sweep_small(void) {
    static const char *const words[] = {"", "a", "Password", "hotseat 2", "\xe9t\xe9", "ZZzz", "^~!@#", "x"};
    for (int i = 0; i < 8; i++) {
        *word(NET) = sweep_rand(2);
        *(uint8_t *)game_at(NET_FLAGS) ^= (uint8_t)(sweep_rand(2) << 4);
        *word(NET_PLAYER) = sweep_rand(2) ? *word(PLAYER) : sweep_rand(8);
        *word(NET_WAIT) = sweep_rand(2);
        *word(NET_HOST) = sweep_rand(3) - 1;
        check_not_my_turn();
        check_net_is_host();
        char pw[64];
        snprintf(pw, sizeof pw, "%s%d", words[i], sweep_rand(3) ? sweep_rand(100000) : 0);
        check_checksum_password(i == 0 ? "" : pw);
        check_checksum_password(words[i]);
        check_console_check_bit(sweep_rand(32), sweep_rand(2));
        static const int divisors[] = {1, 2, 3, 7, 16, 100, -3, -16};
        int a = sweep_rand(4) ? sweep_rand(2000) - 500 : sweep_rand(16) * divisors[i];
        check_net_split(a, &split_out[0], &split_out[1], divisors[(i + sweep_rand(8)) % 8]);
    }
    *word(NET) = 0;
    *word(EMAIL) = 0;
    check_check_tamper();
    for (int i = 0; i < 4; i++) {
        *word(EMAIL) = 1;
        *word(GAME_ID) = 1 + sweep_rand(1000), *word(GAME_ID + 4) = sweep_rand(1000), *word(GAME_ID + 8) = sweep_rand(9);
        game_human_factions[0] = (uint8_t)sweep_rand(256), game_human_factions[1] = (uint8_t)sweep_rand(256);
        reg_fail = sweep_rand(4) == 0 ? 2 : 0;
        reg_next = sweep_rand(50);
        reg_hit = sweep_rand(2) ? sweep_rand(50) : -1;
        reg_seed = sweep_rand(0x10000);
        tamper_run();
    }
    *word(EMAIL) = 0;
}

// The lock table filled with made-up locks, then its helpers run over it.
static void sweep_locks(void *d) {
    struct net_locks *l = locks_of(d);
    static const int flag_set[] = {0, 1, 2, 3, 4, 5, 0xc, 0xd, 0x14, 0x15, 0x1d, 6};
    int w = *game_map_width, h = *game_map_height;
    *(uint8_t *)game_at(NET_FLAGS) |= sweep_rand(2) ? 0x10 : 0;
    *word(NET_WAIT) = 0;
    *word(NET_PLAYER) = sweep_rand(2) ? *word(PLAYER) : a_faction();
    game_human_factions[0] = (uint8_t)sweep_rand(256), game_human_factions[1] = (uint8_t)sweep_rand(256);
    for (int round = 0; round < 3; round++) {
        l->holder = sweep_rand(3) ? 0 : a_faction();
        l->pending = sweep_rand(2);
        for (int f = 0; f < 8; f++) {
            if (sweep_rand(2)) continue;
            int fl = flag_set[sweep_rand(12)];
            check_lock_take(l, f, fl, sweep_rand(w + 4) - 2, sweep_rand(h + 4) - 2, flag_set[sweep_rand(12)],
                            sweep_rand(w), sweep_rand(h));
        }
        int f = a_faction();
        check_lock_any_human(l);
        check_lock_check(l, f);
        check_lock_global(l, f);
        check_lock_tick(l);
        check_lock_take_second(l, f, flag_set[sweep_rand(12)], sweep_rand(w), sweep_rand(h));
        struct net_lock_entry *e = &l->entry[a_faction()];
        check_lock_entry_busy(e);
        struct net_lock_square *sq = &e->square[sweep_rand(2)];
        check_lock_square_take(sq, f, flag_set[sweep_rand(12)], sweep_rand(w), sweep_rand(h));
        // A held square released (made up, so that the release has something to do).
        sq->flags = (uint32_t)flag_set[sweep_rand(12)] | 1, sq->x = sweep_rand(w), sq->y = sweep_rand(h);
        check_lock_square_release(sq, f);
        check_lock_entry_take(e, f, flag_set[sweep_rand(12)], sweep_rand(w), sweep_rand(h), flag_set[sweep_rand(12)],
                              sweep_rand(w), sweep_rand(h));
        check_lock_entry_take_second(e, f, flag_set[sweep_rand(12)], sweep_rand(w), sweep_rand(h));
        check_lock_entry_release(e, f);
        e->square[1].flags = (uint32_t)flag_set[sweep_rand(12)] | 1;  // and with a square held
        e->square[1].x = sweep_rand(w), e->square[1].y = sweep_rand(h), e->busy = 1;
        check_lock_entry_release(e, f);
        check_lock_entry_clear(&l->entry[a_faction()]);
        check_lock_release_faction(l, sweep_rand(3) ? l->holder : a_faction());
    }
    check_lock_map_clear();
    check_lock_clear(l);
}

// ---- The network branches, with the network mocked ----

static void net_run_begin(struct hook_writes *w, int effect, int poll_after) {
    hooks_writes_game(w);
    mock_answer_base = 0;
    mock_effect = effect;
    mock_poll_after = poll_after;
    mock_pump_limit = 3 + sweep_rand(6);
    mock_start();
    hooks_writes_begin(w);
    hooks_nested++;
}
// The unit word of a lock in progress points at the caller's local copy of the unit (on the stack), so the two runs
// leave different addresses: compared only by whether it is set.
static void veh_word_flatten(void) {
    int32_t *w = field(daemon(), D_VEH);
    if (*w) *w = 1;
}
static void net_run_middle(struct hook_writes *w) {
    veh_word_flatten();
    hooks_nested--;
    hooks_writes_middle(w);
    mock_replay();
}
static void net_run_end(struct hook_writes *w, struct hook_stats *s, const char *what, int got, int want) {
    veh_word_flatten();
    const char *diff = hooks_writes_end(w, got, want);
    const char *calls = mock_end();
    if (diff) hooks_mismatch(s, "(network sweep: %s) %s", what, diff);
    if (calls) hooks_mismatch(s, "(network sweep: %s) %s", what, calls);
    hooks_ui_release();
}
// One function's network path: the original's run and ours from the same state, with the same mocked answers.
#define NET_RUN(name, effect, after, what, args)                       \
    do {                                                               \
        struct hook_writes w_ = {0};                                   \
        net_run_begin(&w_, effect, after);                             \
        int want_ = NET_CALL_##name(orig_##name args);                 \
        net_run_middle(&w_);                                           \
        int got_ = NET_CALL_##name(name args);                         \
        net_run_end(&w_, &stats_##name, what, got_, want_);            \
    } while (0)
#define NET_INT(call) (call)
#define NET_VOID(call) ((call), 0)
#define NET_CALL_net_receive NET_INT
#define NET_CALL_net_daemon_pump NET_VOID
#define NET_CALL_net_wait NET_INT
#define NET_CALL_net_talk NET_INT
#define NET_CALL_net_talk_end NET_INT
#define NET_CALL_net_lock NET_INT
#define NET_CALL_net_add_lock NET_INT
#define NET_CALL_net_add_global NET_INT
#define NET_CALL_net_unlock NET_INT
#define NET_CALL_net_lock_base NET_INT
#define NET_CALL_net_unlock_base NET_VOID
#define NET_CALL_net_lock_veh NET_INT
#define NET_CALL_net_unlock_veh NET_INT
#define NET_CALL_net_auto_lock NET_INT
#define NET_CALL_net_await_exec NET_INT
#define NET_CALL_net_await_synch NET_VOID
#define NET_CALL_net_await_diplo NET_VOID
#define NET_CALL_net_maybe_lock NET_INT
#define NET_CALL_net_order_veh NET_INT
#define NET_CALL_net_airdrop NET_INT
#define NET_CALL_net_action NET_INT
#define NET_CALL_net_send NET_INT
#define NET_CALL_net_note NET_VOID
#define NET_CALL_net_treaty_on NET_VOID
#define NET_CALL_net_treaty_off NET_VOID
#define NET_CALL_net_set_treaty NET_VOID
#define NET_CALL_net_agenda_on NET_VOID
#define NET_CALL_net_agenda_off NET_VOID
#define NET_CALL_net_set_agenda NET_VOID
#define NET_CALL_net_energy NET_VOID
#define NET_CALL_net_loan NET_VOID
#define NET_CALL_net_maps NET_VOID
#define NET_CALL_net_tech NET_VOID
#define NET_CALL_net_pact_end NET_VOID
#define NET_CALL_net_withdrawal NET_INT
#define NET_CALL_net_cede_base NET_VOID
#define NET_CALL_net_double_cross NET_VOID
#define NET_CALL_net_diplo_lock NET_INT
#define NET_CALL_net_diplo_unlock NET_INT
#define NET_CALL_message_veh NET_INT
#define NET_CALL_message_base NET_INT
#define NET_CALL_message_data NET_INT
#define NET_CALL_message_wide NET_INT
#define NET_CALL_message_words NET_INT
#define NET_CALL_message_lock NET_INT
#define NET_CALL_message_text NET_INT
#define NET_CALL_message_chat NET_INT
#define NET_CALL_net_send_packet NET_INT
#define NET_CALL_synch_veh NET_INT
#define NET_CALL_synch_pair NET_INT
#define NET_CALL_synch_base NET_INT
#define NET_CALL_synch_energy NET_INT
#define NET_CALL_synch_research NET_INT
#define NET_CALL_synch_leader NET_INT
#define NET_CALL_synch_8 NET_INT
#define NET_CALL_synch_9 NET_INT
#define NET_CALL_synch_alloc NET_INT
#define NET_CALL_synch_soc NET_INT
#define NET_CALL_synch_proto NET_INT
#define NET_CALL_synch_obs NET_INT
#define NET_CALL_synch_18 NET_INT
#define NET_CALL_synch_23 NET_INT
#define NET_CALL_synch_all NET_INT
#define NET_CALL_synch_17 NET_INT
#define NET_CALL_lock_tick NET_VOID
#define NET_CALL_lock_take NET_INT
#define NET_CALL_net_daemon_synch NET_VOID  // (most exits answer a frame word only code 0x16 sets)


// The synch, for a code: sent (each chunk built in mem_get's block, which is mocked, and sent through the mocked
// library), then the last packet sent received back, now and then with its square changed (a unit's or base's record
// that differs) or with the progress words and the popup switch made up. The codes left out: 0 and 2 (their ends
// read the preferences and make the map again), 3 and those with no table (the original takes the chunk's offset
// as an address) and 0x22 (its size is a game word that need not be one).
static void sweep_synch(void *d, int effect, int after) {
    static const int16_t codes[] = {1, 4, 5, 6, 7, 8, 9, 0xa, 0xb, 0xc, 0xd, 0xe, 0xf, 0x10, 0x11, 0x12, 0x13, 0x14,
                                    0x15, 0x16, 0x17, 0x18, 0x19, 0x20, 0x21, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28,
                                    0x29, 0x30, 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a,
                                    0x8b, 0x8c, 0x8d};
    static uint8_t packet[0x900];
    int code = codes[sweep_rand((int)(sizeof codes / sizeof codes[0]))];
    int a = sweep_rand(8), b = sweep_rand(8);
    if (code == 0x11) a = a_veh();
    if ((code == 0x13 || code == 0x23) && *game_base_count > 0) a = sweep_rand(*game_base_count);
    if (code == 0xe || code == 0x10) a = sweep_rand(512);
    if (code == 0xf) a = sweep_rand(500), b = 1 + sweep_rand(4);
    if (code == 0x30) a = sweep_rand(16);
    if (a < 0) return;
    *field(d, 0x1b48) = sweep_rand(9) - 1, *field(d, 0x1b4c) = sweep_rand(7) - 1, *field(d, D_NOTE_B) = sweep_rand(2);
    mock_last_size = 0;
    int c = sweep_rand(3);  // (drawn once: NET_RUN's arguments are evaluated for each run)
    NET_RUN(net_daemon_synch, effect, after, "synch send", (d, code, a, b, c, NULL, 1, 0x2101));
    if (mock_last_size < 0x24) return;
    int size = mock_last_size;
    memcpy(packet, mock_last_packet, (size_t)size);
    *(int32_t *)(packet + 4) = sweep_rand(8);
    if ((code == 0x11 || code == 0x13) && sweep_rand(2)) packet[0x24 + sweep_rand(4)] ^= 1;
    // (A packet as sent copies back what is already there: change a byte where a change is harmless, a base's name or
    // a rules record in the staging buffer, so that a copy that is missing or misplaced shows.)
    else if (code == 0x13 && size >= 0x24 + 0x20) packet[0x24 + 0x14 + sweep_rand(8)] ^= 0x20;
    else if (code >= 0x80 && size > 0x24) packet[0x24 + sweep_rand(size - 0x24)] ^= 1;
    *word(0x93a94c) = sweep_rand(2), *word(0x93e8c0) = sweep_rand(2);
    *field(d, 0x1b48) = sweep_rand(9) - 1, *field(d, 0x1b4c) = sweep_rand(7) - 1, *field(d, D_NOTE_B) = sweep_rand(2);
    NET_RUN(net_daemon_synch, effect, after, "synch receive", (d, code, a, b, 0, packet, 0, 0x2101));
}

static void sweep_network(void *d) {
    static int32_t veh_word;
    int32_t waiting = 1;
    *word(NET) = 1;
    *word(LEAVE) = 0;
    static const int16_t types[] = {0x2210, 0x4304, 0x8240, 0x2401, 0x0101, 0x2211};
    for (int i = 0; i < 3; i++) {
        int effect = sweep_rand(3), after = sweep_rand(2) ? 0 : 1 + sweep_rand(5);
        scramble_daemon(d);
        *word(NET_MODE) = sweep_rand(3);
        *word(NET_FAIL) = sweep_rand(2);
        *word(TURN_DONE) = sweep_rand(2) ? 0 : -1;
        *(uint8_t *)game_at(NET_FLAGS) ^= (uint8_t)(sweep_rand(2) << 4);
        *word(NET_WAIT) = sweep_rand(2);
        *word(QUITTING) = sweep_rand(4) == 0;
        *word(BASE_SYNCH) = sweep_rand(2);
        int v = a_veh();
        if (v < 0) break;
        veh_word = v;
        int b = *game_base_count > 0 ? sweep_rand(*game_base_count) : 0;
        int f = a_faction(), o = a_faction();
        int q1 = sweep_rand(8);
        int q2 = sweep_rand(4);
        int q3 = sweep_rand(2);
        int q4 = sweep_rand(2);
        int q5 = sweep_rand(8);
        int q6 = sweep_rand(2);
        int q7 = sweep_rand(*game_map_width);
        int q8 = sweep_rand(*game_map_height);
        int q9 = sweep_rand(2);
        int q10 = sweep_rand(2);
        int q11 = sweep_rand(2);
        int q12 = sweep_rand(2);
        int q13 = sweep_rand(89);
        int q14 = a_faction();
        int q15 = sweep_rand(2);
        int q16 = sweep_rand(33);
        int q17 = sweep_rand(2);
        int q18 = sweep_rand(2);
        uint8_t packet[0x2c] = {0};
        *(int16_t *)packet = types[sweep_rand(6)] | (int16_t)(sweep_rand(2) << 14);
        NET_RUN(net_receive, effect, after, "receive", (d));
        NET_RUN(net_daemon_pump, effect, after, "pump", (d));
        NET_RUN(net_wait, effect, after, "wait", (d, text(T_AWAIT_EXEC_MSG), &waiting, 1, 0x7d0));
        NET_RUN(net_talk, effect, after, "talk", (d, f, o));
        NET_RUN(net_talk_end, effect, after, "talk_end", (d));
        NET_RUN(net_lock, effect, after, "lock", (d, q1, 3, 4, 1, 2, 3));
        NET_RUN(net_add_lock, effect, after, "add_lock", (d, 1, 2, 3));
        NET_RUN(net_add_global, effect, after, "add_global", (d));
        NET_RUN(net_unlock, effect, after, "unlock", (d));
        NET_RUN(net_lock_base, effect, after, "lock_base", (d, b, q2, 1, 2));
        NET_RUN(net_unlock_base, effect, after, "unlock_base", (d, b));
        NET_RUN(net_lock_veh, effect, after, "lock_veh", (d, &veh_word, 4, -1, -1, 0));
        NET_RUN(net_unlock_veh, effect, after, "unlock_veh", (d));
        NET_RUN(net_auto_lock, effect, after, "auto_lock", (d, &veh_word, 0));
        NET_RUN(net_await_exec, effect, after, "await_exec", (d, q3));
        NET_RUN(net_await_synch, effect, after, "await_synch", (d));
        NET_RUN(net_await_diplo, effect, after, "await_diplo", (d, 0x205));
        NET_RUN(net_maybe_lock, effect, after, "maybe_lock", (d, &veh_word, q4, 0, 5, 5, 4));
        NET_RUN(net_order_veh, effect, after, "order_veh", (d, v, q5, q6));
        NET_RUN(net_airdrop, effect, after, "airdrop", (d, v, q7, q8));
        NET_RUN(net_action, effect, after, "action", (d, v, q9));
        mock_wide = 0;
        NET_RUN(net_send, effect, after, "send", (d, packet, sizeof packet, f));
        NET_RUN(net_note, effect, after, "note", (d, q10 ? *word(PLAYER) : f, i));
        int w = sweep_rand(2);
        uint32_t bits = 1u << sweep_rand(32);
        NET_RUN(net_treaty_on, effect, after, "treaty_on", (f, o, bits, w));
        NET_RUN(net_treaty_off, effect, after, "treaty_off", (f, o, bits, w));
        NET_RUN(net_set_treaty, effect, after, "set_treaty", (f, o, bits, q11, w));
        NET_RUN(net_agenda_on, effect, after, "agenda_on", (f, o, bits, w));
        NET_RUN(net_agenda_off, effect, after, "agenda_off", (f, o, bits, w));
        NET_RUN(net_set_agenda, effect, after, "set_agenda", (f, o, bits, q12, w));
        NET_RUN(net_energy, effect, after, "energy", (f, 20, o, -20, w));
        NET_RUN(net_loan, effect, after, "loan", (f, o, 100, 10));
        NET_RUN(net_maps, effect, after, "maps", (f, o, w));
        NET_RUN(net_tech, effect, after, "tech", (f, q13, o, w));
        NET_RUN(net_pact_end, effect, after, "pact_end", (f, o, w));
        NET_RUN(net_withdrawal, effect, after, "withdrawal", (f, o, w));
        NET_RUN(net_cede_base, effect, after, "cede_base", (b, f, w));
        NET_RUN(net_double_cross, effect, after, "double_cross", (f, o, q14, w));
        NET_RUN(net_diplo_lock, effect, after, "diplo_lock", (q15 ? 0 : 150));
        NET_RUN(net_diplo_unlock, effect, after, "diplo_unlock", ());
        const char *name = game_bases[b].name;
        int32_t words[32];
        for (int k = 0; k < 32; k++) words[k] = sweep_rand(1000);
        int t = types[sweep_rand(6)] | (sweep_rand(2) << 14);
        NET_RUN(message_veh, effect, after, "message_veh", (t, v, 3, f));
        NET_RUN(message_base, effect, after, "message_base", (t, b, name, f));
        NET_RUN(message_data, effect, after, "message_data", (t, f, 1, 2, 3, 4));
        mock_wide = 1;
        NET_RUN(message_wide, effect, after, "message_wide", (t, f, 1, 2, 3, 4, 5, 6, 7, 8));
        mock_wide = 0;
        NET_RUN(message_words, effect, after, "message_words", (t, f, words, q16));
        NET_RUN(message_lock, effect, after, "message_lock", (t, 1, 2, 3, 4, 5, 6, f));
        NET_RUN(message_text, effect, after, "message_text", (t, f, q17 ? name : NULL, 1, 2, 3, 4));
        NET_RUN(message_chat, effect, after, "message_chat", (t, f, name));
        NET_RUN(net_send_packet, effect, after, "send_packet", (packet, sizeof packet, f));
        NET_RUN(synch_veh, effect, after, "synch_veh", (v));
        NET_RUN(synch_base, effect, after, "synch_base", (b));
        NET_RUN(synch_energy, effect, after, "synch_energy", (f));
        NET_RUN(synch_research, effect, after, "synch_research", (f));
        NET_RUN(synch_leader, effect, after, "synch_leader", (f));
        NET_RUN(synch_8, effect, after, "synch_8", (f));
        NET_RUN(synch_9, effect, after, "synch_9", (f));
        NET_RUN(synch_alloc, effect, after, "synch_alloc", (f));
        NET_RUN(synch_soc, effect, after, "synch_soc", (f));
        NET_RUN(synch_proto, effect, after, "synch_proto", (o));
        NET_RUN(synch_obs, effect, after, "synch_obs", (o));
        NET_RUN(synch_18, effect, after, "synch_18", (o));
        NET_RUN(synch_23, effect, after, "synch_23", (o));
        NET_RUN(synch_pair, effect, after, "synch_pair", (f, o));
        NET_RUN(synch_all, effect, after, "synch_all", ());
        NET_RUN(synch_17, effect, after, "synch_17", (f));
        struct net_locks *l = locks_of(d);
        l->holder = a_faction(), l->pending = 1;
        NET_RUN(lock_tick, effect, after, "lock_tick", (l));
        NET_RUN(lock_take, effect, after, "lock_take", (l, l->holder, 2 | q18, 3, 3, 0, 4, 4));
        for (int k = 0; k < 4; k++) sweep_synch(d, effect, after);
    }
}

// The logging wrappers' debug log: written by the original and by ours into scratch files, compared.
enum { LOG_NAME = 0x9bbff8, LOG_OFF = 0x9bbffc, LOG_STOP = 0x9bc004 };
static int read_file(const char *name, char *buf, int max) {
    void *f = game_env_open(name, "rb");
    if (!f) return -1;
    int n = (int)game_fread(buf, 1, (size_t)max, f);
    game_fclose(f);
    return n;
}
static void log_compare(void *d) {
    static char name_a[] = "chiron_net_a.txt", name_b[] = "chiron_net_b.txt";
    static char da[0x2000], db[0x2000];
    static uint8_t keep_daemon[0x1bd0 - 0x1b2c], keep_net[0xc];
    char **name_word = (char **)game_at(LOG_NAME);
    char *keep_name = *name_word;
    int32_t keep_off = *word(LOG_OFF), keep_stop = *word(LOG_STOP);
    memcpy(keep_daemon, field(d, D_NOTE_A), sizeof keep_daemon);
    memcpy(keep_net, word(NET_FAIL), sizeof keep_net);
    int b = *game_base_count > 0 ? sweep_rand(*game_base_count) : 0;
    int patience = sweep_rand(2) ? 0 : 120;
    *word(LOG_OFF) = 0, *word(LOG_STOP) = 0;
    game_remove(name_a), game_remove(name_b);
    for (int side = 0; side < 2; side++) {
        *name_word = side ? name_b : name_a;
        if (side) {
            net_lock_base(d, b, 1, 2, 3);
            net_unlock_base(d, b);
            net_diplo_lock(patience);
            net_diplo_unlock();
        } else {
            hooks_nested++;
            orig_net_lock_base(d, b, 1, 2, 3);
            orig_net_unlock_base(d, b);
            orig_net_diplo_lock(patience);
            orig_net_diplo_unlock();
            hooks_nested--;
        }
        memcpy(field(d, D_NOTE_A), keep_daemon, sizeof keep_daemon);
        memcpy(word(NET_FAIL), keep_net, sizeof keep_net);
    }
    *name_word = keep_name;
    *word(LOG_OFF) = keep_off, *word(LOG_STOP) = keep_stop;
    int na = read_file(name_a, da, sizeof da), nb = read_file(name_b, db, sizeof db);
    game_remove(name_a), game_remove(name_b);
    if (na <= 0 || na != nb || memcmp(da, db, (size_t)na))
        hooks_mismatch(&stats_net_lock_base, "(log sweep, base %d) the log files differ (%d bytes, original %d)", b, nb,
                       na);
}

static void netwrap_sweep(void) {
    if (!*game_map || *game_veh_count <= 0) return;
    void *d = daemon();
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    sweep_seed = (uint32_t)*game_turn * 2654435761u + 99u;
    quiet_heap_exempt = mock_heap, quiet_heap_exempt_size = MOCK_HEAP_SIZE;
    if (!*word(NET)) {
        if (*game_turn % 4 == 1) log_compare(d);
        struct hook_writes outer = {.protect_only = 1};
        hooks_writes_game(&outer);
        hooks_writes_begin(&outer);
        sweep_daemon(d);
        sweep_senders();
        sweep_packets();
        sweep_locks(d);
        sweep_small();
        hooks_writes_abandon(&outer);
        if (*game_turn % 2 == 0) {
            hooks_writes_begin(&outer);
            sweep_network(d);
            hooks_writes_abandon(&outer);
        }
    }
    hooks_sweeping = sweeping;
}

// ---- For netgame.c's sweep: the mocks and the network runs ----

int netwrap_mock_enter(uint32_t addr, const int32_t *a, int n, uint32_t hash, int32_t *answer) {
    return mock_enter(addr, a, n, hash, answer);
}
void netwrap_run_begin(struct hook_writes *w, int effect, int poll_after) { net_run_begin(w, effect, poll_after); }
void netwrap_run_middle(struct hook_writes *w) { net_run_middle(w); }
void netwrap_run_end(struct hook_writes *w, struct hook_stats *s, const char *what, int got, int want) {
    net_run_end(w, s, what, got, want);
}
uint32_t netwrap_packet_hash(const void *p, int size) { return packet_hash(p, size); }

// ---- The hooks ----

#define PUSH_EBP_MOV_EBP_ESP 0x55, 0x8b, 0xec
#define LOAD_NET 0xa1, 0x60, 0xf6, 0x93, 0x00  // mov eax, [0x93f660]
#define ARG1 0x8b, 0x45, 0x08                  // mov eax, [ebp+8]
#define MOCK(addr, id, ...)                                                                                  \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)shadow_mock_##id, \
     (void *)shadow_mock_##id, (void **)&orig_mock_##id, &stats_mock_##id, 1}
static const struct hook netwrap_hooks[] = {
    HOOK(0x530320, net_receive, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),
    HOOK(0x530360, net_daemon_pump, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),
    HOOK(0x5303b0, net_wait, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x0c),
    HOOK(0x5304a0, net_talk, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),
    HOOK(0x530600, net_talk_end, LOAD_NET),
    HOOK(0x530630, net_lock, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x56),
    HOOK(0x530920, net_add_lock, PUSH_EBP_MOV_EBP_ESP, 0x51, LOAD_NET),
    HOOK(0x530aa0, net_add_global, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x10),
    HOOK(0x530d00, net_unlock, LOAD_NET),
    HOOK(0x530d50, net_lock_base, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0x70, 0x93, 0x68, 0x00),
    HOOK(0x530e50, net_unlock_base, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x0c),
    HOOK(0x531020, net_lock_veh, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x5310f0, net_unlock_veh, LOAD_NET),
    HOOK(0x531150, net_auto_lock, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x10),
    HOOK(0x531300, net_await_exec, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x10),
    HOOK(0x531480, net_await_synch, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x10),
    HOOK(0x5315c0, net_await_diplo, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x0c),
    HOOK(0x531700, net_maybe_lock, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x0c),
    HOOK(0x531780, net_order_veh, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x14),
    HOOK(0x532140, net_airdrop, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x532570, net_action, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x0c),
    HOOK(0x532940, net_send, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x5391c0, net_treaty_on, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x539230, net_treaty_off, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x5392a0, net_set_treaty, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x539380, net_agenda_off, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x5393f0, net_set_agenda, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x539460, net_energy, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x539510, net_loan, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x539580, net_maps, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x5395f0, net_tech, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x539660, net_pact_end, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x539740, net_cede_base, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x5397b0, net_double_cross, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x539820, net_diplo_lock, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x56),
    HOOK(0x5398c0, net_diplo_unlock, 0x6a, 0x00, 0x6a, 0x00, 0x6a, 0x00),
    HOOK(0x592e10, message_veh, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x18),
    HOOK(0x592e70, message_base, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x2c),
    HOOK(0x592ee0, message_data, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x20),
    HOOK(0x592ff0, message_words, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x90, 0x00, 0x00, 0x00),
    HOOK(0x593090, message_lock, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x28),
    HOOK(0x593110, message_text, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x40),
    HOOK(0x593190, message_chat, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x10, 0x01, 0x00, 0x00),
    HOOK(0x593220, synch_veh, PUSH_EBP_MOV_EBP_ESP, ARG1),
    HOOK(0x593250, synch_base, PUSH_EBP_MOV_EBP_ESP, ARG1),
    HOOK(0x593280, synch_energy, PUSH_EBP_MOV_EBP_ESP, ARG1),
    HOOK(0x5932b0, synch_research, PUSH_EBP_MOV_EBP_ESP, ARG1),
    HOOK(0x5932e0, synch_leader, PUSH_EBP_MOV_EBP_ESP, ARG1),
    HOOK(0x593310, synch_8, PUSH_EBP_MOV_EBP_ESP, ARG1),
    HOOK(0x593340, synch_9, PUSH_EBP_MOV_EBP_ESP, ARG1),
    HOOK(0x593390, synch_alloc, PUSH_EBP_MOV_EBP_ESP, ARG1),
    HOOK(0x5933c0, synch_soc, PUSH_EBP_MOV_EBP_ESP, ARG1),
    HOOK(0x5933f0, synch_proto, PUSH_EBP_MOV_EBP_ESP, ARG1),
    HOOK(0x593420, synch_obs, PUSH_EBP_MOV_EBP_ESP, ARG1),
    HOOK(0x593450, synch_pair, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x0c),
    HOOK(0x5934b0, synch_18, PUSH_EBP_MOV_EBP_ESP, ARG1),
    HOOK(0x5934e0, synch_23, PUSH_EBP_MOV_EBP_ESP, ARG1),
    HOOK(0x532e00, net_daemon_synch, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x7c),
    HOOK(0x52dc70, not_my_turn, LOAD_NET, 0x85, 0xc0),
    HOOK(0x52dba0, net_is_host, 0xa1, 0x1c, 0x68, 0x9a, 0x00),
    // Nothing in the game calls these: the sweep's checks are what reach them.
    HOOK(0x592d70, net_pace_set, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x592d90, net_pace_scale, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0xec, 0x5a, 0x94, 0x00),
    HOOK(0x592db0, net_in_rect, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x592de0, net_send_packet, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x15, 0x64, 0xf6, 0x93, 0x00),
    HOOK(0x592f50, message_wide, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x90, 0x00, 0x00, 0x00),
    HOOK(0x593370, synch_all, 0x68, 0x01, 0x21, 0x00, 0x00),
    HOOK(0x593480, synch_17, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x590140, lock_map_clear, 0x8b, 0x15, 0x84, 0x98, 0x94, 0x00),
    HOOK(0x5328c0, net_note, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x8b, 0xf1),
    HOOK(0x590000, lock_entry_take, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x53, 0x56),
    HOOK(0x5900a0, lock_entry_take_second, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x14),
    HOOK(0x539310, net_agenda_on, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x5396d0, net_withdrawal, PUSH_EBP_MOV_EBP_ESP, LOAD_NET),
    HOOK(0x51dcc0, console_check_bit, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x0c),
    HOOK(0x51e000, tamper_load, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x0c),
    HOOK(0x51e090, tamper_save, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x8d, 0x45, 0xfc),
    HOOK(0x532a50, net_split, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x4d, 0x08),
    HOOK(0x5390c0, checksum_password, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x08, 0x01, 0x00, 0x00),
    HOOK(0x51e110, check_tamper, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x0c),
    HOOK(0x58fd90, lock_square_release, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x56),
    HOOK(0x58fe80, lock_square_take, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x55, 0x10),
    HOOK(0x58ff70, lock_entry_clear, 0x8d, 0x41, 0x08, 0xba, 0x02, 0x00, 0x00, 0x00),
    HOOK(0x58ffa0, lock_entry_busy, 0x33, 0xc0, 0x83, 0xc1, 0x0c),
    HOOK(0x58ffc0, lock_entry_release, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x53),
    HOOK(0x5900d0, lock_clear, 0x53, 0x56, 0x33, 0xdb, 0x57),
    HOOK(0x590170, lock_release_faction, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x81, 0xe0, 0x00, 0x00, 0x00),
    HOOK(0x5901d0, lock_tick, 0x53, 0x56, 0x57, 0x8b, 0xf9),
    HOOK(0x590240, lock_check, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x56),
    HOOK(0x5902c0, lock_global, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x81, 0xe0, 0x00, 0x00, 0x00),
    HOOK(0x590300, lock_take, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x8b, 0x81, 0xe0, 0x00, 0x00, 0x00),
    HOOK(0x590470, lock_take_second, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x14),
    HOOK(0x5904a0, lock_any_human, 0x8b, 0xc1, 0x53, 0x56, 0x57),
    // The mocks (shadow mode only), in front of the callees' own hooks where they have one.
    MOCK(0x55b870, treaty_on, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x0d, 0x84, 0x92, 0x93, 0x00),
    MOCK(0x55b760, treaty_off, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x55, 0x10),
    MOCK(0x55bb30, set_treaty, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x14),
    MOCK(0x55ba80, agenda_on, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x0c),
    MOCK(0x55b820, agenda_off, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    MOCK(0x55bba0, set_agenda, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x14),
    MOCK(0x543a20, trade_maps, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),
    MOCK(0x5bb000, tech_achieved, PUSH_EBP_MOV_EBP_ESP, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    MOCK(0x53c650, pact_ends, PUSH_EBP_MOV_EBP_ESP, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    MOCK(0x548f80, do_withdrawal, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x18),
    MOCK(0x54cf40, give_a_base, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x1c),
    MOCK(0x50bcc0, double_cross, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x0c),
    MOCK(0x5947c0, order_veh, PUSH_EBP_MOV_EBP_ESP, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    MOCK(0x4cc360, action_airdrop, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x1c),
    MOCK(0x4cf740, action, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x4d, 0x08),
    MOCK(0x4cb310, action_go_to, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x8b, 0x35, 0x60, 0xf6, 0x93, 0x00),
    MOCK(0x4cb580, action_road_to, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x18),
    MOCK(0x5fc700, do_all_tasks, 0x83, 0xec, 0x38, 0xc7, 0x05, 0x9c, 0x7b, 0x9b, 0x00, 0x00, 0x00, 0x00, 0x00),
    MOCK(0x51f1b0, net_pump, 0xa1, 0xc0, 0xe8, 0x93, 0x00),
    MOCK(0x630a00, poll, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
    MOCK(0x534400, process, PUSH_EBP_MOV_EBP_ESP, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    MOCK(0x630080, send_raw, 0x81, 0xec, 0xe4, 0x00, 0x00, 0x00),
    MOCK(0x4e2660, target, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x8b, 0x75, 0x08),
    MOCK(0x532e00, synch, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x7c),
    MOCK(0x47a7d0, netmsg_close, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x84, 0x53, 0x00, 0x00),
    MOCK(0x5d4510, mem_get, 0x8b, 0x44, 0x24, 0x04, 0x50),
    MOCK(0x644ef2, free, 0x56, 0x8b, 0x74, 0x24, 0x08),
};

extern struct hook_module netgame_module;
struct hook_module netwrap_module = {"netwrap", netwrap_hooks, HOOK_COUNT(netwrap_hooks), netwrap_sweep, &netgame_module, -1};
