// The network game's message handler, 0x534400 (OpenSMACX: NetDaemon's process_message): every packet another
// player sends comes through it, from the daemon's receive (0x530320), its pump (0x530360), the waits and the
// start's synchs. Reimplemented from terranx.exe 2.0's disassembly; neither OpenSMACX nor Thinker has its body.
//
// The handler is called (thiscall, on the NetDaemon 0x93cd90) with the packet, its size and the sender's network
// id. A packet starts with its type (a word), then at +4 a word most types use for a faction, +8 a time stamp and
// +0xc the round of deletions it was numbered in (netgame.c's net_fix_packet); the rest depends on the type.
//
// The original keeps a Popup on its stack (0x5510 bytes: the Popup's constructor at the start, its members taken
// apart inline at every way out) and an mfile, and finds the sender's faction (net_player_faction). Then:
// - a chat-window packet (type 0x5xx other than 0x1501) that does not come from the faction the trade window is
//   talking to is answered "busy" (0x1505), except 0x1505 itself, which is dropped;
// - each type does its own thing (below, by group);
// - a type no case knows, with bit 0x8000 or 0x2000 set, is the other side's order to be carried out here: its
//   time stamp set, its unit numbers brought up to date (net_fix_packet; dropped when its unit is gone), and sent
//   back marked done (bit 0x4000) with the next round number;
// - at the common end, an answer (bit 0x4000) to the diplomacy request this player has outstanding
//   (daemon+0x1ba8) from this player clears it.
//
// Checks. The game reaches the handler only in a network game, so its calls run the original in shadow mode
// (module nethandler; src/ui/netmsg.c already has the module named netmsg). The sweep (chained from jackalnet's,
// which netwrap's runs every turn) drives it over every type it knows and a few it does not, twice a turn, with
// made-up packets and state, on a protected copy of the game: the original's run and ours from the same state, all
// of the game's writable memory compared, the packet as each run leaves it compared by its defined bytes, and every
// call into the game recorded in the original's run and replayed to ours (netwrap's mock layer; text arguments by
// content, pointers into either run's stack only by being on the stack). Mocked: the logs, my_srand, the units'
// actions and the battle, the Council, the popups and the Popup's start, sprite and exec_3 (answers the sweep's),
// the trade and chat windows, the ticker, the reports, the landmarks and the map's redraw, the file transfer's
// mfile calls and file check, the network name, and (netwrap's and netgame's mocks) the treaty calls, order_veh,
// the send, the synch, the poll, mem_get/free (netwrap's arena) and the NetMsg. The lock table's helpers, the packet
// senders, the player records, parse_* and the other pure readers run for real. The Popup on the frame is built
// and taken apart for real (its constructor allocates nothing); what the early way out takes apart lies on the stack
// alone, so no plant there shows. Not walked: 0x1101's loop that handles every message while its synch is
// outstanding (the sweep always has one outstanding, or the loop would poll for ever).
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "netgame.h"
#include "netwrap.h"
#include "quiet.h"
#include "shadow.h"

#define STD __attribute__((stdcall))

enum {
    NET = 0x93f660,
    DAEMON = 0x93cd90,
    PLAYER = 0x939284,
    TURN = 0x9a64d4,
    NET_FLAGS = 0x9a681c,  // bit 0x10: a hotseat or e-mail game
    NET_PLAYER = 0x9a6820,
    NET_HOST = 0x93e8c0,
    HUMANS = 0x9a64e8,     // byte: the human factions; +1: those still playing
    ROUND_OVER = 0x93a950,
    GENDER = 0x9bbfec, PLURAL = 0x9bbff0,
    MFACTION = 0x946a50, MFACTION_SIZE = 0x59c,
    NETMSG = 0x805338,
    MULTIWIN = 0x7fd648,
    DIPLOWIN = 0x73acd8,
    CHATWIN = 0x80a6f8,
    IMP_TIME = 0x669368,
    XFER = 0x93e970,       // the file transfer's table: 256 records of 0x11c bytes
};
enum {
    D_PLAYERS = 0x78c, PLAYER_SIZE = 0x19c, D_PLAYER_COUNT = 0x768,
    D_ROUND = 0x1b2c,
};

static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static uint8_t *byte(uint32_t addr) { return (uint8_t *)game_at(addr); }
static int32_t *field(void *d, int off) { return (int32_t *)((uint8_t *)d + off); }
static int32_t mf(int f, int off) { return *word(MFACTION + MFACTION_SIZE * f + off); }
static char *mfs(int f, int off) { return (char *)game_at(MFACTION + MFACTION_SIZE * f + off); }
static char *text(uint32_t addr) { return (char *)game_at(addr); }
static uint32_t now(void) { return (*(uint32_t(STD **)(void))game_at(IMP_TIME))(); }

// Callees at the game's addresses, so that in shadow mode each call reaches the hooks and mocks there.
#define CALL_C(ret, addr, params) ((ret(*) params)game_at(addr))
#define CALL_T(ret, addr, params) ((ret(THISCALL *) params)game_at(addr))
static void log_say(uint32_t t, int a, int b, int c) { CALL_C(void, 0x6262f0, (char *, int, int, int))(text(t), a, b, c); }
static void parse_says(int slot, char *s, int g, int p) { CALL_C(int, 0x625ec0, (int, char *, int, int))(slot, s, g, p); }
static void parse_num(int slot, int v) { CALL_C(int, 0x625e30, (int, int))(slot, v); }
static void nm_message_data(int type, int to, int a, int b, int c, int d) {
    CALL_C(int, 0x592ee0, (int, int, int, int, int, int))(type, to, a, b, c, d);
}
static void multiwin_draw(void) { CALL_T(void, 0x479330, (void *, int))(game_at(MULTIWIN), 0); }
static void netmsg_pop(uint32_t label, int delay) {
    CALL_T(void, 0x47a890, (void *, char *, int, int, char *))(game_at(NETMSG), text(label), delay, 0, NULL);
}
static int win_is_visible(uint32_t w) { return CALL_T(int, 0x5f7e90, (void *))(game_at(w)); }
static void diplowin_redraw(void) { CALL_T(void, 0x5d5a70, (void *))(game_at(DIPLOWIN)); }
static void diplo_open(int f, int other) { CALL_C(void, 0x444d90, (int, int))(f, other); }
static int nm_net_send(void *d, void *p, int size, int to) { return CALL_T(int, 0x532940, (void *, void *, int, int))(d, p, size, to); }
static int bit_count(uint32_t v) {
    int n = 0;
    for (; v; v >>= 1) n += v & 1;
    return n;
}
static int humans(void) { return *byte(HUMANS); }
static int playing(void) { return *byte(HUMANS + 1); }

// The faction's names in the parse variables: its noun (0) and name (1), and with `leader` its leader's (2).
static void say_faction(int f, int leader) {
    *word(PLURAL) = 0;
    *word(GENDER) = mf(f, 0);
    parse_says(0, mfs(f, 0x4c), -1, -1);
    *word(GENDER) = mf(f, 0);
    *word(PLURAL) = 0;
    parse_says(1, mfs(f, 0x34), -1, -1);
    if (leader) {
        *word(GENDER) = mf(f, 0x2fc);
        *word(PLURAL) = mf(f, 0x300);
        parse_says(2, mfs(f, 0x2e4), -1, -1);
    }
}
// The player records (1 .. the daemon's count): faction byte, and the player's name (0x20 bytes before the record).
static int player_faction(void *d, int i) { return *((int8_t *)d + D_PLAYERS + i * PLAYER_SIZE + 4); }
static char *player_name(void *d, int i) { return (char *)d + D_PLAYERS + i * PLAYER_SIZE - 0x20; }
// The names of faction f's players in parse variable 3.
static void say_players(void *d, int f) {
    for (int i = 1; i <= *field(d, D_PLAYER_COUNT); i++)
        if (player_faction(d, i) == f) parse_says(3, player_name(d, i), -1, -1);
}

// ---- The frame ---------------------------------------------------------------------------------------------------

// The handler's state: the daemon, the packet, its size and sender, the sender's faction, and the Popup and mfile
// on the stack (the original's frame: the Popup at ebp-0x5510, the mfile at ebp-0x24).
struct nm {
    void *d;
    uint8_t *p;
    int size, from;
    int faction;
    int32_t w1, w3;  // the packet's words +4 and +0xc as they came in
    uint8_t *pop;
    uint8_t *file;
};
#define PW(m, off) (*(int32_t *)((m)->p + (off)))
#define PB(m, off) ((m)->p[off])
#define PH(m, off) (*(int16_t *)((m)->p + (off)))
#define TYPE(m) (*(uint16_t *)(m)->p)

// How a case ends: at the common end (0x538266), at the early way out (the Popup taken apart, nothing else), or
// with the unknown types' order (0x537f7a).
enum { END_TAIL, END_EARLY, END_ORDER };

static void pop_vtables(uint8_t *at, uint32_t a, uint32_t b, int second) {
    *(uint32_t *)at = game_va(a);
    *(uint32_t *)(at + second) = game_va(b);
}

// The early way out (0x534dcd and the copies before it): the mfile closed, the Popup's close, its scroll bar's
// close, the scroll bar's two buttons (one inline, one by destructor), the scroll bar's GraphicWin, the BasePop.
static void end_early(struct nm *m) {
    uint8_t *pop = m->pop;
    CALL_T(void, 0x6283e0, (void *))(m->file);
    pop_vtables(pop, 0x6695c8, 0x6695c0, 0x444);
    CALL_T(void, 0x404900, (void *))(pop);
    pop_vtables(pop + 0x3230, 0x669d58, 0x669d50, 0x444);
    CALL_T(void, 0x605370, (void *))(pop + 0x3230);
    pop_vtables(pop + 0x4828, 0x669754, 0x66974c, 0x444);
    CALL_T(void, 0x607da0, (void *))(pop + 0x4828);
    CALL_T(void, 0x607040, (void *))(pop + 0x4828);
    CALL_T(void, 0x406880, (void *))(pop + 0x3cdc);
    CALL_T(void, 0x5d4dd0, (void *))(pop + 0x3230);
    CALL_T(void, 0x4064d0, (void *))(pop);
}

// A virtual base's offset from an object whose first word points at its table of offsets.
static int vbase(uint8_t *o, int slot) { return ((int32_t *)*(uint32_t *)o)[slot]; }
static void put(uint8_t *at, uint32_t va) { *(uint32_t *)at = game_va(va); }
// An object's deleting destructor, through its virtual base: (*(o + vb))[0](o + vb, 1).
static void delete_through_vbase(uint8_t *o) {
    uint8_t *b = o + vbase(o, 1);
    ((void(THISCALL *)(void *, int))(*(void ***)b)[0])(b, 1);
}
// A list member taken apart inline (its class's destructor, then its base's): each node's item handed to the
// list's remove (slot 1) and deleted, the node deleted, then the head and count cleared.
static void list_drain(uint8_t *l) {
    uint8_t *head = *(uint8_t **)(l + 8);
    if (!head) return;
    int count = *(int32_t *)(l + 0x10);
    for (int i = 0; i < count; i++) {
        uint8_t *node = *(uint8_t **)(l + 8);
        *(uint32_t *)(l + 0xc) = *(uint32_t *)(node + 0xc);
        uint8_t *item = *(uint8_t **)(node + 8);
        ((void(THISCALL *)(void *, void *))(*(void ***)l)[1])(l, item);
        if (item) delete_through_vbase(item);
        node = *(uint8_t **)(l + 8);
        *(uint32_t *)(node + 8) = 0;
        node = *(uint8_t **)(l + 8);
        if (node) delete_through_vbase(node);
        count = *(int32_t *)(l + 0x10);
        *(uint32_t *)(l + 8) = *(uint32_t *)(l + 0xc);
    }
    *(uint32_t *)(l + 8) = 0;
    *(uint32_t *)(l + 0x10) = 0;
}
static void list_end(uint8_t *l) {
    put(l, 0x6698c4);
    put(l + 4 + vbase(l + 4, 1), 0x6698c0);
    list_drain(l);
    *(uint32_t *)(l + 0x14) = 0;
    put(l, 0x6693a4);
    put(l + 4 + vbase(l + 4, 1), 0x6693a0);
    list_drain(l);
    *(uint32_t *)(l + 0x14) = 0;
    put(l + 0x28, 0x6693ac);
    *word(0x9b3374) = *(int32_t *)(l + 0x2c);
}
static void button_end(uint8_t *b) {
    pop_vtables(b, 0x669754, 0x66974c, 0x444);
    CALL_T(void, 0x607da0, (void *))(b);
    CALL_T(void, 0x607040, (void *))(b);
}

