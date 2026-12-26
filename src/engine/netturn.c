// The network game's turn: net_control_turn (0x52a2e0), the loop run_game runs in place of control_turn in a network
// game, with the world's turn and the upkeep (0x5290a0), the turn's end (0x529f30) and the air units that run out of
// fuel (0x529c00); and the NetDaemon's two DirectPlay callbacks (its vtable's slots at 0x66ef10 and 0x66ef14), a
// player joining (0x52e160) and a player leaving (0x52e370). Reimplemented from terranx.exe 2.0's disassembly;
// OpenSMACX and Thinker name net_control_turn but have none of these bodies.
//
// net_control_turn (0x52a2e0): the map drawn, the seed set, the turn's words set; with the preference "Multi Debug"
// and the MULTIDEBUG question answered yes, the debug log opened (k:\breynolds\log<player>.txt, or log<player>.txt
// when that does not open) and the detail word 0x93a94c set; the checksums made (stage 1). Then round after round:
// the turn's words cleared; unless the round restarts after a pause (0x9b2070), the first human faction still
// playing becomes the hotseat player for the world's turn (turn_phase) and the upkeep, and a game that has ended
// hangs up (net_hang_up, the network words cleared, the lock table cleared, Alpha's close, the network word 0). The
// turn's time budget; in a hotseat or e-mail game on turn 1 or after a pause the map centred on the player's first
// base (or unit), and on the host the turn handed to the next human (net_next_human, or 0x4309 after a pause). Then
// the player's turns until the round is over (hotseat: until the round-over word; else until the turn-end bit 2 of
// 0x9a64c0 is set by the turn's end): another player's hotseat turn waited out with the daemon's pump, or the
// Console's human_turn, and in a hotseat game the locks waited out and the turn's end sent (0x8301); without hotseat
// the turn's end (0x529f30) after each turn, with it after the round. The game leaves when the leave word 0x9b2068
// is set. (The first human found by a loop that never ends when none is playing, as the original's does.)
//
// net_upkeep (0x5290a0): the trade window closed; the player's bases' synch flags cleared and their synch (0x23)
// sent, every unit's promotion; then stage by stage, each ended by net_turn_done (netgame.c), which answers whether
// the game is to end: the factions' upkeep in the round's order from the turn; the bases and leader synched when
// 0x93e8f4 asks for it; the factions' tech advances and research choices (stage words 0x945f48 1 and 2) and the
// designs; the Console's automation of the player's units if asked; prototype upgrades; the host's landmark message
// (0x68bf38..40, sent with 0x2600 and waited on with wait_loop); the AI factions' turns (enemy_turn); the deleted
// unit lists cleared, the checksums (stage 4) and the save (save_daemon with the debug log, else the autosave) when
// the preference bit 2 of 0x9a6490 asks; the checksums sent (0x2307); and each human's checksums against ours, a
// failed block resynched by the host (blocks 0/0x24, the leaders 6/7/0xf, the map 0x1002/5, the units 0x25/0x12,
// the bases 0x26/0x14, a map section 0x30). A stage nobody acted in is logged as skipped. Answers the last
// net_turn_done's answer, or the log's.
//
// net_turn_end (0x529f30): the end of the player's turn: in a hotseat game the host tells everyone (0x4301), a
// client waits for the round's end; the turn-end bit set, the Console put in view mode, the player's done bits set,
// the Commlink panel redrawn. Without hotseat, the turn's end sent (0x8301) and everyone waited for (the humans'
// done bits, nobody in the 0x93e8e0 word, and on the host no lock held), with the FINISHINGTURN notice after a
// second; on the host the busy lock entries waited out and the next turn sent (0x4301). Then the next turn begins:
// the stage and words cleared, the base screen closed, the Console's go-to reset, the messages drained, the air
// units' fuel (0x529c00), the checksums, the debug save, and the turn counter 0x93e8bc raised.
//
// net_air_fuel (0x529c00): from the last unit down, each air unit with a range (its chassis's) that still has moves
// left and is out of a base of its own faction and an airbase and has no carrier (ability 0x80) in its stack runs
// out of fuel: shown with an explosion where the player can see it (Console focus, boom 0x80), its state bit 4 set,
// its damage raised to its hit points (three times its reactor for a missile chassis 6 with a range of 1), and
// killed when nothing is left, else its movement turns cleared and its square redrawn.
//
// net_player_join (0x52e160, a DirectPlay callback with the player's name and id): with seven players, or a game
// already under way (0x1b40), the host refuses with a 0x1f01 packet (whose other 0x1e bytes are the original's stack;
// ours are zero). Else the player's record and lobby seat (0x90db98, 0x17c bytes each) are filled, a second player
// with this player's id announced (ADDED), and on the host the seat reset and the lobby's records, options, setup
// and faction list sent to everyone; the set-up window redrawn if it is up.
//
// net_player_drop (0x52e370, a DirectPlay callback with the player's id): the host lost (0x9be5fc) noted; the
// player's record found (or the slot past the last, which the original goes on with all the same), its bit taken
// from the waiting word 0x1b50 (a sound when none is left), its faction taken from the humans in a two-player game
// and from 0x1bbc, a hotseat host hands the turn on if it was the player's (or the round is over); its lock entry
// cleared, its bit taken from the humans in the game, its global lock dropped; the host (or the player whose turn it
// is in a hotseat game) tells the others that are waiting on the player that it is done (0x1206); the record reset,
// the seat's names set to the string table's default, and the records and seats after it moved down. The turn's end
// resent (0x8301, 0x2303) in a two-player game where the player waits; the notice (SERVERLOST in the set-up window,
// SERVERLOSTINSETUP, DROPPED), and when the host was lost the set-up window cancelled and the daemon's words set for
// the game to end; the set-up window redrawn, and the new host logged.
//
// Checks. All of these run only in a network game, so the game's calls run the original in shadow mode. The sweep
// (chained from netconsole's) runs each from made-up state with the network word set, the original's run and ours
// from the same state on a protected copy, all of the game's writable memory compared and every call into the game
// recorded in the original's run and replayed to ours (netwrap's mock layer): netwrap's and netgame's mocks of the
// network library, the synch, the pumps and the notices; nethandler's of the logs, the seed, the map, veh_kill, the
// sounds, the visible test, the set-up window's redraw and the network name; and this file's (netturn_mocks, listed
// after nethandler_mocks): the world's turn, upkeep, enemy_turn, the human turn, the turn's done (net_turn_done, its
// answers the sweep's), the end of game, the windows, the Console's view and go-to, the checksums, the saves, the
// promotions, the research choice, the designs, the upgrades, the debug log and its file, the lobby's senders and its
// button, and a send that hashes the refusal's defined bytes only. netturn_late (listed last) answers the MULTIDEBUG
// question in front of quiet.c's hold, and the questions' run (exec_3) for netconsole's time controls sweep. These
// mocks answer only while this module's sweep runs (or, for exec_3, while netconsole's sets its answers), so that the
// other network sweeps reach what is behind them. net_control_turn's run mocks the upkeep and the turn's end, which are checked
// on their own. The clock is a fake one in the timeGetTime import slot. Not walked: the hotseat wait's net_next_human
// when no human is left to hand to (the upkeep's first-human loop would not end), and a refusal with real stack bytes.
//
// 0x529e70 (a hotseat wait like net_control_turn's, the panels blanked) has no caller and is not written.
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
    DAEMON = 0x93cd90,
    LOCKS = 0x93e230,
    DELETED = 0x93e31c,
    PLAYER = 0x939284,
    TURN = 0x9a64d4,
    NET_FLAGS = 0x9a681c,  // bit 0x10: a hotseat or e-mail game
    NET_PLAYER = 0x9a6820,
    NET_HOST = 0x93e8c0,
    HUMANS = 0x9a64e8,     // byte: the human factions; +1: those still playing
    ROUND_OVER = 0x93a950,
    LEAVE = 0x9b2068,
    PAUSED = 0x9b2070,
    STAGE = 0x93a93c,
    GAME_FLAGS = 0x9a64c0,  // bit 2: the turn is over; 0x800: the time is up
    PREFS = 0x9a6490,
    DETAIL = 0x93a94c,
    DONE = 0x93e8ec, DONE_B = 0x93e8f8,
    SYNCH_DUE = 0x93f670, SYNCH_MARK = 0x93f674,
    N_BASES = 0x9a64cc, N_VEHS = 0x9a64c8,
    BASES = 0x97d040, BASE_SIZE = 0x134,
    VEHS = 0x952828, VEH_SIZE = 0x34,
    PROTOS = 0x9ab868, PROTO_SIZE = 0x34,
    CHASSIS = 0x94a330, CHASSIS_SIZE = 0x90,
    MAP_W = 0x949870, MAP_H = 0x949874, MAP_HALF_W = 0x68faf0, MAP = 0x94a30c,
    FACTIONS = 0x96c9e0, FACTION_SIZE = 0x20cc,
    MFACTIONS = 0x946a50, MFACTION_SIZE = 0x59c,
    CHECKSUMS = 0x93a008, THEIR_SUMS = 0x93a510,
    LOBBY = 0x90db98, LOBBY_SIZE = 0x17c,
    CONSOLE = 0x9156b0,
    NETMSG = 0x805338,
    MULTIWIN = 0x7fd648,
    SETUPWIN = 0x80a6f8,
    BASEWIN = 0x6a7628,
    SOUND = 0x749cf8,
    STR_BUFFER = 0x9b86a0,
    IMP_TIME = 0x669368,
};
enum {
    D_MY_ID = 0x760, D_HOST_ID = 0x764, D_COUNT = 0x768, D_NAMES = 0x76c, D_PLAYERS = 0x78c, PLAYER_SIZE = 0x19c,
    D_LOCKS = 0x14a0, D_HOLDER = 0x1580, D_PENDING = 0x1584,
    D_HOST = 0x1b30, D_STARTED = 0x1b40, D_WAITING = 0x1b50, D_HUMANS_IN = 0x1b7c, D_PLAYER_BITS = 0x1b80,
};

