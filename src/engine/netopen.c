// The Jackal network object's constructor (0x62d6a0, the static initializer 0x4e24b0's, on the NetDaemon at
// 0x93cd90), its start (0x62d8e0) and the session open run_game calls at every start (0x62d9e0). Reimplemented from
// terranx.exe 2.0's disassembly; neither OpenSMACX nor Thinker has them. The object's words are jackalnet.c's.
//
// - The constructor builds the object at 0x58 (0x4c8cc0), the list at 0xb0 (its vtable 0x66eafc and its virtual
//   base's 0x66eaf8, the string list's head saved from 0x9b3374), the three message queues (0x6339c0) and the two
//   lists at 0x700 and 0x72c, makes the object the global network object (0x9be608), clears the DirectPlay object
//   0x9be600 and sets the timeouts (0xe0 20000, 0x6fc 200, 0x6d4 100) and the sixteen player records' words.
// - The start resets the object (0x62e010), keeps the three arguments (the application's GUID at 0x6e8, the flags at
//   0xd8, the user word at 0x44), gets the 0x2000-byte message block (4 when it can't), calls slot 33 of the object at
//   0x58 (0x1000, 0, 0), clears the player records, and makes the thread word (0x4), five events and the critical
//   section (0x2c, marked made by 0x28).
// - The open starts the object (0 when that fails), then, given a command line with /h (host), /j (join) and /nNAME
//   (the player's name), and for a join an address after the text 0x697568, tells a new DirectPlay lobby the session to
//   create or join (a DPLCONNECTION on the frame, with the TCP/IP address made by the lobby); it then asks the lobby
//   (a new one if none was made) for the connection settings it was started with: without them (Chiron's dplayx
//   makes no lobby) it resets the object and answers 0. With them it connects, takes the IDirectPlay3 interface into
//   0x9be600 and 0x1c, marks the object host (0xd8 bit 0x10000) or joined (0x20000), and calls the session join
//   0x62e540 with the player's name; it answers 1 for a host, 2 for a join. The frame's player-name buffer is used
//   unset when the command line has no /n, as in the original (ours is zeroed).
//
// Checks. These make events, a critical section and heap blocks, so they are hooked like screens (no shadow checks):
// the game's constructor and start show in jackalnet.scene's state of the daemon's words, and the open's lobby paths
// in netopen.scene, whose host step `net_open` (src/engine/lifestate.c) runs the open on a scratch object built by the
// constructor, with DirectPlayLobbyCreateA answered by a made-up lobby whose methods record their calls and the session
// join replaced by a recorder.
#include <stdint.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "../ui/ui.h"

#define STD __attribute__((stdcall))

enum {
    DPLAY = 0x9be600, NET_OBJECT = 0x9be608, LIST_HEAD = 0x9b3374,
    DPERR_BUFFERTOOSMALL = 0x8877001e,
    IMP_THREAD = 0x66913c, IMP_CREATE_EVENT = 0x66916c, IMP_INIT_CS = 0x669168, IMP_LOBBY_CREATE = 0x669024,
    FN_RESET = 0x62e010, FN_JOIN = 0x62e540, FN_MEM_GET = 0x5d4510, FN_FREE = 0x644ef2,
    FN_STRCHR = 0x645dd0, FN_STRSTR = 0x6468d0, FN_STRSPN = 0x6474a0, FN_STRCAT = 0x645470, FN_STRLEN = 0x6453e0,
    S_ADDRESS = 0x697568, S_ADDRESS_SKIP = 0x69756c,
    GUID_INSTANCE = 0x697548, GUID_TCPIP = 0x6717e0, GUID_INET = 0x6717d0, IID_DPLAY = 0x6717c0,
};