// The common way out (0x53829a): the Popup's members taken apart inline, in its destructor's order.
static void end_main(struct nm *m) {
    uint8_t *pop = m->pop;
    CALL_T(void, 0x6283e0, (void *))(m->file);
    pop_vtables(pop, 0x6695c8, 0x6695c0, 0x444);
    CALL_T(void, 0x404900, (void *))(pop);
    pop_vtables(pop + 0x3230, 0x669d58, 0x669d50, 0x444);
    CALL_T(void, 0x605370, (void *))(pop + 0x3230);
    button_end(pop + 0x4828);
    button_end(pop + 0x3cdc);
    CALL_T(void, 0x5d4dd0, (void *))(pop + 0x3230);
    pop_vtables(pop, 0x6698d4, 0x6698cc, 0x444);
    CALL_T(void, 0x600f00, (void *))(pop);
    CALL_T(void, 0x5fa870, (void *))(pop + 0x3098);
    // The combined widget at 0x21d0, with its virtual bases.
    uint8_t *w = pop + 0x21d0;
    put(w + vbase(w, 1), 0x669be8);
    put(w + 0x444 + vbase(w, 1), 0x669be0);
    put(w + vbase(w, 2), 0x669bd4);
    *(int32_t *)(w - 4 + vbase(w, 1)) = vbase(w, 1) - 0x188;
    *(int32_t *)(w - 4 + vbase(w, 2)) = vbase(w, 2) - 0xba0;
    CALL_T(void, 0x612960, (void *))(w);
    CALL_T(void, 0x611a20, (void *))(pop + 0x22c8 + 0x8c);
    CALL_T(void, 0x610120, (void *))(pop + 0x2240 + 0x8c);
    CALL_T(void, 0x60e740, (void *))(pop + 0x2228 + 0x1c);
    uint8_t *r = pop + 0x2214;
    put(r + vbase(r, 1), 0x669a6c);
    put(r + vbase(r, 1) + 0x444, 0x669a64);
    put(r + vbase(r, 2), 0x669a58);
    *(int32_t *)(r + vbase(r, 1) - 4) = vbase(r, 1) - 0x18;
    *(int32_t *)(r + vbase(r, 2) - 4) = vbase(r, 2) - 0xa30;
    CALL_T(void, 0x60d1b0, (void *))(r);
    CALL_T(void, 0x609ec0, (void *))(pop + 0x2218);
    CALL_T(void, 0x608e10, (void *))(pop + 0x2d70);
    CALL_T(void, 0x5d4dd0, (void *))(pop + 0x2358);
    list_end(pop + 0x2180);
    list_end(pop + 0x2150);
    CALL_T(void, 0x5e3820, (void *))(pop + 0x2118);
    button_end(pop + 0x15a8);
    button_end(pop + 0xa5c);
    CALL_T(void, 0x5d45b0, (void *))(pop + 0xa28);
    CALL_T(void, 0x5d4dd0, (void *))(pop);
}

// ---- The cases ---------------------------------------------------------------------------------------------------

#define D(off) (*field(m->d, off))
// A notice (NetMsg) and the common end.
static int notice(uint32_t label, int delay, int unk) {
    CALL_T(void, 0x47a890, (void *, char *, int, int, char *))(game_at(NETMSG), text(label), delay, unk, NULL);
    return END_TAIL;
}
static void my_srand(int seed) { CALL_C(void, 0x538fb0, (int))(seed); }
static char *net_name(void *d, int id) { return CALL_T(char *, 0x631a20, (void *, int))(d, id); }
static int netid_of(void *d, int f) { return CALL_T(int, 0x4e2660, (void *, int))(d, f); }
static int slot_of(int id) { return CALL_T(int, 0x4e25e0, (void *, int))(game_at(DAEMON), id); }
static void *locks(void *d) { return (uint8_t *)d + 0x14a0; }
static uint8_t *veh_byte(int v, int off) { return byte(0x952828 + 0x34 * v + off); }
static int32_t *time_row(int i) { return word(0x94f1bc + 0x20 * *word(0x9a64e0) + 4 * i); }
static uint8_t byte_bit(int f) { return (uint8_t)(1u << (f & 31)); }
static uint32_t bit(int f) { return 1u << (f & 31); }

// The end of a unit action from another player: the deletion round taken from the packet unless a file is being
// sent, and on the acting player's own machine the action's wait released (or the deferred unlock sent).
static int action_finish(struct nm *m, uint32_t label) {
    if (D(0x1bc0)) {
        log_say(label, 0, 0, 0);
        D(0x1bc0) = 0;
        nm_message_data(0x2214, 0, 0, 0, 0, 0);
    } else {
        D(0x1bb0) = 0;
    }
    return END_TAIL;
}
static int action_end(struct nm *m) {
    if (!D(0x1b30)) D(D_ROUND) = m->w3;
    if (m->w1 != *word(PLAYER)) return END_TAIL;
    return action_finish(m, 0x68c570);
}

// The round of turn ends (0x1301, 0x2301/0x8301): with one human left to end the turn among more than two, the
// one still playing is named in a notice.
static int last_one(struct nm *m, uint32_t label, int draw) {
    if (bit_count((uint32_t)humans() & ~(uint32_t)D(0x1b68)) != 1 || bit_count((uint32_t)humans()) <= 2) {
        if (draw) multiwin_draw();
        return END_TAIL;
    }
    int i;
    for (i = 1; i < 8; i++)
        if ((bit(i) & (uint32_t)playing()) && (byte_bit(i) & humans()) && !(D(0x1b68) & bit(i))) break;
    if (i == 8) {
        if (draw) multiwin_draw();
        return END_TAIL;
    }
    say_faction(i, 1);
    say_players(m->d, i);
    netmsg_pop(label, 0x1388);
    if (draw) multiwin_draw();
    return END_TAIL;
}

// The file transfer's record r.
static uint8_t *xfer(int r) { return (uint8_t *)(uintptr_t)*word(XFER) + 0x11c * r; }
static void xfree(uint32_t addr) {
    if (*word(addr)) CALL_C(void, 0x644ef2, (void *))((void *)(uintptr_t)*word(addr));
}

static int case_files(struct nm *m) {
    switch (TYPE(m)) {
    case 0xf0d:
        CALL_T(void, 0x481fd0, (void *, void *))(game_at(CHATWIN), m->p);
        return END_TAIL;
    case 0xf0e:
        if (win_is_visible(CHATWIN)) CALL_T(void, 0x47c970, (void *, int))(game_at(CHATWIN), 1);
        return END_TAIL;
    case 0xf0f:
        if (!D(0x1b30)) return END_EARLY;
        *word(0x93f7a0) |= (int32_t)bit(PW(m, 4));
        return END_TAIL;
    case 0xf05:  // a file offered: the table made, the name kept
        if (D(0x1b30)) return END_EARLY;
        *word(0x68c11c) = -1;
        *word(0x93f79c) = 1;
        *word(0x93f7a4) = -1;
        *word(0x93f7ac) = 0;
        if (!*word(XFER)) *word(XFER) = (int32_t)(uintptr_t)CALL_C(void *, 0x5d4510, (int))(0x11c00);
        *byte(0x93ac88) = 0;
        strcat((char *)byte(0x93ac88), (char *)m->p + 0x18);
        return END_TAIL;
    case 0xf07: {  // the offer answered: wanted (0xf0a) or not (0xf0c)
        if (D(0x1b30)) return END_EARLY;
        *word(0x68c11c) = -1;
        int slot = slot_of(*word(0x93d4f0));
        if (*word(0x93f7a4) >= 0) {
            TYPE(m) = 0xf0a;
        } else {
            TYPE(m) = 0xf0c;
            if (*word(XFER)) {
                xfree(XFER);
                *word(XFER) = 0;
            }
        }
        PW(m, 4) = slot;
        nm_net_send(m->d, m->p, m->size, m->from);
        *word(0x93f79c) = PW(m, 8);
        return END_TAIL;
    }
    case 0xf0a:
    case 0xf0c:
        *((uint8_t *)m->d + 0x794 + PLAYER_SIZE * PW(m, 4)) = TYPE(m) == 0xf0a ? 1 : 2;
        return END_TAIL;
    case 0xf06: {  // a file described: asked for when ours differs
        if (D(0x1b30)) return END_EARLY;
        if ((uint8_t)CALL_C(int, 0x538fe0, (const char *))((char *)m->p + 0x18) == PB(m, 0x11)) return END_TAIL;
        ++*word(0x93f7ac);
        *word(0x93f7a4) = PB(m, 0x10);
        *word(0x93f7a8) = PW(m, 0xc);
        PW(m, 4) = slot_of(*word(0x93d4f0));
        TYPE(m) = 0xf08;
        nm_net_send(m->d, m->p, 0x14, m->from);
        xfer(PB(m, 0x10))[0x18] = 0;
        strcat((char *)xfer(PB(m, 0x10)) + 0x18, (char *)m->p + 0x18);
        *(int32_t *)(xfer(PB(m, 0x10)) + 0x14) = PW(m, 0x14);
        *(int32_t *)(xfer(PB(m, 0x10)) + 0xc) = PW(m, 0xc);
        CALL_T(void *, 0x628650, (void *, char *, int, int))(m->file, (char *)xfer(PB(m, 0x10)) + 0x18, 0, 0);
        CALL_T(void, 0x6287c0, (void *))(m->file);
        return END_TAIL;
    }
    case 0xf08:
        if (D(0x1b30)) *(uint32_t *)(xfer(PB(m, 0x10)) + 8) |= bit(PW(m, 4));
        return END_TAIL;
    case 0xf0b: {  // a block of a file: kept, and with the last one written
        if (D(0x1b30) || !*word(XFER)) return END_EARLY;
        int r = PW(m, 8), block = PW(m, 0xc), size = m->size;
        if (block == 0) {
            if (*word(0x93f7b0)) {
                xfree(0x93f7b0);
                *word(0x93f7b0) = 0;
            }
            *word(0x93f7b0) = (int32_t)(uintptr_t)CALL_C(void *, 0x5d4510, (int))(*(int32_t *)(xfer(r) + 0x14));
            *(int32_t *)(xfer(r) + 0xc) = (PW(m, 4) + 0x800) / 0x800;
        }
        memcpy((uint8_t *)(uintptr_t)*word(0x93f7b0) + (block << 11), m->p + 0x20, (size_t)(size - 0x20));
        if (PW(m, 0xc) == 0) {
            parse_says(0, (char *)xfer(PW(m, 8)) + 0x18, -1, -1);
            parse_num(0, *word(0x93f7ac));
            *word(0x6a721c) = 6;
            CALL_C(int, 0x5bf420, (void *, char *, int, int))((void *)(uintptr_t)*word(0x691b0c), text(0x68c730), 0x214200, 0);
            *word(0x6a721c) = 0;
            --*word(0x93f7ac);
        }
        uint8_t *rec = xfer(PW(m, 8));
        if (*(int32_t *)(rec + 0xc) == PW(m, 0xc) + 1) {
            int32_t length = *(int32_t *)(rec + 0x14);
            void *data = CALL_T(void *, 0x628650, (void *, char *, int, int))(m->file, (char *)rec + 0x18, length, 0);
            CALL_C(int, 0x634330, (void *, int32_t *, void *, int))(data, &length, (void *)(uintptr_t)*word(0x93f7b0),
                                                                  (PW(m, 0xc) << 11) + size);
            CALL_T(void, 0x6287c0, (void *))(m->file);
            xfree(0x93f7b0);
            *word(0x93f7b0) = 0;
        }
        if (PW(m, 8) != *word(0x93f7a4)) return END_TAIL;
        if (*(int32_t *)(xfer(PW(m, 8)) + 0xc) == PW(m, 0xc) + 1) {
            TYPE(m) = 0xf0c;
            PW(m, 4) = slot_of(*word(0x93d4f0));
            nm_net_send(m->d, m->p, 0x20, m->from);
            if (*word(XFER)) {
                xfree(XFER);
                *word(XFER) = 0;
            }
        }
        CALL_C(void, 0x6272f0, (void))();
        return END_TAIL;
    }
    }
    return END_ORDER;
}

// The lock answers' wait (0x1202..0x1204): the time since the first answer decides how long the next wait is.
static int lock_wait_time(void) {
    if (!*word(0x93f66c)) *word(0x93f66c) = (int32_t)now();
    uint32_t t = now();
    *word(0x93f668) = (t - (uint32_t)*word(0x93f66c)) > 0x1388 ? 0x1388 : 0x3e8;
    return END_TAIL;
}