static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static uint8_t *byte(uint32_t addr) { return (uint8_t *)game_at(addr); }
static char *text(uint32_t addr) { return (char *)game_at(addr); }
static int32_t *field(void *d, int off) { return (int32_t *)((uint8_t *)d + off); }
static uint8_t *fbyte(void *d, int off) { return (uint8_t *)d + off; }
static void *daemon(void) { return game_at(DAEMON); }
// A faction's bit as the original tests it against a byte (a shift count past 7 leaves nothing).
static uint8_t bit8(int f) { return (uint8_t)(1u << (f & 31)); }
static int playing(int f) { return (bit8(f) & *byte(HUMANS + 1)) != 0; }
static int human(int f) { return (bit8(f) & *byte(HUMANS)) != 0; }
static int hotseat(void) { return (*byte(NET_FLAGS) & 0x10) != 0; }

// Callees, at the game's addresses (so that in shadow mode a call reaches the hooks and mocks there).
#define CALL_C(ret, addr, params) ((ret(*) params)game_at(addr))
#define CALL_T(ret, addr, params) ((ret(THISCALL *) params)game_at(addr))
static void log_say(uint32_t t, int a, int b, int c) { CALL_C(void, 0x6262f0, (char *, int, int, int))(text(t), a, b, c); }
static void log_say5(char *t, char *s, int a, int b, int c) {
    CALL_C(void, 0x626250, (char *, char *, int, int, int))(t, s, a, b, c);
}
static void send_data(int type, int to, int a, int b, int c, int d) {
    CALL_C(int, 0x592ee0, (int, int, int, int, int, int))(type, to, a, b, c, d);
}
static void notice(uint32_t label, int delay, int unk) {
    CALL_T(void, 0x47a890, (void *, char *, int, int, char *))(game_at(NETMSG), text(label), delay, unk, NULL);
}
static void notice_close(void) { CALL_T(void, 0x47a7d0, (void *))(game_at(NETMSG)); }
static int receive(void) { return CALL_T(int, 0x530320, (void *))(daemon()); }
static void drain(void) {
    while (receive()) {
    }
}
static void pump(void) { CALL_T(void, 0x530360, (void *))(daemon()); }
static void synch(int code, int a, int b) {
    CALL_T(int, 0x532e00, (void *, int, int, int, int, void *, int, int))(daemon(), code, a, b, 0, NULL, 1, 0x2101);
}
static void synch_drain(int code, int a, int b) {
    synch(code, a, b);
    drain();
}
static int turn_done(int stage) { return CALL_C(int, 0x528ea0, (int))(stage); }
static void view_mode(void) { CALL_T(void, 0x511480, (void *, int))(game_at(CONSOLE), 0); }
static void multiwin_draw(void) { CALL_T(void, 0x479330, (void *, int))(game_at(MULTIWIN), 0); }
static int humans_locked(void) { return CALL_T(int, 0x5904a0, (void *))(game_at(LOCKS)); }
static int win_visible(uint32_t w) { return CALL_T(int, 0x5f7e90, (void *))(game_at(w)); }
static void next_human(void) { CALL_C(int, 0x52dbf0, (void))(); }
static void do_checksums(int stage) { CALL_C(void, 0x51e760, (int))(stage); }
static void parse_says(int slot, char *s) { CALL_C(int, 0x625ec0, (int, char *, int, int))(slot, s, -1, -1); }

// The debug save's name: the folder, `kind` (AC), the player, `what` (multi or end), the turn.
static void save_name(uint32_t folder, uint32_t kind, uint32_t what) {
    char num[16];
    char *b = text(STR_BUFFER);
    b[0] = 0;
    strcat(b, text(folder));
    strcat(b, text(kind));
    snprintf(num, sizeof num, "%d", *word(PLAYER));
    strcat(b, num);
    strcat(b, text(what));
    snprintf(num, sizeof num, "%d", *word(TURN));
    strcat(b, num);
}
static void debug_save(uint32_t kind, uint32_t what, uint32_t label) {
    save_name(0x68bc70, kind, what);
    log_say5(text(label), text(STR_BUFFER), 0, 0, 0);
    CALL_C(int, 0x5a94f0, (char *))(text(STR_BUFFER));
}

static struct veh *veh_at(int v) { return (struct veh *)game_at(VEHS + VEH_SIZE * v); }
static uint8_t *proto_at(int p) { return byte(PROTOS + PROTO_SIZE * p); }
static uint8_t *chassis_of(int p) { return byte(CHASSIS + CHASSIS_SIZE * proto_at(p)[0x24]); }
static uint8_t *base_at(int b) { return byte(BASES + BASE_SIZE * b); }

// ---- The air units' fuel (0x529c00) ------------------------------------------------------------------------------

// A unit's hit points: 1 for an artifact (plan 12), else ten per reactor level (1 to 100).
static int hit_points(int proto) {
    if (proto_at(proto)[0x2a] == 0xc) return 1;
    int r = proto_at(proto)[0x27];
    if (r < 1) r = 1;
    else if (r > 100) r = 100;
    return r * 10;
}

void net_air_fuel(void) {
    for (int v = *word(N_VEHS) - 1; v >= 0; v--) {
        struct veh *V = veh_at(v);
        uint8_t *ch = chassis_of(V->proto);
        if (ch[0x49] != 2 || !ch[0x4a]) continue;  // air, with a range
        int left = CALL_C(int, 0x5c1540, (int, int))(v, 0) - V->moves_spent;
        if (left < 0 || left == 0) continue;
        uint8_t *sq = (uint8_t *)*(struct map_tile **)game_at(MAP) + 0x2c * (*word(MAP_HALF_W) * V->y + (V->x >> 1));
        if ((sq[8] & 1) && (sq[2] & 0xf) < 8) continue;  // a base's square
        if (*(uint32_t *)(sq + 8) & 0x40000) continue;   // an airbase
        if (CALL_C(int, 0x5b9580, (int, int, int, int, int))(v, 6, 0x80, -1, -1)) continue;  // a carrier
        int seen = 0;
        if (V->faction == *word(PLAYER) || (V->visibility & bit8(*word(PLAYER)))) {
            CALL_T(void, 0x5108a0, (void *, int, int, int))(game_at(CONSOLE), V->x, V->y, V->faction);
            seen = 1;
        }
        V->state |= 4;
        if (seen) CALL_C(void, 0x504aa0, (int, int, int))(V->x, V->y, 0x80);
        uint8_t *pr = proto_at(V->proto);
        if (chassis_of(V->proto)[0x4a] == 1 && pr[0x24] == 6) {
            V->damage = (uint8_t)(V->damage + (uint8_t)(pr[0x27] * 3));
        } else {
            int d = hit_points(V->proto) - V->damage;
            if (d < 0) d = 0;
            else if (d > 9999) d = 9999;
            V->damage = (uint8_t)(V->damage + d);
        }
        int rest = hit_points(V->proto) - V->damage;
        if (rest < 0 || (rest <= 9999 && rest <= 0)) {
            CALL_C(int, 0x5c0b00, (int))(v);
        } else {
            V->movement_turns = 0;
            CALL_C(void, 0x46af40, (int, int, int))(V->x, V->y, 2);
        }
    }
}

// ---- The upkeep (0x5290a0) ---------------------------------------------------------------------------------------

// Answers 1 when the game is to end (net_turn_done's answer at a stage's end).
static int stage_end(void) { return turn_done(*word(STAGE)); }

// A failed checksum block `k` resynched from the host.
static void resynch(int k) {
    switch (k) {
    case 0:
        synch_drain(0, 0, 0);
        synch_drain(0x24, 0, 0);
        break;
    case 1:
        for (int i = 0; i < 8; i++) {
            synch_drain(6, i, 0);
            synch_drain(7, i, 0);
            synch_drain(0xf, i * 0x40, 0x40);
        }
        break;
    case 2:
        synch_drain(0x1002, 0, 0);
        synch_drain(5, 0, 0);
        break;
    case 3:
        synch_drain(0x25, 0, 0);
        synch_drain(0x12, 0, 0);
        break;
    case 4:
        synch_drain(0x26, 0, 0);
        synch_drain(0x14, 0, 0);
        break;
    default:
        synch_drain(0x30, k - 5, 0);
        break;
    }
}

