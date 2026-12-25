// The network game's own code in the game-logic range that netwrap.c, netsynch.c, jackalnet.c and checksum.c leave:
// the NetDaemon's player records and its list of deleted units, its reset and hang-up, the network's pump and the
// round of synchs it starts, the hotseat hand-over's next player, the time controls' turn budget, a file's check
// byte and the static initializers of three tables. Reimplemented from terranx.exe 2.0's disassembly; OpenSMACX
// and Thinker name a few of the callers (net_control_turn, NetDaemon) but none of these bodies.
//
// The NetDaemon (0x93cd90, 0x1be0 bytes) begins with the Jackal network object (jackalnet.c); past it:
// - eight player records of 0x19c bytes at 0x78c (record 0 unused): the player's network id at +0 and its faction
//   (a signed byte) at +4. net_player_slot (0x4e25e0) and net_player_faction (0x4e2610) look a player up by id,
//   net_player_id (0x4e2660) and net_faction_slot (0x4e26b0) by faction; each answers 0 when none matches, and
//   none looks at record 0.
// - the lock table at 0x14a0 (netwrap.c).
// - the list of deleted units at 0x158c (0x93e31c): 24 entries of 0x3c bytes, then at 0x5a0 (0x1b2c) the number of
//   the current round of deletions. An entry has a byte of the humans that have acknowledged it (all humans: the
//   entry is free), the round's number, a count and up to 25 unit numbers. kill (veh.c) records each unit it takes
//   off in a network game (del_add, 0x52de70); a packet about a unit that was numbered before some deletions is
//   renumbered on arrival (net_fix_packet, 0x534330, from the message handler) by del_adjust (0x52ddc0): for each
//   later round, a deleted unit below it moves it down one, the unit itself makes it -1. del_clear (0x52dcd0) and
//   del_free (0x52dcf0) clear an entry and find a free one (or 0).
//
// - net_daemon_clear (0x51dd00) clears the daemon's words 0x1b30..0x1bd8 (0x1bd0 to 0xff), the eight words at
//   0x1b80, the lock table, and calls Alpha's close (jackalnet.c); net_daemon_start (0x52df30) does the same, then
//   asks for a session (0x4e31e0, the set-up dialogs) and answers whether it was had.
// - net_hang_up (0x52e050): once, in a network game: the hotseat/e-mail game's "leaving" packet 0x8301 when it is
//   this player's turn or the network waits on the host, and on the host the player's locks released (the global
//   lock with them), the player's bit taken from the daemon's word 0x1b7c and the packet 0x4b00; the NetMsg taken
//   down.
// - net_next_human (0x52dbf0): in a hotseat game on the host, the next human after the current player is handed
//   the turn (packet 0x4309 to it), or, with none left, the round is over (0x93a950 set, answer 1).
// - turn_time_budget (0x523c60): the time controls' seconds for the turn (0x9a64e4, in milliseconds): the table
//   row 0x94f1bc + 0x20 * setting gives a base, a share per base and per unit of each human faction, a share per
//   ... (0x93e968) and every so many turns a bonus each faction's word 0x970b00 counts up to a cap; doubled in the
//   first five turns.
// - net_pump (0x51f1b0): on the host, while a synch round is due (0x93f670) and nobody is quitting or waiting, the
//   round is marked (0x93f674) and, with no human holding a lock, made: net_synch_round (0x51f0c0) synchs the
//   blocks 0x25, 0x12, 0x26 and 0x14 to everyone, handling every message that came in after each, then clears
//   both words.
// - file_check_byte (0x538fe0): the XOR of a file's bytes (0 when it does not open); the network game's start
//   compares the players' game files with it. (An empty file would loop for ever: the original's `loop` runs 2^32
//   times with a count of 0.)
// - net_synch_game (0x52e900) and net_synch_setup (0x52f520): the host's synchs of the game to the players at a
//   network game's start (the blocks 0..0x29 and 0x80..0x8d), every message that came in handled after each.
// - net_turn_done (0x528ea0): the end of this player's turn in a network game: the turn's end sent, every human
//   waited for (a notice after a second), and on the host the next turn sent and acknowledged.
// - Three static initializers (0x4e2400, 0x4e2450, 0x4e2460) set up tables of 0x90e8e0, 0x90e778/0x90e79c and
//   eight records of 0x17c bytes at 0x90db98.
//
// Checks. The player lookups, the deletion list and the small ones are checked on every game call (they write
// only memory a check can put back); the daemon's reset and start, which call Alpha's close (heap and handles) and
// the set-up dialogs, run the original for the game's calls in shadow mode and are checked by the sweep with
// those calls mocked. The sweep (chained from netwrap's, which runs every turn) fills the player records and the
// deletion list with made-up entries and runs each function over made-up arguments, and walks the network paths
// with netwrap's mocks of the network library: all of the game's writable memory compared, each mocked call
// recorded in the original's run and replayed to ours (see netwrap.c).
//
// The start's synchs and the turn's end are walked with a burst of made-up messages from the poll (a mock in
// front of netwrap's) and a clock that moves 400 ms at each reading, put in the import table for the run, so that
// the turn's notice comes up; the Commlink panel's redraw and the NetMsg (its text by content) are mocked.
//
// Where ours differs, in what no one sees: the original answers with registers left over from its last call where
// the caller ignores the answer (net_pump's, a void tail call); ours answers nothing there.
#include "netgame.h"

#include <stdio.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "netwrap.h"
#include "quiet.h"
#include "shadow.h"

#define STD __attribute__((stdcall))