// Locks, synchs, the turn's ends and the trade window's talks.
static int case_talk(struct nm *m) {
    int f = m->faction;
    switch (TYPE(m)) {
    case 0x1201:
        log_say(0x68c790, 0, 0, 0);
        D(0x1b70) = 1;
        *word(0x93f668) = 0;
        *word(0x93f66c) = 0;
        return END_TAIL;
    case 0x1202:
        log_say(0x68c7c4, 0, 0, 0);
        D(0x1b70) = 2;
        return lock_wait_time();
    case 0x1203:
        log_say(0x68c7e0, 0, 0, 0);
        D(0x1b70) = 3;
        return lock_wait_time();
    case 0x1204:
        log_say(0x68c800, 0, 0, 0);
        D(0x1b70) = 4;
        return lock_wait_time();
    case 0x1205:
        log_say(0x68c820, 0, 0, 0);
        D(0x1588) = 1;
        return END_TAIL;
    case 0x1206:
        log_say(0x68c840, D(0x1bc0), 0, 0);
        if (!D(0x1bc0)) {
            D(0x1bb0) = 0;
            return END_TAIL;
        }
        return action_finish(m, 0x68c858);
    case 0x1207:
        log_say(0x68c9fc, 0, 0, 0);
        D(0x1b70) = 1;
        return END_TAIL;
    case 0x1208:
        log_say(0x68c9e0, 0, 0, 0);
        D(0x1b70) = 2;
        return END_TAIL;
    case 0x1240:
        if (PW(m, 0x10)) {
            D(0x1ba4) = 1;
            log_say(0x68cfd8, 0, 0, 0);
        } else {
            D(0x1ba4) = 2;
            log_say(0x68cff8, 0, 0, 0);
        }
        return END_TAIL;
    case 0x1303:  // a player's turn done, seen by another
        log_say(0x68cb18, PW(m, 0x10), PW(m, 0x14), PW(m, 0x18));
        if (*word(NET_HOST)) return END_TAIL;
        D(0x1b6c) |= (int32_t)bit(PW(m, 0x10));
        multiwin_draw();
        return END_TAIL;
    case 0x1302:
        log_say(0x68cc48, 0, 0, 0);
        if ((*byte(0x9a64c0) & 2) && *word(0x93e8ec) != 0xff) {
            uint32_t mask = (uint32_t)*word(0x93e8ec), b = bit(*word(PLAYER));
            if (((b & mask) || *word(NET_HOST)) && PW(m, 0x10) == *word(TURN)) {
                *word(0x93e8ec) = (int32_t)(mask & ~b);
                *word(0x93e8f8) &= (int32_t)~b;
                *word(0x9a64c0) &= ~2;
            }
        }
        multiwin_draw();
        return END_TAIL;
    case 0x1301:
        log_say(0x68ca74, PW(m, 0x10), PW(m, 0x14), PW(m, 0x18));
        if (*byte(NET_FLAGS) & 0x10) return END_TAIL;
        if (*word(NET_HOST)) return END_TAIL;
        if (PW(m, 0x18) == *word(TURN)) {
            if (!PW(m, 0x14)) {
                D(0x1b68) &= (int32_t)~bit(PW(m, 0x10));
            } else {
                D(0x1b68) |= (int32_t)bit(PW(m, 0x10));
                return last_one(m, 0x68ca8c, 1);
            }
        }
        multiwin_draw();
        return END_TAIL;
    case 0x2210: {  // a lock asked for
        log_say(0x68c86c, f, PW(m, 0x10), PW(m, 0x14));
        uint32_t refuse = 0;
        if ((*word(0x93f674) || *word(0x93a954)) && f != *word(PLAYER)) refuse = 0x68c880;
        else if (*word(0x93a938)) refuse = 0x68c8a4;
        if (refuse) {
            log_say(refuse, 0, 0, 0);
            nm_message_data(0x1203, f, 0, 0, 0, 0);
            return END_TAIL;
        }
        if (CALL_T(int, 0x590300, (void *, int, int, int, int, int, int, int))(locks(m->d), f, PW(m, 0x18), PW(m, 0x10),
                                                                             PW(m, 0x14), PW(m, 0x24), PW(m, 0x1c),
                                                                             PW(m, 0x20))) {
            log_say(0x68c8c8, 0, 0, 0);
            nm_message_data(0x1202 + (D(0x1580) != 0), f, 0, 0, 0, 0);
            return END_TAIL;
        }
        log_say(0x68c8e0, 0, 0, 0);
        if ((PB(m, 0x18) & 2) && CALL_T(int, 0x590240, (void *, int))(locks(m->d), f)) {
            nm_message_data(0x2216, f, 0, 0, 0, 0);
            return END_TAIL;
        }
        nm_message_data(0x1201, f, 0, 0, 0, 0);
        return END_TAIL;
    }
    case 0x2211:  // the global lock asked for
        log_say(0x68c8f4, f, 0, 0);
        if (CALL_T(int, 0x5902c0, (void *, int))(locks(m->d), f)) {
            nm_message_data(0x1202 + (D(0x1580) != 0), f, 0, 0, 0, 0);
        } else {
            nm_message_data(0x1201, f, 0, 0, 0, 0);
            CALL_T(void, 0x5901d0, (void *))(locks(m->d));
        }
        return END_TAIL;
    case 0x2212:
        log_say(0x68c910, f, 0, 0);
        CALL_T(void, 0x590170, (void *, int))(locks(m->d), f);
        return END_TAIL;
    case 0x2213: {  // a deletion round or a lock acknowledged
        int g = PW(m, 0x10);
        log_say(0x68c930, f, g, 0);
        CALL_T(int, 0x4e26b0, (void *, int))(m->d, g);
        int round = PW(m, 0xc), i;
        uint8_t *e = (uint8_t *)m->d + 0x158c;
        for (i = 0; i < 24; i++, e += 0x3c)
            if ((uint8_t)(humans() & *e) != (uint8_t)humans() && *(int32_t *)(e + 4) == round) break;
        if (i < 24) {
            *e |= byte_bit(f);
            if ((uint8_t)(humans() & *e) == (uint8_t)humans()) *e = 0xff;
        }
        uint8_t *l = (uint8_t *)m->d + 0x14a0 + 0x1c * g;
        if (!CALL_T(int, 0x58ffa0, (void *))(l)) return END_TAIL;
        if (*l & 1) return END_TAIL;
        *l |= byte_bit(f);
        if ((uint8_t)(*l & humans()) != (uint8_t)humans()) return END_TAIL;
        log_say(0x68c94c, g, 0, 0);
        nm_message_data(0x1206, g, 0, 0, 0, 0);
        *l |= 1;
        return END_TAIL;
    }
    case 0x2214:
        log_say(0x68c964, f, 0, 0);
        *((uint8_t *)m->d + 0x14a0 + 0x1c * f) = 0;
        return END_TAIL;
    case 0x2215:  // a second lock square asked for
        if (*word(0x93f674) || *word(0x93a954)) {
            log_say(0x68c978, 0, 0, 0);
            nm_message_data(0x1208, f, 0, 0, 0, 0);
            return END_TAIL;
        }
        log_say(0x68c99c, f, PW(m, 0x10), PW(m, 0x14));
        if (CALL_T(int, 0x590470, (void *, int, int, int, int))(locks(m->d), f, PW(m, 0x18), PW(m, 0x10), PW(m, 0x14))) {
            log_say(0x68c9b4, 0, 0, 0);
            nm_message_data(0x1208, f, 0, 0, 0, 0);
        } else {
            log_say(0x68c9cc, 0, 0, 0);
            nm_message_data(0x1207, f, 0, 0, 0, 0);
        }
        return END_TAIL;
    case 0x2216:
        log_say(0x68c7a8, 0, 0, 0);
        D(0x1b70) = 1;
        *word(0x93f668) = 0;
        *word(0x93f66c) = 0;
        D(0x1588) = 1;
        return END_TAIL;
    case 0x2303: {  // a player's turn ended
        if (PW(m, 0x10) != *word(0x93a93c)) log_say(0x68cab0, PW(m, 0x10), *word(0x93a93c), 0);
        else if (PW(m, 0x14) != *word(TURN)) log_say(0x68cadc, PW(m, 0x14), *word(TURN), 0);
        uint32_t b = bit(f);
        D(0x1b6c) |= (int32_t)b;
        if (!(D(0x1b60) & b)) {
            D(0x1b60) |= (int32_t)b;
            for (int i = 1; i <= D(D_PLAYER_COUNT); i++) {
                int fa = player_faction(m->d, i);
                if (fa != *word(PLAYER)) nm_message_data(0x1303, fa, f, 1, *word(TURN), 0);
            }
            multiwin_draw();
        }
        log_say(0x68cafc, f, PW(m, 0x10), D(0x1b60));
        return END_TAIL;
    }
    case 0x2302: {
        log_say(0x68cc24, f, 0, 0);
        uint32_t mask = (uint32_t)*word(0x93e8ec), b = bit(f);
        if (mask != 0xff && (b & mask) && PW(m, 0x10) == *word(TURN)) {
            *word(0x93e8ec) = (int32_t)(mask & ~b);
            nm_message_data(0x1302, f, *word(TURN), 0, 0, 0);
            for (int i = 1; i <= D(D_PLAYER_COUNT); i++) {
                int fa = player_faction(m->d, i);
                if (fa != f && fa != *word(PLAYER)) nm_message_data(0x1301, fa, f, 0, *word(TURN), 0);
            }
        }
        multiwin_draw();
        return END_TAIL;
    }
    case 0x2308:
        log_say(0x68cc08, f, 0, 0);
        *word(0x93f670) = 1;
        return END_TAIL;
    case 0x2301:
    case 0x8301: {  // a player's turn over (or the player gone)
        uint32_t b = bit(f);
        D(0x1b5c) |= (int32_t)b;
        D(0x1b68) |= (int32_t)b;
        if (!(*byte(NET_FLAGS) & 0x10))
            for (int i = 1; i <= D(D_PLAYER_COUNT); i++) {
                int fa = player_faction(m->d, i);
                if (fa != *word(PLAYER)) nm_message_data(0x1301, fa, f, 1, *word(TURN), 0);
            }
        multiwin_draw();
        log_say(0x68ca50, f, D(0x1b5c), 0);
        if (!(*byte(NET_FLAGS) & 0x10)) return last_one(m, 0x68ca68, 0);
        if (!*word(NET_HOST)) return END_TAIL;
        for (int i = *word(NET_PLAYER) + 1; i < 8; i++)
            if ((bit(i) & (uint32_t)playing()) && (*byte(HUMANS) & (uint8_t)bit(i))) {
                nm_message_data(0x4309, 0, i, 0, 0, 0);
                return END_TAIL;
            }
        *word(ROUND_OVER) = 1;
        return END_TAIL;
    }
    }
    return -1;
}

// The trade window's talks between two players (0x15xx).
static void busy(int f, int a) { nm_message_data(0x1504, f, a, 0, 0, 0); }
static int case_trade(struct nm *m) {
    int f1 = PW(m, 4);
    switch (TYPE(m)) {
    case 0x1501: {  // talks asked for: refused, busy, or the player asked
        log_say(0x68d224, f1, 0, 0);
        uint32_t mask = bit(f1);
        if ((uint32_t)*word(0x7fff74) & mask) {
            nm_message_data(0x1503, f1, 0, 0, 0, 0);
            return END_TAIL;
        }
        if (D(0x1bac)) {
            busy(f1, 0);
            return END_TAIL;
        }
        if (*word(0x7492cc)) {
            if (f1 == *word(0x73b790) && !win_is_visible(DIPLOWIN)) {
                nm_message_data(0x1502, f1, 0, 0, 0, 0);
                *word(0x7492cc) = 1;
                diplo_open(*word(PLAYER), f1);
                return END_TAIL;
            }
            if (*word(0x7492cc)) {
                busy(f1, 0);
                return END_TAIL;
            }
        }
        if (*word(0x93fab4)) {
            busy(f1, 0);
            return END_TAIL;
        }
        if (*word(0x93fac4)) {
            busy(f1, 1);
            return END_TAIL;
        }
        for (;;) {
            say_faction(f1, 1);
            parse_num(0, CALL_C(int, 0x625810, (int, int))(0, 10) + 1);
            parse_says(3, CALL_C(char *, 0x58fc50, (int, int))(f1, 0), -1, -1);
            CALL_T(int, 0x406380, (void *, void *, char *, int, int, int, int))(m->pop, game_at(0x9b8aa8), text(0x68d238),
                                                                              -1, 0, 0, 0);
            int32_t picture = *word(0x6846d8 + 4 * f1);
            *(int32_t *)(m->pop + 0x2144) = *(int32_t *)(m->pop + 0x2274) ? 0 : picture;
            CALL_T(void, 0x6108e0, (void *, int, int, int))(m->pop + 0x2240, picture, 0, 0);
            int r = CALL_T(int, 0x602600, (void *, int, uint32_t))(m->pop, 0, game_va(0x539920));
            if (*word(0x9a64c0) & 0x800) {
                nm_message_data(0x1503, f1, r == 2, 0, 0, 0);
                return END_TAIL;
            }
            if (r == 0) {
                nm_message_data(0x1502, f1, 0, 0, 0, 0);
                *word(0x7492cc) = 1;
                diplo_open(*word(PLAYER), f1);
                return END_TAIL;
            }
            if (r != 4) {
                if (r == 3) *word(0x7fff74) |= (int32_t)mask;
                nm_message_data(0x1503, f1, r == 2, 0, 0, 0);
                return END_TAIL;
            }
            CALL_C(void, 0x4acbd0, (int))(f1);
        }
    }
    case 0x1502:  // talks accepted
        log_say(0x68d264, f1, 0, 0);
        if (*word(0x7492cc) && f1 != *word(0x73b790)) {
            nm_message_data(0x1505, f1, 0, 0, 0, 0);
            return END_TAIL;
        }
        if (win_is_visible(DIPLOWIN)) return END_TAIL;
        nm_message_data(0x2441, 0, *word(PLAYER), f1, 8, 0);
        diplo_open(*word(PLAYER), f1);
        return END_TAIL;
    case 0x1503:  // talks refused
    case 0x1504:  // the other side busy
        *word(0x7492cc) = 0;
        log_say(TYPE(m) == 0x1503 ? 0x68d280 : 0x68d2b4, f1, 0, 0);
        say_faction(f1, 0);
        if (PW(m, 0x10) == 0) return notice(TYPE(m) == 0x1503 ? 0x68d298 : 0x68d2c8, 0x1388, 0);
        if (PW(m, 0x10) == 1) return notice(TYPE(m) == 0x1503 ? 0x68d2a4 : 0x68d2d4, 0x1388, 0);
        return END_TAIL;
    case 0x1505:  // the talks ended by the other side
        log_say(0x68d244, f1, 0, 0);
        if (!*word(0x7492cc)) return END_TAIL;
        CALL_T(void, 0x5ee280, (void *))(game_at(DIPLOWIN));
        {
            int v = *word(0x9bc054);
            *word(0x7492cc) = 0;
            if (v) return END_TAIL;
        }
        say_faction(PW(m, 4), 0);
        return notice(0x68d258, 0x1388, 0);
    case 0x1506:
        log_say(0x68d2e0, f1, PW(m, 0x10), PW(m, 0x14));
        CALL_T(void, 0x441490, (void *, int, int, int))(game_at(DIPLOWIN), 1, PW(m, 0x10), PW(m, 0x14));
        diplowin_redraw();
        return END_TAIL;
    case 0x1507:
        log_say(0x68d2f4, f1, PW(m, 0x10), 0);
        CALL_T(void, 0x4413f0, (void *, int, int))(game_at(DIPLOWIN), 1, PW(m, 0x10));
        diplowin_redraw();
        return END_TAIL;
    case 0x1508:
        log_say(0x68d308, f1, 0, 0);
        *word(0x73b6f8) = 0;
        diplowin_redraw();
        return END_TAIL;
    case 0x1509:
        log_say(0x68d320, f1, PW(m, 0x10), 0);
        *word(0x73b700) = PW(m, 0x10);
        CALL_T(void, 0x4426f0, (void *))(game_at(DIPLOWIN));
        diplowin_redraw();
        return END_TAIL;
    case 0x150a: {
        log_say(0x68d338, f1, 0, 0);
        int a = *word(0x73b6fc), c = *word(0x73b700);
        if (a == 1 && c == 1) nm_message_data(0x150b, PW(m, 4), 0, 0, 0, 0);
        else nm_message_data(0x150c, PW(m, 4), a, c, 0, 0);
        return END_TAIL;
    }
    case 0x150b:
        log_say(0x68d360, f1, 0, 0);
        CALL_T(void, 0x442740, (void *))(game_at(DIPLOWIN));
        return END_TAIL;
    case 0x150c:
        log_say(0x68d34c, f1, 0, 0);
        *word(0x73b6fc) = PW(m, 0x14);
        *word(0x73b700) = PW(m, 0x10);
        diplowin_redraw();
        return END_TAIL;
    case 0x150d:
        log_say(0x68d374, f1, 0, 0);
        CALL_T(void, 0x4429c0, (void *))(game_at(DIPLOWIN));
        return END_TAIL;
    case 0x150e:
        log_say(0x68d388, f1, 0, 0);
        return END_TAIL;
    case 0x150f:
        log_say(0x68d3a4, f1, 0, 0);
        say_faction(PW(m, 4), 1);
        return notice(0x68d3c0, 0x1388, 0);
    }
    return -1;
}