int net_upkeep(void) {
    static const uint32_t failed[5] = {0x68bcb4, 0x68bcd4, 0x68bcf8, 0x68bd18, 0x68bd3c};
    *word(0x7492cc) = 0;
    CALL_T(void, 0x5d4e40, (void *))(game_at(0x73acd8));
    *word(0x93a968) = 0;
    *word(STAGE) = 0;
    *word(0x945f48) = 1;
    *word(0x93e8f4) = 0;
    *word(SYNCH_MARK) = 0;
    *word(SYNCH_DUE) = 0;
    for (int b = 0; b < *word(N_BASES); b++) {
        uint32_t *state = (uint32_t *)(base_at(b) + 0x30);
        *state &= 0xefffffef;
        if (base_at(b)[4] == *word(PLAYER)) CALL_C(int, 0x5934e0, (int))(b);
    }
    for (int v = 0; v < *word(N_VEHS); v++) CALL_C(int, 0x5c0260, (int))(v);
    int r = stage_end();
    if (r) return r;
    ++*word(STAGE);

    // The factions' upkeep, in the round's order from the turn.
    for (int i = 0; i < 8; i++) {
        int f = (*word(TURN) + i) % 8;
        if (playing(f)) CALL_C(int, 0x527290, (int))(f);
    }
    if ((r = stage_end())) return r;
    ++*word(STAGE);
    send_data(0x2305, 0, *word(0x93e964), 0, 0, 0);

    // The player's bases and leader synched when asked for.
    int synched = 0;
    if (*word(0x93e8f4)) {
        for (int b = 0; b < *word(N_BASES); b++) {
            if (base_at(b)[4] != *word(PLAYER) || !(*(uint32_t *)(base_at(b) + 0x30) & 0x10000010)) continue;
            CALL_C(int, 0x593250, (int))(b);
            drain();
            CALL_C(void, 0x5fc8f0, (void))();
        }
        for (int f = 0; f < 8; f++)
            if (f == *word(PLAYER)) CALL_C(int, 0x5932e0, (int))(f);
        if (*word(0x93e8f4)) {
            drain();
            CALL_C(void, 0x5fc8f0, (void))();
            if ((r = stage_end())) return r;
            synched = 1;
        }
    }
    if (!synched) log_say(0x68bbe4, *word(STAGE), 0, 0);

    // The factions' tech advances, research choices and designs.
    *word(0x945f48) = 2;
    int acted = 0;
    ++*word(STAGE);
    for (int f = 1; f < 8; f++) {
        if (!playing(f)) continue;
        uint8_t *fd = byte(FACTIONS + FACTION_SIZE * f);
        int32_t *advances = (int32_t *)(fd + 0x3d4), *wants = (int32_t *)(fd + 0x3c8),
                *research = (int32_t *)(fd + 0x3cc), *flags = (int32_t *)fd;
        while (*advances) {
            log_say5(text(0x68bbfc), text(MFACTIONS + MFACTION_SIZE * f + 0x34), f, *advances, 0);
            --*advances;
            CALL_C(int, 0x5be530, (int))(f);
            if (human(f)) acted |= (f == *word(PLAYER)) + 1;
        }
        if (*wants && *research < 0) {
            log_say(0x68bc0c, f, 0, 0);
            *research = CALL_C(int, 0x5be380, (int))(f);
            if (human(f)) acted |= (f == *word(PLAYER)) + 1;
        }
        if (*flags & 2) CALL_C(void, 0x581260, (int))(f);
        *flags &= ~2;
    }
    if (acted) {
        if ((r = stage_end())) return r;
    } else {
        log_say(0x68bc1c, *word(STAGE), 0, 0);
    }
    ++*word(STAGE);
    *word(0x945f48) = 0;
    if ((acted & 2) && (*word(0x9a649c) & 0x200))
        CALL_T(void, 0x514f50, (void *, int))(game_at(CONSOLE), *word(PLAYER));

    // The prototypes' upgrades.
    notice(0x68bc34, 0, 1);
    int upgraded = 0;
    *word(0x90ea3c) = 0;
    for (int p = 0x40; p < 0x200; p++) {
        uint16_t *pf = (uint16_t *)(proto_at(p) + 0x30);
        uint16_t f16 = *pf;
        if (!(f16 & 1)) continue;
        int f = p / 64;
        if (bit8(f) & proto_at(p)[0x2c]) continue;
        if (!(f16 & 0x100)) continue;
        upgraded = 1;
        *pf = f16 & ~0x100;
        if (f == *word(PLAYER) && (*word(0x9a6494) & 0x100000)) CALL_C(int, 0x4f0460, (int, int))(*word(PLAYER), p);
    }

    // The host's landmark message.
    int landmark = *word(0x68bf38) > 0;
    if (landmark) {
        if (*word(NET_HOST)) {
            send_data(0x2600, 0, *word(0x68bf38), *word(0x68bf3c), *word(0x68bf40), 0);
            *word(0x703de0) = 1;
            while (!*word(LEAVE)) {
                CALL_C(void, 0x51f200, (void))();
                if (!*word(0x703de0)) break;
            }
        }
        *word(0x68bf38) = -1;
        *word(0x68bf3c) = -1;
        *word(0x68bf40) = -1;
    }
    if (landmark || upgraded) {
        if ((r = stage_end())) return r;
    } else {
        log_say(0x68bc3c, *word(STAGE), 0, 0);
    }

    // The AI factions' turns.
    ++*word(STAGE);
    notice(0x68bc54, 0, 1);
    for (int f = 0; f < 8; f++) {
        if (playing(f) && !human(f)) {
            log_say(0x68bc5c, f, 0, 0);
            CALL_C(int, 0x579510, (int))(f);
        }
    }
    if ((r = stage_end())) return r;

    // The deleted units, the checksums, the save.
    ++*word(STAGE);
    notice(0x68bc68, 0, 1);
    *word(0x93e8bc) = 0;
    for (int i = 0; i < 24; i++) CALL_T(void, 0x52dcd0, (void *, int))(game_at(DELETED), i);
    do_checksums(4);
    if (*byte(PREFS) & 2) {
        if (*word(DETAIL)) debug_save(0x68bc8c, 0x68bc90, 0x68bc98);
        else CALL_C(int, 0x5abd20, (void))();
    }
    CALL_C(int, 0x592ff0, (int, int, int32_t *, int))(0x2307, 0, word(CHECKSUMS), 0x15);
    if ((r = stage_end())) return r;

    // Each human's checksums against ours.
    ++*word(STAGE);
    *word(0x93e8d8) = -1;
    int seen[21] = {0}, shown = 0;
    for (int f = 1; f < 8; f++) {
        if (!playing(f) || !human(f) || f == *word(PLAYER)) continue;
        for (int k = 0; k < 21; k++) {
            int32_t mine = word(CHECKSUMS)[k], theirs = word(THEIR_SUMS)[21 * f + k];
            if (mine == theirs) continue;
            if (!shown) notice(0x68bcac, 0, 1);
            shown = 1;
            if (seen[k]) continue;
            seen[k] = 1;
            if (!*word(NET_HOST)) continue;
            log_say(k < 5 ? failed[k] : 0x68bd5c, f, mine, theirs);
            resynch(k);
        }
    }
    notice_close();
    *word(SYNCH_MARK) = 0;
    *word(SYNCH_DUE) = 0;
    if (shown) return stage_end();
    log_say(0x68bd84, *word(STAGE), 0, 0);
    return 0;
}

// ---- The turn's end (0x529f30) -----------------------------------------------------------------------------------

void net_turn_end(void) {
    int shown = 0;
    if (hotseat()) {
        if (*word(NET_HOST)) send_data(0x4301, 0, 0, 0, 0, 0);
        else
            while (!*word(LEAVE) && !*word(ROUND_OVER)) pump();
    }
    log_say(0x68bd9c, *word(DONE), *word(DONE_B), *word(GAME_FLAGS) & 2);
    CALL_T(void, 0x446a00, (void *, int))(game_at(SOUND), 0x22);
    *word(GAME_FLAGS) |= 2;
    *word(0x939294) = 0;
    view_mode();
    int p = *word(PLAYER);
    if (!*word(NET_HOST)) *word(DONE) |= 1 << (p & 31);
    *word(DONE_B) |= 1 << (p & 31);
    multiwin_draw();
    if (!hotseat()) {
        send_data(0x8301, 0, 0, 0, 0, 0);
        uint32_t(STD * time)(void) = *(uint32_t(STD **)(void))game_at(IMP_TIME);
        uint32_t start = time();
        for (;;) {
            uint32_t h = *byte(HUMANS);
            int waiting = (h & (uint32_t)*word(DONE)) != h || ((uint32_t)*word(0x93e8e0) & h) ||
                          (*word(NET_HOST) && (humans_locked() || *word(0x93e90c)));
            if (!waiting || *word(LEAVE) || !(*word(GAME_FLAGS) & 2)) break;
            if (!shown && time() - start > 1000) {
                notice(0x68bdb8, 0, 0);
                shown = 1;
            }
            pump();
        }
        if (shown) notice_close();
        if (!(*word(GAME_FLAGS) & 2)) return;
        if (!*word(NET_HOST)) {
            log_say(0x68bdc8, *word(DONE), *byte(HUMANS), 0);
        } else if (!*word(LEAVE)) {
            for (;;) {
                int busy = 0;
                for (int i = 1; i < *word(0x93d4f8); i++) {
                    uint8_t *e = byte(LOCKS + 0x1c * i);
                    if (CALL_T(int, 0x58ffa0, (void *))(e) && !(*e & 1)) busy++;
                }
                if (!busy) break;
                CALL_C(void, 0x5fc700, (void))();
                receive();
            }
            send_data(0x4301, 0, 0, 0, 0, 0);
            receive();
        }
        if (!(*word(GAME_FLAGS) & 2)) return;
    }
    log_say(0x68bddc, 0, 0, 0);
    *word(0x93e8f0) = 0;
    *word(0x93e8fc) = 0;
    *word(STAGE) = 0;
    *word(0x93a938) = 1;
    if (win_visible(BASEWIN)) CALL_T(void, 0x41a4c0, (void *))(game_at(BASEWIN));
    CALL_C(void, 0x50ef50, (void))();
    drain();
    CALL_C(void, 0x529c00, (void))();
    do_checksums(0);
    if ((*byte(PREFS) & 2) && *word(DETAIL)) debug_save(0x68be18, 0x68be1c, 0x68be20);
    ++*word(0x93e8bc);
}