enum {
    NET = 0x93f660,
    DAEMON = 0x93cd90,
    PLAYER = 0x939284,
    NET_FLAGS = 0x9a681c,   // bit 0x10: a hotseat or e-mail game
    NET_PLAYER = 0x9a6820,  // whose turn it is in one
    NET_HOST = 0x93e8c0,
    NET_WAIT = 0x93a938,
    QUITTING = 0x93a934,
    HUMANS = 0x9a64e8,      // the human factions' bits, and at +1 those still playing
    ROUND_OVER = 0x93a950,
    SYNCH_DUE = 0x93f670, SYNCH_MARK = 0x93f674,
    TIME_SETTING = 0x9a64e0, TIME_BUDGET = 0x9a64e4, TIME_TABLE = 0x94f1bc,
    TIME_PAUSED = 0x9b2070, TIME_SCALE = 0x93e968,
    FACTION_BONUS = 0x970b00, FACTION_BASES = 0x96fb08, FACTION_SIZE = 0x20cc,
    NETMSG = 0x805338,
    LEAVE = 0x9b2068,
    IMP_GET_FILE_SIZE = 0x669130,
    T_DEL_ADJUST = 0x68c120, T_DEL_ADD = 0x68c134,
};
enum {
    D_PLAYERS = 0x78c, PLAYER_SIZE = 0x19c,
    D_LOCKS = 0x14a0, D_HOLDER = 0x1580, D_PENDING = 0x1584,
    D_DELETED = 0x158c,
    D_HUNG_UP = 0x1b3c,
    D_HUMANS_IN = 0x1b7c, D_PLAYER_BITS = 0x1b80,
};

static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static uint8_t *byte(uint32_t addr) { return (uint8_t *)game_at(addr); }
static int32_t *field(void *d, int off) { return (int32_t *)((uint8_t *)d + off); }
static void *daemon(void) { return game_at(DAEMON); }

// Callees, at the game's addresses (so that in shadow mode a call reaches the hooks and mocks there).
#define CALL_C(ret, addr, params) ((ret(*) params)game_at(addr))
#define CALL_T(ret, addr, params) ((ret(THISCALL *) params)game_at(addr))
static void log_say(uint32_t t, int a, int b, int c) { game_log_say((char *)game_at(t), a, b, c); }
static void message_data_at(int type, int to, int a, int b, int c, int d) { game_message_data(type, to, a, b, c, d); }

// ---- The player records ------------------------------------------------------------------------------------------

static int32_t record_id(void *d, int i) { return *field(d, D_PLAYERS + i * PLAYER_SIZE); }
static int record_faction(void *d, int i) { return *(int8_t *)((uint8_t *)d + D_PLAYERS + 4 + i * PLAYER_SIZE); }

// 0x4e25e0: the record holding player `id`, or 0.
int THISCALL net_player_slot(void *d, int id) {
    for (int i = 1; i < 8; i++)
        if (record_id(d, i) == id) return i;
    return 0;
}
// 0x4e2610: player `id`'s faction, or 0.
int THISCALL net_player_faction(void *d, int id) {
    for (int i = 1; i < 8; i++)
        if (record_id(d, i) == id) return record_faction(d, i);
    return 0;
}
// 0x4e2660: the network id of the player of faction `f`, or 0.
int THISCALL net_player_id(void *d, int f) {
    for (int i = 1; i < 8; i++)
        if (record_faction(d, i) == f) return record_id(d, i);
    return 0;
}
// 0x4e26b0: the record of faction `f`'s player, or 0.
int THISCALL net_faction_slot(void *d, int f) {
    for (int i = 1; i < 8; i++)
        if (record_faction(d, i) == f) return i;
    return 0;
}

// ---- The list of deleted units -----------------------------------------------------------------------------------

static int humans_byte(void) { return *byte(HUMANS); }
static int entry_free(const struct net_deleted *e, int h) { return (e->acked & h) == h; }

// 0x52dcd0: entry `i` cleared.
void THISCALL del_clear(struct net_deleted_list *l, int i) {
    l->entry[i].acked = 0xff;
    l->entry[i].count = 0;
}
// 0x52dcf0: the first free entry, or 0.
int THISCALL del_free(struct net_deleted_list *l) {
    int h = humans_byte();
    for (int i = 0; i < 24; i++)
        if (entry_free(&l->entry[i], h)) return i;
    return 0;
}
// 0x52ddc0: unit `veh` as numbered before the rounds after `round`: one lower for each unit deleted below it since,
// -1 if it was deleted itself (logged when it changed).
int THISCALL del_adjust(struct net_deleted_list *l, int veh, int round) {
    int was = veh, h = humans_byte();
    for (int r = round + 1; r <= l->round; r++) {
        int i;
        for (i = 0; i < 24; i++)
            if (!entry_free(&l->entry[i], h) && l->entry[i].round == r) break;
        if (i == 24) continue;
        const struct net_deleted *e = &l->entry[i];
        for (int k = 0; k < e->count; k++) {
            if (e->veh[k] == veh) veh = -1;
            else if (e->veh[k] < veh) veh--;
        }
    }
    if (was != veh) log_say(T_DEL_ADJUST, was, veh, 0);
    return veh;
}
// 0x52de70: unit `veh` added to the current round's entry (a free one, or entry 0, taken for it when there is
// none); answers its place there. There is no check on the count.
int THISCALL del_add(struct net_deleted_list *l, int veh) {
    log_say(T_DEL_ADD, veh, game_vehs[veh].x, game_vehs[veh].y);
    int h = humans_byte(), i;
    for (i = 0; i < 24; i++)
        if (!entry_free(&l->entry[i], h) && l->entry[i].round == l->round) break;
    if (i == 24) {
        for (i = 0; i < 24; i++)
            if (entry_free(&l->entry[i], h)) break;
        if (i == 24) i = 0;
        struct net_deleted *e = &l->entry[i];
        e->acked = 0xff;
        e->count = 0;
        e->round = l->round;
        e->acked = 0;
    }
    // (Written through the bytes: with a count of -1 the unit lands on the count itself, which is then raised.)
    uint8_t *e = (uint8_t *)&l->entry[i];
    volatile int16_t *count = (volatile int16_t *)(e + 8);
    *(volatile int16_t *)(e + 0xa + 2 * *count) = (int16_t)veh;
    ++*count;
    return *count - 1;
}
// 0x534330: a packet's unit numbers brought up to date (`round` at +0xc): the unit word at +0x10 of the unit
// packets 0x2401..0x2406, 0x2408 and 0x2413 (answer 1 when that unit is gone), and a synch of a unit's record
// (0x2101 with code 0x11): the unit at +0x14 and the unit it carries (+0x38, when the byte +0x35 is 1; cleared when
// that one is gone). Answers 0 otherwise.
int THISCALL net_fix_packet(void *d, uint8_t *p) {
    struct net_deleted_list *l = (struct net_deleted_list *)((uint8_t *)d + D_DELETED);
    int type = *(uint16_t *)p;
    int32_t *w = (int32_t *)p;
    if ((type >= 0x2401 && type <= 0x2406) || type == 0x2408 || type == 0x2413) {
        w[4] = del_adjust(l, w[4], w[3]);
        return w[4] < 0;
    }
    if (type == 0x2101 && *(int16_t *)(p + 0x10) == 0x11) {
        w[5] = del_adjust(l, w[5], w[3]);
        if (p[0x35] == 1 && *(int16_t *)(p + 0x38) >= 0) {
            int16_t v = (int16_t)del_adjust(l, *(int16_t *)(p + 0x38), w[3]);
            *(int16_t *)(p + 0x38) = v;
            if (v == -1) p[0x35] = 0;
        }
    }
    return 0;
}