// The turn's start and the host's orders (0x11xx, 0x43xx).
static int case_turn(struct nm *m) {
    int f = m->faction;
    switch (TYPE(m)) {
    case 0x1101:
    case 0x4101: {  // a synch asked for: made, and while it was the first one outstanding, every message handled
        int32_t old = D(0x1bbc);
        D(0x1bbc) = (int32_t)((uint32_t)old | bit(PW(m, 4)));
        int code = (int)(((uint32_t)PW(m, 0x1c) & 0xffff0000u) | *(uint16_t *)(m->p + 0x10));
        CALL_T(int, 0x532e00, (void *, int, int, int, int, void *, int, int))(m->d, code, PW(m, 0x14), PW(m, 0x18),
                                                                            PW(m, 0x1c), m->p, 0, 0x2101);
        if (old) return END_TAIL;
        while (D(0x1bbc)) {
            void *in = CALL_T(void *, 0x630a00, (void *, int *, int *))(game_at(DAEMON), &m->from, &m->size);
            if (in) CALL_T(void, 0x534400, (void *, void *, int, int))(m->d, in, m->size, m->from);
        }
        if (PW(m, 4) == *word(PLAYER)) D(0x1bb8) = 0;
        return END_TAIL;
    }
    case 0x4301:  // the turn starts
        my_srand(PW(m, 8));
        D(0x1b68) = 0xff;
        D(0x1b5c) = 0xff;
        multiwin_draw();
        log_say(0x68ca98, *word(TURN), D(0x1b5c), 0);
        *word(0x93f668) = 0;
        *word(0x93f66c) = 0;
        if (*byte(NET_FLAGS) & 0x10) {
            *word(0x9a64c0) |= 0x800;
            *word(ROUND_OVER) = 1;
        }
        return END_TAIL;
    case 0x4303:  // the next turn
        log_say(0x68cb34, PW(m, 0x10), PW(m, 0x14), 0);
        if (PW(m, 0x10) != *word(0x93a93c)) log_say(0x68cb50, PW(m, 0x10), *word(0x93a93c), 0);
        else if (PW(m, 0x14) != *word(TURN)) log_say(0x68cb78, PW(m, 0x14), *word(TURN), 0);
        my_srand(PW(m, 8));
        D(0x1b6c) = 0xff;
        D(0x1b60) = 0xff;
        multiwin_draw();
        *word(0x93f668) = 0;
        *word(0x93f66c) = 0;
        return END_TAIL;
    case 0x4309: {  // a hotseat/e-mail game's turn handed to a player
        log_say(0x68ca18, PW(m, 0x10), 0, 0);
        int who = PW(m, 0x10);
        *word(NET_PLAYER) = who;
        if (who == *word(PLAYER)) {
            *word(0x93a954) = 0;
            say_faction(*word(NET_PLAYER), 1);
            parse_says(3, net_name(m->d, netid_of(m->d, *word(NET_PLAYER))), -1, -1);
            char year[0x190];
            year[0] = 0;
            CALL_C(void, 0x5c89b0, (char *))(year);
            parse_says(4, year, -1, -1);
            CALL_C(int, 0x5bf310, (char *, uint32_t))(text(0x68ca38), game_va(0x5398e0));
            return END_TAIL;
        }
        say_faction(*word(NET_PLAYER), 1);
        parse_says(3, net_name(m->d, netid_of(m->d, *word(NET_PLAYER))), -1, -1);
        return notice(0x68ca44, 0x1388, 0);
    }
    case 0x4304:
        log_say(0x68cba0, f, 0, 0);
        D(0x1b64) = 1;
        return END_TAIL;
    case 0x4305:
        log_say(0x68cbbc, f, PW(m, 0x10), 0);
        if (*word(0x93e968) <= PW(m, 0x10)) *word(0x93e968) = PW(m, 0x10);
        return END_TAIL;
    case 0x4306: {  // a time bonus used
        log_say(0x68cbd4, PW(m, 4), PW(m, 0x10), 0);
        int g = PW(m, 4);
        if (*word(0x93a938)) return END_TAIL;
        int32_t *left = word(0x96ea34 + 0x20cc * g);
        if (*left <= 0) return END_TAIL;
        --*left;
        int32_t ms = *time_row(4) * 1000;
        *word(0x93a960) += ms;
        *word(0x9a64e4) += ms;
        CALL_T(void, 0x5d5a70, (void *))(game_at(MULTIWIN));
        parse_says(0, net_name(m->d, m->from), -1, -1);
        parse_num(0, *time_row(4));
        return notice(g == *word(PLAYER) ? 0x68cbf0 : 0x68cbfc, 0x1388, 0);
    }
    case 0x4307:
        for (int i = 0; i < 0x15; i++) *word(0x93a510 + 4 * (PW(m, 4) * 0x15 + i)) = PW(m, 0x10 + 4 * i);
        return END_TAIL;
    }
    return -1;
}

// Another player's unit actions, carried out here (0x44xx).
static int case_action(struct nm *m) {
    switch (TYPE(m)) {
    case 0x4401:  // a unit moved
        log_say(0x68cc68, PW(m, 4), PW(m, 0x10), PW(m, 0x14));
        my_srand(PW(m, 8));
        if (*veh_byte(PW(m, 0x10), 0xe) != PW(m, 4)) {
            if (*word(NET_HOST)) {
                *word(0x93f670) = 1;
                goto moved;
            }
            nm_message_data(0x2308, 0, 0, 0, 0, 0);
        }
        CALL_C(int, 0x5947c0, (int, int, int))(PW(m, 0x10), PW(m, 0x14), 2);
    moved:
        log_say(0x68cc80, m->w1, 0, 0);
        return action_end(m);
    case 0x4402:  // a battle
        log_say(0x68cc98, PW(m, 4), PW(m, 0x10), PW(m, 0x14));
        my_srand(PW(m, 8));
        *word(0x93e904) = 2;
        CALL_C(int, 0x506a60, (int, int, int, int, int))(PW(m, 0x10), PW(m, 0x14), 1, 1, 0);
        log_say(0x68ccac, m->w1, 0, 0);
        return action_end(m);
    case 0x4403:  // an air drop
        my_srand(PW(m, 8));
        CALL_C(int, 0x4cc360, (int, int, int, int))(PW(m, 0x10), PW(m, 0x14), PW(m, 0x18), 2);
        log_say(0x68ccc0, m->w1, 0, 0);
        return action_end(m);
    case 0x4404:
        log_say(0x68cd08, PW(m, 4), PW(m, 0x10), *(int8_t *)veh_byte(PW(m, 0x10), 0x11));
        my_srand(PW(m, 8));
        CALL_C(int, 0x4cf740, (int))(PW(m, 0x10));
        return action_end(m);
    case 0x4405:  // terraforming
        log_say(0x68cd1c, PW(m, 4), PW(m, 0x10), PW(m, 0x14));
        my_srand(PW(m, 8));
        CALL_C(int, 0x4c9b00, (int, int, int))(PW(m, 0x10), PW(m, 0x14) - 4, 1);
        *veh_byte(PW(m, 0x10), 0x11) = PB(m, 0x18);
        return action_end(m);
    case 0x4406:
        log_say(0x68cd3c, PW(m, 4), PW(m, 0x10), PW(m, 0x14));
        my_srand(PW(m, 8));
        CALL_C(int, 0x4caa50, (int, int, int, int))(PW(m, 0x10), PW(m, 0x14), -1, -1);
        return action_end(m);
    case 0x4413:
        log_say(0x68cd5c, PW(m, 0x10), PW(m, 0x14), PW(m, 0x18));
        my_srand(PW(m, 8));
        CALL_C(int, 0x4caa50, (int, int, int, int))(PW(m, 0x10), 0, PW(m, 0x14), PW(m, 0x18));
        return action_end(m);
    case 0x4407:
        log_say(0x68cd7c, PW(m, 4), PW(m, 0x10), 0);
        my_srand(PW(m, 8));
        if (PW(m, 0x14)) CALL_C(int, 0x4cd2f0, (int))(PW(m, 0x10));
        else CALL_C(int, 0x5c0b00, (int))(PW(m, 0x10));
        return action_end(m);
    case 0x4416:
        log_say(0x68cd94, PW(m, 4), PW(m, 0x10), PW(m, 0x14));
        my_srand(PW(m, 8));
        CALL_C(int, 0x4cede0, (int, int))(PW(m, 0x10), PW(m, 0x14));
        return action_end(m);
    case 0x4408:  // a base founded
        CALL_C(void, 0x626250, (char *, char *, int, int, int))(text(0x68cdac), (char *)m->p + 0x14, PW(m, 4), PW(m, 0x10), 0);
        my_srand(PW(m, 8));
        CALL_C(int, 0x4c96e0, (int, char *))(PW(m, 0x10), (char *)m->p + 0x14);
        return action_end(m);
    case 0x4409:
        log_say(0x68cdc4, PW(m, 4), PW(m, 0x10), PW(m, 0x14));
        my_srand(PW(m, 8));
        CALL_C(int, 0x4cd4e0, (int, int))(PW(m, 0x10), PW(m, 0x14));
        log_say(0x68cdd8, 0, 0, 0);
        return action_end(m);
    case 0x4410:
        log_say(0x68cdec, PW(m, 4), PW(m, 0x10), PW(m, 0x14));
        CALL_C(int, 0x4cf380, (int, int))(PW(m, 0x10), PW(m, 0x14));
        log_say(0x68ce00, 0, 0, 0);
        return action_end(m);
    case 0x4411:
        log_say(0x68ce14, PW(m, 4), PW(m, 0x10), PW(m, 0x14));
        my_srand(PW(m, 8));
        CALL_C(int, 0x4efb50, (int, int, int))(PW(m, 0x10), PW(m, 0x14), PW(m, 0x18));
        return END_TAIL;
    case 0x4415:
        log_say(0x68ce30, PW(m, 4), PW(m, 0x10), PW(m, 0x14));
        my_srand(PW(m, 8));
        CALL_C(int, 0x57f1d0, (int, int))(PW(m, 0x10), PW(m, 0x14));
        return action_end(m);
    case 0x4412:
        log_say(0x68ce4c, PW(m, 0x10), PW(m, 0x14), PW(m, 0x18));
        log_say(0x68ce6c, PW(m, 0x1c), 0, 0);
        my_srand(PW(m, 8));
        CALL_C(int, 0x4cf480, (int, int, int, int))(PW(m, 0x10), PW(m, 0x14), PW(m, 0x18), PW(m, 0x1c));
        log_say(0x68ce9c, 0, 0, 0);
        return action_end(m);
    case 0x4414:
        log_say(0x68cebc, PW(m, 0x10), 0, 0);
        my_srand(PW(m, 8));
        CALL_C(int, 0x4ca7f0, (int))(PW(m, 0x10));
        log_say(0x68ced8, 0, 0, 0);
        return action_end(m);
    case 0x4417:
    case 0x4418:
        my_srand(PW(m, 8));
        CALL_C(int, TYPE(m) == 0x4417 ? 0x4ce210 : 0x4ce790, (int, int, int))(PW(m, 0x10), PW(m, 0x14), PW(m, 0x18));
        log_say(TYPE(m) == 0x4417 ? 0x68ccd8 : 0x68ccf0, m->w1, 0, 0);
        return action_end(m);
    case 0x4440:  // a double cross (the packet's own words read afresh)
        log_say(0x68d030, PW(m, 0x10), PW(m, 0x14), PW(m, 0x18));
        my_srand(PW(m, 8));
        CALL_C(int, 0x50bcc0, (int, int, int))(PW(m, 0x10), PW(m, 0x14), PW(m, 0x18));
        if (!D(0x1b30)) D(D_ROUND) = PW(m, 0xc);
        if (PW(m, 4) != *word(PLAYER)) return END_TAIL;
        return action_finish(m, 0x68c570);
    }
    return -1;
}