// ---- The network game's turn loop (0x52a2e0) ---------------------------------------------------------------------

// The player's first base, or else first unit: its square in *x, *y (-1 when none).
static void first_square(int *x, int *y) {
    *x = *y = -1;
    for (int b = 0; b < *word(N_BASES); b++) {
        if (base_at(b)[4] != *word(PLAYER)) continue;
        *x = *(int16_t *)base_at(b);
        *y = *(int16_t *)(base_at(b) + 2);
        if (*x >= 0) return;
        break;
    }
    for (int v = 0; v < *word(N_VEHS); v++) {
        if (veh_at(v)->faction != *word(PLAYER)) continue;
        *x = veh_at(v)->x;
        *y = veh_at(v)->y;
        return;
    }
}

// The debug log, when the preference and the question ask for it.
static void debug_log(void) {
    if (!CALL_C(int, 0x59db40, (char *, int, int))(text(0x68be34), 0, 0) ||
        !CALL_C(int, 0x5bf310, (char *, int))(text(0x68be40), 0)) {
        *word(DETAIL) = 0;
        CALL_C(void, 0x626450, (int))(0);
        return;
    }
    char num[16];
    char *b = text(STR_BUFFER);
    snprintf(num, sizeof num, "%d", *word(PLAYER));
    b[0] = 0;
    strcat(b, text(0x68be4c));
    strcat(b, num);
    strcat(b, text(0x68be60));
    void *fp = CALL_C(void *, 0x645646, (const char *, const char *))(b, text(0x68be68));
    if (fp) {
        CALL_C(int, 0x645598, (void *))(fp);
    } else {
        b[0] = 0;
        strcat(b, text(0x68be6c));
        snprintf(num, sizeof num, "%d", *word(PLAYER));
        strcat(b, num);
        strcat(b, text(0x68be70));
    }
    CALL_T(void, 0x626040, (void *, char *))(game_at(0x9bbff8), b);
    CALL_T(void, 0x6260d0, (void *))(game_at(0x9bbff8));
    *word(DETAIL) = 1;
    CALL_C(void, 0x626450, (int))(1);
}

// The game ends: the player hangs up, the network's words are cleared, the locks and the network object closed.
static void hang_up(void) {
    static const uint32_t zero[] = {0x93e8c0, 0x93e8c4, 0x93e8c8, 0x93e8cc, 0x93e8f0, 0x93e8ec, 0x93e8fc, 0x93e8f8,
                                    0x93e90c, 0x93e938, 0x93e930, 0x93e934, 0x93e95c, 0x93e958, 0x93e8e0, 0x93e8e4,
                                    0x93e8e8, 0x93e954, 0x93e950, 0x93e940, 0x93e93c, 0x93e944, 0x93e8d0, 0x93e8d4,
                                    0x93e968, 0x93e964, 0x93e8d8, 0x93e8dc};
    CALL_T(void, 0x52e050, (void *))(daemon());
    for (unsigned i = 0; i < sizeof zero / sizeof zero[0]; i++) *word(zero[i]) = 0;
    *word(0x93e960) = 0xff;
    *word(0x93e908) = 0;
    for (int i = 0; i < 8; i++) word(0x93e910)[i] = 0;
    CALL_T(void, 0x5900d0, (void *))(game_at(LOCKS));
    CALL_T(void, 0x4e25b0, (void *))(daemon());
    *word(NET) = 0;
}

// Another hotseat player's turn: the panels in view mode, the player's done bit set, and the daemon's pump until
// the turn comes back or the round is over (the host handing on the turn of one no longer human or playing).
static void others_turn(void) {
    view_mode();
    *word(0x939294) = 0;
    *word(0x939298) = 1;
    view_mode();
    multiwin_draw();
    *word(DONE) |= 1 << (*word(PLAYER) & 31);
    while (!*word(LEAVE) && !*word(ROUND_OVER) && *word(NET_PLAYER) != *word(PLAYER)) {
        *word(0x939294) = 1;
        pump();
        if (*word(NET_HOST)) {
            int f = *word(NET_PLAYER);
            if (f <= 0 || !(bit8(f) & *byte(HUMANS)) || !(bit8(f) & *byte(HUMANS + 1))) next_human();
        }
    }
    *word(0x939294) = 0;
    *word(0x939298) = 0;
}

// The player's own turn.
static void own_turn(void) {
    if (hotseat()) {
        *word(0x93a960) = *word(0x9a64e4);
        *word(GAME_FLAGS) &= ~0x800;
        *word(0x93a954) = 0;
        *word(DONE) &= ~(1 << (*word(PLAYER) & 31));
    }
    CALL_T(void, 0x514050, (void *))(game_at(CONSOLE));
    if (!hotseat()) return;
    *word(0x93a954) = 1;
    while (!*word(LEAVE) && humans_locked()) pump();
    send_data(0x8301, 0, 0, 0, 0, 0);
    if (!*word(LEAVE)) {
        while (*word(NET_PLAYER) == *word(PLAYER)) {
            if (*word(ROUND_OVER)) return;
            pump();
            if (*word(LEAVE)) break;
        }
    }
    if (!*word(ROUND_OVER)) *word(GAME_FLAGS) &= ~0x800;
}

void net_control_turn(void) {
    CALL_C(void, 0x46b190, (int))(1);
    CALL_C(void, 0x538fb0, (int))(*word(0x949878));
    *word(0x93a938) = 1;
    *word(0x93a940) = 1;
    debug_log();
    do_checksums(1);
    if (hotseat()) *word(0x93a954) = 1;
    for (;;) {
        log_say(0x68be78, *word(DONE), *word(DONE_B), 0);
        *word(DONE) = 0;
        *word(DONE_B) = 0;
        *word(0x93e8d4) = 1;
        *word(0x93e968) = 0;
        *word(0x93e964) = 0;
        *word(ROUND_OVER) = 0;
        CALL_T(void, 0x4717a0, (void *))(game_at(0x7f67f8));
        if (!*word(PAUSED)) {
            int f = 1;
            while (!(bit8(f) & *byte(HUMANS + 1)) || !(bit8(f) & *byte(HUMANS))) f++;
            *word(NET_PLAYER) = f;
            CALL_C(void, 0x5258c0, (void))();
            CALL_C(int, 0x5290a0, (void))();
            *word(NET_PLAYER) = 0;
            if (CALL_C(int, 0x524870, (int))(1)) {
                hang_up();
                return;
            }
        }
        CALL_C(void, 0x523c60, (void))();
        *word(0x93a960) = *word(0x9a64e4);
        *word(0x93a938) = 0;
        *word(0x93e8e4) = 0;
        *word(GAME_FLAGS) &= ~0x800;
        if (hotseat()) {
            if (*word(TURN) == 1 || *word(PAUSED)) {
                int x, y;
                first_square(&x, &y);
                if (y >= 0 && y < *word(MAP_H) && x >= 0 && x < *word(MAP_W)) {
                    CALL_T(void, 0x511480, (void *, int))(game_at(CONSOLE), 0);
                    CALL_T(void, 0x46b1f0, (void *, int, int, int))(game_at(CONSOLE), x, y, 1);
                    CALL_T(void, 0x5147e0, (void *, int, int))(game_at(CONSOLE), x, y);
                }
            }
            if (*word(NET_HOST)) {
                if (!*word(PAUSED)) next_human();
                else send_data(0x4309, 0, *word(NET_PLAYER), 0, 0, 0);
            }
        }
        *word(PAUSED) = 0;
        // The player's turns until the round is over.
        for (;;) {
            if (*word(LEAVE)) {
                *word(GAME_FLAGS) |= 2;
                break;
            }
            if (hotseat() && *word(NET_PLAYER) != *word(PLAYER)) {
                others_turn();
            } else if (!hotseat() && (*word(GAME_FLAGS) & 0x800)) {
                *word(GAME_FLAGS) |= 2;
            } else {
                own_turn();
            }
            if (*word(LEAVE)) break;
            if (!hotseat()) {
                CALL_C(void, 0x529f30, (void))();
                if (*word(LEAVE)) break;
            }
            if (hotseat() ? *word(ROUND_OVER) : (*word(GAME_FLAGS) & 2)) break;
        }
        if (hotseat()) CALL_C(void, 0x529f30, (void))();
        if (*word(LEAVE)) return;
    }
}

// ---- The DirectPlay callbacks (0x52e160, 0x52e370) ---------------------------------------------------------------

