// The NetDaemon's synch, terranx.exe 2.0's 0x532e00 (thiscall, seven stack words): one block of the game's state,
// named by `code` (its low 16 bits) and narrowed by `a` and `b` (a faction, a unit, a base), sent to the other
// players or taken from a packet they sent. Outside a network game (0x93f660) it does nothing.
//
// The code gives the block's size, and the block goes in chunks of 0x800 bytes. A packet is a 0x24-byte header
// (the packet type word, +4 the sending player, +0xc the daemon's word 0x1b2c, +0x10 the code, +0x12 the chunk's
// number, +0x14 a, +0x18 b, +0x1c c) and the chunk's bytes. With `send` set, every chunk is built in a packet from
// the heap, sent and freed. Without it `packet` is a received one: only its own chunk is put in place, and when it
// is the last one the daemon's bit for the sender (word 0x1bbc) is cleared. A unit (0x11) or base (0x13) record
// whose square differs from ours is not copied: both are logged, a popup may be shown, and either the word 0x93f670
// is set or message 0x2308 is sent. The codes 0x80 to 0x8d (the rules tables) are received into a staging buffer
// (0x93ad8c) and, after the last chunk, only some fields of each record are copied into the tables. Code 0x16 is
// the two factions' standing towards each other, gathered into a block on the stack. Receiving a whole set of
// codes also steps a progress NetMsg (the daemon's words 0x1b48 and 0x1b4c say how far it has got).
//
// Quirks kept: code 0x15 sets the progress word 0x1b48 to 8 (the size register's starting value); a code with no
// source address (3, 0x1a..0x1f and the ones outside the tables) takes the chunk's offset alone as its address;
// codes 9 and 0xc are 8 bytes.
//
// The answer is mostly a leftover register; each exit says what it holds. No caller is known to read it.
//
// The network branches are written from the disassembly alone and walked by no scene, since no network game can be
// played. Every callee is reached at the game's address, except net_send (0x532940) and message_data (0x592ee0),
// which are netwrap.c's:
//   0x47a890 NetMsg pop (thiscall)          0x47a7d0 NetMsg close (thiscall)     0x5fcbb0 do_all_draws
//   0x6262f0 log_say (4 words)              0x626250 log_say (5 words)           0x625e30 parse_num
//   0x625ec0 parse_says                     0x5bf310 x_pop                       the import GetAsyncKeyState
//   0x532c30 the chunk's progress notice    0x5d4510 mem_get                     0x645930 memcpy
//   0x644ef2 free                           0x532a90 rebuild_vehicle_bits        0x532b70 rebuild_base_bits
//   0x59e950 prefs_use                      0x590e90 map_shutdown                0x590ed0 map_init
//   0x59a220 path_init (thiscall)           0x41a7a0 BaseWin check_base (thiscall)
//   0x41a8b0 BaseWin check_veh (thiscall)   0x5b4600 social_set
#include "netsynch.h"

#include <stddef.h>
#include <stdint.h>

#include "game.h"
#include "netwrap.h"

enum {
    NET = 0x93f660,          // non-zero in a network game
    NETMSG = 0x805338,       // the main NetMsg
    PLAYER = 0x939284,
    NET_PLAYER = 0x9a6820,
    NET_FLAGS = 0x9a681c,
    NET_WAIT = 0x93a938,
    DIFF_POPUP = 0x93a94c,   // non-zero: a popup for a record that differs
    DIFF_IGNORE = 0x93e8c0,
    DIFF_NOTED = 0x93f670,
    POPUP_WORD = 0x9bc070,
    STAGING = 0x93ad8c,      // where the rules tables are received
    MAP_WIDTH = 0x949870,
    MAP_HEIGHT = 0x949874,
    MAP_AREA = 0x949884,
    MAP_HALF_WIDTH = 0x68faf0,
    MAP_TILES = 0x94a30c,    // the map's squares (a pointer), 0x2c bytes each
    NUM_VEHS = 0x9a64c8,
    NUM_BASES = 0x9a64cc,
    TURN = 0x9a64d4,
    WORD_9469F8 = 0x9469f8,
    VEHS = 0x952828,         // 0x34 bytes each
    BASES = 0x97d040,        // 0x134 bytes each
    FACTIONS = 0x96c9e0,     // 0x20cc bytes each
    PROTOS = 0x9ab868,       // 0x34 bytes each
    BASE_WIN = 0x6a7628,
    PATHS = 0x945b00,
    IMPORT_GET_ASYNC_KEY_STATE = 0x669330,
};