// Diplomacy carried out here (0x444x), the Council (0x46xx), the hang-ups (0x4b00, 0x4cxx), the projects (0x4d00).
static void say_leader(int slot, int f) {
    *word(GENDER) = mf(f, 0x2fc);
    *word(PLURAL) = mf(f, 0x300);
    parse_says(slot, mfs(f, 0x2e4), -1, -1);
}
static int case_diplo(struct nm *m) {
    int a = PW(m, 0x10), b = PW(m, 0x14), c = PW(m, 0x18), d4 = PW(m, 0x1c);
    void (*hex)(char *, int, int, int) = (void (*)(char *, int, int, int))game_at(0x6263f0);
    switch (TYPE(m)) {
    case 0x4441: {  // a treaty made
        hex(text(0x68d04c), a, b, c);
        CALL_C(int, 0x55b870, (int, int, int))(a, b, c);
        if (PW(m, 0x10) == *word(PLAYER) || PW(m, 0x14) == *word(PLAYER)) return END_TAIL;
        if (!CALL_C(int, 0x55bc00, (int))(PW(m, 0x10)) && !CALL_C(int, 0x55bc00, (int))(PW(m, 0x14)) &&
            !(*byte(0x9a64c0) & 0x80))
            return END_TAIL;
        say_leader(0, PW(m, 0x10));
        *word(PLURAL) = mf(PW(m, 0x14), 0x300);
        *word(GENDER) = mf(PW(m, 0x14), 0x2fc);
        parse_says(1, mfs(PW(m, 0x14), 0x2e4), -1, -1);
        parse_says(2, CALL_C(char *, 0x58fb00, (int, int))(PW(m, 0x10), PW(m, 0x14)), -1, -1);
        int t = PW(m, 0x18);
        if (t & 1) return notice(0x68d060, 0, 0);
        if (t & 2) return notice(0x68d070, 0, 0);
        if ((t & 4) && (!(t & 0x10000) || (*byte(0x96c9f8 + 4 * (PW(m, 0x10) * 0x833 + PW(m, 0x14))) & 0x10)))
            return notice(0x68d07c, 0, 0);
        if (t & 0x10) return notice(0x68d088, 0, 0);
        return END_TAIL;
    }
    case 0x4442:
        hex(text(0x68d094), a, b, c);
        CALL_C(int, 0x55b760, (int, int, int))(a, b, c);
        return END_TAIL;
    case 0x4443:
        hex(text(0x68d0a8), a, b, c);
        CALL_C(int, 0x55bb30, (int, int, int, int))(a, b, c, d4);
        return END_TAIL;
    case 0x4444:
        hex(text(0x68d0bc), a, b, c);
        CALL_C(int, 0x55ba80, (int, int, int))(a, b, c);
        return END_TAIL;
    case 0x4445:
        hex(text(0x68d0d0), a, b, c);
        CALL_C(int, 0x55b820, (int, int, int))(a, b, c);
        return END_TAIL;
    case 0x4446:
        hex(text(0x68d0e4), a, b, c);
        CALL_C(int, 0x55bba0, (int, int, int, int))(a, b, c, d4);
        return END_TAIL;
    case 0x4447:  // energy moved
        log_say(0x68d0f8, a, b, c);
        if (a) *word(0x96cc00 + 0x20cc * a) += b;
        if (c) *word(0x96cc00 + 0x20cc * c) += d4;
        return END_TAIL;
    case 0x444e:  // a loan
        log_say(0x68d108, a, b, c);
        *word(0x96caa4 + 4 * (a * 0x833 + b)) = c;
        *word(0x96cac4 + 4 * (PW(m, 0x10) * 0x833 + PW(m, 0x14))) = PW(m, 0x1c);
        return END_TAIL;
    case 0x4448:
        log_say(0x68d118, a, b, 0);
        CALL_C(int, 0x543a20, (int, int))(a, b);
        return END_TAIL;
    case 0x4449:
        log_say(0x68d12c, a, b, 0);
        my_srand(PW(m, 8));
        CALL_C(int, 0x54cf40, (int, int))(PW(m, 0x10), PW(m, 0x14));
        return END_TAIL;
    case 0x444a:
        log_say(0x68d140, a, b, 0);
        my_srand(PW(m, 8));
        CALL_C(int, 0x548f80, (int, int))(PW(m, 0x10), PW(m, 0x14));
        return END_TAIL;
    case 0x444b:
    case 0x444c:  // a tech given (0x444c: and the player told)
        log_say(0x68d154, a, b, c);
        my_srand(PW(m, 8));
        CALL_C(int, 0x5bb000, (int, int, int, int))(PW(m, 0x10), PW(m, 0x14), PW(m, 0x18), 0);
        if (TYPE(m) != 0x444c || *word(PLAYER) != PW(m, 0x18)) return END_TAIL;
        say_leader(0, PW(m, 0x10));
        *byte(0x9b86a0) = 0;
        CALL_C(void, 0x5b9c40, (char *, int, int))((char *)byte(0x9b86a0), PW(m, 0x14), 0);
        parse_says(1, (char *)byte(0x9b86a0), -1, -1);
        return notice(0x68d168, 0, 0);
    case 0x444d:
        log_say(0x68d174, a, b, 0);
        my_srand(PW(m, 8));
        CALL_C(int, 0x53c650, (int, int))(PW(m, 0x10), PW(m, 0x14));
        return END_TAIL;
    case 0x444f:  // a faction's leader dead
        log_say(0x68d188, a, b, c);
        if (PW(m, 0x10) == *word(PLAYER)) return END_TAIL;
        say_faction(PW(m, 0x10), 1);
        parse_says(3, mfs(PW(m, 0x10), 0x304), -1, -1);
        parse_num(0, CALL_C(int, 0x5c89a0, (int))(PW(m, 0x14)));
        CALL_C(int, 0x48c0a0, (void *, char *, int, char *, int))((void *)(uintptr_t)*word(0x691b0c), text(0x68d1ac), 0,
                                                                  text(0x68d19c), 0);
        return END_TAIL;
    case 0x4600:
        log_say(0x68d1bc, a, b, c);
        my_srand(PW(m, 8));
        CALL_C(int, 0x428350, (int, int, int))(PW(m, 0x10), PW(m, 0x14), PW(m, 0x18));
        return END_TAIL;
    case 0x4601:
        log_say(0x68d1d8, a, b, 0);
        my_srand(PW(m, 8));
        CALL_T(int, 0x424720, (void *, int, int))(game_at(0x6fec80), PW(m, 0x10), PW(m, 0x14));
        return END_TAIL;
    case 0x4602:
        log_say(0x68d1f0, a, 0, 0);
        CALL_T(int, 0x4271c0, (void *, int))(game_at(0x6fec80), PW(m, 0x10));
        return END_TAIL;
    case 0x4603:
        log_say(0x68d208, 0, 0, 0);
        CALL_T(int, 0x424410, (void *, int))(game_at(0x6fec80), 1);
        return END_TAIL;
    }
    return -1;
}

static int case_players(struct nm *m) {
    int f = m->faction;
    switch (TYPE(m)) {
    case 0x4b00:  // the host gone
        log_say(0x68cf88, 0, 0, 0);
        return notice(0x68cfa8, 0, 2);
    case 0x4c00: {  // a player paused the clock
        if (!D(0x1b50)) {
            D(0x1b54) = (int32_t)(now() - (uint32_t)*word(0x93a960));
            CALL_T(void, 0x446a00, (void *, int))(game_at(0x749cf8), 0x15);
        }
        int32_t v = (int32_t)((uint32_t)D(0x1b50) | bit(f));
        D(0x1b50) = v;
        log_say(0x68cef4, f, v, 0);
        parse_says(0, net_name(m->d, m->from), -1, -1);
        return notice(0x68cf0c, 0, 2);
    }
    case 0x4c01: {  // the clock started again
        int32_t v = (int32_t)((uint32_t)D(0x1b50) & ~bit(f));
        D(0x1b50) = v;
        log_say(0x68cf14, f, v, 0);
        if (!D(0x1b50)) CALL_T(void, 0x446a00, (void *, int))(game_at(0x749cf8), 0x15);
        parse_says(0, net_name(m->d, m->from), -1, -1);
        return notice(0x68cf30, 0, 2);
    }
    case 0x4c02: {  // the time controls changed
        log_say(0x68cf3c, f, 0, 0);
        int32_t left = *word(0x9a64e4) - *word(0x93a960);
        *word(0x9a64e0) = PW(m, 0x10);
        CALL_C(void, 0x523c60, (void))();
        *word(0x93a960) = *word(0x9a64e4) - left;
        CALL_T(void, 0x5d5a70, (void *))(game_at(MULTIWIN));
        parse_says(0, net_name(m->d, m->from), -1, -1);
        CALL_C(int, 0x625e50, (int, int, int, int))(1, *time_row(-1), -1, -1);
        if (f == *word(PLAYER)) return notice(0x68cf5c, 0x1388, 0);
        parse_num(0, *time_row(0));
        parse_num(1, *time_row(1));
        parse_num(2, *time_row(2));
        parse_num(3, *time_row(4));
        parse_num(4, *time_row(5));
        parse_num(5, *time_row(6));
        char *buf = (char *)byte(0x9b86a0);
        buf[0] = 0;
        strcat(buf, text(0x68cf6c));
        char num[0x80];
        snprintf(num, sizeof num, "%d", *word(0x9a64e0) != 0);
        strcat(buf, num);
        CALL_C(void, 0x626250, (char *, char *, int, int, int))(text(0x68cf7c), buf, 0, 0, 0);
        CALL_T(void, 0x47a890, (void *, char *, int, int, char *))(game_at(NETMSG), buf, 0x1388, 0, NULL);
        return END_TAIL;
    }
    case 0x4d00: {  // a secret project's progress
        int project = PW(m, 0x10), g = PW(m, 4), other = PW(m, 0x18);
        int32_t *rec = word(0x9a4b68 + (project * 3 + 0xd2) * 16);
        char *name = CALL_T(char *, 0x6169a0, (void *, int))(game_at(0x9b90d8), *rec);
        CALL_C(void, 0x626250, (char *, char *, int, int, int))(text(0x68c750), name, g, PW(m, 0x14), other);
        if (g == *word(PLAYER)) return END_TAIL;
        int how = PW(m, 0x14);
        if (how < 0) return END_TAIL;
        if (how == 2) {
            parse_says(0, mfs(g, 0x304), -1, -1);
            CALL_C(int, 0x625e50, (int, int, int, int))(1, *word(0x9a4b68 + (other * 3 + 0xd2) * 16), -1, -1);
            *word(PLURAL) = mf(g, 0x300);
            *word(GENDER) = mf(g, 0x2fc);
            parse_says(2, mfs(g, 0x2e4), -1, -1);
            CALL_C(int, 0x625e50, (int, int, int, int))(3, *rec, -1, -1);
            return notice(0x68c780, 0x1388, 2);
        }
        if (how > 1) return END_TAIL;
        say_faction(g, 1);
        CALL_C(int, 0x625e50, (int, int, int, int))(3, *rec, -1, -1);
        if (PW(m, 0x14) == 0) return notice(0x68c770, 0x1388, 2);
        int base = *word(0x9a6514 + 4 * project);
        if (base >= 0 && *byte(0x97d044 + 0x134 * base) == g) return END_TAIL;
        return notice(0x68c764, 0x1388, 2);
    }
    case 0x8240: {  // a player joining
        uint32_t mask = bit(PW(m, 0x14)) | bit(PW(m, 0x10));
        int ok = !(mask & (uint32_t)D(0x1b7c));
        if (ok) {
            D(0x1b80 + 4 * f) = (int32_t)mask;
            D(0x1b7c) |= (int32_t)mask;
        }
        log_say(0x68cfb8, f, PW(m, 0x10), PW(m, 0x14));
        nm_message_data(0x1240, f, ok, 0, 0, 0);
        return END_TAIL;
    }
    case 0x8241:  // a player leaving
        D(0x1b7c) &= ~D(0x1b80 + 4 * f);
        log_say(0x68d018, f, D(0x1b80 + 4 * f), D(0x1b7c));
        D(0x1b80 + 4 * f) = 0;
        return END_TAIL;
    }
    return -1;
}