static uint8_t *record(void *d, int i) { return fbyte(d, D_PLAYERS + PLAYER_SIZE * i); }  // id at +0, faction at +4
static char *record_name(void *d, int i) { return (char *)fbyte(d, D_NAMES + PLAYER_SIZE * i); }
static uint8_t *seat(int i) { return byte(LOBBY + LOBBY_SIZE * i); }

// 0x52e160: a player joins (name and network id).
void THISCALL net_player_join(void *d, char *name, int id) {
    int is_host = *field(d, D_MY_ID) == *field(d, D_HOST_ID);
    *field(d, D_HOST) = is_host;
    if (*field(d, D_COUNT) >= 7 || *field(d, D_STARTED) >= 2) {
        if (is_host) {
            uint8_t packet[0x20] = {0};
            *(uint16_t *)packet = 0x1f01;
            CALL_T(int, 0x630080, (void *, void *, int, int, int))(daemon(), packet, 0x20, id, 1);
        }
        return;
    }
    int n = ++*field(d, D_COUNT);
    *(int32_t *)record(d, n) = id;
    strcpy(record_name(d, n), CALL_T(char *, 0x631a20, (void *, int))(d, id));
    seat(*field(d, D_COUNT))[2] = *byte(0x90e8e2);
    seat(*field(d, D_COUNT))[0] = (uint8_t)*field(d, D_COUNT);
    record(d, *field(d, D_COUNT))[4] = (uint8_t)*field(d, D_COUNT);
    int twice = 0;
    for (int i = 1; i < *field(d, D_COUNT); i++)
        if (*(int32_t *)record(d, i) == *field(d, D_MY_ID)) twice = 1;
    if (twice) {
        parse_says(0, name);
        notice(0x68c148, 3000, 0);
    }
    if (*field(d, D_HOST)) {
        int k = *field(d, D_COUNT);
        uint8_t *s = seat(k);
        *(int32_t *)(s + 0x178) = 0;
        s[0] = 0xff, s[1] = 0, s[2] = 0, s[3] = 0xff, s[4] = 2;
        uint8_t colour = *byte(0x90e8e2);
        s[3] = 0xff;
        s[0] = (uint8_t)*field(d, D_COUNT);
        s[2] = colour;
        s[1] = 0;
        CALL_C(void, 0x47b0f0, (int))(-1);
        CALL_C(void, 0x47b260, (int, int))(k, -1);
        CALL_C(void, 0x47b2e0, (int, int))(k, -1);
        CALL_C(void, 0x47b020, (int))(k);
    }
    if (win_visible(SETUPWIN)) CALL_T(void, 0x481ad0, (void *))(game_at(SETUPWIN));
}

// The table's default name, from the string table.
static char *default_name(void) {
    int32_t id = *(int32_t *)((uint8_t *)*(void **)game_at(0x9b90f8) + 0xfe4);
    return CALL_T(char *, 0x6169a0, (void *, int))(game_at(0x9b90d8), id);
}

// 0x52e370: a player leaves (its network id).
void THISCALL net_player_drop(void *d, int unused, int id) {
    (void)unused;
    int host_lost = 0;
    parse_says(0, text(0x68c150));
    if (*word(0x9be5fc) == id) {
        host_lost = 1;
        *word(0x93e96c) = 1;
    }
    int i = 1, found = 0;
    for (; i <= *field(d, D_COUNT); i++)
        if (*(int32_t *)record(d, i) == id) {
            found = 1;
            break;
        }
    if (found) {
        int32_t w = *field(d, D_WAITING);
        if (w) {
            w &= ~(1 << (i & 31));
            *field(d, D_WAITING) = w;
            if (!w) CALL_T(void, 0x446a00, (void *, int))(game_at(SOUND), 0x15);
        }
        parse_says(0, record_name(d, i));
        int f = (int8_t)record(d, i)[4];
        if (*word(0x93e8d0) == 2) *byte(HUMANS) &= (uint8_t)~bit8(f);
        *field(d, 0x1bbc) &= ~(1 << (record(d, i)[4] & 31));
        if (hotseat() && *word(NET_HOST) && *word(NET_PLAYER) == (int8_t)record(d, i)[4]) {
            int g;
            for (g = *word(NET_PLAYER) + 1; g < 8; g++)
                if ((1u << g & *byte(HUMANS + 1)) && (bit8(g) & *byte(HUMANS))) break;
            if (g < 8) send_data(0x4309, 0, g, 0, 0, 0);
            else *word(ROUND_OVER) = 1;
        }
    }
    uint8_t *rec = record(d, i);
    CALL_T(void, 0x58ff70, (void *))(fbyte(d, D_LOCKS + 0x1c * (int8_t)rec[4]));
    *field(d, D_HUMANS_IN) &= ~*field(d, D_PLAYER_BITS + 4 * (int8_t)rec[4]);
    if (*field(d, D_HOLDER) == (int8_t)rec[4]) {
        *field(d, D_HOLDER) = 0;
        *field(d, D_PENDING) = 0;
    }
    int hs = hotseat();
    int tell;
    if (hs && !*word(0x93a938)) tell = *word(NET_PLAYER) == *word(PLAYER);
    else tell = *word(NET_HOST) != 0;
    if (tell && *word(0x93e8d0) == 2) {
        for (int k = 1; k < 8; k++) {
            uint8_t *e = fbyte(d, D_LOCKS + 0x1c * k);
            if (!playing(k) || !human(k) || k == (int8_t)rec[4]) continue;
            if (!CALL_T(int, 0x58ffa0, (void *))(e) || (*e & 1)) continue;
            *e |= bit8(i);
            if ((*e & *byte(HUMANS)) != *byte(HUMANS)) continue;
            log_say(0x68c154, k, 0, 0);
            send_data(0x1206, k, 0, 0, 0, 0);
            *e |= 1;
        }
    }
    log_say5(text(0x9bb5e8), text(0x68c174), id, i, 0);
    rec[4] = 0xff, rec[5] = 0, rec[6] = 0, rec[7] = 0xff, rec[8] = 2;
    if (*word(0x93e8d0) < 2) seat(i)[0] = 0xff;
    strcpy((char *)seat(i) + 5, default_name());
    strcpy((char *)seat(i) + 0x45, default_name());
    for (int j = i; j <= *field(d, D_COUNT) - 1; j++) {
        memmove(record_name(d, j), record_name(d, j + 1), PLAYER_SIZE);
        memmove(seat(j), seat(j + 1), LOBBY_SIZE);
        seat(j)[0] = (uint8_t)j;
    }
    --*field(d, D_COUNT);
    *field(d, D_HOST) = *field(d, D_MY_ID) == *field(d, D_HOST_ID);
    int waiting = *word(0x93a938);
    int resend;
    if (hs && !waiting) resend = *word(NET_PLAYER) != *word(PLAYER);
    else resend = !*word(NET_HOST);
    if (resend && *word(0x93e8d0) == 2) {
        if (!hs && (*word(DONE) & (1 << (*word(PLAYER) & 31)))) {
            send_data(0x8301, 0, 0, 0, 0, 0);
            waiting = *word(0x93a938);
        }
        if (waiting) send_data(0x2303, 0, *word(STAGE), *word(TURN), 0, 0);
    }
    uint32_t label = host_lost ? (win_visible(SETUPWIN) ? 0x68c198 : 0x68c1ac) : 0x68c1b8;
    notice(label, 3000, 2);
    if (host_lost) {
        if (win_visible(SETUPWIN)) CALL_T(void, 0x47b450, (void *, int))(game_at(SETUPWIN), -2);
        *field(d, 0x1bb0) = 0;
        *field(d, 0x1bb8) = 0;
        *field(d, 0x1ba8) = 0;
        *field(d, 0x1b70) = 2;
        *word(0x93f65c) = 1;
        *field(d, 0x1588) = 1;
    }
    CALL_T(void, 0x481ad0, (void *))(game_at(SETUPWIN));
    int k = 0;
    while (k < 8 && *(int32_t *)record(d, k) != *field(d, D_HOST_ID)) k++;
    log_say5(record_name(d, k), text(0x68c1c0), 0, 0, 0);
    *field(d, 0x1b38) = 0;
}

// ---- Shadow mode -------------------------------------------------------------------------------------------------

extern struct hook_module netturn_module;
#define NT (&netturn_module)
#define P(x) ((int32_t)(intptr_t)(x))

// The game's calls run the original (they happen only in a network game); a call from a sweep or a check reaches
// ours.
#define NT_ENTRY(ret, cc, name, params, args)                    \
    static ret cc shadow_##name params {                         \
        if (hooks_nested) SHADOW_TAIL_##ret(orig_##name args);   \
        if (shadow_bypass()) SHADOW_TAIL_##ret(name args);       \
        stats_##name.calls++;                                    \
        shadow_tick(NT);                                         \
        SHADOW_TAIL_##ret(orig_##name args);                     \
    }