// The daemon's words.
enum {
    D_NOTE_A = 0x1b2c,
    D_NOTE_B = 0x1b30,       // code 2: the map is not made again
    D_PROGRESS = 0x1b48,     // the game's blocks received so far
    D_RULES_PROGRESS = 0x1b4c,
    D_AWAITED = 0x1bbc,      // a bit a player whose last chunk is still to come
};

#define PACKET_HEADER 0x24
#define CHUNK 0x800

typedef void (THISCALL *netmsg_pop_fn)(void *, const char *, int, int, int);
typedef void (THISCALL *netmsg_close_fn)(void *);
typedef int (*draws_fn)(void);
typedef void (*log4_fn)(const char *, int, int, int);
typedef void (*log5_fn)(const char *, const void *, int, int, int);
typedef void (*parse_num_fn)(int, int);
typedef void (*parse_says_fn)(int, const void *, int, int);
typedef void (*x_pop_fn)(const char *, int);
typedef void (*notice_fn)(int, int, int, int);
typedef void *(*mem_get_fn)(int);
typedef void (*memcpy_fn)(void *, const void *, int);
typedef void (*free_fn)(void *);
typedef void (*void_fn)(void);
typedef int (*tail_fn)(void);
typedef int (THISCALL *this_fn)(void *);
typedef int (THISCALL *this_int_fn)(void *, int);
typedef int (*social_fn)(int);
typedef short (__attribute__((stdcall)) *key_state_fn)(int);

static uint8_t *at(uint32_t addr) { return (uint8_t *)game_at(addr); }
static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static const char *text(uint32_t addr) { return (const char *)game_at(addr); }
static int32_t *field(void *p, int off) { return (int32_t *)((uint8_t *)p + off); }
static int get16(const void *p) { return *(const int16_t *)p; }

static void netmsg_pop(uint32_t t) { ((netmsg_pop_fn)game_at(0x47a890))(game_at(NETMSG), text(t), 0, 1, 0); }
static void netmsg_close(void) { ((netmsg_close_fn)game_at(0x47a7d0))(game_at(NETMSG)); }
static int do_all_draws(void) { return ((draws_fn)game_at(0x5fcbb0))(); }
static void parse_num(int slot, int value) { ((parse_num_fn)game_at(0x625e30))(slot, value); }
static void parse_says(int slot, const void *s) { ((parse_says_fn)game_at(0x625ec0))(slot, s, -1, -1); }
static void copy(void *to, const void *from, int size) { ((memcpy_fn)game_at(0x645930))(to, from, size); }

// The next step of a progress NetMsg, when receiving and the word stands at `from`.
static void progress(void *d, int off, int from, uint32_t t, int send) {
    if (!send && *field(d, off) == from) {
        netmsg_pop(t);
        do_all_draws();
        *field(d, off) = from + 1;
    }
}

// The first step of one, which any word not below zero allows.
static void progress_start(void *d, int off, uint32_t t, int send) {
    if (!send && *field(d, off) >= 0) {
        netmsg_pop(t);
        do_all_draws();
        *field(d, off) = 1;
    }
}