static uint8_t *p8(void *o, int off) { return (uint8_t *)o + off; }
static uint32_t *u32(void *o, int off) { return (uint32_t *)((uint8_t *)o + off); }
static uint32_t *gw(uint32_t addr) { return (uint32_t *)game_at(addr); }
static void *imp(uint32_t slot) { return *(void **)game_at(slot); }
typedef void(UI_THIS *method0)(void *);
static void method(uint32_t addr, void *o) { ((method0)game_at(addr))(o); }
static char *crt_strchr(const char *s, int c) { return ((char *(*)(const char *, int))game_at(FN_STRCHR))(s, c); }
static char *crt_strcat(char *d, const char *s) { return ((char *(*)(char *, const char *))game_at(FN_STRCAT))(d, s); }
static void *mem_get(size_t n) { return ((void *(*)(size_t))game_at(FN_MEM_GET))(n); }
static void mem_free(void *p) { ((void (*)(void *))game_at(FN_FREE))(p); }
static void reset(void *o) { method(FN_RESET, o); }
#define COM(obj, slot, type, ...) ((type)((*(void ***)(obj))[(slot)]))(obj, ##__VA_ARGS__)

// A list's words: the vtable at `at`, the string list's head kept beside it and taken from the global.
static void list_start(void *o, int at, uint32_t vt) {
    *u32(o, at) = game_va(vt);
    *u32(o, at + 4) = *gw(LIST_HEAD);
    *gw(LIST_HEAD) = 0;
}
// The virtual base's vtable of the derived part at `at`, through its vbtable's second word.
static void vbase_vt(void *o, int at, uint32_t vt) {
    int32_t delta = (int32_t)u32((void *)(uintptr_t)*u32(o, at), 0)[1];
    *u32(o, at + delta) = game_va(vt);
}
static void clear_records(void *o) {
    uint8_t *r = p8(o, 0x158);
    for (int i = 0; i < 16; i++, r += 0x58) {
        *(uint32_t *)(r - 4) = 0, *(uint32_t *)r = 0, *(uint32_t *)(r + 4) = 0;
        r[0x10] = 0;
        *(uint32_t *)(r + 0xc) = 0;
    }
}

static void *UI_THIS net_ctor(void *o) {
    method(0x4c8cc0, p8(o, 0x58));
    *u32(o, 0xb4) = game_va(0x670dcc);
    list_start(o, 0xcc, 0x6693ac);
    *u32(o, 0xb0) = game_va(0x66eafc);
    vbase_vt(o, 0xb4, 0x66eaf8);
    for (int off = 0xb8; off <= 0xc8; off += 4) *u32(o, off) = 0;
    method(0x6339c0, p8(o, 0xe8));
    method(0x6339c0, p8(o, 0x10c));
    method(0x6339c0, p8(o, 0x130));
    *u32(o, 0x700) = game_va(0x669430);
    list_start(o, 0x758, 0x6693ac);
    *u32(o, 0x730) = game_va(0x669424);
    list_start(o, 0x750, 0x6693ac);
    *u32(o, 0x72c) = game_va(0x6693f4);
    vbase_vt(o, 0x730, 0x6693f0);
    for (int off = 0x734; off <= 0x744; off += 4) *u32(o, off) = 0;
    *u32(o, 0x72c) = game_va(0x66941c);
    vbase_vt(o, 0x730, 0x669418);
    vbase_vt(o, 0x700, 0x66942c);
    *u32(o, 0) = game_va(0x66eb04);
    *gw(NET_OBJECT) = (uint32_t)(uintptr_t)o;
    *u32(o, 0xdc) = 0;
    *u32(o, 0xe0) = 20000;
    *gw(DPLAY) = 0;
    *u32(o, 0x6dc) = 0, *u32(o, 0x760) = 0, *u32(o, 0x764) = 0, *u32(o, 0x6e0) = 0, *u32(o, 0x6e4) = 0;
    *u32(o, 0x6fc) = 200;
    clear_records(o);
    *u32(o, 0x6d4) = 100;
    *u32(o, 0xd8) = 0;
    *u32(o, 0xe4) = 1;
    *u32(o, 0x48) = 0, *u32(o, 0x4c) = 0, *u32(o, 0x50) = 0, *u32(o, 0x54) = 0;
    *u32(o, 0x20) = 0, *u32(o, 0x24) = 0, *u32(o, 0x1c) = 0;
    for (int off = 4; off <= 0x18; off += 4) *u32(o, off) = 0;
    *u32(o, 0x28) = 0;
    return o;
}