#define CDECL_
SHADOW_DECLARE(void, net_control_turn, (void))
SHADOW_DECLARE(int, net_upkeep, (void))
SHADOW_DECLARE(void, net_turn_end, (void))
SHADOW_DECLARE(void, net_air_fuel, (void))
SHADOW_DECLARE_T(void, net_player_join, (void *d, char *name, int id))
SHADOW_DECLARE_T(void, net_player_drop, (void *d, int unused, int id))
NT_ENTRY(void, CDECL_, net_control_turn, (void), ())
NT_ENTRY(int, CDECL_, net_upkeep, (void), ())
NT_ENTRY(void, CDECL_, net_turn_end, (void), ())
NT_ENTRY(void, CDECL_, net_air_fuel, (void), ())
NT_ENTRY(void, THISCALL, net_player_join, (void *d, char *name, int id), (d, name, id))
NT_ENTRY(void, THISCALL, net_player_drop, (void *d, int unused, int id), (d, unused, id))

// ---- The mocks (shadow mode only; netturn_mocks, listed after nethandler_mocks, and netturn_late, listed last) ----

// The sweep's answers and side effects, the same in both runs (each run starts them afresh).
static int knob_done[8], knob_end_at, knob_turn_end_leave, knob_human, knob_prefs, knob_xpop, knob_fopen,
    knob_select, knob_wait_clear;
static int n_done, n_end, n_turn_end, n_human, n_wait;
static void knobs_rewind(void) { n_done = n_end = n_turn_end = n_human = n_wait = 0; }
static uint8_t mock_file[0x20];
// The mocks answer only while this module's sweep runs, so that other sweeps' runs reach what is behind them.
static int mocking;

static uint32_t str_hash(const char *s) {
    uint32_t h = 2166136261u;
    for (int i = 0; s && s[i] && i < 0x400; i++) h = (h ^ (uint8_t)s[i]) * 16777619u;
    return h;
}

// A pointer into the stack (a frame whose place differs between the runs) by being there.
static int32_t S(const void *p) {
    uintptr_t v = (uintptr_t)p, sp = (uintptr_t)__builtin_frame_address(0);
    return v > sp - 0x100 && v < sp + 0x80000 ? 0x57ac : P(p);
}

#define MOCK_C(id, addr, answer, hash, params, args, ...)                                      \
    static int (*orig_mock_##id) params;                                                       \
    static struct hook_stats stats_mock_##id = {"(netturn mock " #id ")"};                         \
    static int shadow_mock_##id params {                                                       \
        int32_t a_[] = {0, __VA_ARGS__};                                                       \
        int32_t r_;                                                                            \
        if (mocking && netwrap_mock_enter(addr, a_ + 1, (int)(sizeof a_ / 4) - 1, hash, &r_)) return answer; \
        return orig_mock_##id args;                                                            \
    }
#define MOCK_T(id, addr, answer, hash, params, args, ...)                                      \
    static int(THISCALL *orig_mock_##id) params;                                               \
    static struct hook_stats stats_mock_##id = {"(netturn mock " #id ")"};                         \
    static int THISCALL shadow_mock_##id params {                                              \
        int32_t a_[] = {0, __VA_ARGS__};                                                       \
        int32_t r_;                                                                            \
        if (mocking && netwrap_mock_enter(addr, a_ + 1, (int)(sizeof a_ / 4) - 1, hash, &r_)) return answer; \
        return orig_mock_##id args;                                                            \
    }

// net_turn_done's answers: the sweep's, by the call's number.
static int done_answer(void) { return n_done < 8 ? knob_done[n_done++] : 1; }
// end_of_game: 1 at the sweep's call, so that the rounds end.
static int end_answer(void) { return ++n_end >= knob_end_at; }
// The upkeep's landmark wait: its word cleared after the sweep's number of passes.
static int wait_effect(void) {
    if (++n_wait >= knob_wait_clear) *word(0x703de0) = 0;
    return 0;
}
// The turn's end in net_control_turn's run: the turn-end bit set, as the real one does, and the leave word at the
// sweep's call.
static int turn_end_effect(void) {
    *word(GAME_FLAGS) |= 2;
    if (++n_turn_end >= knob_turn_end_leave) *word(LEAVE) = 1;
    return 0;
}
// The player's turn: by the sweep's knob, nothing, the turn ended, the hotseat turn handed on, or the round over.
static int human_effect(void) {
    int k = (knob_human >> (2 * (n_human++ & 7))) & 3;
    if (k == 1) *word(GAME_FLAGS) |= 2;
    if (k == 2) *word(NET_PLAYER) = *word(NET_PLAYER) % 7 + 1;
    if (k == 3) *word(ROUND_OVER) = 1;
    return 0;
}

MOCK_T(win_close, 0x5d4e40, r_, 0, (void *w), (w), S(w))
MOCK_C(veh_promote, 0x5c0260, r_, 0, (int v), (v), v)
MOCK_C(turn_done, 0x528ea0, done_answer(), 0, (int stage), (stage), stage)
MOCK_C(faction_upkeep, 0x527290, r_, 0, (int f), (f), f)
MOCK_C(all_tasks, 0x5fc8f0, r_, 0, (void), (), 0)
MOCK_C(tech_selection, 0x5be380, knob_select, 0, (int f), (f), f)
MOCK_C(consider_designs, 0x581260, r_, 0, (int f), (f), f)
MOCK_T(set_ai, 0x514f50, r_, 0, (void *c, int f), (c, f), S(c), f)
MOCK_C(upgrade_protos, 0x4f0460, r_, 0, (int f, int p), (f, p), f, p)
MOCK_C(wait_loop, 0x51f200, wait_effect(), 0, (void), (), 0)
MOCK_C(enemy_turn, 0x579510, r_, 0, (int f), (f), f)
MOCK_C(checksums, 0x51e760, r_, 0, (int stage), (stage), stage)
MOCK_C(save_daemon, 0x5a94f0, r_, str_hash(name), (char *name), (name), 0)
MOCK_C(auto_save, 0x5abd20, r_, 0, (void), (), 0)
MOCK_C(boom, 0x504aa0, r_, 0, (int x, int y, int flags), (x, y, flags), x, y, flags)
MOCK_T(basewin_exit, 0x41a4c0, r_, 0, (void *w), (w), S(w))
MOCK_C(go_reset, 0x50ef50, r_, 0, (void), (), 0)
MOCK_T(view_mode, 0x511480, r_, 0, (void *c, int a), (c, a), S(c), a)
MOCK_C(turn_phase, 0x5258c0, r_, 0, (void), (), 0)
MOCK_C(upkeep, 0x5290a0, r_, 0, (void), (), 0)
MOCK_C(turn_end, 0x529f30, turn_end_effect(), 0, (void), (), 0)
MOCK_C(end_of_game, 0x524870, end_answer(), 0, (int flag), (flag), flag)
MOCK_T(mw_clear, 0x4717a0, r_, 0, (void *w), (w), S(w))
MOCK_T(human_turn, 0x514050, human_effect(), 0, (void *c), (c), S(c))
MOCK_T(con_5147e0, 0x5147e0, r_, 0, (void *c, int x, int y), (c, x, y), S(c), x, y)
MOCK_C(prefs_get_2, 0x59db40, knob_prefs, str_hash(key), (char *key, int a, int b), (key, a, b), a, b)
MOCK_C(fopen, 0x645646, knob_fopen ? P(mock_file) : 0, str_hash(name) ^ str_hash(mode), (const char *name, const char *mode),
       (name, mode), 0)
MOCK_C(fclose, 0x645598, r_, 0, (void *fp), (fp), S(fp))
MOCK_T(dlog_init, 0x626040, r_, str_hash(name), (void *l, char *name), (l, name), S(l))
MOCK_T(dlog_reset, 0x6260d0, r_, 0, (void *l), (l), S(l))
MOCK_C(log_state, 0x626450, r_, 0, (int on), (on), on)
MOCK_C(send_records, 0x47b0f0, r_, 0, (int to), (to), to)
MOCK_C(send_options, 0x47b260, r_, 0, (int k, int to), (k, to), k, to)
MOCK_C(send_setup, 0x47b2e0, r_, 0, (int k, int to), (k, to), k, to)
MOCK_C(send_list, 0x47b020, r_, 0, (int k), (k), k)
MOCK_T(setup_button, 0x47b450, r_, 0, (void *w, int b), (w, b), S(w), b)
// The join's refusal (0x1f01): the original sets only its type, the rest is its frame's, so only the type is
// compared; other packets go on to the mocks behind.
static int(THISCALL *orig_mock_send_raw)(void *d, void *p, int size, int to, int flag);
static struct hook_stats stats_mock_send_raw = {"(netturn mock send)"};
static int THISCALL shadow_mock_send_raw(void *d, void *p, int size, int to, int flag) {
    int32_t r, a[3] = {size, to, flag};
    if (mocking && size == 0x20 && *(uint16_t *)p == 0x1f01 && netwrap_mock_enter(0x630080, a, 3, 0x1f01, &r)) return r;
    return orig_mock_send_raw(d, p, size, to, flag);
}
// The MULTIDEBUG question, in front of quiet.c's hold (netturn_late).
MOCK_C(x_pop, 0x5bf310, knob_xpop, str_hash(label), (char *label, int cb), (label, cb), cb)
// The questions' run (exec_3), in front of nethandler's mock and quiet.c's hold, for the time controls' sweep
// (netconsole.c): while it sets answers, the first and second calls get them; otherwise the call goes on behind.
static int exec_on, exec_answer[2], exec_n;
void netturn_exec_knobs(int on, int first, int second) {
    exec_on = on, exec_answer[0] = first, exec_answer[1] = second, exec_n = 0;
}
static int(THISCALL *orig_mock_exec_3)(void *pop, int a, int cb);
static struct hook_stats stats_mock_exec_3 = {"(netturn mock exec_3)"};
static int THISCALL shadow_mock_exec_3(void *pop, int a, int cb) {
    int32_t r, args[2] = {a, cb};
    if (exec_on && netwrap_mock_enter(0x602600, args, 2, 0, &r)) return exec_answer[exec_n < 2 ? exec_n++ : 1];
    return orig_mock_exec_3(pop, a, cb);
}