// ---- The daemon --------------------------------------------------------------------------------------------------

static void clear_words(void *d) {
    static const int16_t zero[] = {0x1b30, 0x1b34, 0x1b38, 0x1b3c, 0x1b60, 0x1b5c, 0x1b6c, 0x1b68, 0x1b7c, 0x1ba8,
                                   0x1ba0, 0x1ba4, 0x1bcc, 0x1bc8, 0x1b50, 0x1b54, 0x1b58, 0x1bc4, 0x1bc0, 0x1bb0,
                                   0x1bac, 0x1bb4, 0x1b40, 0x1b44, 0x1bd8, 0x1bd4, 0x1b48, 0x1b4c};
    for (unsigned i = 0; i < sizeof zero / sizeof zero[0]; i++) *field(d, zero[i]) = 0;
    *field(d, 0x1bd0) = 0xff;
    *field(d, 0x1b78) = 0;
    for (int i = 0; i < 8; i++) *field(d, D_PLAYER_BITS + 4 * i) = 0;
    CALL_T(void, 0x5900d0, (void *))((uint8_t *)d + D_LOCKS);  // lock_clear
    CALL_T(void, 0x4e25b0, (void *))(d);                       // Alpha's close
}

// 0x51dd00: the daemon's words cleared, its locks released, the network object closed.
void THISCALL net_daemon_clear(void *d) { clear_words(d); }

// 0x52df30: the same, then a session asked for; 1 once had.
int THISCALL net_daemon_start(void *d, int how) {
    clear_words(d);
    *field(d, 0x1b3c) = 0;
    *field(d, 0x1b38) = 0;
    return CALL_T(int, 0x4e31e0, (void *, int))(d, how) != 0;
}

// 0x52e050: the player leaves the network game (once).
void THISCALL net_hang_up(void *d) {
    if (*field(d, D_HUNG_UP) || !*word(NET)) return;
    *field(d, D_HUNG_UP) = 1;
    if (*byte(NET_FLAGS) & 0x10) {
        int send;
        if (*word(NET_WAIT)) send = *word(NET_HOST) != 0;
        else send = *word(NET_PLAYER) == *word(PLAYER);
        if (send) message_data_at(0x8301, 0, 0, 0, 0, 0);
    }
    if (*word(NET_HOST)) {
        CALL_T(void, 0x58ff70, (void *))((uint8_t *)d + D_LOCKS + 0x1c * *word(PLAYER));  // lock_entry_clear
        if (*field(d, D_HOLDER) == *word(PLAYER)) {
            *field(d, D_PENDING) = 0;
            *field(d, D_HOLDER) = 0;
        }
        *field(d, D_HUMANS_IN) &= ~*field(d, D_PLAYER_BITS + 4 * *word(PLAYER));
        message_data_at(0x4b00, 0, 0, 0, 0, 0);
    }
    CALL_T(void, 0x47a7d0, (void *))(game_at(NETMSG));
}

// 0x52dbf0: the hotseat game's next human after the current player gets the turn; 1 when none is left (the round
// is over).
int net_next_human(void) {
    if (!(*byte(NET_FLAGS) & 0x10)) return 0;
    if (!*word(NET_HOST)) return 0;
    int playing = *byte(HUMANS + 1), human = *byte(HUMANS);
    for (int f = *word(NET_PLAYER) + 1; f < 8; f++) {
        int bit = 1 << f;
        if ((bit & playing) && (bit & human & 0xff)) {
            message_data_at(0x4309, 0, f, 0, 0, 0);
            return 0;
        }
    }
    *word(ROUND_OVER) = 1;
    return 1;
}

// 0x523c60: the turn's time under the time controls.
void turn_time_budget(void) {
    const int32_t *row = word(TIME_TABLE + 0x20 * *word(TIME_SETTING));
    int factions = 0, units = 0, bases = 0, budget = row[0];
    int human = *byte(HUMANS);
    for (int f = 1; f < 8; f++) {
        int32_t *bonus = word(FACTION_BONUS + (f - 1) * FACTION_SIZE);
        if (*word(NET_WAIT) && !*word(TIME_PAUSED) && row[5] && *game_turn % row[5] == 0) {
            int v = *bonus + 1;
            if (v >= row[6]) v = row[6];
            *bonus = v;
        }
        if (!(human & (1 << f))) continue;
        bases += row[1] * *word(FACTION_BASES + (f - 1) * FACTION_SIZE);
        factions++;
        for (int v = 0; v < *game_veh_count; v++) {
            const struct veh *V = &game_vehs[v];
            if (V->faction != f || V->order == 1 || V->order == 2) continue;
            if (V->state & 0x200) continue;
            if ((V->state & 0x1000200) == 0x1000200) continue;
            if (V->state & 0x4000) continue;
            units += row[2];
        }
    }
    int extra = row[3] * *word(TIME_SCALE);
    if (factions) {
        int v = (units + bases) / factions + extra;
        if (budget <= v) budget = v;
    }
    if (*game_turn <= 5) budget *= 2;
    *word(TIME_BUDGET) = budget * 1000;
}

// 0x51f0c0: a round of synchs from the host: blocks 0x25, 0x12, 0x26 and 0x14, every message that came in handled
// after each; then neither due nor marked.
void net_synch_round(void) {
    if (*word(NET_HOST)) {
        static const int codes[] = {0x25, 0x12, 0x26, 0x14};
        for (int i = 0; i < 4; i++) {
            CALL_T(int, 0x532e00, (void *, int, int, int, int, void *, int, int))(daemon(), codes[i], 0, 0, 0, NULL, 1,
                                                                                    0x2101);
            while (CALL_T(int, 0x530320, (void *))(daemon())) {
            }
        }
    }
    *word(SYNCH_DUE) = 0;
    *word(SYNCH_MARK) = 0;
}