static int UI_THIS net_start(void *o, const void *guid, uint32_t flags, uint32_t user) {
    reset(o);
    *u32(o, 0x44) = user;
    *u32(o, 0x6e4) = 0x2000;
    void *block = mem_get(0x2000);
    *u32(o, 0x6e0) = (uint32_t)(uintptr_t)block;
    if (!block) return 4;
    *u32(o, 0x6e8) = (uint32_t)(uintptr_t)guid;
    *u32(o, 0xd8) = flags;
    *u32(o, 0x6d8) = 200;
    UI_VCALL(int(UI_THIS *)(void *, int, int, int), p8(o, 0x58), 0x84, 0x1000, 0, 0);
    clear_records(o);
    *u32(o, 0x20) = (uint32_t)(uintptr_t)o;
    *u32(o, 0x24) = *u32(o, 0x6e0);
    *u32(o, 0x1c) = *gw(DPLAY);
    *u32(o, 4) = ((uint32_t(STD *)(void))imp(IMP_THREAD))();
    typedef uint32_t(STD * event_fn)(void *, int, int, void *);
    for (int off = 8; off <= 0x18; off += 4) *u32(o, off) = ((event_fn)imp(IMP_CREATE_EVENT))(NULL, 0, 0, NULL);
    ((void(STD *)(void *))imp(IMP_INIT_CS))(p8(o, 0x2c));
    *u32(o, 0x28) = 1;
    return 0;
}

// The text from `s` up to the next space (or the end) copied into `buf`.
static void word_into(char *buf, char *s) {
    char *sp = crt_strchr(s, ' ');
    buf[0] = 0;
    if (sp) {
        *sp = 0;
        crt_strcat(buf, s);
        *sp = ' ';
    } else {
        crt_strcat(buf, s);
    }
}

typedef uint32_t(STD *lobby_create_fn)(void *, void **, void *, void *, uint32_t);