// The block's size for `code`. Returns 0, with the function's answer in *answer, where the original returns at once
// (no units for code 0x12, no bases for code 0x14). *rows is set for code 0x30 to the map rows a part holds.
static int block_size(void *d, int code, int a, int b, int send, int32_t *size, int32_t *rows, int *answer) {
    int32_t n = 8;
    switch (code) {
    case 0x00: progress_start(d, D_PROGRESS, 0x68c5ec, send); n = 0x398; break;
    case 0x01: case 0x10: n = 1; break;
    case 0x02: case 0x1002: n = 0xa9c; break;
    case 0x04: progress(d, D_PROGRESS, 1, 0x68c5fc, send); n = *word(MAP_AREA) * 0x2c; break;
    case 0x05: progress(d, D_PROGRESS, 2, 0x68c60c, send); n = 0xe00; break;
    case 0x06: progress(d, D_PROGRESS, 3, 0x68c61c, send); n = 0x20cc; break;
    case 0x07: n = 0x59c; break;
    case 0x08: case 0x0d: case 0x23: n = 0x14; break;
    case 0x09: case 0x0c: break;
    case 0x0a: case 0x0b: case 0x17: case 0x25: case 0x26: n = 4; break;
    case 0x0e: n = 0x34; break;
    case 0x0f: n = b * 0x34; break;
    case 0x11: {
        const uint8_t *veh = at(VEHS) + a * 0x34;
        int y = get16(veh + 2), x = get16(veh);
        ((log4_fn)game_at(0x6262f0))(text(send ? 0x68c62c : 0x68c63c), a, x, y);
        n = 0x30;
        break;
    }
    case 0x12: {
        int left = code;
        if (!send && *field(d, D_PROGRESS) == 4) {
            netmsg_pop(0x68c650);
            left = do_all_draws();
            *field(d, D_PROGRESS) = 5;
        }
        n = *word(NUM_VEHS);
        if (n == 0) {
            *answer = left;  // the code, or what do_all_draws left when the notice was shown
            return 0;
        }
        n *= 0x34;
        break;
    }
    case 0x13:
        ((log5_fn)game_at(0x626250))(text(send ? 0x68c660 : 0x68c674), at(0x97d053) + a * 0x134, a, 0, 0);
        n = 0x134;
        break;
    case 0x14:
        n = *word(NUM_BASES);
        if (n == 0) {
            *answer = code;
            return 0;
        }
        n *= 0x134;
        break;
    case 0x15:
        if (!send) {
            netmsg_close();
            do_all_draws();
            *field(d, D_PROGRESS) = n;  // 8: the size's starting value
        }
        n = 4;
        break;
    case 0x16: n = 0x48; break;
    case 0x18: n = 0x224; break;
    case 0x19: progress(d, D_PROGRESS, 5, 0x68c688, send); n = 0x20; break;
    case 0x20: n = (int32_t)((uint32_t)*word(TURN) << 4); break;
    case 0x21: progress(d, D_PROGRESS, 6, 0x68c69c, send); n = 4; break;
    case 0x22: n = *word(WORD_9469F8); break;
    case 0x24: n = 0x98; break;
    case 0x27: n = 0x104; break;
    case 0x28: n = 0; break;
    case 0x29: n = 0x1000; break;
    case 0x30: {
        // The map in sixteen parts, the last taking the rows left over.
        int32_t height = *word(MAP_HEIGHT), part = height / 16;
        *rows = part;
        if (a == 0xf) part = height - part * 15;
        n = (*word(MAP_WIDTH) >> 1) * part * 0x2c;
        break;
    }
    case 0x80: progress_start(d, D_RULES_PROGRESS, 0x68c6ac, send); n = 0xf4c; break;
    case 0x81: n = 0x13c; break;
    case 0x82: n = 0x7c; break;
    case 0x83: progress(d, D_RULES_PROGRESS, 1, 0x68c6bc, send); n = 0x280; break;
    case 0x84: n = 0x90; break;
    case 0x85: n = 0xc0; break;
    case 0x86: progress(d, D_RULES_PROGRESS, 2, 0x68c6cc, send); n = 0x510; break;
    case 0x87: n = 0x30; break;
    case 0x88: n = 0x1a0; break;
    case 0x89: n = 0xe0; break;
    case 0x8a: n = 0x32c; break;
    case 0x8b: progress(d, D_RULES_PROGRESS, 3, 0x68c6dc, send); n = 0x1920; break;
    case 0x8c: n = 0x118; break;
    case 0x8d:
        if (!send && *field(d, D_RULES_PROGRESS) == 4) {
            netmsg_close();
            do_all_draws();
            *field(d, D_RULES_PROGRESS) = 5;
        }
        n = 0x350;
        break;
    default: n = a; break;
    }
    *size = n;
    return 1;
}