// 0x51f1b0: the network's pump, which the waits call.
void net_pump(void) {
    if (!*word(NET_HOST) || !*word(SYNCH_DUE) || *word(QUITTING) || *word(NET_WAIT)) return;
    *word(SYNCH_MARK) = 1;
    if (CALL_T(int, 0x5904a0, (void *))(game_at(DAEMON + D_LOCKS))) return;  // lock_any_human
    CALL_C(void, 0x51f0c0, (void))();
}

// 0x538fe0: the XOR of the file's bytes, or 0 when it does not open.
int file_check_byte(const char *name) {
    uint8_t file[0x40] = {0};  // an mfile (0x10 bytes used: the handle at +4)
    CALL_T(void, 0x628380, (void *))(file);
    uint8_t *data = CALL_T(uint8_t *, 0x628430, (void *, const char *, int))(file, name, 1);
    if (!data) {
        CALL_T(void, 0x6283e0, (void *))(file);
        return 0;
    }
    uint32_t size = (*(uint32_t(STD **)(void *, void *))game_at(IMP_GET_FILE_SIZE))(*(void **)(file + 4), NULL);
    uint8_t x = 0;
    do x ^= *data++;
    while (--size);
    CALL_T(void, 0x6287c0, (void *))(file);
    CALL_T(void, 0x6283e0, (void *))(file);
    return x;
}

// ---- The network game's start and the turn's end -----------------------------------------------------------------

// The daemon's synch (0x532e00) of block `code` to everyone, then every message that came in handled.
static void synch_drain(void *d, int code, int a, int b) {
    CALL_T(int, 0x532e00, (void *, int, int, int, int, void *, int, int))(d, code, a, b, 0, NULL, 1, 0x2101);
    int x, y;
    void *m;
    while ((m = CALL_T(void *, 0x630a00, (void *, int *, int *))(daemon(), &x, &y)) != NULL)
        CALL_T(int, 0x534400, (void *, void *, int, int))(d, m, y, x);
}

// 0x52e900: the host's synch of the whole game to the players at the start: blocks 0, 2, 4 and 5; then eight
// rounds of 6 and 7 (with the round's number) and 0xf (0x40 records from the round's 0x40th); then 0x29, 0x12,
// 0x14 and 0x19, 0x20 past the first turn, 0x21, 0x22 when 0x9469f8 is set, 0x24 and 0x15.
void THISCALL net_synch_game(void *d) {
    synch_drain(d, 0, 0, 0);
    synch_drain(d, 2, 0, 0);
    synch_drain(d, 4, 0, 0);
    synch_drain(d, 5, 0, 0);
    for (int i = 0; i < 8; i++) {
        synch_drain(d, 6, i, 0);
        synch_drain(d, 7, i, 0);
        synch_drain(d, 0xf, i * 0x40, 0x40);
    }
    synch_drain(d, 0x29, 0, 0);
    synch_drain(d, 0x12, 0, 0);
    synch_drain(d, 0x14, 0, 0);
    synch_drain(d, 0x19, 0, 0);
    if (*game_turn) synch_drain(d, 0x20, 0, 0);
    synch_drain(d, 0x21, 0, 0);
    if (*word(0x9469f8)) synch_drain(d, 0x22, 0, 0);
    synch_drain(d, 0x24, 0, 0);
    synch_drain(d, 0x15, 0, 0);
}

// 0x52f520: the blocks 0x80 to 0x8d, the same way.
void THISCALL net_synch_setup(void *d) {
    for (int code = 0x80; code <= 0x8d; code++) synch_drain(d, code, 0, 0);
}

// 0x528ea0: the end of this player's turn in a network game: its bit set in the done word (0x93e8fc), the
// Commlink panel redrawn, the turn's end sent (0x2303) and every human waited for (0x93e8f0, set by the
// handler) with the daemon's wait, a notice put up after a second unless `stage` is 4 or more; then on the host
// the next turn sent (0x4303) and its acknowledgements waited for. Answers whether the game is to end.
int net_turn_done(int stage) {
    uint32_t(STD * time)(void) = *(uint32_t(STD **)(void))game_at(0x669368);
    *word(0x93e8fc) |= 1 << *word(PLAYER);
    CALL_T(void, 0x479330, (void *, int))(game_at(0x7fd648), 0);
    log_say(0x68bb88, stage, *game_turn, *word(0x93e8f0));
    message_data_at(0x2303, 0, stage, *game_turn, 0, 0);
    uint32_t start = time();
    int shown = stage >= 4;
    for (;;) {
        int humans = *byte(HUMANS);
        if ((humans & *word(0x93e8f0)) == humans) break;
        if (*word(LEAVE)) return 1;
        if (time() - start > 1000) {
            if (!shown) {
                game_parse_num(0, *word(0x93e8f0));
                game_parse_num(1, *byte(HUMANS));
                char num[16];
                snprintf(num, sizeof num, "%d", stage);
                strcpy(game_str_buffer, (char *)game_at(0x68bb98));
                strcat(game_str_buffer, num);
                game_netmsg_pop(game_at(NETMSG), game_str_buffer, 0, 1, NULL);
                shown = 1;
            }
            start = time();
        }
        CALL_T(int, 0x530360, (void *))(daemon());
    }
    if (*word(LEAVE)) return 1;
    if (*word(NET_HOST)) {
        log_say(0x68bba0, stage, 0, 0);
        message_data_at(0x4303, 0, stage, *game_turn, 0, 0);
        *word(0x93e8f0) = 0;
        if (*byte(HUMANS))
            do CALL_T(int, 0x530320, (void *))(daemon());
            while ((*byte(HUMANS) & *word(0x93e8f0)) != *byte(HUMANS));
    } else {
        log_say(0x68bbc0, stage, 0, 0);
    }
    game_netmsg_close(game_at(NETMSG));
    int leave = *word(LEAVE);
    *word(0x93e8fc) = 0;
    *word(0x93e8f0) = 0;
    return leave;
}

// ---- The static initializers -------------------------------------------------------------------------------------