// The chat window and the lobby (0x1e00..0x4f04), the landmarks (0x4e01..0x4e03).
static void mark_done_and_send(struct nm *m) {
    TYPE(m) = (uint16_t)((TYPE(m) & 0xdfff) | 0x4000);
    nm_net_send(m->d, m->p, m->size, 0);
}
static int case_lobby(struct nm *m) {
    switch (TYPE(m)) {
    case 0x1e00:
    case 0x4e00: {  // a chat line
        int f1 = PW(m, 4);
        CALL_C(void, 0x626250, (char *, char *, int, int, int))(text(0x68c740), (char *)byte(0x9b86a0), f1, 0, 0);
        if ((uint32_t)*word(0x7fff74) & bit(PW(m, 4))) return END_TAIL;
        if (D(0x1b40) == 1) {
            int slot = slot_of(m->from);
            if (slot < 0) return END_TAIL;
            CALL_T(void, 0x483420, (void *, void *, int))(game_at(CHATWIN), m->p + 0x10, slot);
            return END_TAIL;
        }
        if (*word(0x7492cc)) {
            CALL_T(void, 0x4412f0, (void *, void *, int))(game_at(DIPLOWIN), m->p + 0x10, PW(m, 4));
            return END_TAIL;
        }
        char *buf = (char *)byte(0x9b86a0);
        buf[0] = 0;
        if (D(0x1b40) < 2) {
            strcat(buf, net_name(m->d, m->from));
        } else {
            *word(PLURAL) = 0;
            *word(GENDER) = mf(PW(m, 4), 0);
            strcat(buf, mfs(PW(m, 4), 0x4c));
            strcat(buf, text(0x682820));
            *word(PLURAL) = 0;
            *word(GENDER) = mf(PW(m, 4), 0);
            strcat(buf, mfs(PW(m, 4), 0x34));
        }
        strcat(buf, text(0x682e94));
        strcat(buf, (char *)m->p + 0x10);
        CALL_T(void, 0x45c0b0, (void *, char *, int))(game_at(0x7ae820), buf, PW(m, 4));
        return END_TAIL;
    }
    case 0x4e01:
        CALL_C(void, 0x626250, (char *, char *, int, int, int))(text(0x68d3d0), (char *)m->p + 0x20, PW(m, 0x10), PW(m, 0x14), 0);
        CALL_C(int, 0x592600, (int, int, char *))(PW(m, 0x10), PW(m, 0x14), (char *)m->p + 0x20);
        break;
    case 0x4e03: {
        CALL_C(void, 0x626250, (char *, char *, int, int, int))(text(0x68d3fc), (char *)m->p + 0x20, PW(m, 0x10), PW(m, 0x14), 0);
        int i = CALL_C(int, 0x592550, (int, int, int))(PW(m, 0x10), PW(m, 0x14), 1);
        if (i >= 0) strcpy((char *)byte(0x94989c + 0x28 * i), (char *)m->p + 0x20);
        break;
    }
    case 0x4e02:
        log_say(0x68d3e4, PW(m, 0x10), PW(m, 0x14), 0);
        CALL_C(int, 0x5926f0, (int, int))(PW(m, 0x10), PW(m, 0x14));
        break;
    case 0x1f00:
    case 0x4f00:
    case 0x2f00: {  // a player's choices in the lobby
        if (TYPE(m) != 0x2f00) D(0x1b34) = 1;
        uint8_t *r = (uint8_t *)m->d + PLAYER_SIZE * PW(m, 4);
        r[0x790] = PB(m, 0x18);
        r[0x792] = PB(m, 0x14);
        r[0x791] = PB(m, 0x10);
        if (TYPE(m) & 0x2000) mark_done_and_send(m);
        return END_TAIL;
    }
    case 0x1f02:
    case 0x2f02:
    case 0x4f02:
    case 0x1f03:
    case 0x2f03:
    case 0x4f03:  // the game's settings
        if ((TYPE(m) & 0xff) == 2) memcpy(byte(0x90e8e0), m->p + 0x10, 0x18);
        else memcpy(byte(0x90e778), m->p + 0x10, 0x168);
        if (TYPE(m) & 0x2000) mark_done_and_send(m);
        else CALL_T(void, 0x481ad0, (void *))(game_at(CHATWIN));
        return END_TAIL;
    case 0x1f04:
    case 0x4f04:
    case 0x2f04: {  // a player's lobby record
        if (TYPE(m) != 0x2f04) D(0x1b34) = 1;
        int g = PW(m, 4);
        uint8_t *rec = byte(0x90db98 + 0x17c * g);
        if (TYPE(m) & 0x2000) {
            TYPE(m) = (uint16_t)((TYPE(m) & 0xdfff) | 0x4000);
            int old = 0;
            if (g != -1) old = (int8_t)rec[3];
            int kind = *word(0x90e778);
            if (kind == 2 || kind == 3) {
                if (g == -1) goto send;
                int c = (int8_t)PB(m, 0x13);
                if (c != -1) {
                    int32_t x = *(int32_t *)((uint8_t *)(uintptr_t)*word(0x811e24) + 0x190 * c + 4);
                    if (x && x != PW(m, 0x188)) return END_TAIL;
                    int n = *word(0x93d4f8);
                    for (int i = 0; i < n; i++) {
                        uint8_t t = *byte(0x90db98 + 0x17c * (i + 1) + 3);
                        if (i + 1 != g && t != 0xff && (int8_t)t == c) return END_TAIL;
                    }
                }
                rec[3] = (uint8_t)c;
                *(int32_t *)(rec + 0x178) = PW(m, 0x188);
            }
            if (g != -1) {
                uint8_t cl = PB(m, 0x13), al = rec[3];
                if (cl != al || old != (int8_t)al)
                    CALL_T(void, 0x481da0, (void *, void *, int))(game_at(CHATWIN), m->p + 0x10, (int8_t)cl);
            }
        send:
            nm_net_send(m->d, m->p, m->size, 0);
            return END_TAIL;
        }
        if (g == -1) {
            memcpy(byte(0x90dd14), m->p + 0x10, 0xa64);
            CALL_T(void, 0x481ad0, (void *))(game_at(CHATWIN));
            return END_TAIL;
        }
        memcpy(rec, m->p + 0x10, 0x17c);
        if (D(0x1b30) && (*word(0x90e778) == 2 || *word(0x90e778) == 3)) {
            uint8_t q[0x20];
            memset(q, 0, sizeof q);
            *(uint16_t *)q = 0xf0e;
            CALL_T(int, 0x630080, (void *, void *, int, int, int))(game_at(DAEMON), q, 0x20,
                                                                   *(int32_t *)((uint8_t *)m->d + D_PLAYERS + PLAYER_SIZE * g), 1);
        }
        CALL_T(void, 0x481ad0, (void *))(game_at(CHATWIN));
        return END_TAIL;
    }
    default:
        return -1;
    }
    // (The landmarks.)
    if (PW(m, 4) == *word(PLAYER)) CALL_C(void, 0x46b190, (int))(1);
    return END_TAIL;
}

// ---- The handler -------------------------------------------------------------------------------------------------

// An order of another player's for a type no case knows (bit 0x8000 or 0x2000): stamped, its units brought up to
// date (dropped when one is gone), sent back done with the next round's number.
static int order(struct nm *m) {
    if (!(TYPE(m) & 0xa000)) return END_TAIL;
    PW(m, 8) = (int32_t)now();
    if (CALL_T(int, 0x534330, (void *, void *))(m->d, m->p)) return END_TAIL;
    TYPE(m) = (uint16_t)((TYPE(m) & 0x1fff) | 0x4000);
    PW(m, 0xc) = ++D(D_ROUND);
    nm_net_send(m->d, m->p, m->size, 0);
    return END_TAIL;
}

static int dispatch(struct nm *m) {
    int t = TYPE(m), r;
    if (t >= 0xf05 && t <= 0xf0f) return case_files(m);
    if ((r = case_talk(m)) >= 0) return r;
    if ((r = case_trade(m)) >= 0) return r;
    if ((r = case_turn(m)) >= 0) return r;
    if ((r = case_action(m)) >= 0) return r;
    if ((r = case_diplo(m)) >= 0) return r;
    if ((r = case_players(m)) >= 0) return r;
    if ((r = case_lobby(m)) >= 0) return r;
    return END_ORDER;
}

// 0x534400.
void THISCALL net_message(void *d, uint8_t *p, int size, int from) {
    // The original's frame: the Popup (0x54ec bytes) and the mfile.
    uint8_t pop[0x5500] __attribute__((aligned(16)));
    uint8_t file[0x40] __attribute__((aligned(16)));
    struct nm m = {.d = d, .p = p, .size = size, .from = from, .pop = pop, .file = file};
    CALL_T(void *, 0x4048a0, (void *))(pop);
    CALL_T(void *, 0x628380, (void *))(file);
    m.faction = CALL_T(int, 0x4e2610, (void *, int))(d, from);
    m.w3 = PW(&m, 0xc);
    m.w1 = PW(&m, 4);
    int t = TYPE(&m);
    if ((t & 0xf00) == 0x500 && t != 0x1501 && !(*word(0x7492cc) && *word(0x73b790) == m.w1)) {
        if (t == 0x1505) {
            end_early(&m);
            return;
        }
        nm_message_data(0x1505, m.w1, 0, 0, 0, 0);
    }
    int how = dispatch(&m);
    if (how == END_EARLY) {
        end_early(&m);
        return;
    }
    if (how == END_ORDER) order(&m);
    // The common end: this player's diplomacy request answered.
    int32_t want = *field(d, 0x1ba8);
    if (want && (TYPE(&m) & 0x4000) && (uint32_t)TYPE(&m) == ((uint32_t)want | 0x4000) && PW(&m, 4) == *word(PLAYER))
        *field(d, 0x1ba8) = 0;
    end_main(&m);
}

#define P(x) ((int32_t)(intptr_t)(x))
SHADOW_PASS_T(NULL, void, net_message, (void *d, uint8_t *p, int size, int from), (d, p, size, from))

// ---- The mocks (shadow mode only; nethandler_mocks, listed late so that they chain in front of other modules' hooks)

// The sweep's answers for the callees whose answer steers the handler, the same in both runs.
static int knob_visible, knob_check, knob_find, knob_exec[4], knob_exec_n;
static char mock_name[] = "Chiron";
static uint8_t mock_file[0x40];
static void knobs_rewind(void) { knob_exec_n = 0; }

// Text by content; a pointer into the stack (the handler's frame, whose place differs between the runs) by being
// there.
static uint32_t str_hash(const char *s) {
    uint32_t h = 2166136261u;
    for (int i = 0; s && s[i] && i < 0x400; i++) h = (h ^ (uint8_t)s[i]) * 16777619u;
    return h;
}
static int32_t S(const void *p) {
    uintptr_t v = (uintptr_t)p, sp = (uintptr_t)__builtin_frame_address(0);
    return v > sp - 0x100 && v < sp + 0x80000 ? 0x57ac : P(p);
}

#define MOCK_C(id, addr, answer, hash, params, args, ...)                                      \
    static int (*orig_mock_##id) params;                                                       \
    static struct hook_stats stats_mock_##id = {"(nethandler mock " #id ")"};                      \
    static int shadow_mock_##id params {                                                       \
        int32_t a_[] = {0, __VA_ARGS__};                                                       \
        int32_t r_;                                                                            \
        if (netwrap_mock_enter(addr, a_ + 1, (int)(sizeof a_ / 4) - 1, hash, &r_)) return answer; \
        return orig_mock_##id args;                                                            \
    }
#define MOCK_T(id, addr, answer, hash, params, args, ...)                                      \
    static int(THISCALL *orig_mock_##id) params;                                               \
    static struct hook_stats stats_mock_##id = {"(nethandler mock " #id ")"};                      \
    static int THISCALL shadow_mock_##id params {                                              \
        int32_t a_[] = {0, __VA_ARGS__};                                                       \
        int32_t r_;                                                                            \
        if (netwrap_mock_enter(addr, a_ + 1, (int)(sizeof a_ / 4) - 1, hash, &r_)) return answer; \
        return orig_mock_##id args;                                                            \
    }
// The logs (their text by its format's address, the logged string by content).
MOCK_C(log_say, 0x6262f0, r_, 0, (char *t, int a, int b, int c), (t, a, b, c), P(t), a, b, c)
MOCK_C(log_hex, 0x6263f0, r_, 0, (char *t, int a, int b, int c), (t, a, b, c), P(t), a, b, c)
MOCK_C(log_say5, 0x626250, r_, str_hash(s), (char *t, char *s, int a, int b, int c), (t, s, a, b, c), P(t), a, b, c)
MOCK_C(my_srand, 0x538fb0, r_, 0, (int seed), (seed), seed)
// The popups, the reports and the Council.
MOCK_C(x_pop, 0x5bf310, r_, 0, (char *label, int cb), (label, cb), P(label), cb)
MOCK_C(x_pop_4, 0x5bf420, r_, 0, (void *f, char *label, int flags, int b), (f, label, flags, b), P(f), P(label), flags, b)
MOCK_C(popp, 0x48c0a0, r_, 0, (void *f, char *label, int a, char *pic, int b), (f, label, a, pic, b), P(f), P(label), a,
       P(pic), b)
MOCK_C(report_intel, 0x4acbd0, r_, 0, (int f), (f), f)
MOCK_C(council, 0x428350, r_, 0, (int a, int b, int c), (a, b, c), a, b, c)
MOCK_C(diplo_open, 0x444d90, r_, 0, (int a, int b), (a, b), a, b)
MOCK_T(win_visible, 0x5f7e90, knob_visible, 0, (void *w), (w), P(w))
MOCK_T(redraw, 0x5d5a70, r_, 0, (void *w), (w), P(w))
MOCK_T(release_modal, 0x5ee280, r_, 0, (void *w), (w), P(w))
MOCK_T(dw_441490, 0x441490, r_, 0, (void *w, int a, int b, int c), (w, a, b, c), P(w), a, b, c)
MOCK_T(dw_4413f0, 0x4413f0, r_, 0, (void *w, int a, int b), (w, a, b), P(w), a, b)
MOCK_T(dw_4426f0, 0x4426f0, r_, 0, (void *w), (w), P(w))
MOCK_T(dw_442740, 0x442740, r_, 0, (void *w), (w), P(w))
MOCK_T(dw_4429c0, 0x4429c0, r_, 0, (void *w), (w), P(w))
MOCK_T(dw_line, 0x4412f0, r_, str_hash(s), (void *w, char *s, int f), (w, s, f), P(w), f)
MOCK_T(chat_481fd0, 0x481fd0, r_, 0, (void *w, void *p), (w, p), P(w), P(p))
MOCK_T(chat_47c970, 0x47c970, r_, 0, (void *w, int a), (w, a), P(w), a)
MOCK_T(chat_481ad0, 0x481ad0, r_, 0, (void *w), (w), P(w))
MOCK_T(chat_481da0, 0x481da0, r_, str_hash(s), (void *w, char *s, int c), (w, s, c), P(w), c)
MOCK_T(chat_line, 0x483420, r_, str_hash(s), (void *w, char *s, int slot), (w, s, slot), P(w), slot)
MOCK_T(ticker, 0x45c0b0, r_, str_hash(s), (void *w, char *s, int f), (w, s, f), P(w), f)
MOCK_T(cw_4271c0, 0x4271c0, r_, 0, (void *w, int a), (w, a), P(w), a)
MOCK_T(cw_424720, 0x424720, r_, 0, (void *w, int a, int b), (w, a, b), P(w), a, b)
MOCK_T(cw_424410, 0x424410, r_, 0, (void *w, int a), (w, a), P(w), a)
MOCK_T(fx_play, 0x446a00, r_, 0, (void *o, int id), (o, id), P(o), id)
MOCK_T(pop_start, 0x406380, r_, 0, (void *pop, void *a, char *label, int b, int c, int d, int e),
       (pop, a, label, b, c, d, e), S(pop), P(a), P(label), b, c, d, e)
MOCK_T(sprite_box, 0x6108e0, r_, 0, (void *box, int pic, int a, int b), (box, pic, a, b), S(box), pic, a, b)
MOCK_T(exec_3, 0x602600, knob_exec[knob_exec_n < 4 ? knob_exec_n++ : 3], 0, (void *pop, int a, int cb),
       (pop, a, cb), S(pop), a, cb)