// The chunk's place in the game's memory, `off` bytes into the block. Code 0x16 has no such place (its block is
// gathered on the stack).
static uint8_t *chunk_place(int code, int a, int32_t rows, uint32_t off, int send) {
    uint32_t f = (uint32_t)a * 0x20cc;  // the faction's record
    switch (code) {
    case 0x00: return at(0x9a6490) + off;
    case 0x01: return at(0x9a64e8) + off;
    case 0x02: case 0x1002: return at(MAP_WIDTH) + off;
    case 0x04: return (uint8_t *)(uintptr_t)((uint32_t)*word(MAP_TILES) + off);
    case 0x05: return at(0x9aa730) + off;
    case 0x06: case 0x17: return at(FACTIONS) + f + off;
    case 0x07: return at(0x946a50) + a * 0x59c + off;
    case 0x08: return at(0x96cdbc) + f + off;
    case 0x09: return at(0x96cda8) + f + off;
    case 0x0a: return at(0x96cdac) + f + off;
    case 0x0b: return at(0x96cc00) + f + off;
    case 0x0c: return at(0x96cd04) + f + off;
    case 0x0d: return at(0x96cc08) + f + off;
    case 0x0e: case 0x0f: return at(PROTOS) + a * 0x34 + off;
    case 0x10: return at(0x9ab894) + a * 0x34 + off;
    case 0x11: return at(VEHS) + a * 0x34 + off;
    case 0x12: return at(VEHS) + off;
    case 0x13: return at(BASES) + a * 0x134 + off;
    case 0x14: return at(BASES) + off;
    case 0x15: return at(0x9b2070) + off;
    case 0x18: return at(0x96ce4c) + f + off;
    case 0x19: return at(0x945dd8) + off;
    case 0x20: return at(0x9a68ac) + off;
    case 0x21: return at(WORD_9469F8);
    case 0x22: return at(0x950324) + off;
    case 0x23: return at(0x97d0b8) + a * 0x134 + off;
    case 0x24: return at(0x94b4c0) + off;
    case 0x25: return at(NUM_VEHS);
    case 0x26: return at(NUM_BASES);
    case 0x27: return at(0x93ac88);
    case 0x28: return at(0x9b86a0);
    case 0x29: return at(0x94b558) + off;
    case 0x30: {
        uint32_t squares = (uint32_t)*word(MAP_HALF_WIDTH) * ((uint32_t)rows * (uint32_t)a);
        return (uint8_t *)(uintptr_t)((uint32_t)*word(MAP_TILES) + squares * 0x2c + off);
    }
    case 0x81: return at(0x949730);
    case 0x82: return at(0x9502a8);
    case 0x84: return at(0x945f50);
    // The rules tables are sent from where they are and received into the staging buffer.
    case 0x80: return at(send ? 0x94f358 : STAGING) + off;
    case 0x83: return at(send ? 0x691878 : STAGING) + off;
    case 0x85: return at(send ? 0x94f1b8 : STAGING) + off;
    case 0x86: return at(send ? 0x94a330 : STAGING) + off;
    case 0x87: return at(send ? 0x9527f8 : STAGING) + off;
    case 0x88: return at(send ? 0x94ae60 : STAGING) + off;
    case 0x89: return at(send ? 0x94f278 : STAGING) + off;
    case 0x8a: return at(send ? 0x9ab538 : STAGING) + off;
    case 0x8b: return at(send ? 0x9a4b68 : STAGING) + off;
    case 0x8c: return at(send ? 0x946020 : STAGING) + off;
    case 0x8d: return at(send ? 0x94b000 : STAGING) + off;
    default: return (uint8_t *)(uintptr_t)off;
    }
}