static int UI_THIS net_open(void *o, char *cmdline, const uint32_t *guid, uint32_t flags, uint32_t user) {
    if (net_start(o, guid, flags, user)) return 0;
    void *lobby = NULL;
    char name[0xf0], address[0x100];
    memset(name, 0, sizeof name);
    if (cmdline) {
        *u32(o, 0x44) = user;
        crt_strchr(cmdline, '/');
        char *s = crt_strchr(cmdline, '/');
        if (!s) goto ask;
        int host = 0;
        do {
            int c = s[1];
            s++;
            if (c == 'h') host = 1;
            else if (c == 'j') host = 0;
            else if (c == 'n') word_into(name, ++s);
            s = crt_strchr(s, '/');
        } while (s);
        if (!host) {
            char *t = ((char *(*)(const char *, const char *))game_at(FN_STRSTR))(cmdline, game_at(S_ADDRESS));
            if (!t) goto ask;
            t += ((size_t(*)(const char *, const char *))game_at(FN_STRSPN))(t, game_at(S_ADDRESS_SKIP));
            word_into(address, t);
        }
        ((lobby_create_fn)imp(IMP_LOBBY_CREATE))(NULL, &lobby, NULL, NULL, 0);
        // The connection: the session (DPSESSIONDESC2) and the player's name (DPNAME) it points at.
        uint32_t session[0x14] = {0x50, 4};
        memcpy(session + 2, game_at(GUID_INSTANCE), 16);
        memcpy(session + 6, guid, 16);
        session[10] = 7;
        session[16] = user;
        uint32_t player[4] = {0x10, 0, (uint32_t)(uintptr_t)name, (uint32_t)(uintptr_t)name};
        uint32_t conn[10] = {0x28, (uint32_t)(host != 0) + 1, (uint32_t)(uintptr_t)session, (uint32_t)(uintptr_t)player};
        memcpy(conn + 4, game_at(GUID_TCPIP), 16);
        void *addr = NULL;
        if (host) {
            conn[8] = 0, conn[9] = 0;
        } else {
            uint32_t size = 0;
            size_t n = ((size_t(*)(const char *))game_at(FN_STRLEN))(address) + 1;
            typedef uint32_t(STD * create_address_fn)(void *, const void *, const void *, const void *, uint32_t, void *,
                                                      uint32_t *);
            if (COM(lobby, 4, create_address_fn, game_at(GUID_TCPIP), game_at(GUID_INET), address, n, NULL, &size) !=
                DPERR_BUFFERTOOSMALL)
                return 0;
            addr = mem_get(size);
            if (!addr) {
                reset(o);
                return 0;
            }
            n = ((size_t(*)(const char *))game_at(FN_STRLEN))(address) + 1;
            if (COM(lobby, 4, create_address_fn, game_at(GUID_TCPIP), game_at(GUID_INET), address, n, addr, &size)) {
                reset(o);
                return 0;
            }
            conn[8] = (uint32_t)(uintptr_t)addr, conn[9] = size;
        }
        COM(lobby, 12, uint32_t(STD *)(void *, uint32_t, uint32_t, void *), 0, 0, conn);
        if (addr) mem_free(addr);
    }
ask:
    if (!lobby && ((lobby_create_fn)imp(IMP_LOBBY_CREATE))(NULL, &lobby, NULL, NULL, 0)) {
        reset(o);
        return 0;
    }
    uint32_t size;
    typedef uint32_t(STD * get_settings_fn)(void *, uint32_t, void *, uint32_t *);
    if (COM(lobby, 8, get_settings_fn, 0, NULL, &size) != DPERR_BUFFERTOOSMALL) {
        COM(lobby, 2, uint32_t(STD *)(void *));
        reset(o);
        return 0;
    }
    uint32_t *got = mem_get(size);
    if (!got) return 0;
    void *dp = NULL;
    int kind;
    if (COM(lobby, 8, get_settings_fn, 0, got, &size)) goto fail;
    kind = got[1] != 2 ? 2 : 1;
    uint32_t *session = (uint32_t *)(uintptr_t)got[2];
    if (!session) goto fail;
    session[1] = 4;
    session[10] = 7;
    if (COM(lobby, 12, uint32_t(STD *)(void *, uint32_t, uint32_t, void *), 0, 0, got)) goto fail;
    if (COM(lobby, 3, uint32_t(STD *)(void *, uint32_t, void **, void *), 0, &dp, NULL)) goto fail;
    uint32_t r = COM(dp, 0, uint32_t(STD *)(void *, const void *, void *), game_at(IID_DPLAY), game_at(DPLAY));
    *u32(o, 0x1c) = *gw(DPLAY);
    if (r) goto fail;
    COM(dp, 2, uint32_t(STD *)(void *));
    *u32(o, 0xd8) |= kind == 1 ? 0x10000 : 0x20000;
    const char *player = (const char *)(uintptr_t)u32((void *)(uintptr_t)got[3], 0)[2];
    ((int(UI_THIS *)(void *, int, const char *, int))game_at(FN_JOIN))(o, 0, player, 0);
    mem_free(got);
    return kind;
fail:
    if (lobby) COM(lobby, 2, uint32_t(STD *)(void *));
    mem_free(got);
    reset(o);
    return 0;
}

static const struct hook netopen_hooks[] = {
    UI_HOOK(0x62d6a0, net_ctor, 0x6a, 0xff, 0x68, 0xd5, 0x34, 0x66, 0x00),  // push -1; push 0x6634d5
    UI_HOOK(0x62d8e0, net_start, 0x53, 0x56, 0x8b, 0xf1, 0xe8),             // push ebx; push esi; mov esi, ecx; call
    UI_HOOK(0x62d9e0, net_open, 0x81, 0xec, 0x98, 0x02, 0x00, 0x00),       // sub esp, 0x298
};

struct hook_module netopen_module = {"netopen", netopen_hooks, UI_HOOK_COUNT(netopen_hooks), NULL, NULL, -1};