MOCK_T(netname, 0x631a20, P(mock_name), 0, (void *d, int id), (d, id), P(d), id)
// The units' actions and the battle.
MOCK_C(battle_fight, 0x506a60, r_, 0, (int a, int b, int c, int d, int e), (a, b, c, d, e), a, b, c, d, e)
MOCK_C(act_4ce210, 0x4ce210, r_, 0, (int a, int b, int c), (a, b, c), a, b, c)
MOCK_C(act_4ce790, 0x4ce790, r_, 0, (int a, int b, int c), (a, b, c), a, b, c)
MOCK_C(act_4c9b00, 0x4c9b00, r_, 0, (int a, int b, int c), (a, b, c), a, b, c)
MOCK_C(act_4caa50, 0x4caa50, r_, 0, (int a, int b, int c, int d), (a, b, c, d), a, b, c, d)
MOCK_C(act_4cd2f0, 0x4cd2f0, r_, 0, (int a), (a), a)
MOCK_C(veh_kill, 0x5c0b00, r_, 0, (int a), (a), a)
MOCK_C(act_4cede0, 0x4cede0, r_, 0, (int a, int b), (a, b), a, b)
MOCK_C(act_found, 0x4c96e0, r_, str_hash(s), (int a, char *s), (a, s), a)
MOCK_C(act_4cd4e0, 0x4cd4e0, r_, 0, (int a, int b), (a, b), a, b)
MOCK_C(act_4cf380, 0x4cf380, r_, 0, (int a, int b), (a, b), a, b)
MOCK_C(act_4efb50, 0x4efb50, r_, 0, (int a, int b, int c), (a, b, c), a, b, c)
MOCK_C(act_57f1d0, 0x57f1d0, r_, 0, (int a, int b), (a, b), a, b)
MOCK_C(act_4cf480, 0x4cf480, r_, 0, (int a, int b, int c, int d), (a, b, c, d), a, b, c, d)
MOCK_C(act_4ca7f0, 0x4ca7f0, r_, 0, (int a), (a), a)
// The landmarks and the map.
MOCK_C(landmark_new, 0x592600, r_, str_hash(s), (int x, int y, char *s), (x, y, s), x, y)
MOCK_C(landmark_find, 0x592550, knob_find, 0, (int x, int y, int a), (x, y, a), x, y, a)
MOCK_C(landmark_kill, 0x5926f0, r_, 0, (int x, int y), (x, y), x, y)
MOCK_C(draw_map, 0x46b190, r_, 0, (int a), (a), a)
// The file transfer's files.
MOCK_C(xfer_done, 0x6272f0, r_, 0, (void), (), 0)
MOCK_C(file_write, 0x634330, r_, 0, (void *f, int32_t *n, void *data, int size), (f, n, data, size), P(f), S(n), P(data),
       size, *n)
MOCK_T(mfile_create, 0x628650, P(mock_file), str_hash(name), (void *f, char *name, int size, int a), (f, name, size, a),
       S(f), size, a)
MOCK_T(mfile_release, 0x6287c0, r_, 0, (void *f), (f), S(f))
// The lobby's file notice (0xf0e) to a player: the original sets only its type, the rest is its frame's, so only
// the type is compared; other packets go on to netwrap's mock of the send.
static int(THISCALL *orig_mock_send_raw)(void *d, void *p, int size, int to, int flag);
static struct hook_stats stats_mock_send_raw = {"(nethandler mock send)"};
static int THISCALL shadow_mock_send_raw(void *d, void *p, int size, int to, int flag) {
    int32_t r, a[3] = {size, to, flag};
    if (size == 0x20 && *(uint16_t *)p == 0xf0e && netwrap_mock_enter(0x630080, a, 3, 0xf0e, &r)) return r;
    return orig_mock_send_raw(d, p, size, to, flag);
}
MOCK_C(file_check, 0x538fe0, knob_check, str_hash(name), (const char *name), (name), 0)

// ---- The sweep ---------------------------------------------------------------------------------------------------

static uint32_t sweep_seed;
static int sweep_rand(int n) {
    sweep_seed = sweep_seed * 1103515245u + 12345u;
    return n > 0 ? (int)((sweep_seed >> 16) % (unsigned)n) : 0;
}
static int a_faction(void) { return sweep_rand(4) ? 1 + sweep_rand(7) : sweep_rand(2) ? *word(PLAYER) : 0; }

// The packet each run starts from (copied into a buffer of the same place for both runs), and the blocks a run
// plants for the file transfer: its table and the file's data, from netwrap's arena, made alike in each run.
enum { PACKET_MAX = 0xc00 };
static uint8_t packet_model[PACKET_MAX], packet_run[PACKET_MAX];
static int packet_size, plant_table, plant_data;
static uint32_t plant_seed;
static uint8_t *planted_table, *planted_data;
static uint32_t fake_now;
static uint32_t STD fake_time(void) { return fake_now += 400; }

static void run_start(void) {
    knobs_rewind();
    fake_now = 1000;
    memcpy(packet_run, packet_model, sizeof packet_run);
    planted_table = planted_data = NULL;
    uint32_t s = plant_seed;
    if (plant_table) {
        planted_table = netwrap_mock_block(0x11c00);
        for (int i = 0; i < 0x11c00; i++) planted_table[i] = (uint8_t)((s = s * 69069u + 1u) >> 24);
        for (int r = 0; r < 0x100; r++) {
            uint8_t *rec = planted_table + 0x11c * r;
            *(int32_t *)(rec + 0xc) = 1 + (int)((s = s * 69069u + 1u) >> 30);
            *(int32_t *)(rec + 0x14) = 0x100 + (int)(((s = s * 69069u + 1u) >> 22) & 0x7ff);
            rec[0x18 + 8] = 0;
        }
        *word(XFER) = P(planted_table);
    }
    if (plant_data) {
        planted_data = netwrap_mock_block(0x2000);
        *word(0x93f7b0) = P(planted_data);
    }
}
// What a run leaves outside the game's memory: the packet (the handler changes its type, words and stamp) and the
// planted blocks.
static int run_result(void) {
    uint32_t h = netwrap_packet_hash(packet_run, packet_size);
    if (planted_table) h = h * 31u + netwrap_packet_hash(planted_table, 0x11c00);
    if (planted_data) h = h * 31u + netwrap_packet_hash(planted_data, 0x2000);
    return (int)h;
}

static void run(void *d, int from, const char *what) {
    struct hook_writes w = {0};
    netwrap_run_begin(&w, 0, 0);
    run_start();
    orig_net_message(d, packet_run, packet_size, from);
    int want = run_result();
    netwrap_run_middle(&w);
    run_start();
    net_message(d, packet_run, packet_size, from);
    int got = run_result();
    netwrap_run_end(&w, &stats_net_message, what, got, want);
}

// The game's state the cases read, made up for each packet.
static void state(void *d) {
    int count = sweep_rand(8);
    *field(d, D_PLAYER_COUNT) = count;
    for (int i = 0; i < 8; i++) {
        *field(d, D_PLAYERS + i * PLAYER_SIZE) = 0x100 + sweep_rand(12);
        *((int8_t *)d + D_PLAYERS + 4 + i * PLAYER_SIZE) = (int8_t)(sweep_rand(5) ? sweep_rand(8) : -1);
        for (int k = 0; k < 8; k++) *((char *)d + D_PLAYERS - 0x20 + i * PLAYER_SIZE + k) = (char)(k < 5 ? 'a' + sweep_rand(26) : 0);
    }
    static const int small[] = {0x1b30, 0x1b34, 0x1b40, 0x1b64, 0x1ba4, 0x1bac, 0x1bb0, 0x1bb8, 0x1bc0, 0x1580, 0x1588};
    for (int i = 0; i < (int)(sizeof small / sizeof small[0]); i++) *field(d, small[i]) = sweep_rand(3) ? 0 : 1 + sweep_rand(2);
    static const int masks[] = {0x1b50, 0x1b5c, 0x1b60, 0x1b68, 0x1b6c, 0x1b7c};
    for (int i = 0; i < (int)(sizeof masks / sizeof masks[0]); i++) *field(d, masks[i]) = sweep_rand(3) ? sweep_rand(256) : 0;
    for (int f = 0; f < 8; f++) *field(d, 0x1b80 + 4 * f) = sweep_rand(3) ? 0 : sweep_rand(256);
    *field(d, 0x1bbc) = 1 + sweep_rand(255);  // (a synch outstanding: 0x1101 then does not poll)
    *field(d, D_ROUND) = sweep_rand(20);
    *field(d, 0x1ba8) = sweep_rand(2) ? 0 : (*(uint16_t *)packet_model & ~0x4000) | sweep_rand(2) * 0x100;
    *field(d, 0x1b54) = sweep_rand(10000);
    *byte(HUMANS) = (uint8_t)(sweep_rand(3) ? sweep_rand(256) : 0x02 | (1 << *word(PLAYER)));
    *byte(HUMANS + 1) = (uint8_t)(sweep_rand(3) ? 0xfe : sweep_rand(256));
    *byte(NET_FLAGS) = (uint8_t)((*byte(NET_FLAGS) & ~0x10) | (sweep_rand(3) ? 0 : 0x10));
    *word(NET_HOST) = sweep_rand(2);
    *word(NET_PLAYER) = sweep_rand(8);
    *word(ROUND_OVER) = 0;
    *word(0x9a64c0) = (*word(0x9a64c0) & ~0x882) | (sweep_rand(2) ? 2 : 0) | (sweep_rand(4) ? 0 : 0x800) | (sweep_rand(3) ? 0 : 0x80);
    *word(0x93e8ec) = sweep_rand(3) ? sweep_rand(256) : 0xff;
    *word(0x93e8f8) = sweep_rand(256);
    *word(0x7492cc) = sweep_rand(2);
    *word(0x73b790) = a_faction();
    *word(0x7fff74) = sweep_rand(3) ? 0 : sweep_rand(256);
    *word(0x93fab4) = sweep_rand(4) == 0, *word(0x93fac4) = sweep_rand(4) == 0;
    *word(0x93f674) = sweep_rand(4) == 0, *word(0x93a954) = sweep_rand(4) == 0, *word(0x93a938) = sweep_rand(4) == 0;
    *word(0x93a93c) = sweep_rand(3);
    *word(0x93e968) = sweep_rand(8);
    *word(0x93f66c) = sweep_rand(2) ? 0 : 500 + sweep_rand(9000);
    *word(0x9a64e0) = sweep_rand(6);
    *word(0x93a960) = sweep_rand(100000), *word(0x9a64e4) = sweep_rand(100000);
    *word(0x73b6fc) = sweep_rand(3), *word(0x73b700) = sweep_rand(3);
    *word(0x93d4f0) = 0x100 + sweep_rand(12);
    *word(0x93f7a4) = sweep_rand(3) - 1, *word(0x93f7ac) = sweep_rand(5);
    *word(0x93d4f8) = sweep_rand(8);
    *word(0x90e778) = sweep_rand(4);
    for (int f = 1; f < 8; f++) *word(0x96ea34 + 0x20cc * f) = sweep_rand(4);
    struct net_deleted_list *l = (struct net_deleted_list *)((uint8_t *)d + 0x158c);
    for (int i = 0; i < 24; i++) {
        l->entry[i].acked = (uint8_t)(sweep_rand(3) ? sweep_rand(256) : *byte(HUMANS));
        l->entry[i].round = sweep_rand(20);
    }
    knob_visible = sweep_rand(2);
    knob_check = sweep_rand(4);
    knob_find = sweep_rand(3) - 1;
    for (int i = 0; i < 4; i++) knob_exec[i] = sweep_rand(5);
    knob_exec[3] = 1;  // (4 asks again)
    plant_table = plant_data = 0;
    *word(XFER) = 0;
    *word(0x93f7b0) = 0;
}

static void text_at(uint8_t *at, int n) {
    for (int i = 0; i < n - 1; i++) at[i] = (uint8_t)('a' + sweep_rand(26));
    at[n - 1] = 0;
}