// Code 0x16's eighteen words: for each field of the faction records, a's entry about b and b's about a (the word
// at 0x96cb08 is one a faction, not one a pair).
enum { PAIR_BYTE, PAIR_WORD, OWN_WORD };
static const struct {
    uint32_t addr;
    int kind;
} pair_fields[9] = {
    {0x96ca98, PAIR_BYTE}, {0x96ca38, PAIR_WORD}, {0x96cb08, OWN_WORD},
    {0x96cb0c, PAIR_WORD}, {0x96cb2c, PAIR_WORD}, {0x96ca58, PAIR_WORD},
    {0x96c9f8, PAIR_WORD}, {0x96ca18, PAIR_WORD}, {0x96ca78, PAIR_WORD},
};

static uint8_t *pair_place(int i, int f, int other) {
    uint32_t off = (uint32_t)f * 0x20cc;
    if (pair_fields[i].kind == PAIR_BYTE) off += (uint32_t)other;
    if (pair_fields[i].kind == PAIR_WORD) off += (uint32_t)other * 4;
    return at(pair_fields[i].addr) + off;
}

static void pair_gather(int32_t block[18], int a, int b) {
    for (int i = 0; i < 18; i++) {
        int f = i & 1 ? b : a, other = i & 1 ? a : b;
        uint8_t *p = pair_place(i / 2, f, other);
        block[i] = pair_fields[i / 2].kind == PAIR_BYTE ? *(int8_t *)p : *(int32_t *)p;
    }
}

static void pair_scatter(const int32_t block[18], int a, int b) {
    for (int i = 0; i < 18; i++) {
        int f = i & 1 ? b : a, other = i & 1 ? a : b;
        uint8_t *p = pair_place(i / 2, f, other);
        if (pair_fields[i / 2].kind == PAIR_BYTE)
            *(uint8_t *)p = (uint8_t)block[i];
        else
            *(int32_t *)p = block[i];
    }
}

// The end of a record that differs from ours, once both are named and logged.
static void record_differs(uint32_t label) {
    if (*word(DIFF_POPUP)) {
        ((x_pop_fn)game_at(0x5bf310))(text(label), 0);
        if (!*word(POPUP_WORD)) ((key_state_fn)*(void **)game_at(IMPORT_GET_ASYNC_KEY_STATE))(0x11);
    }
    int flag = *word(NET_FLAGS) & 0x10;
    int32_t waiting = *word(NET_WAIT);
    int noted;
    if (flag && !waiting)
        noted = *word(NET_PLAYER) == *word(PLAYER);
    else
        noted = *word(DIFF_IGNORE) != 0;
    if (noted)
        *word(DIFF_NOTED) = 1;
    else
        message_data(0x2308, 0, 0, 0, 0, 0);
}

static int square_differs(const uint8_t *theirs, const uint8_t *ours) {
    return get16(theirs) != get16(ours) || get16(theirs + 2) != get16(ours + 2);
}