// A clock that moves 400 ms at each reading.
static uint32_t fake_now;
static uint32_t STD fake_time(void) { return fake_now += 400; }

// ---- The sweep ---------------------------------------------------------------------------------------------------

static uint32_t sweep_seed;
static int sweep_rand(int n) {
    sweep_seed = sweep_seed * 1103515245u + 12345u;
    return n > 0 ? (int)((sweep_seed >> 16) % (unsigned)n) : 0;
}

// One function's run from the same state with the mocks (the original's, then ours), all game memory compared.
#define NT_RUN(name, effect, what, call_orig, call_ours)             \
    do {                                                             \
        struct hook_writes w_ = {0};                                 \
        netwrap_run_begin(&w_, effect, 0);                           \
        knobs_rewind(), fake_now = 0;                                \
        int want_ = (call_orig);                                     \
        netwrap_run_middle(&w_);                                     \
        knobs_rewind(), fake_now = 0;                                \
        int got_ = (call_ours);                                      \
        netwrap_run_end(&w_, &stats_##name, what, got_, want_);      \
    } while (0)

// A faction's bit or not, at the sweep's odds.
static uint8_t some_bits(void) { return (uint8_t)sweep_rand(256); }

// The network words the turn's code reads, made up.
static void net_state(void) {
    *byte(NET_FLAGS) = (uint8_t)((*byte(NET_FLAGS) & ~0x10) | (sweep_rand(2) ? 0x10 : 0));
    *word(NET_HOST) = sweep_rand(3) != 0;
    *word(NET_PLAYER) = sweep_rand(3) ? *word(PLAYER) : 1 + sweep_rand(7);
    *byte(HUMANS) = some_bits(), *byte(HUMANS + 1) = some_bits();
    *word(ROUND_OVER) = sweep_rand(4) == 0;
    *word(LEAVE) = 0;
    *word(PAUSED) = sweep_rand(4) == 0;
    *word(DONE) = some_bits(), *word(DONE_B) = some_bits();
    *word(0x93e8e0) = sweep_rand(3) ? 0 : some_bits();
    *word(0x93e90c) = sweep_rand(3) == 0;
    *word(GAME_FLAGS) = (*word(GAME_FLAGS) & ~0x802) | (sweep_rand(4) ? 0 : 0x800) | (sweep_rand(4) ? 0 : 2);
    *byte(PREFS) = (uint8_t)((*byte(PREFS) & ~2) | (sweep_rand(2) ? 2 : 0));
    *word(DETAIL) = sweep_rand(2);
    *word(0x93a938) = sweep_rand(2);
    *word(0x93e8d0) = sweep_rand(4);
    *word(0x93d4f8) = sweep_rand(5);
    for (int i = 0; i < 8; i++) knob_done[i] = sweep_rand(12) == 0;
    knob_select = sweep_rand(90) - 1;
    knob_wait_clear = 1 + sweep_rand(3);
    knob_end_at = 1 + sweep_rand(3);
    knob_turn_end_leave = 1 + sweep_rand(4);
    knob_human = sweep_rand(1 << 16);
    knob_prefs = sweep_rand(2), knob_xpop = sweep_rand(2), knob_fopen = sweep_rand(2);
}
// The lock table's entries made up, none busy without its bit 0 (the host's wait for them has no way out).
static void lock_state(void) {
    for (int i = 0; i < 8; i++) {
        uint8_t *e = byte(LOCKS + 0x1c * i);
        for (int k = 0; k < 0x1c; k++) e[k] = 0;
        if (sweep_rand(3)) continue;
        e[0] = (uint8_t)(sweep_rand(256) | 1);
        int32_t *sq = (int32_t *)(e + 4);
        sq[0] = sweep_rand(*word(MAP_W)), sq[1] = sweep_rand(*word(MAP_H)), sq[2] = sweep_rand(2) ? 1 : 0x11;
    }
    *word(LOCKS + 0xe0) = sweep_rand(3) ? 0 : 1 + sweep_rand(7);
}

// The air units: a few made air units with a range (of the chassis the rules give), some missiles, with moves and
// damage made up, on squares with and without bases, airbases and carriers.
static void sweep_air(void) {
    int air[16], n_air = 0;
    for (int c = 0; c < 16 && n_air < 16; c++) {
        uint8_t *ch = byte(CHASSIS + CHASSIS_SIZE * c);
        if (ch[0x49] == 2 && ch[0x4a]) air[n_air++] = c;
    }
    if (!n_air) return;
    int vc = *word(N_VEHS);
    for (int round = 0; round < 4; round++) {
        for (int k = 0; k < 8; k++) {
            int v = sweep_rand(vc);
            struct veh *V = veh_at(v);
            uint8_t *pr = proto_at(V->proto);
            pr[0x24] = (uint8_t)(sweep_rand(4) ? air[sweep_rand(n_air)] : 6);
            pr[0x27] = (uint8_t)(sweep_rand(4) ? 1 + sweep_rand(4) : sweep_rand(200));
            pr[0x2a] = (uint8_t)(sweep_rand(5) ? sweep_rand(12) : 0xc);
            V->moves_spent = (uint8_t)sweep_rand(12);
            V->damage = (uint8_t)sweep_rand(sweep_rand(3) ? 20 : 256);
            if (sweep_rand(3) == 0) V->faction = (uint8_t)*word(PLAYER);
            V->visibility = some_bits();
            if (V->x >= 0 && V->y >= 0) {
                uint8_t *sq = (uint8_t *)*(struct map_tile **)game_at(MAP) +
                              0x2c * (*word(MAP_HALF_W) * V->y + (V->x >> 1));
                sq[8] = (uint8_t)((sq[8] & ~1) | (sweep_rand(4) ? 0 : 1));
                sq[2] = (uint8_t)((sq[2] & 0xf0) | (sweep_rand(2) ? sweep_rand(8) : 0xf));
                if (sweep_rand(6) == 0) *(uint32_t *)(sq + 8) ^= 0x40000;
            }
        }
        NT_RUN(net_air_fuel, 0, "air fuel", (orig_net_air_fuel(), 0), (net_air_fuel(), 0));
    }
}

// The upkeep over made-up factions, prototypes, checksums and network words.
static void sweep_upkeep(void) {
    for (int round = 0; round < 4; round++) {
        net_state();
        *word(0x93e8f4) = sweep_rand(2);
        *word(0x93e964) = sweep_rand(5);
        *word(0x9a649c) ^= sweep_rand(2) ? 0x200 : 0;
        *word(0x9a6494) ^= sweep_rand(2) ? 0x100000 : 0;
        for (int f = 1; f < 8; f++) {
            uint8_t *fd = byte(FACTIONS + FACTION_SIZE * f);
            *(int32_t *)(fd + 0x3d4) = sweep_rand(4) ? 0 : 1 + sweep_rand(2);
            *(int32_t *)(fd + 0x3c8) = sweep_rand(2);
            *(int32_t *)(fd + 0x3cc) = sweep_rand(3) ? sweep_rand(60) : -1;
            *(int32_t *)fd ^= sweep_rand(3) ? 0 : 2;
        }
        for (int k = 0; k < 12; k++) {
            int p = 0x40 + sweep_rand(0x1c0);
            *(uint16_t *)(proto_at(p) + 0x30) = (uint16_t)sweep_rand(0x10000);
            proto_at(p)[0x2c] = some_bits();
        }
        *word(0x68bf38) = sweep_rand(3) ? -1 : 1 + sweep_rand(40);
        *word(0x68bf3c) = sweep_rand(40), *word(0x68bf40) = sweep_rand(40);
        for (int k = 0; k < 21; k++) {
            word(CHECKSUMS)[k] = sweep_rand(1 << 30);
            for (int f = 1; f < 8; f++) word(THEIR_SUMS)[21 * f + k] = sweep_rand(12) ? word(CHECKSUMS)[k] : sweep_rand(99);
        }
        for (int b = 0; b < *word(N_BASES); b++)
            if (sweep_rand(3) == 0) *(uint32_t *)(base_at(b) + 0x30) ^= 0x10000010;
        int effect = sweep_rand(3);
        NT_RUN(net_upkeep, effect, "upkeep", orig_net_upkeep(), net_upkeep());
    }
}

// The turn's end, with and without hotseat, waiting on the humans (the notice after a second) and the locks.
static void sweep_turn_end(void) {
    for (int round = 0; round < 6; round++) {
        net_state();
        lock_state();
        *word(GAME_FLAGS) |= sweep_rand(4) ? 2 : 0;
        int effect = sweep_rand(3);
        NT_RUN(net_turn_end, effect, "turn end", (orig_net_turn_end(), 0), (net_turn_end(), 0));
    }
}

// net_control_turn's rounds, the upkeep and the turn's end mocked: ended by the end of game, the leave word or the
// pump (netwrap's mock sets the leave word after a few passes).
static void sweep_control(void) {
    for (int round = 0; round < 6; round++) {
        net_state();
        lock_state();
        if (!(*byte(HUMANS) & *byte(HUMANS + 1) & 0xfe)) {  // (the first-human loop needs one)
            int f = 1 + sweep_rand(7);
            *byte(HUMANS) |= bit8(f), *byte(HUMANS + 1) |= bit8(f);
        }
        *word(TURN) = sweep_rand(3) ? 1 : 2 + sweep_rand(100);
        int effect = sweep_rand(3);
        NT_RUN(net_control_turn, effect, "control turn", (orig_net_control_turn(), 0), (net_control_turn(), 0));
    }
}

// The players' records and seats made up.
static void player_state(void *d) {
    int n = sweep_rand(8);
    *field(d, D_COUNT) = n;
    *field(d, D_MY_ID) = 0x100 + sweep_rand(4);
    *field(d, D_HOST_ID) = sweep_rand(2) ? *field(d, D_MY_ID) : 0x100 + sweep_rand(4);
    *field(d, D_STARTED) = sweep_rand(4) ? 0 : 1 + sweep_rand(2);
    *field(d, D_WAITING) = sweep_rand(2) ? 0 : (1 << sweep_rand(8));
    for (int i = 0; i < 9; i++) {
        uint8_t *r = fbyte(d, D_NAMES + PLAYER_SIZE * i);
        for (int k = 0; k < PLAYER_SIZE && D_NAMES + PLAYER_SIZE * i + k < 0x1be0; k++) r[k] = (uint8_t)sweep_rand(256);
        if (D_NAMES + PLAYER_SIZE * i + 0x20 < 0x1be0) {
            r[sweep_rand(0x1f)] = 0;
            *(int32_t *)(r + 0x20) = 0x100 + sweep_rand(6);
            r[0x24] = (uint8_t)(sweep_rand(4) ? sweep_rand(8) : sweep_rand(256));
        }
    }
    for (int i = 0; i < 8; i++) {
        uint8_t *s = seat(i);
        for (int k = 0; k < LOBBY_SIZE; k++) s[k] = (uint8_t)sweep_rand(256);
    }
    *word(0x9be5fc) = sweep_rand(2) ? *field(d, D_HOST_ID) : 0x100 + sweep_rand(6);
    for (int i = 0; i < 8; i++) *field(d, D_PLAYER_BITS + 4 * i) = some_bits();
    *field(d, D_HUMANS_IN) = some_bits();
    *field(d, D_HOLDER) = sweep_rand(8);
    *field(d, 0x1bbc) = some_bits();
}

static void sweep_players(void *d) {
    for (int round = 0; round < 8; round++) {
        net_state();
        lock_state();
        player_state(d);
        int id = 0x100 + sweep_rand(6);
        int effect = sweep_rand(3);
        NT_RUN(net_player_join, effect, "join", (orig_net_player_join(d, text(0x68c1c0), id), 0),
               (net_player_join(d, text(0x68c1c0), id), 0));
        net_state();
        lock_state();
        player_state(d);
        id = sweep_rand(3) ? *(int32_t *)record(d, 1 + sweep_rand(7)) : 0x100 + sweep_rand(6);
        NT_RUN(net_player_drop, effect, "drop", (orig_net_player_drop(d, 0, id), 0), (net_player_drop(d, 0, id), 0));
    }
}

static void netturn_sweep(void) {
    if (!*game_map || *game_veh_count <= 0 || *word(NET)) return;
    void *d = daemon();
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    sweep_seed = (uint32_t)*game_turn * 2654435761u + 41u;
    struct hook_writes outer = {.protect_only = 1};
    hooks_writes_game(&outer);
    hooks_writes_begin(&outer);
    void **iat = game_at(IMP_TIME);
    void *keep = *iat;
    *iat = (void *)fake_time;
    *word(NET) = 1;
    mocking = 1;
    sweep_air();
    sweep_upkeep();
    sweep_turn_end();
    sweep_control();
    sweep_players(d);
    mocking = 0;
    *word(NET) = 0;
    *iat = keep;
    hooks_writes_abandon(&outer);
    hooks_sweeping = sweeping;
}

// ---- The hooks ---------------------------------------------------------------------------------------------------

#define PUSH_EBP_MOV_EBP_ESP 0x55, 0x8b, 0xec
static const struct hook netturn_hooks[] = {
    HOOK(0x52a2e0, net_control_turn, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x50),
    HOOK(0x5290a0, net_upkeep, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x64),
    HOOK(0x529f30, net_turn_end, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x50),
    HOOK(0x529c00, net_air_fuel, PUSH_EBP_MOV_EBP_ESP, 0x51, 0xa1, 0xc8, 0x64, 0x9a, 0x00),
    HOOK(0x52e160, net_player_join, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x20),
    HOOK(0x52e370, net_player_drop, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x10),
};
struct hook_module netturn_module = {"netturn", netturn_hooks, HOOK_COUNT(netturn_hooks), netturn_sweep, NULL, -1};

#define MOCK(addr, id, ...)                                                                                  \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)shadow_mock_##id, \
     (void *)shadow_mock_##id, (void **)&orig_mock_##id, &stats_mock_##id, 1}
#define MOCK_CALL(addr, id, ...)                                                                             \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)shadow_mock_##id, \
     (void *)shadow_mock_##id, (void **)&orig_mock_##id, &stats_mock_##id, 1, 1}
static const struct hook netturn_mock_hooks[] = {
    MOCK_CALL(0x5d4e40, win_close, 0x56, 0x57, 0x8b, 0xf1, 0xe8, 0xf7, 0x67, 0x01, 0x00),
    MOCK(0x5c0260, veh_promote, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x8b, 0x75, 0x08),
    MOCK(0x528ea0, turn_done, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x50),
    MOCK(0x527290, faction_upkeep, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x56),
    MOCK(0x5fc8f0, all_tasks, 0x83, 0xec, 0x38, 0x53, 0x8b, 0x1d, 0x5c, 0x93, 0x66, 0x00),
    MOCK(0x5be380, tech_selection, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0x60, 0xf6, 0x93, 0x00),
    MOCK(0x581260, consider_designs, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x3c),
    MOCK(0x514f50, set_ai, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x57),
    MOCK(0x4f0460, upgrade_protos, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),
    MOCK(0x51f200, wait_loop, 0xa1, 0x60, 0xf6, 0x93, 0x00),
    MOCK(0x579510, enemy_turn, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),
    MOCK(0x51e760, checksums, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0xa0, 0x05, 0x00, 0x00),
    MOCK(0x5a94f0, save_daemon, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x08, 0x01, 0x00, 0x00),
    MOCK(0x5abd20, auto_save, 0xa1, 0x5c, 0xa9, 0x93, 0x00),
    MOCK(0x504aa0, boom, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x44, 0x01, 0x00, 0x00),
    MOCK(0x41a4c0, basewin_exit, 0x53, 0x56, 0x8b, 0xf1, 0x57),
    MOCK(0x50ef50, go_reset, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x53),
    MOCK(0x511480, view_mode, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0x88, 0x92, 0x93, 0x00),
    MOCK(0x5258c0, turn_phase, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x10),
    MOCK(0x5290a0, upkeep, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x64),
    MOCK(0x529f30, turn_end, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x50),
    MOCK(0x524870, end_of_game, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x90, 0x00, 0x00, 0x00),
    MOCK(0x4717a0, mw_clear, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x53),
    MOCK(0x514050, human_turn, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),
    MOCK(0x5147e0, con_5147e0, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x0c),
    MOCK(0x59db40, prefs_get_2, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x50),
    MOCK(0x645646, fopen, 0x6a, 0x40, 0xff, 0x74, 0x24, 0x0c),
    MOCK(0x645598, fclose, 0x56, 0x8b, 0x74, 0x24, 0x08),
    MOCK(0x626040, dlog_init, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c),
    MOCK(0x6260d0, dlog_reset, 0x8b, 0x01, 0x68, 0x84, 0x73, 0x69, 0x00),
    MOCK(0x626450, log_state, 0x8b, 0x4c, 0x24, 0x04, 0x33, 0xc0),
    MOCK(0x47b0f0, send_records, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x74, 0x0a, 0x00, 0x00),
    MOCK(0x47b260, send_options, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x28),
    MOCK(0x47b2e0, send_setup, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x78, 0x01, 0x00, 0x00),
    MOCK(0x47b020, send_list, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0xf0, 0xd4, 0x93, 0x00),
    MOCK(0x47b450, setup_button, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x9c, 0x0d, 0x00, 0x00),
    MOCK(0x630080, send_raw, 0x81, 0xec, 0xe4, 0x00, 0x00, 0x00),
};
struct hook_module netturn_mocks_module = {"netturn_mocks", netturn_mock_hooks, HOOK_COUNT(netturn_mock_hooks), NULL, NULL, -1};
static const struct hook netturn_late_hooks[] = {
    MOCK(0x5bf310, x_pop, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x0c),
    MOCK(0x602600, exec_3, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
};
struct hook_module netturn_late_module = {"netturn_late", netturn_late_hooks, HOOK_COUNT(netturn_late_hooks), NULL, NULL, -1};