// A packet of the type, with words the cases read in range.
static void packet(int type) {
    uint8_t *p = packet_model;
    memset(p, 0, sizeof packet_model);
    for (int i = 0x10; i < 0x40; i++) p[i] = (uint8_t)sweep_rand(256);
    *(uint16_t *)p = (uint16_t)type;
    *(uint16_t *)(p + 2) = (uint16_t)sweep_rand(0x10000);
    *(int32_t *)(p + 4) = a_faction();
    *(int32_t *)(p + 8) = sweep_rand(1 << 30);
    *(int32_t *)(p + 0xc) = sweep_rand(20);
    int w = *game_map_width, h = *game_map_height, v = *game_veh_count;
    for (int k = 0x10; k <= 0x24; k += 4) *(int32_t *)(p + k) = sweep_rand(8);
    if (sweep_rand(6) == 0) *(int32_t *)(p + 0x10) = *word(PLAYER);
    if (sweep_rand(6) == 0) *(int32_t *)(p + 0x14) = *word(TURN);
    if (sweep_rand(6) == 0) *(int32_t *)(p + 0x18) = *word(TURN);
    packet_size = 0x20 + 4 * sweep_rand(8);
    switch (type >> 8) {
    case 0x44:  // the actions: a unit, a square
        *(int32_t *)(p + 0x10) = sweep_rand(v);
        *(int32_t *)(p + 0x14) = sweep_rand(3) ? sweep_rand(w) : sweep_rand(v);
        *(int32_t *)(p + 0x18) = sweep_rand(h);
        *(int32_t *)(p + 0x1c) = sweep_rand(16) - 1;
        if (type == 0x4408) text_at(p + 0x14, 12), packet_size = 0x2c;
        if (type == 0x4401 && sweep_rand(2)) *(int32_t *)(p + 4) = *veh_byte(*(int32_t *)(p + 0x10), 0xe);
        if (type >= 0x4441) {
            *(int32_t *)(p + 0x10) = sweep_rand(8), *(int32_t *)(p + 0x14) = sweep_rand(8);
            *(int32_t *)(p + 0x18) = type == 0x4441 ? (int32_t)(sweep_rand(0x20) | (sweep_rand(2) << 16)) : sweep_rand(89);
            if (type == 0x444c && sweep_rand(2)) *(int32_t *)(p + 0x18) = *word(PLAYER);
            if (type == 0x4447) *(int32_t *)(p + 0x18) = sweep_rand(8);
            if (type == 0x4447 || type == 0x444e) *(int32_t *)(p + 0x1c) = sweep_rand(200) - 100;
            if (type == 0x444f) *(int32_t *)(p + 0x14) = sweep_rand(400);
        }
        break;
    case 0x22:  // the locks: squares
    case 0x12:
        *(int32_t *)(p + 0x10) = sweep_rand(w), *(int32_t *)(p + 0x14) = sweep_rand(h);
        *(int32_t *)(p + 0x18) = sweep_rand(8);
        *(int32_t *)(p + 0x1c) = sweep_rand(w), *(int32_t *)(p + 0x20) = sweep_rand(h);
        *(int32_t *)(p + 0x24) = sweep_rand(8);
        if (type == 0x2213) *(int32_t *)(p + 0x10) = sweep_rand(8), *(int32_t *)(p + 0xc) = sweep_rand(20);
        packet_size = 0x28;
        break;
    case 0x46:
        *(int32_t *)(p + 0x10) = sweep_rand(10), *(int32_t *)(p + 0x14) = sweep_rand(8);
        break;
    case 0x4d:
        *(int32_t *)(p + 0x10) = sweep_rand(64), *(int32_t *)(p + 0x14) = sweep_rand(5) - 1;
        *(int32_t *)(p + 0x18) = sweep_rand(64);
        break;
    case 0x4c:
        *(int32_t *)(p + 0x10) = sweep_rand(6);
        break;
    case 0x1e:
    case 0x4e:
        text_at(p + 0x10, 2 + sweep_rand(30));
        if (type >= 0x4e01) {
            *(int32_t *)(p + 0x10) = sweep_rand(w), *(int32_t *)(p + 0x14) = sweep_rand(h);
            text_at(p + 0x20, 2 + sweep_rand(28));
        }
        packet_size = 0x40;
        break;
    case 0x1f:
    case 0x2f:
    case 0x4f: {
        int g = sweep_rand(9) - 1;
        if ((type & 0xff) != 4 && g < 0) g = 0;
        *(int32_t *)(p + 4) = g;
        for (int i = 0x10; i < 0xa80; i++) p[i] = (uint8_t)sweep_rand(256);
        int c = sweep_rand(3) ? -1 : sweep_rand(8);
        if (!*word(0x811e24)) c = -1;
        p[0x13] = (uint8_t)c;
        *(int32_t *)(p + 0x188) = sweep_rand(3);
        packet_size = (type & 0xff) == 4 ? (g < 0 ? 0xa80 : 0x190) : (type & 0xff) == 3 ? 0x180 : 0x30;
        break;
    }
    case 0x0f:
        packet_size = 0x40;
        p[0x10] = (uint8_t)sweep_rand(256);
        p[0x11] = (uint8_t)sweep_rand(4);
        text_at(p + 0x18, 2 + sweep_rand(20));
        *(int32_t *)(p + 4) = sweep_rand(8);
        if (type == 0xf0b) {
            int r = sweep_rand(256), block = sweep_rand(3);
            *(int32_t *)(p + 4) = sweep_rand(0x2000);
            *(int32_t *)(p + 8) = r;
            *(int32_t *)(p + 0xc) = block;
            packet_size = 0x20 + sweep_rand(0x400);
            plant_table = sweep_rand(6) != 0;
            plant_data = block != 0 || sweep_rand(2);
        } else if (type == 0xf06 || type == 0xf08) {
            plant_table = 1;
        } else if (type == 0xf05 || type == 0xf07) {
            plant_table = sweep_rand(2);
        }
        break;
    }
}

static const uint16_t sweep_types[] = {
    0xf05, 0xf06, 0xf07, 0xf08, 0xf0a, 0xf0b, 0xf0c, 0xf0d, 0xf0e, 0xf0f,
    0x1201, 0x1202, 0x1203, 0x1204, 0x1205, 0x1206, 0x1207, 0x1208, 0x1240,
    0x2210, 0x2211, 0x2212, 0x2213, 0x2214, 0x2215, 0x2216,
    0x1301, 0x1302, 0x1303, 0x2301, 0x8301, 0x2302, 0x2303, 0x2308,
    0x1501, 0x1502, 0x1503, 0x1504, 0x1505, 0x1506, 0x1507, 0x1508, 0x1509, 0x150a, 0x150b, 0x150c, 0x150d,
    0x150e, 0x150f, 0x0503,
    0x1101, 0x4101, 0x4301, 0x4303, 0x4304, 0x4305, 0x4306, 0x4307, 0x4308, 0x4309,
    0x4401, 0x4402, 0x4403, 0x4404, 0x4405, 0x4406, 0x4407, 0x4408, 0x4409, 0x4410, 0x4411, 0x4412, 0x4413,
    0x4414, 0x4415, 0x4416, 0x4417, 0x4418, 0x4440,
    0x4441, 0x4442, 0x4443, 0x4444, 0x4445, 0x4446, 0x4447, 0x4448, 0x4449, 0x444a, 0x444b, 0x444c, 0x444d,
    0x444e, 0x444f, 0x4600, 0x4601, 0x4602, 0x4603,
    0x4b00, 0x4c00, 0x4c01, 0x4c02, 0x4d00, 0x8240, 0x8241,
    0x1e00, 0x4e00, 0x4e01, 0x4e02, 0x4e03, 0x1f00, 0x2f00, 0x4f00, 0x1f02, 0x2f02, 0x4f02, 0x1f03, 0x2f03,
    0x4f03, 0x1f04, 0x2f04, 0x4f04,
    0x0100, 0x4500, 0x2700, 0x8777, 0x0777,
};

static void sweep_handler(void *d) {
    void **iat = game_at(IMP_TIME);
    void *keep = *iat;
    *iat = (void *)fake_time;
    *word(NET) = 1;
    int n = (int)(sizeof sweep_types / sizeof sweep_types[0]);
    for (int round = 0; round < 2; round++)
        for (int i = 0; i < n; i++) {
            int type = sweep_types[i];
            plant_seed = (uint32_t)sweep_rand(1 << 30);
            packet(type);
            int pt = plant_table, pd = plant_data;
            state(d);
            plant_table = pt, plant_data = pd;
            // (Talks asked of a player who is free to answer, so that the question is put.)
            if (type == 0x1501 && sweep_rand(2)) {
                *word(0x7fff74) = 0, *field(d, 0x1bac) = 0, *word(0x7492cc) = 0;
                *word(0x93fab4) = 0, *word(0x93fac4) = 0, *word(0x9a64c0) &= ~0x800;
            }
            // (A block of the file being received.)
            if (type == 0xf0b && *word(0x93f7a4) >= 0 && sweep_rand(3) == 0) *(int32_t *)(packet_model + 8) = *word(0x93f7a4);
            int from = 0x100 + sweep_rand(12);
            char what[32];
            snprintf(what, sizeof what, "type %#x", type);
            run(d, from, what);
        }
    *word(NET) = 0;
    *iat = keep;
}

static void nethandler_sweep(void) {
    if (!*game_map || *game_veh_count <= 0) return;
    if (*word(NET)) return;
    void *d = game_at(DAEMON);
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    sweep_seed = (uint32_t)*game_turn * 2246822519u + 31u;
    struct hook_writes outer = {.protect_only = 1};
    hooks_writes_game(&outer);
    hooks_writes_begin(&outer);
    sweep_handler(d);
    hooks_writes_abandon(&outer);
    hooks_sweeping = sweeping;
}

// ---- The hooks ---------------------------------------------------------------------------------------------------

#define PUSH_EBP_MOV_EBP_ESP 0x55, 0x8b, 0xec
static const struct hook nethandler_hooks[] = {
    HOOK(0x534400, net_message, PUSH_EBP_MOV_EBP_ESP, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
};
extern struct hook_module netconsole_module;
struct hook_module nethandler_module = {"nethandler", nethandler_hooks, HOOK_COUNT(nethandler_hooks), nethandler_sweep, &netconsole_module, -1};

#define MOCK(addr, id, ...)                                                                                  \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)shadow_mock_##id, \
     (void *)shadow_mock_##id, (void **)&orig_mock_##id, &stats_mock_##id, 1}
static const struct hook nethandler_mock_hooks[] = {
    MOCK(0x6262f0, log_say, 0xa1, 0xf8, 0xbf, 0x9b, 0x00),
    MOCK(0x6263f0, log_hex, 0xa1, 0xf8, 0xbf, 0x9b, 0x00),
    MOCK(0x626250, log_say5, 0xa1, 0xf8, 0xbf, 0x9b, 0x00),
    MOCK(0x538fb0, my_srand, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x8b, 0x75, 0x08),
    MOCK(0x5bf310, x_pop, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x0c),
    MOCK(0x5bf420, x_pop_4, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x14),
    MOCK(0x48c0a0, popp, PUSH_EBP_MOV_EBP_ESP, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    MOCK(0x4acbd0, report_intel, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x0d, 0x2c, 0x39, 0x7d, 0x00),
    MOCK(0x428350, council, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x08),
    MOCK(0x444d90, diplo_open, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x0c),
    MOCK(0x5f7e90, win_visible, 0xf6, 0x81, 0x9c, 0x00, 0x00, 0x00, 0x01),
    MOCK(0x5d5a70, redraw, 0xa1, 0x28, 0x7b, 0x9b, 0x00),
    MOCK(0x5ee280, release_modal, 0x8b, 0x15, 0xe4, 0x7a, 0x9b, 0x00),
    MOCK(0x441490, dw_441490, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x56),
    MOCK(0x4413f0, dw_4413f0, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x8b, 0x5d, 0x0c),
    MOCK(0x4426f0, dw_4426f0, 0x56, 0x8b, 0xf1, 0xb8, 0x01, 0x00, 0x00, 0x00),
    MOCK(0x442740, dw_442740, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x14),
    MOCK(0x4429c0, dw_4429c0, 0xb8, 0x03, 0x00, 0x00, 0x00),
    MOCK(0x4412f0, dw_line, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),
    MOCK(0x481fd0, chat_481fd0, PUSH_EBP_MOV_EBP_ESP, 0x6a, 0xff),
    MOCK(0x47c970, chat_47c970, PUSH_EBP_MOV_EBP_ESP, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    MOCK(0x481ad0, chat_481ad0, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x10),
    MOCK(0x481da0, chat_481da0, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x0c),
    MOCK(0x483420, chat_line, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),
    MOCK(0x45c0b0, ticker, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x8b, 0x75, 0x08),
    MOCK(0x4271c0, cw_4271c0, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x8b, 0xf1),
    MOCK(0x424720, cw_424720, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x8b, 0xd9),
    MOCK(0x424410, cw_424410, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x38),
    MOCK(0x446a00, fx_play, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0x90, 0x64, 0x9a, 0x00),
    MOCK(0x406380, pop_start, PUSH_EBP_MOV_EBP_ESP, 0x51, 0xa1, 0x0c, 0x1b, 0x69, 0x00),
    MOCK(0x6108e0, sprite_box, 0x8b, 0x44, 0x24, 0x04, 0x53),
    MOCK(0x631a20, netname, 0x56, 0x8b, 0x74, 0x24, 0x08),
    MOCK(0x506a60, battle_fight, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x8b, 0x5d, 0x10),
    MOCK(0x4ce210, act_4ce210, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x34),
    MOCK(0x4ce790, act_4ce790, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x34),
    MOCK(0x4c9b00, act_4c9b00, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x34),
    MOCK(0x4caa50, act_4caa50, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x1c),
    MOCK(0x4cd2f0, act_4cd2f0, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x0c),
    MOCK(0x5c0b00, veh_kill, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x10),
    MOCK(0x4cede0, act_4cede0, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x24),
    MOCK(0x4c96e0, act_found, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x14),
    MOCK(0x4cd4e0, act_4cd4e0, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    MOCK(0x4cf380, act_4cf380, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x8b, 0x5d, 0x08),
    MOCK(0x4efb50, act_4efb50, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x53),
    MOCK(0x57f1d0, act_57f1d0, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x10),
    MOCK(0x4cf480, act_4cf480, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x57),
    MOCK(0x4ca7f0, act_4ca7f0, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    MOCK(0x592600, landmark_new, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0x90, 0x98, 0x94, 0x00),
    MOCK(0x592550, landmark_find, PUSH_EBP_MOV_EBP_ESP, 0x51, 0x8b, 0x45, 0x10),
    MOCK(0x5926f0, landmark_kill, PUSH_EBP_MOV_EBP_ESP, 0x51, 0xa1, 0xc8, 0xf8, 0x66, 0x00),
    MOCK(0x46b190, draw_map, PUSH_EBP_MOV_EBP_ESP, 0x56, 0x57),
    MOCK(0x6272f0, xfer_done, 0x8b, 0x0d, 0x74, 0xc0, 0x9b, 0x00),
    MOCK(0x634330, file_write, 0x83, 0xec, 0x38, 0x8b, 0x4c, 0x24, 0x48),
    MOCK(0x628650, mfile_create, 0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x1c),
    MOCK(0x6287c0, mfile_release, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x06),
    MOCK(0x630080, send_raw, 0x81, 0xec, 0xe4, 0x00, 0x00, 0x00),
    MOCK(0x538fe0, file_check, PUSH_EBP_MOV_EBP_ESP, 0x6a, 0xff),
};
struct hook_module nethandler_mocks_module = {"nethandler_mocks", nethandler_mock_hooks, HOOK_COUNT(nethandler_mock_hooks), NULL, NULL, -1};
// The question's run (exec_3) has a quiet.c hold that answers 0 while state is protected; this mock, in a module
// listed after quiet's, goes in front of it, so that the sweep's answers walk the other choices.
static const struct hook nethandler_late_hooks[] = {
    MOCK(0x602600, exec_3, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
};
struct hook_module nethandler_late_module = {"nethandler_late", nethandler_late_hooks, HOOK_COUNT(nethandler_late_hooks), NULL, NULL, -1};