// The staging buffer's fields copied into the rules tables, after the last chunk of codes 0x80 to 0x8d.
static void unstage(int code) {
    switch (code) {
    case 0x80:
        for (int i = 0; i < 89; i++) {
            int32_t *to = (int32_t *)(at(0x94f358) + i * 0x2c);
            const int32_t *from = (const int32_t *)(at(STAGING) + i * 0x2c);
            to[0] = from[0];
            for (int j = 5; j < 11; j++) to[j] = from[j];
        }
        break;
    case 0x83:
        for (int i = 0; i < 20; i++) {
            int32_t *to = (int32_t *)(at(0x691880) + i * 0x20);
            const int32_t *from = (const int32_t *)(at(0x93ad94) + i * 0x20);
            for (int j = 0; j < 5; j++) to[j] = from[j];
        }
        break;
    case 0x85:  // the first word of each record kept
        for (int i = 0; i < 6; i++) {
            int32_t *to = (int32_t *)(at(0x94f1b8) + i * 0x20);
            const int32_t *from = (const int32_t *)(at(STAGING) + i * 0x20);
            int32_t kept = to[0];
            for (int j = 0; j < 8; j++) to[j] = from[j];
            to[0] = kept;
        }
        break;
    case 0x86:
        for (int i = 0; i < 9; i++) {
            uint8_t *to = at(0x94a378) + i * 0x90;
            const uint8_t *from = at(0x93add4) + i * 0x90;
            for (int j = 0; j < 6; j++) to[j] = from[j];
            *(uint16_t *)(to + 0x46) = *(const uint16_t *)(from + 0x46);
        }
        break;
    case 0x87:
        for (int i = 0; i < 4; i++)
            *(uint16_t *)(at(0x952800) + i * 0xc) = *(const uint16_t *)(at(0x93ad94) + i * 0xc);
        break;
    case 0x88:
        for (int i = 0; i < 26; i++) {
            uint8_t *to = at(0x94ae68) + i * 0x10;
            const uint8_t *from = at(0x93ad94) + i * 0x10;
            for (int j = 0; j < 4; j++) to[j] = from[j];
            *(uint16_t *)(to + 4) = *(const uint16_t *)(from + 4);
        }
        break;
    case 0x89:  // as 0x88, the fourth byte left alone
        for (int i = 0; i < 14; i++) {
            uint8_t *to = at(0x94f280) + i * 0x10;
            const uint8_t *from = at(0x93ad94) + i * 0x10;
            for (int j = 0; j < 3; j++) to[j] = from[j];
            *(uint16_t *)(to + 4) = *(const uint16_t *)(from + 4);
        }
        break;
    case 0x8a:
        for (int i = 0; i < 29; i++) {
            uint8_t *to = at(0x9ab544) + i * 0x1c;
            const uint8_t *from = at(0x93ad98) + i * 0x1c;
            for (int j = 0; j < 3; j++) ((int32_t *)to)[j] = ((const int32_t *)from)[j];
            *(uint16_t *)(to + 0xc) = *(const uint16_t *)(from + 0xc);
        }
        break;
    case 0x8b:  // the first two words of each record kept
        for (int i = 0; i < 134; i++) {
            int32_t *to = (int32_t *)(at(0x9a4b68) + i * 0x30);
            const int32_t *from = (const int32_t *)(at(STAGING) + i * 0x30);
            int32_t kept0 = to[0], kept1 = to[1];
            for (int j = 0; j < 12; j++) to[j] = from[j];
            to[0] = kept0;
            to[1] = kept1;
        }
        break;
    case 0x8c:
        for (int i = 0; i < 10; i++) {
            int32_t *to = (int32_t *)(at(0x946028) + i * 0x1c);
            const int32_t *from = (const int32_t *)(at(0x93ad94) + i * 0x1c);
            for (int j = 0; j < 5; j++) to[j] = from[j];
        }
        break;
    case 0x8d:
        for (int i = 0; i < 4; i++) {
            const uint8_t *from = at(0x93ad90) + i * 0xd4;
            uint8_t *to = at(0x94b004) + i * 0xd4;
            for (int j = 0; j < 4; j++) {
                ((int32_t *)to)[j] = ((const int32_t *)from)[j];
                int32_t *part = (int32_t *)(at(0x94b024) + i * 0xd4 + j * 0x2c);
                const int32_t *part_from = (const int32_t *)(from + 0x20 + j * 0x2c);
                for (int k = 0; k < 11; k++) part[k] = part_from[k];
            }
        }
        break;
    default: break;
    }
}