// 0x4e2400.
void net_static_init_a(void) {
    uint8_t *t = byte(0x90e8e0);
    t[0] = 0xff, t[1] = 4, t[2] = 1, t[4] = 0, t[5] = 0;
    for (int i = 6; i <= 10; i++) t[i] = 1;
    t[11] = 0xff;
}
// 0x4e2450.
void net_static_init_b(void) {
    *word(0x90e778) = 0;
    *byte(0x90e79c) = 0;
}
// 0x4e2460: eight records of 0x17c bytes.
void net_static_init_c(void) {
    for (int i = 0; i < 8; i++) {
        uint8_t *r = byte(0x90db98 + i * 0x17c);
        *(int32_t *)(r + 0x178) = 0;
        r[0] = 0xff, r[1] = 0, r[2] = 0, r[3] = 0xff, r[4] = 2;
    }
}

// ---- Shadow mode -------------------------------------------------------------------------------------------------

extern struct hook_module netgame_module, jackalnet_module;
#define NG (&netgame_module)

// The daemon's memory and the network globals around it.
static void daemon_writes(struct hook_writes *w) {
    hooks_writes_add(w, daemon(), 0x1be0);
    hooks_writes_add(w, word(0x93f650), 0x30);
    hooks_writes_add(w, word(0x93a930), 0x30);
}
#define DW daemon_writes(&w_)
#define P(x) ((int)(intptr_t)(x))

// The original's code unchecked in a network game (where it may wait on the network).
#define NG_ENTRY_T(ret, name, params, args)                      \
    static ret THISCALL shadow_##name params {                   \
        if (hooks_nested) SHADOW_TAIL_##ret(orig_##name args);   \
        if (shadow_bypass()) SHADOW_TAIL_##ret(name args);       \
        stats_##name.calls++;                                    \
        shadow_tick(NG);                                         \
        if (*word(NET)) SHADOW_TAIL_##ret(orig_##name args);     \
        SHADOW_TAIL_##ret(check_##name args);                    \
    }
#define NG_ENTRY(ret, name, params, args)                        \
    static ret shadow_##name params {                            \
        if (hooks_nested) SHADOW_TAIL_##ret(orig_##name args);   \
        if (shadow_bypass()) SHADOW_TAIL_##ret(name args);       \
        stats_##name.calls++;                                    \
        shadow_tick(NG);                                         \
        if (*word(NET)) SHADOW_TAIL_##ret(orig_##name args);     \
        SHADOW_TAIL_##ret(check_##name args);                    \
    }
#define NG_WRITER_T(ret, name, params, args, writes, fmt, ...)            \
    SHADOW_DECLARE_T(ret, name, params)                                   \
    SHADOW_WRITER_BODY(ret, name, params, args, writes, fmt, __VA_ARGS__) \
    NG_ENTRY_T(ret, name, params, args)