int THISCALL net_daemon_synch(void *d, int code_arg, int a, int b, int c, void *packet, int send, int type) {
    if (*word(NET) == 0) return 0;  // eax is the word tested
    int code = (int16_t)code_arg;

    int32_t size, rows = 0;
    int answer = 0;
    if (!block_size(d, code, a, b, send, &size, &rows, &answer)) return answer;

    int32_t count = size / CHUNK, rest = size % CHUNK;
    if (rest != 0) count++;

    int32_t block[18] = {0};  // code 0x16's
    for (int32_t i = 0; i < count; i++) {
        int32_t index = send ? i : get16((uint8_t *)packet + 0x12);
        int32_t len = index == count - 1 && rest != 0 ? rest : CHUNK;
        uint32_t off = (uint32_t)index << 11;
        if (!send) {
            if (index == count - 1)
                *field(d, D_AWAITED) &= (int32_t)~(1u << (*field(packet, 4) & 31));
            i = count - 1;  // one chunk a call, whichever it is
        }

        // A unit's or base's square as it stands before the copy, for the log.
        int x = 0, y = 0;
        uint8_t *place;
        if (code == 0x16) {
            place = (uint8_t *)block;
            len = sizeof(block);
            if (send) pair_gather(block, a, b);
        } else {
            if (code == 0x11) {
                const uint8_t *veh = at(VEHS) + a * 0x34;
                x = get16(veh);
                y = get16(veh + 2);
            } else if (code == 0x13) {
                const uint8_t *base = at(BASES) + a * 0x134;
                x = get16(base);
                y = get16(base + 2);
            }
            place = chunk_place(code, a, rows, off, send);
        }

        if (send) {
            uint8_t *p = ((mem_get_fn)game_at(0x5d4510))(len + PACKET_HEADER);
            *(uint16_t *)p = (uint16_t)type;
            *(uint16_t *)(p + 0x10) = (uint16_t)code;
            *field(p, 4) = *word(PLAYER);
            *field(p, 0x1c) = c;
            *field(p, 0xc) = *field(d, D_NOTE_A);
            *field(p, 0x14) = a;
            *field(p, 0x18) = b;
            *(uint16_t *)(p + 0x12) = (uint16_t)i;
            if (len != 0) copy(p + PACKET_HEADER, place, len);
            net_send(d, p, len + PACKET_HEADER, 0);
            if (p) ((free_fn)game_at(0x644ef2))(p);
            continue;
        }

        ((notice_fn)game_at(0x532c30))(code, get16((uint8_t *)packet + 0x12) + 1, count, a);
        const uint8_t *data = (const uint8_t *)packet + PACKET_HEADER;
        int differs = 0;
        if (len != 0) {
            differs = (code == 0x11 || code == 0x13) && count == 1 && square_differs(data, place);
            if (!differs) copy(place, data, len);
        }
        if (differs) {
            parse_num(0, get16(data));
            parse_num(1, get16(data + 2));
            parse_num(2, get16(place));
            parse_num(3, get16(place + 2));
            if (code == 0x11) {
                const uint8_t *veh = at(VEHS) + a * 0x34;
                parse_num(4, veh[0xe]);
                parse_num(5, get16(veh + 0xa));
                parse_num(6, a);
                parse_says(0, at(PROTOS) + get16(veh + 0xa) * 0x34);
                ((log5_fn)game_at(0x626250))(text(0x68c6ec), at(0x9bb5e8), a, x, y);
                record_differs(0x68c704);
            } else {
                parse_num(4, a);
                parse_says(0, data + 0x13);
                parse_says(1, place + 0x13);
                ((log5_fn)game_at(0x626250))(text(0x68c710), at(0x9bb5e8), a, x, y);
                record_differs(0x68c724);
            }
        } else if (code == 0x12) {
            if (get16((uint8_t *)packet + 0x12) == count - 1) ((void_fn)game_at(0x532a90))();
        } else if (code == 0x14) {
            if (get16((uint8_t *)packet + 0x12) == count - 1) ((void_fn)game_at(0x532b70))();
        }
        if (get16((uint8_t *)packet + 0x12) == count - 1) unstage(code);
    }

    switch (code) {
    case 0x00: return ((tail_fn)game_at(0x59e950))();  // the callee's eax
    case 0x02: {
        int32_t kept = *field(d, D_NOTE_B);
        if (kept != 0) return kept;  // the daemon's word
        ((void_fn)game_at(0x590e90))();
        ((void_fn)game_at(0x590ed0))();
        return ((this_fn)game_at(0x59a220))(game_at(PATHS));  // the callee's eax
    }
    case 0x13: return ((this_int_fn)game_at(0x41a7a0))(game_at(BASE_WIN), a);  // the callee's eax
    case 0x11: return ((this_int_fn)game_at(0x41a8b0))(game_at(BASE_WIN), a);  // the callee's eax
    case 0x16:
        pair_scatter(block, a, b);
        return (int)((uint32_t)b * 0x20cc + (uint32_t)a * 4);  // the last offset written through
    case 0x0d: return ((social_fn)game_at(0x5b4600))(a);  // the callee's eax
    // The original answers a stack word it has set only for code 0x16: not determinable.
    default: return 0;
    }
}