#define NG_WRITER(ret, name, params, args, writes, fmt, ...)                                   \
    SHADOW_WRITER_CHECK(ret, name, params, args, orig_##name args, writes, fmt, __VA_ARGS__)   \
    NG_ENTRY(ret, name, params, args)

SHADOW_THIS_FN(NG, int, net_player_slot, (void *d, int id), (d, id), "%d", id)
SHADOW_THIS_FN(NG, int, net_player_faction, (void *d, int id), (d, id), "%d", id)
SHADOW_THIS_FN(NG, int, net_player_id, (void *d, int f), (d, f), "%d", f)
SHADOW_THIS_FN(NG, int, net_faction_slot, (void *d, int f), (d, f), "%d", f)

#define LW hooks_writes_add(&w_, l, sizeof *l)
SHADOW_WRITER_T(NG, void, del_clear, (struct net_deleted_list * l, int i), (l, i), LW, "%d", i)
SHADOW_THIS_FN(NG, int, del_free, (struct net_deleted_list * l), (l), "%d", P(l))
SHADOW_WRITER_T(NG, int, del_adjust, (struct net_deleted_list * l, int v, int r), (l, v, r), LW, "%d, %d", v, r)
SHADOW_WRITER_T(NG, int, del_add, (struct net_deleted_list * l, int v), (l, v), LW, "%d", v)
// (The packet is the message handler's, on its stack: the check saves 0x40 bytes of it.)
SHADOW_WRITER_T(NG, int, net_fix_packet, (void *d, uint8_t *p), (d, p), (DW, hooks_writes_add(&w_, p, 0x40)), "%#x",
                *(uint16_t *)p)

// The reset and the start call Alpha's close and the set-up dialogs: the game's calls run the original.
SHADOW_PASS_T(NG, void, net_daemon_clear, (void *d), (d))
SHADOW_PASS_T(NG, int, net_daemon_start, (void *d, int how), (d, how))
NG_WRITER_T(void, net_hang_up, (void *d), (d), DW, "%d", P(d))

NG_WRITER(int, net_next_human, (void), (), DW, "%s", "")
static void time_writes(struct hook_writes *w) {
    hooks_writes_add(w, word(TIME_BUDGET), 4);
    for (int f = 1; f < 8; f++) hooks_writes_add(w, word(FACTION_BONUS + (f - 1) * FACTION_SIZE), 4);
}
NG_WRITER(void, turn_time_budget, (void), (), time_writes(&w_), "%s", "")
// The pump synchs and receives in a network game: its checks of the game's calls see only the paths that return.
NG_WRITER(void, net_pump, (void), (), DW, "%s", "")
NG_WRITER(void, net_synch_round, (void), (), DW, "%s", "")
// The start's synchs and the turn's end are reached only in a network game: the game's calls run the original.
NG_WRITER_T(void, net_synch_game, (void *d), (d), DW, "%d", P(d))
NG_WRITER_T(void, net_synch_setup, (void *d), (d), DW, "%d", P(d))
NG_WRITER(int, net_turn_done, (int stage), (stage), DW, "%d", stage)

// The file's byte: the original answers in al, with the rest of eax left over.
SHADOW_DECLARE(int, file_check_byte, (const char *name))
static int check_file_check_byte(const char *name) {
    hooks_nested++;
    int want = orig_file_check_byte(name) & 0xff;
    hooks_nested--;
    int got = file_check_byte(name);
    if (got != want) hooks_mismatch(&stats_file_check_byte, "(%s) = %#x, original %#x", name, got, want);
    return want;
}
static int shadow_file_check_byte(const char *name) {
    if (hooks_nested) return orig_file_check_byte(name);
    if (shadow_bypass()) return file_check_byte(name);
    stats_file_check_byte.calls++;
    shadow_tick(NG);
    return check_file_check_byte(name);
}

// The static initializers run once, at the start, before any game.
#define INITW hooks_writes_add(&w_, byte(0x90db98), 0x90e8f0 - 0x90db98)
SHADOW_WRITER(NULL, void, net_static_init_a, (void), (), INITW, "%s", "")
SHADOW_WRITER(NULL, void, net_static_init_b, (void), (), INITW, "%s", "")
SHADOW_WRITER(NULL, void, net_static_init_c, (void), (), INITW, "%s", "")

// ---- The mocks (shadow mode only; in netgame_mocks, listed late so that they chain in front of other modules'
// hooks) ----

#define MOCK_T(id, addr, params, args, ...)                                   \
    static int(THISCALL *orig_mock_##id) params;                             \
    static struct hook_stats stats_mock_##id = {"(netgame mock " #id ")"};    \
    static int THISCALL shadow_mock_##id params {                             \
        int32_t a_[] = {0, __VA_ARGS__};                                      \
        int32_t r_;                                                           \
        if (netwrap_mock_enter(addr, a_ + 1, (int)(sizeof a_ / 4) - 1, 0, &r_)) return r_; \
        return orig_mock_##id args;                                           \
    }
MOCK_T(alpha_close, 0x4e25b0, (void *d), (d))
MOCK_T(session, 0x4e31e0, (void *d, int how), (d, how), how)
MOCK_T(multiwin_draw, 0x479330, (void *w, int flag), (w, flag), P(w), flag)

// The NetMsg notice: its text compared by content.
static void(THISCALL *orig_mock_netmsg_pop)(void *m, char *label, int delay, int unk, char *sound);
static struct hook_stats stats_mock_netmsg_pop = {"(netgame mock netmsg_pop)"};
static void THISCALL shadow_mock_netmsg_pop(void *m, char *label, int delay, int unk, char *sound) {
    int32_t r, a[4] = {P(m), delay, unk, P(sound)};
    uint32_t h = 2166136261u;
    for (const char *c = label; c && *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
    if (netwrap_mock_enter(0x47a890, a, 4, h, &r)) return;
    orig_mock_netmsg_pop(m, label, delay, unk, sound);
}

// The network library's poll in a burst: while the sweep asks for one, a made-up message on every third poll for
// a while, so that the loops that handle every message that came in end (netwrap's mock answers one on every poll
// from a given pass on); otherwise netwrap's mock, behind this one.
static int burst, burst_polls;
static uint8_t burst_message[0x20];
static void *(THISCALL *orig_mock_poll)(void *d, int *a, int *b);
static struct hook_stats stats_mock_poll = {"(netgame mock poll)"};
static void *THISCALL shadow_mock_poll(void *d, int *a, int *b) {
    if (!burst) return orig_mock_poll(d, a, b);
    int n = ++burst_polls;
    // (The second kind of burst also brings every human's acknowledgement with the second message.)
    if (burst == 2 && n >= 4) *word(0x93e8f0) = *byte(HUMANS);
    if (n >= 48 || n % 3 != 1) return NULL;
    *a = 0x30 + n, *b = 0x400 + n;
    return burst_message;
}
// A clock that moves 400 ms at each reading, for the waits' notices.
static uint32_t fake_now;
static uint32_t STD fake_time(void) { return fake_now += 400; }

// ---- The sweep ---------------------------------------------------------------------------------------------------

static uint32_t sweep_seed;
static int sweep_rand(int n) {
    sweep_seed = sweep_seed * 1103515245u + 12345u;
    return n > 0 ? (int)((sweep_seed >> 16) % (unsigned)n) : 0;
}
static int a_faction(void) { return 1 + sweep_rand(7); }

// One function's run from the same state with netwrap's mocks (the original's, then ours), all game memory compared.
#define NG_RUN(name, effect, after, what, call_orig, call_ours)       \
    do {                                                              \
        struct hook_writes w_ = {0};                                  \
        netwrap_run_begin(&w_, effect, after);                        \
        int want_ = (call_orig);                                      \
        netwrap_run_middle(&w_);                                      \
        int got_ = (call_ours);                                       \
        netwrap_run_end(&w_, &stats_##name, what, got_, want_);       \
    } while (0)
#define NG_RUN_V(name, effect, after, what, args) \
    NG_RUN(name, effect, after, what, (orig_##name args, 0), (name args, 0))
#define NG_RUN_I(name, effect, after, what, args) NG_RUN(name, effect, after, what, orig_##name args, name args)

static void scramble(void *p, int n) {
    for (int i = 0; i < n; i++) ((uint8_t *)p)[i] = (uint8_t)sweep_rand(256);
}

static void fill_players(void *d) {
    for (int i = 0; i < 8; i++) {
        *field(d, D_PLAYERS + i * PLAYER_SIZE) = sweep_rand(3) ? 0x100 + sweep_rand(12) : sweep_rand(3);
        *((int8_t *)d + D_PLAYERS + 4 + i * PLAYER_SIZE) = (int8_t)(sweep_rand(4) ? sweep_rand(8) : sweep_rand(256));
    }
}
static void sweep_players(void *d) {
    for (int round = 0; round < 3; round++) {
        fill_players(d);
        for (int k = 0; k < 8; k++) {
            int id = sweep_rand(3) ? 0x100 + sweep_rand(12) : sweep_rand(3), f = sweep_rand(10) - 1;
            check_net_player_slot(d, id);
            check_net_player_faction(d, id);
            check_net_player_id(d, f);
            check_net_faction_slot(d, f);
        }
    }
}

static void fill_deleted(struct net_deleted_list *l) {
    l->round = sweep_rand(10);
    for (int i = 0; i < 24; i++) {
        struct net_deleted *e = &l->entry[i];
        e->acked = (uint8_t)(sweep_rand(3) ? sweep_rand(256) : *byte(HUMANS));
        e->round = sweep_rand(12);
        e->count = (int16_t)(sweep_rand(4) ? sweep_rand(8) : sweep_rand(3) - 1);
        for (int k = 0; k < 25; k++) e->veh[k] = (int16_t)sweep_rand(*game_veh_count + 4);
    }
}
static void sweep_deleted(void *d) {
    struct net_deleted_list *l = (struct net_deleted_list *)((uint8_t *)d + D_DELETED);
    static const uint16_t types[] = {0x2401, 0x2402, 0x2403, 0x2404, 0x2405, 0x2406, 0x2407, 0x2408, 0x2413, 0x2101,
                                     0x2101, 0x2400, 0x2409};
    uint8_t packet[0x40];
    for (int round = 0; round < 4; round++) {
        *byte(HUMANS) = (uint8_t)(sweep_rand(2) ? sweep_rand(256) : 0x02);
        fill_deleted(l);
        for (int k = 0; k < 6; k++) {
            int v = sweep_rand(*game_veh_count);
            check_del_adjust(l, sweep_rand(4) ? v : l->entry[sweep_rand(24)].veh[0], sweep_rand(10) - 1);
            check_del_free(l);
            check_del_clear(l, sweep_rand(24));
            if (l->entry[0].count < 20) check_del_add(l, v);
            scramble(packet, sizeof packet);
            *(uint16_t *)packet = types[sweep_rand((int)(sizeof types / sizeof types[0]))];
            *(int32_t *)(packet + 0xc) = sweep_rand(10) - 1;
            *(int32_t *)(packet + 0x10) = sweep_rand(*game_veh_count);
            if (sweep_rand(2)) *(int16_t *)(packet + 0x10) = 0x11;
            *(int32_t *)(packet + 0x14) = sweep_rand(*game_veh_count);
            packet[0x35] = (uint8_t)sweep_rand(2);
            *(int16_t *)(packet + 0x38) = (int16_t)(sweep_rand(*game_veh_count + 2) - 1);
            check_net_fix_packet(d, packet);
        }
    }
}

static void sweep_small(void *d) {
    static const char *const files[] = {"alphax.txt", "help.txt", "chiron_no_such_file.txt", "terranx.exe"};
    for (int round = 0; round < 6; round++) {
        *byte(NET_FLAGS) = (uint8_t)((*byte(NET_FLAGS) & ~0x10) | (sweep_rand(3) ? 0x10 : 0));
        *word(NET_HOST) = sweep_rand(3) != 0;
        *word(NET_PLAYER) = sweep_rand(9);
        *byte(HUMANS) = (uint8_t)sweep_rand(256), *byte(HUMANS + 1) = (uint8_t)sweep_rand(256);
        *word(ROUND_OVER) = 0;
        check_net_next_human();
        *word(TIME_SETTING) = sweep_rand(6);
        *word(NET_WAIT) = sweep_rand(2), *word(TIME_PAUSED) = sweep_rand(3) == 0;
        *game_turn = sweep_rand(3) ? 1 + sweep_rand(300) : 1 + sweep_rand(6);
        for (int f = 1; f < 8; f++) *word(FACTION_BONUS + (f - 1) * FACTION_SIZE) = sweep_rand(20);
        check_turn_time_budget();
        *word(SYNCH_DUE) = sweep_rand(2), *word(QUITTING) = sweep_rand(4) == 0;
        check_net_pump();
        check_net_hang_up(d);
    }
    if (*game_turn % 4 == 3)
        for (int i = 0; i < 4; i++) check_file_check_byte(files[i]);
}

static void sweep_runs(void *d) {
    for (int round = 0; round < 3; round++) {
        // The static initializers over scrambled tables.
        scramble(byte(0x90e8e0), 12), scramble(byte(0x90e778), 0x28);
        NG_RUN_V(net_static_init_a, 0, 0, "init a", ());
        NG_RUN_V(net_static_init_b, 0, 0, "init b", ());
        for (int i = 0; i < 8; i++) scramble(byte(0x90db98 + i * 0x17c), 0x17c);
        NG_RUN_V(net_static_init_c, 0, 0, "init c", ());
        // The reset and the start, with Alpha's close and the set-up mocked.
        scramble(field(d, 0x1b30), 0x1be0 - 0x1b30);
        NG_RUN_V(net_daemon_clear, 0, 0, "clear", (d));
        scramble(field(d, 0x1b30), 0x1be0 - 0x1b30);
        int how = sweep_rand(4);
        NG_RUN_I(net_daemon_start, 0, 0, "start", (d, how));
        // The network paths: the hang-up, the pump and its round (no message ever comes in: the round's loops
        // would take the made-up one for ever).
        *word(NET) = 1;
        *field(d, D_HUNG_UP) = sweep_rand(4) == 0;
        *byte(NET_FLAGS) = (uint8_t)((*byte(NET_FLAGS) & ~0x10) | (sweep_rand(2) ? 0x10 : 0));
        *word(NET_WAIT) = sweep_rand(2), *word(NET_HOST) = sweep_rand(3) != 0;
        *word(NET_PLAYER) = sweep_rand(2) ? *word(PLAYER) : a_faction();
        *field(d, D_HOLDER) = sweep_rand(2) ? *word(PLAYER) : a_faction();
        int effect = sweep_rand(3);
        NG_RUN_V(net_hang_up, effect, 0, "hang up", (d));
        *word(SYNCH_DUE) = sweep_rand(3) != 0, *word(QUITTING) = sweep_rand(4) == 0, *word(NET_WAIT) = sweep_rand(3) == 0;
        *word(NET_HOST) = sweep_rand(4) != 0;
        NG_RUN_V(net_pump, effect, 0, "pump", ());
        NG_RUN_V(net_synch_round, effect, 0, "synch round", ());
        *word(NET) = 0;
    }
}

// A run from the same state with the poll burst and the clock started afresh in each.
#define NG_RUN_FRESH(name, effect, what, call_orig, call_ours)              \
    do {                                                                    \
        struct hook_writes w_ = {0};                                        \
        netwrap_run_begin(&w_, effect, 0);                                  \
        burst_polls = 0, fake_now = 0;                                      \
        int want_ = (call_orig);                                            \
        netwrap_run_middle(&w_);                                            \
        burst_polls = 0, fake_now = 0;                                      \
        int got_ = (call_ours);                                             \
        netwrap_run_end(&w_, &stats_##name, what, got_, want_);             \
    } while (0)

// The start's synchs, with and without messages coming in, and the turn's end: waiting on the humans (until the
// leave word, which netwrap's mock pump sets after a few passes), with the notice, and the host's acknowledgements
// (with no humans, or with every acknowledgement brought by the poll's burst, since that loop waits on the handler
// alone).
static void sweep_start(void *d) {
    void **iat = game_at(0x669368);
    void *keep = *iat;
    *iat = (void *)fake_time;
    *word(NET) = 1;
    for (int round = 0; round < 3; round++) {
        int effect = sweep_rand(3);
        *game_turn = sweep_rand(3) ? *game_turn : 0;
        *word(0x9469f8) = sweep_rand(2);
        burst = round != 0;
        NG_RUN_FRESH(net_synch_game, effect, "synch game", (orig_net_synch_game(d), 0), (net_synch_game(d), 0));
        NG_RUN_FRESH(net_synch_setup, effect, "synch setup", (orig_net_synch_setup(d), 0), (net_synch_setup(d), 0));
        burst = 0;
        for (int k = 0; k < 3; k++) {
            int stage = sweep_rand(6);
            int none = sweep_rand(3) == 0;
            *byte(HUMANS) = none ? 0 : (uint8_t)(1 + sweep_rand(255));
            *word(0x93e8f0) = sweep_rand(2) ? sweep_rand(256) : *byte(HUMANS);
            *word(NET_HOST) = none ? sweep_rand(2) : 0;
            *word(0x93e8fc) = sweep_rand(256);
            NG_RUN_FRESH(net_turn_done, effect, "turn done", orig_net_turn_done(stage), net_turn_done(stage));
        }
        // The host's wait for the acknowledgements, which come with the burst's second message.
        *byte(HUMANS) = (uint8_t)(1 + sweep_rand(255));
        *word(0x93e8f0) = *byte(HUMANS) | sweep_rand(256);
        *word(NET_HOST) = 1;
        burst = 2;
        int stage = sweep_rand(6);
        NG_RUN_FRESH(net_turn_done, effect, "turn done (host)", orig_net_turn_done(stage), net_turn_done(stage));
        burst = 0;
    }
    *word(NET) = 0;
    *iat = keep;
}

static void netgame_sweep(void) {
    if (!*game_map || *game_veh_count <= 0) return;
    void *d = daemon();
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    sweep_seed = (uint32_t)*game_turn * 2246822519u + 7u;
    if (!*word(NET)) {
        struct hook_writes outer = {.protect_only = 1};
        hooks_writes_game(&outer);
        hooks_writes_begin(&outer);
        sweep_players(d);
        sweep_deleted(d);
        sweep_small(d);
        sweep_runs(d);
        sweep_start(d);
        hooks_writes_abandon(&outer);
    }
    hooks_sweeping = sweeping;
}

// ---- The hooks ---------------------------------------------------------------------------------------------------

#define PUSH_EBP_MOV_EBP_ESP 0x55, 0x8b, 0xec
static const struct hook netgame_hooks[] = {
    HOOK(0x4e25e0, net_player_slot, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x55, 0x08),
    HOOK(0x4e2610, net_player_faction, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x8b, 0x75, 0x08),
    HOOK(0x4e2660, net_player_id, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x8b, 0x75, 0x08),
    HOOK(0x4e26b0, net_faction_slot, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x55, 0x08),
    HOOK(0x52dcd0, del_clear, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x52dcf0, del_free, 0x56, 0x8b, 0xf1, 0x8a, 0x0d, 0xe8, 0x64, 0x9a, 0x00),
    HOOK(0x52ddc0, del_adjust, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x8b, 0x45, 0x0c),
    HOOK(0x52de70, del_add, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x8b, 0x5d, 0x08),
    HOOK(0x534330, net_fix_packet, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x8b, 0x75, 0x08),
    HOOK(0x51dd00, net_daemon_clear, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xc0),
    HOOK(0x52df30, net_daemon_start, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x56, 0x8b, 0xf1),
    HOOK(0x52e050, net_hang_up, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x3c, 0x1b, 0x00, 0x00),
    HOOK(0x52dbf0, net_next_human, 0xa0, 0x1c, 0x68, 0x9a, 0x00),
    HOOK(0x523c60, turn_time_budget, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x18),
    HOOK(0x51f0c0, net_synch_round, 0xa1, 0xc0, 0xe8, 0x93, 0x00),
    HOOK(0x51f1b0, net_pump, 0xa1, 0xc0, 0xe8, 0x93, 0x00),
    HOOK(0x538fe0, file_check_byte, PUSH_EBP_MOV_EBP_ESP, 0x6a, 0xff, 0x68, 0x58, 0xe4, 0x65, 0x00),
    HOOK(0x52e900, net_synch_game, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x18),
    HOOK(0x52f520, net_synch_setup, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),
    HOOK(0x528ea0, net_turn_done, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x50),
    HOOK(0x4e2400, net_static_init_a, 0xb0, 0x01, 0x32, 0xc9, 0xc6, 0x05, 0xe0, 0xe8, 0x90, 0x00, 0xff),
    HOOK(0x4e2450, net_static_init_b, 0x33, 0xc0, 0xa3, 0x78, 0xe7, 0x90, 0x00),
    HOOK(0x4e2460, net_static_init_c, 0x53, 0x33, 0xdb, 0xb8, 0x99, 0xdb, 0x90, 0x00),
};
struct hook_module netgame_module = {"netgame", netgame_hooks, HOOK_COUNT(netgame_hooks), netgame_sweep, &jackalnet_module, -1};

#define MOCK(addr, id, ...)                                                                                  \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)shadow_mock_##id, \
     (void *)shadow_mock_##id, (void **)&orig_mock_##id, &stats_mock_##id, 1}
static const struct hook netgame_mock_hooks[] = {
    MOCK(0x4e25b0, alpha_close, 0x8d, 0x81, 0x8c, 0x07, 0x00, 0x00),
    MOCK(0x4e31e0, session, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x8b, 0xf1),
    MOCK(0x479330, multiwin_draw, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x7c, 0x53, 0x56),
    MOCK(0x47a890, netmsg_pop, PUSH_EBP_MOV_EBP_ESP, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    MOCK(0x630a00, poll, 0xa1, 0x00, 0xe6, 0x9b, 0x00),
};
struct hook_module netgame_mocks_module = {"netgame_mocks", netgame_mock_hooks, HOOK_COUNT(netgame_mock_hooks), NULL, NULL, -1};
